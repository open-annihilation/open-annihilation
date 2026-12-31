// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/hud/whiteboard.hpp"

#include "oa/ui/hud/shared_views.hpp"

#include <cstring>

namespace oa::ui::hud {

std::string whiteboard_echo_line(const World& world, uint8_t color, const std::string& text) {
    for (uint8_t slot = 0; slot < OA_PLAYER_COUNT; ++slot) {
        const Player& player = world.game.players[slot];
        if (player.in_use == 0 || stock_dot_color(world, slot) != color)
            continue;
        const std::string name(player.name, ::strnlen(player.name, sizeof player.name));
        return whiteboard_echo(name, text);
    }
    return {};
}

} // namespace oa::ui::hud
