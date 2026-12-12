// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms movie screens. This check links the library.

#include "oa/kingdoms/ui/screens_movies.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::ui::screens_movies::module_present());
    return oa::test::check_exit_status();
}
