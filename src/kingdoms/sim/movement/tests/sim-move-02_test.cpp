// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One seat's path search. Expected values are literals.

#include "oa/kingdoms/sim/movement/path_search.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::movement::FootprintShift;
using oa::kingdoms::sim::movement::PathCell;
using oa::kingdoms::sim::movement::SearchNode;
using oa::kingdoms::sim::movement::PathParent;
using oa::kingdoms::sim::movement::PathSearch;
using oa::kingdoms::sim::movement::PathSearchGoal;
using oa::kingdoms::sim::movement::PathSearchHooks;
using oa::kingdoms::sim::movement::PathSearchMemory;
using oa::kingdoms::sim::movement::PathSearchPoint;
using oa::kingdoms::sim::movement::PathSearchWorld;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::path_advance_seat_searches;
using oa::kingdoms::sim::movement::path_budget_from_tick_age;
using oa::kingdoms::sim::movement::path_expand_neighbor;
using oa::kingdoms::sim::movement::path_free_search_grid;
using oa::kingdoms::sim::movement::path_mark_cell;
using oa::kingdoms::sim::movement::path_pop_and_expand;
using oa::kingdoms::sim::movement::path_prepare_search;
using oa::kingdoms::sim::movement::path_release_search;
using oa::kingdoms::sim::movement::path_release_search_if_match;
using oa::kingdoms::sim::movement::path_trace_waypoints;

uint32_t route_of(const KingdomsUnit& unit) {
    return unit.flag_tail;
}

void set_route(KingdomsUnit& unit, uint32_t word) {
    unit.flag_tail = word;
}

struct Fake {
    KingdomsUnitDef def{};
    const KingdomsPlayer* seat = nullptr;
    uint16_t marks = 0;
    int mark_reads = 0;
    uint32_t follower = 1;
    PathSearchGoal* goal = nullptr;
    uint32_t navigator = 7;
    UnitWindow window{};
    int terrain_calls = 0;
    int blocked_calls = 0;
    int last_direction = -1;
    int terrain_kind = 6;
    int zero_directions = 0;
    int cost_value = 1;
    int cost_calls = 0;
    int blocked_value = 0;
    int note_code = -1;
    int note_calls = 0;
    int prime_flag = -1;
    int prime_calls = 0;
    int restamp_calls = 0;
    uint32_t restamp_foot = 0;
    KingdomsUnit* restamp_unit = nullptr;
    int seed_calls = 0;
    int grow_calls = 0;
    int grow_request = 0;
    int sift_calls = 0;
    FootprintShift shift{};
    int store_calls = 0;
    int store_count = -1;
    PathSearchPoint stored[8]{};
    int16_t* probe_begin = nullptr;
    int16_t* probe_end = nullptr;
    uint8_t probe_tag = 0;
    int probe_calls = 0;
    int span_after_first = -1;
    int expand_seen = 0;

    static Fake* self(void* context) { return static_cast<Fake*>(context); }

    static const KingdomsUnitDef* definition(void* context, const KingdomsUnit&) {
        return &self(context)->def;
    }

    static const KingdomsPlayer* seat_of(void* context, const KingdomsUnit&) {
        return self(context)->seat;
    }

    static uint16_t motion_marks(void* context, uint32_t) {
        Fake* fake = self(context);
        fake->mark_reads += 1;
        return fake->marks;
    }

    static uint32_t motion_follower(void* context, uint32_t) { return self(context)->follower; }

    static PathSearchGoal* query_goal(void* context, uint32_t) { return self(context)->goal; }

    static uint32_t navigator_of_goal(void* context, const PathSearchGoal&) {
        return self(context)->navigator;
    }

    static UnitWindow unit_window(void* context, const KingdomsPlayer&) {
        return self(context)->window;
    }

    static int32_t
    terrain_class(void* context, PathSearch& search, int32_t, int32_t, int32_t direction) {
        Fake* fake = self(context);
        fake->terrain_calls += 1;
        fake->last_direction = direction;
        if (direction == 0) {
            fake->zero_directions += 1;
        }
        if (fake->terrain_calls == 1) {
            search.step_spent = 1000;
        }
        return fake->terrain_kind;
    }

    static int32_t cell_cost(void* context, uint32_t, int32_t, int32_t) {
        Fake* fake = self(context);
        fake->cost_calls += 1;
        return fake->cost_value;
    }

    static int32_t cell_blocked(void* context, uint32_t, int32_t, int32_t) {
        Fake* fake = self(context);
        fake->blocked_calls += 1;
        return fake->blocked_value;
    }

    static void
    probe_points(void* context, uint32_t, oa::kingdoms::sim::movement::PathProbeList* list) {
        Fake* fake = self(context);
        fake->probe_calls += 1;
        fake->probe_tag = list->tag;
        list->begin = fake->probe_begin;
        list->end = fake->probe_end;
    }

    static void prime_footprint(void* context, uint32_t, KingdomsUnit*, int32_t retry_is_three) {
        Fake* fake = self(context);
        fake->prime_calls += 1;
        fake->prime_flag = retry_is_three;
    }

