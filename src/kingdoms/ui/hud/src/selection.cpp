// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle frame and selection drawing.
#include "oa/kingdoms/present/core/drawing_lock.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/base/geometry/camera.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/sim/selection_shared.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace oa::kingdoms::ui::hud {
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;

namespace {

using sim::core::battle::AxisVector;
using sim::map::TerrainVertex;
using oa::base::game_math::truncate_low32;

constexpr uint32_t white = 0xffffffffu;
constexpr int32_t textured = 4;
constexpr int32_t bar_state = 7;
constexpr int32_t scene_state = 8;
constexpr int32_t scene_pass = 9;
constexpr int32_t finish_state = 5;
constexpr int32_t line_stage = 1;
constexpr int32_t line_list = 2;
constexpr int32_t fixed_bits = 16;
constexpr int32_t font_slot = -1;
constexpr int32_t text_limit = 512;
constexpr int32_t panel_width = 128;
constexpr int32_t bar_height = 48;

using present::core::require_hook;

/// Holds the drawing device for one battle display pass.
auto lock_frame(const BattleFrameHooks& h) {
    return present::core::DrawingLock(
        h,
        h.acquire,
        h.release,
        not_implemented,
        "drawing holder",
        "acquire device",
        "release device"
    );
}

/// Checks an index against the storage supplied by the match.
template <class T, size_t Extent>
T& at(std::span<T, Extent> store, size_t index, const char* name) {
    if (index >= store.size())
        not_implemented(name);
    return store[index];
}

/// Enters the current text context.
const KingdomsUi& enter(const BattleFrameHooks& h) {
    const auto lock = require_hook(h.text_lock, "text lock", not_implemented)(h.context);
    return require_hook(h.enter, "enter text", not_implemented)(h.context, lock);
}

/// Leaves the current text context.
void leave(const BattleFrameHooks& h) {
    const auto lock = require_hook(h.text_lock, "text lock", not_implemented)(h.context);
    require_hook(h.leave, "leave text", not_implemented)(h.context, lock);
}

/// Marks a timed stage of the battle frame.
void phase(BattleView& v, int32_t stage) {
    if (v.game.phase_timer.phase_marks != 0)
        sim::core::phases::sim_accumulate_phase_cycles(v.game.phase_timer, stage, v.phases);
}

/// Sends a white textured rectangle, clockwise from the top left.
void quad(
    const BattleFrameHooks& h,
    oa_ref32 device,
    oa_ref32 texture,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    float first,
    float last,
    const KingdomsUnit* unit = nullptr
) {
    const TerrainVertex corners[4] = {
        {float(left), float(top), 0, 1, white, 0, 0, first},
        {float(right), float(top), 0, 1, white, 0, 1, first},
        {float(right), float(bottom), 0, 1, white, 0, 1, last},
        {float(left), float(bottom), 0, 1, white, 0, 0, last},
    };
    require_hook(h.quad, "draw quad", not_implemented)(
        h.context, device, texture, std::span{corners}, unit
    );
}

/// Chooses a red-to-green ring colour about the rounded-down half-health mark.
uint32_t ring_colour(int16_t health, uint32_t maximum) {
    constexpr uint32_t full = 255;
    constexpr uint32_t red = 0xffffff00u;
    constexpr uint32_t green = 0xff00ff00u;
    constexpr int green_shift = 8;
    constexpr int red_shift = 16;
    const uint32_t current = uint32_t(health);
    const uint32_t half = maximum >> 1;
    if (!half)
        return green; // One point of health at most has no half to measure from.
    if (current < half)
        return (current * full / half | red) << green_shift;
    return ((maximum * full - current * full) / half << red_shift) | green;
}

/// Loads the model and caches its greatest piece height on first use.
void prepare_model(KingdomsUnitDef& def, const BattleFrameHooks& h) {
    if (def.model != 0)
        return;
    require_hook(h.open_models, "model cache", not_implemented)(h.context);
    const char* name =
        def.object_name ? require_hook(h.object_name, "model name", not_implemented)(h.context, def)
                        : "";
    const std::string_view fallback(def.unitname, sizeof def.unitname);
    def.model = require_hook(h.load_model, "load model", not_implemented)(
        h.context, *name ? std::string_view(name) : fallback.substr(0, fallback.find('\0'))
    );
    def.extent_or_model =
        require_hook(h.extent, "model extent", not_implemented)(h.context, def.model);
}

} // namespace

