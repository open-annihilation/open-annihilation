// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>

static_assert(oa::kingdoms::sim::orders::order_commands_not_implemented.size() == 0);

namespace oa::kingdoms::sim::orders {
namespace {

constexpr uint32_t command_mask = 0xffu;
constexpr uint32_t command_span = 0x0du;
constexpr uint32_t small_span = 0x0bu;
constexpr uint32_t command_attack = 1u;
constexpr uint32_t command_move = 2u;
constexpr uint32_t command_weapon = 3u;
constexpr uint32_t command_dgun = 4u;
constexpr uint32_t command_transport = 5u;
constexpr uint32_t command_load = 6u;
constexpr uint32_t command_guard = 7u;
constexpr uint32_t command_repair = 8u;
constexpr uint32_t command_patrol = 9u;
constexpr uint32_t command_reclaim = 0x0cu;
constexpr uint32_t command_build = 0x0eu;

constexpr int32_t refused = 0x13;
constexpr int32_t attack_ok = 1;
constexpr int32_t dropped_attack = 2;
constexpr int32_t attack_no = 3;
constexpr int32_t guard_order = 5;
constexpr int32_t repair_or_continue_order = 6;
constexpr int32_t patrol_order = 7;
constexpr int32_t resurrect_order = 0x0a;
constexpr int32_t reclaim_order = 0x0b;
constexpr int32_t load_order = 0x0c;
constexpr int32_t transport_order = 0x0d;
constexpr int32_t move_order = 0x0e;
constexpr int32_t own_order = 0x0f;
constexpr int32_t build_order = 0x10;
constexpr int32_t hostile_order = 0x11;
constexpr int32_t allied_order = 0x12;
constexpr int32_t allowed = 1;
constexpr int32_t refused_search = 0;
constexpr int32_t load_arg_plain = 0;
constexpr int32_t load_arg_fallback = 1;

constexpr uint32_t alive_bit = 0x01000000u;
constexpr uint32_t held_bit = 0x1000u;
constexpr uint32_t finished_bit = 0x20u;
constexpr uint32_t airbase_bit = 0x04000000u;
constexpr uint32_t weapon1_bit = 0x20u;
constexpr uint32_t guard_bit = 0x40u;
constexpr uint32_t patrol_bit = 0x80u;
constexpr uint32_t move_bit = 0x100u;
constexpr uint32_t transport_bit = 0x200u;
constexpr uint32_t reclaim_bit = 0x800u;
constexpr uint32_t resurrect_bit = 0x1000u;
constexpr uint32_t dgun_bit = 0x4000u;
constexpr uint32_t animate_bit = 0x20000000u;
constexpr uint32_t fly_bit = 0x800u;
constexpr uint32_t stone_bit = 2u;
constexpr uint32_t freeze_bit = 4u;
constexpr uint32_t dropped_bit = 0x20u;
constexpr uint32_t to_air_bit = 0x4000u;
constexpr uint32_t no_air_bit = 0x8000u;
constexpr uint32_t blocking_bit = 0x20u;
constexpr uint32_t frozen_bit = 0x20000u;
constexpr uint32_t feature_mark_bit = 0x2000u;
constexpr uint32_t search_flag_first = 8u;
constexpr uint32_t search_flag_second = 0x10u;
constexpr uint32_t occupy_mask = 3u;
constexpr uint32_t occupy_air = 2u;

constexpr uint32_t high_shift = 16u;
constexpr uint32_t tile_shift = 5u;
constexpr uint32_t height_shift = 1u;
constexpr uint32_t type_shift = 5u;
constexpr uint32_t type_mask = 0x1fu;
constexpr uint32_t seat_shift_mask = 31u;
constexpr uint32_t slot_mask = 0xffu;
constexpr uint32_t weapon_slot_count = 3u;
constexpr uint32_t special_slot = 2u;
constexpr uint16_t empty_feature = 0xffffu;
constexpr uint16_t high_feature = 0xfffau;
constexpr uint16_t link_feature = 0xfffeu;
constexpr float finished_build = 0.f;

struct Decision {
    int32_t value{};
    bool again{};
};

using FeatureMark = int32_t (*)(
    const oa::kingdoms::sim::map::MapPlot*,
    const KingdomsGame&,
    const KingdomsFeature*,
    const FeatureAnimGate*
) noexcept;

[[noreturn]] void missing(const char* name) noexcept {
    not_implemented(name);
}

/// Ends the program for a state the game cannot be in.
[[noreturn]] void impossible(const char* what) noexcept {
    std::fprintf(stderr, "impossible state: %s\n", what);
    std::fflush(stderr);
    std::abort();
}

template <typename Fn>
Fn* need(Fn* fn, const char* name) noexcept {
    if (fn == nullptr)
        missing(name);
    return fn;
}

Decision stop(int32_t value) noexcept {
    return Decision{value, false};
}

Decision repeat() noexcept {
    return Decision{0, true};
}

int32_t as_one(int32_t value) noexcept {
    if (value != 0)
        return allowed;
    return refused_search;
}

bool has_bit(uint32_t flags, uint32_t bit) noexcept {
    return (flags & bit) != 0;
}

bool build_finished(float value) noexcept {
    return !(value < finished_build) && !(value > finished_build);
}

const KingdomsUnitDef*
definition_of(const KingdomsUnit& unit, const OrderCommandWorld& world) noexcept {
    if (unit.def == 0 || unit.def >= world.tables.definition_count)
        impossible("unit definition");
    return &world.tables.definitions[unit.def];
}

const KingdomsPlayer* player_of(const KingdomsUnit& unit, const OrderCommandWorld& world) noexcept {
    if (unit.seat == 0 || world.players == nullptr || unit.seat >= world.player_count)
        impossible("unit seat");
    return &world.players[unit.seat];
}

const KingdomsUnit* unit_at(uint32_t ref, const OrderCommandWorld& world) noexcept {
    if (ref >= world.tables.unit_count)
        impossible("carrier");
    return &world.tables.units[ref];
}

const KingdomsWeapon*
weapon_at(const KingdomsUnit& unit, uint32_t slot, const OrderCommandWorld& world) noexcept {
    if (slot >= weapon_slot_count)
        impossible("weapon slot");
    const uint32_t ref = unit.weapons[slot].weapon;
    if (ref == 0 || world.weapons == nullptr || ref >= world.weapon_count)
        impossible("weapon");
    return &world.weapons[ref];
}

uint8_t behavior_byte(
    uint8_t (*fn)(const KingdomsWeapon&), const char* name, const KingdomsWeapon& weapon
) noexcept {
    if (weapon.behavior == 0)
        impossible("weapon behavior");
    return need(fn, name)(weapon);
}

int32_t high_half(int32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(fixed) >> high_shift);
}

/// Whether the seat of `unit` has the tile under `point` in sight. The
/// grid holds one word for each tile, `los_pitch` words to a row, and the
/// seat's bit is the match's periodic seat.
bool sight_visible(
    const KingdomsUnit& unit,
    const OrderPoint& point,
    const KingdomsGame& game,
    const OrderCommandWorld& world
) noexcept {
    const KingdomsPlayer* seat = player_of(unit, world);
    const int32_t tile_x = high_half(point.x) >> tile_shift;
    const int32_t tile_z =
        (high_half(point.z) - (high_half(point.y) >> height_shift)) >> tile_shift;
    if (static_cast<uint32_t>(tile_x) >= seat->los_pitch)
        return false;
    if (static_cast<uint32_t>(tile_z) >= seat->los_rows)
        return false;
    const uint32_t index =
        seat->los_pitch * static_cast<uint32_t>(tile_z) + static_cast<uint32_t>(tile_x);
    if (world.sight_words == nullptr || index >= world.sight_word_count)
        impossible("sight grid");
    const uint32_t bit = 1u << (game.periodic_seat & seat_shift_mask);
    return (bit & world.sight_words[index]) != 0;
}

const oa::kingdoms::sim::map::MapPlot* plot_under(
    const OrderPoint& point, const KingdomsGame& game, const OrderCommandWorld& world
) noexcept {
    return oa::kingdoms::sim::map::map_plot_cell_at_world(game, world.plots, point);
}

bool feature_matches(
    const OrderPoint& point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    FeatureMark mark
) noexcept {
    const oa::kingdoms::sim::map::MapPlot* cell = plot_under(point, game, world);
    return mark(cell, game, world.feature_defs, world.feature_animations) != 0;
}

bool sight_matches(
    const KingdomsUnit& unit,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    FeatureMark mark
) noexcept {
    if (point == nullptr)
        impossible("command point");
    if (!sight_visible(unit, *point, game, world))
        return false;
    return feature_matches(*point, game, world, mark);
}

bool type_blocked(
    const KingdomsUnitDef& definition, uint16_t type_index, const OrderCommandHooks& hooks
) noexcept {
    if (definition.no_target == 0)
        impossible("no-target table");
    const std::span<const uint32_t> words =
        need(hooks.no_target_words, "no-target words")(definition.no_target);
    const uint32_t type = type_index;
    const uint32_t word = type >> type_shift;
    const uint32_t bit = 1u << (type & type_mask);
    if (word >= words.size())
        impossible("no-target table");
    return (words[word] & bit) != 0;
}

int32_t feature_def_result(
    uint16_t type, const KingdomsGame& game, const OrderCommandWorld& world, bool check_count
) noexcept {
    if (check_count && game.feature_def_count <= static_cast<int32_t>(static_cast<uint32_t>(type)))
        return attack_no;
    if (world.feature_defs == nullptr || type >= world.feature_def_limit)
        impossible("feature definition");
    const uint32_t flags = world.feature_defs[type].flags;
    if (!has_bit(flags, blocking_bit))
        return attack_no;
    if (!has_bit(flags, frozen_bit))
        return attack_no;
    return attack_ok;
}

/// The plot that starts the feature `cell` continues: back by `back_z` rows
/// and `back_x` plots.
const oa::kingdoms::sim::map::MapPlot* linked_feature(
    const oa::kingdoms::sim::map::MapPlot* cell,
    const KingdomsGame& game,
    const OrderCommandWorld& world
) noexcept {
    const uint32_t steps =
        static_cast<uint32_t>(cell->back_z) * static_cast<uint32_t>(game.map_tiles_x) +
        static_cast<uint32_t>(cell->back_x);
    if (steps > static_cast<uint32_t>(cell - world.plots.data()))
        impossible("linked feature");
    return cell - steps;
}

int32_t feature_attack(
    const oa::kingdoms::sim::map::MapPlot* cell,
    const KingdomsGame& game,
    const OrderCommandWorld& world
) noexcept {
    if (cell == nullptr)
        return attack_no;
    const uint16_t type = cell->feature;
    if (type == empty_feature)
        return attack_no;
    if (type < high_feature)
        return feature_def_result(type, game, world, true);
    if (type != link_feature)
        return attack_no;
    const oa::kingdoms::sim::map::MapPlot* other = linked_feature(cell, game, world);
    if (other->feature >= high_feature)
        return attack_no;
    return feature_def_result(other->feature, game, world, false);
}

bool own_finished_unit(
    const KingdomsUnit* live, const KingdomsGame& game, const OrderCommandWorld& world
) noexcept {
    if (live == nullptr)
        return false;
    if (live->seat_byte != game.local_seat)
        return false;
    if (!has_bit(live->flags, alive_bit) || has_bit(live->flags, held_bit) ||
        !has_bit(live->flags, finished_bit))
        return false;
    if (!build_finished(live->build_remaining))
        return false;
    if (live->occupy_follow != 0)
        return false;
    if (live->carrier == 0)
        return true;
    const KingdomsUnit* carrier = unit_at(live->carrier, world);
    return has_bit(carrier->flags, airbase_bit);
}

/// Whether `unit` can lift `live` or carry on building it.
bool can_repair_or_continue(
    const KingdomsUnit& unit,
    const KingdomsUnit& live,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    const KingdomsUnitDef& definition = *definition_of(unit, world);
    const KingdomsPlayer& seat = *player_of(unit, world);
    const KingdomsUnitDef* target_definition = definition_of(live, world);
    const KingdomsPlayer* target_seat = player_of(live, world);
    if (carrier_may_lift(
            unit, definition, seat, &live, target_definition, target_seat, game.sea_level
        ) != 0)
        return true;
    std::span<const int16_t> build_ids;
    if ((definition.capability_flags & OA_KINGDOMS_CAP_BUILDER_LIMITED) != 0)
        build_ids = need(hooks.build_ids, "build ids")(definition.build_list_b);
    return unfinished_build_target(unit, definition, seat, &live, target_seat, build_ids) != 0;
}

/// Whether `unit` can load `live`.
bool can_load_unit(
    const KingdomsUnit& unit,
    const KingdomsUnit& live,
    const KingdomsGame& game,
    const OrderCommandWorld& world
) noexcept {
    return transport_can_load(
               unit,
               *definition_of(unit, world),
               *player_of(unit, world),
               &live,
               definition_of(live, world),
               player_of(live, world),
               std::span<const KingdomsUnit>(world.tables.units, world.tables.unit_count),
               std::span<const KingdomsUnitDef>(
                   world.tables.definitions, world.tables.definition_count
               ),
               game.sea_level
           ) != 0;
}

int32_t moving_target_attack(
    const KingdomsUnit& target,
    const KingdomsUnitDef& definition,
    const KingdomsWeapon& weapon,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    const int32_t accepted = need(hooks.weapon_accepts, "weapon accepts target")(weapon, target);
    if (accepted <= 0)
        return attack_no;
    if (type_blocked(definition, target.type_index, hooks))
        return attack_no;
    const KingdomsUnitDef* target_def = definition_of(target, world);
    if (behavior_byte(hooks.behavior_stone, "weapon behavior stone", weapon) != 0 &&
        has_bit(target_def->special_flags, stone_bit))
        return attack_no;
    if (behavior_byte(hooks.behavior_freeze, "weapon behavior freeze", weapon) != 0 &&
        has_bit(target_def->special_flags, freeze_bit))
        return attack_no;
    const uint32_t occupy = target.flags & occupy_mask;
    if (occupy != occupy_air) {
        if (has_bit(weapon.flags, to_air_bit))
            return attack_no;
        return attack_ok;
    }
    if (has_bit(weapon.flags, no_air_bit))
        return attack_no;
    return attack_ok;
}

int32_t still_target_attack(
    const KingdomsUnit& unit,
    const KingdomsUnit& target,
    const KingdomsUnitDef& definition,
    const KingdomsWeapon& weapon,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    const KingdomsUnitDef* target_def = definition_of(target, world);
    if (behavior_byte(hooks.behavior_stone, "weapon behavior stone", weapon) != 0 &&
        has_bit(target_def->special_flags, stone_bit))
        return attack_no;
    if (behavior_byte(hooks.behavior_freeze, "weapon behavior freeze", weapon) != 0 &&
        has_bit(target_def->special_flags, freeze_bit))
        return attack_no;
    if (type_blocked(definition, target.type_index, hooks))
        return attack_no;
    const uint32_t selected = need(hooks.selected_weapon, "selected weapon")(unit);
    if (need(hooks.reach_target, "reach target")(unit, target, selected) != 0)
        return attack_no;
    const uint32_t again = need(hooks.selected_weapon, "selected weapon")(unit);
    if (need(hooks.reach_target_last, "reach target last")(unit, target, again) != 0)
        return attack_ok;
    return attack_no;
}

int32_t still_point_attack(
    const KingdomsUnit& unit,
    const OrderPoint* point,
    const KingdomsWeapon& weapon,
    const OrderCommandHooks& hooks
) noexcept {
    const uint32_t selected = need(hooks.selected_weapon, "selected weapon")(unit);
    if (need(hooks.reach_point, "reach point")(unit, point, selected) == 0)
        return attack_no;
    if (has_bit(weapon.flags, to_air_bit))
        return attack_no;
    const uint32_t again = need(hooks.selected_weapon, "selected weapon")(unit);
    if (need(hooks.reach_point_again, "reach point again")(unit, point, again) != 0)
        return attack_no;
    return attack_ok;
}

int32_t resolve_attack(
    const KingdomsUnit& unit,
    const KingdomsUnit* live,
    const OrderPoint* point,
    bool hostile,
    const KingdomsUnitDef& definition,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    if (!has_bit(definition.capability_flags, weapon1_bit))
        return refused;
    const uint32_t selected = need(hooks.selected_weapon, "selected weapon")(unit);
    const KingdomsWeapon* weapon = weapon_at(unit, selected & slot_mask, world);
    if (has_bit(weapon->flags, dropped_bit))
        return dropped_attack;
    if (live == nullptr && point == nullptr)
        return attack_ok;
    if (unit.motion == 0) {
        if (live == nullptr)
            return still_point_attack(unit, point, *weapon, hooks);
        if (!hostile)
            return attack_no;
        return still_target_attack(unit, *live, definition, *weapon, world, hooks);
    }
    if (hostile || behavior_byte(hooks.behavior_ground, "weapon behavior ground", *weapon) == 0) {
        if (live == nullptr)
            return attack_ok;
        if (!hostile)
            return attack_no;
        return moving_target_attack(*live, definition, *weapon, world, hooks);
    }
    if (point == nullptr)
        return attack_no;
    return feature_attack(plot_under(*point, game, world), game, world);
}

Decision resolve_plain(
    const KingdomsUnit& unit,
    const KingdomsUnit* live,
    const OrderPoint* point,
    bool allied,
    bool hostile,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    if (live == nullptr && point == nullptr)
        return stop(refused);
    const KingdomsUnitDef& definition = *definition_of(unit, world);
    if (world.plain_command_byte == 0) {
        if (own_finished_unit(live, game, world))
            return stop(own_order);
        if (hostile)
            return stop(hostile_order);
        if (allied)
            return stop(allied_order);
        if (has_bit(definition.capability_flags, resurrect_bit) &&
            sight_matches(unit, point, game, world, feature_flight_mark))
            return stop(allied_order);
        if (has_bit(definition.capability_flags, animate_bit) &&
            sight_matches(unit, point, game, world, feature_wide_mark))
            return stop(allied_order);
        if (!has_bit(definition.capability_flags, reclaim_bit))
            return stop(refused);
        if (!sight_matches(unit, point, game, world, feature_low_byte_mark))
            return stop(refused);
        return stop(allied_order);
    }
    if (has_bit(definition.capability_flags, weapon1_bit) && hostile)
        return repeat();
    if (allied && live != nullptr && can_repair_or_continue(unit, *live, game, world, hooks))
        return stop(repair_or_continue_order);
    if (own_finished_unit(live, game, world))
        return stop(own_order);
    if (has_bit(definition.capability_flags, resurrect_bit) &&
        sight_matches(unit, point, game, world, feature_flight_mark))
        return stop(resurrect_order);
    if (has_bit(definition.capability_flags, animate_bit) &&
        sight_matches(unit, point, game, world, feature_wide_mark))
        return stop(resurrect_order);
    if (has_bit(definition.capability_flags, reclaim_bit) &&
        sight_matches(unit, point, game, world, feature_low_byte_mark))
        return stop(reclaim_order);
    if ((definition.capability_flags & move_bit) != 0)
        return stop(move_order);
    return stop(refused);
}

Decision resolve_once(
    uint32_t command,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    if (!has_bit(unit.flags, alive_bit) || has_bit(unit.flags, held_bit))
        return stop(refused);
    if (target == nullptr && point == nullptr &&
        order_command_allowed_without_target(command, game, world, hooks) == refused_search)
        return stop(refused);

    bool allied = false;
    bool hostile = false;
    bool feature_marked = false;
    const KingdomsUnit* live = target;
    if (live != nullptr) {
        if (!has_bit(live->flags, alive_bit) || has_bit(live->flags, held_bit)) {
            live = nullptr;
        } else {
            const KingdomsPlayer* actor_seat = player_of(unit, world);
            const KingdomsPlayer* target_seat = player_of(*live, world);
            if (target_seat->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
                impossible("unit seat");
            if (actor_seat->allied[target_seat->index] == 0 || actor_seat->units_live == 0 ||
                target_seat->units_live == 0)
                hostile = true;
            else
                allied = true;
            if (point != nullptr) {
                const oa::kingdoms::sim::map::MapPlot* cell = plot_under(*point, game, world);
                if (cell != nullptr && has_bit(cell->marks, feature_mark_bit))
                    feature_marked = true;
            }
        }
    }

    const uint32_t index = command - 1u;
    if (index > command_span)
        return stop(refused);

    const auto definition = [&]() -> const KingdomsUnitDef& { return *definition_of(unit, world); };
    switch (command) {
    case command_attack:
        return resolve_plain(unit, live, point, allied, hostile, game, world, hooks);
    case command_move:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition().capability_flags, move_bit))
            return stop(refused);
        if (has_bit(definition().capability_flags, resurrect_bit) &&
            sight_matches(unit, point, game, world, feature_flight_mark))
            return stop(resurrect_order);
        if (has_bit(definition().capability_flags, animate_bit) &&
            sight_matches(unit, point, game, world, feature_wide_mark))
            return stop(resurrect_order);
        if (live != nullptr && unit.motion != 0 && !feature_marked) {
            if (allied && can_repair_or_continue(unit, *live, game, world, hooks))
                return stop(repair_or_continue_order);
            if (can_load_unit(unit, *live, game, world) &&
                selection_is_single_transport(game, world.tables, load_arg_fallback) != 0)
                return stop(load_order);
            if (has_bit(definition().capability_flags, guard_bit) && allied)
                return stop(guard_order);
        }
        return stop(move_order);
    case command_weapon:
        return stop(resolve_attack(unit, live, point, hostile, definition(), game, world, hooks));
    case command_dgun:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition().capability_flags, dgun_bit))
            return stop(refused);
        {
            const KingdomsWeapon* weapon = weapon_at(unit, special_slot, world);
            const float cost = need(hooks.special_mana_cost, "special weapon mana")(*weapon, unit);
            if (cost > unit.mana_current)
                return stop(attack_no);
            return stop(attack_ok);
        }
    case command_transport:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (has_bit(definition().capability_flags, transport_bit))
            return stop(transport_order);
        return stop(refused);
    case command_load:
        if (live == nullptr) {
            if (point == nullptr)
                return stop(load_order);
            return stop(refused);
        }
        if (!can_load_unit(unit, *live, game, world))
            return stop(refused);
        if (selection_is_single_transport(game, world.tables, load_arg_plain) == 0)
            return stop(refused);
        return stop(load_order);
    case command_guard:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition().capability_flags, guard_bit))
            return stop(refused);
        if (!allied)
            return stop(refused);
        if (!has_bit(definition().trait_flags, fly_bit) && live != nullptr &&
            has_bit(definition_of(*live, world)->trait_flags, fly_bit))
            return stop(refused);
        return stop(guard_order);
    case command_repair:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!allied || live == nullptr)
            return stop(refused);
        if (!can_repair_or_continue(unit, *live, game, world, hooks))
            return stop(refused);
        return stop(repair_or_continue_order);
    case command_patrol:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (has_bit(definition().capability_flags, patrol_bit))
            return stop(patrol_order);
        return stop(refused);
    case command_reclaim:
        if (live == nullptr && point == nullptr)
            return stop(reclaim_order);
        if (!has_bit(definition().capability_flags, reclaim_bit))
            return stop(refused);
        if (!sight_matches(unit, point, game, world, feature_low_byte_mark))
            return stop(refused);
        return stop(reclaim_order);
    case command_build:
        if ((live != nullptr || point != nullptr) && definition().build_list_b != 0 &&
            unit.motion != 0)
            return stop(build_order);
        return stop(refused);
    default:
        return stop(refused);
    }
}

} // namespace

