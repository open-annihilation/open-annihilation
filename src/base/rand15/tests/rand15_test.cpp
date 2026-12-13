// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The process stream before any seed: it starts from 1, so its first draws
// are those of the stream seeded 1.
#include "oa/base/rand15.hpp"

#include "oa/test/check.hpp"

int main() {
    namespace rand15 = oa::base::rand15;
    OA_CHECK(rand15::rand15() == 41);
    OA_CHECK(rand15::rand15() == 18467);
    rand15::rand15_seed(1);
    OA_CHECK(rand15::rand15_source(nullptr) == 41);
    return oa::test::check_exit_status();
}
