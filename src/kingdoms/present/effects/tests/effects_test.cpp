// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A missing battle-effect service names itself and ends the program.

#include "oa/kingdoms/present/effects.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

namespace {
void check_named_call_ends_the_program() {
    oa::test::expect_abort_with("not implemented: render_spawn_smoke", [] {
        oa::kingdoms::present::effects::not_implemented("render_spawn_smoke");
    });
}

} // namespace

int main() {
    check_named_call_ends_the_program();
    return oa::test::check_exit_status();
}
