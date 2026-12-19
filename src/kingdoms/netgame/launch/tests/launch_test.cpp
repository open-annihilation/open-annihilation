// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live launch settings stay one block. The match report is the reader.
// Nothing in the running game calls the getter yet.

#include "oa/kingdoms/netgame/launch.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>

namespace {

// clang-format off
// Reference cases, generated: set nqhxkwnpxr, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NetGetOnlineLaunchBlockRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NetGetOnlineLaunchBlockCase {
    const char* name{};
    NetGetOnlineLaunchBlockRef result{};
};
inline constexpr NetGetOnlineLaunchBlockCase net_get_online_launch_block_cases[] = {
    {"live block", {-3, 0}},
};
// End of reference cases nqhxkwnpxr.
// clang-format on

using oa::kingdoms::netgame::launch::net_get_online_launch_block;

void check_launch_block() {
    for (const auto& item : net_get_online_launch_block_cases) {
        const int before = oa::test::failed_checks();
        auto* first = net_get_online_launch_block();
        auto* second = net_get_online_launch_block();
        OA_CHECK(item.name != nullptr);
        OA_CHECK(first != nullptr);
        OA_CHECK(first == second);
        OA_CHECK(sizeof(*first) == 0x162);
        if (oa::test::failed_checks() != before)
            std::fprintf(stderr, "Launch block case: %s\n", item.name);
    }
}

} // namespace

int main() {
    check_launch_block();
    return oa::test::check_exit_status();
}
