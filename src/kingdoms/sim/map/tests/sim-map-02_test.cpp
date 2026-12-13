// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat search lists, the sight bit, a cell search, the search grid, the sea
// level and the shroud tint, against hand-built match state.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::map::ListHead;
using oa::kingdoms::sim::map::Search;
using oa::kingdoms::sim::map::SearchCell;
using oa::kingdoms::sim::map::SearchHooks;
using oa::kingdoms::sim::map::SearchNode;
using oa::kingdoms::sim::map::SeatSearch;
using oa::kingdoms::sim::map::SightWindow;
using oa::kingdoms::sim::map::map_command_set_sea_level;
using oa::kingdoms::sim::map::map_init_seat_search_state;
using oa::kingdoms::sim::map::map_set_tint_rgb;
using oa::kingdoms::sim::map::map_sight_bit_set;
using oa::kingdoms::sim::map::path_alloc_search_grid;
using oa::kingdoms::sim::map::path_seed_search_node;
using oa::kingdoms::sim::map::path_step_cell_search;
using oa::kingdoms::sim::map::search_not_implemented;
using oa::kingdoms::sim::visibility::Shroud;

struct Trace {
    int32_t distance = 5;
    uint32_t pass = 4;
    std::vector<std::tuple<int32_t, int32_t, int32_t>> passes;
    std::vector<uint32_t> mover_flags;
    std::vector<uint32_t> walks;
    int clears = 0;
    std::vector<std::pair<int32_t, int32_t>> closes;
    int allocs = 0;
    std::vector<std::string> calls;
    int32_t token_count = 0;
    int32_t tokens[4] = {};
    int32_t fallback_seen = -1;
    std::vector<int32_t> token_index;
    int32_t pending_at_patrol = -1;
    int32_t pending_at_rows = -1;
    int32_t marks_at_rows = -1;
};

uint32_t held_distance(void* context, void*, uint32_t, uint32_t) {
    return static_cast<uint32_t>(static_cast<Trace*>(context)->distance);
}

uint32_t pass_of(void* context, Search&, int32_t x, int32_t y, int32_t direction) {
    auto* trace = static_cast<Trace*>(context);
    trace->passes.emplace_back(x, y, direction);
    return trace->pass;
}

void mark_mover(void* context, Search&, uint32_t flag) {
    auto* trace = static_cast<Trace*>(context);
    trace->calls.emplace_back("mover");
    trace->mover_flags.push_back(flag);
}

void walk_path(void* context, Search&, uint32_t flag) {
    static_cast<Trace*>(context)->walks.push_back(flag);
}

void clear_path(void* context, Search& search) {
    auto* trace = static_cast<Trace*>(context);
    trace->clears += 1;
    search.unit_base = 0;
    search.path_tag = 0;
}

void close_waypoints(void* context, Search&, int32_t first, int32_t second) {
    static_cast<Trace*>(context)->closes.emplace_back(first, second);
}

int32_t alloc_node(void* context, Search& search, SearchNode* nodes, int32_t node_count) {
    auto* trace = static_cast<Trace*>(context);
    trace->allocs += 1;
    if (search.free_head == -1) {
        const int32_t index = search.bump;
        search.bump += 1;
        return index;
    }
    const int32_t index = search.free_head;
    if (index >= 0 && index < node_count) {
        search.free_head = nodes[index].link;
    }
    return index;
}

void seed_patrol(void* context, SeatSearch& seat) {
    auto* trace = static_cast<Trace*>(context);
    trace->calls.emplace_back("patrol");
    trace->pending_at_patrol = seat.pending;
    seat.patrol_a = 11;
    seat.patrol_b = 22;
    seat.patrol_c = 33;
    seat.patrol_d = 44;
    seat.patrol_six = 6;
    seat.patrol_e = 55;
    seat.patrol_f = 66;
    seat.patrol_g = 77;
    seat.patrol_h = 88;
    seat.patrol_nine = 9;
}

void fill_rows(void* context, SeatSearch& seat) {
    auto* trace = static_cast<Trace*>(context);
    trace->calls.emplace_back("rows");
    trace->pending_at_rows = seat.pending;
    trace->marks_at_rows = seat.marks.count;
}

int32_t token_int(void* context, int32_t index, int32_t fallback) {
    auto* trace = static_cast<Trace*>(context);
    trace->token_index.push_back(index);
    trace->fallback_seen = fallback;
    if (index < 0 || index >= trace->token_count) {
        return fallback;
    }
    return trace->tokens[index];
}

/// Fills every byte, including padding the records do not name.
void paint(void* dest, std::size_t bytes) {
    auto* cursor = static_cast<unsigned char*>(dest);
    for (std::size_t index = 0; index < bytes; index += 1) {
        cursor[index] = 0x5a;
    }
}

SearchHooks hooks_for(Trace& trace) {
    SearchHooks hooks{};
    hooks.context = &trace;
    hooks.held = &trace;
    hooks.held_call = held_distance;
    hooks.cell_passability = pass_of;
    hooks.mark_mover = mark_mover;
    hooks.walk_path = walk_path;
    hooks.clear_path = clear_path;
    hooks.close_waypoints = close_waypoints;
    hooks.alloc_node_index = alloc_node;
    hooks.seed_patrol = seed_patrol;
    hooks.fill_def_rows = fill_rows;
    hooks.token_int = token_int;
    return hooks;
}

