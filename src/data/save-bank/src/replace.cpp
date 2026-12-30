// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/save_bank/replace.hpp"

#include "oa/base/text.hpp"
#include "oa/platform/files.hpp"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <exception>
#include <string>
#include <system_error>
#include <tuple>

#if defined(_WIN32)
#include <io.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace oa::data::save_bank {
namespace {

namespace fs = std::filesystem;

/// The names tried for one new file.
constexpr int most_names = 100;
/// No save takes this long to write: a new file this old was left by a
/// program that ended in the middle of one.
constexpr std::chrono::hours left_over_age{1};
/// The links followed from one name to its file. More than this is a ring.
constexpr int most_links = 40;

/// Follows a file that is a symbolic link to the file it stands for, so that
/// the link stays and the file behind it is the one that is replaced.
///
/// @param file the file's name
/// @return the name of the file itself, which need not be there
fs::path behind_links(fs::path file) {
    std::error_code error;
    for (int links = 0; links < most_links && fs::is_symlink(file, error); ++links) {
        const fs::path target = fs::read_symlink(file, error);
        if (error)
            break;
        file = file.parent_path() / target;
    }
    return file;
}

/// Reports whether a file may be written over: there is none, or it opens for writing.
///
/// @param file the file
/// @return false for a file that may not be written to, for a folder and for a ring of links
bool may_replace(const fs::path& file) {
    std::error_code error;
    if (!fs::exists(file, error))
        return !fs::is_symlink(file, error);
    std::FILE* const open = platform::open_file(file, "r+b");
    if (open == nullptr)
        return false;
    std::fclose(open);
    return true;
}

/// Brings what was written to a stream to the disk.
///
/// @param stream the stream
/// @return false when a write failed; elsewhere than on Windows a disk that
///         takes no such request is no failure
bool flush_to_disk(std::FILE* stream) {
    if (std::fflush(stream) != 0)
        return false;
#if defined(_WIN32)
    return _commit(_fileno(stream)) == 0;
#else
    // Some disks tell of a write that failed only now.
    return ::fsync(::fileno(stream)) == 0 || (errno != EIO && errno != ENOSPC && errno != EDQUOT);
#endif
}

/// A file's new contents under a name of their own in its folder. Unless
/// place() gave them the file's name, they are removed.
class NewContents {
  public:

    /// Keeps both destination names out of the pool of temporary files.
    /// @param file the path to replace
    /// @param other the path of the other file in the pair
    NewContents(const fs::path& file, const fs::path& other) : file_(file), other_(other) {}

    NewContents(const NewContents&) = delete;
    NewContents& operator=(const NewContents&) = delete;

    ~NewContents() {
        std::error_code ignored;
        if (made_)
            fs::remove(name_, ignored);
    }

    /// Writes the contents and brings them to the disk.
    ///
    /// @param bytes the contents
    /// @return false when they could not be written whole
    bool write(std::span<const uint8_t> bytes) {
        std::FILE* const stream = make();
        if (stream == nullptr)
            return false;
#if !defined(_WIN32)
        // A save keeps the permissions it has, on a disk that holds any.
        std::error_code error;
        const auto mode = fs::status(file_, error).permissions();
        if (fs::exists(file_, error))
            std::ignore = ::fchmod(::fileno(stream), static_cast<mode_t>(mode));
#endif
        const bool written = std::fwrite(bytes.data(), 1, bytes.size(), stream) == bytes.size();
        const bool flushed = flush_to_disk(stream);
        return std::fclose(stream) == 0 && written && flushed;
    }

    /// Gives the contents the file's name.
    ///
    /// @return false when the system refused; the file is then as it was
    bool place() {
        if (platform::rename_over(name_, file_))
            return false;
        made_ = false;
        return true;
    }

  private:

    /// Makes an empty file under the first name that is free. The names are
    /// short whatever the save's is, so that every name that fits still saves.
    ///
    /// @return the file, open for writing; null when none can be made
    std::FILE* make() {
        for (int number = 0; number < most_names; ++number) {
            const auto name = "oa-save" + std::to_string(number) + ".tmp";
            if (base::text::iequals(name, platform::path_to_utf8(file_.filename())) ||
                base::text::iequals(name, platform::path_to_utf8(other_.filename())))
                continue;
            name_ = file_.parent_path() / name;
            std::FILE* stream = platform::open_file(name_, "wbx");
            // Another copy of the game may be writing a save under this name now.
            std::error_code error;
            if (stream == nullptr && errno == EEXIST) {
                if (!fs::is_regular_file(fs::symlink_status(name_, error)))
                    continue;
                const auto written = fs::last_write_time(name_, error);
                if (error || fs::file_time_type::clock::now() - written < left_over_age ||
                    !fs::remove(name_, error))
                    continue;
                stream = platform::open_file(name_, "wbx");
            }
            made_ = stream != nullptr;
            return stream;
        }
        return nullptr;
    }

    const fs::path& file_;
    const fs::path& other_;
    fs::path name_{};
    bool made_ = false;
};

} // namespace

bool replace_save(
    const fs::path& save,
    std::span<const uint8_t> bytes,
    const fs::path& note,
    std::string_view text
) noexcept {
    try {
        const fs::path save_file = behind_links(save);
        const fs::path note_file = behind_links(note);
        const bool noted = !text.empty() && may_replace(note_file);
        NewContents new_save(save_file, note_file);
        NewContents new_note(note_file, save_file);
        const std::span note_bytes(reinterpret_cast<const uint8_t*>(text.data()), text.size());
        if (!may_replace(save_file) || !new_save.write(bytes) ||
            (noted && !new_note.write(note_bytes)) || !new_save.place())
            return false;
        // A note can link back to the save, even one that did not exist until now.
        std::error_code error;
        if (noted && !fs::equivalent(save_file, note_file, error))
            std::ignore = new_note.place();
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

} // namespace oa::data::save_bank
