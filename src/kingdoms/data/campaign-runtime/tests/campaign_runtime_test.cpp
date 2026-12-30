// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Calling not_implemented prints the name it is given and ends the program.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

namespace {
void check_named_call_ends_the_program() {
    oa::test::expect_abort_with("not implemented: called", [] {
        oa::kingdoms::data::campaign_runtime::not_implemented("called");
    });
}

} // namespace

int main() {
    check_named_call_ends_the_program();
    return oa::test::check_exit_status();
}
