// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where the camera that follows a recording's battle looks. The same rules
// for every game: a pure function of the timeline and the moment on show.
#pragma once

#include "oa/formats/oademo/timeline_index.hpp"

#include <cstdint>
#include <span>

namespace oa::app::replay_index {

/// How far ahead of the moment on show the camera looks for a fight, in
/// ticks: eight seconds.
inline constexpr uint32_t battle_look_ahead_ticks = 240;

/// How long a fight that has just passed still holds the camera, in ticks:
/// ten seconds.
inline constexpr uint32_t battle_trail_ticks = 300;

/// How far a quiet stretch still follows the battle, in ticks: one minute.
///
/// Inside it the nearest fight is shown, a fight ahead of the moment when
/// one ahead and one behind are equally close. Beyond it the camera has no
/// fight to follow.
inline constexpr uint32_t battle_lull_ticks = 1800;

/// Where the camera that follows the battle should look.
struct BattleAim {
    /// A fight was found.
    bool found{};
    /// Its place across the map, in map pixels.
    int32_t x{};
    /// Its place down the map, on the row the picture draws.
    int32_t z{};
    /// The tick of the fight it chose.
    uint32_t tick{};
};

/// Chooses the fight to show at a moment.
///
/// A fight in the next battle_look_ahead_ticks wins, the heaviest first. When
/// that stretch is quiet, the most recent fight in the battle_trail_ticks
/// just passed is shown. When both are quiet, the nearest fight inside
/// battle_lull_ticks is shown, the one ahead when the two are equally far.
/// A commander being placed or lost is not a fight.
///
/// @param events the index's battle events
/// @param tick the moment on show
/// @return the place; found is false when no fight is in those stretches
[[nodiscard]] BattleAim
battle_aim(std::span<const oa::formats::oademo::BattleEvent> events, uint32_t tick);

/// The place Director shows before it has a fight to follow: the start of
/// the first commander the index names, the lowest player number first on
/// the same tick. The opening then shows a base rather than wherever the
/// picture happened to be.
///
/// @param events the index's battle events
/// @return the commander's place; `found` is false when the index names none
[[nodiscard]] BattleAim director_opening(std::span<const oa::formats::oademo::BattleEvent> events);

/// The fewest ticks of the battle between two cuts: 4 seconds. The same
/// count the planner uses (`min_cut_ticks`).
inline constexpr uint32_t director_min_cut_ticks = 120;

/// How much a new fight must outweigh the one on show before the camera
/// leaves it: numerator over denominator, 1.5. The planner's switch ratio.
inline constexpr uint32_t director_switch_numerator = 3;
inline constexpr uint32_t director_switch_denominator = 2;

/// The farthest a new fight may be for a pan rather than a cut, in percent
/// of the picture's width. The planner's `pan_reach_percent`. A move farther
/// than this, or farther than about two screens, is a cut.
inline constexpr uint32_t director_pan_reach_percent = 75;

/// The least real time a view is held, in milliseconds: a second and a half.
/// A fast playback waits this long rather than cutting on every fight.
inline constexpr uint32_t director_hold_ms = 1500;

/// How long a place just left is not shown again, in ticks: 10 seconds.
inline constexpr uint32_t director_return_ticks = 300;

/// Two places this close, in map pixels, are the same subject. A move no
/// farther than this is not a cut.
inline constexpr int32_t director_same_place_pixels = 64;

/// Where Director is looking, and the fight it is following.
///
/// Passed back in as `previous`, so each step stays a pure function of its
/// arguments.
struct DirectorView {
    /// A fight is being followed.
    bool has_subject{};
    /// This step left the previous fight for another.
    bool changed{};
    /// The new fight was far enough to cut. False for a pan, and when the
    /// fight did not change.
    bool cut{};
    /// The place the picture shows, across the map, in map pixels.
    int32_t x{};
    /// The place the picture shows, down the map.
    int32_t z{};
    /// The fight being followed, across the map.
    int32_t subject_x{};
    /// The fight being followed, down the map.
    int32_t subject_z{};
    /// The tick of that fight.
    uint32_t subject_tick{};
    /// Its weight. At least 1 while a fight is followed.
    uint32_t subject_weight{};
    /// The tick of the last cut or pan.
    uint32_t cut_tick{};
    /// A place was left. The camera does not go back there inside
    /// director_return_ticks.
    bool left{};
    /// The place the picture showed when it left, across the map.
    int32_t left_x{};
    /// The place the picture showed when it left, down the map.
    int32_t left_z{};
    /// The tick it left.
    uint32_t left_tick{};
    /// Where the current pan started, across the map. A cut starts on the fight.
    int32_t pan_from_x{};
    /// Where the current pan started, down the map.
    int32_t pan_from_z{};
    /// The `since_cut_ms` at which this pan segment started. A change that
    /// restarts the caller's clock leaves this at 0. A fight that continues
    /// nearby starts a segment without restarting that clock.
    uint32_t pan_origin_ms{};
};

/// Follows one fight.
///
/// The fight on show is kept while it is ahead inside battle_look_ahead_ticks
/// or behind inside battle_trail_ticks. While it is, another fight takes the
/// picture only when it outweighs that one by
/// director_switch_numerator / director_switch_denominator. An older fight
/// gives way to the fight battle_aim names. Either way the picture changes
/// only once director_min_cut_ticks of the battle and director_hold_ms of
/// real time have passed since the last change. With nothing ahead, the most
/// recent fight behind is the one a new view may take. A fight within
/// director_same_place_pixels is the same subject: the picture eases across
/// and the hold is not started again. A fight within
/// director_pan_reach_percent of the picture's width, and within about two
/// screens, is eased to. Anything farther is a cut. A place just left is not
/// taken again inside director_return_ticks. The first fight is taken at once.
///
/// @param events the index's battle events
/// @param tick the moment on show
/// @param since_cut_ms real time since the last change, in milliseconds
/// @param previous the view the last call returned; a default view at the start
/// @param view_width the picture's width, in map pixels; 0 makes every move a cut
/// @param view_height the picture's height, in map pixels
/// @return the view to show. `x` and `z` are the picture's middle.
[[nodiscard]] DirectorView director_view(
    std::span<const oa::formats::oademo::BattleEvent> events,
    uint32_t tick,
    uint32_t since_cut_ms,
    const DirectorView& previous,
    int32_t view_width,
    int32_t view_height
);

/// The weight of a fight: an engagement's health, or what a loss cost.
///
/// @param event a fight
/// @return the weight, at least 1
[[nodiscard]] inline uint32_t fight_weight(const oa::formats::oademo::BattleEvent& event) noexcept {
    if (event.kind == oa::formats::oademo::BattleKind::engagement && event.amount > 0)
        return static_cast<uint32_t>(event.amount);
    if (event.metal != 0)
        return event.metal;
    if (event.health != 0)
        return event.health;
    return 1;
}

/// Tells whether one fight should be shown instead of another.
///
/// @param event the candidate
/// @param best the one held so far
/// @return true when the candidate is heavier, or as heavy and earlier
[[nodiscard]] inline bool heavier_fight(
    const oa::formats::oademo::BattleEvent& event, const oa::formats::oademo::BattleEvent& best
) noexcept {
    const uint32_t weight = fight_weight(event);
    const uint32_t held = fight_weight(best);
    if (weight != held)
        return weight > held;
    if (event.tick != best.tick)
        return event.tick < best.tick;
    if (event.x != best.x)
        return event.x < best.x;
    return event.z < best.z;
}

} // namespace oa::app::replay_index
