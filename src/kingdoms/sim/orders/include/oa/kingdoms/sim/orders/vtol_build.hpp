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

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::orders {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> vtol_build_not_implemented = {};

/// One world point. x, y, then z.
using VtolVec3 = oa::kingdoms::sim::map::CellPoint;

/// Ten words of a mobile-build issue, first argument first.
///
/// `index` is the low byte of a script name. `position` is the snapped point.
/// `issue_mobile` reads `index` as a byte and returns a byte; a nonzero byte makes
/// the issue stick at 1.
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

/// Eleven words of a park issue, first argument first. The five tail words are zero.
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
/// An unset call ends the program and names the hook. A null goal is still
/// passed to the goal calls: those calls fault when the goal is null, and this
/// unit still makes the call. `find_named_index` returns the low byte it writes.
/// `issue_mobile` returns its low byte. `build_list_has` and `heading_between`
/// return the whole register. `type_id`, `place_byte`, `footprint_height`, and
/// `weapon_slot` return a low byte or a low word, zero-extended here.
struct VtolBuildHooks {
    void* context{};

    /// Definition of a unit. Null ends the program and names `unit definition`.
    const KingdomsUnitDef* (*unit_definition)(void* context, const KingdomsUnit& unit){};

    /// Weapon in a live slot, or null when that slot's weapon is absent.
    const KingdomsWeapon* (*slot_weapon)(void* context, const KingdomsUnit& unit, int32_t slot){};

    /// Low byte of the unit's weapon-slot index.
    uint8_t (*weapon_slot)(void* context, const KingdomsUnit& unit){};

    /// Motion word. Called only when `unit.motion` is nonzero. Bit 0x800 is the
    /// road word and bit 0x1000 is the water word. The motion record does not
    /// name this word yet.
    uint16_t (*motion_word)(void* context, const KingdomsUnit& unit){};

    /// Unit named by a target slot. A zero slot is not looked up.
    KingdomsUnit* (*unit_from_ref)(void* context, uint32_t ref){};

    /// Inclusive units of one seat. The begin and end slots are references.
    VtolUnitSpan (*seat_units)(void* context, const KingdomsPlayer& seat){};

    /// Low byte written for a script name. Zero means the name is absent.
    uint8_t (*find_named_index)(void* context, const char* name){};

    /// Issues one mobile build. The return is a byte.
    uint8_t (*issue_mobile)(void* context, const IssueCall& call){};

    /// Whole register. Nonzero means the definition is on the unit's build list.
    /// The list itself is not indexed here.
    int32_t (*build_list_has)(void* context, KingdomsUnit& unit, uint16_t def_index){};

    /// Type id of a name, or zero when the name is absent. The low 16 bits count.
    uint16_t (*type_id)(void* context, const char* name){};

    /// Plays the named build sound on the current seat.
    void (*play_build_sound)(
        void* context, const char* name, int32_t priority, int32_t repeat, int32_t volume
    ){};

    /// Low byte of the height a yard test left. No arguments.
    uint8_t (*place_byte)(void* context){};

    /// Yard test. The low bit is the accept flag. The other bits are ignored.
    uint32_t (*yard_test)(
        void* context,
        const KingdomsUnitDef& definition,
        uint32_t packed_cell,
        int32_t zero,
        KingdomsPlayer& seat,
        int32_t zero_tail
    ){};

    /// Low byte of the footprint's base height.
    uint8_t (*footprint_height)(
        void* context, const KingdomsUnitDef& definition, uint32_t packed_cell
    ){};

    /// Builds a goal from a point. The return is the goal, which may not be `storage`.
    void* (*init_goal)(void* context, void* storage, KingdomsOrder& order, const VtolVec3& point){};

    /// Stores a limit word on a goal and marks byte 8 with 0x10. A null goal is passed through.
    void (*set_goal_limit)(void* context, void* goal, uint16_t limit){};

    /// Stores a heading word on a goal and marks byte 8 with 0x40. A null goal is passed through.
    void (*set_goal_heading)(void* context, void* goal, uint16_t heading){};

    /// Binds an area goal. Skipped when the allocation was null. The return is the goal.
    void* (*bind_area_goal)(
        void* context,
        void* storage,
        KingdomsOrder& order,
        const VtolVec3& point,
        const VtolVec3& zero
    ){};

    /// Stores a heading word on an area goal and marks byte 8 with 1. A null goal is passed through.
    void (*aim_goal)(void* context, void* goal, uint16_t heading){};

    /// Attaches a goal to an order. The goal may be null.
    void (*attach_goal)(void* context, KingdomsOrder& order, void* goal){};

    /// Clears the order's target and the following dword. The argument is zero.
    /// The object is the callback word; the two stores land four and eight bytes later.
    void (*clear_subject)(void* context, KingdomsOrder& order, int32_t value){};

    /// Nonzero begins the flight. Zero gives the build up when the wait is high.
    int32_t (*begin_query)(void* context, KingdomsUnit& unit, KingdomsUnit& target){};

    /// Notifies the unit. The mobile build passes 3.
    void (*notify_unit)(void* context, KingdomsUnit& unit, int32_t code){};

    /// Turns toward a heading delta. Only the low 16 bits of the delta change.
    /// The declared start-building routine starts a named script instead, so
    /// this call stays a hook.
    void (*turn_toward)(void* context, KingdomsUnit& unit, KingdomsOrder& order, uint32_t delta){};

    /// Starts a flight. The two trailing numbers are zero.
    void (*begin_flight)(
        void* context, KingdomsUnit& unit, KingdomsOrder& order, int32_t zero, int32_t zero_tail
    ){};

    /// Runs a named script on the unit. The object is the unit's script reference.
    void (*run_script)(
        void* context, KingdomsUnit& unit, const char* name, int32_t first, int32_t second
    ){};

    /// Advances construction by one step. Nonzero runs the two script steps.
    int32_t (*advance_build)(void* context, KingdomsUnit& unit, KingdomsUnit& target, float step){};

    /// Steps a script machine. The object is that unit's script machine.
    void (*step_script)(void* context, KingdomsUnit& unit, int32_t first, int32_t second){};

    /// Queues a park order. Eleven words, first argument first.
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

    /// Heading from the first point to the second. The whole register is returned.
    /// Sine and cosine use only the low 16 bits.
    uint32_t (*heading_between)(void* context, const VtolVec3& first, const VtolVec3& second){};

    /// Nonzero takes the formation path. The two numbers are 1 and 5.
    int32_t (*within_span)(void* context, KingdomsUnit& unit, int32_t one, int32_t five){};

    /// Releases a follow. Called when the next order cannot keep it.
    void (*release_follow)(void* context, KingdomsUnit& unit){};
};

/// Piece extent of a VTOL. A road motion word scales by the road multiplier, a
/// water word by the water multiplier, and neither word returns the speed limit.
/// Both words prefer the road. The product keeps the low 32 bits of an arithmetic
/// shift by 16.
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

/// One step of a VTOL reclaim. A live target returns 7. The third word is ignored.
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
/// `altitude_stamp` is the unnamed dword after the unit's sight. It is compared
/// with the match altitude limit and is not read from the unit record.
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
/// `altitude_stamp` is the unnamed dword after the unit's sight. The signed byte
/// `stage` on the unit chooses the step-out. The third word is the order bits.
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
