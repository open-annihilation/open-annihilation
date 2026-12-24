// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_switch.hpp"

namespace oa::app {

StartChoice choose_start(
    std::string_view command_line,
    std::optional<GameId> remembered,
    bool both_installed,
    bool attended
) noexcept {
    if (command_line == "kingdoms")
        return StartChoice::kingdoms;
    if (command_line == "totala")
        return StartChoice::totala;
    if (remembered == GameId::kingdoms)
        return StartChoice::kingdoms;
    if (remembered == GameId::totala)
        return StartChoice::totala;
    if (both_installed && attended)
        return StartChoice::ask;
    return StartChoice::totala;
}

} // namespace oa::app
