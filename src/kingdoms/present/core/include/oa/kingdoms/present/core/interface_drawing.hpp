// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Marker lines, indicator quads and reusable brush colours.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/core/picture_points.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <span>

namespace oa::kingdoms::present::core {

class ImageBuffers;

#pragma pack(push, 1)

/// A block in ImageBuffers. End and capacity are byte positions relative
/// to begin. Only begin is used to resolve the block.
struct HandlerArray {
    uint8_t mark{};
    uint8_t reserved[3]{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 capacity{};
};

/// A cursor index selects one of 32 slots, including the default cursor.
inline constexpr int32_t cursor_slots = 32;

/// One brush table entry. Free entries retain their previous colour.
struct BrushColor {
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
    uint8_t available{};
};

/// One screen corner with a diffuse colour and texture coordinates.
using HandlerVertex = KingdomsDrawVertex;

#pragma pack(pop)

OA_ASSERT_SIZE(HandlerArray, 16);
OA_ASSERT_OFFSET(HandlerArray, mark, 0);
OA_ASSERT_OFFSET(HandlerArray, reserved, 1);
OA_ASSERT_OFFSET(HandlerArray, begin, 4);
OA_ASSERT_OFFSET(HandlerArray, end, 8);
OA_ASSERT_OFFSET(HandlerArray, capacity, 12);
OA_ASSERT_SIZE(BrushColor, 5);
OA_ASSERT_OFFSET(BrushColor, red, 0);
OA_ASSERT_OFFSET(BrushColor, green, 1);
OA_ASSERT_OFFSET(BrushColor, blue, 2);
OA_ASSERT_OFFSET(BrushColor, alpha, 3);
OA_ASSERT_OFFSET(BrushColor, available, 4);

using HandlerQuad = std::array<HandlerVertex, 4>;

/// Renderer operations. Each missing operation ends the program when used.
struct HandlerDrawHooks {
    void* context{};
    /// Gets the current holder, creating it on first use.
    KingdomsDrawHolder& (*holder)(void*){};
    /// Locks the holder, increments its use count and returns its backend.
    oa_ref32 (*acquire)(void*, KingdomsDrawHolder&){};
    /// Queries a dimension of the backend's smallest texture in pixels.
    int32_t (*query_value)(void*, oa_ref32 backend, int32_t selector){};
    /// Registers borrowed pixels on the backend and returns a surface handle.
    oa_ref32 (*bind_surface)(
        void*,
        oa_ref32 backend,
        int32_t format,
        int32_t width,
        int32_t height,
        std::span<const uint16_t> pixels,
        int32_t flags
    ){};
    /// Changes the backend's blend rule.
    void (*set_state)(void*, oa_ref32 backend, int32_t state){};
    /// Draws the handle with four clockwise corners starting at the top left.
    void (*blit_sprite)(void*, oa_ref32 backend, oa_ref32 handle, const HandlerQuad& vertices){};
    /// Releases the backend's surface and clears the handle.
    void (*release_surface)(void*, oa_ref32 backend, oa_ref32& handle){};
    /// Decrements the holder's use count and unlocks it.
    void (*leave)(void*, KingdomsDrawHolder&){};
    /// Sets the texture binding for an untextured line. Required for lines.
    void (*bind)(void*, oa_ref32 backend, int32_t stage, oa_ref32 texture){};
    /// Sends one primitive batch to the active backend. Required for lines.
    void (*lines)(void*, oa_ref32 backend, int32_t primitive, std::span<const HandlerVertex>){};
    /// Optional. Hands over the 16.16 map places of what the next call draws, one
    /// for each of its vertices, for a view from another side.
    void (*places)(void*, std::span<const KingdomsPoint> points){};
};

/// Fills a battle rectangle with the minimum texture in the active display.
/// @param draw renderer and surface operations
/// @param rect pixel coordinates of opposite corners
/// @param colour packed ARGB, with the high bit selecting opacity
void ui_hud_draw_cell_quad(const HandlerDrawHooks& draw, const PictureRect& rect, uint32_t colour);

/// Sends a pair of untextured vertices for the drag marker.
/// @param draw renderer, texture binding and primitive submission
/// @param from drag origin in pixels
/// @param to pointer in pixels
/// @param colour packed ARGB
void render_draw_marker_line(
    const HandlerDrawHooks& draw, PicturePoint from, PicturePoint to, uint32_t colour
);

/// The interface supplies the call table references for each lifetime stage.
struct HandlerTables {
    oa_ref32 base{};
    oa_ref32 cursor_interface{};
    oa_ref32 cursor{};
    oa_ref32 brush{};
};

/// Holds the brush colours used for interface fills.
struct BrushHandler {
    KingdomsBrushHandler& record;
    ImageBuffers& buffers;
    HandlerTables tables{};

    /// Creates an empty table of colours.
    /// @return the initialized brush handler
    KingdomsBrushHandler& construct();

    /// Releases the colour table and restores the base handler.
    void destroy();

    /// Reuses the first free slot or appends a colour.
    /// @param red red intensity, 0 to 255
    /// @param green green intensity, 0 to 255
    /// @param blue blue intensity, 0 to 255
    /// @param alpha opacity, 0 to 255
    /// @return the slot index or -1 for zero opacity
    [[nodiscard]] int32_t alloc_color(uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha);

    /// Marks a live colour available for reuse.
    /// @param index brush slot, ignored if invalid
    void free_color(int32_t index);
};

} // namespace oa::kingdoms::present::core
