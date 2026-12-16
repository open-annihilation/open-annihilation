// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search. The open heap, the marked grid, the budget, and
// the pass that shares that budget across the seats.

#include "oa/kingdoms/sim/movement/path_search.hpp"

#include "oa/kingdoms/sim/map/path_heap.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace oa::kingdoms::sim::movement {
namespace {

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
constexpr int32_t corner_cap = 0x40;
constexpr int32_t cell_double = 2;
constexpr int32_t cell_shift = 3;
constexpr int32_t near_dividend = 0x32;
constexpr int32_t distance_sentinel = 0x7fffffff;
constexpr int32_t class_rough = 4;
constexpr int32_t class_wide = 5;
constexpr int32_t class_steep = 7;
constexpr int32_t octant_count = 8;
constexpr int32_t float_depth_shift = 1;
constexpr int32_t mark_state = 3;
constexpr int32_t mark_goal = 4;
constexpr int32_t mark_closed_state = 2;
constexpr int32_t mark_open_state = 1;
constexpr int32_t mark_blocked_state = 3;
constexpr int32_t mark_reached = 5;
constexpr int32_t mark_class_wide = 0x40;
constexpr int32_t mark_class_skip = 0x18;
constexpr int32_t group_shift = 8;
constexpr int32_t bit_in_word = 3;
constexpr int32_t bit_in_group = 0x1f;
constexpr int32_t cells_per_bit = 8;
constexpr int32_t mark_round = 0xff;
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
constexpr int8_t step_dx[8] = {0, -1, -1, -1, 0, 1, 1, 1};
constexpr int8_t step_dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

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

void set_block_bit(SearchStores& stores, uint32_t index) {
    const int32_t word = static_cast<int32_t>(index >> group_shift);
    const uint32_t bit = (index >> bit_in_word) & static_cast<uint32_t>(bit_in_group);
    slot_at(stores.touched, word, "path marks") |= 1u << bit;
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

[[nodiscard]] int32_t grown_cost(
    const map::PathSearch& search,
    int32_t octant,
    int32_t step,
    int32_t step_cost,
    int32_t parent_cost,
    int16_t parent_depth
) noexcept {
    int32_t grown = wrap_add(search.move_cost[octant], search.turn_cost[step]);
    grown = wrap_add(grown, step_cost);
    grown = wrap_add(grown, parent_cost);
    if (step != 0 && static_cast<int32_t>(parent_depth) < search.depth_limit) {
        grown = wrap_add(grown, search.extra_cost);
    }
    return grown;
}

[[nodiscard]] int32_t keyed(int32_t weight, int32_t cost, int32_t grown) noexcept {
    const int64_t wide = static_cast<int64_t>(weight) * static_cast<int64_t>(cost);
    const int32_t shifted = static_cast<int32_t>(wide >> 16);
    const auto summed = static_cast<uint32_t>(grown) + static_cast<uint32_t>(shifted);
    return static_cast<int32_t>(summed);
}

void clear_bit(std::span<map::SearchCell> cells, int32_t slot) {
    map::SearchCell& cell = slot_at(cells, slot, "path grid");
    cell.mark = 0;
}

/// Clears one mark word. A full group clears each set bit's own eight cells.
/// The last group judges every bit by the group's first eight indexes.
void clear_group(
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    int32_t group,
    int32_t count,
    bool last
) {
    uint32_t mask = slot_at(touched, group, "path marks");
    if (mask == 0) {
        return;
    }
    touched[static_cast<std::size_t>(group)] = 0;
    int32_t bit = 0;
    while (mask != 0) {
        if ((mask & 1u) != 0) {
            const int32_t base = (group << group_shift) + bit * cells_per_bit;
            int32_t check = group << group_shift;
            for (int32_t left = cells_per_bit; left != 0; --left) {
                const int32_t slot = base + (cells_per_bit - left);
                if (!last || check < count) {
                    clear_bit(cells, slot);
                }
                ++check;
            }
        }
        mask >>= 1;
        ++bit;
    }
}

void clear_marked(
    map::PathSearch& search, std::span<map::SearchCell> cells, std::span<uint32_t> touched
) {
    const int32_t summed = static_cast<int32_t>(
        static_cast<uint32_t>(search.cell_count) + static_cast<uint32_t>(mark_round)
    );
    const int32_t groups = (summed >> group_shift) - 1;
    int32_t group = 0;
    for (; group < groups; ++group) {
        clear_group(cells, touched, group, search.cell_count, false);
    }
    clear_group(cells, touched, group, search.cell_count, true);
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

[[nodiscard]] uint16_t world_axis(uint16_t cell, uint16_t along) noexcept {
    const auto doubled =
        static_cast<uint16_t>(static_cast<uint32_t>(cell) * static_cast<uint32_t>(cell_double));
    const auto summed = static_cast<uint16_t>(static_cast<uint32_t>(doubled) + along);
    return static_cast<uint16_t>(static_cast<uint32_t>(summed) << cell_shift);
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
    const PathWaypoint* ring,
    int32_t raw,
    const char* routine
) {
    if (caller.navigator == nullptr) {
        missing_record(routine, "navigator");
    }
    if (choice.seat == nullptr) {
        missing_record(routine, "seat");
    }
    const int32_t passed = std::min(raw, corner_cap);
    PathWaypoint worlds[corner_cap]{};
    if (passed) {
        if (choice.footprint_class == nullptr) {
            missing_record(routine, "footprint");
        }
        const auto along_x = static_cast<uint16_t>(choice.footprint_class->footprint_x);
        const auto along_z = static_cast<uint16_t>(choice.footprint_class->footprint_z);
        int32_t index = raw;
        for (int32_t wrote = 0; wrote < passed; ++wrote) {
            index -= 1;
            const PathWaypoint& point = ring[index & (corner_cap - 1)];
            worlds[wrote].x =
                static_cast<int16_t>(world_axis(static_cast<uint16_t>(point.x), along_x));
            worlds[wrote].z =
                static_cast<int16_t>(world_axis(static_cast<uint16_t>(point.z), along_z));
        }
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

void cheapen_open(
    map::PathSearch& search,
    SearchStores& stores,
    map::SearchNode& node,
    int32_t step,
    int32_t grown,
    int16_t parent_depth
) {
    const int32_t old_cost = node.cost_so_far;
    node.cost_so_far = grown;
    node.key = wrap_add(node.key, wrap_sub(grown, old_cost));
    node.depth = step == 0 ? static_cast<int16_t>(parent_depth + 1) : static_cast<int16_t>(1);
    map::PathHeap({search, stores.nodes, stores.heap})
        .decrease_key(static_cast<std::size_t>(node.heap_slot));
}

} // namespace

void path_mark_cell(
    map::PathSearch& search,
    std::span<map::SearchCell> cells,
    std::span<uint32_t> touched,
    uint32_t x,
    uint32_t y
) {
    if (x >= static_cast<uint32_t>(search.width) || y >= static_cast<uint32_t>(search.height)) {
        return;
    }
    const uint32_t index = static_cast<uint32_t>(search.width) * y + x;
    map::SearchCell& cell = slot_at(cells, static_cast<int32_t>(index), "path grid");
    cell.mark = static_cast<uint8_t>(cell.mark | mark_goal);
    const int32_t word = static_cast<int32_t>(index >> group_shift);
    const uint32_t bit = (index >> bit_in_word) & static_cast<uint32_t>(bit_in_group);
    slot_at(touched, word, "path marks") |= 1u << bit;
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
    const int32_t octant = (static_cast<int32_t>(cell.direction) + step) & octant_mask;
    const int32_t next_x = static_cast<int32_t>(parent.x) + step_dx[octant];
    const int32_t next_y = static_cast<int32_t>(parent.y) + step_dy[octant];
    if (static_cast<uint32_t>(next_x) >= static_cast<uint32_t>(search.width) ||
        static_cast<uint32_t>(next_y) >= static_cast<uint32_t>(search.height)) {
        return;
    }
    map::SearchCell& grid = cell_at(search, stores, next_x, next_y);
    const uint32_t low = grid.mark & static_cast<uint32_t>(mark_state);
    if (low == static_cast<uint32_t>(mark_closed_state) ||
        low == static_cast<uint32_t>(mark_blocked_state)) {
        return;
    }
    if (low == 0u) {
        const uint32_t index = static_cast<uint32_t>(search.width) * static_cast<uint32_t>(next_y) +
                               static_cast<uint32_t>(next_x);
        set_block_bit(stores, index);
        if (terrain.terrain_class == nullptr) {
            not_implemented("terrain_class");
        }
        const int32_t kind = terrain.terrain_class(terrain.context, search, next_x, next_y, octant);
        if (kind == class_wide) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_class_wide);
        } else if (
            static_cast<uint32_t>(kind) < static_cast<uint32_t>(class_rough) &&
            (grid.mark & mark_class_skip) == 0
        ) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_blocked_state);
            return;
        }
        const int32_t cost = static_cast<int32_t>(map::forward_held_call(
            held, static_cast<uint32_t>(next_x), static_cast<uint32_t>(next_y), held_hooks
        ));
        if (cost > search.cell_search_result) {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_open_state);
        } else {
            grid.mark = static_cast<uint8_t>(grid.mark | mark_reached);
        }
        grid.direction = static_cast<uint8_t>(octant);
        const int16_t depth =
            step == 0 ? static_cast<int16_t>(parent.depth + 1) : static_cast<int16_t>(1);
        const int16_t step_cost = class_step(search, kind);
        const int32_t grown =
            grown_cost(search, octant, step, step_cost, parent.cost_so_far, parent.depth);
        const int32_t key = keyed(search.distance_weight, cost, grown);
        const map::SearchNode value{
            0,
            static_cast<int16_t>(next_x),
            static_cast<int16_t>(next_y),
            grown,
            key,
            step_cost,
            depth
        };
        map::PathHeap open({search, stores.nodes, stores.heap});
        grid.node_index = static_cast<int16_t>(open.insert(value));
        return;
    }
    const auto slot = static_cast<uint16_t>(grid.node_index);
    map::SearchNode& node = map::PathNodes{search, stores.nodes, stores.heap}.node(slot);
    const int32_t grown =
        grown_cost(search, octant, step, node.step_cost, parent.cost_so_far, parent.depth);
    if (grown >= node.cost_so_far) {
        return;
    }
    grid.direction = static_cast<uint8_t>(octant);
    cheapen_open(search, stores, node, step, grown, parent.depth);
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
    map::PathNodes nodes{search, stores.nodes, stores.heap};
    map::PathHeap open(nodes);
    const map::SearchNode parent = nodes.node(open.peek());
    open.pop();
    map::SearchCell& grid = cell_at(search, stores, parent.x, parent.y);
    if ((grid.mark & mark_goal) != 0) {
        search.found_x = parent.x;
        search.found_y = parent.y;
        return 1;
    }
    grid.mark = static_cast<uint8_t>(
        (grid.mark & static_cast<uint8_t>(~mark_open_state)) | mark_closed_state
    );
    const int32_t span = search.neighbor_span;
    int32_t step = wrap_sub(0, span);
    if (step > span) {
        return 0;
    }
    while (step <= search.neighbor_span) {
        const map::SearchNode copy = parent;
        path_expand_neighbor(
            search, stores, copy, grid, step & octant_mask, terrain, held, held_hooks
        );
        step = wrap_add(step, 1);
    }
    return 0;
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
    PathWaypoint ring[corner_cap]{};
    int32_t raw = 0;
    if (mode != 0) {
        ring[0].x = search.found_x;
        ring[0].z = search.found_y;
        ring[1].x = search.start_x;
        ring[1].z = search.start_y;
        raw = 2;
        if (search.class5_near_start != 0) {
            require_unit_for_route(unit, routine);
            unit->flag_tail |= route_near;
        } else if (search.class5_beyond_start != 0) {
            require_unit_for_route(unit, routine);
            unit->flag_tail |= route_beyond;
        }
        store_corners(caller, choice, ring, raw, routine);
        return;
    }
    if (search.cell_search_result > 0) {
        require_unit_for_route(unit, routine);
        unit->flag_tail |= route_result;
    }
    int16_t walk_x = search.found_x;
    int16_t walk_y = search.found_y;
    ring[0].x = walk_x;
    ring[0].z = walk_y;
    raw = 1;
    const int32_t goal_index = static_cast<int32_t>(search.width) * walk_y + walk_x;
    int32_t direction = static_cast<int8_t>(slot_at(cells, goal_index, "path grid").direction);
    const int32_t manhattan = abs_diff(static_cast<int32_t>(walk_x) - search.start_x) +
                              abs_diff(static_cast<int32_t>(walk_y) - search.start_y);
    int32_t walked = 0;
    while (walk_x != search.start_x || walk_y != search.start_y) {
        walked += 1;
        const int32_t here_index = static_cast<int32_t>(search.width) * walk_y + walk_x;
        map::SearchCell& here = slot_at(cells, here_index, "path grid");
        if ((here.mark & mark_class_wide) != 0 && search.cell_search_result == 0) {
            if (choice.definition == nullptr) {
                missing_record(routine, "definition");
            }
            if (unit == nullptr) {
                missing_record(routine, "path unit");
            }
            if (choice.definition->speed_byte != 0) {
                uint32_t route = unit->flag_tail;
                const int32_t threshold =
                    near_dividend / static_cast<int32_t>(choice.definition->speed_byte);
                const int32_t away_x = abs_diff(static_cast<int32_t>(walk_x) - search.start_x);
                const int32_t away_y = abs_diff(static_cast<int32_t>(walk_y) - search.start_y);
                if ((route & route_near) == 0 && away_x < threshold && away_y < threshold) {
                    route |= route_near;
                    unit->flag_tail = route;
                } else if ((route & route_beyond) == 0) {
                    route |= route_beyond;
                    unit->flag_tail = route;
                }
            }
        }
        const int32_t next_dir = static_cast<int8_t>(here.direction);
        if (next_dir != direction) {
            ring[raw & (corner_cap - 1)].x = walk_x;
            ring[raw & (corner_cap - 1)].z = walk_y;
            raw += 1;
            direction = next_dir;
        }
        if (direction < 0 || direction > octant_mask) {
            missing_record(routine, "direction");
        }
        walk_x = static_cast<int16_t>(walk_x - step_dx[direction]);
        walk_y = static_cast<int16_t>(walk_y - step_dy[direction]);
    }
    ring[raw & (corner_cap - 1)].x = search.start_x;
    ring[raw & (corner_cap - 1)].z = search.start_y;
    raw += 1;
    if (walked > manhattan) {
        require_unit_for_route(unit, routine);
        unit->flag_tail |= route_long;
        unit->flag_tail &= route_clear_near;
        unit->flag_tail &= route_clear_beyond;
    }
    store_corners(caller, choice, ring, raw, routine);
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
    int32_t best = distance_sentinel;
    for (const PathWaypoint& probe : prepared.probes) {
        const int32_t px = probe.x;
        const int32_t py = probe.z;
        path_mark_cell(
            search, cells, touched, static_cast<uint32_t>(px), static_cast<uint32_t>(py)
        );
        const auto dx = static_cast<uint32_t>(static_cast<int32_t>(search.start_x) - px);
        const auto dy = static_cast<uint32_t>(static_cast<int32_t>(search.start_y) - py);
        const int32_t distance = static_cast<int32_t>(dx * dx + dy * dy);
        if (distance < best) {
            best = distance;
            search.goal_x = px;
            search.goal_y = py;
        }
    }
    if (prepared.start_blocked != 0) {
        note_goal(caller, static_cast<uint32_t>(note_blocked), routine);
        store_corners(caller, choice, nullptr, 0, routine);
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
        store_corners(caller, choice, nullptr, 0, routine);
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
    store_corners(caller, choice, nullptr, 0, routine);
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
            store_corners(step.caller, step.choice, nullptr, 0, "path_seed_search_node");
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
