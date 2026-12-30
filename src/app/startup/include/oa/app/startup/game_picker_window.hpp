// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choose a game in a window of its own, before either game has a runtime.
#pragma once

#include "input_events.hpp"
#include "oa/app/shell/frame_policy.hpp"
#include "oa/app/shell/game_picker.hpp"
#include "oa/app/shell/start_options.hpp"
#include "oa/app/startup/game_locate.hpp"

#include <optional>
#include <vector>

namespace oa::app {

/// Opens Choose a game before either game has a runtime, in the setup's frame
/// and at its scale, drawn at the window's real pixels through the OA UI kit.
///
/// @param options the parsed command line
/// @param policy how the window is sized and scaled
/// @param folders the installed games
/// @param events a script's presses; empty waits for the player's
/// @param after_setup the setup came just before, so the header shows its step
/// @return the choice; none when the player quits
[[nodiscard]] std::optional<ChosenStart> pick_game(
    const StartOptions& options,
    const FramePolicy& policy,
    const GameFolders& folders,
    const std::vector<automation::InputEvent>& events,
    bool after_setup
);

} // namespace oa::app
