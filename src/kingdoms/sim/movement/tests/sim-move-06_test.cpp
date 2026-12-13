// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grades, footprints, grid links and navigator goals, against hand-built state.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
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

// clang-format off
// Reference cases, generated: set rshkgvpysx, 5 cases. Do not edit by hand.
struct PathCellFromWorldCase {
    const char* name{};
    int32_t x{};
    int32_t unused_y{};
    int32_t z{};
    uint32_t footprints{};
    uint32_t result{};
};
inline constexpr PathCellFromWorldCase path_cell_from_world_cases[] = {
    {"origin", 0, 99, 0, 0u, 0u},
    {"one cell", 1572864, 0, 1572864, 65537u, 65537u},
    {"wide footprint", 0, 0, 0, 2u, 65535u},
    {"half cell", 524287, 0, 0, 0u, 0u},
    {"packed pair", 0, 0, 1048576, 131074u, 65535u},
};
// End of reference cases rshkgvpysx.
// clang-format on

// clang-format off
// Reference cases, generated: set mvmvqxmgxt, 2 cases. Do not edit by hand.
enum UtilAddVec3Buffer : int8_t { util_add_vec3_words, util_add_vec3_addend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UtilAddVec3Ref {
    int8_t buffer{};
    int64_t offset{};
};
struct UtilAddVec3Case {
    const char* name{};
    UtilAddVec3Ref dest{};
    UtilAddVec3Ref src{};
    int32_t words_x{};
    int32_t words_y{};
    int32_t words_z{};
    int32_t words_tail{};
    int32_t addend_x{};
    int32_t addend_y{};
    int32_t addend_z{};
    UtilAddVec3Ref result{};
    /// Index into util_add_vec3_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr UtilAddVec3Case util_add_vec3_cases[] = {
    {"small", {util_add_vec3_words, 0}, {util_add_vec3_addend, 0}, 1, 2, 3, 9, 4, 5, 6, {util_add_vec3_words, 0}, 0, 3},
    {"wrap", {util_add_vec3_words, 0}, {util_add_vec3_addend, 0}, 2147483647, -1, 0, 0, 1, -1, (-2147483647 - 1), {util_add_vec3_words, 0}, 3, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UtilAddVec3Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UtilAddVec3Change util_add_vec3_changes[] = {
    {util_add_vec3_words, 0, 0x05},
    {util_add_vec3_words, 4, 0x07},
    {util_add_vec3_words, 8, 0x09},
    {util_add_vec3_words, 0, 0x00},
    {util_add_vec3_words, 1, 0x00},
    {util_add_vec3_words, 2, 0x00},
    {util_add_vec3_words, 3, 0x80},
    {util_add_vec3_words, 4, 0xfe},
    {util_add_vec3_words, 11, 0x80},
};
// End of reference cases mvmvqxmgxt.
// clang-format on

// clang-format off
// Reference cases, generated: set jhhmjmwssz, 1 case. Do not edit by hand.
enum SimVisitGridCellBuffer : int8_t { sim_visit_grid_cell_cell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimVisitGridCellRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimVisitGridCellCase {
    const char* name{};
    SimVisitGridCellRef cell_arg{};
};
inline constexpr SimVisitGridCellCase sim_visit_grid_cell_cases[] = {
    {"untouched", {sim_visit_grid_cell_cell, 0}},
};
// End of reference cases jhhmjmwssz.
// clang-format on

// clang-format off
// Reference cases, generated: set kwrymmppnm, 5 cases. Do not edit by hand.
enum SimFootprintsOverlapBuffer : int8_t { sim_footprints_overlap_left, sim_footprints_overlap_right };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SimFootprintsOverlapRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SimFootprintsOverlapCase {
    const char* name{};
    SimFootprintsOverlapRef unit_a{};
    SimFootprintsOverlapRef unit_b{};
    int32_t unused{};
    int32_t left_pos_x{};
    int32_t left_pos_z{};
    int16_t left_footprint_x{};
    int16_t left_footprint_z{};
    int32_t right_pos_x{};
    int32_t right_pos_z{};
    int16_t right_footprint_x{};
    int16_t right_footprint_z{};
    uint32_t right_flags{};
    int32_t result{};
};
inline constexpr SimFootprintsOverlapCase sim_footprints_overlap_cases[] = {
    {"same cell", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 99, 0, 0, 0, 0, 0, 0, 0, 0, 1u, 1},
    {"air", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 0, 0, 0, 0, 0, 0, 0, 0, 2u, 0},
    {"just inside half", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 524287, 0, 0, 0, 0, 0, 0, 0, 1u, 1},
    {"just outside half", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 524288, 0, 0, 0, 0, 0, 0, 0, 1u, 0},
    {"apart on z", {sim_footprints_overlap_left, 0}, {sim_footprints_overlap_right, 0}, 1, 0, 0, 1, 4, 0, 1572864, 1, 4, 1u, 1},
};
// End of reference cases kwrymmppnm.
// clang-format on

// clang-format off
// Reference cases, generated: set mrjkkzjkqt, 6 cases. Do not edit by hand.
enum PathBindGoalBuffer : int8_t { path_bind_goal_navigator, path_bind_goal_unit, path_bind_goal_goal, path_bind_goal_table, path_bind_goal_game, path_bind_goal_sample };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathBindGoalRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PathBindGoalCase {
    const char* name{};
    PathBindGoalRef navigator_arg{};
    PathBindGoalRef goal_arg{};
    PathBindGoalRef navigator_goal{};
    PathBindGoalRef navigator_unit{};
    int32_t navigator_point_count{};
    uint32_t navigator_stamp{};
    uint8_t navigator_flags{};
    int32_t unit_pos_x{};
    int32_t unit_pos_z{};
    PathBindGoalRef goal_head{};
    uint32_t table_sample{};
    uint32_t game_search{};
    uint32_t game_tick{};
    int32_t sample_x{};
    int32_t sample_y{};
    int32_t sample_z{};
    PathBindGoalRef game_ptr{};
    /// Index into path_bind_goal_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into path_bind_goal_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PathBindGoalCase path_bind_goal_cases[] = {
    {"row 33547264", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 33547264, 11584, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -33547264, 0, 0, {path_bind_goal_game, 0}, 0, 1, 0, 4},
    {"row 33558849", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 33558849, 11586, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -33558849, 0, 0, {path_bind_goal_game, 0}, 1, 1, 4, 4},
    {"row 64000000", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 64000000, 16000, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -64000000, 0, 0, {path_bind_goal_game, 0}, 2, 1, 8, 4},
    {"row 280830564", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 280830564, 33516, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -280830564, 0, 0, {path_bind_goal_game, 0}, 3, 1, 12, 4},
    {"row 1073676289", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 1073676289, 65534, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -1073676289, 0, 0, {path_bind_goal_game, 0}, 4, 1, 16, 4},
    {"row 102556129", {path_bind_goal_navigator, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_goal, 0}, {path_bind_goal_unit, 0}, 3, 0u, 0u, 102556129, 20254, {path_bind_goal_table, 0}, 4198400u, 0u, 100u, -102556129, 0, 0, {path_bind_goal_game, 0}, 5, 1, 20, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PathBindGoalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PathBindGoalChange path_bind_goal_changes[] = {
    {path_bind_goal_navigator, 276, 0x08},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x09},
    {path_bind_goal_navigator, 276, 0x08},
};
enum PathBindGoalCalled : uint8_t { path_bind_goal_calls_release, path_bind_goal_calls_mark, path_bind_goal_calls_active, path_bind_goal_calls_sample };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathBindGoalCall {
    PathBindGoalCalled called{};
    uint8_t argument_count{};
    PathBindGoalRef arguments[2]{};
    PathBindGoalRef result{};
};
inline constexpr PathBindGoalCall path_bind_goal_calls[] = {
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
    {path_bind_goal_calls_release, 2, {{-1, 0}, {path_bind_goal_navigator, 0}}, {-1, 0}},
    {path_bind_goal_calls_mark, 2, {{path_bind_goal_goal, 0}, {-1, 1024}}, {-1, 0}},
    {path_bind_goal_calls_active, 2, {{path_bind_goal_navigator, 0}, {-1, 1}}, {-1, 0}},
    {path_bind_goal_calls_sample, 2, {{path_bind_goal_goal, 0}, {-2, 0}}, {-1, 1}},
};
// End of reference cases mrjkkzjkqt.
// clang-format on

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::oa_ref32;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::CellGradeWindow;
using oa::kingdoms::sim::map::CellGrader;
using oa::kingdoms::sim::map::FootprintHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::MapWorld;
using oa::kingdoms::sim::movement::GoalHooks;
using oa::kingdoms::sim::movement::GridCell;
using oa::kingdoms::sim::movement::LocalFlyer;
using oa::kingdoms::sim::movement::RemoteFlyer;
using oa::kingdoms::sim::movement::RemoteGoalTemporary;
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
    std::vector<int32_t> bit_reads;
    int goal_b = 0;
    void* link_seen = nullptr;
    void* goal_b_seen = nullptr;
    int links_made = 0;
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
        hooks.read_bits = [](void* context, void*, int32_t count) {
            auto* self = static_cast<Hooks*>(context);
            self->log.push_back("bits");
            self->bit_reads.push_back(count);
            if (self->bit_reads.size() == 1 && !self->graded.empty()) {
                return self->graded[0];
            }
            return 0;
        };
        hooks.release_goal_link = [](void* context, void* link) {
            auto* self = static_cast<Hooks*>(context);
            self->link_seen = link;
            self->log.push_back("tail");
        };
        hooks.read_goal_b = [](void* context, void*, void* second) {
            auto* self = static_cast<Hooks*>(context);
            self->goal_b += 1;
            self->goal_b_seen = second;
            self->log.push_back("goal-b");
        };
        return hooks;
    }

    [[nodiscard]] GoalHooks goals() {
        GoalHooks hooks;
        hooks.context = this;
        hooks.link_make =
            [](void* context, oa::kingdoms::sim::movement::AirborneLink*, KingdomsUnit*, uint32_t) {
                static_cast<Hooks*>(context)->links_made += 1;
            };
        hooks.read_bits = [](void*, void*, int32_t) { return 0u; };
        return hooks;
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
    OA_CHECK(util_add_vec3(same, addend) == same);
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

void store_word(uint8_t* bytes, int16_t word) {
    std::memcpy(bytes, &word, sizeof word);
}

MapWorld world_view(World& world) {
    MapWorld view;
    view.game = world.game.get();
    view.plots = world.plots.data();
    return view;
}

CellGrader open_grader() {
    CellGrader grader;
    grader.slope_above_hard = 255;
    grader.slope_above_soft = 255;
    grader.slope_below_hard = 255;
    grader.slope_below_soft = 255;
    return grader;
}

void check_vtol_and_window() {
    OA_CHECK(sizeof(RemoteFlyer) == 0x27);
    OA_CHECK(sizeof(LocalFlyer) == 0x28);
    OA_CHECK(offsetof(RemoteGoalTemporary, second_goal) == 8);
    OA_CHECK(offsetof(RemoteGoalTemporary, link_unit) == 0x16);

    World world(8, 8);
    world.game->sea_level = 10;
    for (MapPlot& plot : world.plots) {
        plot.low_height = 10;
        plot.high_height = 10;
    }
    world.plots[5 * 8 + 3].marks = 0x8000;
    world.units[1].pos_x = 70;
    world.units[1].pos_y = 71;
    world.units[1].pos_z = 72;
    world.units[1].heading = 73;

    LocalFlyer local{};
    local.flag = 0xff;
    local.carried = 0x5a;
    local.prefix.pos_x = 1;
    path_init_local_vtol(local, &world.units[1], world.window());
    OA_CHECK(local.prefix.kind == 1u);
    OA_CHECK(local.prefix.unit == 1u);
    OA_CHECK(local.prefix.pos_x == 70);
    OA_CHECK(local.prefix.pos_y == 71);
    OA_CHECK(local.prefix.pos_z == 72);
    OA_CHECK(local.prefix.heading == 73);
    OA_CHECK(local.flag == 0xf9u);
    OA_CHECK(local.carried == 0x5au);

    LocalFlyer bare{};
    bare.flag = 0;
    bare.prefix.next_x = 41;
    bare.prefix.next_y = 40;
    bare.prefix.next_z = 43;
    path_init_local_vtol(bare, &world.units[1], world.window());
    OA_CHECK(bare.flag == 1u);
    OA_CHECK(bare.prefix.next_x == 0);
    OA_CHECK(bare.prefix.next_y == 0);
    OA_CHECK(bare.prefix.next_z == 0);
    OA_CHECK(bare.prefix.kind == 1u);

    LocalFlyer held{};
    held.flag = 0;
    held.prefix.pos_x = 21;
    held.prefix.next_x = 31;
    held.prefix.next_y = 32;
    path_init_local_vtol(held, nullptr, UnitWindow{});
    OA_CHECK(held.prefix.pos_x == 21);
    OA_CHECK(held.prefix.next_x == 31);
    OA_CHECK(held.prefix.next_y == 32);
    OA_CHECK(held.flag == 1u);
    OA_CHECK(held.prefix.kind == 1u);

    RemoteFlyer kept{};
    kept.prefix.pos_x = 21;
    kept.prefix.next_z = 23;
    kept.prefix.goal = 9;
    kept.prefix.unit = 3;
    kept.prefix.heading = 24;
    path_init_remote_vtol(kept, nullptr, UnitWindow{});
    OA_CHECK(kept.prefix.pos_x == 21);
    OA_CHECK(kept.prefix.next_z == 23);
    OA_CHECK(kept.prefix.heading == 24);
    OA_CHECK(kept.prefix.goal == 0u);
    OA_CHECK(kept.prefix.unit == 0u);
    OA_CHECK(kept.prefix.kind == 2u);

    Hooks hooks;
    local.prefix.goal = 4;
    path_set_local_vtol_goal(local, 8, hooks.navigator());
    OA_CHECK(local.prefix.goal == 8u);
    OA_CHECK(hooks.marked_goal == 4u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(local.flag == 0xf9u);
    OA_CHECK(local.carried == 0x5au);

    LocalFlyer fresh{};
    fresh.carried = 0x5a;
    fresh.flag = 0;
    hooks.marked_bits = 0;
    path_set_local_vtol_goal(fresh, 3, hooks.navigator());
    OA_CHECK(fresh.prefix.goal == 3u);
    OA_CHECK(hooks.marked_bits == 0u);
    OA_CHECK(fresh.flag == 1u);
    OA_CHECK(fresh.carried == 0x5au);

    RemoteFlyer remote{};
    remote.carried = 0x11;
    remote.prefix.pos_x = 1;
    remote.prefix.pos_y = 2;
    remote.prefix.pos_z = 3;
    path_init_remote_vtol(remote, &world.units[1], world.window());
    OA_CHECK(remote.prefix.kind == 2u);
    OA_CHECK(remote.prefix.unit == 1u);
    OA_CHECK(remote.prefix.pos_x == 70);
    OA_CHECK(remote.prefix.pos_y == 71);
    OA_CHECK(remote.prefix.pos_z == 72);
    OA_CHECK(remote.carried == 0x11u);

    remote.prefix.pos_x = 11;
    remote.prefix.pos_y = 12;
    remote.prefix.pos_z = 13;
    remote.prefix.heading = 14;
    hooks.graded = {1};
    hooks.bit_reads.clear();
    hooks.link_seen = nullptr;
    hooks.links_made = 0;
    NavigatorHooks reading = hooks.navigator();
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(remote.prefix.kind == 2u);
    OA_CHECK(remote.prefix.unit == 0u);
    OA_CHECK(remote.prefix.pos_x == 11);
    OA_CHECK(remote.prefix.pos_y == 12);
    OA_CHECK(remote.prefix.pos_z == 13);
    OA_CHECK(remote.prefix.heading == 14);
    OA_CHECK(hooks.link_seen != nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(hooks.link_seen) % 8u == 6u);
    OA_CHECK(hooks.links_made >= 1);
    OA_CHECK(hooks.goal_b == 0);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[0] == 2);
    OA_CHECK(hooks.bit_reads[1] == 2);

    hooks.graded = {2};
    hooks.bit_reads.clear();
    hooks.goal_b_seen = nullptr;
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(hooks.goal_b == 1);
    OA_CHECK(hooks.goal_b_seen != nullptr);
    OA_CHECK(reinterpret_cast<uintptr_t>(hooks.goal_b_seen) % 8u == 0u);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);
    OA_CHECK(remote.prefix.pos_x == 11);

    RemoteFlyer typed{};
    typed.prefix.kind = 7;
    hooks.graded.clear();
    hooks.bit_reads.clear();
    path_read_remote_vtol(typed, &hooks, reading, hooks.goals());
    OA_CHECK(typed.prefix.kind == 2u);

    hooks.graded = {0};
    hooks.bit_reads.clear();
    const int goals_before = hooks.goal_b;
    path_read_remote_vtol(remote, &hooks, reading, hooks.goals());
    OA_CHECK(hooks.goal_b == goals_before);
    OA_CHECK(hooks.bit_reads.size() == 2u);
    OA_CHECK(hooks.bit_reads[1] == 2);

    int32_t out[4] = {};
    CellGradeWindow window{};
    FootprintHooks footprint_hooks;
    map_fill_grade_window(
        open_grader(), 3, 5, 2, 2, out, window, world_view(world), footprint_hooks
    );
    OA_CHECK(out[0] == 7);
    OA_CHECK(out[1] == 6);
    OA_CHECK(out[2] == 6);
    OA_CHECK(out[3] == 6);
    OA_CHECK(window.origin_x == 2);
    OA_CHECK(window.origin_z == 4);
    map_fill_grade_window(
        open_grader(), 0, 0, 2, 0, out, window, world_view(world), footprint_hooks
    );
    OA_CHECK(window.origin_x == -1);
    OA_CHECK(window.origin_z == -1);
    int32_t origin_grade[1] = {};
    map_fill_grade_window(
        open_grader(), 0, 0, 1, 1, origin_grade, window, world_view(world), footprint_hooks
    );
    OA_CHECK(origin_grade[0] == 6);
}

void bind_ready(World& world, Navigator& navigator, Hooks& hooks, oa_ref32 goal) {
    navigator.unit = 1;
    hooks.mark_reads = 0;
    hooks.log.clear();
    path_bind_goal(navigator, goal, world.window(), *world.game, hooks.navigator());
}

void check_precision() {
    const int32_t rows[][4] = {
        {33547264, 11584, -33547264, 0x08},
        {33558849, 11586, -33558849, 0x09},
        {64000000, 16000, -64000000, 0x09},
        {280830564, 33516, -280830564, 0x09},
        {1073676289, 65534, -1073676289, 0x09},
        {102556129, 20254, -102556129, 0x08},
    };
    for (const auto& row : rows) {
        World world(2, 2);
        world.game->sim_tick = 100;
        world.units[1].pos_x = row[0];
        world.units[1].pos_z = row[1];
        Navigator navigator{};
        navigator.goal = 9;
        navigator.point_count = 3;
        navigator.flags = 0;
        navigator.stamp = 0;
        Hooks hooks;
        hooks.sample_return = 1;
        hooks.sample.x = row[2];
        hooks.sample.z = 0;
        bind_ready(world, navigator, hooks, 9);
        OA_CHECK(navigator.flags == static_cast<uint8_t>(row[3]));
    }
}

void check_bind_edges() {
    World world(2, 2);
    world.game->sim_tick = 100;
    world.game->ai_search = 7;
    UnitWindow units = world.window();
    Navigator navigator{};
    navigator.goal = 7;
    path_init_navigator(navigator, &world.units[1], units);
    OA_CHECK(navigator.goal == 0u);
    OA_CHECK(navigator.unit == 1u);

    Hooks hooks;
    hooks.marked_bits = 0;
    path_set_goal(navigator, 4, hooks.navigator());
    OA_CHECK(navigator.goal == 4u);
    OA_CHECK(hooks.marked_bits == 0u);

    navigator.goal = 5;
    navigator.flags = 1;
    navigator.stamp = 100;
    hooks.marked_bits = 0;
    hooks.active = -1;
    bind_ready(world, navigator, hooks, 0);
    OA_CHECK(hooks.search_seen == 7u);
    OA_CHECK(hooks.marked_goal == 5u);
    OA_CHECK(hooks.marked_bits == 0x400u);
    OA_CHECK(navigator.goal == 0u);
    OA_CHECK(hooks.active == 0);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.goal = 1;
    navigator.flags = 0xff;
    navigator.point_count = 0;
    navigator.stamp = 100;
    hooks.sample_return = 0;
    bind_ready(world, navigator, hooks, 2);
    OA_CHECK(navigator.flags == 0xfeu);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = -458752;
    world.units[1].pos_z = -196608;
    world.units[1].node_list = 0;
    store_word(navigator.points + 0, -8);
    store_word(navigator.points + 2, -6);
    store_word(navigator.points + 4, 0);
    hooks.sample_return = 1;
    hooks.sample.x = -458752;
    hooks.sample.z = -524288;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x09u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    store_word(navigator.points + 0, -4);
    store_word(navigator.points + 2, -4);
    store_word(navigator.points + 4, -6);
    hooks.sample.x = -131072;
    hooks.sample.z = -196608;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 3;
    navigator.stamp = 100;
    navigator.goal = 9;
    world.units[1].pos_x = 0;
    world.units[1].pos_z = 0;
    store_word(navigator.points + 0, 0);
    store_word(navigator.points + 2, 0);
    store_word(navigator.points + 4, 0);
    hooks.sample.x = 0;
    hooks.sample.z = 0;
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.goal = 9;
    navigator.stamp = 100;
    world.units[1].node_list = 1;
    world.units[1].pos_x = 0x00050000;
    world.units[1].pos_z = 0x00070000;
    hooks.sample.x = 0x00090000;
    hooks.sample.z = 0x000b0000;
    hooks.sample_return = 1;
    hooks.marks = {0x10000000u, 0x10000000u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK(navigator.anchor_x == 5);
    OA_CHECK(navigator.anchor_z == 7);
    OA_CHECK(navigator.goal_cell_x == 9);
    OA_CHECK(navigator.goal_cell_z == 11);
    OA_CHECK(navigator.flags == 0x09u);

    navigator.flags = 1;
    navigator.point_count = 0;
    navigator.anchor_x = 0;
    navigator.anchor_z = 0;
    navigator.goal = 9;
    hooks.marks = {0x10000000u, 0x10000000u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 0);
    OA_CHECK(navigator.anchor_x == 0);
    OA_CHECK(navigator.flags == 0x08u);

    navigator.flags = 0;
    navigator.point_count = 0;
    navigator.goal = 9;
    world.units[1].node_list = 1;
    hooks.sample_return = 0x100;
    hooks.marks = {0u, 0u};
    bind_ready(world, navigator, hooks, 9);
    OA_CHECK(navigator.point_count == 2);
    OA_CHECK((navigator.flags & 1u) == 1u);
}

void level_plots(World& world, uint8_t height) {
    for (MapPlot& plot : world.plots) {
        plot.low_height = height;
        plot.high_height = height;
        plot.marks = 0;
        plot.feature = 0xffff;
        plot.ground_unit = 0;
    }
}

void check_grade_edges() {
    World world(4, 4);
    MovementClass move_class = open_class();
    OA_CHECK(map_score_move_rect(move_class, 0, -1, 1, 0, world.map()) == 0);
    OA_CHECK(map_score_move_rect(move_class, 0, 3, 1, 1, world.map()) == 0);

    level_plots(world, 0);
    world.units[1].flags = 0;
    world.units[1].motion = 0;
    world.units[1].def = 1;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    world.plots[0].ground_unit = 0;

    world.units[1].flags = 0x01000000;
    world.units[1].motion = 1;
    world.motions[0].stamp = 10;
    move_class.far_tick = 10;
    move_class.near_tick = 100;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 2);
    world.plots[0].ground_unit = 0;
    world.units[1].motion = 0;
    move_class.far_tick = 0;
    move_class.near_tick = 0;

    world.game->sea_level = 10;
    level_plots(world, 10);
    move_class.max_water_depth = 0;
    move_class.min_water_depth = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    move_class.max_water_depth = 10000;
    move_class.min_water_depth = -10000;

    world.game->sea_level = 0;
    level_plots(world, 10);
    world.plots[0].high_height = 15;
    move_class.bad_slope = 5;
    move_class.max_slope = 4;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);

    world.game->sea_level = 20;
    level_plots(world, 10);
    world.plots[0].high_height = 15;
    move_class.bad_slope = 0;
    move_class.max_slope = 255;
    move_class.bad_water_slope = 5;
    move_class.max_water_slope = 4;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 6);
    move_class.bad_water_slope = 255;
    move_class.max_water_slope = 255;

    world.game->sea_level = 0;
    level_plots(world, 0);
    world.plots[0].high_height = 5;
    move_class.bad_slope = 3;
    move_class.max_slope = 5;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 4);
    move_class.bad_slope = 255;
    move_class.max_slope = 255;

