// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a network game tells the running battle about a player whose machine
// fell silent, and how its checks say a line with the battle's own chat
// controls. The header includes no other header of the engine's.
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace oa::app {

class Runtime;

/// A player whose machine is silent, as TIMEOUT.GUI shows them.
struct AwaitedPlayer {
    uint8_t slot{};          ///< the player's slot
    uint32_t seconds_left{}; ///< seconds before the player is rejected
};

/// Shows or closes the window that counts a silent player down. A network
/// game calls this each frame of a battle.
///
/// @param runtime the running app
/// @param awaited the silent player; nothing while every player is heard
void note_awaited_player(Runtime& runtime, const std::optional<AwaitedPlayer>& awaited);

/// Tells whether the window that counts a silent player down is open.
///
/// @param runtime the running app
/// @return whether it is
[[nodiscard]] bool awaits_player(const Runtime& runtime);

/// Types a line in the battle and sends it, for a check. Options and its
/// first button choose who hears it, as a player chooses them.
///
/// Throws std::runtime_error when the chat line has no such buttons.
///
/// @param runtime the running app
/// @param words the line
/// @param to_allies whether allies alone hear it, rather than everyone
void say_in_battle(Runtime& runtime, std::string_view words, bool to_allies);

} // namespace oa::app
