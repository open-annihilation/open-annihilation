// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/startup/start_settings.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/platform/machine.hpp"
#include "oa/platform/preferences.hpp"
#include "oa/platform/system.hpp"

#include <exception>
#include <filesystem>
#include <iostream>

namespace oa::app {

namespace settings = oa::ui::engine_settings;
namespace display_modes = oa::platform::display_modes;

display_modes::DisplayReport display_report(const StartOptions& options, SDL_DisplayID display) {
    if (!options.display_modes.empty())
        if (auto made_up = display_modes::report_from_text(options.display_modes))
            return *made_up;
    return display_modes::read_display(display);
}

display_modes::Use start_use(const StartOptions& options) noexcept {
    return options.start_full_screen ? display_modes::Use::full_screen : display_modes::Use::window;
}

settings::ScreenSize desktop_size(const StartOptions& options) {
    return reported_desktop_size(display_report(options, SDL_GetPrimaryDisplay()));
}

settings::Inputs start_inputs(const StartOptions& options, settings::ScreenSize desktop) {
    settings::Inputs inputs{};
    inputs.players_own_profile = !options.preferences_file.has_value();
#if defined(SDL_PLATFORM_MACOS)
    inputs.macos = true;
#endif
    inputs.raspberry_pi = oa::platform::running_on_raspberry_pi();
    inputs.light_machine = oa::platform::light_machine(oa::platform::read_machine_traits());
#if OA_SELF_CHECKS
    // A check has both games play as a light machine does.
    if (oa::platform::environment_value("OA_LIGHT_MACHINE") == "1")
        inputs.light_machine = true;
#endif
    inputs.desktop = desktop;
    inputs.steam_deck_panel_hz =
        oa::platform::steam_deck_refresh_hz(oa::platform::running_steam_deck_model());
    inputs.native_density_windows = options.native_density_windows;
    return inputs;
}

settings::EngineSettings start_settings(const StartOptions& options, settings::ScreenSize desktop) {
    oa::platform::preferences::Values values;
    try {
        const auto file = preference_file(options.preferences_file);
        if (std::filesystem::exists(file))
            values = oa::platform::preferences::load(file);
    } catch (const std::exception& error) {
        // The runtime reads the file again and reports what is wrong with it.
        std::cerr << "open-annihilation: the settings start at their defaults: " << error.what()
                  << '\n';
    }
    return settings::read_settings(values, start_inputs(options, desktop), false);
}

} // namespace oa::app
