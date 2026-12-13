// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grades, footprints, grid links and navigator goals, against hand-built state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::movement::GradeHooks;
using oa::kingdoms::sim::movement::GridCell;
using oa::kingdoms::sim::movement::MotionClock;
using oa::kingdoms::sim::movement::MoveMap;
using oa::kingdoms::sim::movement::Navigator;
using oa::kingdoms::sim::movement::NavigatorHooks;
using oa::kingdoms::sim::movement::NavigatorSample;
using oa::kingdoms::sim::movement::UnitWindow;
using oa::kingdoms::sim::movement::map_fill_grade_window;
using oa::kingdoms::sim::movement::map_footprint_is_open;
using oa::kingdoms::sim::movement::map_score_move_rect;
using oa::kingdoms::sim::movement::map_score_rect_edges;
using oa::kingdoms::sim::movement::not_implemented_routines;
using oa::kingdoms::sim::movement::path_bind_goal;
using oa::kingdoms::sim::movement::path_cell_from_world;
using oa::kingdoms::sim::movement::path_init_local_vtol;
using oa::kingdoms::sim::movement::path_init_navigator;
using oa::kingdoms::sim::movement::path_init_remote_vtol;
using oa::kingdoms::sim::movement::path_read_remote_vtol;
using oa::kingdoms::sim::movement::path_set_goal;
using oa::kingdoms::sim::movement::path_set_local_vtol_goal;
using oa::kingdoms::sim::movement::sim_footprints_overlap;
using oa::kingdoms::sim::movement::sim_link_grid_head;
using oa::kingdoms::sim::movement::sim_retarget_grid_link;
using oa::kingdoms::sim::movement::sim_unlink_grid_unit;
using oa::kingdoms::sim::movement::sim_visit_grid_cell;
using oa::kingdoms::sim::movement::util_add_vec3;

struct World {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    std::vector<MapPlot> plots;
    std::vector<KingdomsFeature> features;
    std::vector<KingdomsUnit> units;
    std::vector<KingdomsUnitDef> defs;
    std::vector<MotionClock> motions;
    std::vector<uint16_t> sight;

    explicit World(int32_t tiles_x, int32_t tiles_y) {
        game->map_tiles_x = tiles_x;
        game->map_tiles_y = tiles_y;
        game->sea_level = 0;
        plots.assign(static_cast<std::size_t>(tiles_x * tiles_y), MapPlot{});
        for (MapPlot& plot : plots) {
            plot.feature = 0xffff;
        }
        features.resize(2);
        units.resize(4);
        defs.resize(2);
        motions.resize(2);
        sight.assign(64, 0);
        game->feature_def_count = 2;
    }

    [[nodiscard]] MoveMap map() {
        MoveMap out;
        out.game = game.get();
        out.plots = plots.data();
        out.plot_count = static_cast<int32_t>(plots.size());
        out.features = features.data();
        out.units = UnitWindow{units.data(), units.data() + units.size() - 1};
        out.definitions = defs.data();
        out.definition_count = static_cast<int32_t>(defs.size());
        out.motions = motions.data();
        out.motion_count = static_cast<int32_t>(motions.size());
        out.sight = sight.data();
        out.sight_count = static_cast<int32_t>(sight.size());
        return out;
    }

    [[nodiscard]] UnitWindow window() {
        return UnitWindow{units.data(), units.data() + units.size() - 1};
    }
};

MovementClass open_class() {
    MovementClass move_class;
    move_class.footprint_x = 1;
    move_class.footprint_z = 1;
    move_class.max_water_depth = 10000;
    move_class.min_water_depth = -10000;
    move_class.bad_max_water_depth = 10000;
    move_class.bad_min_water_depth = -10000;
    move_class.max_slope = 255;
    move_class.bad_slope = 255;
    move_class.max_water_slope = 255;
    move_class.bad_water_slope = 255;
    return move_class;
}

struct Hooks {
    std::vector<std::string> log;
    uint32_t marked_bits = 0;
    oa_ref32 marked_goal = 0;
    oa_ref32 search_seen = 0;
    int32_t active = -1;
    int32_t sample_return = 1;
    NavigatorSample sample{};
    std::vector<uint32_t> marks{0, 0};
    int mark_reads = 0;
    oa_ref32 vtol_unit = 0xffffffffu;
    std::vector<int32_t> bit_reads;
    int goal_a = 0;
    int goal_b = 0;
    int tails = 0;
    std::vector<int32_t> cleared;
    std::vector<int32_t> graded;

