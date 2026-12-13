// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The saved-game bank declares no routine. The description it hands the
// shared bank is the Kingdoms saved-game text, and the shared bank's own
// version, magic and command-line save values stay the ones Kingdoms uses.

#include "oa/kingdoms/data/persist.hpp"

#include "oa/data/persist/hapibank.hpp"
#include "oa/data/persist/save_sections.hpp"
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

void check_not_implemented_set() {
    const auto listed = oa::kingdoms::data::persist::not_implemented_routines();
    std::printf("not implemented %zu\n", listed.size());
    OA_CHECK(listed.empty());
}

void check_parameters() {
    using oa::kingdoms::data::persist::savegame_description;
    namespace shared = oa::data::persist;
    OA_CHECK(std::strcmp(savegame_description, "Kingdoms Saved Game v1") == 0);
    OA_CHECK(std::strcmp(shared::savegame_description, "Total Annihilation 3.0") == 0);
    OA_CHECK(std::strcmp(savegame_description, shared::savegame_description) != 0);
    OA_CHECK(std::strcmp(shared::command_line_description, "Generic Game Description") == 0);
    OA_CHECK(shared::command_line_game_id == 0x29a);
    OA_CHECK(shared::bank_format_version == 1);
    OA_CHECK(std::memcmp(shared::bank_magic, "HAPIBANK", 8) == 0);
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
            oa::kingdoms::data::persist::not_implemented("layout");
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
    check_not_implemented_set();
    check_parameters();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
