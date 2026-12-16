// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Waypoint paths, the short remote path, and the flying navigator.
#pragma once

#include "oa/base/layout.h"
#include "oa/kingdoms/sim/movement/grades.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::sim::movement {

/// Waypoints kept when a store asks for more.
inline constexpr int32_t path_waypoint_cap = 0x40;

/// Points on the short remote path. Three pairs sit ahead of its count.
inline constexpr int32_t path_remote_points = 3;

/// A stored path keeps its mark while at least this many points remain.
inline constexpr int32_t path_keep_stored = 2;

/// Seats that have an active-path count. One count per seat.
inline constexpr uint32_t path_seat_count = 10;

/// Arrival advances when the signed squared distance is at most this.
inline constexpr int32_t path_arrive_limit = 0x19;

/// Steps back from the count to the last stored point.
inline constexpr int32_t path_index_back = 1;

/// Arrival compares the unit with this stored point. Index 0 is the first pair.
inline constexpr int32_t path_arrive_index = 1;

/// Shift from a stored pair into a 16.16 world point.
inline constexpr int32_t path_waypoint_shift = 16;

/// Height written into an expanded point.
inline constexpr int32_t path_expand_height = 0;

/// A request at or below this expands nothing.
inline constexpr int32_t path_expand_stop = 0;

/// Mark: at least one waypoint is stored.
inline constexpr uint8_t path_mark_stored = 1;

/// Clears the stored mark and leaves every other mark.
inline constexpr uint8_t path_mark_clear_stored = 0xfe;

/// Mark: this path is in the seat's active-path count.
inline constexpr uint8_t path_mark_counted = 2;

/// Clears the counted mark and leaves every other mark.
inline constexpr uint8_t path_mark_clear_counted = 0xfd;

/// Mark: the path changed.
inline constexpr uint8_t path_mark_changed = 8;

/// Mark: the navigator is holding.
inline constexpr uint8_t path_mark_held = 0x10;

/// Clears the held mark and leaves every other mark.
inline constexpr uint8_t path_mark_clear_held = 0xef;

/// Marks construction keeps. The changed mark is then set.
inline constexpr uint8_t path_mark_kept = 0xe8;

/// A zero argument releases, a nonzero argument engages.
inline constexpr int32_t path_arg_clear = 0;

/// Store asks the path to leave the active count.
inline constexpr int32_t path_note_release = 0;

/// Poll asks the path to enter the active count.
inline constexpr int32_t path_note_engage = 1;

/// Arrival drops this many leading points.
inline constexpr int32_t path_arrive_drop = 1;

/// Poll asks the goal binder for no goal.
inline constexpr int32_t path_bind_none = 0;

/// Mask stored when a goal rejects the unit.
inline constexpr uint32_t path_child_reject = 0x200;

/// Mask stored when a goal accepts the unit.
inline constexpr uint32_t path_child_accept = 0x100;

/// Move word: do not wait before the path becomes active.
inline constexpr uint16_t path_motion_skip_wait = 4;

/// Low byte of the move word. Both class tests clear means a plain move.
inline constexpr uint16_t path_motion_low_class = 0xe0;

/// High byte of the move word. Both class tests clear means a plain move.
inline constexpr uint16_t path_motion_high_class = 7;

/// Low byte of the unit's flag tail. The first wait family.
inline constexpr uint32_t path_order_first = 1;

/// Low byte of the unit's flag tail. The second wait family.
inline constexpr uint32_t path_order_second = 2;

/// Low byte of the unit's flag tail. Hold, and do not become active.
inline constexpr uint32_t path_order_hold = 0xc;

/// First clear of the flag tail, on the rising edge.
inline constexpr uint32_t path_order_clear_first = 0xfffffffeu;

/// Second clear of the flag tail.
inline constexpr uint32_t path_order_clear_second = 0xfffffffdu;

/// Third clear of the flag tail.
inline constexpr uint32_t path_order_clear_third = 0xfffffffbu;

/// Last clear. Only the low byte is masked.
inline constexpr uint32_t path_order_clear_low = 0xf7;

/// Bits above the low byte, kept by that last clear.
inline constexpr uint32_t path_order_low_span = 0xff;

/// Trait that, with water deeper than path_floater_depth, takes the floater wait.
inline constexpr uint32_t path_floater_trait = 0x80000;

