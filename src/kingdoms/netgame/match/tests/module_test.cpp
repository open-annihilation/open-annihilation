// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms network match once play has started. This check links the library.

#include "oa/kingdoms/netgame/match.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::match::module_present());
    return oa::test::check_exit_status();
}
