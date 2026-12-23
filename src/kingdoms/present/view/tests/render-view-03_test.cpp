// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Project particles and units, pick features, capture tiled pictures and check display timers.
#include "oa/kingdoms/present/view/projection.hpp"

#include "oa/base/geometry/camera.hpp"
#include "oa/kingdoms/ui/frontend/messages.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"
#include "oa/ui/services/timers.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
#include <string_view>

namespace {
namespace services = oa::ui::services;

// Reference cases, generated: set xgyzzyvqpg, 2 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AddTimerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct AddTimerCase {
    const char* name{};
    int32_t interval{};
    int32_t argument{};
    int32_t callback{};
    int32_t last_interval{};
    int32_t last_remaining{};
    int32_t added{};
    int32_t delay0{};
    int32_t delay1{};
    int32_t delay2{};
    int32_t delay3{};
    int32_t delay4{};
    int32_t delay5{};
    int32_t delay6{};
    int32_t delay7{};
    int32_t delay8{};
    int32_t result{};
    bool last_interval_written{};
    int32_t last_interval_after{};
    bool last_remaining_written{};
    int32_t last_remaining_after{};
    bool added_written{};
    int32_t added_after{};
    /// Index into add_timer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr AddTimerCase add_timer_cases[] = {
    {"last free", 13, 0, 0, -1,   0,  9,    1,  2,    3,  4, 5, 6,
     7,           8,  9, 9, true, 13, true, 13, true, 10, 0, 2},
    {"full", 14, 0, 0,  13,    5, 10,    1, 2,     3, 4, 5, 6,
     7,      8,  9, -1, false, 0, false, 0, false, 0, 2, 2},
};

