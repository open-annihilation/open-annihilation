// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The stockpile and transport lines: written, asked off, empty and an
// aircraft that lifts one unit.
#include "oa/test/check.hpp"
#include "oa/ui/unit_counters.hpp"

#include <cstdio>

int main() {
    using oa::ui::unit_counters::unit_counter_lines;
    using oa::ui::unit_counters::UnitFigures;
    const oa::ui::unit_counters::UnitCounterOptions both{true, true};

    UnitFigures silo;
    silo.stockpiles = true;
    OA_CHECK(unit_counter_lines(silo, both).stockpile.empty());
    silo.ready = 3;
    silo.queued = -1;
    OA_CHECK(unit_counter_lines(silo, both).stockpile == "3 +0");
    OA_CHECK(unit_counter_lines(silo, both).transport.empty());
    OA_CHECK(unit_counter_lines(silo, {false, true}).stockpile.empty());
    silo.stockpiles = false;
    OA_CHECK(unit_counter_lines(silo, both).stockpile.empty());

    UnitFigures ship;
    ship.capacity = 5;
    OA_CHECK(unit_counter_lines(ship, both).transport.empty());
    ship.carried = 2;
    OA_CHECK(unit_counter_lines(ship, both).transport == "2/5");
    OA_CHECK(unit_counter_lines(ship, {true, false}).transport.empty());
    ship.flies = true;
    OA_CHECK(unit_counter_lines(ship, both).transport == "2/5");
    ship.capacity = ship.carried = 1;
    OA_CHECK(unit_counter_lines(ship, both).transport.empty());
    std::puts("ui-unit-counters-test: ok");
    return oa::test::check_exit_status();
}
