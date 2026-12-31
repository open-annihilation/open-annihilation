// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path searches for groups: what the booked routes cost a search, how a route
// loses its needless corners, which units a tick serves, and the routes groups
// of 1, 12, 100 and 250 units get over open ground, through a narrow gap and
// past another group. Every group's routes come out the same when the
// searches run on another thread.
#include "oa/sim/ground_orders/group_searches.hpp"
#include "oa/sim/ground_orders/straight_route.hpp"
#include "oa/sim/unit_spawn/legacy_views.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <thread>
#include <utility>
#include <vector>

using namespace oa::sim::ground_orders;

namespace {

int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);     \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

constexpr int32_t base_weight = 0x18000;
constexpr int32_t slow_speed = 0xc000, usual_speed = 0x18000;
constexpr int32_t side = 160;
constexpr int16_t footprint = 2;
constexpr uint32_t most_units = 250;
// The columns between the ends of every way.
constexpr int32_t middle_west = 55, middle_east = 125;

/// Ground given cell by cell.
struct Ground : MovementMapSampler {
    std::vector<uint8_t> cells = std::vector<uint8_t>(side * side, 3);

    uint8_t classify_cell(int32_t x, int32_t z) override {
        return x < 0 || z < 0 || x >= side || z >= side ? 0
                                                        : cells[static_cast<size_t>(z * side + x)];
    }

    /// Fills columns `west` to `east` of rows `north` to `south`.
    void fill(int32_t west, int32_t east, int32_t north, int32_t south, uint8_t value) {
        for (int32_t z = north; z <= south; ++z)
            for (int32_t x = west; x <= east; ++x)
                cells[static_cast<size_t>(z * side + x)] = value;
    }
};

/// A unit as the searches see it.
struct Mover {
    oa::sim::simulation_state::Unit* unit{};
    oa::sim::simulation_state::Order order{};
    Navigation navigation;
    Goal goal;
    uint32_t changed_tick{};
    int32_t speed{};
    uint8_t player{};
    bool blocked{};
    std::vector<RoutePoint> route;
    uint32_t served_tick{};
    uint32_t deliveries{};
};

/// Units on a piece of ground, their searches and what became of them.
struct Field {
    Ground ground;
    std::unique_ptr<MovementMap> map;
    oa::sim::unit_spawn::LegacyWorld world{most_units + 1};
    std::vector<std::unique_ptr<Mover>> movers; // slot 0 is empty
    GroupSearches searches;
    SearchWorker worker;
    std::vector<uint16_t> seen = std::vector<uint16_t>(side / 2 * (side / 2), 0xffff);
    std::vector<OccupancyChange> feed;
    uint32_t tick = 100;
    uint32_t expanded{};
    bool threaded{};

    Field() { movers.push_back(nullptr); }

    uint32_t
    add(int32_t x, int32_t z, std::array<int32_t, 2> to, int32_t speed, uint8_t player = 0) {
        auto mover = std::make_unique<Mover>();
        mover->unit = &world.unit(static_cast<uint16_t>(movers.size()));
        mover->unit->record.cell_x = static_cast<int16_t>(x);
        mover->unit->record.cell_z = static_cast<int16_t>(z);
        mover->unit->record.footprint_x = mover->unit->record.footprint_z = footprint;
        mover->goal.order = &mover->order;
        mover->goal.cell = {static_cast<int16_t>(to[0]), static_cast<int16_t>(to[1])};
        mover->navigation.goal = &mover->goal;
        mover->navigation.flags = search_pending_flag;
        mover->speed = speed;
        mover->player = player;
        mover->changed_tick = tick;
        movers.push_back(std::move(mover));
        return static_cast<uint32_t>(movers.size() - 1);
    }

    /// Builds the map and the searches once the units are in place.
    void start() {
        map = std::make_unique<MovementMap>(side, side, footprint, footprint, ground);
        map->refresh({0, uint32_t{side} | uint32_t{side} << 16});
        searches.allocate(static_cast<uint32_t>(movers.size()), side, side, 25);
    }