enum AddTimerCalled : uint8_t { add_timer_calls_clock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AddTimerCall {
    AddTimerCalled called{};
    uint8_t argument_count{};
    AddTimerRef arguments[1]{};
    AddTimerRef result{};
};

inline constexpr AddTimerCall add_timer_calls[] = {
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
    {add_timer_calls_clock, 0, {}, {-1, 0}},
};
// End of reference cases xgyzzyvqpg.

// Reference cases, generated: set kjrzxshxxt, 3 cases. Do not edit by hand.
struct RemoveTimerCase {
    int32_t index{};
    int32_t last_interval{};
    int32_t added{};
    int32_t result{};
    bool last_interval_written{};
    int32_t last_interval_after{};
    bool added_written{};
    int32_t added_after{};
};

inline constexpr RemoveTimerCase remove_timer_cases[] = {
    {-1, 13, 10, 0, false, 0, false, 0},
    {9, 13, 10, 1, true, -1, false, 0},
    {10, 13, 10, 0, false, 0, false, 0},
};
// End of reference cases kjrzxshxxt.

/// Check the final allocation and the poll even when all slots are taken.
void check_add() {
    for (const auto& c : add_timer_cases) {
        services::TimerTable table{};
        table.added = c.added;
        const int32_t delays[] = {
            c.delay0, c.delay1, c.delay2, c.delay3, c.delay4, c.delay5, c.delay6, c.delay7, c.delay8
        };
        for (size_t i = 0; i < std::size(delays); ++i)
            table.slots[i].remaining = delays[i];
        auto& last = table.slots[9];
        last.interval = c.last_interval;
        last.remaining = c.last_remaining;
        auto next = c.first_call;
        services::EngineClock clock{};
        clock.rate = 1000;
        clock.clock.context = &next;
        clock.clock.tick_ms = [](void* context) -> uint32_t {
            const auto index = (*static_cast<uint32_t*>(context))++;
            if (index >= std::size(add_timer_calls)) {
                OA_CHECK(false);
                return 0;
            }
            const auto& call = add_timer_calls[index];
            OA_CHECK(call.called == add_timer_calls_clock && call.argument_count == 0);
            return static_cast<uint32_t>(call.result.offset);
        };
        OA_CHECK(c.argument == 0 && c.callback == 0);
        OA_CHECK(services::timers_add(&table, &clock, c.interval, nullptr, nullptr) == c.result);
        OA_CHECK(next == c.first_call + c.call_count);
        OA_CHECK(
            last.interval == (c.last_interval_written ? c.last_interval_after : c.last_interval)
        );
        OA_CHECK(
            last.remaining == (c.last_remaining_written ? c.last_remaining_after : c.last_remaining)
        );
        OA_CHECK(table.added == (c.added_written ? c.added_after : c.added));
    }
}

void check_remove() {
    for (const auto& c : remove_timer_cases) {
        services::TimerTable table{};
        table.added = c.added;
        table.slots[9].interval = c.last_interval;
        OA_CHECK(static_cast<int32_t>(services::timers_remove(&table, c.index)) == c.result);
        OA_CHECK(
            table.slots[9].interval ==
            (c.last_interval_written ? c.last_interval_after : c.last_interval)
        );
        OA_CHECK(table.added == (c.added_written ? c.added_after : c.added));
    }
}

// Reference cases, generated: set jpnkgshnyx, 9 cases. Do not edit by hand.
enum CircleBuffer : int8_t { circle_item, circle_game, circle_seq, circle_frames };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CircleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CircleCase {
    CircleRef item_arg{};
    int32_t item_pos[3]{};
    CircleRef item_sequence{};
    int32_t item_remaining{};
    int32_t item_total{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    CircleRef seq_frame0{};
    CircleRef seq_frame1{};
    CircleRef seq_frame2{};
    CircleRef seq_frame3{};
    CircleRef seq_frame4{};
    CircleRef game_ref{};
    /// Index into circle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CircleCase circle_cases[] = {
    {{circle_item, 0},
     {655489, -131073, 687250},
     {circle_seq, 0},
     7,
     9,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     0,
     1},
    {{circle_item, 0},
     {2621569, 393215, 2325650},
     {circle_seq, 0},
     1,
     7,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     1,
     1},
    {{circle_item, 0},
     {589953, -262145, 621714},
     {circle_seq, 0},
     0,
     0,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     2,
     0},
    {{circle_item, 0},
     {2687105, 65535, 818322},
     {circle_seq, 0},
     0,
     0,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     2,
     0},
    {{circle_item, 0},
     {1310849, -1, 1277074},
     {circle_seq, 0},
     0,
     1073741824,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     2,
     1},
    {{circle_item, 0},
     {1245313, 262143, 1146002},
     {circle_seq, 0},
     8,
     8,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     3,
     1},
    {{circle_item, 0},
     {1245313, 262143, 1146002},
     {circle_seq, 0},
     -4,
     -10,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     4,
     1},
    {{circle_item, 0},
     {1245313, 262143, 1146002},
     {circle_seq, 0},
     11,
     12,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     5,
     1},
    {{circle_item, 0},
     {1245313, 262143, 1146002},
     {circle_seq, 0},
     268435456,
     1342177280,
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {circle_frames, 0},
     {circle_frames, 32},
     {circle_frames, 64},
     {circle_frames, 96},
     {circle_frames, 128},
     {circle_game, 0},
     6,
     1},
};

enum CircleCalled : uint8_t { circle_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CircleCall {
    CircleCalled called{};
    uint8_t argument_count{};
    CircleRef arguments[6]{};
    CircleRef result{};
};

inline constexpr CircleCall circle_calls[] = {
    {circle_calls_draw,
     6,
     {{circle_frames, 32}, {-1, 4294967293}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 128}, {-1, 27}, {-1, 26}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 32}, {-1, 7}, {-1, 13}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 0}, {-1, 6}, {-1, 9}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 96}, {-1, 6}, {-1, 9}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 0}, {-1, 6}, {-1, 9}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {circle_calls_draw,
     6,
     {{circle_frames, 0}, {-1, 6}, {-1, 9}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases jpnkgshnyx.

// Reference cases, generated: set mjrzqjznvs, 4 cases. Do not edit by hand.
enum DueBuffer : int8_t { due_item, due_game, due_seq, due_frames, due_plots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DueCase {
    DueRef item_arg{};
    int32_t item_pos[3]{};
    uint16_t item_index{};
    DueRef item_sequence{};
    uint32_t item_due{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint32_t game_tick{};
    int32_t game_tiles[2]{};
    DueRef game_plots{};
    uint16_t seq_count{};
    DueRef seq_frame0{};
    DueRef seq_frame1{};
    DueRef seq_frame2{};
    DueRef seq_frame3{};
    DueRef seq_frame4{};
    uint8_t plots_height{};
    DueRef game_ref{};
    /// Index into due_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into due_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DueCase due_cases[] = {
    {{due_item, 0},
     {65665, 1245183, 949394},
     2u,
     {due_seq, 0},
     2147483648u,
     {1, 2},
     {0, 0, 34, 30},
     2147483648u,
     {4, 4},
     {due_plots, 0},
     5u,
     {due_frames, 0},
     {due_frames, 32},
     {due_frames, 64},
     {due_frames, 96},
     {due_frames, 128},
     37u,
     {due_game, 0},
     0,
     3,
     0,
     1},
    {{due_item, 0},
     {1114241, 393215, 1539218},
     4u,
     {due_seq, 0},
     3u,
     {1, 2},
     {0, 0, 34, 30},
     4294967295u,
     {4, 4},
     {due_plots, 0},
     5u,
     {due_frames, 0},
     {due_frames, 32},
     {due_frames, 64},
     {due_frames, 96},
     {due_frames, 128},
     37u,
     {due_game, 0},
     3,
     3,
     1,
     1},
    {{due_item, 0},
     {327809, -1, 883858},
     1u,
     {due_seq, 0},
     2147483648u,
     {1, 2},
     {0, 0, 34, 30},
     2147483647u,
     {4, 4},
     {due_plots, 0},
     5u,
     {due_frames, 0},
     {due_frames, 32},
     {due_frames, 64},
     {due_frames, 96},
     {due_frames, 128},
     37u,
     {due_game, 0},
     6,
     0,
     2,
     0},
    {{due_item, 0},
     {3408001, 131071, 687250},
     3u,
     {due_seq, 0},
     0u,
     {1, 2},
     {0, 0, 34, 30},
     0u,
     {4, 4},
     {due_plots, 0},
     5u,
     {due_frames, 0},
     {due_frames, 32},
     {due_frames, 64},
     {due_frames, 96},
     {due_frames, 128},
     37u,
     {due_game, 0},
     6,
     4,
     2,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DueChange due_changes[] = {
    {due_item, 8, 0x00},
    {due_item, 9, 0x00},
    {due_item, 10, 0x05},
    {due_item, 8, 0x00},
    {due_item, 9, 0x00},
    {due_item, 10, 0x00},
    {due_item, 8, 0x00},
    {due_item, 9, 0x00},
    {due_item, 10, 0xff},
    {due_item, 11, 0xff},
};

enum DueCalled : uint8_t { due_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DueCall {
    DueCalled called{};
    uint8_t argument_count{};
    DueRef arguments[6]{};
    DueRef result{};
};

inline constexpr DueCall due_calls[] = {
    {due_calls_draw, 6, {{due_frames, 64}, {-1, 0}, {-1, 10}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {due_calls_draw,
     6,
     {{due_frames, 128}, {-1, 16}, {-1, 21}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases mjrzqjznvs.

// Reference cases, generated: set ttnnygthpg, 5 cases. Do not edit by hand.
enum FlameBuffer : int8_t { flame_item, flame_game, flame_seq, flame_frames };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FlameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FlameCase {
    FlameRef item_arg{};
    int32_t item_pos[3]{};
    uint16_t item_index{};
    FlameRef item_sequence{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    FlameRef seq_frame0{};
    FlameRef seq_frame1{};
    FlameRef seq_frame2{};
    FlameRef seq_frame3{};
    FlameRef seq_frame4{};
    FlameRef game_ref{};
    /// Index into flame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FlameCase flame_cases[] = {
    {{flame_item, 0},
     {655489, -131073, 687250},
     2u,
     {flame_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {flame_frames, 0},
     {flame_frames, 32},
     {flame_frames, 64},
     {flame_frames, 96},
     {flame_frames, 128},
     {flame_game, 0},
     0,
     1},
    {{flame_item, 0},
     {2621569, 393215, 2325650},
     4u,
     {flame_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {flame_frames, 0},
     {flame_frames, 32},
     {flame_frames, 64},
     {flame_frames, 96},
     {flame_frames, 128},
     {flame_game, 0},
     1,
     1},
    {{flame_item, 0},
     {589953, -262145, 621714},
     1u,
     {flame_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {flame_frames, 0},
     {flame_frames, 32},
     {flame_frames, 64},
     {flame_frames, 96},
     {flame_frames, 128},
     {flame_game, 0},
     2,
     0},
    {{flame_item, 0},
     {2687105, 65535, 818322},
     3u,
     {flame_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {flame_frames, 0},
     {flame_frames, 32},
     {flame_frames, 64},
     {flame_frames, 96},
     {flame_frames, 128},
     {flame_game, 0},
     2,
     0},
    {{flame_item, 0},
     {1179777, -393217, 1408146},
     1u,
     {-1, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {flame_frames, 0},
     {flame_frames, 32},
     {flame_frames, 64},
     {flame_frames, 96},
     {flame_frames, 128},
     {flame_game, 0},
     2,
     1},
};

enum FlameCalled : uint8_t { flame_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FlameCall {
    FlameCalled called{};
    uint8_t argument_count{};
    FlameRef arguments[6]{};
    FlameRef result{};
};

inline constexpr FlameCall flame_calls[] = {
    {flame_calls_draw,
     6,
     {{flame_frames, 64}, {-1, 4294967293}, {-1, 5}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {flame_calls_draw,
     6,
     {{flame_frames, 128}, {-1, 27}, {-1, 26}, {-1, 1}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {flame_calls_draw, 6, {{-1, 0}, {-1, 5}, {-1, 18}, {-1, 1}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ttnnygthpg.

// Reference cases, generated: set khhwzzzpsg, 5 cases. Do not edit by hand.
enum HailBuffer : int8_t { hail_item, hail_game, hail_seq, hail_frames };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HailRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HailCase {
    HailRef item_arg{};
    int32_t item_pos[3]{};
    uint16_t item_index{};
    HailRef item_sequence{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t seq_count{};
    HailRef seq_frame0{};
    HailRef seq_frame1{};
    HailRef seq_frame2{};
    HailRef seq_frame3{};
    HailRef seq_frame4{};
    HailRef game_ref{};
    /// Index into hail_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HailCase hail_cases[] = {
    {{hail_item, 0},
     {655489, -131073, 687250},
     2u,
     {hail_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {hail_frames, 0},
     {hail_frames, 32},
     {hail_frames, 64},
     {hail_frames, 96},
     {hail_frames, 128},
     {hail_game, 0},
     0,
     1},
    {{hail_item, 0},
     {2621569, 393215, 2325650},
     4u,
     {hail_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {hail_frames, 0},
     {hail_frames, 32},
     {hail_frames, 64},
     {hail_frames, 96},
     {hail_frames, 128},
     {hail_game, 0},
     1,
     1},
    {{hail_item, 0},
     {589953, -262145, 621714},
     1u,
     {hail_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {hail_frames, 0},
     {hail_frames, 32},
     {hail_frames, 64},
     {hail_frames, 96},
     {hail_frames, 128},
     {hail_game, 0},
     2,
     0},
    {{hail_item, 0},
     {2687105, 65535, 818322},
     3u,
     {hail_seq, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {hail_frames, 0},
     {hail_frames, 32},
     {hail_frames, 64},
     {hail_frames, 96},
     {hail_frames, 128},
     {hail_game, 0},
     2,
     0},
    {{hail_item, 0},
     {1179777, -393217, 1408146},
     1u,
     {-1, 0},
     {13, 7},
     {-3, 5, 27, 26},
     5u,
     {hail_frames, 0},
     {hail_frames, 32},
     {hail_frames, 64},
     {hail_frames, 96},
     {hail_frames, 128},
     {hail_game, 0},
     2,
     1},
};

enum HailCalled : uint8_t { hail_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HailCall {
    HailCalled called{};
    uint8_t argument_count{};
    HailRef arguments[6]{};
    HailRef result{};
};

inline constexpr HailCall hail_calls[] = {
    {hail_calls_draw,
     6,
     {{hail_frames, 64}, {-1, 4294967293}, {-1, 5}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_draw,
     6,
     {{hail_frames, 128}, {-1, 27}, {-1, 26}, {-1, 0}, {-1, 0}, {-1, 0}},
     {-1, 0}},
    {hail_calls_draw, 6, {{-1, 0}, {-1, 5}, {-1, 18}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases khhwzzzpsg.

// Reference cases, generated: set xrgrvwgmwr, 1 case. Do not edit by hand.
enum PanBuffer : int8_t {
    pan_game,
    pan_config,
    pan_match,
    pan_ui,
    pan_device,
    pan_table,
    pan_pixels,
    pan_row,
    pan_folder,
    pan_stem
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PanCase {
    PanRef folder_arg{};
    PanRef stem_arg{};
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t game_pause{};
    int32_t game_tiles[2]{};
    int32_t game_capture{};
    PanRef config_match{};
    PanRef config_ui{};
    uint8_t match_los{};
    uint8_t match_mapping{};
    uint8_t ui_clock{};
    int32_t ui_lines{};
    PanRef device_table{};
    uint16_t pixels_pattern[16]{};
    PanRef game_ref{};
    PanRef config_ref{};
    /// Index into pan_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pan_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PanCase pan_cases[] = {
    {{pan_folder, 0},
     {pan_stem, 0},
     5,
     3,
     17,
     17,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {pan_match, 0},
     {pan_ui, 0},
     1u,
     1u,
     1u,
     7,
     {pan_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {pan_game, 0},
     {pan_config, 0},
     0,
     2,
     0,
     108},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PanChange pan_changes[] = {
    {pan_game, 85720, 0x1f},
    {pan_game, 85724, 0x2f},
};

enum PanCalled : uint8_t {
    pan_calls_number,
    pan_calls_open,
    pan_calls_write,
    pan_calls_tell,
    pan_calls_sight,
    pan_calls_alloc,
    pan_calls_display,
    pan_calls_acquire,
    pan_calls_begin,
    pan_calls_lock,
    pan_calls_pass,
    pan_calls_read,
    pan_calls_unlock,
    pan_calls_end,
    pan_calls_move,
    pan_calls_list,
    pan_calls_draw,
    pan_calls_seek,
    pan_calls_close,
    pan_calls_release,
    pan_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PanCall {
    PanCalled called{};
    uint8_t argument_count{};
    PanRef arguments[6]{};
    PanRef result{};
};

inline constexpr PanCall pan_calls[] = {
    {pan_calls_number, 4, {{-2, 0}, {pan_folder, 0}, {pan_stem, 0}, {-3, 0}}, {-1, 0}},
    {pan_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {pan_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {pan_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {pan_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {pan_calls_sight, 0, {}, {-1, 0}},
    {pan_calls_alloc, 1, {{-1, 512}}, {pan_pixels, 0}},
    {pan_calls_alloc, 1, {{-1, 48}}, {pan_row, 0}},
    {pan_calls_display, 0, {}, {-1, 78}},
    {pan_calls_acquire, 1, {{-1, 78}}, {pan_device, 0}},
    {pan_calls_begin, 1, {{pan_device, 0}}, {-1, 0}},
    {pan_calls_lock, 1, {{pan_device, 0}}, {-1, 0}},
    {pan_calls_pass, 2, {{pan_device, 0}, {-1, 9}}, {-1, 0}},
    {pan_calls_move, 0, {}, {-1, 0}},
    {pan_calls_list, 0, {}, {-1, 0}},
    {pan_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {pan_calls_read,
     6,
     {{pan_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {pan_pixels, 0}},
     {-1, 0}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 886}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 834}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 782}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 730}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 678}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 626}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 574}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 522}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 470}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 418}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 366}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 314}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 262}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 210}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 158}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 106}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_move, 0, {}, {-1, 0}},
    {pan_calls_list, 0, {}, {-1, 0}},
    {pan_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {pan_calls_read,
     6,
     {{pan_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {pan_pixels, 0}},
     {-1, 0}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 934}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 882}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 830}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 778}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 726}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 674}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 622}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 570}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 518}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 466}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 414}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 362}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 310}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 258}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 206}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 154}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_move, 0, {}, {-1, 0}},
    {pan_calls_list, 0, {}, {-1, 0}},
    {pan_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {pan_calls_read,
     6,
     {{pan_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {pan_pixels, 0}},
     {-1, 0}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 54}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {pan_calls_move, 0, {}, {-1, 0}},
    {pan_calls_list, 0, {}, {-1, 0}},
    {pan_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {pan_calls_read,
     6,
     {{pan_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {pan_pixels, 0}},
     {-1, 0}},
    {pan_calls_seek, 3, {{-1, 17}, {-1, 102}, {-1, 0}}, {-1, 0}},
    {pan_calls_write, 4, {{pan_row, 0}, {-1, 1}, {-1, 3}, {-1, 17}}, {-1, 1}},
    {pan_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {pan_calls_move, 0, {}, {-1, 0}},
    {pan_calls_sight, 0, {}, {-1, 0}},
    {pan_calls_list, 0, {}, {-1, 0}},
    {pan_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {pan_calls_unlock, 1, {{pan_device, 0}}, {-1, 0}},
    {pan_calls_end, 1, {{pan_device, 0}}, {-1, 0}},
    {pan_calls_display, 0, {}, {-1, 78}},
    {pan_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {pan_calls_free, 1, {{pan_row, 0}}, {-1, 0}},
    {pan_calls_free, 1, {{pan_pixels, 0}}, {-1, 0}},
};
// End of reference cases xrgrvwgmwr.

// Reference cases, generated: set nkkgypnksy, 6 cases. Do not edit by hand.
enum PhotoBuffer : int8_t {
    photo_game,
    photo_config,
    photo_match,
    photo_ui,
    photo_device,
    photo_table,
    photo_pixels,
    photo_row,
    photo_folder,
    photo_stem
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PhotoRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PhotoCase {
    PhotoRef folder_arg{};
    PhotoRef stem_arg{};
    int32_t left{};
    int32_t top{};
    int32_t width{};
    int32_t height{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint16_t game_pause{};
    int32_t game_tiles[2]{};
    int32_t game_capture{};
    PhotoRef config_match{};
    PhotoRef config_ui{};
    uint8_t match_los{};
    uint8_t match_mapping{};
    uint8_t ui_clock{};
    int32_t ui_lines{};
    PhotoRef device_table{};
    uint16_t pixels_pattern[16]{};
    PhotoRef game_ref{};
    PhotoRef config_ref{};
    /// Index into photo_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into photo_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PhotoCase photo_cases[] = {
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     3,
     2,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     0,
     0,
     0,
     2},
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     3,
     2,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     0,
     2,
     2,
     32},
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     17,
     17,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     2,
     2,
     34,
     104},
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     5,
     3,
     {31, 47},
     {2, 6, 50, 60},
     6u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     4,
     2,
     138,
     34},
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     16,
     16,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     6,
     2,
     172,
     60},
    {{photo_folder, 0},
     {photo_stem, 0},
     5,
     3,
     2,
     1,
     {31, 47},
     {2, 6, 50, 60},
     7u,
     {1, 1},
     0,
     {photo_match, 0},
     {photo_ui, 0},
     1u,
     1u,
     1u,
     7,
     {photo_table, 0},
     {4660u,
      32767u,
      32768u,
      31u,
      992u,
      31744u,
      43685u,
      8067u,
      1023u,
      29777u,
      4985u,
      16026u,
      43981u,
      25476u,
      29596u,
      26607u},
     {photo_game, 0},
     {photo_config, 0},
     8,
     2,
     232,
     30},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PhotoChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PhotoChange photo_changes[] = {
    {photo_game, 85712, 0x05},
    {photo_game, 85716, 0x03},
    {photo_game, 85712, 0x05},
    {photo_game, 85716, 0x03},
    {photo_game, 85712, 0x03},
    {photo_game, 85716, 0x01},
    {photo_game, 85712, 0x05},
    {photo_game, 85716, 0x03},
    {photo_game, 85712, 0x05},
    {photo_game, 85716, 0x03},
};

enum PhotoCalled : uint8_t {
    photo_calls_number,
    photo_calls_open,
    photo_calls_write,
    photo_calls_tell,
    photo_calls_sight,
    photo_calls_alloc,
    photo_calls_display,
    photo_calls_acquire,
    photo_calls_begin,
    photo_calls_lock,
    photo_calls_pass,
    photo_calls_read,
    photo_calls_unlock,
    photo_calls_end,
    photo_calls_move,
    photo_calls_list,
    photo_calls_draw,
    photo_calls_seek,
    photo_calls_close,
    photo_calls_release,
    photo_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PhotoCall {
    PhotoCalled called{};
    uint8_t argument_count{};
    PhotoRef arguments[6]{};
    PhotoRef result{};
};

inline constexpr PhotoCall photo_calls[] = {
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_alloc, 1, {{-1, 512}}, {photo_pixels, 0}},
    {photo_calls_alloc, 1, {{-1, 48}}, {photo_row, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_acquire, 1, {{-1, 78}}, {photo_device, 0}},
    {photo_calls_begin, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_lock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_pass, 2, {{photo_device, 0}, {-1, 9}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 66}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 9}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 54}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 9}, {-1, 17}}, {-1, 1}},
    {photo_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 31}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {photo_calls_unlock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_end, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_row, 0}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_pixels, 0}}, {-1, 0}},
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_alloc, 1, {{-1, 512}}, {photo_pixels, 0}},
    {photo_calls_alloc, 1, {{-1, 48}}, {photo_row, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_acquire, 1, {{-1, 78}}, {photo_device, 0}},
    {photo_calls_begin, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_lock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_pass, 2, {{photo_device, 0}, {-1, 9}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 886}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 834}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 782}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 730}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 678}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 626}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 574}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 522}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 470}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 418}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 366}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 314}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 262}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 210}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 158}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 106}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_move, 3, {{-1, 21}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 934}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 882}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 830}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 778}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 726}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 674}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 622}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 570}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 518}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 466}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 414}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 362}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 310}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 258}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 206}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 154}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 0}, {-1, 17}}, {-1, 1}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 19}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_move, 3, {{-1, 21}, {-1, 19}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 31}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {photo_calls_unlock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_end, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_row, 0}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_pixels, 0}}, {-1, 0}},
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_alloc, 1, {{-1, 512}}, {photo_pixels, 0}},
    {photo_calls_alloc, 1, {{-1, 48}}, {photo_row, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_acquire, 1, {{-1, 78}}, {photo_device, 0}},
    {photo_calls_begin, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_lock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_pass, 2, {{photo_device, 0}, {-1, 9}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 86}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 15}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 70}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 15}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 54}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 15}, {-1, 17}}, {-1, 1}},
    {photo_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 31}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {photo_calls_unlock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_end, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_row, 0}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_pixels, 0}}, {-1, 0}},
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_alloc, 1, {{-1, 512}}, {photo_pixels, 0}},
    {photo_calls_alloc, 1, {{-1, 48}}, {photo_row, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_acquire, 1, {{-1, 78}}, {photo_device, 0}},
    {photo_calls_begin, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_lock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_pass, 2, {{photo_device, 0}, {-1, 9}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 774}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 726}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 678}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 630}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 582}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 534}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 486}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 438}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 390}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 342}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 294}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 246}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 198}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 150}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 102}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 54}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 48}, {-1, 17}}, {-1, 1}},
    {photo_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 31}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {photo_calls_unlock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_end, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_row, 0}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_pixels, 0}}, {-1, 0}},
    {photo_calls_number, 4, {{-2, 0}, {photo_folder, 0}, {photo_stem, 0}, {-3, 0}}, {-1, 0}},
    {photo_calls_open, 2, {{-2, 0}, {-3, 0}}, {-1, 17}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 14}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_write, 4, {{-2, 0}, {-1, 40}, {-1, 1}, {-1, 17}}, {-1, 1}},
    {photo_calls_tell, 1, {{-1, 17}}, {-1, 54}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_alloc, 1, {{-1, 512}}, {photo_pixels, 0}},
    {photo_calls_alloc, 1, {{-1, 48}}, {photo_row, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_acquire, 1, {{-1, 78}}, {photo_device, 0}},
    {photo_calls_begin, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_lock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_pass, 2, {{photo_device, 0}, {-1, 9}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 5}, {-1, 3}, {-1, 0}}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 0}}, {-1, 0}},
    {photo_calls_read,
     6,
     {{photo_device, 0}, {-1, 2}, {-1, 6}, {-1, 16}, {-1, 16}, {photo_pixels, 0}},
     {-1, 0}},
    {photo_calls_seek, 3, {{-1, 17}, {-1, 54}, {-1, 0}}, {-1, 0}},
    {photo_calls_write, 4, {{photo_row, 0}, {-1, 1}, {-1, 6}, {-1, 17}}, {-1, 1}},
    {photo_calls_close, 1, {{-1, 17}}, {-1, 0}},
    {photo_calls_move, 3, {{-1, 31}, {-1, 47}, {-1, 0}}, {-1, 0}},
    {photo_calls_sight, 0, {}, {-1, 0}},
    {photo_calls_list, 0, {}, {-1, 0}},
    {photo_calls_draw, 2, {{-1, 1}, {-1, 1}}, {-1, 0}},
    {photo_calls_unlock, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_end, 1, {{photo_device, 0}}, {-1, 0}},
    {photo_calls_display, 0, {}, {-1, 78}},
    {photo_calls_release, 1, {{-1, 78}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_row, 0}}, {-1, 0}},
    {photo_calls_free, 1, {{photo_pixels, 0}}, {-1, 0}},
};
// End of reference cases nkkgypnksy.

