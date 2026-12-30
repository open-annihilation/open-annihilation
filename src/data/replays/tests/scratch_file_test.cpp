// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scratch files of an export: two at once have two names, and what a program
// that ended left is removed, but nothing another copy of the game may still write.

#include "oa/data/replays/scratch_file.hpp"

#include "oa/data/replays/replays.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace {

namespace fs = std::filesystem;
namespace lib = oa::data::replays;

void write(const fs::path& file, std::chrono::minutes ago) {
    std::ofstream(file) << "left";
    fs::last_write_time(file, fs::file_time_type::clock::now() - ago);
}

} // namespace

void test_scratch_files() {
    const fs::path recordings = oa::test::make_scratch_directory("oa-data-replays-scratch-");
    const fs::path folder = recordings / std::string(lib::replays_folder_name);
    fs::path first;
    {
        const lib::ScratchFile one(recordings, ".frame");
        const lib::ScratchFile two(recordings, ".frame");
        first = one.path();
        OA_CHECK(first.parent_path() == folder && first.extension() == ".frame");
        OA_CHECK(fs::is_regular_file(first) && fs::is_regular_file(two.path()));
        OA_CHECK(first != two.path());
    }
    OA_CHECK(fs::is_empty(folder));

    using std::chrono::minutes;
    for (const char* old : {"export-1.tkd", "export-1.tkd.part", "export-2.frame", "share.frame"})
        write(folder / old, minutes(61));
    for (const char* kept : {"index.json", "exported.json", "kept.json"})
        write(folder / kept, minutes(61));
    write(folder / "export-3.frame", minutes(59));
    lib::remove_left_over_scratch_files(recordings);
    int left = 0;
    for ([[maybe_unused]] const auto& entry : fs::directory_iterator(folder))
        ++left;
    OA_CHECK(left == 4 && fs::exists(folder / "export-3.frame"));

    // A folder that takes no file gives no name, and one that is not there is no failure.
    std::ofstream(recordings / "file") << "file";
    OA_CHECK(lib::ScratchFile(recordings / "file", ".frame").path().empty());
    lib::remove_left_over_scratch_files(recordings / "missing");
    std::error_code ignored;
    fs::remove_all(recordings, ignored);
}
