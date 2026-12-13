// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The mission-file group declares no routine. The map-script group and the
// victory scan name routines that have no body yet. Calling one ends the
// program and names it.

#include "oa/kingdoms/sim/scenario.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void check_mission_files() {
    const auto names = oa::kingdoms::sim::scenario::mission_files::not_implemented_routines();
    OA_CHECK(names.empty());
}

#ifndef _WIN32
void expect_named_end(std::string_view name) {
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
        oa::kingdoms::sim::scenario::not_implemented(name);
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
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

void check_map_script();
void check_victory();

int main() {
    const auto files = oa::kingdoms::sim::scenario::mission_files::not_implemented_routines();
    const auto script = oa::kingdoms::sim::scenario::map_script::not_implemented_routines();
    const auto victory = oa::kingdoms::sim::scenario::victory::not_implemented_routines();
    std::printf("not implemented %zu\n", files.size() + script.size() + victory.size());
    check_mission_files();
    check_map_script();
    check_victory();
#ifndef _WIN32
    for (const std::string_view name : script)
        expect_named_end(name);
    for (const std::string_view name : victory)
        expect_named_end(name);
#endif
    return oa::test::check_exit_status();
}
