// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle-room routines this unit provides. A call names the routine and
// ends the program. Nothing here answers as if the routine had run.

#include "oa/kingdoms/netgame/lobby.hpp"

#include "oa/kingdoms/core/game.h"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::netgame::lobby {
namespace {

static_assert(colour_free_mark == OA_KINGDOMS_PLAYER_COUNT);

constexpr std::string_view k_pending[] = {
    "net_open_battle_password",
    "net_open_room_password",
    "net_ask_tcpip_address",
    "net_store_game_address",
    "net_store_tcpip_address",
    "net_open_select_game",
    "net_open_tcp_password",
    "net_launch_zone_match",
    "net_build_host_form",
    "net_read_hosted_options",
    "boneyards_open_battlemenumulti",
    "net_on_enumerate_sessions",
};

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return k_pending;
}

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::netgame::lobby
