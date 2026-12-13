// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprints, cell grades, shore steps, aim points and spray, against
// hand-built match state. Expected numbers are written out in full.

#include "oa/kingdoms/sim/map/footprint.hpp"

#include "oa/test/check.hpp"

#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <unistd.h>
#include <sys/wait.h>
#include <vector>

namespace {

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::map::AimPosition;
using oa::kingdoms::sim::map::CellGradeWindow;
using oa::kingdoms::sim::map::CellGrader;
using oa::kingdoms::sim::map::FootprintHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::MapWorld;
using oa::kingdoms::sim::map::SeaProbe;
using oa::kingdoms::sim::map::SprayList;
using oa::kingdoms::sim::map::UnitGridCell;
using oa::kingdoms::sim::map::WaterSpray;
using oa::kingdoms::sim::map::footprint_not_implemented;
using oa::kingdoms::sim::map::map_clear_cell_window;
using oa::kingdoms::sim::map::map_clear_footprint_ids;
using oa::kingdoms::sim::map::map_find_passable_cell;
using oa::kingdoms::sim::map::map_footprint_base_height;
using oa::kingdoms::sim::map::map_footprint_clear_of_units;
using oa::kingdoms::sim::map::map_grade_cell;
using oa::kingdoms::sim::map::map_grade_rect;
using oa::kingdoms::sim::map::map_grade_rect_with_edges;
using oa::kingdoms::sim::map::map_link_unit_plot;
using oa::kingdoms::sim::map::map_load_window_grade;
using oa::kingdoms::sim::map::map_refresh_footprint;
using oa::kingdoms::sim::map::map_resolve_aim_position;
using oa::kingdoms::sim::map::map_sample_above_sea;
using oa::kingdoms::sim::map::map_stamp_footprint;
using oa::kingdoms::sim::map::map_step_spray_list;
using oa::kingdoms::sim::map::map_step_water_spray;
using oa::kingdoms::sim::map::map_store_window_grade;
using oa::kingdoms::sim::map::map_test_move_cells;
using oa::kingdoms::sim::map::map_test_yard_cells;
using oa::kingdoms::sim::map::map_unlink_unit_plot;
using oa::kingdoms::sim::map::map_visit_units_in_rect;
using oa::kingdoms::sim::map::map_visit_units_in_world_rect;
using oa::kingdoms::sim::map::map_walk_until_shore_change;

uint8_t hook_cell_height(void*, int16_t, int16_t);
int32_t hook_ground_height(void*, int32_t, int32_t, int32_t);
uint32_t hook_motion_tick(void*, oa::kingdoms::oa_ref32);
void hook_note_motion(void*, oa::kingdoms::oa_ref32, uint32_t);
void hook_retarget(void*, KingdomsUnit&, uint32_t);
void hook_unlink_grid(void*, KingdomsUnit&);
void hook_stamp_class(void*, KingdomsUnit&);
void hook_refresh(void*, uint32_t, uint32_t);
void hook_grow(void*, uint32_t, uint32_t);
void hook_aim_piece(void*, int32_t[3], KingdomsUnit&, int16_t);
uint8_t hook_cruise_extra(void*, const KingdomsUnit&);
uint32_t* hook_grid_link(void*, KingdomsUnit&);
const uint8_t* hook_yard_bytes(void*, const KingdomsUnit&);

struct TestWorld {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::vector<MapPlot> plots;
    std::vector<KingdomsUnit> units;
    std::vector<KingdomsUnitDef> defs;
    std::vector<KingdomsFeature> features;
    std::vector<UnitGridCell> grid;
    std::vector<uint16_t> sight;
    std::vector<uint8_t> yard{0};
    std::vector<uint8_t> los;
    MapWorld world{};
    FootprintHooks hooks{};
    uint32_t link_word = 1;
    uint32_t retarget = 0;
    int motion_reads = 0;
    uint32_t motion_tick_value = 0;
    uint32_t noted_motion = 0;
    uint32_t noted_tick = 0;
    int class_stamps = 0;
    int grid_unlinks = 0;
    uint32_t grow_origin = 0;
    uint32_t grow_extent = 0;
    uint32_t refresh_origin = 0;
    uint32_t refresh_extent = 0;
    int32_t ground = -1;
    int ground_reads = 0;
    int height_reads = 0;
    bool height_grid = false;
    uint8_t flat_height = 0;
    uint8_t heights[64][64]{};
    int aim_calls = 0;
    int32_t aim_point[3]{};
    uint8_t cruise_byte = 0;
    std::vector<uint16_t> visited;

    void resize_map(int32_t width, int32_t height) {
        game->map_tiles_x = width;
        game->map_tiles_y = height;
        plots.assign(static_cast<std::size_t>(width * height), MapPlot{});
        for (MapPlot& plot : plots)
            plot.feature = 0xffff;
    }

    MapPlot& at(int32_t x, int32_t z) {
        return plots[static_cast<std::size_t>(z * game->map_tiles_x + x)];
    }

