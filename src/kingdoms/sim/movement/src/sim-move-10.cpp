// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Waypoint paths, the short remote path, and the flying navigator.

#include "oa/kingdoms/sim/movement/path_nav.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/ground.hpp"

#include <cstdint>
#include <cstring>

namespace oa::kingdoms::sim::movement {

namespace {

/// High half of a 16.16 position, widened as a signed word.
[[nodiscard]] int32_t high_half(int32_t position) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(position) >> 16);
}

/// True when the definition is a floater in water deeper than the limit.
[[nodiscard]] bool floater_wait(const KingdomsUnitDef& def) noexcept {
    return (def.trait_flags & path_floater_trait) != 0 && def.min_water_depth > path_floater_depth;
}

/// True when neither class bit of the move word is set.
[[nodiscard]] bool plain_move(const Motion& motion) noexcept {
    const uint16_t word = motion.flags;
    const auto low = static_cast<uint16_t>(static_cast<uint8_t>(word) & path_motion_low_class);
    const auto high = static_cast<uint16_t>((word >> 8) & path_motion_high_class);
    return low == 0 && high == 0;
}

/// Two draws, then whether the tick is still before the deadline.
///
/// The deadline is the sum of the two draws and the extra, times the speed
/// byte, added to the stamp. The compare is unsigned.
[[nodiscard]] bool still_waiting(
    const KingdomsGame& game,
    uint32_t& state,
    uint32_t first_bound,
    uint32_t second_bound,
    uint32_t extra,
    uint32_t speed,
    uint32_t stamp
) noexcept {
    const uint32_t first = oa::base::game_math::random_bounded(state, first_bound);
    const uint32_t second = oa::base::game_math::random_bounded(state, second_bound);
    const uint32_t span = first + extra + second;
    const uint32_t deadline = span * speed + stamp;
    return game.sim_tick < deadline;
}

/// Writes one expanded point from `point` at `out`.
void write_point(int32_t* out, const PathWaypoint& point) noexcept {
    out[0] = static_cast<int32_t>(point.x) << path_waypoint_shift;
    out[1] = path_expand_height;
    out[2] = static_cast<int32_t>(point.z) << path_waypoint_shift;
}

/// The unit a slot names, or null when the slot is empty or past the window.
[[nodiscard]] KingdomsUnit* unit_from_window(const UnitWindow& units, oa_ref32 slot) noexcept {
    if (slot == 0 || units.begin == nullptr || units.end < units.begin) {
        return nullptr;
    }
    const auto last = static_cast<uint32_t>(units.end - units.begin);
    if (slot > last) {
        return nullptr;
    }
    return units.begin + slot;
}

/// The unit the navigator names. A slot that is not a unit ends the program.
[[nodiscard]] KingdomsUnit&
require_navigator_unit(const UnitWindow& units, oa_ref32 slot, const char* failure) noexcept {
    KingdomsUnit* unit = unit_from_window(units, slot);
    if (unit == nullptr) {
        not_implemented(failure);
    }
    return *unit;
}

/// ORs `mask` into the goal's child. An unset mark names `sim_or_child_flag`.
void or_child(const NavigatorHooks& hooks, oa_ref32 goal, uint32_t mask) noexcept {
    if (hooks.mark_goal == nullptr) {
        not_implemented("sim_or_child_flag");
    }
    hooks.mark_goal(hooks.context, goal, mask);
}

/// The pair at `index`. A negative index is the unit slot, read as two words.
[[nodiscard]] PathWaypoint pair_at(const Navigator& nav, int32_t index) noexcept {
    PathWaypoint point{};
    if (index < 0) {
        const uint32_t slot = nav.unit;
        point.x = static_cast<int16_t>(slot);
        point.z = static_cast<int16_t>(slot >> 16);
        return point;
    }
    if (index == 0) {
        point.x = nav.anchor_x;
        point.z = nav.anchor_z;
        return point;
    }
    if (index == 1) {
        point.x = nav.goal_cell_x;
        point.z = nav.goal_cell_z;
        return point;
    }
    const std::size_t at = static_cast<std::size_t>(index - 2) * sizeof point;
    std::memcpy(&point, nav.points + at, sizeof point);
    return point;
}