    world.game->sea_level = 10;
    level_plots(world, 10);
    world.plots[0].marks = 0x8000;
    move_class.bad_max_water_depth = 0;
    move_class.bad_min_water_depth = 0;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 7);
    move_class.bad_max_water_depth = 10000;
    move_class.bad_min_water_depth = -10000;

    level_plots(world, 10);
    world.game->sea_level = 10;
    move_class.min_water_depth = 0;
    move_class.bad_min_water_depth = 5;
    move_class.max_water_depth = 10000;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 1, 1, world.map()) == 4);
    move_class.min_water_depth = -10000;
    move_class.bad_min_water_depth = -10000;

    world.game->sea_level = 0;
    level_plots(world, 0);
    world.plots[0].high_height = 8;
    move_class.bad_slope = 5;
    move_class.max_slope = 10;
    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.units[1].motion = 0;
    world.defs[1].capability_flags = 0x40000000;
    world.plots[1].ground_unit = 1;
    world.plots[1].marks = 0x2000;
    OA_CHECK(map_score_move_rect(move_class, 0, 0, 2, 1, world.map()) == 3);
}

void block_plot(World& world, int32_t index) {
    world.features[0].flags = 0x20;
    world.plots[static_cast<std::size_t>(index)].feature = 0;
}

void check_edge_corners() {
    World wide(8, 8);
    MovementClass wide_class = open_class();
    wide_class.footprint_x = 2;
    wide_class.footprint_z = 2;
    const int32_t corners[] = {11, 20, 33, 12};
    for (int32_t index : corners) {
        block_plot(wide, index);
        OA_CHECK(map_score_rect_edges(wide_class, 2, 2, wide.map()) == 4);
        wide.plots[static_cast<std::size_t>(index)].feature = 0xffff;
    }
}

