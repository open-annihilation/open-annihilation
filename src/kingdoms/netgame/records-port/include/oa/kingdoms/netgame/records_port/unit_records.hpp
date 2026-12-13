// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit-name exchange and the unit-state record. The signatures are not firm,
// so only the names are here.
#pragma once

#include <array>
#include <string_view>

namespace oa::kingdoms::netgame::records_port {

/// Names this unit still has to implement.
inline constexpr std::array<std::string_view, 7> unit_record_not_implemented = {
    "net_checksum_unit_names",
    "net_send_unit_name_list",
    "net_match_watcher_names",
    "net_handle_unit_name_list",
    "net_accept_unit_name_list",
    "net_send_unit_state",
    "net_write_unit_full_state",
};

} // namespace oa::kingdoms::netgame::records_port
