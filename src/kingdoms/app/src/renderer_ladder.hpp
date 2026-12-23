// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How close the card's picture of a battle must lie to Software's. The
// game's device mixes 5 bits a channel and cuts what is left over, the card
// mixes 8, so a pixel may differ by what its own mixes can lose and by no
// more. This is the only copy of that rule.
#pragma once

#include "oa/kingdoms/present/scene/blend_map.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace oa::kingdoms::app {

/// The battlefield two pictures share, and the panels over it.
struct LadderField {
    int32_t width{};    ///< the battlefield's width, from the left edge
    int32_t height{};   ///< the battlefield's height, from the top edge
    int32_t camera_x{}; ///< the map pixel at its left edge
    int32_t camera_y{}; ///< the map pixel at its top edge
    /// The packed desktop: a sample other than 0 lies over the battlefield.
    std::span<const uint16_t> desktop{};
};

/// The pixels of a card's picture that lie outside the rule.
struct LadderCounts {
    std::size_t opaque{};  ///< pixels nothing was mixed on, or a panel's, that differ
    std::size_t blended{}; ///< pixels further off than their mixes allow
    std::size_t mesh{};    ///< pixels at a model further off than their mixes and two levels
    std::size_t seams{};   ///< of the first two, the ones where two squares of ground meet
    std::size_t field{};   ///< pixels of the battlefield
    std::string first{};   ///< the first pixel that breaks the rule, for the report

    /// Tells whether the picture is Software's: no pixel but a model's lies
    /// outside the rule, and those are no more than half a hundredth of the
    /// battlefield.
    [[nodiscard]] bool within() const noexcept;
};

/// Returns the most one channel may differ on a pixel.
///
/// @param pixel what was mixed on it
/// @param red the channel is red, whose lowest bit the device loses on the
///     first pixel of each pair of a fading shroud tile
/// @return the levels, of 255; none for more mixes than the rule covers
[[nodiscard]] std::optional<int32_t>
blend_bound(const present::scene::BlendMap::Pixel& pixel, bool red) noexcept;

/// Compares a card's picture with Software's of the same recorded frame.
///
/// @param software Software's picture, opaque XRGB
/// @param card the card's, as large
/// @param map what was mixed on each pixel
/// @param field the battlefield and the panels
/// @return the pixels outside the rule
[[nodiscard]] LadderCounts compare_renderers(
    std::span<const uint32_t> software,
    std::span<const uint32_t> card,
    const present::scene::BlendMap& map,
    const LadderField& field
);

/// Writes the card's line of the renderer ladder and its counts. Throws
/// std::runtime_error, naming the first pixel, when the picture is not within
/// the rule.
///
/// @param report where the lines go
/// @param counts the comparison
void report_ladder(std::ostream& report, const LadderCounts& counts);

/// Writes the ladder's line of a renderer whose picture must be Software's.
/// Throws std::runtime_error when a pixel differs.
///
/// @param report where the line goes
/// @param renderer the renderer's name
/// @param software Software's picture
/// @param other the renderer's
void report_same(
    std::ostream& report,
    std::string_view renderer,
    std::span<const uint32_t> software,
    std::span<const uint32_t> other
);

} // namespace oa::kingdoms::app
