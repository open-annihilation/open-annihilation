// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks a match owner's storage contract in a child process.
#pragma once

#ifndef _WIN32
#include "oa/test/check.hpp"
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>

namespace feature_tests {

/// The match must stop before it reads beyond the supplied span.
template <class Operation>
void expect_abort(Operation operation) {
    const auto child = fork();
    if (!child) {
        operation();
        _exit(0);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
} // namespace feature_tests
#endif
