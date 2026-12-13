// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/platform/clock.hpp"

#include <chrono>

namespace oa::kingdoms::platform {
namespace {

constexpr double file_time_high_scale = -4294967296.0;
constexpr double file_time_to_seconds = 1e-7;

} // namespace

double seconds(const ClockReading& reading) noexcept {
    if (reading.counter_present && reading.frequency != 0) {
        return static_cast<double>(reading.counter) / static_cast<double>(reading.frequency);
    }
    const auto low = static_cast<double>(static_cast<uint32_t>(reading.file_time));
    const auto high = static_cast<double>(static_cast<uint32_t>(reading.file_time >> 32));
    return (low - high * file_time_high_scale) * file_time_to_seconds;
}

ClockReading host_clock() noexcept {
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    ClockReading reading;
    reading.counter_present = true;
    reading.counter =
        static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(now).count());
    reading.frequency = 1000000000ull;
    return reading;
}

} // namespace oa::kingdoms::platform
