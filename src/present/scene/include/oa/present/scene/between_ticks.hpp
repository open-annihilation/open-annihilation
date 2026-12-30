// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a picture between two ticks places a unit, a shot or the camera.
// A fraction of 0 is the tick before and whole_tick is the current tick.
// The step wraps at 32 bits, and its part is rounded toward negative infinity.
#pragma once

#include "oa/base/game_math/wrap.hpp"

#include <cmath>
#include <cstdint>

namespace oa::present::scene {

/// A whole tick, in the parts a picture between two ticks is placed by.
inline constexpr uint32_t whole_tick = 0x10000;

/// The farthest a unit moves along one axis and still shows between its
/// places, in map pixels. A longer step shows the place it lands.
inline constexpr int32_t unit_jump_pixels = 64;

/// The most ticks one frame may run and still show the way from the tick
/// before to the current tick. A wider gap shows the later tick as it is.
inline constexpr uint32_t most_batch_ticks = 5;

/// A 16.16 point.
struct FixedPlace {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// Returns the ticks from one tick a picture saw to the next, when the
/// pictures between them may show the way from the one to the other.
///
/// @param seen the tick seen before
/// @param tick the tick seen now
/// @return tick - seen when that is 1 to most_batch_ticks, wrapping at 32
///     bits; 0 for the same tick, an earlier one, or one further on
[[nodiscard]] constexpr uint32_t batch_ticks(uint32_t seen, uint32_t tick) noexcept {
    const uint32_t ticks = tick - seen;
    return ticks <= most_batch_ticks ? ticks : 0;
}

/// Returns the part of a tick a presentation fraction places a picture at.
///
/// @param alpha 0 for the tick before and 1 for the current tick; a value
///     outside 0 to 1 is clamped, and a value that is not a number is a whole tick
/// @return 0 to whole_tick, rounded to the nearest part
[[nodiscard]] inline uint32_t tick_fraction(float alpha) noexcept {
    if (!(alpha >= 0.0F))
        return std::isnan(alpha) ? whole_tick : 0;
    if (alpha >= 1.0F)
        return whole_tick;
    return static_cast<uint32_t>(std::lround(static_cast<double>(alpha) * whole_tick));
}

/// Returns a 16.16 coordinate part of the way from the tick before to this tick.
///
/// The step wraps at 32 bits. Its part is rounded toward negative infinity.
///
/// @param previous the value at the tick before
/// @param current the value at this tick
/// @param fraction the part of the way, 0 to whole_tick
/// @return `previous` at 0 and `current` at whole_tick
[[nodiscard]] constexpr int32_t
blend_fixed(int32_t previous, int32_t current, uint32_t fraction) noexcept {
    if (fraction >= whole_tick)
        return current;
    const int64_t step = oa::base::game_math::wrap_sub(current, previous);
    const int64_t part = (step * static_cast<int64_t>(fraction)) >> 16;
    return static_cast<int32_t>(static_cast<uint32_t>(previous) + static_cast<uint32_t>(part));
}

/// Returns an angle part of the way along the shorter turn.
///
/// A turn of exactly half a circle goes the negative way. The angle word
/// holds one turn in 65536.
///
/// @param previous the angle at the tick before
/// @param current the angle at this tick
/// @param fraction the part of the way, 0 to whole_tick
/// @return `previous` at 0 and `current` at whole_tick
[[nodiscard]] constexpr int16_t
blend_angle(int16_t previous, int16_t current, uint32_t fraction) noexcept {
    if (fraction >= whole_tick)
        return current;
    const auto turn = static_cast<int16_t>(static_cast<uint16_t>(current - previous));
    const int64_t part = (static_cast<int64_t>(turn) * static_cast<int64_t>(fraction)) >> 16;
    return static_cast<int16_t>(static_cast<uint16_t>(previous + part));
}

/// Returns a 16.16 point part of the way from the tick before to this tick.
///
/// @param previous the point at the tick before
/// @param current the point at this tick
/// @param fraction the part of the way, 0 to whole_tick
/// @return each coordinate as blend_fixed gives it
[[nodiscard]] constexpr FixedPlace
blend_point(const FixedPlace& previous, const FixedPlace& current, uint32_t fraction) noexcept {
    return {
        blend_fixed(previous.x, current.x, fraction),
        blend_fixed(previous.y, current.y, fraction),
        blend_fixed(previous.z, current.z, fraction)
    };
}

/// Tells whether a coordinate moved further than unit_jump_pixels.
///
/// @param from the coordinate at the tick before, 16.16
/// @param to the coordinate at this tick, 16.16
/// @return true when the wrapped step is longer than unit_jump_pixels
[[nodiscard]] constexpr bool place_jumped(int32_t from, int32_t to) noexcept {
    const int64_t step = oa::base::game_math::wrap_sub(to, from);
    constexpr int64_t limit = int64_t{unit_jump_pixels} << 16;
    return step > limit || step < -limit;
}

/// Splits a signed turn into whole revolutions and a remainder in 0..65535,
/// rounding the whole count toward negative infinity.
///
/// @param span the turn, in angle words
/// @param[out] revolutions whole turns toward negative infinity
/// @param[out] remainder the rest, 0..65535
inline void split_turn(int64_t span, int64_t& revolutions, int64_t& remainder) noexcept {
    constexpr int64_t circle = static_cast<int64_t>(whole_tick);
    if (span >= 0) {
        revolutions = span / circle;
        remainder = span % circle;
        return;
    }
    const int64_t magnitude = -span;
    revolutions = -(magnitude / circle);
    remainder = span - revolutions * circle;
    if (remainder < 0) {
        --revolutions;
        remainder += circle;
    }
}

/// Returns `previous` plus the part of `span` the fraction covers, wrapped
/// to an angle word. The part rounds toward negative infinity.
///
/// @param previous the angle the turn starts from
/// @param span the whole turn, in angle words
/// @param fraction the part of the way, 0 to whole_tick
/// @return the angle at that part
[[nodiscard]] inline int16_t
angle_along_span(int16_t previous, int64_t span, uint32_t fraction) noexcept {
    const auto wrapped = [](int16_t from, int64_t turn) {
        return static_cast<int16_t>(
            static_cast<uint16_t>(static_cast<uint16_t>(from) + static_cast<uint16_t>(turn))
        );
    };
    if (fraction == 0)
        return previous;
    if (fraction >= whole_tick)
        return wrapped(previous, span);
    int64_t revolutions = 0;
    int64_t remainder = 0;
    split_turn(span, revolutions, remainder);
    constexpr int64_t circle = static_cast<int64_t>(whole_tick);
    const int64_t scaled = static_cast<int64_t>(fraction);
    const int64_t remainder_part = (remainder * scaled) / circle;
    int64_t revolution_part = revolutions % circle;
    if (revolution_part < 0)
        revolution_part += circle;
    revolution_part = (revolution_part * scaled) % circle;
    return wrapped(previous, remainder_part + revolution_part);
}

/// Returns an angle word part of the way from one tick to the next for one
/// axis of a piece.
///
/// When `speed_per_tick` over `ticks` lands on `current`, the angle follows
/// that turn, including one of more than half a revolution. A speed above
/// half a revolution a tick that does not land there shows the current angle:
/// a script that sets the piece at once is not blended. Any other turn takes
/// the shorter way, as blend_angle does.
///
/// @param previous the angle at the tick before, 65536 a turn
/// @param current the angle at the current tick
/// @param speed_per_tick the turn the axis adds each tick; 0 when it is still
/// @param ticks the ticks from the tick before to the current tick
/// @param fraction the part of the way, 0 to whole_tick
/// @return `previous` at 0, `current` at whole_tick
[[nodiscard]] inline int16_t blend_piece_turn(
    int16_t previous, int16_t current, int32_t speed_per_tick, uint32_t ticks, uint32_t fraction
) noexcept {
    /// Half a revolution. A larger turn a tick is past the shorter way.
    constexpr int32_t half_revolution = 32768;
    if (fraction >= whole_tick)
        return current;
    if (speed_per_tick != 0 && ticks != 0) {
        const int64_t span = static_cast<int64_t>(speed_per_tick) * static_cast<int64_t>(ticks);
        const auto landed = static_cast<int16_t>(
            static_cast<uint16_t>(static_cast<uint16_t>(previous) + static_cast<uint16_t>(span))
        );
        if (landed == current)
            return angle_along_span(previous, span, fraction);
        if (speed_per_tick >= half_revolution || speed_per_tick <= -half_revolution)
            return fraction == 0 ? previous : current;
    }
    return blend_angle(previous, current, fraction);
}

} // namespace oa::present::scene
