// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Folds a Kingdoms match into one digest. The running match calls this when
// it writes the shared brain-match report.
#include "oa/kingdoms/sim/brains.hpp"

namespace oa::kingdoms::sim::brains {
namespace {

constexpr uint64_t kOffset = 14695981039346656037ULL;
constexpr uint64_t kPrime = 1099511628211ULL;

uint64_t mix_byte(uint64_t hash, unsigned char byte) {
    hash ^= byte;
    hash *= kPrime;
    return hash;
}

uint64_t mix_bytes(uint64_t hash, const void* data, int size) {
    const auto* bytes = static_cast<const unsigned char*>(data);
    for (int index = 0; index < size; ++index)
        hash = mix_byte(hash, bytes[index]);
    return hash;
}

uint64_t mix_u32(uint64_t hash, uint32_t value) {
    return mix_bytes(hash, &value, static_cast<int>(sizeof value));
}

uint64_t mix_u64(uint64_t hash, uint64_t value) {
    return mix_bytes(hash, &value, static_cast<int>(sizeof value));
}

} // namespace

uint64_t world_digest(const DigestUnit* units, int count, uint64_t tick) {
    uint64_t hash = kOffset;
    hash = mix_u64(hash, tick);
    const int unit_count = units == nullptr || count < 0 ? 0 : count;
    hash = mix_u32(hash, static_cast<uint32_t>(unit_count));
    for (int index = 0; index < unit_count; ++index) {
        const DigestUnit& unit = units[index];
        hash = mix_u32(hash, static_cast<uint32_t>(unit.slot));
        hash = mix_u32(hash, static_cast<uint32_t>(unit.x));
        hash = mix_u32(hash, static_cast<uint32_t>(unit.y));
        hash = mix_u32(hash, static_cast<uint32_t>(unit.z));
        hash = mix_u32(hash, static_cast<uint32_t>(unit.health));
        hash = mix_u32(hash, unit.mana_bits);
        hash = mix_u32(hash, unit.flags);
    }
    return hash;
}

} // namespace oa::kingdoms::sim::brains
