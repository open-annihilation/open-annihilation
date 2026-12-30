// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms recording's timeline: the same index a Total Annihilation
// recording writes, filled from the battle this game watches.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

namespace oa::ui::library {
struct Library;
struct ReplayRow;
} // namespace oa::ui::library

namespace oa::ui::replay_shelf {
struct Shelf;
enum class RowRead : uint8_t;
} // namespace oa::ui::replay_shelf

namespace oa::kingdoms::app {

struct Launch;
struct Runtime;

/// Reads `--replay-index` and makes the launch play that recording headless
/// to its last tick, so the run can write the timeline.
///
/// A relay log is imported first. `--output` is required. When both
/// `--play-demo` and `--replay-index` are set, the index pass is the one
/// that plays.
///
/// @param launch the start, after the command line has been read
/// @return an exit code when the pass stops here, or nothing when the run
///     goes on (including when no index was asked for)
[[nodiscard]] std::optional<int> prepare_replay_index(Launch& launch);

/// Arms the battle's picture to note what happens, and says which recording
/// is being read.
///
/// @param runtime the run, whose watch is ready and whose picture is the one
///     the battle will use
void arm_replay_index(Runtime& runtime);

/// Writes the timeline the notes collected. Empty when it was written.
///
/// The file is written even when the recording was cut short. Nothing is
/// written when the battle was never noted.
///
/// @param runtime the run, after the watched battle has stopped
/// @return why the file was not written; empty when it was
[[nodiscard]] std::string write_replay_index(Runtime& runtime);

/// Tells whether this build can start the hidden pass that writes a timeline.
///
/// @return true when a process can be started
[[nodiscard]] bool recording_index_spawns() noexcept;

/// Fills a shelf row from a timeline already stored for it.
///
/// @param row the row, whose replay may hold the timeline text
/// @return unread until a timeline is stored, then read
[[nodiscard]] oa::ui::replay_shelf::RowRead describe_recording_row(oa::ui::library::ReplayRow& row);

/// Starts or collects one index pass for the shelf. One recording at a time.
///
/// A finished pass stores the timeline on the shelf.
/// The caller fills the rows again when this returns true.
///
/// @param shelf the shelf's index
/// @param model the Library
/// @param library_open the Library is on the screen
/// @param in_match a match is running
/// @param runtime this run, for the folder, the mod and the preferences
/// @return true when a timeline was stored and the rows should be filled again
[[nodiscard]] bool pump_recording_index(
    oa::ui::replay_shelf::Shelf& shelf,
    const oa::ui::library::Library& model,
    bool library_open,
    bool in_match,
    const Runtime& runtime
);

/// Stops an index pass the shelf started, if one is still running.
void stop_recording_index();

} // namespace oa::kingdoms::app
