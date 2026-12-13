// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module names the one routine it has not written, and calling it ends
// the program with that name.

#include "oa/kingdoms/data/tdf.hpp"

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

constexpr std::string_view k_not_implemented[] = {
    "tdf_load_quickstart",
};

void check_not_implemented_names() {
    using oa::kingdoms::data::tdf::document::not_implemented_routines;
    const auto quickstart = oa::kingdoms::data::tdf::quickstart::not_implemented_routines();
    const auto loads = oa::kingdoms::data::tdf::loads::not_implemented_routines();
    const auto document = not_implemented_routines();
    const std::size_t count = quickstart.size() + loads.size() + document.size();
    std::printf("not implemented %zu\n", count);
    OA_CHECK(count == std::size(k_not_implemented));
    OA_CHECK(loads.empty());
    OA_CHECK(document.empty());
    OA_CHECK(quickstart.size() == std::size(k_not_implemented));
    for (std::size_t i = 0; i < quickstart.size() && i < std::size(k_not_implemented); ++i) {
        std::fwrite(quickstart[i].data(), 1, quickstart[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(quickstart[i] == k_not_implemented[i]);
    }
}

#ifndef _WIN32
void check_named_call_ends_the_program() {
    std::fflush(stdout);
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
            oa::kingdoms::data::tdf::not_implemented("tdf_load_quickstart");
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
    OA_CHECK(std::strstr(text, "not implemented: tdf_load_quickstart") != nullptr);
}
#endif

} // namespace

int main() {
    check_not_implemented_names();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
