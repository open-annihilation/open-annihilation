// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/surface/palette.hpp"

#include "oa/base/game_math.hpp"

#include <cstdint>

namespace oa::present {

uint8_t gamma_channel(uint8_t channel, float gamma) noexcept {
    // The product of an 8-bit integer and a float is exact in double.
    const double scaled = static_cast<double>(channel) * static_cast<double>(gamma);
    if (scaled > static_cast<double>(gamma_channel_max))
        return gamma_channel_max;
    return static_cast<uint8_t>(static_cast<uint64_t>(base::game_math::truncate_to_int64(scaled)));
}

} // namespace oa::present
