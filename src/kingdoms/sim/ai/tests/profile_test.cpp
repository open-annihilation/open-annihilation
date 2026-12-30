// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Profile selection, script arguments, per-seat passes and missing services.

#include "oa/kingdoms/sim/ai.hpp"

#include "oa/test/check.hpp"
#include "oa/test/program_end.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdio>
#include <cstring>
#include <string_view>

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::oa_ref32;
using namespace oa::kingdoms::sim::ai::profile;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/sim/ai/tests/cases/profile_test.txt"
};

enum ProfileBuffer : int8_t { profile_match, profile_filename, profile_text };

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
    oa::test::Ref game{};
    /// Index into profile_calls.
    uint32_t first_call{};
    uint32_t call_count{};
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

using ProfileCall = oa::test::Call<ProfileCalled, 4>;

inline const auto& profile_cases = reference_file.cases<ProfileCase, 4>("profile");
inline const auto& profile_calls = reference_file.calls<ProfileCalled, 4, 32>("profile");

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

} // namespace

void check_knowledge();
void check_squads();

int main() {
    check_profile();
    check_knowledge();
    check_squads();
    oa::test::expect_not_implemented("sim_step_ai_seat", [] {
        oa::kingdoms::sim::ai::not_implemented("sim_step_ai_seat");
    });
    const auto missing = [](std::string_view name, auto member) {
        oa::test::expect_not_implemented(name, [=] {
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
    return oa::test::check_exit_status();
}
