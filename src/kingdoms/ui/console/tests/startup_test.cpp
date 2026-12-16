// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Match console startup, including the unit keys loaded just before it.
#include "oa/kingdoms/ui/console/startup.hpp"

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/services/commands.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::console;
namespace records = oa::kingdoms::netgame::records;

// clang-format off
// Reference cases, generated: set yzprwywsry, 2 cases. Do not edit by hand.
struct ProfilePlanCase {
    uint32_t line{};
    uint32_t active{};
    bool active_written{};
    uint32_t active_after{};
};
inline constexpr ProfilePlanCase profile_plan_cases[] = {
    {0u, 0u, true, 1u},
    {0u, 4294967295u, true, 1u},
};
// End of reference cases yzprwywsry.

// Reference cases, generated: set rtxprxxyzn, 1 case. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MatchListsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MatchListsCase {
    /// Index into match_lists_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MatchListsCase match_lists_cases[] = {
    {0, 5},
};
enum MatchListsCalled : uint8_t { match_lists_calls_traffic, match_lists_calls_register_list, match_lists_calls_fallback };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MatchListsCall {
    MatchListsCalled called{};
    uint8_t argument_count{};
    MatchListsRef arguments[2]{};
    MatchListsRef result{};
};
inline constexpr MatchListsCall match_lists_calls[] = {
    {match_lists_calls_traffic, 0, {}, {-1, 0}},
    {match_lists_calls_register_list, 1, {{-3, 0}}, {-1, 0}},
    {match_lists_calls_register_list, 1, {{-3, 0}}, {-1, 0}},
    {match_lists_calls_register_list, 1, {{-3, 0}}, {-1, 0}},
    {match_lists_calls_fallback, 2, {{-3, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases rtxprxxyzn.
// Reference cases, generated: set jmvnpryrys, 1 case. Do not edit by hand.
enum MatchCommandsBuffer : int8_t { match_commands_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MatchCommandsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MatchCommandsCase {
    uint32_t game_tick{};
    MatchCommandsRef match_ref{};
    uint32_t reset_tick{};
    uint32_t channel_in{};
    uint32_t channel_out{};
    uint32_t records_in{};
    uint32_t records_out{};
    uint32_t first_count{};
    uint32_t last_count{};
    uint32_t first_bytes{};
    uint32_t last_bytes{};
    uint32_t zero_count{};
    uint32_t zero_bytes{};
    uint32_t received_bytes{};
    uint32_t received_datagrams{};
    uint32_t sent_bytes{};
    uint32_t sent_datagrams{};
    uint32_t condensed_bytes{};
    bool reset_tick_written{};
    uint32_t reset_tick_after{};
    bool channel_in_written{};
    uint32_t channel_in_after{};
    bool channel_out_written{};
    uint32_t channel_out_after{};
    bool records_in_written{};
    uint32_t records_in_after{};
    bool records_out_written{};
    uint32_t records_out_after{};
    bool first_count_written{};
    uint32_t first_count_after{};
    bool last_count_written{};
    uint32_t last_count_after{};
    bool first_bytes_written{};
    uint32_t first_bytes_after{};
    bool last_bytes_written{};
    uint32_t last_bytes_after{};
    bool zero_count_written{};
    uint32_t zero_count_after{};
    bool zero_bytes_written{};
    uint32_t zero_bytes_after{};
    bool received_bytes_written{};
    uint32_t received_bytes_after{};
    bool received_datagrams_written{};
    uint32_t received_datagrams_after{};
    bool sent_bytes_written{};
    uint32_t sent_bytes_after{};
    bool sent_datagrams_written{};
    uint32_t sent_datagrams_after{};
    bool condensed_bytes_written{};
    uint32_t condensed_bytes_after{};
    /// Index into match_commands_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MatchCommandsCase match_commands_cases[] = {
    {3576809599u, {match_commands_game, 0}, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, true, 3576809599u, true, 0u, true, 0u, true, 0u, true, 0u, true, 0u, true, 0u, true, 0u, true, 0u, false, 0, false, 0, true, 0u, true, 0u, true, 0u, true, 0u, false, 0, 0, 115},
};
enum MatchCommandsCalled : uint8_t { match_commands_calls_install, match_commands_calls_fallback };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MatchCommandsCall {
    MatchCommandsCalled called{};
    uint8_t argument_count{};
    MatchCommandsRef arguments[3]{};
    MatchCommandsRef result{};
};
inline constexpr MatchCommandsCall match_commands_calls[] = {
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 2}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 1}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_install, 3, {{-3, 0}, {-3, 0}, {-1, 4}}, {-1, 0}},
    {match_commands_calls_fallback, 2, {{-3, 0}, {-1, 4}}, {-1, 0}},
};
// End of reference cases jmvnpryrys.
// clang-format on

/// Checks the sequence, including the fallback after all three lists.
void check_lists(const MatchListsCase& c) {
    const auto calls = std::span{match_lists_calls}.subspan(c.first_call, c.call_count);
    std::vector<MatchListsCalled> seen;
    std::vector<std::string_view> lists;
    uint32_t fallback{};
    oa::ui::services::register_match_commands(
        "NoShake",
        "ATM",
        "AI",
        [&] { seen.push_back(match_lists_calls_traffic); },
        [&](const char* first) {
            seen.push_back(match_lists_calls_register_list);
            lists.emplace_back(first);
        },
        [&](uint32_t mask) {
            seen.push_back(match_lists_calls_fallback);
            fallback = mask;
        }
    );
    OA_CHECK(std::ranges::equal(seen, calls, {}, std::identity{}, &MatchListsCall::called));
    OA_CHECK(lists.size() == 3 && lists[0] == "NoShake" && lists[1] == "ATM" && lists[2] == "AI");
    OA_CHECK(fallback == calls.back().arguments[1].offset);
}

constexpr std::string_view match_names[]{
    "NoShake",
    "Contour",
    "ScrollSpeed",
    "LeftClick",
    "RightClick",
    "Music",
    "MusicPlay",
    "MusicStop",
    "Shading",
    "AntiAlias",
    "Shadow",
    "SwitchAlt",
    "RCache",
    "Selectable",
    "Logo",
    "Clock",
    "NetStats",
    "BigBrother",
    "Kingdoms",
    "Drop",
    "ShootAll",
    "GiveMana",
    "ShareManaLimit",
    "ShareManaPct",
    "ShowRanges",
    "Compression",
    "BPS",
    "SFX",
    "Light",
    "LightRange",
    "fsr",
    "nameunit",
    "WackyWater",
    "WavyFog",
    "RollingFog",
    "FogColor",
    "vidmode",
    "showblood",
    "quit",
    "sing",
    "kenny",
    "showsrs",
    "dynamic",
    "rendertarget",
    "rendermin",
    "mcache",
    "fixcursor",
    "page",
    "p",
    "ATM",
    "Radar",
    "View",
    "LOS",
    "Mapping",
    "DoubleShot",
    "HalfShot",
    "NowISee",
    "MakePoster",
    "ManaMe",
    "AI",
    "Assert",
    "Assign",
    "AutoGates",
    "BurnAll",
    "BurnOne",
    "Control",
    "Damage",
    "DebugBreak",
    "DPrint",
    "Edge",
    "Feature",
    "Film",
    "FilmSpeed",
    "FogDebug",
    "Gods",
    "ILose",
    "Include",
    "IWin",
    "Kill",
    "LotsaBlood",
    "MaxFPS",
    "Mem",
    "MemDump",
    "Move",
    "NoMana",
    "PrintWeights",
    "Profile",
    "ProfileSearch",
    "ProfileIgnore",
    "Reload",
    "ReloadAIProfiles",
    "Save",
    "SeaLevel",
    "Search",
    "Senderror",
    "SingleStep",
    "TestMesgBoxes",
    "ToggleSteering",
    "ToggleStrategy",
    "ToggleAirTrafficCheck",
    "ToggleFogRender",
    "Tune",
    "Vet",
    "VetMul",
    "VetMax",
    "VTune",
    "refx",
    "reexp",
    "resoundclass",
    "buildlog",
    "nounitcolorkey",
    "lockupdates",
    "stats",
    "wind",
};

/// Checks the bindings owned by this console, including the unnamed fallback.
void check_handlers(const CommandTable& table) {
    OA_CHECK(table.handlers[44] == console_set_contour);
    OA_CHECK(table.handlers[45] == console_set_scroll_speed);
    OA_CHECK(table.handlers[54] == console_set_switch_alt);
    OA_CHECK(table.handlers[64] == console_give_mana);
    OA_CHECK(table.handlers[65] == console_set_share_mana_limit);
    OA_CHECK(table.handlers[66] == console_set_share_mana_pct);
    OA_CHECK(table.handlers[68] == console_toggle_compression);
    OA_CHECK(table.handlers[74] == console_name_unit);
    OA_CHECK(table.handlers[75] == console_set_wacky_water);
    OA_CHECK(table.handlers[83] == console_set_kenny);
    OA_CHECK(table.handlers[86] == console_set_render_target);
    OA_CHECK(table.handlers[87] == console_set_render_min);
    OA_CHECK(table.handlers[93] == console_set_view_seat);
    OA_CHECK(table.handlers[109] == console_debug_break);
    OA_CHECK(table.handlers[111] == console_set_edge);
    OA_CHECK(table.handlers[113] == console_set_film_directory);
    OA_CHECK(table.handlers[114] == console_set_film_speed);
    OA_CHECK(table.handlers[118] == console_include_debugdat);
    OA_CHECK(table.handlers[122] == console_set_max_fps);
    OA_CHECK(table.handlers[125] == console_move_point);
    OA_CHECK(table.handlers[127] == console_print_weights);
    OA_CHECK(table.handlers[128] == console_set_profile);
    OA_CHECK(table.handlers[130] == console_toggle_profile_ignore);
    OA_CHECK(table.handlers[136] == console_send_error);
    OA_CHECK(table.handlers[145] == console_set_vet_mul);
    OA_CHECK(table.handlers[146] == console_set_vet_max);
    OA_CHECK(table.handlers[152] == console_set_no_unit_color_key);
    OA_CHECK(table.handlers[153] == console_set_lock_updates);
    OA_CHECK(table.handlers[154] == console_set_stats);
    OA_CHECK(table.handlers[156] == console_spawn_or_run_debugdat);
}

/// Seeds both channels and the ends of the per-type tables.
void seed_traffic(oa::netgame::TrafficStats& traffic, const MatchCommandsCase& c) {
    traffic.reset_tick = c.reset_tick;
    traffic.channel_bytes[0] = c.channel_in;
    traffic.channel_bytes[1] = c.channel_out;
    traffic.channel_records[0] = c.records_in;
    traffic.channel_records[1] = c.records_out;
    traffic.record_count[1][0] = c.first_count;
    traffic.record_count[46][0] = c.last_count;
    traffic.record_bytes[1][0] = c.first_bytes;
    traffic.record_bytes[46][0] = c.last_bytes;
    traffic.record_count[0][0] = c.zero_count;
    traffic.record_bytes[0][0] = c.zero_bytes;
    traffic.received_bytes = c.received_bytes;
    traffic.received_datagrams = c.received_datagrams;
    traffic.sent_bytes = c.sent_bytes;
    traffic.sent_datagrams = c.sent_datagrams;
    traffic.condensed_bytes = c.condensed_bytes;
}

/// Checks the reset while leaving type zero and compressed bytes intact.
void check_traffic(const oa::netgame::TrafficStats& traffic, const MatchCommandsCase& c) {
    OA_CHECK(traffic.reset_tick == (c.reset_tick_written ? c.reset_tick_after : c.reset_tick));
    OA_CHECK(
        traffic.channel_bytes[0] == (c.channel_in_written ? c.channel_in_after : c.channel_in)
    );
    OA_CHECK(
        traffic.channel_bytes[1] == (c.channel_out_written ? c.channel_out_after : c.channel_out)
    );
    OA_CHECK(
        traffic.channel_records[0] == (c.records_in_written ? c.records_in_after : c.records_in)
    );
    OA_CHECK(
        traffic.channel_records[1] == (c.records_out_written ? c.records_out_after : c.records_out)
    );
    OA_CHECK(
        traffic.record_count[1][0] == (c.first_count_written ? c.first_count_after : c.first_count)
    );
    OA_CHECK(
        traffic.record_count[46][0] == (c.last_count_written ? c.last_count_after : c.last_count)
    );
    OA_CHECK(
        traffic.record_bytes[1][0] == (c.first_bytes_written ? c.first_bytes_after : c.first_bytes)
    );
    OA_CHECK(
        traffic.record_bytes[46][0] == (c.last_bytes_written ? c.last_bytes_after : c.last_bytes)
    );
    OA_CHECK(
        traffic.record_count[0][0] == (c.zero_count_written ? c.zero_count_after : c.zero_count)
    );
    OA_CHECK(
        traffic.record_bytes[0][0] == (c.zero_bytes_written ? c.zero_bytes_after : c.zero_bytes)
    );
    OA_CHECK(
        traffic.received_bytes ==
        (c.received_bytes_written ? c.received_bytes_after : c.received_bytes)
    );
    OA_CHECK(
        traffic.received_datagrams ==
        (c.received_datagrams_written ? c.received_datagrams_after : c.received_datagrams)
    );
    OA_CHECK(traffic.sent_bytes == (c.sent_bytes_written ? c.sent_bytes_after : c.sent_bytes));
    OA_CHECK(
        traffic.sent_datagrams ==
        (c.sent_datagrams_written ? c.sent_datagrams_after : c.sent_datagrams)
    );
    OA_CHECK(
        traffic.condensed_bytes ==
        (c.condensed_bytes_written ? c.condensed_bytes_after : c.condensed_bytes)
    );
}

/// Exercises a real lookup through the installed fallback for a missing file.
void check_fallback(CommandContext& state) {
    std::string path;
    state.hooks.context = &path;
    state.hooks.open = [](void* ctx, const char* file) -> oa_ref32 {
        *static_cast<std::string*>(ctx) = file;
        return 0;
    };
    CommandLine line{};
    console_tokenize_line(line, "foo");
    OA_CHECK(console_dispatch_command(state, line, 3) == 0 && path.empty());
    OA_CHECK(console_dispatch_command(state, line, 4) == 4 && path == "debugdat\\foo.txt");
    state.hooks = {};
}

/// Checks individual registrations in the sorted table by their name slots.
void check_commands(const MatchCommandsCase& c, const oa::AssetStore& store) {
    const auto calls = std::span{match_commands_calls}.subspan(c.first_call, c.call_count);
    KingdomsGame game{};
    game.sim_tick = c.game_tick;
    records::RecordSession session{game};
    MatchCommands commands{session};
    auto& table = commands.state.table;
    OA_CHECK(table.names.size() == 161 && table.handlers.size() == 160 && table.rows.size() == 161);
    UnitKeys keys{};
    register_unit_commands(table, keys, store);
    OA_CHECK(table.count == 44);
    const auto unit_rows = commands.rows;
    seed_traffic(session.traffic, c);
    core_register_startup_hooks(commands);
    check_traffic(session.traffic, c);
    OA_CHECK(game.sim_tick == c.game_tick);
    OA_CHECK(table.count == 158 && table.count == 44 + calls.size() - 1);
    OA_CHECK(calls.back().called == match_commands_calls_fallback);
    OA_CHECK(table.fallback == 157 && table.fallback_mask == calls.back().arguments[1].offset);
    std::array<bool, 158> seen{};
    for (auto row : table.rows.first(table.count)) {
        OA_CHECK(row.name && row.name <= 158);
        if (!row.name || row.name > 158)
            continue;
        OA_CHECK(!seen[row.name - 1]);
        seen[row.name - 1] = true;
        if (row.name <= 44) {
            const auto end = unit_rows.begin() + 44;
            const auto earlier = std::find_if(unit_rows.begin(), end, [&](CommandBinding before) {
                return before.name == row.name;
            });
            OA_CHECK(
                earlier != end && row.handler == earlier->handler && row.mask == earlier->mask
            );
            continue;
        }
        const size_t index = row.name - 45;
        const auto& call = calls[index];
        OA_CHECK(call.called == match_commands_calls_install && call.argument_count == 3);
        OA_CHECK(call.arguments[0].buffer == -3 && call.arguments[1].buffer == -3);
        OA_CHECK(table.names[row.name - 1] && table.names[row.name - 1] == match_names[index]);
        OA_CHECK(row.mask == call.arguments[2].offset);
        OA_CHECK(row.handler == (index < 48 ? 44 + index : 43 + index));
    }
    check_handlers(table);
    check_fallback(commands.state);
    register_profile_commands(commands);
    OA_CHECK(table.count == 161);
    for (const auto& row : profile_plan_cases) {
        commands.state.plan_matches = static_cast<int32_t>(row.active);
        CommandLine plan{};
        console_tokenize_line(plan, "plan");
        OA_CHECK(console_dispatch_command(commands.state, plan, 8) == 8);
        OA_CHECK(
            row.active_written &&
            static_cast<uint32_t>(commands.state.plan_matches) == row.active_after
        );
    }
}

} // namespace

int main() {
    const auto root = oa::test::make_scratch_directory("match-commands");
    const oa::AssetStore store(root);
    for (const auto& c : match_lists_cases)
        check_lists(c);
    for (const auto& c : match_commands_cases)
        check_commands(c, store);
    std::filesystem::remove(root);
    return oa::test::check_exit_status();
}
