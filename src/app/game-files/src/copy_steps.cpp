// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The steps every copy of a game's files shares (copy_steps.hpp).
#include "copy_steps.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <cerrno>
#include <limits>
#include <ostream>
#include <system_error>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <io.h>
#include <stdio.h>
#else
#include <unistd.h>
#endif

namespace oa::app::copy_steps {
namespace {

namespace fs = std::filesystem;

/// Bytes read at a time where the player waits for no report.
constexpr std::size_t read_bytes = 1024 * 1024;

/// Returns the start of a buffer, no longer than what is left to read.
///
/// @param buffer the buffer
/// @param left how many bytes are left
/// @return the part of the buffer to fill
[[nodiscard]] std::span<uint8_t> first_of(std::span<uint8_t> buffer, uint64_t left) noexcept {
    return buffer.first(static_cast<std::size_t>(std::min<uint64_t>(buffer.size(), left)));
}

/// How the bytes an earlier copy wrote compare with the source.
enum class Kept : uint8_t { same, different, unreadable };

/// Compares the bytes an earlier copy wrote with the source's.
///
/// @param destination the file so far; it is closed again before this returns
/// @param kept how many bytes it has
/// @param read reads the source
/// @param buffer takes the source's bytes
/// @param[in,out] hasher takes the bytes that are the same
/// @param[out] error why either could not be read; may be null
/// @return how they compare
[[nodiscard]] Kept compare_kept(
    const fs::path& destination,
    uint64_t kept,
    const ReadSource& read,
    std::span<uint8_t> buffer,
    oa::base::sha256::Hasher& hasher,
    std::string* error
) {
    const OwnedFile existing(oa::platform::open_file(destination, "rb"));
    std::vector<uint8_t> held(buffer.size());
    for (uint64_t at = 0; existing && at < kept;) {
        const auto wanted = first_of(buffer, kept - at);
        const auto have = first_of(held, kept - at);
        if (!read(at, wanted, error))
            return Kept::unreadable;
        const bool whole = read_exact(existing.get(), have);
        if (std::ferror(existing.get()) != 0) {
            set_error(error, "the copy could not be read");
            return Kept::unreadable;
        }
        if (!whole || !std::ranges::equal(wanted, have))
            return Kept::different;
        oa::base::sha256::update(hasher, wanted);
        at += wanted.size();
    }
    if (!existing)
        set_error(error, "the copy could not be read");
    return existing ? Kept::same : Kept::unreadable;
}

/// Says why a file's bytes could not be written, from errno.
///
/// @param otherwise the reason when the disk is not full
/// @param[out] result marked when the disk is full
/// @param[out] error the reason
void explain_write(std::string_view otherwise, StreamResult& result, std::string* error) {
    result.no_space = disk_is_full(errno);
    set_error(error, result.no_space ? "the disk filled while the game was copied" : otherwise);
}

} // namespace

void set_error(std::string* error, std::string_view text) {
    if (error != nullptr)
        *error = std::string(text);
}

void say_line(std::ostream* news, std::string_view line) {
    if (news != nullptr)
        *news << "open-annihilation: " << line << '\n';
}

std::vector<std::string_view> parts_of(std::string_view path) {
    std::vector<std::string_view> parts;
    while (true) {
        const auto end = path.find_first_of("/\\");
        parts.push_back(path.substr(0, end));
        if (end == std::string_view::npos)
            return parts;
        path.remove_prefix(end + 1);
    }
}

bool safe_copy_name(std::string_view name) {
    return std::ranges::none_of(parts_of(name), [](std::string_view part) {
        return part.empty() || part == "." || part == "..";
    });
}

fs::path stored_path(const fs::path& folder, std::string_view copy_name) {
    fs::path stored = folder;
    for (const auto part : parts_of(copy_name)) {
        if (!part.empty())
            stored /= path_from_utf8(part);
    }
    return stored;
}

fs::path partial_path(fs::path stored) {
    stored += ".part";
    return stored;
}

uint64_t regular_size(const fs::path& path) noexcept {
    std::error_code failure;
    if (!fs::is_regular_file(path, failure))
        return 0;
    const auto size = fs::file_size(path, failure);
    return failure ? 0 : size;
}

void remove_file(const fs::path& path) noexcept {
    std::error_code ignored;
    fs::remove(path, ignored);
}

bool seek_file(std::FILE* file, uint64_t offset) noexcept {
#if defined(_WIN32)
    return _fseeki64(file, static_cast<__int64>(offset), SEEK_SET) == 0;
#else
    if (offset > static_cast<uint64_t>(std::numeric_limits<off_t>::max()))
        return false;
    return ::fseeko(file, static_cast<off_t>(offset), SEEK_SET) == 0;
#endif
}

bool read_exact(std::FILE* file, std::span<uint8_t> out) noexcept {
    while (!out.empty()) {
        const std::size_t got = std::fread(out.data(), 1, out.size(), file);
        if (got == 0)
            return false;
        out = out.subspan(got);
    }
    return true;
}

bool digest_file(const fs::path& path, uint64_t size, oa::base::sha256::Digest& digest) {
    const OwnedFile file(oa::platform::open_file(path, "rb"));
    if (!file)
        return false;
    oa::base::sha256::Hasher hasher;
    std::vector<uint8_t> buffer(static_cast<std::size_t>(std::min<uint64_t>(read_bytes, size)));
    for (uint64_t left = size; left > 0;) {
        const auto piece = first_of(buffer, left);
        if (!read_exact(file.get(), piece))
            return false;
        oa::base::sha256::update(hasher, piece);
        left -= piece.size();
    }
    digest = oa::base::sha256::finish(hasher);
    return true;
}

bool sync_file(std::FILE* file) noexcept {
    if (std::fflush(file) != 0)
        return false;
#if defined(_WIN32)
    return _commit(_fileno(file)) == 0;
#else
    return ::fsync(::fileno(file)) == 0;
#endif
}

bool disk_is_full(int number) noexcept {
#if defined(EDQUOT)
    if (number == EDQUOT)
        return true;
#endif
    return number == ENOSPC;
}

bool stopped_now(const std::atomic<bool>* stop) noexcept {
    return stop != nullptr && stop->load();
}

std::size_t chunk_size(uint64_t requested) noexcept {
    const bool usual = requested == 0 || requested > content_copy_chunk_bytes;
    return static_cast<std::size_t>(usual ? content_copy_chunk_bytes : requested);
}

bool stream_from(
    const StreamRequest& request,
    uint64_t size,
    const ReadSource& read,
    StreamResult& result,
    std::string* error
) {
    result = {};
    uint64_t kept = regular_size(request.destination);
    if (kept > size) {
        remove_file(request.destination);
        kept = 0;
    }
    if (stopped_now(request.stop) && kept == 0) {
        result.stopped = true;
        return true;
    }
    oa::base::sha256::Hasher hasher;
    std::vector<uint8_t> buffer(chunk_size(request.chunk_bytes));
    if (kept > 0) {
        switch (compare_kept(request.destination, kept, read, buffer, hasher, error)) {
        case Kept::same:
            break;
        case Kept::different:
            remove_file(request.destination);
            hasher = {};
            kept = 0;
            break;
        case Kept::unreadable:
            return false;
        }
    }
    result.bytes = kept;
    if (kept > 0 && kept == size) {
        result.digest = oa::base::sha256::finish(hasher);
        return true;
    }
    const OwnedFile destination(
        oa::platform::open_file(request.destination, kept == 0 ? "wb" : "ab")
    );
    if (!destination) {
        set_error(error, "the copy could not be written");
        return false;
    }
    while (result.bytes < size) {
        if (stopped_now(request.stop)) {
            if (!sync_file(destination.get())) {
                set_error(error, "the copy could not be stored");
                return false;
            }
            result.stopped = true;
            return true;
        }
        const auto piece = first_of(buffer, size - result.bytes);
        if (!read(result.bytes, piece, error))
            return false;
        oa::base::sha256::update(hasher, piece);
        errno = 0;
        if (std::fwrite(piece.data(), 1, piece.size(), destination.get()) != piece.size()) {
            explain_write("the copy could not be written", result, error);
            return false;
        }
        result.bytes += piece.size();
        if (request.on_chunk != nullptr)
            request.on_chunk(request.chunk_context, result.bytes);
    }
    if (!sync_file(destination.get())) {
        explain_write("the copy could not be stored", result, error);
        return false;
    }
    result.digest = oa::base::sha256::finish(hasher);
    return true;
}

fs::path existing_ancestor(fs::path folder) {
    std::error_code failure;
    while (!folder.empty() && !fs::exists(folder, failure)) {
        fs::path parent = folder.parent_path();
        if (parent == folder)
            break;
        folder = std::move(parent);
    }
    return folder;
}

ContentRecord record_to_fill(
    const fs::path& folder, std::string_view bundle_id, std::string_view source, std::string* error
) {
    ContentRecord record = read_content_record(folder / std::string(content_record_name), error);
    if (!record.valid || record.bundle_id != bundle_id)
        record.files.clear();
    record.bundle_id = std::string(bundle_id);
    record.source = std::string(source);
    record.present = true;
    record.valid = true;
    return record;
}

CopyResult& fail_copy(CopyResult& result, std::string_view why, std::string_view otherwise) {
    const std::string_view reason = why.empty() ? otherwise : why;
    result.status = CopyStatus::failed;
    result.error = "The game could not be copied into Open Annihilation";
    if (!reason.empty())
        result.error.append(": ").append(reason);
    result.error.push_back('.');
    return result;
}

CopyResult& stop_copy(CopyResult& result) {
    result.status = CopyStatus::stopped;
    result.error = "The copy into Open Annihilation stopped. Start the game again to continue it.";
    return result;
}

CopyResult& end_without_room(CopyResult& result) {
    result.status = CopyStatus::no_space;
    result.error = "There is not enough free space to copy the game into Open Annihilation. Free "
                   "some space and start the game again.";
    return result;
}

bool has_room(const CopyRequest& request, const fs::path& folder, uint64_t bytes) {
    const fs::path existing = existing_ancestor(folder);
    FreeSpace free;
    if (request.free_space != nullptr) {
        free = request.free_space(request.free_space_context, existing);
    } else if (!existing.empty()) {
        std::error_code failure;
        const fs::space_info disk = fs::space(existing, failure);
        if (!failure)
            free = {.bytes = disk.available, .known = true};
    }
    return room_is_enough(free.bytes, free.known, bytes_to_make_room_for(bytes, false));
}

void notify(const CopyRequest& request, const CopyProgress& progress) {
    if (request.on_progress != nullptr)
        request.on_progress(request.progress_context, progress);
}

void ChunkReports::follow(StreamRequest& stream) {
    stream.chunk_context = this;
    stream.on_chunk = [](void* context, uint64_t written) {
        const auto& reports = *static_cast<const ChunkReports*>(context);
        reports.progress->bytes_done = reports.before + written;
        reports.progress->file_finished = false;
        notify(*reports.request, *reports.progress);
    };
}

} // namespace oa::app::copy_steps
