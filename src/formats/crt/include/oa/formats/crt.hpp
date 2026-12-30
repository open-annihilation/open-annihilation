// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms scenario files. A file opens with the IEEE-754 value 1.0, then a
// signed count of name records. Zero or less reads no name table. A positive
// count is that many records, then a signed unit count. Zero or less reads
// no units. Bytes after the units are player rules and trigger regions when
// that tail fits. A tail that does not fit is left unread.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace oa::formats::crt {

namespace limit {
inline constexpr std::size_t input_bytes = 64U * 1024U * 1024U;
inline constexpr std::size_t names = 65536;
inline constexpr std::size_t units = 65536;
inline constexpr std::size_t players = 256;
inline constexpr std::size_t rules = 65536;
inline constexpr std::size_t clauses = 65536;
inline constexpr std::size_t triggers = 65536;
} // namespace limit

namespace layout {
inline constexpr uint32_t signature = 0x3f800000U;
inline constexpr std::size_t name_text_bytes = 0x100;
inline constexpr std::size_t name_words = 4;
inline constexpr std::size_t name_record_bytes = name_text_bytes + name_words * sizeof(uint32_t);
inline constexpr std::size_t unit_name_bytes = 256;
inline constexpr std::size_t unit_fields = 14;
inline constexpr std::size_t unit_record_bytes =
    unit_name_bytes * 2 + unit_fields * sizeof(uint32_t);
inline constexpr std::size_t unit_cell_x = unit_name_bytes * 2;
inline constexpr std::size_t unit_cell_z = unit_cell_x + 8;
inline constexpr std::size_t argument_slots = 5;
inline constexpr std::size_t argument_bytes = 64;
inline constexpr std::size_t clause_bytes = sizeof(uint32_t) + argument_slots * argument_bytes;
inline constexpr std::size_t trigger_bytes = unit_name_bytes + 4 * sizeof(uint32_t);
} // namespace layout

static_assert(layout::name_record_bytes == 0x110);
static_assert(layout::unit_record_bytes == 0x238);

// A name record: a 256-byte text and four following words.
struct NameRecord {
    std::string name;
    std::array<uint32_t, layout::name_words> words{};
};

// A placed unit. type_name and instance_name are the two 256-byte texts.
// cell_x and cell_z are the signed cells at offsets 512 and 520. fields keeps
// the fourteen words that begin at offset 512, including those cells.
struct Unit {
    std::string type_name;
    std::string instance_name;
    int16_t cell_x{};
    int16_t cell_z{};
    std::array<uint32_t, layout::unit_fields> fields{};
};

// One condition or action: an opcode and five 64-byte argument slots.
struct Clause {
    uint32_t opcode{};
    std::array<std::array<uint8_t, layout::argument_bytes>, layout::argument_slots> arguments{};
};

struct Rule {
    std::vector<Clause> conditions;
    std::vector<Clause> actions;
};

struct Player {
    std::vector<Rule> rules;
};

struct Trigger {
    std::string name;
    uint32_t left{};
    uint32_t top{};
    uint32_t right{};
    uint32_t bottom{};
};

struct Scenario {
    // The word after the signature, stored as read. A positive value is the
    // number of name records. Zero or negative reads no name table.
    uint32_t leading_count{};
    std::vector<NameRecord> names;
    std::vector<Unit> units;
    /// Rules of every player first, then of each player alone.
    std::vector<Player> players;
    std::vector<Trigger> triggers;
    bool rules_unread{}; ///< bytes follow the units, and they are not whole rules and triggers
};

enum class ErrorCode {
    none,
    input_limit,
    truncated,
    bad_signature,
    count_limit,
};

struct Error {
    ErrorCode code{};
    std::size_t offset{};
    std::string message;
};

struct ParseResult {
    std::optional<Scenario> scenario;
    std::optional<Error> error;

    /// Returns whether a scenario was parsed.
    [[nodiscard]] bool ok() const noexcept { return scenario.has_value(); }
};

/// Parses a Kingdoms scenario file.
///
/// The opening word must be the IEEE-754 encoding of 1.0. The next word is a
/// signed name-record count: a positive count reads that many records, and
/// zero or less reads none. The unit count is signed the same way. Units are
/// 0x238 bytes each. Bytes after the units are player rules and trigger
/// regions when that tail fits. A rule is a count of conditions, the
/// conditions, a count of actions and the actions. A tail that does not fit is
/// left unread, which the scenario says, and does not fail the parse. A file
/// that ends on the unit list has neither rules nor triggers.
///
/// @param bytes the whole file
/// @return the scenario, or the first error and its offset
[[nodiscard]] ParseResult parse(std::span<const uint8_t> bytes);

} // namespace oa::formats::crt