    void bind() {
        world.game = game.get();
        world.plots = plots.empty() ? nullptr : plots.data();
        world.units = units.empty() ? nullptr : units.data();
        world.units_end =
            units.empty() ? nullptr : units.data() + static_cast<std::ptrdiff_t>(units.size()) - 1;
        world.definitions = defs.empty() ? nullptr : defs.data();
        world.definition_count = static_cast<int32_t>(defs.size());
        world.features = features.empty() ? nullptr : features.data();
        world.unit_grid = grid.empty() ? nullptr : grid.data();
        world.sight_words = sight.empty() ? nullptr : sight.data();
        hooks.context = this;
        hooks.cell_height = hook_cell_height;
        hooks.ground_height = hook_ground_height;
        hooks.motion_tick = hook_motion_tick;
        hooks.note_motion_tick = hook_note_motion;
        hooks.retarget_grid_link = hook_retarget;
        hooks.unlink_grid_unit = hook_unlink_grid;
        hooks.stamp_class_grids = hook_stamp_class;
        hooks.refresh_window = hook_refresh;
        hooks.grow_footprint = hook_grow;
        hooks.aim_piece_point = hook_aim_piece;
        hooks.cruise_extra = hook_cruise_extra;
        hooks.grid_link = hook_grid_link;
        hooks.yard_bytes = hook_yard_bytes;
    }
};

TestWorld* active = nullptr;

uint8_t hook_cell_height(void* context, int16_t x, int16_t z) {
    auto* test = static_cast<TestWorld*>(context);
    test->height_reads += 1;
    if (!test->height_grid)
        return test->flat_height;
    return test->heights[z][x];
}

int32_t hook_ground_height(void* context, int32_t, int32_t, int32_t) {
    auto* test = static_cast<TestWorld*>(context);
    test->ground_reads += 1;
    return test->ground;
}

uint32_t hook_motion_tick(void* context, oa::kingdoms::oa_ref32) {
    auto* test = static_cast<TestWorld*>(context);
    test->motion_reads += 1;
    return test->motion_tick_value;
}

void hook_note_motion(void* context, oa::kingdoms::oa_ref32 motion, uint32_t tick) {
    auto* test = static_cast<TestWorld*>(context);
    test->noted_motion = motion;
    test->noted_tick = tick;
}

void hook_retarget(void* context, KingdomsUnit&, uint32_t word) {
    static_cast<TestWorld*>(context)->retarget = word;
}

void hook_unlink_grid(void* context, KingdomsUnit&) {
    static_cast<TestWorld*>(context)->grid_unlinks += 1;
}

void hook_stamp_class(void* context, KingdomsUnit&) {
    static_cast<TestWorld*>(context)->class_stamps += 1;
}

void hook_refresh(void* context, uint32_t origin, uint32_t extent) {
    auto* test = static_cast<TestWorld*>(context);
    test->refresh_origin = origin;
    test->refresh_extent = extent;
}

void hook_grow(void* context, uint32_t origin, uint32_t extent) {
    auto* test = static_cast<TestWorld*>(context);
    test->grow_origin = origin;
    test->grow_extent = extent;
}

void hook_aim_piece(void* context, int32_t out[3], KingdomsUnit&, int16_t) {
    auto* test = static_cast<TestWorld*>(context);
    test->aim_calls += 1;
    out[0] = test->aim_point[0];
    out[1] = test->aim_point[1];
    out[2] = test->aim_point[2];
}

uint8_t hook_cruise_extra(void* context, const KingdomsUnit&) {
    return static_cast<TestWorld*>(context)->cruise_byte;
}

uint32_t* hook_grid_link(void* context, KingdomsUnit&) {
    return &static_cast<TestWorld*>(context)->link_word;
}

const uint8_t* hook_yard_bytes(void* context, const KingdomsUnit&) {
    return static_cast<TestWorld*>(context)->yard.data();
}

void remember_unit(void* context, KingdomsUnit& unit) {
    static_cast<TestWorld*>(context)->visited.push_back(unit.slot_index);
}

void expect_abort(void (*call)(), const char* text) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_fds[1], STDERR_FILENO) != -1) {
            close(pipe_fds[0]);
            close(pipe_fds[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_fds[1]);
    char got[160] = {};
    const ssize_t size = read(pipe_fds[0], got, sizeof got - 1);
    close(pipe_fds[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(size > 0);
    OA_CHECK(std::strcmp(got, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void abort_window() {
    CellGradeWindow window{};
    map_clear_cell_window(window, 5, 7);
    static_cast<void>(map_load_window_grade(window, 4, 7));
}

void abort_ground() {
    SeaProbe probe{};
    probe.limit = 4;
    static_cast<void>(map_sample_above_sea(probe, 4, *active->game, FootprintHooks{}));
}

void abort_seat() {
    active->units[0].flags = 0x01000000u | 0x00800000u | 1u;
    active->units[0].seat = 11;
    active->units[0].cell[0] = 2;
    active->units[0].cell[1] = 2;
    active->units[0].footprint_x = 1;
    active->units[0].footprint_z = 1;
    active->units[0].slot_index = 0;
    active->at(2, 2).ground_unit = 1;
    active->units.resize(2);
    active->units[1].slot_index = 1;
    active->units[1].flags = 0x01000000u;
    active->units[1].seat = 11;
    active->bind();
    map_stamp_footprint(active->units[0], active->world, active->hooks);
}

KingdomsUnitDef& mobile(TestWorld& test) {
    test.defs.resize(1);
    KingdomsUnitDef& def = test.defs[0];
    def.footprint_x = 1;
    def.footprint_z = 1;
    def.bmcode = 1;
    def.max_slope = 255;
    def.max_water_slope = 255;
    return def;
}

void flat_grade(CellGrader& grader) {
    grader = CellGrader{};
    grader.span_x = 1;
    grader.span_z = 1;
    grader.slope_above_hard = 255;
    grader.slope_above_soft = 255;
    grader.slope_below_hard = 255;
    grader.slope_below_soft = 255;
}

void check_lists() {
    OA_CHECK(footprint_not_implemented().empty());
}

void check_window() {
    CellGradeWindow window{};
    for (int32_t index = 0; index < 289; ++index)
        window.cells[index] = 7;
    map_clear_cell_window(window, 5, 7);
    OA_CHECK(window.origin_x == 5);
    OA_CHECK(window.origin_z == 7);
    for (int32_t index = 0; index < 289; ++index)
        OA_CHECK(window.cells[index] == 0);
    map_store_window_grade(window, 5, 8, 3);
    OA_CHECK(window.cells[17] == 4);
    OA_CHECK(window.cells[16] == 0);
    OA_CHECK(window.cells[18] == 0);
    OA_CHECK(map_load_window_grade(window, 5, 8) == 4);
    map_store_window_grade(window, 21, 23, 1);
    OA_CHECK(window.cells[288] == 2);
}

void check_shore() {
    TestWorld test;
    test.resize_map(8, 8);
    test.game->sea_level = 20;
    test.bind();
    int16_t start[2] = {-1, 3};
    int16_t out[2] = {9, 9};
    OA_CHECK(map_walk_until_shore_change(start, 0, out, *test.game, test.hooks) == 0);
    OA_CHECK(test.height_reads == 0);
    OA_CHECK(out[0] == 9);

    test.height_reads = 0;
    test.height_grid = true;
    test.heights[2][3] = 10;
    start[0] = 3;
    start[1] = 3;
    OA_CHECK(map_walk_until_shore_change(start, 0, out, *test.game, test.hooks) == 1);
    OA_CHECK(out[0] == 3);
    OA_CHECK(out[1] == 2);
    OA_CHECK(test.height_reads == 3);

    TestWorld deep;
    deep.resize_map(8, 8);
    deep.game->sea_level = 21;
    deep.height_grid = true;
    deep.heights[4][3] = 10;
    deep.heights[3][3] = 30;
    deep.bind();
    start[0] = 3;
    start[1] = 5;
    OA_CHECK(map_walk_until_shore_change(start, 0, out, *deep.game, deep.hooks) == 1);
    OA_CHECK(out[0] == 3);
    OA_CHECK(out[1] == 3);
    OA_CHECK(deep.height_reads == 4);

    TestWorld wide;
    wide.resize_map(40, 40);
    wide.game->sea_level = 20;
    wide.height_grid = true;
    wide.heights[19][19] = 30;
    wide.bind();
    start[0] = 20;
    start[1] = 20;
    OA_CHECK(map_walk_until_shore_change(start, 2812, out, *wide.game, wide.hooks) == 1);
    OA_CHECK(out[0] == 19);
    OA_CHECK(out[1] == 19);
    OA_CHECK(wide.height_reads == 3);

    TestWorld edge;
    edge.resize_map(8, 8);
    edge.game->sea_level = 20;
    edge.bind();
    start[0] = 3;
    start[1] = 3;
    OA_CHECK(map_walk_until_shore_change(start, 0, out, *edge.game, edge.hooks) == 0);
    OA_CHECK(out[0] == 3);
    OA_CHECK(out[1] == 4095);
}

void check_aim() {
    TestWorld test;
    test.resize_map(4, 4);
    test.units.resize(1);
    test.defs.resize(1);
    test.units[0].def = 0;
    test.units[0].heading = 0x4000;
    test.aim_point[0] = 100;
    test.aim_point[1] = 200;
    test.aim_point[2] = 300;
    test.game->altitude_limit = 50;
    test.link_word = 1;
    test.bind();
    AimPosition aim{};
    aim.flags = 0x0001 | 0x0002;
    aim.carried_unit = 1;
    aim.magnitude = 0x100000;
    int32_t out[3] = {};
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(out[0] == 1048676);
    OA_CHECK(out[1] == 200);
    OA_CHECK(out[2] == 300);
    OA_CHECK(test.aim_calls == 1);

    aim = AimPosition{};
    aim.flags = 0x0001;
    aim.carried_unit = 0;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 0);

    test.link_word = 50;
    aim.carried_unit = 1;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 0);

    aim = AimPosition{};
    aim.flags = 0x0008;
    aim.y = 0x2000000;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(out[1] == 0x1ff0000);
    aim.y = 0x1ff0000;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(out[1] == 0x1ff0000);

    test.defs[0].trait_flags = 0x00400000u;
    test.defs[0].cruise_alt = -2;
    test.game->sea_level = 5;
    aim = AimPosition{};
    aim.plain_unit = 1;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(out[1] == 196608);

    test.defs[0].trait_flags = 0;
    test.defs[0].cruise_alt = 9;
    test.cruise_byte = 7;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(out[1] == 1048576);

    aim.flags = 0x0001 | 0x0080;
    aim.carried_unit = 1;
    test.aim_calls = 0;
    OA_CHECK(map_resolve_aim_position(aim, out, test.world, test.hooks) == 1);
    OA_CHECK(test.aim_calls == 0);
    OA_CHECK(out[1] == 1048576);
}

void check_spray() {
    TestWorld test;
    test.resize_map(2, 2);
    test.game->sea_level = 5;
    test.ground = -1;
    test.bind();
    const uint32_t stored[6] = {
        0xff29dedeu, 0xff25c2c2u, 0xff1f9d9du, 0xff186d6du, 0xff134c4cu, 0xff0f2f2fu
    };
    const uint32_t dyed[6] = {
        0xff29de01u, 0xff25c201u, 0xff1f9d01u, 0xff186d01u, 0xff134c01u, 0xff0f2f01u
    };
    for (int32_t phase = 0; phase < 6; ++phase) {
        WaterSpray spray{};
        spray.phase = phase - 1;
        spray.countdown = 1;
        spray.phase_delay = 4;
        OA_CHECK(
            map_step_water_spray(spray, *test.game, test.hooks) == static_cast<int32_t>(dyed[phase])
        );
        OA_CHECK(spray.phase == phase);
        OA_CHECK(spray.countdown == 4);
        OA_CHECK(spray.phase_value == stored[phase]);
    }
    WaterSpray done{};
    done.phase = 5;
    done.countdown = 1;
    done.phase_delay = 4;
    OA_CHECK(map_step_water_spray(done, *test.game, test.hooks) == 0);
    OA_CHECK(done.phase == 6);

    WaterSpray falling{};
    falling.countdown = 0x105;
    falling.x = 10;
    falling.dx = 3;
    OA_CHECK(map_step_water_spray(falling, *test.game, test.hooks) == 0x101);
    OA_CHECK(falling.x == 13);
    OA_CHECK(falling.countdown == 0x104);

    test.ground = 0x123;
    test.game->sea_level = 0;
    WaterSpray hit{};
    hit.y = 1;
    hit.dy = 4;
    OA_CHECK(map_step_water_spray(hit, *test.game, test.hooks) == 0x100);
    OA_CHECK(hit.y == 5);

    test.ground = 20;
    test.game->sea_level = 0;
    WaterSpray nodes[2]{};
    nodes[0].next = 1;
    nodes[0].prev = 1;
    nodes[1].prev = 0;
    nodes[1].next = 0;
    SprayList list{};
    list.sentinel = 0;
    list.count = 1;
    uint32_t free_head = 0xffffffffu;
    OA_CHECK(map_step_spray_list(list, nodes, 2, free_head, *test.game, test.hooks) == 0);
    OA_CHECK(list.count == 0);
    OA_CHECK(free_head == 1u);
    OA_CHECK(nodes[1].next == 0xffffffffu);

    list.count = 0;
    nodes[0].next = 0;
    OA_CHECK(map_step_spray_list(list, nodes, 2, free_head, *test.game, test.hooks) == 0);
}

void check_sample() {
    TestWorld test;
    test.resize_map(2, 2);
    test.game->sea_level = 10;
    test.ground = 9;
    test.bind();
    SeaProbe probe{};
    probe.limit = 4;
    probe.point[0] = 3;
    OA_CHECK(map_sample_above_sea(probe, 5, *test.game, test.hooks) == 1);
    OA_CHECK(test.ground_reads == 0);
    OA_CHECK(map_sample_above_sea(probe, 4, *test.game, test.hooks) == 0);
    OA_CHECK(test.ground_reads == 1);
    test.ground = 10;
    OA_CHECK(map_sample_above_sea(probe, 4, *test.game, test.hooks) == 1);
}

void prepare_grade(TestWorld& test, uint8_t low, uint8_t high, bool road) {
    test.resize_map(4, 4);
    test.game->sea_level = 10;
    test.at(1, 1).low_height = low;
    test.at(1, 1).high_height = high;
    test.at(1, 1).feature = 0xffff;
    if (road)
        test.at(1, 1).marks = 0x8000;
    test.bind();
}

void check_grade() {
    TestWorld road;
    prepare_grade(road, 10, 10, true);
    CellGrader grader{};
    flat_grade(grader);
    CellGradeWindow window{};
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(grader, road.at(1, 1), 1, 1, window, road.world, road.hooks) == 7);
    OA_CHECK(window.cells[(1 - 0) * 17 + 1] == 8);

    TestWorld plain;
    prepare_grade(plain, 10, 10, false);
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(grader, plain.at(1, 1), 1, 1, window, plain.world, plain.hooks) == 6);

    TestWorld gated;
    prepare_grade(gated, 10, 10, true);
    gated.units.resize(2);
    gated.defs.resize(1);
    gated.units[1].slot_index = 1;
    gated.units[1].flags = 0x01000000u;
    gated.units[1].def = 0;
    gated.units[1].motion = 0;
    gated.defs[0].capability_flags = 0x40000000u;
    gated.at(1, 1).ground_unit = 1;
    gated.at(1, 1).marks = static_cast<uint16_t>(0x8000 | 0x2000);
    gated.bind();
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(grader, gated.at(1, 1), 1, 1, window, gated.world, gated.hooks) == 3);

    TestWorld recent;
    prepare_grade(recent, 10, 10, true);
    recent.units.resize(2);
    recent.defs.resize(1);
    recent.units[1].slot_index = 1;
    recent.units[1].flags = 0x01000000u;
    recent.units[1].def = 0;
    recent.units[1].motion = 4;
    recent.at(1, 1).ground_unit = 1;
    recent.at(1, 1).marks = 0x8000;
    recent.motion_tick_value = 15;
    grader.tick_hard = 10;
    grader.tick_soft = 20;
    recent.bind();
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(
        map_grade_cell(grader, recent.at(1, 1), 1, 1, window, recent.world, recent.hooks) == 2
    );
    OA_CHECK(recent.motion_reads == 1);
    OA_CHECK(
        map_grade_cell(grader, recent.at(1, 1), 1, 1, window, recent.world, recent.hooks) == 2
    );
    OA_CHECK(recent.motion_reads == 1);

    TestWorld blocked;
    prepare_grade(blocked, 10, 10, true);
    blocked.features.resize(1);
    blocked.game->feature_def_count = 1;
    blocked.features[0].flags = 0x20;
    blocked.at(1, 1).feature = 0;
    blocked.bind();
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(
        map_grade_cell(grader, blocked.at(1, 1), 1, 1, window, blocked.world, blocked.hooks) == 0
    );
    OA_CHECK(window.cells[1 * 17 + 1] == 1);
    blocked.at(1, 1).feature = 0xffff;
    OA_CHECK(
        map_grade_cell(grader, blocked.at(1, 1), 1, 1, window, blocked.world, blocked.hooks) == 0
    );

    TestWorld decay;
    prepare_grade(decay, 10, 10, true);
    decay.features.resize(1);
    decay.game->feature_def_count = 1;
    decay.features[0].flags = 0x20 | 0x20000;
    decay.at(1, 1).feature = 0;
    decay.at(1, 1).marks = 0x8000;
    decay.bind();
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(grader, decay.at(1, 1), 1, 1, window, decay.world, decay.hooks) == 1);

    TestWorld slope;
    prepare_grade(slope, 10, 12, false);
    CellGrader tight{};
    flat_grade(tight);
    tight.slope_above_soft = 1;
    tight.slope_above_hard = 3;
    tight.above_limit = -2;
    tight.band_high = -2;
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(tight, slope.at(1, 1), 1, 1, window, slope.world, slope.hooks) == 4);
    slope.at(1, 1).marks = 0x8000;
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_cell(tight, slope.at(1, 1), 1, 1, window, slope.world, slope.hooks) == 7);

    TestWorld band_keep;
    prepare_grade(band_keep, 8, 8, true);
    CellGrader band{};
    flat_grade(band);
    band.band_low = 2;
    band.band_high = 2;
    band.below_limit = 3;
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(
        map_grade_cell(band, band_keep.at(1, 1), 1, 1, window, band_keep.world, band_keep.hooks) ==
        7
    );
    TestWorld band_drop;
    prepare_grade(band_drop, 7, 7, true);
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(
        map_grade_cell(band, band_drop.at(1, 1), 1, 1, window, band_drop.world, band_drop.hooks) ==
        4
    );
}

