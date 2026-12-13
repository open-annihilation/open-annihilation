// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every named battle-effect routine is registered, and a call ends the program.

#include "oa/kingdoms/present/effects.hpp"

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

void check_registered_names() {
    namespace effects = oa::kingdoms::present::effects;
    std::size_t total = 0;
    OA_CHECK(effects::not_implemented_render_effects_03().size() == 3);
    OA_CHECK(effects::not_implemented_render_effects_04().size() == 21);
    OA_CHECK(effects::not_implemented_render_effects_05().size() == 19);
    OA_CHECK(effects::not_implemented_render_effects_06().size() == 21);
    OA_CHECK(effects::not_implemented_render_effects_07().size() == 10);
    OA_CHECK(effects::not_implemented_render_effects_08().size() == 0);
    OA_CHECK(effects::not_implemented_render_effects_09().size() == 0);
    OA_CHECK(effects::not_implemented_render_effects_10().size() == 4);
    const std::span<const std::string_view> units[] = {
        effects::not_implemented_render_effects_03(),
        effects::not_implemented_render_effects_04(),
        effects::not_implemented_render_effects_05(),
        effects::not_implemented_render_effects_06(),
        effects::not_implemented_render_effects_07(),
        effects::not_implemented_render_effects_08(),
        effects::not_implemented_render_effects_09(),
        effects::not_implemented_render_effects_10(),
    };
    for (const auto unit : units) {
        for (const std::string_view name : unit) {
            std::fwrite(name.data(), 1, name.size(), stdout);
            std::fputc('\n', stdout);
            total += 1;
        }
    }
    std::printf("not implemented %zu\n", total);
    OA_CHECK(total == 78);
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
            oa::kingdoms::present::effects::not_implemented("render_step_particle_life");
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
    OA_CHECK(std::strstr(text, "not implemented: render_step_particle_life") != nullptr);
}
#endif

} // namespace

int main() {
    check_registered_names();
#ifndef _WIN32
    check_named_call_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
