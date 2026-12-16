// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed pictures, surfaces and the display's software cursor.
#pragma once

#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/core/picture_records.hpp"

#include <cstddef>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

#pragma pack(push, 1)

/// The current pointer position and the event data carried with it.
struct CursorSample {
    int32_t x{};
    int32_t y{};
    uint8_t event_data[16]{};
};

/// The display prefix through the cursor controls. Each scratch surface
/// starts with room for 1,600 indices and is reshaped to the cursor picture.
struct CursorDisplay {
    uint8_t before_active[0x20]{};
    oa_ref32 active{};
    oa_ref32 alpha{};
    oa_ref32 shade{};
    oa_ref32 light{};
    oa_ref32 gray{};
    oa_ref32 blue{};
    uint8_t before_use_active[8]{};
    int32_t use_active{};
    uint8_t before_table_flags[12]{};
    uint32_t table_flags{};
    uint8_t before_sample[0x94]{};
    CursorSample sample{};
    int32_t hide_count{};
    oa_ref32 picture{};
    int32_t saved_x{};
    int32_t saved_y{};
    oa_ref32 backing{};
    oa_ref32 capture{};
    oa_ref32 composed{};
    oa_ref32 thread{};
    int32_t threaded{};
    int32_t enabled{};
};

/// A screen area with exclusive right and bottom edges.
struct CursorArea {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CursorSample, 0x18);
OA_ASSERT_OFFSET(CursorSample, x, 0);
OA_ASSERT_OFFSET(CursorSample, y, 4);
OA_ASSERT_OFFSET(CursorSample, event_data, 8);
OA_ASSERT_SIZE(CursorDisplay, 0x128);
OA_ASSERT_OFFSET(CursorDisplay, before_active, 0);
OA_ASSERT_OFFSET(CursorDisplay, active, 0x20);
OA_ASSERT_OFFSET(CursorDisplay, alpha, 0x24);
OA_ASSERT_OFFSET(CursorDisplay, shade, 0x28);
OA_ASSERT_OFFSET(CursorDisplay, light, 0x2c);
OA_ASSERT_OFFSET(CursorDisplay, gray, 0x30);
OA_ASSERT_OFFSET(CursorDisplay, blue, 0x34);
OA_ASSERT_OFFSET(CursorDisplay, before_use_active, 0x38);
OA_ASSERT_OFFSET(CursorDisplay, use_active, 0x40);
OA_ASSERT_OFFSET(CursorDisplay, before_table_flags, 0x44);
OA_ASSERT_OFFSET(CursorDisplay, table_flags, 0x50);
OA_ASSERT_OFFSET(CursorDisplay, before_sample, 0x54);
OA_ASSERT_OFFSET(CursorDisplay, sample, 0xe8);
OA_ASSERT_OFFSET(CursorDisplay, hide_count, 0x100);
OA_ASSERT_OFFSET(CursorDisplay, picture, 0x104);
OA_ASSERT_OFFSET(CursorDisplay, saved_x, 0x108);
OA_ASSERT_OFFSET(CursorDisplay, saved_y, 0x10c);
OA_ASSERT_OFFSET(CursorDisplay, backing, 0x110);
OA_ASSERT_OFFSET(CursorDisplay, capture, 0x114);
OA_ASSERT_OFFSET(CursorDisplay, composed, 0x118);
OA_ASSERT_OFFSET(CursorDisplay, thread, 0x11c);
OA_ASSERT_OFFSET(CursorDisplay, threaded, 0x120);
OA_ASSERT_OFFSET(CursorDisplay, enabled, 0x124);
OA_ASSERT_SIZE(CursorArea, 16);
OA_ASSERT_OFFSET(CursorArea, left, 0);
OA_ASSERT_OFFSET(CursorArea, top, 4);
OA_ASSERT_OFFSET(CursorArea, right, 8);
OA_ASSERT_OFFSET(CursorArea, bottom, 12);

/// The display supplies a writable target. A move covers both the previous
/// and the new area, a single draw or restore only the first.
struct CursorUpdate {
    PictureSurface target{};
    CursorArea first{};
    CursorArea second{};
};

