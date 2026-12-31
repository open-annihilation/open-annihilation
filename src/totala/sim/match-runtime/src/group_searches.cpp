// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The match's side of pathing.tadr: who its units are, when their searches
// run and what a save keeps of them. The searches themselves are
// ground-orders' group_searches.hpp.

#include "tick_internal.hpp"

#include "oa/sim/ground_orders/group_searches.hpp"

#include <algorithm>
#include <cstdint>

namespace oa::sim::match_runtime {

void Match::keep_group_searches() {
    if (!rules().pathing.tadr.enabled)
        return;
    // The most cells a searching unit's rectangle covers: its own footprint,
    // its class's and one more, on each axis.
    uint32_t widest = 0, deepest = 0;
    for (const auto& type : input_.fields)
        if (type.runtime_metadata) {
            widest = std::max(
                widest,
                static_cast<uint32_t>(std::max<int32_t>(type.runtime_metadata->footprint_x, 0))
            );
            deepest = std::max(
                deepest,
                static_cast<uint32_t>(std::max<int32_t>(type.runtime_metadata->footprint_z, 0))
            );
        }
    group_searches_ = std::make_unique<sim::ground_orders::GroupSearches>();
    group_searches_->allocate(
        static_cast<uint32_t>(slots_.size()),
        input_.map.attribute_width,
        input_.map.attribute_height,
        (2 * widest + 1) * (2 * deepest + 1)
    );
    // Saved with the match and left out of the shared digest: only the
    // machine that plays a unit searches for it.
    const RuleStateTable turns{
        "group-search-turns",
        group_searches_.get(),
        [](void* context) {
            return static_cast<sim::ground_orders::GroupSearches*>(context)->turn_bytes();
        },
        [](void* context, std::span<const uint8_t> bytes) {
            return static_cast<sim::ground_orders::GroupSearches*>(context)->restore_turns(bytes);
        },
        false
    };
    const RuleStateTable routes{
        "group-search-routes",
        group_searches_.get(),
        [](void* context) {
            return static_cast<sim::ground_orders::GroupSearches*>(context)->route_bytes();
        },
        [](void* context, std::span<const uint8_t> bytes) {
            return static_cast<sim::ground_orders::GroupSearches*>(context)->restore_routes(bytes);
        },
        false
    };
    if (!add_rule_state(rule_state_, turns) || !add_rule_state(rule_state_, routes))
        fault_.note("the group searches cannot be kept");
}

sim::ground_orders::GroupSearchAccess Match::group_search_access() noexcept {
    sim::ground_orders::GroupSearchAccess access;
    access.context = this;
    access.unit = [](void* context, uint32_t index, sim::ground_orders::GroupSearchUnit& out) {
        auto& match = *static_cast<Match*>(context);
        if (index >= match.slots_.size())
            return false;
        auto& slot = match.slots_[index];
        auto* runtime = match.ground_runtime(static_cast<uint16_t>(index));
        if (!slot.unit || !runtime || runtime->mirrored_driver || !runtime->movement_class)
            return false;
        auto* klass = match.movement_class_map(runtime->movement_class);
        const auto& record = slot.unit->record;
        const auto player = record.owner_index;
        out.unit = slot.unit;
        out.navigation = &runtime->navigation;
        out.map = klass ? &*klass->map : nullptr;
        out.changed_tick = &match.spatial_units_[index].object_tick;
        out.generation = match.bridge_->runtime(slot).instance_generation;
        out.speed = runtime->geometry.type.maximum_speed;
        out.player = player;
        out.blocked = (runtime->movement.flags & sim::unit_movement::collision_blocked) != 0;
        out.searches =
            record.type_index != 0 && player < match.simulation_.players.size() &&
            sim::simulation_state::player_slot_active(player, match.simulation_.players[player]);
        return true;
    };
    access.others = [](
                        void* context, uint32_t index, const sim::ground_orders::MovementMap& map
                    ) -> std::span<const sim::ground_orders::OccupancyChange> {
        auto& match = *static_cast<Match*>(context);
        match.gather_occupancy(index, map);
        return match.occupancy_feed_;
    };
    access.publish =
        [](void* context, uint32_t index, std::span<const sim::ground_orders::RoutePoint> route) {
            auto& match = *static_cast<Match*>(context);
            match.publish_search_route(match.slots_[index], route);
        };
    return access;
}

void Match::advance_group_searches() {
    group_searches_->choose(
        group_search_access(),
        simulation_.tick,
        search_.jobs.base_heuristic,
        input_.viewpoint_player
    );
    group_searches_->search(
        search_.worker, sight_.player_bits, spatial_.terrain_width, spatial_.terrain_height
    );
}

void Match::finish_group_searches() {
    if (group_searches_)
        group_searches_->finish(group_search_access());
}

void Match::group_search_goal_changes(
    sim::ground_orders::UnitView& unit, const sim::ground_orders::Goal* next
) {
    if (group_searches_)
        group_searches_->goal_changes(
            group_search_access(), unit.state.record.id, unit.navigation, next, simulation_.tick
        );
}

} // namespace oa::sim::match_runtime
