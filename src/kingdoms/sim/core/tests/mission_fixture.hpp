// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match-owned storage for a battle with one unit slot per seat.
#pragma once

#include "oa/kingdoms/sim/core/mission_init.hpp"

namespace oa::kingdoms::sim::core::tick {

struct MissionFixture {
    scenario::mission_state::Mission mission{};
    scenario::ScriptSchema schema{};
    scenario::ActiveMapScript script{};
    pool::GodSchedule gods{};
    scenario::mission_state::SeatStore seats{};
    data::defs_units::MissionUnits definitions{};
    combat::ShotPool shots{};
    uint32_t cleanup_pending{};
    features::FeatureTable features;
    movement::PathShoreSample samples[10]{};
    movement::PathShoreList starts{samples, 0};
    movement::PathShoreList sites{};
    commands::GameSpeed speed{};
    KingdomsPlayerPool pools[10]{};
    KingdomsUnit slots[11]{};
    std::byte hot_units[20]{};
    std::byte hot_radar[100]{};
    std::byte points[4160]{};
    KingdomsPlayerInfo info{};
    KingdomsNetPlayerSetup lobby{};
    visibility::SightRefreshObject refresh{};
    MissionSetup setup;

    /// Binds a single set of stores and a camera reset to the match.
    MissionFixture(KingdomsGame& game, void (&reset_camera)(KingdomsGame&) noexcept)
        : features{game}, setup{
                              mission,
                              schema,
                              script,
                              gods,
                              seats,
                              definitions,
                              shots,
                              cleanup_pending,
                              features,
                              starts,
                              sites,
                              speed,
                              pools,
                              reset_camera
                          } {
        setup.storage = {slots, 1, hot_units, 2, hot_radar, 3};
        setup.points = points;
        setup.point_base = 4096;
    }
};

} // namespace oa::kingdoms::sim::core::tick
