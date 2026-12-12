// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reports a Kingdoms online match sends when it ends. This check links the library.

#include "oa/boneyards/report_kingdoms.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::boneyards::report_kingdoms::module_present());
    return oa::test::check_exit_status();
}