/// A floater also needs a minimum water depth above this.
inline constexpr int32_t path_floater_depth = 0;

/// First family, floater: two draw bounds and the extra wait.
inline constexpr uint32_t path_wait_float_a_first = 10;
inline constexpr uint32_t path_wait_float_a_second = 10;
inline constexpr uint32_t path_wait_float_a_extra = 10;

/// First family, plain move word.
inline constexpr uint32_t path_wait_plain_a_first = 10;
inline constexpr uint32_t path_wait_plain_a_second = 10;
inline constexpr uint32_t path_wait_plain_a_extra = 0x14;

/// First family, any other move word.
inline constexpr uint32_t path_wait_other_a_first = 8;
inline constexpr uint32_t path_wait_other_a_second = 8;
inline constexpr uint32_t path_wait_other_a_extra = 10;

/// Second family, floater.
inline constexpr uint32_t path_wait_float_b_first = 8;
inline constexpr uint32_t path_wait_float_b_second = 8;
inline constexpr uint32_t path_wait_float_b_extra = 0x1e;

/// Second family, plain move word.
inline constexpr uint32_t path_wait_plain_b_first = 8;
inline constexpr uint32_t path_wait_plain_b_second = 8;
inline constexpr uint32_t path_wait_plain_b_extra = 0x3c;

/// Second family, any other move word.
inline constexpr uint32_t path_wait_other_b_first = 8;
inline constexpr uint32_t path_wait_other_b_second = 8;
inline constexpr uint32_t path_wait_other_b_extra = 0x1e;

/// With no order bits, wait this long past the stamp, then draw once.
inline constexpr uint32_t path_idle_wait = 0x78;

/// That draw's bound. Zero becomes active. Any other draw waits again.
inline constexpr uint32_t path_idle_draw = 0x78;

/// Zero written into the path counters at construction.
inline constexpr int32_t path_init_clear = 0;

/// Zero written into the motion hold when a path is stored.
inline constexpr int32_t path_hold_clear = 0;

/// Zero written into the remote path's three counters.
inline constexpr int32_t path_remote_clear = 0;

/// Zero written into the flying navigator's second position.
inline constexpr int32_t path_vtol_clear = 0;

/// Zero written through the clear routine's pointer.
inline constexpr int32_t path_dword_clear = 0;

#pragma pack(push, 1)

/// One stored point: horizontal, then vertical.
struct PathWaypoint {
    int16_t x{};
    int16_t z{};
};

OA_ASSERT_SIZE(PathWaypoint, 4);
OA_ASSERT_OFFSET(PathWaypoint, x, 0);
OA_ASSERT_OFFSET(PathWaypoint, z, 2);

/// Motion of one unit. Defined in `class_motion.hpp`. The due word is the hold.
struct Motion;

/// A path of three points.
///
/// The kind, the goal and the unit are the navigator prefix. The three pairs
/// follow that prefix. The count, the spare word and the copied word follow
/// the pairs. Construction zeroes those three words and does not fill the
/// pairs. A count above three does not index past the three pairs.
struct RemotePath {
    uint32_t kind{};
    oa_ref32 goal{};
    oa_ref32 unit{};
    PathWaypoint points[path_remote_points]{};
    int32_t count{};
    int32_t spare{};
    int32_t copied{};
};

OA_ASSERT_SIZE(RemotePath, 0x24);
OA_ASSERT_OFFSET(RemotePath, points, 0xc);
OA_ASSERT_OFFSET(RemotePath, count, 0x18);
OA_ASSERT_OFFSET(RemotePath, spare, 0x1c);
OA_ASSERT_OFFSET(RemotePath, copied, 0x20);

/// A flying navigator: the unit's position, a cleared second position, heading.
///
/// The kind, the goal and the unit are the navigator prefix. A null unit
/// leaves the positions and the heading as they were.
struct VtolNavigator {
    uint32_t kind{};
    oa_ref32 goal{};
    oa_ref32 unit{};
    int32_t pos_x{};
    int32_t pos_y{};
    int32_t pos_z{};
    /// A later step writes the second position. Construction stores zero.
    int32_t next_x{};
    int32_t next_y{};
    int32_t next_z{};
    uint16_t heading{};
};

