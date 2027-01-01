// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing the order script for a command.

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/sim/orders.hpp"
#include "oa/sim/sight.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::signed_high_word;

namespace {

using oa::kingdoms::sim::map::MapPlot;

/// Unit flag tested beside the alive flag. The unit record does not name it.
constexpr uint32_t unit_order_bit = 0x1000;

/// Builder bit the assist click refuses. The unit record does not name it yet.
constexpr uint32_t k_builder_bit = 0x20u;

/// Low two flag bits. The value 2 is the class a ground-only weapon refuses.
constexpr uint32_t k_occupy_mask = 3u;
constexpr uint32_t k_occupy_air = 2u;

/// Only the low byte of the command is an order.
constexpr uint32_t k_command_mask = 0xffu;

/// Commands 1 through 14 are orders. 11 and 13 choose nothing.
constexpr uint32_t k_last_command = 14u;
constexpr uint32_t k_attack_command = 3u;
constexpr uint32_t k_guard_command = 7u;
constexpr uint32_t k_repair_command = 8u;

/// A seat whose status is not this, or that is empty, may help an ally.
constexpr uint8_t k_status_computer = 2u;

/// Cell column and row are the high halves shifted down by this.
constexpr int32_t k_cell_shift = 5;

/// A shift count keeps five bits. Seat 37 selects the same bit as seat 5.
constexpr uint32_t k_bit_mask = 0x1fu;

/// Low byte of a gate or a behavior query.
constexpr uint32_t k_low_byte = 0xffu;

/// A feature word below this is an index. 0xfffe steps back. 0xffff is empty.
constexpr uint16_t k_feature_limit = 0xfffa;
constexpr uint16_t k_feature_back = 0xfffe;
constexpr uint16_t k_feature_none = 0xffff;

/// Bit of the cell mark's high byte that blocks following.
constexpr uint32_t k_plot_mark = 0x20u;
constexpr int32_t k_mark_shift = 8;

/// A finished unit. The assist click compares with this exactly.
constexpr float k_build_done = 0.f;

/// Passed to the builder count for a click, and for a load order.
constexpr int32_t k_builder_pick = 1;
constexpr int32_t k_builder_load = 0;

/// Three weapon slots.
constexpr uint32_t k_slot_count = 3u;

struct State {
    const OrderChoiceHooks& hooks;
    const KingdomsGame& game;
    const OrderChoiceView& view;
    uint8_t assist = 0;
    KingdomsUnit& unit;
    KingdomsUnit* target = nullptr;
    const OrderPoint* point = nullptr;
    uint32_t skip_sight = 0;
    bool friendly = false;
    bool hostile = false;
    bool marked = false;
};

template <typename Fn>
Fn* need(Fn* fn, const char* name) {
    if (fn == nullptr)
        not_implemented(name);
    return fn;
}

[[nodiscard]] bool low_set(uint32_t value) noexcept {
    return (value & k_low_byte) != 0;
}

[[nodiscard]] bool living(const KingdomsUnit& unit) noexcept {
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && (unit.flags & unit_order_bit) == 0;
}

[[nodiscard]] bool flies(const KingdomsUnitDef& definition) noexcept {
    return (definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
}

[[nodiscard]] uint8_t named(const State& state, const char* name) {
    return need(state.hooks.script_index, "script_index")(state.hooks.context, name);
}

[[nodiscard]] uint8_t
by_air(const State& state, const KingdomsUnitDef& definition, const char* air, const char* ground) {
    return named(state, flies(definition) ? air : ground);
}

[[nodiscard]] const KingdomsUnitDef& definition_of(const State& state, const KingdomsUnit& unit) {
    const KingdomsUnitDef* definition =
        need(state.hooks.definition_of, "definition_of")(state.hooks.context, unit);
    if (definition == nullptr)
        not_implemented("definition_of");
    return *definition;
}

[[nodiscard]] KingdomsPlayer& seat_of(const State& state, const KingdomsUnit& unit) {
    KingdomsPlayer* seat = need(state.hooks.seat_of, "seat_of")(state.hooks.context, unit);
    if (seat == nullptr)
        not_implemented("seat_of");
    return *seat;
}

[[nodiscard]] const KingdomsWeapon& weapon_from(const State& state, oa_ref32 ref) {
    if (ref == 0)
        not_implemented("weapon_of");
    const KingdomsWeapon* weapon =
        need(state.hooks.weapon_of, "weapon_of")(state.hooks.context, ref);
    if (weapon == nullptr)
        not_implemented("weapon_of");
    return *weapon;
}

[[nodiscard]] uint32_t slot_index(const State& state, const KingdomsUnit& unit) {
    const uint32_t slot =
        need(state.hooks.selected_slot, "selected_slot")(state.hooks.context, unit) & k_low_byte;
    if (slot >= k_slot_count)
        not_implemented("selected_slot");
    return slot;
}

[[nodiscard]] const KingdomsWeapon& selected_weapon(const State& state, const KingdomsUnit& unit) {
    return weapon_from(state, unit.weapons[slot_index(state, unit)].weapon);
}

[[nodiscard]] const KingdomsWeapon&
defined_weapon(const State& state, const KingdomsUnitDef& definition) {
    const uint32_t slot = slot_index(state, state.unit);
    oa_ref32 ref = 0;
    if (slot == 0)
        ref = definition.weapon_1;
    else if (slot == 1)
        ref = definition.weapon_2;
    else
        ref = definition.weapon_3;
    return weapon_from(state, ref);
}

/// The second weapon slot. A water check reads this slot, not the selected one.
constexpr uint32_t k_second_slot = 1u;

[[nodiscard]] const KingdomsWeapon* second_weapon(const State& state) {
    const oa_ref32 ref = state.unit.weapons[k_second_slot].weapon;
    if (ref == 0)
        return nullptr;
    return &weapon_from(state, ref);
}

[[nodiscard]] bool
excluded(const State& state, const KingdomsUnitDef& definition, const KingdomsUnit& target) {
    const uint32_t* words =
        need(state.hooks.excluded_types, "excluded_types")(state.hooks.context, definition);
    if (words == nullptr)
        not_implemented("excluded_types");
    const uint16_t type = target.type_index;
    const uint32_t bit = 1u << (type & k_bit_mask);
    return (words[type >> k_cell_shift] & bit) != 0;
}

[[nodiscard]] int32_t
engages(const State& state, const KingdomsWeapon& weapon, const KingdomsUnit& target) {
    return need(state.hooks.weapon_engages, "weapon_engages")(state.hooks.context, weapon, target);
}

[[nodiscard]] uint32_t behavior(
    const State& state,
    const KingdomsWeapon& weapon,
    uint32_t (*query)(void*, oa_ref32),
    const char* name
) {
    return need(query, name)(state.hooks.context, weapon.behavior);
}

[[nodiscard]] bool blocked_by_stone(
    const State& state, const KingdomsWeapon& weapon, const KingdomsUnitDef& target_def
) {
    return low_set(behavior(state, weapon, state.hooks.behavior_stone, "behavior_stone")) &&
           (target_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_STONE) != 0;
}

[[nodiscard]] bool blocked_by_freeze(
    const State& state, const KingdomsWeapon& weapon, const KingdomsUnitDef& target_def
) {
    return low_set(behavior(state, weapon, state.hooks.behavior_freeze, "behavior_freeze")) &&
           (target_def.special_flags & OA_KINGDOMS_SPECIAL_CANT_FREEZE) != 0;
}

[[nodiscard]] bool ground_filters(
    const State& state,
    const KingdomsUnitDef& definition,
    const KingdomsWeapon& weapon,
    const KingdomsUnit& target
) {
    if (excluded(state, definition, target))
        return false;
    const KingdomsUnitDef& target_def = definition_of(state, target);
    if (blocked_by_stone(state, weapon, target_def))
        return false;
    if (blocked_by_freeze(state, weapon, target_def))
        return false;
    return true;
}

[[nodiscard]] bool in_sight(const State& state, const OrderPoint& point) {
    if (state.skip_sight != 0)
        return true;
    const KingdomsPlayer& seat = seat_of(state, state.unit);
    const auto index = oa::sim::sight::index_at(
        static_cast<int16_t>(signed_high_word(point.x)),
        static_cast<int16_t>(signed_high_word(point.y)),
        static_cast<int16_t>(signed_high_word(point.z)),
        seat.los_pitch,
        seat.los_rows
    );
    if (!index)
        return false;
    if (state.view.sight == nullptr)
        not_implemented("sight_grid");
    return oa::sim::sight::mapped_bit_set(state.view.sight[*index], state.game.periodic_seat);
}

[[nodiscard]] bool suppress_feature(const State& state, const MapPlot& plot) {
    uint16_t word = plot.feature;
    if (word == k_feature_none)
        return false;
    if (word >= k_feature_limit) {
        if (word != k_feature_back)
            return false;
        const uint32_t step =
            static_cast<uint32_t>(plot.back_z) * static_cast<uint32_t>(state.game.map_tiles_x) +
            static_cast<uint32_t>(plot.back_x);
        word = (&plot - static_cast<int32_t>(step))->feature;
        if (word >= k_feature_limit)
            return false;
    } else if (static_cast<int32_t>(word) >= state.game.feature_def_count) {
        return false;
    }
    if (state.view.features == nullptr)
        not_implemented("feature_defs");
    const uint32_t flags = state.view.features[word].flags;
    return (flags & OA_KINGDOMS_FEATURE_BLOCKING) != 0 && (flags & OA_KINGDOMS_FEATURE_DECAYS) != 0;
}

[[nodiscard]] const MapPlot* plotted(const State& state, const OrderPoint& point) {
    return oa::kingdoms::sim::map::map_plot_cell_at_world(state.game, state.view.plots, point);
}

[[nodiscard]] bool
gate_open(const State& state, uint32_t (*gate)(void*, const MapPlot*), const char* name) {
    const MapPlot* plot = plotted(state, *state.point);
    return low_set(need(gate, name)(state.hooks.context, plot));
}

void classify(State& state, uint32_t code) {
    state.friendly = false;
    state.hostile = false;
    state.marked = false;
    if (state.target == nullptr)
        return;
    KingdomsPlayer& mine = seat_of(state, state.unit);
    KingdomsPlayer& theirs = seat_of(state, *state.target);
    const bool open = mine.occupied == 0 || mine.status != k_status_computer ||
                      code == k_guard_command || code == k_repair_command;
    const bool allied =
        seat_counts_ally(mine, theirs.index) && mine.units_live != 0 && theirs.units_live != 0;
    if (open && allied)
        state.friendly = true;
    else
        state.hostile = true;
    if (state.point == nullptr)
        return;
    const MapPlot* plot = plotted(state, *state.point);
    if (plot != nullptr && ((plot->marks >> k_mark_shift) & k_plot_mark) != 0)
        state.marked = true;
}

[[nodiscard]] bool help_chosen(State& state, const KingdomsUnitDef& definition, uint8_t& index) {
    if (!state.friendly || state.target == nullptr)
        return false;
    if (need(state.hooks.can_help_build, "can_help_build")(
            state.hooks.context, state.unit, *state.target
        ) != 0) {
        index = by_air(state, definition, "VTOL_HELPBUILD", "HELPBUILD");
        return true;
    }
    if (need(state.hooks.can_repair, "can_repair")(
            state.hooks.context, state.unit, *state.target
        ) != 0) {
        index = by_air(state, definition, "VTOL_REPAIRUNIT", "REPAIRUNIT");
        return true;
    }
    return false;
}

[[nodiscard]] bool
pickup_chosen(const State& state, const KingdomsUnitDef& definition, int32_t mode, uint8_t& index) {
    if (state.target == nullptr)
        return false;
    if (need(state.hooks.can_load, "can_load")(state.hooks.context, state.unit, *state.target) == 0)
        return false;
    if (need(state.hooks.local_builders, "local_builders")(state.hooks.context, mode) == 0)
        return false;
    index = by_air(state, definition, "VTOL_PICKUP", "GROUND_PICKUP");
    return true;
}

[[nodiscard]] uint8_t follow_script(const State& state, const KingdomsUnitDef& definition) {
    return by_air(state, definition, "VTOL_FOLLOW", "FOLLOW_GROUND");
}

/// Tells whether a move or a click on a flyer moves a unit on the ground there instead of having it
/// guard the flyer (orders.ground-guards-aircraft).
[[nodiscard]] bool moves_to_flyer(const State& state, const KingdomsUnitDef& definition) {
    return state.hooks.rules.rules().orders.ground_guards_aircraft.enabled && !flies(definition) &&
           flies(definition_of(state, *state.target));
}

[[nodiscard]] uint8_t move_script(const State& state, const KingdomsUnitDef& definition) {
    return by_air(state, definition, "VTOL_MOVE", "MOVE_GROUND");
}

[[nodiscard]] bool
resurrect_chosen(const State& state, const KingdomsUnitDef& definition, uint8_t& index) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RESURRECT) == 0 ||
        state.point == nullptr)
        return false;
    if (!in_sight(state, *state.point))
        return false;
    if (!gate_open(state, state.hooks.feature_can_resurrect, "feature_can_resurrect"))
        return false;
    index = by_air(state, definition, "VTOL_RESURRECT", "RESURRECT");
    return true;
}