struct CursorHooks {
    void* context{};
    /// Writes the screen column and row in pixels. Null ends a position query.
    void (*position)(void* context, int32_t& x, int32_t& y){};
    /// Returns the encoded bytes available at a picture's data reference.
    /// Null ends a draw that needs encoded rows.
    std::span<const uint8_t> (*runs)(void* context, oa_ref32 data){};
};

/// Trims both rectangles by the amount the destination extends outside the clip.
/// @param[in,out] source inclusive source rectangle
/// @param[in,out] destination inclusive destination rectangle
/// @param clip inclusive destination limits
void trim_to_clip(PictureRect& source, PictureRect& destination, const PictureRect& clip) noexcept;

/// Draws a keyed picture or its children, blending children that request it.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param leaf nonzero low byte draws the parent itself
/// @param access picture and surface access
/// @param display current display and palette tables
/// @param hooks picture store for encoded rows
void render_blit_frame_tree(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    uint32_t leaf,
    const PictureAccess& access,
    const CursorDisplay& display,
    const CursorHooks& hooks
) noexcept;

/// Copies a raw picture including its key or draws the children of a composite.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param access picture and surface access
/// @param display current display and palette tables
/// @param hooks picture store for encoded rows
void render_blit_radar_frame(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display,
    const CursorHooks& hooks
) noexcept;

