// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/game_switch.hpp"

#include "oa/base/float_precision.hpp"

namespace oa::app {
namespace {

namespace precision = oa::base::float_precision;
thread_local GameId current_game = GameId::totala;

} // namespace

void apply_float_mode(GameId game) noexcept {
    precision::use_double_precision();
    current_game = game;
}

bool float_mode_is_active(GameId game) noexcept {
    return current_game == game && precision::rounds_to_double();
}

GameId active_game() noexcept {
    return current_game;
}

} // namespace oa::app