    static void restamp(void* context, uint32_t footprint, KingdomsUnit* unit) {
        Fake* fake = self(context);
        fake->restamp_calls += 1;
        fake->restamp_foot = footprint;
        fake->restamp_unit = unit;
    }

    static void note_search(void* context, uint32_t, int32_t code) {
        Fake* fake = self(context);
        fake->note_calls += 1;
        fake->note_code = code;
    }

    static void sift_down(void* context, PathSearch&, PathSearchMemory&, int32_t) {
        self(context)->sift_calls += 1;
    }

    static void grow_nodes(void* context, PathSearch&, PathSearchMemory&, int32_t request) {
        Fake* fake = self(context);
        fake->grow_calls += 1;
        fake->grow_request = request;
    }

    static void seed_search(void* context, PathSearch&, PathSearchMemory&) {
        self(context)->seed_calls += 1;
    }

    static FootprintShift footprint_shift(void* context, uint32_t) { return self(context)->shift; }

    static void store_waypoints(void* context, const PathSearchPoint* points, int32_t count) {
        Fake* fake = self(context);
        fake->store_calls += 1;
        fake->store_count = count;
        const int32_t keep = count > 8 ? 8 : count;
        for (int32_t i = 0; i < keep; ++i) {
            fake->stored[i] = points[i];
        }
    }

    [[nodiscard]] PathSearchHooks hooks() {
        PathSearchHooks out{};
        out.context = this;
        out.definition = definition;
        out.seat_of = seat_of;
        out.motion_marks = motion_marks;
        out.motion_follower = motion_follower;
        out.query_goal = query_goal;
        out.navigator_of_goal = navigator_of_goal;
        out.unit_window = unit_window;
        out.terrain_class = terrain_class;
        out.cell_cost = cell_cost;
        out.cell_blocked = cell_blocked;
        out.probe_points = probe_points;
        out.prime_footprint = prime_footprint;
        out.restamp = restamp;
        out.note_search = note_search;
        out.sift_down = sift_down;
        out.grow_nodes = grow_nodes;
        out.seed_search = seed_search;
        out.footprint_shift = footprint_shift;
        out.store_waypoints = store_waypoints;
        return out;
    }
};

struct Board {
    PathSearch search{};
    PathSearchMemory memory{};
    std::vector<PathCell> cells;
    std::vector<uint32_t> marks;
    std::vector<SearchNode> nodes;
    std::vector<SearchNode*> heap;

    void bind(int32_t width, int32_t height) {
        search.width = width;
        search.height = height;
        search.cell_count = width * height;
        cells.assign(static_cast<std::size_t>(width * height), PathCell{});
        const int32_t words = (width * height + 255) / 256;
        marks.assign(static_cast<std::size_t>(words == 0 ? 1 : words), 0u);
        nodes.assign(8, SearchNode{});
        heap.assign(8, nullptr);
        memory.cells = cells.data();
        memory.cell_capacity = width * height;
        memory.marks = marks.data();
        memory.mark_capacity = static_cast<int32_t>(marks.size());
        memory.nodes = nodes.data();
        memory.node_capacity = static_cast<int32_t>(nodes.size());
        memory.heap = heap.data();
        memory.heap_capacity = static_cast<int32_t>(heap.size());
        search.free_head = -1;
        search.high_water = 0;
        search.heap_count = 0;
        search.root_pending = 0;
        search.capacity = 8;
    }
};

int32_t take_budget(
    uint32_t tick,
    int32_t stamp,
    int32_t retry,
    int32_t count,
    int32_t limit,
    bool floater,
    uint32_t motion
) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = tick;
    game->players[0].index = 0;
    KingdomsUnit unit{};
    unit.motion = motion;
    Fake fake;
    fake.seat = &game->players[0];
    fake.def.trait_flags = floater ? OA_KINGDOMS_TRAIT_FLOATER : 0;
    fake.def.min_water_depth = floater ? 1 : 0;
    PathSearch search{};
    search.seat_cursor = 0;
    search.seat_stamp[0] = stamp;
    search.retry = retry;
    PathSearchMemory memory{};
    memory.unit = &unit;
    int32_t counts[11] = {};
    counts[0] = count;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = limit;
    int32_t out = -1;
    OA_CHECK(path_budget_from_tick_age(search, memory, &out, world, fake.hooks()) == &out);
    if (stamp == 0) {
        OA_CHECK(search.seat_stamp[0] == static_cast<int32_t>(tick));
    }
    return out;
}