[[nodiscard]] bool
animate_chosen(const State& state, const KingdomsUnitDef& definition, uint8_t& index) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_ANIMATE) == 0 || state.point == nullptr)
        return false;
    if (!in_sight(state, *state.point))
        return false;
    if (!gate_open(state, state.hooks.feature_can_animate, "feature_can_animate"))
        return false;
    index = by_air(state, definition, "VTOL_RESURRECT", "RESURRECT");
    return true;
}

[[nodiscard]] bool
reclaim_chosen(const State& state, const KingdomsUnitDef& definition, uint8_t& index) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) == 0 || state.point == nullptr)
        return false;
    if (!in_sight(state, *state.point))
        return false;
    if (!gate_open(state, state.hooks.feature_can_reclaim, "feature_can_reclaim"))
        return false;
    index = by_air(state, definition, "VTOL_RECLAIM", "RECLAIM");
    return true;
}

[[nodiscard]] uint8_t move_if_able(const State& state, const KingdomsUnitDef& definition) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_MOVE) == 0 || state.unit.motion == 0)
        return 0;
    return move_script(state, definition);
}

[[nodiscard]] bool assist_refuses(State& state) {
    if (state.target == nullptr)
        return false;
    KingdomsUnit& target = *state.target;
    if (target.seat_byte != state.game.local_seat)
        return false;
    if ((target.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || (target.flags & unit_order_bit) != 0)
        return false;
    if ((target.flags & k_builder_bit) == 0)
        return false;
    if (!(target.build_remaining == k_build_done))
        return false;
    if (unit_occupy_follow(target) != 0)
        return false;
    if (target.carrier == 0)
        return true;
    const KingdomsUnit* carrier =
        need(state.hooks.unit_at, "unit_at")(state.hooks.context, target.carrier);
    if (carrier == nullptr)
        not_implemented("unit_at");
    return (carrier->flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
}

[[nodiscard]] uint8_t after_features(const State& state, const KingdomsUnitDef& definition) {
    uint8_t index = 0;
    if (resurrect_chosen(state, definition, index))
        return index;
    if (animate_chosen(state, definition, index))
        return index;
    if (reclaim_chosen(state, definition, index))
        return index;
    return move_if_able(state, definition);
}

[[nodiscard]] uint8_t choose_click(State& state, const KingdomsUnitDef& definition) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0 && state.hostile)
        return sim_choose_order_script(
            state.hooks,
            state.game,
            state.view,
            state.assist,
            k_attack_command,
            state.unit,
            state.target,
            state.point,
            0
        );
    uint8_t index = 0;
    if (help_chosen(state, definition, index))
        return index;
    if (state.assist != 0) {
        if (assist_refuses(state))
            return 0;
        return after_features(state, definition);
    }
    if (pickup_chosen(state, definition, k_builder_pick, index))
        return index;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_GUARD) != 0 && state.friendly &&
        !state.marked && !moves_to_flyer(state, definition))
        return follow_script(state, definition);
    return after_features(state, definition);
}

