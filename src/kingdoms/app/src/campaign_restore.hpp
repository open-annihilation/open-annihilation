// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Restoring the accounts of a saved Kingdoms match.
#pragma once

#include "oa/kingdoms/data/persist.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"

namespace oa::kingdoms::app {

/// The map and players already exist. The match supplies its plot storage
/// through the feature objects, and its registered conditions through end.
struct SessionRestore {
    sim::features::FeatureEvents& events;
    sim::features::FeatureRestore& definitions;
    std::span<uint8_t> packed_plots;
    data::persist::SightGridStorage sight;
    sim::scenario::mission_end::EndState& end;
    const sim::core::units::MissionHeader& mission;
    const sim::scenario::mission_end::EndHooks& conditions;
    const data::persist::PlayerScoreHooks& scores;
    const sim::map::ViewShiftHooks& view;
    const data::persist::UnitSaveHooks& units;
    KingdomsMatchSettings& settings;
};

/// Restores a saved match up to and including its mission conditions.
///
/// @param[in,out] bank open saved game
/// @param[in,out] match the map, section owners and their scratch storage
/// @return one after all sections have run
uint32_t campaign_load_session_state(oa::data::save_bank::Bank& bank, SessionRestore& match);

} // namespace oa::kingdoms::app
