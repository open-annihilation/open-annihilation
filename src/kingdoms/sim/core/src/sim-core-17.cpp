// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carving, measuring, rebuilding, and forgetting blocks in one circular buffer.

#include "oa/kingdoms/sim/core/cache.hpp"

#include "oa/kingdoms/sim/core.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::sim::core::cache {
namespace {

/// The 32 bits of a signed value.
[[nodiscard]] uint32_t bits(int32_t value) noexcept {
    return static_cast<uint32_t>(value);
}

/// The signed value of 32 bits.
[[nodiscard]] int32_t signed_of(uint32_t value) noexcept {
    return static_cast<int32_t>(value);
}

/// The block's prefix `offset` bytes from the base.
[[nodiscard]] CacheBlock read_block(const ObjectCache& cache, int32_t offset) noexcept {
    CacheBlock block{};
    std::memcpy(&block, cache.base + offset, sizeof block);
    return block;
}

/// Writes the owner word of the block `offset` bytes from the base.
void write_owner(ObjectCache& cache, int32_t offset, oa_ref32 owner) noexcept {
    std::memcpy(cache.base + offset, &owner, sizeof owner);
}

/// Writes the length of the block `offset` bytes from the base.
void write_bytes(ObjectCache& cache, int32_t offset, int32_t bytes) noexcept {
    std::memcpy(cache.base + offset + sizeof(oa_ref32), &bytes, sizeof bytes);
}

/// Forgets the owner when its slot still holds this block's usable bytes.
void drop_live_owner(ObjectCache& cache, int32_t offset) noexcept {
    const oa_ref32 owner = read_block(cache, offset).owner;
    if (owner == 0)
        return;
    if (cache.resolve_slot == nullptr)
        oa::kingdoms::sim::core::not_implemented("object cache slot");
    oa_ref32* const slot = cache.resolve_slot(cache.context, owner);
    if (slot == nullptr)
        oa::kingdoms::sim::core::not_implemented("object cache slot");
    if (*slot == bits(offset) + bits(cache_block_header))
        *slot = 0;
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return cache_not_implemented;
}

int32_t sim_cache_block_size(const ObjectCache& cache, oa_ref32 user) noexcept {
    if (user == 0)
        return 0;
    int32_t bytes = 0;
    std::memcpy(&bytes, cache.base + (static_cast<int32_t>(user) - 4), sizeof bytes);
    return bytes;
}

int32_t sim_carve_cache_block(
    ObjectCache& cache, oa_ref32& slot, oa_ref32 slot_name, int32_t bytes
) noexcept {
    if (bytes <= 0) {
        slot = 0;
        return 0;
    }
    const int32_t need = signed_of(bits(bytes) + bits(cache_block_header));
    if (sim_cache_block_size(cache, slot) >= need)
        return 1;
    if (need > cache.capacity) {
        slot = 0;
        return 0;
    }

    int32_t start = cache.cursor;
    if (static_cast<int64_t>(cache.cursor) + need > cache.capacity) {
        std::fputs("*** Cache Wrap ***\n", stderr);
        std::fflush(stderr);
        int32_t walk = cache.cursor;
        while (walk < cache.capacity) {
            drop_live_owner(cache, walk);
            walk = signed_of(bits(walk) + bits(read_block(cache, walk).bytes));
        }
        start = 0;
    }

    int32_t accumulated = 0;
    if (need > 0) {
        int32_t walk = start;
        do {
            accumulated = signed_of(bits(accumulated) + bits(read_block(cache, walk).bytes));
            drop_live_owner(cache, walk);
            walk = signed_of(bits(walk) + bits(read_block(cache, walk).bytes));
        } while (accumulated < need);
    }

    const uint32_t leftover = bits(accumulated) - bits(need);
    int32_t taken = 0;
    if (leftover <= bits(cache_block_header)) {
        taken = accumulated;
        cache.cursor = signed_of(bits(start) + bits(accumulated));
        if (cache.cursor >= cache.capacity)
            cache.cursor = 0;
    } else {
        cache.cursor = signed_of(bits(start) + bits(need));
        write_owner(cache, cache.cursor, 0);
        write_bytes(cache, cache.cursor, static_cast<int32_t>(leftover));
        taken = need;
    }

    write_owner(cache, start, slot_name);
    write_bytes(cache, start, taken);
    slot = bits(start) + bits(cache_block_header);
    return 1;
}

void sim_rebuild_object_cache(ObjectCache& cache) noexcept {
    if (cache.capacity != 0) {
        const int32_t request = signed_of(bits(cache.capacity) - bits(cache_block_header));
        sim_carve_cache_block(cache, cache.held, cache.held_name, request);
    }
    cache.held = 0;
}

void sim_clear_cache_user(ObjectCache& cache, oa_ref32 slot_name) noexcept {
    if (cache.capacity <= 0)
        return;
    int32_t walk = 0;
    int32_t walked = 0;
    do {
        const int32_t span = read_block(cache, walk).bytes;
        walked = signed_of(bits(walked) + bits(span));
        if (read_block(cache, walk).owner == slot_name)
            write_owner(cache, walk, 0);
        walk = signed_of(bits(walk) + bits(span));
    } while (walked < cache.capacity);
}

} // namespace oa::kingdoms::sim::core::cache
