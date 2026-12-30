// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How far a copy of a game's files has come: how long is left, and how much
// of each part is copied.

#pragma once

#include "oa/app/game_files/content_copy.hpp"
#include "oa/ui/first_run/first_run.hpp"

#include <cstdint>
#include <deque>
#include <optional>
#include <utility>

namespace oa::app {

/// How long a copy still takes, from how fast it has gone lately.
///
/// Nothing is said for the first five seconds after the first byte, while the
/// speed is not steady. After that it is the speed over the last ten. How long
/// a place took to open is no part of it.
class CopyRate {
  public:

    /// Starts again, as when a copy begins or goes on after a pause.
    void start();

    /// Notes how much is copied.
    ///
    /// @param now_ns the time, in nanoseconds
    /// @param bytes_done what is copied so far
    void note(uint64_t now_ns, uint64_t bytes_done);

    /// Returns how long is left.
    ///
    /// @param now_ns the time, in nanoseconds
    /// @param bytes_total what is to be copied
    /// @return the seconds; nothing while the speed is not known or nothing moves
    [[nodiscard]] std::optional<uint32_t> seconds_left(uint64_t now_ns, uint64_t bytes_total) const;

  private:

    std::deque<std::pair<uint64_t, uint64_t>> notes_{}; ///< the times, and what was copied then
    uint64_t started_ns_{};                             ///< when the bytes began to move
};

/// Counts one report of a copy into the copying step: the whole copy's bar,
/// and the row of the part the new bytes belong to. A part is done when all
/// its own bytes are copied and another part's come, in whatever order the
/// place gives its files.
///
/// @param[in,out] view the copying step's progress
/// @param progress the report
/// @param bytes_before what the report before it said was copied
void count_copied(
    oa::ui::first_run::CopyView& view, const CopyProgress& progress, uint64_t bytes_before
);

/// Fills every bar once all the bytes are in place.
///
/// @param[in,out] view the copying step's progress
void fill_copied(oa::ui::first_run::CopyView& view);

} // namespace oa::app
