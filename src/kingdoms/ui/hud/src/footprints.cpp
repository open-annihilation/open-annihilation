// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground projection, terrain overlays and camera scrolling.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/footprints.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/present/drawing/cell_grid.hpp"
#include "oa/present/drawing/contours.hpp"
#include "oa/sim/selection_shared.hpp"

#include <algorithm>

namespace oa::kingdoms::ui::hud {
namespace {

namespace drawing = oa::present::drawing;

constexpr int32_t cell_size = drawing::grid_cell_pixels;
constexpr int32_t half_cell = cell_size / 2;
constexpr int32_t world_shift = 16;
constexpr uint32_t white = 0xffffffffu;
constexpr uint32_t black = 0xff000000u;
constexpr uint32_t water = 0xffff00ffu;
constexpr uint32_t blocked = 0xff800000u;
constexpr uint32_t search_blue = 0xff000080u;
constexpr uint32_t facing_green = 0xff008000u;
constexpr uint32_t class_colors[] = {
    blocked, search_blue, 0xffff0000u, 0xff808000u, 0xffffff00u, black, 0, 0xff800080u
};
constexpr uint8_t path_mode = 1;

using present::core::require_hook;

/// Resolves a grid position within its owner's span.
template <class T>
const T& at(std::span<const T> values, std::size_t index, std::string_view name) {
    if (index >= values.size())
        not_implemented(name);
    return values[index];
}

/// Subtracts two coordinates with 32-bit wrap.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(static_cast<uint32_t>(a) - static_cast<uint32_t>(b));
}

/// Packs palette components in opaque screen order.
uint32_t color(const CellDisplay& display, uint32_t index) {
    const uint32_t rgb = at(display.palette, index, "cell palette");
    const auto red = static_cast<uint8_t>(rgb);
    const auto green = static_cast<uint8_t>(rgb >> 8);
    const auto blue = static_cast<uint8_t>(rgb >> 16);
    return black | (static_cast<uint32_t>(red) << 16) | (static_cast<uint32_t>(green) << 8) | blue;
}

/// Strokes a directed segment.
void line(const CellDisplay& display, ScreenPoint a, ScreenPoint b, uint32_t ink) {
    require_hook(display.draw.line, "draw line", not_implemented)(display.draw.context, a, b, ink);
}

/// Strokes a closed shape in the supplied corner order.
void outline(const CellDisplay& display, const CellQuad& q, uint32_t ink) {
    line(display, q[0], q[1], ink);
    line(display, q[1], q[2], ink);
    line(display, q[2], q[3], ink);
    line(display, q[3], q[0], ink);
}

/// Returns a stroke in one ink.
auto pen(const CellDisplay& display, uint32_t ink) {
    return [&display, ink](ScreenPoint a, ScreenPoint b) { line(display, a, b, ink); };
}

/// Draws a square centered on the path cell.
void square(const CellDisplay& display, ScreenPoint center, int32_t r, uint32_t ink) {
    const auto [x, y] = center;
    outline(display, {{{x - r, y - r}, {x + r, y - r}, {x + r, y + r}, {x - r, y + r}}}, ink);
}

/// Starts at the left vertex of the search diamond.
void diamond(const CellDisplay& display, ScreenPoint center, int32_t r) {
    const auto [x, y] = center;
    outline(display, {{{x - r, y}, {x, y - r}, {x + r, y}, {x, y + r}}}, search_blue);
}

/// Draws the search marks and the direction from which the cell was entered.
void search_marks(const CellDisplay& display, ScreenPoint center, sim::map::SearchCell cell) {
    constexpr uint8_t direction_bits = 3;
    constexpr uint8_t green_bit = 1;
    constexpr uint8_t goal = 4;
    constexpr uint8_t small_square = 8;
    constexpr uint8_t small_diamond = 16;
    constexpr uint8_t double_square = 32;
    constexpr int32_t inner = 4;
    constexpr int32_t outer = 5;
    if (cell.mark == 0 || cell.mark == direction_bits)
        return;
    if (cell.mark & small_square)
        square(display, center, inner, search_blue);
    if (cell.mark & small_diamond)
        diamond(display, center, inner);
    if (cell.mark & goal) {
        diamond(display, center, outer);
        diamond(display, center, half_cell);
    }
    if (cell.mark & double_square) {
        square(display, center, outer, search_blue);
        square(display, center, half_cell, search_blue);
    }
    if (cell.mark & direction_bits) {
        constexpr uint32_t last_direction = 7;
        if (cell.direction > last_direction)
            not_implemented("path direction");
        drawing::step_arrow(
            center, cell.direction, pen(display, (cell.mark & green_bit) ? facing_green : white)
        );
    }
}

/// Finds the first selected live unit's movement grid in the local seat's walk.
const MovementGrid* selected_grid(const CellOverlay& overlay) {
    constexpr uint32_t selected = 0x10;
    constexpr uint32_t required = OA_KINGDOMS_UNIT_ALIVE | selected;
    const auto* unit = oa::sim::selection_shared::next_selected<const KingdomsUnit>(
        overlay.first_unit,
        overlay.last_unit,
        overlay.first_unit,
        false,
        [&](uint16_t id) -> const KingdomsUnit* {
            if (!id || id >= overlay.units.size())
                return nullptr;
            const auto& candidate = overlay.units[id];
            return (candidate.flags & required) == required ? &candidate : nullptr;
        }
    );
    if (!unit)
        return nullptr;
    const auto slot = at(overlay.definitions, unit->def, "unit definition").movement_class;
    return slot ? &at(overlay.grids, slot - 1u, "movement grid") : nullptr;
}

/// What the views read for each cell.
struct CellWalk {
    const CellDisplay& display;
    const CellOverlay& overlay;
    const MovementGrid* grid{}; ///< the first selected unit's, in the path view