[[nodiscard]] uint8_t choose_move(State& state, const KingdomsUnitDef& definition) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_MOVE) == 0)
        return 0;
    if (state.unit.motion == 0)
        return named(state, "QMOVE");
    if (state.target != nullptr) {
        if (state.marked)
            return move_script(state, definition);
        uint8_t index = 0;
        if (help_chosen(state, definition, index))
            return index;
        if (pickup_chosen(state, definition, k_builder_pick, index))
            return index;
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_GUARD) != 0 && state.friendly &&
            !moves_to_flyer(state, definition))
            return follow_script(state, definition);
    }
    return move_script(state, definition);
}

[[nodiscard]] bool water_allows(
    const State& state, const KingdomsWeapon& selected, const KingdomsUnitDef& definition
) {
    const KingdomsUnitDef& target_def = definition_of(state, *state.target);
    const int32_t height =
        signed_high_word(target_def.extent_or_model) + signed_high_word(state.target->pos_y);
    const int32_t sea = static_cast<int32_t>(state.game.sea_level);
    const KingdomsWeapon* second = second_weapon(state);
    if (height < sea) {
        const bool selected_water = (selected.flags & OA_KINGDOMS_WEAPON_WATER) != 0;
        const bool second_water =
            second != nullptr && (second->flags & OA_KINGDOMS_WEAPON_WATER) != 0;
        return selected_water || second_water;
    }
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_CAN_HOVER) == 0)
        return true;
    if ((selected.flags & OA_KINGDOMS_WEAPON_WATER) != 0)
        return false;
    if (second != nullptr && (second->flags & OA_KINGDOMS_WEAPON_WATER) != 0)
        return false;
    return true;
}

