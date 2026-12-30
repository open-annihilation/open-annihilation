// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Copying a base game and its expansions into the player's folder
// (content_copy.hpp). A folder is read as it stands, including a Wineskin
// drive_c, and a Windows installer supplies the same reads. Blocks are
// shared where the volume can do that; otherwise the bytes are copied. A
// stopped copy is continued from the bytes already written. The source is
// only read. The setup's scan recognises a published installer from its
// size, its name and a hash of its first and last megabyte; the copy and
// the installer check still read every byte.
#include "oa/app/game_files/content_copy.hpp"
#include "copy_steps.hpp"
#include "oa/app/game_files/disk_image_source.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/app/game_files/game_files_import.hpp"
#include "oa/base/sha256.hpp"
#include "oa/data/content_bundles/file_names.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/file_clone.hpp"
#include "oa/platform/file_time.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/game_installs.hpp"
#include "oa/platform/preferences.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <limits>
#include <optional>
#include <ostream>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace oa::app {

using namespace copy_steps;

namespace {

namespace bundles = oa::data::content_bundles;
namespace fs = std::filesystem;

constexpr int k_search_depth = 8;
constexpr std::size_t k_visit_limit = 20000;
constexpr std::size_t k_file_limit = 100000;

[[nodiscard]] bool folder_is_not_searched(const fs::path& folder);

constexpr int64_t k_check_time = 1600000000;

struct TableHit {
    const bundles::Bundle* bundle{};
    const bundles::ContentFile* file{};
};

[[nodiscard]] TableHit match_listed(
    std::span<const bundles::Bundle> table, std::string_view name, uint64_t size
) noexcept {
    for (const bundles::Bundle& bundle : table) {
        for (const bundles::ContentFile& file : bundle.files) {
            if (file.size != size)
                continue;
            if (bundles::names_match(name, file))
                return {&bundle, &file};
        }
    }
    return {};
}

[[nodiscard]] std::string fold_path_text(std::string text) {
    for (char& byte : text) {
        if (byte == '\\')
            byte = '/';
        else if (byte >= 'A' && byte <= 'Z')
            byte = static_cast<char>(byte - 'A' + 'a');
    }
    while (!text.empty() && text.back() == '/')
        text.pop_back();
    return text;
}

[[nodiscard]] std::string canonical_text(const fs::path& path) {
    std::error_code failure;
    fs::path resolved = fs::weakly_canonical(path, failure);
    if (failure)
        resolved = fs::absolute(path, failure);
    if (failure)
        resolved = path;
    return fold_path_text(path_to_utf8(resolved.lexically_normal()));
}

/// Reports whether `candidate` is `directory` or a file inside it.
[[nodiscard]] bool path_is_inside(const fs::path& candidate, const fs::path& directory) {
    if (candidate.empty() || directory.empty())
        return false;
    const std::string child = canonical_text(candidate);
    const std::string parent = canonical_text(directory);
    if (parent.empty())
        return false;
    if (child == parent)
        return true;
    if (child.size() <= parent.size())
        return false;
    return child.compare(0, parent.size(), parent) == 0 && child[parent.size()] == '/';
}

struct Level {
    fs::path path;
    int depth = 0;
};

[[nodiscard]] bool
has_known_child(const fs::path& directory, std::span<const bundles::Bundle> table) {
    std::error_code failure;
    fs::directory_iterator cursor(
        directory, fs::directory_options::skip_permission_denied, failure
    );
    if (failure)
        return false;
    const fs::directory_iterator end;
    while (cursor != end) {
        const fs::path child = cursor->path();
        std::error_code status_error;
        const fs::file_status status = cursor->symlink_status(status_error);
        cursor.increment(failure);
        if (status_error || fs::is_symlink(status) || !fs::is_regular_file(status)) {
            if (failure)
                break;
            continue;
        }
        std::error_code size_error;
        const auto size = fs::file_size(child, size_error);
        if (!size_error &&
            match_listed(table, path_to_utf8(child.filename()), size).file != nullptr)
            return true;
        if (failure)
            break;
    }
    return false;
}

[[nodiscard]] fs::path
find_named_directory(const fs::path& start, std::string_view wanted, int max_depth) {
    std::vector<Level> pending;
    pending.push_back(Level{start, 0});
    std::size_t cursor = 0;
    std::size_t visits = 0;
    while (cursor < pending.size() && visits < k_visit_limit) {
        const Level current = pending[cursor++];
        ++visits;
        std::error_code failure;
        fs::directory_iterator it(
            current.path, fs::directory_options::skip_permission_denied, failure
        );
        if (failure)
            continue;
        const fs::directory_iterator end;
        while (it != end && visits < k_visit_limit) {
            const fs::path child = it->path();
            std::error_code status_error;
            const fs::file_status status = it->symlink_status(status_error);
            it.increment(failure);
            if (status_error || fs::is_symlink(status) || !fs::is_directory(status)) {
                if (failure)
                    break;
                continue;
            }
            if (folder_is_not_searched(child)) {
                if (failure)
                    break;
                continue;
            }
            if (bundles::same_path(path_to_utf8(child.filename()), wanted))
                return child;
            if (current.depth + 1 < max_depth)
                pending.push_back(Level{child, current.depth + 1});
            if (failure)
                break;
        }
    }
    return {};
}

[[nodiscard]] int depth_between(const fs::path& parent, const fs::path& child) {
    const fs::path relative = child.lexically_relative(parent);
    int depth = 0;
    for (const fs::path& part : relative) {
        if (part == "..")
            return 0;
        if (part != ".")
            ++depth;
    }
    return depth;
}

[[nodiscard]] fs::path find_shallow_root(
    const fs::path& start, int start_depth, int max_depth, std::span<const bundles::Bundle> table
) {
    std::vector<Level> pending;
    pending.push_back(Level{start, start_depth});
    std::size_t cursor = 0;
    std::size_t visits = 0;
    while (cursor < pending.size() && visits < k_visit_limit) {
        const Level current = pending[cursor++];
        ++visits;
        if (has_known_child(current.path, table))
            return current.path;
        if (current.depth >= max_depth)
            continue;
        std::error_code failure;
        fs::directory_iterator it(
            current.path, fs::directory_options::skip_permission_denied, failure
        );
        if (failure)
            continue;
        const fs::directory_iterator end;
        while (it != end && visits < k_visit_limit) {
            const fs::path child = it->path();
            std::error_code status_error;
            const fs::file_status status = it->symlink_status(status_error);
            it.increment(failure);
            if (!status_error && !fs::is_symlink(status) && fs::is_directory(status) &&
                !folder_is_not_searched(child))
                pending.push_back(Level{child, current.depth + 1});
            if (failure)
                break;
        }
    }
    return {};
}

[[nodiscard]] fs::path
find_game_root(const fs::path& folder, std::span<const bundles::Bundle> table) {
    if (has_known_child(folder, table))
        return folder;
    const fs::path drive = find_named_directory(folder, "drive_c", k_search_depth);
    const fs::path search_from = drive.empty() ? folder : drive;
    const int start_depth = drive.empty() ? 0 : depth_between(folder, drive);
    const fs::path found = find_shallow_root(search_from, start_depth, k_search_depth, table);
    if (!found.empty())
        return found;
    return folder;
}

[[nodiscard]] std::string relative_posix(const fs::path& root, const fs::path& file) {
    const fs::path relative = file.lexically_relative(root);
    std::string name;
    for (const fs::path& part : relative) {
        if (part == "." || part == "..")
            return {};
        if (!name.empty())
            name.push_back('/');
        name += path_to_utf8(part);
    }
    return name;
}

/// Lists the files below a folder.
///
/// @param root the folder
/// @param whole true for a folder known to be the game's: every folder in it is
///        read, whatever its name, and one too large to read whole is refused
/// @param[out] files the files, replaced
/// @param[out] error why they could not be listed; may be null
/// @return true when `files` is the listing
[[nodiscard]] bool list_tree(
    const fs::path& root, bool whole, std::vector<ContentSourceFile>& files, std::string* error
) {
    files.clear();
    std::vector<Level> pending;
    pending.push_back(Level{root, 0});
    std::size_t cursor = 0;
    std::size_t visits = 0;
    bool saw_root = false;
    while (cursor < pending.size() && visits < k_visit_limit && files.size() < k_file_limit) {
        const Level current = pending[cursor++];
        ++visits;
        std::error_code failure;
        fs::directory_iterator it(
            current.path, fs::directory_options::skip_permission_denied, failure
        );
        if (failure) {
            if (!saw_root) {
                set_error(error, "the folder could not be read");
                return false;
            }
            continue;
        }
        saw_root = true;
        const fs::directory_iterator end;
        while (it != end && files.size() < k_file_limit) {
            const fs::path child = it->path();
            std::error_code status_error;
            const fs::file_status status = it->symlink_status(status_error);
            it.increment(failure);
            if (status_error || fs::is_symlink(status)) {
                if (failure)
                    break;
                continue;
            }
            if (fs::is_directory(status)) {
                if (whole || (current.depth + 1 < k_search_depth && !folder_is_not_searched(child)))
                    pending.push_back(Level{child, current.depth + 1});
            } else if (fs::is_regular_file(status)) {
                ContentSourceFile listed;
                listed.name = relative_posix(root, child);
                if (!listed.name.empty()) {
                    std::error_code size_error;
                    const auto size = fs::file_size(child, size_error);
                    std::error_code time_error;
                    const auto stamp = fs::last_write_time(child, time_error);
                    if (!size_error) {
                        listed.size = size;
                        if (!time_error)
                            listed.modified = oa::platform::file_seconds_since_1970(stamp);
                        files.push_back(std::move(listed));
                    }
                }
            }
            if (failure)
                break;
        }
    }
    if (whole && (cursor < pending.size() || files.size() >= k_file_limit)) {
        set_error(error, "the folder holds more files than an installation");
        return false;
    }
    return true;
}

/// Prefers the spelling in the listing. Two player folders differing only in case may
/// hold different saves, so the first match without regard to case is only a fallback.
[[nodiscard]] bool
resolve_child(const fs::path& directory, std::string_view part, bool as_file, fs::path& resolved) {
    std::error_code failure;
    fs::directory_iterator it(directory, fs::directory_options::skip_permission_denied, failure);
    if (failure)
        return false;
    fs::path fallback;
    const fs::directory_iterator end;
    while (it != end) {
        const fs::path child = it->path();
        std::error_code status_error;
        const fs::file_status status = it->symlink_status(status_error);
        it.increment(failure);
        if (status_error || fs::is_symlink(status)) {
            if (failure)
                break;
            continue;
        }
        const bool kind_ok = as_file ? fs::is_regular_file(status) : fs::is_directory(status);
        if (kind_ok) {
            const auto name = path_to_utf8(child.filename());
            if (name == part) {
                resolved = child;
                return true;
            }
            if (fallback.empty() && bundles::same_path(name, part))
                fallback = child;
        }
        if (failure)
            break;
    }
    if (fallback.empty())
        return false;
    resolved = std::move(fallback);
    return true;
}

} // namespace

