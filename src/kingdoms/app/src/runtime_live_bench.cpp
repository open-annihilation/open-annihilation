// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bench that plays a battle in the game's own window (--bench with a view
// that names a map): the skirmish it starts, its camera, and the frames it
// measures between the same two moments of the same battle on every run.
#include "match_setup.hpp"
#include "runtime_calls.hpp"

#include "oa/app/shell/battle_bench.hpp"
#include "oa/app/shell/frame_pacing.hpp"
#include "oa/app/shell/offscreen_window.hpp"
#include "oa/formats/png.hpp"
#include "oa/platform/files.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::app {

/// A bench's battle under way.
struct LiveBench {
    oa::app::BattleBench bench{};
    oa::app::BattleBenchSpan span{};
    bool staged{};                           ///< the armies are on the map
    bool measuring{};                        ///< the warm-up is over
    bool saving{};                           ///< the frame under way is the one the bench saves
    uint32_t first_tick{};                   ///< the match tick the span began at
    uint32_t seen_tick{};                    ///< the last tick a frame showed
    uint64_t seen_tick_ns{};                 ///< when it first did
    uint64_t started_ns{};                   ///< when the warm-up, and then the span, began
    uint64_t previous_ns{};                  ///< when the last frame ended
    uint32_t second{};                       ///< whole seconds of the span told
    std::size_t second_first{};              ///< the first frame of the second under way
    std::vector<int16_t> health{};           ///< each slot's health at the last frame; 0 for none
    std::array<uint64_t, 2> shots_before{};  ///< each side's shots as the span began
    std::array<uint16_t, 2> losses_before{}; ///< each side's losses as the span began
    oa::ui::frontend_renderer::Surface saved{}; ///< the frame the bench saves
};

