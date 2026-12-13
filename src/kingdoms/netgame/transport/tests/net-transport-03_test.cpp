// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The receive unit registers no routine still to implement.

#include "oa/kingdoms/netgame/transport/receive.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::netgame::transport::not_implemented_receive().empty());
    return oa::test::check_exit_status();
}
