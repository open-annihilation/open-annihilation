// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Condenser send and receive. This unit implements none of them.

#include "oa/kingdoms/netgame/transport/condenser.hpp"

namespace oa::kingdoms::netgame::transport {

std::span<const std::string_view> not_implemented_condenser() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport
