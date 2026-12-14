// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_switch.hpp"

#include <exception>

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

FloatMode float_mode_of(GameId game) noexcept {
    if (game == GameId::kingdoms)
        return FloatMode::extended_result;
    return FloatMode::double_result;
}

void apply_float_mode(GameId game) noexcept {
    if (!settle_float_mode(float_mode_of(game)))
        std::terminate();
}

} // namespace oa::app
