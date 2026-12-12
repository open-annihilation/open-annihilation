// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared campaign Kingdoms players join together. This check links the library.

#include "oa/boneyards/kingdoms_crusades.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::kingdoms_crusades::module_present());
    return oa::test::check_exit_status();
}
