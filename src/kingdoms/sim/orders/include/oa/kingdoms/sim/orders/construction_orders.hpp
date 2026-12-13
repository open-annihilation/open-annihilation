// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build, mobile build, feature construction, and repair orders.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/sim/features/pool.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> construction_orders_not_implemented = {};

/// Bytes of one order. The allocator asks for this many.
inline constexpr uint32_t build_order_bytes = 0x72;

/// Command bit that cancels the order.
inline constexpr uint32_t command_cancel = 2;

/// Command bit that drops the order before it finishes.
inline constexpr uint32_t site_command_abort = 8;

/// Command bit that checks the builder is close enough.
inline constexpr uint32_t command_reach = 0x200;

/// Command bits that let a repair close on its target.
inline constexpr uint32_t command_approach = 0x700;

/// Unit flag that holds orders. The unit record does not name it.
inline constexpr uint32_t unit_held = 0x1000;

/// Unit flag required before a poor pool can refuse a build. The unit record does not name it.
inline constexpr uint32_t unit_pool_gate = 0x20;

/// Low flag bits that make a repair step off and wait.
inline constexpr uint32_t target_shift_mask = 0xc;

/// Low two flag bits a repair target must have.
inline constexpr uint32_t occupy_ground = 1;

/// Mask of those two bits.
inline constexpr uint32_t occupy_mask = 3;

/// Pieces stored when a build or a feature starts, and when a feature's extra runs out.
inline constexpr uint32_t pieces_site = 0x700;

/// Pieces stored when a mobile build or a repair takes its cell.
inline constexpr uint32_t pieces_approach = 0x708;

/// Low bits ORed into pieces while construction or repair is still unfinished.
inline constexpr uint32_t pieces_working = 0xa;

/// Piece value passed while a build or a mobile build waits on its script bit.
inline constexpr uint32_t pieces_mark_build = 0xa;

/// Piece value passed while a feature waits on its script bit.
inline constexpr uint32_t pieces_mark_feature = 2;

/// Bit ORed into pieces when a mobile build reaches its last state.
inline constexpr uint32_t pieces_mobile_done = 2;

/// Pieces stored while a feature is still being raised.
inline constexpr uint32_t pieces_raising = 2;

/// Extra at or above this keeps the order and retargets it. Below it, the order chats and stops.
inline constexpr int32_t extra_keep = 10000000;

/// Ticks added to the builder's quiet-until time while a build is unfinished.
inline constexpr uint32_t quiet_build = 0x12c;

/// Ticks added to the builder's quiet-until time while a repair is unfinished.
inline constexpr uint32_t quiet_repair = 0x96;

/// Ticks a blocked build waits.
inline constexpr int32_t wait_blocked = 10;

/// Ticks a build or a repair waits between steps.
inline constexpr int32_t wait_step = 1;

/// Limit that makes a blocked build say it is waiting. The limit is then incremented.
inline constexpr int32_t limit_wait_at = 6;

/// Limit above this makes a blocked build say the target is blocked and stop.
inline constexpr int32_t limit_give_up = 30;

/// Added to the limit when the wider footprint test rejects the cell.
inline constexpr int32_t limit_reject = 999;

/// Shift from a footprint to a world offset.
inline constexpr int32_t site_footprint_shift = 19;

/// Shift from a world coordinate to a cell.
inline constexpr int32_t site_cell_shift = 20;

/// Half a cell, added before the cell shift.
inline constexpr int32_t cell_bias = 0x80000;

/// Scale of a target footprint in the reach test.
inline constexpr double site_footprint_scale = 8.0;

/// Scale of the builder footprint in the reach test.
inline constexpr double site_footprint_scale_negative = -8.0;

/// Divisor of a turn rate times a road or water multiplier.
inline constexpr double site_turn_divisor = 65536.0;

/// Factor applied to a worker's time before a build, repair, or feature step.
inline constexpr double worker_scale = 0.03333333;

/// Income below this, with a thin pool, refuses the build.
inline constexpr double income_min = 0.01;

/// Pool ratio below this refuses a build or a feature place.
inline constexpr double pool_min = 0.7;

/// Scale of the spawned definition's build time when the feature limit is clear.
inline constexpr double resurrect_scale = 0.3;

/// Scale from a pool ratio, or a build time, into the order's extra.
inline constexpr double extra_scale = 65536.0;

