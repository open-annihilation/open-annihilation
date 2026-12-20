// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, octants, the open-list sift, held calls, word lists, a padded
// tail, a weighted named sound and moving a unit cell.

#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/sim/map.hpp"

#include "oa/kingdoms/sim/map/path_heap.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::map::ByteWords;
using oa::kingdoms::sim::map::DwordWords;
using oa::kingdoms::sim::map::FootprintHooks;
using oa::kingdoms::sim::map::HeldCallHooks;
using oa::kingdoms::sim::map::MapWorld;
using oa::kingdoms::sim::map::MarkedCells;
using oa::kingdoms::sim::map::PathCell;
using oa::kingdoms::sim::map::SearchNode;
using oa::kingdoms::sim::map::SoundChoice;
using oa::kingdoms::sim::map::SoundGroup;
using oa::kingdoms::sim::map::SoundRow;
using oa::kingdoms::sim::map::TailClockHooks;
using oa::kingdoms::sim::map::TailStore;
using oa::kingdoms::sim::map::WeightedSoundHooks;
namespace sound = oa::kingdoms::audio::sound;
using sound::SoundPlayback;
using oa::kingdoms::sim::map::forward_held_call;
using oa::kingdoms::sim::map::path_clear_marked_cells;
using oa::kingdoms::sim::map::path_not_implemented;
using oa::kingdoms::sim::map::path_octant_from_delta;
using oa::kingdoms::sim::map::PathHeap;
using oa::kingdoms::sim::map::PathSearch;
using oa::kingdoms::sim::map::sim_move_unit_cell;
using oa::kingdoms::sim::map::sim_play_weighted_named_sound;
using oa::kingdoms::sim::map::util_alloc_zeroed_tail;
using oa::kingdoms::sim::map::util_erase_byte_span;
using oa::kingdoms::sim::map::util_resize_byte_vector;
using oa::kingdoms::sim::map::util_resize_dword_vector;

