// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Resolving a command into an order.

#include "oa/kingdoms/sim/orders.hpp"

#include <cstdint>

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
constexpr int32_t repair_order = 6;
constexpr int32_t resurrect_order = 0x0a;
constexpr int32_t reclaim_order = 0x0b;
constexpr int32_t load_order = 0x0c;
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
constexpr uint32_t drag_bit = 8u;
constexpr uint32_t right_button_bit = 0x10u;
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
constexpr uint32_t byte_mask = 0xffu;
constexpr uint32_t high_keep = 0xffffff00u;
constexpr uint32_t all_ones = 0xffffffffu;
constexpr uint32_t result_add = 0x13u;
constexpr uint32_t patrol_and = 0xf4u;
constexpr uint32_t transport_and = 0xfau;
constexpr uint32_t move_and = 0xfbu;
constexpr uint32_t reach_again_and = 2u;
constexpr uint32_t reach_again_add = 1u;
constexpr uint32_t reach_last_and = 0xfeu;
constexpr uint32_t reach_last_add = 3u;
constexpr uint32_t feature_stride = 14u;
constexpr uint16_t empty_feature = 0xffffu;
constexpr uint16_t high_feature = 0xfffau;
constexpr uint16_t link_feature = 0xfffeu;
constexpr float finished_build = 0.f;

struct Decision {
    int32_t value{};
    bool again{};
};

[[noreturn]] void missing(const char* name) noexcept {
    not_implemented(name);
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

int32_t masked_result(uint32_t flags, uint32_t bit, uint32_t low_and) noexcept {
    const uint32_t wide = (flags & bit) != 0 ? all_ones : 0u;
    const uint32_t low = (wide & byte_mask) & low_and;
    const uint32_t high = wide & high_keep;
    return static_cast<int32_t>((high | low) + result_add);
}

int32_t reach_again_result(int32_t answer) noexcept {
    const uint32_t wide = answer != 0 ? all_ones : 0u;
    return static_cast<int32_t>((wide & reach_again_and) + reach_again_add);
}

int32_t reach_last_result(int32_t answer) noexcept {
    const uint32_t wide = answer != 0 ? all_ones : 0u;
    const uint32_t low = (wide & byte_mask) & reach_last_and;
    const uint32_t high = wide & high_keep;
    return static_cast<int32_t>((high | low) + reach_last_add);
}

bool has_bit(uint32_t flags, uint32_t bit) noexcept {
    return (flags & bit) != 0;
}

uint32_t carried_occupy(const KingdomsUnit& unit) noexcept {
    return unit.occupy_follow;
}

bool build_finished(float value) noexcept {
    return !(value < finished_build) && !(value > finished_build);
}

const KingdomsUnitDef*
definition_of(const KingdomsUnit& unit, const OrderCommandWorld& world) noexcept {
    if (unit.def == 0 || world.definitions == nullptr || unit.def >= world.definition_count)
        missing("unit definition");
    return &world.definitions[unit.def];
}

const KingdomsPlayer* player_of(const KingdomsUnit& unit, const OrderCommandWorld& world) noexcept {
    if (unit.seat == 0 || world.players == nullptr || unit.seat >= world.player_count)
        missing("unit seat");
    return &world.players[unit.seat];
}

const KingdomsUnit* unit_at(uint32_t ref, const OrderCommandWorld& world) noexcept {
    if (ref == 0 || world.units == nullptr || ref >= world.unit_count)
        missing("carrier");
    return &world.units[ref];
}

const KingdomsWeapon*
weapon_at(const KingdomsUnit& unit, uint32_t slot, const OrderCommandWorld& world) noexcept {
    if (slot >= weapon_slot_count)
        missing("weapon slot");
    const uint32_t ref = unit.weapons[slot].weapon;
    if (ref == 0 || world.weapons == nullptr || ref >= world.weapon_count)
        missing("weapon");
    return &world.weapons[ref];
}

uint8_t behavior_byte(
    uint8_t (*fn)(const KingdomsWeapon&), const char* name, const KingdomsWeapon& weapon
) noexcept {
    if (weapon.behavior == 0)
        missing("weapon behavior");
    return need(fn, name)(weapon);
}

int32_t high_half(int32_t fixed) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(fixed) >> high_shift);
}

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
        missing("sight grid");
    const uint32_t bit = 1u << (game.periodic_seat & seat_shift_mask);
    return (bit & world.sight_words[index]) != 0;
}