void open_unit(World& world, KingdomsUnit& unit) {
    unit.def = 1;
    unit.seat_byte = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;
    world.defs[1].max_slope = 255;
    world.sight[0] = 1;
}

void check_open_edges() {
    World narrow(1, 1);
    KingdomsUnit& one = narrow.units[1];
    one.footprint_x = 0;
    one.footprint_z = 0;
    one.seat_byte = 0;
    NavigatorSample at_bound;
    at_bound.x = 0x7ffff;
    at_bound.z = 0;
    OA_CHECK(map_footprint_is_open(one, at_bound, narrow.map()) == 1);
    at_bound.x = 0x80000;
    OA_CHECK(map_footprint_is_open(one, at_bound, narrow.map()) == 0);

    World world(4, 4);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 0;
    NavigatorSample position;
    position.x = 0x300000;
    position.z = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    position.x = 0;
    position.z = 0x300000;
    unit.footprint_x = 0;
    unit.footprint_z = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);

    position.x = 0;
    position.z = 0;
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.seat_byte = 16;
    world.sight[0] = 0xffff;
    world.plots[0].marks = 0x1000;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[0].marks = 0;
    unit.seat_byte = 0;
    world.sight[0] = 1;

    world.game->sea_level = 0;
    world.plots[0].low_height = 10;
    world.plots[0].high_height = 15;
    world.defs[1].max_slope = 5;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);

    world.plots[0].low_height = 0;
    world.plots[0].high_height = 0;
    world.defs[1].max_slope = 255;
    world.defs[1].max_water_depth = 0;
    world.defs[1].min_water_depth = -10;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);

    world.defs[1].max_water_depth = 10;
    world.defs[1].min_water_depth = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.defs[1].max_water_depth = 10000;
    world.defs[1].min_water_depth = -10000;

    unit.flags = 0x01000000;
    world.plots[0].ground_unit = 1;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
    world.plots[0].ground_unit = 0;
    unit.flags = 0;

    world.game->feature_def_count = 2;
    world.plots[0].feature = 2;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 0);
    world.plots[0].feature = 0xffff;

    world.plots[1].feature = 0xfffe;
    world.plots[1].back_x = 1;
    world.plots[1].back_z = 0;
    world.plots[0].feature = 0xffff;
    position.x = 0x100000;
    world.features[0].flags = 0x20;
    world.plots[3].feature = 0;
    OA_CHECK(map_footprint_is_open(unit, position, world.map()) == 1);
}

