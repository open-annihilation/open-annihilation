// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search. The open heap, the marked grid, the budget, and
// the pass that shares that budget across the seats.

#include "oa/kingdoms/sim/movement/path_search.hpp"

#include "oa/kingdoms/sim/map/path_heap.hpp"
#include "oa/sim/ai_shared/path_search.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace oa::kingdoms::sim::movement {
namespace {

namespace shared = ::oa::sim::ai_shared;

constexpr int32_t age_cap = 300;
constexpr int32_t age_young = 7;
constexpr int32_t age_step = 5;
constexpr int32_t retry_age = 30;
constexpr int32_t age_offset = 35;
constexpr int32_t weight_high = 0x140000;
constexpr int32_t weight_low = 0x10000;
constexpr int32_t road_multiplier_gate = 0x14000;
constexpr int32_t turn_fast = 1000;
constexpr int32_t turn_slow = 200;
constexpr int32_t turn_scale = 800;
constexpr int32_t expand_weight_after = 100;
constexpr int32_t expand_weight_step = 0x28f;
constexpr int32_t expand_weight_cap = 0x320000;
constexpr int32_t pop_work = 10;
constexpr int32_t goal_work = 0x32;
constexpr int32_t visit_work = 7;
constexpr int32_t prepare_work = 500;
constexpr int32_t live_share = 5;
constexpr uint8_t seat_open = 1;
constexpr uint8_t seat_placing = 2;
constexpr uint8_t seat_playing = 3;
constexpr int32_t near_dividend = 0x32;
constexpr int32_t class_rough = 4;
constexpr int32_t class_wide = 5;
constexpr int32_t class_steep = 7;
constexpr int32_t octant_count = 8;
constexpr int32_t float_depth_shift = 1;
constexpr int32_t mark_class_wide = 0x40;
constexpr int32_t mark_class_skip = 0x18;
constexpr int32_t note_blocked = 0x1000;
constexpr int32_t note_outside = 0x2000;
constexpr int32_t retry_give_up = 3;
constexpr int32_t octant_mask = 7;
constexpr int32_t span_straight = 2;
constexpr int32_t depth_pad = 3;
constexpr int32_t extra_turn = 0x88;
constexpr int32_t extra_straight = 0x10;
constexpr int32_t cost_steep = 8;
constexpr int32_t cost_plain = 0x18;
constexpr int32_t cost_rough = 0x30;
constexpr int32_t cost_rough_float = 0x140;
constexpr int32_t cost_wide = 0x50;
constexpr int32_t float_extra_scale = 5;
constexpr int32_t turn_straight = 0;
constexpr int32_t turn_shallow = 0x50;
constexpr int32_t turn_mid = 0x78;
constexpr int32_t turn_quarter = 0xa0;
constexpr int32_t turn_about = 0xc8;
constexpr int32_t scale_shallow = 0x50;
constexpr int32_t scale_mid = 0x78;
constexpr int32_t scale_quarter = 0xa0;
constexpr int32_t scale_about = 0xc8;
constexpr int32_t scale_depth = 3;
constexpr int32_t extra_add = 0x10;
constexpr uint16_t flag_road = 0x800;
constexpr uint16_t flag_water = 0x1000;
constexpr uint32_t route_clear_near = 0xfffffffeu;
constexpr uint32_t route_clear_beyond = 0xfffffffd;
constexpr uint32_t route_clear_result = 0xfffffffb;
constexpr uint32_t route_clear_long = 0xfffffff7;
constexpr uint32_t route_near = 1;
constexpr uint32_t route_beyond = 2;
constexpr uint32_t route_result = 4;
constexpr uint32_t route_long = 8;
constexpr uint64_t scale_plain_bits = 0x3ff8000000000000ull;
constexpr uint64_t scale_float_bits = 0x4008000000000000ull;
constexpr uint64_t scale_age_bits = 0x40b999999999999aull;
constexpr uint64_t scale_unit_bits = 0x40f0000000000000ull;
constexpr uint64_t road_plain_bits = 0x3f38000000000000ull;
constexpr uint64_t road_unit_bits = 0x3ef0000000000000ull;
constexpr uint64_t road_wide_bits = 0x3f54000000000000ull;

[[nodiscard]] int32_t wrap_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

[[nodiscard]] int32_t wrap_sub(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

[[noreturn]] void missing_record(const char* routine, const char* part) noexcept {
    std::fprintf(stderr, "%s: missing %s\n", routine, part);
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] int32_t trunc_low32(double value) noexcept {
    if (!(value > static_cast<double>(std::numeric_limits<int64_t>::min())) ||
        !(value < static_cast<double>(std::numeric_limits<int64_t>::max()))) {
        return 0;
    }
    const auto wide = static_cast<int64_t>(value);
    return static_cast<int32_t>(static_cast<uint32_t>(wide));
}

[[nodiscard]] double bit_double(uint64_t bits) noexcept {
    return std::bit_cast<double>(bits);
}

[[nodiscard]] int32_t abs_diff(int32_t value) noexcept {
    const int32_t mask = value >> 31;
    return wrap_sub(value ^ mask, mask);
}

template <typename T>
[[nodiscard]] T& slot_at(std::span<T> span, int32_t index, const char* name) {
    if (index < 0 || static_cast<std::size_t>(index) >= span.size()) {
        not_implemented(name);
    }
    return span[static_cast<std::size_t>(index)];
}

[[nodiscard]] bool unit_floats(
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const Motion* motion,
    const char* routine
) {
    if (unit.motion == 0) {
        return false;
    }
    if (motion == nullptr) {
        missing_record(routine, "motion");
    }
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_FLOATER) == 0) {
        return false;
    }
    return definition.min_water_depth > 0;
}

} // namespace

