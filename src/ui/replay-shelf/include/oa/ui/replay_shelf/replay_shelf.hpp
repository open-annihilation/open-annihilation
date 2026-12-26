// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's replay shelf, for whichever game is running: the index of a
// Recordings folder, the worker that reads the folder into it, the replays
// the player keeps or exported, and the rows the Replays section is given.
// The shelf hangs off the Library's one host (oa_layer::LibraryHost). A game
// says where its recordings are, what its settings say and what a row still
// needs through a Source. Nothing here asks which game is running.
#pragma once

#include "oa/base/threads.hpp"
#include "oa/data/replays/import.hpp"
#include "oa/data/replays/replays.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

struct SDL_Window;

namespace oa::ui::replay_shelf {

struct Exports;

/// Stops an export's worker, joining it, removes the file it had not finished
/// and frees the export (export.hpp).
///
/// @param exports the export; null frees nothing
void destroy_exports(Exports* exports) noexcept;

/// The Replays section's index, its marks and the worker that reads the folder.
struct Shelf {
    /// Guards every member down to `moves`.
    base::threads::Mutex mutex{};
    base::threads::ConditionVariable wake{}; ///< signalled when a read is due or the worker stops
    base::threads::Thread thread{};          ///< the worker, once started
    bool started{};                          ///< the worker was started
    bool stop{};                             ///< the worker stops at its next wait
    bool due{};                              ///< a read of the folder is asked for
    std::filesystem::path recordings{};      ///< the folder the next read reads
    bool load{true};                         ///< the next read loads the index file first
    /// Lists and reads the folder's files for the next read. None is `.oademo` and `.tad`.
    std::optional<oa::data::replays::ReplayReader> reader{};
    oa::data::replays::Index from{}; ///< the index the next read starts from
    bool scanning{};                 ///< a read is under way
    /// A replay opened from outside, copied on this worker. The main thread
    /// shows the notice once it has ended and no modal screen shows.
    bool import_due{};                         ///< an import is asked for
    std::filesystem::path import_recordings{}; ///< the Recordings folder it copies into
    std::filesystem::path import_source{};     ///< the file it reads
    /// Reads the file for the import. None takes `.oademo` and `.tad`.
    std::optional<oa::data::replays::ReplayReader> import_reader{};
    bool import_running{};                                        ///< an import is under way
    std::optional<oa::data::replays::ImportResult> import_done{}; ///< an import that ended
    std::vector<oa::data::replays::Replay> partial{}; ///< what the read under way has given so far
    std::size_t done{};                               ///< files the read under way has done
    std::size_t total{};                              ///< files it found
    std::optional<oa::data::replays::Index> result{}; ///< a read that ended, for the main thread
    uint64_t moves{};                                 ///< moves on whenever anything above changes
    /// Set as the shelf goes: a read stops before its next file.
    std::atomic<bool> cancel{false};

