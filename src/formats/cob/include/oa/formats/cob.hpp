// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace oa::formats::cob {

// COB header: 11 little-endian 32-bit words, 44 bytes, whose offsets locate
// every table. The VersionSignature word is kept. Which game is asking
// decides whether the two words after the header are a string table.

/// The VersionSignature Total Annihilation's own scripts store. Files that
/// store another value load by the same header offsets.
inline constexpr uint32_t version_ta = 4;
/// The VersionSignature Kingdoms scripts store.
inline constexpr uint32_t version_kingdoms = 6;
inline constexpr std::size_t header_dwords = 11;
inline constexpr std::size_t header_bytes = header_dwords * sizeof(uint32_t);
/// The two words a Kingdoms script stores between the header and its code.
inline constexpr std::size_t kingdoms_tail_bytes = 8;

struct CobHeader {
    uint32_t version_signature = 0;
    uint32_t script_count = 0;
    uint32_t piece_count = 0;
    uint32_t code_word_count = 0;
    uint32_t static_variable_count = 0;
    /// Kingdoms sound pairs at the start of the name pool. Zero for TA.
    uint32_t sound_count = 0;
    uint32_t script_entry_offset = 0;
    uint32_t script_name_offset_table = 0;
    uint32_t piece_name_offset_table = 0;
    uint32_t code_offset = 0;
    uint32_t name_pool_offset = 0;
    /// File offset of the string-offset table. Zero when the file has none.
    uint32_t string_table_offset = 0;
    /// How many strings that table names. Zero when the file has none.
    uint32_t string_count = 0;
};

struct Script {
    std::string name;
    // Code is indexed in 32-bit words, not bytes.
    uint32_t entry_word = 0;
};

/// A Kingdoms sound pair. The first word is kept as stored.
struct Sound {
    uint32_t number{};
    std::string name;
};

struct CobProgram {
    CobHeader header;
    std::vector<uint32_t> code;
    std::vector<uint32_t> entry_points;
    std::vector<Script> scripts;
    std::vector<std::string> piece_names;
    /// Strings named by index from the code: a sound, or a mission command.
    std::vector<std::string> strings;
    // Hash of the whole COB file that the unit loader records; a saved
    // script state carries it as the script's identity.
    uint32_t file_hash = 0;
    /// Sound pairs in file order, separate from the indexed strings.
    std::vector<Sound> sounds;
};

/// Returns the identity a saved script state carries.
///
/// @param program loaded COB program
/// @return the file hash recorded when the script was loaded
[[nodiscard]] inline uint32_t script_identity(const CobProgram& program) noexcept {
    return program.file_hash;
}

/// Which game's rules read a script. Total Annihilation never reads the two
/// words after the header. Kingdoms refuses a version above 6 and, for a
/// version of 5 or 6, reads those words as the string table.
enum class Rules {
    total_annihilation,
    kingdoms,
};

struct ParseLimits {
    std::size_t max_file_bytes = 64U * 1024U * 1024U;
    uint32_t max_scripts = 65536;
    uint32_t max_pieces = 65536;
    uint32_t max_code_words = 1U << 20;
    uint32_t max_static_variables = 65536;
    /// Strings in one file's string table.
    uint32_t max_strings = 65536;
    /// The game whose script rules apply. Total Annihilation is the default,
    /// so a caller that does not say leaves every previous file unchanged.
    Rules rules = Rules::total_annihilation;
    std::size_t max_name_bytes = 4096;
    /// Script, piece, sound and string bytes one file copies in all, a name named by
    /// several entries counting each time; the most a file of the game or
    /// the mods it was measured against copies is 1,627, before Kingdoms
    /// string tables.
    std::size_t max_total_name_bytes = 64U * 1024U;
    /// Number of sound pairs a Kingdoms file may hold.
    uint32_t max_sounds = 65536;
};

/// Decodes a COB image into its code, entry, name, piece and string tables.
///
/// The tables are read where the header's offsets put them. Total
/// Annihilation's rule never reads the two words after the header, so the
/// result has no strings. Kingdoms' rule refuses a version above 6 and, when
/// the version is 5 or 6, reads those words as the string-table offset and
/// count. A version 5 or 6 file whose code starts inside those eight bytes
/// is refused: the program would otherwise take its first code words as the
/// table. The tables are copied into bounded tables; overlapping or
/// out-of-range sections are rejected. Kingdoms reads sound pairs at the
/// start of the name pool, resolving the second word of each pair as a name.
/// Total Annihilation requires a zero sound count. All copied text shares
/// one byte limit. Under Kingdoms' rule the text at the end of the file may
/// end there without a zero. Total Annihilation's rule refuses it.
///
/// @param bytes the whole COB file
/// @param limits allocation and count bounds, and which game's rules apply
/// @return the program, with a file hash of zero for the caller to record;
///         or, at its file offset, truncated for a file shorter than its
///         header, limit_exceeded for a file, count or name total over its
///         bound, unsupported_version for a non-zero TA sound count
///         or a Kingdoms version above 6, malformed
///         for sections out of order or Kingdoms code that starts in the
///         string-table words, or out_of_range for a section, entry point,
///         name or string outside the file, its section or the name pool
[[nodiscard]] base::bytes::Decoded<CobProgram>
parse_cob(std::span<const uint8_t> bytes, const ParseLimits& limits = {});

/// Writes the assembly listing of a parsed script.
///
/// One header names the version, the static-variable count, each string and
/// each piece. Each script then lists every instruction from its entry word
/// to the next entry, or to the end of the code when no later entry exists.
/// An instruction the machine does not run is named from its dispatch word.
/// A jump names its destination in the code, and a jump back to an earlier
/// instruction is marked as a loop.
///
/// @param program parsed COB; a script entry past the code lists no instructions
/// @return the listing, with a blank line after the header and after each script
[[nodiscard]] std::string assembly_listing(const CobProgram& program);

} // namespace oa::formats::cob
