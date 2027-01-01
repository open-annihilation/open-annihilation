// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card of the build picture under the pointer: the unit's name, what it
// costs, what it is for and how long the selected builder takes. This module breaks the texts into lines and finds the card's
// place; each game gives the facts and draws the card.
#pragma once

#include "oa/ui/display_layout.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::ui::build_card {

using Rect = oa::ui::display_layout::Rect;
using Point = oa::ui::display_layout::Point;

/// Pixels between the card's edge and its texts.
inline constexpr int32_t padding = 5;
/// Pixels between two figures on one line.
inline constexpr int32_t figure_gap = 12;
/// Pixels between a figure's label and its amount.
inline constexpr int32_t label_gap = 5;
/// Rows the rule between the description and the figures takes, the clear
/// rows over and under it included.
inline constexpr int32_t rule_rows = 7;

/// What a text of the card is, for its colour.
enum class TextRole : uint8_t {
    name,        ///< the unit's name
    description, ///< what the unit is for
    label,       ///< the name of a figure
    first_cost,  ///< the first cost's amount: metal, or mana
    second_cost, ///< the second cost's amount: energy
    time,        ///< the build time
};

/// One cost of the unit.
struct Cost {
    std::string_view label{}; ///< the resource's name
    int32_t amount{};         ///< whole units
};

/// What the card says. Every text is in the encoding the caller's font reads;
/// a line never breaks inside a UTF-8 character.
struct Facts {
    std::string_view name{};        ///< the unit's name
    std::string_view description{}; ///< what the unit is for; empty shows no line
    std::span<const Cost> costs{};  ///< one or two costs
    std::string_view time_label{};  ///< the name of the build time
    /// Seconds the selected builder takes; 0 shows no build time.
    int32_t build_seconds{};
};

/// How the caller's font measures.
struct Metrics {
    void* context{}; ///< passed to `width`
    /// Returns a text's width in pixels.
    int32_t (*width)(void* context, std::string_view text){};
    int32_t line_height{}; ///< pixels from one line's top to the next's
};

/// One text of a card.
struct Text {
    int32_t x{};      ///< left edge, from the card's
    int32_t y{};      ///< top, from the card's
    TextRole role{};  ///< what it is
    std::string text; ///< the text
};

/// A card laid out.
struct Card {
    int32_t width{};         ///< pixels
    int32_t height{};        ///< pixels
    int32_t rule{};          ///< the row of the rule over the figures
    std::vector<Text> texts; ///< every text, top to bottom
};

/// Writes a build time as minutes and seconds.
///
/// @param seconds the time; below 0 counts as 0
/// @return "0:07", "12:30"
[[nodiscard]] std::string time_text(int32_t seconds);

/// Lays a card out.
///
/// The card is as wide as its widest line and no wider than `widest`. The
/// costs stand on one line while they fit, and each goes to a line of its own
/// where they do not.
///
/// @param facts what it says
/// @param metrics the font's measures; without `width` the card is empty
/// @param widest the card's greatest width in pixels
/// @return the card
[[nodiscard]] Card lay_out(const Facts& facts, const Metrics& metrics, int32_t widest);

/// Which side of the picture the card tries first.
enum class Side : uint8_t {
    right, ///< right of the pictures, its top on the picture's top
    above, ///< above the pictures, its left edge on the picture's left edge
};

/// Finds a card's place.
///
/// The card stands beside the whole panel of pictures where it has room there,
/// else beside the one picture: on the side asked for first, then on the
/// opposite side, then on the other two. It is moved along that side to stay
/// inside the area.
///
/// @param area where the card may stand
/// @param panel the panel that holds the pictures
/// @param picture the picture under the pointer
/// @param width the card's width
/// @param height the card's height
/// @param gap clear pixels between the card and what it stands beside
/// @param first the side tried first
/// @return the card's corner; nothing where it would cover the picture or
///     leave the area on every side
[[nodiscard]] std::optional<Point> place(
    const Rect& area,
    const Rect& panel,
    const Rect& picture,
    int32_t width,
    int32_t height,
    int32_t gap,
    Side first
);

} // namespace oa::ui::build_card
