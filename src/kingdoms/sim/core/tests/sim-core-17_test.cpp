// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Carving, measuring, rebuilding, and forgetting blocks. Expected sizes,
// return values, and pointer distances are literals.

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

using oa::kingdoms::sim::core::cache::CacheBlock;
using oa::kingdoms::sim::core::cache::ObjectCache;
using oa::kingdoms::sim::core::cache::not_implemented_routines;
using oa::kingdoms::sim::core::cache::sim_cache_block_size;
using oa::kingdoms::sim::core::cache::sim_carve_cache_block;
using oa::kingdoms::sim::core::cache::sim_clear_cache_user;
using oa::kingdoms::sim::core::cache::sim_rebuild_object_cache;

static_assert(sizeof(void*) == 8);
static_assert(sizeof(CacheBlock) == 12);

struct Store {
    static constexpr int32_t k_room = 512;
    alignas(16) uint8_t raw[k_room]{};
    ObjectCache cache{};

    void fill(int32_t capacity, int32_t cursor) {
        std::memset(raw, 0xa5, sizeof raw);
        cache.capacity = capacity;
        cache.base = reinterpret_cast<CacheBlock*>(raw);
        cache.cursor = reinterpret_cast<CacheBlock*>(raw + cursor);
        cache.held = nullptr;
    }

    void block(int32_t offset, void** owner, int32_t bytes) {
        CacheBlock* header = reinterpret_cast<CacheBlock*>(raw + offset);
        header->owner = owner;
        header->bytes = bytes;
    }

    [[nodiscard]] int32_t word_at(int32_t offset) const {
        int32_t word = 0;
        std::memcpy(&word, raw + offset, sizeof word);
        return word;
    }

    [[nodiscard]] uint8_t* cursor() const { return reinterpret_cast<uint8_t*>(cache.cursor); }
};

void check_layout() {
    OA_CHECK(sizeof(CacheBlock) == 12);
    OA_CHECK(offsetof(CacheBlock, owner) == 0);
    OA_CHECK(offsetof(CacheBlock, bytes) == 8);
    OA_CHECK(sizeof(ObjectCache) == 32);
    OA_CHECK(offsetof(ObjectCache, capacity) == 0);
    OA_CHECK(offsetof(ObjectCache, base) == 8);
    OA_CHECK(offsetof(ObjectCache, cursor) == 16);
    OA_CHECK(offsetof(ObjectCache, held) == 24);
    const auto names = not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
}

void check_block_size() {
    OA_CHECK(sim_cache_block_size(nullptr) == 0);
    alignas(8) uint8_t mem[32]{};
    const int32_t before = 0x11111111;
    const int32_t size = 32;
    const int32_t mark = 0x22222222;
    std::memcpy(mem + 8, &before, sizeof before);
    std::memcpy(mem + 12, &size, sizeof size);
    std::memcpy(mem + 16, &mark, sizeof mark);
    void* user = mem + 16;
    OA_CHECK(sim_cache_block_size(user) == 32);
    const int32_t zero = 0;
    std::memcpy(mem + 12, &zero, sizeof zero);
    OA_CHECK(sim_cache_block_size(user) == 0);
    const int32_t negative = -1;
    std::memcpy(mem + 12, &negative, sizeof negative);
    OA_CHECK(sim_cache_block_size(user) == -1);
}

void check_non_positive_request() {
    Store store;
    store.fill(64, 0);
    store.block(0, nullptr, 64);
    void* slot = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    OA_CHECK(sim_carve_cache_block(store.cache, slot, 0) == 0);
    OA_CHECK(slot == nullptr);
    OA_CHECK(store.word_at(8) == 64);
    slot = reinterpret_cast<void*>(static_cast<uintptr_t>(1));
    OA_CHECK(sim_carve_cache_block(store.cache, slot, -5) == 0);
    OA_CHECK(slot == nullptr);
    OA_CHECK(store.word_at(8) == 64);
}