bool hash_whole_file(
    const fs::path& path,
    oa::base::sha256::Digest& digest,
    uint64_t& size,
    int64_t& modified,
    const std::atomic<bool>* stop
) {
    std::error_code failure;
    if (!fs::is_regular_file(path, failure))
        return false;
    const auto stamp = fs::last_write_time(path, failure);
    if (failure)
        return false;
    const OwnedFile input(oa::platform::open_file(path, "rb"));
    if (!input)
        return false;
    oa::base::sha256::Hasher hasher;
    std::vector<uint8_t> buffer(64 * 1024);
    uint64_t got = 0;
    while (true) {
        if (stopped_now(stop))
            return false;
        const std::size_t read = std::fread(buffer.data(), 1, buffer.size(), input.get());
        oa::base::sha256::update(hasher, std::span<const uint8_t>(buffer.data(), read));
        got += read;
        if (read < buffer.size())
            break;
    }
    if (std::ferror(input.get()) != 0)
        return false;
    digest = oa::base::sha256::finish(hasher);
    size = got;
    modified = oa::platform::file_seconds_since_1970(stamp);
    return true;
}

namespace {

[[nodiscard]] std::size_t recorded_index(const ContentRecord& record, std::string_view copy_name) {
    for (std::size_t index = 0; index < record.files.size(); ++index) {
        if (record.files[index].copy_name == copy_name)
            return index;
    }
    return record.files.size();
}

[[nodiscard]] bool set_modified(const fs::path& path, int64_t modified, std::string* error) {
    std::error_code failure;
    fs::last_write_time(path, oa::platform::file_time_from_seconds(modified), failure);
    if (failure) {
        set_error(error, "the copied file's time could not be set");
        return false;
    }
    return true;
}

} // namespace

bool file_matches_record(
    const fs::path& dest, const ContentRecordFile& recorded, uint64_t expected
) {
    std::error_code failure;
    if (!fs::is_regular_file(dest, failure))
        return false;
    const auto size = fs::file_size(dest, failure);
    if (failure || size != expected || recorded.size != expected)
        return false;
    const auto stamp = fs::last_write_time(dest, failure);
    if (failure)
        return false;
    return oa::platform::file_seconds_since_1970(stamp) == recorded.modified;
}

const ContentRecordFile*
find_recorded(const ContentRecord& record, std::string_view copy_name) noexcept {
    for (const ContentRecordFile& item : record.files) {
        if (item.copy_name == copy_name)
            return &item;
    }
    return nullptr;
}

void record_file(ContentRecord& record, ContentRecordFile file) {
    const auto held =
        std::ranges::find(record.files, file.copy_name, &ContentRecordFile::copy_name);
    if (held == record.files.end())
        record.files.push_back(std::move(file));
    else
        *held = std::move(file);
}

namespace {

/// A file the source holds, and what the player's folder has of it.
struct PlannedFile {
    MatchedContentFile matched{};
    const bundles::Bundle* bundle{};
    fs::path dest{};
    fs::path partial{};
    uint64_t prefix{}; ///< bytes an earlier copy left in `partial`
    bool complete{};   ///< it is stored and recorded
    bool shareable{};  ///< the disk may be asked to share its blocks

    /// Places it in a folder, and looks what an earlier copy left there.
    ///
    /// @param folder its bundle's folder, or that folder among the waiting files
    void place_in(const fs::path& folder) {
        dest = stored_path(folder, matched.copy_name);
        partial = partial_path(dest);
        prefix = regular_size(partial);
        if (prefix > matched.size) {
            remove_file(partial);
            prefix = 0;
        }
    }
};

[[nodiscard]] bool duplicate_file(const fs::path& from, const fs::path& to, std::string* error) {
    remove_file(to);
    std::string share_error;
    if (oa::platform::blocks_can_be_shared(from, to.parent_path()) &&
        oa::platform::share_file_blocks(from, to, &share_error))
        return true;
    std::error_code failure;
    fs::copy_file(from, to, fs::copy_options::overwrite_existing, failure);
    if (failure) {
        set_error(error, "a file could not be copied");
        return false;
    }
    return true;
}

constexpr std::string_view k_rev_bytes = "rev31-fixture\n";
constexpr std::string_view k_zrb_bytes = "zrb-fixture\n";
constexpr std::string_view k_campaign_bytes = "campaign-fixture\n";

[[nodiscard]] bool load_bytes(const fs::path& path, std::string& bytes, std::string& reason) {
    const OwnedFile input(oa::platform::open_file(path, "rb"));
    if (!input) {
        reason = "a copied file could not be read";
        return false;
    }
    bytes.clear();
    char buffer[4096];
    while (true) {
        const std::size_t read = std::fread(buffer, 1, sizeof buffer, input.get());
        if (read > 0)
            bytes.append(buffer, read);
        if (read < sizeof buffer)
            break;
    }
    if (std::ferror(input.get()) != 0) {
        reason = "a copied file could not be read";
        return false;
    }
    return true;
}

struct SourceStamp {
    fs::path path;
    uint64_t size{};
    int64_t modified{};
    std::string bytes;
};

[[nodiscard]] bool
stamp_tree(const fs::path& root, std::vector<SourceStamp>& stamps, std::string& reason) {
    stamps.clear();
    std::error_code failure;
    fs::directory_iterator it(root, fs::directory_options::skip_permission_denied, failure);
    if (failure) {
        reason = "the fixture could not be read";
        return false;
    }
    // The fixture is shallow: one directory of archives and one Data folder.
    std::vector<fs::path> pending;
    pending.push_back(root);
    std::size_t cursor = 0;
    while (cursor < pending.size()) {
        const fs::path directory = pending[cursor++];
        fs::directory_iterator cursor_it(
            directory, fs::directory_options::skip_permission_denied, failure
        );
        if (failure)
            continue;
        const fs::directory_iterator end;
        while (cursor_it != end) {
            const fs::path child = cursor_it->path();
            std::error_code status_error;
            const fs::file_status status = cursor_it->symlink_status(status_error);
            cursor_it.increment(failure);
            if (status_error || fs::is_symlink(status)) {
                if (failure)
                    break;
                continue;
            }
            if (fs::is_directory(status)) {
                pending.push_back(child);
            } else if (fs::is_regular_file(status)) {
                SourceStamp stamp;
                stamp.path = child;
                stamp.size = regular_size(child);
                const auto written = fs::last_write_time(child, status_error);
                if (status_error) {
                    reason = "the fixture's time could not be read";
                    return false;
                }
                stamp.modified = oa::platform::file_seconds_since_1970(written);
                if (!load_bytes(child, stamp.bytes, reason))
                    return false;
                stamps.push_back(std::move(stamp));
            }
            if (failure)
                break;
        }
    }
    return true;
}

[[nodiscard]] bool stamps_unchanged(const std::vector<SourceStamp>& stamps, std::string& reason) {
    for (const SourceStamp& stamp : stamps) {
        if (regular_size(stamp.path) != stamp.size) {
            reason = "the source changed size";
            return false;
        }
        std::error_code failure;
        const auto written = fs::last_write_time(stamp.path, failure);
        if (failure || oa::platform::file_seconds_since_1970(written) != stamp.modified) {
            reason = "the source changed time";
            return false;
        }
        std::string bytes;
        if (!load_bytes(stamp.path, bytes, reason))
            return false;
        if (bytes != stamp.bytes) {
            reason = "the source changed bytes";
            return false;
        }
    }
    return true;
}

struct StopAfterFile {
    std::atomic<bool>* flag{};
    int finished{};
};

void stop_after_one_file(void* context, const CopyProgress& progress) {
    auto* state = static_cast<StopAfterFile*>(context);
    if (state->finished > 0 || !progress.file_finished)
        return;
    state->finished = 1;
    state->flag->store(true);
}

[[nodiscard]] bool write_fixture_file(
    const fs::path& install, std::string_view copy_name, std::string_view bytes, std::string& reason
) {
    const fs::path dest = stored_path(install, copy_name);
    std::error_code failure;
    fs::create_directories(dest.parent_path(), failure);
    if (failure) {
        reason = "the fixture could not be written";
        return false;
    }
    const auto* data = reinterpret_cast<const uint8_t*>(bytes.data());
    if (!oa::platform::replace_file(dest, std::span<const uint8_t>(data, bytes.size()), &reason)) {
        if (reason.empty())
            reason = "the fixture could not be written";
        return false;
    }
    fs::last_write_time(dest, oa::platform::file_time_from_seconds(k_check_time), failure);
    if (failure) {
        reason = "the fixture's time could not be set";
        return false;
    }
    return true;
}

// A finished copy leaves no file whose name ends in .part.
[[nodiscard]] bool partial_left(const fs::path& root) {
    std::error_code failure;
    if (!fs::exists(root, failure))
        return false;
    fs::recursive_directory_iterator cursor(
        root, fs::directory_options::skip_permission_denied, failure
    );
    if (failure)
        return true;
    const fs::recursive_directory_iterator end;
    while (cursor != end) {
        const fs::path child = cursor->path();
        cursor.increment(failure);
        if (child.extension() == ".part")
            return true;
        if (failure)
            return true;
    }
    return false;
}

/// A folder whose name cannot hold the game is not walked while a root is sought.
///
/// @param folder the folder
/// @return true when a search leaves it unopened
[[nodiscard]] bool folder_is_not_searched(const fs::path& folder) {
    return oa::platform::game_installs::folder_cannot_hold_game(path_to_utf8(folder.filename()));
}

/// Bytes hashed from each end of a published installer. A file shorter than
/// this contributes only its own bytes, once.
constexpr uint64_t k_installer_end_bytes = uint64_t{1024} * 1024;

/// One published installer the setup can name without reading the archive.
/// The digest is the SHA-256 of the first megabyte followed by the last.
struct PublishedListing {
    uint64_t size{};
    oa::base::sha256::Digest ends{};
    std::span<const std::string_view> absent{};
};

/// Copy names the Windows Commander Pack installer does not hold.
constexpr std::string_view k_windows_installer_absent[]{"TADemo.hpi"};
/// Copy names the macOS Commander Pack installer does not hold.
constexpr std::string_view k_macos_installer_absent[]{
    "TADemo.hpi",
    "music/0.mp3",
    "music/13.mp3",
    "afark.ufo",
    "aflea.ufo",
    "ascarab.ufo",
    "cormabm.ufo",
    "cornecro.ufo",
    "corplas.ufo",
};
/// Copy names the older-Mac Commander Pack disk image does not hold.
constexpr std::string_view k_older_mac_installer_absent[]{
    "TADemo.hpi",
    "afark.ufo",
    "aflea.ufo",
    "ascarab.ufo",
    "cormabm.ufo",
    "cornecro.ufo",
    "corplas.ufo",
};

/// The three published installers, keyed by the size in the known-installer table.
constexpr PublishedListing k_published_listings[]{
    PublishedListing{
        1093885504,
        oa::base::sha256::parse_hex(
            "287ea8b5533b405f929299dbcb381e688af5cd16613f65f388b1363badd00d92"
        )
            .value(),
        k_windows_installer_absent,
    },
    PublishedListing{
        2559350261,
        oa::base::sha256::parse_hex(
            "a539de6828a04e0b6458787be7b646d23293c39eb31162004179189e0aad5656"
        )
            .value(),
        k_macos_installer_absent,
    },
    PublishedListing{
        1144736288,
        oa::base::sha256::parse_hex(
            "ec4b57fb6079b349460cde5e52a7b6d485808bc8d94cd62f06ea2eba1ed3b19c"
        )
            .value(),
        k_older_mac_installer_absent,
    },
};

/// Finds the listing of an installer size.
///
/// @param size the file's size
/// @return the listing, or null
[[nodiscard]] const PublishedListing* published_listing(uint64_t size) noexcept {
    for (const PublishedListing& listing : k_published_listings) {
        if (listing.size == size)
            return &listing;
    }
    return nullptr;
}

/// Hashes the first megabyte of a file and, when the file is longer, the last.
///
/// @param file the file
/// @param size its size
/// @param[out] digest the hash
/// @param[out] error why the file could not be read; may be null
/// @return true when `digest` is that hash
[[nodiscard]] bool hash_installer_ends(
    const fs::path& file, uint64_t size, oa::base::sha256::Digest& digest, std::string* error
) {
    const OwnedFile opened(oa::platform::open_file(file, "rb"));
    if (!opened) {
        set_error(error, "the file could not be read");
        return false;
    }
    const uint64_t head = std::min(size, k_installer_end_bytes);
    const uint64_t tail = size > k_installer_end_bytes ? std::min(size, k_installer_end_bytes) : 0;
    const uint64_t longest = std::max(head, tail);
    std::vector<uint8_t> buffer(static_cast<std::size_t>(longest));
    if (!read_exact(opened.get(), std::span(buffer).first(static_cast<std::size_t>(head)))) {
        set_error(error, "the file could not be read");
        return false;
    }
    oa::base::sha256::Hasher hasher;
    oa::base::sha256::update(
        hasher, std::span<const uint8_t>(buffer.data(), static_cast<std::size_t>(head))
    );
    if (tail > 0) {
        if (!seek_file(opened.get(), size - tail) ||
            !read_exact(opened.get(), std::span(buffer).first(static_cast<std::size_t>(tail)))) {
            set_error(error, "the file could not be read");
            return false;
        }
        oa::base::sha256::update(
            hasher, std::span<const uint8_t>(buffer.data(), static_cast<std::size_t>(tail))
        );
    }
    digest = oa::base::sha256::finish(hasher);
    return true;
}

/// Tells whether a copy name is one the installer does not hold.
///
/// @param absent the names
/// @param copy_name the bundle's copy name
/// @return true when the installer does not hold it
[[nodiscard]] bool
copy_name_absent(std::span<const std::string_view> absent, std::string_view copy_name) noexcept {
    for (const std::string_view name : absent) {
        if (bundles::same_path(name, copy_name))
            return true;
    }
    return false;
}

/// The published installers are the Commander Pack. Another title's files
/// are not among what those installers hold.
///
/// @param bundle a row of the content table
/// @return true when the installer is a source of this bundle
[[nodiscard]] bool commander_pack_bundle(const bundles::Bundle& bundle) noexcept {
    // The published installers are Total Annihilation's Commander Pack, demo included.
    return bundles::bundle_of_game(bundle, oa::platform::total_annihilation().id, true);
}

} // namespace

