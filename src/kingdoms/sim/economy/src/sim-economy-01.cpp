// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Mogrium storage, sampling and sharing.

#include "oa/kingdoms/sim/economy.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::economy::pool {
namespace {

constexpr size_t history_count = OA_KINGDOMS_POOL_SAMPLE_COUNT - 1;
constexpr float mean_scale = 1.0f / 29.0f;
constexpr float rate_scale = 30.0f / 29.0f;
constexpr float initial_cap = 1.0f;
constexpr uint8_t local_status = 1;
constexpr uint8_t computer_status = 2;
constexpr uint8_t remote_status = 3;
constexpr uint8_t mogrium_kind = 3;

/// Resolves the one-based pool reference, including after a network send.
KingdomsPlayerPool& pool_of(SeatPools pools, const KingdomsPlayer& seat) noexcept {
    const oa_ref32 slot = seat.float_object - 1u;
    if (slot >= pools.size()) {
        std::fputs("invalid player pool\n", stderr);
        std::abort();
    }
    return pools[slot];
}

/// Accumulates a single column from oldest to newest before scaling it.
double sample_sum(const KingdomsPlayerPool& pool, auto column, float scale) noexcept {
    double sum = 0.0;
    for (size_t i = 0; i < history_count; ++i)
        sum += column(pool.samples[i]);
    return sum * scale;
}

} // namespace

KingdomsPlayerPool* sim_clear_resource_block(KingdomsPlayerPool& pool) noexcept {
    pool = {};
    return &pool;
}

void sim_roll_resource_sample(KingdomsPlayerPool& pool) noexcept {
    if (pool.gate > 0.0f)
        pool.cap = pool.gate;

    // An unordered level follows the deficit rule too.
    if (!(pool.level >= 0.0f)) {
        pool.wasted = static_cast<double>(pool.level) + pool.wasted;
        pool.level = 0.0f;
    }
    if (pool.level > pool.cap) {
        const double excess = static_cast<double>(pool.level) - pool.cap;
        pool.level = pool.cap;
        pool.wasted = excess + pool.wasted;
    }

    std::memmove(pool.samples, pool.samples + 1, history_count * sizeof(KingdomsPoolSample));
    pool.samples[history_count] = {pool.level, pool.produced, pool.requested};
    pool.produced = 0.0f;
    pool.requested = 0.0f;
}

double sim_sum_sample_column_0(const KingdomsPlayerPool& pool) noexcept {
    return sample_sum(pool, [](KingdomsPoolSample sample) { return sample.level; }, mean_scale);
}

double sim_sum_sample_column_1(const KingdomsPlayerPool& pool) noexcept {
    return sample_sum(pool, [](KingdomsPoolSample sample) { return sample.produced; }, rate_scale);
}

double sim_sum_sample_column_2(const KingdomsPlayerPool& pool) noexcept {
    return sample_sum(pool, [](KingdomsPoolSample sample) { return sample.requested; }, rate_scale);
}

void sim_transfer_seat_resource(
    const KingdomsPlayer& source,
    const KingdomsPlayer& destination,
    float amount,
    SeatPools pools,
    const ShareHooks& hooks
) noexcept {
    if (&source == &destination)
        return;
    auto& giver = pool_of(pools, source);
    if (amount > giver.level)
        amount = giver.level;
    if (!(amount > 0.0f))
        return;

    if (destination.occupied != 0 && destination.status == remote_status) {
        giver.level -= amount;
        if (!hooks.net_send_shared_resource) {
            std::fputs("not implemented: net_send_shared_resource\n", stderr);
            std::abort();
        }
        hooks.net_send_shared_resource(
            hooks.context, source.index, destination.index, amount, mogrium_kind
        );
    } else {
        auto& receiver = pool_of(pools, destination);
        const double space = static_cast<double>(receiver.cap) - receiver.level;
        if (amount > space)
            amount = static_cast<float>(space);
        giver.level -= amount;
        receiver.level = amount + receiver.level;
        receiver.total = static_cast<double>(amount) + receiver.total;
    }
    auto& charged = pool_of(pools, source);
    charged.requested = amount + charged.requested;
}

void sim_alloc_seat_resources(
    KingdomsGame& game,
    SeatPools pools,
    const SightGrids& grids,
    const orders::SeatGridHooks& grid_hooks,
    const ai::profile::ProfileHooks& profile_hooks,
    decltype(orders::sim_init_seat_grids)& init_grids
) {
    for (oa_ref32 i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
        auto& seat = game.players[i];
        auto* pool = sim_clear_resource_block(pools[i]);
        seat.float_object = i + 1;
        pool->cap = initial_cap;
        if (seat.occupied != 0 &&
            (seat.status == local_status || seat.status == computer_status ||
             seat.status == remote_status) &&
            seat.index != OA_KINGDOMS_PLAYER_COUNT) {
            const auto grid = grids[i];
            init_grids(seat, game, grid.data(), static_cast<uint32_t>(grid.size()), grid_hooks);
        }
    }
    ai::profile::sim_load_default_ai(game, profile_hooks);
}

std::span<const std::string_view> not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::economy::pool
