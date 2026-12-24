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

/// Takes the rules a saved match was played with.
///
/// The unit limit is held to the limits a match can have and stays as it was
/// when the save names none. The accounts name units by their slot, so the pool
/// that receives them needs the saved limit before it is opened. A save with no
/// UnitBalance account was played with the standard units. A skirmish also
/// takes its four room rules, each of which is on when the save lacks it.
///
/// @param[in,out] bank open saved game
/// @param[in,out] settings the match's settings
/// @quirk Start locations, mapping and line of sight are on only for the value one.
void take_saved_rules(oa::data::save_bank::Bank& bank, KingdomsMatchSettings& settings);

/// Restores a saved match up to and including its mission conditions.
///
/// @param[in,out] bank open saved game
/// @param[in,out] match the map, section owners and their scratch storage
/// @return one after all sections have run
uint32_t campaign_load_session_state(oa::data::save_bank::Bank& bank, SessionRestore& match);

} // namespace oa::kingdoms::app
