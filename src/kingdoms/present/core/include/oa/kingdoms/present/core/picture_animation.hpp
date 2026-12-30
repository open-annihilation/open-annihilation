// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer palettes, animation cursors and scaled pictures.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/kingdoms/present/core/picture_plane.hpp"
#include "oa/present/drawing/rle.hpp"

namespace oa::kingdoms::present::core {

/// Clears samples whose auxiliary depth is at or below the given threshold.
/// @param picture indexed destination with an equally sized depth plane
/// @param threshold last depth to erase
/// @param access resolves both tightly packed planes
void render_write_picture_key(
    const Picture& picture, uint8_t threshold, const PictureAccess& access
) noexcept;

/// Looks up the picture currently selected by the animation.
/// @param cursor animation to read
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @return the frame, or null when inactive or outside the sequence
[[nodiscard]] const formats::gaf::Frame* render_frame_pointer(
    const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept;

/// Starts a picture sequence with its own timing and repeat flag.
/// @param[in,out] cursor animation to start
/// @param reference nonzero sequence reference held by the owner
/// @param sequence sequence resolved from reference
/// @param index signed initial frame number, reset to zero at or past the end
/// @quirk A negative index keeps its low word.
void render_bind_frame_sequence(
    KingdomsFeatureCursor& cursor,
    oa_ref32 reference,
    const formats::gaf::Sequence& sequence,
    int32_t index
) noexcept;

/// Counts down one tick, clearing the reference when the last frame expires without repeat.
/// @param[in,out] cursor animation to update
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @return true when the frame advanced or the sequence ended
[[nodiscard]] bool
render_step_frame(KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence) noexcept;

/// Draws an opaque scaled picture or walks its children in drawing order.
/// @param[in,out] target clipped destination surface
/// @param picture source picture or composite
/// @param x hotspot column
/// @param y hotspot row
/// @param sx horizontal scale
/// @param sy vertical scale
/// @param access picture and pixel storage
/// @param display supplies the alpha table, required only for blended children
/// @quirk Clipping precedes conversion to source coordinates. The first
/// sample in each direction starts on an integer pixel.
void render_blit_picture_or_children(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double sx,
    double sy,
    const PictureAccess& access,
    const CursorDisplay* display
);

/// Encodes a raw picture with a two-byte length before each row.
/// @param[in,out] encoder pending literals and emitted count for the current row
/// @param[out] out start of the stream, null to measure
/// @param picture indexed source with its transparent key
/// @param access resolves the picture's pixel reference
/// @return total bytes including row lengths
[[nodiscard]] int32_t render_write_gaf_row_lengths(
    oa::present::drawing::RleEncoder& encoder,
    uint8_t* out,
    const Picture& picture,
    const PictureAccess& access
) noexcept;

} // namespace oa::kingdoms::present::core
