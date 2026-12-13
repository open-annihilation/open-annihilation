// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The module declares no routine. The parameter is the half level added
// before a veteran level is multiplied by the definition's experience.
// Calling the helper ends the program and names what it was given.

#include "oa/kingdoms/sim/health.hpp"

#include "oa/kingdoms/core/unit.hpp"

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
    using oa::kingdoms::sim::health::experience_not_implemented;
    using oa::kingdoms::sim::health::not_implemented_routines;
    const auto names = not_implemented_routines();
    const auto registered = experience_not_implemented;
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(registered.empty());
    OA_CHECK(names.size() == registered.size());
}

void check_parameters() {
    using oa::kingdoms::KingdomsUnit;
    using oa::kingdoms::KingdomsUnitDef;
    using oa::kingdoms::sim::health::level_half;
    std::printf(
        "parameters level_half=%.1f no_veteran=%u\n", level_half, OA_KINGDOMS_SPECIAL_NO_VETERAN
    );
    std::printf(
        "records unit.experience unit.level_override unit.def definition.experience "
        "definition.special_flags\n"
    );
    OA_CHECK(level_half == 0.5);
    OA_CHECK(OA_KINGDOMS_SPECIAL_NO_VETERAN == 0x10u);
    OA_CHECK((std::is_same_v<decltype(KingdomsUnit::experience), int32_t>));
    OA_CHECK((std::is_same_v<decltype(KingdomsUnit::level_override), float>));
    OA_CHECK((std::is_same_v<decltype(KingdomsUnit::def), oa::kingdoms::oa_ref32>));
    OA_CHECK((std::is_same_v<decltype(KingdomsUnitDef::experience), uint32_t>));
    OA_CHECK((std::is_same_v<decltype(KingdomsUnitDef::special_flags), uint32_t>));
    OA_CHECK((offsetof(KingdomsUnit, experience) == 0xf0));
    OA_CHECK((offsetof(KingdomsUnit, level_override) == 0xf4));
    OA_CHECK((offsetof(KingdomsUnit, def) == 0xb4));
    OA_CHECK((offsetof(KingdomsUnitDef, experience) == 0x1c2));
    OA_CHECK((offsetof(KingdomsUnitDef, special_flags) == 0x268));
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
        oa::kingdoms::sim::health::not_implemented("pending");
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
