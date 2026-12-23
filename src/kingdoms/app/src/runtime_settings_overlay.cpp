// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Open Annihilation settings over the game: the overlay and the
// chooser it draws, the game options it reads and writes, the installed
// options and key bindings dialogs, and their input.

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"

#include "oa/kingdoms/ui/frontend/lobby.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

oa::ui::kit::Point overlay_point(const Runtime& runtime, const MenuEvent& event) {
    if (runtime.window && runtime.overlay.dialog_open())
        return {event.window_x, event.window_y};
    return {event.x, event.y};
}

void draw_overlay(Runtime& runtime, Frame& frame) {
    const auto& overlay = runtime.overlay;
    if (runtime.window && overlay.dialog_open()) {
        if (overlay.modal())
            dim_frame(frame);
        runtime.window_dialog.shown = true;
        return;
    }
    if (overlay.dialog_open()) {
        const auto size = overlay.viewport();
        if (frame.width() != size.x || frame.height() != size.y) {
            Frame behind(size.x, size.y);
            const int width = std::min(size.x, size.y * frame.width() / frame.height());
            const int height = width * frame.height() / frame.width();
            const int left = (size.x - width) / 2;
            const int top = (size.y - height) / 2;
            for (int y = 0; y < height; ++y) {
                const auto* row = frame.pixels() + (y * frame.height() / height) * frame.stride();
                auto* dest = behind.pixels() + (y + top) * behind.stride() + left;
                for (int x = 0; x < width; ++x)
                    dest[x] = row[x * frame.width() / width];
            }
            frame = std::move(behind);
        }
        if (overlay.modal())
            dim_frame(frame);
    }
    overlay.draw(&frame, draw_pixel);
}

bool draw_chooser(Runtime& runtime, Frame& frame) {
    if (runtime.chooser) {
        auto panel = runtime.chooser->panel();
        auto error = draw_panel(*runtime.store, panel, frame, runtime.pictures);
        if (!error.empty()) {
            fail(runtime, std::move(error));
            return false;
        }
        auto radar = runtime.chooser->radar();
        const auto stride = runtime.chooser->radar_width();
        for (const auto& item : panel.children) {
            const bool map = item.name.text == "RadarView" && !radar.empty();
            if (!map && !(item.name.text == "FileName" && item.active))
                continue;
            for (int y = 0; y < item.height; ++y) {
                for (int x = 0; x < item.width; ++x) {
                    const int px = x + item.x, py = y + item.y;
                    if (px < 0 || px >= frame.width() || py < 0 || py >= frame.height())
                        continue;
                    auto& dest =
                        frame.pixels()[static_cast<std::ptrdiff_t>(py) * frame.stride() + px];
                    if (map) {
                        const auto pitch = static_cast<size_t>(stride);
                        const auto row = static_cast<size_t>(y) * (radar.size() / pitch) /
                                         static_cast<size_t>(item.height);
                        dest = radar
                            [row * pitch +
                             static_cast<size_t>(x) * pitch / static_cast<size_t>(item.width)];
                    } else {
                        const auto colour = present::palette::pack_opaque(190, 175, 90);
                        dest = static_cast<uint16_t>(
                            ((dest >> 1) & 0x3def) + ((colour >> 1) & 0x3def)
                        );
                    }
                }
            }
        }
        auto controls =
            draw_controls(*runtime.store, panel, frame, runtime.pictures, runtime.version);
        if (!controls.problem.empty()) {
            fail(runtime, std::move(controls.problem));
            return false;
        }
    }
    return true;
}

void set_game_options(
    platform::Options& options, const oa::ui::engine_settings::EngineSettings& chosen
) {
    // Controls has one effects slider. Leave a disabled profile's stored level alone
    // until the player raises that slider.
    const bool enabled = options.flag("SoundOptions", "SoundMode", true);
    if (enabled || chosen.effects_volume) {
        options.set_dword("SoundOptions", "SoundVolume", chosen.effects_volume);
        if (!enabled)
            options.set_flag("SoundOptions", "SoundMode", true);
    }
    options.set_dword("MusicOptions", "MusicVolume", chosen.music_volume);
    options.set_flag("MusicOptions", "MusicOn", chosen.music_enabled);
    options.set_flag("SoundOptions", "SpeechFXOn", chosen.unit_speech);
    options.set_flag("InterfaceOptions", "UseLeftClickIface", chosen.left_click_orders);
}

void save_game_options(const Runtime& runtime) {
    if (!runtime.preferences_file)
        return;
    auto entries = prefs::load(*runtime.preferences_file);
    for (const auto& [name, value] : runtime.options.preference_entries())
        if (!name.starts_with("open-annihilation.") && name.find('|') == std::string::npos)
            entries[name] = value;
    prefs::save(*runtime.preferences_file, entries);
}

} // namespace runtime_calls

