// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Terrain and path overlays and the battle desktop's scroll gate.
#pragma once

#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/map/search_records.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// Names this part of the battle display still has to implement.
/// @return the remaining names
[[nodiscard]] std::span<const std::string_view> not_implemented_footprints() noexcept;

#pragma pack(push, 1)

/// One projected corner in screen pixels.
struct ScreenPoint {
    int32_t x{};
    int32_t y{};
};

OA_ASSERT_SIZE(ScreenPoint, 8);
OA_ASSERT_OFFSET(ScreenPoint, x, 0);
OA_ASSERT_OFFSET(ScreenPoint, y, 4);
#pragma pack(pop)

/// Clockwise from the upper left.
using CellQuad = std::array<ScreenPoint, 4>;
using CellHeights = std::array<uint8_t, 4>;
OA_ASSERT_SIZE(CellQuad, 32);
OA_ASSERT_SIZE(CellHeights, 4);

/// One vertex of a contour triangle.
struct ContourPoint {
    ScreenPoint pixel{};
    int32_t height{}; ///< in 256ths of a height unit
};

/// Drawing operations on the current surface. Missing operations end the program when used.
struct OverlayHooks {
    void* context{};
    /// Draws from the first pixel to the second with the full ARGB color.
    void (*line)(void*, ScreenPoint, ScreenPoint, uint32_t){};
    /// Fills four projected corners with one palette index, shifting the corners to the
    /// bounding box origin when drawing through an intermediate surface.
    void (*polygon)(void*, CellQuad&, uint8_t){};
    /// Fills the rectangle between opposite corners with the full ARGB color.
    void (*box)(void*, ScreenPoint, ScreenPoint, uint32_t){};
};

/// The surface palette has red in the low byte, then green and blue.
/// Step and phase are in 256ths of a height unit. A zero step disables contours.
struct CellDisplay {
    const KingdomsGame& game;
    std::span<const uint32_t> palette{};
    int32_t step{};
    int32_t phase{};
    OverlayHooks draw{};
};

/// The movement class's grid and the class words it owns, eight rows per word.
struct MovementGrid {
    sim::map::SightWindow window{};
    std::span<const uint32_t> words{};
};

/// Arrays resolved by the owner for this frame. Units and definitions are indexed
/// by id, movement grids by one-based slot. The sight words cover all seats.
/// The line-of-sight bytes belong to the periodic seat.
struct CellOverlay {
    std::span<const sim::map::MapPlot> plots{};
    uint8_t mode{};
    int32_t view_columns{};
    int32_t screen_height{};
    std::span<const uint8_t> visibility{};
    const sim::map::PathSearch* search{};
    std::span<const sim::map::SearchCell> cells{};
    std::span<const uint16_t> sight{};
    uint16_t first_unit{}; ///< first id of the local seat
    uint16_t last_unit{};  ///< last id, inclusive
    std::span<const KingdomsUnit> units{};
    std::span<const KingdomsUnitDef> definitions{};
    std::span<const MovementGrid> grids{};
};

/// Projects a world position onto the ground in the battle view.
///
/// @param game map dimensions and camera origin in pixels
/// @param plots terrain cells in row order
/// @param point position in 16.16 world units
/// @return screen pixel after subtracting half the ground height, rounded down
/// @quirk Off the map the height is -1, raising the screen y coordinate by one.
[[nodiscard]] ScreenPoint ui_hud_project_ground(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const sim::map::CellPoint& point
);

/// Projects a whole map coordinate onto the ground in the battle view.
///
/// @param game map dimensions and camera origin in pixels
/// @param plots terrain cells in row order
/// @param x horizontal world coordinate in pixels
/// @param z vertical map coordinate in pixels
/// @return the projected screen pixel
[[nodiscard]] ScreenPoint ui_hud_project_path_point(
    const KingdomsGame& game, std::span<const sim::map::MapPlot> plots, int32_t x, int32_t z
);

/// Draws descending contour lines inside a triangle.
///
/// @param display palette, sea level, positive contour step, phase and drawing operations
/// @param a first corner
/// @param b second corner
/// @param c center of the cell
/// @quirk A level at the top vertex draws even a zero-length line. The lowest level is excluded.
void ui_hud_trace_cell_span(
    const CellDisplay& display, ContourPoint a, ContourPoint b, ContourPoint c
);

/// Draws the contours of a cell as four triangles in clockwise order.
///
/// @param display palette, sea level, positive contour step, phase and drawing operations
/// @param quad projected cell in pixels
/// @param heights corresponding corner heights
void ui_hud_walk_cell_row(
    const CellDisplay& display, const CellQuad& quad, const CellHeights& heights
);

/// Draws path, occupancy or sight markings and then contours for each cell.
///
/// @param display camera, terrain dimensions, palette, contour settings and drawing operations
/// @param overlay resolved grids and view limits for this frame
/// @quirk The first row entirely below the screen is drawn before the walk stops.
void ui_hud_draw_footprint_cells(const CellDisplay& display, const CellOverlay& overlay);

/// Desktop synchronization. Each missing operation ends the program when used.
struct ScrollHooks {
    void* context{};
    /// Gets the full reference of the shared interface lock.
    oa_ref32 (*mutex)(void*){};
    /// Enters the given lock, increments its nesting depth and returns its stored word.
    uint32_t (*acquire)(void*, oa_ref32){};
    /// Returns the root and the store resolving its top-level window range while locked.
    gui::DesktopRecords (*root)(void*){};
    /// Leaves the given lock once, releasing it at depth zero.
    void (*release)(void*, oa_ref32){};
};

/// Enters the interface lock and stores its current word.
///
/// @param[out] slot destination of the lock's word
/// @param hooks interface lock operations
/// @return the same destination
uint32_t& ui_hud_acquire_desktop_lock(uint32_t& slot, const ScrollHooks& hooks);

/// Checks whether the battle view may scroll past the open windows.
///
/// @param hooks interface lock and desktop access
/// @return true if every visible top-level window belongs to the battle display
[[nodiscard]] bool ui_hud_pick_end_banner(const ScrollHooks& hooks);

} // namespace oa::kingdoms::ui::hud
