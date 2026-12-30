// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Director (oa/app/replay_index/director.hpp): the fight the camera shows,
// and how the picture moves from one fight to the next.

#include "oa/app/replay_index/director.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>

namespace oa::app::replay_index {

namespace oademo = oa::formats::oademo;

BattleAim battle_aim(std::span<const oademo::BattleEvent> events, uint32_t tick) {
    const auto in_stretch = [&](uint32_t from, uint32_t to) -> const oademo::BattleEvent* {
        const oademo::BattleEvent* best = nullptr;
        for (const oademo::BattleEvent& event : events) {
            if (!oademo::battle_fight(event.kind) || event.tick < from || event.tick > to)
                continue;
            if (best == nullptr || heavier_fight(event, *best))
                best = &event;
        }
        return best;
    };
    const auto later = [](uint32_t from, uint32_t by) {
        return from > std::numeric_limits<uint32_t>::max() - by
                   ? std::numeric_limits<uint32_t>::max()
                   : from + by;
    };
    // The nearest fight in a stretch, by how far its tick is from the moment.
    // An equal tick keeps the heavier fight.
    const auto nearest = [&](uint32_t from, uint32_t to) -> const oademo::BattleEvent* {
        const oademo::BattleEvent* best = nullptr;
        uint32_t best_gap = 0;
        for (const oademo::BattleEvent& event : events) {
            if (!oademo::battle_fight(event.kind) || event.tick < from || event.tick > to)
                continue;
            const uint32_t gap = event.tick >= tick ? event.tick - tick : tick - event.tick;
            if (best == nullptr || gap < best_gap ||
                (gap == best_gap && heavier_fight(event, *best))) {
                best = &event;
                best_gap = gap;
            }
        }
        return best;
    };
    // The latest fight in a stretch. The same tick keeps the heavier fight.
    const auto most_recent = [&](uint32_t from, uint32_t to) -> const oademo::BattleEvent* {
        const oademo::BattleEvent* best = nullptr;
        for (const oademo::BattleEvent& event : events) {
            if (!oademo::battle_fight(event.kind) || event.tick < from || event.tick > to)
                continue;
            if (best == nullptr || event.tick > best->tick ||
                (event.tick == best->tick && heavier_fight(event, *best)))
                best = &event;
        }
        return best;
    };
    const uint32_t ahead = later(tick, battle_look_ahead_ticks);
    const oademo::BattleEvent* chosen = in_stretch(tick, ahead);
    if (chosen == nullptr && tick > 0) {
        const uint32_t trail = tick > battle_trail_ticks ? tick - battle_trail_ticks : 0;
        chosen = most_recent(trail, tick - 1);
    }
    // A minute with no fight in the short windows still shows the battle,
    // not the place the commanders started.
    if (chosen == nullptr) {
        const uint32_t ahead_from =
            ahead == std::numeric_limits<uint32_t>::max() ? ahead : ahead + 1;
        const oademo::BattleEvent* forward = nearest(ahead_from, later(tick, battle_lull_ticks));
        const oademo::BattleEvent* back = nullptr;
        if (tick > battle_trail_ticks) {
            const uint32_t behind = tick > battle_lull_ticks ? tick - battle_lull_ticks : 0;
            back = nearest(behind, tick - battle_trail_ticks - 1);
        }
        if (forward == nullptr)
            chosen = back;
        else if (back == nullptr)
            chosen = forward;
        else {
            const uint32_t forward_gap = forward->tick - tick;
            const uint32_t back_gap = tick - back->tick;
            chosen = forward_gap <= back_gap ? forward : back;
        }
    }
    BattleAim aim;
    if (chosen == nullptr)
        return aim;
    aim.found = true;
    aim.x = chosen->x;
    aim.z = chosen->z;
    aim.tick = chosen->tick;
    return aim;
}

namespace {

/// Tells whether two places are within `pixels` of each other.
///
/// @param ax one place, across the map
/// @param az one place, down the map
/// @param bx the other, across the map
/// @param bz the other, down the map
/// @param pixels the reach
/// @return true when the distance is within the reach
bool near_place(int32_t ax, int32_t az, int32_t bx, int32_t bz, int32_t pixels) noexcept {
    const int64_t across = static_cast<int64_t>(ax) - bx;
    const int64_t down = static_cast<int64_t>(az) - bz;
    const int64_t reach = pixels;
    return across * across + down * down <= reach * reach;
}

/// Tells whether the fight on show is still the fight of the moment.
///
/// A fight older than the trail stretch no longer holds the picture against
/// a newer one, however heavy it was. The quiet minute only finds a place to
/// go when nothing nearer in time is fighting.
///
/// @param view the view
/// @param tick the moment on show
/// @return true while that fight's tick is in the look-ahead or the trail stretch
bool subject_in_range(const DirectorView& view, uint32_t tick) noexcept {
    if (view.subject_tick >= tick)
        return view.subject_tick - tick <= battle_look_ahead_ticks;
    return tick - view.subject_tick <= battle_trail_ticks;
}

/// The fight battle_aim chose, or none.
///
/// @param events the events
/// @param tick the moment on show
/// @return the fight; null when battle_aim finds none
const oademo::BattleEvent*
fight_chosen(std::span<const oademo::BattleEvent> events, uint32_t tick) {
    const BattleAim aim = battle_aim(events, tick);
    if (!aim.found)
        return nullptr;
    const oademo::BattleEvent* chosen = nullptr;
    for (const oademo::BattleEvent& event : events) {
        if (!oademo::battle_fight(event.kind) || event.tick != aim.tick || event.x != aim.x ||
            event.z != aim.z)
            continue;
        if (chosen == nullptr || heavier_fight(event, *chosen))
            chosen = &event;
    }
    return chosen;
}

/// Moves the picture from where the pan started toward the fight.
///
/// The ease is a smoothstep. Its fastest moment stays under one screen a
/// second at 1×. A cut, whose start is the fight, stays there.
///
/// @param[in,out] view the view
/// @param since_cut_ms real time since the pan or cut started
/// @param view_width the picture's width, in map pixels
void ease_pan(DirectorView& view, uint32_t since_cut_ms, int32_t view_width) noexcept {
    if (!view.has_subject)
        return;
    const double across =
        static_cast<double>(view.subject_x) - static_cast<double>(view.pan_from_x);
    const double down = static_cast<double>(view.subject_z) - static_cast<double>(view.pan_from_z);
    const double distance = std::sqrt(across * across + down * down);
    if (distance <= 0.5 || view_width <= 0) {
        view.x = view.subject_x;
        view.z = view.subject_z;
        return;
    }
    // Smoothstep peaks at 1.5 times the average speed. The duration keeps
    // that peak under 0.85 of a screen a second.
    const double screen = static_cast<double>(view_width);
    const double duration_ms = std::max(1.0, 1.5 * distance / (screen * 0.85) * 1000.0);
    const uint32_t elapsed =
        since_cut_ms >= view.pan_origin_ms ? since_cut_ms - view.pan_origin_ms : 0;
    const double along = std::min(1.0, static_cast<double>(elapsed) / duration_ms);
    const double eased = along * along * (3.0 - 2.0 * along);
    view.x =
        static_cast<int32_t>(std::lround(static_cast<double>(view.pan_from_x) + across * eased));
    view.z = static_cast<int32_t>(std::lround(static_cast<double>(view.pan_from_z) + down * eased));
}

} // namespace

BattleAim director_opening(std::span<const oademo::BattleEvent> events) {
    const oademo::BattleEvent* first = nullptr;
    const auto rank = [](const oademo::BattleEvent& event) {
        return std::tuple(
            event.tick,
            event.player > 0 ? event.player : std::numeric_limits<int>::max(),
            event.x,
            event.z
        );
    };
    for (const oademo::BattleEvent& event : events) {
        if (event.kind != oademo::BattleKind::commander)
            continue;
        if (first == nullptr || rank(event) < rank(*first))
            first = &event;
    }
    BattleAim aim;
    if (first == nullptr)
        return aim;
    aim.found = true;
    aim.x = first->x;
    aim.z = first->z;
    aim.tick = first->tick;
    return aim;
}

DirectorView director_view(
    std::span<const oademo::BattleEvent> events,
    uint32_t tick,
    uint32_t since_cut_ms,
    const DirectorView& previous,
    int32_t view_width,
    int32_t view_height
) {
    DirectorView view = previous;
    view.changed = false;
    view.cut = false;
    const oademo::BattleEvent* candidate = fight_chosen(events, tick);
    if (candidate == nullptr) {
        ease_pan(view, since_cut_ms, view_width);
        return view;
    }
    const uint32_t weight = fight_weight(*candidate);
    const bool same =
        view.has_subject &&
        near_place(
            view.subject_x, view.subject_z, candidate->x, candidate->z, director_same_place_pixels
        );
    if (same) {
        // The fight continued nearby. Ease across from the picture as it is.
        // The hold clock stays, so a fast playback cannot strobe on the slide.
        const bool moved = view.subject_x != candidate->x || view.subject_z != candidate->z;
        view.subject_x = candidate->x;
        view.subject_z = candidate->z;
        view.subject_tick = candidate->tick;
        view.subject_weight = weight;
        if (moved) {
            view.pan_from_x = view.x;
            view.pan_from_z = view.z;
            view.pan_origin_ms = since_cut_ms;
        }
        ease_pan(view, since_cut_ms, view_width);
        return view;
    }
    const bool in_range = view.has_subject && subject_in_range(view, tick);
    const bool outweighs =
        !view.has_subject ||
        static_cast<uint64_t>(weight) * director_switch_denominator >=
            static_cast<uint64_t>(view.subject_weight) * director_switch_numerator;
    const bool game_ready = !view.has_subject || (tick >= view.cut_tick &&
                                                  tick - view.cut_tick >= director_min_cut_ticks);
    const bool wall_ready = !view.has_subject || since_cut_ms >= director_hold_ms;
    bool take = !view.has_subject || (game_ready && wall_ready && (!in_range || outweighs));
    if (take && view.has_subject && view.left && tick >= view.left_tick &&
        tick - view.left_tick <= director_return_ticks &&
        near_place(
            candidate->x, candidate->z, view.left_x, view.left_z, director_same_place_pixels
        ))
        take = false;
    if (!take) {
        ease_pan(view, since_cut_ms, view_width);
        return view;
    }
    const bool first = !view.has_subject;
    const int32_t from_x = view.x;
    const int32_t from_z = view.z;
    const double across = static_cast<double>(candidate->x) - static_cast<double>(from_x);
    const double down = static_cast<double>(candidate->z) - static_cast<double>(from_z);
    const double distance = std::sqrt(across * across + down * down);
    const double pan_limit =
        view_width > 0 ? static_cast<double>(view_width) * director_pan_reach_percent / 100.0 : 0.0;
    const int32_t screen = std::max(view_width, view_height);
    const double two_screens = screen > 0 ? static_cast<double>(screen) * 2.0 : 0.0;
    const bool pan = !first && view_width > 0 && distance <= pan_limit && distance <= two_screens;
    if (!first) {
        view.left = true;
        view.left_x = from_x;
        view.left_z = from_z;
        view.left_tick = tick;
    }
    view.has_subject = true;
    view.subject_x = candidate->x;
    view.subject_z = candidate->z;
    view.subject_tick = candidate->tick;
    view.subject_weight = weight;
    view.cut_tick = tick;
    view.changed = true;
    view.cut = !pan;
    view.pan_from_x = pan ? from_x : candidate->x;
    view.pan_from_z = pan ? from_z : candidate->z;
    view.pan_origin_ms = 0;
    view.x = pan ? from_x : candidate->x;
    view.z = pan ? from_z : candidate->z;
    return view;
}

} // namespace oa::app::replay_index
