// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How strongly Kingdoms' explosions flash at each Explosion flash level.
#pragma once

#include "oa/present/scene/frame.hpp"
#include "oa/ui/engine_settings.hpp"

namespace oa::kingdoms::app {

/// Returns how a level draws the flashes, which mix white into the picture.
///
/// @param chosen the level to draw; Off draws no flash, so its strength is not read
/// @return the game's own white at Full, half as much at Reduced
[[nodiscard]] constexpr oa::present::scene::FlashStrength
flash_strength_of(oa::ui::engine_settings::ExplosionFlash chosen) noexcept {
    return chosen == oa::ui::engine_settings::ExplosionFlash::reduced
               ? oa::present::scene::FlashStrength::white_reduced
               : oa::present::scene::FlashStrength::white;
}

} // namespace oa::kingdoms::app
