// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carving, measuring, rebuilding, and forgetting blocks. Every expected value
// is a literal: the lengths, distances, return values and cursors are the
// ones the game leaves for the same buffer and request.

#include "oa/kingdoms/sim/core/cache.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::core::cache::CacheBlock;
using oa::kingdoms::sim::core::cache::ObjectCache;
using oa::kingdoms::sim::core::cache::cache_block_header;
using oa::kingdoms::sim::core::cache::sim_cache_block_size;
using oa::kingdoms::sim::core::cache::sim_carve_cache_block;
using oa::kingdoms::sim::core::cache::sim_clear_cache_user;
using oa::kingdoms::sim::core::cache::sim_rebuild_object_cache;

/// Owner word of the held slot. Owner words 1 to 8 name `slots[0]` to `slots[7]`.
constexpr oa_ref32 held_owner = 9;

/// Owner words of the recorded cases carry this in their upper three bytes, so that a
/// write of zeros over one is seen. The resolver looks only at the low byte.
constexpr oa_ref32 name_base = 0x41424300u;

/// A buffer, its cache, and the slots its blocks name.
struct Store {
    static constexpr int32_t k_room = 512;
    alignas(16) uint8_t raw[k_room]{};
    uint8_t before[k_room]{};
    oa_ref32 slots[8]{};
    ObjectCache cache{};

    Store() = default;
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;

    static oa_ref32* resolve(void* context, oa_ref32 owner) noexcept {
        Store* store = static_cast<Store*>(context);
        const oa_ref32 index = owner & 0xffu;
        if (index == held_owner)
            return &store->cache.held;
        return &store->slots[index - 1];
    }

    void fill(int32_t capacity, int32_t cursor) {
        std::memset(raw, 0xa5, sizeof raw);
        cache.capacity = capacity;
        cache.base = raw;
        cache.cursor = cursor;
        cache.held = 0;
        cache.held_name = held_owner;
        cache.context = this;
        cache.resolve_slot = resolve;
    }

    void block(int32_t offset, oa_ref32 owner, int32_t bytes) {
        std::memcpy(raw + offset, &owner, sizeof owner);
        std::memcpy(raw + offset + 4, &bytes, sizeof bytes);
    }

    /// Remembers the buffer so `unchanged` can tell nothing was written.
    void remember() { std::memcpy(before, raw, sizeof raw); }

    [[nodiscard]] bool unchanged() const { return std::memcmp(before, raw, sizeof raw) == 0; }

    [[nodiscard]] int32_t length_at(int32_t offset) const {
        int32_t word = 0;
        std::memcpy(&word, raw + offset + 4, sizeof word);
        return word;
    }

    [[nodiscard]] oa_ref32 owner_at(int32_t offset) const {
        oa_ref32 word = 0;
        std::memcpy(&word, raw + offset, sizeof word);
        return word;
    }
};

void check_layout() {
    OA_CHECK(sizeof(CacheBlock) == 8);
    OA_CHECK(offsetof(CacheBlock, owner) == 0);
    OA_CHECK(offsetof(CacheBlock, bytes) == 4);
    OA_CHECK(cache_block_header == 8);
}

void check_block_size() {
    alignas(8) uint8_t mem[32]{};
    ObjectCache cache{};
    cache.capacity = 32;
    cache.base = mem;
    OA_CHECK(sim_cache_block_size(cache, 0) == 0);
    const int32_t before = 0x11111111;
    const int32_t mark = 0x22222222;
    std::memcpy(mem + 8, &before, sizeof before);
    std::memcpy(mem + 16, &mark, sizeof mark);
    const int32_t lengths[] = {32, 0, -1, 0x00012345, INT32_MIN};
    const int32_t wanted[] = {32, 0, -1, 74565, -2147483648};
    for (int index = 0; index < 5; ++index) {
        std::memcpy(mem + 12, &lengths[index], sizeof(int32_t));
        OA_CHECK(sim_cache_block_size(cache, 16) == wanted[index]);
    }
}

void check_non_positive_request() {
    Store store;
    store.fill(64, 0);
    store.block(0, 0, 64);
    store.remember();
    store.slots[0] = 1;
    OA_CHECK(sim_carve_cache_block(store.cache, store.slots[0], 1, 0) == 0);
    OA_CHECK(store.slots[0] == 0);
    OA_CHECK(store.unchanged());
    OA_CHECK(store.cache.cursor == 0);
    store.slots[0] = 1;
    OA_CHECK(sim_carve_cache_block(store.cache, store.slots[0], 1, -5) == 0);
    OA_CHECK(store.slots[0] == 0);
    OA_CHECK(store.unchanged());
    OA_CHECK(store.cache.cursor == 0);
}

