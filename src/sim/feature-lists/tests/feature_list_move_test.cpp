// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The list move on a record that is not a placed-feature record: a different
// size, and next and prev away from the first two words.
#include "oa/sim/feature_lists.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>

namespace {

namespace lists = oa::sim::feature_lists;

constexpr int16_t empty = lists::empty_link;
constexpr int32_t placed_record_bytes = 48;
constexpr int32_t placed_next_at = 0;
constexpr int32_t placed_prev_at = 2;

// Links sit after a lead-in and a gap, and the record is longer than a
// placed-feature record. Nothing here is that record's layout.
struct WideRecord {
    uint8_t before_next[8]{};
    int16_t next{};
    uint8_t between[6]{};
    int16_t prev{};
    uint8_t after[32]{};
};

static_assert(sizeof(WideRecord) != placed_record_bytes);
static_assert(offsetof(WideRecord, next) != placed_next_at);
static_assert(offsetof(WideRecord, prev) != placed_prev_at);
static_assert(sizeof(WideRecord) == 50);
static_assert(offsetof(WideRecord, next) == 8);
static_assert(offsetof(WideRecord, prev) == 16);

struct Pool {
    static constexpr int32_t count = 8;
    // A link below zero is followed (the move's quirk), so two spare records
    // before slot 0 take the write a negative link makes.
    static constexpr int32_t spare = 2;
    WideRecord storage[spare + count]{};
    WideRecord* const records = storage + spare;
    int32_t active{empty};
    int32_t settled{empty};
    int32_t free_head{0};
    int32_t* heads[3]{&active, &settled, &free_head};

    void chain_free() {
        lists::initialize_free_list<count>(records);
        active = empty;
        settled = empty;
        free_head = 0;
    }