OA_ASSERT_SIZE(VtolNavigator, 0x26);
OA_ASSERT_OFFSET(VtolNavigator, pos_x, 0xc);
OA_ASSERT_OFFSET(VtolNavigator, next_x, 0x18);
OA_ASSERT_OFFSET(VtolNavigator, heading, 0x24);

#pragma pack(pop)

/// Calls a goal makes. Each one that a path reaches must be set.
///
/// An unset one ends the program and names the call. Nothing here skips it.
/// The goal's own routines bind these. No declared routine owns them yet.
struct PathHooks {
    void* context{};

    /// Asks whether the goal still wants the unit. Whole return, not the low byte.
    ///
    /// Called with the goal slot and the unit the navigator names. A slot of 0
    /// passes a null unit. Zero means the goal rejects the unit.
    int32_t (*goal_accepts)(void* context, oa_ref32 goal, const KingdomsUnit* unit){};

    /// Asks whether the goal is finished. Whole return, not the low byte.
    ///
    /// Called with the goal slot and no further argument. Zero means the
    /// navigator should drop the goal.
    int32_t (*goal_finished)(void* context, oa_ref32 goal){};
};

/// Builds a waypoint path on a navigator.
///
/// The navigator constructor stores the base kind, the unit slot and no goal.
/// The count and the stamp become zero, then the kind becomes the waypoint
/// path. Marks keep the bits in `path_mark_kept`, then the changed mark is set.
///
/// @param[in,out] nav path to build. Marks already on it are masked, not ignored
/// @param unit unit stored on the path. May be null
/// @param units window that gives the unit its slot
/// @return the same path
/// @quirk Bits other than the kept marks are cleared, including a stored path,
///        an active count, and a hold.
Navigator&
path_init_path_navigator(Navigator& nav, const KingdomsUnit* unit, const UnitWindow& units);

/// Copies waypoints onto the path, or clears the stored mark when `count` is zero.
///
/// A zero count asks the goal, when one is set, whether it still wants the
/// unit, and on a reject asks the navigator mark to OR `path_child_reject`.
/// The stored mark is then cleared, and the count is left as it was. A nonzero
/// count is capped at 64 when it is larger, the pairs are copied in order, and
/// the stored mark is set. The path then leaves the active count, the changed
/// mark is set, and a unit slot with motion has its due word cleared.
///
/// @param[in,out] nav path that receives the points
/// @param points pairs to copy. Read only when `count` is nonzero
/// @param count pairs offered. Zero clears the stored mark
/// @param motion motion whose due word is cleared. Ignored when null, or when
///        the path has no unit slot
/// @param seat seat whose active-path count changes when the path was counted
/// @param[in,out] counts one active-path count per seat
/// @param units window that resolves the navigator's unit
/// @param hooks goal accept
/// @param navigator_hooks mark of the goal's child. An unset mark names
///        `sim_or_child_flag`
/// @quirk A count of 64 or more copies 64 pairs.
/// @quirk A negative count ends the program and names `path_store_waypoints`.
void path_store_waypoints(
    Navigator& nav,
    const PathWaypoint* points,
    int32_t count,
    Motion* motion,
    const KingdomsPlayer& seat,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const UnitWindow& units,
    const PathHooks& hooks,
    const NavigatorHooks& navigator_hooks
);

/// Adds or removes this path from the seat's active-path count.
///
/// A nonzero `active` with the counted mark clear increments the seat's count,
/// sets the mark, and clears the low four bits of the unit's `flag_tail`. A
/// zero `active` with the mark set decrements the count and clears the mark.
/// Either argument
/// leaves the path alone when the mark is already in that state.
///
/// @param[in,out] nav path whose counted mark changes
/// @param active zero releases the count. Any other value engages it
/// @param seat seat indexed by its index byte. Read only when the count changes
/// @param[in,out] counts one active-path count per seat
/// @param units window that resolves the navigator's unit. Used on the rising edge
/// @quirk The last clear of `flag_tail` masks the low byte, so bits above it stay.
/// @quirk A seat index at or past the ten counts ends the program and names
///        `active_path_counts`. The count, the mark and `flag_tail` stay as they were.
void path_note_path_active(
    Navigator& nav,
    int32_t active,
    const KingdomsPlayer& seat,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const UnitWindow& units
);

