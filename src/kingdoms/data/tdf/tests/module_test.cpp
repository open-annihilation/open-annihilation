// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms definition text as the game applies it. This check links the library.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::tdf::module_present());
    return oa::test::check_exit_status();
}
