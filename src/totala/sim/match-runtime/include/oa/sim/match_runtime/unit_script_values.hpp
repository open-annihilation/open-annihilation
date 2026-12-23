// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's unit record, flag masks and mounted script extensions,
// passed into the shared unit-script calls. The shared code holds none of these.
#pragma once

#include "oa/core/player.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/enhanced_mode.hpp"
#include "oa/data/match_rules.hpp"
#include "oa/sim/unit_script.hpp"

#include <bit>
#include <cstdint>

namespace oa::sim::match_runtime {

/// Where a Total Annihilation unit keeps the values a script reads and writes.
[[nodiscard]] inline unit_script::UnitValueFields<Unit, uint16_t, FixedVec3>
ta_unit_fields() noexcept {
    unit_script::UnitValueFields<Unit, uint16_t, FixedVec3> fields;
    fields.flags = &Unit::flags;
    fields.live_mask = OA_UNIT_FLAG_LIVE;
    fields.move_order_mask = OA_UNIT_FLAG_MOVE_ORDER_MASK;
    fields.move_order_shift = OA_UNIT_FLAG_MOVE_ORDER_SHIFT;
    fields.fire_order_mask = OA_UNIT_FLAG_FIRE_ORDER_MASK;
    fields.fire_order_shift = OA_UNIT_FLAG_FIRE_ORDER_SHIFT;
    fields.activity = &Unit::state_flags;
    fields.script_bits = &Unit::build_flags;
    fields.changed = &Unit::events;
    fields.changed_bit = static_cast<uint16_t>(0x0004);
    fields.health = &Unit::health;
    fields.build_remaining = &Unit::build_remaining;
    fields.heading = &Unit::heading;
    fields.position = &Unit::position;
    return fields;
}

/// Where a Total Annihilation unit definition keeps health and height.
[[nodiscard]] inline unit_script::UnitDefFields<UnitDef> ta_def_fields() noexcept {
    return {&UnitDef::max_damage, &UnitDef::model_height, false};
}

/// The first unit carried by a unit, or null.
inline const Unit* ta_first_carried(const World* world, const Unit* unit) noexcept {
    return world_unit(world, unit->attach_first_child);
}

/// The next unit in a carrier's chain, or null.
inline const Unit* ta_next_carried(const World* world, const Unit* unit) noexcept {
    return world_unit(world, unit->attach_next);
}

/// The unit carrying a unit, or null.
inline const Unit* ta_carrier(const World* world, const Unit* unit) noexcept {
    return world_unit(world, unit->attach_parent);
}

/// A unit's id.
[[nodiscard]] inline uint32_t ta_unit_id(const Unit* unit) noexcept {
    return unit->id;
}

/// The highest unit id a mounted max-id extension reports.
[[nodiscard]] inline uint32_t ta_highest_unit_id(const World* world, bool enhanced) noexcept {
    if (enhanced)
        return world->unit_slot_count != 0 ? world->unit_slot_count - 1U : 0U;
    const uint32_t limit = world->game.max_units_setting != 0 ? world->game.max_units_setting
                                                              : world->game.units_per_player;
    return limit * OA_PLAYER_COUNT;
}

/// The player record of an owner index, or null at or past the player count.
[[nodiscard]] inline const Player*
ta_owner_player(const World* world, uint32_t owner_index) noexcept {
    return owner_index < OA_PLAYER_COUNT ? &world->game.players[owner_index] : nullptr;
}

/// The unit an extension's id argument names.
[[nodiscard]] inline const Unit*
ta_extension_unit(const World* world, uint32_t argument, bool safe, bool enhanced) noexcept {
    const uint32_t slot = argument & 0xffffU;
    if (safe)
        return unit_script::unit_script_live_unit(world, slot, &Unit::flags, OA_UNIT_FLAG_LIVE);
    return slot <= ta_highest_unit_id(world, enhanced) ? world_unit_at(world, slot) : nullptr;
}

/// Reads one mounted extension. Nothing mounted reads 0.
[[nodiscard]] inline int32_t ta_extension_value(
    const World* world,
    const Unit* unit,
    data::match_rules::ScriptExtension extension,
    uint32_t argument,
    bool safe,
    bool enhanced
) noexcept {
    uint32_t value = 0;
    switch (extension) {
    case data::match_rules::ScriptExtension::none:
        break;
    case data::match_rules::ScriptExtension::unit_kills_x100:
        value = static_cast<uint32_t>(unit->veteran_level) * 100U;
        break;
    case data::match_rules::ScriptExtension::unit_min_id:
        value = 1;
        break;
    case data::match_rules::ScriptExtension::unit_max_id:
        value = ta_highest_unit_id(world, enhanced);
        break;
    case data::match_rules::ScriptExtension::unit_my_id:
        value = unit->id;
        break;
    case data::match_rules::ScriptExtension::unit_owner_of:
        if (const Unit* target = ta_extension_unit(world, argument, safe, enhanced))
            value = target->owner_index;
        break;
    case data::match_rules::ScriptExtension::unit_build_percent_left_of:
        if (const Unit* target = unit_script::unit_script_at_record_size(
                world, argument, safe, &Unit::flags, OA_UNIT_FLAG_LIVE
            ))
            value = unit_script::build_percent_of(target->build_remaining);
        break;
    case data::match_rules::ScriptExtension::unit_allied_with: {
        const Unit* target = ta_extension_unit(world, argument, safe, enhanced);
        const Player* caller_owner = ta_owner_player(world, unit->owner_index);
        if (target != nullptr && caller_owner != nullptr && target->owner_index < OA_PLAYER_COUNT)
            value = caller_owner->alliance[target->owner_index] != 0 ? 1U : 0U;
        break;
    }
    case data::match_rules::ScriptExtension::unit_is_local:
        if (const Unit* target = ta_extension_unit(world, argument, safe, enhanced))
            if (const Player* owner = ta_owner_player(world, target->owner_index))
                value = owner->status == OA_PLAYER_STATUS_LOCAL ||
                                owner->status == OA_PLAYER_STATUS_COMPUTER
                            ? 1U
                            : 0U;
        break;
    }
    return std::bit_cast<int32_t>(value);
}

/// A selector outside 1..20. Total Annihilation reads the extension mounted there.
struct ScriptExtras {
    data::match_rules::MatchRulesView rules{};
    data::enhanced_mode::FeatureSet features{};

