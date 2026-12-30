// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A brain running beside the built-in player: both call logs, the comparison,
// and the set-up record a seat keeps.
#pragma once

#include "oa/sim/match_brains/seat_calls.hpp"
#include "oa/sim/match_runtime/script.hpp"
#include "oa/sim/match_runtime/seat_hooks.hpp"
#include "oa/sim/brains/shadow.hpp"

namespace oa::sim::brains {
/// The built-in player's host, forwarding each call and recording the ones
/// that act. It cannot be copied or moved: `host.context` points at it.
struct LoggingHost {
    /// Pass this to the built-in player. `context` is this object.
    sim::ai::ComputerHost host{};
    /// The host the calls are forwarded to.
    sim::ai::ComputerHost inner{};
    /// The log the calls are recorded in. Not owned.
    CallLog* log{};
    uint8_t player{};
    /// Stream state, or null when the host has no stream. A null reads as 0.
    uint32_t (*stream_state)(void* context){};
    void* stream_context{};
    /// True after this turn's log recorded `sort`, until the stances are noted.
    bool saw_sort{};

    LoggingHost() = default;
    LoggingHost(const LoggingHost&) = delete;
    LoggingHost& operator=(const LoggingHost&) = delete;
    LoggingHost(LoggingHost&&) = delete;
    LoggingHost& operator=(LoggingHost&&) = delete;
};

/// Points `session.host` at the forwarders.
///
/// `session` must outlive every call made through `session.host`.
///
/// @param session the logging host
/// @param inner the host to forward to
/// @param log the log
/// @param player the seat
/// @param stream_state reads the stream, or null
/// @param stream_context passed to `stream_state`
void logging_arm(
    LoggingHost& session,
    const sim::ai::ComputerHost& inner,
    CallLog& log,
    uint8_t player,
    uint32_t (*stream_state)(void* context),
    void* stream_context
) noexcept;

/// Records the standing move and fire of the seat's selectable units.
///
/// Called after the built-in turn. It records only when that turn logged
/// `sort`, and then only once.
///
/// @param session the logging host
void logging_note_stances(LoggingHost& session) noexcept;

/// The brain's calls: orders are recorded, reads of the seat come from a
/// snapshot, and every other read goes to `live`. It cannot be copied or
/// moved: `calls.host.context` points at it.
struct Recording {
    /// Pass the brain's Lua through this table.
    SeatCalls calls{};
    /// The match, or a test host. Reads that are not snapshotted go here.
    SeatCalls live{};
    /// The brain's log for this turn. Not owned.
    CallLog* brain{};
    /// The built-in player's log for this turn. Not owned. Null reads nothing.
    const CallLog* builtin{};
    /// The copy of the shared stream.
    match_runtime::SharedRandom copy{1};
    uint8_t player{};
    /// True while a turn's copy may be drawn.
    bool turn_ready{};
    /// Snapshot and section cursor. Owned. Null until `recording_bind`.
    struct RecordDetail* detail{};

    Recording() = default;
    /// Frees the snapshot.
    ~Recording();
    Recording(const Recording&) = delete;
    Recording& operator=(const Recording&) = delete;
    Recording(Recording&&) = delete;
    Recording& operator=(Recording&&) = delete;
};

/// Installs the recording table over `live`.
///
/// `rec` must outlive every call made through `rec.calls`.
///
/// @param rec the recording
/// @param live the match or the test host
/// @param player the seat
void recording_bind(Recording& rec, const SeatCalls& live, uint8_t player) noexcept;

/// Snapshots `live` and arms the stream copy for one turn.
///
/// @param rec the recording
/// @param brain the brain's log; it is not cleared
/// @param builtin the built-in player's log for this turn, or null
/// @param stream the stream state at the start of the turn
void recording_begin(
    Recording& rec, CallLog& brain, const CallLog* builtin, uint32_t stream
) noexcept;

/// Records `refused <name> <slot>` and does nothing else.
///
/// @param rec the recording
/// @param name the order's name
/// @param slot the unit
void recording_refuse(Recording& rec, const char* name, uint16_t slot) noexcept;

} // namespace oa::sim::brains