void ui_hud_draw_selection_plate(
    const BattleView& v, const KingdomsUnit& unit, int32_t x, int32_t y
) {
    constexpr uint32_t steps = 30;
    constexpr int32_t half_width = 16;
    constexpr int32_t above = 2;
    constexpr int32_t below = 3;
    const auto& h = v.hooks;
    const auto lock = lock_frame(h);
    const auto device = lock.device;
    require_hook(h.state, "bar texture state", not_implemented)(h.context, device, textured);
    h.state(h.context, device, bar_state);
    if (unit.health > 0) {
        const uint32_t maximum =
            require_hook(h.definition, "unit definition", not_implemented)(h.context, unit.def)
                .max_damage;
        if (!maximum)
            not_implemented("bar health range");
        const uint32_t row = uint32_t(unit.health) * steps / maximum;
        const float scale = v.display.bar_scale;
        quad(
            h,
            device,
            v.display.bar_texture,
            wrap_sub(x, half_width),
            wrap_sub(y, above),
            wrap_add(x, half_width),
            wrap_add(y, below),
            float(row) * scale,
            float(row + 1) * scale,
            &unit
        );
    }
}

void ui_hud_pose_unit_model(const BattleView& v, const KingdomsUnit& unit) {
    if (v.display.hide_ring)
        return;
    const auto& h = v.hooks;
    auto& def = require_hook(h.definition, "unit definition", not_implemented)(h.context, unit.def);
    const auto colour = ring_colour(unit.health, def.max_damage);
    prepare_model(def, h);
    AxisVector low{}, high{};
    require_hook(h.bounds, "model bounds", not_implemented)(h.context, def.model, low, high, 0);
    constexpr double expansion = 1.2;
    const int32_t radius_x = truncate_low32((wrap_sub(high.x, low.x) / 2) * expansion);
    const int32_t radius_z = truncate_low32((wrap_sub(high.z, low.z) / 2) * expansion);
    const AxisVector centre{
        wrap_add(low.x, high.x) / 2, wrap_add(low.y, high.y) / 2, wrap_add(low.z, high.z) / 2
    };
    constexpr int quarter_bits = 14;
    constexpr int quarter_ticks = 30;
    constexpr uint16_t step = 0x2aaa;
    constexpr uint16_t dash = 0xccc;
    constexpr size_t pairs = 6;
    constexpr size_t reverse = pairs * 2;
    constexpr size_t count = reverse * 2;
    std::array<uint16_t, count> angles{};
    angles[0] =
        uint16_t(int32_t((unit.slot_index + v.game.last_clock) << quarter_bits) / quarter_ticks);
    angles[reverse] = uint16_t(-angles[0]);
    for (size_t i = 2; i < reverse; i += 2)
        angles[i] = uint16_t(angles[i - 2] + step);
    for (size_t i = reverse + 2; i < count; i += 2)
        angles[i] = uint16_t(angles[i - 2] - step);
    for (size_t i = 1; i < count; i += 2)
        angles[i] = uint16_t(angles[i - 1] - dash);
    for (size_t i = reverse + 1; i < count; i += 2)
        angles[i] = uint16_t(angles[i - 1] + dash);

    std::array<AxisVector, count> points{};
    for (size_t i = 0; i < count; ++i) {
        const auto angle = angles.at(i);
        points[i] = {
            wrap_add(centre.x, oa::base::game_math::sine_scaled(angle, radius_x)),
            centre.y,
            wrap_add(centre.z, oa::base::game_math::cosine_scaled(angle, radius_z))
        };
    }
    const uint32_t origin_x = uint32_t(unit.pos_x) - (uint32_t(v.game.view_x) << fixed_bits);
    const uint32_t origin_z = uint32_t(unit.pos_z) - (uint32_t(v.game.view_y) << fixed_bits);
    const sim::core::battle::AxisAngles pose{
        int16_t(unit.bank), int16_t(unit.heading), int16_t(unit.pitch)
    };
    std::array<TerrainVertex, count> vertices{};
    std::array<sim::map::CellPoint, count> places{};
    for (size_t i = 0; i < count; ++i) {
        AxisVector rotated{};
        sim::core::battle::sim_rotate_vector_three_axes(points[i], rotated, pose);
        const auto x = int16_t(((origin_x + uint32_t(rotated.x)) >> fixed_bits) + (i >= reverse));
        const int32_t y = oa::base::geometry::whole_view_row(
            wrap_add(unit.pos_y, rotated.y), int32_t(origin_z - uint32_t(rotated.z))
        );
        vertices[i] = {float(x), float(y), 0, 1, colour, 0, 0, 0};
        places[i] = {
            wrap_add(unit.pos_x, rotated.x),
            wrap_add(unit.pos_y, rotated.y),
            wrap_sub(unit.pos_z, rotated.z)
        };
    }
    const auto lock = lock_frame(h);
    const auto device = lock.device;
    if (h.places)
        h.places(h.context, places);
    require_hook(h.bind, "bind lines", not_implemented)(h.context, device, line_stage, 0);
    require_hook(h.lines, "draw lines", not_implemented)(h.context, device, line_list, vertices);
}