    GroupSearchAccess access() {
        GroupSearchAccess result;
        result.context = this;
        result.unit = [](void* context, uint32_t slot, GroupSearchUnit& out) {
            auto& field = *static_cast<Field*>(context);
            auto* mover = slot < field.movers.size() ? field.movers[slot].get() : nullptr;
            if (mover == nullptr)
                return false;
            out = {
                mover->unit,
                &mover->navigation,
                field.map.get(),
                &mover->changed_tick,
                1,
                mover->speed,
                mover->player,
                mover->blocked,
                true
            };
            return true;
        };
        result.others = [](void* context,
                           uint32_t slot,
                           const MovementMap&) -> std::span<const OccupancyChange> {
            auto& field = *static_cast<Field*>(context);
            field.feed.clear();
            for (uint32_t at = 1; at < field.movers.size(); ++at)
                if (at != slot && field.movers[at])
                    field.feed.push_back(
                        {occupancy_rectangle(field.movers[at]->unit->record),
                         field.movers[at]->changed_tick,
                         true}
                    );
            return field.feed;
        };
        result.publish = [](void* context, uint32_t slot, std::span<const RoutePoint> route) {
            auto& field = *static_cast<Field*>(context);
            auto& mover = *field.movers[slot];
            mover.route.assign(route.begin(), route.end());
            mover.served_tick = field.tick;
            ++mover.deliveries;
            mover.navigation.count = static_cast<uint32_t>(route.size());
            std::copy(route.begin(), route.end(), mover.navigation.points.begin());
            mover.navigation.flags = route.empty() ? uint8_t{0} : route_present_flag;
        };
        return result;
    }

    void search() { searches.search(worker, seen, side, side); }

    void step() {
        ++tick;
        searches.choose(access(), tick, base_weight, 0);
        if (threaded)
            std::thread([this] { search(); }).join();
        else
            search();
        searches.finish(access());
        expanded += searches.counts().expanded;
    }

    /// Runs until every unit has had an answer.
    void serve_all() {
        const auto waits = [](const auto& mover) { return mover && mover->deliveries == 0; };
        for (int ticks = 0; ticks < 200 && std::any_of(movers.begin(), movers.end(), waits);
             ++ticks)
            step();
        CHECK(std::none_of(movers.begin(), movers.end(), waits));
    }

    /// Searches for every unit on its own, with no thought for the others.
    void serve_alone() {
        for (auto& mover : movers) {
            if (!mover)
                continue;
            SearchBegin begin;
            begin.additions = {.map_ready = true, .straighten = true};
            auto state = worker.begin(
                {mover->unit, &mover->navigation, &mover->goal, map.get()}, begin, seen
            );
            while (state == SearchAdvance::in_progress && !worker.exhausted()) {
                ++expanded;
                if (worker.expand_best() != 0) {
                    worker.publish_route();
                    state = SearchAdvance::succeeded;
                }
                worker.set_fan(search_continue_fan);
            }
            mover->route = worker.route();
            if (mover->route.size() > navigation_capacity)
                mover->route.resize(navigation_capacity);
            ++mover->deliveries;
        }
    }

    /// Sum of a player's booking counts.
    uint64_t booked(uint8_t player) const {
        const auto crowd = searches.crowd(player);
        uint64_t sum = 0;
        for (int32_t at = 0; at < crowd.columns * crowd.rows * int32_t{crowd_directions}; ++at)
            sum += crowd.counts[at];
        return sum;
    }
};

/// What a field's routes make of the ground.
struct Shape {
    uint32_t found{};
    int64_t steps{};     ///< all routes' steps
    int32_t busiest{};   ///< most routes over one cell, away from both ends
    int32_t both_ways{}; ///< cells routes cross in opposite directions
    bool clear{true};    ///< no route crosses blocked ground
    bool complete{true}; ///< every route starts at its unit and ends at its goal
};

