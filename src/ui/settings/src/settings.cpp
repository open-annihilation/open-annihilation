// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/settings.hpp"

#include "oa/platform/preferences.hpp"
#include "oa/ui/settings/profile.hpp"

namespace oa::ui::settings {

bool Discovery::start_other() const noexcept {
    return interactive && !forced && !remembered && !explicit_folder && !usual_installed &&
           other_found;
}

engine_settings::EngineSettings
active_settings(const game_switch::GameServices& services, const engine_settings::Inputs& inputs) {
    if (services.settings != nullptr)
        return services.settings->current;
    oa::platform::preferences::Values saved;
    if (services.request.profile != nullptr)
        saved = oa::platform::preferences::load(*services.request.profile);
    return read_profile_settings(saved, inputs).current;
}

MenuDisplay display_choices(const engine_settings::EngineSettings& active) {
    return {
        .frame_rate = active.max_frame_rate,
        .scaling = active.menu_scaling,
        .sync = active.vertical_sync,
        .native_density = active.native_density,
        .framed = active.window_frame == engine_settings::WindowFrame::always_shown
    };
}

} // namespace oa::ui::settings