[[nodiscard]] uint8_t
air_enemy(State& state, const KingdomsUnitDef& definition, const KingdomsWeapon& selected) {
    if (excluded(state, definition, *state.target))
        return 0;
    if (engages(state, selected, *state.target) == 0)
        return 0;
    const KingdomsUnitDef& target_def = definition_of(state, *state.target);
    if (blocked_by_stone(state, selected, target_def))
        return 0;
    if (blocked_by_freeze(state, selected, target_def))
        return 0;
    const bool dropped =
        (defined_weapon(state, definition).flags & OA_KINGDOMS_WEAPON_DROPPED) != 0;
    const bool target_flies = flies(target_def);
    if (dropped && !target_flies)
        return named(state, "AIRSTRIKE");
    const bool dropped_again =
        (defined_weapon(state, definition).flags & OA_KINGDOMS_WEAPON_DROPPED) != 0;
    if (!dropped_again && target_flies)
        return named(state, "AIRTOAIR");
    if (target_flies)
        return 0;
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0)
        return named(state, "AIRTOGROUNDHOVER");
    return named(state, "AIRTOGROUND");
}

[[nodiscard]] uint8_t
ground_enemy(State& state, const KingdomsUnitDef& definition, const KingdomsWeapon& selected) {
    if (state.unit.motion != 0 && state.target != nullptr &&
        engages(state, selected, *state.target) > 0 &&
        ground_filters(state, definition, selected, *state.target)) {
        if (!low_set(behavior(state, selected, state.hooks.behavior_hold, "behavior_hold")))
            return named(state, "ATTACK_CHASE");
        return named(state, "ATTACK_MELEE");
    }
    if ((state.unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0 && state.target != nullptr &&
        engages(state, selected, *state.target) > 0 &&
        ground_filters(state, definition, selected, *state.target))
        return named(state, "ATTACK_NOMOVE");
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_KAMIKAZE) != 0)
        return named(state, "ATTACK_KAMIKAZE");
    return 0;
}

