// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Open Annihilation settings over the game: the overlay it draws, the
// game options it reads and writes, the installed options and key bindings
// dialogs, and their input.

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"

#include "oa/app/shell/graphics_packs.hpp"
#include "oa/kingdoms/ui/frontend/lobby.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

oa::ui::kit::Point overlay_point(const Runtime& runtime, const MenuEvent& event) {
    if (runtime.window && runtime.overlay.dialog_open())
        return {event.window_x, event.window_y};
    return {event.x, event.y};
}

oa::ui::kit::Rect frame_in(oa::ui::kit::Point room, oa::ui::kit::Point picture) noexcept {
    const int width = std::min(room.x, room.y * picture.x / picture.y);
    const int height = width * picture.y / picture.x;
    return {(room.x - width) / 2, (room.y - height) / 2, width, height};
}

void draw_overlay(Runtime& runtime, Frame& frame) {
    const auto& overlay = runtime.overlay;
    // The tour's last step shows the menu's own buttons, and dims the menu
    // around them itself.
    const bool dimmed = overlay.modal() && !overlay.tour_over_menu();
    if (overlay.tour_over_menu())
        overlay.draw_marks(&frame, draw_pixel);
    if (runtime.window && overlay.dialog_open()) {
        if (dimmed)
            dim_frame(frame);
        runtime.window_dialog.shown = true;
        return;
    }
    if (overlay.dialog_open()) {
        const auto size = overlay.viewport();
        if (frame.width() != size.x || frame.height() != size.y) {
            Frame behind(size.x, size.y);
            const auto place = frame_in(size, {frame.width(), frame.height()});
            for (int y = 0; y < place.height; ++y) {
                const auto* row =
                    frame.pixels() + (y * frame.height() / place.height) * frame.stride();
                auto* dest = behind.pixels() + (y + place.y) * behind.stride() + place.x;
                for (int x = 0; x < place.width; ++x)
                    dest[x] = row[x * frame.width() / place.width];
            }
            frame = std::move(behind);
        }
        if (dimmed)
            dim_frame(frame);
    }
    overlay.draw(&frame, draw_pixel);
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
    options.set_flag("RendererOptions", "UseHardwareCursor", chosen.hardware_cursor);
}

void save_game_options(const Runtime& runtime) {
    if (!runtime.preferences_file)
        return;
    auto entries = prefs::load(*runtime.preferences_file);
    for (const auto& [name, value] : runtime.options.preference_entries())
        if (!name.starts_with("open-annihilation.") && name.find('|') == std::string::npos)
            entries[name] = value;
    prefs::save(*runtime.preferences_file, entries);
    share_game_options();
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
    const auto stored = oa::app::shell::current_settings({.units_per_player = unit_limits});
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

} // namespace

namespace runtime_calls {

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

std::vector<oa::ui::engine_settings::GraphicsPackRow> installed_graphics_packs(void* runtime) {
    // The packs the battle's picture binds: those that list Kingdoms, in the
    // demo too (bind_model_replacements).
    const auto& played = *static_cast<const Runtime*>(runtime);
    return oa::app::graphics_pack_rows(played.user_folder, oa::platform::kingdoms().id);
}

std::optional<bool> shown_frame_stats(void* runtime) {
    const auto& stats = static_cast<const Runtime*>(runtime)->frame_stats;
    return stats.settings_read ? std::optional(stats.shown) : std::nullopt;
}

bool take_settings_input(Runtime& runtime, const MenuEvent& event) {
    if (!settings_event(runtime, event))
        return false;
    if (const auto size = runtime.overlay.take_screen_size())
        take_screen_choice(runtime, *size);
    if (const auto* chosen = runtime.overlay.take_game_settings()) {
        // The graphics packs that are off: the picture's binding leaves
        // them out of the next frame and brings back one turned on.
        oa::app::set_graphics_packs_off(chosen->graphics_packs_off);
        // The two rows of the shared apply step that change at once over
        // this game, through the servers its engine services bind. Another
        // renderer may draw from now on.
        apply_render_tier(&runtime, chosen->renderer, chosen->hardware_acceleration);
        set_game_options(runtime.options, *chosen);
        runtime.hardware_cursor = chosen->hardware_cursor;
        apply_stats_settings(runtime.frame_stats, *chosen);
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
            set_language_choice(&runtime, chosen->language);
    }
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
