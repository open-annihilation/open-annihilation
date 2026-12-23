// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/world_renderer/world_overlays.hpp"
#include "oa/core/map_plot.h"
#include "oa/sim/visibility_state.hpp"

#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/present/world_renderer/world_radar.hpp"

#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/display.hpp"
#include "oa/present/drawing/cell_grid.hpp"
#include "oa/present/drawing/contours.hpp"
#include "oa/present/polygon.hpp"
#include "oa/present/raster.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>

namespace oa::present::world_renderer {
namespace {

constexpr int32_t debug_grid_corners = 4;

/// One corner of a debug grid cell in overlay pixels.
struct GridPoint {
    int32_t x = 0;
    int32_t y = 0;
};

/// A cell's corners clockwise from the upper left, and their heights.
using GridQuad = std::array<GridPoint, debug_grid_corners>;
using GridHeights = std::array<uint8_t, debug_grid_corners>;

void draw_line(
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t color
) {
    if (raster.line != nullptr)
        raster.line(raster.user, surface, x0, y0, x1, y1, color);
}

void rect_outline(
    const OverlayRaster& raster, ::oa::Surface* surface, const Rect32& rect, uint8_t color
) {
    if (raster.rect_outline != nullptr)
        raster.rect_outline(raster.user, surface, rect, color);
}

void present_line(
    void*, ::oa::Surface* surface, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) {
    (void)present::draw_clipped_line(surface, x0, y0, x1, y1, color);
}

void present_rect_outline(void*, ::oa::Surface* surface, const Rect32& rect, uint8_t color) {
    (void)present::draw_rect_outline(surface, rect, color);
}

void present_fill_rect(void*, ::oa::Surface* surface, const Rect32& rect, uint8_t color) {
    (void)present::fill_clipped_rect(surface, rect, color);
}

void present_polygon(
    void*, ::oa::Surface* surface, const int32_t* points, int32_t count, uint8_t color
) {
    present::PolygonVertex vertices[debug_grid_corners];
    if (count > debug_grid_corners)
        count = debug_grid_corners;
    for (int32_t i = 0; i < count; ++i)
        vertices[i] = {points[i * 2], points[i * 2 + 1]};
    (void)present::fill_polygon(surface, vertices, count, color);
}

void present_set_font(void*, const void* font) {
    present::set_active_font(font);
}

uint32_t present_text_transparent(void*) {
    return present::text_transparent();
}

void present_set_text_colors(void*, int32_t color, int32_t background) {
    present::set_text_colors(color, background);
}

void present_text(void*, ::oa::Surface* surface, const char* text, int32_t x, int32_t y) {
    present::draw_text(surface, text, x, y, present::text_width_unbounded);
}

void fill_rect(
    const OverlayRaster& raster, ::oa::Surface* surface, const Rect32& rect, uint8_t color
) {
    if (raster.fill_rect != nullptr)
        raster.fill_rect(raster.user, surface, rect, color);
}

// 32-bit two's-complement product, as the game computes it.
int32_t mul32(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

int32_t add32(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) + static_cast<uint32_t>(b));
}

int32_t sub32(int32_t a, int32_t b) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

uint8_t contour_color(int32_t index) noexcept {
    // Heights stay within one byte, so the index is always in range for
    // valid input; clamp instead of reading past the table.
    if (index < 0)
        index = 0;
    if (index >= contour_ramp_size)
        index = contour_ramp_size - 1;
    return contour_ramp[index];
}

int32_t high_word(oa_fixed value) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> 16);
}

/// A cell's corners as the polygon and contour draws take them: x,y pairs.
struct GridPairs {
    int32_t points[debug_grid_corners * 2]{};
};

/// Lays a cell's corners out as x,y pairs.
GridPairs pairs(const GridQuad& quad) noexcept {
    GridPairs flat{};
    for (std::size_t corner = 0; corner < quad.size(); ++corner) {
        flat.points[corner * 2] = quad[corner].x;
        flat.points[corner * 2 + 1] = quad[corner].y;
    }
    return flat;
}

