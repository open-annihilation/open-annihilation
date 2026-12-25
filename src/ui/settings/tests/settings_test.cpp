// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game switch's screens: 44-point targets, keys, a pad and a touch, the
// tones, and a translation for every label in each language the game ships.
#include "oa/ui/settings/settings.hpp"
#include "oa/ui/settings/pages.hpp"
#include "oa/ui/settings/profile.hpp"

#include "oa/app/shell/settings_store.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_picker/shared_input.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/mini_window.hpp"
#include "oa/ui/kit/rows.hpp"
#include "oa/ui/kit/theme.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

using oa::ui::game_switch::Action;
using oa::ui::game_switch::GameShown;
using oa::ui::game_switch::OpenRequest;
using oa::ui::game_switch::Screen;
using Key = oa::ui::kit::Key;
namespace shared = oa::ui::game_picker::shared;

/// The menu's buttons on a gamepad.
enum class PadButton : uint8_t { up, down, left, right, accept, cancel };

std::string read_file(const char* path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

bool translated(const std::string& text, const char* key) {
    const std::string header = std::string("[") + key + "]";
    const auto at = text.find(header);
    if (at == std::string::npos)
        return false;
    const auto next = text.find("\n[", at + header.size());
    const auto body = text.substr(at, next == std::string::npos ? std::string::npos : next - at);
    for (const char* lang : {"de=", "fr=", "es=", "it="}) {
        const auto pos = body.find(lang);
        if (pos == std::string::npos)
            return false;
        const auto end = body.find(';', pos + std::strlen(lang));
        if (end == std::string::npos || end == pos + std::strlen(lang))
            return false;
    }
    return true;
}

void require_key(const std::string& text, const char* key) {
    if (key == nullptr)
        return;
    OA_CHECK(translated(text, key));
}

void require_screen(const std::string& text, const Screen& screen) {
    OA_CHECK(shared::controls_fit(screen, oa::ui::game_switch::minimum_target));
    OA_CHECK(oa::ui::kit::active_tone_set() == screen.tone);
    require_key(text, screen.title);
    require_key(text, screen.locked);
    require_key(text, screen.exit_caption);

    for (int index = 0; index < screen.control_count; ++index) {
        const auto& control = screen.controls[index];
        OA_CHECK(control.width >= oa::ui::game_switch::minimum_target);
        OA_CHECK(control.height >= oa::ui::game_switch::minimum_target);
        require_key(text, control.label_key);
        if (control.drawn_width > 0) {
            OA_CHECK(control.drawn_width == 48 || control.drawn_width == 32);
            OA_CHECK(control.drawn_height == control.drawn_width);
        }
    }
}

const oa::ui::game_switch::Control* find_control(const Screen& screen, const char* id) {
    for (int index = 0; index < screen.control_count; ++index)
        if (std::strcmp(screen.controls[index].id, id) == 0)
            return &screen.controls[index];
    return nullptr;
}

void require_at(const Screen& screen, const char* id, int x, int y, int width, int height) {
    const auto* control = find_control(screen, id);
    OA_CHECK(control != nullptr);
    if (control == nullptr)
        return;
    OA_CHECK(control->x == x);
    OA_CHECK(control->y == y);
    OA_CHECK(control->width == width);
    OA_CHECK(control->height == height);
}

void test_choice(const std::string& text) {
    oa::ui::kit::set_active_tone_set(oa::ui::kit::ToneSet::neutral);
    const oa::ui::kit::Colour neutral_ink = oa::ui::kit::colour::text;
    const auto menu = oa::ui::game_switch::open_menu("mainmenu");
    require_screen(text, menu);
    OA_CHECK(menu.tone == oa::ui::kit::ToneSet::kingdoms);
    OA_CHECK(!(neutral_ink == oa::ui::kit::colour::text));
}

void test_menus(const std::string& text) {
    const Screen menu = oa::ui::game_switch::open_menu("mainmenu");
    require_screen(text, menu);
    OA_CHECK(std::strcmp(menu.exit_caption, "Exit to the system") == 0);
    // The Library and Settings are the menu's only two.
    OA_CHECK(menu.control_count == 2);
    require_at(menu, "library", 520, 12, 48, 48);
    require_at(menu, "settings", 580, 12, 48, 48);
    for (const auto& control : menu.controls)
        OA_CHECK(control.drawn_width == 48 && control.drawn_height == 48);
    const Screen other = oa::ui::game_switch::open_menu("mainmenu1");
    require_screen(text, other);
    OA_CHECK(other.control_count == 2);
    OA_CHECK(oa::ui::game_switch::open_menu("selectgame").control_count == 0);

    const Screen f2 = oa::ui::game_switch::open_menu("f2menusingleplayer");
    require_screen(text, f2);
    const auto* f2_settings = find_control(f2, "settings");
    OA_CHECK(f2_settings != nullptr && f2_settings->drawn_width == 48);
    require_at(f2, "settings", 70, 188, 48, 48);
    // Nothing is left beside Resume.
    OA_CHECK(f2.control_count == 1);
    require_screen(text, oa::ui::game_switch::open_menu("f2menuskirmish"));
    require_screen(text, oa::ui::game_switch::open_menu("f2menumultiplayer"));
    require_screen(text, oa::ui::game_switch::open_menu("oa_f2menu_replay"));
}

void test_targets() {
    for (const char* menu :
         {"f2menusingleplayer", "f2menuskirmish", "f2menumultiplayer", "oa_f2menu_replay"}) {
        const Screen f2 = oa::ui::game_switch::open_menu(menu);
        const auto* settings_button = find_control(f2, "settings");
        OA_CHECK(settings_button != nullptr);
        if (settings_button != nullptr) {
            OA_CHECK(settings_button->x == 70);
            OA_CHECK(settings_button->y == 188);
            OA_CHECK(settings_button->drawn_width == 48);
            OA_CHECK(settings_button->width == 48);
            OA_CHECK(settings_button->height == 48);
        }
    }

    Screen keys = oa::ui::game_switch::open_menu("mainmenu");
    OA_CHECK(keys.control_count == 2);
    OA_CHECK(shared::press_key(keys, Key::right) == Action::none);
    OA_CHECK(keys.focus == 1);
    OA_CHECK(shared::press_key(keys, Key::left) == Action::none);
    OA_CHECK(keys.focus == 0);
    OA_CHECK(shared::press_key(keys, Key::up) == Action::none);
    OA_CHECK(keys.focus == 1);
    OA_CHECK(shared::press_key(keys, Key::enter) == Action::open_settings);
    OA_CHECK(shared::press_key(keys, Key::escape) == Action::cancel);
    keys.focus = keys.control_count;
    OA_CHECK(shared::press_key(keys, Key::enter) == Action::none);

    Screen fit;
    fit.control_count = 1;
    fit.controls[0].width = 43;
    fit.controls[0].height = 44;
    OA_CHECK(!shared::controls_fit(fit, oa::ui::game_switch::minimum_target));
    fit.controls[0].width = 44;
    fit.controls[0].height = 43;
    OA_CHECK(!shared::controls_fit(fit, oa::ui::game_switch::minimum_target));
    fit.controls[0].height = 44;
    OA_CHECK(shared::controls_fit(fit, oa::ui::game_switch::minimum_target));

    Screen empty;
    OA_CHECK(empty.control_count == 0);
    OA_CHECK(shared::press_key(empty, Key::up) == Action::none);
    OA_CHECK(empty.focus == 0);
    OA_CHECK(empty.controls.size() == 2);
    empty.focus = -1;
    OA_CHECK(shared::press_pad(empty, PadButton::right) == Action::none);
    OA_CHECK(empty.focus == -1);

    Screen pad_step = oa::ui::game_switch::open_menu("mainmenu");
    pad_step.focus = 1;
    OA_CHECK(shared::press_pad(pad_step, PadButton::up) == Action::none);
    OA_CHECK(pad_step.focus == 0);
    OA_CHECK(shared::press_pad(pad_step, PadButton::cancel) == Action::cancel);
}

void test_refusals() {
    using namespace oa::ui::game_switch;
    using namespace oa::ui::settings;
    OpenRequest menu{.during_match = true, .command_line_chose = true};
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::during_match);
    menu.during_match = false;
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::command_line);
    menu.command_line_chose = false;
    OA_CHECK(menu.may_switch(GameShown::totala) == SwitchRefusal::already_there);
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::missing_install);
    menu.both_installed = true;
    OA_CHECK(menu.may_switch(GameShown::kingdoms) == SwitchRefusal::none);
}