Shape shape_of(const Field& field) {
    Shape shape;
    std::map<std::pair<int32_t, int32_t>, std::array<int32_t, 8>> walked;
    for (const auto& mover : field.movers) {
        if (!mover || mover->route.size() < 2)
            continue;
        ++shape.found;
        const auto cell = [&](size_t at) {
            return std::array<int32_t, 2>{
                (mover->route[at][0] / 8 - footprint) / 2, (mover->route[at][1] / 8 - footprint) / 2
            };
        };
        const auto first = cell(0), last = cell(mover->route.size() - 1);
        if (first !=
                std::array<int32_t, 2>{mover->unit->record.cell_x, mover->unit->record.cell_z} ||
            (mover->route.size() < navigation_capacity &&
             last != std::array<int32_t, 2>{mover->goal.cell[0], mover->goal.cell[1]}))
            shape.complete = false;
        for (size_t leg = 0; leg + 1 < mover->route.size(); ++leg) {
            const auto from = cell(leg), to = cell(leg + 1);
            const auto steps = line_steps(to[0] - from[0], to[1] - from[1]);
            const auto direction = line_direction(to[0] - from[0], to[1] - from[1]);
            for (int32_t step = 1; step <= steps; ++step) {
                const auto x = from[0] + search_direction_x[direction] * step;
                const auto z = from[1] + search_direction_z[direction] * step;
                shape.clear =
                    shape.clear &&
                    field.map->cell(static_cast<uint32_t>(x), static_cast<uint32_t>(z)) != 0;
                ++walked[{x, z}][direction];
                ++shape.steps;
            }
        }
    }
    for (const auto& [at, counts] : walked) {
        int32_t sum = 0;
        for (const auto count : counts)
            sum += count;
        if (at.first >= middle_west && at.first <= middle_east)
            shape.busiest = std::max(shape.busiest, sum);
        for (size_t direction = 0; direction < 4; ++direction)
            if (counts[direction] != 0 && counts[direction + 4] != 0) {
                ++shape.both_ways;
                break;
            }
    }
    return shape;
}

enum class Scene : uint8_t { open, gap, meeting };

/// Sets a group out in rows of 16, three cells apart, and sends it to one point.
void add_group(Field& field, int32_t units, int32_t x, int32_t z, std::array<int32_t, 2> to) {
    constexpr int32_t row = 16, apart = 3;
    for (int32_t at = 0; at < units; ++at)
        (void)field.add(
            x + at / row * apart, z + at % row * apart, to, at % 3 == 0 ? slow_speed : usual_speed
        );
}

std::unique_ptr<Field> make_field(Scene scene, int32_t units) {
    auto field = std::make_unique<Field>();
    // A gap four cells wide in a wall across the map.
    if (scene == Scene::gap) {
        field->ground.fill(80, 83, 0, 77, 0);
        field->ground.fill(80, 83, 82, side - 1, 0);
    }
    if (scene == Scene::meeting) {
        add_group(*field, (units + 1) / 2, 4, 56, {150, 80});
        add_group(*field, units / 2, 110, 56, {8, 80});
    } else {
        add_group(*field, units, 4, 56, {150, 80});
    }
    field->start();
    return field;
}

/// Groups of each size get whole, clear routes, spread out, on any thread.
void groups_find_their_routes() {
    for (const auto scene : {Scene::open, Scene::gap, Scene::meeting})
        for (const int32_t units : {1, 12, 100, 250}) {
            auto crowd = make_field(scene, units);
            auto threaded = make_field(scene, units);
            auto alone = make_field(scene, units);
            threaded->threaded = true;
            crowd->serve_all();
            threaded->serve_all();
            alone->serve_alone();
            for (size_t slot = 1; slot < crowd->movers.size(); ++slot) {
                CHECK(crowd->movers[slot]->route == threaded->movers[slot]->route);
                CHECK(crowd->movers[slot]->served_tick == threaded->movers[slot]->served_tick);
            }
            const auto with = shape_of(*crowd), without = shape_of(*alone);
            std::printf(
                "scene %d, %3d units: busiest cell %d (alone %d), both ways %d (%d), steps %lld "
                "(%lld), expanded %u (%u)\n",
                static_cast<int>(scene),
                units,
                with.busiest,
                without.busiest,
                with.both_ways,
                without.both_ways,
                static_cast<long long>(with.steps),
                static_cast<long long>(without.steps),
                crowd->expanded,
                alone->expanded
            );
            CHECK(with.found == static_cast<uint32_t>(units) && with.found >= without.found);
            CHECK(with.clear && with.complete && without.clear && without.complete);
            const bool meets = scene == Scene::meeting;
            CHECK(with.steps * 100 <= without.steps * (meets ? 130 : 115));
            CHECK(crowd->expanded <= alone->expanded * (meets ? 6 : 4));
            // One unit pays for nobody, and gets the route it gets alone.
            if (units == 1)
                CHECK(with.steps == without.steps && crowd->expanded == alone->expanded);
            // A big group leaves the one line all its units would take; a
            // gap holds them together.
            if (units >= 100 && scene == Scene::open)
                CHECK(with.busiest * 10 <= without.busiest * 7);
            if (units >= 100 && meets)
                CHECK(with.both_ways * 10 <= without.both_ways * 7);

            // Every booking is given back once the units have walked their routes.
            CHECK(crowd->booked(0) != 0);
            for (size_t slot = 1; slot < crowd->movers.size(); ++slot) {
                auto& mover = *crowd->movers[slot];
                mover.navigation.flags = 0;
                mover.navigation.count = 0;
            }
            for (int ticks = 0; ticks < 4; ++ticks)
                crowd->step();
            CHECK(crowd->booked(0) == 0);
        }
}