void check_one_usable_byte() {
    Store store;
    store.fill(64, 0);
    store.block(0, nullptr, 64);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(store.cache, slot, 1) == 1);
    OA_CHECK(slot == store.raw + 12);
    OA_CHECK(store.word_at(8) == 13);
    OA_CHECK(sim_cache_block_size(slot) == 13);
    OA_CHECK(store.word_at(21) == 51);
    OA_CHECK(store.cursor() == store.raw + 13);
    OA_CHECK(reinterpret_cast<CacheBlock*>(store.raw)->owner == &slot);
}

void check_existing_block() {
    Store kept;
    kept.fill(64, 32);
    kept.block(0, nullptr, 20);
    kept.block(32, nullptr, 32);
    void* slot = kept.raw + 12;
    OA_CHECK(sim_carve_cache_block(kept.cache, slot, 8) == 1);
    OA_CHECK(slot == kept.raw + 12);
    OA_CHECK(kept.word_at(8) == 20);
    OA_CHECK(kept.cursor() == kept.raw + 32);
    OA_CHECK(reinterpret_cast<CacheBlock*>(kept.raw)->owner == nullptr);

    Store again;
    again.fill(64, 0);
    again.block(0, nullptr, 19);
    again.block(19, nullptr, 32);
    void* short_slot = again.raw + 12;
    OA_CHECK(sim_carve_cache_block(again.cache, short_slot, 8) == 1);
    OA_CHECK(again.word_at(8) == 20);
    OA_CHECK(short_slot == again.raw + 12);
}

void check_request_against_capacity() {
    Store exact;
    exact.fill(64, 0);
    exact.block(0, nullptr, 64);
    exact.block(64, nullptr, 64);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(exact.cache, slot, 52) == 1);
    OA_CHECK(slot == exact.raw + 12);
    OA_CHECK(exact.word_at(8) == 64);
    OA_CHECK(exact.cursor() == exact.raw);

    Store over;
    over.fill(64, 0);
    over.block(0, nullptr, 64);
    over.block(64, nullptr, 64);
    void* over_slot = nullptr;
    OA_CHECK(sim_carve_cache_block(over.cache, over_slot, 53) == 0);
    OA_CHECK(over_slot == nullptr);
    OA_CHECK(over.word_at(8) == 64);

    Store huge;
    huge.fill(64, 0);
    huge.block(0, nullptr, 200);
    void* held = huge.raw + 12;
    OA_CHECK(sim_carve_cache_block(huge.cache, held, 100) == 1);
    OA_CHECK(held == huge.raw + 12);
    OA_CHECK(huge.word_at(8) == 200);
    OA_CHECK(huge.cursor() == huge.raw);
}

void check_remainder_width() {
    Store absorb;
    absorb.fill(64, 0);
    absorb.block(0, nullptr, 64);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(absorb.cache, slot, 40) == 1);
    OA_CHECK(absorb.word_at(8) == 64);
    const uint8_t untouched[4] = {0xa5, 0xa5, 0xa5, 0xa5};
    OA_CHECK(std::memcmp(absorb.raw + 60, untouched, sizeof untouched) == 0);
    OA_CHECK(absorb.cursor() == absorb.raw);
    OA_CHECK(slot == absorb.raw + 12);

    Store split;
    split.fill(64, 0);
    split.block(0, nullptr, 64);
    void* split_slot = nullptr;
    OA_CHECK(sim_carve_cache_block(split.cache, split_slot, 39) == 1);
    OA_CHECK(split.word_at(8) == 51);
    OA_CHECK(split.word_at(59) == 13);
    OA_CHECK(split.cursor() == split.raw + 51);
    OA_CHECK(split_slot == split.raw + 12);
}

void check_cursor_at_the_end() {
    Store exact;
    exact.fill(48, 0);
    exact.block(0, nullptr, 48);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(exact.cache, slot, 24) == 1);
    OA_CHECK(exact.cursor() == exact.raw);
    OA_CHECK(exact.word_at(8) == 48);

    Store before;
    before.fill(48, 0);
    before.block(0, nullptr, 47);
    void* before_slot = nullptr;
    OA_CHECK(sim_carve_cache_block(before.cache, before_slot, 23) == 1);
    OA_CHECK(before.cursor() == before.raw + 47);
    OA_CHECK(before.word_at(8) == 47);
}

