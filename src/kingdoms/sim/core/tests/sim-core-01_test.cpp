// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named unit routines have no body yet. Calling the shared end names
// the routine. The three groups together are the module's whole list.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using std::string_view;

constexpr string_view k_units[] = {
    "sim_place_unit",
    "net_handle_unit_spawn",
    "sim_step_unit",
};

void expect_names(std::span<const string_view> names, std::span<const string_view> expected) {
    OA_CHECK(names.size() == expected.size());
    for (std::size_t i = 0; i < names.size() && i < expected.size(); ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == expected[i]);
    }
}

void check_units() {
    expect_names(oa::kingdoms::sim::core::units::not_implemented_routines(), k_units);
}

#ifndef _WIN32
void expect_named_end(string_view name) {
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
        oa::kingdoms::sim::core::not_implemented(name);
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

void check_player_walk();
void check_match_tick();

int main() {
    const auto units = oa::kingdoms::sim::core::units::not_implemented_routines();
    const auto walk = oa::kingdoms::sim::core::walk::not_implemented_routines();
    const auto tick = oa::kingdoms::sim::core::tick::not_implemented_routines();
    std::printf("not implemented %zu\n", units.size() + walk.size() + tick.size());
    check_units();
    check_player_walk();
    check_match_tick();
#ifndef _WIN32
    expect_named_end("sim_place_unit");
    expect_named_end("sim_step_units_and_send_state");
    expect_named_end("sim_tick");
#endif
    return oa::test::check_exit_status();
}
