// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The heading a flying goal asks for, and whether the unit has reached it.
#pragma once

#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/movement/track.hpp"

#include "oa/base/layout.h"

#include <cstdint>

namespace oa::kingdoms::sim::movement {

/// Either of these bits, with a target present, takes the heading from that target.
inline constexpr uint16_t goal_match_heading = 0x0004;

/// The goal names a target. With goal_match_heading, either bit selects it.
inline constexpr uint16_t goal_names_target = 0x0080;

/// Bits that select the target when one is present.
inline constexpr uint16_t goal_follow_target = goal_match_heading | goal_names_target;

/// The heading is the direction from the moving unit to the target's sweet spot.
inline constexpr uint16_t goal_sweet_spot_heading = 0x0002;

/// The heading written is the one stored on the goal.
inline constexpr uint16_t goal_use_stored_heading = 0x0040;

/// Arrival fails while the target is missing.
inline constexpr uint16_t goal_requires_target = 0x0001;

/// Arrival fails when the heights differ by more than one world unit.
inline constexpr uint16_t goal_same_height = 0x0008;

/// Arrival uses the radius stored on the goal. Clear, half a world unit is the limit.
inline constexpr uint16_t goal_own_radius = 0x0010;

/// One world unit, in 16.16. Heights this far apart still count as arrived.
inline constexpr int32_t goal_height_limit = 65536;

/// Half a world unit. A horizontal distance this large still counts as arrived
/// when the goal does not carry its own radius.
inline constexpr double goal_default_reach = 0.5;

/// Scale from a 16.16 position difference to world units.
inline constexpr double goal_position_scale = 1.0 / 65536.0;

#pragma pack(push, 1)

/// One flying goal: the heading and arrival fields, the link, the position and the stand-off.
struct VtolGoal {
    /// Bytes kept ahead of the flag word. Neither heading routine reads them.
    uint8_t carried_prefix[8]{};
    /// Which heading to write, and which arrival checks apply.
    uint16_t flags{};
    /// Radius in world units, used when goal_own_radius is set.
    int16_t arrive_radius{};
    /// Height added when the point is built, in world units. Not read here.
    int16_t height_bias{};
    /// Heading kept on the goal. A full circle is 65536.
    uint16_t stored_heading{};
    /// Piece the point follows. Not read here.
    int16_t piece{};
    /// Unit being steered. Read when the heading is toward the sweet spot.
    oa_ref32 unit{};
    /// First four bytes of the sixteen-byte link.
    uint8_t block_after_unit[4]{};
    /// Unit word of the link. Null when the goal has no target.
    oa_ref32 target{};
    /// Last eight bytes of the sixteen-byte link.
    uint8_t link_rest[8]{};
    /// Position x in 16.16.
    int32_t position_x{};
    /// Position height in 16.16.
    int32_t position_y{};
    /// Position z in 16.16.
    int32_t position_z{};
    /// Last word of the goal.
    int32_t stand_off{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(VtolGoal, 0x36);
OA_ASSERT_OFFSET(VtolGoal, carried_prefix, 0);
OA_ASSERT_OFFSET(VtolGoal, flags, 8);
OA_ASSERT_OFFSET(VtolGoal, arrive_radius, 10);
OA_ASSERT_OFFSET(VtolGoal, height_bias, 12);
OA_ASSERT_OFFSET(VtolGoal, stored_heading, 14);
OA_ASSERT_OFFSET(VtolGoal, piece, 16);
OA_ASSERT_OFFSET(VtolGoal, unit, 18);
OA_ASSERT_OFFSET(VtolGoal, block_after_unit, 22);
OA_ASSERT_OFFSET(VtolGoal, target, 26);
OA_ASSERT_OFFSET(VtolGoal, link_rest, 0x1e);
OA_ASSERT_OFFSET(VtolGoal, position_x, 0x26);
OA_ASSERT_OFFSET(VtolGoal, position_y, 0x2a);
OA_ASSERT_OFFSET(VtolGoal, position_z, 0x2e);
OA_ASSERT_OFFSET(VtolGoal, stand_off, 0x32);

/// Calls the heading pick and the arrival test make.
///
/// Each function that a path calls must be set. A call through an unset one
/// ends the program and names the hook. The program has no path that skips
/// the call.
struct VtolGoalHooks {
    void* context{};

    /// Writes the goal's point. Must be set for the arrival test.
    ///
    /// Called on the goal before the distance is measured. x and z are the
    /// horizontal position and y is the height, each in 16.16. The caller
    /// uses all three words and ignores the point routine's return value.
    void (*goal_point)(void* context, const VtolGoal& goal, WorldPoint& out){};

    /// Writes the target's sweet spot. Must be set when that heading is asked.
    ///
    /// Called with the target. x, height and z are 16.16. No return is used.
    /// The sweet-spot query binds this once piece queries are usable by both
    /// games.
    void (*sweet_spot)(void* context, const KingdomsUnit& target, WorldPoint& out){};
};

/// Writes the heading a flying goal asks the unit to face.
///
/// With a follow bit set and a target present, a sweet-spot request writes the
/// heading from the moving unit's position to that target's sweet spot. Otherwise
/// the stored heading is written when that bit is set, and the target's heading
/// when it is not. With no follow bit, or with no target, the stored heading is
/// written when that bit is set. Nothing is written when the call returns 0.
///
/// The caller resolves the two links. A missing unit ends the program only
/// when the chosen heading needs that unit.
///
/// @param goal the flying goal
/// @param unit the steered unit for the sweet-spot heading
/// @param target the unit named by the target link
/// @param[out] heading receives the heading when the call returns 1
/// @param hooks the sweet-spot query
/// @return 1 when a heading was written, 0 when the unit keeps its heading
/// @quirk The sweet-spot bit does nothing unless a follow bit is set and the
///        target is present.
/// @quirk A sweet-spot request wins over the stored heading.
[[nodiscard]] int32_t sim_pick_goal_heading(
    const VtolGoal& goal,
    const KingdomsUnit* unit,
    const KingdomsUnit* target,
    uint16_t& heading,
    const VtolGoalHooks& hooks
);

/// Reports whether the unit has reached the flying goal.
///
/// The goal's point is read first. The horizontal distance is the square root
/// of the summed squares of the x and z differences, scaled from 16.16 into
/// world units, at 53-bit precision. When the goal carries its own radius, the
/// unit has arrived only when that distance is strictly inside the radius.
/// Otherwise the distance must be at most half a world unit, a missing target
/// fails the call when that bit is set, differing headings fail it when that
/// bit is set, and a height gap of more than one world unit fails it when that
/// bit is set.
///
/// A required but absent target fails arrival before the heading check.
/// Reaching a heading comparison without a target ends the program.
///
/// @param goal the flying goal
/// @param unit the unit being tested, independent of the steered unit link
/// @param target the caller-resolved target, required only when comparing headings
/// @param hooks the goal's point
/// @return 1 when the unit has arrived, 0 when it has not
/// @quirk A distance equal to the goal's own radius has not arrived. A distance
///        equal to half a world unit has arrived.
/// @quirk While the goal carries its own radius, the target, the heading and
///        the height are not checked.
/// @quirk A height difference equal to the most negative 32-bit value still
///        counts as close: that absolute value does not fit in 32 bits, and
///        the comparison sees the bit pattern as negative.
[[nodiscard]] int32_t sim_unit_reaches_goal(
    const VtolGoal& goal,
    const KingdomsUnit& unit,
    const KingdomsUnit* target,
    const VtolGoalHooks& hooks
);

} // namespace oa::kingdoms::sim::movement
