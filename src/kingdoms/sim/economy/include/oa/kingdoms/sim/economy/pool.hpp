// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mogrium storage, sampling and sharing.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/sim/ai/profile.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::economy::pool {

/// One pool for each playable seat. The missing player has no pool.
using SeatPools = std::span<KingdomsPlayerPool, OA_KINGDOMS_PLAYER_COUNT>;

/// Sight storage for each playable seat, in seat order.
using SightGrids = std::array<std::span<uint8_t>, OA_KINGDOMS_PLAYER_COUNT>;

/// Sends gifts to seats simulated on another machine.
struct ShareHooks {
    /// Passed to the sender, which may ignore a null context.
    void* context{};
    /// Sends the two seat index bytes, single-precision amount and kind byte.
    /// The sender leaves both pools alone and returns no result. A missing
    /// sender stops play on the first remote gift.
    void (*net_send_shared_resource)(
        void* context, uint8_t source, uint8_t destination, float amount, uint8_t kind
    ){};
};

/// Clears the balance, counters, totals and all thirty samples.
///
/// @param[out] pool storage for one seat
/// @return the address of the cleared pool
KingdomsPlayerPool* sim_clear_resource_block(KingdomsPlayerPool& pool) noexcept;

/// Settles the balance and moves the sample window forward one tick.
///
/// A positive gate replaces the cap. The signed deficit and any excess
/// above the cap go into the double-precision waste total. The newest
/// sample gets the settled level and both counters before they reset.
///
/// @param[in,out] pool seat's mogrium balance and history
/// @quirk A negative cap can take the balance below zero after the first clamp.
void sim_roll_resource_sample(KingdomsPlayerPool& pool) noexcept;

/// Averages the stored balance over the oldest 29 samples.
///
/// @param pool seat's mogrium history
/// @return mean level in mogrium, summed and scaled in double precision
/// @quirk The newest sample does not count until the next tick.
[[nodiscard]] double sim_sum_sample_column_0(const KingdomsPlayerPool& pool) noexcept;

/// Computes production over the oldest 29 samples.
///
/// @param pool seat's mogrium history
/// @return mogrium produced per second, summed and scaled in double precision
/// @quirk The newest sample does not count until the next tick.
[[nodiscard]] double sim_sum_sample_column_1(const KingdomsPlayerPool& pool) noexcept;

/// Computes demand over the oldest 29 samples, including gifts.
///
/// @param pool seat's mogrium history
/// @return mogrium requested per second, summed and scaled in double precision
/// @quirk The newest sample does not count until the next tick.
[[nodiscard]] double sim_sum_sample_column_2(const KingdomsPlayerPool& pool) noexcept;

/// Shares mogrium up to the giver's balance, counting it as demand.
///
/// Remote gifts are sent after debiting the giver. Local gifts are limited
/// by the recipient's free space and credited to its balance and total.
///
/// @param source giving seat
/// @param destination receiving seat
/// @param amount mogrium offered
/// @param[in,out] pools match storage indexed by one-based float_object references
/// @param hooks network sender for occupied remote seats
/// @quirk A local recipient above its cap gives the excess back to the giver.
void sim_transfer_seat_resource(
    const KingdomsPlayer& source,
    const KingdomsPlayer& destination,
    float amount,
    SeatPools pools,
    const ShareHooks& hooks
) noexcept;

/// Assigns a fresh pool to every playable seat, then loads the default AI.
///
/// Each seat receives its one-based pool reference and a cap of one before
/// its sight grid, squads and orders are prepared. Empty seats get pools too.
///
/// @param[in,out] game match whose player records receive the pools and grids
/// @param[out] pools match-owned storage for the ten playable seats
/// @param grids writable sight storage for the seat grid initialiser
/// @param grid_hooks squad, order and picture services
/// @param profile_hooks mission and computer-player services
/// @param init_grids initialiser for each occupied playing seat
/// @quirk A seat with the missing-player index skips grid setup even when occupied.
void sim_alloc_seat_resources(
    KingdomsGame& game,
    SeatPools pools,
    const SightGrids& grids,
    const orders::SeatGridHooks& grid_hooks,
    const ai::profile::ProfileHooks& profile_hooks,
    decltype(orders::sim_init_seat_grids)& init_grids = orders::sim_init_seat_grids
);

/// Lists the names of routines that have no body yet.
///
/// @return the names, empty for this unit
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::economy::pool