std::string_view unattended_copy_refusal() noexcept {
    return "Open Annihilation has no copy of the game in its own folder, and this run does not "
           "make one. Start the game so it can copy the files, or name a folder with --game-dir "
           "PATH.";
}

bool archive_copy_name(std::string_view copy_name) noexcept {
    constexpr std::string_view suffixes[] = {".hpi", ".ufo", ".ccx", ".gp3"};
    for (const std::string_view suffix : suffixes) {
        if (copy_name.size() > suffix.size() &&
            bundles::same_path(copy_name.substr(copy_name.size() - suffix.size()), suffix))
            return true;
    }
    return false;
}

FolderContentSource::FolderContentSource(
    fs::path folder, std::span<const bundles::Bundle> table, bool search
)
    : folder_(std::move(folder)), bundles_(table), search_(search) {
}

std::string FolderContentSource::origin() const {
    return path_to_utf8(folder_);
}

bool FolderContentSource::open(std::string* error) {
    if (opened_)
        return true;
    std::error_code failure;
    if (!fs::is_directory(folder_, failure)) {
        set_error(error, "the folder could not be read");
        return false;
    }
    root_ = search_ ? find_game_root(folder_, bundles_) : folder_;
    opened_ = true;
    return true;
}

bool FolderContentSource::list(std::vector<ContentSourceFile>& files, std::string* error) {
    if (!open(error))
        return false;
    return list_tree(root_, !search_, files, error);
}

bool FolderContentSource::locate(std::string_view name, fs::path& resolved, std::string* error) {
    if (!open(error))
        return false;
    if (!safe_copy_name(name)) {
        set_error(error, "the file could not be found");
        return false;
    }
    const auto parts = parts_of(name);
    fs::path current = root_;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        fs::path next;
        const bool last = index + 1 == parts.size();
        if (!resolve_child(current, parts[index], last, next)) {
            set_error(error, "the file could not be found");
            return false;
        }
        current = std::move(next);
    }
    resolved = std::move(current);
    return true;
}

fs::path FolderContentSource::disk_root() const {
    return opened_ ? root_ : folder_;
}

bool FolderContentSource::stream_file(
    const StreamRequest& request, StreamResult& result, std::string* error
) {
    result = {};
    fs::path path;
    if (!locate(request.name, path, error))
        return false;
    std::error_code failure;
    const uint64_t size = fs::file_size(path, failure);
    const OwnedFile file(failure ? nullptr : oa::platform::open_file(path, "rb"));
    if (!file) {
        set_error(error, "the file could not be read");
        return false;
    }
    const auto read = [&](uint64_t offset, std::span<uint8_t> out, std::string* why) {
        if (seek_file(file.get(), offset) && read_exact(file.get(), out))
            return true;
        set_error(why, "the file could not be read");
        return false;
    };
    return stream_from(request, size, read, result, error);
}

ContentRecord read_content_record(const fs::path& file, std::string* error) {
    return oa::data::content_bundles::read_bundle_folder_record(file.parent_path(), error);
}

bool write_content_record(const fs::path& file, const ContentRecord& record, std::string* error) {
    if (record.files.empty())
        return true;
    const std::optional<std::string> text =
        oa::data::content_bundles::format_content_record(record);
    if (!text) {
        set_error(error, "the record could not be written");
        return false;
    }
    const auto* bytes = reinterpret_cast<const uint8_t*>(text->data());
    if (!oa::platform::replace_file(file, std::span<const uint8_t>(bytes, text->size()), error))
        return false;
    note_content_bundles_changed();
    return true;
}

fs::path bundle_folder(const fs::path& user_folder, const bundles::Bundle& bundle) {
    const fs::path id{std::string(bundle.id)};
    if (bundle.kind == bundles::Kind::base_game)
        return user_folder / std::string(managed_games_folder) / id;
    if (bundle.extends.empty())
        return user_folder / std::string(managed_expansions_folder) / id;
    return user_folder / std::string(managed_expansions_folder) / std::string(bundle.extends[0]) /
           id;
}

fs::path clear_for_copy(
    const fs::path& user_folder, const bundles::Bundle& bundle, std::string_view copy_name
) {
    fs::path folder = bundle_folder(user_folder, bundle);
    const fs::path old = stored_path(folder, copy_name);
    remove_file(old);
    std::error_code failure;
    if (!fs::is_regular_file(old, failure))
        return folder;
    folder = bundle_folder(user_folder / std::string(waiting_content_folder), bundle);
    remove_file(stored_path(folder, copy_name));
    return folder;
}

bool record_waiting_file(
    const fs::path& folder,
    std::string_view bundle_id,
    std::string_view source,
    ContentRecordFile file,
    std::string* error
) {
    ContentRecord record = record_to_fill(folder, bundle_id, source, nullptr);
    record_file(record, std::move(file));
    return write_content_record(folder / std::string(content_record_name), record, error);
}

bool content_waits(const fs::path& user_folder, std::span<const bundles::Bundle> table) {
    const fs::path root = user_folder / std::string(waiting_content_folder);
    std::error_code failure;
    return !user_folder.empty() && fs::is_directory(root, failure) &&
           std::ranges::any_of(table, [&](const bundles::Bundle& bundle) {
               return fs::exists(
                   bundle_folder(root, bundle) / std::string(content_record_name), failure
               );
           });
}

