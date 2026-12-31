// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim one feature, reclaim inside a rectangle, stand by, wander, park,
// and guard a unit on the ground.
#pragma once

#include "oa/base/layout.h"
#include "oa/data/match_rules.hpp"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::kingdoms::sim::orders {

/// Calls these routines make into the rest of the match. An unset call ends the
/// program and names the call.
///
/// Orders are taken from the order store of `ReclaimEnv::queue`. A full store
/// ends the program and names the list "order". The caller resolves the feature
/// definitions, the feature animations and the weapon table onto the env.
struct ReclaimHooks {
    void* context{};

    /// Replaces the order's goal by the stored one `value` names. These
    /// routines pass zero, which detaches the goal and releases it.
    void (*prepare_follow)(void* context, KingdomsOrder& order, int32_t value){};

    /// When script_bits has bit 0 set, returns 1 and leaves the order.
    /// Otherwise stores `value | 4` into the order's pieces and returns 2.
    /// Arguments are the unit, the order, then `value`.
    int32_t (*gate_order)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, uint32_t value
    ){};

    /// Starts the script `name` of the unit whose script reference is
    /// `script_ref`. `zero` is 0, for no callback. `one` is 1, which runs the
    /// script at once.
    void (*start_script)(
        void* context, uint32_t script_ref, const char* name, int32_t zero, int32_t one
    ){};

    /// Shows the unit's chatter line `key`, which says that a reclaim failed,
    /// to its player.
    void (*unit_chatter)(void* context, KingdomsUnit& unit, const char* key){};

    /// Emits one burst of sparks at the model `script_machine` names. `first`
    /// is 0, for falling sparks, and `second` is 0, for the side's own picture.
    void (*emit_burst)(void* context, uint32_t script_machine, int32_t first, int32_t second){};

    /// Removes the reclaimed feature at `point` and tells the other players.
    void (*send_feature)(void* context, KingdomsUnit& unit, const int32_t* point){};

    /// Marks a weapon slot ready. A `which` of 3 covers all three slots.
    void (*clear_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};

    /// Marks a weapon slot busy. A `which` of 3 covers all three slots.
    void (*set_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};

    /// Feature under a world point. Writes its first cell through `cell` and
    /// its footprint through `footprint`, each with x in the low half and z in
    /// the high half. Returns the feature index, or feature_word_none and
    /// writes nothing.
    uint16_t (*feature_at)(
        void* context, const int32_t* point, uint32_t* cell, uint32_t* footprint
    ){};

    /// Plot under a world point, or null when the cell is off the map.
    /// A continuation steps backward through the plot array from this pointer.
    const map::MapPlot* (*plot_at)(void* context, const int32_t* point){};

    /// Nonzero when the plot still holds a reclaimable feature. A null plot
    /// returns zero.
    uint8_t (*feature_ready)(void* context, const map::MapPlot* plot){};

    /// Ground height at `point`, added to a random feature height. The point's
    /// y is not written yet.
    int32_t (*ground_height)(void* context, const int32_t* point){};

    /// Stores the feature's remaining decay time in ticks.
    void (*store_decompose_time)(void* context, features::FeatureAnimation& anim, uint32_t time){};

    /// Nearest feature the unit can reclaim between the two corners. Returns zero
    /// when nothing is found. Otherwise writes three world coordinates through
    /// `out`.
    int32_t (*nearest_reclaim)(
        void* context,
        KingdomsUnit& unit,
        const int32_t* minimum,
        const int32_t* maximum,
        int32_t* out
    ){};

    /// Nonzero when the unit is outside its formation's span. A nonzero `mode`
    /// measures from the listed units. `limit` runs from 1, the tightest span,
    /// to 5.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t limit){};

    /// Releases the heading the unit was told to stop at. The unit keeps the
    /// way it faces.
    void (*step_motion)(void* context, uint32_t motion_ref){};

    /// Flags of the unit's motion.
    uint16_t (*motion_word)(void* context, uint32_t motion_ref){};

    /// Takes the unit out of the listed members of its squad.
    void (*rewrite_squad)(void* context, KingdomsUnit& unit){};

    /// Nonzero when `unit` can repair `other`. A null `other` gives zero.
    int32_t (*order_link_a)(void* context, KingdomsUnit& unit, KingdomsUnit* other){};

    /// Nonzero when `unit` can help build `other`. A null `other` gives zero.
    int32_t (*order_link_b)(void* context, KingdomsUnit& unit, KingdomsUnit* other){};

    /// Unit a weapon slot is aimed at, or null.
    KingdomsUnit* (*weapon_unit)(void* context, KingdomsUnit& unit, uint32_t slot){};

    /// Nonzero when `aimed` is inside the weapon's minimum range.
    int32_t (*weapon_blocked)(
        void* context, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot
    ){};

    /// Nonzero when the weapon does damage to `aimed` and has it in range.
    int32_t (*weapon_clear)(
        void* context, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot
    ){};

    /// Aims one weapon slot at `credit`, the unit that attacked last.
    void (*weapon_note)(void* context, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot){};

    /// Makes `unit` the order's target. A null unit, a unit that is not alive,
    /// or a unit whose flags include 0x1000 leaves the order with no target.
    /// These routines pass a null unit.
    void (*detach_target)(void* context, KingdomsOrder& order, KingdomsUnit* unit){};

    /// Unit a reference names, or null. Zero is not looked up.
    KingdomsUnit* (*unit_at)(void* context, uint32_t ref){};

    /// Last attacker in the combat credit table, indexed from one.
    KingdomsUnit* (*credit_at)(void* context, uint32_t credit){};

    /// Order named by a unit's node-list slot, or null. A zero slot is not looked up.
    KingdomsOrder* (*order_at)(void* context, uint32_t ref){};

    /// Definition of a unit other than the one passed into the routine.
    /// Null ends the program when a path needs the definition.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};

    /// Seat of a unit, or null.
    KingdomsPlayer* (*player_of)(void* context, const KingdomsUnit& unit){};

    /// Words of the category table `stored` names. `stored` is a field of the
    /// definition. Null ends the program.
    const uint32_t* (*category_words)(void* context, uint32_t stored){};
};

