// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A click that accepts or refuses a building site. This unit declares no
// routine. A call that still has no body names itself and ends the program.

#include "oa/kingdoms/sim/construction.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::construction {

void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::sim::construction

static_assert(oa::kingdoms::sim::construction::site_click_not_implemented.empty());
static_assert(oa::kingdoms::sim::construction::build_order_mode == 0x0e);
static_assert(oa::kingdoms::sim::construction::placement_accepted == (1u << 7));