    /// Finds a cell's position in the terrain, row by row.
    std::size_t index(int32_t column, int32_t row) const {
        return static_cast<std::size_t>(row) * static_cast<std::size_t>(display.game.map_tiles_x) +
               static_cast<std::size_t>(column);
    }

    /// Returns the terrain cell at a column and row.
    const sim::map::MapPlot& plot(int32_t column, int32_t row) const {
        return at(overlay.plots, index(column, row), "terrain cell");
    }
};

/// Draws the movement class first and the active path search over it.
void path_cell(CellWalk& walk, CellQuad& q, int32_t column, int32_t row) {
    const auto& display = walk.display;
    const auto& overlay = walk.overlay;
    const auto* grid = walk.grid;
    const uint16_t feature = walk.plot(column, row).feature;
    const auto x = static_cast<uint32_t>(column);
    const auto y = static_cast<uint32_t>(row);
    const ScreenPoint center{q[0].x + half_cell, q[0].y + half_cell};
    if (grid) {
        constexpr uint32_t rows_per_word = 8;
        constexpr uint32_t bits_per_class = 4;
        constexpr uint32_t obstacle = 8;
        constexpr uint32_t class_mask = 7;
        constexpr uint32_t clear_class = 6;
        constexpr uint32_t unseen = 5;
        constexpr uint32_t outlined_classes = 4;
        constexpr uint16_t white_feature = 0xfffc;
        constexpr int32_t obstacle_radius = 4;
        const auto& window = grid->window;
        const auto word =
            at(grid->words, y / rows_per_word * window.extent_x + x, "movement classes");
        const uint32_t entry = word >> ((y % rows_per_word) * bits_per_class);
        if (entry & obstacle)
            square(display, center, obstacle_radius, blocked);
        auto terrain = entry & class_mask;
        if (terrain != clear_class)
            drawing::cell_cross(q, pen(display, class_colors[terrain]));
        if (!sim::map::map_sight_bit_set(
                window, display.game, display.game.periodic_seat, x, y, overlay.sight
            ))
            terrain = unseen;
        if (feature == white_feature)
            outline(display, q, white);
        else if (terrain < outlined_classes || terrain == unseen)
            outline(display, q, class_colors[terrain]);
    }
    const auto width =
        static_cast<uint32_t>(require_hook(overlay.search, "path search", not_implemented)->width);
    search_marks(display, center, at(overlay.cells, y * width + x, "search cells"));
}

/// Takes the midpoint toward zero.
ScreenPoint midpoint(ScreenPoint a, ScreenPoint b) {
    return {(a.x + b.x) / 2, (a.y + b.y) / 2};
}

static_assert(sim::map::feature_none == drawing::cell_no_feature);

/// Draws land and water edges, occupant fills, air-unit strokes and the cell mark.
void occupancy(CellWalk& walk, CellQuad& q, int32_t column, int32_t row) {
    constexpr uint16_t all_air = 0xffff;
    constexpr uint32_t special_color = 128;
    constexpr uint16_t inset_mark = 0x1000;
    const auto& display = walk.display;
    const auto& plot = walk.plot(column, row);
    drawing::cell_edges(q, pen(display, plot.height > display.game.sea_level ? white : water));
    drawing::occupant_fill(q, plot.ground_unit, plot.feature, [&](CellQuad& cell, uint8_t index) {
        require_hook(display.draw.polygon, "draw polygon", not_implemented)(
            display.draw.context, cell, index
        );
    });
    if (plot.air_unit) {
        const bool special = plot.air_unit == all_air;
        const auto air =
            color(display, special ? special_color : static_cast<uint8_t>(plot.air_unit));
        drawing::cell_cross(q, pen(display, air));
        if (special) {
            // Both horizontal strokes run from the right edge to the left.
            line(display, midpoint(q[2], q[1]), midpoint(q[0], q[3]), air);
            line(display, midpoint(q[1], q[2]), midpoint(q[3], q[0]), air);
        }
    }
    if (plot.marks & inset_mark)
        drawing::cell_inset(q, pen(display, white));
}

/// Marks a visible half-resolution sight cell at its upper left pixel.
void sight_cell(CellWalk& walk, CellQuad& q, int32_t column, int32_t row) {
    const auto& display = walk.display;
    const auto x = static_cast<uint32_t>(column);
    const auto y = static_cast<uint32_t>(row);
    drawing::cell_edges(q, pen(display, black));
    const auto pitch = display.game.players[display.game.periodic_seat].los_pitch;
    if (at(walk.overlay.visibility, y / 2 * pitch + x / 2, "visibility") != 0)
        drawing::sight_box(q, [&](ScreenPoint low, ScreenPoint high) {
            require_hook(display.draw.box, "draw box", not_implemented)(
                display.draw.context, low, high, white
            );
        });
}

// The views by CellOverlay::mode; mode 0 draws contours alone.
constexpr drawing::CellView<CellQuad, CellWalk> cell_views[] = {
    nullptr, path_cell, occupancy, sight_cell
};
} // namespace

