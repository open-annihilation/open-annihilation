// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Flat interface rectangles, animated cursors and reusable brush colours.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/core/ui.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"

#include <array>
#include <cstdint>
#include <iosfwd>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

class ImageBuffers;

/// Lists the graphics, cursor and brush routines still waiting for a body.
/// @return an empty list
[[nodiscard]] std::span<const std::string_view> pending_render_core_07() noexcept;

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

/// A cursor animation owns both names and a list of image slot numbers.
struct CursorSlot {
    oa_ref32 path{};
    oa_ref32 sequence{};
    uint32_t references{};
    int32_t frame{};
    HandlerArray frames{};
};

/// A cursor index selects one of 32 slots, including the default cursor.
inline constexpr int32_t cursor_slots = 32;

/// The complete storage following the cursor's call table.
struct CursorData {
    CursorSlot slots[cursor_slots]{};
    oa_ref32 images{};
    uint8_t alternate_draw{};
    int32_t fallback{};
    int32_t active{};
    int32_t ticks_left{};
};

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
OA_ASSERT_SIZE(CursorSlot, 32);
OA_ASSERT_OFFSET(CursorSlot, path, 0);
OA_ASSERT_OFFSET(CursorSlot, sequence, 4);
OA_ASSERT_OFFSET(CursorSlot, references, 8);
OA_ASSERT_OFFSET(CursorSlot, frame, 12);
OA_ASSERT_OFFSET(CursorSlot, frames, 16);
OA_ASSERT_SIZE(CursorData, 1041);
OA_ASSERT_OFFSET(CursorData, slots, 0);
OA_ASSERT_OFFSET(CursorData, images, 1024);
OA_ASSERT_OFFSET(CursorData, alternate_draw, 1028);
OA_ASSERT_OFFSET(CursorData, fallback, 1029);
OA_ASSERT_OFFSET(CursorData, active, 1033);
OA_ASSERT_OFFSET(CursorData, ticks_left, 1037);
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

/// Draws the interface's plain grey shapes.
struct GraphicsHandler {
    const KingdomsGraphicsHandler& record;
    HandlerDrawHooks draw{};

    /// Draws a two-pixel frame outside the rectangle when graphics are open.
    /// @param x left pixel
    /// @param y top pixel
    /// @param width interior width in pixels
    /// @param height interior height in pixels
    void draw_frame(int32_t x, int32_t y, int32_t width, int32_t height) const;

    /// Fills a rectangle even when the graphics handler is closed.
    /// @param x left pixel
    /// @param y top pixel
    /// @param width width in pixels
    /// @param height height in pixels
    void fill_quad(int32_t x, int32_t y, int32_t width, int32_t height) const;
};

/// Image operations for a bound cursor. A missing operation ends the program on use.
struct CursorImageHooks {
    void* context{};
    /// Queries the signed frame count for the prefixed path and sequence.
    int32_t (*load_joined)(
        void*, oa_ref32 images, const char* path, const char* sequence, int32_t flags
    ){};
    /// Acquires an image slot and returns its index or -1.
    int32_t (*load)(
        void*, oa_ref32 images, const char* path, const char* sequence, int32_t frame, int32_t flags
    ){};
    /// Drops an image reference. An invalid index has no effect.
    void (*release)(void*, oa_ref32 images, int32_t index){};
};

/// The interface supplies the call table references for each lifetime stage.
struct HandlerTables {
    oa_ref32 base{};
    oa_ref32 cursor_interface{};
    oa_ref32 cursor{};
    oa_ref32 brush{};
};

/// Owns the cursor handler's names and frame lists in the interface's buffers.
struct CursorInterface {
    KingdomsCursorHandler& record;
    ImageBuffers& buffers;
    HandlerTables tables{};

    /// Initializes all cursor slots with empty names and clears both selections.
    /// @return the initialized cursor handler
    KingdomsCursorHandler& construct();
};

/// Manages the cursor animation selected over the game and interface.
struct CursorHandler : CursorInterface {
    CursorImageHooks images{};

    /// Releases live images and names in slot order, then frame lists in reverse.
    void destroy();

    /// Retains a matching cursor or loads all frames into the first unused slot.
    /// @param path animation file name, or null
    /// @param sequence animation name, or null
    /// @return the slot index or -1 for a missing name or full table
    /// @quirk Two empty names can match an unused slot.
    [[nodiscard]] int32_t load(const char* path, const char* sequence);

    /// Drops a reference and clears the names and frames at the last release.
    /// @param index cursor slot, ignored if unused or outside the table
    void release(int32_t index);

    /// Retains a loaded animation without loading any new images.
    /// @param index cursor slot, ignored if unused or outside the table
    void add_ref(int32_t index);

    /// Reads two counted names and loads the cursor they identify.
    /// @param[in,out] input stream at the entry version
    /// @return the slot index or -1 if the entry cannot be loaded
    [[nodiscard]] int32_t read_entry(std::istream& input);

    /// Writes the counted names or two zero lengths and flushes the line.
    /// @param[out] output destination stream
    /// @param index cursor slot
    void write_entry(std::ostream& output, int32_t index) const;

    /// Selects a loaded cursor in preference to the fallback.
    /// @param index cursor slot or -1 to restore the fallback
    void set_active(int32_t index);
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

    /// Fills a rectangle with a live colour and restores copy drawing.
    /// @param x left pixel
    /// @param y top pixel
    /// @param width width in pixels
    /// @param height height in pixels
    /// @param index brush slot
    /// @param half_blend use the half blend for opacity 128
    /// @param draw renderer operations
    void fill_rect(
        int32_t x,
        int32_t y,
        int32_t width,
        int32_t height,
        int32_t index,
        bool half_blend,
        const HandlerDrawHooks& draw
    ) const;

    /// Marks a live colour available for reuse.
    /// @param index brush slot, ignored if invalid
    void free_color(int32_t index);

    /// Reads a numeric or character colour and allocates a brush.
    /// @param[in,out] input stream at the colour version
    /// @return the brush index or -1 for an invalid or transparent colour
    [[nodiscard]] int32_t read_color(std::istream& input);

    /// Writes a numeric colour in opacity, red, green, blue order and flushes.
    /// @param[out] output destination stream
    /// @param index brush slot, with an invalid slot written as transparent black
    void write_color(std::ostream& output, int32_t index) const;
};

} // namespace oa::kingdoms::present::core
