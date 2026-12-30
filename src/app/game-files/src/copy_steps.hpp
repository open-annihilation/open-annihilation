// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps every copy of a game's files shares: the names in the content
// table, the look at the free space, the bytes of one file, the reports to
// the screen and the words for a copy that ends early. Each copy keeps its
// own order of steps, folders and records (content_copy.cpp,
// macos_installer.cpp, game_files_import.cpp).
#pragma once

#include "oa/app/game_files/content_copy.hpp"
#include "oa/base/sha256.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <iosfwd>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app::copy_steps {

/// Closes a file.
struct CloseFile {
    /// Closes it.
    ///
    /// @param file the open file
    void operator()(std::FILE* file) const noexcept { std::fclose(file); }
};

/// An open file, closed when it goes.
using OwnedFile = std::unique_ptr<std::FILE, CloseFile>;

/// Stores why something failed.
///
/// @param[out] error where it goes; may be null
/// @param text the reason
void set_error(std::string* error, std::string_view text);

/// Writes one line of news.
///
/// @param news where it goes; may be null
/// @param line the line, without its end
void say_line(std::ostream* news, std::string_view line);

/// Splits a path at either separator.
///
/// @param path the path
/// @return its parts, empty ones among them
[[nodiscard]] std::vector<std::string_view> parts_of(std::string_view path);

/// Tells whether a name stays below the folder it is stored in.
///
/// @param name the name, with either separator
/// @return false for one that is empty, absolute, or has an empty, "." or ".." part
[[nodiscard]] bool safe_copy_name(std::string_view name);

/// Returns where a file of the content table is stored.
///
/// @param folder its bundle's folder
/// @param copy_name its name in the table
/// @return its path
[[nodiscard]] std::filesystem::path
stored_path(const std::filesystem::path& folder, std::string_view copy_name);

/// Returns where a file is written until all its bytes are there.
///
/// @param stored where it is stored
/// @return that path with ".part" after it
[[nodiscard]] std::filesystem::path partial_path(std::filesystem::path stored);

/// Returns the size of a file.
///
/// @param path the file
/// @return its size; 0 when it is no regular file or cannot be read
[[nodiscard]] uint64_t regular_size(const std::filesystem::path& path) noexcept;

/// Removes a file, if it is there and can be removed.
///
/// @param path the file
void remove_file(const std::filesystem::path& path) noexcept;

/// Moves an open file to an offset from its start.
///
/// @param file the file
/// @param offset the offset
/// @return true when it is there
[[nodiscard]] bool seek_file(std::FILE* file, uint64_t offset) noexcept;

/// Reads a count of bytes.
///
/// @param file the open file
/// @param out where they go, filled whole
/// @return false when the file ends first or cannot be read
[[nodiscard]] bool read_exact(std::FILE* file, std::span<uint8_t> out) noexcept;

/// Hashes the first bytes of a file.
///
/// @param path the file
/// @param size how many bytes, the whole file as a rule
/// @param[out] digest the hash
/// @return false when they cannot all be read
[[nodiscard]] bool
digest_file(const std::filesystem::path& path, uint64_t size, oa::base::sha256::Digest& digest);

/// Writes an open file's bytes through to the disk.
///
/// @param file the file
/// @return true when the system reports them stored; errno says why not
[[nodiscard]] bool sync_file(std::FILE* file) noexcept;

/// Tells whether an error number says the disk is full.
///
/// @param number an errno value
/// @return true for no space, or no quota left
[[nodiscard]] bool disk_is_full(int number) noexcept;

/// Tells whether the player stopped the copy.
///
/// @param stop the flag; null never stops
/// @return true when it is set
[[nodiscard]] bool stopped_now(const std::atomic<bool>* stop) noexcept;

/// Returns how many bytes a copy takes at a time.
///
/// @param requested what the request asks for; 0 for the usual count
/// @return the count, at most content_copy_chunk_bytes
[[nodiscard]] std::size_t chunk_size(uint64_t requested) noexcept;

/// Reads bytes of a source's file from an offset, and stores the reason when it cannot.
using ReadSource = std::function<bool(uint64_t offset, std::span<uint8_t> out, std::string* error)>;

/// Copies a source's file to its destination, going on from the bytes already there.
///
/// The bytes there are compared with the source first. When they differ, or are more than the
/// source has, the copy starts from nothing. A copy that is stopped keeps what it wrote.
///
/// @param request the destination, the size of a chunk, the stop flag and who is told of chunks
/// @param size the file's size in the source
/// @param read reads the source; its offsets go up, and back to 0 when the copy starts anew
/// @param[out] result the hash and the bytes written, whether it stopped, or no space
/// @param[out] error why it failed; may be null
/// @return false when it failed; true when the file is whole or the copy was stopped
[[nodiscard]] bool stream_from(
    const StreamRequest& request,
    uint64_t size,
    const ReadSource& read,
    StreamResult& result,
    std::string* error
);

/// Finds the nearest folder above a path that is there.
///
/// @param folder a path, which may not exist yet
/// @return the path or the first of its parents that exists; empty when none does
[[nodiscard]] std::filesystem::path existing_ancestor(std::filesystem::path folder);

/// Reads a bundle's record to put files into it. Files are kept only from a sound record of
/// that bundle.
///
/// @param folder the bundle's folder
/// @param bundle_id the bundle
/// @param source where the files come from
/// @param[out] error why it could not be read; may be null
/// @return the record; its io_error says that one is there and cannot be read
[[nodiscard]] ContentRecord record_to_fill(
    const std::filesystem::path& folder,
    std::string_view bundle_id,
    std::string_view source,
    std::string* error
);

/// Ends a copy that failed, in the words the setup shows.
///
/// @param[in,out] result the copy, left failed
/// @param why the reason
/// @param otherwise the reason when `why` is empty
/// @return the result
CopyResult& fail_copy(CopyResult& result, std::string_view why, std::string_view otherwise = {});

/// Ends a copy the player stopped, and says that the next start goes on with it.
///
/// @param[in,out] result the copy, left stopped
/// @return the result
CopyResult& stop_copy(CopyResult& result);

/// Ends a copy that has no room, in the words the player reads.
///
/// @param[in,out] result the copy, left without space
/// @return the result
CopyResult& end_without_room(CopyResult& result);

/// Tells whether a disk has room for what is left of a copy and the margin beside it. A disk
/// that cannot say how much is free is taken to have room.
///
/// @param request the copy, whose own answer for the free space goes first
/// @param folder a folder on the disk; it may not exist yet
/// @param bytes what is left to write
/// @return true when there is room
[[nodiscard]] bool
has_room(const CopyRequest& request, const std::filesystem::path& folder, uint64_t bytes);

/// Reports how far a copy is, when the request asks for it.
///
/// @param request the copy
/// @param progress how far it is
void notify(const CopyRequest& request, const CopyProgress& progress);

/// Reports the bytes of one file while they are written.
struct ChunkReports {
    const CopyRequest* request{};
    CopyProgress* progress{};
    uint64_t before{}; ///< bytes finished before this file

    /// Has a file's chunks reported here.
    ///
    /// @param[in,out] stream the file's request, which must not outlive this
    void follow(StreamRequest& stream);
};

} // namespace oa::app::copy_steps
