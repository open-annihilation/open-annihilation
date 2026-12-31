// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/shared_routes.hpp"
#include "../src/footprint_segment.hpp"
#include "oa/sim/ground_orders/orders.hpp"
#include "oa/sim/spatial_state/cell_classifier.hpp"
#include "oa/base/game_math.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <span>
#include <vector>

using namespace oa::sim::ground_orders;

namespace {
int failures{};
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x)) {                                                                                \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                           \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

struct Grid {
    uint32_t width, height;
    std::vector<uint8_t> cells;
    uint64_t queries{};

    explicit Grid(uint32_t w, uint32_t h) : width(w), height(h), cells(w * h, 1) {}

    FlowSampler sampler() {
        return {this, [](void* p, uint32_t klass, uint32_t, int32_t x, int32_t z) -> uint8_t {
                    auto& g = *static_cast<Grid*>(p);
                    ++g.queries;
                    const auto footprint = klass + 1;
                    if (x < 0 || z < 0 || static_cast<uint32_t>(x) + footprint > g.width ||
                        static_cast<uint32_t>(z) + footprint > g.height)
                        return 0;
                    for (uint32_t dz = 0; dz < footprint; ++dz)
                        for (uint32_t dx = 0; dx < footprint; ++dx)
                            if (!g.cells
                                     [(static_cast<uint32_t>(z) + dz) * g.width +
                                      static_cast<uint32_t>(x) + dx])
                                return 0;
                    return 1;
                }};
    }
};

oa::Unit unit_at(int16_t x, int16_t z, int16_t footprint = 1) {
    oa::Unit unit{};
    unit.cell_x = x;
    unit.cell_z = z;
    unit.footprint_x = unit.footprint_z = footprint;
    unit.position.x = (x * 16 + footprint * 8) << 16;
    unit.position.z = (z * 16 + footprint * 8) << 16;
    return unit;
}

Goal circle(int16_t x, int16_t z) {
    Goal goal;
    goal.cell = {x, z};
    return goal;
}

FlowContext context(uint32_t klass = 0, uint32_t revision = 0) {
    return {klass, 0, revision, 0, klass + 1, klass + 1};
}

FlowResult query(
    FlowCache& cache,
    Grid& grid,
    const oa::Unit& unit,
    const Goal& goal,
    FlowContext ctx = context()
) {
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    const auto result = cache.route(ctx, unit, goal, points, count, grid.sampler());
    CHECK(
        (result == FlowResult::ready && count >= 2) || (result != FlowResult::ready && count == 0)
    );
    return result;
}

void finish(FlowCache& cache, Grid& grid, uint32_t revision = 0, uint32_t first_tick = 1) {
    for (uint32_t tick = first_tick; tick < first_tick + 39; ++tick)
        cache.advance(tick, revision, grid.sampler());
}

// The ordered per-plot implementation before footprint coalescing. Keep this
// independent of the new rectangle classifier so it remains a useful reference.
bool ordered_static_flow_passable(
    const oa::sim::spatial_state::CellClassifier& movement,
    int32_t x,
    int32_t z,
    const oa::sim::spatial_state::World& world
) {
    if (x < 0 || z < 0 || movement.footprint_x <= 0 || movement.footprint_z <= 0 ||
        uint64_t{static_cast<uint32_t>(x)} + static_cast<uint32_t>(movement.footprint_x) >=
            world.terrain_width ||
        uint64_t{static_cast<uint32_t>(z)} + static_cast<uint32_t>(movement.footprint_z) >=
            world.terrain_height)
        return false;
    auto classifier = movement;
    classifier.occupancy_before_tick = 0;
    for (int32_t row = 0; row < classifier.footprint_z; ++row)
        for (int32_t column = 0; column < classifier.footprint_x; ++column)
            if (oa::sim::spatial_state::classify_movement_plot(
                    classifier, x + column, z + row, world
                ) == 0)
                return false;
    return true;
}

void static_sampler_matches_full_classifier_passability() {
    namespace spatial = oa::sim::spatial_state;
    // A blocking marker word (a reserved word other than a continuation).
    constexpr uint16_t blocking = 0xfffc;
    spatial::World world;
    world.terrain_width = world.terrain_height = 16;
    world.plots.resize(256);
    std::vector<oa::MapPlot> cells(256);
    world.map_plots = cells;
    std::array<spatial::Unit, 3> units{};
    world.units = units;
    world.sea_level = 20;
    units[1].object_present = true; // mobiles are ignored, including old ones
    units[1].object_tick = 0;
    units[2].object_present = false; // structures still block
    spatial::CellClassifier movement{1, 1, 10, -10, 6, 3, 8, 4, 0};
    for (uint32_t variant = 0; variant < 5; ++variant) {
        for (uint32_t i = 0; i < world.plots.size(); ++i) {
            auto& plot = world.plots[i];
            auto& cell = cells[i];
            plot = {};
            cell = {};
            cell.low_height = static_cast<uint8_t>(variant == 2 ? 8 + i % 25 : 20);
            cell.high_height = static_cast<uint8_t>(cell.low_height + (variant == 2 ? i % 10 : 0));
            cell.feature = variant == 1 && i % 17 == 0 ? blocking : spatial::no_feature;
            plot.ground = variant == 3 && i % 19 == 0 ? 1 : variant == 4 && i % 23 == 0 ? 2 : 0;
        }
        for (int16_t width = 1; width <= 8; ++width)
            for (int16_t depth = 1; depth <= 8; ++depth) {
                movement.footprint_x = width;
                movement.footprint_z = depth;
                for (int32_t z = -1; z <= 16; ++z)
                    for (int32_t x = -1; x <= 16; ++x) {
                        CHECK(
                            static_flow_passable(movement, x, z, world) ==
                            ordered_static_flow_passable(movement, x, z, world)
                        );
                        CHECK(
                            static_flow_passable(movement, x, z, world) ==
                            (spatial::classify_movement_cell(movement, x, z, world) != 0)
                        );
                    }
            }
    }
    // A slow first plot (class1) must not hide a later blocked plot (class0).
    for (auto& plot : world.plots)
        plot = {};
    for (auto& cell : cells) {
        cell = {};
        cell.feature = spatial::no_feature;
        cell.low_height = cell.high_height = 20;
    }
    movement.footprint_x = movement.footprint_z = 2;
    cells[2 * 16 + 2].high_height = 24;
    CHECK(spatial::classify_movement_plot(movement, 2, 2, world) == 1);
    CHECK(static_flow_passable(movement, 2, 2, world));
    cells[2 * 16 + 3].feature = blocking;
    CHECK(!ordered_static_flow_passable(movement, 2, 2, world));
    CHECK(!static_flow_passable(movement, 2, 2, world));
}

/// Uses the real spatial classifier behind the same knowledge-first boundary as
/// the match sampler, recording each externally visible sampler call in order.
struct SpatialFlowSampler {
    oa::sim::spatial_state::World world;
    std::vector<oa::MapPlot> cells; // the canonical plots `world` views
    std::array<oa::sim::spatial_state::Unit, 3> units{};
    oa::sim::spatial_state::CellClassifier movement;
    std::array<uint16_t, 32 * 32> sight{};
    bool ordered{};
    uint64_t static_calls{}, unknown_calls{};
    std::vector<std::array<int64_t, 5>> trace;

    SpatialFlowSampler(int16_t footprint, bool old)
        : movement{footprint, footprint, 10, -10, 6, 3, 8, 4, 99}, ordered(old) {
        world.terrain_width = world.terrain_height = 64;
        world.sea_level = 20;
        world.units = units;
        world.plots.resize(64 * 64);
        cells.resize(64 * 64);
        world.map_plots = cells;
        units[1].object_present = true;
        units[2].object_present = false;
        sight.fill(1);
        for (uint32_t z = 0; z < 64; ++z)
            for (uint32_t x = 0; x < 64; ++x) {
                auto& plot = world.plots[z * 64 + x];
                auto& cell = cells[z * 64 + x];
                cell.low_height = 20;
                cell.high_height = static_cast<uint8_t>(20 + ((x + z) % 17 == 0 ? 4 : 0));
                // A blocking marker word, or no feature.
                cell.feature = x == 32 && (z < 20 || z > 42) ? 0xfffc : 0xffff;
                if (x == 20 && z == 20)
                    plot.ground = 1; // A mobile remains passable at static tick0.
                if (x == 30 && z == 10)
                    plot.ground = 2;
            }
        for (uint32_t z = 0; z < 8; ++z)
            for (uint32_t x = 0; x < 8; ++x)
                sight[z * 32 + x] = 0;
        cells[4 * 64 + 4].feature = 0xfffc; // Hidden, never queried.
    }

    FlowSampler sampler() {
        return {
            this, [](void* p, uint32_t klass, uint32_t player, int32_t x, int32_t z) {
                auto& self = *static_cast<SpatialFlowSampler*>(p);
                uint8_t result = 0;
                if (klass == 0 && player == 0 && x >= 0 && z >= 0 && x < 64 && z < 64) {
                    const auto sx = (self.movement.footprint_x >> 2) + (x >> 1);
                    const auto sz = (self.movement.footprint_z >> 2) + (z >> 1);
                    if (sx < 32 && sz < 32) {
                        if ((self.sight[static_cast<size_t>(sz) * 32 + sx] & 1) == 0) {
                            ++self.unknown_calls;
                            result = 2;
                        } else {
                            ++self.static_calls;
                            result =
                                self.ordered
                                    ? ordered_static_flow_passable(self.movement, x, z, self.world)
                                    : static_flow_passable(self.movement, x, z, self.world);
                        }
                    }
                }
                self.trace.push_back({klass, player, x, z, result});
                return result;
            }
        };
    }

    void clear_observations() {
        trace.clear();
        static_calls = unknown_calls = 0;
    }
};

/// Coalescing must not change callers, budgets, persisted frontiers or guides.
void spatial_sampler_coalescing_preserves_cache_and_resume() {
    for (int16_t footprint = 1; footprint <= 8; ++footprint) {
        SpatialFlowSampler old(footprint, true), fresh(footprint, false), resumed(footprint, false);
        for (auto* sampler : {&old, &fresh, &resumed}) {
            const auto callback = sampler->sampler();
            CHECK(callback.cell(callback.context, 0, 0, 4, 4) == 2);
            CHECK(sampler->static_calls == 0 && sampler->unknown_calls == 1);
            sampler->clear_observations();
        }
        constexpr uint32_t quota = 4096;
        FlowCache before(64, 64, {1, 1024, 256, quota});
        FlowCache after(64, 64, {1, 1024, 256, quota});
        FlowCache loaded(64, 64, {1, 1024, 256, quota});
        const auto ctx = FlowContext{0, 0, 0, 0, uint32_t(footprint), uint32_t(footprint)};
        const auto unit = unit_at(8, 8, footprint);
        const auto goal = circle(48, 48);
        bool has_load = false, ready = false, exhausted = false;
        uint64_t route_probes = 0;
        const auto equal_state = [&] {
            CHECK(
                std::equal(
                    before.state_bytes().begin(),
                    before.state_bytes().end(),
                    after.state_bytes().begin()
                )
            );
            if (has_load)
                CHECK(
                    std::equal(
                        after.state_bytes().begin(),
                        after.state_bytes().end(),
                        loaded.state_bytes().begin()
                    )
                );
            CHECK(old.trace == fresh.trace);
            CHECK(old.static_calls == fresh.static_calls);
            CHECK(old.unknown_calls == fresh.unknown_calls);
            if (has_load) {
                CHECK(fresh.trace == resumed.trace);
                CHECK(fresh.static_calls == resumed.static_calls);
                CHECK(fresh.unknown_calls == resumed.unknown_calls);
            }
            old.clear_observations();
            fresh.clear_observations();
            resumed.clear_observations();
        };
        const auto route = [&] {
            std::array<RoutePoint, navigation_capacity> a{}, b{}, c{};
            uint32_t ac{}, bc{}, cc{};
            const auto ar = before.route(ctx, unit, goal, a, ac, old.sampler());
            const auto br = after.route(ctx, unit, goal, b, bc, fresh.sampler());
            CHECK(ar == br && ac == bc && a == b);
            if (has_load) {
                const auto cr = loaded.route(ctx, unit, goal, c, cc, resumed.sampler());
                CHECK(br == cr && bc == cc && b == c);
            }
            ready |= br == FlowResult::ready;
            route_probes += fresh.trace.size();
            equal_state();
            return br;
        };
        (void)route();
        (void)route();
        for (uint32_t tick = 1; tick <= 40; ++tick) {
            before.advance(tick, 0, old.sampler());
            after.advance(tick, 0, fresh.sampler());
            if (has_load)
                loaded.advance(tick, 0, resumed.sampler());
            equal_state();
            (void)route();
            if (tick == 1) {
                CHECK(loaded.restore(after.state_bytes()));
                has_load = true;
                equal_state();
            }
        }
        CHECK(ready);
        // Repeated extraction spends the same finite sampler quota. Parent
        // traversal credits may consume quota without invoking the sampler.
        route_probes = 0;
        for (uint32_t i = 0; i < 256; ++i) {
            const auto prior = after.counters();
            // route() compares full saved counters and every query origin.
            const auto result = route();
            exhausted |= result == FlowResult::pending;
            CHECK(after.counters().requests == prior.requests + 1);
        }
        CHECK(route_probes <= quota);
        CHECK(exhausted);
        before.advance(41, 0, old.sampler());
        after.advance(41, 0, fresh.sampler());
        loaded.advance(41, 0, resumed.sampler());
        equal_state();
        CHECK(route() == FlowResult::ready);
    }
}

void shared_cohort_and_budget() {
    Grid grid(128, 128);
    FlowCache cache(128, 128, {4, 4096, 128});
    const auto goal = circle(112, 112);
    CHECK(query(cache, grid, unit_at(8, 8), goal) == FlowResult::fallback);
    CHECK(query(cache, grid, unit_at(9, 8), goal) == FlowResult::pending);
    for (uint32_t tick = 1; tick <= 4; ++tick) {
        const auto before = cache.counters();
        cache.advance(tick, 0, grid.sampler());
        const auto after = cache.counters();
        CHECK(after.cells_cleared - before.cells_cleared <= 65'536);
        CHECK(after.cells_expanded - before.cells_expanded <= 128);
    }
    finish(cache, grid);
    uint32_t tick = 40;
    for (uint32_t i = 0; i < 1000; ++i) {
        const auto unit =
            unit_at(static_cast<int16_t>(4 + i % 24), static_cast<int16_t>(4 + (i / 24) % 24));
        const auto arrival =
            circle(static_cast<int16_t>(96 + i % 24), static_cast<int16_t>(96 + (i / 24) % 24));
        auto result = query(cache, grid, unit, arrival);
        if (result == FlowResult::pending) {
            cache.advance(++tick, 0, grid.sampler());
            result = query(cache, grid, unit, arrival);
        }
        CHECK(result == FlowResult::ready);
    }
    const auto stats = cache.counters();
    CHECK(stats.fields_started == 1 && stats.hits == 1000);
    CHECK(stats.cells_expanded == 4096 && stats.cells_cleared == 4096);
    // One reverse traversal replaces 1,000 independent traversals of the
    // same 16,384-cell map. Also bound actual edge-classifier calls.
    CHECK(grid.queries < 500000);
    std::printf(
        "shared-cohort: 1000 routes, %llu shared expansions, %llu cell probes\n",
        static_cast<unsigned long long>(stats.cells_expanded),
        static_cast<unsigned long long>(grid.queries)
    );
}

void open_routes_keep_heading_and_individual_destinations() {
    Grid grid(400, 400);
    FlowCache cache(400, 400, {2, 80'000, 2048});
    const auto seed = circle(200, 200);
    (void)query(cache, grid, unit_at(40, 200), seed);
    (void)query(cache, grid, unit_at(41, 200), seed);
    finish(cache, grid);
    constexpr std::array<std::array<int16_t, 2>, 4> starts{
        {{40, 200}, {360, 200}, {200, 40}, {200, 360}}
    };
    for (const auto& start : starts) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        CHECK(
            cache.route(
                context(), unit_at(start[0], start[1]), seed, points, count, grid.sampler()
            ) == FlowResult::ready
        );
        CHECK(count == 2);
        CHECK(points[1] == (RoutePoint{3208, 3208}));
    }
    // A neighbour's field must not pull this unit toward the first unit's
    // arrival row when its own horizontal route is completely clear.
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(
        cache.route(context(), unit_at(40, 208), circle(216, 208), points, count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(count == 2);
    CHECK(points[0][1] == points[1][1]);
    CHECK(points[1] == (RoutePoint{3464, 3336}));
}

void blocked_lane_detours_are_symmetric_and_bounded() {
    const auto measure = [](int16_t from_x, int16_t to_x) {
        Grid grid(128, 128);
        for (uint32_t z = 48; z <= 80; ++z)
            grid.cells[z * 128 + 48] = 0;
        FlowCache cache(128, 128);
        const auto start = unit_at(from_x, 64);
        const auto goal = circle(to_x, 64);
        (void)query(cache, grid, start, goal);
        (void)query(cache, grid, start, goal);
        finish(cache, grid);
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        CHECK(
            cache.route(context(), start, goal, points, count, grid.sampler()) == FlowResult::ready
        );
        CHECK(count >= 2 && points[count - 1] == (RoutePoint{int16_t(to_x * 16 + 8), 1032}));
        double length = 0;
        for (uint32_t i = 0; i < count; ++i) {
            CHECK(std::abs(int32_t{points[i][1]} - 1032) <= 320);
            if (i != 0)
                length += std::hypot(
                    double(points[i][0] - points[i - 1][0]), double(points[i][1] - points[i - 1][1])
                );
        }
        CHECK(length <= 1850);
        return length;
    };
    // Direct visibility is blocked in both directions. A region's BFS tie
    // order must not send only the west bank far south before the choke.
    // Both banks lie in one 96-cell region, so each direction tests the
    // goal's visibility from every node and returns its whole route.
    const auto eastbound = measure(8, 88), westbound = measure(88, 8);
    CHECK(std::abs(eastbound - westbound) < 1.0);
    std::printf(
        "wall-route: east %.3f, west %.3f footprint cells\n", eastbound / 16, westbound / 16
    );
}

void own_destination_can_cross_a_region_split() {
    Grid grid(64, 64);
    for (uint32_t z = 0; z < 64; ++z)
        grid.cells[z * 64 + 42] = 0;
    FlowCache cache(64, 64);
    const auto seed = circle(52, 40);
    (void)query(cache, grid, unit_at(52, 8), seed);
    (void)query(cache, grid, unit_at(53, 8), seed);
    finish(cache, grid);
    // Both goals key the same 96-cell region, but lie in disconnected rooms.
    // A directly reachable own goal still has a valid route.
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(
        cache.route(context(), unit_at(36, 8), circle(36, 52), points, count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(count == 2);
    CHECK(points[1] == (RoutePoint{584, 840}));
}

void multiple_fields_clear_with_a_separate_byte_budget() {
    Grid grid(1056, 192);
    FlowCache cache(1056, 192);
    const auto unit = unit_at(8, 8);
    // Each destination lies in its own 96-cell region and starts its own field.
    for (int16_t i = 0; i < 22; ++i) {
        const auto goal = circle(
            static_cast<int16_t>(16 + (i % 11) * 96), static_cast<int16_t>(16 + (i / 11) * 96)
        );
        CHECK(query(cache, grid, unit, goal) == FlowResult::fallback);
        CHECK(query(cache, grid, unit, goal) == FlowResult::pending);
    }
    CHECK(cache.counters().fields_started == 22);
    // Twenty-two fields of 528x96 nodes need 18 ticks of 65,536 bytes.
    for (uint32_t tick = 1; tick <= 18; ++tick) {
        const auto before = cache.counters();
        cache.advance(tick, 0, grid.sampler());
        const auto after = cache.counters();
        CHECK(after.cells_cleared - before.cells_cleared <= 65'536);
        CHECK(after.cells_expanded - before.cells_expanded <= 2048);
        cache.advance(tick, 0, grid.sampler());
        CHECK(cache.counters().cells_cleared == after.cells_cleared);
    }
    CHECK(cache.counters().cells_cleared == 22 * 528 * 96);
    CHECK(cache.counters().cells_expanded > 0);
}

void narrow_choke_and_mixed_footprints() {
    Grid grid(64, 64);
    // A one-cell passage at z=29 lies between the two-cell rows and has no
    // coarse connection. Full search remains available instead of silently
    // returning an invalid corridor.
    for (uint32_t z = 0; z < 64; ++z)
        if (z != 29)
            grid.cells[z * 64 + 30] = 0;
    FlowCache cache(64, 64, {4, 4096, 1024});
    const auto goal = circle(52, 28);
    CHECK(query(cache, grid, unit_at(8, 28), goal) == FlowResult::fallback);
    CHECK(query(cache, grid, unit_at(9, 28), goal) == FlowResult::pending);
    finish(cache, grid);
    CHECK(query(cache, grid, unit_at(8, 28), goal) == FlowResult::fallback);
    // A broad on-grid passage allows 1x1, but a separate 2x2 field must not
    // reuse that route through a one-cell gap.
    grid.cells[29 * 64 + 30] = 0;
    grid.cells[28 * 64 + 30] = 1;
    cache.advance(40, 1, grid.sampler());
    // A new clear direct connection is usable before the retained tree refreshes.
    CHECK(query(cache, grid, unit_at(8, 28), goal, context(0, 1)) == FlowResult::ready);
    CHECK(query(cache, grid, unit_at(8, 28, 2), goal, context(1, 1)) == FlowResult::fallback);
    CHECK(query(cache, grid, unit_at(10, 28, 2), goal, context(1, 1)) == FlowResult::pending);
    finish(cache, grid, 1, 41);
    CHECK(query(cache, grid, unit_at(8, 28, 2), goal, context(1, 1)) == FlowResult::fallback);
}

void revisions_and_restore_pending() {
    Grid grid(64, 64);
    FlowCache first(64, 64, {2, 2048, 128}), resumed(64, 64, {2, 2048, 128});
    const auto unit = unit_at(8, 8);
    const auto goal = circle(52, 52);
    (void)query(first, grid, unit, goal);
    (void)query(first, grid, unit, goal);
    first.advance(1, 0, grid.sampler());
    // The 1,024-node frontier is still building when it is saved.
    CHECK(resumed.restore(first.state_bytes()));
    for (uint32_t tick = 2; tick < 30; ++tick) {
        first.advance(tick, 0, grid.sampler());
        resumed.advance(tick, 0, grid.sampler());
        CHECK(
            std::equal(
                first.state_bytes().begin(),
                first.state_bytes().end(),
                resumed.state_bytes().begin()
            )
        );
    }
    CHECK(resumed.restore(first.state_bytes()));
    CHECK(query(first, grid, unit, goal) == FlowResult::ready);
    // A new visible obstacle is rejected even without a knowledge revision.
    // The field is kept and marked for the bounded refresh.
    for (uint32_t z = 0; z < 64; ++z)
        grid.cells[z * 64 + 30] = 0;
    CHECK(query(first, grid, unit, goal) == FlowResult::fallback);
    CHECK(first.counters().invalidations == 0);
    constexpr size_t first_dirty = 128 + 64 * 48 + 72;
    CHECK(first.state_bytes()[first_dirty] == 1);
    first.advance(30, 1, grid.sampler());
    // The repeated destination keeps its field across the revision. The
    // retained tree refuses the wall until the refresh at tick 90 rebuilds
    // the field without a new admission.
    CHECK(query(first, grid, unit, goal, context(0, 1)) == FlowResult::fallback);
    CHECK(first.counters().fields_started == 1);
    for (uint32_t tick = 31; tick <= 90; ++tick)
        first.advance(tick, 1, grid.sampler());
    CHECK(first.counters().fields_started == 2 && first.counters().invalidations == 1);
    CHECK(query(first, grid, unit, goal, context(0, 1)) == FlowResult::pending);
    finish(first, grid, 1, 91);
    CHECK(query(first, grid, unit, goal, context(0, 1)) == FlowResult::fallback);
    std::vector<uint8_t> broken(first.state_bytes().begin(), first.state_bytes().end());
    broken[0] ^= 1;
    const std::vector<uint8_t> before(resumed.state_bytes().begin(), resumed.state_bytes().end());
    CHECK(!resumed.restore(broken));
    CHECK(std::equal(before.begin(), before.end(), resumed.state_bytes().begin()));
}

/// Keeps useful trees and repeated-goal admission after unrelated map changes.
void unrelated_revisions_keep_complete_routes_and_admissions() {
    Grid grid(128, 128);
    FlowCache cache(128, 128);
    // The two destinations lie in different 96-cell regions.
    const auto first_goal = circle(52, 52), second_goal = circle(112, 12);
    const auto first_unit = unit_at(8, 8), second_unit = unit_at(8, 12);
    (void)query(cache, grid, first_unit, first_goal);
    (void)query(cache, grid, first_unit, first_goal);
    // Keep this second destination's first admission across the revision too.
    CHECK(query(cache, grid, second_unit, second_goal) == FlowResult::fallback);
    finish(cache, grid);
    const auto before = cache.counters();
    grid.cells[127 * 128] = 0;
    cache.advance(40, 1, grid.sampler());
    CHECK(query(cache, grid, first_unit, first_goal, context(0, 1)) == FlowResult::ready);
    CHECK(cache.counters().invalidations == before.invalidations);
    CHECK(cache.counters().fields_started == before.fields_started);
    CHECK(query(cache, grid, second_unit, second_goal, context(0, 1)) == FlowResult::pending);
    finish(cache, grid, 1, 41);
    CHECK(query(cache, grid, second_unit, second_goal, context(0, 1)) == FlowResult::ready);

    // A real new barrier rejects the touched tree's route, not every
    // destination. Neither field is discarded: the touched one waits for the
    // bounded refresh.
    grid.cells[30 * 128 + 30] = 0;
    cache.advance(80, 2, grid.sampler());
    const auto invalidations = cache.counters().invalidations;
    const auto started = cache.counters().fields_started;
    CHECK(query(cache, grid, first_unit, first_goal, context(0, 2)) == FlowResult::fallback);
    CHECK(cache.counters().invalidations == invalidations);
    CHECK(query(cache, grid, second_unit, second_goal, context(0, 2)) == FlowResult::ready);
    CHECK(cache.counters().invalidations == invalidations);
    CHECK(cache.counters().fields_started == started);
}

/// Completes a frontier despite a different map revision on every tick.
void changing_revisions_cannot_restart_building_frontiers() {
    Grid grid(128, 128);
    for (uint32_t z = 48; z <= 80; ++z)
        grid.cells[z * 128 + 64] = 0;
    FlowCache cache(128, 128, {1, 4096, 128});
    const auto unit = unit_at(16, 64);
    const auto goal = circle(112, 64);
    (void)query(cache, grid, unit, goal);
    (void)query(cache, grid, unit, goal);
    uint32_t first_ready = 0;
    for (uint32_t tick = 1; tick <= 60; ++tick) {
        const auto before = cache.counters();
        cache.advance(tick, tick, grid.sampler());
        const auto after = cache.counters();
        CHECK(after.cells_cleared - before.cells_cleared <= 65'536);
        CHECK(after.cells_expanded - before.cells_expanded <= 128);
        if (query(cache, grid, unit, goal, context(0, tick)) == FlowResult::ready && !first_ready)
            first_ready = tick;
    }
    CHECK(first_ready != 0 && first_ready <= 60);
    CHECK(cache.counters().fields_started == 1);
    CHECK(cache.counters().invalidations == 0);
    CHECK(cache.counters().cells_expanded > 2000);
}

/// Measures the currently returned route around the fixture's wall.
///
/// A route holds at most 32 coarse edges, so each prefix is followed from
/// its last point until the route reaches the destination.
double route_length(FlowCache& cache, Grid& grid, FlowContext ctx) {
    auto unit = unit_at(32, 64);
    const auto goal = circle(96, 64);
    double length = 0;
    bool arrived = false;
    for (uint32_t prefix = 0; prefix < 8 && !arrived; ++prefix) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto result = cache.route(ctx, unit, goal, points, count, grid.sampler());
        CHECK(result == FlowResult::ready);
        if (result != FlowResult::ready)
            break;
        for (uint32_t i = 1; i < count; ++i)
            length += std::hypot(
                double(points[i][0] - points[i - 1][0]), double(points[i][1] - points[i - 1][1])
            );
        unit = unit_at(
            static_cast<int16_t>((points[count - 1][0] - 8) / 16),
            static_cast<int16_t>((points[count - 1][1] - 8) / 16)
        );
        arrived = unit.cell_x == goal.cell[0] && unit.cell_z == goal.cell[1];
    }
    CHECK(arrived);
    return length;
}

/// Replaces a legal long detour after a closer off-axis bridge opens.
void periodic_refresh_discovers_a_new_bridge() {
    Grid grid(128, 128);
    for (uint32_t z = 0; z < 128; ++z)
        if (z < 8 || z >= 16)
            grid.cells[z * 128 + 64] = 0;
    FlowCache cache(128, 128, {1, 4096, 2048});
    (void)query(cache, grid, unit_at(32, 64), circle(96, 64));
    (void)query(cache, grid, unit_at(32, 64), circle(96, 64));
    finish(cache, grid);
    const auto prior_length = route_length(cache, grid, context());
    for (uint32_t z = 80; z < 88; ++z)
        grid.cells[z * 128 + 64] = 1;
    cache.advance(40, 1, grid.sampler());
    const auto retained_length = route_length(cache, grid, context(0, 1));
    CHECK(retained_length == prior_length);
    // The refresh at tick 90 restarts the field; its 4,096 nodes take a
    // second tick of 2,048 expansions.
    for (uint32_t tick = 41; tick <= 91; ++tick)
        cache.advance(tick, 1, grid.sampler());
    const auto refreshed_length = route_length(cache, grid, context(0, 1));
    CHECK(refreshed_length + 500 < prior_length);
    CHECK(cache.counters().fields_started == 2);
    CHECK(cache.counters().invalidations == 1);
    std::printf("opened-bridge: %.1f -> %.1f world units\n", prior_length, refreshed_length);
}

/// Preserves pending work, refresh policy and tick budgets across a saved state.
void dirty_pending_state_resumes_with_the_same_budget_and_refresh_order() {
    Grid grid(128, 128);
    for (uint32_t z = 48; z <= 80; ++z)
        grid.cells[z * 128 + 64] = 0;
    FlowCache first(128, 128, {2, 8192, 128}), resumed(128, 128, {2, 8192, 128});
    const auto unit = unit_at(16, 64);
    const auto goal = circle(112, 64);
    (void)query(first, grid, unit, goal);
    (void)query(first, grid, unit, goal);
    for (uint32_t tick = 1; tick <= 4; ++tick)
        first.advance(tick, tick, grid.sampler());
    CHECK(resumed.restore(first.state_bytes()));
    for (uint32_t tick = 5; tick <= 180; ++tick) {
        const auto before = first.counters();
        first.advance(tick, tick, grid.sampler());
        resumed.advance(tick, tick, grid.sampler());
        const auto after = first.counters();
        CHECK(after.cells_cleared - before.cells_cleared <= 65'536);
        CHECK(after.cells_expanded - before.cells_expanded <= 128);
        CHECK(
            query(first, grid, unit, goal, context(0, tick)) ==
            query(resumed, grid, unit, goal, context(0, tick))
        );
        const auto once = first.counters();
        first.advance(tick, tick, grid.sampler());
        resumed.advance(tick, tick, grid.sampler());
        CHECK(first.counters().cells_expanded == once.cells_expanded);
        CHECK(first.counters().cells_cleared == once.cells_cleared);
        CHECK(
            std::equal(
                first.state_bytes().begin(),
                first.state_bytes().end(),
                resumed.state_bytes().begin()
            )
        );
    }
    CHECK(first.counters().fields_started >= 2);
    CHECK(resumed.restore(first.state_bytes()));
}

/// Matches continuation when loading observes a pending revision one pass earlier.
void pending_map_revision_keeps_the_same_age_across_a_load_pass() {
    Grid grid(64, 64);
    FlowCache original(64, 64), loaded(64, 64);
    const auto unit = unit_at(8, 8);
    const auto goal = circle(52, 52);
    (void)query(original, grid, unit, goal);
    (void)query(original, grid, unit, goal);
    finish(original, grid);
    CHECK(loaded.restore(original.state_bytes()));
    // The save's actual map revision is ahead of the last cache advance.
    // Loading runs a pass on the saved tick; the original next advances on40.
    loaded.advance(39, 1, grid.sampler());
    original.advance(40, 1, grid.sampler());
    loaded.advance(40, 1, grid.sampler());
    CHECK(
        std::equal(
            original.state_bytes().begin(),
            original.state_bytes().end(),
            loaded.state_bytes().begin()
        )
    );
    for (uint32_t tick = 41; tick <= 130; ++tick) {
        original.advance(tick, 1, grid.sampler());
        loaded.advance(tick, 1, grid.sampler());
        CHECK(
            query(original, grid, unit, goal, context(0, 1)) ==
            query(loaded, grid, unit, goal, context(0, 1))
        );
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                loaded.state_bytes().begin()
            )
        );
    }
}

/// Services older dirty destinations before a newly dirtied low-index field.
void periodic_refresh_keeps_older_destinations_ahead_of_recent_refreshes() {
    Grid grid(64, 64);
    for (uint32_t z = 16; z <= 48; ++z)
        grid.cells[z * 64 + 32] = 0;
    FlowCache cache(64, 64, {4, 4096, 128});
    const auto unit = unit_at(8, 32);
    const auto goal = circle(56, 32);
    for (uint32_t player = 0; player < 4; ++player) {
        auto ctx = context();
        ctx.player = player;
        (void)query(cache, grid, unit, goal, ctx);
        (void)query(cache, grid, unit, goal, ctx);
    }
    finish(cache, grid);
    CHECK(cache.counters().fields_started == 4);
    for (uint32_t tick = 40; tick <= 210; ++tick) {
        const auto before = cache.counters();
        cache.advance(tick, tick, grid.sampler());
        CHECK(cache.counters().cells_expanded - before.cells_expanded <= 128);
        if (tick == 120 || tick == 150 || tick == 180 || tick == 210) {
            const uint32_t selected_player = (tick - 120) / 30;
            for (uint32_t player = 0; player < 4; ++player) {
                auto ctx = context(0, tick);
                ctx.player = player;
                CHECK(
                    query(cache, grid, unit, goal, ctx) ==
                    (player == selected_player ? FlowResult::pending : FlowResult::ready)
                );
            }
            CHECK(cache.counters().fields_started == 5 + selected_player);
            const auto once = cache.counters();
            cache.advance(tick, tick, grid.sampler());
            CHECK(cache.counters().fields_started == once.fields_started);
            CHECK(cache.counters().cells_expanded == once.cells_expanded);
        }
    }
    CHECK(cache.counters().invalidations == 4);
}

void singletons_do_not_starve_building_fields() {
    Grid grid(256, 256);
    FlowCache cache(256, 256, {1, 16'384, 512});
    (void)query(cache, grid, unit_at(8, 8), circle(220, 220));
    CHECK(query(cache, grid, unit_at(9, 8), circle(220, 220)) == FlowResult::pending);
    // Each singleton lies in its own 96-cell region.
    for (int16_t x = 4; x < 220; x += 96)
        CHECK(query(cache, grid, unit_at(8, 8), circle(x, 4)) == FlowResult::fallback);
    CHECK(cache.counters().fields_started == 1);
    finish(cache, grid);
    CHECK(query(cache, grid, unit_at(8, 8), circle(220, 220)) == FlowResult::ready);
}

void small_output_and_extraction_budget_are_bounded() {
    Grid grid(64, 64);
    FlowCache cache(64, 64, {2, 1024, 512, 512});
    const auto unit = unit_at(9, 9);
    const auto goal = circle(52, 52);
    (void)query(cache, grid, unit, goal);
    (void)query(cache, grid, unit, goal);
    finish(cache, grid);
    std::array<RoutePoint, 2> points{};
    uint32_t count{};
    CHECK(cache.route(context(), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    CHECK(count == 2);
    cache.advance(40, 0, grid.sampler());
    const auto probes_before = grid.queries;
    uint32_t waiting = 0;
    for (uint32_t i = 0; i < 1000; ++i)
        if (query(cache, grid, unit, goal) == FlowResult::pending)
            ++waiting;
    CHECK(waiting > 900);
    CHECK(grid.queries - probes_before <= 512);
    const auto before = cache.counters();
    cache.advance(40, 0, grid.sampler()); // A second load/regular pass gets no second budget.
    CHECK(query(cache, grid, unit, goal) == FlowResult::pending);
    CHECK(cache.counters().cells_expanded == before.cells_expanded);
    cache.advance(41, 0, grid.sampler());
    CHECK(query(cache, grid, unit, goal) == FlowResult::ready);
}

void long_shortcut_cannot_starve_a_small_budget_prefix() {
    Grid grid(400, 400);
    FlowCache cache(400, 400, {1, 40'000, 2048, 128});
    auto unit = unit_at(8, 8);
    const auto goal = circle(360, 360);
    (void)query(cache, grid, unit, goal);
    (void)query(cache, grid, unit, goal);
    finish(cache, grid);
    // The complete diagonal visibility test costs more than 1,000 probes.
    // A local coarse edge still fits the128-probe budget and must progress.
    for (uint32_t tick = 40; tick < 46; ++tick) {
        cache.advance(tick, 0, grid.sampler());
        const auto probes_before = grid.queries;
        std::array<RoutePoint, 2> points{};
        uint32_t count{};
        const auto result = cache.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(result == FlowResult::ready);
        CHECK(count == 2);
        CHECK(grid.queries - probes_before <= 128);
        if (result == FlowResult::ready && count == 2) {
            CHECK(points[1][0] > points[0][0] && points[1][1] > points[0][1]);
            CHECK(points[1] != (RoutePoint{5768, 5768}));
            unit = unit_at(
                static_cast<int16_t>((points[1][0] - 8) / 16),
                static_cast<int16_t>((points[1][1] - 8) / 16)
            );
        }
    }
    CHECK(cache.counters().hits == 6);
}

/// Supplies full static-footprint collision checks to one real steering driver.
struct StaticSteeringHost : oa::sim::unit_movement::Host, Host {
    Grid& grid;

    explicit StaticSteeringHost(Grid& value) : grid(value) {}

    bool can_occupy(
        const oa::sim::unit_movement::Unit& unit, std::array<int16_t, 2> cell, uint8_t occupancy
    ) override {
        constexpr uint8_t ground_occupancy = 1;
        if (occupancy != ground_occupancy || cell[0] < 0 || cell[1] < 0 ||
            int32_t(cell[0]) + unit.footprint[0] > int32_t(grid.width) ||
            int32_t(cell[1]) + unit.footprint[1] > int32_t(grid.height))
            return false;
        for (int16_t z = 0; z < unit.footprint[1]; ++z)
            for (int16_t x = 0; x < unit.footprint[0]; ++x)
                if (!grid.cells[size_t(cell[1] + z) * grid.width + size_t(cell[0] + x)])
                    return false;
        return true;
    }

    void remove_occupancy(oa::sim::unit_movement::Unit&) override {}

    void insert_occupancy(oa::sim::unit_movement::Unit&) override {}

    void update_spatial_membership(oa::sim::unit_movement::Unit&) override {}

    void cancel_search(UnitView&, const Goal*) override {}

    void play_sound(oa::sim::simulation_state::Unit&, uint32_t) override {}

    void wake_weapon(oa::sim::simulation_state::Unit&, uint32_t) override {}

    oa::sim::simulation_state::Unit* find_target(oa::sim::simulation_state::Unit&) override {
        return nullptr;
    }

    bool issue_attack(oa::sim::simulation_state::Unit&, oa::sim::simulation_state::Unit&) override {
        return false;
    }

    uint32_t random(uint32_t) override { return 0; }
};

struct CornerArrival {
    uint32_t tick{};
    uint64_t distance{};
    uint64_t turn{};
    uint32_t blocked{};
    std::array<int32_t, 3> position{};
    bool operator==(const CornerArrival&) const = default;
};

/// Follows the actual navigator, turn, acceleration and collision steps to a corner.
CornerArrival
steer_to_corner(Grid& grid, std::span<const RoutePoint> points, const RoutePoint& corner) {
    namespace movement = oa::sim::unit_movement;
    constexpr int32_t fixed_one = 65536;
    constexpr uint8_t ground_occupancy = 1;
    constexpr uint16_t east = 49152;
    oa::sim::unit_spawn::LegacyWorld world(2);
    movement::Unit unit{};
    unit.position = {int32_t(points[0][0]) * fixed_one, 0, int32_t(points[0][1]) * fixed_one};
    constexpr int32_t cell_shift = 4, half_cell = 8;
    unit.cell = {
        static_cast<int16_t>((int32_t(points[0][0]) - half_cell) >> cell_shift),
        static_cast<int16_t>((int32_t(points[0][1]) - half_cell) >> cell_shift)
    };
    unit.footprint = {2, 2};
    unit.flags = ground_occupancy;
    unit.id = 1;
    unit.heading = east;
    unit.type.maximum_speed = 18 * fixed_one / 10;
    unit.type.maximum_turn = 1120;
    movement::Movement motion{};
    motion.flags = ground_occupancy;
    motion.speed = unit.type.maximum_speed;
    motion.velocity = movement::aim_velocity(east, 0, motion.speed);
    Navigation navigation{};
    navigation.flags = route_present_flag;
    navigation.count = static_cast<uint32_t>(points.size());
    std::copy(points.begin(), points.end(), navigation.points.begin());
    std::array<uint8_t, 3> weapons{};
    UnitView view{world.unit(1), unit, motion, navigation, false, weapons};
    StaticSteeringHost host(grid);
    CornerArrival result{};
    constexpr int32_t acceleration = fixed_one / 10;
    for (uint32_t tick = 1; tick <= 900; ++tick) {
        tick_navigation(view, tick, host);
        if (navigation.points[0] == corner) {
            result.tick = tick;
            break;
        }
        const auto previous = unit.position;
        const auto heading = unit.heading;
        steer_ground(
            unit, motion, navigation, acceleration, acceleration, 0, FastUnitSteering::as_3_1c
        );
        result.turn += std::abs(std::bit_cast<int16_t>(uint16_t(unit.heading - heading)));
        movement::integrate_unattached(unit, motion, tick, true, host);
        result.distance += oa::base::game_math::distance(
            unit.position[0] - previous[0], unit.position[2] - previous[2]
        );
        result.blocked += (motion.flags & movement::collision_blocked) != 0;
    }
    result.position = unit.position;
    return result;
}

/// Removes a short anchor hook only when the next corner has a clear footprint path.
void visible_first_corner_does_not_require_a_short_anchor_turn() {
    Grid grid(64, 64);
    for (uint32_t z = 16; z <= 48; ++z)
        grid.cells[z * 64 + 32] = 0;
    FlowCache cache(64, 64), loaded(64, 64);
    auto unit = unit_at(15, 15, 2);
    unit.position.x += 7 << 16;
    unit.position.z += 7 << 16;
    const auto goal = circle(56, 32);
    (void)query(cache, grid, unit, goal, context(1));
    (void)query(cache, grid, unit, goal, context(1));
    finish(cache, grid);
    CHECK(loaded.restore(cache.state_bytes()));
    std::array<RoutePoint, navigation_capacity> points{}, restored{};
    uint32_t count{}, restored_count{};
    CHECK(cache.route(context(1), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    CHECK(
        loaded.route(context(1), unit, goal, restored, restored_count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(count == restored_count);
    CHECK(std::equal(points.begin(), points.begin() + count, restored.begin()));
    CHECK(
        std::equal(
            cache.state_bytes().begin(), cache.state_bytes().end(), loaded.state_bytes().begin()
        )
    );
    // The anchor and the next visible bend both go: the first corner is the
    // wall's northern end.
    CHECK(count == 3);
    CHECK(points[0] == (RoutePoint{263, 263}));
    CHECK(points[1] == (RoutePoint{560, 240}));

    // The previous extractor required a turn toward (272,272), then a sharp
    // turn back toward the visible corner. Keep it as a physical control.
    std::vector<RoutePoint> anchor_control(points.begin(), points.begin() + count);
    anchor_control.insert(anchor_control.begin() + 1, RoutePoint{272, 272});
    const auto original = steer_to_corner(grid, anchor_control, RoutePoint{560, 240});
    const auto direct = steer_to_corner(grid, std::span(points).first(count), RoutePoint{560, 240});
    CHECK(original.tick != 0 && direct.tick != 0);
    CHECK(direct.tick + 5 < original.tick);
    CHECK(direct.distance < original.distance);
    CHECK(direct.turn * 2 < original.turn);
    CHECK(direct.blocked == 0 && original.blocked == 0);
    CHECK(direct == steer_to_corner(grid, std::span(points).first(count), RoutePoint{560, 240}));
    std::printf(
        "start-anchor: corner arrival%u ->%u ticks, turn%.1f ->%.1f degrees\n",
        original.tick,
        direct.tick,
        double(original.turn) * 360 / 65536,
        double(direct.turn) * 360 / 65536
    );

    // The optional ray must not turn a valid route into an unbounded query.
    FlowCache limited(64, 64, {1, 1024, 2048, 512});
    (void)query(limited, grid, unit, goal, context(1));
    (void)query(limited, grid, unit, goal, context(1));
    finish(limited, grid);
    limited.advance(40, 0, grid.sampler());
    const auto probes_before = grid.queries;
    uint32_t waiting = 0;
    for (uint32_t i = 0; i < 1000; ++i)
        waiting += query(limited, grid, unit, goal, context(1)) == FlowResult::pending;
    CHECK(waiting > 900);
    CHECK(grid.queries - probes_before <= 512);
    limited.advance(41, 0, grid.sampler());
    CHECK(query(limited, grid, unit, goal, context(1)) == FlowResult::ready);
}

/// Keeps the anchor when skipping it would cut a blocked two-cell corner.
void a_blocked_first_corner_keeps_the_start_anchor() {
    Grid grid(32, 32);
    for (uint32_t z = 2; z < 28; ++z)
        for (uint32_t x = 2; x < 28; ++x)
            if ((x * 17 + z * 23) % 43 == 0)
                grid.cells[z * 32 + x] = 0;
    FlowCache cache(32, 32);
    // Cell (3,9) blocks the unit's nearest node (2,8) and the rays to the
    // first four nodes tried round it, so the unit anchors at (0,8).
    // Skipping that anchor toward the next corner (0,10) would cut the
    // blocked cell on the first diagonal step.
    auto unit = unit_at(2, 7, 2);
    unit.position.x += 7 << 16;
    unit.position.z += 7 << 16;
    const auto goal = circle(28, 28);
    (void)query(cache, grid, unit, goal, context(1));
    (void)query(cache, grid, unit, goal, context(1));
    finish(cache, grid);
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(cache.route(context(1), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    CHECK(count == 7);
    CHECK(points[0] == (RoutePoint{55, 135}));
    CHECK(points[1] == (RoutePoint{16, 144}));
    CHECK(points[2] == (RoutePoint{16, 176}));
}

/// A newly learned wall must not discard a useful branch of the same field.
void regional_blocked_edge_keeps_an_unaffected_branch_ready() {
    Grid grid(128, 128);
    for (uint32_t z = 48; z <= 80; ++z)
        grid.cells[z * 128 + 64] = 0;
    FlowCache cache(128, 128, {1, 4096, 2048});
    const auto goal = circle(112, 64);
    const auto north = unit_at(32, 40), south = unit_at(32, 88);
    (void)query(cache, grid, north, goal);
    (void)query(cache, grid, north, goal);
    finish(cache, grid);
    CHECK(query(cache, grid, north, goal) == FlowResult::ready);
    CHECK(query(cache, grid, south, goal) == FlowResult::ready);
    const auto before = cache.counters();
    // Close the northern end of the original wall; the south stays open.
    for (uint32_t z = 0; z < 48; ++z)
        grid.cells[z * 128 + 64] = 0;
    CHECK(query(cache, grid, north, goal) == FlowResult::fallback);
    CHECK(query(cache, grid, south, goal) == FlowResult::ready);
    CHECK(query(cache, grid, north, goal) == FlowResult::fallback);
    CHECK(cache.counters().fields_started == before.fields_started);
    CHECK(cache.counters().invalidations == before.invalidations);
    cache.advance(40, 0, grid.sampler());
    const auto probes = grid.queries;
    uint32_t pending = 0;
    for (uint32_t i = 0; i < 1000; ++i)
        pending += query(cache, grid, north, goal) == FlowResult::pending;
    CHECK(pending > 0);
    CHECK(grid.queries - probes <= 65'536);
    CHECK(cache.counters().fields_started == before.fields_started);
    cache.advance(41, 0, grid.sampler());
    CHECK(query(cache, grid, south, goal) == FlowResult::ready);
}

/// Lets a dirty frontier finish, then repairs its blocked branch after restore.
void regional_blocked_building_edge_resumes_and_refreshes() {
    Grid grid(128, 128);
    FlowCache original(128, 128, {1, 4096, 128});
    FlowCache restored(128, 128, {1, 4096, 128});
    const auto goal = circle(112, 64);
    const auto affected = unit_at(108, 68), unaffected = unit_at(112, 72);
    (void)query(original, grid, affected, goal);
    (void)query(original, grid, affected, goal);
    original.advance(1, 0, grid.sampler());
    CHECK(query(original, grid, affected, goal) == FlowResult::ready);
    grid.cells[66 * 128 + 110] = 0;
    CHECK(query(original, grid, affected, goal) == FlowResult::fallback);
    CHECK(query(original, grid, unaffected, goal) == FlowResult::ready);
    CHECK(restored.restore(original.state_bytes()));
    restored.advance(1, 0, grid.sampler());
    CHECK(
        std::equal(
            original.state_bytes().begin(),
            original.state_bytes().end(),
            restored.state_bytes().begin()
        )
    );
    bool repaired = false;
    for (uint32_t tick = 2; tick <= 180; ++tick) {
        const auto before = original.counters();
        original.advance(tick, 0, grid.sampler());
        restored.advance(tick, 0, grid.sampler());
        const auto after = original.counters();
        CHECK(after.cells_expanded - before.cells_expanded <= 128);
        CHECK(after.cells_cleared - before.cells_cleared <= 65'536);
        const auto probes = grid.queries;
        const auto result = query(original, grid, affected, goal);
        CHECK(grid.queries - probes <= 65'536);
        CHECK(result == query(restored, grid, affected, goal));
        repaired |= result == FlowResult::ready;
        CHECK(query(original, grid, unaffected, goal) == query(restored, grid, unaffected, goal));
        if (tick == 80) {
            CHECK(original.counters().cells_expanded == 4096);
            CHECK(original.counters().fields_started == 1);
            CHECK(original.counters().invalidations == 0);
            CHECK(!repaired);
        }
        const auto once = original.counters();
        original.advance(tick, 0, grid.sampler());
        restored.advance(tick, 0, grid.sampler());
        CHECK(original.counters().cells_expanded == once.cells_expanded);
        CHECK(original.counters().cells_cleared == once.cells_cleared);
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                restored.state_bytes().begin()
            )
        );
    }
    CHECK(repaired);
    CHECK(original.counters().fields_started == 2);
    CHECK(original.counters().invalidations == 1);
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(
        original.route(context(), affected, goal, points, count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(count >= 3); // The repaired route still goes around the learned obstacle.
}

/// Checks continuous segment intersections independently of the sampler's walk.
bool segment_avoids_blocked_cells(const Grid& grid, RoutePoint from, RoutePoint to) {
    const std::array<double, 2> start{double(from[0] - 8) / 16, double(from[1] - 8) / 16};
    const std::array<double, 2> delta{double(to[0] - from[0]) / 16, double(to[1] - from[1]) / 16};
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 0; x < grid.width; ++x) {
            if (grid.cells[z * grid.width + x] != 0)
                continue;
            const std::array<double, 2> centre{double(x), double(z)};
            double first = 0, last = 1;
            for (size_t axis = 0; axis < 2; ++axis) {
                if (delta[axis] == 0) {
                    if (std::abs(start[axis] - centre[axis]) > 0.5)
                        first = 2;
                } else {
                    const auto a = (centre[axis] - 0.5 - start[axis]) / delta[axis];
                    const auto b = (centre[axis] + 0.5 - start[axis]) / delta[axis];
                    first = std::max(first, std::min(a, b));
                    last = std::min(last, std::max(a, b));
                }
            }
            if (first <= last)
                return false;
        }
    return true;
}

/// Carves one winding origin corridor with no shortcuts between its lanes.
Grid winding_origin_grid(uint32_t row_step, uint32_t right, uint32_t last_row) {
    Grid grid(96, 96);
    std::fill(grid.cells.begin(), grid.cells.end(), uint8_t{0});
    constexpr uint32_t first = 8;
    for (uint32_t z = first; z <= last_row; z += row_step) {
        for (uint32_t x = first; x <= right; ++x)
            grid.cells[z * grid.width + x] = 1;
        if (z != last_row) {
            const auto join = ((z - first) / row_step) % 2 == 0 ? right : first;
            for (uint32_t row = z; row <= z + row_step; ++row)
                grid.cells[row * grid.width + join] = 1;
        }
    }
    return grid;
}

/// Follows the requested branch instead of returning toward a different shared seed.
void fine_routes_follow_the_requested_goal_branch_after_restore() {
    auto grid = winding_origin_grid(16, 80, 72);
    const FlowLimits limits{1, 2304, 2048, 65'536};
    const auto seed = circle(8, 8), goal = circle(80, 72);
    const auto saved_goal = goal.cell;
    const auto start = unit_at(40, 24);
    FlowCache fine(96, 96, limits);
    FlowCache loaded(96, 96, limits);
    CHECK(query(fine, grid, start, seed) == FlowResult::fallback);
    CHECK(query(fine, grid, start, seed) == FlowResult::pending);
    fine.advance(1, 0, grid.sampler());
    auto unit = start;
    bool saved = false, arrived = false;
    uint32_t consumed = 0;
    for (uint32_t tick = 2; tick < 16; ++tick) {
        fine.advance(tick, 0, grid.sampler());
        if (saved)
            loaded.advance(tick, 0, grid.sampler());
        std::array<RoutePoint, navigation_capacity> points{}, resumed{};
        uint32_t count{}, resumed_count{};
        const auto probes = grid.queries;
        const auto before = fine.counters();
        const auto result = fine.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(grid.queries - probes <= limits.route_probes_per_tick);
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready || count < 2)
            return;
        if (saved) {
            CHECK(
                loaded.route(context(), unit, goal, resumed, resumed_count, grid.sampler()) ==
                result
            );
            CHECK(count == resumed_count && points == resumed);
            CHECK(
                std::equal(
                    fine.state_bytes().begin(),
                    fine.state_bytes().end(),
                    loaded.state_bytes().begin()
                )
            );
        }
        CHECK(fine.counters().fields_started == before.fields_started);
        CHECK(fine.counters().invalidations == before.invalidations);
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
        if (consumed == 0) {
            CHECK(points[count - 1][1] > 24 * 16 + 8);
            CHECK(points[count - 1] != (RoutePoint{1288, 1160}));
            CHECK(std::abs(int32_t(points[count - 1][0]) - points[0][0]) <= 64 * 16);
            CHECK(std::abs(int32_t(points[count - 1][1]) - points[0][1]) <= 64 * 16);
            CHECK(loaded.restore(fine.state_bytes()));
            saved = true;
        }
        ++consumed;
        unit = unit_at(
            static_cast<int16_t>((points[count - 1][0] - 8) / 16),
            static_cast<int16_t>((points[count - 1][1] - 8) / 16)
        );
        CHECK(goal.cell == saved_goal && goal.shape == GoalShape::circle);
        if (unit.cell_x == goal.cell[0] && unit.cell_z == goal.cell[1]) {
            arrived = true;
            break;
        }
    }
    CHECK(saved && arrived && consumed >= 4);
    CHECK(fine.counters().fields_started == 1 && fine.counters().invalidations == 0);
}

/// Charges branch traversal to the shared extraction quota and resets it on the next tick.
void fine_goal_branch_traversal_spends_the_global_quota() {
    auto grid = winding_origin_grid(16, 80, 72);
    const FlowLimits limits{1, 2304, 2048, 16'384};
    FlowCache cache(96, 96, limits);
    const auto unit = unit_at(40, 24);
    const auto goal = circle(80, 72);
    (void)query(cache, grid, unit, circle(8, 8));
    (void)query(cache, grid, unit, circle(8, 8));
    cache.advance(1, 0, grid.sampler());
    const auto remaining = [&]() {
        constexpr size_t credit_offset = 60;
        const auto bytes = cache.state_bytes();
        return uint32_t(bytes[credit_offset]) | uint32_t(bytes[credit_offset + 1]) << 8 |
               uint32_t(bytes[credit_offset + 2]) << 16 | uint32_t(bytes[credit_offset + 3]) << 24;
    };
    bool pending = false, charged_ancestry = false;
    uint32_t ready = 0;
    const auto initial_probes = grid.queries;
    for (uint32_t attempt = 0; attempt < 128; ++attempt) {
        const auto credits = remaining();
        const auto probes = grid.queries;
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto result = cache.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(remaining() <= credits);
        CHECK(credits - remaining() >= grid.queries - probes);
        if (result == FlowResult::pending) {
            CHECK(count == 0);
            pending = true;
            break;
        }
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready)
            return;
        charged_ancestry |= credits - remaining() > grid.queries - probes;
        ++ready;
    }
    CHECK(ready > 0 && pending && charged_ancestry);
    CHECK(grid.queries - initial_probes <= limits.route_probes_per_tick);
    cache.advance(2, 0, grid.sampler());
    CHECK(query(cache, grid, unit, goal) == FlowResult::ready);
    CHECK(cache.counters().fields_started == 1 && cache.counters().invalidations == 0);
}

/// Preserves useful approaches while bounding unavailable requested-goal branches.
void fine_goal_branches_preserve_prefixes_and_bound_unavailable_spines() {
    auto grid = winding_origin_grid(16, 80, 72);
    grid.cells[32 * grid.width + 40] = 1;
    const auto unit = unit_at(40, 24);
    const auto root = unit_at(8, 8);
    const auto seed = circle(8, 8), isolated = circle(40, 32);
    const FlowLimits limits{1, 2304, 2048, 65'536};
    FlowCache cache(96, 96, limits);
    (void)query(cache, grid, unit, seed);
    (void)query(cache, grid, unit, seed);
    cache.advance(1, 0, grid.sampler());
    CHECK(query(cache, grid, root, isolated) == FlowResult::fallback);
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(
        cache.route(context(), unit, isolated, points, count, grid.sampler()) == FlowResult::ready
    );
    CHECK(count >= 2);
    if (count >= 2) {
        CHECK(points[count - 1] != (RoutePoint{648, 520}));
        CHECK(points[count - 1][1] < 24 * 16 + 8);
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
    }
    grid.cells[32 * grid.width + 40] = 0;
    CHECK(query(cache, grid, root, isolated) == FlowResult::fallback);
    CHECK(cache.counters().fields_started == 1 && cache.counters().invalidations == 0);
    auto deep_grid = winding_origin_grid(4, 88, 88);
    FlowCache deep(96, 96, limits);
    (void)query(deep, deep_grid, root, seed);
    (void)query(deep, deep_grid, root, seed);
    deep.advance(1, 0, deep_grid.sampler());
    CHECK(query(deep, deep_grid, root, circle(88, 88)) == FlowResult::fallback);
    CHECK(deep.counters().fields_started == 1 && deep.counters().invalidations == 0);
}

/// Keeps local progress when the root's optional goal chord cannot fit any fresh quota.
void fine_goal_branch_chords_larger_than_the_quota_keep_local_prefixes() {
    Grid grid(320, 128);
    for (uint32_t z = 0; z <= 80; ++z)
        grid.cells[z * grid.width + 240] = 0;
    const FlowLimits limits{1, 10'240, 2048, 128};
    FlowCache cache(320, 128, limits);
    const auto unit = unit_at(250, 80);
    const auto seed = circle(8, 80), goal = circle(80, 8);
    CHECK(query(cache, grid, unit, seed) == FlowResult::fallback);
    CHECK(query(cache, grid, unit, seed) == FlowResult::pending);
    finish(cache, grid);
    // The seed and requested goal share a region. Their clear diagonal
    // requires 217 probes, while a local route around the wall fits 128.
    for (uint32_t tick = 40; tick <= 42; ++tick) {
        cache.advance(tick, 0, grid.sampler());
        const auto probes = grid.queries;
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto result = cache.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(grid.queries - probes <= limits.route_probes_per_tick);
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready || count < 2)
            return;
        CHECK(points[count - 1] != (RoutePoint{1288, 136}));
        CHECK(points[count - 1][0] < points[0][0]);
        CHECK(points[count - 1][0] >= 96 * 16 + 8);
        CHECK(std::abs(int32_t(points[count - 1][0]) - points[0][0]) <= 64 * 16);
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
    }
    CHECK(cache.counters().hits == 3);
    CHECK(cache.counters().fields_started == 1 && cache.counters().invalidations == 0);
}

/// Leaves local prefixes available when the requested branch exceeds a fresh quota.
void fine_goal_spines_larger_than_the_quota_keep_local_prefixes() {
    Grid grid(192, 224);
    for (uint32_t z = 0; z < 192; ++z)
        grid.cells[z * grid.width + 20] = 0;
    const FlowLimits limits{1, 10'752, 2048, 128};
    FlowCache cache(192, 224, limits);
    const auto unit = unit_at(100, 192);
    const auto seed = circle(16, 16), goal = circle(24, 16);
    CHECK(query(cache, grid, unit, seed) == FlowResult::fallback);
    CHECK(query(cache, grid, unit, seed) == FlowResult::pending);
    finish(cache, grid);
    // The root-to-goal chord costs at most nine probes, but the same tree
    // connects them by a detour with more than 128 ancestry links. Its first
    // 32 horizontal source edges still fit the configured shared quota.
    for (uint32_t tick = 40; tick <= 42; ++tick) {
        cache.advance(tick, 0, grid.sampler());
        const auto probes = grid.queries;
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto result = cache.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(grid.queries - probes <= limits.route_probes_per_tick);
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready || count < 2)
            return;
        CHECK(points[count - 1][0] < points[0][0]);
        CHECK(points[count - 1][1] == points[0][1]);
        CHECK(points[count - 1] != (RoutePoint{392, 264}));
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
    }
    CHECK(cache.counters().hits == 3);
    CHECK(cache.counters().fields_started == 1 && cache.counters().invalidations == 0);
}

/// A clear root chord needs no reserved ancestor work after earlier clients spent credits.
void fine_clear_root_chords_keep_prefixes_with_partly_spent_quota() {
    Grid grid(320, 128);
    for (uint32_t z = 0; z <= 80; ++z)
        grid.cells[z * grid.width + 240] = 0;
    const FlowLimits limits{1, 10'240, 2048, 16'384};
    FlowCache cache(320, 128, limits);
    const auto unit = unit_at(250, 80);
    const auto goal = circle(8, 80);
    CHECK(query(cache, grid, unit, goal) == FlowResult::fallback);
    CHECK(query(cache, grid, unit, goal) == FlowResult::pending);
    finish(cache, grid);
    cache.advance(40, 0, grid.sampler());
    const auto remaining = [&]() {
        const auto bytes = cache.state_bytes();
        return uint32_t(bytes[60]) | uint32_t(bytes[61]) << 8 | uint32_t(bytes[62]) << 16 |
               uint32_t(bytes[63]) << 24;
    };
    const auto initial_probes = grid.queries;
    // Each client must retain its cheap local prefix. The root is the exact
    // requested goal, so the 512-node optional ancestry reserve is unnecessary.
    for (uint32_t attempt = 0; attempt < 128 && remaining() >= 8000; ++attempt) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto result = cache.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready || count < 2)
            return;
        CHECK(points[count - 1][0] < points[0][0]);
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
    }
    CHECK(remaining() < 8000);
    CHECK(grid.queries - initial_probes <= limits.route_probes_per_tick);
    CHECK(cache.counters().fields_started == 1 && cache.counters().invalidations == 0);
}

/// Keeps a one-cell bridge on a two-cell node row passable around static blockers.
void fine_routes_cross_an_offset_bridge_and_resume_safe_prefixes() {
    Grid grid(160, 64);
    constexpr uint32_t bridge_column = 80, bridge_row = 26;
    for (uint32_t z = 0; z < grid.height; ++z)
        if (z != bridge_row)
            grid.cells[z * grid.width + bridge_column] = 0;
    const FlowLimits limits{1, 2560, 64, 256};
    FlowCache fine(160, 64, limits);
    FlowCache loaded(160, 64, limits);
    auto unit = unit_at(8, 16);
    const auto goal = circle(144, 16);
    const auto saved_goal = goal.cell;
    CHECK(query(fine, grid, unit, goal) == FlowResult::fallback);
    CHECK(query(fine, grid, unit, goal) == FlowResult::pending);
    fine.advance(1, 0, grid.sampler());
    CHECK(loaded.restore(fine.state_bytes()));
    for (uint32_t tick = 2; tick < 100; ++tick) {
        const auto before = fine.counters();
        fine.advance(tick, 0, grid.sampler());
        loaded.advance(tick, 0, grid.sampler());
        CHECK(fine.counters().cells_expanded - before.cells_expanded <= limits.work_per_tick);
        CHECK(fine.counters().cells_cleared - before.cells_cleared <= 65'536);
        CHECK(
            std::equal(
                fine.state_bytes().begin(), fine.state_bytes().end(), loaded.state_bytes().begin()
            )
        );
    }
    bool arrived = false;
    uint32_t consumed = 0;
    for (uint32_t tick = 100; tick < 112; ++tick) {
        fine.advance(tick, 0, grid.sampler());
        loaded.advance(tick, 0, grid.sampler());
        std::array<RoutePoint, navigation_capacity> points{}, resumed{};
        uint32_t count{}, resumed_count{};
        auto probes = grid.queries;
        const auto result = fine.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(grid.queries - probes <= limits.route_probes_per_tick);
        probes = grid.queries;
        CHECK(
            loaded.route(context(), unit, goal, resumed, resumed_count, grid.sampler()) == result
        );
        CHECK(grid.queries - probes <= limits.route_probes_per_tick);
        CHECK(count == resumed_count && points == resumed);
        CHECK(
            std::equal(
                fine.state_bytes().begin(), fine.state_bytes().end(), loaded.state_bytes().begin()
            )
        );
        CHECK(result == FlowResult::ready && count >= 2);
        if (result != FlowResult::ready || count < 2)
            return;
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
        if (consumed == 0) {
            CHECK(points[count - 1] != (RoutePoint{2312, 264}));
            CHECK(std::abs(int32_t(points[count - 1][0]) - points[0][0]) <= 64 * 16);
            CHECK(std::abs(int32_t(points[count - 1][1]) - points[0][1]) <= 64 * 16);
        }
        ++consumed;
        unit = unit_at(
            static_cast<int16_t>((points[count - 1][0] - 8) / 16),
            static_cast<int16_t>((points[count - 1][1] - 8) / 16)
        );
        CHECK(goal.cell == saved_goal && goal.shape == GoalShape::circle);
        if (unit.cell_x == goal.cell[0] && unit.cell_z == goal.cell[1]) {
            arrived = true;
            break;
        }
    }
    CHECK(arrived && consumed >= 2);
    CHECK(fine.counters().fields_started == 1 && fine.counters().invalidations == 0);
}

/// Refuses other grid formats and foreign regions without changing the destination cache.
void fine_route_restore_refuses_other_formats_atomically() {
    Grid grid(128, 128);
    const FlowLimits limits{2, 8192, 64, 256};
    FlowCache fine(128, 128, limits);
    constexpr size_t format_offset = 4, stride_offset = 28;
    CHECK(fine.state_bytes()[format_offset] == 4);
    CHECK(fine.state_bytes()[stride_offset] == 2);
    // Both destinations share one 96-cell region and its field.
    CHECK(query(fine, grid, unit_at(4, 4), circle(40, 40)) == FlowResult::fallback);
    CHECK(query(fine, grid, unit_at(4, 4), circle(80, 80)) == FlowResult::pending);
    CHECK(fine.counters().fields_started == 1);
    const std::vector<uint8_t> saved(fine.state_bytes().begin(), fine.state_bytes().end());
    auto forged = saved;
    forged[stride_offset] = 4;
    CHECK(!fine.restore(forged));
    CHECK(std::equal(saved.begin(), saved.end(), fine.state_bytes().begin()));
    // The format word is bytes 4 to 7; every other format is refused.
    for (const uint32_t format : {1u, 2u, 3u, 0x100u + 4u}) {
        forged = saved;
        for (size_t i = 0; i < 4; ++i)
            forged[format_offset + i] = static_cast<uint8_t>(format >> (i * 8));
        CHECK(!fine.restore(forged));
        CHECK(std::equal(saved.begin(), saved.end(), fine.state_bytes().begin()));
    }
    // An admitted region must lie on the map.
    forged = saved;
    constexpr size_t admission_region_x = 128 + 28;
    forged[admission_region_x] = 255;
    CHECK(!fine.restore(forged));
    CHECK(std::equal(saved.begin(), saved.end(), fine.state_bytes().begin()));
    CHECK(fine.restore(saved));
}

/// Gives delayed cohorts a full polling window before a new destination can evict their tree.
void fine_completed_fields_keep_a_polling_window_after_restore() {
    const auto check_window = [](uint32_t completed_tick) {
        Grid grid(128, 32);
        const FlowLimits limits{1, 1024, 2048, 1024};
        FlowCache fine(128, 32, limits);
        FlowCache loaded(128, 32, limits);
        const auto unit = unit_at(8, 16);
        const auto hot = circle(40, 16), cold = circle(112, 16);
        CHECK(query(fine, grid, unit, hot) == FlowResult::fallback);
        CHECK(query(fine, grid, unit, hot) == FlowResult::pending);
        fine.advance(completed_tick, 0, grid.sampler());
        constexpr size_t first_field = 128 + 64 * 48;
        constexpr uint8_t complete_phase = 3;
        CHECK(fine.state_bytes()[first_field] == complete_phase);
        CHECK(query(fine, grid, unit, cold) == FlowResult::fallback);
        CHECK(query(fine, grid, unit, cold) == FlowResult::fallback);
        CHECK(fine.counters().fields_started == 1);
        CHECK(loaded.restore(fine.state_bytes()));
        constexpr uint32_t polling_window = 60;
        for (uint32_t age = 1; age < polling_window; ++age) {
            const auto tick = completed_tick + age;
            const auto before = fine.counters();
            fine.advance(tick, 0, grid.sampler());
            loaded.advance(tick, 0, grid.sampler());
            CHECK(query(fine, grid, unit, cold) == FlowResult::fallback);
            CHECK(query(loaded, grid, unit, cold) == FlowResult::fallback);
            CHECK(fine.counters().fields_started == 1);
            CHECK(fine.counters().cells_expanded == before.cells_expanded);
            CHECK(fine.counters().cells_cleared == before.cells_cleared);
            CHECK(
                std::equal(
                    fine.state_bytes().begin(),
                    fine.state_bytes().end(),
                    loaded.state_bytes().begin()
                )
            );
        }
        // This cohort has not polled since it admitted the field. Its route
        // survives repeated competing requests until the end of the window.
        CHECK(query(fine, grid, unit, hot) == FlowResult::ready);
        CHECK(query(loaded, grid, unit, hot) == FlowResult::ready);
        fine.advance(completed_tick + polling_window, 0, grid.sampler());
        loaded.advance(completed_tick + polling_window, 0, grid.sampler());
        CHECK(query(fine, grid, unit, cold) == FlowResult::pending);
        CHECK(query(loaded, grid, unit, cold) == FlowResult::pending);
        CHECK(query(fine, grid, unit, hot) == FlowResult::fallback);
        CHECK(query(loaded, grid, unit, hot) == FlowResult::fallback);
        CHECK(fine.counters().fields_started == 2);
        CHECK(
            std::equal(
                fine.state_bytes().begin(), fine.state_bytes().end(), loaded.state_bytes().begin()
            )
        );
    };
    check_window(1);
    check_window(std::numeric_limits<uint32_t>::max() - 20);
}

/// Roots no field at a goal no coarse node connects to. A field whose root is
/// closed before it is built fails; another destination may take its storage
/// at once, and otherwise it is given up for 300 ticks and then freed.
void blocked_goals_root_no_field_and_failed_fields_retry() {
    const FlowLimits limits{1, 1024, 2048, 1024};
    const auto unit = unit_at(8, 16);
    const auto first = circle(40, 16), second = circle(112, 16);
    const auto close_first = [](Grid& grid, uint8_t open) {
        for (uint32_t z = 12; z <= 20; ++z)
            for (uint32_t x = 36; x <= 44; ++x)
                grid.cells[z * grid.width + x] = open;
    };
    const auto fail_first = [&](FlowCache& cache, Grid& grid) {
        CHECK(query(cache, grid, unit, first) == FlowResult::fallback);
        CHECK(query(cache, grid, unit, first) == FlowResult::pending);
        close_first(grid, 0);
        cache.advance(1, 0, grid.sampler());
    };
    constexpr size_t first_field = 128 + 64 * 48;
    constexpr uint8_t empty_phase = 0, failed_phase = 4;
    Grid grid(128, 32);
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 104; x < grid.width; ++x)
            grid.cells[z * grid.width + x] = 0;
    FlowCache cache(128, 32, limits);
    // The blocked goal is asked for twice and takes no storage.
    CHECK(query(cache, grid, unit, second) == FlowResult::fallback);
    CHECK(query(cache, grid, unit, second) == FlowResult::fallback);
    CHECK(cache.counters().fields_started == 0);
    fail_first(cache, grid);
    CHECK(cache.counters().fields_started == 1);
    CHECK(cache.state_bytes()[first_field] == failed_phase);
    CHECK(query(cache, grid, unit, first) == FlowResult::fallback);
    for (uint32_t tick = 2; tick <= 300; ++tick)
        cache.advance(tick, 0, grid.sampler());
    CHECK(cache.state_bytes()[first_field] == failed_phase);
    for (uint32_t tick = 301; tick <= 330; ++tick)
        cache.advance(tick, 0, grid.sampler());
    CHECK(cache.state_bytes()[first_field] == empty_phase);
    // Opened again, the destination takes a field without a new admission.
    close_first(grid, 1);
    CHECK(query(cache, grid, unit, first) == FlowResult::pending);
    CHECK(cache.counters().fields_started == 2);

    Grid other(128, 32);
    FlowCache replaced(128, 32, limits);
    fail_first(replaced, other);
    CHECK(replaced.state_bytes()[first_field] == failed_phase);
    CHECK(query(replaced, other, unit, second) == FlowResult::fallback);
    CHECK(query(replaced, other, unit, second) == FlowResult::pending);
    CHECK(replaced.counters().fields_started == 2);
}

/// Resumes full-budget fields whose active frontier uses indices above 65,535.
void maximum_fine_fields_restore_active_wide_frontiers() {
    Grid grid(1024, 512);
    grid.cells[488 * grid.width + 774] = 0;
    const FlowLimits limits{64, 8'388'608, 2048, 65'536};
    FlowCache original(grid.width, grid.height, limits);
    FlowCache restored(grid.width, grid.height, limits);
    constexpr size_t maximum_state_bytes = 41'951'616;
    CHECK(original.state_bytes().size() == maximum_state_bytes);
    const auto read32 = [](std::span<const uint8_t> bytes, size_t at) {
        return uint32_t(bytes[at]) | uint32_t(bytes[at + 1]) << 8 | uint32_t(bytes[at + 2]) << 16 |
               uint32_t(bytes[at + 3]) << 24;
    };
    std::array<Goal, 64> goals{};
    const auto origin = unit_at(8, 8);
    for (size_t i = 0; i < goals.size(); ++i) {
        goals[i] = circle(
            static_cast<int16_t>((i % 11) * 96 + 8), static_cast<int16_t>((i / 11) * 96 + 8)
        );
        CHECK(query(original, grid, origin, goals[i]) == FlowResult::fallback);
        CHECK(query(original, grid, origin, goals[i]) == FlowResult::pending);
    }
    for (uint32_t tick = 1; tick <= 128; ++tick) {
        const auto before = original.counters();
        original.advance(tick, 0, grid.sampler());
        CHECK(original.counters().cells_expanded - before.cells_expanded <= limits.work_per_tick);
        CHECK(original.counters().cells_cleared - before.cells_cleared <= 65'536);
    }
    CHECK(original.counters().cells_cleared == limits.total_cells);
    constexpr size_t coarse_cells = 131'072, metadata_size = 84;
    constexpr size_t last_field = 128 + 64 * 48 + 63 * (metadata_size + coarse_cells * 5);
    constexpr size_t last_queue = last_field + metadata_size + coarse_cells;
    const auto bytes = original.state_bytes();
    constexpr uint32_t building_phase = 2, wide_seed = 125'316;
    CHECK(read32(bytes, last_field) == building_phase);
    CHECK(read32(bytes, last_field + 52) == wide_seed);
    CHECK(read32(bytes, last_queue) == wide_seed);
    CHECK(read32(bytes, last_field + 64) > 1);
    CHECK(read32(bytes, last_queue + 4) > std::numeric_limits<uint16_t>::max());
    CHECK(restored.restore(bytes));
    const auto unit = unit_at(772, 488);
    bool delivered = false;
    for (uint32_t tick = 129; tick <= 132; ++tick) {
        original.advance(tick, 0, grid.sampler());
        restored.advance(tick, 0, grid.sampler());
        std::array<RoutePoint, navigation_capacity> points{}, resumed{};
        uint32_t count{}, resumed_count{};
        const auto result =
            original.route(context(), unit, goals.back(), points, count, grid.sampler());
        CHECK(
            restored.route(context(), unit, goals.back(), resumed, resumed_count, grid.sampler()) ==
            result
        );
        CHECK(count == resumed_count && points == resumed);
        if (result == FlowResult::ready) {
            delivered = true;
            CHECK(count >= 3);
            for (uint32_t i = 1; i < count; ++i)
                CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
        }
        CHECK(original.counters().cells_expanded == restored.counters().cells_expanded);
        CHECK(original.counters().hits == restored.counters().hits);
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                restored.state_bytes().begin()
            )
        );
    }
    CHECK(delivered);
}

/// Delivers a legal nearby prefix while a stale connection farther away waits for repair.
void regional_prefixes_continue_to_the_saved_goal_after_restore() {
    Grid grid(512, 128);
    for (uint32_t x = 0; x <= 256; ++x)
        grid.cells[48 * 512 + x] = 0;
    for (uint32_t z = 48; z <= 80; ++z)
        grid.cells[z * 512 + 256] = 0;
    FlowCache original(512, 128, {1, 16'384, 4096, 256});
    FlowCache restored(512, 128, {1, 16'384, 4096, 256});
    auto unit = unit_at(32, 64);
    const auto goal = circle(480, 64);
    const auto saved_goal = goal.cell;
    (void)query(original, grid, unit, goal);
    (void)query(original, grid, unit, goal);
    finish(original, grid);
    // The old tree crossed row 82. A longer guide would encounter this new
    // barrier before delivering any of the still useful western approach.
    for (uint32_t z = 81; z < 88; ++z)
        grid.cells[z * 512 + 256] = 0;
    bool saved = false, arrived = false, initial_prefix = true;
    uint32_t consumed = 0;
    for (uint32_t tick = 40; tick <= 180; ++tick) {
        const auto before = original.counters();
        original.advance(tick, 0, grid.sampler());
        if (saved)
            restored.advance(tick, 0, grid.sampler());
        CHECK(original.counters().cells_expanded - before.cells_expanded <= 4096);
        CHECK(original.counters().cells_cleared - before.cells_cleared <= 65'536);
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        const auto probes = grid.queries;
        const auto result = original.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(grid.queries - probes <= 256);
        CHECK(goal.cell == saved_goal && goal.shape == GoalShape::circle);
        if (saved) {
            std::array<RoutePoint, navigation_capacity> resumed{};
            uint32_t resumed_count{};
            CHECK(
                restored.route(context(), unit, goal, resumed, resumed_count, grid.sampler()) ==
                result
            );
            CHECK(resumed_count == count);
            CHECK(std::equal(points.begin(), points.begin() + count, resumed.begin()));
            CHECK(
                std::equal(
                    original.state_bytes().begin(),
                    original.state_bytes().end(),
                    restored.state_bytes().begin()
                )
            );
        }
        if (initial_prefix) {
            CHECK(result == FlowResult::ready && count >= 2);
            if (result != FlowResult::ready || count < 2)
                return;
            CHECK(points[count - 1][0] < 256 * 16);
            CHECK(points[count - 1] != (RoutePoint{7688, 1032}));
            CHECK(std::abs(int32_t(points[count - 1][0]) - points[0][0]) <= 1024);
            CHECK(std::abs(int32_t(points[count - 1][1]) - points[0][1]) <= 1024);
            initial_prefix = false;
        }
        if (result == FlowResult::fallback && !saved) {
            CHECK(restored.restore(original.state_bytes()));
            restored.advance(tick, 0, grid.sampler());
            saved = true;
        }
        if (result != FlowResult::ready)
            continue;
        for (uint32_t i = 1; i < count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, points[i - 1], points[i]));
        ++consumed;
        unit = unit_at(
            static_cast<int16_t>((points[count - 1][0] - 8) / 16),
            static_cast<int16_t>((points[count - 1][1] - 8) / 16)
        );
        if (unit.cell_x == goal.cell[0] && unit.cell_z == goal.cell[1]) {
            arrived = true;
            break;
        }
    }
    CHECK(saved && arrived && consumed >= 4);
    CHECK(original.counters().fields_started == 2);
    CHECK(original.counters().invalidations == 1);
}

/// Prunes one visible BFS bend while retaining the origin, goal and later guide.
void one_known_visible_bend_is_pruned_after_the_saved_anchor() {
    Grid grid(64, 64);
    for (uint32_t z = 16; z <= 48; ++z)
        grid.cells[z * 64 + 32] = 0;
    FlowCache cache(64, 64, {1, 1024, 2048});
    FlowCache loaded(64, 64, {1, 1024, 2048});
    auto unit = unit_at(15, 15, 2);
    unit.position.x += 7 << 16;
    unit.position.z += 7 << 16;
    const auto goal = circle(56, 32);
    (void)query(cache, grid, unit, goal, context(1));
    (void)query(cache, grid, unit, goal, context(1));
    finish(cache, grid);
    const std::vector<uint8_t> saved(cache.state_bytes().begin(), cache.state_bytes().end());
    CHECK(loaded.restore(saved));
    std::array<RoutePoint, navigation_capacity> points{}, resumed{};
    uint32_t count{}, resumed_count{};
    const auto before = grid.queries;
    CHECK(cache.route(context(1), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    const auto known_probes = grid.queries - before;
    CHECK(count >= 2);
    CHECK(points[1] != (RoutePoint{304, 240}));
    CHECK(points[0] == (RoutePoint{263, 263}));
    CHECK(points[count - 1] == (RoutePoint{912, 528}));
    CHECK(
        loaded.route(context(1), unit, goal, resumed, resumed_count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(count == resumed_count && points == resumed);
    CHECK(
        std::equal(
            cache.state_bytes().begin(), cache.state_bytes().end(), loaded.state_bytes().begin()
        )
    );

    struct Unknown {
        FlowSampler physical{};
        int32_t x{}, z{};
    } unknown{grid.sampler(), unit.cell_x, unit.cell_z};

    const FlowSampler unseen{
        &unknown, [](void* p, uint32_t klass, uint32_t player, int32_t x, int32_t z) -> uint8_t {
            const auto& source = *static_cast<Unknown*>(p);
            const auto value = source.physical.cell(source.physical.context, klass, player, x, z);
            return x == source.x && z == source.z ? 2 : value;
        }
    };
    CHECK(loaded.restore(saved));
    const auto before_unknown = grid.queries;
    CHECK(
        loaded.route(context(1), unit, goal, resumed, resumed_count, unseen) == FlowResult::ready
    );
    const auto unknown_probes = grid.queries - before_unknown;
    CHECK(resumed_count == count + 1);
    CHECK(resumed[1] == (RoutePoint{304, 240}));
    CHECK(points[0] == resumed[0]);
    CHECK(std::equal(points.begin() + 1, points.begin() + count, resumed.begin() + 2));
    // The unknown start passes the ordinary planner but rejects the one
    // optional visible ray at its first probe; all mandatory work is equal.
    const int32_t target_x = (resumed[2][0] - 16) / 16;
    const int32_t target_z = (resumed[2][1] - 16) / 16;
    const auto dx = static_cast<uint32_t>(std::abs(target_x - unit.cell_x));
    const auto dz = static_cast<uint32_t>(std::abs(target_z - unit.cell_z));
    const uint64_t chord_cost = 1 + std::max(dx, dz) + 2 * std::min(dx, dz);
    CHECK(known_probes > unknown_probes);
    CHECK(known_probes - unknown_probes + 1 <= chord_cost);
    CHECK(chord_cost <= 128);
    CHECK(goal.cell == (std::array<int16_t, 2>{56, 32}));

    // The unknown-only first probe separates mandatory work from the extra
    // visible chord. The root's one-probe goal chord is also optional: a
    // quota too small for a whole goal branch skips it. Give the ordinary
    // guide exactly the remaining work plus one spare.
    FlowCache limited(64, 64, {1, 1024, 2048, static_cast<uint32_t>(unknown_probes - 1)});
    (void)query(limited, grid, unit, goal, context(1));
    (void)query(limited, grid, unit, goal, context(1));
    finish(limited, grid);
    const auto before_limited = grid.queries;
    CHECK(
        limited.route(context(1), unit, goal, resumed, resumed_count, grid.sampler()) ==
        FlowResult::ready
    );
    CHECK(grid.queries - before_limited + 2 == unknown_probes);
    CHECK(resumed_count == count + 1);
    const auto limited_bytes = limited.state_bytes();
    CHECK(
        limited_bytes[60] == 1 && limited_bytes[61] == 0 && limited_bytes[62] == 0 &&
        limited_bytes[63] == 0
    );
}

/// Unknown terrain and a newly blocked chord retain the already valid guide.
void optional_visible_chords_fall_back_without_invalidating_the_field() {
    Grid grid(64, 64);
    for (uint32_t z = 16; z <= 48; ++z)
        grid.cells[z * 64 + 32] = 0;
    FlowCache cache(64, 64, {1, 1024, 2048});
    auto unit = unit_at(15, 15, 2);
    unit.position.x += 7 << 16;
    unit.position.z += 7 << 16;
    const auto goal = circle(56, 32);
    (void)query(cache, grid, unit, goal, context(1));
    (void)query(cache, grid, unit, goal, context(1));
    finish(cache, grid);

    struct Fog {
        FlowSampler physical{};
    } fog{grid.sampler()};

    const FlowSampler unseen{
        &fog, [](void* p, uint32_t klass, uint32_t player, int32_t x, int32_t z) -> uint8_t {
            const auto& sampler = static_cast<Fog*>(p)->physical;
            const auto value = sampler.cell(sampler.context, klass, player, x, z);
            return x == 24 && z == 15 ? 2 : value;
        }
    };
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(cache.route(context(1), unit, goal, points, count, unseen) == FlowResult::ready);
    CHECK(count >= 3 && points[1] == (RoutePoint{304, 240}));
    const auto unknown_count = count;
    const auto unknown_points = points;
    // Cell (24,16) blocks the chord's origins on row 15, but no origin of the
    // guide along row 14.
    grid.cells[16 * 64 + 24] = 0;
    CHECK(cache.route(context(1), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    CHECK(count == unknown_count && points == unknown_points);
    CHECK(cache.counters().fields_started == 1);
    CHECK(cache.counters().invalidations == 0);
}

/// A longer clear ray cannot consume more than the optional per-request allowance.
void optional_visible_chords_obey_the_per_request_cap() {
    Grid grid(128, 128);
    for (uint32_t z = 80; z < 128; ++z)
        grid.cells[z * 128 + 100] = 0;
    FlowCache cache(128, 128, {1, 4096, 2048});
    const auto unit = unit_at(4, 46, 2);
    const auto goal = circle(112, 84);
    (void)query(cache, grid, unit, goal, context(1));
    (void)query(cache, grid, unit, goal, context(1));
    finish(cache, grid);
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(cache.route(context(1), unit, goal, points, count, grid.sampler()) == FlowResult::ready);
    CHECK(count == 3);
    const int32_t target_x = (points[2][0] - 16) / 16;
    const int32_t target_z = (points[2][1] - 16) / 16;
    const auto dx = static_cast<uint32_t>(std::abs(target_x - unit.cell_x));
    const auto dz = static_cast<uint32_t>(std::abs(target_z - unit.cell_z));
    CHECK(1 + std::max(dx, dz) + 2 * std::min(dx, dz) == 129);
    CHECK(points[0] == (RoutePoint{80, 752}));
    CHECK(points[count - 1] != (RoutePoint{1808, 1360}));
}

/// An off-centre start can cross a blocked origin missed by a centre-to-centre ray.
void visible_shortcuts_keep_off_centre_footprints_clear() {
    for (const int16_t footprint : {int16_t{1}, int16_t{2}})
        for (const bool transpose : {false, true}) {
            Grid grid(32, 32);
            const auto plot = [&](uint32_t x, uint32_t z) {
                return transpose ? x * grid.width + z : z * grid.width + x;
            };
            grid.cells[plot(0, static_cast<uint32_t>(footprint))] = 0;
            grid.cells[plot(12, 3)] = 0;
            FlowCache cache(32, 32, {1, 256, 2048});
            auto unit = unit_at(0, 0, footprint);
            if (transpose)
                unit.position.x += 7 << 16;
            else
                unit.position.z += 7 << 16;
            const auto goal = transpose ? circle(4, 16) : circle(16, 4);
            const auto ctx = context(static_cast<uint32_t>(footprint - 1));
            (void)query(cache, grid, unit, goal, ctx);
            (void)query(cache, grid, unit, goal, ctx);
            finish(cache, grid);
            std::array<RoutePoint, navigation_capacity> points{};
            uint32_t count{};
            CHECK(cache.route(ctx, unit, goal, points, count, grid.sampler()) == FlowResult::ready);
            const auto centre = static_cast<int16_t>(footprint * 8);
            const RoutePoint required = transpose ? RoutePoint{centre, int16_t(32 + centre)}
                                                  : RoutePoint{int16_t(32 + centre), centre};
            CHECK(count == 4);
            CHECK(points[1] == required);
            CHECK(
                points[0] == (RoutePoint{
                                 static_cast<int16_t>(unit.position.x >> 16),
                                 static_cast<int16_t>(unit.position.z >> 16)
                             })
            );
            CHECK(
                goal.cell ==
                (transpose ? std::array<int16_t, 2>{4, 16} : std::array<int16_t, 2>{16, 4})
            );
        }
}

/// Produces the origin sequence from an independently sorted list of boundary events.
std::vector<std::array<int16_t, 2>>
sorted_segment_origins(const footprint_segment_detail::Segment& segment) {
    using namespace footprint_segment_detail;

    struct Event {
        int64_t numerator{}, denominator{};
        unsigned axis{};
    };

    std::vector<Event> events;
    std::array<int16_t, 2> step{};
    for (unsigned axis = 0; axis < 2; ++axis) {
        const auto delta = segment.to[axis] - segment.from[axis];
        step[axis] = static_cast<int16_t>((delta > 0) - (delta < 0));
        if (delta > 0)
            for (int64_t line = (int64_t(segment.first[axis]) + 1) * cell_step;
                 line <= segment.to[axis];
                 line += cell_step)
                events.push_back({line - segment.from[axis], delta, axis});
        else if (delta < 0)
            for (int64_t line = int64_t(segment.first[axis]) * cell_step; line > segment.to[axis];
                 line -= cell_step)
                events.push_back({segment.from[axis] - line, -delta, axis});
    }
    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        const auto left = a.numerator * b.denominator;
        const auto right = b.numerator * a.denominator;
        return left != right ? left < right : a.axis < b.axis;
    });
    auto cell = segment.first;
    std::vector<std::array<int16_t, 2>> cells{cell};
    for (size_t at = 0; at < events.size();) {
        const auto& first = events[at];
        const bool diagonal =
            at + 1 < events.size() && first.numerator * events[at + 1].denominator ==
                                          events[at + 1].numerator * first.denominator;
        if (diagonal) {
            CHECK(first.axis != events[at + 1].axis);
            cells.push_back({static_cast<int16_t>(cell[0] + step[0]), cell[1]});
            cells.push_back({cell[0], static_cast<int16_t>(cell[1] + step[1])});
            cell[0] = static_cast<int16_t>(cell[0] + step[0]);
            cell[1] = static_cast<int16_t>(cell[1] + step[1]);
            at += 2;
        } else {
            cell[first.axis] = static_cast<int16_t>(cell[first.axis] + step[first.axis]);
            ++at;
        }
        cells.push_back(cell);
    }
    CHECK(cell == segment.last);
    return cells;
}

/// Exact fixed traversal agrees with sorted events across fractions, signs and footprints.
void exact_footprint_segments_cover_boundary_events() {
    namespace segment = footprint_segment_detail;
    constexpr std::array<int32_t, 6> offsets{-8 * 65536, -7 * 65536, -1, 0, 1, 8 * 65536 - 1};
    uint32_t cases = 0;
    for (const auto footprint : {std::array<int16_t, 2>{1, 1}, {2, 2}, {2, 1}})
        for (uint32_t sample = 0; sample < 2000; ++sample) {
            oa::Unit unit{};
            unit.cell_x = static_cast<int16_t>(int(sample % 5) - 2);
            unit.cell_z = static_cast<int16_t>(int((sample / 5) % 5) - 2);
            unit.footprint_x = footprint[0];
            unit.footprint_z = footprint[1];
            unit.position.x = static_cast<int32_t>(
                (int64_t(unit.cell_x) * 16 + footprint[0] * 8) * 65536 +
                offsets[sample % offsets.size()]
            );
            unit.position.z = static_cast<int32_t>(
                (int64_t(unit.cell_z) * 16 + footprint[1] * 8) * 65536 +
                offsets[(sample / 6) % offsets.size()]
            );
            const FlowContext ctx{
                0, 0, 0, 0, static_cast<uint32_t>(footprint[0]), static_cast<uint32_t>(footprint[1])
            };
            const RoutePoint target{
                static_cast<int16_t>(
                    (int((sample * 7) % 17) - 8) * 16 + footprint[0] * 8 + int(sample % 3) - 1
                ),
                static_cast<int16_t>(
                    (int((sample * 11) % 17) - 8) * 16 + footprint[1] * 8 + int((sample / 3) % 3) -
                    1
                )
            };
            segment::Segment line{};
            CHECK(segment::make_segment(unit, ctx, target, line));
            const auto expected = sorted_segment_origins(line);
            const auto bound = segment::probe_bound(line);
            std::vector<std::array<int16_t, 2>> actual;
            uint32_t count{};
            CHECK(
                segment::visit_origins(
                    line,
                    bound,
                    [&](int32_t x, int32_t z) {
                        actual.push_back({static_cast<int16_t>(x), static_cast<int16_t>(z)});
                        return true;
                    },
                    count
                )
            );
            CHECK(actual == expected && count == expected.size() && count <= bound);
            uint32_t calls = 0;
            CHECK(!segment::visit_origins(
                line,
                bound - 1,
                [&](int32_t, int32_t) {
                    ++calls;
                    return true;
                },
                count
            ));
            CHECK(calls == 0 && count == 0);
            ++cases;
        }
    CHECK(cases == 6000);

    const auto check_cells =
        [](int32_t from, RoutePoint target, const std::vector<std::array<int16_t, 2>>& expected) {
            auto unit = unit_at(0, 0);
            unit.position.x = unit.position.z = from;
            segment::Segment line{};
            CHECK(segment::make_segment(unit, context(), target, line));
            std::vector<std::array<int16_t, 2>> actual;
            uint32_t count{};
            CHECK(
                segment::visit_origins(
                    line,
                    segment::probe_bound(line),
                    [&](int32_t x, int32_t z) {
                        actual.push_back({static_cast<int16_t>(x), static_cast<int16_t>(z)});
                        return true;
                    },
                    count
                )
            );
            CHECK(actual == expected && count == expected.size());
        };
    // A negative ray leaves the start boundary immediately, whereas a negative
    // endpoint on that boundary stays in its native half-open cell.
    check_cells(0, {-16, -16}, {{0, 0}, {-1, 0}, {0, -1}, {-1, -1}});
    check_cells(8 * 65536, {0, 0}, {{0, 0}});
    check_cells(8 * 65536, {16, 16}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}});

    auto long_unit = unit_at(0, 0);
    long_unit.cell_x = -1024;
    long_unit.position.x = static_cast<int32_t>((int64_t(-1024) * 16 + 8) * 65536);
    segment::Segment long_line{};
    CHECK(segment::make_segment(long_unit, context(), {16376, 8}, long_line));
    CHECK(segment::probe_bound(long_line) == segment::maximum_origins);
    uint32_t long_count{}, long_calls{};
    CHECK(
        segment::visit_origins(
            long_line,
            segment::maximum_origins,
            [&](int32_t, int32_t) {
                ++long_calls;
                return true;
            },
            long_count
        )
    );
    CHECK(long_count == segment::maximum_origins && long_calls == long_count);
    CHECK(segment::make_segment(long_unit, context(), {16392, 8}, long_line));
    CHECK(segment::probe_bound(long_line) == segment::maximum_origins + 1);
    long_calls = 0;
    CHECK(!segment::visit_origins(
        long_line,
        segment::maximum_origins,
        [&](int32_t, int32_t) {
            ++long_calls;
            return true;
        },
        long_count
    ));
    CHECK(long_count == 0 && long_calls == 0);

    auto unit = unit_at(0, 0, 2);
    unit.position.z = 23 * 65536;
    segment::Segment line{};
    CHECK(segment::make_segment(unit, context(1), {144, 80}, line));
    std::vector<std::array<int16_t, 2>> cells;
    uint32_t count{};
    CHECK(
        segment::visit_origins(
            line,
            128,
            [&](int32_t x, int32_t z) {
                cells.push_back({static_cast<int16_t>(x), static_cast<int16_t>(z)});
                return true;
            },
            count
        )
    );
    CHECK(
        cells.size() >= 2 && cells[0] == (std::array<int16_t, 2>{0, 0}) &&
        cells[1] == (std::array<int16_t, 2>{0, 1})
    );
    ++unit.cell_x;
    CHECK(!segment::make_segment(unit, context(1), {144, 80}, line));
    --unit.cell_x;
    CHECK(!segment::make_segment(unit, context(), {144, 80}, line));
    unit.position.x = std::numeric_limits<int32_t>::min();
    CHECK(!segment::make_segment(unit, context(1), {144, 80}, line));
}

void malformed_frontiers_are_rejected() {
    Grid grid(32, 32);
    FlowCache cache(32, 32, {1, 256, 1}), restored(32, 32, {1, 256, 1});
    const auto unit = unit_at(4, 4);
    const auto goal = circle(24, 24);
    (void)query(cache, grid, unit, goal);
    (void)query(cache, grid, unit, goal);
    const auto write32 = [](std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
        for (uint32_t i = 0; i < 4; ++i)
            bytes[offset + i] = static_cast<uint8_t>(value >> (i * 8));
    };
    constexpr size_t field = 128 + 64 * 48;
    std::vector<uint8_t> broken(cache.state_bytes().begin(), cache.state_bytes().end());
    write32(broken, field + 56, 256); // clearing cannot resume beyond its last cell
    CHECK(!restored.restore(broken));
    // One expansion a tick discovers all 16x16 nodes.
    for (uint32_t tick = 1; tick < 260; ++tick)
        cache.advance(tick, 0, grid.sampler());
    CHECK(restored.restore(cache.state_bytes()));
    broken.assign(cache.state_bytes().begin(), cache.state_bytes().end());
    constexpr size_t directions = field + 84, queue = directions + 256;
    write32(broken, queue + 4, broken[queue]); // duplicate seed queue entry
    CHECK(!restored.restore(broken));
    broken.assign(cache.state_bytes().begin(), cache.state_bytes().end());
    // Adjacent non-root nodes now point at one another. Queue uniqueness
    // and discovered count remain valid, but parent-before-child cannot.
    broken[directions] = 0;
    broken[directions + 1] = 4;
    CHECK(!restored.restore(broken));
    broken.assign(cache.state_bytes().begin(), cache.state_bytes().end());
    write32(broken, field + 72, 2); // dirty state is a boolean
    CHECK(!restored.restore(broken));
}

/// The world point a route to a footprint-origin cell of `context()` ends on.
RoutePoint cell_point(int16_t x, int16_t z) {
    return {static_cast<int16_t>(x * 16 + 8), static_cast<int16_t>(z * 16 + 8)};
}

/// Limits with landmass labels for one movement class and player.
FlowLimits landmass_limits(uint32_t work = FlowLimits{}.landmass_work_per_tick) {
    FlowLimits limits{4, 16'384, 2048, 65'536};
    limits.landmass_slots = 1;
    limits.landmass_work_per_tick = work;
    return limits;
}

/// Blocks a channel of water at columns 60 to 67, from the top row to the
/// bottom, splitting a 128 by 64 map into two landmasses of 960 nodes.
void cut_channel(Grid& grid, uint8_t open = 0) {
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 60; x < 68; ++x)
            grid.cells[z * grid.width + x] = open;
}

/// What a route asked for until it was ready came to.
struct Settled {
    bool ready{};
    RoutePoint destination{};
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
};

/// Asks for a route tick after tick, advancing the cache between requests,
/// until it is ready or `ticks` ticks have passed.
Settled settle(
    FlowCache& cache,
    const FlowSampler& sampler,
    const oa::Unit& unit,
    const Goal& goal,
    uint32_t& tick,
    FlowContext ctx = context(),
    uint32_t ticks = 200
) {
    Settled settled;
    for (uint32_t attempt = 0; attempt <= ticks; ++attempt) {
        settled.ready =
            cache.route(
                ctx, unit, goal, settled.points, settled.count, sampler, &settled.destination
            ) == FlowResult::ready;
        if (settled.ready)
            break;
        cache.advance(++tick, ctx.static_revision, sampler);
    }
    return settled;
}

/// A goal on another landmass, in the water between or off the map is
/// replaced by the node of the unit's own landmass nearest it, straight across
/// the water, and each landmass has fields of its own.
void unreachable_goals_take_the_nearest_node_of_the_unit_landmass() {
    Grid grid(128, 64);
    cut_channel(grid);
    FlowCache cache(128, 64, landmass_limits());
    uint32_t tick = 0;
    const auto west = unit_at(8, 32), east = unit_at(120, 32);
    const auto expect = [&](const oa::Unit& unit, const Goal& goal, RoutePoint destination) {
        const auto settled = settle(cache, grid.sampler(), unit, goal, tick);
        CHECK(settled.ready);
        CHECK(settled.destination == destination);
        CHECK(settled.count >= 2 && settled.points[settled.count - 1] == destination);
        for (uint32_t i = 1; i < settled.count; ++i)
            CHECK(segment_avoids_blocked_cells(grid, settled.points[i - 1], settled.points[i]));
    };
    // The far shore, the water and past the west edge of the map.
    expect(west, circle(100, 32), cell_point(58, 32));
    expect(west, circle(63, 20), cell_point(58, 20));
    expect(west, circle(-40, 10), cell_point(0, 10));
    expect(east, circle(20, 32), cell_point(68, 32));
    // Both shores' goals lie in the first 96-cell region, but each landmass
    // builds its own field.
    CHECK(cache.counters().fields_started == 2);
    // A goal on the unit's own landmass is kept.
    expect(west, circle(40, 50), cell_point(40, 50));
}

/// A unit on a landmass below 256 nodes keeps its goal; a unit on a larger
/// one whose goal is on the small one is sent to its own shore.
void small_landmasses_keep_their_goals() {
    Grid grid(128, 64);
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 64; x < grid.width; ++x) {
            const bool island = x >= 80 && x < 96 && z >= 8 && z < 24;
            grid.cells[z * grid.width + x] = island ? 1 : 0;
        }
    FlowCache cache(128, 64, landmass_limits());
    uint32_t tick = 0;
    const auto marooned = settle(cache, grid.sampler(), unit_at(88, 16), circle(8, 32), tick);
    CHECK(!marooned.ready);
    CHECK(marooned.destination == (RoutePoint{}));
    const auto ashore = settle(cache, grid.sampler(), unit_at(8, 16), circle(88, 16), tick);
    CHECK(ashore.ready && ashore.destination == cell_point(62, 16));
}

/// Ground the player has not seen counts as passable, so a channel nobody has
/// seen joins its shores and no goal is replaced.
void unseen_water_joins_landmasses() {
    Grid grid(128, 64);
    cut_channel(grid);
    const FlowSampler fogged{
        &grid, [](void* p, uint32_t klass, uint32_t player, int32_t x, int32_t z) -> uint8_t {
            const auto& g = *static_cast<Grid*>(p);
            if (x >= 60 && x < 68 && z >= 0 && static_cast<uint32_t>(z) < g.height)
                return 2;
            return const_cast<Grid&>(g).sampler().cell(p, klass, player, x, z);
        }
    };
    FlowCache cache(128, 64, landmass_limits());
    uint32_t tick = 0;
    const auto settled = settle(cache, fogged, unit_at(8, 32), circle(100, 32), tick);
    CHECK(settled.ready && settled.destination == cell_point(100, 32));
}

/// Landmass work stays within its budget, and labels made again after the
/// map changes join landmasses a new crossing connects.
void landmass_work_is_bounded_and_follows_map_changes() {
    Grid grid(128, 64);
    cut_channel(grid);
    constexpr uint32_t work = 512;
    FlowCache cache(128, 64, landmass_limits(work));
    const auto west = unit_at(8, 32);
    const auto far_shore = circle(100, 32);
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    CHECK(
        cache.route(context(), west, far_shore, points, count, grid.sampler()) ==
        FlowResult::pending
    );
    uint32_t tick = 0, labelling_ticks = 0;
    uint64_t most = 0;
    while (cache.route(context(), west, far_shore, points, count, grid.sampler()) ==
               FlowResult::pending &&
           tick < 200) {
        const auto before = grid.queries;
        cache.advance(++tick, 0, grid.sampler());
        most = std::max(most, grid.queries - before);
        ++labelling_ticks;
    }
    // Each probe is a unit of work; a reached cell's last neighbours may run
    // past the budget.
    CHECK(most <= work + 4);
    CHECK(labelling_ticks > 4);
    auto settled = settle(cache, grid.sampler(), west, far_shore, tick);
    CHECK(settled.ready && settled.destination == cell_point(58, 32));
    // A causeway opens the channel at revision 1. The labels keep serving
    // until they are made again, at least 300 ticks after they were made.
    for (uint32_t z = 28; z < 36; ++z)
        for (uint32_t x = 60; x < 68; ++x)
            grid.cells[z * grid.width + x] = 1;
    const auto opened = tick;
    bool crossed = false;
    while (!crossed && tick < opened + 600) {
        cache.advance(++tick, 1, grid.sampler());
        settled = settle(cache, grid.sampler(), west, far_shore, tick, context(0, 1), 0);
        crossed = settled.ready && settled.destination == cell_point(100, 32);
        if (settled.ready && !crossed)
            CHECK(settled.destination == cell_point(58, 32));
    }
    CHECK(crossed);
    CHECK(tick >= opened + 300 - labelling_ticks);
}

/// Restoring the state halfway through labelling or a nearest-node map goes on
/// exactly as the original, and malformed landmass bytes are refused whole.
void landmass_work_resumes_after_restore_and_refuses_malformed_bytes() {
    Grid grid(128, 64);
    cut_channel(grid);
    const auto limits = landmass_limits(64);
    FlowCache original(128, 64, limits), restored(128, 64, limits);
    const auto west = unit_at(8, 32);
    const auto far_shore = circle(100, 32);
    bool ready = false;
    for (uint32_t tick = 1; tick <= 400 && !ready; ++tick) {
        std::array<RoutePoint, navigation_capacity> a{}, b{};
        uint32_t ac{}, bc{};
        RoutePoint ad{}, bd{};
        const auto ar = original.route(context(), west, far_shore, a, ac, grid.sampler(), &ad);
        const auto br = restored.route(context(), west, far_shore, b, bc, grid.sampler(), &bd);
        CHECK(ar == br && ac == bc && a == b && ad == bd);
        ready = ar == FlowResult::ready;
        if (ready)
            CHECK(ad == cell_point(58, 32));
        original.advance(tick, 0, grid.sampler());
        restored.advance(tick, 0, grid.sampler());
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                restored.state_bytes().begin()
            )
        );
        if (tick % 7 == 0)
            CHECK(restored.restore(original.state_bytes()));
    }
    CHECK(ready);

    // The landmass section follows the fields: its header, one label slot of
    // 32 bytes and labels, two nearest-node slots of 24 bytes and nodes, and
    // the labels being built, four bytes a node each; then each footprint
    // cell's state, one byte, and the flood queue, four bytes a cell.
    constexpr size_t nodes = 64 * 32, fields = 4, footprint_cells = 128 * 64;
    constexpr size_t section = 128 + 64 * 48 + fields * (84 + nodes * 5);
    constexpr size_t labels = section + 64 + 32, nearest = section + 64 + 32 + nodes * 4;
    constexpr size_t job_kind = section + 12, job_slot = section + 16;
    const auto write32 = [](std::vector<uint8_t>& bytes, size_t offset, uint32_t value) {
        for (uint32_t i = 0; i < 4; ++i)
            bytes[offset + i] = static_cast<uint8_t>(value >> (i * 8));
    };
    const std::vector<uint8_t> saved(original.state_bytes().begin(), original.state_bytes().end());
    CHECK(saved.size() == section + 64 + 32 + 2 * 24 + 4 * nodes * 4 + footprint_cells * 5);
    const auto refused = [&](size_t offset, uint32_t value) {
        auto broken = saved;
        write32(broken, offset, value);
        CHECK(!restored.restore(broken));
        CHECK(std::equal(saved.begin(), saved.end(), restored.state_bytes().begin()));
    };
    CHECK(restored.restore(saved));
    // A landmass is named by its first footprint cell, which comes before every
    // node of it: node 10 is the origin of cell 20.
    refused(labels + 4 * 10, 21);
    // A nearest node lies on the map.
    refused(nearest + 24 + 4 * 5, uint32_t(nodes));
    // The running job's kind and slot are in range.
    refused(job_kind, 3);
    auto running = saved;
    write32(running, job_kind, 1);
    write32(running, job_slot, 1);
    CHECK(!restored.restore(running));
    // Another slot count is another cache.
    refused(section, 2);
    CHECK(restored.restore(saved));
}

/// A grid with each player's own ground units at its coarse nodes.
struct Crowds {
    Grid& grid;
    uint32_t columns, rows;
    std::array<std::vector<uint32_t>, 3> units;
    uint64_t asked{};

    explicit Crowds(Grid& g) : grid(g), columns((g.width + 1) / 2), rows((g.height + 1) / 2) {
        for (auto& player : units)
            player.assign(size_t(columns) * rows, 0);
    }

    /// Stands `count` units of `player` at each node of a rectangle of nodes.
    void
    stand(uint32_t player, uint32_t x0, uint32_t z0, uint32_t x1, uint32_t z1, uint32_t count) {
        for (uint32_t z = z0; z <= z1; ++z)
            for (uint32_t x = x0; x <= x1; ++x)
                units[player][size_t(z) * columns + x] = count;
    }

    void clear() {
        for (auto& player : units)
            std::fill(player.begin(), player.end(), 0u);
    }

    FlowSampler sampler() {
        return {
            this,
            [](void* p, uint32_t klass, uint32_t player, int32_t x, int32_t z) -> uint8_t {
                auto inner = static_cast<Crowds*>(p)->grid.sampler();
                return inner.cell(inner.context, klass, player, x, z);
            },
            [](void* p, uint32_t player, int32_t column, int32_t row) -> uint32_t {
                auto& c = *static_cast<Crowds*>(p);
                ++c.asked;
                CHECK(
                    column >= 0 && row >= 0 && uint32_t(column) < c.columns &&
                    uint32_t(row) < c.rows
                );
                return player < c.units.size() ? c.units[player][size_t(row) * c.columns + column]
                                               : 0;
            }
        };
    }
};

/// Asks for routes tick after tick, advancing the cache between ticks, and
/// tells for each tick and request whether it was ready and led to its
/// expected destination.
struct TurnTaking {
    struct Request {
        FlowContext ctx;
        oa::Unit unit;
        Goal goal;
        RoutePoint destination;
    };

    std::vector<Request> requests;
    std::vector<std::vector<bool>> served;

    void run(FlowCache& cache, Grid& grid, uint32_t ticks) {
        served.assign(requests.size(), std::vector<bool>(ticks + 1));
        for (uint32_t tick = 1; tick <= ticks; ++tick) {
            for (size_t i = 0; i < requests.size(); ++i) {
                auto& r = requests[i];
                std::array<RoutePoint, navigation_capacity> points{};
                uint32_t count{};
                RoutePoint destination{};
                served[i][tick] =
                    cache.route(
                        r.ctx, r.unit, r.goal, points, count, grid.sampler(), &destination
                    ) == FlowResult::ready &&
                    destination == r.destination;
            }
            cache.advance(tick, 0, grid.sampler());
        }
    }

    /// Returns the first tick from `from` on at which request `i` was served
    /// or not, or zero when none.
    uint32_t first(size_t i, uint32_t from, bool value = true) const {
        for (uint32_t tick = from; tick < served[i].size(); ++tick)
            if (served[i][tick] == value)
                return tick;
        return 0;
    }
};

/// With more movement classes and players asking than there are label
/// slots, each takes its turn: the slot held longest passes to another once
/// its owner has held it 900 ticks, and no other changes owner within 300
/// ticks of that. With slots enough, no owner loses its slot.
void landmass_slots_take_turns_when_every_slot_is_in_use() {
    Grid grid(128, 64);
    cut_channel(grid);
    TurnTaking turns;
    for (uint32_t player = 0; player < 2; ++player) {
        auto ctx = context();
        ctx.player = player;
        turns.requests.push_back({ctx, unit_at(8, 32), circle(100, 32), cell_point(58, 32)});
    }
    {
        FlowCache cache(128, 64, landmass_limits());
        turns.run(cache, grid, 2100);
        // Player 0 asks first and is served within a few ticks; player 1,
        // asking every tick, finds the slot in use and is not served.
        const auto first0 = turns.first(0, 1);
        CHECK(first0 != 0 && first0 < 100);
        const auto first1 = turns.first(1, 1);
        // Player 0 has held the slot 900 ticks from tick 1: player 1's turn,
        // once its labels and map are made.
        CHECK(first1 > 901 && first1 < 1000);
        CHECK(turns.first(0, first0, false) > 901 && turns.first(0, first0, false) <= first1);
        // Player 0 waits until player 1 has held it 900 ticks.
        const auto back0 = turns.first(0, first1);
        CHECK(back0 > first1 + 800 && back0 < first1 + 1000);
        CHECK(turns.first(1, first1, false) <= back0);
    }
    {
        // Two slots: both served from the start, and kept.
        auto limits = landmass_limits();
        limits.landmass_slots = 2;
        FlowCache cache(128, 64, limits);
        turns.run(cache, grid, 2100);
        for (size_t i = 0; i < 2; ++i) {
            const auto first = turns.first(i, 1);
            CHECK(first != 0 && first < 200);
            CHECK(turns.first(i, first, false) == 0);
        }
    }
}

/// With more landmasses needing a nearest-node map than there are maps, each
/// takes its turn as label slots do.
void nearest_maps_take_turns_when_every_map_is_in_use() {
    // Three landmasses split by channels at columns 40 to 47 and 88 to 95; a
    // unit on each heads for water, and one label slot has two maps.
    Grid grid(128, 64);
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 0; x < grid.width; ++x)
            if ((x >= 40 && x < 48) || (x >= 88 && x < 96))
                grid.cells[z * grid.width + x] = 0;
    TurnTaking turns;
    turns.requests = {
        {context(), unit_at(8, 32), circle(44, 32), cell_point(38, 32)},
        {context(), unit_at(60, 32), circle(92, 32), cell_point(86, 32)},
        {context(), unit_at(110, 32), circle(92, 32), cell_point(96, 32)},
    };
    FlowCache cache(128, 64, landmass_limits());
    turns.run(cache, grid, 2100);
    const auto first_west = turns.first(0, 1), first_middle = turns.first(1, 1);
    CHECK(first_west != 0 && first_west < 200 && first_middle != 0 && first_middle < 200);
    // The east waits until the west's map, asked for first, has served 900
    // ticks; the west then waits 300 ticks for the middle's map, and the
    // middle at least 300 more for the east's.
    const auto first_east = turns.first(2, 1);
    CHECK(first_east > 900 && first_east < 1000);
    const auto lost_west = turns.first(0, first_west, false);
    CHECK(lost_west > 900 && lost_west <= first_east);
    const auto back_west = turns.first(0, first_east);
    CHECK(back_west >= lost_west + 300 && back_west < lost_west + 400);
    CHECK(
        turns.first(1, first_middle, false) > 1000 &&
        turns.first(1, first_middle, false) <= back_west
    );
    CHECK(turns.first(2, first_east, false) >= back_west + 300);
}

/// Limits with crowds shaping the fields: the match's weight and rebuild ticks.
FlowLimits
crowd_limits(uint32_t fields, uint32_t work, uint32_t weight = 6, uint32_t rebuild = 240) {
    FlowLimits limits{fields, 16'384, work, 65'536};
    limits.crowd_weight = weight;
    limits.crowd_rebuild_ticks = rebuild;
    return limits;
}

/// Admits a field for the goal and advances the cache until it completes.
void build_field(
    FlowCache& cache,
    Crowds& crowds,
    const oa::Unit& unit,
    const Goal& goal,
    FlowContext ctx = context(),
    uint32_t first_tick = 1
) {
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    (void)cache.route(ctx, unit, goal, points, count, crowds.sampler());
    (void)cache.route(ctx, unit, goal, points, count, crowds.sampler());
    for (uint32_t tick = first_tick; tick < first_tick + 39; ++tick)
        cache.advance(tick, ctx.static_revision, crowds.sampler());
}

/// Reads a little-endian word of saved bytes.
uint32_t word_at(std::span<const uint8_t> bytes, size_t at) {
    CHECK(at + 4 <= bytes.size());
    return uint32_t(bytes[at]) | uint32_t(bytes[at + 1]) << 8 | uint32_t(bytes[at + 2]) << 16 |
           uint32_t(bytes[at + 3]) << 24;
}

void write_word(std::vector<uint8_t>& bytes, size_t at, uint32_t value) {
    for (uint32_t i = 0; i < 4; ++i)
        bytes[at + i] = static_cast<uint8_t>(value >> (i * 8));
}

/// Where field `index` starts in a cache without landmass slots.
size_t field_at(uint32_t cells, uint32_t index) {
    return 128 + 64 * 48 + size_t(index) * (84 + size_t(cells) * 5);
}

/// Where the parts of a landmass job lie in the saved state of a 128 by 64
/// map with landmass_limits(): four fields, then the landmass section.
struct LandmassLayout {
    static constexpr size_t nodes = 64 * 32, fields = 4, footprint_cells = 128 * 64;
    static constexpr size_t section = 128 + 64 * 48 + fields * (84 + nodes * 5);
    static constexpr size_t job_kind = section + 12, job_step = section + 20;
    static constexpr size_t job_cursor = section + 24, job_head = section + 28;
    static constexpr size_t job_tail = section + 32, job_flood = section + 36;
    static constexpr size_t job_flood_nodes = section + 44;
    /// The label slot, its two nearest-node slots, then the labels being
    /// built, each footprint cell's state and the flood queue.
    static constexpr size_t labels_slot = section + 64,
                            nearest_slots = labels_slot + 32 + nodes * 4;
    static constexpr size_t build = nearest_slots + 2 * (24 + nodes * 4);
    static constexpr size_t cells = build + nodes * 4, queue = cells + footprint_cells;
};

/// Asks for a far-shore route and advances a cache over the channel map one
/// tick at a time until `stop` holds for its saved state.
///
/// @return the saved state at that tick, or empty when it never held
template <typename Stop>
std::vector<uint8_t>
label_until(FlowCache& cache, Grid& grid, Stop stop, uint32_t& tick, uint32_t ticks = 400) {
    const auto west = unit_at(8, 32);
    const auto far_shore = circle(100, 32);
    for (const auto last = tick + ticks; tick < last;) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        (void)cache.route(context(), west, far_shore, points, count, grid.sampler());
        cache.advance(++tick, 0, grid.sampler());
        const auto bytes = cache.state_bytes();
        if (stop(bytes))
            return {bytes.begin(), bytes.end()};
    }
    return {};
}

/// A saved flood whose queue repeats a cell is refused: flooding on from it
/// would put more cells than the queue holds, past the end of the state.
void landmass_floods_that_repeat_a_cell_are_refused() {
    using L = LandmassLayout;
    Grid grid(128, 64);
    cut_channel(grid);
    const auto limits = landmass_limits(64);
    FlowCache original(128, 64, limits), restored(128, 64, limits);
    uint32_t tick = 0;
    // Halfway through the west landmass's flood, with cells waiting.
    const auto saved = label_until(
        original,
        grid,
        [](std::span<const uint8_t> bytes) {
            return word_at(bytes, L::job_kind) == 1 && word_at(bytes, L::job_step) == 1 &&
                   word_at(bytes, L::job_flood) != 0xffffffffu &&
                   word_at(bytes, L::job_head) + 4 < word_at(bytes, L::job_tail);
        },
        tick
    );
    CHECK(!saved.empty());
    if (saved.empty())
        return;
    CHECK(restored.restore(saved));
    const auto tail = word_at(saved, L::job_tail);
    const auto first = word_at(saved, L::queue);
    const auto refused = [&](const std::vector<uint8_t>& broken) {
        CHECK(!restored.restore(broken));
        CHECK(std::equal(saved.begin(), saved.end(), restored.state_bytes().begin()));
    };
    // Every entry the flood's first cell.
    auto broken = saved;
    for (uint32_t q = 0; q < tail; ++q)
        write_word(broken, L::queue + size_t(q) * 4, first);
    refused(broken);
    // The same, with the queue as long as every cell of the map.
    write_word(broken, L::job_tail, uint32_t(L::footprint_cells));
    for (uint32_t q = tail; q < L::footprint_cells; ++q)
        write_word(broken, L::queue + size_t(q) * 4, first);
    refused(broken);
    // One cell twice.
    broken = saved;
    write_word(broken, L::queue + size_t(tail - 1) * 4, word_at(saved, L::queue + 4));
    refused(broken);
    CHECK(restored.restore(saved));
}

/// The channel map with two small landmasses in it: a walled pond's floor on
/// the west shore, 25 nodes, and on the east shore a comb of passages along
/// odd rows joined by an odd column, which holds no node at all.
Grid small_landmass_grid() {
    Grid grid(128, 64);
    cut_channel(grid);
    for (uint32_t z = 40; z < 52; ++z)
        for (uint32_t x = 20; x < 32; ++x)
            grid.cells[z * grid.width + x] = z == 40 || z == 51 || x == 20 || x == 31 ? 0 : 1;
    for (uint32_t z = 0; z < 22; ++z)
        for (uint32_t x = 80; x < 128; ++x) {
            const bool passage =
                z < 20 && ((z % 2 == 1 && x >= 81 && x < 127) || (x == 81 && z >= 1));
            grid.cells[z * grid.width + x] = passage ? 1 : 0;
        }
    return grid;
}

/// Ends the flood of a landmass below 256 nodes in bounded steps, however
/// many footprint cells it holds: its cells come off the queue at most 16 a
/// unit of landmass work, its nodes are labelled as naming none, and every
/// state on the way restores and goes on byte for byte.
void small_landmass_floods_end_in_bounded_steps() {
    using L = LandmassLayout;
    // Rows 0 to 21 blocked but for passages along the odd rows 1 to 19,
    // joined by column 1, and a block of rows and columns 2 to 7: one
    // landmass of about 1,300 cells and 9 nodes, flooded first. Rows 22 on
    // are open ground.
    Grid grid(128, 64);
    for (uint32_t z = 0; z < 22; ++z)
        for (uint32_t x = 0; x < 128; ++x) {
            const bool passage =
                z < 20 && ((z % 2 == 1 && x >= 1 && x < 127) || (x == 1 && z >= 1));
            const bool block = z >= 2 && z < 8 && x >= 2 && x < 8;
            grid.cells[z * grid.width + x] = passage || block ? 1 : 0;
        }
    constexpr uint32_t work = 4;
    const auto limits = landmass_limits(work);
    FlowCache original(128, 64, limits), reloaded(128, 64, limits);
    const auto unit = unit_at(8, 40);
    const auto goal = circle(100, 10);
    uint32_t largest = 0, taking_ticks = 0, previous_tail = 0;
    bool taking = false, ended = false;
    for (uint32_t tick = 1; tick <= 2000 && !ended; ++tick) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        (void)original.route(context(), unit, goal, points, count, grid.sampler());
        CHECK(reloaded.restore(original.state_bytes()));
        original.advance(tick, 0, grid.sampler());
        reloaded.advance(tick, 0, grid.sampler());
        const auto bytes = original.state_bytes();
        CHECK(std::equal(bytes.begin(), bytes.end(), reloaded.state_bytes().begin()));
        const bool small_flood_whole = word_at(bytes, L::job_kind) == 1 &&
                                       word_at(bytes, L::job_flood) == 129 &&
                                       word_at(bytes, L::job_head) == word_at(bytes, L::job_tail);
        const auto tail = word_at(bytes, L::job_tail);
        if (taking) {
            if (word_at(bytes, L::job_flood) != 129) {
                ended = true;
                break;
            }
            CHECK(previous_tail > tail && previous_tail - tail <= work * 16);
            ++taking_ticks;
        } else if (small_flood_whole) {
            taking = true;
        }
        largest = std::max(largest, tail);
        previous_tail = tail;
    }
    CHECK(ended);
    CHECK(largest > 1'200 && taking_ticks >= largest / (work * 16) - 1);
    // Its nodes, at cells (2, 2) and (6, 6) among others, name no landmass.
    const auto labels = original.state_bytes();
    CHECK(word_at(labels, L::build + (1 * 64 + 1) * 4) == 0xfffffffdu);
    CHECK(word_at(labels, L::build + (3 * 64 + 3) * 4) == 0xfffffffdu);
}

/// Every state a labelling and its nearest-node map leave is restored, and
/// goes on byte for byte as the original does.
void landmass_work_restores_at_every_tick() {
    auto grid = small_landmass_grid();
    const auto limits = landmass_limits(64);
    FlowCache original(128, 64, limits), reloaded(128, 64, limits);
    const auto west = unit_at(8, 32);
    const auto far_shore = circle(100, 32);
    bool ready = false;
    uint32_t restored_ticks = 0;
    for (uint32_t tick = 1; tick <= 600 && !ready; ++tick) {
        CHECK(reloaded.restore(original.state_bytes()));
        ++restored_ticks;
        std::array<RoutePoint, navigation_capacity> a{}, b{};
        uint32_t ac{}, bc{};
        RoutePoint ad{}, bd{};
        const auto ar = original.route(context(), west, far_shore, a, ac, grid.sampler(), &ad);
        const auto br = reloaded.route(context(), west, far_shore, b, bc, grid.sampler(), &bd);
        CHECK(ar == br && ac == bc && a == b && ad == bd);
        ready = ar == FlowResult::ready;
        original.advance(tick, 0, grid.sampler());
        reloaded.advance(tick, 0, grid.sampler());
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                reloaded.state_bytes().begin()
            )
        );
    }
    CHECK(ready);
    CHECK(restored_ticks > 100);
}

/// Refuses landmass work that a later save of the cache would refuse: a
/// clearing that left a cell or label below its cursor, a scan that left a
/// cell below its cursor unlooked at or a node labelled apart from its cell, a
/// flood that does not start before the cursor, reaches a cell before its own
/// or does not label its own nodes, a nearest-node map building with no job,
/// and a landmass key in a cache that labels none.
void landmass_restore_refuses_work_a_later_save_would_refuse() {
    using L = LandmassLayout;
    auto grid = small_landmass_grid();
    const auto limits = landmass_limits(64);
    FlowCache original(128, 64, limits), restored(128, 64, limits);
    const auto refused = [&](const std::vector<uint8_t>& saved,
                             const std::vector<uint8_t>& broken) {
        CHECK(restored.restore(saved));
        CHECK(!restored.restore(broken));
        CHECK(std::equal(saved.begin(), saved.end(), restored.state_bytes().begin()));
    };
    uint32_t tick = 0;
    // The first labelling, clearing the node labels.
    const auto clearing = label_until(
        original,
        grid,
        [](std::span<const uint8_t> bytes) {
            return word_at(bytes, L::job_kind) == 1 && word_at(bytes, L::job_step) == 0 &&
                   word_at(bytes, L::job_cursor) > L::footprint_cells + 8;
        },
        tick
    );
    CHECK(!clearing.empty());
    if (clearing.empty())
        return;
    auto broken = clearing;
    broken[L::cells + 5] = 1;
    refused(clearing, broken);
    broken = clearing;
    write_word(broken, L::build + 4 * 2, 7);
    refused(clearing, broken);
    // Past the cursor the entries are left as they are.
    broken = clearing;
    write_word(broken, L::build + (word_at(clearing, L::job_cursor) - L::footprint_cells) * 4, 7);
    CHECK(restored.restore(broken));

    // The east shore's flood, which starts at cell (68, 0), the first open
    // cell after the channel's blocked cells (60, 0) to (67, 0).
    const auto flooding = label_until(
        original,
        grid,
        [](std::span<const uint8_t> bytes) {
            return word_at(bytes, L::job_kind) == 1 && word_at(bytes, L::job_step) == 1 &&
                   word_at(bytes, L::job_flood) == 68 &&
                   word_at(bytes, L::job_head) + 4 < word_at(bytes, L::job_tail);
        },
        tick
    );
    CHECK(!flooding.empty());
    if (flooding.empty())
        return;
    CHECK(word_at(flooding, L::job_cursor) == 69);
    const auto tail = word_at(flooding, L::job_tail);
    const auto entry = [&](uint32_t q) { return L::queue + size_t(q) * 4; };
    const auto is_node = [](uint32_t cell) { return cell % 2 == 0 && (cell / 128) % 2 == 0; };
    const auto node_of = [](uint32_t cell) { return (cell / 128 / 2) * 64 + cell % 128 / 2; };
    // The cursor one cell on.
    broken = flooding;
    write_word(broken, L::job_cursor, 70);
    refused(flooding, broken);
    // The flood's first cell not first in its queue.
    broken = flooding;
    write_word(broken, entry(0), word_at(flooding, entry(1)));
    write_word(broken, entry(1), word_at(flooding, entry(0)));
    refused(flooding, broken);
    // A cell of the west shore's flood, (1, 0), in this one's queue.
    uint32_t plain = 1;
    while (plain < tail && is_node(word_at(flooding, entry(plain))))
        ++plain;
    CHECK(plain < tail && flooding[L::cells + 1] == 2);
    broken = flooding;
    write_word(broken, entry(plain), 1);
    refused(flooding, broken);
    // One of the flood's nodes labelled otherwise, or one counted too many.
    uint32_t node_entry = 1;
    while (node_entry < tail && !is_node(word_at(flooding, entry(node_entry))))
        ++node_entry;
    CHECK(node_entry < tail);
    broken = flooding;
    write_word(broken, L::build + size_t(node_of(word_at(flooding, entry(node_entry)))) * 4, 0);
    refused(flooding, broken);
    broken = flooding;
    write_word(broken, L::job_flood_nodes, word_at(flooding, L::job_flood_nodes) + 1);
    refused(flooding, broken);
    // A blocked cell the scan passed, (61, 0), unvisited; and the label of the
    // blocked node at (60, 0) unvisited.
    CHECK(flooding[L::cells + 61] == 1 && word_at(flooding, L::build + 30 * 4) == 0xfffffffeu);
    broken = flooding;
    broken[L::cells + 61] = 0;
    refused(flooding, broken);
    broken = flooding;
    write_word(broken, L::build + 30 * 4, 0xffffffffu);
    refused(flooding, broken);
    // A nearest-node map building while the labels job runs.
    broken = flooding;
    write_word(broken, L::nearest_slots, 2);
    refused(flooding, broken);

    // Labelled and mapped, no job: a map left building.
    std::vector<uint8_t> settled;
    for (uint32_t last = tick + 400; tick < last && settled.empty();) {
        const auto s = settle(original, grid.sampler(), unit_at(8, 32), circle(100, 32), tick);
        if (s.ready && word_at(original.state_bytes(), L::job_kind) == 0)
            settled.assign(original.state_bytes().begin(), original.state_bytes().end());
        else
            original.advance(++tick, 0, grid.sampler());
    }
    CHECK(!settled.empty());
    if (settled.empty())
        return;
    CHECK(word_at(settled, L::nearest_slots) == 3);
    broken = settled;
    write_word(broken, L::nearest_slots, 2);
    refused(settled, broken);
    // A field key's landmass past the map's footprint cells.
    size_t keyed = 0;
    for (uint32_t i = 0; i < L::fields && keyed == 0; ++i)
        if (word_at(settled, field_at(uint32_t(L::nodes), i)) != 0)
            keyed = field_at(uint32_t(L::nodes), i);
    CHECK(keyed != 0);
    broken = settled;
    write_word(broken, keyed + 4 + 36, uint32_t(L::footprint_cells));
    refused(settled, broken);

    // A cache that labels no landmasses keys every field with none.
    Grid open(32, 32);
    FlowCache plain_cache(32, 32, FlowLimits{1, 16'384, 2048, 65'536});
    FlowCache plain_restored(32, 32, FlowLimits{1, 16'384, 2048, 65'536});
    CHECK(query(plain_cache, open, unit_at(2, 2), circle(28, 28)) == FlowResult::fallback);
    (void)query(plain_cache, open, unit_at(2, 2), circle(28, 28));
    finish(plain_cache, open);
    const std::vector<uint8_t> plain_saved(
        plain_cache.state_bytes().begin(), plain_cache.state_bytes().end()
    );
    CHECK(word_at(plain_saved, field_at(256, 0)) == 3);
    CHECK(word_at(plain_saved, field_at(256, 0) + 4 + 36) == 0xffffffffu);
    CHECK(plain_restored.restore(plain_saved));
    broken = plain_saved;
    write_word(broken, field_at(256, 0) + 4 + 36, 5);
    CHECK(!plain_restored.restore(broken));
}

/// A block of ground nodes 12 to 36 wide and 6 to 25 high on a 96 by 64 map,
/// between a unit at node (10, 16) and its goal at node (38, 16): round the
/// south is 46 levels, round the north 48.
Grid two_ways() {
    Grid grid(96, 64);
    for (uint32_t z = 12; z <= 50; ++z)
        for (uint32_t x = 24; x <= 73; ++x)
            grid.cells[z * 96 + x] = 0;
    return grid;
}

/// Tells which way round the block a route leads: -1 north, 1 south, 0 neither.
/// Limits with landmass labels and a fitted graph.
FlowLimits fitted_limits(uint32_t work = FlowLimits{}.landmass_work_per_tick) {
    auto limits = landmass_limits(work);
    limits.fitted_graph = true;
    return limits;
}

/// West of the channel a staircase climbs out over the water, two cells to a
/// row from (40, 50) to the tip at (60, 30) and (61, 30): its steps join
/// side by side, never corner to corner, so a footprint walks up it.
Grid staircase_grid() {
    Grid grid(128, 64);
    for (uint32_t z = 0; z < grid.height; ++z)
        for (uint32_t x = 40; x < grid.width; ++x)
            grid.cells[z * grid.width + x] = 0;
    for (uint32_t step = 0; step <= 20; ++step)
        for (uint32_t x = 40 + step; x < 42 + step; ++x)
            grid.cells[(50 - step) * grid.width + x] = 1;
    return grid;
}

/// A goal out over the water is sent to the staircase's tip, the unit's
/// landmass nearest it. Without a fitted graph the tip's node joins no other
/// and its field reaches no unit ashore; with one, the staircase's nodes join
/// through the corners of its steps, and the field serves the unit along
/// lines clear of the water.
void fitted_graphs_serve_units_sent_up_a_staircase() {
    auto grid = staircase_grid();
    const auto ashore = unit_at(8, 32);
    const auto over_water = circle(100, 10);
    {
        FlowCache cache(128, 64, landmass_limits());
        uint32_t tick = 0;
        CHECK(!settle(cache, grid.sampler(), ashore, over_water, tick).ready);
    }
    FlowCache cache(128, 64, fitted_limits());
    uint32_t tick = 0;
    const auto settled = settle(cache, grid.sampler(), ashore, over_water, tick);
    CHECK(settled.ready);
    CHECK(settled.destination == cell_point(60, 30) || settled.destination == cell_point(61, 30));
    for (uint32_t i = 1; i < settled.count; ++i)
        CHECK(segment_avoids_blocked_cells(grid, settled.points[i - 1], settled.points[i]));
    // Each step turns twice, so from the foot of the staircase a route
    // fills with steps before the tip; from higher up it reaches the tip.
    const auto climb = settle(cache, grid.sampler(), unit_at(36, 50), over_water, tick);
    CHECK(climb.ready && climb.destination == settled.destination);
    CHECK(climb.count == navigation_capacity);
    CHECK(climb.points[climb.count - 1][1] < cell_point(0, 44)[1]);
    for (uint32_t i = 1; i < climb.count; ++i)
        CHECK(segment_avoids_blocked_cells(grid, climb.points[i - 1], climb.points[i]));
    const auto top = settle(cache, grid.sampler(), unit_at(52, 38), over_water, tick);
    CHECK(top.ready && top.destination == settled.destination);
    CHECK(top.count >= 3 && top.points[top.count - 1] == top.destination);
    for (uint32_t i = 1; i < top.count; ++i)
        CHECK(segment_avoids_blocked_cells(grid, top.points[i - 1], top.points[i]));
}

/// A wall across the map with one gap a cell wide on an odd row holds no
/// node of the unfitted graph, so a field on the far side never reaches the
/// unit; a fitted graph's nodes stand in the gap and the route goes through.
void fitted_graphs_route_through_gaps_on_odd_cells() {
    Grid grid(128, 64);
    cut_channel(grid);
    for (uint32_t x = 60; x < 68; ++x)
        grid.cells[31 * grid.width + x] = 1;
    const auto unit = unit_at(8, 40);
    const auto goal = circle(100, 40);
    {
        FlowCache cache(128, 64, landmass_limits());
        uint32_t tick = 0;
        CHECK(!settle(cache, grid.sampler(), unit, goal, tick).ready);
    }
    FlowCache cache(128, 64, fitted_limits());
    uint32_t tick = 0;
    const auto settled = settle(cache, grid.sampler(), unit, goal, tick);
    CHECK(settled.ready && settled.destination == cell_point(100, 40));
    bool through = false;
    for (uint32_t i = 1; i < settled.count; ++i) {
        CHECK(segment_avoids_blocked_cells(grid, settled.points[i - 1], settled.points[i]));
        through = through || settled.points[i] == cell_point(61, 31) ||
                  settled.points[i] == cell_point(67, 31);
    }
    CHECK(through || settled.count < navigation_capacity);
}

/// A fitted graph's landmasses are the nodes it joins: the far shore's comb
/// of passages on odd rows, which holds no unfitted node, has nodes that
/// join, and every state the labelling and its nearest-node map leave is
/// restored and goes on byte for byte.
void fitted_labelling_restores_at_every_tick() {
    auto grid = small_landmass_grid();
    const auto limits = fitted_limits(64);
    FlowCache original(128, 64, limits), reloaded(128, 64, limits);
    const auto west = unit_at(8, 32);
    const auto far_shore = circle(100, 32);
    bool ready = false;
    uint32_t restored_ticks = 0;
    RoutePoint destination{};
    for (uint32_t tick = 1; tick <= 900 && !ready; ++tick) {
        CHECK(reloaded.restore(original.state_bytes()));
        ++restored_ticks;
        std::array<RoutePoint, navigation_capacity> a{}, b{};
        uint32_t ac{}, bc{};
        RoutePoint ad{}, bd{};
        const auto ar = original.route(context(), west, far_shore, a, ac, grid.sampler(), &ad);
        const auto br = reloaded.route(context(), west, far_shore, b, bc, grid.sampler(), &bd);
        CHECK(ar == br && ac == bc && a == b && ad == bd);
        ready = ar == FlowResult::ready;
        destination = ad;
        original.advance(tick, 0, grid.sampler());
        reloaded.advance(tick, 0, grid.sampler());
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                reloaded.state_bytes().begin()
            )
        );
    }
    CHECK(ready && destination[0] < 60 * 16);
    CHECK(restored_ticks > 100);
}

/// Refuses a fitted labelling a later save would refuse: a queue that
/// repeats a node, a node of the flood off its queue, a flood named apart
/// from the node it started at, and a node below the cursor left unlabelled.
void fitted_labelling_restore_refuses_malformed_floods() {
    using L = LandmassLayout;
    Grid grid(128, 64);
    cut_channel(grid);
    const auto limits = fitted_limits(64);
    FlowCache original(128, 64, limits), restored(128, 64, limits);
    uint32_t tick = 0;
    const auto saved = label_until(
        original,
        grid,
        [](std::span<const uint8_t> bytes) {
            return word_at(bytes, L::job_kind) == 1 && word_at(bytes, L::job_step) == 1 &&
                   word_at(bytes, L::job_flood) != 0xffffffffu &&
                   word_at(bytes, L::job_head) + 4 < word_at(bytes, L::job_tail);
        },
        tick
    );
    CHECK(!saved.empty());
    if (saved.empty())
        return;
    CHECK(restored.restore(saved));
    // The queue holds nodes, and the flood is named by its first node's block.
    const auto tail = word_at(saved, L::job_tail);
    const auto first = word_at(saved, L::queue);
    CHECK(word_at(saved, L::job_flood_nodes) == tail);
    CHECK(word_at(saved, L::job_flood) == (first / 64) * 2 * 128 + (first % 64) * 2);
    const auto refused = [&](const std::vector<uint8_t>& broken) {
        CHECK(!restored.restore(broken));
        CHECK(std::equal(saved.begin(), saved.end(), restored.state_bytes().begin()));
    };
    auto broken = saved;
    write_word(broken, L::queue + size_t(tail - 1) * 4, word_at(saved, L::queue + 4));
    refused(broken);
    broken = saved;
    write_word(broken, L::job_tail, tail - 1);
    write_word(broken, L::job_flood_nodes, tail - 1);
    refused(broken);
    broken = saved;
    write_word(broken, L::job_flood, word_at(saved, L::job_flood) + 2);
    refused(broken);
    broken = saved;
    write_word(broken, L::build, 0xffffffffu);
    refused(broken);
    CHECK(restored.restore(saved));
}

int way_round(FlowCache& cache, Crowds& crowds) {
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    const auto result =
        cache.route(context(), unit_at(20, 32), circle(76, 32), points, count, crowds.sampler());
    CHECK(result == FlowResult::ready);
    int way = 0;
    for (uint32_t i = 0; i < count; ++i) {
        // The block covers world z 192 to 816.
        if (points[i][1] < 192)
            way = way == 1 ? 2 : -1;
        if (points[i][1] > 816)
            way = way == -1 ? 2 : 1;
    }
    CHECK(way != 2);
    return way;
}

/// Leads a field round a crowd when a way of about the same length is free.
void crowds_turn_fields_onto_the_free_way() {
    auto grid = two_ways();
    Crowds crowds(grid);
    {
        FlowCache plain(96, 64, crowd_limits(1, 2048));
        build_field(plain, crowds, unit_at(20, 32), circle(76, 32));
        CHECK(way_round(plain, crowds) == 1);
    }
    // One unit at each node of the south way: each node there waits six
    // levels, which the north way's two more levels beat.
    crowds.stand(0, 11, 26, 37, 31, 1);
    {
        FlowCache cache(96, 64, crowd_limits(1, 2048));
        build_field(cache, crowds, unit_at(20, 32), circle(76, 32));
        CHECK(way_round(cache, crowds) == -1);
        CHECK(crowds.asked > 0);
        // Without a weight the same crowd changes nothing.
        FlowCache unweighted(96, 64, crowd_limits(1, 2048, 0));
        build_field(unweighted, crowds, unit_at(20, 32), circle(76, 32));
        CHECK(way_round(unweighted, crowds) == 1);
    }
    // Another player's crowd, or one on the north way, leaves the south way.
    crowds.clear();
    crowds.stand(1, 11, 26, 37, 31, 1);
    {
        FlowCache cache(96, 64, crowd_limits(1, 2048));
        build_field(cache, crowds, unit_at(20, 32), circle(76, 32));
        CHECK(way_round(cache, crowds) == 1);
    }
    crowds.clear();
    crowds.stand(0, 11, 0, 37, 5, 1);
    {
        FlowCache cache(96, 64, crowd_limits(1, 2048));
        build_field(cache, crowds, unit_at(20, 32), circle(76, 32));
        CHECK(way_round(cache, crowds) == 1);
    }
}

/// Puts a node off by (units * weight + 4) / 9 levels, at most 255, one
/// credit a level; the root waits for nobody.
void crowd_delays_follow_the_weight() {
    Grid grid(16, 16);
    Crowds crowds(grid);

    struct Case {
        uint32_t weight, column, row, units, delayed_nodes, delay;
    };

    // The 8 by 8 nodes; the field's root is node (1, 1). Each case stands its
    // units at one node, which the 3x3 nodes around it count.
    const std::array<Case, 8> cases{
        {{6, 5, 5, 3, 9, 2},
         {6, 5, 5, 100, 9, 67},
         {6, 5, 5, 1000, 9, 255},
         {3, 5, 5, 3, 9, 1},
         {12, 5, 5, 1, 9, 1},
         {12, 5, 5, 2, 9, 3},
         {6, 7, 7, 3, 4, 2},
         {6, 1, 1, 3, 8, 2}}
    };
    for (const auto& c : cases) {
        crowds.clear();
        crowds.stand(0, c.column, c.row, c.column, c.row, c.units);
        FlowCache cache(16, 16, crowd_limits(1, 4, c.weight, 0));
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        (void)cache.route(
            context(), unit_at(14, 14), circle(2, 2), points, count, crowds.sampler()
        );
        (void)cache.route(
            context(), unit_at(14, 14), circle(2, 2), points, count, crowds.sampler()
        );
        const auto field = field_at(64, 0);
        uint32_t tick = 1;
        for (; tick < 4000 && word_at(cache.state_bytes(), field) != 3; ++tick) {
            const auto before = cache.counters().cells_expanded;
            cache.advance(tick, 0, crowds.sampler());
            CHECK(cache.counters().cells_expanded - before <= 4);
        }
        CHECK(word_at(cache.state_bytes(), field) == 3);
        // Every node is expanded once and waits its delay.
        CHECK(cache.counters().cells_expanded == 64 + c.delayed_nodes * c.delay);
    }
    // No unit counts: no delay.
    crowds.clear();
    crowds.stand(0, 5, 5, 5, 5, 3);
    FlowCache cache(16, 16, crowd_limits(1, 2048));
    auto sampler = crowds.sampler();
    sampler.ground_units = nullptr;
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    (void)cache.route(context(), unit_at(14, 14), circle(2, 2), points, count, sampler);
    (void)cache.route(context(), unit_at(14, 14), circle(2, 2), points, count, sampler);
    cache.advance(1, 0, sampler);
    CHECK(cache.counters().cells_expanded == 64);
}

/// Asks a player's route from (2, 2) to (28, 28).
FlowResult ask_corner_route(FlowCache& cache, Crowds& crowds, uint32_t player) {
    auto ctx = context();
    ctx.player = player;
    std::array<RoutePoint, navigation_capacity> points{};
    uint32_t count{};
    return cache.route(ctx, unit_at(2, 2), circle(28, 28), points, count, crowds.sampler());
}

/// Builds a field that met a crowd, and that units asked for since it
/// completed, again after its rebuild ticks, one a refresh period, and never
/// a field that met none.
void crowd_shaped_fields_are_rebuilt_after_their_rebuild_ticks() {
    Grid grid(32, 32);
    Crowds crowds(grid);
    crowds.stand(0, 7, 7, 8, 8, 2);
    crowds.stand(2, 3, 3, 3, 3, 1);
    FlowCache cache(32, 32, crowd_limits(3, 2048));
    // Player 0's field, player 1's (no units) and player 2's, in that order.
    for (uint32_t player = 0; player < 3; ++player)
        for (int ask = 0; ask < 2; ++ask)
            (void)ask_corner_route(cache, crowds, player);
    cache.advance(1, 0, crowds.sampler());
    const auto completed = [&](uint32_t index) {
        return word_at(cache.state_bytes(), field_at(256, index) + 80);
    };
    const auto mark = [&](uint32_t index) {
        return word_at(cache.state_bytes(), field_at(256, 3) + 8 + 4 * index);
    };
    CHECK(cache.counters().fields_started == 3);
    CHECK(completed(0) == 1 && completed(1) == 1 && completed(2) == 1);
    CHECK(mark(0) == 1 && mark(1) == 0 && mark(2) == 1);
    // 240 ticks after tick 1 the next refresh period is tick 270: player 0's
    // field first, player 2's a period later.
    for (uint32_t tick = 2; tick < 270; ++tick) {
        cache.advance(tick, 0, crowds.sampler());
        if (tick == 100)
            for (uint32_t player = 0; player < 3; ++player)
                CHECK(ask_corner_route(cache, crowds, player) == FlowResult::ready);
    }
    CHECK(cache.counters().fields_started == 3);
    crowds.clear();
    cache.advance(270, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 4);
    CHECK(completed(0) == 270 && completed(1) == 1 && completed(2) == 1);
    CHECK(mark(0) == 0);
    for (uint32_t tick = 271; tick <= 300; ++tick)
        cache.advance(tick, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 5);
    CHECK(completed(0) == 270 && completed(1) == 1 && completed(2) == 300);
    // Built without crowds, they are kept.
    for (uint32_t tick = 301; tick <= 900; ++tick)
        cache.advance(tick, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 5);
    // With no rebuild ticks a crowd-shaped field is kept.
    crowds.stand(0, 7, 7, 8, 8, 2);
    FlowCache kept(32, 32, crowd_limits(1, 2048, 6, 0));
    build_field(kept, crowds, unit_at(2, 2), circle(28, 28));
    for (uint32_t tick = 40; tick <= 900; ++tick)
        kept.advance(tick, 0, crowds.sampler());
    CHECK(kept.counters().fields_started == 1);
}

/// Keeps a crowd-shaped field nobody asked for since it completed, however
/// long ago, and builds it again at the first refresh after it is asked for.
void crowd_fields_nobody_asks_for_are_kept() {
    Grid grid(32, 32);
    Crowds crowds(grid);
    crowds.stand(0, 7, 7, 8, 8, 2);
    FlowCache cache(32, 32, crowd_limits(1, 2048));
    const auto completed = [&]() { return word_at(cache.state_bytes(), field_at(256, 0) + 80); };
    // Asked for twice before tick 1, completed at tick 1 and not asked since.
    build_field(cache, crowds, unit_at(2, 2), circle(28, 28));
    CHECK(cache.counters().fields_started == 1 && completed() == 1);
    for (uint32_t tick = 40; tick <= 600; ++tick)
        cache.advance(tick, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 1 && completed() == 1);
    // Asked for at tick 601: built again at tick 630, still round the crowd.
    CHECK(ask_corner_route(cache, crowds, 0) == FlowResult::ready);
    for (uint32_t tick = 601; tick <= 630; ++tick)
        cache.advance(tick, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 2 && completed() == 630);
    // Not asked for since: kept through the refreshes after its rebuild ticks.
    for (uint32_t tick = 631; tick <= 1500; ++tick)
        cache.advance(tick, 0, crowds.sampler());
    CHECK(cache.counters().fields_started == 2 && completed() == 630);
    // A request in the tick it completed, after it completed, counts.
    FlowCache asked(32, 32, crowd_limits(1, 2048));
    for (int ask = 0; ask < 2; ++ask)
        (void)ask_corner_route(asked, crowds, 0);
    asked.advance(1, 0, crowds.sampler());
    CHECK(word_at(asked.state_bytes(), field_at(256, 0)) == 3);
    CHECK(ask_corner_route(asked, crowds, 0) == FlowResult::ready);
    for (uint32_t tick = 2; tick < 270; ++tick)
        asked.advance(tick, 0, crowds.sampler());
    CHECK(asked.counters().fields_started == 1);
    asked.advance(270, 0, crowds.sampler());
    CHECK(asked.counters().fields_started == 2);
}

/// A 32 by 32 map whose middle rows stand full of player 0's units, so that a
/// field's queue goes round its ring more than once.
struct CrowdedBuild {
    Grid grid{32, 32};
    Crowds crowds{grid};

    CrowdedBuild() { crowds.stand(0, 0, 6, 15, 9, 1); }

    void admit(FlowCache& cache) {
        std::array<RoutePoint, navigation_capacity> points{};
        uint32_t count{};
        for (int i = 0; i < 2; ++i)
            (void)cache.route(
                context(), unit_at(2, 2), circle(28, 28), points, count, crowds.sampler()
            );
    }
};

/// Continues a crowd-shaped build byte for byte after a restore at any tick.
void restored_crowd_builds_continue_byte_for_byte() {
    CrowdedBuild build;
    const auto limits = crowd_limits(1, 8);
    FlowCache original(32, 32, limits), resumed(32, 32, limits), reloaded(32, 32, limits);
    build.admit(original);
    const auto field = field_at(256, 0);
    bool resumed_after_wrap = false;
    for (uint32_t tick = 1; tick <= 700; ++tick) {
        const auto bytes = original.state_bytes();
        // Restore once, mid-build, after the queue's ring came round.
        if (!resumed_after_wrap && word_at(bytes, field) == 2 && word_at(bytes, field + 60) > 256) {
            CHECK(resumed.restore(bytes));
            resumed_after_wrap = true;
        }
        // Every state a build leaves is accepted.
        CHECK(reloaded.restore(bytes));
        original.advance(tick, 0, build.crowds.sampler());
        reloaded.advance(tick, 0, build.crowds.sampler());
        if (resumed_after_wrap)
            resumed.advance(tick, 0, build.crowds.sampler());
        // The crowd leaves before the rebuild at tick 270.
        if (tick == 200)
            build.crowds.clear();
        CHECK(
            std::equal(
                original.state_bytes().begin(),
                original.state_bytes().end(),
                reloaded.state_bytes().begin()
            )
        );
        if (resumed_after_wrap) {
            CHECK(
                std::equal(
                    original.state_bytes().begin(),
                    original.state_bytes().end(),
                    resumed.state_bytes().begin()
                )
            );
            std::array<RoutePoint, navigation_capacity> a{}, b{};
            uint32_t ac{}, bc{};
            const auto ar = original.route(
                context(), unit_at(2, 2), circle(28, 28), a, ac, build.crowds.sampler()
            );
            const auto br = resumed.route(
                context(), unit_at(2, 2), circle(28, 28), b, bc, build.crowds.sampler()
            );
            CHECK(ar == br && ac == bc && a == b);
        }
    }
    CHECK(resumed_after_wrap);
    // Built at tick 270 without the crowd.
    CHECK(original.counters().fields_started == 2);
    CHECK(word_at(original.state_bytes(), field) == 3);
}

/// Refuses queues, trees and marks a crowd-shaped build cannot leave.
void malformed_crowd_frontiers_are_refused() {
    CrowdedBuild build;
    const auto limits = crowd_limits(1, 8);
    FlowCache original(32, 32, limits), restored(32, 32, limits);
    build.admit(original);
    constexpr uint32_t cells = 256;
    const auto field = field_at(cells, 0);
    const auto directions = field + 84, queue = directions + cells;
    uint32_t tick = 1;
    for (; tick < 400 && !(word_at(original.state_bytes(), field) == 2 &&
                           word_at(original.state_bytes(), field + 60) > cells);
         ++tick)
        original.advance(tick, 0, build.crowds.sampler());
    const std::vector<uint8_t> saved(original.state_bytes().begin(), original.state_bytes().end());
    CHECK(restored.restore(saved));
    const auto head = word_at(saved, field + 60), tail = word_at(saved, field + 64);
    CHECK(head < tail && tail - head >= 2);
    const auto entry_at = [&](uint32_t q) { return queue + size_t(q % cells) * 4; };
    const auto refused = [&](const std::vector<uint8_t>& broken) {
        CHECK(!restored.restore(broken));
        CHECK(std::equal(saved.begin(), saved.end(), restored.state_bytes().begin()));
    };
    // The mark is a boolean, and the section keeps the cache's weight.
    const auto crowd_section = field_at(cells, 1);
    CHECK(saved.size() == crowd_section + 8 + 4);
    CHECK(word_at(saved, crowd_section) == 6 && word_at(saved, crowd_section + 4) == 240);
    auto broken = saved;
    write_word(broken, crowd_section + 8, 2);
    refused(broken);
    broken = saved;
    write_word(broken, crowd_section, 7);
    refused(broken);
    // A queue entry names a node on the map, discovered, once.
    broken = saved;
    write_word(broken, entry_at(head), (word_at(saved, entry_at(head)) & 0xff000000u) | cells);
    refused(broken);
    broken = saved;
    write_word(broken, entry_at(head + 1), word_at(saved, entry_at(head)));
    refused(broken);
    uint32_t undiscovered = 0;
    while (undiscovered < cells && saved[directions + undiscovered] != 0xff)
        ++undiscovered;
    CHECK(undiscovered < cells);
    broken = saved;
    write_word(broken, entry_at(head), undiscovered);
    refused(broken);
    // The queue holds at most every node, and the build put in each
    // discovered node once and at most 255 more times.
    broken = saved;
    write_word(broken, field + 60, tail - cells - 1);
    refused(broken);
    uint32_t discovered = 0;
    for (uint32_t cell = 0; cell < cells; ++cell)
        discovered += saved[directions + cell] != 0xff;
    broken = saved;
    write_word(broken, field + 64, discovered - 1);
    write_word(broken, field + 60, discovered - 2);
    refused(broken);
    broken = saved;
    write_word(broken, field + 64, discovered * 256 + 1);
    write_word(broken, field + 60, discovered * 256);
    refused(broken);
    // A node waiting in the queue has found nothing yet: none is its child.
    const auto waiting = word_at(saved, entry_at(head)) & 0xffffffu;
    std::vector<bool> queued(cells);
    for (uint32_t q = head; q != tail; ++q)
        queued[word_at(saved, entry_at(q)) & 0xffffffu] = true;
    const auto seed = word_at(saved, field + 52);
    bool child_made = false;
    for (uint32_t d = 0; d < 8 && !child_made; ++d) {
        constexpr std::array<int32_t, 8> step_x{1, 1, 0, -1, -1, -1, 0, 1};
        constexpr std::array<int32_t, 8> step_z{0, 1, 1, 1, 0, -1, -1, -1};
        const int32_t x = int32_t(waiting % 16) + step_x[d], z = int32_t(waiting / 16) + step_z[d];
        if (x < 0 || z < 0 || x >= 16 || z >= 16)
            continue;
        const auto cell = uint32_t(z) * 16 + uint32_t(x);
        if (cell == seed || queued[cell] || saved[directions + cell] == 0xff)
            continue;
        broken = saved;
        broken[directions + cell] = static_cast<uint8_t>((d + 4) % 8);
        refused(broken);
        child_made = true;
    }
    CHECK(child_made);
    // Expanded nodes lead to the root: two pointing at each other do not.
    bool cycle_made = false;
    for (uint32_t cell = 0; cell + 1 < cells && !cycle_made; ++cell) {
        if (cell % 16 == 15 || cell == seed || cell + 1 == seed || queued[cell] ||
            queued[cell + 1] || saved[directions + cell] == 0xff ||
            saved[directions + cell + 1] == 0xff)
            continue;
        broken = saved;
        broken[directions + cell] = 0;
        broken[directions + cell + 1] = 4;
        refused(broken);
        cycle_made = true;
    }
    CHECK(cycle_made);
    CHECK(restored.restore(saved));
    // A cache without crowds takes neither these bytes nor a waiting entry.
    FlowCache plain(32, 32, crowd_limits(1, 8, 0)), plain_restored(32, 32, crowd_limits(1, 8, 0));
    CHECK(!plain_restored.restore(saved));
    build.admit(plain);
    for (uint32_t t = 1; t <= 4; ++t)
        plain.advance(t, 0, build.crowds.sampler());
    std::vector<uint8_t> plain_saved(plain.state_bytes().begin(), plain.state_bytes().end());
    CHECK(plain_saved.size() == crowd_section);
    CHECK(word_at(plain_saved, field) == 2);
    CHECK(plain_restored.restore(plain_saved));
    CHECK(!restored.restore(plain_saved));
    const auto plain_head = word_at(plain_saved, field + 60);
    write_word(
        plain_saved, entry_at(plain_head), word_at(plain_saved, entry_at(plain_head)) | 1u << 24
    );
    CHECK(!plain_restored.restore(plain_saved));
}

} // namespace

int main() {
    crowds_turn_fields_onto_the_free_way();
    crowd_delays_follow_the_weight();
    crowd_shaped_fields_are_rebuilt_after_their_rebuild_ticks();
    crowd_fields_nobody_asks_for_are_kept();
    restored_crowd_builds_continue_byte_for_byte();
    malformed_crowd_frontiers_are_refused();
    exact_footprint_segments_cover_boundary_events();
    visible_shortcuts_keep_off_centre_footprints_clear();
    one_known_visible_bend_is_pruned_after_the_saved_anchor();
    optional_visible_chords_fall_back_without_invalidating_the_field();
    optional_visible_chords_obey_the_per_request_cap();
    fine_routes_follow_the_requested_goal_branch_after_restore();
    fine_goal_branch_traversal_spends_the_global_quota();
    fine_goal_branches_preserve_prefixes_and_bound_unavailable_spines();
    fine_goal_branch_chords_larger_than_the_quota_keep_local_prefixes();
    fine_goal_spines_larger_than_the_quota_keep_local_prefixes();
    fine_clear_root_chords_keep_prefixes_with_partly_spent_quota();
    fine_route_restore_refuses_other_formats_atomically();
    fine_routes_cross_an_offset_bridge_and_resume_safe_prefixes();
    fine_completed_fields_keep_a_polling_window_after_restore();
    blocked_goals_root_no_field_and_failed_fields_retry();
    unreachable_goals_take_the_nearest_node_of_the_unit_landmass();
    small_landmasses_keep_their_goals();
    unseen_water_joins_landmasses();
    landmass_work_is_bounded_and_follows_map_changes();
    landmass_work_resumes_after_restore_and_refuses_malformed_bytes();
    landmass_floods_that_repeat_a_cell_are_refused();
    landmass_work_restores_at_every_tick();
    small_landmass_floods_end_in_bounded_steps();
    landmass_restore_refuses_work_a_later_save_would_refuse();
    fitted_graphs_serve_units_sent_up_a_staircase();
    fitted_graphs_route_through_gaps_on_odd_cells();
    fitted_labelling_restores_at_every_tick();
    fitted_labelling_restore_refuses_malformed_floods();
    landmass_slots_take_turns_when_every_slot_is_in_use();
    nearest_maps_take_turns_when_every_map_is_in_use();
    maximum_fine_fields_restore_active_wide_frontiers();
    regional_blocked_edge_keeps_an_unaffected_branch_ready();
    regional_blocked_building_edge_resumes_and_refreshes();
    regional_prefixes_continue_to_the_saved_goal_after_restore();
    visible_first_corner_does_not_require_a_short_anchor_turn();
    a_blocked_first_corner_keeps_the_start_anchor();
    unrelated_revisions_keep_complete_routes_and_admissions();
    changing_revisions_cannot_restart_building_frontiers();
    periodic_refresh_discovers_a_new_bridge();
    dirty_pending_state_resumes_with_the_same_budget_and_refresh_order();
    pending_map_revision_keeps_the_same_age_across_a_load_pass();
    periodic_refresh_keeps_older_destinations_ahead_of_recent_refreshes();
    blocked_lane_detours_are_symmetric_and_bounded();
    open_routes_keep_heading_and_individual_destinations();
    own_destination_can_cross_a_region_split();
    multiple_fields_clear_with_a_separate_byte_budget();
    static_sampler_matches_full_classifier_passability();
    spatial_sampler_coalescing_preserves_cache_and_resume();
    small_output_and_extraction_budget_are_bounded();
    long_shortcut_cannot_starve_a_small_budget_prefix();
    malformed_frontiers_are_rejected();
    shared_cohort_and_budget();
    narrow_choke_and_mixed_footprints();
    revisions_and_restore_pending();
    singletons_do_not_starve_building_fields();
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
