// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// VTOL reclaim, mobile build, and the footprint a build command probes.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/core/combat.hpp"
#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/map/cells.hpp"
#include "oa/kingdoms/sim/map/terrain.hpp"
#include "oa/kingdoms/sim/orders/order_pieces.hpp"
#include "oa/kingdoms/sim/orders/order_queue.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::orders {

/// One world point. x, y, then z.
using VtolVec3 = oa::kingdoms::sim::map::CellPoint;

/// One mobile-build issue.
///
/// `index` is the script index and `position` the snapped point. The issue sticks
/// at 1 when `issue_mobile` returns nonzero for it.
struct IssueCall {
    uint8_t index{};
    int32_t select_wide{};
    int32_t select_bit{};
    KingdomsUnit* unit{};
    int32_t zero{};
    const VtolVec3* position{};
    uint32_t order_def{};
    int32_t priority{};
    int32_t argument{};
    int32_t one{};
};

/// One park issue. The five tail values are zero.
struct ParkCall {
    uint8_t index{};
    int32_t one{};
    KingdomsUnit* target{};
    int32_t gap_a{};
    int32_t gap_b{};
    int32_t distance{};
    int32_t tail_0{};
    int32_t tail_1{};
    int32_t tail_2{};
    int32_t tail_3{};
    int32_t tail_4{};
};

/// The select word of a mobile-build command. The word sits at byte 8.
#pragma pack(push, 1)

struct MobileBuildSource {
    uint32_t head{};
    uint32_t mid{};
    uint32_t select_bits{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(MobileBuildSource, 12);
OA_ASSERT_OFFSET(MobileBuildSource, select_bits, 8);

/// Inclusive units of one seat. Empty when `end` is before `begin`.
using VtolUnitSpan = oa::kingdoms::sim::map::UnitWindow;

/// Calls these routines make into other parts of the match.
///
/// An unset call ends the program and names the hook.
struct VtolBuildHooks {
    void* context{};

    /// Definition of a unit. Null ends the program and names `unit definition`.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Weapon in a live slot, or null when that slot's weapon is absent.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// Selected weapon slot of the unit.
    uint8_t (*weapon_slot)(void* context, const KingdomsUnit& unit){};

    /// Flags of the unit's motion. Called only for a unit with motion. Bit
    /// 0x800 means the unit is on a road and bit 0x1000 that it is on water.
    uint16_t (*motion_word)(void* context, const KingdomsUnit& unit){};

    /// Unit named by a target slot. A zero slot is not looked up.
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref){};

    /// Inclusive units of one seat. The begin and end slots are references.
    VtolUnitSpan (*seat_units)(void* context, const KingdomsPlayer& seat){};

    /// Script index of an order name. Zero means the name is absent.
    uint8_t (*find_named_index)(void* context, const char* name){};

    /// Issues one mobile build. Returns nonzero when an order already queued at
    /// the place was removed instead.
    uint8_t (*issue_mobile)(void* context, const IssueCall& call){};

    /// Nonzero when the unit can build the definition.
    int32_t (*build_list_has)(void* context, KingdomsUnit& unit, uint16_t def_index){};

    /// Type id of a name, or zero when the name is absent.
    uint16_t (*type_id)(void* context, const char* name){};

    /// Plays the named build sound on the current seat.
    void (*play_build_sound)(
        void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume
    ){};

    /// Ground height the last accepted yard test found.
    uint8_t (*place_byte)(void* context){};

    /// Tests the yard of a building on the cells. The low bit is the accept
    /// flag and the other bits are ignored. `zero` names no unit that may
    /// already hold the cells. A `zero_tail` of 0 refuses a cell held by a unit
    /// that can move.
    uint32_t (*yard_test)(
        void* context,
        const KingdomsUnitDef& definition,
        uint32_t packed_cell,
        int32_t zero,
        KingdomsPlayer& seat,
        int32_t zero_tail
    ){};

    /// Base height of the footprint.
    uint8_t (*footprint_height)(
        void* context, const KingdomsUnitDef& definition, uint32_t packed_cell
    ){};

    /// Builds a goal from a point. The return is the goal, which may not be `storage`.
    void* (*init_goal)(void* context, void* storage, KingdomsOrder& order, const VtolVec3& point){};

    /// Sets the goal's arrival radius. A null goal is passed through.
    void (*set_goal_limit)(void* context, void* goal, uint16_t limit){};

    /// Sets the goal's heading. A null goal is passed through.
    void (*set_goal_heading)(void* context, void* goal, uint16_t heading){};

    /// Builds a sliding goal that starts at `point` and moves by `zero` each tick.
    /// Skipped when there is no storage. The return is the goal.
    void* (*bind_area_goal)(
        void* context,
        void* storage,
        KingdomsOrder& order,
        const VtolVec3& point,
        const VtolVec3& zero
    ){};

    /// Sets the heading of a sliding goal. A null goal is passed through.
    void (*aim_goal)(void* context, void* goal, uint16_t heading){};

    /// Attaches a goal to an order. The goal may be null.
    void (*attach_goal)(void* context, KingdomsOrder& order, void* goal){};

    /// Clears the order's target. `value` is zero.
    void (*clear_subject)(void* context, KingdomsOrder& order, int32_t value){};

    /// Nonzero when the unit can help build the target, which begins the flight.
    /// Zero gives the build up when the wait is high.
    int32_t (*begin_query)(void* context, KingdomsUnit& unit, KingdomsUnit& target){};

    /// Tells the orders and goals that follow the unit about the event `code`.
    /// The mobile build passes 3.
    void (*notify_unit)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Starts the unit's StartBuilding script with the turn it must make and
    /// marks the order as building. The low 16 bits of `delta` count.
    void (*turn_toward)(void* context, KingdomsUnit& unit, KingdomsOrder& order, uint32_t delta){};

    /// Starts a flight. `zero` is not read. A nonzero `zero_tail` skips the
    /// BeginFlight script. Both are zero here.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t zero, int32_t zero_tail
    ){};

