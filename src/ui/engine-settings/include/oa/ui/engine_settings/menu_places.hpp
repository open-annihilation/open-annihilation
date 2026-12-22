// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where Open Annihilation's buttons sit on either game's main menu, in
// points of its 640x480 picture: the Library and Settings buttons as a pair
// at the right, and the game switch at the left.
#pragma once

#include "oa/ui/frontend_renderer/menu_buttons.hpp"
#include "oa/ui/kit/looks.hpp"

namespace oa::ui::engine_settings {

/// The places of a main menu's three OA buttons.
struct MenuPlaces {
    oa::ui::kit::Rect library{};     ///< the Library button
    oa::ui::kit::Rect settings{};    ///< the Settings button, to its right
    oa::ui::kit::Rect game_switch{}; ///< the button that starts the other game
};

/// Places the buttons in the picture's bottom corners, or in the top corner
/// of the same side where something else has the bottom one.
///
/// @param right_taken the pair would cover the menu's own buttons or an overlay
/// @param left_taken the game switch would
/// @return the three squares
[[nodiscard]] constexpr MenuPlaces menu_places(bool right_taken, bool left_taken) noexcept {
    namespace renderer = oa::ui::frontend_renderer;
    using renderer::MenuCorner;
    const auto right = renderer::menu_pair_places(
        renderer::menu_group_corner(MenuCorner::bottom_right, right_taken)
    );
    const auto left = renderer::menu_pair_places(
        renderer::menu_group_corner(MenuCorner::bottom_left, left_taken)
    );
    return {right.library, right.settings, left.library};
}

} // namespace oa::ui::engine_settings