uint16_t turn_rate_now(const KingdomsUnitDef& definition, const Motion& motion) {
    const double unit_scale = bit_double(road_unit_bits);
    if ((motion.flags & flag_road) != 0) {
        const double scaled = static_cast<double>(definition.turn_rate) *
                              static_cast<double>(definition.road_multiplier) * unit_scale;
        return static_cast<uint16_t>(static_cast<uint32_t>(trunc_low32(scaled)));
    }
    if ((motion.flags & flag_water) != 0) {
        const double scaled = static_cast<double>(definition.turn_rate) *
                              static_cast<double>(definition.water_multiplier) * unit_scale;
        return static_cast<uint16_t>(static_cast<uint32_t>(trunc_low32(scaled)));
    }
    return definition.turn_rate;
}

namespace {

[[nodiscard]] int32_t divide_turn(uint16_t turn, int32_t factor) noexcept {
    const int32_t gap = turn_fast - static_cast<int32_t>(turn);
    return (gap * factor) / turn_scale;
}

[[nodiscard]] int32_t active_at(const SearchCaller& caller, int32_t seat, const char* routine) {
    if (seat < 0 || caller.active_counts.size() <= static_cast<std::size_t>(seat)) {
        missing_record(routine, "active paths");
    }
    return caller.active_counts[static_cast<std::size_t>(seat)];
}

[[nodiscard]] map::SearchCell&
cell_at(const map::PathSearch& search, SearchStores& stores, int32_t x, int32_t y) {
    const uint32_t index =
        static_cast<uint32_t>(search.width) * static_cast<uint32_t>(y) + static_cast<uint32_t>(x);
    return slot_at(stores.cells, static_cast<int32_t>(index), "path grid");
}

void set_block_bit(std::span<uint32_t> touched, uint32_t index) {
    const auto word = static_cast<int32_t>(shared::touched_word(index));
    slot_at(touched, word, "path marks") |= shared::touched_bit(index);
}

[[nodiscard]] int16_t class_step(const map::PathSearch& search, int32_t kind) noexcept {
    int32_t word = search.cost_class_other;
    if (kind == class_wide) {
        word = search.cost_class_5;
    } else if (kind == class_rough) {
        word = search.cost_class_4;
    } else if (kind == class_steep) {
        word = search.cost_class_7;
    }
    return static_cast<int16_t>(word);
}

void clear_bit(std::span<map::SearchCell> cells, int32_t slot) {
    map::SearchCell& cell = slot_at(cells, slot, "path grid");
    cell.mark = 0;
}

void clear_marked(
    map::PathSearch& search, std::span<map::SearchCell> cells, std::span<uint32_t> touched
) {
    if (touched.size() <= static_cast<std::size_t>(shared::last_touched_word(search.cell_count))) {
        not_implemented("path marks");
    }
    shared::clear_marked_cells(touched, search.cell_count, [&](int32_t slot) {
        clear_bit(cells, slot);
    });
}

void scale_road(map::PathSearch& search, const KingdomsUnitDef& definition) {
    const int32_t road = definition.road_multiplier;
    if (road < road_multiplier_gate) {
        return;
    }
    search.cost_class_other =
        trunc_low32(static_cast<double>(definition.road_multiplier) * bit_double(road_plain_bits));
    const double scaled_rough = static_cast<double>(definition.road_multiplier) *
                                static_cast<double>(search.cost_class_4) *
                                bit_double(road_unit_bits);
    search.cost_class_4 = trunc_low32(scaled_rough);
    search.cost_class_5 =
        trunc_low32(static_cast<double>(definition.road_multiplier) * bit_double(road_wide_bits));
}

void write_turn_costs(
    map::PathSearch& search, const KingdomsUnit& unit, const SeatChoice& choice, const char* routine
) {
    if (choice.motion == nullptr) {
        missing_record(routine, "motion");
    }
    const KingdomsUnitDef& definition = *choice.definition;
    Motion& motion = *choice.motion;
    search.turn_cost[0] = turn_straight;
    search.turn_cost[1] = turn_shallow;
    search.turn_cost[2] = turn_mid;
    search.turn_cost[3] = turn_quarter;
    search.turn_cost[4] = turn_about;
    search.turn_cost[5] = turn_quarter;
    search.turn_cost[6] = turn_mid;
    search.turn_cost[7] = turn_shallow;
    search.extra_cost = extra_turn;
    search.depth_limit = static_cast<int32_t>(unit.footprint_x) + depth_pad;
    const uint16_t first = turn_rate_now(definition, motion);
    if (first >= turn_fast) {
        for (int32_t slot = 1; slot < octant_count; ++slot) {
            search.turn_cost[slot] = turn_straight;
        }
        search.extra_cost = extra_straight;
        search.depth_limit = static_cast<int32_t>(unit.footprint_x);
        return;
    }
    const uint16_t second = turn_rate_now(definition, motion);
    if (second <= turn_slow) {
        return;
    }
    const int32_t factors[7] = {
        scale_shallow,
        scale_mid,
        scale_quarter,
        scale_about,
        scale_quarter,
        scale_mid,
        scale_shallow
    };
    for (int32_t slot = 1; slot < octant_count; ++slot) {
        search.turn_cost[slot] = divide_turn(turn_rate_now(definition, motion), factors[slot - 1]);
    }
    search.extra_cost = divide_turn(turn_rate_now(definition, motion), scale_mid) + extra_add;
    search.depth_limit = divide_turn(turn_rate_now(definition, motion), scale_depth) +
                         static_cast<int32_t>(unit.footprint_x);
}

void note_goal(const SearchCaller& caller, uint32_t bits, const char* routine) {
    if (caller.navigator == nullptr) {
        missing_record(routine, "navigator");
    }
    if (caller.navigator_hooks.mark_goal == nullptr) {
        missing_record(routine, "mark_goal");
    }
    caller.navigator_hooks.mark_goal(caller.navigator_hooks.context, caller.navigator->goal, bits);
}

void store_corners(
    const SearchCaller& caller,
    const SeatChoice& choice,
    const shared::RouteCorners& corners,
    const char* routine
) {
    if (caller.navigator == nullptr) {
        missing_record(routine, "navigator");
    }
    if (choice.seat == nullptr) {
        missing_record(routine, "seat");
    }
    PathWaypoint worlds[shared::route_corner_limit]{};
    int32_t passed = 0;
    if (corners.written != 0) {
        if (choice.footprint_class == nullptr) {
            missing_record(routine, "footprint");
        }
        shared::emit_route(
            corners,
            static_cast<int16_t>(choice.footprint_class->footprint_x),
            static_cast<int16_t>(choice.footprint_class->footprint_z),
            [&](int16_t x, int16_t z) {
                worlds[passed].x = x;
                worlds[passed].z = z;
                passed += 1;
            }
        );
    }
    if (caller.counts.size() != static_cast<std::size_t>(OA_KINGDOMS_PLAYER_COUNT)) {
        missing_record(routine, "active paths");
    }
    const std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts(
        caller.counts.data(), caller.counts.size()
    );
    path_store_waypoints(
        *caller.navigator,
        passed ? worlds : nullptr,
        passed,
        choice.motion,
        *choice.seat,
        counts,
        caller.units,
        caller.path_hooks,
        caller.navigator_hooks
    );
}

void require_unit_for_route(KingdomsUnit* unit, const char* routine) {
    if (unit == nullptr) {
        missing_record(routine, "path unit");
    }
}

/// Check the seat range before indexing either the match or the choices.
[[nodiscard]] const SeatWalk&
walk_at(const SearchCaller& caller, int32_t seat, const char* routine) {
    if (caller.walks.size() != static_cast<std::size_t>(path_search_seats) || seat < 0 ||
        seat >= path_search_seats) {
        missing_record(routine, "seat walks");
    }
    const SeatWalk& walk = caller.walks[static_cast<std::size_t>(seat)];
    const UnitWindow& units = caller.units;
    if (units.begin == nullptr || units.end == nullptr || units.end < units.begin ||
        walk.first_slot == 0 || walk.last_slot < walk.first_slot ||
        walk.last_slot > static_cast<oa_ref32>(units.end - units.begin)) {
        missing_record(routine, "unit window");
    }
    return walk;
}

/// Reads a choice only when its unit is visited, including on a resumed search.
[[nodiscard]] SeatChoice
choice_at(const SearchCaller& caller, const SeatWalk& walk, oa_ref32 slot, const char* routine) {
    if (caller.resolve)
        return caller.resolve(caller.context, caller.units.begin[slot]);
    const auto index = slot - walk.first_slot;
    if (index >= walk.choices.size()) {
        missing_record(routine, "seat choices");
    }
    return walk.choices[index];
}

[[nodiscard]] KingdomsUnit*
unit_at(const UnitWindow& units, const SeatWalk& walk, oa_ref32 slot, const char* routine) {
    if (slot < walk.first_slot || slot > walk.last_slot) {
        missing_record(routine, "unit cursor");
    }
    return units.begin + slot;
}

struct SeatWeight {
    int32_t unweighted{};
    int32_t weighted{};
};

[[nodiscard]] bool seat_eligible(const KingdomsPlayer& seat, int32_t active) noexcept {
    if (seat.occupied == 0) {
        return false;
    }
    if (seat.status != seat_open && seat.status != seat_placing && seat.status != seat_playing) {
        return false;
    }
    if (seat.index == static_cast<uint8_t>(path_search_seats)) {
        return false;
    }
    return active > 0;
}

[[nodiscard]] SeatWeight weigh_seats(const SearchCaller& caller, const char* routine) {
    SeatWeight weight{};
    for (int32_t seat = 0; seat < path_search_seats; ++seat) {
        const int32_t active = active_at(caller, seat, routine);
        const KingdomsPlayer& player = caller.game->players[seat];
        if (!seat_eligible(player, active)) {
            continue;
        }
        if (player.units_live == 0) {
            weight.unweighted += 1;
        } else {
            weight.weighted += 1;
        }
    }
    return weight;
}

void rotate_seat(map::PathSearch& search) {
    auto advance = [&]() {
        uint8_t next = static_cast<uint8_t>(search.seat_cursor + 1);
        if (next >= path_search_seats) {
            next = 0;
        }
        search.seat_cursor = next;
    };
    advance();
    while (search.seat_share[search.seat_cursor] <= 0) {
        advance();
    }
}

/// The search's records and costs, as the shared expansion asks for them.
struct SearchRecords {
    map::PathSearch& search;
    SearchStores& stores;
    const TerrainClassHooks& terrain;
    void* held{};
    const map::HeldCallHooks& held_hooks;