/// Stores `point` at `index`. Index 0 is the anchor and index 1 is the goal pair.
void put_pair(Navigator& nav, int32_t index, PathWaypoint point) noexcept {
    if (index == 0) {
        nav.anchor_x = point.x;
        nav.anchor_z = point.z;
        return;
    }
    if (index == 1) {
        nav.goal_cell_x = point.x;
        nav.goal_cell_z = point.z;
        return;
    }
    const std::size_t at = static_cast<std::size_t>(index - 2) * sizeof point;
    std::memcpy(nav.points + at, &point, sizeof point);
}

/// The remote pair at `index`. A negative index is the unit slot.
[[nodiscard]] PathWaypoint remote_at(const RemotePath& nav, int32_t index) noexcept {
    if (index < 0) {
        PathWaypoint point{};
        const uint32_t slot = nav.unit;
        point.x = static_cast<int16_t>(slot);
        point.z = static_cast<int16_t>(slot >> 16);
        return point;
    }
    return nav.points[static_cast<std::size_t>(index)];
}

/// Copies the kind, the goal and the unit from the navigator constructor.
void copy_prefix(
    uint32_t& kind,
    oa_ref32& goal,
    oa_ref32& unit,
    const KingdomsUnit* source,
    const UnitWindow& units
) noexcept {
    Navigator base{};
    path_init_navigator(base, source, units);
    kind = base.kind;
    goal = base.goal;
    unit = base.unit;
}

} // namespace

Navigator&
path_init_path_navigator(Navigator& nav, const KingdomsUnit* unit, const UnitWindow& units) {
    path_init_navigator(nav, unit, units);
    const uint8_t kept = static_cast<uint8_t>(nav.flags & path_mark_kept);
    nav.point_count = path_init_clear;
    nav.stamp = static_cast<uint32_t>(path_init_clear);
    nav.kind = navigator_kind_waypoint_path;
    nav.flags = static_cast<uint8_t>(kept | path_mark_changed);
    return nav;
}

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
) {
    if (count < path_arg_clear) {
        not_implemented("path_store_waypoints");
    }
    if (count == path_arg_clear) {
        if (nav.goal != static_cast<oa_ref32>(path_arg_clear)) {
            if (hooks.goal_accepts == nullptr) {
                not_implemented("goal_accepts");
            }
            const KingdomsUnit* seen = unit_from_window(units, nav.unit);
            const int32_t accepted = hooks.goal_accepts(hooks.context, nav.goal, seen);
            if (accepted == path_arg_clear) {
                or_child(navigator_hooks, nav.goal, path_child_reject);
            }
        }
        nav.flags = static_cast<uint8_t>(nav.flags & path_mark_clear_stored);
    } else {
        if (count >= path_waypoint_cap) {
            count = path_waypoint_cap;
        }
        nav.point_count = count;
        for (int32_t index = 0; index < count; ++index) {
            put_pair(nav, index, points[static_cast<std::size_t>(index)]);
        }
        nav.flags = static_cast<uint8_t>(nav.flags | path_mark_stored);
    }
    path_note_path_active(nav, path_note_release, seat, counts, units);
    nav.flags = static_cast<uint8_t>(nav.flags | path_mark_changed);
    if (nav.unit != static_cast<oa_ref32>(path_arg_clear) && motion != nullptr) {
        motion->due = path_hold_clear;
    }
}

void path_note_path_active(
    Navigator& nav,
    int32_t active,
    const KingdomsPlayer& seat,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const UnitWindow& units
) {
    if (active != path_arg_clear) {
        if ((nav.flags & path_mark_counted) != 0) {
            return;
        }
        const uint32_t index = seat.index;
        if (index >= path_seat_count) {
            not_implemented("path_note_path_active: missing active_path_counts");
        }
        KingdomsUnit& unit = require_navigator_unit(
            units, nav.unit, "path_note_path_active: missing navigator unit"
        );
        counts[index] += 1;
        nav.flags = static_cast<uint8_t>(nav.flags | path_mark_counted);
        unit.flag_tail &= path_order_clear_first;
        unit.flag_tail &= path_order_clear_second;
        unit.flag_tail &= path_order_clear_third;
        const uint32_t low = static_cast<uint8_t>(unit.flag_tail) & path_order_clear_low;
        unit.flag_tail = (unit.flag_tail & ~path_order_low_span) | low;
        return;
    }
    if ((nav.flags & path_mark_counted) == 0) {
        return;
    }
    const uint32_t index = seat.index;
    if (index >= path_seat_count) {
        not_implemented("path_note_path_active: missing active_path_counts");
    }
    counts[index] -= 1;
    nav.flags = static_cast<uint8_t>(nav.flags & path_mark_clear_counted);
}