/// A profile of an earlier version, which kept Kingdoms' settings apart, is
/// read by both games after one start.
void test_old_settings_move_once() {
    namespace engine = oa::ui::engine_settings;
    namespace stored = engine::key;
    using oa::platform::preferences::Values;
    const auto name = [](std::string_view key) { return std::string(key); };
    const Values old{
        {"kingdoms.controls.escape", "1"},
        {"kingdoms.graphics.density", "0"},
        {"kingdoms.graphics.frame", "0"},
        {"kingdoms.graphics.frames", "75"},
        {"kingdoms.graphics.scaling", "whole"},
        {"kingdoms.graphics.screen", "desktop"},
        {"kingdoms.graphics.sync", "1"},
        {"kingdoms.mods.row", "none"},
        {"open-annihilation.kingdoms.mod-directory", "/mods/lion"},
        {"open-annihilation.kingdoms.settings.keys.show-on-buttons", "1"},
        {"open-annihilation.kingdoms.settings.renderer", "hardware-2d"},
        {"open-annihilation.kingdoms.settings.touch-left-handed", "1"},
        {"open-annihilation.kingdoms.settings.unit-limit", "500"},
        {"open-annihilation.mod-directory", "/mods/arm"},
        {"open-annihilation.unit-limit", "1000"},
        {"untouched", "kept"},
    };
    Values profile = old;
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(profile));
    const Values moved{
        {name(stored::escape_opens_menu), "1"},
        {name(stored::native_density), "0"},
        {name(stored::window_frame), "hidden-in-play"},
        {name(stored::max_frame_rate), "75"},
        {name(stored::menu_scaling), "whole-steps"},
        {name(stored::screen_size), "desktop"},
        {name(stored::vertical_sync), "1"},
        {"open-annihilation.kingdoms.mod-directory", "/mods/lion"},
        {name(stored::keys_show_on_buttons), "1"},
        {name(stored::renderer), "hardware-2d"},
        {name(stored::touch_left_handed), "1"},
        {name(stored::mod_directory), "/mods/arm"},
        {name(stored::unit_limit), "1000"},
        {"untouched", "kept"},
    };
    OA_CHECK(profile == moved);
    // The other scalings have the same word under both keys.
    Values unfiltered{{"kingdoms.graphics.scaling", "unfiltered"}};
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(unfiltered));
    OA_CHECK((unfiltered == Values{{name(stored::menu_scaling), "unfiltered"}}));
    // The second start has nothing to do.
    OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(profile));
    OA_CHECK(profile == moved);

    // Both games read the same values, the unit limit among them.
    const auto kingdoms = oa::ui::settings::read_kingdoms_settings(profile, {}).current;
    const auto totala = engine::read_settings(profile, {}, false);
    for (const auto& settings : {kingdoms, totala}) {
        OA_CHECK(settings.escape_opens_menu && settings.vertical_sync);
        OA_CHECK(!settings.native_density && settings.touch_left_handed);
        OA_CHECK(settings.max_frame_rate == 75);
        OA_CHECK(settings.menu_scaling == engine::MenuScaling::whole_steps);
        OA_CHECK(settings.renderer == totala.renderer);
    }
    OA_CHECK(kingdoms.unit_limit == 1000 && totala.unit_limit == 1000);

    // The limit Kingdoms kept for itself becomes the shared one only while there is none.
    Values own{{"open-annihilation.kingdoms.unit-limit", "700"}};
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(own));
    OA_CHECK((own == Values{{name(stored::unit_limit), "700"}}));
    OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(own));
    Values both{
        {name(stored::unit_limit), "300"}, {"open-annihilation.kingdoms.unit-limit", "700"}
    };
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(both));
    OA_CHECK((both == Values{{name(stored::unit_limit), "300"}}));

    // A choice the games already share stays. The renderer is one choice
    // stored under either of two keys.
    Values shared{
        {name(stored::hardware_acceleration), "0"},
        {name(stored::vertical_sync), "0"},
        {"kingdoms.graphics.screen", "window"},
        {"kingdoms.graphics.sync", "1"},
        {"open-annihilation.kingdoms.settings.renderer", "full-3d"},
        {"open-annihilation.kingdoms.settings.touch-left-handed", "1"},
    };
    OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(shared));
    OA_CHECK(
        (shared == Values{
                       {name(stored::hardware_acceleration), "0"},
                       {name(stored::touch_left_handed), "1"},
                       {name(stored::vertical_sync), "0"},
                   })
    );
}