/// What one of these orders reads besides the unit, its definition, and the order.
///
/// `random_state` is the generator the caller owns. A missing state ends the
/// program when a draw is reached. `queue` is the module's order store and the
/// calls that build, queue, and choose orders. `features` and `feature_anims`
/// are the tables the match names with 32-bit references. `weapons` is the
/// combat weapon table; a slot's flags are `KingdomsWeapon::flags`.
struct ReclaimEnv {
    ReclaimHooks hooks{};
    uint32_t* random_state{};
    OrderQueueEnv* queue{};
    const KingdomsFeature* features{};
    uint32_t feature_count{};
    features::FeatureAnimation* feature_anims{};
    uint32_t feature_anim_count{};
    const KingdomsWeapon* weapons{};
    uint32_t weapon_count{};
    /// The match's rules (orders.*). Left unset, the orders run as in 4.0BB.
    oa::data::match_rules::MatchRulesView rules{};
};

/// Reclaims one feature when the unit can reclaim, then spends the feature's energy.
///
/// The order table names this Reclaim.
///
/// @param env calls, the generator, the order store, and the feature tables
/// @param game match whose step, map width, and feature count are read
/// @param unit unit carrying out the order
/// @param definition definition whose reclaim capability and turn rate are read
/// @param order order being carried out
/// @param command command word; bit 1 ends the order, and bit 9 ends the approach
/// @return 1 while the approach continues, 2 while energy remains or the gate
///         stays open, 5 when the command bit or the last step ends it, 8 when
///         the feature is gone, 7 when the order cannot run
/// @quirk The command bit that ends the approach returns 8 and does not change
///        the activity bits. The same return after an empty order does clear them.
/// @quirk The height sample runs before the aim point's y is stored, so the
///        height call sees y as zero.
int32_t sim_order_resurrect(
    ReclaimEnv& env,
    KingdomsGame& game,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Reclaims inside a rectangle when the order has no target.
///
/// The order table names this ReclaimArea. A full order list ends the program.
///
/// @param env calls, the generator, and the order store
/// @param unit unit carrying out the order
/// @param definition definition whose reclaim capability is read
/// @param order order being carried out; its corners are the rectangle
/// @param command command word; it is not read
/// @return 1 after the first two steps, 2 after a follow-up is queued, 5 when
///         the rectangle has nothing to reclaim, 8 when the follow-up is on the
///         same cell or no script is chosen, 7 when the order cannot run
int32_t sim_order_reclaim(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Stands by: steps off a formation slot, or waits and then looks for a subject.
///
/// The order table names this Standby. A full order list ends the program.
///
/// @param env calls, the generator, and the order store
/// @param unit unit carrying out the order
/// @param order order being carried out
/// @param command command word; it is not read
/// @return 0 when a standby order is queued, 1 after the first wait, 2 after a
///         later wait, 5 when a subject is reached, 7 when no order can be queued
int32_t sim_step_off_formation(
    ReclaimEnv& env, KingdomsUnit& unit, KingdomsOrder& order, uint32_t command
) noexcept;

/// Wanders from an anchor, or follows a subject inside the leash.
///
/// The order table names this Standby_Wander. A full order list ends the
/// program.
///
/// @param env calls, the generator, and the order store
/// @param unit unit carrying out the order
/// @param definition definition whose leash is read
/// @param order order being carried out
/// @param command command word; bits 8 to 10 reroll the wait
/// @return 1 after the anchor is stored or a wander step is aimed, 3 when an
///         assist order is queued, 4 after the reroll, 5 when the assist order
///         has no script, 7 when the unit has no motion
/// @quirk Once bits 8 to 10 are set the command cannot also be zero, so the
///        compare with zero on that path does not zero the second counter.
int32_t sim_order_standby_mine(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Parks on a live target and, for a flyer, approaches it.
///
/// The order table names this Park.
/// A build fraction that compares equal, or that is not ordered, counts as finished.
///
/// @param env calls, the generator, and the order store
/// @param unit unit carrying out the order
/// @param definition definition whose fly trait and the unit footprint are read
/// @param order order being carried out
/// @param command command word; bit 3 detaches the target, and bit 8 ends the step
/// @return 0 after a flying approach stores its point, 1 when the unit cannot
///         fly, 2 after one park step, 5 when the park should finish, 8 when
///         the rolls have run out, 7 when the order cannot run
int32_t sim_order_attack_special(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

/// Guards a unit on the ground, and queues a formation move when off slot.
///
/// The order table names this Follow_Ground. Its mission code is GUARD. A full
/// order list ends the program.
///
/// @param env calls, the generator, the order store, and the weapon table
/// @param unit unit carrying out the order
/// @param definition definition whose turn rate is read
/// @param order order being carried out
/// @param command command word; bit 4 allows a help attempt, and bits 8 to 10
///        shorten the wait when the target has no motion
/// @return 0 when a formation move is queued, 1 after the near and far counts
///        are stored, 2 after a follow-up or a wait, 3 when help is queued, 4
///        after the second step, 5 when the target is gone, 7 when the unit is
///        carried or no order can be queued, 8 when the target can fly. A
///        chosen script of zero queues nothing.
int32_t sim_order_move_seek_pickup(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    KingdomsOrder& order,
    uint32_t command
) noexcept;

} // namespace oa::kingdoms::sim::orders