namespace runtime_calls {
namespace {

namespace room = ui::screens_skirmish;
namespace pacing = oa::app::frame_pacing;
using oa::ui::engine_settings::Renderer;

constexpr double ns_per_ms = 1.0e6;
constexpr double ns_per_second = 1.0e9;
constexpr int32_t map_unit = 1 << 16;
/// Units each side may have past its army: its monarch and what it builds.
constexpr int32_t spare_units = 50;

/// Returns a side's index by its name, or a fallback where the game names none so.
uint8_t side_named(const KingdomsGame& game, std::string_view name, uint8_t fallback) {
    for (int32_t side = 0; side < game.side_count; ++side) {
        const auto& entry = game.sides[side];
        if (std::string_view(entry.name, strnlen(entry.name, sizeof entry.name)) == name)
            return static_cast<uint8_t>(side);
    }
    return fallback;
}

/// Seats the bench's two players on its map: the local player and a computer
/// one, each with room for its army and everything in sight.
std::shared_ptr<room::Battle> bench_room(Runtime& runtime, const oa::app::BattleBench& bench) {
    auto seated = std::make_shared<room::Battle>();
    seated->map = bench.map;
    seated->seed = runtime.seed.value_or(1);
    seated->rules = runtime.skirmish_rules;
    auto& rules = seated->rules;
    rules.unit_modulus = static_cast<int32_t>(bench.units_per_side) + spare_units;
    rules.favorite_units = rules.unit_modulus;
    rules.los_on = 0;
    rules.mapping_on = 0;
    rules.monarch_death = 0;
    rules.random_start_locations = 0;
    rules.disable_map_script = 1;
    const auto game = std::make_unique<KingdomsGame>();
    const auto table = std::make_unique<data::defs_sides::SideTable>();
    if (read_table(*runtime.store, "gamedata/sidedata.tdf", *table, data::defs_sides::load_text))
        data::defs_sides::store(game.get(), table.get());
    std::array<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info{};
    constexpr std::array<std::string_view, 2> names{"North", "South"};
    for (std::size_t index = 0; index < names.size(); ++index) {
        auto& player = game->players[index];
        player.occupied = 1;
        player.index = static_cast<uint8_t>(index);
        player.status =
            index == 0 ? sim::core::tick::seat_mode_local : sim::core::tick::seat_mode_remote;
        player.player_info = static_cast<oa_ref32>(index + 1);
        names[index].copy(player.name, sizeof player.name - 1);
        info[index].side =
            index == 0 ? side_named(*game, "Taros", 1) : side_named(*game, "Aramon", 0);
        info[index].colour = static_cast<uint8_t>(index);
        sim::core::phases::info_alliance_mark(info[index]).mark = static_cast<uint8_t>(index);
    }
    room::seat_players(*seated, *game, info);
    return seated;
}

/// Adds the health each side lost since the last frame, and returns the units
/// each has left.
std::array<int32_t, 2> follow_health(LiveBench& live, const match_calls::Setup& state) {
    std::array<int32_t, 2> units{};
    live.health.resize(state.slots.size());
    for (std::size_t slot = 0; slot < state.slots.size(); ++slot) {
        const auto& unit = state.slots[slot];
        const bool alive = (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 && unit.health > 0;
        const auto health = static_cast<int16_t>(alive ? unit.health : 0);
        const int16_t before = std::exchange(live.health[slot], health);
        if (unit.seat_byte >= units.size())
            continue;
        units[unit.seat_byte] += alive;
        if (health < before)
            live.span.damage[unit.seat_byte] += static_cast<uint64_t>(before - health);
    }
    return units;
}

/// Tells the window, the card and the driver the span was measured with.
void tell_device(const Runtime& runtime) {
    const auto size = runtime.window->size();
    const auto card = runtime.window->render_adapter();
    oa::app::frame_pacing::FrameStatsDisplay display{};
    runtime.window->read_display(display);
    std::cout << "bench: DEVICE output " << runtime.frame->width() << 'x' << runtime.frame->height()
              << " pixels " << size.width << 'x' << size.height
              << " vsync 0 max_fps 0 driver=" << (card.driver.empty() ? "-" : card.driver)
              << " adapter=" << (card.adapter.empty() ? "-" : card.adapter) << '\n';
}

/// Writes the frame the bench saved as a PNG.
void save_frame(const LiveBench& live) {
    const auto& frame = live.saved;
    std::vector<uint8_t> png;
    const oa::formats::png::Header header{
        frame.width, frame.height, 8, oa::formats::png::ColorType::rgb, {}
    };
    const bool encoded =
        frame.width != 0 && frame.height != 0 &&
        oa::formats::png::write(oa::formats::png::Image{header, {}, frame.rgb}, &png);
    std::ofstream file(live.bench.shot, std::ios::binary | std::ios::trunc);
    if (encoded && file)
        file.write(reinterpret_cast<const char*>(png.data()), std::streamsize(png.size()));
    std::cout << "bench: SHOT_FILE label=" << live.bench.label << ' ';
    if (encoded && file)
        std::cout << frame.width << 'x' << frame.height << ' '
                  << oa::platform::path_to_utf8(live.bench.shot) << '\n';
    else
        std::cout << "none: no frame was saved\n";
}

/// Ends the run: the lines say whether the bench finished.
void end_bench(Runtime& runtime, std::string_view failed) {
    const auto& live = *runtime.live_bench;
    if (failed.empty())
        std::cout << "bench: DONE label=" << live.bench.label << '\n';
    else
        std::cout << "bench: FAILED label=" << live.bench.label << ' ' << failed << '\n';
    std::cout << std::flush;
    live.bench.reset(false);
    runtime.cinema.quit = true;
}

/// Tells one whole second of the span.
void tell_second(LiveBench& live, uint32_t tick, const std::array<int32_t, 2>& units) {
    const auto& frames = live.span.frames;
    const std::size_t count = frames.size() - live.second_first;
    oa::app::BenchFrameTimes total{};
    for (std::size_t index = live.second_first; index < frames.size(); ++index) {
        total.frame += frames[index].frame;
        total.sim += frames[index].sim;
        total.draw += frames[index].draw;
    }
    const auto mean = [&](double sum) {
        return count == 0 ? 0.0 : std::round(sum * 10 / static_cast<double>(count)) / 10;
    };
    std::cout << "bench: SEC " << live.second << " frames " << count << " frame "
              << mean(total.frame) << " sim " << mean(total.sim) << " draw " << mean(total.draw)
              << " units " << units[0] << '+' << units[1] << " tick " << tick << '\n'
              << std::flush;
    ++live.second;
    live.second_first = frames.size();
}

} // namespace

std::string start_live_bench(Runtime& runtime) {
    auto live = std::make_shared<LiveBench>();
    live->bench = *runtime.ground.choice->bench;
    const auto& bench = live->bench;
    runtime.live_bench = live;
    if (auto problem = start_room_battle(runtime, bench_room(runtime, bench)); !problem.empty())
        return problem;
    auto& state = *runtime.battle->state;
    if (auto problem = match_calls::stage_played_battle(state, bench.units_per_side);
        !problem.empty())
        return problem;
    live->staged = true;
    live->span.label = bench.label;
    live->span.offscreen = oa::app::windows_offscreen();
    live->started_ns = pacing::steady_now_ns();
    std::cout << "bench: INITIAL label=" << bench.label << " map " << bench.map << " staged "
              << 2 * bench.units_per_side << " seed " << runtime.seed.value_or(1) << '\n'
              << "bench: WARMUP label=" << bench.label << " to tick " << bench.warmup_ticks << '\n'
              << std::flush;
    return {};
}

void aim_live_bench(Runtime& runtime) {
    if (!runtime.live_bench || !runtime.live_bench->staged || !runtime.battle->state->camera)
        return;
    auto& live = *runtime.live_bench;
    auto& state = *runtime.battle->state;
    const auto& bench = live.bench;
    double yaw = bench.yaw;
    if (live.measuring && bench.turn_ticks != 0) {
        constexpr double full_turn = 360;
        const uint64_t now = pacing::steady_now_ns();
        if (std::exchange(live.seen_tick, state.game.sim_tick) != state.game.sim_tick)
            live.seen_tick_ns = now;
        // The part of a tick gone since the match's last, so that a slow
        // machine turns through the same moments, only later.
        const double part = std::min(
            static_cast<double>(now - live.seen_tick_ns) * pacing::kTicksPerSecond / ns_per_second,
            0.999
        );
        const double at = static_cast<double>(state.game.sim_tick - live.first_tick) + part;
        yaw += std::fmod(at, bench.turn_ticks) * full_turn / bench.turn_ticks;
        yaw = std::remainder(yaw, full_turn);
    }
    auto& camera = *state.camera;
    std::ignore = camera.turn_for_check(
        static_cast<float>(yaw), static_cast<float>(bench.pitch), static_cast<float>(bench.zoom)
    );
    const int32_t x = state.game.map_pixels_x / 2;
    const int32_t z = state.game.map_pixels_y / 2;
    const auto height =
        sim::map::map_ground_height(state.game, state.env.plots, {x * map_unit, 0, z * map_unit});
    camera.centre_on(x * map_unit, (z - height / 2) * map_unit);
}

void note_live_bench(Runtime& runtime) {
    if (!runtime.live_bench || !runtime.live_bench->staged || runtime.cinema.quit)
        return;
    auto& live = *runtime.live_bench;
    const auto& bench = live.bench;
    if (live.saving) {
        runtime.window->stop_copying(&live.saved);
        save_frame(live);
        end_bench(runtime, {});
        return;
    }
    if (!runtime.battle || !runtime.battle->state || !runtime.showing_battle) {
        end_bench(runtime, "the battle ended before the span did");
        return;
    }
    auto& state = *runtime.battle->state;
    const uint64_t now = pacing::steady_now_ns();
    const uint32_t tick = state.game.sim_tick;
    const double seconds = static_cast<double>(now - live.started_ns) / ns_per_second;
    const auto units = follow_health(live, state);
    auto& span = live.span;
    if (!live.measuring) {
        if (tick >= bench.warmup_ticks) {
            live.measuring = true;
            live.first_tick = live.seen_tick = tick;
            live.started_ns = live.previous_ns = live.seen_tick_ns = now;
            span.damage = {};
            for (std::size_t side = 0; side < units.size(); ++side) {
                live.shots_before[side] = state.shots_fired[side];
                live.losses_before[side] = state.game.players[side].losses;
            }
            bench.reset(true);
            tell_device(runtime);
            std::cout << "bench: MEASURING label=" << bench.label << " tick=" << tick << " units "
                      << units[0] << '+' << units[1] << '\n'
                      << std::flush;
        } else if (seconds > bench.measure_seconds) {
            end_bench(runtime, "the warm-up took longer than measure_seconds");
        }
        return;
    }
    const auto& stats = runtime.frame_stats;
    const auto ms = [](uint64_t ns) { return static_cast<double>(ns) / ns_per_ms; };
    const double frame = ms(now - std::exchange(live.previous_ns, now));
    span.frames.push_back({
        .frame = frame,
        .work = std::max(0.0, frame - ms(runtime.window->present_wait_ns())),
        .sim = ms(stats.frame_ticks_ns),
        .draw = ms(stats.drew_ns),
        .present = ms(stats.presented_ns),
    });
    const bool turned = runtime.battle->drawn == Renderer::full_3d && runtime.ground.turned.drawn;
    const bool turned_wanted = bench.pitch != 0 || bench.yaw != 0 || bench.turn_ticks != 0;
    span.turned += turned;
    span.fallback +=
        runtime.battle->drawn != runtime.ground.choice->renderer.value_or(Renderer::full_3d) ||
        turned != turned_wanted;
    if (!span.offscreen && !runtime.window->has_keyboard())
        ++span.away;
    if (seconds >= live.second + 1)
        tell_second(live, tick, units);
    if (tick - live.first_tick < bench.measure_ticks && seconds < bench.measure_seconds)
        return;
    span.seconds = seconds;
    span.ticks = tick - live.first_tick;
    span.end_tick = tick;
    span.units = units;
    span.drawn = state.game.hot_index;
    for (std::size_t side = 0; side < units.size(); ++side) {
        span.shots[side] = state.shots_fired[side] - live.shots_before[side];
        span.deaths[side] =
            static_cast<uint16_t>(state.game.players[side].losses - live.losses_before[side]);
    }
    std::cout << bench.span_lines(span) << std::flush;
    if (bench.shot.empty()) {
        end_bench(runtime, {});
        return;
    }
    live.saving = runtime.window->start_copying(&live.saved);
    if (!live.saving)
        end_bench(runtime, {});
}

} // namespace runtime_calls

} // namespace oa::kingdoms::app