    void move(int32_t slot, int32_t* destination, bool check_slot, uint32_t limit = count) {
        lists::move_slot(records, slot, destination, heads, 3, limit, check_slot);
    }
};

void links_follow_the_record() {
    Pool pool;
    pool.records[0].before_next[0] = 50;
    pool.records[3].between[5] = 41;
    pool.records[7].after[31] = 32;
    pool.chain_free();
    OA_CHECK(pool.records[0].before_next[0] == 0);
    OA_CHECK(pool.records[3].between[5] == 0);
    OA_CHECK(pool.records[7].after[31] == 0);
    OA_CHECK(pool.records[0].prev == -1 && pool.records[0].next == 1);
    OA_CHECK(pool.records[7].prev == 6 && pool.records[7].next == -1);
    pool.move(0, &pool.active, true);
    OA_CHECK(pool.free_head == 1);
    OA_CHECK(pool.active == 0);
    OA_CHECK(pool.records[0].next == empty && pool.records[0].prev == empty);
    OA_CHECK(pool.records[1].prev == empty);

    pool.move(2, &pool.settled, true);
    OA_CHECK(pool.records[1].next == 3);
    OA_CHECK(pool.records[3].prev == 1);
    OA_CHECK(pool.settled == 2);
    OA_CHECK(pool.records[2].next == empty && pool.records[2].prev == empty);
    OA_CHECK(pool.free_head == 1);

    pool.move(1, &pool.active, true);
    OA_CHECK(pool.free_head == 3);
    OA_CHECK(pool.active == 1);
    OA_CHECK(pool.records[1].next == 0 && pool.records[1].prev == empty);
    OA_CHECK(pool.records[0].prev == 1);
}

void invalid_slot_is_the_callers_choice() {
    Pool pool;
    pool.chain_free();
    pool.move(0, &pool.active, true);
    const int32_t active = pool.active;
    const int32_t free_head = pool.free_head;
    const int16_t next = pool.records[0].next;
    pool.move(-1, &pool.settled, true);
    pool.move(pool.count, &pool.settled, true);
    OA_CHECK(pool.active == active);
    OA_CHECK(pool.settled == empty);
    OA_CHECK(pool.free_head == free_head);
    OA_CHECK(pool.records[0].next == next);

    int32_t held_active = 3;
    int32_t held_settled = 4;
    int32_t held_free = 5;
    int32_t* held_heads[] = {&held_active, &held_settled, &held_free};
    lists::move_slot<WideRecord>(nullptr, 0, &held_active, held_heads, 3, 8, true);
    OA_CHECK(held_active == 3 && held_settled == 4 && held_free == 5);

    // Slot 4 is inside the table and past the limit. The check leaves it;
    // without the check it moves.
    Pool limited;
    limited.chain_free();
    limited.move(4, &limited.settled, true, 2);
    OA_CHECK(limited.settled == empty);
    OA_CHECK(limited.records[3].next == 4);
    limited.move(4, &limited.settled, false, 2);
    OA_CHECK(limited.settled == 4);
    OA_CHECK(limited.records[3].next == 5);
    OA_CHECK(limited.records[5].prev == 3);
    OA_CHECK(limited.records[4].next == empty && limited.records[4].prev == empty);
    OA_CHECK(limited.free_head == 0);
}

void head_is_a_signed_index() {
    Pool pool;
    pool.records[0].prev = empty;
    pool.records[0].next = -2;
    pool.active = 0;
    pool.settled = empty;
    pool.free_head = empty;
    pool.move(0, &pool.settled, true);
    OA_CHECK(pool.active == -2);
    OA_CHECK(pool.records[-2].prev == empty);
    OA_CHECK(pool.settled == 0);
    OA_CHECK(pool.records[0].next == empty);

    Pool wide;
    wide.records[0].prev = empty;
    wide.records[0].next = empty;
    wide.records[1].prev = 9;
    wide.free_head = 0;
    wide.active = 65537;
    wide.move(0, &wide.active, true);
    OA_CHECK(wide.records[0].next == 1);
    OA_CHECK(wide.active == 0);
    OA_CHECK(wide.records[1].prev == 0);
    OA_CHECK(wide.free_head == empty);

    Pool first;
    first.records[4].prev = empty;
    first.records[4].next = 7;
    first.active = 4;
    first.settled = 4;
    first.free_head = empty;
    int32_t parked = empty;
    first.move(4, &parked, true);
    OA_CHECK(first.active == 7);
    OA_CHECK(first.settled == 4);
    OA_CHECK(parked == 4);
    OA_CHECK(first.records[4].next == empty && first.records[4].prev == empty);
}

void destination_is_read_after_the_unlink() {
    Pool pool;
    pool.records[0].prev = empty;
    pool.records[0].next = 1;
    pool.records[1].prev = 0;
    pool.records[1].next = empty;
    pool.active = 0;
    pool.settled = empty;
    pool.free_head = empty;
    pool.move(0, &pool.active, true);
    OA_CHECK(pool.active == 0);
    OA_CHECK(pool.records[0].next == 1 && pool.records[0].prev == empty);
    OA_CHECK(pool.records[1].prev == 0 && pool.records[1].next == empty);
}

void no_head_matches() {
    Pool pool;
    pool.records[2].prev = empty;
    pool.records[2].next = empty;
    pool.records[0].prev = 9;
    pool.active = 0;
    pool.settled = 1;
    pool.free_head = 3;
    pool.move(2, &pool.active, true);
    OA_CHECK(pool.settled == 1);
    OA_CHECK(pool.free_head == 3);
    OA_CHECK(pool.active == 2);
    OA_CHECK(pool.records[2].next == 0 && pool.records[2].prev == empty);
    OA_CHECK(pool.records[0].prev == 2);
}

} // namespace

int main() {
    links_follow_the_record();
    invalid_slot_is_the_callers_choice();
    head_is_a_signed_index();
    destination_is_read_after_the_unlink();
    no_head_matches();
    return oa::test::check_exit_status();
}