void check_budget_values() {
    OA_CHECK(take_budget(10, 10, 0, 0, 10, false, 0) == 98304);
    OA_CHECK(take_budget(10, 10, 0, 0, 10, true, 1) == 196608);
    OA_CHECK(take_budget(16, 10, 0, 0, 10, false, 0) == 98304);
    OA_CHECK(take_budget(16, 10, 0, 11, 10, false, 0) == 104857);
    OA_CHECK(take_budget(17, 10, 0, 0, 10, false, 0) == 98304);
    OA_CHECK(take_budget(18, 10, 0, 0, 10, false, 0) == 131072);
    OA_CHECK(take_budget(18, 10, 0, 11, 10, false, 0) == 137625);
    OA_CHECK(take_budget(310, 10, 0, 0, 10, false, 0) == 9699328);
    OA_CHECK(take_budget(309, 10, 0, 0, 10, false, 0) == 9666560);
    OA_CHECK(take_budget(311, 10, 0, 0, 10, false, 0) == 9699328);
    OA_CHECK(take_budget(10, 10, 0, 10, 10, false, 0) == 98304);
    OA_CHECK(take_budget(19, 10, 0, 5, 5, false, 0) == 163840);
    OA_CHECK(take_budget(11, 10, 0, 0, 1, true, 1) == 196608);
    OA_CHECK(take_budget(10, 10, 1, 0, 10, false, 0) == 851968);
    OA_CHECK(take_budget(40, 0, 0, 0, 10, false, 0) == 98304);
}

void check_mark_cell() {
    Board board;
    board.bind(16, 4);
    path_mark_cell(board.search, board.memory, 7, 0);
    OA_CHECK(board.cells[7].mark == 4);
    OA_CHECK(board.marks[0] == 1u);
    path_mark_cell(board.search, board.memory, 16, 0);
    OA_CHECK(board.cells[7].mark == 4);
    board.bind(256, 2);
    path_mark_cell(board.search, board.memory, 0, 1);
    OA_CHECK(board.marks[1] == 1u);
    OA_CHECK(board.marks[0] == 0u);
    OA_CHECK(board.cells[256].mark == 4);
}

void check_expand_new_node() {
    Board board;
    board.bind(8, 8);
    board.search.direction_cost[0] = 3;
    board.search.step_cost[0] = 4;
    board.search.cost_class_other = 10;
    board.search.cost_limit = 10;
    board.search.budget = 65536;
    board.search.navigator = 9;
    PathParent parent{};
    parent.x = 2;
    parent.y = 2;
    parent.g = 5;
    PathCell origin{};
    Fake fake;
    fake.cost_value = 2;
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    PathCell& next = board.cells[8 * 1 + 2];
    OA_CHECK(next.mark == 5);
    OA_CHECK(next.direction == 0);
    OA_CHECK(next.node_index == 0);
    OA_CHECK(board.marks[0] == 2u);
    OA_CHECK(board.nodes[0].g == 22);
    OA_CHECK(board.nodes[0].key == 24);
    OA_CHECK(board.nodes[0].depth == 1);
    OA_CHECK(board.nodes[0].x == 2);
    OA_CHECK(board.nodes[0].y == 1);
    OA_CHECK(board.heap[0] == &board.nodes[0]);
    OA_CHECK(board.search.heap_count == 1);
    OA_CHECK(fake.terrain_calls == 1);
    OA_CHECK(fake.last_direction == 0);
    OA_CHECK(fake.cost_calls == 1);

    board.bind(8, 8);
    board.heap.assign(16, nullptr);
    board.memory.heap = board.heap.data();
    board.memory.heap_capacity = 16;
    for (int32_t slot = 0; slot < 8; ++slot) {
        board.heap[static_cast<std::size_t>(slot)] = &board.nodes[1];
    }
    board.nodes[1].key = 0;
    board.search.heap_count = 8;
    board.search.capacity = 8;
    board.search.direction_cost[0] = 0;
    board.search.step_cost[0] = 0;
    board.search.cost_limit = 100;
    board.search.budget = 0;
    parent.x = 2;
    parent.y = 2;
    parent.g = 0;
    origin = PathCell{};
    fake.terrain_kind = 6;
    fake.cost_value = 1;
    fake.grow_calls = 0;
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(fake.grow_calls == 1);
    OA_CHECK(fake.grow_request == -1);
}

