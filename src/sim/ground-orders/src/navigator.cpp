// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/ground_orders/navigator.hpp"
#include "oa/sim/ai_shared/route_points.hpp"
#include "oa/sim/ground_orders/orders.hpp"
#include <algorithm>
#include <span>

namespace oa::sim::ground_orders {
namespace route = ai_shared::route_points;

void set_mirrored_goal(MirroredNavigation& n, Goal* goal) noexcept {
    if (n.goal && n.goal->order)
        n.goal->order->raised_events |= goal_replaced_event;
    n.goal = goal;
}

namespace {
/// Expands a validated route prefix into the three points used for steering.
std::array<Point, 3> expand_prefix(std::span<const RoutePoint> points) noexcept {
    std::array<Point, 3> out{};
    route::expand(
        static_cast<int32_t>(points.size()),
        static_cast<int32_t>(out.size()),
        [&](int32_t i) { return points[static_cast<std::size_t>(i)]; },
        [&](std::size_t i) { return out[i].data(); },
        [] {}
    );
    return out;
}
} // namespace

std::array<Point, 3> steering_points(const Navigation& n) noexcept {
    if (n.count > n.points.size())
        return {};
    return expand_prefix({n.points.data(), n.count});
}

std::array<Point, 3> mirrored_steering_points(const MirroredNavigation& n) noexcept {
    const auto count = std::clamp<int32_t>(n.count, 0, route_delta_capacity);
    return expand_prefix({n.points.data(), static_cast<std::size_t>(count)});
}

} // namespace oa::sim::ground_orders