bool feature_matches(
    const OrderPoint& point,
    const OrderCommandHooks& hooks,
    uint8_t (*fn)(const oa::kingdoms::sim::map::MapPlot*),
    const char* name
) noexcept {
    const oa::kingdoms::sim::map::MapPlot* cell =
        need(hooks.feature_under, "feature under point")(point);
    return need(fn, name)(cell) != 0;
}

bool sight_matches(
    const KingdomsUnit& unit,
    const OrderPoint* point,
    const KingdomsGame& game,
    const OrderCommandWorld& world,
    const OrderCommandHooks& hooks,
    uint8_t (*fn)(const oa::kingdoms::sim::map::MapPlot*),
    const char* name
) noexcept {
    if (point == nullptr)
        missing("command point");
    if (!sight_visible(unit, *point, game, world))
        return false;
    return feature_matches(*point, hooks, fn, name);
}

bool type_blocked(
    const KingdomsUnitDef& definition, uint16_t type_index, const OrderCommandWorld& world
) noexcept {
    if (definition.no_target == 0)
        missing("no-target table");
    const uint32_t type = type_index;
    const uint32_t word = type >> type_shift;
    const uint32_t bit = 1u << (type & type_mask);
    if (world.type_bits == nullptr || word >= world.type_bit_words)
        missing("no-target table");
    return (world.type_bits[word] & bit) != 0;
}

int32_t feature_def_result(
    uint16_t type, const KingdomsGame& game, const OrderCommandWorld& world, bool check_count
) noexcept {
    if (check_count && game.feature_def_count <= static_cast<int32_t>(static_cast<uint32_t>(type)))
        return attack_no;
    if (world.feature_defs == nullptr || type >= world.feature_def_limit)
        missing("feature definition");
    const uint32_t flags = world.feature_defs[type].flags;
    if (!has_bit(flags, blocking_bit))
        return attack_no;
    if (!has_bit(flags, frozen_bit))
        return attack_no;
    return attack_ok;
}

const oa::kingdoms::sim::map::MapPlot* linked_feature(
    const oa::kingdoms::sim::map::MapPlot* cell,
    const KingdomsGame& game,
    const OrderCommandWorld& world
) noexcept {
    const uint32_t steps =
        static_cast<uint32_t>(cell->back_z) * static_cast<uint32_t>(game.map_tiles_x) +
        static_cast<uint32_t>(cell->back_x);
    const uint32_t back = steps * feature_stride;
    if (world.features == nullptr)
        missing("linked feature");
    const auto* begin = reinterpret_cast<const char*>(world.features);
    const auto* end = begin + static_cast<std::ptrdiff_t>(world.feature_count) *
                                  static_cast<std::ptrdiff_t>(feature_stride);
    const auto* raw = reinterpret_cast<const char*>(cell);
    if (raw < begin || raw >= end || static_cast<uint32_t>(raw - begin) < back)
        missing("linked feature");
    return reinterpret_cast<const oa::kingdoms::sim::map::MapPlot*>(raw - back);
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
    if (carried_occupy(*live) != 0)
        return false;
    if (live->carrier == 0)
        return true;
    const KingdomsUnit* carrier = unit_at(live->carrier, world);
    return has_bit(carrier->flags, airbase_bit);
}

