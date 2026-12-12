// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The picture a Kingdoms frame is drawn into. This check links the library.

#include "oa/kingdoms/present/surface.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::surface::module_present());
    return oa::test::check_exit_status();
}
