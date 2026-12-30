// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The gamma of a palette's channels, and the size of the shade table that
// shaded 8-bit draws read.

#include <cstdint>

namespace oa::present {

inline constexpr int32_t ramp_table_rows = 32; // shade and light tables: 32 rows of 256
inline constexpr int32_t shade_table_size = 0x2000;

/// The brightest value of a palette channel.
inline constexpr uint8_t gamma_channel_max = 255;

/// Gamma-corrects one palette channel.
///
/// @param channel channel value
/// @param gamma channel multiplier
/// @return the truncated channel * gamma, clamped at 255
[[nodiscard]] uint8_t gamma_channel(uint8_t channel, float gamma) noexcept;

} // namespace oa::present
