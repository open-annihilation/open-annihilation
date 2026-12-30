// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// State behind the Total Annihilation seat table.
#pragma once
#include "oa/sim/brains/detail/internal.hpp"
#include "oa/sim/match_brains/match_shadow.hpp"
#include "oa/sim/match_brains/detail/reach.hpp"
#include "oa/sim/match_brains/seat_calls.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/seat_hooks.hpp"
#include "oa/sim/match_runtime/script.hpp"
#include "oa/data/unit_definitions.hpp"
#include "oa/core/player.h"

namespace oa::sim::brains {
struct MatchBinding {
    SeatCalls calls{};
    std::array<uint32_t, 16> draws{};
    SeatCalls logged_inner{};
    RegionCache regions{};
    match_runtime::SetUpRecord setup{};
    std::span<const data::unit_definitions::UnitDefinition> definitions{};
};

/// The brains seated in one match, one slot per player.
struct Brains {
    /// Facts every seat made after they were stored reads. A default game until then.
    oa::data::brain_facts::GameFacts facts{};
    std::array<std::unique_ptr<Seat>, OA_PLAYER_COUNT> seats{};
    /// The match these seats play. Set when the first listener is registered.
    match_runtime::Match* match{};
    /// Listener id, or 0 when the match could not take another listener.
    uint32_t listener_id{};
    /// True once registration has been attempted. It is not tried again.
    bool listener_tried{};
    /// Hooks the app set. Empty until `set_report_hooks`.
    ReportHooks reports{};
    /// How a seated brain says a line. A null `say` means chat is not connected.
    ChatHooks chat{};
    /// Instructions each player's brain calls have used. This outlives the
    /// seat, so a hand-over or a closed seat keeps the total.
    std::array<uint64_t, OA_PLAYER_COUNT> instructions{};
    /// Where this match's brain log and samples go. Empty collects nothing.
    LogHooks logs{};
    /// True once `brain log 1` has been handed to `logs.lines`.
    bool log_banner_sent{};
    /// True once a replay published its start list. A live match never sets
    /// this, so a commander created there does not write a player's start.
    bool replay_starts{};
    /// Slots playback created already complete, indexed by unit slot. A
    /// replay seat reads one as finished while its build remainder is still
    /// the unfinished spawn value. A live seat ignores it. Empty until the
    /// first note.
    std::unique_ptr<uint8_t[]> born_complete{};
    /// How many slots `born_complete` holds.
    uint32_t born_complete_count{};
    /// Fixed starts whose commander stood on a different map start.
    /// Each player is counted once, on its first commander create.
    uint32_t start_disagreements{};
    /// Players whose first commander create has already been noted.
    std::array<uint8_t, OA_PLAYER_COUNT> commander_noted{};
};

/// Whether a replay seat reports `unit` finished while its remainder is still
/// the value stored at creation.
///
/// That value is exactly 1. A full record of no progress stores exactly 1 as
/// well, and applying the record clears the note, so afterwards the seat
/// reads the remainder the record stored. Only a noted slot takes this path.
/// A live seat does not.
///
/// @param seat the seat reading the unit
/// @param unit the unit
/// @return true when the seat should read the unit as finished
[[nodiscard]] bool replay_reports_complete(const Seat& seat, const oa::Unit& unit) noexcept;

} // namespace oa::sim::brains
