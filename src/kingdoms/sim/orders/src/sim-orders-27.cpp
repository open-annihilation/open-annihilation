// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat sight grids, the goal free list, footprint grades, chain marks, and
// order sounds.

#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::orders {
namespace {

constexpr int32_t k_grade_open = 7;
constexpr int32_t k_grade_blocked = -1;
constexpr int32_t k_grade_steep = 4;
constexpr int32_t k_grade_clear = 6;
constexpr int32_t k_scan_mode = 1;
constexpr int32_t k_keep_off_map = 2;
constexpr int32_t k_seat_status_skip = 3;
constexpr uint32_t k_los_round = 7u;
constexpr uint32_t k_los_present = 1u;
constexpr int32_t k_sound_mode = 7;
constexpr int32_t k_sound_volume = 0x7f;
constexpr int32_t k_command_attack_a = 1;
constexpr int32_t k_command_attack_b = 2;
constexpr int32_t k_command_guard_a = 5;
constexpr int32_t k_command_guard_b = 6;
constexpr int32_t k_command_patrol = 7;
constexpr int32_t k_command_move = 14;
constexpr int32_t k_command_select = 15;

[[noreturn]] void missing_call(const char* name) noexcept {
    std::fprintf(stderr, "missing call: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void bad_index(const char* name) noexcept {
    std::fprintf(stderr, "bad index: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[noreturn]] void list_full(const char* name) noexcept {
    std::fprintf(stderr, "list full: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

[[nodiscard]] int32_t water_line(uint8_t sea, int16_t depth) noexcept {
    return static_cast<int32_t>(
        static_cast<uint32_t>(sea) - static_cast<uint32_t>(static_cast<int32_t>(depth))
    );
}

[[nodiscard]] int32_t corner_slope(uint8_t high, uint8_t low) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(high) - static_cast<uint32_t>(low));
}

void insert_slot(FootprintOccupants& list, uint16_t slot, const char* name) {
    int32_t at = 0;
    if (list.allow_duplicates == 0) {
        while (at < list.count && list.slots[at] < slot)
            ++at;
        if (at < list.count && list.slots[at] == slot)
            return;
    } else {
        while (at < list.count && list.slots[at] <= slot)
            ++at;
    }
    if (list.slots == nullptr || list.count >= list.capacity)
        list_full(name);
    for (int32_t i = list.count; i > at; --i)
        list.slots[i] = list.slots[i - 1];
    list.slots[at] = slot;
    ++list.count;
}

void drop_for_water(
    FootprintGrade& result, int32_t low, int32_t high, int32_t bad_floor, int32_t bad_ceiling
) {
    if (result.grade > k_grade_steep && (low < bad_floor || bad_ceiling < high))
        result.grade = k_grade_steep;
}

const data::defs_movement::MovementClass* movement_of(
    const KingdomsUnitDef& def, std::span<const data::defs_movement::MovementClass> classes
) {
    if (def.movement_class == 0)
        return nullptr;
    const uint32_t slot = def.movement_class - 1u;
    if (slot >= classes.size())
        bad_index("movement classes");
    return &classes[slot];
}

bool feature_blocks(
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    int32_t plot_index
) {
    const map::MapPlot& plot = plots[static_cast<uint32_t>(plot_index)];
    const uint16_t word = plot.feature;
    if (word == map::feature_none)
        return false;
    uint16_t index = word;
    if (word >= map::feature_index_limit) {
        if (word != map::feature_continuation)
            return true;
        const int32_t step = static_cast<int32_t>(plot.back_z) * game.map_tiles_x +
                             static_cast<int32_t>(plot.back_x);
        const int32_t anchor = plot_index - step;
        if (anchor < 0 || static_cast<uint32_t>(anchor) >= plots.size())
            bad_index("map plots");
        const uint16_t anchor_word = plots[static_cast<uint32_t>(anchor)].feature;
        if (anchor_word >= map::feature_index_limit)
            return false;
        index = anchor_word;
    }
    if (game.feature_def_count <= static_cast<int32_t>(index))
        return true;
    if (index >= features.size())
        bad_index("feature definitions");
    return (features[index].flags & OA_KINGDOMS_FEATURE_BLOCKING) != 0;
}

void note_occupant(
    FootprintGrade& result,
    const map::MapPlot& plot,
    uint16_t excluded_slot,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions
) {
    if (plot.ground_unit == 0)
        return;
    const uint32_t slot = plot.ground_unit;
    if (slot >= units.size())
        return;
    const KingdomsUnit& occupant = units[slot];
    if ((occupant.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    if (occupant.slot_index == excluded_slot)
        return;
    if (occupant.def >= definitions.size())
        bad_index("unit definitions");
    const bool gate_cell = (plot.marks & plot_mark_gate_list) != 0;
    const bool gate_unit = (definitions[occupant.def].capability_flags & OA_KINGDOMS_CAP_GATE) != 0;
    if (!gate_cell || !gate_unit)
        insert_slot(result.occupants, occupant.slot_index, "footprint occupants");
    else
        insert_slot(result.gate_occupants, occupant.slot_index, "gate occupants");
}

void grade_cell(
    FootprintGrade& result,
    const KingdomsUnitDef& def,
    const KingdomsGame& game,
    const map::MapPlot& plot,
    const data::defs_movement::MovementClass* move,
    uint16_t excluded_slot,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions
) {
    const int32_t sea = static_cast<int32_t>(game.sea_level);
    const int32_t floor = water_line(game.sea_level, def.max_water_depth);
    const int32_t ceiling = water_line(game.sea_level, def.min_water_depth);
    const int32_t low = static_cast<int32_t>(plot.low_height);
    const int32_t high = static_cast<int32_t>(plot.high_height);
    if (low < floor || ceiling < high) {
        result.grade = k_grade_blocked;
        return;
    }
    const int32_t slope = corner_slope(plot.high_height, plot.low_height);
    const int32_t bad_floor = water_line(game.sea_level, def.bad_max_water_depth);
    const int32_t bad_ceiling = water_line(game.sea_level, def.bad_min_water_depth);
    if (low < sea) {
        if (static_cast<int32_t>(def.max_water_slope) < slope) {
            result.grade = k_grade_blocked;
            return;
        }
        if (result.grade > k_grade_steep) {
            if (move != nullptr && static_cast<int32_t>(move->bad_water_slope) < slope)
                result.grade = k_grade_steep;
            drop_for_water(result, low, high, bad_floor, bad_ceiling);
        }
    } else {
        if (static_cast<int32_t>(def.max_slope) < slope) {
            result.grade = k_grade_blocked;
            return;
        }
        if (result.grade > k_grade_steep && move != nullptr &&
            static_cast<int32_t>(move->bad_slope) < slope)
            result.grade = k_grade_steep;
        drop_for_water(result, low, high, bad_floor, bad_ceiling);
    }
    if (result.grade == k_grade_blocked)
        return;
    note_occupant(result, plot, excluded_slot, units, definitions);
    if ((plot.marks & map::plot_mark_road) == 0 && result.grade > k_grade_clear)
        result.grade = k_grade_clear;
}

} // namespace

void sim_init_seat_grids(
    KingdomsPlayer& seat,
    const KingdomsGame& game,
    uint8_t* los_grid,
    uint32_t los_capacity,
    const SeatGridHooks& hooks
) {
    seat.schedule_tick = game.sim_tick;
    seat.pos_a = 0;
    seat.pos_b = 0;
    seat.pos_c = 0;
    const int32_t rows = game.map_tiles_y / 2;
    const int32_t pitch = game.map_tiles_x / 2;
    seat.los_pitch = static_cast<uint32_t>(pitch);
    seat.los_rows = static_cast<uint32_t>(rows);
    const uint32_t cells = static_cast<uint32_t>(pitch) * static_cast<uint32_t>(rows);
    const uint32_t size = (cells + k_los_round) & ~k_los_round;
    seat.los_size = size;
    if (size == 0) {
        seat.los_bytes = 0;
    } else {
        if (los_grid == nullptr || los_capacity < size)
            list_full("line of sight grid");
        for (uint32_t i = 0; i < size; ++i)
            los_grid[i] = 0;
        seat.los_bytes = k_los_present;
    }
    if (hooks.alloc_squads == nullptr)
        missing_call("alloc squads");
    hooks.alloc_squads(hooks.context, seat);
    if (seat.occupied == 0 || seat.status != k_seat_status_skip) {
        if (hooks.init_seat_orders == nullptr)
            missing_call("init seat orders");
        seat.squad_group = hooks.init_seat_orders(hooks.context, seat);
        if (hooks.fill_build_picture == nullptr)
            missing_call("fill build picture");
        hooks.fill_build_picture(hooks.context, seat.index);
    }
}

void sim_free_seat_grids(KingdomsGame& game, const SeatGridHooks& hooks) {
    for (int32_t seat_index = 0; seat_index < OA_KINGDOMS_PLAYER_RECORD_COUNT; ++seat_index) {
        KingdomsPlayer& seat = game.players[seat_index];
        seat.los_pitch = 0;
        seat.los_rows = 0;
        seat.los_size = 0;
        seat.los_bytes = 0;
        if (hooks.free_squads == nullptr)
            missing_call("free squads");
        hooks.free_squads(hooks.context, seat);
        if (seat.squad_group != 0) {
            if (hooks.release_build_picture == nullptr)
                missing_call("release build picture");
            hooks.release_build_picture(hooks.context, seat.index);
            const oa_ref32 orders = seat.squad_group;
            if (hooks.free_seat_orders == nullptr)
                missing_call("free seat orders");
            hooks.free_seat_orders(hooks.context, orders);
            seat.squad_group = 0;
        }
        if (seat.float_object != 0)
            seat.float_object = 0;
    }
}

void sim_store_goal_down(OrderGoalPool& pool, oa_ref32 goal) {
    const int32_t next = pool.count - 1;
    if (next < 0 || next >= order_goal_pool_limit)
        bad_index("goal pool");
    pool.count = next;
    pool.slots[next] = goal;
}

void sim_store_goal(OrderGoalPool& pool, oa_ref32 goal) {
    sim_store_goal_down(pool, goal);
}

OrderGoal* sim_free_goal(OrderGoal& goal, oa_ref32 token, uint8_t flags, OrderGoalPool& pool) {
    goal.buffer = 0;
    goal.list_begin = 0;
    goal.list_end = 0;
    goal.kind = order_goal_base_kind;
    if ((flags & order_goal_return_to_pool) != 0)
        sim_store_goal(pool, token);
    return &goal;
}

OrderGoal* sim_release_goal(OrderGoal& goal, oa_ref32 token, uint8_t flags, OrderGoalPool& pool) {
    goal.kind = order_goal_base_kind;
    if ((flags & order_goal_return_to_pool) != 0)
        sim_store_goal(pool, token);
    return &goal;
}

int32_t map_grade_footprint_occupants(
    const KingdomsUnitDef& def,
    uint16_t excluded_slot,
    int32_t packed_cell,
    int32_t mode,
    FootprintGrade& result,
    const KingdomsGame& game,
    std::span<const map::MapPlot> plots,
    std::span<const KingdomsFeature> features,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const data::defs_movement::MovementClass> classes
) {
    result.occupants.count = 0;
    result.gate_occupants.count = 0;
    const int32_t cell_x = static_cast<int16_t>(packed_cell);
    const int32_t cell_z = static_cast<int16_t>(static_cast<uint32_t>(packed_cell) >> 16);
    const int32_t foot_x = def.footprint_x;
    const int32_t foot_z = def.footprint_z;
    const bool on_map = cell_x >= 0 && packed_cell >= 0 && cell_x + foot_x < game.map_tiles_x &&
                        cell_z + foot_z < game.map_tiles_y;
    if (!on_map) {
        if (mode != k_keep_off_map) {
            result.grade = k_grade_blocked;
            return k_grade_blocked;
        }
        result.grade = k_grade_open;
        return k_grade_open;
    }
    if (def.bmcode == 0) {
        result.grade = k_grade_blocked;
        return k_grade_blocked;
    }
    result.grade = k_grade_open;
    if (mode != k_scan_mode)
        return k_grade_open;
    const data::defs_movement::MovementClass* move = movement_of(def, classes);
    int32_t index = cell_z * game.map_tiles_x + cell_x;
    for (int32_t z = 0; z < foot_z; ++z) {
        for (int32_t x = 0; x < foot_x; ++x) {
            if (index < 0 || static_cast<uint32_t>(index) >= plots.size())
                bad_index("map plots");
            if (feature_blocks(game, plots, features, index)) {
                result.grade = k_grade_blocked;
                return k_grade_blocked;
            }
            grade_cell(
                result,
                def,
                game,
                plots[static_cast<uint32_t>(index)],
                move,
                excluded_slot,
                units,
                definitions
            );
            if (result.grade == k_grade_blocked)
                return k_grade_blocked;
            index += 1;
        }
        index += game.map_tiles_x - foot_x;
    }
    return result.grade;
}

int32_t
sim_chain_misses_mark(const KingdomsUnit& unit, int32_t mark, std::span<const KingdomsUnit> units) {
    if (unit.carrier != 0)
        return 0;
    uint32_t link = unit.chain;
    while (link != 0) {
        if (link >= units.size())
            bad_index("carried units");
        const KingdomsUnit& child = units[link];
        if (static_cast<int32_t>(child.attach_piece) == mark)
            return 0;
        link = child.chain_next;
    }
    return 1;
}

void sim_play_order_sound(
    const KingdomsUnit& unit,
    int32_t command,
    int32_t sound_override,
    int32_t voice,
    std::span<const KingdomsUnitDef> definitions,
    const OrderSoundHooks& hooks
) {
    int32_t sound = sound_override;
    if (sound_override < 0) {
        if (unit.def >= definitions.size())
            bad_index("unit definitions");
        sound = static_cast<int32_t>(definitions[unit.def].sound_class);
    }
    if (sound < 0)
        return;
    const char* name = "default";
    if (voice != 0) {
        if (command == k_command_attack_a || command == k_command_attack_b)
            name = "attack";
        else if (command == k_command_guard_a || command == k_command_guard_b)
            name = "guard";
        else if (command == k_command_patrol)
            name = "patrol";
        else if (command == k_command_move)
            name = "move";
        else if (command == k_command_select)
            name = "select";
    }
    if (hooks.play_named_sound == nullptr)
        missing_call("play named sound");
    hooks.play_named_sound(hooks.context, sound, name, k_sound_mode, k_sound_volume);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::seat_grids_not_implemented.size() == 0);