    [[nodiscard]] NavigatorHooks navigator() {
        NavigatorHooks hooks;
        hooks.context = this;
        hooks.mark_goal = [](void* context, oa_ref32 goal, uint32_t bits) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("mark");
            self->marked_goal = goal;
            self->marked_bits = bits;
        };
        hooks.release_search = [](void* context, oa_ref32 search, Navigator*) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("release");
            self->search_seen = search;
        };
        hooks.set_navigator_active = [](void* context, Navigator*, int32_t active) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("active");
            self->active = active;
        };
        hooks.sample_goal = [](void* context, oa_ref32, NavigatorSample* sample) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("sample");
            *sample = self->sample;
            return self->sample_return;
        };
        hooks.order_marks = [](void* context, const KingdomsUnit*) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("marks");
            const int index = self->mark_reads++;
            if (index < 0 || static_cast<std::size_t>(index) >= self->marks.size()) {
                return 0u;
            }
            return self->marks[static_cast<std::size_t>(index)];
        };
        hooks.init_vtol_base = [](void* context, Navigator* navigator, oa_ref32 unit) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("vtol");
            self->vtol_unit = unit;
            navigator->kind = 0;
            navigator->unit = unit;
            navigator->goal = 0;
        };
        hooks.read_bits = [](void* context, void*, int32_t count) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("bits");
            self->bit_reads.push_back(count);
            if (self->bit_reads.size() == 1 && !self->graded.empty()) {
                return self->graded[0];
            }
            return 0;
        };
        hooks.read_goal_a = [](void* context, void*, void*) {
            static_cast<Hooks*>(context)->goal_a += 1;
            static_cast<Hooks*>(context)->log.push_back("goal-a");
        };
        hooks.init_goal_tail = [](void* context, void*) {
            static_cast<Hooks*>(context)->tails += 1;
            static_cast<Hooks*>(context)->log.push_back("tail");
        };
        hooks.read_goal_b = [](void* context, void*, void*) {
            static_cast<Hooks*>(context)->goal_b += 1;
            static_cast<Hooks*>(context)->log.push_back("goal-b");
        };
        return hooks;
    }
};

struct GradeLog {
    std::vector<int32_t> clear_x;
    std::vector<int32_t> clear_z;
    std::vector<int32_t> xs;
    std::vector<int32_t> zs;
    int32_t grade = 9;

    [[nodiscard]] GradeHooks hooks() {
        GradeHooks out;
        out.context = this;
        out.clear_grade_window = [](void* context, int32_t x, int32_t z) {
            auto* self = static_cast<GradeLog*>(context);
            self->clear_x.push_back(x);
            self->clear_z.push_back(z);
        };
        out.grade_at = [](void* context, const MovementClass*, int32_t x, int32_t z) {
            auto* self = static_cast<GradeLog*>(context);
            self->xs.push_back(x);
            self->zs.push_back(z);
            return self->grade;
        };
        return out;
    }
};

#ifndef _WIN32
void expect_end(const char* expected, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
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
    OA_CHECK(child > 0);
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
#endif

void check_cells_and_add() {
    OA_CHECK(path_cell_from_world(0, 99, 0, 0, 0) == 0u);
    OA_CHECK(path_cell_from_world(0x180000, 0, 0x180000, 1, 1) == 0x00010001u);
    OA_CHECK(path_cell_from_world(0, 0, 0, 2, 0) == 0x0000ffffu);
    OA_CHECK(path_cell_from_world(0x7ffff, 0, 0, 0, 0) == 0u);

    int32_t same[3] = {2, 3, 4};
    const int32_t addend[3] = {5, 6, 7};
    util_add_vec3(same, addend);
    OA_CHECK(same[0] == 7);
    OA_CHECK(same[1] == 9);
    OA_CHECK(same[2] == 11);

    int32_t overlapped[4] = {1, 10, 100, 1000};
    util_add_vec3(overlapped + 1, overlapped);
    OA_CHECK(overlapped[0] == 1);
    OA_CHECK(overlapped[1] == 11);
    OA_CHECK(overlapped[2] == 111);
    OA_CHECK(overlapped[3] == 1111);
}

void check_overlap() {
    KingdomsUnit left{};
    KingdomsUnit right{};
    left.footprint_x = 1;
    left.footprint_z = 1;
    right.footprint_x = 1;
    right.footprint_z = 1;
    right.flags = 1;
    OA_CHECK(sim_footprints_overlap(left, right, 99) == 1);
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
    right.flags = 2;
    OA_CHECK(sim_footprints_overlap(left, right, 99) == 0);
    right.flags = 6;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.flags = 1;
    right.pos_x = 0x200000;
    right.pos_z = 0;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.pos_x = 0x100000;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 1);

    KingdomsUnit far{};
    KingdomsUnit near{};
    far.pos_x = 0x7fe80000;
    far.pos_z = 0x7fe80000;
    near.pos_x = -0x100000;
    near.pos_z = -0x100000;
    OA_CHECK(sim_footprints_overlap(far, near, 4) == 1);

    left.footprint_x = 2;
    left.footprint_z = 2;
    right.footprint_x = 2;
    right.footprint_z = 2;
    right.flags = 1;
    right.pos_x = 0x280000;
    right.pos_z = 0;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
    right.pos_x = 0;
    right.pos_z = 0x280000;
    OA_CHECK(sim_footprints_overlap(left, right, 1) == 0);
}

