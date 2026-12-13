// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Records a match applies while seats join and play: chat, combat, and the
// dispatch. Only the clock send has a firm signature.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 12> session_not_implemented = {
    "net_send_disconnect",
    "net_send_alliance",
    "net_send_reject",
    "net_send_chat",
    "net_dispatch_records",
    "net_send_unit_spawn",
    "net_send_aim",
    "net_send_fire",
    "net_handle_aim",
    "net_handle_fire",
    "net_send_ping",
    "net_handle_ping",
};

/// Prints not implemented: and the name, then ends the program.
void net_send_ping();

} // namespace oa::kingdoms::netgame::records_port