    map::PathNodes nodes() { return {search, stores.nodes, stores.heap}; }

    map::SearchCell& cell(int32_t x, int32_t y) { return cell_at(search, stores, x, y); }

    static uint8_t mark(const map::SearchCell& cell) noexcept { return cell.mark; }

    static void set_mark(map::SearchCell& cell, uint8_t mark) noexcept { cell.mark = mark; }

    static void set_direction(map::SearchCell& cell, uint8_t octant) noexcept {
        cell.direction = octant;
    }

    void touch(uint32_t index) { set_block_bit(stores.touched, index); }

    /// Class of the cell. A wide cell keeps a mark that the route reads.
    uint32_t classify(map::SearchCell& cell, int32_t x, int32_t y, uint32_t octant) {
        if (terrain.terrain_class == nullptr) {
            not_implemented("terrain_class");
        }
        const int32_t kind =
            terrain.terrain_class(terrain.context, search, x, y, static_cast<int32_t>(octant));
        if (kind == class_wide) {
            cell.mark = static_cast<uint8_t>(cell.mark | mark_class_wide);
        }
        return static_cast<uint32_t>(kind);
    }

    int32_t estimate(int32_t x, int32_t y) {
        return static_cast<int32_t>(map::forward_held_call(
            held, static_cast<uint32_t>(x), static_cast<uint32_t>(y), held_hooks
        ));
    }