#ifndef _WIN32
template <typename Call>
void expect_named_end(const char* want, Call&& call) {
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
    if (std::strcmp(buffer, want) != 0) {
        std::printf("ended with [%s]\n", buffer);
    }
    OA_CHECK(std::strcmp(buffer, want) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_lists() {
    OA_CHECK(search_not_implemented().empty());
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 5;
    game->map_tiles_y = -5;
    game->unit_def_count = 4;
    SeatSearch seat{};
    paint(&seat, sizeof seat);
    std::vector<uint8_t> narrow(4, 9);
    std::vector<uint16_t> first(4, 9);
    std::vector<uint16_t> second(4, 9);
    std::vector<uint8_t> marks(4, 9);
    std::vector<uint8_t> byte_words(4, 9);
    std::vector<uint32_t> dword_a(4, 9);
    std::vector<uint32_t> dword_b(4, 9);
    std::vector<uint32_t> dword_c(4, 9);
    Trace trace;
    map_init_seat_search_state(
        seat,
        *game,
        0xAB000005u,
        narrow,
        first,
        second,
        marks,
        byte_words,
        dword_a,
        dword_b,
        dword_c,
        hooks_for(trace)
    );
    OA_CHECK(seat.player_seat == 5);
    OA_CHECK(seat.seat == 5);
    OA_CHECK(seat.opened.mark == 0xAB);
    OA_CHECK(seat.opened.live == 0);
    OA_CHECK(seat.opened.count == 0);
    OA_CHECK(seat.opened.pad[0] == 0x5a);
    OA_CHECK(seat.spare.mark == 0xAB);
    OA_CHECK(seat.spare.count == 0);
    OA_CHECK(seat.spare.live == 0);
    OA_CHECK(seat.bare_a[0] == 0);
    OA_CHECK(seat.bare_b[0] == 0);
    OA_CHECK(seat.half_width == 2);
    OA_CHECK(seat.half_height == -2);
    OA_CHECK(seat.after_half == 0);
    OA_CHECK(seat.gap_before_pending[0] == 0x5a);
    OA_CHECK(seat.pending == 0);
    OA_CHECK(seat.marks.count == 4);
    OA_CHECK(seat.marks.live == 1);
    OA_CHECK(seat.marks.room == 4);
    OA_CHECK(marks[0] == 0 && marks[3] == 0);
    OA_CHECK(first[0] == 0 && first[3] == 0);
    OA_CHECK(second[1] == 0);
    OA_CHECK(narrow[2] == 0);
    OA_CHECK(seat.words_first.count == 4);
    OA_CHECK(seat.narrow.count == 4);
    OA_CHECK(seat.patrol_a == 11);
    OA_CHECK(seat.patrol_h == 88);
    OA_CHECK(seat.patrol_six == 6);
    OA_CHECK(seat.patrol_nine == 9);
    OA_CHECK(trace.pending_at_patrol == static_cast<int32_t>(0x5a5a5a5a));
    OA_CHECK(trace.pending_at_rows == 0);
    OA_CHECK(trace.marks_at_rows == 4);
    OA_CHECK(byte_words[0] == 0 && byte_words[3] == 0);
    OA_CHECK(dword_a[0] == 0 && dword_b[3] == 0 && dword_c[1] == 0);
    OA_CHECK(seat.bytes_hook.count == 4);
    OA_CHECK(seat.bytes_hook.live == 1);
    OA_CHECK(seat.bytes_hook.room == 4);
    OA_CHECK(seat.bytes_hook.mark == 0xAB);
    OA_CHECK(seat.dwords_a.count == 4);
    OA_CHECK(seat.dwords_c.room == 4);
    OA_CHECK(trace.calls.size() == 2);
    if (trace.calls.size() == 2) {
        OA_CHECK(trace.calls[0] == "patrol");
        OA_CHECK(trace.calls[1] == "rows");
    }

    SeatSearch masked{};
    Trace again;
    map_init_seat_search_state(
        masked,
        *game,
        0x0105u,
        narrow,
        first,
        second,
        marks,
        byte_words,
        dword_a,
        dword_b,
        dword_c,
        hooks_for(again)
    );
    OA_CHECK(masked.seat == 5);
    OA_CHECK(masked.opened.mark == 0);

    game->map_tiles_x = 65536;
    game->map_tiles_y = 65536;
    SeatSearch wide{};
    Trace wide_trace;
    map_init_seat_search_state(
        wide,
        *game,
        10u,
        narrow,
        first,
        second,
        marks,
        byte_words,
        dword_a,
        dword_b,
        dword_c,
        hooks_for(wide_trace)
    );
    OA_CHECK(wide.player_seat == 10);
    OA_CHECK(wide.half_width == static_cast<int16_t>(-32768));
    OA_CHECK(wide.half_height == static_cast<int16_t>(-32768));
}

void check_sight() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 8;
    game->map_tiles_y = 8;
    SightWindow window{};
    window.extent_x = 8;
    window.extent_y = 8;
    std::vector<uint16_t> sight(16, 0);
    sight[1] = 0x8;
    OA_CHECK(map_sight_bit_set(window, *game, 3, 2, 0, sight) == 1);
    OA_CHECK(map_sight_bit_set(window, *game, 2, 2, 0, sight) == 0);
    window.origin_x = 4;
    OA_CHECK(map_sight_bit_set(window, *game, 3, 0, 0, sight) == 1);
    window.origin_x = 5;
    OA_CHECK(map_sight_bit_set(window, *game, 3, 0, 0, sight) == 1);
    window.origin_x = 0;
    OA_CHECK(map_sight_bit_set(window, *game, 3, 8, 0, sight) == 0);
    sight[0] = 1;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 0, 0, sight) == 1);
    OA_CHECK(map_sight_bit_set(window, *game, 32, 0, 0, sight) == 1);
    sight[0] = 0xffff;
    OA_CHECK(map_sight_bit_set(window, *game, 15, 0, 0, sight) == 1);
    OA_CHECK(map_sight_bit_set(window, *game, 16, 0, 0, sight) == 0);
    OA_CHECK(map_sight_bit_set(window, *game, 31, 0, 0, sight) == 0);
    game->map_tiles_x = 8;
    game->map_tiles_y = 8;
    sight[2] = 1;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 4, 0, sight) == 1);
    sight[8] = 1;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 0, 4, sight) == 1);
    sight[0] = 0;
    window.origin_y = 4;
    sight[4] = 1;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 0, 0, sight) == 1);
    window.origin_y = 5;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 0, 0, sight) == 1);
    window.origin_y = 0;
    game->map_tiles_x = -4;
    game->map_tiles_y = 8;
    OA_CHECK(map_sight_bit_set(window, *game, 0, 0, 0, sight) == 0);
}

