// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads, the gate that starts them, and the reaction to a nearby unit.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include "oa/kingdoms/sim/orders/build_sites.hpp"
#include "oa/kingdoms/sim/orders/ground_orders.hpp"

#include <array>
#include <span>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> builder_squads_not_implemented = {};

/// Size of the builder tick's resolved slot array, including slot zero.
inline constexpr int32_t k_squad_slot_count = squad_table_slot_count;

/// First slot searched for an empty squad.
inline constexpr int32_t k_squad_slot_first = 2;

/// Last slot searched for an empty squad.
inline constexpr int32_t k_squad_slot_last = 20;

/// Repair targets one collector will hold: ten seats times the 500-unit modulus.
inline constexpr int32_t k_repair_target_limit = 10 * 500;

/// Units remembered while a squad walk pulls builders back. Same bound as a squad list.
inline constexpr int32_t k_pull_back_limit = 10 * 500;

#pragma pack(push, 1)

/// Repair list. The caller provides space for up to ten seats of 500 units.
/// Positions count bytes and each entry holds one unit reference.
struct RepairTargetList {
    oa_ref32 storage{};
    oa_ref32 begin{};
    oa_ref32 end{};
    oa_ref32 limit{};
};

OA_ASSERT_SIZE(RepairTargetList, 0x10);
OA_ASSERT_OFFSET(RepairTargetList, storage, 0);
OA_ASSERT_OFFSET(RepairTargetList, begin, 4);
OA_ASSERT_OFFSET(RepairTargetList, end, 8);
OA_ASSERT_OFFSET(RepairTargetList, limit, 0xc);

/// The seat collecting repair targets and the unit offering to build.
struct RepairCollector {
    oa_ref32 operations{};
    oa_ref32 seat{};
    oa_ref32 targets{};
    oa_ref32 carrier{};
};

OA_ASSERT_SIZE(RepairCollector, 0x10);
OA_ASSERT_OFFSET(RepairCollector, operations, 0);
OA_ASSERT_OFFSET(RepairCollector, seat, 4);
OA_ASSERT_OFFSET(RepairCollector, targets, 8);
OA_ASSERT_OFFSET(RepairCollector, carrier, 0xc);

/// Motion fields through the speed word. A zero movement class skips the probe.
struct MotionView {
    oa_ref32 navigator{};
    oa_ref32 gate{};
    uint8_t carried[0x18]{};
    int32_t yard{};
};

OA_ASSERT_SIZE(MotionView, 0x24);
OA_ASSERT_OFFSET(MotionView, navigator, 0);
OA_ASSERT_OFFSET(MotionView, gate, 4);
OA_ASSERT_OFFSET(MotionView, carried, 8);
OA_ASSERT_OFFSET(MotionView, yard, 0x20);

#pragma pack(pop)

/// Readiness inputs from two different settings objects.
struct ActivateReadiness {
    uint8_t secondary{};
    uint8_t primary{};
};

/// Inclusive range of a seat's units. Empty when `end` is before `begin`.
using UnitRange = oa::kingdoms::sim::map::UnitWindow;

/// Calls these routines make. An unset call ends the program and names the hook.
struct BuilderSquadHooks {
    void* context{};
    SquadLinks links{};
    OrderQueueEnv* queue{};
    OrderPieceEnv* pieces{};
    std::span<const map::MapPlot> plots{};
    uint8_t sea_level{};

    /// The unit owner's build list when a builder is limited to listed types.
    std::span<const int16_t> (*build_ids)(void*, const KingdomsUnitDef&){};

    /// The collector's list and its caller-owned array, starting at the list's begin.
    RepairTargetList* (*repair_list)(void*, oa_ref32){};
    std::span<oa_ref32> (*repair_storage)(void*, oa_ref32){};

    /// Resolve a definition's category reference to its full table.
    CategoryTable (*category_table)(void*, oa_ref32){};

    /// Definition of a unit. Must be set when a routine reads the definition.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Weapon in a live slot. Must be set when a routine reads that slot's weapon.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// Weapon named by a definition slot, or null when that slot is empty.
    const KingdomsWeapon* (*defined_weapon)(
        void* context, const KingdomsUnitDef& definition, int32_t slot
    ){};

    /// Unit carrying this one, or null when it is not carried.
    KingdomsUnit* (*unit_carrier)(void* context, const KingdomsUnit& unit){};