void check_grade_rect() {
    TestWorld test;
    test.resize_map(4, 4);
    test.game->sea_level = 10;
    for (MapPlot& plot : test.plots) {
        plot.low_height = 10;
        plot.high_height = 10;
        plot.feature = 0xffff;
        plot.marks = 0x8000;
    }
    test.bind();
    CellGrader grader{};
    flat_grade(grader);
    CellGradeWindow window{};
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_rect(grader, 1, 1, 0, 0, window, test.world, test.hooks) == 7);
    OA_CHECK(map_grade_rect(grader, -1, 1, 1, 1, window, test.world, test.hooks) == 0);
    grader.span_x = 1;
    grader.span_z = 1;
    OA_CHECK(map_grade_rect_with_edges(grader, 0, 0, window, test.world, test.hooks) == 4);

    for (MapPlot& plot : test.plots)
        plot.marks = 0;
    map_clear_cell_window(window, 0, 0);
    OA_CHECK(map_grade_rect_with_edges(grader, 1, 1, window, test.world, test.hooks) == 6);
}

void check_stamp_and_clear() {
    TestWorld yield_seat;
    yield_seat.resize_map(6, 6);
    yield_seat.units.resize(3);
    yield_seat.defs.resize(1);
    yield_seat.defs[0].capability_flags = 0x40000000u;
    yield_seat.units[2].slot_index = 2;
    yield_seat.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    yield_seat.units[2].def = 0;
    yield_seat.units[2].cell[0] = 2;
    yield_seat.units[2].cell[1] = 2;
    yield_seat.units[2].footprint_x = 1;
    yield_seat.units[2].footprint_z = 1;
    yield_seat.units[1].slot_index = 1;
    yield_seat.units[1].flags = 0x01000000u;
    yield_seat.units[1].seat = 0;
    yield_seat.game->players[0].occupied = 1;
    yield_seat.game->players[0].status = 3;
    yield_seat.at(2, 2).ground_unit = 1;
    yield_seat.yard[0] = 0x04;
    yield_seat.bind();
    map_stamp_footprint(yield_seat.units[2], yield_seat.world, yield_seat.hooks);
    OA_CHECK(yield_seat.at(2, 2).ground_unit == 2);
    OA_CHECK(yield_seat.units[2].flags == 0x03400000u);
    OA_CHECK(yield_seat.units[1].flags == 0x01800000u);
    OA_CHECK(yield_seat.at(2, 2).marks == 0x2000);

    TestWorld kept;
    kept.resize_map(6, 6);
    kept.units.resize(3);
    kept.defs.resize(1);
    kept.units[2] = yield_seat.units[2];
    kept.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    kept.units[1].slot_index = 1;
    kept.units[1].flags = 0x01000000u;
    kept.units[1].seat = 0;
    kept.game->players[0].occupied = 1;
    kept.game->players[0].status = 2;
    kept.at(2, 2).ground_unit = 1;
    kept.yard[0] = 0x04;
    kept.bind();
    map_stamp_footprint(kept.units[2], kept.world, kept.hooks);
    OA_CHECK(kept.at(2, 2).ground_unit == 1);
    OA_CHECK(kept.units[2].flags == 0x03800000u);
    OA_CHECK(kept.units[1].flags == 0x01400000u);
    kept.game->players[0].status = 4;
    kept.units[2].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    kept.units[1].flags = 0x01000000u;
    map_stamp_footprint(kept.units[2], kept.world, kept.hooks);
    OA_CHECK(kept.at(2, 2).ground_unit == 1);

    TestWorld low_bit;
    low_bit.resize_map(6, 6);
    low_bit.units.resize(1);
    low_bit.defs.resize(1);
    low_bit.units[0].slot_index = 3;
    low_bit.units[0].flags = 0x01000000u | 0x02000000u | 0x00800000u;
    low_bit.units[0].script_bits = 4;
    low_bit.units[0].cell[0] = 2;
    low_bit.units[0].cell[1] = 2;
    low_bit.units[0].footprint_x = 1;
    low_bit.units[0].footprint_z = 1;
    low_bit.yard[0] = 0x02;
    low_bit.bind();
    map_stamp_footprint(low_bit.units[0], low_bit.world, low_bit.hooks);
    OA_CHECK(low_bit.at(2, 2).ground_unit == 3);

    TestWorld cleared;
    cleared.resize_map(8, 8);
    cleared.units.resize(1);
    cleared.defs.resize(1);
    cleared.units[0].slot_index = 0;
    cleared.units[0].flags = 0x02000000u | 0x00800000u;
    cleared.units[0].cell[0] = 2;
    cleared.units[0].cell[1] = 3;
    cleared.units[0].footprint_x = 4;
    cleared.units[0].footprint_z = 5;
    cleared.yard.assign(20, 0x01);
    cleared.link_word = 1;
    cleared.game->altitude_limit = 99;
    cleared.at(2, 3).ground_unit = 0;
    cleared.at(2, 3).marks = 0xb000;
    cleared.bind();
    map_clear_footprint_ids(cleared.units[0], cleared.world, cleared.hooks);
    OA_CHECK(cleared.at(2, 3).marks == 0x8000);
    OA_CHECK(cleared.grow_origin == 0x00020001u);
    OA_CHECK(cleared.grow_extent == 0x00070006u);
    OA_CHECK(cleared.class_stamps == 1);
    OA_CHECK(cleared.units[0].flags == 0x02000000u);
}

