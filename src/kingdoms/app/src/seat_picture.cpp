// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "seat_picture.hpp"

#include "oa/kingdoms/sim/ai.hpp"
#include "oa/kingdoms/sim/economy/pool.hpp"

#include <cstddef>

namespace oa::kingdoms::app {
namespace {
namespace knowledge = sim::ai::knowledge;
namespace orders = sim::orders;

/// Binds the constructor and priority pass to one seat for the duration of the call.
struct Opening {
    const KingdomsGame& game;
    SeatPictureStorage& storage;
    knowledge::Knowledge& data;
    uint32_t& random_state;
};

/// Initializes the search lists and fills the grid and definition tables in place.
orders::SeatPicture* initialize(void* context, orders::SeatPicture& picture, int32_t index) {
    auto& opening = *static_cast<Opening*>(context);
    auto& store = opening.storage;
    auto& data = opening.data;
    sim::map::SearchHooks search{};
    search.context = context;
    search.seed_patrol = [](void* p, sim::map::SeatSearch& seat) {
        sim::ai::profile::sim_seed_build_grids(seat, static_cast<Opening*>(p)->random_state);
    };
    search.fill_def_rows = [](void* p, sim::map::SeatSearch& seat) {
        auto& current = *static_cast<Opening*>(p);
        auto& rows = current.storage;
        knowledge::sim_reset_def_side_rows(
            seat,
            current.data.definitions,
            {rows.live,
             rows.finished,
             rows.base_weights,
             rows.weight_percent,
             rows.weight_locked,
             rows.limits,
             rows.limit_locked}
        );
    };
    sim::map::map_init_seat_search_state(
        store.search,
        opening.game,
        static_cast<uint32_t>(index),
        store.priorities,
        store.live,
        store.finished,
        store.base_weights,
        store.weight_percent,
        store.weight_locked,
        store.limits,
        store.limit_locked,
        search
    );
    picture = {};
    picture.second_list_flag = store.search.targeting_upgrade;
    const auto capacity =
        static_cast<int32_t>(opening.game.units_per_player) * OA_KINGDOMS_PLAYER_COUNT + 1;
    if (capacity < 1 || capacity > orders::k_nearby_unit_limit)
        sim::ai::not_implemented("seat picture capacity");
    const auto list = [capacity](std::vector<KingdomsUnit*>& units) {
        units.resize(static_cast<std::size_t>(capacity));
        return orders::NearbyUnitList{units.data(), 0, capacity};
    };
    picture.primary = list(store.enemies);
    picture.second = list(store.marked);
    picture.third = list(store.allies);
    picture.yard = list(store.yards);
    // Nearby orders read these words and bytes as signed values. They share
    // the arrays written by the live count and priority passes.
    picture.limits = reinterpret_cast<const int16_t*>(store.live.data());
    picture.priorities = reinterpret_cast<const int8_t*>(store.priorities.data());
    picture.weights = reinterpret_cast<const int8_t*>(store.scores.data());
    picture.limit_counts = store.weight_percent.data();
    data.picture = &picture;
    return &picture;
}
} // namespace

knowledge::Knowledge open_match_seat_picture(
    KingdomsGame& game,
    uint8_t index,
    std::span<orders::SeatPicture*, OA_KINGDOMS_PLAYER_RECORD_COUNT> pictures,
    SeatPictureStorage& storage,
    const KingdomsPlayerPool& pool,
    std::span<const KingdomsUnitDef> definitions,
    std::span<const KingdomsWeapon> weapons,
    uint32_t& random_state
) {
    if (index >= OA_KINGDOMS_PLAYER_COUNT || game.unit_def_count < 0 ||
        static_cast<std::size_t>(game.unit_def_count) > definitions.size())
        sim::ai::not_implemented("seat or definition range");
    const auto count = static_cast<std::size_t>(game.unit_def_count);
    storage.base_weights.resize(count);
    storage.live.resize(count);
    storage.finished.resize(count);
    storage.priorities.resize(count);
    storage.weight_percent.resize(count);
    storage.weight_locked.resize(count);
    storage.limits.resize(count);
    storage.limit_locked.resize(count);
    storage.scores.resize(count);
    knowledge::Knowledge data{storage.search, game.players[index]};
    data.definitions = definitions.first(count);
    data.weapons = weapons;
    data.live = storage.live;
    data.finished = storage.finished;
    data.priorities = storage.priorities;
    data.scores = storage.scores;
    data.limits = storage.limits;
    data.weights = {reinterpret_cast<const int8_t*>(storage.base_weights.data()), count};
    data.pool = &pool;
    data.priority.produced = [](void*, const KingdomsPlayerPool& history) {
        return sim::economy::pool::sim_sum_sample_column_1(history);
    };
    data.priority.requested = [](void*, const KingdomsPlayerPool& history) {
        return sim::economy::pool::sim_sum_sample_column_2(history);
    };
    Opening opening{game, storage, data, random_state};
    orders::NearbyHooks hooks{};
    hooks.context = &opening;
    hooks.init_picture = initialize;
    hooks.write_priorities = [](void* p, orders::SeatPicture* picture) {
        auto& current = *static_cast<Opening*>(p);
        current.data.picture = picture;
        knowledge::sim_write_build_priority(current.data, current.game, current.random_state);
    };
    orders::open_seat_picture(index, &storage.picture, pictures.data(), hooks);
    return data;
}
} // namespace oa::kingdoms::app
