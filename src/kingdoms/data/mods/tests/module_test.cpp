// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Which mods a Kingdoms game accepts. This check links the library.

#include "oa/kingdoms/data/mods.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::mods::module_present());
    return oa::test::check_exit_status();
}
