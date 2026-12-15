// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Camera, presets and order outlines.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>

#include <span>
#include <string_view>

namespace oa::kingdoms::present::view {

#pragma pack(push, 1)

/// Four bookmark origins and the byte marking each occupied slot.
struct CameraPresets {
    int32_t x[4]{};
    int32_t z[4]{};
    uint8_t used[4]{};
};

/// The part of the order drawing frame through its pixel origin.
struct OrderFrame {
    uint8_t before_origin[44]{};
    int32_t x{};
    int32_t z{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CameraPresets, 36);
OA_ASSERT_OFFSET(CameraPresets, x, 0);
OA_ASSERT_OFFSET(CameraPresets, z, 16);
OA_ASSERT_OFFSET(CameraPresets, used, 32);
OA_ASSERT_SIZE(OrderFrame, 52);
OA_ASSERT_OFFSET(OrderFrame, before_origin, 0);
OA_ASSERT_OFFSET(OrderFrame, x, 44);
OA_ASSERT_OFFSET(OrderFrame, z, 48);

/// Services for the large screenshot command. Missing calls stop play when reached.
struct ScreenshotHooks {
    void* context{};
    /// Reads a signed decimal argument from the command, returning the fallback if absent.
    int32_t (*integer)(
        void*, const sim::ai::profile::ProfileTokens&, int32_t index, int32_t fallback
    ){};
    /// Borrows a word from the command or returns the fallback when absent.
    const char* (*word)(
        void*, const sim::ai::profile::ProfileTokens&, int32_t index, const char* fallback
    ){};
    /// Creates the directory and any missing parents.
    void (*create_directories)(void*, const char* path){};
    /// Writes the numbered bitmap in tiles and restores the camera and display before returning.
    void (*write_tiled_bmp)(
        void*,
        const char* path,
        const char* prefix,
        int32_t x,
        int32_t z,
        int32_t width,
        int32_t height
    ){};
};

/// Captures a centred map rectangle, then samples the display clock.
/// @param[in,out] game map bounds, view, base directory and last clock sample
/// @param command words including the command itself, then width and height or all
/// @param columns visible width in cells
/// @param rows visible height in cells
/// @param display current time scale
/// @param clock elapsed time source
/// @param hooks command words, directory creation and tile writer
void render_write_screenshot(
    KingdomsGame& game,
    const sim::ai::profile::ProfileTokens& command,
    int32_t columns,
    int32_t rows,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const ScreenshotHooks& hooks
);

/// Clears the camera state for a new match.
/// @param[in,out] game match whose focus, presets, view, shake and hold are reset
void render_zero_camera_block(KingdomsGame& game) noexcept;

/// Places the saved camera immediately, then restores its occupied bookmarks.
/// @param[in,out] game current origin for missing coordinates and destination for the saved views
/// @param[in,out] saved saved game whose Camera account is selected
/// @param hooks immediate view placement, required even if both coordinates are absent
void render_load_camera_presets(
    KingdomsGame& game, oa::data::save_bank::Bank& saved, const sim::map::ViewShiftHooks& hooks
);

/// Saves the current origin and occupied bookmarks, leaving unused keys alone.
/// @param game match holding the camera
/// @param[in,out] saved saved game whose Camera account receives the positions
void render_save_camera_presets(const KingdomsGame& game, oa::data::save_bank::Bank& saved);

/// Order drawing operations. Missing calls stop play when reached.
struct OutlineHooks {
    void* context{};
    /// Tests a fixed point against the view, returning a full word of zero or one.
    int32_t (*visible)(void*, const sim::map::CellPoint&){};
    /// Resolves the order's bound unit for its selection colour.
    const KingdomsUnit& (*unit)(void*, oa_ref32){};
    /// Returns the screen edge bits for a pixel, with inclusive maxima.
    uint32_t (*outcode)(void*, int32_t x, int32_t y){};
    /// Borrows the drawing holder, locks its backend and releases it after drawing.
    core::HandlerDrawHooks draw{};
    /// Sets the backend's drawing state before clipping.
    void (*state)(void*, oa_ref32 backend, uint32_t mode, uint32_t value){};
    /// Submits the visible segments while the holder is locked.
    void (*submit)(
        void*, oa_ref32 backend, uint32_t primitive, std::span<const core::HandlerVertex> vertices
    ){};
};

/// Draws the visible edges of an order rectangle with a one-pixel inset.
/// @param frame pixel origin for the projected corners
/// @param order bound unit and two fixed-point endpoints
/// @param[out] middle midpoint in 16.16 units, also written when both endpoints are hidden
/// @param width inclusive right edge in pixels
/// @param height inclusive bottom edge in pixels
/// @param hooks visibility, unit lookup, clipping and drawing services
void render_draw_clipped_beam(
    const OrderFrame& frame,
    const sim::orders::KingdomsOrder& order,
    sim::map::CellPoint& middle,
    int32_t width,
    int32_t height,
    const OutlineHooks& hooks
);

/// Lists the camera, presets and order outlines routines without bodies.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> camera_not_implemented() noexcept;

} // namespace oa::kingdoms::present::view
