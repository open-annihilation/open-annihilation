// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer palettes, animation cursors and scaled pictures.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/present/core/picture_plane.hpp"
#include "oa/kingdoms/present/core/render_core_04.hpp"
#include "oa/present/drawing/rle.hpp"

#include <string_view>

namespace oa::kingdoms::present::core {

/// Clears samples whose auxiliary depth is at or below the given threshold.
/// @param picture indexed destination with an equally sized depth plane
/// @param threshold last depth to erase
/// @param access resolves both tightly packed planes
void render_write_picture_key(
    const Picture& picture, uint8_t threshold, const PictureAccess& access
) noexcept;

/// Allocates two adjacent raw planes after a picture header, retaining its colour key.
/// @param name allocation label
/// @param width columns per plane
/// @param height rows per plane
/// @param access names each plane's first pixel
/// @param allocate supplies one block with an initialized key
/// @param context allocator state
/// @return the header, or null for an invalid size or allocation failure
[[nodiscard]] Picture* render_alloc_two_plane_picture(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
);

/// Fills a raw picture and clears its optional second plane. Encoded pictures are unchanged.
/// @param picture picture whose planes to fill
/// @param colour palette index for the first plane
/// @param access resolves the writable planes
void render_fill_picture_plane(
    const Picture& picture, uint8_t colour, const PictureAccess& access
) noexcept;

/// Stamps the destination key wherever the mask is opaque.
/// @param source raw mask
/// @param destination raw picture with space for any row overhang
/// @param x horizontal offset subtracted from the destination hotspot
/// @param y vertical offset subtracted from the destination hotspot
/// @param access resolves both pixel planes
/// @quirk A stamp that starts inside a row can extend into the following row.
void render_blit_nonkey_pixels(
    const Picture& source,
    const Picture& destination,
    int32_t x,
    int32_t y,
    const PictureAccess& access
) noexcept;

/// Renderer access for the display palette. Each missing operation ends the program when used.
struct HeldPaletteHooks {
    void* context{};
    /// Gets the renderer holder, creating it on first use.
    KingdomsDrawHolder& (*holder)(void*){};
    /// Enters the holder, increments its use count and returns the backend reference.
    oa_ref32 (*acquire)(void*, KingdomsDrawHolder&){};
    /// Releases the backend's palette through its writable handle.
    void (*release)(void*, oa_ref32 backend, oa_ref32& handle){};
    /// Registers all 256 colours with the backend and returns the full palette reference.
    oa_ref32 (*create)(void*, oa_ref32 backend, const ImageColour* colours){};
    /// Decrements the holder's use count and leaves the renderer lock.
    void (*leave)(void*, KingdomsDrawHolder&){};
};

/// Replaces the renderer palette and copies a run of colours into the display.
/// @param[in,out] held current palette handle
/// @param[in,out] display destination display
/// @param colours full palette with the run at its beginning
/// @param first first display index
/// @param count entries in the run
/// @param[in,out] lock main display lock
/// @param hooks renderer operations
/// @return the display update result
int32_t render_replace_held_palette(
    oa_ref32& held,
    PaletteDisplay& display,
    const ImageColour* colours,
    int32_t first,
    int32_t count,
    PaletteLock& lock,
    const HeldPaletteHooks& hooks
);

/// Releases the held palette under the renderer lock if one is set.
/// @param[in,out] held current palette handle
/// @param hooks renderer operations
/// @quirk Only the backend changes the handle during release.
void render_release_held_palette(oa_ref32& held, const HeldPaletteHooks& hooks);

/// Looks up the picture currently selected by the animation.
/// @param cursor animation to read
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @return the frame, or null when inactive or outside the sequence
[[nodiscard]] const formats::gaf::Frame* render_frame_pointer(
    const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept;

/// Selects a frame without changing the remaining ticks or repeat flag.
/// @param[in,out] cursor animation to update
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @param index requested frame number
/// @return one on success, zero without a sequence or at or past its end
/// @quirk A negative number passes the signed comparison and keeps its low word.
[[nodiscard]] int32_t render_store_frame_index(
    KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence, int32_t index
) noexcept;

/// Reads the full duration of the selected frame.
/// @param cursor animation to read
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @return ticks for the frame, 65535 when inactive or zero outside the sequence
[[nodiscard]] uint16_t render_frame_delay(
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

/// Advances a multi-frame animation until the remaining ticks are positive or playback ends.
/// @param[in,out] cursor animation to update
/// @param sequence owner's resolution of cursor.sequence, null when inactive
/// @param delta elapsed ticks
/// @quirk Tick arithmetic wraps at 16 bits. Repeating sequences must make progress.
void render_step_frame_by_time(
    KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence, int16_t delta
) noexcept;

/// Looks up the dimensions of a sequence's first picture or its first child.
/// @param assets mounted game files
/// @param path archive path
/// @param name sequence name
/// @param[out] height rows, zero when missing
/// @param[out] width columns, zero when missing
void render_picture_header_size(
    const AssetStore& assets,
    std::string_view path,
    std::string_view name,
    uint32_t& height,
    uint32_t& width
);

/// Loads a sequence's first picture or its first child.
/// @param[in,out] images storage for the picture and its separate pixel block
/// @param assets mounted game files
/// @param path archive path
/// @param name sequence name
/// @return the picture reference, or zero when missing or invalid
/// @quirk Reads up to two bytes per pixel regardless of encoding, stopping at end of file.
[[nodiscard]] oa_ref32 render_load_picture(
    ImageBuffers& images, const AssetStore& assets, std::string_view path, std::string_view name
);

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

/// Emits the buffered literal pixels as copy commands.
/// @param[in,out] encoder pending pixels and cumulative emitted byte count
/// @param[out] out next output byte, null to measure
/// @param count number of buffered pixels
/// @return advanced output position, or null when measuring
[[nodiscard]] uint8_t* render_emit_gaf_literal(
    oa::present::drawing::RleEncoder& encoder, uint8_t* out, int32_t count
) noexcept;

/// Emits skip commands for the key and fill commands for every other colour.
/// @param[in,out] encoder cumulative emitted byte count
/// @param[out] out next output byte, null to measure
/// @param count run length in pixels
/// @param colour repeated palette index
/// @param key transparent palette index
/// @return advanced output position, or null when measuring
[[nodiscard]] uint8_t* render_emit_gaf_repeat_or_skip(
    oa::present::drawing::RleEncoder& encoder,
    uint8_t* out,
    int32_t count,
    uint8_t colour,
    uint8_t key
) noexcept;

/// Encodes one row without its length word.
/// @param[in,out] encoder pending literals and emitted byte count
/// @param[out] out next output byte, null to measure
/// @param row indexed source pixels
/// @param width pixels in the row
/// @param key transparent palette index
/// @return command bytes for the row
/// @quirk A fully transparent row returns zero without resetting the emitted count.
[[nodiscard]] int32_t render_encode_gaf_row(
    oa::present::drawing::RleEncoder& encoder,
    uint8_t* out,
    const uint8_t* row,
    int32_t width,
    uint8_t key
) noexcept;

} // namespace oa::kingdoms::present::core