    /// Seat that owns the unit.
    KingdomsPlayer* (*unit_owner)(void* context, const KingdomsUnit& unit){};

    /// Motion fields. Must be set when the motion reference is nonzero and a field is read.
    const MotionView* (*unit_motion)(void* context, const KingdomsUnit& unit){};

    /// The order named by a unit's current node.
    const KingdomsOrder* (*order_at)(void*, oa_ref32){};

    /// Inclusive unit array of the match.
    UnitRange (*unit_array)(void* context, const KingdomsGame& game){};

    /// Inclusive units of one seat.
    UnitRange (*seat_units)(void* context, const KingdomsPlayer& seat){};

    /// AI assigns the unit to the given signed squad index. An unchanged index
    /// does nothing. Dead and held units can only leave (index -1). Removal
    /// copies the last entry into the hole, leaving the entry past the new end
    /// untouched. The destination gains the unit and the unit stores its index.
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad_index){};

    /// Nonzero, and for the search a value above zero, keeps the unit.
    int32_t (*unit_worth)(void* context, const KingdomsUnit& unit){};

    /// Nonzero skips the extra pair of draws. The seat is the builder's seat.
    int32_t (*hud_interest)(void* context, const KingdomsPlayer* seat, const KingdomsUnit& unit){};

    /// Nonzero low byte accepts the placement. Called only when the motion gate is nonzero.
    uint8_t (*probe_placement)(
        void* context,
        int32_t origin_cell,
        int32_t origin_footprint,
        int32_t target_cell,
        int32_t range_pair,
        int32_t one,
        int32_t water
    ){};

    /// Sample mark. Called with 0x21 before a placement and 0x22 after it, and only when
    /// phase marks are enabled.
    void (*phase_mark)(void* context, KingdomsPhaseTimer& timer, int32_t mark){};

    /// Tells the unit that something is nearby. The code is 0x10.
    void (*notify_unit)(void* context, KingdomsUnit& unit, int32_t code){};

    /// The owner's squad table receives the commander's next ready tick.
    BuildSquadTable* (*owner_table)(void*, KingdomsPlayer&){};

    /// Low byte is the selected weapon index.
    uint8_t (*selected_weapon)(void* context, const KingdomsUnit& unit){};

    /// Nonzero when the weapon index reaches the other unit.
    int32_t (*in_range)(
        void* context, const KingdomsUnit& self, const KingdomsUnit& other, uint32_t index
    ){};

    /// Low byte of one weapon-behavior query. `method` is 0x14, 0x1c, 0x20, or 0x24.
    uint8_t (*weapon_query)(void* context, const KingdomsWeapon& weapon, int32_t method){};

    /// Nonzero when the slot rejects the other unit.
    int32_t (*bad_target)(
        void* context, const KingdomsUnit& self, const KingdomsUnit& other, uint32_t slot
    ){};

    /// Current target of a weapon slot, or null.
    KingdomsUnit* (*current_target)(void* context, const KingdomsUnit& self, uint32_t slot){};

    /// Aims a weapon slot at the other unit.
    void (*set_target)(void* context, KingdomsUnit& self, KingdomsUnit& other, uint32_t slot){};

    /// Byte compared with 7 on the activity query.
    uint8_t (*activity_byte)(void* context, const KingdomsUnit& unit){};

    /// Plays the commander alarm.
    void (*play_alarm)(void* context, KingdomsUnit& unit){};

    /// Nonzero when a unit sound is already playing.
    int32_t (*sound_playing)(void* context, KingdomsUnit& unit){};

    /// Plays the unit sound.
    void (*play_unit_sound)(void* context, KingdomsUnit& unit){};
};

/// Squad index. A fresh window slot stores all-bits-one.
[[nodiscard]] inline uint32_t unit_squad_index(const KingdomsUnit& unit) noexcept {
    return unit.squad_index;
}

/// Byte compared with 7 and with 1. A finished feature stores 9.
[[nodiscard]] inline uint8_t& unit_credit_state(KingdomsUnit& unit) noexcept {
    return unit.credit_state;
}

/// Dword just after the occupy code. Ready builders require it to be zero.
[[nodiscard]] inline uint32_t unit_occupy_follow(const KingdomsUnit& unit) noexcept {
    return unit.occupy_follow;
}