void check_expand_edges() {
    Board board;
    board.bind(8, 8);
    PathParent parent{};
    PathCell origin{};
    origin.direction = 0;
    Fake fake;
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(origin.node_index == 0);
    OA_CHECK(fake.terrain_calls == 0);

    board.bind(8, 8);
    parent.x = 3;
    parent.y = 3;
    board.cells[8 * 2 + 2].mark = 2;
    origin = PathCell{};
    path_expand_neighbor(board.search, board.memory, parent, origin, 1, fake.hooks());
    OA_CHECK(board.cells[8 * 2 + 2].node_index == 1);
    OA_CHECK(fake.terrain_calls == 0);

    board.bind(8, 8);
    board.search.direction_cost[0] = 1;
    board.search.step_cost[0] = 1;
    board.search.cost_class_other = 1;
    board.search.cost_limit = 0;
    parent.x = 2;
    parent.y = 2;
    parent.g = 0;
    origin = PathCell{};
    fake.cost_value = 5;
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(board.cells[8 * 1 + 2].mark == 1);

    board.bind(8, 8);
    board.search.cost_class_5 = 20;
    board.search.direction_cost[0] = 0;
    board.search.step_cost[0] = 0;
    board.search.cost_limit = 100;
    board.search.budget = 0;
    parent.g = 0;
    origin = PathCell{};
    fake.terrain_calls = 0;
    fake.cost_value = 1;
    fake.terrain_kind = 5;
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK((board.cells[8 * 1 + 2].mark & 0x40) == 0x40);
    OA_CHECK(board.nodes[0].step_cost == 20);

    board.bind(8, 8);
    board.cells[8 * 1 + 2].mark = 1;
    board.cells[8 * 1 + 2].node_index = 4;
    board.nodes[0].g = 5;
    board.nodes[0].key = 9;
    board.nodes[0].step_cost = 1;
    board.nodes[0].heap_index = 0;
    board.search.direction_cost[0] = 100;
    board.search.step_cost[0] = 100;
    parent.g = 0;
    origin = PathCell{};
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(board.cells[8 * 1 + 2].node_index == 0);
    OA_CHECK(board.nodes[0].g == 5);

    board.cells[8 * 1 + 1].mark = 1;
    board.cells[8 * 1 + 1].node_index = 0;
    board.nodes[0].g = 100;
    board.nodes[0].key = 40;
    board.nodes[0].step_cost = 1;
    board.nodes[0].heap_index = 0;
    board.search.direction_cost[1] = 1;
    board.search.step_cost[1] = 1;
    board.search.extra_cost = 7;
    board.search.depth_limit = 4;
    parent.depth = 1;
    parent.g = 3;
    origin.direction = 0;
    path_expand_neighbor(board.search, board.memory, parent, origin, 1, fake.hooks());
    OA_CHECK(board.nodes[0].g == 13);
    OA_CHECK(board.nodes[0].key == -47);

    board.bind(8, 8);
    fake.terrain_kind = 3;
    fake.terrain_calls = 0;
    fake.cost_calls = 0;
    parent.x = 2;
    parent.y = 2;
    parent.g = 0;
    origin = PathCell{};
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(board.cells[8 * 1 + 2].mark == 3);
    OA_CHECK(fake.cost_calls == 0);

    board.bind(8, 8);
    board.cells[8 * 1 + 2].mark = 0x08;
    board.search.cost_limit = 100;
    board.search.budget = 0;
    board.search.direction_cost[0] = 0;
    board.search.step_cost[0] = 0;
    fake.terrain_kind = 3;
    fake.cost_calls = 0;
    fake.cost_value = 1;
    origin = PathCell{};
    path_expand_neighbor(board.search, board.memory, parent, origin, 0, fake.hooks());
    OA_CHECK(fake.cost_calls == 1);
}

void check_pop() {
    Board board;
    board.bind(8, 8);
    board.search.heap_count = 1;
    board.search.capacity = 8;
    board.nodes[0].x = 1;
    board.nodes[0].y = 1;
    board.nodes[0].heap_index = 0;
    board.heap[0] = &board.nodes[0];
    board.cells[8 * 1 + 1].mark = 4;
    Fake fake;
    OA_CHECK(path_pop_and_expand(board.search, board.memory, fake.hooks()) == 1);
    OA_CHECK(board.search.found_cell == 0x00010001u);
    OA_CHECK(board.search.expand_count == 1);
    OA_CHECK(fake.terrain_calls == 0);

    board.bind(8, 8);
    board.search.heap_count = 1;
    board.search.expand_count = 100;
    board.search.budget = 10;
    board.nodes[0].x = 1;
    board.nodes[0].y = 1;
    board.heap[0] = &board.nodes[0];
    board.search.neighbor_span = 0;
    OA_CHECK(path_pop_and_expand(board.search, board.memory, fake.hooks()) == 0);
    OA_CHECK(board.search.budget == 10 + 0x28f);
    OA_CHECK(fake.terrain_calls == 1);
    OA_CHECK((board.cells[9].mark & 2) == 2);

    board.search.budget = 0x320000;
    board.search.expand_count = 100;
    board.search.neighbor_span = -1;
    fake.terrain_calls = 0;
    OA_CHECK(path_pop_and_expand(board.search, board.memory, fake.hooks()) == 0);
    OA_CHECK(board.search.budget == 0x320000);
    OA_CHECK(fake.terrain_calls == 0);
}

