// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/settings_store.hpp"

#include "oa/ui/settings/settings.hpp"

namespace oa::app::shell {

namespace engine_settings = oa::ui::engine_settings;
using oa::ui::game_switch::switch_hooks;
using oa::ui::game_switch::SwitchHooks;
using oa::ui::settings::active_settings;

void bind_game_options(oa::ui::settings::GameOptions options) {
    SwitchHooks& hooks = switch_hooks();
    if (hooks.bind_options && options.read && options.write) {
        hooks.bind_options(hooks.context, options);
        hooks.game_controls = true;
    }
}

WindowChoice window_choice() {
    const SwitchHooks& hooks = switch_hooks();
    const auto active = active_settings(hooks, hooks.request.profile);
    return {
        hooks.viewport,
        active.screen_size,
        hooks.remember_window,
        hooks.density,
        active.hardware_acceleration
    };
}

void choose_screen_size(engine_settings::ScreenSize size) {
    const SwitchHooks& hooks = switch_hooks();
    if (hooks.accept_settings == nullptr)
        return;
    auto chosen = active_settings(hooks, hooks.request.profile);
    chosen.screen_size = size;
    hooks.accept_settings(hooks.context, chosen, false);
}

engine_settings::EngineSettings current_settings(const engine_settings::Inputs& inputs) {
    const SwitchHooks& hooks = switch_hooks();
    return active_settings(hooks, hooks.request.profile, inputs);
}

} // namespace oa::app::shell
