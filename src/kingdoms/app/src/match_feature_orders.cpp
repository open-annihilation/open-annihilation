// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The orders that clear features off the map: one feature or an area, on foot
// or from the air.

#include "match_setup.hpp"

#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/combat/shots.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/features/objects.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/construction_orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"
#include "oa/kingdoms/sim/orders/reclaim_orders.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::app {

namespace {

/// The three words of an order's point.
sim::map::CellPoint order_cell_point(const int32_t* point) {
    sim::map::CellPoint where{};
    std::memcpy(static_cast<void*>(&where), point, sizeof where);
    return where;
}

/// The feature a unit can work that lies nearest to it between two corners of the map.
int32_t nearest_feature(
    void* owner,
    KingdomsUnit& unit,
    const sim::map::CellPoint& from,
    const sim::map::CellPoint& to,
    sim::map::CellPoint& found
) {
    auto& state = match(owner);
    const auto& objects = state.feature_objects;
    const auto& seat = *unit_owner(owner, unit);
    return sim::orders::nearest_reclaim_point(
        unit,
        *unit_definition(owner, unit),
        seat,
        state.los.at(seat.index).data(),
        state.sight_words.data(),
        objects.definitions.data(),
        objects.animations.data(),
        state.game,
        objects.plots,
        state.rules,
        from,
        to,
        found
    );
}

/// The features and calls of a ground unit that clears one feature or a whole area.
sim::orders::ReclaimEnv ground_reclaim(Setup& state) {
    namespace orders = sim::orders;
    const auto& objects = state.feature_objects;
    orders::ReclaimEnv env{};
    env.random_state = state.env.draw_state;
    env.queue = &state.order_queue;
    env.features = objects.definitions.data();
    env.feature_count = static_cast<uint32_t>(objects.definitions.size());
    env.feature_anims = objects.animations.data();
    env.feature_anim_count = static_cast<uint32_t>(objects.animations.size());
    auto& hooks = env.hooks;
    hooks.context = &state;
    hooks.feature_at = [](void* owner, const int32_t* point, uint32_t* cell, uint32_t* footprint) {
        const auto& active = match(owner).feature_objects;
        return sim::features::sim_feature_at_point(
            active.game, active.plots, active.definitions, order_cell_point(point), cell, footprint
        );
    };
    hooks.plot_at = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_plot_cell_at_world(active.game, active.plots, order_cell_point(point));
    };
    hooks.feature_ready = [](void* owner, const sim::map::MapPlot* plot) {
        const auto& active = match(owner).feature_objects;
        return static_cast<uint8_t>(orders::feature_low_byte_mark(
            plot, active.game, active.definitions.data(), active.animations.data()
        ));
    };
    hooks.ground_height = [](void* owner, const int32_t* point) {
        const auto& active = match(owner).feature_objects;
        return sim::map::map_ground_height(active.game, active.plots, order_cell_point(point));
    };
    hooks.start_script =
        [](void* owner, uint32_t script, const char* name, int32_t callback, int32_t immediate) {
            auto& calls = match(owner).activity;
            calls.start_script(calls.context, script, name, callback, immediate);
        };
    hooks.unit_chatter = unit_chatter;
    hooks.gate_order = [](void*, KingdomsUnit& actor, orders::KingdomsOrder& piece, uint32_t bits) {
        return orders::sim_mark_unless_script_bit(actor, piece, bits);
    };
    hooks.clear_weapon_busy = [](void* owner, KingdomsUnit& actor, uint8_t slot) {
        sim::combat::sim_clear_weapon_busy(actor, slot, {owner, clear_target});
    };
    hooks.motion_word = [](void* owner, uint32_t ref) {
        return match(owner).motions.at(ref - 1).flags;
    };
    hooks.emit_burst = [](void* owner, uint32_t machine, int32_t direction, int32_t sequence) {
        emit_build_effect(owner, machine, direction, sequence);
    };
    hooks.store_decompose_time = [](void*, sim::features::FeatureAnimation& anim, uint32_t time) {
        anim.decompose_time = time;
    };
    hooks.send_feature = [](void* owner, KingdomsUnit& actor, const int32_t* point) {
        (void)sim::features::net_send_map_tile_followup(
            match(owner).feature_events, actor, order_cell_point(point)
        );
    };
    hooks.nearest_reclaim = [](void* owner,
                               KingdomsUnit& actor,
                               const int32_t* minimum,
                               const int32_t* maximum,
                               int32_t* out) {
        sim::map::CellPoint found{};
        const auto hit = nearest_feature(
            owner, actor, order_cell_point(minimum), order_cell_point(maximum), found
        );
        if (hit)
            std::memcpy(out, &found, sizeof found);
        return hit;
    };
    return env;
}

/// The features, flight and goals of a flyer that clears one feature.
sim::features::FeatureReclaimEnv flying_reclaim(Setup& state, KingdomsUnit& unit) {
    sim::features::FeatureReclaimEnv env{state.feature_events};
    if (unit.motion) {
        env.links = flight_links(&state, unit);
        env.motion = &state.motions.at(unit.motion - 1);
    }
    env.classes = state.walk.world.motion;
    env.flight = state.walk.world.ground;
    env.goal = point_links();
    env.activity = state.activity;
    env.queue = state.order_queue.hooks;
    env.goals = &state.goal_store;
    env.hooks = {&state, unit_chatter, emit_build_effect};
    return env;
}

} // namespace

namespace match_calls {

int32_t feature_order(
    Setup& state,
    KingdomsUnit& unit,
    sim::orders::KingdomsOrder& order,
    uint32_t flags,
    FeatureAction action
) {
    namespace orders = sim::orders;
    const auto& definition = *unit_definition(&state, unit);
    switch (action) {
    case FeatureAction::reclaim: {
        auto env = ground_reclaim(state);
        // The order table names this step Reclaim.
        return orders::sim_order_resurrect(env, state.game, unit, definition, order, flags);
    }
    case FeatureAction::reclaim_area: {
        auto env = ground_reclaim(state);
        return orders::sim_order_reclaim(env, unit, definition, order, flags);
    }
    case FeatureAction::flying_reclaim: {
        auto env = flying_reclaim(state, unit);
        return sim::features::sim_order_reclaim_feature(unit, definition, order, flags, env);
    }
    case FeatureAction::flying_reclaim_area: {
        auto hooks = state.named_build;
        hooks.begin_flight = begin_order_flight;
        hooks.search_area = nearest_feature;
        return orders::sim_order_vtol_reclaim(
            unit, order, flags, state.order_queue, state.plots, hooks
        );
    }
    }
    records::not_implemented("feature order");
}

} // namespace match_calls

} // namespace oa::kingdoms::app
