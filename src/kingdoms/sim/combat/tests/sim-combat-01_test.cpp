// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Deaths, hits, the monarch sweep, shot creation and unit-table cleanup.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/health/experience.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <vector>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

constexpr std::string_view k_expected[] = {
    "weapon_damage",
};

void check_names() {
    const auto names = oa::kingdoms::sim::combat::not_implemented_routines();
    std::printf("not implemented %zu\n", names.size());
    OA_CHECK(names.size() == sizeof k_expected / sizeof k_expected[0]);
    for (std::size_t i = 0; i < names.size() && i < sizeof k_expected / sizeof k_expected[0]; ++i) {
        std::printf("%.*s\n", static_cast<int>(names[i].size()), names[i].data());
        OA_CHECK(names[i] == k_expected[i]);
    }
}

void check_hit_values() {
    using namespace oa::kingdoms::sim::combat;
    std::printf(
        "hit type=%u healing=%u kept=%u\n", hit_record_type, hit_healing_kind, hit_kept_kind
    );
    OA_CHECK(hit_record_type == 8);
    OA_CHECK(hit_healing_kind == 12);
    OA_CHECK(hit_kept_kind == 13);
}

#ifndef _WIN32
template <class Operation>
void expect_named_end(std::string_view name, Operation run) {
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
        run();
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
    char expected[80];
    std::snprintf(
        expected,
        sizeof expected,
        "not implemented: %.*s\n",
        static_cast<int>(name.size()),
        name.data()
    );
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

// clang-format off
// Reference cases, generated: set pqrszqqzhs, 3 cases. Do not edit by hand.
struct CleanupCase {
    uint32_t flag{};
    bool flag_written{};
    uint32_t flag_after{};
};
inline constexpr CleanupCase cleanup_cases[] = {
    {0u, true, 1u},
    {1u, false, 0},
    {4294967295u, true, 1u},
};
// End of reference cases pqrszqqzhs.

// Reference cases, generated: set mhqsmsqmkk, 36 cases. Do not edit by hand.
enum DeathBuffer : int8_t { death_unit, death_defn, death_owner, death_other, death_second, death_root, death_settings, death_game, death_mission, death_tail, death_third };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DeathRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DeathCase {
    const char* name{};
    DeathRef subject{};
    int32_t reason{};
    DeathRef unit_chain{};
    DeathRef unit_killer{};
    uint8_t unit_player{};
    /// Bit pattern.
    uint32_t unit_build{};
    int16_t unit_health{};
    uint8_t unit_previous{};
    uint32_t unit_flags{};
    uint32_t defn_maximum{};
    uint32_t defn_caps{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    DeathRef other_next{};
    uint32_t other_flags{};
    uint32_t second_caps{};
    int32_t settings_rule{};
    int32_t mission_kind{};
    uint32_t third_caps{};
    DeathRef world{};
    DeathRef match{};
    /// Index into death_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DeathCase death_cases[] = {
    {"case 0", {death_unit, 0}, 0, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 0, 3},
    {"case 1", {death_unit, 0}, 5, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 3, 3},
    {"case 2", {death_unit, 0}, 6, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 6, 3},
    {"case 3", {death_unit, 0}, 7, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 9, 3},
    {"case 4", {death_unit, 0}, 8, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 12, 3},
    {"case 5", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 15, 3},
    {"case 6", {death_unit, 0}, 10, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 18, 3},
    {"case 7", {death_unit, 0}, 11, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 21, 3},
    {"case 8", {death_unit, 0}, 14, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 24, 3},
    {"case 9", {death_unit, 0}, 15, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 27, 3},
    {"case 10", {death_unit, 0}, 4, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 30, 4},
    {"case 11", {death_unit, 0}, 3, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 0u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 34, 0},
    {"case 12", {death_unit, 0}, 2, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, 1, 21u, 16777216u, 100u, 0u, 1u, 54321u, 2u, {-1, 0}, 2u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 34, 3},
    {"case 13", {death_unit, 0}, 2, {-1, 0}, {-1, 0}, 1u, 0x00000000u, 0, 0u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 0u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 37, 4},
    {"case 14", {death_unit, 0}, 1, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, (-32767 - 1), 21u, 16777216u, 100u, 0u, 1u, 54321u, 3u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 41, 3},
    {"script changes values", {death_unit, 0}, 4, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 44, 4},
    {"case 16", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0x3e800000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 48, 3},
    {"case 17", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0x80000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 51, 3},
    {"case 18", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0x7fc00000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 54, 3},
    {"case 19", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0xbf800000u, -55, 21u, 16777216u, 100u, 0u, 0u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 57, 2},
    {"case 20", {death_unit, 0}, 4, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 59, 5},
    {"case 21", {death_unit, 0}, 5, {death_other, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 262144u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 64, 4},
    {"case 22", {death_unit, 0}, 5, {death_other, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 4u, 262144u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 68, 3},
    {"case 23", {death_unit, 0}, 5, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 1, 0u, {death_game, 0}, {death_root, 0}, 71, 3},
    {"case 24", {death_unit, 0}, 5, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 2, 0, 0u, {death_game, 0}, {death_root, 0}, 74, 3},
    {"case 25", {death_unit, 0}, 5, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 3u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 77, 2},
    {"case 26", {death_unit, 0}, 5, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 0u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 79, 2},
    {"case 27", {death_unit, 0}, 265, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -15, 9u, 16777216u, 25u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 81, 4},
    {"case 28", {death_unit, 0}, 12, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -285, 80u, 16777216u, 4294967295u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 85, 4},
    {"case 29", {death_unit, 0}, 1, {death_other, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {death_tail, 0}, 16777216u, 1u, 1, 0, 262144u, {death_game, 0}, {death_root, 0}, 89, 5},
    {"case 30", {death_unit, 0}, 4, {death_other, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 1u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 94, 4},
    {"case 31", {death_unit, 0}, 9, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 0u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 98, 2},
    {"script changes values", {death_unit, 0}, 4, {-1, 0}, {death_other, 0}, 1u, 0x3f800000u, -55, 21u, 16777216u, 100u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 100, 4},
    {"case 33", {death_unit, 0}, 1, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 0, 0, 0u, {death_game, 0}, {death_root, 0}, 104, 4},
    {"case 34", {death_unit, 0}, 2, {-1, 0}, {death_other, 0}, 1u, 0x00000000u, -1, 0u, 16777216u, 200u, 0u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 108, 4},
    {"case 35", {death_unit, 0}, 4, {-1, 0}, {death_other, 0}, 10u, 0x00000000u, -55, 21u, 16777216u, 100u, 262144u, 1u, 54321u, 1u, {-1, 0}, 16777216u, 0u, 1, 0, 0u, {death_game, 0}, {death_root, 0}, 112, 5},
};
enum DeathCalled : uint8_t { death_calls_query, death_calls_credit, death_calls_send, death_calls_apply, death_calls_sweep };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DeathCall {
    DeathCalled called{};
    uint8_t argument_count{};
    DeathRef arguments[6]{};
    DeathRef result{};
};
inline constexpr DeathCall death_calls[] = {
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_sweep, 1, {{death_root, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_sweep, 1, {{death_root, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_sweep, 1, {{death_root, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_query, 6, {{-1, 77}, {-3, 0}, {-2, 0}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {death_calls_credit, 1, {{-1, 2}}, {-1, 12345}},
    {death_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 11}}, {-1, 0}},
    {death_calls_apply, 2, {{-2, 0}, {-1, 1}}, {-1, 0}},
    {death_calls_sweep, 1, {{death_root, 10}}, {-1, 0}},
};
// End of reference cases mhqsmsqmkk.

// Reference cases, generated: set yktptqwtpw, 11 cases. Do not edit by hand.
enum SweepBuffer : int8_t { sweep_game, sweep_units, sweep_owner };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SweepRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SweepCase {
    uint32_t index{};
    SweepRef game_first{};
    SweepRef game_last{};
    uint16_t game_count{};
    uint32_t units_state1{};
    uint32_t units_state2{};
    uint32_t units_state3{};
    uint16_t units_slot2{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    SweepRef world{};
    /// Index into sweep_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into sweep_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SweepCase sweep_cases[] = {
    {43777u, {sweep_units, 312}, {sweep_units, 936}, 3u, 0u, 285212672u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 0, 1, 0, 2},
    {43777u, {sweep_units, 312}, {sweep_units, 936}, 3u, 16777216u, 0u, 285212672u, 2u, 1u, 0u, 2u, {sweep_game, 0}, 1, 1, 2, 2},
    {43777u, {sweep_units, 312}, {sweep_units, 936}, 3u, 16777216u, 285212672u, 16777216u, 2u, 1u, 0u, 3u, {sweep_game, 0}, 2, 2, 4, 5},
    {43777u, {sweep_units, 312}, {sweep_units, 936}, 3u, 0u, 0u, 16777216u, 2u, 0u, 0u, 1u, {sweep_game, 0}, 4, 1, 9, 2},
    {43777u, {sweep_units, 312}, {sweep_units, 936}, 0u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 5, 0, 11, 0},
    {43777u, {-1, 0}, {sweep_units, 936}, 3u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 5, 0, 11, 0},
    {43777u, {sweep_units, 936}, {sweep_units, 624}, 3u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 5, 0, 11, 0},
    {43777u, {sweep_units, 624}, {sweep_units, 624}, 3u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 5, 1, 11, 1},
    {43777u, {sweep_units, 624}, {sweep_units, 624}, 1u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 6, 1, 12, 1},
    {256u, {-1, 0}, {-1, 0}, 0u, 16777216u, 16777216u, 16777216u, 2u, 1u, 0u, 1u, {sweep_game, 0}, 7, 0, 13, 0},
    {43777u, {sweep_units, 624}, {sweep_units, 624}, 1u, 16777216u, 16777216u, 16777216u, 0u, 1u, 0u, 1u, {sweep_game, 0}, 7, 0, 13, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SweepChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SweepChange sweep_changes[] = {
    {sweep_units, 1243, 0x00},
    {sweep_units, 619, 0x00},
    {sweep_units, 619, 0x00},
    {sweep_units, 1243, 0x00},
    {sweep_units, 1243, 0x00},
    {sweep_units, 931, 0x00},
    {sweep_units, 931, 0x00},
};
enum SweepCalled : uint8_t { sweep_calls_explode, sweep_calls_death, sweep_calls_remove };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SweepCall {
    SweepCalled called{};
    uint8_t argument_count{};
    SweepRef arguments[2]{};
    SweepRef result{};
};
inline constexpr SweepCall sweep_calls[] = {
    {sweep_calls_remove, 1, {{sweep_units, 624}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 936}, {-1, 10}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 312}, {-1, 10}}, {-1, 0}},
    {sweep_calls_remove, 1, {{sweep_units, 936}}, {-1, 0}},
    {sweep_calls_explode, 2, {{sweep_units, 312}, {-1, 1}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 312}, {-1, 10}}, {-1, 0}},
    {sweep_calls_remove, 1, {{sweep_units, 624}}, {-1, 0}},
    {sweep_calls_explode, 2, {{sweep_units, 936}, {-1, 1}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 936}, {-1, 10}}, {-1, 0}},
    {sweep_calls_explode, 2, {{sweep_units, 936}, {-1, 1}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 936}, {-1, 10}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 624}, {-1, 10}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 624}, {-1, 10}}, {-1, 0}},
    {sweep_calls_death, 2, {{sweep_units, 624}, {-1, 10}}, {-1, 0}},
    {sweep_calls_remove, 1, {{sweep_units, 624}}, {-1, 0}},
};
// End of reference cases yktptqwtpw.

// Reference cases, generated: set pvhrvsgkxy, 23 cases. Do not edit by hand.
enum HitBuffer : int8_t { hit_victim, hit_defn, hit_owner, hit_source, hit_sender };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HitCase {
    HitRef attacker{};
    HitRef target{};
    int32_t amount{};
    uint32_t kind{};
    uint32_t angle{};
    uint32_t victim_flags{};
    uint8_t victim_activity{};
    HitRef victim_definition{};
    int32_t defn_scale{};
    uint32_t owner_present{};
    uint32_t owner_route{};
    uint8_t owner_status{};
    uint32_t source_flags{};
    uint32_t sender_present{};
    uint32_t sender_route{};
    uint8_t sender_status{};
    /// Index into hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HitCase hit_cases[] = {
    {{hit_source, 0}, {hit_victim, 0}, 51, 1u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 0, 2},
    {{hit_source, 0}, {hit_victim, 0}, -53, 2u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 2, 2},
    {{hit_source, 0}, {hit_victim, 0}, 29999, 2u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 4, 2},
    {{hit_source, 0}, {hit_victim, 0}, 30000, 2u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 6, 2},
    {{hit_source, 0}, {hit_victim, 0}, 30001, 2u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 8, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 12u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 10, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 13u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 12, 1},
    {{hit_source, 0}, {hit_victim, 0}, 51, 268u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 13, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 269u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 15, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 1u, 305419896u, 0u, 2u, {-1, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 17, 0},
    {{hit_source, 0}, {hit_victim, 0}, 51, 2u, 305419896u, 16781312u, 2u, {-1, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 17, 0},
    {{-1, 0}, {hit_victim, 0}, 51, 1u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 0u, 0u, 247u, 0u, 17, 3},
    {{hit_source, 0}, {hit_victim, 0}, 51, 1u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 0u, 0u, 247u, 0u, 20, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 4u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 2u, 16777216u, 0u, 247u, 0u, 22, 1},
    {{hit_source, 0}, {hit_victim, 0}, 51, 4u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 0u, 41u, 3u, 16777216u, 0u, 247u, 0u, 23, 1},
    {{hit_source, 0}, {hit_victim, 0}, 51, 4u, 305419896u, 16777216u, 1u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 24, 2},
    {{hit_source, 0}, {hit_victim, 0}, (-2147483647 - 1), 4u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 65537, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 26, 2},
    {{hit_source, 0}, {hit_victim, 0}, 100, 4u, 305419896u, 16777216u, 2u, {hit_defn, 0}, -65536, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 28, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 3u, 305419896u, 16777217u, 4u, {hit_defn, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 30, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 4u, 305419896u, 16777216u, 3u, {hit_defn, 0}, 0, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 32, 2},
    {{hit_source, 0}, {hit_victim, 0}, 51, 3u, 305419896u, 16777216u, 2u, {hit_defn, 0}, 98304, 1u, 41u, 4u, 16777216u, 0u, 247u, 0u, 34, 1},
    {{hit_source, 0}, {hit_victim, 0}, 51, 1u, 305419896u, 16777216u, 0u, {-1, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 35, 2},
    {{hit_source, 0}, {hit_victim, 0}, 30000, 1u, 305419896u, 16777216u, 2u, {-1, 0}, 98304, 1u, 41u, 3u, 16777216u, 0u, 247u, 0u, 37, 2},
};
enum HitCalled : uint8_t { hit_calls_apply, hit_calls_fallback, hit_calls_send };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HitCall {
    HitCalled called{};
    uint8_t argument_count{};
    HitRef arguments[3]{};
    HitRef result{};
};
inline constexpr HitCall hit_calls[] = {
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_fallback, 0, {}, {-1, 379}},
    {hit_calls_send, 3, {{-1, 379}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
    {hit_calls_apply, 1, {{-2, 0}}, {-1, 0}},
    {hit_calls_send, 3, {{-1, 247}, {-2, 0}, {-1, 9}}, {-1, 0}},
};
// End of reference cases pvhrvsgkxy.

// Reference cases, generated: set psthzmvhgq, 6 cases. Do not edit by hand.
enum HealingBuffer : int8_t { healing_units, healing_game, healing_defn, healing_seat };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HealingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HealingCase {
    HealingRef source{};
    HealingRef target{};
    int32_t amount{};
    uint32_t kind{};
    uint32_t angle{};
    uint16_t units_slot{};
    int16_t units_health{};
    int32_t defn_scale{};
    uint32_t defn_maximum{};
    HealingRef world{};
    /// Index into healing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HealingCase healing_cases[] = {
    {{-1, 0}, {healing_units, 312}, 51, 12u, 0u, 1u, 11, 98304, 100u, {healing_game, 0}, 0, 1},
    {{-1, 0}, {healing_units, 312}, 51, 12u, 0u, 1u, 65, 98304, 100u, {healing_game, 0}, 1, 1},
    {{-1, 0}, {healing_units, 312}, 51, 268u, 0u, 1u, 11, 98304, 100u, {healing_game, 0}, 2, 1},
    {{-1, 0}, {healing_units, 312}, -1, 12u, 0u, 1u, 20, 98304, 100u, {healing_game, 0}, 3, 1},
    {{-1, 0}, {healing_units, 312}, 51, 12u, 0u, 0u, 11, 98304, 100u, {healing_game, 0}, 4, 0},
    {{-1, 0}, {healing_units, 312}, 51, 12u, 0u, 2u, 11, 98304, 100u, {healing_game, 0}, 4, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HealingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HealingChange healing_changes[] = {
    {healing_units, 580, 0x3e},
    {healing_units, 580, 0x64},
    {healing_units, 580, 0x57},
    {healing_units, 580, 0x64},
};
// End of reference cases psthzmvhgq.

// Reference cases, generated: set wnshwkhnpz, 9 cases. Do not edit by hand.
enum LaunchBuffer : int8_t { launch_behavior, launch_methods, launch_game, launch_unit, launch_slot, launch_shot, launch_victim, launch_seat, launch_weapon, launch_defn };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LaunchRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LaunchCase {
    const char* name{};
    LaunchRef object{};
    LaunchRef shooter{};
    LaunchRef barrel{};
    uint32_t game_tick{};
    uint8_t game_enable{};
    uint16_t unit_heading{};
    /// Bit pattern.
    uint32_t unit_mana{};
    /// Bit pattern.
    uint32_t unit_level{};
    uint32_t unit_flags{};
    int32_t slot_x{};
    int32_t slot_y{};
    int32_t slot_z{};
    uint16_t slot_a{};
    uint16_t slot_b{};
    uint16_t slot_flags{};
    uint32_t shot_flags{};
    uint32_t victim_flags{};
    uint32_t seat_route{};
    uint16_t weapon_burst{};
    uint16_t weapon_rock{};
    /// Bit pattern.
    uint32_t weapon_cost{};
    LaunchRef world{};
    int32_t used{};
    LaunchRef pool{};
    bool used_written{};
    int32_t used_after{};
    /// Index into launch_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into launch_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr LaunchCase launch_cases[] = {
    {"case 0", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 12886u, 61439u, 61426u, 3735928559u, 16777216u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 0, 30, 0, 5},
    {"case 1", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 12886u, 61439u, 61426u, 3735928559u, 16777216u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 300, {launch_shot, 0}, false, 0, 30, 0, 5, 0},
    {"case 2", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 12886u, 61439u, 61426u, 3735928559u, 16777216u, 54321u, 13u, 0u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 30, 30, 5, 3},
    {"case 3", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 2u, 28672u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 28672u, 61439u, 61426u, 3735928559u, 16777216u, 54321u, 13u, 65535u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 60, 30, 8, 3},
    {"case 4", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 0u, -1234567, 224466, 2130684586, 12886u, 61439u, 509u, 3735928559u, 0u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 90, 27, 11, 5},
    {"placement changes aim", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 12886u, 61439u, 61440u, 3735928559u, 16777216u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 117, 31, 16, 5},
    {"case 6", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 16400u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 16u, 61439u, 61426u, 3735928559u, 16777216u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 148, 30, 21, 5},
    {"case 7", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 56704u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 33536u, 61439u, 32769u, 3735928559u, 0u, 54321u, 13u, 511u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 178, 26, 26, 5},
    {"case 8", {launch_behavior, 0}, {launch_unit, 0}, {launch_slot, 0}, 591751049u, 1u, 0u, 0x42480000u, 0x40000000u, 16777216u, -1234567, 224466, 2130684586, 32896u, 61439u, 65535u, 3735928559u, 16777216u, 54321u, 13u, 1000u, 0x40e80000u, {launch_game, 0}, 0, {launch_shot, 0}, true, 1, 204, 30, 31, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LaunchChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LaunchChange launch_changes[] = {
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x02},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe9},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x02},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe9},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x02},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe9},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x0d},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe5},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x01},
    {launch_slot, 27, 0x1f},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x34},
    {launch_shot, 41, 0x12},
    {launch_shot, 42, 0x76},
    {launch_shot, 43, 0x98},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe1},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x02},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe9},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xe5},
    {launch_unit, 217, 0x80},
    {launch_unit, 218, 0x39},
    {launch_slot, 26, 0x0f},
    {launch_shot, 1, 0xba},
    {launch_shot, 2, 0x01},
    {launch_shot, 3, 0x38},
    {launch_shot, 40, 0x79},
    {launch_shot, 41, 0x29},
    {launch_shot, 42, 0xed},
    {launch_shot, 43, 0xff},
    {launch_shot, 44, 0xd2},
    {launch_shot, 45, 0x6c},
    {launch_shot, 46, 0x03},
    {launch_shot, 48, 0xaa},
    {launch_shot, 49, 0xaa},
    {launch_shot, 50, 0xff},
    {launch_shot, 51, 0x7e},
    {launch_shot, 100, 0x89},
    {launch_shot, 101, 0x67},
    {launch_shot, 102, 0x45},
    {launch_shot, 103, 0x23},
    {launch_shot, 121, 0xb6},
    {launch_shot, 122, 0x01},
    {launch_shot, 123, 0x38},
    {launch_shot, 125, 0xb2},
    {launch_shot, 126, 0x01},
    {launch_shot, 127, 0x38},
    {launch_shot, 142, 0x0d},
    {launch_shot, 146, 0x02},
    {launch_shot, 216, 0xed},
};
enum LaunchCalled : uint8_t { launch_calls_spawn, launch_calls_keep, launch_calls_target, launch_calls_send, launch_calls_rock };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LaunchCall {
    LaunchCalled called{};
    uint8_t argument_count{};
    LaunchRef arguments[9]{};
    LaunchRef result{};
};
inline constexpr LaunchCall launch_calls[] = {
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 2}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 0}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 246}, {-1, 4294966848}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 2}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 1}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 2}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 4294901761}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 1}}, {-1, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 256}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 246}, {-1, 4294966848}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 0}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 0}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 246}, {-1, 4294966848}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 2}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 0}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 0}, {-1, 511}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 1}}, {-1, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 0}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 309}, {-1, 407}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {launch_calls_target, 2, {{launch_unit, 0}, {-1, 3}}, {launch_victim, 0}},
    {launch_calls_spawn, 4, {{launch_behavior, 0}, {launch_shot, 0}, {launch_unit, 0}, {launch_slot, 0}}, {-1, 0}},
    {launch_calls_keep, 1, {{launch_behavior, 0}}, {-1, 0}},
    {launch_calls_send, 3, {{-1, 54321}, {-2, 0}, {-1, 14}}, {-1, 0}},
    {launch_calls_rock, 9, {{-1, 77}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 2}, {-1, 1000}, {-1, 12}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases wnshwkhnpz.

// Contents of the record arguments, in the same order as the cases above.
constexpr uint8_t death_bytes[][11] = {
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x60},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x70},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x80},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xa0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xb0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xe0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0xf0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x00, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x01, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x64, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x2a, 0x2d},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x00, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x50},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x22, 0x90},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x28, 0xc0},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x00, 0x91},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x2a, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x10},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x01, 0x20},
    {0x09, 0x01, 0x00, 0x39, 0x30, 0x00, 0x00, 0x02, 0x00, 0x26, 0x40},
};
constexpr int32_t query_inputs[][3] = {
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {},
    {38, 0, 4},
    {},
    {},
    {1, 0, 2},
    {100, 0, 1},
    {38, 0, 4},
    {},
    {},
    {},
    {},
    {38, 0, 4},
    {},
    {},
    {},
    {},
    {},
    {},
    {34, 0, 265},
    {40, 0, 12},
    {38, 0, 1},
    {38, 0, 4},
    {},
    {38, 0, 4},
    {38, 0, 1},
    {1, 0, 2},
    {38, 0, 4},
};
constexpr uint8_t hit_bytes[][9] = {
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0xb0, 0xff, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0xc6, 0xaf, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x30, 0x75, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x31, 0x75, 0x56, 0x02},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x0c},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0d},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0c},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x0d},
    {},
    {},
    {0x08, 0x01, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x00, 0x00, 0x4c, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x00, 0x80, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x9c, 0xff, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x03},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x56, 0x04},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x4c, 0x00, 0x56, 0x03},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x33, 0x00, 0x56, 0x01},
    {0x08, 0x01, 0x00, 0x02, 0x00, 0x30, 0x75, 0x56, 0x01},
};
constexpr uint8_t launch_bytes[][14] = {
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x01, 0x00, 0x02, 0x00, 0x02},
    {},
    {},
    {},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x00, 0x00, 0x00, 0x00, 0x01},
    {0x0b, 0x76, 0x98, 0x03, 0x00, 0xff, 0x7e, 0x32, 0xef, 0x01, 0x00, 0x02, 0x00, 0x01},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x00, 0xef, 0x01, 0x00, 0x02, 0x00, 0x02},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x83, 0xef, 0x01, 0x00, 0x00, 0x00, 0x01},
    {0x0b, 0xed, 0xff, 0x03, 0x00, 0xff, 0x7e, 0x80, 0xef, 0x01, 0x00, 0x02, 0x00, 0x03},
};
// clang-format on