void check_one_usable_byte() {
    Store store;
    store.fill(64, 0);
    store.block(0, 0, 64);
    OA_CHECK(sim_carve_cache_block(store.cache, store.slots[0], 1, 1) == 1);
    OA_CHECK(store.slots[0] == 8);
    OA_CHECK(store.owner_at(0) == 1);
    OA_CHECK(store.length_at(0) == 9);
    OA_CHECK(sim_cache_block_size(store.cache, store.slots[0]) == 9);
    OA_CHECK(store.owner_at(9) == 0);
    OA_CHECK(store.length_at(9) == 55);
    OA_CHECK(store.cache.cursor == 9);
}

void check_existing_block() {
    Store kept;
    kept.fill(64, 32);
    kept.block(0, 0, 16);
    kept.block(32, 0, 32);
    kept.slots[0] = 8;
    kept.remember();
    OA_CHECK(sim_carve_cache_block(kept.cache, kept.slots[0], 1, 8) == 1);
    OA_CHECK(kept.slots[0] == 8);
    OA_CHECK(kept.unchanged());
    OA_CHECK(kept.cache.cursor == 32);

    Store again;
    again.fill(64, 0);
    again.block(0, 0, 15);
    again.block(15, 0, 49);
    again.slots[0] = 8;
    OA_CHECK(sim_carve_cache_block(again.cache, again.slots[0], 1, 8) == 1);
    OA_CHECK(again.slots[0] == 8);
    OA_CHECK(again.length_at(0) == 16);
    OA_CHECK(again.owner_at(16) == 0);
    OA_CHECK(again.length_at(16) == 48);
    OA_CHECK(again.cache.cursor == 16);
}

void check_request_against_capacity() {
    Store exact;
    exact.fill(64, 0);
    exact.block(0, 0, 64);
    exact.block(64, 0, 64);
    OA_CHECK(sim_carve_cache_block(exact.cache, exact.slots[0], 1, 56) == 1);
    OA_CHECK(exact.slots[0] == 8);
    OA_CHECK(exact.length_at(0) == 64);
    OA_CHECK(exact.cache.cursor == 0);

    Store over;
    over.fill(64, 0);
    over.block(0, 0, 64);
    over.block(64, 0, 64);
    over.remember();
    OA_CHECK(sim_carve_cache_block(over.cache, over.slots[0], 1, 57) == 0);
    OA_CHECK(over.slots[0] == 0);
    OA_CHECK(over.unchanged());

    // A slot holding a block of length 16 loses it when the request is too large.
    Store holder;
    holder.fill(64, 0);
    holder.block(0, 1, 16);
    holder.slots[0] = 8;
    holder.remember();
    OA_CHECK(sim_carve_cache_block(holder.cache, holder.slots[0], 1, 57) == 0);
    OA_CHECK(holder.slots[0] == 0);
    OA_CHECK(holder.unchanged());

    // A block already long enough is kept before the capacity is looked at.
    Store huge;
    huge.fill(64, 0);
    huge.block(0, 0, 200);
    huge.slots[0] = 8;
    huge.remember();
    OA_CHECK(sim_carve_cache_block(huge.cache, huge.slots[0], 1, 100) == 1);
    OA_CHECK(huge.slots[0] == 8);
    OA_CHECK(huge.unchanged());
    OA_CHECK(huge.cache.cursor == 0);
}

void check_remainder_width() {
    Store absorb;
    absorb.fill(64, 0);
    absorb.block(0, 0, 64);
    OA_CHECK(sim_carve_cache_block(absorb.cache, absorb.slots[0], 1, 48) == 1);
    OA_CHECK(absorb.length_at(0) == 64);
    const uint8_t untouched[8] = {0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5, 0xa5};
    OA_CHECK(std::memcmp(absorb.raw + 56, untouched, sizeof untouched) == 0);
    OA_CHECK(absorb.cache.cursor == 0);
    OA_CHECK(absorb.slots[0] == 8);

    Store split;
    split.fill(64, 0);
    split.block(0, 0, 64);
    OA_CHECK(sim_carve_cache_block(split.cache, split.slots[0], 1, 47) == 1);
    OA_CHECK(split.length_at(0) == 55);
    OA_CHECK(split.owner_at(55) == 0);
    OA_CHECK(split.length_at(55) == 9);
    OA_CHECK(split.cache.cursor == 55);
    OA_CHECK(split.slots[0] == 8);
}