void check_grid() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 1;
    game->map_tiles_y = 1;
    for (int32_t seat = 0; seat < 11; seat += 1) {
        game->players[seat].units_begin = static_cast<uint32_t>(1000 + seat);
    }
    Search search{};
    paint(&search, sizeof search);
    std::vector<SearchCell> cells(8);
    paint(cells.data(), cells.size() * sizeof(SearchCell));
    std::vector<uint32_t> touched(1, 0x11111111u);
    path_alloc_search_grid(search, *game, cells, touched);
    OA_CHECK(search.free_head == -1);
    OA_CHECK(search.width == 1);
    OA_CHECK(search.height == 1);
    OA_CHECK(search.cell_count == 8);
    OA_CHECK(search.cells_base == 1);
    OA_CHECK(search.touched_base == 1);
    OA_CHECK(touched[0] == 0);
    OA_CHECK(cells[0].marks == 0x5a);
    OA_CHECK(search.seat_units[0] == 1000u);
    OA_CHECK(search.seat_units[9] == 1009u);
    OA_CHECK(search.seat_hold[9] == 0);
    OA_CHECK(search.seat_clear[9] == 0);
    OA_CHECK(static_cast<uint32_t>(search.budget_limit) == 0x5a5a5a5au);
    OA_CHECK(static_cast<uint32_t>(search.step_limit) == 0x5a5a5a5au);
    OA_CHECK(static_cast<uint32_t>(search.goal_x) == 0x5a5a5a5au);
    OA_CHECK(static_cast<uint32_t>(search.phase) == 0x5a5a5a5au);
    OA_CHECK(static_cast<uint32_t>(search.best_distance) == 0x5a5a5a5au);
    OA_CHECK(search.gap_after_limit[0] == 0x5a);
    OA_CHECK(search.gap_before_cap[0] == 0x5a);
    OA_CHECK(search.pace_w0 == 0x10);
    OA_CHECK(search.pace_d0 == 0x17);
    OA_CHECK(search.pace_w3 == 0x10);
    OA_CHECK(search.pace_d3 == 0x17);
    OA_CHECK(search.limit_a == 12000);
    OA_CHECK(search.limit_b == 12000);
    OA_CHECK(search.end_a == 0);
    OA_CHECK(search.end_b == 0);
    OA_CHECK(search.band[15] == 0);
    OA_CHECK(search.tail_pace[7] == 0);
    OA_CHECK(search.area_mode == 0);
    OA_CHECK(search.seed_count == 0);
    OA_CHECK(search.before_band_a == 0);
    OA_CHECK(search.node_base == 0);
    OA_CHECK(search.seat == 0);
    OA_CHECK(search.unit_base == 0);
    OA_CHECK(search.budget == 0);

    game->map_tiles_x = 16;
    game->map_tiles_y = 16;
    Search wide{};
    std::vector<SearchCell> wide_cells(256);
    paint(wide_cells.data(), wide_cells.size() * sizeof(SearchCell));
    std::vector<uint32_t> wide_touch(1, 0);
    path_alloc_search_grid(wide, *game, wide_cells, wide_touch);
    OA_CHECK(wide.cell_count == 256);
    OA_CHECK(wide_touch[0] == 0);
    OA_CHECK(wide_cells[0].marks == 0);
    OA_CHECK(wide_cells[0].facing == 0x5a);
    OA_CHECK(wide_cells[255].marks == 0);

    game->map_tiles_x = 257;
    game->map_tiles_y = 1;
    Search tall{};
    std::vector<SearchCell> tall_cells(512);
    paint(tall_cells.data(), tall_cells.size() * sizeof(SearchCell));
    std::vector<uint32_t> tall_touch(2, 0);
    path_alloc_search_grid(tall, *game, tall_cells, tall_touch);
    OA_CHECK(tall.cell_count == 264);
    OA_CHECK(tall_touch[0] == 0);
    OA_CHECK(tall_touch[1] == 0);
    OA_CHECK(tall_cells[0].marks == 0);
    OA_CHECK(tall_cells[0].facing == 0x5a);
    OA_CHECK(tall_cells[256].marks == 0);
    OA_CHECK(tall_cells[320].marks == 0x5a);

    game->map_tiles_x = 512;
    game->map_tiles_y = 1;
    Search wide_words{};
    std::vector<SearchCell> word_cells(768);
    paint(word_cells.data(), word_cells.size() * sizeof(SearchCell));
    std::vector<uint32_t> word_touch(4, 0);
    path_alloc_search_grid(wide_words, *game, word_cells, word_touch);
    OA_CHECK(wide_words.cell_count == 512);
    OA_CHECK(word_cells[192].marks == 0);
    OA_CHECK(word_cells[191].marks == 0);
}

void check_seed() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    Search search{};
    search.phase = 1;
    search.budget = 0;
    search.budget_limit = 0;
    Trace trace;
    std::vector<SearchCell> cells(8);
    std::vector<uint32_t> touched(1);
    std::vector<SearchNode> nodes(16);
    std::vector<int32_t> heap(16);
    path_seed_search_node(
        search, *game, cells, touched, nodes, heap, nullptr, nullptr, hooks_for(trace)
    );
    OA_CHECK(search.step_result == -2);
    OA_CHECK(search.finished == 1);
    OA_CHECK(trace.mover_flags.empty());

    Search arrived{};
    arrived.phase = 0;
    arrived.start_x = 4;
    arrived.start_y = 6;
    arrived.budget = 5;
    arrived.unit_base = 3;
    arrived.path_tag = 8;
    Trace arrived_trace;
    arrived_trace.distance = 0;
    path_seed_search_node(
        arrived, *game, cells, touched, nodes, heap, nullptr, nullptr, hooks_for(arrived_trace)
    );
    OA_CHECK(arrived.step_result == -1);
    OA_CHECK(arrived.result_x == 4);
    OA_CHECK(arrived.result_y == 6);
    OA_CHECK(arrived.budget == 35);
    OA_CHECK(arrived_trace.mover_flags.size() == 1);
    OA_CHECK(arrived_trace.mover_flags[0] == 0x1000u);
    OA_CHECK(arrived_trace.walks.size() == 1);
    OA_CHECK(arrived_trace.walks[0] == 1u);
    OA_CHECK(arrived_trace.clears == 1);
    OA_CHECK(arrived.unit_base == 0);
    OA_CHECK(arrived.path_tag == 0);
    OA_CHECK(arrived_trace.passes.empty());

    Search closed{};
    closed.phase = 0;
    closed.step_limit = 3;
    Trace closed_trace;
    closed_trace.distance = 3;
    closed_trace.pass = 3;
    path_seed_search_node(
        closed, *game, cells, touched, nodes, heap, nullptr, nullptr, hooks_for(closed_trace)
    );
    OA_CHECK(closed.step_result == 3);
    OA_CHECK(closed_trace.mover_flags.size() == 1);
    OA_CHECK(closed_trace.mover_flags[0] == 0x2000u);
    OA_CHECK(closed_trace.closes.size() == 1);
    OA_CHECK(closed_trace.closes[0].first == 0);
    OA_CHECK(closed_trace.closes[0].second == 0);
    OA_CHECK(closed_trace.clears == 1);
    OA_CHECK(closed.seed_count == 0);
}

