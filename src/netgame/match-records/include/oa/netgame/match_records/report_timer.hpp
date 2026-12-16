// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>

namespace oa::netgame::match_records {

/// @param active the game's active report destinations
/// @param library_loaded whether the external reporting library has been loaded
/// @return true if any score service is available for this match
[[nodiscard]] constexpr bool has_report_destination(uint32_t active, bool library_loaded) noexcept {
    return active != 0 || library_loaded;
}

/// Runs the reporting library first, even when online delivery is disabled.
/// @param interval value to store after submitting a report
/// @param tick invokes the library timer when the library is loaded
/// @param online tests whether the current launch sends reports
/// @param read reads the signed countdown from the game's own storage
/// @param write writes a replacement countdown, including to packed records
/// @param report submits the game's interval event
template <class Tick, class Online, class Read, class Write, class Report>
void step_report_timer(
    int32_t interval, Tick tick, Online online, Read read, Write write, Report report
) {
    tick();
    if (!online())
        return;
    const int32_t left = read();
    if (left < 0)
        return;
    if (!left) {
        report();
        write(interval);
    } else {
        write(left - 1);
    }
}

} // namespace oa::netgame::match_records
