// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/platform/clock.hpp"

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

} // namespace oa::kingdoms::platform
