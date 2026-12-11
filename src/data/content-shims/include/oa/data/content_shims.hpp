// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Compatibility shims: small corrections the engine makes, as it loads them,
// to exact files of published mods whose data cannot work as written, in
// 3.1c as in the engine. Each shim names one file by its size and SHA-256
// and replaces one word of it, so a later release of the mod, or any other
// file, is never touched. docs/mods/compatibility-shims.md gives the policy,
// how a shim is applied and how to add one.

#include "oa/base/sha256.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::data::content_shims {

/// The kind of file a shim corrects, which says where the engine applies it.
enum class FileKind : uint8_t {
    /// A unit's COB script, scripts/<unit>.cob: corrected before a unit type
    /// parses it, and before the battle room's unit sync hashes it.
    unit_script,
};

/// One 32-bit little-endian word of a file replaced by another.
struct WordPatch {
    uint32_t offset{};      ///< byte offset of the word in the file
    uint32_t expected{};    ///< the word the file holds there
    uint32_t replacement{}; ///< the word the engine reads in its place
};

/// A correction to one exact file.
///
/// A file may have several shims; they sit together in the table, and they
/// apply together or not at all.
struct Shim {
    std::string_view id{};         ///< stable name, kebab case, logged when the shim applies
    std::string_view file{};       ///< the file's path in the game data, as the mod ships it
    std::string_view summary{};    ///< what the correction does, in a few words, for the log
    FileKind kind{};               ///< where the engine applies it
    uint32_t size{};               ///< the file's size, in bytes
    base::sha256::Digest sha256{}; ///< the file's SHA-256
    WordPatch patch{};             ///< the word it replaces
};

/// Returns the engine's own table of shims.
///
/// @return every shim, those of one file together
[[nodiscard]] std::span<const Shim> shims() noexcept;

/// Corrects a file the engine is loading when a table holds shims for
/// exactly these bytes.
///
/// The file's SHA-256 is taken only when some shim of its kind names its
/// size. The shims of the first entry whose kind, size and SHA-256 match,
/// and of the entries after it that name the same file, are applied in
/// table order, and only when every one of them finds the word it expects
/// at its offset; otherwise the file is left as it is.
///
/// @param kind the kind of file being loaded
/// @param[in,out] bytes the whole file, as read from the game data
/// @param table the shims to look in
/// @return the shims applied, a run of `table`; empty when none applied
[[nodiscard]] std::span<const Shim> apply_shims(
    FileKind kind, std::span<uint8_t> bytes, std::span<const Shim> table = shims()
) noexcept;

/// What makes a table of shims unusable.
enum class TableProblem : uint8_t {
    none,               ///< the table is usable
    empty_id,           ///< a shim has no id, file or summary
    duplicate_id,       ///< two shims share an id
    patch_outside_file, ///< a word lies past the file's end, or the file is empty
    patch_changes_none, ///< a word is replaced by itself
    patches_overlap,    ///< two words of one file overlap
    file_split,         ///< the shims of one file are not together
};

/// Checks that a table of shims can be applied as written.
///
/// @param table the shims to check
/// @param[out] index the first shim found at fault; left unchanged when none is
/// @return the first problem found, or none
[[nodiscard]] TableProblem table_problem(std::span<const Shim> table, size_t& index) noexcept;

} // namespace oa::data::content_shims
