// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carving, measuring, rebuilding, and forgetting blocks. Every expected value
// is a literal: the lengths, distances, return values and cursors are the
// ones the original program leaves for the same buffer and request.

#include "oa/kingdoms/sim/core/cache.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::oa_ref32;
using oa::kingdoms::sim::core::cache::CacheBlock;
using oa::kingdoms::sim::core::cache::ObjectCache;
using oa::kingdoms::sim::core::cache::cache_block_header;
using oa::kingdoms::sim::core::cache::not_implemented_routines;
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
    const auto names = not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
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

#ifndef _WIN32
/// Runs `body` in a child process whose standard error stream is captured, and
/// checks that it wrote `expected` and that none of its own checks failed.
void expect_text(void (*body)(), const char* expected) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) < 0)
            _exit(2);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        std::fflush(stderr);
        _exit(oa::test::failed_checks() == 0 ? 0 : 1);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[512] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    if (std::strcmp(buffer, expected) != 0)
        std::fprintf(stderr, "child wrote: %s\n", buffer);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}
#else
void expect_text(void (*body)(), const char*) {
    body();
}
#endif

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

// Reference cases, generated: set gtxrqhmtjk, 18 cases. Do not edit by hand.
enum CarveCacheBlockBuffer : int8_t {
    carve_cache_block_object_cache,
    carve_cache_block_ring,
    carve_cache_block_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CarveCacheBlockRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CarveCacheBlockCase {
    const char* name{};
    CarveCacheBlockRef self{};
    CarveCacheBlockRef slot{};
    int32_t bytes{};
    int32_t object_cache_capacity{};
    CarveCacheBlockRef object_cache_base{};
    CarveCacheBlockRef object_cache_cursor{};
    CarveCacheBlockRef object_cache_held{};
    CarveCacheBlockRef ring_owner_0{};
    int32_t ring_len_0{};
    CarveCacheBlockRef ring_owner_9{};
    int32_t ring_len_9{};
    CarveCacheBlockRef ring_owner_15{};
    int32_t ring_len_15{};
    CarveCacheBlockRef ring_owner_16{};
    int32_t ring_len_16{};
    CarveCacheBlockRef ring_owner_31{};
    int32_t ring_len_31{};
    CarveCacheBlockRef ring_owner_32{};
    int32_t ring_len_32{};
    CarveCacheBlockRef ring_owner_47{};
    int32_t ring_len_47{};
    CarveCacheBlockRef ring_owner_55{};
    int32_t ring_len_55{};
    CarveCacheBlockRef ring_owner_63{};
    int32_t ring_len_63{};
    CarveCacheBlockRef ring_owner_64{};
    int32_t ring_len_64{};
    CarveCacheBlockRef ring_owner_72{};
    int32_t ring_len_72{};
    CarveCacheBlockRef slots_slot0{};
    CarveCacheBlockRef slots_slot1{};
    CarveCacheBlockRef slots_slot2{};
    CarveCacheBlockRef slots_slot3{};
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

inline constexpr CarveCacheBlockCase carve_cache_block_cases[] = {
    {"one usable byte",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     1,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     0,
     15,
     0,
     0},
    {"request 0",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     0,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     false,
     0,
     15,
     1,
     0,
     0},
    {"request -5",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     -5,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     false,
     0,
     16,
     1,
     0,
     0},
    {"existing block exactly long enough",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     8,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 32},
     {-1, 0},
     {-1, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 165},
     8192,
     {-1, 0},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_ring, 8},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     17,
     0,
     0,
     0},
    {"existing block one short",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     8,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     15,
     {-1, 2779096485},
     42405,
     {-1, 0},
     49,
     {-1, 822083584},
     -1526726656,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_ring, 8},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     17,
     7,
     0,
     0},
    {"request equals capacity less prefix",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     56,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 165},
     16384,
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     24,
     5,
     0,
     0},
    {"request one more",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     57,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 165},
     16384,
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     false,
     0,
     29,
     0,
     0,
     0},
    {"request one more, slot holds a block",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     57,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {carve_cache_block_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_ring, 16},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     false,
     0,
     29,
     3,
     0,
     0},
    {"remainder of 8",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     48,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     32,
     5,
     0,
     0},
    {"remainder of 9",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     47,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     37,
     15,
     0,
     0},
    {"cursor lands on the end",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     40,
     48,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     48,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     52,
     5,
     0,
     0},
    {"cursor one before the end",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     39,
     48,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     47,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     57,
     6,
     0,
     0},
    {"consume stops on the request",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     24,
     128,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1180837},
     4152,
     {carve_cache_block_slots, 4},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {carve_cache_block_ring, 40},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     63,
     6,
     0,
     0},
    {"consume takes a second block",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     24,
     128,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {carve_cache_block_slots, 4},
     31,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_slots, 8},
     48,
     {-1, 808976402},
     -1526726656,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {carve_cache_block_ring, 8},
     {carve_cache_block_ring, 39},
     {-1, 0},
     1,
     false,
     0,
     69,
     17,
     0,
     0},
    {"exactly reaches the end",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     24,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 32},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 165},
     8192,
     {-1, 0},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     86,
     6,
     0,
     0},
    {"one byte past the end",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     25,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 32},
     {-1, 0},
     {-1, 0},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1180837},
     8248,
     {carve_cache_block_slots, 4},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1181861},
     8248,
     {carve_cache_block_slots, 8},
     32,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {carve_cache_block_ring, 40},
     {carve_cache_block_ring, 72},
     {-1, 0},
     1,
     false,
     0,
     92,
     15,
     0,
     1},
    {"wrap clears the tail",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     1,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 63},
     {-1, 0},
     {-1, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_slots, 4},
     16,
     {-1, 272105490},
     -1526726656,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {carve_cache_block_ring, 71},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     107,
     18,
     1,
     1},
    {"huge existing block",
     {carve_cache_block_object_cache, 0},
     {carve_cache_block_slots, 0},
     100,
     64,
     {carve_cache_block_ring, 0},
     {carve_cache_block_ring, 0},
     {-1, 0},
     {-1, 0},
     200,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {carve_cache_block_ring, 8},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     1,
     false,
     0,
     125,
     0,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CarveCacheBlockChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CarveCacheBlockChange carve_cache_block_changes[] = {
    {carve_cache_block_object_cache, 8, 0x09}, {carve_cache_block_ring, 1, 0x12},
    {carve_cache_block_ring, 3, 0x38},         {carve_cache_block_ring, 4, 0x09},
    {carve_cache_block_ring, 9, 0x00},         {carve_cache_block_ring, 10, 0x00},
    {carve_cache_block_ring, 11, 0x00},        {carve_cache_block_ring, 12, 0x00},
    {carve_cache_block_ring, 13, 0x37},        {carve_cache_block_ring, 14, 0x00},
    {carve_cache_block_ring, 15, 0x00},        {carve_cache_block_ring, 16, 0x00},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_slots, 0, 0x00},
    {carve_cache_block_slots, 0, 0x00},        {carve_cache_block_object_cache, 8, 0x10},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_ring, 4, 0x10},         {carve_cache_block_ring, 19, 0x00},
    {carve_cache_block_ring, 20, 0x30},        {carve_cache_block_ring, 23, 0x00},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_slots, 0, 0x00},
    {carve_cache_block_slots, 1, 0x00},        {carve_cache_block_slots, 3, 0x00},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_object_cache, 8, 0x37},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_ring, 4, 0x37},         {carve_cache_block_ring, 55, 0x00},
    {carve_cache_block_ring, 56, 0x00},        {carve_cache_block_ring, 57, 0x00},
    {carve_cache_block_ring, 58, 0x00},        {carve_cache_block_ring, 59, 0x09},
    {carve_cache_block_ring, 60, 0x00},        {carve_cache_block_ring, 61, 0x00},
    {carve_cache_block_ring, 62, 0x00},        {carve_cache_block_slots, 0, 0x08},
    {carve_cache_block_slots, 1, 0x11},        {carve_cache_block_slots, 3, 0x38},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_object_cache, 8, 0x2f},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_object_cache, 8, 0x20},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_slots, 0, 0x08},        {carve_cache_block_slots, 1, 0x11},
    {carve_cache_block_slots, 3, 0x38},        {carve_cache_block_object_cache, 8, 0x20},
    {carve_cache_block_ring, 0, 0x00},         {carve_cache_block_ring, 4, 0x20},
    {carve_cache_block_ring, 32, 0x00},        {carve_cache_block_ring, 34, 0x00},
    {carve_cache_block_ring, 35, 0x00},        {carve_cache_block_ring, 36, 0x2f},
    {carve_cache_block_ring, 39, 0x00},        {carve_cache_block_slots, 0, 0x08},
    {carve_cache_block_slots, 1, 0x11},        {carve_cache_block_slots, 3, 0x38},
    {carve_cache_block_slots, 4, 0x00},        {carve_cache_block_slots, 5, 0x00},
    {carve_cache_block_slots, 7, 0x00},        {carve_cache_block_slots, 8, 0x00},
    {carve_cache_block_slots, 9, 0x00},        {carve_cache_block_slots, 11, 0x00},
    {carve_cache_block_object_cache, 8, 0x00}, {carve_cache_block_ring, 33, 0x12},
    {carve_cache_block_ring, 35, 0x38},        {carve_cache_block_slots, 0, 0x28},
    {carve_cache_block_slots, 1, 0x11},        {carve_cache_block_slots, 3, 0x38},
    {carve_cache_block_object_cache, 8, 0x21}, {carve_cache_block_ring, 1, 0x12},
    {carve_cache_block_ring, 3, 0x38},         {carve_cache_block_ring, 4, 0x21},
    {carve_cache_block_ring, 33, 0x00},        {carve_cache_block_ring, 35, 0x00},
    {carve_cache_block_ring, 36, 0x00},        {carve_cache_block_ring, 37, 0x1f},
    {carve_cache_block_ring, 40, 0x00},        {carve_cache_block_slots, 0, 0x08},
    {carve_cache_block_slots, 1, 0x11},        {carve_cache_block_slots, 3, 0x38},
    {carve_cache_block_slots, 4, 0x00},        {carve_cache_block_slots, 5, 0x00},
    {carve_cache_block_slots, 7, 0x00},        {carve_cache_block_object_cache, 8, 0x09},
    {carve_cache_block_ring, 1, 0x12},         {carve_cache_block_ring, 3, 0x38},
    {carve_cache_block_ring, 4, 0x09},         {carve_cache_block_ring, 9, 0x00},
    {carve_cache_block_ring, 10, 0x00},        {carve_cache_block_ring, 11, 0x00},
    {carve_cache_block_ring, 12, 0x00},        {carve_cache_block_ring, 13, 0x37},
    {carve_cache_block_ring, 14, 0x00},        {carve_cache_block_ring, 15, 0x00},
    {carve_cache_block_ring, 16, 0x00},        {carve_cache_block_slots, 0, 0x08},
    {carve_cache_block_slots, 1, 0x11},        {carve_cache_block_slots, 3, 0x38},
    {carve_cache_block_slots, 4, 0x00},        {carve_cache_block_slots, 5, 0x00},
    {carve_cache_block_slots, 7, 0x00},
};