void draw_polygon(
    const OverlayRaster& raster, ::oa::Surface* surface, const GridQuad& quad, uint8_t color
) {
    if (raster.polygon != nullptr)
        raster.polygon(raster.user, surface, pairs(quad).points, debug_grid_corners, color);
}

// Sets the small font and a text colour over the colour text skips, then
// prints, as the grid's labels do. `color` is produced after the skipped
// colour is read, as the goal mark's random colour is.
template <typename Color>
void print_label(
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const void* font,
    const char* text,
    int32_t x,
    int32_t y,
    Color color
) {
    if (raster.set_font != nullptr)
        raster.set_font(raster.user, font);
    const auto background =
        raster.text_transparent != nullptr ? raster.text_transparent(raster.user) : 0U;
    const int32_t foreground = color();
    if (raster.set_text_colors != nullptr)
        raster.set_text_colors(raster.user, foreground, static_cast<int32_t>(background));
    if (raster.text != nullptr)
        raster.text(raster.user, surface, text, x, y);
}

} // namespace

// Colour ramp from sea floor to peaks; below-sea entries are colour 0.
const uint8_t contour_ramp[contour_ramp_size] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x6f, 0x6e, 0x6d, 0x6c, 0x6b, 0x6a,
    0x58, 0x57, 0x56, 0x55, 0x54, 0x53, 0x52, 0x51, 0x50, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
};

OverlayRaster present_overlay_raster() noexcept {
    OverlayRaster raster;
    raster.line = present_line;
    raster.rect_outline = present_rect_outline;
    raster.fill_rect = present_fill_rect;
    raster.polygon = present_polygon;
    raster.set_font = present_set_font;
    raster.text_transparent = present_text_transparent;
    raster.set_text_colors = present_set_text_colors;
    raster.text = present_text;
    return raster;
}

void overlay_rotated_box(
    const Game& game,
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const FixedVec3& origin,
    const FixedVec3 (&corners)[4],
    sim::model_runtime::RotationWords rotation
) {
    const auto color = game_ui_color(game, ui_color_rotated_box);
    int32_t screen[4][2]{};
    for (int i = 0; i < 4; ++i) {
        const auto r =
            sim::model_runtime::rotate_vector({corners[i].x, corners[i].y, corners[i].z}, rotation);
        screen[i][0] = high_word(add32(r.x, origin.x)) + battlefield_origin_x;
        screen[i][1] = (high_word(sub32(origin.z, r.z)) - (high_word(add32(r.y, origin.y)) >> 1)) +
                       battlefield_origin_y;
    }
    for (int i = 0; i < 4; ++i) {
        const auto next = (i + 1) & 3;
        draw_line(
            raster, surface, screen[i][0], screen[i][1], screen[next][0], screen[next][1], color
        );
    }
}

void overlay_selection_box(
    const Game& game,
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const Unit& unit,
    const formats::objects3d::Object& root
) {
    const uint16_t options = game.console_flags;
    if ((options & console_flag_selection_boxes) == 0)
        return;
    const auto [low, high] = formats::objects3d::object_bounds(root);
    const FixedVec3 corners[4] = {
        {low.x, low.y, low.z},
        {high.x, low.y, low.z},
        {high.x, low.y, high.z},
        {low.x, low.y, high.z},
    };
    const FixedVec3 origin{
        sub32(unit.position.x, static_cast<int32_t>(game.camera_x << 16)),
        unit.position.y,
        sub32(unit.position.z, static_cast<int32_t>(game.camera_y << 16)),
    };
    overlay_rotated_box(
        game,
        raster,
        surface,
        origin,
        corners,
        {unit.bank, static_cast<int16_t>(unit.heading), unit.pitch}
    );
}

