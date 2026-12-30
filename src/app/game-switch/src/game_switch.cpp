// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_switch.hpp"

namespace oa::app {

std::optional<GameId> choose_start(
    std::string_view command_line,
    std::optional<GameId> remembered,
    bool both_installed,
    bool attended
) noexcept {
    for (const GameId game : platform::all_games)
        if (command_line == platform::game_identity(game).id)
            return game;
    if (remembered)
        return remembered;
    if (both_installed && attended)
        return std::nullopt;
    return platform::GameId{};
}

} // namespace oa::app