/// The charge, the raised weight and the bookings of a small, slow and fast unit.
void the_crowd_costs_what_it_should() {
    CHECK(crowd_amount(0) == 12 && crowd_amount(usual_speed) == 4 && crowd_amount(slow_speed) == 8);
    CHECK(crowd_amount(1) == 12 && crowd_amount(0x100000) == 2);
    CHECK(crowd_care(usual_speed) == 16 && crowd_care(0) == 8 && crowd_care(0x100000) == 40);
    CHECK(line_direction(0, 0) == 0 && line_direction(0, -5) == 0 && line_direction(-3, -3) == 1);
    CHECK(line_direction(9, 4) == 6 && line_direction(9, 5) == 5 && line_direction(-2, 9) == 4);
    CHECK(crowd_block(5, 2) == 3 && crowd_block(-1, 1) == -1);

    constexpr int32_t blocks = 32;
    std::vector<uint16_t> counts(blocks * blocks * crowd_directions);
    const CrowdCounts crowd{counts.data(), blocks, blocks};
    const CrowdView view{counts.data(), blocks, blocks, 2, 2, crowd_care(usual_speed)};
    // East along row 20, cells 4 to 44: middle at (20 + 1) / 2 blocks.
    const std::array<RoutePoint, 2> points{{{80, 336}, {720, 336}}};
    auto route = booked_route(points, 2, 2, 4, 0);
    CHECK(route.corners[0][0] == 4 && route.corners[0][1] == 20 && route.corners[1][0] == 44);
    CHECK(booked_route_valid(route));
    book_route(crowd, route);
    // One usual unit's route: 2 to follow or cross, 24 to go against.
    CHECK(crowd_charge(view, 20, 20, 6) == 2 && crowd_charge(view, 20, 20, 0) == 2);
    CHECK(crowd_charge(view, 20, 20, 2) == 24 && crowd_charge(view, 20, 20, 1) == 24);
    // Half of that beside it, nothing past that or off the map.
    CHECK(crowd_charge(view, 20, 22, 2) == 12 && crowd_charge(view, 20, 24, 2) == 0);
    CHECK(crowd_charge(view, -8, 20, 2) == 0 && crowd_charge(view, 20, 200, 2) == 0);
    CHECK(crowd_charge({}, 20, 20, 2) == 0);
    // The estimate rises by the charge a step costs on the way: 2 in 16.
    CHECK(crowd_weight(view, base_weight, {4, 20}, {44, 20}) == base_weight + base_weight / 8);
    CHECK(crowd_weight(view, base_weight, {4, 20}, {8, 20}) == base_weight);
    for (int more = 0; more < 40; ++more)
        book_route(crowd, route);
    CHECK(crowd_charge(view, 20, 20, 6) == 24 && crowd_charge(view, 20, 20, 2) == 288);
    CHECK(crowd_weight(view, base_weight, {4, 20}, {44, 20}) == crowd_weight_limit);
    for (int more = 0; more < 40; ++more) {
        auto again = route;
        give_back_route(crowd, again);
    }

    // The unit walks: what lies behind it is free, what lies before it is not.
    Navigation navigation;
    navigation.count = 2;
    navigation.points[0] = points[0];
    navigation.points[1] = points[1];
    follow_route(crowd, route, &navigation, {24, 20});
    CHECK(crowd_charge(view, 12, 20, 6) == 0 && crowd_charge(view, 30, 20, 6) == 2);
    CHECK(route.step == 20);
    // It gets another route: all is given back.
    navigation.points[1] = {720, 400};
    follow_route(crowd, route, &navigation, {24, 20});
    CHECK(route.count == 0);
    CHECK(std::all_of(counts.begin(), counts.end(), [](uint16_t count) { return count == 0; }));
}

