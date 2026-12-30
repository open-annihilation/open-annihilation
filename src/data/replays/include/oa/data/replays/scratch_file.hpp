// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The scratch files an export writes in Recordings/.replays, which every running
// copy of the game shares.
#pragma once

#include <filesystem>
#include <string_view>

namespace oa::data::replays {

/// A scratch file of its own, for as long as this object lives.
///
/// The file is made empty under the first free name, `export-1` and so on, so no
/// other running copy of the game takes it. It is removed at the end. A program
/// that ends before that leaves it for remove_left_over_scratch_files.
class ScratchFile {
  public:

    /// Makes the file, and `.replays` when it is missing.
    ///
    /// @param recordings the Recordings folder
    /// @param ending the file's ending, `.frame` or `.tkd`
    ScratchFile(const std::filesystem::path& recordings, std::string_view ending);

    /// Removes the file.
    ~ScratchFile();
    ScratchFile(const ScratchFile&) = delete;
    ScratchFile& operator=(const ScratchFile&) = delete;

    /// @return the file, empty when none could be made
    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }

  private:

    std::filesystem::path path_{};
};

/// Removes the scratch files that programs which ended in the middle of an export
/// left. A file written to in the last hour is kept: another running copy of the
/// game may still need it. No failure is told.
///
/// @param recordings the Recordings folder
void remove_left_over_scratch_files(const std::filesystem::path& recordings);

} // namespace oa::data::replays