/// What Kingdoms writes is what Total Annihilation reads, the unit limit
/// among it, and each keeps its own search limit.
void test_kingdoms_writes_the_shared_keys() {
    namespace engine = oa::ui::engine_settings;
    using oa::platform::preferences::Values;
    Values profile{
        {std::string(engine::key::mod_directory), "/mods/arm"},
        {std::string(engine::key::picked_mod_directory), "/mods/core"},
        {std::string(engine::key::unit_limit), "1000"},
        {"untouched", "kept"},
    };
    const auto opened = oa::ui::settings::read_kingdoms_settings(profile, {});
    auto chosen = opened.current;
    chosen.language = "fr";
    chosen.touch_left_handed = true;
    chosen.pad_left_handed = true;
    chosen.unit_limit = 500;
    chosen.path_search_nodes = 4000;
    oa::ui::settings::write_kingdoms_settings(profile, opened, chosen, false);
    OA_CHECK(
        (profile == Values{
                        {std::string(engine::key::language), "fr"},
                        {std::string(engine::key::mod_directory), "/mods/arm"},
                        {std::string(engine::key::pad_left_handed), "1"},
                        {std::string(engine::key::picked_mod_directory), "/mods/core"},
                        {std::string(engine::key::touch_left_handed), "1"},
                        {std::string(engine::key::unit_limit), "500"},
                        {"open-annihilation.kingdoms.path-search-nodes", "4000"},
                        {"untouched", "kept"},
                    })
    );
    const auto totala = engine::read_settings(profile, {}, false);
    OA_CHECK(totala.language == "fr" && totala.touch_left_handed && totala.pad_left_handed);
    OA_CHECK(totala.unit_limit == 500);
    OA_CHECK(totala.path_search_nodes != 4000);

    // Restore defaults takes the shared limit and Kingdoms' own search limit away.
    const auto again = oa::ui::settings::read_kingdoms_settings(profile, {});
    OA_CHECK(again.current.mod_folder.empty() && again.current.picked_mod_folder.empty());
    // Kingdoms' own fonts are drawn only where the player chose them.
    auto defaults = engine::default_settings({});
    defaults.look = engine::Look::modern;
    OA_CHECK(again.defaults == defaults && again.current.look == engine::Look::modern);
    const Values classic{{std::string(engine::key::look), "classic"}};
    OA_CHECK(
        oa::ui::settings::read_kingdoms_settings(classic, {}).current.look == engine::Look::classic
    );
    oa::ui::settings::write_kingdoms_settings(profile, again, again.defaults, true);
    OA_CHECK(!profile.contains("open-annihilation.kingdoms.path-search-nodes"));
    OA_CHECK(!profile.contains(std::string(engine::key::unit_limit)));
    OA_CHECK(profile.at(std::string(engine::key::mod_directory)) == "/mods/arm");
    OA_CHECK(profile.at(std::string(engine::key::picked_mod_directory)) == "/mods/core");

    // Either key is a choice of renderer.
    const auto renderer = [](const Values& values) {
        return oa::ui::settings::read_kingdoms_settings(values, {}).renderer;
    };
    OA_CHECK(!renderer(profile));
    OA_CHECK(
        renderer({{std::string(engine::key::renderer), "software"}}) == engine::Renderer::software
    );
    OA_CHECK(
        renderer({{std::string(engine::key::hardware_acceleration), "0"}}) ==
        engine::Renderer::software
    );
}

