// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle diagnostics, selection outlines and the building preview.

#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"

#include "oa/base/geometry/camera.hpp"
#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/ui/hud.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/ui/traffic_readout.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <span>
#include <utility>

namespace oa::kingdoms::ui::hud {
using oa::base::game_math::wrap_sub;

namespace {

constexpr uint32_t readout_white = 0xffffffff;
constexpr uint32_t readout_style = 0x200;
constexpr int32_t full_percent = 100;

using present::core::require_hook;

/// Locks the text manager and measures the height of a capital letter in pixels.
int32_t begin_text(const ReadoutHooks& hooks) {
    const auto service = require_hook(hooks.lock, "lock", not_implemented)(hooks.context);
    constexpr int32_t default_font = -1;
    int32_t width{}, height{};
    if (service.handler)
        gui::measure_text(*service.handler, default_font, &width, &height, "A", service.hooks);
    return height;
}

/// Releases the panel's text lock.
void end_text(const ReadoutHooks& hooks) {
    require_hook(hooks.unlock, "unlock", not_implemented)(hooks.context);
}

/// Formats one line of the panel and draws it before reusing the buffer.
template <class... Args>
void line(const ReadoutHooks& hooks, int32_t x, int32_t y, const char* format, Args... args) {
    constexpr size_t line_bytes = 128;
    if constexpr (sizeof...(args) == 0) {
        require_hook(hooks.text, "text", not_implemented)(
            hooks.context, x, y, format, readout_white, readout_style
        );
    } else {
        char buffer[line_bytes]{};
        std::snprintf(buffer, sizeof buffer, format, args...);
        require_hook(hooks.text, "text", not_implemented)(
            hooks.context, x, y, buffer, readout_white, readout_style
        );
    }
}

/// Reads a time in seconds from its pair of low and high words.
double seconds_from_words(int32_t low, int32_t high) {
    constexpr int word_bits = 32;
    return std::bit_cast<double>(
        (static_cast<uint64_t>(high) << word_bits) | static_cast<uint32_t>(low)
    );
}

/// Rounds the quotient and product to double before adding half and truncating.
int32_t rounded_rate(double seconds, double divisor, double scale) {
    volatile double ratio = seconds / divisor;
    volatile double scaled = ratio * scale;
    return oa::base::game_math::truncate_low32(scaled + 0.5);
}

} // namespace

void ui_hud_format_bandwidth(
    oa::netgame::TrafficStats& stats,
    int32_t view_height,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const ReadoutHooks& hooks
) {
    namespace traffic = oa::ui::traffic_readout;
    using oa::netgame::TrafficStats;
    constexpr traffic::Counters counters{
        .sent_bytes = {offsetof(TrafficStats, sent_bytes)},
        .received_bytes = {offsetof(TrafficStats, received_bytes)},
        .sampled_sent_bytes = {offsetof(TrafficStats, rates.sampled_sent_bytes)},
        .sampled_received_bytes = {offsetof(TrafficStats, rates.sampled_received_bytes)},
        .send_rate = {offsetof(TrafficStats, rates.send_rate)},
        .receive_rate = {offsetof(TrafficStats, rates.receive_rate)},
        .sample_time = {offsetof(TrafficStats, rates.sample_time)}
    };
    const traffic::Place place{.origin_y = view_height, .label_x = 3, .label_rise = 95};

    struct Panel {
        const ReadoutHooks& draw;
        int32_t height{};
    } panel{hooks, begin_text(hooks)};

    traffic::Canvas canvas{};
    canvas.user = &panel;
    canvas.font_height = [](void* context) { return static_cast<Panel*>(context)->height; };
    canvas.text = [](void* context, int x, int y, const char* text, uint32_t colour) {
        const auto& draw = static_cast<Panel*>(context)->draw;
        require_hook(draw.text, "text", not_implemented)(
            draw.context, x, y, text, colour, readout_style
        );
    };
    canvas.fill = [](void* context, int x, int y, int width, int height, uint32_t colour) {
        const auto& draw = static_cast<Panel*>(context)->draw;
        require_hook(draw.fill, "fill", not_implemented)(
            draw.context, {x, y, x + width - 1, y + height - 1}, colour
        );
    };
    traffic::draw_rates(
        reinterpret_cast<uint8_t*>(&stats),
        sizeof stats,
        counters,
        media::video::video_scale_display_clock(display, clock),
        place,
        canvas,
        readout_white,
        readout_white,
        [](double kilobytes) {
            constexpr double tenths = 10.0;
            return rounded_rate(kilobytes, 1.0, tenths) / tenths;
        }
    );
    end_text(hooks);
}

void ui_hud_draw_percent_bar(const ReadoutRect& rect, int32_t percent, const ReadoutHooks& hooks) {
    require_hook(hooks.outline, "outline", not_implemented)(hooks.context, rect, readout_white);
    if (percent <= 0)
        return;
    const auto width = static_cast<uint32_t>(rect.x2) - static_cast<uint32_t>(rect.x1);
    const auto product = width * static_cast<uint32_t>(std::min(percent, full_percent));
    const auto filled = static_cast<int32_t>(product) / full_percent;
    ReadoutRect bar = rect;
    bar.x2 = static_cast<int32_t>(static_cast<uint32_t>(rect.x1) + static_cast<uint32_t>(filled));
    require_hook(hooks.fill, "fill", not_implemented)(hooks.context, bar, readout_white);
}

void ui_hud_format_path_debug(
    const sim::map::PathSearch& search,
    std::span<const int32_t, sim::map::search_seat_count> waiting,
    const KingdomsUnit* unit,
    const KingdomsUnitDef* definition,
    const ReadoutHooks& hooks
) {
    constexpr int32_t left_margin = 5;
    constexpr uint32_t first_row = 48;
    const auto height = static_cast<uint32_t>(begin_text(hooks));
    uint32_t y = first_row;
    const auto print = [&](const char* format, auto... args) {
        line(hooks, left_margin, static_cast<int32_t>(y), format, args...);
        y += height;
    };
    uint32_t total = 0;
    for (int32_t seat = 0; seat < sim::map::search_seat_count; ++seat) {
        const int32_t count = waiting[seat];
        if (count > 0) {
            total += static_cast<uint32_t>(count);
            print("player %d: %d units wanting search", seat, count);
        }
    }
    print("%d total units wanting search", static_cast<int32_t>(total));
    print("%d nodes in current/last search", search.expand_count);
    if (search.unit_slot &&
        (require_hook(unit, "search unit", not_implemented)->flags & OA_KINGDOMS_UNIT_ALIVE)) {
        print(
            "%s #%d in current search",
            require_hook(definition, "search definition", not_implemented)->unitname,
            unit->slot_index
        );
    } else {
        print("no current search unit");
    }
    const int32_t active = static_cast<int32_t>(
        static_cast<uint32_t>(search.pass_count) - static_cast<uint32_t>(search.empty_count)
    );
    if (active > 0) {
        const auto used = static_cast<uint32_t>(search.worked_count) * full_percent;
        const int32_t numerator = static_cast<int32_t>(used + static_cast<uint32_t>(active / 2));
        print(
            "%d non-idle updates, %d used (%d%%)", active, search.worked_count, numerator / active
        );
    }
    const int32_t searches = search.seed_count;
    if (searches > 0) {
        print(
            "%d search count (%d cancelled, %d sad)",
            searches,
            search.release_count,
            search.retry_total
        );
        const int32_t nodes = static_cast<int32_t>(
            static_cast<uint32_t>(search.expand_total) + static_cast<uint32_t>(searches / 2)
        );
        print("%d avg. nodes", nodes / searches);
    }
    const double seconds = seconds_from_words(search.before_band_a, search.before_band_b);
    if (seconds > 0) {
        constexpr double nanoseconds = 1'000'000'000.0;
        constexpr const char* phases[] = {
            "STRAIGHT", "STR.END", "DROP", "WALL", "FIND", "START", "NODE", "END"
        };
        for (int32_t i = 0; i < std::ssize(phases); ++i) {
            const auto time = seconds_from_words(search.band[2 * i], search.band[2 * i + 1]);
            const auto steps = search.tail_pace[i];
            if (steps == 0) {
                print("%s %d%%, 0 steps", phases[i], rounded_rate(time, seconds, full_percent));
            } else {
                const auto cost =
                    require_hook(hooks.step_cost, "step_cost", not_implemented)(hooks.context, i);
                const auto per_step = rounded_rate(time, steps, nanoseconds);
                print(
                    "%s %d%%, %d steps, %d nanosec./step (%d)",
                    phases[i],
                    rounded_rate(time, seconds, full_percent),
                    steps,
                    per_step,
                    cost
                );
            }
        }
    }
    end_text(hooks);
}

namespace {
constexpr double thousandths = 1000.0;
constexpr double millionths = 1000000.0;

/// Rounds a probe value to the displayed precision, with decimal ties away from zero.
/// Both scales multiply a single-precision value exactly in double precision.
double probe_decimal(float value, double scale) {
    return std::round(static_cast<double>(value) * scale) / scale;
}

constexpr int probe_text_x = 8;
constexpr uint32_t probe_padding = 3;

/// Computes a slot's unit token in the match pool.
oa_ref32 probe_token(const KingdomsGame& game, uint16_t slot) {
    return game.unit_array_begin + static_cast<uint32_t>(sizeof(KingdomsUnit)) * slot;
}

/// Returns the active unit at the selected slot, or null for an invalid selection.
const KingdomsUnit* probe_unit(const KingdomsGame& game, uint16_t slot, const ProbeHooks& probe) {
    const auto ref = probe_token(game, slot);
    if (!slot || !ref || ref < game.unit_array_begin || ref > game.unit_array_end)
        return nullptr;
    const auto& unit = require_hook(probe.unit, "unit", not_implemented)(probe.context, ref);
    return (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | sim::orders::k_order_held)) ==
                   OA_KINGDOMS_UNIT_ALIVE
               ? &unit
               : nullptr;
}

/// Resolves the type displayed after the unit number.
const KingdomsUnitDef& probe_def(const ProbeHooks& p, const KingdomsUnit& unit) {
    return *require_hook(
        require_hook(p.nearby.unit_definition, "unit_definition", not_implemented)(
            p.nearby.context, unit
        ),
        "definition",
        not_implemented
    );
}

/// Tests for an occupied human or computer seat on this machine.
bool probe_local(const KingdomsPlayer& seat) {
    constexpr uint8_t human = 1, computer = 2;
    return seat.occupied && (seat.status == human || seat.status == computer);
}

/// Keeps the vertical position of the next text line in game pixels.
struct ProbeRows {
    const ReadoutHooks& draw;
    int32_t y{};
    int32_t step{};

