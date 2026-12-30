// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builds an HPI version 2 archive in memory: a directory block, a name block
// and one stored or zlib chunk per file. A directory block can itself be one
// zlib chunk, scrambled or not. The copyright trailer is appended.
#pragma once

#include "oa/base/bytes.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/sqsh.hpp"

#include <zlib.h>

#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::hpi_test {

struct V2File {
    std::string path;
    std::vector<uint8_t> bytes;
    bool zlib{false};
    bool scrambled{false};
    uint32_t stamp{0};
};

struct V2Options {
    bool compress_directory{false};
    bool scramble_directory{false};
};

struct V2Archive {
    std::vector<uint8_t> bytes;
    uint32_t directory_offset{0};
    uint32_t directory_size{0};
};

namespace detail {

/// Writes a little-endian 32-bit value at a byte offset.
inline void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    base::bytes::store_le32(bytes.data() + at, value);
}

/// One SQSH zlib chunk, scrambled when asked.
inline std::vector<uint8_t> zlib_chunk(std::span<const uint8_t> plain, bool scrambled) {
    uLongf packed = compressBound(static_cast<uLong>(plain.size()));
    std::vector<uint8_t> payload(packed);
    const auto status =
        compress(payload.data(), &packed, plain.data(), static_cast<uLong>(plain.size()));
    if (status != Z_OK)
        throw std::runtime_error("zlib compress failed");
    payload.resize(packed);
    if (scrambled)
        formats::sqsh::encrypt_chunk(payload);
    const auto sum = formats::sqsh::chunk_checksum(payload);
    std::vector<uint8_t> chunk(formats::hpi::SQSHHeaderSize + payload.size());
    put32(chunk, 0, formats::hpi::ChunkMarker);
    chunk[5] = 2;
    chunk[6] = scrambled ? 1 : 0;
    put32(chunk, 7, static_cast<uint32_t>(payload.size()));
    put32(chunk, 11, static_cast<uint32_t>(plain.size()));
    put32(chunk, 15, sum);
    std::copy(payload.begin(), payload.end(), chunk.begin() + formats::hpi::SQSHHeaderSize);
    return chunk;
}

struct NodeFile {
    std::string name;
    std::vector<uint8_t> bytes;
    bool zlib{false};
    bool scrambled{false};
    uint32_t stamp{0};
    uint32_t name_at{0};
    uint32_t record_at{0};
    uint32_t data_at{0};
};

struct NodeDir {
    std::string name;
    uint32_t name_at{0};
    uint32_t header_at{0};
    std::vector<NodeDir> subs;
    std::vector<NodeFile> files;
};

/// Returns the named subdirectory, creating it when it is missing.
inline NodeDir* ensure_dir(NodeDir& parent, const std::string& name) {
    for (auto& sub : parent.subs)
        if (sub.name == name)
            return &sub;
    parent.subs.push_back(NodeDir{name, 0, 0, {}, {}});
    return &parent.subs.back();
}

/// Adds one file under its path in the directory tree.
inline void add_file(NodeDir& root, const V2File& file) {
    std::vector<std::string> parts;
    std::string part;
    for (const char character : file.path) {
        if (character == '/' || character == '\\') {
            if (!part.empty())
                parts.push_back(std::move(part));
            part.clear();
        } else {
            part.push_back(character);
        }
    }
    if (!part.empty())
        parts.push_back(std::move(part));
    if (parts.empty())
        throw std::invalid_argument("HPI v2 file has no name");
    NodeDir* directory = &root;
    for (std::size_t index = 0; index + 1 < parts.size(); ++index)
        directory = ensure_dir(*directory, parts[index]);
    directory->files.push_back(
        NodeFile{parts.back(), file.bytes, file.zlib, file.scrambled, file.stamp, 0, 0, 0}
    );
}

/// Writes this directory's names and records where each one starts.
inline void assign_names(NodeDir& directory, std::vector<uint8_t>& names) {
    const auto put = [&](const std::string& name) {
        const auto at = static_cast<uint32_t>(names.size());
        names.insert(names.end(), name.begin(), name.end());
        names.push_back(0);
        return at;
    };
    directory.name_at = put(directory.name);
    for (auto& sub : directory.subs)
        assign_names(sub, names);
    for (auto& file : directory.files)
        file.name_at = put(file.name);
}