namespace {

/// Gives the overlay first use of its navigation keys, pad buttons and taps.
bool settings_event(Runtime& runtime, const MenuEvent& event) {
    auto& overlay = runtime.overlay;
    auto& keyboard = runtime.keyboard;
    const auto at = overlay_point(runtime, event);
    using Button = oa::app::automation::PadButton;
    using settings::Key;
    using settings::PadButton;
    if (event.kind == MenuEvent::Kind::release)
        return overlay.release(at.x, at.y);
    if (event.kind == MenuEvent::Kind::press)
        return overlay.touch(at.x, at.y);
    if (event.kind == MenuEvent::Kind::pad) {
        // A release is not a second press. The battle overlay reads it itself.
        if (event.released)
            return false;
        switch (static_cast<Button>(event.key)) {
        case Button::a:
            return overlay.pad(PadButton::accept);
        case Button::b:
            return overlay.pad(PadButton::cancel);
        case Button::up:
            return overlay.pad(PadButton::up);
        case Button::down:
            return overlay.pad(PadButton::down);
        case Button::lb:
        case Button::left:
            return overlay.pad(PadButton::left);
        case Button::rb:
        case Button::right:
            return overlay.pad(PadButton::right);
        default:
            return false;
        }
    }
    if (event.kind == MenuEvent::Kind::key) {
        switch (event.key) {
        case menu_keys::settings:
            return event.settings_shortcut && overlay.open_settings();
        case menu_keys::left:
            return overlay.key(Key::left);
        case menu_keys::right:
            return overlay.key(Key::right);
        case menu_keys::up:
            return overlay.key(Key::up);
        case menu_keys::down:
            return overlay.key(Key::down);
        case menu_keys::tab: {
            constexpr int32_t shift_key = ui::gui::toolkit_rules::keys().shift;
            return overlay.key(keyboard.held(shift_key) ? Key::back_tab : Key::tab);
        }
        case menu_keys::page_up:
            return overlay.key(Key::page_up);
        case menu_keys::page_down:
            return overlay.key(Key::page_down);
        case menu_keys::home:
            return overlay.key(Key::home);
        case menu_keys::end:
            return overlay.key(Key::end);
        case menu_keys::escape:
            return overlay.key(Key::escape);
        case menu_keys::enter:
            return overlay.key(Key::enter);
        case ' ':
            return overlay.key(Key::space);
        default:
            return false;
        }
    }
    return false;
}

} // namespace

int32_t settings_unit_ceiling() {
    const auto stored = oa::ui::settings::current_settings({.units_per_player = unit_limits});
    return ui::frontend::room_unit_ceiling(stored.unit_limit);
}

int32_t favorite_units(const platform::Options& options, std::string_view section) {
    return static_cast<int32_t>(options.clamped_dword(
        section,
        "FavoriteUnitsPerPlayer",
        OA_KINGDOMS_UNIT_MODULUS_MIN,
        static_cast<uint32_t>(settings_unit_ceiling()),
        static_cast<uint32_t>(skirmish_settings().favorite_units)
    ));
}

namespace runtime_calls {

std::vector<options::Row> preview_settings(const Runtime& runtime) {
    const auto& profile = runtime.options;
    KingdomsMatchSettings match{};
    match.los_on = profile.flag("GameOptions", "LosOn", true);
    match.mapping_on = profile.flag("GameOptions", "MappingOn", true);
    match.random_start_locations = profile.flag("GameOptions", "RandomStartLocations", false);
    match.monarch_death = profile.flag("GameOptions", "MonarchDeath", true);
    match.unit_modulus = favorite_units(profile, "GameOptions");
    std::vector<options::Row> rows;
    ui::ingame_menus::settings_rows(
        match,
        runtime.single_player,
        [] { return ""; },
        [](const char* name) { return name; },
        [&](const char* key, const char* value) { rows.push_back({key, value}); }
    );
    return rows;
}

} // namespace runtime_calls

namespace {

/// Returns how far the options dialog stands from its installed place. Over
/// a battle larger than the menus it moves with the middle of the picture.
oa::ui::kit::Point options_shift(const Runtime& runtime) {
    if (!runtime.showing_battle || !runtime.frame)
        return {};
    return {
        std::max(0, (runtime.frame->width() - runtime.screen.width) / 2),
        std::max(0, (runtime.frame->height() - runtime.screen.height) / 2)
    };
}

/// Dismiss the chooser while retaining the underlying battle hold.
void finish_chooser(Runtime& runtime) {
    const auto action = runtime.chooser->action();
    if (action == Chooser::Action::none)
        return;
    const auto& message = runtime.chooser->notice();
    if (!message.empty()) {
        if (runtime.story && !runtime.battle) {
            runtime.story->show_notice(message);
            runtime.pending.push_back(runtime.story->notice);
        } else
            runtime.pending.push_back(message);
    }
    runtime.chooser.reset();
    runtime.dragging = false;
    if (action == Chooser::Action::corrupt && !runtime.battle && !runtime.story &&
        !runtime.skirmish)
        close_panel(runtime);
}

} // namespace