    /// Prints one line and moves down a row.
    template <class... Args>
    void print(const char* format, Args... args) {
        line(draw, probe_text_x, y, format, args...);
        y = static_cast<int32_t>(static_cast<uint32_t>(y) + static_cast<uint32_t>(step));
    }
};

/// Outlines the last frame's text area and starts the new probe.
ProbeRows open_probe(
    const ReadoutHooks& draw,
    int32_t bottom,
    const KingdomsUnit& unit,
    const KingdomsUnitDef& def,
    const KingdomsPlayer& seat,
    bool builder
) {
    constexpr int left = 5, builder_right = 406, unit_right = 356;
    constexpr uint32_t top_rows = 3, first_rows = 20, frame_colour = 0xff800080u;
    const uint32_t step = static_cast<uint32_t>(begin_text(draw)) + probe_padding;
    const uint32_t top = step * top_rows;
    const uint32_t base = bottom ? static_cast<uint32_t>(bottom) : step * first_rows;
    const ReadoutRect frame{
        left,
        static_cast<int32_t>(top),
        builder ? builder_right : unit_right,
        static_cast<int32_t>(base + 1)
    };
    require_hook(draw.outline, "outline", not_implemented)(draw.context, frame, frame_colour);
    ProbeRows rows{draw, static_cast<int32_t>(top + probe_padding), static_cast<int32_t>(step)};
    if (builder) {
        rows.print("Unit Builder Probe");
        rows.print("==================");
        rows.print("uid: %03d %s", unit.slot_index, def.unitname);
    } else {
        rows.print("Unit State Probe");
        rows.print("================");
        rows.print(
            "uid: %03d/%04x %s",
            unit.slot_index,
            static_cast<unsigned>(unit.slot_index),
            def.unitname
        );
    }
    rows.print(
        "playerno: %d '%s' %s - %s",
        seat.index,
        seat.name,
        probe_local(seat) ? "LOCAL" : "REMOTE",
        def.bmcode ? "MOBILE" : "BUILDING"
    );
    rows.print("controller: %d", seat.status);
    return rows;
}

/// Prints an order and its target before advancing to the next order.
void probe_queue(ProbeRows& rows, const ProbeHooks& p, oa_ref32 ref, const char* heading) {
    constexpr int fraction = 16;
    if (!ref)
        return;
    rows.print("%s", heading);
    while (ref) {
        const auto& order = require_hook(p.order, "order", not_implemented)(p.context, ref);
        const char* name =
            require_hook(p.script_name, "script_name", not_implemented)(p.context, order.kind);
        rows.print(
            " '%s' state: %d (%d,%d,%d)",
            require_hook(name, "script name", not_implemented),
            order.state,
            order.count,
            order.extra,
            order.limit
        );
        if (order.target) {
            const auto& target =
                require_hook(p.unit, "unit", not_implemented)(p.context, order.target);
            rows.print(
                "   tgt: %s (uid %03d/%04x)",
                probe_def(p, target).unitname,
                target.slot_index,
                static_cast<unsigned>(target.slot_index)
            );
            rows.print("   tgt psn: %d,%d", target.pos_x >> fraction, target.pos_z >> fraction);
        }
        ref = order.next;
    }
}

/// Lists the current motion and the navigator's goal, if any.
void probe_motion(ProbeRows& rows, const ProbeHooks& p, const KingdomsUnit& unit, uint32_t tick) {
    constexpr int fraction = 16, turn_shift = 5, speed_shift = 8;
    constexpr int mode_mask = 7;
    const auto& move = require_hook(p.motion, "motion", not_implemented)(p.context, unit.motion);
    rows.print("position: %d,%d", unit.pos_x >> fraction, unit.pos_z >> fraction);
    if (require_hook(p.steering, "steering", not_implemented)(p.context, move.navigator)) {
        const int32_t wait = move.due ? static_cast<int32_t>(move.due - tick) : -1;
        rows.print(
            "steering: next %d, turn %d, speed %d",
            wait,
            (move.flags >> turn_shift) & mode_mask,
            (move.flags >> speed_shift) & mode_mask
        );
    } else
        rows.print("steering: stopping");
    const auto goal = require_hook(p.goal, "goal", not_implemented)(p.context, move.navigator);
    if (goal) {
        const auto point =
            require_hook(p.position, "goal position", not_implemented)(p.context, goal);
        rows.print("goal position: %d,%d", point.x >> fraction, point.z >> fraction);
    }
}

} // namespace

