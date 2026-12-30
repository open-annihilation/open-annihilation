// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where Open Annihilation's buttons sit on either game's main menu, in
// points of its 640x480 picture: the Library and Settings buttons, a pair at
// the right.
#pragma once

#include "oa/ui/kit/menu_buttons.hpp"
#include "oa/ui/kit/looks.hpp"

namespace oa::ui::engine_settings {

/// The places of a main menu's two OA buttons.
struct MenuPlaces {
    oa::ui::kit::Rect library{};  ///< the Library button
    oa::ui::kit::Rect settings{}; ///< the Settings button, to its right
};

/// Places the buttons in the picture's bottom right corner, or in its top
/// right one where something else has the bottom one.
///
/// @param taken the pair would cover the menu's own buttons or an overlay
/// @return the two squares
[[nodiscard]] constexpr MenuPlaces menu_places(bool taken) noexcept {
    namespace renderer = oa::ui::kit::artless;
    using renderer::MenuCorner;
    const auto pair =
        renderer::menu_pair_places(renderer::menu_group_corner(MenuCorner::bottom_right, taken));
    return {pair.library, pair.settings};
}

} // namespace oa::ui::engine_settings
