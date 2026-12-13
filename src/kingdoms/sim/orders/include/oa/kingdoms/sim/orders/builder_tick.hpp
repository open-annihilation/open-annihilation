// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Choosing a builder squad, rolling its budgets, and ticking one builder.
#pragma once

#include "oa/kingdoms/sim/orders/builder_squads.hpp"

#include "oa/base/layout.h"

#include <array>
#include <cstddef>
#include <cstdint>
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

static_assert(sizeof(BuildSite) == 101);
static_assert(alignof(BuildSite) == 1);
static_assert(offsetof(BuildSite, cell) == 1);
static_assert(offsetof(BuildSite, carried) == 5);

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

/// Quotas and budgets beside the squad roster.
///
/// The squad roster is the first member, so a helper's squad pointer is this
/// object. The roster is the unit list. The mode, the site id, the four
/// quotas and the three budgets sit after it.
struct BuilderState {
    Squad squad{};
    /// 1 uses the wider quota draw. Any other value uses the narrow draw.
    int32_t mode{};
    /// 0 is no site. A positive value is one past a primary index. A negative
    /// value is the ones' complement of an alternate index.
    int32_t site_id{};
    int32_t quota_cat2{};
    int32_t quota_cat4{};
    int32_t quota_cat5{};
    int32_t quota_cat6{};
    int32_t budget_cat4{};
    int32_t budget_cat5{};
    int32_t budget_cat6{};
};

static_assert(offsetof(BuilderState, squad) == 0);

/// The builder object. The helper is first so a group slot can point at it.
struct BuilderSquad {
    SquadHelper helper{};
    /// Simulation tick on which this builder next wakes.
    int32_t next_wake{};
};

/// State reached from a squad helper. The squad pointer is the state object.
[[nodiscard]] inline BuilderState& builder_state(SquadHelper& helper) noexcept {
    return *reinterpret_cast<BuilderState*>(helper.squad);
}

/// State reached from a read-only squad helper.
[[nodiscard]] inline const BuilderState& builder_state(const SquadHelper& helper) noexcept {
    return *reinterpret_cast<const BuilderState*>(helper.squad);
}

/// Site-pointer lists the motion hook returns.
///
/// The primary pair precedes the alternate pair. A null begin means that
/// list is empty. A 64-bit pointer does not fit a four-byte list slot, so
/// these fields are native pointers in that order.
struct MotionSiteLists {
    const void** primary_begin{};
    const void** primary_end{};
    const void** alternate_begin{};
    const void** alternate_end{};
};

static_assert(offsetof(MotionSiteLists, primary_begin) < offsetof(MotionSiteLists, primary_end));
static_assert(offsetof(MotionSiteLists, primary_end) < offsetof(MotionSiteLists, alternate_begin));
static_assert(
    offsetof(MotionSiteLists, alternate_begin) < offsetof(MotionSiteLists, alternate_end)
);

/// Record the sorted insert fills. The mark is the high byte of the gather
/// threshold. Then the accepted range: begin, end, and cap.
struct SortedInsert {
    uint8_t mark{};
    KingdomsUnit** begin{};
    KingdomsUnit** end{};
    KingdomsUnit** cap{};
};

static_assert(offsetof(SortedInsert, mark) < offsetof(SortedInsert, begin));
static_assert(offsetof(SortedInsert, begin) < offsetof(SortedInsert, end));
static_assert(offsetof(SortedInsert, end) < offsetof(SortedInsert, cap));

/// Calls these routines make. An unset call ends the program and names the hook.
///
/// `squad` holds the calls the squad routines already declare. The shared
/// random generator is an argument, not a hook.
struct BuilderTickHooks {
    BuilderSquadHooks squad{};

    /// Low byte. Writes the 16.16 position when that byte is nonzero.
    /// The builder's own anchor is `sim_squad_anchor_position`.
    uint8_t (*squad_anchor)(void* context, SquadHelper& squad, int32_t position[3]){};

