// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, octants, the open-list sift, held calls, word lists, a padded
// tail, a weighted named sound and moving a unit cell.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::map::ByteWords;
using oa::kingdoms::sim::map::CellMoveHooks;
using oa::kingdoms::sim::map::DwordWords;
using oa::kingdoms::sim::map::HeldCallHooks;
using oa::kingdoms::sim::map::MarkedCells;
using oa::kingdoms::sim::map::PathCell;
using oa::kingdoms::sim::map::PathHeapNode;
using oa::kingdoms::sim::map::SoundChoice;
using oa::kingdoms::sim::map::SoundGroup;
using oa::kingdoms::sim::map::SoundRow;
using oa::kingdoms::sim::map::TailClockHooks;
using oa::kingdoms::sim::map::TailStore;
using oa::kingdoms::sim::map::WeightedSoundHooks;
using oa::kingdoms::sim::map::forward_held_call;
using oa::kingdoms::sim::map::path_clear_marked_cells;
using oa::kingdoms::sim::map::path_not_implemented;
using oa::kingdoms::sim::map::path_octant_from_delta;
using oa::kingdoms::sim::map::path_sift_heap_up;
using oa::kingdoms::sim::map::sim_move_unit_cell;
using oa::kingdoms::sim::map::sim_play_weighted_named_sound;
using oa::kingdoms::sim::map::util_alloc_zeroed_tail;
using oa::kingdoms::sim::map::util_erase_byte_span;
using oa::kingdoms::sim::map::util_resize_byte_vector;
using oa::kingdoms::sim::map::util_resize_dword_vector;

void check_records() {
    OA_CHECK(sizeof(PathCell) == 4);
    OA_CHECK(offsetof(PathCell, open) == 0);
    OA_CHECK(sizeof(PathHeapNode) == 16);
    OA_CHECK(offsetof(PathHeapNode, index) == 0);
    OA_CHECK(offsetof(PathHeapNode, key) == 12);
    OA_CHECK(path_not_implemented().empty());
}

void check_dword_words() {
    uint32_t words[8] = {0x10, 0x11, 0x12, 0x13, 0, 0, 0, 0};
    DwordWords store{words, 4, 8};
    util_resize_dword_vector(store, 6, 0x77);
    OA_CHECK(store.count == 6);
    OA_CHECK(words[0] == 0x10);
    OA_CHECK(words[1] == 0x11);
    OA_CHECK(words[2] == 0x12);
    OA_CHECK(words[3] == 0x13);
    OA_CHECK(words[4] == 0x77);
    OA_CHECK(words[5] == 0x77);
    util_resize_dword_vector(store, 2, 0xffffffffu);
    OA_CHECK(store.count == 2);
    OA_CHECK(words[2] == 0x12);
    OA_CHECK(words[4] == 0x77);
    util_resize_dword_vector(store, 2, 0xffffffffu);
    OA_CHECK(store.count == 2);
    OA_CHECK(words[0] == 0x10);
}

void check_byte_words() {
    uint8_t bytes[8] = {1, 2, 3, 0, 0, 0, 0, 0};
    ByteWords store{bytes, 3, 8};
    util_resize_byte_vector(store, 5, 0x5a);
    OA_CHECK(store.count == 5);
    OA_CHECK(bytes[0] == 1);
    OA_CHECK(bytes[1] == 2);
    OA_CHECK(bytes[2] == 3);
    OA_CHECK(bytes[3] == 0x5a);
    OA_CHECK(bytes[4] == 0x5a);
    util_resize_byte_vector(store, 5, 0xff);
    OA_CHECK(bytes[4] == 0x5a);
    util_resize_byte_vector(store, 1, 0xff);
    OA_CHECK(store.count == 1);
    OA_CHECK(bytes[1] == 2);
}