// Reference cases, generated: set trtrykrwhq, 25 cases. Do not edit by hand.
enum PickBuffer : int8_t { pick_mouse, pick_game, pick_radar, pick_plots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PickCase {
    PickRef mouse_arg{};
    int32_t mouse_x{};
    int32_t mouse_y{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    uint32_t game_flags{};
    int32_t game_limit[2]{};
    int32_t game_size[2]{};
    int32_t game_tiles[2]{};
    PickRef game_plots{};
    uint8_t game_sea{};
    uint16_t game_hover{};
    uint8_t radar_mode{};
    int32_t radar_origin[2]{};
    int32_t radar_pad[2]{};
    int32_t radar_span[2]{};
    uint16_t plots_id0{};
    uint16_t plots_id1{};
    uint16_t plots_id2{};
    uint16_t plots_id3{};
    uint16_t plots_id4{};
    uint16_t plots_id5{};
    uint16_t plots_id6{};
    uint16_t plots_id7{};
    uint16_t plots_id8{};
    uint16_t plots_id9{};
    uint16_t plots_id10{};
    uint16_t plots_id11{};
    uint16_t plots_id12{};
    uint16_t plots_id13{};
    uint16_t plots_id14{};
    uint16_t plots_id15{};
    PickRef game_ref{};
    /// Index into pick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PickCase pick_cases[] = {
    {{pick_mouse, 0},
     8,
     10,
     {9, 12},
     {8, 10, 34, 37},
     65545u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     0,
     6,
     0,
     1},
    {{pick_mouse, 0},
     34,
     37,
     {2, 3},
     {8, 10, 34, 37},
     259u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     6,
     8,
     1,
     1},
    {{pick_mouse, 0},
     35,
     38,
     {14, 15},
     {8, 10, 34, 37},
     7u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     14,
     8,
     2,
     1},
    {{pick_mouse, 0},
     7,
     9,
     {3, 5},
     {8, 10, 34, 37},
     6u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     22,
     6,
     3,
     1},
    {{pick_mouse, 0},
     11,
     19,
     {10, 15},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {258, 260},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     28,
     7,
     4,
     1},
    {{pick_mouse, 0},
     14,
     15,
     {0, 2},
     {8, 10, 34, 37},
     8u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     35,
     6,
     5,
     1},
    {{pick_mouse, 0},
     33,
     38,
     {0, 1},
     {8, 10, 34, 37},
     14u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     41,
     8,
     6,
     1},
    {{pick_mouse, 0},
     8,
     8,
     {9, 1},
     {8, 10, 34, 37},
     2u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     49,
     5,
     7,
     1},
    {{pick_mouse, 0},
     22,
     24,
     {1, 0},
     {8, 10, 34, 37},
     5u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     54,
     7,
     8,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {4, 7},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     61,
     5,
     9,
     1},
    {{pick_mouse, 0},
     40,
     15,
     {100, 4},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     66,
     6,
     10,
     1},
    {{pick_mouse, 0},
     58,
     11,
     {2147483647, 1},
     {8, 10, 34, 37},
     1u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     72,
     5,
     11,
     1},
    {{pick_mouse, 0},
     18,
     15,
     {3, 0},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     77,
     7,
     12,
     1},
    {{pick_mouse, 0},
     13,
     16,
     {0, 0},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     84,
     5,
     13,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     9u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     89,
     7,
     14,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     96,
     5,
     15,
     1},
    {{pick_mouse, 0},
     12,
     13,
     {9, 12},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     101,
     5,
     16,
     1},
    {{pick_mouse, 0},
     14,
     15,
     {9, 12},
     {8, 10, 34, 37},
     7u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     1u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     106,
     6,
     17,
     1},
    {{pick_mouse, 0},
     10,
     36,
     {9, 12},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     112,
     7,
     18,
     1},
    {{pick_mouse, 0},
     21,
     23,
     {9, 12},
     {8, 10, 34, 37},
     0u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     119,
     8,
     19,
     1},
    {{pick_mouse, 0},
     12,
     11,
     {9, 12},
     {8, 10, 34, 37},
     7u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     127,
     7,
     20,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     1u,
     {47, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     134,
     5,
     21,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     1u,
     {-1, 43},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     139,
     5,
     22,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     1u,
     {47, -1},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     144,
     5,
     23,
     1},
    {{pick_mouse, 0},
     13,
     14,
     {9, 12},
     {8, 10, 34, 37},
     1u,
     {-1, -1},
     {112, 112},
     {4, 4},
     {pick_plots, 0},
     6u,
     93u,
     0u,
     {11, 10},
     {2, 4},
     {9, 10},
     300u,
     301u,
     302u,
     303u,
     304u,
     305u,
     306u,
     307u,
     308u,
     309u,
     310u,
     311u,
     312u,
     313u,
     314u,
     315u,
     {pick_game, 0},
     149,
     5,
     24,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PickChange pick_changes[] = {
    {pick_game, 95766, 0x09}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x0f},
    {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x0e},
    {pick_game, 95736, 0x01}, {pick_game, 95738, 0x02}, {pick_game, 95766, 0x1c},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x21}, {pick_game, 95782, 0x35},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x06}, {pick_game, 95736, 0x02},
    {pick_game, 95738, 0x02}, {pick_game, 95766, 0x28}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x2d}, {pick_game, 95782, 0x36}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x00}, {pick_game, 95766, 0x03}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x08}, {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x00}, {pick_game, 95738, 0x01}, {pick_game, 95766, 0x0d},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x1b}, {pick_game, 95782, 0x30},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x06}, {pick_game, 95766, 0x06},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x0a}, {pick_game, 95782, 0x2c},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x0e}, {pick_game, 95736, 0x02},
    {pick_game, 95738, 0x02}, {pick_game, 95766, 0x2f}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x2e}, {pick_game, 95782, 0x36}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x0d}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x03},
    {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05},
    {pick_game, 95738, 0x01}, {pick_game, 95766, 0x0f}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x11}, {pick_game, 95782, 0x30}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x06}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x03},
    {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05},
    {pick_game, 95736, 0x06}, {pick_game, 95766, 0x6f}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x0c}, {pick_game, 95782, 0xff}, {pick_game, 95783, 0xff},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x05}, {pick_game, 95782, 0x2c},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x00}, {pick_game, 95736, 0x01},
    {pick_game, 95766, 0x1a}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x07},
    {pick_game, 95782, 0x2d}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x0b}, {pick_game, 95782, 0x2c},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05}, {pick_game, 95738, 0x01},
    {pick_game, 95766, 0x0e}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x13},
    {pick_game, 95782, 0x30}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x0e},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x03}, {pick_game, 95782, 0x2c},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x03}, {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x05}, {pick_game, 95766, 0x05}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x07}, {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x05}, {pick_game, 95738, 0x02}, {pick_game, 95766, 0x0b},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x29}, {pick_game, 95782, 0x34},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x06}, {pick_game, 95736, 0x02},
    {pick_game, 95738, 0x02}, {pick_game, 95766, 0x29}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x29}, {pick_game, 95782, 0x36}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x05}, {pick_game, 95738, 0x01}, {pick_game, 95766, 0x0d},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x10}, {pick_game, 95782, 0x30},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x06}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x03}, {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x05}, {pick_game, 95770, 0x06}, {pick_game, 95774, 0x03},
    {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05},
    {pick_game, 95770, 0x06}, {pick_game, 95774, 0x03}, {pick_game, 95782, 0x2c},
    {pick_game, 95783, 0x01}, {pick_game, 95795, 0x05}, {pick_game, 95770, 0x06},
    {pick_game, 95774, 0x03}, {pick_game, 95782, 0x2c}, {pick_game, 95783, 0x01},
    {pick_game, 95795, 0x05},
};

