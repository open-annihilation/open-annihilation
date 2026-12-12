// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms network match bound to the records of this game. This check links the library.

#include "oa/kingdoms/netgame/match_port.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::match_port::module_present());
    return oa::test::check_exit_status();
}
