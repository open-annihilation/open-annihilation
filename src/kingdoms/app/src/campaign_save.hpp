// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/data/persist.hpp"
#include "oa/kingdoms/sim/features/archive.hpp"
#include "oa/kingdoms/sim/scenario/mission_end.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"

namespace oa::data::save_bank {
struct Bank;
}

namespace oa::kingdoms::app {

/// Owners of the current map and the accounts written during a match.
struct SessionSave {
    sim::scenario::mission_state::Mission& mission;
    const KingdomsMatchSettings& settings;
    const sim::features::FeatureObjects& terrain;
    std::span<sim::features::SavedFeatureName> names;
    std::span<uint8_t> packed_plots;
    data::persist::SightGridStorage sight;
    std::span<const KingdomsUnit> units;
    const data::persist::UnitSaveHooks& unit_hooks;
    const data::persist::PlayerScoreHooks& scores;
    const sim::scenario::mission_end::EndState& end;
    const sim::scenario::mission_end::EndHooks& conditions;
    sim::scenario::ActiveMapScript& script;
    const sim::scenario::map_script::MapScriptHooks& script_hooks;
    std::unique_ptr<ui::hud::Radar>& radar;
    bool unit_balance{};
    void* context{};
    /// Resolves the match's build date and time to terminated text.
    const char* (*text)(void*, oa_ref32){};
    /// Selects the next mission if one exists. Required only between missions.
    void (*advance)(void*, sim::scenario::mission_state::Mission&){};
    /// Captures width by height consecutive two-byte pixels during play.
    std::unique_ptr<uint8_t[]> (*capture)(void*, ui::hud::Radar&, uint32_t&, uint32_t&){};
    /// Shared generator and the runtime generator after the saved tick.
    uint32_t generator{};
    uint32_t runtime_seed{};
    /// Runtime generator copied when the match finished loading.
    uint32_t impact_seed{};
    /// Terrain path used to open this map again. Empty when the caller has none.
    const char* map_path{};
    /// Resource pools and projectiles in use. Empty spans skip the resume account.
    std::span<const KingdomsPlayerPool> pools{};
    std::span<const KingdomsShot> shots{};
    /// Writes squad timers the session sections do not cover. Null skips it.
    void (*write_resume)(void* context, oa::data::save_bank::Bank& bank){};
};

/// Writes a Kingdoms bank for the selected chapter or a running game.
///
/// @param[in,out] match owners of the session and its selected chapter
/// @param path name of the save in the file sink
/// @param description optional description shown in the saved game list
/// @param id game identifier
/// @param files destination for the packed bank
/// @return whether the file was written
bool sim_write_scenario_summary(
    SessionSave& match,
    const char* path,
    const char* description,
    int32_t id,
    const oa::data::save_bank::FileSink& files
);

} // namespace oa::kingdoms::app
