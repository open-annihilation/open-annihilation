// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Profile selection, script arguments, per-seat passes and missing services.

#include "oa/kingdoms/sim/ai.hpp"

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

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using namespace oa::kingdoms::sim::ai::profile;

// Reference cases, generated: set gynmswkpqz, 4 cases. Do not edit by hand.
enum ProfileBuffer : int8_t { profile_match, profile_filename, profile_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProfileRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProfileCase {
    const char* name{};
    uint32_t match_mission{};
    uint32_t match_occupied0{};
    uint8_t match_status0{};
    uint32_t match_occupied1{};
    uint8_t match_status1{};
    uint32_t match_occupied2{};
    uint8_t match_status2{};
    uint32_t match_occupied3{};
    uint8_t match_status3{};
    uint32_t match_occupied9{};
    uint8_t match_status9{};
    uint32_t match_occupied10{};
    uint8_t match_status10{};
    ProfileRef game{};
    /// Index into profile_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProfileCase profile_cases[] = {
    {"mission profile",
     77u,
     1u,
     2u,
     0u,
     2u,
     1u,
     1u,
     2u,
     3u,
     256u,
     2u,
     1u,
     2u,
     {profile_match, 0},
     0,
     9},
    {"fallback profile",
     93u,
     0u,
     0u,
     2u,
     2u,
     1u,
     2u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     {profile_match, 0},
     9,
     10},
    {"both files missing",
     112u,
     0u,
     0u,
     0u,
     0u,
     0u,
     0u,
     1u,
     2u,
     1u,
     2u,
     0u,
     0u,
     {profile_match, 0},
     19,
     7},
    {"no computer seats",
     45u,
     1u,
     1u,
     1u,
     3u,
     0u,
     0u,
     0u,
     0u,
     0u,
     2u,
     1u,
     2u,
     {profile_match, 0},
     26,
     6},
};

enum ProfileCalled : uint8_t {
    profile_calls_path,
    profile_calls_load,
    profile_calls_clear,
    profile_calls_execute,
    profile_calls_release,
    profile_calls_weights,
    profile_calls_limits
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProfileCall {
    ProfileCalled called{};
    uint8_t argument_count{};
    ProfileRef arguments[4]{};
    ProfileRef result{};
};

inline constexpr ProfileCall profile_calls[] = {
    {profile_calls_path, 2, {{-1, 77}, {-1, 6}}, {profile_filename, 0}},
    {profile_calls_load, 2, {{profile_filename, 0}, {-2, 0}}, {profile_text, 0}},
    {profile_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {profile_calls_execute, 4, {{profile_text, 0}, {-1, 7}, {-2, 0}, {-1, 4294967295}}, {-1, 1}},
    {profile_calls_release, 1, {{profile_text, 0}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 0}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 0}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 9}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 9}}, {-1, 0}},
    {profile_calls_path, 2, {{-1, 93}, {-1, 6}}, {profile_filename, 0}},
    {profile_calls_load, 2, {{profile_filename, 0}, {-2, 0}}, {-1, 0}},
    {profile_calls_load, 2, {{-3, 0}, {-2, 0}}, {profile_text, 0}},
    {profile_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {profile_calls_execute, 4, {{profile_text, 0}, {-1, 4}, {-2, 0}, {-1, 4294967295}}, {-1, 0}},
    {profile_calls_release, 1, {{profile_text, 0}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 1}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 1}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 2}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 2}}, {-1, 0}},
    {profile_calls_path, 2, {{-1, 112}, {-1, 6}}, {-1, 0}},
    {profile_calls_load, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {profile_calls_load, 2, {{-3, 0}, {-2, 0}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 3}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 3}}, {-1, 0}},
    {profile_calls_weights, 1, {{-1, 9}}, {-1, 0}},
    {profile_calls_limits, 1, {{-1, 9}}, {-1, 0}},
    {profile_calls_path, 2, {{-1, 45}, {-1, 6}}, {-1, 0}},
    {profile_calls_load, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {profile_calls_load, 2, {{-3, 0}, {-2, 0}}, {profile_text, 0}},
    {profile_calls_clear, 1, {{-2, 0}}, {-1, 0}},
    {profile_calls_execute, 4, {{profile_text, 0}, {-1, 7}, {-2, 0}, {-1, 4294967295}}, {-1, 1}},
    {profile_calls_release, 1, {{profile_text, 0}}, {-1, 0}},
};
// End of reference cases gynmswkpqz.

/// Checks each service call as it happens. File bytes belong to the fixture.
struct ProfileRun {
    std::span<const ProfileCall> remaining;
    int32_t file_size{};
    const ProfileTokens* cleared{};
    char filename[32]{"ai\\mission.txt"};
    char text[7]{};

    /// Consumes one expected call, reporting any extra or out-of-order call.
    ProfileCall take(ProfileCalled called) {
        OA_CHECK(!remaining.empty());
        if (remaining.empty())
            return {};
        const auto call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.called == called);
        return call;
    }
};

/// Supplies the mission slot's path or an empty slot.
const char* mission_string(void* context, oa_ref32 mission, int32_t slot) {
    auto& run = *static_cast<ProfileRun*>(context);
    const auto call = run.take(profile_calls_path);
    OA_CHECK(mission == call.arguments[0].offset);
    OA_CHECK(slot == call.arguments[1].offset);
    return call.result.buffer == profile_filename ? run.filename : nullptr;
}