void check_records() {
    OA_CHECK(sizeof(PathCell) == 4);
    OA_CHECK(offsetof(PathCell, open) == 0);
    OA_CHECK(offsetof(SearchNode, heap_slot) == 0);
    OA_CHECK(offsetof(SearchNode, key) == 12);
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

    uint32_t exact[4] = {0x10, 0x11, 0, 0};
    DwordWords room{exact, 2, 4};
    util_resize_dword_vector(room, 4, 0x77);
    OA_CHECK(room.count == 4);
    OA_CHECK(exact[0] == 0x10);
    OA_CHECK(exact[1] == 0x11);
    OA_CHECK(exact[2] == 0x77);
    OA_CHECK(exact[3] == 0x77);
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

    uint8_t exact[4] = {0x10, 0x11, 0, 0};
    ByteWords room{exact, 2, 4};
    util_resize_byte_vector(room, 4, 0x77);
    OA_CHECK(room.count == 4);
    OA_CHECK(exact[0] == 0x10);
    OA_CHECK(exact[1] == 0x11);
    OA_CHECK(exact[2] == 0x77);
    OA_CHECK(exact[3] == 0x77);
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

// Reference cases, generated: set thhxntgjxn, 11 cases. Do not edit by hand.
enum PathClearMarkedCellsBuffer : int8_t {
    path_clear_marked_cells_search,
    path_clear_marked_cells_cells,
    path_clear_marked_cells_marks
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathClearMarkedCellsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathClearMarkedCellsCase {
    const char* name{};
    PathClearMarkedCellsRef self{};
    PathClearMarkedCellsRef search_cells{};
    int32_t search_count{};
    PathClearMarkedCellsRef search_marks{};
    uint32_t marks_words[3]{};
    /// Index into path_clear_marked_cells_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PathClearMarkedCellsCase path_clear_marked_cells_cases[] = {
    {"last group, first bits",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     264,
     {path_clear_marked_cells_marks, 0},
     {0u, 3u, 0u},
     0,
     17},
    {"count inside the last eight",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     261,
     {path_clear_marked_cells_marks, 0},
     {0u, 1u, 0u},
     17,
     6},
    {"later bit past a short count",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     261,
     {path_clear_marked_cells_marks, 0},
     {0u, 4u, 0u},
     23,
     6},
    {"full group then last",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     312,
     {path_clear_marked_cells_marks, 0},
     {2147483649u, 65u, 0u},
     29,
     35},
    {"whole first group is the last",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     8,
     {path_clear_marked_cells_marks, 0},
     {1u, 0u, 0u},
     64,
     9},
    {"count inside the first eight",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     5,
     {path_clear_marked_cells_marks, 0},
     {3u, 0u, 0u},
     73,
     11},
    {"no cells",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     0,
     {path_clear_marked_cells_marks, 0},
     {3u, 0u, 0u},
     84,
     1},
    {"negative count",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     -1,
     {path_clear_marked_cells_marks, 0},
     {1u, 0u, 0u},
     85,
     1},
    {"count of one group",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     256,
     {path_clear_marked_cells_marks, 0},
     {2147483648u, 1u, 0u},
     86,
     9},
    {"second full group",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     513,
     {path_clear_marked_cells_marks, 0},
     {0u, 2u, 1u},
     95,
     11},
    {"word past the last group",
     {path_clear_marked_cells_search, 0},
     {path_clear_marked_cells_cells, 0},
     264,
     {path_clear_marked_cells_marks, 0},
     {0u, 0u, 1u},
     106,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathClearMarkedCellsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PathClearMarkedCellsChange path_clear_marked_cells_changes[] = {
    {path_clear_marked_cells_cells, 1024, 0x00}, {path_clear_marked_cells_cells, 1028, 0x00},
    {path_clear_marked_cells_cells, 1032, 0x00}, {path_clear_marked_cells_cells, 1036, 0x00},
    {path_clear_marked_cells_cells, 1040, 0x00}, {path_clear_marked_cells_cells, 1044, 0x00},
    {path_clear_marked_cells_cells, 1048, 0x00}, {path_clear_marked_cells_cells, 1052, 0x00},
    {path_clear_marked_cells_cells, 1056, 0x00}, {path_clear_marked_cells_cells, 1060, 0x00},
    {path_clear_marked_cells_cells, 1064, 0x00}, {path_clear_marked_cells_cells, 1068, 0x00},
    {path_clear_marked_cells_cells, 1072, 0x00}, {path_clear_marked_cells_cells, 1076, 0x00},
    {path_clear_marked_cells_cells, 1080, 0x00}, {path_clear_marked_cells_cells, 1084, 0x00},
    {path_clear_marked_cells_marks, 4, 0x00},    {path_clear_marked_cells_cells, 1024, 0x00},
    {path_clear_marked_cells_cells, 1028, 0x00}, {path_clear_marked_cells_cells, 1032, 0x00},
    {path_clear_marked_cells_cells, 1036, 0x00}, {path_clear_marked_cells_cells, 1040, 0x00},
    {path_clear_marked_cells_marks, 4, 0x00},    {path_clear_marked_cells_cells, 1088, 0x00},
    {path_clear_marked_cells_cells, 1092, 0x00}, {path_clear_marked_cells_cells, 1096, 0x00},
    {path_clear_marked_cells_cells, 1100, 0x00}, {path_clear_marked_cells_cells, 1104, 0x00},
    {path_clear_marked_cells_marks, 4, 0x00},    {path_clear_marked_cells_cells, 0, 0x00},
    {path_clear_marked_cells_cells, 4, 0x00},    {path_clear_marked_cells_cells, 8, 0x00},
    {path_clear_marked_cells_cells, 12, 0x00},   {path_clear_marked_cells_cells, 16, 0x00},
    {path_clear_marked_cells_cells, 20, 0x00},   {path_clear_marked_cells_cells, 24, 0x00},
    {path_clear_marked_cells_cells, 28, 0x00},   {path_clear_marked_cells_cells, 992, 0x00},
    {path_clear_marked_cells_cells, 996, 0x00},  {path_clear_marked_cells_cells, 1000, 0x00},
    {path_clear_marked_cells_cells, 1004, 0x00}, {path_clear_marked_cells_cells, 1008, 0x00},
    {path_clear_marked_cells_cells, 1012, 0x00}, {path_clear_marked_cells_cells, 1016, 0x00},
    {path_clear_marked_cells_cells, 1020, 0x00}, {path_clear_marked_cells_cells, 1024, 0x00},
    {path_clear_marked_cells_cells, 1028, 0x00}, {path_clear_marked_cells_cells, 1032, 0x00},
    {path_clear_marked_cells_cells, 1036, 0x00}, {path_clear_marked_cells_cells, 1040, 0x00},
    {path_clear_marked_cells_cells, 1044, 0x00}, {path_clear_marked_cells_cells, 1048, 0x00},
    {path_clear_marked_cells_cells, 1052, 0x00}, {path_clear_marked_cells_cells, 1216, 0x00},
    {path_clear_marked_cells_cells, 1220, 0x00}, {path_clear_marked_cells_cells, 1224, 0x00},
    {path_clear_marked_cells_cells, 1228, 0x00}, {path_clear_marked_cells_cells, 1232, 0x00},
    {path_clear_marked_cells_cells, 1236, 0x00}, {path_clear_marked_cells_cells, 1240, 0x00},
    {path_clear_marked_cells_cells, 1244, 0x00}, {path_clear_marked_cells_marks, 0, 0x00},
    {path_clear_marked_cells_marks, 3, 0x00},    {path_clear_marked_cells_marks, 4, 0x00},
    {path_clear_marked_cells_cells, 0, 0x00},    {path_clear_marked_cells_cells, 4, 0x00},
    {path_clear_marked_cells_cells, 8, 0x00},    {path_clear_marked_cells_cells, 12, 0x00},
    {path_clear_marked_cells_cells, 16, 0x00},   {path_clear_marked_cells_cells, 20, 0x00},
    {path_clear_marked_cells_cells, 24, 0x00},   {path_clear_marked_cells_cells, 28, 0x00},
    {path_clear_marked_cells_marks, 0, 0x00},    {path_clear_marked_cells_cells, 0, 0x00},
    {path_clear_marked_cells_cells, 4, 0x00},    {path_clear_marked_cells_cells, 8, 0x00},
    {path_clear_marked_cells_cells, 12, 0x00},   {path_clear_marked_cells_cells, 16, 0x00},
    {path_clear_marked_cells_cells, 32, 0x00},   {path_clear_marked_cells_cells, 36, 0x00},
    {path_clear_marked_cells_cells, 40, 0x00},   {path_clear_marked_cells_cells, 44, 0x00},
    {path_clear_marked_cells_cells, 48, 0x00},   {path_clear_marked_cells_marks, 0, 0x00},
    {path_clear_marked_cells_marks, 0, 0x00},    {path_clear_marked_cells_marks, 0, 0x00},
    {path_clear_marked_cells_cells, 992, 0x00},  {path_clear_marked_cells_cells, 996, 0x00},
    {path_clear_marked_cells_cells, 1000, 0x00}, {path_clear_marked_cells_cells, 1004, 0x00},
    {path_clear_marked_cells_cells, 1008, 0x00}, {path_clear_marked_cells_cells, 1012, 0x00},
    {path_clear_marked_cells_cells, 1016, 0x00}, {path_clear_marked_cells_cells, 1020, 0x00},
    {path_clear_marked_cells_marks, 3, 0x00},    {path_clear_marked_cells_cells, 1056, 0x00},
    {path_clear_marked_cells_cells, 1060, 0x00}, {path_clear_marked_cells_cells, 1064, 0x00},
    {path_clear_marked_cells_cells, 1068, 0x00}, {path_clear_marked_cells_cells, 1072, 0x00},
    {path_clear_marked_cells_cells, 1076, 0x00}, {path_clear_marked_cells_cells, 1080, 0x00},
    {path_clear_marked_cells_cells, 1084, 0x00}, {path_clear_marked_cells_cells, 2048, 0x00},
    {path_clear_marked_cells_marks, 4, 0x00},    {path_clear_marked_cells_marks, 8, 0x00},
};
// End of reference cases thhxntgjxn.

/// Clears the cells of each recorded case and holds every byte of the cells and the
/// marks to what the game left there.
void check_clear_cases() {
    constexpr PathCell filled{0xee, {0xee, 0xee, 0xee}};
    for (const auto& given : path_clear_marked_cells_cases) {
        PathCell cells[520];
        std::fill(std::begin(cells), std::end(cells), filled);
        uint32_t marks[3]{};
        uint8_t want_cells[sizeof cells];
        uint8_t want_marks[sizeof marks];
        std::memcpy(marks, given.marks_words, sizeof marks);
        std::memcpy(want_cells, cells, sizeof cells);
        std::memcpy(want_marks, marks, sizeof marks);
        for (uint32_t row = 0; row < given.change_count; ++row) {
            const auto& change = path_clear_marked_cells_changes[given.first_change + row];
            auto* want = change.buffer == path_clear_marked_cells_cells ? want_cells : want_marks;
            want[change.offset] = change.value;
        }
        MarkedCells path{cells, given.search_count, marks};
        path_clear_marked_cells(path);
        OA_CHECK(std::memcmp(cells, want_cells, sizeof cells) == 0);
        OA_CHECK(std::memcmp(marks, want_marks, sizeof marks) == 0);
    }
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
    return 0x12345678;
}

void check_held_call() {
    HeldLog log{};
    int marker = 0;
    HeldCallHooks hooks{&log, held_returns};
    const uint32_t got = forward_held_call(&marker, 0x111, 0x222, hooks);
    OA_CHECK(got == 0x12345678);
    OA_CHECK(log.held == &marker);
    OA_CHECK(log.first == 0x111);
    OA_CHECK(log.second == 0x222);
}

// Reference cases, generated: set pmmpxwsnxw, 69 cases. Do not edit by hand.
struct PathOctantCase {
    const char* name{};
    int32_t dx{};
    int32_t dy{};
    uint32_t move_class{};
    uint32_t result{};
};

inline constexpr PathOctantCase path_octant_cases[] = {
    {"case 0", 0, 0, 0u, 5u},
    {"case 1", 10, 1, 0u, 6u},
    {"case 2", 1, 10, 0u, 4u},
    {"case 3", -10, -1, 1u, 2u},
    {"case 4", 5, -5, 8u, 7u},
    {"case 5", 100, 10, 0u, 6u},
    {"case 6", -1, 0, 2u, 2u},
    {"case 7", 0, -1, 3u, 0u},
    {"case 8", 16, 10, 0u, 6u},
    {"case 9", 15, 10, 0u, 5u},
    {"case 10", 51, 10, 1u, 6u},
    {"case 11", 50, 10, 1u, 5u},
    {"case 12", 25, 10, 8u, 6u},
    {"case 13", 24, 10, 8u, 5u},
    {"case 14", 50, 10, 7u, 5u},
    {"case 15", (-2147483647 - 1), 0, 0u, 4u},
    {"case 16", 16, 10, 2147483648u, 5u},
    {"case 17", 25, 10, 4294967295u, 6u},
    {"case 18", 15, -10, 0u, 7u},
    {"case 19", 16, -10, 0u, 6u},
    {"case 20", 10, -15, 0u, 7u},
    {"case 21", 10, -16, 0u, 0u},
    {"case 22", -10, 15, 0u, 3u},
    {"case 23", -10, 16, 0u, 4u},
    {"case 24", -15, -10, 0u, 1u},
    {"case 25", -16, -10, 0u, 2u},
    {"case 26", -10, -15, 0u, 1u},
    {"case 27", -10, -16, 0u, 0u},
    {"case 28", -1, -10, 0u, 0u},
    {"seed 20261213 case 0", 32767, -506895863, 348u, 6u},
    {"seed 20261213 case 1", -1746127770, 88487408, 4294967124u, 4u},
    {"seed 20261213 case 2", -365, 1, 3197169983u, 2u},
    {"seed 20261213 case 3", -535605930, 1508219578, 154726949u, 3u},
    {"seed 20261213 case 4", -2, 0, 596u, 2u},
    {"seed 20261213 case 5", 1788028980, 3, 0u, 6u},
    {"seed 20261213 case 6", 1796717622, 3, 2183130768u, 6u},
    {"seed 20261213 case 7", 1, -20, 4018362839u, 0u},
    {"seed 20261213 case 8", -1895942146, -592, 39424398u, 2u},
    {"seed 20261213 case 9", 283475949, 217, 3887196948u, 4u},
    {"seed 20261213 case 10", 8, 1073741823, 1079122943u, 6u},
    {"seed 20261213 case 11", -112, 190, 145u, 3u},
    {"seed 20261213 case 12", 1134736908, -1123928670, 2123676023u, 7u},
    {"seed 20261213 case 13", 321722336, 458999112, 4156649282u, 6u},
    {"seed 20261213 case 14", -221, 1979906841, 2u, 2u},
    {"seed 20261213 case 15", 2, 8, 4294966842u, 4u},
    {"seed 20261213 case 16", 449408526, 1846092003, 4294966883u, 4u},
    {"seed 20261213 case 17", 169, -818514725, 2147483649u, 6u},
    {"seed 20261213 case 18", 1009531260, -235, 576921181u, 6u},
    {"seed 20261213 case 19", 3, -1703904495, 3934163838u, 6u},
    {"seed 20261213 case 20", -1311691707, 32767, 4017415468u, 2u},
    {"seed 20261213 case 21", -346, 1796430472, 65535u, 4u},
    {"seed 20261213 case 22", -566763342, 1868400244, 3u, 2u},
    {"seed 20261213 case 23", -567, -1910255357, 4294967294u, 2u},
    {"seed 20261213 case 24", 32767, -183, 32768u, 6u},
    {"seed 20261213 case 25", 438, -345, 3913925424u, 7u},
    {"seed 20261213 case 26", 872355030, 65535, 2505232151u, 6u},
    {"seed 20261213 case 27", -229876922, 364362898, 2130648683u, 3u},
    {"seed 20261213 case 28", 527340867, 65535, 2147483649u, 6u},
    {"seed 20261213 case 29", 1431752040, 2, 4294966889u, 6u},
    {"seed 20261213 case 30", -1, -358874220, 4294966717u, 1u},
    {"seed 20261213 case 31", 2014798686, -211, 2u, 7u},
    {"seed 20261213 case 32", 1073741823, 383, 188302156u, 6u},
    {"seed 20261213 case 33", 2147483647, 0, 112u, 4u},
    {"seed 20261213 case 34", 1209928163, 255, 1235956294u, 4u},
    {"seed 20261213 case 35", -447, 2, 256u, 2u},
    {"seed 20261213 case 36", 814793061, 2004865629, 1579320898u, 4u},
    {"seed 20261213 case 37", -2113502507, -60983248, 2437715836u, 0u},
    {"seed 20261213 case 38", 444959191, 4, 2147483647u, 6u},
    {"seed 20261213 case 39", -1417573665, 1761167793, 4u, 2u},
};
// End of reference cases pmmpxwsnxw.

void check_octant() {
    for (const PathOctantCase& item : path_octant_cases) {
        OA_CHECK(path_octant_from_delta(item.dx, item.dy, item.move_class) == item.result);
    }
}

void check_sift() {
    PathSearch search{};
    PathHeap({search, {}, {}}).path_sift_heap_up(0);

    SearchNode nodes[7]{};
    const int32_t keys[7] = {9, 8, 7, 6, 1, 4, 3};
    int32_t heap[7]{};
    for (int index = 0; index < 7; ++index) {
        nodes[index].key = keys[index];
        nodes[index].heap_slot = index;
        heap[index] = index;
    }
    PathHeap({search, nodes, heap}).path_sift_heap_up(4);
    const int32_t want_keys[7] = {1, 9, 7, 6, 8, 4, 3};
    const int32_t want_index[7] = {0, 1, 2, 3, 4, 5, 6};
    for (int index = 0; index < 7; ++index) {
        OA_CHECK(nodes[heap[index]].key == want_keys[index]);
        OA_CHECK(nodes[heap[index]].heap_slot == want_index[index]);
    }

    SearchNode equal_nodes[2]{};
    equal_nodes[0].key = 5;
    equal_nodes[0].heap_slot = 0;
    equal_nodes[1].key = 5;
    equal_nodes[1].heap_slot = 1;
    int32_t equal_heap[2] = {0, 1};
    PathHeap({search, equal_nodes, equal_heap}).path_sift_heap_up(1);
    OA_CHECK(equal_heap[0] == 0);
    OA_CHECK(equal_heap[1] == 1);
    OA_CHECK(equal_nodes[0].heap_slot == 0);
    OA_CHECK(equal_nodes[1].heap_slot == 1);

    SearchNode ordered[2]{};
    ordered[0].key = 1;
    ordered[0].heap_slot = 0;
    ordered[1].key = 9;
    ordered[1].heap_slot = 1;
    int32_t ordered_heap[2] = {0, 1};
    PathHeap({search, ordered, ordered_heap}).path_sift_heap_up(1);
    OA_CHECK(ordered_heap[0] == 0);
    OA_CHECK(ordered[1].heap_slot == 1);

    struct SiftCase {
        int32_t before[7];
        int32_t after[7];
        int32_t from[7];
    };

    const SiftCase cases[] = {
        {{2, 9, 8, 6, 1, 4, 0}, {0, 9, 2, 6, 1, 4, 8}, {6, 1, 0, 3, 4, 5, 2}},
        {{3, 9, 8, 6, 1, 4, 3}, {3, 9, 3, 6, 1, 4, 8}, {0, 1, 6, 3, 4, 5, 2}},
        {{-5, 9, 8, 6, 1, 4, 3}, {-5, 9, 3, 6, 1, 4, 8}, {0, 1, 6, 3, 4, 5, 2}},
        {{-5, 9, -2, 6, 1, 4, -3}, {-5, 9, -3, 6, 1, 4, -2}, {0, 1, 6, 3, 4, 5, 2}},
        {{0, 9, 5, 6, 1, 4, -3}, {-3, 9, 0, 6, 1, 4, 5}, {6, 1, 0, 3, 4, 5, 2}},
    };
    for (const SiftCase& item : cases) {
        SearchNode more[7]{};
        int32_t line[7]{};
        for (int index = 0; index < 7; ++index) {
            more[index].key = item.before[index];
            more[index].heap_slot = index;
            line[index] = index;
        }
        PathHeap({search, more, line}).path_sift_heap_up(6);
        for (int index = 0; index < 7; ++index) {
            OA_CHECK(more[line[index]].key == item.after[index]);
            OA_CHECK(line[index] == item.from[index]);
            OA_CHECK(more[line[index]].heap_slot == index);
        }
    }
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

void check_exact_tail() {
    uint8_t bytes[3504];
    std::memset(bytes, 0xab, sizeof bytes);
    TailStore store{bytes, static_cast<uint32_t>(sizeof bytes)};
    double seconds = 1.5;
    TailClockHooks hooks{&seconds, clock_seconds};
    uint8_t* tail = util_alloc_zeroed_tail(store, 4, hooks);
    OA_CHECK(tail == bytes + 3500);
    OA_CHECK(tail[0] == 0);
    OA_CHECK(tail[3] == 0);
    OA_CHECK(bytes[3499] == 0xab);
}

void check_zeroed_tail() {
    check_exact_tail();
    expect_tail(1.5, 4, 3500);
    expect_tail(0.999, 1, 6992);
    expect_tail(0.0, 6, 0);
    expect_tail(-1.0, 2, 2072);
    expect_tail(0.001, 3, 4);
}

struct SoundLog {
    char kinds[8]{};
    int count{};
    int32_t picked{};
    int32_t resolved{2};
    const SoundRow* row{};
    const char* first{"unset"};
    const char* second{};
    uint32_t sample{};
    int32_t volume{};
    int32_t priority{};
    int32_t pan{};
    uint8_t flag{0xff};
    int32_t played_index{-1};
    int32_t played_priority{};
    const sound::SoundPlace* played_place{};
    const SoundPlayback* played_playback{};
};

int32_t log_pick(void* context, const SoundRow* row) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'p';
    log->row = row;
    return log->picked;
}

int32_t log_resolve(void* context, const char* first, const char* second) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'r';
    log->first = first;
    log->second = second;
    return log->resolved;
}

int32_t log_sample(
    void* context, uint32_t sample, int32_t volume, int32_t priority, int32_t pan, uint8_t flag
) {
    auto* log = static_cast<SoundLog*>(context);
    log->kinds[log->count++] = 'y';
    log->sample = sample;
    log->volume = volume;
    log->priority = priority;
    log->pan = pan;
    log->flag = flag;
    return 9;
}

/// Records what the routine passed, then plays it as the sound module does.
void log_play(
    void* context,
    int32_t sound_index,
    int32_t priority,
    const sound::SoundPlace& place,
    const SoundPlayback& playback
) {
    auto* log = static_cast<SoundLog*>(context);
    log->played_index = sound_index;
    log->played_priority = priority;
    log->played_place = &place;
    log->played_playback = &playback;
    static_cast<void>(sound::audio_play_positional(
        playback.game,
        playback.settings,
        playback.gate,
        playback.state,
        place,
        sound_index,
        priority,
        playback.view,
        playback.plots,
        playback.sight,
        playback.los,
        playback.hooks
    ));
}

int32_t pick_choice(void* context, const SoundRow*) {
    return *static_cast<const int32_t*>(context);
}

struct SoundScene {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    oa::kingdoms::KingdomsMatchSettings settings{};
    sound::SoundGate gate{1, 1};
    sound::PlaybackState state{};
    sound::SoundPlace place{100 << 16, 0, 200 << 16};
    oa::kingdoms::sim::map::MapPlot plots[7 * 13]{};
    uint16_t sight[64]{};
    uint8_t los[64]{};
    sound::PlaybackHooks playback_hooks{};
    SoundLog log{};

    SoundScene() {
        game->view_x = 100;
        game->view_y = 200;
        game->periodic_seat = 0;
        game->players[0].los_pitch = 8;
        game->players[0].los_rows = 8;
        game->sound_count = 8;
        game->sound_handle[0] = 0x44;
        game->sound_handle[2] = 0x55;
        game->sound_handle[3] = 0x66;
        sight[51] = 1;
        los[51] = 1;
        playback_hooks.context = &log;
        game->map_tiles_x = 7;
        game->map_tiles_y = 13;
        playback_hooks.play_sample = log_sample;
    }

    WeightedSoundHooks hooks() { return WeightedSoundHooks{&log, log_pick, log_resolve, log_play}; }

    SoundPlayback playback() {
        return SoundPlayback{
            *game,
            settings,
            gate,
            state,
            sound::ViewCells{40, 30},
            plots,
            sight,
            los,
            playback_hooks
        };
    }

    void play(int32_t group, const char* name, const SoundGroup* groups) {
        const SoundPlayback record = playback();
        sim_play_weighted_named_sound(group, name, 4, place, groups, hooks(), record);
        if (log.played_index >= 0) {
            OA_CHECK(log.played_priority == 4);
            OA_CHECK(log.played_place == &place);
            OA_CHECK(log.played_playback == &record);
        }
    }
};

void expect_played(const SoundLog& log, uint32_t sample) {
    OA_CHECK(log.played_priority == 4);
    OA_CHECK(log.sample == sample);
    OA_CHECK(log.volume == 127);
    OA_CHECK(log.pan == 32);
    OA_CHECK(log.priority == 4);
    OA_CHECK(log.flag == 0);
}

void check_named_sound() {
    {
        SoundScene scene;
        scene.play(-1, "horn", nullptr);
        OA_CHECK(scene.log.count == 0);
    }

    const char* clip = "horn-clip";
    SoundChoice choices[2] = {{clip, 0}, {nullptr, 3}};
    float weights[1] = {1.0f};
    SoundRow rows[2] = {
        {2, 0.5f, "horn", weights, &choices[0]},
        {1, 1.0f, "drum", weights, &choices[1]},
    };
    SoundGroup group{0, 2, rows};

    SoundScene scene;
    scene.play(0, "horn", &group);
    OA_CHECK(scene.log.count == 3);
    OA_CHECK(std::strcmp(scene.log.kinds, "pry") == 0);
    OA_CHECK(scene.log.row == &rows[0]);
    OA_CHECK(scene.log.first == nullptr);
    OA_CHECK(scene.log.second == clip);
    expect_played(scene.log, 0x55);
    OA_CHECK(choices[0].clip == nullptr);
    OA_CHECK(choices[0].sound_index == 2);

    SoundScene again;
    again.play(0, nullptr, &group);
    OA_CHECK(again.log.count == 2);
    OA_CHECK(std::strcmp(again.log.kinds, "py") == 0);
    OA_CHECK(again.log.row == &rows[0]);
    expect_played(again.log, 0x55);
    OA_CHECK(choices[0].clip == nullptr);

    SoundScene second;
    second.play(0, "drum", &group);
    OA_CHECK(second.log.count == 2);
    OA_CHECK(std::strcmp(second.log.kinds, "py") == 0);
    OA_CHECK(second.log.row == &rows[1]);
    expect_played(second.log, 0x66);

    SoundScene missed;
    missed.play(0, "bell", &group);
    OA_CHECK(missed.log.row == &rows[0]);

    SoundRow spelled[2] = {
        {1, 1.0f, "ab", nullptr, &choices[1]},
        {1, 1.0f, "ac", nullptr, &choices[1]},
    };
    SoundGroup letters{0, 2, spelled};
    SoundScene letter;
    letter.play(0, "ac", &letters);
    OA_CHECK(letter.log.row == &spelled[1]);

    SoundChoice zero_choice{clip, 7};
    SoundRow zero_row{1, 1.0f, "horn", weights, &zero_choice};
    SoundGroup zero_group{0, 1, &zero_row};
    SoundScene resolved;
    resolved.log.resolved = 0;
    resolved.play(0, "horn", &zero_group);
    OA_CHECK(std::strcmp(resolved.log.kinds, "pry") == 0);
    expect_played(resolved.log, 0x44);
    OA_CHECK(zero_choice.clip == nullptr);
    OA_CHECK(zero_choice.sound_index == 0);

    SoundChoice pick_one[2] = {{nullptr, 2}, {nullptr, 3}};
    SoundRow pick_row{2, 1.0f, "horn", weights, pick_one};
    SoundGroup pick_group{0, 1, &pick_row};
    SoundScene picked;
    picked.log.picked = 1;
    picked.play(0, "horn", &pick_group);
    expect_played(picked.log, 0x66);
}

struct MoveLog {
    char kinds[4]{};
    int count{};
    uint32_t grid_word{};
    uint32_t clear_flags{};
    uint32_t link_flags{};
    int16_t link_x{};
    int16_t link_z{};
    int32_t link_pos_x{};
};

uint32_t* on_grid(void* context, KingdomsUnit&) {
    return &static_cast<MoveLog*>(context)->grid_word;
}

void on_stamp(void* context, KingdomsUnit& unit) {
    auto* log = static_cast<MoveLog*>(context);
    log->kinds[log->count++] = 'c';
    log->clear_flags = unit.flags;
}

void on_retarget(void* context, KingdomsUnit& unit, uint32_t) {
    auto* log = static_cast<MoveLog*>(context);
    log->kinds[log->count++] = 'l';
    log->link_flags = unit.flags;
    log->link_x = unit.cell[0];
    log->link_z = unit.cell[1];
    log->link_pos_x = unit.pos_x;
}

constexpr int32_t altitude_limit = 0x1000;

/// A map with no cells: every footprint is off it, so the link only retargets
/// the grid word and the clear skips its walk when the grid word is the limit.
struct MoveScene {
    std::unique_ptr<oa::kingdoms::KingdomsGame> game{
        std::make_unique<oa::kingdoms::KingdomsGame>()
    };
    MapWorld world{};
    MoveLog log{};
    FootprintHooks hooks{};

    MoveScene() {
        game->map_tiles_x = 0;
        game->map_tiles_y = 0;
        game->altitude_limit = altitude_limit;
        world.game = game.get();
        log.grid_word = static_cast<uint32_t>(altitude_limit);
        hooks.context = &log;
        hooks.grid_link = on_grid;
        hooks.stamp_class_grids = on_stamp;
        hooks.retarget_grid_link = on_retarget;
    }
};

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
    uint32_t link_flags,
    uint32_t clear_flags = 0xffffffffu
) {
    KingdomsUnit unit{};
    unit.pos_x = 7;
    unit.cell[0] = old_x;
    unit.cell[1] = old_z;
    unit.footprint_x = footprint_x;
    unit.footprint_z = footprint_z;
    unit.flags = old_flags;
    MoveScene scene;
    sim_move_unit_cell(unit, pos_x, pos_y, pos_z, occupy, scene.world, scene.hooks);
    OA_CHECK(unit.pos_x == pos_x);
    OA_CHECK(unit.pos_y == pos_y);
    OA_CHECK(unit.pos_z == pos_z);
    OA_CHECK(unit.cell[0] == cell_x);
    OA_CHECK(unit.cell[1] == cell_z);
    OA_CHECK(unit.flags == flags);
    OA_CHECK(scene.log.count == calls);
    if (calls == 0) {
        return;
    }
    OA_CHECK(std::strcmp(scene.log.kinds, "cl") == 0);
    OA_CHECK(scene.log.clear_flags == (clear_flags == 0xffffffffu ? old_flags : clear_flags));
    OA_CHECK(scene.log.link_flags == link_flags);
    OA_CHECK(scene.log.link_x == cell_x);
    OA_CHECK(scene.log.link_z == cell_z);
    OA_CHECK(scene.log.link_pos_x == pos_x);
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

    expect_move(0x100000, 0x20, 0x100000, 1, 1, 1, 1, 1, 0x15, 1, 1, 0x4015, 0, 0);
    expect_move(0x100000, 0x20, 0x100000, 1, 1, 2, 1, 1, 0x14, 1, 1, 0x4016, 2, 0x16);
    expect_move(0x100000, 0x20, 0x100000, 1, 1, 5, 1, 1, 0x15, 1, 1, 0x4015, 2, 0x15);
    expect_move(0x100000, 0x20, 0x100000, 1, 1, 2, 1, 1, 0x800011, 1, 1, 0x4012, 2, 0x12, 0x11);

    KingdomsUnit unit{};
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.flags = 0x11;
    MoveScene scene;
    sim_move_unit_cell(unit, 0x100000, 0x20, 0x100000, 1, scene.world, {});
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
    SoundGroup group{0, 1, &row};
    SoundScene scene;
    sim_play_weighted_named_sound(
        0, "horn", 4, scene.place, &group, WeightedSoundHooks{}, scene.playback()
    );
}

void call_unset_resolve() {
    SoundChoice choice{"clip", 0};
    SoundRow row{1, 1.0f, "horn", nullptr, &choice};
    SoundGroup group{0, 1, &row};
    int32_t picked = 0;
    SoundScene scene;
    WeightedSoundHooks hooks{&picked, pick_choice, nullptr};
    sim_play_weighted_named_sound(0, "horn", 4, scene.place, &group, hooks, scene.playback());
}

void call_unset_play() {
    SoundChoice choice{nullptr, 1};
    SoundRow row{1, 1.0f, "horn", nullptr, &choice};
    SoundGroup group{0, 1, &row};
    int32_t picked = 0;
    SoundScene scene;
    WeightedSoundHooks hooks{&picked, pick_choice, nullptr, nullptr};
    sim_play_weighted_named_sound(0, "horn", 4, scene.place, &group, hooks, scene.playback());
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
}
#endif

} // namespace

int main() {
    check_records();
    check_dword_words();
    check_byte_words();
    check_erase();
    check_marked_cells();
    check_clear_cases();
    check_held_call();
    check_octant();
    check_sift();
    check_zeroed_tail();
    check_named_sound();
    check_move_unit();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
