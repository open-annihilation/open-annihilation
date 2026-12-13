// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Experience stored from a veteran level. This unit declares no routine.
// A call that still has no body names itself and ends the program.

#include "oa/kingdoms/sim/health.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::health {

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::health

static_assert(oa::kingdoms::sim::health::experience_not_implemented.empty());
