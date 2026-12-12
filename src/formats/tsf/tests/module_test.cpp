// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Layered pictures for Kingdoms menu backgrounds and icons. This check links the library.

#include "oa/formats/tsf.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::tsf::module_present());
    return oa::test::check_exit_status();
}