void check_lists_and_overlap() {
    World world(2, 2);
    UnitWindow units = world.window();
    GridCell cell{};
    sim_link_grid_head(cell, world.units[3], units);
    sim_link_grid_head(cell, world.units[2], units);
    sim_link_grid_head(cell, world.units[1], units);
    sim_unlink_grid_unit(cell, world.units[3], units);
    OA_CHECK(cell.head == 1u);
    OA_CHECK(world.units[1].chain_next == 2u);
    OA_CHECK(world.units[2].chain_next == 0u);
    OA_CHECK(world.units[3].chain_next == 0u);

    GridCell again{};
    sim_link_grid_head(again, world.units[1], units);
    sim_link_grid_head(again, world.units[2], units);
    GridCell* linked = &again;
    sim_retarget_grid_link(world.units[1], &again, linked, units);
    OA_CHECK(again.head == 2u);
    OA_CHECK(world.units[2].chain_next == 1u);
    OA_CHECK(world.units[1].chain_next == 0u);

    KingdomsUnit left{};
    KingdomsUnit right{};
    right.flags = 1;
    left.pos_x = 0x7ffff;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
    left.pos_x = 0x80000;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 0);

    left.pos_x = 0;
    left.footprint_x = 1;
    left.footprint_z = 4;
    right.footprint_x = 1;
    right.footprint_z = 4;
    right.pos_z = 0x180000;
    OA_CHECK(sim_footprints_overlap(left, right, 0) == 1);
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

