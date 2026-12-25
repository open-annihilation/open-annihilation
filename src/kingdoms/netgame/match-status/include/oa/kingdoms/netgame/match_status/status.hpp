// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The seat advance of a Kingdoms network match, and the finish wait that
// advance runs for the local seat.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/media/video/display.hpp"
#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/session.hpp"
#include "oa/kingdoms/sim/movement/path_search.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <stdint.h>

namespace oa::kingdoms::netgame::match_status {

/// Spatial queries used when updating radar visibility.
struct RadarSightHooks {
    void* context{};
    void (*area)(
        void*, const sim::map::CellPoint&, int32_t, void (*)(void*, KingdomsUnit&), void*
    ){};
    int32_t (*nearby)(void*, int32_t, const sim::map::CellPoint&, int32_t){};
};

/// Marks a live foreign unit unless its activity hides it.
/// @param viewer periodic seat index
/// @param unit contact in radar range
void mark_radar_contact(uint8_t viewer, KingdomsUnit& unit);

/// Rebuilds the visible flags and extends cloak detection before the radar redraw.
/// @param world match, unit pool and active definitions
/// @param info viewing seat's player information
/// @param settings line-of-sight mode
/// @param sight coverage of the current viewer
/// @param hooks radius queries in the map and seat picture
void net_mark_units_to_draw(
    const sim::map::MapWorld& world,
    const KingdomsPlayerInfo& info,
    const KingdomsMatchSettings& settings,
    const sim::visibility::SightBuffers& sight,
    const RadarSightHooks& hooks
);

/// Counts the people who still play: on this machine or on another, and not watching.
///
/// @param game match whose seats are read
/// @param info resolves a seat's player information
/// @return the count, without the computer players of any machine
[[nodiscard]] int32_t
net_count_playing_people(const KingdomsGame& game, const sim::core::session::SeatInfoHooks& info);

/// Counts this machine's computer players that still play.
///
/// @param game match whose seats are read
/// @return the count
[[nodiscard]] int32_t net_count_own_computers(const KingdomsGame& game);

/// Match services for the local result. Each missing service ends the program when needed.
struct FinishHooks {
    void* context{};
    /// Shows the victory panel with the previous signed finish clock as its argument.
    void (*victory)(void*, int32_t){};
    /// Shows the defeat panel with the previous signed finish clock as its argument.
    void (*defeat)(void*, int32_t){};
    /// Queries the current match. Only the low byte controls the unit sweep.
    uint8_t (*sweep_enabled)(void*){};
    /// Stores the seat's defeat byte after its units have been removed.
    void (*store_defeat)(void*, KingdomsPlayer&, uint8_t){};
    const media::video::DisplayTables* display{};
    media::video::ClockHooks clock{};
    sim::combat::Announcements* announcements{};
};

/// The records bound to a seat's squad group for the computer player step.
struct SquadStep {
    sim::orders::BuildSquadTable& roster;
    sim::map::UnitWindow units{};
    uint32_t& random_state;
    const sim::ai::knowledge::SeatHooks& hooks;
};

/// Services outside the seat walk. An absent binding ends the program at its first use.
struct StatusHooks {
    void* context{};
    /// Resolves the seat's squad group, including the unit window and random stream.
    SquadStep (*squads)(void*, oa_ref32){};
    /// Resolves the player setup whose open flag affects the defeat check.
    const KingdomsPlayerInfo& (*info)(void*, oa_ref32){};
    /// Resolves the seat's current mogrium store.
    const KingdomsPlayerPool& (*pool)(void*, oa_ref32){};
    /// Reads the whole first word of the mission.
    int32_t (*mission_kind)(void*, oa_ref32){};
    /// Tests victory on the mission-end object. The whole result decides the outcome.
    int32_t (*won)(void*, oa_ref32){};
    /// Polls defeat on the mission-end object, including its delay. Tests the whole result.
    int32_t (*lost)(void*, oa_ref32){};
    /// Gets or creates the radar and returns its full reference.
    oa_ref32 (*radar)(void*){};
    /// Marks visible units on the radar and updates their sight deadlines.
    void (*mark_units)(void*, oa_ref32){};
    /// Refreshes the radar's mapped surface when dirty.
    void (*refresh_map)(void*, oa_ref32){};
    /// Sends the seat's placement, destination and one-byte flag.
    void (*send_status)(void*, KingdomsPlayer&, uint32_t, uint8_t){};
    /// Advances the match report countdown once.
    void (*step_countdown)(void*){};
    /// Transfers the requested amount, updating pools or sending to the remote owner.
    void (*give)(void*, KingdomsPlayer&, KingdomsPlayer&, float){};
};

/// State held by the match across seat advances. The search is the one named by game.ai_search.
struct StatusState {
    sim::map::PathSearch& search;
    sim::movement::SearchStores& stores;
    sim::movement::SearchCaller caller{};
    sim::movement::TerrainClassHooks terrain{};
    sim::core::phases::PhaseClockHooks clock{};
    sim::orders::SeatPicture* pictures[OA_KINGDOMS_PLAYER_COUNT]{};
    sim::orders::NearbyHooks nearby{};
    uint32_t status_count{};
    FinishHooks finish{};
    StatusHooks hooks{};
};

/// Sets the local loss flag once a positive finish deadline has passed.
///
/// @param[in,out] game match holding the deadline and link flags
/// @param hooks scaled display clock
/// @quirk At the deadline itself the wait continues.
void net_check_finish_clock(KingdomsGame& game, const FinishHooks& hooks);

/// Shows victory and starts the local finish wait if its clock is negative.
///
/// @param[in,out] game match the wait is stored on
/// @param seat seat the wait was asked for
/// @param hooks result panel and scaled display clock
void net_mark_respawn_wait(KingdomsGame& game, uint8_t seat, const FinishHooks& hooks);

/// Shows defeat and starts the local finish wait if its clock is negative.
///
/// @param[in,out] game match whose seat and link flags can change
/// @param seat player record index, including the absent seat
/// @param hooks result panel, clock, match policy and unit removal services
/// @quirk The match can remove a seat's units even for a remote seat or an existing wait.
void net_clear_respawn_wait(KingdomsGame& game, uint8_t seat, const FinishHooks& hooks);

/// Advances active seats, checking results, refreshing radar and sharing surplus mogrium.
///
/// @param[in,out] game match whose seats advance
/// @param iterations steps this frame runs
/// @param steps_left steps still to run after this one
/// @param[in,out] state path and seat records, send counter and match services
/// @quirk A late seat advances its deadline by just one period per tick.
void net_tick_player_status(
    KingdomsGame& game, int32_t iterations, int32_t steps_left, StatusState& state
);

} // namespace oa::kingdoms::netgame::match_status