/// Sets or clears the held mark.
///
/// A nonzero `held` sets it, and zero clears it. When the mark would not
/// change, nothing is written. When it changes, the changed mark is set first.
///
/// @param[in,out] nav path whose held mark changes
/// @param held zero clears the mark. Any other value sets it
/// @quirk The changed mark is set only when the held mark changes.
void path_toggle_nav_bit(Navigator& nav, int32_t held);

/// Drops `drop` leading waypoints and slides the rest down.
///
/// A drop of zero writes nothing. The stored mark is cleared when fewer than
/// two points remain. The changed mark is set whenever the drop is nonzero.
///
/// @param[in,out] nav path whose points slide
/// @param drop how many leading points to drop
/// @quirk The pairs past the new count are left as they were.
/// @quirk A drop larger than the count ends the program and names
///        `path_drop_waypoint_prefix`.
void path_drop_waypoint_prefix(Navigator& nav, int32_t drop);

/// Expands stored pairs into 16.16 triples: horizontal, zero, vertical.
///
/// A request at or below zero writes nothing. An index past the stored count
/// repeats the last stored pair. A request above zero with a count at or
/// below zero ends the program and names `path_expand_waypoints`.
///
/// @param nav path whose pairs are read
/// @param[out] out three words per requested point
/// @param request how many points to write
/// @quirk A request above zero does not read a pair when the count is not positive.
void path_expand_waypoints(const Navigator& nav, int32_t* out, int32_t request);

/// Polls the goal, advances a reached point, and arms the path when its wait ends.
///
/// When a goal is set, its accept routine is called with the unit the navigator
/// names. A nonzero return asks the mark to OR `path_child_accept`, then the
/// finished routine runs. A zero from that routine binds no goal. A squared
/// distance of 25 or less, against the point at `path_arrive_index`, drops one
/// leading point. With the goal still set, a skip bit or fewer than two points
/// arms the path at once. Otherwise the first or second order bit selects a
/// wait: two draws, an extra, times the unit's speed byte, added to the stamp.
/// The tick is compared unsigned. The hold bits return without arming. With no
/// order bits, the path waits `path_idle_wait` past the stamp and then arms
/// only when one draw is zero. The order bits are the unit's `flag_tail`.
///
/// @param[in,out] nav path being polled
/// @param game match whose tick is compared
/// @param[in,out] random_state draw state. Advanced once per draw the wait takes
/// @param[in,out] counts one active-path count per seat
/// @param motion move word. Required once a goal is still set
/// @param def speed, floater trait and water depth. Used by a wait
/// @param seat seat whose count changes when the path arms
/// @param units window that resolves the navigator's unit
/// @param hooks goal accept and goal finished
/// @param navigator_hooks child mark, and the search calls the goal binder makes
/// @quirk Arrival reads the high half of the unit's horizontal and vertical
///        position and compares them with the second stored point.
/// @quirk A squared distance that wraps past the top of a signed 32-bit word
///        compares as negative and counts as arrived.
/// @quirk The tick compare is unsigned.
void path_poll_path_goal(
    Navigator& nav,
    const KingdomsGame& game,
    uint32_t& random_state,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const Motion& motion,
    const KingdomsUnitDef& def,
    const KingdomsPlayer& seat,
    const UnitWindow& units,
    const PathHooks& hooks,
    const NavigatorHooks& navigator_hooks
);

/// The local navigator that receives a change in the unit's stop heading.
class LocalNavigator {
  public:

    /// @param route the ground route to invalidate when facing changes
    LocalNavigator(Navigator& route) noexcept : route_(&route) {}

    /// Flying navigators have no ground route to refresh.
    LocalNavigator(LocalFlyer&) noexcept {}

    /// Marks a ground route for the next steering pass.
    void heading_changed() const noexcept;

  private:

    Navigator* route_{};
};

/// Sets a stop heading, marking a ground route only on change.
/// @param[in,out] motion unit movement and facing flags
/// @param[in,out] path navigator attached to the motion
/// @param heading desired orientation in one turn
void set_rest_heading(Motion& motion, LocalNavigator path, uint16_t heading) noexcept;

/// Releases the unit's stop heading without changing its orientation.
/// @param[in,out] motion unit movement and facing flags
/// @param[in,out] path navigator attached to the motion
void clear_rest_heading(Motion& motion, LocalNavigator path) noexcept;

