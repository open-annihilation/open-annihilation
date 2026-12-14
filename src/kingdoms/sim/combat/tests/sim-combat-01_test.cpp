// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Deaths, hits, the monarch sweep, shot creation and unit-table cleanup.

#include "oa/kingdoms/sim/combat.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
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

struct Launch {
    Match m{};
    ShotEnv shots{};
    ShotPool pool{};
    KingdomsWeapon weapons[2]{};
    KingdomsWeaponSlot slot{};
    const LaunchCase& c;
    ExpectedCalls<LaunchCall> expected_calls{};
    bool charged{};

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

    static float cost(void* p, const KingdomsWeapon& weapon, const KingdomsUnit& unit) {
        auto& l = of(p);
        OA_CHECK(&unit == &l.m.unit[1] && &weapon == &l.weapons[1]);
        constexpr uint16_t firing = 0xf0;
        OA_CHECK((l.slot.flags & firing) == 0);
        return weapon.mana_per_shot / unit.level_override;
    }

    static void spend(void* p, float& mana, float amount) noexcept {
        auto& l = of(p);
        OA_CHECK(!l.charged);
        l.charged = true;
        if (amount <= mana)
            mana -= amount;
    }

    static int32_t keep(void* p, oa_ref32 behavior) {
        auto& l = of(p);
        const auto& call = l.expected_calls.take(launch_calls_keep);
        OA_CHECK(l.charged);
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
        OA_CHECK(l.charged);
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
        m.env.mana.context = this;
        m.env.mana.spend_if_covered = spend;
        auto& calls = m.env.calls;
        calls.context = this;
        calls.weapon_target = target;
        calls.slot_position = position;
        calls.shot_cost = cost;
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
        OA_CHECK(l.charged == c.used_written);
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
    check_launches();
    check_hit_values();
#ifndef _WIN32
    check_missing_inputs();
#endif
    return oa::test::check_exit_status();
}
