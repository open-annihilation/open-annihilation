// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The session unit's named routines, in declaration order.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

int main() {
    using oa::kingdoms::netgame::records_port::session_not_implemented;
    constexpr std::string_view k_expected[] = {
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
    std::printf("not implemented %zu\n", session_not_implemented.size());
    OA_CHECK(session_not_implemented.size() == std::size(k_expected));
    for (std::size_t i = 0; i < session_not_implemented.size(); ++i) {
        std::fwrite(
            session_not_implemented[i].data(), 1, session_not_implemented[i].size(), stdout
        );
        std::fputc('\n', stdout);
        OA_CHECK(session_not_implemented[i] == k_expected[i]);
    }
    return oa::test::check_exit_status();
}
