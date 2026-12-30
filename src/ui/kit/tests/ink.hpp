// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A colour the way the kit's tests read it off a picture: every canvas of
// theirs draws in the olive table, so a token stands for its olive value.
#pragma once

#include "oa/ui/kit/theme.hpp"

#include <cstdint>

namespace oa::test {

/// Red, green and blue of a pixel, or of a colour in the olive table.
struct Ink {
    /// Black.
    constexpr Ink() noexcept = default;

    /// A pixel.
    ///
    /// @param red red, 0 to 255
    /// @param green green, 0 to 255
    /// @param blue blue, 0 to 255
    constexpr Ink(uint8_t red, uint8_t green, uint8_t blue) noexcept : r{red}, g{green}, b{blue} {}

    /// A colour as the olive table has it.
    ///
    /// @param colour the colour
    Ink(const oa::ui::kit::Colour& colour) noexcept : Ink(colour.in(oa::ui::kit::olive_tones)) {}

    /// The colour as the painters take one, opaque.
    ///
    /// @return red, green and blue
    constexpr operator oa::ui::paint::Rgba() const noexcept { return {r, g, b, 255}; }

    /// The colour as a screen names one.
    ///
    /// @return a colour of its own
    constexpr operator oa::ui::kit::Colour() const noexcept { return {r, g, b}; }

    /// Two inks match when their three values do.
    friend constexpr bool operator==(const Ink&, const Ink&) = default;

    /// An ink matches a colour that has its three values in the olive table.
    friend bool operator==(const Ink& ink, const oa::ui::kit::Colour& colour) noexcept {
        return ink == Ink{colour};
    }

    uint8_t r{};
    uint8_t g{};
    uint8_t b{};

  private:

    /// Three values of a table's colour.
    ///
    /// @param value red, green, blue and opacity
    explicit constexpr Ink(oa::ui::paint::Rgba value) noexcept : Ink(value.r, value.g, value.b) {}
};

} // namespace oa::test