struct Planted {
    Search search{};
    std::vector<SearchCell> cells;
    std::vector<uint32_t> touched;
    std::vector<SearchNode> nodes;
    std::vector<int32_t> heap;
    Trace trace;
    KingdomsUnit unit{};
};

Planted seed_zero(KingdomsGame& game, int32_t width, int16_t x, uint16_t heading) {
    Planted planted;
    planted.cells.resize(static_cast<std::size_t>(width));
    planted.touched.resize(4);
    planted.nodes.resize(16);
    planted.heap.resize(16);
    planted.search.phase = 2;
    planted.search.best_distance = 0;
    planted.search.budget = 0;
    planted.search.budget_limit = 100;
    planted.search.width = width;
    planted.search.start_x = x;
    planted.search.start_y = 0;
    planted.search.step_limit = 0x20000;
    planted.search.cost_scale = 2;
    planted.unit.heading = heading;
    planted.trace.distance = 9;
    path_seed_search_node(
        planted.search,
        game,
        planted.cells,
        planted.touched,
        planted.nodes,
        planted.heap,
        &planted.unit,
        nullptr,
        hooks_for(planted.trace)
    );
    return planted;
}

void check_plant() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 100;
    game->map_tiles_y = 1;
    Planted planted = seed_zero(*game, 8, 0, 0);
    OA_CHECK(planted.search.step_result == 0);
    OA_CHECK(planted.search.budget == 7);
    OA_CHECK(planted.trace.mover_flags.size() == 1);
    OA_CHECK(planted.trace.mover_flags[0] == 0x1000u);
    OA_CHECK(planted.trace.passes.empty());
    OA_CHECK(planted.search.node_capacity == 16);
    OA_CHECK(planted.search.heap_count == 1);
    OA_CHECK(planted.search.bump == 1);
    OA_CHECK(planted.search.free_head == -1);
    OA_CHECK(planted.search.open_flag == 0);
    OA_CHECK(planted.search.phase_mark == 4);
    OA_CHECK(planted.search.expand_count == 0);
    OA_CHECK(planted.search.seed_count == 1);
    OA_CHECK(planted.nodes[0].link == 0);
    OA_CHECK(planted.nodes[0].cost == 4);
    OA_CHECK(static_cast<int16_t>(static_cast<uint32_t>(planted.nodes[0].tail) >> 16) == 100);
    OA_CHECK(planted.nodes[0].zero == 0);
    OA_CHECK(planted.nodes[0].packed == 0);
    OA_CHECK(planted.heap[0] == 0);
    OA_CHECK(planted.cells[0].node == 0);
    OA_CHECK((planted.cells[0].marks & 1) == 1);
    OA_CHECK(planted.cells[0].facing == 0);
    OA_CHECK(planted.touched[0] == 1u);
    OA_CHECK(planted.search.area_budget == 5);

    game->map_tiles_x = -1;
    Planted neg = seed_zero(*game, 4, 0, 0);
    OA_CHECK(neg.search.area_budget == 0);
    game->map_tiles_x = -20;
    Planted neg20 = seed_zero(*game, 4, 0, 0);
    OA_CHECK(neg20.search.area_budget == -1);
    game->map_tiles_x = 19;
    OA_CHECK(seed_zero(*game, 4, 0, 0).search.area_budget == 0);
    game->map_tiles_x = 21;
    OA_CHECK(seed_zero(*game, 4, 0, 0).search.area_budget == 1);
    game->map_tiles_x = 20;
    OA_CHECK(seed_zero(*game, 4, 0, 0).search.area_budget == 1);

    game->map_tiles_x = 20;
    Planted mode1 = seed_zero(*game, 4, 0, 0);
    mode1.search.area_mode = 1;
    mode1.search.seed_count = 0;
    mode1.search.phase = 2;
    mode1.search.best_distance = 0;
    mode1.search.budget = 0;
    mode1.search.node_capacity = 0;
    path_seed_search_node(
        mode1.search,
        *game,
        mode1.cells,
        mode1.touched,
        mode1.nodes,
        mode1.heap,
        &mode1.unit,
        nullptr,
        hooks_for(mode1.trace)
    );
    OA_CHECK(mode1.search.area_budget == 2);

    game->map_tiles_x = 21;
    Planted mode2 = seed_zero(*game, 4, 0, 0);
    mode2.search.area_mode = 2;
    mode2.search.phase = 2;
    mode2.search.best_distance = 0;
    mode2.search.budget = 0;
    mode2.search.node_capacity = 0;
    path_seed_search_node(
        mode2.search,
        *game,
        mode2.cells,
        mode2.touched,
        mode2.nodes,
        mode2.heap,
        &mode2.unit,
        nullptr,
        hooks_for(mode2.trace)
    );
    OA_CHECK(mode2.search.area_budget == 4);

    game->map_tiles_x = 4;
    Planted mode3 = seed_zero(*game, 4, 0, 0);
    mode3.search.area_mode = 3;
    mode3.search.phase = 2;
    mode3.search.best_distance = 0;
    mode3.search.budget = 0;
    mode3.search.node_capacity = 0;
    path_seed_search_node(
        mode3.search,
        *game,
        mode3.cells,
        mode3.touched,
        mode3.nodes,
        mode3.heap,
        &mode3.unit,
        nullptr,
        hooks_for(mode3.trace)
    );
    OA_CHECK(mode3.search.area_budget == 8);

    game->map_tiles_x = 1;
    Planted negative_scale = seed_zero(*game, 4, 0, 0);
    negative_scale.search.cost_scale = -1;
    negative_scale.search.phase = 2;
    negative_scale.search.best_distance = 0;
    negative_scale.search.budget = 0;
    negative_scale.search.node_capacity = 0;
    path_seed_search_node(
        negative_scale.search,
        *game,
        negative_scale.cells,
        negative_scale.touched,
        negative_scale.nodes,
        negative_scale.heap,
        &negative_scale.unit,
        nullptr,
        hooks_for(negative_scale.trace)
    );
    OA_CHECK(negative_scale.nodes[0].cost == -2);

    game->map_tiles_x = 1;
    Planted six = seed_zero(*game, 4, 0, 0);
    six.search.step_limit = 0x30000;
    six.search.phase = 2;
    six.search.best_distance = 0;
    six.search.budget = 0;
    six.search.node_capacity = 0;
    path_seed_search_node(
        six.search,
        *game,
        six.cells,
        six.touched,
        six.nodes,
        six.heap,
        &six.unit,
        nullptr,
        hooks_for(six.trace)
    );
    OA_CHECK(six.nodes[0].cost == 6);

    game->map_tiles_x = 1;
    Planted face120 = seed_zero(*game, 128, 120, 0);
    OA_CHECK(face120.cells[120].facing == 0);
    Planted face200 = seed_zero(*game, 208, 200, 0x1fff);
    OA_CHECK(face200.cells[200].facing == 1);
    Planted face23 = seed_zero(*game, 32, 23, 0);
    OA_CHECK(face23.cells[23].facing == 0);
    Planted face23b = seed_zero(*game, 32, 23, 0x1000);
    OA_CHECK(face23b.cells[23].facing == 1);
    Planted face_edge = seed_zero(*game, 8, 0, 0x0fff);
    OA_CHECK(face_edge.cells[0].facing == 0);
    Planted touch_bit = seed_zero(*game, 16, 8, 0);
    OA_CHECK(touch_bit.touched[0] == 2u);
    Planted touch_word = seed_zero(*game, 300, 256, 0);
    OA_CHECK(touch_word.touched[0] == 0u);
    OA_CHECK(touch_word.touched[1] == 1u);
}