/// Appends a candidate the collector accepts.
///
/// The candidate is skipped when it is the carrier, when it is not alive, when it is held,
/// when neither accept call returns nonzero, when flag bits 0xC are set, or when its credit
/// seat is this seat and the byte after health is 7. A full list ends the program and names
/// `repair_targets`. The candidate reference is also the value appended.
void sim_collect_repair_target(
    const RepairCollector& collector, oa_ref32 candidate, const BuilderSquadHooks& hooks
);

/// Reacts to a unit that came nearby.
///
/// Notifies the unit with code 0x10 first. The third argument is not read. A commander whose
/// seat is in use and whose status is 2 draws three values of bound 300, stores their sum
/// plus 30 plus the simulation tick, and clears a script when the order node has bit 8 set.
/// The engage path and the three weapon slots run only when the nearby unit is still
/// acceptable. Sound runs afterwards for the local seat unless the local flags have bit 0x80.
///
/// @quirk Build remaining that is not a number compares equal to zero.
void sim_react_to_nearby_unit(
    KingdomsGame& game,
    KingdomsUnit* other,
    KingdomsUnit& self,
    int32_t unused,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
);

/// Low byte of the gate.
///
/// Callers test only this byte. One means the secondary byte, the primary byte, and the
/// seat are all set and the seat status is 1. Every other path returns `fallback`. Status 2
/// does not open the gate.
[[nodiscard]] uint8_t sim_activate_gate(
    const BuildSquadTable& gate, const ActivateReadiness& ready, const SquadLinks& links
) noexcept;

/// Issues Activate or Deactivate for the cells around a unit.
///
/// The scan starts one cell outside the footprint and runs through the footprint size. A
/// living unit of the same seat, other than this one, with motion, counts as found when its
/// motion yard is set or a cell of its footprint has the yard mark. Activity bit 0 clear and
/// a find issues Activate. Activity bit 0 set and no find issues Deactivate.
void sim_activate_around_unit(
    KingdomsGame& game, KingdomsUnit& unit, const BuilderSquadHooks& hooks
);

/// Highest-scoring unit a builder can be placed beside, or null.
///
/// Walks the ten seats. A seat is kept when it is in use, its status is 1, 2, or 3, its
/// index is not 10, and the viewer's alliance byte for that index is 0. The origin arguments
/// contribute their high halves. The third origin argument is not read. Draws come from
/// `random_state`. Phase marks 0x21 and 0x22 wrap a placement only when phase marks are on.
///
/// @quirk Build remaining that is not a number compares equal to zero.
[[nodiscard]] KingdomsUnit* sim_jitter_near_unit(
    KingdomsGame& game,
    const BuildSquadTable& viewer,
    int32_t origin_x,
    int32_t origin_unused,
    int32_t origin_z,
    KingdomsUnit& builder,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
);

/// Sets the helper's method table and links, clears its wake tick, and
/// widens the seat index from the squad table. Returns the initialized helper.
BuildSquad& sim_init_squad_helper(
    BuildSquad& helper, oa_ref32 table, oa_ref32 state, oa_ref32 operations, const SquadLinks& links
);

/// Low byte of the build-class test.
///
/// Callers test only this byte. A null unit, a dead unit, and a held unit fail. Classes 0
/// through 7 are the build classes. Any other class fails. Classes 2 and 3 reject a
/// commander by the capability flag, not by the activate-when-built trait.
[[nodiscard]] bool sim_unit_matches_build_class(
    const KingdomsUnit* unit, int32_t category, const BuilderSquadHooks& hooks
);