/// The running game reads the shared unit limit with the limits it gives itself.
void test_the_game_reads_the_unit_limit() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    using oa::app::shell::current_settings;
    const engine::Inputs game{
        .units_per_player = {.default_limit = 900, .minimum = 30, .maximum = 900}
    };
    oa::ui::game_switch::set_switch_hooks({});
    OA_CHECK(current_settings(game).unit_limit == 900);
    OA_CHECK(current_settings({}).unit_limit == engine::default_unit_limit);

    // The player's file, in a run without the shell's settings.
    const auto file = oa::test::make_scratch_directory("settings-units") / "preferences.conf";
    oa::ui::game_switch::SwitchHooks hooks;
    hooks.request.profile = &file;
    const auto stored = [&](const char* text) {
        prefs::save(file, {{std::string(engine::key::unit_limit), text}});
        oa::ui::game_switch::set_switch_hooks(hooks);
        return current_settings(game).unit_limit;
    };
    OA_CHECK(stored("500") == 500);
    OA_CHECK(stored("31") == 31);
    OA_CHECK(stored("5") == 30);
    OA_CHECK(stored("1500") == 1500);
    OA_CHECK(stored("9000") == engine::highest_unit_limit);

    // The shell's settings come before the file.
    auto shell = oa::ui::settings::read_kingdoms_settings({}, game);
    shell.current.unit_limit = 800;
    hooks.settings = &shell;
    oa::ui::game_switch::set_switch_hooks(hooks);
    OA_CHECK(current_settings(game).unit_limit == 800);
    oa::ui::game_switch::set_switch_hooks({});
}

