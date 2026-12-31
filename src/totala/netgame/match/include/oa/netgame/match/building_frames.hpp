// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/threads.hpp"
#include "oa/netgame/match/net_match.hpp"
#include "oa/netgame/match/session_lobby.hpp"

#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>

namespace oa::netgame::match {

/// The loading screen's network work while a match's world is built.
///
/// Every report notes how far every player has loaded
/// (net_match_read_building_progress) and, at the loading screen's pace
/// (loading_frame_due), runs net_match_building_frame.
///
/// The world is built in long steps, and a slow machine can spend minutes in
/// one. A session with the keep-alive flag drops a machine that answers no
/// ping for that long, so in such a session the same work also runs between
/// the reports, on a thread that the first report starts. Neither the
/// original game nor this engine sets the flag when it hosts, and without it
/// no thread starts. None starts either when servicing the connection reaches
/// beyond it (a check's own clock, another machine of this process, or an
/// overlay route), and the reports do the work alone when it cannot start.
///
/// Nothing else may use the connection while this lives. The destructor stops
/// the thread and waits for it.
class BuildingFrames {
  public:

    /// Prepares the work; nothing is sent yet.
    ///
    /// @param[in,out] connection The battle room's connection; outlives this.
    /// @param game The battle room's players; outlives this. The thread reads a copy.
    /// @param[in,out] pace When the loading screen's work last ran; outlives this.
    BuildingFrames(NetConnection& connection, const Game& game, LoadingPace& pace) noexcept
        : connection_(connection), game_(game), pace_(pace) {}

    /// Stops the thread and waits for it.
    ~BuildingFrames();

    BuildingFrames(const BuildingFrames&) = delete;
    BuildingFrames& operator=(const BuildingFrames&) = delete;

    /// Takes the loading screen's rows, and runs the work when it is due.
    ///
    /// @param rows The six loading-screen category percentages, 0..100 each.
    /// @return How far every player has loaded.
    BuildingProgress report(std::span<const uint8_t, load_progress_rows> rows) noexcept;

    /// Tells whether the thread runs. For the thread that reports.
    [[nodiscard]] bool runs_apart() const noexcept { return started_; }

  private:

    /// Runs the work until stop_ is set.
    ///
    /// @param[in,out] frames The BuildingFrames that started the thread.
    static void run(void* frames) noexcept;

    /// Starts the thread when the session needs it and it may service the connection.
    void start_apart() noexcept;

    NetConnection& connection_;
    const Game& game_;
    LoadingPace& pace_;
    /// The players as they stood when the thread started; null without a thread.
    std::unique_ptr<const Game> players_{};
    /// Guards the connection, pace_, rows_ and progress_.
    base::threads::Mutex mutex_{};
    std::array<uint8_t, load_progress_rows> rows_{};
    BuildingProgress progress_{};
    base::threads::Thread thread_{};
    std::atomic<bool> stop_{};
    bool reported_{}; ///< the first report has decided whether the thread runs
    bool started_{};  ///< the thread runs and is to be joined
};

} // namespace oa::netgame::match
