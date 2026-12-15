// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// This unit declares no routine. Kingdoms registers 77 status labels in four
// blocks of 1, 25, 27 and 24.

#include "oa/kingdoms/ui/console.hpp"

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

void check_not_implemented_names() {
    const auto names = oa::kingdoms::ui::console::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    for (const std::string_view name : names) {
        std::fwrite(name.data(), 1, name.size(), stdout);
        std::fputc('\n', stdout);
    }
    OA_CHECK(names.size() == 1 && names.front() == "core_register_startup_hooks");
}

void check_label_counts() {
    using namespace oa::kingdoms::ui::console;
    OA_CHECK(ready_label_count == 1);
    OA_CHECK(ground_label_count == 25);
    OA_CHECK(air_label_count == 27);
    OA_CHECK(order_label_count == 24);
    OA_CHECK(ready_label_count + ground_label_count + air_label_count + order_label_count == 77);
}

// A new dialog has no edit line, and the line is a four-byte reference just past the
// editing byte, as the program lays it out on every host.
void check_dialog_starts_without_edit_line() {
    using oa::kingdoms::ui::console::ConsoleDialog;
    const ConsoleDialog dialog{};
    OA_CHECK(dialog.edit == 0);
    OA_CHECK(dialog.editing == 0);
    OA_CHECK(sizeof dialog.edit == 4);
    OA_CHECK(sizeof(ConsoleDialog) == 0xba);
}

#ifndef _WIN32
// No routine is declared. The call proves the printer ends the program and
// writes the name it was given.
void check_not_implemented_ends_the_program() {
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
            oa::kingdoms::ui::console::not_implemented("pending");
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
    OA_CHECK(std::strstr(text, "not implemented: pending") != nullptr);
}
#endif

} // namespace

int main() {
    check_not_implemented_names();
    check_label_counts();
    check_dialog_starts_without_edit_line();
#ifndef _WIN32
    check_not_implemented_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