void ui_hud_format_unit_debug(
    const KingdomsGame& game,
    uint32_t& enabled,
    uint16_t& slot,
    int32_t& bottom,
    const ProbeHooks& probe,
    const ReadoutHooks& draw
) {
    if (!enabled)
        return;
    const auto* unit = probe_unit(game, slot, probe);
    if (!unit) {
        enabled = 0;
        slot = 0;
        return;
    }
    const auto& def = probe_def(probe, *unit);
    const auto& seat = *require_hook(
        require_hook(probe.nearby.unit_owner, "unit_owner", not_implemented)(
            probe.nearby.context, *unit
        ),
        "owner",
        not_implemented
    );
    auto rows = open_probe(draw, bottom, *unit, def, seat, false);
    rows.print("buildtimeleft: %1.3f", probe_decimal(unit->build_remaining, thousandths));
    rows.print("damage: %d", unit->health);
    constexpr uint32_t occupy_mask = 3;
    constexpr const char* modes[] = {"NONE", "GROUND", "AIR"};
    const auto mode = unit->flags & occupy_mask;
    const bool road = sim::map::map_footprint_cells_marked(*unit, probe.plots) != 0;
    rows.print(
        "occupy: %s",
        road                      ? "GROUND (ROAD)"
        : mode < std::size(modes) ? modes[mode]
                                  : "(null)"
    );
    if (unit->motion)
        probe_motion(rows, probe, *unit, game.sim_tick);
    if (unit->chain) {
        const auto selected = probe_token(game, slot);
        rows.print("contains:");
        for (auto ref = unit->chain; ref;) {
            const auto& child =
                require_hook(probe.unit, "unit", not_implemented)(probe.context, ref);
            if (child.carrier == selected)
                rows.print("   %s #%d", probe_def(probe, child).unitname, child.slot_index);
            ref = child.chain_next;
        }
    }
    if (probe_local(seat)) {
        const auto mark = [](uint16_t flags) {
            return flags & OA_KINGDOMS_SLOT_ATTACHED ? 'Y' : 'N';
        };
        rows.print(
            "autotarget w[pri:sec:spe]: w[%c:%c:%c]",
            mark(unit->weapons[0].flags),
            mark(unit->weapons[1].flags),
            mark(unit->weapons[2].flags)
        );
        constexpr int weapon_shift = 30;
        constexpr const char* labels[] = {"pri", "sec", "spe"};
        const auto selection = unit->flags >> weapon_shift;
        if ((def.trait_flags & OA_KINGDOMS_TRAIT_HAS_WEAPONS) && selection < std::size(labels))
            rows.print("Current Weapon: %s", labels[selection]);
        probe_queue(rows, probe, unit->node_list, "Mission Q:");
        probe_queue(rows, probe, unit->flagged_node_list, "Background Mission Q:");
    }
    bottom = rows.y;
    end_text(draw);
}

