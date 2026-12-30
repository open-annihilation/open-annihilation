// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings store as the running game reaches it: what the shell asks of
// the window, and a setting changed outside Settings. Each goes through the
// game's services (oa/ui/game_switch). No SDL is used, so a build without the platform
// layer answers the same.
#pragma once

#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/layout.hpp"

#include <functional>

namespace oa::app::shell {

/// What the shell asks of the game's window.
struct WindowChoice {
    /// The size --resolution names for this run; zero for none.
    oa::ui::kit::Point resolution{};
    /// The Screen size both games share; Desktop while none is stored.
    oa::ui::engine_settings::ScreenSize stored{};
    /// GameServices::remember_window.
    bool remember{};
    /// GameServices::density.
    oa::ui::game_switch::WindowDensity density{};
    /// The Hardware acceleration setting both games share.
    oa::ui::engine_settings::HardwareAcceleration acceleration{
        oa::ui::engine_settings::HardwareAcceleration::off
    };
};

/// Returns what the shell asks of the running game's window.
///
/// @param services the game's
/// @return the size of this run, the size stored, whether the window's
///     place is remembered, and what decides the window's pixel density
[[nodiscard]] WindowChoice window_choice(const oa::ui::game_switch::GameServices& services);

/// Changes and stores a setting outside Settings, such as one a battle key
/// changes. Without settings, or a layer to store them, nothing is stored.
///
/// @param services the game's
/// @param change writes the value into the settings in effect
void change_setting(
    const oa::ui::game_switch::GameServices& services,
    const std::function<void(oa::ui::engine_settings::EngineSettings&)>& change
);

} // namespace oa::app::shell
