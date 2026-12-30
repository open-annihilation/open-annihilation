// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Watching a recorded Kingdoms game: the recorded players take seats in a
// network match, and their records reach it at the ticks they were sent on.
#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/netgame/lobby.hpp"
#include "oa/kingdoms/session/recording.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::session::demo {

/// One record of the recorded battle, with its sender and the sender's tick.
struct WatchRecord {
    std::vector<uint8_t> bytes;
    uint32_t sender{};
    uint32_t tick{};
    uint32_t target{}; ///< network recipient of a directed gift, zero for the watcher
};

/// A player who left the recorded battle.
struct Departure {
    /// Index of the player's seat in `Watch::seats`.
    std::size_t seat{};
    uint32_t tick{};
};

/// One recorded player.
struct WatchSeat {
    /// Network id. The match orders the unit windows by it.
    uint32_t id{};
    /// Name the session or the relay log gives. Empty when the file names none.
    std::string name;
    /// The player's own setup block. Meaningful only when `described`.
    KingdomsPlayerInfo info{};
    bool described{};
    /// Last tick this player's stream holds. Zero when the file holds no stream of theirs.
    uint32_t last_tick{};
};

/// A recording readied for watching.
struct Watch {
    std::string map;
    /// Recorded players in network id order.
    std::vector<WatchSeat> seats;
    /// The host's setup block, or the recorded player's when the host's is not in the file.
    KingdomsPlayerInfo rules{};
    /// Units each player may own, which is also the period of the rotating full states.
    int32_t unit_limit{};
    /// Checksum of the whole unit catalogue, as the players agreed it before the battle.
    uint32_t names_checksum{};
    /// The catalogue's unit names as sent, separated by spaces.
    std::string unit_names;
    /// The folded unit names every recorded player had, which the battle was played with.
    /// Empty when their lists were equal. A file that does not give them has a `problem`.
    std::vector<std::string> shared_units;
    /// Records the battle takes, in tick order. Records of one tick keep the file's order.
    std::vector<WatchRecord> records;
    /// Players who left or were dropped during the battle, in order.
    std::vector<Departure> departures;
    /// Mod the game was played with, when the file says so.
    std::string mod;
    recording::MutatorSet mutators{}; ///< rules applied before loading the recorded units
    /// True when the file says which mod was played, or that none was.
    bool names_mod{};
    /// Every record in the file, including those from before the battle.
    int total{};
    /// Unit-state records in the file.
    int states{};
    uint32_t last_tick{};
    /// Size of the largest record the battle takes.
    std::size_t largest{};
    /// Why the recording cannot be watched. Empty when it can.
    std::string problem;
    /// Set when `problem` is that the file is too large.
    recording::PastLimit past_limit{};
};

/// Reads one recording for watching.
///
/// @param path recorded game or relay log to watch
/// @return the readied watch; `problem` names why it cannot be watched
[[nodiscard]] Watch prepare_watch(const std::filesystem::path& path);

/// Seats the watcher and the recorded players of a network match.
///
/// The watcher is the local seat 0, has no units and sees the whole map. The
/// recorded players follow in id order, marked loaded at 100%. A player whose
/// setup block is not in the file takes the side whose commander the recorded
/// catalogue names and no other recorded player leads.
///
/// @param[in,out] game match whose sides are loaded
/// @param[in,out] info setup blocks, one for each seat
/// @param hooks roster services of the match
/// @param watch readied recording
/// @return why the players cannot be seated, empty when they are
[[nodiscard]] std::string seat_players(
    KingdomsGame& game,
    std::span<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info,
    const netgame::lobby::RosterHooks& hooks,
    const Watch& watch
);

/// Hands the battle each record once its tick has come.
class Playback {
  public:

    /// @param watch readied recording, which must outlive this playback
    explicit Playback(const Watch& watch) noexcept : watch_(&watch) {}

    /// Takes the next record due by a tick.
    ///
    /// @param tick tick the battle is on
    /// @param[out] packet receives the record's bytes; at least `Watch::largest` long
    /// @param[out] network receives the sender and the gift recipient or watcher
    /// @param watcher network id of the watcher's seat
    /// @return the record's size, or zero when no further record is due
    [[nodiscard]] std::size_t receive(
        uint32_t tick, std::span<uint8_t> packet, KingdomsNetSession& network, uint32_t watcher
    ) noexcept;

    /// Brings each player whose stream has ended up to the battle's tick. A
    /// network match otherwise slows down to wait for them.
    ///
    /// @param[in,out] game match the recorded players are seated in
    void release_ended_players(KingdomsGame& game) const noexcept;

    /// Takes the next player whose departure is due by a tick.
    ///
    /// @param tick tick the battle is on
    /// @return index in `Watch::seats` of the player who left, or -1 for none
    [[nodiscard]] int next_departure(uint32_t tick) noexcept;

    /// Passes records and departures already applied by a restored battle.
    ///
    /// A record stamped at tick N is applied by the step that arrives at N.
    /// Restoring that tick has applied every record and departure up to N, so
    /// the next step must not apply them again.
    ///
    /// @param tick the restored battle's tick
    void skip_through(uint32_t tick) noexcept;

    /// @return true once every record and departure has been taken
    [[nodiscard]] bool ended() const noexcept {
        return next_ == watch_->records.size() && next_departure_ == watch_->departures.size();
    }

    /// @return records taken so far
    [[nodiscard]] std::size_t taken() const noexcept { return next_; }

    /// @return the recording being played
    [[nodiscard]] const Watch& watch() const noexcept { return *watch_; }

  private:

    const Watch* watch_;
    std::size_t next_{};
    std::size_t next_departure_{};
};

} // namespace oa::kingdoms::session::demo
