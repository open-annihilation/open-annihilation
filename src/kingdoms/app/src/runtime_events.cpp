// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu's events: one event taken on the main menu, a panel, a dialog or
// the setup; the events of a run without a window; the input a recording
// plays back; and the game hooks' receive_input.

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

bool headless_event(
    Runtime& runtime, const oa::app::automation::InputEvent& event, MenuEvent& made
) {
    namespace automation = oa::app::automation;
    if (event.kind == automation::InputKind::text) {
        made.kind = MenuEvent::Kind::text;
        made.text = event.text;
        return true;
    }
    const bool rejected = event.has_point && event.space != automation::PointSpace::game;
    if (rejected)
        fail(runtime, "A run without a window takes points in the game's space only.");
    if (rejected)
        return false;
    auto& held = runtime.held_keys;
    const auto held_at = [&](uint32_t scancode) {
        return scancode < held.size() && held[scancode];
    };
    bool accepted = false;
    if (event.kind == automation::InputKind::key_down ||
        event.kind == automation::InputKind::key_up) {
        const uint32_t keycode = event.keycode;
        if (keycode == 0) {
            fail(runtime, "A key of a run without a window needs its keycode.");
            return false;
        }
        made.kind = event.kind == automation::InputKind::key_down ? MenuEvent::Kind::key
                                                                  : MenuEvent::Kind::key_up;
        made.key = static_cast<int32_t>(keycode);
        made.scancode = static_cast<uint16_t>(event.scancode);
        made.repeat = made.kind == MenuEvent::Kind::key && held_at(event.scancode);
        if (event.scancode < held.size())
            held[event.scancode] = made.kind == MenuEvent::Kind::key;
        accepted = true;
    } else if (event.kind == automation::InputKind::wheel) {
        made.kind = MenuEvent::Kind::wheel;
        made.notches = static_cast<float>(event.wheel_y);
        accepted = true;
    } else if (
        event.kind == automation::InputKind::pad_down || event.kind == automation::InputKind::pad_up
    ) {
        made.kind = MenuEvent::Kind::pad;
        made.key = static_cast<int32_t>(event.pad);
        made.released = event.kind == automation::InputKind::pad_up;
        accepted = true;
    } else if (event.kind == automation::InputKind::finger_down) {
        made.kind = MenuEvent::Kind::press;
        made.finger = true;
        accepted = true;
    } else if (event.kind == automation::InputKind::finger_up) {
        made.kind = MenuEvent::Kind::release;
        made.finger = true;
        accepted = true;
    } else if (
        event.kind == automation::InputKind::finger_move ||
        event.kind == automation::InputKind::pointer_move
    ) {
        made.kind = MenuEvent::Kind::move;
        made.finger = event.kind == automation::InputKind::finger_move;
        accepted = true;
    } else if (
        event.kind == automation::InputKind::button_down ||
        event.kind == automation::InputKind::button_up
    ) {
        made.kind = event.kind == automation::InputKind::button_down ? MenuEvent::Kind::press
                                                                     : MenuEvent::Kind::release;
        made.double_click = event.clicks == 2;
        made.right = event.button == automation::PointerButton::right;
        made.middle = event.button == automation::PointerButton::middle;
        accepted = made.right || made.middle || event.button == automation::PointerButton::left;
    }
    if (!accepted)
        return false;
    if (event.has_point) {
        made.x = event.x;
        made.y = event.y;
    }
    // Alt, Shift and the primary keys are read from the keys held so far.
    made.system = held_at(226) || held_at(230);
    made.shift = held_at(225) || held_at(229);
    made.primary = held_at(224) || held_at(228) || held_at(227) || held_at(231);
    return true;
}

void ready_battle_input(Runtime& runtime) {
    if (battle_camera_ready(*runtime.battle))
        return;
    set_battle_camera(
        *runtime.battle, read_camera_choices(runtime.preferences_file, runtime.user_folder)
    );
    set_battle_screenshots(
        *runtime.battle, oa::app::screenshots_folder(runtime.user_folder, played_mod(runtime))
    );
}

namespace {

/// Takes the wheel or the middle button, which only the battle's view answers.
bool take_battle_mouse(Runtime& runtime, const MenuEvent& event) {
    ready_battle_input(runtime);
    (void)battle_input(*runtime.battle, event, runtime.pending);
    return true;
}

} // namespace

