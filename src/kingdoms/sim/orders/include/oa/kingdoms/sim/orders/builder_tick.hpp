// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad, rolling its budgets, and ticking one builder.
#pragma once

#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/builder_squads.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> builder_tick_not_implemented = {};

/// Units one squad list can hold. Ten seats times the 500-unit modulus.
inline constexpr int32_t k_builder_unit_limit = 10 * 500;

/// One build site. The live byte is first. The next four bytes are the cell,
/// little-endian, x then z, each a signed 16-bit cell coordinate.
struct BuildSite {
    uint8_t live{};
    uint8_t cell[4]{};
    uint8_t carried[96]{};
};

OA_ASSERT_SIZE(BuildSite, 101);
OA_ASSERT_OFFSET(BuildSite, live, 0);
static_assert(alignof(BuildSite) == 1);
OA_ASSERT_OFFSET(BuildSite, cell, 1);
OA_ASSERT_OFFSET(BuildSite, carried, 5);

/// A table of build sites. A null begin is an empty table.
struct BuildSiteSpan {
    const BuildSite* begin{};
    const BuildSite* end{};
};

/// Both site tables the builder reads.
struct BuildSiteTables {
    BuildSiteSpan primary{};
    BuildSiteSpan alternate{};
};

/// Resolved ranges of movement-class site references. The movement owner
/// supplies each span in table order. Identical references name the same site.
struct MotionSiteLists {
    std::span<const oa_ref32> primary{};
    std::span<const oa_ref32> alternate{};
};

/// Scratch for one gather. The caller supplies storage for up to
/// k_nearby_unit_limit units. The mark is the high byte of the threshold.
struct BuilderGather {
    uint8_t mark{};
    NearbyUnitList accepted{};
};

/// Calls and storage for one builder tick. Missing bindings end the program.
///
/// The binder selects build.squad_position by squad kind. A builder uses
/// sim_squad_anchor_position. The low byte indicates a valid position.
struct BuilderTickHooks {
    BuilderSquadHooks squad{};
    BuildSiteHooks build{};
    BuilderGather* gather{};

    /// Movement resolves the unit's movement class, or null for no class.
    const MotionSiteLists* (*motion_site_lists)(void* context, const KingdomsUnit& unit){};
};

/// Largest occupied rival's unit limit, with a minimum of ten.
/// The viewer comes from the squad table.
[[nodiscard]] int32_t builder_rival_limit(const KingdomsPlayer& viewer, const KingdomsGame& game);

/// Slot of the nearest squad whose anchor reaches `point`, or 0.
///
/// Walks slots 1 through 20. An empty unit list is skipped. When `minimum`
/// is above zero, a squad whose weapon sum is below that minimum is skipped.
/// The rank is the sum of the high halves of the two squared axis deltas.
/// A tie keeps the earlier slot. The first squad that answers is always kept.
[[nodiscard]] int32_t sim_nearest_squad_slot(
    const BuildSquadTable& group,
    const int32_t point[3],
    int32_t minimum,
    const BuilderTickHooks& hooks
);

/// Nearest other squad whose category-2 count is under quota, or 0.
///
/// The caller's own anchor must answer. Slots 1 through 20 are walked, and
/// the caller is skipped. The same high-half rank as `sim_nearest_squad_slot`
/// is used, and a tie keeps the earlier slot.
[[nodiscard]] int32_t sim_nearest_under_quota_cat2(BuildSquad& self, const BuilderTickHooks& hooks);

/// Nearest other squad whose category-4 count is under quota, or 0.
[[nodiscard]] int32_t sim_nearest_under_quota_cat4(BuildSquad& self, const BuilderTickHooks& hooks);

/// Nearest other squad whose category-5 count is under quota, or 0.
[[nodiscard]] int32_t sim_nearest_under_quota_cat5(BuildSquad& self, const BuilderTickHooks& hooks);

/// Moves up to `count` ready units of `category` onto `slot`.
///
/// A unit is ready when its health, widened as signed and compared as
/// unsigned, is at least three quarters of its maximum damage, and it matches
/// the category. Each pick is a bounded draw. A nonzero flag drops order
/// pieces first. A full temporary list ends the program and names
/// `builder_units`.
void sim_take_squad_units(
    BuildSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuilderTickHooks& hooks
);

