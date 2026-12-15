// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ground projection, terrain overlays and camera scrolling.
#include "oa/kingdoms/ui/hud/footprints.hpp"

#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/sim/selection_shared.hpp"

#include <algorithm>
#include <utility>

namespace oa::kingdoms::ui::hud {
namespace {

constexpr int32_t cell_size = 16;
constexpr int32_t half_cell = cell_size / 2;
constexpr int32_t world_shift = 16;
constexpr int32_t height_scale = 256;
constexpr int32_t contour_band = 16;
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
constexpr uint8_t occupancy_mode = 2;
constexpr uint8_t sight_mode = 3;

/// Requires an operation only when the display uses it.
template <class T>
T require(T operation, std::string_view name) {
    if (!operation)
        not_implemented(name);
    return operation;
}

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
    require(display.draw.line, "draw line")(display.draw.context, a, b, ink);
}

/// Interpolates one edge, wrapping the weighted sum before signed division.
ScreenPoint crossing(ContourPoint a, ContourPoint b, int32_t level) {
    const auto left = static_cast<uint32_t>(b.height - level);
    const auto right = static_cast<uint32_t>(level - a.height);
    auto coordinate = [&](int32_t x, int32_t y) {
        return static_cast<int32_t>(
                   left * static_cast<uint32_t>(x) + right * static_cast<uint32_t>(y)
               ) /
               (b.height - a.height);
    };
    return {coordinate(a.pixel.x, b.pixel.x), coordinate(a.pixel.y, b.pixel.y)};
}

/// Strokes a closed shape in the supplied corner order.
void outline(const CellDisplay& display, const CellQuad& q, uint32_t ink) {
    line(display, q[0], q[1], ink);
    line(display, q[1], q[2], ink);
    line(display, q[2], q[3], ink);
    line(display, q[3], q[0], ink);
}

/// Crosses the cell along both diagonals.
void cross(const CellDisplay& display, const CellQuad& q, uint32_t ink) {
    line(display, q[0], q[2], ink);
    line(display, q[1], q[3], ink);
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
        constexpr int32_t shaft = 14;
        constexpr int32_t wing = 4;
        constexpr uint32_t octant_mask = 7;
        constexpr ScreenPoint directions[] = {
            {0, -1}, {-1, -1}, {-1, 0}, {-1, 1}, {0, 1}, {1, 1}, {1, 0}, {1, -1}
        };
        const auto ink = (cell.mark & green_bit) ? facing_green : white;
        auto stroke = [&](uint32_t direction, int32_t length) {
            const auto delta = directions[direction];
            line(display, {center.x - length * delta.x, center.y - length * delta.y}, center, ink);
        };
        if (cell.direction > octant_mask)
            not_implemented("path direction");
        stroke(cell.direction, shaft);
        stroke((cell.direction + 1u) & octant_mask, wing);
        stroke((cell.direction - 1u) & octant_mask, wing);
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

/// Draws the movement class first and the active path search over it.
void path_cell(
    const CellDisplay& display,
    const CellOverlay& overlay,
    const MovementGrid* grid,
    const CellQuad& q,
    uint16_t feature,
    uint32_t x,
    uint32_t y
) {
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
            cross(display, q, class_colors[terrain]);
        if (!sim::map::map_sight_bit_set(
                window, display.game, display.game.periodic_seat, x, y, overlay.sight
            ))
            terrain = unseen;
        if (feature == white_feature)
            outline(display, q, white);
        else if (terrain < outlined_classes || terrain == unseen)
            outline(display, q, class_colors[terrain]);
    }
    const auto width = static_cast<uint32_t>(require(overlay.search, "path search")->width);
    search_marks(display, center, at(overlay.cells, y * width + x, "search cells"));
}

/// Takes the midpoint toward zero and insets it along one axis.
ScreenPoint midpoint(ScreenPoint a, ScreenPoint b, int32_t dx = 0, int32_t dy = 0) {
    return {(a.x + b.x) / 2 + dx, (a.y + b.y) / 2 + dy};
}

/// Draws land and water edges, occupant fills, air-unit strokes and the cell mark.
void occupancy(const CellDisplay& display, CellQuad& q, const sim::map::MapPlot& plot) {
    constexpr uint16_t all_air = 0xffff;
    constexpr uint32_t special_color = 128;
    constexpr int32_t feature_bias = 56;
    constexpr uint16_t inset_mark = 0x1000;
    constexpr int32_t inset = 2;
    const uint32_t ink = plot.height > display.game.sea_level ? white : water;
    line(display, q[0], q[1], ink);
    line(display, q[0], q[3], ink);
    if (plot.ground_unit || plot.feature != sim::map::feature_none) {
        const auto index =
            static_cast<uint8_t>(plot.ground_unit ? plot.ground_unit : plot.feature - feature_bias);
        require(display.draw.polygon, "draw polygon")(display.draw.context, q, index);
    }
    if (plot.air_unit) {
        const bool special = plot.air_unit == all_air;
        const auto air =
            color(display, special ? special_color : static_cast<uint8_t>(plot.air_unit));
        cross(display, q, air);
        if (special) {
            // Both horizontal strokes run from the right edge to the left.
            line(display, midpoint(q[2], q[1]), midpoint(q[0], q[3]), air);
            line(display, midpoint(q[1], q[2]), midpoint(q[3], q[0]), air);
        }
    }
    if (plot.marks & inset_mark) {
        outline(
            display,
            {midpoint(q[0], q[1], 0, inset),
             midpoint(q[1], q[2], -inset),
             midpoint(q[2], q[3], 0, -inset),
             midpoint(q[3], q[0], inset)},
            white
        );
    }
}

/// Marks a visible half-resolution sight cell at its upper left pixel.
void sight_cell(
    const CellDisplay& display,
    const CellOverlay& overlay,
    const CellQuad& q,
    uint32_t x,
    uint32_t y
) {
    constexpr int32_t radius = 5;
    line(display, q[0], q[1], black);
    line(display, q[0], q[3], black);
    const auto pitch = display.game.players[display.game.periodic_seat].los_pitch;
    if (at(overlay.visibility, y / 2 * pitch + x / 2, "visibility") != 0) {
        const auto [left, top] = q[0];
        require(display.draw.box, "draw box")(
            display.draw.context,
            {left - radius, top - radius},
            {left + radius, top + radius},
            white
        );
    }
}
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
    if (c.height < b.height)
        std::swap(b, c);
    if (b.height < a.height)
        std::swap(a, b);
    if (c.height < b.height)
        std::swap(b, c);
    const auto step = display.step;
    if (step <= 0)
        not_implemented("positive contour step");
    int32_t level = static_cast<int32_t>(
        static_cast<uint32_t>(c.height / step * step) + static_cast<uint32_t>(display.phase)
    );
    while (level > c.height)
        level -= step;
    while (level > a.height) {
        const auto band =
            ((level / height_scale) - display.game.sea_level + height_scale) / contour_band;
        const auto first = crossing(a, c, level);
        const auto second = level > b.height ? crossing(b, c, level) : crossing(a, b, level);
        line(display, first, second, color(display, static_cast<uint32_t>(band)));
        level -= step;
    }
}