int32_t order_command_allowed_without_target(
    uint32_t command,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks&
) noexcept {
    const uint32_t which = (command & command_mask) - 1u;
    if (which > small_span)
        return refused_search;
    switch (which + 1u) {
    case command_attack:
        if (world.plain_command_byte != 0)
            return refused_search;
        if ((game.command_flags & search_flag_first) == 0 ||
            (game.command_flags & search_flag_second) == 0)
            return refused_search;
        if (selection_has_weapon(game, world.tables) != 0)
            return allowed;
        if (selection_has_reclaim_or_animate(game, world.tables) != 0)
            return allowed;
        return as_one(selection_is_single_transport(game, world.tables, load_arg_fallback));
    case command_weapon:
        return as_one(selection_has_weapon(game, world.tables));
    case command_load:
        return as_one(selection_is_single_transport(game, world.tables, load_arg_plain));
    case command_reclaim:
        return as_one(selection_has_reclaim_or_animate(game, world.tables));
    default:
        return refused_search;
    }
}

int32_t sim_resolve_order_command(
    uint32_t command,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks
) noexcept {
    uint32_t chosen = command & command_mask;
    for (;;) {
        const Decision decision = resolve_once(chosen, unit, target, point, game, world, hooks);
        if (!decision.again)
            return decision.value;
        chosen = command_weapon;
    }
}

} // namespace oa::kingdoms::sim::orders