void check_erase() {
    uint8_t bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    ByteWords store{bytes, 8, 0};
    util_erase_byte_span(store, bytes + 2, bytes + 3);
    OA_CHECK(store.count == 7);
    const uint8_t first[8] = {1, 2, 4, 5, 6, 7, 8, 8};
    OA_CHECK(std::memcmp(bytes, first, 8) == 0);

    uint8_t more[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    ByteWords span{more, 8, 0};
    util_erase_byte_span(span, more + 1, more + 4);
    OA_CHECK(span.count == 5);
    const uint8_t second[8] = {1, 5, 6, 7, 8, 6, 7, 8};
    OA_CHECK(std::memcmp(more, second, 8) == 0);

    uint8_t same[4] = {9, 8, 7, 6};
    ByteWords empty{same, 4, 0};
    util_erase_byte_span(empty, same + 4, same + 4);
    OA_CHECK(empty.count == 4);
    OA_CHECK(same[0] == 9);
    OA_CHECK(same[3] == 6);
}

void fill_cells(PathCell* cells, int count) {
    for (int index = 0; index < count; ++index) {
        cells[index].open = 1;
        cells[index].rest[0] = 0x5a;
        cells[index].rest[1] = 0x5a;
        cells[index].rest[2] = 0x5a;
    }
}

bool open_is(const PathCell* cells, int index, uint8_t open) {
    return cells[index].open == open && cells[index].rest[0] == 0x5a &&
           cells[index].rest[1] == 0x5a && cells[index].rest[2] == 0x5a;
}

void check_marked_cells() {
    PathCell cells[280]{};
    uint32_t marks[4] = {0x5, 0x1, 0x80000001u, 0};
    fill_cells(cells, 280);
    MarkedCells path{cells, 257, marks};
    path_clear_marked_cells(path);
    OA_CHECK(marks[0] == 0);
    OA_CHECK(marks[1] == 0);
    OA_CHECK(marks[2] == 0x80000001u);
    for (int index = 0; index < 8; ++index) {
        OA_CHECK(open_is(cells, index, 0));
    }
    for (int index = 8; index < 16; ++index) {
        OA_CHECK(open_is(cells, index, 1));
    }
    for (int index = 16; index < 24; ++index) {
        OA_CHECK(open_is(cells, index, 0));
    }
    OA_CHECK(open_is(cells, 24, 1));
    OA_CHECK(open_is(cells, 255, 1));
    OA_CHECK(open_is(cells, 256, 0));
    OA_CHECK(open_is(cells, 257, 1));

    PathCell later[280]{};
    uint32_t later_marks[2] = {0, 0x2};
    fill_cells(later, 280);
    MarkedCells last{later, 257, later_marks};
    path_clear_marked_cells(last);
    OA_CHECK(later_marks[1] == 0);
    OA_CHECK(open_is(later, 256, 1));
    OA_CHECK(open_is(later, 264, 0));
    OA_CHECK(open_is(later, 265, 1));
    OA_CHECK(open_is(later, 271, 1));

    PathCell full_bit[32]{};
    uint32_t full_marks[2] = {0x2, 0};
    fill_cells(full_bit, 32);
    MarkedCells full{full_bit, 257, full_marks};
    path_clear_marked_cells(full);
    for (int index = 8; index < 16; ++index) {
        OA_CHECK(open_is(full_bit, index, 0));
    }
    OA_CHECK(open_is(full_bit, 7, 1));

    PathCell few[8]{};
    uint32_t few_marks[1] = {1};
    fill_cells(few, 8);
    MarkedCells five{few, 5, few_marks};
    path_clear_marked_cells(five);
    OA_CHECK(few_marks[0] == 0);
    for (int index = 0; index < 5; ++index) {
        OA_CHECK(open_is(few, index, 0));
    }
    OA_CHECK(open_is(few, 5, 1));
    OA_CHECK(open_is(few, 7, 1));

    PathCell eight[8]{};
    uint32_t eight_marks[1] = {1};
    fill_cells(eight, 8);
    MarkedCells all_eight{eight, 8, eight_marks};
    path_clear_marked_cells(all_eight);
    for (int index = 0; index < 8; ++index) {
        OA_CHECK(open_is(eight, index, 0));
    }

    PathCell none[4]{};
    uint32_t none_marks[1] = {0x3};
    fill_cells(none, 4);
    MarkedCells zero_count{none, 0, none_marks};
    path_clear_marked_cells(zero_count);
    OA_CHECK(none_marks[0] == 0);
    OA_CHECK(open_is(none, 0, 1));

    PathCell negative[4]{};
    uint32_t negative_marks[1] = {1};
    fill_cells(negative, 4);
    MarkedCells below{negative, -1, negative_marks};
    path_clear_marked_cells(below);
    OA_CHECK(negative_marks[0] == 0);
    OA_CHECK(open_is(negative, 0, 1));

    PathCell quiet[4]{};
    uint32_t quiet_marks[1] = {0};
    fill_cells(quiet, 4);
    MarkedCells untouched{quiet, 100, quiet_marks};
    path_clear_marked_cells(untouched);
    OA_CHECK(quiet_marks[0] == 0);
    OA_CHECK(open_is(quiet, 0, 1));

    PathCell edge[1]{};
    uint32_t edge_marks[2] = {0, 1};
    fill_cells(edge, 1);
    MarkedCells boundary{edge, 256, edge_marks};
    path_clear_marked_cells(boundary);
    OA_CHECK(edge_marks[0] == 0);
    OA_CHECK(edge_marks[1] == 1);
    OA_CHECK(open_is(edge, 0, 1));
}

struct HeldLog {
    void* held{};
    uint32_t first{};
    uint32_t second{};
};

uint32_t held_returns(void* context, void* held, uint32_t first, uint32_t second) {
    auto* log = static_cast<HeldLog*>(context);
    log->held = held;
    log->first = first;
    log->second = second;
    return 0x42;
}

void check_held_call() {
    HeldLog log{};
    int marker = 0;
    HeldCallHooks hooks{&log, held_returns};
    const uint32_t got = forward_held_call(&marker, 0x111, 0x222, hooks);
    OA_CHECK(got == 0x42);
    OA_CHECK(log.held == &marker);
    OA_CHECK(log.first == 0x111);
    OA_CHECK(log.second == 0x222);
}

void expect_octant(int32_t dx, int32_t dy, uint32_t move_class, uint32_t want) {
    OA_CHECK(path_octant_from_delta(dx, dy, move_class) == want);
}

void check_octant() {
    expect_octant(0, 0, 0, 5);
    expect_octant(10, 1, 0, 6);
    expect_octant(1, 10, 0, 4);
    expect_octant(-10, -1, 1, 2);
    expect_octant(5, -5, 8, 7);
    expect_octant(100, 10, 0, 6);
    expect_octant(-1, 0, 2, 2);
    expect_octant(0, -1, 3, 0);
    expect_octant(16, 10, 0, 6);
    expect_octant(15, 10, 0, 5);
    expect_octant(51, 10, 1, 6);
    expect_octant(50, 10, 1, 5);
    expect_octant(25, 10, 8, 6);
    expect_octant(24, 10, 8, 5);
    expect_octant(50, 10, 7, 5);
    expect_octant(static_cast<int32_t>(0x80000000u), 0, 0, 4);
}

void check_sift() {
    path_sift_heap_up(nullptr, 0);

    PathHeapNode nodes[7]{};
    const int32_t keys[7] = {9, 8, 7, 6, 1, 4, 3};
    PathHeapNode* heap[7]{};
    for (int index = 0; index < 7; ++index) {
        nodes[index].key = keys[index];
        nodes[index].index = index;
        heap[index] = &nodes[index];
    }
    path_sift_heap_up(heap, 4);
    const int32_t want_keys[7] = {1, 9, 7, 6, 8, 4, 3};
    const int32_t want_index[7] = {0, 1, 2, 3, 4, 5, 6};
    for (int index = 0; index < 7; ++index) {
        OA_CHECK(heap[index]->key == want_keys[index]);
        OA_CHECK(heap[index]->index == want_index[index]);
    }

    PathHeapNode equal_nodes[2]{};
    equal_nodes[0].key = 5;
    equal_nodes[0].index = 0;
    equal_nodes[1].key = 5;
    equal_nodes[1].index = 1;
    PathHeapNode* equal_heap[2] = {&equal_nodes[0], &equal_nodes[1]};
    path_sift_heap_up(equal_heap, 1);
    OA_CHECK(equal_heap[0] == &equal_nodes[0]);
    OA_CHECK(equal_heap[1] == &equal_nodes[1]);
    OA_CHECK(equal_nodes[0].index == 0);
    OA_CHECK(equal_nodes[1].index == 1);

    PathHeapNode ordered[2]{};
    ordered[0].key = 1;
    ordered[0].index = 0;
    ordered[1].key = 9;
    ordered[1].index = 1;
    PathHeapNode* ordered_heap[2] = {&ordered[0], &ordered[1]};
    path_sift_heap_up(ordered_heap, 1);
    OA_CHECK(ordered_heap[0] == &ordered[0]);
    OA_CHECK(ordered[1].index == 1);
}

double clock_seconds(void* context) {
    return *static_cast<const double*>(context);
}

void expect_tail(double seconds, uint32_t size, uint32_t pad) {
    uint8_t bytes[8000];
    std::memset(bytes, 0xab, sizeof bytes);
    TailStore store{bytes, static_cast<uint32_t>(sizeof bytes)};
    TailClockHooks hooks{&seconds, clock_seconds};
    uint8_t* tail = util_alloc_zeroed_tail(store, size, hooks);
    OA_CHECK(tail == bytes + pad);
    for (uint32_t index = 0; index < pad; ++index) {
        OA_CHECK(bytes[index] == 0xab);
    }
    for (uint32_t index = 0; index < size; ++index) {
        OA_CHECK(tail[index] == 0);
    }
    OA_CHECK(tail[size] == 0xab);
}

void check_zeroed_tail() {
    expect_tail(1.5, 4, 3500);
    expect_tail(0.999, 1, 6992);
    expect_tail(0.0, 6, 0);
    expect_tail(-1.0, 2, 2072);
    expect_tail(0.001, 3, 4);
}

struct SoundLog {
    char kinds[8]{};
    int count{};
    int32_t selector{};
    const char* clip{};
    uint32_t handle{};
    uint32_t place_a{};
    uint32_t place_b{};
    const SoundRow* row{};
};

int32_t log_pick(void* context, const SoundRow* row) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'p';
    log->row = row;
    return log->selector;
}

