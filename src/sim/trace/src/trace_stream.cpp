// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/trace/stream.hpp"

#include <bit>

namespace oa::sim::trace {
namespace {

constexpr uint32_t fold_prime = 0x01000193u;
constexpr uint32_t fold_rotation = 13;

void put_word(uint8_t* out, uint32_t value) noexcept {
    out[0] = static_cast<uint8_t>(value);
    out[1] = static_cast<uint8_t>(value >> 8);
    out[2] = static_cast<uint8_t>(value >> 16);
    out[3] = static_cast<uint8_t>(value >> 24);
}

} // namespace

uint32_t tick_fold(uint32_t state, uint32_t value) noexcept {
    return std::rotl((state ^ value) * fold_prime, fold_rotation);
}

void encode_header(uint8_t (&out)[header_size], uint32_t seed) noexcept {
    put_word(out, stream_magic);
    put_word(out + 4, stream_version);
    put_word(out + 8, static_cast<uint32_t>(record_size));
    put_word(out + 12, seed);
}

void encode_tick_record(uint8_t (&out)[record_size], const TickRecord& record) noexcept {
    put_word(out, static_cast<uint32_t>(RecordKind::tick));
    put_word(out + 4, record.tick);
    put_word(out + 8, record.live_units);
    put_word(out + 12, record.unit_fold);
    put_word(out + 16, record.economy_fold);
    put_word(out + 20, record.random);
}

void encode_section_record(
    uint8_t (&out)[record_size], uint32_t tick, Section section, const SectionDigest& digest
) noexcept {
    put_word(out, static_cast<uint32_t>(RecordKind::section));
    put_word(out + 4, tick);
    put_word(out + 8, static_cast<uint32_t>(section));
    put_word(out + 12, static_cast<uint32_t>(digest.value));
    put_word(out + 16, static_cast<uint32_t>(digest.value >> 32));
    put_word(out + 20, digest.items);
}

} // namespace oa::sim::trace
