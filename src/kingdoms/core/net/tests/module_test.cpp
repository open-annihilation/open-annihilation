// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms network records shared by the simulation. This check links the library.

#include "oa/kingdoms/core/net.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::kingdoms::core::net::module_present());
    return oa::test::check_exit_status();
}