void check_step() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 2;
    game->map_tiles_y = 2;
    Search search{};
    search.width = 9;
    search.phase = 0;
    search.budget_limit = 0;
    std::vector<SearchCell> cells(16);
    std::vector<uint32_t> touched(1);
    Trace trace;
    trace.distance = 5;
    trace.pass = 4;
    const int32_t stopped =
        path_step_cell_search(search, *game, cells, touched, nullptr, nullptr, hooks_for(trace));
    OA_CHECK(stopped == -2);
    OA_CHECK(search.phase == 1);
    OA_CHECK(search.step_budget == 80);
    OA_CHECK(search.steps == 0);
    OA_CHECK(cells[0].marks == 0x20);
    OA_CHECK(trace.passes.size() == 50);
    if (trace.passes.size() == 50) {
        OA_CHECK(std::get<0>(trace.passes[1]) == -3);
        OA_CHECK(std::get<1>(trace.passes[1]) == -3);
        OA_CHECK(std::get<2>(trace.passes[1]) == 0);
        OA_CHECK(std::get<0>(trace.passes[49]) == 3);
        OA_CHECK(std::get<1>(trace.passes[49]) == 3);
        OA_CHECK(std::get<2>(trace.passes[49]) == 0);
    }

    const int32_t dx[8] = {0, -1, -1, -1, 0, 1, 1, 1};
    const int32_t dy[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    for (int32_t dir = 0; dir < 8; dir += 1) {
        Search walk{};
        walk.phase = 1;
        walk.best_distance = 9;
        walk.cur_x = 10;
        walk.cur_y = 10;
        walk.budget = 0;
        walk.budget_limit = 8;
        walk.width = 30;
        walk.goal_x = 10 + dx[dir];
        walk.goal_y = 10 + dy[dir];
        std::vector<SearchCell> walk_cells(400);
        std::vector<uint32_t> walk_touch(2);
        Trace walk_trace;
        walk_trace.pass = 6;
        path_step_cell_search(
            walk, *game, walk_cells, walk_touch, nullptr, nullptr, hooks_for(walk_trace)
        );
        OA_CHECK(walk.cur_x == 10 + dx[dir]);
        OA_CHECK(walk.cur_y == 10 + dy[dir]);
    }

    Search straight{};
    straight.phase = 1;
    straight.best_distance = 5;
    straight.cur_x = 10;
    straight.cur_y = 4;
    straight.budget = 0;
    straight.budget_limit = 32;
    straight.width = 20;
    straight.goal_x = 40;
    straight.goal_y = 4;
    std::vector<SearchCell> straight_cells(400);
    std::vector<uint32_t> straight_touch(2);
    Trace straight_trace;
    straight_trace.pass = 4;
    const int32_t straight_stop = path_step_cell_search(
        straight, *game, straight_cells, straight_touch, nullptr, nullptr, hooks_for(straight_trace)
    );
    OA_CHECK(straight_stop == -2);
    OA_CHECK(straight.straight == 3);
    OA_CHECK(straight.phase == 2);
    OA_CHECK(straight.budget == 32);
    OA_CHECK(straight.follow_x == 13);
    OA_CHECK(straight.follow_y == 4);
    OA_CHECK(straight_cells[20 * 4 + 11].marks == 0x10);
    OA_CHECK(straight_cells[20 * 4 + 13].marks == 0x10);
    OA_CHECK((straight_cells[20 * 4 + 14].marks & 0x10) == 0);

    KingdomsUnit unit{};
    KingdomsUnitDef def{};
    def.speed_byte = 1;
    Search near{};
    near.phase = 1;
    near.best_distance = 5;
    near.cur_x = 49;
    near.cur_y = 0;
    near.start_x = 0;
    near.start_y = 0;
    near.budget = 0;
    near.budget_limit = 8;
    near.width = 80;
    near.goal_x = 80;
    std::vector<SearchCell> near_cells(200);
    std::vector<uint32_t> near_touch(1);
    Trace near_trace;
    near_trace.pass = 5;
    path_step_cell_search(near, *game, near_cells, near_touch, &unit, &def, hooks_for(near_trace));
    OA_CHECK(near.cur_x == 50);
    OA_CHECK(near.near_mark == 0);
    OA_CHECK(near.far_mark == 1);
    OA_CHECK(near_cells[50].marks == 0x50);

    Search close{};
    close.phase = 1;
    close.best_distance = 5;
    close.cur_x = 0;
    close.cur_y = 0;
    close.start_x = 0;
    close.start_y = 0;
    close.budget = 0;
    close.budget_limit = 8;
    close.width = 20;
    close.goal_x = 20;
    std::vector<SearchCell> close_cells(200);
    std::vector<uint32_t> close_touch(1);
    Trace close_trace;
    close_trace.pass = 5;
    path_step_cell_search(
        close, *game, close_cells, close_touch, &unit, &def, hooks_for(close_trace)
    );
    OA_CHECK(close.cur_x == 1);
    OA_CHECK(close.near_mark == 1);
    OA_CHECK(close.far_mark == 0);
    OA_CHECK(close_cells[1].marks == 0x50);

    Search sevens{};
    sevens.phase = 1;
    sevens.best_distance = 5;
    sevens.cur_x = 3;
    sevens.cur_y = 3;
    sevens.budget = 0;
    sevens.budget_limit = 8;
    sevens.width = 20;
    sevens.goal_x = 20;
    sevens.goal_y = 3;
    std::vector<SearchCell> seven_cells(200);
    std::vector<uint32_t> seven_touch(1);
    Trace seven_trace;
    seven_trace.pass = 7;
    path_step_cell_search(
        sevens, *game, seven_cells, seven_touch, nullptr, nullptr, hooks_for(seven_trace)
    );
    OA_CHECK(sevens.sevens == 1);
    OA_CHECK(sevens.other == 0);
    OA_CHECK(seven_cells[20 * 3 + 4].marks == 0x10);

    Search held{};
    held.phase = 1;
    held.best_distance = 5;
    held.sevens = 3;
    held.other = 0;
    held.cur_x = 3;
    held.cur_y = 3;
    held.budget = 0;
    held.budget_limit = 8;
    held.width = 20;
    held.goal_x = 20;
    held.goal_y = 3;
    Trace held_trace;
    held_trace.pass = 7;
    std::vector<SearchCell> held_cells(200);
    std::vector<uint32_t> held_touch(1);
    path_step_cell_search(
        held, *game, held_cells, held_touch, nullptr, nullptr, hooks_for(held_trace)
    );
    OA_CHECK(held.sevens == 3);
    OA_CHECK(held.other == 0);
    OA_CHECK(held_cells[20 * 3 + 4].marks == 0x10);

    Search crowded{};
    crowded.phase = 1;
    crowded.best_distance = 5;
    crowded.sevens = 3;
    crowded.other = 3;
    crowded.cur_x = 3;
    crowded.cur_y = 3;
    crowded.budget = 0;
    crowded.budget_limit = 8;
    crowded.width = 20;
    crowded.goal_x = 20;
    crowded.goal_y = 3;
    Trace crowded_trace;
    crowded_trace.pass = 7;
    std::vector<SearchCell> crowded_cells(200);
    std::vector<uint32_t> crowded_touch(1);
    const int32_t crowded_stop = path_step_cell_search(
        crowded, *game, crowded_cells, crowded_touch, nullptr, nullptr, hooks_for(crowded_trace)
    );
    OA_CHECK(crowded_stop == -2);
    OA_CHECK(crowded.phase == 2);
    OA_CHECK(crowded.cur_x == 3);
    OA_CHECK(crowded_cells[20 * 3 + 4].marks == 0);

    Search other{};
    other.phase = 1;
    other.best_distance = 5;
    other.cur_x = 3;
    other.cur_y = 3;
    other.budget = 0;
    other.budget_limit = 8;
    other.width = 20;
    other.goal_x = 20;
    other.goal_y = 3;
    Trace other_trace;
    other_trace.pass = 6;
    std::vector<SearchCell> other_cells(200);
    std::vector<uint32_t> other_touch(1);
    path_step_cell_search(
        other, *game, other_cells, other_touch, nullptr, nullptr, hooks_for(other_trace)
    );
    OA_CHECK(other.other == 1);

    Search goal_walk{};
    goal_walk.phase = 1;
    goal_walk.best_distance = 5;
    goal_walk.cur_x = 3;
    goal_walk.cur_y = 3;
    goal_walk.budget = 0;
    goal_walk.budget_limit = 8;
    goal_walk.width = 20;
    goal_walk.goal_x = 20;
    goal_walk.goal_y = 3;
    std::vector<SearchCell> goal_walk_cells(200);
    goal_walk_cells[20 * 3 + 4].marks = 1;
    std::vector<uint32_t> goal_walk_touch(1);
    Trace goal_walk_trace;
    goal_walk_trace.pass = 6;
    const int32_t goal_walk_stop = path_step_cell_search(
        goal_walk,
        *game,
        goal_walk_cells,
        goal_walk_touch,
        nullptr,
        nullptr,
        hooks_for(goal_walk_trace)
    );
    OA_CHECK(goal_walk_stop == -2);
    OA_CHECK(goal_walk_cells[20 * 3 + 4].marks == 0x11);

    Search follow{};
    follow.phase = 2;
    follow.best_distance = 5;
    follow.follow_x = 10;
    follow.follow_y = 10;
    follow.goal_x = 12;
    follow.goal_y = 10;
    follow.budget = 0;
    follow.budget_limit = 7;
    follow.width = 30;
    follow.step_budget = 100;
    std::vector<SearchCell> follow_cells(400);
    std::vector<uint32_t> follow_touch(2);
    Trace follow_trace;
    follow_trace.pass = 4;
    path_step_cell_search(
        follow, *game, follow_cells, follow_touch, nullptr, nullptr, hooks_for(follow_trace)
    );
    OA_CHECK(follow.follow_x == 11);
    OA_CHECK(follow.follow_y == 10);
    OA_CHECK(follow.budget == 7);
    OA_CHECK(follow_cells[30 * 10 + 11].facing == 6);
    OA_CHECK(follow_cells[30 * 10 + 11].marks == 8);

    Search goal_follow{};
    goal_follow.phase = 2;
    goal_follow.best_distance = 5;
    goal_follow.follow_x = 10;
    goal_follow.follow_y = 10;
    goal_follow.goal_x = 12;
    goal_follow.goal_y = 10;
    goal_follow.budget = 0;
    goal_follow.budget_limit = 7;
    goal_follow.width = 30;
    goal_follow.step_budget = 100;
    std::vector<SearchCell> goal_follow_cells(400);
    goal_follow_cells[30 * 10 + 11].marks = 1;
    std::vector<uint32_t> goal_follow_touch(2);
    Trace goal_follow_trace;
    goal_follow_trace.pass = 6;
    const int32_t goal_follow_stop = path_step_cell_search(
        goal_follow,
        *game,
        goal_follow_cells,
        goal_follow_touch,
        nullptr,
        nullptr,
        hooks_for(goal_follow_trace)
    );
    OA_CHECK(goal_follow_stop == -2);
    OA_CHECK(goal_follow_cells[30 * 10 + 11].marks == 9);

    Search wall_five{};
    wall_five.phase = 2;
    wall_five.best_distance = 5;
    wall_five.follow_x = 10;
    wall_five.follow_y = 10;
    wall_five.goal_x = 12;
    wall_five.goal_y = 10;
    wall_five.budget = 0;
    wall_five.budget_limit = 7;
    wall_five.width = 30;
    wall_five.step_budget = 100;
    std::vector<SearchCell> wall_five_cells(400);
    std::vector<uint32_t> wall_five_touch(2);
    Trace wall_five_trace;
    wall_five_trace.pass = 5;
    path_step_cell_search(
        wall_five,
        *game,
        wall_five_cells,
        wall_five_touch,
        nullptr,
        nullptr,
        hooks_for(wall_five_trace)
    );
    OA_CHECK(wall_five_cells[30 * 10 + 11].marks == 0x48);

    Search north{};
    north.phase = 2;
    north.best_distance = 5;
    north.follow_x = 4;
    north.follow_y = 4;
    north.goal_x = 4;
    north.goal_y = 4;
    north.budget = 0;
    north.budget_limit = 7;
    north.width = 20;
    north.step_budget = 100;
    std::vector<SearchCell> north_cells(200);
    std::vector<uint32_t> north_touch(1);
    Trace north_trace;
    north_trace.pass = 6;
    path_step_cell_search(
        north, *game, north_cells, north_touch, nullptr, nullptr, hooks_for(north_trace)
    );
    OA_CHECK(north.follow_x == 4);
    OA_CHECK(north.follow_y == 3);

    Search south{};
    south.phase = 2;
    south.best_distance = 5;
    south.follow_x = 4;
    south.follow_y = 4;
    south.goal_x = 4;
    south.goal_y = 6;
    south.budget = 0;
    south.budget_limit = 7;
    south.width = 20;
    south.step_budget = 100;
    std::vector<SearchCell> south_cells(200);
    std::vector<uint32_t> south_touch(1);
    Trace south_trace;
    south_trace.pass = 6;
    path_step_cell_search(
        south, *game, south_cells, south_touch, nullptr, nullptr, hooks_for(south_trace)
    );
    OA_CHECK(south.follow_y == 5);

    Search slide{};
    slide.phase = 3;
    slide.budget = 0;
    slide.budget_limit = 9;
    slide.best_distance = 5;
    slide.wall_x = 5;
    slide.wall_y = 5;
    slide.wall_dir = 4;
    slide.wall_back = 0;
    slide.wall_moved = 0;
    slide.saved_x = 0;
    slide.saved_y = 0;
    slide.follow_x = 5;
    slide.follow_y = 5;
    slide.goal_x = 9;
    slide.goal_y = 5;
    slide.width = 20;
    slide.step_budget = 100;
    std::vector<SearchCell> slide_cells(400);
    std::vector<uint32_t> slide_touch(2);
    Trace slide_trace;
    slide_trace.pass = 4;
    slide_trace.distance = 5;
    const int32_t slide_stop = path_step_cell_search(
        slide, *game, slide_cells, slide_touch, nullptr, nullptr, hooks_for(slide_trace)
    );
    OA_CHECK(slide_stop == -2);
    OA_CHECK(slide.budget == 9);
    OA_CHECK(slide.phase == 3);
    OA_CHECK(slide.wall_x == 4);
    OA_CHECK(slide.wall_y == 5);
    OA_CHECK(slide_cells[20 * 5 + 4].facing == 2);
    OA_CHECK(slide_cells[20 * 5 + 4].marks == 8);
    OA_CHECK(slide.saved_x == 1);
    OA_CHECK(slide.saved_y == 0);
    OA_CHECK(slide_cells[1].facing == 2);

    Search goal_slide{};
    goal_slide.phase = 3;
    goal_slide.budget = 0;
    goal_slide.budget_limit = 9;
    goal_slide.best_distance = 5;
    goal_slide.wall_x = 5;
    goal_slide.wall_y = 5;
    goal_slide.wall_dir = 4;
    goal_slide.wall_back = 0;
    goal_slide.wall_moved = 0;
    goal_slide.saved_x = 0;
    goal_slide.saved_y = 0;
    goal_slide.follow_x = 5;
    goal_slide.follow_y = 5;
    goal_slide.goal_x = 9;
    goal_slide.goal_y = 5;
    goal_slide.width = 20;
    goal_slide.step_budget = 100;
    std::vector<SearchCell> goal_slide_cells(400);
    goal_slide_cells[20 * 5 + 4].marks = 1;
    std::vector<uint32_t> goal_slide_touch(2);
    Trace goal_slide_trace;
    goal_slide_trace.pass = 4;
    goal_slide_trace.distance = 5;
    const int32_t goal_slide_stop = path_step_cell_search(
        goal_slide,
        *game,
        goal_slide_cells,
        goal_slide_touch,
        nullptr,
        nullptr,
        hooks_for(goal_slide_trace)
    );
    OA_CHECK(goal_slide_stop == -2);
    OA_CHECK(goal_slide_cells[20 * 5 + 4].marks == 9);

    Search lined{};
    lined.phase = 3;
    lined.budget = 0;
    lined.budget_limit = 9;
    lined.best_distance = 5;
    lined.wall_x = 1;
    lined.wall_y = 0;
    lined.wall_dir = 0;
    lined.saved_x = 9;
    lined.saved_y = 9;
    lined.follow_x = 0;
    lined.follow_y = 0;
    lined.goal_x = 5;
    lined.goal_y = 0;
    lined.width = 20;
    lined.step_budget = 100;
    std::vector<SearchCell> lined_cells(200);
    std::vector<uint32_t> lined_touch(1);
    Trace lined_trace;
    lined_trace.pass = 6;
    const int32_t lined_stop = path_step_cell_search(
        lined, *game, lined_cells, lined_touch, nullptr, nullptr, hooks_for(lined_trace)
    );
    OA_CHECK(lined_stop == -2);
    OA_CHECK(lined.phase == 2);
    OA_CHECK(lined.follow_x == 2);
    OA_CHECK(lined.follow_y == 0);
    OA_CHECK(lined_trace.passes.size() == 1);
}