void overlay_meter_bar(
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    int32_t value,
    int32_t maximum,
    const Rect32& rect,
    const uint8_t* colors,
    int32_t y_offset
) {
    if (colors == nullptr || maximum == 0)
        return;
    if (value < 0)
        value = 0;
    if (maximum < value)
        value = maximum;
    Rect32 part{rect.x1, rect.y1 + y_offset, 0, rect.y2 + y_offset};
    part.x2 = add32(mul32(sub32(rect.x2, rect.x1), value) / maximum, rect.x1);
    fill_rect(raster, surface, part, colors[10]);
    if (part.x2 != rect.x2) {
        part.x1 = part.x2 + 1;
        part.x2 = rect.x2;
        fill_rect(raster, surface, part, colors[4]);
    }
    // Notches at one third and two thirds, in the trough's colour, only while
    // shape cues are in effect. The bar above is unchanged with cues off.
    if (!oa::present::colour_vision::shape_cues_active())
        return;
    const int32_t span = rect.x2 - rect.x1 + 1;
    if (span < 3 || rect.y2 + y_offset < rect.y1 + y_offset)
        return;
    for (int32_t third = 1; third <= 2; ++third) {
        const int32_t column = rect.x1 + (span * third) / 3;
        fill_rect(
            raster, surface, {column, rect.y1 + y_offset, column, rect.y2 + y_offset}, colors[0]
        );
    }
}

void overlay_cell_outline(
    const Game& game,
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    int16_t cell_x,
    int16_t cell_y,
    int16_t cells_wide,
    int16_t cells_high,
    uint8_t cell_height,
    int32_t color_slot
) {
    const auto top =
        (cell_y * OA_MAP_CELL_PIXELS - static_cast<int32_t>(game.camera_y)) - (cell_height >> 1);
    // (cell + 8) * 16 folds the battlefield x origin into the cell column.
    Rect32 rect{};
    rect.x1 = (cell_x + 8) * OA_MAP_CELL_PIXELS - static_cast<int32_t>(game.camera_x);
    rect.y1 = top + battlefield_origin_y;
    rect.y2 = cells_high * OA_MAP_CELL_PIXELS + rect.y1;
    rect.x2 = cells_wide * OA_MAP_CELL_PIXELS + rect.x1;
    if (color_slot == cell_outline_inset_slot) {
        rect.x1 += 1;
        rect.y1 = top + battlefield_origin_y + 1;
        rect.x2 -= 1;
        rect.y2 -= 1;
    }
    rect_outline(raster, surface, rect, game_ui_color(game, color_slot));
}

void overlay_contour_triangle(
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const ContourStyle& style,
    ContourVertex a,
    ContourVertex b,
    ContourVertex c
) {
    if (style.spacing <= 0)
        return;
    drawing::contour_triangle(
        a,
        b,
        c,
        style.spacing,
        style.phase,
        style.sea_level,
        [](ContourVertex v) { return v; },
        [&](ContourVertex from, ContourVertex to, int32_t band) {
            draw_line(raster, surface, from.x, from.y, to.x, to.y, contour_color(band));
        }
    );
}

void overlay_contour_quad(
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const ContourStyle& style,
    const int32_t (&points)[8],
    const uint8_t (&heights)[4]
) {
    drawing::contour_quad(
        [&](std::size_t i) { return ContourVertex{points[2 * i], points[2 * i + 1], 0}; },
        heights,
        [&](ContourVertex a, int32_t ah, ContourVertex b, int32_t bh, ContourVertex c, int32_t ch) {
            a.height = ah;
            b.height = bh;
            c.height = ch;
            overlay_contour_triangle(raster, surface, style, a, b, c);
        }
    );
}