uint32_t log_resolve(void* context, int32_t selector, const char* clip) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'r';
    log->selector = selector;
    log->clip = clip;
    return 0x55;
}

void log_play(void* context, uint32_t handle, uint32_t place_a, uint32_t place_b) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'y';
    log->handle = handle;
    log->place_a = place_a;
    log->place_b = place_b;
}

int32_t pick_choice(void* context, const SoundRow*) {
    return *static_cast<const int32_t*>(context);
}

void check_named_sound() {
    sim_play_weighted_named_sound(-1, "horn", 1, 2, nullptr, {});

    const char* clip = "horn-clip";
    SoundChoice choices[2] = {{clip, 0}, {nullptr, 99}};
    float weights[1] = {1.0f};
    SoundRow rows[2] = {
        {2, 0.5f, "horn", weights, &choices[0]},
        {1, 1.0f, "drum", weights, &choices[1]},
    };
    SoundGroup group{2, rows};
    SoundLog log{};
    log.selector = 0;
    WeightedSoundHooks hooks{&log, log_pick, log_resolve, log_play};
    sim_play_weighted_named_sound(0, "horn", 0x10, 0x20, &group, hooks);
    OA_CHECK(log.count == 3);
    OA_CHECK(std::strcmp(log.kinds, "pry") == 0);
    OA_CHECK(log.row == &rows[0]);
    OA_CHECK(log.clip == clip);
    OA_CHECK(log.selector == 0);
    OA_CHECK(log.handle == 0x55);
    OA_CHECK(log.place_a == 0x10);
    OA_CHECK(log.place_b == 0x20);
    OA_CHECK(choices[0].clip == nullptr);
    OA_CHECK(choices[0].handle == 0x55);

    SoundLog again{};
    again.selector = 0;
    WeightedSoundHooks again_hooks{&again, log_pick, log_resolve, log_play};
    sim_play_weighted_named_sound(0, nullptr, 3, 4, &group, again_hooks);
    OA_CHECK(again.count == 2);
    OA_CHECK(std::strcmp(again.kinds, "py") == 0);
    OA_CHECK(again.row == &rows[0]);
    OA_CHECK(again.handle == 0x55);
    OA_CHECK(again.place_a == 3);
    OA_CHECK(again.place_b == 4);
    OA_CHECK(choices[0].clip == nullptr);

    SoundLog second{};
    second.selector = 1;
    WeightedSoundHooks second_hooks{&second, log_pick, log_resolve, log_play};
    sim_play_weighted_named_sound(0, "drum", 8, 9, &group, second_hooks);
    OA_CHECK(second.count == 2);
    OA_CHECK(std::strcmp(second.kinds, "py") == 0);
    OA_CHECK(second.row == &rows[1]);
    OA_CHECK(second.handle == 99);
    OA_CHECK(second.place_a == 8);
    OA_CHECK(second.place_b == 9);

    SoundLog missed{};
    missed.selector = 0;
    WeightedSoundHooks miss_hooks{&missed, log_pick, log_resolve, log_play};
    sim_play_weighted_named_sound(0, "bell", 1, 2, &group, miss_hooks);
    OA_CHECK(missed.row == &rows[0]);

    SoundRow spelled[2] = {
        {1, 1.0f, "ab", nullptr, &choices[1]},
        {1, 1.0f, "ac", nullptr, &choices[1]},
    };
    SoundGroup letters{2, spelled};
    SoundLog letter{};
    letter.selector = 0;
    WeightedSoundHooks letter_hooks{&letter, log_pick, log_resolve, log_play};
    sim_play_weighted_named_sound(0, "ac", 1, 2, &letters, letter_hooks);
    OA_CHECK(letter.row == &spelled[1]);

    SoundChoice zero_choice{clip, 7};
    SoundRow zero_row{1, 1.0f, "horn", weights, &zero_choice};
    SoundGroup zero_group{1, &zero_row};
    SoundLog resolved{};
    resolved.handle = 0x99;
    resolved.selector = -1;

    struct ZeroPick {
        SoundLog* log{};
        int32_t choice{};
    };

    ZeroPick zero_pick{&resolved, 0};
    auto pick_zero = [](void* context, const SoundRow*) -> int32_t {
        return static_cast<ZeroPick*>(context)->choice;
    };
    auto resolve_zero = [](void* context, int32_t selector, const char*) -> uint32_t {
        auto* pick = static_cast<ZeroPick*>(context);
        pick->log->selector = selector;
        return 0;
    };
    auto play_zero = [](void* context, uint32_t handle, uint32_t place_a, uint32_t place_b) {
        auto* pick = static_cast<ZeroPick*>(context);
        pick->log->handle = handle;
        pick->log->place_a = place_a;
        pick->log->place_b = place_b;
        pick->log->kinds[pick->log->count++] = 'y';
    };
    WeightedSoundHooks zeroed{&zero_pick, pick_zero, resolve_zero, play_zero};
    sim_play_weighted_named_sound(0, "horn", 6, 7, &zero_group, zeroed);
    OA_CHECK(resolved.selector == 0);
    OA_CHECK(resolved.handle == 0);
    OA_CHECK(resolved.place_a == 6);
    OA_CHECK(resolved.place_b == 7);
    OA_CHECK(zero_choice.clip == nullptr);
    OA_CHECK(zero_choice.handle == 0);
}

