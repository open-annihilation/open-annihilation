// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui;
using namespace oa::kingdoms::ui::hud;

#ifndef _WIN32
template <class Operation>
void check_aborts(Operation operation) {
    const auto child = fork();
    OA_CHECK(child >= 0);
    if (child < 0)
        return;
    if (child == 0) {
        operation();
        _exit(1);
    }
    int status{};
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void screen_stream(frontend::screens::ScreenHooks& screen) {
    screen.take_bytes = [](void*, uint32_t) -> oa_ref32 { return 99; };
    screen.read_file = [](void*, const char*, oa_ref32, uint32_t, uint32_t) {};
    screen.make_stream = [](void*, uint32_t) -> oa_ref32 { return 32; };
    screen.open_stream = [](void*, oa_ref32, oa_ref32, uint32_t, int32_t, int32_t) {};
    screen.prepare_load = [](void*, oa_ref32, int32_t* out) { *out = 1; };
    screen.finish_stream = [](void*, oa_ref32) {};
    screen.destroy_stream = [](void*, oa_ref32, int32_t) {};
    screen.release_bytes = [](void*, oa_ref32) {};
}

namespace selection_tests {
// Reference cases, generated: set kgvynwphqn, 3 cases. Do not edit by hand.
enum SelectionAddBuffer : int8_t { selection_add_desktop, selection_add_unit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionAddRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionAddCase {
    const char* name{};
    SelectionAddRef self{};
    SelectionAddRef selected{};
    uint16_t unit_slot{};
    uint32_t count{};
    uint16_t last{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into selection_add_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionAddCase selection_add_cases[] = {
    {"first",
     {selection_add_desktop, 0},
     {selection_add_unit, 0},
     42u,
     0u,
     2u,
     true,
     1u,
     true,
     42u,
     0,
     1},
    {"another",
     {selection_add_desktop, 0},
     {selection_add_unit, 0},
     61456u,
     1u,
     2u,
     true,
     2u,
     true,
     61456u,
     1,
     1},
    {"overflow",
     {selection_add_desktop, 0},
     {selection_add_unit, 0},
     16u,
     4294967295u,
     2u,
     true,
     0u,
     true,
     16u,
     2,
     1},
};

enum SelectionAddCalled : uint8_t { selection_add_calls_merge };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionAddCall {
    SelectionAddCalled called{};
    uint8_t argument_count{};
    SelectionAddRef arguments[3]{};
    SelectionAddRef result{};
};

inline constexpr SelectionAddCall selection_add_calls[] = {
    {selection_add_calls_merge,
     3,
     {{selection_add_desktop, 206}, {selection_add_desktop, 0}, {selection_add_unit, 0}},
     {-1, 0}},
    {selection_add_calls_merge,
     3,
     {{selection_add_desktop, 206}, {selection_add_desktop, 0}, {selection_add_unit, 0}},
     {-1, 0}},
    {selection_add_calls_merge,
     3,
     {{selection_add_desktop, 206}, {selection_add_desktop, 0}, {selection_add_unit, 0}},
     {-1, 0}},
};

// End of reference cases kgvynwphqn.
// Reference cases, generated: set stnyyqgxxk, 6 cases. Do not edit by hand.
struct SelectionAnyCase {
    const char* name{};
    uint32_t count{};
    uint32_t result{};
    bool count_written{};
    uint32_t count_after{};
};

inline constexpr SelectionAnyCase selection_any_cases[] = {
    {"amount 0", 0u, 0u, false, 0},
    {"amount 1", 1u, 1u, false, 0},
    {"amount 2", 2u, 1u, false, 0},
    {"amount 256", 256u, 257u, false, 0},
    {"amount 65536", 65536u, 65537u, false, 0},
    {"amount 4294967295", 4294967295u, 4294967041u, false, 0},
};

// End of reference cases stnyyqgxxk.
// Reference cases, generated: set twgsmrxygz, 12 cases. Do not edit by hand.
enum SelectionFinishBuffer : int8_t {
    selection_finish_desktop,
    selection_finish_game,
    selection_finish_units,
    selection_finish_kinds,
    selection_finish_ids
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionFinishRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionFinishCase {
    const char* name{};
    SelectionFinishRef self{};
    SelectionFinishRef game_first{};
    SelectionFinishRef game_end{};
    SelectionFinishRef game_defs{};
    uint32_t units_flags{};
    SelectionFinishRef units_kind{};
    int32_t kinds_count{};
    SelectionFinishRef kinds_ids{};
    uint16_t ids_entries[4]{};
    uint32_t count{};
    uint16_t last{};
    SelectionFinishRef world{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into selection_finish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into selection_finish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionFinishCase selection_finish_cases[] = {
    {"empty",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     0u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     0,
     3},
    {"multi",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     2u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     3,
     1},
    {"valid",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     4,
     4},
    {"null slot",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     0u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     8,
     1},
    {"past end",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     2u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     9,
     1},
    {"dead",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777215u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     10,
     1},
    {"empty list",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     0,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     11,
     1},
    {"no list",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {-1, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     12,
     1},
    {"negative count",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     -1,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     0,
     13,
     1},
    {"reload",
     {selection_finish_desktop, 0},
     {selection_finish_units, 0},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     0,
     2,
     14,
     2},
    {"wrap",
     {selection_finish_desktop, 0},
     {-1, 4294967294},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     2,
     0,
     16,
     1},
    {"null",
     {selection_finish_desktop, 0},
     {-1, 4294966984},
     {selection_finish_units, 312},
     {selection_finish_kinds, 0},
     16777216u,
     {selection_finish_kinds, 0},
     3,
     {selection_finish_ids, 0},
     {2u, 0u, 1u, 3u},
     1u,
     1u,
     {selection_finish_game, 0},
     false,
     0,
     false,
     0,
     2,
     0,
     17,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectionFinishChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectionFinishChange selection_finish_changes[] = {
    {selection_finish_units, 492, 0xa4},
    {selection_finish_units, 493, 0x8e},
};

enum SelectionFinishCalled : uint8_t {
    selection_finish_calls_commands,
    selection_finish_calls_append,
    selection_finish_calls_reset,
    selection_finish_calls_help,
    selection_finish_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionFinishCall {
    SelectionFinishCalled called{};
    uint8_t argument_count{};
    SelectionFinishRef arguments[3]{};
    SelectionFinishRef result{};
};

inline constexpr SelectionFinishCall selection_finish_calls[] = {
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_help,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_clear,
     2,
     {{selection_finish_desktop, 153}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_append,
     3,
     {{selection_finish_desktop, 153},
      {selection_finish_desktop, 0},
      {selection_finish_kinds, 1352}},
     {-1, 0}},
    {selection_finish_calls_append,
     3,
     {{selection_finish_desktop, 153}, {selection_finish_desktop, 0}, {selection_finish_kinds, 0}},
     {-1, 0}},
    {selection_finish_calls_append,
     3,
     {{selection_finish_desktop, 153},
      {selection_finish_desktop, 0},
      {selection_finish_kinds, 676}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_append,
     3,
     {{selection_finish_desktop, 153},
      {selection_finish_desktop, 0},
      {selection_finish_kinds, 1352}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
    {selection_finish_calls_commands,
     2,
     {{selection_finish_desktop, 206}, {selection_finish_desktop, 0}},
     {-1, 0}},
};

// End of reference cases twgsmrxygz.
// Reference cases, generated: set kpxsxzqyvj, 1 case. Do not edit by hand.
enum SelectionGroupsBuffer : int8_t {
    selection_groups_desktop,
    selection_groups_board,
    selection_groups_groups
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionGroupsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionGroupsCase {
    const char* name{};
    SelectionGroupsRef holder{};
    SelectionGroupsRef parent{};
    SelectionGroupsRef desktop_window{};
    /// Index into selection_groups_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionGroupsCase selection_groups_cases[] = {
    {"sparse",
     {selection_groups_desktop, 351},
     {selection_groups_desktop, 0},
     {selection_groups_board, 0},
     0,
     14},
};

enum SelectionGroupsCalled : uint8_t {
    selection_groups_calls_adopt,
    selection_groups_calls_search,
    selection_groups_calls_brush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionGroupsCall {
    SelectionGroupsCalled called{};
    uint8_t argument_count{};
    SelectionGroupsRef arguments[5]{};
    SelectionGroupsRef result{};
};

inline constexpr SelectionGroupsCall selection_groups_calls[] = {
    {selection_groups_calls_adopt,
     2,
     {{selection_groups_board, 0}, {selection_groups_desktop, 0}},
     {-1, 0}},
    {selection_groups_calls_search,
     3,
     {{selection_groups_board, 0}, {-2, 0}, {-3, 0}},
     {selection_groups_groups, 0}},
    {selection_groups_calls_brush,
     5,
     {{selection_groups_groups, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search,
     3,
     {{selection_groups_board, 0}, {-2, 0}, {-3, 0}},
     {selection_groups_groups, 242}},
    {selection_groups_calls_brush,
     5,
     {{selection_groups_groups, 242}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search, 3, {{selection_groups_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_groups_calls_search,
     3,
     {{selection_groups_board, 0}, {-2, 0}, {-3, 0}},
     {selection_groups_groups, 1089}},
    {selection_groups_calls_brush,
     5,
     {{selection_groups_groups, 1089}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
};

// End of reference cases kpxsxzqyvj.
// Reference cases, generated: set gtqstqxhxz, 1 case. Do not edit by hand.
enum SelectionInitBuffer : int8_t {
    selection_init_desktop,
    selection_init_board,
    selection_init_groups
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionInitCase {
    const char* name{};
    SelectionInitRef self{};
    SelectionInitRef desktop_window{};
    /// Index into selection_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionInitCase selection_init_cases[] = {
    {"sparse", {selection_init_desktop, 0}, {selection_init_board, 0}, 0, 18},
};

enum SelectionInitCalled : uint8_t {
    selection_init_calls_adopt,
    selection_init_calls_search,
    selection_init_calls_brush,
    selection_init_calls_hide,
    selection_init_calls_reset,
    selection_init_calls_help,
    selection_init_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionInitCall {
    SelectionInitCalled called{};
    uint8_t argument_count{};
    SelectionInitRef arguments[5]{};
    SelectionInitRef result{};
};

inline constexpr SelectionInitCall selection_init_calls[] = {
    {selection_init_calls_adopt,
     2,
     {{selection_init_board, 0}, {selection_init_desktop, 0}},
     {-1, 0}},
    {selection_init_calls_search,
     3,
     {{selection_init_board, 0}, {-2, 0}, {-3, 0}},
     {selection_init_groups, 0}},
    {selection_init_calls_brush,
     5,
     {{selection_init_groups, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search,
     3,
     {{selection_init_board, 0}, {-2, 0}, {-3, 0}},
     {selection_init_groups, 242}},
    {selection_init_calls_brush,
     5,
     {{selection_init_groups, 242}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search, 3, {{selection_init_board, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {selection_init_calls_search,
     3,
     {{selection_init_board, 0}, {-2, 0}, {-3, 0}},
     {selection_init_groups, 1089}},
    {selection_init_calls_brush,
     5,
     {{selection_init_groups, 1089}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 128}},
     {-1, 0}},
    {selection_init_calls_hide,
     2,
     {{selection_init_desktop, 153}, {selection_init_desktop, 0}},
     {-1, 0}},
    {selection_init_calls_reset,
     2,
     {{selection_init_desktop, 206}, {selection_init_desktop, 0}},
     {-1, 0}},
    {selection_init_calls_help,
     2,
     {{selection_init_desktop, 206}, {selection_init_desktop, 0}},
     {-1, 0}},
    {selection_init_calls_clear,
     2,
     {{selection_init_desktop, 153}, {selection_init_desktop, 0}},
     {-1, 0}},
};

// End of reference cases gtqstqxhxz.
// Reference cases, generated: set ssvtxtsshg, 3 cases. Do not edit by hand.
enum SelectionQueryBuffer : int8_t { selection_query_desktop, selection_query_lock };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionQueryRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionQueryCase {
    const char* name{};
    uint32_t count{};
    uint16_t last{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into selection_query_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionQueryCase selection_query_cases[] = {
    {"found", 3u, 2u, true, 0u, true, 0u, 0, 9},
    {"wrong panel", 3u, 2u, false, 0, false, 0, 9, 6},
    {"missing", 3u, 2u, false, 0, false, 0, 15, 6},
};

enum SelectionQueryCalled : uint8_t {
    selection_query_calls_get_lock,
    selection_query_calls_acquire,
    selection_query_calls_find,
    selection_query_calls_cast,
    selection_query_calls_release,
    selection_query_calls_reset,
    selection_query_calls_help,
    selection_query_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionQueryCall {
    SelectionQueryCalled called{};
    uint8_t argument_count{};
    SelectionQueryRef arguments[5]{};
    SelectionQueryRef result{};
};

inline constexpr SelectionQueryCall selection_query_calls[] = {
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_acquire, 1, {{selection_query_lock, 0}}, {-1, 0}},
    {selection_query_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_query_desktop, 0}},
    {selection_query_calls_cast,
     5,
     {{selection_query_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {selection_query_desktop, 0}},
    {selection_query_calls_reset,
     2,
     {{selection_query_desktop, 206}, {selection_query_desktop, 0}},
     {-1, 0}},
    {selection_query_calls_help,
     2,
     {{selection_query_desktop, 206}, {selection_query_desktop, 0}},
     {-1, 0}},
    {selection_query_calls_clear,
     2,
     {{selection_query_desktop, 153}, {selection_query_desktop, 0}},
     {-1, 0}},
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_release, 1, {{selection_query_lock, 0}}, {-1, 0}},
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_acquire, 1, {{selection_query_lock, 0}}, {-1, 0}},
    {selection_query_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_query_desktop, 0}},
    {selection_query_calls_cast,
     5,
     {{selection_query_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_release, 1, {{selection_query_lock, 0}}, {-1, 0}},
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_acquire, 1, {{selection_query_lock, 0}}, {-1, 0}},
    {selection_query_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {selection_query_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {selection_query_calls_get_lock, 0, {}, {selection_query_lock, 0}},
    {selection_query_calls_release, 1, {{selection_query_lock, 0}}, {-1, 0}},
};

// End of reference cases ssvtxtsshg.
// Reference cases, generated: set wmhnmnktyy, 1 case. Do not edit by hand.
enum SelectionResetBuffer : int8_t { selection_reset_desktop };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionResetCase {
    const char* name{};
    SelectionResetRef self{};
    uint32_t count{};
    uint16_t last{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into selection_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionResetCase selection_reset_cases[] = {
    {"clear", {selection_reset_desktop, 0}, 27u, 65263u, true, 0u, true, 0u, 0, 3},
};

enum SelectionResetCalled : uint8_t {
    selection_reset_calls_reset,
    selection_reset_calls_help,
    selection_reset_calls_clear
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionResetCall {
    SelectionResetCalled called{};
    uint8_t argument_count{};
    SelectionResetRef arguments[2]{};
    SelectionResetRef result{};
};

inline constexpr SelectionResetCall selection_reset_calls[] = {
    {selection_reset_calls_reset,
     2,
     {{selection_reset_desktop, 206}, {selection_reset_desktop, 0}},
     {-1, 0}},
    {selection_reset_calls_help,
     2,
     {{selection_reset_desktop, 206}, {selection_reset_desktop, 0}},
     {-1, 0}},
    {selection_reset_calls_clear,
     2,
     {{selection_reset_desktop, 153}, {selection_reset_desktop, 0}},
     {-1, 0}},
};

// End of reference cases wmhnmnktyy.
// Reference cases, generated: set qkykpwmpkx, 5 cases. Do not edit by hand.
enum SelectionWalkBuffer : int8_t {
    selection_walk_desktop,
    selection_walk_lock,
    selection_walk_game,
    selection_walk_units
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionWalkRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionWalkCase {
    const char* name{};
    uint8_t game_local{};
    SelectionWalkRef game_first{};
    SelectionWalkRef game_end{};
    uint32_t units_flags0{};
    uint32_t units_flags1{};
    uint32_t units_flags2{};
    uint32_t units_flags3{};
    uint32_t units_flags4{};
    uint32_t units_flags5{};
    uint32_t units_flags6{};
    uint16_t units_slot0{};
    uint16_t units_slot1{};
    uint16_t units_slot2{};
    uint16_t units_slot3{};
    uint16_t units_slot4{};
    uint16_t units_slot5{};
    uint16_t units_slot6{};
    uint32_t count{};
    uint16_t last{};
    SelectionWalkRef world{};
    bool count_written{};
    uint32_t count_after{};
    bool last_written{};
    uint16_t last_after{};
    /// Index into selection_walk_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionWalkCase selection_walk_cases[] = {
    {"found",
     2u,
     {selection_walk_units, 312},
     {selection_walk_units, 1560},
     16777232u,
     16777232u,
     16u,
     16781328u,
     16777217u,
     4294963199u,
     16777232u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     3u,
     2u,
     {selection_walk_game, 0},
     true,
     2u,
     true,
     16u,
     0,
     12},
    {"wrong panel",
     2u,
     {selection_walk_units, 312},
     {selection_walk_units, 1560},
     16777232u,
     16777232u,
     16u,
     16781328u,
     16777217u,
     4294963199u,
     16777232u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     3u,
     2u,
     {selection_walk_game, 0},
     false,
     0,
     false,
     0,
     12,
     6},
    {"missing",
     2u,
     {selection_walk_units, 312},
     {selection_walk_units, 1560},
     16777232u,
     16777232u,
     16u,
     16781328u,
     16777217u,
     4294963199u,
     16777232u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     3u,
     2u,
     {selection_walk_game, 0},
     false,
     0,
     false,
     0,
     18,
     6},
    {"empty span",
     2u,
     {selection_walk_units, 936},
     {selection_walk_units, 624},
     16777232u,
     16777232u,
     16u,
     16781328u,
     16777217u,
     4294963199u,
     16777232u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     3u,
     2u,
     {selection_walk_game, 0},
     true,
     0u,
     true,
     0u,
     24,
     12},
    {"no hits",
     2u,
     {selection_walk_units, 624},
     {selection_walk_units, 1248},
     16777232u,
     16777232u,
     16u,
     16781328u,
     16777217u,
     4294963199u,
     16777232u,
     11u,
     12u,
     13u,
     14u,
     15u,
     16u,
     17u,
     3u,
     2u,
     {selection_walk_game, 0},
     true,
     0u,
     true,
     0u,
     36,
     12},
};

enum SelectionWalkCalled : uint8_t {
    selection_walk_calls_get_lock,
    selection_walk_calls_acquire,
    selection_walk_calls_find,
    selection_walk_calls_cast,
    selection_walk_calls_release,
    selection_walk_calls_reset,
    selection_walk_calls_help,
    selection_walk_calls_clear,
    selection_walk_calls_merge,
    selection_walk_calls_commands,
    selection_walk_calls_append
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionWalkCall {
    SelectionWalkCalled called{};
    uint8_t argument_count{};
    SelectionWalkRef arguments[5]{};
    SelectionWalkRef result{};
};

inline constexpr SelectionWalkCall selection_walk_calls[] = {
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_acquire, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_walk_desktop, 0}},
    {selection_walk_calls_cast,
     5,
     {{selection_walk_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {selection_walk_desktop, 0}},
    {selection_walk_calls_reset,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_help,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_clear,
     2,
     {{selection_walk_desktop, 153}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_merge,
     3,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}, {selection_walk_units, 312}},
     {-1, 0}},
    {selection_walk_calls_merge,
     3,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}, {selection_walk_units, 1560}},
     {-1, 0}},
    {selection_walk_calls_commands,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_release, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_acquire, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_walk_desktop, 0}},
    {selection_walk_calls_cast,
     5,
     {{selection_walk_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_release, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_acquire, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {selection_walk_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_release, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_acquire, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_walk_desktop, 0}},
    {selection_walk_calls_cast,
     5,
     {{selection_walk_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {selection_walk_desktop, 0}},
    {selection_walk_calls_reset,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_help,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_clear,
     2,
     {{selection_walk_desktop, 153}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_commands,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_help,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_clear,
     2,
     {{selection_walk_desktop, 153}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_release, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_acquire, 1, {{selection_walk_lock, 0}}, {-1, 0}},
    {selection_walk_calls_find, 2, {{-3, 0}, {-3, 0}}, {selection_walk_desktop, 0}},
    {selection_walk_calls_cast,
     5,
     {{selection_walk_desktop, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {selection_walk_desktop, 0}},
    {selection_walk_calls_reset,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_help,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_clear,
     2,
     {{selection_walk_desktop, 153}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_commands,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_help,
     2,
     {{selection_walk_desktop, 206}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_clear,
     2,
     {{selection_walk_desktop, 153}, {selection_walk_desktop, 0}},
     {-1, 0}},
    {selection_walk_calls_get_lock, 0, {}, {selection_walk_lock, 0}},
    {selection_walk_calls_release, 1, {{selection_walk_lock, 0}}, {-1, 0}},
};
// End of reference cases qkykpwmpkx.

using namespace oa::kingdoms;

struct SelectionScene {
    struct Event {
        std::string_view name{};
        std::vector<uint32_t> arguments{};
        uint32_t result{};
    };

    std::vector<Event> events{};
    SelectionDesktop desktop{};
    KingdomsGame game{};
    KingdomsUnit units[7]{};
    KingdomsUnitDef kinds[4]{};
    uint16_t ids[4]{};
    SelectionHooks hooks{};
    HudSelection state{};
    std::string_view label{};

    static SelectionScene& from(void* context) { return *static_cast<SelectionScene*>(context); }

    uint32_t member(const auto& object) const {
        return 0x1000u + static_cast<uint32_t>(
                             reinterpret_cast<const uint8_t*>(&object) -
                             reinterpret_cast<const uint8_t*>(&desktop)
                         );
    }

    SelectionScene(const char* name, uint32_t count = 0, uint16_t last = 0)
        : state{count, last}, label(name) {
        hooks.context = this;
        hooks.get_lock = [](void* context) -> oa_ref32 {
            from(context).events.push_back({"lock", {}, 0x2000});
            return 0x2000;
        };
        hooks.acquire = [](void* context, oa_ref32 lock) -> oa_ref32 {
            from(context).events.push_back({"acquire", {lock}});
            return 0;
        };
        hooks.release = [](void* context, oa_ref32 lock) {
            from(context).events.push_back({"release", {lock}});
        };
        hooks.find_desktop =
            [](void* context, const char* title, const char* kind) -> SelectionDesktop* {
            auto& scene = from(context);
            OA_CHECK(std::string_view(title) == "InGameDesktop");
            OA_CHECK(std::string_view(kind) == "Panel");
            const uint32_t window = scene.label == "missing" ? 0u : 0x1000u;
            const uint32_t panel = scene.label == "wrong panel" ? 0u : window;
            scene.events.push_back({"find", {0, 0}, window});
            scene.events.push_back({"cast", {window, 0, 0, 0, 0}, panel});
            return panel ? &scene.desktop : nullptr;
        };
        hooks.hide = [](void* context, BuildMenu& menu, KingdomsPanel& panel) {
            auto& scene = from(context);
            scene.events.push_back({"hide", {scene.member(menu), scene.member(panel)}});
        };
        hooks.reset = [](void* context, CommandSummary& summary, KingdomsPanel& panel) {
            auto& scene = from(context);
            scene.events.push_back({"reset", {scene.member(summary), scene.member(panel)}});
        };
        hooks.help = [](void* context, CommandSummary& summary, KingdomsPanel& panel) {
            auto& scene = from(context);
            scene.events.push_back({"help", {scene.member(summary), scene.member(panel)}});
        };
        hooks.clear = [](void* context, BuildMenu& menu, KingdomsPanel& panel) {
            auto& scene = from(context);
            scene.events.push_back({"clear", {scene.member(menu), scene.member(panel)}});
        };
        hooks.merge = [](void* context,
                         CommandSummary& summary,
                         KingdomsPanel& panel,
                         const KingdomsUnit& unit) {
            auto& scene = from(context);
            const uint32_t index = static_cast<uint32_t>(&unit - scene.units);
            scene.events.push_back(
                {"merge", {scene.member(summary), scene.member(panel), 0x4000u + 312u * index}}
            );
        };
        hooks.commands = [](void* context, CommandSummary& summary, KingdomsPanel& panel) {
            auto& scene = from(context);
            scene.events.push_back({"commands", {scene.member(summary), scene.member(panel)}});
        };
        hooks.append = [](void* context,
                          BuildMenu& menu,
                          KingdomsPanel& panel,
                          const KingdomsUnitDef& def) {
            auto& scene = from(context);
            const uint32_t index = static_cast<uint32_t>(&def - scene.kinds);
            scene.events.push_back(
                {"append", {scene.member(menu), scene.member(panel), 0x8c00u + 676u * index}}
            );
            if (scene.label == "reload") {
                scene.units[1].def = 0x8ea4;
            }
        };
        hooks.unit = [](void* context, oa_ref32 slot) -> const KingdomsUnit& {
            const uint32_t offset = slot - 0x4000u;
            OA_CHECK(offset % 312 == 0 && offset / 312 < 7);
            return from(context).units[offset / 312 < 7 ? offset / 312 : 0];
        };
        hooks.definition = [](void* context, oa_ref32 slot) -> const KingdomsUnitDef& {
            const uint32_t offset = slot - 0x8c00u;
            OA_CHECK(offset % 676 == 0 && offset / 676 < 4);
            return from(context).kinds[offset / 676 < 4 ? offset / 676 : 0];
        };
        hooks.build_id = [](void* context, oa_ref32 list, int32_t index) {
            OA_CHECK(list == 0xa000);
            OA_CHECK(index >= 0 && index < 4);
            return from(context).ids[index >= 0 && index < 4 ? index : 0];
        };
    }

    static uint32_t ref(auto value, std::span<const uint32_t> bases) {
        const auto offset = static_cast<uint32_t>(value.offset);
        return value.buffer < 0 ? offset : bases[static_cast<size_t>(value.buffer)] + offset;
    }

    void check(
        const auto& row,
        const auto& calls,
        std::initializer_list<std::string_view> names,
        std::initializer_list<uint32_t> bases
    ) const {
        if constexpr (requires { row.count_after; }) {
            OA_CHECK(state.count == (row.count_written ? row.count_after : row.count));
            OA_CHECK(state.last_slot == (row.last_written ? row.last_after : row.last));
        }
        OA_CHECK(events.size() == row.call_count);
        for (size_t i = 0; i < events.size() && i < row.call_count; ++i) {
            const auto& recorded = calls[row.first_call + i];
            const auto& actual = events[i];
            OA_CHECK(actual.name == names.begin()[recorded.called]);
            OA_CHECK(actual.arguments.size() == recorded.argument_count);
            for (size_t j = 0; j < actual.arguments.size() && j < recorded.argument_count; ++j) {
                OA_CHECK(actual.arguments[j] == ref(recorded.arguments[j], bases));
            }
            OA_CHECK(actual.result == ref(recorded.result, bases));
        }
    }
};

struct SelectionGroupsScene : SelectionScene {
    ui::gui::DesktopRecords records{};
    KingdomsWindow board{};
    KingdomsGroupBox boxes[12]{};
    char titles[12][4]{"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "-1"};
    oa_ref32 children[12]{};
    oa_ref32 attached{};
    uint32_t searches{};
    oa_ref32 current{};

    static SelectionGroupsScene& group(void* context) {
        return *static_cast<SelectionGroupsScene*>(context);
    }

    SelectionGroupsScene(const char* name, oa_ref32 window) : SelectionScene(name) {
        desktop.groups.window = window;
        desktop.panel.children_begin = desktop.panel.children_end = 0x5000;
        desktop.panel.children_cap = 0x5004;
        board.children_begin = 0x6000;
        board.children_end = board.children_cap = 0x6030;
        for (uint32_t i = 0; i < 12; ++i) {
            children[i] = 0x3000 + 121 * i;
            boxes[i].name = 0x7000 + i;
            boxes[i].brush_id = -1;
        }
        records.store.context = this;
        records.store.bytes = [](void* context, oa_ref32 address) -> uint8_t* {
            auto& scene = group(context);
            if (address == 0x2000) {
                return reinterpret_cast<uint8_t*>(&scene.board);
            }
            if (address >= 0x3000 && address < 0x3000 + sizeof(scene.boxes)) {
                return reinterpret_cast<uint8_t*>(&scene.boxes) + (address - 0x3000);
            }
            if (address == 0x5000) {
                return reinterpret_cast<uint8_t*>(&scene.attached);
            }
            if (address >= 0x6000 && address < 0x6030) {
                return reinterpret_cast<uint8_t*>(&scene.children) + (address - 0x6000);
            }
            OA_CHECK(false);
            return nullptr;
        };
        records.store.reference_of = [](void* context, const void* object) -> oa_ref32 {
            const auto& scene = group(context);
            if (object == &scene.board)
                return 0x2000;
            if (object == &scene.desktop.panel)
                return 0x1000;
            for (size_t i = 0; i < 12; ++i) {
                if (object == &scene.boxes[i])
                    return scene.children[i];
            }
            OA_CHECK(false);
            return 0;
        };
        records.store.name_text = [](void* context, oa_ref32 title) {
            OA_CHECK(title >= 0x7000 && title < 0x700c);
            return group(context).titles[title - 0x7000];
        };
        records.hooks.context = this;
        records.hooks.desktop_remove = [](void* context, oa_ref32 child) {
            group(context).events.push_back({"adopt", {child, 0x1000}});
        };
        records.hooks.is_class = [](void* context, oa_ref32 child, const char* kind) {
            auto& scene = group(context);
            OA_CHECK(std::string_view(kind) == "GroupBox");
            const auto index = (child - 0x3000u) / 121;
            OA_CHECK(index == scene.searches);
            ++scene.searches;
            scene.current = child;
            const bool hit = index == 0 || index == 2 || index == 9;
            scene.events.push_back({"search", {scene.attached, 0, 0}, hit ? child : 0u});
            return hit;
        };
        records.hooks.create_color =
            [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) -> int32_t {
            auto& scene = group(context);
            scene.events.push_back({"brush", {scene.current, r, g, b, a}});
            return 47;
        };
    }

    void check_groups() const {
        OA_CHECK(attached == 0x2000);
        OA_CHECK(board.parent == 0x1000);
        OA_CHECK(searches == 10);
        for (size_t i = 0; i < 12; ++i) {
            OA_CHECK(boxes[i].brush_id == ((i == 0 || i == 2 || i == 9) ? 47 : -1));
        }
    }
};

void check_selection() {
    for (const auto& row : selection_any_cases) {
        const HudSelection selection{row.count, 0};
        OA_CHECK(ui_hud_has_selection(selection) == row.result);
    }
    for (const auto& row : selection_groups_cases) {
        SelectionGroupsScene scene(
            row.name, 0x2000u + static_cast<uint32_t>(row.desktop_window.offset)
        );
        ui_hud_find_group_box(scene.desktop.groups, &scene.desktop.panel, scene.records);
        scene.check_groups();
        scene.check(
            row, selection_groups_calls, {"adopt", "search", "brush"}, {0x1000, 0x2000, 0x3000}
        );
    }
    for (const auto& row : selection_init_cases) {
        SelectionGroupsScene scene(
            row.name, 0x2000u + static_cast<uint32_t>(row.desktop_window.offset)
        );
        ui_hud_initialize_selection(scene.desktop, scene.records, scene.hooks);
        scene.check_groups();
        scene.check(
            row,
            selection_init_calls,
            {"adopt", "search", "brush", "hide", "reset", "help", "clear"},
            {0x1000, 0x2000, 0x3000}
        );
    }
    for (const auto& row : selection_reset_cases) {
        SelectionScene scene(row.name, row.count, row.last);
        ui_hud_reset_selection(scene.desktop, scene.state, scene.hooks);
        scene.check(row, selection_reset_calls, {"reset", "help", "clear"}, {0x1000});
    }
    for (const auto& row : selection_query_cases) {
        SelectionScene scene(row.name, row.count, row.last);
        ui_hud_query_desktop_layer(scene.state, scene.hooks);
        scene.check(
            row,
            selection_query_calls,
            {"lock", "acquire", "find", "cast", "release", "reset", "help", "clear"},
            {0x1000, 0x2000}
        );
    }
    for (const auto& row : selection_add_cases) {
        SelectionScene scene(row.name, row.count, row.last);
        scene.units[0].slot_index = row.unit_slot;
        ui_hud_add_selected_unit(scene.desktop, scene.state, scene.units[0], scene.hooks);
        scene.check(row, selection_add_calls, {"merge"}, {0x1000, 0x4000});
    }
    for (const auto& row : selection_finish_cases) {
        SelectionScene scene(row.name, row.count, row.last);
        constexpr uint32_t bases[]{0x1000, 0xb000, 0x4000, 0x8c00, 0xa000};
        scene.game.unit_array_begin = scene.ref(row.game_first, bases);
        scene.game.unit_array_end = scene.ref(row.game_end, bases);
        scene.game.unit_defs = scene.ref(row.game_defs, bases);
        scene.units[1].flags = row.units_flags;
        scene.units[1].def = scene.ref(row.units_kind, bases);
        scene.kinds[0].build_list_a = static_cast<uint32_t>(row.kinds_count);
        scene.kinds[0].build_list_b = scene.ref(row.kinds_ids, bases);
        std::copy_n(row.ids_entries, 4, scene.ids);
        std::array<uint8_t, sizeof(scene.units)> expected{};
        std::memcpy(expected.data(), scene.units, expected.size());
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = selection_finish_changes[row.first_change + i];
            OA_CHECK(change.buffer == selection_finish_units);
            expected[change.offset] = change.value;
        }
        ui_hud_finish_selection(scene.desktop, scene.state, scene.game, scene.hooks);
        scene.check(
            row,
            selection_finish_calls,
            {"commands", "append", "reset", "help", "clear"},
            {0x1000, 0xb000, 0x4000, 0x8c00, 0xa000}
        );
        OA_CHECK(std::memcmp(expected.data(), scene.units, expected.size()) == 0);
    }
    for (const auto& row : selection_walk_cases) {
        SelectionScene scene(row.name, row.count, row.last);
        constexpr uint32_t bases[]{0x1000, 0x2000, 0xb000, 0x4000};
        scene.game.local_seat = row.game_local;
        auto& player = scene.game.players[row.game_local];
        player.units_begin = scene.ref(row.game_first, bases);
        player.units_end = scene.ref(row.game_end, bases);
        const uint32_t flags[]{
            row.units_flags0,
            row.units_flags1,
            row.units_flags2,
            row.units_flags3,
            row.units_flags4,
            row.units_flags5,
            row.units_flags6
        };
        const uint16_t slots[]{
            row.units_slot0,
            row.units_slot1,
            row.units_slot2,
            row.units_slot3,
            row.units_slot4,
            row.units_slot5,
            row.units_slot6
        };
        for (size_t i = 0; i < 7; ++i) {
            scene.units[i].flags = flags[i];
            scene.units[i].slot_index = slots[i];
        }
        ui_hud_load_ingame_desktop(scene.state, scene.game, scene.hooks);
        scene.check(
            row,
            selection_walk_calls,
            {"lock",
             "acquire",
             "find",
             "cast",
             "release",
             "reset",
             "help",
             "clear",
             "merge",
             "commands",
             "append"},
            {0x1000, 0x2000, 0xb000, 0x4000}
        );
    }
}

} // namespace selection_tests

namespace bar_tests {
// Reference cases, generated: set jjpxmjtvss, 3 cases. Do not edit by hand.
enum BarSlotsBuffer : int8_t { bar_slots_bar, bar_slots_slots, bar_slots_progress };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BarSlotsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BarSlotsCase {
    BarSlotsRef bar_ref{};
    /// Index into bar_slots_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BarSlotsCase bar_slots_cases[] = {
    {{bar_slots_bar, 0}, 0, 18},
    {{bar_slots_bar, 0}, 18, 14},
    {{bar_slots_bar, 0}, 32, 2},
};

enum BarSlotsCalled : uint8_t {
    bar_slots_calls_find,
    bar_slots_calls_cast,
    bar_slots_calls_allocate,
    bar_slots_calls_wrap
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BarSlotsCall {
    BarSlotsCalled called{};
    uint8_t argument_count{};
    BarSlotsRef arguments[5]{};
    BarSlotsRef result{};
};

inline constexpr BarSlotsCall bar_slots_calls[] = {
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {bar_slots_slots, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 0}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 121}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 121}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 121}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {bar_slots_progress, 0}},
    {bar_slots_calls_wrap, 2, {{bar_slots_progress, 0}, {bar_slots_slots, 121}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 0}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 242}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 242}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 242}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {bar_slots_progress, 169}},
    {bar_slots_calls_wrap, 2, {{bar_slots_progress, 169}, {bar_slots_slots, 242}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {bar_slots_slots, 363}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 363}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 484}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 484}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 484}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {bar_slots_progress, 338}},
    {bar_slots_calls_wrap, 2, {{bar_slots_progress, 338}, {bar_slots_slots, 484}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 363}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 605}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 605}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 605}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {bar_slots_progress, 507}},
    {bar_slots_calls_wrap, 2, {{bar_slots_progress, 507}, {bar_slots_slots, 605}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {bar_slots_slots, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 0}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 121}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 121}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 121}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 0}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 242}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 242}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 242}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {bar_slots_slots, 363}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 363}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 484}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 484}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 484}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_slots, 363}, {-3, 0}, {-3, 0}}, {bar_slots_slots, 605}},
    {bar_slots_calls_cast,
     5,
     {{bar_slots_slots, 605}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {bar_slots_slots, 605}},
    {bar_slots_calls_allocate, 1, {{-1, 169}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {bar_slots_calls_find, 3, {{bar_slots_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases jjpxmjtvss.
// Reference cases, generated: set nsnnrxwhqk, 1 case. Do not edit by hand.
enum BottomBuffer : int8_t { bottom_bar, bottom_loaded, bottom_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BottomRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BottomCase {
    BottomRef bar_ref{};
    BottomRef loaded_ref{};
    uint16_t bar_type{};
    BottomRef loaded_parent{};
    uint8_t loaded_close{};
    BottomRef result{};
    /// Index into bottom_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bottom_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BottomCase bottom_cases[] = {
    {{bottom_bar, 0}, {bottom_loaded, 0}, 333u, {bottom_desk, 0}, 0u, {bottom_bar, 0}, 0, 6, 0, 9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BottomChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BottomChange bottom_changes[] = {
    {bottom_bar, 0, 0xec},
    {bottom_bar, 1, 0x13},
    {bottom_bar, 2, 0x5f},
    {bottom_bar, 121, 0x00},
    {bottom_bar, 122, 0x00},
    {bottom_loaded, 23, 0x01},
};

enum BottomCalled : uint8_t {
    bottom_calls_init,
    bottom_calls_stream,
    bottom_calls_save,
    bottom_calls_read,
    bottom_calls_load,
    bottom_calls_parent,
    bottom_calls_bars,
    bottom_calls_release,
    bottom_calls_end
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BottomCall {
    BottomCalled called{};
    uint8_t argument_count{};
    BottomRef arguments[2]{};
    BottomRef result{};
};

inline constexpr BottomCall bottom_calls[] = {
    {bottom_calls_init, 1, {{bottom_bar, 0}}, {-1, 0}},
    {bottom_calls_stream, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {bottom_calls_save, 2, {{-2, 0}, {bottom_loaded, 0}}, {-1, 0}},
    {bottom_calls_read, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {bottom_calls_load, 2, {{bottom_bar, 0}, {-2, 0}}, {-1, 0}},
    {bottom_calls_parent, 2, {{bottom_bar, 0}, {bottom_desk, 0}}, {-1, 0}},
    {bottom_calls_bars, 1, {{bottom_bar, 0}}, {-1, 0}},
    {bottom_calls_release, 1, {{-2, 0}}, {-1, 0}},
    {bottom_calls_end, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases nsnnrxwhqk.
// Reference cases, generated: set pxynmnwnzv, 7 cases. Do not edit by hand.
enum DragHitBuffer : int8_t { drag_hit_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DragHitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DragHitCase {
    uint32_t game_handle{};
    int32_t game_left{};
    int32_t game_top{};
    int32_t game_right{};
    int32_t game_bottom{};
    DragHitRef current{};
    DragHitRef bounds_fn{};
    DragHitRef cursor_fn{};
    uint8_t result{};
    /// Index into drag_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DragHitCase drag_hit_cases[] = {
    {5u, 8, 17, 20, 30, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 1u, 0, 2},
    {5u, 9, 17, 20, 30, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 0u, 2, 2},
    {5u, -1, 18, 8, 26, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 0u, 4, 2},
    {5u, -1, 0, 8, 17, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 1u, 6, 2},
    {5u, -1, 0, 7, 19, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 0u, 8, 2},
    {5u, -1, 0, 10, 16, {drag_hit_game, 0}, {-1, 6357008}, {-1, 6357024}, 0u, 10, 2},
    {5u,
     2147483528,
     2147483578,
     2147483528,
     2147483578,
     {drag_hit_game, 0},
     {-1, 6357008},
     {-1, 6357024},
     1u,
     12,
     2},
};

enum DragHitCalled : uint8_t { drag_hit_calls_bounds, drag_hit_calls_cursor };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DragHitCall {
    DragHitCalled called{};
    uint8_t argument_count{};
    DragHitRef arguments[2]{};
    DragHitRef result{};
};

inline constexpr DragHitCall drag_hit_calls[] = {
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
    {drag_hit_calls_bounds, 2, {{-1, 5}, {-2, 0}}, {-1, 1}},
    {drag_hit_calls_cursor, 1, {{-2, 0}}, {-1, 1}},
};

// End of reference cases pxynmnwnzv.
// Reference cases, generated: set xznnrhzrwk, 2 cases. Do not edit by hand.
enum EndChatBuffer : int8_t { end_chat_chat, end_chat_guard, end_chat_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndChatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndChatCase {
    EndChatRef chat_ref{};
    uint8_t chat_open{};
    uint8_t chat_enabled{};
    /// Index into end_chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into end_chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndChatCase end_chat_cases[] = {
    {{end_chat_chat, 0}, 2u, 1u, 0, 2, 0, 8},
    {{end_chat_chat, 0}, 255u, 1u, 2, 2, 8, 7},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EndChatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EndChatChange end_chat_changes[] = {
    {end_chat_chat, 20, 0x00},
    {end_chat_chat, 181, 0x00},
    {end_chat_chat, 20, 0x00},
    {end_chat_chat, 181, 0x00},
};

enum EndChatCalled : uint8_t {
    end_chat_calls_close,
    end_chat_calls_mutex,
    end_chat_calls_enter,
    end_chat_calls_find,
    end_chat_calls_cast,
    end_chat_calls_focus,
    end_chat_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndChatCall {
    EndChatCalled called{};
    uint8_t argument_count{};
    EndChatRef arguments[5]{};
    EndChatRef result{};
};

inline constexpr EndChatCall end_chat_calls[] = {
    {end_chat_calls_close, 1, {{end_chat_chat, 0}}, {-1, 0}},
    {end_chat_calls_mutex, 0, {}, {end_chat_guard, 0}},
    {end_chat_calls_enter, 1, {{end_chat_guard, 0}}, {-1, 0}},
    {end_chat_calls_find, 2, {{-3, 0}, {-3, 0}}, {end_chat_desk, 0}},
    {end_chat_calls_cast,
     5,
     {{end_chat_desk, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {end_chat_desk, 0}},
    {end_chat_calls_focus, 1, {{end_chat_desk, 0}}, {-1, 0}},
    {end_chat_calls_mutex, 0, {}, {end_chat_guard, 0}},
    {end_chat_calls_leave, 1, {{end_chat_guard, 0}}, {-1, 0}},
    {end_chat_calls_close, 1, {{end_chat_chat, 0}}, {-1, 0}},
    {end_chat_calls_mutex, 0, {}, {end_chat_guard, 0}},
    {end_chat_calls_enter, 1, {{end_chat_guard, 0}}, {-1, 0}},
    {end_chat_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {end_chat_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {end_chat_calls_mutex, 0, {}, {end_chat_guard, 0}},
    {end_chat_calls_leave, 1, {{end_chat_guard, 0}}, {-1, 0}},
};

// End of reference cases xznnrhzrwk.
// Reference cases, generated: set znhwqnwwzt, 3 cases. Do not edit by hand.
enum MarkerBuffer : int8_t { marker_drag };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MarkerCase {
    MarkerRef drag_ref{};
    int32_t drag_x{};
    int32_t drag_y{};
    int32_t drag_end_x{};
    int32_t drag_end_y{};
    uint8_t drag_down{};
    /// Index into marker_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MarkerCase marker_cases[] = {
    {{marker_drag, 0}, 55, 54, 51, -19, 0u, 0, 0},
    {{marker_drag, 0}, 27, -90, 51, -19, 1u, 0, 2},
    {{marker_drag, 0}, 2147483647, (-2147483647 - 1), 51, -19, 128u, 2, 2},
};

enum MarkerCalled : uint8_t { marker_calls_solid, marker_calls_line };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MarkerCall {
    MarkerCalled called{};
    uint8_t argument_count{};
    MarkerRef arguments[5]{};
    MarkerRef result{};
};

inline constexpr MarkerCall marker_calls[] = {
    {marker_calls_solid, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {marker_calls_line,
     5,
     {{-1, 27}, {-1, 4294967206}, {-1, 51}, {-1, 4294967277}, {-1, 4278222848}},
     {-1, 0}},
    {marker_calls_solid, 2, {{-2, 0}, {-1, 4286578688}}, {-1, 0}},
    {marker_calls_line,
     5,
     {{-1, 2147483647}, {-1, 2147483648}, {-1, 51}, {-1, 4294967277}, {-1, 4278222848}},
     {-1, 0}},
};

// End of reference cases znhwqnwwzt.
// Reference cases, generated: set nsjryyhpwg, 1 case. Do not edit by hand.
enum PauseLabelBuffer : int8_t {
    pause_label_holder,
    pause_label_banner,
    pause_label_guard,
    pause_label_desk
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PauseLabelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PauseLabelCase {
    PauseLabelRef holder_ref{};
    uint8_t holder_paused{};
    PauseLabelRef holder_label{};
    uint8_t banner_enabled{};
    PauseLabelRef result{};
    /// Index into pause_label_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pause_label_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PauseLabelCase pause_label_cases[] = {
    {{pause_label_holder, 0}, 2u, {-1, 0}, 1u, {pause_label_holder, 0}, 0, 4, 0, 10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PauseLabelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PauseLabelChange pause_label_changes[] = {
    {pause_label_holder, 0, 0x00},
    {pause_label_holder, 2, 0x11},
    {pause_label_holder, 4, 0x38},
    {pause_label_banner, 20, 0x00},
};

enum PauseLabelCalled : uint8_t {
    pause_label_calls_allocate,
    pause_label_calls_init,
    pause_label_calls_mutex,
    pause_label_calls_enter,
    pause_label_calls_find,
    pause_label_calls_cast,
    pause_label_calls_parent,
    pause_label_calls_place,
    pause_label_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PauseLabelCall {
    PauseLabelCalled called{};
    uint8_t argument_count{};
    PauseLabelRef arguments[5]{};
    PauseLabelRef result{};
};

inline constexpr PauseLabelCall pause_label_calls[] = {
    {pause_label_calls_allocate, 1, {{-1, 121}}, {pause_label_banner, 0}},
    {pause_label_calls_init, 1, {{pause_label_banner, 0}}, {pause_label_banner, 0}},
    {pause_label_calls_mutex, 0, {}, {pause_label_guard, 0}},
    {pause_label_calls_enter, 1, {{pause_label_guard, 0}}, {-1, 0}},
    {pause_label_calls_find, 2, {{-3, 0}, {-3, 0}}, {pause_label_desk, 0}},
    {pause_label_calls_cast,
     5,
     {{pause_label_desk, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {pause_label_desk, 0}},
    {pause_label_calls_parent, 2, {{pause_label_banner, 0}, {pause_label_desk, 0}}, {-1, 0}},
    {pause_label_calls_place, 2, {{pause_label_banner, 0}, {-1, 0}}, {-1, 0}},
    {pause_label_calls_mutex, 0, {}, {pause_label_guard, 0}},
    {pause_label_calls_leave, 1, {{pause_label_guard, 0}}, {-1, 0}},
};

// End of reference cases nsjryyhpwg.
// Reference cases, generated: set jpvystxpks, 6 cases. Do not edit by hand.
enum TilesBuffer : int8_t { tiles_panel, tiles_row };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TilesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TilesCase {
    TilesRef panel_ref{};
    int32_t panel_width{};
    int32_t panel_top{};
    TilesRef panel_images{};
    int32_t row_image{};
    uint8_t result{};
    /// Index into tiles_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TilesCase tiles_cases[] = {
    {{tiles_panel, 0}, 33, 77, {tiles_row, 0}, 31, 1u, 0, 5},
    {{tiles_panel, 0}, 32, 77, {tiles_row, 0}, 31, 1u, 5, 4},
    {{tiles_panel, 0}, 1, 77, {tiles_row, 0}, 31, 1u, 9, 3},
    {{tiles_panel, 0}, 0, 77, {tiles_row, 0}, 31, 1u, 12, 2},
    {{tiles_panel, 0}, -1, 77, {tiles_row, 0}, 31, 1u, 14, 2},
    {{tiles_panel, 0}, 1, 77, {tiles_row, 0}, 21, 1u, 16, 3},
};

enum TilesCalled : uint8_t { tiles_calls_size, tiles_calls_draw, tiles_calls_children };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TilesCall {
    TilesCalled called{};
    uint8_t argument_count{};
    TilesRef arguments[5]{};
    TilesRef result{};
};

inline constexpr TilesCall tiles_calls[] = {
    {tiles_calls_size, 3, {{-1, 31}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 17}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 1}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 4294967281}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
    {tiles_calls_size, 3, {{-1, 31}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 16}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 0}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
    {tiles_calls_size, 3, {{-1, 31}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 4294967281}, {-1, 77}, {-1, 16}, {-1, 5}, {-1, 31}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
    {tiles_calls_size, 3, {{-1, 31}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
    {tiles_calls_size, 3, {{-1, 31}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
    {tiles_calls_size, 3, {{-1, 21}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {tiles_calls_draw, 5, {{-1, 0}, {-1, 77}, {-1, 1}, {-1, 5}, {-1, 21}}, {-1, 0}},
    {tiles_calls_children, 1, {{tiles_panel, 0}}, {-1, 0}},
};
// End of reference cases jpvystxpks.
using present::core::PicturePoint;
using present::core::PictureRect;

void check_marker() {
    struct Ink {
        PictureRect box{};
        uint32_t fill{};
        std::array<uint32_t, 5> line{};
        int calls{};
    };

    // Coordinates of the rectangle passed to the fill operation.
    constexpr PictureRect boxes[] = {
        {24, -93, 30, -87}, {2147483644, 2147483645, -2147483646, -2147483645}
    };
    size_t index{};
    for (const auto& row : marker_cases) {
        Ink ink{};
        HudDragHooks hooks{};
        hooks.context = &ink;
        hooks.solid = [](void* p, const PictureRect& box, uint32_t colour) {
            auto& out = *static_cast<Ink*>(p);
            OA_CHECK(out.calls++ == 0);
            out.box = box;
            out.fill = colour;
        };
        hooks.line = [](void* p, int32_t x, int32_t y, int32_t ex, int32_t ey, uint32_t colour) {
            auto& out = *static_cast<Ink*>(p);
            OA_CHECK(out.calls++ == 1);
            out.line = {uint32_t(x), uint32_t(y), uint32_t(ex), uint32_t(ey), colour};
        };
        HudDrag drag{{row.drag_x, row.drag_y}, {row.drag_end_x, row.drag_end_y}, {}, row.drag_down};
        ui_hud_draw_drag_marker(drag, hooks);
        OA_CHECK(uint32_t(ink.calls) == row.call_count);
        if (row.call_count) {
            OA_CHECK(std::memcmp(&ink.box, &boxes[index], sizeof ink.box) == 0);
            ++index;
            const auto* calls = marker_calls + row.first_call;
            OA_CHECK(ink.fill == calls[0].arguments[1].offset);
            for (size_t i = 0; i < 5; ++i)
                OA_CHECK(ink.line[i] == calls[1].arguments[i].offset);
        }
    }
}

void check_cursor() {
    struct Input {
        const DragHitCall* events{};
        PicturePoint cursor{};
        int step{};
    };

    for (const auto& row : drag_hit_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->window = row.game_handle;
        Input input{drag_hit_calls + row.first_call, {128, 87}};
        if (row.game_left == 2147483528)
            input.cursor = {INT32_MIN, INT32_MIN};
        HudDragHooks hooks{};
        hooks.context = &input;
        hooks.bounds = [](void* p, oa_ref32 window) {
            auto& state = *static_cast<Input*>(p);
            OA_CHECK(state.step++ == 0);
            OA_CHECK(state.events[0].called == drag_hit_calls_bounds);
            OA_CHECK(state.events[0].arguments[0].offset == window);
            return PictureRect{120, 70, 480, 360};
        };
        hooks.cursor = [](void* p) {
            auto& state = *static_cast<Input*>(p);
            OA_CHECK(state.step++ == 1);
            OA_CHECK(state.events[1].called == drag_hit_calls_cursor);
            return state.cursor;
        };
        hooks.inside = [](void*, const PictureRect& area, int32_t x, int32_t y) -> int32_t {
            return x >= area.x1 && y >= area.y1 && x <= area.x2 && y <= area.y2;
        };
        const PictureRect area{row.game_left, row.game_top, row.game_right, row.game_bottom};
        OA_CHECK(uint8_t(ui_hud_cursor_in_drag_area(*game, area, hooks)) == row.result);
        OA_CHECK(uint32_t(input.step) == row.call_count);
    }
}

struct Display {
    gui::DesktopRecords records{};
    SelectionDesktop desktop{};
    KingdomsUiBlock focus{};
    BottomBar bar{};
    KingdomsStatic banner{};
    KingdomsWindow slots[6]{};
    gui::AnimStatic labels[4]{};
    std::array<oa_ref32, 10> children{};
    std::array<int32_t, 2> frames{};
    std::array<std::string, 6> names{
        "UnitInfo1", "HealthBar", "ManaBar", "UnitInfo2", "HealthBar", "ManaBar"
    };
    std::vector<std::pair<oa_ref32, void*>> objects{};
    std::vector<int> events{};
    std::vector<uint32_t> allocations{};
    std::vector<oa_ref32> controls{};
    bool fail{};
    bool found{true};
    bool locked{};
    SelectionHooks lookup{};

    static Display& get(void* p) { return *static_cast<Display*>(p); }

    Display() {
        records.desktop = 1;
        desktop.panel.font_id = -1;
        objects = {{1, &focus}, {2, &desktop.panel}, {3, &bar.panel}, {4, &banner}};
        for (int i = 0; i < 6; ++i) {
            objects.emplace_back(10 + i, &slots[i]);
            slots[i].name = i + 1;
        }
        for (int i = 0; i < 4; ++i)
            objects.emplace_back(20 + i, &labels[i]);
        for (int i = 0; i < 10; ++i)
            objects.emplace_back(100 + 4 * i, &children[i]);
        for (int i = 0; i < 2; ++i)
            objects.emplace_back(200 + 4 * i, &frames[i]);
        desktop.panel.children_begin = desktop.panel.children_end = 100;
        desktop.panel.children_cap = 108;
        auto& store = records.store;
        store.context = this;
        store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            for (auto [id, object] : get(p).objects)
                if (id == ref)
                    return static_cast<uint8_t*>(object);
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* p, const void* object) -> oa_ref32 {
            for (auto [id, byte] : get(p).objects)
                if (byte == object)
                    return id;
            OA_CHECK(false);
            return 0;
        };
        store.name_text = [](void* p, oa_ref32 ref) { return get(p).names.at(ref - 1).data(); };
        store.allocate = [](void* p, uint32_t bytes) -> oa_ref32 {
            auto& d = get(p);
            d.allocations.push_back(bytes);
            if (bytes == 121)
                return 4;
            return d.fail ? 0 : 19 + static_cast<oa_ref32>(d.allocations.size());
        };
        auto& h = records.hooks;
        h.context = this;
        h.desktop_remove = [](void* p, oa_ref32 id) { get(p).events.push_back(100 + int(id)); };
        h.is_class = [](void* p, oa_ref32 ref, const char* kind) {
            OA_CHECK(std::string_view(kind) == "Static");
            get(p).controls.push_back(ref);
            return true;
        };
        h.dispatch = [](void* p, oa_ref32 id, const gui::WindowMessage* msg) {
            auto& d = get(p);
            OA_CHECK(d.locked && id == 2 && msg->code == 4);
            d.events.push_back(4);
            return true;
        };
        lookup.context = this;
        lookup.get_lock = [](void* p) -> oa_ref32 {
            get(p).events.push_back(1);
            return 7;
        };
        lookup.acquire = [](void* p, oa_ref32 lock) -> oa_ref32 {
            auto& d = get(p);
            OA_CHECK(lock == 7 && !d.locked);
            d.locked = true;
            d.events.push_back(2);
            return 9;
        };
        lookup.release = [](void* p, oa_ref32 lock) {
            auto& d = get(p);
            OA_CHECK(lock == 7 && d.locked);
            d.locked = false;
            d.events.push_back(5);
        };
        lookup.find_desktop = [](void* p, const char* name, const char* kind) {
            auto& d = get(p);
            OA_CHECK(
                d.locked && std::string_view(name) == "InGameDesktop" &&
                std::string_view(kind) == "Panel"
            );
            d.events.push_back(3);
            return d.found ? &d.desktop : nullptr;
        };
    }
};

void check_tiles() {
#ifndef _WIN32
    check_aborts([] {
        Display d;
        d.bar.panel.width = 32;
        d.bar.panel.frame_begin = 200;
        d.frames = {99, 42};
        UnitBarHooks hooks{};
        hooks.measure = [](void*, int32_t, int32_t& w, int32_t& h) {
            w = 0;
            h = 5;
        };
        d.records.hooks.draw_image = [](void*, int32_t, int32_t, int32_t, int32_t, int32_t) {
            _exit(1);
        };
        (void)ui_hud_draw_bottom_bar(d.bar, d.records, hooks);
    });
#endif
    for (const auto& row : tiles_cases) {
        Display d;
        d.frames = {99, row.row_image};
        auto& panel = d.bar.panel;
        panel.width = row.panel_width;
        panel.top = row.panel_top;
        panel.frame_begin = 200;
        panel.children_begin = 108;
        panel.children_end = 112;
        d.children[2] = 10;
        UnitBarHooks hooks{};
        hooks.context = &d;
        hooks.measure = [](void* p, int32_t id, int32_t& w, int32_t& h) {
            auto& out = Display::get(p);
            out.events.push_back(id);
            w = id == 21 ? 1 : 16;
            h = 5;
        };
        d.records.hooks.draw_image =
            [](void* p, int32_t x, int32_t y, int32_t w, int32_t h, int32_t id) {
                auto& events = Display::get(p).events;
                events.insert(events.end(), {x, y, w, h, id});
            };
        d.records.hooks.handle =
            [](void* p, oa_ref32 id, int32_t code, const gui::WindowMessage* msg) {
                OA_CHECK(id == 10 && code == 1 && msg == nullptr);
                Display::get(p).events.push_back(-1);
                return true;
            };
        OA_CHECK(uint8_t(ui_hud_draw_bottom_bar(d.bar, d.records, hooks)) == row.result);
        std::vector<int> expected;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = tiles_calls[row.first_call + i];
            if (call.called == tiles_calls_children)
                expected.push_back(-1);
            else if (call.called == tiles_calls_size)
                expected.push_back(static_cast<int>(call.arguments[0].offset));
            else
                for (auto arg : call.arguments)
                    expected.push_back(static_cast<int32_t>(arg.offset));
        }
        OA_CHECK(d.events == expected);
    }
}

void check_chat() {
    for (const auto& row : end_chat_cases) {
        Display d;
        HudChat chat{};
        chat.entering = row.chat_open;
        chat.dialog.window.enabled = row.chat_enabled;
        auto expected = chat;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto change = end_chat_changes[row.first_change + i];
            reinterpret_cast<uint8_t*>(&expected)[change.offset] = change.value;
        }
        const auto* calls = end_chat_calls + row.first_call;
        d.found = calls[3].result.buffer == end_chat_desk;
        std::vector<int> events;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            switch (calls[i].called) {
            case end_chat_calls_mutex:
                events.push_back(1);
                break;
            case end_chat_calls_enter:
                events.push_back(2);
                break;
            case end_chat_calls_find:
                events.push_back(3);
                break;
            case end_chat_calls_focus:
                events.push_back(4);
                break;
            case end_chat_calls_leave:
                events.push_back(5);
                break;
            default:
                break;
            }
        }
        gui::OpenWindowCounts counts{4, 2};
        ui_hud_query_desktop_slot(chat, counts, d.records, d.lookup);
        OA_CHECK(std::memcmp(&chat, &expected, sizeof chat) == 0);
        OA_CHECK(counts.shown == 3 && counts.covering == 2);
        OA_CHECK(d.events == events && !d.locked);
    }
}

void check_pause() {
    for (const auto& row : pause_label_cases) {
        Display d;
        auto game = std::make_unique<KingdomsGame>();
        KingdomsMatchSettings settings{};
        frontend::screens::ScreenMenuState counts{};
        frontend::screens::ScreenHooks screen{};
        frontend::DialogHooks dialogs{};
        ingame_menus::MenuHooks menu_hooks{};
        ingame_menus::Menus menus{*game, settings, counts, screen, dialogs, d.records, menu_hooks};
        menus.banner_calls = 37;
        screen.context = &d;
        screen.construct_static = [](void* p, KingdomsWindow& banner) {
            OA_CHECK(&banner == &Display::get(p).banner);
            Display::get(p).events.push_back(6);
        };
        screen.file_size = [](void*, const char* path) -> uint32_t {
            OA_CHECK(std::string_view(path).ends_with("PausedText.gui"));
            return 12;
        };
        screen_stream(screen);
        screen.load_static = [](void*, KingdomsWindow& w, oa_ref32) {
            w.enabled = 1;
            w.width = 32;
            w.height = 12;
        };
        frontend::profiles::WindowHooks windows{};
        windows.context = &d;
        windows.move = [](void* p, KingdomsWindow& w, int32_t x, int32_t y) {
            auto& display = Display::get(p);
            OA_CHECK(display.locked && &w == &display.banner && w.enabled == 1 && w.parent == 2);
            w.left = x;
            w.top = y;
            display.events.push_back(7);
        };
        PauseLabel holder{row.holder_paused, 0};
        const auto* calls = pause_label_calls + row.first_call;
        OA_CHECK(
            &ui_hud_query_desktop_child(holder, menus, d.lookup, {640, 480}, windows) == &holder
        );
        OA_CHECK(d.allocations.size() == 1 && d.allocations[0] == calls[0].arguments[0].offset);
        OA_CHECK(holder.paused == pause_label_changes[row.first_change].value && holder.label == 4);
        OA_CHECK(
            d.banner.enabled == pause_label_changes[row.first_change + row.change_count - 1].value
        );
        OA_CHECK(d.banner.calls == 37 && d.banner.left == 240 && d.banner.top == 210);
        OA_CHECK(d.children[0] == 4 && !d.locked);
        OA_CHECK((d.events == std::vector<int>{6, 1, 2, 3, 104, 7, 1, 5}));
    }
}

void check_construct() {
    for (const auto& row : bottom_cases) {
        Display d;
        d.bar.picture_type = row.bar_type;
        d.fail = true;
        d.records.hooks.desktop_remove = [](void* p, oa_ref32 id) {
            auto& display = Display::get(p);
            display.events.push_back(100 + int(id));
            display.children[2] = 10;
            display.children[3] = 11;
            display.bar.panel.children_begin = 108;
            display.bar.panel.children_end = 112;
            display.slots[0].children_begin = 112;
            display.slots[0].children_end = 116;
        };
        KingdomsPanel loaded{};
        loaded.parent = 2;
        loaded.close = row.loaded_close;
        loaded.left = 51;
        UnitBarHooks hooks{};
        hooks.panel_calls = 78;
        hooks.bar_calls = 41;
        hooks.panels.context = &d;
        hooks.panels.construct_window = [](void* p, KingdomsWindow& w) -> KingdomsWindow& {
            OA_CHECK(&w == &Display::get(p).bar.panel);
            Display::get(p).events.push_back(9);
            return w;
        };
        hooks.animation.context = &d;
        hooks.animation.widget_type = [](void* p, KingdomsWindow& source) -> int32_t {
            auto& display = Display::get(p);
            OA_CHECK(display.bar.panel.calls == 41 && !display.bar.picture_type);
            OA_CHECK(source.left == 51 && !source.close);
            display.events.push_back(10);
            return 8;
        };
        hooks.animation.write_fields = [](void* p, KingdomsWindow& source, std::ostream& fields) {
            Display::get(p).events.push_back(11);
            fields << "5 1 " << int32_t(source.left) << " 29 61 23 1 0 0 0 0 0 0 0 0 0 0";
        };
        const auto* calls = bottom_calls + row.first_call;
        OA_CHECK(calls[5].arguments[1].buffer == row.loaded_parent.buffer);
        OA_CHECK(&d.bar.construct(loaded, d.records, hooks) == &d.bar);
        OA_CHECK(d.bar.panel.parent == 2 && d.children[0] == 3);
        OA_CHECK(d.bar.panel.calls == 41 && d.bar.panel.left == 51 && d.bar.panel.top == 29);
        OA_CHECK(d.bar.panel.width == 61 && d.bar.panel.height == 23 && d.bar.panel.enabled);
        OA_CHECK(
            d.bar.picture_type == 0 &&
            loaded.close == bottom_changes[row.first_change + row.change_count - 1].value
        );
        OA_CHECK((d.events == std::vector<int>{9, 10, 11, 103}));
        OA_CHECK(calls[6].called == bottom_calls_bars);
        OA_CHECK(d.controls == std::vector<oa_ref32>{11});
        OA_CHECK(d.allocations.size() == 1);
    }
}

struct LabelRows {
    gui::AnimRange states[2]{};
    uint32_t flags[2]{};
    int32_t images[2]{};
    gui::AnimBuffer<int32_t> pictures[2]{{400, {images, 1}}, {404, {images + 1, 1}}};
    KingdomsProgress child{};

    gui::AnimStore rows() { return {{250, states}, {300, flags}, pictures}; }
};

struct Progress {
    LabelRows labels[4]{};
    KingdomsUi ui{};
    int32_t handles[2]{-1, -1};
    std::vector<oa_ref32> names{};
    size_t next{};
    size_t children{};

    static Progress& get(void* p) { return *static_cast<Progress*>(p); }

    UnitBarHooks hooks() {
        UnitBarHooks h{};
        h.context = this;
        h.storage = [](void* p, gui::AnimStatic&) {
            auto& state = get(p);
            return state.labels[state.next++].rows();
        };
        auto& a = h.animation;
        a.context = this;
        a.static_init = [](void*, KingdomsWindow& w) { w = {}; };
        a.resize_states = [](void*, KingdomsWindow& w, int32_t count) { w.state_count = count; };
        a.set_state = [](void*, KingdomsWindow& w, int32_t index) { w.state_index = index; };
        a.set_width = [](void*, KingdomsWindow& w, int32_t width) { w.width = width; };
        a.set_height = [](void*, KingdomsWindow& w, int32_t height) { w.height = height; };
        a.shown = [](void*, const KingdomsWindow& w) { return w.enabled != 0; };
        a.set_name = [](void* p, KingdomsWindow& w, oa_ref32 name) {
            get(p).names.push_back(name);
            w.name = name;
        };
        a.set_parent = [](void*, KingdomsWindow& w, oa_ref32 parent) { w.parent = parent; };
        a.acquire = [](void* p) -> const KingdomsUi& { return get(p).ui; };
        a.handles = [](void* p, oa_ref32) -> std::span<const int32_t> { return get(p).handles; };
        a.images.copy_indexed_strings = [](void*,
                                           oa_ref32,
                                           int32_t,
                                           oa_ref32& file,
                                           oa_ref32& label,
                                           uint32_t& tag,
                                           uint32_t& kind) {
            file = label = 0;
            tag = kind = 0;
        };
        a.take_name = [](void*, oa_ref32) { return std::string{}; };
        a.label = [](void*, const KingdomsUi&, int32_t) { return std::string{}; };
        a.state_text = [](void*, KingdomsWindow&, int32_t, const char*, int32_t) {};
        a.unlock = [](void*) {};
        auto& widget = h.widgets;
        widget.context = this;
        widget.make_progress = [](void* p, uint32_t bytes) {
            OA_CHECK(bytes == 134);
            auto& state = get(p);
            return &state.labels[state.children++].child;
        };
        widget.create_progress = [](void*, KingdomsProgress& child) { return &child; };
        widget.place_child = [](void*,
                                KingdomsProgress*,
                                const char* name,
                                int32_t,
                                int32_t,
                                int32_t,
                                int32_t,
                                KingdomsWindow*,
                                int32_t) { OA_CHECK(std::string_view(name) == "ProgressBar"); };
        widget.set_colour = [](void*, KingdomsProgress*, int32_t, int32_t, int32_t, int32_t) {};
        return h;
    }
};

void check_bars() {
    for (const auto& row : bar_slots_cases) {
        Display d;
        Progress progress;
        auto hooks = progress.hooks();
        const auto* calls = bar_slots_calls + row.first_call;
        std::vector<uint32_t> expected;
        std::vector<oa_ref32> labels;
        std::vector<oa_ref32> controls;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            auto& event = calls[i];
            if (event.called == bar_slots_calls_allocate) {
                d.fail = event.result.buffer == -1;
                expected.push_back(static_cast<uint32_t>(event.arguments[0].offset));
            } else if (event.called == bar_slots_calls_wrap)
                labels.push_back(static_cast<oa_ref32>(1 + event.arguments[1].offset / 121));
            else if (event.called == bar_slots_calls_cast)
                controls.push_back(static_cast<oa_ref32>(10 + event.arguments[0].offset / 121));
        }
        if (calls[0].result.buffer == bar_slots_slots) {
            d.children = {0, 0, 10, 13, 11, 12, 14, 15};
            d.bar.panel.children_begin = 108;
            d.bar.panel.children_end = 116;
            d.slots[0].children_begin = 116;
            d.slots[0].children_end = 124;
            d.slots[3].children_begin = 124;
            d.slots[3].children_end = 132;
            for (auto& slot : d.slots)
                slot.state_count = 2;
        }
        ui_hud_place_unit_bars(d.bar, d.records, hooks);
        OA_CHECK(d.controls == controls && d.allocations == expected);
        OA_CHECK(progress.names == labels && progress.children == labels.size());
        for (auto id : controls)
            OA_CHECK(d.slots[id - 10].close == !d.fail);
    }
}

void check_bar() {
    check_marker();
    check_cursor();
    check_tiles();
    check_chat();
    check_pause();
    check_construct();
    check_bars();
}

} // namespace bar_tests

namespace card_tests {
// Reference cases, generated: set mvpgvpzgtm, 19 cases. Do not edit by hand.
enum CardButtonsBuffer : int8_t {
    card_buttons_panel,
    card_buttons_menu,
    card_buttons_game,
    card_buttons_units,
    card_buttons_defs,
    card_buttons_weapons,
    card_buttons_primary,
    card_buttons_secondary,
    card_buttons_special
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CardButtonsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CardButtonsCase {
    CardButtonsRef root{};
    CardButtonsRef game_units{};
    CardButtonsRef game_last{};
    CardButtonsRef units_defn{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_mana{};
    CardButtonsRef units_primary{};
    CardButtonsRef units_secondary{};
    CardButtonsRef units_special{};
    uint32_t defs_special{};
    /// Bit pattern.
    uint32_t weapons_first{};
    /// Bit pattern.
    uint32_t weapons_second{};
    /// Bit pattern.
    uint32_t weapons_third{};
    uint8_t primary_enabled{};
    CardButtonsRef primary_table{};
    int32_t primary_brush{};
    int32_t primary_state{};
    int32_t primary_count{};
    CardButtonsRef primary_frames{};
    uint8_t secondary_enabled{};
    CardButtonsRef secondary_table{};
    int32_t secondary_brush{};
    int32_t secondary_state{};
    int32_t secondary_count{};
    CardButtonsRef secondary_frames{};
    uint8_t special_enabled{};
    CardButtonsRef special_table{};
    int32_t special_brush{};
    int32_t special_state{};
    int32_t special_count{};
    CardButtonsRef special_frames{};
    CardButtonsRef game_ref{};
    uint32_t selected{};
    uint16_t slot{};
    bool selected_written{};
    uint32_t selected_after{};
    bool slot_written{};
    uint16_t slot_after{};
    /// Index into card_buttons_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_buttons_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CardButtonsCase card_buttons_cases[] = {
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x40c00000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     0,
     1,
     0,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     1090519040u,
     0x40e00000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     1,
     2,
     4,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     3,
     3,
     8,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     3238002688u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     6,
     3,
     12,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x40c00000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     9,
     3,
     16,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     1090519040u,
     0x40e00000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     12,
     2,
     20,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     2,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     14,
     1,
     24,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x40c00000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     1,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     1,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     1,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     15,
     2,
     28,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     1u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     17,
     0,
     32,
     1},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777217u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     17,
     3,
     33,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     33554432u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     20,
     0,
     37,
     1},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     2u,
     1u,
     false,
     0,
     false,
     0,
     20,
     0,
     38,
     1},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     0u,
     false,
     0,
     false,
     0,
     20,
     0,
     39,
     1},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     16777216u,
     0x41100000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     2u,
     false,
     0,
     false,
     0,
     20,
     0,
     40,
     1},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {-1, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     20,
     2,
     41,
     3},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {-1, 0},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     22,
     2,
     44,
     3},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {-1, 0},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     24,
     2,
     47,
     3},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     26,
     1,
     50,
     4},
    {{card_buttons_panel, 0},
     {card_buttons_units, 0},
     {card_buttons_units, 312},
     {card_buttons_defs, 0},
     2164260864u,
     0x41000000u,
     {card_buttons_weapons, 0},
     {card_buttons_weapons, 216},
     {card_buttons_weapons, 432},
     16u,
     0x40c00000u,
     0x40e00000u,
     0x41000000u,
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     0,
     3,
     {-1, 0},
     {card_buttons_game, 0},
     1u,
     1u,
     false,
     0,
     false,
     0,
     27,
     0,
     54,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CardButtonsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CardButtonsChange card_buttons_changes[] = {
    {card_buttons_primary, 60, 0x01},   {card_buttons_primary, 60, 0x02},
    {card_buttons_secondary, 60, 0x01}, {card_buttons_primary, 60, 0x02},
    {card_buttons_secondary, 60, 0x02}, {card_buttons_special, 60, 0x01},
    {card_buttons_primary, 60, 0x02},   {card_buttons_secondary, 60, 0x02},
    {card_buttons_special, 60, 0x02},   {card_buttons_primary, 60, 0x01},
    {card_buttons_secondary, 60, 0x00}, {card_buttons_special, 60, 0x00},
    {card_buttons_secondary, 60, 0x01}, {card_buttons_special, 60, 0x00},
    {card_buttons_special, 60, 0x01},   {card_buttons_secondary, 60, 0x00},
    {card_buttons_special, 60, 0x00},   {card_buttons_primary, 60, 0x01},
    {card_buttons_secondary, 60, 0x02}, {card_buttons_special, 60, 0x02},
    {card_buttons_secondary, 60, 0x02}, {card_buttons_special, 60, 0x01},
    {card_buttons_primary, 60, 0x02},   {card_buttons_special, 60, 0x01},
    {card_buttons_primary, 60, 0x02},   {card_buttons_secondary, 60, 0x02},
    {card_buttons_secondary, 60, 0x02},
};

enum CardButtonsCalled : uint8_t { card_buttons_calls_find };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CardButtonsCall {
    CardButtonsCalled called{};
    uint8_t argument_count{};
    CardButtonsRef arguments[3]{};
    CardButtonsRef result{};
};

inline constexpr CardButtonsCall card_buttons_calls[] = {
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_special, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_primary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_menu, 0}},
    {card_buttons_calls_find, 3, {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_buttons_calls_find,
     3,
     {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}},
     {card_buttons_secondary, 0}},
    {card_buttons_calls_find, 3, {{card_buttons_menu, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_buttons_calls_find, 3, {{card_buttons_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases mvpgvpzgtm.
// Reference cases, generated: set wmqgztswwx, 4 cases. Do not edit by hand.
enum CardFeatureBuffer : int8_t {
    card_feature_feature,
    card_feature_panel,
    card_feature_prefs,
    card_feature_options,
    card_feature_table,
    card_feature_label,
    card_feature_health,
    card_feature_mana,
    card_feature_experience,
    card_feature_health_back,
    card_feature_mana_back,
    card_feature_kills
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CardFeatureRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CardFeatureCase {
    CardFeatureRef definition{};
    CardFeatureRef root{};
    CardFeatureRef prefs_options{};
    uint8_t options_details{};
    uint8_t options_names{};
    uint8_t label_enabled{};
    CardFeatureRef label_table{};
    int32_t label_brush{};
    int32_t label_state{};
    int32_t label_count{};
    CardFeatureRef label_frames{};
    uint8_t health_enabled{};
    CardFeatureRef health_table{};
    int32_t health_brush{};
    int32_t health_state{};
    int32_t health_count{};
    CardFeatureRef health_frames{};
    uint8_t mana_enabled{};
    CardFeatureRef mana_table{};
    int32_t mana_brush{};
    int32_t mana_state{};
    int32_t mana_count{};
    CardFeatureRef mana_frames{};
    uint8_t experience_enabled{};
    CardFeatureRef experience_table{};
    int32_t experience_brush{};
    int32_t experience_state{};
    int32_t experience_count{};
    CardFeatureRef experience_frames{};
    uint8_t health_back_enabled{};
    CardFeatureRef health_back_table{};
    int32_t health_back_brush{};
    int32_t health_back_state{};
    int32_t health_back_count{};
    CardFeatureRef health_back_frames{};
    uint8_t mana_back_enabled{};
    CardFeatureRef mana_back_table{};
    int32_t mana_back_brush{};
    int32_t mana_back_state{};
    int32_t mana_back_count{};
    CardFeatureRef mana_back_frames{};
    uint8_t kills_enabled{};
    CardFeatureRef kills_table{};
    int32_t kills_brush{};
    int32_t kills_state{};
    int32_t kills_count{};
    CardFeatureRef kills_frames{};
    CardFeatureRef settings{};
    /// Index into card_feature_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_feature_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CardFeatureCase card_feature_cases[] = {
    {{card_feature_feature, 0},
     {card_feature_panel, 0},
     {card_feature_options, 0},
     0u,
     1u,
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_feature_prefs, 0},
     0,
     7,
     0,
     13},
    {{card_feature_feature, 0},
     {card_feature_panel, 0},
     {card_feature_options, 0},
     1u,
     0u,
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_feature_prefs, 0},
     7,
     7,
     13,
     13},
    {{card_feature_feature, 0},
     {card_feature_panel, 0},
     {card_feature_options, 0},
     1u,
     1u,
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_feature_prefs, 0},
     14,
     7,
     26,
     14},
    {{card_feature_feature, 0},
     {card_feature_panel, 0},
     {card_feature_options, 0},
     2u,
     3u,
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_feature_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_feature_prefs, 0},
     21,
     5,
     40,
     10},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CardFeatureChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CardFeatureChange card_feature_changes[] = {
    {card_feature_label, 20, 0x01},       {card_feature_health, 20, 0x00},
    {card_feature_mana, 20, 0x00},        {card_feature_experience, 20, 0x00},
    {card_feature_health_back, 20, 0x00}, {card_feature_mana_back, 20, 0x00},
    {card_feature_kills, 20, 0x00},       {card_feature_label, 20, 0x01},
    {card_feature_health, 20, 0x00},      {card_feature_mana, 20, 0x00},
    {card_feature_experience, 20, 0x00},  {card_feature_health_back, 20, 0x00},
    {card_feature_mana_back, 20, 0x00},   {card_feature_kills, 20, 0x00},
    {card_feature_label, 20, 0x01},       {card_feature_health, 20, 0x00},
    {card_feature_mana, 20, 0x00},        {card_feature_experience, 20, 0x00},
    {card_feature_health_back, 20, 0x00}, {card_feature_mana_back, 20, 0x00},
    {card_feature_kills, 20, 0x00},       {card_feature_health, 20, 0x00},
    {card_feature_mana, 20, 0x00},        {card_feature_experience, 20, 0x00},
    {card_feature_health_back, 20, 0x00}, {card_feature_mana_back, 20, 0x00},
};

enum CardFeatureCalled : uint8_t {
    card_feature_calls_find,
    card_feature_calls_cast,
    card_feature_calls_caption,
    card_feature_calls_lookup
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CardFeatureCall {
    CardFeatureCalled called{};
    uint8_t argument_count{};
    CardFeatureRef arguments[5]{};
    CardFeatureRef result{};
};

inline constexpr CardFeatureCall card_feature_calls[] = {
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health_back, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana_back, 0}},
    {card_feature_calls_lookup, 1, {{card_feature_feature, 128}}, {card_feature_feature, 128}},
    {card_feature_calls_caption,
     3,
     {{card_feature_label, 0}, {card_feature_feature, 128}, {-1, 1}},
     {-1, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-1, 0}},
     {card_feature_kills, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health_back, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana_back, 0}},
    {card_feature_calls_lookup, 1, {{card_feature_feature, 128}}, {card_feature_feature, 128}},
    {card_feature_calls_caption,
     3,
     {{card_feature_label, 0}, {card_feature_feature, 128}, {-1, 1}},
     {-1, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-1, 0}},
     {card_feature_kills, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_label, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health_back, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana_back, 0}},
    {card_feature_calls_lookup, 1, {{card_feature_feature, 128}}, {card_feature_feature, 128}},
    {card_feature_calls_lookup, 1, {{card_feature_feature, 0}}, {card_feature_feature, 0}},
    {card_feature_calls_caption, 3, {{card_feature_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-1, 0}},
     {card_feature_kills, 0}},
    {card_feature_calls_find, 3, {{card_feature_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_feature_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_health, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_mana, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_cast,
     5,
     {{card_feature_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_feature_experience, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_health_back, 0}},
    {card_feature_calls_find,
     3,
     {{card_feature_panel, 0}, {-3, 0}, {-3, 0}},
     {card_feature_mana_back, 0}},
};

// End of reference cases wmqgztswwx.
// Reference cases, generated: set kvnpjqxtpj, 13 cases. Do not edit by hand.
enum CardUnitBuffer : int8_t {
    card_unit_bar,
    card_unit_panel,
    card_unit_game,
    card_unit_mode,
    card_unit_unit,
    card_unit_player,
    card_unit_defs,
    card_unit_extra,
    card_unit_table,
    card_unit_images,
    card_unit_label,
    card_unit_health,
    card_unit_mana,
    card_unit_experience,
    card_unit_health_back,
    card_unit_mana_back,
    card_unit_picture,
    card_unit_kills
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CardUnitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CardUnitCase {
    CardUnitRef self{};
    CardUnitRef selected{};
    CardUnitRef root{};
    uint16_t bar_kind{};
    CardUnitRef game_defs{};
    CardUnitRef game_mode{};
    uint32_t mode_value{};
    uint16_t unit_kind{};
    CardUnitRef unit_extra{};
    int16_t unit_health{};
    CardUnitRef unit_defn{};
    CardUnitRef unit_player{};
    /// Bit pattern.
    uint32_t unit_mana{};
    uint16_t unit_kills{};
    uint32_t player_occupied{};
    uint8_t player_status{};
    uint32_t defs_health{};
    /// Bit pattern.
    uint32_t defs_cap{};
    uint32_t defs_flags{};
    int32_t images_first{};
    int32_t images_second{};
    uint8_t label_enabled{};
    CardUnitRef label_table{};
    int32_t label_brush{};
    int32_t label_state{};
    int32_t label_count{};
    CardUnitRef label_frames{};
    uint8_t health_enabled{};
    CardUnitRef health_table{};
    int32_t health_brush{};
    int32_t health_state{};
    int32_t health_count{};
    CardUnitRef health_frames{};
    uint8_t mana_enabled{};
    CardUnitRef mana_table{};
    int32_t mana_brush{};
    int32_t mana_state{};
    int32_t mana_count{};
    CardUnitRef mana_frames{};
    uint8_t experience_enabled{};
    CardUnitRef experience_table{};
    int32_t experience_brush{};
    int32_t experience_state{};
    int32_t experience_count{};
    CardUnitRef experience_frames{};
    uint8_t health_back_enabled{};
    CardUnitRef health_back_table{};
    int32_t health_back_brush{};
    int32_t health_back_state{};
    int32_t health_back_count{};
    CardUnitRef health_back_frames{};
    uint8_t mana_back_enabled{};
    CardUnitRef mana_back_table{};
    int32_t mana_back_brush{};
    int32_t mana_back_state{};
    int32_t mana_back_count{};
    CardUnitRef mana_back_frames{};
    uint8_t picture_enabled{};
    CardUnitRef picture_table{};
    int32_t picture_brush{};
    int32_t picture_state{};
    int32_t picture_count{};
    CardUnitRef picture_frames{};
    uint8_t kills_enabled{};
    CardUnitRef kills_table{};
    int32_t kills_brush{};
    int32_t kills_state{};
    int32_t kills_count{};
    CardUnitRef kills_frames{};
    CardUnitRef game_ref{};
    /// Index into card_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into card_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CardUnitCase card_unit_cases[] = {
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     1u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     0u,
     1u,
     {-1, 0},
     33,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x00000000u,
     0u,
     1u,
     1u,
     101u,
     0x00000000u,
     0u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     0,
     12,
     0,
     17},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {card_unit_extra, 0},
     32,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x40dccccdu,
     17u,
     1u,
     1u,
     101u,
     0x41280000u,
     131072u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     2,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     12,
     20,
     17,
     29},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     67,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x414e6666u,
     5u,
     1u,
     2u,
     101u,
     0x4121999au,
     262144u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     32,
     22,
     46,
     23},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     2u,
     1u,
     {card_unit_extra, 0},
     66,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0xc0200000u,
     7u,
     0u,
     1u,
     101u,
     0xc114cccdu,
     393216u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     54,
     22,
     69,
     23},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     1u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     -1,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x00000000u,
     300u,
     1u,
     1u,
     101u,
     0x00000000u,
     0u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     76,
     12,
     92,
     18},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     128,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x00000000u,
     1u,
     1u,
     1u,
     101u,
     0x41200000u,
     65536u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     88,
     19,
     110,
     29},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     1u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     4u,
     1u,
     {-1, 0},
     0,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x3f800000u,
     2u,
     1u,
     0u,
     101u,
     0x00000000u,
     393216u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     107,
     12,
     139,
     17},
    {{card_unit_bar, 0},
     {-1, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     0u,
     1u,
     {-1, 0},
     0,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x00000000u,
     0u,
     0u,
     0u,
     0u,
     0x00000000u,
     0u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     119,
     8,
     156,
     12},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     1,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x40000000u,
     0u,
     1u,
     1u,
     3u,
     0x7fc00000u,
     1u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     127,
     16,
     168,
     25},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     2,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x3f800000u,
     3u,
     1u,
     1u,
     3u,
     0x40000000u,
     131072u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     143,
     21,
     193,
     24},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     1,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x40000000u,
     1u,
     1u,
     0u,
     1u,
     0x3f000000u,
     1u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     164,
     21,
     217,
     23},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     0u,
     1u,
     {-1, 0},
     2,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x3f800000u,
     4u,
     1u,
     1u,
     4u,
     0xbf000000u,
     0u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     185,
     5,
     240,
     15},
    {{card_unit_bar, 0},
     {card_unit_unit, 0},
     {card_unit_panel, 0},
     0u,
     {card_unit_defs, 0},
     {card_unit_mode, 0},
     3u,
     1u,
     {-1, 0},
     0,
     {card_unit_defs, 676},
     {card_unit_player, 0},
     0x3f800000u,
     0u,
     1u,
     1u,
     2147483648u,
     0x3f800000u,
     131072u,
     5,
     6,
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {card_unit_images, 0},
     2u,
     {card_unit_table, 0},
     -1,
     0,
     3,
     {-1, 0},
     {card_unit_game, 0},
     190,
     21,
     255,
     23},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CardUnitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CardUnitChange card_unit_changes[] = {
    {card_unit_label, 20, 0x01},       {card_unit_health, 20, 0x01},
    {card_unit_health, 24, 0x07},      {card_unit_health, 25, 0x00},
    {card_unit_health, 26, 0x00},      {card_unit_health, 27, 0x00},
    {card_unit_mana, 20, 0x00},        {card_unit_experience, 20, 0x00},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x00},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x00},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 0, 0x22},
    {card_unit_images, 4, 0x22},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x01},  {card_unit_experience, 60, 0x00},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x01},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x01},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 4, 0xff},
    {card_unit_images, 5, 0xff},       {card_unit_images, 6, 0xff},
    {card_unit_images, 7, 0xff},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x01},  {card_unit_experience, 60, 0x01},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x01},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x00},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 4, 0xff},
    {card_unit_images, 5, 0xff},       {card_unit_images, 6, 0xff},
    {card_unit_images, 7, 0xff},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x01},  {card_unit_experience, 60, 0x02},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x01},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x00},
    {card_unit_label, 20, 0x01},       {card_unit_health, 20, 0x01},
    {card_unit_health, 24, 0x07},      {card_unit_health, 25, 0x00},
    {card_unit_health, 26, 0x00},      {card_unit_health, 27, 0x00},
    {card_unit_mana, 20, 0x00},        {card_unit_experience, 20, 0x00},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x00},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x01},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 0, 0x22},
    {card_unit_images, 4, 0x22},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x01},  {card_unit_health_back, 20, 0x01},
    {card_unit_mana_back, 20, 0x01},   {card_unit_picture, 20, 0x01},
    {card_unit_kills, 20, 0x01},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x00},
    {card_unit_experience, 20, 0x00},  {card_unit_health_back, 20, 0x01},
    {card_unit_mana_back, 20, 0x00},   {card_unit_picture, 20, 0x01},
    {card_unit_kills, 20, 0x00},       {card_unit_label, 20, 0x00},
    {card_unit_health, 20, 0x00},      {card_unit_mana, 20, 0x00},
    {card_unit_experience, 20, 0x00},  {card_unit_health_back, 20, 0x00},
    {card_unit_mana_back, 20, 0x00},   {card_unit_picture, 20, 0x00},
    {card_unit_kills, 20, 0x00},       {card_unit_bar, 121, 0x01},
    {card_unit_images, 0, 0x22},       {card_unit_images, 4, 0x22},
    {card_unit_label, 20, 0x01},       {card_unit_health, 20, 0x01},
    {card_unit_health, 24, 0x07},      {card_unit_health, 25, 0x00},
    {card_unit_health, 26, 0x00},      {card_unit_health, 27, 0x00},
    {card_unit_mana, 20, 0x00},        {card_unit_experience, 20, 0x01},
    {card_unit_experience, 60, 0x01},  {card_unit_health_back, 20, 0x01},
    {card_unit_mana_back, 20, 0x00},   {card_unit_picture, 20, 0x01},
    {card_unit_kills, 20, 0x00},       {card_unit_bar, 121, 0x01},
    {card_unit_images, 4, 0xff},       {card_unit_images, 5, 0xff},
    {card_unit_images, 6, 0xff},       {card_unit_images, 7, 0xff},
    {card_unit_label, 20, 0x01},       {card_unit_health, 20, 0x01},
    {card_unit_health, 24, 0x07},      {card_unit_health, 25, 0x00},
    {card_unit_health, 26, 0x00},      {card_unit_health, 27, 0x00},
    {card_unit_mana, 20, 0x01},        {card_unit_mana, 24, 0x07},
    {card_unit_mana, 25, 0x00},        {card_unit_mana, 26, 0x00},
    {card_unit_mana, 27, 0x00},        {card_unit_experience, 20, 0x00},
    {card_unit_health_back, 20, 0x01}, {card_unit_mana_back, 20, 0x01},
    {card_unit_picture, 20, 0x01},     {card_unit_kills, 20, 0x01},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 4, 0xff},
    {card_unit_images, 5, 0xff},       {card_unit_images, 6, 0xff},
    {card_unit_images, 7, 0xff},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x00},  {card_unit_health_back, 20, 0x01},
    {card_unit_mana_back, 20, 0x01},   {card_unit_picture, 20, 0x01},
    {card_unit_kills, 20, 0x00},       {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_bar, 121, 0x01},        {card_unit_images, 4, 0xff},
    {card_unit_images, 5, 0xff},       {card_unit_images, 6, 0xff},
    {card_unit_images, 7, 0xff},       {card_unit_label, 20, 0x01},
    {card_unit_health, 20, 0x01},      {card_unit_health, 24, 0x07},
    {card_unit_health, 25, 0x00},      {card_unit_health, 26, 0x00},
    {card_unit_health, 27, 0x00},      {card_unit_mana, 20, 0x01},
    {card_unit_mana, 24, 0x07},        {card_unit_mana, 25, 0x00},
    {card_unit_mana, 26, 0x00},        {card_unit_mana, 27, 0x00},
    {card_unit_experience, 20, 0x00},  {card_unit_health_back, 20, 0x01},
    {card_unit_mana_back, 20, 0x01},   {card_unit_picture, 20, 0x01},
    {card_unit_kills, 20, 0x00},
};

enum CardUnitCalled : uint8_t {
    card_unit_calls_find,
    card_unit_calls_cast,
    card_unit_calls_caption,
    card_unit_calls_limit,
    card_unit_calls_amount,
    card_unit_calls_color,
    card_unit_calls_level,
    card_unit_calls_size,
    card_unit_calls_load,
    card_unit_calls_release,
    card_unit_calls_retain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CardUnitCall {
    CardUnitCalled called{};
    uint8_t argument_count{};
    CardUnitRef arguments[5]{};
    CardUnitRef result{};
};

inline constexpr CardUnitCall card_unit_calls[] = {
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 68}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 3}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 69}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 255}, {-1, 0}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 4}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 10}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 4}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 1}},
    {card_unit_calls_load, 2, {{-2, 0}, {-1, 18}}, {-1, 34}},
    {card_unit_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_release, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_caption, 3, {{card_unit_kills, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 34}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 7}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 10}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 4294967294}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 35}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 10}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 4294967287}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 4294967289}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 4294967295}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_caption, 3, {{card_unit_kills, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 6}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 10}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 10}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 1}},
    {card_unit_calls_load, 2, {{-2, 0}, {-1, 18}}, {-1, 34}},
    {card_unit_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_release, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_caption, 3, {{card_unit_kills, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 101}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 255}, {-1, 0}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 2}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 3}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 2}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 9}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 2}},
    {card_unit_calls_load, 2, {{-2, 0}, {-1, 18}}, {-1, 34}},
    {card_unit_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_release, 1, {{-1, 34}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 3}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 3}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 2}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_caption, 3, {{card_unit_kills, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 1}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 4294967294}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_unit_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_unit_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_unit_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_label, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_label, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_label, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_health, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_health, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_mana, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_mana, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_experience, 0}},
    {card_unit_calls_cast,
     5,
     {{card_unit_experience, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {card_unit_experience, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_health_back, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_mana_back, 0}},
    {card_unit_calls_caption, 3, {{card_unit_label, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_health, 0}, {-1, 2147483648}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_health, 0}, {-1, 2147483648}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 0}, {-1, 255}, {-1, 0}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_level, 1, {{card_unit_unit, 0}}, {-1, 0}},
    {card_unit_calls_limit, 2, {{card_unit_mana, 0}, {-1, 1}}, {-1, 0}},
    {card_unit_calls_amount, 2, {{card_unit_mana, 0}, {-1, 0}}, {-1, 0}},
    {card_unit_calls_color, 4, {{-1, 96}, {-1, 96}, {-1, 255}, {-1, 255}}, {-1, 7}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-3, 0}}, {card_unit_picture, 0}},
    {card_unit_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {card_unit_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {card_unit_calls_size, 1, {{-2, 0}}, {-1, 0}},
    {card_unit_calls_find, 3, {{card_unit_panel, 0}, {-3, 0}, {-1, 0}}, {card_unit_kills, 0}},
};
// End of reference cases kvnpjqxtpj.
using namespace oa::kingdoms;

struct CardScene {
    KingdomsWindow root{};
    std::array<KingdomsWindow, 8> controls{};
    std::array<std::string, 8> names{};
    std::array<oa_ref32, 8> links{};
    std::array<int32_t, 3> images{};
    CardHooks hooks{};
    std::vector<std::string> classes{};
    std::vector<std::string> captions{};
    std::vector<oa_ref32> costs{};
    std::vector<std::string> lookups{};
    int requests{};
    KingdomsPlayer player{};
    KingdomsUnitDef definition{};
    KingdomsUnit units[3]{};
    double prices[3]{};
    std::span<const CardUnitCall> effects{};

    static CardScene& get(void* context) { return *static_cast<CardScene*>(context); }

    CardUnitCall next(CardUnitCalled called) {
        if (effects.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto call = effects.front();
        OA_CHECK(call.called == called);
        effects = effects.subspan(1);
        return call;
    }

    void progress(CardUnitCalled kind, KingdomsWindow& window, uint32_t value) {
        const auto call = next(kind);
        OA_CHECK(&window == &controls[call.arguments[0].buffer - card_unit_label]);
        OA_CHECK(value == call.arguments[1].offset);
    }

    CardScene() {
        root.children_begin = 100;
        root.children_end = 132;
        names = {
            "UnitText",
            "HealthBar",
            "ManaBar",
            "Experience",
            "HealthBack",
            "ManaBack",
            "UnitImage",
            "KillCount"
        };
        for (std::size_t i = 0; i < controls.size(); ++i) {
            links[i] = static_cast<oa_ref32>(i + 1);
            auto& control = controls[i];
            control.name = links[i];
            control.brush_id = -1;
            control.enabled = 2;
            control.state_count = 3;
        }
        controls[6].frame_begin = 200;
        hooks.context = this;
        hooks.store.context = this;
        hooks.toolkit.context = this;
        hooks.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = get(p);
            if (ref >= 200)
                return reinterpret_cast<uint8_t*>(s.images.data()) + (ref - 200);
            if (ref >= 100)
                return reinterpret_cast<uint8_t*>(s.links.data()) + (ref - 100);
            return reinterpret_cast<uint8_t*>(&s.controls.at(ref - 1));
        };
        hooks.store.reference_of = [](void* p, const void* address) -> oa_ref32 {
            auto& s = get(p);
            for (std::size_t i = 0; i < s.controls.size(); ++i)
                if (&s.controls[i] == address)
                    return static_cast<oa_ref32>(i + 1);
            OA_CHECK(false);
            return 0;
        };
        hooks.store.name_text = [](void* p, oa_ref32 ref) {
            return get(p).names.at(ref - 1).data();
        };
        hooks.toolkit.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& s = get(p);
            s.classes.push_back(s.names.at(ref - 1) + "/" + name);
            return true;
        };
        hooks.toolkit.create_color = [](void* p, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            const auto call = get(p).next(card_unit_calls_color);
            OA_CHECK(r == call.arguments[0].offset);
            OA_CHECK(g == call.arguments[1].offset);
            OA_CHECK(b == call.arguments[2].offset);
            OA_CHECK(a == call.arguments[3].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.toolkit.add_image = [](void* p, int32_t id) {
            const auto call = get(p).next(card_unit_calls_retain);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        hooks.toolkit.release_image = [](void* p, int32_t id) {
            const auto call = get(p).next(card_unit_calls_release);
            OA_CHECK(static_cast<uint32_t>(id) == call.arguments[0].offset);
        };
        hooks.definition = [](void* p, oa_ref32 id) -> const KingdomsUnitDef* {
            OA_CHECK(id == 11);
            return &get(p).definition;
        };
        hooks.type = [](void* p, uint16_t index) -> const KingdomsUnitDef* {
            OA_CHECK(index == 1);
            return &get(p).definition;
        };
        hooks.owner = [](void* p, oa_ref32 id) -> const KingdomsPlayer* {
            OA_CHECK(id == 22);
            return &get(p).player;
        };
        hooks.suffix = [](void*, oa_ref32 id) {
            OA_CHECK(id == 33);
            return "Extra";
        };
        hooks.lookup = [](void* p, const char* name) {
            get(p).lookups.emplace_back(name);
            return name;
        };
        hooks.caption = [](void* p, KingdomsWindow& window, const char* text, int32_t style) {
            auto& s = get(p);
            s.captions.emplace_back(text);
            if (s.effects.empty()) {
                OA_CHECK(&window == &s.controls.front());
                OA_CHECK(style == 1);
            } else {
                const auto call = s.next(card_unit_calls_caption);
                const auto index = call.arguments[0].buffer - card_unit_label;
                OA_CHECK(&window == &s.controls.at(static_cast<std::size_t>(index)));
                OA_CHECK(style == call.arguments[2].offset);
            }
        };
        hooks.progress_limit = [](void* p, KingdomsWindow& w, uint32_t n) {
            get(p).progress(card_unit_calls_limit, w, n);
        };
        hooks.progress_amount = [](void* p, KingdomsWindow& w, uint32_t n) {
            get(p).progress(card_unit_calls_amount, w, n);
        };
        hooks.level = [](void* p, const KingdomsUnit& u) {
            OA_CHECK(&u == &get(p).units[1]);
            const auto call = get(p).next(card_unit_calls_level);
            OA_CHECK(call.arguments[0].buffer == card_unit_unit);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.picture_size = [](void* p, const char* path) {
            const std::string file(path);
            OA_CHECK(file == "anims\\buildpic\\Icon.jpg");
            return static_cast<int32_t>(get(p).next(card_unit_calls_size).result.offset);
        };
        hooks.load_picture = [](void* p, const char* path, int32_t mode) {
            const std::string file(path);
            OA_CHECK(file == "buildpic\\Icon.jpg");
            const auto call = get(p).next(card_unit_calls_load);
            OA_CHECK(mode == call.arguments[1].offset);
            return static_cast<int32_t>(call.result.offset);
        };
        hooks.selected_slot = [](void* p, const HudSelection& current) -> uint16_t {
            ++get(p).requests;
            return current.count == 1 ? current.last_slot : 0;
        };
        hooks.mana_cost = [](void* p, oa_ref32 ref, const KingdomsUnit& u) {
            auto& s = get(p);
            OA_CHECK(&u == &s.units[1]);
            s.costs.push_back(ref);
            return s.prices[ref - 1];
        };
    }
};

template <class T>
void card_patch(T& expected, uint32_t offset, uint8_t value) {
    OA_CHECK(offset < sizeof(T));
    if (offset < sizeof(T))
        reinterpret_cast<uint8_t*>(&expected)[offset] = value;
}

void check_card_buttons() {
    for (const auto& row : card_buttons_cases) {
        CardScene s;
        s.names = {"UnitMenu", "PrimaryWeapon", "SecondaryWeapon", "SpecialWeapon", "", "", "", ""};
        s.root.children_end = 104;
        s.controls[0].children_begin = 104;
        s.controls[0].children_end = 116;
        s.controls[1].state_index = row.primary_state;
        s.controls[2].state_index = row.secondary_state;
        s.controls[3].state_index = row.special_state;
        auto& unit = s.units[1];
        unit.flags = row.units_flags;
        unit.mana_current = std::bit_cast<float>(row.units_mana);
        const auto calls = std::span(card_buttons_calls).subspan(row.first_call, row.call_count);
        const CardButtonsRef slots[] = {row.units_primary, row.units_secondary, row.units_special};
        const bool menu = calls.front().result.buffer == card_buttons_menu;
        if (!menu)
            s.links[0] = 0;
        std::size_t lookup = 1;
        for (uint32_t i = 0; i < 3; ++i) {
            if (slots[i].buffer == card_buttons_weapons) {
                unit.weapons[i].weapon = i + 1;
                if (lookup < calls.size() && calls[lookup++].result.buffer < 0)
                    s.links[i + 1] = 0;
            }
        }
        s.units[2] = unit;
        s.prices[0] = std::bit_cast<float>(row.weapons_first);
        s.prices[1] = std::bit_cast<float>(row.weapons_second);
        s.prices[2] = std::bit_cast<float>(row.weapons_third);
        auto expected = s.controls;
        for (const auto& change :
             std::span(card_buttons_changes).subspan(row.first_change, row.change_count))
            card_patch(
                expected.at(static_cast<std::size_t>(change.buffer - card_buttons_primary + 1)),
                change.offset,
                change.value
            );
        ui_hud_set_weapon_buttons(
            s.root, {row.selected, row.slot}, std::span(s.units).first(2), s.hooks
        );
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(s.requests == (menu ? (row.selected == 1 && row.slot ? 2 : 1) : 0));
        std::vector<oa_ref32> buttons;
        for (const auto& call : calls) {
            OA_CHECK(call.called == card_buttons_calls_find);
            if (call.result.buffer < 0)
                continue;
            if (call.arguments[0].buffer == card_buttons_menu)
                buttons.push_back(
                    static_cast<oa_ref32>(call.result.buffer - card_buttons_primary + 1)
                );
            else
                OA_CHECK(call.result.buffer == card_buttons_menu);
        }
        OA_CHECK(s.costs == buttons);
    }
}

const std::vector<std::string> card_classes{
    "UnitText/Static",
    "HealthBar/AnimProgressBar",
    "ManaBar/AnimProgressBar",
    "Experience/Static",
    "HealthBack/Static",
    "ManaBack/Static"
};

void check_card_features() {
    for (const auto& row : card_feature_cases) {
        CardScene s;
        const auto calls = std::span(card_feature_calls).subspan(row.first_call, row.call_count);
        auto classes = card_classes;
        if (calls.front().result.buffer < 0) {
            s.links[0] = 0;
            classes.erase(classes.begin());
        }
        auto expected = s.controls;
        for (const auto& change :
             std::span(card_feature_changes).subspan(row.first_change, row.change_count)) {
            const auto index =
                change.buffer == card_feature_kills ? 7 : change.buffer - card_feature_label;
            card_patch(expected.at(static_cast<std::size_t>(index)), change.offset, change.value);
        }
        KingdomsFeature feature{};
        std::memcpy(feature.name, "Rock", sizeof("Rock"));
        std::memcpy(feature.description, "Heavy", sizeof("Heavy"));
        ui_hud_fill_unit_bars(
            feature, s.root, row.options_names != 0, row.options_details != 0, s.hooks
        );
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(s.classes == classes);
        std::vector<std::string> lookups;
        std::vector<std::string> captions;
        for (const auto& call : calls) {
            if (call.called == card_feature_calls_lookup)
                lookups.emplace_back(call.arguments[0].offset == 128 ? "Heavy" : "Rock");
            if (call.called == card_feature_calls_caption) {
                OA_CHECK(call.arguments[2].offset == 1);
                captions.emplace_back(call.arguments[1].buffer < 0 ? "(Rock) Heavy" : "Heavy");
            }
        }
        OA_CHECK(s.captions == captions);
        OA_CHECK(s.lookups == lookups);
    }
}

void check_card_units() {
    const std::vector<std::string> captions[] = {
        {"Name"},
        {"Seat:  Extra", "17"},
        {"Seat"},
        {"Name:  Extra"},
        {"Name", "300"},
        {"Name", "1"},
        {"Name"},
        {},
        {"Name"},
        {"Seat", "3"},
        {"Name"},
        {},
        {"Seat"}
    };
    OA_CHECK(std::size(captions) == std::size(card_unit_cases));
    std::size_t index = 0;
    for (const auto& row : card_unit_cases) {
        CardScene s;
        BottomBar bar{};
        bar.picture_type = row.bar_kind;
        s.controls[3].state_index = row.experience_state;
        s.images = {row.images_first, row.images_second, 0};
        s.hooks.game_mode = row.mode_value;
        auto& unit = s.units[1];
        unit.type_index = row.unit_kind;
        unit.def = 11;
        unit.seat = 22;
        unit.heap_block = row.unit_extra.buffer == card_unit_extra ? 33u : 0u;
        unit.health = row.unit_health;
        unit.kill_count = row.unit_kills;
        unit.mana_current = std::bit_cast<float>(row.unit_mana);
        s.player.occupied = row.player_occupied;
        s.player.status = row.player_status;
        s.definition.max_damage = row.defs_health;
        s.definition.max_mana = std::bit_cast<float>(row.defs_cap);
        s.definition.capability_flags = row.defs_flags;
        std::memcpy(s.definition.name, "Name", sizeof("Name"));
        std::memcpy(s.definition.unitname, "Icon", sizeof("Icon"));
        std::memcpy(s.player.name, "Seat", sizeof("Seat"));
        std::vector<CardUnitCall> effects;
        std::vector<std::string> classes;
        std::size_t child = 0;
        for (const auto& call :
             std::span(card_unit_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == card_unit_calls_find) {
                OA_CHECK(call.arguments[0].buffer == card_unit_panel);
                if (call.result.buffer < 0)
                    s.links.at(child) = 0;
                else if (child < 6)
                    classes.push_back(card_classes.at(child));
                else if (child == 6)
                    classes.emplace_back("UnitImage/Static");
                ++child;
            } else if (call.called == card_unit_calls_cast)
                OA_CHECK(call.arguments[0].buffer == call.result.buffer);
            else
                effects.push_back(call);
        }
        s.effects = effects;
        auto expected = s.controls;
        auto expected_bar = bar;
        auto expected_images = s.images;
        for (const auto& change :
             std::span(card_unit_changes).subspan(row.first_change, row.change_count)) {
            if (change.buffer == card_unit_bar)
                card_patch(expected_bar, change.offset, change.value);
            else if (change.buffer == card_unit_images)
                card_patch(expected_images, change.offset, change.value);
            else
                card_patch(
                    expected.at(static_cast<std::size_t>(change.buffer - card_unit_label)),
                    change.offset,
                    change.value
                );
        }
        ui_hud_fill_selected_unit_card(
            bar, row.selected.buffer == card_unit_unit ? &unit : nullptr, s.root, s.hooks
        );
        OA_CHECK(s.effects.empty());
        OA_CHECK(s.classes == classes);
        OA_CHECK(std::memcmp(&expected, &s.controls, sizeof(expected)) == 0);
        OA_CHECK(std::memcmp(&expected_bar, &bar, sizeof(bar)) == 0);
        OA_CHECK(s.images == expected_images);
        OA_CHECK(s.captions == captions[index++]);
    }
}

void check_card() {
    check_card_buttons();
    check_card_features();
    check_card_units();
}

} // namespace card_tests

namespace text_tests {
// Reference cases, generated: set kvtwvkkvjz, 4 cases. Do not edit by hand.
enum InfoCloseBuffer : int8_t {
    info_close_dialog,
    info_close_event,
    info_close_control,
    info_close_label
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoCloseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoCloseCase {
    InfoCloseRef self{};
    InfoCloseRef notice{};
    uint8_t dialog_closed{};
    InfoCloseRef event_source{};
    InfoCloseRef control_label{};
    uint32_t label_text{};
    /// Index into info_close_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr InfoCloseCase info_close_cases[] = {
    {{info_close_dialog, 0},
     {info_close_event, 0},
     3u,
     {info_close_control, 0},
     {info_close_label, 0},
     27471u,
     0,
     1},
    {{info_close_dialog, 0},
     {info_close_event, 0},
     3u,
     {info_close_control, 0},
     {info_close_label, 0},
     19279u,
     1,
     0},
    {{info_close_dialog, 0},
     {info_close_event, 0},
     3u,
     {info_close_control, 0},
     {info_close_label, 0},
     3304271u,
     1,
     0},
    {{info_close_dialog, 0},
     {info_close_event, 0},
     3u,
     {info_close_control, 0},
     {info_close_label, 0},
     0u,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InfoCloseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InfoCloseChange info_close_changes[] = {
    {info_close_dialog, 23, 0x01},
};

// End of reference cases kvtwvkkvjz.
// Reference cases, generated: set wtqyxhpmgj, 1 case. Do not edit by hand.
enum InfoArtBuffer : int8_t { info_art_dialog };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoArtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoArtCase {
    InfoArtRef self{};
    InfoArtRef result{};
    /// Index into info_art_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoArtCase info_art_cases[] = {
    {{info_art_dialog, 0}, {info_art_dialog, 0}, 0, 2},
};

enum InfoArtCalled : uint8_t { info_art_calls_construct, info_art_calls_load };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoArtCall {
    InfoArtCalled called{};
    uint8_t argument_count{};
    InfoArtRef arguments[5]{};
    InfoArtRef result{};
};

inline constexpr InfoArtCall info_art_calls[] = {
    {info_art_calls_construct,
     5,
     {{info_art_dialog, 0}, {-3, 0}, {-1, 1}, {-1, 1}, {-1, 1}},
     {info_art_dialog, 0}},
    {info_art_calls_load, 2, {{info_art_dialog, 161}, {-3, 0}}, {-1, 1}},
};

// End of reference cases wtqyxhpmgj.
// Reference cases, generated: set hykqhjrhwg, 6 cases. Do not edit by hand.
enum InfoMotionBuffer : int8_t {
    info_motion_dialog,
    info_motion_game,
    info_motion_types,
    info_motion_control,
    info_motion_table,
    info_motion_suffix
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoMotionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoMotionCase {
    InfoMotionRef self{};
    uint32_t kind{};
    InfoMotionRef game_types{};
    uint8_t types_mobile{};
    int32_t types_speed{};
    int32_t types_accel{};
    uint16_t types_turn{};
    InfoMotionRef control_table{};
    InfoMotionRef game_ref{};
    /// Index into info_motion_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoMotionCase info_motion_cases[] = {
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     1u,
     131072,
     98304,
     32768u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     0,
     15},
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     0u,
     0,
     0,
     0u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     15,
     11},
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     1u,
     -16001,
     12002,
     65535u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     26,
     15},
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     1u,
     12288,
     6144,
     6144u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     41,
     15},
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     1u,
     -12288,
     -6144,
     2048u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     56,
     15},
    {{info_motion_dialog, 0},
     1u,
     {info_motion_types, 0},
     1u,
     260,
     245,
     32768u,
     {info_motion_table, 0},
     {info_motion_game, 0},
     71,
     15},
};

enum InfoMotionCalled : uint8_t {
    info_motion_calls_child,
    info_motion_calls_probe,
    info_motion_calls_image,
    info_motion_calls_caption,
    info_motion_calls_lookup,
    info_motion_calls_scale
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoMotionCall {
    InfoMotionCalled called{};
    uint8_t argument_count{};
    InfoMotionRef arguments[5]{};
    InfoMotionRef result{};
};

inline constexpr InfoMotionCall info_motion_calls[] = {
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 1}},
    {info_motion_calls_image,
     5,
     {{info_motion_control, 0}, {-3, 0}, {info_motion_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_caption,
     3,
     {{info_motion_control, 0}, {info_motion_suffix, 0}, {-1, 0}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_caption,
     3,
     {{info_motion_control, 0}, {info_motion_suffix, 0}, {-1, 0}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_caption,
     3,
     {{info_motion_control, 0}, {info_motion_suffix, 0}, {-1, 0}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 1}},
    {info_motion_calls_image,
     5,
     {{info_motion_control, 0}, {-3, 0}, {info_motion_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 1}},
    {info_motion_calls_image,
     5,
     {{info_motion_control, 0}, {-3, 0}, {info_motion_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 1}},
    {info_motion_calls_image,
     5,
     {{info_motion_control, 0}, {-3, 0}, {info_motion_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_probe, 2, {{info_motion_dialog, 161}, {info_motion_types, 708}}, {-1, 1}},
    {info_motion_calls_image,
     5,
     {{info_motion_control, 0}, {-3, 0}, {info_motion_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_motion_calls_child,
     3,
     {{info_motion_dialog, 0}, {-3, 0}, {-3, 0}},
     {info_motion_control, 0}},
    {info_motion_calls_lookup, 1, {{-3, 0}}, {info_motion_suffix, 0}},
    {info_motion_calls_scale, 0, {}, {-1, 30}},
    {info_motion_calls_caption, 3, {{info_motion_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};

// End of reference cases hykqhjrhwg.
// Reference cases, generated: set htqkpvqjvg, 4 cases. Do not edit by hand.
enum InfoOpenBuffer : int8_t {
    info_open_game,
    info_open_desktop,
    info_open_dialog,
    info_open_unit,
    info_open_name
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoOpenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoOpenCase {
    uint8_t game_seat{};
    InfoOpenRef desktop_label{};
    uint16_t unit_kind{};
    InfoOpenRef game_ref{};
    /// Index into info_open_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoOpenCase info_open_cases[] = {
    {2u, {info_open_name, 0}, 5u, {info_open_game, 0}, 0, 15},
    {2u, {info_open_name, 0}, 5u, {info_open_game, 0}, 15, 17},
    {2u, {info_open_name, 0}, 5u, {info_open_game, 0}, 32, 10},
    {2u, {info_open_name, 0}, 5u, {info_open_game, 0}, 42, 8},
};

enum InfoOpenCalled : uint8_t {
    info_open_calls_lock,
    info_open_calls_acquire,
    info_open_calls_release,
    info_open_calls_cursor,
    info_open_calls_window,
    info_open_calls_hit,
    info_open_calls_type,
    info_open_calls_hover,
    info_open_calls_sight,
    info_open_calls_allocate,
    info_open_calls_init,
    info_open_calls_stats
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoOpenCall {
    InfoOpenCalled called{};
    uint8_t argument_count{};
    InfoOpenRef arguments[3]{};
    InfoOpenRef result{};
};

inline constexpr InfoOpenCall info_open_calls[] = {
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_cursor, 3, {{-1, 12}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {info_open_desktop, 0}},
    {info_open_calls_hit, 3, {{info_open_desktop, 0}, {-1, 25}, {-1, 47}}, {info_open_desktop, 0}},
    {info_open_calls_type, 1, {{info_open_name, 0}}, {-1, 3}},
    {info_open_calls_hover, 0, {}, {info_open_unit, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {info_open_dialog, 0}},
    {info_open_calls_stats, 2, {{info_open_dialog, 0}, {-1, 3}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_cursor, 3, {{-1, 12}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {info_open_desktop, 0}},
    {info_open_calls_hit, 3, {{info_open_desktop, 0}, {-1, 25}, {-1, 47}}, {-1, 0}},
    {info_open_calls_hover, 0, {}, {info_open_unit, 0}},
    {info_open_calls_sight, 2, {{info_open_game, 9764}, {info_open_unit, 0}}, {-1, 1}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {info_open_calls_allocate, 1, {{-1, 185}}, {info_open_dialog, 0}},
    {info_open_calls_init, 1, {{info_open_dialog, 0}}, {info_open_dialog, 0}},
    {info_open_calls_stats, 2, {{info_open_dialog, 0}, {-1, 5}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_cursor, 3, {{-1, 12}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {info_open_desktop, 0}},
    {info_open_calls_hit, 3, {{info_open_desktop, 0}, {-1, 25}, {-1, 47}}, {info_open_desktop, 0}},
    {info_open_calls_type, 1, {{info_open_name, 0}}, {-1, 0}},
    {info_open_calls_hover, 0, {}, {info_open_unit, 0}},
    {info_open_calls_sight, 2, {{info_open_game, 9764}, {info_open_unit, 0}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_acquire, 1, {{-1, 11}}, {-1, 12}},
    {info_open_calls_cursor, 3, {{-1, 12}, {-2, 0}, {-2, 0}}, {-1, 0}},
    {info_open_calls_window, 2, {{-3, 0}, {-3, 0}}, {info_open_desktop, 0}},
    {info_open_calls_hit, 3, {{info_open_desktop, 0}, {-1, 25}, {-1, 47}}, {-1, 0}},
    {info_open_calls_hover, 0, {}, {-1, 0}},
    {info_open_calls_lock, 0, {}, {-1, 11}},
    {info_open_calls_release, 1, {{-1, 11}}, {-1, 0}},
};

// End of reference cases htqkpvqjvg.
// Reference cases, generated: set ktpqkhzkqv, 7 cases. Do not edit by hand.
enum InfoHelpBuffer : int8_t {
    info_help_bar,
    info_help_game,
    info_help_pool,
    info_help_desktop,
    info_help_menu,
    info_help_ball,
    info_help_back,
    info_help_title,
    info_help_rate,
    info_help_table,
    info_help_unit,
    info_help_carrier,
    info_help_cargo,
    info_help_type,
    info_help_features,
    info_help_options,
    info_help_bits,
    info_help_action
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoHelpRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoHelpCase {
    InfoHelpRef self{};
    InfoHelpRef bar_parent{};
    InfoHelpRef game_pool{};
    uint8_t game_local{};
    uint8_t game_viewer{};
    uint16_t game_feature{};
    InfoHelpRef game_features{};
    /// Bit pattern.
    uint32_t pool_cap{};
    /// Bit pattern.
    uint32_t pool_level{};
    /// Bit pattern.
    uint32_t pool_made{};
    /// Bit pattern.
    uint32_t pool_used{};
    int32_t ball_frames{};
    int32_t ball_frame{};
    uint8_t back_enabled{};
    InfoHelpRef rate_table{};
    uint8_t unit_seat{};
    InfoHelpRef unit_carrier{};
    uint8_t carrier_seat{};
    InfoHelpRef carrier_definition{};
    InfoHelpRef carrier_chain{};
    InfoHelpRef cargo_next{};
    uint32_t type_flags{};
    uint32_t features_flags{};
    InfoHelpRef options_bits{};
    uint8_t bits_names{};
    uint8_t bits_details{};
    InfoHelpRef action_table{};
    InfoHelpRef game_ref{};
    uint32_t panels{};
    InfoHelpRef options_ref{};
    /// Index into info_help_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into info_help_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoHelpCase info_help_cases[] = {
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     65535u,
     {info_help_features, 0},
     0x41a40000u,
     0x43d18000u,
     0x40200000u,
     0x40900000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     0,
     2,
     0,
     18},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     65535u,
     {info_help_features, 0},
     0x41a20000u,
     0x44480000u,
     0x3f99999au,
     0x3f19999au,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     256u,
     {info_help_options, 0},
     2,
     2,
     18,
     16},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     65535u,
     {info_help_features, 0},
     0x00000000u,
     0x41a00000u,
     0x3f800000u,
     0x00000000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     512u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     4,
     2,
     34,
     22},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     1u,
     {info_help_features, 0},
     0xc0966666u,
     0x00000000u,
     0x00000000u,
     0x00000000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     6,
     2,
     56,
     21},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     1u,
     {info_help_features, 0},
     0x42340000u,
     0x42700000u,
     0x00000000u,
     0x40400000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     1u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     8,
     2,
     77,
     17},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     65535u,
     {info_help_features, 0},
     0x41a40000u,
     0x43d18000u,
     0x40200000u,
     0x40900000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     10,
     2,
     94,
     18},
    {{info_help_bar, 0},
     {info_help_desktop, 0},
     {info_help_pool, 0},
     1u,
     2u,
     65535u,
     {info_help_features, 0},
     0x3f000000u,
     0x43d18000u,
     0x40200000u,
     0x40900000u,
     13,
     9,
     7u,
     {info_help_table, 0},
     1u,
     {info_help_carrier, 0},
     2u,
     {info_help_type, 0},
     {info_help_cargo, 0},
     {info_help_cargo, 312},
     0u,
     512u,
     {info_help_bits, 0},
     1u,
     0u,
     {info_help_table, 0},
     {info_help_game, 0},
     0u,
     {info_help_options, 0},
     12,
     2,
     112,
     21},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InfoHelpChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InfoHelpChange info_help_changes[] = {
    {info_help_ball, 60, 0x08},
    {info_help_back, 20, 0x00},
    {info_help_ball, 60, 0x0c},
    {info_help_back, 20, 0x00},
    {info_help_ball, 60, 0x00},
    {info_help_back, 20, 0x01},
    {info_help_ball, 60, 0x00},
    {info_help_back, 20, 0x01},
    {info_help_ball, 60, 0x00},
    {info_help_back, 20, 0x00},
    {info_help_ball, 60, 0x08},
    {info_help_back, 20, 0x00},
    {info_help_ball, 60, 0x0c},
    {info_help_back, 20, 0x00},
};

enum InfoHelpCalled : uint8_t {
    info_help_calls_hover,
    info_help_calls_sight,
    info_help_calls_hover_window,
    info_help_calls_match,
    info_help_calls_selected,
    info_help_calls_first,
    info_help_calls_desktop,
    info_help_calls_lookup,
    info_help_calls_help,
    info_help_calls_child,
    info_help_calls_cast,
    info_help_calls_action,
    info_help_calls_target,
    info_help_calls_caption
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoHelpCall {
    InfoHelpCalled called{};
    uint8_t argument_count{};
    InfoHelpRef arguments[5]{};
    InfoHelpRef result{};
};

inline constexpr InfoHelpCall info_help_calls[] = {
    {info_help_calls_hover, 0, {}, {-1, 0}},
    {info_help_calls_selected, 0, {}, {-1, 2}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_hover, 0, {}, {info_help_unit, 0}},
    {info_help_calls_sight, 2, {{info_help_game, 9764}, {info_help_unit, 0}}, {-1, 1}},
    {info_help_calls_hover_window, 0, {}, {info_help_desktop, 0}},
    {info_help_calls_match, 2, {{info_help_desktop, 0}, {-3, 0}}, {-1, 1}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_action, 1, {{info_help_carrier, 0}}, {info_help_title, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {info_help_title, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_target, 1, {{info_help_carrier, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_hover, 0, {}, {-1, 0}},
    {info_help_calls_selected, 0, {}, {-1, 1}},
    {info_help_calls_first, 2, {{-1, 0}, {-1, 0}}, {info_help_carrier, 0}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_action, 1, {{info_help_carrier, 0}}, {info_help_title, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {info_help_title, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_target, 1, {{info_help_carrier, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_hover, 0, {}, {-1, 0}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_hover, 0, {}, {-1, 0}},
    {info_help_calls_selected, 0, {}, {-1, 2}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_hover, 0, {}, {info_help_unit, 0}},
    {info_help_calls_sight, 2, {{info_help_game, 9764}, {info_help_unit, 0}}, {-1, 1}},
    {info_help_calls_hover_window, 0, {}, {info_help_desktop, 0}},
    {info_help_calls_match, 2, {{info_help_desktop, 0}, {-3, 0}}, {-1, 0}},
    {info_help_calls_selected, 0, {}, {-1, 2}},
    {info_help_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {info_help_desktop, 0}},
    {info_help_calls_lookup, 1, {{-3, 0}}, {info_help_title, 0}},
    {info_help_calls_help, 2, {{info_help_desktop, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_action, 0}},
    {info_help_calls_cast,
     5,
     {{info_help_action, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_help_action, 0}},
    {info_help_calls_caption, 3, {{info_help_action, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_bar, 0}, {-3, 0}, {-3, 0}}, {info_help_back, 0}},
    {info_help_calls_child, 3, {{info_help_desktop, 0}, {-3, 0}, {-3, 0}}, {info_help_menu, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-3, 0}}, {info_help_ball, 0}},
    {info_help_calls_help, 2, {{info_help_ball, 0}, {-2, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_help_calls_child, 3, {{info_help_menu, 0}, {-3, 0}, {-1, 0}}, {info_help_rate, 0}},
    {info_help_calls_caption, 3, {{info_help_rate, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases ktpqkhzkqv.

using namespace oa::kingdoms;

/// Windows, names and vector storage for the two screens.
struct InfoScene {
    InfoHooks hooks{};
    KingdomsGame game{};
    KingdomsUnitDef def{};
    KingdomsUnit unit{};
    KingdomsUnit carrier{};
    KingdomsUnit cargo[2]{};
    KingdomsPlayerPool pool{};
    KingdomsFeature feature{};
    UnitInfoDialog dialog{};
    BottomBar bar{};
    KingdomsUiBlock desk{};
    std::array<KingdomsWindow, 14> windows{};
    std::array<std::string, 14> names{
        "InGameDesktop",
        "UnitMenu",
        "CrystalBall",
        "PositiveM",
        "NegativeM",
        "ActionText",
        "ActionTextBack",
        "UnitImage",
        "MaxVelocity",
        "Acceleration",
        "TurnRate",
        "UnitInfo1",
        "UnitInfo2",
        "UnitText"
    };
    std::array<oa_ref32, 14> links{};
    std::vector<std::string> captions{};
    std::string help_title{"TITLE"};
    std::vector<std::string> help{};
    std::vector<std::string> lookups{};
    std::vector<std::string> classes{};
    std::vector<std::string> effects{};
    std::vector<InfoOpenCalled> open_calls{};
    std::vector<InfoMotionCalled> motion_calls{};
    std::vector<InfoArtCalled> art_calls{};
    std::vector<InfoHelpCalled> help_calls{};
    bool picture{};
    bool hit{};
    bool hover{};
    bool existing{};
    bool in_sight{};
    bool opening{};
    bool updating{};
    int32_t selected{};
    uint16_t hit_type{};
    uint16_t shown_type{};
    KingdomsUi interface{};
    KingdomsDrawPrefix draw{};
    std::array<oa_ref32, 21> cursors{};
    frontend::screens::ScreenMenuState menu{};
    frontend::screens::ScreenHooks screen{};
    int32_t image_frame{}, image_mode{};
    int32_t scale{};
    uint32_t allocation{};
    oa_ref32 receiver{};

    static InfoScene& get(void* p) { return *static_cast<InfoScene*>(p); }

    void attach(KingdomsWindow& root, uint32_t first, uint32_t last) {
        root.children_begin = 100u + 4u * first;
        root.children_end = 100u + 4u * last;
    }

    InfoScene() {
        for (uint32_t i = 0; i < windows.size(); ++i) {
            windows[i].name = i + 1;
            windows[i].help_text = -1;
            windows[i].enabled = 1;
            links[i] = i + 1;
        }
        hooks.context = this;
        hooks.card.context = this;
        hooks.desktop = 80;
        hooks.dialog_calls = 22;
        hooks.card.store.context = this;
        hooks.card.toolkit.context = this;
        hooks.card.store.bytes = [](void* p, oa_ref32 ref) -> uint8_t* {
            auto& s = get(p);
            if (ref == 80)
                return reinterpret_cast<uint8_t*>(&s.desk);
            if (ref >= 100)
                return reinterpret_cast<uint8_t*>(s.links.data()) + (ref - 100);
            return reinterpret_cast<uint8_t*>(&s.windows.at(ref - 1));
        };
        hooks.card.store.reference_of = [](void* p, const void* record) -> oa_ref32 {
            auto& s = get(p);
            for (uint32_t i = 0; i < s.windows.size(); ++i)
                if (&s.windows[i] == record)
                    return i + 1;
            OA_CHECK(false);
            return 0;
        };
        hooks.card.store.name_text = [](void* p, oa_ref32 ref) {
            return get(p).names.at(ref - 1).data();
        };
        hooks.card.toolkit.is_class = [](void* p, oa_ref32 ref, const char* name) {
            auto& s = get(p);
            s.classes.push_back(s.names.at(ref - 1) + "/" + name);
            if (!s.updating)
                s.motion_calls.push_back(info_motion_calls_child);
            return true;
        };
        hooks.card.toolkit.create_text = [](void* p, const char* text, int32_t style) -> int32_t {
            auto& s = get(p);
            OA_CHECK(style == 0);
            s.help_calls.push_back(info_help_calls_help);
            s.help.emplace_back(text);
            return static_cast<int32_t>(s.help.size());
        };
        hooks.card.lookup = [](void* p, const char* key) -> const char* {
            auto& s = get(p);
            s.lookups.emplace_back(key);
            if (s.updating) {
                s.help_calls.push_back(info_help_calls_lookup);
                return s.help_title.c_str();
            }
            s.motion_calls.push_back(info_motion_calls_lookup);
            return "u";
        };
        hooks.card.caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            auto& s = get(p);
            s.captions.emplace_back(text ? text : "");
            s.effects.push_back(s.names.at(w.name - 1));
            OA_CHECK(style == (&w == &s.windows[13] ? 1 : 0));
            if (s.updating)
                s.help_calls.push_back(info_help_calls_caption);
            else
                s.motion_calls.push_back(info_motion_calls_caption);
        };
        hooks.card.type = [](void* p, uint16_t type) -> const KingdomsUnitDef* {
            auto& s = get(p);
            s.shown_type = type;
            if (s.opening)
                s.open_calls.push_back(info_open_calls_stats);
            return &s.def;
        };
        hooks.card.definition = [](void* p, oa_ref32 ref) -> const KingdomsUnitDef* {
            OA_CHECK(ref == 52);
            return &get(p).def;
        };
        hooks.menu = &menu;
        hooks.screen = &screen;
        screen.context = this;
        screen.dialog_calls = 11;
        screen_stream(screen);
        screen.construct_dialog = [](void* p, KingdomsWindow& window) {
            auto& s = get(p);
            OA_CHECK(&window == &s.dialog.base.help.window);
            s.art_calls.push_back(info_art_calls_construct);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_init);
        };
        screen.file_size = [](void*, const char* path) -> uint32_t {
            OA_CHECK(std::string_view(path) == "guis\\UnitInfo.gui");
            return 12;
        };
        screen.load_dialog = [](void*, KingdomsWindow& w, oa_ref32) { OA_CHECK(w.calls == 11); };
        screen.cursors = [](void* p) -> std::span<const oa_ref32> { return get(p).cursors; };
        screen.cursor.context = this;
        screen.cursor.interface.context = this;
        screen.cursor.interface.acquire = [](void* p) -> KingdomsUi& { return get(p).interface; };
        screen.cursor.interface.release = [](void*) {};
        screen.cursor.acquire = [](void* p) -> KingdomsDrawPrefix& { return get(p).draw; };
        screen.cursor.drawing = [](void*, KingdomsDrawPrefix&) -> uint8_t { return 1; };
        screen.cursor.cursor = [](void*, KingdomsUi&) -> int32_t { return 0; };
        screen.cursor.select = [](void*, oa_ref32) {};
        screen.cursor.release = [](void*) {};
        screen.apply_cursor = [](void*, oa_ref32) {};
        screen.find_child =
            [](void*, KingdomsWindow*, const char*, const char*) -> KingdomsWindow* {
            return nullptr;
        };
        screen.set_active = [](void*, KingdomsWindow&, oa_ref32) {};
        screen.view_size = [](void*) { return frontend::profiles::ViewSize{640, 480}; };
        screen.windows.move = [](void*, KingdomsWindow& w, int32_t x, int32_t y) {
            w.left = x;
            w.top = y;
        };
        screen.parent_enabled = [](void*, const KingdomsWindow& w) -> uint8_t { return w.enabled; };
        screen.text_lock = [](void*) -> oa_ref32 { return 1; };
        screen.text_acquire = [](void*, oa_ref32) {};
        screen.text_release = [](void*, oa_ref32) {};
        screen.help_caption = [](void*, oa_ref32, oa_ref32, int32_t*) {
            return "enter=Ok esc=Cancel";
        };
        screen.reserve_text = [](void*, KingdomsStringObject&, uint32_t, int32_t) { return false; };
        screen.release_caption = [](void*, const char*) {};
        screen.clear_caption = [](void*, KingdomsWindow&, int32_t) {};
        screen.create_brush = [](void*, int32_t, int32_t, int32_t, int32_t) -> oa_ref32 {
            return 44;
        };
        hooks.load = [](void* p, KingdomsGafFile& pictures, const char* path) -> int32_t {
            auto& s = get(p);
            OA_CHECK(&pictures == &s.dialog.pictures);
            OA_CHECK(s.dialog.base.help.window.calls == 22);
            OA_CHECK(std::string(path) == "anims\\buildbuttons.gaf");
            const KingdomsGafFile empty{};
            OA_CHECK(std::memcmp(&pictures, &empty, sizeof empty) == 0);
            s.art_calls.push_back(info_art_calls_load);
            pictures.name = 91;
            return 1;
        };
        hooks.probe = [](void* p, KingdomsGafFile& pictures, const char* unit_name) {
            auto& s = get(p);
            OA_CHECK(&pictures == &s.dialog.pictures);
            OA_CHECK(std::string(unit_name) == "Priest");
            s.motion_calls.push_back(info_motion_calls_probe);
            return s.picture;
        };
        hooks.image = [](void* p,
                         KingdomsWindow& w,
                         const char* archive,
                         const char* name,
                         int32_t frame,
                         int32_t mode) {
            auto& s = get(p);
            OA_CHECK(&w == &s.windows[7]);
            OA_CHECK(std::string(archive) == "buildbuttons.gaf");
            OA_CHECK(std::string(name) == "Priest");
            s.motion_calls.push_back(info_motion_calls_image);
            s.image_frame = frame;
            s.image_mode = mode;
        };
        hooks.scale = [](void* p) {
            auto& s = get(p);
            s.motion_calls.push_back(info_motion_calls_scale);
            return s.scale;
        };
        hooks.get_lock = [](void* p) -> oa_ref32 {
            get(p).open_calls.push_back(info_open_calls_lock);
            return 11;
        };
        hooks.acquire = [](void* p, oa_ref32 ref) -> oa_ref32 {
            OA_CHECK(ref == 11);
            get(p).open_calls.push_back(info_open_calls_acquire);
            return 12;
        };
        hooks.release = [](void* p, oa_ref32 ref) {
            OA_CHECK(ref == 11);
            get(p).open_calls.push_back(info_open_calls_release);
        };
        hooks.cursor = [](void* p, oa_ref32 ref, int32_t& x, int32_t& y) {
            OA_CHECK(ref == 12);
            get(p).open_calls.push_back(info_open_calls_cursor);
            x = 25;
            y = 47;
        };
        hooks.find = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            auto& s = get(p);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_window);
            else
                s.help_calls.push_back(info_help_calls_desktop);
            if (std::string(name) == "InGameDesktop") {
                OA_CHECK(s.opening ? kind && std::string(kind) == "Panel" : !kind);
                return &s.windows[0];
            }
            OA_CHECK(std::string(name) == "UnitInfo");
            OA_CHECK(kind && std::string(kind) == "Dialog");
            return s.existing ? &s.dialog.base.help.window : nullptr;
        };
        hooks.card.toolkit.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            auto& s = get(p);
            OA_CHECK(ref == 1 && x == 25 && y == 47);
            s.open_calls.push_back(info_open_calls_hit);
            return s.hit;
        };
        hooks.type_id = [](void* p, oa_ref32 ref) {
            auto& s = get(p);
            OA_CHECK(ref == 1);
            s.open_calls.push_back(info_open_calls_type);
            return s.hit_type;
        };
        hooks.hover = [](void* p) -> const KingdomsUnit* {
            auto& s = get(p);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_hover);
            else
                s.help_calls.push_back(info_help_calls_hover);
            return s.hover ? &s.unit : nullptr;
        };
        hooks.sight =
            [](void* p, const KingdomsPlayer& player, const KingdomsUnit& target) -> int32_t {
            auto& s = get(p);
            OA_CHECK(&player == &s.game.players[2]);
            OA_CHECK(&target == &s.unit);
            if (s.opening)
                s.open_calls.push_back(info_open_calls_sight);
            else
                s.help_calls.push_back(info_help_calls_sight);
            return s.in_sight ? 1 : 0;
        };
        hooks.allocate = [](void* p, uint32_t bytes) {
            auto& s = get(p);
            s.open_calls.push_back(info_open_calls_allocate);
            s.allocation = bytes;
            return &s.dialog;
        };
        hooks.unit = [](void* p, oa_ref32 ref) -> const KingdomsUnit* {
            auto& s = get(p);
            if (ref == 51)
                return &s.carrier;
            OA_CHECK(ref == 53 || ref == 54);
            return &s.cargo[ref == 54 ? 1 : 0];
        };
        hooks.feature = [](void* p, oa_ref32 base, uint16_t index) -> const KingdomsFeature* {
            OA_CHECK(base == 55 && index == 1);
            return &get(p).feature;
        };
        hooks.pool = [](void* p, oa_ref32 ref) -> const KingdomsPlayerPool& {
            OA_CHECK(ref == 56);
            return get(p).pool;
        };
        hooks.count_selected = [](void* p, const KingdomsPlayer& player) {
            auto& s = get(p);
            OA_CHECK(&player == &s.game.players[1]);
            s.help_calls.push_back(info_help_calls_selected);
            return s.selected;
        };
        hooks.next_selected = [](void* p,
                                 const KingdomsPlayer& player,
                                 const KingdomsUnit* start,
                                 bool backwards) -> const KingdomsUnit* {
            auto& s = get(p);
            OA_CHECK(&player == &s.game.players[1] && !start && !backwards);
            s.help_calls.push_back(info_help_calls_first);
            return &s.carrier;
        };
        hooks.action = [](void* p, const KingdomsUnit& owner) {
            auto& s = get(p);
            OA_CHECK(&owner == &s.carrier);
            s.help_calls.push_back(info_help_calls_action);
            return "TITLE";
        };
        hooks.target = [](void* p, const KingdomsUnit& owner) -> const KingdomsUnit* {
            auto& s = get(p);
            OA_CHECK(&owner == &s.carrier);
            s.help_calls.push_back(info_help_calls_target);
            return nullptr;
        };
        std::memcpy(def.unitname, "Priest", sizeof("Priest"));
        attach(dialog.base.help.window, 7, 11);
    }
};

void check_info_close() {
    for (const auto& c : info_close_cases) {
        InfoScene s;
        auto text = c.label_text;
        s.names[0].clear();
        for (; text; text >>= 8)
            s.names[0].push_back(static_cast<char>(text & 255));
        s.dialog.base.help.window.close = c.dialog_closed;
        auto expected = s.dialog;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_close_changes[c.first_change + i];
            OA_CHECK(change.buffer == info_close_dialog && change.offset == 23);
            expected.base.help.window.close = change.value;
        }
        ui_hud_close_unit_info(s.dialog, {17, 1, 2}, s.hooks.card);
        OA_CHECK(std::memcmp(&s.dialog, &expected, sizeof expected) == 0);
    }
}

void check_info_art() {
#ifndef _WIN32
    check_aborts([] {
        InfoScene s;
        s.hooks.screen = nullptr;
        (void)ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
    });
    check_aborts([] {
        InfoScene s;
        s.hooks.menu = nullptr;
        (void)ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
    });
#endif
    for (const auto& c : info_art_cases) {
        InfoScene s;
        std::memset(&s.dialog.pictures, 0xa5, sizeof s.dialog.pictures);
        auto& result = ui_hud_load_unit_info_art(s.dialog, s.game, s.hooks);
        OA_CHECK(&result == &s.dialog && c.result.buffer == info_art_dialog);
        OA_CHECK(result.pictures.name == 91);
        OA_CHECK(s.art_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_art_calls[c.first_call + i];
            OA_CHECK(s.art_calls.at(i) == call.called);
            if (call.called == info_art_calls_construct) {
                OA_CHECK(s.dialog.base.count_when_open == call.arguments[2].offset);
                OA_CHECK(s.dialog.base.place_when_open == call.arguments[3].offset);
                OA_CHECK(s.dialog.base.dismiss_on_close == call.arguments[4].offset);
            } else {
                OA_CHECK(call.arguments[0].offset == offsetof(UnitInfoDialog, pictures));
            }
        }
    }
}

void check_info_motion() {
    const std::vector<std::string> expected[] = {
        {"24.0 u ", "18.00 u", "5400 u "},
        {"u", "u", "u"},
        {"-2.9 u ", "2.20 u", "10800 u "},
        {"2.3 u ", "1.13 u", "1013 u "},
        {"-2.3 u ", "-1.13 u", "338 u "},
        {"0.0 u ", "0.04 u", "5400 u "},
    };
    std::size_t row = 0;
    for (const auto& c : info_motion_cases) {
        InfoScene s;
        s.def.bmcode = c.types_mobile;
        s.def.max_velocity = c.types_speed;
        s.def.acceleration = c.types_accel;
        s.def.turn_rate = c.types_turn;
        const auto* calls = info_motion_calls + c.first_call;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            if (calls[i].called == info_motion_calls_probe)
                s.picture = calls[i].result.offset != 0;
            if (calls[i].called == info_motion_calls_scale)
                s.scale = static_cast<int32_t>(calls[i].result.offset);
        }
        ui_hud_format_motion_stats(s.dialog, static_cast<uint16_t>(c.kind), s.hooks);
        OA_CHECK(s.shown_type == 1);
        OA_CHECK(s.motion_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            OA_CHECK(s.motion_calls.at(i) == calls[i].called);
            if (calls[i].called == info_motion_calls_image) {
                OA_CHECK(s.image_frame == calls[i].arguments[3].offset);
                OA_CHECK(s.image_mode == calls[i].arguments[4].offset);
            }
        }
        OA_CHECK(
            (s.classes ==
             std::vector<std::string>{
                 "UnitImage/Static", "MaxVelocity/Static", "Acceleration/Static", "TurnRate/Static"
             })
        );
        OA_CHECK(
            (s.effects == std::vector<std::string>{"MaxVelocity", "Acceleration", "TurnRate"})
        );
        if (c.types_mobile)
            OA_CHECK((s.lookups == std::vector<std::string>{"m/s", "m/s/s", "deg/s"}));
        else
            OA_CHECK((s.lookups == std::vector<std::string>{"N\\A", "N\\A", "N\\A"}));
        OA_CHECK(s.captions == expected[row]);
        ++row;
    }
}

void check_info_open() {
    for (const auto& c : info_open_cases) {
        InfoScene s;
        s.opening = true;
        s.unit.type_index = c.unit_kind;
        s.game.periodic_seat = c.game_seat;
        const auto* calls = info_open_calls + c.first_call;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[i];
            switch (call.called) {
            case info_open_calls_hit:
                s.hit = call.result.buffer == info_open_desktop;
                break;
            case info_open_calls_type:
                s.hit_type = static_cast<uint16_t>(call.result.offset);
                break;
            case info_open_calls_hover:
                s.hover = call.result.buffer == info_open_unit;
                break;
            case info_open_calls_window:
                s.existing = call.result.buffer == info_open_dialog;
                break;
            case info_open_calls_sight:
                s.in_sight = call.result.offset != 0;
                break;
            default:
                break;
            }
        }
        ui_hud_open_unit_info(s.game, s.hooks);
        OA_CHECK(s.open_calls.size() == c.call_count);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = calls[i];
            OA_CHECK(s.open_calls.at(i) == call.called);
            if (call.called == info_open_calls_stats)
                OA_CHECK(s.shown_type == call.arguments[1].offset);
            if (call.called == info_open_calls_allocate)
                OA_CHECK(s.allocation == call.arguments[0].offset);
        }
    }
}

void check_info_help() {
    const std::vector<std::string> help[] = {
        {"TITLE\n14/21", "+3\n-5"},
        {"TITLE\n20/20", "+1\n-1"},
        {"TITLE 2", "+1\n-0"},
        {"TITLE\n-4/-4", "+0\n-0"},
        {"TITLE\n2/45", "+0\n-3"},
        {std::string(249, 'T') + "\n14/21", "+3\n-5"},
        {"TITLE\n1/1", "+3\n-5"},
    };
    const std::vector<std::string> captions[] = {
        {"", "+3", "-5"},
        {"", "+1", "-1"},
        {"TITLE", "+1", "-0"},
        {"TITLE", "+0", "-0"},
        {"", "+0", "-3"},
        {"", "+3", "-5"},
        {"", "+3", "-5"},
    };
    std::size_t row = 0;
    for (const auto& c : info_help_cases) {
        InfoScene s;
        if (row == 5)
            s.help_title.assign(249, 'T');
        s.updating = true;
        s.game.local_seat = c.game_local;
        s.game.periodic_seat = c.game_viewer;
        s.game.hover_feature = c.game_feature;
        s.game.feature_defs = 55;
        s.game.players[1].float_object = 56;
        s.feature.flags = c.features_flags;
        s.def.capability_flags = c.type_flags;
        s.unit.seat_byte = c.unit_seat;
        s.unit.carrier = 51;
        s.carrier.seat_byte = c.carrier_seat;
        s.carrier.def = 52;
        s.carrier.chain = 53;
        s.cargo[0].chain_next = 54;
        s.desk.leading[6] = 1;
        s.hooks.panels = static_cast<int32_t>(c.panels);
        s.hooks.show_names = c.bits_names != 0;
        s.hooks.show_details = c.bits_details != 0;
        s.pool.cap = std::bit_cast<float>(c.pool_cap);
        s.pool.samples[0] = {
            std::bit_cast<float>(c.pool_level),
            std::bit_cast<float>(c.pool_made),
            std::bit_cast<float>(c.pool_used)
        };
        s.bar.panel.parent = 1;
        auto& ball = s.windows[2];
        auto& back = s.windows[6];
        ball.state_count = c.ball_frames;
        ball.state_index = c.ball_frame;
        back.enabled = c.back_enabled;
        s.attach(s.bar.panel, 5, 7);
        s.attach(s.windows[0], 1, 2);
        s.attach(s.windows[1], 2, 5);
        std::vector<InfoHelpCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_help_calls[c.first_call + i];
            if (call.called == info_help_calls_match && !call.result.offset)
                s.names[0] = "Other";
            if (call.called == info_help_calls_hover)
                s.hover = call.result.buffer == info_help_unit;
            if (call.called == info_help_calls_sight)
                s.in_sight = call.result.offset != 0;
            if (call.called == info_help_calls_selected)
                s.selected = static_cast<int32_t>(call.result.offset);
            if (call.called != info_help_calls_child && call.called != info_help_calls_cast &&
                call.called != info_help_calls_match && call.called != info_help_calls_hover_window)
                expected.push_back(call.called);
        }
        ui_hud_update_unit_info_text(s.bar, s.game, s.hooks);
        OA_CHECK(s.help_calls == expected);
        OA_CHECK(s.help == help[row]);
        OA_CHECK(s.captions == captions[row]);
        OA_CHECK((s.effects == std::vector<std::string>{"ActionText", "PositiveM", "NegativeM"}));
        OA_CHECK((
            s.classes ==
            std::vector<std::string>{
                "ActionText/Static", "ActionTextBack/Static", "UnitMenu/Panel", "CrystalBall/Static"
            }
        ));
        OA_CHECK(s.lookups.size() == 1);
        OA_CHECK(
            s.lookups.at(0) ==
            (row == 2 ? "TRANSPORT_CARRYING_HELPTEXT" : "CRYSTALBALL_MOGRIUM_MESSAGE")
        );
        OA_CHECK(s.windows[0].help_text == 1 && ball.help_text == 2);
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_help_changes[c.first_change + i];
            if (change.buffer == info_help_ball) {
                OA_CHECK(change.offset == 60);
                OA_CHECK(ball.state_index == change.value);
            } else {
                OA_CHECK(change.buffer == info_help_back && change.offset == 20);
                OA_CHECK(back.enabled == change.value);
            }
        }
        ++row;
    }
}

// Reference cases, generated: set nnyrnwxzms, 3 cases. Do not edit by hand.
enum InfoPanelsBuffer : int8_t {
    info_panels_bar,
    info_panels_game,
    info_panels_features,
    info_panels_options,
    info_panels_bits,
    info_panels_unit,
    info_panels_type,
    info_panels_first,
    info_panels_second,
    info_panels_top,
    info_panels_bottom,
    info_panels_table,
    info_panels_title
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoPanelsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoPanelsCase {
    InfoPanelsRef self{};
    uint8_t game_local{};
    uint8_t game_viewer{};
    uint16_t game_feature{};
    InfoPanelsRef game_features{};
    uint32_t features_flags{};
    InfoPanelsRef options_bits{};
    uint8_t bits_names{};
    uint8_t bits_details{};
    uint8_t unit_seat{};
    InfoPanelsRef unit_definition{};
    InfoPanelsRef top_table{};
    uint8_t top_enabled{};
    uint8_t bottom_enabled{};
    InfoPanelsRef game_ref{};
    InfoPanelsRef options_ref{};
    /// Index into info_panels_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into info_panels_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoPanelsCase info_panels_cases[] = {
    {{info_panels_bar, 0},
     1u,
     2u,
     1u,
     {info_panels_features, 0},
     512u,
     {info_panels_bits, 0},
     1u,
     1u,
     2u,
     {info_panels_type, 0},
     {info_panels_table, 0},
     3u,
     3u,
     {info_panels_game, 0},
     {info_panels_options, 0},
     0,
     2,
     0,
     33},
    {{info_panels_bar, 0},
     1u,
     2u,
     1u,
     {info_panels_features, 0},
     512u,
     {info_panels_bits, 0},
     0u,
     1u,
     2u,
     {info_panels_type, 0},
     {info_panels_table, 0},
     3u,
     3u,
     {info_panels_game, 0},
     {info_panels_options, 0},
     2,
     2,
     33,
     36},
    {{info_panels_bar, 0},
     1u,
     2u,
     1u,
     {info_panels_features, 0},
     1u,
     {info_panels_bits, 0},
     0u,
     0u,
     2u,
     {info_panels_type, 0},
     {info_panels_table, 0},
     3u,
     3u,
     {info_panels_game, 0},
     {info_panels_options, 0},
     4,
     2,
     69,
     32},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InfoPanelsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InfoPanelsChange info_panels_changes[] = {
    {info_panels_top, 20, 0x01},
    {info_panels_bottom, 20, 0x00},
    {info_panels_top, 20, 0x01},
    {info_panels_bottom, 20, 0x00},
    {info_panels_top, 20, 0x01},
    {info_panels_bottom, 20, 0x00},
};

enum InfoPanelsCalled : uint8_t {
    info_panels_calls_hover,
    info_panels_calls_selected,
    info_panels_calls_first,
    info_panels_calls_desktop,
    info_panels_calls_lookup,
    info_panels_calls_child,
    info_panels_calls_cast,
    info_panels_calls_target,
    info_panels_calls_caption,
    info_panels_calls_mode
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoPanelsCall {
    InfoPanelsCalled called{};
    uint8_t argument_count{};
    InfoPanelsRef arguments[5]{};
    InfoPanelsRef result{};
};

inline constexpr InfoPanelsCall info_panels_calls[] = {
    {info_panels_calls_hover, 0, {}, {-1, 0}},
    {info_panels_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_first, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {info_panels_top, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_top, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_top, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_lookup, 1, {{info_panels_features, 448}}, {info_panels_title, 0}},
    {info_panels_calls_lookup, 1, {{info_panels_features, 320}}, {info_panels_title, 0}},
    {info_panels_calls_caption, 3, {{info_panels_top, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_second, 0}},
    {info_panels_calls_child,
     3,
     {{info_panels_second, 0}, {-3, 0}, {-3, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_bottom, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_hover, 0, {}, {-1, 0}},
    {info_panels_calls_selected, 0, {}, {-1, 1}},
    {info_panels_calls_first, 2, {{-1, 0}, {-1, 0}}, {info_panels_unit, 0}},
    {info_panels_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_first, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {info_panels_top, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_top, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_top, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_mode, 0, {}, {-1, 0}},
    {info_panels_calls_caption, 3, {{info_panels_top, 0}, {-2, 0}, {-1, 1}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_target, 1, {{info_panels_unit, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_second, 0}},
    {info_panels_calls_child,
     3,
     {{info_panels_second, 0}, {-3, 0}, {-3, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_bottom, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_hover, 0, {}, {-1, 0}},
    {info_panels_calls_desktop, 2, {{-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_first, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {info_panels_top, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_top, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_top, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_lookup, 1, {{info_panels_features, 448}}, {info_panels_title, 0}},
    {info_panels_calls_caption,
     3,
     {{info_panels_top, 0}, {info_panels_title, 0}, {-1, 1}},
     {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_first, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-1, 0}}, {info_panels_second, 0}},
    {info_panels_calls_child,
     3,
     {{info_panels_second, 0}, {-3, 0}, {-3, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_cast,
     5,
     {{info_panels_bottom, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}},
     {info_panels_bottom, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_cast, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_second, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {info_panels_calls_child, 3, {{info_panels_bar, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};
// End of reference cases nnyrnwxzms.

void check_info_panels() {
    constexpr const char* captions[] = {"(TITLE) TITLE", "Priest", "TITLE"};
    std::size_t row = 0;
    for (const auto& c : info_panels_cases) {
        InfoScene s;
        s.updating = true;
        s.hooks.find = [](void* p, const char* name, const char* kind) -> KingdomsWindow* {
            InfoScene::get(p).help_calls.push_back(info_help_calls_desktop);
            OA_CHECK(std::string(name) == "InGameDesktop" && !kind);
            return nullptr;
        };
        s.game.local_seat = c.game_local;
        s.game.periodic_seat = c.game_viewer;
        s.game.hover_feature = c.game_feature;
        s.game.feature_defs = 55;
        s.feature.flags = c.features_flags;
        s.carrier.seat_byte = c.unit_seat;
        s.carrier.def = 52;
        std::memcpy(s.def.name, "Priest", sizeof("Priest"));
        s.hooks.show_names = c.bits_names != 0;
        s.hooks.show_details = c.bits_details != 0;
        auto& top = s.windows[13];
        auto& bottom = s.windows[10];
        top.enabled = c.top_enabled;
        bottom.enabled = c.bottom_enabled;
        s.names[10] = "UnitText";
        s.attach(s.bar.panel, 11, 13);
        s.attach(s.windows[11], 13, 14);
        s.attach(s.windows[12], 10, 11);
        std::vector<InfoHelpCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_panels_calls[c.first_call + i];
            switch (call.called) {
            case info_panels_calls_hover:
                expected.push_back(info_help_calls_hover);
                break;
            case info_panels_calls_selected:
                s.selected = static_cast<int32_t>(call.result.offset);
                expected.push_back(info_help_calls_selected);
                break;
            case info_panels_calls_first:
                expected.push_back(info_help_calls_first);
                break;
            case info_panels_calls_desktop:
                expected.push_back(info_help_calls_desktop);
                break;
            case info_panels_calls_lookup:
                expected.push_back(info_help_calls_lookup);
                break;
            case info_panels_calls_caption:
                expected.push_back(info_help_calls_caption);
                break;
            case info_panels_calls_target:
                expected.push_back(info_help_calls_target);
                break;
            default:
                break;
            }
        }
        ui_hud_update_unit_info_text(s.bar, s.game, s.hooks);
        OA_CHECK(s.help_calls == expected);
        OA_CHECK(s.captions == std::vector<std::string>{captions[row]});
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = info_panels_changes[c.first_change + i];
            OA_CHECK(change.offset == 20);
            OA_CHECK(
                (change.buffer == info_panels_top ? top.enabled : bottom.enabled) == change.value
            );
        }
        ++row;
    }
}

// Reference cases, generated: set mggprzshxt, 1 case. Do not edit by hand.
enum InfoFastBuffer : int8_t {
    info_fast_dialog,
    info_fast_game,
    info_fast_types,
    info_fast_control,
    info_fast_table,
    info_fast_suffix
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InfoFastRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InfoFastCase {
    InfoFastRef self{};
    uint32_t kind{};
    InfoFastRef game_types{};
    uint8_t types_mobile{};
    int32_t types_speed{};
    int32_t types_accel{};
    uint16_t types_turn{};
    InfoFastRef control_table{};
    InfoFastRef game_ref{};
    /// Index into info_fast_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InfoFastCase info_fast_cases[] = {
    {{info_fast_dialog, 0},
     1u,
     {info_fast_types, 0},
     1u,
     2147483647,
     -2147483647,
     32768u,
     {info_fast_table, 0},
     {info_fast_game, 0},
     0,
     15},
};

enum InfoFastCalled : uint8_t {
    info_fast_calls_child,
    info_fast_calls_probe,
    info_fast_calls_image,
    info_fast_calls_caption,
    info_fast_calls_lookup,
    info_fast_calls_scale
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InfoFastCall {
    InfoFastCalled called{};
    uint8_t argument_count{};
    InfoFastRef arguments[5]{};
    InfoFastRef result{};
};

inline constexpr InfoFastCall info_fast_calls[] = {
    {info_fast_calls_child, 3, {{info_fast_dialog, 0}, {-3, 0}, {-3, 0}}, {info_fast_control, 0}},
    {info_fast_calls_probe, 2, {{info_fast_dialog, 161}, {info_fast_types, 708}}, {-1, 1}},
    {info_fast_calls_image,
     5,
     {{info_fast_control, 0}, {-3, 0}, {info_fast_types, 708}, {-1, 0}, {-1, 9}},
     {-1, 0}},
    {info_fast_calls_child, 3, {{info_fast_dialog, 0}, {-3, 0}, {-3, 0}}, {info_fast_control, 0}},
    {info_fast_calls_lookup, 1, {{-3, 0}}, {info_fast_suffix, 0}},
    {info_fast_calls_scale, 0, {}, {-1, 30}},
    {info_fast_calls_caption, 3, {{info_fast_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_fast_calls_child, 3, {{info_fast_dialog, 0}, {-3, 0}, {-3, 0}}, {info_fast_control, 0}},
    {info_fast_calls_lookup, 1, {{-3, 0}}, {info_fast_suffix, 0}},
    {info_fast_calls_scale, 0, {}, {-1, 30}},
    {info_fast_calls_caption, 3, {{info_fast_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
    {info_fast_calls_child, 3, {{info_fast_dialog, 0}, {-3, 0}, {-3, 0}}, {info_fast_control, 0}},
    {info_fast_calls_lookup, 1, {{-3, 0}}, {info_fast_suffix, 0}},
    {info_fast_calls_scale, 0, {}, {-1, 30}},
    {info_fast_calls_caption, 3, {{info_fast_control, 0}, {-2, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases mggprzshxt.

void check_info_fast() {
    for (const auto& c : info_fast_cases) {
        InfoScene s;
        s.def.bmcode = c.types_mobile;
        s.def.max_velocity = c.types_speed;
        s.def.acceleration = c.types_accel;
        s.def.turn_rate = c.types_turn;
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = info_fast_calls[c.first_call + i];
            if (call.called == info_fast_calls_probe)
                s.picture = call.result.offset != 0;
            if (call.called == info_fast_calls_scale)
                s.scale = static_cast<int32_t>(call.result.offset);
        }
        ui_hud_format_motion_stats(s.dialog, static_cast<uint16_t>(c.kind), s.hooks);
        OA_CHECK(s.shown_type == 1);
        OA_CHECK(s.motion_calls.size() == c.call_count);
        OA_CHECK(
            (s.captions == std::vector<std::string>{"393216.0 u ", "-393216.00 u", "5400 u "})
        );
    }
}

void check_text() {
    check_info_fast();
    check_info_panels();
    check_info_close();
    check_info_art();
    check_info_motion();
    check_info_open();
    check_info_help();
}

} // namespace text_tests

} // namespace

int main() {
    selection_tests::check_selection();
    bar_tests::check_bar();
    card_tests::check_card();
    text_tests::check_text();
    return oa::test::check_exit_status();
}
