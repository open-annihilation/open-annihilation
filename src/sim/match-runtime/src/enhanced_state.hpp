// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/sim/match_runtime.hpp"
#include "oa/sim/match_runtime/enhanced_counters.hpp"
#include "oa/sim/unit_movement/local_flow.hpp"
#include "oa/sim/ground_orders/shared_routes.hpp"
#include "static_passability_memo.hpp"
#include "order_ownership.hpp"
#include "ai_retarget.hpp"

namespace oa::sim::match_runtime {

/// Tells whether a feature set builds shared routes.
///
/// @param features the match's Enhanced Mode features
/// @return true when the set holds routes_fine_regions
[[nodiscard]] constexpr bool
builds_shared_routes(data::enhanced_mode::FeatureSet features) noexcept {
    return features.has(data::enhanced_mode::Feature::routes_fine_regions);
}

/// Ticks a ground unit stands still before settled_units_block makes it a
/// wall for routes: five seconds.
inline constexpr uint32_t settled_unit_ticks = 150;

/// Map pixels across and down within which a unit stands at the nearest
/// point of its own ground, for nearest_ground_stops: one coarse node.
inline constexpr int32_t nearest_ground_reach = 32;
/// The same for a unit held up by traffic there: four coarse nodes.
inline constexpr int32_t nearest_ground_blocked_reach = 128;

/// Tells whether a feature set makes units standing still block routes.
///
/// @param features the match's Enhanced Mode features
/// @return true when the set holds settled_units_block
[[nodiscard]] constexpr bool
settled_units_block(data::enhanced_mode::FeatureSet features) noexcept {
    return features.has(data::enhanced_mode::Feature::settled_units_block);
}

/// Returns the tick before which a ground unit last moved to block routes.
///
/// @param tick the current tick
/// @return settled_unit_ticks before it, or 0 before then
[[nodiscard]] constexpr uint32_t settled_before_tick(uint32_t tick) noexcept {
    return tick > settled_unit_ticks ? tick - settled_unit_ticks : 0;
}

/// Tells whether a feature set indexes its target, sighting and order
/// searches.
///
/// @param features the match's Enhanced Mode features
/// @return true when the set holds exact_indexed_searches
[[nodiscard]] constexpr bool indexes_searches(data::enhanced_mode::FeatureSet features) noexcept {
    return features.has(data::enhanced_mode::Feature::exact_indexed_searches);
}

/// Each participant's own live ground units at each coarse node of the shared
/// routes, the counts their fields go round. Counted from unit state when a
/// field first asks in an advance_path_search call, so a load pass and a
/// regular pass at the same tick count the same; never saved or hashed.
struct CrowdCounts {
    /// Marks a player slot with no grid.
    static constexpr uint8_t no_grid = 0xff;
    /// The most units a node's count holds; more are counted as this many.
    static constexpr uint8_t max_count = 0xff;

    uint32_t columns{}, rows{}; ///< coarse nodes, one every two map cells
    /// Each player slot's grid in `units`, or no_grid for a slot that owns
    /// no unit slots.
    std::array<uint8_t, OA_PLAYER_COUNT> grid_of{};
    /// Units at each node, row by row, one grid after another.
    std::unique_ptr<uint8_t[]> units{};
    size_t grids{};
    /// Whether this advance_path_search call has counted them.
    bool counted{};
};

/// Preallocated v2 navigation and query storage, outside packed world records.
struct Match::EnhancedState {
    /// Advances bounded target-loss checks before a built-in controller runs.
    ///
    /// @param[in,out] match the match and its canonical computer tasks
    /// @param player the built-in controller about to run
    void prepare_ai_retarget(Match& match, uint8_t player);

    /// Refreshes lost cohort attacks without recruiting or moving strike deadlines.
    ///
    /// @param[in,out] match the match and its canonical strike orders
    /// @param player the built-in controller that just ran
    void refresh_ai_cohort_targets(Match& match, uint8_t player);

    /// Retains a strike target issued within the built-in controller scope.
    ///
    /// @param[in,out] match the match containing the source and target
    /// @param source the squad member receiving the attack
    /// @param target the live enemy target slot
    void remember_ai_attack(Match& match, uint16_t source, uint16_t target);

    /// Retains native strike deadlines after the built-in controller dispatches.
    ///
    /// @param match the match containing the computer tasks
    /// @param player the built-in controller that finished
    void capture_ai_retarget(Match& match, uint8_t player);

    /// Counts each participant's live ground units, those with movement
    /// state, a type that cannot fly and no transport, at the coarse node
    /// ((cell_x + 1) / 2, (cell_z + 1) / 2) of their cell.
    ///
    /// @param match the match whose units are counted
    void count_crowds(const Match& match) noexcept;

    EnhancedCounters counters{};
    sim::unit_movement::LocalFlowCounters local_flow_counters{};
    std::unique_ptr<sim::unit_movement::LocalFlowHead[]> local_flow_heads{};
    std::unique_ptr<uint8_t[]> local_flow_save_bytes{};
    std::unique_ptr<uint8_t[]> local_flow_progress_bytes{};
    std::unique_ptr<uint32_t[]> local_flow_progress_at_tick_start{};
    uint32_t local_flow_progress_snapshot_tick{};
    bool local_flow_progress_snapshot_valid{};
    size_t unit_count{};
    std::unique_ptr<uint16_t[]> target_query_slots{}, target_query_extras{};
    size_t target_query_extra_count{};
    uint32_t target_query_extras_tick{};
    bool target_query_extras_valid{};
    std::unique_ptr<sim::ground_orders::FlowCache> shared_routes{};
    /// The units the shared fields go round; no grids without a crowd weight.
    CrowdCounts crowd_counts{};
    uint32_t shared_static_revision{};
    std::array<uint8_t, 4> shared_static_revision_bytes{};
    std::unique_ptr<uint8_t[]> target_sighting_membership{};
    std::array<bool, OA_PLAYER_COUNT> target_sighting_membership_valid{};
    std::array<uint8_t, 5> shared_route_scan_state{};
    bool air_goal_cleanup_required{};
    std::unique_ptr<StaticPassabilityMemo> static_passability_memo{};
    std::unique_ptr<OrderOwnershipIndex> order_ownership{};
    AiRetargetState ai_retarget{};
};

} // namespace oa::sim::match_runtime
