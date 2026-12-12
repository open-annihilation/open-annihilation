// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms network session from join to the end screen. This check links the library.

#include "oa/kingdoms/netgame/session.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::session::module_present());
    return oa::test::check_exit_status();
}
