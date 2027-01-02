// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moments of a Kingdoms recording kept in memory, so a jump back continues
// from the nearest one. The schedule and the memory limit are the shared
// replay reel. This header holds no battle, so the battle header can name it.
#pragma once

#include "seat_picture.hpp"

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/sim/ai/squads.hpp"
#include "oa/kingdoms/sim/map/search.hpp"
#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"
#include "oa/kingdoms/sim/orders/seat_orders.hpp"
#include "oa/session/keyframes/reel.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace oa::kingdoms::app {

/// The units one of a computer player's lists names, by their slots.
using KeptUnits = std::vector<uint32_t>;

/// What one computer player knows and has counted at a kept moment.
struct KeptSeatPicture {
    sim::map::SeatSearch search{};
    KeptUnits enemies{}, marked{}, allies{}, yards{};
    decltype(sim::orders::SeatPicture::anchor) anchor{};
    int32_t stored_dword{};
    int32_t second_list_flag{};
    int32_t build_dword{};
    std::vector<uint8_t> priorities{}, weight_percent{}, scores{};
    std::vector<uint16_t> live{}, finished{};
    std::vector<uint32_t> weight_locked{}, limits{}, limit_locked{};
};

/// What a kept moment holds beside its saved game.
///
/// A saved game leaves out the random numbers, the wind and what the computer
/// players are about. Without them the wind turns at once after a restore and
/// those players think at other ticks, so every later draw, such as the way a
/// new building faces, comes out otherwise than in the battle played through.
struct KeptMoment {
    uint32_t generator{};    ///< the match's random generator
    uint32_t runtime_seed{}; ///< the generator that times the wind
    uint32_t wind_next{};    ///< the tick after which the wind turns
    int32_t wind_x{};        ///< the wind's part along x
    int32_t wind_y{};        ///< the wind's part along y
    int32_t wind_speed{};    ///< the wind's speed
    int16_t wind_dir{};      ///< the wind's direction
    uint16_t wind_changed{}; ///< the word with the wind-changed bit
    /// Each seat's squads, and the units of all of them one after another.
    std::array<sim::ai::squads::SquadTable, OA_KINGDOMS_PLAYER_COUNT> squads{};
    std::vector<oa_ref32> squad_units{};
    std::array<sim::orders::BuildSquadTable, OA_KINGDOMS_PLAYER_COUNT> order_tables{};
    std::array<sim::orders::SeatSquadStore, OA_KINGDOMS_PLAYER_COUNT> order_stores{};
    std::array<std::optional<KeptSeatPicture>, OA_KINGDOMS_PLAYER_COUNT> pictures{};
    /// The tick each seat's result and sharing are next looked at.
    std::array<uint32_t, OA_KINGDOMS_PLAYER_COUNT> schedule_ticks{};
};

/// One watched battle's kept moments.
///
/// `landing` is the tick a catch-up is going to. Zero means the play head is
/// the battle's own tick, which is how a battle watched at its own pace thins.
struct RecordingKeyframes {
    oa::session::keyframes::KeyframeReel reel{};
    std::map<uint32_t, std::vector<uint8_t>> images{};
    /// What each kept moment holds beside its saved game.
    std::map<uint32_t, KeptMoment> moments{};
    std::vector<uint8_t> working{};
    bool refused = false;
    bool noted_failure = false;
    uint32_t landing = 0;

    /// A reel under the computer's memory limit, or the smaller one on iOS.
    RecordingKeyframes();
};

/// The sentence a jump prints once the restored battle has reached its target.
///
/// @param restored the tick the kept moment was saved at
/// @param target the tick the jump was going to
/// @param simulated ticks run after the restore
/// @param milliseconds wall time of the restore and those ticks
/// @return the sentence, with its line ending
[[nodiscard]] std::string
recording_jump_line(uint32_t restored, uint32_t target, uint32_t simulated, int64_t milliseconds);

} // namespace oa::kingdoms::app
