// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's pointer: sampling it, sending unit commands from it, and picking
// the cursor it shows.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace {

static_assert(static_cast<int>(MenuEvent::Kind::move) == present::live::kind_move);
static_assert(static_cast<int>(MenuEvent::Kind::press) == present::live::kind_press);
static_assert(static_cast<int>(MenuEvent::Kind::release) == present::live::kind_release);
static_assert(static_cast<int>(MenuEvent::Kind::key) == present::live::kind_key);
static_assert(static_cast<int>(MenuEvent::Kind::key_up) == present::live::kind_key_up);
static_assert(static_cast<int>(MenuEvent::Kind::pad) == present::live::kind_pad);
static_assert(static_cast<int>(MenuEvent::Kind::wheel) == present::live::kind_wheel);
static_assert(OA_KINGDOMS_UNIT_ALIVE == present::live::unit_alive);
static_assert(sim::map::feature_none == present::live::feature_none_value);

} // namespace

namespace match_calls {

bool battle_unit_input(BattleGesture& input, MenuInput::UnitInput event) {
    auto& active = input.state;
    orders::CommandIssue issue{
        input.world.tables, input.collected, input.selected, input.dispatch.crt_seed, input.issue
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
    state.game.hover_unit = 0;
}

void sample_battle_pointer(Setup& state, int32_t x, int32_t y, bool focused) {
    state.pointer_seen = true;
    state.pointer_focused = focused;
    present::core::restore_cursor_sample(state.pointer, {x, y});
    if (!state.pause_menu)
        update_playfield_pointer(state);
}

void pick_field_cursor(Setup& state, BattleGesture& input) {
    state.pointer_on_field = true;
    pick_battle_point(state);
    const video::ClockHooks clock{.seconds = elapsed};
    input.dragging = ui::hud::hud_drag_active(state.game, state.display, clock);
    input.pick();
}

void pick_resting_cursor(Setup& state) {
    constexpr uint32_t radar_drag = 0x20;
    if (!state.pointer_on_field || state.pause_menu || state.exit_menu ||
        state.battle_map->expanded || (state.game.command_flags & radar_drag))
        return;
    const oa_ref32 shown = state.active_cursor;
    BattleGesture input(state);
    state.active_cursor = state.cursors[Setup::normal_cursor];
    {
        const MapPointer mapped(state);
        pick_field_cursor(state, input);
    }
    if (state.pointer_cursor_report && state.active_cursor != shown)
        *state.report << "Pointer cursor " << shown_cursor(state) << " at " << state.game.mouse_x
                      << ',' << state.game.mouse_y << '\n';
}

} // namespace match_calls

void track_menu_pointer(LiveBattle& battle, int32_t x, int32_t y, bool focused) {
    sample_battle_pointer(*battle.state, x, y, focused);
}

} // namespace oa::kingdoms::app
