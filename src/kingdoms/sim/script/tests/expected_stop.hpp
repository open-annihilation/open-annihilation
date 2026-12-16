// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/test/check.hpp"

#ifndef _WIN32
#include <csignal>
#include <cstdio>
#include <string_view>
#include <sys/wait.h>
#include <unistd.h>

namespace oa::kingdoms::sim::script::test {

/// Checks the diagnostic and termination of a required operation.
inline void expect_abort_message(void (*body)(), std::string_view message) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(message == buffer);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

/// Checks that the missing operation names itself.
inline void expect_abort(void (*body)(), std::string_view name) {
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    expect_abort_message(body, expected);
}

} // namespace oa::kingdoms::sim::script::test
#endif
