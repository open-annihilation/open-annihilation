// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Export from the Library's Replays section, for whichever game is running:
// the dialog's folder and its chooser, the worker that measures the chosen
// recordings, and the write, a chunk a frame, of each file beside its place
// and then into it. A game says how one of its recordings becomes a file
// through an ExportMaker. Nothing here asks which game is running.
#pragma once

#include "oa/base/threads.hpp"
#include "oa/ui/library/export.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"
#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

struct SDL_Window;

namespace oa::ui::replay_shelf {

struct Exports;
struct ExportAsk;

/// One replay measured for export. `bytes` is the chosen format only.
/// The export worker never touches this vector: it publishes a result,
/// and the main thread moves that here.
struct HeldExport {
    std::string path{};
    std::string title{};
    bool unreadable{};
    bool ready{};
    bool written{};
    /// Why it could not be measured, for the log.
    std::string why{};
    /// `ExportFile::refusal`, `refused_size` and `refused_limit`.
    std::string refusal{};
    uint64_t refused_size{};
    uint64_t refused_limit{};
    uint64_t oademo_bytes{};
    uint64_t tad_bytes{};
    uint64_t tad_without_bytes{};
    bool names_cut{};
    bool status_cut{};
    bool wide_records{};
    bool mutators{};
    std::vector<std::string> mutator_ids{};
    std::vector<std::string> mutator_names{};
    /// `timeline.json` copied from the index on the main thread. Empty
    /// when the pass has not read this replay.
    std::string timeline{};
    /// `bytes` is a `.oademo`. Otherwise it is a `.tad`.
    bool held_oademo{};
    /// A held `.tad` kept Open Annihilation's own sectors.
    bool held_sectors{true};
    std::vector<uint8_t> bytes{};
    /// The replay is too long to hold (replay_data::long_replay): its
    /// sizes were measured a piece at a time, `bytes` stays empty, and
    /// Export has the worker write it from `long_file` a piece at a time.
    bool long_replay{};
    /// The long replay's file.
    std::filesystem::path long_file{};
};

/// One file the worker measured, or a measurement that was cancelled.
struct MeasuredExport {
    bool cancelled{};
    HeldExport held{};
};

/// Measures one replay, or makes the file the dialog now writes. Called on
/// the export's worker.
///
/// @param exports the export, for its progress and the format shown
/// @param generation the measurement, as export_stopped takes it
/// @param recordings the Recordings folder
/// @param path the replay, below Recordings
/// @param title the name the file is given
/// @param timeline the index's timeline; empty for none
/// @return the measurement
using MeasureExport = MeasuredExport (*)(
    Exports& exports,
    uint64_t generation,
    const std::filesystem::path& recordings,
    const std::string& path,
    const std::string& title,
    const std::string& timeline
);

/// Writes a replay held as `long_replay` over `ask.partial`, an empty file the
/// export made for it, a piece at a time. Called on the export's worker, which
/// removes a file not written.
///
/// @param exports the export, for its progress
/// @param generation the write, as export_stopped takes it
/// @param ask what to write and where
/// @return the file's record: `written` when `ask.partial` is whole
using WriteExport = HeldExport (*)(Exports& exports, uint64_t generation, const ExportAsk& ask);

/// How the running game's recordings become files.
struct ExportMaker {
    MeasureExport measure{}; ///< gives a replay's sizes, and may keep the file's bytes
    MeasureExport rebuild{}; ///< makes the bytes of another format; the sizes stay
    WriteExport write{};     ///< writes a replay whose bytes are not held
    /// The kinds of file the game writes, in a table that is never freed.
    std::span<const library::ExportKind> kinds{library::oademo_or_tad};
};

/// What the export worker is asked to measure.
struct ExportAsk {
    uint64_t generation{};
    ExportMaker maker{}; ///< how this game's files are made
    /// Replace the chosen bytes only. The sizes already on the dialog stay.
    bool rebuild{};
    std::filesystem::path recordings{};
    std::vector<std::string> paths{};
    std::vector<std::string> titles{};
    /// One timeline for each path, copied on the main thread. Empty when
    /// the index has none the export should carry.
    std::vector<std::string> timelines{};
    /// Write the first path's long replay to `partial`, a piece at a time,
    /// as a `.oademo` or a `.tad` (with Open Annihilation's sectors or not).
    bool write_long{};
    std::filesystem::path partial{};
    bool as_oademo{true};
    bool sectors{true};
};

/// A measurement the worker finished, for the main thread.
struct ExportResult {
    uint64_t generation{};
    bool rebuild{};
    /// A long replay's write: `held` holds its one file, written or not.
    bool write_long{};
    std::vector<HeldExport> held{};
};

/// The file the main thread is writing, one chunk a frame. It is not
/// assigned as a whole: the stream does not copy.
struct ExportJob {
    bool active{};
    int hold{};
    std::filesystem::path folder{};
    std::filesystem::path destination{};
    std::filesystem::path partial{};
    std::ofstream output{};
    bool opened{};
    std::size_t piece{};
    std::size_t offset{};
    uint32_t files_done{};
    uint32_t files_total{};
    bool as_oademo{true};
    bool sectors{true};
    std::string extension{};
    /// The worker was asked to write a long replay's file to `partial`.
    bool long_asked{};
    /// The worker has written it; it waits to be renamed into place.
    bool long_written{};
};

/// Takes the first free name in the job's folder and makes the empty `.part`
/// its file is written to: the stem, then " (2)", " (3)" and so on. A name whose
/// `.part` is there belongs to another export, which may still be writing it.
///
/// @param[in,out] job the job; `destination` and `partial` are set on success
/// @param stem the name, without an extension
/// @return the error; empty when the name is this job's
[[nodiscard]] std::error_code reserve_export_name(ExportJob& job, const std::string& stem);

/// The export under way, its worker and what it has measured.
struct Exports {
    /// Guards the export worker's request and its result. Never held together
    /// with the shelf's `mutex`.
    base::threads::Mutex mutex{};
    base::threads::ConditionVariable wake{};
    base::threads::Thread thread{};
    bool started{};
    bool stop{};
    bool pending{};
    ExportAsk ask{};
    std::optional<ExportResult> result{};
    /// The worker writes a long replay's `.part`, or has removed it. Only the worker
    /// removes it then, once it no longer writes, so its name stays taken until that.
    bool worker_has_partial{};
    /// Set to stop the measurement under way. Cleared when the worker takes
    /// the next request.
    std::atomic<bool> cancel{false};
    std::atomic<uint64_t> generation{0};
    std::atomic<bool> busy{false};
    /// The format the dialog is showing, copied each pump. The worker reads
    /// them just before it keeps a file's bytes.
    std::atomic<bool> want_oademo{true};
    std::atomic<bool> want_sectors{true};
    std::atomic<uint64_t> byte_done{0};
    std::atomic<uint64_t> byte_total{0};
    std::atomic<bool> compressing{false};
    std::atomic<uint64_t> progress_stamp{0};
    uint64_t progress_seen{};
    /// A rebuild was asked for and has not been published yet.
    bool rebuild_asked{};
    std::vector<HeldExport> held{};
    ExportJob job{};
    /// How the running game's files are made, as the export was opened with.
    ExportMaker maker{};
};

/// What the running game gives an export, filled for each call.
struct ExportGame {
    ExportMaker maker{}; ///< how its files are made
    /// Fills the section's rows again, after a replay was marked exported.
    std::function<void()> refill{};
    /// Shows a folder in the system's file manager.
    std::function<void(const std::filesystem::path& folder)> open_folder{};
    SDL_Window* window{}; ///< the window the folder dialog belongs to, or null
    bool unattended{};    ///< nobody answers a dialog of this run
};

/// Opens Export on the replays named, or on an empty offer. The dialog
/// opens before anything is read. A replay that cannot be read is marked
/// on the dialog, and is not offered as a write that failed.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param game how the game's files are made
/// @param paths the replays, below Recordings
void begin_export(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const ExportGame& game,
    const std::vector<std::string>& paths
);

/// Services an export: takes a measurement, then writes the next chunk
/// after the hold. Closing the dialog drops the partial file and keeps
/// what was already renamed into place.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param game fills the rows again once a replay is marked
/// @return true when the dialog changed
bool step_export(oa::ui::oa_layer::LibraryHost& host, const Source& source, const ExportGame& game);

/// Tells whether an export is measuring, writing or holding what it measured,
/// so that step_export has something to do.
///
/// @param host the Library's host
/// @return false once a closed dialog has been serviced
[[nodiscard]] bool export_open(const oa::ui::oa_layer::LibraryHost& host);

/// Tells whether the export's worker has been asked for something it has not finished.
///
/// @param host the Library's host
/// @return true until step_export finds its result
[[nodiscard]] bool export_waits(const oa::ui::oa_layer::LibraryHost& host);

/// Does what a press on Export, or in its dialog, asked for.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param game how the game's files are made and its folders shown
/// @param result the press
/// @return true when it was one of Export's actions
bool act_on_export(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const ExportGame& game,
    const oa::ui::library::ScreenResult& result
);

/// Tells whether a worker's measurement or write should stop.
///
/// @param exports the export
/// @param generation the measurement
/// @return true when a newer one has replaced it, or the player cancelled
[[nodiscard]] bool export_stopped(const Exports& exports, uint64_t generation);

/// Shows a measurement's progress. A cancelled measurement leaves the new one alone.
///
/// @param exports the export
/// @param generation the measurement this progress belongs to
/// @param done bytes taken
/// @param total bytes in the recording
void note_export_bytes(Exports& exports, uint64_t generation, uint64_t done, uint64_t total);

} // namespace oa::ui::replay_shelf