namespace runtime_calls {

bool chooser_event(Runtime& runtime, const MenuEvent& event) {
    ui::gui::WindowMessage message{};
    if (!chooser_message(event, runtime.dragging, message))
        return false;
    if (!runtime.battle && event.kind == MenuEvent::Kind::move)
        (void)runtime.menu->handle(event);
    runtime.chooser->input(message);
    // Load replaces the battle that received the last mouse motion.
    if (runtime.chooser->action() == Chooser::Action::load && runtime.showing_battle &&
        runtime.battle)
        track_menu_pointer(*runtime.battle, runtime.battle_x, runtime.battle_y, event.focused);
    finish_chooser(runtime);
    return true;
}

void open_chooser(Runtime& runtime, std::string_view button) {
    SaveSession session;
    if (runtime.saves) {
        session = *runtime.saves;
        session.mode = runtime.pause_mode;
    } else {
        const auto& game = oa::platform::kingdoms();
        // The demo counts its saves in its own folder (demo.cpp), so `--user-folder` moves only
        // the full game's.
        session.folder = runtime.demo
                             ? oa::platform::preferences::default_user_folder() /
                                   game.demo_bundle_id / oa::platform::application().saves_folder
                             : player_saves_folder(runtime, game.id);
        session.mode = runtime.pause_mode;
        if (runtime.in_room) {
            runtime.pending.emplace_back("This battle has no handler for " + std::string(button));
            return;
        }
        if (runtime.story) {
            session.mode = SaveMode::campaign;
            session.player = runtime.story->journal.player();
            session.chapter = [&runtime](std::string_view book, std::string_view mission) {
                return runtime.story->find_chapter(*runtime.store, book, mission).has_value();
            };
            if (session.player.empty() || session.player.front() == '.' ||
                session.player.find_first_of("/\\:") != std::string::npos) {
                runtime.pending.emplace_back("Invalid saved game profile name.");
                return;
            }
            session.folder /= oa::platform::path_from_utf8(session.player);
        } else if (runtime.battle) {
            session.mode = SaveMode::skirmish;
        }
        session.accept = [&runtime](const SaveRequest& request) {
            const auto path = oa::platform::path_to_utf8(request.path);
            if (request.loading && !resume_file_readable(path.c_str())) {
                runtime.pending.emplace_back("SAVED_GAME_CURRUPT");
                return;
            }
            if (runtime.story) {
                if (request.loading) {
                    (void)start_chapter(runtime, path.c_str());
                    return;
                }
                if (runtime.battle && save_chapter(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved chapter to " + path);
                else
                    runtime.pending.emplace_back("Could not save chapter to " + path);
                return;
            }
            if (!request.loading && runtime.battle) {
                if (save_match(*runtime.battle, path.c_str()))
                    runtime.pending.emplace_back("Saved battle to " + path);
                else
                    runtime.pending.emplace_back("Could not save battle to " + path);
                return;
            }
            if (request.loading) {
                if (runtime.showing_battle && !return_from_battle(runtime))
                    return;
                if (!resume_skirmish(runtime, path.c_str()))
                    runtime.pending.emplace_back("Choose a saved skirmish.");
                return;
            }
            const char* mode = request.mode == SaveMode::campaign      ? "campaign"
                               : request.mode == SaveMode::multiplayer ? "multiplayer"
                                                                       : "skirmish";
            runtime.pending.emplace_back(std::string("OA save ") + mode + " " + path);
            runtime.pending.emplace_back("The preview has no battle to save or resume.");
        };
    }
    // The returned room and a fresh skirmish setup load skirmish saves, even
    // when the caller supplied a session for another kind of battle.
    if (runtime.in_setup && !runtime.battle)
        session.mode = SaveMode::skirmish;
    runtime.chooser = std::make_unique<Chooser>(*runtime.store, std::move(session), button);
    if (runtime.chooser->action() == Chooser::Action::none)
        runtime.pending.emplace_back(
            button == "LoadGame" ? "OA screen loadgame" : "OA screen savegame"
        );
    finish_chooser(runtime);
}

bool has_installed_options(const Runtime& runtime) {
    return runtime.store->read_if_present("guis/options.gui").has_value();
}

formats::gui::Widget shown_options(const Runtime& runtime) {
    auto shown = runtime.options_dialog->drawing();
    const auto [dx, dy] = options_shift(runtime);
    for (auto& control : shown.children) {
        control.x += dx;
        control.y += dy;
    }
    return shown;
}

bool draw_options(Runtime& runtime, Frame& frame) {
    dim_frame(frame);
    auto controls = draw_controls(*runtime.store, shown_options(runtime), frame, runtime.pictures);
    if (!controls.problem.empty())
        fail(runtime, std::move(controls.problem));
    return controls.problem.empty() && runtime.problem.empty();
}

void open_installed_options(Runtime& runtime) {
    runtime.options_dialog = std::make_unique<options::Screen>(
        *runtime.store, runtime.options, offered_sizes(runtime), runtime.custom_keys
    );
    runtime.pending.push_back("Options page " + std::string(runtime.options_dialog->page()));
}

void open_key_bindings(Runtime& runtime) {
    runtime.options_dialog = std::make_unique<options::Screen>(
        *runtime.store, runtime.custom_keys, runtime.options.language()
    );
    runtime.pending.push_back("Options page " + std::string(runtime.options_dialog->page()));
    if (auto note = runtime.options_dialog->take_note(); !note.empty())
        runtime.pending.push_back(std::move(note));
}

bool take_options_dialog(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    auto& screen = *runtime.options_dialog;
    const auto before = screen.page();
    const bool key = event.kind == MenuEvent::Kind::key;
    const bool pad = event.kind == MenuEvent::Kind::pad;
    // A battle keeps its own pointer and may have no menu under it.
    if (!runtime.showing_battle &&
        (event.kind == MenuEvent::Kind::move || event.kind == MenuEvent::Kind::press ||
         event.kind == MenuEvent::Kind::release))
        runtime.menu->point(event.x, event.y);
    const auto [dx, dy] = options_shift(runtime);
    const int x = event.x - dx;
    const int y = event.y - dy;
    if (event.kind == MenuEvent::Kind::move)
        screen.move(x, y);
    else if (event.kind == MenuEvent::Kind::press)
        screen.press(x, y);
    else if (event.kind == MenuEvent::Kind::release)
        screen.release(x, y);
    else if (key && (event.key == menu_keys::right || event.key == menu_keys::up))
        screen.arrow(true);
    else if (key && (event.key == menu_keys::left || event.key == menu_keys::down))
        screen.arrow(false);
    else if (key)
        screen.key(event.key, event.shift, event.primary, event.system);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::b))
        screen.finish(true);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::a))
        screen.finish(false);
    if (auto note = screen.take_note(); !note.empty())
        runtime.pending.push_back(std::move(note));
    if (screen.closed()) {
        // A file written while this store was already built is invisible until
        // the loose listings are dropped. The keys folder was a root from the start.
        if (screen.wrote_keys() && runtime.store)
            runtime.store->mark_loose_shadows();
        if (screen.accepted()) {
            save_game_options(runtime);
            if (const auto size = screen.chosen_size())
                take_screen_choice(
                    runtime,
                    {static_cast<uint16_t>(size->width), static_cast<uint16_t>(size->height)}
                );
            runtime.hardware_cursor = screen.hardware_cursor();
            // Play and Restart read the saved sound settings from this session,
            // and a battle under the dialog plays on with what it chose.
            if ((runtime.skirmish || runtime.battle) && runtime.sound)
                runtime.sound->apply(runtime.options);
            if (runtime.battle) {
                set_battle_order_button(
                    *runtime.battle,
                    runtime.options.flag("InterfaceOptions", "UseLeftClickIface", true)
                );
                set_battle_visuals(*runtime.battle, options::battle_visuals(runtime.options));
            }
        }
        if (runtime.information)
            runtime.pending.emplace_back("Game information closed");
        else
            runtime.pending.emplace_back(screen.accepted() ? "Options saved" : "Options cancelled");
        runtime.information = false;
        runtime.options_dialog.reset();
    } else if (before != screen.page())
        runtime.pending.push_back("Options page " + std::string(screen.page()));
    return true;
}

bool take_settings_input(Runtime& runtime, const MenuEvent& event) {
    if (!settings_event(runtime, event))
        return false;
    if (const auto size = runtime.overlay.take_screen_size())
        take_screen_choice(runtime, *size);
    if (const auto* chosen = runtime.overlay.take_game_settings()) {
        // Another renderer may draw from now on.
        if (runtime.window)
            runtime.window->forget_drawn();
        set_game_options(runtime.options, *chosen);
        runtime.sound->apply(runtime.options);
        if (runtime.battle) {
            set_battle_order_button(*runtime.battle, chosen->left_click_orders);
            auto camera = read_camera_choices(runtime.preferences_file, runtime.user_folder);
            camera.settings = *chosen;
            set_battle_camera(*runtime.battle, camera);
        }
        runtime.touch_left = chosen->touch_left_handed;
        runtime.pad_left = chosen->pad_left_handed;
        if (runtime.overlay.take_language_change())
            change_interface_language(runtime, chosen->language);
    }
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