namespace {

constexpr int32_t cell_size = 16;
constexpr int32_t left_margin = 20;
constexpr int32_t top_margin = 32;
constexpr uint16_t deferred = 0x4000;
constexpr uint32_t hidden = 0x8000;

/// Resolves a nonzero hot id in the inclusive unit pool, rejecting wrapped references.
KingdomsUnit* live_unit(const BattleView& v, uint16_t slot) {
    const auto begin = v.game.unit_array_begin;
    const auto address = begin + uint32_t(slot) * uint32_t(sizeof(KingdomsUnit));
    if (!slot || !address || address < begin || address > v.game.unit_array_end)
        return nullptr;
    if (slot >= v.tables.unit_count)
        not_implemented("battle units");
    auto& u = require_hook(v.tables.units, "battle units", not_implemented)[slot];
    return (u.flags & OA_KINGDOMS_UNIT_ALIVE) ? &u : nullptr;
}

/// Returns the row a unit is drawn in, or a negative number outside the rows.
int32_t battle_row(const KingdomsUnit& unit, int32_t camera, int32_t rows) {
    const int32_t row = (unit.pos_z >> fixed_bits) / cell_size - camera + top_margin;
    return row < rows ? row : -1;
}

/// Clears row cursors and collects live units in hot-list order.
void collect(BattleView& v, int32_t camera) {
    auto& r = v.rows;
    for (int32_t row = 0; row < r.rows; ++row) {
        at(r.heads, row, "row heads") =
            r.base + uint32_t(row) * uint32_t(r.columns) * uint32_t(sizeof(oa_ref32));
        at(r.counts, row, "row counts") = 0;
    }
    for (int32_t i = 0; i < v.game.hot_index; ++i) {
        const auto id = at(v.hot_ids, i, "hot ids");
        const auto* unit = live_unit(v, id);
        if (!unit)
            continue;
        const int32_t row = battle_row(*unit, camera - v.turned_rows, r.rows);
        if (row < 0)
            continue;
        // A full row carries on into the next row's entries; that row's own
        // units then write over them from its first entry.
        auto& head = r.heads[row];
        auto& count = r.counts[row];
        ++count;
        if (head) {
            at(r.units, (head - r.base) / sizeof(oa_ref32), "battle row units") =
                v.game.unit_array_begin + uint32_t(id) * uint32_t(sizeof(KingdomsUnit));
            head += sizeof(oa_ref32);
        }
    }
}

enum class Layer { nodes, ground, remaining };

/// Tells whether a unit is drawn among those on the ground or after them.
bool in_layer(const KingdomsUnit& unit, Layer layer) {
    constexpr uint32_t ground = 1;
    return ((unit.flags & sim::orders::k_order_occupancy) == ground) == (layer == Layer::ground);
}

/// Poses the units a layer draws in the given depth rows, when the view has a
/// hook that poses many at once.
void pose_rows(const BattleView& v, int32_t first, int32_t last, Layer layer) {
    const auto& h = v.hooks;
    const auto& r = v.rows;
    if (!h.pose)
        return;
    std::vector<const KingdomsUnit*> posed;
    for (int32_t row = std::max(first, 0); row < std::min(last, r.rows); ++row)
        for (uint32_t i = 0; i < r.counts[row]; ++i) {
            const auto ref = at(r.units, size_t(row) * r.columns + i, "battle row units");
            if (!ref)
                continue;
            const auto index = (ref - v.game.unit_array_begin) / sizeof(KingdomsUnit);
            const auto& unit =
                at(std::span(v.tables.units, v.tables.unit_count), index, "battle units");
            if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.script && in_layer(unit, layer))
                posed.push_back(&unit);
        }
    if (!posed.empty())
        h.pose(h.context, posed);
}

