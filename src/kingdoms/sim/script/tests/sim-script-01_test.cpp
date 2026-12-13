// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The named routine has no body yet. Calling the helper ends the program
// and names what it was given.

#include "oa/kingdoms/sim/script.hpp"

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

constexpr std::string_view k_expected[] = {
    "sim_script_turn_direction",
};

void check_calls() {
    using namespace oa::kingdoms::sim::script;
    using namespace oa::kingdoms::sim::script::calls;
    const auto names = oa::kingdoms::sim::script::not_implemented_routines();
    const auto registered = calls::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.size() == 1);
    OA_CHECK(registered.size() == names.size());
    for (std::size_t i = 0; i < names.size(); ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == registered[i]);
        OA_CHECK(names[i] == k_expected[i]);
    }
    std::printf("query=%s aim=%s air=%d\n", query_weapon_name, aim_from_name, air_occupy_code);
    OA_CHECK(std::strcmp(query_weapon_name, "QueryWeapon") == 0);
    OA_CHECK(std::strcmp(aim_from_name, "AimFrom") == 0);
    OA_CHECK(air_occupy_code == 5);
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
        oa::kingdoms::sim::script::not_implemented(name);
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

void check_machine();
void check_values();
void check_program();
void check_pieces();
void check_wind();

int main() {
    check_calls();
    check_machine();
    check_values();
    check_program();
    check_pieces();
    check_wind();
#ifndef _WIN32
    for (const std::string_view name : oa::kingdoms::sim::script::not_implemented_routines())
        expect_named_end(name);
#endif
    return oa::test::check_exit_status();
}