    /// The estimate meets the search result unweighted, and the key weighted.
    int32_t weighted(int32_t estimate) const noexcept {
        return shared::scaled_distance(estimate, search.distance_weight);
    }

    int32_t move_cost(uint32_t octant) const noexcept { return search.move_cost[octant]; }

    int32_t turn_cost(uint32_t turn) const noexcept { return search.turn_cost[turn]; }

    int16_t terrain_cost(uint32_t kind) const noexcept {
        return class_step(search, static_cast<int32_t>(kind));
    }

    void open(map::SearchCell& cell, const shared::OpenNode& node) {
        map::SearchNode value;
        value.x = node.x;
        value.y = node.y;
        value.cost_so_far = node.cost;
        value.key = node.key;
        value.step_cost = node.terrain_cost;
        value.depth = node.run;
        map::PathHeap heap(nodes());
        cell.node_index = static_cast<int16_t>(heap.insert(value));
    }

    static shared::OpenNode open_node(const map::SearchNode& node) noexcept {
        return {node.x, node.y, node.cost_so_far, node.key, node.step_cost, node.depth};
    }

    shared::OpenNode node(const map::SearchCell& cell) {
        return open_node(nodes().node(static_cast<uint16_t>(cell.node_index)));
    }

    void lower(const map::SearchCell& cell, const shared::OpenNode& lowered) {
        map::SearchNode& node = nodes().node(static_cast<uint16_t>(cell.node_index));
        node.cost_so_far = lowered.cost;
        node.key = lowered.key;
        node.depth = lowered.run;
        map::PathHeap(nodes()).decrease_key(static_cast<std::size_t>(node.heap_slot));
    }

    map::SearchNode take_best() {
        map::PathHeap heap(nodes());
        const map::SearchNode best = nodes().node(heap.peek());
        heap.pop();
        return best;
    }

    map::SearchCell& cell_of(const map::SearchNode& node) { return cell(node.x, node.y); }

    void finish(const map::SearchNode& node) noexcept {
        search.found_x = node.x;
        search.found_y = node.y;
    }

    /// Closing keeps the marks above the cell's state.
    static void close(map::SearchCell& cell) noexcept {
        cell.mark = static_cast<uint8_t>((cell.mark & ~shared::cell_open) | shared::cell_closed);
    }

    int32_t fan() const noexcept { return search.neighbor_span; }

    void expand(const map::SearchNode& parent, map::SearchCell& cell, uint32_t turn) {
        path_expand_neighbor(
            search, stores, parent, cell, static_cast<int32_t>(turn), terrain, held, held_hooks
        );
    }
};

} // namespace

void path_mark_cell(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    uint32_t x,
    uint32_t y
) {
    shared::mark_goal_cell(
        static_cast<uint32_t>(search.width),
        static_cast<uint32_t>(search.height),
        x,
        y,
        [&](uint32_t index) {
            map::SearchCell& cell = slot_at(cells, static_cast<int32_t>(index), "path grid");
            cell.mark = static_cast<uint8_t>(cell.mark | shared::cell_goal);
        },
        [&](uint32_t index) { set_block_bit(touched, index); }
    );
}

void path_expand_neighbor(
    map::PathSearch& search,
    SearchStores& stores,
    const map::SearchNode& parent,
    map::SearchCell& cell,
    int32_t step,
    const TerrainClassHooks& terrain,
    void* held,
    const map::HeldCallHooks& held_hooks
) {
    constexpr const char* routine = "path_expand_neighbor";
    if (step < 0 || step >= octant_count) {
        missing_record(routine, "direction");
    }
    const shared::ExpandRules rules{
        .width = static_cast<uint32_t>(search.width),
        .height = static_cast<uint32_t>(search.height),
        .passable_class = static_cast<uint32_t>(class_rough),
        .pass_marks = mark_class_skip,
        .goal_estimate = search.cell_search_result,
        .early_turn_cost = search.extra_cost,
        .early_run_limit = search.depth_limit,
    };
    SearchRecords records{search, stores, terrain, held, held_hooks};
    shared::expand_neighbor(
        records,
        rules,
        SearchRecords::open_node(parent),
        cell.direction,
        static_cast<uint32_t>(step)
    );
}

