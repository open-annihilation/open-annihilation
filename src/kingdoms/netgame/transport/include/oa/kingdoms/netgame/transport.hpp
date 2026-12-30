// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The transport's headers, and the call that names a missing service and ends the program.
#pragma once

#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"

#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Prints `not implemented:` and the name, then ends the program.
[[noreturn]] inline void not_implemented(std::string_view name) noexcept {
    std::fprintf(stderr, "not implemented: %.*s\n", static_cast<int>(name.size()), name.data());
    std::fflush(stderr);
    std::abort();
}

} // namespace oa::kingdoms::netgame::transport
