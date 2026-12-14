// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms camera and what it shows.
#pragma once

#include "oa/kingdoms/present/view/start_and_cursor.hpp"
#include "oa/kingdoms/present/view/camera.hpp"
#include "oa/kingdoms/present/view/projection.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::present::view {

/// Names the missing routine on standard error and ends the program.
/// @param name the routine requested
[[noreturn]] inline void not_implemented(const char* name) noexcept {
    std::fprintf(stderr, "not implemented: %s\n", name);
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::present::view