int32_t path_pop_and_expand(
    map::PathSearch& search,
    SearchStores& stores,
    const TerrainClassHooks& terrain,
    void* held,
    const map::HeldCallHooks& held_hooks
) {
    search.expand_count = wrap_add(search.expand_count, 1);
    search.expand_total = wrap_add(search.expand_total, 1);
    if (search.expand_count > expand_weight_after) {
        search.distance_weight = wrap_add(search.distance_weight, expand_weight_step);
        if (search.distance_weight > expand_weight_cap) {
            search.distance_weight = expand_weight_cap;
        }
    }
    SearchRecords records{search, stores, terrain, held, held_hooks};
    return shared::expand_best_node(records) ? 1 : 0;
}

void path_trace_waypoints(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    KingdomsUnit* unit,
    const SeatChoice& choice,
    uint32_t mode,
    const SearchCaller& caller
) {
    constexpr const char* routine = "path_trace_waypoints";
    const shared::RouteCell start{search.start_x, search.start_y};
    const shared::RouteCell finish{search.found_x, search.found_y};
    if (mode != 0) {
        shared::RouteCorners ends;
        ends.add(finish);
        ends.add(start);
        if (search.class5_near_start != 0) {
            require_unit_for_route(unit, routine);
            unit->flag_tail |= route_near;
        } else if (search.class5_beyond_start != 0) {
            require_unit_for_route(unit, routine);
            unit->flag_tail |= route_beyond;
        }
        store_corners(caller, choice, ends, routine);
        return;
    }
    if (search.cell_search_result > 0) {
        require_unit_for_route(unit, routine);
        unit->flag_tail |= route_result;
    }
    const int32_t manhattan =
        abs_diff(int32_t{finish.x} - start.x) + abs_diff(int32_t{finish.y} - start.y);
    const auto cell_on_route = [&](shared::RouteCell at) -> const map::SearchCell& {
        return slot_at(cells, search.width * at.y + at.x, "path grid");
    };
    int32_t walked = 0;
    const auto note_wide = [&](shared::RouteCell at) {
        walked += 1;
        if ((cell_on_route(at).mark & mark_class_wide) == 0 || search.cell_search_result != 0) {
            return;
        }
        if (choice.definition == nullptr) {
            missing_record(routine, "definition");
        }
        require_unit_for_route(unit, routine);
        if (choice.definition->speed_byte == 0) {
            return;
        }
        const int32_t threshold =
            near_dividend / static_cast<int32_t>(choice.definition->speed_byte);
        const int32_t away_x = abs_diff(int32_t{at.x} - start.x);
        const int32_t away_y = abs_diff(int32_t{at.y} - start.y);
        if ((unit->flag_tail & route_near) == 0 && away_x < threshold && away_y < threshold) {
            unit->flag_tail |= route_near;
        } else {
            unit->flag_tail |= route_beyond;
        }
    };
    const auto corners =
        shared::trace_route(start, finish, note_wide, [&](shared::RouteCell at) -> int32_t {
            const auto direction = static_cast<int8_t>(cell_on_route(at).direction);
            if (direction < 0 || direction > octant_mask) {
                missing_record(routine, "direction");
            }
            return direction;
        });
    if (walked > manhattan) {
        require_unit_for_route(unit, routine);
        unit->flag_tail |= route_long;
        unit->flag_tail &= route_clear_near;
        unit->flag_tail &= route_clear_beyond;
    }
    store_corners(caller, choice, corners, routine);
}