void ui_hud_format_side_debug(
    const KingdomsGame& game,
    uint32_t& enabled,
    uint16_t& slot,
    int32_t& bottom,
    const ProbeHooks& probe,
    const ReadoutHooks& draw
) {
    if (!enabled)
        return;
    const auto* unit = probe_unit(game, slot, probe);
    const auto* definition = unit ? &probe_def(probe, *unit) : nullptr;
    if (!definition || !definition->build_list_b) {
        enabled = 0;
        slot = 0;
        return;
    }
    const auto& def = *definition;
    const auto& seat = *require_hook(
        require_hook(probe.nearby.unit_owner, "unit_owner", not_implemented)(
            probe.nearby.context, *unit
        ),
        "owner",
        not_implemented
    );
    auto rows = open_probe(draw, bottom, *unit, def, seat, true);
    if (probe_local(seat)) {
        const auto& pool =
            require_hook(probe.pool, "pool", not_implemented)(probe.context, seat.float_object);
        rows.print(
            "My side's current mogrium: %f/%f",
            probe_decimal(pool.level, millionths),
            probe_decimal(pool.cap, millionths)
        );
        rows.print("My side's current build efficiency: %f", probe_decimal(pool.ratio, millionths));
        rows.print("Units I can build, and the probabilities:");
        constexpr int bar_left = 10, bar_right = 36, caption_x = 38;
        constexpr uint32_t bar_inset = 6;
        for (int32_t i = 0; i < static_cast<int32_t>(def.build_list_a); ++i) {
            const auto* entries =
                require_hook(probe.nearby.build_entries, "build_entries", not_implemented)(
                    probe.nearby.context, def
                );
            const uint16_t type = require_hook(entries, "build list", not_implemented)[i];
            const int32_t weight =
                sim::orders::build_type_weight(unit->seat_byte, type, probe.pictures, probe.nearby);
            const uint32_t y = static_cast<uint32_t>(rows.y) + 1;
            const ReadoutRect bar{
                bar_left,
                static_cast<int32_t>(y),
                bar_right,
                static_cast<int32_t>(y + static_cast<uint32_t>(rows.step) - bar_inset)
            };
            ui_hud_draw_percent_bar(bar, weight, draw);
            const auto& data = require_hook(probe.knowledge, "knowledge", not_implemented)(
                probe.context, seat.index
            );
            const auto limit = sim::ai::knowledge::sim_def_side_limit(game, data, type);
            const auto count = require_hook(probe.live_count, "live_count", not_implemented)(
                probe.context, seat.index, type
            );
            line(
                draw,
                caption_x,
                rows.y,
                "%s - %d%% (%d/%d)",
                data.definitions[type].unitname,
                weight,
                count,
                limit
            );
            rows.y = static_cast<int32_t>(
                static_cast<uint32_t>(rows.y) + static_cast<uint32_t>(rows.step)
            );
        }
    }
    bottom = rows.y;
    end_text(draw);
}

