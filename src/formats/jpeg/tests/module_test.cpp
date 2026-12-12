// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// JPEG pictures used for Kingdoms terrain and unit art. This check links the library.

#include "oa/formats/jpeg.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::jpeg::module_present());
    return oa::test::check_exit_status();
}