/// Visits one depth row for the requested layer, checking live flags afresh.
void draw_row(BattleView& v, int32_t row, Layer layer) {
    const auto& h = v.hooks;
    const auto& r = v.rows;
    for (uint32_t i = 0; i < r.counts[row]; ++i) {
        const auto ref = at(r.units, size_t(row) * r.columns + i, "battle row units");
        if (!ref)
            continue;
        const auto index = (ref - v.game.unit_array_begin) / sizeof(KingdomsUnit);
        auto& u = at(std::span(v.tables.units, v.tables.unit_count), index, "battle units");
        if (!(u.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        if (layer == Layer::nodes) {
            const auto node = require_hook(h.model_object, "unit model", not_implemented)(
                                  h.context, u.script_machine
            )
                                  .wake_emitter;
            if (node)
                require_hook(h.node, "draw node", not_implemented)(h.context, node);
        } else if (in_layer(u, layer)) {
            if (u.flags & sim::orders::k_order_selected)
                ui_hud_pose_unit_model(v, u);
            if (u.script)
                require_hook(h.model, "draw model", not_implemented)(h.context, u);
        }
    }
}

/// Draws low features first and defers tall features to their unit row.
void features(BattleView& v, int32_t left, int32_t width, int32_t z, uint8_t viewer, bool later) {
    constexpr uint16_t first_reserved = 0xfffa;
    constexpr uint8_t tall = 10;
    constexpr uint32_t needs_sight = 0x400;
    const auto& h = v.hooks;
    for (int32_t i = 0; i < width; ++i) {
        const int32_t x = left + i;
        auto& plot = at(v.plots, size_t(z) * v.game.map_tiles_x + x, "battle plots");
        if (!later) {
            plot.marks &= uint16_t(~deferred);
            if (plot.feature >= first_reserved)
                continue;
        } else if (!(plot.marks & deferred))
            continue;
        const auto& def = at(v.features, plot.feature, "battle features");
        if (!later && def.height >= tall) {
            plot.marks |= deferred;
            continue;
        }
        if (!(def.flags & needs_sight) || plot.metal == viewer ||
            require_hook(h.visible, "feature sight", not_implemented)(
                h.context,
                v.game.players[viewer],
                int16_t(x),
                int16_t(z),
                int16_t(def.footprint_x),
                int16_t(def.footprint_z),
                plot.height
            ))
            require_hook(h.feature, "draw feature", not_implemented)(h.context, plot, x, z);
    }
}

/// Whole cells of the map: the first of each axis, and how many.
struct Cells {
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
};

/// Returns the cells whose features are drawn: the window's, or those a turned
/// view shows with them.
Cells reached_cells(const BattleView& v, const Cells& window) {
    if (!v.feature_reach)
        return window;
    // A tall feature shows from its row on up, and a wide one from its column.
    constexpr int32_t margin = 2;
    const auto& reach = *v.feature_reach;
    const auto span = [](int32_t first, int32_t last, int32_t begin, int32_t count, int32_t map) {
        const int32_t from = std::clamp(std::min(first / cell_size - margin, begin), 0, map);
        const int32_t to =
            std::clamp(std::max(last / cell_size + 1 + margin, begin + count), from, map);
        return std::pair{from, to - from};
    };
    const auto [left, width] =
        span(reach.x1, reach.x2, window.left, window.width, v.game.map_tiles_x - 1);
    const auto [top, height] =
        span(reach.y1, reach.y2, window.top, window.height, v.game.map_tiles_y - 1);
    return {left, top, width, height};
}

/// Takes the walk's own mark off the cells outside the window, which the view
/// from above does not touch.
void forget_deferred(BattleView& v, const Cells& drawn, const Cells& window) {
    for (int32_t z = drawn.top; z < drawn.top + drawn.height; ++z)
        for (int32_t x = drawn.left; x < drawn.left + drawn.width; ++x) {
            const bool inside = x >= window.left && x < window.left + window.width &&
                                z >= window.top && z < window.top + window.height;
            if (!inside)
                at(v.plots, size_t(z) * v.game.map_tiles_x + x, "battle plots").marks &=
                    uint16_t(~deferred);
        }
}

/// Prints a squad number and its formation suffix under the health bar.
void squad(const BattleView& v, const KingdomsPlayer& owner, int32_t number, int32_t x, int32_t y) {
    constexpr int32_t radix = 10;
    constexpr int32_t half_glyph = 2;
    constexpr int32_t glyph = 4;
    constexpr int32_t label_y = 14;
    char label[4]{};
    int length = 0;
    if (number >= radix)
        label[length++] = char('0' + number / radix);
    label[length++] = char('0' + number % radix);
    const auto& h = v.hooks;
    const auto& ui = enter(h);
    const auto& table = require_hook(h.squads, "squad table", not_implemented)(h.context, owner);
    if (sim::ai::squads::sim_squad_field(&owner, number, table))
        label[length++] = 'F';
    text::startup::text_draw_glyphs(
        ui,
        wrap_sub(x, half_glyph + (length - 1) * glyph),
        wrap_add(y, label_y),
        label,
        font_slot,
        text_limit,
        v.text
    );
    leave(h);
}

/// Rows from a unit's place to the lowest line over its health bar, and between two lines.
constexpr int32_t over_bar_y = 1;
constexpr int32_t over_bar_step = 9;

/// Prints a line over a health bar, centred, in the squad numbers' lettering.
void over_bar(const BattleView& v, const std::string& label, int32_t x, int32_t y) {
    constexpr int32_t half_glyph = 2;
    constexpr int32_t glyph = 4;
    const auto& ui = enter(v.hooks);
    text::startup::text_draw_glyphs(
        ui,
        wrap_sub(x, half_glyph + (static_cast<int32_t>(label.size()) - 1) * glyph),
        y,
        label.c_str(),
        font_slot,
        text_limit,
        v.text
    );
    leave(v.hooks);
}

/// Draws bars for the viewer's units and, in debug mode, for other seats too. The count of a
/// unit that is to destroy itself shows without the bars as well.
void bars(BattleView& v, uint8_t viewer) {
    constexpr int32_t bar_y = 10;
    const auto& d = v.display;
    const auto& h = v.hooks;
    for (int32_t i = 0; i < v.game.hot_index; ++i) {
        auto* u = live_unit(v, at(v.hot_ids, i, "hot ids"));
        if (!u || (u->flags & hidden))
            continue;
        const int32_t count = h.countdown ? h.countdown(h.context, *u) : 0;
        if (!d.bars && count <= 0)
            continue;
        const int32_t x = wrap_sub(u->pos_x >> fixed_bits, v.game.view_x);
        const int32_t y = oa::base::geometry::whole_view_row(u->pos_y, u->pos_z, v.game.view_y);
        const auto& owner =
            require_hook(h.player, "unit owner", not_implemented)(h.context, u->seat);
        // A view that shows the unit elsewhere has both under it there.
        present::core::PicturePoint at{x, y};
        if (h.screen && !h.screen(h.context, {u->pos_x, u->pos_y, u->pos_z}, at))
            continue;
        if (owner.index != viewer && !(d.debug && d.cheats))
            continue;
        if (d.bars) {
            ui_hud_draw_selection_plate(v, *u, at.x, wrap_add(at.y, bar_y));
            if (int32_t(u->squad_index) > 0)
                squad(v, owner, int32_t(u->squad_index), at.x, at.y);
        }
        int32_t line_y = wrap_add(at.y, over_bar_y);
        if (count > 0) {
            over_bar(v, std::to_string(count), at.x, line_y);
            line_y = wrap_sub(line_y, over_bar_step);
        }
        if (d.bars && h.counters)
            if (const auto line = h.counters(h.context, *u); !line.empty())
                over_bar(v, line, at.x, line_y);
    }
}
} // namespace

void visit_drawn_units(
    const KingdomsGame& game,
    std::span<const KingdomsUnit> units,
    std::span<const uint16_t> hot_ids,
    void* context,
    void (*visit)(void* context, const KingdomsUnit& unit)
) {
    const int32_t camera = game.view_y / cell_size;
    for (int32_t i = 0; i < game.hot_index; ++i) {
        const auto id = at(hot_ids, i, "hot ids");
        if (!id)
            continue;
        const auto& unit = at(units, id, "battle units");
        if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.script &&
            battle_row(unit, camera, game.sort_rows) >= 0)
            visit(context, unit);
    }
}

