// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live campaign names no routine. Calling not_implemented still prints
// the name it is given and ends the program.

#include "oa/kingdoms/data/campaign_runtime.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void check_named_none() {
    const auto listed =
        oa::kingdoms::data::campaign_runtime::instance::not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(oa::kingdoms::data::campaign_runtime::instance::not_implemented_count == 0);
    OA_CHECK(listed.empty());
}

#ifndef _WIN32
void check_named_call_ends_the_program() {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            oa::kingdoms::data::campaign_runtime::not_implemented("called");
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "not implemented: called") != nullptr);
}
#endif

} // namespace

int main() {
    check_named_none();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