void call_missing_nav() {
    World world(2, 2);
    Navigator navigator{};
    navigator.point_count = 3;
    Hooks hooks;
    hooks.sample_return = 1;
    path_bind_goal(navigator, 4, world.window(), *world.game, hooks.navigator());
}

void call_short_grades() {
    World world(4, 4);
    CellGradeWindow window{};
    FootprintHooks hooks;
    std::span<int32_t> grades;
    map_fill_grade_window(open_grader(), 0, 0, 1, 1, grades, window, world_view(world), hooks);
}

void call_score_match() {
    MoveMap map{};
    (void)map_score_move_rect(open_class(), 0, 0, 1, 1, map);
}

void call_score_plot() {
    World world(2, 2);
    MoveMap map = world.map();
    map.plots = nullptr;
    (void)map_score_move_rect(open_class(), 0, 0, 1, 1, map);
}

void call_score_feature() {
    World world(2, 2);
    world.plots[0].feature = 0;
    MoveMap map = world.map();
    map.features = nullptr;
    (void)map_score_move_rect(open_class(), 0, 0, 1, 1, map);
}

void call_score_definition() {
    World world(2, 2);
    world.units[1].flags = 0x01000000;
    world.units[1].def = 0;
    world.plots[0].ground_unit = 1;
    (void)map_score_move_rect(open_class(), 0, 0, 1, 1, world.map());
}

