// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The one step that puts a change of the settings in effect, for whichever
// game is running. The rows every game shares go to the engine's setters
// (EngineServices, engine_services.hpp); the rows only one game has go to
// that game afterwards (GameSurface::apply_game_rows, game_surface.hpp).
// The screen size is not a row of this step: it is applied once the dialog
// has gone (EngineServices::apply_screen_size).
#pragma once

#include "oa/app/shell/engine_services.hpp"
#include "oa/app/shell/game_surface.hpp"
#include "oa/ui/engine_settings.hpp"

namespace oa::app {

/// Puts a change of the settings in effect.
///
/// The shared rows are applied first, in the order EngineServices lists
/// their setters: a row that applies only when it moved is compared between
/// `before` and `chosen`, and the others are applied every time. The game is
/// then told once, with the same two settings and `step`, so that it applies
/// the rows only it has. A null setter, or a game without rows of its own,
/// is skipped.
///
/// An exception of EngineServices::apply_hack_overrides passes through: the
/// rows after it, and the game's, are then not applied.
///
/// @param engine the engine's setters
/// @param game the game running
/// @param before the settings that were in effect
/// @param chosen the settings to put in effect
/// @param step `changed` for a change that is not stored, or `kept` for one
///     that the caller stores next
void apply_settings(
    const EngineServices& engine,
    const GameSurface& game,
    const oa::ui::engine_settings::EngineSettings& before,
    const oa::ui::engine_settings::EngineSettings& chosen,
    SettingsStep step
);

} // namespace oa::app
