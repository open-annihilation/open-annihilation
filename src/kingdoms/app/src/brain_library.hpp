// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The calls only Kingdoms has for its brains, under the global `kingdoms`:
// the match's records as a computer player reads them, the seat's own squads
// and tables, and the orders a squad gives.
#pragma once

#include "oa/kingdoms/app/brain_play.hpp"
#include "oa/kingdoms/core/game.h"

#include "oa/sim/brains/game_library.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace oa::kingdoms::app {

namespace match_calls {
struct Setup;
} // namespace match_calls

/// What one seat's brain gets beside the calls both games share.
struct BrainSeatExtras {
    /// The calls only this game has.
    oa::sim::brains::GameLibrary library{};
    /// The match's random stream just before the seat's first draw.
    std::optional<uint32_t> opening_stream{};
    /// Draws from the match's random stream. Its context is `extras_context`.
    uint32_t (*draw)(void* context, uint32_t bound){};
    /// Hears each `brain.section` the brain names. Its context is
    /// `extras_context`. Null when nobody compares.
    void (*section)(void* context, const char* name){};
};

/// A part of the built-in player's tick that a brain may take over.
///
/// The engine plays every part that no brain took. It plays them all again
/// once the brain has stopped.
enum class BrainDuty : uint8_t {
    none = 0,
    /// The walk that gives finished units their targets and works the gates.
    retarget = 1,
    /// The draw for new build priorities, and the priorities.
    priorities = 2,
};

/// What the match keeps for one seat's brain.
struct BrainSeat {
    match_calls::Setup* match{};
    uint8_t seat{};
    /// The parts the brain took, as a set of `BrainDuty`.
    uint8_t duties{};
    /// The brain may read units its seat does not see.
    bool full_awareness{};
    /// The match's random stream just before the seat's first draw.
    uint32_t opening_stream{};
    /// The seat's mana when it was set up: produced and requested each
    /// second, held, and the most it can hold.
    std::array<double, 4> opening_mana{};
};

/// The calls of the `kingdoms` library, in the order they are installed.
/// Every call takes a `BrainSeat` as its context.
[[nodiscard]] std::span<const oa::sim::brains::GameCall> kingdoms_brain_calls() noexcept;

/// Fills in what a seat's brain gets beside the shared calls.
///
/// @param context the running match
/// @param seat the seat being opened
/// @param full_awareness the package asked to read what its seat does not see
/// @param[out] extras the library, the stream and the seat's opening
void bind_brain_extras(void* context, uint8_t seat, bool full_awareness, BrainSeatExtras& extras);

/// Notes the stream and the mana a seat is set up with, before its first draw.
///
/// @param[in,out] match the running match
/// @param seat the seat being set up
void note_brain_opening(match_calls::Setup& match, uint8_t seat);

/// The parts of the built-in player's tick that a seat's brain plays now.
///
/// @param match the running match
/// @param seat the seat being played
/// @return a set of `BrainDuty`, empty when no brain plays
[[nodiscard]] uint8_t brain_duties(const match_calls::Setup& match, uint8_t seat);

} // namespace oa::kingdoms::app
