// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The menu's events: one event taken on the main menu, a panel, a dialog or
// the setup; the events of a run without a window; the input a recording
// plays back; and the game hooks' receive_input.

#include "runtime_brain_lab.hpp"
#include "runtime_calls.hpp"
#include "runtime_camera.hpp"
#include "match_setup.hpp"
#include "window.hpp"

#include "oa/app/shell/away.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/kingdoms/core/game.h"

#include "oa/app/shell/game_window.hpp"
#include "oa/data/map_pack/campaign.hpp"
#include "oa/kingdoms/app/hook_call.hpp"
#include "oa/kingdoms/ui/gui/list_edit.hpp"
#include "oa/ui/key_bindings/chord.hpp"

#include "oa/app/shell/graphics_packs.hpp"

#include <algorithm>

namespace oa::kingdoms::app {

namespace runtime_calls {

bool headless_event(
    Runtime& runtime, const oa::app::automation::InputEvent& event, MenuEvent& made
) {
    namespace automation = oa::app::automation;
    namespace keys = oa::ui::key_bindings;
    if (event.kind == automation::InputKind::text) {
        made.kind = MenuEvent::Kind::text;
        made.text = event.text;
        return true;
    }
    // A stick is not a menu event. Photo mode reads this sample on the same frame.
    if (event.kind == automation::InputKind::pad_stick) {
        runtime.pad_sample = {};
        runtime.pad_sample.left.x = static_cast<float>(event.stick_lx) / 1000.0F;
        runtime.pad_sample.left.y = static_cast<float>(event.stick_ly) / 1000.0F;
        runtime.pad_sample.right.x = static_cast<float>(event.stick_rx) / 1000.0F;
        runtime.pad_sample.right.y = static_cast<float>(event.stick_ry) / 1000.0F;
        runtime.pad_sample.now_ms = runtime.now;
        runtime.pad_sample_set = true;
        return false;
    }
    const bool rejected = event.has_point && event.space != automation::PointSpace::game;
    if (rejected)
        fail(runtime, "A run without a window takes points in the game's space only.");
    if (rejected)
        return false;
    if ((event.kind == automation::InputKind::key_down ||
         event.kind == automation::InputKind::key_up) &&
        event.keycode == 0) {
        fail(runtime, "A key of a run without a window needs its keycode.");
        return false;
    }
    auto& held = runtime.held_keys;
    const auto held_at = [&](uint32_t scancode) {
        return scancode < held.size() && held[scancode];
    };
    oa::app::InputEvent input = oa::app::input_from_script(event);
    if (event.kind == automation::InputKind::key_down ||
        event.kind == automation::InputKind::key_up) {
        input.chord.repeat =
            event.kind == automation::InputKind::key_down && held_at(event.scancode);
        if (event.scancode < held.size())
            held[event.scancode] = event.kind == automation::InputKind::key_down;
    }
    uint8_t mods = 0;
    if (held_at(224) || held_at(228))
        mods = static_cast<uint8_t>(mods | keys::ctrl);
    if (held_at(225) || held_at(229))
        mods = static_cast<uint8_t>(mods | keys::shift);
    if (held_at(226) || held_at(230))
        mods = static_cast<uint8_t>(mods | keys::alt);
    if (held_at(227) || held_at(231))
        mods = static_cast<uint8_t>(mods | keys::meta);
    input.chord.modifiers = mods;
    if (!menu_from_input(input, made))
        return false;
    made.system = held_at(226) || held_at(230);
    made.shift = held_at(225) || held_at(229);
    made.primary = held_at(224) || held_at(228) || held_at(227) || held_at(231);
    return true;
}

void apply_pack_choices(const oa::ui::engine_settings::EngineSettings& settings) {
    oa::app::set_graphics_packs_off(settings.graphics_packs_off);
    oa::app::set_shader_packages(settings.shader_packages);
}

void ready_battle_input(Runtime& runtime) {
    if (battle_camera_ready(*runtime.battle))
        return;
    const auto choices = read_camera_choices(
        runtime.preferences_file, keys_folder(runtime), played_mod(runtime), runtime.run_keys
    );
    apply_pack_choices(choices.settings);
    // Read once: what the console shows or hides without storing holds for the run.
    if (!runtime.frame_stats.settings_read) {
        apply_stats_settings(runtime.frame_stats, choices.settings);
        if (runtime.profile) {
            runtime.frame_stats.mod_name = runtime.profile->name;
            runtime.frame_stats.mod_version = runtime.profile->version;
        }
    }
    set_battle_camera(*runtime.battle, choices, runtime.services);
    // The camera reads the keys before the helpers. The loaded settings then
    // turn the numpad pointer and hold to confirm on for this battle.
    if (runtime.oa_screens)
        runtime.oa_screens->read_settings();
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

/// Keeps the game's pointer where an event left it while one of Open
/// Annihilation's screens takes the event.
void follow_pointer(Runtime& runtime, const MenuEvent& event) {
    if (event.kind != MenuEvent::Kind::move && event.kind != MenuEvent::Kind::press &&
        event.kind != MenuEvent::Kind::release)
        return;
    if (runtime.showing_battle) {
        runtime.battle_x = event.x;
        runtime.battle_y = event.y;
        // A menu over the battle keeps its pointer too: the camera reads it when Settings closes.
        if (runtime.battle && !runtime.options_dialog &&
            (battle_menu_open(*runtime.battle) || battle_aims_open(*runtime.battle) ||
             battle_question_open(*runtime.battle)))
            track_menu_pointer(*runtime.battle, event.x, event.y, event.focused);
    } else if (runtime.menu) {
        runtime.menu->point(event.x, event.y);
    }
    if (event.kind == MenuEvent::Kind::move && runtime.oa_screens->notice_button_hovered())
        runtime.pending.emplace_back("Notice hit");
}

/// Opens the console only when all the checks have finished.
///
/// @param[in,out] runtime the game on the connection panel
/// @return true if the screen changed
bool take_online_entry(Runtime& runtime) {
    if (!runtime.opponents || !runtime.oa_screens->take_online_entry())
        return false;
    auto& screens = *runtime.opponents;
    const auto entry = offer_war_room(runtime.war_room);
    if (entry.opened) {
        runtime.in_war_room = true;
        if (!screens.in_war_room()) {
            screens.open("byupdateconsole");
            runtime.pending.emplace_back("Multiplayer screen byupdateconsole");
        }
    } else {
        screens.open("selectgame");
        screens.refuse(entry.notice);
    }
    return true;
}

/// A local connection box reads letters only in the entry with the caret.
const oa::formats::gui::Widget* local_box_entry(const Runtime& runtime) {
    if (!runtime.opponents || runtime.in_war_room || runtime.match)
        return nullptr;
    const auto& boxes = *runtime.opponents;
    for (const auto& control : boxes.controls())
        if (boxes.caret_in(control))
            return &control;
    return nullptr;
}

/// Tells whether a menu of the game takes the pointer, and not a battle, a battle's own menu
/// or a screen of Open Annihilation.
bool menu_in_front(const Runtime& runtime) {
    if (runtime.oa_screens->modal())
        return false;
    return !runtime.showing_battle ||
           (!runtime.requester && !runtime.match && (runtime.chooser || runtime.options_dialog));
}

/// Tells whether a right press, or the release after it, acts as the left button does. It
/// acts on buttons, boxes and arrows; rows, tracks and text fields leave it alone.
bool right_presses(Runtime& runtime, const MenuEvent& event) {
    if (event.kind == MenuEvent::Kind::press)
        runtime.right_pressed = button_at(runtime, event.x, event.y);
    else if (event.kind == MenuEvent::Kind::release)
        return std::exchange(runtime.right_pressed, false);
    return runtime.right_pressed;
}

} // namespace

bool open_story(Runtime& runtime, const menu::Selection& selection) {
    runtime.game = std::make_unique<KingdomsGame>();
    open_campaign_packs(runtime);
    runtime.story = std::make_unique<Campaign>(*runtime.store, *runtime.game);
    runtime.story->moves = runtime.script.moves;
    auto& options = runtime.options;
    if (runtime.headless && !runtime.preferences_file) {
        namespace prefs = oa::platform::preferences;
        options.restore(prefs::load(prefs::default_file()));
        // The run keeps the language it started in, which the file does not name.
        options.set_text("InterfaceOptions", "Language", ui::language::active_word());
    }
    // A campaign that can no longer be played is not opened by itself.
    auto favorite = options.text("GameOptions", "FavoriteCampaign").value_or("");
    if (!oa::data::map_pack::campaign_table_id(favorite).empty() &&
        !show_campaign_pack(runtime, favorite).empty())
        favorite.clear();
    const campaign::BookOptions settings{
        options.language(),
        options.flag("", "PretendNoExpansion", false),
        options.flag("GameOptions", "CrusadesBalance", false),
        options.text("GameOptions", "FavoriteUser").value_or(""),
        favorite,
        &runtime.progress,
        campaign_players_folder(runtime),
        control_text_width(runtime),
        [&runtime](std::string_view book) { return campaign_pack_title(runtime, book); },
        [&runtime](std::string_view book) { return show_campaign_pack(runtime, book); }
    };
    // A launch that isolates its players reads none of the installed game's.
    const auto& installed = runtime.profiles.empty() ? runtime.folder : runtime.profiles;
    if (auto error = runtime.story->open(*runtime.store, runtime.pending, installed, settings);
        !error.empty()) {
        runtime.story.reset();
        runtime.game.reset();
        close_campaign_packs(runtime);
        return open_choice(runtime, selection);
    }
    // The chapter list is already recorded. The intro plays once, then the chooser.
    if (!selection.panel.empty())
        runtime.pending.push_back("Opened " + std::string(selection.panel));
    if (!play_menu_film(runtime, selection))
        return false;
    if (runtime.story->journal.screen == Screen::choice)
        runtime.pending.push_back(std::string("Requested ") + campaign_chooser(runtime));
    runtime.covered_menu = std::move(runtime.menu);
    bind_adventure(runtime);
    // The release belongs to the button that opened the book, not the chooser.
    if (!runtime.cinema.input.empty() &&
        runtime.cinema.input.front().kind == MenuEvent::Kind::release)
        runtime.cinema.input.pop_front();
    runtime.pending.emplace_back("Opened campaign choice.");
    return true;
}

bool take_menu_input(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    auto& oa_screens = *runtime.oa_screens;
    const bool key = event.kind == MenuEvent::Kind::key;
    // The window can give a key's letter as text after another event or in a
    // later frame. The key has typed it already, in the field it was meant for.
    auto& typed = runtime.connection_letters;
    if (event.kind == MenuEvent::Kind::text && event.text.size() == 1) {
        if (const auto at = typed.find(event.text[0]); at != typed.npos) {
            if (at + 1 == typed.size())
                runtime.connection_letter_last = false;
            typed.erase(at, 1);
            return false;
        }
    } else if (event.kind != MenuEvent::Kind::move && event.kind != MenuEvent::Kind::key_up)
        runtime.connection_letter_last = false;
    if (event.right && menu_in_front(runtime)) {
        if (right_presses(runtime, event)) {
            MenuEvent left = event;
            left.right = false;
            return take_menu_input(runtime, left);
        }
        // Only the War Room's lists give the right button a meaning of its own.
        return take_war_room_input(runtime, event);
    }
    // A key let go under a message box is up when the box closes: Ctrl+L opens
    // one, and F1 after it is not Ctrl+F1.
    if (key || event.kind == MenuEvent::Kind::key_up) {
        runtime.keyboard.update(event.key, key, event.scancode);
        // Text that comes once the key is up is the player's own.
        if (!key && !typed.empty()) {
            const auto of_key = [&](char letter) {
                return letter == event.key || letter == shifted_key(event.key);
            };
            if (of_key(typed.back()))
                runtime.connection_letter_last = false;
            std::erase_if(typed, of_key);
        }
        if (event.key == menu_keys::left_command) {
            runtime.left_command = key;
            return false;
        }
        if (event.key == menu_keys::right_command) {
            runtime.right_command = key;
            return false;
        }
    }
    // A message box of the game covers everything under it.
    if (!runtime.requester || !runtime.behind_dialog ||
        oa_screens.screen_id() == OaScreens::close_question) {
        if (const auto taken = oa_screens.take_first(event)) {
            follow_pointer(runtime, event);
            if (!runtime.showing_battle && runtime.menu && !oa_screens.modal())
                runtime.menu->uncover(runtime.menu->pointer_x(), runtime.menu->pointer_y(), true);
            return *taken;
        }
        if (const auto taken = runtime.photo->take(event))
            return *taken;
    }
    if (runtime.public_chat_hint && runtime.room_open() && !runtime.requester) {
        follow_pointer(runtime, event);
        if (event.kind == MenuEvent::Kind::release || (key && event.key == menu_keys::escape))
            runtime.public_chat_hint.reset();
        return true;
    }
    if (runtime.showing_battle && runtime.battle && !runtime.requester &&
        battle_aims_open(*runtime.battle)) {
        follow_pointer(runtime, event);
        take_aims_input(*runtime.battle, event, runtime.pending);
        return true;
    }
    // Neither the battle nor its menu hears anything until the question is answered.
    if (runtime.showing_battle && runtime.battle && !runtime.requester &&
        battle_question_open(*runtime.battle)) {
        oa::kingdoms::ui::touch::drop_fingers(runtime.touch);
        follow_pointer(runtime, event);
        take_question_input(*runtime.battle, event, runtime.pending);
        return true;
    }
    if (event.kind == MenuEvent::Kind::wheel) {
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
               !battle_menu_open(*runtime.battle) && take_battle_mouse(runtime, event);
    if (event.kind == MenuEvent::Kind::text) {
        if (runtime.requester || runtime.options_dialog || oa_screens.modal())
            return false;
        if (runtime.room_open())
            return type_room_line(runtime, event.text);
        if (local_box_entry(runtime)) {
            // Caps Lock and other keyboard layouts give the held key another letter.
            if (event.text.size() == 1 && std::exchange(runtime.connection_letter_last, false)) {
                typed.pop_back();
                runtime.opponents->key('\b');
            }
            // A paste or an on-screen keyboard gives a whole string. Control
            // characters in it must never change fields or submit the form.
            for (const auto letter : ui::gui::letter_keys(event.text))
                runtime.opponents->key(letter);
            return true;
        }
        if (runtime.chooser)
            return type_save_name(runtime, event.text);
        if (runtime.story && !runtime.showing_battle &&
            runtime.story->journal.screen == campaign::Screen::choice)
            return type_campaign_name(runtime, event.text);
        if (!runtime.showing_battle || !runtime.battle || !battle_takes_text(*runtime.battle))
            return take_war_room_input(runtime, event);
    }
    if (const auto taken = take_pad_menu(runtime, event))
        return *taken;
    if (const auto taken = take_setup_button_key(runtime, event))
        return *taken;
    if (runtime.requester && runtime.behind_dialog) {
        const bool changed = runtime.menu->handle(event);
        if (!runtime.menu->closed())
            return changed;
        runtime.pending.push_back("Message answer " + std::to_string(runtime.message_box.choice));
        const MenuEvent pointer{
            MenuEvent::Kind::move, runtime.menu->pointer_x(), runtime.menu->pointer_y()
        };
        const auto asked = std::exchange(runtime.asked_player, std::nullopt);
        const bool on_box =
            ui::gui::panel::stands_at(runtime.message_box.root, pointer.x, pointer.y);
        drop_message(runtime);
        if (runtime.showing_battle)
            return true;
        if (asked && runtime.lan) {
            runtime.menu->uncover(pointer.x, pointer.y, on_box);
            (void)answer_rejection(runtime, *asked, runtime.message_box.choice);
            return true;
        }
        if (runtime.story && !runtime.story->journal.choice.confirmation.empty()) {
            constexpr int32_t yes = 4;
            runtime.story->journal.answer_delete(runtime.message_box.choice == yes);
            const bool moved =
                pointer.x != runtime.menu->pointer_x() || pointer.y != runtime.menu->pointer_y();
            bind_adventure(runtime);
            if (moved)
                runtime.menu->arrive(pointer.x, pointer.y);
            if (!moved || !on_box)
                (void)runtime.menu->handle(pointer);
            return true;
        }
        if (runtime.lan && (runtime.lan->creator_left() || runtime.lan->rejected()) &&
            runtime.lan->stage() < LanStage::starting) {
            leave_panel(runtime);
            return true;
        }
        // An open saved games dialog still covers the menu under the message.
        if (!runtime.chooser)
            runtime.menu->uncover(pointer.x, pointer.y, on_box);
        return true;
    }
    // A held Escape takes back one thing, and never closes the menu it opened or the results.
    if (key && event.key == menu_keys::escape && event.repeat &&
        (runtime.showing_battle || runtime.paused || runtime.match))
        return false;
    if (runtime.match) {
        const bool changed = runtime.match->handle(event);
        if (runtime.story && runtime.match->result_closed()) {
            const bool menu = runtime.match->finished();
            const bool replay = runtime.match->replaying_chapter();
            // The main menu drops the campaign that holds the words.
            std::string closing = menu ? campaign_closing(runtime) : std::string();
            runtime.match.reset();
            drop_battle(runtime);
            runtime.frozen.reset();
            runtime.showing_battle = false;
            runtime.sound->menu();
            runtime.ground.pixels.clear();
            if (menu) {
                if (!open_main_menu(runtime, false))
                    return false;
                log_screen(runtime);
                return closing.empty() ||
                       (compose_menu(runtime) &&
                        show_message(
                            runtime, {"ok", std::move(closing), runtime.options.language()}
                        ));
            }
            runtime.story->victory.reset();
            runtime.story->loading_picture.reset();
            // A loss plays the chapter again. A win returns to the book.
            // Proceed has shown the chapter's films again.
            if (replay) {
                runtime.story->films_shown = true;
                if (!key) {
                    runtime.battle_x = event.x;
                    runtime.battle_y = event.y;
                }
                return start_chapter(runtime);
            }
            if (!show_chapter(runtime))
                return false;
            bind_adventure(runtime);
            log_screen(runtime);
            return true;
        }
        const bool to_room = runtime.match->room_asked();
        const bool to_games = runtime.match->games_asked();
        const bool to_war_room = runtime.match->war_room_asked();
        if (!to_room && !to_games && !to_war_room && !runtime.match->finished())
            return changed;
        if (runtime.match->launched_online()) {
            call_hook_or_raise<&WarRoomHooks::battle_left>(runtime.war_room);
            // The main menu signs the player out, as every way there from the War Room does.
            if (!to_war_room)
                leave_online(runtime);
        }
        runtime.match.reset();
        drop_battle(runtime);
        runtime.finished_room.reset();
        runtime.position.reset();
        runtime.frozen.reset();
        if (!open_main_menu(runtime, false))
            return false;
        if (to_war_room) {
            // The War Room lies over the panel it was entered from.
            if (!open_panel(runtime, "selectgame"))
                return false;
            return_to_war_room(runtime);
            return true;
        }
        if (to_games)
            return open_game_list(runtime);
        return !to_room || open_setup(runtime, kSkirmishScreen);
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
        return chooser_event(runtime, event);
    // The game's own Options covers the battle menu it was opened from.
    if (runtime.showing_battle && runtime.options_dialog)
        return take_options_dialog(runtime, event);
    const bool pad = event.kind == MenuEvent::Kind::pad && !event.released;
    const bool pause = (key && event.key == menu_keys::f2) ||
                       (pad && event.key == static_cast<int32_t>(Button::start));
    // The layer opens Settings by the key a layout gives it. The comma works while it has it.
    const bool shortcut =
        key && event.key == ',' &&
        (runtime.keyboard.held(0x199) || runtime.left_command || runtime.right_command) &&
        oa_screens.comma_opens_settings();
    if (runtime.showing_battle) {
        MenuEvent play = event;
        // The battle's menu takes the fingers that were down when it opened.
        if (runtime.battle && battle_menu_open(*runtime.battle))
            oa::kingdoms::ui::touch::drop_fingers(runtime.touch);
        else if (runtime.battle && route_battle_touch(runtime, play))
            return true;
        const bool held = runtime.battle && battle_menu_in_front(*runtime.battle);
        // The battle menu's key, which the installed table has on F1, and Start open the
        // menus, and so does Back's key with nothing left to take back. F2 is the installed
        // briefing key.
        const bool start = pad && event.key == static_cast<int32_t>(Button::start);
        const bool escape_menu =
            key && !held && runtime.battle &&
            battle_key_presses(*runtime.battle, event, "game.back") &&
            battle_escape_step(*runtime.battle, oa_screens.escape_opens_menu()) ==
                oa::ui::engine_settings::EscapeStep::open_menu;
        // With no battle left to play, no layout is in force, and the installed key asks.
        const bool asks_menu =
            key &&
            (runtime.battle ? battle_key_presses(*runtime.battle, event, "game.menu") ||
                                  (event.key == menu_keys::f1 && !event.table_key &&
                                   battle_key_presses(*runtime.battle, event, "game.menu", true))
                            : event.key == menu_keys::f1);
        const bool menu_key = start || escape_menu || asks_menu;
        // The battle menu key while a recording is open draws the playback menu.
        if (runtime.watch && menu_key && !held)
            return open_playback_menu(runtime);
        if (!held && runtime.battle && runtime.launch && runtime.launch->live_menus && menu_key)
            return open_pause(runtime);
        if (held) {
            if (shortcut)
                return oa_screens.open_settings();
            if (event.kind == MenuEvent::Kind::move)
                (void)oa_screens.hover(event);
            MenuEvent press = event;
            press.right = false;
            if (oa_screens.take(press))
                return true;
        }
        // A run of --match-ticks is over before its picture shows: no battle
        // is left to play, and Escape leaves the picture.
        if (key && event.key == menu_keys::escape && !runtime.battle)
            return return_from_battle(runtime);
        if (runtime.battle) {
            // Start runs the installed battle menu command and closes the open menu as Escape
            // does. F1 leaves an open menu as it is.
            auto routed = play;
            if (escape_menu) {
                routed.kind = MenuEvent::Kind::battle_menu;
            } else if (start && held) {
                routed.kind = MenuEvent::Kind::key;
                routed.key = menu_keys::escape;
            } else if (start) {
                (void)issue_command(runtime, routed, "F2Menu");
            }
            ready_battle_input(runtime);
            const auto action = battle_input(*runtime.battle, routed, runtime.pending);
            if (action == BattleAction::information) {
                open_battle_information(runtime);
                return true;
            }
            if ((action == BattleAction::save || action == BattleAction::load) &&
                brain_lab_running(runtime)) {
                oa_screens.notice_now(
                    "brain-lab-no-save",
                    std::string(oa::data::languages::interface_text("Brain Lab")),
                    std::string(oa::data::languages::interface_text(brain_lab_no_saves))
                );
                return true;
            }
            if (action == BattleAction::save || action == BattleAction::load) {
                open_chooser(runtime, action == BattleAction::save ? "SaveGame" : "LoadGame");
                return true;
            }
            if (action == BattleAction::options) {
                // An installation without the dialog still has Settings.
                if (!has_installed_options(runtime))
                    return oa_screens.open_settings();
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
            const bool shared = runtime.in_room && !runtime.war_room_launch_active;
            if (action == BattleAction::restart && (runtime.story || !shared))
                return restart_battle(runtime);
            if (action == BattleAction::restart || action == BattleAction::main_menu) {
                if (shared) {
                    // Release the armies before closing the room and returning
                    // directly to the main menu.
                    release_battle(runtime);
                    close_panel(runtime);
                    return true;
                }
                const bool launched = runtime.war_room_launch_active;
                if (!return_from_battle(runtime))
                    return false;
                // The War Room is open again, and the player still signed in.
                if (!launched)
                    leave_to_main_menu(runtime);
                return true;
            }
            const bool opened = battle_menu_in_front(*runtime.battle);
            if (action == BattleAction::exit_dialog) {
                runtime.oa_screens->open_menu(
                    menus::resource(runtime.pause_mode, Destination::exit)
                );
            } else if (opened != held) {
                if (opened) {
                    runtime.pause_mode = runtime.in_room ? SaveMode::multiplayer
                                         : runtime.story ? SaveMode::campaign
                                                         : SaveMode::skirmish;
                    const auto [dx, dy] = battle_menu_shift(*runtime.battle);
                    runtime.oa_screens->open_menu(
                        menus::resource(runtime.pause_mode, Destination::pause), {dx, dy}
                    );
                } else {
                    runtime.oa_screens->open_menu(battle_parent(runtime));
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
    const bool panel = runtime.in_multiplayer;
    const bool chatting = runtime.room_open();
    const bool room_line = runtime.in_room && runtime.menu->chatting();
    const bool typing = (runtime.opponents || chatting) && event.key >= ' ' && event.key <= '~';
    if (key || event.kind == MenuEvent::Kind::key_up) {
        if (shortcut && !panel && runtime.paused && oa_screens.open_settings())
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
    if (key && event.key == ',' && event.primary && oa_screens.comma_opens_settings())
        return oa_screens.open_settings();
    if (runtime.options_dialog)
        return take_options_dialog(runtime, event);
    // The window gives the letters of these keys as typed text. The space bar
    // presses the room's buttons until a line is begun.
    if (key && typing && chatting && room_line && runtime.window &&
        (event.key != ' ' || !runtime.menu->edit_text().empty()))
        return false;
    if (runtime.opponents) {
        auto& screens = *runtime.opponents;
        const auto before = screens.current();
        if (event.kind == MenuEvent::Kind::wheel)
            return screens.wheel(event.x, event.y, wheel_rows(event));
        auto action = multiplayer::Action::none;
        // The War Room uses the window's text for printable keys.
        if (key && typing && runtime.window && screens.takes_text())
            return false;
        // A held Tab goes one entry on. The original runs through the entries for as long as
        // Tab is held; ours differs on purpose, so that a slow press does not pass one by.
        if (key && event.key == menu_keys::tab && event.repeat)
            return false;
        if (key) {
            constexpr int32_t shift = 0x198;
            const auto code =
                typing && runtime.keyboard.held(shift) ? shifted_key(event.key) : event.key;
            const auto letters = [&] {
                const auto* entry = typing ? local_box_entry(runtime) : nullptr;
                return entry ? entry->edit_text.text.size() : 0;
            };
            if (typing && event.primary && local_box_entry(runtime))
                return false;
            const std::size_t before_key = letters();
            action = screens.key(code);
            if (letters() > before_key) {
                typed.push_back(static_cast<char>(code));
                runtime.connection_letter_last = true;
            }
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
            runtime.searching.reset();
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
                    runtime.oa_screens->begin_online_entry();
                    if (!take_online_entry(runtime))
                        screens.open("selectgame");
                }
                break;
            case Action::search:
                runtime.searching = screens.value();
                break;
            case Action::dismiss:
                if (before == "searchmessage") {
                    runtime.searching.reset();
                    runtime.search_box_until.reset();
                    runtime.lan.reset();
                    screens.discovered({});
                }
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
    const bool resume = (key && event.key == menu_keys::escape) ||
                        (pad && event.key == static_cast<int32_t>(Button::b));
    if (resume && runtime.lan_background)
        return close_room_dialog(runtime);
    if (chatting && key && event.key == menu_keys::escape)
        return false;
    if (panel && resume) {
        leave_panel(runtime);
        return true;
    }
    if ((runtime.covered_menu || runtime.paused) && !panel && (pause || resume))
        return follow_dialog(runtime, menus::dismissal(runtime.dialog));
    // With no battle on there is no battle menu, unless the caller or the
    // input script supplies one.
    const bool battle_session =
        runtime.binding || runtime.saves || runtime.script.battle_menu_preview;
    if (battle_session && !panel &&
        (pause || (key && event.key == menu_keys::escape && oa_screens.marks.menu().focus < 0 &&
                   oa_screens.escape_opens_menu())))
        return open_pause(runtime);
    if (const auto taken = take_room_slider(runtime, event))
        return *taken;
    if (event.kind == MenuEvent::Kind::move) {
        const bool highlight = !panel && oa_screens.hover(event);
        const bool named = point_at_room_brain(runtime, event.x, event.y);
        return runtime.menu->handle(event) || highlight || named;
    }
    if (!panel && oa_screens.take(event))
        return true;
    if (chatting && event.kind == MenuEvent::Kind::wheel && !runtime.slider_held)
        return ui::gui::panel::wheel(runtime.panel_root, event.x, event.y, wheel_rows(event));
    const bool changed = runtime.menu->handle(event);
    if (runtime.menu->take_information()) {
        runtime.information = true;
        show_options(
            runtime,
            std::make_unique<options::Screen>(
                *runtime.store,
                preview_settings(runtime),
                runtime.options.language(),
                std::string{},
                runtime.pictures.modern_fonts()
            )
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
        // A run with a War Room session is the exception: its entry lives on
        // the connection screen, so the screens open for it either way.
        if (!runtime.match_ticks ||
            call_hook_or_raise<&WarRoomHooks::session_named>(runtime.war_room))
            open_connection_screens(runtime);
        return true;
    case MenuAction::story:
        return open_story(runtime, runtime.menu->take_selection());
    case MenuAction::accept:
        if (runtime.entering_address()) {
            runtime.join_target = runtime.menu->edit_text();
            runtime.join_target_set = true;
            runtime.lan.reset();
            return connect_room(runtime, MenuAction::refresh);
        }
        if ((runtime.covered_menu || runtime.paused) && !panel)
            return follow_dialog(runtime, "Ok") || changed;
        break;
    case MenuAction::choose:
    case MenuAction::next_page:
    case MenuAction::prior_page:
        break;
    case MenuAction::player_name:
        if (runtime.in_room)
            return click_room_name(runtime, runtime.menu->action_row()) || changed;
        break;
    case MenuAction::player_side:
    case MenuAction::computer_side:
        if (runtime.in_room && runtime.lan->own_seat(runtime.menu->action_row())) {
            const auto row = runtime.menu->action_row();
            const auto& names = runtime.playable_sides;
            const auto selected = std::ranges::find_if(names, [&](const auto& entry) {
                return entry.first == runtime.lan->info(row).side;
            });
            if (selected == names.end())
                break;
            const auto& next = names[next_side(
                names, static_cast<std::size_t>(selected - names.begin()), runtime.lan.get()
            )];
            if (auto error = runtime.lan->choose_side(next.first, row); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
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
    case MenuAction::room_rule:
        if (runtime.in_room && runtime.lan) {
            const auto rule = runtime.menu->take_choice();
            const auto ticked = setup::rule_ticked(runtime.lan->settings(), rule);
            if (!ticked)
                break;
            if (auto error = runtime.lan->choose_rule(rule, !*ticked); !error.empty())
                return connection_error(runtime, std::move(error));
            return open_room(runtime);
        }
        break;
    case MenuAction::player_colour:
        if (runtime.in_room && runtime.lan) {
            const auto row = runtime.menu->action_row();
            if (auto error = runtime.lan->choose_colour(row); !error.empty())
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
        if (runtime.in_room && runtime.lan->start_host()) {
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the host pressed Play\n" << std::flush;
            return true;
        }
        break;
    case MenuAction::toggle_ready:
        if (runtime.in_room && runtime.lan->takes_ready()) {
            // No player sends a map pack. A guest installs it before the battle.
            if (!runtime.match_ticks && runtime.lan->missing_pack()) {
                runtime.room_map.clear();
                return report_missing_map(runtime);
            }
            if (auto error = runtime.lan->toggle_guest_ready(); !error.empty())
                return connection_error(runtime, std::move(error));
            if (runtime.war_room_launch_active)
                std::cout << "Kingdoms war room launch: the guest pressed Ready\n" << std::flush;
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
    if (runtime.room_open() && runtime.war_room_launch_active && same_name(choice, "PrivateChat")) {
        if (auto* console = call_hook_or_raise<&WarRoomHooks::dialogue>(runtime.war_room)) {
            runtime.public_chat = !runtime.public_chat;
            console->set_public_chat(runtime.public_chat);
            constexpr std::string_view option = "BYHelp_BattleRoom";
            if (runtime.options.text(boneyards_options, option).value_or("0") == "0") {
                runtime.public_chat_hint = runtime.now;
                runtime.options.set_text(boneyards_options, option, "1");
                save_game_options(runtime);
            }
            runtime.people_shown.reset();
            (void)take_room_chat(runtime);
        }
        return true;
    }
    if (runtime.in_room && same_name(choice, runtime.lan->may_choose_map() ? "Map" : "ViewMap"))
        return open_room_map(runtime) || changed;
    if (covering && !runtime.binding && !runtime.showing_battle && !runtime.story &&
        (choice == "LoadGame" || choice == "SaveGame")) {
        open_chooser(runtime, choice);
        return true;
    }
    if (panel && same_name(choice, "Options")) {
        open_installed_options(runtime);
        return true;
    }
    if (covering && !runtime.in_multiplayer && !runtime.story && !runtime.showing_battle &&
        !choice.empty())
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
        const std::string before = runtime.oa_screens->screen_id();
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
        if (before != runtime.oa_screens->screen_id())
            runtime.pending.push_back("OA screen " + runtime.oa_screens->screen_line());
    }
    return true;
}

} // namespace

namespace runtime_calls {

MenuAftermath settle_menu_event(Runtime& runtime, const std::string& screen_before) {
    MenuAftermath after{};
    if (runtime.cinema.quit) {
        after.stop = true;
        return after;
    }
    if (!runtime.problem.empty()) {
        runtime.failed = true;
        after.stop = true;
        return after;
    }
    take_tour_answer(runtime);
    if (runtime.missing_expansion && !runtime.oa_screens->modal())
        installation_notices(runtime, {});
    if (screen_before != runtime.oa_screens->screen_id()) {
        if (screen_before == "oa_box_iron_plague_missing") {
            runtime.options.set_text(
                "", "IronPlagueNoticeFolder", oa::platform::path_to_utf8(runtime.folder)
            );
            save_game_options(runtime);
        }
        runtime.pending.push_back("OA screen " + runtime.oa_screens->screen_line());
    }
    for (std::string& line : runtime.menu->take_reports())
        runtime.pending.push_back(std::move(line));
    if (finished(runtime))
        after.done = true;
    return after;
}

MenuAftermath deliver_menu_event(Runtime& runtime, const MenuEvent& event, bool& changed) {
    // The pad placed the system pointer here. That mouse move is not the player's.
    if (!runtime.pad_poll.on && runtime.pad_warp_pending && event.kind == MenuEvent::Kind::move) {
        const bool echo = event.x == runtime.pad_warp_x && event.y == runtime.pad_warp_y;
        runtime.pad_warp_pending = false;
        if (echo) {
            ++runtime.pad_warp_ignored;
            return {};
        }
    }
    if (!runtime.pad_poll.on && event.kind == MenuEvent::Kind::move)
        runtime.pointer_from_player = true;
    const std::string before = runtime.oa_screens->screen_id();
    changed = take_menu_input(runtime, event) || changed;
    return settle_menu_event(runtime, before);
}

bool finished(const Runtime& runtime) {
    return runtime.menu->quit() || runtime.dialog == Destination::quit ||
           runtime.dialog == Destination::restart || runtime.dialog == Destination::main_menu ||
           runtime.dialog == Destination::resume || runtime.oa_screens->switching();
}

/// Pauses a solo battle when the window loses focus and the row asks, and
/// plays again when the focus returns. A network game is never paused.
void note_battle_focus(Runtime& runtime, bool focused) {
    if (!runtime.showing_battle || runtime.battle == nullptr || runtime.battle->state == nullptr)
        return;
    auto& state = *runtime.battle->state;
    if (!focused) {
        const bool network = state.hooks.session_kind != nullptr &&
                             state.hooks.session_kind(&state, state.game.mission) == 3;
        const oa::app::AwayFacts facts{
            .pause_chosen =
                state.focus_lost == oa::ui::engine_settings::FocusLost::pause_single_player,
            .match_shown = true,
            .finished = result_shown(state),
            .network = network,
            .replay = state.recorded.has_value() || runtime.battle->viewer.has_value(),
            .scripted = runtime.headless,
        };
        if (oa::app::away_action(facts) == oa::app::AwayAction::pause &&
            (state.game.pause_bit & OA_KINGDOMS_PAUSE_BIT) == 0) {
            state.game.pause_bit =
                static_cast<uint16_t>(state.game.pause_bit | OA_KINGDOMS_PAUSE_BIT);
            state.focus_held = true;
        }
        if (state.window_edge == oa::ui::engine_settings::WindowEdge::capture &&
            runtime.window != nullptr && !runtime.window->full_screen())
            state.swallow_focus_click = true;
        return;
    }
    if (state.focus_held) {
        state.game.pause_bit = static_cast<uint16_t>(state.game.pause_bit & ~OA_KINGDOMS_PAUSE_BIT);
        state.focus_held = false;
    }
}

/// A windowed battlefield in play, with the focus, and no box over it.
bool windowed_battlefield(const Runtime& runtime, const Setup& state) {
    return runtime.showing_battle && runtime.window != nullptr && !runtime.window->full_screen() &&
           runtime.window->input_focus() && !state.pause_menu && !state.aims && !state.exit_menu &&
           !state.watch.question;
}

/// Holds or frees the pointer as Window edge asks, and samples a sticky edge.
void hold_battle_pointer(Runtime& runtime) {
    if (runtime.window == nullptr)
        return;
    if (!runtime.showing_battle || runtime.battle == nullptr || runtime.battle->state == nullptr) {
        runtime.window->hold_pointer(false);
        return;
    }
    auto& state = *runtime.battle->state;
    const bool field = windowed_battlefield(runtime, state);
    const bool sticky = field && state.window_edge == oa::ui::engine_settings::WindowEdge::sticky &&
                        state.edge_stickiness != 0;
    if (sticky) {
        const Window::PointerPlace place = runtime.window->pointer_place();
        if (place.valid) {
            float motion_x = 0.0F;
            float motion_y = 0.0F;
            if (state.sticky_seen) {
                motion_x = place.x - state.sticky_x;
                motion_y = place.y - state.sticky_y;
            }
            state.sticky_seen = true;
            state.sticky_x = place.x;
            state.sticky_y = place.y;
            const float level =
                static_cast<float>(state.edge_stickiness) /
                static_cast<float>(oa::ui::engine_settings::edge_stickiness_per_level);
            const oa::app::StickySample sample{
                .x = place.x,
                .y = place.y,
                .motion_x = motion_x,
                .motion_y = motion_y,
                .time_ms = runtime.now,
                .past_x = place.past_x,
                .past_y = place.past_y,
            };
            (void)oa::app::sticky_edge(
                state.window_sticky,
                sample,
                place.width,
                place.height,
                oa::app::sticky_limits(level)
            );
        }
    } else {
        oa::app::release_sticky_edge(state.window_sticky);
        state.sticky_seen = false;
    }
    const oa::app::WindowEdgeAsk ask{
        .mode = state.window_edge,
        .battlefield = field,
        .waiting_for_click = state.edge_waiting,
        .stickiness = state.edge_stickiness,
        .sticky_holding = state.window_sticky.holding,
    };
    runtime.window->hold_pointer(oa::app::window_edge_grab(ask) != oa::app::EdgeGrab::none);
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
        const std::string active = runtime.oa_screens->screen_id();
        if (runtime.messages.next(runtime.messages.context, active.c_str(), request) &&
            (!show_message(runtime, request) || !draw_pointer(runtime))) {
            runtime.failed = true;
            return false;
        }
    }
    std::vector<MenuEvent> events = std::exchange(runtime.loading_input, {});
    // Start text input before polling the first frame of a new field.
    // A covered field cannot ask for the keyboard.
    if (runtime.window) {
        const bool console_line =
            runtime.showing_battle && runtime.battle && battle_takes_text(*runtime.battle);
        const bool online = runtime.in_war_room && runtime.opponents && !runtime.match &&
                            runtime.opponents->takes_text();
        const bool field =
            console_line || runtime.room_open() || online || local_box_entry(runtime);
        const bool uncovered =
            !runtime.requester && !runtime.options_dialog && !runtime.oa_screens->modal();
        runtime.window->accept_text(runtime.oa_screens->wants_text() || (uncovered && field));
    }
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
    if (runtime.window) {
        const auto wait = runtime.oa_screens->frame_wait_ms();
        if (!runtime.window->pump(wait, events, &runtime.close_requested))
            return false;
    }
    if (std::exchange(runtime.close_requested, false)) {
        if (!runtime.battle || (!runtime.showing_battle && !runtime.paused) ||
            battle_result(*runtime.battle))
            return false;
        if (runtime.oa_screens->screen_id() != OaScreens::close_question) {
            // A key or a click already waiting cannot answer a new question.
            events.clear();
            runtime.cinema.input.clear();
            runtime.oa_screens->ask_close();
        }
    }
    // Before the keys typed on the new layout are taken.
    if (runtime.window && runtime.window->take_keyboard_change())
        runtime.oa_screens->keyboard_changed();
    if (runtime.window) {
        bool focused = false;
        if (runtime.window->take_focus_change(focused))
            note_battle_focus(runtime, focused);
        hold_battle_pointer(runtime);
    }
    follow_window(runtime);
    runtime.photo->settle();
    show_lost_recording(runtime);
    const bool toured = step_tour(runtime);
    const int32_t x = runtime.menu->pointer_x();
    const int32_t y = runtime.menu->pointer_y();
    const bool had_dialog = runtime.behind_dialog.has_value();
    bool changed = !had_dialog && (runtime.match ? runtime.match->advance(runtime.frames_drawn)
                                                 : runtime.oa_screens->update());
    changed = take_online_entry(runtime) || toured || changed;
    if (!had_dialog && !runtime.match)
        advance_brain_lab(runtime);
    // A language pack arrives with no event of the player's.
    take_tour_answer(runtime);
    if (!runtime.match && runtime.searching && runtime.opponents) {
        const std::string address = *std::exchange(runtime.searching, std::nullopt);
        auto& owner = runtime.session;
        auto& screens = *runtime.opponents;
        if (owner.discover) {
            const auto games = owner.discover(owner.context, address);
            // A host nearby answers before a frame is drawn. The original searches
            // for a second and a half whoever answers, under the box that names
            // the address.
            constexpr uint32_t shown_ms = 1500;
            if (runtime.headless || !runtime.lan) {
                screens.discovered(games);
            } else {
                runtime.search_box_until = runtime.now + shown_ms;
                runtime.search_answered = !games.empty();
            }
        } else {
            screens.key(menu_keys::escape);
            screens.refuse("Network discovery is unavailable.");
            runtime.pending.emplace_back(screens.notice());
        }
        if (screens.current() != "searchmessage")
            runtime.pending.emplace_back("Multiplayer screen " + std::string(screens.current()));
        changed = true;
    }
    if (!runtime.match && runtime.opponents) {
        const auto before = runtime.opponents->current();
        if ((before == "searchmessage" || before == "selectgame") && runtime.lan) {
            const bool answered = runtime.lan->poll_search();
            const bool boxed = before == "searchmessage" && runtime.search_box_until;
            runtime.search_answered = boxed && (runtime.search_answered || answered);
            // A press or a key is for the list: the box gives way to it at once.
            // Escape is for the box, which it cancels.
            const bool held =
                boxed && static_cast<int32_t>(runtime.now - *runtime.search_box_until) < 0 &&
                std::ranges::all_of(
                    events,
                    [](const MenuEvent& event) {
                        using Kind = MenuEvent::Kind;
                        return event.kind == Kind::move || event.kind == Kind::release ||
                               event.kind == Kind::key_up ||
                               (event.kind == Kind::key && event.key == menu_keys::escape);
                    }
                );
            if (boxed ? runtime.search_answered && !held : answered) {
                runtime.search_box_until.reset();
                runtime.search_answered = false;
                runtime.opponents->discovered(runtime.lan->games());
                changed = true;
            }
        }
        changed = runtime.opponents->update() || changed;
        if (runtime.opponents->current() != before) {
            if (before == "entertcpipaddress" && runtime.opponents->current() == "searchmessage")
                runtime.searching = runtime.opponents->value();
            runtime.pending.emplace_back(
                "Multiplayer screen " + std::string(runtime.opponents->current())
            );
            if (!runtime.opponents->notice().empty())
                runtime.pending.emplace_back(runtime.opponents->notice());
        }
    }
    report_running_scores(runtime);
    call_hook_or_raise<&WarRoomHooks::pump>(runtime.war_room, runtime.now);
    if (!runtime.match && runtime.options_dialog && !runtime.oa_screens->modal())
        changed = runtime.options_dialog->pulse() || changed;
    if (!runtime.pointer_key_events.empty()) {
        events.insert(
            events.end(), runtime.pointer_key_events.begin(), runtime.pointer_key_events.end()
        );
        runtime.pointer_key_events.clear();
    }
    auto& cinema = runtime.cinema;
    cinema.input.insert(cinema.input.end(), events.begin(), events.end());
    while (!cinema.input.empty()) {
        const MenuEvent event = cinema.input.front();
        cinema.input.pop_front();
        const MenuAftermath after = deliver_menu_event(runtime, event, changed);
        if (after.stop)
            return false;
        if (after.done)
            break;
    }
    const PadMenusStep pad = advance_pad_menus(runtime);
    if (pad.stop)
        return false;
    changed = pad.changed || changed;
    // A script counts frames, so each of its frames is a pulse.
    const uint32_t pulses_due = runtime.window ? runtime.held_pulses.due(runtime.now) : 1;
    if (runtime.chooser)
        changed = runtime.chooser->pulse(pulses_due) || changed;
    if (runtime.story && !runtime.showing_battle) {
        auto& journal = runtime.story->journal;
        uint32_t pulses = pulses_due;
        if (journal.screen != Screen::choice && journal.screen != Screen::information)
            pulses = 0;
        for (; pulses != 0; --pulses) {
            if (!journal.lists.handle(
                    journal.root,
                    journal.choice,
                    journal.rows,
                    campaign::ListPointer::Action::pulse,
                    runtime.menu->pointer_x(),
                    runtime.menu->pointer_y()
                ))
                break;
            bind_adventure(runtime);
            changed = true;
        }
    }
    changed = drive_war_room_launch(runtime) || changed;
    changed = repeat_room_slider(runtime) || changed;
    changed = poll_room(runtime) || changed;
    changed = take_room_chat(runtime) || changed;
    if (!runtime.problem.empty()) {
        runtime.failed = true;
        return false;
    }
    if (runtime.showing_battle) {
        runtime.changed = true;
        return true;
    }
    // A text field advances its blink once per menu frame, even between key presses.
    if (runtime.entering_address() || runtime.room_open() ||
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
    return !finished(runtime);
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
