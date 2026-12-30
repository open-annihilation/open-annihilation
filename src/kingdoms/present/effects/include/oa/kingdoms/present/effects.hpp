// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms battle effects.
#pragma once

#include "oa/kingdoms/present/effects/airborne_particles.hpp"
#include "oa/kingdoms/present/effects/flames_and_spray.hpp"
#include "oa/kingdoms/present/effects/lightning.hpp"
#include "oa/kingdoms/present/effects/model_emitters.hpp"
#include "oa/kingdoms/present/effects/texture_emitters.hpp"
#include "oa/kingdoms/present/effects/world_effects.hpp"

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
