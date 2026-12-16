// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stores and services used while loading a battle.
#pragma once

#include "oa/kingdoms/data/defs_units/mission_units.hpp"
#include "oa/kingdoms/sim/core/tick.hpp"
#include "oa/kingdoms/sim/core/remote.hpp"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/scenario/scenario_script.hpp"

namespace oa::kingdoms::sim::core::tick {

/// Match services in load order. Each operates on the active match and
/// returns no result. A missing service stops loading and names the operation.
struct MissionHooks {
    void* context{};
    /// Clears the two message ring cursors.
    void (*clear_messages)(void*){};
    /// Builds the unit texture lists.
    void (*load_textures)(void*){};
    /// Opens the feature files used by the definition and wreck readers.
    void (*open_features)(void*){};
    /// Saves the two current sound sample list heads.
    void (*latch_samples)(void*){};
    /// Creates the spray and smoke emitters and reads the damage flames.
    void (*create_emitters)(void*){};
    /// Removes every active world effect.
    void (*clear_effects)(void*){};
    /// Reads the explosion classes and resolves their animation sequences.
    void (*load_explosions)(void*){};
    /// Builds the sound class table.
    void (*load_sounds)(void*){};
    /// Loads the selected terrain, plots, heights and sight storage.
    void (*load_terrain)(void*){};
    /// Loads movement classes, compacts the unit table and resolves build menus.
    void (*load_movement)(void*){};
    /// Releases the feature files once the wreck links are complete.
    void (*close_features)(void*){};
    /// Loads blips into the radar object returned by the match.
    void (*load_blips)(void*, EffectSlot&){};
    /// Creates the path search grid and clears the ten active-path counts.
    void (*create_search)(void*){};
    /// Creates the world effect manager.
    void (*create_manager)(void*){};
    /// Registers the unit commands and their keys.
    void (*register_commands)(void*){};
    /// Registers the match commands and the startup callback.
    void (*register_startup)(void*){};
};

/// Match-owned stores. The mission and script schema describe the same selection.
/// The view supplies render_zero_camera_block. The three point arrays share
/// one reservation whose first byte has reference point_base.
struct MissionSetup {
    const scenario::mission_state::Mission& mission;
    const scenario::ScriptSchema& schema;
    scenario::ActiveMapScript& script;
    pool::GodSchedule& gods;
    scenario::mission_state::SeatStore& seats;
    data::defs_units::MissionUnits& definitions;
    combat::ShotPool& shots;
    uint32_t& cleanup_pending;
    features::FeatureTable& features;
    movement::PathShoreList& starts;
    movement::PathShoreList& sites;
    commands::GameSpeed& speed;
    economy::pool::SeatPools pools;
    void (&reset_camera)(KingdomsGame&) noexcept;
    uint8_t test_multiscript{};
    scenario::ScriptLifetimeHooks script_hooks{};
    pool::PoolStorage storage{};
    pool::SeatOrderHooks order{};
    features::FeatureWreckHooks wreck{};
    std::span<uint16_t> pending_wrecks{};
    std::span<std::byte> points{};
    oa_ref32 point_base{};
    economy::pool::SightGrids grids{};
    orders::SeatGridHooks grid_hooks{};
    /// The orders module supplies the grid initialiser for occupied seats.
    decltype(&orders::sim_init_seat_grids) init_grids{orders::sim_init_seat_grids};
    ai::profile::ProfileHooks profile{};
    remote::AlliedHooks allies{};
    MissionHooks services{};
};

/// Opens the selected map script and prepares the match before sight is filled.
///
/// @param[in,out] game active match, including its ten playing seats
/// @param[in,out] clock wind generators
/// @param start match settings, stores, unit environment and path services
/// @param hooks display clock and radar object
/// @quirk Campaigns always allow the map script. Wind steps before the tick resets.
void core_init_mission_state(
    KingdomsGame& game, MatchClock& clock, const MatchStartArgs& start, const TickHooks& hooks
) noexcept;

} // namespace oa::kingdoms::sim::core::tick