void call_score_motion() {
    World world(2, 2);
    world.units[1].flags = 0x01000000;
    world.units[1].def = 1;
    world.units[1].motion = 1;
    world.plots[0].ground_unit = 1;
    MoveMap map = world.map();
    map.motions = nullptr;
    (void)map_score_move_rect(open_class(), 0, 0, 1, 1, map);
}

void call_open_match() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    NavigatorSample position{};
    MoveMap map = world.map();
    map.game = nullptr;
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_definition() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    unit.seat_byte = 0;
    unit.def = 0;
    world.sight[0] = 1;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, world.map());
}

void call_open_feature() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 1;
    world.plots[0].feature = 0;
    MoveMap map = world.map();
    map.features = nullptr;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_plot() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    open_unit(world, unit);
    world.sight[0] = 1;
    MoveMap map = world.map();
    map.plot_count = 0;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_open_sight() {
    World world(2, 2);
    KingdomsUnit& unit = world.units[1];
    unit.footprint_x = 1;
    unit.footprint_z = 1;
    MoveMap map = world.map();
    map.sight = nullptr;
    NavigatorSample position{};
    (void)map_footprint_is_open(unit, position, map);
}

void call_init_slot() {
    World world(2, 2);
    Navigator navigator{};
    path_init_navigator(navigator, &world.units[0], world.window());
}

