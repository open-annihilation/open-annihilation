// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Seconds measured from the performance counter, or from the file clock
// when that counter is absent.

#include <cstdint>

namespace oa::kingdoms::platform {

/// One reading of the performance counter, or of the file clock when the
/// counter is absent.
struct ClockReading {
    /// True when `counter` and `frequency` are a performance counter.
    bool counter_present{false};
    /// Counter ticks.
    uint64_t counter{};
    /// Ticks per second. Zero is treated as an absent counter.
    uint64_t frequency{};
    /// File time in 100-nanosecond units since 1601, used when the counter is absent.
    uint64_t file_time{};
};

/// Returns seconds since the counter's origin, or since 1601 when the counter is absent.
///
/// A present counter divides its tick count by its frequency. An absent
/// counter, or a frequency of zero, turns the file time into seconds: the
/// low 32 bits minus the high 32 bits times -2^32, then times 1e-7.
///
/// @param reading the counter or the file time
/// @return seconds
[[nodiscard]] double seconds(const ClockReading& reading) noexcept;

/// Reads the host's monotonic counter as a performance counter.
///
/// The counter counts nanoseconds and its frequency is one billion. The
/// file time is left zero because the counter is present.
///
/// @return the reading
[[nodiscard]] ClockReading host_clock() noexcept;

} // namespace oa::kingdoms::platform
