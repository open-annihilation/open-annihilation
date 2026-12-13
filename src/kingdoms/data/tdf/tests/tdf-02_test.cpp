// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit registers no routine.

#include "oa/kingdoms/data/tdf.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::data::tdf::loads::not_implemented_routines().empty());
    return oa::test::check_exit_status();
}