bool place_waiting_bundle(
    const fs::path& waiting, const fs::path& folder, ContentTarget target, std::string& error
) {
    const std::string name(content_record_name);
    const ContentRecord next = read_content_record(waiting / name, &error);
    if (next.io_error)
        return false;
    std::error_code failure;
    if (!next.valid || !fs::is_directory(folder, failure))
        return true;
    ContentRecord record = record_to_fill(folder, next.bundle_id, next.source, &error);
    if (record.io_error)
        return false;
    bool placed = true;
    for (const ContentRecordFile& file : next.files) {
        if (!safe_copy_name(file.copy_name))
            continue;
        const fs::path from = stored_path(waiting, file.copy_name);
        const fs::path to = target != nullptr ? target(folder, file.copy_name)
                                              : stored_path(folder, file.copy_name);
        failure.clear();
        if (game_files::passes_through_link(folder.parent_path(), to)) {
            failure = std::make_error_code(std::errc::too_many_symbolic_link_levels);
        } else if (fs::is_regular_file(from, failure)) {
            fs::create_directories(to.parent_path(), failure);
            if (!failure)
                fs::rename(from, to, failure);
        } else if (file_matches_record(to, file, file.size)) {
            failure.clear(); // moved by a run that ended before it was recorded
        } else {
            continue;
        }
        if (failure) {
            error = file.copy_name + ": " + failure.message();
            placed = false;
            continue;
        }
        record_file(record, file);
    }
    return write_content_record(folder / name, record, &error) && placed;
}

bool describe_source(
    ContentSource& source,
    std::span<const bundles::Bundle> table,
    SourceDescription& described,
    std::string* error
) {
    described = {};
    std::vector<ContentSourceFile> listed;
    if (!source.list(listed, error))
        return false;
    std::vector<char> used(listed.size(), 0);
    for (const bundles::Bundle& bundle : table) {
        bool held = false;
        for (const bundles::ContentFile& file : bundle.files) {
            bool found = false;
            for (std::size_t index = 0; index < listed.size(); ++index) {
                if (used[index] != 0 || listed[index].size != file.size)
                    continue;
                if (!bundles::names_match(listed[index].name, file))
                    continue;
                used[index] = 1;
                MatchedContentFile matched;
                matched.bundle_id = std::string(bundle.id);
                matched.copy_name = std::string(file.copy_name);
                matched.source_name = listed[index].name;
                matched.size = listed[index].size;
                matched.modified = listed[index].modified;
                described.bytes_to_copy += matched.size;
                described.matched.push_back(std::move(matched));
                held = true;
                found = true;
                break;
            }
            if (!found) {
                MissingContentFile missing;
                missing.bundle_id = std::string(bundle.id);
                missing.copy_name = std::string(file.copy_name);
                for (std::size_t index = 0; index < listed.size(); ++index) {
                    if (used[index] != 0 || !bundles::names_match(listed[index].name, file))
                        continue;
                    if (listed[index].size != file.size) {
                        missing.different_size = true;
                        missing.source_size = listed[index].size;
                    }
                }
                described.missing.push_back(std::move(missing));
            }
        }
        if (held)
            described.bundles.push_back(std::string(bundle.id));
    }
    return true;
}

bool is_published_installer_name(const fs::path& file, const bundles::Installer& installer) {
    return bundles::same_path(path_to_utf8(file.filename()), installer.file_name);
}

std::span<const std::string_view> installer_not_held(const bundles::Installer& installer) noexcept {
    const PublishedListing* listing = published_listing(installer.size);
    if (listing == nullptr)
        return {};
    return listing->absent;
}

bool describe_published_holdings(
    const bundles::Installer& installer, SourceDescription& described
) {
    described = {};
    const PublishedListing* listing = published_listing(installer.size);
    if (listing == nullptr)
        return false;
    for (const bundles::Bundle& bundle : bundles::bundles()) {
        if (!commander_pack_bundle(bundle))
            continue;
        bool held = false;
        for (const bundles::ContentFile& file : bundle.files) {
            if (copy_name_absent(listing->absent, file.copy_name)) {
                MissingContentFile missing;
                missing.bundle_id = std::string(bundle.id);
                missing.copy_name = std::string(file.copy_name);
                described.missing.push_back(std::move(missing));
                continue;
            }
            MatchedContentFile matched;
            matched.bundle_id = std::string(bundle.id);
            matched.copy_name = std::string(file.copy_name);
            matched.source_name = matched.copy_name;
            matched.size = file.size;
            described.bytes_to_copy += matched.size;
            described.matched.push_back(std::move(matched));
            held = true;
        }
        if (held)
            described.bundles.push_back(std::string(bundle.id));
    }
    return true;
}

bool describe_published_installer(
    const fs::path& file, SourceDescription& described, std::string* error
) {
    described = {};
    std::error_code failure;
    if (!fs::is_regular_file(file, failure) || failure) {
        set_error(error, "the file could not be read");
        return false;
    }
    const auto raw_size = fs::file_size(file, failure);
    if (failure) {
        set_error(error, "the file could not be read");
        return false;
    }
    const uint64_t size = raw_size;
    const bundles::Installer* installer = bundles::find_installer(size);
    if (installer == nullptr || !is_published_installer_name(file, *installer)) {
        set_error(error, "the file is not a known installer");
        return false;
    }
    const PublishedListing* listing = published_listing(size);
    if (listing == nullptr) {
        set_error(error, "the file is not a known installer");
        return false;
    }
    oa::base::sha256::Digest ends;
    if (!hash_installer_ends(file, size, ends, error))
        return false;
    if (ends != listing->ends) {
        set_error(error, "the file is not a known installer");
        return false;
    }
    return describe_published_holdings(*installer, described);
}

bool managed_base_present(const fs::path& user_folder, std::span<const bundles::Bundle> table) {
    for (const bundles::Bundle& bundle : table) {
        if (bundle.kind != bundles::Kind::base_game)
            continue;
        const fs::path record_path =
            bundle_folder(user_folder, bundle) / std::string(content_record_name);
        const ContentRecord record = read_content_record(record_path, nullptr);
        if (bundles::record_complete(bundle, record))
            return true;
    }
    return false;
}

bool stop_for_changed_archives(
    const SourceDescription& described,
    const CopyRequest& request,
    std::string_view game,
    CopyResult& result
) {
    // An archive of a base game or of an expansion at another size: the
    // place was changed, by a mod or another program. Nothing is copied
    // or recorded, so no half-done copy is taken as made. Such a file is
    // one of its bundle's files held under its name, so the bundle is
    // there; a bundle the place holds none of has nothing to stop on.
    for (const MissingContentFile& missing : described.missing) {
        if (!missing.different_size || !archive_copy_name(missing.copy_name))
            continue;
        for (const bundles::Bundle& bundle : request.bundles) {
            if (bundle.id != missing.bundle_id)
                continue;
            for (const bundles::ContentFile& file : bundle.files) {
                if (file.copy_name != missing.copy_name)
                    continue;
                ChangedContentFile changed;
                changed.bundle_id = missing.bundle_id;
                changed.copy_name = missing.copy_name;
                changed.source_size = missing.source_size;
                changed.size = file.size;
                result.changed.push_back(std::move(changed));
                const std::string line = missing.copy_name + " of " +
                                         std::string(bundle.english_name) +
                                         " is not copied: the source holds it at " +
                                         std::to_string(missing.source_size) + " bytes, not " +
                                         std::to_string(file.size);
                say_line(request.news, line);
            }
        }
    }
    if (result.changed.empty())
        return false;
    std::string sizes;
    for (const ChangedContentFile& changed : result.changed) {
        sizes += sizes.empty() ? "" : "; ";
        sizes += changed.copy_name + " is " + std::to_string(changed.source_size) + " bytes, not " +
                 std::to_string(changed.size);
    }
    const std::string name(game);
    result.status = CopyStatus::changed;
    result.error = "This " + name + " has been changed, as a mod or another program changes it (" +
                   sizes + "). Open Annihilation needs a fresh " + name +
                   " install, without mods, to set up its copy. Nothing was copied.";
    const std::string line = "Nothing was copied: this " + name + " has been changed.";
    say_line(request.news, line);
    return true;
}