void path_prepare_search(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    KingdomsUnit& unit,
    const SeatChoice& choice,
    const SearchCaller& caller
) {
    constexpr const char* routine = "path_prepare_search";
    if (choice.definition == nullptr) {
        missing_record(routine, "definition");
    }
    if (choice.seat == nullptr) {
        missing_record(routine, "seat");
    }
    if (caller.game == nullptr) {
        missing_record(routine, "game");
    }
    int32_t budget = 0;
    path_budget_from_tick_age(
        search,
        unit,
        *choice.definition,
        choice.motion,
        *choice.seat,
        &budget,
        *caller.game,
        caller.active_counts,
        caller.path_count_limit
    );
    search.distance_weight = budget;
    if (search.distance_weight > weight_high || search.distance_weight < weight_low) {
        search.distance_weight = weight_high;
    }
    search.class5_near_start = 0;
    search.class5_beyond_start = 0;
    unit.flag_tail &= route_clear_near;
    unit.flag_tail &= route_clear_beyond;
    unit.flag_tail &= route_clear_result;
    unit.flag_tail &= route_clear_long;
    search.cost_class_7 = cost_steep;
    search.cost_class_other = cost_plain;
    search.cost_class_4 = cost_rough;
    if (unit_floats(unit, *choice.definition, choice.motion, routine)) {
        search.cost_class_4 = cost_rough_float;
    }
    search.cost_class_5 = cost_wide;
    scale_road(search, *choice.definition);
    write_turn_costs(search, unit, choice, routine);
    if (unit_floats(unit, *choice.definition, choice.motion, routine)) {
        search.depth_limit =
            static_cast<int32_t>(static_cast<uint32_t>(search.depth_limit) << float_depth_shift);
        search.extra_cost = static_cast<int32_t>(
            static_cast<uint32_t>(search.extra_cost) * static_cast<uint32_t>(float_extra_scale)
        );
    }
    search.navigator = choice.navigator;
    search.footprint = choice.motion->movement_class;
    search.start_x = unit.cell[0];
    search.start_y = unit.cell[1];
    auto prepared = caller;
    if (caller.prepare)
        caller.prepare(caller.context, unit, choice, search.retry == retry_give_up, prepared);
    clear_marked(search, cells, touched);
    shared::mark_goal_cells(
        search.start_x,
        search.start_y,
        [&](auto&& each) {
            for (const PathWaypoint& probe : prepared.probes) {
                each(probe.x, probe.z);
            }
        },
        [&](int32_t x, int32_t y) {
            path_mark_cell(
                search, cells, touched, static_cast<uint32_t>(x), static_cast<uint32_t>(y)
            );
        },
        [&](int32_t x, int32_t y) {
            search.goal_x = x;
            search.goal_y = y;
        }
    );
    if (prepared.start_blocked != 0) {
        note_goal(caller, static_cast<uint32_t>(note_blocked), routine);
        store_corners(caller, choice, {}, routine);
        path_release_search(
            search, &unit, choice.motion, choice.footprint_class, choice.class_grid
        );
        return;
    }
    search.start_distance = static_cast<int32_t>(map::forward_held_call(
        caller.held,
        static_cast<uint32_t>(static_cast<int32_t>(search.start_x)),
        static_cast<uint32_t>(static_cast<int32_t>(search.start_y)),
        caller.held_hooks
    ));
    const auto sx = static_cast<uint32_t>(static_cast<int32_t>(search.start_x));
    const auto sy = static_cast<uint32_t>(static_cast<int32_t>(search.start_y));
    if (sx >= static_cast<uint32_t>(search.width) || sy >= static_cast<uint32_t>(search.height)) {
        note_goal(caller, static_cast<uint32_t>(note_outside), routine);
        store_corners(caller, choice, {}, routine);
        path_release_search(
            search, &unit, choice.motion, choice.footprint_class, choice.class_grid
        );
        return;
    }
    search.cell_search_phase = 0;
}

void path_release_search(
    map::PathSearch& search,
    KingdomsUnit* unit,
    Motion* motion,
    data::defs_movement::MovementClass* footprint_class,
    ClassGrid* class_grid
) {
    constexpr const char* routine = "path_release_search";
    if (footprint_class != nullptr) {
        if (class_grid == nullptr) {
            missing_record(routine, "class grid");
        }
        sim_restamp_stale_unit(*footprint_class, *class_grid, unit, motion);
    }
    search.unit_slot = 0;
    search.footprint = 0;
}

void path_release_search_if_match(
    map::PathSearch& search,
    KingdomsUnit* unit,
    Motion* motion,
    uint32_t goal,
    data::defs_movement::MovementClass* footprint_class,
    ClassGrid* class_grid
) {
    constexpr const char* routine = "path_release_search_if_match";
    if (goal != search.goal_slot) {
        return;
    }
    if (search.unit_slot != 0) {
        search.release_count = wrap_add(search.release_count, 1);
        if (search.footprint != 0 && footprint_class != nullptr) {
            if (class_grid == nullptr) {
                missing_record(routine, "class grid");
            }
            sim_restamp_stale_unit(*footprint_class, *class_grid, unit, motion);
        }
    }
    search.unit_slot = 0;
    search.goal_slot = 0;
    search.navigator = 0;
    search.footprint = 0;
}

int32_t* path_budget_from_tick_age(
    map::PathSearch& search,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    const Motion* motion,
    const KingdomsPlayer& seat,
    int32_t* out,
    const KingdomsGame& game,
    std::span<const int32_t> active_counts,
    int32_t path_count_limit
) {
    constexpr const char* routine = "path_budget_from_tick_age";
    if (out == nullptr) {
        missing_record(routine, "budget");
    }
    if (seat.index >= active_counts.size()) {
        missing_record(routine, "active paths");
    }
    const int32_t count = active_counts[seat.index];
    if (search.seat_cursor >= path_search_seats) {
        missing_record(routine, "seat stamps");
    }
    const int32_t seat_index = search.seat_cursor;
    if (search.seat_stamp[seat_index] == 0) {
        search.seat_stamp[seat_index] = static_cast<int32_t>(game.sim_tick);
    }
    uint32_t age = game.sim_tick - static_cast<uint32_t>(search.seat_stamp[seat_index]);
    if (age > static_cast<uint32_t>(age_cap)) {
        age = static_cast<uint32_t>(age_cap);
    }
    if (search.retry > 0) {
        const auto extra = static_cast<uint32_t>(search.retry) * static_cast<uint32_t>(retry_age);
        age += extra;
    }
    double scale = bit_double(scale_plain_bits);
    if (unit_floats(unit, definition, motion, routine)) {
        scale = bit_double(scale_float_bits);
    }
    const int32_t signed_age = static_cast<int32_t>(age);
    const double unit_scale = bit_double(scale_unit_bits);
    double raw = 0;
    if (signed_age >= age_young) {
        uint32_t term = static_cast<uint32_t>(signed_age) * static_cast<uint32_t>(age_step) -
                        static_cast<uint32_t>(age_offset);
        if (count > path_count_limit) {
            term = term - static_cast<uint32_t>(path_count_limit) + static_cast<uint32_t>(count);
        }
        raw = static_cast<double>(static_cast<int32_t>(term)) * bit_double(scale_age_bits) +
              scale * unit_scale;
    } else if (count < path_count_limit) {
        raw = scale * unit_scale;
    } else {
        const int32_t gap = wrap_sub(count, path_count_limit);
        raw = static_cast<double>(gap) * bit_double(scale_age_bits) + scale * unit_scale;
    }
    *out = trunc_low32(raw);
    return out;
}

