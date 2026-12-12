// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms scenario files. This check links the library.

#include "oa/formats/crt.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::crt::module_present());
    return oa::test::check_exit_status();
}
