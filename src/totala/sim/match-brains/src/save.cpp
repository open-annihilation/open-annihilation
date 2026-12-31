// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Asks a seated brain for the plain data it wants a saved game to keep.
// The bytes are accepted only after save returns. A failure hands the seat
// back, the same way any other hook's failure does.

#include "oa/sim/match_brains/detail/match_internal.hpp"

#include "oa/sim/match_runtime.hpp"

#include <cstdint>

namespace oa::sim::brains {
namespace {

Seat* find_seat(match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return nullptr;
    auto& state = match.seat_state();
    if (!state)
        return nullptr;
    auto* brains = static_cast<Brains*>(state.get());
    Seat* seat = brains->seats[player].get();
    if (seat == nullptr || !seat->sandbox.has_value() || seat->hooks_ref < 0)
        return nullptr;
    return seat;
}

} // namespace

SaveOutcome save_brain_state(match_runtime::Match& match, uint8_t player, SaveHooks hooks) {
    Seat* seat = find_seat(match, player);
    if (seat == nullptr)
        return SaveOutcome::absent;
    script_host::ScriptError error;
    const SaveOutcome outcome = save_seat(*seat, hooks, error);
    if (outcome == SaveOutcome::failed)
        hand_back(*seat, error);
    return outcome;
}

} // namespace oa::sim::brains
