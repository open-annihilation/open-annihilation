// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Radar teardown, drag selection and the local seat's control groups.
#include "oa/kingdoms/ui/hud/playfield.hpp"

#include "oa/kingdoms/sim/core/walk.hpp"
#include "oa/kingdoms/sim/orders/command_dispatch.hpp"
#include "oa/kingdoms/sim/orders/seat_grids.hpp"
#include "oa/sim/selection_shared.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::hud;
namespace orders = oa::kingdoms::sim::orders;
namespace walk = oa::kingdoms::sim::core::walk;

// clang-format off
// Reference cases, generated: set mxwvmgwtrx, 3 cases. Do not edit by hand.
enum RadarBuffer : int8_t { radar_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarCase {
    const char* name{};
    RadarRef self{};
    uint32_t panel_archive{};
    uint32_t panel_blips[5]{};
    uint32_t panel_highlights[5]{};
    /// Index into radar_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarCase radar_cases[] = {
    {"loaded", {radar_panel, 0}, 2u, {287454020u, 2u, 3u, 4u, 5u}, {6u, 7u, 8u, 9u, 4275948731u}, 0, 29, 0, 2},
    {"no archive", {radar_panel, 0}, 0u, {9u, 8u, 7u, 6u, 5u}, {4u, 3u, 2u, 1u, 10u}, 29, 22, 2, 1},
    {"empty sequences", {radar_panel, 0}, 1u, {0u, 0u, 0u, 0u, 0u}, {0u, 0u, 0u, 0u, 0u}, 51, 13, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarChange radar_changes[] = {
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 99, 0x00},
    {radar_panel, 103, 0x00},
    {radar_panel, 104, 0x00},
    {radar_panel, 105, 0x00},
    {radar_panel, 106, 0x00},
    {radar_panel, 107, 0x00},
    {radar_panel, 111, 0x00},
    {radar_panel, 115, 0x00},
    {radar_panel, 119, 0x00},
    {radar_panel, 123, 0x00},
    {radar_panel, 127, 0x00},
    {radar_panel, 131, 0x00},
    {radar_panel, 135, 0x00},
    {radar_panel, 139, 0x00},
    {radar_panel, 140, 0x00},
    {radar_panel, 141, 0x00},
    {radar_panel, 142, 0x00},
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 103, 0x00},
    {radar_panel, 107, 0x00},
    {radar_panel, 111, 0x00},
    {radar_panel, 115, 0x00},
    {radar_panel, 119, 0x00},
    {radar_panel, 123, 0x00},
    {radar_panel, 127, 0x00},
    {radar_panel, 131, 0x00},
    {radar_panel, 135, 0x00},
    {radar_panel, 139, 0x00},
    {radar_panel, 87, 0x00},
    {radar_panel, 88, 0x00},
    {radar_panel, 89, 0x00},
    {radar_panel, 90, 0x00},
    {radar_panel, 91, 0x00},
    {radar_panel, 92, 0x00},
    {radar_panel, 93, 0x00},
    {radar_panel, 94, 0x00},
    {radar_panel, 95, 0x00},
    {radar_panel, 96, 0x00},
    {radar_panel, 97, 0x00},
    {radar_panel, 98, 0x00},
    {radar_panel, 99, 0x00},
};
enum RadarCalled : uint8_t { radar_calls_pictures, radar_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarCall {
    RadarCalled called{};
    uint8_t argument_count{};
    RadarRef arguments[1]{};
    RadarRef result{};
};
inline constexpr RadarCall radar_calls[] = {
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_free, 1, {{-1, 2}}, {-1, 0}},
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_pictures, 1, {{radar_panel, 0}}, {-1, 0}},
    {radar_calls_free, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases mxwvmgwtrx.
// Reference cases, generated: set knvpwjsmrp, 5 cases. Do not edit by hand.
enum GroupBuffer : int8_t { group_game, group_units };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GroupCase {
    const char* name{};
    int32_t number{};
    uint8_t game_seat{};
    GroupRef game_first{};
    GroupRef game_last{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_group0{};
    int32_t units_group1{};
    int32_t units_group2{};
    int32_t units_group3{};
    int32_t units_group4{};
    GroupRef match{};
    /// Index into group_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GroupCase group_cases[] = {
    {"replace", 7, 1u, {group_units, 312}, {group_units, 936}, 16777232u, 16777232u, 16777216u, 16777232u, 16777232u, 1, 7, 7, 4, 3, {group_game, 0}, 0, 3},
    {"held dead and other group", 7, 1u, {group_units, 312}, {group_units, 936}, 16777232u, 16781328u, 16u, 16777216u, 16777232u, 7, 7, 7, 3, 7, {group_game, 0}, 3, 0},
    {"zero", 0, 1u, {group_units, 312}, {group_units, 936}, 0u, 16777216u, 16777232u, 16777216u, 0u, 0, 0, 6, 8, 0, {group_game, 0}, 3, 2},
    {"last only", 9, 1u, {group_units, 936}, {group_units, 936}, 0u, 16777232u, 16777232u, 16777232u, 0u, 1, 1, 1, 1, 1, {group_game, 0}, 5, 1},
    {"empty", 7, 1u, {group_units, 936}, {group_units, 624}, 16777232u, 16777232u, 16777232u, 16777232u, 16777232u, 7, 7, 7, 7, 7, {group_game, 0}, 6, 0},
};
enum GroupCalled : uint8_t { group_calls_assign };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupCall {
    GroupCalled called{};
    uint8_t argument_count{};
    GroupRef arguments[2]{};
    GroupRef result{};
};
inline constexpr GroupCall group_calls[] = {
    {group_calls_assign, 2, {{group_units, 312}, {-1, 7}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 624}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 936}, {-1, 7}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 312}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 624}, {-1, 0}}, {-1, 0}},
    {group_calls_assign, 2, {{group_units, 936}, {-1, 9}}, {-1, 0}},
};
// End of reference cases knvpwjsmrp.
// Reference cases, generated: set jvtyytrymy, 13 cases. Do not edit by hand.
enum DragBuffer : int8_t { drag_game, drag_units, drag_gesture };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DragCase {
    const char* name{};
    DragRef input{};
    uint8_t game_seat{};
    DragRef game_first{};
    DragRef game_last{};
    DragRef game_pool{};
    DragRef game_end{};
    int32_t game_view_x{};
    int32_t game_view_y{};
    int32_t game_start[3]{};
    int32_t game_finish[3]{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    int32_t units_pos1[3]{};
    int32_t units_pos2[3]{};
    int32_t units_pos3[3]{};
    uint32_t units_remaining{};
    uint32_t units_follow{};
    DragRef units_carrier{};
    uint32_t gesture_flags{};
    DragRef match{};
    int32_t result{};
    /// Index into drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DragCase drag_cases[] = {
    {"both edges and last sound", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 16777248u, 16777248u, 16777248u, 16777248u, 16777248u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 2u, {drag_game, 0}, 1, 0, 2, 0, 2},
    {"replace quietly", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 16777264u, 16777248u, 16777248u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 1, 2, 4, 2, 1},
    {"toggle inside retain outside", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777264u, 16777248u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 5u, {drag_game, 0}, 1, 6, 2, 3, 1},
    {"toggle off", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777264u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 0, 8, 1, 4, 1},
    {"outside only", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 0u, 0u, 16777264u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 1, 9, 0, 5, 0},
    {"unfinished held and dead", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16781344u, 32u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 1056964608u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"following and disabled", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777216u, 16777248u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 1u, {-1, 0}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"passenger", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 16777216u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {drag_units, 1248}, 0u, {drag_game, 0}, 0, 9, 0, 5, 0},
    {"airbase", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 83886080u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {drag_units, 1248}, 0u, {drag_game, 0}, 1, 9, 1, 5, 2},
    {"unordered", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 2143363909u, 0u, {-1, 0}, 0u, {drag_game, 0}, 1, 10, 1, 7, 2},
    {"empty", {drag_gesture, 0}, 1u, {drag_units, 936}, {drag_units, 624}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777248u, 16777248u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 11, 0, 9, 0},
    {"one pixel outside", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777248u, 16777248u, 16777248u, 0u, {-262144, 0, 655360}, {0, -196608, 458752}, {458752, 327680, 1507328}, 0u, 0u, {-1, 0}, 0u, {drag_game, 0}, 0, 11, 0, 9, 0},
    {"toggle clears cycle marks", {drag_gesture, 0}, 1u, {drag_units, 312}, {drag_units, 936}, {drag_units, 0}, {drag_units, 1248}, -5, 4, {458752, 327680, 1441792}, {-196608, -196608, 524288}, 0u, 16777440u, 0u, 0u, 0u, {-196608, -196608, 524288}, {458752, 327680, 1441792}, {524288, 327680, 1441792}, 0u, 0u, {-1, 0}, 4u, {drag_game, 0}, 1, 11, 1, 9, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DragChange drag_changes[] = {
    {drag_units, 616, 0x30},
    {drag_units, 928, 0x30},
    {drag_units, 304, 0x20},
    {drag_units, 616, 0x30},
    {drag_units, 928, 0x30},
    {drag_units, 1240, 0x20},
    {drag_units, 616, 0x20},
    {drag_units, 928, 0x30},
    {drag_units, 616, 0x20},
    {drag_units, 616, 0x30},
    {drag_units, 616, 0x30},
    {drag_units, 616, 0x30},
};
enum DragCalled : uint8_t { drag_calls_refresh, drag_calls_sound };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DragCall {
    DragCalled called{};
    uint8_t argument_count{};
    DragRef arguments[2]{};
    DragRef result{};
};
inline constexpr DragCall drag_calls[] = {
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 624}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 312}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
    {drag_calls_sound, 2, {{drag_units, 312}, {-1, 15}}, {-1, 0}},
    {drag_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases jvtyytrymy.
// clang-format on

/// Applies the recorded changes to a copy, so every other byte must stay intact.
template <class T, class Change>
T changed(T before, std::span<const Change> changes, int8_t buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : changes) {
        OA_CHECK(change.buffer == buffer && change.offset < bytes.size());
        if (change.offset < bytes.size())
            bytes[change.offset] = static_cast<std::byte>(change.value);
    }
    return before;
}

/// Consumes one call, keeping unexpected calls visible as failed checks.
template <class Call>
Call take(std::span<const Call>& calls) {
    OA_CHECK(!calls.empty());
    if (calls.empty())
        return {};
    const auto call = calls.front();
    calls = calls.subspan(1);
    return call;
}

using Archives = std::array<std::unique_ptr<uint8_t[]>, 3>;

struct Pictures {
    Radar* receiver{};
    Radar initial{};
    Archives* archives{};
    std::span<const RadarCall> calls{};
};

void release_pictures(void* context, Radar& radar) {
    auto& pictures = *static_cast<Pictures*>(context);
    const auto call = take(pictures.calls);
    OA_CHECK(call.called == radar_calls_pictures && call.argument_count == 1);
    OA_CHECK(call.arguments[0].buffer == radar_panel && call.arguments[0].offset == 0);
    OA_CHECK(pictures.receiver == &radar);
    OA_CHECK(std::memcmp(&radar, &pictures.initial, sizeof(radar)) == 0);
    for (const auto& archive : *pictures.archives)
        OA_CHECK(archive != nullptr);
    radar.picture_surface = 0;
    radar.mapped_surface = 0;
    radar.final_surface = 0;
}

void check_radar() {
    for (const auto& c : radar_cases) {
        // Watch the adjacent radar as well as the last highlight.
        std::array<uint8_t, 286> bytes{};
        bytes.fill(0xa5);
        auto panels = std::bit_cast<std::array<Radar, 2>>(bytes);
        Radar& radar = panels.front();
        radar.archive = c.panel_archive;
        for (std::size_t i = 0; i < 5; ++i) {
            radar.blips[i] = c.panel_blips[i];
            radar.highlights[i] = c.panel_highlights[i];
        }
        const auto expected = changed(
            panels, std::span(radar_changes).subspan(c.first_change, c.change_count), radar_panel
        );
        Archives archives{};
        for (auto& archive : archives)
            archive = std::make_unique<uint8_t[]>(1);
        Pictures pictures{
            &radar, radar, &archives, std::span(radar_calls).subspan(c.first_call, c.call_count)
        };
        ui_hud_release_radar(radar, archives, {&pictures, release_pictures});
        OA_CHECK(std::memcmp(&panels, &expected, sizeof(panels)) == 0);
        for (std::size_t i = 0; i < archives.size(); ++i) {
            if (archives[i])
                continue;
            const auto call = take(pictures.calls);
            OA_CHECK(call.called == radar_calls_free && call.argument_count == 1);
            OA_CHECK(
                call.arguments[0].buffer == -1 &&
                call.arguments[0].offset == static_cast<int64_t>(i)
            );
        }
        OA_CHECK(pictures.calls.empty());
    }
}

#ifndef _WIN32
void check_missing_resource(bool missing_hook) {
    const pid_t child = fork();
    OA_CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        Radar radar{};
        RadarHooks hooks{};
        Archives archives{};
        if (!missing_hook) {
            hooks.release_pictures = [](void*, Radar&) {};
            radar.archive = 3;
        }
        ui_hud_release_radar(radar, archives, hooks);
        _exit(0);
    }
    int status{};
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

struct GroupAccess {
    static uint32_t flags(const KingdomsUnit& unit) noexcept { return unit.flags; }

    static int32_t squad(const KingdomsUnit& unit) noexcept {
        return static_cast<int32_t>(unit.squad_index);
    }
};

using Units = std::array<KingdomsUnit, 5>;
constexpr oa_ref32 pool_base = 4096;

/// Loads the local seat's inclusive unit window and the units on either side.
template <class Case>
void prepare(const Case& c, KingdomsGame& game, Units& units) {
    game.local_seat = c.game_seat;
    auto& player = game.players[game.local_seat];
    player.units_begin = pool_base + static_cast<oa_ref32>(c.game_first.offset);
    player.units_end = pool_base + static_cast<oa_ref32>(c.game_last.offset);
    units[0].flags = c.units_flags0;
    units[1].flags = c.units_flags1;
    units[2].flags = c.units_flags2;
    units[3].flags = c.units_flags3;
    units[4].flags = c.units_flags4;
}

void check_groups() {
    for (const auto& c : group_cases) {
        KingdomsGame game{};
        Units units{};
        prepare(c, game, units);
        units[0].squad_index = static_cast<uint32_t>(c.units_group0);
        units[1].squad_index = static_cast<uint32_t>(c.units_group1);
        units[2].squad_index = static_cast<uint32_t>(c.units_group2);
        units[3].squad_index = static_cast<uint32_t>(c.units_group3);
        units[4].squad_index = static_cast<uint32_t>(c.units_group4);
        const auto before = units;
        const auto& seat = game.players[game.local_seat];
        const auto first = (seat.units_begin - pool_base) / sizeof(KingdomsUnit);
        const auto last = (seat.units_end - pool_base) / sizeof(KingdomsUnit);
        auto calls = std::span(group_calls).subspan(c.first_call, c.call_count);
        oa::sim::selection_shared::assign_squad<KingdomsUnit, GroupAccess>(
            units.data() + first,
            first > last ? 0u : static_cast<uint32_t>(last - first + 1),
            c.number,
            orders::k_order_selected,
            [](const KingdomsUnit& unit) {
                return (unit.flags & OA_KINGDOMS_UNIT_ALIVE) != 0 &&
                       (unit.flags & orders::k_order_held) == 0;
            },
            [&](KingdomsUnit& unit, int32_t number) {
                const auto call = take(calls);
                OA_CHECK(call.called == group_calls_assign && call.argument_count == 2);
                OA_CHECK(call.arguments[0].buffer == group_units);
                OA_CHECK(call.arguments[0].offset == (&unit - units.data()) * 312);
                OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == number);
            }
        );
        OA_CHECK(calls.empty());
        OA_CHECK(std::memcmp(&units, &before, sizeof(units)) == 0);
    }
}

struct DragEvents {
    std::span<const DragCall> calls{};
    bool cleared{};
};

void play_sound(void* context, int32_t id, const char* cue, int32_t, int32_t) {
    auto& events = *static_cast<DragEvents*>(context);
    const auto call = take(events.calls);
    OA_CHECK(call.called == drag_calls_sound && call.argument_count == 2);
    OA_CHECK(call.arguments[0].buffer == drag_units && call.arguments[0].offset == id * 312);
    OA_CHECK(call.arguments[1].buffer == -1 && call.arguments[1].offset == 15);
    OA_CHECK(std::string_view(cue) == "select");
}

void set_position(KingdomsUnit& unit, const int32_t (&point)[3]) {
    unit.pos_x = point[0];
    unit.pos_y = point[1];
    unit.pos_z = point[2];
}

void check_drags() {
    static Units units{};
    walk::WalkHooks lookup{};
    lookup.record_at = [](oa_ref32 ref) -> void* {
        return &units.at((ref - pool_base) / sizeof(KingdomsUnit));
    };
    for (const auto& c : drag_cases) {
        KingdomsGame game{};
        units = {};
        prepare(c, game, units);
        game.unit_array_begin = pool_base + static_cast<oa_ref32>(c.game_pool.offset);
        game.unit_array_end = pool_base + static_cast<oa_ref32>(c.game_end.offset);
        game.view_x = c.game_view_x;
        game.view_y = c.game_view_y;
        game.drag_x0 = c.game_start[0];
        game.drag_z0 = c.game_start[1];
        game.drag_y0 = c.game_start[2];
        game.drag_x1 = c.game_finish[0];
        game.drag_z1 = c.game_finish[1];
        game.drag_y1 = c.game_finish[2];
        set_position(units[1], c.units_pos1);
        set_position(units[2], c.units_pos2);
        set_position(units[3], c.units_pos3);
        units[1].carrier = static_cast<oa_ref32>(c.units_carrier.offset / 312);
        units[1].occupy_follow = c.units_follow;
        units[1].build_remaining = std::bit_cast<float>(c.units_remaining);
        std::array<KingdomsUnitDef, 5> types{};
        for (uint32_t i = 0; i < units.size(); ++i) {
            units[i].def = i;
            types[i].sound_class = static_cast<int32_t>(i);
        }
        const auto expected = changed(
            units, std::span(drag_changes).subspan(c.first_change, c.change_count), drag_units
        );
        const auto before = game;
        DragEvents events{std::span(drag_calls).subspan(c.first_call, c.call_count)};
        orders::DispatchHooks desktop{};
        desktop.context = &events;
        desktop.refresh_selection = [](void* context) {
            const auto call = take(static_cast<DragEvents*>(context)->calls);
            OA_CHECK(call.called == drag_calls_refresh && call.argument_count == 0);
        };
        // The dispatcher clears the panel only when the drag returns zero.
        desktop.show_desktop = [](void* context) {
            static_cast<DragEvents*>(context)->cleared = true;
        };
        orders::OrderSoundHooks sounds{};
        sounds.context = &events;
        sounds.play_named_sound = play_sound;
        orders::IssueOrderHooks issue{};
        issue.envs.sound_hooks = &sounds;
        issue.envs.sound_override = -1;
        issue.envs.sound_voice = 1;
        orders::OrderCommandWorld world{};
        world.tables.units = units.data();
        world.tables.unit_count = static_cast<uint32_t>(units.size());
        world.tables.definitions = types.data();
        world.tables.definition_count = static_cast<uint32_t>(types.size());
        orders::OrderCommandHooks commands{};
        orders::UnitList collected{}, local{};
        uint32_t state{}, seed{};
        orders::DispatchEnv env{
            game,
            world,
            commands,
            issue,
            desktop,
            collected,
            local,
            state,
            seed,
            lookup,
            walk::clear_selected_units
        };
        orders::OrderGesture gesture{};
        gesture.flags = c.gesture_flags;
        orders::sim_issue_or_select(gesture, 0, env);
        OA_CHECK(static_cast<int32_t>(!events.cleared) == c.result);
        OA_CHECK(events.calls.empty());
        OA_CHECK(std::memcmp(&game, &before, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&units, &expected, sizeof(units)) == 0);
    }
}

} // namespace

int main() {
    check_radar();
#ifndef _WIN32
    check_missing_resource(true);
    check_missing_resource(false);
#endif
    check_groups();
    check_drags();
    return oa::test::check_exit_status();
}