using namespace oa::kingdoms;
using namespace oa::kingdoms::sim::combat;
namespace pool = oa::kingdoms::sim::core::pool;
namespace units = oa::kingdoms::sim::core::units;

template <class Call>
struct ExpectedCalls {
    std::span<const Call> remaining{};

    const Call& take(decltype(Call::called) which) {
        if (remaining.empty()) {
            OA_CHECK(!remaining.empty());
            std::exit(oa::test::check_exit_status());
        }
        const auto& next = remaining.front();
        OA_CHECK(next.called == which);
        remaining = remaining.subspan(1);
        return next;
    }
};

void check_cleanup() {
    for (const auto& c : cleanup_cases) {
        auto value = c.flag;
        sim_enable_meteors(value);
        OA_CHECK(value == (c.flag_written ? c.flag_after : c.flag));
    }
}

/// Applies recorded changes to a copy to check all the bytes, including untouched fields.
template <class T, class Change>
void check_changes(
    const T& actual,
    const T& before,
    std::span<const Change> changes,
    int8_t buffer,
    uint32_t start = 0
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change : changes) {
        if (change.buffer != buffer)
            continue;
        const auto at = change.offset - start;
        OA_CHECK(at < expected.size());
        if (at < expected.size())
            expected[at] = change.value;
    }
    OA_CHECK(std::memcmp(&actual, expected.data(), sizeof(T)) == 0);
}

