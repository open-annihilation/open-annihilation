// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What a folder holds, and a copy of it with its files' times: for a test
// that keeps a folder as it was at one step and goes on from there.
#pragma once

#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <utility>

namespace oa::test {

/// Every folder and file below a folder, by its path there. A file has its
/// bytes, a folder no text.
using FolderState = std::map<std::filesystem::path, std::string>;

/// Reads what a folder holds.
///
/// @param root the folder; one that is missing holds nothing
/// @return what it holds
/// @throws std::filesystem::filesystem_error when a folder cannot be read
[[nodiscard]] inline FolderState folder_state(const std::filesystem::path& root) {
    FolderState state;
    if (!std::filesystem::exists(root))
        return state;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root)) {
        std::string bytes;
        if (entry.is_regular_file()) {
            std::ifstream in(entry.path(), std::ios::binary);
            bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        }
        state.emplace(entry.path().lexically_relative(root), std::move(bytes));
    }
    return state;
}

/// Copies a folder and the times of its files.
///
/// @param from the folder; one that is missing makes an empty copy
/// @param to the copy, which does not exist yet
/// @throws std::filesystem::filesystem_error when something cannot be copied
inline void copy_folder(const std::filesystem::path& from, const std::filesystem::path& to) {
    std::filesystem::create_directories(to);
    if (!std::filesystem::exists(from))
        return;
    std::filesystem::copy(from, to, std::filesystem::copy_options::recursive);
    for (const auto& entry : std::filesystem::recursive_directory_iterator(from)) {
        if (entry.is_regular_file())
            std::filesystem::last_write_time(
                to / entry.path().lexically_relative(from), entry.last_write_time()
            );
    }
}

} // namespace oa::test
