// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature words, packed path costs, path rectangles, structure placement and
// road footprints, against hand-built match state.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::CellHeightHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::PathScoreHooks;
using oa::kingdoms::sim::map::PlotAtHooks;
using oa::kingdoms::sim::map::feature_continuation;
using oa::kingdoms::sim::map::feature_index;
using oa::kingdoms::sim::map::feature_index_limit;
using oa::kingdoms::sim::map::feature_none;
using oa::kingdoms::sim::map::footprint_on_road;
using oa::kingdoms::sim::map::map_cell_not_implemented;
using oa::kingdoms::sim::map::occupy_ground;
using oa::kingdoms::sim::map::plot_mark_road;
using oa::kingdoms::sim::map::snap_structure_position;
using oa::kingdoms::sim::map::store_path_cost;
using oa::kingdoms::sim::map::visit_path_rectangle;

constexpr int32_t half_cell = OA_KINGDOMS_CELL / 2;

[[nodiscard]] uint32_t pack_cell(int16_t x, int16_t z) {
    return static_cast<uint32_t>(static_cast<uint16_t>(x)) |
           (static_cast<uint32_t>(static_cast<uint16_t>(z)) << 16);
}

void set_grid(MovementClass& move_class, uint32_t width, uint32_t height) {
    std::memcpy(move_class.kept, &width, sizeof width);
    std::memcpy(move_class.kept + sizeof width, &height, sizeof height);
}

void set_columns(MovementClass& move_class, int32_t columns) {
    std::memcpy(move_class.kept, &columns, sizeof columns);
}

struct ScoreLog {
    std::vector<std::pair<int32_t, int32_t>> cells;
};

void record_score(void* context, MovementClass*, int32_t x, int32_t z) {
    static_cast<ScoreLog*>(context)->cells.emplace_back(x, z);
}

void expect_scores(
    const std::vector<std::pair<int32_t, int32_t>>& got,
    const std::vector<std::pair<int32_t, int32_t>>& want
) {
    OA_CHECK(got.size() == want.size());
    if (got.size() != want.size()) {
        return;
    }
    for (std::size_t index = 0; index < got.size(); ++index) {
        OA_CHECK(got[index].first == want[index].first);
        OA_CHECK(got[index].second == want[index].second);
    }
}

std::vector<std::pair<int32_t, int32_t>> twice(std::vector<std::pair<int32_t, int32_t>> cells) {
    std::vector<std::pair<int32_t, int32_t>> scored;
    scored.reserve(cells.size() * 2);
    for (const auto& cell : cells) {
        scored.push_back(cell);
        scored.push_back(cell);
    }
    return scored;
}

void check_feature_words() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 4;
    OA_CHECK(feature_index_limit == 0xfffa);
    OA_CHECK(feature_continuation == 0xfffe);
    OA_CHECK(feature_none == 0xffff);

    MapPlot plot{};
    plot.feature = 0;
    OA_CHECK(feature_index(*game, plot) == 0);
    plot.feature = 7;
    OA_CHECK(feature_index(*game, plot) == 7);
    plot.feature = 0xfff9;
    OA_CHECK(feature_index(*game, plot) == 0xfff9);

    constexpr uint16_t sentinels[] = {0xfffa, 0xfffb, 0xfffc, 0xfffd, 0xffff};
    for (const uint16_t word : sentinels) {
        plot.feature = word;
        plot.back_x = 1;
        OA_CHECK(feature_index(*game, plot) == feature_none);
    }

    std::vector<MapPlot> plots(8);
    plots[0].feature = 42;
    plots[5].feature = feature_continuation;
    plots[5].back_z = 1;
    plots[5].back_x = 1;
    OA_CHECK(feature_index(*game, plots[5]) == 42);

    plots[3].feature = feature_index_limit;
    plots[4].feature = feature_continuation;
    plots[4].back_z = 0;
    plots[4].back_x = 1;
    OA_CHECK(feature_index(*game, plots[4]) == feature_index_limit);

    plots[6].feature = feature_continuation;
    plots[6].back_z = 0;
    plots[6].back_x = 0;
    OA_CHECK(feature_index(*game, plots[6]) == feature_continuation);

    plots[2].feature = feature_continuation;
    plots[7].feature = feature_continuation;
    plots[7].back_z = 1;
    plots[7].back_x = 1;
    OA_CHECK(feature_index(*game, plots[7]) == feature_continuation);
}

