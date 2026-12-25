// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/game_math/wrap.hpp"
#include <cstdint>

namespace oa::base::geometry {

/// Saves the camera origin and marks the numbered slot occupied.
/// @param[in,out] slots owner of the four camera positions
/// @param slot zero-based bookmark index in the range 0 to 3
/// @param x horizontal origin
/// @param y vertical origin
template <class Slots>
void store_camera_slot(Slots& slots, int32_t slot, int32_t x, int32_t y) noexcept {
    slots.camera_slot_x[slot] = x;
    slots.camera_slot_y[slot] = y;
    slots.camera_slot_valid[slot] = 1;
}

/// Releases tracking and places the camera at the chosen origin without gliding.
/// @param slots owner of the saved camera positions
/// @param slot zero-based bookmark index in the range 0 to 3
/// @param release stops following the current subject
/// @param place moves the camera with its game's map bounds
template <class Slots, class Release, class Place>
void recall_camera_slot(const Slots& slots, int32_t slot, Release release, Place place) {
    release();
    place(int32_t(slots.camera_slot_x[slot]), int32_t(slots.camera_slot_y[slot]), 0);
}

/// Restricts one coordinate to the map area available to the camera.
/// @param value requested position in pixels
/// @param map_size whole map span in pixels
/// @param extent visible span in pixels
/// @return zero for a negative request, otherwise the lesser of the request
///     and the map span minus the visible span
/// @quirk A view larger than the map gives a negative limit for nonnegative positions.
[[nodiscard]] constexpr int32_t
clamp_view_axis(int32_t value, int32_t map_size, int32_t extent) noexcept {
    if (value < 0)
        return 0;
    const auto limit =
        static_cast<int32_t>(static_cast<uint32_t>(map_size) - static_cast<uint32_t>(extent));
    return value > limit ? limit : value;
}

/// Most pixels the camera moves in one frame.
inline constexpr int32_t kMaxScrollStep = 0x80;
/// How far past the right/bottom window edge the desktop cursor still
/// counts as touching that edge.
inline constexpr int32_t kEdgeCatchPixels = 100;

/// Pointer position the edge test uses: the game cursor, pinned to the last
/// pixel. When the pointer is not captured, a desktop cursor within
/// kEdgeCatchPixels past the right or bottom edge of a focused window counts
/// as sitting on that edge.
struct ScrollPointer {
    int32_t cursor_x{}, cursor_y{};   // game cursor
    bool captured{};                  // exclusive pointer: only the game cursor counts
    int32_t desktop_x{}, desktop_y{}; // desktop cursor
    bool focused{};                   // the game window has keyboard focus
};

/// Four directional controls, either live key codes or sampled button states.
template <class Key>
struct ScrollArrows {
    Key left{}, up{}, right{}, down{};
};

/// Computes the signed scroll step with a ceiling on forward progress.
/// @param speed pixels per unit of elapsed time
/// @param elapsed time since the last frame
/// @return the capped signed product after wrapping to 32 bits
[[nodiscard]] constexpr int32_t camera_scroll_step(int32_t speed, int32_t elapsed) noexcept {
    const auto step =
        static_cast<int32_t>(static_cast<uint32_t>(speed) * static_cast<uint32_t>(elapsed));
    return step > kMaxScrollStep ? kMaxScrollStep : step;
}

/// Pins a captured pointer or catches the desktop cursor just beyond the last pixel.
/// @param pointer game and desktop coordinates
/// @param width display width
/// @param height display height
/// @param focused asks for window focus only inside the catch area
/// @return the pointer with the game cursor adjusted for edge scrolling
template <class Focus>
[[nodiscard]] ScrollPointer
camera_scroll_pointer(ScrollPointer pointer, int32_t width, int32_t height, Focus focused) {
    const auto limit = [](int32_t size) {
        return static_cast<int32_t>(static_cast<uint32_t>(size) + kEdgeCatchPixels);
    };
    if (!pointer.captured) {
        const auto x = pointer.desktop_x;
        const auto y = pointer.desktop_y;
        if ((x < width && y < height) || x >= limit(width) || y >= limit(height) || !focused())
            return pointer;
        pointer.cursor_x = x;
        pointer.cursor_y = y;
    }
    if (width <= pointer.cursor_x)
        pointer.cursor_x = static_cast<int32_t>(static_cast<uint32_t>(width) - 1u);
    if (height <= pointer.cursor_y)
        pointer.cursor_y = static_cast<int32_t>(static_cast<uint32_t>(height) - 1u);
    return pointer;
}

/// Chooses the direction to scroll along one axis.
/// @param negative a key or edge requests left or up
/// @param positive checks for right or down only when left or up was not requested
/// @return -1 for left or up, 1 for right or down, or 0 at rest
/// @quirk In both games left wins over right and up wins over down.
template <class Positive>
[[nodiscard]] int32_t camera_scroll_direction(bool negative, Positive positive) {
    return negative ? -1 : positive() ? 1 : 0;
}

/// Scrolls one step per axis.
/// @param x current horizontal origin
/// @param y current vertical origin
/// @param width display width
/// @param height display height
/// @param step signed distance in pixels
/// @param at pointer after edge adjustment
/// @param keys four arrow controls
/// @param held checks a control when reached
/// @param move places the camera and releases its focus
/// @return true when the requested position changed, before clamping
template <class Key, class Held, class Move>
bool scroll_camera(
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    int32_t step,
    const ScrollPointer& at,
    ScrollArrows<Key> keys,
    Held held,
    Move move
) {
    const auto axis =
        [&](int32_t origin, int32_t cursor, int32_t size, bool inside, Key first, Key last) {
            const bool negative = held(first) || (cursor == 0 && inside);
            const auto direction = camera_scroll_direction(negative, [&] {
                return held(last) ||
                       static_cast<uint32_t>(cursor) == static_cast<uint32_t>(size) - 1u;
            });
            auto value = static_cast<uint32_t>(origin);
            if (direction < 0)
                value -= static_cast<uint32_t>(step);
            else if (direction > 0)
                value += static_cast<uint32_t>(step);
            return static_cast<int32_t>(value);
        };
    const auto column = axis(x, at.cursor_x, width, at.cursor_y < height, keys.left, keys.right);
    const auto row = axis(y, at.cursor_y, height, at.cursor_x < width, keys.up, keys.down);
    if (column == x && row == y)
        return false;
    move(column, row);
    return true;
}

/// Moves immediately and copies the clamped origin, or sets a glide target.
/// @param[in,out] game match holding the current camera and target
/// @param x requested map column in pixels
/// @param y requested map row in pixels
/// @param glide zero to move now, nonzero to change only the target
/// @param move moves and clamps the camera, updates the radar and returns the resulting coordinates
/// @param target writes the two target coordinates
/// @param clamp_target limits the target to the visible map
template <class Match, class Move, class Target, class Clamp>
void set_view_or_target(
    Match& game, int32_t x, int32_t y, int32_t glide, Move move, Target target, Clamp clamp_target
) {
    if (glide != 0) {
        target(game, x, y);
        clamp_target(game);
        return;
    }
    const auto [column, row] = move(game, x, y);
    target(game, column, row);
}

/// Places the initial camera at the first start marked for player zero.
/// @param entries mission entries in file order, or null for an empty table
/// @param count signed entry count
/// @param width visible width in pixels
/// @param height visible height in pixels
/// @param player reads the player index of a start
/// @param row reads its vertical map coordinate
/// @param place applies the origin immediately
template <class Entry, class Player, class Row, class Place>
void camera_to_start_entry(
    const Entry* entries,
    int32_t count,
    int32_t width,
    int32_t height,
    Player player,
    Row row,
    Place place
) {
    if (!entries)
        return;
    for (int32_t i = 0; i < count; ++i) {
        const auto& entry = entries[i];
        if (entry.kind == 1 && player(entry) == 0) {
            place(entry.x - width / 2, row(entry) - height / 2, 0);
            return;
        }
    }
}

/// Clears the follow timer and both target references.
/// @param set_focus stores the new timer, unit and object references
template <class SetFocus>
void clear_view_focus(SetFocus set_focus) noexcept {
    set_focus(0, 0, 0);
}

/// Follows a timed point before an object or live unit.
/// @param ticks signed number of ticks to hold the point
/// @param object nonzero when an object is tracked
/// @param unit nonzero when a unit is tracked
/// @param hold aims at the held point after storing the new countdown
/// @param track aims at the object identified by its reference
/// @param follow aims at the unit and returns false for a stale reference
/// @param clear clears all three focus fields
template <class Hold, class Track, class Follow, class Clear>
void follow_view(
    int16_t ticks,
    uint32_t object,
    uint32_t unit,
    Hold hold,
    Track track,
    Follow follow,
    Clear clear
) {
    if (ticks != 0)
        hold(static_cast<int16_t>(ticks - 1));
    else if (object != 0)
        track(object);
    else if (unit != 0 && !follow(unit))
        clear();
}

/// Projects a signed fixed coordinate to a map pixel.
/// @param axis coordinate in 16.16 units
/// @return signed integer part rounded down
[[nodiscard]] constexpr int32_t view_pixel(int32_t axis) noexcept {
    return game_math::signed_high_word(axis);
}

/// Projects height and depth together before dropping the fractional bits.
/// @param y height in 16.16 units
/// @param z depth in 16.16 units
/// @return vertical map pixel
[[nodiscard]] constexpr int32_t view_row(int32_t y, int32_t z) noexcept {
    return view_pixel(
        static_cast<int32_t>(static_cast<uint32_t>(z) - static_cast<uint32_t>(y >> 1))
    );
}

/// Drops both fractions before subtracting half the whole height, rounded down.
/// @param y height in 16.16 units
/// @param z depth in 16.16 units
/// @param origin vertical view origin in pixels
/// @return vertical pixel relative to the origin, with 32-bit wrap
[[nodiscard]] constexpr int32_t whole_view_row(int32_t y, int32_t z, int32_t origin = 0) noexcept {
    const auto row = view_pixel(z) - (view_pixel(y) >> 1);
    return static_cast<int32_t>(static_cast<uint32_t>(row) - static_cast<uint32_t>(origin));
}

/// Halves a short camera gap toward zero and caps larger steps.
/// @param current origin in pixels
/// @param target destination in pixels
/// @param limit largest step on this axis in pixels
/// @return next origin before shake and clamping
[[nodiscard]] constexpr int32_t
glide_axis(int32_t current, int32_t target, int32_t limit) noexcept {
    const auto gap =
        static_cast<int32_t>(static_cast<uint32_t>(current) - static_cast<uint32_t>(target));
    const auto step = gap < -limit ? -limit : gap > limit ? limit : gap / 2;
    return static_cast<int32_t>(static_cast<uint32_t>(current) - static_cast<uint32_t>(step));
}

/// Applies a decaying camera shake, drawing once per axis while active.
/// @param[in,out] game match holding the duration and remaining ticks
/// @param amplitude_x horizontal span in pixels at full strength
/// @param amplitude_y vertical span in pixels at full strength
/// @param range number of possible samples
/// @param expire clears the shake enable flag
/// @param draw returns the next 15-bit sample
/// @param move applies both pixel offsets to the origin
template <class Match, class Expire, class Draw, class Move>
void shake_view(
    Match& game,
    int32_t amplitude_x,
    int32_t amplitude_y,
    int32_t range,
    Expire expire,
    Draw draw,
    Move move
) {
    const int32_t remaining = game.shake_remaining;
    if (remaining <= 0) {
        expire();
        return;
    }
    const int32_t duration = game.shake_duration;
    const auto offset = [&](int32_t amplitude) {
        const auto product = static_cast<int32_t>(
            static_cast<uint32_t>(amplitude) * static_cast<uint32_t>(remaining)
        );
        const auto span = static_cast<int32_t>(static_cast<int64_t>(product) / duration);
        return static_cast<int32_t>(static_cast<int64_t>(draw()) * span / range) - span / 2;
    };
    const auto x = offset(amplitude_x);
    const auto y = offset(amplitude_y);
    move(x, y);
    game.shake_remaining = remaining - 1;
}

/// Projects one camera coordinate into the fitted map picture.
/// @param origin camera origin in map pixels
/// @param extent fitted picture span in pixels
/// @param map_size nonzero span of the map in pixels
/// @param offset picture position in screen pixels
/// @param inset fitted margin inside the picture in pixels
/// @return screen coordinate after dividing the wrapped signed product toward zero
[[nodiscard]] constexpr int32_t project_view_axis(
    int32_t origin, int32_t extent, int32_t map_size, int32_t offset, int32_t inset = 0
) noexcept {
    const auto product =
        static_cast<int32_t>(static_cast<uint32_t>(origin) * static_cast<uint32_t>(extent));
    const auto distance = static_cast<uint32_t>(static_cast<int64_t>(product) / map_size);
    return static_cast<int32_t>(
        distance + static_cast<uint32_t>(offset) + static_cast<uint32_t>(inset)
    );
}

/// Maps a screen coordinate back through the fitted picture without clipping.
/// @param pixel pointer coordinate in screen pixels
/// @param extent nonzero fitted picture span in pixels
/// @param map_size map span in pixels
/// @param offset picture position in screen pixels
/// @param inset fitted margin inside the picture in pixels
/// @return map coordinate with the signed distance rounded toward zero
[[nodiscard]] constexpr int32_t unproject_view_axis(
    int32_t pixel, int32_t extent, int32_t map_size, int32_t offset, int32_t inset = 0
) noexcept {
    const auto distance = static_cast<int32_t>(
        static_cast<uint32_t>(pixel) - static_cast<uint32_t>(inset) - static_cast<uint32_t>(offset)
    );
    return project_view_axis(distance, map_size, extent, 0);
}

} // namespace oa::base::geometry