void check_link_unlink() {
    TestWorld linked;
    linked.resize_map(8, 8);
    linked.units.resize(1);
    linked.defs.resize(1);
    linked.units[0].motion = 7;
    linked.units[0].pos_x = 1 << 23;
    linked.units[0].pos_z = 2 << 23;
    linked.units[0].cell[0] = 2;
    linked.units[0].cell[1] = 2;
    linked.units[0].footprint_x = 1;
    linked.units[0].footprint_z = 1;
    linked.units[0].flags = 1u;
    linked.units[0].slot_index = 1;
    linked.game->unit_grid_x = 4;
    linked.game->sim_tick = 42;
    linked.game->altitude_limit = 77;
    linked.bind();
    map_link_unit_plot(linked.units[0], linked.world, linked.hooks);
    OA_CHECK(linked.noted_motion == 7u);
    OA_CHECK(linked.noted_tick == 42u);
    OA_CHECK(linked.retarget == 90u);
    OA_CHECK(linked.at(2, 2).ground_unit == 1);

    linked.units[0].cell[0] = -1;
    map_link_unit_plot(linked.units[0], linked.world, linked.hooks);
    OA_CHECK(linked.retarget == 77u);

    TestWorld flyer;
    flyer.resize_map(4, 4);
    flyer.units.resize(1);
    flyer.defs.resize(1);
    flyer.defs[0].trait_flags = 0x00000800u;
    flyer.units[0].def = 0;
    flyer.units[0].flags = 0x01000000u;
    flyer.units[0].saved_cell_x = 0xd8f1;
    flyer.units[0].saved_cell_z = 0xd8f1;
    flyer.units[0].track_count = 3;
    flyer.units[0].cell[0] = 1;
    flyer.units[0].cell[1] = 1;
    flyer.units[0].footprint_x = 1;
    flyer.units[0].footprint_z = 1;
    flyer.units[0].carrier = 0;
    flyer.link_word = 12;
    flyer.game->altitude_limit = 99;
    flyer.bind();
    map_unlink_unit_plot(flyer.units[0], flyer.world, flyer.hooks);
    OA_CHECK(flyer.units[0].track_count == 0);
    OA_CHECK(flyer.grid_unlinks == 1);
    OA_CHECK(flyer.link_word == 0u);
    OA_CHECK(flyer.class_stamps == 1);

    TestWorld carried;
    carried.resize_map(4, 4);
    carried.units.resize(1);
    carried.defs.resize(1);
    carried.units[0].def = 0;
    carried.units[0].flags = 0x01000000u;
    carried.units[0].carrier = 4;
    carried.units[0].cell[0] = 1;
    carried.units[0].cell[1] = 1;
    carried.units[0].footprint_x = 1;
    carried.units[0].footprint_z = 1;
    carried.link_word = 12;
    carried.game->altitude_limit = 99;
    carried.bind();
    map_unlink_unit_plot(carried.units[0], carried.world, carried.hooks);
    OA_CHECK(carried.grid_unlinks == 0);
    OA_CHECK(carried.link_word == 0u);
    OA_CHECK(carried.units[0].track_count == 0);
}

