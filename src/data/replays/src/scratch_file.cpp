// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/replays/scratch_file.hpp"

#include "oa/data/replays/replays.hpp"
#include "oa/platform/files.hpp"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <string>
#include <system_error>
#include <vector>

namespace oa::data::replays {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view scratch_start = "export-";
/// The name every share's scratch file had before each had its own.
constexpr std::string_view old_share_name = "share.frame";
constexpr int most_scratch_names = 10000;
/// Denied names after which the folder itself is taken to be closed.
constexpr int most_denied_names = 16;
/// No export leaves its scratch file alone for this long.
constexpr std::chrono::hours left_over_age{1};

fs::path scratch_folder(const fs::path& recordings) {
    return recordings / oa::platform::path_from_utf8(replays_folder_name);
}

} // namespace

ScratchFile::ScratchFile(const fs::path& recordings, std::string_view ending) {
    const fs::path folder = scratch_folder(recordings);
    std::error_code failed;
    fs::create_directories(folder, failed);
    int denied = 0;
    for (int number = 1; number < most_scratch_names; ++number) {
        fs::path file = folder / (std::string(scratch_start) + std::to_string(number));
        file += ending;
        errno = 0;
        if (std::FILE* const made = oa::platform::open_file(file, "wx")) {
            std::fclose(made);
            path_ = std::move(file);
            return;
        }
        // Windows denies the name of a file that is still being removed.
        if (errno == EACCES ? ++denied == most_denied_names : errno != EEXIST)
            return;
    }
}

ScratchFile::~ScratchFile() {
    std::error_code failed;
    if (!path_.empty())
        fs::remove(path_, failed);
}

void remove_left_over_scratch_files(const fs::path& recordings) {
    std::error_code failed;
    const auto now = fs::file_time_type::clock::now();
    std::vector<fs::path> left;
    for (fs::directory_iterator entry(scratch_folder(recordings), failed), end;
         !failed && entry != end;
         entry.increment(failed)) {
        const std::string name = oa::platform::path_to_utf8(entry->path().filename());
        std::error_code unread;
        if ((!name.starts_with(scratch_start) && name != old_share_name) ||
            !entry->is_regular_file(unread))
            continue;
        const auto written = entry->last_write_time(unread);
        if (!unread && now - written > left_over_age)
            left.push_back(entry->path());
    }
    for (const fs::path& file : left)
        fs::remove(file, failed);
}

} // namespace oa::data::replays