void ui_hud_refresh_selection(BattleView& v, int32_t draw) {
    constexpr int32_t shift = 0x198;
    const auto& h = v.hooks;
    const auto& d = v.display;
    auto& g = v.game;
    phase(v, 5);
    const auto lock = lock_frame(h);
    const auto device = lock.device;
    require_hook(h.pass, "selection pass", not_implemented)(h.context, device, scene_pass);
    require_hook(h.state, "selection state", not_implemented)(h.context, device, scene_state);
    if (d.blood && d.blood_spots && d.spots_node)
        require_hook(h.node, "ground spots", not_implemented)(h.context, d.spots_node);
    phase(v, 6);
    const uint8_t viewer = g.periodic_seat;
    const int32_t camera = g.view_y / cell_size;
    collect(v, camera);
    int32_t top = camera - top_margin;
    // Only the classic window keeps its deferred marks after the walk.
    int32_t height = v.feature_reach && g.sort_rows > 0 ? g.sort_rows : v.rows.rows;
    int32_t skip = 0;
    if (top < 0) {
        skip = -top;
        height = wrap_add(height, top);
        top = 0;
    }
    if (wrap_sub(g.map_tiles_y, 1) < wrap_add(height, top))
        height = wrap_sub(wrap_sub(g.map_tiles_y, top), 1);
    int32_t left = g.view_x / cell_size - left_margin;
    int32_t width = v.feature_reach && g.sort_columns > 0 ? g.sort_columns : v.rows.columns;
    if (left < 0) {
        width = wrap_add(width, left);
        left = 0;
    }
    if (wrap_sub(g.map_tiles_x, 1) < wrap_add(width, left))
        width = wrap_sub(wrap_sub(g.map_tiles_x, left), 1);
    phase(v, 7);
    if (draw) {
        require_hook(h.bind, "bind scene", not_implemented)(h.context, device, line_stage, 0);
        for (int32_t row = 0; row < v.rows.rows; ++row)
            draw_row(v, row, Layer::nodes);
    }
    phase(v, 8);
    // A turned view draws the features it shows beside those of the window.
    const auto drawn = reached_cells(v, {left, top, width, height});
    for (int32_t i = 0; i < drawn.height; ++i)
        features(v, drawn.left, drawn.width, drawn.top + i, viewer, false);
    phase(v, 9);
    const int32_t first_row = skip + drawn.top - top + v.turned_rows;
    if (draw)
        pose_rows(v, first_row, first_row + drawn.height, Layer::ground);
    for (int32_t i = 0; i < drawn.height; ++i) {
        const int32_t row = first_row + i;
        if (draw && row >= 0 && row < v.rows.rows)
            draw_row(v, row, Layer::ground);
        phase(v, 10);
        features(v, drawn.left, drawn.width, drawn.top + i, viewer, true);
        phase(v, 12);
    }
    if (v.feature_reach)
        forget_deferred(v, drawn, {left, top, width, height});
    if (draw) {
        require_hook(h.effects, "visible effects", not_implemented)(h.context);
        phase(v, 14);
        sim::combat::sim_step_idle_shots(v.shots, v.flight);
        phase(v, 15);
        const auto& sight = v.sight;
        sim::visibility::draw_los_culled_effects(
            *require_hook(sight.effects, "effect owner", not_implemented),
            g,
            *require_hook(sight.settings, "match settings", not_implemented),
            at(std::span(g.players), g.periodic_seat, "periodic seat"),
            sight.words.data(),
            sight.bytes.data(),
            sight.effect_hooks
        );
        phase(v, 16);
        pose_rows(v, 0, v.rows.rows, Layer::remaining);
        for (int32_t row = 0; row < v.rows.rows; ++row)
            draw_row(v, row, Layer::remaining);
    }
    phase(v, 10);
    if (!d.bare && require_hook(h.key, "shift key", not_implemented)(h.context, shift)) {
        KingdomsUnit* cursor = nullptr;
        if (g.focus_unit) {
            const auto index = (g.focus_unit - g.unit_array_begin) / sizeof(KingdomsUnit);
            cursor = &at(std::span(v.tables.units, v.tables.unit_count), index, "focus unit");
        }
        sim::orders::refresh_selected_order_marks(g, v.tables, &cursor, v.orders);
    }
    if (draw && !d.bare && h.over_orders)
        h.over_orders(h.context);
    phase(v, 13);
    if (draw) {
        bars(v, viewer);
        phase(v, 17);
        h.state(h.context, device, finish_state);
        h.pass(h.context, device, scene_pass);
        h.state(h.context, device, scene_state);
        if (d.overlay)
            require_hook(h.node, "overlay node", not_implemented)(h.context, d.overlay);
    }
    if (!d.bare)
        require_hook(h.input, "input marker", not_implemented)(h.context, g.input_block);
}