void check_grid() {
    World world(2, 2);
    UnitWindow units = world.window();
    KingdomsUnit& first = world.units[1];
    KingdomsUnit& second = world.units[2];
    GridCell cell{};
    sim_link_grid_head(cell, first, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(first.chain_next == 0u);
    sim_link_grid_head(cell, second, units);
    OA_CHECK(cell.head == 2u);
    OA_CHECK(second.chain_next == 1u);
    sim_unlink_grid_unit(cell, second, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(second.chain_next == 0u);
    sim_unlink_grid_unit(cell, first, units);
    OA_CHECK(cell.head == 0u);

    GridCell* linked = nullptr;
    GridCell next{};
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(linked == &cell);
    OA_CHECK(cell.head == 1u);
    const oa_ref32 kept = first.chain_next;
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(first.chain_next == kept);
    sim_retarget_grid_link(first, &next, linked, units);
    OA_CHECK(linked == &next);
    OA_CHECK(cell.head == 0u);
    OA_CHECK(next.head == 1u);
    first.carrier = 4;
    sim_retarget_grid_link(first, &cell, linked, units);
    OA_CHECK(linked == &cell);
    OA_CHECK(next.head == 1u);
    OA_CHECK(cell.head == 0u);
    GridCell visited{};
    sim_visit_grid_cell(nullptr);
    sim_visit_grid_cell(&visited);
    OA_CHECK(visited.head == 0u);
}

void check_grades() {
    World world(4, 4);
    MovementClass move_class = open_class();
    move_class.footprint_x = 2;
    move_class.footprint_z = 2;
    OA_CHECK(map_score_move_rect(move_class, -1, 0, 1, 1, world.map()) == 0);
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 4, 1, world.map()) == 0);
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 0, world.map()) == 7);
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    // A blocked cell on the next column, then the next row, stays outside a 1 by 1.
    world.features[0].flags = 0x20;
    world.plots[1].feature = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    world.plots[1].feature = 0xffff;
    world.plots[4].feature = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    world.plots[4].feature = 0xffff;
    world.features[0].flags = 0x20;
    world.plots[4].feature = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 2, world.map()) == 0);
    world.plots[4].feature = 0xffff;
    world.features[0].flags = 0;
    world.plots[0].marks = 0x8000;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 7);
    world.plots[0].marks = 0;
    world.features[0].flags = 0x20;
    world.plots[0].feature = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 0);
    world.features[0].flags = 0x20020;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 1);
    world.plots[0].feature = 0xffff;
    world.features[0].flags = 0;
    world.plots[1].feature = 0xfffe;
    world.plots[1].back_x = 1;
    world.plots[1].back_z = 0;
    world.features[0].flags = 0x20020;
    world.plots[0].feature = 0;
    OA_CHECK(map_score_move_rect(move_class, 1, 0, 1, 1, world.map()) == 1);
    world.plots[0].feature = 0xffff;
    world.plots[1].feature = 0xffff;

    world.game->sea_level = 10;
    world.plots[0].low_height = 0;
    world.plots[0].high_height = 0;
    move_class.max_water_depth = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 0);
    move_class.max_water_depth = 10000;
    world.game->sea_level = 0;
    world.plots[0].low_height = 0;
    world.plots[0].high_height = 20;
    move_class.bad_slope = 5;
    move_class.max_slope = 10;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 0);
    world.plots[0].high_height = 8;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 4);
    world.plots[0].marks = 0x8000;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 7);
    world.plots[0].marks = 0;
    world.plots[0].high_height = 0;
    move_class.bad_slope = 255;
    move_class.max_slope = 255;
    world.game->sea_level = 10;
    move_class.bad_max_water_depth = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 4);
    move_class.bad_max_water_depth = 10000;
    world.game->sea_level = 0;

    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.defs[1].capability_flags = 0x40000000;
    world.plots[0].ground_unit = 1;
    world.plots[0].marks = 0x2000;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 3);
    world.plots[0].marks = 0;
    world.defs[1].capability_flags = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 0);
    world.units[1].motion = 1;
    world.motions[0].stamp = 50;
    move_class.far_tick = 10;
    move_class.near_tick = 100;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 2);
    world.motions[0].stamp = 5;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 0);
    world.motions[0].stamp = 100;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    move_class.noted_unit = 1;
    world.motions[0].stamp = 50;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    world.plots[0].ground_unit = 0;
    move_class.noted_unit = 0;

    OA_CHECK(map_score_rect_edges(move_class, 1, 1, world.map()) == 4);
    world.features[0].flags = 0x20020;
    world.plots[5].feature = 0;
    OA_CHECK(map_score_rect_edges(move_class, 1, 1, world.map()) == 1);

    // A 2 by 2 footprint at (1, 1) on a 4 by 4 map puts the east edge off the
    // map, so an open body comes back as 4. The cases below sit inside an
    // 8 by 8 map, where every edge is on the map.
    World wide(8, 8);
    MovementClass wide_class = open_class();
    wide_class.footprint_x = 2;
    wide_class.footprint_z = 2;
    OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 6);
    wide.features[0].flags = 0x20020;
    wide.plots[18].feature = 0;
    OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 1);
    wide.plots[18].feature = 0xffff;
    wide.features[0].flags = 0x20;
    wide.plots[9].feature = 0;
    OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 4);
    wide.plots[9].feature = 0xffff;
    wide.plots[17].feature = 0;
    OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 4);
    wide.plots[17].feature = 0xffff;
    wide.plots[34].feature = 0;
    OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 4);
}