void call_far_point() {
    World world(2, 2);
    Navigator navigator{};
    navigator.point_count = 80;
    Hooks hooks;
    hooks.sample_return = 1;
    path_bind_goal(navigator, 1, world.window(), *world.game, hooks.navigator());
}

void call_fill_north() {
    World world(4, 4);
    int32_t grades[1] = {};
    CellGradeWindow window{};
    FootprintHooks hooks;
    map_fill_grade_window(open_grader(), 0, -1, 1, 1, grades, window, world_view(world), hooks);
}

void call_fill_no_plots() {
    World world(4, 4);
    int32_t grades[1] = {};
    CellGradeWindow window{};
    FootprintHooks hooks;
    MapWorld view = world_view(world);
    view.plots = nullptr;
    map_fill_grade_window(open_grader(), 0, 0, 1, 1, grades, window, view, hooks);
}

void call_fill_east() {
    World world(4, 4);
    int32_t grades[2] = {};
    CellGradeWindow window{};
    FootprintHooks hooks;
    map_fill_grade_window(open_grader(), 3, 0, 2, 1, grades, window, world_view(world), hooks);
}

void call_fill_south() {
    World world(4, 4);
    int32_t grades[2] = {};
    CellGradeWindow window{};
    FootprintHooks hooks;
    map_fill_grade_window(open_grader(), 0, 3, 1, 2, grades, window, world_view(world), hooks);
}

void call_link_stray() {
    World world(2, 2);
    GridCell cell{};
    KingdomsUnit stray{};
    sim_link_grid_head(cell, stray, world.window());
}

void check_ends() {
    expect_end("sim_unlink_grid_unit: grid link\n", call_missing_link);
    expect_end("not implemented: mark_goal\n", call_unset_mark);
    expect_end("sim_retarget_grid_link: grid cell\n", call_null_cell);
    expect_end("path_bind_goal: navigator unit\n", call_missing_nav);
    expect_end("map_fill_grade_window: grade window\n", call_short_grades);
    expect_end("map_score_move_rect: match\n", call_score_match);
    expect_end("map_score_move_rect: map plot\n", call_score_plot);
    expect_end("map_score_move_rect: feature definition\n", call_score_feature);
    expect_end("map_score_move_rect: unit definition\n", call_score_definition);
    expect_end("map_score_move_rect: motion\n", call_score_motion);
    expect_end("map_footprint_is_open: match\n", call_open_match);
    expect_end("map_footprint_is_open: unit definition\n", call_open_definition);
    expect_end("map_footprint_is_open: feature definition\n", call_open_feature);
    expect_end("map_footprint_is_open: map plot\n", call_open_plot);
    expect_end("map_footprint_is_open: sight word\n", call_open_sight);
    expect_end("path_init_navigator: navigator unit\n", call_init_slot);
    expect_end("path_bind_goal: navigator points\n", call_far_point);
    expect_end("map_fill_grade_window: map plot\n", call_fill_north);
    expect_end("map_fill_grade_window: map plot\n", call_fill_east);
    expect_end("map_fill_grade_window: map plot\n", call_fill_south);
    expect_end("sim_link_grid_head: navigator unit\n", call_link_stray);
    expect_end("map_fill_grade_window: map plot\n", call_fill_no_plots);
}
#endif