[[nodiscard]] uint8_t
friendly_attack(State& state, const KingdomsUnitDef& definition, const KingdomsWeapon& selected) {
    if ((selected.flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0)
        return 0;
    if (!flies(definition)) {
        if (!low_set(behavior(state, selected, state.hooks.behavior_hold, "behavior_hold")))
            return named(state, "SUPPRESS");
        if (state.point == nullptr)
            return 0;
        const MapPlot* plot = plotted(state, *state.point);
        if (plot == nullptr || !suppress_feature(state, *plot))
            return 0;
        return named(state, "SUPPRESS");
    }
    if ((defined_weapon(state, definition).flags & OA_KINGDOMS_WEAPON_DROPPED) != 0)
        return named(state, "AIRSTRIKE");
    if ((definition.trait_flags & OA_KINGDOMS_TRAIT_HOVER_ATTACK) != 0)
        return named(state, "AIRTOGROUNDHOVER");
    return named(state, "AIRTOGROUND");
}

[[nodiscard]] uint8_t choose_attack(State& state, const KingdomsUnitDef& definition) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_WEAPON1) == 0)
        return 0;
    if ((state.unit.flags & OA_KINGDOMS_UNIT_ARMED) == 0) {
        if ((definition.trait_flags & OA_KINGDOMS_TRAIT_KAMIKAZE) != 0)
            return named(state, "ATTACK_KAMIKAZE");
        return 0;
    }
    const KingdomsWeapon& selected = selected_weapon(state, state.unit);
    if (!state.hostile)
        return friendly_attack(state, definition, selected);
    const uint32_t kind = state.target->flags & k_occupy_mask;
    if (kind == k_occupy_air) {
        if ((selected.flags & OA_KINGDOMS_WEAPON_NO_AIR) != 0)
            return 0;
    } else if ((selected.flags & OA_KINGDOMS_WEAPON_TO_AIR) != 0) {
        return 0;
    }
    if (!water_allows(state, selected, definition))
        return 0;
    if (flies(definition))
        return air_enemy(state, definition, selected);
    return ground_enemy(state, definition, selected);
}