namespace {

constexpr uint8_t build_mode = 14;
constexpr uint32_t placement_valid = 0x80;
constexpr uint32_t placement_green = 0xff00ff00;
constexpr uint32_t placement_red = 0xff800000;
constexpr uint32_t drag_white = 0xffffffff;
constexpr uint32_t drag_black = 0xff000000;
constexpr int pixel_shift = 16;

/// Draws each visible edge as two lines, in clockwise order from the top.
void draw_band(
    oa_ref32 device,
    present::core::PictureRect box,
    uint32_t outer,
    uint32_t inner,
    const DragView& view,
    const DragHooks& hooks
) {
    constexpr uint32_t texture_stage = 1;
    constexpr uint32_t line_list = 2;
    require_hook(hooks.texture, "texture", not_implemented)(
        hooks.context, device, texture_stage, 0
    );
    present::view::OutlineVertices vertices{};
    const auto lines =
        present::view::clipped_outline(box, view.max_x, view.max_y, outer, inner, vertices);
    if (!lines.empty())
        require_hook(hooks.lines, "lines", not_implemented)(
            hooks.context, device, line_list, lines
        );
}

/// Populates the preview unit even when its centre falls outside the playfield.
void draw_build_preview(const KingdomsGame& game, DragView& view, const DragHooks& hooks) {
    constexpr uint16_t half_turn = 0x8000;
    constexpr uint32_t model_state = 8;
    constexpr int32_t first_frame = 0;
    if (!game.order_def)
        return;
    auto* ctx = hooks.context;
    const oa_ref32 slot =
        game.unit_defs + static_cast<uint32_t>(sizeof(KingdomsUnitDef)) * game.order_def;
    auto& def = require_hook(hooks.definition, "definition", not_implemented)(ctx, slot);
    const bool create = view.machine == 0;
    if (create) {
        if (!def.model) {
            require_hook(hooks.clear, "clear", not_implemented)(ctx);
            const char* name =
                def.object_name
                    ? require_hook(hooks.object_name, "object_name", not_implemented)(ctx, def)
                    : "";
            def.model =
                require_hook(hooks.load, "load", not_implemented)(ctx, *name ? name : def.unitname);
            const auto model = require_hook(hooks.model, "model", not_implemented)(ctx, def);
            def.extent_or_model = require_hook(hooks.height, "height", not_implemented)(ctx, model);
        }
        const auto palette = def.side + static_cast<uint32_t>(offsetof(KingdomsSide, palette));
        view.machine = require_hook(hooks.make, "make", not_implemented)(ctx, def.model, palette);
    }
    auto& machine = require_hook(hooks.machine, "machine", not_implemented)(ctx, view.machine);
    if (create) {
        machine.preview = 1;
        machine.no_shadow = 1;
    }
    auto& ghost = view.ghost;
    ghost = {};
    ghost.flags = OA_KINGDOMS_UNIT_STRUCTURE;
    ghost.type_index = game.order_def;
    ghost.def = slot;
    ghost.heading = static_cast<uint16_t>(def.orientation + half_turn);
    ghost.script_machine = view.machine;
    machine.unit = view.ghost_slot;
    ghost.pos_x = game.point_x;
    ghost.pos_y = game.point_z;
    ghost.pos_z = game.point_y;
    present::core::PicturePoint at{
        wrap_sub(game.point_x >> pixel_shift, game.view_x),
        oa::base::geometry::whole_view_row(game.point_z, game.point_y, game.view_y)
    };
    if (hooks.screen ? !hooks.screen(ctx, {game.point_x, game.point_z, game.point_y}, at)
                     : !require_hook(hooks.inside, "inside", not_implemented)(
                           ctx, view.playfield, at.x, at.y
                       ))
        return;
    const auto device = require_hook(hooks.acquire, "acquire", not_implemented)(ctx);
    require_hook(hooks.state, "state", not_implemented)(ctx, device, model_state);
    require_hook(hooks.draw_model, "draw_model", not_implemented)(ctx, ghost);
    if (!(game.command_flags & placement_valid)) {
        const auto half_height = (def.extent_width_y >> pixel_shift) / 2;
        const auto centre = static_cast<int16_t>((game.point_z >> pixel_shift) + half_height);
        const auto marker_x = wrap_sub(game.point_x >> pixel_shift, game.view_x);
        const auto marker_y = wrap_sub((game.point_y >> pixel_shift) - (centre >> 1), game.view_y);
        const auto frame =
            require_hook(hooks.frame, "frame", not_implemented)(ctx, game.fx_nobuild, first_frame);
        if (hooks.place)
            hooks.place(
                ctx,
                {game.point_x,
                 static_cast<int32_t>(static_cast<uint32_t>(int32_t{centre}) << pixel_shift),
                 game.point_y}
            );
        require_hook(hooks.picture, "picture", not_implemented)(
            ctx, frame, marker_x, marker_y, 0, 0, 0
        );
        if (oa::present::colour_vision::shape_cues_active() && hooks.lines) {
            const int32_t half_x = std::max(
                4,
                static_cast<int32_t>(static_cast<uint32_t>(def.extent_width_x) >> pixel_shift) / 2
            );
            const int32_t half_y = std::max(4, half_height);
            constexpr uint32_t ink = 0xffff0000;
            const present::core::HandlerVertex cross[4] = {
                {float(marker_x - half_x), float(marker_y - half_y), 0, 1, ink, 0, 0, 0},
                {float(marker_x + half_x), float(marker_y + half_y), 0, 1, ink, 0, 0, 0},
                {float(marker_x - half_x), float(marker_y + half_y), 0, 1, ink, 0, 0, 0},
                {float(marker_x + half_x), float(marker_y - half_y), 0, 1, ink, 0, 0, 0},
            };
            hooks.lines(ctx, device, 2, std::span<const present::core::HandlerVertex>(cross));
        }
    }
    require_hook(hooks.release, "release", not_implemented)(ctx);
}

} // namespace

