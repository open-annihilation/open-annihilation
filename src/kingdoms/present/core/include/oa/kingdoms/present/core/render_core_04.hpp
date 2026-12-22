// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Saved pictures, loaded model pieces and the display palette.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <atomic>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// Lists the remaining names without bodies.
///
/// @return the full-palette search awaiting a shared implementation
[[nodiscard]] std::span<const std::string_view> pending_render_core_04() noexcept;

/// Reads a surface from the start of the open saved-game blob.
///
/// @param[in,out] bank account and open blob, advanced past the bytes read
/// @param[in,out] images storage for the descriptor followed by its pixel rows
/// @param access supplies the reference for the first pixel in the new block
/// @return the block holding the surface, or zero for a short or oversized picture
[[nodiscard]] oa_ref32 render_log_loaded_surface(
    oa::data::save_bank::Bank& bank, ImageBuffers& images, const PictureAccess& access
);

#pragma pack(push, 1)

/// Width and height in little-endian bytes at the start of a saved picture.
struct SavedPictureDimensions {
    uint8_t width[4]{};
    uint8_t height[4]{};

    /// Returns the block size including the surface, or zero when the block exceeds the bank limit.
    [[nodiscard]] uint32_t allocation_size() const noexcept;
};

OA_ASSERT_SIZE(SavedPictureDimensions, 8);
OA_ASSERT_OFFSET(SavedPictureDimensions, width, 0);
OA_ASSERT_OFFSET(SavedPictureDimensions, height, 4);

