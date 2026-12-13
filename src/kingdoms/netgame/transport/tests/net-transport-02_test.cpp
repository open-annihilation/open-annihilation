// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The condenser unit registers no routine still to implement.

#include "oa/kingdoms/netgame/transport/condenser.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_condenser().empty());
    return oa::test::check_exit_status();
}