std::span<const std::string_view> not_implemented_footprints() noexcept {
    return {};
}

ScreenPoint ui_hud_project_ground(
    const KingdomsGame& game,
    std::span<const sim::map::MapPlot> plots,
    const sim::map::CellPoint& point
) {
    const auto height = sim::map::map_ground_height(game, plots, point);
    return {
        difference(point.x >> world_shift, game.view_x),
        difference(difference(point.z >> world_shift, game.view_y), height >> 1)
    };
}

ScreenPoint ui_hud_project_path_point(
    const KingdomsGame& game, std::span<const sim::map::MapPlot> plots, int32_t x, int32_t z
) {
    return ui_hud_project_ground(game, plots, {x << world_shift, 0, z << world_shift});
}

void ui_hud_trace_cell_span(
    const CellDisplay& display, ContourPoint a, ContourPoint b, ContourPoint c
) {
    if (display.step <= 0)
        not_implemented("positive contour step");
    oa::present::drawing::contour_triangle(
        a,
        b,
        c,
        display.step,
        display.phase,
        display.game.sea_level,
        [](ContourPoint v) { return v.pixel; },
        [&](ScreenPoint from, ScreenPoint to, int32_t band) {
            line(display, from, to, color(display, static_cast<uint32_t>(band)));
        }
    );
}