void check_cursor_at_the_end() {
    Store exact;
    exact.fill(48, 0);
    exact.block(0, 0, 48);
    OA_CHECK(sim_carve_cache_block(exact.cache, exact.slots[0], 1, 40) == 1);
    OA_CHECK(exact.cache.cursor == 0);
    OA_CHECK(exact.length_at(0) == 48);

    Store before;
    before.fill(48, 0);
    before.block(0, 0, 47);
    OA_CHECK(sim_carve_cache_block(before.cache, before.slots[0], 1, 39) == 1);
    OA_CHECK(before.cache.cursor == 47);
    OA_CHECK(before.length_at(0) == 47);
}

void check_consume_stops_on_the_request() {
    Store exact;
    exact.fill(128, 0);
    exact.block(0, 0, 32);
    exact.block(32, 2, 16);
    exact.slots[1] = 40;
    OA_CHECK(sim_carve_cache_block(exact.cache, exact.slots[0], 1, 24) == 1);
    OA_CHECK(exact.slots[1] == 40);
    OA_CHECK(exact.slots[0] == 8);
    OA_CHECK(exact.length_at(0) == 32);
    OA_CHECK(exact.cache.cursor == 32);

    Store short_block;
    short_block.fill(128, 0);
    short_block.block(0, 2, 31);
    short_block.block(31, 3, 48);
    short_block.slots[1] = 8;
    short_block.slots[2] = 39;
    OA_CHECK(sim_carve_cache_block(short_block.cache, short_block.slots[0], 1, 24) == 1);
    OA_CHECK(short_block.slots[0] == 8);
    OA_CHECK(short_block.slots[1] == 0);
    OA_CHECK(short_block.slots[2] == 0);
    OA_CHECK(short_block.length_at(0) == 32);
    OA_CHECK(short_block.owner_at(32) == 0);
    OA_CHECK(short_block.length_at(32) == 47);
    OA_CHECK(short_block.cache.cursor == 32);
}

void carve_up_to_the_end() {
    Store edge;
    edge.fill(64, 32);
    edge.block(0, 0, 64);
    edge.block(32, 0, 32);
    OA_CHECK(sim_carve_cache_block(edge.cache, edge.slots[0], 1, 24) == 1);
    OA_CHECK(edge.slots[0] == 40);
    OA_CHECK(edge.length_at(32) == 32);
    OA_CHECK(edge.cache.cursor == 0);
}

void carve_one_past_the_end() {
    Store wrapped;
    wrapped.fill(64, 32);
    wrapped.block(0, 0, 32);
    wrapped.block(32, 2, 32);
    wrapped.block(64, 3, 32);
    wrapped.slots[1] = 40;
    wrapped.slots[2] = 72;
    OA_CHECK(sim_carve_cache_block(wrapped.cache, wrapped.slots[0], 1, 25) == 1);
    OA_CHECK(wrapped.slots[0] == 8);
    OA_CHECK(wrapped.slots[1] == 0);
    OA_CHECK(wrapped.slots[2] == 72);
    OA_CHECK(wrapped.length_at(0) == 33);
    OA_CHECK(wrapped.owner_at(33) == 0);
    OA_CHECK(wrapped.length_at(33) == 31);
    OA_CHECK(wrapped.cache.cursor == 33);
}

void carve_from_the_last_byte() {
    Store tail;
    tail.fill(64, 63);
    tail.block(0, 0, 64);
    tail.block(63, 2, 16);
    tail.slots[1] = 71;
    OA_CHECK(sim_carve_cache_block(tail.cache, tail.slots[0], 1, 1) == 1);
    OA_CHECK(tail.slots[1] == 0);
    OA_CHECK(tail.slots[0] == 8);
    OA_CHECK(tail.length_at(0) == 9);
    OA_CHECK(tail.owner_at(9) == 0);
    OA_CHECK(tail.length_at(9) == 55);
    OA_CHECK(tail.cache.cursor == 9);
}

