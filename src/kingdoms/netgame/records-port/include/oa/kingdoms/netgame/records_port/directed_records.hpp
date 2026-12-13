// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The two-byte directed record. Its signature is not firm, so only the names
// are here.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 2> directed_not_implemented = {
    "net_send_directed_byte",
    "net_handle_directed_byte",
};

} // namespace oa::kingdoms::netgame::records_port
