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
/// @param elapsed whole countdown steps since the last call
template <class Tick, class Online, class Read, class Write, class Report>
void step_report_timer(
    int32_t interval,
    Tick tick,
    Online online,
    Read read,
    Write write,
    Report report,
    int64_t elapsed = 1
) {
    tick();
    if (elapsed <= 0 || !online())
        return;
    const int32_t left = read();
    if (left < 0)
        return;
    if (elapsed <= left) {
        write(left - static_cast<int32_t>(elapsed));
        return;
    }
    // The step at zero submits. A late call sends only the current scores
    // and keeps the next report on the same schedule.
    report();
    const int64_t extra = (elapsed - left - 1) % (int64_t{interval} + 1);
    write(interval - static_cast<int32_t>(extra));
}

} // namespace oa::netgame::match_records