void ui_hud_draw_selected_model(
    const KingdomsGame& game,
    DragView& view,
    const sim::orders::OrderCommandWorld& commands,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    const DragHooks& hooks
) {
    auto* ctx = hooks.context;
    const auto device = require_hook(hooks.acquire, "acquire", not_implemented)(ctx);
    const bool active = game.order_mode == build_mode
                            ? require_hook(hooks.inside, "inside", not_implemented)(
                                  ctx, view.playfield, game.mouse_x, game.mouse_y
                              ) != 0
                            : hud_drag_active(game, display, clock);
    if (active) {
        present::core::PictureRect box{};
        const auto radar = require_hook(hooks.radar, "radar", not_implemented);
        if (radar(ctx).scaled) {
            const auto project = require_hook(hooks.project, "project", not_implemented);
            int32_t x1{}, y1{}, x2{}, y2{};
            project(ctx, radar(ctx).map, {game.drag_x0, game.drag_z0, game.drag_y0}, x1, y1);
            project(ctx, radar(ctx).map, {game.drag_x1, game.drag_z1, game.drag_y1}, x2, y2);
            box = {x1, y1, x2, y2};
        } else {
            box.x1 = wrap_sub(game.drag_x0 >> pixel_shift, game.view_x);
            box.y1 = oa::base::geometry::whole_view_row(game.drag_z0, game.drag_y0, game.view_y);
            box.x2 = wrap_sub(game.drag_x1 >> pixel_shift, game.view_x);
            box.y2 = oa::base::geometry::whole_view_row(game.drag_z1, game.drag_y1, game.view_y);
            if (hooks.screen) {
                // The band runs to a corner off the field too, clipped below.
                present::core::PicturePoint first{box.x1, box.y1};
                present::core::PicturePoint last{box.x2, box.y2};
                (void)hooks.screen(ctx, {game.drag_x0, game.drag_z0, game.drag_y0}, first);
                (void)hooks.screen(ctx, {game.drag_x1, game.drag_z1, game.drag_y1}, last);
                box = {first.x, first.y, last.x, last.y};
            }
        }
        if (game.order_mode == build_mode) {
            const auto colour =
                game.command_flags & placement_valid ? placement_green : placement_red;
            if (radar(ctx).scaled)
                draw_band(device, box, colour, colour, view, hooks);
            else
                draw_build_preview(game, view, hooks);
        } else {
            const auto inner = sim::orders::order_command_allowed_without_target(
                                   game.order_mode, game, commands, {}
                               )
                                   ? placement_red
                                   : drag_black;
            draw_band(device, box, drag_white, inner, view, hooks);
        }
    }
    require_hook(hooks.release, "release", not_implemented)(ctx);
}

} // namespace oa::kingdoms::ui::hud