/// A loaded model position in signed 16.16 coordinates.
struct ModelPoint {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// A face of a loaded model piece, with one index per corner.
struct PackedFace {
    int32_t colour{};
    uint32_t corners{};
    oa_ref32 corner_data{}; ///< optional word per corner
    oa_ref32 indices{};
    oa_ref32 texture{};
    uint32_t after_texture{};
    uint32_t before_coloured{};
    int32_t coloured{};
};

/// A loaded piece. Its references name data in memory, including linked pieces.
struct PackedNode {
    int32_t signature{};
    int32_t vertex_count{};
    int32_t face_count{};
    int32_t selection_face{};
    ModelPoint offset{};
    oa_ref32 name{};
    oa_ref32 secondary_name{};
    oa_ref32 vertices{};
    oa_ref32 faces{};
    oa_ref32 sibling{};
    oa_ref32 child{};
};

/// The display prefix through the palette scale.
struct PaletteDisplay {
    CursorDisplay cursor{};
    uint8_t before_font[0x2e]{};
    oa_ref32 font{};             ///< selected FNT bytes
    int32_t text_color{};        ///< set bits
    int32_t text_background{};   ///< clear bits
    uint32_t text_transparent{}; ///< palette index to leave untouched
    uint8_t before_entries[0x80]{};
    ImageColour entries[256]{};
    float scale{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(ModelPoint, 12);
OA_ASSERT_OFFSET(ModelPoint, x, 0);
OA_ASSERT_OFFSET(ModelPoint, y, 4);
OA_ASSERT_OFFSET(ModelPoint, z, 8);
OA_ASSERT_SIZE(PackedFace, 0x20);
OA_ASSERT_OFFSET(PackedFace, colour, 0);
OA_ASSERT_OFFSET(PackedFace, corners, 4);
OA_ASSERT_OFFSET(PackedFace, corner_data, 8);
OA_ASSERT_OFFSET(PackedFace, indices, 0xc);
OA_ASSERT_OFFSET(PackedFace, texture, 0x10);
OA_ASSERT_OFFSET(PackedFace, after_texture, 0x14);
OA_ASSERT_OFFSET(PackedFace, before_coloured, 0x18);
OA_ASSERT_OFFSET(PackedFace, coloured, 0x1c);
OA_ASSERT_SIZE(PackedNode, 0x34);
OA_ASSERT_OFFSET(PackedNode, signature, 0);
OA_ASSERT_OFFSET(PackedNode, vertex_count, 4);
OA_ASSERT_OFFSET(PackedNode, face_count, 8);
OA_ASSERT_OFFSET(PackedNode, selection_face, 0xc);
OA_ASSERT_OFFSET(PackedNode, offset, 0x10);
OA_ASSERT_OFFSET(PackedNode, name, 0x1c);
OA_ASSERT_OFFSET(PackedNode, secondary_name, 0x20);
OA_ASSERT_OFFSET(PackedNode, vertices, 0x24);
OA_ASSERT_OFFSET(PackedNode, faces, 0x28);
OA_ASSERT_OFFSET(PackedNode, sibling, 0x2c);
OA_ASSERT_OFFSET(PackedNode, child, 0x30);
OA_ASSERT_SIZE(PaletteDisplay, 0x5ea);
OA_ASSERT_OFFSET(PaletteDisplay, cursor, 0);
OA_ASSERT_OFFSET(PaletteDisplay, before_font, 0x128);
OA_ASSERT_OFFSET(PaletteDisplay, font, 0x156);
OA_ASSERT_OFFSET(PaletteDisplay, text_color, 0x15a);
OA_ASSERT_OFFSET(PaletteDisplay, text_background, 0x15e);
OA_ASSERT_OFFSET(PaletteDisplay, text_transparent, 0x162);
OA_ASSERT_OFFSET(PaletteDisplay, before_entries, 0x166);
OA_ASSERT_OFFSET(PaletteDisplay, entries, 0x1e6);
OA_ASSERT_OFFSET(PaletteDisplay, scale, 0x5e6);

/// Locks a copy of the active drawing surface. An idle display leaves the output untouched.
///
/// @param access resolves the active surface
/// @param display display that owns the draw target
/// @param[in,out] out receives the complete active descriptor
/// @return one
[[nodiscard]] int32_t lock_display_surface(
    const PictureAccess& access, const CursorDisplay& display, PictureSurface& out
) noexcept;

/// Ends drawing on the copied descriptor.
///
/// @return one
[[nodiscard]] int32_t unlock_display_surface() noexcept;

/// Fills every byte of a memory surface, including the padding of each row.
///
/// @param access resolves the pixels
/// @param[in,out] surface surface to fill
/// @param colour palette index in the low byte
/// @return one for a memory surface, zero otherwise
[[nodiscard]] int32_t
render_fill_surface(const PictureAccess& access, PictureSurface& surface, uint32_t colour) noexcept;

/// Selects the surface used by subsequent display locks.
///
/// @param access supplies a reference for the surface
/// @param[in,out] display receives the active slot and selection flag
/// @param surface draw target
void render_mark_surface_slot(
    const PictureAccess& access, CursorDisplay& display, PictureSurface& surface
) noexcept;

/// Draws a surface at its hotspot, clipped to the destination extent.
///
/// @param access resolves both pixel planes
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x hotspot column
/// @param y hotspot row
/// @quirk Overlapping pixels move four at a time when the first output address and
///     clipped width are multiples of four, even with an unaligned source.
void render_blit_origin_shifted_rect(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y
) noexcept;

/// Draws a surface at its hotspot, skipping transparent pixels.
///
/// @param access resolves both pixel planes
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param x hotspot column
/// @param y hotspot row
/// @param key transparent palette index
void render_shift_by_origin(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    int32_t x,
    int32_t y,
    uint8_t key
) noexcept;

/// Copies an inclusive rectangle, skipping transparent pixels.
///
/// @param access resolves both pixel planes
/// @param[in,out] dst destination surface
/// @param src source surface
/// @param area source rectangle with positive extents
/// @param position destination position in x1 and y1
/// @param key transparent palette index
void copy_rect_keyed(
    const PictureAccess& access,
    PictureSurface& dst,
    const PictureSurface& src,
    const PictureRect& area,
    const PictureRect& position,
    uint8_t key
) noexcept;

/// Draws a packed 32 by 32 tile, transferring four consecutive pixels at a time.
///
/// @param access resolves the destination pixels
/// @param[in,out] dst destination surface
/// @param x first column
/// @param y first row
/// @param pixels tile pixels in row order
void copy_tile(
    const PictureAccess& access, PictureSurface& dst, int32_t x, int32_t y, const uint8_t* pixels
) noexcept;

/// Copies a loaded piece tree, placing siblings before children and rebinding its references.
///
/// @param[out] destination separate, word-aligned storage of at least render_packed_node_size bytes
/// @param base reference of the first destination byte, with consecutive byte references
/// @param node root of a valid loaded tree
/// @param access resolves the source references
/// @return the reference of the next free byte
/// @throws std::length_error if the destination runs out of space
[[nodiscard]] oa_ref32 render_relocate_packed_node(
    std::span<uint8_t> destination,
    oa_ref32 base,
    const PackedNode& node,
    const PictureAccess& access
);

/// Measures a loaded piece tree including padding between its arrays and strings.
///
/// @param node root of a valid loaded tree
/// @param access resolves the source references
/// @return the byte count rounded up to a multiple of four, with 32-bit wrap
[[nodiscard]] uint32_t render_packed_node_size(const PackedNode& node, const PictureAccess& access);

/// Fits a box to the origin and the loaded model.
///
/// @param node first piece to measure
/// @param[out] minimum lower corner in 16.16 coordinates
/// @param[out] maximum upper corner in 16.16 coordinates
/// @param recurse nonzero to include children and siblings
/// @param access resolves the vertex and piece references
void render_node_bounds(
    const PackedNode& node,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
);

/// Expands a box to include pieces with at least three vertices.
///
/// @param node piece to visit
/// @param point parent position in 16.16 coordinates
/// @param[in,out] minimum lower corner in 16.16 coordinates
/// @param[in,out] maximum upper corner in 16.16 coordinates
/// @param recurse nonzero to include children and siblings
/// @param access resolves the vertex and piece references
void render_accumulate_bounds(
    const PackedNode& node,
    ModelPoint point,
    ModelPoint& minimum,
    ModelPoint& maximum,
    int32_t recurse,
    const PictureAccess& access
);

/// Platform operations for the display lock. An unset operation ends the program when needed.
struct PaletteLockHooks {
    void* context{};
    /// Atomically replaces the lock word and returns its entire previous value.
    uint32_t (*exchange)(void*, uint32_t value){};
    /// Waits for the display to become available.
    void (*wait)(void*){};
    /// Wakes a waiter after releasing the display.
    void (*signal)(void*){};
};

/// The owner tag is separate from the word exchanged by the platform.
struct PaletteLock {
    PaletteLockHooks hooks{};
    std::atomic<uint32_t> owner{};
};

/// Owns the display lock and the temporary scaled colours for one palette update.
class PaletteUpdate {
  public:

    /// Takes the main lock and installs the unscaled run.
    ///
    /// @param[in,out] display receives the run
    /// @param source full palette, with the run at its beginning
    /// @param first first destination index
    /// @param count number of entries in the run, within the palette
    /// @param[in,out] lock display lock, possibly already held by this draw
    PaletteUpdate(
        PaletteDisplay& display,
        const ImageColour* source,
        int32_t first,
        int32_t count,
        PaletteLock& lock
    );
    PaletteUpdate(const PaletteUpdate&) = delete;
    PaletteUpdate& operator=(const PaletteUpdate&) = delete;

    /// Releases the lock only when this update took it.
    ~PaletteUpdate();

    ImageColour scratch[256]{}; ///< scaled colours at their absolute palette indices

  private:

    PaletteLock& lock_;
    bool acquired_;
};

/// Installs a run of colours under the main display lock.
///
/// @param[in,out] display receives the unscaled entries
/// @param source full palette, with the run at its beginning
/// @param first first destination index
/// @param count number of entries in the run, within the palette
/// @param[in,out] lock display lock shared with other drawing operations
/// @return one
/// @quirk The scaled colours are temporary. Only the original colours persist.
int32_t render_copy_palette_run(
    PaletteDisplay& display,
    const ImageColour* source,
    int32_t first,
    int32_t count,
    PaletteLock& lock
);

/// Sets the palette scale and refreshes every entry.
///
/// @param[in,out] display palette to refresh
/// @param setting brightness setting, with 12 giving unit scale
/// @param[in,out] lock display lock used by the refresh
void render_scale_palette(PaletteDisplay& display, float setting, PaletteLock& lock);

/// Allocates the display's blend table without computing its entries.
///
/// @param[in,out] display receives the new reference without releasing the previous table
/// @param[in,out] images owner of the table storage
/// @return one
int32_t render_build_alpha_table(PaletteDisplay& display, ImageBuffers& images);

} // namespace oa::kingdoms::present::core