void check_move_and_yard() {
    TestWorld move;
    move.resize_map(8, 8);
    KingdomsUnitDef& def = mobile(move);
    move.units.resize(5);
    move.units[4].slot_index = 4;
    move.units[4].flags = 0x01000000u;
    move.at(2, 2).ground_unit = 4;
    move.at(2, 2).low_height = 10;
    move.at(2, 2).high_height = 10;
    move.game->sea_level = 10;
    def.bmcode = 0;
    def.max_slope = 255;
    def.waterline = 0;
    move.yard[0] = 0x04;
    move.bind();
    int32_t height = 9;
    OA_CHECK(
        map_test_move_cells(
            def, move.yard.data(), 4, 0x00020002u, 1, 0, height, move.world, move.hooks
        ) == 0
    );
    move.at(2, 2).ground_unit = 0;
    OA_CHECK(
        map_test_move_cells(
            def, move.yard.data(), 4, 0x00020002u, 1, 0, height, move.world, move.hooks
        ) == 1
    );
    OA_CHECK(height == 10);

    def.bmcode = 1;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0xffff0000u, 2, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0xffff0000u, 1, 0, height, move.world, move.hooks) == 0
    );
    move.features.resize(1);
    move.game->feature_def_count = 1;
    move.features[0].flags = 0x20;
    move.at(2, 2).feature = 0;
    move.bind();
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 0, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );
    move.at(2, 2).feature = 0xffff;
    move.at(2, 2).low_height = 5;
    move.at(2, 2).high_height = 1;
    move.game->sea_level = 0;
    def.max_slope = 0;
    def.max_water_slope = 0;
    def.min_water_depth = -1;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 4, 0x00020002u, 1, 0, height, move.world, move.hooks) == 1
    );
    move.at(2, 2).ground_unit = 4;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 4, 0x00020002u, 1, 0, height, move.world, move.hooks) == 1
    );
    OA_CHECK(
        map_test_move_cells(def, nullptr, 3, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );

    move.game->sea_level = 10;
    move.at(2, 2).low_height = 10;
    move.at(2, 2).high_height = 10;
    move.at(2, 2).ground_unit = 0;
    def.max_water_depth = -1;
    def.max_slope = 255;
    OA_CHECK(
        map_test_move_cells(def, nullptr, 0, 0x00020002u, 1, 0, height, move.world, move.hooks) == 0
    );

    TestWorld yard;
    yard.resize_map(16, 16);
    yard.defs.resize(1);
    KingdomsUnitDef& built = yard.defs[0];
    built.footprint_x = 2;
    built.footprint_z = 2;
    built.max_slope = 255;
    built.waterline = 3;
    yard.game->sea_level = 10;
    yard.game->periodic_seat = 5;
    yard.sight.assign(64, 0);
    yard.sight[36] = 32;
    KingdomsPlayer seat{};
    seat.los_pitch = 8;
    seat.los_rows = 8;
    yard.yard.assign(4, 0);
    yard.bind();
    int32_t accepted = 1;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 1
    );
    OA_CHECK(accepted == 7);
    yard.sight[36] = 0;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );

    yard.sight[36] = 32;
    yard.yard[0] = 0x01;
    yard.at(8, 8).marks = 0x1000;
    yard.los.assign(64, 0);
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 1
    );
    yard.los[36] = 1;
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            &seat,
            yard.los.data(),
            true,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00080008u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(
        map_test_yard_cells(
            built,
            yard.yard.data(),
            0x00000001u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            accepted,
            yard.world,
            yard.hooks
        ) == 0
    );
    OA_CHECK(accepted == 0);

    built.footprint_z = 0;
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010001u, yard.world) == 7);
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010000u, yard.world) == 0);
    built.footprint_x = 1;
    built.footprint_z = 1;
    yard.yard[0] = 0x08;
    yard.at(1, 1).low_height = 5;
    yard.at(1, 1).high_height = 9;
    OA_CHECK(map_footprint_base_height(built, yard.yard.data(), 0x00010001u, yard.world) == 5);

    yard.units.resize(2);
    yard.units[0].cell[0] = 1;
    yard.units[0].cell[1] = 1;
    yard.units[0].footprint_x = 1;
    yard.units[0].footprint_z = 1;
    yard.units[0].slot_index = 0;
    yard.units[1].slot_index = 1;
    yard.units[1].flags = 0x01000000u;
    yard.at(1, 1).ground_unit = 1;
    yard.yard[0] = 0x04;
    yard.bind();
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 0);
    yard.yard[0] = 0x02;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 1);
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 1, yard.world, yard.hooks) == 0);
    yard.yard[0] = 0x01;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 1, yard.world, yard.hooks) == 1);
    yard.units[0].cell[0] = 0;
    OA_CHECK(map_footprint_clear_of_units(yard.units[0], 0, yard.world, yard.hooks) == 0);
}