void check_footprint() {
    World world(8, 8);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 4;
    unit.footprint_z = 2;
    unit.seat_byte = 0;
    unit.def = 1;
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;
    world.defs[1].max_slope = 255;
    NavigatorSample position;
    position.x = 0x380000;
    position.y = 12345;
    position.z = 0x480000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.sight[14] = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    const int32_t origin = 4 * 8 + 2;
    // Cells just past the 4 by 2 footprint: the next column on the first row,
    // and the first column two rows down. A 1 by 1 sits one cell east of that
    // origin; a zero extent on either axis leaves its cell unread.
    world.features[0].flags = 0x20;
    world.plots[static_cast<std::size_t>(origin + 4)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin + 4)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin + 16)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin + 16)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin + 8)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin + 8)].feature = 0xffff;
    unit.seat_byte = 31;
    world.plots[static_cast<std::size_t>(origin)].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.seat_byte = 0;
    world.plots[static_cast<std::size_t>(origin)].feature = 0xffff;
    world.sight[9] = 1;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    world.plots[35].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    unit.footprint_x = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.footprint_x = 1;
    unit.footprint_z = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    unit.footprint_x = 4;
    unit.footprint_z = 2;
    world.plots[35].feature = 0xffff;
    world.sight[9] = 0;
    world.features[0].flags = 0;
    world.plots[static_cast<std::size_t>(origin)].feature = 0;
    world.features[0].flags = 0x20;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.features[0].flags = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].feature = 0xffff;
    world.plots[static_cast<std::size_t>(origin)].marks = 0x1000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].marks = 0;
    world.units[2].flags = 0x01000000;
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].ground_unit = 0;
    world.plots[static_cast<std::size_t>(origin)].air_unit = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[static_cast<std::size_t>(origin)].air_unit = 0xffff;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.game->sea_level = 20;
    world.plots[static_cast<std::size_t>(origin)].low_height = 5;
    world.defs[1].max_water_depth = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.defs[1].trait_flags = 0x800;
    world.defs[1].max_water_depth = 10000;
    world.plots[static_cast<std::size_t>(origin)].low_height = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.defs[1].trait_flags = 0x800 | 0x200000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.defs[1].trait_flags = 0;
    world.game->sea_level = 0;
    world.plots[static_cast<std::size_t>(origin)].low_height = 30;
    world.plots[static_cast<std::size_t>(origin)].high_height = 10;
    world.defs[1].max_slope = 5;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[static_cast<std::size_t>(origin)].high_height = 40;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    position.x = -1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
}

