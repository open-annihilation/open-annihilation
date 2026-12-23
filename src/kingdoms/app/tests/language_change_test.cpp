// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' language row of the settings, through the apply step every game
// shares. That step names the language with every change, so a change of
// another row must leave alone a language nobody chose in the settings, and
// a language the player chooses must show at once.
#include "game_sound.hpp"
#include "runtime_calls.hpp"

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/app/shell/settings_sink.hpp"
#include "oa/kingdoms/ui/language.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/settings/settings.hpp"

#include <filesystem>
#include <memory>
#include <string_view>
#include <system_error>

namespace {

namespace app = oa::kingdoms::app;
namespace engine = oa::ui::engine_settings;
namespace game_switch = oa::ui::game_switch;
namespace prefs = oa::platform::preferences;

/// Changes one row, then the language, over preferences that store no
/// shared language and whose game shows French.
///
/// @param profile what the shell read of the preferences; null for a run
///     whose settings stay in the dialog
/// @param unset the language the settings show with none stored
void change_rows(const oa::ui::settings::ProfileSettings* profile, const char* unset) {
    game_switch::SwitchHooks hooks;
    hooks.settings = profile;
    game_switch::set_switch_hooks(hooks);

    app::Runtime runtime;
    runtime.sound = std::make_unique<app::GameSound>();
    runtime.options.set_text("InterfaceOptions", "Language", "french");
    app::show_interface_language(runtime);
    OA_CHECK(runtime.options.language() == "french");
    const auto stored = runtime.options.preference_entries();

    oa::app::EngineServices services;
    services.context = &runtime;
    services.set_language_choice = app::set_language_choice;
    const oa::app::GameSurface game;
    engine::EngineSettings before;
    before.language = unset;
    engine::EngineSettings chosen = before;
    chosen.max_frame_rate = 75;
    oa::app::apply_settings(services, game, before, chosen, oa::app::SettingsStep::changed);
    OA_CHECK(runtime.options.language() == "french");
    OA_CHECK(runtime.options.preference_entries() == stored);
    OA_CHECK(runtime.pending.empty());

    before = chosen;
    chosen.language = "de";
    oa::app::apply_settings(services, game, before, chosen, oa::app::SettingsStep::changed);
    OA_CHECK(runtime.options.language() == "german");
    OA_CHECK(runtime.options.text("", engine::key::language) == "de");
    OA_CHECK(std::string_view(oa::kingdoms::ui::language::active_word()) == "german");
    game_switch::set_switch_hooks({});
}

} // namespace

int main() {
    // No language pack of the player's own is read.
    const auto home = oa::test::make_scratch_directory("oa-kingdoms-language-change");
    prefs::use_location_roots(prefs::LocationLayout::linux, {.config_home = home, .home = home});

    // The player's own preferences show the system's language with none
    // stored; a named preferences file, and a run without a shell, English.
    oa::ui::settings::ProfileSettings profile;
    profile.defaults.language = "system";
    change_rows(&profile, "system");
    profile.defaults.language = "en";
    change_rows(&profile, "en");
    change_rows(nullptr, "en");

    prefs::use_location_roots(prefs::LocationLayout::host);
    std::error_code error;
    std::filesystem::remove_all(home, error);
    return oa::test::check_exit_status();
}
