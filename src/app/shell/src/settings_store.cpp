// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/settings_store.hpp"

#include "oa/ui/settings/profile.hpp"
#include "oa/ui/settings/settings.hpp"

namespace oa::app::shell {

WindowChoice window_choice(const oa::ui::game_switch::GameServices& services) {
    const auto active = oa::ui::settings::active_settings(services);
    return {
        services.viewport,
        active.screen_size,
        services.remember_window,
        services.density,
        active.hardware_acceleration
    };
}

void change_setting(
    const oa::ui::game_switch::GameServices& services,
    const std::function<void(oa::ui::engine_settings::EngineSettings&)>& change
) {
    if (!services.save_settings || services.settings == nullptr)
        return;
    auto chosen = services.settings->current;
    change(chosen);
    services.save_settings(chosen);
}

} // namespace oa::app::shell