bool can_repair_or_reclaim(
    const KingdomsUnit& unit, const KingdomsUnit& target, const OrderCommandHooks& hooks
) noexcept {
    if (need(hooks.can_repair, "unit can repair")(unit, target) != 0)
        return true;
    return need(hooks.can_reclaim_unit, "unit can reclaim")(unit, target) != 0;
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
    if (type_blocked(definition, target.type_index, world))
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
    if (type_blocked(definition, target.type_index, world))
        return attack_no;
    const uint32_t selected = need(hooks.selected_weapon, "selected weapon")(unit);
    if (need(hooks.reach_target, "reach target")(unit, target, selected) != 0)
        return attack_no;
    const uint32_t again = need(hooks.selected_weapon, "selected weapon")(unit);
    return reach_last_result(
        need(hooks.reach_target_last, "reach target last")(unit, target, again)
    );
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
    return reach_again_result(
        need(hooks.reach_point_again, "reach point again")(unit, point, again)
    );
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
    const oa::kingdoms::sim::map::MapPlot* cell =
        need(hooks.feature_under, "feature under point")(*point);
    return feature_attack(cell, game, world);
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
    if (world.plain_stays_move == 0) {
        if (own_finished_unit(live, game, world))
            return stop(own_order);
        if (hostile)
            return stop(hostile_order);
        if (allied)
            return stop(allied_order);
        if (has_bit(definition.capability_flags, resurrect_bit) &&
            sight_matches(
                unit, point, game, world, hooks, hooks.feature_resurrectable, "feature resurrect"
            ))
            return stop(allied_order);
        if (has_bit(definition.capability_flags, animate_bit) &&
            sight_matches(
                unit, point, game, world, hooks, hooks.feature_animatable, "feature animate"
            ))
            return stop(allied_order);
        if (!has_bit(definition.capability_flags, reclaim_bit))
            return stop(refused);
        if (!sight_matches(
                unit, point, game, world, hooks, hooks.feature_reclaimable, "feature reclaim"
            ))
            return stop(refused);
        return stop(allied_order);
    }
    if (has_bit(definition.capability_flags, weapon1_bit) && hostile)
        return repeat();
    if (allied && live != nullptr && can_repair_or_reclaim(unit, *live, hooks))
        return stop(repair_order);
    if (own_finished_unit(live, game, world))
        return stop(own_order);
    if (has_bit(definition.capability_flags, resurrect_bit) &&
        sight_matches(
            unit, point, game, world, hooks, hooks.feature_resurrectable, "feature resurrect"
        ))
        return stop(resurrect_order);
    if (has_bit(definition.capability_flags, animate_bit) &&
        sight_matches(unit, point, game, world, hooks, hooks.feature_animatable, "feature animate"))
        return stop(resurrect_order);
    if (has_bit(definition.capability_flags, reclaim_bit) &&
        sight_matches(
            unit, point, game, world, hooks, hooks.feature_reclaimable, "feature reclaim"
        ))
        return stop(reclaim_order);
    return stop(masked_result(definition.capability_flags, move_bit, move_and));
}

