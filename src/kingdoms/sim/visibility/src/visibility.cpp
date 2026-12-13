// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms visibility. No routine is declared yet. A named call ends the program.

#include "oa/kingdoms/sim/visibility.hpp"

#include <cstdio>
#include <cstdlib>

namespace oa::kingdoms::sim::visibility {

[[noreturn]] void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

std::span<const std::string_view> not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::visibility
