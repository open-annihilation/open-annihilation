// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Loopback addresses that let several rooms bind in one process, and what a test says where its
// rooms do not run.
#pragma once

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdio>
#include <string>
#include <string_view>

#ifndef _WIN32
#include <unistd.h>

namespace oa::kingdoms::app::tests {

/// Names a loopback address of this test process, so that tests run side by side never share one.
///
/// @param base the address's second number, one for each room of the process
inline std::string loopback_address(int base) {
    const auto pid = static_cast<unsigned>(::getpid());
    return "127." + std::to_string(base) + "." + std::to_string((pid >> 8) & 255) + "." +
           std::to_string(pid & 255);
}

} // namespace oa::kingdoms::app::tests
#endif

#if !defined(__linux__)
namespace oa::kingdoms::app::tests {

inline constexpr std::string_view rooms_run_on_linux =
    "each room needs a loopback address of its own, and only Linux gives every one without set-up";

/// Ends a test that is about its rooms, on a system where they do not run.
///
/// @param what the cases that did not run
/// @return the failed status when an earlier check failed; otherwise the test ends as skipped
[[nodiscard]] inline int skip_rooms(std::string_view what) {
    if (const int failed = oa::test::check_exit_status(); failed != 0)
        return failed;
    oa::test::skip_test(what, rooms_run_on_linux);
}

/// Says which cases a test leaves out on a system where its rooms do not run. The test's other
/// cases give its result.
///
/// @param what the cases that did not run
inline void leave_out_rooms(std::string_view what) {
    std::printf(
        "skipped %.*s: %.*s\n",
        static_cast<int>(what.size()),
        what.data(),
        static_cast<int>(rooms_run_on_linux.size()),
        rooms_run_on_linux.data()
    );
}

} // namespace oa::kingdoms::app::tests
#endif