    /// Starts the unit's script `name`. `first` is 0, for no callback. A nonzero
    /// `second` runs the script at once.
    void (*run_script)(
        void* context, KingdomsUnit& unit, const char* name, int32_t first, int32_t second
    ){};

    /// Advances construction by one step. Nonzero emits the two bursts of
    /// sparks.
    int32_t (*advance_build)(void* context, KingdomsUnit& unit, KingdomsUnit& target, float step){};

    /// Emits sparks at the unit's model. `first` is 0 at the builder and 1 at
    /// the target. `second` is 0, for the side's own picture.
    void (*step_script)(void* context, KingdomsUnit& unit, int32_t first, int32_t second){};

    /// Queues a park order.
    void (*queue_park)(void* context, const ParkCall& call){};

    /// Posts a construction line for a unit.
    void (*chatter)(void* context, KingdomsUnit& unit, const char* text){};

    /// Searches a rectangle. Zero means nothing was found. The found point is written to `out`.
    int32_t (*search_area)(
        void* context,
        KingdomsUnit& unit,
        const VtolVec3& corner0,
        const VtolVec3& corner1,
        VtolVec3& out
    ){};

    /// Heading from the first point to the second, on a circle of 65536. The low
    /// 16 bits count.
    uint32_t (*heading_between)(void* context, const VtolVec3& first, const VtolVec3& second){};

    /// Nonzero when the unit is outside its formation's span, which takes the
    /// formation path. `one` is 1, which measures from the listed units, and
    /// `five` is 5, the loosest span.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t one, int32_t five){};

    /// Takes the unit out of the listed members of its squad. Called when the
    /// next order cannot keep it.
    void (*release_follow)(void* context, KingdomsUnit& unit){};
};

/// Speed limit of a flying unit. On a road it is scaled by the road multiplier
/// and on water by the water multiplier. Elsewhere it is the definition's speed
/// limit. The road is tested first. The product keeps the low 32 bits of an
/// arithmetic shift by 16.
[[nodiscard]] int32_t sim_vtol_piece_extent(
    const KingdomsUnit& unit, const KingdomsUnitDef& definition, uint16_t motion_word
);

/// Snaps the build footprint to the cursor and stores the rectangle on the match.
///
/// The horizontal snap reads `point_x` and the vertical snap reads `point_y`.
/// `point_z` is not used. The rectangle's height is written to both `drag_z0` and
/// `drag_z1`. The return is command bit 7 after the yard test replaces it.
[[nodiscard]] uint32_t sim_probe_build_footprint(
    KingdomsGame& game,
    const KingdomsUnitDef* definitions,
    int32_t definition_count,
    const VtolBuildHooks& hooks
);

/// Adjusts a named build count on one unit, and plays addbuild or subbuild when the unit's
/// seat is the periodic seat. A weapon name adjusts that weapon slot. Any other
/// name adjusts the type id, or does nothing when the type is absent.
void sim_issue_build_by_name(
    const char* name,
    KingdomsUnit& unit,
    int32_t amount,
    const KingdomsGame& game,
    OrderPieceEnv& pieces,
    const VtolBuildHooks& hooks
);

/// Issues a mobile build to each selected builder of the local seat.
///
/// The walk is inclusive. A builder that already holds this build with a high
/// wait is skipped. The return sticks at 1 once any issue returns a nonzero byte.
[[nodiscard]] uint8_t sim_issue_mobile_build(
    const MobileBuildSource& source,
    int32_t argument,
    KingdomsGame& game,
    const KingdomsUnitDef* definitions,
    int32_t definition_count,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
);

/// One step of a VTOL reclaim. A live target returns 7. `order_bits` is not read.
[[nodiscard]] int32_t sim_order_vtol_reclaim(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    OrderQueueEnv& env,
    std::span<const oa::kingdoms::sim::map::MapPlot> plots,
    const VtolBuildHooks& hooks
);

/// One step of a VTOL reclaim over an area.
///
/// `altitude_stamp` is the altitude the unit is holding. It is compared with
/// the match's altitude limit.
[[nodiscard]] int32_t sim_order_vtol_reclaim_area(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    int32_t altitude_stamp,
    KingdomsGame& game,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
);

/// One step of a VTOL mobile build.
///
/// `altitude_stamp` is the altitude the unit is holding. The signed `stage` of
/// the unit chooses the step-out.
[[nodiscard]] int32_t sim_order_vtol_mobile_build(
    KingdomsUnit& unit,
    KingdomsOrder& order,
    uint32_t order_bits,
    int32_t altitude_stamp,
    KingdomsGame& game,
    uint32_t& random_state,
    OrderQueueEnv& env,
    const VtolBuildHooks& hooks
);

} // namespace oa::kingdoms::sim::orders