enum CarveCacheBlockCalled : uint8_t { carve_cache_block_calls_ods };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CarveCacheBlockCall {
    CarveCacheBlockCalled called{};
    uint8_t argument_count{};
    CarveCacheBlockRef arguments[1]{};
    CarveCacheBlockRef result{};
};

inline constexpr CarveCacheBlockCall carve_cache_block_calls[] = {
    {carve_cache_block_calls_ods, 1, {{-3, 0}}, {-1, 0}},
    {carve_cache_block_calls_ods, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases gtxrqhmtjk.

// Reference cases, generated: set knxrvwmzts, 5 cases. Do not edit by hand.
enum RebuildObjectCacheBuffer : int8_t {
    rebuild_object_cache_object_cache,
    rebuild_object_cache_ring,
    rebuild_object_cache_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RebuildObjectCacheRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RebuildObjectCacheCase {
    const char* name{};
    RebuildObjectCacheRef self{};
    int32_t object_cache_capacity{};
    RebuildObjectCacheRef object_cache_base{};
    RebuildObjectCacheRef object_cache_cursor{};
    RebuildObjectCacheRef object_cache_held{};
    RebuildObjectCacheRef ring_owner_0{};
    int32_t ring_len_0{};
    RebuildObjectCacheRef ring_owner_9{};
    int32_t ring_len_9{};
    RebuildObjectCacheRef ring_owner_15{};
    int32_t ring_len_15{};
    RebuildObjectCacheRef ring_owner_16{};
    int32_t ring_len_16{};
    RebuildObjectCacheRef ring_owner_31{};
    int32_t ring_len_31{};
    RebuildObjectCacheRef ring_owner_32{};
    int32_t ring_len_32{};
    RebuildObjectCacheRef ring_owner_47{};
    int32_t ring_len_47{};
    RebuildObjectCacheRef ring_owner_55{};
    int32_t ring_len_55{};
    RebuildObjectCacheRef ring_owner_63{};
    int32_t ring_len_63{};
    RebuildObjectCacheRef ring_owner_64{};
    int32_t ring_len_64{};
    RebuildObjectCacheRef ring_owner_72{};
    int32_t ring_len_72{};
    RebuildObjectCacheRef slots_slot0{};
    RebuildObjectCacheRef slots_slot1{};
    RebuildObjectCacheRef slots_slot2{};
    RebuildObjectCacheRef slots_slot3{};
    bool sink_written{};
    uint32_t sink_after{};
    /// Index into rebuild_object_cache_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rebuild_object_cache_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RebuildObjectCacheCase rebuild_object_cache_cases[] = {
    {"capacity 0",
     {rebuild_object_cache_object_cache, 0},
     0,
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 0},
     {-1, 939525188},
     {-1, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     false,
     0,
     0,
     3,
     0,
     0},
    {"capacity 8",
     {rebuild_object_cache_object_cache, 0},
     8,
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 0},
     {-1, 939525188},
     {rebuild_object_cache_slots, 0},
     8,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {rebuild_object_cache_ring, 8},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     false,
     0,
     3,
     3,
     0,
     0},
    {"capacity 9",
     {rebuild_object_cache_object_cache, 0},
     9,
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 0},
     {-1, 0},
     {-1, 0},
     9,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     false,
     0,
     6,
     3,
     0,
     0},
    {"held covers it",
     {rebuild_object_cache_object_cache, 0},
     128,
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 8},
     {-1, 0},
     128,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     false,
     0,
     9,
     3,
     0,
     0},
    {"wraps over live owners",
     {rebuild_object_cache_object_cache, 0},
     128,
     {rebuild_object_cache_ring, 0},
     {rebuild_object_cache_ring, 64},
     {-1, 0},
     {rebuild_object_cache_slots, 0},
     64,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 1180837},
     16440,
     {rebuild_object_cache_slots, 4},
     64,
     {-1, 2779096485},
     -1515870811,
     {rebuild_object_cache_ring, 8},
     {rebuild_object_cache_ring, 72},
     {-1, 0},
     {-1, 0},
     false,
     0,
     12,
     10,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RebuildObjectCacheChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RebuildObjectCacheChange rebuild_object_cache_changes[] = {
    {rebuild_object_cache_object_cache, 12, 0x00}, {rebuild_object_cache_object_cache, 13, 0x00},
    {rebuild_object_cache_object_cache, 15, 0x00}, {rebuild_object_cache_object_cache, 12, 0x00},
    {rebuild_object_cache_object_cache, 13, 0x00}, {rebuild_object_cache_object_cache, 15, 0x00},
    {rebuild_object_cache_ring, 0, 0x0c},          {rebuild_object_cache_ring, 1, 0x10},
    {rebuild_object_cache_ring, 3, 0x38},          {rebuild_object_cache_object_cache, 12, 0x00},
    {rebuild_object_cache_object_cache, 13, 0x00}, {rebuild_object_cache_object_cache, 15, 0x00},
    {rebuild_object_cache_object_cache, 8, 0x00},  {rebuild_object_cache_ring, 0, 0x0c},
    {rebuild_object_cache_ring, 1, 0x10},          {rebuild_object_cache_ring, 4, 0x80},
    {rebuild_object_cache_slots, 0, 0x00},         {rebuild_object_cache_slots, 1, 0x00},
    {rebuild_object_cache_slots, 3, 0x00},         {rebuild_object_cache_slots, 4, 0x00},
    {rebuild_object_cache_slots, 5, 0x00},         {rebuild_object_cache_slots, 7, 0x00},
};

enum RebuildObjectCacheCalled : uint8_t { rebuild_object_cache_calls_ods };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RebuildObjectCacheCall {
    RebuildObjectCacheCalled called{};
    uint8_t argument_count{};
    RebuildObjectCacheRef arguments[1]{};
    RebuildObjectCacheRef result{};
};

inline constexpr RebuildObjectCacheCall rebuild_object_cache_calls[] = {
    {rebuild_object_cache_calls_ods, 1, {{-3, 0}}, {-1, 0}},
};
// End of reference cases knxrvwmzts.

// Reference cases, generated: set zwkswwrjtj, 6 cases. Do not edit by hand.
enum ClearCacheUserBuffer : int8_t {
    clear_cache_user_object_cache,
    clear_cache_user_ring,
    clear_cache_user_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearCacheUserRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearCacheUserCase {
    const char* name{};
    ClearCacheUserRef self{};
    ClearCacheUserRef slot{};
    int32_t object_cache_capacity{};
    ClearCacheUserRef object_cache_base{};
    ClearCacheUserRef object_cache_cursor{};
    ClearCacheUserRef object_cache_held{};
    ClearCacheUserRef ring_owner_0{};
    int32_t ring_len_0{};
    ClearCacheUserRef ring_owner_9{};
    int32_t ring_len_9{};
    ClearCacheUserRef ring_owner_15{};
    int32_t ring_len_15{};
    ClearCacheUserRef ring_owner_16{};
    int32_t ring_len_16{};
    ClearCacheUserRef ring_owner_31{};
    int32_t ring_len_31{};
    ClearCacheUserRef ring_owner_32{};
    int32_t ring_len_32{};
    ClearCacheUserRef ring_owner_47{};
    int32_t ring_len_47{};
    ClearCacheUserRef ring_owner_55{};
    int32_t ring_len_55{};
    ClearCacheUserRef ring_owner_63{};
    int32_t ring_len_63{};
    ClearCacheUserRef ring_owner_64{};
    int32_t ring_len_64{};
    ClearCacheUserRef ring_owner_72{};
    int32_t ring_len_72{};
    ClearCacheUserRef slots_slot0{};
    ClearCacheUserRef slots_slot1{};
    ClearCacheUserRef slots_slot2{};
    ClearCacheUserRef slots_slot3{};
    bool sink_written{};
    uint32_t sink_after{};
    /// Index into clear_cache_user_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearCacheUserCase clear_cache_user_cases[] = {
    {"capacity 0",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     0,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     0,
     0},
    {"capacity -1",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     -1,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     0,
     0},
    {"capacity 1",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     1,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     0,
     2},
    {"two matches and one at the capacity",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     32,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     10855845,
     {-1, 1179813},
     4152,
     {clear_cache_user_slots, 0},
     16,
     {-1, 1179813},
     4152,
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     2,
     4},
    {"first block one short",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     32,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 0},
     31,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {clear_cache_user_slots, 0},
     32,
     {-1, 540540946},
     -1526726656,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {clear_cache_user_slots, 0},
     16,
     {-1, 272105490},
     -1526726656,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     6,
     4},
    {"other owner kept",
     {clear_cache_user_object_cache, 0},
     {clear_cache_user_slots, 0},
     32,
     {clear_cache_user_ring, 0},
     {clear_cache_user_ring, 0},
     {-1, 0},
     {clear_cache_user_slots, 4},
     16,
     {-1, 2779096485},
     10855845,
     {-1, 1179813},
     4152,
     {clear_cache_user_slots, 0},
     16,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 2779096485},
     -1515870811,
     {-1, 17},
     {-1, 18},
     {-1, 0},
     {-1, 0},
     false,
     0,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearCacheUserChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearCacheUserChange clear_cache_user_changes[] = {
    {clear_cache_user_ring, 1, 0x00},
    {clear_cache_user_ring, 3, 0x00},
    {clear_cache_user_ring, 1, 0x00},
    {clear_cache_user_ring, 3, 0x00},
    {clear_cache_user_ring, 17, 0x00},
    {clear_cache_user_ring, 19, 0x00},
    {clear_cache_user_ring, 1, 0x00},
    {clear_cache_user_ring, 3, 0x00},
    {clear_cache_user_ring, 32, 0x00},
    {clear_cache_user_ring, 34, 0x00},
    {clear_cache_user_ring, 17, 0x00},
    {clear_cache_user_ring, 19, 0x00},
};
// End of reference cases zwkswwrjtj.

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
template <class Body>
[[nodiscard]] int wrap_lines_during(Body body) {
#ifdef _WIN32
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
    expect_text(carve_up_to_the_end, "");
    expect_text(carve_one_past_the_end, "*** Cache Wrap ***\n");
    expect_text(carve_from_the_last_byte, "*** Cache Wrap ***\n");
    expect_text(rebuild_over_live_blocks, "*** Cache Wrap ***\n");
    return oa::test::check_exit_status();
}
