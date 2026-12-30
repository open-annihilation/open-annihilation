// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Ambient sound visibility, call order and timing.
#include "oa/kingdoms/sim/features/scan.hpp"

#include "oa/base/rand15.hpp"
#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::sim;
using namespace oa::kingdoms::sim::features;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/features/tests/cases/scan_test.txt"
};

enum ScanBuffer : int8_t {
    scan_game,
    scan_plots,
    scan_defs,
    scan_los,
    scan_grid,
    scan_settings,
    scan_host,
    scan_stream
};

struct ScanCase {
    const char* name{};
    uint32_t game_tick{};
    uint32_t game_mixer{};
    uint8_t game_seat{};
    int32_t game_x{};
    int32_t game_z{};
    int32_t game_extent_x{};
    int32_t game_extent_z{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    oa::test::Ref game_los{};
    oa::test::Ref game_grid{};
    uint32_t game_width{};
    uint32_t game_height{};
    oa::test::Ref game_defs{};
    oa::test::Ref game_plots{};
    uint16_t plots_cell0[3]{};
    uint16_t plots_cell1[3]{};
    uint16_t plots_cell2[3]{};
    uint16_t plots_cell3[3]{};
    uint16_t plots_cell4[3]{};
    uint16_t plots_cell5[3]{};
    uint16_t plots_cell6[3]{};
    uint16_t plots_cell7[3]{};
    uint16_t plots_cell8[3]{};
    uint16_t plots_cell9[3]{};
    uint16_t plots_cell10[3]{};
    uint16_t plots_cell11[3]{};
    uint16_t plots_cell12[3]{};
    uint16_t plots_cell13[3]{};
    uint16_t plots_cell14[3]{};
    uint16_t plots_cell15[3]{};
    int32_t defs_sound{};
    int32_t defs_delay{};
    int32_t defs_spread{};
    int32_t defs_other{};
    int32_t defs_wait{};
    int32_t defs_variance{};
    uint8_t los_values[4]{};
    uint16_t grid_bits[4]{};
    uint8_t settings_on{};
    oa::test::Ref host_settings{};
    uint32_t stream_seed{};
    oa::test::Ref match{};
    oa::test::Ref host_ref{};
    /// Index into scan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into scan_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ScanCalled : uint8_t { scan_calls_voices, scan_calls_sound, scan_calls_stream };

using ScanCall = oa::test::Call<ScanCalled, 4>;

inline const auto& scan_cases = reference_file.cases<ScanCase, 27>("scan");
inline const auto& scan_changes = reference_file.changes<178>("scan");
inline const auto& scan_calls = reference_file.calls<ScanCalled, 4, 155>("scan");

/// Matches every audio call and each advance of the effects generator.
struct Audio {
    std::span<const ScanCall> pending;
    uint32_t seed{};
    uint32_t expected{};

    /// Checks the number of draws before each sound and after the last sound.
    void check_draws() {
        while (!pending.empty() && pending.front().called == scan_calls_stream) {
            const auto& call = pending.front();
            OA_CHECK(call.result.buffer == scan_stream && call.argument_count == 0);
            oa::base::rand15::rand15_step(&expected);
            pending = pending.subspan(1);
        }
        OA_CHECK(seed == expected);
    }

    /// Reads the next audio call in sequence.
    const ScanCall& take(ScanCalled operation, uint8_t count) {
        check_draws();
        if (pending.empty()) {
            OA_CHECK(false);
            static constexpr ScanCall missing{};
            return missing;
        }
        const auto& call = pending.front();
        OA_CHECK(call.called == operation);
        OA_CHECK(call.argument_count == count);
        pending = pending.subspan(1);
        return call;
    }

    /// Returns the mixer's remaining voices.
    static int32_t voices(void* ctx, oa_ref32 mixer) {
        const auto& call = static_cast<Audio*>(ctx)->take(scan_calls_voices, 1);
        OA_CHECK(call.arguments[0].offset == mixer);
        return static_cast<int32_t>(call.result.offset);
    }

    /// Checks the sound selection and playback parameters.
    static void play(void* ctx, int32_t category, const char* name, int32_t mode, int32_t volume) {
        const auto& call = static_cast<Audio*>(ctx)->take(scan_calls_sound, 4);
        OA_CHECK(call.arguments[0].offset == category);
        OA_CHECK(call.arguments[1].offset == 0 && name == nullptr);
        OA_CHECK(call.arguments[2].offset == mode);
        OA_CHECK(call.arguments[3].offset == volume);
    }
};

/// Restores every byte in the 4 by 4 terrain used by the scan.
std::array<map::MapPlot, 16> make_plots(const ScanCase& row) {
    const std::array cells{
        row.plots_cell0,
        row.plots_cell1,
        row.plots_cell2,
        row.plots_cell3,
        row.plots_cell4,
        row.plots_cell5,
        row.plots_cell6,
        row.plots_cell7,
        row.plots_cell8,
        row.plots_cell9,
        row.plots_cell10,
        row.plots_cell11,
        row.plots_cell12,
        row.plots_cell13,
        row.plots_cell14,
        row.plots_cell15
    };
    std::array<map::MapPlot, 16> plots{};
    for (std::size_t i = 0; i < plots.size(); ++i) {
        plots[i].feature = cells[i][0];
        plots[i].back_z = static_cast<uint8_t>(cells[i][1]);
        plots[i].back_x = static_cast<uint8_t>(cells[i][1] >> 8);
        plots[i].marks = cells[i][2];
    }
    return plots;
}

/// Checks all changed bytes and that the rest of the match is untouched.
void run(const ScanCase& row) {
    auto game = std::make_unique<KingdomsGame>();
    game->sim_tick = row.game_tick;
    game->mission_object = row.game_mixer;
    game->periodic_seat = row.game_seat;
    game->view_x = row.game_x;
    game->view_y = row.game_z;
    game->map_x = std::bit_cast<float>(row.game_extent_x);
    game->map_y = std::bit_cast<float>(row.game_extent_z);
    game->map_tiles_x = static_cast<int32_t>(row.game_width);
    game->map_tiles_y = static_cast<int32_t>(row.game_height);
    game->players[row.game_seat].los_pitch = row.game_pitch;
    game->players[row.game_seat].los_rows = row.game_rows;
    game->players[row.game_seat].los_bytes = 1;
    game->sight_grid = 2;
    game->plot_memory = 3;
    game->feature_defs = 4;
    auto original = std::make_unique<KingdomsGame>(*game);
    std::array<KingdomsFeature, 2> definitions{};
    definitions[0].sound_class = row.defs_sound;
    definitions[0].sound_delay = row.defs_delay;
    definitions[0].sound_variance = row.defs_spread;
    definitions[1].sound_class = row.defs_other;
    definitions[1].sound_delay = row.defs_wait;
    definitions[1].sound_variance = row.defs_variance;
    auto plots = make_plots(row);
    auto expected = plots;
    auto plot_bytes = std::as_writable_bytes(std::span{expected});
    uint32_t final_seed = row.stream_seed;
    auto seed_bytes = std::as_writable_bytes(std::span{&final_seed, 1});
    constexpr uint32_t seed_start = 20;
    for (const auto& change : std::span{scan_changes}.subspan(row.first_change, row.change_count)) {
        if (change.buffer == scan_plots)
            plot_bytes[change.offset] = std::byte{change.value};
        else if (
            change.buffer == scan_stream && change.offset >= seed_start &&
            change.offset - seed_start < seed_bytes.size()
        )
            seed_bytes[change.offset - seed_start] = std::byte{change.value};
        else
            OA_CHECK(false);
    }
    Audio audio{
        std::span{scan_calls}.subspan(row.first_call, row.call_count),
        row.stream_seed,
        row.stream_seed
    };
    KingdomsMatchSettings settings{};
    settings.los_on = row.settings_on;
    FeatureScan scan{
        &settings, row.los_values, row.grid_bits, &audio.seed, &audio, Audio::voices, Audio::play
    };
    FeatureObjects objects{*game, plots, definitions};
    // The last column in the bottom row reaches the final plot and
    // visibility entries. The match must stop if either is missing.
    if (std::strcmp(row.name, "mixed") == 0) {
        oa::test::expect_abort([&] {
            scan.los_bytes = scan.los_bytes.first(3);
            net_scan_feature_cells(objects, scan);
        });
        oa::test::expect_abort([&] {
            objects.plots = objects.plots.first(15);
            net_scan_feature_cells(objects, scan);
        });
    }
    if (std::strcmp(row.name, "diagonal second") == 0) {
        oa::test::expect_abort([&] {
            scan.sight_grid = scan.sight_grid.first(3);
            net_scan_feature_cells(objects, scan);
        });
    }
    net_scan_feature_cells(objects, scan);
    audio.check_draws();
    OA_CHECK(audio.pending.empty());
    OA_CHECK(audio.seed == final_seed);
    OA_CHECK(std::memcmp(&expected, &plots, sizeof plots) == 0);
    OA_CHECK(std::memcmp(game.get(), original.get(), sizeof(KingdomsGame)) == 0);
}

/// A view that reaches past the map's last row hears the rows the map has.
void past_the_map() {
    auto game = std::make_unique<KingdomsGame>();
    game->map_tiles_x = 4;
    game->map_tiles_y = 4;
    constexpr int32_t whole = 4 * 16;
    game->map_x = std::bit_cast<float>(whole);
    game->players[0].los_pitch = 2;
    game->players[0].los_rows = 2;
    std::array<KingdomsFeature, 1> definitions{};
    definitions[0].sound_delay = 1;
    KingdomsMatchSettings settings{};
    settings.los_on = 1;
    const std::array<uint8_t, 4> seen{1, 1, 1, 1};
    const auto heard = [&](int32_t height) {
        game->map_y = std::bit_cast<float>(height);
        std::array<map::MapPlot, 16> plots{};
        for (auto& plot : plots)
            plot.marks = 1; // Due at once.
        int32_t count = 0;
        uint32_t seed = 1;
        FeatureScan scan{};
        scan.settings = &settings;
        scan.los_bytes = seen;
        scan.random_state = &seed;
        scan.context = &count;
        scan.voices = [](void*, oa_ref32) { return int32_t{100}; };
        scan.play = [](void* context, int32_t, const char*, int32_t, int32_t) {
            ++*static_cast<int32_t*>(context);
        };
        FeatureObjects objects{*game, plots, definitions};
        net_scan_feature_cells(objects, scan);
        return count;
    };
    constexpr int32_t last_rows = 3 * 4; // The scan leaves out the view's first row.
    OA_CHECK(heard(whole - 1) == last_rows);
    OA_CHECK(heard(3 * whole) == last_rows);
}

} // namespace

int main() {
    for (const auto& row : scan_cases)
        run(row);
    past_the_map();
    return oa::test::check_exit_status();
}