void check_trace_and_world() {
    Board board;
    board.bind(8, 8);
    KingdomsUnit unit{};
    set_route(unit, 0);
    board.memory.unit = &unit;
    board.search.found_cell = 0x00020001u;
    board.search.start_x = 3;
    board.search.start_y = 4;
    board.search.straight_flag = 1;
    Fake fake;
    fake.shift.along_x = 1;
    fake.shift.along_y = 0;
    path_trace_waypoints(board.search, board.memory, 1, fake.hooks());
    OA_CHECK(route_of(unit) == 1u);
    OA_CHECK(fake.store_count == 2);
    OA_CHECK(fake.stored[0].x == 56);
    OA_CHECK(fake.stored[0].y == 64);
    OA_CHECK(fake.stored[1].x == 24);

    set_route(unit, 0);
    board.search.straight_flag = 0;
    board.search.around_flag = 1;
    path_trace_waypoints(board.search, board.memory, 1, fake.hooks());
    OA_CHECK(route_of(unit) == 2u);

    set_route(unit, 0);
    board.search.around_flag = 0;
    board.search.cost_limit = 1;
    board.search.found_cell = 0;
    board.search.start_x = 0;
    board.search.start_y = 0;
    board.cells[0].direction = 0;
    path_trace_waypoints(board.search, board.memory, 0, fake.hooks());
    OA_CHECK(route_of(unit) == 4u);

    board.bind(8, 8);
    set_route(unit, 0);
    board.memory.unit = &unit;
    board.search.cost_limit = 0;
    board.search.found_cell = 0x00000002u;
    board.search.start_x = 0;
    board.search.start_y = 0;
    board.cells[2].direction = 0;
    board.cells[2].mark = 0;
    board.cells[8 * 1 + 2].direction = 6;
    board.cells[8 * 1 + 1].direction = 4;
    board.cells[1].direction = 6;
    fake.def.speed_byte = 0;
    fake.shift = FootprintShift{};
    path_trace_waypoints(board.search, board.memory, 0, fake.hooks());
    OA_CHECK(route_of(unit) == 8u);
    OA_CHECK(fake.store_count == 5);
    OA_CHECK(fake.stored[0].x == 0);
    OA_CHECK(fake.stored[1].x == 16);
    OA_CHECK(fake.stored[4].x == 32);

    board.search.found_cell = 4000;
    board.search.start_x = 0;
    board.search.start_y = 0;
    fake.shift.along_x = 1;
    path_trace_waypoints(board.search, board.memory, 1, fake.hooks());
    OA_CHECK(fake.stored[1].x == static_cast<int16_t>(64008));

    board.bind(64, 1);
    set_route(unit, 0);
    board.memory.unit = &unit;
    board.search.cost_limit = 0;
    board.search.straight_flag = 0;
    board.search.around_flag = 0;
    board.search.found_cell = 50;
    board.search.start_x = 0;
    board.search.start_y = 0;
    for (int32_t x = 1; x <= 50; ++x) {
        board.cells[static_cast<std::size_t>(x)].direction = 6;
    }
    board.cells[50].mark = 0x40;
    fake.def.speed_byte = 1;
    fake.shift = FootprintShift{};
    path_trace_waypoints(board.search, board.memory, 0, fake.hooks());
    OA_CHECK(route_of(unit) == 2u);
}