namespace {

/// Finds a bundle of a table.
///
/// @param table the table
/// @param id the bundle's id
/// @return the bundle; null when the table has none of that id
[[nodiscard]] const bundles::Bundle*
bundle_in(std::span<const bundles::Bundle> table, std::string_view id) {
    const auto found = std::ranges::find(table, id, &bundles::Bundle::id);
    return found == table.end() ? nullptr : &*found;
}

/// Looks what the player's folder has of each file the source holds.
///
/// @param described the source; its matched files go into the plan
/// @param request the copy
/// @param[out] planned the files, in the source's order
/// @param[in,out] result left failed when they cannot be planned
/// @return true when they are
[[nodiscard]] bool plan_files(
    SourceDescription& described,
    const CopyRequest& request,
    std::vector<PlannedFile>& planned,
    CopyResult& result
) {
    planned.reserve(described.matched.size());
    ContentRecord record;
    std::string problem;
    for (MatchedContentFile& matched : described.matched) {
        if (!safe_copy_name(matched.copy_name)) {
            fail_copy(result, "a file name cannot be stored");
            return false;
        }
        const auto* bundle = bundle_in(request.bundles, matched.bundle_id);
        if (bundle == nullptr) {
            fail_copy(result, "a bundle could not be found");
            return false;
        }
        const fs::path folder = bundle_folder(request.user_folder, *bundle);
        if (record.bundle_id != matched.bundle_id) {
            record = record_to_fill(folder, matched.bundle_id, {}, &problem);
            if (record.io_error) {
                fail_copy(result, problem, "the record could not be read");
                return false;
            }
        }
        PlannedFile item;
        item.matched = std::move(matched);
        item.bundle = bundle;
        item.place_in(folder);
        const std::string& name = item.matched.copy_name;
        const ContentRecordFile* recorded = find_recorded(record, name);
        // A check records a damaged file as it found it. That one is copied again.
        const auto known = std::ranges::find(bundle->files, name, &bundles::ContentFile::copy_name);
        item.complete = recorded != nullptr && known != bundle->files.end() &&
                        bundles::known_hash(*known, recorded->digest) &&
                        file_matches_record(item.dest, *recorded, item.matched.size);
        if (item.complete)
            item.prefix = 0;
        item.shareable = request.share_blocks && item.prefix == 0 && !item.complete;
        planned.push_back(std::move(item));
    }
    return true;
}

/// Stores a file as a block-for-block share of the source's, where the disk can do that.
///
/// @param source the source
/// @param item the file
/// @param[out] digest its hash
/// @return false when it was not stored that way, and nothing is left of it
[[nodiscard]] bool
share_file(ContentSource& source, const PlannedFile& item, oa::base::sha256::Digest& digest) {
    fs::path from;
    std::string ignored;
    std::error_code failure;
    if (source.locate(item.matched.source_name, from, nullptr) &&
        oa::platform::share_file_blocks(from, item.dest, &ignored) &&
        fs::file_size(item.dest, failure) == item.matched.size && !failure &&
        digest_file(item.dest, item.matched.size, digest) &&
        set_modified(item.dest, item.matched.modified, &ignored))
        return true;
    remove_file(item.dest);
    return false;
}

/// Writes a file under its unfinished name and gives it its own once every byte is on the disk.
///
/// @param source the source
/// @param request the copy
/// @param item the file
/// @param[in,out] progress how far the copy is
/// @param[out] digest the file's hash
/// @param[in,out] result left with the reason when the file is not stored
/// @return true when it is
[[nodiscard]] bool write_file(
    ContentSource& source,
    const CopyRequest& request,
    const PlannedFile& item,
    CopyProgress& progress,
    oa::base::sha256::Digest& digest,
    CopyResult& result
) {
    if (!has_room(request, item.dest.parent_path(), item.matched.size - item.prefix)) {
        end_without_room(result);
        return false;
    }
    ChunkReports reports{&request, &progress, progress.bytes_done};
    StreamRequest stream;
    stream.name = item.matched.source_name;
    stream.destination = item.partial;
    stream.chunk_bytes = request.chunk_bytes;
    stream.stop = request.stop;
    reports.follow(stream);
    StreamResult streamed;
    std::string problem;
    if (!source.stream_file(stream, streamed, &problem)) {
        if (streamed.no_space)
            end_without_room(result);
        else
            fail_copy(result, problem, "a file could not be copied");
        return false;
    }
    if (streamed.stopped) {
        stop_copy(result);
        return false;
    }
    if (!set_modified(item.partial, item.matched.modified, &problem)) {
        fail_copy(result, problem);
        return false;
    }
    std::error_code failure;
    fs::rename(item.partial, item.dest, failure);
    if (failure) {
        fail_copy(result, "a copied file could not be stored");
        return false;
    }
    if (!set_modified(item.dest, item.matched.modified, &problem)) {
        fail_copy(result, problem);
        return false;
    }
    digest = streamed.digest;
    return true;
}

/// Settles a file of a bundle the source holds without that file.
///
/// It can still be the bytes of another file in the bundle, when the size matches and the hash
/// is one the table accepts for the missing name. Anything else is recorded as not in the
/// source, and no file is written for it.
///
/// @param source the source
/// @param request the copy
/// @param missing the file
/// @param[in,out] result the copy, left failed when the file cannot be settled
/// @return false when it cannot
[[nodiscard]] bool settle_missing(
    ContentSource& source,
    const CopyRequest& request,
    const MissingContentFile& missing,
    CopyResult& result
) {
    const auto* bundle = bundle_in(request.bundles, missing.bundle_id);
    if (bundle == nullptr || !safe_copy_name(missing.copy_name))
        return true;
    const auto file =
        std::ranges::find(bundle->files, missing.copy_name, &bundles::ContentFile::copy_name);
    if (file == bundle->files.end())
        return true;
    // A movie or a track at another size is recorded as not in the source, with the size the
    // source holds it at, and the bundle plays without it. An archive at another size has
    // stopped the copy already.
    if (missing.different_size)
        say_line(
            request.news,
            missing.copy_name + " of " + std::string(bundle->english_name) +
                " is left out: the source holds it at " + std::to_string(missing.source_size) +
                " bytes, not " + std::to_string(file->size)
        );
    const fs::path folder = bundle_folder(request.user_folder, *bundle);
    std::string problem;
    ContentRecord record = record_to_fill(folder, missing.bundle_id, source.origin(), &problem);
    if (record.io_error) {
        fail_copy(result, problem, "the record could not be read");
        return false;
    }
    const auto donor = std::ranges::find_if(record.files, [&](const ContentRecordFile& item) {
        return !item.not_in_source && item.copy_name != missing.copy_name &&
               item.size == file->size && bundles::known_hash(*file, item.digest);
    });
    if (donor != record.files.end()) {
        const fs::path dest = stored_path(folder, missing.copy_name);
        std::error_code failure;
        fs::create_directories(dest.parent_path(), failure);
        if (failure || !duplicate_file(stored_path(folder, donor->copy_name), dest, &problem) ||
            !set_modified(dest, donor->modified, &problem)) {
            fail_copy(result, problem, "a file could not be copied");
            return false;
        }
        ContentRecordFile stored;
        stored.copy_name = missing.copy_name;
        stored.size = donor->size;
        stored.modified = donor->modified;
        stored.digest = donor->digest;
        record_file(record, std::move(stored));
        ++result.files_copied;
    } else {
        const auto* last = find_recorded(record, missing.copy_name);
        ContentRecordFile absent = last != nullptr ? *last : ContentRecordFile{};
        absent.copy_name = missing.copy_name;
        absent.not_in_source = true;
        absent.source_size = missing.different_size ? missing.source_size : 0;
        record_file(record, std::move(absent));
    }
    if (!write_content_record(folder / std::string(content_record_name), record, &problem)) {
        fail_copy(result, problem, "the record could not be written");
        return false;
    }
    return true;
}

} // namespace

CopyResult copy_content(ContentSource& source, const CopyRequest& request) {
    CopyResult together;
    if (source.copy_together(request, together))
        return together;
    CopyResult result;
    try {
        SourceDescription described;
        std::string problem;
        if (!describe_source(source, request.bundles, described, &problem))
            return fail_copy(result, problem, "the folder could not be read");
        if (stop_for_changed_archives(described, request, "Total Annihilation", result))
            return result;
        if (described.matched.empty())
            return result;
        const fs::path origin = path_from_utf8(source.origin());
        const fs::path root = source.disk_root();
        const fs::path games = request.user_folder / std::string(managed_games_folder);
        const fs::path expansions = request.user_folder / std::string(managed_expansions_folder);
        if (path_is_inside(origin, games) || path_is_inside(origin, expansions) ||
            path_is_inside(root, games) || path_is_inside(root, expansions) ||
            path_is_inside(request.user_folder, origin) ||
            path_is_inside(request.user_folder, root))
            return result;

        std::vector<PlannedFile> planned;
        if (!plan_files(described, request, planned, result))
            return result;
        fs::path sample_file;
        bool volume_shares = false;
        if (request.share_blocks &&
            source.locate(planned.front().matched.source_name, sample_file, nullptr)) {
            const fs::path space_dir = existing_ancestor(request.user_folder);
            volume_shares =
                !space_dir.empty() && oa::platform::blocks_can_be_shared(sample_file, space_dir);
        }
        uint64_t left = 0;
        for (const PlannedFile& item : planned) {
            if (!item.complete && !(volume_shares && item.shareable))
                left += item.matched.size - item.prefix;
        }
        if (!std::ranges::all_of(planned, &PlannedFile::complete) &&
            !has_room(request, request.user_folder, left))
            return end_without_room(result);

        CopyProgress progress;
        progress.bytes_total = described.bytes_to_copy;
        // The overall count is the files this copy takes, not every table file.
        progress.files_total = static_cast<uint32_t>(planned.size());
        bool told = false;
        ContentRecord record;
        for (PlannedFile& item : planned) {
            progress.bundle_id = item.matched.bundle_id;
            progress.copy_name = item.matched.copy_name;
            progress.file_finished = false;
            const uint64_t before = progress.bytes_done;
            const auto finish = [&] {
                remove_file(item.partial);
                progress.bytes_done = before + item.matched.size;
                ++progress.files_done;
                progress.file_finished = true;
                notify(request, progress);
            };
            if (item.complete) {
                ++result.files_skipped;
                finish();
                continue;
            }
            if (stopped_now(request.stop))
                return stop_copy(result);
            const fs::path home = bundle_folder(request.user_folder, *item.bundle);
            if (record.bundle_id != item.matched.bundle_id)
                record = record_to_fill(home, item.matched.bundle_id, source.origin(), &problem);
            std::error_code failure;
            fs::create_directories(item.dest.parent_path(), failure);
            if (failure)
                return fail_copy(result, "the folder could not be created");
            if (!told) {
                say_line(request.news, "Copying the game into Open Annihilation...");
                told = true;
            }
            const fs::path folder =
                clear_for_copy(request.user_folder, *item.bundle, item.matched.copy_name);
            const bool waits = folder != home;
            if (waits) {
                item.place_in(folder);
                fs::create_directories(item.dest.parent_path(), failure);
                if (failure)
                    return fail_copy(result, "the folder could not be created");
            }
            ContentRecordFile stored;
            stored.copy_name = item.matched.copy_name;
            stored.size = item.matched.size;
            stored.modified = item.matched.modified;
            const bool shared =
                volume_shares && item.shareable && share_file(source, item, stored.digest);
            if (!shared && !write_file(source, request, item, progress, stored.digest, result))
                return result;
            bool recorded = false;
            if (waits) {
                recorded = record_waiting_file(
                    folder, item.bundle->id, source.origin(), std::move(stored), &problem
                );
            } else {
                record_file(record, std::move(stored));
                recorded =
                    write_content_record(home / std::string(content_record_name), record, &problem);
            }
            if (!recorded)
                return fail_copy(result, problem, "the record could not be written");
            result.bytes_copied += item.matched.size - (shared ? 0 : item.prefix);
            ++result.files_copied;
            finish();
        }
        for (const MissingContentFile& missing : described.missing) {
            if (std::ranges::find(described.bundles, missing.bundle_id) !=
                    described.bundles.end() &&
                !settle_missing(source, request, missing, result))
                return result;
        }
        if (told)
            say_line(request.news, "Copied the game into Open Annihilation.");
        return result;
    } catch (const std::exception& failure) {
        return fail_copy(result, failure.what());
    }
}

