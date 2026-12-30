// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/sim/ai/knowledge.hpp"
#include "oa/kingdoms/sim/orders/nearby_units.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace oa::kingdoms::app {

/// One seat's retained search record and the arrays its build picture reads.
/// Keep the record at a stable address while its seat is open.
struct SeatPictureStorage {
    sim::map::SeatSearch search{};
    sim::orders::SeatPicture picture{};
    std::vector<KingdomsUnit*> enemies{}, marked{}, allies{}, yards{};
    std::vector<uint8_t> base_weights{}, priorities{}, weight_percent{}, scores{};
    std::vector<uint16_t> live{}, finished{};
    std::vector<uint32_t> weight_locked{}, limits{}, limit_locked{};
};

/// Opens one occupied seat's build picture and computes the initial priorities.
/// @param[in,out] game match with unit counts, terrain dimensions and players
/// @param index seat to initialize
/// @param[in,out] pictures match table updated before scoring
/// @param[in,out] storage the seat's retained record and arrays
/// @param pool the mogrium pool resolved from this seat
/// @param definitions definition table including slot zero
/// @param weapons weapon table addressed by the definitions, with zero meaning absent
/// @param[in,out] random_state synchronized random stream
/// @return views into the same storage for the seat tick, before unit windows and sight are bound
[[nodiscard]] sim::ai::knowledge::Knowledge open_match_seat_picture(
    KingdomsGame& game,
    uint8_t index,
    std::span<sim::orders::SeatPicture*, OA_KINGDOMS_PLAYER_RECORD_COUNT> pictures,
    SeatPictureStorage& storage,
    const KingdomsPlayerPool& pool,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const KingdomsWeapon> weapons,
    uint32_t& random_state
);

} // namespace oa::kingdoms::app
