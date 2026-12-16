// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mission strings, starting placements and condition lifetime.
#include "oa/kingdoms/sim/scenario/mission_units.hpp"

#include "oa/kingdoms/sim/scenario.hpp"

#include <utility>

namespace oa::kingdoms::sim::scenario::mission_units {
namespace {

/// Stops when the match has not supplied a required service.
template <typename T>
T require(T service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Resolves a mission string reference in the owner's table.
const char* text(std::span<const char* const> names, oa_ref32 ref) {
    if (ref >= names.size())
        not_implemented("mission unit strings");
    return names[ref];
}

/// Reads the definition assigned to a live unit by placement.
const KingdomsUnitDef& definition(const core::units::UnitEnv& env, const KingdomsUnit& unit) {
    if (!env.defs || std::cmp_greater_equal(unit.def, env.def_count))
        not_implemented("mission unit definition");
    return env.defs[unit.def];
}

/// Applies the mission's initial attributes to one newly placed unit.
void set_attributes(
    KingdomsUnit& unit, const KingdomsUnitDef& def, const orders::MissionPlacement& data
) {
    constexpr uint8_t immunity = 0x80;
    constexpr uint32_t unit_immunity = 0x2000u;
    constexpr uint32_t full_health = 100;
    constexpr float percent = 0.01f;
    unit.flags = (unit.flags & ~unit_immunity) | ((data.flags & immunity) ? unit_immunity : 0u);
    const uint32_t product = def.max_damage * static_cast<uint32_t>(data.health_percent);
    unit.health = static_cast<int16_t>(product / full_health);
    const double mana = static_cast<double>(unit.mana_max) * data.mana_percent * percent;
    const float scaled = static_cast<float>(mana);
    unit.mana_current = scaled;
    if (scaled > unit.mana_max)
        unit.mana_current = unit.mana_max;
    unit.kill_count = static_cast<uint16_t>(data.kills);
    unit.heading = static_cast<uint16_t>(data.angle);
}

} // namespace

const char* sim_mission_string(const mission_state::Mission& mission, int32_t slot) {
    const char* value = mission.strings[slot];
    return *value ? value : nullptr;
}

void sim_spawn_mission_units(
    const mission_state::Mission& mission,
    std::span<orders::MissionPlacement> rows,
    std::span<const char* const> names,
    std::span<KingdomsUnit*> scratch,
    const map_script::MapScriptHooks& script,
    std::string_view* missing_service
) {
    constexpr uint8_t first_playing = 1;
    constexpr uint8_t last_playing = 3;
    const auto count = static_cast<int32_t>(mission.unit_count);
    if (mission.unit_count > rows.size() || mission.unit_count > scratch.size())
        not_implemented("mission unit list");
    for (int32_t i = 0; i < count; ++i) {
        scratch[i] = nullptr;
        auto& row = rows[i];
        const auto* type = require(script.find_def, "find unit definition")(
            script.context, text(names, row.unit_name)
        );
        if (!type)
            continue;
        const auto seat = static_cast<uint8_t>(row.player - 1);
        if (seat >= OA_KINGDOMS_PLAYER_COUNT)
            continue;
        auto& env = *require(script.units, "mission units");
        const auto& player = require(env.game, "mission game")->players[seat];
        if (!player.occupied || player.status < first_playing || player.status > last_playing ||
            player.index == OA_KINGDOMS_PLAYER_COUNT)
            continue;

        int32_t x = row.position.x;
        int32_t y = row.position.y;
        int32_t z = row.position.z;
        map::map_snap_immobile_to_cell(*type, x, y, z, *require(script.heights, "cell heights"));
        row.position = {x, y, z};
        auto* unit = core::units::sim_place_unit(env, seat, type->id, x, y, z, 1, 1, 0, 0, 1);
        if (unit) {
            set_attributes(*unit, definition(env, *unit), row);
            scratch[i] = unit;
        }
    }

    const orders::PlacedUnits placed{
        rows.first(mission.unit_count), scratch.first(mission.unit_count), names, count
    };
    for (int32_t i = 0; i < count; ++i) {
        const auto initial_mission = rows[i].initial_mission;
        auto* unit = scratch[i];
        if (!initial_mission || !unit)
            continue;
        if (!script.order_text && missing_service) {
            *missing_service = "sim_parse_order_text";
            return;
        }
        const auto& def = definition(*script.units, *unit);
        std::span<const int16_t> build_ids{};
        if (static_cast<int32_t>(def.build_list_a) > 0) {
            if (def.id >= script.build_lists.size() ||
                script.build_lists[def.id].size() < def.build_list_a)
                not_implemented("mission build list");
            build_ids = script.build_lists[def.id].first(def.build_list_a);
        }
        orders::sim_parse_order_text(
            *require(script.order_text, "order text"),
            *unit,
            def,
            build_ids,
            text(names, initial_mission),
            placed,
            script.mission_scale
        );
    }
}

void sim_free_end_lists(const mission_end::EndLists& lists, mission_state::FreeBlocks& free) {
    const auto release = [&](oa_ref32 block) {
        if (!block)
            return;
        if (free.count >= free.slots.size())
            not_implemented("mission free blocks");
        free.slots[free.count++] = block;
    };
    for (int32_t i = 0; i < lists.victory_count; ++i)
        release(lists.victory[i]);
    for (int32_t i = 0; i < lists.defeat_count; ++i)
        release(lists.defeat[i]);
}

} // namespace oa::kingdoms::sim::scenario::mission_units
