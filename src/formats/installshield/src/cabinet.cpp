// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Version 5 InstallShield cabinets. The header is a common header, a
// descriptor and a file table. The cabinet is a common header, a 40-byte
// volume header and the stored bytes. A compressed file is a sequence of
// raw deflate chunks.

#include "oa/formats/installshield.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/md5.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

#include <zlib.h>

namespace oa::formats::installshield {
namespace {

using base::bytes::DecodeCode;
using base::bytes::DecodeError;
using base::bytes::Decoded;
using base::bytes::load_le16;
using base::bytes::load_le32;

constexpr uint32_t k_signature = 0x28635349U;
constexpr std::size_t k_common_bytes = 20;
constexpr std::size_t k_volume_bytes = 40;
constexpr std::size_t k_prefix_bytes = k_common_bytes + k_volume_bytes;
constexpr std::size_t k_descriptor_bytes = 0x30;
constexpr std::size_t k_record_bytes = 0x3a;
constexpr std::size_t k_digest_bytes = 16;
constexpr unsigned k_split_words = 6;
constexpr int k_raw_deflate = -15;

// Descriptor fields, relative to the descriptor. The directory index starts
// at the beginning of the file table. The file index follows it, at
// directory_count * 4, and that offset is stored twice.
constexpr std::size_t k_table_offset = 0x0c;
constexpr std::size_t k_table_high = 0x10;
constexpr std::size_t k_table_size = 0x14;
constexpr std::size_t k_table_size_again = 0x18;
constexpr std::size_t k_directory_count = 0x1c;
constexpr std::size_t k_directory_index_offset = 0x20;
constexpr std::size_t k_file_index_offset = 0x24;
constexpr std::size_t k_file_count = 0x28;
constexpr std::size_t k_file_index_offset_again = 0x2c;

// File-record fields, relative to the record.
constexpr std::size_t k_name = 0x00;
// Four bytes. A value whose upper half is set names a directory this reader
// does not accept, including 0x00010000, which a two-byte read would take as 0.
constexpr std::size_t k_directory = 0x04;
constexpr std::size_t k_mark = 0x08;
constexpr std::size_t k_expanded = 0x0a;
constexpr std::size_t k_stored = 0x0e;
constexpr std::size_t k_data = 0x26;
constexpr std::size_t k_digest = 0x2a;

// Volume fields, relative to the start of the cabinet.
constexpr std::size_t k_data_offset = 20;
constexpr std::size_t k_reserved = 24;
constexpr std::size_t k_first_index = 28;
constexpr std::size_t k_last_index = 32;
constexpr std::size_t k_split = 36;

constexpr uint16_t k_known_mark =
    static_cast<uint16_t>(file_split | file_obfuscated | file_compressed | file_absent);
constexpr uint8_t k_mix = 0xd5;
constexpr uint32_t k_mix_period = 0x47;

struct Common {
    uint32_t version{};
    uint32_t volume{};
    uint32_t descriptor_offset{};
    uint32_t descriptor_size{};
};

[[nodiscard]] bool major_five(uint32_t version) noexcept {
    return (version >> 24U) == 1U && ((version >> 12U) & 0xfU) == 5U;
}

[[nodiscard]] bool fits(uint64_t size, uint64_t offset, uint64_t length) noexcept {
    return offset <= size && length <= size - offset;
}

[[nodiscard]] DecodeError fail(DecodeCode code, uint64_t offset, const char* message) noexcept {
    return DecodeError{code, offset, message, 0};
}

[[nodiscard]] bool take_u32(
    std::span<const uint8_t> bytes,
    std::size_t offset,
    uint32_t& value,
    const char* truncated,
    DecodeError& error
) noexcept {
    if (!fits(bytes.size(), offset, 4)) {
        error = fail(DecodeCode::truncated, offset, truncated);
        return false;
    }
    value = load_le32(bytes.data() + offset);
    return true;
}

// Reads the 20-byte common header and checks its signature.
[[nodiscard]] DecodeError read_common(
    std::span<const uint8_t> bytes, Common& out, const char* truncated, const char* bad_signature
) noexcept {
    uint32_t signature = 0;
    DecodeError error{};
    if (!take_u32(bytes, 0, signature, truncated, error))
        return error;
    if (signature != k_signature)
        return fail(DecodeCode::bad_signature, 0, bad_signature);
    if (!take_u32(bytes, 4, out.version, truncated, error) ||
        !take_u32(bytes, 8, out.volume, truncated, error) ||
        !take_u32(bytes, 12, out.descriptor_offset, truncated, error) ||
        !take_u32(bytes, 16, out.descriptor_size, truncated, error))
        return error;
    return {};
}

void deobfuscate(std::span<uint8_t> bytes) noexcept {
    uint32_t seed = 0;
    for (uint8_t& byte : bytes) {
        const uint8_t mixed = static_cast<uint8_t>(byte ^ k_mix);
        const uint8_t turned = static_cast<uint8_t>((mixed >> 2U) | (mixed << 6U));
        byte = static_cast<uint8_t>(turned - static_cast<uint8_t>(seed % k_mix_period));
        ++seed;
    }
}

[[nodiscard]] bool one_component(std::string_view name) noexcept {
    if (name.empty() || name == "." || name == "..")
        return false;
    return name.find('/') == std::string_view::npos && name.find('\\') == std::string_view::npos;
}

// Copies a NUL-terminated name that lies wholly inside `table`.
[[nodiscard]] DecodeError read_name(
    std::span<const uint8_t> table,
    uint32_t at,
    uint64_t reported,
    bool directory,
    std::string& name
) {
    const char* truncated = directory ? "header directory name is not terminated"
                                      : "header file name is not terminated";
    const char* too_long =
        directory ? "header directory name is too long" : "header file name is too long";
    if (at >= table.size())
        return fail(DecodeCode::truncated, reported, truncated);
    std::size_t length = 0;
    while (at + length < table.size()) {
        if (table[at + length] == 0) {
            name.assign(reinterpret_cast<const char*>(table.data() + at), length);
            return {};
        }
        if (length == max_name_bytes)
            return fail(DecodeCode::limit_exceeded, reported, too_long);
        ++length;
    }
    return fail(DecodeCode::truncated, reported, truncated);
}

enum class ChunkKind { done, memory, broken, overflow };

struct ChunkResult {
    ChunkKind kind{ChunkKind::done};
    std::size_t produced{};
};

// Inflates one raw deflate chunk into `output`. `output` may be larger than the chunk.
[[nodiscard]] ChunkResult
inflate_chunk(std::span<const uint8_t> input, std::span<uint8_t> output) noexcept {
    if (input.size() > std::numeric_limits<uInt>::max() ||
        output.size() > std::numeric_limits<uInt>::max())
        return {ChunkKind::memory, 0};
    uint8_t sink{};
    z_stream stream{};
    stream.next_in = const_cast<Bytef*>(input.data());
    stream.avail_in = static_cast<uInt>(input.size());
    // An empty output still has to be a real pointer: a chunk that inflates to
    // nothing is a finished stream, and one that inflates to a byte is not.
    stream.next_out = output.empty() ? &sink : output.data();
    stream.avail_out = output.empty() ? 0 : static_cast<uInt>(output.size());
    const int init = inflateInit2(&stream, k_raw_deflate);
    if (init == Z_MEM_ERROR)
        return {ChunkKind::memory, 0};
    if (init != Z_OK)
        return {ChunkKind::broken, 0};
    const int status = inflate(&stream, Z_FINISH);
    ChunkKind kind = ChunkKind::broken;
    if (status == Z_STREAM_END && stream.avail_in == 0)
        kind = ChunkKind::done;
    else if (status == Z_BUF_ERROR && stream.avail_out == 0)
        kind = ChunkKind::overflow;
    const ChunkResult result{kind, stream.total_out};
    inflateEnd(&stream);
    return result;
}

[[nodiscard]] bool range_inside(uint32_t offset, uint32_t length, uint64_t size) noexcept {
    return static_cast<uint64_t>(offset) <= size && static_cast<uint64_t>(length) <= size - offset;
}

[[nodiscard]] Decoded<std::vector<File>>
read_catalog(std::span<const uint8_t> header, std::span<const uint8_t> cabinet) {
    if (header.size() > max_header_bytes)
        return fail(DecodeCode::limit_exceeded, 0, "header is larger than 16 MiB");

    Common common{};
    if (const DecodeError error =
            read_common(header, common, "header is truncated", "header signature is not a cabinet");
        error.code != DecodeCode::none)
        return error;
    if (!major_five(common.version))
        return fail(
            DecodeCode::unsupported_version, 4, "header version is not a version 5 cabinet"
        );
    if (common.volume != 0)
        return fail(DecodeCode::malformed, 8, "header volume info is not zero");
    if (common.descriptor_offset < k_common_bytes)
        return fail(DecodeCode::out_of_range, 12, "header descriptor overlaps the common header");
    if (common.descriptor_offset > header.size())
        return fail(DecodeCode::out_of_range, 12, "header descriptor lies past the header");
    if (common.descriptor_size < k_descriptor_bytes)
        return fail(
            DecodeCode::malformed, 16, "header descriptor is shorter than the file table fields"
        );
    if (!fits(header.size(), common.descriptor_offset, common.descriptor_size))
        return fail(DecodeCode::out_of_range, 16, "header descriptor runs past the header");

    const uint8_t* descriptor = header.data() + common.descriptor_offset;
    const uint32_t table_offset = load_le32(descriptor + k_table_offset);
    const uint32_t table_high = load_le32(descriptor + k_table_high);
    const uint32_t table_size = load_le32(descriptor + k_table_size);
    const uint32_t table_size_again = load_le32(descriptor + k_table_size_again);
    const uint32_t directory_count = load_le32(descriptor + k_directory_count);
    const uint32_t directory_index_offset = load_le32(descriptor + k_directory_index_offset);
    const uint32_t file_index_offset = load_le32(descriptor + k_file_index_offset);
    const uint32_t file_count = load_le32(descriptor + k_file_count);
    const uint32_t file_index_offset_again = load_le32(descriptor + k_file_index_offset_again);
    const uint64_t descriptor_at = common.descriptor_offset;

    if (table_high != 0)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_table_high,
            "header file table offset is wider than 32 bits"
        );
    if (table_size != table_size_again)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_table_size_again,
            "header file table sizes differ"
        );
    if (directory_index_offset != 0)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_directory_index_offset,
            "header directory index does not start the file table"
        );
    if (directory_count > max_directories)
        return fail(
            DecodeCode::limit_exceeded,
            descriptor_at + k_directory_count,
            "header names more directories than the reader accepts"
        );
    if (file_count > max_files)
        return fail(
            DecodeCode::limit_exceeded,
            descriptor_at + k_file_count,
            "header names more files than the reader accepts"
        );
    const uint32_t file_index_at = directory_count * 4U;
    if (file_index_offset != file_index_at)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_file_index_offset,
            "header file index does not follow the directories"
        );
    if (file_index_offset_again != file_index_at)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_file_index_offset_again,
            "header file index is not repeated"
        );
    if (table_offset > header.size() - common.descriptor_offset)
        return fail(
            DecodeCode::out_of_range,
            descriptor_at + k_table_offset,
            "header file table lies past the header"
        );
    const uint64_t table_at = static_cast<uint64_t>(common.descriptor_offset) + table_offset;
    if (!fits(header.size(), table_at, table_size))
        return fail(
            DecodeCode::out_of_range,
            descriptor_at + k_table_size,
            "header file table runs past the header"
        );
    const uint64_t index_bytes = (static_cast<uint64_t>(directory_count) + file_count) * 4U;
    if (table_size < index_bytes)
        return fail(
            DecodeCode::malformed,
            descriptor_at + k_table_size,
            "header file table is smaller than its index"
        );

    const std::span<const uint8_t> table(header.data() + table_at, table_size);
    std::vector<std::string> directories;
    directories.reserve(directory_count);
    for (uint32_t index = 0; index < directory_count; ++index) {
        const uint64_t slot = table_at + static_cast<uint64_t>(index) * 4U;
        const uint32_t name_at = load_le32(table.data() + static_cast<std::size_t>(index) * 4U);
        if (name_at >= table.size())
            return fail(
                DecodeCode::out_of_range,
                slot,
                "header directory offset lies outside the file table"
            );
        std::string name;
        if (const DecodeError error = read_name(table, name_at, table_at + name_at, true, name);
            error.code != DecodeCode::none)
            return error;
        if (!name.empty() && !one_component(name))
            return fail(
                DecodeCode::malformed,
                table_at + name_at,
                "header directory name is not a single component"
            );
        directories.push_back(std::move(name));
    }

    std::vector<File> files;
    files.reserve(file_count);
    std::unordered_set<std::string> seen;
    seen.reserve(file_count);
    for (uint32_t index = 0; index < file_count; ++index) {
        const uint64_t slot = table_at + (static_cast<uint64_t>(directory_count) + index) * 4U;
        const uint32_t record_at =
            load_le32(table.data() + (static_cast<std::size_t>(directory_count) + index) * 4U);
        if (!fits(table.size(), record_at, k_record_bytes))
            return fail(
                DecodeCode::out_of_range, slot, "header file record lies outside the file table"
            );
        const uint8_t* record = table.data() + record_at;
        const uint64_t record_in_header = table_at + record_at;
        const uint16_t mark = load_le16(record + k_mark);
        if ((mark & k_known_mark) != mark)
            return fail(
                DecodeCode::malformed, record_in_header + k_mark, "header file has an unknown flag"
            );
        if ((mark & file_split) != 0)
            return fail(
                DecodeCode::malformed,
                record_in_header + k_mark,
                "header file is split across volumes"
            );
        if ((mark & file_absent) != 0)
            continue;

        const uint32_t name_at = load_le32(record + k_name);
        const uint32_t directory_index = load_le32(record + k_directory);
        const uint32_t expanded = load_le32(record + k_expanded);
        const uint32_t stored = load_le32(record + k_stored);
        const uint32_t data_at = load_le32(record + k_data);
        if (name_at >= table.size())
            return fail(
                DecodeCode::truncated,
                record_in_header + k_name,
                "header file name is not terminated"
            );
        std::string name;
        if (const DecodeError error = read_name(table, name_at, table_at + name_at, false, name);
            error.code != DecodeCode::none)
            return error;
        if (name.empty())
            return fail(DecodeCode::malformed, table_at + name_at, "header file name is empty");
        if (!one_component(name))
            return fail(
                DecodeCode::malformed,
                table_at + name_at,
                "header file name is not a single component"
            );
        if (directory_index >= directories.size())
            return fail(
                DecodeCode::out_of_range,
                record_in_header + k_directory,
                "header file names a directory that is not listed"
            );
        if (expanded > max_file_bytes)
            return fail(
                DecodeCode::limit_exceeded,
                record_in_header + k_expanded,
                "header file is larger than the reader accepts"
            );
        if (stored > max_file_bytes)
            return fail(
                DecodeCode::limit_exceeded,
                record_in_header + k_stored,
                "header file is larger than the reader accepts"
            );
        if ((mark & file_compressed) == 0 && stored != expanded)
            return fail(
                DecodeCode::malformed,
                record_in_header + k_stored,
                "header file stores a different length than it expands to"
            );

        std::string path;
        const std::string& directory = directories[directory_index];
        if (directory.empty()) {
            path = std::move(name);
        } else {
            path.reserve(directory.size() + 1U + name.size());
            path = directory;
            path.push_back('/');
            path += name;
        }
        if (!seen.insert(path).second)
            return fail(DecodeCode::malformed, record_in_header, "header names one path twice");

        File file;
        file.path = std::move(path);
        file.bytes = expanded;
        file.stored_bytes = stored;
        file.cabinet_offset = data_at;
        file.compressed = (mark & file_compressed) != 0;
        file.obfuscated = (mark & file_obfuscated) != 0;
        std::memcpy(file.digest.data(), record + k_digest, k_digest_bytes);
        files.push_back(std::move(file));
    }

    if (cabinet.size() > max_cabinet_bytes)
        return fail(DecodeCode::limit_exceeded, 0, "cabinet is larger than 4 GiB");
    Common volume_common{};
    if (const DecodeError error = read_common(
            cabinet, volume_common, "cabinet is truncated", "cabinet signature is not a cabinet"
        );
        error.code != DecodeCode::none)
        return error;
    if (volume_common.version != common.version)
        return fail(
            DecodeCode::unsupported_version, 4, "cabinet version does not match the header"
        );
    if (volume_common.volume != 0)
        return fail(DecodeCode::malformed, 8, "cabinet volume info is not zero");
    if (volume_common.descriptor_size != 0)
        return fail(DecodeCode::malformed, 16, "cabinet descriptor is not empty");

    uint32_t data_offset = 0;
    uint32_t reserved = 0;
    uint32_t first_index = 0;
    uint32_t last_index = 0;
    uint32_t split_words[k_split_words]{};
    DecodeError error{};
    if (!take_u32(cabinet, k_data_offset, data_offset, "cabinet is truncated", error) ||
        !take_u32(cabinet, k_reserved, reserved, "cabinet is truncated", error) ||
        !take_u32(cabinet, k_first_index, first_index, "cabinet is truncated", error) ||
        !take_u32(cabinet, k_last_index, last_index, "cabinet is truncated", error))
        return error;
    for (unsigned word = 0; word < k_split_words; ++word) {
        if (!take_u32(
                cabinet,
                k_split + static_cast<std::size_t>(word) * 4U,
                split_words[word],
                "cabinet is truncated",
                error
            ))
            return error;
    }
    if (data_offset < k_prefix_bytes)
        return fail(
            DecodeCode::out_of_range,
            k_data_offset,
            "cabinet data offset lies inside the volume header"
        );
    if (data_offset > cabinet.size())
        return fail(
            DecodeCode::out_of_range, k_data_offset, "cabinet data offset lies past the cabinet"
        );
    if (data_offset != volume_common.descriptor_offset)
        return fail(
            DecodeCode::malformed, 12, "cabinet descriptor offset does not match the data offset"
        );
    if (reserved != 0)
        return fail(DecodeCode::malformed, k_reserved, "cabinet reserved word is not zero");
    if (first_index != 0)
        return fail(DecodeCode::malformed, k_first_index, "cabinet first file index is not zero");
    const uint32_t expected_last = file_count == 0 ? 0 : file_count - 1U;
    if (last_index != expected_last)
        return fail(
            DecodeCode::malformed,
            k_last_index,
            "cabinet last file index does not name the last file"
        );
    for (unsigned word = 0; word < k_split_words; ++word) {
        if (split_words[word] != 0)
            return fail(
                DecodeCode::malformed,
                k_split + static_cast<uint64_t>(word) * 4U,
                "cabinet splits a file across volumes"
            );
    }

    // The stored range is checked against the volume's data offset, so a failure names
    // the record's data field. Absent entries stay in the index and are skipped again.
    std::size_t readable = 0;
    for (uint32_t index = 0; index < file_count; ++index) {
        const uint32_t record_at =
            load_le32(table.data() + (static_cast<std::size_t>(directory_count) + index) * 4U);
        const uint8_t* record = table.data() + record_at;
        const uint16_t mark = load_le16(record + k_mark);
        if ((mark & file_absent) != 0)
            continue;
        const File& file = files[readable];
        ++readable;
        const uint64_t field = table_at + record_at + k_data;
        if (file.cabinet_offset < data_offset)
            return fail(
                DecodeCode::out_of_range, field, "header file starts before the cabinet data"
            );
        if (!range_inside(file.cabinet_offset, file.stored_bytes, cabinet.size()))
            return fail(DecodeCode::out_of_range, field, "header file runs past the cabinet");
    }
    return files;
}