/// Draws a lit picture, blending composite children through the alpha table.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param level light row for encoded pictures or transparent index for raw pixels
/// @param access picture and surface access
/// @param display current display and palette tables
/// @quirk A raw picture blends through the entire light table using the level as its key.
void draw_sprite_lit(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    int32_t level,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept;

/// Blends each picture pixel with its destination through the alpha table.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param access picture and surface access
/// @param display current display and palette tables
void render_blit_frame(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept;

/// Grays the destination under the nontransparent pixels of a raw picture.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param access picture and surface access
/// @param display current display and palette tables
void draw_sprite_gray(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept;

/// Clears alternate pixels under a raw picture in a checkerboard pattern.
/// @param[in,out] target destination surface
/// @param picture picture to draw
/// @param x hotspot column in pixels
/// @param y hotspot row in pixels
/// @param phase low bit selecting the checkerboard parity
/// @param access picture and surface access
void erase_sprite_dithered(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    int32_t phase,
    const PictureAccess& access
) noexcept;

/// Views the picture pixels as a surface with the same hotspot.
/// @param[in,out] surface surface to update
/// @param picture raw picture providing the pixels
/// @param access picture and surface access
void surface_from_sprite(
    PictureSurface& surface, const Picture& picture, const PictureAccess& access
) noexcept;

/// Restores the clip to the whole surface.
/// @param[in,out] surface surface to update
/// @param access picture and surface access
void reset_clip(PictureSurface& surface, const PictureAccess& access) noexcept;

/// Describes caller-owned pixels with a full clip and zero origin.
/// @param[in,out] surface surface to update
/// @param width columns in pixels
/// @param height rows in pixels
/// @param pitch bytes per row
/// @param pixels first row of the image
/// @param access picture and surface access
void init_surface(
    PictureSurface& surface,
    int32_t width,
    int32_t height,
    int32_t pitch,
    uint8_t* pixels,
    const PictureAccess& access
) noexcept;

/// Copies the four inclusive clip edges into the supplied rectangle.
/// @param surface surface to read
/// @param[out] out current clip in pixels
/// @param access picture and surface access
/// @return the address of the supplied rectangle
PictureRect*
surface_clip(const PictureSurface& surface, PictureRect& out, const PictureAccess& access) noexcept;

/// Stores inclusive clip edges without limiting them to the surface.
/// @param[in,out] surface surface to update
/// @param left first column
/// @param top first row
/// @param right last column
/// @param bottom last row
/// @param access picture and surface access
void set_surface_clip(
    PictureSurface& surface,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    const PictureAccess& access
) noexcept;

/// Copies an inclusive rectangle between two surfaces without clipping.
/// @param[in,out] target destination surface
/// @param source source pixels and stride
/// @param box inclusive source rectangle
/// @param position destination top left in pixels
/// @param access picture and surface access
void blit_rect(
    PictureSurface& target,
    const PictureSurface& source,
    const PictureRect& box,
    const PictureRect& position,
    const PictureAccess& access
) noexcept;

/// Draws alternating transparent and literal runs into an indexed surface.
///
/// @param[in,out] pixels destination bytes including row padding
/// @param pitch bytes per destination row
/// @param dst destination rectangle, already placed and clipped
/// @param rows encoded bytes from the first picture row
/// @param src inclusive picture rectangle in pixels
/// @quirk Left clipping consumes encoded bytes during the first transparent
/// run. The following literal can include bytes from the next row.
void render_blit_span_row(
    std::span<uint8_t> pixels,
    int32_t pitch,
    const PictureRect& dst,
    std::span<const uint8_t> rows,
    const PictureRect& src
) noexcept;

/// Copies the display's current pointer sample.
/// @param display current display
/// @param[out] sample receives the position and event data
void save_cursor_sample(const CursorDisplay& display, CursorSample& sample) noexcept;

/// Replaces the display's current pointer sample.
/// @param[in,out] display current display
/// @param sample position and event data to restore
void restore_cursor_sample(CursorDisplay& display, const CursorSample& sample) noexcept;

/// Draws the current pointer on the active surface unless hidden or updated separately.
/// @param display current display
/// @param access resolves the active surface, picture and pixels
/// @param hooks supplies encoded picture bytes
void draw_software_cursor(
    const CursorDisplay& display, const PictureAccess& access, const CursorHooks& hooks
) noexcept;

/// Hides the cursor and restores its background on the first hide.
/// @param[in,out] display current display and hide count
/// @param access resolves the active and saved surfaces and their pixels
void hide_software_cursor(CursorDisplay& display, const PictureAccess& access) noexcept;

/// Begins a cursor update without changing the supplied target.
/// @return one
[[nodiscard]] int32_t begin_cursor_update(PictureSurface&) noexcept;

/// Ends a cursor update covering one or two screen areas.
/// @return one
int32_t end_cursor_update(const PictureSurface&, const CursorArea&, const CursorArea*) noexcept;

/// Puts the saved pixels back on the screen when cursor updates are enabled.
/// @param display current display and saved position
/// @param access resolves the backing surface and pixels
/// @param[in,out] update screen target and affected area
/// @return zero when disabled or unavailable, otherwise the display update result
int32_t restore_cursor_background(
    const CursorDisplay& display, const PictureAccess& access, CursorUpdate& update
) noexcept;

/// Captures the screen under the pointer and draws the cursor.
/// @param[in,out] display current display and saved position
/// @param access resolves pictures, surfaces and pixels
/// @param hooks supplies the screen position and encoded picture bytes
/// @param[in,out] update screen target and affected area
/// @return zero when disabled or unavailable, otherwise the display update result
int32_t show_software_cursor(
    CursorDisplay& display,
    const PictureAccess& access,
    const CursorHooks& hooks,
    CursorUpdate& update
) noexcept;

/// Moves the cursor, preserving the background where the two positions overlap.
/// @param[in,out] display current display and saved position
/// @param access resolves pictures, surfaces and pixels
/// @param hooks supplies the screen position and encoded picture bytes
/// @param[in,out] update screen target and the old and new areas
/// @return zero when disabled or unavailable, otherwise the display update result
int32_t render_blit_image_block(
    CursorDisplay& display,
    const PictureAccess& access,
    const CursorHooks& hooks,
    CursorUpdate& update
) noexcept;

/// Supplies a named block with initialized flag bytes, releasable with free.
using SurfaceAllocator = void* (*)(void*, const char* name, std::size_t bytes);

/// Makes a memory surface and pixels in one allocation without clearing its rows.
/// @param name allocation label
/// @param width nonnegative width in pixels
/// @param height nonnegative height in pixels
/// @param access supplies a reference for the first row
/// @param allocate allocates the header and pixels together
/// @param context allocator state
/// @return the header of the owned block, or null on allocation failure
[[nodiscard]] PictureSurface* create_surface(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
);

/// Releases a memory surface and the pixels allocated with it in a single block.
/// @param surface start of a malloc block, a non-memory surface or null
/// @return whether the block was released
bool release_picture_surface(PictureSurface* surface) noexcept;

/// Lists the picture operations that still need special handling.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> pending_render_core_01() noexcept;

} // namespace oa::kingdoms::present::core
