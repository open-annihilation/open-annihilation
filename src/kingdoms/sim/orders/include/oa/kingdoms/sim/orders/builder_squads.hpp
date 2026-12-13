// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Builder squads, the gate that starts them, and the reaction to a nearby unit.
#pragma once

#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> builder_squads_not_implemented = {};

/// Squad slots stored on one group. Slot 0 is the first.
inline constexpr int32_t k_squad_slot_count = 21;

/// First slot searched for an empty squad.
inline constexpr int32_t k_squad_slot_first = 2;

/// Last slot searched for an empty squad.
inline constexpr int32_t k_squad_slot_last = 20;

/// Repair targets one collector will hold: ten seats times the 500-unit modulus.
inline constexpr int32_t k_repair_target_limit = 10 * 500;

/// Units remembered while a squad walk pulls builders back. Same bound as a squad list.
inline constexpr int32_t k_pull_back_limit = 10 * 500;

/// One squad's units. The caller owns the storage. A null pointer or a count of zero is empty.
struct SquadRoster {
    KingdomsUnit** units{};
    int32_t count{};
    int32_t capacity{};
};

/// A squad: the seat that owns it, its index, and the units on it.
struct Squad {
    KingdomsPlayer* player{};
    int32_t index{};
    SquadRoster units{};
};

struct SquadHelper;

/// The group a helper walks. Slot pointers sit in order from slot 0.
struct SquadGroup {
    /// Byte stored, zero-extended, when a helper is initialised.
    uint8_t mark{};
    SquadHelper* slots[k_squad_slot_count]{};
};

/// Helper bound to one squad. The method table is not stored.
struct SquadHelper {
    SquadGroup* group{};
    Squad* squad{};
    /// Cleared when the helper is initialised. The repair collector is a different object.
    KingdomsUnit* excluded{};
    /// Zero-extended byte from the group.
    uint32_t seat_mark{};
};

/// Repair targets. The caller owns the storage. A full list ends the program.
struct RepairTargetList {
    KingdomsUnit** units{};
    int32_t count{};
    int32_t capacity{};
};

/// Collector that accepts a unit onto a repair list. Not a squad helper.
struct RepairCollector {
    KingdomsPlayer* seat{};
    RepairTargetList* targets{};
    KingdomsUnit* carrier{};
};

/// Gate asked before a squad is started. `head` is the seat whose status is read.
struct ActivateGate {
    KingdomsPlayer* head{};
    /// Returned when the gate is not open.
    uint8_t fallback{};
};

/// Two readiness bytes the gate reads before it looks at the seat.
struct ActivateReadiness {
    /// Nonzero lets the gate look at the primary byte.
    uint8_t secondary{};
    /// Nonzero lets the gate look at the seat.
    uint8_t primary{};
};

/// Fields read from a unit's motion record.
struct MotionView {
    /// Zero skips the placement probe.
    int32_t gate{};
    /// Nonzero means the unit already covers a yard.
    int32_t yard{};
};

/// One map cell the activation scan reads.
struct MapCell {
    /// Unit index. Zero means the cell holds no unit.
    uint16_t unit_index{};
    /// Low bit 0x20 marks a yard cell.
    uint8_t mark{};
};

/// Inclusive range of a seat's units. Empty when `end` is before `begin`.
using UnitRange = oa::kingdoms::sim::map::UnitWindow;

/// Calls these routines make. An unset call ends the program and names the hook.
///
/// `order_reach` is the octagon comparison. `random_bounded` is called directly
/// and is not a hook: the caller owns the random state.
struct BuilderSquadHooks {
    void* context{};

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

    /// Dword at the order node. The low byte is the byte test. Must be set when the node
    /// reference is nonzero.
    uint32_t (*node_marks)(void* context, const KingdomsUnit& unit){};

    /// Map cell at a cell coordinate, or null when the coordinate has no cell.
    const MapCell* (*map_cell)(void* context, int32_t cell_x, int32_t cell_z){};

