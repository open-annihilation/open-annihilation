// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Selection, pointer events, display layout, loading and battle cleanup.
#include "oa/kingdoms/ui/hud/desktop.hpp"
#include "oa/kingdoms/sim/orders/vtol_build.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <memory>
#include <span>
#include <stdint.h>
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
using namespace oa::kingdoms::ui::hud;

// Reference cases, generated: set xwqnyvkqnq, 7 cases. Do not edit by hand.
enum HoverPickBuffer : int8_t { hover_pick_game, hover_pick_units };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HoverPickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HoverPickCase {
    HoverPickRef game_first{};
    HoverPickRef game_last{};
    uint16_t game_hover{};
    uint32_t units_zero{};
    uint32_t units_flags{};
    uint32_t units_other{};
    HoverPickRef match{};
    HoverPickRef result{};
};

inline constexpr HoverPickCase hover_pick_cases[] = {
    {{hover_pick_units, 0},
     {hover_pick_units, 312},
     0u,
     16777216u,
     16777216u,
     16777216u,
     {hover_pick_game, 0},
     {-1, 0}},
    {{hover_pick_units, 0},
     {hover_pick_units, 312},
     1u,
     16777216u,
     16777216u,
     16777216u,
     {hover_pick_game, 0},
     {hover_pick_units, 312}},
    {{hover_pick_units, 0},
     {hover_pick_units, 312},
     1u,
     16777216u,
     4278190079u,
     16777216u,
     {hover_pick_game, 0},
     {-1, 0}},
    {{hover_pick_units, 0},
     {hover_pick_units, 312},
     2u,
     16777216u,
     0u,
     16777216u,
     {hover_pick_game, 0},
     {-1, 0}},
    {{hover_pick_units, 0},
     {hover_pick_units, 624},
     2u,
     16777216u,
     0u,
     16777216u,
     {hover_pick_game, 0},
     {hover_pick_units, 624}},
    {{hover_pick_units, 0},
     {hover_pick_units, 624},
     1u,
     16777216u,
     16781312u,
     16777216u,
     {hover_pick_game, 0},
     {hover_pick_units, 312}},
    {{hover_pick_units, 0},
     {hover_pick_units, 312},
     65535u,
     16777216u,
     0u,
     16777216u,
     {hover_pick_game, 0},
     {-1, 0}},
};
// End of reference cases xwqnyvkqnq.

// Reference cases, generated: set hwjvspnrqg, 4 cases. Do not edit by hand.
enum OrderResetBuffer : int8_t { order_reset_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct OrderResetCase {
    uint8_t game_mode{};
    uint32_t game_model{};
    uint32_t game_flags{};
    OrderResetRef match{};
    /// Index into order_reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into order_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr OrderResetCase order_reset_cases[] = {
    {0u, 0u, 0u, {order_reset_game, 0}, 0, 1, 0, 0},
    {8u, 305419896u, 4294967295u, {order_reset_game, 0}, 1, 6, 0, 1},
    {1u, 1u, 64u, {order_reset_game, 0}, 7, 2, 1, 1},
    {2u, 0u, 129u, {order_reset_game, 0}, 9, 1, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderResetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr OrderResetChange order_reset_changes[] = {
    {order_reset_game, 95788, 0x01},
    {order_reset_game, 95788, 0x01},
    {order_reset_game, 95791, 0x00},
    {order_reset_game, 95792, 0x00},
    {order_reset_game, 95793, 0x00},
    {order_reset_game, 95794, 0x00},
    {order_reset_game, 95795, 0xbf},
    {order_reset_game, 95791, 0x00},
    {order_reset_game, 95795, 0x00},
    {order_reset_game, 95788, 0x01},
};

enum OrderResetCalled : uint8_t { order_reset_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OrderResetCall {
    OrderResetCalled called{};
    uint8_t argument_count{};
    OrderResetRef arguments[1]{};
    OrderResetRef result{};
};

inline constexpr OrderResetCall order_reset_calls[] = {
    {order_reset_calls_release, 1, {{-1, 305419896}}, {-1, 0}},
    {order_reset_calls_release, 1, {{-1, 1}}, {-1, 0}},
};
// End of reference cases hwjvspnrqg.

// Reference cases, generated: set sgwqgvvngy, 3 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RootResetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RootResetCase {
    /// Index into root_reset_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RootResetCase root_reset_cases[] = {
    {0, 6},
    {6, 6},
    {12, 7},
};

enum RootResetCalled : uint8_t {
    root_reset_calls_lock,
    root_reset_calls_enter,
    root_reset_calls_leave,
    root_reset_calls_find,
    root_reset_calls_cast_panel,
    root_reset_calls_reset
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RootResetCall {
    RootResetCalled called{};
    uint8_t argument_count{};
    RootResetRef arguments[5]{};
    RootResetRef result{};
};

inline constexpr RootResetCall root_reset_calls[] = {
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {root_reset_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 0}},
    {root_reset_calls_cast_panel, 5, {{-1, 0}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {root_reset_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {root_reset_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {root_reset_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {root_reset_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {root_reset_calls_reset, 1, {{-1, 45}}, {-1, 0}},
    {root_reset_calls_lock, 0, {}, {-1, 37}},
    {root_reset_calls_leave, 1, {{-1, 37}}, {-1, 0}},
};
// End of reference cases sgwqgvvngy.

// Reference cases, generated: set jtwnvwyvxm, 18 cases. Do not edit by hand.
enum ClickUnitBuffer : int8_t {
    click_unit_game,
    click_unit_units,
    click_unit_ids,
    click_unit_mouse
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClickUnitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClickUnitCase {
    ClickUnitRef sample{};
    ClickUnitRef game_first{};
    ClickUnitRef game_last{};
    uint16_t game_hover{};
    uint8_t game_seat{};
    ClickUnitRef game_visible{};
    uint32_t game_count{};
    uint8_t units_seat{};
    uint32_t units_flags{};
    /// Bit pattern.
    uint32_t units_build{};
    uint32_t units_hold{};
    ClickUnitRef units_carrier{};
    uint32_t units_other{};
    uint16_t ids_id{};
    uint32_t mouse_keys{};
    ClickUnitRef match{};
    /// Index into click_unit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into click_unit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClickUnitCase click_unit_cases[] = {
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     0u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     0u,
     {click_unit_game, 0},
     0,
     0,
     0,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     1u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     0u,
     {click_unit_game, 0},
     0,
     0,
     0,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     0u,
     {click_unit_game, 0},
     0,
     1,
     0,
     2},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777456u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     0u,
     {click_unit_game, 0},
     1,
     1,
     2,
     2},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777264u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     2,
     1,
     4,
     1},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     3,
     1,
     5,
     1},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     8u,
     {click_unit_game, 0},
     4,
     1,
     6,
     2},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16781344u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     0,
     8,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777216u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     0,
     8,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x3e000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     0,
     8,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     1u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     0,
     8,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {click_unit_units, 624},
     1u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     0,
     8,
     0},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {click_unit_units, 624},
     67108864u,
     1u,
     4u,
     {click_unit_game, 0},
     5,
     1,
     8,
     1},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x7fc00001u,
     0u,
     {-1, 0},
     0u,
     1u,
     4u,
     {click_unit_game, 0},
     6,
     1,
     9,
     1},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     1u,
     {click_unit_game, 0},
     7,
     1,
     10,
     2},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     1u,
     5u,
     {click_unit_game, 0},
     8,
     1,
     12,
     1},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     16777456u,
     1u,
     0u,
     {click_unit_game, 0},
     9,
     2,
     13,
     2},
    {{click_unit_mouse, 0},
     {click_unit_units, 0},
     {click_unit_units, 624},
     1u,
     2u,
     {click_unit_ids, 0},
     1u,
     2u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     16777456u,
     1u,
     4u,
     {click_unit_game, 0},
     11,
     1,
     15,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClickUnitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClickUnitChange click_unit_changes[] = {
    {click_unit_units, 616, 0x70},
    {click_unit_units, 616, 0x70},
    {click_unit_units, 616, 0x20},
    {click_unit_units, 616, 0x30},
    {click_unit_units, 616, 0x70},
    {click_unit_units, 616, 0x30},
    {click_unit_units, 616, 0x30},
    {click_unit_units, 616, 0x70},
    {click_unit_units, 616, 0x30},
    {click_unit_units, 616, 0x70},
    {click_unit_units, 928, 0x20},
    {click_unit_units, 616, 0x30},
};

enum ClickUnitCalled : uint8_t { click_unit_calls_sound, click_unit_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClickUnitCall {
    ClickUnitCalled called{};
    uint8_t argument_count{};
    ClickUnitRef arguments[2]{};
    ClickUnitRef result{};
};

inline constexpr ClickUnitCall click_unit_calls[] = {
    {click_unit_calls_sound, 2, {{click_unit_units, 312}, {-1, 15}}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_sound, 2, {{click_unit_units, 312}, {-1, 15}}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_sound, 2, {{click_unit_units, 312}, {-1, 15}}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_sound, 2, {{click_unit_units, 312}, {-1, 15}}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_sound, 2, {{click_unit_units, 312}, {-1, 15}}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
    {click_unit_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases jtwnvwyvxm.

// Reference cases, generated: set ynhrhwzrhz, 18 cases. Do not edit by hand.
enum RightPressBuffer : int8_t {
    right_press_game,
    right_press_units,
    right_press_prefs,
    right_press_controls,
    right_press_mouse
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RightPressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RightPressCase {
    RightPressRef sample{};
    RightPressRef game_first{};
    RightPressRef game_last{};
    uint16_t game_hover{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    RightPressRef game_begin{};
    RightPressRef game_end{};
    uint32_t game_cursor{};
    uint32_t units_flags{};
    RightPressRef prefs_controls{};
    uint8_t controls_enabled{};
    uint32_t mouse_keys{};
    RightPressRef match{};
    RightPressRef settings{};
    int32_t result{};
    /// Index into right_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into right_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RightPressCase right_press_cases[] = {
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     0u,
     67u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     0,
     2,
     0,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     2u,
     0u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     0u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     2,
     1,
     0,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     3u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     3,
     1,
     0,
     5},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     1u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     4,
     1,
     5,
     5},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     5,
     0,
     10,
     1},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777456u,
     {right_press_controls, 0},
     1u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     5,
     1,
     11,
     7},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     2u,
     4u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     18,
     7},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     1u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     25,
     7},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     4u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     3u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777232u,
     {right_press_controls, 0},
     0u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     0,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777232u,
     {right_press_controls, 0},
     0u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     0,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777232u,
     {right_press_controls, 0},
     0u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     0,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     1u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     0u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     0u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777232u,
     {right_press_controls, 0},
     1u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     0,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     0u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     1u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     4u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16781328u,
     {right_press_controls, 0},
     1u,
     8u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     4u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     16777232u,
     {right_press_controls, 0},
     1u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     0,
     6,
     0,
     32,
     0},
    {{right_press_mouse, 0},
     {right_press_units, 0},
     {right_press_units, 312},
     0u,
     1u,
     2147483649u,
     {right_press_units, 312},
     {right_press_units, 312},
     213u,
     0u,
     {right_press_controls, 0},
     2u,
     0u,
     {right_press_game, 0},
     {right_press_prefs, 0},
     1,
     6,
     1,
     32,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RightPressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RightPressChange right_press_changes[] = {
    {right_press_game, 95788, 0x01},
    {right_press_game, 95795, 0x03},
    {right_press_game, 95788, 0x01},
    {right_press_game, 95795, 0x23},
    {right_press_game, 95795, 0x21},
    {right_press_units, 616, 0x20},
    {right_press_game, 95795, 0x21},
};

enum RightPressCalled : uint8_t {
    right_press_calls_lock,
    right_press_calls_enter,
    right_press_calls_leave,
    right_press_calls_find,
    right_press_calls_cast_panel,
    right_press_calls_reset,
    right_press_calls_show,
    right_press_calls_look
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RightPressCall {
    RightPressCalled called{};
    uint8_t argument_count{};
    RightPressRef arguments[5]{};
    RightPressRef result{};
};

inline constexpr RightPressCall right_press_calls[] = {
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_show, 1, {{-1, 213}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_show, 1, {{-1, 213}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_look, 0, {}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {right_press_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {right_press_calls_reset, 1, {{-1, 45}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {right_press_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {right_press_calls_reset, 1, {{-1, 45}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_find, 2, {{-3, 0}, {-3, 0}}, {-1, 45}},
    {right_press_calls_cast_panel, 5, {{-1, 45}, {-1, 0}, {-3, 0}, {-3, 0}, {-1, 0}}, {-1, 45}},
    {right_press_calls_reset, 1, {{-1, 45}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {right_press_calls_show, 1, {{-1, 213}}, {-1, 0}},
    {right_press_calls_lock, 0, {}, {-1, 37}},
    {right_press_calls_leave, 1, {{-1, 37}}, {-1, 0}},
};
// End of reference cases ynhrhwzrhz.

/// Keeps the battle and simulation looking at the same unit pool.
struct PointerFixture {
    static constexpr oa_ref32 pool_base = 100;
    static inline KingdomsUnit* current{};
    KingdomsGame game{};
    std::array<KingdomsUnit, 3> units{};
    KingdomsUnitDef definitions[2]{};
    uint16_t visible[1]{};
    Desktop desktop{game, units, visible, definitions};
    sim::orders::OrderGesture mouse{};
    std::vector<ClickUnitCalled> click_calls{};
    std::string cue{};

    explicit PointerFixture(const auto& row) {
        current = units.data();
        game.unit_array_begin = pool_base + static_cast<uint32_t>(row.game_first.offset);
        game.unit_array_end = pool_base + static_cast<uint32_t>(row.game_last.offset);
        game.hover_unit = row.game_hover;
        units[1].flags = row.units_flags;
        desktop.hooks.context = this;
        desktop.hooks.record_at = [](oa_ref32 slot) -> void* {
            return current + (slot - pool_base) / 312;
        };
        desktop.hooks.refresh_selection = [](void* p) {
            static_cast<PointerFixture*>(p)->click_calls.push_back(click_unit_calls_refresh);
        };
    }

    ~PointerFixture() { current = nullptr; }
};

/// Records which window services ran and the references they received.
struct PanelFixture {
    DesktopHooks hooks{};
    DesktopPanel panel{};

    struct Event {
        RightPressCalled action{};
        oa_ref32 value{};
    };

    std::vector<Event> events{};

    explicit PanelFixture(auto calls) {
        for (const auto& call : calls) {
            if (static_cast<int>(call.called) == right_press_calls_find)
                panel.window = static_cast<oa_ref32>(call.result.offset);
            if (static_cast<int>(call.called) == right_press_calls_cast_panel) {
                OA_CHECK(call.arguments[0].offset == panel.window);
                panel.in_game = call.result.offset != 0;
            }
        }
        hooks.context = this;
        hooks.gui_lock = [](void* p) -> oa_ref32 {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_lock});
            return 37;
        };
        hooks.enter = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_enter, id});
        };
        hooks.leave = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_leave, id});
        };
        hooks.find_panel = [](void* p, const char* title, const char* kind) {
            auto& self = *static_cast<PanelFixture*>(p);
            OA_CHECK(std::string_view(title) == "InGameDesktop");
            OA_CHECK(std::string_view(kind) == "Panel");
            self.events.push_back({right_press_calls_find});
            return self.panel;
        };
        hooks.reset_panel = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_reset, id});
        };
        hooks.show_cursor = [](void* p, oa_ref32 id) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_show, id});
        };
        hooks.begin_mouse_look = [](void* p) {
            static_cast<PanelFixture*>(p)->events.push_back({right_press_calls_look});
        };
    }

    void check(auto calls) const {
        size_t n = 0;
        for (const auto& call : calls) {
            const auto action = static_cast<RightPressCalled>(call.called);
            if (action == right_press_calls_cast_panel)
                continue;
            OA_CHECK(n < events.size());
            if (n >= events.size())
                return;
            OA_CHECK(events[n].action == action);
            if (call.argument_count == 1)
                OA_CHECK(events[n].value == call.arguments[0].offset);
            if (action == right_press_calls_lock)
                OA_CHECK(call.result.offset == 37);
            ++n;
        }
        OA_CHECK(n == events.size());
    }
};

