// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/order_marks.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>

namespace oa::ui::order_marks {
namespace {

constexpr double ring_squash = 0.89;
constexpr uint32_t ring_step = 0x1000;
constexpr uint32_t whole_turn = 0x10000;
constexpr double two_pi = 6.28318530717958;
constexpr double segments_per_pixel = 0.125;

int16_t high16(int32_t value) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(value) >> 16);
}

} // namespace

int32_t sine(uint16_t heading, int32_t magnitude) noexcept {
    return oa::base::game_math::sine_scaled(heading, magnitude);
}

int32_t cosine(uint16_t heading, int32_t magnitude) noexcept {
    return oa::base::game_math::cosine_scaled(heading, magnitude);
}

int32_t path_length(Point delta, SumOrder order) noexcept {
    const double x = static_cast<double>(delta.x) * delta.x;
    const double y = static_cast<double>(delta.y) * delta.y;
    const double z = static_cast<double>(delta.z) * delta.z;
    const double sum = order == SumOrder::x_first ? x + y + z : z + y + x;
    return oa::base::game_math::truncate_low32(std::sqrt(sum));
}

int32_t pip_share(int32_t offset, int32_t length) noexcept {
    return static_cast<int32_t>((static_cast<int64_t>(offset) << 16) / length);
}

Point point_along(Point from, Point delta, int32_t share) noexcept {
    const auto scaled = [&](int32_t value, int32_t start) {
        const auto part = static_cast<int32_t>((static_cast<int64_t>(value) * share) >> 16);
        return static_cast<int32_t>(static_cast<uint32_t>(part) + static_cast<uint32_t>(start));
    };
    return {scaled(delta.x, from.x), scaled(delta.y, from.y), scaled(delta.z, from.z)};
}

std::array<Pixel, ring_points> target_ring(Pixel centre, int32_t radius) noexcept {
    const auto squashed = static_cast<int32_t>(radius * ring_squash);
    std::array<Pixel, ring_points> points{};
    points[0] = {radius + centre.x, centre.y};
    std::size_t index = 1;
    for (uint32_t angle = ring_step; angle <= whole_turn; angle += ring_step) {
        const auto a = static_cast<uint16_t>(angle);
        points[index++] = {cosine(a, radius) + centre.x, sine(a, squashed) + centre.y};
    }
    return points;
}

int32_t circle_segments(int32_t radius) noexcept {
    return static_cast<int32_t>(radius * two_pi * segments_per_pixel);
}

Point target_point(Point shown, Point place, bool in_sight, SeenTarget& seen) noexcept {
    if (!in_sight && seen.latched)
        return {
            static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(seen.x)) << 16),
            place.y,
            static_cast<int32_t>(static_cast<uint32_t>(static_cast<uint16_t>(seen.z)) << 16)
        };
    seen.latched = true;
    seen.x = high16(place.x);
    seen.z = high16(place.z);
    return shown;
}

uint16_t target_frame(uint32_t tick, Sequence sequence) noexcept {
    const uint32_t period = static_cast<uint32_t>(sequence.rate) * 2u;
    return static_cast<uint16_t>((tick / period) % sequence.frame_count);
}

} // namespace oa::ui::order_marks
