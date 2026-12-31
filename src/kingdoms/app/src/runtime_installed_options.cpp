// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's own options: what Settings writes of them, the rows the F2
// preview shows, and the installed Options dialog with its input.

#include "runtime_calls.hpp"
#include "runtime_camera.hpp"
#include "window.hpp"

#include "oa/kingdoms/ui/frontend/lobby.hpp"
#include "oa/kingdoms/ui/frontend/profiles.hpp"
#include "oa/kingdoms/ui/screens_campaign.hpp"

namespace oa::kingdoms::app {

namespace runtime_calls {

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

std::map<std::string, std::string>
current_preferences(const Runtime& runtime, const std::filesystem::path& file) {
    auto entries = prefs::load(file);
    for (const auto& [name, value] : runtime.options.preference_entries())
        if (!name.starts_with("open-annihilation.") && name.find('|') == std::string::npos)
            entries[name] = value;
    return entries;
}

void save_game_options(const Runtime& runtime) {
    if (!runtime.preferences_file)
        return;
    // The choice holds until the game ends even where its file cannot be written.
    try {
        prefs::save(
            *runtime.preferences_file, current_preferences(runtime, *runtime.preferences_file)
        );
    } catch (const std::exception& failure) {
        write_problem(
            std::string("open-annihilation: the options were not saved: ") + failure.what()
        );
    }
    share_game_options(runtime.services, overrides_profile_id(runtime));
}

} // namespace runtime_calls

const oa::data::limits::KingdomsLimits*
profile_unit_limits(const oa::data::mod_profile::ModProfile* profile) {
    if (!profile || !profile->kingdoms)
        return nullptr;
    constexpr oa::data::limits::KingdomsLimits original;
    const auto& set = profile->kingdoms->limits;
    const bool changed = set.default_limit != original.default_limit ||
                         set.minimum != original.minimum || set.maximum != original.maximum;
    return changed ? &set : nullptr;
}

UnitRange unit_range(
    const oa::ui::game_switch::GameServices& services,
    const oa::data::mod_profile::ModProfile* profile
) {
    const auto stored = settings::active_settings(services, {.units_per_player = unit_limits});
    const int32_t chosen = ui::frontend::room_unit_ceiling(stored.unit_limit);
    if (const auto* set = profile_unit_limits(profile)) {
        const int32_t least = set->minimum;
        const int32_t most = ui::frontend::room_unit_ceiling(set->maximum);
        return {least, std::clamp(chosen, least, most), set->default_limit};
    }
    return {OA_KINGDOMS_UNIT_MODULUS_MIN, chosen, skirmish_settings().favorite_units};
}

int32_t favorite_units(
    const oa::ui::game_switch::GameServices& services,
    const oa::data::mod_profile::ModProfile* profile,
    const platform::Options& options,
    std::string_view section
) {
    const auto range = unit_range(services, profile);
    return static_cast<int32_t>(options.clamped_dword(
        section,
        "FavoriteUnitsPerPlayer",
        static_cast<uint32_t>(range.least),
        static_cast<uint32_t>(range.most),
        static_cast<uint32_t>(range.start)
    ));
}

namespace {

/// Gives the rows of the Game Settings page.
/// @param match the settings to show
/// @param single whether a mission is played, which has no monarch and start rules
/// @param map the map's name, empty for none
std::vector<options::Row>
settings_page(const KingdomsMatchSettings& match, bool single, const char* map) {
    std::vector<options::Row> rows;
    ui::ingame_menus::settings_rows(
        match,
        single,
        [&] { return map; },
        [](const char* name) { return name; },
        [&](const char* key, const char* value) { rows.push_back({key, value}); }
    );
    return rows;
}

} // namespace

namespace runtime_calls {

std::vector<options::Row> preview_settings(const Runtime& runtime) {
    const auto& profile = runtime.options;
    KingdomsMatchSettings match{};
    match.los_on = profile.flag("GameOptions", "LosOn", true);
    match.mapping_on = profile.flag("GameOptions", "MappingOn", true);
    match.random_start_locations = profile.flag("GameOptions", "RandomStartLocations", false);
    match.monarch_death = profile.flag("GameOptions", "MonarchDeath", true);
    match.unit_modulus =
        favorite_units(runtime.services, runtime.profile.get(), profile, "GameOptions");
    return settings_page(match, runtime.single_player, "");
}

} // namespace runtime_calls

namespace {

/// Returns how far the options dialog stands from its installed place, the
/// middle of the menus' screen. Over a battle it stands in the middle of the
/// battlefield, as the battle's menu does. The game information is not installed
/// in the middle of the menus' screen, so its own window is placed there.
oa::ui::kit::Point options_shift(const Runtime& runtime) {
    if (!runtime.showing_battle || !runtime.frame)
        return {};
    KingdomsWindow placed{};
    placed.width = runtime.screen.width;
    placed.height = runtime.screen.height;
    oa::ui::kit::Point installed{};
    if (runtime.information) {
        const auto shown = runtime.options_dialog->drawing();
        const auto& shell = shown.children.front();
        placed.width = shell.width;
        placed.height = shell.height;
        installed = {shell.x, shell.y};
    }
    ui::frontend::profiles::WindowHooks hooks{};
    hooks.move = [](void*, KingdomsWindow& window, int32_t x, int32_t y) {
        window.left = x;
        window.top = y;
    };
    ui::frontend::profiles::ui_center_in_play_area(
        placed, {runtime.frame->width(), runtime.frame->height()}, hooks
    );
    return {placed.left - installed.x, placed.top - installed.y};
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

void play_menu_sound(Runtime& runtime, const std::string& name) {
    if (runtime.sound)
        runtime.sound->button(name.c_str());
}

std::vector<std::string> open_sounds(const Runtime& runtime) {
    std::vector<std::string> files;
    const auto add = [&](const std::vector<std::string>& more) {
        files.insert(files.end(), more.begin(), more.end());
    };
    // A box straight over a battle keeps the menu the battle was started from out of sight.
    const bool over_battle = runtime.paused && runtime.paused->menu == runtime.menu;
    if (runtime.battle && (runtime.showing_battle || runtime.paused))
        add(battle_sounds(*runtime.battle));
    if (runtime.menu && !runtime.showing_battle && !over_battle)
        add(runtime.menu->open_sounds());
    if (runtime.chooser)
        add(sounds_named(runtime.chooser->panel()));
    return files;
}

std::function<void(const std::string& file, bool closing)> box_sound(Runtime& runtime) {
    return [&runtime, beneath = open_sounds(runtime)](const std::string& file, bool closing) {
        if (!closing || outlasts_box(beneath, file))
            play_menu_sound(runtime, file);
    };
}

void show_options(Runtime& runtime, std::unique_ptr<options::Screen> screen) {
    // The menu goes on being drawn behind the dialog.
    if (!runtime.showing_battle && runtime.menu)
        runtime.menu->cover();
    screen->on_sound(box_sound(runtime));
    runtime.options_dialog = std::move(screen);
}

void open_installed_options(Runtime& runtime) {
    auto screen =
        std::make_unique<options::Screen>(*runtime.store, runtime.options, offered_sizes(runtime));
    if (runtime.showing_battle && runtime.battle)
        screen->follow_speed(
            battle_speed(*runtime.battle),
            [battle = runtime.battle.get()](int32_t from, int32_t to) {
                return tell_battle_speed(*battle, from, to);
            }
        );
    show_options(runtime, std::move(screen));
    runtime.pending.push_back("Options page " + std::string(runtime.options_dialog->page()));
}

void open_battle_information(Runtime& runtime) {
    const auto shown = battle_information(*runtime.battle);
    std::string text;
    if (runtime.story)
        text = runtime.story->orders;
    else if (shown.briefed)
        text = campaign::read_briefing(*runtime.store, ui::language::map_text_file(shown.map));
    runtime.information = true;
    show_options(
        runtime,
        std::make_unique<options::Screen>(
            *runtime.store,
            settings_page(
                shown.settings,
                runtime.story != nullptr,
                setup::packed_map_name(shown.map).value_or(shown.map).c_str()
            ),
            runtime.options.language(),
            std::move(text),
            runtime.pictures.modern_fonts()
        )
    );
    cover_battle(*runtime.battle, true);
    runtime.pending.push_back(
        "Game information page " + std::string(runtime.options_dialog->page()) + " of " + shown.map
    );
}

bool take_options_dialog(Runtime& runtime, const MenuEvent& event) {
    using Button = oa::app::automation::PadButton;
    auto& screen = *runtime.options_dialog;
    const auto before = screen.page();
    const auto own_speed = options::battle_interface(runtime.options).game_speed;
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
    else if (key && runtime.information)
        screen.key(setup_key(event.key));
    else if (key && (event.key == menu_keys::right || event.key == menu_keys::up))
        screen.arrow(true);
    else if (key && (event.key == menu_keys::left || event.key == menu_keys::down))
        screen.arrow(false);
    else if (key)
        screen.key(event.key);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::b))
        screen.finish(true);
    else if (pad && !event.released && event.key == static_cast<int32_t>(Button::a))
        screen.finish(false);
    if (screen.closed()) {
        if (screen.accepted()) {
            if (const auto speed = screen.followed_speed(); speed && runtime.battle) {
                // Another player may have changed the speed while the options were open. It
                // stays as it is when this player did not.
                if (screen.changed_speed())
                    set_battle_speed(*runtime.battle, *speed);
                // Over a recording the slider is for the recording alone. The recording's own
                // menu opens the options without it, and there the slider is the player's.
                const bool recording = watched_place(*runtime.battle).has_value();
                runtime.options.set_dword(
                    "InterfaceOptions",
                    "GameSpeed",
                    static_cast<uint32_t>(recording ? own_speed : battle_speed(*runtime.battle))
                );
            }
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
                set_battle_interface(*runtime.battle, options::battle_interface(runtime.options));
                set_battle_visuals(*runtime.battle, options::battle_visuals(runtime.options));
            }
        }
        if (runtime.information) {
            if (runtime.showing_battle && runtime.battle)
                cover_battle(*runtime.battle, false);
            runtime.pending.emplace_back("Game information closed");
            leave_battle_menu(runtime);
        } else
            runtime.pending.emplace_back(screen.accepted() ? "Options saved" : "Options cancelled");
        runtime.information = false;
        const bool uncovers = !runtime.showing_battle && runtime.menu;
        const bool on_box =
            uncovers && screen.covers(runtime.menu->pointer_x(), runtime.menu->pointer_y());
        runtime.options_dialog.reset();
        if (uncovers)
            runtime.menu->uncover(runtime.menu->pointer_x(), runtime.menu->pointer_y(), on_box);
    } else if (before != screen.page())
        runtime.pending.push_back("Options page " + std::string(screen.page()));
    return true;
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
