// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/unit_counters.hpp"

#include <algorithm>

namespace oa::ui::unit_counters {

UnitCounterLines unit_counter_lines(const UnitFigures& figures, const UnitCounterOptions& options) {
    UnitCounterLines lines;
    const int32_t queued = std::max(figures.queued, int32_t{0});
    if (options.stockpile && figures.stockpiles && (figures.ready != 0 || queued != 0))
        lines.stockpile = std::to_string(figures.ready) + " +" + std::to_string(queued);
    const bool single_airlift = figures.flies && figures.capacity == 1;
    if (options.transport && figures.capacity != 0 && !single_airlift && figures.carried != 0)
        lines.transport = std::to_string(figures.carried) + "/" + std::to_string(figures.capacity);
    return lines;
}

} // namespace oa::ui::unit_counters