void ensure_managed_copy(const ManagedCopyRequest& request) {
    const std::span<const bundles::Bundle> table =
        request.bundles.empty() ? bundles::bundles() : request.bundles;
    const bool present =
        request.user_folder_known && managed_base_present(request.user_folder, table);
    const StartCopy decision = start_copy(request.game_dir_named, request.unattended, present);
    if (decision == StartCopy::leave_alone || decision == StartCopy::use_copy)
        return;
    if (decision == StartCopy::refuse)
        throw std::runtime_error(std::string(unattended_copy_refusal()));
    if (!request.user_folder_known)
        return;
    if (request.installation.empty())
        return;
    std::error_code failure;
    if (fs::is_directory(request.installation, failure)) {
        FolderContentSource source(request.installation, table);
        CopyRequest copy;
        copy.user_folder = request.user_folder;
        copy.bundles = table;
        copy.news = request.news;
        const CopyResult result = copy_content(source, copy);
        if (result.status == CopyStatus::finished)
            return;
        if (result.error.empty())
            throw std::runtime_error("The game could not be copied into Open Annihilation.");
        throw std::runtime_error(result.error);
    }
    if (failure || !fs::is_regular_file(request.installation, failure) || failure)
        return;
    const auto raw_size = fs::file_size(request.installation, failure);
    if (failure)
        return;
    const bundles::Installer* installer = bundles::find_installer(raw_size);
    if (installer == nullptr || installer->kind != bundles::InstallerKind::windows)
        return;
    WindowsInstallerSource source(request.installation, table);
    std::string problem;
    if (!source.open(&problem)) {
        throw std::runtime_error(
            problem.empty() ? std::string("This installer could not be read.") : problem
        );
    }
    CopyRequest copy;
    copy.user_folder = request.user_folder;
    copy.bundles = table;
    copy.news = request.news;
    const CopyResult result = copy_content(source, copy);
    if (result.status == CopyStatus::finished)
        return;
    if (result.error.empty())
        throw std::runtime_error("The game could not be copied into Open Annihilation.");
    throw std::runtime_error(result.error);
}

std::span<const CopyCheckFile> copy_check_files() noexcept {
    static const CopyCheckFile files[]{
        {"totala", "rev31.gp3", k_rev_bytes},
        {"totala", "Data/2.zrb", k_zrb_bytes},
        {"campaign", "totala4.hpi", k_campaign_bytes},
    };
    return std::span<const CopyCheckFile>{files};
}

std::span<const bundles::Bundle> copy_check_bundles() noexcept {
    static constexpr oa::base::sha256::Digest rev_digest = *oa::base::sha256::parse_hex(
        "a53f655ac1f06cfd81116b22239a57fbc504829a882006ac36ae814a051a5576"
    );
    static constexpr oa::base::sha256::Digest zrb_digest = *oa::base::sha256::parse_hex(
        "4506ef02bf38e99b3ada838a695a752b18514ad9f7a05912e8b7fc83c57e491d"
    );
    static constexpr oa::base::sha256::Digest campaign_digest = *oa::base::sha256::parse_hex(
        "01ab7c7bc9b7693b44b22d3b4ef5199192cccdad368c200dc9506a07bfaf2a30"
    );
    static constexpr oa::base::sha256::Digest rev_hashes[]{rev_digest};
    static constexpr oa::base::sha256::Digest zrb_hashes[]{zrb_digest};
    static constexpr oa::base::sha256::Digest campaign_hashes[]{campaign_digest};
    static constexpr std::string_view rev_sources[]{"rev31.gp3"};
    static constexpr std::string_view zrb_sources[]{"Data/2.zrb"};
    static constexpr std::string_view campaign_sources[]{"totala4.hpi"};
    static constexpr std::string_view campaign_extends[]{"totala"};
    static const bundles::ContentFile totala_files[]{
        {"rev31.gp3", rev_sources, static_cast<uint64_t>(k_rev_bytes.size()), rev_hashes},
        {"Data/2.zrb", zrb_sources, static_cast<uint64_t>(k_zrb_bytes.size()), zrb_hashes},
    };
    static const bundles::ContentFile campaign_files[]{
        {"totala4.hpi",
         campaign_sources,
         static_cast<uint64_t>(k_campaign_bytes.size()),
         campaign_hashes},
    };
    static const bundles::Bundle table[]{
        {"totala", "Total Annihilation", bundles::Kind::base_game, {}, {}, totala_files},
        {"campaign", "Campaign", bundles::Kind::expansion, campaign_extends, {}, campaign_files},
    };
    return std::span<const bundles::Bundle>{table};
}

