// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The directed unit's named routines, in declaration order.

#include "oa/kingdoms/netgame/records_port.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <iterator>
#include <string_view>

int main() {
    using oa::kingdoms::netgame::records_port::directed_not_implemented;
    constexpr std::string_view k_expected[] = {
        "net_send_directed_byte",
        "net_handle_directed_byte",
    };
    std::printf("not implemented %zu\n", directed_not_implemented.size());
    OA_CHECK(directed_not_implemented.size() == std::size(k_expected));
    for (std::size_t i = 0; i < directed_not_implemented.size(); ++i) {
        std::fwrite(
            directed_not_implemented[i].data(), 1, directed_not_implemented[i].size(), stdout
        );
        std::fputc('\n', stdout);
        OA_CHECK(directed_not_implemented[i] == k_expected[i]);
    }
    return oa::test::check_exit_status();
}
