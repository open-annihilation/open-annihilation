// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module registers no routine still to implement.

#include "oa/kingdoms/netgame/transport.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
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

void print_not_implemented() {
    namespace transport = oa::kingdoms::netgame::transport;
    const std::span<const std::string_view> lists[] = {
        transport::not_implemented_route(),
        transport::not_implemented_condenser(),
        transport::not_implemented_receive(),
        transport::not_implemented_session(),
        transport::not_implemented_compress(),
    };
    std::size_t total = 0;
    for (const std::span<const std::string_view> names : lists) {
        total += names.size();
        for (const std::string_view name : names) {
            std::fwrite("not implemented: ", 1, sizeof "not implemented: " - 1, stdout);
            std::fwrite(name.data(), 1, name.size(), stdout);
            std::fputc('\n', stdout);
        }
    }
    // No routine of this module is still to implement, so the registered set is empty.
    OA_CHECK(total == 0);
}

#ifndef _WIN32
void check_not_implemented_ends_the_program() {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1)
            oa::kingdoms::netgame::transport::not_implemented("layout");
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
    OA_CHECK(std::strstr(text, "not implemented: layout") != nullptr);
}
#endif

} // namespace

int main() {
    print_not_implemented();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