bool take_menu_input(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    // Settings lists Touch and Controller once the player has used one.
    runtime.overlay.devices.touch = runtime.overlay.devices.touch || event.finger;
    runtime.overlay.devices.pad = runtime.overlay.devices.pad || event.kind == MenuEvent::Kind::pad;
    if (event.kind == MenuEvent::Kind::wheel) {
        if (runtime.overlay.modal()) {
            const auto at = overlay_point(runtime, event);
            return runtime.overlay.wheel(at.x, at.y, event.notches);
        }
        if (runtime.showing_battle && runtime.battle && !runtime.chooser &&
            !battle_menu_open(*runtime.battle))
            return take_battle_mouse(runtime, event);
        if (runtime.showing_battle || runtime.chooser)
            return false;
        if (runtime.in_war_room)
            return take_war_room_input(runtime, event);
    } else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::key) {
        runtime.list_wheel = {};
    }
    // The middle button moves the view of a battle and presses nothing else.
    if (event.middle)
        return runtime.showing_battle && runtime.battle && !runtime.chooser &&
               !runtime.overlay.modal() && !battle_menu_open(*runtime.battle) &&
               take_battle_mouse(runtime, event);
    if (event.kind == MenuEvent::Kind::text || (event.right && !runtime.showing_battle)) {
        // An open battle line takes the characters. Every other text stays with the war room.
        const bool battle_text = event.kind == MenuEvent::Kind::text && runtime.showing_battle &&
                                 runtime.battle && battle_console_open(*runtime.battle);
        if (!battle_text)
            return take_war_room_input(runtime, event);
    }
    if (const auto taken = take_pad_menu(runtime, event))
        return *taken;
    if (runtime.requester && runtime.behind_dialog) {
        const bool changed = runtime.menu->handle(event);
        if (!runtime.menu->closed())
            return changed;
        runtime.pending.push_back("Message answer " + std::to_string(runtime.message_box.choice));
        const MenuEvent pointer{
            MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
        };
        runtime.menu = std::move(runtime.requester);
        runtime.composed = std::move(runtime.behind_dialog);
        runtime.behind_dialog.reset();
        return runtime.menu->handle(pointer);
    }
    const bool key = event.kind == MenuEvent::Kind::key;
    if (key || event.kind == MenuEvent::Kind::key_up) {
        runtime.keyboard.update(event.key, key);
        if (event.key == menu_keys::left_command) {
            runtime.left_command = key;
            return false;
        }
        if (event.key == menu_keys::right_command) {
            runtime.right_command = key;
            return false;
        }
    }
    // A held Escape takes back one thing, and never closes the menu it opened.
    if (key && event.key == menu_keys::escape && event.repeat &&
        (runtime.showing_battle || runtime.paused))
        return false;
    if (runtime.match) {
        const bool changed = runtime.match->handle(event);
        if (runtime.story && runtime.match->result_closed()) {
            const bool menu = runtime.match->finished();
            const bool replay = runtime.match->replaying_chapter();
            runtime.match.reset();
            runtime.battle.reset();
            runtime.frozen.reset();
            runtime.showing_battle = false;
            runtime.sound->menu();
            runtime.ground.pixels.clear();
            if (menu) {
                if (!open_main_menu(runtime, false))
                    return false;
                log_screen(runtime);
                return true;
            }
            runtime.story->victory.reset();
            runtime.story->loading_picture.reset();
            // A loss plays the chapter again. A win returns to the book.
            if (replay)
                return start_chapter(runtime);
            if (!show_chapter(runtime))
                return false;
            bind_adventure(runtime);
            log_screen(runtime);
            return true;
        }
        if (!runtime.match->finished()) {
            runtime.room = runtime.match->take_room();
            if (!runtime.room)
                return changed;
        }
        runtime.match.reset();
        runtime.battle.reset();
        runtime.position.reset();
        runtime.frozen.reset();
        if (!open_main_menu(runtime, false))
            return false;
        return !runtime.room || open_panel(runtime, kSkirmishScreen);
    }
    if (runtime.showing_battle && runtime.battle &&
        (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
         event.kind == MenuEvent::Kind::release)) {
        runtime.battle_x = event.x;
        runtime.battle_y = event.y;
        if (battle_menu_open(*runtime.battle) && !runtime.options_dialog)
            track_menu_pointer(*runtime.battle, event.x, event.y, event.focused);
    }
    if (runtime.chooser)
        return !event.right && chooser_event(runtime, event);
    // The game's own Options covers the battle menu it was opened from.
    if (runtime.showing_battle && runtime.options_dialog)
        return !event.right && take_options_dialog(runtime, event);
    const bool pad = event.kind == MenuEvent::Kind::pad && !event.released;
    const bool pause = (key && event.key == menu_keys::f2) ||
                       (pad && event.key == static_cast<int32_t>(Button::start));
    const bool shortcut =
        key && event.key == ',' &&
        (runtime.keyboard.held(0x199) || runtime.left_command || runtime.right_command);
    if (runtime.showing_battle) {
        MenuEvent play = event;
        if (runtime.battle && !battle_menu_open(*runtime.battle) &&
            route_battle_touch(runtime, play))
            return true;
        const bool held = runtime.battle && battle_menu_open(*runtime.battle);
        // F1, the installed battle menu key, and Start open the menus, and so
        // does Escape with nothing left to take back. F2 is the installed
        // briefing key.
        const bool start = pad && event.key == static_cast<int32_t>(Button::start);
        const bool escape_menu =
            key && event.key == menu_keys::escape && !held && runtime.battle &&
            battle_escape_step(*runtime.battle, runtime.overlay.escape_opens_menu()) ==
                oa::ui::engine_settings::EscapeStep::open_menu;
        const bool menu_key = start || escape_menu || (key && event.key == menu_keys::f1);
        // The battle menu key while a recording is open draws the playback menu.
        if (runtime.watch && menu_key && !held)
            return open_playback_menu(runtime);
        if (!held && runtime.battle && runtime.launch && runtime.launch->live_menus && menu_key)
            return open_pause(runtime);
        if (held) {
            if (shortcut)
                return runtime.overlay.settings_shortcut();
            if (event.kind == MenuEvent::Kind::move) {
                const auto at = overlay_point(runtime, event);
                runtime.overlay.hover(at.x, at.y);
            }
            if ((!event.right && take_settings_input(runtime, event)) || runtime.overlay.modal())
                return true;
        }
        // A run of --match-ticks is over before its picture shows: no battle
        // is left to play, and Escape leaves the picture.
        if (key && event.key == menu_keys::escape && !runtime.battle)
            return return_from_battle(runtime);
        if (runtime.battle) {
            // Start runs the installed battle menu command and closes the open menu as F1 does.
            auto routed = play;
            if (escape_menu) {
                routed.kind = MenuEvent::Kind::battle_menu;
            } else if (start && held) {
                routed.kind = MenuEvent::Kind::key;
                routed.key = menu_keys::f1;
            } else if (start) {
                (void)issue_command(runtime, routed, "F2Menu");
            }
            ready_battle_input(runtime);
            const auto action = battle_input(*runtime.battle, routed, runtime.pending);
            if (action == BattleAction::information)
                return open_battle_briefing(runtime);
            if (action == BattleAction::save || action == BattleAction::load) {
                open_chooser(runtime, action == BattleAction::save ? "SaveGame" : "LoadGame");
                return true;
            }
            if (action == BattleAction::options) {
                // An installation without the dialog still has Settings.
                if (!has_installed_options(runtime))
                    return runtime.overlay.handle(settings::Action::open_settings);
                open_installed_options(runtime);
                return true;
            }
            if (action == BattleAction::confirm_exit) {
                runtime.paused = std::make_unique<PausedBattle>(runtime);
                return open_panel(
                    runtime,
                    menus::resource(runtime.pause_mode, Destination::confirm_exit),
                    Destination::confirm_exit
                );
            }
            if (action == BattleAction::restart || action == BattleAction::main_menu) {
                if (action == BattleAction::restart && runtime.story) {
                    release_battle(runtime);
                    runtime.story->victory.reset();
                    return start_chapter(runtime);
                }
                if (!return_from_battle(runtime))
                    return false;
                if (action == BattleAction::restart)
                    return runtime.story ? start_chapter(runtime) : start_skirmish(runtime);
                if (runtime.skirmish) {
                    runtime.skirmish.reset();
                    main_menu(runtime);
                } else
                    close_panel(runtime);
                return true;
            }
            const bool opened = battle_menu_open(*runtime.battle);
            const auto size = oa::ui::kit::Point{runtime.frame->width(), runtime.frame->height()};
            if (action == BattleAction::exit_dialog) {
                runtime.overlay.open_menu(
                    menus::resource(runtime.pause_mode, Destination::exit), size
                );
            } else if (opened != held || action == BattleAction::cancel) {
                if (opened) {
                    runtime.pause_mode = runtime.in_room ? SaveMode::multiplayer
                                         : runtime.story ? SaveMode::campaign
                                                         : SaveMode::skirmish;
                    const auto [dx, dy] = battle_menu_shift(*runtime.battle);
                    runtime.overlay.open_menu(
                        menus::resource(runtime.pause_mode, Destination::pause), size, {dx, dy}
                    );
                } else {
                    runtime.overlay.open_menu(battle_parent(runtime), size);
                }
            }
        }
        return false;
    }
    // The pause dialog is a different menu from the setup that started the match.
    if (runtime.skirmish && !runtime.paused)
        return take_setup_input(runtime, event);
    if (runtime.caller && !runtime.paused) {
        const bool changed = runtime.menu->handle(event);
        const auto child = runtime.menu->take_setup_child();
        const auto name = child ? runtime.caller->children[*child].name.text : std::string{};
        if (name == "ChangeUser")
            return open_setup(runtime, "playerdialogue");
        if (name == "Map" || name == "ViewMap")
            return open_setup(runtime, name == "Map" ? "choosemap" : "viewmap");
        if (name == "Previous" ||
            (event.kind == MenuEvent::Kind::key && event.key == menu_keys::escape)) {
            main_menu(runtime);
            return true;
        }
        return changed;
    }
    if (runtime.story)
        return adventure_input(runtime, event);
    const bool panel = runtime.in_setup || runtime.in_multiplayer;
    if ((runtime.in_setup || runtime.choosing_map()) && !runtime.overlay.modal() &&
        choose_row(
            runtime, runtime.map_list, runtime.choosing_map() ? "MapName" : "MapNameTemplate", event
        ))
        return open_panel(runtime, runtime.choosing_map() ? "choosemap" : kSkirmishScreen);
    // A dialog takes its own navigation keys before the menu checks accelerators.
    if (runtime.overlay.modal() && key)
        return take_settings_input(runtime, event);
    const bool chatting = runtime.online_room_open();
    const bool room_line = runtime.in_room && runtime.menu->chatting();
    const bool typing = (runtime.opponents || chatting) && event.key >= ' ' && event.key <= '~';
    if (key || event.kind == MenuEvent::Kind::key_up) {
        if (shortcut && !panel && runtime.overlay.settings_shortcut())
            return true;
        if (event.key == menu_keys::left_ctrl || event.key == menu_keys::right_ctrl)
            return false;
        // The address and chat fields use Shift and take punctuation.
        // Localized Options prompts also use keys outside the menu accelerators.
        if (!typing && !chatting && !room_line && !runtime.entering_address() &&
            !runtime.options_dialog &&
            (event.key == menu_keys::left_shift || event.key == menu_keys::right_shift ||
             (!event.settings_shortcut && !menu_key(static_cast<uint32_t>(event.key)))))
            return false;
    }
    if (runtime.destination != menu::Destination::none) {
        const bool changed = runtime.menu->handle(event);
        if (runtime.menu->take_action() == MenuAction::previous ||
            (key && event.key == menu_keys::escape) ||
            (pad && event.key == static_cast<int32_t>(Button::b))) {
            close_panel(runtime);
            runtime.destination = menu::Destination::none;
            return true;
        }
        return changed;
    }
    if (key && event.key == ',' && event.primary)
        return !runtime.overlay.modal() && runtime.overlay.handle(settings::Action::open_settings);
    if (runtime.options_dialog && !runtime.overlay.modal())
        return take_options_dialog(runtime, event);
    if (runtime.opponents) {
        auto& screens = *runtime.opponents;
        const auto before = screens.current();
        auto action = multiplayer::Action::none;
        // The window gives the letters of these keys as typed text.
        if (key && typing && runtime.window && screens.takes_text())
            return false;
        if (key) {
            constexpr int32_t shift = 0x198;
            auto code = event.key;
            if (typing && runtime.keyboard.held(shift)) {
                if (code == '=')
                    code = '+';
                else if (code >= 'a' && code <= 'z')
                    code -= 'a' - 'A';
            }
            action = screens.key(code);
        } else if (event.kind == MenuEvent::Kind::press || event.kind == MenuEvent::Kind::release)
            action = screens.pointer(event.x, event.y, event.kind == MenuEvent::Kind::press);
        if (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
            event.kind == MenuEvent::Kind::release) {
            if (event.kind == MenuEvent::Kind::move)
                screens.hover(event.x, event.y);
            auto move = event;
            move.kind = MenuEvent::Kind::move;
            runtime.menu->handle(move);
        }
        if (action == multiplayer::Action::main_menu) {
            runtime.opponents.reset();
            runtime.searching = false;
            close_panel(runtime);
            runtime.pending.emplace_back("Multiplayer closed.");
        } else {
            if (before == "battlemenumulti" && screens.current() == "selectgame")
                runtime.lan.reset();
            if (runtime.in_war_room && !screens.in_war_room())
                leave_online(runtime);
            auto& owner = runtime.session;
            using multiplayer::Action;
            switch (action) {
            case Action::online:
                if (runtime.launch->multiplayer == nullptr) {
                    const WarRoomEntryResult entry = offer_war_room(runtime.online_table);
                    if (entry.opened) {
                        runtime.in_war_room = true;
                    } else {
                        screens.open("selectgame");
                        screens.refuse(entry.notice);
                    }
                }
                break;
            case Action::search:
                runtime.searching = true;
                break;
            case Action::host:
                if (owner.host)
                    owner.host(owner.context, screens.hosted());
                else
                    screens.refuse("Hosting is unavailable.");
                break;
            case Action::join:
                if (runtime.lan)
                    connect_room(runtime, MenuAction::join);
                break;
            case Action::play:
                if (owner.play)
                    owner.play(owner.context, screens.value());
                else
                    screens.refuse("Starting a network game is unavailable.");
                break;
            case Action::watch: {
                const auto path = oa::platform::path_from_utf8(screens.value());
                const auto error = owner.watch ? owner.watch(owner.context, path)
                                               : std::string("Playback is unavailable.");
                if (!error.empty())
                    screens.refuse(error);
                break;
            }
            default:
                break;
            }
            if (screens.current() != before)
                runtime.pending.emplace_back(
                    "Multiplayer screen " + std::string(screens.current())
                );
            if (!screens.notice().empty())
                runtime.pending.emplace_back(screens.notice());
        }
        return true;
    }
    if (!runtime.overlay.modal()) {
        const bool resume = (key && event.key == menu_keys::escape) ||
                            (pad && event.key == static_cast<int32_t>(Button::b));
        if (resume && runtime.lan_background)
            return close_room_dialog(runtime);
        if (panel && resume) {
            leave_panel(runtime);
            return true;
        }
        if ((runtime.covered_menu || runtime.paused) && !panel && (pause || resume))
            return follow_dialog(runtime, menus::dismissal(runtime.dialog));
        if (!panel &&
            (pause || (key && event.key == menu_keys::escape &&
                       runtime.overlay.screen().focus < 0 && runtime.overlay.escape_opens_menu())))
            return open_pause(runtime);
    }
    if (!runtime.overlay.modal())
        if (const auto taken = take_units_slider(runtime, event))
            return *taken;
    if (event.kind == MenuEvent::Kind::move) {
        const auto at = overlay_point(runtime, event);
        const bool highlight =
            (!panel || runtime.overlay.modal()) && runtime.overlay.hover(at.x, at.y);
        const bool notice_hit = runtime.overlay.notice_button_hovered();
        if (notice_hit) {
            runtime.pending.emplace_back("Notice hit");
        }
        if (runtime.overlay.modal()) {
            runtime.menu->point(event.x, event.y);
            return highlight;
        }
        return runtime.menu->handle(event) || highlight;
    }
    if ((!panel || runtime.overlay.modal()) && take_settings_input(runtime, event))
        return true;
    if (runtime.overlay.modal())
        return false;
    if (chatting && key && event.key == menu_keys::enter)
        return send_room_chat(runtime);
    if (chatting && event.kind == MenuEvent::Kind::wheel)
        return runtime.room_chat.scroll(runtime.panel_root, event);
    const bool changed = runtime.menu->handle(event);
    if (chatting)
        runtime.room_chat.typed = runtime.menu->edit_text();
    if (runtime.menu->take_information()) {
        runtime.information = true;
        runtime.options_dialog = std::make_unique<options::Screen>(
            *runtime.store, preview_settings(runtime), runtime.options.language()
        );
        runtime.pending.emplace_back("Game information preview page gamesettings");
        return true;
    }
    if (runtime.menu->take_options()) {
        open_installed_options(runtime);
        return true;
    }
    const auto action = runtime.menu->take_action();
    switch (action) {
    case MenuAction::host:
    case MenuAction::refresh:
    case MenuAction::join:
        return connect_room(runtime, action);
    case MenuAction::multiplayer:
        if (runtime.covered_menu || runtime.menu->quit())
            break;
        {
            const auto selection = runtime.menu->take_selection();
            // Without its connection screen the menu stays open and names the missing file.
            if (!runtime.panels->root)
                return open_choice(runtime, selection);
            if (!selection.panel.empty())
                runtime.pending.push_back("Opened " + std::string(selection.panel));
            if (!open_panel(runtime, "selectgame", Destination::pause, &*runtime.panels->root))
                return false;
            if (!runtime.cinema.input.empty() &&
                runtime.cinema.input.front().kind == MenuEvent::Kind::release)
                runtime.cinema.input.pop_front();
        }
        // Scripted matches use the fixed two-seat setup and start directly.
        // A War Room battle is the exception: its entry lives on the
        // connection screen, so the screens open for it either way.
        if (!runtime.match_ticks || war_room_battle_requested(runtime.online_table)) {
            if (runtime.session.context == &runtime)
                runtime.session.expansion = campaign::expansion_installed(
                    *runtime.store, runtime.options.flag("", "PretendNoExpansion", false)
                );
            if (runtime.session.command.player_set || runtime.session.command.game_set ||
                runtime.session.command.password_set) {
                const auto saved = [&](std::string_view key) {
                    for (const auto& spec : platform::text_rules)
                        if (spec.name == key)
                            return platform::text_value(runtime.options, spec, "");
                    return std::string{};
                };
                ui::multiplayer::keep_saved_host_texts(
                    runtime.session.command,
                    saved("PlayerName"),
                    saved("GameName"),
                    saved("GamePassword")
                );
            }
            runtime.session.unit_ceiling = settings_unit_ceiling();
            runtime.opponents =
                std::make_unique<multiplayer::Screens>(*runtime.store, runtime.session);
            if (runtime.opponents->current().empty()) {
                // Leave the panel up so the key that follows can return to the menu.
                runtime.opponents.reset();
                runtime.pending.emplace_back("This installation has no connection screen.");
            }
        }
        return true;
    case MenuAction::story: {
        const auto selection = runtime.menu->take_selection();
        runtime.game = std::make_unique<KingdomsGame>();
        runtime.story = std::make_unique<Campaign>(*runtime.store, *runtime.game);
        runtime.story->moves = runtime.script.moves;
        if (runtime.window)
            runtime.story->present_loading = [&runtime](const Frame& frame) {
                runtime.pace.sample();
                runtime.window->present(frame, true, nullptr);
            };
        auto& options = runtime.options;
        if (runtime.headless && !runtime.preferences_file) {
            namespace prefs = oa::platform::preferences;
            options.restore(prefs::load(prefs::default_file()));
        }
        const campaign::BookOptions settings{
            options.language(),
            options.flag("", "PretendNoExpansion", false),
            options.flag("GameOptions", "CrusadesBalance", false),
            options.text("GameOptions", "FavoriteUser").value_or(""),
            options.text("GameOptions", "FavoriteCampaign").value_or(""),
            &runtime.progress
        };
        if (auto error = runtime.story->open(
                *runtime.store,
                runtime.pending,
                runtime.profiles.empty() ? runtime.folder : runtime.profiles,
                settings
            );
            !error.empty()) {
            runtime.story.reset();
            runtime.game.reset();
            return open_choice(runtime, selection);
        }
        // The chapter list is already recorded. The intro plays once, then the chooser.
        if (!selection.panel.empty())
            runtime.pending.push_back("Opened " + std::string(selection.panel));
        if (!play_menu_film(runtime, selection))
            return false;
        if (runtime.story->journal.screen == Screen::choice) {
            // A saved account keeps the spelling in the progress table when the
            // favourite was stored in another case and has no save directory yet.
            const auto& favorite = settings.favorite_user;
            auto& picked = runtime.story->journal.choice;
            if (!favorite.empty() && !same_name(picked.player, favorite)) {
                const auto saved = std::find_if(
                    runtime.progress.begin(), runtime.progress.end(), [&](const auto& entry) {
                        return same_name(entry.first.first, favorite);
                    }
                );
                if (saved != runtime.progress.end()) {
                    // The dialog is already open. A non-character redraws the edit
                    // from this spelling and leaves the typed text alone.
                    picked.player = saved->first.first;
                    runtime.story->journal.key(0);
                }
            }
            runtime.pending.push_back(std::string("Requested ") + campaign_chooser(runtime));
        }
        runtime.covered_menu = std::move(runtime.menu);
        bind_adventure(runtime);
        // The release belongs to the button that opened the book, not the chooser.
        if (!runtime.cinema.input.empty() &&
            runtime.cinema.input.front().kind == MenuEvent::Kind::release)
            runtime.cinema.input.pop_front();
        runtime.pending.emplace_back("Opened campaign choice.");
        return true;
    }
    case MenuAction::accept:
        if (runtime.entering_address()) {
            runtime.join_target = runtime.menu->edit_text();
            runtime.join_target_set = true;
            runtime.lan.reset();
            return connect_room(runtime, MenuAction::refresh);
        }
        if (runtime.choosing_map()) {
            if (auto error = runtime.lan->choose_map(runtime.menu->take_choice()); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
        }
        if ((runtime.covered_menu || runtime.paused) && !panel)
            return follow_dialog(runtime, "Ok") || changed;
        break;
    case MenuAction::choose:
    case MenuAction::next_page:
    case MenuAction::prior_page:
        break;
    case MenuAction::player_name:
        // The row is empty, or a computer player's that this machine runs.
        if (runtime.in_room)
            return click_room_name(runtime, runtime.menu->action_row()) || changed;
        break;
    case MenuAction::player_side:
    case MenuAction::computer_side:
        if (runtime.in_setup ||
            (runtime.in_room && runtime.lan->own_seat(runtime.menu->action_row()))) {
            const auto row = runtime.menu->action_row();
            auto& side =
                action == MenuAction::player_side ? runtime.seats.player : runtime.seats.computer;
            const auto& names = runtime.playable_sides;
            const auto selected = std::ranges::find_if(names, [&](const auto& entry) {
                return runtime.in_room ? entry.first == runtime.lan->info(row).side
                                       : entry.second == side;
            });
            if (selected == names.end())
                break;
            const auto& next = names[next_side(
                names,
                static_cast<std::size_t>(selected - names.begin()),
                runtime.in_room ? runtime.lan.get() : nullptr
            )];
            if (runtime.in_room) {
                if (auto error = runtime.lan->choose_side(next.first, row); !error.empty())
                    return connection_error(runtime, std::move(error));
                return open_room(runtime);
            }
            side = next.second;
            return open_panel(runtime, kSkirmishScreen);
        }
        break;
    case MenuAction::player_team:
        if (runtime.in_room && runtime.lan && !runtime.lan->options_locked()) {
            const auto row = runtime.menu->action_row();
            const auto next = ui::multiplayer::next_team(runtime.lan->seat_team(row));
            if (auto error = runtime.lan->choose_team(next, row); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
        }
        break;
    case MenuAction::setup:
        if (!runtime.covered_menu && !runtime.menu->quit()) {
            (void)runtime.menu->take_choice();
            return open_choice(runtime, runtime.menu->take_selection());
        }
        break;
    case MenuAction::previous:
        if (runtime.lan_background)
            return close_room_dialog(runtime);
        if ((runtime.covered_menu || runtime.paused) && !panel)
            return follow_dialog(runtime, menus::dismissal(runtime.dialog)) || changed;
        if (panel) {
            leave_panel(runtime);
            return true;
        }
        break;
    case MenuAction::play:
        if (runtime.in_setup)
            return start_skirmish(runtime);
        if (runtime.in_room && runtime.lan->start_host()) {
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the host pressed Play\n" << std::flush;
            return true;
        }
        [[fallthrough]];
    case MenuAction::toggle_ready:
        if (runtime.in_room && !runtime.lan->info(runtime.lan->game().local_seat).host &&
            (runtime.lan->stage() == LanStage::seated || action == MenuAction::toggle_ready)) {
            if (auto error = runtime.lan->toggle_guest_ready(); !error.empty())
                return connection_error(runtime, std::move(error));
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the guest pressed "
                          << (action == MenuAction::play ? "Play" : "Ready") << '\n'
                          << std::flush;
            return open_room(runtime);
        }
        break;
    case MenuAction::chat:
        if (runtime.in_room)
            return take_room_line(runtime);
        break;
    case MenuAction::none:
        break;
    }
    const auto choice = runtime.menu->take_choice();
    const bool covering = runtime.covered_menu || runtime.paused;
    if (runtime.in_multiplayer && !runtime.in_room && same_name(choice, "EnterTCPIPAddress") &&
        (!runtime.lan || runtime.lan->stage() < LanStage::waiting))
        return open_panel(runtime, "entertcpipaddress") || changed;
    if (runtime.in_room && same_name(choice, "Map") && runtime.lan->may_choose_map())
        return open_panel(runtime, "choosemap") || changed;
    if (runtime.in_room && same_name(choice, "ViewMap") && !runtime.lan->may_choose_map())
        return open_panel(runtime, "viewmap") || changed;
    if (covering && !runtime.binding && !runtime.showing_battle && !runtime.story &&
        (choice == "LoadGame" || choice == "SaveGame")) {
        open_chooser(runtime, choice);
        return true;
    }
    if (runtime.in_setup && same_name(choice, "LoadSkirmish")) {
        runtime.pause_mode = SaveMode::skirmish;
        open_chooser(runtime, "LoadGame");
        return true;
    }
    if (panel && same_name(choice, "Options"))
        return runtime.overlay.handle(settings::Action::open_settings) || changed;
    if (covering && !runtime.in_setup && !runtime.in_multiplayer && !runtime.story &&
        !runtime.showing_battle && !choice.empty())
        return follow_dialog(runtime, choice) || changed;
    if (!runtime.covered_menu && !runtime.menu->quit() && !choice.empty())
        return open_choice(runtime, runtime.menu->take_selection()) || changed;
    return changed;
}

} // namespace runtime_calls

