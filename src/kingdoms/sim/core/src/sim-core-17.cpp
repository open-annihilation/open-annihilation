// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carving, measuring, rebuilding, and forgetting blocks in one circular buffer.

#include "oa/kingdoms/sim/core/cache.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::kingdoms::sim::core::cache {
namespace {

/// Signed add that wraps as a 32-bit sum.
[[nodiscard]] int32_t wrapping_add(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) + static_cast<uint32_t>(right));
}

/// The block's prefix at `raw`.
[[nodiscard]] CacheBlock* header_at(uint8_t* raw) noexcept {
    return reinterpret_cast<CacheBlock*>(raw);
}

/// Forgets the owner when it still points at this block's usable bytes.
void drop_live_owner(uint8_t* raw) noexcept {
    CacheBlock* header = header_at(raw);
    void** owner = header->owner;
    if (owner != nullptr && *owner == raw + cache_block_header)
        *owner = nullptr;
}

/// One byte past the buffer, from the base and the capacity as they stand now.
[[nodiscard]] uint8_t* buffer_end(const ObjectCache& cache) noexcept {
    return reinterpret_cast<uint8_t*>(cache.base) + cache.capacity;
}

} // namespace

std::span<const std::string_view> not_implemented_routines() noexcept {
    return cache_not_implemented;
}

int32_t sim_cache_block_size(const void* user) noexcept {
    if (user == nullptr)
        return 0;
    int32_t bytes = 0;
    std::memcpy(&bytes, static_cast<const uint8_t*>(user) - sizeof bytes, sizeof bytes);
    return bytes;
}

int32_t sim_carve_cache_block(ObjectCache& cache, void*& slot, int32_t bytes) noexcept {
    if (bytes <= 0) {
        slot = nullptr;
        return 0;
    }
    const int32_t need = wrapping_add(bytes, cache_block_header);
    if (sim_cache_block_size(slot) >= need)
        return 1;
    if (need > cache.capacity) {
        slot = nullptr;
        return 0;
    }

    uint8_t* const base = reinterpret_cast<uint8_t*>(cache.base);
    uint8_t* const cursor = reinterpret_cast<uint8_t*>(cache.cursor);
    const bool wrap = reinterpret_cast<uintptr_t>(cursor) + static_cast<uintptr_t>(need) >
                      reinterpret_cast<uintptr_t>(base) + static_cast<uintptr_t>(cache.capacity);
    uint8_t* start = cursor;
    if (wrap) {
        std::fputs("*** Cache Wrap ***\n", stderr);
        std::fflush(stderr);
        uint8_t* walk = cursor;
        while (walk < buffer_end(cache)) {
            const int32_t span = header_at(walk)->bytes;
            drop_live_owner(walk);
            walk += span;
        }
        start = base;
    }

    int32_t accumulated = 0;
    if (need > 0) {
        uint8_t* walk = start;
        do {
            const int32_t span = header_at(walk)->bytes;
            accumulated = wrapping_add(accumulated, span);
            drop_live_owner(walk);
            walk += span;
        } while (accumulated < need);
    }

    const uint32_t leftover = static_cast<uint32_t>(accumulated) - static_cast<uint32_t>(need);
    uint8_t* new_cursor = nullptr;
    int32_t taken = 0;
    if (leftover <= static_cast<uint32_t>(cache_block_header)) {
        taken = accumulated;
        new_cursor = start + accumulated;
        if (new_cursor >= buffer_end(cache))
            new_cursor = base;
    } else {
        new_cursor = start + need;
        CacheBlock* remainder = header_at(new_cursor);
        remainder->owner = nullptr;
        remainder->bytes = static_cast<int32_t>(leftover);
        taken = need;
    }

    cache.cursor = reinterpret_cast<CacheBlock*>(new_cursor);
    CacheBlock* carved = header_at(start);
    carved->owner = &slot;
    carved->bytes = taken;
    slot = start + cache_block_header;
    return 1;
}

void sim_rebuild_object_cache(ObjectCache& cache) noexcept {
    if (cache.capacity != 0) {
        const int32_t request = static_cast<int32_t>(
            static_cast<uint32_t>(cache.capacity) - static_cast<uint32_t>(cache_block_header)
        );
        sim_carve_cache_block(cache, cache.held, request);
    }
    cache.held = nullptr;
}

void sim_clear_cache_user(ObjectCache& cache, void*& slot) noexcept {
    if (cache.capacity <= 0)
        return;
    uint8_t* walk = reinterpret_cast<uint8_t*>(cache.base);
    int32_t walked = 0;
    do {
        const int32_t span = header_at(walk)->bytes;
        walked = wrapping_add(walked, span);
        if (header_at(walk)->owner == &slot)
            header_at(walk)->owner = nullptr;
        walk += span;
    } while (walked < cache.capacity);
}

} // namespace oa::kingdoms::sim::core::cache
