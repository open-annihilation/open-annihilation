// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat advance and the finish wait. A call names the routine and ends
// the program. Nothing here answers as if the routine had run.

#include "oa/kingdoms/netgame/match_status.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::netgame::match_status {

namespace {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name routine that was called
[[noreturn]] void not_implemented(const char* name) {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

const char* const k_pending[] = {
    "net_mark_respawn_wait",
    "net_clear_respawn_wait",
    "net_tick_player_status",
};

} // namespace

std::span<const char* const> not_implemented_routines() noexcept {
    return k_pending;
}

void net_mark_respawn_wait(KingdomsGame&, uint8_t) {
    not_implemented("net_mark_respawn_wait");
}

void net_clear_respawn_wait(KingdomsGame&, uint8_t) {
    not_implemented("net_clear_respawn_wait");
}

void net_tick_player_status(KingdomsGame&, int32_t, int32_t) {
    not_implemented("net_tick_player_status");
}

} // namespace oa::kingdoms::netgame::match_status
