// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The unit-record unit's named routines, in declaration order.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

int main() {
    using oa::kingdoms::netgame::records_port::unit_record_not_implemented;
    constexpr std::string_view k_expected[] = {
        "net_checksum_unit_names",
        "net_send_unit_name_list",
        "net_match_watcher_names",
        "net_handle_unit_name_list",
        "net_accept_unit_name_list",
        "net_send_unit_state",
        "net_write_unit_full_state",
    };
    std::printf("not implemented %zu\n", unit_record_not_implemented.size());
    OA_CHECK(unit_record_not_implemented.size() == std::size(k_expected));
    for (std::size_t i = 0; i < unit_record_not_implemented.size(); ++i) {
        std::fwrite(
            unit_record_not_implemented[i].data(), 1, unit_record_not_implemented[i].size(), stdout
        );
        std::fputc('\n', stdout);
        OA_CHECK(unit_record_not_implemented[i] == k_expected[i]);
    }
    return oa::test::check_exit_status();
}
