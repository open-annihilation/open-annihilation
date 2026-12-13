// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Status and the counter record. Only the counter send has a firm signature.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 5> status_not_implemented = {
    "net_send_shared_resource",
    "net_send_status_handshake",
    "net_send_player_status",
    "net_handle_player_status",
    "net_send_shared_dword",
};

/// Broadcasts the 5-byte counter from the id of seat 0 and then increments it.
void net_send_shared_dword();

} // namespace oa::kingdoms::netgame::records
