// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Both passes of the movement grid and the blocked bit on each cost.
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
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/sim/movement/tests/cases/class_grid_test.txt"};

enum ClassGridBuffer : int8_t { class_grid_game, class_grid_plots, class_grid_features, class_grid_movement, class_grid_words, class_grid_scratch };

struct ClassGridCase {
    oa::test::Ref owner{};
    uint32_t game_width{};
    uint32_t game_height{};
    oa::test::Ref game_plots{};
    oa::test::Ref game_features{};
    uint32_t game_count{};
    uint8_t game_sea{};
    uint32_t plots_h1{};
    uint32_t plots_h2{};
    uint32_t plots_h3{};
    uint16_t plots_road{};
    uint16_t plots_object{};
    uint32_t plots_part{};
    uint16_t plots_anchor{};
    uint32_t plots_back{};
    uint16_t plots_road2{};
    uint16_t plots_marker{};
    uint32_t features_flags{};
    uint32_t features_extra{};
    uint32_t movement_foot{};
    uint32_t movement_depth{};
    uint32_t movement_bad{};
    uint32_t movement_slopes{};
    uint32_t movement_width{};
    uint32_t movement_height{};
    oa::test::Ref movement_grid{};
    oa::test::Ref world{};
    /// Index into class_grid_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into class_grid_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ClassGridCalled : uint8_t { class_grid_calls_reserve, class_grid_calls_release };

inline const auto& class_grid_cases = reference_file.cases<ClassGridCase, 10>("class_grid");
inline const auto& class_grid_changes = reference_file.changes<801>("class_grid");
inline const auto& class_grid_calls = reference_file.calls<ClassGridCalled, 1, 20>("class_grid");

// clang-format on

using oa::kingdoms::KingdomsFeature;
using oa::kingdoms::KingdomsGame;
using oa::kingdoms::data::defs_movement::MovementClass;
using oa::kingdoms::sim::map::MapPlot;
using oa::kingdoms::sim::movement::ClassGrid;
using oa::kingdoms::sim::movement::sim_alloc_class_grid;
using oa::kingdoms::sim::movement::sim_class_grid_line_size;
using oa::kingdoms::sim::movement::sim_class_grid_words;
using oa::kingdoms::sim::movement::sim_fill_class_grid;
using oa::kingdoms::sim::movement::sim_set_class_flag;

void heights(MapPlot& plot, uint32_t packed) {
    plot.height = static_cast<uint8_t>(packed);
    plot.high_height = static_cast<uint8_t>(packed >> 8);
    plot.low_height = static_cast<uint8_t>(packed >> 16);
    plot.metal = static_cast<uint8_t>(packed >> 24);
}

void continuation(MapPlot& plot, uint32_t packed) {
    plot.feature = static_cast<uint16_t>(packed);
    plot.back_z = static_cast<uint8_t>(packed >> 16);
    plot.back_x = static_cast<uint8_t>(packed >> 24);
}

void check_grid(const ClassGridCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = static_cast<int32_t>(c.game_width);
    game->map_tiles_y = static_cast<int32_t>(c.game_height);
    game->sea_level = c.game_sea;
    game->feature_def_count = static_cast<int32_t>(c.game_count);
    std::array<MapPlot, 12 * 12> plots{};
    heights(plots[4 * 12 + 4], c.plots_h1);
    heights(plots[5 * 12 + 8], c.plots_h2);
    heights(plots[3 * 12 + 5], c.plots_h3);
    plots[3 * 12 + 5].marks = c.plots_road;
    plots[6 * 12 + 5].feature = c.plots_object;
    continuation(plots[7 * 12 + 6], c.plots_part);
    plots[2 * 12 + 3].feature = c.plots_anchor;
    continuation(plots[2 * 12 + 4], c.plots_back);
    plots[5 * 12 + 8].marks = c.plots_road2;
    plots[2 * 12 + 8].feature = c.plots_marker;
    std::array<KingdomsFeature, 3> features{};
    features[1].flags = c.features_flags;
    features[2].flags = c.features_extra;
    MovementClass m{};
    m.footprint_x = static_cast<int16_t>(c.movement_foot);
    m.footprint_z = static_cast<int16_t>(c.movement_foot >> 16);
    m.max_water_depth = static_cast<int16_t>(c.movement_depth);
    m.min_water_depth = static_cast<int16_t>(c.movement_depth >> 16);
    m.bad_max_water_depth = static_cast<int16_t>(c.movement_bad);
    m.bad_min_water_depth = static_cast<int16_t>(c.movement_bad >> 16);
    m.max_slope = static_cast<uint8_t>(c.movement_slopes);
    m.bad_slope = static_cast<uint8_t>(c.movement_slopes >> 8);
    m.max_water_slope = static_cast<uint8_t>(c.movement_slopes >> 16);
    m.bad_water_slope = static_cast<uint8_t>(c.movement_slopes >> 24);
    std::array<uint32_t, 24> words{};
    std::array<uint8_t, 24> line{};
    words.fill(0xababababu);
    line.fill(0x55);
    auto expected = words;
    auto expected_line = line;
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = class_grid_changes[c.first_change + i];
        if (change.buffer == class_grid_scratch) {
            OA_CHECK(change.offset < expected_line.size());
            expected_line[change.offset] = change.value;
        } else {
            OA_CHECK(change.buffer == class_grid_words);
            auto bytes = std::as_writable_bytes(std::span{expected});
            OA_CHECK(change.offset < bytes.size());
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    const int32_t width = static_cast<int32_t>(c.movement_width);
    const int32_t height = static_cast<int32_t>(c.movement_height);
    ClassGrid grid{std::span{words}.first(sim_class_grid_words(width, height))};
    sim_alloc_class_grid(m, width, height, grid);
    const auto size = sim_class_grid_line_size(m);
    OA_CHECK(c.call_count == 2);
    const auto& reserve = class_grid_calls[c.first_call];
    const auto& release = class_grid_calls[c.first_call + 1];
    OA_CHECK(reserve.called == class_grid_calls_reserve);
    OA_CHECK(reserve.arguments[0].offset == static_cast<int64_t>(size));
    OA_CHECK(release.called == class_grid_calls_release);
    OA_CHECK(release.arguments[0].buffer == class_grid_scratch);
    sim_fill_class_grid(m, grid, *game, plots, features, std::span{line}.first(size));
    OA_CHECK(words == expected);
    OA_CHECK(line == expected_line);
}

void check_flag_byte() {
    std::array<uint32_t, 4> words{};
    words.fill(0x55555555u);
    ClassGrid grid{words};
    MovementClass m{};
    sim_alloc_class_grid(m, 2, 16, grid);
    sim_set_class_flag(m, grid, 1, 15, 257);
    OA_CHECK(words[3] == 0xd5555555u);
    sim_set_class_flag(m, grid, 1, 15, 256);
    OA_CHECK(words[3] == 0x55555555u);
}

} // namespace

int main() {
    for (const auto& c : class_grid_cases)
        check_grid(c);
    check_flag_byte();
    return oa::test::check_exit_status();
}
