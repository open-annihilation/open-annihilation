// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms computer players. This check links the library.

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::sim::ai::module_present());
    return oa::test::check_exit_status();
}
