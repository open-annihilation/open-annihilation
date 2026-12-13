// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The setup unit's named routines, in declaration order.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

int main() {
    using oa::kingdoms::netgame::records_port::setup_not_implemented;
    constexpr std::string_view k_expected[] = {
        "net_pack_path_state",
        "net_exchange_machine_group",
        "net_send_player_setup",
    };
    std::printf("not implemented %zu\n", setup_not_implemented.size());
    OA_CHECK(setup_not_implemented.size() == std::size(k_expected));
    for (std::size_t i = 0; i < setup_not_implemented.size(); ++i) {
        std::fwrite(setup_not_implemented[i].data(), 1, setup_not_implemented[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(setup_not_implemented[i] == k_expected[i]);
    }
    return oa::test::check_exit_status();
}