[[nodiscard]] uint8_t choose_load(State& state, const KingdomsUnitDef& definition) {
    if (state.target == nullptr) {
        if (state.point != nullptr)
            return 0;
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
            return 0;
        if (need(state.hooks.local_builders, "local_builders")(
                state.hooks.context, k_builder_load
            ) == 0)
            return 0;
        return by_air(state, definition, "VTOL_PICKUP", "GROUND_PICKUP");
    }
    uint8_t index = 0;
    if (!pickup_chosen(state, definition, k_builder_load, index))
        return 0;
    return index;
}

[[nodiscard]] uint8_t reclaim_script(const State& state, const KingdomsUnitDef& definition) {
    if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_RECLAIM) == 0)
        return 0;
    uint8_t index = 0;
    if (state.point != nullptr) {
        if (resurrect_chosen(state, definition, index))
            return index;
        if (animate_chosen(state, definition, index))
            return index;
        if (in_sight(state, *state.point) &&
            gate_open(state, state.hooks.feature_can_reclaim, "feature_can_reclaim"))
            return by_air(state, definition, "VTOL_RECLAIM", "RECLAIM");
    }
    if (state.target == nullptr && state.point == nullptr)
        return by_air(state, definition, "VTOL_RECLAIMAREA", "RECLAIMAREA");
    return 0;
}

} // namespace

uint8_t sim_choose_order_script(
    const OrderChoiceHooks& hooks,
    const KingdomsGame& game,
    const OrderChoiceView& view,
    uint8_t assist,
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
    const OrderPoint* point,
    uint32_t skip_sight
) noexcept {
    if (!living(unit))
        return 0;
    if (target != nullptr && !living(*target))
        return 0;
    const uint32_t code = command & k_command_mask;
    State state{hooks, game, view, assist, unit, target, point, skip_sight, false, false, false};
    classify(state, code);
    if (code == 0 || code > k_last_command)
        return 0;
    // Stop does not read the definition. Commands 11 and 13 choose nothing.
    if (code == 10)
        return named(state, "STOP");
    if (code == 11 || code == 13)
        return 0;
    const KingdomsUnitDef& definition = definition_of(state, unit);
    switch (code) {
    case 1:
        return choose_click(state, definition);
    case 2:
        return choose_move(state, definition);
    case 3:
        return choose_attack(state, definition);
    case 4:
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_DGUN) == 0)
            return 0;
        return named(state, "ATTACKSPECIAL");
    case 5:
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_TRANSPORT) == 0)
            return 0;
        return by_air(state, definition, "VTOL_UNLOAD", "GROUND_UNLOAD");
    case 6:
        return choose_load(state, definition);
    case 7:
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_GUARD) == 0 || !state.friendly)
            return 0;
        return follow_script(state, definition);
    case 8: {
        uint8_t index = 0;
        if (!help_chosen(state, definition, index))
            return 0;
        return index;
    }
    case 9:
        if ((definition.capability_flags & OA_KINGDOMS_CAP_CAN_PATROL) == 0)
            return 0;
        if (unit.motion == 0)
            return named(state, "QPATROL");
        return by_air(state, definition, "VTOL_PATROL", "PATROL");
    case 12:
        return reclaim_script(state, definition);
    case 14:
        if (definition.build_list_b == 0 || unit.motion == 0)
            return 0;
        return by_air(state, definition, "VTOL_MOBILEBUILD", "MOBILEBUILD");
    default:
        return 0;
    }
}

} // namespace oa::kingdoms::sim::orders
