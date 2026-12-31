// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Battle view, pointer commands and the selection display.
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/ui/hud.hpp"

#include "oa/kingdoms/sim/construction/site_click.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/sim/selection_shared.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>

namespace oa::kingdoms::ui::hud {
namespace {

constexpr uint32_t selected_bit = sim::core::walk::selected_mark;
constexpr uint8_t normal_mode = 1;
constexpr uint32_t temporary_order = 0x40;
constexpr uint32_t build_pressed = 0x200;
constexpr uint32_t shift_key = 4;
constexpr uint32_t control_key = 8;
constexpr uint32_t scroll_available = 1;
constexpr uint32_t selection_available = 2;
constexpr uint32_t normal_cursor = 19;
constexpr int32_t select_cue = 15;

using present::core::require_hook;

/// Updates the local player's selection summary.
void refresh_selection(Desktop& desktop) {
    require_hook(desktop.hooks.refresh_selection, "ui_hud_load_ingame_desktop", not_implemented)(
        desktop.hooks.context
    );
}

} // namespace

int32_t clear_selection(Desktop& desktop) {
    if (desktop.walk)
        return sim::core::walk::clear_selected_units(desktop.game, *desktop.walk);
    sim::core::walk::WalkHooks hooks{};
    auto resolve = require_hook(desktop.hooks.record_at, "record_at", not_implemented);
    hooks.context = &resolve;
    hooks.record_at = [](void* context, sim::core::walk::RecordKind kind, oa_ref32 ref) {
        if (kind != sim::core::walk::RecordKind::unit_position)
            not_implemented("selection record");
        return (*static_cast<decltype(resolve)*>(context))(ref);
    };
    return sim::core::walk::clear_selected_units(desktop.game, hooks);
}

void reset_order(Desktop& desktop) {
    desktop.game.order_mode = normal_mode;
    desktop.game.command_flags &= ~temporary_order;
    if (desktop.order_object) {
        require_hook(desktop.hooks.release_order, "render_free_model_object_state", not_implemented)(
            desktop.hooks.context, desktop.order_object
        );
        desktop.order_object = 0;
    }
}

void ui_hud_query_desktop_root(const DesktopHooks& hooks) {
    const auto lock = require_hook(hooks.gui_lock, "text_get_lock_singleton", not_implemented);
    const auto owner = lock(hooks.context);
    require_hook(hooks.enter, "text_acquire_thread_lock", not_implemented)(hooks.context, owner);
    const DesktopPanel panel =
        require_hook(hooks.find_panel, "gui_find_desktop_window", not_implemented)(
            hooks.context, "InGameDesktop", "Panel"
        );
    if (panel.window && panel.in_game)
        require_hook(hooks.reset_panel, "reset_panel", not_implemented)(
            hooks.context, panel.window
        );
    require_hook(hooks.leave, "text_release_thread_lock", not_implemented)(
        hooks.context, lock(hooks.context)
    );
}

namespace {
namespace selection = ::oa::sim::selection_shared;
namespace walk = ::oa::kingdoms::sim::core::walk;
constexpr int position_fraction_bits = 16;

/// Supplies the unit fields for the shared selection walks.
struct SelectionAccess {
    static uint32_t flags(const KingdomsUnit& unit) { return unit.flags; }

    static void set_flags(KingdomsUnit& unit, uint32_t flags) { unit.flags = flags; }

    static uint16_t type_id(const KingdomsUnit& unit) { return unit.type_index; }

    static int32_t squad(const KingdomsUnit& unit) {
        return static_cast<int32_t>(unit.squad_index);
    }

    static int32_t map_x(const KingdomsUnit& unit) { return unit.pos_x >> position_fraction_bits; }