void check_path_costs() {
    MovementClass move_class{};
    set_columns(move_class, 4);
    std::vector<uint32_t> cells(8, 0);

    store_path_cost(move_class, cells.data(), 0, 0, 5);
    OA_CHECK(cells[0] == 5u);

    cells[0] = 0x8u;
    store_path_cost(move_class, cells.data(), 0, 0, 5);
    OA_CHECK(cells[0] == 0x0du);

    cells.assign(8, 0);
    store_path_cost(move_class, cells.data(), 0, 7, 3);
    OA_CHECK(cells[0] == 0x30000000u);
    OA_CHECK(cells[1] == 0u);

    cells.assign(8, 0);
    store_path_cost(move_class, cells.data(), 1, 8, 1);
    OA_CHECK(cells[5] == 1u);
    OA_CHECK(cells[4] == 0u);

    cells.assign(8, 0);
    store_path_cost(move_class, cells.data(), 0, 0, 0x1fu);
    OA_CHECK(cells[0] == 0x1fu);

    cells.assign(8, 0xffffffffu);
    store_path_cost(move_class, cells.data(), 2, 3, 0);
    OA_CHECK(cells[2] == 0xffff8fffu);
    OA_CHECK(cells[1] == 0xffffffffu);
    OA_CHECK(cells[3] == 0xffffffffu);

    std::vector<uint32_t> padded(8, 0);
    uint32_t* const grid = padded.data() + 4;
    store_path_cost(move_class, grid, 0, -1, 1);
    OA_CHECK(padded[0] == 0x10000000u);
    OA_CHECK(padded[4] == 0u);
}

void check_rectangles() {
    MovementClass move_class{};
    set_grid(move_class, 16, 16);
    ScoreLog log;
    PathScoreHooks hooks;
    hooks.context = &log;
    hooks.score_cell = record_score;

    visit_path_rectangle(move_class, pack_cell(2, 3), pack_cell(0, 0), hooks);
    expect_scores(log.cells, twice({{2, 3}}));

    log.cells.clear();
    visit_path_rectangle(move_class, pack_cell(1, 1), pack_cell(1, 1), hooks);
    expect_scores(log.cells, twice({{1, 1}, {2, 1}, {1, 2}, {2, 2}}));

    log.cells.clear();
    move_class.footprint_x = 1;
    move_class.footprint_z = 2;
    visit_path_rectangle(move_class, pack_cell(3, 2), pack_cell(0, 1), hooks);
    expect_scores(
        log.cells, twice({{2, 0}, {3, 0}, {2, 1}, {3, 1}, {2, 2}, {3, 2}, {2, 3}, {3, 3}})
    );

    log.cells.clear();
    move_class.footprint_x = 5;
    move_class.footprint_z = 5;
    set_grid(move_class, 4, 4);
    visit_path_rectangle(move_class, pack_cell(0, 0), pack_cell(1, 1), hooks);
    expect_scores(log.cells, twice({{0, 0}, {1, 0}, {0, 1}, {1, 1}}));

    log.cells.clear();
    move_class.footprint_x = 0;
    move_class.footprint_z = 0;
    visit_path_rectangle(move_class, pack_cell(8, 8), pack_cell(0, 0), hooks);
    OA_CHECK(log.cells.empty());

    visit_path_rectangle(move_class, pack_cell(0, 0), pack_cell(0, -1), hooks);
    OA_CHECK(log.cells.empty());

    visit_path_rectangle(move_class, pack_cell(-2, 0), pack_cell(-1, 0), hooks);
    expect_scores(log.cells, twice({{0, 0}, {1, 0}, {2, 0}, {3, 0}}));

    log.cells.clear();
    hooks.score_cell = nullptr;
    visit_path_rectangle(move_class, pack_cell(0, 0), pack_cell(1, 1), hooks);
    OA_CHECK(log.cells.empty());
}