    /// Low byte. Writes one dword through `out`. `mode` is 0 or 2 here.
    /// The object is the squad.
    uint8_t (*build_search_radius)(void* context, SquadHelper& squad, int32_t mode, int32_t* out){};

    /// Whole register. One argument, the spacing mode.
    int32_t (*build_spacing_scaled)(void* context, int32_t mode){};

    /// Whole register. The argument is the seat index, zero-extended from a byte.
    int32_t (*player_build_count)(void* context, uint8_t seat_index){};

    /// Low byte. The side byte, the 16.16 position, and the radius dword.
    uint8_t (*unit_inside_radius)(
        void* context, uint8_t side, const int32_t position[3], int32_t radius
    ){};

    /// Byte 0x10 of the named record. Called twice, on the node list plus 4.
    /// A result of 1 or of 2 skips the build.
    uint8_t (*named_record_mark)(void* context, const KingdomsUnit& unit){};

    /// Drops order pieces. The second argument is 0.
    void (*drop_order_pieces)(void* context, KingdomsUnit& unit, int32_t which){};

    /// Pointer to a dword on the squad. Index 0 is the site id. An index
    /// outside 0..7 is read as 0. The caller reads the dword.
    int32_t* (*order_dword_slot)(void* context, SquadHelper& squad, int32_t index){};

    /// Issues a building. The flag is the low byte only.
    void (*issue_building_build)(
        void* context, BuilderSquad& self, KingdomsUnit& unit, uint8_t flag
    ){};

    /// Seeks a build site. The flag is the low byte only.
    void (*seek_build_site)(void* context, BuilderSquad& self, KingdomsUnit& unit, uint8_t flag){};

    /// Gates a structure that already has a build list.
    void (*gate_building_build)(void* context, BuilderSquad& self, KingdomsUnit& unit){};

    /// First empty odd squad slot, or 0.
    int32_t (*open_builder_slot)(void* context, const SquadGroup& group){};

    /// First empty high squad slot, or 0.
    int32_t (*find_empty_high_slot)(void* context, const SquadGroup& group){};

    /// First empty order slot, or 0.
    int32_t (*find_empty_order_slot)(void* context, const SquadGroup& group){};

    /// Object at motion plus 4, or null when that pointer is null.
    /// Must be set when the unit's motion reference is nonzero.
    const MotionSiteLists* (*motion_site_lists)(void* context, const KingdomsUnit& unit){};

    /// Fills `out` with the units it accepted. `out.mark` is already set.
    /// The spacing is the value `build_spacing_scaled` returned. The zero
    /// argument is the constant 0.
    void (*insert_sorted)(
        void* context,
        uint8_t seat,
        const int32_t position[3],
        int32_t spacing,
        int32_t zero,
        SortedInsert& out
    ){};
};

/// Slot of the nearest squad whose anchor reaches `point`, or 0.
///
/// Walks slots 1 through 20. An empty unit list is skipped. When `minimum`
/// is above zero, a squad whose weapon sum is below that minimum is skipped.
/// The rank is the sum of the high halves of the two squared axis deltas.
/// A tie keeps the earlier slot. The first squad that answers is always kept.
[[nodiscard]] int32_t sim_nearest_squad_slot(
    const SquadGroup& group, const int32_t point[3], int32_t minimum, const BuilderTickHooks& hooks
);

/// Nearest other squad whose category-2 count is under quota, or 0.
///
/// The caller's own anchor must answer. Slots 1 through 20 are walked, and
/// the caller is skipped. The same high-half rank as `sim_nearest_squad_slot`
/// is used, and a tie keeps the earlier slot.
[[nodiscard]] int32_t
sim_nearest_under_quota_cat2(BuilderSquad& self, const BuilderTickHooks& hooks);

