// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The replay shelf on a bare Library host, with no game behind it and no row
// hook. A scratch Recordings folder holds two made recordings. A scan and
// a pump list both, save the index and leave nothing to read for timelines.
// Keep writes kept.json. Delete takes a file, its row and its index entry.
// A source with a reader lists that game's files and no other.

#include "oa/ui/replay_shelf/replay_shelf.hpp"

#include "oa/data/replays/replays.hpp"
#include "oa/test/check.hpp"
#include "oa/test/large_replay.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/library/library.hpp"
#include "oa/ui/oa_layer/library_screen.hpp"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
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
    std::error_code ignored;
    fs::remove_all(scratch, ignored);
    return oa::test::check_exit_status();
}