void check_recorded() {
    for (const PathCellFromWorldCase& item : path_cell_from_world_cases) {
        const auto footprint_x = static_cast<int16_t>(item.footprints);
        const auto footprint_z = static_cast<int16_t>(item.footprints >> 16);
        OA_CHECK(
            path_cell_from_world(item.x, item.unused_y, item.z, footprint_x, footprint_z) ==
            item.result
        );
    }
    for (const UtilAddVec3Case& item : util_add_vec3_cases) {
        int32_t before[4] = {item.words_x, item.words_y, item.words_z, item.words_tail};
        uint8_t expect[16]{};
        std::memcpy(expect, before, sizeof expect);
        for (uint32_t index = 0; index < item.change_count; ++index) {
            const UtilAddVec3Change& change = util_add_vec3_changes[item.first_change + index];
            OA_CHECK(change.buffer == util_add_vec3_words);
            expect[change.offset] = change.value;
        }
        const int32_t addend[3] = {item.addend_x, item.addend_y, item.addend_z};
        int32_t dest[4]{};
        std::memcpy(dest, before, sizeof dest);
        OA_CHECK(util_add_vec3(dest, addend) == dest);
        OA_CHECK(item.result.buffer == util_add_vec3_words);
        OA_CHECK(item.result.offset == 0);
        OA_CHECK(std::memcmp(dest, expect, sizeof expect) == 0);
    }
    for (const SimVisitGridCellCase& item : sim_visit_grid_cell_cases) {
        GridCell cell{};
        OA_CHECK(item.cell_arg.buffer == sim_visit_grid_cell_cell);
        OA_CHECK(item.cell_arg.offset == 0);
        sim_visit_grid_cell(&cell);
    }
    for (const SimFootprintsOverlapCase& item : sim_footprints_overlap_cases) {
        KingdomsUnit left{};
        KingdomsUnit right{};
        left.pos_x = item.left_pos_x;
        left.pos_z = item.left_pos_z;
        left.footprint_x = item.left_footprint_x;
        left.footprint_z = item.left_footprint_z;
        right.pos_x = item.right_pos_x;
        right.pos_z = item.right_pos_z;
        right.footprint_x = item.right_footprint_x;
        right.footprint_z = item.right_footprint_z;
        right.flags = item.right_flags;
        OA_CHECK(sim_footprints_overlap(left, right, item.unused) == item.result);
    }
    for (const PathBindGoalCase& item : path_bind_goal_cases) {
        World world(2, 2);
        world.game->sim_tick = item.game_tick;
        world.game->ai_search = item.game_search;
        world.units[1].pos_x = item.unit_pos_x;
        world.units[1].pos_z = item.unit_pos_z;
        Navigator navigator{};
        navigator.goal = 9;
        navigator.point_count = item.navigator_point_count;
        navigator.flags = item.navigator_flags;
        navigator.stamp = item.navigator_stamp;
        Hooks hooks;
        hooks.sample_return = 1;
        hooks.sample.x = item.sample_x;
        hooks.sample.y = item.sample_y;
        hooks.sample.z = item.sample_z;
        bind_ready(world, navigator, hooks, 9);
        OA_CHECK(item.change_count == 1u);
        const PathBindGoalChange& change = path_bind_goal_changes[item.first_change];
        OA_CHECK(change.buffer == path_bind_goal_navigator);
        OA_CHECK(change.offset == 276u);
        OA_CHECK(navigator.flags == change.value);
        OA_CHECK(item.call_count == 4u);
        const PathBindGoalCall& marked = path_bind_goal_calls[item.first_call + 1];
        OA_CHECK(marked.called == path_bind_goal_calls_mark);
        OA_CHECK(marked.arguments[1].offset == 1024);
        const PathBindGoalCall& active = path_bind_goal_calls[item.first_call + 2];
        OA_CHECK(active.called == path_bind_goal_calls_active);
        OA_CHECK(active.arguments[1].offset == 1);
    }
}

} // namespace

int main() {
    check_cells_and_add();
    check_overlap();
    check_grid();
    check_grades();
    check_footprint();
    check_navigator();
    check_vtol_and_window();
    check_precision();
    check_recorded();
    check_bind_edges();
    check_grade_edges();
    check_edge_corners();
    check_open_edges();
    check_lists_and_overlap();
    check_names();
#ifndef _WIN32
    check_ends();
#endif
    return oa::test::check_exit_status();
}
