// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a unit occupies at sea, and the code its script hears when that
// changes. The unit, the definition and the map are the caller's: each game
// keeps its own record size and its own placement of every field.
#pragma once

#include <cstdint>

namespace oa::sim::occupy {

/// Low bits of a unit's flags that name the layer it occupies.
inline constexpr uint32_t layer_mask = 3;
/// A unit on the ground, or in the water.
inline constexpr uint32_t ground_layer = 1;
/// A unit in the air.
inline constexpr uint32_t air_layer = 2;
/// A unit this close to the sea, in whole world units, is at the surface.
/// Deeper, and not on its waterline or under its model top, keeps its code.
inline constexpr int32_t surface_depth_limit = -5;
/// No sea band: the unit is not on the ground and not in the air.
inline constexpr int32_t occupy_none = 0;
/// The unit is in the water, less than five world units below the sea.
inline constexpr int32_t occupy_surface = 1;
/// The unit's waterline is at sea level.
inline constexpr int32_t occupy_waterline = 2;
/// The top of the unit's model is below the sea.
inline constexpr int32_t occupy_submerged = 3;
/// The unit is above the sea.
inline constexpr int32_t occupy_above = 4;

/// What a caller chooses about the bands. The codes of the bands themselves
/// are the same for every caller.
struct OccupyPolicy {
    /// When set, a waterline at or below the sea is tested before the surface
    /// band, and it matches any such waterline. When clear, the waterline is
    /// tested after the surface band and matches only a waterline exactly at
    /// sea level. The last test that holds is the one that is kept.
    bool waterline_first{};
    /// When set, an air unit takes the same bands as a ground unit. When
    /// clear, an air unit takes `air_code` and the bands are not read.
    bool air_uses_bands{};
    /// Occupy code of an air unit when `air_uses_bands` is clear.
    int32_t air_code{};
};

/// Tells the caller the occupy code changed, before the new code is stored.
struct ScriptCall {
    void* context{};
    /// Runs with the new code. Null runs nothing, and the code is still stored.
    void (*changed)(void* context, int32_t code){};
};

/// Signed high word of a 16.16 height: the whole world units above the origin.
///
/// @param value a 16.16 height
/// @return the high word, sign-extended
[[nodiscard]] inline int32_t whole_units(int32_t value) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> 16);
}

/// Updates the occupy code a unit's script hears for where it sits in the sea.
///
/// A ground unit above the sea is above. Below the sea the three bands are
/// tested in turn and the last one that holds wins: the surface when the unit
/// is less than five world units down, the waterline, then submerged when the
/// model top is below the sea. When none of them holds, the stored code stays.
/// An air unit either takes those same bands or the caller's air code. Any
/// other layer is none. The script runs only when the code changes, and the
/// new code is stored after that call.
///
/// The three records may be any size, and every field may sit at any offset.
/// `Unit` provides `flags` (the layer word), `altitude` (the unit's 16.16
/// height), `occupy_code` and `store_occupy_code`. `Definition` provides
/// `water_line` (one byte, read as that byte) and `model_height` (the model's
/// 16.16 top). `Map` provides `sea_level` (one byte, whole world units).
///
/// @tparam Unit the caller's unit record
/// @tparam Definition the caller's unit definition
/// @tparam Map the caller's map, for its sea level
/// @param[in,out] unit the unit whose occupy code may change
/// @param definition the unit's definition, for its waterline and model top
/// @param map the map whose sea level the bands are measured against
/// @param policy band order, and whether an air unit takes a code of its own
/// @param script called with the new code when it changes; a null call still
///        stores the code
/// @quirk When no sea band matches, the previous code is kept.
template <class Unit, class Definition, class Map>
void update_sea_occupy(
    Unit& unit,
    const Definition& definition,
    const Map& map,
    const OccupyPolicy& policy,
    const ScriptCall& script
) {
    const auto layer = unit.flags() & layer_mask;
    const auto height = whole_units(unit.altitude());
    const auto sea = static_cast<int32_t>(map.sea_level());
    const auto current = unit.occupy_code();
    auto next = current;
    const bool on_ground = layer == ground_layer;
    const bool in_air = layer == air_layer;
    if (on_ground || (in_air && policy.air_uses_bands)) {
        if (height > sea) {
            next = occupy_above;
        } else {
            const auto waterline = static_cast<int32_t>(definition.water_line());
            if (policy.waterline_first && waterline + height <= sea)
                next = occupy_waterline;
            if (height - sea > surface_depth_limit)
                next = occupy_surface;
            if (!policy.waterline_first && waterline + height == sea)
                next = occupy_waterline;
            if (whole_units(definition.model_height()) + height < sea)
                next = occupy_submerged;
        }
    } else if (in_air) {
        next = policy.air_code;
    } else {
        next = occupy_none;
    }
    if (next == current)
        return;
    if (script.changed != nullptr)
        script.changed(script.context, next);
    unit.store_occupy_code(next);
}

} // namespace oa::sim::occupy