void path_toggle_nav_bit(Navigator& nav, int32_t held) {
    if (held != path_arg_clear) {
        if ((nav.flags & path_mark_held) != 0) {
            return;
        }
        nav.flags = static_cast<uint8_t>(nav.flags | path_mark_changed);
        nav.flags = static_cast<uint8_t>(nav.flags | path_mark_held);
        return;
    }
    if ((nav.flags & path_mark_held) == 0) {
        return;
    }
    nav.flags = static_cast<uint8_t>(nav.flags | path_mark_changed);
    nav.flags = static_cast<uint8_t>(nav.flags & path_mark_clear_held);
}

void path_drop_waypoint_prefix(Navigator& nav, int32_t drop) {
    if (drop == path_arg_clear) {
        return;
    }
    if (drop > nav.point_count) {
        not_implemented("path_drop_waypoint_prefix");
    }
    for (int32_t index = drop; index < nav.point_count; ++index) {
        put_pair(nav, index - drop, pair_at(nav, index));
    }
    nav.point_count -= drop;
    if (nav.point_count < path_keep_stored) {
        nav.flags = static_cast<uint8_t>(nav.flags & path_mark_clear_stored);
    }
    nav.flags = static_cast<uint8_t>(nav.flags | path_mark_changed);
}

void path_expand_waypoints(const Navigator& nav, int32_t* out, int32_t request) {
    if (request > path_expand_stop && nav.point_count <= path_arg_clear) {
        not_implemented("path_expand_waypoints");
    }
    if (request <= path_expand_stop) {
        return;
    }
    for (int32_t index = 0; index < request; ++index) {
        int32_t source = index;
        if (index >= nav.point_count) {
            source = nav.point_count - path_index_back;
        }
        write_point(out + static_cast<std::size_t>(index) * 3, pair_at(nav, source));
    }
}

namespace {

/// Arms the path. The poll's engage argument.
void arm_path(
    Navigator& nav,
    const KingdomsPlayer& seat,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const UnitWindow& units
) {
    path_note_path_active(nav, path_note_engage, seat, counts, units);
}

/// Waits on one family, then arms the path when the deadline has passed.
void wait_then_arm(
    Navigator& nav,
    const KingdomsGame& game,
    uint32_t& state,
    uint32_t first_bound,
    uint32_t second_bound,
    uint32_t extra,
    uint32_t speed,
    const KingdomsPlayer& seat,
    std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> counts,
    const UnitWindow& units
) {
    if (still_waiting(game, state, first_bound, second_bound, extra, speed, nav.stamp)) {
        return;
    }
    arm_path(nav, seat, counts, units);
}

} // namespace

void LocalNavigator::heading_changed() const noexcept {
    if (route_)
        route_->flags |= path_mark_changed;
}

void set_rest_heading(Motion& motion, LocalNavigator path, uint16_t heading) noexcept {
    if ((motion.flags & motion_stop_and_face) &&
        static_cast<uint16_t>(motion.rest_heading) == heading)
        return;
    motion.rest_heading = static_cast<int16_t>(heading);
    motion.flags |= motion_stop_and_face;
    path.heading_changed();
}

void clear_rest_heading(Motion& motion, LocalNavigator path) noexcept {
    if (!(motion.flags & motion_stop_and_face))
        return;
    motion.flags &= static_cast<uint16_t>(~motion_stop_and_face);
    path.heading_changed();
}

Navigator* path_claim_search(Navigator& nav, uint32_t tick) noexcept {
    constexpr uint32_t search_wait = 15;
    if (!(nav.flags & path_mark_counted) || tick < nav.stamp + search_wait)
        return nullptr;
    nav.stamp = tick;
    return &nav;
}

uint32_t path_has_waypoints(const Navigator& nav) noexcept {
    return nav.flags & path_mark_stored;
}

