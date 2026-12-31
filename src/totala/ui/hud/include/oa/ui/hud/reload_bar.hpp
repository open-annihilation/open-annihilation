// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reload bar under a unit's health bar (ui.reload-bars): how far the
// weapon that a mod marks (weapons.reload-bar) has reloaded.

#pragma once

#include "oa/ui/hud/health_bar.hpp"

#include "oa/core/world.h"
#include "oa/data/match_rules.hpp"

#include <cstdint>

namespace oa::ui::hud {

/// Game.ui_colors slot of the bar just after a shot. Each sixth of the reload,
/// or 15 percent, takes the slot before it, down to kReloadBarBrightest.
inline constexpr int32_t kReloadBarDarkest = 144;
/// Game.ui_colors slot of the bar from 90 percent on.
inline constexpr int32_t kReloadBarBrightest = 138;

/// Lays out the reload bar of a unit whose health bar is centred on (x, y).
///
/// The bar has the health bar's size and touches it from below. It is full
/// while the weapon is ready and fills over the weapon's reload time after a
/// shot. Of several marked weapons the one with the longest reload time is
/// shown, the first of equals. A weapon that is stockpiled has none, and
/// neither has a unit under construction or without health.
///
/// @param world World holding the unit's weapons and the UI colours.
/// @param unit The unit.
/// @param rules The weapons' data keys.
/// @param x Centre column of the health bar in screen pixels.
/// @param y Centre row of the health bar in screen pixels.
/// @param[out] bar Rectangles and colours; written only on success. The fill
///        is empty (its right edge left of its left one) while less than a
///        pixel of it shows.
/// @param size The health bar's size.
/// @return false when the unit shows no reload bar.
[[nodiscard]] bool unit_reload_bar(
    const World& world,
    const Unit& unit,
    const data::match_rules::MatchRulesView& rules,
    int32_t x,
    int32_t y,
    HealthBar& bar,
    const HealthBarSize& size = {}
) noexcept;

} // namespace oa::ui::hud
