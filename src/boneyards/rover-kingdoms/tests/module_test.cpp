// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms side of the online client. This check links the library.

#include "oa/boneyards/rover_kingdoms.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::rover_kingdoms::module_present());
    return oa::test::check_exit_status();
}