int run_content_copy_check(const fs::path& documents) {
    std::string reason;
    try {
        std::error_code failure;
        const fs::path user = documents / std::string(oa::platform::preferences::user_folder_name);
        const fs::path install = documents / "G02-fixture-install";
        fs::remove_all(user, failure);
        fs::remove_all(install, failure);
        fs::create_directories(documents, failure);
        if (failure) {
            reason = "the scratch folder could not be created";
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        for (const CopyCheckFile& file : copy_check_files()) {
            if (!write_fixture_file(install, file.copy_name, file.bytes, reason)) {
                std::cout << "content copy check: FAILED: " << reason << '\n';
                return 1;
            }
        }
        if (!write_fixture_file(install, "notes.txt", "leave-this\n", reason)) {
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        std::vector<SourceStamp> stamps;
        if (!stamp_tree(install, stamps, reason)) {
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        FolderContentSource source(install, copy_check_bundles());
        std::atomic<bool> stop{false};
        StopAfterFile stop_state;
        stop_state.flag = &stop;
        CopyRequest request;
        request.user_folder = user;
        request.bundles = copy_check_bundles();
        request.chunk_bytes = 4;
        request.stop = &stop;
        request.on_progress = stop_after_one_file;
        request.progress_context = &stop_state;
        const CopyResult first = copy_content(source, request);
        if (first.status != CopyStatus::stopped || first.files_copied < 1) {
            reason = first.error.empty() ? "the copy did not stop after a file" : first.error;
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        if (!stamps_unchanged(stamps, reason)) {
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        request.stop = nullptr;
        request.on_progress = nullptr;
        const CopyResult second = copy_content(source, request);
        if (second.status != CopyStatus::finished) {
            reason = second.error.empty() ? "the copy did not finish" : second.error;
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        if (!stamps_unchanged(stamps, reason)) {
            std::cout << "content copy check: FAILED: " << reason << '\n';
            return 1;
        }
        for (const CopyCheckFile& file : copy_check_files()) {
            const bundles::Bundle* bundle = nullptr;
            for (const bundles::Bundle& candidate : copy_check_bundles()) {
                if (candidate.id == file.bundle_id)
                    bundle = &candidate;
            }
            if (bundle == nullptr) {
                std::cout << "content copy check: FAILED: a bundle was missing\n";
                return 1;
            }
            const fs::path dest = stored_path(bundle_folder(user, *bundle), file.copy_name);
            std::string bytes;
            if (!load_bytes(dest, bytes, reason) || bytes != file.bytes) {
                std::cout << "content copy check: FAILED: a copied file differs\n";
                return 1;
            }
            const fs::path record_path =
                bundle_folder(user, *bundle) / std::string(content_record_name);
            const ContentRecord record = read_content_record(record_path, &reason);
            if (!record.valid) {
                std::cout << "content copy check: FAILED: the record could not be read\n";
                return 1;
            }
            const auto digest = oa::base::sha256::digest_of(
                std::span<const uint8_t>(
                    reinterpret_cast<const uint8_t*>(file.bytes.data()), file.bytes.size()
                )
            );
            bool found = false;
            for (const ContentRecordFile& item : record.files) {
                if (item.copy_name == file.copy_name && item.digest == digest &&
                    item.size == file.bytes.size())
                    found = true;
            }
            if (!found) {
                std::cout << "content copy check: FAILED: the record does not name the file\n";
                return 1;
            }
        }
        if (fs::exists(
                user / std::string(managed_games_folder) / "totala" / "notes.txt", failure
            )) {
            std::cout << "content copy check: FAILED: a file that is not part of the game was "
                         "copied\n";
            return 1;
        }
        if (partial_left(user)) {
            std::cout << "content copy check: FAILED: a partial file was left\n";
            return 1;
        }
    } catch (const std::exception& failure) {
        std::cout << "content copy check: FAILED: " << failure.what() << '\n';
        return 1;
    }
    std::cout << "content copy check: passed\n";
    return 0;
}

namespace {

/// Replaces every `token` in `text` with `value`.
std::string replace_token(std::string_view text, std::string_view token, std::string_view value) {
    std::string out;
    out.reserve(text.size() + value.size());
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t at = text.find(token, start);
        if (at == std::string_view::npos) {
            out.append(text.substr(start));
            break;
        }
        out.append(text.substr(start, at - start));
        out.append(value);
        start = at + token.size();
    }
    return out;
}

/// "1 of {total} files differs" or "{count} of {total} files differ".
std::string differ_count_line(uint32_t files_differ, uint32_t file_count) {
    const std::string total = std::to_string(file_count);
    if (files_differ == 1) {
        const std::string_view pattern =
            oa::data::languages::interface_text("1 of {total} files differs");
        return replace_token(pattern, "{total}", total);
    }
    const std::string_view pattern =
        oa::data::languages::interface_text("{count} of {total} files differ");
    return replace_token(
        replace_token(pattern, "{count}", std::to_string(files_differ)), "{total}", total
    );
}

void count_up(uint32_t& count) noexcept {
    if (count < std::numeric_limits<uint32_t>::max())
        ++count;
}

/// The files of a bundle that differ, leaving out its stray archives.
///
/// @param bundle one bundle from the check
/// @return files_differ less the strays
[[nodiscard]] uint32_t table_files_differ(const ContentBundleCheck& bundle) noexcept {
    const auto strays = static_cast<uint32_t>(
        std::min<std::size_t>(bundle.strays.size(), std::numeric_limits<uint32_t>::max())
    );
    return bundle.files_differ > strays ? bundle.files_differ - strays : 0;
}

} // namespace

std::string content_stray_line(const ContentBundleCheck& bundle, const ContentStrayArchive& stray) {
    return replace_token(
        replace_token(
            replace_token(
                replace_token(
                    oa::data::languages::interface_text(
                        "{file} in {folder}, {size} bytes, is not a file of {bundle}. The game "
                        "does not read it."
                    ),
                    "{file}",
                    stray.name
                ),
                "{folder}",
                path_to_utf8(stray.folder)
            ),
            "{size}",
            std::to_string(stray.size)
        ),
        "{bundle}",
        oa::data::languages::interface_text(bundle.english_name)
    );
}

bool archive_file_name(std::string_view name) noexcept {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string_view::npos)
        return false;
    const std::string_view extension = name.substr(dot);
    for (const std::string_view archive : {".hpi", ".ufo", ".ccx", ".gp3"}) {
        if (extension.size() != archive.size())
            continue;
        bool same = true;
        for (std::size_t at = 0; at < archive.size() && same; ++at)
            same = std::tolower(static_cast<unsigned char>(extension[at])) == archive[at];
        if (same)
            return true;
    }
    return false;
}

std::vector<ContentStrayArchive>
stray_archives(const fs::path& folder, std::span<const bundles::Bundle> table) {
    std::vector<ContentStrayArchive> strays;
    std::error_code failure;
    fs::directory_iterator entries(folder, failure);
    if (failure)
        return strays;
    for (const fs::directory_entry& entry : entries) {
        std::error_code entry_failure;
        if (!entry.is_regular_file(entry_failure) || entry_failure)
            continue;
        const std::string name = path_to_utf8(entry.path().filename());
        if (!archive_file_name(name))
            continue;
        bool listed = false;
        for (const auto& bundle : table)
            for (const bundles::ContentFile& file : bundle.files)
                listed = listed || bundles::same_path(file.copy_name, name);
        if (listed)
            continue;
        ContentStrayArchive stray;
        stray.name = name;
        stray.folder = folder;
        const uintmax_t size = entry.file_size(entry_failure);
        stray.size = entry_failure ? 0 : static_cast<uint64_t>(size);
        strays.push_back(std::move(stray));
    }
    std::sort(strays.begin(), strays.end(), [](const auto& left, const auto& right) {
        return left.name < right.name;
    });
    return strays;
}

bool played_content_differs(
    const ContentCheck& check, std::string_view base_game, std::span<const std::string> expansions
) noexcept {
    for (const ContentBundleCheck& bundle : check.bundles) {
        // Music changes no rules, so two games are not compared by it.
        if (bundle.files_differ == 0 || bundle.id == "music")
            continue;
        if (bundle.id == base_game)
            return true;
        for (const std::string& expansion : expansions)
            if (expansion == bundle.id)
                return true;
    }
    return false;
}

StockFilesRefusal stock_files_refusal(
    const ContentCheck& check,
    const fs::path& user_folder,
    std::string_view repaired_id,
    const fs::path& external_folder
) {
    namespace languages = oa::data::languages;
    namespace prefs = oa::platform::preferences;
    const auto music = [](std::string_view id) { return id == "music" || id == "kingdoms-music"; };
    StockFilesRefusal refusal;
    const auto name_file = [&](const ContentBundleCheck& row) {
        const auto* bundle = bundles::find_bundle(row.id);
        const bool kingdoms =
            bundle && bundles::bundle_of_game(*bundle, oa::platform::kingdoms().id, false);
        refusal.refused = true;
        refusal.bundle_name = row.english_name;
        std::string_view pattern;
        if (!external_folder.empty()) {
            refusal.folder = external_folder;
            if (refusal.stray)
                pattern =
                    kingdoms
                        ? "{file} in {folder} is not one of Kingdoms' files. The Boneyards plays "
                          "only Open Annihilation's own copy of the game: copy it from your own "
                          "install or CD to enter."
                        : "{file} in {folder} is not one of Total Annihilation's files. The "
                          "Boneyards plays only Open Annihilation's own copy of the game: copy "
                          "it from your own install or CD to enter.";
            else
                pattern =
                    kingdoms
                        ? "{file} in {folder} does not match Kingdoms'. The Boneyards plays only "
                          "Open Annihilation's own copy of the game: copy it from your own install "
                          "or CD to enter."
                        : "{file} in {folder} does not match Total Annihilation's. The Boneyards "
                          "plays only Open Annihilation's own copy of the game: copy it from "
                          "your own install or CD to enter.";
            // Remove… changes only the player's managed copy.
            refusal.stray = false;
        } else if (refusal.stray) {
            pattern =
                kingdoms
                    ? "{file} in {folder} is not one of Kingdoms' files, so the Boneyards cannot "
                      "be entered. Remove it to enter."
                    : "{file} in {folder} is not one of Total Annihilation's files, so the "
                      "Boneyards cannot be entered. Remove it to enter.";
        } else {
            if (kingdoms)
                refusal.folder =
                    prefs::game_files_folder(user_folder, oa::platform::GameId::kingdoms);
            else
                refusal.folder = bundle ? bundle_folder(user_folder, *bundle) : user_folder;
            pattern =
                kingdoms
                    ? "{file} in {folder} does not match Kingdoms', so the Boneyards cannot be "
                      "entered. Copy the game again from your own install or CD to enter."
                    : "{file} in {folder} does not match Total Annihilation's, so the Boneyards "
                      "cannot be entered. Copy the game again from your own install or CD to "
                      "enter.";
        }
        refusal.sentence = replace_token(
            replace_token(languages::interface_text(pattern), "{file}", refusal.file),
            "{folder}",
            path_to_utf8(refusal.folder)
        );
    };
    for (const ContentBundleCheck& bundle : check.bundles) {
        if (music(bundle.id) || bundle.strays.empty())
            continue;
        const ContentStrayArchive& stray = bundle.strays.front();
        refusal.stray = true;
        refusal.file = stray.name;
        refusal.folder = stray.folder;
        refusal.size = stray.size;
        name_file(bundle);
        return refusal;
    }
    for (const ContentBundleCheck& bundle : check.bundles) {
        if (music(bundle.id) || bundle.id == repaired_id || bundle.differing.empty())
            continue;
        refusal.file = bundle.differing.front().copy_name;
        name_file(bundle);
        return refusal;
    }
    return refusal;
}

ContentCheck check_game_folder(const fs::path& folder, bool first_only) {
    ContentCheck check;
    const bundles::Bundle* base = bundles::find_bundle("totala");
    if (base == nullptr)
        return check;
    ContentBundleCheck reported;
    reported.id = std::string(base->id);
    reported.english_name = std::string(base->english_name);
    reported.kind = base->kind;
    reported.file_count = static_cast<uint32_t>(base->files.size());
    // The table's files at a bundle folder's top, of any bundle, by name.
    const auto table_file = [](std::string_view name) -> const bundles::ContentFile* {
        for (const bundles::Bundle& bundle : bundles::bundles())
            for (const bundles::ContentFile& file : bundle.files)
                if (file.copy_name.find('/') == std::string_view::npos &&
                    bundles::same_path(file.copy_name, name))
                    return &file;
        return nullptr;
    };

    struct Named {
        fs::path path;
        std::string name;
        const bundles::ContentFile* file;
    };

    std::vector<Named> to_hash;
    std::error_code failure;
    std::vector<fs::directory_entry> entries;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, failure))
        entries.push_back(entry);
    std::sort(entries.begin(), entries.end(), [](const auto& left, const auto& right) {
        return left.path().filename() < right.path().filename();
    });
    for (const fs::directory_entry& entry : entries) {
        std::error_code entry_failure;
        if (!entry.is_regular_file(entry_failure) || entry_failure)
            continue;
        const std::string name = path_to_utf8(entry.path().filename());
        if (!archive_file_name(name))
            continue;
        const uintmax_t size = entry.file_size(entry_failure);
        const bundles::ContentFile* file = table_file(name);
        if (file == nullptr) {
            ContentStrayArchive stray;
            stray.name = name;
            stray.folder = folder;
            stray.size = entry_failure ? 0 : static_cast<uint64_t>(size);
            reported.strays.push_back(std::move(stray));
            count_up(reported.files_differ);
            if (first_only)
                break;
            continue;
        }
        if (entry_failure || static_cast<uint64_t>(size) != file->size) {
            reported.differing.push_back(ContentFileDifference{name});
            count_up(reported.files_differ);
            if (first_only)
                break;
            continue;
        }
        to_hash.push_back(Named{entry.path(), name, file});
    }
    if (!first_only || reported.files_differ == 0)
        for (const Named& named : to_hash) {
            oa::base::sha256::Digest digest{};
            uint64_t hashed_size = 0;
            int64_t hashed_time = 0;
            if (hash_whole_file(named.path, digest, hashed_size, hashed_time, nullptr) &&
                bundles::known_hash(*named.file, digest))
                continue;
            reported.differing.push_back(ContentFileDifference{named.name});
            count_up(reported.files_differ);
            if (first_only)
                break;
        }
    check.bundles.push_back(std::move(reported));
    return check;
}

bool content_notice_due(const ContentCheck& check) noexcept {
    for (const ContentBundleCheck& bundle : check.bundles) {
        if (bundle.files_differ > 0)
            return true;
    }
    return false;
}

bool show_content_notice(
    bool game_dir_named, bool unwatched, bool closed_this_run, const ContentCheck& check
) noexcept {
    if (game_dir_named || unwatched || closed_this_run)
        return false;
    return content_notice_due(check);
}

ContentNoticeCopy content_difference_notice(const ContentCheck& check) {
    ContentNoticeCopy copy;
    copy.title = std::string(oa::data::languages::interface_text("Game content"));
    copy.lines.push_back(
        std::string(
            oa::data::languages::interface_text(
                "The following content for your game does not match our expected sizes:"
            )
        )
    );
    for (const ContentBundleCheck& bundle : check.bundles) {
        if (bundle.files_differ == 0)
            continue;
        const uint32_t table = table_files_differ(bundle);
        if (table > 0)
            copy.lines.push_back(
                std::string(oa::data::languages::interface_text(bundle.english_name)) + " / " +
                differ_count_line(table, bundle.file_count)
            );
        for (const ContentStrayArchive& stray : bundle.strays)
            copy.lines.push_back(content_stray_line(bundle, stray));
    }
    copy.lines.push_back(
        std::string(
            oa::data::languages::interface_text(
                "The game still plays with these files, but network games with other players may "
                "not "
                "start, and recordings may not replay the same. Copy the content again from "
                "another "
                "source to fix it."
            )
        )
    );
    copy.details = std::string(oa::data::languages::interface_text("Details…"));
    copy.ok = std::string(oa::data::languages::interface_text("OK"));
    return copy;
}

ContentNoticeCopy content_file_notice(const ContentCheck& check) {
    ContentNoticeCopy copy;
    copy.title = std::string(oa::data::languages::interface_text("Game content"));
    copy.lines.push_back(std::string(oa::data::languages::interface_text("Files that differ:")));
    for (const ContentBundleCheck& bundle : check.bundles) {
        for (const ContentFileDifference& file : bundle.differing)
            copy.lines.push_back(
                std::string(oa::data::languages::interface_text(bundle.english_name)) + ": " +
                file.copy_name
            );
        for (const ContentStrayArchive& stray : bundle.strays)
            copy.lines.push_back(content_stray_line(bundle, stray));
    }
    copy.ok = std::string(oa::data::languages::interface_text("OK"));
    return copy;
}

std::string content_tracks_line(uint32_t held, uint32_t total) {
    const std::string_view pattern =
        oa::data::languages::interface_text("{held} of {total} tracks");
    return replace_token(
        replace_token(pattern, "{held}", std::to_string(held)), "{total}", std::to_string(total)
    );
}

std::string content_bundle_line(const ContentBundleCheck& bundle) {
    // Archives the bundle does not list, and nothing else, are named.
    if (bundle.files_differ > 0 && table_files_differ(bundle) == 0) {
        if (bundle.strays.size() == 1)
            return replace_token(
                oa::data::languages::interface_text("{file} is not one of its files"),
                "{file}",
                bundle.strays.front().name
            );
        return replace_token(
            oa::data::languages::interface_text("{count} archives are not its files"),
            "{count}",
            std::to_string(bundle.strays.size())
        );
    }
    if (bundle.files_differ > 0)
        return differ_count_line(bundle.files_differ, bundle.file_count);
    if (bundle.id == "music" && bundle.files_not_in_source > 0 &&
        bundle.files_not_in_source <= bundle.file_count) {
        return content_tracks_line(
            bundle.file_count - bundle.files_not_in_source, bundle.file_count
        );
    }
    if (bundle.left_out.size() == 1) {
        const ContentFileLeftOut& file = bundle.left_out.front();
        return replace_token(
            replace_token(
                replace_token(
                    oa::data::languages::interface_text(
                        "{file} left out: {size} bytes, not {expected}"
                    ),
                    "{file}",
                    file.copy_name
                ),
                "{size}",
                std::to_string(file.source_size)
            ),
            "{expected}",
            std::to_string(file.size)
        );
    }
    if (!bundle.left_out.empty()) {
        std::string names;
        for (const ContentFileLeftOut& file : bundle.left_out) {
            if (!names.empty())
                names += ", ";
            names += file.copy_name;
        }
        return replace_token(
            replace_token(
                oa::data::languages::interface_text(
                    "{count} files left out for their size: {files}"
                ),
                "{count}",
                std::to_string(bundle.left_out.size())
            ),
            "{files}",
            names
        );
    }
    return content_match_line(0);
}

std::string content_match_line(uint32_t files_differ) {
    if (files_differ == 0)
        return std::string(oa::data::languages::interface_text("All files match"));
    if (files_differ == 1)
        return std::string(oa::data::languages::interface_text("1 file differs"));
    return replace_token(
        oa::data::languages::interface_text("{count} files differ"),
        "{count}",
        std::to_string(files_differ)
    );
}

namespace {

std::vector<ContentBundleCheck>& kept_copy_checks() {
    static std::vector<ContentBundleCheck> kept;
    return kept;
}

/// The result this run's copy already produced for `id`, taken so the next
/// check reads that bundle. Empty when this run did not keep `id`.
std::optional<ContentBundleCheck> take_kept_copy_check(std::string_view id) {
    std::vector<ContentBundleCheck>& kept = kept_copy_checks();
    for (std::size_t index = 0; index < kept.size(); ++index) {
        if (kept[index].id != id)
            continue;
        ContentBundleCheck found = std::move(kept[index]);
        kept.erase(kept.begin() + static_cast<std::ptrdiff_t>(index));
        return found;
    }
    return std::nullopt;
}

} // namespace

void keep_this_run_copy_check(ContentCheck check) {
    kept_copy_checks() = std::move(check.bundles);
}

ContentCheck check_managed_content(
    const fs::path& user_folder,
    std::span<const bundles::Bundle> table,
    ContentCheckProgress on_progress,
    void* progress_context,
    const std::atomic<bool>* stop
) {
    const std::span<const bundles::Bundle> known = table.empty() ? bundles::bundles() : table;
    ContentCheck check;
    uint32_t files_total = 0;
    for (const bundles::Bundle& bundle : known) {
        const fs::path folder = bundle_folder(user_folder, bundle);
        const fs::path record_path = folder / std::string(content_record_name);
        const ContentRecord loaded = read_content_record(record_path, nullptr);
        if (!loaded.present || !loaded.valid || loaded.files.empty() ||
            loaded.bundle_id != bundle.id)
            continue;
        files_total += static_cast<uint32_t>(bundle.files.size());
    }
    uint32_t files_done = 0;
    if (on_progress != nullptr && !on_progress(0, files_total, progress_context))
        return check;
    for (const bundles::Bundle& bundle : known) {
        const fs::path folder = bundle_folder(user_folder, bundle);
        const fs::path record_path = folder / std::string(content_record_name);
        const ContentRecord loaded = read_content_record(record_path, nullptr);
        if (!loaded.present || !loaded.valid || loaded.files.empty() ||
            loaded.bundle_id != bundle.id)
            continue;
        ContentRecord record = loaded;
        ContentBundleCheck reported;
        reported.id = std::string(bundle.id);
        reported.english_name = std::string(bundle.english_name);
        reported.kind = bundle.kind;
        reported.file_count = static_cast<uint32_t>(bundle.files.size());
        bool wrote = false;
        // A file the check was stopped during is not a difference: the answer
        // so far is not a finished check, and the next start reads that file.
        const auto considered = [&]() -> bool {
            if (files_done < files_total)
                ++files_done;
            if (stop != nullptr && stop->load())
                return false;
            if (on_progress != nullptr && !on_progress(files_done, files_total, progress_context))
                return false;
            return true;
        };
        // This run's copy already checked the bundle. Use that answer and
        // leave its files unread. The result was taken, so a later start
        // checks the bundle as usual.
        if (std::optional<ContentBundleCheck> kept = take_kept_copy_check(bundle.id)) {
            for (std::size_t index = 0; index < bundle.files.size(); ++index) {
                if (!considered())
                    return check;
            }
            check.bundles.push_back(std::move(*kept));
            continue;
        }
        for (const bundles::ContentFile& file : bundle.files) {
            if (stop != nullptr && stop->load())
                return check;
            const std::size_t index = recorded_index(record, file.copy_name);
            const bool recorded = index < record.files.size();
            const fs::path dest = stored_path(folder, file.copy_name);
            std::error_code failure;
            const bool regular = fs::is_regular_file(dest, failure);
            const auto disk_bytes = regular ? fs::file_size(dest, failure) : uintmax_t{0};
            const bool sized = regular && !failure;
            const auto stamp = sized ? fs::last_write_time(dest, failure) : fs::file_time_type{};
            const bool timed = sized && !failure;
            const bool never_held = recorded && record.files[index].not_in_source;
            const uint64_t held_size = never_held ? record.files[index].source_size : 0;
            // A file the copy left out because the source held it at another
            // size is not a difference while it is still absent: it is named,
            // with both sizes.
            if (held_size > 0 && !regular) {
                count_up(reported.files_not_in_source);
                ContentFileLeftOut left_out;
                left_out.copy_name = std::string(file.copy_name);
                left_out.source_size = held_size;
                left_out.size = file.size;
                reported.left_out.push_back(std::move(left_out));
                if (!considered())
                    return check;
                continue;
            }
            // A music file the source never held is not a difference while it
            // is still absent. A file that is present is checked as usual, so
            // a changed or damaged track is still named.
            if (never_held && bundle.id == "music" && !regular) {
                count_up(reported.files_not_in_source);
                if (!considered())
                    return check;
                continue;
            }
            const bool unchanged =
                recorded && timed && !never_held && disk_bytes == record.files[index].size &&
                oa::platform::file_seconds_since_1970(stamp) == record.files[index].modified;
            oa::base::sha256::Digest digest{};
            bool have_digest = false;
            if (unchanged) {
                digest = record.files[index].digest;
                have_digest = true;
            } else if (regular) {
                uint64_t hashed_size = 0;
                int64_t hashed_time = 0;
                if (hash_whole_file(dest, digest, hashed_size, hashed_time, stop)) {
                    have_digest = true;
                    count_up(check.files_hashed);
                    ContentRecordFile updated;
                    updated.copy_name = std::string(file.copy_name);
                    updated.size = hashed_size;
                    updated.modified = hashed_time;
                    updated.digest = digest;
                    updated.not_in_source = never_held;
                    updated.source_size = held_size;
                    if (recorded)
                        record.files[index] = std::move(updated);
                    else
                        record.files.push_back(std::move(updated));
                    wrote = true;
                } else if (stop != nullptr && stop->load()) {
                    return check;
                }
            }
            const bool differs = !have_digest || !bundles::known_hash(file, digest);
            if (never_held && bundle.id == "music" && regular && !differs && recorded) {
                record.files[index].not_in_source = false;
                wrote = true;
            }
            if (differs) {
                count_up(reported.files_differ);
                ContentFileDifference difference;
                difference.copy_name = std::string(file.copy_name);
                reported.differing.push_back(std::move(difference));
            }
            if (!considered())
                return check;
        }
        // An archive the bundle does not list is not mounted, but it is not
        // Total Annihilation's either: it is named, and the bundle differs.
        reported.strays = stray_archives(folder, {&bundle, 1});
        for (std::size_t index = 0; index < reported.strays.size(); ++index)
            count_up(reported.files_differ);
        // A record that cannot be stored is hashed again next start. This
        // start's answer stands either way.
        if (wrote) {
            const bool stored = write_content_record(record_path, record, nullptr);
            static_cast<void>(stored);
        }
        check.bundles.push_back(std::move(reported));
    }
    return check;
}

void count_waiting_content(
    ContentCheck& check, const fs::path& user_folder, std::span<const bundles::Bundle> table
) {
    for (ContentBundleCheck& row : check.bundles) {
        const auto bundle = std::ranges::find(table, row.id, &bundles::Bundle::id);
        if (bundle == table.end())
            continue;
        const fs::path folder =
            bundle_folder(user_folder / std::string(waiting_content_folder), *bundle);
        const ContentRecord record =
            read_content_record(folder / std::string(content_record_name), nullptr);
        const auto mended = [&](const ContentFileDifference& difference) {
            const auto* waiting = find_recorded(record, difference.copy_name);
            const auto file = std::ranges::find(
                bundle->files, difference.copy_name, &bundles::ContentFile::copy_name
            );
            return waiting != nullptr && file != bundle->files.end() &&
                   bundles::known_hash(*file, waiting->digest) &&
                   file_matches_record(
                       stored_path(folder, difference.copy_name), *waiting, waiting->size
                   );
        };
        row.files_differ -= static_cast<uint32_t>(std::erase_if(row.differing, mended));
    }
}

int run_installer_check(const fs::path& file) {
    std::error_code error;
    const uintmax_t size = fs::file_size(file, error);
    const bundles::Installer* known = error ? nullptr : bundles::find_installer(size);
    if (known != nullptr && known->kind == bundles::InstallerKind::older_mac)
        return run_older_mac_installer_check(file);
    if (known != nullptr && known->kind == bundles::InstallerKind::macos)
        return run_macos_installer_check(file);
    return run_windows_installer_check(file);
}

} // namespace oa::app
