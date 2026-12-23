// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach formation orders compare.

#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include "oa/base/game_math/wrap.hpp"
#include <cstdint>

namespace oa::kingdoms::sim::orders {
using oa::base::game_math::wrap_abs;
using oa::base::game_math::wrap_add;

namespace {

/// Bits dropped from the smaller separation. Two bits is one quarter.
constexpr int32_t quarter_bits = 2;

} // namespace

int32_t sim_order_axis_reach(int32_t delta_x, int32_t delta_z) noexcept {
    const int32_t abs_x = wrap_abs(delta_x);
    const int32_t abs_z = wrap_abs(delta_z);
    if (abs_x > abs_z) {
        return wrap_add(abs_z >> quarter_bits, abs_x);
    }
    return wrap_add(abs_x >> quarter_bits, abs_z);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::order_reach_not_implemented.size() == 0);