namespace {

/// Gives a recording's scripted keys and clicks to the menu, one frame at a time.
bool deliver_playback_input(Runtime& runtime) {
    if (runtime.next_step >= runtime.script.steps.size() ||
        runtime.script.steps[runtime.next_step].frame != runtime.frames_drawn + 1)
        return true;
    const InputStep& step = runtime.script.steps[runtime.next_step++];
    MenuEvent made{};
    for (const auto& event : step.events) {
        if (!headless_event(runtime, event, made)) {
            if (!runtime.problem.empty()) {
                runtime.failed = true;
                return false;
            }
            continue;
        }
        const auto* id_before = runtime.overlay.screen().id;
        const std::string_view before = id_before == nullptr ? std::string_view{} : id_before;
        (void)take_menu_input(runtime, made);
        if (!runtime.problem.empty()) {
            runtime.failed = true;
            return false;
        }
        // Resume clears the menu inside the key handler. Exit and Options
        // leave a choice for the dialog that follows.
        if (runtime.menu) {
            const auto choice = runtime.menu->take_choice();
            const auto action = runtime.menu->take_action();
            const bool menu_click = runtime.covered_menu && !runtime.showing_battle &&
                                    !runtime.in_setup && !runtime.in_multiplayer;
            if (menu_click && !choice.empty())
                (void)follow_dialog(runtime, choice);
            else if (menu_click && action == MenuAction::previous)
                (void)follow_dialog(runtime, menus::dismissal(runtime.dialog));
            if (!runtime.problem.empty()) {
                runtime.failed = true;
                return false;
            }
        }
        const auto* id_now = runtime.overlay.screen().id;
        const std::string_view now = id_now == nullptr ? std::string_view{} : id_now;
        if (before != now) {
            std::string line = "OA screen ";
            line.append(now);
            if (runtime.overlay.screen().locked != nullptr)
                line.append(" ").append(runtime.overlay.screen().locked);
            runtime.pending.push_back(std::move(line));
        }
    }
    return true;
}

} // namespace

