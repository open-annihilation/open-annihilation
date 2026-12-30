// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature words, packed path costs, structure placement and road footprints, against hand-built
// match state.

#include "oa/kingdoms/sim/map.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <string_view>
#include <vector>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::CellHeightHooks;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::map::PlotAtHooks;
using oa::kingdoms::sim::map::feature_continuation;
using oa::kingdoms::sim::map::feature_index;
using oa::kingdoms::sim::map::feature_index_limit;
using oa::kingdoms::sim::map::feature_none;
using oa::kingdoms::sim::map::map_footprint_cells_marked;
using oa::kingdoms::sim::map::map_snap_immobile_to_cell;
using oa::kingdoms::sim::map::map_store_packed_3bit;
using oa::kingdoms::sim::map::occupy_ground;
using oa::kingdoms::sim::map::occupy_mask;
using oa::kingdoms::sim::map::plot_mark_road;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/map/tests/cases/cells_test.txt"
};

enum SnapBuffer : int8_t { snap_defn, snap_pos };

struct SnapCase {
    const char* name{};
    oa::test::Ref defn_arg{};
    oa::test::Ref pos_arg{};
    int16_t defn_width{};
    int16_t defn_depth{};
    uint8_t defn_motion{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    /// Index into snap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into snap_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SnapCalled : uint8_t { snap_calls_height };

inline const auto& snap_cases = reference_file.cases<SnapCase, 16>("snap");
inline const auto& snap_changes = reference_file.changes<70>("snap");
inline const auto& snap_calls = reference_file.calls<SnapCalled, 2, 12>("snap");

struct HeightCall {
    const KingdomsUnitDef* definition{};
    uint32_t cell{};
    uint32_t count{};
    uint8_t height{};
};

uint8_t read_height(void* context, const KingdomsUnitDef* definition, uint32_t cell) {
    auto& call = *static_cast<HeightCall*>(context);
    call.definition = definition;
    call.cell = cell;
    ++call.count;
    return call.height;
}

void check_structure_positions() {
    for (const auto& item : snap_cases) {
        KingdomsUnitDef def{};
        def.footprint_x = item.defn_width;
        def.footprint_z = item.defn_depth;
        def.bmcode = item.defn_motion;
        int32_t position[] = {item.pos_x, item.pos_y, item.pos_z};
        int32_t expected[] = {item.pos_x, item.pos_y, item.pos_z};
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const auto& change = snap_changes[item.first_change + i];
            OA_CHECK(change.buffer == snap_pos && change.offset < sizeof expected);
            if (change.offset < sizeof expected)
                reinterpret_cast<uint8_t*>(expected)[change.offset] = change.value;
        }
        HeightCall call{};
        if (item.call_count != 0)
            call.height = static_cast<uint8_t>(snap_calls[item.first_call].result.offset);
        const CellHeightHooks hooks{&call, read_height};
        map_snap_immobile_to_cell(def, position[0], position[1], position[2], hooks);
        OA_CHECK(std::memcmp(position, expected, sizeof expected) == 0);
        OA_CHECK(call.count == item.call_count);
        if (item.call_count != 0) {
            const auto& recorded = snap_calls[item.first_call];
            OA_CHECK(recorded.called == snap_calls_height && recorded.argument_count == 2);
            OA_CHECK(
                recorded.arguments[0].buffer == snap_defn && recorded.arguments[0].offset == 0
            );
            OA_CHECK(call.definition == &def);
            OA_CHECK(
                recorded.arguments[1].buffer == -1 && call.cell == recorded.arguments[1].offset
            );
        } else {
            map_snap_immobile_to_cell(def, position[0], position[1], position[2], {});
            OA_CHECK(std::memcmp(position, expected, sizeof expected) == 0);
        }
    }
}

void set_columns(MovementClass& move_class, int32_t columns) {
    std::memcpy(move_class.kept, &columns, sizeof columns);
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

    map_store_packed_3bit(move_class, cells.data(), 0, 0, 5);
    OA_CHECK(cells[0] == 5u);

    cells[0] = 0x8u;
    map_store_packed_3bit(move_class, cells.data(), 0, 0, 5);
    OA_CHECK(cells[0] == 0x0du);

    cells.assign(8, 0);
    map_store_packed_3bit(move_class, cells.data(), 0, 7, 3);
    OA_CHECK(cells[0] == 0x30000000u);
    OA_CHECK(cells[1] == 0u);

    cells.assign(8, 0);
    map_store_packed_3bit(move_class, cells.data(), 1, 8, 1);
    OA_CHECK(cells[5] == 1u);
    OA_CHECK(cells[4] == 0u);

    cells.assign(8, 0);
    map_store_packed_3bit(move_class, cells.data(), 0, 0, 0x1fu);
    OA_CHECK(cells[0] == 0x1fu);

    cells.assign(8, 0xffffffffu);
    map_store_packed_3bit(move_class, cells.data(), 2, 3, 0);
    OA_CHECK(cells[2] == 0xffff8fffu);
    OA_CHECK(cells[1] == 0xffffffffu);
    OA_CHECK(cells[3] == 0xffffffffu);

    std::vector<uint32_t> padded(8, 0);
    uint32_t* const grid = padded.data() + 4;
    map_store_packed_3bit(move_class, grid, 0, -1, 1);
    OA_CHECK(padded[0] == 0x10000000u);
    OA_CHECK(padded[4] == 0u);
}

struct PlotGrid {
    int32_t tiles_x = 0;
    int32_t tiles_y = 0;
    std::vector<MapPlot> plots;