void check_sacred() {
    TestWorld test;
    test.resize_map(16, 8);
    test.defs.resize(1);
    test.defs[0].footprint_x = 1;
    test.defs[0].footprint_z = 1;
    test.defs[0].max_slope = 255;
    test.defs[0].waterline = 0;
    test.game->sea_level = 10;
    test.yard[0] = 0x80;
    test.bind();
    int32_t height = 1;
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 0
    );

    test.features.resize(1);
    test.game->feature_def_count = 1;
    test.features[0].sacred_site = 1.0f;
    test.features[0].footprint_x = 1;
    test.features[0].footprint_z = 1;
    test.at(2, 2).feature = 0;
    test.bind();
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 1
    );

    test.features[0].footprint_x = 2;
    test.features[0].footprint_z = 3;
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 0
    );
    test.defs[0].footprint_x = 6;
    test.yard.assign(6, 0x80);
    for (int32_t x = 0; x < 6; ++x)
        test.at(2 + x, 2).feature = 0;
    test.bind();
    OA_CHECK(
        map_test_yard_cells(
            test.defs[0],
            test.yard.data(),
            0x00020002u,
            0,
            nullptr,
            nullptr,
            false,
            0,
            height,
            test.world,
            test.hooks
        ) == 1
    );
}

void fill_blocking(TestWorld& test) {
    test.features.resize(1);
    test.game->feature_def_count = 1;
    test.features[0].flags = 0x20;
    for (MapPlot& plot : test.plots)
        plot.feature = 0;
}

