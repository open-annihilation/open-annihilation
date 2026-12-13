// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Session calls. This unit implements none of them.

#include "oa/kingdoms/netgame/transport/session.hpp"

namespace oa::kingdoms::netgame::transport {

std::span<const std::string_view> not_implemented_session() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport
