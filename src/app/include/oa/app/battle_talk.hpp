// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a network game tells the running battle about a player whose machine
// fell silent. The header includes no other header of the engine's.
#pragma once

#include <cstdint>
#include <optional>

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

} // namespace oa::app
