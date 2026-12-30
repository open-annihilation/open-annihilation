// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Export from the Library's Replays section (export.hpp). The dialog opens
// at once and each replay is measured on the export's own worker. The file
// is then written beside its place, a chunk a frame here or a piece at a
// time on the worker, and renamed into place when it is whole. A file that
// was written marks its recording, so the keep rule leaves it.

#include "oa/ui/replay_shelf/export.hpp"

#include "oa/base/text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/ui/folder_chooser.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/replays.hpp"
#include "oa/ui/library/text.hpp"
#include "oa/ui/oa_layer/key_file_dialog.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <system_error>
#include <tuple>
#include <utility>

namespace oa::ui::replay_shelf {

namespace fs = std::filesystem;
namespace library = oa::ui::library;
namespace replay_data = oa::data::replays;
namespace chooser = oa::ui::folder_chooser;
namespace installs = oa::platform::game_installs;

namespace {

/// Frames an export waits, after it is asked for, before the first byte is written.
constexpr int export_hold_frames = 2;
/// Bytes of one export written on a single frame, and the piece a watched
/// compression stops on.
constexpr std::size_t export_chunk_bytes = 256U * 1024U;

/// The folder an export starts in.
struct DownloadsFolder {
    fs::path path{};
    /// The system named a Downloads folder and it is a directory.
    bool system{};
};

/// The system's Downloads folder, or the player's own folder when the system
/// names none or the named path is not a directory.
///
/// @param user_folder the player's own folder
/// @return the folder, and whether it is the system's
DownloadsFolder downloads_folder(const fs::path& user_folder) {
    DownloadsFolder folder;
    folder.path = user_folder;
    const char* named = SDL_GetUserFolder(SDL_FOLDER_DOWNLOADS);
    if (named == nullptr || named[0] == '\0')
        return folder;
    const fs::path candidate = oa::platform::path_from_utf8(named);
    std::error_code failed;
    if (candidate.empty() || !fs::is_directory(candidate, failed) || failed)
        return folder;
    folder.path = candidate;
    folder.system = true;
    return folder;
}

/// Tells whether two folders are the same directory.
///
/// @param left one folder
/// @param right the other
/// @return true when both name a directory and it is the same one
bool same_folder(const fs::path& left, const fs::path& right) {
    std::error_code failed;
    const fs::path left_real = fs::weakly_canonical(left, failed);
    if (failed)
        return false;
    const fs::path right_real = fs::weakly_canonical(right, failed);
    if (failed)
        return false;
    return left_real == right_real;
}

/// Drops a trailing `.oademo` or `.tad`, ignoring the case of ASCII letters.
///
/// @param name a file name or a title taken from one
/// @param own the endings of the running game's own recordings, dropped too
/// @return the name without that ending
std::string strip_replay_extension(std::string name, const std::vector<std::string>& own = {}) {
    const auto dropped = [&name](std::string_view ending) {
        if (ending.empty() || name.size() < ending.size())
            return false;
        const std::size_t kept = name.size() - ending.size();
        if (!oa::base::text::iequals(std::string_view(name).substr(kept), ending))
            return false;
        name.resize(kept);
        return true;
    };
    if (!dropped(".oademo") && !dropped(".tad"))
        std::ignore = std::any_of(own.begin(), own.end(), dropped);
    return name;
}

/// The error from the call just made. A library that leaves errno at 0
/// still reports a failure, as an I/O error.
///
/// @return the error; never a default-constructed code
std::error_code capture_errno() {
    const int saved = errno;
    errno = 0;
    if (saved == 0)
        return std::make_error_code(std::errc::io_error);
    return {saved, std::generic_category()};
}

/// Removes a partial export. A missing file is not a failure.
///
/// @param partial the `.part` file
void remove_partial(const fs::path& partial) {
    if (partial.empty())
        return;
    std::error_code failed;
    fs::remove(partial, failed);
}

} // namespace

std::error_code reserve_export_name(ExportJob& job, const std::string& stem) {
    for (int copy = 1; copy < 10000; ++copy) {
        const std::string name =
            (copy == 1 ? stem : stem + " (" + std::to_string(copy) + ")") + job.extension;
        const fs::path file = job.folder / oa::platform::path_from_utf8(name);
        const fs::path partial = job.folder / oa::platform::path_from_utf8(name + ".part");
        const auto taken = [&file] {
            std::error_code failed;
            return fs::exists(file, failed) || failed;
        };
        if (taken())
            continue;
        errno = 0;
        std::FILE* const made = oa::platform::open_file(partial, "wx");
        if (made == nullptr) {
            const std::error_code failed = capture_errno();
            if (failed == std::errc::file_exists)
                continue;
            return failed;
        }
        std::fclose(made);
        // The export that had the name may have finished its file since.
        if (taken()) {
            remove_partial(partial);
            continue;
        }
        job.destination = file;
        job.partial = partial;
        return {};
    }
    return std::make_error_code(std::errc::file_exists);
}

namespace {

/// Closes the job's stream and removes its partial file. The bytes already
/// renamed into place stay.
///
/// @param[in,out] job the job
void close_export_output(ExportJob& job) {
    if (job.output.is_open())
        job.output.close();
    job.output.clear();
    remove_partial(job.partial);
    job.partial.clear();
    job.destination.clear();
    job.opened = false;
    job.offset = 0;
    job.long_asked = false;
    job.long_written = false;
}

/// Drops a job's stream and its fields without assigning the job.
///
/// @param[in,out] job the job
void reset_export_job(ExportJob& job) {
    close_export_output(job);
    job.active = false;
    job.hold = 0;
    job.folder.clear();
    job.piece = 0;
    job.files_done = 0;
    job.files_total = 0;
    job.as_oademo = true;
    job.sectors = true;
    job.extension.clear();
}

/// Stops the worker, and forgets the replays measured and how far the last write came.
///
/// @param[in,out] exports the shelf's exports
void forget_export(Exports& exports) {
    {
        base::threads::LockGuard guard(exports.mutex);
        exports.cancel.store(true);
        exports.pending = false;
        exports.result.reset();
        if (exports.worker_has_partial)
            exports.job.partial.clear();
    }
    reset_export_job(exports.job);
    exports.held.clear();
    exports.rebuild_asked = false;
    exports.byte_done.store(0);
    exports.byte_total.store(0);
    exports.compressing.store(false);
    exports.progress_seen = exports.progress_stamp.load();
}

/// Writes the next piece of an export, at most one chunk.
///
/// The first call opens the `.part` that reserve_export_name made. The last call
/// closes that file and renames it into place. A failure removes the `.part`. An
/// empty code is a chunk that was written, whether or not the file is finished:
/// `offset` then says how far the bytes have gone, and it stays at the end
/// when the rename has happened.
///
/// @param[in,out] job the job; `partial` and `destination` are set before the first call
/// @param bytes the file
/// @return the error; empty when this chunk was written
std::error_code write_export_chunk(ExportJob& job, const std::vector<uint8_t>& bytes) {
    if (job.destination.empty())
        return std::make_error_code(std::errc::io_error);
    if (!job.opened) {
        job.offset = 0;
        job.output.clear();
        errno = 0;
        job.output.open(job.partial, std::ios::binary | std::ios::trunc);
        if (!job.output) {
            const std::error_code failed = capture_errno();
            job.output.clear();
            remove_partial(job.partial);
            job.partial.clear();
            return failed;
        }
        job.opened = true;
    }
    if (job.offset > bytes.size())
        return std::make_error_code(std::errc::io_error);
    const std::size_t left = bytes.size() - job.offset;
    const std::size_t take = std::min(left, export_chunk_bytes);
    if (take > 0) {
        errno = 0;
        job.output.write(
            reinterpret_cast<const char*>(bytes.data() + job.offset),
            static_cast<std::streamsize>(take)
        );
        if (!job.output) {
            const std::error_code failed = capture_errno();
            job.output.close();
            job.output.clear();
            remove_partial(job.partial);
            job.partial.clear();
            job.opened = false;
            job.offset = 0;
            return failed;
        }
        job.offset += take;
    }
    if (job.offset < bytes.size())
        return {};
    errno = 0;
    job.output.close();
    if (job.output.fail()) {
        const std::error_code failed = capture_errno();
        job.output.clear();
        remove_partial(job.partial);
        job.partial.clear();
        job.opened = false;
        job.offset = 0;
        return failed;
    }
    std::error_code renamed;
    fs::rename(job.partial, job.destination, renamed);
    if (renamed) {
        remove_partial(job.partial);
        job.partial.clear();
        job.opened = false;
        job.offset = 0;
        job.destination.clear();
        return renamed;
    }
    job.partial.clear();
    job.opened = false;
    job.destination.clear();
    return {};
}

/// Moves a long replay's file, which the worker wrote to the job's `.part`,
/// into place. A failure removes the `.part`.
///
/// @param[in,out] job the job; `partial` and `destination` are set
/// @return the error; empty when the file is in place
std::error_code place_long_export(ExportJob& job) {
    std::error_code renamed;
    fs::rename(job.partial, job.destination, renamed);
    if (renamed)
        remove_partial(job.partial);
    job.partial.clear();
    job.destination.clear();
    job.opened = false;
    job.offset = 0;
    job.long_asked = false;
    job.long_written = false;
    return renamed;
}

/// The folder as the dialog shows it.
///
/// @param model the Library
/// @return Downloads, the label, or the path when neither is set
std::string export_problem_folder(const library::Library& model) {
    const library::ExportDialog& dialog = model.export_dialog;
    if (dialog.folder_is_downloads)
        return std::string(library::shown(model.text, library::words::export_downloads));
    if (!dialog.folder_label.empty())
        return dialog.folder_label;
    return dialog.folder;
}

/// The sentence a failed write shows. A full disk and a folder that cannot
/// be written name themselves; anything else keeps the general sentence.
/// Some files already written are counted in front of it.
///
/// @param model the Library
/// @param code why the write failed
/// @param done files already renamed into place
/// @param total files the export was asked to write
/// @return the sentence, already looked up
std::string export_problem_sentence(
    const library::Library& model, const std::error_code& code, uint32_t done, uint32_t total
) {
    const std::string folder = export_problem_folder(model);
    std::string reason;
    if (code == std::errc::no_space_on_device)
        reason = library::filled(model.text, library::words::export_no_room, {{"folder", folder}});
    else if (
        code == std::errc::permission_denied || code == std::errc::read_only_file_system ||
        code == std::errc::operation_not_permitted
    )
        reason =
            library::filled(model.text, library::words::export_cannot_write, {{"folder", folder}});
    else
        reason = std::string(library::shown(model.text, library::words::export_failed));
    if (done > 0 && total > 0 && done < total) {
        const std::string saved = library::filled(
            model.text,
            library::words::export_saved_some,
            {{"done", std::to_string(done)}, {"total", std::to_string(total)}}
        );
        return saved + " " + reason;
    }
    return reason;
}

/// The sentence the player sees when an export cannot be written.
///
/// @param model the Library
/// @return the sentence, already looked up
std::string export_failed_sentence(const library::Library& model) {
    return std::string(library::shown(model.text, library::words::export_failed));
}

/// The name the dialog shows for a folder. Downloads is the catalogue's word,
/// which the screen looks up from the flag, so this is empty then.
///
/// @param folder the folder
/// @param downloads the folder is the system's Downloads folder
/// @return the folder's own name, or its path when it has none
std::string export_folder_label(const fs::path& folder, bool downloads) {
    if (downloads)
        return {};
    const std::string name = oa::platform::path_to_utf8(folder.filename());
    if (!name.empty())
        return name;
    return oa::platform::path_to_utf8(folder);
}

/// Tells whether a path is a directory.
///
/// @param folder the path
/// @return true when it is a directory
bool is_folder(const fs::path& folder) {
    std::error_code failed;
    return !folder.empty() && fs::is_directory(folder, failed) && !failed;
}

/// Tells whether a chooser row's name must not be joined onto the folder.
///
/// @param name the row's name
/// @return true for an empty name, `.`, `..` or a name that holds a slash
bool export_name_refused(std::string_view name) {
    return name.empty() || name == "." || name == ".." ||
           name.find('/') != std::string_view::npos || name.find('\\') != std::string_view::npos;
}

/// Tells whether a locator place is not one Export offers.
///
/// Home, Desktop, Documents, Downloads and the volumes stay. Applications,
/// Program Files and the deck's game folders do not.
///
/// @param place the place
/// @return true when the chooser leaves it out
bool export_place_skipped(const installs::LocatorPlace& place) {
    if (place.group == installs::LocatorGroup::deck_games)
        return true;
    if (place.group != installs::LocatorGroup::places &&
        place.group != installs::LocatorGroup::volumes)
        return true;
    return place.label == "Applications" || place.label == "Program Files";
}

/// Lists the places the locator offers, then every subfolder, for the chooser.
///
/// The places come first, in the locator's order, each with its own path.
/// Subfolders are sorted and are not capped: a long list pages.
///
/// @param[in,out] model the Library
/// @param[in,out] revision the model's revision, counted on when the list shows
/// @param folder the folder listed
void list_export_folder(library::Library& model, uint64_t& revision, const fs::path& folder) {
    std::vector<library::ExportFolder> folders;
    const std::vector<installs::LocatorPlace> places =
        installs::locator_places(installs::locator_place_facts(false));
    for (const installs::LocatorPlace& place : places) {
        if (export_place_skipped(place) || !is_folder(place.folder))
            continue;
        library::ExportFolder one;
        one.name = place.label;
        one.path = oa::platform::path_to_utf8(place.folder);
        folders.push_back(std::move(one));
    }
    std::vector<chooser::Entry> rows;
    std::error_code failed;
    try {
        for (const fs::directory_entry& entry : fs::directory_iterator(folder, failed)) {
            if (failed)
                break;
            std::error_code skipped;
            if (!entry.is_directory(skipped) || skipped)
                continue;
            const std::string name = oa::platform::path_to_utf8(entry.path().filename());
            if (name.empty() || name.front() == '.')
                continue;
            if (!chooser::name_matches(name, {}))
                continue;
            chooser::Entry row;
            row.name = name;
            row.directory = true;
            row.what = chooser::describe_source(name, 0, true, {}, 0).what;
            rows.push_back(std::move(row));
        }
    } catch (const fs::filesystem_error&) {
        rows.clear();
    }
    chooser::order_entries(rows);
    folders.reserve(folders.size() + rows.size());
    for (chooser::Entry& row : rows) {
        library::ExportFolder one;
        one.name = std::move(row.name);
        one.what = std::move(row.what);
        folders.push_back(std::move(one));
    }
    library::open_export_browse(model, oa::platform::path_to_utf8(folder), std::move(folders));
    ++revision;
}

/// The export worker: one measurement at a time, off the main thread.
///
/// @param argument the export
void export_worker(void* argument) {
    auto& exports = *static_cast<Exports*>(argument);
    for (;;) {
        ExportAsk ask;
        {
            base::threads::LockGuard guard(exports.mutex);
            while (!exports.stop && !exports.pending)
                exports.wake.wait(exports.mutex);
            if (exports.stop)
                return;
            ask = std::move(exports.ask);
            exports.ask = {};
            exports.pending = false;
            exports.cancel.store(false);
            exports.busy.store(true);
            exports.worker_has_partial = ask.write_long;
        }
        ExportResult result;
        result.generation = ask.generation;
        result.rebuild = ask.rebuild;
        result.write_long = ask.write_long;
        bool cancelled = false;
        if (ask.write_long) {
            result.held.push_back(ask.maker.write(exports, ask.generation, ask));
            cancelled = export_stopped(exports, ask.generation);
        }
        for (std::size_t at = 0; at < ask.paths.size() && !ask.write_long; ++at) {
            if (export_stopped(exports, ask.generation)) {
                cancelled = true;
                break;
            }
            const std::string title = at < ask.titles.size() ? ask.titles[at] : ask.paths[at];
            const std::string timeline =
                at < ask.timelines.size() ? ask.timelines[at] : std::string{};
            const MeasureExport make = ask.rebuild ? ask.maker.rebuild : ask.maker.measure;
            MeasuredExport measured =
                make(exports, ask.generation, ask.recordings, ask.paths[at], title, timeline);
            if (measured.cancelled) {
                cancelled = true;
                break;
            }
            result.held.push_back(std::move(measured.held));
        }
        {
            base::threads::LockGuard guard(exports.mutex);
            const bool keep =
                !cancelled && !exports.cancel.load() && ask.generation == exports.generation.load();
            // The main thread gets a whole file back. Another export may take the name of a
            // removed one at once, so nothing touches it after this.
            if (ask.write_long && keep && result.held.back().written)
                exports.worker_has_partial = false;
            else
                remove_partial(ask.partial);
            if (keep)
                exports.result = std::move(result);
            exports.busy.store(false);
        }
    }
}

/// Asks the export worker to measure. The generation moves on, so a measurement
/// already running does not publish over this one.
///
/// @param[in,out] exports the export
/// @param ask the replays; its generation and its maker are set here
/// @return false when the worker could not start
bool post_export(Exports& exports, ExportAsk ask) {
    bool started = true;
    {
        base::threads::LockGuard guard(exports.mutex);
        ask.generation = exports.generation.fetch_add(1) + 1;
        ask.maker = exports.maker;
        exports.worker_has_partial = false;
        exports.cancel.store(true);
        exports.ask = std::move(ask);
        exports.pending = true;
        exports.result.reset();
        if (!exports.started) {
            if (!base::threads::start_thread(exports.thread, export_worker, &exports)) {
                exports.pending = false;
                exports.cancel.store(false);
                started = false;
            } else {
                exports.started = true;
            }
        }
    }
    exports.wake.notify_all();
    return started;
}

/// Tells whether held bytes are the format the dialog is writing.
///
/// @param held the measurement
/// @param as_oademo a `.oademo` is chosen
/// @param sectors a `.tad` keeps Open Annihilation's own sectors
/// @return true when `held.bytes` is that file
bool held_matches(const HeldExport& held, bool as_oademo, bool sectors) {
    // A long replay is written from its file in whichever format is chosen.
    if (held.long_replay)
        return held.ready && !held.unreadable;
    if (!held.ready || held.unreadable || held.bytes.empty())
        return false;
    if (as_oademo)
        return held.held_oademo;
    return !held.held_oademo && held.held_sectors == sectors;
}

/// How many of the measured files have been renamed into place.
///
/// @param held the measurements
/// @return the count
uint32_t exports_written(const std::vector<HeldExport>& held) {
    uint32_t done = 0;
    for (const HeldExport& one : held)
        if (one.written)
            ++done;
    return done;
}

/// The first measured file that has not been renamed into place.
///
/// @param held the measurements
/// @return its place, or `held.size()` when every one has been written
std::size_t next_unwritten(const std::vector<HeldExport>& held) {
    for (std::size_t place = 0; place < held.size(); ++place)
        if (!held[place].written)
            return place;
    return held.size();
}

/// The title a file name shows, without a recording's ending.
///
/// @param path the replay's path below Recordings
/// @param own the endings of the running game's own recordings
/// @return the file's name, without that ending
std::string export_title_from_path(std::string_view path, const std::vector<std::string>& own) {
    const std::size_t slash = path.rfind('/');
    std::string title(slash == std::string_view::npos ? path : path.substr(slash + 1));
    return strip_replay_extension(std::move(title), own);
}

/// The index's timeline for one replay. Empty when the pass has not read it,
/// or the read left nothing the export should carry.
///
/// @param shelf the shelf
/// @param path the replay, below Recordings
/// @return the timeline text
std::string indexed_timeline(const Shelf& shelf, std::string_view path) {
    const replay_data::Replay* row = shown_replay(shelf, path);
    if (row == nullptr || !row->timeline.has_value() || row->timeline->empty())
        return {};
    return *row->timeline;
}

/// Returns the shelf's export, made at its first use.
///
/// @param shelf the shelf
/// @return the export
Exports& exports_of(Shelf& shelf) {
    if (!shelf.exports)
        shelf.exports = {new Exports(), destroy_exports};
    return *shelf.exports;
}

/// Lists a folder in Export's chooser. A path that is not a directory
/// lists Downloads, or the player's own folder when the system names none.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param folder the folder to list; empty lists Downloads
void open_export_listing(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const fs::path& folder
) {
    fs::path listed = folder;
    if (!is_folder(listed))
        listed = downloads_folder(source.recordings.parent_path()).path;
    if (!is_folder(listed)) {
        library::open_export_browse(host.model, oa::platform::path_to_utf8(listed), {});
        ++host.model_revision;
        return;
    }
    list_export_folder(host.model, host.model_revision, listed);
}

/// Starts writing the dialog's files from the bytes already measured.
/// The first chunk waits two pumps. A format that is not held yet is
/// measured again, and files already written are left where they are.
///
/// @param host the Library's host
void start_export_job(oa::ui::oa_layer::LibraryHost& host) {
    library::Library& model = host.model;
    library::ExportDialog& dialog = model.export_dialog;
    if (!library::export_can_run(dialog))
        return;
    Exports& exports = exports_of(replay_shelf::shelf(host));
    reset_export_job(exports.job);
    const bool as_oademo = dialog.format == library::ExportFormat::oademo;
    exports.want_oademo.store(as_oademo);
    exports.want_sectors.store(dialog.keep_oa_sectors);
    exports.job.folder = oa::platform::path_from_utf8(dialog.folder);
    exports.job.as_oademo = as_oademo;
    exports.job.sectors = dialog.keep_oa_sectors;
    exports.job.extension = library::export_ending(dialog);
    exports.job.files_total = static_cast<uint32_t>(dialog.files.size());
    exports.job.files_done = exports_written(exports.held);
    exports.job.hold = export_hold_frames;
    exports.job.active = true;
    library::set_export_progress(model, exports.job.files_done, exports.job.files_total);
    // One file shows the bar at once, including the two pumps before the
    // first byte. The bytes stay where the measurement left them.
    if (dialog.files.size() == 1) {
        for (const HeldExport& held : exports.held) {
            if (held.path != dialog.files.front().path)
                continue;
            if (held_matches(held, as_oademo, dialog.keep_oa_sectors)) {
                // A long replay's file is the size measured for the format chosen.
                const uint64_t size = !held.long_replay        ? held.bytes.size()
                                      : as_oademo              ? held.oademo_bytes
                                      : dialog.keep_oa_sectors ? held.tad_bytes
                                                               : held.tad_without_bytes;
                library::set_export_byte_progress(model, 0, size, false);
            }
            break;
        }
    }
    ++host.model_revision;
}

/// Sets the folder the files are written into, naming it as the dialog does.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param chosen the folder
void use_export_folder(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const fs::path& chosen
) {
    const DownloadsFolder downloads = downloads_folder(source.recordings.parent_path());
    const bool system = downloads.system && same_folder(chosen, downloads.path);
    library::set_export_folder(
        host.model, oa::platform::path_to_utf8(chosen), export_folder_label(chosen, system), system
    );
    ++host.model_revision;
}

/// Asks for the folder with the system's dialog, or opens the Library's own
/// chooser where the system has none or nobody would answer it.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param game the window, and whether anybody is there
void choose_export_folder(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const ExportGame& game
) {
    const fs::path current = oa::platform::path_from_utf8(host.model.export_dialog.folder);
    const fs::path start = is_folder(current) ? current : fs::path{};
    if (oa_layer::key_file_dialog_unanswered(game.unattended, game.window)) {
        open_export_listing(host, source, start);
        return;
    }
    oa_layer::FileQuestion question;
    question.title =
        std::string(library::shown(host.model.text, library::words::export_choose_folder));
    question.start = start;
    question.folder = true;
    const oa_layer::KeyFilePick picked = oa_layer::pick_file(game.window, question);
    if (picked.failed) {
        if (!picked.error.empty())
            log("the folder dialog is not available: " + picked.error);
        open_export_listing(host, source, start);
    } else if (!picked.cancelled && is_folder(picked.path)) {
        use_export_folder(host, source, picked.path);
    }
}

/// Opens a row of the chooser: a place by its own path, a child by its name.
///
/// @param host the Library's host
/// @param source the game's folder
/// @param row the row's path or name
void open_export_row(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const std::string& row
) {
    try {
        fs::path published = oa::platform::path_from_utf8(row);
        if (!published.is_absolute()) {
            // A name of "." or ".." is not a folder the row may open.
            const fs::path current =
                oa::platform::path_from_utf8(host.model.export_dialog.browse_folder);
            if (export_name_refused(row) || !is_folder(current))
                return;
            published = current / published;
        }
        if (is_folder(published))
            open_export_listing(host, source, published);
    } catch (const fs::filesystem_error&) {
        // A name the system cannot hold is not a folder.
    }
}

} // namespace

void note_export_bytes(Exports& exports, uint64_t generation, uint64_t done, uint64_t total) {
    if (exports.cancel.load() || exports.generation.load() != generation)
        return;
    exports.byte_done.store(done);
    exports.byte_total.store(total);
    exports.progress_stamp.fetch_add(1);
}

bool export_stopped(const Exports& exports, uint64_t generation) {
    return exports.cancel.load() || exports.generation.load() != generation;
}

void begin_export(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const ExportGame& game,
    const std::vector<std::string>& paths
) {
    library::Library& model = host.model;
    Shelf& shelf = replay_shelf::shelf(host);
    Exports& exports = exports_of(shelf);
    exports.maker = game.maker;
    forget_export(exports);
    const DownloadsFolder downloads = downloads_folder(source.recordings.parent_path());
    library::ExportOffer offer;
    if (!downloads.path.empty()) {
        offer.folder = oa::platform::path_to_utf8(downloads.path);
        offer.folder_is_downloads = downloads.system;
        offer.folder_label = export_folder_label(downloads.path, downloads.system);
    }
    offer.kinds = game.maker.kinds;
    ExportAsk ask;
    ask.recordings = source.recordings;
    for (const std::string& path : paths) {
        library::ExportFile shown;
        shown.path = path;
        const replay_data::Replay* row = shown_replay(shelf, path);
        if (row != nullptr && !row->map.empty())
            shown.title = row->map;
        else
            shown.title = export_title_from_path(path, source.reader.endings);
        ask.paths.push_back(path);
        ask.titles.push_back(shown.title);
        ask.timelines.push_back(indexed_timeline(shelf, path));
        offer.files.push_back(std::move(shown));
    }
    if (offer.folder.empty() && !paths.empty())
        offer.problem = export_failed_sentence(model);
    // The dialog opens before anything is read. A `.oademo` is the choice
    // until the player says otherwise, which the worker reads each file.
    exports.want_oademo.store(true);
    exports.want_sectors.store(true);
    library::open_export(model, std::move(offer));
    ++host.model_revision;
    if (paths.empty() || model.export_dialog.folder.empty())
        return;
    if (!post_export(exports, std::move(ask))) {
        log("the export's worker could not start");
        library::fail_export(model, export_failed_sentence(model));
        ++host.model_revision;
    }
}

bool export_open(const oa::ui::oa_layer::LibraryHost& host) {
    if (!host.replays || !host.replays->exports)
        return false;
    const Exports& exports = *host.replays->exports;
    return exports.job.active || exports.job.opened || !exports.held.empty() ||
           exports.busy.load() || exports.rebuild_asked;
}

bool export_waits(const oa::ui::oa_layer::LibraryHost& host) {
    if (!host.replays || !host.replays->exports)
        return false;
    Exports& exports = *host.replays->exports;
    base::threads::LockGuard guard(exports.mutex);
    return exports.pending || exports.busy.load();
}

bool step_export(
    oa::ui::oa_layer::LibraryHost& host, const Source& source, const ExportGame& game
) {
    if (!host.replays || !host.replays->exports)
        return false;
    library::Library& model = host.model;
    Shelf& shelf = *host.replays;
    Exports& exports = *shelf.exports;
    library::ExportDialog& dialog = model.export_dialog;
    if (!dialog.open) {
        if (export_open(host))
            forget_export(exports);
        return false;
    }
    // The worker reads these just before it keeps a file. A choice made while
    // a measurement is running is the one that measurement keeps.
    exports.want_oademo.store(dialog.format == library::ExportFormat::oademo);
    exports.want_sectors.store(dialog.keep_oa_sectors);
    bool changed = false;
    const uint64_t stamp = exports.progress_stamp.load();
    if (stamp != exports.progress_seen) {
        const uint64_t done = exports.byte_done.load();
        const uint64_t total = exports.byte_total.load();
        const bool compressing = exports.compressing.load();
        exports.progress_seen = stamp;
        if (dialog.progress_bytes_done != done || dialog.progress_bytes_total != total ||
            dialog.compressing != compressing) {
            library::set_export_byte_progress(model, done, total, compressing);
            ++host.model_revision;
            changed = true;
        }
    }
    if (exports.rebuild_asked && !exports.busy.load()) {
        bool pending = false;
        bool published = false;
        {
            base::threads::LockGuard guard(exports.mutex);
            pending = exports.pending;
            published = exports.result.has_value();
        }
        if (!pending && !published) {
            exports.rebuild_asked = false;
            reset_export_job(exports.job);
            log("the export's measurement stopped before it finished");
            library::fail_export(model, export_failed_sentence(model));
            ++host.model_revision;
            return true;
        }
    }
    std::optional<ExportResult> result;
    {
        base::threads::LockGuard guard(exports.mutex);
        if (exports.result && exports.result->generation == exports.generation.load())
            result = std::move(*exports.result);
        exports.result.reset();
    }
    if (result && result->write_long) {
        // A long replay's file is whole in its `.part`, or could not be written.
        const bool whole = !result->held.empty() && result->held.front().written;
        if (whole && exports.job.active && exports.job.long_asked) {
            exports.job.long_written = true;
        } else if (exports.job.active) {
            const std::string why = result->held.empty() ? std::string{} : result->held.front().why;
            log("cannot export " +
                (result->held.empty() ? std::string{} : result->held.front().title) + ": " + why);
            exports.job.partial.clear(); // the worker has removed it
            reset_export_job(exports.job);
            library::fail_export(model, export_failed_sentence(model));
        }
        result.reset();
        ++host.model_revision;
        changed = true;
    }
    if (result) {
        if (result->rebuild) {
            for (HeldExport& published : result->held) {
                if (published.unreadable && !published.why.empty())
                    log("cannot export " + published.title + ": " + published.why);
                for (std::size_t place = 0; place < exports.held.size(); ++place) {
                    HeldExport& have = exports.held[place];
                    if (have.path != published.path || have.written)
                        continue;
                    if (exports.job.opened && place == exports.job.piece)
                        continue;
                    have.bytes = std::move(published.bytes);
                    have.held_oademo = published.held_oademo;
                    have.held_sectors = published.held_sectors;
                    if (!published.timeline.empty())
                        have.timeline = std::move(published.timeline);
                    have.unreadable = published.unreadable;
                    have.why = std::move(published.why);
                    have.ready = published.ready;
                }
                for (library::ExportFile& file : dialog.files) {
                    if (file.path != published.path)
                        continue;
                    file.ready = published.ready;
                    file.unreadable = published.unreadable;
                    file.refusal = published.refusal;
                    file.refused_size = published.refused_size;
                    file.refused_limit = published.refused_limit;
                }
            }
            exports.rebuild_asked = false;
        } else {
            exports.held = std::move(result->held);
            for (const HeldExport& held : exports.held) {
                if (held.unreadable && !held.why.empty())
                    log("cannot export " + held.title + ": " + held.why);
                for (library::ExportFile& file : dialog.files) {
                    if (file.path != held.path)
                        continue;
                    file.oademo_bytes = held.oademo_bytes;
                    file.tad_bytes = held.tad_bytes;
                    file.tad_without_bytes = held.tad_without_bytes;
                    file.names_cut = held.names_cut;
                    file.status_cut = held.status_cut;
                    file.wide_records = held.wide_records;
                    file.mutators = held.mutators;
                    file.mutator_ids = held.mutator_ids;
                    file.mutator_names = held.mutator_names;
                    file.ready = held.ready;
                    file.unreadable = held.unreadable;
                    file.refusal = held.refusal;
                    file.refused_size = held.refused_size;
                    file.refused_limit = held.refused_limit;
                }
            }
        }
        exports.byte_done.store(0);
        exports.byte_total.store(0);
        exports.compressing.store(false);
        exports.progress_seen = exports.progress_stamp.load();
        library::set_export_byte_progress(model, 0, 0, false);
        ++host.model_revision;
        changed = true;
    }
    if (!exports.job.active)
        return changed;
    // Two pumps pass before the first byte, so Cancel on the press after
    // Export still finds nothing written.
    if (exports.job.hold > 0) {
        --exports.job.hold;
        return changed;
    }
    if (!exports.job.opened) {
        const std::size_t place = next_unwritten(exports.held);
        if (place >= exports.held.size()) {
            reset_export_job(exports.job);
            library::finish_export(model);
            ++host.model_revision;
            return true;
        }
        HeldExport& held = exports.held[place];
        if (held.unreadable) {
            reset_export_job(exports.job);
            dialog.exporting = false;
            ++host.model_revision;
            return true;
        }
        if (!held_matches(held, exports.job.as_oademo, exports.job.sectors)) {
            if (!exports.rebuild_asked && !exports.busy.load()) {
                ExportAsk ask;
                ask.rebuild = true;
                ask.recordings = source.recordings;
                for (const HeldExport& one : exports.held) {
                    if (one.written || one.unreadable)
                        continue;
                    if (held_matches(one, exports.job.as_oademo, exports.job.sectors))
                        continue;
                    ask.paths.push_back(one.path);
                    ask.titles.push_back(one.title);
                    std::string timeline = indexed_timeline(shelf, one.path);
                    if (timeline.empty())
                        timeline = one.timeline;
                    ask.timelines.push_back(std::move(timeline));
                }
                if (ask.paths.empty()) {
                    reset_export_job(exports.job);
                    library::fail_export(model, export_failed_sentence(model));
                    ++host.model_revision;
                    return true;
                }
                exports.rebuild_asked = true;
                if (!post_export(exports, std::move(ask))) {
                    exports.rebuild_asked = false;
                    reset_export_job(exports.job);
                    log("the export's worker could not start");
                    library::fail_export(model, export_failed_sentence(model));
                    ++host.model_revision;
                    return true;
                }
            }
            return changed;
        }
        if (const std::error_code failed =
                reserve_export_name(exports.job, replay_data::recording_stem(held.title))) {
            const uint32_t done = exports_written(exports.held);
            const uint32_t total = exports.job.files_total;
            log("cannot export " + held.title + ": " + failed.message());
            reset_export_job(exports.job);
            library::fail_export(model, export_problem_sentence(model, failed, done, total));
            ++host.model_revision;
            return true;
        }
        exports.job.piece = place;
        exports.job.offset = 0;
        if (held.long_replay) {
            // The worker writes a long replay's file beside its place, a piece at a time.
            exports.job.opened = true;
        }
    }
    const std::size_t place = exports.job.piece;
    if (place >= exports.held.size()) {
        reset_export_job(exports.job);
        library::fail_export(model, export_failed_sentence(model));
        ++host.model_revision;
        return true;
    }
    const std::string title = exports.held[place].title;
    std::error_code failed;
    bool whole_file = false;
    if (exports.held[place].long_replay) {
        if (!exports.job.long_written) {
            if (!exports.job.long_asked) {
                ExportAsk ask;
                ask.write_long = true;
                ask.recordings = source.recordings;
                ask.paths.push_back(exports.held[place].path);
                ask.titles.push_back(title);
                std::string timeline = indexed_timeline(shelf, exports.held[place].path);
                if (timeline.empty())
                    timeline = exports.held[place].timeline;
                ask.timelines.push_back(std::move(timeline));
                ask.partial = exports.job.partial;
                ask.as_oademo = exports.job.as_oademo;
                ask.sectors = exports.job.sectors;
                exports.job.long_asked = true;
                if (!post_export(exports, std::move(ask))) {
                    reset_export_job(exports.job);
                    log("the export's worker could not start");
                    library::fail_export(model, export_failed_sentence(model));
                    ++host.model_revision;
                    return true;
                }
            }
            return changed;
        }
        failed = place_long_export(exports.job);
        whole_file = !failed;
    } else {
        failed = write_export_chunk(exports.job, exports.held[place].bytes);
        whole_file = !failed && exports.job.offset >= exports.held[place].bytes.size();
    }
    if (failed) {
        const uint32_t done = exports_written(exports.held);
        const uint32_t total = exports.job.files_total;
        log("cannot export " + title + ": " + failed.message());
        reset_export_job(exports.job);
        library::fail_export(model, export_problem_sentence(model, failed, done, total));
        ++host.model_revision;
        return true;
    }
    if (!whole_file) {
        library::set_export_byte_progress(
            model, exports.job.offset, exports.held[place].bytes.size(), false
        );
        ++host.model_revision;
        return true;
    }
    exports.held[place].written = true;
    exports.held[place].bytes.clear();
    exports.held[place].bytes.shrink_to_fit();
    exports.job.offset = 0;
    // The exported file is in place. Mark the recording it came from, so the
    // keep rule leaves it. The card reads the mark on this frame. A damaged
    // marks file was set aside when it was loaded, and is not written over.
    if (!source.recordings.empty() &&
        mark_exported(shelf, source.recordings, exports.held[place].path) && game.refill)
        game.refill();
    const uint32_t done = exports_written(exports.held);
    const uint32_t total = exports.job.files_total;
    library::set_export_progress(model, done, total);
    library::set_export_byte_progress(model, 0, 0, false);
    bool all_written = !exports.held.empty();
    for (const HeldExport& one : exports.held)
        all_written = all_written && one.written;
    if (all_written) {
        reset_export_job(exports.job);
        library::finish_export(model);
    }
    ++host.model_revision;
    return true;
}

bool act_on_export(
    oa::ui::oa_layer::LibraryHost& host,
    const Source& source,
    const ExportGame& game,
    const library::ScreenResult& result
) {
    if (!result.action)
        return false;
    const library::ExportDialog& dialog = host.model.export_dialog;
    switch (*result.action) {
    case library::Action::export_replays:
        begin_export(host, source, game, result.replays);
        return true;
    case library::Action::choose_export_folder:
        choose_export_folder(host, source, game);
        return true;
    case library::Action::run_export:
        start_export_job(host);
        return true;
    case library::Action::show_export_folder:
        if (const fs::path folder = oa::platform::path_from_utf8(dialog.folder);
            is_folder(folder) && game.open_folder)
            game.open_folder(folder);
        return true;
    case library::Action::export_browse_up: {
        const fs::path current = oa::platform::path_from_utf8(dialog.browse_folder);
        const fs::path parent = current.parent_path();
        if (is_folder(current) && !parent.empty() && parent != current)
            open_export_listing(host, source, parent);
        return true;
    }
    case library::Action::export_browse_open:
        open_export_row(host, source, result.export_path);
        return true;
    case library::Action::export_browse_use:
        if (const fs::path chosen = oa::platform::path_from_utf8(dialog.browse_folder);
            is_folder(chosen))
            use_export_folder(host, source, chosen);
        return true;
    default:
        return false;
    }
}

void destroy_exports(Exports* exports) noexcept {
    if (exports == nullptr)
        return;
    bool join = false;
    {
        base::threads::LockGuard guard(exports->mutex);
        exports->stop = true;
        exports->cancel.store(true);
        exports->pending = false;
        join = exports->started;
    }
    exports->wake.notify_all();
    if (join)
        base::threads::join_thread(exports->thread);
    if (exports->job.output.is_open())
        exports->job.output.close();
    if (!exports->job.partial.empty() && !exports->worker_has_partial) {
        std::error_code failed;
        fs::remove(exports->job.partial, failed);
    }
    delete exports;
}

} // namespace oa::ui::replay_shelf