struct Match {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsUnit unit[5]{};
    KingdomsUnitDef defs[5]{};
    KingdomsMatchSettings settings{};
    units::MissionHeader mission{};
    KingdomsPlayerPool resources{};
    units::UnitEnv world{};
    Announcements env{world};
    uint32_t grid_link{};
    uint8_t los{};
    uint16_t sight{};
    sim::map::UnitGridCell grid{};
    const DeathCase* death{};
    ExpectedCalls<DeathCall> deaths{};
    ExpectedCalls<SweepCall> sweep{};
    bool sweeping{};
    uint32_t removals{};
    uint32_t announced{};
    uint32_t applied{};

    static Match& of(void* p) { return *static_cast<Match*>(p); }

    void observe(SweepCalled which, const KingdomsUnit& u, int32_t value) {
        const auto& call = sweep.take(which);
        OA_CHECK(call.arguments[0].buffer == sweep_units);
        OA_CHECK(call.arguments[0].offset == (&u - unit) * 312);
        if (call.argument_count == 2)
            OA_CHECK(call.arguments[1].offset == value);
    }

    Match() {
        world.game = game.get();
        world.units = unit;
        world.unit_count = 5;
        world.defs = defs;
        world.def_count = 5;
        world.settings = &settings;
        world.mission = &mission;
        world.pools = &resources;
        world.pool_count = 1;
        world.los_bytes = &los;
        world.sight_words = &sight;
        world.map.unit_grid = &grid;
        world.footprint.context = this;
        world.footprint.grid_link = [](void* p, KingdomsUnit&) { return &of(p).grid_link; };
        world.footprint.stamp_class_grids = [](void*, KingdomsUnit&) {};
        game->players[1].index = 1;
        game->players[1].unit_limit = 5;
        game->players[2].float_object = 1;
        for (uint16_t i = 1; i < 5; ++i) {
            unit[i].slot_index = i;
            unit[i].def = i;
            unit[i].seat = 2;
            unit[i].seat_byte = 1;
            unit[i].credit_seat = 2;
        }
        world.calls.context = this;
        world.calls.mission_removed = [](void* p, KingdomsGame&, KingdomsUnit& u) {
            auto& m = of(p);
            ++m.removals;
            if (m.sweeping)
                m.observe(
                    u.step_code == 0 ? sweep_calls_remove : sweep_calls_death, u, u.step_code >> 4
                );
            if (m.death && u.slot_index == 3) {
                const auto& call = m.deaths.take(death_calls_sweep);
                OA_CHECK(static_cast<uint8_t>(call.arguments[0].offset) == u.seat_byte);
            }
        };
        world.calls.notify_removed = [](void*, KingdomsUnit&) {};
        world.calls.place_feature = [](void*, KingdomsUnit&, int32_t, int32_t, int32_t, int32_t) {};
        world.calls.release_script = [](void*, KingdomsUnit&, int32_t) {};
        world.calls.notify_activity = [](void*, KingdomsUnit&, int32_t) {};
        auto& hooks = env.death;
        hooks.context = this;
        hooks.credit_seat = [](void* p, uint32_t word) -> uint8_t {
            auto& m = of(p);
            if (m.death && m.applied++ == 0) {
                const auto& call = m.deaths.take(death_calls_apply);
                OA_CHECK(call.arguments[1].offset == 1);
            }
            OA_CHECK(word == 12345);
            return 2;
        };
        hooks.mark_death = [](void*, KingdomsUnit&, int32_t) {};
        hooks.assign_squad = [](void*, KingdomsUnit&, int32_t) {};
        hooks.stop_orders = [](void*, KingdomsUnit&, int32_t) {};
        hooks.clear_callbacks = [](void*, KingdomsUnit&) {};
        hooks.clear_hold = [](void*, KingdomsUnit&) {};
        hooks.detach_carried =
            [](void* p, KingdomsUnit*, KingdomsUnit& u, int32_t, int32_t, int32_t) {
                of(p).unit[1].chain = u.chain_next;
            };
        hooks.reparent = [](void*, KingdomsUnit*, int32_t, int32_t, int32_t, int32_t) {};
        hooks.find_dying = [](void*, KingdomsUnit&, const char*) -> int32_t { return -1; };
        hooks.hold = [](void*, const KingdomsUnit&) -> int8_t { return 1; };
        env.calls.context = this;
        env.calls.explode = [](void* p, KingdomsUnit& u, int32_t which) {
            of(p).observe(sweep_calls_explode, u, which);
        };
        env.calls.credit_id = [](void* p, uint8_t seat) -> uint32_t {
            auto& m = of(p);
            if (m.death) {
                const auto& call = m.deaths.take(death_calls_credit);
                OA_CHECK(seat == call.arguments[0].offset);
                return static_cast<uint32_t>(call.result.offset);
            }
            return 12345;
        };
        env.calls.send_death = [](void* p, uint32_t id, const pool::KillRecord& r) {
            auto& m = of(p);
            ++m.announced;
            if (m.death) {
                const auto& call = m.deaths.take(death_calls_send);
                OA_CHECK(id == call.arguments[0].offset);
                OA_CHECK(call.arguments[2].offset == 11);
                OA_CHECK(std::memcmp(&r, death_bytes[m.death - death_cases], 11) == 0);
            } else {
                OA_CHECK(r.wreck == 0xa0);
                // The local handler ignores slot zero. The sweep must remove it itself.
                if (m.sweeping && r.slot == 0)
                    m.observe(sweep_calls_death, m.unit[2], r.wreck >> 4);
            }
        };
        env.scripts.context = this;
        env.scripts.query_script = [](void* p,
                                      oa_ref32 script,
                                      const char* name,
                                      int32_t* percent,
                                      int32_t* wreck,
                                      int32_t* kind,
                                      int32_t* tail) -> int32_t {
            auto& m = of(p);
            const auto& call = m.deaths.take(death_calls_query);
            const auto& args = query_inputs[m.death - death_cases];
            OA_CHECK(script == call.arguments[0].offset);
            OA_CHECK(std::strcmp(name, "Killed") == 0);
            OA_CHECK(*percent == args[0]);
            OA_CHECK(*wreck == args[1]);
            OA_CHECK(*kind == args[2]);
            OA_CHECK(tail == nullptr);
            if (call.result.offset != 0) {
                *percent = 42;
                *wreck = 45;
                *kind = 18;
            }
            return static_cast<int32_t>(call.result.offset);
        };
    }
};

