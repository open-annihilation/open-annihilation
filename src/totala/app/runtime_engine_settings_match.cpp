// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The locks the game shown and the run put on the settings. The dialog in a
// match, and the in-game menu's OA button, are the OA layer's (oa_layer.hpp).

#include "oa_layer.hpp"

#include "oa/app/runtime.hpp"
#include "oa/ui/engine_settings/dialog.hpp"

#include <cstdint>

namespace oa::app {

namespace settings = oa::ui::engine_settings;

settings::GameState Runtime::settings_lock_state() const {
    settings::GameState state{};
    state.frame_rate_from_command_line = options_.max_frames_per_second_given;
    state.renderer_from_command_line = options_.hardware_acceleration.has_value();
    const auto report = acceleration_report();
    state.acceleration_unavailable = report.acceleration_unavailable;
    state.vertical_sync_unavailable = report.vertical_sync_unavailable;
    state.language_from_command_line =
        oa::app::command_line::launch_language(options_.launch) != nullptr;
    state.native_density_windows = options_.native_density_windows;
    state.native_density_from_command_line = options_.native_density;
    return state;
}

settings::Locks Runtime::engine_settings_locks() const {
    SettingsFacts facts;
    fill_settings_facts(facts);
    return OaLayer::settings_locks(settings_lock_state(), match_ != nullptr, facts);
}

settings::Lock Runtime::enhanced_mode_lock() const {
    const uint32_t extension = current_extension_state();
    if (match_)
        return (extension & (extension_state::shared_match | extension_state::replay)) != 0
                   ? settings::Lock::set_by_host
                   : settings::Lock::in_game;
    if ((extension & extension_state::multiplayer) != 0)
        return settings::Lock::set_by_host;
    if (options_.enhanced_mode.has_value())
        return settings::Lock::command_line;
    return settings::Lock::none;
}

} // namespace oa::app