/// Nearest other squad whose category-4 count is under quota, or 0.
[[nodiscard]] int32_t
sim_nearest_under_quota_cat4(BuilderSquad& self, const BuilderTickHooks& hooks);

/// Nearest other squad whose category-5 count is under quota, or 0.
[[nodiscard]] int32_t
sim_nearest_under_quota_cat5(BuilderSquad& self, const BuilderTickHooks& hooks);

/// Moves up to `count` ready units of `category` onto `slot`.
///
/// A unit is ready when its health, widened as signed and compared as
/// unsigned, is at least three quarters of its maximum damage, and it matches
/// the category. Each pick is a bounded draw. A nonzero flag drops order
/// pieces first. A full temporary list ends the program and names
/// `builder_units`.
void sim_take_squad_units(
    BuilderSquad& self,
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
    BuilderSquad& self,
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
    BuilderSquad& self,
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
    BuilderSquad& self,
    int32_t slot,
    int32_t threshold,
    uint32_t& random_state,
    const BuildSiteTables& sites,
    const BuilderTickHooks& hooks
);

/// Rolls the three budgets, category 4 then 5 then 6.
void sim_roll_squad_budgets(BuilderSquad& self, KingdomsGame& game, uint32_t& random_state);

/// Rolls the category-4 budget from the largest rival unit limit.
///
/// The floor is 10. A seat counts when it is occupied, its status is 1, 2,
/// or 3, its index is not 10, and the viewer's alliance byte for that index
/// is 0. The largest limit strictly above the floor wins.
void sim_roll_cat4_budget(BuilderSquad& self, KingdomsGame& game, uint32_t& random_state);

/// Rolls the category-5 budget from its quota.
void sim_roll_cat5_budget(BuilderSquad& self, uint32_t& random_state);

/// Rolls the category-6 budget from its quota.
///
/// The middle gates are 20 and 3. The category-5 roll uses 10 and 2.
void sim_roll_cat6_budget(BuilderSquad& self, uint32_t& random_state);

/// Builds a builder squad and rolls its first budgets.
///
/// The group, the squad, and the group's mark are stored by the squad helper
/// initialiser. The wake is cleared. Mode 1 draws the wider quotas.
[[nodiscard]] BuilderSquad& sim_init_builder_squad(
    BuilderSquad& self,
    SquadGroup& group,
    BuilderState& state,
    KingdomsGame& game,
    uint32_t& random_state
);

/// Writes the squad's site as a world position, or the average when it has none.
///
/// The cell's signed halves are shifted left 20 and 0x80000 is added. X is
/// stored at `position[0]` and Z at `position[2]`. Y is left unchanged.
/// Returns 1 when a live site was loaded, and the average's low byte otherwise.
[[nodiscard]] uint8_t sim_squad_anchor_position(
    BuilderSquad& self,
    int32_t position[3],
    const BuildSiteTables& sites,
    const BuilderSquadHooks& hooks
);

/// Claims primary site `index` when it is live. Stores `index + 1`.
///
/// A negative index, an empty table, an index past the table, and a clear
/// live byte all return 0. Callers test the low byte.
[[nodiscard]] uint8_t
sim_claim_build_site(BuilderSquad& self, const BuildSiteSpan& sites, int32_t index) noexcept;

/// Claims alternate site `index` when it is live. Stores `-1 - index`.
[[nodiscard]] uint8_t
sim_claim_alt_build_site(BuilderSquad& self, const BuildSiteSpan& sites, int32_t index) noexcept;

/// Copies the claimed site's cell dword and returns 1 when the site is live.
///
/// A site id of 0 returns 0. A positive id reads the primary table at
/// `id - 1`. A negative id reads the alternate table at `-id - 1`.
[[nodiscard]] uint8_t sim_load_build_site(
    const BuilderSquad& self, const BuildSiteTables& sites, int32_t* out_cell
) noexcept;

} // namespace oa::kingdoms::sim::orders
