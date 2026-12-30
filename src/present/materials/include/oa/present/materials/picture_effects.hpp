// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whole-picture effects a pack names. The list is fixed: vignette, warm,
// cool, mono and sharpen. One drawing thread. Alpha is left as it is.
// Nothing here writes the simulation.

#pragma once

#include "oa/present/materials.hpp"

#include <cstdint>
#include <span>

namespace oa::present::materials {

/// Applies `list` to one picture, in order.
///
/// `strength` 0 skips that effect. A pitch shorter than the row, a zero
/// edge, or a span shorter than the picture leaves the bytes as they are.
/// Sharpen reads a copy of the picture so a neighbour is the pixel before
/// that effect. Alpha is unchanged.
///
/// @param pixels packed red, green, blue, alpha
/// @param width the picture's width
/// @param height its height
/// @param pitch bytes from one row to the next
/// @param list the effects; absent or empty leaves the picture
void apply_picture_effects(
    std::span<uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    uint32_t pitch,
    const PictureEffectList& list
);

/// Reports whether a packed rgba picture has a red, green or blue byte set.
///
/// An effects light layer is opaque black, so every one of those bytes is
/// zero. Alpha is not a colour. A span shorter than one texel has none.
///
/// @param bytes packed red, green, blue, alpha
/// @return true when a colour byte is set
[[nodiscard]] bool rgba_has_colour(std::span<const uint8_t> bytes) noexcept;

/// Reports whether the bound lookup has a whole-picture effect list.
///
/// @return true when a list is bound
[[nodiscard]] bool bound_picture_effects() noexcept;

/// Applies the bound lookup's effect list to one picture.
///
/// No bound list leaves the bytes as they are. The rules are
/// `apply_picture_effects`.
///
/// @param pixels packed red, green, blue, alpha
/// @param width the picture's width
/// @param height its height
/// @param pitch bytes from one row to the next
void apply_bound_picture_effects(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch
);

/// Applies the bound pack list when the caller asks for it.
///
/// `asked` false leaves the bytes, even when a list is bound. Asking with
/// no bound list leaves them too. The rules are `apply_bound_picture_effects`.
///
/// @param pixels packed red, green, blue, alpha
/// @param width the picture's width
/// @param height its height
/// @param pitch bytes from one row to the next
/// @param asked the game asked for the list on this picture
void apply_asked_pack_effects(
    std::span<uint8_t> pixels, uint32_t width, uint32_t height, uint32_t pitch, bool asked
);

} // namespace oa::present::materials