struct HeightProbe {
    uint32_t packed = 0;
    int calls = 0;
    uint8_t height = 0;
};

uint8_t take_height(void* context, const KingdomsUnitDef*, uint32_t packed) {
    auto* probe = static_cast<HeightProbe*>(context);
    probe->calls += 1;
    probe->packed = packed;
    return probe->height;
}

void check_snap() {
    KingdomsUnitDef def{};
    def.bmcode = 1;
    int32_t pos_x = 0x111;
    int32_t pos_y = 0x222;
    int32_t pos_z = 0x333;
    HeightProbe probe;
    probe.height = 9;
    CellHeightHooks hooks;
    hooks.context = &probe;
    hooks.footprint_height = take_height;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.calls == 0);
    OA_CHECK(pos_x == 0x111);
    OA_CHECK(pos_y == 0x222);
    OA_CHECK(pos_z == 0x333);

    def.bmcode = 0;
    pos_x = 0;
    pos_y = 99;
    pos_z = 0;
    probe.height = 10;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.calls == 1);
    OA_CHECK(probe.packed == 0u);
    OA_CHECK(pos_x == 0);
    OA_CHECK(pos_y == 0xa0000);
    OA_CHECK(pos_z == 0);

    pos_x = half_cell;
    pos_y = 1;
    pos_z = half_cell;
    probe.height = 4;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 0x00010001u);
    OA_CHECK(pos_x == 0x100000);
    OA_CHECK(pos_y == 0x40000);
    OA_CHECK(pos_z == 0x100000);

    pos_x = half_cell - 1;
    pos_y = 1;
    pos_z = OA_KINGDOMS_CELL;
    probe.height = 7;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 0x00010000u);
    OA_CHECK(pos_x == 0);
    OA_CHECK(pos_y == 0x70000);
    OA_CHECK(pos_z == OA_KINGDOMS_CELL);

    def.footprint_x = 2;
    def.footprint_z = 4;
    pos_x = 0x300000;
    pos_y = 5;
    pos_z = 0x500000;
    probe.height = 12;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 0x00030002u);
    OA_CHECK(pos_x == 0x300000);
    OA_CHECK(pos_y == 0xc0000);
    OA_CHECK(pos_z == 0x500000);

    def.footprint_x = -1;
    def.footprint_z = 0;
    pos_x = OA_KINGDOMS_CELL;
    pos_y = 0;
    pos_z = 0x40000;
    probe.height = 3;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 2u);
    OA_CHECK(pos_x == 0x180000);
    OA_CHECK(pos_y == 0x30000);
    OA_CHECK(pos_z == 0);

    def.footprint_x = 0;
    pos_x = -half_cell;
    pos_z = 0;
    probe.height = 1;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 0u);
    OA_CHECK(pos_x == 0);
    OA_CHECK(pos_z == 0);

    pos_x = -half_cell - 1;
    pos_z = 0;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(static_cast<int16_t>(probe.packed) == -1);
    OA_CHECK(pos_x == -OA_KINGDOMS_CELL);
    OA_CHECK(pos_z == 0);

    pos_x = -1;
    pos_z = 0;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.packed == 0u);
    OA_CHECK(pos_x == 0);
    OA_CHECK(pos_z == 0);

    hooks.footprint_height = nullptr;
    pos_x = half_cell;
    pos_y = 99;
    pos_z = half_cell;
    const int calls_before = probe.calls;
    snap_structure_position(def, pos_x, pos_y, pos_z, hooks);
    OA_CHECK(probe.calls == calls_before);
    OA_CHECK(pos_x == OA_KINGDOMS_CELL);
    OA_CHECK(pos_y == 0);
    OA_CHECK(pos_z == OA_KINGDOMS_CELL);
}