/// Applies one recorded byte to an independent copy of the expected record.
void expect_change(auto& expected, const auto& change) {
    auto bytes = std::as_writable_bytes(std::span(&expected, 1));
    OA_CHECK(change.offset < bytes.size());
    if (change.offset < bytes.size())
        bytes[change.offset] = static_cast<std::byte>(change.value);
}

// Reference cases, generated: set rqwqvnzvyx, 10 cases. Do not edit by hand.
enum ConfirmSiteBuffer : int8_t {
    confirm_site_game,
    confirm_site_unit,
    confirm_site_defs,
    confirm_site_prefs,
    confirm_site_controls,
    confirm_site_mouse,
    confirm_site_scripts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ConfirmSiteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ConfirmSiteCase {
    const char* name{};
    ConfirmSiteRef sample{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    ConfirmSiteRef game_begin{};
    ConfirmSiteRef game_end{};
    uint32_t game_cursor{};
    int32_t game_sounds{};
    uint8_t game_refused[13]{};
    uint8_t game_accepted[10]{};
    ConfirmSiteRef game_types{};
    uint16_t game_product{};
    ConfirmSiteRef unit_defp{};
    uint32_t unit_flags{};
    uint32_t defs_builder{};
    int16_t defs_width{};
    int16_t defs_depth{};
    ConfirmSiteRef prefs_controls{};
    uint8_t controls_enabled{};
    uint32_t mouse_keys{};
    ConfirmSiteRef scripts_reserve{};
    ConfirmSiteRef scripts_build{};
    uint8_t scripts_name[12]{};
    ConfirmSiteRef match{};
    ConfirmSiteRef settings{};
    ConfirmSiteRef first_kind{};
    ConfirmSiteRef last_kind{};
    int32_t result{};
    /// Index into confirm_site_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into confirm_site_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ConfirmSiteCase confirm_site_cases[] = {
    {"start pan",
     {confirm_site_mouse, 0},
     1u,
     1u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     0,
     1,
     0,
     5},
    {"alternate",
     {confirm_site_mouse, 0},
     1u,
     1u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     1u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     0,
     1,
     0,
     5,
     0},
    {"no pan",
     {confirm_site_mouse, 0},
     1u,
     2u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     0,
     1,
     0,
     5,
     0},
    {"other command",
     {confirm_site_mouse, 0},
     2u,
     1u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     0,
     1,
     0,
     5,
     0},
    {"refuse",
     {confirm_site_mouse, 0},
     14u,
     5u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     1,
     0,
     5,
     1},
    {"place",
     {confirm_site_mouse, 0},
     14u,
     196u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     1u,
     1u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     1,
     2,
     6,
     2},
    {"repeat",
     {confirm_site_mouse, 0},
     14u,
     132u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     5u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     3,
     1,
     8,
     2},
    {"remove queued",
     {confirm_site_mouse, 0},
     14u,
     132u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     5u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     4,
     2,
     10,
     2},
    {"locked repeat",
     {confirm_site_mouse, 0},
     14u,
     388u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     13u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     6,
     1,
     12,
     2},
    {"control",
     {confirm_site_mouse, 0},
     14u,
     132u,
     {confirm_site_unit, 0},
     {confirm_site_unit, 0},
     213u,
     2,
     {110u, 111u, 116u, 111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {111u, 107u, 116u, 111u, 98u, 117u, 105u, 108u, 100u, 0u},
     {confirm_site_defs, 0},
     1u,
     {confirm_site_defs, 0},
     16777232u,
     256u,
     2,
     2,
     {confirm_site_controls, 0},
     0u,
     9u,
     {confirm_site_scripts, 50},
     {confirm_site_scripts, 51},
     {77u, 79u, 66u, 73u, 76u, 69u, 66u, 85u, 73u, 76u, 68u, 0u},
     {confirm_site_game, 0},
     {confirm_site_prefs, 0},
     {confirm_site_scripts, 0},
     {confirm_site_scripts, 50},
     1,
     7,
     1,
     14,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ConfirmSiteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ConfirmSiteChange confirm_site_changes[] = {
    {confirm_site_game, 95795, 0x21},
    {confirm_site_game, 95788, 0x01},
    {confirm_site_game, 95795, 0x84},
    {confirm_site_game, 95795, 0xc4},
    {confirm_site_game, 95795, 0xc4},
    {confirm_site_game, 95796, 0x02},
    {confirm_site_game, 95788, 0x01},
    {confirm_site_game, 95788, 0x01},
};

enum ConfirmSiteCalled : uint8_t {
    confirm_site_calls_lock,
    confirm_site_calls_enter,
    confirm_site_calls_leave,
    confirm_site_calls_show,
    confirm_site_calls_issue,
    confirm_site_calls_play
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ConfirmSiteCall {
    ConfirmSiteCalled called{};
    uint8_t argument_count{};
    ConfirmSiteRef arguments[10]{};
    ConfirmSiteRef result{};
};

inline constexpr ConfirmSiteCall confirm_site_calls[] = {
    {confirm_site_calls_lock, 0, {}, {-1, 37}},
    {confirm_site_calls_enter, 1, {{-1, 37}}, {-1, 0}},
    {confirm_site_calls_show, 1, {{-1, 213}}, {-1, 0}},
    {confirm_site_calls_lock, 0, {}, {-1, 37}},
    {confirm_site_calls_leave, 1, {{-1, 37}}, {-1, 0}},
    {confirm_site_calls_play, 4, {{-1, 0}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {confirm_site_calls_issue,
     10,
     {{-2, 0},
      {-1, 0},
      {-1, 0},
      {confirm_site_unit, 0},
      {-1, 0},
      {-2, 0},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {confirm_site_calls_play, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {confirm_site_calls_issue,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 0},
      {confirm_site_unit, 0},
      {-1, 0},
      {-2, 0},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {confirm_site_calls_play, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {confirm_site_calls_issue,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 0},
      {confirm_site_unit, 0},
      {-1, 0},
      {-2, 0},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 1}},
     {-1, 1}},
    {confirm_site_calls_play, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {confirm_site_calls_issue,
     10,
     {{-2, 0},
      {-1, 0},
      {-1, 0},
      {confirm_site_unit, 0},
      {-1, 0},
      {-2, 0},
      {-1, 1},
      {-1, 10000000},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {confirm_site_calls_play, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
    {confirm_site_calls_issue,
     10,
     {{-2, 0},
      {-1, 1},
      {-1, 1},
      {confirm_site_unit, 0},
      {-1, 0},
      {-2, 0},
      {-1, 1},
      {-1, 1},
      {-1, 0},
      {-1, 1}},
     {-1, 0}},
    {confirm_site_calls_play, 4, {{-1, 1}, {-1, 7}, {-1, 0}, {-1, 127}}, {-1, 0}},
};
// End of reference cases rqwqvnzvyx.

/// Verifies the order and arguments of the desktop, builder and sound calls.
struct SiteReplay {
    const ConfirmSiteCase& sample;
    std::span<const ConfirmSiteCall> calls;
    KingdomsUnit builder{};
    KingdomsUnitDef types[2]{};
    KingdomsGame game{};

    static SiteReplay& from(void* context) { return *static_cast<SiteReplay*>(context); }

    const ConfirmSiteCall& take(ConfirmSiteCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty()) {
            static constexpr ConfirmSiteCall missing{};
            return missing;
        }
        const auto& call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    DesktopHooks cursor() {
        DesktopHooks hooks{};
        hooks.context = this;
        hooks.gui_lock = [](void* ctx) {
            return static_cast<oa_ref32>(from(ctx).take(confirm_site_calls_lock).result.offset);
        };
        hooks.enter = [](void* ctx, oa_ref32 lock) {
            OA_CHECK(lock == from(ctx).take(confirm_site_calls_enter).arguments[0].offset);
        };
        hooks.leave = [](void* ctx, oa_ref32 lock) {
            OA_CHECK(lock == from(ctx).take(confirm_site_calls_leave).arguments[0].offset);
        };
        hooks.show_cursor = [](void* ctx, oa_ref32 value) {
            OA_CHECK(value == from(ctx).take(confirm_site_calls_show).arguments[0].offset);
        };
        return hooks;
    }

    sim::orders::VtolBuildHooks orders() {
        sim::orders::VtolBuildHooks hooks{};
        hooks.context = this;
        hooks.seat_units = [](void* ctx, const KingdomsPlayer& player) {
            auto& f = from(ctx);
            OA_CHECK(&player == &f.game.players[0]);
            return sim::map::UnitWindow{&f.builder, &f.builder};
        };
        hooks.unit_definition = [](void* ctx, const KingdomsUnit& unit) -> const KingdomsUnitDef* {
            auto& f = from(ctx);
            OA_CHECK(&unit == &f.builder);
            return &f.types[0];
        };
        hooks.find_named_index = [](void* ctx, const char* name) -> uint8_t {
            const auto& row = from(ctx).sample;
            OA_CHECK(std::strcmp(name, reinterpret_cast<const char*>(row.scripts_name)) == 0);
            return 1;
        };
        hooks.issue_mobile = [](void* ctx, const sim::orders::IssueCall& issue) {
            auto& f = from(ctx);
            const auto& call = f.take(confirm_site_calls_issue);
            const auto& args = call.arguments;
            OA_CHECK(call.argument_count == 10);
            OA_CHECK(issue.index == 1 && issue.select_wide == args[1].offset);
            OA_CHECK(issue.select_bit == args[2].offset);
            OA_CHECK(args[3].buffer == confirm_site_unit && issue.unit == &f.builder);
            OA_CHECK(issue.zero == args[4].offset);
            OA_CHECK(args[5].buffer == -2 && issue.position != nullptr);
            if (issue.position)
                OA_CHECK(
                    issue.position->x == 0 && issue.position->y == 0 && issue.position->z == 0
                );
            OA_CHECK(issue.order_def == args[6].offset && issue.priority == args[7].offset);
            OA_CHECK(issue.argument == args[8].offset && issue.one == args[9].offset);
            return static_cast<uint8_t>(call.result.offset);
        };
        hooks.play_build_sound =
            [](void* ctx, const char* name, int32_t group, int32_t repeat, int32_t volume) {
                auto& f = from(ctx);
                const auto& call = f.take(confirm_site_calls_play);
                const auto index = call.arguments[0].offset;
                OA_CHECK(call.argument_count == 4 && index >= 0 && index < f.game.sound_count);
                if (index >= 0 && index < f.game.sound_count)
                    OA_CHECK(std::strcmp(name, f.game.sound_key[index]) == 0);
                OA_CHECK(group == call.arguments[1].offset);
                OA_CHECK(repeat == call.arguments[2].offset);
                OA_CHECK(volume == call.arguments[3].offset);
            };
        return hooks;
    }
};

void check_build_press() {
    for (const auto& row : confirm_site_cases) {
        SiteReplay f{row, std::span(confirm_site_calls).subspan(row.first_call, row.call_count)};
        f.game.order_mode = row.game_mode;
        f.game.command_flags = row.game_flags;
        f.game.order_def = row.game_product;
        f.game.sound_count = row.game_sounds;
        std::memcpy(f.game.sound_key[0], row.game_refused, sizeof row.game_refused);
        std::memcpy(f.game.sound_key[1], row.game_accepted, sizeof row.game_accepted);
        f.builder.flags = row.unit_flags;
        f.types[0].trait_flags = row.defs_builder;
        f.types[1].footprint_x = row.defs_width;
        f.types[1].footprint_z = row.defs_depth;
        Desktop desktop{f.game, {&f.builder, 1}, {}, f.types, f.cursor()};
        std::array<oa_ref32, 22> cursors{};
        cursors[19] = row.game_cursor;
        sim::orders::OrderQueueEnv queue{};
        const sim::orders::OrderGesture gesture{.flags = row.mouse_keys};
        auto expected = std::make_unique<KingdomsGame>(f.game);
        const auto saved = f.builder;
        const bool consumed = sim_confirm_build(
            desktop, gesture, row.controls_enabled != 0, cursors, queue, f.orders()
        );
        OA_CHECK(static_cast<int32_t>(consumed) == row.result);
        OA_CHECK(f.calls.empty());
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = confirm_site_changes[row.first_change + i];
            OA_CHECK(change.buffer == confirm_site_game);
            expect_change(*expected, change);
        }
        OA_CHECK(std::memcmp(expected.get(), &f.game, sizeof f.game) == 0);
        OA_CHECK(std::memcmp(&saved, &f.builder, sizeof saved) == 0);
    }
}

void check_desktop() {
    for (const auto& row : hover_pick_cases) {
        PointerFixture fixture(row);
        fixture.units[0].flags = row.units_zero;
        fixture.units[2].flags = row.units_other;
        const auto* actual = hovered_unit(fixture.desktop);
        const auto* expected = row.result.buffer == hover_pick_units
                                   ? &fixture.units[static_cast<size_t>(row.result.offset) / 312]
                                   : nullptr;
        OA_CHECK(actual == expected);
    }
    for (const auto& row : order_reset_cases) {
        auto game = std::make_unique<KingdomsGame>();
        game->order_mode = row.game_mode;
        game->command_flags = row.game_flags;
        auto expected = std::make_unique<KingdomsGame>(*game);
        Desktop desktop{*game};
        desktop.order_object = row.game_model;
        std::vector<oa_ref32> released;
        desktop.hooks.context = &released;
        desktop.hooks.release_order = [](void* p, oa_ref32 id) {
            static_cast<std::vector<oa_ref32>*>(p)->push_back(id);
        };
        reset_order(desktop);
        OA_CHECK(released.size() == row.call_count);
        for (size_t i = 0; i < row.call_count && i < released.size(); ++i)
            OA_CHECK(released[i] == order_reset_calls[row.first_call + i].arguments[0].offset);
        auto model = row.game_model;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            auto change = order_reset_changes[row.first_change + i];
            constexpr size_t model_start = offsetof(KingdomsGame, command_flags) - sizeof(oa_ref32);
            if (change.offset >= model_start && change.offset < model_start + sizeof(oa_ref32)) {
                change.offset -= model_start;
                expect_change(model, change);
            } else
                expect_change(*expected, change);
        }
        OA_CHECK(desktop.order_object == model);
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
    }
    for (const auto& row : root_reset_cases) {
        auto calls = std::span(root_reset_calls).subspan(row.first_call, row.call_count);
        PanelFixture panel(calls);
        ui_hud_query_desktop_root(panel.hooks);
        panel.check(calls);
    }
    for (const auto& row : click_unit_cases) {
        PointerFixture f(row);
        f.game.local_seat = row.game_seat;
        f.game.hot_index = static_cast<int32_t>(row.game_count);
        f.visible[0] = row.ids_id;
        f.mouse.flags = row.mouse_keys;
        auto& unit = f.units[1];
        unit.seat_byte = row.units_seat;
        unit.build_remaining = std::bit_cast<float>(row.units_build);
        unit.occupy_follow = row.units_hold;
        if (row.units_carrier.buffer == click_unit_units)
            unit.carrier =
                PointerFixture::pool_base + static_cast<uint32_t>(row.units_carrier.offset);
        f.units[2].flags = row.units_other;
        unit.def = 1;
        f.definitions[1].sound_class = 17;
        auto expected = f.units;
        const auto before = f.game;
        sim::orders::OrderSoundHooks sound;
        sound.context = &f;
        sound.play_named_sound =
            [](void* p, int32_t id, const char* cue, int32_t mode, int32_t volume) {
                auto& fixture = *static_cast<PointerFixture*>(p);
                fixture.click_calls.push_back(click_unit_calls_sound);
                fixture.cue = cue;
                OA_CHECK(id == 17 && mode == 7 && volume == 127);
                constexpr uint32_t selected = 0x10;
                OA_CHECK((fixture.units[1].flags & selected) != 0);
            };
        select_hovered_unit(f.desktop, f.mouse, -1, 1, sound);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = click_unit_changes[row.first_change + i];
            OA_CHECK(change.buffer == click_unit_units);
            expect_change(expected, change);
        }
        OA_CHECK(std::memcmp(&before, &f.game, sizeof(before)) == 0);
        OA_CHECK(std::memcmp(&expected, &f.units, sizeof(expected)) == 0);
        OA_CHECK(row.call_count == f.click_calls.size());
        for (uint32_t i = 0; i < row.call_count && i < f.click_calls.size(); ++i) {
            const auto& call = click_unit_calls[row.first_call + i];
            OA_CHECK(f.click_calls[i] == call.called);
            if (call.called == click_unit_calls_sound) {
                OA_CHECK(
                    call.arguments[0].buffer == click_unit_units && call.arguments[0].offset == 312
                );
                OA_CHECK(call.arguments[1].offset == 15 && f.cue == "select");
            }
        }
    }
    for (const auto& row : right_press_cases) {
        PointerFixture f(row);
        f.game.players[0].units_begin =
            PointerFixture::pool_base + static_cast<uint32_t>(row.game_begin.offset);
        f.game.players[0].units_end =
            PointerFixture::pool_base + static_cast<uint32_t>(row.game_end.offset);
        f.game.order_mode = row.game_mode;
        f.game.command_flags = row.game_flags;
        f.mouse.flags = row.mouse_keys;
        std::array<oa_ref32, 22> cursors{};
        cursors[19] = row.game_cursor;
        const auto calls = std::span(right_press_calls).subspan(row.first_call, row.call_count);
        PanelFixture panel(calls);
        panel.hooks.record_at = f.desktop.hooks.record_at;
        f.desktop.hooks = panel.hooks;
        auto expected_game = f.game;
        auto expected_units = f.units;
        const bool handled =
            handle_right_press(f.desktop, f.mouse, row.controls_enabled != 0, cursors);
        OA_CHECK(static_cast<int32_t>(handled) == row.result);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = right_press_changes[row.first_change + i];
            if (change.buffer == right_press_game)
                expect_change(expected_game, change);
            else {
                OA_CHECK(change.buffer == right_press_units);
                expect_change(expected_units, change);
            }
        }
        OA_CHECK(std::memcmp(&expected_game, &f.game, sizeof(f.game)) == 0);
        OA_CHECK(std::memcmp(&expected_units, &f.units, sizeof(f.units)) == 0);
        panel.check(calls);
    }
}

// Reference cases, generated: set ptxnxznvzy, 6 cases. Do not edit by hand.
enum ReleaseShotPoolBuffer : int8_t {
    release_shot_pool_pool,
    release_shot_pool_objects,
    release_shot_pool_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseShotPoolRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseShotPoolCase {
    const char* name{};
    ReleaseShotPoolRef pool_first[4]{};
    ReleaseShotPoolRef pool_second[4]{};
    ReleaseShotPoolRef pool_last[4]{};
    int32_t count{};
    ReleaseShotPoolRef active{};
    bool count_written{};
    int32_t count_after{};
    /// Index into release_shot_pool_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseShotPoolCase release_shot_pool_cases[] = {
    {"no table",
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     5,
     {-1, 0},
     false,
     0,
     0,
     0},
    {"empty",
     {{-1, 1},
      {release_shot_pool_objects, 4},
      {release_shot_pool_objects, 8},
      {release_shot_pool_objects, 12}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     0,
     {release_shot_pool_pool, 0},
     false,
     0,
     0,
     1},
    {"negative count",
     {{-1, 2},
      {release_shot_pool_objects, 4},
      {release_shot_pool_objects, 8},
      {release_shot_pool_objects, 12}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     -1,
     {release_shot_pool_pool, 0},
     true,
     0,
     1,
     1},
    {"one active",
     {{-1, 2},
      {release_shot_pool_objects, 4},
      {release_shot_pool_objects, 8},
      {release_shot_pool_objects, 12}},
     {{-1, 1},
      {release_shot_pool_objects, 16},
      {release_shot_pool_objects, 20},
      {release_shot_pool_objects, 24}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     1,
     {release_shot_pool_pool, 0},
     true,
     0,
     2,
     6},
    {"sparse",
     {{-1, 0}, {-1, 0}, {release_shot_pool_objects, 4}, {-1, 0}},
     {{-1, 1}, {release_shot_pool_objects, 12}, {-1, 0}, {release_shot_pool_objects, 24}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}},
     2,
     {release_shot_pool_pool, 0},
     true,
     0,
     8,
     6},
    {"full",
     {{-1, 1}, {release_shot_pool_objects, 4}, {-1, 0}, {-1, 0}},
     {{-1, 0}, {-1, 0}, {-1, 0}, {release_shot_pool_objects, 8}},
     {{-1, 2},
      {release_shot_pool_objects, 12},
      {release_shot_pool_objects, 16},
      {release_shot_pool_objects, 20}},
     300,
     {release_shot_pool_pool, 0},
     true,
     0,
     14,
     10},
};

enum ReleaseShotPoolCalled : uint8_t {
    release_shot_pool_calls_object,
    release_shot_pool_calls_contents,
    release_shot_pool_calls_effect,
    release_shot_pool_calls_table
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseShotPoolCall {
    ReleaseShotPoolCalled called{};
    uint8_t argument_count{};
    ReleaseShotPoolRef arguments[2]{};
    ReleaseShotPoolRef result{};
};

inline constexpr ReleaseShotPoolCall release_shot_pool_calls[] = {
    {release_shot_pool_calls_table, 1, {{release_shot_pool_pool, 0}}, {-1, 0}},
    {release_shot_pool_calls_table, 1, {{release_shot_pool_pool, 0}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 4}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 8}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_contents, 1, {{-1, 2}}, {-1, 0}},
    {release_shot_pool_calls_effect, 1, {{-1, 2}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 12}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_table, 1, {{release_shot_pool_pool, 0}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 4}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 12}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_contents, 1, {{-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_effect, 1, {{-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 24}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_table, 1, {{release_shot_pool_pool, 0}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 4}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_contents, 1, {{-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_effect, 1, {{-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 8}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 12}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 16}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_contents, 1, {{-1, 2}}, {-1, 0}},
    {release_shot_pool_calls_effect, 1, {{-1, 2}}, {-1, 0}},
    {release_shot_pool_calls_object, 2, {{release_shot_pool_objects, 20}, {-1, 1}}, {-1, 0}},
    {release_shot_pool_calls_table, 1, {{release_shot_pool_pool, 0}}, {-1, 0}},
};
// End of reference cases ptxnxznvzy.

/// Checks the order of the three objects relative to the effect and the pool.
void check_cleanup() {
    using oa::kingdoms::oa_ref32;
    using oa::kingdoms::KingdomsEffect;
    using oa::kingdoms::KingdomsShot;
    using oa::kingdoms::KingdomsShotPool;

    struct Cleanup {
        std::unique_ptr<KingdomsShotPool> pool{};
        std::unique_ptr<KingdomsEffect> effects[3]{};
        std::vector<ReleaseShotPoolCall> calls{};
        uint32_t pending_effect{};

        /// Checks that destruction released the effect before the next object.
        void observe_release() {
            if (pending_effect && !effects[pending_effect]) {
                calls.push_back({release_shot_pool_calls_effect, 1, {{-1, pending_effect}}, {}});
                pending_effect = 0;
            }
        }
    };

    for (const auto& row : release_shot_pool_cases) {
        Cleanup state;
        auto count = row.count;
        if (row.active.buffer == release_shot_pool_pool) {
            state.pool = std::make_unique<KingdomsShotPool>();
            const auto fill = [](KingdomsShot& shot, const ReleaseShotPoolRef* refs) {
                shot.effect = static_cast<oa_ref32>(refs[0].offset);
                shot.object_a = static_cast<oa_ref32>(refs[1].offset);
                shot.object_b = static_cast<oa_ref32>(refs[2].offset);
                shot.object_c = static_cast<oa_ref32>(refs[3].offset);
            };
            fill(state.pool->shots[0], row.pool_first);
            fill(state.pool->shots[1], row.pool_second);
            fill(state.pool->shots[299], row.pool_last);
        }
        state.effects[1] = std::make_unique<KingdomsEffect>();
        state.effects[2] = std::make_unique<KingdomsEffect>();
        ShotCleanupHooks hooks;
        hooks.context = &state;
        hooks.delete_object = [](void* context, oa_ref32 object, uint32_t flags) {
            auto& data = *static_cast<Cleanup*>(context);
            OA_CHECK(data.pool != nullptr);
            data.observe_release();
            data.calls.push_back(
                {release_shot_pool_calls_object,
                 2,
                 {{release_shot_pool_objects, object}, {-1, flags}},
                 {}}
            );
        };
        hooks.destroy_effect = [](void* context, KingdomsEffect& effect) {
            auto& data = *static_cast<Cleanup*>(context);
            OA_CHECK(data.pool != nullptr);
            data.observe_release();
            for (uint32_t slot = 1; slot <= 2; ++slot) {
                if (data.effects[slot].get() == &effect) {
                    data.calls.push_back({release_shot_pool_calls_contents, 1, {{-1, slot}}, {}});
                    data.pending_effect = slot;
                    return;
                }
            }
            OA_CHECK(false);
        };
        release_shot_pool(state.pool, count, state.effects, hooks);
        state.observe_release();
        if (row.active.buffer == release_shot_pool_pool && !state.pool)
            state.calls.push_back({release_shot_pool_calls_table, 1, {row.active}, {}});
        OA_CHECK(!state.pool);
        OA_CHECK(count == (row.count_written ? row.count_after : row.count));
        OA_CHECK(state.calls.size() == row.call_count);
        for (uint32_t i = 0; i < row.call_count && i < state.calls.size(); ++i) {
            const auto& actual = state.calls[i];
            const auto& wanted = release_shot_pool_calls[row.first_call + i];
            OA_CHECK(actual.called == wanted.called);
            OA_CHECK(actual.argument_count == wanted.argument_count);
            for (uint32_t arg = 0; arg < wanted.argument_count; ++arg) {
                OA_CHECK(actual.arguments[arg].buffer == wanted.arguments[arg].buffer);
                OA_CHECK(actual.arguments[arg].offset == wanted.arguments[arg].offset);
            }
        }
    }
}

// Reference cases, generated: set rwqhhyyhzw, 7 cases. Do not edit by hand.
enum CancelHudDragBuffer : int8_t { cancel_hud_drag_command, cancel_hud_drag_state };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CancelHudDragRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CancelHudDragCase {
    uint32_t command_flags{};
    uint32_t state_held{};
    CancelHudDragRef match{};
    /// Index into cancel_hud_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into cancel_hud_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CancelHudDragCase cancel_hud_drag_cases[] = {
    {4294967295u, 1u, {-1, 0}, 0, 0, 0, 0},
    {4294967295u, 1u, {cancel_hud_drag_command, 176}, 0, 2, 0, 1},
    {8u, 0u, {cancel_hud_drag_command, 176}, 2, 1, 1, 0},
    {32u, 0u, {cancel_hud_drag_command, 176}, 3, 1, 1, 0},
    {0u, 2u, {cancel_hud_drag_command, 176}, 4, 1, 1, 1},
    {32u, 16777216u, {cancel_hud_drag_command, 176}, 5, 2, 2, 1},
    {4294967255u, 0u, {cancel_hud_drag_command, 176}, 7, 0, 3, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CancelHudDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CancelHudDragChange cancel_hud_drag_changes[] = {
    {cancel_hud_drag_command, 95971, 0xd7},
    {cancel_hud_drag_state, 0, 0x00},
    {cancel_hud_drag_command, 95971, 0x00},
    {cancel_hud_drag_command, 95971, 0x00},
    {cancel_hud_drag_state, 0, 0x00},
    {cancel_hud_drag_command, 95971, 0x00},
    {cancel_hud_drag_state, 3, 0x00},
};

enum CancelHudDragCalled : uint8_t { cancel_hud_drag_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CancelHudDragCall {
    CancelHudDragCalled called{};
    uint8_t argument_count{};
    CancelHudDragRef arguments[1]{};
    CancelHudDragRef result{};
};

inline constexpr CancelHudDragCall cancel_hud_drag_calls[] = {
    {cancel_hud_drag_calls_release, 0, {}, {-1, 0}},
    {cancel_hud_drag_calls_release, 0, {}, {-1, 0}},
    {cancel_hud_drag_calls_release, 0, {}, {-1, 0}},
};

// End of reference cases rwqhhyyhzw.
// Reference cases, generated: set prxrnynxrs, 13 cases. Do not edit by hand.
enum HudDragActiveBuffer : int8_t { hud_drag_active_game };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HudDragActiveRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HudDragActiveCase {
    uint32_t game_flags{};
    uint32_t game_click{};
    int32_t game_x0{};
    int32_t game_y0{};
    int32_t game_x1{};
    int32_t game_y1{};
    HudDragActiveRef match{};
    uint32_t result{};
    /// Index into hud_drag_active_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr HudDragActiveCase hud_drag_active_cases[] = {
    {4294967287u, 0u, 65535, 128, 5898240, 5898240, {hud_drag_active_game, 0}, 0u, 0, 0},
    {8u, 0u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 0u, 0, 1},
    {8u, 0u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 1u, 1, 1},
    {8u, 1u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 0u, 2, 1},
    {8u, 5u, 2031615, -1965952, -65536, 65536, {hud_drag_active_game, 0}, 0u, 3, 1},
    {8u, 5u, 2097151, -1965952, -65536, 65536, {hud_drag_active_game, 0}, 1u, 4, 1},
    {8u, 5u, 2031615, -2031488, -65536, 65536, {hud_drag_active_game, 0}, 1u, 5, 1},
    {8u, 5u, -2031617, 128, 0, 0, {hud_drag_active_game, 0}, 1u, 6, 1},
    {8u, 5u, 65535, 2097280, 0, 0, {hud_drag_active_game, 0}, 1u, 7, 1},
    {8u, 0u, -2147418113, 128, 2147418112, 0, {hud_drag_active_game, 0}, 1u, 8, 1},
    {8u, 4294967295u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 0u, 9, 1},
    {8u, 4294967295u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 1u, 10, 1},
    {8u, 2147483647u, 65535, 128, 0, 0, {hud_drag_active_game, 0}, 1u, 11, 1},
};

enum HudDragActiveCalled : uint8_t { hud_drag_active_calls_ticks };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HudDragActiveCall {
    HudDragActiveCalled called{};
    uint8_t argument_count{};
    HudDragActiveRef arguments[1]{};
    HudDragActiveRef result{};
};

inline constexpr HudDragActiveCall hud_drag_active_calls[] = {
    {hud_drag_active_calls_ticks, 0, {}, {-1, 24}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 25}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 25}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 1}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 1}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 1}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 1}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 1}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 2}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 23}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 24}},
    {hud_drag_active_calls_ticks, 0, {}, {-1, 0}},
};

// End of reference cases prxrnynxrs.
// Reference cases, generated: set sthqmymnmk, 15 cases. Do not edit by hand.
enum HudLoadProgressBuffer : int8_t { hud_load_progress_load };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HudLoadProgressRef {
    int8_t buffer{};
    int64_t offset{};
};

struct HudLoadProgressCase {
    uint8_t load_percent[9]{};
    HudLoadProgressRef match{};
    int32_t result{};
};

inline constexpr HudLoadProgressCase hud_load_progress_cases[] = {
    {{0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 0},
    {{100u, 100u, 100u, 100u, 100u, 100u, 100u, 100u, 100u}, {-1, 939432496}, 100},
    {{255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u, 255u}, {-1, 939432496}, 255},
    {{9u, 10u, 15u, 14u, 7u, 4u, 12u, 30u, 5u}, {-1, 939432496}, 11},
    {{0u, 0u, 0u, 0u, 3u, 2u, 0u, 0u, 0u}, {-1, 939432496}, 0},
    {{0u, 0u, 0u, 0u, 4u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 1},
    {{100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 8},
    {{0u, 100u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 8},
    {{0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 8},
    {{0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 8},
    {{0u, 0u, 0u, 0u, 100u, 0u, 0u, 0u, 0u}, {-1, 939432496}, 25},
    {{0u, 0u, 0u, 0u, 0u, 100u, 0u, 0u, 0u}, {-1, 939432496}, 8},
    {{0u, 0u, 0u, 0u, 0u, 0u, 100u, 0u, 0u}, {-1, 939432496}, 16},
    {{0u, 0u, 0u, 0u, 0u, 0u, 0u, 100u, 0u}, {-1, 939432496}, 8},
    {{0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 100u}, {-1, 939432496}, 8},
};

// End of reference cases sthqmymnmk.
// Reference cases, generated: set krysmmjgvv, 2 cases. Do not edit by hand.
enum ResetHudSizeBuffer : int8_t { reset_hud_size_size };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetHudSizeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ResetHudSizeCase {
    uint32_t size_width{};
    uint32_t size_height{};
    ResetHudSizeRef match{};
    /// Index into reset_hud_size_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ResetHudSizeCase reset_hud_size_cases[] = {
    {0u, 0u, {-1, 939422152}, 0, 4},
    {4294967295u, 4294967295u, {-1, 939422152}, 4, 8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetHudSizeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ResetHudSizeChange reset_hud_size_changes[] = {
    {reset_hud_size_size, 0, 0x80},
    {reset_hud_size_size, 1, 0x02},
    {reset_hud_size_size, 4, 0xe0},
    {reset_hud_size_size, 5, 0x01},
    {reset_hud_size_size, 0, 0x80},
    {reset_hud_size_size, 1, 0x02},
    {reset_hud_size_size, 2, 0x00},
    {reset_hud_size_size, 3, 0x00},
    {reset_hud_size_size, 4, 0xe0},
    {reset_hud_size_size, 5, 0x01},
    {reset_hud_size_size, 6, 0x00},
    {reset_hud_size_size, 7, 0x00},
};

// End of reference cases krysmmjgvv.
// Reference cases, generated: set vyntmhzmsh, 4 cases. Do not edit by hand.
enum SelectHudCursorBuffer : int8_t { select_hud_cursor_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectHudCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectHudCursorCase {
    uint32_t index{};
    uint32_t slots_first{};
    uint32_t slots_cancel{};
    uint32_t slots_last{};
    SelectHudCursorRef match{};
    /// Index into select_hud_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectHudCursorCase select_hud_cursor_cases[] = {
    {0u, 98u, 931u, 7456u, {-1, 939432640}, 0, 5},
    {19u, 98u, 931u, 7456u, {-1, 939432640}, 5, 5},
    {21u, 98u, 931u, 7456u, {-1, 939432640}, 10, 5},
    {1u, 98u, 931u, 7456u, {-1, 939432640}, 15, 5},
};

enum SelectHudCursorCalled : uint8_t {
    select_hud_cursor_calls_lock,
    select_hud_cursor_calls_enter,
    select_hud_cursor_calls_show,
    select_hud_cursor_calls_leave
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectHudCursorCall {
    SelectHudCursorCalled called{};
    uint8_t argument_count{};
    SelectHudCursorRef arguments[1]{};
    SelectHudCursorRef result{};
};

inline constexpr SelectHudCursorCall select_hud_cursor_calls[] = {
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_enter, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_show, 1, {{-1, 98}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_leave, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_enter, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_show, 1, {{-1, 931}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_leave, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_enter, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_show, 1, {{-1, 7456}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_leave, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_enter, 1, {{-1, 785}}, {-1, 0}},
    {select_hud_cursor_calls_show, 1, {{-1, 0}}, {-1, 0}},
    {select_hud_cursor_calls_lock, 0, {}, {-1, 785}},
    {select_hud_cursor_calls_leave, 1, {{-1, 785}}, {-1, 0}},
};

// End of reference cases vyntmhzmsh.
// Reference cases, generated: set nnjhrwnjgy, 5 cases. Do not edit by hand.
enum SetHudBoundsBuffer : int8_t {
    set_hud_bounds_bounds,
    set_hud_bounds_settings,
    set_hud_bounds_display
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetHudBoundsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetHudBoundsCase {
    uint32_t bounds_left{};
    uint32_t bounds_top{};
    uint32_t bounds_right{};
    uint32_t bounds_bottom{};
    uint32_t bounds_width{};
    uint32_t bounds_height{};
    SetHudBoundsRef settings_display{};
    uint32_t display_width{};
    uint32_t display_height{};
    SetHudBoundsRef match{};
    SetHudBoundsRef configuration{};
    /// Index into set_hud_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetHudBoundsCase set_hud_bounds_cases[] = {
    {3u,
     5u,
     123u,
     456u,
     7u,
     8u,
     {set_hud_bounds_display, 0},
     640u,
     480u,
     {-1, 939422140},
     {set_hud_bounds_settings, 0},
     0,
     9},
    {3u,
     5u,
     123u,
     456u,
     7u,
     8u,
     {set_hud_bounds_display, 0},
     1920u,
     1080u,
     {-1, 939422140},
     {set_hud_bounds_settings, 0},
     9,
     9},
    {3u,
     5u,
     123u,
     456u,
     7u,
     8u,
     {set_hud_bounds_display, 0},
     128u,
     48u,
     {-1, 939422140},
     {set_hud_bounds_settings, 0},
     18,
     12},
    {3u,
     5u,
     123u,
     456u,
     7u,
     8u,
     {set_hud_bounds_display, 0},
     0u,
     0u,
     {-1, 939422140},
     {set_hud_bounds_settings, 0},
     30,
     18},
    {3u,
     5u,
     123u,
     456u,
     7u,
     8u,
     {set_hud_bounds_display, 0},
     2147483648u,
     2147483648u,
     {-1, 939422140},
     {set_hud_bounds_settings, 0},
     48,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetHudBoundsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetHudBoundsChange set_hud_bounds_changes[] = {
    {set_hud_bounds_bounds, 0, 0x00},  {set_hud_bounds_bounds, 4, 0x00},
    {set_hud_bounds_bounds, 8, 0xff},  {set_hud_bounds_bounds, 9, 0x01},
    {set_hud_bounds_bounds, 12, 0xaf}, {set_hud_bounds_bounds, 16, 0x00},
    {set_hud_bounds_bounds, 17, 0x02}, {set_hud_bounds_bounds, 20, 0xb0},
    {set_hud_bounds_bounds, 21, 0x01}, {set_hud_bounds_bounds, 0, 0x00},
    {set_hud_bounds_bounds, 4, 0x00},  {set_hud_bounds_bounds, 8, 0xff},
    {set_hud_bounds_bounds, 9, 0x06},  {set_hud_bounds_bounds, 12, 0x07},
    {set_hud_bounds_bounds, 13, 0x04}, {set_hud_bounds_bounds, 16, 0x00},
    {set_hud_bounds_bounds, 17, 0x07}, {set_hud_bounds_bounds, 21, 0x04},
    {set_hud_bounds_bounds, 0, 0x00},  {set_hud_bounds_bounds, 4, 0x00},
    {set_hud_bounds_bounds, 8, 0xff},  {set_hud_bounds_bounds, 9, 0xff},
    {set_hud_bounds_bounds, 10, 0xff}, {set_hud_bounds_bounds, 11, 0xff},
    {set_hud_bounds_bounds, 12, 0xff}, {set_hud_bounds_bounds, 13, 0xff},
    {set_hud_bounds_bounds, 14, 0xff}, {set_hud_bounds_bounds, 15, 0xff},
    {set_hud_bounds_bounds, 16, 0x00}, {set_hud_bounds_bounds, 20, 0x00},
    {set_hud_bounds_bounds, 0, 0x00},  {set_hud_bounds_bounds, 4, 0x00},
    {set_hud_bounds_bounds, 8, 0x7f},  {set_hud_bounds_bounds, 9, 0xff},
    {set_hud_bounds_bounds, 10, 0xff}, {set_hud_bounds_bounds, 11, 0xff},
    {set_hud_bounds_bounds, 12, 0xcf}, {set_hud_bounds_bounds, 13, 0xff},
    {set_hud_bounds_bounds, 14, 0xff}, {set_hud_bounds_bounds, 15, 0xff},
    {set_hud_bounds_bounds, 16, 0x80}, {set_hud_bounds_bounds, 17, 0xff},
    {set_hud_bounds_bounds, 18, 0xff}, {set_hud_bounds_bounds, 19, 0xff},
    {set_hud_bounds_bounds, 20, 0xd0}, {set_hud_bounds_bounds, 21, 0xff},
    {set_hud_bounds_bounds, 22, 0xff}, {set_hud_bounds_bounds, 23, 0xff},
    {set_hud_bounds_bounds, 0, 0x00},  {set_hud_bounds_bounds, 4, 0x00},
    {set_hud_bounds_bounds, 8, 0x7f},  {set_hud_bounds_bounds, 9, 0xff},
    {set_hud_bounds_bounds, 10, 0xff}, {set_hud_bounds_bounds, 11, 0x7f},
    {set_hud_bounds_bounds, 12, 0xcf}, {set_hud_bounds_bounds, 13, 0xff},
    {set_hud_bounds_bounds, 14, 0xff}, {set_hud_bounds_bounds, 15, 0x7f},
    {set_hud_bounds_bounds, 16, 0x80}, {set_hud_bounds_bounds, 17, 0xff},
    {set_hud_bounds_bounds, 18, 0xff}, {set_hud_bounds_bounds, 19, 0x7f},
    {set_hud_bounds_bounds, 20, 0xd0}, {set_hud_bounds_bounds, 21, 0xff},
    {set_hud_bounds_bounds, 22, 0xff}, {set_hud_bounds_bounds, 23, 0x7f},
};

// End of reference cases nnjhrwnjgy.
/// Checks every pixel dimension, including unchanged bytes of partial writes.
template <std::size_t N, class Case, class Change>
void check_view_words(
    const Case& item,
    const Change* changes,
    int8_t buffer,
    std::array<uint32_t, N> before,
    std::array<uint32_t, N> after
) {
    auto expected = std::bit_cast<std::array<uint8_t, N * 4>>(before);
    for (const auto& change : std::span(changes + item.first_change, item.change_count)) {
        OA_CHECK(change.buffer == buffer);
        expected[change.offset] = change.value;
    }
    OA_CHECK((after == std::bit_cast<std::array<uint32_t, N>>(expected)));
}

// clang-format off
// Reference cases, generated: set vthkthtkvg, 10 cases. Do not edit by hand.
enum FieldDragBuffer : int8_t { field_drag_game, field_drag_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FieldDragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FieldDragCase {
    const char* name{};
    FieldDragRef game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    FieldDragRef match{};
    /// Index into field_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into field_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FieldDragCase field_drag_cases[] = {
    {"left", {field_drag_panel, 0}, 1u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 534u, {field_drag_game, 0}, 0, 19, 0, 5},
    {"right", {field_drag_panel, 0}, 2u, 516u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 518u, {field_drag_game, 0}, 19, 18, 5, 5},
    {"both", {field_drag_panel, 0}, 3u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 6u, {field_drag_game, 0}, 37, 0, 10, 3},
    {"ignored", {field_drag_panel, 0}, 0u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 6u, {field_drag_game, 0}, 37, 0, 13, 3},
    {"motion", {field_drag_panel, 0}, 1u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_drag_game, 0}, 37, 8, 16, 3},
    {"right motion", {field_drag_panel, 0}, 2u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 30u, {field_drag_game, 0}, 45, 8, 19, 3},
    {"lost", {field_drag_panel, 0}, 0u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_drag_game, 0}, 53, 1, 22, 3},
    {"lost right", {field_drag_panel, 0}, 1u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 30u, {field_drag_game, 0}, 54, 1, 25, 3},
    {"both held", {field_drag_panel, 0}, 3u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_drag_game, 0}, 55, 1, 28, 4},
    {"consumed", {field_drag_panel, 0}, 1u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 518u, {field_drag_game, 0}, 56, 1, 32, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FieldDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FieldDragChange field_drag_changes[] = {
    {field_drag_game, 95740, 0x00},
    {field_drag_game, 95742, 0x96},
    {field_drag_game, 95744, 0x00},
    {field_drag_game, 95746, 0x41},
    {field_drag_game, 95748, 0x00},
    {field_drag_game, 95749, 0x00},
    {field_drag_game, 95750, 0x36},
    {field_drag_game, 95751, 0x01},
    {field_drag_game, 95752, 0x00},
    {field_drag_game, 95754, 0x96},
    {field_drag_game, 95756, 0x00},
    {field_drag_game, 95757, 0x00},
    {field_drag_game, 95758, 0x41},
    {field_drag_game, 95760, 0x00},
    {field_drag_game, 95762, 0x36},
    {field_drag_game, 95763, 0x01},
    {field_drag_game, 95776, 0x6f},
    {field_drag_game, 95795, 0x0e},
    {field_drag_game, 95796, 0x00},
    {field_drag_game, 95740, 0x00},
    {field_drag_game, 95742, 0x96},
    {field_drag_game, 95744, 0x00},
    {field_drag_game, 95746, 0x41},
    {field_drag_game, 95748, 0x00},
    {field_drag_game, 95749, 0x00},
    {field_drag_game, 95750, 0x36},
    {field_drag_game, 95751, 0x01},
    {field_drag_game, 95752, 0x00},
    {field_drag_game, 95754, 0x96},
    {field_drag_game, 95756, 0x00},
    {field_drag_game, 95757, 0x00},
    {field_drag_game, 95758, 0x41},
    {field_drag_game, 95760, 0x00},
    {field_drag_game, 95762, 0x36},
    {field_drag_game, 95763, 0x01},
    {field_drag_game, 95776, 0x6f},
    {field_drag_game, 95795, 0x1e},
    {field_drag_game, 95752, 0x00},
    {field_drag_game, 95754, 0x96},
    {field_drag_game, 95756, 0x00},
    {field_drag_game, 95757, 0x00},
    {field_drag_game, 95758, 0x41},
    {field_drag_game, 95760, 0x00},
    {field_drag_game, 95762, 0x36},
    {field_drag_game, 95763, 0x01},
    {field_drag_game, 95752, 0x00},
    {field_drag_game, 95754, 0x96},
    {field_drag_game, 95756, 0x00},
    {field_drag_game, 95757, 0x00},
    {field_drag_game, 95758, 0x41},
    {field_drag_game, 95760, 0x00},
    {field_drag_game, 95762, 0x36},
    {field_drag_game, 95763, 0x01},
    {field_drag_game, 95795, 0x06},
    {field_drag_game, 95795, 0x16},
    {field_drag_game, 95795, 0x06},
    {field_drag_game, 95796, 0x00},
};
enum FieldDragCalled : uint8_t { field_drag_calls_refresh, field_drag_calls_pick, field_drag_calls_hover, field_drag_calls_left, field_drag_calls_right, field_drag_calls_clock, field_drag_calls_reset };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FieldDragCall {
    FieldDragCalled called{};
    uint8_t argument_count{};
    FieldDragRef arguments[1]{};
    FieldDragRef result{};
};
inline constexpr FieldDragCall field_drag_calls[] = {
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_left, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_clock, 0, {}, {-1, 111}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_right, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_clock, 0, {}, {-1, 111}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_reset, 0, {}, {-1, 0}},
    {field_drag_calls_refresh, 1, {{field_drag_panel, 0}}, {-1, 0}},
    {field_drag_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_drag_calls_left, 1, {{-2, 0}}, {-1, 1}},
};
// End of reference cases vthkthtkvg.
// clang-format on

// clang-format off
// Reference cases, generated: set gmjyyqmjxh, 7 cases. Do not edit by hand.
enum FieldReleaseBuffer : int8_t { field_release_game, field_release_panel };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FieldReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};
struct FieldReleaseCase {
    const char* name{};
    FieldReleaseRef game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    FieldReleaseRef match{};
    /// Index into field_release_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into field_release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr FieldReleaseCase field_release_cases[] = {
    {"click", {field_release_panel, 0}, 0u, 514u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_release_game, 0}, 0, 1, 0, 5},
    {"box", {field_release_panel, 0}, 4u, 514u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_release_game, 0}, 1, 1, 5, 5},
    {"stored", {field_release_panel, 0}, 0u, 517u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 30u, {field_release_game, 0}, 2, 1, 10, 5},
    {"move", {field_release_panel, 0}, 0u, 517u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 30u, {field_release_game, 0}, 3, 1, 15, 5},
    {"lost", {field_release_panel, 0}, 0u, 514u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 30u, {field_release_game, 0}, 4, 1, 20, 3},
    {"other", {field_release_panel, 0}, 1u, 517u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 14u, {field_release_game, 0}, 5, 8, 23, 3},
    {"idle", {field_release_panel, 0}, 0u, 514u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 6u, {field_release_game, 0}, 13, 0, 26, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FieldReleaseChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr FieldReleaseChange field_release_changes[] = {
    {field_release_game, 95795, 0x06},
    {field_release_game, 95795, 0x06},
    {field_release_game, 95795, 0x16},
    {field_release_game, 95795, 0x16},
    {field_release_game, 95795, 0x16},
    {field_release_game, 95752, 0x00},
    {field_release_game, 95754, 0x96},
    {field_release_game, 95756, 0x00},
    {field_release_game, 95757, 0x00},
    {field_release_game, 95758, 0x41},
    {field_release_game, 95760, 0x00},
    {field_release_game, 95762, 0x36},
    {field_release_game, 95763, 0x01},
};
enum FieldReleaseCalled : uint8_t { field_release_calls_refresh, field_release_calls_pick, field_release_calls_hover, field_release_calls_left, field_release_calls_right, field_release_calls_clock, field_release_calls_reset, field_release_calls_active, field_release_calls_click, field_release_calls_stored, field_release_calls_box, field_release_calls_move };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FieldReleaseCall {
    FieldReleaseCalled called{};
    uint8_t argument_count{};
    FieldReleaseRef arguments[1]{};
    FieldReleaseRef result{};
};
inline constexpr FieldReleaseCall field_release_calls[] = {
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_active, 0, {}, {-1, 0}},
    {field_release_calls_click, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_active, 0, {}, {-1, 1}},
    {field_release_calls_box, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_active, 0, {}, {-1, 0}},
    {field_release_calls_stored, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_active, 0, {}, {-1, 1}},
    {field_release_calls_move, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_refresh, 1, {{field_release_panel, 0}}, {-1, 0}},
    {field_release_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {field_release_calls_hover, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases gmjyyqmjxh.

// Reference cases, generated: set xgjzkkzxrz, 10 cases. Do not edit by hand.
enum RadarPressBuffer : int8_t { radar_press_game, radar_press_panel, radar_press_radar };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarPressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarPressCase {
    const char* name{};
    RadarPressRef game_desktop{};
    uint32_t game_keys{};
    uint32_t game_msg{};
    int32_t game_start[3]{};
    int32_t game_stop[3]{};
    int32_t game_point[3]{};
    uint32_t game_clock{};
    uint8_t game_mode{};
    uint32_t game_flags{};
    uint8_t radar_expanded{};
    RadarPressRef match{};
    /// Index into radar_press_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into radar_press_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RadarPressCase radar_press_cases[] = {
    {"left", {radar_press_panel, 0}, 1u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 0, 0, 0, 8},
    {"right", {radar_press_panel, 0}, 2u, 516u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 0, 0, 8, 8},
    {"pan", {radar_press_panel, 0}, 1u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 0, 0, 16, 4},
    {"cancel", {radar_press_panel, 0}, 2u, 516u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 0, 0, 20, 4},
    {"shift", {radar_press_panel, 0}, 5u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 517u, 0u, {radar_press_game, 0}, 0, 1, 24, 8},
    {"both", {radar_press_panel, 0}, 3u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 1, 0, 32, 3},
    {"release", {radar_press_panel, 0}, 0u, 514u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 1, 0, 35, 3},
    {"outside", {radar_press_panel, 0}, 1u, 513u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 0u, 0u, {radar_press_game, 0}, 1, 0, 38, 5},
    {"motion", {radar_press_panel, 0}, 1u, 512u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 5u, 0u, {radar_press_game, 0}, 1, 0, 43, 3},
    {"right_shift", {radar_press_panel, 0}, 6u, 516u, {42, 65, -7}, {95, 623, 54}, {9830400, 4259840, 20316160}, 90u, 1u, 517u, 0u, {radar_press_game, 0}, 1, 0, 46, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarPressChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarPressChange radar_press_changes[] = {
    {radar_press_game, 95796, 0x00},
};
enum RadarPressCalled : uint8_t { radar_press_calls_refresh, radar_press_calls_pick, radar_press_calls_hover, radar_press_calls_left, radar_press_calls_right, radar_press_calls_clock, radar_press_calls_reset, radar_press_calls_active, radar_press_calls_click, radar_press_calls_stored, radar_press_calls_box, radar_press_calls_move, radar_press_calls_map, radar_press_calls_hit };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RadarPressCall {
    RadarPressCalled called{};
    uint8_t argument_count{};
    RadarPressRef arguments[3]{};
    RadarPressRef result{};
};
inline constexpr RadarPressCall radar_press_calls[] = {
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_left, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_hit, 3, {{radar_press_radar, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_click, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_right, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_hit, 3, {{radar_press_radar, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_stored, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_left, 1, {{-2, 0}}, {-1, 1}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_right, 1, {{-2, 0}}, {-1, 1}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_left, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_hit, 3, {{radar_press_radar, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_click, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_hit, 3, {{radar_press_radar, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_refresh, 1, {{radar_press_panel, 0}}, {-1, 0}},
    {radar_press_calls_pick, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_hover, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_right, 1, {{-2, 0}}, {-1, 0}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_hit, 3, {{radar_press_radar, 0}, {-1, 0}, {-1, 0}}, {-1, 1}},
    {radar_press_calls_map, 0, {}, {radar_press_radar, 0}},
    {radar_press_calls_stored, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases xgjzkkzxrz.
// clang-format on

/// Compares all changed game bytes and capture state when the gesture issues an action.
template <class Case, class Changes>
void check_gesture(
    const Case& row,
    const Changes& changes,
    uint32_t sample,
    bool consumed,
    bool active,
    const FieldAction* action
) {
    auto game = std::make_unique<KingdomsGame>();
    game->mouse_keys = row.game_keys;
    game->mouse_msg = row.game_msg;
    game->drag_x0 = row.game_start[0];
    game->drag_z0 = row.game_start[1];
    game->drag_y0 = row.game_start[2];
    game->drag_x1 = row.game_stop[0];
    game->drag_z1 = row.game_stop[1];
    game->drag_y1 = row.game_stop[2];
    game->point_x = row.game_point[0];
    game->point_z = row.game_point[1];
    game->point_y = row.game_point[2];
    game->click_clock = row.game_clock;
    game->order_mode = row.game_mode;
    game->command_flags = row.game_flags;
    auto expected = std::make_unique<KingdomsGame>(*game);
    for (const auto& change : std::span(changes).subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == row.match.buffer);
        std::as_writable_bytes(std::span(expected.get(), 1))[change.offset] =
            std::byte{change.value};
    }
    Desktop desktop{*game};

    struct Seen {
        KingdomsGame& game;
        const FieldAction* expected{};
        uint32_t flags{};
        uint32_t calls{};
    } seen{*game, action, row.game_flags};

    desktop.hooks.context = &seen;
    desktop.hooks.field_action = [](void* owner, FieldAction actual) {
        auto& call = *static_cast<Seen*>(owner);
        OA_CHECK(call.expected && actual == *call.expected);
        OA_CHECK((call.game.command_flags & 8u) == (call.flags & 8u));
        ++call.calls;
    };
    render_dispatch_view_input(desktop, sample, consumed, active);
    OA_CHECK(seen.calls == (action ? 1u : 0u));
    OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
}

void check_field_drag() {
    for (const auto& row : field_drag_cases) {
        uint32_t sample = 0;
        bool consumed = false;
        for (const auto& call :
             std::span(field_drag_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == field_drag_calls_clock)
                sample = static_cast<uint32_t>(call.result.offset);
            if (call.called == field_drag_calls_left || call.called == field_drag_calls_right)
                consumed = call.result.offset != 0;
        }
        check_gesture(row, field_drag_changes, sample, consumed, false, nullptr);
    }
    for (const auto& row : radar_press_cases) {
        bool consumed = false;
        const FieldAction* expected = nullptr;
        constexpr FieldAction actions[] = {FieldAction::click, FieldAction::stored};
        for (const auto& call :
             std::span(radar_press_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == radar_press_calls_left || call.called == radar_press_calls_right)
                consumed = call.result.offset != 0;
            if (call.called == radar_press_calls_click || call.called == radar_press_calls_stored) {
                OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == -2);
                expected = &actions[call.called - radar_press_calls_click];
            }
        }
        check_gesture(row, radar_press_changes, 0, consumed, false, expected);
    }
    for (const auto& row : field_release_cases) {
        bool active = false;
        const FieldAction* expected = nullptr;
        constexpr FieldAction actions[] = {
            FieldAction::click, FieldAction::stored, FieldAction::box, FieldAction::move
        };
        for (const auto& call :
             std::span(field_release_calls).subspan(row.first_call, row.call_count)) {
            if (call.called == field_release_calls_active)
                active = call.result.offset != 0;
            if (call.called >= field_release_calls_click) {
                OA_CHECK(call.argument_count == 1 && call.arguments[0].buffer == -2);
                expected = &actions[call.called - field_release_calls_click];
            }
        }
        check_gesture(row, field_release_changes, 0, false, active, expected);
    }
}

void check_hud_dimensions() {
    for (const auto& item : reset_hud_size_cases) {
        HudSize size{item.size_width, item.size_height};
        reset_hud_size(size);
        check_view_words<2>(
            item,
            reset_hud_size_changes,
            reset_hud_size_size,
            {item.size_width, item.size_height},
            {size.width, size.height}
        );
    }
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    for (const auto& item : set_hud_bounds_cases) {
        oa::kingdoms::present::core::PictureRect bounds{
            static_cast<int32_t>(item.bounds_left),
            static_cast<int32_t>(item.bounds_top),
            static_cast<int32_t>(item.bounds_right),
            static_cast<int32_t>(item.bounds_bottom)
        };
        game->map_x = std::bit_cast<float>(item.bounds_width);
        game->map_y = std::bit_cast<float>(item.bounds_height);
        set_hud_bounds(*game, bounds, item.display_width, item.display_height);
        const float width = game->map_x;
        const float height = game->map_y;
        check_view_words<6>(
            item,
            set_hud_bounds_changes,
            set_hud_bounds_bounds,
            {item.bounds_left,
             item.bounds_top,
             item.bounds_right,
             item.bounds_bottom,
             item.bounds_width,
             item.bounds_height},
            {static_cast<uint32_t>(bounds.x1),
             static_cast<uint32_t>(bounds.y1),
             static_cast<uint32_t>(bounds.x2),
             static_cast<uint32_t>(bounds.y2),
             std::bit_cast<uint32_t>(width),
             std::bit_cast<uint32_t>(height)}
        );
    }
    for (const auto& item : hud_load_progress_cases) {
        const auto& [download, textures, setup, map, terrain, data, units, features, movement] =
            item.load_percent;
        game->start_percent = download;
        game->load_percent = setup;
        const HudLoadStages stages{map, terrain, data, units, features, movement};
        OA_CHECK(hud_load_progress(*game, textures, stages) == item.result);
    }
}

void check_hud_drag() {
    using oa::kingdoms::KingdomsGame;
    auto game = std::make_unique<KingdomsGame>();
    for (const auto& item : hud_drag_active_cases) {
        game->command_flags = item.game_flags;
        game->click_clock = item.game_click;
        game->drag_x0 = item.game_x0;
        game->drag_y0 = item.game_y0;
        game->drag_x1 = item.game_x1;
        game->drag_y1 = item.game_y1;
        oa::kingdoms::media::video::DisplayTables display{};
        if (item.call_count) {
            const auto& sample = hud_drag_active_calls[item.first_call];
            OA_CHECK(sample.called == hud_drag_active_calls_ticks);
            OA_CHECK(sample.argument_count == 0);
            display.time_scale = static_cast<uint32_t>(sample.result.offset);
        }
        uint32_t samples = 0;
        oa::kingdoms::media::video::ClockHooks clock{};
        clock.context = &samples;
        clock.seconds = [](void* context) {
            ++*static_cast<uint32_t*>(context);
            return 1.0;
        };
        OA_CHECK(static_cast<uint32_t>(hud_drag_active(*game, display, clock)) == item.result);
        OA_CHECK(samples == item.call_count);
    }

    for (const auto& item : cancel_hud_drag_cases) {
        struct DragState {
            KingdomsGame& game;
            uint32_t held{};
            uint32_t calls{};
            uint32_t on_release{};
        };

        game->command_flags = item.command_flags;
        DragState state{*game, item.state_held};
        auto expected = std::make_unique<KingdomsGame>(*game);
        auto latch = std::bit_cast<std::array<uint8_t, 4>>(item.state_held);
        for (const auto& change :
             std::span(cancel_hud_drag_changes + item.first_change, item.change_count)) {
            if (change.buffer == cancel_hud_drag_state) {
                latch[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == cancel_hud_drag_command);
                const auto offset = change.offset - static_cast<uint32_t>(item.match.offset);
                std::as_writable_bytes(std::span(expected.get(), 1))[offset] =
                    std::byte{change.value};
            }
        }
        DesktopHooks hooks{};
        hooks.context = &state;
        hooks.release_drag = [](void* context) {
            auto& drag = *static_cast<DragState*>(context);
            drag.on_release = drag.game.command_flags;
            drag.held = 0;
            ++drag.calls;
        };
        cancel_hud_drag(
            item.match.buffer == cancel_hud_drag_command ? game.get() : nullptr, state.held, hooks
        );
        OA_CHECK(std::memcmp(game.get(), expected.get(), sizeof(KingdomsGame)) == 0);
        OA_CHECK(state.calls == item.call_count);
        OA_CHECK(state.held == std::bit_cast<uint32_t>(latch));
        if (item.call_count) {
            const auto& call = cancel_hud_drag_calls[item.first_call];
            OA_CHECK(call.called == cancel_hud_drag_calls_release);
            OA_CHECK(call.argument_count == 0);
            OA_CHECK(state.on_release == expected->command_flags);
        }
    }
}

void check_hud_cursors() {
    for (const auto& item : select_hud_cursor_cases) {
        using oa::kingdoms::oa_ref32;

        struct CursorTrace {
            std::span<const SelectHudCursorCall> calls{};

            oa_ref32 take(SelectHudCursorCalled kind, uint8_t count, oa_ref32 argument = 0) {
                OA_CHECK(!calls.empty());
                if (calls.empty())
                    return {};
                const auto& call = calls.front();
                calls = calls.subspan(1);
                OA_CHECK(call.called == kind);
                OA_CHECK(call.argument_count == count);
                if (count) {
                    OA_CHECK(call.arguments[0].buffer == -1);
                    OA_CHECK(call.arguments[0].offset == argument);
                }
                return static_cast<oa_ref32>(call.result.offset);
            }
        };

        CursorTrace trace{std::span(select_hud_cursor_calls + item.first_call, item.call_count)};
        DesktopHooks hooks{};
        hooks.context = &trace;
        hooks.gui_lock = [](void* context) {
            return static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_lock, 0);
        };
        hooks.enter = [](void* context, oa_ref32 lock) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_enter, 1, lock);
        };
        hooks.show_cursor = [](void* context, oa_ref32 cursor) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_show, 1, cursor);
        };
        hooks.leave = [](void* context, oa_ref32 lock) {
            static_cast<CursorTrace*>(context)->take(select_hud_cursor_calls_leave, 1, lock);
        };
        std::array<oa_ref32, 22> slots{};
        slots.front() = item.slots_first;
        slots[19] = item.slots_cancel;
        slots.back() = item.slots_last;
        select_hud_cursor(hooks, slots, item.index);
        OA_CHECK(trace.calls.empty());
    }
}

void check_viewport() {
    check_hud_dimensions();
    check_field_drag();
    check_hud_drag();
    check_hud_cursors();
}

// Reference cases, generated: set kghhygtskq, 4 cases. Do not edit by hand.
enum UnitListedBuffer : int8_t {
    unit_listed_match,
    unit_listed_pool,
    unit_listed_list,
    unit_listed_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UnitListedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct UnitListedCase {
    const char* name{};
    UnitListedRef subject{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    UnitListedRef pool_carrier{};
    uint32_t defs_traits{};
    UnitListedRef game{};
    uint32_t result{};
};

inline constexpr UnitListedCase unit_listed_cases[] = {
    {"last entry",
     {unit_listed_pool, 624},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {unit_listed_match, 0},
     1u},
    {"outside count",
     {unit_listed_pool, 1248},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {unit_listed_match, 0},
     0u},
    {"zero slot",
     {unit_listed_pool, 0},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {unit_listed_match, 0},
     1u},
    {"negative count",
     {unit_listed_pool, 624},
     -1,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {unit_listed_match, 0},
     0u},
};
// End of reference cases kghhygtskq.

// Reference cases, generated: set wmnprgyvwy, 6 cases. Do not edit by hand.
enum SelectMatchingTypesBuffer : int8_t {
    select_matching_types_match,
    select_matching_types_pool,
    select_matching_types_list,
    select_matching_types_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectMatchingTypesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectMatchingTypesCase {
    const char* name{};
    uint32_t shown{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SelectMatchingTypesRef pool_carrier{};
    uint32_t defs_traits{};
    SelectMatchingTypesRef game{};
    /// Index into select_matching_types_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_matching_types_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectMatchingTypesCase select_matching_types_cases[] = {
    {"on screen",
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     0,
     3,
     0,
     1},
    {"whole roster",
     0u,
     4,
     16777264u,
     50331680u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     3,
     4,
     1,
     1},
    {"hidden",
     1u,
     2,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     7,
     2,
     2,
     1},
    {"not gathered",
     0u,
     4,
     16781360u,
     48u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     9,
     2,
     3,
     1},
    {"cannot gather from slot zero",
     0u,
     4,
     16777248u,
     50331680u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     11,
     2,
     4,
     1},
    {"off screen type",
     1u,
     4,
     16777248u,
     50331680u,
     2u,
     16777248u,
     150994992u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_matching_types_match, 0},
     13,
     2,
     5,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectMatchingTypesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectMatchingTypesChange select_matching_types_changes[] = {
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
    {select_matching_types_pool, 1240, 0x30},
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
    {select_matching_types_pool, 928, 0x30},
    {select_matching_types_pool, 1240, 0x30},
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
    {select_matching_types_match, 95788, 0x01},
    {select_matching_types_match, 95795, 0x07},
};

enum SelectMatchingTypesCalled : uint8_t { select_matching_types_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectMatchingTypesCall {
    SelectMatchingTypesCalled called{};
    uint8_t argument_count{};
    SelectMatchingTypesRef arguments[1]{};
    SelectMatchingTypesRef result{};
};

inline constexpr SelectMatchingTypesCall select_matching_types_calls[] = {
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
    {select_matching_types_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases wmnprgyvwy.

// Reference cases, generated: set rskjgjnjkh, 14 cases. Do not edit by hand.
enum SelectTypeMaskBuffer : int8_t {
    select_type_mask_match,
    select_type_mask_pool,
    select_type_mask_list,
    select_type_mask_defs,
    select_type_mask_bits
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectTypeMaskRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectTypeMaskCase {
    const char* name{};
    SelectTypeMaskRef mask{};
    uint32_t additive{};
    uint32_t shown{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SelectTypeMaskRef pool_carrier{};
    uint32_t defs_traits{};
    uint32_t bits_first{};
    uint32_t bits_last{};
    SelectTypeMaskRef game{};
    /// Index into select_type_mask_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_type_mask_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectTypeMaskCase select_type_mask_cases[] = {
    {"high word",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     0,
     3,
     0,
     1},
    {"replace",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     2147483648u,
     0u,
     {select_type_mask_match, 0},
     3,
     5,
     1,
     1},
    {"add",
     {select_type_mask_bits, 0},
     1u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     2147483648u,
     0u,
     {select_type_mask_match, 0},
     8,
     3,
     2,
     1},
    {"both ends",
     {select_type_mask_bits, 0},
     0u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     2147483648u,
     2147483648u,
     {select_type_mask_match, 0},
     11,
     4,
     3,
     1},
    {"preserve hidden",
     {select_type_mask_bits, 0},
     1u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     15,
     3,
     4,
     1},
    {"busy",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     1u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     18,
     2,
     5,
     1},
    {"partial",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x3c23d70au,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     20,
     2,
     6,
     1},
    {"negative",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0xbf800000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     22,
     2,
     7,
     1},
    {"unordered",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x7fc00000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     24,
     3,
     8,
     1},
    {"cargo",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {select_type_mask_pool, 312},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     27,
     2,
     9,
     1},
    {"air base",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     83886128u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {select_type_mask_pool, 312},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     29,
     3,
     10,
     1},
    {"excluded",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16781344u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     32,
     2,
     11,
     1},
    {"unselectable",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777216u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     34,
     2,
     12,
     1},
    {"dead",
     {select_type_mask_bits, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     32u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     0u,
     2147483648u,
     {select_type_mask_match, 0},
     36,
     2,
     13,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectTypeMaskChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectTypeMaskChange select_type_mask_changes[] = {
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_pool, 1240, 0x30},   {select_type_mask_match, 95788, 0x01},
    {select_type_mask_match, 95795, 0x07}, {select_type_mask_pool, 616, 0x20},
    {select_type_mask_pool, 928, 0xa0},    {select_type_mask_pool, 1552, 0x30},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_pool, 1552, 0x30},   {select_type_mask_match, 95788, 0x01},
    {select_type_mask_match, 95795, 0x07}, {select_type_mask_pool, 616, 0x20},
    {select_type_mask_pool, 1240, 0x30},   {select_type_mask_match, 95788, 0x01},
    {select_type_mask_match, 95795, 0x07}, {select_type_mask_pool, 1240, 0x30},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_pool, 1240, 0x30},   {select_type_mask_match, 95788, 0x01},
    {select_type_mask_match, 95795, 0x07}, {select_type_mask_match, 95788, 0x01},
    {select_type_mask_match, 95795, 0x07}, {select_type_mask_pool, 1240, 0x30},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
    {select_type_mask_match, 95788, 0x01}, {select_type_mask_match, 95795, 0x07},
};

enum SelectTypeMaskCalled : uint8_t { select_type_mask_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectTypeMaskCall {
    SelectTypeMaskCalled called{};
    uint8_t argument_count{};
    SelectTypeMaskRef arguments[1]{};
    SelectTypeMaskRef result{};
};

inline constexpr SelectTypeMaskCall select_type_mask_calls[] = {
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
    {select_type_mask_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases rskjgjnjkh.

// Reference cases, generated: set xksqvwtrpw, 7 cases. Do not edit by hand.
enum SelectVisibleUnitsBuffer : int8_t {
    select_visible_units_match,
    select_visible_units_pool,
    select_visible_units_list,
    select_visible_units_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectVisibleUnitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectVisibleUnitsCase {
    const char* name{};
    uint32_t additive{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SelectVisibleUnitsRef pool_carrier{};
    uint32_t defs_traits{};
    SelectVisibleUnitsRef game{};
    /// Index into select_visible_units_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_visible_units_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectVisibleUnitsCase select_visible_units_cases[] = {
    {"replace",
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     0,
     6,
     0,
     1},
    {"add",
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     6,
     3,
     1,
     1},
    {"foreign",
     0u,
     3,
     16777264u,
     50331824u,
     3u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     9,
     3,
     2,
     0},
    {"no live units",
     1u,
     3,
     16777264u,
     50331824u,
     2u,
     32u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     12,
     0,
     2,
     0},
    {"nothing shown",
     0u,
     -1,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     12,
     3,
     2,
     0},
    {"already selected",
     1u,
     3,
     16777264u,
     50331824u,
     2u,
     16777264u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     15,
     2,
     2,
     1},
    {"last unit",
     1u,
     5,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {select_visible_units_match, 0},
     17,
     4,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectVisibleUnitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectVisibleUnitsChange select_visible_units_changes[] = {
    {select_visible_units_match, 95788, 0x01}, {select_visible_units_match, 95795, 0x07},
    {select_visible_units_pool, 304, 0x20},    {select_visible_units_pool, 616, 0x20},
    {select_visible_units_pool, 928, 0x30},    {select_visible_units_pool, 1240, 0x30},
    {select_visible_units_match, 95788, 0x01}, {select_visible_units_match, 95795, 0x07},
    {select_visible_units_pool, 1240, 0x30},   {select_visible_units_pool, 304, 0x20},
    {select_visible_units_pool, 616, 0x20},    {select_visible_units_pool, 928, 0x20},
    {select_visible_units_pool, 304, 0x20},    {select_visible_units_pool, 616, 0x20},
    {select_visible_units_pool, 928, 0x20},    {select_visible_units_match, 95788, 0x01},
    {select_visible_units_match, 95795, 0x07}, {select_visible_units_match, 95788, 0x01},
    {select_visible_units_match, 95795, 0x07}, {select_visible_units_pool, 1240, 0x30},
    {select_visible_units_pool, 1552, 0x30},
};

enum SelectVisibleUnitsCalled : uint8_t { select_visible_units_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectVisibleUnitsCall {
    SelectVisibleUnitsCalled called{};
    uint8_t argument_count{};
    SelectVisibleUnitsRef arguments[1]{};
    SelectVisibleUnitsRef result{};
};

inline constexpr SelectVisibleUnitsCall select_visible_units_calls[] = {
    {select_visible_units_calls_refresh, 0, {}, {-1, 0}},
    {select_visible_units_calls_refresh, 0, {}, {-1, 0}},
    {select_visible_units_calls_refresh, 0, {}, {-1, 0}},
    {select_visible_units_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases xksqvwtrpw.

// Reference cases, generated: set sjqxmznhvx, 4 cases. Do not edit by hand.
enum ClearCycleMarksBuffer : int8_t {
    clear_cycle_marks_match,
    clear_cycle_marks_pool,
    clear_cycle_marks_list,
    clear_cycle_marks_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearCycleMarksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearCycleMarksCase {
    const char* name{};
    ClearCycleMarksRef match_end{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    ClearCycleMarksRef pool_carrier{};
    uint32_t defs_traits{};
    ClearCycleMarksRef game{};
    /// Index into clear_cycle_marks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearCycleMarksCase clear_cycle_marks_cases[] = {
    {"entire pool",
     {clear_cycle_marks_pool, 1248},
     4,
     16777328u,
     50331824u,
     2u,
     224u,
     150999295u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {clear_cycle_marks_match, 0},
     0,
     4},
    {"preserve selection",
     {clear_cycle_marks_pool, 1248},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     16777264u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {clear_cycle_marks_match, 0},
     4,
     2},
    {"only the first slot",
     {clear_cycle_marks_pool, 0},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {clear_cycle_marks_match, 0},
     6,
     1},
    {"still allocating",
     {-1, 0},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {clear_cycle_marks_match, 0},
     7,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearCycleMarksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearCycleMarksChange clear_cycle_marks_changes[] = {
    {clear_cycle_marks_pool, 304, 0x30},
    {clear_cycle_marks_pool, 616, 0x30},
    {clear_cycle_marks_pool, 928, 0x30},
    {clear_cycle_marks_pool, 1552, 0x3f},
    {clear_cycle_marks_pool, 304, 0x30},
    {clear_cycle_marks_pool, 928, 0x30},
    {clear_cycle_marks_pool, 304, 0x30},
};
// End of reference cases sjqxmznhvx.

// Reference cases, generated: set rsnnsvjsyh, 13 cases. Do not edit by hand.
enum NextSelectedUnitBuffer : int8_t {
    next_selected_unit_match,
    next_selected_unit_pool,
    next_selected_unit_list,
    next_selected_unit_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NextSelectedUnitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NextSelectedUnitCase {
    const char* name{};
    NextSelectedUnitRef start{};
    uint32_t backward{};
    uint16_t match_first_id{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint16_t pool_slot4{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    NextSelectedUnitRef pool_carrier{};
    uint32_t defs_traits{};
    NextSelectedUnitRef game{};
    NextSelectedUnitRef result{};
};

inline constexpr NextSelectedUnitCase next_selected_unit_cases[] = {
    {"forward",
     {next_selected_unit_pool, 312},
     0u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 624}},
    {"reverse",
     {next_selected_unit_pool, 1248},
     1u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 624}},
    {"forward wrap",
     {next_selected_unit_pool, 1248},
     0u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 312}},
    {"reverse wrap",
     {next_selected_unit_pool, 312},
     1u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150999088u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 1248}},
    {"null start",
     {-1, 0},
     0u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 624}},
    {"dead start",
     {next_selected_unit_pool, 624},
     0u,
     1u,
     4,
     16777264u,
     48u,
     2u,
     16777264u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 936}},
    {"no matches",
     {next_selected_unit_pool, 936},
     0u,
     1u,
     4,
     16777248u,
     32u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {-1, 0}},
    {"self",
     {next_selected_unit_pool, 312},
     1u,
     1u,
     4,
     16777264u,
     32u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 312}},
    {"outside range",
     {next_selected_unit_pool, 0},
     1u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 624}},
    {"dead reverse",
     {next_selected_unit_pool, 936},
     1u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     48u,
     4u,
     150994992u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 1248}},
    {"last selected",
     {next_selected_unit_pool, 1248},
     0u,
     1u,
     4,
     16777248u,
     50331680u,
     2u,
     16777248u,
     4u,
     150994992u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 1248}},
    {"after last id",
     {next_selected_unit_pool, 1248},
     0u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     5u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 624}},
    {"null start at slot zero",
     {-1, 0},
     0u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     4u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {next_selected_unit_match, 0},
     {next_selected_unit_pool, 312}},
};
// End of reference cases rsnnsvjsyh.

// Reference cases, generated: set qtmzvzzhjv, 6 cases. Do not edit by hand.
enum MarkVisibleBuffer : int8_t {
    mark_visible_match,
    mark_visible_pool,
    mark_visible_list,
    mark_visible_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MarkVisibleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MarkVisibleCase {
    const char* name{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    MarkVisibleRef pool_carrier{};
    uint16_t list_ids[6]{};
    uint32_t defs_traits{};
    MarkVisibleRef game{};
    /// Index into mark_visible_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MarkVisibleCase mark_visible_cases[] = {
    {"swap marks",
     4,
     16777264u,
     50331824u,
     2u,
     16781472u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {0u, 7u, 3u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     0,
     2},
    {"foreign and dead",
     4,
     16777264u,
     176u,
     1u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {0u, 7u, 3u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     2,
     0},
    {"none",
     -1,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {0u, 7u, 3u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     2,
     0},
    {"last slot",
     5,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {0u, 7u, 3u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     2,
     3},
    {"one visible",
     1,
     16777264u,
     50331824u,
     2u,
     16781472u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {3u, 7u, 0u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     5,
     1},
    {"empty",
     0,
     16777264u,
     50331824u,
     2u,
     16781472u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     {3u, 7u, 0u, 2u, 4u, 1u},
     256u,
     {mark_visible_match, 0},
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MarkVisibleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MarkVisibleChange mark_visible_changes[] = {
    {mark_visible_pool, 928, 0x70},
    {mark_visible_pool, 1240, 0x60},
    {mark_visible_pool, 928, 0x70},
    {mark_visible_pool, 1240, 0x60},
    {mark_visible_pool, 1552, 0x60},
    {mark_visible_pool, 1240, 0x60},
};
// End of reference cases qtmzvzzhjv.

// Reference cases, generated: set mrqtryqjnq, 6 cases. Do not edit by hand.
enum CountSelectedBuffer : int8_t {
    count_selected_match,
    count_selected_pool,
    count_selected_list,
    count_selected_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CountSelectedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CountSelectedCase {
    const char* name{};
    CountSelectedRef match_last{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    CountSelectedRef pool_carrier{};
    uint32_t defs_traits{};
    CountSelectedRef game{};
    int32_t result{};
};

inline constexpr CountSelectedCase count_selected_cases[] = {
    {"two",
     {count_selected_pool, 1248},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     2},
    {"no selectable bit",
     {count_selected_pool, 1248},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     16777232u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     3},
    {"excluded and dead",
     {count_selected_pool, 1248},
     4,
     16781360u,
     48u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     0},
    {"counts builders",
     {count_selected_pool, 1248},
     4,
     16777264u,
     50331824u,
     2u,
     16777264u,
     150994976u,
     0x3f800000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     3},
    {"one selected unit",
     {count_selected_pool, 312},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     1},
    {"empty range",
     {count_selected_pool, 0},
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {count_selected_match, 0},
     0},
};
// End of reference cases mrqtryqjnq.

// Reference cases, generated: set rywqmjymwr, 7 cases. Do not edit by hand.
enum RecallSquadBuffer : int8_t {
    recall_squad_match,
    recall_squad_pool,
    recall_squad_list,
    recall_squad_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RecallSquadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RecallSquadCase {
    const char* name{};
    uint32_t squad{};
    uint32_t additive{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    RecallSquadRef pool_carrier{};
    uint32_t defs_traits{};
    RecallSquadRef game{};
    uint32_t result{};
    /// Index into recall_squad_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into recall_squad_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RecallSquadCase recall_squad_cases[] = {
    {"mixed squad",
     77u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     1u,
     0,
     6,
     0,
     1},
    {"mixed additive",
     77u,
     1u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     1u,
     6,
     5,
     1,
     1},
    {"unarmed",
     77u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     16777248u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     1u,
     11,
     5,
     2,
     1},
    {"nonbuilder",
     77u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     0u,
     {recall_squad_match, 0},
     1u,
     16,
     5,
     3,
     1},
    {"no members",
     12u,
     0u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     0u,
     21,
     4,
     4,
     1},
    {"sole builder",
     77u,
     0u,
     4,
     16777264u,
     50331680u,
     2u,
     0u,
     0u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     1u,
     25,
     4,
     5,
     1},
    {"dead and excluded",
     77u,
     1u,
     4,
     16777264u,
     50331680u,
     2u,
     16781344u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {recall_squad_match, 0},
     1u,
     29,
     3,
     6,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RecallSquadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RecallSquadChange recall_squad_changes[] = {
    {recall_squad_match, 95788, 0x01}, {recall_squad_match, 95795, 0x07},
    {recall_squad_pool, 616, 0x20},    {recall_squad_pool, 928, 0xa0},
    {recall_squad_pool, 1240, 0x30},   {recall_squad_pool, 1552, 0x30},
    {recall_squad_match, 95788, 0x01}, {recall_squad_match, 95795, 0x07},
    {recall_squad_pool, 928, 0xa0},    {recall_squad_pool, 1240, 0x30},
    {recall_squad_pool, 1552, 0x30},   {recall_squad_match, 95788, 0x01},
    {recall_squad_match, 95795, 0x07}, {recall_squad_pool, 616, 0x20},
    {recall_squad_pool, 1240, 0x30},   {recall_squad_pool, 1552, 0x30},
    {recall_squad_match, 95788, 0x01}, {recall_squad_match, 95795, 0x07},
    {recall_squad_pool, 616, 0x20},    {recall_squad_pool, 1240, 0x30},
    {recall_squad_pool, 1552, 0x30},   {recall_squad_match, 95788, 0x01},
    {recall_squad_match, 95795, 0x07}, {recall_squad_pool, 616, 0x20},
    {recall_squad_pool, 928, 0xa0},    {recall_squad_match, 95788, 0x01},
    {recall_squad_match, 95795, 0x07}, {recall_squad_pool, 616, 0x20},
    {recall_squad_pool, 928, 0x30},    {recall_squad_match, 95788, 0x01},
    {recall_squad_match, 95795, 0x07}, {recall_squad_pool, 1552, 0x30},
};

enum RecallSquadCalled : uint8_t { recall_squad_calls_refresh };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RecallSquadCall {
    RecallSquadCalled called{};
    uint8_t argument_count{};
    RecallSquadRef arguments[1]{};
    RecallSquadRef result{};
};

inline constexpr RecallSquadCall recall_squad_calls[] = {
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
    {recall_squad_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases rywqmjymwr.

// Reference cases, generated: set qtpvjjnxyy, 5 cases. Do not edit by hand.
enum SquadHasBuilderBuffer : int8_t {
    squad_has_builder_match,
    squad_has_builder_pool,
    squad_has_builder_list,
    squad_has_builder_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadHasBuilderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadHasBuilderCase {
    const char* name{};
    uint32_t squad{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SquadHasBuilderRef pool_carrier{};
    uint32_t defs_traits{};
    SquadHasBuilderRef game{};
    uint32_t result{};
};

inline constexpr SquadHasBuilderCase squad_has_builder_cases[] = {
    {"builder",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_builder_match, 0},
     1u},
    {"no trait",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     512u,
     {squad_has_builder_match, 0},
     0u},
    {"wrong squad",
     8u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_builder_match, 0},
     0u},
    {"mobile builder",
     77u,
     4,
     16777264u,
     16777264u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_builder_match, 0},
     0u},
    {"excluded",
     77u,
     4,
     16777264u,
     50335776u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_builder_match, 0},
     0u},
};
// End of reference cases qtpvjjnxyy.

// Reference cases, generated: set jvwtyvqzgk, 5 cases. Do not edit by hand.
enum SquadHasArmedUnitBuffer : int8_t {
    squad_has_armed_unit_match,
    squad_has_armed_unit_pool,
    squad_has_armed_unit_list,
    squad_has_armed_unit_defs
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SquadHasArmedUnitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SquadHasArmedUnitCase {
    const char* name{};
    uint32_t squad{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SquadHasArmedUnitRef pool_carrier{};
    uint32_t defs_traits{};
    SquadHasArmedUnitRef game{};
    uint32_t result{};
};

inline constexpr SquadHasArmedUnitCase squad_has_armed_unit_cases[] = {
    {"armed",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_armed_unit_match, 0},
     1u},
    {"wrong squad",
     8u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     150994976u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_armed_unit_match, 0},
     0u},
    {"wrong flag",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     16777248u,
     2164260896u,
     0x00000000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_armed_unit_match, 0},
     0u},
    {"unfinished",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     150994976u,
     0u,
     0x3f800000u,
     0u,
     {-1, 0},
     256u,
     {squad_has_armed_unit_match, 0},
     0u},
    {"cargo",
     77u,
     4,
     16777264u,
     50331824u,
     2u,
     150994976u,
     0u,
     0x00000000u,
     0u,
     {squad_has_armed_unit_pool, 624},
     256u,
     {squad_has_armed_unit_match, 0},
     0u},
};
// End of reference cases jvwtyvqzgk.

/// Keeps record lookups in the current test's pool while the selection is cleared.
// Reference cases, generated: set jppxhzkjyt, 22 cases. Do not edit by hand.
enum CarrySelectionBuffer : int8_t { carry_selection_unit, carry_selection_parent };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CarrySelectionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CarrySelectionCase {
    CarrySelectionRef subject{};
    uint32_t unit_flags{};
    /// Bit pattern.
    uint32_t unit_progress{};
    uint32_t unit_follow{};
    CarrySelectionRef unit_carrier{};
    uint32_t parent_flags{};
    /// Index into carry_selection_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into carry_selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CarrySelectionCase carry_selection_cases[] = {
    {{carry_selection_unit, 0}, 0u, 0x00000000u, 0u, {-1, 0}, 0u, 0, 0, 0, 0},
    {{carry_selection_unit, 0}, 16u, 0x00000000u, 0u, {-1, 0}, 0u, 0, 1, 0, 1},
    {{carry_selection_unit, 0}, 48u, 0x00000000u, 0u, {-1, 0}, 0u, 1, 1, 1, 1},
    {{carry_selection_unit, 0}, 16777232u, 0x00000000u, 0u, {-1, 0}, 0u, 2, 1, 2, 1},
    {{carry_selection_unit, 0}, 16777264u, 0x00000000u, 0u, {-1, 0}, 0u, 3, 0, 3, 0},
    {{carry_selection_unit, 0}, 16781360u, 0x00000000u, 0u, {-1, 0}, 0u, 3, 1, 3, 1},
    {{carry_selection_unit, 0}, 4294967295u, 0x00000000u, 0u, {-1, 0}, 0u, 4, 1, 4, 1},
    {{carry_selection_unit, 0}, 16777248u, 0x00000000u, 0u, {-1, 0}, 0u, 5, 0, 5, 0},
    {{carry_selection_unit, 0}, 2164260913u, 0x00000000u, 0u, {-1, 0}, 0u, 5, 0, 5, 0},
    {{carry_selection_unit, 0}, 16777264u, 0x3f800000u, 0u, {-1, 0}, 0u, 5, 1, 5, 1},
    {{carry_selection_unit, 0}, 16777264u, 0xbe800000u, 0u, {-1, 0}, 0u, 6, 1, 6, 1},
    {{carry_selection_unit, 0}, 16777264u, 0x80000000u, 0u, {-1, 0}, 0u, 7, 0, 7, 0},
    {{carry_selection_unit, 0}, 16777264u, 0x7fc00000u, 0u, {-1, 0}, 0u, 7, 0, 7, 0},
    {{carry_selection_unit, 0}, 16777264u, 0x00000000u, 16777216u, {-1, 0}, 0u, 7, 1, 7, 1},
    {{carry_selection_unit, 0}, 16777264u, 0x00000000u, 1u, {-1, 0}, 0u, 8, 1, 8, 1},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     0u,
     9,
     1,
     9,
     1},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     67108864u,
     10,
     0,
     10,
     0},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     33554432u,
     10,
     1,
     10,
     1},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     50331696u,
     11,
     1,
     11,
     1},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     117440560u,
     12,
     0,
     12,
     0},
    {{carry_selection_unit, 0},
     16777264u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     4294967295u,
     12,
     0,
     12,
     0},
    {{carry_selection_unit, 0},
     16777248u,
     0x00000000u,
     0u,
     {carry_selection_parent, 0},
     0u,
     12,
     0,
     12,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CarrySelectionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CarrySelectionChange carry_selection_changes[] = {
    {carry_selection_unit, 304, 0x00},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x00},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0xef},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
    {carry_selection_unit, 304, 0x20},
};

enum CarrySelectionCalled : uint8_t { carry_selection_calls_reload };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CarrySelectionCall {
    CarrySelectionCalled called{};
    uint8_t argument_count{};
    CarrySelectionRef arguments[1]{};
    CarrySelectionRef result{};
};

inline constexpr CarrySelectionCall carry_selection_calls[] = {
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
    {carry_selection_calls_reload, 0, {}, {-1, 0}},
};
// End of reference cases jppxhzkjyt.

void check_carry_selection() {
    static KingdomsGame game{};
    game.unit_array_begin = 1000;
    game.unit_array_end = 1312;
    for (const auto& c : carry_selection_cases) {
        std::array<KingdomsUnit, 2> units{};
        auto& unit = units[0];
        unit.flags = c.unit_flags;
        unit.occupy_follow = c.unit_follow;
        unit.build_remaining = std::bit_cast<float>(c.unit_progress);
        if (c.unit_carrier.buffer == carry_selection_parent)
            unit.carrier = game.unit_array_end;
        units[1].flags = c.parent_flags;
        auto expected = units;
        auto bytes = std::as_writable_bytes(std::span{expected});
        for (const auto& change :
             std::span{carry_selection_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == carry_selection_unit);
            bytes[change.offset] = std::byte{change.value};
        }

        struct Refresh {
            const KingdomsUnit& unit;
            std::span<const CarrySelectionCall> calls;
        } observed{unit, std::span{carry_selection_calls}.subspan(c.first_call, c.call_count)};

        Desktop desktop{game, units};
        desktop.hooks.context = &observed;
        desktop.hooks.refresh_selection = [](void* context) {
            auto& log = *static_cast<Refresh*>(context);
            OA_CHECK((log.unit.flags & 16u) == 0);
            OA_CHECK(!log.calls.empty());
            if (!log.calls.empty()) {
                OA_CHECK(log.calls.front().called == carry_selection_calls_reload);
                log.calls = log.calls.subspan(1);
            }
        };
        recheck_unit_selection(desktop, unit);
        OA_CHECK(observed.calls.empty());
        OA_CHECK(std::memcmp(units.data(), expected.data(), sizeof(units)) == 0);
    }
}

// clang-format off
// Reference cases, generated: set ypqzxzswsy, 10 cases. Do not edit by hand.
enum SelectRosterBuffer : int8_t { select_roster_match, select_roster_pool, select_roster_list, select_roster_defs };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectRosterRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectRosterCase {
    const char* name{};
    SelectRosterRef match_last{};
    int32_t match_count{};
    uint32_t pool_flags1{};
    uint32_t pool_flags2{};
    uint8_t pool_seat3{};
    uint32_t pool_flags3{};
    uint32_t pool_flags4{};
    /// Bit pattern.
    uint32_t pool_remain{};
    uint32_t pool_busy{};
    SelectRosterRef pool_carrier{};
    uint32_t defs_traits{};
    SelectRosterRef game{};
    /// Index into select_roster_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_roster_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectRosterCase select_roster_cases[] = {
    {"full", {select_roster_pool, 1248}, 4, 16777264u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 0, 4, 0, 1},
    {"busy", {select_roster_pool, 936}, 4, 16777264u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 1u, {-1, 0}, 256u, {select_roster_match, 0}, 4, 2, 1, 1},
    {"incomplete", {select_roster_pool, 1248}, 4, 16777264u, 50331824u, 2u, 16777248u, 150994976u, 0x3f000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 6, 3, 2, 1},
    {"excluded", {select_roster_pool, 1248}, 4, 16777264u, 50331824u, 2u, 16781344u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 9, 3, 3, 1},
    {"wrong-seat-tag", {select_roster_pool, 1248}, 4, 16777264u, 50331824u, 5u, 16777248u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 12, 4, 4, 1},
    {"transported", {select_roster_pool, 1248}, 4, 16777264u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {select_roster_pool, 312}, 256u, {select_roster_match, 0}, 16, 3, 5, 1},
    {"airbase", {select_roster_pool, 1248}, 4, 83886112u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {select_roster_pool, 312}, 256u, {select_roster_match, 0}, 19, 5, 6, 1},
    {"none", {select_roster_pool, 312}, 4, 16u, 16777248u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 24, 2, 7, 1},
    {"empty", {select_roster_pool, 0}, 4, 16777248u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 26, 2, 8, 1},
    {"last", {select_roster_pool, 312}, 4, 16777248u, 50331824u, 2u, 16777248u, 150994976u, 0x00000000u, 0u, {-1, 0}, 256u, {select_roster_match, 0}, 28, 3, 9, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectRosterChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SelectRosterChange select_roster_changes[] = {
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 1240, 0x30},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 1240, 0x30},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 616, 0x30},
    {select_roster_pool, 1240, 0x30},
    {select_roster_pool, 1552, 0x30},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_match, 95788, 0x01},
    {select_roster_match, 95795, 0x07},
    {select_roster_pool, 616, 0x30},
};
enum SelectRosterCalled : uint8_t { select_roster_calls_refresh };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectRosterCall {
    SelectRosterCalled called{};
    uint8_t argument_count{};
    SelectRosterRef arguments[1]{};
    SelectRosterRef result{};
};
inline constexpr SelectRosterCall select_roster_calls[] = {
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
    {select_roster_calls_refresh, 0, {}, {-1, 0}},
};
// End of reference cases ypqzxzswsy.
// clang-format on

struct SelectionFixture {
    static constexpr uint32_t base = 1000;
    static inline KingdomsUnit* active_pool{};
    KingdomsGame game{};
    std::array<KingdomsUnit, 5> units{};
    std::array<KingdomsUnitDef, 2> definitions{};
    uint16_t visible[6] = {0, 7, 3, 2, 4, 1};
    uint32_t refreshes{};
    Desktop desktop{game, units, visible, definitions, {}};
    KingdomsGame expected_game{};
    std::array<KingdomsUnit, 5> expected_units{};

    explicit SelectionFixture(const auto& row) {
        game.local_seat = 2;
        game.unit_array_begin = base;
        game.unit_array_end = base + 1248;
        game.players[2].units_begin = base + 312;
        game.players[2].units_end = base + 1248;
        if constexpr (requires { row.match_end; })
            game.unit_array_end =
                row.match_end.buffer < 0 ? 0 : base + static_cast<uint32_t>(row.match_end.offset);
        if constexpr (requires { row.match_last; })
            game.players[2].units_end = base + static_cast<uint32_t>(row.match_last.offset);
        game.hot_index = row.match_count;
        game.order_mode = 2;
        game.command_flags = 0x47;
        definitions[0].trait_flags = row.defs_traits;
        for (uint16_t slot = 0; slot < 5; ++slot) {
            auto& unit = units[slot];
            unit.type_index = slot == 4 ? 31 : 511;
            unit.slot_index = slot;
            unit.squad_index = slot > 1 ? 77 : 8;
            unit.def = slot == 2 ? 0 : 1;
            unit.seat_byte = 2;
        }
        if constexpr (requires { row.list_ids; })
            std::memcpy(visible, row.list_ids, sizeof(visible));
        if constexpr (requires { row.pool_slot4; })
            units[4].slot_index = row.pool_slot4;
        units[0].flags = 0x10000f0;
        units[1].flags = row.pool_flags1;
        units[2].flags = row.pool_flags2;
        units[3].flags = row.pool_flags3;
        units[4].flags = row.pool_flags4;
        units[3].seat_byte = row.pool_seat3;
        units[3].build_remaining = std::bit_cast<float>(row.pool_remain);
        units[3].occupy_follow = row.pool_busy;
        if (row.pool_carrier.buffer >= 0)
            units[3].carrier = base + static_cast<uint32_t>(row.pool_carrier.offset);
        active_pool = units.data();
        desktop.hooks.record_at = [](oa_ref32 address) -> void* {
            return active_pool + (address - base) / 312;
        };
        desktop.hooks.context = this;
        desktop.hooks.refresh_selection = [](void* context) {
            auto& self = *static_cast<SelectionFixture*>(context);
            OA_CHECK(self.game.order_mode == 1);
            OA_CHECK(self.game.command_flags == 7);
            ++self.refreshes;
        };
        expected_game = game;
        expected_units = units;
    }

    ~SelectionFixture() { active_pool = nullptr; }

    KingdomsUnit* pointer(const auto& ref) {
        if (ref.buffer < 0)
            return nullptr;
        OA_CHECK(ref.buffer == 1);
        return &units[static_cast<size_t>(ref.offset) / 312];
    }

    void check_changes(const auto& row, const auto& changes) {
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            OA_CHECK(change.buffer == 0 || change.buffer == 1);
            auto* bytes = change.buffer == 0 ? reinterpret_cast<uint8_t*>(&expected_game)
                                             : reinterpret_cast<uint8_t*>(&expected_units);
            bytes[change.offset] = change.value;
        }
        OA_CHECK(std::memcmp(&game, &expected_game, sizeof(game)) == 0);
        OA_CHECK(std::memcmp(&units, &expected_units, sizeof(units)) == 0);
    }

    void check_display(const auto& row, const auto& changes, const auto& calls, auto refresh) {
        check_changes(row, changes);
        OA_CHECK(refreshes == row.call_count);
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = calls[row.first_call + i];
            OA_CHECK(call.called == refresh);
            OA_CHECK(call.argument_count == 0);
        }
    }
};

#ifndef _WIN32
void check_selection_storage();
#endif

void check_selection() {
    OA_CHECK(selection_type_count == 512);
    {
        SelectionFixture fixture(next_selected_unit_cases[0]);
        fixture.desktop.units = fixture.desktop.units.first(1);
        fixture.game.hover_unit = 1;
        OA_CHECK(hovered_unit(fixture.desktop) == nullptr);
    }
#ifndef _WIN32
    check_selection_storage();
#endif
    for (const auto& row : unit_listed_cases) {
        SelectionFixture f(row);
        const bool listed = unit_listed(f.desktop, *f.pointer(row.subject));
        OA_CHECK(static_cast<uint32_t>(listed) == row.result);
    }
    for (const auto& row : select_roster_cases) {
        SelectionFixture f(row);
        SelectionFixture slots(row);
        slots.desktop.seat_slots = true;
        auto& seat = slots.game.players[slots.game.local_seat];
        const auto index = [&](uint32_t address) {
            return static_cast<uint32_t>(
                (address - slots.game.unit_array_begin) / sizeof(KingdomsUnit)
            );
        };
        seat.units_begin = index(seat.units_begin);
        seat.units_end = index(seat.units_end);
        auto& expected_seat = slots.expected_game.players[slots.game.local_seat];
        expected_seat.units_begin = index(expected_seat.units_begin);
        expected_seat.units_end = index(expected_seat.units_end);
        select_all_units(slots.desktop);
        slots.check_display(
            row, select_roster_changes, select_roster_calls, select_roster_calls_refresh
        );
        select_all_units(f.desktop);
        f.check_display(
            row, select_roster_changes, select_roster_calls, select_roster_calls_refresh
        );
    }
    for (const auto& row : select_matching_types_cases) {
        SelectionFixture f(row);
        select_matching_types(f.desktop, row.shown != 0);
        f.check_display(
            row,
            select_matching_types_changes,
            select_matching_types_calls,
            select_matching_types_calls_refresh
        );
    }
    for (const auto& row : select_type_mask_cases) {
        SelectionFixture f(row);
        std::array<uint32_t, 16> mask{};
        mask[0] = row.bits_first;
        mask[15] = row.bits_last;
        const auto before = mask;
        select_type_mask(f.desktop, mask, row.additive != 0, row.shown != 0);
        OA_CHECK(mask == before);
        f.check_display(
            row, select_type_mask_changes, select_type_mask_calls, select_type_mask_calls_refresh
        );
    }
    for (const auto& row : select_visible_units_cases) {
        SelectionFixture f(row);
        select_visible_units(f.desktop, row.additive != 0);
        f.check_display(
            row,
            select_visible_units_changes,
            select_visible_units_calls,
            select_visible_units_calls_refresh
        );
    }
    for (const auto& row : clear_cycle_marks_cases) {
        SelectionFixture f(row);
        clear_cycle_marks(f.desktop);
        f.check_changes(row, clear_cycle_marks_changes);
    }
    for (const auto& row : next_selected_unit_cases) {
        SelectionFixture f(row);
        OA_CHECK(
            next_selected_unit(
                f.desktop, row.match_first_id, 4, f.pointer(row.start), row.backward != 0
            ) == f.pointer(row.result)
        );
    }
    for (const auto& row : mark_visible_cases) {
        SelectionFixture f(row);
        mark_visible(f.desktop);
        f.check_changes(row, mark_visible_changes);
    }
    for (const auto& row : count_selected_cases) {
        SelectionFixture f(row);
        OA_CHECK(count_selected(f.desktop) == row.result);
    }
    for (const auto& row : recall_squad_cases) {
        SelectionFixture f(row);
        const bool recalled = recall_squad(f.desktop, row.squad, row.additive != 0);
        OA_CHECK(static_cast<uint32_t>(recalled) == row.result);
        f.check_display(row, recall_squad_changes, recall_squad_calls, recall_squad_calls_refresh);
    }
    for (const auto& row : squad_has_builder_cases) {
        SelectionFixture f(row);
        OA_CHECK(static_cast<uint32_t>(squad_has_builder(f.desktop, row.squad)) == row.result);
    }
    for (const auto& row : squad_has_armed_unit_cases) {
        SelectionFixture f(row);
        OA_CHECK(static_cast<uint32_t>(squad_has_armed_unit(f.desktop, row.squad)) == row.result);
    }
}

#ifndef _WIN32
/// Checks the match owner's bounds contract separately from legal selections.
void check_selection_storage() {
    enum class Fault { seat, pool, definitions };
    for (const auto fault : {Fault::seat, Fault::pool, Fault::definitions}) {
        int channel[2];
        if (pipe(channel) != 0) {
            OA_CHECK(false);
            return;
        }
        const auto child = fork();
        if (!child) {
            close(channel[0]);
            if (dup2(channel[1], STDERR_FILENO) < 0)
                _exit(1);
            close(channel[1]);
            SelectionFixture fixture(squad_has_builder_cases[0]);
            if (fault == Fault::seat) {
                fixture.game.local_seat = 11;
                (void)count_selected(fixture.desktop);
            } else if (fault == Fault::pool) {
                fixture.desktop.units = fixture.desktop.units.first(4);
                (void)count_selected(fixture.desktop);
            } else {
                fixture.desktop.definitions = fixture.desktop.definitions.first(1);
                fixture.units[2].def = 1;
                (void)squad_has_builder(fixture.desktop, 77);
            }
            _exit(1);
        }
        close(channel[1]);
        std::string diagnostic;
        char part[128];
        for (;;) {
            const auto length = read(channel[0], part, sizeof part);
            if (length <= 0)
                break;
            diagnostic.append(part, static_cast<size_t>(length));
        }
        close(channel[0]);
        OA_CHECK(child > 0);
        if (child > 0) {
            const char* expected = fault == Fault::seat   ? "not implemented: local seat"
                                   : fault == Fault::pool ? "not implemented: local unit range"
                                                          : "not implemented: unit definition";
            OA_CHECK(diagnostic.find(expected) != std::string::npos);
            int status = 0;
            OA_CHECK(waitpid(child, &status, 0) == child);
            OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        }
    }
}
#endif

} // namespace

int main() {
    OA_CHECK(oa::kingdoms::ui::hud::not_implemented_desktop().empty());
    check_desktop();
    check_build_press();
    check_cleanup();
    check_viewport();
    check_selection();
    check_carry_selection();
    return oa::test::check_exit_status();
}