    static int32_t map_z(const KingdomsUnit& unit) { return unit.pos_z >> position_fraction_bits; }
};

/// Finds a live unit in the inclusive pool range. Slot zero denotes no unit.
KingdomsUnit* live_unit(const Desktop& desktop, uint16_t id) {
    const auto base = desktop.game.unit_array_begin;
    const auto slot = base + id * static_cast<uint32_t>(sizeof(KingdomsUnit));
    if (id == 0 || slot < base || slot > desktop.game.unit_array_end || id >= desktop.units.size())
        return nullptr;
    auto& unit = desktop.units[id];
    return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 ? &unit : nullptr;
}

/// Tests whether a finished unit can be selected. An air base lets its cargo participate.
bool selectable(const Desktop& desktop, const KingdomsUnit& unit) {
    constexpr uint32_t required = OA_KINGDOMS_UNIT_ALIVE | walk::selectable_mark;
    if ((unit.flags & (required | walk::excluded_mark)) != required ||
        std::islessgreater(unit.build_remaining, 0.0f) || unit.occupy_follow != 0)
        return false;
    if (unit.carrier == 0)
        return true;
    const sim::orders::IssueTables tables{
        desktop.units.data(), static_cast<uint32_t>(desktop.units.size())
    };
    const auto& carrier = sim::orders::seat_selection::unit_at(desktop.game, tables, unit.carrier);
    return (carrier.flags & OA_KINGDOMS_UNIT_AIRBASE) != 0;
}

/// Tests whether a click can select a unit: a selectable one, and under
/// orders.factory-prequeue a factory that is still being built.
bool clickable(const Desktop& desktop, const KingdomsUnit& unit) {
    if (selectable(desktop, unit))
        return true;
    if (!desktop.rules.rules().orders.factory_prequeue.enabled)
        return false;
    if (unit.def >= desktop.definitions.size())
        not_implemented("unit definition");
    return sim::orders::seat_selection::unfinished_factory(unit, desktop.definitions[unit.def]);
}

/// Tests the marks counted by the desktop, even when the unit can no longer be selected.
bool selected(const KingdomsUnit& unit) {
    constexpr uint32_t required = OA_KINGDOMS_UNIT_ALIVE | walk::selected_mark;
    return (unit.flags & (required | walk::excluded_mark)) == required;
}

/// Takes the local player's inclusive range from the unit pool.
std::span<KingdomsUnit> local_units(const Desktop& desktop) {
    const auto& game = desktop.game;
    if (game.local_seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT)
        not_implemented("local seat");
    const auto& player = game.players[game.local_seat];
    if (player.units_begin > player.units_end)
        return {};
    const auto stride = desktop.seat_slots ? 1u : sizeof(KingdomsUnit);
    const auto base = desktop.seat_slots ? 0u : game.unit_array_begin;
    const auto first = (player.units_begin - base) / stride;
    const auto count = (player.units_end - player.units_begin) / stride + 1;
    if (first > desktop.units.size() || count > desktop.units.size() - first)
        not_implemented("local unit range");
    return desktop.units.subspan(first, count);
}

/// Checks the definition's builder trait.
bool builder(const Desktop& desktop, const KingdomsUnit& unit) {
    if (unit.def >= desktop.definitions.size())
        not_implemented("unit definition");
    return (desktop.definitions[unit.def].trait_flags & OA_KINGDOMS_TRAIT_BUILDER) != 0;
}

/// Checks the movement class and the definition's builder trait.
bool builder_structure(const Desktop& desktop, const KingdomsUnit& unit) {
    return (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0 && builder(desktop, unit);
}
} // namespace

void recheck_unit_selection(Desktop& desktop, KingdomsUnit& unit) {
    if ((unit.flags & selected_bit) && !clickable(desktop, unit)) {
        unit.flags &= ~selected_bit;
        refresh_selection(desktop);
    }
}

bool unit_listed(const Desktop& desktop, const KingdomsUnit& unit) {
    return selection::id_listed(
        desktop.visible.data(),
        desktop.game.hot_index,
        static_cast<uint32_t>(desktop.visible.size()),
        unit.slot_index
    );
}

void select_all_units(Desktop& desktop) {
    const auto units = local_units(desktop);
    (void)selection::select_where<KingdomsUnit, SelectionAccess>(
        units.data(),
        static_cast<uint32_t>(units.size()),
        false,
        walk::selected_mark,
        [&](const KingdomsUnit& unit) { return selectable(desktop, unit); },
        [](const KingdomsUnit&) { return true; }
    );
    reset_order(desktop);
    refresh_selection(desktop);
}

void select_matching_types(Desktop& desktop, bool shown) {
    const auto units = local_units(desktop);
    SelectionMask mask{};
    selection::select_matching<KingdomsUnit, SelectionAccess>(
        units.data(),
        static_cast<uint32_t>(units.size()),
        {mask.data(), selection_type_count},
        walk::selected_mark,
        selected,
        [&](const KingdomsUnit& unit) { return selectable(desktop, unit); },
        [&](const KingdomsUnit& unit) { return !shown || unit_listed(desktop, unit); }
    );
    reset_order(desktop);
    refresh_selection(desktop);
}

void select_type_mask(Desktop& desktop, SelectionMask& mask, bool additive, bool shown) {
    const auto units = local_units(desktop);
    selection::apply_type_mask<KingdomsUnit, SelectionAccess>(
        units.data(),
        static_cast<uint32_t>(units.size()),
        {mask.data(), selection_type_count},
        additive,
        walk::selected_mark,
        [&](const KingdomsUnit& unit) { return selectable(desktop, unit); },
        [&](const KingdomsUnit& unit) { return !shown || unit_listed(desktop, unit); }
    );
    reset_order(desktop);
    refresh_selection(desktop);
}

void select_visible_units(Desktop& desktop, bool additive) {
    if (!additive)
        (void)clear_selection(desktop);
    const auto count = selection::select_listed<KingdomsUnit, SelectionAccess>(
        desktop.visible.data(),
        desktop.game.hot_index,
        static_cast<uint32_t>(desktop.visible.size()),
        walk::selected_mark,
        [&](uint16_t id) { return live_unit(desktop, id); },
        [&](const KingdomsUnit& unit) {
            return selectable(desktop, unit) && unit.seat_byte == desktop.game.local_seat;
        }
    );
    if (count > 0) {
        reset_order(desktop);
        refresh_selection(desktop);
    }
}

void clear_cycle_marks(Desktop& desktop) {
    const auto& game = desktop.game;
    if (game.unit_array_begin > game.unit_array_end)
        return;
    const auto count = (game.unit_array_end - game.unit_array_begin) / sizeof(KingdomsUnit) + 1;
    if (count > desktop.units.size())
        not_implemented("unit pool");
    selection::clear_flag_bits<KingdomsUnit, SelectionAccess>(
        desktop.units.data(),
        static_cast<uint32_t>(count),
        walk::grouped_mark | walk::extra_mark,
        [](const KingdomsUnit& unit) { return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0; }
    );
}

KingdomsUnit* next_selected_unit(
    const Desktop& desktop, uint16_t first, uint16_t last, const KingdomsUnit* start, bool backward
) {
    uint16_t slot = 0;
    if (start != nullptr && (start->flags & OA_KINGDOMS_UNIT_ALIVE) != 0)
        slot = start->slot_index;
    if (slot < first || slot > last)
        slot = first;
    return selection::next_selected<KingdomsUnit>(first, last, slot, backward, [&](uint16_t id) {
        auto* unit = live_unit(desktop, id);
        return unit != nullptr && (unit->flags & walk::selected_mark) != 0 ? unit : nullptr;
    });
}

void mark_visible(Desktop& desktop) {
    const int32_t count = desktop.game.hot_index;
    selection::mark_listed<KingdomsUnit, SelectionAccess>(
        desktop.visible.data(),
        static_cast<uint32_t>(std::max(count, 0)),
        static_cast<uint32_t>(desktop.visible.size()),
        walk::extra_mark,
        walk::grouped_mark,
        [&](uint16_t id) { return live_unit(desktop, id); },
        [&](const KingdomsUnit& unit) { return unit.seat_byte == desktop.game.local_seat; }
    );
}

KingdomsUnit* select_next_idle(Desktop& desktop, const IdleWalk& cycle, uint16_t after) {
    if (cycle.idle == nullptr)
        not_implemented("idle walk");
    const auto units = local_units(desktop);
    const auto wanted = [&](const KingdomsUnit& unit) {
        const bool building = (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
        return selectable(desktop, unit) && building == cycle.buildings && builder(desktop, unit) &&
               cycle.idle(cycle.context, unit);
    };
    KingdomsUnit* first = nullptr;
    KingdomsUnit* next = nullptr;
    for (auto& unit : units) {
        if (!wanted(unit))
            continue;
        if (first == nullptr)
            first = &unit;
        if (unit.slot_index > after) {
            next = &unit;
            break;
        }
    }
    if (next == nullptr)
        next = first;
    if (next == nullptr)
        return nullptr;
    for (auto& unit : units)
        if (&unit != next)
            unit.flags &= ~walk::selected_mark;
    next->flags |= walk::selected_mark;
    reset_order(desktop);
    refresh_selection(desktop);
    return next;
}

KingdomsUnit* next_unvisited_unit(Desktop& desktop) {
    const auto unvisited = [](const KingdomsUnit& unit) {
        return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
               (unit.flags & (walk::grouped_mark | walk::extra_mark)) == 0;
    };
    for (int pass = 0; pass < 2; ++pass) {
        for (auto& unit : local_units(desktop))
            if (unvisited(unit))
                return &unit;
        if (pass == 0)
            clear_cycle_marks(desktop);
    }
    return nullptr;
}

int32_t count_selected(const Desktop& desktop) {
    const auto units = local_units(desktop);
    return selection::count_where(units.data(), static_cast<uint32_t>(units.size()), selected);
}

void ui_hud_file_control_group(
    Desktop& desktop, int32_t squad, const sim::core::units::UnitCalls& calls
) {
    const auto units = local_units(desktop);
    selection::assign_squad<KingdomsUnit, SelectionAccess>(
        units.data(),
        static_cast<uint32_t>(units.size()),
        squad,
        selected_bit,
        [](const KingdomsUnit& unit) {
            return (unit.flags & (OA_KINGDOMS_UNIT_ALIVE | walk::excluded_mark)) ==
                   OA_KINGDOMS_UNIT_ALIVE;
        },
        [&](KingdomsUnit& unit, int32_t number) {
            require_hook(calls.assign_squad, "assign_squad", not_implemented)(
                calls.context, unit, number
            );
        }
    );
}

bool recall_squad(Desktop& desktop, uint32_t squad, bool additive, bool* already) {
    const bool skip_builders =
        squad_has_builder(desktop, squad) && squad_has_armed_unit(desktop, squad);
    const auto units = local_units(desktop);
    const auto result = selection::recall_squad<KingdomsUnit, SelectionAccess>(
        units.data(),
        static_cast<uint32_t>(units.size()),
        static_cast<int32_t>(squad),
        additive,
        walk::selected_mark,
        [&](const KingdomsUnit& unit) { return selectable(desktop, unit); },
        [&](const KingdomsUnit& unit) {
            return skip_builders && unit.squad_index == squad && selectable(desktop, unit) &&
                   builder_structure(desktop, unit);
        }
    );
    if (already != nullptr)
        *already = result.already;
    reset_order(desktop);
    refresh_selection(desktop);
    return result.selected > 0;
}

bool squad_has_builder(const Desktop& desktop, uint32_t squad) {
    const auto units = local_units(desktop);
    return selection::any_where(
        units.data(), static_cast<uint32_t>(units.size()), [&](const KingdomsUnit& unit) {
            return selectable(desktop, unit) && unit.squad_index == squad &&
                   builder_structure(desktop, unit);
        }
    );
}

bool squad_has_armed_unit(const Desktop& desktop, uint32_t squad) {
    const auto units = local_units(desktop);
    return selection::any_where(
        units.data(), static_cast<uint32_t>(units.size()), [&](const KingdomsUnit& unit) {
            return selectable(desktop, unit) && unit.squad_index == squad &&
                   (unit.flags & OA_KINGDOMS_UNIT_ARMED) != 0;
        }
    );
}

namespace {
constexpr uint32_t hud_drag_held = 0x08;
constexpr uint32_t hud_drag_alternate = 0x20;
} // namespace

void reset_hud_size(HudSize& size) noexcept {
    constexpr uint32_t default_width = 640;
    constexpr uint32_t default_height = 480;
    size.width = default_width;
    size.height = default_height;
}

void set_hud_bounds(
    KingdomsGame& game, present::core::PictureRect& bounds, uint32_t width, uint32_t height
) noexcept {
    constexpr uint32_t right_inset = 129;
    constexpr uint32_t bottom_inset = 49;
    bounds.x1 = 0;
    bounds.y1 = 0;
    bounds.x2 = static_cast<int32_t>(width - right_inset);
    bounds.y2 = static_cast<int32_t>(height - bottom_inset);
    const uint32_t columns =
        static_cast<uint32_t>(bounds.x2) - static_cast<uint32_t>(bounds.x1) + 1u;
    const uint32_t rows = static_cast<uint32_t>(bounds.y2) - static_cast<uint32_t>(bounds.y1) + 1u;
    game.map_x = std::bit_cast<float>(columns);
    game.map_y = std::bit_cast<float>(rows);
}

int32_t hud_load_progress(
    const KingdomsGame& game, uint8_t textures, const HudLoadStages& stages
) noexcept {
    constexpr int32_t terrain_weight = 3;
    constexpr int32_t unit_weight = 2;
    constexpr int32_t total_weight = 12;
    return (stages.terrain * terrain_weight + stages.units * unit_weight + stages.movement +
            stages.features + stages.map_data + game.load_percent + stages.map +
            game.start_percent + textures) /
           total_weight;
}

void update_playfield_drag(Desktop& desktop, uint32_t clock, bool consumed) {
    constexpr uint32_t left_down = 0x201, right_down = 0x204;
    constexpr uint32_t left = 1, right = 2, both = left | right;
    constexpr uint32_t right_drag = 0x10;
    auto& game = desktop.game;
    const auto buttons = game.mouse_keys & both;
    if (!(game.command_flags & hud_drag_held)) {
        if ((game.mouse_msg != left_down && game.mouse_msg != right_down) || buttons == both)
            return;
        if (game.mouse_msg == left_down)
            game.command_flags &= ~build_pressed;
        if (consumed)
            return;
        const bool on_full_map = desktop.full_map && (game.command_flags & scroll_available) != 0;
        if (!(game.command_flags & selection_available) && !on_full_map) {
            if (game.command_flags & scroll_available) {
                const auto action =
                    game.mouse_msg == left_down ? FieldAction::click : FieldAction::stored;
                require_hook(desktop.hooks.field_action, "field_action", not_implemented)(
                    desktop.hooks.context, action
                );
            }
            return;
        }
        game.command_flags |= hud_drag_held;
        if (game.mouse_msg == right_down)
            game.command_flags |= right_drag;
        else
            game.command_flags &= ~right_drag;
        game.click_clock = clock;
        game.drag_x0 = game.point_x;
        game.drag_z0 = game.point_z;
        game.drag_y0 = game.point_y;
    } else {
        const auto held = (game.command_flags & right_drag) ? right : left;
        if (buttons != held) {
            game.command_flags &= ~hud_drag_held;
            if (buttons == both)
                reset_order(desktop);
            return;
        }
    }
    game.drag_x1 = game.point_x;
    game.drag_z1 = game.point_z;
    game.drag_y1 = game.point_y;
}

void render_dispatch_view_input(Desktop& desktop, uint32_t clock, bool consumed, bool dragging) {
    constexpr uint32_t left_up = 0x202, right_up = 0x205;
    constexpr uint32_t right_drag = 0x10, both = 3;
    auto& game = desktop.game;
    const bool right = (game.command_flags & right_drag) != 0;
    if ((game.command_flags & hud_drag_held) && (game.mouse_keys & both) != both &&
        game.mouse_msg == (right ? right_up : left_up)) {
        const auto action = right ? (dragging ? FieldAction::move : FieldAction::stored)
                                  : (dragging ? FieldAction::box : FieldAction::click);
        require_hook(desktop.hooks.field_action, "field_action", not_implemented)(
            desktop.hooks.context, action
        );
        game.command_flags &= ~hud_drag_held;
        return;
    }
    update_playfield_drag(desktop, clock, consumed);
}

bool hud_drag_active(
    const KingdomsGame& game,
    const media::video::DisplayTables& display,
    const media::video::ClockHooks& clock,
    uint32_t pixels,
    uint32_t ticks
) {
    if (!(game.command_flags & hud_drag_held))
        return false;
    const auto now = static_cast<int32_t>(media::video::video_scale_display_clock(display, clock));
    const auto distance = static_cast<int32_t>(pixels);
    return now >= static_cast<int32_t>(game.click_clock + ticks) ||
           std::abs(
               (game.drag_x0 >> position_fraction_bits) - (game.drag_x1 >> position_fraction_bits)
           ) >= distance ||
           std::abs(
               (game.drag_y0 >> position_fraction_bits) - (game.drag_y1 >> position_fraction_bits)
           ) >= distance;
}

void cancel_hud_drag(KingdomsGame* game, uint32_t latch, const DesktopHooks& hooks) {
    if (!game)
        return;
    game->command_flags &= ~hud_drag_held;
    game->command_flags &= ~hud_drag_alternate;
    if (latch)
        require_hook(hooks.release_drag, "release_drag", not_implemented)(hooks.context);
}

void select_hud_cursor(
    const DesktopHooks& hooks, std::span<const oa_ref32> cursors, uint32_t index
) {
    const auto lock = require_hook(hooks.gui_lock, "text_get_lock_singleton", not_implemented);
    require_hook(hooks.enter, "text_acquire_thread_lock", not_implemented)(
        hooks.context, lock(hooks.context)
    );
    require_hook(hooks.show_cursor, "show_cursor", not_implemented)(hooks.context, cursors[index]);
    require_hook(hooks.leave, "text_release_thread_lock", not_implemented)(
        hooks.context, lock(hooks.context)
    );
}

KingdomsUnit* hovered_unit(const Desktop& desktop, uint16_t fallback) {
    const auto slot = desktop.game.hover_unit;
    return live_unit(desktop, slot ? slot : fallback);
}

void select_hovered_unit(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    int32_t sound_override,
    int32_t voice,
    const sim::orders::OrderSoundHooks& sound
) {
    auto* unit = hovered_unit(desktop);
    if (!unit || unit->seat_byte != desktop.game.local_seat || !clickable(desktop, *unit))
        return;
    if ((mouse.flags & shift_key) != 0) {
        unit->flags ^= selected_bit;
    } else {
        clear_selection(desktop);
        mark_visible(desktop);
        unit->flags |= selected_bit;
        sim::orders::sim_play_order_sound(
            *unit, select_cue, sound_override, voice, desktop.definitions, sound
        );
    }
    refresh_selection(desktop);
}

bool sim_confirm_build(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    bool alternate,
    std::span<const oa_ref32> cursors,
    sim::orders::OrderQueueEnv& queue,
    const sim::orders::VtolBuildHooks& orders
) {
    namespace site = sim::construction;
    auto& game = desktop.game;
    if (game.order_mode == site::build_order_mode) {
        const auto play = [&](std::string_view sound) {
            require_hook(orders.play_build_sound, "play_build_sound", not_implemented)(
                orders.context,
                sound.data(),
                site::site_sound_priority,
                site::site_sound_flag,
                site::site_sound_volume
            );
        };
        if (!(game.command_flags & site::placement_accepted)) {
            play(site::refused_site_sound);
            return true;
        }
        const sim::orders::MobileBuildSource source{.select_bits = mouse.flags};
        if (sim::orders::sim_issue_mobile_build(
                source,
                0,
                game,
                desktop.definitions.data(),
                static_cast<int32_t>(desktop.definitions.size()),
                queue,
                orders
            ))
            game.command_flags |= build_pressed;
        play(site::accepted_site_sound);
        sim::orders::DispatchHooks dispatch{};
        dispatch.context = &desktop;
        dispatch.reset = [](void* context, KingdomsGame&) {
            reset_order(*static_cast<Desktop*>(context));
        };
        sim::orders::sim_latch_command_bit(game, mouse.flags & shift_key, dispatch);
        return true;
    }
    if (!(game.command_flags & scroll_available) || alternate || game.order_mode != normal_mode)
        return false;
    game.command_flags |= hud_drag_alternate;
    select_hud_cursor(desktop.hooks, cursors, normal_cursor);
    return true;
}

bool handle_right_press(
    Desktop& desktop,
    const sim::orders::OrderGesture& mouse,
    bool alternate,
    std::span<const oa_ref32> cursors
) {
    auto& game = desktop.game;
    if (game.order_mode != normal_mode) {
        reset_order(desktop);
        return true;
    }
    if ((game.command_flags & scroll_available) && alternate) {
        game.command_flags |= hud_drag_alternate;
        select_hud_cursor(desktop.hooks, cursors, normal_cursor);
        return true;
    }
    if ((game.command_flags & selection_available) && alternate) {
        if (mouse.flags & control_key) {
            require_hook(desktop.hooks.begin_mouse_look, "render_begin_mouse_look", not_implemented)(
                desktop.hooks.context
            );
        } else {
            clear_selection(desktop);
            ui_hud_query_desktop_root(desktop.hooks);
        }
        return true;
    }
    return count_selected(desktop) == 0;
}

} // namespace oa::kingdoms::ui::hud