int32_t path_is_held(const Navigator& nav) noexcept {
    return (nav.flags & path_mark_held) != 0;
}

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
) {
    if (nav.goal != static_cast<oa_ref32>(path_arg_clear)) {
        if (hooks.goal_accepts == nullptr) {
            not_implemented("goal_accepts");
        }
        const KingdomsUnit* seen = unit_from_window(units, nav.unit);
        const int32_t accepted = hooks.goal_accepts(hooks.context, nav.goal, seen);
        if (accepted != path_arg_clear) {
            or_child(navigator_hooks, nav.goal, path_child_accept);
            if (hooks.goal_finished == nullptr) {
                not_implemented("goal_finished");
            }
            const int32_t finished = hooks.goal_finished(hooks.context, nav.goal);
            if (finished == path_arg_clear) {
                path_bind_goal(
                    nav, static_cast<oa_ref32>(path_bind_none), units, game, navigator_hooks
                );
            }
        }
    }
    constexpr auto missing_unit = "path_poll_path_goal: missing navigator unit";
    if (nav.point_count >= path_keep_stored) {
        const KingdomsUnit& unit = require_navigator_unit(units, nav.unit, missing_unit);
        const PathWaypoint arrived = pair_at(nav, path_arrive_index);
        const int32_t dx = high_half(unit.pos_x) - static_cast<int32_t>(arrived.x);
        const int32_t dz = high_half(unit.pos_z) - static_cast<int32_t>(arrived.z);
        const uint32_t sum = static_cast<uint32_t>(dx) * static_cast<uint32_t>(dx) +
                             static_cast<uint32_t>(dz) * static_cast<uint32_t>(dz);
        if (static_cast<int32_t>(sum) <= path_arrive_limit) {
            path_drop_waypoint_prefix(nav, path_arrive_drop);
        }
    }
    if (nav.goal == static_cast<oa_ref32>(path_arg_clear)) {
        return;
    }
    const uint16_t word = motion.flags;
    const auto motion_low = static_cast<uint8_t>(word);
    if ((motion_low & path_motion_skip_wait) != 0 || nav.point_count < path_keep_stored) {
        arm_path(nav, seat, counts, units);
        return;
    }
    const KingdomsUnit& ordered = require_navigator_unit(units, nav.unit, missing_unit);
    const auto order = static_cast<uint8_t>(ordered.flag_tail);
    const uint32_t speed = def.speed_byte;
    if ((order & path_order_first) != 0) {
        if (floater_wait(def)) {
            wait_then_arm(
                nav,
                game,
                random_state,
                path_wait_float_a_first,
                path_wait_float_a_second,
                path_wait_float_a_extra,
                speed,
                seat,
                counts,
                units
            );
            return;
        }
        if (plain_move(motion)) {
            wait_then_arm(
                nav,
                game,
                random_state,
                path_wait_plain_a_first,
                path_wait_plain_a_second,
                path_wait_plain_a_extra,
                speed,
                seat,
                counts,
                units
            );
            return;
        }
        wait_then_arm(
            nav,
            game,
            random_state,
            path_wait_other_a_first,
            path_wait_other_a_second,
            path_wait_other_a_extra,
            speed,
            seat,
            counts,
            units
        );
        return;
    }
    if ((order & path_order_second) != 0) {
        if (floater_wait(def)) {
            wait_then_arm(
                nav,
                game,
                random_state,
                path_wait_float_b_first,
                path_wait_float_b_second,
                path_wait_float_b_extra,
                speed,
                seat,
                counts,
                units
            );
            return;
        }
        if (plain_move(motion)) {
            wait_then_arm(
                nav,
                game,
                random_state,
                path_wait_plain_b_first,
                path_wait_plain_b_second,
                path_wait_plain_b_extra,
                speed,
                seat,
                counts,
                units
            );
            return;
        }
        wait_then_arm(
            nav,
            game,
            random_state,
            path_wait_other_b_first,
            path_wait_other_b_second,
            path_wait_other_b_extra,
            speed,
            seat,
            counts,
            units
        );
        return;
    }
    if ((order & path_order_hold) != 0) {
        return;
    }
    const uint32_t due = nav.stamp + path_idle_wait;
    if (game.sim_tick < due) {
        return;
    }
    if (oa::base::game_math::random_bounded(random_state, path_idle_draw) !=
        static_cast<uint32_t>(path_arg_clear)) {
        return;
    }
    arm_path(nav, seat, counts, units);
}