/// Faces of the park roll.
inline constexpr uint32_t roll_park = 3;

/// Faces of a repair's wait, before adding seven.
inline constexpr uint32_t roll_repair = 15;

/// Ticks added to a repair wait.
inline constexpr int32_t repair_added = 7;

/// Shift of the park sum before it is queued.
inline constexpr int32_t park_shift = 4;

/// Trait bit shifted into the park sum. It is the fly trait.
inline constexpr int32_t park_trait_shift = 11;

/// Highest state a build or a mobile build runs.
inline constexpr uint32_t state_build_last = 4;

/// Highest state a repair runs. One past it returns 7.
inline constexpr uint32_t state_repair_last = 5;

/// Highest state a feature order runs. One past it returns 7.
inline constexpr uint32_t state_feature_last = 6;

/// Seat index at or above this is not a playing seat.
inline constexpr uint32_t seat_limit = 10;

/// Seat status required before a pool can refuse work.
inline constexpr uint8_t seat_ready = 2;

/// Weapon slot cleared before a build turns toward its target.
inline constexpr uint32_t weapon_slot = 3;

/// Divisor of a spawned unit's max health when the feature limit is clear.
inline constexpr uint32_t health_divisor = 10;

/// Health stored when that division is zero.
inline constexpr int16_t health_floor = 1;

/// Bytes copied from a feature name before the first underscore is cut.
inline constexpr int32_t feature_name_scan = 64;

/// Byte that ends the copied feature name.
inline constexpr char feature_name_cut = '_';

/// First byte of the note sent when a feature cell is claimed.
inline constexpr uint8_t feature_note_kind = 0x0c;

/// Second byte of that note.
inline constexpr uint8_t feature_note_code = 3;

/// Mission value that sends the note.
inline constexpr int32_t mission_claim = 3;

/// Plot mark required before a feature cell plays its animation. The map record does not name it.
inline constexpr uint16_t plot_mark_anim = 0x800;

/// Feature word below this is an index. A word at or above it is not.
inline constexpr uint16_t site_feature_word_limit = 0xfffa;

/// Feature word that steps back to the anchor cell.
inline constexpr uint16_t feature_word_anchor = 0xfffe;

/// Motion word bit that scales the turn rate by the road multiplier.
inline constexpr uint16_t site_motion_road = 0x800;

/// Motion word bit that scales the turn rate by the water multiplier.
inline constexpr uint16_t site_motion_water = 0x1000;

/// Added to extra when a repair is in the shift flags and still out of reach, before the cap test.
inline constexpr int32_t repair_extra_step = 1;

/// Extra added on top of that step when the repair is already in reach.
inline constexpr int32_t repair_extra_more = 2;

/// Extra added when a repair steps off under the shift flags.
inline constexpr int32_t repair_extra_off = 3;

/// Cap of that stepped extra. Above it the repair says it failed.
inline constexpr int32_t repair_extra_cap = 10;

/// Activity bits passed with a cancel, a failure, or a finished script step.
inline constexpr uint32_t activity_bits = 8;

/// Dword stored after a script index when a script is queued.
inline constexpr uint32_t script_queue_one = 1;

/// Last argument of one repair step.
inline constexpr uint32_t repair_step_one = 1;

/// Middle argument of the three-argument footprint test.
inline constexpr uint32_t footprint_probe = 0;

/// Repeated argument of the five-argument footprint test.
inline constexpr uint32_t footprint_wide = 1;

/// One order a builder, a mobile builder, a feature crew, or a repair unit carries.
///
/// References to other records are 32-bit slots. The caller resolves a slot
/// through the hooks before a routine follows it.
#pragma pack(push, 1)

