// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/frontend_renderer/artless.hpp"
#include "oa/ui/kit/menu_buttons.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::ui::frontend_renderer {

using kit::artless::MenuCorner;
using kit::artless::MenuPairPlaces;
using kit::artless::menu_button_gap;
using kit::artless::menu_button_inset;
using kit::artless::menu_button_side;
using kit::artless::menu_corner_left;
using kit::artless::menu_corner_top;
using kit::artless::menu_group_corner;
using kit::artless::menu_pair_places;
using kit::artless::menu_pair_width;
using kit::artless::menu_picture_height;
using kit::artless::menu_picture_width;

/// Reads a corner's name: top-left, top-right, bottom-left or bottom-right.
///
/// @param name the name, compared exactly
/// @return the corner, or nullopt for any other text
[[nodiscard]] constexpr std::optional<MenuCorner>
menu_corner_named(std::string_view name) noexcept {
    if (name == "top-left")
        return MenuCorner::top_left;
    if (name == "top-right")
        return MenuCorner::top_right;
    if (name == "bottom-left")
        return MenuCorner::bottom_left;
    if (name == "bottom-right")
        return MenuCorner::bottom_right;
    return std::nullopt;
}

} // namespace oa::ui::frontend_renderer
