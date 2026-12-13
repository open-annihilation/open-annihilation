// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Stored experience for a veteran level. Each expected count is a literal.
// Calling the helper ends the program and names what it was given.

#include "oa/kingdoms/sim/health.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::KingdomsUnitDef;
using oa::kingdoms::sim::health::not_implemented_routines;
using oa::kingdoms::sim::health::set_veteran_level;

struct LevelCase {
    const char* name = nullptr;
    int32_t level = 0;
    uint32_t step = 0;
    uint32_t flags = 0;
    uint32_t override_bits = 0;
    int32_t prior = 0;
    int32_t want = 0;
};

void check_names() {
    const auto names = not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.empty());
    OA_CHECK(oa::kingdoms::sim::health::experience_not_implemented.empty());
}

void apply(const LevelCase& item) {
    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    unit.experience = item.prior;
    unit.level_override = std::bit_cast<float>(item.override_bits);
    unit.kill_count = 9;
    definition.experience = item.step;
    definition.special_flags = item.flags;
    set_veteran_level(unit, definition, item.level);
    if (unit.experience != item.want)
        std::printf("%s stored %d\n", item.name, static_cast<int>(unit.experience));
    OA_CHECK(unit.experience == item.want);
    OA_CHECK(std::bit_cast<uint32_t>(unit.level_override) == item.override_bits);
    OA_CHECK(unit.kill_count == 9);
}

void check_levels() {
    constexpr int32_t kept = 7;
    const LevelCase cases[] = {
        {"half of 100", 0, 100, 0, 0, kept, 50},
        {"one and a half times 100", 1, 100, 0, 0, kept, 150},
        {"two and a half times 10", 2, 10, 0, 0, kept, 25},
        {"four and a half times 10", 4, 10, 0, 0, kept, 45},
        {"one and a half", 1, 1, 0, 0, kept, 1},
        {"half of one", 0, 1, 0, 0, kept, 0},
        {"half of three", 0, 3, 0, 0, kept, 1},
        {"zero step", 5, 0, 0, 0, kept, 0},
        {"minus a half times 100", -1, 100, 0, 0, kept, -50},
        {"minus one and a half times 100", -2, 100, 0, 0, kept, -150},
        {"minus two and a half times 100", -3, 100, 0, 0, kept, -250},
        {"minus a half times three", -1, 3, 0, 0, kept, -1},
        {"negative step", 1, 0xffffffffu, 0, 0, kept, -1},
        {"step at the signed boundary", 1, 0x80000000u, 0, 0, kept, 1073741824},
        {"step just below the signed boundary", 9, 0x80000001u, 0, 0, kept, 1073741834},
        {"largest level times two", 2147483647, 2, 0, 0, kept, -1},
        {"largest level times three", 2147483647, 3, 0, 0, kept, 2147483646},
        {"smallest level", -2147483648, 1, 0, 0, kept, -2147483647},
        {"wide product", 8388608, 2147483647u, 0, 0, kept, 1065353216},
        {"no veteran", 3, 100, 0x10u, 0, kept, kept},
        {"every flag but no veteran", 3, 100, 0xffffffefu, 0, kept, 350},
        {"no veteran with high flags", 3, 100, 0xffffff10u, 0, kept, kept},
        {"no veteran and a ghost",
         3,
         100,
         OA_KINGDOMS_SPECIAL_NO_VETERAN | OA_KINGDOMS_SPECIAL_GHOST,
         0,
         kept,
         kept},
        {"ghost only", 3, 100, OA_KINGDOMS_SPECIAL_GHOST, 0, kept, 350},
        {"optimize only", 3, 100, OA_KINGDOMS_SPECIAL_OPTIMIZE, 0, kept, 350},
        {"override one", 3, 100, 0, 0x3f800000u, kept, kept},
        {"override tiny", 3, 100, 0, 0x00000001u, kept, kept},
        {"override negative zero", 3, 100, 0, 0x80000000u, kept, 350},
        {"override positive infinity", 3, 100, 0, 0x7f800000u, kept, kept},
        {"override negative infinity", 3, 100, 0, 0xff800000u, kept, kept},
        {"override not a number", 3, 100, 0, 0x7fc00000u, kept, 350},
        {"override signaling not a number", 3, 100, 0, 0x7f800001u, kept, 350},
        {"no veteran and an override",
         5,
         40,
         OA_KINGDOMS_SPECIAL_NO_VETERAN,
         0x3f800000u,
         kept,
         kept},
    };
    std::printf("levels %zu\n", sizeof cases / sizeof cases[0]);
    for (const LevelCase& item : cases)
        apply(item);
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
    check_levels();
#ifndef _WIN32
    expect_named_end();
#endif
    return oa::test::check_exit_status();
}