namespace {
constexpr uint32_t ticks_per_second = 30;
constexpr uint32_t ticks_per_minute = 1800;
constexpr uint32_t ticks_per_hour = 108000;
constexpr size_t line_bytes = 128;

/// Prints the unit's build figures, then optional movement and weapon details.
void debug_lines(BattleView& v) {
    const auto& h = v.hooks;
    const auto& d = v.display;
    const auto& ui = enter(h);
    int32_t width{}, height{};
    if (v.text_handler)
        gui::measure_text(*v.text_handler, font_slot, &width, &height, "A", v.text_hooks);
    const auto* unit = hovered_unit({v.game, {v.tables.units, v.tables.unit_count}});
    if (unit) {
        constexpr int32_t debug_x = 68;
        constexpr double first_gap = 2.5;
        constexpr double next_gap = 1.5;
        constexpr double fixed_scale = 1.0 / 65536;
        constexpr double velocity_scale = 30.0 / 65536;
        constexpr double tick_seconds = 1.0 / 30;
        const auto& def =
            require_hook(h.definition, "unit definition", not_implemented)(h.context, unit->def);
        char line[line_bytes]{};
        int32_t y = wrap_sub(d.height, bar_height);
        auto print = [&](double gap) {
            y = truncate_low32(double(y) - height * gap);
            text::startup::text_draw_glyphs(ui, debug_x, y, line, font_slot, text_limit, v.text);
        };
        std::snprintf(
            line,
            sizeof line,
            "%.*s:  hp=%i, buildtime=%i, buildrate=%i",
            int(sizeof def.unitname),
            def.unitname,
            int32_t(def.max_damage),
            truncate_low32(def.build_time),
            truncate_low32(def.worker_time)
        );
        print(first_gap);
        if (d.details && d.debug && d.cheats) {
            std::snprintf(
                line,
                sizeof line,
                "MaxMana = %f  ManaRecharge = %f",
                double(def.max_mana),
                double(def.mana_recharge)
            );
            print(next_gap);
            std::snprintf(
                line,
                sizeof line,
                "MaxVel. = %f (water:%f, road:%f)  ManeuverLeash = %i",
                def.max_velocity * fixed_scale,
                def.water_multiplier * fixed_scale,
                def.road_multiplier * fixed_scale,
                int(def.maneuver_leash)
            );
            print(next_gap);
            const oa_ref32 weapons[] = {def.weapon_1, def.weapon_2, def.weapon_3};
            for (size_t i = 0; i < std::size(weapons); ++i) {
                if (!unit->weapons[i].weapon || !weapons[i])
                    continue;
                const auto& w = require_hook(h.weapon, "weapon definition", not_implemented)(
                    h.context, weapons[i]
                );
                const uint32_t velocity = uint32_t(w.velocity_divisor) * w.velocity_step;
                y = wrap_sub(y, height);
                std::snprintf(
                    line,
                    sizeof line,
                    "Range = %i, Velocity = %f, AreaOfEffect = %i",
                    w.range,
                    velocity * velocity_scale,
                    int(uint16_t(w.area_of_effect) >> 1)
                );
                print(next_gap);
                const double mana = require_hook(h.mana_per_shot, "mana per shot", not_implemented)(
                    h.context, w, *unit
                );
                std::snprintf(
                    line,
                    sizeof line,
                    "Damage = %i, Reload Time = %f, ManaPerShot = %f",
                    int(uint16_t(w.damage_default)),
                    uint16_t(w.reload_time) * tick_seconds,
                    mana
                );
                print(next_gap);
                std::snprintf(
                    line, sizeof line, "Weapon %i:  %.*s", int(i), int(sizeof w.name), w.name
                );
                print(next_gap);
            }
        }
    }
    leave(h);
}

/// Measures and draws the clock or the lagging player's name.
void status_line(BattleView& v, const char* line, bool clock) {
    constexpr int32_t clock_inset = 138;
    constexpr int32_t clock_y = 10;
    constexpr int32_t lag_x = 5;
    constexpr int32_t lag_inset = 53;
    const auto& h = v.hooks;
    const auto& ui = enter(h);
    int32_t width{}, height{};
    if (v.text_handler)
        gui::measure_text(*v.text_handler, font_slot, &width, &height, line, v.text_hooks);
    const auto x = clock ? wrap_sub(wrap_sub(v.display.width, width), clock_inset) : lag_x;
    const auto y = clock ? clock_y : wrap_sub(wrap_sub(v.display.height, height), lag_inset);
    text::startup::text_draw_glyphs(ui, x, y, line, font_slot, text_limit, v.text);
    leave(h);
}

/// Fills the extra space below and beside the fixed-size panels.
void panel_fills(const BattleView& v, oa_ref32 device) {
    constexpr int32_t menu_top = 128;
    const auto& h = v.hooks;
    const auto& d = v.display;
    enter(h);
    if (require_hook(h.panel, "find panel", not_implemented)(h.context, "InGameDesktop", "Panel")) {
        require_hook(h.state, "panel state", not_implemented)(h.context, device, textured);
        if (const auto* bar = h.panel(h.context, "BottomBar", "Panel"))
            quad(
                h,
                device,
                d.filler_texture,
                bar->width,
                wrap_sub(d.height, bar->height),
                d.width,
                d.height,
                0,
                1
            );
        if (const auto* menu = h.panel(h.context, "UnitMenu", "Panel"))
            quad(
                h,
                device,
                d.filler_texture,
                wrap_sub(d.width, menu->width),
                menu_top,
                d.width,
                d.height,
                0,
                1
            );
    }
    leave(h);
}

} // namespace

