// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Feature definitions, mission placement, reclaim orders and sacred sites.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/core/battle.hpp"
#include "oa/kingdoms/sim/core/commands.hpp"
#include "oa/kingdoms/sim/features/events.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/footprint.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"
#include "oa/kingdoms/sim/movement/path_grids.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"
#include "oa/kingdoms/sim/orders/placement.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::features {

/// Resolves the match's definition storage and the files consulted on a miss.
/// The owner keeps the span current when loading grows the table. Only
/// game.feature_def_count entries are live. A link can name 65535 entries
/// because the remaining word denotes a missing feature.
struct FeatureTable {
    KingdomsGame& game;
    std::span<KingdomsFeature> definitions{};
    void* context{};
    /// Searches the feature files in order and appends the named definition,
    /// updating the match count. Returns its index or the missing word. An
    /// unset function ends the program on a miss.
    uint16_t (*load)(void*, const char*){};
};

#pragma pack(push, 1)

/// A named feature and its map cell from the mission.
struct MissionFeature {
    char name[OA_KINGDOMS_FEATURE_NAME_BYTES]{};
    int32_t x{};
    int32_t z{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(MissionFeature, 0x88);
OA_ASSERT_OFFSET(MissionFeature, name, 0);
OA_ASSERT_OFFSET(MissionFeature, x, 0x80);
OA_ASSERT_OFFSET(MissionFeature, z, 0x84);

/// Command text supplied by the console.
struct FeaturePlacementHooks {
    void* context{};
    /// Reads a token from the command object, returning the fallback when
    /// the index is outside it. An unset function ends a placement command.
    const char* (*token)(void*, const core::commands::ConsoleCommand&, int32_t, const char*){};
};

/// Finds the first loaded feature with a matching name, ignoring ASCII case.
///
/// @param table live match definitions in load order
/// @param name terminated feature name
/// @return the index or OA_KINGDOMS_NO_FEATURE if absent
[[nodiscard]] uint16_t sim_find_feature_def(const FeatureTable& table, const char* name) noexcept;

/// Loads a feature only when its name is missing from the match.
///
/// @param[in,out] table definitions and the file search to extend them
/// @param name terminated feature name
/// @return the existing or newly loaded index, or OA_KINGDOMS_NO_FEATURE on failure
[[nodiscard]] uint16_t sim_ensure_feature_def(FeatureTable& table, const char* name) noexcept;

/// Places the named feature under the cursor if its definition is loaded.
///
/// @param table definitions and map dimensions
/// @param command console command with the feature name as its first argument
/// @param cursor signed map cell under the mouse
/// @param[in,out] objects match plots and placement state
/// @param hooks command token reader
/// @quirk An off-map cursor passes a null plot to placement.
void sim_command_place_feature(
    const FeatureTable& table,
    const core::commands::ConsoleCommand& command,
    map::CellIndex cursor,
    FeatureObjects& objects,
    const FeaturePlacementHooks& hooks
);

/// Places named mission features in order, centring only model footprints.
///
/// @param[in,out] table definitions and map dimensions
/// @param rows mission entries in file order
/// @param count signed mission feature count
/// @param[in,out] objects match plots and placement state
/// @param[in,out] progress loading percentage, updated only for resolved names
/// @quirk An off-map cell still advances progress. Skipped rows count toward
///        the percentage at the next resolved name.
void sim_place_mission_features(
    FeatureTable& table,
    std::span<const MissionFeature> rows,
    int32_t count,
    FeatureObjects& objects,
    uint8_t& progress
);

/// The definition files searched for a feature's replacements.
struct FeatureWreckHooks {
    void* context{};
    /// Selects the named feature in the first file that contains it and returns
    /// that reader's selected block. A missing hook ends the program.
    oa_ref32 (*select)(void*, const KingdomsFeature&){};
    /// Reads a key from the selected block, the object for both reads. Writes
    /// the terminated text into the supplied space and returns 1, or writes
    /// the fallback and returns 0. A missing hook ends the program.
    int32_t (*read)(void*, oa_ref32, std::span<char>, const char*, const char*){};
};

/// Resolves the dead and burnt replacements and marks lasting obstacles.
///
/// A feature stops decaying if it or any replacement is both blocking and
/// indestructible. Each search visits the dead link before the burnt link.
///
/// @param[in,out] table definitions, including any added while reading links
/// @param[in,out] wreck_percent load progress, unchanged for an empty table
/// @param[out] pending search space, one word per distinct definition reachable
///        from a single feature, at most one per nonempty 16-bit index
/// @param hooks definition file selection and string reads
void sim_link_feature_wrecks(
    FeatureTable& table,
    uint8_t& wreck_percent,
    std::span<uint16_t> pending,
    const FeatureWreckHooks& hooks
) noexcept;

/// Group numbers for one start or sacred site. An absent point has number -1.
struct ShoreGroups {
    int32_t centre{};
    int32_t directions[movement::path_shore_slots]{};
};

/// Resolved index lists for one movement class. Every list needs one entry
/// per sample. There are ten starts and at most one sacred site per map cell.
/// The owner supplies one row per site, each with all its shore directions.
struct ShoreClusters {
    uint32_t centre_count{};
    uint32_t shore_count{};
    ShoreGroups starts[movement::path_start_count]{};
    std::span<ShoreGroups> sites{};
    std::size_t site_count{};
};

/// Finds the closest sacred site that accepts the unit's footprint.
///
/// @param def unit type whose footprint is centred at the starting point
/// @param yard row-major yard bytes for a building, otherwise null
/// @param origin starting position in 16.16 world units
/// @param radius inclusive distance limit in whole world units
/// @param[out] cell packed tile, x then z, unchanged on failure
/// @param sites placed sacred sites in map order
/// @param world match, plots, feature definitions and occupants
/// @param hooks operations for testing the yard
/// @return 1 for an accepted site, otherwise 0
/// @quirk Distances truncate to whole units before comparison. A tie keeps
///        the earlier site. A zero radius never improves the initial distance.
[[nodiscard]] uint8_t sim_nearest_open_feature(
    const KingdomsUnitDef& def,
    const uint8_t* yard,
    const map::CellPoint& origin,
    int32_t radius,
    uint32_t& cell,
    std::span<const movement::PathShoreSample> sites,
    const map::MapWorld& world,
    const map::FootprintHooks& hooks
);

/// Numbers reachable groups of starts and sacred sites for one movement class.
///
/// The centres and the shoreline points get separate numbering, starting at
/// one. Each group starts at the first unassigned point, starts before sites,
/// and absorbs every remaining point reachable directly from that point.
///
/// @param yard movement class path grid
/// @param starts the ten start position samples
/// @param sites placed sacred sites in map order
/// @param world match, plots and feature definitions
/// @param[in,out] groups class lists to reset and fill, with room for all sites
/// @param[out] border scratch for one rectangle border, at most orders::k_placement_cell_limit cells
/// @quirk A shore direction is absent when its column alone is all ones.
void sim_cluster_shore_records(
    const orders::YardGrid& yard,
    std::span<const movement::PathShoreSample, movement::path_start_count> starts,
    std::span<const movement::PathShoreSample> sites,
    const map::MapWorld& world,
    ShoreClusters& groups,
    std::span<uint32_t> border
);

/// Sends a chat message or a particle effect. Each missing call ends the match
/// and names the operation when the corresponding path reaches it.
struct FeatureReclaimHooks {
    void* context{};

    /// Posts a message for the local unit. Both arguments are read only.
    void (*say)(void* context, KingdomsUnit& unit, const char* key){};
    /// Emits a burst on the unit's script machine, with default size and effect.
    void (*burst)(void* context, oa_ref32 machine, int32_t size, int32_t effect){};
};

/// Match records and calls needed by a flying unit reclaiming a feature.
/// The goal store holds one slot per order, including space for the new
/// goal before the previous goal is released.
struct FeatureReclaimEnv {
    FeatureEvents& events;
    movement::Motion* motion{};
    movement::UnitLinks links{};
    movement::ClassMotionHooks classes{};
    movement::GroundHooks flight{};
    movement::GoalHooks goal{};
    orders::IssueOrderHooks activity{};
    orders::OrderQueueHooks queue{};
    orders::GoalStore* goals{};
    FeatureReclaimHooks hooks{};
};

/// Advances a flyer reclaiming a feature, including its approach and repeated passes.
///
/// The approach sets a radius of twice the build distance. Each pass draws
/// two heading offsets followed by two distance offsets. The hold sleeps
/// for two ticks and refreshes the feature's lifetime while the count lasts.
///
/// @param[in,out] unit flyer performing the order
/// @param definition flyer's type, for its abilities and build distance
/// @param[in,out] order target position, state, pieces and countdown
/// @param command order flags for cancellation and interrupted approach
/// @param[in,out] env map, animations, flight records, goal store and effects
/// @return 1 to advance, 4 to repeat, 5 to finish, 7 for an unsupported state or unit,
///         or 8 when interrupted or the feature is unavailable
/// @quirk An interrupted approach returns without clearing the activity.
[[nodiscard]] int32_t sim_order_reclaim_feature(
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    orders::KingdomsOrder& order,
    uint32_t command,
    FeatureReclaimEnv& env
);

} // namespace oa::kingdoms::sim::features
