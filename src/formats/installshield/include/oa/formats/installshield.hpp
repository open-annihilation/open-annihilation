// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A version 5 InstallShield cabinet. The header span holds the file table
// and the cabinet span holds each file's stored bytes. Nothing here opens a
// file or keeps either span.
#pragma once

#include "oa/base/bytes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdint.h>
#include <string>
#include <vector>

namespace oa::formats::installshield {

/// The most bytes a header may hold.
inline constexpr std::size_t max_header_bytes = 16U * 1024U * 1024U;

/// The most bytes of a directory or file name, not counting its NUL.
inline constexpr std::size_t max_name_bytes = 1024;

/// The most directories one header may name.
inline constexpr uint32_t max_directories = 65535;

/// The most file entries one header may name, including entries that are absent.
inline constexpr uint32_t max_files = 65535;

/// The most bytes one file may occupy, stored or expanded.
inline constexpr uint32_t max_file_bytes = 256U * 1024U * 1024U;

/// The most bytes a cabinet may hold. A stored offset is 32 bits wide.
inline constexpr uint64_t max_cabinet_bytes = 0xffffffffU;

/// The file continues in another volume. This reader rejects that.
inline constexpr uint16_t file_split = 1U;

/// The stored bytes are obfuscated, and are restored before they are read.
inline constexpr uint16_t file_obfuscated = 2U;

/// The stored bytes are a series of raw deflate chunks.
inline constexpr uint16_t file_compressed = 4U;

/// The entry names no file and is left out of the file table.
inline constexpr uint16_t file_absent = 8U;

/// One file named by the header.
struct File {
    /// Path relative to the cabinet root. A directory and a name are joined with '/'.
    std::string path{};
    /// Expanded size, in bytes.
    uint32_t bytes{};
    /// Stored size, in bytes. A compressed file counts each chunk's length prefix.
    uint32_t stored_bytes{};
    /// Offset of the stored bytes in the cabinet.
    uint32_t cabinet_offset{};
    /// True when the stored bytes are raw deflate chunks.
    bool compressed{};
    /// True when the stored bytes are obfuscated.
    bool obfuscated{};
    /// MD5 of the expanded bytes.
    std::array<uint8_t, 16> digest{};
};

/// Reads the file table of a version 5 cabinet.
///
/// Absent entries are left out. A split file, a volume other than the
/// first, or a version other than 5 is rejected, and so is a cabinet that
/// divides a file across volumes. On failure the result has no file list.
/// The table is checked against `cabinet` only to see that each file's
/// stored range lies in it; the bytes themselves are read by `read_file`.
///
/// @param header the file-table bytes
/// @param cabinet the volume that holds the stored bytes
/// @return the files in table order; or, at the offset of the field that
///         failed, truncated, bad_signature, unsupported_version, malformed,
///         out_of_range or limit_exceeded. The offset is in `header` or in
///         `cabinet`, and the message names which
[[nodiscard]] base::bytes::Decoded<std::vector<File>>
file_table(std::span<const uint8_t> header, std::span<const uint8_t> cabinet);

/// Expands one file's bytes from the cabinet.
///
/// Obfuscated bytes are restored first. A compressed file is then a series
/// of raw deflate chunks, each a 16-bit length and that many deflate bytes,
/// inflated on its own and concatenated. The expanded bytes have to match
/// `file.digest`.
///
/// @param cabinet the volume bytes
/// @param file a file from file_table, or the same fields
/// @return the expanded bytes; or truncated, malformed, out_of_range or
///         limit_exceeded at the cabinet offset of the file or the chunk
[[nodiscard]] base::bytes::Decoded<std::vector<uint8_t>>
read_file(std::span<const uint8_t> cabinet, const File& file);

} // namespace oa::formats::installshield