/// OK keeps what another writer stored since, writes the game's own options
/// only when one of them changed, and tells of another renderer.
void test_accepted_settings_are_saved() {
    namespace engine = oa::ui::engine_settings;
    namespace prefs = oa::platform::preferences;
    using oa::ui::settings::accept_kingdoms_settings;
    const auto file = oa::test::make_scratch_directory("settings-accept") / "preferences.conf";
    const std::string language(engine::key::language);
    const std::string sound("sound");
    const oa::ui::settings::GameOptions game{
        .write = [](prefs::Values& values, const engine::EngineSettings&) {
            values["sound"] = "written";
        }
    };
    auto stored = oa::ui::settings::read_kingdoms_settings({}, {});
    prefs::save(file, {{"untouched", "kept"}});
    auto chosen = stored.current;
    chosen.language = "fr";
    OA_CHECK(!accept_kingdoms_settings(file, stored, chosen, false, game));
    OA_CHECK(stored.current == chosen);
    OA_CHECK((prefs::load(file) == prefs::Values{{language, "fr"}, {"untouched", "kept"}}));

    const auto saved_sound = [&](const engine::EngineSettings& next, bool restored) {
        auto values = prefs::load(file);
        values.erase(sound);
        prefs::save(file, values);
        OA_CHECK(!accept_kingdoms_settings(file, stored, next, restored, game));
        return prefs::load(file).contains(sound);
    };
    OA_CHECK(!saved_sound(chosen, false));
    OA_CHECK(saved_sound(chosen, true));
    chosen.effects_volume = chosen.effects_volume == 0 ? 1 : 0;
    OA_CHECK(saved_sound(chosen, false));
    chosen.music_volume = chosen.music_volume == 0 ? 1 : 0;
    OA_CHECK(saved_sound(chosen, false));
    chosen.music_enabled = !chosen.music_enabled;
    OA_CHECK(saved_sound(chosen, false));
    chosen.unit_speech = !chosen.unit_speech;
    OA_CHECK(saved_sound(chosen, false));
    chosen.left_click_orders = !chosen.left_click_orders;
    OA_CHECK(saved_sound(chosen, false));
    chosen.hardware_cursor = !chosen.hardware_cursor;
    OA_CHECK(saved_sound(chosen, false));
    // The other game's cursor stays as the player set it there.
    OA_CHECK(!prefs::load(file).contains(std::string(engine::key::hardware_cursor)));
    OA_CHECK(!saved_sound(chosen, false));

    // Without a profile the change lasts as long as the game runs.
    const auto before = prefs::load(file);
    chosen.set_renderer(
        chosen.renderer == engine::Renderer::software ? engine::Renderer::full_3d
                                                      : engine::Renderer::software
    );
    OA_CHECK(accept_kingdoms_settings({}, stored, chosen, false, game));
    OA_CHECK(stored.current == chosen && prefs::load(file) == before);
}