void sim_zero_search_block(std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts) noexcept {
    std::fill(counts.begin(), counts.end(), 0);
}

void sim_alloc_ai_search(
    KingdomsGame& game,
    map::PathSearch* search,
    const SearchStores& stores,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts
) {
    if (search) {
        map::path_alloc_search_grid(*search, game, stores.cells, stores.touched);
        game.ai_search = 1;
    } else {
        game.ai_search = 0;
    }
    sim_zero_search_block(counts);
}

void path_free_search_grid(const map::PathSearch& search, const GridReleaseHooks& hooks) {
    if (hooks.release_blocks == nullptr) {
        not_implemented("path_free_search_grid");
    }
    hooks.release_blocks(
        hooks.context, search.touched_slot, search.cells_slot, search.node_slot, search.heap_slot
    );
}

namespace {

void give_up(
    map::PathSearch& search,
    const SearchCaller& caller,
    KingdomsUnit* unit,
    const SeatChoice& choice,
    const char* routine
) {
    store_corners(caller, choice, {}, routine);
    path_release_search(search, unit, choice.motion, choice.footprint_class, choice.class_grid);
}

/// Shares the selected unit and its goal between the cell walk and the open list.
struct SeedStep {
    const SearchCaller& caller;
    const TerrainClassHooks& terrain;
    KingdomsUnit* unit{};
    const SeatChoice& choice;
    std::span<map::SearchCell> cells{};

    /// Routes the cell walk's completion through the same waypoint and release operations.
    map::SearchHooks hooks() {
        map::SearchHooks result{};
        result.context = this;
        result.held = caller.held;
        result.held_call = [](void* context, void* held, uint32_t x, uint32_t z) {
            const auto& links = static_cast<SeedStep*>(context)->caller.held_hooks;
            return map::forward_held_call(held, x, z, links);
        };
        result.cell_passability =
            [](void* context, map::PathSearch& search, int32_t x, int32_t z, int32_t direction) {
                const auto& links = static_cast<SeedStep*>(context)->terrain;
                if (!links.terrain_class)
                    not_implemented("terrain_class");
                return static_cast<uint32_t>(
                    links.terrain_class(links.context, search, x, z, direction)
                );
            };
        result.mark_mover = [](void* context, void*, uint32_t flag) {
            note_goal(static_cast<SeedStep*>(context)->caller, flag, "path_seed_search_node");
        };
        result.walk_path = [](void* context, map::PathSearch& search, uint32_t mode) {
            const auto& step = *static_cast<SeedStep*>(context);
            path_trace_waypoints(search, step.cells, step.unit, step.choice, mode, step.caller);
        };
        result.close_waypoints = [](void* context, map::PathSearch&, int32_t, int32_t) {
            const auto& step = *static_cast<SeedStep*>(context);
            store_corners(step.caller, step.choice, {}, "path_seed_search_node");
        };
        result.clear_path = [](void* context, map::PathSearch& search) {
            const auto& step = *static_cast<SeedStep*>(context);
            const auto& selected = step.choice;
            path_release_search(
                search, step.unit, selected.motion, selected.footprint_class, selected.class_grid
            );
        };
        return result;
    }
};

void run_phase(
    map::PathSearch& search,
    SearchStores& stores,
    bool& worked,
    SearchCaller caller,
    const TerrainClassHooks& terrain,
    KingdomsUnit* unit,
    const SeatChoice& choice,
    const char* routine
) {
    if (choice.path) {
        caller.navigator = choice.path;
        caller.held = choice.path;
    }
    if (search.stage == 0) {
        search.work_spent = prepare_work;
        search.stage = 1;
        worked = true;
        path_prepare_search(search, stores.cells, stores.touched, *unit, choice, caller);
        return;
    }
    if (search.stage == 1) {
        worked = true;
        search.stage = 2;
        if (choice.definition == nullptr) {
            missing_record(routine, "definition");
        }
        SeedStep step{caller, terrain, unit, choice, stores.cells};
        map::path_seed_search_node(
            search,
            *caller.game,
            stores.cells,
            stores.touched,
            stores.nodes,
            stores.heap,
            unit,
            choice.definition,
            step.hooks()
        );
        return;
    }
    if (search.stage == 2 && search.heap_count != search.root_pending &&
        search.expand_count < search.expand_limit) {
        worked = true;
        while (search.heap_count != search.root_pending) {
            search.work_spent = wrap_add(search.work_spent, pop_work);
            if (path_pop_and_expand(search, stores, terrain, caller.held, caller.held_hooks) != 0) {
                search.work_spent = wrap_add(search.work_spent, goal_work);
                path_trace_waypoints(search, stores.cells, unit, choice, 0, caller);
                path_release_search(
                    search, unit, choice.motion, choice.footprint_class, choice.class_grid
                );
                return;
            }
            const int32_t extra = search.retry > 0 ? 1 : 0;
            search.neighbor_span = extra + span_straight;
            if (search.work_spent >= search.work_budget) {
                return;
            }
        }
        return;
    }
    worked = true;
    if (search.retry >= retry_give_up) {
        give_up(search, caller, unit, choice, routine);
        return;
    }
    search.retry = wrap_add(search.retry, 1);
    search.retry_total = wrap_add(search.retry_total, 1);
    search.stage = 0;
}

void visit_seat(
    map::PathSearch& search,
    bool& worked,
    const SearchCaller& caller,
    int32_t* visited,
    const char* routine
) {
    const int32_t seat = search.seat_cursor;
    search.work_spent = wrap_add(search.work_spent, visit_work);
    visited[seat] += 1;
    const SeatWalk& walk = walk_at(caller, seat, routine);
    const oa_ref32 slot = search.unit_cursor[seat];
    if (slot < walk.first_slot || slot > walk.last_slot) {
        missing_record(routine, "unit cursor");
    }
    if (slot == walk.last_slot) {
        search.seat_stamp[seat] = static_cast<int32_t>(caller.game->sim_tick);
        search.unit_cursor[seat] = walk.first_slot;
    } else {
        search.unit_cursor[seat] = slot + 1;
    }
    KingdomsUnit* const unit = caller.units.begin + search.unit_cursor[seat];
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0) {
        return;
    }
    if ((unit->flags & unit_path_hold) != 0) {
        return;
    }
    if (unit->motion == 0) {
        return;
    }
    const SeatChoice& choice = choice_at(caller, walk, search.unit_cursor[seat], routine);
    if (choice.motion == nullptr) {
        missing_record(routine, "motion");
    }
    if (choice.motion->movement_class == 0) {
        return;
    }
    search.goal_slot =
        choice.path && !path_claim_search(*choice.path, caller.game->sim_tick) ? 0 : choice.goal;
    if (search.goal_slot == 0) {
        return;
    }
    worked = true;
    search.unit_slot = search.unit_cursor[seat];
    search.retry = 0;
    search.stage = 0;
}

} // namespace

