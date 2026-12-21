// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 8-bit picture and the surface it is drawn on, as the battle's software
// drawing keeps them, and the access the shared drawing code
// (oa/present/drawing) reads them through.
#pragma once

#include "oa/base/layout.h"
#include "oa/present/drawing/access.hpp"

#include <cstdint>

namespace oa::kingdoms::present::core {

/// A 32-bit reference to memory, resolved by the access that reads the record.
using PictureReference = uint32_t;

/// Surface flag: the pixels are in memory. A surface without it is not cleared.
inline constexpr uint32_t picture_surface_in_memory = 0x1;
/// Surface flag cleared when a surface is described; nothing else reads it.
inline constexpr uint32_t picture_surface_cleared_on_describe = 0x2;
/// What describing a surface stores in the word after the pixel reference.
inline constexpr int32_t picture_surface_after_pixels_value = 10000;
/// What describing a surface stores in the word before the origin.
inline constexpr int32_t picture_surface_before_origin_value = -1;

/// The bitmap the XOR draws read: a 16-bit row stride and the first row's
/// reference. A surface viewed this way gives its low width word as the
/// stride and its height word as the reference.
struct PictureBitmap {
    uint16_t pitch{};          ///< bytes from one row to the next
    uint16_t reserved{};       ///< unused
    PictureReference pixels{}; ///< the first row
};

/// Picture encoding: pixels, one picture width to a row.
inline constexpr uint8_t picture_encoding_pixels = 0;
/// Picture encoding drawn by alternating runs, which the keyed picture draw
/// hands to its own routine.
inline constexpr uint8_t picture_encoding_alternating_runs = 2;

/// The first palette index of the light ramp: the shadow draw lights the
/// pixel under each picture pixel through table row (pixel - this).
inline constexpr int32_t picture_light_ramp_base = 0x4f;

/// An inclusive rectangle: edges x1, y1, x2, y2.
struct PictureRect {
    int32_t x1{};
    int32_t y1{};
    int32_t x2{};
    int32_t y2{};
};

/// The surface a picture is drawn on: a back buffer, an off-screen bitmap or
/// a view of a picture's pixels. Every clipped draw stays inside the clip.
struct PictureSurface {
    int32_t width{};           ///< pixels
    int32_t height{};          ///< rows
    int32_t pitch{};           ///< bytes from one row to the next
    PictureReference pixels{}; ///< the first row
    int32_t after_pixels{};    ///< picture_surface_after_pixels_value once described
    int32_t before_origin{};   ///< picture_surface_before_origin_value once described
    int16_t origin_x{};        ///< hotspot column
    int16_t origin_y{};        ///< hotspot row
    PictureRect clip{};        ///< inclusive
    uint32_t flags{};          ///< picture_surface_*
};

// Cached headers follow variable-length pixel planes without alignment padding.
#pragma pack(push, 1)

/// An 8-bit picture: pixels, a row-command stream, or a list of child
/// pictures when child_count is not 0.
struct Picture {
    uint16_t width{};
    uint16_t height{};
    int16_t origin_x{}; ///< hotspot column
    int16_t origin_y{}; ///< hotspot row
    uint8_t key{};      ///< transparent index
    uint8_t encoding{}; ///< picture_encoding_*, or row commands
    uint8_t child_count{};
    /// Not 0 on a child its composite draws blended.
    uint8_t child_draw_mode{};
    /// Carried with the picture; the draws do not read it.
    uint32_t after_child_draw_mode{};
    /// Pixels, row commands, or an array of child references.
    PictureReference data{};
    /// An optional second plane of width times height bytes.
    PictureReference aux{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(PictureBitmap, 0x8);
OA_ASSERT_OFFSET(PictureBitmap, pitch, 0x0);
OA_ASSERT_OFFSET(PictureBitmap, pixels, 0x4);
OA_ASSERT_SIZE(PictureRect, 0x10);
OA_ASSERT_SIZE(PictureSurface, 0x30);
OA_ASSERT_OFFSET(PictureSurface, width, 0x0);
OA_ASSERT_OFFSET(PictureSurface, height, 0x4);
OA_ASSERT_OFFSET(PictureSurface, pitch, 0x8);
OA_ASSERT_OFFSET(PictureSurface, pixels, 0xc);
OA_ASSERT_OFFSET(PictureSurface, after_pixels, 0x10);
OA_ASSERT_OFFSET(PictureSurface, before_origin, 0x14);
OA_ASSERT_OFFSET(PictureSurface, origin_x, 0x18);
OA_ASSERT_OFFSET(PictureSurface, origin_y, 0x1a);
OA_ASSERT_OFFSET(PictureSurface, clip, 0x1c);
OA_ASSERT_OFFSET(PictureSurface, flags, 0x2c);
static_assert(alignof(Picture) == 1);
OA_ASSERT_SIZE(Picture, 0x18);
OA_ASSERT_OFFSET(Picture, width, 0x0);
OA_ASSERT_OFFSET(Picture, height, 0x2);
OA_ASSERT_OFFSET(Picture, origin_x, 0x4);
OA_ASSERT_OFFSET(Picture, origin_y, 0x6);
OA_ASSERT_OFFSET(Picture, key, 0x8);
OA_ASSERT_OFFSET(Picture, encoding, 0x9);
OA_ASSERT_OFFSET(Picture, child_count, 0xa);
OA_ASSERT_OFFSET(Picture, child_draw_mode, 0xb);
OA_ASSERT_OFFSET(Picture, after_child_draw_mode, 0xc);
OA_ASSERT_OFFSET(Picture, data, 0x10);
OA_ASSERT_OFFSET(Picture, aux, 0x14);

/// Reads and writes PictureSurface and Picture for the shared drawing code.
///
/// The records hold 32-bit references; `resolve` turns one into an address
/// and `refer` an address into one. Both are the caller's: an unset one is
/// not called on a draw that needs no reference.
struct PictureAccess {
    using Surface = PictureSurface;
    using Sprite = Picture;
    using Pixel = uint8_t;
    using Rect = PictureRect;

    void* context{};
    /// Returns the address a reference names.
    uint8_t* (*resolve)(void* context, PictureReference reference){};
    /// Returns the reference that names an address.
    PictureReference (*refer)(void* context, const void* address){};

    /// @return the surface width in pixels
    static int32_t width(const Surface& surface) noexcept { return surface.width; }

    /// @return the surface height in rows
    static int32_t height(const Surface& surface) noexcept { return surface.height; }

    /// @return the bytes from one row to the next
    static int32_t pitch(const Surface& surface) noexcept { return surface.pitch; }

    /// @return the first row
    uint8_t* pixels(const Surface& surface) const noexcept {
        return resolve(context, surface.pixels);
    }

    /// @return the first row of a bitmap view
    uint8_t* pixels(const PictureBitmap& bitmap) const noexcept {
        return resolve(context, bitmap.pixels);
    }

    /// @return the inclusive clip
    static PictureRect clip(const Surface& surface) noexcept { return surface.clip; }

    /// Replaces the clip.
    static void set_clip(Surface& surface, const PictureRect& clip) noexcept {
        surface.clip = clip;
    }

    /// @return the hotspot column
    static int16_t origin_x(const Surface& surface) noexcept { return surface.origin_x; }

    /// @return the hotspot row
    static int16_t origin_y(const Surface& surface) noexcept { return surface.origin_y; }

    /// @return every row: a picture surface has no band
    static oa::present::drawing::Rows band(const Surface&) noexcept {
        return oa::present::drawing::every_row();
    }

    /// Stores a memory surface's fields: the two words beside the pixel
    /// reference get their described values, picture_surface_in_memory is
    /// set and picture_surface_cleared_on_describe cleared.
    void describe(
        Surface& surface,
        int32_t width,
        int32_t height,
        int32_t pitch,
        uint8_t* pixels,
        int16_t origin_x,
        int16_t origin_y
    ) const noexcept {
        surface.width = width;
        surface.height = height;
        surface.pitch = pitch;
        surface.pixels = refer(context, pixels);
        surface.after_pixels = picture_surface_after_pixels_value;
        surface.before_origin = picture_surface_before_origin_value;
        surface.origin_x = origin_x;
        surface.origin_y = origin_y;
        surface.flags =
            (surface.flags & ~picture_surface_cleared_on_describe) | picture_surface_in_memory;
    }

    /// @return whether the surface's pixels are in memory
    static bool clear_allowed(const Surface& surface) noexcept {
        return (surface.flags & picture_surface_in_memory) != 0;
    }

    /// @return the picture width in pixels
    static int32_t width(const Sprite& picture) noexcept { return picture.width; }

    /// @return the picture height in rows
    static int32_t height(const Sprite& picture) noexcept { return picture.height; }

    /// @return the hotspot column
    static int16_t origin_x(const Sprite& picture) noexcept { return picture.origin_x; }

    /// @return the hotspot row
    static int16_t origin_y(const Sprite& picture) noexcept { return picture.origin_y; }

    /// @return the transparent index
    static uint8_t key(const Sprite& picture) noexcept { return picture.key; }

    /// @return whether the picture holds pixels
    static bool raw(const Sprite& picture) noexcept {
        return picture.encoding == picture_encoding_pixels;
    }

    /// @return the number of child pictures
    static int32_t child_count(const Sprite& picture) noexcept { return picture.child_count; }

    /// @return whether a composite draws this child blended
    static bool child_blended(const Sprite& picture) noexcept {
        return picture.child_draw_mode != 0;
    }

    /// @return child `index` of a composite
    const Sprite* child(const Sprite& picture, int32_t index) const noexcept {
        const uint8_t* slot =
            resolve(context, picture.data) + static_cast<int32_t>(sizeof(PictureReference)) * index;
        PictureReference reference{};
        for (uint32_t byte = 0; byte < sizeof(reference); ++byte) {
            reference |= static_cast<PictureReference>(slot[byte]) << (8 * byte);
        }
        return reinterpret_cast<const Sprite*>(resolve(context, reference));
    }

    /// @return whether the data reference is set
    static bool has_data(const Sprite& picture) noexcept { return picture.data != 0; }

    /// @return a raw picture's pixels
    uint8_t* pixels(const Sprite& picture) const noexcept { return resolve(context, picture.data); }

    /// @return a row picture's stream
    const uint8_t* row_commands(const Sprite& picture) const noexcept {
        return resolve(context, picture.data);
    }
};

} // namespace oa::kingdoms::present::core
