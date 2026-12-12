// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms network records bound to this game's layout. This check links the library.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::records_port::module_present());
    return oa::test::check_exit_status();
}
