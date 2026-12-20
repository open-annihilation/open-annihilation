// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle frame and selection drawing.
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/base/game_math.hpp"
#include "oa/sim/selection_shared.hpp"

#include <array>
#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::ui::hud {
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

/// Ends the frame at the first missing service.
template <class T>
T need(T service, const char* name) {
    if (!service)
        not_implemented(name);
    return service;
}

/// Checks an index against the storage supplied by the match.
template <class T, size_t Extent>
T& at(std::span<T, Extent> store, size_t index, const char* name) {
    if (index >= store.size())
        not_implemented(name);
    return store[index];
}

/// Adds two signed coordinates with 32-bit wraparound.
int32_t add(int32_t a, int32_t b) {
    return int32_t(uint32_t(a) + uint32_t(b));
}

/// Subtracts two signed coordinates with 32-bit wraparound.
int32_t sub(int32_t a, int32_t b) {
    return int32_t(uint32_t(a) - uint32_t(b));
}

/// Opens one drawing level on the shared device.
oa_ref32 acquire(const BattleFrameHooks& h) {
    const auto holder = need(h.holder, "drawing holder")(h.context);
    return need(h.acquire, "acquire device")(h.context, holder);
}

/// Finishes one drawing level.
void release(const BattleFrameHooks& h) {
    const auto holder = need(h.holder, "drawing holder")(h.context);
    need(h.release, "release device")(h.context, holder);
}

/// Enters the current text context.
const KingdomsUi& enter(const BattleFrameHooks& h) {
    const auto lock = need(h.text_lock, "text lock")(h.context);
    return need(h.enter, "enter text")(h.context, lock);
}

/// Leaves the current text context.
void leave(const BattleFrameHooks& h) {
    const auto lock = need(h.text_lock, "text lock")(h.context);
    need(h.leave, "leave text")(h.context, lock);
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
    need(h.quad, "draw quad")(h.context, device, texture, std::span{corners}, unit);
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
        not_implemented("ring health range");
    if (current < half)
        return (current * full / half | red) << green_shift;
    return ((maximum * full - current * full) / half << red_shift) | green;
}

/// Loads the model and caches its greatest piece height on first use.
void prepare_model(KingdomsUnitDef& def, const BattleFrameHooks& h) {
    if (def.model != 0)
        return;
    need(h.open_models, "model cache")(h.context);
    const char* name = def.object_name ? need(h.object_name, "model name")(h.context, def) : "";
    const std::string_view fallback(def.unitname, sizeof def.unitname);
    def.model = need(h.load_model, "load model")(
        h.context, *name ? std::string_view(name) : fallback.substr(0, fallback.find('\0'))
    );
    def.extent_or_model = need(h.extent, "model extent")(h.context, def.model);
}

} // namespace

std::span<const std::string_view> not_implemented_selection() noexcept {
    return {};
}

void ui_hud_draw_selection_plate(
    const BattleView& v, const KingdomsUnit& unit, int32_t x, int32_t y
) {
    constexpr uint32_t steps = 30;
    constexpr int32_t half_width = 16;
    constexpr int32_t above = 2;
    constexpr int32_t below = 3;
    const auto& h = v.hooks;
    const auto device = acquire(h);
    need(h.state, "bar texture state")(h.context, device, textured);
    h.state(h.context, device, bar_state);
    if (unit.health > 0) {
        const uint32_t maximum =
            need(h.definition, "unit definition")(h.context, unit.def).max_damage;
        if (!maximum)
            not_implemented("bar health range");
        const uint32_t row = uint32_t(unit.health) * steps / maximum;
        const float scale = v.display.bar_scale;
        quad(
            h,
            device,
            v.display.bar_texture,
            sub(x, half_width),
            sub(y, above),
            add(x, half_width),
            add(y, below),
            float(row) * scale,
            float(row + 1) * scale,
            &unit
        );
    }
    release(h);
}

