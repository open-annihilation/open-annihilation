// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The replay shelf on a bare Library host, with no game behind it and no row
// hook. A scratch Recordings folder holds two made recordings. A scan and
// a pump list both, save the index and leave nothing to read for timelines.
// Keep writes kept.json. Delete takes a file, its row and its index entry.
// A source with a reader lists that game's files and no other. Export writes
// that game's own kind of file, marks what it wrote and leaves nothing of a
// write that was cancelled, and the place a Watch was left at is kept.

#include "oa/ui/replay_shelf/export.hpp"
#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include "oa/data/replays/replays.hpp"
#include "oa/test/check.hpp"
#include "oa/test/large_replay.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/library/export.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/library/screen.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

namespace {

namespace fs = std::filesystem;
namespace library = oa::ui::library;
namespace replay_data = oa::data::replays;
namespace shelves = oa::ui::replay_shelf;

constexpr library::ExportKind own_kind[]{{library::ExportFormat::oademo, ".own"}};

/// The longest the worker may take to read two small files, in 10 ms waits.
constexpr int most_waits = 3000;

/// Writes a made recording of some packets as a `.tad`, making its folder.
///
/// @param file the file
/// @param packets how many packets follow the head; two files that differ here are two recordings
/// @return the recording's digest, as the writer worked it out
std::string write_recording(const fs::path& file, uint64_t packets) {
    oa::test::MadeRecording made;
    made.head = oa::test::made_recording_head();
    made.packets = packets;
    made.packet = oa::test::made_state_packet;
    fs::create_directories(file.parent_path());
    return oa::test::write_made_tad(made, file).recording_sha256;
}

/// Finds a row by its path below Recordings.
///
/// @param shown the section's inputs
/// @param path the path
/// @return the row; null when no row has it
const library::ReplayRow* row_at(const library::ReplayInputs& shown, std::string_view path) {
    for (const library::ReplayRow& row : shown.rows)
        if (row.replay.path == path)
            return &row;
    return nullptr;
}

/// Tells whether an index on disk lists a path.
///
/// @param recordings the Recordings folder
/// @param path the path below it
/// @return true when the saved index has a replay there
bool index_lists(const fs::path& recordings, std::string_view path) {
    for (const replay_data::Replay& replay : replay_data::load_index(recordings).replays)
        if (replay.path == path)
            return true;
    return false;
}

/// Lists a folder, keeps one replay and deletes the other, with no game.
///
/// @param scratch a folder this test owns
void a_bare_host_lists_keeps_and_deletes(const fs::path& scratch) {
    const fs::path recordings = scratch / "Recordings";
    const fs::path first = recordings / "alpha.tad";
    const fs::path second = recordings / "later" / "beta.tad";
    const std::string first_recording = write_recording(first, 3);
    const std::string second_recording = write_recording(second, 5);
    OA_CHECK(first_recording != second_recording);

    oa::ui::oa_layer::LibraryHost host;
    std::vector<fs::path> trash_left;
    shelves::Source source;
    source.recordings = recordings;
    source.trash_left = &trash_left;
    // A build that could read timelines still has none to read: no row hook.
    source.reads_timelines = true;

    library::ReplayInputs shown;
    shelves::fill(host, source, shown);
    OA_CHECK(shown.rows.empty());
    OA_CHECK(!shown.reading);
    OA_CHECK(!shelves::reading(host));

    OA_CHECK(shelves::scan(host, source));
    OA_CHECK(shelves::reading(host));
    shelves::fill(host, source, shown);
    OA_CHECK(shown.reading);
    for (int waits = 0; waits < most_waits && shelves::reading(host); ++waits) {
        shelves::pump(host, source);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    OA_CHECK(!shelves::reading(host));

    shelves::fill(host, source, shown);
    OA_CHECK(!shown.reading);
    OA_CHECK(shown.rows.size() == 2);
    const library::ReplayRow* alpha = row_at(shown, "alpha.tad");
    const library::ReplayRow* beta = row_at(shown, "later/beta.tad");
    // The made recording's head names the map (oa/test/large_replay.hpp).
    OA_CHECK(alpha != nullptr && alpha->replay.map == "Long Map");
    OA_CHECK(alpha != nullptr && alpha->replay.sha256 == first_recording);
    OA_CHECK(beta != nullptr && beta->replay.sha256 == second_recording);
    OA_CHECK(alpha != nullptr && !alpha->indexing && !alpha->replay.kept);
    OA_CHECK(beta != nullptr && !beta->indexing);
    OA_CHECK(!shown.indexing);
    OA_CHECK(shown.index_total == 0);
    OA_CHECK(index_lists(recordings, "alpha.tad"));
    OA_CHECK(index_lists(recordings, "later/beta.tad"));

    OA_CHECK(!fs::exists(replay_data::kept_path(recordings)));
    OA_CHECK(shelves::keep(host, source, {"alpha.tad"}, true));
    const replay_data::KeptRead kept = replay_data::read_kept(recordings);
    OA_CHECK(!kept.damaged);
    OA_CHECK(kept.kept.marks.size() == 1);
    OA_CHECK(!kept.kept.marks.empty() && kept.kept.marks.front().path == "alpha.tad");
    OA_CHECK(!kept.kept.marks.empty() && kept.kept.marks.front().sha256 == first_recording);
    shelves::fill(host, source, shown);
    alpha = row_at(shown, "alpha.tad");
    beta = row_at(shown, "later/beta.tad");
    OA_CHECK(alpha != nullptr && alpha->replay.kept);
    OA_CHECK(beta != nullptr && !beta->replay.kept);

#if !defined(__linux__)
    // Only Linux's trash can be pointed at this test's folder. Elsewhere the
    // file goes first, and the delete finds it gone, so no trash is touched.
    std::error_code gone;
    fs::remove(second, gone);
#endif
    const shelves::Removed removed = shelves::remove(host, source, {"later/beta.tad"});
    OA_CHECK(removed.changed);
    OA_CHECK(removed.stayed == 0);
    OA_CHECK(!fs::exists(second));
    OA_CHECK(fs::exists(first));
    shelves::fill(host, source, shown);
    OA_CHECK(shown.rows.size() == 1);
    OA_CHECK(row_at(shown, "alpha.tad") != nullptr);
    OA_CHECK(row_at(shown, "later/beta.tad") == nullptr);
    OA_CHECK(index_lists(recordings, "alpha.tad"));
    OA_CHECK(!index_lists(recordings, "later/beta.tad"));
}

/// Fills a replay as a game's own reader does.
///
/// @param context the title to give
/// @param[in,out] replay the replay
/// @return true, as the file could be read
bool give_title(void* context, const fs::path&, replay_data::Replay& replay) {
    replay.title = *static_cast<const std::string*>(context);
    replay.needs_read = true;
    return true;
}

/// Lists a folder through a game's own reader.
///
/// @param scratch a folder this test owns
void a_source_with_a_reader_lists_its_files(const fs::path& scratch) {
    const fs::path recordings = scratch / "Read by the game";
    write_recording(recordings / "alpha.tad", 3);
    write_recording(recordings / "beta.own", 5);
    std::string title = "A game of its own";
    oa::ui::oa_layer::LibraryHost host;
    shelves::Source source;
    source.recordings = recordings;
    source.reader.context = &title;
    source.reader.endings = {".own"};
    source.reader.fill = give_title;

    OA_CHECK(shelves::scan(host, source));
    for (int waits = 0; waits < most_waits && shelves::reading(host); ++waits) {
        shelves::pump(host, source);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    library::ReplayInputs shown;
    shelves::fill(host, source, shown);
    OA_CHECK(shown.rows.size() == 1);
    const library::ReplayRow* beta = row_at(shown, "beta.own");
    OA_CHECK(beta != nullptr && beta->replay.title == title);
}

/// Reads a file's bytes.
///
/// @param file the file
/// @return the bytes
std::string bytes_of(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

/// Measures a file of the made game: its size, and nothing held.
shelves::MeasuredExport measure_own(
    shelves::Exports&,
    uint64_t,
    const fs::path& recordings,
    const std::string& path,
    const std::string& title,
    const std::string&
) {
    shelves::MeasuredExport measured;
    std::error_code failed;
    measured.held.path = path;
    measured.held.title = title;
    measured.held.long_replay = true;
    measured.held.oademo_bytes = fs::file_size(recordings / path, failed);
    measured.held.ready = !failed;
    measured.held.unreadable = static_cast<bool>(failed);
    return measured;
}

/// Copies a file of the made game to the export's place.
shelves::HeldExport write_own(shelves::Exports&, uint64_t, const shelves::ExportAsk& ask) {
    shelves::HeldExport held;
    held.path = ask.paths.front();
    std::error_code failed;
    held.written = fs::copy_file(
        ask.recordings / held.path, ask.partial, fs::copy_options::overwrite_existing, failed
    );
    return held;
}

/// Writes half a file and stops, as a cancelled write does.
shelves::HeldExport write_half(shelves::Exports&, uint64_t, const shelves::ExportAsk& ask) {
    std::ofstream(ask.partial, std::ios::binary) << "half";
    shelves::HeldExport held;
    held.path = ask.paths.front();
    held.title = ask.titles.front();
    held.why = "it stopped";
    return held;
}

std::atomic<bool> write_began{};
std::atomic<bool> write_may_end{};

/// Writes as another writer does, but begins and ends when the test says.
template <shelves::WriteExport write>
shelves::HeldExport
write_late(shelves::Exports& exports, uint64_t generation, const shelves::ExportAsk& ask) {
    write_began = true;
    while (!write_may_end)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return write(exports, generation, ask);
}

/// Exports two files of a made game that writes one kind of file.
///
/// @param scratch a folder this test owns
void a_game_exports_its_own_files(const fs::path& scratch) {
    const fs::path recordings = scratch / "Exported by the game" / "Recordings";
    const fs::path into = scratch / "Chosen";
    fs::create_directories(into);
    write_recording(recordings / "alpha.own", 3);
    write_recording(recordings / "later" / "beta.own", 5);
    std::string title = "A game of its own";
    oa::ui::oa_layer::LibraryHost host;
    shelves::Source source;
    source.recordings = recordings;
    source.reader.context = &title;
    source.reader.endings = {".own"};
    source.reader.fill = give_title;
    int refills = 0;
    shelves::ExportGame game;
    game.maker = {measure_own, measure_own, write_own, own_kind};
    game.refill = [&] { ++refills; };
    game.unattended = true;
    library::Library& model = host.model;
    const auto press = [&](library::Action action) {
        library::ScreenResult result;
        result.action = action;
        result.replays = {"alpha.own", "later/beta.own"};
        return shelves::act_on_export(host, source, game, result);
    };
    const auto settle = [&](const auto& ended) {
        for (int waits = 0; waits < most_waits && !ended(); ++waits) {
            shelves::step_export(host, source, game);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        OA_CHECK(ended());
    };
    const auto ready = [&] { return library::export_can_run(model.export_dialog); };

    OA_CHECK(shelves::scan(host, source));
    for (int waits = 0; waits < most_waits && shelves::reading(host); ++waits) {
        shelves::pump(host, source);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    OA_CHECK(!press(library::Action::watch_replay));
    OA_CHECK(!shelves::export_open(host));
    OA_CHECK(press(library::Action::export_replays));
    OA_CHECK(model.export_dialog.open && library::export_ending(model.export_dialog) == ".own");
    settle(ready);
    // Nobody answers a dialog of this run, so the Library's own chooser opens.
    library::set_export_folder(model, scratch.string(), "scratch", false);
    OA_CHECK(press(library::Action::choose_export_folder));
    OA_CHECK(model.export_dialog.browsing);
    library::ScreenResult row;
    row.action = library::Action::export_browse_open;
    row.export_path = "Chosen";
    OA_CHECK(shelves::act_on_export(host, source, game, row));
    row.export_path = "..";
    OA_CHECK(shelves::act_on_export(host, source, game, row));
    OA_CHECK(press(library::Action::export_browse_use));
    OA_CHECK(!model.export_dialog.browsing && model.export_dialog.folder == into.string());

    // A write that stops leaves no part of its file, and says so.
    game.maker.write = write_half;
    OA_CHECK(press(library::Action::export_replays));
    library::set_export_folder(model, into.string(), "Chosen", false);
    settle(ready);
    OA_CHECK(press(library::Action::run_export));
    settle([&] { return !model.export_dialog.problem.empty(); });
    OA_CHECK(fs::is_empty(into));

    game.maker.write = write_own;
    OA_CHECK(press(library::Action::export_replays));
    library::set_export_folder(model, into.string(), "Chosen", false);
    settle(ready);
    OA_CHECK(press(library::Action::run_export));
    settle([&] { return model.export_dialog.done; });
    OA_CHECK(bytes_of(into / "alpha.own") == bytes_of(recordings / "alpha.own"));
    OA_CHECK(bytes_of(into / "beta.own") == bytes_of(recordings / "later" / "beta.own"));
    OA_CHECK(std::distance(fs::directory_iterator(into), {}) == 2);
    OA_CHECK(refills == 2);
    library::ReplayInputs shown;
    shelves::fill(host, source, shown);
    const library::ReplayRow* alpha = row_at(shown, "alpha.own");
    OA_CHECK(alpha != nullptr && alpha->replay.exported);
    library::close_export(model);
    shelves::step_export(host, source, game);
    OA_CHECK(!shelves::export_open(host) && !shelves::export_waits(host));
}

/// Measures a file of the made game and holds its bytes, as a short replay's are.
shelves::MeasuredExport measure_held(
    shelves::Exports&,
    uint64_t,
    const fs::path& recordings,
    const std::string& path,
    const std::string& title,
    const std::string&
) {
    const std::string bytes = bytes_of(recordings / path);
    shelves::MeasuredExport measured;
    measured.held.path = path;
    measured.held.title = title;
    measured.held.bytes.assign(bytes.begin(), bytes.end());
    measured.held.oademo_bytes = bytes.size();
    measured.held.held_oademo = true;
    measured.held.ready = true;
    return measured;
}

/// Exports into a folder where another export has not finished a file of the
/// same name. That file stays as it is, whether this export is written or fails.
/// A cancelled one keeps its own name until its worker no longer writes.
///
/// @param scratch a folder this test owns
/// @param name the folder to make in it
/// @param measure how the game measures its files
void an_unfinished_export_is_left_alone(
    const fs::path& scratch, const char* name, shelves::MeasureExport measure
) {
    const fs::path recordings = scratch / name / "Recordings";
    const fs::path into = scratch / name / "Chosen";
    const fs::path unfinished = into / "alpha.own.part";
    constexpr std::string_view theirs = "another export's bytes";
    fs::create_directories(into);
    write_recording(recordings / "alpha.own", 3);
    std::ofstream(unfinished, std::ios::binary) << theirs;
    std::string title = "A game of its own";
    oa::ui::oa_layer::LibraryHost host;
    shelves::Source source;
    source.recordings = recordings;
    source.reader.context = &title;
    source.reader.endings = {".own"};
    source.reader.fill = give_title;
    shelves::ExportGame game;
    game.maker = {measure, measure, write_half, own_kind};
    game.unattended = true;
    library::ExportDialog& dialog = host.model.export_dialog;
    const auto settle = [&](const auto& ended) {
        for (int waits = 0; waits < most_waits && !ended(); ++waits) {
            shelves::step_export(host, source, game);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        OA_CHECK(ended());
    };
    const auto start = [&] {
        library::ScreenResult press;
        press.action = library::Action::export_replays;
        press.replays = {"alpha.own"};
        OA_CHECK(shelves::act_on_export(host, source, game, press));
        library::set_export_folder(host.model, into.string(), "Chosen", false);
        settle([&] { return library::export_can_run(dialog); });
        press.action = library::Action::run_export;
        OA_CHECK(shelves::act_on_export(host, source, game, press));
    };
    const auto run = [&] {
        start();
        settle([&] { return dialog.done || !dialog.problem.empty(); });
        OA_CHECK(bytes_of(unfinished) == theirs);
    };

    OA_CHECK(shelves::scan(host, source));
    for (int waits = 0; waits < most_waits && shelves::reading(host); ++waits) {
        shelves::pump(host, source);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (measure == measure_own) {
        run();
        OA_CHECK(!dialog.done);
        OA_CHECK(std::distance(fs::directory_iterator(into), {}) == 1);
    }
    game.maker.write = write_own;
    run();
    OA_CHECK(dialog.done);
    OA_CHECK(bytes_of(into / "alpha (2).own") == bytes_of(recordings / "alpha.own"));
    OA_CHECK(std::distance(fs::directory_iterator(into), {}) == 2);
    if (measure == measure_own) {
        for (const auto write : {write_late<write_own>, write_late<write_half>}) {
            game.maker.write = write;
            write_began = write_may_end = false;
            start();
            settle([&] { return write_began.load(); });
            library::close_export(host.model);
            shelves::step_export(host, source, game);
            OA_CHECK(fs::exists(into / "alpha (3).own.part"));
            write_may_end = true;
            settle([&] { return !shelves::export_waits(host); });
            OA_CHECK(std::distance(fs::directory_iterator(into), {}) == 2);
        }
    }
    library::close_export(host.model);
    shelves::step_export(host, source, game);
}

/// Keeps where a Watch was left, with the folder listed and before it is.
///
/// @param scratch a folder this test owns
void a_place_is_kept_and_cleared(const fs::path& scratch) {
    const fs::path recordings = scratch / "Watched";
    write_recording(recordings / "beta.own", 5);
    std::string title = "A game of its own";
    shelves::Source source;
    source.recordings = recordings;
    source.reader.context = &title;
    source.reader.endings = {".own"};
    source.reader.fill = give_title;
    OA_CHECK(shelves::path_below(recordings, recordings / "a" / "b.own") == "a/b.own");
    OA_CHECK(!shelves::path_below(recordings, scratch / "b.own"));
    const auto kept = [&]() -> std::optional<uint32_t> {
        const replay_data::Index index = replay_data::load_index(recordings);
        return index.replays.size() == 1 ? index.replays.front().watched_tick : std::nullopt;
    };

    // Nothing has listed the folder: the place goes into the index on disk.
    oa::ui::oa_layer::LibraryHost host;
    OA_CHECK(!shelves::store_watched_place(host, source, "beta.own", 420, false));
    OA_CHECK(kept() == 420U);
    OA_CHECK(shelves::scan(host, source));
    for (int waits = 0; waits < most_waits && shelves::reading(host); ++waits) {
        shelves::pump(host, source);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    library::ReplayInputs shown;
    shelves::fill(host, source, shown);
    const library::ReplayRow* beta = row_at(shown, "beta.own");
    OA_CHECK(beta != nullptr && beta->replay.watched_tick == 420U && beta->replay.title == title);
    OA_CHECK(shelves::store_watched_place(host, source, "beta.own", 700, false));
    OA_CHECK(kept() == 700U);
    OA_CHECK(!shelves::store_watched_place(host, source, "beta.own", 700, false));
    // One that played to its end begins at its start the next time.
    OA_CHECK(shelves::store_watched_place(host, source, "beta.own", 900, true));
    OA_CHECK(!kept());
}

} // namespace

int main() {
    const fs::path scratch = oa::test::make_scratch_directory("oa-ui-replay-shelf-");
#if defined(__linux__)
    // The trash is this test's own folder, never the machine's.
    const std::string data_home = (scratch / "data").string();
    OA_CHECK(::setenv("XDG_DATA_HOME", data_home.c_str(), 1) == 0);
#endif
    a_bare_host_lists_keeps_and_deletes(scratch);
    a_source_with_a_reader_lists_its_files(scratch);
    a_game_exports_its_own_files(scratch);
    an_unfinished_export_is_left_alone(scratch, "Held", measure_held);
    an_unfinished_export_is_left_alone(scratch, "Long", measure_own);
    a_place_is_kept_and_cleared(scratch);
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
