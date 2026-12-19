// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The marks drawn over the battlefield for a unit's queued orders: the pips
// sliding along a path, the flattened ring around a target, the circles
// around a point and the target an order points at. The records are the
// caller's: these routines take the values a game reads from them and give
// back world points, screen points and frame numbers for the caller to draw.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace oa::ui::order_marks {

/// A world point, 16.16 fixed-point per axis.
struct Point {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// A screen point, in pixels.
struct Pixel {
    int32_t x{};
    int32_t y{};
};

/// Frame count of a picture sequence and the ticks its first frame lasts.
struct Sequence {
    uint16_t frame_count{};
    uint16_t rate{};
};

/// How the length of a path is summed before its square root.
enum class SumOrder : uint8_t {
    /// x * x + y * y + z * z.
    x_first,
    /// z * z + y * y + x * x.
    z_first,
};

/// The scaled sine both games use.
///
/// @param heading 16-bit angle
/// @param magnitude value to scale
/// @return magnitude times the table sine
[[nodiscard]] int32_t sine(uint16_t heading, int32_t magnitude) noexcept;

/// The scaled cosine both games use.
///
/// @param heading 16-bit angle
/// @param magnitude value to scale
/// @return magnitude times the table cosine
[[nodiscard]] int32_t cosine(uint16_t heading, int32_t magnitude) noexcept;

/// Pixels between two pips, 16.16.
inline constexpr int32_t pip_spacing = 0x300000;
/// Ticks for a pip to slide forward by one spacing.
inline constexpr int32_t pip_cycle_ticks = 30;
/// Number of points of the flattened target ring, the first repeated last.
inline constexpr std::size_t ring_points = 17;

/// Returns the truncated length of a path.
///
/// @param delta end minus start, 16.16 per axis
/// @param order the order the squares are added in
/// @return the square root of the sum, in double precision, low 32 bits of its whole part
[[nodiscard]] int32_t path_length(Point delta, SumOrder order) noexcept;

/// Returns the share of the path a pip `offset` along it has reached, 16.16.
///
/// The share is (offset << 16) / length in whole numbers. Worked out in
/// double precision as offset / length * 65536 and truncated it is the same
/// for every offset below the length, so both games take it this way.
///
/// @param offset distance from the start, 16.16, below `length`
/// @param length path length, 16.16, at least one pixel
/// @return the share, 65536 for the whole path
[[nodiscard]] int32_t pip_share(int32_t offset, int32_t length) noexcept;

/// Returns the point a share of the way from `from` along `delta`.
///
/// Each axis is delta times share in 64 bits, shifted down 16 bits, plus the start.
///
/// @param from start of the path
/// @param delta end minus start
/// @param share 16.16 share of the path
/// @return the point
[[nodiscard]] Point point_along(Point from, Point delta, int32_t share) noexcept;

/// Walks the pips of a path from `from` to `to` and asks `draw` to draw each.
///
/// A path shorter than one pixel, or a sequence with no frames, has no pips.
/// The first pip lies `(age % 30) * 3 << 20) / 30` along the path and the next
/// ones every 48 pixels while they lie short of its end. The first pip's frame
/// is `(age / rate) % frame_count`, with a rate of zero taken as one; the
/// frame advances by one, wrapping at the frame count, after each pip `draw`
/// reports drawn.
///
/// @param from start of the path
/// @param to end of the path
/// @param age ticks since the order was given
/// @param pips the pip sequence
/// @param sum how the game sums the path's length
/// @param draw `bool(const Point& at, int32_t frame)`, true when it drew the pip
template <class Draw>
void walk_path_pips(Point from, Point to, int32_t age, Sequence pips, SumOrder sum, Draw&& draw) {
    // Each axis wraps at 32 bits, as the games subtract.
    const Point delta{
        static_cast<int32_t>(static_cast<uint32_t>(to.x) - static_cast<uint32_t>(from.x)),
        static_cast<int32_t>(static_cast<uint32_t>(to.y) - static_cast<uint32_t>(from.y)),
        static_cast<int32_t>(static_cast<uint32_t>(to.z) - static_cast<uint32_t>(from.z)),
    };
    const int32_t length = path_length(delta, sum);
    constexpr int32_t one_pixel = 0x10000;
    if (length < one_pixel || pips.frame_count == 0)
        return;
    int32_t offset = ((age % pip_cycle_ticks) * 3 << 20) / pip_cycle_ticks;
    const int32_t rate = pips.rate != 0 ? pips.rate : 1;
    int32_t frame = (age / rate) % pips.frame_count;
    while (offset < length) {
        const Point at = point_along(from, delta, pip_share(offset, length));
        if (draw(at, frame))
            frame = (frame + 1) % pips.frame_count;
        offset += pip_spacing;
    }
}

/// Returns the points of the ring drawn around an order's target.
///
/// The ring is flattened to 0.89 of its width, truncated. The first point
/// lies `radius` to the right of the centre; the others follow a sixteenth of
/// a turn apart, x by the scaled cosine and y by the scaled sine, the last
/// coming back to the first.
///
/// @param centre ring centre on the screen
/// @param radius ring radius in pixels
/// @return the seventeen points in drawing order
[[nodiscard]] std::array<Pixel, ring_points> target_ring(Pixel centre, int32_t radius) noexcept;

/// Returns how many segments a circle of this radius has: one for each eight
/// pixels of its circumference, truncated.
///
/// @param radius circle radius in pixels
/// @return the segment count; zero or less draws no segment
[[nodiscard]] int32_t circle_segments(int32_t radius) noexcept;

/// Returns the point of a circle at `angle`, lifted onto the ground but never below the centre.
///
/// x is the centre's x plus the scaled sine and z the centre's z plus the
/// scaled cosine. The integer part of y becomes the ground's height there,
/// or the centre's when that is higher; its fraction stays the centre's.
///
/// @param centre circle centre
/// @param angle 16-bit angle, 65536 per turn
/// @param magnitude circle radius, 16.16
/// @param ground `int32_t(const Point&)`, the ground's height under a point in whole pixels
/// @return the point
template <class Ground>
Point circle_point(Point centre, uint16_t angle, int32_t magnitude, Ground&& ground) {
    Point p{
        static_cast<int32_t>(
            static_cast<uint32_t>(centre.x) + static_cast<uint32_t>(sine(angle, magnitude))
        ),
        centre.y,
        static_cast<int32_t>(
            static_cast<uint32_t>(centre.z) + static_cast<uint32_t>(cosine(angle, magnitude))
        ),
    };
    const int32_t floor = static_cast<int16_t>(static_cast<uint32_t>(centre.y) >> 16);
    const int32_t below = ground(p);
    const auto height = static_cast<int16_t>(floor > below ? floor : below);
    p.y = static_cast<int32_t>(
        (static_cast<uint32_t>(static_cast<uint16_t>(height)) << 16) |
        (static_cast<uint32_t>(p.y) & 0xffffu)
    );
    return p;
}

/// Whether the order's target was seen, and where, in whole map pixels.
struct SeenTarget {
    bool latched{};
    int16_t x{};
    int16_t z{};
};

/// Returns where an order's target unit is marked and keeps where it was last seen.
///
/// A unit in sight is marked where it is drawn, and its place is kept as
/// the last seen. One out of sight is marked at the last seen place, at its
/// own height, once one is kept; before that it is marked where it is drawn.
///
/// @param shown where the target unit is drawn
/// @param place the target unit's place
/// @param in_sight whether the ordering unit's player sees the target
/// @param[in,out] seen the order's last seen place
/// @return the marked point
[[nodiscard]] Point
target_point(Point shown, Point place, bool in_sight, SeenTarget& seen) noexcept;

/// Returns the frame of a target picture shown at `tick`: one frame every two
/// rates, wrapping at the frame count.
///
/// @param tick the match tick
/// @param sequence the picture; its rate and frame count are not zero
/// @return the frame
[[nodiscard]] uint16_t target_frame(uint32_t tick, Sequence sequence) noexcept;

/// What one weapon slot gives the circles around an attack's target.
struct TargetWeapon {
    /// The slot holds a weapon that counts.
    bool present{};
    /// The weapon's area of effect, as stored; zero draws no area circle.
    uint32_t area{};
    /// Radius of the area circle.
    uint32_t area_radius{};
    /// The weapon's coverage; zero draws no coverage circle.
    uint32_t coverage{};
};

/// Asks for the labelled circles drawn around an attack's target.
///
/// For each present slot in order: its area of effect, labelled
/// `weapon N - area of effect` at label place 0, then its coverage,
/// `weapon N - coverage` at place 1. Last, a non-zero attack length,
/// `attack length` at place 2.
///
/// @param slots the three weapon slots
/// @param attack_length the attack run length; zero draws no circle
/// @param emit `void(uint32_t radius, const char* label, int32_t place)`; the label lives until it returns
template <class Emit>
void target_circles(const std::array<TargetWeapon, 3>& slots, uint32_t attack_length, Emit&& emit) {
    char label[64];
    for (std::size_t index = 0; index < slots.size(); ++index) {
        const auto& slot = slots[index];
        if (!slot.present)
            continue;
        if (slot.area != 0) {
            std::snprintf(
                label, sizeof label, "weapon %d - area of effect", static_cast<int>(index)
            );
            emit(slot.area_radius, static_cast<const char*>(label), 0);
        }
        if (slot.coverage != 0) {
            std::snprintf(label, sizeof label, "weapon %d - coverage", static_cast<int>(index));
            emit(slot.coverage, static_cast<const char*>(label), 1);
        }
    }
    if (attack_length != 0)
        emit(attack_length, "attack length", 2);
}

} // namespace oa::ui::order_marks
