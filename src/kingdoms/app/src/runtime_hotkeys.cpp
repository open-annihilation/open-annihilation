// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle's keys: Escape, the installed key table, the modifiers, and taking
// one input event.

#include "match_setup.hpp"

namespace oa::kingdoms::app {

namespace {

/// What the battle has for Escape to take back.
oa::ui::engine_settings::EscapeState escape_state(Setup& state) {
    constexpr uint8_t normal_order = 1;
    bool selected = false;
    visit_selected(state, [&](const KingdomsUnit&) { selected = true; });
    return {
        .panel_open = state.diplomacy != nullptr,
        .order_armed = state.game.order_mode != normal_order,
        .selected = selected
    };
}

/// Runs a key's command, or the one named, on the battle desktop.
/// @param[in,out] state the battle
/// @param code the key as the installed key table numbers it
/// @param command the command to run whatever its key, or null for the key's own
void run_battle_key(Setup& state, int32_t code, const char* command = nullptr) {
    BattleGesture input(state);
    state.commands.state.desktop = &input.desktop;
    if (command) {
        (void)ui::console::console_exec_typed_line(state.commands.state, command, 0);
    } else {
        state.pending_key = code;
        state.hooks.dispatch_keys(&state);
    }
    state.commands.state.desktop = nullptr;
}

/// Reports what a press in the diplomacy dialog did, and drops a closed dialog.
/// @param[in,out] state the battle whose dialog is open
/// @param name the control pressed, empty for none
/// @return whether the press closed it
bool finish_diplomacy_press(Setup& state, const std::string& name) {
    if (!name.empty())
        *state.report << "Diplomacy " << name << " at tick " << state.game.sim_tick << ". "
                      << state.diplomacy->describe() << '\n';
    if (!state.diplomacy->closed())
        return false;
    state.diplomacy.reset();
    *state.report << "Diplomacy closed at tick " << state.game.sim_tick << ".\n";
    return true;
}

/// Takes back one thing: the diplomacy dialog, the armed order or the selection.
void apply_battle_escape(Setup& state) {
    using Step = oa::ui::engine_settings::EscapeStep;
    const auto tick = state.game.sim_tick;
    switch (oa::ui::engine_settings::escape_step(escape_state(state), false)) {
    case Step::close_panel:
        (void)finish_diplomacy_press(state, state.diplomacy->escape(state.game, state.console));
        break;
    case Step::cancel_order:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cancelled the order at tick " << tick
                      << ", selected local units: " << state.panel_selection.count << ".\n";
        break;
    case Step::clear_selection:
        run_battle_key(state, menu_keys::escape);
        *state.report << "Escape cleared the selection at tick " << tick << ".\n";
        break;
    default:
        break;
    }
}

} // namespace

namespace match_calls {

void record_input(const Setup& state, const MenuEvent& event) {
    namespace recorder = oa::kingdoms::session::recorder;
    if (!state.room || !state.room->listening())
        return;
    recorder::InputKind kind{};
    switch (event.kind) {
    case MenuEvent::Kind::move:
        kind = recorder::InputKind::move;
        break;
    case MenuEvent::Kind::press:
        kind = recorder::InputKind::press;
        break;
    case MenuEvent::Kind::release:
        kind = recorder::InputKind::release;
        break;
    case MenuEvent::Kind::key:
        kind = recorder::InputKind::key_down;
        break;
    case MenuEvent::Kind::key_up:
        kind = recorder::InputKind::key_up;
        break;
    case MenuEvent::Kind::pad:
        kind = event.released ? recorder::InputKind::pad_up : recorder::InputKind::pad_down;
        break;
    case MenuEvent::Kind::wheel:
        kind = recorder::InputKind::wheel;
        break;
    case MenuEvent::Kind::text: // a battle takes the keys, not the text they type
    case MenuEvent::Kind::accept_exit:
    case MenuEvent::Kind::decline_exit:
    case MenuEvent::Kind::battle_menu: // the player's own menu, not the battle's input
        return;
    }
    namespace flag = recorder::input_flag;
    const auto mark = [](bool set, uint8_t bit) { return set ? bit : uint8_t{}; };
    state.room->record_input(
        {.kind = kind,
         .flags = static_cast<uint8_t>(
             mark(event.right, flag::right) | mark(event.middle, flag::middle) |
             mark(event.shift, flag::shift) | mark(event.primary, flag::primary) |
             mark(event.double_click, flag::double_click) | mark(event.finger, flag::finger)
         ),
         .scancode = event.scancode,
         .key = event.key,
         .x = event.x,
         .y = event.y,
         .view_x = static_cast<int32_t>(state.game.view_x),
         .view_y = static_cast<int32_t>(state.game.view_y),
         .notches = event.notches}
    );
}

void apply_battle_input(Setup& state, const MenuEvent& event, BattleAction& chosen) {
    auto& game = state.game;
    // Software and Hardware 2D keep a null picture. Their pointer and keys still apply.
    if (!present::live::absent(state.picture)) {
        const bool alt = present::live::either(event.system, state.walk_state.keyboard->alt_down());
        if (present::live::take_battle_camera(
                present::live::BattleIo{
                    .camera = &state.picture->live_camera,
                    .orbiting = &state.picture->orbiting,
                    .orbit_x = &state.picture->orbit_x,
                    .orbit_y = &state.picture->orbit_y,
                    .told = &state.picture->told_refusal,
                    .graphics = state.picture->presenter.graphics,
                    .layered = present::live::layered_choice(
                        static_cast<int>(state.picture->presenter.path()),
                        static_cast<int>(oa::app::GroundPath::layered)
                    ),
                    .report = state.report,
                    .kind = static_cast<int>(event.kind),
                    .key = event.key,
                    .scancode = event.scancode,
                    .alt = alt,
                    .shift = state.walk_state.keyboard->held(present::live::shift_key),
                    .control = state.walk_state.keyboard->held(present::live::control_key),
                    .right = event.right,
                    .middle = event.middle,
                    .focused = event.focused,
                    .notches = event.notches,
                    .x = event.x,
                    .y = event.y,
                    .play_x1 = state.play_area.x1,
                    .play_y1 = state.play_area.y1,
                    .play_x2 = state.play_area.x2,
                    .play_y2 = state.play_area.y2,
                    .view_x = game.view_x,
                    .view_y = game.view_y,
                },
                [&](int32_t x, int32_t z) { return battle_height(state, MapPixel{x, z}); },
                [&](int32_t code) { return state.keys.find(code); },
                [&](present::live::Point point) {
                    // clang-format off
                sample_battle_pointer(
                    state, point.x, point.y, event.focused);
                    // clang-format on
                }
            ))
            return;
    }
    if (state.diplomacy_release && event.kind == MenuEvent::Kind::release) {
        state.diplomacy_release = false;
        return;
    }
    if (event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape) {
        if (!event.repeat)
            apply_battle_escape(state);
        return;
    }
    // The diplomacy dialog takes the pointer while it is open.
    if (state.diplomacy) {
        if (event.kind == MenuEvent::Kind::press && !event.right) {
            const auto name = state.diplomacy->press(event.x, event.y, game, state.console);
            if (finish_diplomacy_press(state, name))
                state.diplomacy_release = true;
        }
        return;
    }
    if (state.room && state.room->handle_reject_input(event))
        return;
    if (event.kind == MenuEvent::Kind::battle_menu) {
        if (state.battle_controls)
            run_battle_key(state, 0, "F2Menu");
        return;
    }
    if (event.kind == MenuEvent::Kind::key) {
        constexpr int32_t control_key = 0x199, shift_key = 0x198;
        const bool shift = state.walk_state.keyboard->held(shift_key);
        const bool control = state.walk_state.keyboard->held(control_key);
        const bool alt = event.system || state.walk_state.keyboard->alt_down();
        static_assert(menu_keys::f1 == ui::screens_options::function_key_1);
        const int32_t code =
            ui::screens_options::battle_binding_code(event.key, shift, control, alt);
        const auto binding = state.keys.find(code);
        // A comma binding runs every command. The monarch key is
        // "SelectUnits Monarch, TrackUnit": the selection, then the camera.
        const auto comma = binding.find(',');
        const auto head = binding.substr(0, comma);
        const auto action = head.substr(0, head.find_first_of(" \t"));
        const bool unit_key = same_name(action, "UnitCommand");
        const bool filter_key = same_name(action, "SelectUnits") ||
                                same_name(action, "SelectUnitsAdd") ||
                                same_name(action, "SelectUnitsOnScreen") ||
                                same_name(action, "SelectUnitsOnScreenAdd") ||
                                same_name(action, "SelectAllUnitsSelectedType") ||
                                same_name(action, "SelectUnitsOnScreenSelectedType");
        const bool numbered_key =
            same_name(action, "CreateSquad") || same_name(action, "RetrieveSquad") ||
            same_name(action, "RetrieveSquadAdd") || same_name(action, "MapBookmarkStore") ||
            same_name(action, "MapBookmarkRetrieve");
        const bool track_key =
            same_name(action, "TrackUnit") || same_name(action, "TrackUnitReverse");
        // The developer keys run only in developer mode; the console refuses them otherwise.
        const bool family_key =
            same_name(action, "SelfDestruct") || same_name(action, "IncreaseSpeed") ||
            same_name(action, "DecreaseSpeed") || same_name(action, "NetScorecard") ||
            same_name(action, "MoveToNextUnit") || same_name(action, "MoveToLastReport") ||
            same_name(action, "Briefing") || same_name(action, "DiplomacyMenu") ||
            (action.size() > 5 && same_name(action.substr(0, 5), "Debug")) ||
            same_name(action, "CopyUnitToClipboard") || same_name(action, "CutUnitToClipboard") ||
            same_name(action, "PasteUnitFromClipboard");
        if (same_name(action, "SaveGame")) {
            chosen = BattleAction::save;
            return;
        }
        if (same_name(action, "LoadGame")) {
            chosen = BattleAction::load;
            return;
        }
        if ((state.battle_controls && same_name(binding, "F2Menu")) || filter_key || numbered_key ||
            track_key || family_key || same_name(binding, "TogglePause") ||
            same_name(binding, "SelectAllUnits") || same_name(binding, "ClearChat") ||
            same_name(binding, "ToggleDamageBars") ||
            (state.panel_root && state.panel_selection.count && unit_key)) {
            run_battle_key(state, code);
            if (state.requested != BattleAction::none)
                chosen = std::exchange(state.requested, BattleAction::none);
            if (unit_key)
                *state.report << binding << " mode " << +game.order_mode << '\n';
            return;
        }
        const int32_t dx = (event.key == menu_keys::right) - (event.key == menu_keys::left);
        const int32_t dy = (event.key == menu_keys::down) - (event.key == menu_keys::up);
        if (dx || dy)
            present::view::render_set_view_or_target(
                game, game.view_x + dx * scale, game.view_y + dy * scale, 0, state.view_radar
            );
        return;
    }
    using Kind = MenuEvent::Kind;
    if (event.kind != Kind::move && event.kind != Kind::press && event.kind != Kind::release)
        return;

    // Names the cursor the event leaves on the battle, on every return below.
    struct PointerCursorReport {
        Setup& state;
        const MenuEvent& event;

        ~PointerCursorReport() {
            if (state.pointer_cursor_report)
                *state.report << "Pointer cursor " << shown_cursor(state) << " at " << event.x
                              << ',' << event.y << '\n';
        }
    } pointer_cursor{state, event};

    sample_battle_pointer(state, event.x, event.y, event.focused);
    state.pointer_on_field = false;
    const auto& area = state.play_area;
    constexpr uint32_t captured = 8, radar_drag = 0x20;
    const bool inside =
        event.x >= area.x1 && event.x <= area.x2 && event.y >= area.y1 && event.y <= area.y2;
    if (state.battle_map->expanded)
        return;
    constexpr uint32_t motion = 0x200, left_down = 0x201, left_up = 0x202, right_down = 0x204,
                       right_up = 0x205;
    constexpr uint32_t left = 1, right = 2, shift = 4, control = 8;
    constexpr int32_t shift_key = 0x198, control_key = 0x199;
    auto& keys = *state.walk_state.keyboard;
    const auto button = event.right ? right : left;
    auto held = game.mouse_keys & (left | right);
    game.mouse_msg = motion;
    if (event.kind == Kind::press) {
        game.mouse_msg = event.right ? right_down : left_down;
        held |= button;
    } else if (event.kind == Kind::release) {
        game.mouse_msg = event.right ? right_up : left_up;
        held &= ~button;
    }
    game.mouse_keys =
        held | (keys.held(shift_key) ? shift : 0u) | (keys.held(control_key) ? control : 0u);
    BattleGesture input(state);
    constexpr uint8_t placement = 14;
    if (game.command_flags & radar_drag) {
        pan_battle_radar(state);
        if (event.kind != Kind::move || !held) {
            game.command_flags &= ~radar_drag;
            *state.report << "Radar view at " << game.view_x << ',' << game.view_y << ".\n";
        }
        return;
    }
    state.active_cursor = state.cursors[Setup::normal_cursor];
    if (!(game.command_flags & captured)) {
        if (state.build_buttons && game.order_mode != placement &&
            state.panel_selection.count == 1 &&
            state.panel_selection.last_slot == state.build_owner) {
            ui::hud::BattleDisplay display{};
            display.hooks.context = &state;
            display.hooks.selected = [](void* owner) -> uint16_t {
                return match(owner).panel_selection.last_slot;
            };
            display.hooks.play = [](void* owner,
                                    const char* name,
                                    int32_t priority,
                                    int32_t repeat,
                                    int32_t volume) {
                match(owner).named_build.play_build_sound(
                    owner, name, priority, static_cast<uint8_t>(repeat), volume
                );
            };
            const uint32_t latch = 0;
            ui::hud::BuildControls controls{
                input.desktop, latch, state.pieces, state.named_build, display
            };
            if (state.build_buttons->build_input(event, controls)) {
                if (game.order_mode == placement)
                    *state.report << "Place " << state.definitions.at(game.order_def).unitname
                                  << " from slot " << state.build_owner << '\n';
                return;
            }
        }
        if (!event.right && state.battle_controls && state.panel_selection.count &&
            battle_unit_input(input, &event))
            return;
        if (!inside && !static_cast<uint8_t>(sim::orders::command_rect_contains(
                           battle_radar_area(state.battle_map->blink.panel), event.x, event.y
                       )))
            return;
    }
    pick_field_cursor(state, input);
    const video::ClockHooks clock{.seconds = elapsed};
    constexpr uint32_t build_pressed = 0x200, active = 4;
    const bool alternate = state.options.use_left_click != 0;
    if (game.mouse_msg == right_down && (game.command_flags & active)) {
        // Control with the secondary button belongs to mouse look.
        if ((game.mouse_keys & control) && game.order_mode == 1 && (game.command_flags & 2))
            return;
        const bool placing = game.order_mode == placement;
        if (ui::hud::handle_right_press(
                input.desktop, {.flags = game.mouse_keys}, alternate, state.cursors
            )) {
            if (placing)
                *state.report << "Placement cancelled.\n";
            else if (!(game.command_flags & radar_drag))
                input.actions.refresh_selection(&input);
            return;
        }
    }
    if (game.mouse_msg == left_down && (game.command_flags & active)) {
        game.command_flags &= ~build_pressed;
        constexpr uint32_t accepted_site = 0x80;
        const bool accepted = game.command_flags & accepted_site;
        if (ui::hud::sim_confirm_build(
                input.desktop,
                {.flags = game.mouse_keys},
                alternate,
                state.cursors,
                state.order_queue,
                state.named_build
            )) {
            if (accepted)
                input.report_orders();
            else if (game.order_mode == placement)
                *state.report << "Building site refused.\n";
            return;
        }
    }
    ui::hud::render_dispatch_view_input(
        input.desktop, video::video_scale_display_clock(state.display, clock), false, input.dragging
    );
}

} // namespace match_calls

int32_t installed_key_for_command(const LiveBattle& battle, const char* command) {
    if (battle.state == nullptr || command == nullptr || command[0] == '\0')
        return 0;
    const auto want = std::string_view(command);
    const auto& keys = battle.state->keys;
    int32_t prefix = 0;
    for (std::size_t i = 0; i < keys.count; ++i) {
        const auto& row = keys.rows[i];
        const auto stored = std::string_view(row.command);
        if (stored == want)
            return row.code;
        if (prefix != 0 || stored.size() <= want.size() || !stored.starts_with(want))
            continue;
        const char next = stored[want.size()];
        if (next == ' ' || next == ',' || next == ';' || next == '\t')
            prefix = row.code;
    }
    return prefix;
}

void set_battle_modifiers(LiveBattle& battle, bool order_shift, bool select_shift, bool control) {
    if (battle.state == nullptr || battle.state->walk_state.keyboard == nullptr)
        return;
    // 0 and 1 are no armed command. QUEUE shifts an order; ADD shifts a selection.
    const int mode = battle.state->game.order_mode;
    const bool armed = mode != 0 && mode != 1;
    auto& keys = *battle.state->walk_state.keyboard;
    keys.update(menu_keys::left_shift, armed ? order_shift : select_shift);
    keys.update(menu_keys::left_ctrl, control);
}

oa::ui::touch_hud::RadialAvailability battle_order_availability(const LiveBattle& battle) {
    oa::ui::touch_hud::RadialAvailability availability{};
    if (battle.state == nullptr)
        return availability;
    const Setup& state = *battle.state;
    bool any = false;
    bool heal = true;
    bool cloak = false;
    visit_selected(const_cast<Setup&>(state), [&](const KingdomsUnit& unit) {
        any = true;
        const KingdomsUnitDef* definition = unit_definition(const_cast<Setup*>(&state), unit);
        if (definition == nullptr) {
            heal = false;
            return;
        }
        const uint32_t caps = definition->capability_flags;
        namespace hud = oa::ui::touch_hud;
        auto allow = [&](hud::Order order, uint32_t flag) {
            if (caps & flag)
                availability.orders[static_cast<std::size_t>(order)] = true;
        };
        allow(hud::Order::move, OA_KINGDOMS_CAP_CAN_MOVE);
        allow(hud::Order::attack, OA_KINGDOMS_CAP_WEAPON1);
        allow(hud::Order::patrol, OA_KINGDOMS_CAP_CAN_PATROL);
        allow(hud::Order::guard, OA_KINGDOMS_CAP_CAN_GUARD);
        allow(hud::Order::stop, OA_KINGDOMS_CAP_CAN_STOP);
        allow(hud::Order::blast, OA_KINGDOMS_CAP_CAN_DGUN);
        allow(hud::Order::load, OA_KINGDOMS_CAP_CAN_TRANSPORT);
        allow(hud::Order::unload, OA_KINGDOMS_CAP_CAN_TRANSPORT);
        allow(hud::Order::capture, OA_KINGDOMS_CAP_CAN_CAPTURE);
        allow(hud::Order::reclaim, OA_KINGDOMS_CAP_CAN_RECLAIM);
        if (caps & OA_KINGDOMS_CAP_BUILDER)
            availability.orders[static_cast<std::size_t>(hud::Order::repair)] = true;
        else
            heal = false;
        if (caps & OA_KINGDOMS_CAP_CAN_DGUN)
            availability.special = true;
        if (definition->cloak_cost > 0.0f)
            cloak = true;
    });
    if (!any)
        heal = false;
    availability.orders[static_cast<std::size_t>(oa::ui::touch_hud::Order::heal)] = heal;
    availability.cloak = cloak;
    availability.info = any;
    availability.type = any;
    return availability;
}

const char* battle_faction_screen(const LiveBattle& battle) {
    if (battle.state == nullptr || battle.state->faction_screen.empty())
        return "";
    return battle.state->faction_screen.c_str();
}

oa::ui::engine_settings::EscapeStep battle_escape_step(const LiveBattle& battle, bool opens_menu) {
    auto& state = *battle.state;
    if (!state.presenting || state.game.finish_clock >= 0)
        return oa::ui::engine_settings::EscapeStep::none;
    return oa::ui::engine_settings::escape_step(escape_state(state), opens_menu);
}

BattleAction
battle_input(LiveBattle& battle, const MenuEvent& event, std::vector<std::string>& messages) {
    if (!battle.state->presenting || battle.state->game.finish_clock >= 0)
        return BattleAction::none;
    auto& state = *battle.state;
    record_input(state, event);
    auto action = BattleAction::none;
    if (state.pause_menu) {
        auto& dialog = state.exit_menu ? state.exit_menu : state.pause_menu;
        if (!event.right)
            action = dialog->battle_menu_input(event);
        if (action == BattleAction::exit_dialog) {
            state.exit_menu = state.pause_menu->open_exit_menu(
                *state.catalogue.files,
                state.exit_root,
                state.software->frame,
                state.cursors,
                state.active_cursor
            );
            *state.report << "Exit menu at " << state.exit_root.x << ',' << state.exit_root.y
                          << " opened at tick " << state.game.sim_tick << ".\n";
        } else if (action == BattleAction::cancel) {
            state.exit_menu.reset();
        } else if (
            action != BattleAction::none && action != BattleAction::settings &&
            action != BattleAction::save && action != BattleAction::load &&
            action != BattleAction::confirm_exit
        ) {
            state.exit_menu.reset();
            BattleGesture input(state);
            state.pause_menu->update_battle_hold(
                *state.battle_controls,
                input.desktop,
                state.hooks.session_kind(&state, state.game.mission)
            );
            state.pause_menu.reset();
            if (state.pointer_seen)
                update_playfield_pointer(state);
            state.game.last_clock = display_clock(state);
            *state.report << "F2Menu closed at tick " << state.game.sim_tick << ".\n";
        }
    } else
        apply_battle_input(state, event, action);
    if (!battle.report.view().empty())
        messages.push_back(battle.report.str());
    battle.report.str({});
    return action;
}

} // namespace oa::kingdoms::app
