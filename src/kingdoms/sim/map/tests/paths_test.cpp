// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path marks, octants, the open-list sift, held calls, word lists, a padded tail and moving a
// unit cell.

#include "oa/kingdoms/audio/sound/playback.hpp"
#include "oa/kingdoms/sim/map.hpp"

#include "oa/kingdoms/sim/map/path_heap.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>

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
using oa::kingdoms::sim::map::TailClockHooks;
using oa::kingdoms::sim::map::TailStore;
using oa::kingdoms::sim::map::forward_held_call;
using oa::kingdoms::sim::map::path_clear_marked_cells;
using oa::kingdoms::sim::map::path_octant_from_delta;
using oa::kingdoms::sim::map::PathHeap;
using oa::kingdoms::sim::map::PathSearch;
using oa::kingdoms::sim::map::sim_move_unit_cell;
using oa::kingdoms::sim::map::util_alloc_zeroed_tail;
using oa::kingdoms::sim::map::util_erase_byte_span;
using oa::kingdoms::sim::map::util_resize_byte_vector;
using oa::kingdoms::sim::map::util_resize_dword_vector;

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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/map/tests/cases/paths_test.txt"
};

enum PathClearMarkedCellsBuffer : int8_t {
    path_clear_marked_cells_search,
    path_clear_marked_cells_cells,
    path_clear_marked_cells_marks
};

struct PathClearMarkedCellsCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref search_cells{};
    int32_t search_count{};
    oa::test::Ref search_marks{};
    uint32_t marks_words[3]{};
    /// Index into path_clear_marked_cells_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& path_clear_marked_cells_cases =
    reference_file.cases<PathClearMarkedCellsCase, 11>("path_clear_marked_cells");
inline const auto& path_clear_marked_cells_changes =
    reference_file.changes<106>("path_clear_marked_cells");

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

struct PathOctantCase {
    const char* name{};
    int32_t dx{};
    int32_t dy{};
    uint32_t move_class{};
    uint32_t result{};
};

inline const auto& path_octant_cases = reference_file.cases<PathOctantCase, 69>("path_octant");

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

void check_ends() {
    oa::test::expect_abort("list full: dword words\n", call_full_dwords);
    oa::test::expect_abort("list full: byte words\n", call_full_bytes);
    oa::test::expect_abort("list full: zeroed tail\n", call_full_tail);
    oa::test::expect_not_implemented("high resolution clock", call_unset_clock);
    oa::test::expect_not_implemented("held call", call_unset_held);
}

} // namespace

int main() {
    check_dword_words();
    check_byte_words();
    check_erase();
    check_marked_cells();
    check_clear_cases();
    check_held_call();
    check_octant();
    check_sift();
    check_zeroed_tail();
    check_move_unit();
    check_ends();
    return oa::test::check_exit_status();
}
