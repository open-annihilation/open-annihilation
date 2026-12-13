// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battle room lists the routines that have no body yet and checks the
// mark stored for a colour no seat holds.

#include "oa/kingdoms/netgame/lobby.hpp"

#include "oa/kingdoms/core/net.h"
#include "oa/test/check.hpp"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

constexpr std::string_view k_expected[] = {
    "net_open_battle_password",
    "net_open_room_password",
    "net_ask_tcpip_address",
    "net_store_game_address",
    "net_store_tcpip_address",
    "net_open_select_game",
    "net_open_tcp_password",
    "net_launch_zone_match",
    "net_build_host_form",
    "net_read_hosted_options",
    "boneyards_open_battlemenumulti",
    "net_on_enumerate_sessions",
};

void check_listed_names() {
    using oa::kingdoms::netgame::lobby::not_implemented_routines;
    const auto listed = not_implemented_routines();
    OA_CHECK(listed.size() == std::size(k_expected));
    for (std::size_t i = 0; i < listed.size() && i < std::size(k_expected); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

void check_colour_mark() {
    using namespace oa::kingdoms::netgame::lobby;
    OA_CHECK(colour_free_mark == OA_KINGDOMS_PLAYER_COUNT);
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
            oa::kingdoms::netgame::lobby::not_implemented("net_open_select_game");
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
    OA_CHECK(std::strstr(text, "not implemented: net_open_select_game") != nullptr);
}
#endif

} // namespace

int main() {
    check_listed_names();
    check_colour_mark();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