/// A stored renderer always wins. Without one, only a person playing on
/// their own profile starts with the default both games share.
void test_the_renderer_a_start_takes() {
    namespace engine = oa::ui::engine_settings;
    using oa::ui::settings::read_kingdoms_settings;
    using oa::ui::settings::starting_renderer;
    const std::string key(engine::key::renderer);
    const auto nothing = read_kingdoms_settings({}, {.players_own_profile = true});
    OA_CHECK(starting_renderer(nothing, true) == engine::Renderer::full_3d);
    OA_CHECK(!starting_renderer(nothing, false));
    for (const bool attended : {true, false}) {
        const auto start = [&](const char* word) {
            return starting_renderer(read_kingdoms_settings({{key, word}}, {}), attended);
        };
        OA_CHECK(start("software") == engine::Renderer::software);
        OA_CHECK(start("hardware-2d") == engine::Renderer::hardware_2d);
        OA_CHECK(start("full-3d") == engine::Renderer::full_3d);
        OA_CHECK(start("legacy-3d") == engine::Renderer::full_3d);
    }
}

/// Kingdoms keeps 150% whatever the other game's switch for the modern fonts
/// holds, and never writes that switch.
void test_interface_size_needs_no_modern_fonts() {
    namespace engine = oa::ui::engine_settings;
    using oa::platform::preferences::Values;
    const std::string fonts(engine::key::modern_fonts);
    const std::string size(engine::key::interface_size);
    Values profile{{fonts, "0"}, {size, "150"}};
    OA_CHECK(
        engine::read_settings(profile, {}, false).interface_size == engine::InterfaceSize::size_100
    );
    const auto opened = oa::ui::settings::read_kingdoms_settings(profile, {});
    OA_CHECK(opened.current.interface_size == engine::InterfaceSize::size_150);
    auto chosen = opened.current;
    chosen.interface_size = engine::InterfaceSize::size_200;
    oa::ui::settings::write_kingdoms_settings(profile, opened, chosen, false);
    OA_CHECK((profile == Values{{fonts, "0"}, {size, "200"}}));
    // Restore defaults, whose modern fonts are On on the player's own profile
    // and Off on a named one, leaves the other game's choice.
    for (const bool own : {true, false}) {
        Values restored{{fonts, "0"}, {size, "200"}};
        const auto before =
            oa::ui::settings::read_kingdoms_settings(restored, {.players_own_profile = own});
        oa::ui::settings::write_kingdoms_settings(restored, before, before.defaults, true);
        OA_CHECK((restored == Values{{fonts, "0"}}));
    }
}

/// The size Kingdoms kept for itself becomes the one both games share.
void test_the_old_screen_size_moves() {
    namespace engine = oa::ui::engine_settings;
    using oa::platform::preferences::Values;
    const std::string key(engine::key::screen_size);
    const std::string width = "VisualOptions\\InGameScreenWidth";
    const std::string height = "VisualOptions\\InGameScreenHeight";
    const auto moved = [](Values profile) {
        OA_CHECK(oa::ui::settings::move_old_kingdoms_settings(profile));
        OA_CHECK(!oa::ui::settings::move_old_kingdoms_settings(profile));
        return profile;
    };
    OA_CHECK((moved({{width, "1024"}, {height, "768"}}) == Values{{key, "1024x768"}}));
    OA_CHECK(moved({{width, "0"}, {height, "0"}}).empty());
    OA_CHECK(moved({{width, "8193"}, {height, "768"}}).empty());
    OA_CHECK(moved({{width, "1024"}}).empty());
    OA_CHECK(moved({{height, "768"}}).empty());
    OA_CHECK(
        (moved({{key, "800x600"}, {width, "1024"}, {height, "768"}}) == Values{{key, "800x600"}})
    );
}