RemotePath&
path_init_remote_path(RemotePath& nav, const KingdomsUnit* unit, const UnitWindow& units) {
    copy_prefix(nav.kind, nav.goal, nav.unit, unit, units);
    nav.kind = navigator_kind_remote_path;
    nav.count = path_remote_clear;
    nav.spare = path_remote_clear;
    nav.copied = path_remote_clear;
    return nav;
}

uint32_t path_remote_ready(const RemotePath& nav) noexcept {
    return nav.count >= 2;
}

void path_step_remote(RemotePath& nav, const KingdomsUnit& unit) {
    if (!path_remote_ready(nav))
        return;
    const auto dx = static_cast<uint32_t>(high_half(unit.pos_x) - nav.points[1].x);
    const auto dz = static_cast<uint32_t>(high_half(unit.pos_z) - nav.points[1].z);
    constexpr int32_t radius_squared = 25;
    if (static_cast<int32_t>(dx * dx + dz * dz) <= radius_squared)
        path_drop_remote_prefix(nav, 1);
}

int32_t path_remote_extra(const RemotePath& nav) noexcept {
    return nav.spare;
}

void path_expand_remote_points(const RemotePath& nav, int32_t* out, int32_t request) {
    if (nav.count > path_remote_points) {
        not_implemented("path_expand_remote_points");
    }
    if (request > path_expand_stop && nav.count <= path_arg_clear) {
        not_implemented("path_expand_remote_points");
    }
    if (request <= path_expand_stop) {
        return;
    }
    for (int32_t index = 0; index < request; ++index) {
        int32_t source = index;
        if (index >= nav.count) {
            source = nav.count - path_index_back;
        }
        write_point(out + static_cast<std::size_t>(index) * 3, remote_at(nav, source));
    }
}

void path_drop_remote_prefix(RemotePath& nav, int32_t drop) {
    if (nav.count > path_remote_points) {
        not_implemented("path_drop_remote_prefix");
    }
    if (drop == path_arg_clear) {
        return;
    }
    if (drop > nav.count) {
        not_implemented("path_drop_remote_prefix");
    }
    for (int32_t index = drop; index < nav.count; ++index) {
        nav.points[static_cast<std::size_t>(index - drop)] =
            nav.points[static_cast<std::size_t>(index)];
    }
    nav.count -= drop;
}

void path_clear_dword(int32_t& slot) {
    slot = path_dword_clear;
}

void path_copy_remote_dword(const RemotePath& nav, int32_t& out) {
    out = nav.copied;
}

VtolNavigator&
path_init_vtol_navigator(VtolNavigator& nav, const KingdomsUnit* unit, const UnitWindow& units) {
    copy_prefix(nav.kind, nav.goal, nav.unit, unit, units);
    nav.kind = navigator_kind_vtol_base;
    if (unit == nullptr) {
        return nav;
    }
    nav.pos_x = unit->pos_x;
    nav.pos_y = unit->pos_y;
    nav.pos_z = unit->pos_z;
    nav.next_x = path_vtol_clear;
    nav.next_y = path_vtol_clear;
    nav.next_z = path_vtol_clear;
    nav.heading = unit->heading;
    return nav;
}

void path_copy_vtol_pose(
    const VtolNavigator& nav, int32_t (&position)[3], int32_t (&next)[3], uint16_t& heading
) {
    position[0] = nav.pos_x;
    position[1] = nav.pos_y;
    position[2] = nav.pos_z;
    next[0] = nav.next_x;
    next[1] = nav.next_y;
    next[2] = nav.next_z;
    heading = nav.heading;
}

void path_release_ground_path(
    Navigator& nav, const KingdomsGame& game, const NavigatorHooks& hooks
) {
    nav.kind = navigator_kind_waypoint_path;
    if (!hooks.release_search)
        not_implemented("release_search");
    hooks.release_search(hooks.context, game.ai_search, &nav);
    if (!hooks.set_navigator_active)
        not_implemented("set_navigator_active");
    hooks.set_navigator_active(hooks.context, &nav, 0);
    nav.kind = navigator_kind_base;
}

} // namespace oa::kingdoms::sim::movement
