// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Little-endian tick and section records shared by both games.
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::sim::trace {

// Stream layout: a header of four little-endian words (magic, version,
// record size, seed), then records of six words whose first names the kind.
inline constexpr uint32_t stream_magic = 0x3154414fu; // "OAT1" in file order
inline constexpr uint32_t stream_version = 1;
inline constexpr size_t header_size = 16;
inline constexpr size_t record_size = 24;

enum class RecordKind : uint32_t {
    tick = 1,       // tick, live units, unit fold, economy fold, generator
    section = 0x10, // tick, section, digest low word, digest high word, items
};

// Section 0 is the total over the tick and the other sections.
enum class Section : uint32_t {
    total,
    units,
    weapons,
    orders,
    projectiles,
    players,
    random,
    count
};
inline constexpr size_t section_count = static_cast<size_t>(Section::count);

// Sampled after the tick advances and before the unit sweep.
struct TickRecord {
    uint32_t tick{};
    uint32_t live_units{};
    uint32_t unit_fold{};
    uint32_t economy_fold{}; // player fold
    uint32_t random{};       // core generator state
};

struct SectionDigest {
    uint64_t value{};
    uint32_t items{}; // units, projectiles or players folded
};

/// Folds one word into the tick record's unit or economy fold.
///
/// @param state fold so far
/// @param value word to fold
/// @return (state xor value) times the 32-bit FNV prime, rotated left by 13
uint32_t tick_fold(uint32_t state, uint32_t value) noexcept;

/// Encodes the stream header: magic, version, record size and seed.
///
/// @param[out] out receives four little-endian words
/// @param seed seed recorded in the header
void encode_header(uint8_t (&out)[header_size], uint32_t seed) noexcept;
/// Encodes a tick record.
///
/// @param[out] out receives six little-endian words
/// @param record tick record words
void encode_tick_record(uint8_t (&out)[record_size], const TickRecord& record) noexcept;
/// Encodes one section digest as a section record.
///
/// @param[out] out receives six little-endian words
/// @param tick tick of the digest
/// @param section section
/// @param digest digest value and item count
void encode_section_record(
    uint8_t (&out)[record_size], uint32_t tick, Section section, const SectionDigest& digest
) noexcept;

} // namespace oa::sim::trace