void ui_hud_walk_cell_row(
    const CellDisplay& display, const CellQuad& quad, const CellHeights& heights
) {
    oa::present::drawing::contour_quad(
        [&](std::size_t i) { return quad[i]; },
        heights,
        [&](ScreenPoint a, int32_t ah, ScreenPoint b, int32_t bh, ScreenPoint c, int32_t ch) {
            ui_hud_trace_cell_span(display, {a, ah}, {b, bh}, {c, ch});
        }
    );
}

void ui_hud_draw_footprint_cells(const CellDisplay& display, const CellOverlay& overlay) {
    if (!overlay.mode && !display.step)
        return;
    const auto& game = display.game;
    CellWalk walk{display, overlay, overlay.mode == path_mode ? selected_grid(overlay) : nullptr};
    drawing::CellWindow window;
    window.first_column = game.view_x / cell_size;
    window.first_row = game.view_y / cell_size;
    window.end_column =
        std::min(game.map_tiles_x - 1, window.first_column + overlay.view_columns + 1);
    window.end_row = game.map_tiles_y - 1;
    window.camera_x = game.view_x;
    window.camera_y = game.view_y;
    window.bottom = overlay.screen_height;
    drawing::walk_cells(
        window,
        cell_views,
        overlay.mode,
        walk,
        [&](int32_t column, int32_t row) {
            const auto width = static_cast<std::size_t>(game.map_tiles_x);
            const auto i = walk.index(column, row);
            return CellHeights{
                walk.plot(column, row).height,
                at(overlay.plots, i + 1, "east corner").height,
                at(overlay.plots, i + width + 1, "southeast corner").height,
                at(overlay.plots, i + width, "south corner").height
            };
        },
        [](int32_t, int32_t, const CellHeights&, const CellQuad&) { return true; },
        [&](const CellQuad& q, const CellHeights& h) {
            if (display.step)
                ui_hud_walk_cell_row(display, q, h);
        }
    );
}

uint32_t& ui_hud_acquire_desktop_lock(uint32_t& slot, const ScrollHooks& hooks) {
    const auto mutex = require_hook(hooks.mutex, "interface lock", not_implemented)(hooks.context);
    slot =
        require_hook(hooks.acquire, "enter interface lock", not_implemented)(hooks.context, mutex);
    return slot;
}

bool ui_hud_pick_end_banner(const ScrollHooks& hooks) {
    uint32_t slot{};
    ui_hud_acquire_desktop_lock(slot, hooks);
    const auto root = require_hook(hooks.root, "desktop root", not_implemented)(hooks.context);
    const gui::ToolkitAccess access(root.store, root.hooks, root.desktop);
    const auto* desk = access.resolve<KingdomsUiBlock>(root.desktop);
    bool allowed = true;
    for (int32_t i = 0; i < access.window_count(desk); ++i) {
        const auto* window = access.window_at(desk, i);
        if (!gui::toolkit_ops::window_is_named(window, "InGameDesktop", access) &&
            !gui::toolkit_ops::window_is_named(window, "PausedText", access) &&
            !gui::toolkit_ops::window_is_named(window, "VictoryText", access) &&
            !gui::toolkit_ops::window_is_named(window, "DefeatText", access) &&
            !gui::toolkit_ops::window_is_named(window, "LeaderBoard", access) &&
            gui::toolkit_ops::window_is_shown(window, access)) {
            allowed = false;
            break;
        }
    }
    const auto mutex = require_hook(hooks.mutex, "interface lock", not_implemented)(hooks.context);
    require_hook(hooks.release, "leave interface lock", not_implemented)(hooks.context, mutex);
    return allowed;
}

} // namespace oa::kingdoms::ui::hud