enum PickCalled : uint8_t { pick_calls_radar };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PickCall {
    PickCalled called{};
    uint8_t argument_count{};
    PickRef arguments[1]{};
    PickRef result{};
};

inline constexpr PickCall pick_calls[] = {
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}}, {pick_calls_radar, 0, {}, {pick_radar, 0}},
    {pick_calls_radar, 0, {}, {pick_radar, 0}},
};
// End of reference cases trtrykrwhq.

// Reference cases, generated: set gsvhkqzrwk, 29 cases. Do not edit by hand.
enum QuadBuffer : int8_t { quad_unit, quad_mouse, quad_def, quad_game, quad_plots, quad_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct QuadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct QuadCase {
    QuadRef unit_arg{};
    QuadRef mouse_arg{};
    int32_t unit_pos[3]{};
    uint16_t unit_angles[3]{};
    QuadRef unit_def{};
    uint8_t unit_bits{};
    int32_t mouse_x{};
    int32_t mouse_y{};
    uint32_t def_unitname{};
    QuadRef def_name{};
    uint32_t def_length{};
    uint32_t def_model{};
    int32_t def_extent{};
    int32_t game_view[2]{};
    int32_t game_point[3]{};
    QuadRef game_plots{};
    int32_t game_tiles[2]{};
    uint16_t plots_marks{};
    uint32_t text_text{};
    uint8_t text_owned{};
    QuadRef game_ref{};
    uint32_t result{};
    /// Index into quad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into quad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr QuadCase quad_cases[] = {
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     0u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     0,
     5,
     0,
     5},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {quad_text, 1},
     3u,
     0u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8192u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     5,
     5,
     5,
     5},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     2u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8192u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     0,
     10,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {-65407, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8192u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     0,
     11,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     0u,
     6,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     10,
     0,
     12,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     0u,
     7,
     10,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     10,
     0,
     13,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     0u,
     16,
     20,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     0,
     14,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 16384u, 0u},
     {quad_def, 0},
     0u,
     16,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     10,
     0,
     15,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 16384u, 0u},
     {quad_def, 0},
     0u,
     11,
     22,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     10,
     0,
     16,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {2000u, 3000u, 4000u},
     {quad_def, 0},
     0u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     0,
     17,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     12,
     13,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     4096u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     0,
     18,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     0u,
     7,
     18,
     1953066613u,
     {-1, 0},
     0u,
     0u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     10,
     5,
     19,
     5},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     9,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     15,
     0,
     24,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     10,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     25,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     19,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     26,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     20,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     15,
     0,
     27,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     7,
     11,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     28,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     15,
     18,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     29,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     17,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     15,
     0,
     30,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     12,
     18,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     31,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     14,
     15,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     32,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     11,
     13,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     33,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {-2146041856, 458753, -2145976320},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     11,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {32781, 32775},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     0u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     34,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     1u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     35,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     1u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8193u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     36,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     3u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8192u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     37,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     5u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     8192u,
     7629921u,
     255u,
     {quad_game, 0},
     0u,
     15,
     0,
     38,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     4096u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     39,
     1},
    {{quad_unit, 0},
     {quad_mouse, 0},
     {1441921, 458751, 1539218},
     {0u, 0u, 0u},
     {quad_def, 0},
     4u,
     9,
     14,
     1953066613u,
     {-1, 0},
     0u,
     41u,
     -19,
     {13, 7},
     {129, 131071, 31890},
     {quad_plots, 0},
     {1, 1},
     16384u,
     7629921u,
     255u,
     {quad_game, 0},
     1u,
     15,
     0,
     40,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct QuadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr QuadChange quad_changes[] = {
    {quad_def, 330, 0xef},
    {quad_def, 331, 0x00},
    {quad_def, 332, 0x00},
    {quad_def, 333, 0x00},
    {quad_def, 672, 0x29},
    {quad_def, 330, 0xef},
    {quad_def, 331, 0x00},
    {quad_def, 332, 0x00},
    {quad_def, 333, 0x00},
    {quad_def, 672, 0x29},
    {quad_def, 330, 0xef},
    {quad_def, 331, 0x00},
    {quad_def, 332, 0x00},
    {quad_def, 333, 0x00},
    {quad_def, 672, 0x29},
};

enum QuadCalled : uint8_t {
    quad_calls_prepare,
    quad_calls_load,
    quad_calls_cached,
    quad_calls_extent,
    quad_calls_bounds
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct QuadCall {
    QuadCalled called{};
    uint8_t argument_count{};
    QuadRef arguments[4]{};
    QuadRef result{};
};

inline constexpr QuadCall quad_calls[] = {
    {quad_calls_prepare, 0, {}, {-1, 0}},
    {quad_calls_load, 1, {{quad_def, 32}}, {-1, 41}},
    {quad_calls_cached, 1, {{quad_def, 0}}, {-1, 41}},
    {quad_calls_extent, 1, {{-1, 41}}, {-1, 239}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_prepare, 0, {}, {-1, 0}},
    {quad_calls_load, 1, {{quad_text, 1}}, {-1, 41}},
    {quad_calls_cached, 1, {{quad_def, 0}}, {-1, 41}},
    {quad_calls_extent, 1, {{-1, 41}}, {-1, 239}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_prepare, 0, {}, {-1, 0}},
    {quad_calls_load, 1, {{quad_def, 32}}, {-1, 41}},
    {quad_calls_cached, 1, {{quad_def, 0}}, {-1, 41}},
    {quad_calls_extent, 1, {{-1, 41}}, {-1, 239}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {quad_calls_bounds, 4, {{-1, 41}, {-2, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases gsvhkqzrwk.

// Reference cases, generated: set gvnxxqgjzj, 8 cases. Do not edit by hand.
enum SplashBuffer : int8_t { splash_item, splash_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SplashRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SplashCase {
    SplashRef item_arg{};
    int32_t item_pos[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    SplashRef game_ref{};
    uint8_t result{};
    /// Index into splash_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SplashCase splash_cases[] = {
    {{splash_item, 0},
     {655489, -131073, 687250},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     1u,
     0,
     5},
    {{splash_item, 0},
     {2621569, 393215, 2325650},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     1u,
     5,
     2},
    {{splash_item, 0},
     {589953, -262145, 621714},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     0u,
     7,
     5},
    {{splash_item, 0},
     {2687105, 65535, 818322},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     0u,
     12,
     2},
    {{splash_item, 0},
     {655489, 131071, 752786},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     0u,
     14,
     5},
    {{splash_item, 0},
     {2097281, 458751, 2456722},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     0u,
     19,
     2},
    {{splash_item, 0},
     {917633, 262143, 1211538},
     {13, 7},
     {-3, 5, 27, 26},
     {splash_game, 0},
     1u,
     21,
     2},
    {{splash_item, 0},
     {-262015, 524287, 31890},
     {2147483647, (-2147483647 - 1)},
     {-3, 5, 27, 26},
     {splash_game, 0},
     0u,
     23,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SplashChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SplashChange splash_changes[] = {
    {splash_item, 0, 0xfd}, {splash_item, 1, 0xff}, {splash_item, 2, 0xff}, {splash_item, 3, 0xff},
    {splash_item, 4, 0x05}, {splash_item, 0, 0x1b}, {splash_item, 4, 0x1a}, {splash_item, 0, 0xfc},
    {splash_item, 1, 0xff}, {splash_item, 2, 0xff}, {splash_item, 3, 0xff}, {splash_item, 4, 0x05},
    {splash_item, 0, 0x1c}, {splash_item, 4, 0x05}, {splash_item, 0, 0xfd}, {splash_item, 1, 0xff},
    {splash_item, 2, 0xff}, {splash_item, 3, 0xff}, {splash_item, 4, 0x04}, {splash_item, 0, 0x13},
    {splash_item, 4, 0x1b}, {splash_item, 0, 0x01}, {splash_item, 4, 0x0a}, {splash_item, 0, 0xfd},
    {splash_item, 1, 0xff}, {splash_item, 2, 0xff}, {splash_item, 3, 0x7f}, {splash_item, 4, 0xfd},
    {splash_item, 5, 0xff}, {splash_item, 6, 0xff}, {splash_item, 7, 0x7f},
};
// End of reference cases gvnxxqgjzj.

// Reference cases, generated: set zrxkxjzwxs, 8 cases. Do not edit by hand.
enum SprayBuffer : int8_t { spray_item, spray_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SprayRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SprayCase {
    SprayRef item_arg{};
    int32_t item_pos[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    SprayRef game_ref{};
    uint8_t result{};
    /// Index into spray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SprayCase spray_cases[] = {
    {{spray_item, 0},
     {655489, -131073, 687250},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     1u,
     0,
     5},
    {{spray_item, 0},
     {2621569, 393215, 2325650},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     1u,
     5,
     2},
    {{spray_item, 0},
     {589953, -262145, 621714},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     0u,
     7,
     5},
    {{spray_item, 0},
     {2687105, 65535, 818322},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     0u,
     12,
     2},
    {{spray_item, 0},
     {655489, 131071, 752786},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     0u,
     14,
     5},
    {{spray_item, 0},
     {2097281, 458751, 2456722},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     0u,
     19,
     2},
    {{spray_item, 0},
     {917633, 262143, 1211538},
     {13, 7},
     {-3, 5, 27, 26},
     {spray_game, 0},
     1u,
     21,
     2},
    {{spray_item, 0},
     {-262015, 524287, 31890},
     {2147483647, (-2147483647 - 1)},
     {-3, 5, 27, 26},
     {spray_game, 0},
     0u,
     23,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SprayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SprayChange spray_changes[] = {
    {spray_item, 0, 0xfd}, {spray_item, 1, 0xff}, {spray_item, 2, 0xff}, {spray_item, 3, 0xff},
    {spray_item, 4, 0x05}, {spray_item, 0, 0x1b}, {spray_item, 4, 0x1a}, {spray_item, 0, 0xfc},
    {spray_item, 1, 0xff}, {spray_item, 2, 0xff}, {spray_item, 3, 0xff}, {spray_item, 4, 0x05},
    {spray_item, 0, 0x1c}, {spray_item, 4, 0x05}, {spray_item, 0, 0xfd}, {spray_item, 1, 0xff},
    {spray_item, 2, 0xff}, {spray_item, 3, 0xff}, {spray_item, 4, 0x04}, {spray_item, 0, 0x13},
    {spray_item, 4, 0x1b}, {spray_item, 0, 0x01}, {spray_item, 4, 0x0a}, {spray_item, 0, 0xfd},
    {spray_item, 1, 0xff}, {spray_item, 2, 0xff}, {spray_item, 3, 0x7f}, {spray_item, 4, 0xfd},
    {spray_item, 5, 0xff}, {spray_item, 6, 0xff}, {spray_item, 7, 0x7f},
};
// End of reference cases zrxkxjzwxs.

// Reference cases, generated: set vsttyvnqzz, 8 cases. Do not edit by hand.
enum WakeBuffer : int8_t { wake_item, wake_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WakeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WakeCase {
    WakeRef item_arg{};
    int32_t item_pos[3]{};
    int32_t game_view[2]{};
    int32_t game_clip[4]{};
    WakeRef game_ref{};
    uint8_t result{};
    /// Index into wake_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WakeCase wake_cases[] = {
    {{wake_item, 0}, {655489, -131073, 687250}, {13, 7}, {-3, 5, 27, 26}, {wake_game, 0}, 1u, 0, 5},
    {{wake_item, 0},
     {2621569, 393215, 2325650},
     {13, 7},
     {-3, 5, 27, 26},
     {wake_game, 0},
     1u,
     5,
     2},
    {{wake_item, 0}, {589953, -262145, 621714}, {13, 7}, {-3, 5, 27, 26}, {wake_game, 0}, 0u, 7, 5},
    {{wake_item, 0}, {2687105, 65535, 818322}, {13, 7}, {-3, 5, 27, 26}, {wake_game, 0}, 0u, 12, 2},
    {{wake_item, 0}, {655489, 131071, 752786}, {13, 7}, {-3, 5, 27, 26}, {wake_game, 0}, 0u, 14, 5},
    {{wake_item, 0},
     {2097281, 458751, 2456722},
     {13, 7},
     {-3, 5, 27, 26},
     {wake_game, 0},
     0u,
     19,
     2},
    {{wake_item, 0},
     {917633, 262143, 1211538},
     {13, 7},
     {-3, 5, 27, 26},
     {wake_game, 0},
     1u,
     21,
     2},
    {{wake_item, 0},
     {-262015, 524287, 31890},
     {2147483647, (-2147483647 - 1)},
     {-3, 5, 27, 26},
     {wake_game, 0},
     0u,
     23,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WakeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WakeChange wake_changes[] = {
    {wake_item, 0, 0xfd}, {wake_item, 1, 0xff}, {wake_item, 2, 0xff}, {wake_item, 3, 0xff},
    {wake_item, 4, 0x05}, {wake_item, 0, 0x1b}, {wake_item, 4, 0x1a}, {wake_item, 0, 0xfc},
    {wake_item, 1, 0xff}, {wake_item, 2, 0xff}, {wake_item, 3, 0xff}, {wake_item, 4, 0x05},
    {wake_item, 0, 0x1c}, {wake_item, 4, 0x05}, {wake_item, 0, 0xfd}, {wake_item, 1, 0xff},
    {wake_item, 2, 0xff}, {wake_item, 3, 0xff}, {wake_item, 4, 0x04}, {wake_item, 0, 0x13},
    {wake_item, 4, 0x1b}, {wake_item, 0, 0x01}, {wake_item, 4, 0x0a}, {wake_item, 0, 0xfd},
    {wake_item, 1, 0xff}, {wake_item, 2, 0xff}, {wake_item, 3, 0x7f}, {wake_item, 4, 0xfd},
    {wake_item, 5, 0xff}, {wake_item, 6, 0xff}, {wake_item, 7, 0x7f},
};
// End of reference cases vsttyvnqzz.

namespace kg = oa::kingdoms;
namespace view = kg::present::view;
namespace map = kg::sim::map;
namespace vis = kg::sim::visibility;
namespace gaf = oa::formats::gaf;
namespace fs = std::filesystem;
using kg::present::core::PicturePoint;
using kg::sim::orders::CommandArea;

/// Applies only the changed bytes to an independent copy of the input record.
template <class Record, class Change, class Case>
void check_record(
    Record before, const Record& actual, const Change& changes, const Case& c, int buffer
) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& delta : std::span(changes).subspan(c.first_change, c.change_count)) {
        OA_CHECK(delta.buffer == buffer && delta.offset < bytes.size());
        if (delta.buffer == buffer && delta.offset < bytes.size())
            bytes[delta.offset] = std::byte{delta.value};
    }
    OA_CHECK(std::memcmp(&before, &actual, sizeof before) == 0);
}

/// Builds a camera with the recorded origin and clip.
oa::Rect32 camera(kg::KingdomsGame& game, const auto& c) {
    game.view_x = c.game_view[0];
    game.view_y = c.game_view[1];
    return {c.game_clip[0], c.game_clip[1], c.game_clip[2], c.game_clip[3]};
}

/// Checks both the visibility result and the coordinates left on a miss.
void check_points(const auto& cases, const auto& changes, auto visible) {
    for (const auto& c : cases) {
        kg::KingdomsGame game{};
        const auto clip = camera(game, c);
        view::ParticlePoint p{};
        p.position = {c.item_pos[0], c.item_pos[1], c.item_pos[2]};
        const auto before = p;
        OA_CHECK(static_cast<uint8_t>(visible(game, clip, p)) == c.result);
        check_record(before, p, changes, c, c.item_arg.buffer);
    }
}

/// Records the frame, screen point and all three drawing arguments.
struct Sprites {
    gaf::Sequence sequence{};
    const gaf::Frame* frame{};
    uint32_t draws{};
    uint32_t standing{};
    std::optional<int32_t> elevation{};
    uint32_t resolutions{};
    int32_t x{}, y{};
    uint8_t blend{};
    int32_t mode{};
    uint32_t alpha{};

    /// Resolves one sequence slot and records the draw even for a null frame.
    view::SpriteHooks hooks() {
        return {
            this,
            [](void* context, uint32_t slot) -> const gaf::Sequence& {
                auto& self = *static_cast<Sprites*>(context);
                OA_CHECK(slot == 9);
                ++self.resolutions;
                return self.sequence;
            },
            [](void* context,
               const gaf::Frame* frame,
               int32_t x,
               int32_t y,
               uint8_t blend,
               int32_t mode,
               uint32_t alpha) {
                auto& self = *static_cast<Sprites*>(context);
                ++self.draws;
                self.frame = frame;
                self.x = x;
                self.y = y;
                self.blend = blend;
                self.mode = mode;
                self.alpha = alpha;
            },
            [](void* context, const gaf::Frame*, int32_t, int32_t, int32_t) {
                ++static_cast<Sprites*>(context)->standing;
            }
        };
    }
};

/// Matches each returned frame reference with its entry in the sequence.
template <class Sprite>
void check_sprites(const auto& cases, const auto& calls, auto draw, bool particles = false) {
    for (const auto& c : cases) {
        kg::KingdomsGame game{};
        const auto clip = camera(game, c);
        Sprites s{};
        s.sequence.frames.resize(c.seq_count);
        Sprite item{};
        item.position = {c.item_pos[0], c.item_pos[1], c.item_pos[2]};
        const uint32_t slot = c.item_sequence.buffer < 0 ? 0 : 9;
        if constexpr (std::is_same_v<Sprite, view::TimedSprite>) {
            item.sequence = slot;
            item.remaining = c.item_remaining;
            item.total = c.item_total;
        } else {
            item.cursor.frame = c.item_index;
            item.cursor.sequence = slot;
        }
        if constexpr (std::is_same_v<Sprite, view::DueSprite>) {
            map::MapPlot plots[16]{};
            plots[0].height = c.plots_height;
            game.map_tiles_x = c.game_tiles[0];
            game.map_tiles_y = c.game_tiles[1];
            game.sim_tick = c.game_tick;
            item.tick = c.item_due;
            const auto before = item;
            draw(game, clip, std::span<const map::MapPlot>(plots), item, s.hooks());
            check_record(before, item, due_changes, c, due_item);
        } else {
            auto hooks = s.hooks();
            if (particles) {
                hooks.blended = [](void* context,
                                   const gaf::Frame* frame,
                                   int32_t x,
                                   int32_t y,
                                   int32_t elevation) {
                    auto& result = *static_cast<Sprites*>(context);
                    result.elevation = elevation;
                    const auto picture = result.hooks();
                    picture.draw(context, frame, x, y, 1, 0, 0);
                };
            }
            draw(game, clip, item, hooks);
            const bool flame = particles && std::is_same_v<Sprite, view::WorldSprite>;
            OA_CHECK(s.elevation.has_value() == (flame && c.call_count));
            if (s.elevation)
                OA_CHECK(*s.elevation == (c.item_pos[1] >> 16));
        }
        // Clipped sprites use the recorded blend and opacity, even when
        // the display also accepts a standing picture for the visible list.
        OA_CHECK(s.standing == 0);
        OA_CHECK(s.draws == c.call_count);
        OA_CHECK(s.resolutions == (slot ? c.call_count : 0));
        if (!c.call_count)
            continue;
        const auto& call = calls[c.first_call];
        OA_CHECK(call.argument_count == 6);
        const auto& args = call.arguments;
        if (args[0].buffer < 0) {
            OA_CHECK(!s.frame && args[0].offset == 0);
        } else {
            const std::array entries{
                c.seq_frame0, c.seq_frame1, c.seq_frame2, c.seq_frame3, c.seq_frame4
            };
            const auto it = std::ranges::find_if(entries, [&](const auto& f) {
                return f.buffer == args[0].buffer && f.offset == args[0].offset;
            });
            OA_CHECK(
                it != entries.end() &&
                s.frame == &s.sequence.frames[static_cast<size_t>(it - entries.begin())]
            );
        }
        OA_CHECK(static_cast<uint32_t>(s.x) == args[1].offset);
        OA_CHECK(static_cast<uint32_t>(s.y) == args[2].offset);
        OA_CHECK(
            s.blend == args[3].offset && s.mode == args[4].offset && s.alpha == args[5].offset
        );
    }
}

/// Answers model requests in the order of the case.
struct Models {
    kg::data::defs_units::LoadedUnit loaded{};
    uint32_t next{};
    std::string key{};

    /// Checks the next operation before supplying its result.
    const QuadCall& take(QuadCalled which) {
        OA_CHECK(next < std::size(quad_calls));
        if (next >= std::size(quad_calls))
            return quad_calls[0];
        const auto& call = quad_calls[next++];
        OA_CHECK(call.called == which);
        return call;
    }

    /// Supplies asymmetric bounds, with an empty or an explicit object name.
    view::ModelHooks hooks() {
        return {
            this,
            [](void* p, uint32_t ref) -> kg::data::defs_units::LoadedUnit& {
                OA_CHECK(ref == 8);
                return static_cast<Models*>(p)->loaded;
            },
            [](void* p) { static_cast<Models*>(p)->take(quad_calls_prepare); },
            [](void* p, const char* name) {
                auto& self = *static_cast<Models*>(p);
                self.key = name;
                const auto& call = self.take(quad_calls_load);
                OA_CHECK(self.key == (call.arguments[0].buffer == quad_text ? "alt" : "unit"));
                return static_cast<uint32_t>(call.result.offset);
            },
            [](void* p, uint32_t model) {
                auto& self = *static_cast<Models*>(p);
                const auto& cached = self.take(quad_calls_cached);
                OA_CHECK(
                    cached.arguments[0].buffer == quad_def &&
                    cached.result.offset == self.loaded.def.model
                );
                const auto& call = self.take(quad_calls_extent);
                OA_CHECK(model == call.arguments[0].offset && self.loaded.def.model == model);
                return static_cast<int32_t>(call.result.offset);
            },
            [](void* p,
               uint32_t model,
               kg::sim::core::battle::AxisVector& low,
               kg::sim::core::battle::AxisVector& high,
               int32_t children) {
                const auto& call = static_cast<Models*>(p)->take(quad_calls_bounds);
                OA_CHECK(
                    call.argument_count == 4 && model == call.arguments[0].offset &&
                    children == call.arguments[3].offset
                );
                low = {-196608, -65536, -458752};
                high = {524288, 196608, 262144};
            }
        };
    }
};

/// Checks lazy model caching, strict polygon edges and the plot exclusion.
void check_quads() {
    for (const auto& c : quad_cases) {
        kg::KingdomsGame game{};
        game.view_x = c.game_view[0];
        game.view_y = c.game_view[1];
        game.point_x = c.game_point[0];
        game.point_z = c.game_point[1];
        game.point_y = c.game_point[2];
        game.map_tiles_x = c.game_tiles[0];
        game.map_tiles_y = c.game_tiles[1];
        map::MapPlot plots[1]{};
        plots[0].marks = c.plots_marks;
        kg::KingdomsUnit unit{};
        unit.def = 8;
        unit.pos_x = c.unit_pos[0];
        unit.pos_y = c.unit_pos[1];
        unit.pos_z = c.unit_pos[2];
        unit.bank = c.unit_angles[0];
        unit.heading = c.unit_angles[1];
        unit.pitch = c.unit_angles[2];
        unit.script_bits = c.unit_bits;
        Models models{};
        auto& def = models.loaded.def;
        std::memcpy(def.unitname, &c.def_unitname, sizeof c.def_unitname);
        if (c.def_name.buffer == quad_text) {
            def.object_name = 1;
            def.object_name_length = c.def_length;
            models.loaded.assets.object_name.assign(
                reinterpret_cast<const char*>(&c.text_text), c.def_length
            );
        }
        def.model = c.def_model;
        def.extent_or_model = c.def_extent;
        models.next = c.first_call;
        const auto before = def;
        OA_CHECK(
            static_cast<uint32_t>(view::render_project_unit_quad(
                game, plots, unit, {c.mouse_x, c.mouse_y}, models.hooks()
            )) == c.result
        );
        OA_CHECK(models.next == c.first_call + c.call_count);
        check_record(before, def, quad_changes, c, quad_def);
    }
}

struct Radar {
    CommandArea area{};
    const PickCase& c;
    int count{};

    /// Answers the one radar lookup and scales the fitted rectangle into map pixels.
    view::RadarHooks hooks() {
        return {
            this,
            [](void* p, uint8_t& mode) -> const CommandArea& {
                auto& radar = *static_cast<Radar*>(p);
                ++radar.count;
                mode = radar.c.radar_mode;
                return radar.area;
            },
            [](void* p, const CommandArea& area, PicturePoint mouse) {
                auto& radar = *static_cast<Radar*>(p);
                OA_CHECK(&area == &radar.area);
                const auto& c = radar.c;
                OA_CHECK(mouse.x == c.mouse_x && mouse.y == c.mouse_y);
                return PicturePoint{
                    (mouse.x - area.pad_x - area.origin_x) * c.game_limit[0] / area.extent_x,
                    (mouse.y - area.pad_y - area.origin_y) * c.game_limit[1] / area.extent_y
                };
            }
        };
    }
};

/// Checks the recorded changes, keeping the two cursor cell words separate from the match.
void check_picks() {
    for (const auto& c : pick_cases) {
        auto game = std::make_unique<kg::KingdomsGame>();
        const auto clip = camera(*game, c);
        game->command_flags = c.game_flags;
        game->screen_div_x = c.game_limit[0];
        game->screen_div_y = c.game_limit[1];
        game->map_pixels_x = c.game_size[0];
        game->map_pixels_y = c.game_size[1];
        game->map_tiles_x = c.game_tiles[0];
        game->map_tiles_y = c.game_tiles[1];
        game->sea_level = c.game_sea;
        game->hover_feature = c.game_hover;
        const uint16_t features[] = {
            c.plots_id0,
            c.plots_id1,
            c.plots_id2,
            c.plots_id3,
            c.plots_id4,
            c.plots_id5,
            c.plots_id6,
            c.plots_id7,
            c.plots_id8,
            c.plots_id9,
            c.plots_id10,
            c.plots_id11,
            c.plots_id12,
            c.plots_id13,
            c.plots_id14,
            c.plots_id15
        };
        map::MapPlot plots[16]{};
        for (size_t i = 0; i < std::size(plots); ++i)
            plots[i].feature = features[i];
        Radar radar{{}, c};
        radar.area.origin_x = c.radar_origin[0];
        radar.area.origin_y = c.radar_origin[1];
        radar.area.pad_x = c.radar_pad[0];
        radar.area.pad_y = c.radar_pad[1];
        radar.area.extent_x = c.radar_span[0];
        radar.area.extent_y = c.radar_span[1];
        map::CellIndex cell{}, expected_cell{};
        auto expected = std::make_unique<kg::KingdomsGame>(*game);
        view::render_pick_hovered_feature(
            *game, clip, plots, {c.mouse_x, c.mouse_y}, cell, radar.hooks()
        );
        OA_CHECK(static_cast<uint32_t>(radar.count) == c.call_count);
        OA_CHECK(pick_calls[c.first_call].result.buffer == pick_radar);
        auto bytes = std::as_writable_bytes(std::span(expected.get(), 1));
        auto cells = std::as_writable_bytes(std::span(&expected_cell, 1));
        constexpr size_t cell_start = offsetof(kg::KingdomsGame, drag_x0) - sizeof(map::CellIndex);
        for (const auto& delta : std::span(pick_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(delta.buffer == pick_game);
            if (delta.offset >= cell_start && delta.offset < cell_start + cells.size())
                cells[delta.offset - cell_start] = std::byte{delta.value};
            else if (delta.offset < bytes.size())
                bytes[delta.offset] = std::byte{delta.value};
            else
                OA_CHECK(false);
        }
        OA_CHECK(cell.x == expected_cell.x && cell.z == expected_cell.z);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
}

/// Observes display operations and both sight refreshes around each picture.
struct Capture {
    fs::path file{};
    kg::KingdomsGame game{};
    kg::KingdomsMatchSettings match{};
    kg::ui::frontend::messages::InterfaceSettings ui{};
    vis::SightRefreshObject object{};
    vis::SightQueue queue{};
    uint16_t grid{};
    int32_t capturing{};
    uint32_t made{};
    bool moving{};
    int32_t clamp_x{}, clamp_y{};
    std::span<const uint16_t> pattern{};
    std::vector<PhotoCalled> events{};
    std::vector<std::array<int32_t, 3>> moves{};
    std::vector<std::array<int32_t, 2>> draws{};
    std::vector<std::array<int32_t, 4>> reads{};
    int32_t pass{};

    /// Records one sight refill when the first refresh object is requested.
    vis::SightHooks sight() {
        vis::SightHooks hooks{};
        hooks.context = this;
        hooks.buffers.grid = &grid;
        hooks.make_object = [](void* p) {
            auto& s = *static_cast<Capture*>(p);
            if (s.made++ % 3 == 0)
                s.events.push_back(photo_calls_sight);
            return &s.object;
        };
        hooks.arm_object = [](void*, vis::SightRefreshObject&) {};
        hooks.finish_object = [](void*, vis::SightRefreshObject&) {};
        return hooks;
    }

    /// Supplies the frame store and either a clamped or a freely moving camera.
    view::CaptureHooks hooks() {
        return {
            this,
            [](
                void* p, std::string_view folder, std::string_view stem, std::string_view extension
            ) {
                auto& s = *static_cast<Capture*>(p);
                s.events.push_back(photo_calls_number);
                OA_CHECK(folder == "pictures" && stem == "shot" && extension == "bmp");
                return s.file;
            },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_acquire); },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_begin); },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_lock); },
            [](void* p, int32_t pass) {
                auto& s = *static_cast<Capture*>(p);
                s.events.push_back(photo_calls_pass);
                s.pass = pass;
            },
            [](void* p, kg::KingdomsGame& game, int32_t x, int32_t y, int32_t glide) {
                auto& s = *static_cast<Capture*>(p);
                s.events.push_back(photo_calls_move);
                s.moves.push_back({x, y, glide});
                OA_CHECK(&s.game == &game);
                if (s.moving) {
                    game.view_x = game.view_target_x = x;
                    game.view_y = game.view_target_y = y;
                } else {
                    game.view_x = s.clamp_x;
                    game.view_y = s.clamp_y;
                }
            },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_list); },
            [](void* p, int32_t world, int32_t overlay) {
                auto& s = *static_cast<Capture*>(p);
                s.events.push_back(photo_calls_draw);
                s.draws.push_back({world, overlay});
                if (!overlay) {
                    OA_CHECK(s.capturing == 1 && s.game.pause_bit == 6);
                    OA_CHECK(!s.ui.display_clock && !s.ui.max_text_lines);
                    OA_CHECK(!s.match.los_on && !s.match.mapping_on);
                    s.ui.operations = 13;
                    s.match.operations = 17;
                    s.match.unit_modulus = 99;
                    s.ui.scroll_speed = 37;
                } else {
                    OA_CHECK(s.capturing == 0);
                    OA_CHECK(s.ui.display_clock == 1 && s.ui.max_text_lines == 7);
                    OA_CHECK(s.match.los_on == 1 && s.match.mapping_on == 1);
                    OA_CHECK(s.ui.operations == 13 && s.match.operations == 17);
                    OA_CHECK(s.match.unit_modulus == 0 && s.ui.scroll_speed == 0);
                }
            },
            [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, std::span<uint16_t> data) {
                auto& s = *static_cast<Capture*>(p);
                s.events.push_back(photo_calls_read);
                s.reads.push_back({x, y, w, h});
                OA_CHECK(data.size() == 256);
                if (data.size() >= s.pattern.size())
                    std::ranges::copy(s.pattern, data.begin());
            },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_unlock); },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_end); },
            [](void* p) { static_cast<Capture*>(p)->events.push_back(photo_calls_release); }
        };
    }
};

/// Matches the order of camera, frame and sight calls, including the redraw.
void check_events(const Capture& s, const auto& calls) {
    std::vector<PhotoCalled> expected;
    size_t moves = 0, draws = 0, reads = 0;
    for (const auto& call : calls) {
        const auto op = static_cast<PhotoCalled>(call.called);
        const auto& args = call.arguments;
        switch (op) {
        case photo_calls_move:
            if (call.argument_count == 3) {
                OA_CHECK(moves < s.moves.size());
                if (moves < s.moves.size()) {
                    for (size_t i = 0; i < 3; ++i)
                        OA_CHECK(s.moves[moves][i] == args[i].offset);
                }
            }
            ++moves;
            break;
        case photo_calls_draw:
            OA_CHECK(draws < s.draws.size());
            if (draws < s.draws.size()) {
                OA_CHECK(
                    s.draws[draws][0] == args[0].offset && s.draws[draws][1] == args[1].offset
                );
            }
            ++draws;
            break;
        case photo_calls_read:
            OA_CHECK(reads < s.reads.size());
            if (reads < s.reads.size()) {
                for (size_t i = 0; i < 4; ++i)
                    OA_CHECK(s.reads[reads][i] == args[i + 1].offset);
            }
            ++reads;
            break;
        case photo_calls_pass:
            OA_CHECK(s.pass == args[1].offset);
            break;
        case photo_calls_number:
        case photo_calls_sight:
        case photo_calls_acquire:
        case photo_calls_begin:
        case photo_calls_lock:
        case photo_calls_list:
        case photo_calls_unlock:
        case photo_calls_end:
        case photo_calls_release:
            break;
        default:
            continue;
        }
        expected.push_back(op);
    }
    OA_CHECK(s.events == expected);
    OA_CHECK(moves == s.moves.size() && draws == s.draws.size() && reads == s.reads.size());
}

/// Checks the complete picture, including unwritten gaps and the last row's length.
void check_picture(
    const auto& c, const auto& calls, const auto& changes, std::span<const uint8_t> expected
) {
    const auto folder = oa::test::make_scratch_directory("world-picture");
    auto state = std::make_unique<Capture>();
    auto& s = *state;
    s.file = expected.empty() ? folder : folder / "shot0001.bmp";
    s.moving = std::is_same_v<std::decay_t<decltype(c)>, PanCase>;
    s.clamp_x = c.width == 5 ? 3 : 5;
    s.clamp_y = c.width == 5 ? 1 : 3;
    s.pattern = c.pixels_pattern;
    const auto clip = camera(s.game, c);
    s.game.pause_bit = c.game_pause;
    s.capturing = c.game_capture;
    s.match.los_on = c.match_los;
    s.match.mapping_on = c.match_mapping;
    s.ui.display_clock = c.ui_clock;
    s.ui.max_text_lines = c.ui_lines;
    const auto sight = s.sight();
    const view::CaptureState capture{
        s.game, s.match, s.queue, sight, s.capturing, {}, clip, c.game_tiles[0], c.game_tiles[1]
    };
    auto before = std::make_unique<kg::KingdomsGame>(s.game);
    view::render_write_tiled_bmp(
        "pictures", "shot", {c.left, c.top, c.width, c.height}, capture, s.ui, s.hooks()
    );
    check_events(s, std::span(calls).subspan(c.first_call, c.call_count));
    check_record(*before, s.game, changes, c, c.game_ref.buffer);
    OA_CHECK(
        s.capturing == 0 && s.match.los_on == c.match_los && s.match.mapping_on == c.match_mapping
    );
    OA_CHECK(s.ui.display_clock == c.ui_clock && s.ui.max_text_lines == c.ui_lines);
    if (!expected.empty()) {
        std::ifstream in(s.file, std::ios::binary);
        const std::vector<uint8_t> bytes{
            std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()
        };
        OA_CHECK(std::ranges::equal(bytes, expected));
    } else
        OA_CHECK(fs::is_empty(folder));
    fs::remove_all(folder);
}

/// Compares the bytes supplied to the bitmap writer at each recorded seek position.
void check_capture() {
    check_picture(photo_cases[0], photo_calls, photo_changes, {});
    std::array<uint8_t, 75> photo1{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, photo1.begin() + 0);
    photo1[10] = 54;
    photo1[14] = 40;
    photo1[18] = 3;
    photo1[22] = 2;
    photo1[26] = 1;
    photo1[28] = 24;
    photo1[34] = 24;
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, photo1.begin() + 66);
    check_picture(photo_cases[1], photo_calls, photo_changes, photo1);
    std::array<uint8_t, 934> photo2{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, photo2.begin() + 0);
    photo2[10] = 54;
    photo2[14] = 40;
    photo2[18] = 17;
    photo2[22] = 17;
    photo2[26] = 1;
    photo2[28] = 24;
    std::ranges::copy(std::array<uint8_t, 2>{116, 3}, photo2.begin() + 34);
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, photo2.begin() + 886);
    photo2[895] = 248;
    photo2[899] = 248;
    std::ranges::copy(
        std::array<uint8_t, 9>{248, 40, 168, 80, 24, 224, 56, 248, 248}, photo2.begin() + 903
    );
    std::ranges::copy(
        std::array<uint8_t, 21>{136, 16, 232, 200, 216, 32,  208, 160, 120, 104, 240,
                                80,  32, 224, 192, 224, 224, 224, 120, 248, 200},
        photo2.begin() + 913
    );
    check_picture(photo_cases[2], photo_calls, photo_changes, photo2);
    std::array<uint8_t, 101> photo3{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, photo3.begin() + 0);
    photo3[10] = 54;
    photo3[14] = 40;
    photo3[18] = 5;
    photo3[22] = 3;
    photo3[26] = 1;
    photo3[28] = 24;
    photo3[34] = 48;
    photo3[89] = 248;
    photo3[93] = 248;
    std::ranges::copy(std::array<uint8_t, 4>{248, 40, 168, 80}, photo3.begin() + 97);
    check_picture(photo_cases[3], photo_calls, photo_changes, photo3);
    std::array<uint8_t, 822> photo4{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, photo4.begin() + 0);
    photo4[10] = 54;
    photo4[14] = 40;
    photo4[18] = 16;
    photo4[22] = 16;
    photo4[26] = 1;
    photo4[28] = 24;
    photo4[35] = 3;
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, photo4.begin() + 774);
    photo4[783] = 248;
    photo4[787] = 248;
    std::ranges::copy(
        std::array<uint8_t, 9>{248, 40, 168, 80, 24, 224, 56, 248, 248}, photo4.begin() + 791
    );
    std::ranges::copy(
        std::array<uint8_t, 21>{136, 16, 232, 200, 216, 32,  208, 160, 120, 104, 240,
                                80,  32, 224, 192, 224, 224, 224, 120, 248, 200},
        photo4.begin() + 801
    );
    check_picture(photo_cases[4], photo_calls, photo_changes, photo4);
    std::array<uint8_t, 60> photo5{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, photo5.begin() + 0);
    photo5[10] = 54;
    photo5[14] = 40;
    photo5[18] = 2;
    photo5[22] = 1;
    photo5[26] = 1;
    photo5[28] = 24;
    photo5[34] = 8;
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, photo5.begin() + 54);
    check_picture(photo_cases[5], photo_calls, photo_changes, photo5);
    std::array<uint8_t, 937> pan0{};
    std::ranges::copy(std::array<uint8_t, 2>{66, 77}, pan0.begin() + 0);
    pan0[10] = 54;
    pan0[14] = 40;
    pan0[18] = 17;
    pan0[22] = 17;
    pan0[26] = 1;
    pan0[28] = 24;
    std::ranges::copy(std::array<uint8_t, 2>{116, 3}, pan0.begin() + 34);
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, pan0.begin() + 54);
    pan0[63] = 248;
    pan0[67] = 248;
    std::ranges::copy(
        std::array<uint8_t, 9>{248, 40, 168, 80, 24, 224, 56, 248, 248}, pan0.begin() + 71
    );
    std::ranges::copy(
        std::array<uint8_t, 24>{136, 16,  232, 200, 216, 32,  208, 160, 120, 104, 240, 80,
                                32,  224, 192, 224, 224, 224, 120, 248, 200, 160, 136, 32},
        pan0.begin() + 81
    );
    std::ranges::copy(std::array<uint8_t, 6>{160, 136, 32, 248, 248, 248}, pan0.begin() + 886);
    pan0[895] = 248;
    pan0[899] = 248;
    std::ranges::copy(
        std::array<uint8_t, 9>{248, 40, 168, 80, 24, 224, 56, 248, 248}, pan0.begin() + 903
    );
    std::ranges::copy(
        std::array<uint8_t, 24>{136, 16,  232, 200, 216, 32,  208, 160, 120, 104, 240, 80,
                                32,  224, 192, 224, 224, 224, 120, 248, 200, 160, 136, 32},
        pan0.begin() + 913
    );
    check_picture(pan_cases[0], pan_calls, pan_changes, pan0);
}

// clang-format off
// Reference cases, generated: set qvqqxpyyrj, 46 cases. Do not edit by hand.
enum PlayfieldBuffer : int8_t { playfield_game, playfield_unit, playfield_def, playfield_state, playfield_options, playfield_los, playfield_grid, playfield_slots, playfield_plots };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlayfieldRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlayfieldCase {
    const char* name{};
    uint8_t game_viewer{};
    PlayfieldRef game_los{};
    uint32_t game_pitch{};
    uint32_t game_rows{};
    PlayfieldRef game_grid{};
    PlayfieldRef game_first{};
    PlayfieldRef game_last{};
    PlayfieldRef game_output{};
    int32_t game_count{};
    int32_t game_camera[2]{};
    int32_t game_box[4]{};
    int32_t game_columns{};
    int32_t game_depth{};
    PlayfieldRef game_plots{};
    int32_t unit_pos[3]{};
    PlayfieldRef unit_kind{};
    PlayfieldRef unit_seat{};
    uint8_t unit_activity{};
    uint32_t unit_flags{};
    uint16_t unit_id{};
    uint8_t unit_owner{};
    uint16_t unit_next_id{};
    int32_t unit_next_pos[3]{};
    PlayfieldRef unit_next_kind{};
    uint8_t unit_next_owner{};
    uint32_t unit_next_flags{};
    int32_t def_bounds[9]{};
    PlayfieldRef state_setting{};
    uint8_t options_fog{};
    uint8_t los_cells[16]{};
    uint16_t grid_words[16]{};
    uint16_t slots_ids[3]{};
    uint8_t plots_height{};
    PlayfieldRef match{};
    PlayfieldRef session{};
    /// Index into playfield_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PlayfieldCase playfield_cases[] = {
    {"fog 0 cell -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 0, 6},
    {"fog 0 cell 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 6, 8},
    {"fog 0 cell 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 14, 8},
    {"fog 0 cell 5", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 22, 8},
    {"fog 0 cell 4", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 30, 8},
    {"fog 0 cell 2", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 38, 6},
    {"fog 1 cell -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 44, 6},
    {"fog 1 cell 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 50, 8},
    {"fog 1 cell 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 58, 8},
    {"fog 1 cell 5", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {0u, 0u, 0u, 0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 66, 8},
    {"fog 1 cell 4", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {0u, 0u, 0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 74, 8},
    {"fog 1 cell 2", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 1u, {0u, 0u, 9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 82, 6},
    {"seat pointer", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9492}, 4u, 16777216u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 88, 8},
    {"hidden activity", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 4u, 16777217u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 96, 6},
    {"other activity", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 2u, 16777217u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 102, 8},
    {"no occupancy", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 110, 6},
    {"fraction", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {589823, 131071, 655359}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777219u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 116, 6},
    {"wrap", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {(-2147483647 - 1), 0, 0}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777219u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {(-2147483647 - 1), 0, 0, 0, 0, 0, 0, 0, 0}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 122, 6},
    {"negative position", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {-1572864, 0, -1572864}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 128, 8},
    {"empty", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 312}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 2u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 136, 4},
    {"only first", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 140, 6},
    {"skip dead", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 33554433u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 146, 6},
    {"last dead", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 0u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 152, 6},
    {"edge 0 -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {39, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 158, 6},
    {"edge 0 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {40, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 164, 6},
    {"edge 0 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {41, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 170, 4},
    {"edge 1 -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 7, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 174, 4},
    {"edge 1 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 8, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 178, 6},
    {"edge 1 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 9, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 184, 6},
    {"edge 2 -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 41, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 190, 6},
    {"edge 2 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 42, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 196, 6},
    {"edge 2 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 43, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 202, 4},
    {"edge 3 -1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 5}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 206, 4},
    {"edge 3 0", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 6}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 210, 6},
    {"edge 3 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 7}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 216, 6},
    {"floor 1 2", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 36, 48, 50}, 4, 4, {playfield_plots, 0}, {1048576, 1310720, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777217u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 222, 4},
    {"floor 1 22", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 36, 48, 50}, 4, 4, {playfield_plots, 0}, {1048576, 1310720, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777217u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 22u, {playfield_game, 0}, {playfield_state, 0}, 226, 4},
    {"floor 2 2", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 36, 48, 50}, 4, 4, {playfield_plots, 0}, {1048576, 1310720, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 230, 6},
    {"floor 2 22", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 36, 48, 50}, 4, 4, {playfield_plots, 0}, {1048576, 1310720, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 22u, {playfield_game, 0}, {playfield_state, 0}, 236, 4},
    {"shift", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {41, 4}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 240, 6},
    {"far", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 43}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 246, 6},
    {"wrap projection", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {(-2147483647 - 1), 2147483647}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777216u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 252, 4},
    {"low activity bit", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 312}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 0, 48, 48}, 4, 4, {playfield_plots, 0}, {1048576, 0, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 1u, 16777217u, 801u, 0u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {9u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 256, 8},
    {"ground overlap 1", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 32, 48, 52}, 4, 4, {playfield_plots, 0}, {1048576, 1179648, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777217u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 264, 6},
    {"ground overlap 2", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 32, 48, 52}, 4, 4, {playfield_plots, 0}, {1048576, 1179648, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777218u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 270, 6},
    {"ground overlap 3", 1u, {playfield_los, 0}, 4u, 4u, {playfield_grid, 0}, {playfield_unit, 0}, {playfield_unit, 0}, {playfield_slots, 0}, 305419896, {0, 0}, {0, 32, 48, 52}, 4, 4, {playfield_plots, 0}, {1048576, 1179648, 1048576}, {playfield_def, 0}, {playfield_game, 9220}, 0u, 16777219u, 801u, 1u, 1111u, {1572864, 0, 1572864}, {playfield_def, 0}, 1u, 16777217u, {-524288, -262144, -524288, 1572864, 262144, 1572864, 2097152, 524288, 2097152}, {playfield_options, 0}, 0u, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u}, {34952u, 30583u, 26214u}, 2u, {playfield_game, 0}, {playfield_state, 0}, 276, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlayfieldChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlayfieldChange playfield_changes[] = {
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x57},
    {playfield_slots, 1, 0x04},
    {playfield_game, 85652, 0x00},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_game, 85652, 0x02},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_slots, 2, 0x57},
    {playfield_slots, 3, 0x04},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
    {playfield_game, 85652, 0x01},
    {playfield_game, 85653, 0x00},
    {playfield_game, 85654, 0x00},
    {playfield_game, 85655, 0x00},
    {playfield_slots, 0, 0x21},
    {playfield_slots, 1, 0x03},
};
// End of reference cases qvqqxpyyrj.
// clang-format on

void check_playfield() {
    for (const auto& c : playfield_cases) {
        auto game = std::make_unique<kg::KingdomsGame>();
        game->periodic_seat = c.game_viewer;
        auto& viewer = game->players[c.game_viewer];
        viewer.los_pitch = c.game_pitch;
        viewer.los_rows = c.game_rows;
        kg::KingdomsMatchSettings settings{};
        settings.los_on = c.options_fog;
        kg::KingdomsUnitDef def{};
        def.extent_min_x = c.def_bounds[0];
        def.extent_min_y = c.def_bounds[1];
        def.extent_min_z = c.def_bounds[2];
        def.extent_max_x = c.def_bounds[3];
        def.extent_or_model = c.def_bounds[4];
        def.extent_max_z = c.def_bounds[5];
        def.extent_width_x = c.def_bounds[6];
        def.extent_width_y = c.def_bounds[7];
        def.extent_width_z = c.def_bounds[8];
        auto los = std::to_array(c.los_cells);
        auto grid = std::to_array(c.grid_words);
        kg::sim::visibility::SightBuffers buffers{};
        buffers.grid = grid.data();
        buffers.los[c.game_viewer] = los.data();
        kg::KingdomsUnit unit{};
        unit.seat = static_cast<uint32_t>((c.unit_seat.offset - 0x2404) / 0x110 + 1);
        unit.activity = c.unit_activity;
        unit.flags = c.unit_flags;
        unit.pos_x = c.unit_pos[0];
        unit.pos_y = c.unit_pos[1];
        unit.pos_z = c.unit_pos[2];
        unit.slot_index = c.unit_id;
        unit.seat_byte = c.unit_owner;
        unit.def = 1;
        kg::KingdomsUnit second{};
        second.slot_index = c.unit_next_id;
        second.pos_x = c.unit_next_pos[0];
        second.pos_y = c.unit_next_pos[1];
        second.pos_z = c.unit_next_pos[2];
        second.flags = c.unit_next_flags;
        second.seat_byte = c.unit_next_owner;
        second.def = 1;
        std::array units{unit, second};
        std::array definitions{kg::KingdomsUnitDef{}, def};
        std::array<map::MapPlot, 16> plots{};
        plots[5].height = c.plots_height;
        game->unit_array_begin = static_cast<uint32_t>(c.game_first.offset) + 1;
        game->unit_array_end = static_cast<uint32_t>(c.game_last.offset) + 1;
        game->hot_index = c.game_count;
        game->map_tiles_x = c.game_columns;
        game->map_tiles_y = c.game_depth;
        game->view_x = c.game_camera[0];
        game->view_y = c.game_camera[1];
        auto ids = std::to_array(c.slots_ids);
        auto expected_ids = ids;
        auto expected = std::make_unique<kg::KingdomsGame>(*game);
        auto bytes = std::as_writable_bytes(std::span(expected.get(), 1));
        auto output = std::as_writable_bytes(std::span{expected_ids});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& delta = playfield_changes[c.first_change + i];
            if (delta.buffer == playfield_game)
                bytes[delta.offset] = std::byte(delta.value);
            else {
                OA_CHECK(delta.buffer == playfield_slots);
                output[delta.offset] = std::byte(delta.value);
            }
        }
        view::render_list_playfield_units(
            *game,
            settings,
            {c.game_box[0], c.game_box[1], c.game_box[2], c.game_box[3]},
            units,
            definitions,
            plots,
            buffers,
            ids
        );
        OA_CHECK(game->hot_index == expected->hot_index);
        OA_CHECK(ids == expected_ids);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof *game) == 0);
    }
}

} // namespace

int main() {
    constexpr std::string_view expected[] = {"render_center_view_on_commander"};
    OA_CHECK(std::ranges::equal(view::projection_not_implemented(), expected));
    OA_CHECK(services::timer_slot_count == 10);
    check_playfield();
    check_add();
    check_remove();
    check_points(wake_cases, wake_changes, view::render_point_batch_visible);
    check_points(spray_cases, spray_changes, view::render_spray_point_visible);
    check_points(splash_cases, splash_changes, view::render_particle_point_visible);
    check_sprites<view::WorldSprite>(flame_cases, flame_calls, view::render_blit_world_sprite);
    check_sprites<view::KeyedSprite>(hail_cases, hail_calls, view::render_blit_keyed_sprite);
    // Binding a half-blended layer preserves the recorded draws and leaves hail keyed.
    check_sprites<view::WorldSprite>(
        flame_cases, flame_calls, view::render_blit_world_sprite, true
    );
    check_sprites<view::KeyedSprite>(hail_cases, hail_calls, view::render_blit_keyed_sprite, true);
    // The first circle lands one pixel below the joint projection.
    const auto& circle = circle_cases[0];
    const auto height = circle.item_pos[1];
    const auto depth = circle.item_pos[2];
    const auto row = oa::base::geometry::whole_view_row(height, depth, circle.game_view[1]);
    OA_CHECK(row == circle_calls[circle.first_call].arguments[2].offset);
    OA_CHECK(row == oa::base::geometry::view_row(height, depth) - circle.game_view[1] + 1);
    check_sprites<view::TimedSprite>(circle_cases, circle_calls, view::render_blit_timed_sprite);
    check_sprites<view::DueSprite>(due_cases, due_calls, view::render_draw_due_sprite);
    check_quads();
    check_picks();
    check_capture();
    return oa::test::check_exit_status();
}
