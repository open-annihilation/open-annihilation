// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Network profile lookup, option limits and the live settings copy.
#include "oa/kingdoms/netgame/lobby/settings.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms::netgame::lobby;

// Reference cases, generated: set nrjxvqzqnk, 10 cases. Do not edit by hand.
struct SetTypeCase {
    int32_t type{};
    int32_t profile{};
    int32_t live{};
    bool profile_written{};
    int32_t profile_after{};
    bool live_written{};
    int32_t live_after{};
};

inline constexpr SetTypeCase set_type_cases[] = {
    {(-2147483647 - 1), -91, 87, false, 0, true, (-2147483647 - 1)},
    {-1, -91, 87, false, 0, true, -1},
    {0, -91, 87, false, 0, true, 0},
    {1, -91, 87, true, 1, true, 1},
    {2, -91, 87, true, 2, true, 2},
    {3, -91, 87, true, 3, true, 3},
    {4, -91, 87, true, 4, true, 4},
    {5, -91, 87, false, 0, true, 5},
    {257, -91, 87, false, 0, true, 257},
    {2147483647, -91, 87, false, 0, true, 2147483647},
};

// End of reference cases nrjxvqzqnk.
// Reference cases, generated: set rkqkxjnxwx, 15 cases. Do not edit by hand.
enum LoadBuffer : int8_t { load_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadCase {
    LoadRef path{};
    LoadRef module_service{};
    int32_t connection{};
    int32_t players{};
    uint8_t player{};
    int32_t lock{};
    int32_t units{};
    int32_t tournament{};
    int32_t kingdom{};
    int32_t team{};
    uint16_t last{};
    uint8_t result{};
    bool connection_written{};
    int32_t connection_after{};
    bool players_written{};
    int32_t players_after{};
    bool player_written{};
    uint8_t player_after{};
    bool lock_written{};
    int32_t lock_after{};
    bool units_written{};
    int32_t units_after{};
    bool tournament_written{};
    int32_t tournament_after{};
    bool kingdom_written{};
    int32_t kingdom_after{};
    bool team_written{};
    int32_t team_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadCase load_cases[] = {
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     1,
     true,
     0,
     true,
     76u,
     true,
     0,
     true,
     20,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     0,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     2,
     true,
     0u,
     true,
     3,
     true,
     20,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     1,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     6,
     true,
     0u,
     true,
     1,
     true,
     500,
     true,
     1,
     true,
     4,
     true,
     5,
     true,
     0u,
     2,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     1,
     true,
     6,
     true,
     76u,
     true,
     1,
     true,
     500,
     true,
     -1,
     true,
     0,
     true,
     0,
     true,
     0u,
     3,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     0,
     true,
     0u,
     true,
     0,
     true,
     20,
     true,
     0,
     true,
     1,
     true,
     1,
     true,
     0u,
     5,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     0,
     true,
     0u,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     3,
     true,
     4,
     true,
     0u,
     7,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     1,
     true,
     5,
     true,
     76u,
     true,
     1,
     true,
     499,
     true,
     0,
     true,
     2,
     true,
     3,
     true,
     0u,
     9,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     3,
     true,
     0u,
     true,
     0,
     true,
     21,
     true,
     0,
     true,
     2,
     true,
     2,
     true,
     0u,
     11,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     4,
     true,
     0u,
     true,
     1,
     true,
     20,
     true,
     1,
     true,
     0,
     true,
     0,
     true,
     0u,
     13,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     0u,
     true,
     0,
     true,
     0,
     true,
     0u,
     true,
     0,
     true,
     500,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     15,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     6,
     true,
     0u,
     true,
     0,
     true,
     20,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     17,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     0u,
     true,
     0,
     true,
     3,
     true,
     0u,
     true,
     5,
     true,
     123,
     true,
     0,
     true,
     3,
     true,
     2,
     true,
     0u,
     18,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     0u,
     true,
     1,
     true,
     4,
     true,
     76u,
     true,
     3,
     true,
     99,
     true,
     0,
     true,
     4,
     true,
     4,
     true,
     0u,
     19,
     1},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     100u,
     true,
     0,
     true,
     2,
     true,
     0u,
     true,
     1,
     true,
     60,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     20,
     2},
    {{load_file, 0},
     {-1, 131088},
     39,
     39,
     73u,
     39,
     39,
     39,
     39,
     39,
     39u,
     1u,
     true,
     0,
     true,
     0,
     true,
     0u,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0,
     true,
     0u,
     22,
     2},
};