namespace {

// UI colour slots of the debug grid.
constexpr int32_t ui_color_grid = 0;
constexpr int32_t ui_color_closed_step = 4;
constexpr int32_t ui_color_underwater = 0xd;
constexpr int32_t ui_color_mark = 0xf;
// UI colour slot of each movement class short of clear.
constexpr int32_t movement_class_colors[movement_class_clear] = {4, 0xe, 0xa};
// A search step's direction is one of eight.
constexpr uint32_t step_direction_mask = 7;
constexpr int32_t cell_centre = 8;
constexpr int32_t metal_label_inset = 2;
constexpr int32_t sight_cells_per_plot_cell = 2;
// MapPlot.flags bit the terrain view marks with a diamond.
constexpr uint8_t plot_flag_marked = 0x02;
constexpr int32_t cross_arm = 2;
// The profile frame: left edge from the screen's right, fixed right edge,
// top, and the bottom's margin below nine rows.
constexpr int32_t profile_frame_left = 0x122;
constexpr int32_t profile_frame_right = 0x27f;
constexpr int32_t profile_frame_top = 0x26;
constexpr int32_t profile_frame_bottom = 0x29;
constexpr int32_t profile_first_row = 0x28;
constexpr int32_t profile_bar_right = 0x5a;
constexpr int32_t profile_label_right = 0x55;
constexpr int32_t profile_rows = 9;
constexpr int32_t profile_pixels_per_percent = 2;
constexpr uint8_t profile_frame_color = 0xff;

static_assert(OA_MAP_CELL_PIXELS == drawing::grid_cell_pixels);

/// What the views read, and the arrow colour the search view carries from cell to cell.
struct GridWalk {
    const Game& game;
    const OverlayRaster& raster;
    ::oa::Surface* surface{};
    const DebugGridSources& sources;
    const Player& viewer;
    bool classes{};       ///< the next selected unit's movement classes are open
    uint8_t step_color{}; ///< colour of the last open or closed step drawn, 0 before the first

    /// Returns the plot of a cell.
    const MapPlot& plot(int32_t column, int32_t row) const {
        return sources.plots[static_cast<size_t>(game.map_width * row + column)];
    }

    /// Returns a line draw in one colour.
    auto line(uint8_t color) const {
        return [this, color](GridPoint from, GridPoint to) {
            draw_line(raster, surface, from.x, from.y, to.x, to.y, color);
        };
    }

    /// Returns the colour of a plot's edges: one above sea level, another at or under it.
    uint8_t edge_color(const MapPlot& plot) const {
        return game_ui_color(
            game, game.sea_level < plot.height ? ui_color_mark : ui_color_underwater
        );
    }
};

/// Draws a cross in a class short of clear, the goal mark and the step's arrow.
void path_view(GridWalk& walk, GridQuad& quad, int32_t column, int32_t row) {
    const auto& sources = walk.sources;
    if (walk.classes) {
        const auto type = sources.movement_class(sources.user, column, row);
        if (type < movement_class_clear)
            drawing::cell_cross(
                quad, walk.line(game_ui_color(walk.game, movement_class_colors[type]))
            );
    }
    const DebugSearchCell cell = sources.search_cell != nullptr
                                     ? sources.search_cell(sources.user, column, row)
                                     : DebugSearchCell{};
    if ((cell.flags & search_cell_goal) != 0)
        print_label(
            walk.raster,
            walk.surface,
            sources.small_font,
            debug_goal_mark,
            quad[0].x,
            quad[0].y,
            [&] {
                const auto value =
                    sources.random.next != nullptr ? sources.random.next(sources.random.user) : 0;
                return value & 0xff;
            }
        );
    const auto visit = static_cast<uint8_t>(cell.flags & ~search_cell_goal);
    if (visit == 0 || visit == search_cell_blocked)
        return;
    if (cell.flags == search_cell_open)
        walk.step_color = game_ui_color(walk.game, ui_color_mark);
    else if (cell.flags == search_cell_closed)
        walk.step_color = game_ui_color(walk.game, ui_color_closed_step);
    drawing::step_arrow(
        GridPoint{quad[0].x + cell_centre, quad[0].y + cell_centre},
        cell.direction & step_direction_mask,
        walk.line(walk.step_color)
    );
}

/// Draws a plot's edges, what stands on it, its air unit's cross and its mark.
void terrain_view(GridWalk& walk, GridQuad& quad, int32_t column, int32_t row) {
    const MapPlot& plot = walk.plot(column, row);
    drawing::cell_edges(quad, walk.line(walk.edge_color(plot)));
    drawing::occupant_fill(
        quad, plot.ground_unit, plot.feature, [&](const GridQuad& cell, uint8_t color) {
            draw_polygon(walk.raster, walk.surface, cell, color);
        }
    );
    if (plot.air_unit != 0)
        drawing::cell_cross(quad, walk.line(static_cast<uint8_t>(plot.air_unit)));
    if ((plot.flags & plot_flag_marked) != 0)
        drawing::cell_inset(quad, walk.line(game_ui_color(walk.game, ui_color_mark)));
}

/// Draws a plot's edges and its metal as a number.
void metal_view(GridWalk& walk, GridQuad& quad, int32_t column, int32_t row) {
    const MapPlot& plot = walk.plot(column, row);
    drawing::cell_edges(quad, walk.line(walk.edge_color(plot)));
    char number[20];
    std::snprintf(number, sizeof number, "%d", static_cast<int>(plot.metal));
    print_label(
        walk.raster,
        walk.surface,
        walk.sources.small_font,
        number,
        quad[0].x + metal_label_inset,
        quad[0].y + metal_label_inset,
        [&] { return static_cast<int32_t>(game_ui_color(walk.game, ui_color_mark)); }
    );
}

/// Draws a plot's edges and a box where the viewer sees the cell.
void sight_view(GridWalk& walk, GridQuad& quad, int32_t column, int32_t row) {
    drawing::cell_edges(quad, walk.line(game_ui_color(walk.game, ui_color_grid)));
    const uint16_t* coverage = walk.sources.coverage;
    if (coverage != nullptr &&
        sim::visibility_state::count_in_sight(
            coverage
                [static_cast<int32_t>(walk.viewer.sight_width) * (row / sight_cells_per_plot_cell) +
                 column / sight_cells_per_plot_cell],
            sim::visibility_state::SightReading::player
        ))
        drawing::sight_box(quad, [&](GridPoint low, GridPoint high) {
            fill_rect(
                walk.raster,
                walk.surface,
                {low.x, low.y, high.x, high.y},
                game_ui_color(walk.game, ui_color_mark)
            );
        });
}

// The views by Game.debug_overlay, debug_view::off first.
constexpr drawing::CellView<GridQuad, GridWalk> grid_views[] = {
    nullptr, path_view, terrain_view, metal_view, sight_view
};

} // namespace