void check_commands() {
    auto game = std::make_unique<KingdomsGame>();
    game->sea_level = 9;
    Trace empty;
    empty.token_count = 0;
    map_command_set_sea_level(*game, hooks_for(empty));
    OA_CHECK(game->sea_level == 0);
    OA_CHECK(empty.fallback_seen == 0);
    OA_CHECK(empty.token_index.size() == 1);
    OA_CHECK(empty.token_index[0] == 1);

    Trace full;
    full.token_count = 4;
    full.tokens[1] = 0x12345678;
    map_command_set_sea_level(*game, hooks_for(full));
    OA_CHECK(game->sea_level == 0x78);

    Shroud shroud{};
    paint(&shroud, sizeof shroud);
    Trace early;
    early.token_count = 4;
    map_set_tint_rgb(3, shroud, hooks_for(early));
    OA_CHECK(shroud.red == 0x5a);
    OA_CHECK(early.token_index.empty());
    map_set_tint_rgb(-1, shroud, hooks_for(early));
    OA_CHECK(shroud.red == 0x5a);

    Trace tint;
    tint.token_count = 4;
    tint.tokens[1] = 256;
    tint.tokens[2] = -1;
    tint.tokens[3] = 40;
    map_set_tint_rgb(4, shroud, hooks_for(tint));
    OA_CHECK(shroud.red == 255);
    OA_CHECK(shroud.green == 0);
    OA_CHECK(shroud.blue == 40);
    OA_CHECK(tint.token_index.size() == 3);
    OA_CHECK(tint.token_index[0] == 1);
    OA_CHECK(tint.token_index[1] == 2);
    OA_CHECK(tint.token_index[2] == 3);
}

