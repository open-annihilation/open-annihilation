// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The reach formation orders compare.

#include "oa/kingdoms/sim/orders/order_reach.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {
namespace {

/// Bits dropped from the smaller separation. Two bits is one quarter.
constexpr int32_t quarter_bits = 2;

/// Position of the sign in a 32-bit separation.
constexpr int32_t sign_bit = 31;

/// Positive separation. The sign mask flips the bits, so the lowest int32 stays itself.
[[nodiscard]] int32_t absolute_separation(int32_t value) noexcept {
    const int32_t sign = value >> sign_bit;
    return static_cast<int32_t>(
        (static_cast<uint32_t>(value) ^ static_cast<uint32_t>(sign)) - static_cast<uint32_t>(sign)
    );
}

/// Sum of the quarter and the larger separation, wrapped in 32 bits.
[[nodiscard]] int32_t add_reach(int32_t quarter, int32_t larger) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(quarter) + static_cast<uint32_t>(larger));
}

} // namespace

int32_t sim_order_axis_reach(int32_t delta_x, int32_t delta_z) noexcept {
    const int32_t abs_x = absolute_separation(delta_x);
    const int32_t abs_z = absolute_separation(delta_z);
    if (abs_x > abs_z) {
        return add_reach(abs_z >> quarter_bits, abs_x);
    }
    return add_reach(abs_x >> quarter_bits, abs_z);
}

} // namespace oa::kingdoms::sim::orders

static_assert(oa::kingdoms::sim::orders::order_reach_not_implemented.size() == 0);
