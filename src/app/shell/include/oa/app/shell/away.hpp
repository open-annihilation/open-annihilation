// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a match does while the window is away: without the focus, minimised,
// or with the application in the background. A battle other players are in
// never pauses for it.
#pragma once

#include <cstdint>

namespace oa::app {

/// What decides what a match does while the window is away.
struct AwayFacts {
    /// Settings › Controls › When the window loses focus is Pause single
    /// player; Keep playing otherwise.
    bool pause_chosen{};
    bool match_shown{}; ///< the match screen shows a running match
    bool finished{};    ///< the match shows its victory or defeat
    /// a multiplayer session is open, hosting with only computer players
    /// included, or the match is shared with other machines
    bool network{};
    bool replay{}; ///< the match replays a recording
    /// the run is frame-limited, remote-controlled, a film, a bench or a
    /// showcase, which runs on without the focus
    bool scripted{};
};

/// What a match does while the window is away.
enum class AwayAction : uint8_t {
    /// nothing changes: the menus, a finished match, a multiplayer game, a
    /// replay or a scripted run
    none,
    /// a game played alone pauses
    pause,
    /// a game played alone plays on
    keep_playing,
};

/// Tells what a match does while the window is away.
///
/// Only a game played on this machine alone answers to When the window loses
/// focus. A multiplayer game never pauses for it, nor does a replay, and the
/// menus have no match to pause.
///
/// @param facts the match and the setting
/// @return pause or keep_playing for a running game played alone, as the
///         setting says; none for anything else
[[nodiscard]] inline AwayAction away_action(const AwayFacts& facts) noexcept {
    if (!facts.match_shown || facts.finished || facts.network || facts.replay || facts.scripted)
        return AwayAction::none;
    return facts.pause_chosen ? AwayAction::pause : AwayAction::keep_playing;
}

} // namespace oa::app
