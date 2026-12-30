// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// When a view shows a sight cell in sight, greyed or neither. The planner that
// builds a frame's fog and the stages that draw under it read the one rule.
#pragma once

#include <cstdint>

namespace oa::present::scene {

/// The rules a view's fog is drawn by.
struct FogOptions {
    bool line_of_sight{}; ///< ground out of sight is greyed; see view_greys
    bool mapping{true};   ///< without mapping every cell counts as mapped
    /// Further players, as bits of the sight grid's mapped words, whose
    /// mapped cells show as explored besides the viewer's own: under allied
    /// vision the players who ally the viewer; 0 for the viewer's own alone.
    uint16_t shared_mapped{};
};

/// Tells whether the views grey explored ground out of sight: under the
/// line-of-sight rule, and under permanent line of sight where the views
/// show other players' explored ground (FogOptions::shared_mapped), so
/// that ground only they explored is told from the viewer's own.
///
/// @param options line-of-sight and mapping rules
/// @return true when a view greys explored ground out of sight
[[nodiscard]] constexpr bool view_greys(FogOptions options) noexcept {
    return options.line_of_sight || (options.mapping && options.shared_mapped != 0);
}

/// Tells whether a view shows a sight cell in sight: under the
/// line-of-sight rule where the viewer's count of the stamps seeing it is
/// not zero; under permanent line of sight with other players' ground
/// shown, where the viewer's own mapped bit is set, so that ground only
/// they explored shows out of sight, as ground does under the other rules,
/// and the viewer's own explored ground stays clear; else everywhere.
///
/// @param count the viewer's whole count of the stamps seeing the cell
/// @param mapped the cell's mapped word, a bit for each player
/// @param own_bits the viewer's own bits of the mapped word
/// @param options line-of-sight and mapping rules
/// @return true when the view shows the cell in sight
[[nodiscard]] constexpr bool cell_shown_in_sight(
    uint16_t count, uint16_t mapped, uint16_t own_bits, FogOptions options
) noexcept {
    if (options.line_of_sight)
        return count != 0;
    if (!view_greys(options))
        return true;
    return (mapped & own_bits) != 0;
}

} // namespace oa::present::scene