void ui_hud_pose_unit_model(const BattleView& v, const KingdomsUnit& unit) {
    if (v.display.hide_ring)
        return;
    const auto& h = v.hooks;
    auto& def = need(h.definition, "unit definition")(h.context, unit.def);
    const auto colour = ring_colour(unit.health, def.max_damage);
    prepare_model(def, h);
    AxisVector low{}, high{};
    need(h.bounds, "model bounds")(h.context, def.model, low, high, 0);
    constexpr double expansion = 1.2;
    const int32_t radius_x = truncate_low32((sub(high.x, low.x) / 2) * expansion);
    const int32_t radius_z = truncate_low32((sub(high.z, low.z) / 2) * expansion);
    const AxisVector centre{add(low.x, high.x) / 2, add(low.y, high.y) / 2, add(low.z, high.z) / 2};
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
            add(centre.x, oa::base::game_math::sine_scaled(angle, radius_x)),
            centre.y,
            add(centre.z, oa::base::game_math::cosine_scaled(angle, radius_z))
        };
    }
    const uint32_t origin_x = uint32_t(unit.pos_x) - (uint32_t(v.game.view_x) << fixed_bits);
    const uint32_t origin_z = uint32_t(unit.pos_z) - (uint32_t(v.game.view_y) << fixed_bits);
    const sim::core::battle::AxisAngles pose{
        int16_t(unit.bank), int16_t(unit.heading), int16_t(unit.pitch)
    };
    std::array<TerrainVertex, count> vertices{};
    for (size_t i = 0; i < count; ++i) {
        AxisVector rotated{};
        sim::core::battle::sim_rotate_vector_three_axes(points[i], rotated, pose);
        const auto x = int16_t(((origin_x + uint32_t(rotated.x)) >> fixed_bits) + (i >= reverse));
        const int32_t height = add(unit.pos_y, rotated.y) >> fixed_bits;
        const int32_t y = (int32_t(origin_z - uint32_t(rotated.z)) >> fixed_bits) - (height >> 1);
        vertices[i] = {float(x), float(y), 0, 1, colour, 0, 0, 0};
    }
    const auto device = acquire(h);
    need(h.bind, "bind lines")(h.context, device, line_stage, 0);
    need(h.lines, "draw lines")(h.context, device, line_list, vertices);
    release(h);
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
    auto& u = need(v.tables.units, "battle units")[slot];
    return (u.flags & OA_KINGDOMS_UNIT_ALIVE) ? &u : nullptr;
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
        int32_t row = (unit->pos_z >> fixed_bits) / cell_size - camera + top_margin;
        if (row < 0) {
            if (row < -v.turned_rows)
                continue;
            row = 0;
        }
        if (row >= r.rows)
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

/// Visits one depth row for the requested layer, checking live flags afresh.
void draw_row(BattleView& v, int32_t row, Layer layer) {
    const auto& h = v.hooks;
    const auto& r = v.rows;
    constexpr uint32_t ground = 1;
    for (uint32_t i = 0; i < r.counts[row]; ++i) {
        const auto ref = at(r.units, size_t(row) * r.columns + i, "battle row units");
        if (!ref)
            continue;
        const auto index = (ref - v.game.unit_array_begin) / sizeof(KingdomsUnit);
        auto& u = at(std::span(v.tables.units, v.tables.unit_count), index, "battle units");
        if (!(u.flags & OA_KINGDOMS_UNIT_ALIVE))
            continue;
        if (layer == Layer::nodes) {
            const auto node =
                need(h.model_object, "unit model")(h.context, u.script_machine).wake_emitter;
            if (node)
                need(h.node, "draw node")(h.context, node);
        } else if (
            ((u.flags & sim::orders::k_order_occupancy) == ground) == (layer == Layer::ground)
        ) {
            if (u.flags & sim::orders::k_order_selected)
                ui_hud_pose_unit_model(v, u);
            if (u.script)
                need(h.model, "draw model")(h.context, u);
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
            need(h.visible, "feature sight")(
                h.context,
                v.game.players[viewer],
                int16_t(x),
                int16_t(z),
                int16_t(def.footprint_x),
                int16_t(def.footprint_z),
                plot.height
            ))
            need(h.feature, "draw feature")(h.context, plot, x, z);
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
    const auto& table = need(h.squads, "squad table")(h.context, owner);
    if (sim::ai::squads::sim_squad_field(&owner, number, table))
        label[length++] = 'F';
    text::startup::text_draw_glyphs(
        ui,
        sub(x, half_glyph + (length - 1) * glyph),
        add(y, label_y),
        label,
        font_slot,
        text_limit,
        v.text
    );
    leave(h);
}

/// Draws bars for the viewer's units and, in debug mode, for other seats too.
void bars(BattleView& v, uint8_t viewer) {
    constexpr int32_t bar_y = 10;
    const auto& d = v.display;
    const auto& h = v.hooks;
    for (int32_t i = 0; i < v.game.hot_index; ++i) {
        auto* u = live_unit(v, at(v.hot_ids, i, "hot ids"));
        if (!u || (u->flags & hidden) || !d.bars)
            continue;
        const int32_t x = sub(u->pos_x >> fixed_bits, v.game.view_x);
        const int32_t y =
            sub((u->pos_z >> fixed_bits) - ((u->pos_y >> fixed_bits) >> 1), v.game.view_y);
        const auto& owner = need(h.player, "unit owner")(h.context, u->seat);
        if (owner.index == viewer || (d.debug && d.cheats))
            ui_hud_draw_selection_plate(v, *u, x, add(y, bar_y));
        if (int32_t(u->squad_index) > 0 && (owner.index == viewer || (d.debug && d.cheats)))
            squad(v, owner, int32_t(u->squad_index), x, y);
    }
}
} // namespace

