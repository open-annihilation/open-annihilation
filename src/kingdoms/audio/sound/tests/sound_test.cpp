// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A missing sound service names itself and ends the program.

#include "oa/kingdoms/audio/sound.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"

namespace {
// The call proves the printer ends the program and writes the name it was given.
void check_not_implemented_ends_the_program() {
    oa::test::expect_abort_with("not implemented: pending", [] {
        oa::kingdoms::audio::sound::not_implemented("pending");
    });
}

} // namespace

int main() {
    check_not_implemented_ends_the_program();
    return oa::test::check_exit_status();
}
