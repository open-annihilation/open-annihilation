// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::kingdoms::platform {

/// Applies the per-player unit limit without changing the player's preference.
///
/// @param[in,out] settings match settings receiving the bounded unit count
/// @param value signed maxunits value
inline void
platform_favoriteunitsperplayer_near(KingdomsMatchSettings& settings, int32_t value) noexcept {
    settings.unit_modulus =
        std::clamp<int32_t>(value, OA_KINGDOMS_UNIT_MODULUS_MIN, OA_KINGDOMS_UNIT_MODULUS_MAX);
}

} // namespace oa::kingdoms::platform