void ui_hud_refresh_selection(BattleView& v, int32_t draw) {
    constexpr int32_t shift = 0x198;
    const auto& h = v.hooks;
    const auto& d = v.display;
    auto& g = v.game;
    phase(v, 5);
    const auto device = acquire(h);
    need(h.pass, "selection pass")(h.context, device, scene_pass);
    need(h.state, "selection state")(h.context, device, scene_state);
    if (d.blood && d.blood_spots && d.spots_node)
        need(h.node, "ground spots")(h.context, d.spots_node);
    phase(v, 6);
    const uint8_t viewer = g.periodic_seat;
    const int32_t camera = g.view_y / cell_size;
    collect(v, camera);
    int32_t top = camera - top_margin;
    int32_t height = v.rows.rows;
    int32_t skip = 0;
    if (top < 0) {
        skip = -top;
        height = add(height, top);
        top = 0;
    }
    if (sub(g.map_tiles_y, 1) < add(height, top))
        height = sub(sub(g.map_tiles_y, top), 1);
    int32_t left = g.view_x / cell_size - left_margin;
    int32_t width = v.rows.columns;
    if (left < 0) {
        width = add(width, left);
        left = 0;
    }
    if (sub(g.map_tiles_x, 1) < add(width, left))
        width = sub(sub(g.map_tiles_x, left), 1);
    phase(v, 7);
    if (draw) {
        need(h.bind, "bind scene")(h.context, device, line_stage, 0);
        for (int32_t row = 0; row < v.rows.rows; ++row)
            draw_row(v, row, Layer::nodes);
    }
    phase(v, 8);
    for (int32_t i = 0; i < height; ++i)
        features(v, left, width, top + i, viewer, false);
    phase(v, 9);
    for (int32_t i = 0; i < height; ++i) {
        if (draw)
            draw_row(v, skip + i, Layer::ground);
        phase(v, 10);
        features(v, left, width, top + i, viewer, true);
        phase(v, 12);
    }
    if (draw) {
        need(h.effects, "visible effects")(h.context);
        phase(v, 14);
        sim::combat::sim_step_idle_shots(v.shots, v.flight);
        phase(v, 15);
        const auto& sight = v.sight;
        sim::visibility::draw_los_culled_effects(
            *need(sight.effects, "effect owner"),
            g,
            *need(sight.settings, "match settings"),
            at(std::span(g.players), g.periodic_seat, "periodic seat"),
            sight.words.data(),
            sight.bytes.data(),
            sight.effect_hooks
        );
        phase(v, 16);
        for (int32_t row = 0; row < v.rows.rows; ++row)
            draw_row(v, row, Layer::remaining);
    }
    phase(v, 10);
    if (need(h.key, "shift key")(h.context, shift)) {
        KingdomsUnit* cursor = nullptr;
        if (g.focus_unit) {
            const auto index = (g.focus_unit - g.unit_array_begin) / sizeof(KingdomsUnit);
            cursor = &at(std::span(v.tables.units, v.tables.unit_count), index, "focus unit");
        }
        sim::orders::refresh_selected_order_marks(g, v.tables, &cursor, v.orders);
    }
    phase(v, 13);
    if (draw) {
        bars(v, viewer);
        phase(v, 17);
        h.state(h.context, device, finish_state);
        h.pass(h.context, device, scene_pass);
        h.state(h.context, device, scene_state);
        if (d.overlay)
            need(h.node, "overlay node")(h.context, d.overlay);
    }
    need(h.input, "input marker")(h.context, g.input_block);
    release(h);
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
        const auto& def = need(h.definition, "unit definition")(h.context, unit->def);
        char line[line_bytes]{};
        int32_t y = sub(d.height, bar_height);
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
                const auto& w = need(h.weapon, "weapon definition")(h.context, weapons[i]);
                const uint32_t velocity = uint32_t(w.velocity_divisor) * w.velocity_step;
                y = sub(y, height);
                std::snprintf(
                    line,
                    sizeof line,
                    "Range = %i, Velocity = %f, AreaOfEffect = %i",
                    w.range,
                    velocity * velocity_scale,
                    int(uint16_t(w.area_of_effect) >> 1)
                );
                print(next_gap);
                const double mana = need(h.mana_per_shot, "mana per shot")(h.context, w, *unit);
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
    const auto x = clock ? sub(sub(v.display.width, width), clock_inset) : lag_x;
    const auto y = clock ? clock_y : sub(sub(v.display.height, height), lag_inset);
    text::startup::text_draw_glyphs(ui, x, y, line, font_slot, text_limit, v.text);
    leave(h);
}

