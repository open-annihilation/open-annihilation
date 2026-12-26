// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/settings_store.hpp"

#include "oa/ui/settings/settings.hpp"

#include <utility>

namespace oa::app::shell {

namespace engine_settings = oa::ui::engine_settings;
using oa::ui::game_switch::switch_hooks;
using oa::ui::game_switch::SwitchHooks;
using oa::ui::settings::active_settings;

void bind_game_options(oa::ui::settings::GameOptions options) {
    SwitchHooks& hooks = switch_hooks();
    if (hooks.bind_options && options.read && options.write) {
        hooks.bind_options(hooks.context, std::move(options));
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

namespace {

/// Stores one setting's new value, as OK in Settings does.
///
/// @param change writes the value into the settings in effect
template <typename Change>
void store_choice(const Change& change) {
    const SwitchHooks& hooks = switch_hooks();
    if (hooks.accept_settings == nullptr)
        return;
    auto chosen = active_settings(hooks, hooks.request.profile);
    change(chosen);
    hooks.accept_settings(hooks.context, chosen, false);
}

} // namespace

void choose_screen_size(engine_settings::ScreenSize size) {
    store_choice([size](engine_settings::EngineSettings& chosen) { chosen.screen_size = size; });
}

void choose_frame_stats(bool shown) {
    store_choice([shown](engine_settings::EngineSettings& chosen) { chosen.frame_stats = shown; });
}

engine_settings::EngineSettings current_settings(const engine_settings::Inputs& inputs) {
    const SwitchHooks& hooks = switch_hooks();
    return active_settings(hooks, hooks.request.profile, inputs);
}

void choose_unlocked_camera(bool unlocked) {
    store_choice([unlocked](auto& chosen) { chosen.unlocked_camera = unlocked; });
}

} // namespace oa::app::shell
