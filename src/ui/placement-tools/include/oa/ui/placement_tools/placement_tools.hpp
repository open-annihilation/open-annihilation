// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a click snaps to and where the buildings of a drawn line, ring or grid
// go (ui.click-snap, ui.build-tools, ui.grid-build). Both games use them: a
// map cell is 16 pixels in each.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace oa::ui::placement_tools {

/// The most cells a click snap may move a click (ui.click-snap).
inline constexpr int32_t click_snap_radius_limit = 9;

/// Returns the radius a click snap searches with: the player's setting held
/// to 0 and to the profile's maximum (and click_snap_radius_limit).
///
/// @param setting the player's radius, in cells
/// @param maximum the profile's maximum, in cells
/// @return the radius, 0 for no snap
[[nodiscard]] int32_t click_snap_radius(int32_t setting, int32_t maximum) noexcept;

/// Scores a cell a click snap may move to: how many of the footprint's cells
/// it would put on what the snap looks for; 0 or less leaves it out.
using SnapScore = std::function<int32_t(int32_t cell_x, int32_t cell_z)>;

/// Finds the cell a click snaps to.
///
/// Every cell within `radius` of `cell` along each axis is scored; of those
/// that score above 0, the highest scores win, and of them the one whose
/// middle lies nearest the cursor. Ties keep the first, the cells taken
/// column by column from the most negative offset.
///
/// @param cell the cell under the cursor (the footprint's middle)
/// @param radius cells searched each way
/// @param cursor_x the cursor's map x, in pixels
/// @param cursor_z the cursor's map z, in pixels
/// @param score the cell's score
/// @return the cell, and its score; nothing when no cell scores
[[nodiscard]] std::optional<std::array<int32_t, 3>> snap_cell(
    std::array<int32_t, 2> cell,
    int32_t radius,
    double cursor_x,
    double cursor_z,
    const SnapScore& score
);

/// Returns the first offset of a footprint's cells from its middle cell:
/// minus half the size, truncated.
///
/// @param size the footprint's cells along the axis
/// @return the offset
[[nodiscard]] int32_t footprint_first_offset(int32_t size) noexcept;

/// Returns the last offset of a footprint's cells from its middle cell.
///
/// @param size the footprint's cells along the axis
/// @return the offset; below the first for an empty footprint
[[nodiscard]] int32_t footprint_last_offset(int32_t size) noexcept;

/// The most extra cells the line and ring build tools leave between
/// buildings (ui.build-tools).
inline constexpr int32_t build_tool_spacing_limit = 10;
/// The most buildings a line lays past its first.
inline constexpr int32_t build_line_step_limit = 999;

/// One building a line or ring lays: the map pixel a build click would be
/// made at, as the game keeps it in 16 bits.
struct BuildSlot {
    int16_t x{};
    int16_t z{};
    /// Compares both coordinates.
    bool operator==(const BuildSlot&) const = default;
};

/// The axis a line advances whole buildings along; the other moves a cell
/// at a time.
enum class LineAxis : uint8_t {
    across = 1, ///< along x
    down = 2,   ///< along z
};

/// The buildings of a line build.
struct BuildLine {
    std::vector<BuildSlot> slots{};
    LineAxis axis{LineAxis::down};
};

/// Lays a line of buildings from a start pixel towards an end pixel
/// (ui.build-tools).
///
/// The cells between the two, each difference divided by 16 toward zero,
/// decide the line: along the axis with more of them (z on a tie) it steps
/// a footprint plus the spacing each building, as many whole steps as fit;
/// along the other it moves one cell at a time, spread over the steps as a
/// straight line spreads them.
///
/// @param start_x the start's map x, in pixels
/// @param start_z the start's map z, in pixels
/// @param end_x the end's map x, in pixels
/// @param end_z the end's map z, in pixels
/// @param footprint_x the building's footprint along x, at least 1
/// @param footprint_z the building's footprint along z, at least 1
/// @param spacing extra cells between buildings
/// @return the line; nothing when it would hold more than
///     build_line_step_limit buildings after the first
[[nodiscard]] std::optional<BuildLine> line_build_slots(
    int32_t start_x,
    int32_t start_z,
    int32_t end_x,
    int32_t end_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t spacing
);