void ui_hud_follow_rate(BattleFrameDisplay& d) {
    constexpr int32_t normal_speed = 30;
    if (!d.automatic)
        d.speed = normal_speed;
    else if (d.rate < wrap_sub(d.speed, d.margin))
        d.speed = wrap_sub(d.speed, 1);
    else if (wrap_add(d.speed, d.margin) < d.rate)
        d.speed = wrap_add(d.speed, 1);
}

void ui_hud_refresh_ingame_desktop(BattleView& v, int32_t draw) {
    constexpr int32_t base_width = 640;
    constexpr int32_t base_height = 480;
    constexpr uint16_t slowing = 4;
    const auto& h = v.hooks;
    auto& d = v.display;
    const auto lock = lock_frame(h);
    const auto device = lock.device;
    require_hook(h.clip, "battle viewport", not_implemented)(
        h.context, device, {0, 0, wrap_sub(d.width, panel_width), wrap_sub(d.height, bar_height)}
    );
    phase(v, 21);
    sim::map::map_draw_terrain(
        v.game,
        v.plots,
        v.texels,
        v.tiles,
        v.wave_a,
        v.wave_b,
        v.waves,
        v.terrain_x,
        v.terrain_y,
        v.terrain
    );
    if (!d.bare)
        ui_hud_draw_footprint_cells(v.cells, v.overlay);
    phase(v, 3);
    ui_hud_refresh_selection(v, draw);
    if (d.motion && d.debug && d.cheats && draw) {
        auto* selected = oa::sim::selection_shared::next_selected<KingdomsUnit>(
            v.first_slot, v.last_slot, v.first_slot, false, [&](uint16_t id) -> KingdomsUnit* {
                auto* unit = live_unit(v, id);
                return unit && (unit->flags & sim::orders::k_order_selected) ? unit : nullptr;
            }
        );
        require_hook(h.motion, "movement display", not_implemented)(h.context, selected);
    }
    if (draw && !d.hide_sight) {
        auto& picture =
            require_hook(h.shroud_picture, "shroud picture", not_implemented)(h.context);
        const auto& sight = v.sight;
        sim::visibility::draw_shroud(
            picture,
            v.game,
            *require_hook(sight.settings, "match settings", not_implemented),
            at(std::span(v.game.players), v.game.periodic_seat, "periodic seat"),
            sight.words.data(),
            sight.bytes.data(),
            sight.frame,
            sight.device,
            sight.minimap
        );
    }
    phase(v, 4);
    if (d.bare) {
        require_hook(h.reset, "restore surface", not_implemented)(h.context, device);
        ui_hud_follow_rate(d);
        phase(v, 5);
        return;
    }
    const bool after = require_hook(h.cursor, "cursor", not_implemented)(h.context).expanded != 0;
    if (!after && draw)
        require_hook(h.ghost, "build preview", not_implemented)(h.context);
    require_hook(h.reset, "restore surface", not_implemented)(h.context, device);
    if (h.prepare_hud)
        h.prepare_hud(h.context, d);
    const auto& cursor = h.cursor(h.context);
    require_hook(h.frame, "radar frame", not_implemented)(h.context, cursor);
    if (after && draw)
        require_hook(h.ghost, "build preview", not_implemented)(h.context);
    if (d.stats)
        require_hook(h.stats, "unit statistics", not_implemented)(h.context);
    if (d.builder)
        require_hook(h.builder, "builder probe", not_implemented)(h.context);
    if (d.traffic)
        require_hook(h.traffic, "traffic readout", not_implemented)(h.context);
    if (d.debug && d.cheats && draw)
        debug_lines(v);
    ui_hud_follow_rate(d);
    phase(v, 5);
    if (draw && !d.chat_layout.enabled)
        ui_hud_draw_messages(v.game, d.message_limit, d.show_all_messages, d.width, v.messages);
    if (draw && d.chat_layout.enabled) {
        const auto log = kingdoms_message_log(d.width, d.height);
        for (const auto& place : oa::ui::message_log::message_log_places(
                 d.chat_layout, log.area, log.corner, log.step, 1
             ))
            ui_hud_draw_messages(
                v.game, d.message_limit, d.show_all_messages, d.width, v.messages, &place
            );
    }
    h.reset(h.context, device);
    char line[line_bytes]{};
    if (d.time) {
        const uint32_t ticks = v.game.sim_tick;
        const uint32_t hours = ticks / ticks_per_hour;
        const int32_t rest = int32_t(ticks - hours * ticks_per_hour);
        const int32_t minutes = rest / int32_t(ticks_per_minute);
        const int32_t seconds =
            (rest - minutes * int32_t(ticks_per_minute)) / int32_t(ticks_per_second);
        const char* label =
            require_hook(h.label, "clock label", not_implemented)(h.context, "Game Time");
        std::snprintf(
            line, sizeof line, "%s : %02d:%02d:%02d", label, int(hours), minutes, seconds
        );
        status_line(v, line, true);
    }
    if (v.game.pause_bit & slowing) {
        const auto& player = require_hook(h.player, "lagging player", not_implemented)(
            h.context, v.game.behind_seat
        );
        const char* label =
            require_hook(h.label, "lag label", not_implemented)(h.context, "SLOWING DOWN");
        std::snprintf(line, sizeof line, "%s %.*s", label, int(sizeof player.name), player.name);
        status_line(v, line, false);
    }
    if (d.width > base_width || d.height > base_height)
        panel_fills(v, device);
    if (h.finish_hud)
        h.finish_hud(h.context, d);
    if (v.game.phase_timer.gap && draw)
        require_hook(h.path, "path display", not_implemented)(h.context);
    phase(v, 5);
}
} // namespace oa::kingdoms::ui::hud
