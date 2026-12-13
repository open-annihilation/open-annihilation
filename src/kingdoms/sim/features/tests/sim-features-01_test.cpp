// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module declares no routine. The parameters are the size of a
// feature-animation record, the link that ends a list, and the three match
// fields that head the lists. Calling the helper ends the program and names
// what it was given.

#include "oa/kingdoms/sim/features.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

void check_names() {
    using oa::kingdoms::sim::features::not_implemented_routines;
    using oa::kingdoms::sim::features::pool_not_implemented;
    const auto names = not_implemented_routines();
    const auto registered = pool_not_implemented;
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(registered.empty());
    OA_CHECK(names.size() == registered.size());
}

void check_parameters() {
    using namespace oa::kingdoms::sim::features;
    std::printf(
        "parameters feature_anim_bytes=%d feature_count=%d feature_link_none=%d\n",
        feature_anim_bytes,
        OA_KINGDOMS_FEATURE_ANIM_COUNT,
        feature_link_none
    );
    std::printf("lists active=feature_index settled=feature_slot free=feature_extra\n");
    OA_CHECK(feature_anim_bytes == 0x60);
    OA_CHECK(OA_KINGDOMS_FEATURE_ANIM_COUNT == 2048);
    OA_CHECK(OA_KINGDOMS_FEATURE_ANIM_COUNT * feature_anim_bytes == 0x30000);
    OA_CHECK(feature_link_none == -1);
    OA_CHECK(active_list == &oa::kingdoms::KingdomsGame::feature_index);
    OA_CHECK(settled_list == &oa::kingdoms::KingdomsGame::feature_slot);
    OA_CHECK(free_list == &oa::kingdoms::KingdomsGame::feature_extra);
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
        oa::kingdoms::sim::features::not_implemented("feature_pool");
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
    OA_CHECK(std::strcmp(buffer, "not implemented: feature_pool\n") == 0);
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