struct MoveLog {
    char kinds[4]{};
    int count{};
    uint32_t clear_flags{};
    int32_t clear_x{};
    uint32_t link_flags{};
    int16_t link_x{};
    int16_t link_z{};
    int32_t link_pos_x{};
};

void on_clear(void* context, KingdomsUnit* unit) {
    auto* log = static_cast<MoveLog*>(context);
    log->kinds[log->count++] = 'c';
    log->clear_flags = unit->flags;
    log->clear_x = unit->pos_x;
}

void on_link(void* context, KingdomsUnit* unit) {
    auto* log = static_cast<MoveLog*>(context);
    log->kinds[log->count++] = 'l';
    log->link_flags = unit->flags;
    log->link_x = unit->cell[0];
    log->link_z = unit->cell[1];
    log->link_pos_x = unit->pos_x;
}

void expect_move(
    int32_t pos_x,
    int32_t pos_y,
    int32_t pos_z,
    int16_t footprint_x,
    int16_t footprint_z,
    uint32_t occupy,
    int16_t old_x,
    int16_t old_z,
    uint32_t old_flags,
    int16_t cell_x,
    int16_t cell_z,
    uint32_t flags,
    int calls,
    uint32_t link_flags
) {
    KingdomsUnit unit{};
    unit.pos_x = 7;
    unit.cell[0] = old_x;
    unit.cell[1] = old_z;
    unit.footprint_x = footprint_x;
    unit.footprint_z = footprint_z;
    unit.flags = old_flags;
    MoveLog log{};
    CellMoveHooks hooks{&log, on_clear, on_link};
    sim_move_unit_cell(unit, pos_x, pos_y, pos_z, occupy, hooks);
    OA_CHECK(unit.pos_x == pos_x);
    OA_CHECK(unit.pos_y == pos_y);
    OA_CHECK(unit.pos_z == pos_z);
    OA_CHECK(unit.cell[0] == cell_x);
    OA_CHECK(unit.cell[1] == cell_z);
    OA_CHECK(unit.flags == flags);
    OA_CHECK(log.count == calls);
    if (calls == 0) {
        return;
    }
    OA_CHECK(std::strcmp(log.kinds, "cl") == 0);
    OA_CHECK(log.clear_flags == old_flags);
    OA_CHECK(log.clear_x == 7);
    OA_CHECK(log.link_flags == link_flags);
    OA_CHECK(log.link_x == cell_x);
    OA_CHECK(log.link_z == cell_z);
    OA_CHECK(log.link_pos_x == pos_x);
}

