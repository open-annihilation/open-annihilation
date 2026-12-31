// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's pointer: sampling it, sending unit commands from it, and picking
// the cursor it shows.

#include "match_setup.hpp"

#include "runtime_camera.hpp"

#include "oa/kingdoms/app/menu_input.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/netgame/records.hpp"
#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/kingdoms/ui/console/commands.hpp"
#include "oa/kingdoms/ui/hud/commands.hpp"
#include "oa/kingdoms/ui/hud/desktop.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::app {

namespace match_calls {

namespace {
/// The words of the UnitCommand rows for the two controls of a factory.
constexpr std::string_view factory_repeat_word = "FactoryRepeat";
constexpr std::string_view factory_pause_word = "FactoryPause";
} // namespace

bool battle_unit_input(BattleGesture& input, MenuInput::UnitInput event) {
    auto& active = input.state;
    orders::CommandIssue issue{
        input.world.tables, input.collected, input.selected, &input.dispatch.crt_seed, input.issue
    };
    ui::hud::DispatchHooks hooks{};
    hooks.context = &active;
    hooks.switch_weapon = [](void* p, KingdomsUnit& unit, uint32_t index) {
        auto& battle = match(p);
        sim::combat::sim_switch_weapon(unit, index, battle.shot_env);
        *battle.report << "Selected spell " << (unit.flags >> 30) << " for slot " << unit.slot_index
                       << ".\n";
    };
    hooks.selected_slot = [](void* p) -> uint16_t {
        const auto& selected = match(p).panel_selection;
        return selected.count == 1 ? selected.last_slot : 0;
    };
    hooks.play_named_sound = active.named_build.play_build_sound;
    auto command = active.commands.state;
    command.desktop = &input.desktop;
    return active.battle_controls->unit_input(
        event, command, issue, input.dispatch.random_state, hooks
    );
}

void battle_unit_command(
    ui::console::CommandContext& command, const ui::console::CommandLine& line
) {
    auto& input = BattleGesture::from(command.desktop->hooks.context);
    const std::string_view word = ui::console::console_get_token(line, 1, "");
    if (same_name(word, factory_repeat_word) || same_name(word, factory_pause_word)) {
        (void)press_factory_control(
            input.state,
            same_name(word, factory_repeat_word) ? FactoryControl::repeat : FactoryControl::pause
        );
        return;
    }
    auto root = *input.state.panel_root;
    refresh_battle_controls(input.state, root);
    (void)battle_unit_input(input, &line);
}

void battle_self_destruct(ui::console::CommandContext& command, const ui::console::CommandLine&) {
    auto& input = BattleGesture::from(command.desktop->hooks.context);
    auto& state = input.state;
    std::array<KingdomsUnit*, max_seat_units> chosen{};
    orders::SelectedUnits selected{chosen.data(), static_cast<uint32_t>(chosen.size()), 0};
    auto pieces = state.pieces;
    pieces.issue_tables = &input.world.tables;
    pieces.issue_hooks = &input.issue;
    pieces.collected = &input.collected;
    pieces.local_units = &input.selected;
    pieces.crt_seed = &input.dispatch.crt_seed;
    pieces.hooks.fill_selected =
        [](void* owner, void* output, orders::OrderPieceHooks::AppendSelected append) {
            namespace walk = sim::core::walk;
            auto& active = match(owner);
            const auto& seat = active.game.players[active.game.local_seat];
            if (seat.units_begin > seat.units_end || seat.units_end >= active.slots.size())
                records::not_implemented("local unit range");
            for (auto slot = seat.units_begin; slot <= seat.units_end; ++slot) {
                auto& unit = active.slots[slot];
                const uint32_t flags = unit.flags;
                if ((flags & OA_KINGDOMS_UNIT_ALIVE) && !(flags & orders::k_order_held) &&
                    (flags & walk::selected_mark))
                    append(output, &unit);
            }
        };
    orders::sim_order_self_destruct(0, selected, pieces);
    *state.report << "SelfDestruct for " << selected.count << " selected at tick "
                  << state.game.sim_tick << ".\n";
}

void update_playfield_pointer(Setup& state) {
    state.pointer_received = true;
    state.game.mouse_x = state.pointer.sample.x;
    state.game.mouse_y = state.pointer.sample.y;
    const auto& area = battle_screen_area(state);
    const int32_t x = state.game.mouse_x, y = state.game.mouse_y;
    const bool field = x >= area.x1 && x <= area.x2 && y <= area.y2;
    if (field || !state.battle_map || state.battle_map->expanded ||
        on_battle_radar(nullptr, *state.battle_map, x, y))
        state.unit_info_contact = 0;
    else if (state.game.hover_unit)
        state.unit_info_contact = state.game.hover_unit;
    // Only the bottom bar keeps the last field contact lit on the radar.
    if (y <= area.y2 || x < area.x1 || x > area.x2)
        state.game.hover_unit = 0;
}

void sample_battle_pointer(Setup& state, int32_t x, int32_t y, bool focused) {
    state.pointer_seen = true;
    state.pointer_focused = focused;
    present::core::restore_cursor_sample(state.pointer, {x, y});
    if (!state.pause_menu && !state.aims && !state.watch.question)
        update_playfield_pointer(state);
}

void pick_field_cursor(Setup& state, BattleGesture& input) {
    state.pointer_on_field = true;
    pick_battle_point(state);
    const video::ClockHooks clock{.seconds = elapsed};
    const auto& keys = state.battle_keys;
    input.dragging = ui::hud::hud_drag_active(
        state.game,
        state.display,
        clock,
        keys.ready() ? keys.access().drag_threshold : 32U,
        keys.ready() ? keys.drag_ticks() : 25U
    );
    input.pick();
}

bool on_paused_word(const Setup& state) {
    const auto& word = state.paused_word;
    const auto& game = state.game;
    return state.pointer_on_field && word && game.mouse_x >= word->x1 && game.mouse_x <= word->x2 &&
           game.mouse_y >= word->y1 && game.mouse_y <= word->y2;
}

void pick_resting_cursor(Setup& state) {
    if (!state.pointer_on_field || state.pause_menu || state.exit_menu || state.watch.question)
        return;
    const oa_ref32 shown = state.active_cursor;
    BattleGesture input(state);
    state.active_cursor = state.cursors[Setup::normal_cursor];
    {
        const MapPointer mapped(state);
        pick_field_cursor(state, input);
    }
    if (on_paused_word(state))
        state.active_cursor = shown;
    if (state.pointer_cursor_report && state.active_cursor != shown)
        *state.report << "Pointer cursor " << shown_cursor(state) << " at " << state.game.mouse_x
                      << ',' << state.game.mouse_y << '\n';
}

} // namespace match_calls

void track_menu_pointer(LiveBattle& battle, int32_t x, int32_t y, bool focused) {
    sample_battle_pointer(*battle.state, x, y, focused);
}

} // namespace oa::kingdoms::app