void check_prepare() {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 10;
    game->players[0].index = 0;
    KingdomsUnit unit{};
    unit.motion = 1;
    unit.cell[0] = 2;
    unit.cell[1] = 3;
    unit.footprint_x = 4;
    set_route(unit, 0x1f);
    Board board;
    board.bind(8, 8);
    board.memory.unit = &unit;
    board.search.seat_stamp[0] = 10;
    Fake fake;
    fake.seat = &game->players[0];
    fake.def.turn_rate = 0;
    fake.def.road_multiplier = 0;
    fake.def.speed_byte = 1;
    PathSearchWorld world{};
    world.game = game.get();
    int32_t counts[11] = {};
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = 10;
    path_prepare_search(board.search, board.memory, 0x5a000000u, world, fake.hooks());
    OA_CHECK(board.search.budget == 98304);
    OA_CHECK(route_of(unit) == 0x10u);
    OA_CHECK(board.search.cost_class_7 == 8);
    OA_CHECK(board.search.cost_class_other == 0x18);
    OA_CHECK(board.search.cost_class_4 == 0x30);
    OA_CHECK(board.search.cost_class_5 == 0x50);
    OA_CHECK(board.search.step_cost[0] == 0);
    OA_CHECK(board.search.step_cost[1] == 0x50);
    OA_CHECK(board.search.step_cost[2] == 0x78);
    OA_CHECK(board.search.step_cost[3] == 0xa0);
    OA_CHECK(board.search.step_cost[4] == 0xc8);
    OA_CHECK(board.search.step_cost[7] == 0x50);
    OA_CHECK(board.search.extra_cost == 0x88);
    OA_CHECK(board.search.depth_limit == 7);
    OA_CHECK(board.search.direction_cost[0] == 0);
    OA_CHECK(fake.mark_reads == 2);
    OA_CHECK(fake.prime_flag == 0);
    OA_CHECK(fake.probe_tag == 0x5a);
    OA_CHECK(board.search.stored_cell_cost == 1);
    OA_CHECK(board.search.cleared == 0);
    OA_CHECK(board.search.start_x == 2);
    OA_CHECK(board.search.start_y == 3);

    set_route(unit, 1);
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(route_of(unit) == 0);
    set_route(unit, 2);
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(route_of(unit) == 0);
    set_route(unit, 4);
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(route_of(unit) == 0);
    set_route(unit, 8);
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(route_of(unit) == 0);

    fake.def.turn_rate = 201;
    fake.mark_reads = 0;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(fake.mark_reads == 11);
    OA_CHECK(board.search.step_cost[1] == 79);
    OA_CHECK(board.search.step_cost[2] == 119);
    OA_CHECK(board.search.step_cost[3] == 159);
    OA_CHECK(board.search.step_cost[4] == 199);
    OA_CHECK(board.search.extra_cost == 135);
    OA_CHECK(board.search.depth_limit == 6);

    fake.def.turn_rate = 500;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.step_cost[1] == 50);

    fake.def.turn_rate = 1000;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.step_cost[1] == 0);
    OA_CHECK(board.search.extra_cost == 0x10);
    OA_CHECK(board.search.depth_limit == 4);

    fake.def.turn_rate = 0;
    fake.def.trait_flags = OA_KINGDOMS_TRAIT_FLOATER;
    fake.def.min_water_depth = 1;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.budget == 196608);
    OA_CHECK(board.search.cost_class_4 == 0x140);
    OA_CHECK(board.search.extra_cost == 680);
    OA_CHECK(board.search.depth_limit == 14);

    fake.def.trait_flags = 0;
    fake.def.min_water_depth = 0;
    fake.def.road_multiplier = 0x14000;
    fake.def.turn_rate = 0;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.cost_class_other == 30);
    OA_CHECK(board.search.cost_class_4 == 60);
    OA_CHECK(board.search.cost_class_5 == 100);
    OA_CHECK(board.search.cost_class_7 == 8);

    fake.def.road_multiplier = 0x13fff;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.cost_class_other == 0x18);
    fake.def.road_multiplier = -1;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.cost_class_4 == 0x30);

    fake.marks = 0x800;
    fake.def.turn_rate = 800;
    fake.def.road_multiplier = 32768;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.step_cost[1] == 60);
    fake.marks = 0x1000;
    fake.def.road_multiplier = 0;
    fake.def.water_multiplier = 32768;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.step_cost[1] == 60);
    fake.marks = 0;
    fake.def.turn_rate = 0;
    fake.def.water_multiplier = 0;

    board.search.seat_stamp[0] = 10;
    game->sim_tick = 310;
    fake.def.road_multiplier = 0;
    fake.def.trait_flags = 0;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.search.budget == 1310720);

    fake.blocked_value = 1;
    fake.note_code = 0;
    board.memory.unit = &unit;
    path_prepare_search(board.search, board.memory, 3, world, fake.hooks());
    OA_CHECK(fake.note_code == 0x1000);
    OA_CHECK(fake.store_count == 0);
    OA_CHECK(board.memory.unit == nullptr);
    OA_CHECK(fake.restamp_calls > 0);

    board.memory.unit = &unit;
    unit.cell[0] = 80;
    fake.blocked_value = 0;
    path_prepare_search(board.search, board.memory, 3, world, fake.hooks());
    OA_CHECK(fake.note_code == 0x2000);
    OA_CHECK(board.memory.unit == nullptr);

    int16_t* pairs = static_cast<int16_t*>(std::malloc(4 * sizeof(int16_t)));
    OA_CHECK(pairs != nullptr);
    pairs[0] = 1;
    pairs[1] = 1;
    pairs[2] = 4;
    pairs[3] = 4;
    fake.probe_begin = pairs;
    fake.probe_end = pairs + 4;
    board.memory.unit = &unit;
    unit.cell[0] = 2;
    unit.cell[1] = 3;
    board.search.retry = 3;
    path_prepare_search(board.search, board.memory, 0, world, fake.hooks());
    OA_CHECK(board.cells[8 * 1 + 1].mark == 4);
    OA_CHECK(board.search.nearest_x == 1);
    OA_CHECK(board.search.nearest_y == 1);
    OA_CHECK(fake.prime_flag == 1);
}

void check_release() {
    Board board;
    board.bind(4, 4);
    KingdomsUnit unit{};
    PathSearchGoal goal;
    PathSearchGoal other;
    board.memory.unit = &unit;
    board.memory.goal = &goal;
    board.search.footprint = 9;
    board.search.navigator = 4;
    Fake fake;
    path_release_search_if_match(board.search, board.memory, &other, fake.hooks());
    OA_CHECK(board.memory.unit == &unit);
    OA_CHECK(fake.restamp_calls == 0);
    path_release_search_if_match(board.search, board.memory, &goal, fake.hooks());
    OA_CHECK(board.search.release_count == 1);
    OA_CHECK(fake.restamp_calls == 1);
    OA_CHECK(fake.restamp_foot == 9u);
    OA_CHECK(board.memory.unit == nullptr);
    OA_CHECK(board.memory.goal == nullptr);
    OA_CHECK(board.search.navigator == 0);
    OA_CHECK(board.search.footprint == 0);

    board.memory.unit = &unit;
    board.search.footprint = 3;
    board.search.navigator = 8;
    board.memory.goal = &goal;
    path_release_search(board.search, board.memory, fake.hooks());
    OA_CHECK(board.memory.unit == nullptr);
    OA_CHECK(board.search.footprint == 0);
    OA_CHECK(board.search.navigator == 8);
    OA_CHECK(board.memory.goal == &goal);
}

void check_free_grid() {
    PathSearchMemory memory{};
    memory.mask_block = std::malloc(4);
    memory.grid_block = std::malloc(4);
    memory.node_block = std::malloc(4);
    memory.heap_block = std::malloc(4);
    OA_CHECK(memory.mask_block != nullptr);
    path_free_search_grid(memory);
    OA_CHECK(memory.mask_block != nullptr);
    PathSearchMemory empty{};
    path_free_search_grid(empty);
}