void check_move_unit() {
    expect_move(0x100000, 0x20, 0x100000, 1, 1, 1, 0, 0, 0x11, 1, 1, 0x4011, 2, 0x11);
    expect_move(0x100000, 0x20, 0x100000, 1, 1, 1, 1, 1, 0x11, 1, 1, 0x4011, 0, 0);
    expect_move(0x100000, 0x20, 0x200000, 1, 1, 1, 1, 1, 0x4011, 1, 2, 0x4011, 2, 0x4011);
    expect_move(0, 0, 0, 1, 1, 2, 0, 0, 1, 0, 0, 0x4002, 2, 2);
    expect_move(0, 0, 0, 1, 1, 0x101, 0, 0, 1, 0, 0, 0x4001, 2, 1);
    expect_move(-0x80000, 0, -0x80000, 1, 1, 1, 0, 0, 1, -1, -1, 0x4001, 2, 1);
    expect_move(0, 0, 0, 2, 1, 1, -1, 0, 1, -1, 0, 0x4001, 0, 0);
    expect_move(0, 0, 0, -1, 1, 1, 0, 0, 1, 1, 0, 0x4001, 2, 1);
    expect_move(
        0x7fffffff,
        0,
        static_cast<int32_t>(0x80000000u),
        1,
        -1,
        0,
        0,
        0,
        0,
        2047,
        -2047,
        0x4000,
        2,
        0
    );
    expect_move(0x7ffff, 0, 0, 0, 0, 0, 5, 5, 0, 0, 0, 0x4000, 2, 0);
    expect_move(0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0x4001, 2, 1);
    expect_move(0, 0, 0, static_cast<int16_t>(0x8000), 0, 0, 5, 0, 0, 0, 0, 0x4000, 2, 0);

    KingdomsUnit unit{};
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.flags = 0x11;
    sim_move_unit_cell(unit, 0x100000, 0x20, 0x100000, 1, {});
    OA_CHECK(unit.flags == 0x4011);
    OA_CHECK(unit.pos_y == 0x20);
}

