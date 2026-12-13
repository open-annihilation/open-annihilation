// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Receive ring and player frames. This unit implements none of them.

#include "oa/kingdoms/netgame/transport/receive.hpp"

namespace oa::kingdoms::netgame::transport {

std::span<const std::string_view> not_implemented_receive() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport
