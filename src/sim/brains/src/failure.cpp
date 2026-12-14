// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Hands a failed seat back to the built-in player, or keeps it suspended
// or playing on as the report hooks answer, and drains print lines. The
// simulation writes no file and posts no message: the report hooks do.

#include "internal.hpp"

#include "oa/sim/match_runtime.hpp"

#include <exception>
#include <new>

namespace oa::sim::brains {
namespace {

struct PrintNote {
    ReportHooks hooks{};
    uint8_t player{};
    uint32_t tick{};
};

void forward_print(void* context, std::string_view text) {
    auto* note = static_cast<PrintNote*>(context);
    if (note == nullptr || note->hooks.printed == nullptr)
        return;
    try {
        note->hooks.printed(note->hooks.context, note->player, note->tick, text);
    } catch (const std::exception&) {
        // A report hook must not escape into the tick.
    }
}

ReportHooks hooks_of(const Seat& seat) {
    if (seat.match == nullptr)
        return {};
    const auto& state = seat.match->seat_state();
    if (!state)
        return {};
    return static_cast<const Brains*>(state.get())->reports;
}

/// Returns a player's seat in a match.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the seat, or null when none is kept for that player
Seat* seat_of(match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return nullptr;
    auto& state = match.seat_state();
    if (!state)
        return nullptr;
    return static_cast<Brains*>(state.get())->seats[player].get();
}

} // namespace

void note_prints(Seat& seat) {
    if (!seat.sandbox.has_value())
        return;
    PrintNote note;
    note.hooks = hooks_of(seat);
    note.player = seat.player;
    if (seat.match != nullptr)
        note.tick = seat.match->state().game.tick;
    if (note.hooks.printed == nullptr)
        seat.sandbox->drain_printed(nullptr, nullptr);
    else
        seat.sandbox->drain_printed(&note, forward_print);
}

void note_line(Seat& seat, std::string_view text) noexcept {
    note_prints(seat);
    PrintNote note;
    note.hooks = hooks_of(seat);
    note.player = seat.player;
    if (seat.match != nullptr)
        note.tick = seat.match->state().game.tick;
    forward_print(&note, text);
}

void hand_back(Seat& seat, const script_host::ScriptError& error) {
    match_runtime::Match* const match = seat.match;
    if (match == nullptr) {
        seat.stopped = true;
        seat.sandbox.reset();
        return;
    }
    seat.suspended = false;
    if (!seat.stopped) {
        seat.stopped = true;
        note_prints(seat);
        const ReportHooks hooks = hooks_of(seat);
        if (hooks.stopped != nullptr) {
            try {
                hooks.stopped(hooks.context, seat.player, match->state().game.tick, error);
            } catch (const std::exception&) {
                // A report hook must not escape into the tick.
            }
        }
    }
    match->set_seat_hooks(seat.player, {});
    // A replay seat's watch and radar picture last only while it is seated.
    if (seat.replay_seat) {
        match->watch_player(seat.player, false);
        match->keep_player_contacts(seat.player, false);
    }
    seat.sandbox.reset();
}

void fail_turn(Seat& seat, const script_host::ScriptError& error) {
    const ReportHooks hooks = hooks_of(seat);
    if (seat.match == nullptr || hooks.failed == nullptr || seat.shadow || seat.replay_seat ||
        seat.stopped || !seat.sandbox.has_value()) {
        hand_back(seat, error);
        return;
    }
    note_prints(seat);
    FailedTurn answer = FailedTurn::hand_back;
    try {
        answer = hooks.failed(hooks.context, seat.player, seat.match->state().game.tick, error);
    } catch (const std::exception&) {
        // A report hook must not escape into the tick.
    }
    switch (answer) {
    case FailedTurn::suspend:
        seat.suspended = true;
        return;
    case FailedTurn::play_on:
        seat.sandbox->recover();
        return;
    case FailedTurn::hand_back:
        break;
    }
    hand_back(seat, error);
}

bool brain_suspended(const match_runtime::Match& match, uint8_t player) noexcept {
    if (player >= OA_PLAYER_COUNT)
        return false;
    const auto& state = match.seat_state();
    if (!state)
        return false;
    const Seat* seat = static_cast<const Brains*>(state.get())->seats[player].get();
    return seat != nullptr && seat->suspended;
}

bool continue_brain(match_runtime::Match& match, uint8_t player) noexcept {
    Seat* seat = seat_of(match, player);
    if (seat == nullptr || !seat->suspended || !seat->sandbox.has_value())
        return false;
    seat->suspended = false;
    seat->sandbox->recover();
    return true;
}

bool hand_back_brain(match_runtime::Match& match, uint8_t player) {
    Seat* seat = seat_of(match, player);
    if (seat == nullptr || !seat->suspended)
        return false;
    // The sandbox goes with the hand-back; the error it kept is copied first.
    script_host::ScriptError error;
    if (seat->sandbox.has_value())
        error = seat->sandbox->failure();
    hand_back(*seat, error);
    return true;
}

void set_report_hooks(match_runtime::Match& match, ReportHooks hooks) noexcept {
    auto& state = match.seat_state();
    if (!state) {
        Brains* const created = new (std::nothrow) Brains;
        if (created == nullptr)
            return;
        state.reset(created, [](void* pointer) { delete static_cast<Brains*>(pointer); });
    }
    static_cast<Brains*>(state.get())->reports = hooks;
}

} // namespace oa::sim::brains