void fill_seat(KingdomsPlayer& seat, uint8_t status, uint8_t index, uint8_t live) {
    seat.occupied = 1;
    seat.status = status;
    seat.index = index;
    seat.units_live = live;
}

void check_advance() {
    auto game = std::make_unique<KingdomsGame>();
    game->player_count = 1;
    game->sim_tick = 20;
    fill_seat(game->players[0], 1, 0, 1);
    fill_seat(game->players[1], 1, 1, 0);
    int32_t counts[11] = {};
    counts[0] = 1;
    counts[1] = 1;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = 10;
    world.visit_modulus = 3;
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.motion = 1;
    unit.cell[0] = 1;
    unit.cell[1] = 1;
    unit.footprint_x = 0;
    PathSearchGoal goal;
    Board board;
    board.bind(8, 8);
    board.memory.unit = &unit;
    board.memory.goal = &goal;
    board.search.phase = 0;
    board.search.seat_cursor = 0;
    board.search.share_numerator = 100;
    Fake fake;
    fake.seat = &game->players[0];
    fake.goal = &goal;
    fake.def.turn_rate = 0;
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(board.search.pass_count == 1);
    OA_CHECK(board.search.worked_count == 1);
    OA_CHECK(board.search.budget_left == -404);
    OA_CHECK(board.search.seat_share[0] == -420);
    OA_CHECK(board.search.seat_share[1] == 16);
    OA_CHECK(board.search.phase == 1);
    OA_CHECK(fake.prime_calls == 1);

    PathSearch skipped{};
    skipped.share_numerator = 100;
    path_advance_seat_searches(skipped, board.memory, 0, world, fake.hooks());
    OA_CHECK(skipped.pass_count == 0);
    game->player_count = 0;
    path_advance_seat_searches(skipped, board.memory, 1, world, fake.hooks());
    OA_CHECK(skipped.pass_count == 0);
    game->player_count = 1;

    PathSearch empty{};
    empty.share_numerator = 100;
    counts[0] = 0;
    counts[1] = 0;
    path_advance_seat_searches(empty, board.memory, 1, world, fake.hooks());
    OA_CHECK(empty.pass_count == 1);
    OA_CHECK(empty.empty_count == 1);

    counts[0] = 1;
    game->players[0].status = 2;
    PathSearch status_b{};
    status_b.share_numerator = 10;
    board.memory.unit = nullptr;
    path_advance_seat_searches(status_b, board.memory, 1, world, fake.hooks());
    OA_CHECK(status_b.empty_count == 0);
    game->players[0].status = 4;
    PathSearch status_bad{};
    status_bad.share_numerator = 10;
    path_advance_seat_searches(status_bad, board.memory, 1, world, fake.hooks());
    OA_CHECK(status_bad.empty_count == 1);
    game->players[0].status = 1;
    game->players[0].index = 10;
    PathSearch index_ten{};
    path_advance_seat_searches(index_ten, board.memory, 1, world, fake.hooks());
    OA_CHECK(index_ten.empty_count == 1);

    game->players[0].index = 0;
    game->players[0].occupied = 0;
    fill_seat(game->players[10], 1, 3, 1);
    counts[0] = 0;
    counts[10] = 4;
    PathSearch past{};
    past.share_numerator = 10;
    path_advance_seat_searches(past, board.memory, 1, world, fake.hooks());
    OA_CHECK(past.empty_count == 1);
    OA_CHECK(past.pass_count == 1);
}

void check_give_up_square() {
    auto game = std::make_unique<KingdomsGame>();
    game->player_count = 1;
    game->sim_tick = 4;
    fill_seat(game->players[0], 3, 0, 1);
    int32_t counts[11] = {};
    counts[0] = 2;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.visit_modulus = 1;
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.motion = 1;
    Board board;
    board.bind(4, 4);
    board.memory.unit = &unit;
    board.search.phase = 4;
    board.search.retry = 3;
    board.search.share_numerator = 10;
    board.search.navigator = 1;
    Fake fake;
    fake.seat = &game->players[0];
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(fake.terrain_calls == 81);
    OA_CHECK(fake.blocked_calls == 81);
    OA_CHECK(fake.zero_directions == 81);
    OA_CHECK(fake.store_count == 0);
    OA_CHECK(board.memory.unit == nullptr);
    OA_CHECK(board.search.worked_count == 1);
    OA_CHECK(fake.restamp_calls == 1);
}