void check_death(const DeathCase& c, bool stale_credit) {
    Match m;
    m.death = &c;
    m.deaths.remaining = std::span(death_calls).subspan(c.first_call, c.call_count);
    auto& u = m.unit[1];
    u.seat_byte = c.unit_player;
    u.seat = c.unit_player + 1;
    u.flags = c.unit_flags;
    u.script = 77;
    u.health = c.unit_health;
    u.build_remaining = std::bit_cast<float>(c.unit_build);
    u.place_mark_b = c.unit_previous;
    u.credit_unit = c.unit_killer.buffer == death_other ? 3 : 0;
    u.chain = c.unit_chain.buffer == death_other ? 3 : 0;
    if (stale_credit) {
        // A reference just past the window resolves to the same absent killer.
        m.world.unit_count = 4;
        u.credit_unit = 5;
    }
    m.unit[2].flags = c.other_flags;
    m.unit[2].chain_next = c.other_next.buffer == death_tail ? 5 : 0;
    m.unit[4].flags = 0x01000000;
    m.defs[1].capability_flags = c.defn_caps;
    m.defs[1].max_damage = c.defn_maximum;
    m.defs[2].capability_flags = c.second_caps;
    m.defs[4].capability_flags = c.third_caps;
    m.settings.monarch_death = c.settings_rule;
    m.mission.kind = c.mission_kind;
    auto& seat = m.game->players[c.unit_player];
    seat.index = c.unit_player;
    seat.unit_limit = 5;
    m.unit[3].seat_byte = c.unit_player;
    m.unit[3].seat = u.seat;
    seat.occupied = c.owner_present;
    seat.directplay_id = c.owner_route;
    seat.status = c.owner_status;
    seat.units_begin = 3;
    seat.units_end = 3;
    m.unit[3].flags = 0x11000000;
    net_send_unit_death(m.env, u, c.reason);
    OA_CHECK(m.deaths.remaining.empty());
    if (c.call_count) {
        const auto& bytes = death_bytes[&c - death_cases];
        OA_CHECK(u.activity_gate == bytes[9]);
        OA_CHECK(u.step_code == bytes[10]);
        OA_CHECK(u.credit_unit == (bytes[7] ? 3u : 0u));
    }
}

void check_deaths() {
    for (const auto& c : death_cases) {
        check_death(c, false);
        if (c.unit_killer.buffer != death_other)
            check_death(c, true);
    }
}

void check_sweeps() {
    constexpr uint32_t alive = 0x01000000;
    for (const auto& c : sweep_cases) {
        Match m;
        m.sweeping = true;
        m.sweep.remaining = std::span(sweep_calls).subspan(c.first_call, c.call_count);
        auto& seat = m.game->players[1];
        seat.occupied = c.owner_present;
        seat.status = c.owner_status;
        seat.units_begin = static_cast<uint32_t>(c.game_first.offset / 312);
        seat.units_end = static_cast<uint32_t>(c.game_last.offset / 312);
        seat.unit_limit = c.game_count;
        m.unit[1].flags = c.units_state1;
        m.unit[2].flags = c.units_state2;
        m.unit[2].slot_index = c.units_slot2;
        m.unit[3].flags = c.units_state3;
        const auto calls = m.sweep.remaining;
        sim_destroy_player_units(m.env, c.index);
        OA_CHECK(m.sweep.remaining.empty());
        uint32_t removed = 0;
        for (const auto& call : calls) {
            if (call.called == sweep_calls_explode)
                continue;
            const auto& u = m.unit[call.arguments[0].offset / 312];
            if (call.called == sweep_calls_death && u.slot_index == 0)
                continue;
            if (call.called == sweep_calls_death)
                OA_CHECK((u.step_code >> 4) == call.arguments[1].offset);
            OA_CHECK((u.flags & alive) == 0);
            ++removed;
        }
        OA_CHECK(m.removals == removed);
        for (const auto& change :
             std::span(sweep_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == sweep_units);
            OA_CHECK(reinterpret_cast<const uint8_t*>(m.unit)[change.offset] == change.value);
        }
    }
}

struct HitChecks {
    ExpectedCalls<HitCall> expected_calls{};
    const uint8_t* bytes{};
    const KingdomsUnit& victim;

    static HitChecks& of(void* p) { return *static_cast<HitChecks*>(p); }

    static void apply(void* p, const HitRecord& r) {
        auto& h = of(p);
        const auto& call = h.expected_calls.take(hit_calls_apply);
        OA_CHECK(call.arguments[0].buffer == -2);
        OA_CHECK(std::memcmp(&r, h.bytes, 9) == 0);
    }

    static uint32_t route(void* p) {
        return static_cast<uint32_t>(of(p).expected_calls.take(hit_calls_fallback).result.offset);
    }

    static void send(void* p, uint32_t route, const HitRecord& r) {
        auto& h = of(p);
        // Healing is applied by the shared path itself before the send.
        if (h.bytes[8] == 12) {
            const auto& call = h.expected_calls.take(hit_calls_apply);
            OA_CHECK(call.arguments[0].buffer == -2);
            OA_CHECK(h.victim.health == (h.bytes[5] == 51 ? 62 : 87));
        }
        const auto& call = h.expected_calls.take(hit_calls_send);
        OA_CHECK(route == call.arguments[0].offset);
        OA_CHECK(call.arguments[2].offset == 9);
        OA_CHECK(std::memcmp(&r, h.bytes, 9) == 0);
    }
};

void check_hits() {
    for (const auto& c : hit_cases) {
        Match m;
        auto& victim = m.unit[1];
        auto& source = m.unit[2];
        auto& owner = m.game->players[1];
        auto& sender = m.game->players[2];
        source.flags = c.source_flags;
        source.seat = 3;
        if (c.victim_definition.buffer == -1) {
            victim.def = 0;
            m.world.defs = nullptr;
        }
        victim.flags = c.victim_flags;
        victim.activity = c.victim_activity;
        victim.health = 11;
        m.defs[1].damage_modifier = c.defn_scale;
        m.defs[1].max_damage = 100;
        owner.occupied = c.owner_present;
        owner.directplay_id = c.owner_route;
        owner.status = c.owner_status;
        sender.occupied = c.sender_present;
        sender.status = c.sender_status;
        sender.directplay_id = c.sender_route;
        HitChecks seen{
            {std::span(hit_calls).subspan(c.first_call, c.call_count)},
            hit_bytes[&c - hit_cases],
            victim
        };
        auto& calls = m.env.calls;
        calls.context = &seen;
        calls.local_route = HitChecks::route;
        calls.apply_hit = HitChecks::apply;
        calls.send_hit = HitChecks::send;
        auto before = victim;
        net_send_weapon_hit(
            m.env,
            c.attacker.buffer == hit_source ? &source : nullptr,
            victim,
            c.amount,
            c.kind,
            c.angle
        );
        OA_CHECK(seen.expected_calls.remaining.empty());
        if (seen.bytes[8] != 12)
            OA_CHECK(std::memcmp(&before, &victim, sizeof victim) == 0);
    }
}

void check_healing() {
    for (const auto& c : healing_cases) {
        Match m;
        auto& victim = m.unit[1];
        victim.flags = 0x01000000;
        victim.activity = 2;
        m.world.unit_count = 2;
        victim.slot_index = c.units_slot;
        victim.health = c.units_health;
        m.defs[1].damage_modifier = c.defn_scale;
        m.defs[1].max_damage = c.defn_maximum;
        const auto before = victim;
        net_send_weapon_hit(m.env, nullptr, victim, c.amount, c.kind, c.angle);
        check_changes(
            victim,
            before,
            std::span(healing_changes).subspan(c.first_change, c.change_count),
            healing_units,
            312
        );
    }
}

