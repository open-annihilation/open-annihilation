// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reclaim, resurrect, mine, standby, and pickup-seek orders.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> reclaim_orders_not_implemented = {};

/// One order a unit is carrying out. 0x72 bytes, the size the allocator hands out.
///
/// References to other records are 32-bit slots. The caller resolves a slot
/// through the hooks before a routine follows it.
#pragma pack(push, 1)

struct UnitOrder {
    uint32_t method{};
    uint8_t kind{};
    uint8_t state{};
    uint32_t pieces{};
    int32_t wake_tick{};
    uint32_t bound{};
    uint8_t area[4]{};
    uint32_t target{};
    uint8_t gap_after_target[4]{};
    uint32_t self{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    int16_t mark_x{};
    int16_t mark_z{};
    uint32_t carried_pair{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    uint32_t marks{};
    uint32_t opened_tick{};
    uint32_t link_pad{};
    uint32_t next{};
    uint32_t tail_a{};
    uint32_t tail_b{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(UnitOrder, 0x72);
OA_ASSERT_OFFSET(UnitOrder, method, 0x0);
OA_ASSERT_OFFSET(UnitOrder, kind, 0x4);
OA_ASSERT_OFFSET(UnitOrder, state, 0x5);
OA_ASSERT_OFFSET(UnitOrder, pieces, 0x6);
OA_ASSERT_OFFSET(UnitOrder, wake_tick, 0x0a);
OA_ASSERT_OFFSET(UnitOrder, bound, 0x0e);
OA_ASSERT_OFFSET(UnitOrder, area, 0x12);
OA_ASSERT_OFFSET(UnitOrder, target, 0x16);
OA_ASSERT_OFFSET(UnitOrder, gap_after_target, 0x1a);
OA_ASSERT_OFFSET(UnitOrder, self, 0x1e);
OA_ASSERT_OFFSET(UnitOrder, pos_x, 0x22);
OA_ASSERT_OFFSET(UnitOrder, pos_y, 0x26);
OA_ASSERT_OFFSET(UnitOrder, pos_z, 0x2a);
OA_ASSERT_OFFSET(UnitOrder, mark_x, 0x2e);
OA_ASSERT_OFFSET(UnitOrder, mark_z, 0x30);
OA_ASSERT_OFFSET(UnitOrder, carried_pair, 0x32);
OA_ASSERT_OFFSET(UnitOrder, span_a, 0x36);
OA_ASSERT_OFFSET(UnitOrder, span_b, 0x3a);
OA_ASSERT_OFFSET(UnitOrder, span_c, 0x3e);
OA_ASSERT_OFFSET(UnitOrder, span_d, 0x42);
OA_ASSERT_OFFSET(UnitOrder, span_e, 0x46);
OA_ASSERT_OFFSET(UnitOrder, span_f, 0x4a);
OA_ASSERT_OFFSET(UnitOrder, count, 0x4e);
OA_ASSERT_OFFSET(UnitOrder, extra, 0x52);
OA_ASSERT_OFFSET(UnitOrder, limit, 0x56);
OA_ASSERT_OFFSET(UnitOrder, marks, 0x5a);
OA_ASSERT_OFFSET(UnitOrder, opened_tick, 0x5e);
OA_ASSERT_OFFSET(UnitOrder, link_pad, 0x62);
OA_ASSERT_OFFSET(UnitOrder, next, 0x66);
OA_ASSERT_OFFSET(UnitOrder, tail_a, 0x6a);
OA_ASSERT_OFFSET(UnitOrder, tail_b, 0x6e);

/// Arguments of a new order, in the order the constructor receives them.
///
/// `kind` is the low byte of the first argument. The constructor writes that
/// byte onto the order and returns the order. `subject` is the second
/// argument and may be null. `position` is three world coordinates, or null.
/// The six span words are the two corner triples, passed by value.
struct OrderBuild {
    uint8_t kind{};
    KingdomsUnit* subject{};
    const int32_t* position{};
    int32_t count{};
    int32_t extra{};
    int32_t limit{};
    int32_t span_a{};
    int32_t span_b{};
    int32_t span_c{};
    int32_t span_d{};
    int32_t span_e{};
    int32_t span_f{};
};

/// Calls these routines make into other modules.
///
/// An unset call ends the program and names the call. It is never skipped.
/// The order-queue unit binds allocate, construct, destroy, release, queue,
/// sleep, aim, prepare, bind-script, bind-feature, gate, and choose-script.
/// Combat binds the weapon calls. The script unit binds script-index and
/// start-script. The map binds plot-at, feature-at, feature-ready, and
/// ground-height. Movement binds the motion word and the motion step.
/// A resurrect hold writes KingdomsUnit::callback_cleared. A special attack
/// reads KingdomsUnit::occupy_follow. The features owner is asked to name the
/// animation field that receives a decompose time.
struct ReclaimHooks {
    void* context{};

    /// Allocates one order of `bytes` (order_record_bytes). Null means the
    /// store had none. A path that then reads the order's kind ends the program.
    UnitOrder* (*allocate_order)(void* context, uint32_t bytes){};

    /// Builds `order` from `build` and returns it. Writes `build.kind` into
    /// the order's kind byte. The object is the new order.
    UnitOrder* (*construct_order)(void* context, UnitOrder& order, const OrderBuild& build){};

    /// Destroys an order whose kind byte is zero. The object is the order.
    /// No stack arguments.
    void (*destroy_order)(void* context, UnitOrder& order){};

    /// Returns one order to the store. One pointer argument.
    void (*release_order)(void* context, UnitOrder* order){};

    /// Queues `order` on `unit`. `order` may be null; the call then returns
    /// without writing. Two pointer arguments, the unit then the order.
    void (*queue_order)(void* context, KingdomsUnit& unit, UnitOrder* order){};

    /// Sets the order's wake from the simulation step plus `ticks`. The object
    /// is the order. The step is read inside the call. One stack dword.
    void (*sleep_order)(void* context, UnitOrder& order, int32_t ticks){};

    /// Aims the order at `point` (three world coordinates) with `bound`.
    /// The object is the order.
    void (*aim_order)(void* context, UnitOrder& order, const int32_t* point, int32_t bound){};

    /// Places the order on `point` with the two following dwords. The object
    /// is the order. Argument order is the point, then `second`, then `third`.
    void (*place_order)(
        void* context, UnitOrder& order, const int32_t* point, int32_t second, int32_t third
    ){};

    /// Prepares a follow-up. The object is the order. One stack dword.
    void (*prepare_follow)(void* context, UnitOrder& order, int32_t value){};

    /// Stores a looked-up script index on the order. The object is the order.
    /// The call reads the low byte of one stack dword.
    void (*bind_script)(void* context, UnitOrder& order, uint8_t kind){};

    /// Binds the feature under the order. The object is the order. `cell` is
    /// the packed cell (x in the low half, z in the high half, both signed).
    /// `footprint` is the feature's footprint pair in the same packing.
    void (*bind_feature)(void* context, UnitOrder& order, uint32_t cell, uint32_t footprint){};

    /// When the unit's script bit 1 is set, returns 1 and leaves the order.
    /// Otherwise stores `value | 4` into the order's pieces and returns 2.
    /// The whole register is the result. Arguments are the unit, the order,
    /// then `value`.
    int32_t (*gate_order)(void* context, KingdomsUnit& unit, UnitOrder& order, uint32_t value){};

    /// Chooses a follow-up script. Returns the low byte read from the pointer
    /// result. Zero means do not queue.
    /// Arguments are the code, the unit, the other unit or null, the point
    /// or null, then the last dword.
    uint8_t (*choose_script)(
        void* context,
        uint32_t code,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        const int32_t* position,
        uint32_t last
    ){};

    /// Looks up a script name. Returns the index byte written into the
    /// caller's slot. Zero means the name is absent.
    uint8_t (*script_index)(void* context, const char* name){};

    /// Starts a named script. The object is the script reference. The stack
    /// arguments are the name, then zero, then one.
    void (*start_script)(void* context, uint32_t script_ref, const char* name){};

    /// Sets or clears activity bits. The object is the unit. `mask` is the
    /// bits, `enable` is zero to clear them and nonzero to set them.
    void (*set_activity)(void* context, KingdomsUnit& unit, uint8_t mask, uint32_t enable){};

    /// Says a reclaim failed. Arguments are the unit, then the key.
    void (*unit_chatter)(void* context, KingdomsUnit& unit, const char* key){};

    /// Emits one burst. The object is the script machine. Both stack dwords
    /// are zero.
    void (*emit_burst)(void* context, uint32_t script_machine, int32_t first, int32_t second){};

    /// Sends the feature follow-up. Arguments are the unit, then the point.
    void (*send_feature)(void* context, KingdomsUnit& unit, const int32_t* point){};

    /// Clears weapon-busy bits. The object is the unit. The stack byte is
    /// which slots; 3 clears all three.
    void (*clear_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};

    /// Marks weapons busy. The object is the unit. The stack byte is which
    /// slots; 3 marks all three.
    void (*set_weapon_busy)(void* context, KingdomsUnit& unit, uint8_t which){};

    /// Applies a heading delta. Arguments are the unit, the order, then the
    /// low 16 bits of the delta.
    void (*apply_heading)(void* context, KingdomsUnit& unit, UnitOrder& order, int32_t delta){};

    /// Feature under a world point. Writes the packed cell through `cell`
    /// and the footprint pair through `footprint`. Returns the feature index,
    /// or feature_word_none. The result is the low 16 bits.
    uint16_t (*feature_at)(
        void* context, const int32_t* point, uint32_t* cell, uint32_t* footprint
    ){};

    /// Plot under a world point, or null when the cell is off the map.
    /// A continuation steps backward through the plot array from this pointer.
    const map::MapPlot* (*plot_at)(void* context, const int32_t* point){};

    /// Nonzero when the plot still holds a reclaimable feature. The result
    /// is the low byte. A null plot returns zero.
    uint8_t (*feature_ready)(void* context, const map::MapPlot* plot){};

    /// Ground height added to a random feature height. One point argument.
    /// The point's y word is not written yet.
    int32_t (*ground_height)(void* context, const int32_t* point){};

    /// Feature definition for an index, or null when the table has none.
    const KingdomsFeature* (*feature_def)(void* context, uint32_t index){};

    /// Feature animation `index` steps from the animation table, or null.
    features::FeatureAnimation* (*feature_animation)(void* context, uint32_t index){};

    /// Stores `time` on the animation. The features owner binds the field.
    void (*store_decompose_time)(void* context, features::FeatureAnimation& anim, uint32_t time){};

    /// Nearest reclaim in the rectangle. Returns zero when nothing is found.
    /// Writes three world coordinates through `out` when it returns nonzero.
    /// Arguments are the unit, the minimum corner, the maximum corner, then `out`.
    int32_t (*nearest_reclaim)(
        void* context,
        KingdomsUnit& unit,
        const int32_t* minimum,
        const int32_t* maximum,
        int32_t* out
    ){};

    /// Nonzero when the unit is outside the formation span. Arguments are the
    /// unit, the mode, then the limit.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t mode, int32_t limit){};

    /// Steps the motion. The object is the motion reference, which may be zero
    /// on a mine's first waiting step. No stack arguments.
    void (*step_motion)(void* context, uint32_t motion_ref){};

    /// Word at motion + 0x36. The whole word, not a low byte. Movement binds it.
    uint16_t (*motion_word)(void* context, uint32_t motion_ref){};

    /// Unit a search returns, or null. One unit argument. The whole register.
    KingdomsUnit* (*find_subject)(void* context, KingdomsUnit& unit){};

    /// Nonzero when the subject was reached. Arguments are the unit, the other
    /// unit, a zero, the point or null, then two small dwords.
    int32_t (*reach_subject)(
        void* context,
        KingdomsUnit& unit,
        KingdomsUnit* other,
        int32_t zero,
        const int32_t* position,
        int32_t mark,
        int32_t last
    ){};

    /// Rewrites the squad slot. One unit argument.
    void (*rewrite_squad)(void* context, KingdomsUnit& unit){};

    /// Delays a pair of orders. Arguments are the unit, then zero.
    void (*delay_pair)(void* context, KingdomsUnit& unit, int32_t zero){};

    /// Nonzero when the first order link matches. The object is the unit.
    /// One stack argument, the other unit, which may be null.
    int32_t (*order_link_a)(void* context, KingdomsUnit& unit, KingdomsUnit* other){};

    /// Nonzero when the second order link matches. The object is the unit.
    /// One stack argument, the other unit, which may be null.
    int32_t (*order_link_b)(void* context, KingdomsUnit& unit, KingdomsUnit* other){};

    /// Unit a weapon slot is aimed at, or null. The object is the acting unit.
    /// One stack dword, the slot index. The whole register.
    KingdomsUnit* (*weapon_unit)(void* context, KingdomsUnit& unit, uint32_t slot){};

    /// Nonzero when the weapon is blocked. Arguments are the acting unit, the
    /// aimed unit, then the slot byte.
    int32_t (*weapon_blocked)(
        void* context, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot
    ){};

    /// Nonzero when the weapon can fire. Arguments are the acting unit, the
    /// aimed unit, then the slot byte.
    int32_t (*weapon_clear)(
        void* context, KingdomsUnit& unit, KingdomsUnit& aimed, uint32_t slot
    ){};

    /// Notes one weapon slot. Arguments are the acting unit, the credited
    /// unit, then the slot index.
    void (*weapon_note)(void* context, KingdomsUnit& unit, KingdomsUnit& credit, uint32_t slot){};

    /// Dword at the weapon object that weapon_hold_bit is tested in.
    /// Combat owns the weapon record. One weapon reference.
    uint32_t (*weapon_hold)(void* context, uint32_t weapon_ref){};

    /// Clears the bytes at order + 0x12. The object is that address.
    /// One stack dword, zero.
    void (*clear_area)(void* context, uint8_t* area, int32_t value){};

    /// Unit named by a 32-bit slot, or null. A zero slot is not looked up.
    KingdomsUnit* (*unit_at)(void* context, uint32_t ref){};

    /// Order named by a unit's node-list slot, or null. A zero slot is not looked up.
    UnitOrder* (*order_at)(void* context, uint32_t ref){};

    /// Definition of a unit other than the one passed into the routine.
    /// Null ends the program when a path needs the definition.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};

    /// Seat of a unit, or null.
    KingdomsPlayer* (*player_of)(void* context, const KingdomsUnit& unit){};

    /// Words of a category table. `stored` is the dword kept on the definition
    /// and is the address of those words. Null ends the program.
    const uint32_t* (*category_words)(void* context, uint32_t stored){};
};

/// What a reclaim order reads besides the unit, its definition, and the order.
///
/// `random_state` is the generator the caller owns. A missing state ends the
/// program when a draw is reached.
struct ReclaimEnv {
    ReclaimHooks hooks{};
    uint32_t* random_state{};
};

/// Raises a corpse when the unit can reclaim, then spends the feature's energy.
///
/// @param env calls and the generator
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
    UnitOrder& order,
    uint32_t command
) noexcept;

/// Reclaims inside a rectangle when the order has no target.
///
/// @param env calls and the generator
/// @param unit unit carrying out the order
/// @param definition definition whose reclaim capability is read
/// @param order order being carried out; its corners are the rectangle
/// @param command command word; it is not read
/// @return 1 after the first two steps, 2 after a follow-up is queued, 5 when
///         the rectangle has nothing to reclaim, 8 when the follow-up is on the
///         same cell, 7 when the order cannot run
int32_t sim_order_reclaim(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    uint32_t command
) noexcept;

/// Steps a unit off its formation slot, or waits and then looks for a subject.
///
/// @param env calls and the generator
/// @param unit unit carrying out the order
/// @param order order being carried out
/// @param command command word; it is not read
/// @return 0 when a standby order is queued, 1 after the first wait, 2 after a
///         later wait, 5 when a subject is reached, 7 when no order can be queued
/// @quirk A null allocation is read for its kind byte. That ends the program.
int32_t sim_step_off_formation(
    ReclaimEnv& env, KingdomsUnit& unit, UnitOrder& order, uint32_t command
) noexcept;

/// Holds a miner at its anchor, then wanders or assists.
///
/// @param env calls and the generator
/// @param unit unit carrying out the order
/// @param definition definition whose leash is read
/// @param order order being carried out
/// @param command command word; bits 8 to 10 reroll the wait
/// @return 1 after the anchor is stored or a wander step is aimed, 3 when an
///         assist order is queued, 4 after the reroll, 5 when the assist order
///         has no script, 7 when the unit has no motion
/// @quirk A null allocation is read for its kind byte. That ends the program.
/// @quirk Once bits 8 to 10 are set the command cannot also be zero, so the
///        compare with zero on that path does not zero the second counter.
int32_t sim_order_standby_mine(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    uint32_t command
) noexcept;

/// Orbits a live target and, for a flyer, approaches it.
///
/// @param env calls and the generator
/// @param unit unit carrying out the order
/// @param definition definition whose fly trait and the unit footprint are read
/// @param order order being carried out
/// @param command command word; bit 3 clears the area, and bit 8 ends the step
/// @return 0 after a flying approach stores its point, 1 when the unit cannot
///         fly, 2 after one orbit step, 5 when the attack should finish, 8 when
///         the orbit rolls have run out, 7 when the order cannot run
int32_t sim_order_attack_special(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    uint32_t command
) noexcept;

/// Seeks a live target to pick up, and queues a formation move when off slot.
///
/// @param env calls and the generator
/// @param unit unit carrying out the order
/// @param definition definition whose turn rate is read
/// @param order order being carried out
/// @param command command word; bit 4 allows a help attempt, and bits 8 to 10
///        shorten the wait when the target has no motion
/// @return 0 when a formation move is queued, 1 after the near and far counts
///         are stored, 2 after a follow-up or a wait, 3 when help is queued,
///         4 after the second step, 5 when the target is gone, 7 when the unit
///         is carried or no order can be queued, 8 when the target can fly or
///         a follow-up has no script
/// @quirk A null allocation is read for its kind byte on the formation and
///        assist paths. That ends the program. The facing path queues a null
///        order and still waits.
int32_t sim_order_move_seek_pickup(
    ReclaimEnv& env,
    KingdomsUnit& unit,
    const KingdomsUnitDef& definition,
    UnitOrder& order,
    uint32_t command
) noexcept;

} // namespace oa::kingdoms::sim::orders
