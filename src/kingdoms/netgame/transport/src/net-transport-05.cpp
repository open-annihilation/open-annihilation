// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sliding window and match tree. This unit implements none of them.

#include "oa/kingdoms/netgame/transport/compress.hpp"

namespace oa::kingdoms::netgame::transport {

std::span<const std::string_view> not_implemented_compress() noexcept {
    return {};
}

} // namespace oa::kingdoms::netgame::transport