/// Fills the extra space below and beside the fixed-size panels.
void panel_fills(const BattleView& v, oa_ref32 device) {
    constexpr int32_t menu_top = 128;
    const auto& h = v.hooks;
    const auto& d = v.display;
    enter(h);
    if (need(h.panel, "find panel")(h.context, "InGameDesktop", "Panel")) {
        need(h.state, "panel state")(h.context, device, textured);
        if (const auto* bar = h.panel(h.context, "BottomBar", "Panel"))
            quad(
                h,
                device,
                d.filler_texture,
                bar->width,
                sub(d.height, bar->height),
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
                sub(d.width, menu->width),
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
    else if (d.rate < sub(d.speed, d.margin))
        d.speed = sub(d.speed, 1);
    else if (add(d.speed, d.margin) < d.rate)
        d.speed = add(d.speed, 1);
}

void ui_hud_refresh_ingame_desktop(BattleView& v, int32_t draw) {
    constexpr int32_t base_width = 640;
    constexpr int32_t base_height = 480;
    constexpr uint16_t slowing = 4;
    const auto& h = v.hooks;
    auto& d = v.display;
    const auto device = acquire(h);
    need(h.clip, "battle viewport")(
        h.context, device, {0, 0, sub(d.width, panel_width), sub(d.height, bar_height)}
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
        need(h.motion, "movement display")(h.context, selected);
    }
    if (draw && !d.hide_sight) {
        auto& picture = need(h.shroud_picture, "shroud picture")(h.context);
        const auto& sight = v.sight;
        sim::visibility::draw_shroud(
            picture,
            v.game,
            *need(sight.settings, "match settings"),
            at(std::span(v.game.players), v.game.periodic_seat, "periodic seat"),
            sight.words.data(),
            sight.bytes.data(),
            sight.frame,
            sight.device,
            sight.minimap
        );
    }
    phase(v, 4);
    const bool after = need(h.cursor, "cursor")(h.context).expanded != 0;
    if (!after && draw)
        need(h.ghost, "build preview")(h.context);
    need(h.reset, "restore surface")(h.context, device);
    const auto& cursor = h.cursor(h.context);
    need(h.frame, "radar frame")(h.context, cursor);
    if (after && draw)
        need(h.ghost, "build preview")(h.context);
    if (d.stats)
        need(h.stats, "unit statistics")(h.context);
    if (d.builder)
        need(h.builder, "builder probe")(h.context);
    if (d.traffic)
        need(h.traffic, "traffic readout")(h.context);
    if (d.debug && d.cheats && draw)
        debug_lines(v);
    ui_hud_follow_rate(d);
    phase(v, 5);
    if (draw)
        ui_hud_draw_messages(v.game, d.message_limit, d.show_all_messages, d.width, v.messages);
    h.reset(h.context, device);
    char line[line_bytes]{};
    if (d.time) {
        const uint32_t ticks = v.game.sim_tick;
        const uint32_t hours = ticks / ticks_per_hour;
        const int32_t rest = int32_t(ticks - hours * ticks_per_hour);
        const int32_t minutes = rest / int32_t(ticks_per_minute);
        const int32_t seconds =
            (rest - minutes * int32_t(ticks_per_minute)) / int32_t(ticks_per_second);
        const char* label = need(h.label, "clock label")(h.context, "Game Time");
        std::snprintf(
            line, sizeof line, "%s : %02d:%02d:%02d", label, int(hours), minutes, seconds
        );
        status_line(v, line, true);
    }
    if (v.game.pause_bit & slowing) {
        const auto& player = need(h.player, "lagging player")(h.context, v.game.behind_seat);
        const char* label = need(h.label, "lag label")(h.context, "SLOWING DOWN");
        std::snprintf(line, sizeof line, "%s %.*s", label, int(sizeof player.name), player.name);
        status_line(v, line, false);
    }
    if (d.width > base_width || d.height > base_height)
        panel_fills(v, device);
    if (v.game.phase_timer.gap && draw)
        need(h.path, "path display")(h.context);
    phase(v, 5);
    release(h);
}
} // namespace oa::kingdoms::ui::hud