/// Checks which path was tried and supplies the file length separately from its bytes.
const char* load_file(void* context, const char* path, int32_t& size) {
    auto& run = *static_cast<ProfileRun*>(context);
    const auto call = run.take(profile_calls_load);
    if (call.arguments[0].buffer == profile_filename)
        OA_CHECK(path == run.filename);
    else if (call.arguments[0].buffer == -3)
        OA_CHECK(path && std::strcmp(path, "ai\\default.txt") == 0);
    else
        OA_CHECK(path == nullptr);
    if (call.result.buffer != profile_text) {
        size = -1;
        return nullptr;
    }
    size = run.file_size;
    return run.text;
}

/// Clears the substitution count for the next script.
void clear_tokens(void* context, ProfileTokens& tokens) {
    auto& run = *static_cast<ProfileRun*>(context);
    run.take(profile_calls_clear);
    tokens.count = 0;
    run.cleared = &tokens;
}

/// Checks the command mask, byte count and lifetime of the borrowed file.
uint32_t exec_script(
    void* context, const char* text, int32_t size, const ProfileTokens& tokens, uint32_t mask
) {
    auto& run = *static_cast<ProfileRun*>(context);
    const auto call = run.take(profile_calls_execute);
    OA_CHECK(text == run.text && call.arguments[0].buffer == profile_text);
    OA_CHECK(size == call.arguments[1].offset);
    OA_CHECK(&tokens == run.cleared && tokens.count == 0);
    OA_CHECK(mask == call.arguments[3].offset);
    run.cleared = nullptr;
    // The borrow ends here. The fixture keeps the storage for the next case.
    const auto release = run.take(profile_calls_release);
    OA_CHECK(release.arguments[0].buffer == profile_text);
    return static_cast<uint32_t>(call.result.offset);
}

/// Checks the seat index for the weight pass.
void apply_weights(void* context, uint32_t seat) {
    const auto call = static_cast<ProfileRun*>(context)->take(profile_calls_weights);
    OA_CHECK(seat == call.arguments[0].offset);
}

/// Checks the seat index for the limit pass.
void apply_limits(void* context, uint32_t seat) {
    const auto call = static_cast<ProfileRun*>(context)->take(profile_calls_limits);
    OA_CHECK(seat == call.arguments[0].offset);
}

/// Connects the profile to the case's file and command services.
ProfileHooks services(ProfileRun& run) {
    return {
        &run, mission_string, load_file, clear_tokens, exec_script, apply_weights, apply_limits
    };
}

/// Sets up the ten seats and the separate missing-player record.
void check_profile() {
    const auto names = not_implemented_routines();
    OA_CHECK(names.size() == 1 && names.front() == "ai_seed_patrol_offsets");
    OA_CHECK(land_grid_margin == 6);
    OA_CHECK(water_grid_margin == 9);
    for (const auto& c : profile_cases) {
        std::printf("%s\n", c.name);
        KingdomsGame game{};
        game.mission = c.match_mission;
        game.players[0].occupied = c.match_occupied0;
        game.players[0].status = c.match_status0;
        game.players[1].occupied = c.match_occupied1;
        game.players[1].status = c.match_status1;
        game.players[2].occupied = c.match_occupied2;
        game.players[2].status = c.match_status2;
        game.players[3].occupied = c.match_occupied3;
        game.players[3].status = c.match_status3;
        game.players[9].occupied = c.match_occupied9;
        game.players[9].status = c.match_status9;
        game.players[10].occupied = c.match_occupied10;
        game.players[10].status = c.match_status10;
        const auto before = game;
        ProfileRun run{
            std::span(profile_calls).subspan(c.first_call, c.call_count),
            std::string_view(c.name) == "fallback profile" ? 4 : 7
        };
        sim_load_default_ai(game, services(run));
        OA_CHECK(run.remaining.empty());
        OA_CHECK(std::memcmp(&game, &before, sizeof game) == 0);
    }
}

#ifndef _WIN32
/// Requires the missing service to stop play with its own name.
template <class Action>
void expect_named_end(std::string_view name, Action action) {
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

} // namespace

void check_knowledge();
void check_squads();

int main() {
    const auto profile = oa::kingdoms::sim::ai::profile::not_implemented_routines();
    const auto knowledge = oa::kingdoms::sim::ai::knowledge::not_implemented_routines();
    const auto squads = oa::kingdoms::sim::ai::squads::not_implemented_routines();
    std::printf("not implemented %zu\n", profile.size() + knowledge.size() + squads.size());
    check_profile();
    check_knowledge();
    check_squads();
#ifndef _WIN32
    expect_named_end("sim_step_ai_seat", [] {
        oa::kingdoms::sim::ai::not_implemented("sim_step_ai_seat");
    });
    const auto missing = [](std::string_view name, auto member) {
        expect_named_end(name, [=] {
            KingdomsGame game{};
            game.mission = 77;
            game.players[0].occupied = 1;
            game.players[0].status = 2;
            ProfileRun run{profile_calls, 7};
            auto hooks = services(run);
            hooks.*member = nullptr;
            sim_load_default_ai(game, hooks);
        });
    };
    missing("sim_mission_string", &ProfileHooks::mission_string);
    missing("vfs_load_file", &ProfileHooks::load_file);
    missing("console_clear_tokens", &ProfileHooks::clear_tokens);
    missing("console_exec_script", &ProfileHooks::exec_script);
    missing("sim_apply_weight_text", &ProfileHooks::apply_weights);
    missing("sim_apply_second_weight_text", &ProfileHooks::apply_limits);
#endif
    return oa::test::check_exit_status();
}