void ui_hud_walk_cell_row(
    const CellDisplay& display, const CellQuad& quad, const CellHeights& heights
) {
    constexpr int32_t corners = 4;
    constexpr uint32_t rounding = 2;
    auto center = [](int32_t a, int32_t b, int32_t c, int32_t d) {
        return static_cast<int32_t>(
                   static_cast<uint32_t>(a) + static_cast<uint32_t>(b) + static_cast<uint32_t>(c) +
                   static_cast<uint32_t>(d) + rounding
               ) /
               corners;
    };
    const ContourPoint middle{
        {center(quad[0].x, quad[1].x, quad[2].x, quad[3].x),
         center(quad[0].y, quad[1].y, quad[2].y, quad[3].y)},
        (heights[0] + heights[1] + heights[2] + heights[3]) * (height_scale / corners)
    };
    for (std::size_t i = 0; i < quad.size(); ++i) {
        const auto next = (i + 1) % quad.size();
        ui_hud_trace_cell_span(
            display,
            {quad[i], heights[i] * height_scale},
            {quad[next], heights[next] * height_scale},
            middle
        );
    }
}

void ui_hud_draw_footprint_cells(const CellDisplay& display, const CellOverlay& overlay) {
    if (!overlay.mode && !display.step)
        return;
    const auto& game = display.game;
    const auto* grid = overlay.mode == path_mode ? selected_grid(overlay) : nullptr;
    const auto start = game.view_x / cell_size;
    const auto limit = std::min(game.map_tiles_x - 1, start + overlay.view_columns + 1);
    for (int32_t y = game.view_y / cell_size; y < game.map_tiles_y - 1 && start < limit; ++y) {
        bool below = true;
        for (int32_t x = start; x < limit; ++x) {
            const auto width = static_cast<std::size_t>(game.map_tiles_x);
            const auto i = static_cast<std::size_t>(y) * width + static_cast<std::size_t>(x);
            const auto& plot = at(overlay.plots, i, "terrain cell");
            const CellHeights h = {
                plot.height,
                at(overlay.plots, i + 1, "east corner").height,
                at(overlay.plots, i + width + 1, "southeast corner").height,
                at(overlay.plots, i + width, "south corner").height
            };
            const int32_t left = x * cell_size - game.view_x;
            const int32_t top = y * cell_size - game.view_y;
            CellQuad q = {
                {{left, top - h[0] / 2},
                 {left + cell_size, top - h[1] / 2},
                 {left + cell_size, top + cell_size - h[2] / 2},
                 {left, top + cell_size - h[3] / 2}}
            };
            if (q[0].y < overlay.screen_height)
                below = false;
            if (overlay.mode == path_mode)
                path_cell(
                    display,
                    overlay,
                    grid,
                    q,
                    plot.feature,
                    static_cast<uint32_t>(x),
                    static_cast<uint32_t>(y)
                );
            else if (overlay.mode == occupancy_mode)
                occupancy(display, q, plot);
            else if (overlay.mode == sight_mode)
                sight_cell(display, overlay, q, static_cast<uint32_t>(x), static_cast<uint32_t>(y));
            if (display.step)
                ui_hud_walk_cell_row(display, q, h);
        }
        if (below)
            return;
    }
}

uint32_t& ui_hud_acquire_desktop_lock(uint32_t& slot, const ScrollHooks& hooks) {
    const auto mutex = require(hooks.mutex, "interface lock")(hooks.context);
    slot = require(hooks.acquire, "enter interface lock")(hooks.context, mutex);
    return slot;
}

bool ui_hud_pick_end_banner(const ScrollHooks& hooks) {
    uint32_t slot{};
    ui_hud_acquire_desktop_lock(slot, hooks);
    const auto root = require(hooks.root, "desktop root")(hooks.context);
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
    const auto mutex = require(hooks.mutex, "interface lock")(hooks.context);
    require(hooks.release, "leave interface lock")(hooks.context, mutex);
    return allowed;
}

} // namespace oa::kingdoms::ui::hud
