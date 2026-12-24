// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/ui/kit/artless.hpp"

#include <cstdint>
#include <functional>
#include <string_view>

namespace oa::ui::kit::artless {

/// A rectangle in source pixels with 64-bit edges: left and top inclusive,
/// right and bottom exclusive.
struct Span64 {
    int64_t left{};   ///< first column
    int64_t top{};    ///< first row
    int64_t right{};  ///< column after the last
    int64_t bottom{}; ///< row after the last
};

/// Resolves overlapping game glyphs in palette indices before either canvas
/// blends the visible points.
///
/// @param shown visible source pixels
/// @param font the game font
/// @param ink share per index, or null for solid ink
/// @param text one byte per glyph
/// @param x initial pen column
/// @param y initial pen row before the font's lift
/// @param blend draws one source point with its final share
/// @return the pen after the last glyph
int32_t raster_glyphs(
    const Span64& shown,
    const oa::formats::fnt::Font& font,
    const GlyphInk* ink,
    std::string_view text,
    int32_t x,
    int32_t y,
    const std::function<void(const SourceRect&, uint32_t)>& blend
);

} // namespace oa::ui::kit::artless
