// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Starting a Kingdoms online session from the War Room. This check links the library.

#include "oa/boneyards/launch_kingdoms.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::launch_kingdoms::module_present());
    return oa::test::check_exit_status();
}