struct BuildOrder {
    uint32_t method{};
    uint8_t kind{};
    uint8_t state{};
    uint32_t pieces{};
    int32_t wake_tick{};
    uint32_t bound{};
    uint8_t link[4]{};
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

OA_ASSERT_SIZE(BuildOrder, 0x72);
OA_ASSERT_OFFSET(BuildOrder, kind, 0x4);
OA_ASSERT_OFFSET(BuildOrder, state, 0x5);
OA_ASSERT_OFFSET(BuildOrder, pieces, 0x6);
OA_ASSERT_OFFSET(BuildOrder, link, 0x12);
OA_ASSERT_OFFSET(BuildOrder, target, 0x16);
OA_ASSERT_OFFSET(BuildOrder, pos_x, 0x22);
OA_ASSERT_OFFSET(BuildOrder, pos_y, 0x26);
OA_ASSERT_OFFSET(BuildOrder, pos_z, 0x2a);
OA_ASSERT_OFFSET(BuildOrder, mark_x, 0x2e);
OA_ASSERT_OFFSET(BuildOrder, mark_z, 0x30);
OA_ASSERT_OFFSET(BuildOrder, count, 0x4e);
OA_ASSERT_OFFSET(BuildOrder, extra, 0x52);
OA_ASSERT_OFFSET(BuildOrder, limit, 0x56);

/// Two signed words a feature locate writes.
struct FeatureWords {
    int16_t x{};
    int16_t z{};
};

/// Note sent when a claimed feature cell belongs to mission 3.
#pragma pack(push, 1)

struct FeatureCellNote {
    uint8_t kind{};
    uint8_t code{};
    int16_t cell_x{};
    int16_t cell_z{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(FeatureCellNote, 6);

/// Arguments of one queued script.
///
/// `index` is the byte the name lookup wrote. `one` is the following dword.
/// `subject` is the next pointer. `extra` holds the dwords after that, and
/// `extra_count` is how many of them the call pushed.
struct ScriptCall {
    const char* name{};
    uint8_t index{};
    uint32_t one{};
    KingdomsUnit* subject{};
    uintptr_t extra[8]{};
    int extra_count{};
};

/// Arguments of placing one unit.
struct PlaceCall {
    uint8_t seat{};
    uint16_t type{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    uint32_t zero_a{};
    uint32_t one_a{};
    uint32_t zero_b{};
    uint32_t one_b{};
    uint32_t zero_c{};
};

/// Calls these routines make into other modules.
///
/// An unset call ends the program and names the call. It is never skipped.
/// The order-queue unit binds allocate, fill-facing, attach, rebind, retarget,
/// queue-script, script-index, store-cell, clear-bound, and sleep.
/// Combat binds clear-weapon. The script unit binds run-script, emit, and
/// bind-effect. The map binds the plot, height, kind, and cell-mark calls.
/// Movement binds the motion word and the heading. The unit owner binds
/// definition, seat, side, and unit-at. Features binds the animation field
/// reads. Audio binds chatter. sim-orders-26 binds clear-piece. The unsettled
/// order unit binds mark-unless, start-building, and the two advance calls.
struct ConstructionHooks {
    void* context{};

    /// Forwards the script-bit mark. The whole result is returned.
    ///
    /// When bit 0 of the unit's script bits is clear, the call stores
    /// `pieces | 4` into the order's pieces and returns 2. When the bit is
    /// set, it returns 1 and leaves the order alone. Arguments are the unit,
    /// the order, then `pieces`.
    int32_t (*mark_unless_script_bit)(
        void* context, KingdomsUnit& unit, BuildOrder& order, uint32_t pieces
    ){};

    /// Sets or clears activity bits. The object is the unit. The stack is
    /// `bits`, then `mode`.
    void (*set_activity)(void* context, KingdomsUnit& unit, uint32_t bits, uint32_t mode){};

    /// Says one line. Arguments are the unit, then the key.
    void (*unit_chatter)(void* context, KingdomsUnit& unit, const char* key){};

    /// Starts a named script now. The object is the unit's script. The stack
    /// is the name, then zero, then one.
    void (*run_script)(void* context, KingdomsUnit& unit, const char* name){};

    /// Looks up a script name. Returns the index byte. The whole low byte is
    /// the result the caller stores.
    uint8_t (*script_index)(void* context, const char* name){};

    /// Stores that index as the order's kind and folds the order's marks.
    /// The object is the order. One stack byte.
    void (*retarget)(void* context, BuildOrder& order, uint8_t index){};

    /// Queues the script `call` describes. The name was already looked up.
    void (*queue_script)(void* context, const ScriptCall& call){};

    /// Stores two dwords on the order. The object is the order. The first dword
    /// is the cell for a build and the over word for a feature. The second is
    /// the footprint for a build and the out word for a feature.
    void (*store_cell)(void* context, BuildOrder& order, uint32_t first, uint32_t second){};

    /// Clears the order's bound. The object is the order. One stack dword.
    void (*clear_bound)(void* context, BuildOrder& order, int32_t value){};

    /// Sleeps the order for `ticks`. The object is the order. One stack dword.
    void (*sleep_order)(void* context, BuildOrder& order, int32_t ticks){};

    /// Clears weapon-busy bits. The object is the unit. The stack byte is the
    /// slot mask; 3 clears all three.
    void (*clear_weapon)(void* context, KingdomsUnit& unit, uint32_t slot){};

    /// Tests a footprint. Returns 0 when the cell is rejected. The whole
    /// register is the result. `argc` is 3 or 5, and `args` holds them in
    /// stack order after the unit: zero then the cell, and for five arguments
    /// two further ones.
    int32_t (*test_footprint)(
        void* context, const KingdomsUnit& unit, const uint32_t* args, int argc
    ){};

    /// Snaps a position to the definition. Two pointer arguments, the
    /// definition then the position.
    void (*snap_position)(void* context, const KingdomsUnitDef& definition, int32_t* position){};

    /// Places a unit. Returns the new unit, or null when none was placed.
    /// The returned pointer is what the link is given.
    KingdomsUnit* (*place_unit)(void* context, const PlaceCall& call){};

    /// Links `placed` on the order's link bytes, or clears the link when
    /// `placed` is null. The object is the four link bytes.
    void (*rebind)(void* context, uint8_t* link, KingdomsUnit* placed){};

    /// Counts units of a type on a seat. Returns the count in the whole
    /// register. Stack order is the seat byte, then the type word.
    uint32_t (*count_type)(void* context, uint8_t seat, uint16_t type){};

    /// Whether that count may build. Returns 0 to refuse. Stack order is the
    /// seat byte, then the type word, then the count.
    uint32_t (*allow_type)(void* context, uint8_t seat, uint16_t type, uint32_t count){};

    /// Allocates one order of `bytes`. Null means the store had none.
    BuildOrder* (*allocate_order)(void* context, uint32_t bytes){};

    /// Fills `made` as a facing order. The heading is the low 16 bits. The
    /// name is the script. Two zero points and four zero dwords are pushed
    /// ahead of the subject and the heading byte.
    void (*fill_facing)(
        void* context, BuildOrder& made, const char* name, uint16_t heading, KingdomsUnit* subject
    ){};

    /// Attaches `made` to the unit. `made` is null when the store had none.
    void (*attach_order)(void* context, KingdomsUnit& unit, BuildOrder* made){};

    /// Aims the builder at the order. Arguments are the unit, the order, then
    /// the low 16 bits of the heading delta, zero-extended.
    void (*start_building)(
        void* context, KingdomsUnit& unit, BuildOrder& order, uint32_t heading_delta
    ){};

    /// Applies one build step. Returns nonzero when a spark should play.
    /// Arguments are the builder, the target, then the worker amount.
    int32_t (*advance_build)(
        void* context, KingdomsUnit& builder, KingdomsUnit& target, float amount
    ){};

    /// Applies one repair step. Returns nonzero when a spark should play.
    /// Arguments are the builder, the target, the worker amount, then one.
    int32_t (*advance_repair)(
        void* context, KingdomsUnit& builder, KingdomsUnit& target, float amount, uint32_t one
    ){};

    /// Emits one spark. The object is `machine`. Stack order is `second`, then
    /// `first`.
    void (*emit_effect)(void* context, uint32_t machine, int32_t first, int32_t second){};

    /// Definition of a unit. Null ends the program when a definition is required.
    const KingdomsUnitDef* (*definition_of)(void* context, const KingdomsUnit& unit){};

    /// Seat of a unit. Null ends the program when a seat is required.
    KingdomsPlayer* (*seat_of)(void* context, const KingdomsUnit& unit){};

    /// Side of a definition. Null ends the program when a side is required.
    const KingdomsSide* (*side_of)(void* context, const KingdomsUnitDef& definition){};

    /// Pool of a seat. Null ends the program when a pool is required.
    KingdomsPlayerPool* (*pool_of)(void* context, const KingdomsPlayer& seat){};

    /// Unit for a target slot. Null is a missing target, which is not an error.
    KingdomsUnit* (*unit_at)(void* context, uint32_t slot){};

    /// Motion word at the motion record's flag field. The unit's motion slot
    /// is already known to be set. The low 16 bits are the word.
    uint16_t (*motion_flags)(void* context, const KingdomsUnit& unit){};

    /// Heading from the unit position to the point, on a circle of 65536.
    /// The height is not read. The low 16 bits are the heading. Movement binds
    /// this; the heading routine is not declared on this branch yet.
    uint16_t (*heading_between)(
        void* context, int32_t from_x, int32_t from_z, int32_t to_x, int32_t to_z
    ){};

    /// Whether a mobile build may start on the target. The object is the
    /// builder. One pointer argument, the target. Zero means it may not.
    int32_t (*can_build_mobile)(void* context, KingdomsUnit& builder, KingdomsUnit& target){};

    /// Whether a repair may start on the target. The object is the builder.
    /// One pointer argument, the target. Zero means it may not.
    int32_t (*can_repair)(void* context, KingdomsUnit& builder, KingdomsUnit& target){};

    /// Plot under a position, or null when the position is off the map.
    /// One pointer argument.
    const map::MapPlot* (*plot_at)(void* context, const int32_t* position){};

    /// Plot under a position using the second lookup. One pointer argument.
    const map::MapPlot* (*anchored_plot)(void* context, const int32_t* position){};

    /// Low byte is nonzero when the plot can be resurrected.
    uint8_t (*resurrect_kind)(void* context, const map::MapPlot* plot){};

    /// Low byte is nonzero when the plot can be animated.
    uint8_t (*animate_kind)(void* context, const map::MapPlot* plot){};

    /// Locates the feature under `position`. Writes two signed words into
    /// `over` and two into `out`. The low 16 bits of the result are the
    /// feature id. 0xffff means there is no feature.
    uint32_t (*locate_feature)(
        void* context, const int32_t* position, FeatureWords* over, FeatureWords* out
    ){};

    /// Ground height at a point whose height word is not set yet. Returns the
    /// height added to the feature roll.
    int32_t (*ground_height)(void* context, int32_t x, int32_t z){};

    /// Definition id of a feature name. The low 16 bits are the id. Zero means
    /// the name is absent.
    uint16_t (*definition_id)(void* context, const char* name){};

    /// Dword stored four bytes into an animation record. Zero skips the second
    /// spark. The features owner has not named this field.
    uint32_t (*anim_follow)(void* context, features::FeatureAnimation& anim){};

    /// Stores a decompose time 0x3c bytes into an animation record. The
    /// features owner has not named this field.
    void (*store_decompose)(void* context, features::FeatureAnimation& anim, uint32_t time){};

    /// Copies six pose bytes from 0x20 bytes into the animation onto the
    /// unit's bank, heading, and pitch. The features owner has not named the
    /// source field.
    void (*copy_anim_pose)(void* context, features::FeatureAnimation& anim, KingdomsUnit& unit){};

    /// Marks a plot. The plot is the result of the position lookup. The second
    /// argument is zero. The lookup itself is `plot_at`.
    void (*mark_cell)(void* context, const map::MapPlot* plot, uint32_t zero){};

    /// Mission value of the match. The object is the mission reference. No
    /// stack arguments. The whole register is compared with 3.
    int32_t (*mission_kind)(void* context, uint32_t mission){};

    /// Sends one cell note. Stack order is the seat's network id, then the note.
    void (*send_note)(void* context, uint32_t seat_id, const FeatureCellNote& note){};

    /// Finishes a spawned unit. Arguments are the builder, the spawned unit,
    /// then zero.
    void (*finish_spawn)(
        void* context, KingdomsUnit& builder, KingdomsUnit& spawned, uint32_t zero
    ){};

    /// Binds the purple-death effect on the spawned unit's script machine.
    /// The machine field is 0x198 bytes into the machine. The script owner
    /// has not named that field. Stack order is the effect, then zero.
    void (*bind_effect)(void* context, KingdomsUnit& spawned, uint32_t effect){};

    /// Byte a resurrected unit should face. The whole returned byte is the
    /// heading. Zero means the unit does not turn. Arguments are the builder,
    /// then the target.
    uint8_t (*resurrect_heading)(void* context, KingdomsUnit& builder, KingdomsUnit& target){};

    /// Clears one piece bit. Arguments are the unit, then the order.
    /// sim-orders-26 owns the real routine; its declared signature is a
    /// different record, so this stays a hook until that record is the order.
    void (*clear_piece)(void* context, KingdomsUnit& unit, BuildOrder& order){};
};

/// Match tables, generator state, and calls for one construction step.
///
/// `unit_defs` is indexed by an order count. `feature_defs` is indexed by a
/// feature id. `feature_anims` is indexed by a plot's back-step word.
/// `plots` is the map the claim math measures from. A missing table ends the
/// program and names the table when a step needs it. `random_state` is the
/// generator the caller owns.
struct ConstructionEnv {
    KingdomsGame* game{};
    const KingdomsUnitDef* unit_defs{};
    const KingdomsFeature* feature_defs{};
    features::FeatureAnimation* feature_anims{};
    const map::MapPlot* plots{};
    uint32_t* random_state{};
    ConstructionHooks hooks{};
};

/// Forwards the script-bit mark and returns that result.
///
/// The only call into this routine passes 2 as `pieces`. This routine passes
/// `pieces` through and returns that result unchanged.
///
/// @param unit unit the mark reads
/// @param order order the mark may store into
/// @param pieces value passed as the mark's third argument
/// @param env calls
/// @return the mark's result
[[nodiscard]] int32_t sim_forward_script_bit(
    KingdomsUnit& unit, BuildOrder& order, uint32_t pieces, ConstructionEnv& env
);

/// Builds the unit named by the order's count.
///
/// A unit with no motion returns 7. The cancel bit returns 5 after clearing
/// activity bits. A state above 4 returns 7. State 0 snaps the order onto the
/// definition's footprint, stores the cell, and sets the site pieces. State 1
/// helps an existing target, or places one, or waits when the cell is blocked.
/// State 2 asks the script-bit mark. State 3 applies one worker step. State 4
/// parks when the extra is at the keep threshold.
///
/// @param unit builder
/// @param order build order
/// @param flags command bits
/// @param env tables, generator, and calls
/// @return 0 when the order is retargeted, 1 when a state repeats, 2 when it
///         waits, 5 when it is cancelled or finished, 7 when it cannot run,
///         8 when it fails
[[nodiscard]] int32_t
sim_order_build(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env);

/// Builds the order's target where that target already stands.
///
/// The cancel bit returns 5. A missing, dead, held, or feature target drops
/// the order. State 0 asks whether a mobile build may start. State 1 turns
/// toward the target. State 2 asks the script-bit mark. State 3 applies one
/// worker step. State 4 parks and retargets a mobile build when the extra is
/// at the keep threshold.
///
/// @param unit builder
/// @param order mobile-build order
/// @param flags command bits
/// @param env tables, generator, and calls
/// @return the same codes as sim_order_build
[[nodiscard]] int32_t
sim_order_mobile_build(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env);

/// Raises a feature into a unit, or animates the feature in place.
///
/// The cancel bit returns 5. A position with no feature chats and returns 8.
/// State 0 chooses resurrect or animate from the plot and the builder's
/// capabilities. Later states keep that choice. State 3 picks the unit type
/// and the extra. State 4 spends the pool and may spawn the unit. State 5
/// places it. State 6 faces it and returns 5.
///
/// @param unit builder
/// @param order feature order
/// @param flags command bits
/// @param env tables, generator, and calls
/// @return 1 when a state repeats, 2 when it waits, 5 when it is cancelled or
///         done, 7 when it cannot run, 8 when it fails
[[nodiscard]] int32_t
sim_order_from_feature(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env);

/// Repairs the order's target.
///
/// The cancel bit returns 5. A missing, dead, or held target chats and returns
/// 5. A target whose low flag bits are not ground does the same. A limit above
/// zero that the builder has left returns 5. State 0 asks whether the repair
/// may start. State 1 takes the target's cell and waits. State 2 closes or
/// steps off. State 3 asks the script-bit mark. State 4 applies one repair
/// step while the target is below its max health. State 5 clears activity and
/// returns 5.
///
/// @param unit builder
/// @param order repair order
/// @param flags command bits
/// @param env tables, generator, and calls
/// @return 1 when a state repeats, 2 when it waits, 4 when the state changes,
///         5 when it stops, 7 when it cannot run, 8 when it fails
[[nodiscard]] int32_t
sim_order_repair(KingdomsUnit& unit, BuildOrder& order, uint32_t flags, ConstructionEnv& env);

} // namespace oa::kingdoms::sim::orders