// clang-format off
// Reference cases, generated: set qrqpkhztkn, 22 cases. Do not edit by hand.
enum SpellCostBuffer : int8_t { spell_cost_unit, spell_cost_definition, spell_cost_spell };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellCostRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpellCostCase {
    const char* name{};
    SpellCostRef self{};
    SpellCostRef owner{};
    SpellCostRef unit_type{};
    int32_t unit_experience{};
    uint32_t unit_override_bits{};
    uint32_t definition_step{};
    uint32_t definition_flags{};
    uint32_t spell_price{};
    int32_t limit{};
    uint32_t gain{};
    /// The 80-bit result's low 64 bits.
    uint64_t result_low{};
    /// Its sign and exponent.
    uint16_t result_high{};
    bool limit_written{};
    int32_t limit_after{};
    bool gain_written{};
    uint32_t gain_after{};
};
inline constexpr SpellCostCase spell_cost_cases[] = {
    {"initial cap", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 777, 0u, 10u, 0u, 1092616192u, 10, 1036831949u, 0x9fffffec00000000ull, 16385u, false, 0, false, 0},
    {"under cap", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 37, 0u, 10u, 0u, 1093664768u, 10, 1036831949u, 0x8762761f92ef5800ull, 16386u, false, 0, false, 0},
    {"exact", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 100, 0u, 10u, 0u, 1094713344u, 10, 1036831949u, 0xbfffffe800000000ull, 16385u, false, 0, false, 0},
    {"zero", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 0, 0u, 8u, 0u, 1095761920u, 10, 1036831949u, 0xd000000000000000ull, 16386u, false, 0, false, 0},
    {"below zero", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, -27, 0u, 8u, 0u, 1096810496u, 10, 1036831949u, 0xa000001124924800ull, 16387u, false, 0, false, 0},
    {"negative divisor", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 32, 0u, 4294967290u, 0u, 1097859072u, 10, 1036831949u, 0xf000003c00001000ull, 16387u, false, 0, false, 0},
    {"negative limit", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 66, 0u, 10u, 0u, 1098907648u, -9, 1036831949u, 0xa000016800032800ull, 16390u, false, 0, false, 0},
    {"no veteran", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 123, 0u, 0u, 16u, 1099431936u, 10, 1036831949u, 0x8800000000000000ull, 16387u, false, 0, false, 0},
    {"ignored override", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 1, 1065353216u, 0u, 16u, 1099956224u, 17, 1036831949u, 0x9000000000000000ull, 16387u, false, 0, false, 0},
    {"other bit", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 44, 0u, 12u, 32u, 1100480512u, 10, 1036831949u, 0xe9d89d7c5ae33800ull, 16386u, false, 0, false, 0},
    {"negative zero", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 49, 2147483648u, 10u, 0u, 1101004800u, 10, 1036831949u, 0xe49249143eb1a000ull, 16386u, false, 0, false, 0},
    {"override", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 1, 1069547520u, 0u, 0u, 1101529088u, 7, 1036831949u, 0xe000000000000000ull, 16386u, false, 0, false, 0},
    {"negative override", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 0, 3212836864u, 0u, 0u, 1102053376u, -9, 1036831949u, 0xb000000000000000ull, 49155u, false, 0, false, 0},
    {"infinite", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 0, 2139095040u, 0u, 0u, 1102577664u, 13, 1036831949u, 0x0000000000000000ull, 0u, false, 0, false, 0},
    {"negative infinity", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 0, 4286578688u, 0u, 0u, 1103101952u, 3, 1036831949u, 0x0000000000000000ull, 32768u, false, 0, false, 0},
    {"tiny", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 0, 1u, 0u, 0u, 1103626240u, 6, 1036831949u, 0xc800000000000000ull, 16536u, false, 0, false, 0},
    {"quiet NaN", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 83, 2143289617u, 20u, 0u, 1104150528u, 10, 1036831949u, 0x94924919f58d1000ull, 16387u, false, 0, false, 0},
    {"signalling NaN", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 17, 2139095041u, 7u, 0u, 1104674816u, 10, 1036831949u, 0xb3fffff880000000ull, 16387u, false, 0, false, 0},
    {"minimum signed step", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, (-2147483647 - 1), 0u, 2147483648u, 0u, 1105199104u, 10, 1036831949u, 0xcba2e8b58dc08800ull, 16387u, false, 0, false, 0},
    {"minimum signed experience", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, (-2147483647 - 1), 0u, 1u, 0u, 1105723392u, 10, 1036831949u, 0x90ffffe714000800ull, 49128u, false, 0, false, 0},
    {"no unit", {spell_cost_spell, 0}, {-1, 0}, {spell_cost_definition, 0}, 0, 0u, 1u, 0u, 1101529088u, 10, 1036831949u, 0x0000000000000000ull, 0u, false, 0, false, 0},
    {"gain", {spell_cost_spell, 0}, {spell_cost_unit, 0}, {spell_cost_definition, 0}, 30, 0u, 10u, 0u, 3231973376u, 10, 1052770304u, 0x9a5a5a5a5a5a5800ull, 49152u, false, 0, false, 0},
};
// End of reference cases qrqpkhztkn.
// clang-format on

void check_mana() {
    using namespace sim::core::walk;
    for (const auto& c : spell_cost_cases) {
        struct Context {
            KingdomsUnitDef type{};
            int32_t limit{};
            int32_t reads{};
        } context{};

        context.type.experience = c.definition_step;
        context.type.special_flags = c.definition_flags;
        context.limit = c.limit;
        WalkHooks walk{};
        walk.context = &context;
        walk.veteran_step = std::bit_cast<float>(c.gain);
        walk.record_at = [](void* p, RecordKind kind, oa_ref32 ref) -> void* {
            auto& live = *static_cast<Context*>(p);
            OA_CHECK(kind == RecordKind::definition && ref == 1);
            ++live.reads;
            return &live.type;
        };
        walk.veteran_level = [](void* p, const KingdomsUnit& unit) {
            const auto& live = *static_cast<Context*>(p);
            return sim::health::veteran_level(unit, live.type, live.limit);
        };
        KingdomsUnit unit{};
        unit.def = 1;
        unit.experience = c.unit_experience;
        unit.level_override = std::bit_cast<float>(c.unit_override_bits);
        KingdomsWeapon spell{};
        spell.mana_per_shot = std::bit_cast<float>(c.spell_price);
        const bool present = c.owner.buffer == spell_cost_unit;
        const auto price = mana_per_shot(spell, present ? &unit : nullptr, walk);
        const auto magnitude =
            std::ldexp(static_cast<double>(c.result_low), (c.result_high & 32767) - 16383 - 63);
        const auto expected = (c.result_high & 32768) ? -magnitude : magnitude;
        OA_CHECK(std::bit_cast<uint64_t>(price) == std::bit_cast<uint64_t>(expected));
        OA_CHECK(context.reads == (present ? 1 : 0));
        OA_CHECK(!c.limit_written && !c.gain_written);
    }
}