/// Lays this directory's records into the directory block.
inline void layout(NodeDir& directory, std::vector<uint8_t>& block) {
    const auto first_sub = static_cast<uint32_t>(block.size());
    block.resize(block.size() + directory.subs.size() * formats::hpi::DirectoryRecordSizeV2);
    for (std::size_t index = 0; index < directory.subs.size(); ++index) {
        directory.subs[index].header_at =
            first_sub + static_cast<uint32_t>(index * formats::hpi::DirectoryRecordSizeV2);
    }
    const auto first_file = static_cast<uint32_t>(block.size());
    block.resize(block.size() + directory.files.size() * formats::hpi::FileRecordSizeV2);
    for (std::size_t index = 0; index < directory.files.size(); ++index) {
        directory.files[index].record_at =
            first_file + static_cast<uint32_t>(index * formats::hpi::FileRecordSizeV2);
    }
    put32(block, directory.header_at, directory.name_at);
    put32(block, directory.header_at + 4, directory.subs.empty() ? 0 : first_sub);
    put32(block, directory.header_at + 8, static_cast<uint32_t>(directory.subs.size()));
    put32(block, directory.header_at + 12, directory.files.empty() ? 0 : first_file);
    put32(block, directory.header_at + 16, static_cast<uint32_t>(directory.files.size()));
    for (auto& sub : directory.subs)
        layout(sub, block);
}

/// Places file bytes and fills each file record.
inline void
place_files(NodeDir& directory, std::vector<uint8_t>& block, std::vector<uint8_t>& data) {
    for (auto& file : directory.files) {
        file.data_at = static_cast<uint32_t>(formats::hpi::HeaderSizeV2 + data.size());
        std::vector<uint8_t> stored =
            file.zlib ? zlib_chunk(file.bytes, file.scrambled) : file.bytes;
        data.insert(data.end(), stored.begin(), stored.end());
        put32(block, file.record_at, file.name_at);
        put32(block, file.record_at + 4, file.data_at);
        put32(block, file.record_at + 8, static_cast<uint32_t>(file.bytes.size()));
        put32(block, file.record_at + 12, file.zlib ? static_cast<uint32_t>(stored.size()) : 0);
        put32(block, file.record_at + 16, file.stamp);
        put32(block, file.record_at + 20, 0);
    }
    for (auto& sub : directory.subs)
        place_files(sub, block, data);
}

} // namespace detail

/// Builds a version 2 archive. File paths use '/' between directory names.
///
/// @param files the files, in the order their records are written
/// @param options whether the directory block is one zlib chunk
/// @return the archive bytes and where the raw directory block sits
inline V2Archive write_v2(std::span<const V2File> files, const V2Options& options = {}) {
    detail::NodeDir root;
    for (const auto& file : files)
        detail::add_file(root, file);
    std::vector<uint8_t> names;
    detail::assign_names(root, names);
    std::vector<uint8_t> directory(formats::hpi::DirectoryRecordSizeV2);
    root.header_at = 0;
    detail::layout(root, directory);
    std::vector<uint8_t> data;
    detail::place_files(root, directory, data);
    const auto stored_directory = options.compress_directory
                                      ? detail::zlib_chunk(directory, options.scramble_directory)
                                      : directory;
    V2Archive archive;
    archive.directory_offset = static_cast<uint32_t>(formats::hpi::HeaderSizeV2 + data.size());
    archive.directory_size = static_cast<uint32_t>(stored_directory.size());
    const auto name_offset = archive.directory_offset + archive.directory_size;
    archive.bytes.assign(formats::hpi::HeaderSizeV2, 0);
    detail::put32(archive.bytes, 0, formats::hpi::HeaderMarker);
    detail::put32(archive.bytes, 4, formats::hpi::VersionV2);
    detail::put32(archive.bytes, 8, archive.directory_offset);
    detail::put32(archive.bytes, 12, archive.directory_size);
    detail::put32(archive.bytes, 16, name_offset);
    detail::put32(archive.bytes, 20, static_cast<uint32_t>(names.size()));
    detail::put32(archive.bytes, 24, formats::hpi::HeaderSizeV2);
    archive.bytes.insert(archive.bytes.end(), data.begin(), data.end());
    archive.bytes.insert(archive.bytes.end(), stored_directory.begin(), stored_directory.end());
    archive.bytes.insert(archive.bytes.end(), names.begin(), names.end());
    archive.bytes.insert(
        archive.bytes.end(), formats::hpi::Trailer.begin(), formats::hpi::Trailer.end()
    );
    return archive;
}

/// Writes `signature` in front of the copyright trailer and records its offset.
///
/// The bytes the signature covers, the header from offset 8 through 27 and the
/// raw directory block, are left as they were.
///
/// @param archive the archive
/// @param signature the signature bytes
inline void attach_signature(V2Archive& archive, std::span<const uint8_t> signature) {
    const auto trailer = formats::hpi::Trailer.size();
    if (archive.bytes.size() < trailer)
        throw std::invalid_argument("archive has no trailer");
    const auto at = static_cast<uint32_t>(archive.bytes.size() - trailer);
    archive.bytes.insert(
        archive.bytes.end() - static_cast<std::ptrdiff_t>(trailer),
        signature.begin(),
        signature.end()
    );
    detail::put32(archive.bytes, 28, at);
}

} // namespace oa::hpi_test
