// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Packages of enhanced graphics a mod can install. This check links the library.

#include "oa/formats/graphics_pack.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::graphics_pack::module_present());
    return oa::test::check_exit_status();
}
