// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Opening a Kingdoms network game from the battle room. This check links the library.

#include "oa/kingdoms/netgame/launch.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::launch::module_present());
    return oa::test::check_exit_status();
}
