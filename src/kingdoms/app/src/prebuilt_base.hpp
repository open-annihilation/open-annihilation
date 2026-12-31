// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <string_view>

namespace oa::kingdoms::app {

namespace match_calls {
struct Setup;
} // namespace match_calls

/// Whether the host offers every player a base, by the last .base or .baseoff the host said.
struct BaseOffer {
    bool offered{};
    bool withdrawn{}; ///< .baseoff was said: no later .base offers one
    bool built{};     ///< this machine's player has had theirs
    bool announced{}; ///< the player has been told how to ask for it

    /// Reads a line the host said, in the battle room or the battle.
    ///
    /// @param text the line, without the player's name
    void hear_host(std::string_view text);
};

/// Builds the local player's base when they say .dobase and one is offered to them.
///
/// @param[in,out] state the match
/// @param text the line as typed
/// @return whether the line goes on to the other players
[[nodiscard]] bool say_base_command(match_calls::Setup& state, std::string_view text);

/// Tells the player once, as the battle begins, that a base is offered.
///
/// @param[in,out] state the match
void announce_base(match_calls::Setup& state);

} // namespace oa::kingdoms::app