// clang-format off
// Reference cases, generated: set mwgrsnryts, 32 cases. Do not edit by hand.
enum SpellTickBuffer : int8_t { spell_tick_unit, spell_tick_definition, spell_tick_weapons, spell_tick_thread, spell_tick_game, spell_tick_actions, spell_tick_methods, spell_tick_shot };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpellTickRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpellTickCase {
    SpellTickRef actor{};
    uint32_t unit_script{};
    SpellTickRef unit_def{};
    uint32_t unit_flags{};
    uint32_t unit_dirty{};
    uint32_t unit_due{};
    uint32_t unit_mana{};
    SpellTickRef unit_link0{};
    uint16_t unit_timer0{};
    uint16_t unit_state0{};
    SpellTickRef unit_link1{};
    uint16_t unit_timer1{};
    uint16_t unit_state1{};
    SpellTickRef unit_link2{};
    uint16_t unit_timer2{};
    uint16_t unit_state2{};
    uint32_t definition_traits{};
    uint32_t definition_special{};
    SpellTickRef definition_ref0{};
    SpellTickRef definition_ref1{};
    SpellTickRef definition_ref2{};
    SpellTickRef weapons_handle0{};
    uint16_t weapons_reload0{};
    uint16_t weapons_wait0{};
    uint32_t weapons_cost0{};
    SpellTickRef weapons_handle1{};
    uint16_t weapons_reload1{};
    uint16_t weapons_wait1{};
    uint32_t weapons_cost1{};
    SpellTickRef weapons_handle2{};
    uint16_t weapons_reload2{};
    uint16_t weapons_wait2{};
    uint32_t weapons_cost2{};
    uint32_t thread_seed{};
    uint32_t game_tick{};
    SpellTickRef actions_a{};
    SpellTickRef actions_b{};
    SpellTickRef actions_c{};
    uint32_t methods_spawn{};
    SpellTickRef match{};
    /// Index into spell_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into spell_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SpellTickCase spell_tick_cases[] = {
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 640422180u, 1651580091u, 0u, 0u, {spell_tick_weapons, 0}, 0u, 16u, {spell_tick_weapons, 216}, 1u, 17u, {spell_tick_weapons, 432}, 65535u, 18u, 0u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 3925421338u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 0, 0, 0, 0},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1231351927u, 3550554010u, 0u, 0u, {spell_tick_weapons, 0}, 0u, 0u, {spell_tick_weapons, 216}, 1u, 1u, {spell_tick_weapons, 432}, 65535u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 411629279u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 0, 1, 0, 1},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2721473926u, 4075406801u, 0u, 0u, {spell_tick_weapons, 0}, 0u, 16u, {spell_tick_weapons, 216}, 1u, 17u, {spell_tick_weapons, 432}, 65535u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 852610531u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 1, 14, 1, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3735293788u, 3438732498u, 0u, 0u, {spell_tick_weapons, 0}, 0u, 0u, {spell_tick_weapons, 216}, 1u, 1u, {spell_tick_weapons, 432}, 65535u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 2690300001u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 15, 2, 8, 3},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 95360777u, 1775158826u, 1300u, 1073741824u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 338154646u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 17, 9, 11, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1766111361u, 2737665313u, 1300u, 1073741824u, {spell_tick_weapons, 0}, 1u, 0u, {spell_tick_weapons, 216}, 65535u, 1u, {spell_tick_weapons, 432}, 43u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1891962772u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 26, 1, 16, 2},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2373000779u, 3064271351u, 1300u, 1073741824u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1065222698u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 27, 17, 18, 10},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3405037454u, 543430257u, 1300u, 1073741824u, {spell_tick_weapons, 0}, 1u, 0u, {-1, 0}, 65535u, 1u, {spell_tick_weapons, 432}, 43u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1716720365u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 44, 7, 28, 10},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 818133720u, 2435698542u, 732u, 1084227584u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 2211193324u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 51, 16, 38, 8},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1643048922u, 1788245544u, 732u, 1084227584u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 548423580u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 67, 17, 46, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2954308083u, 1701996387u, 732u, 1084227584u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1216256049u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 84, 4, 53, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3313888032u, 3902590540u, 732u, 1084227584u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 608255474u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 88, 2, 58, 3},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 930010905u, 3036816457u, 4294967294u, 1091567616u, {spell_tick_weapons, 0}, 43u, 0u, {spell_tick_weapons, 216}, 0u, 1u, {spell_tick_weapons, 432}, 1u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1443205656u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 90, 6, 61, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1690509271u, 2834690496u, 4294967294u, 1091567616u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1699918757u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 96, 15, 66, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3218200510u, 3067464480u, 4294967294u, 1091567616u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 2813287479u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 111, 15, 73, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 4215214276u, 780509685u, 4294967294u, 1091567616u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1246749870u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 126, 8, 80, 18},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 319025884u, 2364892688u, 0u, 1101529088u, {spell_tick_weapons, 0}, 0u, 16u, {spell_tick_weapons, 216}, 1u, 17u, {spell_tick_weapons, 432}, 65535u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1188010300u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 134, 9, 98, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1553185635u, 3294411587u, 0u, 1101529088u, {spell_tick_weapons, 0}, 0u, 16u, {spell_tick_weapons, 216}, 1u, 17u, {spell_tick_weapons, 432}, 65535u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 3674605786u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 143, 12, 103, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2673472757u, 3008592296u, 0u, 1101529088u, {spell_tick_weapons, 0}, 0u, 16u, {spell_tick_weapons, 216}, 1u, 17u, {spell_tick_weapons, 432}, 65535u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1005744085u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 155, 17, 108, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 4103946598u, 357915817u, 0u, 1101529088u, {spell_tick_weapons, 0}, 0u, 0u, {spell_tick_weapons, 216}, 1u, 1u, {spell_tick_weapons, 432}, 65535u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 558070710u, 132u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 172, 9, 115, 15},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 852958906u, 845848188u, 1300u, 1101004800u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1545451200u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 181, 1, 130, 3},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1552389754u, 3479907537u, 1300u, 1101004800u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 2582788690u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 182, 11, 133, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2518443473u, 1901276461u, 1300u, 1101004800u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 56716379u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 193, 16, 138, 7},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 4254969895u, 2816600919u, 1300u, 1101004800u, {spell_tick_weapons, 0}, 1u, 16u, {spell_tick_weapons, 216}, 65535u, 17u, {spell_tick_weapons, 432}, 43u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 2941779196u, 700u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 209, 8, 145, 18},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 896427969u, 873914536u, 732u, 1117782016u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1678306622u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 217, 11, 163, 5},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2101508664u, 2219030687u, 732u, 1117782016u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1169126928u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 228, 1, 168, 3},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 2715954679u, 1930523387u, 732u, 1117782016u, {spell_tick_weapons, 0}, 65535u, 0u, {spell_tick_weapons, 216}, 43u, 1u, {spell_tick_weapons, 432}, 0u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1626669507u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 229, 0, 171, 2},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3347296460u, 289328534u, 732u, 1117782016u, {spell_tick_weapons, 0}, 65535u, 16u, {spell_tick_weapons, 216}, 43u, 17u, {spell_tick_weapons, 432}, 0u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 201673522u, 4294967295u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 229, 9, 173, 18},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 491034490u, 1506157272u, 4294967294u, 1120403456u, {spell_tick_weapons, 0}, 43u, 0u, {spell_tick_weapons, 216}, 0u, 1u, {spell_tick_weapons, 432}, 1u, 2u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 4197102975u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 238, 1, 191, 2},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 1697854534u, 1077802318u, 4294967294u, 1120403456u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 390618863u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 239, 16, 193, 8},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3110721654u, 3226862241u, 4294967294u, 1120403456u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 65536u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 1659133142u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 255, 1, 201, 3},
    {{spell_tick_unit, 0}, 11u, {spell_tick_definition, 0}, 3654052273u, 4241418200u, 4294967294u, 1120403456u, {spell_tick_weapons, 0}, 43u, 16u, {spell_tick_weapons, 216}, 0u, 17u, {spell_tick_weapons, 432}, 1u, 18u, 0u, 16u, {spell_tick_weapons, 0}, {spell_tick_weapons, 216}, {spell_tick_weapons, 432}, {spell_tick_actions, 0}, 10u, 65u, 1073741824u, {spell_tick_actions, 4}, 22u, 78u, 1091567616u, {spell_tick_actions, 8}, 34u, 91u, 1101004800u, 929347859u, 4294966784u, {spell_tick_methods, 0}, {spell_tick_methods, 0}, {spell_tick_methods, 0}, 5318160u, {spell_tick_game, 0}, 256, 0, 204, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpellTickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SpellTickChange spell_tick_changes[] = {
    {spell_tick_unit, 60, 0x00},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 88, 0xfe},
    {spell_tick_unit, 94, 0x02},
    {spell_tick_unit, 204, 0xdc},
    {spell_tick_unit, 205, 0x02},
    {spell_tick_unit, 307, 0x22},
    {spell_tick_shot, 0, 0xb0},
    {spell_tick_shot, 1, 0x16},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0x84},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x08},
    {spell_tick_unit, 60, 0x00},
    {spell_tick_unit, 88, 0xfe},
    {spell_tick_unit, 32, 0x00},
    {spell_tick_unit, 38, 0x00},
    {spell_tick_unit, 219, 0x00},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xbc},
    {spell_tick_shot, 101, 0x02},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_unit, 60, 0xfe},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 88, 0x22},
    {spell_tick_unit, 94, 0x02},
    {spell_tick_unit, 307, 0x0d},
    {spell_tick_thread, 20, 0x45},
    {spell_tick_thread, 21, 0xc0},
    {spell_tick_thread, 22, 0xbd},
    {spell_tick_thread, 23, 0xc0},
    {spell_tick_shot, 0, 0xb0},
    {spell_tick_shot, 1, 0x16},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xbc},
    {spell_tick_shot, 101, 0x02},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x08},
    {spell_tick_unit, 32, 0x08},
    {spell_tick_unit, 88, 0x1d},
    {spell_tick_unit, 210, 0x67},
    {spell_tick_thread, 20, 0xcf},
    {spell_tick_thread, 21, 0x80},
    {spell_tick_thread, 22, 0x0f},
    {spell_tick_thread, 23, 0x8d},
    {spell_tick_unit, 32, 0x08},
    {spell_tick_unit, 33, 0x00},
    {spell_tick_unit, 38, 0x00},
    {spell_tick_unit, 218, 0x40},
    {spell_tick_thread, 20, 0xff},
    {spell_tick_thread, 21, 0xe8},
    {spell_tick_thread, 22, 0x88},
    {spell_tick_thread, 23, 0x13},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xff},
    {spell_tick_shot, 101, 0xff},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 33, 0x00},
    {spell_tick_unit, 47, 0x80},
    {spell_tick_unit, 60, 0x2a},
    {spell_tick_unit, 66, 0x01},
    {spell_tick_unit, 208, 0x68},
    {spell_tick_unit, 307, 0x21},
    {spell_tick_shot, 0, 0xd8},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xff},
    {spell_tick_shot, 101, 0xff},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x04},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 33, 0x00},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 307, 0x30},
    {spell_tick_unit, 32, 0xfe},
    {spell_tick_unit, 60, 0x2a},
    {spell_tick_unit, 32, 0x09},
    {spell_tick_unit, 210, 0x03},
    {spell_tick_thread, 20, 0x7b},
    {spell_tick_thread, 21, 0x48},
    {spell_tick_thread, 22, 0x2c},
    {spell_tick_thread, 23, 0x2f},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 47, 0x80},
    {spell_tick_unit, 66, 0x01},
    {spell_tick_unit, 218, 0x00},
    {spell_tick_unit, 219, 0x00},
    {spell_tick_unit, 307, 0x24},
    {spell_tick_shot, 0, 0xd8},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 101, 0xfe},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x04},
    {spell_tick_unit, 60, 0x4e},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 88, 0x00},
    {spell_tick_unit, 94, 0x02},
    {spell_tick_unit, 208, 0x60},
    {spell_tick_unit, 307, 0x7f},
    {spell_tick_shot, 0, 0xb0},
    {spell_tick_shot, 1, 0x16},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 101, 0xfe},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x08},
    {spell_tick_unit, 32, 0x08},
    {spell_tick_unit, 60, 0x14},
    {spell_tick_unit, 88, 0x22},
    {spell_tick_unit, 210, 0x87},
    {spell_tick_thread, 20, 0xfb},
    {spell_tick_thread, 21, 0x24},
    {spell_tick_thread, 22, 0xc7},
    {spell_tick_thread, 23, 0x45},
    {spell_tick_unit, 38, 0x00},
    {spell_tick_unit, 204, 0xdc},
    {spell_tick_unit, 205, 0x02},
    {spell_tick_unit, 218, 0x98},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0x84},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_unit, 60, 0x00},
    {spell_tick_unit, 66, 0x01},
    {spell_tick_unit, 204, 0xdc},
    {spell_tick_unit, 205, 0x02},
    {spell_tick_unit, 218, 0x40},
    {spell_tick_shot, 0, 0xd8},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0x84},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x04},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 88, 0xfe},
    {spell_tick_unit, 94, 0x02},
    {spell_tick_unit, 204, 0xdc},
    {spell_tick_unit, 205, 0x02},
    {spell_tick_unit, 208, 0xe8},
    {spell_tick_unit, 218, 0x80},
    {spell_tick_unit, 219, 0x3f},
    {spell_tick_unit, 307, 0x1f},
    {spell_tick_shot, 0, 0xb0},
    {spell_tick_shot, 1, 0x16},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0x84},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x08},
    {spell_tick_unit, 32, 0x0b},
    {spell_tick_unit, 60, 0x14},
    {spell_tick_unit, 88, 0x1e},
    {spell_tick_unit, 89, 0x00},
    {spell_tick_unit, 210, 0x57},
    {spell_tick_thread, 20, 0x23},
    {spell_tick_thread, 21, 0x97},
    {spell_tick_thread, 22, 0x4b},
    {spell_tick_thread, 23, 0x9e},
    {spell_tick_unit, 32, 0x00},
    {spell_tick_unit, 60, 0xfe},
    {spell_tick_unit, 66, 0x01},
    {spell_tick_unit, 218, 0x30},
    {spell_tick_shot, 0, 0xd8},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xbc},
    {spell_tick_shot, 101, 0x02},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x04},
    {spell_tick_unit, 32, 0x41},
    {spell_tick_unit, 75, 0x80},
    {spell_tick_unit, 88, 0x2a},
    {spell_tick_unit, 94, 0x02},
    {spell_tick_unit, 208, 0x6d},
    {spell_tick_unit, 218, 0x00},
    {spell_tick_unit, 219, 0x00},
    {spell_tick_unit, 307, 0x16},
    {spell_tick_shot, 0, 0xb0},
    {spell_tick_shot, 1, 0x16},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xbc},
    {spell_tick_shot, 101, 0x02},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x08},
    {spell_tick_unit, 32, 0x0a},
    {spell_tick_unit, 60, 0x18},
    {spell_tick_unit, 61, 0x00},
    {spell_tick_unit, 88, 0x1c},
    {spell_tick_unit, 210, 0xe3},
    {spell_tick_thread, 20, 0xc1},
    {spell_tick_thread, 22, 0x09},
    {spell_tick_thread, 23, 0x05},
    {spell_tick_unit, 32, 0xfe},
    {spell_tick_unit, 38, 0x00},
    {spell_tick_unit, 218, 0x9c},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 100, 0xff},
    {spell_tick_shot, 101, 0xff},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_unit, 60, 0x2a},
    {spell_tick_unit, 32, 0x09},
    {spell_tick_unit, 33, 0x00},
    {spell_tick_unit, 60, 0x15},
    {spell_tick_unit, 88, 0x20},
    {spell_tick_unit, 210, 0x3f},
    {spell_tick_thread, 20, 0x0f},
    {spell_tick_thread, 21, 0x05},
    {spell_tick_thread, 22, 0x64},
    {spell_tick_thread, 23, 0xb0},
    {spell_tick_unit, 32, 0x2a},
    {spell_tick_unit, 60, 0x13},
    {spell_tick_unit, 66, 0x01},
    {spell_tick_unit, 218, 0xb6},
    {spell_tick_thread, 20, 0xf6},
    {spell_tick_thread, 21, 0xfd},
    {spell_tick_thread, 22, 0x51},
    {spell_tick_thread, 23, 0x10},
    {spell_tick_shot, 0, 0xd8},
    {spell_tick_shot, 1, 0x15},
    {spell_tick_shot, 3, 0x38},
    {spell_tick_shot, 101, 0xfe},
    {spell_tick_shot, 102, 0xff},
    {spell_tick_shot, 103, 0xff},
    {spell_tick_shot, 125, 0x10},
    {spell_tick_shot, 127, 0x38},
    {spell_tick_shot, 216, 0x04},
    {spell_tick_unit, 88, 0x00},
};
enum SpellTickCalled : uint8_t { spell_tick_calls_state, spell_tick_calls_script, spell_tick_calls_after, spell_tick_calls_aim, spell_tick_calls_ready, spell_tick_calls_claim, spell_tick_calls_spawn, spell_tick_calls_target };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SpellTickCall {
    SpellTickCalled called{};
    uint8_t argument_count{};
    SpellTickRef arguments[9]{};
    SpellTickRef result{};
};
inline constexpr SpellTickCall spell_tick_calls[] = {
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 8}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 0}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 8}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 0}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 4}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 4}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 8}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 0}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 4}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 8}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 4}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 8}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 0}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 2}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 2}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 12}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 4}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 1}},
    {spell_tick_calls_state, 0, {}, {spell_tick_thread, 0}},
    {spell_tick_calls_script, 9, {{-1, 11}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 1}, {-1, 1}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {spell_tick_calls_after, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {spell_tick_shot, 0}},
    {spell_tick_calls_target, 2, {{spell_tick_unit, 0}, {-1, 1}}, {-1, 0}},
    {spell_tick_calls_spawn, 4, {{spell_tick_actions, 4}, {spell_tick_shot, 0}, {spell_tick_unit, 0}, {spell_tick_unit, 40}}, {-1, 0}},
    {spell_tick_calls_aim, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 1}},
    {spell_tick_calls_ready, 3, {{spell_tick_actions, 8}, {spell_tick_unit, 0}, {spell_tick_unit, 68}}, {-1, 0}},
    {spell_tick_calls_claim, 0, {}, {-1, 0}},
};
// End of reference cases mwgrsnryts.
// clang-format on

