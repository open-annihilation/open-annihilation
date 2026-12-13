// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Campaign files, the iron plague check, and the end of a mission. Four
// routines are named. A call ends the program and names the routine.

#include "oa/kingdoms/data/campaign_runtime.hpp"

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
    "tdf_load_campaign_directory",
    "campaign_free_file_list",
    "tdf_load_campaign_outcome",
    "campaign_has_iron_plague",
};

void check_listed_names() {
    using oa::kingdoms::data::campaign_runtime::progress::not_implemented_count;
    using oa::kingdoms::data::campaign_runtime::progress::not_implemented_routines;
    const auto listed = not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(not_implemented_count == 4);
    OA_CHECK(listed.size() == 4);
    for (std::size_t i = 0; i < listed.size(); ++i) {
        std::fwrite(listed[i].data(), 1, listed[i].size(), stdout);
        std::fputc('\n', stdout);
        OA_CHECK(listed[i] == k_expected[i]);
    }
}

#ifndef _WIN32
void expect_not_implemented(const char* name, void (*call)()) {
    int pipe_ends[2] = {-1, -1};
    OA_CHECK(pipe(pipe_ends) == 0);
    if (pipe_ends[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            close(pipe_ends[0]);
            close(pipe_ends[1]);
            call();
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    if (child < 0) {
        close(pipe_ends[0]);
        OA_CHECK(child > 0);
        return;
    }
    char text[128] = {};
    const ssize_t got = read(pipe_ends[0], text, sizeof text - 1);
    close(pipe_ends[0]);
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    char expected[96];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(got > 0);
    OA_CHECK(std::strcmp(text, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void call_directory() {
    oa::kingdoms::data::campaign_runtime::not_implemented("tdf_load_campaign_directory");
}

void call_free() {
    oa::kingdoms::data::campaign_runtime::progress::campaign_free_file_list();
}

void call_outcome() {
    oa::kingdoms::data::campaign_runtime::not_implemented("tdf_load_campaign_outcome");
}

void call_plague() {
    (void)oa::kingdoms::data::campaign_runtime::progress::campaign_has_iron_plague();
}
#endif

} // namespace

int main() {
    check_listed_names();
#ifndef _WIN32
    expect_not_implemented("tdf_load_campaign_directory", call_directory);
    expect_not_implemented("campaign_free_file_list", call_free);
    expect_not_implemented("tdf_load_campaign_outcome", call_outcome);
    expect_not_implemented("campaign_has_iron_plague", call_plague);
#endif
    return oa::test::check_exit_status();
}