void check_consume_stops_on_the_request() {
    Store exact;
    exact.fill(128, 0);
    exact.block(0, nullptr, 32);
    void* next = exact.raw + 44;
    exact.block(32, &next, 16);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(exact.cache, slot, 20) == 1);
    OA_CHECK(next == exact.raw + 44);
    OA_CHECK(exact.word_at(8) == 32);
    OA_CHECK(exact.cursor() == exact.raw + 32);

    Store short_block;
    short_block.fill(128, 0);
    void* live = short_block.raw + 12;
    short_block.block(0, &live, 31);
    void* decoy = short_block.raw + 39;
    short_block.block(31, &decoy, 48);
    void* slot_b = nullptr;
    OA_CHECK(sim_carve_cache_block(short_block.cache, slot_b, 20) == 1);
    OA_CHECK(live == nullptr);
    OA_CHECK(decoy == short_block.raw + 39);
    OA_CHECK(short_block.word_at(8) == 32);
    OA_CHECK(short_block.word_at(40) == 47);
    OA_CHECK(short_block.cursor() == short_block.raw + 32);
    OA_CHECK(slot_b == short_block.raw + 12);
}

void check_wrap_and_its_edge() {
    Store edge;
    edge.fill(64, 32);
    edge.block(0, nullptr, 64);
    edge.block(32, nullptr, 32);
    void* slot = nullptr;
    OA_CHECK(sim_carve_cache_block(edge.cache, slot, 20) == 1);
    OA_CHECK(slot == edge.raw + 44);
    OA_CHECK(edge.word_at(40) == 32);
    OA_CHECK(edge.cursor() == edge.raw);

    Store wrapped;
    wrapped.fill(64, 32);
    wrapped.block(0, nullptr, 32);
    void* live = wrapped.raw + 44;
    wrapped.block(32, &live, 32);
    void* sentinel = wrapped.raw + 76;
    wrapped.block(64, &sentinel, 32);
    void* wrapped_slot = nullptr;
    OA_CHECK(sim_carve_cache_block(wrapped.cache, wrapped_slot, 21) == 1);
    OA_CHECK(wrapped_slot == wrapped.raw + 12);
    OA_CHECK(live == nullptr);
    OA_CHECK(sentinel == wrapped.raw + 76);
    OA_CHECK(wrapped.word_at(8) == 33);
    OA_CHECK(wrapped.cursor() == wrapped.raw + 33);

    Store tail;
    tail.fill(64, 63);
    tail.block(0, nullptr, 64);
    void* tail_live = tail.raw + 75;
    tail.block(63, &tail_live, 16);
    void* tail_slot = nullptr;
    OA_CHECK(sim_carve_cache_block(tail.cache, tail_slot, 1) == 1);
    OA_CHECK(tail_live == nullptr);
    OA_CHECK(tail_slot == tail.raw + 12);
}