Decision resolve_once(
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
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
    KingdomsUnit* live = target;
    if (live != nullptr) {
        if (!has_bit(live->flags, alive_bit) || has_bit(live->flags, held_bit)) {
            live = nullptr;
        } else {
            const KingdomsPlayer* actor_seat = player_of(unit, world);
            const KingdomsPlayer* target_seat = player_of(*live, world);
            if (target_seat->index >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
                missing("unit seat");
            if (actor_seat->allied[target_seat->index] == 0 || actor_seat->units_live == 0 ||
                target_seat->units_live == 0)
                hostile = true;
            else
                allied = true;
            if (point != nullptr) {
                const oa::kingdoms::sim::map::MapPlot* cell =
                    need(hooks.feature_under, "feature under point")(*point);
                if (cell != nullptr && has_bit(cell->marks, feature_mark_bit))
                    feature_marked = true;
            }
        }
    }

    const uint32_t index = command - 1u;
    if (index > command_span)
        return stop(refused);

    switch (command) {
    case command_attack:
        return resolve_plain(unit, live, point, allied, hostile, game, world, hooks);
    case command_move:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition_of(unit, world)->capability_flags, move_bit))
            return stop(refused);
        if (has_bit(definition_of(unit, world)->capability_flags, resurrect_bit) &&
            sight_matches(
                unit, point, game, world, hooks, hooks.feature_resurrectable, "feature resurrect"
            ))
            return stop(resurrect_order);
        if (has_bit(definition_of(unit, world)->capability_flags, animate_bit) &&
            sight_matches(
                unit, point, game, world, hooks, hooks.feature_animatable, "feature animate"
            ))
            return stop(resurrect_order);
        if (live != nullptr && unit.motion != 0 && !feature_marked) {
            if (allied && can_repair_or_reclaim(unit, *live, hooks))
                return stop(repair_order);
            if (need(hooks.can_load, "unit can load")(unit, *live) != 0 &&
                need(hooks.plain_load_unit, "plain load unit")(load_arg_fallback) != 0)
                return stop(load_order);
            if (has_bit(definition_of(unit, world)->capability_flags, guard_bit) && allied)
                return stop(guard_order);
        }
        return stop(move_order);
    case command_weapon:
        return stop(resolve_attack(
            unit, live, point, hostile, *definition_of(unit, world), game, world, hooks
        ));
    case command_dgun:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition_of(unit, world)->capability_flags, dgun_bit))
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
        return stop(masked_result(
            definition_of(unit, world)->capability_flags, transport_bit, transport_and
        ));
    case command_load:
        if (live == nullptr) {
            if (point == nullptr)
                return stop(load_order);
            return stop(refused);
        }
        if (need(hooks.can_load, "unit can load")(unit, *live) == 0)
            return stop(refused);
        if (need(hooks.plain_load_unit, "plain load unit")(load_arg_plain) == 0)
            return stop(refused);
        return stop(load_order);
    case command_guard:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!has_bit(definition_of(unit, world)->capability_flags, guard_bit))
            return stop(refused);
        if (!allied)
            return stop(refused);
        if (!has_bit(definition_of(unit, world)->trait_flags, fly_bit) && live != nullptr &&
            has_bit(definition_of(*live, world)->trait_flags, fly_bit))
            return stop(refused);
        return stop(guard_order);
    case command_repair:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        if (!allied || live == nullptr)
            return stop(refused);
        if (!can_repair_or_reclaim(unit, *live, hooks))
            return stop(refused);
        return stop(repair_order);
    case command_patrol:
        if (live == nullptr && point == nullptr)
            return stop(refused);
        return stop(
            masked_result(definition_of(unit, world)->capability_flags, patrol_bit, patrol_and)
        );
    case command_reclaim:
        if (live == nullptr && point == nullptr)
            return stop(reclaim_order);
        if (!has_bit(definition_of(unit, world)->capability_flags, reclaim_bit))
            return stop(refused);
        if (!sight_matches(
                unit, point, game, world, hooks, hooks.feature_reclaimable, "feature reclaim"
            ))
            return stop(refused);
        return stop(reclaim_order);
    case command_build:
        if ((live != nullptr || point != nullptr) &&
            definition_of(unit, world)->build_list_b != 0 && unit.motion != 0)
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
    const OrderCommandHooks& hooks
) noexcept {
    const uint32_t which = (command & command_mask) - 1u;
    if (which > small_span)
        return refused_search;
    switch (which + 1u) {
    case command_attack:
        if (world.plain_stays_move != 0)
            return refused_search;
        if (!has_bit(game.command_flags, drag_bit) ||
            !has_bit(game.command_flags, right_button_bit))
            return refused_search;
        if (need(hooks.plain_attack_unit, "plain attack unit")() != 0)
            return allowed;
        if (need(hooks.plain_reclaim_unit, "plain reclaim unit")() != 0)
            return allowed;
        return as_one(need(hooks.plain_load_unit, "plain load unit")(load_arg_fallback));
    case command_weapon:
        return as_one(need(hooks.plain_attack_unit, "plain attack unit")());
    case command_load:
        return as_one(need(hooks.plain_load_unit, "plain load unit")(load_arg_plain));
    case command_reclaim:
        return as_one(need(hooks.plain_reclaim_unit, "plain reclaim unit")());
    default:
        return refused_search;
    }
}

int32_t sim_resolve_order_command(
    uint32_t command,
    KingdomsUnit& unit,
    KingdomsUnit* target,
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
