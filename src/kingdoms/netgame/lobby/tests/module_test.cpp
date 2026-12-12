// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms battle room before a network game starts. This check links the library.

#include "oa/kingdoms/netgame/lobby.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::lobby::module_present());
    return oa::test::check_exit_status();
}