    // The main thread's own.
    oa::data::replays::Index index{}; ///< the last whole index
    bool listed{};                    ///< a read has ended at least once
    uint64_t moves_seen{};            ///< the worker's moves the model last took
    bool reading{};                   ///< the model shows a read under way
    std::size_t read{};               ///< how far it is, as the model shows it
    std::size_t to_read{};            ///< files it has to read, as the model shows it
    std::vector<oa::data::replays::Replay> rows_read{}; ///< the first read's rows so far
    /// The replays the player keeps, as `kept.json` holds them: read when the
    /// shelf first reads the folder, and saved at once when a mark changes,
    /// so a Keep pressed during a read is never lost.
    oa::data::replays::KeptMarks kept{};
    bool kept_loaded{}; ///< `kept` was read from the folder
    /// The read of kept.json failed. The bytes were set aside. A Delete writes
    /// a new file only after that, and never over the damaged one.
    bool kept_damaged{};
    /// kept.json was set aside this start. The consideration that sees it
    /// removes nothing.
    bool kept_set_aside{};
    /// Replays the player exported, as exported.json holds them.
    oa::data::replays::KeptMarks exported{};
    bool exported_loaded{};  ///< `exported` was read from the folder
    bool exported_damaged{}; ///< the read of exported.json failed
    /// Paths moved to the trash this start. A read that listed one before the
    /// move finished does not write it back into the index.
    std::vector<std::string> gone{};
    /// Export, its dialog's folder and its own worker, made when Export first opens.
    std::unique_ptr<Exports, void (*)(Exports*) noexcept> exports{nullptr, destroy_exports};
};

/// What a game says of one row once it has added what it knows.
enum class RowRead : uint8_t {
    unread,   ///< the game will read this file for its timeline and has not yet
    read,     ///< the game has read it, or tried and will not try again as things are
    left_out, ///< the game does not read this file: it is not part of the count
};

/// What the game that is running gives the shelf, filled for each call.
struct Source {
    /// The folder the game's replays are in. Empty when the player has no folder.
    std::filesystem::path recordings{};
    /// Lists and reads the game's own recordings, as LibraryFacts::replay_reader
    /// gives it. Without a `fill`, the folder's replays are `.oademo` and `.tad` files.
    oa::data::replays::ReplayReader reader{};
    bool recording_on{true}; ///< the player's setting records games
    /// How long recorded replays are kept, as the player's setting says.
    oa::data::replays::KeepSpan keep{oa::data::replays::KeepSpan::days_30};
    /// Gains where the trash left a copy of a file, when the system says. Null keeps none.
    std::vector<std::filesystem::path>* trash_left{};
    /// When not empty, no file is moved to the trash and this is the reason.
    std::string_view trash_refusal{};
    /// The game can read replays for their timelines in this build. False
    /// leaves the section's Reading… line off whatever the rows say.
    bool reads_timelines{};
    void* context{}; ///< passed to `row`
    /// Adds what the game knows of one row (its picture, its timeline, what
    /// it still needs) and says whether the game has read the file. Called
    /// once for each row of a fill, in the rows' order. Null leaves every row
    /// as the folder's read gave it, and out of the count.
    RowRead (*row)(void* context, oa::ui::library::ReplayRow& row){};
};

/// Returns the host's shelf, made at its first use.
///
/// The host frees it, stopping its worker first; a game that wants the
/// folder and the marks read afresh resets `host.replays`.
///
/// @param host the Library's host
/// @return the shelf
Shelf& shelf(oa::ui::oa_layer::LibraryHost& host);

/// Asks the worker for a read of the folder, and loads the marks first.
///
/// The shelf says it is reading from this call, not once the worker has
/// begun. The caller fills the rows afterwards.
///
/// @param host the Library's host
/// @param source the game's folder and settings
/// @return false when the worker could not start
bool scan(oa::ui::oa_layer::LibraryHost& host, const Source& source);

/// Takes what the worker has done since the last call.
///
/// A read that ended becomes the shelf's index, less the files the trash
/// took meanwhile; the marks follow files that moved, and the index and the
/// marks are saved in `source.recordings` when that is not empty. The caller
/// fills the rows afterwards.
///
/// @param host the Library's host
/// @param source the game's folder and settings
/// @return true when the worker had moved on
bool pump(oa::ui::oa_layer::LibraryHost& host, const Source& source);

/// Writes the Replays section's inputs from the shelf: the settings, how far
/// a read is, and a row for each replay with its marks and its local time.
///
/// @param host the Library's host
/// @param source the game's settings and what it adds to a row
/// @param[out] shown the inputs, replaced
void fill(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, oa::ui::library::ReplayInputs& shown
);

/// Marks replays kept, or no longer kept, and saves the marks at once.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param paths the replays, by their paths below Recordings
/// @param on true to keep them
/// @return true when a mark changed
bool keep(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const std::vector<std::string>& paths,
    bool on
);

/// What a delete did.
struct Removed {
    bool changed{};       ///< a file went, and its row with it
    std::size_t stayed{}; ///< files the trash left behind
    std::string reason{}; ///< the first reason the system gave; empty when it gave none
};

/// Moves replays to the trash and drops their rows, their index entries and
/// their marks.
///
/// @param host the Library's host
/// @param source the game's folder and its trash
/// @param paths the replays, by their paths below Recordings
/// @return what went and what stayed
Removed remove(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const std::vector<std::string>& paths
);

/// Tells whether a read is under way, asked for, or ended and not yet taken.
///
/// @param host the Library's host
/// @return true while the rows may still change
[[nodiscard]] bool reading(const oa::ui::oa_layer::LibraryHost& host);

/// Asks for one recording in the system's file dialog.
///
/// @param window the game's window
/// @param unattended true when nobody can answer the dialog
/// @param text the Library's words
/// @param extensions the recording types the game reads, separated by semicolons
/// @return the chosen file, or none on Cancel or when the dialog could not open
[[nodiscard]] std::optional<std::filesystem::path> pick_recording(
    SDL_Window* window, bool unattended, const library::TextHooks& text, const char* extensions
);

/// Asks the worker to copy a replay opened from outside into Recordings.
///
/// @param host the Library's host
/// @param recordings the Recordings folder
/// @param file the file to read
/// @param reader the game's own reader, as Source::reader gives it; none takes
///        `.oademo` and `.tad`
/// @return false when the worker could not start; nothing is then asked for
bool ask_import(
    oa::ui::oa_layer::LibraryHost& host,
    const std::filesystem::path& recordings,
    const std::filesystem::path& file,
    std::optional<oa::data::replays::ReplayReader> reader = std::nullopt
);

/// How an import stands.
struct ImportTaken {
    std::optional<oa::data::replays::ImportResult> done{}; ///< one that ended, taken
    bool busy{}; ///< one is asked for, running, or ended and left for later
};

/// Takes an import that ended.
///
/// @param host the Library's host
/// @param blocked the player cannot be told now: an ended import stays for a later call
/// @return the import, or whether one is still to come
ImportTaken take_import(oa::ui::oa_layer::LibraryHost& host, bool blocked);

/// Returns what the player is told of an import that ended.
///
/// @param result the import
/// @return why it was refused, or that the replay was added, in the language
///         shown; empty when a replay already there was selected
[[nodiscard]] std::string import_sentence(const oa::data::replays::ImportResult& result);

/// Writes a line of the Replays section's to standard error, which the log keeps.
///
/// @param line the line
void log(std::string_view line);

/// Splits a replay's path below Recordings into a path of the file system,
/// refusing one that would leave the folder.
///
/// @param recordings the Recordings folder
/// @param path the replay's path, '/' between folders, UTF-8
/// @return the file; none for a path that leaves Recordings
[[nodiscard]] std::optional<std::filesystem::path>
replay_file(const std::filesystem::path& recordings, std::string_view path);

/// The replay's path below Recordings, with '/' between folders.
///
/// @param recordings the Recordings folder
/// @param file the replay
/// @return that path; nothing when `file` is not inside the folder
[[nodiscard]] std::optional<std::string>
path_below(const std::filesystem::path& recordings, const std::filesystem::path& file);

/// Keeps where a Watch was left, so that the card offers Watch from there.
///
/// The place goes into the shelf's index once a read has ended, and else
/// into the index in the folder, which the next Library reads. A replay the
/// index does not hold is read from its file. A damaged index in the folder
/// is not written over.
///
/// @param host the Library's host
/// @param source the game's folder and its reader
/// @param path the replay, below Recordings
/// @param tick where it was left; nothing when that is not known
/// @param finished the replay had finished, so an earlier place is cleared
/// @return true when the shelf's index changed: the caller fills the rows afterwards
bool store_watched_place(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const std::string& path,
    const std::optional<uint32_t>& tick,
    bool finished
);

/// The replays the section shows: the whole index once a read has ended, the
/// rows read so far before.
///
/// @param shelf the shelf
/// @return the replays
[[nodiscard]] const std::vector<oa::data::replays::Replay>& shown_rows(const Shelf& shelf);

/// Finds a replay among the rows the section shows.
///
/// @param shelf the shelf
/// @param path the replay's path below Recordings
/// @return the replay; null when no row has the path
[[nodiscard]] const oa::data::replays::Replay*
shown_replay(const Shelf& shelf, std::string_view path);

/// A replay's place on the player's clock.
struct LocalWhen {
    int32_t day{};    ///< the local date, as day_number counts
    int32_t minute{}; ///< minutes into that day
};

/// Converts an instant to the player's local date and time.
///
/// @param seconds seconds since 1970 (UTC)
/// @return the local date and time; 1970-01-01 at midnight when the clock cannot say
[[nodiscard]] LocalWhen local_when(int64_t seconds);

/// Reads a whole file as text, or empty when it cannot be read.
///
/// @param file the file
/// @return the text
[[nodiscard]] std::string read_text_file(const std::filesystem::path& file);

/// Tells whether a mark file is missing while a damaged copy of it is kept.
///
/// A missing file with no damaged copy is a player who keeps nothing, and
/// is not this. A start that could not read the file set it aside.
///
/// @param file the mark file
/// @return true when the file is absent and `file.damaged` is there
[[nodiscard]] bool marks_waiting(const std::filesystem::path& file);

/// The bytes of every set-aside kept.json beside the live file.
///
/// @param folder the Recordings folder
/// @return each file's bytes; none when the folder has no such file
[[nodiscard]] std::vector<std::string> damaged_kept_texts(const std::filesystem::path& folder);

/// What setting a damaged kept.json aside still held.
struct KeptSalvage {
    bool saw{false};                      ///< the file was damaged or already set aside
    bool blocked{false};                  ///< it could not be set aside, so nothing is written
    oa::data::replays::KeptMarks marks{}; ///< every whole mark the bytes still held
};

/// Sets a damaged kept.json aside and keeps every whole mark in its text.
///
/// A file already set aside is read from those copies. Nothing is written
/// here: the caller saves once. A set-aside that fails writes nothing.
///
/// @param folder the Recordings folder
/// @param damaged `kept.json` is there and did not read
/// @param waiting `kept.json` is missing and a set-aside copy is there
/// @return the marks that were still whole
KeptSalvage salvage_kept_file(const std::filesystem::path& folder, bool damaged, bool waiting);

/// Marks a replay an export has just written, so the keep rule leaves it.
///
/// The mark is the recording and its path, in `exported.json`, written when
/// the exported file is in place. A file of marks that could not be read was
/// set aside when it was loaded. A later start has no `exported.json`, only
/// that set-aside copy. Nothing is written over either, and this export is
/// not marked.
///
/// @param[in,out] shelf the shelf; its exported marks gain the replay
/// @param folder the Recordings folder, which holds the marks
/// @param relative the replay's path below Recordings
/// @return true when the marks changed
bool mark_exported(Shelf& shelf, const std::filesystem::path& folder, std::string_view relative);

/// What moving one replay to the trash did.
struct TrashOutcome {
    bool gone{false};    ///< the file is no longer in Recordings
    std::string error{}; ///< why not, when it stayed
};

/// Moves one replay's file to the trash. Does not read it, or touch the index.
///
/// A file already gone counts as gone. A trash that refuses leaves the file.
/// The system is never asked to delete outright where it has a trash. A
/// symlink under Recordings is left where it is. The card is given only a
/// reason the system itself gave; this program's own reasons go to the log.
///
/// @param[in,out] trash_left where a trash copy went, when the system said
/// @param folder the Recordings folder
/// @param relative the replay's path below Recordings
/// @param refusal when non-empty, the move is not tried and this is the reason
/// @return whether the file is gone, and the reason the card may say
TrashOutcome move_one(
    std::vector<std::filesystem::path>& trash_left,
    const std::filesystem::path& folder,
    std::string_view relative,
    std::string_view refusal
);

/// Drops replays whose files have already gone from the index and the marks,
/// loading each once and saving each once.
///
/// @param shelf the shelf, when the Library has one; null works on the files alone
/// @param folder the Recordings folder
/// @param gone the replays that went
void drop_moved(
    Shelf* shelf,
    const std::filesystem::path& folder,
    std::span<const oa::data::replays::Replay> gone
);

} // namespace oa::ui::replay_shelf