    PlotGrid(int32_t width, int32_t height)
        : tiles_x(width), tiles_y(height), plots(static_cast<std::size_t>(width * height)) {}
};

const MapPlot* grid_plot(void* context, int32_t x, int32_t z) {
    auto* map = static_cast<PlotGrid*>(context);
    if (x < 0 || z < 0 || x >= map->tiles_x || z >= map->tiles_y) {
        return nullptr;
    }
    return &map->plots[static_cast<std::size_t>(z * map->tiles_x + x)];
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
    OA_CHECK(map_footprint_cells_marked(stopped, hooks) == 0);

    KingdomsUnit airborne = moving_unit(0, 0, 1, 1);
    airborne.flags = 2;
    OA_CHECK(map_footprint_cells_marked(airborne, hooks) == 0);

    KingdomsUnit other_bits = moving_unit(0, 0, 1, 1);
    other_bits.flags = OA_KINGDOMS_UNIT_ALIVE | occupy_ground;
    OA_CHECK(map_footprint_cells_marked(other_bits, hooks) == 1);
    KingdomsUnit literal_ground = moving_unit(0, 0, 1, 1);
    literal_ground.flags = 1;
    OA_CHECK(map_footprint_cells_marked(literal_ground, hooks) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 1), hooks) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(1, 0, 1, 1), hooks) == 0);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 2, 1), hooks) == 0);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 2), hooks) == 0);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 2, 1, 1), hooks) == 1);

    const int calls_before = map.calls;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 0, 1), hooks) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 0), hooks) == 1);
    OA_CHECK(map.calls == calls_before);

    OA_CHECK(map_footprint_cells_marked(moving_unit(5, 0, 1, 1), hooks) == 0);
    OA_CHECK(map_footprint_cells_marked(moving_unit(-1, 0, 1, 1), hooks) == 0);

    MapPlot one{};
    OnePlot held;
    one.marks = static_cast<uint16_t>(plot_mark_road | 0x0001u);
    held.plot = &one;
    PlotAtHooks one_hook;
    one_hook.context = &held;
    one_hook.plot_at = one_plot_at;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 1), one_hook) == 1);
    one.marks = 0x8000u;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 1), one_hook) == 1);
    one.marks = 0x0080u;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 1), one_hook) == 0);
    OA_CHECK(plot_mark_road == 0x8000);
    OA_CHECK(occupy_ground == 1u);
    OA_CHECK(occupy_mask == 3u);

    PlotAtHooks missing;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 0, 1), missing) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 0), missing) == 1);

    KingdomsUnit flags_three = moving_unit(0, 0, 1, 1);
    flags_three.flags = 3;
    OA_CHECK(map_footprint_cells_marked(flags_three, hooks) == 0);
    KingdomsUnit flags_five = moving_unit(0, 0, 1, 1);
    flags_five.flags = 5;
    OA_CHECK(map_footprint_cells_marked(flags_five, hooks) == 1);

    PlotGrid marked(2, 2);
    for (MapPlot& plot : marked.plots) {
        plot.marks = 0x4000;
    }
    PlotAtHooks marked_hooks;
    marked_hooks.context = &marked;
    marked_hooks.plot_at = grid_plot;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 1), marked_hooks) == 0);

    PlotGrid narrow(3, 2);
    OA_CHECK(narrow.tiles_x != narrow.tiles_y);
    narrow.plots[static_cast<std::size_t>(0 * narrow.tiles_x + 2)].marks = plot_mark_road;
    PlotAtHooks narrow_hooks;
    narrow_hooks.context = &narrow;
    narrow_hooks.plot_at = grid_plot;
    OA_CHECK(map_footprint_cells_marked(moving_unit(2, 0, 1, 1), narrow_hooks) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 2, 1, 1), narrow_hooks) == 0);

    PlotGrid almost(3, 2);
    for (MapPlot& plot : almost.plots) {
        plot.marks = plot_mark_road;
    }
    almost.plots[static_cast<std::size_t>(1 * almost.tiles_x + 0)].marks = 0;
    PlotAtHooks almost_hooks;
    almost_hooks.context = &almost;
    almost_hooks.plot_at = grid_plot;
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 2, 1), almost_hooks) == 1);
    OA_CHECK(map_footprint_cells_marked(moving_unit(0, 0, 1, 2), almost_hooks) == 0);
}

void call_plot_unset() {
    const int32_t on_road = map_footprint_cells_marked(moving_unit(0, 0, 1, 1), {});
    static_cast<void>(on_road);
}

void call_snap_unset() {
    KingdomsUnitDef def{};
    def.footprint_x = 1;
    def.footprint_z = 1;
    int32_t pos_x = 0x180000;
    int32_t pos_y = 0x222;
    int32_t pos_z = 0x280000;
    map_snap_immobile_to_cell(def, pos_x, pos_y, pos_z, {});
}

void check_ends() {
    oa::test::expect_not_implemented("plot_at", call_plot_unset);
    oa::test::expect_not_implemented("footprint_height", call_snap_unset);
}

} // namespace

int main() {
    check_feature_words();
    check_path_costs();
    check_roads();
    check_structure_positions();
    check_ends();
    return oa::test::check_exit_status();
}