void path_advance_seat_searches(
    map::PathSearch& search,
    SearchStores& stores,
    int32_t divisor,
    const SearchCaller& caller,
    const TerrainClassHooks& terrain
) {
    constexpr const char* routine = "path_advance_seat_searches";
    if (divisor <= 0) {
        return;
    }
    if (caller.game == nullptr) {
        missing_record(routine, "game");
    }
    if (caller.game->player_count == 0) {
        return;
    }
    search.pass_count = wrap_add(search.pass_count, 1);
    const SeatWeight weight = weigh_seats(caller, routine);
    if (weight.unweighted + weight.weighted == 0) {
        search.empty_count = wrap_add(search.empty_count, 1);
        return;
    }
    const int32_t weighted_total = weight.unweighted + weight.weighted * live_share;
    const int32_t base = (search.share_numerator / divisor) / weighted_total;
    search.work_budget = 0;
    int32_t modulus[path_search_seats]{};
    int32_t visited[path_search_seats]{};
    for (int32_t seat = 0; seat < path_search_seats; ++seat) {
        const int32_t active = active_at(caller, seat, routine);
        const KingdomsPlayer& player = caller.game->players[seat];
        if (!seat_eligible(player, active)) {
            search.seat_share[seat] = 0;
            modulus[seat] = 0;
            continue;
        }
        const int32_t share = player.units_live == 0 ? base : base * live_share;
        search.seat_share[seat] = share;
        search.work_budget = wrap_add(search.work_budget, share);
        modulus[seat] = caller.visit_modulus;
    }
    bool worked = false;
    while (search.work_budget > 0) {
        search.work_spent = 0;
        bool choose_unit = search.unit_slot == 0;
        if (!choose_unit) {
            const SeatWalk& walk = walk_at(caller, search.seat_cursor, routine);
            KingdomsUnit* const held = unit_at(caller.units, walk, search.unit_slot, routine);
            const SeatChoice& choice = choice_at(caller, walk, search.unit_slot, routine);
            const bool alive = (held->flags & OA_KINGDOMS_UNIT_ALIVE) != 0;
            const bool on_hold = (held->flags & unit_path_hold) != 0;
            if (!alive || on_hold) {
                path_release_search_if_match(
                    search,
                    held,
                    choice.motion,
                    search.goal_slot,
                    choice.footprint_class,
                    choice.class_grid
                );
                choose_unit = true;
            } else {
                run_phase(search, stores, worked, caller, terrain, held, choice, routine);
            }
        }
        if (choose_unit) {
            rotate_seat(search);
            const int32_t seat = search.seat_cursor;
            if (visited[seat] >= modulus[seat]) {
                search.work_budget = wrap_sub(search.work_budget, search.seat_share[seat]);
                search.seat_share[seat] = 0;
                continue;
            }
            visit_seat(search, worked, caller, visited, routine);
        }
        search.work_budget = wrap_sub(search.work_budget, search.work_spent);
        search.seat_share[search.seat_cursor] =
            wrap_sub(search.seat_share[search.seat_cursor], search.work_spent);
    }
    if (worked) {
        search.worked_count = wrap_add(search.worked_count, 1);
    }
}

} // namespace oa::kingdoms::sim::movement