void check_clear() {
    Store idle;
    idle.fill(0, 0);
    void* slot = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    idle.block(0, &slot, 16);
    sim_clear_cache_user(idle.cache, slot);
    OA_CHECK(reinterpret_cast<CacheBlock*>(idle.raw)->owner == &slot);
    OA_CHECK(slot == reinterpret_cast<void*>(static_cast<uintptr_t>(0x11)));

    Store negative;
    negative.fill(-1, 0);
    void* negative_slot = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    negative.block(0, &negative_slot, 16);
    sim_clear_cache_user(negative.cache, negative_slot);
    OA_CHECK(reinterpret_cast<CacheBlock*>(negative.raw)->owner == &negative_slot);

    Store one;
    one.fill(1, 0);
    void* one_slot = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    one.block(0, &one_slot, 16);
    sim_clear_cache_user(one.cache, one_slot);
    OA_CHECK(reinterpret_cast<CacheBlock*>(one.raw)->owner == nullptr);
    OA_CHECK(one_slot == reinterpret_cast<void*>(static_cast<uintptr_t>(0x11)));

    Store same_value;
    same_value.fill(16, 0);
    void* named = same_value.raw + 12;
    void* other = same_value.raw + 12;
    same_value.block(0, &other, 16);
    sim_clear_cache_user(same_value.cache, named);
    OA_CHECK(reinterpret_cast<CacheBlock*>(same_value.raw)->owner == &other);

    Store exact;
    exact.fill(32, 0);
    void* match = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    void* sentinel = reinterpret_cast<void*>(static_cast<uintptr_t>(0x22));
    exact.block(0, &match, 16);
    exact.block(16, &match, 16);
    exact.block(32, &sentinel, 16);
    sim_clear_cache_user(exact.cache, match);
    OA_CHECK(reinterpret_cast<CacheBlock*>(exact.raw)->owner == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(exact.raw + 16)->owner == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(exact.raw + 32)->owner == &sentinel);
    OA_CHECK(match == reinterpret_cast<void*>(static_cast<uintptr_t>(0x11)));

    Store short_capacity;
    short_capacity.fill(32, 0);
    void* both = reinterpret_cast<void*>(static_cast<uintptr_t>(0x11));
    void* past = reinterpret_cast<void*>(static_cast<uintptr_t>(0x22));
    short_capacity.block(0, &both, 31);
    short_capacity.block(31, &both, 32);
    short_capacity.block(63, &past, 16);
    sim_clear_cache_user(short_capacity.cache, both);
    OA_CHECK(reinterpret_cast<CacheBlock*>(short_capacity.raw)->owner == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(short_capacity.raw + 31)->owner == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(short_capacity.raw + 63)->owner == &past);
}

void check_rebuild() {
    Store empty;
    empty.fill(0, 0);
    empty.block(0, nullptr, 16);
    int marker = 7;
    empty.cache.held = &marker;
    const int32_t size_word = empty.word_at(8);
    sim_rebuild_object_cache(empty.cache);
    OA_CHECK(empty.cache.held == nullptr);
    OA_CHECK(empty.word_at(8) == size_word);
    OA_CHECK(marker == 7);

    Store prefix;
    prefix.fill(12, 0);
    void* decoy = prefix.raw + 12;
    prefix.block(0, &decoy, 12);
    int held_marker = 4;
    prefix.cache.held = &held_marker;
    sim_rebuild_object_cache(prefix.cache);
    OA_CHECK(prefix.cache.held == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(prefix.raw)->owner == &decoy);
    OA_CHECK(prefix.word_at(8) == 12);

    Store full;
    full.fill(13, 0);
    full.block(0, nullptr, 13);
    sim_rebuild_object_cache(full.cache);
    OA_CHECK(full.cache.held == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(full.raw)->owner == &full.cache.held);
    OA_CHECK(full.word_at(8) == 13);

    Store covered;
    covered.fill(128, 0);
    covered.block(0, nullptr, 128);
    covered.cache.held = covered.raw + 12;
    sim_rebuild_object_cache(covered.cache);
    OA_CHECK(covered.cache.held == nullptr);
    OA_CHECK(reinterpret_cast<CacheBlock*>(covered.raw)->owner == nullptr);
    OA_CHECK(covered.word_at(8) == 128);
    OA_CHECK(covered.cursor() == covered.raw);
}

#ifndef _WIN32
void carve_on_the_edge() {
    Store edge;
    edge.fill(64, 32);
    edge.block(0, nullptr, 64);
    edge.block(32, nullptr, 32);
    void* slot = nullptr;
    sim_carve_cache_block(edge.cache, slot, 20);
}

void carve_past_the_edge() {
    Store wrapped;
    wrapped.fill(64, 32);
    wrapped.block(0, nullptr, 32);
    void* live = wrapped.raw + 44;
    wrapped.block(32, &live, 32);
    void* sentinel = wrapped.raw + 76;
    wrapped.block(64, &sentinel, 32);
    void* slot = nullptr;
    sim_carve_cache_block(wrapped.cache, slot, 21);
}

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
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[64] = {};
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}
#endif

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
    check_wrap_and_its_edge();
    check_clear();
    check_rebuild();
#ifndef _WIN32
    expect_text(carve_on_the_edge, "");
    expect_text(carve_past_the_edge, "*** Cache Wrap ***\n");
#endif
    return oa::test::check_exit_status();
}
