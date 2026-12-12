// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The language a Kingdoms game shows. This check links the library.

#include "oa/kingdoms/ui/language.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::language::module_present());
    return oa::test::check_exit_status();
}
