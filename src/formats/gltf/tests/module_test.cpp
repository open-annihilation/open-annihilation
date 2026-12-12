// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// High-detail replacement models for units and features. This check links the library.

#include "oa/formats/gltf.hpp"

#include "oa/test/check.hpp"

int main() {
    OA_CHECK(oa::formats::gltf::module_present());
    return oa::test::check_exit_status();
}
