// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Pause, speed and leaving a Kingdoms network game. This check links the library.

#include "oa/kingdoms/netgame/control.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::control::module_present());
    return oa::test::check_exit_status();
}
