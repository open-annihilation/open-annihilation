// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Wide impacts on a map's units and features.
#pragma once

#include "oa/kingdoms/sim/map/terrain.hpp"

namespace oa::kingdoms::sim::features {

/// Walks the clipped impact square in row order. Each cell offers its ground
/// unit, air unit and feature in that order. Marks the firing unit once with
/// the totals for other seats and its own seat.
///
/// @param hooks Bind this function to scatter_wide. The context is the match's
///        combat::ShotEnv. For feature hits its feature_events must point to
///        FeatureEvents for the same map.
/// @param[in,out] shot The impacting shot, also passed to the score function.
/// @param score Optional per-unit scoring function. Null uses combat's normal
///        scatter damage.
void net_send_area_tile_damage(
    const map::ImpactHooks& hooks, KingdomsShot& shot, map::ImpactScore score
);

} // namespace oa::kingdoms::sim::features
