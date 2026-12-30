// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms map features in a battle. A call that still has no body names
// itself and ends the program. Nothing here answers as if it had run.

#include "oa/kingdoms/sim/features.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::features {

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::features
