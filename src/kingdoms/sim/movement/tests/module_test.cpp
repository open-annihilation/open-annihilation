// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How Kingdoms units move. This check links the library.

#include "oa/kingdoms/sim/movement.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::movement::module_present());
    return oa::test::check_exit_status();
}
