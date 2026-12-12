// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms demo as its own game. This check links the library.

#include "oa/kingdoms/session/demo.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::session::demo::module_present());
    return oa::test::check_exit_status();
}
