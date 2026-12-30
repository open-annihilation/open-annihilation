// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The 8-bit Surface and Sprite of surface.h as the shared drawing code reads
// them (oa/present/drawing/access.hpp). A game with a display record adds that
// record's members to this access.
#pragma once

#include "oa/present/drawing/access.hpp"
#include "oa/present/surface.hpp"

#include <cstdint>

namespace oa::present {

/// Reads and writes Surface and Sprite for the shared drawing code.
struct SurfaceDrawingAccess {
    using Surface = oa::Surface;
    using Sprite = oa::Sprite;
    using Pixel = uint8_t;
    using Rect = Rect32;

    /// @return the surface width in pixels
    static int32_t width(const Surface& surface) noexcept { return surface.width; }

    /// @return the surface height in rows
    static int32_t height(const Surface& surface) noexcept { return surface.height; }

    /// @return the bytes from one row to the next
    static int32_t pitch(const Surface& surface) noexcept { return surface.pitch; }

    /// @return the first row
    static uint8_t* pixels(const Surface& surface) noexcept { return surface.pixels; }

    /// @return the inclusive clip
    static Rect32 clip(const Surface& surface) noexcept { return surface.clip; }

    /// Replaces the clip.
    static void set_clip(Surface& surface, const Rect32& clip) noexcept { surface.clip = clip; }

    /// @return the hotspot column
    static int16_t origin_x(const Surface& surface) noexcept { return surface.origin_x; }

    /// @return the hotspot row
    static int16_t origin_y(const Surface& surface) noexcept { return surface.origin_y; }

    /// @return the rows draws may change (surface_band)
    static drawing::Rows band(const Surface& surface) noexcept {
        const SurfaceRows rows = surface_band(surface);
        return {rows.first, rows.end};
    }

    /// Stores a memory surface's fields: the two reserved words get their
    /// initial values, OA_SURFACE_FLAG_CLEARED_ON_INIT and
    /// OA_SURFACE_FLAG_BANDED are cleared and OA_SURFACE_FLAG_MEMORY set.
    static void describe(
        Surface& surface,
        int32_t width,
        int32_t height,
        int32_t pitch,
        uint8_t* pixels,
        int16_t origin_x,
        int16_t origin_y
    ) noexcept {
        surface.width = width;
        surface.height = height;
        surface.pitch = pitch;
        surface.reserved_before_origin = OA_SURFACE_RESERVED_BEFORE_ORIGIN_INIT;
        surface.pixels = pixels;
        surface.reserved_after_pixels = OA_SURFACE_RESERVED_AFTER_PIXELS_INIT;
        surface.origin_x = origin_x;
        surface.origin_y = origin_y;
        surface.flags =
            (surface.flags & ~(OA_SURFACE_FLAG_CLEARED_ON_INIT | OA_SURFACE_FLAG_BANDED)) |
            OA_SURFACE_FLAG_MEMORY;
    }

    /// @return true: every surface may be cleared
    static bool clear_allowed(const Surface&) noexcept { return true; }

    /// @return the sprite width in pixels
    static int32_t width(const Sprite& sprite) noexcept { return sprite.width; }

    /// @return the sprite height in rows
    static int32_t height(const Sprite& sprite) noexcept { return sprite.height; }

    /// @return the hotspot column
    static int16_t origin_x(const Sprite& sprite) noexcept { return sprite.origin_x; }

    /// @return the hotspot row
    static int16_t origin_y(const Sprite& sprite) noexcept { return sprite.origin_y; }

    /// @return the transparent index
    static uint8_t key(const Sprite& sprite) noexcept { return sprite.key; }

    /// @return whether the sprite holds pixels (OA_SPRITE_RAW)
    static bool raw(const Sprite& sprite) noexcept { return sprite.encoding == OA_SPRITE_RAW; }

    /// @return the number of child sprites
    static int32_t child_count(const Sprite& sprite) noexcept { return sprite.child_count; }

    /// @return whether a composite draws this child blended
    static bool child_blended(const Sprite& sprite) noexcept { return sprite.child_draw_mode != 0; }

    /// @return child `index` of a composite
    static const Sprite* child(const Sprite& sprite, int32_t index) noexcept {
        return static_cast<const Sprite* const*>(sprite.data)[index];
    }

    /// @return whether the data pointer is set
    static bool has_data(const Sprite& sprite) noexcept { return sprite.data != nullptr; }

    /// @return a raw sprite's pixels
    static uint8_t* pixels(const Sprite& sprite) noexcept {
        return static_cast<uint8_t*>(sprite.data);
    }

    /// @return a row sprite's stream
    static const uint8_t* row_commands(const Sprite& sprite) noexcept {
        return static_cast<const uint8_t*>(sprite.data);
    }
};

/// The access a draw on a Surface passes to the shared drawing code.
inline constexpr SurfaceDrawingAccess surface_drawing{};

} // namespace oa::present
