// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The speeds a game may be set to, and the host's lock on them.
#include "oa/sim/speed_range.hpp"

#include "oa/test/check.hpp"

namespace speed = oa::sim::speed;

int main() {
    // A host's lock is typed relative to normal and kept within the rules' range.
    const speed::Range whole{0, 20};
    OA_CHECK(speed::locked(whole, 0, 5).slowest == 10 && speed::locked(whole, 0, 5).fastest == 15);
    OA_CHECK(
        speed::locked(whole, -10, 10).slowest == 0 && speed::locked(whole, -10, 10).fastest == 20
    );
    OA_CHECK(
        speed::locked(whole, -30, 30).slowest == 0 && speed::locked(whole, -30, 30).fastest == 20
    );
    // A fastest below the slowest is raised to it.
    OA_CHECK(speed::locked(whole, 5, 0).slowest == 15 && speed::locked(whole, 5, 0).fastest == 15);
    // A narrower range narrows the lock further.
    OA_CHECK(speed::locked(speed::Range{5, 15}, -10, 2).slowest == 5);
    OA_CHECK(speed::locked(speed::Range{5, 15}, -10, 2).fastest == 12);
    OA_CHECK(speed::locked(speed::Range{5, 15}, 8, 9).slowest == 15);

    auto lock = speed::read_lock_line(".syncon 0 5");
    OA_CHECK(lock.request == speed::LockRequest::lock && lock.low == 0 && lock.high == 5);
    lock = speed::read_lock_line("  .SyncOn -5 20");
    OA_CHECK(lock.request == speed::LockRequest::lock && lock.low == -5 && lock.high == 20);
    lock = speed::read_lock_line(".syncon");
    OA_CHECK(lock.request == speed::LockRequest::lock && lock.low == 0 && lock.high == 0);
    lock = speed::read_lock_line(".syncon x 3");
    OA_CHECK(lock.request == speed::LockRequest::lock && lock.low == 0 && lock.high == 3);
    OA_CHECK(speed::read_lock_line(".syncoff").request == speed::LockRequest::unlock);
    OA_CHECK(speed::read_lock_line(".SYNCOFF now").request == speed::LockRequest::unlock);
    OA_CHECK(speed::read_lock_line(".synconce 1 2").request == speed::LockRequest::none);
    OA_CHECK(speed::read_lock_line("syncon 1 2").request == speed::LockRequest::none);
    OA_CHECK(speed::read_lock_line("hello").request == speed::LockRequest::none);
    OA_CHECK(speed::read_lock_line(nullptr).request == speed::LockRequest::none);

    return oa::test::check_exit_status();
}
