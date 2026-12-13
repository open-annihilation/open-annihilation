// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The status unit's named routines, in declaration order.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

int main() {
    using oa::kingdoms::netgame::records_port::status_not_implemented;
    constexpr std::string_view k_expected[] = {
        "net_send_shared_resource",
        "net_send_status_handshake",
        "net_send_player_status",
        "net_handle_player_status",
        "net_send_shared_dword",
        "net_send_colour",
        "net_send_colour_request",
    };
    std::printf("not implemented %zu\n", status_not_implemented.size());
    OA_CHECK(status_not_implemented.size() == std::size(k_expected));
    for (std::size_t i = 0; i < status_not_implemented.size(); ++i) {
        std::fwrite(status_not_implemented[i].data(), 1, status_not_implemented[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(status_not_implemented[i] == k_expected[i]);
    }
    return oa::test::check_exit_status();
}