    /// Returns the mounted extension, or 0 when none is mounted.
    template <class World, class Unit>
    [[nodiscard]] int32_t
    operator()(World* world, const Unit* unit, int32_t selector, int32_t first, int32_t) const {
        if (selector < 0 || selector > 0xffff)
            return 0;
        const auto& mounted = rules.rules().script_get;
        if (mounted.count == 0)
            return 0;
        const bool safe = rules.rules().script_fidelity == data::match_rules::ScriptFidelity::safe;
        const bool enhanced = features.has(data::enhanced_mode::Feature::capacity);
        return ta_extension_value(
            world,
            unit,
            mounted.find(static_cast<uint16_t>(selector)),
            std::bit_cast<uint32_t>(first),
            safe,
            enhanced
        );
    }
};

/// A set selector outside 1..20. Total Annihilation changes nothing for it.
struct ScriptSetNothing {
    /// Ignores a selector the base list does not set.
    template <class World, class Unit>
    void operator()(World*, Unit*, int32_t, int32_t) const noexcept {}
};

/// Reads a script value from a Total Annihilation unit.
template <class Services>
[[nodiscard]] int32_t ta_script_get(
    World* world,
    Unit* unit,
    int32_t selector,
    int32_t first,
    int32_t second,
    const Services& services
) {
    return unit_script::unit_script_get_value(
        world, unit, selector, first, second, services, ta_unit_fields(), ta_def_fields()
    );
}

/// Writes a script value on a Total Annihilation unit.
template <class Services>
void ta_script_set(
    World* world, Unit* unit, int32_t selector, int32_t value, const Services& services
) {
    unit_script::unit_script_set_value(world, unit, selector, value, services, ta_unit_fields());
}

/// Whether a Total Annihilation unit carries a unit id.
[[nodiscard]] inline uint32_t
ta_is_carrying(const World* world, const Unit* unit, uint32_t unit_id) noexcept {
    return unit_script::unit_script_is_carrying(
        world, unit, unit_id, ta_first_carried, ta_next_carried, ta_unit_id
    );
}

/// The id of the unit carrying a Total Annihilation unit.
[[nodiscard]] inline uint32_t ta_carrier_id(const World* world, const Unit* unit) noexcept {
    return unit_script::unit_script_carrier_id(world, unit, ta_carrier, ta_unit_id);
}

} // namespace oa::sim::match_runtime
