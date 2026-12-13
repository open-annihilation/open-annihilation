// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Five transport units. Each registers the routines it still has to implement,
// and the call a routine with no body yet uses.
#pragma once

#include "oa/kingdoms/netgame/transport/compress.hpp"
#include "oa/kingdoms/netgame/transport/condenser.hpp"
#include "oa/kingdoms/netgame/transport/receive.hpp"
#include "oa/kingdoms/netgame/transport/route.hpp"
#include "oa/kingdoms/netgame/transport/session.hpp"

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