void overlay_debug_grid(
    const Game& game,
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    const DebugGridSources& sources
) {
    const auto view = game.debug_overlay;
    if (view == debug_view::off && sources.contour_spacing == 0)
        return;
    if (sources.plots == nullptr)
        return;
    const Player& viewer = game.players[game.viewpoint_player];
    const bool classes = view == debug_view::path_search &&
                         sources.open_movement_class != nullptr &&
                         sources.open_movement_class(sources.user);
    const ContourStyle contour{sources.contour_spacing, sources.contour_phase, game.sea_level};
    const bool projected = sources.project != nullptr;
    drawing::CellWindow window;
    window.camera_x = static_cast<int32_t>(game.camera_x);
    window.camera_y = static_cast<int32_t>(game.camera_y);
    window.origin_x = battlefield_origin_x;
    window.origin_y = battlefield_origin_y;
    // A view left of or above the map starts the grid at the map's first
    // cell: there are no cells before it.
    window.first_column = projected ? 0 : std::max(window.camera_x, 0) / OA_MAP_CELL_PIXELS;
    window.first_row = projected ? 0 : std::max(window.camera_y, 0) / OA_MAP_CELL_PIXELS;
    window.end_column = game.view_cells_width + 1 + window.camera_x / OA_MAP_CELL_PIXELS;
    if (projected || game.map_width - 1 <= window.end_column)
        window.end_column = game.map_width - 1;
    window.end_row = game.map_height - 1;
    // A rotated row can enter the view again: cull cells, never whole rows.
    if (!projected)
        window.bottom = static_cast<int32_t>(game.offscreen_height);
    GridWalk walk{game, raster, surface, sources, viewer, classes, 0};
    drawing::walk_cells(
        window,
        grid_views,
        view,
        walk,
        [&](int32_t column, int32_t row) {
            const auto at = static_cast<size_t>(game.map_width * row + column);
            const auto under = at + static_cast<size_t>(game.map_width);
            return GridHeights{
                sources.plots[at].height,
                sources.plots[at + 1].height,
                sources.plots[under + 1].height,
                sources.plots[under].height,
            };
        },
        [&](int32_t column, int32_t row, const GridHeights& heights, GridQuad& quad) {
            if (!projected)
                return true;
            for (std::size_t corner = 0; corner < quad.size(); ++corner) {
                const int32_t x = column * OA_MAP_CELL_PIXELS +
                                  ((corner == 1 || corner == 2) ? OA_MAP_CELL_PIXELS : 0);
                const int32_t z = row * OA_MAP_CELL_PIXELS + (corner >= 2 ? OA_MAP_CELL_PIXELS : 0);
                sources.project(
                    sources.projection_user, x, heights[corner], z, quad[corner].x, quad[corner].y
                );
            }
            const int32_t clip_right = surface != nullptr
                                           ? surface->width + battlefield_origin_x
                                           : static_cast<int32_t>(game.offscreen_width);
            const int32_t clip_bottom = surface != nullptr
                                            ? surface->height + battlefield_origin_y
                                            : static_cast<int32_t>(game.offscreen_height);
            bool all_left = true, all_right = true, all_above = true, all_below = true;
            for (const GridPoint& corner : quad) {
                all_left = all_left && corner.x < battlefield_origin_x;
                all_right = all_right && corner.x >= clip_right;
                all_above = all_above && corner.y < battlefield_origin_y;
                all_below = all_below && corner.y >= clip_bottom;
            }
            return !(all_left || all_right || all_above || all_below);
        },
        [&](const GridQuad& quad, const GridHeights& heights) {
            if (contour.spacing == 0)
                return;
            const uint8_t corners[debug_grid_corners] = {
                heights[0], heights[1], heights[2], heights[3]
            };
            overlay_contour_quad(raster, surface, contour, pairs(quad).points, corners);
        }
    );
}