void check_clear() {
    Store idle;
    idle.fill(0, 0);
    idle.block(0, 1, 16);
    idle.slots[0] = 0x11;
    idle.remember();
    sim_clear_cache_user(idle.cache, 1);
    OA_CHECK(idle.unchanged());
    OA_CHECK(idle.slots[0] == 0x11);

    Store negative;
    negative.fill(-1, 0);
    negative.block(0, 1, 16);
    negative.remember();
    sim_clear_cache_user(negative.cache, 1);
    OA_CHECK(negative.unchanged());

    Store one;
    one.fill(1, 0);
    one.block(0, 1, 16);
    one.slots[0] = 0x11;
    sim_clear_cache_user(one.cache, 1);
    OA_CHECK(one.owner_at(0) == 0);
    OA_CHECK(one.length_at(0) == 16);
    OA_CHECK(one.slots[0] == 0x11);

    Store exact;
    exact.fill(32, 0);
    exact.block(0, 1, 16);
    exact.block(16, 1, 16);
    exact.block(32, 1, 16);
    exact.slots[0] = 0x11;
    sim_clear_cache_user(exact.cache, 1);
    OA_CHECK(exact.owner_at(0) == 0);
    OA_CHECK(exact.owner_at(16) == 0);
    OA_CHECK(exact.owner_at(32) == 1);
    OA_CHECK(exact.slots[0] == 0x11);

    Store short_capacity;
    short_capacity.fill(32, 0);
    short_capacity.block(0, 1, 31);
    short_capacity.block(31, 1, 32);
    short_capacity.block(63, 1, 16);
    sim_clear_cache_user(short_capacity.cache, 1);
    OA_CHECK(short_capacity.owner_at(0) == 0);
    OA_CHECK(short_capacity.owner_at(31) == 0);
    OA_CHECK(short_capacity.owner_at(63) == 1);

    Store other;
    other.fill(32, 0);
    other.block(0, 2, 16);
    other.block(16, 1, 16);
    sim_clear_cache_user(other.cache, 1);
    OA_CHECK(other.owner_at(0) == 2);
    OA_CHECK(other.owner_at(16) == 0);
}

void check_rebuild() {
    Store empty;
    empty.fill(0, 0);
    empty.block(0, 0, 16);
    empty.cache.held = 0x444;
    empty.remember();
    sim_rebuild_object_cache(empty.cache);
    OA_CHECK(empty.cache.held == 0);
    OA_CHECK(empty.unchanged());

    Store prefix;
    prefix.fill(8, 0);
    prefix.block(0, 1, 8);
    prefix.slots[0] = 8;
    prefix.cache.held = 0x444;
    prefix.remember();
    sim_rebuild_object_cache(prefix.cache);
    OA_CHECK(prefix.cache.held == 0);
    OA_CHECK(prefix.slots[0] == 8);
    OA_CHECK(prefix.unchanged());

    Store full;
    full.fill(9, 0);
    full.block(0, 0, 9);
    sim_rebuild_object_cache(full.cache);
    OA_CHECK(full.cache.held == 0);
    OA_CHECK(full.owner_at(0) == held_owner);
    OA_CHECK(full.length_at(0) == 9);
    OA_CHECK(full.cache.cursor == 0);

    Store covered;
    covered.fill(128, 0);
    covered.block(0, 0, 128);
    covered.cache.held = 8;
    covered.remember();
    sim_rebuild_object_cache(covered.cache);
    OA_CHECK(covered.cache.held == 0);
    OA_CHECK(covered.unchanged());
    OA_CHECK(covered.cache.cursor == 0);
}

void rebuild_over_live_blocks() {
    Store wrapped;
    wrapped.fill(128, 64);
    wrapped.block(0, 1, 64);
    wrapped.block(64, 2, 64);
    wrapped.slots[0] = 8;
    wrapped.slots[1] = 72;
    sim_rebuild_object_cache(wrapped.cache);
    OA_CHECK(wrapped.slots[0] == 0);
    OA_CHECK(wrapped.slots[1] == 0);
    OA_CHECK(wrapped.owner_at(0) == held_owner);
    OA_CHECK(wrapped.length_at(0) == 128);
    OA_CHECK(wrapped.cache.cursor == 0);
    OA_CHECK(wrapped.cache.held == 0);
}

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/core/tests/cases/cache_test.txt"
};

enum CarveCacheBlockBuffer : int8_t {
    carve_cache_block_object_cache,
    carve_cache_block_ring,
    carve_cache_block_slots
};

struct CarveCacheBlockCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref slot{};
    int32_t bytes{};
    int32_t object_cache_capacity{};
    oa::test::Ref object_cache_base{};
    oa::test::Ref object_cache_cursor{};
    oa::test::Ref object_cache_held{};
    oa::test::Ref ring_owner_0{};
    int32_t ring_len_0{};
    oa::test::Ref ring_owner_9{};
    int32_t ring_len_9{};
    oa::test::Ref ring_owner_15{};
    int32_t ring_len_15{};
    oa::test::Ref ring_owner_16{};
    int32_t ring_len_16{};
    oa::test::Ref ring_owner_31{};
    int32_t ring_len_31{};
    oa::test::Ref ring_owner_32{};
    int32_t ring_len_32{};
    oa::test::Ref ring_owner_47{};
    int32_t ring_len_47{};
    oa::test::Ref ring_owner_55{};
    int32_t ring_len_55{};
    oa::test::Ref ring_owner_63{};
    int32_t ring_len_63{};
    oa::test::Ref ring_owner_64{};
    int32_t ring_len_64{};
    oa::test::Ref ring_owner_72{};
    int32_t ring_len_72{};
    oa::test::Ref slots_slot0{};
    oa::test::Ref slots_slot1{};
    oa::test::Ref slots_slot2{};
    oa::test::Ref slots_slot3{};
    int32_t result{};
    bool sink_written{};
    uint32_t sink_after{};
    /// Index into carve_cache_block_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into carve_cache_block_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum CarveCacheBlockCalled : uint8_t { carve_cache_block_calls_ods };