/// Moves up to `count` ready units when the destination shares a site.
///
/// Returns at once unless this squad and the squad in `slot` both have a
/// nonzero site id. A unit whose motion has no site object is moved. A unit
/// whose site lists do not match the two site tables ends the call. Differing
/// indexed site pointers skip that unit and still consume one from `count`.
void sim_stage_squad_units(
    BuildSquad& self,
    int32_t slot,
    int32_t count,
    int32_t category,
    uint8_t flag,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
);

/// One builder tick.
///
/// Stores the next wake, clears a site the loader rejects, and walks the
/// squad's units. A build amount of zero or a value that is not a number
/// passes the walk. Later, surplus counts donate or take units.
/// @param random_state shared generator
void sim_tick_builder(
    BuildSquad& self,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
);

/// Picks one ready unit and the nearest free alternate site.
///
/// Returns 1 after assigning the unit to `slot` and claiming that site on
/// the squad in `slot`. Returns 0 when no unit or no site is kept, or when
/// three times the inserted count is above `threshold`. A tie in the
/// truncated distance keeps the later site.
/// @param threshold full dword. Its high byte is the insert mark.
[[nodiscard]] uint8_t sim_gather_build_candidates(
    BuildSquad& self,
    int32_t slot,
    int32_t threshold,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
);

/// Rolls the three budgets, category 4 then 5 then 6.
void sim_roll_squad_budgets(
    BuildSquad& self, KingdomsGame& game, uint32_t& random_state, const BuilderTickHooks& hooks
);

/// Rolls the category-4 budget from the largest rival unit limit.
///
/// The floor is 10. A seat counts when it is occupied, its status is 1, 2,
/// or 3, its index is not 10, and the viewer's alliance byte for that index
/// is 0. The largest limit strictly above the floor wins.
void sim_roll_cat4_budget(
    BuildSquad& self, KingdomsGame& game, uint32_t& random_state, const BuilderTickHooks& hooks
);

/// Rolls the category-5 budget from its quota.
void sim_roll_cat5_budget(SquadState& state, uint32_t& random_state);

/// Rolls the category-6 budget from its quota.
///
/// The middle gates are 20 and 3. The category-5 roll uses 10 and 2.
void sim_roll_cat6_budget(SquadState& state, uint32_t& random_state);

/// Builds a builder squad and rolls its first budgets.
///
/// Stores the table and state links and the table's seat index. Clears the
/// wake. Squad 1 draws the wider quotas. The binder supplies the operations.
[[nodiscard]] BuildSquad& sim_init_builder_squad(
    BuildSquad& self,
    oa_ref32 table,
    oa_ref32 state_ref,
    KingdomsGame& game,
    uint32_t& random_state,
    const BuilderTickHooks& hooks
);

/// Writes the squad's site as a world position, or the average when it has none.
///
/// The cell's signed halves are shifted left 20 and 0x80000 is added. X is
/// stored at `position[0]` and Z at `position[2]`. Y is left unchanged.
/// Returns 1 when a site was loaded or the average succeeded, otherwise 0.
[[nodiscard]] uint8_t sim_squad_anchor_position(
    BuildSquad& self,
    int32_t position[3],
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
);

/// Claims primary site `index` when it is live. Stores `index + 1`.
///
/// A negative index, an empty table, an index past the table, and a clear
/// live byte all return 0. Callers test the low byte.
[[nodiscard]] uint8_t
sim_claim_build_site(SquadState& state, const BuildSiteSpan& sites, int32_t index) noexcept;

/// Claims alternate site `index` when it is live. Stores `-1 - index`.
[[nodiscard]] uint8_t
sim_claim_alt_build_site(SquadState& state, const BuildSiteSpan& sites, int32_t index) noexcept;

/// Copies the claimed site's cell dword and returns 1 when the site is live.
///
/// A site id of 0 returns 0. A positive id reads the primary table at
/// `id - 1`. A negative id reads the alternate table at `-id - 1`.
[[nodiscard]] uint8_t sim_load_build_site(
    const SquadState& state, const BuildSiteTables& sites, int32_t* out_cell
) noexcept;

} // namespace oa::kingdoms::sim::orders