#ifndef _WIN32
void call_full_dwords() {
    uint32_t words[2] = {1, 2};
    DwordWords store{words, 2, 2};
    util_resize_dword_vector(store, 3, 9);
}

void call_full_bytes() {
    uint8_t bytes[2] = {1, 2};
    ByteWords store{bytes, 2, 2};
    util_resize_byte_vector(store, 3, 9);
}

void call_full_tail() {
    uint8_t bytes[100];
    TailStore store{bytes, 100};
    double seconds = 1.5;
    TailClockHooks hooks{&seconds, clock_seconds};
    util_alloc_zeroed_tail(store, 1, hooks);
}

void call_unset_clock() {
    uint8_t bytes[16];
    TailStore store{bytes, 16};
    TailClockHooks hooks{};
    util_alloc_zeroed_tail(store, 4, hooks);
}

void call_unset_held() {
    HeldCallHooks hooks{};
    forward_held_call(nullptr, 1, 2, hooks);
}

void call_unset_pick() {
    SoundChoice choice{nullptr, 1};
    SoundRow row{1, 1.0f, "horn", nullptr, &choice};
    SoundGroup group{1, &row};
    sim_play_weighted_named_sound(0, "horn", 1, 2, &group, {});
}

void call_unset_resolve() {
    SoundChoice choice{"clip", 0};
    SoundRow row{1, 1.0f, "horn", nullptr, &choice};
    SoundGroup group{1, &row};
    int32_t picked = 0;
    WeightedSoundHooks hooks{&picked, pick_choice, nullptr, log_play};
    sim_play_weighted_named_sound(0, "horn", 1, 2, &group, hooks);
}