namespace runtime_calls {

bool finished(const Runtime& runtime) {
    return runtime.menu->quit() || runtime.dialog == Destination::quit ||
           runtime.dialog == Destination::restart || runtime.dialog == Destination::main_menu ||
           runtime.dialog == Destination::resume || runtime.overlay.switching();
}

bool receive_input(void* context) {
    auto& runtime = *static_cast<Runtime*>(context);
    runtime.sound->update();
    if (runtime.cinema.quit ||
        !another_frame(runtime.frame_limit, runtime.frames_drawn, runtime.window != nullptr))
        return false;
    if (runtime.check_map_side)
        return true;
    if (!runtime.terrain_map.empty())
        return runtime.play_demo.empty() ? true : deliver_playback_input(runtime);
    runtime.now = runtime.clock_ms();
    if (!runtime.behind_dialog && runtime.messages.next) {
        ui::screens_dialogs::Request request;
        if (runtime.messages.next(runtime.messages.context, runtime.overlay.screen().id, request) &&
            (!show_message(runtime, request) || !draw_pointer(runtime))) {
            runtime.failed = true;
            return false;
        }
    }
    std::vector<MenuEvent> events;
    // The line opened on an earlier frame, so this frame's text is delivered.
    if (runtime.window && runtime.showing_battle && runtime.battle &&
        battle_console_open(*runtime.battle))
        runtime.window->accept_text(true);
    // The input file's step for the frame about to be drawn.
    if (runtime.next_step < runtime.script.steps.size() &&
        runtime.script.steps[runtime.next_step].frame == runtime.frames_drawn + 1) {
        const InputStep& step = runtime.script.steps[runtime.next_step++];
        if (runtime.window) {
            std::string problem = runtime.window->push(step.events);
            if (!problem.empty()) {
                fail(runtime, std::move(problem));
                runtime.failed = true;
                return false;
            }
        } else {
            // A press without a point uses the last move, including a move
            // earlier in this step that the menu has not seen yet.
            MenuEvent made;
            made.x = runtime.showing_battle ? runtime.battle_x : runtime.menu->pointer_x();
            made.y = runtime.showing_battle ? runtime.battle_y : runtime.menu->pointer_y();
            for (const auto& event : step.events) {
                if (headless_event(runtime, event, made))
                    events.push_back(made);
                else if (!runtime.problem.empty()) {
                    runtime.failed = true;
                    return false;
                }
            }
        }
    }
    const bool open =
        !runtime.window || runtime.window->pump(runtime.overlay.frame_wait_ms(), events);
    // The dialogs follow the window's size before the events land on them.
    if (runtime.window)
        runtime.overlay.place_in(runtime.window->canvas());
    follow_window(runtime);
    const int32_t x = runtime.menu->pointer_x();
    const int32_t y = runtime.menu->pointer_y();
    const bool had_dialog = runtime.behind_dialog.has_value();
    bool changed = !had_dialog && (runtime.match ? runtime.match->advance(runtime.frames_drawn)
                                                 : runtime.overlay.update());
    if (!runtime.match && runtime.searching && runtime.opponents) {
        runtime.searching = false;
        auto& owner = runtime.session;
        auto& screens = *runtime.opponents;
        if (owner.discover)
            screens.discovered(owner.discover(owner.context, screens.value()));
        else {
            screens.key(menu_keys::escape);
            screens.refuse("Network discovery is unavailable.");
            runtime.pending.emplace_back(screens.notice());
        }
        runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
        changed = true;
    }
    if (!runtime.match && runtime.opponents) {
        const auto before = runtime.opponents->current();
        changed = runtime.opponents->update() || changed;
        if (runtime.opponents->current() != before) {
            runtime.pending.emplace_back(
                "Multiplayer screen " + std::string(runtime.opponents->current())
            );
            if (!runtime.opponents->notice().empty())
                runtime.pending.emplace_back(runtime.opponents->notice());
        }
    }
    if (runtime.window) {
        const bool console_line =
            runtime.showing_battle && runtime.battle && battle_console_open(*runtime.battle);
        runtime.window->accept_text(
            console_line || (runtime.in_war_room && runtime.opponents && !runtime.match &&
                             !runtime.overlay.modal() && runtime.opponents->takes_text())
        );
    }
    pump_war_room(runtime.online_table, runtime.now);
    // One live battle leaves after its score report. The closed line is
    // printed by the pump above, on the frame logout finishes, and the
    // process then exits. Until that frame the run's frame limit still holds.
    if (war_room_single_battle(runtime.online_table, true))
        return false;
    if (!runtime.match && runtime.options_dialog && !runtime.overlay.modal())
        changed = runtime.options_dialog->pulse() || changed;
    auto& cinema = runtime.cinema;
    cinema.input.insert(cinema.input.end(), events.begin(), events.end());
    while (!cinema.input.empty()) {
        const MenuEvent event = cinema.input.front();
        cinema.input.pop_front();
        const std::string_view before = runtime.overlay.screen().id;
        changed = take_menu_input(runtime, event) || changed;
        if (cinema.quit)
            return false;
        if (!runtime.problem.empty()) {
            runtime.failed = true;
            return false;
        }
        if (runtime.overlay.take_key_bindings_request() && !runtime.options_dialog) {
            // The page needs a menu under it. A battle still being played has none.
            if (runtime.showing_battle)
                runtime.overlay.notice(
                    "oa_box_key_bindings",
                    "Key bindings",
                    "Pause the battle or return to the main menu to change the keys."
                );
            else
                open_key_bindings(runtime);
        }
        if (runtime.overlay.take_atlas_request())
            open_darien_atlas(runtime);
        if (runtime.overlay.take_folder_request() && runtime.window) {
            const auto name = runtime.overlay.folder_name();
            const auto request = settings::current_request();
            const auto* files = request.files;
            if (runtime.overlay.other_folder() && request.ta_folder)
                runtime.window->show_folder(*request.ta_folder, runtime.opener);
            else if (name.empty())
                runtime.window->show_folder(runtime.folder, runtime.opener);
            else if (files)
                runtime.window->show_folder(*files / "Kingdoms" / name, runtime.opener);
        }
        if (runtime.missing_expansion && !runtime.overlay.modal())
            installation_notices(runtime, false);
        const auto& shown = runtime.overlay.screen();
        if (before != shown.id) {
            if (before == "oa_box_iron_plague_missing") {
                runtime.options.set_text(
                    "", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(runtime.folder)
                );
                save_game_options(runtime);
            }
            std::string line = "OA screen " + std::string(shown.id);
            if (shown.locked)
                line += " " + std::string(shown.locked);
            runtime.pending.push_back(std::move(line));
        }
        for (std::string& line : runtime.menu->take_reports())
            runtime.pending.push_back(std::move(line));
        if (finished(runtime))
            break;
    }
    if (runtime.story && !runtime.showing_battle) {
        auto& journal = runtime.story->journal;
        if ((journal.screen == Screen::choice || journal.screen == Screen::information) &&
            journal.lists.handle(
                journal.root,
                journal.choice,
                journal.rows,
                campaign::ListPointer::Action::pulse,
                runtime.menu->pointer_x(),
                runtime.menu->pointer_y()
            )) {
            bind_adventure(runtime);
            changed = true;
        }
    }
    if (runtime.story && runtime.story->journal.screen == Screen::movie) {
        auto& journal = runtime.story->journal;
        const auto previous = journal.picture().index;
        journal.advance(runtime.now - runtime.started);
        if (journal.screen != Screen::movie) {
            runtime.cinema.end_chapter();
            if (!start_chapter(runtime))
                return false;
        } else if (previous != journal.picture().index)
            runtime.cinema.sound(journal.picture());
        changed = true;
    }
    changed = drive_war_room_launch(runtime) || changed;
    changed = repeat_units_slider(runtime) || changed;
    changed = poll_room(runtime) || changed;
    changed = take_room_chat(runtime) || changed;
    if (!runtime.problem.empty()) {
        runtime.failed = true;
        return false;
    }
    if (runtime.showing_battle) {
        runtime.changed = true;
        return open;
    }
    // A text field advances its blink once per menu frame, even between key presses.
    if (runtime.entering_address() || runtime.online_room_open() ||
        (runtime.story && runtime.story->journal.screen == Screen::choice))
        changed = true;
    if (changed && !compose_menu(runtime)) {
        runtime.failed = true;
        return false;
    }
    if ((changed || runtime.hover.active() || had_dialog != runtime.behind_dialog.has_value() ||
         x != runtime.menu->pointer_x() || y != runtime.menu->pointer_y()) &&
        !draw_pointer(runtime)) {
        runtime.failed = true;
        return false;
    }
    return open && !finished(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
