// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Visible feature sounds and their countdowns.
#include "oa/kingdoms/sim/features/scan.hpp"

#include "oa/base/rand15.hpp"
#include "oa/kingdoms/sim/features.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"

#include <bit>
#include <cstddef>

namespace oa::kingdoms::sim::features {
namespace {

constexpr int32_t interval = 10;
constexpr int32_t cell_shift = 4;
constexpr uint16_t timer_mask = 0x07ff;
constexpr int32_t playback_mode = 1;
constexpr int32_t volume = 64;

/// Reads the view extent as a signed word before converting to cells.
int32_t last_cell(int32_t origin, float extent) {
    const auto end = static_cast<uint32_t>(origin) + std::bit_cast<uint32_t>(extent);
    return static_cast<int32_t>(end) >> cell_shift;
}

/// Checks visibility in the periodic seat's byte map or the common sight grid.
bool visible(const KingdomsGame& game, const FeatureScan& scan, int32_t x, int32_t z) {
    if (!scan.settings)
        not_implemented("feature sound settings");
    const auto& player = game.players[game.periodic_seat];
    if (scan.settings->los_on) {
        const auto index =
            player.los_pitch * static_cast<uint32_t>(z >> 1) + static_cast<uint32_t>(x >> 1);
        if (index >= scan.los_bytes.size())
            not_implemented("feature sound visibility");
        return scan.los_bytes[index] != 0;
    }
    // The column's whole world coordinate is signed and sixteen bits wide.
    const auto world = static_cast<int16_t>(static_cast<uint32_t>(x) << cell_shift);
    const auto diagonal = static_cast<uint32_t>(world >> (cell_shift + 1));
    if (diagonal >= player.los_pitch || diagonal >= player.los_rows)
        return false;
    const auto index = player.los_pitch * diagonal + diagonal;
    if (index >= scan.sight_grid.size())
        not_implemented("feature sound sight grid");
    const auto seat_bit = 1u << game.periodic_seat;
    return (scan.sight_grid[index] & seat_bit) != 0;
}

/// Draws a signed adjustment and rounds the delay down to whole scan intervals.
int32_t delay(const KingdomsFeature& definition, FeatureScan& scan) {
    if (!scan.random_state)
        not_implemented("feature sound random state");
    const auto spread = static_cast<uint32_t>(definition.sound_variance);
    const auto range = static_cast<int32_t>(spread * 2u);
    const int64_t draw = oa::base::rand15::rand15_step(scan.random_state);
    const auto offset = static_cast<uint32_t>((draw * range) / (oa::base::rand15::kRand15Max + 1));
    const auto ticks = offset + static_cast<uint32_t>(definition.sound_delay) - spread;
    const auto count = static_cast<int32_t>(ticks) / interval;
    return count > 0 ? count : 1;
}

} // namespace

void net_scan_feature_cells(FeatureObjects& objects, FeatureScan& scan) {
    const auto& game = objects.game;
    if (game.sim_tick % interval != 0)
        return;
    if (!scan.voices)
        not_implemented("feature sound available voices");
    int32_t remaining = scan.voices(scan.context, game.mission_object);
    if (!remaining)
        return;

    const auto left = game.view_x >> cell_shift;
    const auto right = last_cell(game.view_x, game.map_x);
    const auto top = game.view_y >> cell_shift;
    const auto bottom = last_cell(game.view_y, game.map_y);
    for (int32_t z = bottom; z > top; --z) {
        const auto* start = map::map_plot_cell(game, objects.plots, left, z);
        // A view larger than the map has rows off it, where nothing sounds.
        if (left >= right || !start)
            continue;
        auto index = static_cast<std::size_t>(start - objects.plots.data());
        for (int32_t x = left; x < right; ++x, ++index) {
            if (index >= objects.plots.size())
                not_implemented("feature sound cell");
            auto& plot = objects.plots[index];
            if (plot.feature >= map::feature_index_limit)
                continue;
            const auto& definition = objects.definitions[plot.feature];
            if (definition.sound_class < 0 || !visible(game, scan, x, z))
                continue;
            if (!scan.timers.empty() && index >= scan.timers.size())
                not_implemented("feature sound countdown");
            const auto held = scan.timers.empty() ? plot.marks : scan.timers[index];
            const auto keep = [&](int32_t count) {
                const auto word =
                    static_cast<uint16_t>((held & ~timer_mask) | (count & timer_mask));
                if (scan.timers.empty())
                    plot.marks = word;
                else
                    scan.timers[index] = word;
            };
            int32_t timer = held & timer_mask;
            if (timer > 0 && --timer == 0) {
                if (!scan.play)
                    not_implemented("audio_play_weighted_category_sound");
                scan.play(scan.context, definition.sound_class, nullptr, playback_mode, volume);
                if (--remaining == 0) {
                    keep(0);
                    return;
                }
            }
            if (!timer)
                timer = delay(definition, scan);
            keep(timer);
        }
    }
}

} // namespace oa::kingdoms::sim::features