void call_unset_play() {
    SoundChoice choice{nullptr, 4};
    SoundRow row{1, 1.0f, "horn", nullptr, &choice};
    SoundGroup group{1, &row};
    int32_t picked = 0;
    WeightedSoundHooks hooks{&picked, pick_choice, nullptr, nullptr};
    sim_play_weighted_named_sound(0, nullptr, 1, 2, &group, hooks);
}

void call_unset_clear() {
    KingdomsUnit unit{};
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    sim_move_unit_cell(unit, 0x100000, 0, 0x100000, 1, {});
}

void ignore_unit(void*, KingdomsUnit*) {
}

void call_unset_link() {
    KingdomsUnit unit{};
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    CellMoveHooks hooks{nullptr, ignore_unit, nullptr};
    sim_move_unit_cell(unit, 0x100000, 0, 0x100000, 1, hooks);
}

void expect_program_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_ends() {
    expect_program_end("list full: dword words\n", call_full_dwords);
    expect_program_end("list full: byte words\n", call_full_bytes);
    expect_program_end("list full: zeroed tail\n", call_full_tail);
    expect_program_end("not implemented: high resolution clock\n", call_unset_clock);
    expect_program_end("not implemented: held call\n", call_unset_held);
    expect_program_end("not implemented: weighted pick\n", call_unset_pick);
    expect_program_end("not implemented: resolve clip\n", call_unset_resolve);
    expect_program_end("not implemented: positional play\n", call_unset_play);
    expect_program_end("not implemented: clear footprint\n", call_unset_clear);
    expect_program_end("not implemented: link unit\n", call_unset_link);
}
#endif

} // namespace

int main() {
    check_records();
    check_dword_words();
    check_byte_words();
    check_erase();
    check_marked_cells();
    check_held_call();
    check_octant();
    check_sift();
    check_zeroed_tail();
    check_named_sound();
    check_move_unit();
#ifndef _WIN32
    check_ends();
#endif
    return 0;
}
