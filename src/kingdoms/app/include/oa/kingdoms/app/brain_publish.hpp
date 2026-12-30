// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a Kingdoms brain is allowed to read: map size, the build menu, weapon
// range, and the units in that seat's own sight. The match calls these.
#pragma once

#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/core/combat.h"

#include "oa/sim/brains/seat.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace oa::kingdoms::app {

/// A whole mana cost. A non-positive value is zero. A value past the largest
/// whole count the brain field holds is that largest count.
[[nodiscard]] inline int32_t published_whole_cost(float value) {
    if (!(value > 0.0f))
        return 0;
    const float capped = std::min(value, static_cast<float>(INT32_MAX));
    return static_cast<int32_t>(capped);
}

/// One weapon's range. A missing record, a zero reference and a non-positive
/// range are zero. Index zero of `weapons` is unused.
[[nodiscard]] inline int32_t
one_weapon_range(const KingdomsWeapon* weapons, int weapon_count, oa_ref32 ref) {
    if (weapons == nullptr || weapon_count < 1 || ref == 0)
        return 0;
    if (ref >= static_cast<oa_ref32>(weapon_count))
        return 0;
    const int32_t range = weapons[ref].range;
    return range < 1 ? 0 : range;
}

/// The longest of the definition's three weapons.
[[nodiscard]] inline int32_t
longest_weapon_range(const KingdomsWeapon* weapons, int weapon_count, const KingdomsUnitDef& def) {
    int32_t best = 0;
    const oa_ref32 refs[3] = {def.weapon_1, def.weapon_2, def.weapon_3};
    for (const oa_ref32 ref : refs)
        best = std::max(best, one_weapon_range(weapons, weapon_count, ref));
    return best;
}

/// A view of the match's name, bounded by the field and the first NUL.
[[nodiscard]] inline std::string_view packed_unit_text(const char* text, int bytes) {
    if (text == nullptr || bytes < 1)
        return {};
    int count = 0;
    while (count < bytes && text[count] != '\0')
        ++count;
    return {text, static_cast<std::size_t>(count)};
}