void overlay_debug_cursor_cross(
    const Game& game, const OverlayRaster& raster, ::oa::Surface* surface
) {
    if (game.debug_overlay != debug_view::terrain)
        return;
    const FixedVec3 cursor = game.cursor_position;
    const auto x = high_word(cursor.x) - static_cast<int32_t>(game.camera_x);
    const auto y =
        high_word(cursor.z) - (high_word(cursor.y) >> 1) - static_cast<int32_t>(game.camera_y);
    const auto color = game_ui_color(game, ui_color_mark);
    const auto cx = x + battlefield_origin_x;
    const auto cy = y + battlefield_origin_y;
    draw_line(raster, surface, cx - cross_arm, cy, cx + cross_arm, cy, color);
    draw_line(raster, surface, cx, cy - cross_arm, cx, cy + cross_arm, color);
}

void overlay_profile_bar(
    const Game& game,
    const OverlayRaster& raster,
    ::oa::Surface* surface,
    int32_t screen_width,
    int32_t font_height,
    const char* label,
    int32_t category
) {
    rect_outline(
        raster,
        surface,
        {screen_width - profile_frame_left,
         profile_frame_top,
         profile_frame_right,
         font_height * profile_rows + profile_frame_bottom},
        profile_frame_color
    );
    const int32_t y = font_height * category + profile_first_row;
    if (raster.text != nullptr)
        raster.text(raster.user, surface, label, screen_width - profile_label_right, y);
    const auto& times = game.profile_times;
    // The first sample window sets the total before anything draws.
    const int32_t total = times.shown_total != 0 ? times.shown_total : 1;
    const int32_t percent = mul32(times.shown[category], 100) / total;
    fill_rect(
        raster,
        surface,
        {sub32(screen_width - profile_bar_right, mul32(percent, profile_pixels_per_percent)),
         y,
         screen_width - profile_bar_right,
         y + font_height},
        static_cast<uint8_t>(category + 1)
    );
}

} // namespace oa::present::world_renderer
