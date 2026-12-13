// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The profile group names one routine that has no body yet. The knowledge
// group and the squad group declare none. Calling the named routine's
// stand-in ends the program and names it.

#include "oa/kingdoms/sim/ai.hpp"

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

constexpr std::string_view k_profile[] = {
    "sim_load_default_ai",
};

void check_profile() {
    const auto names = oa::kingdoms::sim::ai::profile::not_implemented_routines();
    OA_CHECK(names.size() == sizeof k_profile / sizeof k_profile[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_profile / sizeof k_profile[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_profile[i]);
    }
    OA_CHECK(oa::kingdoms::sim::ai::profile::land_grid_margin == 6);
    OA_CHECK(oa::kingdoms::sim::ai::profile::water_grid_margin == 9);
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
        oa::kingdoms::sim::ai::not_implemented(name);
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

void check_knowledge();
void check_squads();

int main() {
    const auto profile = oa::kingdoms::sim::ai::profile::not_implemented_routines();
    const auto knowledge = oa::kingdoms::sim::ai::knowledge::not_implemented_routines();
    const auto squads = oa::kingdoms::sim::ai::squads::not_implemented_routines();
    std::printf("not implemented %zu\n", profile.size() + knowledge.size() + squads.size());
    check_profile();
    check_knowledge();
    check_squads();
#ifndef _WIN32
    for (const std::string_view name : profile)
        expect_named_end(name);
    for (const std::string_view name : knowledge)
        expect_named_end(name);
    for (const std::string_view name : squads)
        expect_named_end(name);
#endif
    return oa::test::check_exit_status();
}
