// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/settings/settings.hpp"

#include "oa/platform/preferences.hpp"
#include "oa/ui/settings/profile.hpp"

namespace oa::ui::settings {

namespace {
KingdomsLanguageHooks g_language_hooks{};
KingdomsModChoices g_mod_choices{};
} // namespace

void set_kingdoms_language_hooks(KingdomsLanguageHooks hooks) {
    g_language_hooks = hooks;
}

KingdomsLanguageHooks kingdoms_language_hooks() {
    return g_language_hooks;
}

void set_kingdoms_mod_choices(KingdomsModChoices choices) {
    if (choices.ids.size() != choices.names.size())
        choices = {};
    else if (choices.ids.size() != choices.details.size())
        choices = {};
    else if (choices.ids.size() != choices.folders.size())
        choices = {};
    g_mod_choices = choices;
}

KingdomsModChoices kingdoms_mod_choices() {
    return g_mod_choices;
}

bool Discovery::start_kingdoms() const noexcept {
    return interactive && !forced && !remembered && !explicit_folder && !has_ta && found_kingdoms;
}

engine_settings::EngineSettings active_settings(
    const game_switch::SwitchHooks& hooks,
    const std::filesystem::path* profile,
    const engine_settings::Inputs& inputs
) {
    if (hooks.settings != nullptr)
        return hooks.settings->current;
    oa::platform::preferences::Values saved;
    if (profile != nullptr)
        saved = oa::platform::preferences::load(*profile);
    return read_kingdoms_settings(saved, inputs).current;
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