void check_passable() {
    TestWorld order;
    order.resize_map(20, 20);
    KingdomsUnitDef& def = mobile(order);
    fill_blocking(order);
    order.at(9, 9).feature = 0xffff;
    order.at(10, 9).feature = 0xffff;
    order.at(11, 10).feature = 0xffff;
    order.bind();
    int32_t height = 0;
    OA_CHECK(
        map_find_passable_cell(def, nullptr, 0x000a000au, height, order.world, order.hooks) ==
        0x00090009u
    );

    TestWorld far;
    far.resize_map(80, 80);
    KingdomsUnitDef& wide = mobile(far);
    fill_blocking(far);
    far.at(73, 10).feature = 0xffff;
    far.bind();
    OA_CHECK(
        map_find_passable_cell(wide, nullptr, 0x000a000au, height, far.world, far.hooks) ==
        0x000a0049u
    );

    TestWorld missed;
    missed.resize_map(80, 80);
    KingdomsUnitDef& past = mobile(missed);
    fill_blocking(missed);
    missed.at(74, 10).feature = 0xffff;
    missed.bind();
    OA_CHECK(
        map_find_passable_cell(past, nullptr, 0x000a000au, height, missed.world, missed.hooks) ==
        0x000a000au
    );
}

void check_visit() {
    TestWorld buckets;
    buckets.resize_map(16, 4);
    buckets.game->unit_grid_x = 4;
    buckets.game->unit_grid_y = 1;
    buckets.grid.resize(4);
    buckets.units.resize(1);
    buckets.units[0].slot_index = 7;
    buckets.units[0].cell[0] = 8;
    buckets.units[0].cell[1] = 0;
    buckets.units[0].footprint_x = 1;
    buckets.units[0].footprint_z = 1;
    buckets.grid[2].first = 1;
    buckets.bind();
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.size() == 1u);
    OA_CHECK(buckets.visited[0] == 7);

    buckets.visited.clear();
    buckets.grid[2].first = 0;
    buckets.grid[0].first = 1;
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.size() == 1u);

    buckets.visited.clear();
    buckets.grid[0].first = 0;
    buckets.grid[3].first = 1;
    map_visit_units_in_rect(0x00000008u, 0x00010001u, buckets.world, remember_unit, &buckets);
    OA_CHECK(buckets.visited.empty());

    TestWorld chain;
    chain.resize_map(16, 4);
    chain.game->unit_grid_x = 4;
    chain.game->unit_grid_y = 1;
    chain.grid.resize(4);
    chain.units.resize(2);
    chain.units[0].slot_index = 4;
    chain.units[0].cell[0] = 0;
    chain.units[0].cell[1] = 0;
    chain.units[0].footprint_x = 1;
    chain.units[0].footprint_z = 1;
    chain.units[0].chain = 2;
    chain.units[1].slot_index = 5;
    chain.units[1].cell[0] = 6;
    chain.units[1].cell[1] = 0;
    chain.units[1].footprint_x = 2;
    chain.units[1].footprint_z = 1;
    chain.grid[0].first = 1;
    chain.bind();
    map_visit_units_in_rect(0x00000006u, 0x00010001u, chain.world, remember_unit, &chain);
    OA_CHECK(chain.visited.size() == 1u);
    OA_CHECK(chain.visited[0] == 5);
    chain.visited.clear();
    map_visit_units_in_rect(0x00000008u, 0x00010001u, chain.world, remember_unit, &chain);
    OA_CHECK(chain.visited.empty());

    TestWorld world;
    world.resize_map(4, 4);
    world.game->unit_grid_x = 4;
    world.game->unit_grid_y = 1;
    world.grid.resize(4);
    world.units.resize(1);
    world.units[0].slot_index = 9;
    world.units[0].pos_x = 1 << 23;
    world.units[0].pos_z = 0;
    world.grid[1].first = 1;
    world.bind();
    const int32_t edge = 1 << 23;
    map_visit_units_in_world_rect(edge, 0, edge, 0, world.world, remember_unit, &world);
    OA_CHECK(world.visited.size() == 1u);
    OA_CHECK(world.visited[0] == 9);
    world.visited.clear();
    world.units[0].pos_x = edge + 1;
    map_visit_units_in_world_rect(edge, 0, edge, 0, world.world, remember_unit, &world);
    OA_CHECK(world.visited.empty());
}

