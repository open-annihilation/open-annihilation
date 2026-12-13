// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module declares three routines with no body, leaves one unnamed
// routine undeclared, and publishes the speed limits and the added seconds
// of a Kingdoms match. Calling a declared routine ends the program and
// names it.

#include "oa/kingdoms/netgame/match_status.hpp"

#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

const char* const k_expected[] = {
    "net_mark_respawn_wait",
    "net_clear_respawn_wait",
    "net_tick_player_status",
};

void check_names() {
    using oa::kingdoms::netgame::match_status::not_implemented_routines;
    const auto names = not_implemented_routines();
    std::printf("names %zu\n", names.size());
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%s\n", names[i]);
        OA_CHECK(std::strcmp(names[i], k_expected[i]) == 0);
    }
}

void check_parameters() {
    using namespace oa::kingdoms::netgame::match_status;
    std::printf(
        "parameters speed_low=%d speed_high=%d network_speed_floor=%d stall_grace_seconds=%d\n",
        speed_low,
        speed_high,
        network_speed_floor,
        stall_grace_seconds
    );
    OA_CHECK(speed_low == 0);
    OA_CHECK(speed_high == 20);
    OA_CHECK(network_speed_floor == 1);
    OA_CHECK(stall_grace_seconds == 20);
}

#ifndef _WIN32
void call_mark() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::netgame::match_status::net_mark_respawn_wait(game, 0);
}

void call_clear() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::netgame::match_status::net_clear_respawn_wait(game, 0);
}

void call_tick() {
    oa::kingdoms::KingdomsGame game{};
    oa::kingdoms::netgame::match_status::net_tick_player_status(game, 1, 0);
}

void expect_named_end(const char* name, void (*call)()) {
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
        call();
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
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_names();
    check_parameters();
#ifndef _WIN32
    expect_named_end("net_mark_respawn_wait", call_mark);
    expect_named_end("net_clear_respawn_wait", call_clear);
    expect_named_end("net_tick_player_status", call_tick);
#endif
    return oa::test::check_exit_status();
}