    /// Inclusive unit array of the match.
    UnitRange (*unit_array)(void* context, const KingdomsGame& game){};

    /// Inclusive units of one seat.
    UnitRange (*seat_units)(void* context, const KingdomsPlayer& seat){};

    /// Nonzero accepts the candidate for repair. The carrier may be null.
    int32_t (*accept_repair)(void* context, KingdomsUnit* carrier, KingdomsUnit& candidate){};

    /// Nonzero accepts the candidate when repair did not. The carrier may be null.
    int32_t (*accept_reclaim)(void* context, KingdomsUnit* carrier, KingdomsUnit& candidate){};

    /// Moves a unit onto the squad with this index and stores the index on the unit.
    void (*assign_squad)(void* context, KingdomsUnit& unit, int32_t squad_index){};

    /// Octagon of two cell deltas. The first delta is horizontal.
    int32_t (*order_reach)(void* context, int32_t dx, int32_t dz){};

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

    /// Script id for a script name.
    uint8_t (*lookup_script)(void* context, const char* name){};

    /// Issues one script. The ten values after the context are the script id, two ones, the
    /// unit, four zeros, a one, and a zero.
    void (*issue_order)(
        void* context,
        uint8_t script,
        int32_t first,
        int32_t second,
        KingdomsUnit* unit,
        int32_t third,
        int32_t fourth,
        int32_t fifth,
        int32_t sixth,
        int32_t seventh,
        int32_t eighth
    ){};

    /// Tells the unit that something is nearby. The code is 0x10.
    void (*notify_unit)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Clears a script on the unit. The second value is zero.
    void (*clear_script)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Dword a commander's reaction stores the next tick into.
    int32_t* (*react_clock)(void* context, KingdomsPlayer& seat){};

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

    /// Queues the chosen order. Nonzero means the order was queued and the weapon loop stops.
    int32_t (*queue_order)(
        void* context,
        KingdomsUnit& self,
        KingdomsUnit& other,
        int32_t zero,
        int32_t* position,
        int32_t one,
        int32_t flag
    ){};

    /// Byte compared with 7 on the activity query.
    uint8_t (*activity_byte)(void* context, const KingdomsUnit& unit){};

    /// Local flags. Bit 0x80 skips the sound.
    uint32_t (*local_flags)(void* context, const KingdomsUnit& unit){};

    /// Plays the commander alarm.
    void (*play_alarm)(void* context, KingdomsUnit& unit){};

    /// Nonzero when a unit sound is already playing.
    int32_t (*sound_playing)(void* context, KingdomsUnit& unit){};

    /// Plays the unit sound.
    void (*play_unit_sound)(void* context, KingdomsUnit& unit){};
};

/// Squad index. A fresh window slot stores all-bits-one.
[[nodiscard]] inline uint32_t& unit_squad_index(KingdomsUnit& unit) noexcept {
    return unit.squad_index;
}

/// Byte compared with 7 and with 1. A finished feature stores 9.
[[nodiscard]] inline uint8_t& unit_credit_state(KingdomsUnit& unit) noexcept {
    return unit.credit_state;
}

/// Dword just after the occupy code. Ready builders require it to be zero.
[[nodiscard]] inline uint32_t& unit_occupy_follow(KingdomsUnit& unit) noexcept {
    return unit.occupy_follow;
}

/// Appends a candidate the collector accepts.
///
/// The candidate is skipped when it is the carrier, when it is not alive, when it is held,
/// when neither accept call returns nonzero, when flag bits 0xC are set, or when its credit
/// seat is this seat and the byte after health is 7. A full list ends the program and names
/// `repair_targets`. The carrier passed to the accept calls may be null.
void sim_collect_repair_target(
    RepairCollector& collector, KingdomsUnit& candidate, const BuilderSquadHooks& hooks
);