/// Checks that every row of the pages has a name and a hint, as every row of
/// Settings has, that a folder is a hint and never a name, and that its words
/// are in every language the game ships.
///
/// @param text the catalogue
/// @param pages the pages
/// @param folders the folders the pages show
void require_rows(
    const std::string& text,
    std::span<const oa::ui::engine_settings::RegisteredPage> pages,
    const std::vector<std::string>& folders
) {
    namespace kit = oa::ui::kit;
    const auto known = [&](std::string_view words) {
        require_key(text, std::string(words).c_str());
    };
    const kit::PreferenceModel model;
    for (const auto& page : pages) {
        known(page.title);
        known(kit::mini_capitals(page.title));
        for (const auto& row : std::span(page.rows, page.row_count)) {
            const auto view = kit::view_of(row, model, {});
            OA_CHECK(view.kind != kit::RowKind::link && view.kind != kit::RowKind::buttons);
            OA_CHECK(!view.label.empty());
            OA_CHECK(std::ranges::find(folders, view.label) == folders.end());
            OA_CHECK(view.hints.size() == 1 && !view.hints.front().empty());
            if (view.hints.size() != 1 || view.hints.front().empty()) {
                std::fprintf(stderr, "Row %s has no hint\n", view.id.c_str());
                continue;
            }
            const bool path = std::ranges::find(folders, view.hints.front()) != folders.end();
            OA_CHECK(path == view.hint_is_path);
            known(view.label);
            if (!path)
                known(view.hints.front());
            for (const auto& button : view.buttons)
                known(button);
        }
    }
}

/// Kingdoms' own pages are rows with a name, a hint and a button, whatever is
/// installed and whatever the run allows, and repeat no folder System shows.
void test_the_pages_are_rows_like_the_others(const std::string& text) {
    namespace settings = oa::ui::settings;
    settings::KingdomsPages pages;
    const std::vector<std::string> folders{"/games/kingdoms", "/games/totala"};
    for (const bool both : {false, true})
        for (const bool expansion : {false, true})
            for (const bool match : {false, true})
                for (const bool named : {false, true})
                    for (const bool picker : {false, true}) {
                        settings::GameDetails details;
                        details.folder = folders[0];
                        if (both)
                            details.other = folders[1];
                        details.expansion = expansion;
                        OpenRequest request;
                        request.playing = GameShown::kingdoms;
                        request.both_installed = both;
                        request.during_match = match;
                        request.command_line_chose = named;
                        // A game that is not set up has a hint only while the
                        // run can set it up or says why it cannot.
                        if (!both && !picker && !match && !named)
                            continue;
                        require_rows(text, pages.build(details, request, picker), folders);
                    }
    // Games ends with the recordings, the key bindings and the Library, and
    // no page repeats a folder System shows.
    const auto shown = pages.build({}, {}, false);
    OA_CHECK(shown.size() == 2);
    const auto games = std::span(shown[0].rows, shown[0].row_count);
    OA_CHECK(games.size() >= 3);
    if (games.size() >= 3) {
        const auto last = games.last(3);
        OA_CHECK(last[0].id == "recordings" && last[1].id == "keys" && last[2].id == "library");
    }
    using oa::ui::engine_settings::PageIcon;
    OA_CHECK(shown[0].icon == PageIcon::play && shown[1].icon == PageIcon::packages);
}

/// Total Annihilation's row, while it is not set up, tells the player what to
/// do from where they are.
void test_a_missing_game_says_what_to_do() {
    namespace settings = oa::ui::settings;
    settings::KingdomsPages pages;
    const auto hint = [&pages](bool match, bool named) {
        OpenRequest request;
        request.playing = GameShown::kingdoms;
        request.during_match = match;
        request.command_line_chose = named;
        const auto shown = pages.build({}, request, true);
        for (const auto& row : std::span(shown[0].rows, shown[0].row_count))
            if (row.id == "ta")
                return oa::ui::kit::view_of(row, {}, {}).hints.front();
        return std::string{};
    };
    OA_CHECK(hint(true, false).find("go to the main menu") != std::string::npos);
    OA_CHECK(hint(false, true).find("from its own icon") != std::string::npos);
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2)
        return 1;
    const std::string text = read_file(argv[1]);
    OA_CHECK(!text.empty());
    test_choice(text);
    test_menus(text);
    test_targets();
    test_refusals();
    test_old_settings_move_once();
    test_kingdoms_writes_the_shared_keys();
    test_the_game_reads_the_unit_limit();
    test_accepted_settings_are_saved();
    test_the_renderer_a_start_takes();
    test_interface_size_needs_no_modern_fonts();
    test_the_old_screen_size_moves();
    test_the_pages_are_rows_like_the_others(text);
    test_a_missing_game_says_what_to_do();
    return oa::test::check_exit_status();
}
