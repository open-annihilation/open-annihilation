// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms unit and feature models. This check links the library.

#include "oa/kingdoms/present/model.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::present::model::module_present());
    return oa::test::check_exit_status();
}