void check_navigator() {
    World world(2, 2);
    UnitWindow units = world.window();
    Navigator navigator{};
    path_init_navigator(navigator, &world.units[1], units);
    OA_CHECK(navigator.kind == 0u);
    OA_CHECK(navigator.unit == 1u);
    OA_CHECK(navigator.goal == 0u);
    navigator.flags = 1;
    Hooks hooks;
    path_bind_goal(navigator, 0, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.log.empty());
    OA_CHECK(navigator.flags == 1u);

    world.game->ai_search = 42;
    world.game->sim_tick = 10;
    navigator.stamp = 5;
    hooks.sample_return = 0;
    path_bind_goal(navigator, 7, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.search_seen == 42u);
    OA_CHECK(hooks.active == 1);
    OA_CHECK(hooks.marked_goal == 0u);
    OA_CHECK(navigator.goal == 7u);
    OA_CHECK(navigator.flags == 8u);
    OA_CHECK(navigator.stamp == 5u);

    navigator.goal = 3;
    navigator.flags = 0;
    hooks.log.clear();
    path_set_goal(navigator, 9, hooks.navigator());
    OA_CHECK(hooks.marked_goal == 3u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(navigator.goal == 9u);

    navigator.goal = 9;
    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    world.units[1].pos_x = 3;
    world.units[1].pos_z = 4;
    hooks.sample = {};
    hooks.sample_return = 1;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);
    OA_CHECK((navigator.flags & 8u) == 8u);
    OA_CHECK(navigator.stamp == 0u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 1;
    hooks.sample = {};
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 4;
    navigator.points[0] = 1;
    navigator.points[1] = 0;
    navigator.points[2] = 1;
    navigator.points[3] = 0;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 3 << 16;
    hooks.sample = {};
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK((navigator.flags & 1u) == 1u);
    navigator.points[0] = 0;
    navigator.points[2] = 0;

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.stamp = 5;
    world.units[1].node_list = 1;
    world.units[1].pos_x = 0x00050000;
    world.units[1].pos_z = 0x00070000;
    hooks.sample.x = 0x00090000;
    hooks.sample.z = 0x000b0000;
    hooks.marks = {0x10000000u};
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK(navigator.anchor_x == 5);
    OA_CHECK(navigator.anchor_z == 7);
    OA_CHECK(navigator.goal_cell_x == 9);
    OA_CHECK(navigator.goal_cell_z == 11);
    OA_CHECK(navigator.flags == 9u);
    OA_CHECK(navigator.stamp == 5u);

    navigator.point_count = 0;
    navigator.flags = 0;
    hooks.marks = {0u, 0u};
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(hooks.mark_reads == 2);
    OA_CHECK(navigator.point_count == 2);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {0u, 0x10400000u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 4);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {0x00400001u, 0x00400001u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 4);

    navigator.point_count = 4;
    navigator.flags = 0;
    hooks.marks = {1u, 1u};
    hooks.mark_reads = 0;
    path_bind_goal(navigator, 9, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.point_count == 2);

    world.game->sim_tick = 3;
    navigator.stamp = 0xffffffffu;
    navigator.flags = 0;
    navigator.goal = 0;
    hooks.sample_return = 0;
    path_bind_goal(navigator, 1, units, *world.game, hooks.navigator());
    OA_CHECK(navigator.stamp == 0xffffffffu);
}

void check_vtol_and_window() {
    World world(2, 2);
    Navigator navigator{};
    Hooks hooks;
    navigator.points[0x13] = 0xff;
    path_init_local_vtol(navigator, &world.units[1], world.window(), hooks.navigator());
    OA_CHECK(hooks.vtol_unit == 1u);
    OA_CHECK(navigator.kind == 1u);
    OA_CHECK(navigator.points[0x13] == 0xf9u);
    navigator.goal = 4;
    path_set_local_vtol_goal(navigator, 8, hooks.navigator());
    OA_CHECK(navigator.goal == 8u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(navigator.points[0x13] == 0xf9u);

    path_init_remote_vtol(navigator, nullptr, world.window(), hooks.navigator());
    OA_CHECK(hooks.vtol_unit == 0u);
    OA_CHECK(navigator.kind == 2u);

    hooks.graded = {1};
    hooks.log.clear();
    hooks.bit_reads.clear();
    NavigatorHooks reading = hooks.navigator();
    reading.read_bits = [](void* context, void*, int32_t count) {
        auto* self = static_cast<Hooks*>(context);
        self->log.push_back("bits");
        self->bit_reads.push_back(count);
        if (self->bit_reads.size() == 1) {
            return self->graded[0];
        }
        return 0;
    };
    path_read_remote_vtol(navigator, &hooks, reading);
    OA_CHECK(hooks.goal_a == 1);
    OA_CHECK(hooks.tails == 1);
    OA_CHECK(hooks.goal_b == 0);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[0] == 2);
    OA_CHECK(hooks.bit_reads[1] == 2);
    OA_CHECK(navigator.kind == 2u);

    hooks.graded = {2};
    hooks.bit_reads.clear();
    hooks.log.clear();
    path_read_remote_vtol(navigator, &hooks, reading);
    OA_CHECK(hooks.goal_b == 1);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);

    hooks.graded = {0};
    hooks.bit_reads.clear();
    const int goals = hooks.goal_a;
    path_read_remote_vtol(navigator, &hooks, reading);
    OA_CHECK(hooks.goal_a == goals);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);

    GradeLog grades;
    grades.grade = 9;
    MovementClass move_class = open_class();
    int32_t out[4] = {};
    map_fill_grade_window(move_class, 3, 5, 2, 2, out, grades.hooks());
    OA_CHECK(grades.clear_x.size() == 1u);
    OA_CHECK(grades.clear_x[0] == 2);
    OA_CHECK(grades.clear_z[0] == 4);
    OA_CHECK(grades.xs.size() == 4u);
    OA_CHECK(grades.xs[0] == 3);
    OA_CHECK(grades.zs[0] == 5);
    OA_CHECK(grades.xs[1] == 4);
    OA_CHECK(grades.zs[1] == 5);
    OA_CHECK(grades.zs[2] == 6);
    grades.xs.clear();
    map_fill_grade_window(move_class, 3, 5, 1, 1, out, grades.hooks());
    OA_CHECK(grades.xs.size() == 1u);
    grades.xs.clear();
    map_fill_grade_window(move_class, 3, 5, 1, 2, out, grades.hooks());
    OA_CHECK(grades.xs.size() == 2u);
    OA_CHECK(out[0] == 9);
    OA_CHECK(out[3] == 9);
    grades.xs.clear();
    grades.clear_x.clear();
    grades.clear_z.clear();
    map_fill_grade_window(move_class, 0, 0, 2, 0, out, grades.hooks());
    OA_CHECK(grades.xs.empty());
    OA_CHECK(grades.clear_x.size() == 1u);
    OA_CHECK(grades.clear_x[0] == -1);
    OA_CHECK(grades.clear_z[0] == -1);
}

