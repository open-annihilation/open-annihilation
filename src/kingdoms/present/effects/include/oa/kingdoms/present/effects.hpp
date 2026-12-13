// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms battle effects. Named routines have no body yet.
#pragma once

#include "oa/kingdoms/present/effects/render_effects_03.hpp"
#include "oa/kingdoms/present/effects/render_effects_04.hpp"
#include "oa/kingdoms/present/effects/render_effects_05.hpp"
#include "oa/kingdoms/present/effects/render_effects_06.hpp"
#include "oa/kingdoms/present/effects/render_effects_07.hpp"
#include "oa/kingdoms/present/effects/render_effects_08.hpp"
#include "oa/kingdoms/present/effects/render_effects_09.hpp"
#include "oa/kingdoms/present/effects/render_effects_10.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::present::effects {

/// Prints `not implemented:` and the name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::present::effects