[[nodiscard]] Decoded<std::vector<uint8_t>>
expand_file(std::span<const uint8_t> cabinet, const File& file) {
    if (cabinet.size() > max_cabinet_bytes)
        return fail(DecodeCode::limit_exceeded, 0, "cabinet is larger than 4 GiB");
    if (file.bytes > max_file_bytes || file.stored_bytes > max_file_bytes)
        return fail(
            DecodeCode::limit_exceeded,
            file.cabinet_offset,
            "cabinet file is larger than the reader accepts"
        );
    if (!file.compressed && file.stored_bytes != file.bytes)
        return fail(
            DecodeCode::malformed,
            file.cabinet_offset,
            "cabinet file stores a different length than it expands to"
        );
    if (!range_inside(file.cabinet_offset, file.stored_bytes, cabinet.size()))
        return fail(
            DecodeCode::out_of_range, file.cabinet_offset, "cabinet file runs past the cabinet"
        );

    std::vector<uint8_t> owned;
    std::span<const uint8_t> stored;
    if (file.stored_bytes == 0) {
        stored = {};
    } else if (file.obfuscated) {
        owned.assign(
            cabinet.data() + file.cabinet_offset,
            cabinet.data() + file.cabinet_offset + file.stored_bytes
        );
        deobfuscate(owned);
        stored = owned;
    } else {
        stored = std::span<const uint8_t>(cabinet.data() + file.cabinet_offset, file.stored_bytes);
    }

    std::vector<uint8_t> plain(file.bytes);
    if (!file.compressed) {
        if (!plain.empty())
            std::memcpy(plain.data(), stored.data(), plain.size());
    } else {
        std::size_t cursor = 0;
        std::size_t filled = 0;
        while (cursor < stored.size()) {
            const uint64_t chunk_at = static_cast<uint64_t>(file.cabinet_offset) + cursor;
            if (stored.size() - cursor < 2)
                return fail(DecodeCode::truncated, chunk_at, "cabinet chunk length is truncated");
            const uint16_t chunk_length = load_le16(stored.data() + cursor);
            if (chunk_length == 0)
                return fail(DecodeCode::malformed, chunk_at, "cabinet chunk length is zero");
            if (static_cast<std::size_t>(chunk_length) > stored.size() - cursor - 2)
                return fail(
                    DecodeCode::out_of_range, chunk_at, "cabinet chunk runs past the stored bytes"
                );
            const std::span<const uint8_t> chunk(stored.data() + cursor + 2, chunk_length);
            std::span<uint8_t> room{};
            if (filled < plain.size())
                room = std::span<uint8_t>(plain.data() + filled, plain.size() - filled);
            const ChunkResult inflated = inflate_chunk(chunk, room);
            if (inflated.kind == ChunkKind::memory)
                return fail(DecodeCode::limit_exceeded, chunk_at, "cabinet is too large to read");
            if (inflated.kind == ChunkKind::overflow)
                return fail(
                    DecodeCode::malformed, chunk_at, "cabinet file expands to a different size"
                );
            if (inflated.kind != ChunkKind::done)
                return fail(DecodeCode::malformed, chunk_at, "cabinet chunk does not inflate");
            filled += inflated.produced;
            cursor += static_cast<std::size_t>(2 + chunk_length);
        }
        if (filled != plain.size())
            return fail(
                DecodeCode::malformed,
                file.cabinet_offset,
                "cabinet file expands to a different size"
            );
    }

    const std::array<uint8_t, k_digest_bytes> digest = oa::base::md5::digest_of(plain);
    if (std::memcmp(digest.data(), file.digest.data(), k_digest_bytes) != 0)
        return fail(
            DecodeCode::malformed, file.cabinet_offset, "cabinet file digest does not match"
        );
    return plain;
}

} // namespace

Decoded<std::vector<File>>
file_table(std::span<const uint8_t> header, std::span<const uint8_t> cabinet) {
    try {
        return read_catalog(header, cabinet);
    } catch (const std::bad_alloc&) {
        return fail(DecodeCode::limit_exceeded, 0, "cabinet is too large to read");
    }
}

Decoded<std::vector<uint8_t>> read_file(std::span<const uint8_t> cabinet, const File& file) {
    try {
        return expand_file(cabinet, file);
    } catch (const std::bad_alloc&) {
        return fail(DecodeCode::limit_exceeded, 0, "cabinet is too large to read");
    }
}

} // namespace oa::formats::installshield