/// How many squad units match the class and are ready to build.
///
/// @quirk Build remaining that is not a number compares equal to zero.
int32_t sim_count_ready_builders(
    const BuildSquad& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// How many squad units match the class.
int32_t
sim_count_squad_class(const BuildSquad& helper, int32_t category, const BuilderSquadHooks& hooks);

/// Sum of footprint width times footprint height for units that match the class.
int32_t sim_sum_squad_footprint_area(
    const BuildSquad& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Sum of footprint width plus footprint height for units that match the class.
int32_t sim_sum_squad_footprint_span(
    const BuildSquad& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Sum of the first weapon's default damage for armed units that match the class.
///
/// A nonzero reload time replaces the damage with the damage divided by the reload time,
/// toward zero.
int32_t sim_sum_squad_weapon_field(
    const BuildSquad& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Writes the average 16.16 position of units that match the class.
///
/// Each axis is the sum of the signed high halves, divided by the count toward zero, then
/// shifted left 16. Returns true when at least one unit matched. An empty match writes
/// nothing and returns false.
bool sim_average_squad_position(
    const BuildSquad& helper,
    int32_t out_position[3],
    int32_t category,
    const BuilderSquadHooks& hooks
);

/// How many of the seat's units in this squad are within `radius` in x and z.
///
/// The seat range is inclusive. The height is ignored. The compare is the high 32 bits of
/// each signed square, added, against the square of the radius.
int32_t sim_count_units_near_point(
    const BuildSquad& helper, const int32_t point[3], int32_t radius, const BuilderSquadHooks& hooks
);

/// Moves outliers off this squad and pulls nearby units of the other squad back.
///
/// An empty squad takes the other squad's first unit. While more than one unit remains, the
/// unit farthest from the mean is moved to `other_index` when its squared distance is at
/// least count times `threshold`. A non-positive threshold with every unit on the mean ends
/// the program and names `squad_units`, because the selected iterator is past the list.
/// Units of the other squad inside the same limit are then moved onto this squad.
///
/// @quirk The running position sum loses the position in the slot after removal.
///        This is the former last member, even when a different member moved.
void sim_walk_builder_orders(
    BuildSquad& helper, int32_t other_index, int32_t threshold, const BuilderSquadHooks& hooks
);

/// First empty squad slot from 2 through 20, or 0 when every one of those slots is in use.
///
/// A slot is empty when its unit list is null or its count is zero.
[[nodiscard]] int32_t
sim_find_empty_squad_slot(const BuildSquadTable& group, const SquadLinks& links);

/// Seat and squad table bound together for the nearby-unit search.
struct ActivateGate {
    KingdomsPlayer* head{};
    BuildSquadTable table{};
    ActivateGate() = default;

    /// Use the seat directly and keep the fallback in its table.
    ActivateGate(KingdomsPlayer* player, uint8_t fallback) : head(player) {
        table.gate_fallback = fallback;
    }
};

/// Resolved list storage held by the builder tick and production queue.
struct SquadRoster {
    KingdomsUnit** units{};
    int32_t count{};
    int32_t capacity{};
};

/// Slot binding in the tick's array of resolved lists. The index selects
/// the slot even when the list has no units.
struct Squad {
    int32_t index{};
    KingdomsPlayer* player{};
    SquadRoster units{};
};

struct SquadHelper;

/// A table with the low slots already resolved.
struct SquadGroup {
    BuildSquadTable table{};
    SquadHelper* slots[k_squad_slot_count]{};
};

/// A helper with its table and state already resolved.
struct SquadHelper {
    BuildSquad helper{};
    SquadGroup* group{};
    Squad* squad{};
};

/// Gate with the seat already resolved.
[[nodiscard]] uint8_t
sim_activate_gate(const ActivateGate& gate, const ActivateReadiness& ready) noexcept;

/// Bind the builder tick's helper to its table and roster.
void sim_init_squad_helper(SquadHelper& binding, SquadGroup& group, Squad& squad) noexcept;

/// Ready builders in a resolved roster.
int32_t sim_count_ready_builders(const SquadHelper&, int32_t, const BuilderSquadHooks&);
/// Weapon sum in a resolved roster.
int32_t sim_sum_squad_weapon_field(const SquadHelper&, int32_t, const BuilderSquadHooks&);
/// Average position in a resolved roster.
bool sim_average_squad_position(const SquadHelper&, int32_t[3], int32_t, const BuilderSquadHooks&);
/// Redistribute the production queue's resolved rosters.
void sim_walk_builder_orders(SquadHelper&, int32_t, int32_t, const BuilderSquadHooks&);
/// Empty builder slot in a resolved group.
[[nodiscard]] int32_t sim_find_empty_squad_slot(const SquadGroup&);
/// Nearby placement with the viewing seat already resolved.
[[nodiscard]] KingdomsUnit* sim_jitter_near_unit(
    KingdomsGame&,
    const KingdomsPlayer&,
    int32_t,
    int32_t,
    int32_t,
    KingdomsUnit&,
    uint32_t&,
    const BuilderSquadHooks&
);

} // namespace oa::kingdoms::sim::orders