/// Two lines take the place of a staircase, unless the ground or the turn forbids it.
void needless_corners_go() {
    struct Bed {
        std::array<std::array<int32_t, 32>, 32> costs{};
    } bed;

    const EntryCosts costs{
        &bed, [](const void* context, int32_t x, int32_t z, uint32_t) -> int32_t {
            return static_cast<const Bed*>(context)
                ->costs[static_cast<size_t>(z)][static_cast<size_t>(x)];
        }
    };
    const auto staircase = [] {
        RouteCornerList route;
        for (const auto corner : {
                 oa::sim::ai_shared::RouteCell{2, 2},
                 {6, 2},
                 {8, 4},
                 {12, 4},
                 {14, 6},
                 {20, 6},
             })
            route.corners[route.count++] = corner;
        return route;
    };
    constexpr uint8_t east = 6;
    auto route = staircase();
    straighten_route(costs, east, route);
    CHECK(route.count == 3 && route.corners[0] == (oa::sim::ai_shared::RouteCell{2, 2}));
    // Facing east, the straight line comes first.
    CHECK(route.corners[1] == (oa::sim::ai_shared::RouteCell{16, 2}));
    CHECK(route.corners[2] == (oa::sim::ai_shared::RouteCell{20, 6}));

    // Blocked or bad ground on both two-line ways keeps the route round it.
    for (const int32_t cost : {-1, 30}) {
        bed.costs = {};
        bed.costs[2][13] = bed.costs[5][5] = cost;
        route = staircase();
        const auto before = route.corners;
        straighten_route(costs, east, route);
        CHECK(route.count >= 3);
        for (uint32_t at = 0; at + 1 < route.count; ++at)
            CHECK(route.corners[at] != route.corners[at + 1]);
        CHECK(route.corners[route.count - 1] == before[5]);
        // No leg crosses the spoilt cells.
        for (uint32_t at = 0; at + 1 < route.count; ++at) {
            const auto from = route.corners[at], to = route.corners[at + 1];
            const auto direction = line_direction(to.x - from.x, to.y - from.y);
            for (int32_t step = 1; step <= line_steps(to.x - from.x, to.y - from.y); ++step)
                CHECK(
                    costs.enter(
                        &bed,
                        from.x + search_direction_x[direction] * step,
                        from.y + search_direction_z[direction] * step,
                        direction
                    ) == 0
                );
        }
    }
    // A route that crosses blocked ground itself is left alone.
    bed.costs = {};
    bed.costs[2][4] = -1;
    route = staircase();
    straighten_route(costs, east, route);
    CHECK(route.count == 6);
}

/// 64 units a tick, new ones first, then on from where the last tick stopped.
void a_tick_serves_units_in_turn() {
    Field field;
    for (int32_t at = 0; at < 150; ++at)
        (void)field.add(4 + at % 15 * 3, 4 + at / 15 * 3, {100, 100}, usual_speed);
    field.start();
    // The first ten ask again; they wait for the others.
    for (uint32_t slot = 1; slot <= 10; ++slot)
        field.movers[slot]->navigation.last_search_tick = 1;
    const auto first = field.tick + 1;
    field.step();
    CHECK(field.searches.counts().waiting == 150 && field.searches.counts().begun == 64);
    field.step();
    field.step();
    CHECK(field.searches.counts().begun == 22);
    CHECK(field.movers[11]->served_tick == first && field.movers[74]->served_tick == first);
    CHECK(field.movers[75]->served_tick == first + 1);
    CHECK(field.movers[139]->served_tick == first + 2 && field.movers[1]->served_tick == first + 2);

    // A search again waits 60 ticks; a route that ran out does not wait.
    auto& mover = *field.movers[20];
    mover.navigation.flags = search_pending_flag;
    const auto deliveries = mover.deliveries;
    field.step();
    CHECK(mover.deliveries == deliveries);
    mover.navigation.count = 1;
    mover.blocked = true;
    field.step();
    CHECK(mover.deliveries == deliveries);
    mover.blocked = false;
    field.step();
    CHECK(mover.deliveries == deliveries + 1);

    // A new goal for a unit on its way is served at once.
    field.searches.goal_changes(field.access(), 20, mover.navigation, &mover.goal, field.tick);
    CHECK(mover.navigation.last_search_tick == 0);
    mover.navigation.last_search_tick = field.tick - 1;
    field.searches.goal_changes(field.access(), 20, mover.navigation, &mover.goal, field.tick);
    CHECK(mover.navigation.last_search_tick == field.tick - 1);
}

