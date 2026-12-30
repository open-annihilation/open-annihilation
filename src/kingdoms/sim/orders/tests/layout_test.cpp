// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named routines are the ones not implemented yet. Calling
// not_implemented ends the program and prints the name.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

namespace {

void expect_not_implemented(const char* name) {
    oa::test::expect_not_implemented(name, [&] {
        oa::kingdoms::sim::orders::not_implemented(name);
    });
}

} // namespace

int main() {
    expect_not_implemented("sim_try_vtol_land_if_can");
    return oa::test::check_exit_status();
}