/// The most buildings a grid lays.
inline constexpr int32_t build_grid_limit = 999;

/// Lays a grid of buildings between two pixels (ui.grid-build).
///
/// Each axis takes a building at the start and one for every whole footprint
/// plus spacing the end lies past it. The rows run from the start's to the
/// end's, the first along x from the start and each next one the other way,
/// so that a builder never walks back along a row.
///
/// @param start_x the start's map x, in pixels
/// @param start_z the start's map z, in pixels
/// @param end_x the end's map x, in pixels
/// @param end_z the end's map z, in pixels
/// @param footprint_x the building's footprint along x, at least 1
/// @param footprint_z the building's footprint along z, at least 1
/// @param spacing extra cells between buildings
/// @return the buildings; nothing when there would be more than build_grid_limit
[[nodiscard]] std::optional<std::vector<BuildSlot>> grid_build_slots(
    int32_t start_x,
    int32_t start_z,
    int32_t end_x,
    int32_t end_z,
    int32_t footprint_x,
    int32_t footprint_z,
    int32_t spacing
);

/// Reorders a line of 2 by 2 buildings (dragon's teeth) to build as a
/// staggered double row: walking from the second building, where the next
/// but one, or else the next, stands in the same row across the line, the
/// two swap places in the order.
///
/// @param[in,out] line the line; only the order of its buildings changes
void optimize_dt_rows(BuildLine& line) noexcept;

/// Lays a ring of buildings around a rectangle of cells (ui.build-tools).
///
/// The top row runs left to right outside the rectangle, the right column
/// top to bottom, the bottom row right to left and the left column bottom
/// to top. Each side holds the rectangle's side over the footprint's, plus
/// one; with full rings, a side the footprint does not divide, for a
/// footprint under 3 by 3, gets one more, closing the corner.
///
/// @param x the rectangle's left edge, in map pixels
/// @param z its top edge, in map pixels
/// @param width its width, in cells
/// @param height its height, in cells
/// @param footprint_x the building's footprint along x, at least 1
/// @param footprint_z the building's footprint along z, at least 1
/// @param full_rings rings include their corner places
/// @return the buildings, in the order they are given
[[nodiscard]] std::vector<BuildSlot> ring_build_slots(
    int32_t x,
    int32_t z,
    int32_t width,
    int32_t height,
    int32_t footprint_x,
    int32_t footprint_z,
    bool full_rings
);

/// The row, grid or ring the player is laying with the build tools.
struct BuildTool {
    bool drawing_line{};          ///< a line follows the cursor from its start
    bool grid{};                  ///< the layout is a grid, not a line (ui.grid-build)
    bool ring{};                  ///< a ring is laid around the unit under the cursor
    uint16_t ring_unit{};         ///< that unit
    int32_t start_x{}, start_z{}; ///< map pixels
    int32_t end_x{}, end_z{};     ///< map pixels
    int32_t spacing{};            ///< extra cells between buildings
    int32_t footprint_x{1};       ///< the building's cells along x
    int32_t footprint_z{1};       ///< the building's cells along z
    BuildLine layout{};           ///< the places laid
};

/// Lays the line or the grid from the tool's start to its end.
///
/// A line past build_line_step_limit keeps the one laid before, and a grid
/// past build_grid_limit lays nothing.
///
/// @param[in,out] tool the tool; nothing changes unless it draws a line
/// @param grid lay a grid instead of a line
void lay_row(BuildTool& tool, bool grid);

/// Lays the ring around a unit's footprint, widened by the tool's spacing on
/// every side.
///
/// @param[in,out] tool the tool
/// @param cell_x the footprint's first cell along x
/// @param cell_z the footprint's first cell along z
/// @param width the footprint's cells along x
/// @param depth the footprint's cells along z
/// @param full_rings rings include their corner places
void lay_ring(
    BuildTool& tool, int32_t cell_x, int32_t cell_z, int32_t width, int32_t depth, bool full_rings
);

/// Changes the tool's spacing by whole cells, held to 0 and
/// build_tool_spacing_limit.
///
/// @param[in,out] tool the tool
/// @param step cells to add
void change_spacing(BuildTool& tool, int32_t step) noexcept;

} // namespace oa::ui::placement_tools
