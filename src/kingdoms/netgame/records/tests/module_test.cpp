// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Records a Kingdoms network game sends and receives. This check links the library.

#include "oa/kingdoms/netgame/records.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::records::module_present());
    return oa::test::check_exit_status();
}
