// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Route and address queries. This unit implements none of them.

#include "oa/kingdoms/netgame/transport/route.hpp"

namespace oa::kingdoms::netgame::transport {

std::span<const std::string_view> not_implemented_route() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport
