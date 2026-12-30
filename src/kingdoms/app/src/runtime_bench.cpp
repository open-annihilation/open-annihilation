// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The frame bench's two armies in a running skirmish.

#include "match_setup.hpp"

#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/present/scene/frame.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace oa::kingdoms::app::match_calls {
namespace {

constexpr int32_t pixel = 1 << 16;
constexpr int32_t files = 28;
constexpr int32_t ranks = 10;
constexpr int32_t spacing = 32;
constexpr int32_t gap = 128;
constexpr uint32_t fire_swirl = 1;
constexpr uint16_t face_south = 32768;

/// Places two lines of finished units and orders each to attack across the gap.
bool stage_armies(Setup& state, int32_t x, int32_t z, uint16_t mage) {
    const auto& game = state.game;
    const auto archer = mission_type(&state, "ARAARCH");
    const auto cannon = mission_type(&state, "ARACAN");
    const auto bow = mission_type(&state, "TARARCH");
    if (!archer || !cannon || !mage || !bow)
        return false;
    for (int32_t row = 0; row < ranks; ++row) {
        for (int32_t column = 0; column < files; ++column) {
            const auto place = [&](uint32_t seat, uint16_t type, int32_t direction) {
                const auto across = x + column * spacing - (files - 1) * spacing / 2;
                const auto down = z + direction * (gap / 2 + row * spacing);
                const sim::map::CellPoint point{across * pixel, 0, down * pixel};
                const auto height = sim::map::map_ground_height(game, state.env.plots, point);
                return units::sim_place_unit(
                    state.env, seat, type, point.x, height * pixel, point.z, 1, 1, 0, 0, 0
                );
            };
            auto* first = place(0, row == ranks - 1 ? mage : bow, -1);
            auto* second = place(1, row < ranks / 2 ? archer : cannon, 1);
            if (!first || !second)
                return false;
            first->heading = face_south;
            second->heading = 0;
            for (auto* unit : {first, second}) {
                auto* target = unit == first ? second : first;
                const auto script =
                    choose_match_script(&state, attack_mode, *unit, target, nullptr, 0);
                if (!script)
                    return false;
                issue_match_order(
                    &state, script, 0, *unit, target, nullptr, 0, 0, 0, 0, nullptr, nullptr
                );
            }
            if (first->type_index == mage) {
                // Open the battle with a volley of guided spells from the rear rank.
                first->mana_current = first->mana_max;
                sim::combat::sim_switch_weapon(*first, fire_swirl, state.shot_env);
                sim::combat::sim_set_weapon_target(state.shot_env, *first, *second, fire_swirl);
                auto& slot = first->weapons[fire_swirl];
                const auto* spell = sim::combat::weapon_from(state.shot_env.weapons, slot.weapon);
                if (!spell)
                    return false;
                sim::combat::net_send_projectile(
                    state.announcements, spell->behavior, *first, slot
                );
            }
        }
    }
    return true;
}

using Clock = std::chrono::steady_clock;

/// Returns elapsed nanoseconds for the bench timers.
uint64_t elapsed(Clock::time_point start, Clock::time_point end) {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(end - start).count()
    );
}

} // namespace

std::string run_bench(Setup& state, const oa::app::BattleBench& bench, std::ostream& out) {
    auto& game = state.game;
    if (!state.picture || !state.camera || !state.software || game.map_pixels_x < files * spacing ||
        game.map_pixels_y < ranks * spacing * 2 + gap)
        return "The bench needs a battlefield large enough for both armies.";
    const int32_t x = game.map_pixels_x / 2;
    const int32_t z = game.map_pixels_y / 2;
    const auto mage = mission_type(&state, "TARMAGE");
    if (!stage_armies(state, x, z, mage))
        return "Could not place and order both armies.";
    const auto height =
        sim::map::map_ground_height(game, state.env.plots, {x * pixel, 0, z * pixel});
    state.camera->centre_on(x * pixel, (z - height / 2) * pixel);
    out << "bench: INITIAL label=" << bench.label << " staged " << 2 * ranks * files << '\n';
    if (advance_match(state, bench.warmup_ticks, tick::ReplayOutput::desktop) != bench.warmup_ticks)
        return "The bench stopped during warm-up.";
    // Record the turned scene on every desktop walk, as for the final snapshot.
    const auto snapshot = state.snapshot_tick;
    state.snapshot_tick = state.sampled;
    uint64_t walk = 0, live = 0, total = 0;
    uint32_t processor = 0;
    const auto frames = bench.warmup_frames + bench.frames;
    std::vector<bool> drawn(state.slots.size());
    std::vector<bool> engaged(state.slots.size());
    std::vector<bool> fired(state.slots.size());
    for (uint32_t frame = 0; frame < frames; ++frame) {
        const bool measuring = frame >= bench.warmup_frames;
        if (frame == bench.warmup_frames)
            bench.reset(true);
        constexpr auto steps = FixedView::ticks_a_picture;
        const double seconds = measuring ? static_cast<double>(frame - bench.warmup_frames) *
                                               steps / normal_clock_scale
                                         : 0;
        const auto yaw = static_cast<float>(bench.yaw + bench.turn_rate * seconds);
        const auto start = Clock::now();
        if (!state.camera->turn_for_check(
                yaw, static_cast<float>(bench.pitch), static_cast<float>(bench.zoom)
            ) ||
            advance_match(state, steps, tick::ReplayOutput::simulation) != steps) {
            bench.reset(false);
            return "The bench could not advance its camera or battle.";
        }
        // The tick pump has listed the units. Time the desktop walk separately from simulation.
        const auto begin = Clock::now();
        state.hooks.refresh_desktop(&state, 1, 1);
        const auto ready = Clock::now();
        if (!draw_turned_view(state, *state.picture) || !state.picture->turned.drawn) {
            bench.reset(false);
            return "The bench lost the live picture.";
        }
        const auto end = Clock::now();
        if (!measuring)
            continue;
        walk += elapsed(begin, ready);
        live += elapsed(ready, end);
        total += elapsed(start, end);
        const auto& counts = state.picture->turned.counts;
        processor += counts.by_processor;
        const auto visible = [&](int32_t px, int32_t py, int32_t pz) {
            present::core::PicturePoint at{};
            return state.camera->screen_place({px, py, pz}, at);
        };
        std::fill(drawn.begin(), drawn.end(), false);
        std::fill(engaged.begin(), engaged.end(), false);
        for (const auto& mesh : state.software->world.meshes) {
            if (mesh.scenery || !mesh.id || mesh.id >= drawn.size())
                continue;
            const auto& unit = state.slots[mesh.id];
            if (!drawn[mesh.id] && unit.health > 0 && visible(unit.pos_x, unit.pos_y, unit.pos_z)) {
                drawn[mesh.id] = true;
                const auto* enemy = sim::orders::sim_worker_target(state.order_queue, &unit);
                if (enemy && enemy->seat != unit.seat && enemy->health > 0) {
                    engaged[mesh.id] = true;
                    engaged.at(enemy->slot_index) = true;
                }
            }
        }
        // Count both ends of a live attack, once each, only when drawn.
        int fighting = 0;
        for (std::size_t i = 0; i < drawn.size(); ++i)
            fighting += drawn[i] && engaged[i];
        int shots = 0, spells = 0, explosions = 0;
        for (int32_t i = 0; i < state.shots.count; ++i) {
            const auto& shot = state.shots.shots[i];
            if ((shot.flags & OA_KINGDOMS_SHOT_DEAD) ||
                !visible(shot.live_x, shot.live_y, shot.live_z))
                continue;
            ++shots;
            const auto* caster = sim::combat::unit_from(state.shot_env.units, shot.owner);
            if (caster && drawn.at(caster->slot_index)) {
                fired[caster->slot_index] = true;
                spells +=
                    caster->type_index == mage && shot.weapon == caster->weapons[fire_swirl].weapon;
            }
        }
        auto& storage = *state.world_effects.manager;
        for (auto ref = storage.pool.effects.active; ref;) {
            const auto& effect = storage.effect(ref);
            const auto p = effect.position;
            explosions += effect.cursor.sequence && visible(p.x, p.y, p.z);
            ref = effect.next;
        }
        const auto units = std::ranges::count_if(state.slots, [](const auto& unit) {
            return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) && unit.health > 0;
        });
        out << "bench: CROWD tick " << game.sim_tick << " yaw " << state.camera->pose().yaw_degrees
            << " pitch " << state.camera->pose().pitch_degrees << " units " << units << " drawn "
            << std::ranges::count(drawn, true) << " fighting " << fighting << " shots " << shots
            << " spells " << spells << " explosions " << explosions << " models " << counts.models
            << " sprites " << counts.sprites << " particles " << counts.particles << " vertices "
            << counts.vertices << " terrain " << counts.ground * 3 << '\n';
    }
    state.snapshot_tick = snapshot;
    constexpr double second = 1.0e9;
    out << "bench: RESULT label=" << bench.label << " frames " << bench.frames << " fps "
        << second * bench.frames / static_cast<double>(total) << " processor " << processor
        << " shooters " << std::ranges::count(fired, true) << '\n';
    out << bench.report(bench.frames, walk, live);
    bench.reset(false);
    out << "bench: DONE label=" << bench.label << '\n';
    return {};
}

} // namespace oa::kingdoms::app::match_calls