using CarveCacheBlockCall = oa::test::Call<CarveCacheBlockCalled, 1>;

inline const auto& carve_cache_block_cases =
    reference_file.cases<CarveCacheBlockCase, 18>("carve_cache_block");
inline const auto& carve_cache_block_changes = reference_file.changes<125>("carve_cache_block");
inline const auto& carve_cache_block_calls =
    reference_file.calls<CarveCacheBlockCalled, 1, 2>("carve_cache_block");

enum RebuildObjectCacheBuffer : int8_t {
    rebuild_object_cache_object_cache,
    rebuild_object_cache_ring,
    rebuild_object_cache_slots
};

struct RebuildObjectCacheCase {
    const char* name{};
    oa::test::Ref self{};
    int32_t object_cache_capacity{};
    oa::test::Ref object_cache_base{};
    oa::test::Ref object_cache_cursor{};
    oa::test::Ref object_cache_held{};
    oa::test::Ref ring_owner_0{};
    int32_t ring_len_0{};
    oa::test::Ref ring_owner_9{};
    int32_t ring_len_9{};
    oa::test::Ref ring_owner_15{};
    int32_t ring_len_15{};
    oa::test::Ref ring_owner_16{};
    int32_t ring_len_16{};
    oa::test::Ref ring_owner_31{};
    int32_t ring_len_31{};
    oa::test::Ref ring_owner_32{};
    int32_t ring_len_32{};
    oa::test::Ref ring_owner_47{};
    int32_t ring_len_47{};
    oa::test::Ref ring_owner_55{};
    int32_t ring_len_55{};
    oa::test::Ref ring_owner_63{};
    int32_t ring_len_63{};
    oa::test::Ref ring_owner_64{};
    int32_t ring_len_64{};
    oa::test::Ref ring_owner_72{};
    int32_t ring_len_72{};
    oa::test::Ref slots_slot0{};
    oa::test::Ref slots_slot1{};
    oa::test::Ref slots_slot2{};
    oa::test::Ref slots_slot3{};
    bool sink_written{};
    uint32_t sink_after{};
    /// Index into rebuild_object_cache_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rebuild_object_cache_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RebuildObjectCacheCalled : uint8_t { rebuild_object_cache_calls_ods };

using RebuildObjectCacheCall = oa::test::Call<RebuildObjectCacheCalled, 1>;

inline const auto& rebuild_object_cache_cases =
    reference_file.cases<RebuildObjectCacheCase, 5>("rebuild_object_cache");
inline const auto& rebuild_object_cache_changes =
    reference_file.changes<22>("rebuild_object_cache");
inline const auto& rebuild_object_cache_calls =
    reference_file.calls<RebuildObjectCacheCalled, 1, 1>("rebuild_object_cache");

enum ClearCacheUserBuffer : int8_t {
    clear_cache_user_object_cache,
    clear_cache_user_ring,
    clear_cache_user_slots
};

struct ClearCacheUserCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref slot{};
    int32_t object_cache_capacity{};
    oa::test::Ref object_cache_base{};
    oa::test::Ref object_cache_cursor{};
    oa::test::Ref object_cache_held{};
    oa::test::Ref ring_owner_0{};
    int32_t ring_len_0{};
    oa::test::Ref ring_owner_9{};
    int32_t ring_len_9{};
    oa::test::Ref ring_owner_15{};
    int32_t ring_len_15{};
    oa::test::Ref ring_owner_16{};
    int32_t ring_len_16{};
    oa::test::Ref ring_owner_31{};
    int32_t ring_len_31{};
    oa::test::Ref ring_owner_32{};
    int32_t ring_len_32{};
    oa::test::Ref ring_owner_47{};
    int32_t ring_len_47{};
    oa::test::Ref ring_owner_55{};
    int32_t ring_len_55{};
    oa::test::Ref ring_owner_63{};
    int32_t ring_len_63{};
    oa::test::Ref ring_owner_64{};
    int32_t ring_len_64{};
    oa::test::Ref ring_owner_72{};
    int32_t ring_len_72{};
    oa::test::Ref slots_slot0{};
    oa::test::Ref slots_slot1{};
    oa::test::Ref slots_slot2{};
    oa::test::Ref slots_slot3{};
    bool sink_written{};
    uint32_t sink_after{};
    /// Index into clear_cache_user_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_cache_user_cases =
    reference_file.cases<ClearCacheUserCase, 6>("clear_cache_user");
inline const auto& clear_cache_user_changes = reference_file.changes<12>("clear_cache_user");

// The recorded program kept its three buffers at these addresses, and it kept
// pointers in the owner words and slots. The engine keeps a slot's name in an
// owner word and a distance from the buffer's base in a slot, so a case is
// loaded by turning each address into one of those and its result turned
// back into the program's bytes before it is compared.
constexpr uint32_t program_cache_address = 0x38001000u;
constexpr uint32_t program_ring_address = 0x38001100u;
constexpr uint32_t program_slots_address = 0x38001200u;
constexpr int program_ring_bytes = 192;
constexpr int program_cache_bytes = 16;
constexpr int program_slots_bytes = 16;
constexpr int owner_offsets[] = {0, 9, 15, 16, 31, 32, 47, 55, 63, 64, 72};
constexpr int8_t reference_cache = 0;
constexpr int8_t reference_ring = 1;
constexpr int8_t reference_slots = 2;
constexpr int8_t reference_number = -1;

/// The bytes of the program's three buffers.
struct ProgramImage {
    uint8_t cache[program_cache_bytes]{};
    uint8_t ring[program_ring_bytes]{};
    uint8_t slots[program_slots_bytes]{};
};

void put_word(uint8_t* where, uint32_t value) {
    std::memcpy(where, &value, sizeof value);
}

[[nodiscard]] uint32_t get_word(const uint8_t* where) {
    uint32_t value = 0;
    std::memcpy(&value, where, sizeof value);
    return value;
}

/// The address the program held for a reference.
template <class Reference>
[[nodiscard]] uint32_t program_address(const Reference& reference) {
    const uint32_t offset = static_cast<uint32_t>(reference.offset);
    switch (reference.buffer) {
    case reference_cache:
        return program_cache_address + offset;
    case reference_ring:
        return program_ring_address + offset;
    case reference_slots:
        return program_slots_address + offset;
    default:
        return offset;
    }
}

/// The owner word that names what an owner address pointed at.
template <class Reference>
[[nodiscard]] oa_ref32 owner_name(const Reference& reference) {
    if (reference.buffer == reference_slots)
        return name_base | static_cast<oa_ref32>(reference.offset / 4 + 1);
    if (reference.buffer == reference_cache)
        return name_base | held_owner;
    return static_cast<oa_ref32>(reference.offset);
}

/// The distance a slot holds for a reference into the ring, or the plain number it held.
template <class Reference>
[[nodiscard]] oa_ref32 slot_distance(const Reference& reference) {
    return static_cast<oa_ref32>(reference.offset);
}

/// The ring's owner words and lengths of a case, one block at each offset.
struct RingFields {
    int offset{};
    uint32_t owner_word{};
    bool owner_is_pointer{};
    int32_t length{};
};

template <class Case>
void ring_fields_of(const Case& c, RingFields (&fields)[11]) {
#define OA_RING_FIELD(index, at)                                                                   \
    fields[index] = {at, 0, false, c.ring_len_##at};                                               \
    fields[index].owner_is_pointer = c.ring_owner_##at.buffer != reference_number;
    OA_RING_FIELD(0, 0)
    OA_RING_FIELD(1, 9)
    OA_RING_FIELD(2, 15)
    OA_RING_FIELD(3, 16)
    OA_RING_FIELD(4, 31)
    OA_RING_FIELD(5, 32)
    OA_RING_FIELD(6, 47)
    OA_RING_FIELD(7, 55)
    OA_RING_FIELD(8, 63)
    OA_RING_FIELD(9, 64)
    OA_RING_FIELD(10, 72)
#undef OA_RING_FIELD
}

/// The word of a case's owner field `index`: the program's address, or the engine's name.
template <class Case>
[[nodiscard]] uint32_t ring_owner_word(const Case& c, int index, bool program) {
    const auto pick = [&](const auto& reference) {
        return program ? program_address(reference) : owner_name(reference);
    };
    switch (index) {
    case 0:
        return pick(c.ring_owner_0);
    case 1:
        return pick(c.ring_owner_9);
    case 2:
        return pick(c.ring_owner_15);
    case 3:
        return pick(c.ring_owner_16);
    case 4:
        return pick(c.ring_owner_31);
    case 5:
        return pick(c.ring_owner_32);
    case 6:
        return pick(c.ring_owner_47);
    case 7:
        return pick(c.ring_owner_55);
    case 8:
        return pick(c.ring_owner_63);
    case 9:
        return pick(c.ring_owner_64);
    default:
        return pick(c.ring_owner_72);
    }
}

/// Writes a case's ring into `ring`. The plain fields go first, because a field
/// that overlaps a block's owner word holds a piece of the program's address;
/// the owner words that were pointers go last, as the program's addresses
/// when `program` is set and as the engine's names otherwise.
template <class Case>
void load_ring(const Case& c, uint8_t* ring, bool program) {
    RingFields fields[11];
    ring_fields_of(c, fields);
    std::memset(ring, 0xa5, program_ring_bytes);
    for (int index = 0; index < 11; ++index) {
        const uint32_t owner = ring_owner_word(c, index, program);
        const bool pointer = fields[index].owner_is_pointer;
        if (!pointer)
            put_word(ring + fields[index].offset, owner);
        put_word(ring + fields[index].offset + 4, static_cast<uint32_t>(fields[index].length));
    }
    for (int index = 0; index < 11; ++index) {
        if (fields[index].owner_is_pointer)
            put_word(ring + fields[index].offset, ring_owner_word(c, index, program));
    }
}

/// The program's bytes before the call.
template <class Case>
[[nodiscard]] ProgramImage program_before(const Case& c) {
    ProgramImage image;
    put_word(image.cache, static_cast<uint32_t>(c.object_cache_capacity));
    put_word(image.cache + 4, program_address(c.object_cache_base));
    put_word(image.cache + 8, program_address(c.object_cache_cursor));
    put_word(image.cache + 12, program_address(c.object_cache_held));
    load_ring(c, image.ring, true);
    put_word(image.slots, program_address(c.slots_slot0));
    put_word(image.slots + 4, program_address(c.slots_slot1));
    put_word(image.slots + 8, program_address(c.slots_slot2));
    put_word(image.slots + 12, program_address(c.slots_slot3));
    return image;
}

/// Counts the wrap lines the standard error stream receives while `body` runs.
/// On Windows it says once that they are not counted, and returns -1.
template <class Body>
[[nodiscard]] int wrap_lines_during(Body body) {
#ifdef _WIN32
    static const bool told = [] {
        std::puts("The wrap lines of the recorded cases are not counted on Windows.");
        return true;
    }();
    (void)told;
    body();
    return -1;
#else
    std::fflush(stderr);
    std::FILE* sink = std::tmpfile();
    OA_CHECK(sink != nullptr);
    if (sink == nullptr) {
        body();
        return -1;
    }
    const int saved = dup(STDERR_FILENO);
    dup2(fileno(sink), STDERR_FILENO);
    body();
    std::fflush(stderr);
    dup2(saved, STDERR_FILENO);
    close(saved);
    std::rewind(sink);
    char line[64];
    int lines = 0;
    while (std::fgets(line, sizeof line, sink) != nullptr)
        lines += std::strcmp(line, "*** Cache Wrap ***\n") == 0 ? 1 : 0;
    std::fclose(sink);
    return lines;
#endif
}

/// Loads a recorded case into an engine buffer, runs `call`, and compares
/// everything the buffers hold afterwards, in the program's bytes, with what
/// the program left, and the wrap lines with the calls the program made.
template <class Case, class Change, class Call>
void replay(
    const Case& c, const Change* changes, uint32_t change_count, uint32_t wraps, Call call
) {
    ProgramImage expected = program_before(c);
    for (uint32_t index = 0; index < change_count; ++index) {
        const Change& change = changes[c.first_change + index];
        uint8_t* image = change.buffer == reference_cache  ? expected.cache
                         : change.buffer == reference_ring ? expected.ring
                                                           : expected.slots;
        image[change.offset] = change.value;
    }

    Store store;
    store.fill(c.object_cache_capacity, static_cast<int32_t>(c.object_cache_cursor.offset));
    store.cache.held_name = name_base | held_owner;
    store.cache.held = slot_distance(c.object_cache_held);
    load_ring(c, store.raw, false);
    store.slots[0] = slot_distance(c.slots_slot0);
    store.slots[1] = slot_distance(c.slots_slot1);
    store.slots[2] = slot_distance(c.slots_slot2);
    store.slots[3] = slot_distance(c.slots_slot3);
    store.remember();
    const ObjectCache cache_before = store.cache;
    const oa_ref32 slots_before[4] = {
        store.slots[0], store.slots[1], store.slots[2], store.slots[3]
    };

    const int lines = wrap_lines_during([&] { call(store); });
    OA_CHECK(lines == -1 || static_cast<uint32_t>(lines) == wraps);

    ProgramImage actual = program_before(c);
    if (store.cache.cursor != cache_before.cursor)
        put_word(
            actual.cache + 8, program_ring_address + static_cast<uint32_t>(store.cache.cursor)
        );
    if (store.cache.held != cache_before.held)
        put_word(
            actual.cache + 12, store.cache.held == 0 ? 0u : program_ring_address + store.cache.held
        );
    OA_CHECK(store.cache.capacity == cache_before.capacity);
    for (int index = 0; index < program_ring_bytes; ++index) {
        if (store.raw[index] != store.before[index])
            actual.ring[index] = store.raw[index];
    }
    for (const int offset : owner_offsets) {
        const uint32_t word = get_word(store.raw + offset);
        if (word == get_word(store.before + offset))
            continue;
        if ((word & 0xffffff00u) != name_base)
            continue;
        const uint32_t index = word & 0xffu;
        put_word(
            actual.ring + offset,
            index == held_owner ? program_cache_address + 12
                                : program_slots_address + 4 * (index - 1)
        );
    }
    for (int index = 0; index < 4; ++index) {
        if (store.slots[index] != slots_before[index])
            put_word(
                actual.slots + 4 * index,
                store.slots[index] == 0 ? 0u : program_ring_address + store.slots[index]
            );
    }
    if (std::memcmp(actual.cache, expected.cache, sizeof actual.cache) != 0 ||
        std::memcmp(actual.ring, expected.ring, sizeof actual.ring) != 0 ||
        std::memcmp(actual.slots, expected.slots, sizeof actual.slots) != 0)
        std::fprintf(stderr, "recorded case differs: %s\n", c.name);
    OA_CHECK(std::memcmp(actual.cache, expected.cache, sizeof actual.cache) == 0);
    OA_CHECK(std::memcmp(actual.ring, expected.ring, sizeof actual.ring) == 0);
    OA_CHECK(std::memcmp(actual.slots, expected.slots, sizeof actual.slots) == 0);
}

void check_recorded_carves() {
    for (const CarveCacheBlockCase& c : carve_cache_block_cases) {
        int32_t result = -99;
        replay(c, carve_cache_block_changes, c.change_count, c.call_count, [&](Store& store) {
            result = sim_carve_cache_block(store.cache, store.slots[0], name_base | 1u, c.bytes);
        });
        OA_CHECK(result == c.result);
        for (uint32_t index = 0; index < c.call_count; ++index) {
            const CarveCacheBlockCall& call = carve_cache_block_calls[c.first_call + index];
            OA_CHECK(call.called == carve_cache_block_calls_ods && call.argument_count == 1);
        }
    }
}

void check_recorded_rebuilds() {
    for (const RebuildObjectCacheCase& c : rebuild_object_cache_cases) {
        replay(c, rebuild_object_cache_changes, c.change_count, c.call_count, [](Store& store) {
            sim_rebuild_object_cache(store.cache);
        });
        for (uint32_t index = 0; index < c.call_count; ++index) {
            const RebuildObjectCacheCall& call = rebuild_object_cache_calls[c.first_call + index];
            OA_CHECK(call.called == rebuild_object_cache_calls_ods && call.argument_count == 1);
        }
    }
}

void check_recorded_clears() {
    for (const ClearCacheUserCase& c : clear_cache_user_cases)
        replay(c, clear_cache_user_changes, c.change_count, 0u, [&](Store& store) {
            sim_clear_cache_user(store.cache, owner_name(c.slot));
        });
}

} // namespace

int main() {
    check_layout();
    check_block_size();
    check_non_positive_request();
    check_one_usable_byte();
    check_existing_block();
    check_request_against_capacity();
    check_remainder_width();
    check_cursor_at_the_end();
    check_consume_stops_on_the_request();
    check_clear();
    check_rebuild();
    check_recorded_carves();
    check_recorded_rebuilds();
    check_recorded_clears();
    oa::test::expect_return("", carve_up_to_the_end);
    oa::test::expect_return("*** Cache Wrap ***\n", carve_one_past_the_end);
    oa::test::expect_return("*** Cache Wrap ***\n", carve_from_the_last_byte);
    oa::test::expect_return("*** Cache Wrap ***\n", rebuild_over_live_blocks);
    return oa::test::check_exit_status();
}
