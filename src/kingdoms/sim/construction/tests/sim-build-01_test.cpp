// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module declares no routine. The parameters are the order mode of a
// building-site click, the command bit that says the site was accepted, and
// the two sounds that click plays. Calling the helper ends the program and
// names what it was given.

#include "oa/kingdoms/sim/construction.hpp"

#include "oa/kingdoms/core/game.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void check_names() {
    using oa::kingdoms::sim::construction::not_implemented_routines;
    using oa::kingdoms::sim::construction::site_click_not_implemented;
    const auto names = not_implemented_routines();
    const auto registered = site_click_not_implemented;
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(registered.empty());
    OA_CHECK(names.size() == registered.size());
}

void check_parameters() {
    using oa::kingdoms::KingdomsGame;
    using namespace oa::kingdoms::sim::construction;
    std::printf(
        "parameters build_order_mode=%u placement_accepted=%u volume=%d priority=%d flag=%d\n",
        static_cast<unsigned>(build_order_mode),
        placement_accepted,
        site_sound_volume,
        site_sound_priority,
        site_sound_flag
    );
    std::printf("sounds ");
    std::fwrite(refused_site_sound.data(), 1, refused_site_sound.size(), stdout);
    std::fputc(' ', stdout);
    std::fwrite(accepted_site_sound.data(), 1, accepted_site_sound.size(), stdout);
    std::fputc('\n', stdout);
    std::printf("records game.order_mode game.command_flags game.mouse_keys\n");
    OA_CHECK(build_order_mode == 0x0e);
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::order_mode), uint8_t>));
    OA_CHECK(placement_accepted == (1u << 7));
    OA_CHECK((placement_accepted & (placement_accepted - 1u)) == 0u);
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::command_flags), uint32_t>));
    OA_CHECK((std::is_same_v<decltype(KingdomsGame::mouse_keys), uint32_t>));
    OA_CHECK(refused_site_sound == "notoktobuild");
    OA_CHECK(accepted_site_sound == "oktobuild");
    OA_CHECK(refused_site_sound != accepted_site_sound);
    OA_CHECK(site_sound_volume == 127);
    OA_CHECK(site_sound_volume >= 0);
    OA_CHECK(site_sound_volume <= 127);
    OA_CHECK(site_sound_priority == 7);
    OA_CHECK(site_sound_flag == 0);
}

#ifndef _WIN32
void expect_named_end() {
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
        oa::kingdoms::sim::construction::not_implemented("pending");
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
    OA_CHECK(std::strcmp(buffer, "not implemented: pending\n") == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_names();
    check_parameters();
#ifndef _WIN32
    expect_named_end();
#endif
    return oa::test::check_exit_status();
}
