// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/site_clearing.hpp"

#include "oa/base/game_math.hpp"

namespace oa::sim::site_clearing {

uint16_t angle_word(double radians) noexcept {
    constexpr double radians_to_word = 65536.0 / (2.0 * 3.14159265358979323846);
    return static_cast<uint16_t>(static_cast<int32_t>(radians * radians_to_word));
}

std::array<double, 2> unit_vector(uint16_t angle) noexcept {
    const auto rotated = oa::base::game_math::rotate_pair(0, 1, static_cast<int16_t>(0u - angle));
    return {rotated.first, rotated.second};
}

} // namespace oa::sim::site_clearing