/// Claims a counted route once its search wait has elapsed.
/// @param[in,out] nav ground navigator stamped on a successful claim
/// @param tick current match tick
/// @return the claimed path, or null while uncounted or waiting
[[nodiscard]] Navigator* path_claim_search(Navigator& nav, uint32_t tick) noexcept;

/// Checks the route mark used by the motion and steering passes.
/// @param nav ground navigator
/// @return one when a stored route is marked, zero otherwise
[[nodiscard]] uint32_t path_has_waypoints(const Navigator& nav) noexcept;

/// Reads the navigator's terrain-speed switch.
/// @param nav ground navigator
/// @return one while the held mark is set, zero otherwise
[[nodiscard]] int32_t path_is_held(const Navigator& nav) noexcept;

/// Builds a remote path of three points.
///
/// The navigator constructor stores the base kind, the unit slot and no goal.
/// The kind is then the remote path. The count, the spare word and the
/// copied word become zero.
///
/// @param[in,out] nav remote path to build
/// @param unit unit stored on the path. May be null
/// @param units window that gives the unit its slot
/// @return the same path
RemotePath&
path_init_remote_path(RemotePath& nav, const KingdomsUnit* unit, const UnitWindow& units);

/// @param nav the stored remote route
/// @return one if the route has a segment, zero otherwise
[[nodiscard]] uint32_t path_remote_ready(const RemotePath& nav) noexcept;

/// Drops the first point when the unit reaches the next one.
/// @param[in,out] nav the stored remote route
/// @param unit the unit following that route
/// @quirk The squared distance wraps in one word before the signed comparison.
void path_step_remote(RemotePath& nav, const KingdomsUnit& unit);

/// @param nav the stored remote route
/// @return the complete extra flag word
[[nodiscard]] int32_t path_remote_extra(const RemotePath& nav) noexcept;

/// Expands the remote points into 16.16 triples.
///
/// Same shape as the waypoint expand. A request above zero with a count at
/// or below zero, or a count above three, ends the program and names
/// `path_expand_remote_points`.
///
/// @param nav remote path whose points are read
/// @param[out] out three words per requested point
/// @param request how many points to write
/// @quirk A request above zero does not read a pair when the count is not positive.
void path_expand_remote_points(const RemotePath& nav, int32_t* out, int32_t request);

/// Drops `drop` leading remote points and slides the rest down.
///
/// A drop of zero writes nothing. This path has no marks.
///
/// @param[in,out] nav remote path whose points slide
/// @param drop how many leading points to drop
/// @quirk The pairs past the new count are left as they were.
/// @quirk A drop larger than the count, or a count above three, ends the
///        program and names `path_drop_remote_prefix`.
void path_drop_remote_prefix(RemotePath& nav, int32_t drop);

/// Stores zero through `slot`. The navigator is not read.
///
/// @param[out] slot word cleared
void path_clear_dword(int32_t& slot);

/// Copies the remote path's copied word.
///
/// @param nav remote path
/// @param[out] out receives `copied`
void path_copy_remote_dword(const RemotePath& nav, int32_t& out);

/// Builds a flying navigator.
///
/// The navigator constructor stores the base kind, the unit slot and no goal.
/// The kind becomes the flyer base before the null-unit check. With a unit,
/// the path copies its position and heading and clears the second position.
///
/// @param[in,out] nav flying navigator to build
/// @param unit unit copied onto the navigator. Null leaves the positions alone
/// @param units window that gives the unit its slot
/// @return the same navigator
VtolNavigator&
path_init_vtol_navigator(VtolNavigator& nav, const KingdomsUnit* unit, const UnitWindow& units);

/// Copies the two stored positions and the heading.
///
/// @param nav flying navigator
/// @param[out] position first position, three words
/// @param[out] next second position, three words
/// @param[out] heading heading
void path_copy_vtol_pose(
    const VtolNavigator& nav, int32_t (&position)[3], int32_t (&next)[3], uint16_t& heading
);

/// Ends a waypoint path before returning its navigator to the motion pool.
/// @param[in,out] nav path owned by the departing unit
/// @param game live match holding the current search
/// @param hooks matching search and seat activity services
void path_release_ground_path(
    Navigator& nav, const KingdomsGame& game, const NavigatorHooks& hooks
);

} // namespace oa::kingdoms::sim::movement