enum LoadCalled : uint8_t { load_calls_module, load_calls_read };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadCall {
    LoadCalled called{};
    uint8_t argument_count{};
    LoadRef arguments[3]{};
    LoadRef result{};
};

inline constexpr LoadCall load_calls[] = {
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 11}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 13}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 3}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 9}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 257}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 260}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 260}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
    {load_calls_module, 3, {{-1, 0}, {-2, 0}, {-1, 260}}, {-1, 259}},
    {load_calls_read, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases rkqkxjnxwx.
// Reference cases, generated: set rrtnnkywzr, 2 cases. Do not edit by hand.
enum ApplyBuffer : int8_t { apply_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplyCase {
    ApplyRef path{};
    int32_t loaded{};
    int32_t first{};
    int32_t limit{};
    uint16_t last{};
    int32_t live{};
    int32_t players{};
    uint16_t tail{};
    bool loaded_written{};
    int32_t loaded_after{};
    bool first_written{};
    int32_t first_after{};
    bool limit_written{};
    int32_t limit_after{};
    bool last_written{};
    uint16_t last_after{};
    bool live_written{};
    int32_t live_after{};
    bool players_written{};
    int32_t players_after{};
    bool tail_written{};
    uint16_t tail_after{};
    /// Index into apply_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplyCase apply_cases[] = {
    {{apply_file, 0}, -91, 0,     6, 0u,   -91, -91,  51966u, true, 1,  false, 0,
     false,           0,   false, 0, true, 0,   true, 6,      true, 0u, 0,     1},
    {{apply_file, 0}, -91, 0,     6, 0u,    -91, -91,   51966u, true, 0, false, 0, true, 0,
     false,           0,   false, 0, false, 0,   false, 0,      1,    1},
};

enum ApplyCalled : uint8_t { apply_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyCall {
    ApplyCalled called{};
    uint8_t argument_count{};
    ApplyRef arguments[1]{};
    ApplyRef result{};
};

inline constexpr ApplyCall apply_calls[] = {
    {apply_calls_load, 1, {{apply_file, 0}}, {-1, 305397761}},
    {apply_calls_load, 1, {{apply_file, 0}}, {-1, 305397760}},
};
// End of reference cases rrtnnkywzr.

/// Inputs supplied by the file services and the path seen by the reader.
struct ProfileCase {
    std::string file;
    std::string module;
    std::string read_path;
    int32_t players{};
    char player{};
    int32_t lock{};
    int32_t units{};
    int32_t tournament{};
    int32_t kingdom{};
    int32_t team{};
};

const ProfileCase profiles[] = {
    {"d:local", "", "d:local", 1, 'L', 0, 19, 0, -1, -1},
    {"x/file", "", "x/file", 2, '\0', 3, 20, 0, 0, 0},
    {"dir\\name", "", "dir\\name", 6, '\0', 0, 500, 1, 4, 5},
    {"room.cfg", "C:\\Game\\app", "C:\\Game\\room.cfg", 7, 'L', 2, 501, -1, 5, 6},
    {"net", "/opt/bin/game", "/opt/bin/net", -1, '\0', 0, -1, 0, 1, 1},
    {"solo", "", "solo", 0, '\0', 0, 0, 0, 3, 4},
    {"play", "app", "lay", 5, 'L', 1, 499, 0, 2, 3},
    {"slot.ini", "C:\\path/a", "C:\\path/slot.ini", 3, '\0', 0, 21, 0, 2, 2},
    {std::string(14, 'a'),
     "D:/" + std::string(250, 'g') + "/app",
     "D:/" + std::string(250, 'g') + "/aaaaaa",
     4,
     '\0',
     0,
     1,
     1,
     0,
     0},
    {std::string(20, 'b'),
     "C:/" + std::string(256, 'q') + "/",
     "C:/" + std::string(256, 'q') + "/",
     INT32_MIN,
     '\0',
     0,
     2147483647,
     0,
     256,
     256},
    {":" + std::string(278, 'x'),
     "",
     ":" + std::string(278, 'x'),
     2147483647,
     '\0',
     0,
     INT32_MIN,
     0,
     INT32_MIN,
     2147483647},
    {":" + std::string(279, 'y'), "", ":" + std::string(279, 'y'), 3, '\0', 5, 123, 0, 3, 2},
    {":" + std::string(280, 'z'), "", ":" + std::string(279, 'z'), 4, 'L', 3, 99, 0, 4, 4},
    {std::string(20, 'c') + "d",
     "C:/" + std::string(256, 'q') + "/",
     "C:/" + std::string(256, 'q') + "/",
     2,
     '\0',
     1,
     60,
     0,
     0,
     0},
    {std::string(20, 'e'),
     "C:/" + std::string(255, 'q') + "/",
     "C:/" + std::string(255, 'q') + "/e",
     1,
     '\0',
     0,
     0,
     0,
     0,
     0},
};
static_assert(std::size(profiles) == std::size(load_cases));

struct Files {
    const ProfileCase& input;
    std::vector<LoadCalled> calls{};
    std::string path{};
    bool fail{};

    static size_t module_path(void* context, std::span<char> buffer) {
        auto& files = *static_cast<Files*>(context);
        files.calls.push_back(load_calls_module);
        OA_CHECK(buffer.size() == 260);
        const size_t length = std::min(files.input.module.size(), buffer.size());
        std::copy_n(files.input.module.data(), length, buffer.data());
        return length;
    }

    static void read_profile(void* context, const char* path, FrontendMissionSetup& profile) {
        auto& files = *static_cast<Files*>(context);
        files.calls.push_back(load_calls_read);
        files.path = path;
        const FrontendMissionSetup clear{};
        OA_CHECK(std::memcmp(&profile, &clear, sizeof profile) == 0);
        const auto& input = files.input;
        profile.player_limit = input.players;
        profile.player_name[0] = input.player;
        profile.lock_options = input.lock;
        profile.max_units = input.units;
        profile.tournament = input.tournament;
        profile.kingdom = input.kingdom;
        profile.team = input.team;
        if (files.fail)
            throw std::runtime_error("profile read failed");
    }

    SettingsHooks hooks() { return {this, module_path, read_profile}; }
};

void check_profiles() {
    for (size_t i = 0; i < std::size(load_cases); ++i) {
        const auto& c = load_cases[i];
        Files files{profiles[i]};
        FrontendMissionSetup profile{};
        profile.from_service = c.connection;
        profile.player_limit = c.players;
        profile.player_name[0] = static_cast<char>(c.player);
        profile.lock_options = c.lock;
        profile.max_units = c.units;
        profile.tournament = c.tournament;
        profile.kingdom = c.kingdom;
        profile.team = c.team;
        profile.race_zh = static_cast<uint8_t>(c.last);
        profile.race_cr = static_cast<uint8_t>(c.last >> 8);
        OA_CHECK(
            net_load_and_clamp_settings(profile, files.input.file.c_str(), files.hooks()) ==
            c.result
        );
        OA_CHECK(files.path == files.input.read_path);
        OA_CHECK(files.calls.size() == c.call_count);
        for (size_t j = 0; j < files.calls.size() && j < c.call_count; ++j) {
            const auto& call = load_calls[c.first_call + j];
            OA_CHECK(files.calls[j] == call.called);
            if (call.called == load_calls_module) {
                OA_CHECK(call.argument_count == 3);
                OA_CHECK(call.arguments[2].offset == 260);
                OA_CHECK(call.result.offset == static_cast<int64_t>(files.input.module.size()));
            } else {
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == -2);
            }
        }
        FrontendMissionSetup expected{};
        expected.from_service = c.connection_after;
        expected.player_limit = c.players_after;
        expected.player_name[0] = static_cast<char>(c.player_after);
        expected.lock_options = c.lock_after;
        expected.max_units = c.units_after;
        expected.tournament = c.tournament_after;
        expected.kingdom = c.kingdom_after;
        expected.team = c.team_after;
        expected.race_zh = static_cast<uint8_t>(c.last_after);
        expected.race_cr = static_cast<uint8_t>(c.last_after >> 8);
        OA_CHECK(std::memcmp(&profile, &expected, sizeof profile) == 0);
    }
}

void check_apply() {
    for (const auto& c : apply_cases) {
        const auto& call = apply_calls[c.first_call];
        OA_CHECK(c.call_count == 1);
        OA_CHECK(call.called == apply_calls_load);
        OA_CHECK(call.arguments[0].buffer == c.path.buffer);
        OA_CHECK(call.arguments[0].offset == c.path.offset);
        const ProfileCase input{"s/room.cfg", "", "s/room.cfg", 6};
        Files files{input};
        files.fail = static_cast<uint8_t>(call.result.offset) == 0;
        FrontendMissionSetup profile{};
        profile.from_service = c.first;
        profile.player_limit = c.limit;
        profile.race_zh = static_cast<uint8_t>(c.last);
        profile.race_cr = static_cast<uint8_t>(c.last >> 8);
        FrontendMissionSetup live{};
        live.from_service = c.live;
        live.player_limit = c.players;
        live.race_zh = static_cast<uint8_t>(c.tail);
        live.race_cr = static_cast<uint8_t>(c.tail >> 8);
        int32_t loaded = c.loaded;
        net_apply_loaded_settings(profile, live, loaded, input.file.c_str(), files.hooks());
        OA_CHECK(files.calls == std::vector<LoadCalled>{load_calls_read});
        OA_CHECK(files.path == input.read_path);
        OA_CHECK(loaded == c.loaded_after);
        OA_CHECK(profile.from_service == (c.first_written ? c.first_after : c.first));
        OA_CHECK(profile.player_limit == (c.limit_written ? c.limit_after : c.limit));
        OA_CHECK(
            (profile.race_zh | (profile.race_cr << 8)) == (c.last_written ? c.last_after : c.last)
        );
        OA_CHECK(live.from_service == (c.live_written ? c.live_after : c.live));
        OA_CHECK(live.player_limit == (c.players_written ? c.players_after : c.players));
        OA_CHECK((live.race_zh | (live.race_cr << 8)) == (c.tail_written ? c.tail_after : c.tail));
        if (files.fail) {
            const FrontendMissionSetup clear{};
            OA_CHECK(std::memcmp(&profile, &clear, sizeof profile) == 0);
        } else {
            OA_CHECK(std::memcmp(&live, &profile, sizeof live) == 0);
        }
    }
}

void check_types() {
    for (const auto& c : set_type_cases) {
        FrontendMissionSetup profile{};
        FrontendMissionSetup live{};
        profile.from_service = c.profile;
        live.from_service = c.live;
        core_set_game_type(profile, live, c.type);
        OA_CHECK(profile.from_service == (c.profile_written ? c.profile_after : c.profile));
        OA_CHECK(live.from_service == c.live_after);
    }
}

} // namespace

int main() {
    check_profiles();
    check_apply();
    check_types();
    return oa::test::check_exit_status();
}
