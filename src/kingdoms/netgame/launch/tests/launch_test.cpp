// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live launch settings stay one block. The match report is the reader.
// Nothing in the running game calls the getter yet.

#include "oa/kingdoms/netgame/launch.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>

namespace {

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/netgame/launch/tests/cases/launch_test.txt"};

struct NetGetOnlineLaunchBlockCase {
    const char* name{};
    oa::test::Ref result{};
};

inline const auto& net_get_online_launch_block_cases = reference_file.cases<NetGetOnlineLaunchBlockCase, 1>("net_get_online_launch_block");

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