#ifndef _WIN32
void check_ends() {
    auto game = std::make_unique<KingdomsGame>();
    expect_named_end("not implemented: player seat\n", [&] {
        SeatSearch seat{};
        Trace trace;
        std::vector<uint8_t> bytes(1);
        std::vector<uint16_t> words(1);
        std::vector<uint32_t> dwords(1);
        map_init_seat_search_state(
            seat,
            *game,
            11u,
            bytes,
            words,
            words,
            bytes,
            bytes,
            dwords,
            dwords,
            dwords,
            hooks_for(trace)
        );
    });
    expect_named_end("not implemented: patrol distances\n", [&] {
        SeatSearch seat{};
        Trace trace;
        SearchHooks hooks = hooks_for(trace);
        hooks.seed_patrol = nullptr;
        std::vector<uint8_t> bytes(1);
        std::vector<uint16_t> words(1);
        std::vector<uint32_t> dwords(1);
        map_init_seat_search_state(
            seat, *game, 0u, bytes, words, words, bytes, bytes, dwords, dwords, dwords, hooks
        );
    });
    expect_named_end("list full: unit definitions\n", [&] {
        game->unit_def_count = -1;
        SeatSearch seat{};
        Trace trace;
        std::vector<uint8_t> bytes(1);
        std::vector<uint16_t> words(1);
        std::vector<uint32_t> dwords(1);
        map_init_seat_search_state(
            seat,
            *game,
            0u,
            bytes,
            words,
            words,
            bytes,
            bytes,
            dwords,
            dwords,
            dwords,
            hooks_for(trace)
        );
    });
    game->unit_def_count = 4;
    expect_named_end("list full: mark list\n", [&] {
        SeatSearch seat{};
        Trace trace;
        std::vector<uint8_t> bytes(1);
        std::vector<uint16_t> words(4);
        std::vector<uint32_t> dwords(4);
        map_init_seat_search_state(
            seat,
            *game,
            0u,
            bytes,
            words,
            words,
            bytes,
            bytes,
            dwords,
            dwords,
            dwords,
            hooks_for(trace)
        );
    });
    expect_named_end("list full: touched cells\n", [&] {
        game->map_tiles_x = 0;
        game->map_tiles_y = 5;
        Search search{};
        std::vector<SearchCell> cells(1);
        std::vector<uint32_t> touched(1);
        path_alloc_search_grid(search, *game, cells, touched);
    });
    expect_named_end("not implemented: sight grid\n", [&] {
        game->map_tiles_x = 8;
        game->map_tiles_y = 8;
        SightWindow window{};
        window.extent_x = 0xffffffffu;
        window.extent_y = 8;
        std::vector<uint16_t> sight(4);
        map_sight_bit_set(window, *game, 0, 0x80000000u, 0, sight);
    });
    expect_named_end("not implemented: held call\n", [&] {
        Search search{};
        search.phase = 0;
        search.budget_limit = 0;
        Trace trace;
        SearchHooks hooks = hooks_for(trace);
        hooks.held_call = nullptr;
        std::vector<SearchCell> cells(8);
        std::vector<uint32_t> touched(1);
        path_step_cell_search(search, *game, cells, touched, nullptr, nullptr, hooks);
    });
    expect_named_end("not implemented: unit speed\n", [&] {
        Search search{};
        search.phase = 1;
        search.best_distance = 5;
        search.budget_limit = 8;
        search.width = 20;
        search.cur_x = 2;
        search.cur_y = 2;
        KingdomsUnit unit{};
        KingdomsUnitDef def{};
        def.speed_byte = 0;
        Trace trace;
        trace.pass = 5;
        std::vector<SearchCell> cells(80);
        std::vector<uint32_t> touched(1);
        path_step_cell_search(search, *game, cells, touched, &unit, &def, hooks_for(trace));
    });
    expect_named_end("not implemented: search unit\n", [&] {
        Search search{};
        search.phase = 2;
        search.best_distance = 0;
        search.budget_limit = 100;
        search.width = 4;
        Trace trace;
        std::vector<SearchCell> cells(8);
        std::vector<uint32_t> touched(1);
        std::vector<SearchNode> nodes(16);
        std::vector<int32_t> heap(16);
        path_seed_search_node(
            search, *game, cells, touched, nodes, heap, nullptr, nullptr, hooks_for(trace)
        );
    });
    expect_named_end("list full: search nodes\n", [&] {
        Search search{};
        search.phase = 2;
        search.best_distance = 0;
        search.budget_limit = 100;
        search.width = 4;
        KingdomsUnit unit{};
        Trace trace;
        std::vector<SearchCell> cells(8);
        std::vector<uint32_t> touched(1);
        std::vector<SearchNode> nodes(15);
        std::vector<int32_t> heap(16);
        path_seed_search_node(
            search, *game, cells, touched, nodes, heap, &unit, nullptr, hooks_for(trace)
        );
    });
    expect_named_end("not implemented: token text\n", [&] {
        Trace trace;
        SearchHooks hooks = hooks_for(trace);
        hooks.token_int = nullptr;
        map_command_set_sea_level(*game, hooks);
    });
}
#endif

} // namespace

int main() {
    check_lists();
    check_sight();
    check_grid();
    check_seed();
    check_plant();
    check_step();
    check_commands();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