/// Reacts to a unit that came nearby.
///
/// Notifies the unit with code 0x10 first. The third argument is not read. A commander whose
/// seat is in use and whose status is 2 draws three values of bound 300, stores their sum
/// plus 30 plus the simulation tick, and clears a script when the order node has bit 8 set.
/// The engage path and the three weapon slots run only when the nearby unit is still
/// acceptable. Sound runs afterwards for the local seat unless the local flags have bit 0x80.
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
[[nodiscard]] uint8_t
sim_activate_gate(const ActivateGate& gate, const ActivateReadiness& ready) noexcept;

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
[[nodiscard]] KingdomsUnit* sim_jitter_near_unit(
    KingdomsGame& game,
    const KingdomsPlayer& viewer,
    int32_t origin_x,
    int32_t origin_unused,
    int32_t origin_z,
    KingdomsUnit& builder,
    uint32_t& random_state,
    const BuilderSquadHooks& hooks
);

/// Stores the group, the squad, a clear excluded unit, and the group's mark byte.
///
/// The method table is not stored.
void sim_init_squad_helper(SquadHelper& helper, SquadGroup& group, Squad& squad) noexcept;

/// Low byte of the build-class test.
///
/// Callers test only this byte. A null unit, a dead unit, and a held unit fail. Classes 0
/// through 7 are the build classes. Any other class fails. Classes 2 and 3 reject a
/// commander by the capability flag, not by the activate-when-built trait.
[[nodiscard]] bool sim_unit_matches_build_class(
    const KingdomsUnit* unit, int32_t category, const BuilderSquadHooks& hooks
);

/// How many squad units match the class and are ready to build.
int32_t sim_count_ready_builders(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// How many squad units match the class.
int32_t
sim_count_squad_class(const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks);

/// Sum of footprint width times footprint height for units that match the class.
int32_t sim_sum_squad_footprint_area(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Sum of footprint width plus footprint height for units that match the class.
int32_t sim_sum_squad_footprint_span(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Sum of the first weapon's default damage for armed units that match the class.
///
/// A nonzero reload time replaces the damage with the damage divided by the reload time,
/// toward zero.
int32_t sim_sum_squad_weapon_field(
    const SquadHelper& helper, int32_t category, const BuilderSquadHooks& hooks
);

/// Writes the average 16.16 position of units that match the class.
///
/// Each axis is the sum of the signed high halves, divided by the count toward zero, then
/// shifted left 16. Returns true when at least one unit matched. An empty match writes
/// nothing and returns false.
bool sim_average_squad_position(
    const SquadHelper& helper,
    int32_t out_position[3],
    int32_t category,
    const BuilderSquadHooks& hooks
);

/// How many of the seat's units in this squad are within `radius` in x and z.
///
/// The seat range is inclusive. The height is ignored. The compare is the high 32 bits of
/// each signed square, added, against the square of the radius.
int32_t sim_count_units_near_point(
    const SquadHelper& helper,
    const int32_t point[3],
    int32_t radius,
    const BuilderSquadHooks& hooks
);

/// Moves outliers off this squad and pulls nearby units of the other squad back.
///
/// An empty squad takes the other squad's first unit. While more than one unit remains, the
/// unit farthest from the mean is moved to `other_index` when its squared distance is at
/// least count times `threshold`. A non-positive threshold with every unit on the mean ends
/// the program and names `squad_units`, because the selected iterator is past the list.
/// Units of the other squad inside the same limit are then moved onto this squad.
void sim_walk_builder_orders(
    SquadHelper& helper, int32_t other_index, int32_t threshold, const BuilderSquadHooks& hooks
);

/// First empty squad slot from 2 through 20, or 0 when every one of those slots is in use.
///
/// A slot is empty when its unit list is null or its count is zero.
[[nodiscard]] int32_t sim_find_empty_squad_slot(const SquadGroup& group);

} // namespace oa::kingdoms::sim::orders
