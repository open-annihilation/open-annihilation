// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Footprint changes on the first, middle and last class grids.

#include "oa/kingdoms/sim/movement/class_motion.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/class_passability_test.txt"};

enum ClassPassabilityBuffer : int8_t { class_passability_game, class_passability_plots, class_passability_features, class_passability_first, class_passability_middle, class_passability_last };

struct ClassPassabilityCase {
    uint32_t cell{};
    uint32_t footprint{};
    uint32_t game_width{};
    uint32_t game_height{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_features{};
    uint32_t game_count{};
    uint8_t game_sea{};
    uint32_t plots_h1{};
    uint32_t plots_h2{};
    uint16_t plots_block{};
    uint16_t plots_object{};
    uint32_t features_flags{};
    oa::test::Ref world{};
    int32_t base_z{};
    int32_t base_x{};
    uint32_t first_name{};
    uint32_t first_foot{};
    uint32_t first_depth{};
    uint32_t first_bad{};
    uint32_t first_slopes{};
    uint32_t first_width{};
    uint32_t first_height{};
    oa::test::Ref first_grid{};
    uint32_t middle_name{};
    uint32_t middle_foot{};
    uint32_t middle_depth{};
    uint32_t middle_bad{};
    uint32_t middle_slopes{};
    uint32_t middle_width{};
    uint32_t middle_height{};
    oa::test::Ref middle_grid{};
    uint32_t last_name{};
    uint32_t last_foot{};
    uint32_t last_depth{};
    uint32_t last_bad{};
    uint32_t last_slopes{};
    uint32_t last_width{};
    uint32_t last_height{};
    oa::test::Ref last_grid{};
    bool base_z_written{};
    int32_t base_z_after{};
    bool base_x_written{};
    int32_t base_x_after{};
    bool first_name_written{};
    uint32_t first_name_after{};
    bool first_foot_written{};
    uint32_t first_foot_after{};
    bool first_depth_written{};
    uint32_t first_depth_after{};
    bool first_bad_written{};
    uint32_t first_bad_after{};
    bool first_slopes_written{};
    uint32_t first_slopes_after{};
    bool first_width_written{};
    uint32_t first_width_after{};
    bool first_height_written{};
    uint32_t first_height_after{};
    bool middle_name_written{};
    uint32_t middle_name_after{};
    bool middle_foot_written{};
    uint32_t middle_foot_after{};
    bool middle_depth_written{};
    uint32_t middle_depth_after{};
    bool middle_bad_written{};
    uint32_t middle_bad_after{};
    bool middle_slopes_written{};
    uint32_t middle_slopes_after{};
    bool middle_width_written{};
    uint32_t middle_width_after{};
    bool middle_height_written{};
    uint32_t middle_height_after{};
    bool last_name_written{};
    uint32_t last_name_after{};
    bool last_foot_written{};
    uint32_t last_foot_after{};
    bool last_depth_written{};
    uint32_t last_depth_after{};
    bool last_bad_written{};
    uint32_t last_bad_after{};
    bool last_slopes_written{};
    uint32_t last_slopes_after{};
    bool last_width_written{};
    uint32_t last_width_after{};
    bool last_height_written{};
    uint32_t last_height_after{};
    /// Index into class_passability_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& class_passability_cases = reference_file.cases<ClassPassabilityCase, 12>("class_passability");
inline const auto& class_passability_changes = reference_file.changes<651>("class_passability");

// clang-format on

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::movement::ClassPassability;
using oa::kingdoms::sim::movement::sim_alloc_class_grid;
using oa::kingdoms::sim::movement::sim_stamp_class_grids;
using oa::kingdoms::sim::movement::sim_stamp_unit_on_class_grids;

using Grid = std::array<uint32_t, 32>;

void set_height(MapPlot& plot, uint32_t packed) {
    plot.height = static_cast<uint8_t>(packed);
    plot.high_height = static_cast<uint8_t>(packed >> 8);
    plot.low_height = static_cast<uint8_t>(packed >> 16);
    plot.metal = static_cast<uint8_t>(packed >> 24);
}

void check(const ClassPassabilityCase& c, bool from_unit) {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = static_cast<int32_t>(c.game_width);
    game->map_tiles_y = static_cast<int32_t>(c.game_height);
    game->sea_level = c.game_sea;
    game->feature_def_count = static_cast<int32_t>(c.game_count);
    std::array<MapPlot, 16 * 16> plots{};
    set_height(plots[4 * 16 + 4], c.plots_h1);
    set_height(plots[5 * 16 + 8], c.plots_h2);
    plots[3 * 16 + 6].marks = c.plots_block;
    plots[6 * 16 + 5].feature = c.plots_object;
    std::array<KingdomsFeature, 2> features{};
    features[1].flags = c.features_flags;
    ClassPassability samples{};
    samples.world.game = game.get();
    samples.world.plots = plots.data();
    samples.world.features = features.data();
    samples.window.origin_x = c.base_x;
    samples.window.origin_z = c.base_z;
    std::array<MovementClass, 32> classes{};
    std::array<Grid, 3> words{};
    for (auto& grid : words) {
        grid.fill(0xaaaaaaaau);
    }
    const auto open = [&](std::size_t slot,
                          Grid& grid,
                          uint32_t name,
                          uint32_t foot,
                          uint32_t depth,
                          uint32_t bad,
                          uint32_t slopes,
                          uint32_t width,
                          uint32_t height) {
        auto& m = classes[slot];
        m.name = name;
        m.footprint_x = static_cast<int16_t>(foot);
        m.footprint_z = static_cast<int16_t>(foot >> 16);
        m.max_water_depth = static_cast<int16_t>(depth);
        m.min_water_depth = static_cast<int16_t>(depth >> 16);
        m.bad_max_water_depth = static_cast<int16_t>(bad);
        m.bad_min_water_depth = static_cast<int16_t>(bad >> 16);
        m.max_slope = static_cast<uint8_t>(slopes);
        m.bad_slope = static_cast<uint8_t>(slopes >> 8);
        m.max_water_slope = static_cast<uint8_t>(slopes >> 16);
        m.bad_water_slope = static_cast<uint8_t>(slopes >> 24);
        if (width != 0 && height != 0) {
            samples.grids[slot].cells = grid;
        }
        sim_alloc_class_grid(
            m, static_cast<int32_t>(width), static_cast<int32_t>(height), samples.grids[slot]
        );
    };
    open(
        0,
        words[0],
        c.first_name,
        c.first_foot,
        c.first_depth,
        c.first_bad,
        c.first_slopes,
        c.first_width,
        c.first_height
    );
    open(
        13,
        words[1],
        c.middle_name,
        c.middle_foot,
        c.middle_depth,
        c.middle_bad,
        c.middle_slopes,
        c.middle_width,
        c.middle_height
    );
    open(
        31,
        words[2],
        c.last_name,
        c.last_foot,
        c.last_depth,
        c.last_bad,
        c.last_slopes,
        c.last_width,
        c.last_height
    );

    auto expected = words;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = class_passability_changes[c.first_change + i];
        OA_CHECK(
            change.buffer >= class_passability_first && change.buffer <= class_passability_last
        );
        auto& grid = expected[static_cast<std::size_t>(change.buffer - class_passability_first)];
        auto data = std::as_writable_bytes(std::span{grid});
        OA_CHECK(change.offset < data.size());
        data[change.offset] = static_cast<std::byte>(change.value);
    }
    if (from_unit) {
        KingdomsUnit unit{};
        unit.cell[0] = static_cast<int16_t>(c.cell);
        unit.cell[1] = static_cast<int16_t>(c.cell >> 16);
        unit.footprint_x = static_cast<int16_t>(c.footprint);
        unit.footprint_z = static_cast<int16_t>(c.footprint >> 16);
        sim_stamp_unit_on_class_grids(classes, unit, nullptr, *game, {&unit, &unit}, samples);
    } else {
        sim_stamp_class_grids(classes, c.cell, c.footprint, samples);
    }
    OA_CHECK(samples.window.origin_x == (c.base_x_written ? c.base_x_after : c.base_x));
    OA_CHECK(samples.window.origin_z == (c.base_z_written ? c.base_z_after : c.base_z));
    OA_CHECK(words == expected);
}

} // namespace

int main() {
    for (const auto& c : class_passability_cases) {
        check(c, false);
        check(c, true);
    }
    return oa::test::check_exit_status();
}
