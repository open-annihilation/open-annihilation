// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Orders given to Kingdoms units. This check links the library.

#include "oa/kingdoms/sim/orders.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::orders::module_present());
    return oa::test::check_exit_status();
}
