// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The five shades of ui.health-bar-colours, which each game paints in its own
// colours.
#pragma once

#include <cstdint>

namespace oa::present::drawing {

/// How hurt a unit is, in fifths of its full health.
enum class HealthShade : uint8_t {
    failing, ///< under 20 percent
    poor,    ///< 20 percent up to 40
    middle,  ///< 40 percent up to 60
    good,    ///< 60 percent up to 80
    high,    ///< 80 percent and above
};

/// Picks the shade of a five-colour health bar.
///
/// @param health the health left, 0 or more
/// @param full the full health in the same measure, above 0; both games keep
///     health within 16 bits
/// @return the shade of the whole percentage left, rounded down
[[nodiscard]] constexpr HealthShade health_shade(uint32_t health, uint32_t full) noexcept {
    constexpr uint32_t whole = 100, band = 20;
    const uint32_t shade = health * whole / full / band;
    constexpr auto highest = static_cast<uint32_t>(HealthShade::high);
    return static_cast<HealthShade>(shade < highest ? shade : highest);
}

} // namespace oa::present::drawing