void check_step_costs() {
    auto game = std::make_unique<KingdomsGame>();
    game->player_count = 1;
    game->sim_tick = 1;
    fill_seat(game->players[0], 1, 0, 1);
    int32_t counts[11] = {};
    counts[0] = 1;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = 10;
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE;
    unit.motion = 1;
    Board board;
    board.bind(8, 8);
    board.memory.unit = &unit;
    board.search.phase = 2;
    board.search.heap_count = 1;
    board.search.capacity = 8;
    board.search.expand_count = 0;
    board.search.expand_limit = 50;
    board.search.neighbor_span = -1;
    board.search.share_numerator = 10;
    board.search.start_x = 1;
    board.search.start_y = 1;
    board.nodes[0].x = 1;
    board.nodes[0].y = 1;
    board.nodes[0].heap_index = 0;
    board.heap[0] = &board.nodes[0];
    Fake fake;
    fake.seat = &game->players[0];
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(board.search.step_spent == 10);
    OA_CHECK(board.search.neighbor_span == 2);

    board.bind(8, 8);
    board.memory.unit = &unit;
    board.search.phase = 2;
    board.search.heap_count = 1;
    board.search.capacity = 8;
    board.search.expand_count = 0;
    board.search.expand_limit = 50;
    board.search.neighbor_span = -1;
    board.search.share_numerator = 10;
    board.search.start_x = 1;
    board.search.start_y = 1;
    board.nodes[0].x = 1;
    board.nodes[0].y = 1;
    board.nodes[0].heap_index = 0;
    board.heap[0] = &board.nodes[0];
    board.cells[9].mark = 4;
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(board.search.step_spent == 60);
}

void check_hold_releases() {
    auto game = std::make_unique<KingdomsGame>();
    game->player_count = 1;
    game->sim_tick = 1;
    fill_seat(game->players[0], 1, 0, 1);
    int32_t counts[11] = {};
    counts[0] = 1;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = 10;
    KingdomsUnit unit{};
    unit.flags = OA_KINGDOMS_UNIT_ALIVE | 0x1000u;
    unit.motion = 1;
    Board board;
    board.bind(4, 4);
    board.memory.unit = &unit;
    board.search.phase = 0;
    board.search.footprint = 1;
    board.search.share_numerator = 10;
    Fake fake;
    fake.seat = &game->players[0];
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(board.search.phase == 0);
    OA_CHECK(fake.prime_calls == 0);
    OA_CHECK(fake.restamp_calls == 1);
    OA_CHECK(board.memory.unit == nullptr);
}

void check_visit_cost() {
    auto game = std::make_unique<KingdomsGame>();
    game->player_count = 1;
    game->sim_tick = 1;
    fill_seat(game->players[0], 1, 0, 1);
    int32_t counts[11] = {};
    counts[0] = 1;
    PathSearchWorld world{};
    world.game = game.get();
    world.active_counts = counts;
    world.active_slots = 11;
    world.path_count_limit = 10;
    world.visit_modulus = 10;
    Board board;
    board.bind(4, 4);
    board.search.share_numerator = 10;
    Fake fake;
    fake.seat = &game->players[0];
    path_advance_seat_searches(board.search, board.memory, 1, world, fake.hooks());
    OA_CHECK(board.search.step_spent == 7);
    OA_CHECK(board.search.budget_left == -4);
}

#ifndef _WIN32
PathSearch* death_search = nullptr;
PathSearchMemory* death_memory = nullptr;
PathSearchWorld* death_world = nullptr;
PathSearchHooks* death_hooks = nullptr;

void call_unset_seat() {
    int32_t out = 0;
    path_budget_from_tick_age(*death_search, *death_memory, &out, *death_world, *death_hooks);
}

void call_unset_store() {
    path_trace_waypoints(*death_search, *death_memory, 1, *death_hooks);
}

void call_full_grid() {
    path_mark_cell(*death_search, *death_memory, 0, 0);
}

void call_full_active() {
    int32_t out = 0;
    path_budget_from_tick_age(*death_search, *death_memory, &out, *death_world, *death_hooks);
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
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = 1;
    KingdomsUnit unit{};
    PathSearch search{};
    PathSearchMemory memory{};
    memory.unit = &unit;
    PathSearchWorld world{};
    world.game = game.get();
    int32_t counts[1] = {0};
    world.active_counts = counts;
    world.active_slots = 1;
    world.path_count_limit = 10;
    Fake fake;
    fake.seat = &game->players[0];
    PathSearchHooks hooks = fake.hooks();
    hooks.seat_of = nullptr;
    death_search = &search;
    death_memory = &memory;
    death_world = &world;
    death_hooks = &hooks;
    expect_program_end("not implemented: seat_of\n", call_unset_seat);

    hooks = fake.hooks();
    hooks.store_waypoints = nullptr;
    search.found_cell = 0;
    search.start_x = 0;
    search.start_y = 0;
    death_hooks = &hooks;
    expect_program_end("not implemented: path_store_waypoints\n", call_unset_store);

    Board board;
    board.bind(4, 4);
    board.memory.cell_capacity = 0;
    death_search = &board.search;
    death_memory = &board.memory;
    expect_program_end("list full: path grid\n", call_full_grid);

    game->players[0].index = 3;
    world.active_slots = 2;
    hooks = fake.hooks();
    death_search = &search;
    death_memory = &memory;
    death_world = &world;
    death_hooks = &hooks;
    expect_program_end("list full: active paths\n", call_full_active);
}
#endif

} // namespace

int main() {
    check_budget_values();
    check_mark_cell();
    check_expand_new_node();
    check_expand_edges();
    check_pop();
    check_trace_and_world();
    check_prepare();
    check_release();
    check_free_grid();
    check_advance();
    check_give_up_square();
    check_step_costs();
    check_hold_releases();
    check_visit_cost();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
