// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/projectiles_shared/area_blast.hpp"

#include <optional>

namespace oa::sim::projectiles_shared {

/// What a moved shot met in the cell below it.
enum class ContactKind : uint8_t {
    none,    ///< keeps flying
    off_map, ///< no cell under the shot
    unit,    ///< a ground or air unit of the cell
    feature, ///< the cell's feature, below its top
    ground,  ///< the cell's low height
    bounce,  ///< the ground, with the vertical speed reflected at a quarter
    water,   ///< below sea level
};

/// Determines when to stop a shot and how to reflect it.
struct CellRules {
    bool include_surface{}; ///< Count equality at the feature top and the ground.
    bool stop_at_intercept{};
    bool truncate_bounce{}; ///< Round the falling speed toward zero before negating.
};

/// Holds the inclusive vertical bounds of an enemy air unit in 16.16 units.
struct AirBand {
    int32_t bottom{};
    int32_t top{};
};

/// Tests the distance to a linked shot using the high word of each square.
/// @param position shot position in 16.16 units
/// @param target linked shot position in 16.16 units
/// @param radius weapon radius in whole units
/// @return whether the shot is strictly inside the radius
[[nodiscard]] inline bool within_radius(Vector position, Vector target, uint32_t radius) noexcept {
    const int32_t distance = base::game_math::squared_magnitude_high(
        wrapped_difference(position[0], target[0]),
        wrapped_difference(position[1], target[1]),
        wrapped_difference(position[2], target[2])
    );
    return distance < static_cast<int32_t>(radius * radius);
}

/// Tests one moved shot against its linked shot and the cell below it.
/// The access supplies the game's ground test, air bounds and feature memory.
/// @param[in,out] access shot, weapon and map records
/// @param plot cell below the shot, null off the map
/// @param rules contact and rounding rules
/// @param[out] intercepted whether the linked shot was in reach
/// @return the map contact, independent of the linked shot
template <class Access, class Plot>
[[nodiscard]] ContactKind
probe_cell(Access& access, const Plot* plot, CellRules rules, bool& intercepted) {
    intercepted = false;
    if (plot == nullptr)
        return ContactKind::off_map;
    access.clear_hit();
    if (const auto target = access.linked_position()) {
        intercepted = within_radius(access.position(), *target, access.radius());
        if (intercepted && rules.stop_at_intercept)
            return ContactKind::none;
    }
    access.sample(static_cast<int16_t>((plot->high_height + plot->low_height) / 2));
    if (plot->ground_unit != 0 && access.hits_ground_unit(plot->ground_unit)) {
        access.hit(plot->ground_unit);
        return ContactKind::unit;
    }
    if (plot->air_unit != 0) {
        const auto band = access.air_band(plot->air_unit);
        const int32_t y = access.position()[1];
        if (band && band->bottom <= y && y <= band->top) {
            access.hit(plot->air_unit);
            return ContactKind::unit;
        }
    }
    if (access.units_only())
        return ContactKind::none;
    const int32_t height = access.position()[1] >> whole_shift;
    const auto touches = [&](int32_t top) {
        return rules.include_surface ? height <= top : height < top;
    };
    const auto feature = access.feature_height(*plot);
    if (feature && touches(plot->low_height + *feature) && access.enter_feature())
        return ContactKind::feature;
    if (touches(plot->low_height)) {
        if (!access.bounces())
            return ContactKind::ground;
        const int32_t speed = access.vertical_speed();
        access.reflect(-(rules.truncate_bounce ? speed / 4 : speed >> 2));
        return ContactKind::bounce;
    }
    if (!access.water_weapon() && height < access.sea_level() && !access.ignore_water())
        return ContactKind::water;
    return ContactKind::none;
}

} // namespace oa::sim::projectiles_shared
