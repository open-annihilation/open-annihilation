// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each thread starts its own sequence for latency replies.
#include "requests.h"
#include "oa/test/check.hpp"

#include <cstdint>
#include <thread>

namespace {

/// Checks a fresh thread's draws against bits 16 through 30 of each state.
void check_draws() {
    uint32_t state = 1;
    for (int i = 0; i < 1000; ++i) {
        state = state * 214013u + 2531011u;
        OA_CHECK(rover_rand() == static_cast<int32_t>((state >> 16) & 0x7fffu));
    }
}

} // namespace

int main() {
    check_draws();
    std::thread worker(check_draws);
    worker.join();
    return oa::test::check_exit_status();
}
