// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies drawn by engine code this library does not link yet. This unit registers no name. The registered names are the ones that have no body yet.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>

void check_render_core_02() {
    const auto names = oa::kingdoms::present::core::pending_render_core_02();
    std::printf("render-core-02 %zu\n", names.size());
    OA_CHECK(names.empty());
}
