// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Status, colour, and the shared counter. Only the counter send has a firm
// signature.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 7> status_not_implemented = {
    "net_send_shared_resource",
    "net_send_status_handshake",
    "net_send_player_status",
    "net_handle_player_status",
    "net_send_shared_dword",
    "net_send_colour",
    "net_send_colour_request",
};

/// Prints not implemented: and the name, then ends the program.
void net_send_shared_dword();

} // namespace oa::kingdoms::netgame::records_port
