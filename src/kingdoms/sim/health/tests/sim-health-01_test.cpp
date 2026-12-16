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
#include <limits>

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

// Reference cases, generated: set vymhtgghqz, 20 cases. Do not edit by hand.
enum VeteranBuffer : int8_t { veteran_unit, veteran_definition };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct VeteranRef {
    int8_t buffer{};
    int64_t offset{};
};

struct VeteranCase {
    const char* name{};
    VeteranRef owner{};
    VeteranRef unit_type{};
    int32_t unit_experience{};
    uint32_t unit_override_bits{};
    uint32_t definition_step{};
    uint32_t definition_flags{};
    int32_t limit{};
    int32_t result{};
    bool limit_written{};
    int32_t limit_after{};
};

inline constexpr VeteranCase veteran_cases[] = {
    {"initial cap", {veteran_unit, 0}, {veteran_definition, 0}, 777, 0u, 10u, 0u, 10, 10, false, 0},
    {"under cap", {veteran_unit, 0}, {veteran_definition, 0}, 37, 0u, 10u, 0u, 10, 3, false, 0},
    {"exact", {veteran_unit, 0}, {veteran_definition, 0}, 100, 0u, 10u, 0u, 10, 10, false, 0},
    {"zero", {veteran_unit, 0}, {veteran_definition, 0}, 0, 0u, 8u, 0u, 10, 0, false, 0},
    {"below zero", {veteran_unit, 0}, {veteran_definition, 0}, -27, 0u, 8u, 0u, 10, -3, false, 0},
    {"negative divisor",
     {veteran_unit, 0},
     {veteran_definition, 0},
     32,
     0u,
     4294967290u,
     0u,
     10,
     -5,
     false,
     0},
    {"negative limit",
     {veteran_unit, 0},
     {veteran_definition, 0},
     66,
     0u,
     10u,
     0u,
     -9,
     -9,
     false,
     0},
    {"no veteran", {veteran_unit, 0}, {veteran_definition, 0}, 123, 0u, 0u, 16u, 10, 0, false, 0},
    {"ignored override",
     {veteran_unit, 0},
     {veteran_definition, 0},
     1,
     1065353216u,
     0u,
     16u,
     17,
     0,
     false,
     0},
    {"other bit", {veteran_unit, 0}, {veteran_definition, 0}, 44, 0u, 12u, 32u, 10, 3, false, 0},
    {"negative zero",
     {veteran_unit, 0},
     {veteran_definition, 0},
     49,
     2147483648u,
     10u,
     0u,
     10,
     4,
     false,
     0},
    {"override",
     {veteran_unit, 0},
     {veteran_definition, 0},
     1,
     1069547520u,
     0u,
     0u,
     7,
     7,
     false,
     0},
    {"negative override",
     {veteran_unit, 0},
     {veteran_definition, 0},
     0,
     3212836864u,
     0u,
     0u,
     -9,
     -9,
     false,
     0},
    {"infinite",
     {veteran_unit, 0},
     {veteran_definition, 0},
     0,
     2139095040u,
     0u,
     0u,
     13,
     13,
     false,
     0},
    {"negative infinity",
     {veteran_unit, 0},
     {veteran_definition, 0},
     0,
     4286578688u,
     0u,
     0u,
     3,
     3,
     false,
     0},
    {"tiny", {veteran_unit, 0}, {veteran_definition, 0}, 0, 1u, 0u, 0u, 6, 6, false, 0},
    {"quiet NaN",
     {veteran_unit, 0},
     {veteran_definition, 0},
     83,
     2143289617u,
     20u,
     0u,
     10,
     4,
     false,
     0},
    {"signalling NaN",
     {veteran_unit, 0},
     {veteran_definition, 0},
     17,
     2139095041u,
     7u,
     0u,
     10,
     2,
     false,
     0},
    {"minimum signed step",
     {veteran_unit, 0},
     {veteran_definition, 0},
     (-2147483647 - 1),
     0u,
     2147483648u,
     0u,
     10,
     1,
     false,
     0},
    {"minimum signed experience",
     {veteran_unit, 0},
     {veteran_definition, 0},
     (-2147483647 - 1),
     0u,
     1u,
     0u,
     10,
     (-2147483647 - 1),
     false,
     0},
};
// End of reference cases vymhtgghqz.

/// Checks level reads without changing the unit's stored experience.
void check_experience() {
    using oa::kingdoms::sim::health::veteran_level;
    for (const auto& row : veteran_cases) {
        KingdomsUnit unit{};
        unit.experience = row.unit_experience;
        unit.level_override = std::bit_cast<float>(row.unit_override_bits);
        KingdomsUnitDef definition{};
        definition.experience = row.definition_step;
        definition.special_flags = row.definition_flags;
        OA_CHECK(veteran_level(unit, definition, row.limit) == row.result);
        if (row.limit == 10)
            OA_CHECK(veteran_level(unit, definition) == row.result);
    }
}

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
template <class Action>
void expect_named_end(const char* message, Action action) {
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
        action();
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
    OA_CHECK(std::strcmp(buffer, message) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

} // namespace

int main() {
    check_names();
    check_experience();
    check_levels();
#ifndef _WIN32
    expect_named_end("not implemented: pending\n", [] {
        oa::kingdoms::sim::health::not_implemented("pending");
    });
    for (const uint32_t step : {0u, 0xffffffffu}) {
        expect_named_end("invalid veteran experience step\n", [step] {
            KingdomsUnit unit{};
            unit.experience = std::numeric_limits<int32_t>::min();
            KingdomsUnitDef definition{};
            definition.experience = step;
            (void)oa::kingdoms::sim::health::veteran_level(unit, definition);
        });
    }
#endif
    return oa::test::check_exit_status();
}