struct SpellPass {
    Match match{};
    ShotPool pool{};
    ShotEnv shots{};
    sim::core::walk::WalkHooks walk{};
    KingdomsWeapon spells[4]{};
    ExpectedCalls<SpellTickCall> calls{};
    uint32_t seed{};

    static SpellPass& of(void* p) { return *static_cast<SpellPass*>(p); }

    bool check_aim(
        SpellTickCalled method, oa_ref32 handle, KingdomsUnit& unit, KingdomsWeaponSlot& slot
    ) {
        const auto& call = calls.take(method);
        OA_CHECK(handle == 1 + call.arguments[0].offset / 4);
        OA_CHECK(call.arguments[1].buffer == spell_tick_unit && &unit == &match.unit[1]);
        OA_CHECK(
            call.arguments[2].offset ==
            reinterpret_cast<const char*>(&slot) - reinterpret_cast<const char*>(&unit)
        );
        return call.result.offset != 0;
    }

    static void script(
        void* context,
        oa_ref32 ref,
        const char* name,
        int32_t callback,
        int32_t now,
        int32_t count,
        int32_t a,
        int32_t b,
        int32_t c,
        int32_t d
    ) {
        auto& sequence = of(context).calls;
        const bool fire = !sequence.remaining.empty() &&
                          sequence.remaining.front().called == spell_tick_calls_state;
        if (fire)
            sequence.take(spell_tick_calls_state);
        const auto& call = sequence.take(spell_tick_calls_script);
        const bool clear = !sequence.remaining.empty() &&
                           sequence.remaining.front().called == spell_tick_calls_script;
        OA_CHECK(
            std::strcmp(
                name,
                fire    ? "FireWeapon"
                : clear ? "TargetCleared"
                        : "SwitchWeapon"
            ) == 0
        );
        OA_CHECK(ref == call.arguments[0].offset);
        const int32_t args[] = {callback, now, count, a, b, c, d};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(args[i] == call.arguments[i + 2].offset);
    }

    void run(const SpellTickCase& row) {
        auto& u = match.unit[1];
        u = {};
        u.def = 1;
        u.flags = row.unit_flags;
        u.script = row.unit_script;
        u.dirty_bits = row.unit_dirty;
        u.callback_cleared = row.unit_due;
        u.mana_current = std::bit_cast<float>(row.unit_mana);
        match.game->sim_tick = row.game_tick;
        auto& def = match.defs[1];
        def.trait_flags = row.definition_traits;
        def.special_flags = row.definition_special;
        def.weapon_1 = 1;
        def.weapon_2 = 2;
        def.weapon_3 = 3;
        auto set = [&](int i,
                       SpellTickRef link,
                       uint16_t delay,
                       uint16_t flags,
                       SpellTickRef handle,
                       uint16_t reload,
                       uint16_t wait,
                       uint32_t price) {
            u.weapons[i].weapon =
                link.buffer == spell_tick_weapons
                    ? 1 + static_cast<oa_ref32>(link.offset / sizeof(KingdomsWeapon))
                    : 0;
            u.weapons[i].switch_reload = delay;
            u.weapons[i].flags = flags;
            auto& spell = spells[i + 1];
            spell.behavior = 1 + static_cast<oa_ref32>(handle.offset / 4);
            spell.reload_time = reload;
            spell.switch_reload_time = wait;
            spell.mana_per_shot = std::bit_cast<float>(price);
        };
        set(0,
            row.unit_link0,
            row.unit_timer0,
            row.unit_state0,
            row.weapons_handle0,
            row.weapons_reload0,
            row.weapons_wait0,
            row.weapons_cost0);
        set(1,
            row.unit_link1,
            row.unit_timer1,
            row.unit_state1,
            row.weapons_handle1,
            row.weapons_reload1,
            row.weapons_wait1,
            row.weapons_cost1);
        set(2,
            row.unit_link2,
            row.unit_timer2,
            row.unit_state2,
            row.weapons_handle2,
            row.weapons_reload2,
            row.weapons_wait2,
            row.weapons_cost2);

        // The allocator runs directly. Its recorded return determines available capacity.
        std::vector<SpellTickCall> external;
        bool full = false;
        int32_t claimed = 0;
        for (const auto& call :
             std::span(spell_tick_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == spell_tick_calls_claim) {
                if (call.result.buffer == spell_tick_shot)
                    ++claimed;
                else
                    full = true;
            } else
                external.push_back(call);
        }
        calls.remaining = external;
        if (full)
            pool.count = ShotPool::capacity;
        const auto initial_count = pool.count;
        const auto unused = pool.shots[0];
        match.world.shots = &shots;
        shots.game = match.game.get();
        shots.definitions = {match.defs, 5};
        shots.units = {match.unit, match.unit + 4};
        shots.weapons = {spells, 4};
        shots.pool = &pool;
        seed = row.thread_seed;
        shots.random_state = &seed;
        shots.walk = &walk;
        walk.context = &def;
        walk.record_at = [](void* p, sim::core::walk::RecordKind kind, oa_ref32 ref) {
            OA_CHECK(kind == sim::core::walk::RecordKind::definition && ref == 1);
            return p;
        };
        auto& hooks = match.env.calls;
        hooks.context = shots.calls.context = this;
        hooks.aim = [](void* p, oa_ref32 h, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return of(p).check_aim(spell_tick_calls_aim, h, unit, slot);
        };
        hooks.ready = [](void* p, oa_ref32 h, KingdomsUnit& unit, KingdomsWeaponSlot& slot) {
            return of(p).check_aim(spell_tick_calls_ready, h, unit, slot);
        };
        shots.calls.run_script = script;
        shots.calls.after_fire = [](void* p, KingdomsUnit& unit, int32_t index) {
            const auto& call = of(p).calls.take(spell_tick_calls_after);
            OA_CHECK(&unit == &of(p).match.unit[1] && index == call.arguments[1].offset);
        };
        hooks.weapon_target = [](void* p, KingdomsUnit& unit, uint32_t index) -> KingdomsUnit* {
            auto& pass = of(p);
            const auto& call = pass.calls.take(spell_tick_calls_target);
            OA_CHECK(&unit == &pass.match.unit[1] && index == call.arguments[1].offset);
            return nullptr;
        };
        hooks.slot_position = [](void*, const KingdomsWeaponSlot&) {
            return sim::map::CellPoint{};
        };
        shots.calls.on_spawn = [](void* p,
                                  oa_ref32 handle,
                                  KingdomsShot& shot,
                                  KingdomsUnit& unit,
                                  KingdomsWeaponSlot& slot) {
            auto& pass = of(p);
            const auto& call = pass.calls.take(spell_tick_calls_spawn);
            OA_CHECK(handle == 1 + call.arguments[0].offset / 4);
            OA_CHECK(&unit == &pass.match.unit[1] && &shot == &pass.pool.shots[0]);
            OA_CHECK(
                call.arguments[3].offset ==
                reinterpret_cast<const char*>(&slot) - reinterpret_cast<const char*>(&unit)
            );
            OA_CHECK(shot.weapon == slot.weapon && shot.tick == pass.match.game->sim_tick);
        };
        const auto before = u;
        sim_step_weapon_slots(match.env, u);
        OA_CHECK(calls.remaining.empty());
        OA_CHECK(pool.count == initial_count + claimed);
        const auto changes =
            std::span(spell_tick_changes).subspan(row.first_change, row.change_count);
        check_changes(u, before, changes, spell_tick_unit);
        check_changes(seed, row.thread_seed, changes, spell_tick_thread, 20);
        // The recording stores pointers to the caster and one of three consecutive spells.
        auto shot = pool.shots[0];
        if (shot.owner == 2)
            shot.owner = 0x38001000u;
        if (shot.weapon >= 1 && shot.weapon <= 3)
            shot.weapon =
                0x38001500u + (shot.weapon - 1) * static_cast<uint32_t>(sizeof(KingdomsWeapon));
        check_changes(shot, unused, changes, spell_tick_shot);
    }
};

