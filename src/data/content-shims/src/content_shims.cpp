// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/data/content_shims.hpp"

#include <array>
#include <cstddef>

namespace oa::data::content_shims {
namespace {

/// Size of a patched word, in bytes.
constexpr uint32_t word_bytes = 4;

/// Reads a SHA-256 written as hexadecimal digits when the table compiles.
///
/// @param text 64 hexadecimal digits
/// @return the digest; all zero for text that is not one, which the table's
///         static_assert refuses
consteval base::sha256::Digest digest_from_hex(std::string_view text) {
    return base::sha256::parse_hex(text).value_or(base::sha256::Digest{});
}

// A mod's 10.2.0 release, whose Big Bertha and air repair pad build upgrades
// on their pads. Each upgrade script looks among the units near it for its
// finished upgrade by the upgrade model's height (UNIT_HEIGHT), but compares
// with the height of the matching Core upgrade's model, so the Arm unit
// never takes its upgrade in. The same scripts in the mod's 9.9.7 release
// compare with the Arm models' own heights.
constexpr std::array<Shim, 2> engine_table{{
    {
        "armbrtha-upgrade-height",
        "scripts/ARMBRTHA.cob",
        "the Big Bertha finds its Vulcan upgrade (ARMBRTHA_UPG, 1820443 high)",
        FileKind::unit_script,
        25263,
        digest_from_hex("042e6486ed1d18508b00f0e2f96db14b30654746b67c3feea345be32da7faa2a"),
        {15680, 3781490, 1820443},
    },
    {
        "armasp-upgrade-height",
        "scripts/ARMASP.cob",
        "the air repair pad finds its upgrade (ARMASP_UPGRADE, 1711415 high)",
        FileKind::unit_script,
        12444,
        digest_from_hex("1fdfb3b0b7ced097e39cfed5bbcb86400c8f48ba5cde541d4b5019a3554d9b9d"),
        {9184, 3009819, 1711415},
    },
}};

/// Tells whether every digest of the table was written as 64 hexadecimal digits.
///
/// @return false when a digest read as all zero
consteval bool digests_written() {
    for (const Shim& shim : engine_table)
        if (shim.sha256 == base::sha256::Digest{})
            return false;
    return true;
}

static_assert(digests_written(), "a shim's SHA-256 is not 64 hexadecimal digits");

/// Reads a little-endian word.
///
/// @param bytes the file
/// @param offset byte offset of the word; the word lies within the file
/// @return the word
uint32_t read_word(std::span<const uint8_t> bytes, uint32_t offset) noexcept {
    return static_cast<uint32_t>(bytes[offset]) | static_cast<uint32_t>(bytes[offset + 1]) << 8 |
           static_cast<uint32_t>(bytes[offset + 2]) << 16 |
           static_cast<uint32_t>(bytes[offset + 3]) << 24;
}

/// Writes a little-endian word.
///
/// @param[in,out] bytes the file
/// @param offset byte offset of the word; the word lies within the file
/// @param word the word
void write_word(std::span<uint8_t> bytes, uint32_t offset, uint32_t word) noexcept {
    for (uint32_t index = 0; index < word_bytes; ++index)
        bytes[offset + index] = static_cast<uint8_t>(word >> (8 * index));
}

/// Tells whether two shims name the same file.
///
/// @param a a shim
/// @param b another shim
/// @return true when their kind, size and SHA-256 are the same
bool same_file(const Shim& a, const Shim& b) noexcept {
    return a.kind == b.kind && a.size == b.size && a.sha256 == b.sha256;
}

/// Tells whether a shim's word lies within its file.
///
/// @param shim the shim
/// @return true when the whole word lies within the file's size
bool patch_inside(const Shim& shim) noexcept {
    return shim.size >= word_bytes && shim.patch.offset <= shim.size - word_bytes;
}

} // namespace

std::span<const Shim> shims() noexcept {
    return engine_table;
}

std::span<const Shim>
apply_shims(FileKind kind, std::span<uint8_t> bytes, std::span<const Shim> table) noexcept {
    bool sized = false;
    for (const Shim& shim : table)
        sized = sized || (shim.kind == kind && shim.size == bytes.size());
    if (!sized)
        return {};
    const base::sha256::Digest digest = base::sha256::digest_of(bytes);
    size_t first = 0;
    while (first < table.size() &&
           !(table[first].kind == kind && table[first].size == bytes.size() &&
             table[first].sha256 == digest))
        ++first;
    if (first == table.size())
        return {};
    size_t end = first + 1;
    while (end < table.size() && same_file(table[end], table[first]))
        ++end;
    const std::span<const Shim> run = table.subspan(first, end - first);
    // Every word must be where the table says, as it is in the file the table
    // was written from; a word that is not leaves the whole file unchanged.
    for (const Shim& shim : run)
        if (!patch_inside(shim) || read_word(bytes, shim.patch.offset) != shim.patch.expected)
            return {};
    for (const Shim& shim : run)
        write_word(bytes, shim.patch.offset, shim.patch.replacement);
    return run;
}

TableProblem table_problem(std::span<const Shim> table, size_t& index) noexcept {
    for (size_t at = 0; at < table.size(); ++at) {
        const Shim& shim = table[at];
        const auto fail = [&](TableProblem problem) {
            index = at;
            return problem;
        };
        if (shim.id.empty() || shim.file.empty() || shim.summary.empty())
            return fail(TableProblem::empty_id);
        if (!patch_inside(shim))
            return fail(TableProblem::patch_outside_file);
        if (shim.patch.expected == shim.patch.replacement)
            return fail(TableProblem::patch_changes_none);
        for (size_t before = 0; before < at; ++before) {
            const Shim& earlier = table[before];
            if (earlier.id == shim.id)
                return fail(TableProblem::duplicate_id);
            if (!same_file(earlier, shim))
                continue;
            if (!same_file(table[at - 1], shim))
                return fail(TableProblem::file_split);
            const uint32_t gap = earlier.patch.offset > shim.patch.offset
                                     ? earlier.patch.offset - shim.patch.offset
                                     : shim.patch.offset - earlier.patch.offset;
            if (gap < word_bytes)
                return fail(TableProblem::patches_overlap);
        }
    }
    return TableProblem::none;
}

} // namespace oa::data::content_shims