void check_names() {
    bool saw_flyer = false;
    for (const std::string_view name : not_implemented_routines()) {
        OA_CHECK(name != "path_cell_from_world");
        OA_CHECK(name != "map_score_move_rect");
        OA_CHECK(name != "sim_retarget_grid_link");
        if (name == "sim_step_flyers_second" || name == "sim_step_flyers_first")
            saw_flyer = true;
    }
    OA_CHECK(!saw_flyer);
}

#ifndef _WIN32
void call_missing_link() {
    World world(2, 2);
    GridCell cell{};
    cell.head = 5;
    sim_unlink_grid_unit(cell, world.units[1], world.window());
}

void call_unset_mark() {
    World world(2, 2);
    Navigator navigator{};
    navigator.goal = 1;
    NavigatorHooks hooks;
    path_set_goal(navigator, 2, hooks);
}

void call_null_cell() {
    World world(2, 2);
    GridCell cell{};
    GridCell* linked = &cell;
    sim_link_grid_head(cell, world.units[1], world.window());
    sim_retarget_grid_link(world.units[1], nullptr, linked, world.window());
}

void check_ends() {
    expect_end("missing: grid link\n", call_missing_link);
    expect_end("not implemented: mark_goal\n", call_unset_mark);
    expect_end("missing: grid cell\n", call_null_cell);
}
#endif

} // namespace

int main() {
    check_cells_and_add();
    check_overlap();
    check_grid();
    check_grades();
    check_footprint();
    check_navigator();
    check_vtol_and_window();
    check_names();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