void check_spell_pass() {
    for (const auto& row : spell_tick_cases) {
        SpellPass pass;
        pass.run(row);
    }
}

struct Launch {
    sim::core::walk::WalkHooks walk{};
    Match m{};
    ShotEnv shots{};
    ShotPool pool{};
    KingdomsWeapon weapons[2]{};
    KingdomsWeaponSlot slot{};
    const LaunchCase& c;
    ExpectedCalls<LaunchCall> expected_calls{};
    bool cost_read{};

    static Launch& of(void* p) { return *static_cast<Launch*>(p); }

    static KingdomsUnit* target(void* p, KingdomsUnit& unit, uint32_t index) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_target);
        OA_CHECK(call.arguments[0].buffer == launch_unit && &unit == &l.m.unit[1]);
        OA_CHECK(index == call.arguments[1].offset);
        return call.result.buffer == launch_victim ? &l.m.unit[2] : nullptr;
    }

    static sim::map::CellPoint position(void* p, const KingdomsWeaponSlot& slot) {
        auto& l = of(p);
        OA_CHECK(&slot == &l.slot);
        return {l.c.slot_x, l.c.slot_y, l.c.slot_z};
    }

    static void spawn(
        void* p, oa_ref32 behavior, KingdomsShot& shot, KingdomsUnit& unit, KingdomsWeaponSlot& slot
    ) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_spawn);
        OA_CHECK(call.arguments[0].buffer == launch_behavior && behavior == 97);
        OA_CHECK(call.arguments[1].buffer == launch_shot && &shot == &l.pool.shots[0]);
        OA_CHECK(call.arguments[2].buffer == launch_unit && &unit == &l.m.unit[1]);
        OA_CHECK(call.arguments[3].buffer == launch_slot && &slot == &l.slot);
        OA_CHECK(slot.flags == l.c.slot_flags);
        OA_CHECK(shot.pos_a == l.c.slot_x && shot.pos_b == l.c.slot_y && shot.pos_c == l.c.slot_z);
        if (std::strcmp(l.c.name, "placement changes aim") == 0) {
            shot.pos_a = static_cast<int32_t>(0x98761234u);
            slot.flags = 0x1ff1;
        }
    }

    static void* resolve(void* p, sim::core::walk::RecordKind kind, oa_ref32 ref) {
        auto& l = of(p);
        OA_CHECK(kind == sim::core::walk::RecordKind::definition && ref == l.m.unit[1].def);
        constexpr uint16_t firing = 0xf0;
        OA_CHECK((l.slot.flags & firing) == 0);
        OA_CHECK(!l.cost_read);
        l.cost_read = true;
        return &l.m.defs[1];
    }

    void check_balance() {
        OA_CHECK(cost_read);
        auto before = m.unit[1];
        before.mana_current = std::bit_cast<float>(c.unit_mana);
        const auto changes = std::span(launch_changes).subspan(c.first_change, c.change_count);
        check_changes(m.unit[1], before, changes, launch_unit);
    }

    static int32_t keep(void* p, oa_ref32 behavior) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_keep);
        l.check_balance();
        OA_CHECK(call.arguments[0].buffer == launch_behavior && behavior == 97);
        return static_cast<int32_t>(call.result.offset);
    }

    static void send(void* p, uint32_t route, const ProjectileNotice& notice) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_send);
        OA_CHECK(route == call.arguments[0].offset && call.arguments[2].offset == 14);
        OA_CHECK(std::memcmp(&notice, launch_bytes[&l.c - launch_cases], 14) == 0);
    }

    static void rock(
        void* p,
        oa_ref32 script,
        const char* name,
        int32_t callback,
        int32_t now,
        int32_t count,
        int32_t a,
        int32_t b,
        int32_t third,
        int32_t fourth
    ) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_rock);
        l.check_balance();
        OA_CHECK(script == call.arguments[0].offset);
        OA_CHECK(std::strcmp(name, "RockUnit") == 0);
        const int32_t args[] = {callback, now, count, a, b, third, fourth};
        for (std::size_t i = 0; i < std::size(args); ++i)
            OA_CHECK(static_cast<uint32_t>(args[i]) == call.arguments[i + 2].offset);
    }

    explicit Launch(const LaunchCase& input) : c(input) {
        expected_calls.remaining = std::span(launch_calls).subspan(c.first_call, c.call_count);
        auto& u = m.unit[1];
        u.seat = 3;
        u.seat_byte = 2;
        u.flags = c.unit_flags;
        u.heading = c.unit_heading;
        u.script = 77;
        u.mana_current = std::bit_cast<float>(c.unit_mana);
        u.level_override = std::bit_cast<float>(c.unit_level);
        m.unit[2].flags = c.victim_flags;
        m.game->players[2].directplay_id = c.seat_route;
        m.game->sim_tick = c.game_tick;
        m.game->send_enable = c.game_enable;
        weapons[1].burst = c.weapon_burst;
        weapons[1].rock_unit = c.weapon_rock;
        weapons[1].mana_per_shot = std::bit_cast<float>(c.weapon_cost);
        slot.weapon = 1;
        slot.flags = c.slot_flags;
        slot.aim_a = c.slot_a;
        slot.aim_b = c.slot_b;
        pool.count = c.used;
        pool.shots[0].flags = c.shot_flags;
        shots.units = {m.unit, m.unit + 4};
        shots.weapons = {weapons, 2};
        shots.game = m.game.get();
        shots.pool = &pool;
        shots.calls.context = this;
        shots.calls.on_spawn = spawn;
        shots.calls.run_script = rock;
        m.world.shots = &shots;
        auto& calls = m.env.calls;
        calls.context = this;
        calls.weapon_target = target;
        calls.slot_position = position;
        walk.context = this;
        walk.record_at = resolve;
        shots.walk = &walk;
        calls.keep_shot = keep;
        calls.send_projectile = send;
    }
};

void check_launches() {
    for (const auto& c : launch_cases) {
        Launch l(c);
        const auto before = l.m.unit[1];
        const auto slot = l.slot;
        const auto shot = l.pool.shots[0];
        net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
        OA_CHECK(l.pool.count == (c.used_written ? c.used_after : c.used));
        OA_CHECK(l.cost_read == c.used_written);
        OA_CHECK(l.expected_calls.remaining.empty());
        const auto changes = std::span(launch_changes).subspan(c.first_change, c.change_count);
        for (const auto& change : changes)
            OA_CHECK(
                change.buffer == launch_unit || change.buffer == launch_slot ||
                change.buffer == launch_shot
            );
        check_changes(l.m.unit[1], before, changes, launch_unit);
        check_changes(l.slot, slot, changes, launch_slot);
        // Map the three pool references back to the corresponding case buffers.
        auto actual = l.pool.shots[0];
        if (actual.weapon == 1)
            actual.weapon = 0x3801ba00u;
        if (actual.owner == 2)
            actual.owner = 0x3801b200u;
        if (actual.target == 3)
            actual.target = 0x3801b600u;
        check_changes(actual, shot, changes, launch_shot);
    }
}

#ifndef _WIN32
void check_missing_inputs() {
    expect_named_end("weapon_damage", [] { not_implemented("weapon_damage"); });
    expect_named_end("unit definition", [] {
        Match m;
        m.unit[1].flags = 0x01000000;
        m.unit[1].def = 5;
        net_send_unit_death(m.env, m.unit[1], 9);
    });
    expect_named_end("unit window", [] {
        Match m;
        m.game->players[1].units_begin = 5;
        m.game->players[1].units_end = 5;
        sim_destroy_player_units(m.env, 1);
    });
    expect_named_end("player index", [] {
        Match m;
        sim_destroy_player_units(m.env, 11);
    });
    for (uint32_t seat : {0u, 12u}) {
        expect_named_end("unit seat", [seat] {
            Match m;
            m.unit[1].flags = 0x01000000;
            m.unit[1].seat = seat;
            net_send_unit_death(m.env, m.unit[1], 9);
        });
    }
    for (uint32_t missing : {0u, 2u}) {
        expect_named_end("slot weapon", [missing] {
            Launch l(launch_cases[0]);
            l.slot.weapon = missing;
            net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
        });
    }
    expect_named_end("slot_position", [] {
        Launch l(launch_cases[0]);
        l.m.env.calls.slot_position = nullptr;
        net_send_projectile(l.m.env, 97, l.m.unit[1], l.slot);
    });
}
#endif
} // namespace

int main() {
    check_names();
    check_cleanup();
    check_deaths();
    check_sweeps();
    check_hits();
    check_healing();
    check_mana();
    check_spell_pass();
    check_launches();
    check_hit_values();
#ifndef _WIN32
    check_missing_inputs();
#endif
    return oa::test::check_exit_status();
}
