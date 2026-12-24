// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A picture of palette indices stretched over a gadget's rectangle, as a hot
// surface shows a map's preview and a player's colour.

#include "oa/ui/frontend_renderer.hpp"

#include <cstdint>
#include <optional>
#include <span>

namespace oa::ui::frontend_renderer {

/// A picture as palette indices, rows of `width` from the top.
struct IndexedPicture {
    int32_t width{};
    int32_t height{};
    std::span<const uint8_t> pixels{};
};

/// Draws a picture over a rectangle, one texel in from its edges, as 3.1c does.
///
/// The picture is stretched from texel (1, 1) to its far edges over every
/// pixel of the rectangle but its last column and row, which keep what was
/// drawn under them.
///
/// @param[in,out] surface the drawn screen
/// @param palette the palette the picture's indices select from
/// @param picture the picture; one without a whole table of pixels draws nothing
/// @param rect the rectangle on the screen
/// @param clip the part of the screen drawn on
/// @param cross the palette entry a cross is drawn over the picture in, as
///        3.1c crosses out a list's row; none draws no cross
void draw_picture(
    Surface& surface,
    const PaletteBytes& palette,
    const IndexedPicture& picture,
    const SourceRect& rect,
    const SourceRect& clip,
    std::optional<uint8_t> cross = std::nullopt
);

} // namespace oa::ui::frontend_renderer
