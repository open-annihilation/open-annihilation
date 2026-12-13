// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The route unit registers no routine still to implement.

#include "oa/kingdoms/netgame/transport/route.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_route().empty());
    return oa::test::check_exit_status();
}
