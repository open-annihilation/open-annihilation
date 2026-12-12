// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recording a Kingdoms game as it is played. This check links the library.

#include "oa/kingdoms/session/recorder.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::session::recorder::module_present());
    return oa::test::check_exit_status();
}