/// The shared unit record a Kingdoms definition publishes.
[[nodiscard]] inline oa::sim::brains::PublishedType
published_definition(const KingdomsUnitDef& def, const KingdomsWeapon* weapons, int weapon_count) {
    oa::sim::brains::PublishedType made;
    made.unit_name = packed_unit_text(def.unitname, static_cast<int>(sizeof def.unitname));
    made.display_name = packed_unit_text(def.name, static_cast<int>(sizeof def.name));
    made.bm_code = static_cast<int8_t>(def.bmcode);
    made.builder = (def.capability_flags & OA_KINGDOMS_CAP_BUILDER) != 0 ||
                   (def.trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
    made.can_move = (def.capability_flags & OA_KINGDOMS_CAP_CAN_MOVE) != 0 || def.bmcode == 1;
    made.can_attack = (def.capability_flags & OA_KINGDOMS_CAP_WEAPON1) != 0 ||
                      (def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) != 0;
    made.can_fly = (def.trait_flags & OA_KINGDOMS_TRAIT_CAN_FLY) != 0;
    made.commander = (def.capability_flags & OA_KINGDOMS_CAP_COMMANDER) != 0;
    made.min_water_depth = def.min_water_depth;
    made.footprint_x = def.footprint_x;
    made.footprint_z = def.footprint_z;
    made.build_cost_metal = published_whole_cost(def.build_cost);
    made.build_time = published_whole_cost(def.build_time);
    made.metal_make = def.mogrium_income;
    made.max_velocity_fixed = def.max_velocity;
    made.weapon_range = longest_weapon_range(weapons, weapon_count, def);
    return made;
}

/// Fills `definitions` and `menu_runs` from the match's unit definitions.
/// Returns how many definitions were published.
inline int publish_types(
    std::vector<oa::sim::brains::PublishedType>& definitions,
    std::vector<uint16_t>& menu_runs,
    const KingdomsUnitDef* defs,
    const KingdomsWeapon* weapons,
    std::span<const uint16_t> products,
    int def_count,
    int weapon_count
) {
    definitions.clear();
    menu_runs.clear();
    if (defs == nullptr || def_count < 1)
        return 0;
    definitions.reserve(static_cast<std::size_t>(def_count));
    for (int index = 0; index < def_count; ++index)
        definitions.push_back(published_definition(defs[index], weapons, weapon_count));
    for (int type = 0; type < def_count; ++type) {
        const KingdomsUnitDef def = defs[type];
        std::span<const uint16_t> menu{};
        if (def.build_list_a > 0 && def.build_list_b > 0 && !products.empty()) {
            const std::size_t first = static_cast<std::size_t>(def.build_list_b - 1u);
            if (first < products.size() &&
                static_cast<std::size_t>(def.build_list_a) <= products.size() - first)
                menu = products.subspan(first, def.build_list_a);
        }
        const std::size_t length = menu.size() > 0xffffu ? std::size_t{0xffff} : menu.size();
        menu_runs.push_back(static_cast<uint16_t>(length));
        for (std::size_t index = 0; index < length; ++index)
            menu_runs.push_back(menu[index]);
    }
    return def_count;
}

/// The enemies `player` sees. `Match` is the brain match. A null match, a
/// player past the last seat, and a slot the sight callback rejects are left out.
template <typename Match>
[[nodiscard]] oa::sim::brains::SeenUnits publish_sightings(Match* match, uint8_t player) {
    if (match == nullptr || player >= OA_KINGDOMS_PLAYER_COUNT)
        return {};
    std::vector<uint16_t>& slots = match->seen_slots[player];
    slots.clear();
    if (match->sees_unit != nullptr && match->units != nullptr && match->unit_count != 0) {
        for (int index = 0; index < match->unit_count; ++index) {
            const KingdomsUnit unit = match->units[index];
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0 || unit.seat_byte == player)
                continue;
            if (!match->sees_unit(match->sees_context, player, static_cast<uint16_t>(index)))
                continue;
            slots.push_back(static_cast<uint16_t>(index));
        }
    }
    return {
        slots.empty() ? nullptr : slots.data(),
        static_cast<uint32_t>(slots.size()),
        match->game ? match->game->sim_tick : 0u,
        true
    };
}

/// Copies the sight callback and the weapon table onto `brains`.
inline void bind_brain_sight(
    BrainMatchSources& brains,
    bool (*sees_unit)(void* context, uint8_t viewer, uint16_t slot),
    void* sees_context,
    const KingdomsWeapon* weapons,
    int weapon_count
) {
    brains.sees_unit = sees_unit;
    brains.sees_context = sees_context;
    brains.weapons = weapons;
    brains.weapon_count = weapon_count;
}

/// Copies the map and the menu runs onto a tool seat.
inline void bind_seat_view(
    oa::sim::brains::SeatHooks& hooks,
    int32_t cells_x,
    int32_t cells_z,
    int32_t world_x,
    int32_t world_z,
    const uint16_t* runs,
    uint32_t length
) {
    hooks.map = {
        cells_x, cells_z, world_x, world_z, cells_x > 0 || cells_z > 0 || world_x > 0 || world_z > 0
    };
    hooks.menu = {runs, length};
}

/// Copies sight, weapons and the map from `sources` onto `match`.
template <typename Match>
inline void copy_match_view(Match& match, const BrainMatchSources& sources) {
    match.sees_unit = sources.sees_unit;
    match.sees_context = sources.sees_context;
    match.weapons = sources.weapons;
    match.weapon_count = sources.weapon_count;
    if (sources.game != nullptr) {
        match.map_cells_x = sources.game->map_tiles_x;
        match.map_cells_z = sources.game->map_tiles_y;
        match.map_world_x = sources.game->map_pixels_x;
        match.map_world_z = sources.game->map_pixels_y;
    }
}

} // namespace oa::kingdoms::app
