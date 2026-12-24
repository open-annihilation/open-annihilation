// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Camera, presets and order outlines.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/kingdoms/present/core/render_core_05.hpp"
#include "oa/kingdoms/present/core/render_core_07.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/map/minimap.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::view {

/// Starts a camera shake or combines it with the active impact.
/// @param[in,out] game match holding the camera shake
/// @param no_shake nonzero when the player has disabled shaking
/// @param magnitude amplitude to add on both axes
/// @param duration requested lifetime in ticks
void console_blend_saved_point(
    KingdomsGame& game, uint8_t no_shake, int32_t magnitude, int32_t duration
) noexcept;

/// Checks the inclusive viewport after projecting height in fixed point.
/// @param game camera origin and dimensions in pixels
/// @param point world coordinates in 16.16
/// @return true for a point on or inside the four edges
[[nodiscard]] bool
console_test_point_in_view(const KingdomsGame& game, const sim::map::CellPoint& point) noexcept;

#pragma pack(push, 1)

/// Four bookmark origins and the byte marking each occupied slot.
struct CameraPresets {
    int32_t camera_slot_x[4]{};
    int32_t camera_slot_y[4]{};
    uint8_t camera_slot_valid[4]{};
};

/// The part of the order drawing frame through its pixel origin.
struct OrderFrame {
    uint8_t before_origin[44]{};
    int32_t x{};
    int32_t z{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(CameraPresets, 36);
OA_ASSERT_OFFSET(CameraPresets, camera_slot_x, 0);
OA_ASSERT_OFFSET(CameraPresets, camera_slot_y, 16);
OA_ASSERT_OFFSET(CameraPresets, camera_slot_valid, 32);
OA_ASSERT_SIZE(OrderFrame, 52);
OA_ASSERT_OFFSET(OrderFrame, before_origin, 0);
OA_ASSERT_OFFSET(OrderFrame, x, 44);
OA_ASSERT_OFFSET(OrderFrame, z, 48);

/// Projects an order mark or beam endpoint relative to the drawing frame.
/// @param point world position in 16.16 units
/// @param frame pixel origin of the order overlay
/// @return screen pixel before clipping
[[nodiscard]] core::PicturePoint
project_order_point(sim::map::CellPoint point, const OrderFrame& frame) noexcept;

/// Radar access for camera placement. The match owns the widget.
struct ViewRadarHooks {
    void* context{};
    /// Retrieves the radar and projects the clamped origin onto its fitted picture.
    /// Required for an immediate move. The target still holds its previous coordinates.
    void (*refresh)(void* context, const KingdomsGame& game){};
};

/// Clamps the visible map origin and updates the radar marker.
/// @param[in,out] game current camera, map size and viewport dimensions in pixels
/// @param hooks radar access for the current match
void render_clamp_view_origin(KingdomsGame& game, const ViewRadarHooks& hooks);

/// Clamps the glide target without moving the visible map.
/// @param[in,out] game target, map size and viewport dimensions in pixels
void render_clamp_view_target(KingdomsGame& game) noexcept;

/// Moves the camera now or sets its next glide target.
/// @param[in,out] game active camera and map dimensions
/// @param x requested horizontal origin in pixels
/// @param y requested vertical origin in pixels
/// @param glide zero for an immediate move, nonzero for a new target only
/// @param hooks radar access for the current match
void render_set_view_or_target(
    KingdomsGame& game, int32_t x, int32_t y, int32_t glide, const ViewRadarHooks& hooks
);

/// Releases any timed point, tracked shot and tracked unit.
/// @param[in,out] game match holding the focus slots
void render_clear_view_focus(KingdomsGame& game) noexcept;

/// The live display and input services used for manual camera movement.
struct ViewScrollHooks {
    void* context{};
    /// Gets the display containing the latest game cursor sample.
    const present::core::CursorDisplay& (*display)(void*){};
    /// Writes the current desktop pointer coordinates, including outside the game window.
    void (*position)(void*, int32_t& x, int32_t& y){};
    /// Returns the handle of the window with keyboard focus.
    oa_ref32 (*focus)(void*){};
    /// Checks whether the open windows allow battle scrolling.
    bool (*allowed)(void*){};
    /// Checks one arrow key by its game control code.
    bool (*key)(void*, int32_t code){};
};

/// Moves the view with the screen edges and held arrows, dropping follow on movement.
/// @param[in,out] game match holding the clock step, window handle and camera
/// @param speed scroll speed in pixels per clock unit
/// @param width display width in pixels
/// @param height display height in pixels
/// @param hooks cursor, focus, desktop and key services
/// @param radar radar refresh for an immediate move
void render_edge_scroll_view(
    KingdomsGame& game,
    int32_t speed,
    int32_t width,
    int32_t height,
    const ViewScrollHooks& hooks,
    const ViewRadarHooks& radar
);

/// Centres the camera or its glide target on a projected world point.
/// @param[in,out] game match holding the origin and viewport
/// @param point position in 16.16 world units
/// @param glide zero for an immediate move
/// @param hooks current radar projection
void render_center_view_on_point(
    KingdomsGame& game, sim::map::CellPoint point, int32_t glide, const ViewRadarHooks& hooks
);

/// Moves the view to a report's unit.
struct ReportViewHooks {
    /// Moves the view or its glide target to a pixel column and row. Null is fatal.
    decltype(&sim::map::map_shift_point_by_half_map) shift{sim::map::map_shift_point_by_half_map};
    /// Where the moved view is placed.
    sim::map::ViewShiftHooks place{};
};

/// Glides the view to the unit of the oldest report not yet visited.
///
/// The reports from the oldest kept to the newest are tried in turn. A report
/// already visited, one that names no unit, one whose unit lies outside the
/// match's units and one whose unit is dead are passed over. The first other
/// one is marked visited and current, and the view glides to its unit's pixel
/// column and row, without the unit's height.
/// @param[in,out] game the report list and the view
/// @param units match unit slots from unit_array_begin, including inactive slots
/// @param hooks the view move
/// @return 1 when the view moved, 0 when no report qualified
uint32_t render_center_view_on_message_unit(
    KingdomsGame& game, std::span<const KingdomsUnit> units, const ReportViewHooks& hooks
);

/// Moves to the next report's unit, starting the reports again once all are visited.
///
/// No report stays current. When no report is left unvisited, every report
/// is marked unvisited and the search runs again.
/// @param[in,out] game the report list and the view
/// @param units match unit slots from unit_array_begin, including inactive slots
/// @param hooks the view move
void render_center_view_on_last_report(
    KingdomsGame& game, std::span<const KingdomsUnit> units, const ReportViewHooks& hooks
);

/// Applies the active shake, drawing once per axis before reducing its lifetime.
/// @param[in,out] game match holding the camera and shake parameters
/// @param[in,out] seed state shared with the match's other 15-bit draws
void render_shake_view(KingdomsGame& game, uint32_t& seed) noexcept;

/// Follows the held point, tracked shot or live unit and refreshes the radar.
/// @param[in,out] game camera, unit address relative to unit_array_begin and one-based shot slot
/// @param units match unit slots including inactive slots
/// @param shots match shot slots
/// @param[in,out] seed state shared with the match's other 15-bit draws
/// @param hooks current radar projection
void render_chase_focus(
    KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    std::span<const KingdomsShot> shots,
    uint32_t& seed,
    const ViewRadarHooks& hooks
);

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

/// Saves the visible origin, replacing any previous bookmark in the slot.
/// @param[in,out] game current camera and its four saved origins
/// @param slot zero-based index in the range 0 to 3
void render_store_camera_preset(KingdomsGame& game, int32_t slot) noexcept;

/// Reads one saved origin, or nothing for an empty or out-of-range slot.
/// @param game current camera and its four saved origins
/// @param slot zero-based index in the range 0 to 3
/// @return the saved origin's column and row
[[nodiscard]] std::optional<std::array<int32_t, 2>>
render_camera_preset(const KingdomsGame& game, int32_t slot);

/// Returns to an occupied bookmark. An unused slot leaves tracking intact.
/// @param[in,out] game current camera, focus and saved origins
/// @param slot zero-based index in the range 0 to 3
/// @param hooks updates the radar when the camera is placed
void render_restore_saved_view(KingdomsGame& game, int32_t slot, const ViewRadarHooks& hooks);

/// Handles MapBookmarkStore for one of the four numbered positions.
/// @param command tokenised command
/// @param[in,out] game match holding the camera
/// @param hooks integer token reader and selection cue
void sim_command_select_group(
    void* command, KingdomsGame& game, const sim::ai::knowledge::SquadCommandHooks& hooks
);

/// Handles MapBookmarkRetrieve. A valid number sounds the cue even for an empty slot.
/// @param command tokenised command
/// @param[in,out] game match holding the camera
/// @param hooks integer token reader and selection cue
/// @param radar updates the radar when the view changes
void sim_command_add_group(
    void* command,
    KingdomsGame& game,
    const sim::ai::knowledge::SquadCommandHooks& hooks,
    const ViewRadarHooks& radar
);

/// Where a recalled bookmark is placed, supplied by the caller.
struct SavedViewPlace {
    void* context{};
    /// Places the view's top-left corner at a whole map pixel.
    void (*place)(void* context, int32_t x, int32_t z){};
};

/// Handles MapBookmarkRetrieve through the caller's placement. A valid number
/// sounds the cue even for an empty slot, which places nothing.
/// @param command tokenised command
/// @param[in,out] game match holding the camera
/// @param hooks integer token reader and selection cue
/// @param place where an occupied slot is placed
void sim_command_recall_saved_view(
    void* command,
    KingdomsGame& game,
    const sim::ai::knowledge::SquadCommandHooks& hooks,
    const SavedViewPlace& place
);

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
    /// Borrows the drawing holder, locks its backend and releases it after drawing.
    core::HandlerDrawHooks draw{};
    /// Sets the backend's drawing state before clipping.
    void (*state)(void*, oa_ref32 backend, uint32_t mode, uint32_t value){};
    /// Submits the visible segments while the holder is locked.
    void (*submit)(
        void*, oa_ref32 backend, uint32_t primitive, std::span<const core::HandlerVertex> vertices
    ){};
    /// The box keeps its corners past the window's edges, for a turned view,
    /// which shows the map there too.
    bool whole{};
};

/// Four sides with two pairs of vertices each.
using OutlineVertices = std::array<core::HandlerVertex, 16>;

/// Builds the visible line pairs in top, right, bottom, left order.
/// @param box opposite corners in either order
/// @param max_x inclusive last column, any signed 32-bit value
/// @param max_y inclusive last row, any signed 32-bit value
/// @param outer colour of the first pair on each side
/// @param inner colour of the pair inset by one pixel
/// @param[out] vertices storage for the line list
/// @return the occupied prefix of vertices
[[nodiscard]] std::span<const core::HandlerVertex> clipped_outline(
    core::PictureRect box,
    int32_t max_x,
    int32_t max_y,
    uint32_t outer,
    uint32_t inner,
    OutlineVertices& vertices
) noexcept;

/// Draws the visible edges of an order rectangle with a one-pixel inset.
/// @param frame pixel origin for the projected corners
/// @param order bound unit and two fixed-point endpoints
/// @param[out] middle midpoint in 16.16 units, also written when both endpoints are hidden
/// @param width inclusive right edge in pixels
/// @param height inclusive bottom edge in pixels
/// @param hooks visibility, unit lookup and drawing services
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
