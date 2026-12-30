// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's replay shelf (replay_shelf.hpp): the worker that reads a
// Recordings folder into its index (oa/data/replays/replays.hpp), the marks
// of the replays the player keeps or exported, the rows the Replays section
// is given with their local day and time, Keep and Delete. KEEP marks
// replays in `kept.json`, by recording, which the index never holds. A file
// an export wrote marks its recording, so the keep rule leaves it.

#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/data/replays/interface_words.hpp"
#include "oa/data/replays/scratch_file.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/trash.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer/key_file_dialog.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <exception>
#include <fstream>
#include <iostream>
#include <system_error>
#include <utility>

namespace oa::ui::replay_shelf {

namespace fs = std::filesystem;
namespace library = oa::ui::library;
namespace replay_data = oa::data::replays;

namespace {

/// The words the log's lines start with.
constexpr std::string_view kLogPrefix = "open-annihilation: library: ";
/// Minutes in an hour.
constexpr int32_t kMinutesPerHour = 60;
/// The years struct tm counts from.
constexpr int32_t kTmYearBase = 1900;

} // namespace

void log(std::string_view line) {
    std::cerr << kLogPrefix << line << '\n';
}

LocalWhen local_when(int64_t seconds) {
    const auto instant = static_cast<std::time_t>(seconds);
    std::tm parts{};
#if defined(_WIN32)
    if (localtime_s(&parts, &instant) != 0)
        return {};
#else
    if (localtime_r(&instant, &parts) == nullptr)
        return {};
#endif
    LocalWhen when;
    when.day = replay_data::day_number(
        parts.tm_year + kTmYearBase,
        static_cast<uint32_t>(parts.tm_mon + 1),
        static_cast<uint32_t>(parts.tm_mday)
    );
    when.minute = parts.tm_hour * kMinutesPerHour + parts.tm_min;
    return when;
}

bool marks_waiting(const fs::path& file) {
    std::error_code failure;
    if (fs::exists(file, failure) || failure)
        return false;
    fs::path aside = file;
    aside += std::string(replay_data::damaged_ending);
    failure.clear();
    return fs::is_regular_file(aside, failure);
}

std::optional<fs::path> replay_file(const fs::path& recordings, std::string_view path) {
    fs::path file = recordings;
    std::size_t at = 0;
    while (at <= path.size()) {
        const std::size_t slash = path.find('/', at);
        const std::size_t end = slash == std::string_view::npos ? path.size() : slash;
        const std::string_view part = path.substr(at, end - at);
        if (part.empty() || part == "." || part == ".." ||
            part.find('\\') != std::string_view::npos || part.find(':') != std::string_view::npos)
            return std::nullopt;
        file /= platform::path_from_utf8(std::string(part));
        if (slash == std::string_view::npos)
            break;
        at = slash + 1;
    }
    return file;
}

std::string read_text_file(const fs::path& file) {
    std::error_code failure;
    const auto size = fs::file_size(file, failure);
    if (failure || size > 64ULL * 1024ULL * 1024ULL)
        return {};
    std::ifstream input(file, std::ios::binary);
    if (!input)
        return {};
    std::string text(static_cast<std::size_t>(size), '\0');
    input.read(text.data(), static_cast<std::streamsize>(text.size()));
    if (input.gcount() != static_cast<std::streamsize>(text.size()))
        return {};
    return text;
}

std::vector<std::string> damaged_kept_texts(const fs::path& folder) {
    std::vector<std::string> texts;
    std::error_code failure;
    const fs::directory_iterator end;
    fs::directory_iterator cursor(replay_data::kept_path(folder).parent_path(), failure);
    if (failure)
        return texts;
    const std::string prefix =
        std::string(replay_data::kept_name) + std::string(replay_data::damaged_ending);
    for (; cursor != end; cursor.increment(failure)) {
        if (failure)
            break;
        std::error_code kind;
        if (!cursor->is_regular_file(kind) || kind)
            continue;
        const std::string name = platform::path_to_utf8(cursor->path().filename());
        if (!name.starts_with(prefix))
            continue;
        std::string text = read_text_file(cursor->path());
        if (!text.empty())
            texts.push_back(std::move(text));
    }
    return texts;
}

namespace {

/// Joins the whole mark objects in each text.
///
/// @param texts the texts
/// @return the marks
replay_data::KeptMarks marks_from_texts(const std::vector<std::string>& texts) {
    replay_data::KeptMarks merged;
    for (const std::string& text : texts) {
        const replay_data::KeptMarks part = replay_data::salvage_kept(text);
        for (const replay_data::KeptMark& mark : part.marks) {
            replay_data::Replay replay;
            replay.sha256 = mark.sha256;
            replay.path = mark.path;
            replay_data::set_kept(merged, replay, true);
        }
    }
    return merged;
}

} // namespace

KeptSalvage salvage_kept_file(const fs::path& folder, bool damaged, bool waiting) {
    KeptSalvage out;
    if (!damaged && !waiting)
        return out;
    out.saw = true;
    if (damaged) {
        const fs::path file = replay_data::kept_path(folder);
        const std::string text = read_text_file(file);
        const std::optional<fs::path> aside = replay_data::set_aside(file);
        log(aside ? "the kept replays' file could not be read; it is kept as " +
                        platform::path_to_utf8(aside->filename())
                  : std::string("the kept replays' file could not be read"));
        out.marks = replay_data::salvage_kept(text);
        out.blocked = !aside;
        return out;
    }
    out.marks = marks_from_texts(damaged_kept_texts(folder));
    log("the kept replays' file was set aside; its marks were read from what was kept");
    return out;
}

namespace {

/// Reads the replays the player keeps, once, the first time the folder is read.
///
/// A `kept.json` that does not read is set aside. Every whole mark still in
/// its text is written to a new file, so those replays still show Kept. A
/// set-aside that fails writes nothing.
///
/// @param shelf the shelf
/// @param folder the Recordings folder
void load_kept_marks(Shelf& shelf, const fs::path& folder) {
    if (shelf.kept_loaded)
        return;
    shelf.kept_loaded = true;
    replay_data::KeptRead read = replay_data::read_kept(folder);
    const bool waiting = !read.damaged && marks_waiting(replay_data::kept_path(folder));
    if (!read.damaged && !waiting) {
        shelf.kept = std::move(read.kept);
        shelf.kept_damaged = false;
        return;
    }
    KeptSalvage salvaged = salvage_kept_file(folder, read.damaged, waiting);
    shelf.kept = std::move(salvaged.marks);
    shelf.kept_damaged = salvaged.blocked;
    shelf.kept_set_aside = !salvaged.blocked;
    if (salvaged.blocked || shelf.kept.marks.empty())
        return;
    if (!replay_data::save_kept(folder, shelf.kept))
        log("the kept replays could not be saved");
}

/// Reads the exported marks once, and sets a damaged file aside.
///
/// @param shelf the shelf
/// @param folder the Recordings folder
void load_exported_marks(Shelf& shelf, const fs::path& folder) {
    if (shelf.exported_loaded)
        return;
    shelf.exported_loaded = true;
    replay_data::ExportedRead read = replay_data::read_exported(folder);
    shelf.exported_damaged = read.damaged;
    if (read.damaged) {
        const std::optional<fs::path> aside =
            replay_data::set_aside(replay_data::exported_path(folder));
        log(aside ? "the exported replays' file could not be read; it is kept as " +
                        platform::path_to_utf8(aside->filename())
                  : std::string("the exported replays' file could not be read"));
    }
    shelf.exported = std::move(read.exported);
}

} // namespace

const std::vector<replay_data::Replay>& shown_rows(const Shelf& shelf) {
    return shelf.listed ? shelf.index.replays : shelf.rows_read;
}

const replay_data::Replay* shown_replay(const Shelf& shelf, std::string_view path) {
    for (const replay_data::Replay& replay : shown_rows(shelf))
        if (replay.path == path)
            return &replay;
    return nullptr;
}

bool mark_exported(Shelf& shelf, const fs::path& folder, std::string_view relative) {
    if (folder.empty() || relative.empty())
        return false;
    load_exported_marks(shelf, folder);
    if (shelf.exported_damaged)
        return false;
    // The set-aside copy is the only record of the marks. A new file would
    // end the hold, and the next consideration would move old replays.
    if (marks_waiting(replay_data::exported_path(folder)))
        return false;
    replay_data::Replay marked;
    if (const replay_data::Replay* shown = shown_replay(shelf, relative))
        marked = *shown;
    else
        marked.path = std::string(relative);
    if (marked.path.empty() && marked.sha256.empty())
        return false;
    if (!replay_data::set_exported(shelf.exported, marked, true))
        return false;
    if (!replay_data::save_exported(folder, shelf.exported))
        log("the exported replays could not be saved");
    log("exported " + marked.path);
    return true;
}

namespace {

/// Copies a timeline and a watched tick written while a read was running onto
/// that read's result, for a file the read did not open again.
///
/// @param[in,out] ended the read that ended
/// @param live the index the main thread holds
void keep_passed_index(replay_data::Index& ended, const replay_data::Index& live) {
    for (replay_data::Replay& replay : ended.replays) {
        const replay_data::Replay* prior = nullptr;
        for (const replay_data::Replay& have : live.replays) {
            if (have.path != replay.path)
                continue;
            prior = &have;
            break;
        }
        if (prior == nullptr || prior->size != replay.size || prior->modified != replay.modified ||
            prior->file != replay.file)
            continue;
        if (prior->timeline.has_value())
            replay.timeline = prior->timeline;
        if (prior->watched_tick.has_value())
            replay.watched_tick = prior->watched_tick;
        // A cleared stamp stays cleared. A refusal's stamp stays with the file.
        replay.read_stamp = prior->read_stamp;
    }
}

/// The worker: one read of the folder at a time, telling each replay as it
/// is done, until the shelf goes. An import asked for goes before a read, so
/// opening a replay does not wait for the folder.
///
/// @param argument the shelf
void replay_worker(void* argument) {
    auto& shelf = *static_cast<Shelf*>(argument);
    for (;;) {
        fs::path folder;
        bool load = false;
        std::optional<replay_data::ReplayReader> reader;
        replay_data::Index from;
        bool importing = false;
        fs::path import_folder;
        fs::path import_source;
        std::optional<replay_data::ReplayReader> import_reader;
        {
            base::threads::LockGuard guard(shelf.mutex);
            while (!shelf.stop && !shelf.due && !shelf.import_due)
                shelf.wake.wait(shelf.mutex);
            if (shelf.stop)
                return;
            if (shelf.import_due) {
                importing = true;
                shelf.import_due = false;
                shelf.import_running = true;
                import_folder = shelf.import_recordings;
                import_source = shelf.import_source;
                import_reader = shelf.import_reader;
                ++shelf.moves;
            } else {
                shelf.due = false;
                folder = shelf.recordings;
                load = shelf.load;
                reader = shelf.reader;
                shelf.load = false;
                from = std::move(shelf.from);
                shelf.from = {};
                shelf.scanning = true;
                shelf.partial.clear();
                shelf.done = 0;
                shelf.total = 0;
                ++shelf.moves;
            }
        }
        if (importing) {
            replay_data::ImportResult result;
            try {
                result = replay_data::import_replay(
                    import_folder, import_source, import_reader ? &*import_reader : nullptr
                );
            } catch (const std::exception& error) {
                result.ok = false;
                result.error = error.what();
                result.sentence = std::string(replay_data::file_unreadable);
            }
            base::threads::LockGuard guard(shelf.mutex);
            shelf.import_running = false;
            shelf.import_done = std::move(result);
            ++shelf.moves;
            continue;
        }
        replay_data::Index found;
        try {
            replay_data::remove_left_over_scratch_files(folder);
            if (load) {
                replay_data::IndexRead read = replay_data::read_index(folder);
                if (read.damaged) {
                    // The index is a cache, so the folder is read again; the
                    // file that did not read is kept beside it, not overwritten.
                    const std::optional<fs::path> aside =
                        replay_data::set_aside(replay_data::index_path(folder));
                    log(aside ? "the replays' index could not be read; it is kept as " +
                                    platform::path_to_utf8(aside->filename())
                              : std::string("the replays' index could not be read"));
                }
                from = std::move(read.index);
            }
            replay_data::ScanHooks hooks;
            hooks.context = &shelf;
            hooks.replay = [](void* context,
                              const replay_data::Replay& replay,
                              std::size_t done,
                              std::size_t total) {
                auto& self = *static_cast<Shelf*>(context);
                base::threads::LockGuard guard(self.mutex);
                self.partial.push_back(replay);
                self.done = done;
                self.total = total;
                ++self.moves;
            };
            hooks.stop = [](void* context) {
                auto& self = *static_cast<Shelf*>(context);
                return self.cancel.load();
            };
            found = replay_data::scan(folder, from, hooks, reader ? &*reader : nullptr);
        } catch (const std::exception& error) {
            log(std::string("the replays could not be read: ") + error.what());
        }
        base::threads::LockGuard guard(shelf.mutex);
        shelf.scanning = false;
        shelf.result = std::move(found);
        ++shelf.moves;
    }
}

/// Starts the shelf's worker. The caller holds the shelf's mutex.
///
/// @param shelf the shelf
/// @return false when the thread did not start
bool start_replay_worker(Shelf& shelf) {
    if (shelf.started)
        return true;
    if (!base::threads::start_thread(shelf.thread, replay_worker, &shelf)) {
        log("the replays' worker could not start");
        return false;
    }
    shelf.started = true;
    return true;
}

/// Drops one replay from an index's rows.
///
/// @param[in,out] rows the rows
/// @param relative the replay's path below Recordings
void drop_replay(std::vector<replay_data::Replay>& rows, std::string_view relative) {
    std::erase_if(rows, [&](const replay_data::Replay& replay) { return replay.path == relative; });
}

/// The index and the marks of one sweep, loaded once and saved once.
struct StoredBatch {
    std::vector<replay_data::Replay> listed{}; ///< the rows a mark is released against
    replay_data::Index index{};                ///< the index file's rows
    bool save_index{false};                    ///< `index` is the file, or the shelf's list
    bool index_dirty{false};                   ///< a row was dropped
    replay_data::KeptMarks kept{};
    bool kept_open{false};    ///< `kept` may be saved
    bool kept_blocked{false}; ///< a damaged file could not be set aside
    bool kept_dirty{false};
    replay_data::KeptMarks exported{};
    bool exported_open{false};
    bool exported_blocked{false};
    bool exported_dirty{false};
};

/// Loads the index and the marks once.
///
/// A damaged kept.json is set aside and its whole marks are kept. Nothing
/// is saved here.
///
/// @param shelf the shelf, when the Library has one; null otherwise
/// @param folder the Recordings folder
/// @return the batch
StoredBatch open_batch(Shelf* shelf, const fs::path& folder) {
    StoredBatch batch;
    if (shelf != nullptr && shelf->listed) {
        batch.listed = shelf->index.replays;
        batch.index = shelf->index;
        batch.save_index = true;
    } else {
        batch.index = replay_data::load_index(folder);
        batch.save_index = true;
        batch.listed =
            shelf != nullptr && !shelf->rows_read.empty() ? shelf->rows_read : batch.index.replays;
    }
    if (shelf != nullptr && shelf->kept_loaded && !shelf->kept_damaged) {
        batch.kept = shelf->kept;
        batch.kept_open = true;
    } else {
        const replay_data::KeptRead read = replay_data::read_kept(folder);
        if (read.damaged || marks_waiting(replay_data::kept_path(folder))) {
            const KeptSalvage salvaged = salvage_kept_file(folder, read.damaged, !read.damaged);
            batch.kept = salvaged.marks;
            batch.kept_blocked = salvaged.blocked;
            batch.kept_open = !salvaged.blocked;
            batch.kept_dirty = !salvaged.blocked && !batch.kept.marks.empty();
        } else {
            batch.kept = read.kept;
            batch.kept_open = true;
        }
    }
    if (shelf != nullptr && shelf->exported_loaded && !shelf->exported_damaged) {
        batch.exported = shelf->exported;
        batch.exported_open = true;
    } else {
        const replay_data::ExportedRead read = replay_data::read_exported(folder);
        if (!read.damaged) {
            batch.exported = read.exported;
            batch.exported_open = true;
        } else {
            const std::optional<fs::path> aside =
                replay_data::set_aside(replay_data::exported_path(folder));
            log(aside ? "the exported replays' file could not be read; it is kept as " +
                            platform::path_to_utf8(aside->filename())
                      : std::string("the exported replays' file could not be read"));
            if (!aside) {
                batch.exported_blocked = true;
            } else {
                batch.exported_open = true;
                batch.exported_dirty = true;
            }
        }
    }
    return batch;
}

/// The replay a path names, from the shelf or the batch, or the path alone.
///
/// @param shelf the shelf, when the Library has one; null otherwise
/// @param batch the index and the marks loaded for this sweep
/// @param relative the replay's path below Recordings
/// @return the replay; its path set and its identity empty when no row has it
replay_data::Replay
replay_for(const Shelf* shelf, const StoredBatch& batch, std::string_view relative) {
    if (shelf != nullptr)
        if (const replay_data::Replay* shown = shown_replay(*shelf, relative))
            return *shown;
    for (const replay_data::Replay& row : batch.listed)
        if (row.path == relative)
            return row;
    for (const replay_data::Replay& row : batch.index.replays)
        if (row.path == relative)
            return row;
    replay_data::Replay bare;
    bare.path = std::string(relative);
    return bare;
}

/// Drops a replay the trash took from the batch's index and its marks.
///
/// The marks are not saved here. Another listed file that still has the
/// recording keeps the mark.
///
/// @param[in,out] batch the index and the marks
/// @param shelf the shelf, when the Library has one; null otherwise
/// @param replay the replay that went
void note_moved(StoredBatch& batch, Shelf* shelf, const replay_data::Replay& replay) {
    if (batch.kept_open && !batch.kept_blocked &&
        replay_data::release_kept(batch.kept, batch.listed, replay))
        batch.kept_dirty = true;
    if (batch.exported_open && !batch.exported_blocked &&
        replay_data::release_kept(batch.exported, batch.listed, replay))
        batch.exported_dirty = true;
    const std::size_t before = batch.index.replays.size();
    drop_replay(batch.index.replays, replay.path);
    if (batch.index.replays.size() != before)
        batch.index_dirty = true;
    drop_replay(batch.listed, replay.path);
    if (shelf == nullptr)
        return;
    drop_replay(shelf->rows_read, replay.path);
    shelf->gone.emplace_back(replay.path);
}

/// Writes the batch's index and its marks, once, and copies them onto the shelf.
///
/// A damaged file that could not be set aside is not written over. While a
/// set-aside `exported.json` is the only copy, nothing is written in its
/// place: a new file would end the hold. An empty index that was never
/// stored is not created.
///
/// @param batch the index and the marks
/// @param shelf the shelf, when the Library has one; null otherwise
/// @param folder the Recordings folder
void commit_batch(StoredBatch& batch, Shelf* shelf, const fs::path& folder) {
    if (batch.save_index && batch.index_dirty) {
        std::error_code missing;
        if ((!batch.index.replays.empty() ||
             fs::exists(replay_data::index_path(folder), missing)) &&
            !replay_data::save_index(folder, batch.index))
            log("the replays' index could not be saved");
    }
    if (batch.kept_open && !batch.kept_blocked && batch.kept_dirty &&
        !replay_data::save_kept(folder, batch.kept))
        log("the kept replays could not be saved");
    if (batch.exported_open && !batch.exported_blocked && batch.exported_dirty &&
        !marks_waiting(replay_data::exported_path(folder)) &&
        !replay_data::save_exported(folder, batch.exported))
        log("the exported replays could not be saved");
    if (shelf == nullptr)
        return;
    if (shelf->listed && batch.index_dirty)
        shelf->index = batch.index;
    if (batch.kept_open && !batch.kept_blocked) {
        shelf->kept = batch.kept;
        shelf->kept_loaded = true;
        shelf->kept_damaged = false;
    }
    if (batch.exported_open && !batch.exported_blocked) {
        shelf->exported = batch.exported;
        shelf->exported_loaded = true;
        shelf->exported_damaged = false;
    }
}

/// Tells whether a file, or a folder between it and Recordings, is a symlink.
///
/// Recordings itself may be a symlink. Anything under it that is a symlink
/// is left where it is, so a folder turned into a link after the read cannot
/// lead the move outside Recordings.
///
/// @param recordings the Recordings folder
/// @param file the file replay_file built under it
/// @return true when the move must be refused
bool reached_through_link(const fs::path& recordings, const fs::path& file) {
    const fs::path relative = file.lexically_relative(recordings);
    fs::path walk = recordings;
    for (const fs::path& part : relative) {
        if (part.empty() || part == "." || part == "..")
            return true;
        walk /= part;
        std::error_code failure;
        const fs::file_status status = fs::symlink_status(walk, failure);
        if (!failure && fs::is_symlink(status))
            return true;
        if (failure || !fs::exists(status))
            return false;
    }
    return false;
}

/// Tells whether a reason is one this program wrote, rather than the system.
///
/// @param text the reason
/// @return true when the card must not say it
bool engine_reason(std::string_view text) {
    static constexpr std::string_view canned[] = {
        "the replay's path leaves Recordings",
        "it is reached through a link",
        "the trash did not take the file",
        "the trash could not take the file",
        "the trash could not be made",
        "the trash could not record the file",
        "the trash already holds this name",
        "this process has no home, so it has nowhere to keep the trash",
        "the file's path cannot be written",
        "the file is not there",
        "the file could not be deleted",
        "the Recycle Bin cannot take a file on this drive",
    };
    for (const std::string_view one : canned)
        if (text == one)
            return true;
    constexpr std::string_view coded = "the trash did not take the file (";
    return text.size() >= coded.size() && text.substr(0, coded.size()) == coded;
}

/// The reason the card may say: one the system gave, or none.
///
/// @param text the reason, as the move reported it
/// @return the reason; empty when it is this program's own, or there is none
std::string card_reason(std::string_view text) {
    if (text.empty() || engine_reason(text))
        return {};
    return std::string(text);
}

} // namespace

TrashOutcome move_one(
    std::vector<fs::path>& trash_left,
    const fs::path& folder,
    std::string_view relative,
    std::string_view refusal
) {
    const std::optional<fs::path> file = replay_file(folder, relative);
    if (!file) {
        log("cannot delete " + std::string(relative));
        return {false, card_reason("the replay's path leaves Recordings")};
    }
    if (reached_through_link(folder, *file)) {
        log("will not move " + std::string(relative) + ": it is reached through a link");
        return {false, card_reason("it is reached through a link")};
    }
    std::error_code failure;
    if (!fs::is_regular_file(*file, failure))
        return {true, {}};
    if (!refusal.empty()) {
        log("could not move " + std::string(relative) + " to the trash: " + std::string(refusal));
        return {false, card_reason(refusal)};
    }
    const platform::TrashMove moved = platform::move_to_trash(*file);
    if (!moved.moved) {
        const std::string reason =
            moved.error.empty() ? std::string("the trash did not take the file") : moved.error;
        log("could not move " + std::string(relative) + " to the trash: " + reason);
        return {false, card_reason(reason)};
    }
    if (!moved.kept_at.empty())
        trash_left.push_back(moved.kept_at);
    if (!moved.note_at.empty())
        trash_left.push_back(moved.note_at);
    log(std::string(moved.place == platform::TrashPlace::deleted ? "deleted " : "trashed ") +
        std::string(relative));
    return {true, {}};
}

namespace {

/// Stops a shelf's worker, joining it, and frees the shelf.
///
/// @param shelf the shelf; null frees nothing
void destroy_shelf(Shelf* shelf) noexcept {
    if (shelf == nullptr)
        return;
    bool join = false;
    {
        base::threads::LockGuard guard(shelf->mutex);
        shelf->stop = true;
        join = shelf->started;
    }
    shelf->cancel.store(true);
    shelf->wake.notify_all();
    if (join)
        base::threads::join_thread(shelf->thread);
    delete shelf;
}

} // namespace

std::optional<std::string> path_below(const fs::path& recordings, const fs::path& file) {
    const fs::path relative = file.lexically_relative(recordings);
    std::string path;
    bool any = false;
    for (const fs::path& part : relative) {
        const std::string name = oa::platform::path_to_utf8(part);
        if (name.empty() || name == "." || name == "..")
            return std::nullopt;
        if (any)
            path.push_back('/');
        path += name;
        any = true;
    }
    if (!any)
        return std::nullopt;
    return path;
}

namespace {

/// Writes where a replay was left onto one index entry. A missing entry is
/// read from the file, so a later scan keeps the tick. A damaged index is
/// not this function's concern: the caller does not hand one over.
///
/// @param index the index
/// @param source the game's folder and its reader
/// @param path the replay, below Recordings
/// @param tick where it was left; nothing when it had finished
/// @param finished the replay had finished, so an earlier tick is cleared
/// @return true when an entry changed
bool place_in_index(
    replay_data::Index& index,
    const Source& source,
    const std::string& path,
    const std::optional<uint32_t>& tick,
    bool finished
) {
    bool found = false;
    for (replay_data::Replay& replay : index.replays) {
        if (replay.path != path)
            continue;
        found = true;
        if (finished) {
            if (!replay.watched_tick.has_value())
                return false;
            replay.watched_tick.reset();
            return true;
        }
        if (!tick.has_value() || (replay.watched_tick.has_value() && *replay.watched_tick == *tick))
            return false;
        replay.watched_tick = *tick;
        return true;
    }
    if (found || finished || !tick.has_value())
        return false;
    replay_data::Replay replay = replay_data::read_file(
        source.recordings, path, source.reader.fill != nullptr ? &source.reader : nullptr
    );
    if (!replay.damage.empty())
        return false;
    replay.watched_tick = *tick;
    index.replays.push_back(std::move(replay));
    std::sort(
        index.replays.begin(),
        index.replays.end(),
        [](const replay_data::Replay& earlier, const replay_data::Replay& later) {
            return earlier.path < later.path;
        }
    );
    return true;
}

} // namespace

bool store_watched_place(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const std::string& path,
    const std::optional<uint32_t>& tick,
    bool finished
) {
    const fs::path& folder = source.recordings;
    if (folder.empty())
        return false;
    const auto save = [&](const replay_data::Index& index) {
        if (!replay_data::save_index(folder, index))
            log("the replays' index could not be saved");
        else if (finished)
            log("left " + path + " at the end");
        else if (tick.has_value())
            log("left " + path + " at " + std::to_string(*tick));
    };
    if (host.replays && host.replays->listed) {
        if (!place_in_index(host.replays->index, source, path, tick, finished))
            return false;
        save(host.replays->index);
        return true;
    }
    const replay_data::IndexRead read = replay_data::read_index(folder);
    if (read.damaged)
        return false;
    replay_data::Index stored = read.index;
    if (place_in_index(stored, source, path, tick, finished))
        save(stored);
    return false;
}

Shelf& shelf(oa::ui::oa_layer::LibraryHost& host) {
    if (!host.replays)
        host.replays = {new Shelf(), destroy_shelf};
    return *host.replays;
}

bool scan(oa::ui::oa_layer::LibraryHost& host, const Source& source) {
    Shelf& shelf = replay_shelf::shelf(host);
    const fs::path& folder = source.recordings;
    load_kept_marks(shelf, folder);
    load_exported_marks(shelf, folder);
    {
        base::threads::LockGuard guard(shelf.mutex);
        shelf.recordings = folder;
        shelf.reader.reset();
        if (source.reader.fill != nullptr)
            shelf.reader = source.reader;
        shelf.from = shelf.index;
        shelf.due = true;
        if (!start_replay_worker(shelf)) {
            shelf.due = false;
            return false;
        }
    }
    shelf.wake.notify_all();
    // The section says that it is reading from the moment the Library opens,
    // not once the worker has begun: no "No replays yet." while the folder is read.
    shelf.reading = true;
    return true;
}

bool pump(oa::ui::oa_layer::LibraryHost& host, const Source& source) {
    if (!host.replays)
        return false;
    Shelf& shelf = *host.replays;
    bool moved = false;
    std::optional<replay_data::Index> ended;
    {
        base::threads::LockGuard guard(shelf.mutex);
        moved = shelf.moves != shelf.moves_seen;
        if (moved) {
            shelf.moves_seen = shelf.moves;
            if (shelf.result) {
                ended = std::move(shelf.result);
                shelf.result.reset();
            }
            shelf.reading = shelf.scanning || shelf.due;
            shelf.read = shelf.done;
            shelf.to_read = shelf.total;
            // Until a read has ended once, the rows show as they are read.
            if (!shelf.listed)
                shelf.rows_read = shelf.partial;
        }
    }
    if (!moved)
        return false;
    if (!shelf.gone.empty()) {
        const auto trashed = [&](const replay_data::Replay& replay) {
            return std::find(shelf.gone.begin(), shelf.gone.end(), replay.path) != shelf.gone.end();
        };
        std::erase_if(shelf.rows_read, trashed);
        if (ended)
            std::erase_if(ended->replays, trashed);
    }
    if (!ended)
        return true;
    // A timeline or a watched tick written while this read ran stays on a
    // file the read did not open again.
    keep_passed_index(*ended, shelf.index);
    shelf.index = std::move(*ended);
    shelf.listed = true;
    shelf.rows_read.clear();
    if (source.recordings.empty())
        return true;
    const fs::path& folder = source.recordings;
    // A kept replay that moved or was renamed keeps its mark; the mark's
    // path follows it.
    if (!shelf.kept_damaged && replay_data::apply_kept(shelf.kept, shelf.index.replays) &&
        !replay_data::save_kept(folder, shelf.kept))
        log("the kept replays could not be saved");
    if (!shelf.exported_damaged &&
        replay_data::apply_exported(shelf.exported, shelf.index.replays) &&
        !replay_data::save_exported(folder, shelf.exported))
        log("the exported replays could not be saved");
    std::error_code missing;
    // An empty folder that was never made keeps no index; any other is saved.
    if ((!shelf.index.replays.empty() || fs::exists(replay_data::index_path(folder), missing)) &&
        !replay_data::save_index(folder, shelf.index))
        log("the replays' index could not be saved");
    return true;
}

void fill(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, oa::ui::library::ReplayInputs& shown
) {
    shown = {};
    shown.kinds = replay_data::registered_kinds();
    shown.today = local_when(static_cast<int64_t>(std::time(nullptr))).day;
    shown.recording_on = source.recording_on;
    shown.keep_forever = source.keep == replay_data::KeepSpan::forever;
    if (const std::optional<int32_t> days = replay_data::keep_span_days(source.keep))
        shown.keep_days = *days;
    if (!host.replays)
        return;
    const Shelf& shelf = *host.replays;
    shown.reading = shelf.reading;
    shown.read = shelf.read;
    shown.total = shelf.to_read;
    const std::vector<replay_data::Replay>& rows = shown_rows(shelf);
    shown.rows.reserve(rows.size());
    std::size_t index_done = 0;
    std::size_t index_total = 0;
    for (const replay_data::Replay& replay : rows) {
        library::ReplayRow row;
        row.replay = replay;
        row.replay.kept = replay_data::is_kept(shelf.kept, replay);
        // The marks are what an export wrote. A row's own flag is set when a
        // read ends, so a replay exported while the list is open would not
        // say so until the next read.
        row.replay.exported = replay_data::is_kept(shelf.exported, replay);
        const LocalWhen when = local_when(replay.recorded);
        row.day = when.day;
        row.minute = when.minute;
        const RowRead state =
            source.row != nullptr ? source.row(source.context, row) : RowRead::left_out;
        if (state != RowRead::left_out) {
            ++index_total;
            if (state == RowRead::read)
                ++index_done;
        }
        shown.rows.push_back(std::move(row));
    }
    shown.index_done = index_done;
    shown.index_total = index_total;
    shown.indexing = source.reads_timelines && index_done < index_total;
}

bool keep(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const std::vector<std::string>& paths,
    bool on
) {
    Shelf& shelf = replay_shelf::shelf(host);
    const fs::path& folder = source.recordings;
    load_kept_marks(shelf, folder);
    // The marks are the replays' own, by recording, in a file that no change
    // to the index touches, and are saved at once: a Keep pressed while the
    // folder is still being read is kept, whatever the Library does next.
    bool changed = false;
    for (const std::string& path : paths)
        if (const replay_data::Replay* replay = shown_replay(shelf, path))
            changed = replay_data::set_kept(shelf.kept, *replay, on) || changed;
    if (!changed)
        return false;
    if (!replay_data::save_kept(folder, shelf.kept))
        log("the kept replays could not be saved");
    log(std::string(on ? "kept " : "no longer keeping ") + std::to_string(paths.size()) +
        " replays");
    return true;
}

Removed remove(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const std::vector<std::string>& paths
) {
    Shelf* shelf = host.replays.get();
    const fs::path& folder = source.recordings;
    std::vector<fs::path> unkept;
    std::vector<fs::path>& trash_left = source.trash_left != nullptr ? *source.trash_left : unkept;
    StoredBatch batch = open_batch(shelf, folder);
    Removed removed;
    for (const std::string& relative : paths) {
        const replay_data::Replay replay = replay_for(shelf, batch, relative);
        const TrashOutcome outcome = move_one(trash_left, folder, relative, source.trash_refusal);
        if (!outcome.gone) {
            ++removed.stayed;
            if (removed.reason.empty())
                removed.reason = outcome.error;
            continue;
        }
        removed.changed = true;
        note_moved(batch, shelf, replay);
    }
    if (removed.changed || batch.kept_dirty || batch.exported_dirty || batch.index_dirty)
        commit_batch(batch, shelf, folder);
    return removed;
}

void drop_moved(Shelf* shelf, const fs::path& folder, std::span<const replay_data::Replay> gone) {
    StoredBatch batch = open_batch(shelf, folder);
    for (const replay_data::Replay& replay : gone)
        note_moved(batch, shelf, replay);
    commit_batch(batch, shelf, folder);
}

bool reading(const oa::ui::oa_layer::LibraryHost& host) {
    if (!host.replays)
        return false;
    Shelf& shelf = *host.replays;
    base::threads::LockGuard guard(shelf.mutex);
    return shelf.scanning || shelf.due || shelf.result.has_value() ||
           shelf.moves != shelf.moves_seen;
}

std::optional<fs::path> pick_recording(
    SDL_Window* window, bool unattended, const library::TextHooks& text, const char* extensions
) {
    if (oa_layer::key_file_dialog_unanswered(unattended, window))
        return std::nullopt;
    const std::array<SDL_DialogFileFilter, 1> filters{{{"Replay", extensions}}};
    oa_layer::FileQuestion question;
    question.title = library::action_text(library::Action::open_replay_file, text);
    question.filters = filters;
    const auto picked = oa_layer::pick_file(window, question);
    if (picked.failed)
        log("no file dialog: " + picked.error);
    if (picked.failed || picked.cancelled)
        return std::nullopt;
    return picked.path;
}

bool ask_import(
    oa::ui::oa_layer::LibraryHost& host,
    const fs::path& recordings,
    const fs::path& file,
    std::optional<replay_data::ReplayReader> reader
) {
    Shelf& shelf = replay_shelf::shelf(host);
    {
        base::threads::LockGuard guard(shelf.mutex);
        shelf.import_recordings = recordings;
        shelf.import_source = file;
        shelf.import_reader = std::move(reader);
        shelf.import_due = true;
        if (!start_replay_worker(shelf)) {
            shelf.import_due = false;
            return false;
        }
    }
    shelf.wake.notify_all();
    return true;
}

ImportTaken take_import(oa::ui::oa_layer::LibraryHost& host, bool blocked) {
    ImportTaken taken;
    if (!host.replays)
        return taken;
    Shelf& shelf = *host.replays;
    base::threads::LockGuard guard(shelf.mutex);
    if (shelf.import_done && !blocked) {
        taken.done = std::move(*shelf.import_done);
        shelf.import_done.reset();
    } else if (shelf.import_running || shelf.import_due || shelf.import_done) {
        taken.busy = true;
    }
    return taken;
}

std::string import_sentence(const replay_data::ImportResult& result) {
    if (result.ok && !result.copied)
        return {};
    if (result.refused_limit != 0)
        return library::refusal_text(
            result.sentence,
            result.refused_size,
            result.refused_limit,
            {nullptr, [](void*, std::string_view english) {
                 return oa::data::languages::interface_text(english);
             }}
        );
    std::string text(
        oa::data::languages::interface_text(
            result.ok ? replay_data::added_to_replays : std::string_view(result.sentence)
        )
    );
    const std::string_view field = result.ok ? "{title}" : "{version}";
    const std::string& value = result.ok ? result.title : result.version;
    if (const std::size_t at = text.find(field); at != std::string::npos && !value.empty())
        text.replace(at, field.size(), value);
    return text;
}

} // namespace oa::ui::replay_shelf
