// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A missing transport service names itself and ends the program.

#include "oa/kingdoms/netgame/transport.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

#include <cstdio>

namespace {
void check_not_implemented_ends_the_program() {
    oa::test::expect_abort_with("not implemented: layout", [] {
        oa::kingdoms::netgame::transport::not_implemented("layout");
    });
}

} // namespace

int main() {
    check_not_implemented_ends_the_program();
    return oa::test::check_exit_status();
}
