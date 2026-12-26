// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The settings store as the running game reaches it: the settings in
// effect, the game's own options beside them, and the Screen size both games
// share. Each goes through what the shell bound for this game
// (oa/ui/game_switch). No SDL is used, so a build without the platform
// layer answers the same.
#pragma once

#include "oa/ui/engine_settings.hpp"
#include "oa/ui/game_switch/game_switch.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/settings/profile.hpp"

namespace oa::app::shell {

/// Supplies the active game's options for the current session.
/// @param options game-specific preference readers and writers
void bind_game_options(oa::ui::settings::GameOptions options);

/// Returns the settings in effect: the shell's, or the profile's without one.
///
/// @param inputs what a missing setting falls back to, the game's unit limits
///     among them. The shell's settings were read with the same.
/// @return the settings
[[nodiscard]] oa::ui::engine_settings::EngineSettings
current_settings(const oa::ui::engine_settings::Inputs& inputs);

/// What the shell asks of the game's window.
struct WindowChoice {
    /// The size --resolution names for this run; zero for none.
    oa::ui::kit::Point resolution{};
    /// The Screen size both games share; Desktop while none is stored.
    oa::ui::engine_settings::ScreenSize stored{};
    /// SwitchHooks::remember_window.
    bool remember{};
    /// SwitchHooks::density.
    oa::ui::game_switch::WindowDensity density{};
    /// The Hardware acceleration setting both games share.
    oa::ui::engine_settings::HardwareAcceleration acceleration{
        oa::ui::engine_settings::HardwareAcceleration::off
    };
};

/// Returns what the shell asks of the running game's window.
///
/// @return the size of this run, the size stored, whether the window's
///     place is remembered, and what decides the window's pixel density
[[nodiscard]] WindowChoice window_choice();

/// Stores the Screen size the player chose for both games, as OK in Settings
/// does (SwitchHooks::accept_settings). Without a shell nothing is stored.
///
/// @param size the size; desktop_screen_size for Desktop
void choose_screen_size(oa::ui::engine_settings::ScreenSize size);

/// Stores Show performance statistics for the running game, as OK in Settings
/// does (SwitchHooks::accept_settings). Without a shell nothing is stored.
///
/// @param shown true to show them
void choose_frame_stats(bool shown);

/// Stores Unlocked camera after a battle key changes it.
///
/// @param unlocked whether the player can turn and tilt past the usual limits
void choose_unlocked_camera(bool unlocked);

} // namespace oa::app::shell