/// A tick whose searches expand too much leaves the rest for the next.
void a_tick_stops_at_its_bound() {
    Field field;
    // Every goal lies in a closed box, so a search opens the whole map.
    field.ground.fill(100, 120, 100, 100, 0);
    field.ground.fill(100, 120, 120, 120, 0);
    field.ground.fill(100, 100, 100, 120, 0);
    field.ground.fill(120, 120, 100, 120, 0);
    for (int32_t at = 0; at < 20; ++at)
        (void)field.add(4 + at * 3, 4, {110, 110}, usual_speed);
    field.start();
    field.step();
    const auto counts = field.searches.counts();
    if (counts.begun < 20) {
        CHECK(counts.expanded >= group_expansion_limit);
        const auto& left = *field.movers[counts.begun + 1];
        CHECK(left.deliveries == 0 && left.navigation.last_search_tick == 0);
        field.step();
        CHECK(left.deliveries == 1);
    } else {
        CHECK(counts.expanded < group_expansion_limit);
    }
}

/// A unit that stands still blocks the others' searches and not its own.
void a_standing_unit_blocks_only_the_others() {
    struct Occupied : Ground {
        const Field* field{};

        uint8_t classify_cell(int32_t x, int32_t z) override {
            for (const auto& mover : field->movers)
                if (mover && field->map && mover->changed_tick < field->map->projection_tick() &&
                    std::abs(mover->unit->record.cell_x - x) < footprint &&
                    std::abs(mover->unit->record.cell_z - z) < footprint)
                    return 0;
            return Ground::classify_cell(x, z);
        }
    } occupied;

    Field field;
    occupied.field = &field;
    // Settled before the last projection, and since it.
    (void)field.add(20, 20, {60, 20}, usual_speed);
    (void)field.add(20, 40, {60, 40}, usual_speed);
    field.map = std::make_unique<MovementMap>(side, side, footprint, footprint, occupied);
    field.searches.allocate(3, side, side, 25);
    field.movers[1]->changed_tick = 10;
    field.movers[2]->changed_tick = 65;
    field.tick = 90;
    uint32_t mark = field.tick;
    field.map->prepare_search({}, mark, {}, field.tick);
    field.map->refresh({0, uint32_t{side} | uint32_t{side} << 16});
    CHECK(field.map->cell(20, 20) == 0 && field.map->cell(20, 40) == 3);
    field.tick = 199;
    field.step();
    for (uint32_t slot = 1; slot <= 2; ++slot)
        CHECK(field.movers[slot]->route.size() >= 2);
    CHECK(field.map->cell(20, 20) == 0 && field.map->cell(20, 40) == 0);
}

/// What a save keeps brings the bookings, the turns and the next ticks back.
void a_save_brings_the_searches_back() {
    auto field = make_field(Scene::meeting, 100);
    field->step();
    const auto turns = field->searches.turn_bytes();
    const auto routes = field->searches.route_bytes();
    GroupSearches other;
    other.allocate(static_cast<uint32_t>(field->movers.size()), side, side, 25);
    CHECK(other.restore_turns(turns) && other.restore_routes(routes));
    CHECK(std::equal(turns.begin(), turns.end(), other.turn_bytes().begin()));
    const auto before = field->searches.crowd(0), after = other.crowd(0);
    CHECK(after.counts != nullptr);
    CHECK(
        std::equal(
            before.counts,
            before.counts + before.columns * before.rows * int32_t{crowd_directions},
            after.counts
        )
    );
    std::vector<uint8_t> spoilt(routes.begin(), routes.end());
    // The first unit's corner count.
    spoilt[92 + 4 + 80] = 40;
    CHECK(!other.restore_routes(spoilt) && !other.restore_routes(routes.first(8)));
    CHECK(!other.restore_turns(turns.first(1)));
}

} // namespace

int main() {
    the_crowd_costs_what_it_should();
    needless_corners_go();
    a_tick_serves_units_in_turn();
    a_tick_stops_at_its_bound();
    a_standing_unit_blocks_only_the_others();
    a_save_brings_the_searches_back();
    groups_find_their_routes();
    return failures == 0 ? 0 : 1;
}