struct RoadMap {
    int32_t tiles_x = 4;
    int32_t tiles_y = 4;
    int calls = 0;
    std::vector<MapPlot> plots;

    RoadMap() : plots(static_cast<std::size_t>(tiles_x * tiles_y)) {
        for (int32_t z = 0; z < tiles_y; ++z) {
            for (int32_t x = 0; x < tiles_x; ++x) {
                plots[static_cast<std::size_t>(z * tiles_x + x)].marks =
                    ((x + z) % 2 == 0) ? plot_mark_road : static_cast<uint16_t>(0x0001);
            }
        }
    }
};

struct OnePlot {
    const MapPlot* plot = nullptr;
};

const MapPlot* one_plot_at(void* context, int32_t, int32_t) {
    return static_cast<OnePlot*>(context)->plot;
}

const MapPlot* road_plot(void* context, int32_t x, int32_t z) {
    auto* map = static_cast<RoadMap*>(context);
    map->calls += 1;
    if (x < 0 || z < 0 || x >= map->tiles_x || z >= map->tiles_y) {
        return nullptr;
    }
    return &map->plots[static_cast<std::size_t>(z * map->tiles_x + x)];
}

KingdomsUnit moving_unit(int16_t x, int16_t z, int16_t foot_x, int16_t foot_z) {
    KingdomsUnit unit{};
    unit.motion = 1;
    unit.flags = occupy_ground;
    unit.cell[0] = x;
    unit.cell[1] = z;
    unit.footprint_x = foot_x;
    unit.footprint_z = foot_z;
    return unit;
}

void check_roads() {
    RoadMap map;
    PlotAtHooks hooks;
    hooks.context = &map;
    hooks.plot_at = road_plot;

    KingdomsUnit stopped = moving_unit(0, 0, 1, 1);
    stopped.motion = 0;
    OA_CHECK(footprint_on_road(stopped, hooks) == 0);

    KingdomsUnit airborne = moving_unit(0, 0, 1, 1);
    airborne.flags = 2;
    OA_CHECK(footprint_on_road(airborne, hooks) == 0);

    KingdomsUnit other_bits = moving_unit(0, 0, 1, 1);
    other_bits.flags = OA_KINGDOMS_UNIT_ALIVE | occupy_ground;
    OA_CHECK(footprint_on_road(other_bits, hooks) == 1);
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 1), hooks) == 1);
    OA_CHECK(footprint_on_road(moving_unit(1, 0, 1, 1), hooks) == 0);
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 2, 1), hooks) == 0);
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 2), hooks) == 0);
    OA_CHECK(footprint_on_road(moving_unit(0, 2, 1, 1), hooks) == 1);

    const int calls_before = map.calls;
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 0, 1), hooks) == 1);
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 0), hooks) == 1);
    OA_CHECK(map.calls == calls_before);

    OA_CHECK(footprint_on_road(moving_unit(5, 0, 1, 1), hooks) == 0);
    OA_CHECK(footprint_on_road(moving_unit(-1, 0, 1, 1), hooks) == 0);

    MapPlot one{};
    OnePlot held;
    one.marks = static_cast<uint16_t>(plot_mark_road | 0x0001u);
    held.plot = &one;
    PlotAtHooks one_hook;
    one_hook.context = &held;
    one_hook.plot_at = one_plot_at;
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 1), one_hook) == 1);
    one.marks = 0x0080u;
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 1), one_hook) == 0);

    PlotAtHooks missing;
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 1, 1), missing) == 0);
    OA_CHECK(footprint_on_road(moving_unit(0, 0, 0, 0), missing) == 1);
}

} // namespace

int main() {
    check_feature_words();
    check_path_costs();
    check_rectangles();
    check_snap();
    check_roads();
    OA_CHECK(map_cell_not_implemented().empty());
    return oa::test::check_exit_status();
}