void check_refresh() {
    TestWorld test;
    test.resize_map(8, 8);
    test.game->unit_grid_x = 2;
    test.game->unit_grid_y = 2;
    test.grid.resize(4);
    test.units.resize(1);
    test.units[0].cell[0] = 4;
    test.units[0].cell[1] = 5;
    test.units[0].footprint_x = 2;
    test.units[0].footprint_z = 3;
    test.units[0].flags = 0;
    test.bind();
    map_refresh_footprint(test.units[0], test.world, test.hooks);
    OA_CHECK(test.units[0].flags == 0x00800000u);
    OA_CHECK(test.refresh_origin == 0x00050004u);
    OA_CHECK(test.refresh_extent == 0x00030002u);
}

void check_aborts() {
    active = new TestWorld();
    active->resize_map(6, 6);
    active->units.resize(1);
    active->defs.resize(1);
    active->bind();
    expect_abort(abort_window, "not implemented: cell_window\n");
    expect_abort(abort_ground, "not implemented: ground_height\n");
    expect_abort(abort_seat, "not implemented: seat\n");
    delete active;
    active = nullptr;
}

} // namespace

int main() {
    check_lists();
    check_window();
    check_shore();
    check_aim();
    check_spray();
    check_sample();
    check_grade();
    check_grade_rect();
    check_stamp_and_clear();
    check_link_unlink();
    check_move_and_yard();
    check_sacred();
    check_passable();
    check_visit();
    check_refresh();
    check_aborts();
    OA_CHECK(footprint_not_implemented().empty());
    return oa::test::check_exit_status();
}
