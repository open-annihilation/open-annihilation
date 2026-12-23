// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Moving text, popup construction, console painting and pane state, with the cases recorded
// from the original program.
#include "oa/kingdoms/ui/gui/chat_popup.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <span>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// clang-format off
// Reference cases, generated: set xhgknrxhmt, 3 cases. Do not edit by hand.
enum AdvanceLinesBuffer : int8_t { advance_lines_display, advance_lines_nodes, advance_lines_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AdvanceLinesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AdvanceLinesCase {
    AdvanceLinesRef self{};
    /// Bit pattern.
    uint32_t elapsed{};
    uint8_t display_enabled{};
    AdvanceLinesRef display_head{};
    AdvanceLinesRef nodes_head_next{};
    AdvanceLinesRef nodes_head_line{};
    AdvanceLinesRef nodes_one_next{};
    AdvanceLinesRef nodes_one_line{};
    int32_t line_mode{};
    /// Bit pattern.
    uint32_t line_remaining{};
    /// Bit pattern.
    uint32_t line_delay{};
    /// Bit pattern.
    uint32_t line_x{};
    /// Bit pattern.
    uint32_t line_y{};
    /// Bit pattern.
    uint32_t line_step_x{};
    /// Bit pattern.
    uint32_t line_step_y{};
    /// Index into advance_lines_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr AdvanceLinesCase advance_lines_cases[] = {
    {{advance_lines_display, 0}, 0x3f800000u, 1u, {advance_lines_nodes, 0}, {advance_lines_nodes, 12}, {-1, 0}, {advance_lines_nodes, 0}, {advance_lines_line, 0}, 1, 0x40a00000u, 0x00000000u, 0x7fc00000u, 0x7fc00000u, 0x40000000u, 0x40000000u, 0, 5},
    {{advance_lines_display, 0}, 0x3f800000u, 1u, {advance_lines_nodes, 0}, {advance_lines_nodes, 12}, {-1, 0}, {advance_lines_nodes, 0}, {advance_lines_line, 0}, 1, 0x40a00000u, 0x00000000u, 0xc4160000u, 0x446d8000u, 0x00000000u, 0x00000000u, 5, 3},
    {{advance_lines_display, 0}, 0x3f800000u, 1u, {advance_lines_nodes, 0}, {advance_lines_nodes, 12}, {-1, 0}, {advance_lines_nodes, 0}, {advance_lines_line, 0}, 1, 0x7fc00000u, 0x00000000u, 0x41200000u, 0x41200000u, 0x40400000u, 0x40800000u, 8, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AdvanceLinesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AdvanceLinesChange advance_lines_changes[] = {
    {advance_lines_line, 22, 0x80},
    {advance_lines_line, 30, 0x61},
    {advance_lines_line, 31, 0x44},
    {advance_lines_line, 34, 0x61},
    {advance_lines_line, 35, 0x44},
    {advance_lines_line, 22, 0x80},
    {advance_lines_line, 30, 0xfa},
    {advance_lines_line, 31, 0xc3},
};
// End of reference cases xhgknrxhmt.
// clang-format on

// clang-format off
// Reference cases, generated: set kvtzkgmrhz, 4 cases. Do not edit by hand.
enum DrawLinesBuffer : int8_t { draw_lines_display, draw_lines_nodes, draw_lines_line, draw_lines_controls, draw_lines_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawLinesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawLinesCase {
    DrawLinesRef self{};
    /// Bit pattern.
    uint32_t elapsed{};
    uint8_t display_enabled{};
    DrawLinesRef display_first{};
    DrawLinesRef display_second{};
    DrawLinesRef display_third{};
    DrawLinesRef display_head{};
    DrawLinesRef nodes_head_next{};
    DrawLinesRef nodes_head_line{};
    DrawLinesRef nodes_one_next{};
    DrawLinesRef nodes_one_line{};
    int32_t line_mode{};
    /// Bit pattern.
    uint32_t line_remaining{};
    /// Bit pattern.
    uint32_t line_delay{};
    /// Bit pattern.
    uint32_t line_x{};
    /// Bit pattern.
    uint32_t line_y{};
    /// Bit pattern.
    uint32_t line_step_x{};
    /// Bit pattern.
    uint32_t line_step_y{};
    DrawLinesRef controls_calls0{};
    int32_t controls_width0{};
    DrawLinesRef controls_calls1{};
    int32_t controls_width1{};
    DrawLinesRef controls_calls2{};
    int32_t controls_width2{};
    DrawLinesRef table_draw{};
    /// Index into draw_lines_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into draw_lines_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DrawLinesCase draw_lines_cases[] = {
    {{draw_lines_display, 0}, 0x44614000u, 1u, {draw_lines_controls, 0}, {draw_lines_controls, 64}, {draw_lines_controls, 128}, {draw_lines_nodes, 0}, {draw_lines_nodes, 12}, {-1, 0}, {draw_lines_nodes, 0}, {draw_lines_line, 0}, 1, 0x40200000u, 0x40c80000u, 0xc2840000u, 0x635c00ceu, 0xc0308e6bu, 0x40732f7fu, {draw_lines_table, 0}, 300, {draw_lines_table, 0}, 111, {draw_lines_table, 0}, 222, {-1, 12508944}, 0, 10, 0, 4},
    {{draw_lines_display, 0}, 0x3f400000u, 1u, {draw_lines_controls, 0}, {draw_lines_controls, 64}, {draw_lines_controls, 128}, {draw_lines_nodes, 0}, {draw_lines_nodes, 12}, {-1, 0}, {draw_lines_nodes, 0}, {draw_lines_line, 0}, 4, 0x40878f7bu, 0x42c80000u, 0xc31a0000u, 0xc2b00000u, 0x3f800000u, 0x40c00000u, {draw_lines_table, 0}, 801, {draw_lines_table, 0}, 111, {draw_lines_table, 0}, 222, {-1, 12508944}, 10, 5, 4, 4},
    {{draw_lines_display, 0}, 0x00000000u, 1u, {draw_lines_controls, 0}, {draw_lines_controls, 64}, {draw_lines_controls, 128}, {draw_lines_nodes, 0}, {draw_lines_nodes, 12}, {-1, 0}, {draw_lines_nodes, 0}, {draw_lines_line, 0}, 1, 0x40a00000u, 0x00000000u, 0x442f0000u, 0x41a00000u, 0x00000000u, 0x00000000u, {draw_lines_table, 0}, 100, {draw_lines_table, 0}, 111, {draw_lines_table, 0}, 222, {-1, 12508944}, 15, 0, 8, 7},
    {{draw_lines_display, 0}, 0x00000000u, 1u, {draw_lines_controls, 0}, {draw_lines_controls, 64}, {draw_lines_controls, 128}, {draw_lines_nodes, 0}, {draw_lines_nodes, 12}, {-1, 0}, {draw_lines_nodes, 0}, {draw_lines_line, 0}, 1, 0x40a00000u, 0x00000000u, 0x442f0000u, 0x41a00000u, 0x00000000u, 0x00000000u, {draw_lines_table, 0}, 101, {draw_lines_table, 0}, 111, {draw_lines_table, 0}, 222, {-1, 12508944}, 15, 0, 15, 9},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawLinesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawLinesChange draw_lines_changes[] = {
    {draw_lines_line, 22, 0x00},
    {draw_lines_line, 23, 0x00},
    {draw_lines_line, 26, 0x00},
    {draw_lines_line, 27, 0x00},
    {draw_lines_line, 28, 0x73},
    {draw_lines_line, 29, 0x84},
    {draw_lines_line, 30, 0x89},
    {draw_lines_line, 32, 0x00},
    {draw_lines_line, 34, 0x61},
    {draw_lines_line, 35, 0x44},
    {draw_lines_line, 20, 0xf6},
    {draw_lines_line, 21, 0x1e},
    {draw_lines_line, 22, 0x5f},
    {draw_lines_line, 25, 0x80},
    {draw_lines_line, 26, 0xc6},
};
enum DrawLinesCalled : uint8_t { draw_lines_calls_lock, draw_lines_calls_enter, draw_lines_calls_leave, draw_lines_calls_desktop_width, draw_lines_calls_set_width, draw_lines_calls_move, draw_lines_calls_draw };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawLinesCall {
    DrawLinesCalled called{};
    uint8_t argument_count{};
    DrawLinesRef arguments[3]{};
    DrawLinesRef result{};
};
inline constexpr DrawLinesCall draw_lines_calls[] = {
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_desktop_width, 0, {}, {-1, 800}},
    {draw_lines_calls_move, 3, {{draw_lines_controls, 0}, {-1, 700}, {-1, 20}}, {-1, 0}},
    {draw_lines_calls_draw, 1, {{draw_lines_controls, 0}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {draw_lines_calls_desktop_width, 0, {}, {-1, 800}},
    {draw_lines_calls_desktop_width, 0, {}, {-1, 800}},
    {draw_lines_calls_set_width, 2, {{draw_lines_controls, 0}, {-1, 100}}, {-1, 0}},
    {draw_lines_calls_move, 3, {{draw_lines_controls, 0}, {-1, 700}, {-1, 20}}, {-1, 0}},
    {draw_lines_calls_draw, 1, {{draw_lines_controls, 0}}, {-1, 0}},
    {draw_lines_calls_lock, 0, {}, {-1, 41}},
    {draw_lines_calls_leave, 1, {{-1, 41}}, {-1, 0}},
};
// End of reference cases kvtzkgmrhz.
// clang-format on

// clang-format off
// Reference cases, generated: set mhhttnwvgx, 2 cases. Do not edit by hand.
enum PaneStateBuffer : int8_t { pane_state_pane, pane_state_control };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PaneStateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PaneStateCase {
    PaneStateRef self{};
    PaneStateRef pane_control{};
    int32_t control_state{};
    int32_t control_states{};
    /// Index into pane_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PaneStateCase pane_state_cases[] = {
    {{pane_state_pane, 0}, {pane_state_control, 0}, 2, 1, 0, 0},
    {{pane_state_pane, 0}, {pane_state_control, 0}, 1, 100, 0, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PaneStateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PaneStateChange pane_state_changes[] = {
    {pane_state_control, 60, 0x02},
};
// End of reference cases mhhttnwvgx.
// clang-format on

// clang-format off
// Reference cases, generated: set wpsgprnhxq, 5 cases. Do not edit by hand.
enum HelpPopupBuffer : int8_t { help_popup_popup, help_popup_words, help_popup_heap, help_popup_renderer, help_popup_rtable };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HelpPopupRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HelpPopupCase {
    HelpPopupRef self{};
    HelpPopupRef text{};
    int32_t x{};
    int32_t y{};
    uint32_t width{};
    uint8_t forward{};
    uint8_t timed{};
    HelpPopupRef renderer_calls{};
    HelpPopupRef rtable_property{};
    HelpPopupRef rtable_surface{};
    HelpPopupRef result{};
    /// Index into help_popup_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into help_popup_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HelpPopupCase help_popup_cases[] = {
    {{help_popup_popup, 0}, {help_popup_words, 0}, 3215, 716, 266u, 199u, 1u, {help_popup_rtable, 0}, {-1, 11658256}, {-1, 12542224}, {help_popup_popup, 0}, 0, 173, 0, 36},
    {{help_popup_popup, 0}, {help_popup_words, 0}, 100, 200, 670u, 199u, 0u, {help_popup_rtable, 0}, {-1, 11658256}, {-1, 12542224}, {help_popup_popup, 0}, 173, 191, 36, 36},
    {{help_popup_popup, 0}, {help_popup_words, 0}, 100, 50, 200u, 199u, 0u, {help_popup_rtable, 0}, {-1, 11658256}, {-1, 12542224}, {help_popup_popup, 0}, 364, 191, 72, 36},
    {{help_popup_popup, 0}, {help_popup_words, 0}, 100, 51, 200u, 199u, 0u, {help_popup_rtable, 0}, {-1, 11658256}, {-1, 12542224}, {help_popup_popup, 0}, 555, 191, 108, 36},
    {{help_popup_popup, 0}, {help_popup_words, 0}, 400, 200, 19u, 199u, 1u, {help_popup_rtable, 0}, {-1, 11658256}, {-1, 12542224}, {help_popup_popup, 0}, 746, 191, 144, 36},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HelpPopupChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HelpPopupChange help_popup_changes[] = {
    {help_popup_popup, 0, 0x10},
    {help_popup_popup, 1, 0xd4},
    {help_popup_popup, 2, 0x91},
    {help_popup_popup, 3, 0x00},
    {help_popup_popup, 4, 0x8f},
    {help_popup_popup, 5, 0x0c},
    {help_popup_popup, 6, 0x00},
    {help_popup_popup, 7, 0x00},
    {help_popup_popup, 8, 0xcc},
    {help_popup_popup, 9, 0x02},
    {help_popup_popup, 10, 0x00},
    {help_popup_popup, 11, 0x00},
    {help_popup_popup, 161, 0x01},
    {help_popup_popup, 162, 0x00},
    {help_popup_popup, 163, 0x13},
    {help_popup_popup, 164, 0x00},
    {help_popup_popup, 165, 0x38},
    {help_popup_popup, 166, 0x51},
    {help_popup_popup, 167, 0x00},
    {help_popup_popup, 168, 0x00},
    {help_popup_popup, 169, 0x00},
    {help_popup_popup, 170, 0x51},
    {help_popup_popup, 171, 0x00},
    {help_popup_popup, 172, 0x00},
    {help_popup_popup, 173, 0x00},
    {help_popup_popup, 174, 0x00},
    {help_popup_popup, 175, 0x00},
    {help_popup_popup, 176, 0x00},
    {help_popup_popup, 177, 0x00},
    {help_popup_popup, 178, 0x00},
    {help_popup_popup, 179, 0x00},
    {help_popup_popup, 180, 0x00},
    {help_popup_popup, 181, 0x00},
    {help_popup_popup, 182, 0x00},
    {help_popup_popup, 183, 0x00},
    {help_popup_popup, 184, 0x00},
    {help_popup_popup, 185, 0x00},
    {help_popup_popup, 186, 0x00},
    {help_popup_popup, 187, 0x00},
    {help_popup_popup, 188, 0x80},
    {help_popup_popup, 189, 0x3f},
    {help_popup_popup, 190, 0xff},
    {help_popup_popup, 191, 0xff},
    {help_popup_popup, 192, 0xff},
    {help_popup_popup, 193, 0xff},
    {help_popup_popup, 198, 0x00},
    {help_popup_popup, 199, 0x00},
    {help_popup_popup, 200, 0x00},
    {help_popup_popup, 201, 0x00},
    {help_popup_popup, 202, 0x00},
    {help_popup_popup, 203, 0x00},
    {help_popup_popup, 204, 0x00},
    {help_popup_popup, 205, 0x00},
    {help_popup_popup, 206, 0x00},
    {help_popup_popup, 207, 0x00},
    {help_popup_popup, 208, 0x80},
    {help_popup_popup, 209, 0x3f},
    {help_popup_popup, 210, 0x00},
    {help_popup_popup, 211, 0x00},
    {help_popup_popup, 212, 0x00},
    {help_popup_popup, 213, 0x00},
    {help_popup_popup, 214, 0x00},
    {help_popup_popup, 215, 0x00},
    {help_popup_popup, 216, 0x00},
    {help_popup_popup, 217, 0x00},
    {help_popup_popup, 218, 0x00},
    {help_popup_popup, 219, 0x00},
    {help_popup_popup, 220, 0x80},
    {help_popup_popup, 221, 0x3f},
    {help_popup_popup, 222, 0xff},
    {help_popup_popup, 223, 0xff},
    {help_popup_popup, 224, 0xff},
    {help_popup_popup, 225, 0xff},
    {help_popup_popup, 230, 0x00},
    {help_popup_popup, 231, 0x00},
    {help_popup_popup, 232, 0x80},
    {help_popup_popup, 233, 0x3f},
    {help_popup_popup, 234, 0x00},
    {help_popup_popup, 235, 0x00},
    {help_popup_popup, 236, 0x00},
    {help_popup_popup, 237, 0x00},
    {help_popup_popup, 238, 0x00},
    {help_popup_popup, 239, 0x00},
    {help_popup_popup, 240, 0x80},
    {help_popup_popup, 241, 0x3f},
    {help_popup_popup, 242, 0x00},
    {help_popup_popup, 243, 0x00},
    {help_popup_popup, 244, 0x80},
    {help_popup_popup, 245, 0x3f},
    {help_popup_popup, 246, 0x00},
    {help_popup_popup, 247, 0x00},
    {help_popup_popup, 248, 0x00},
    {help_popup_popup, 249, 0x00},
    {help_popup_popup, 250, 0x00},
    {help_popup_popup, 251, 0x00},
    {help_popup_popup, 252, 0x80},
    {help_popup_popup, 253, 0x3f},
    {help_popup_popup, 254, 0xff},
    {help_popup_popup, 255, 0xff},
    {help_popup_popup, 256, 0xff},
    {help_popup_popup, 257, 0xff},
    {help_popup_popup, 262, 0x00},
    {help_popup_popup, 263, 0x00},
    {help_popup_popup, 264, 0x80},
    {help_popup_popup, 265, 0x3f},
    {help_popup_popup, 266, 0x00},
    {help_popup_popup, 267, 0x00},
    {help_popup_popup, 268, 0x80},
    {help_popup_popup, 269, 0x3f},
    {help_popup_popup, 270, 0x00},
    {help_popup_popup, 271, 0x00},
    {help_popup_popup, 272, 0x00},
    {help_popup_popup, 273, 0x00},
    {help_popup_popup, 274, 0x00},
    {help_popup_popup, 275, 0x00},
    {help_popup_popup, 276, 0x80},
    {help_popup_popup, 277, 0x3f},
    {help_popup_popup, 278, 0x00},
    {help_popup_popup, 279, 0x00},
    {help_popup_popup, 280, 0x00},
    {help_popup_popup, 281, 0x00},
    {help_popup_popup, 282, 0x00},
    {help_popup_popup, 283, 0x00},
    {help_popup_popup, 284, 0x80},
    {help_popup_popup, 285, 0x3f},
    {help_popup_popup, 286, 0xff},
    {help_popup_popup, 287, 0xff},
    {help_popup_popup, 288, 0xff},
    {help_popup_popup, 289, 0xff},
    {help_popup_popup, 294, 0x00},
    {help_popup_popup, 295, 0x00},
    {help_popup_popup, 296, 0x00},
    {help_popup_popup, 297, 0x00},
    {help_popup_popup, 298, 0x00},
    {help_popup_popup, 299, 0x00},
    {help_popup_popup, 300, 0x80},
    {help_popup_popup, 301, 0x3f},
    {help_popup_popup, 302, 0xc7},
    {help_popup_popup, 303, 0x00},
    {help_popup_popup, 304, 0x64},
    {help_popup_popup, 305, 0x00},
    {help_popup_popup, 306, 0x00},
    {help_popup_popup, 307, 0x00},
    {help_popup_popup, 308, 0x01},
    {help_popup_popup, 309, 0x00},
    {help_popup_popup, 310, 0x00},
    {help_popup_popup, 311, 0x00},
    {help_popup_popup, 312, 0x8f},
    {help_popup_popup, 313, 0x0c},
    {help_popup_popup, 314, 0x00},
    {help_popup_popup, 315, 0x00},
    {help_popup_popup, 316, 0xcc},
    {help_popup_popup, 317, 0x02},
    {help_popup_popup, 318, 0x00},
    {help_popup_popup, 319, 0x00},
    {help_popup_popup, 320, 0x0a},
    {help_popup_popup, 321, 0x0c},
    {help_popup_popup, 322, 0x00},
    {help_popup_popup, 323, 0x00},
    {help_popup_popup, 324, 0x0d},
    {help_popup_popup, 325, 0x02},
    {help_popup_popup, 326, 0x00},
    {help_popup_popup, 327, 0x00},
    {help_popup_popup, 328, 0x00},
    {help_popup_popup, 329, 0x00},
    {help_popup_popup, 330, 0x80},
    {help_popup_popup, 331, 0x3f},
    {help_popup_popup, 332, 0x00},
    {help_popup_popup, 333, 0x00},
    {help_popup_popup, 334, 0x80},
    {help_popup_popup, 335, 0x3f},
    {help_popup_heap, 125, 0x15},
    {help_popup_heap, 151, 0x01},
    {help_popup_popup, 0, 0x10},
    {help_popup_popup, 1, 0xd4},
    {help_popup_popup, 2, 0x91},
    {help_popup_popup, 3, 0x00},
    {help_popup_popup, 4, 0x64},
    {help_popup_popup, 5, 0x00},
    {help_popup_popup, 6, 0x00},
    {help_popup_popup, 7, 0x00},
    {help_popup_popup, 8, 0xc8},
    {help_popup_popup, 9, 0x00},
    {help_popup_popup, 10, 0x00},
    {help_popup_popup, 11, 0x00},
    {help_popup_popup, 161, 0x01},
    {help_popup_popup, 162, 0x00},
    {help_popup_popup, 163, 0x13},
    {help_popup_popup, 164, 0x00},
    {help_popup_popup, 165, 0x38},
    {help_popup_popup, 166, 0x51},
    {help_popup_popup, 167, 0x00},
    {help_popup_popup, 168, 0x00},
    {help_popup_popup, 169, 0x00},
    {help_popup_popup, 170, 0x51},
    {help_popup_popup, 171, 0x00},
    {help_popup_popup, 172, 0x00},
    {help_popup_popup, 173, 0x00},
    {help_popup_popup, 174, 0x00},
    {help_popup_popup, 175, 0x00},
    {help_popup_popup, 176, 0x00},
    {help_popup_popup, 177, 0x00},
    {help_popup_popup, 178, 0x00},
    {help_popup_popup, 179, 0x00},
    {help_popup_popup, 180, 0x00},
    {help_popup_popup, 181, 0x00},
    {help_popup_popup, 182, 0x00},
    {help_popup_popup, 183, 0x00},
    {help_popup_popup, 184, 0x00},
    {help_popup_popup, 185, 0x00},
    {help_popup_popup, 186, 0x00},
    {help_popup_popup, 187, 0x00},
    {help_popup_popup, 188, 0x80},
    {help_popup_popup, 189, 0x3f},
    {help_popup_popup, 190, 0xff},
    {help_popup_popup, 191, 0xff},
    {help_popup_popup, 192, 0xff},
    {help_popup_popup, 193, 0xff},
    {help_popup_popup, 198, 0x00},
    {help_popup_popup, 199, 0x00},
    {help_popup_popup, 200, 0x00},
    {help_popup_popup, 201, 0x00},
    {help_popup_popup, 202, 0x00},
    {help_popup_popup, 203, 0x00},
    {help_popup_popup, 204, 0x00},
    {help_popup_popup, 205, 0x00},
    {help_popup_popup, 206, 0x00},
    {help_popup_popup, 207, 0x00},
    {help_popup_popup, 208, 0x80},
    {help_popup_popup, 209, 0x3f},
    {help_popup_popup, 210, 0x00},
    {help_popup_popup, 211, 0x00},
    {help_popup_popup, 212, 0x00},
    {help_popup_popup, 213, 0x00},
    {help_popup_popup, 214, 0x00},
    {help_popup_popup, 215, 0x00},
    {help_popup_popup, 216, 0x00},
    {help_popup_popup, 217, 0x00},
    {help_popup_popup, 218, 0x00},
    {help_popup_popup, 219, 0x00},
    {help_popup_popup, 220, 0x80},
    {help_popup_popup, 221, 0x3f},
    {help_popup_popup, 222, 0xff},
    {help_popup_popup, 223, 0xff},
    {help_popup_popup, 224, 0xff},
    {help_popup_popup, 225, 0xff},
    {help_popup_popup, 230, 0x00},
    {help_popup_popup, 231, 0x00},
    {help_popup_popup, 232, 0x80},
    {help_popup_popup, 233, 0x3f},
    {help_popup_popup, 234, 0x00},
    {help_popup_popup, 235, 0x00},
    {help_popup_popup, 236, 0x00},
    {help_popup_popup, 237, 0x00},
    {help_popup_popup, 238, 0x00},
    {help_popup_popup, 239, 0x00},
    {help_popup_popup, 240, 0x80},
    {help_popup_popup, 241, 0x3f},
    {help_popup_popup, 242, 0x00},
    {help_popup_popup, 243, 0x00},
    {help_popup_popup, 244, 0x80},
    {help_popup_popup, 245, 0x3f},
    {help_popup_popup, 246, 0x00},
    {help_popup_popup, 247, 0x00},
    {help_popup_popup, 248, 0x00},
    {help_popup_popup, 249, 0x00},
    {help_popup_popup, 250, 0x00},
    {help_popup_popup, 251, 0x00},
    {help_popup_popup, 252, 0x80},
    {help_popup_popup, 253, 0x3f},
    {help_popup_popup, 254, 0xff},
    {help_popup_popup, 255, 0xff},
    {help_popup_popup, 256, 0xff},
    {help_popup_popup, 257, 0xff},
    {help_popup_popup, 262, 0x00},
    {help_popup_popup, 263, 0x00},
    {help_popup_popup, 264, 0x80},
    {help_popup_popup, 265, 0x3f},
    {help_popup_popup, 266, 0x00},
    {help_popup_popup, 267, 0x00},
    {help_popup_popup, 268, 0x80},
    {help_popup_popup, 269, 0x3f},
    {help_popup_popup, 270, 0x00},
    {help_popup_popup, 271, 0x00},
    {help_popup_popup, 272, 0x00},
    {help_popup_popup, 273, 0x00},
    {help_popup_popup, 274, 0x00},
    {help_popup_popup, 275, 0x00},
    {help_popup_popup, 276, 0x80},
    {help_popup_popup, 277, 0x3f},
    {help_popup_popup, 278, 0x00},
    {help_popup_popup, 279, 0x00},
    {help_popup_popup, 280, 0x00},
    {help_popup_popup, 281, 0x00},
    {help_popup_popup, 282, 0x00},
    {help_popup_popup, 283, 0x00},
    {help_popup_popup, 284, 0x80},
    {help_popup_popup, 285, 0x3f},
    {help_popup_popup, 286, 0xff},
    {help_popup_popup, 287, 0xff},
    {help_popup_popup, 288, 0xff},
    {help_popup_popup, 289, 0xff},
    {help_popup_popup, 294, 0x00},
    {help_popup_popup, 295, 0x00},
    {help_popup_popup, 296, 0x00},
    {help_popup_popup, 297, 0x00},
    {help_popup_popup, 298, 0x00},
    {help_popup_popup, 299, 0x00},
    {help_popup_popup, 300, 0x80},
    {help_popup_popup, 301, 0x3f},
    {help_popup_popup, 302, 0xc7},
    {help_popup_popup, 303, 0x00},
    {help_popup_popup, 304, 0x00},
    {help_popup_popup, 305, 0x00},
    {help_popup_popup, 306, 0x00},
    {help_popup_popup, 307, 0x00},
    {help_popup_popup, 308, 0x01},
    {help_popup_popup, 309, 0x00},
    {help_popup_popup, 310, 0x00},
    {help_popup_popup, 311, 0x00},
    {help_popup_popup, 312, 0x64},
    {help_popup_popup, 313, 0x00},
    {help_popup_popup, 314, 0x00},
    {help_popup_popup, 315, 0x00},
    {help_popup_popup, 316, 0xc8},
    {help_popup_popup, 317, 0x00},
    {help_popup_popup, 318, 0x00},
    {help_popup_popup, 319, 0x00},
    {help_popup_popup, 320, 0xa8},
    {help_popup_popup, 321, 0xfd},
    {help_popup_popup, 322, 0xff},
    {help_popup_popup, 323, 0xff},
    {help_popup_popup, 324, 0x96},
    {help_popup_popup, 325, 0x00},
    {help_popup_popup, 326, 0x00},
    {help_popup_popup, 327, 0x00},
    {help_popup_popup, 328, 0x00},
    {help_popup_popup, 329, 0x00},
    {help_popup_popup, 330, 0x00},
    {help_popup_popup, 331, 0x00},
    {help_popup_popup, 332, 0x00},
    {help_popup_popup, 333, 0x00},
    {help_popup_popup, 334, 0x00},
    {help_popup_popup, 335, 0x00},
    {help_popup_heap, 0, 0x48},
    {help_popup_heap, 1, 0xb1},
    {help_popup_heap, 2, 0x48},
    {help_popup_heap, 3, 0xb1},
    {help_popup_heap, 4, 0x48},
    {help_popup_heap, 5, 0xb1},
    {help_popup_heap, 6, 0x48},
    {help_popup_heap, 7, 0xb1},
    {help_popup_heap, 8, 0x48},
    {help_popup_heap, 9, 0xb1},
    {help_popup_heap, 10, 0x48},
    {help_popup_heap, 11, 0xb1},
    {help_popup_heap, 12, 0x48},
    {help_popup_heap, 13, 0xb1},
    {help_popup_heap, 14, 0x48},
    {help_popup_heap, 15, 0xb1},
    {help_popup_heap, 16, 0x48},
    {help_popup_heap, 17, 0xb1},
    {help_popup_heap, 125, 0x03},
    {help_popup_heap, 151, 0x01},
    {help_popup_popup, 0, 0x10},
    {help_popup_popup, 1, 0xd4},
    {help_popup_popup, 2, 0x91},
    {help_popup_popup, 3, 0x00},
    {help_popup_popup, 4, 0x64},
    {help_popup_popup, 5, 0x00},
    {help_popup_popup, 6, 0x00},
    {help_popup_popup, 7, 0x00},
    {help_popup_popup, 8, 0x32},
    {help_popup_popup, 9, 0x00},
    {help_popup_popup, 10, 0x00},
    {help_popup_popup, 11, 0x00},
    {help_popup_popup, 161, 0x01},
    {help_popup_popup, 162, 0x00},
    {help_popup_popup, 163, 0x13},
    {help_popup_popup, 164, 0x00},
    {help_popup_popup, 165, 0x38},
    {help_popup_popup, 166, 0x51},
    {help_popup_popup, 167, 0x00},
    {help_popup_popup, 168, 0x00},
    {help_popup_popup, 169, 0x00},
    {help_popup_popup, 170, 0x51},
    {help_popup_popup, 171, 0x00},
    {help_popup_popup, 172, 0x00},
    {help_popup_popup, 173, 0x00},
    {help_popup_popup, 174, 0x00},
    {help_popup_popup, 175, 0x00},
    {help_popup_popup, 176, 0x00},
    {help_popup_popup, 177, 0x00},
    {help_popup_popup, 178, 0x00},
    {help_popup_popup, 179, 0x00},
    {help_popup_popup, 180, 0x00},
    {help_popup_popup, 181, 0x00},
    {help_popup_popup, 182, 0x00},
    {help_popup_popup, 183, 0x00},
    {help_popup_popup, 184, 0x00},
    {help_popup_popup, 185, 0x00},
    {help_popup_popup, 186, 0x00},
    {help_popup_popup, 187, 0x00},
    {help_popup_popup, 188, 0x80},
    {help_popup_popup, 189, 0x3f},
    {help_popup_popup, 190, 0xff},
    {help_popup_popup, 191, 0xff},
    {help_popup_popup, 192, 0xff},
    {help_popup_popup, 193, 0xff},
    {help_popup_popup, 198, 0x00},
    {help_popup_popup, 199, 0x00},
    {help_popup_popup, 200, 0x00},
    {help_popup_popup, 201, 0x00},
    {help_popup_popup, 202, 0x00},
    {help_popup_popup, 203, 0x00},
    {help_popup_popup, 204, 0x00},
    {help_popup_popup, 205, 0x00},
    {help_popup_popup, 206, 0x00},
    {help_popup_popup, 207, 0x00},
    {help_popup_popup, 208, 0x80},
    {help_popup_popup, 209, 0x3f},
    {help_popup_popup, 210, 0x00},
    {help_popup_popup, 211, 0x00},
    {help_popup_popup, 212, 0x00},
    {help_popup_popup, 213, 0x00},
    {help_popup_popup, 214, 0x00},
    {help_popup_popup, 215, 0x00},
    {help_popup_popup, 216, 0x00},
    {help_popup_popup, 217, 0x00},
    {help_popup_popup, 218, 0x00},
    {help_popup_popup, 219, 0x00},
    {help_popup_popup, 220, 0x80},
    {help_popup_popup, 221, 0x3f},
    {help_popup_popup, 222, 0xff},
    {help_popup_popup, 223, 0xff},
    {help_popup_popup, 224, 0xff},
    {help_popup_popup, 225, 0xff},
    {help_popup_popup, 230, 0x00},
    {help_popup_popup, 231, 0x00},
    {help_popup_popup, 232, 0x80},
    {help_popup_popup, 233, 0x3f},
    {help_popup_popup, 234, 0x00},
    {help_popup_popup, 235, 0x00},
    {help_popup_popup, 236, 0x00},
    {help_popup_popup, 237, 0x00},
    {help_popup_popup, 238, 0x00},
    {help_popup_popup, 239, 0x00},
    {help_popup_popup, 240, 0x80},
    {help_popup_popup, 241, 0x3f},
    {help_popup_popup, 242, 0x00},
    {help_popup_popup, 243, 0x00},
    {help_popup_popup, 244, 0x80},
    {help_popup_popup, 245, 0x3f},
    {help_popup_popup, 246, 0x00},
    {help_popup_popup, 247, 0x00},
    {help_popup_popup, 248, 0x00},
    {help_popup_popup, 249, 0x00},
    {help_popup_popup, 250, 0x00},
    {help_popup_popup, 251, 0x00},
    {help_popup_popup, 252, 0x80},
    {help_popup_popup, 253, 0x3f},
    {help_popup_popup, 254, 0xff},
    {help_popup_popup, 255, 0xff},
    {help_popup_popup, 256, 0xff},
    {help_popup_popup, 257, 0xff},
    {help_popup_popup, 262, 0x00},
    {help_popup_popup, 263, 0x00},
    {help_popup_popup, 264, 0x80},
    {help_popup_popup, 265, 0x3f},
    {help_popup_popup, 266, 0x00},
    {help_popup_popup, 267, 0x00},
    {help_popup_popup, 268, 0x80},
    {help_popup_popup, 269, 0x3f},
    {help_popup_popup, 270, 0x00},
    {help_popup_popup, 271, 0x00},
    {help_popup_popup, 272, 0x00},
    {help_popup_popup, 273, 0x00},
    {help_popup_popup, 274, 0x00},
    {help_popup_popup, 275, 0x00},
    {help_popup_popup, 276, 0x80},
    {help_popup_popup, 277, 0x3f},
    {help_popup_popup, 278, 0x00},
    {help_popup_popup, 279, 0x00},
    {help_popup_popup, 280, 0x00},
    {help_popup_popup, 281, 0x00},
    {help_popup_popup, 282, 0x00},
    {help_popup_popup, 283, 0x00},
    {help_popup_popup, 284, 0x80},
    {help_popup_popup, 285, 0x3f},
    {help_popup_popup, 286, 0xff},
    {help_popup_popup, 287, 0xff},
    {help_popup_popup, 288, 0xff},
    {help_popup_popup, 289, 0xff},
    {help_popup_popup, 294, 0x00},
    {help_popup_popup, 295, 0x00},
    {help_popup_popup, 296, 0x00},
    {help_popup_popup, 297, 0x00},
    {help_popup_popup, 298, 0x00},
    {help_popup_popup, 299, 0x00},
    {help_popup_popup, 300, 0x80},
    {help_popup_popup, 301, 0x3f},
    {help_popup_popup, 302, 0xc7},
    {help_popup_popup, 303, 0x00},
    {help_popup_popup, 304, 0x00},
    {help_popup_popup, 305, 0x00},
    {help_popup_popup, 306, 0x00},
    {help_popup_popup, 307, 0x00},
    {help_popup_popup, 308, 0x02},
    {help_popup_popup, 309, 0x00},
    {help_popup_popup, 310, 0x00},
    {help_popup_popup, 311, 0x00},
    {help_popup_popup, 312, 0x64},
    {help_popup_popup, 313, 0x00},
    {help_popup_popup, 314, 0x00},
    {help_popup_popup, 315, 0x00},
    {help_popup_popup, 316, 0x32},
    {help_popup_popup, 317, 0x00},
    {help_popup_popup, 318, 0x00},
    {help_popup_popup, 319, 0x00},
    {help_popup_popup, 320, 0x82},
    {help_popup_popup, 321, 0x00},
    {help_popup_popup, 322, 0x00},
    {help_popup_popup, 323, 0x00},
    {help_popup_popup, 324, 0x64},
    {help_popup_popup, 325, 0x00},
    {help_popup_popup, 326, 0x00},
    {help_popup_popup, 327, 0x00},
    {help_popup_popup, 328, 0x00},
    {help_popup_popup, 329, 0x00},
    {help_popup_popup, 330, 0x00},
    {help_popup_popup, 331, 0x00},
    {help_popup_popup, 332, 0x00},
    {help_popup_popup, 333, 0x00},
    {help_popup_popup, 334, 0x00},
    {help_popup_popup, 335, 0x00},
    {help_popup_heap, 0, 0x48},
    {help_popup_heap, 1, 0xb1},
    {help_popup_heap, 2, 0x48},
    {help_popup_heap, 3, 0xb1},
    {help_popup_heap, 4, 0x48},
    {help_popup_heap, 5, 0xb1},
    {help_popup_heap, 6, 0x48},
    {help_popup_heap, 7, 0xb1},
    {help_popup_heap, 8, 0x48},
    {help_popup_heap, 9, 0xb1},
    {help_popup_heap, 10, 0x48},
    {help_popup_heap, 11, 0xb1},
    {help_popup_heap, 12, 0x48},
    {help_popup_heap, 13, 0xb1},
    {help_popup_heap, 14, 0x48},
    {help_popup_heap, 15, 0xb1},
    {help_popup_heap, 16, 0x48},
    {help_popup_heap, 17, 0xb1},
    {help_popup_heap, 125, 0x03},
    {help_popup_heap, 151, 0x01},
    {help_popup_popup, 0, 0x10},
    {help_popup_popup, 1, 0xd4},
    {help_popup_popup, 2, 0x91},
    {help_popup_popup, 3, 0x00},
    {help_popup_popup, 4, 0x64},
    {help_popup_popup, 5, 0x00},
    {help_popup_popup, 6, 0x00},
    {help_popup_popup, 7, 0x00},
    {help_popup_popup, 8, 0x33},
    {help_popup_popup, 9, 0x00},
    {help_popup_popup, 10, 0x00},
    {help_popup_popup, 11, 0x00},
    {help_popup_popup, 161, 0x01},
    {help_popup_popup, 162, 0x00},
    {help_popup_popup, 163, 0x13},
    {help_popup_popup, 164, 0x00},
    {help_popup_popup, 165, 0x38},
    {help_popup_popup, 166, 0x51},
    {help_popup_popup, 167, 0x00},
    {help_popup_popup, 168, 0x00},
    {help_popup_popup, 169, 0x00},
    {help_popup_popup, 170, 0x51},
    {help_popup_popup, 171, 0x00},
    {help_popup_popup, 172, 0x00},
    {help_popup_popup, 173, 0x00},
    {help_popup_popup, 174, 0x00},
    {help_popup_popup, 175, 0x00},
    {help_popup_popup, 176, 0x00},
    {help_popup_popup, 177, 0x00},
    {help_popup_popup, 178, 0x00},
    {help_popup_popup, 179, 0x00},
    {help_popup_popup, 180, 0x00},
    {help_popup_popup, 181, 0x00},
    {help_popup_popup, 182, 0x00},
    {help_popup_popup, 183, 0x00},
    {help_popup_popup, 184, 0x00},
    {help_popup_popup, 185, 0x00},
    {help_popup_popup, 186, 0x00},
    {help_popup_popup, 187, 0x00},
    {help_popup_popup, 188, 0x80},
    {help_popup_popup, 189, 0x3f},
    {help_popup_popup, 190, 0xff},
    {help_popup_popup, 191, 0xff},
    {help_popup_popup, 192, 0xff},
    {help_popup_popup, 193, 0xff},
    {help_popup_popup, 198, 0x00},
    {help_popup_popup, 199, 0x00},
    {help_popup_popup, 200, 0x00},
    {help_popup_popup, 201, 0x00},
    {help_popup_popup, 202, 0x00},
    {help_popup_popup, 203, 0x00},
    {help_popup_popup, 204, 0x00},
    {help_popup_popup, 205, 0x00},
    {help_popup_popup, 206, 0x00},
    {help_popup_popup, 207, 0x00},
    {help_popup_popup, 208, 0x80},
    {help_popup_popup, 209, 0x3f},
    {help_popup_popup, 210, 0x00},
    {help_popup_popup, 211, 0x00},
    {help_popup_popup, 212, 0x00},
    {help_popup_popup, 213, 0x00},
    {help_popup_popup, 214, 0x00},
    {help_popup_popup, 215, 0x00},
    {help_popup_popup, 216, 0x00},
    {help_popup_popup, 217, 0x00},
    {help_popup_popup, 218, 0x00},
    {help_popup_popup, 219, 0x00},
    {help_popup_popup, 220, 0x80},
    {help_popup_popup, 221, 0x3f},
    {help_popup_popup, 222, 0xff},
    {help_popup_popup, 223, 0xff},
    {help_popup_popup, 224, 0xff},
    {help_popup_popup, 225, 0xff},
    {help_popup_popup, 230, 0x00},
    {help_popup_popup, 231, 0x00},
    {help_popup_popup, 232, 0x80},
    {help_popup_popup, 233, 0x3f},
    {help_popup_popup, 234, 0x00},
    {help_popup_popup, 235, 0x00},
    {help_popup_popup, 236, 0x00},
    {help_popup_popup, 237, 0x00},
    {help_popup_popup, 238, 0x00},
    {help_popup_popup, 239, 0x00},
    {help_popup_popup, 240, 0x80},
    {help_popup_popup, 241, 0x3f},
    {help_popup_popup, 242, 0x00},
    {help_popup_popup, 243, 0x00},
    {help_popup_popup, 244, 0x80},
    {help_popup_popup, 245, 0x3f},
    {help_popup_popup, 246, 0x00},
    {help_popup_popup, 247, 0x00},
    {help_popup_popup, 248, 0x00},
    {help_popup_popup, 249, 0x00},
    {help_popup_popup, 250, 0x00},
    {help_popup_popup, 251, 0x00},
    {help_popup_popup, 252, 0x80},
    {help_popup_popup, 253, 0x3f},
    {help_popup_popup, 254, 0xff},
    {help_popup_popup, 255, 0xff},
    {help_popup_popup, 256, 0xff},
    {help_popup_popup, 257, 0xff},
    {help_popup_popup, 262, 0x00},
    {help_popup_popup, 263, 0x00},
    {help_popup_popup, 264, 0x80},
    {help_popup_popup, 265, 0x3f},
    {help_popup_popup, 266, 0x00},
    {help_popup_popup, 267, 0x00},
    {help_popup_popup, 268, 0x80},
    {help_popup_popup, 269, 0x3f},
    {help_popup_popup, 270, 0x00},
    {help_popup_popup, 271, 0x00},
    {help_popup_popup, 272, 0x00},
    {help_popup_popup, 273, 0x00},
    {help_popup_popup, 274, 0x00},
    {help_popup_popup, 275, 0x00},
    {help_popup_popup, 276, 0x80},
    {help_popup_popup, 277, 0x3f},
    {help_popup_popup, 278, 0x00},
    {help_popup_popup, 279, 0x00},
    {help_popup_popup, 280, 0x00},
    {help_popup_popup, 281, 0x00},
    {help_popup_popup, 282, 0x00},
    {help_popup_popup, 283, 0x00},
    {help_popup_popup, 284, 0x80},
    {help_popup_popup, 285, 0x3f},
    {help_popup_popup, 286, 0xff},
    {help_popup_popup, 287, 0xff},
    {help_popup_popup, 288, 0xff},
    {help_popup_popup, 289, 0xff},
    {help_popup_popup, 294, 0x00},
    {help_popup_popup, 295, 0x00},
    {help_popup_popup, 296, 0x00},
    {help_popup_popup, 297, 0x00},
    {help_popup_popup, 298, 0x00},
    {help_popup_popup, 299, 0x00},
    {help_popup_popup, 300, 0x80},
    {help_popup_popup, 301, 0x3f},
    {help_popup_popup, 302, 0xc7},
    {help_popup_popup, 303, 0x00},
    {help_popup_popup, 304, 0x00},
    {help_popup_popup, 305, 0x00},
    {help_popup_popup, 306, 0x00},
    {help_popup_popup, 307, 0x00},
    {help_popup_popup, 308, 0x00},
    {help_popup_popup, 309, 0x00},
    {help_popup_popup, 310, 0x00},
    {help_popup_popup, 311, 0x00},
    {help_popup_popup, 312, 0x64},
    {help_popup_popup, 313, 0x00},
    {help_popup_popup, 314, 0x00},
    {help_popup_popup, 315, 0x00},
    {help_popup_popup, 316, 0x33},
    {help_popup_popup, 317, 0x00},
    {help_popup_popup, 318, 0x00},
    {help_popup_popup, 319, 0x00},
    {help_popup_popup, 320, 0x82},
    {help_popup_popup, 321, 0x00},
    {help_popup_popup, 322, 0x00},
    {help_popup_popup, 323, 0x00},
    {help_popup_popup, 324, 0x01},
    {help_popup_popup, 325, 0x00},
    {help_popup_popup, 326, 0x00},
    {help_popup_popup, 327, 0x00},
    {help_popup_popup, 328, 0x00},
    {help_popup_popup, 329, 0x00},
    {help_popup_popup, 330, 0x00},
    {help_popup_popup, 331, 0x00},
    {help_popup_popup, 332, 0x00},
    {help_popup_popup, 333, 0x00},
    {help_popup_popup, 334, 0x00},
    {help_popup_popup, 335, 0x00},
    {help_popup_heap, 0, 0x48},
    {help_popup_heap, 1, 0xb1},
    {help_popup_heap, 2, 0x48},
    {help_popup_heap, 3, 0xb1},
    {help_popup_heap, 4, 0x48},
    {help_popup_heap, 5, 0xb1},
    {help_popup_heap, 6, 0x48},
    {help_popup_heap, 7, 0xb1},
    {help_popup_heap, 8, 0x48},
    {help_popup_heap, 9, 0xb1},
    {help_popup_heap, 10, 0x48},
    {help_popup_heap, 11, 0xb1},
    {help_popup_heap, 12, 0x48},
    {help_popup_heap, 13, 0xb1},
    {help_popup_heap, 14, 0x48},
    {help_popup_heap, 15, 0xb1},
    {help_popup_heap, 16, 0x48},
    {help_popup_heap, 17, 0xb1},
    {help_popup_heap, 125, 0x03},
    {help_popup_heap, 151, 0x01},
    {help_popup_popup, 0, 0x10},
    {help_popup_popup, 1, 0xd4},
    {help_popup_popup, 2, 0x91},
    {help_popup_popup, 3, 0x00},
    {help_popup_popup, 4, 0x90},
    {help_popup_popup, 5, 0x01},
    {help_popup_popup, 6, 0x00},
    {help_popup_popup, 7, 0x00},
    {help_popup_popup, 8, 0xc8},
    {help_popup_popup, 9, 0x00},
    {help_popup_popup, 10, 0x00},
    {help_popup_popup, 11, 0x00},
    {help_popup_popup, 161, 0x01},
    {help_popup_popup, 162, 0x00},
    {help_popup_popup, 163, 0x13},
    {help_popup_popup, 164, 0x00},
    {help_popup_popup, 165, 0x38},
    {help_popup_popup, 166, 0x51},
    {help_popup_popup, 167, 0x00},
    {help_popup_popup, 168, 0x00},
    {help_popup_popup, 169, 0x00},
    {help_popup_popup, 170, 0x51},
    {help_popup_popup, 171, 0x00},
    {help_popup_popup, 172, 0x00},
    {help_popup_popup, 173, 0x00},
    {help_popup_popup, 174, 0x00},
    {help_popup_popup, 175, 0x00},
    {help_popup_popup, 176, 0x00},
    {help_popup_popup, 177, 0x00},
    {help_popup_popup, 178, 0x00},
    {help_popup_popup, 179, 0x00},
    {help_popup_popup, 180, 0x00},
    {help_popup_popup, 181, 0x00},
    {help_popup_popup, 182, 0x00},
    {help_popup_popup, 183, 0x00},
    {help_popup_popup, 184, 0x00},
    {help_popup_popup, 185, 0x00},
    {help_popup_popup, 186, 0x00},
    {help_popup_popup, 187, 0x00},
    {help_popup_popup, 188, 0x80},
    {help_popup_popup, 189, 0x3f},
    {help_popup_popup, 190, 0xff},
    {help_popup_popup, 191, 0xff},
    {help_popup_popup, 192, 0xff},
    {help_popup_popup, 193, 0xff},
    {help_popup_popup, 198, 0x00},
    {help_popup_popup, 199, 0x00},
    {help_popup_popup, 200, 0x00},
    {help_popup_popup, 201, 0x00},
    {help_popup_popup, 202, 0x00},
    {help_popup_popup, 203, 0x00},
    {help_popup_popup, 204, 0x00},
    {help_popup_popup, 205, 0x00},
    {help_popup_popup, 206, 0x00},
    {help_popup_popup, 207, 0x00},
    {help_popup_popup, 208, 0x80},
    {help_popup_popup, 209, 0x3f},
    {help_popup_popup, 210, 0x00},
    {help_popup_popup, 211, 0x00},
    {help_popup_popup, 212, 0x00},
    {help_popup_popup, 213, 0x00},
    {help_popup_popup, 214, 0x00},
    {help_popup_popup, 215, 0x00},
    {help_popup_popup, 216, 0x00},
    {help_popup_popup, 217, 0x00},
    {help_popup_popup, 218, 0x00},
    {help_popup_popup, 219, 0x00},
    {help_popup_popup, 220, 0x80},
    {help_popup_popup, 221, 0x3f},
    {help_popup_popup, 222, 0xff},
    {help_popup_popup, 223, 0xff},
    {help_popup_popup, 224, 0xff},
    {help_popup_popup, 225, 0xff},
    {help_popup_popup, 230, 0x00},
    {help_popup_popup, 231, 0x00},
    {help_popup_popup, 232, 0x80},
    {help_popup_popup, 233, 0x3f},
    {help_popup_popup, 234, 0x00},
    {help_popup_popup, 235, 0x00},
    {help_popup_popup, 236, 0x00},
    {help_popup_popup, 237, 0x00},
    {help_popup_popup, 238, 0x00},
    {help_popup_popup, 239, 0x00},
    {help_popup_popup, 240, 0x80},
    {help_popup_popup, 241, 0x3f},
    {help_popup_popup, 242, 0x00},
    {help_popup_popup, 243, 0x00},
    {help_popup_popup, 244, 0x80},
    {help_popup_popup, 245, 0x3f},
    {help_popup_popup, 246, 0x00},
    {help_popup_popup, 247, 0x00},
    {help_popup_popup, 248, 0x00},
    {help_popup_popup, 249, 0x00},
    {help_popup_popup, 250, 0x00},
    {help_popup_popup, 251, 0x00},
    {help_popup_popup, 252, 0x80},
    {help_popup_popup, 253, 0x3f},
    {help_popup_popup, 254, 0xff},
    {help_popup_popup, 255, 0xff},
    {help_popup_popup, 256, 0xff},
    {help_popup_popup, 257, 0xff},
    {help_popup_popup, 262, 0x00},
    {help_popup_popup, 263, 0x00},
    {help_popup_popup, 264, 0x80},
    {help_popup_popup, 265, 0x3f},
    {help_popup_popup, 266, 0x00},
    {help_popup_popup, 267, 0x00},
    {help_popup_popup, 268, 0x80},
    {help_popup_popup, 269, 0x3f},
    {help_popup_popup, 270, 0x00},
    {help_popup_popup, 271, 0x00},
    {help_popup_popup, 272, 0x00},
    {help_popup_popup, 273, 0x00},
    {help_popup_popup, 274, 0x00},
    {help_popup_popup, 275, 0x00},
    {help_popup_popup, 276, 0x80},
    {help_popup_popup, 277, 0x3f},
    {help_popup_popup, 278, 0x00},
    {help_popup_popup, 279, 0x00},
    {help_popup_popup, 280, 0x00},
    {help_popup_popup, 281, 0x00},
    {help_popup_popup, 282, 0x00},
    {help_popup_popup, 283, 0x00},
    {help_popup_popup, 284, 0x80},
    {help_popup_popup, 285, 0x3f},
    {help_popup_popup, 286, 0xff},
    {help_popup_popup, 287, 0xff},
    {help_popup_popup, 288, 0xff},
    {help_popup_popup, 289, 0xff},
    {help_popup_popup, 294, 0x00},
    {help_popup_popup, 295, 0x00},
    {help_popup_popup, 296, 0x00},
    {help_popup_popup, 297, 0x00},
    {help_popup_popup, 298, 0x00},
    {help_popup_popup, 299, 0x00},
    {help_popup_popup, 300, 0x80},
    {help_popup_popup, 301, 0x3f},
    {help_popup_popup, 302, 0xc7},
    {help_popup_popup, 303, 0x00},
    {help_popup_popup, 304, 0x64},
    {help_popup_popup, 305, 0x00},
    {help_popup_popup, 306, 0x00},
    {help_popup_popup, 307, 0x00},
    {help_popup_popup, 308, 0x01},
    {help_popup_popup, 309, 0x00},
    {help_popup_popup, 310, 0x00},
    {help_popup_popup, 311, 0x00},
    {help_popup_popup, 312, 0x90},
    {help_popup_popup, 313, 0x01},
    {help_popup_popup, 314, 0x00},
    {help_popup_popup, 315, 0x00},
    {help_popup_popup, 316, 0xc8},
    {help_popup_popup, 317, 0x00},
    {help_popup_popup, 318, 0x00},
    {help_popup_popup, 319, 0x00},
    {help_popup_popup, 320, 0x87},
    {help_popup_popup, 321, 0x01},
    {help_popup_popup, 322, 0x00},
    {help_popup_popup, 323, 0x00},
    {help_popup_popup, 324, 0xab},
    {help_popup_popup, 325, 0x00},
    {help_popup_popup, 326, 0x00},
    {help_popup_popup, 327, 0x00},
    {help_popup_popup, 328, 0x00},
    {help_popup_popup, 329, 0x00},
    {help_popup_popup, 330, 0x80},
    {help_popup_popup, 331, 0x3f},
    {help_popup_popup, 332, 0x00},
    {help_popup_popup, 333, 0x00},
    {help_popup_popup, 334, 0x80},
    {help_popup_popup, 335, 0x3f},
    {help_popup_heap, 0, 0x48},
    {help_popup_heap, 1, 0xb1},
    {help_popup_heap, 2, 0x48},
    {help_popup_heap, 3, 0xb1},
    {help_popup_heap, 4, 0x48},
    {help_popup_heap, 5, 0xb1},
    {help_popup_heap, 6, 0x48},
    {help_popup_heap, 7, 0xb1},
    {help_popup_heap, 8, 0x48},
    {help_popup_heap, 9, 0xb1},
    {help_popup_heap, 10, 0x48},
    {help_popup_heap, 11, 0xb1},
    {help_popup_heap, 12, 0x48},
    {help_popup_heap, 13, 0xb1},
    {help_popup_heap, 14, 0x48},
    {help_popup_heap, 15, 0xb1},
    {help_popup_heap, 16, 0x48},
    {help_popup_heap, 17, 0xb1},
    {help_popup_heap, 125, 0x03},
    {help_popup_heap, 151, 0x01},
};
enum HelpPopupCalled : uint8_t { help_popup_calls_dialog, help_popup_calls_graphics, help_popup_calls_acquire, help_popup_calls_property, help_popup_calls_surface, help_popup_calls_allocate, help_popup_calls_list, help_popup_calls_bounds, help_popup_calls_slider, help_popup_calls_name, help_popup_calls_file, help_popup_calls_wrap, help_popup_calls_lock, help_popup_calls_enter, help_popup_calls_leave, help_popup_calls_height, help_popup_calls_desktop_width, help_popup_calls_set_height, help_popup_calls_set_width, help_popup_calls_move, help_popup_calls_layout, help_popup_calls_captured, help_popup_calls_capture, help_popup_calls_release_memory, help_popup_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HelpPopupCall {
    HelpPopupCalled called{};
    uint8_t argument_count{};
    HelpPopupRef arguments[8]{};
    HelpPopupRef result{};
};
inline constexpr HelpPopupCall help_popup_calls[] = {
    {help_popup_calls_dialog, 4, {{help_popup_popup, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_acquire, 1, {{-1, 47}}, {help_popup_renderer, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 0}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 0}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_allocate, 1, {{-1, 152}}, {help_popup_heap, 0}},
    {help_popup_calls_list, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_bounds, 7, {{help_popup_heap, 0}, {-1, 0}, {-1, 0}, {-1, 266}, {-1, 0}, {help_popup_popup, 0}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 149}}, {help_popup_heap, 0}},
    {help_popup_calls_slider, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_name, 8, {{help_popup_heap, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}}, {-1, 0}},
    {help_popup_calls_file, 2, {{help_popup_popup, 0}, {-3, 0}}, {-1, 0}},
    {help_popup_calls_wrap, 6, {{help_popup_words, 0}, {-1, 246}, {help_popup_heap, 0}, {-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_height, 0, {}, {-1, 600}},
    {help_popup_calls_desktop_width, 0, {}, {-1, 800}},
    {help_popup_calls_set_height, 2, {{help_popup_popup, 0}, {-1, 383}}, {-1, 0}},
    {help_popup_calls_set_width, 2, {{help_popup_popup, 0}, {-1, 266}}, {-1, 0}},
    {help_popup_calls_move, 3, {{help_popup_heap, 0}, {-1, 3082}, {-1, 525}}, {-1, 0}},
    {help_popup_calls_set_height, 2, {{help_popup_heap, 0}, {-1, 383}}, {-1, 0}},
    {help_popup_calls_layout, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_captured, 0, {}, {-1, 0}},
    {help_popup_calls_capture, 1, {{help_popup_popup, 0}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_release_memory, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {help_popup_calls_dialog, 4, {{help_popup_popup, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_acquire, 1, {{-1, 47}}, {help_popup_renderer, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_allocate, 1, {{-1, 18}}, {help_popup_heap, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_allocate, 1, {{-1, 152}}, {help_popup_heap, 0}},
    {help_popup_calls_list, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_bounds, 7, {{help_popup_heap, 0}, {-1, 0}, {-1, 0}, {-1, 670}, {-1, 0}, {help_popup_popup, 0}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 149}}, {help_popup_heap, 0}},
    {help_popup_calls_slider, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_name, 8, {{help_popup_heap, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}}, {-1, 0}},
    {help_popup_calls_file, 2, {{help_popup_popup, 0}, {-3, 0}}, {-1, 0}},
    {help_popup_calls_wrap, 6, {{help_popup_words, 0}, {-1, 650}, {help_popup_heap, 0}, {-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_height, 0, {}, {-1, 600}},
    {help_popup_calls_desktop_width, 0, {}, {-1, 800}},
    {help_popup_calls_set_height, 2, {{help_popup_popup, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_set_width, 2, {{help_popup_popup, 0}, {-1, 670}}, {-1, 0}},
    {help_popup_calls_move, 3, {{help_popup_heap, 0}, {-1, 4294966696}, {-1, 150}}, {-1, 0}},
    {help_popup_calls_set_height, 2, {{help_popup_heap, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_layout, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_captured, 0, {}, {-1, 0}},
    {help_popup_calls_capture, 1, {{help_popup_popup, 0}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_release_memory, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {help_popup_calls_dialog, 4, {{help_popup_popup, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_acquire, 1, {{-1, 47}}, {help_popup_renderer, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_allocate, 1, {{-1, 18}}, {help_popup_heap, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_allocate, 1, {{-1, 152}}, {help_popup_heap, 0}},
    {help_popup_calls_list, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_bounds, 7, {{help_popup_heap, 0}, {-1, 0}, {-1, 0}, {-1, 200}, {-1, 0}, {help_popup_popup, 0}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 149}}, {help_popup_heap, 0}},
    {help_popup_calls_slider, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_name, 8, {{help_popup_heap, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}}, {-1, 0}},
    {help_popup_calls_file, 2, {{help_popup_popup, 0}, {-3, 0}}, {-1, 0}},
    {help_popup_calls_wrap, 6, {{help_popup_words, 0}, {-1, 180}, {help_popup_heap, 0}, {-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_height, 0, {}, {-1, 600}},
    {help_popup_calls_desktop_width, 0, {}, {-1, 800}},
    {help_popup_calls_set_height, 2, {{help_popup_popup, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_set_width, 2, {{help_popup_popup, 0}, {-1, 200}}, {-1, 0}},
    {help_popup_calls_move, 3, {{help_popup_heap, 0}, {-1, 130}, {-1, 100}}, {-1, 0}},
    {help_popup_calls_set_height, 2, {{help_popup_heap, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_layout, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_captured, 0, {}, {-1, 0}},
    {help_popup_calls_capture, 1, {{help_popup_popup, 0}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_release_memory, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {help_popup_calls_dialog, 4, {{help_popup_popup, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_acquire, 1, {{-1, 47}}, {help_popup_renderer, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_allocate, 1, {{-1, 18}}, {help_popup_heap, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_allocate, 1, {{-1, 152}}, {help_popup_heap, 0}},
    {help_popup_calls_list, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_bounds, 7, {{help_popup_heap, 0}, {-1, 0}, {-1, 0}, {-1, 200}, {-1, 0}, {help_popup_popup, 0}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 149}}, {help_popup_heap, 0}},
    {help_popup_calls_slider, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_name, 8, {{help_popup_heap, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}}, {-1, 0}},
    {help_popup_calls_file, 2, {{help_popup_popup, 0}, {-3, 0}}, {-1, 0}},
    {help_popup_calls_wrap, 6, {{help_popup_words, 0}, {-1, 180}, {help_popup_heap, 0}, {-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_height, 0, {}, {-1, 600}},
    {help_popup_calls_desktop_width, 0, {}, {-1, 800}},
    {help_popup_calls_set_height, 2, {{help_popup_popup, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_set_width, 2, {{help_popup_popup, 0}, {-1, 200}}, {-1, 0}},
    {help_popup_calls_move, 3, {{help_popup_heap, 0}, {-1, 130}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_set_height, 2, {{help_popup_heap, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_layout, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_captured, 0, {}, {-1, 0}},
    {help_popup_calls_capture, 1, {{help_popup_popup, 0}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_release_memory, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_release, 1, {{-1, 47}}, {-1, 0}},
    {help_popup_calls_dialog, 4, {{help_popup_popup, 0}, {-1, 0}, {-1, 1}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_acquire, 1, {{-1, 47}}, {help_popup_renderer, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_allocate, 1, {{-1, 18}}, {help_popup_heap, 0}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 10}}, {-1, 3}},
    {help_popup_calls_property, 2, {{help_popup_renderer, 0}, {-1, 9}}, {-1, 3}},
    {help_popup_calls_surface, 7, {{help_popup_renderer, 0}, {-1, 2}, {-1, 3}, {-1, 3}, {help_popup_heap, 0}, {-1, 0}, {-1, 0}}, {-1, 81}},
    {help_popup_calls_allocate, 1, {{-1, 152}}, {help_popup_heap, 0}},
    {help_popup_calls_list, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_bounds, 7, {{help_popup_heap, 0}, {-1, 0}, {-1, 0}, {-1, 19}, {-1, 0}, {help_popup_popup, 0}, {-1, 1}}, {-1, 0}},
    {help_popup_calls_allocate, 1, {{-1, 149}}, {help_popup_heap, 0}},
    {help_popup_calls_slider, 1, {{help_popup_heap, 0}}, {help_popup_heap, 0}},
    {help_popup_calls_name, 8, {{help_popup_heap, 0}, {-3, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {help_popup_heap, 0}, {-1, 0}}, {-1, 0}},
    {help_popup_calls_file, 2, {{help_popup_popup, 0}, {-3, 0}}, {-1, 0}},
    {help_popup_calls_wrap, 6, {{help_popup_words, 0}, {-1, 4294967295}, {help_popup_heap, 0}, {-1, 0}, {-3, 0}, {-1, 4294967295}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_enter, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_height, 0, {}, {-1, 600}},
    {help_popup_calls_desktop_width, 0, {}, {-1, 800}},
    {help_popup_calls_set_height, 2, {{help_popup_popup, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_set_width, 2, {{help_popup_popup, 0}, {-1, 19}}, {-1, 0}},
    {help_popup_calls_move, 3, {{help_popup_heap, 0}, {-1, 391}, {-1, 171}}, {-1, 0}},
    {help_popup_calls_set_height, 2, {{help_popup_heap, 0}, {-1, 59}}, {-1, 0}},
    {help_popup_calls_layout, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_captured, 0, {}, {-1, 0}},
    {help_popup_calls_capture, 1, {{help_popup_popup, 0}}, {-1, 0}},
    {help_popup_calls_lock, 0, {}, {-1, 41}},
    {help_popup_calls_leave, 1, {{-1, 41}}, {-1, 0}},
    {help_popup_calls_release_memory, 1, {{help_popup_heap, 0}}, {-1, 0}},
    {help_popup_calls_graphics, 0, {}, {-1, 47}},
    {help_popup_calls_release, 1, {{-1, 47}}, {-1, 0}},
};
// End of reference cases wpsgprnhxq.
// clang-format on

// clang-format off
// Reference cases, generated: set mzhzxtkjnq, 2 cases. Do not edit by hand.
enum RegistrationConsoleBuffer : int8_t { registration_console_console, registration_console_control, registration_console_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RegistrationConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RegistrationConsoleCase {
    RegistrationConsoleRef self{};
    RegistrationConsoleRef console_child{};
    uint32_t console_brush{};
    RegistrationConsoleRef control_calls{};
    uint8_t control_enabled{};
    RegistrationConsoleRef table_draw{};
    /// Index into registration_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into registration_console_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RegistrationConsoleCase registration_console_cases[] = {
    {{registration_console_console, 0}, {registration_console_control, 0}, 0u, {registration_console_table, 0}, 0u, {-1, 12508944}, 0, 0, 0, 5},
    {{registration_console_console, 0}, {registration_console_control, 0}, 47338u, {registration_console_table, 0}, 1u, {-1, 12508944}, 0, 1, 5, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RegistrationConsoleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RegistrationConsoleChange registration_console_changes[] = {
    {registration_console_control, 20, 0x00},
};
enum RegistrationConsoleCalled : uint8_t { registration_console_calls_draw, registration_console_calls_height, registration_console_calls_desktop_width, registration_console_calls_fill, registration_console_calls_dialog };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RegistrationConsoleCall {
    RegistrationConsoleCalled called{};
    uint8_t argument_count{};
    RegistrationConsoleRef arguments[5]{};
    RegistrationConsoleRef result{};
};
inline constexpr RegistrationConsoleCall registration_console_calls[] = {
    {registration_console_calls_draw, 1, {{registration_console_control, 0}}, {-1, 0}},
    {registration_console_calls_height, 0, {}, {-1, 600}},
    {registration_console_calls_desktop_width, 0, {}, {-1, 640}},
    {registration_console_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 640}, {-1, 600}, {-1, 0}}, {-1, 0}},
    {registration_console_calls_dialog, 1, {{registration_console_console, 0}}, {-1, 0}},
    {registration_console_calls_draw, 1, {{registration_console_control, 0}}, {-1, 0}},
    {registration_console_calls_height, 0, {}, {-1, 0}},
    {registration_console_calls_desktop_width, 0, {}, {-1, 1024}},
    {registration_console_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 1024}, {-1, 0}, {-1, 47338}}, {-1, 0}},
    {registration_console_calls_dialog, 1, {{registration_console_console, 0}}, {-1, 0}},
};
// End of reference cases mzhzxtkjnq.
// clang-format on

// clang-format off
// Reference cases, generated: set nzznmmntny, 2 cases. Do not edit by hand.
enum UpdateConsoleBuffer : int8_t { update_console_console, update_console_control, update_console_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct UpdateConsoleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct UpdateConsoleCase {
    UpdateConsoleRef self{};
    UpdateConsoleRef console_child{};
    uint32_t console_brush{};
    UpdateConsoleRef control_calls{};
    uint8_t control_enabled{};
    UpdateConsoleRef table_draw{};
    /// Index into update_console_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into update_console_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr UpdateConsoleCase update_console_cases[] = {
    {{update_console_console, 0}, {update_console_control, 0}, 0u, {update_console_table, 0}, 1u, {-1, 12508944}, 0, 1, 0, 5},
    {{update_console_console, 0}, {update_console_control, 0}, 0u, {update_console_table, 0}, 0u, {-1, 12508944}, 1, 0, 5, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct UpdateConsoleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr UpdateConsoleChange update_console_changes[] = {
    {update_console_control, 20, 0x00},
};
enum UpdateConsoleCalled : uint8_t { update_console_calls_draw, update_console_calls_height, update_console_calls_desktop_width, update_console_calls_fill, update_console_calls_dialog };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct UpdateConsoleCall {
    UpdateConsoleCalled called{};
    uint8_t argument_count{};
    UpdateConsoleRef arguments[5]{};
    UpdateConsoleRef result{};
};
inline constexpr UpdateConsoleCall update_console_calls[] = {
    {update_console_calls_draw, 1, {{update_console_control, 0}}, {-1, 0}},
    {update_console_calls_height, 0, {}, {-1, 480}},
    {update_console_calls_desktop_width, 0, {}, {-1, 800}},
    {update_console_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 800}, {-1, 480}, {-1, 0}}, {-1, 0}},
    {update_console_calls_dialog, 1, {{update_console_console, 0}}, {-1, 0}},
    {update_console_calls_draw, 1, {{update_console_control, 0}}, {-1, 0}},
    {update_console_calls_height, 0, {}, {-1, 768}},
    {update_console_calls_desktop_width, 0, {}, {-1, 0}},
    {update_console_calls_fill, 5, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 768}, {-1, 0}}, {-1, 0}},
    {update_console_calls_dialog, 1, {{update_console_console, 0}}, {-1, 0}},
};
// End of reference cases nzznmmntny.
// clang-format on

struct Event {
    std::string_view name;
    int32_t object{};
    int32_t x{};
    int32_t y{};
    bool operator==(const Event&) const = default;
};

struct Screen {
    std::vector<Event> events;
    LineDisplay display{1, 1, 2, 3, {}, 0, 0};
    std::array<LineNode, 9> nodes{};
    std::array<MovingLine, 8> lines{};
    std::array<KingdomsWindow, 3> windows{};
    KingdomsDialog* console{};
    HelpPopup popup{};
    KingdomsListBox list{};
    KingdomsSlider slider{};
    uint32_t node_reads{};
    uint32_t rows{};
    oa_ref32 captured{};
    uint32_t texture_rows{};
    uint32_t texture_columns{};
    int surfaces{};
    const uint16_t* buffer{};
    uint32_t width{};

    int32_t id(const KingdomsWindow& w) const {
        if (&w == &popup.window)
            return 4;
        if (&w == &list.window)
            return 5;
        for (int32_t i = 0; i < 3; ++i) {
            if (&w == &windows[i])
                return i + 1;
        }
        OA_CHECK(false);
        return -1;
    }

    void link(uint32_t count) {
        node_reads = 0;
        display.count = count;
        nodes[0] = {count ? 1u : 0u, count, 0};
        for (uint32_t i = 1; i <= count; ++i) {
            nodes[i] = {i == count ? 0u : i + 1, i - 1, i - 1};
        }
        for (auto& w : windows)
            w.width = 100;
    }
};

Screen& screen(void* context) {
    return *static_cast<Screen*>(context);
}

PopupHooks services(Screen& s) {
    PopupHooks h{};
    h.context = &s;
    h.node = [](void* c, oa_ref32 id) -> const LineNode& {
        auto& state = screen(c);
        // One visit per link, including the sentinel, for each of the two passes.
        if (++state.node_reads > 2 * (state.display.count + 1)) {
            OA_CHECK(state.node_reads <= 2 * (state.display.count + 1));
            std::exit(oa::test::check_exit_status());
        }
        return state.nodes.at(id);
    };
    h.line = [](void* c, oa_ref32 id) -> MovingLine& { return screen(c).lines.at(id); };
    h.window = [](void* c, oa_ref32 id) -> KingdomsWindow& { return screen(c).windows.at(id - 1); };
    h.desktop_lock = [](void* c) {
        screen(c).events.push_back({"lock"});
        return 41u;
    };
    h.enter = [](void* c, oa_ref32 lock) {
        OA_CHECK(lock == 41);
        screen(c).events.push_back({"enter"});
        return 0u;
    };
    h.leave = [](void* c, oa_ref32 lock) {
        OA_CHECK(lock == 41);
        screen(c).events.push_back({"leave"});
    };
    h.width = [](void* c) {
        screen(c).events.push_back({"width"});
        return 800;
    };
    h.height = [](void* c) {
        screen(c).events.push_back({"height"});
        return 600;
    };
    h.set_width = [](void* c, KingdomsWindow& w, int32_t width) {
        screen(c).events.push_back({"set width", screen(c).id(w), width});
        w.width = width;
    };
    h.set_height = [](void* c, KingdomsWindow& w, int32_t height) {
        screen(c).events.push_back({"set height", screen(c).id(w), height});
        w.height = height;
    };
    h.move = [](void* c, KingdomsWindow& w, int32_t x, int32_t y) {
        auto& state = screen(c);
        state.events.push_back({"move", state.id(w), x, y});
        if (&w == &state.list.window) {
            w.left = state.popup.window.left;
            w.top = std::clamp(
                y, state.popup.window.top, state.popup.window.top + state.popup.window.height
            );
        } else {
            w.left = std::clamp(x, 5 - w.width, 795);
            w.top = std::clamp(y, 5 - w.height, 595);
        }
    };
    h.draw = [](void* c, KingdomsWindow& w) {
        auto& state = screen(c);
        if (state.console)
            OA_CHECK(w.enabled == 1);
        state.events.push_back({"draw", state.id(w)});
    };
    h.fill = [](void* c, int32_t x, int32_t y, int32_t width, int32_t height, int32_t brush) {
        OA_CHECK(x == 0 && y == 0);
        OA_CHECK(screen(c).windows[1].enabled == 1);
        screen(c).events.push_back({"fill", brush, width, height});
    };
    h.draw_dialog = [](void* c, KingdomsDialog& w) {
        OA_CHECK(&w == screen(c).console);
        OA_CHECK(screen(c).windows[1].enabled == 0);
        screen(c).events.push_back({"dialog"});
    };
    h.set_value = [](void* c, KingdomsWindow& w, int32_t value) {
        screen(c).events.push_back({"state", screen(c).id(w), value});
        if (value >= 0 && value < w.state_count)
            w.state_index = value;
    };
    return h;
}

void test_line_timers_and_drawing() {
    Screen s{};
    s.link(8);
    s.lines = {
        {{{}, 1, 5, 2, 700, 5.75f, 12, 14},
         {{}, 1, 4.5f, 1.25f, 699, -3.75f, 1.75f, -2.5f},
         {{}, 2, 3, 0, 899, -499, 10, -8},
         {{}, 3, 2, 1, -505, 905, 1, -2},
         {{}, 1, 1, 0, 500, 300, 5, 7},
         {{}, 4, 5, 0, 2, 3, -8, 10},
         {{}, 1, 0.75f, 0.5f, 50, 50, 2, 3},
         {{}, 3, 1.75f, 0, -499.5f, 899.5f, -1, 1}}
    };
    draw_moving_lines(s.display, 1.25f, services(s));
    const float expected[][4] = {
        {3.75f, 0.75f, 700, 5.75f},
        {3.25f, 0, 700.75f, -6.25f},
        {1.75f, 0, 900, -500},
        {0.75f, 0, -504, 903},
        {0, 0, 505, 307},
        {3.75f, 0, -6, 13},
        {0, 0, 50, 50},
        {0.5f, 0, -500, 900}
    };
    for (size_t i = 0; i < s.lines.size(); ++i) {
        const auto& line = s.lines[i];
        OA_CHECK(line.remaining == expected[i][0]);
        OA_CHECK(line.delay == expected[i][1]);
        OA_CHECK(line.x == expected[i][2]);
        OA_CHECK(line.y == expected[i][3]);
    }
    const std::vector<Event> calls{
        {"lock"},
        {"enter"},
        {"width"},
        {"move", 1, 700, 5},
        {"draw", 1},
        {"width"},
        {"width"},
        {"set width", 1, 99},
        {"move", 1, 700, -6},
        {"draw", 1},
        {"width"},
        {"set width", 2, -100},
        {"move", 2, 900, -500},
        {"draw", 2},
        {"width"},
        {"set width", 3, 1304},
        {"move", 3, -504, 903},
        {"draw", 3},
        {"width"},
        {"set width", 3, 1300},
        {"move", 3, -500, 900},
        {"draw", 3},
        {"lock"},
        {"leave"}
    };
    OA_CHECK(s.events == calls);
}

void test_line_boundaries() {
    Screen s{};
    s.link(1);
    s.display.enabled = 0;
    s.lines[0] = {{}, 1, 1, 2, 0, 0, 1, 2};
    advance_moving_lines(s.display, 1.25f, services(s));
    draw_moving_lines(s.display, 1.25f, services(s));
    OA_CHECK(s.lines[0].remaining == 1 && s.lines[0].delay == 2 && s.events.empty());
    s.display.enabled = 1;
    s.link(0);
    draw_moving_lines(s.display, 1.25f, services(s));
    OA_CHECK((s.events == std::vector<Event>{{"lock"}, {"enter"}, {"lock"}, {"leave"}}));
    s.events.clear();
    s.link(3);
    s.lines[0] = {{}, 1, 1, 0, -600, 960, 0, 0};
    s.lines[1] = {{}, 1, 3, 1, 500, 500, 1, -2};
    s.lines[2] = {{}, 1, 10, 2, 500, 500, 1, -2};
    advance_moving_lines(s.display, 1, services(s));
    OA_CHECK(s.lines[0].x == -500 && s.lines[0].y == 960);
    OA_CHECK(s.lines[1].x == 501 && s.lines[1].y == 498);
    OA_CHECK(s.lines[2].x == 500 && s.lines[2].y == 500);
    OA_CHECK(s.events.empty());
    s.link(3);
    s.lines[0] = {{}, 1, 3.75f, 0, 700, -0.5f, 10, 2};
    s.lines[1] = {{}, 2, 4.5f, 0.5f, 1.25f, 2.5f, 1, 1};
    s.lines[2] = {{}, 3, 2, 0, 1e-5f, 5, 0, 0};
    draw_moving_lines(s.display, 0.25f, services(s));
    const std::vector<Event> calls{
        {"lock"},
        {"enter"},
        {"width"},
        {"move", 1, 700, 0},
        {"draw", 1},
        {"width"},
        {"set width", 2, 798},
        {"move", 2, 1, 2},
        {"draw", 2},
        {"width"},
        {"set width", 3, 799},
        {"move", 3, 0, 5},
        {"draw", 3},
        {"lock"},
        {"leave"}
    };
    OA_CHECK(s.events == calls);
}

void test_zero_and_unordered_timers() {
    Screen s{};
    s.link(3);
    s.lines[0] = {{}, 1, -0.0f, -0.0f, 5, 5, 1, 1};
    s.lines[1] = {{}, 2, 3, 0, 0, 0, 0, 0};
    s.lines[2] = {{}, 3, std::numeric_limits<float>::quiet_NaN(), 0, 7, 4, 1, 1};
    draw_moving_lines(s.display, 0, services(s));
    // The line record is packed: copy each field before taking its bits.
    const float remaining = s.lines[0].remaining;
    const float delay = s.lines[0].delay;
    OA_CHECK(std::bit_cast<uint32_t>(remaining) == 0);
    OA_CHECK(std::bit_cast<uint32_t>(delay) == 0);
    OA_CHECK(std::isnan(s.lines[2].remaining));
    const std::vector<Event> calls{
        {"lock"},
        {"enter"},
        {"width"},
        {"set width", 2, 800},
        {"move", 2, 0, 0},
        {"draw", 2},
        {"lock"},
        {"leave"}
    };
    OA_CHECK(s.events == calls);
}

#ifndef _WIN32
void test_missing_node_service() {
    int pipe_fds[2]{};
    if (pipe(pipe_fds) != 0) {
        OA_CHECK(false);
        return;
    }
    const auto child = fork();
    if (child == 0) {
        const rlimit no_core{};
        setrlimit(RLIMIT_CORE, &no_core);
        close(pipe_fds[0]);
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[1]);
        LineDisplay display{};
        display.enabled = 1;
        advance_moving_lines(display, 1.0f, {});
        _exit(0);
    }
    close(pipe_fds[1]);
    OA_CHECK(child > 0);
    if (child > 0) {
        char message[100]{};
        const auto count = read(pipe_fds[0], message, sizeof(message) - 1);
        OA_CHECK(count > 0);
        OA_CHECK(std::string_view(message) == "not implemented: line node\n");
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
    close(pipe_fds[0]);
}
#endif

void test_consoles_and_pane() {
    Screen s{};
    RegistrationConsole registration{};
    UpdateConsole update{};
    const std::vector<Event> calls{
        {"draw", 2}, {"height"}, {"width"}, {"fill", 720, 800, 600}, {"dialog"}
    };
    registration.child = 2;
    registration.brush = 720;
    s.console = &registration.window;
    draw_registration_console(registration, services(s));
    OA_CHECK(s.events == calls);
    OA_CHECK(s.windows[1].enabled == 0);
    s.events.clear();
    update.child = 2;
    update.brush = 720;
    s.console = &update.window;
    draw_update_console(update, services(s));
    OA_CHECK(s.events == calls);
    OA_CHECK(s.windows[1].enabled == 0);
    PaneControls pane{};
    pane.control = 3;
    auto& w = s.windows[2];
    w.state_index = 1;
    w.state_count = 2;
    s.events.clear();
    gui_disable_pane_whisper_icon(pane, services(s));
    OA_CHECK(w.state_index == 1);
    w.state_count = 3;
    gui_disable_pane_whisper_icon(pane, services(s));
    OA_CHECK(w.state_index == 2);
    OA_CHECK((s.events == std::vector<Event>{{"state", 3, 2}, {"state", 3, 2}}));
}

PopupHooks popup_services(Screen& s) {
    auto h = services(s);
    h.dialog = [](void* c, KingdomsDialog& w, uint32_t backdrop, uint8_t first, uint8_t second) {
        OA_CHECK(&w == &screen(c).popup.window);
        OA_CHECK(backdrop == 0 && first == 1 && second == 1);
        screen(c).events.push_back({"dialog"});
        w = {};
        return &w;
    };
    h.graphics_lock = [](void* c) {
        screen(c).events.push_back({"graphics"});
        return 47u;
    };
    h.acquire = [](void* c, oa_ref32 lock) {
        OA_CHECK(lock == 47);
        screen(c).events.push_back({"acquire"});
        return 512u;
    };
    h.release = [](void* c, oa_ref32 lock) {
        OA_CHECK(lock == 47);
        OA_CHECK(screen(c).popup.visible == 1 && screen(c).popup.dismissible == 0);
        screen(c).events.push_back({"release"});
    };
    h.property = [](void* c, oa_ref32 renderer, uint32_t key) {
        auto& state = screen(c);
        OA_CHECK(renderer == 512);
        state.events.push_back({"property", int32_t(key)});
        return key == 10 ? state.texture_rows : state.texture_columns;
    };
    h.surface = [](void* c,
                   oa_ref32 renderer,
                   uint32_t kind,
                   uint32_t width,
                   uint32_t height,
                   std::span<const uint16_t> pixels,
                   uint32_t a,
                   uint32_t b) {
        auto& state = screen(c);
        OA_CHECK(renderer == 512 && kind == 2 && a == 0 && b == 0);
        OA_CHECK(width == state.texture_columns && height == state.texture_rows);
        OA_CHECK(pixels.size() == width * height);
        if (state.surfaces == 0) {
            OA_CHECK(state.popup.background == 0);
            state.buffer = pixels.data();
        } else {
            OA_CHECK(state.popup.background == 81 && state.popup.border == 0);
            OA_CHECK(state.buffer == pixels.data());
        }
        for (auto pixel : pixels)
            OA_CHECK(pixel == (state.surfaces == 0 ? 0x8000 : 0xb148));
        state.events.push_back({"surface"});
        return state.surfaces++ == 0 ? 81u : 82u;
    };
    h.init_list = [](void* c, KingdomsListBox& list) {
        OA_CHECK(&list == &screen(c).list);
        list = {};
        list.item_limit = 500;
        screen(c).events.push_back({"list"});
        return &list;
    };
    h.place_list = [](void* c,
                      KingdomsListBox* list,
                      int32_t x,
                      int32_t y,
                      int32_t width,
                      int32_t height,
                      KingdomsDialog& parent,
                      uint8_t enabled) {
        OA_CHECK(list == &screen(c).list && &parent == &screen(c).popup.window);
        OA_CHECK(
            x == 0 && y == 0 && width == int32_t(screen(c).width) && height == 0 && enabled == 1
        );
        list->window.width = width;
        list->window.enabled = enabled;
        list->window.parent = 4;
        screen(c).events.push_back({"bounds"});
    };
    h.init_slider = [](void* c, KingdomsSlider& slider) {
        OA_CHECK(&slider == &screen(c).slider);
        slider = {};
        slider.maximum = 100;
        slider.value = 50;
        slider.step = 1;
        slider.repeat_delay = 30;
        screen(c).events.push_back({"slider"});
        return &slider;
    };
    h.place_slider = [](void* c,
                        KingdomsSlider* slider,
                        const char* name,
                        int32_t x,
                        int32_t y,
                        int32_t width,
                        int32_t height,
                        KingdomsListBox* list,
                        uint8_t enabled) {
        OA_CHECK(slider == &screen(c).slider && list == &screen(c).list);
        OA_CHECK(std::string_view(name) == "slider");
        OA_CHECK(x == 0 && y == 0 && width == 0 && height == 0 && enabled == 0);
        slider->window.parent = 1024;
        slider->window.enabled = enabled;
        screen(c).events.push_back({"name"});
    };
    h.load_dialog = [](void* c, KingdomsDialog& dialog, const char* file) {
        OA_CHECK(&dialog == &screen(c).popup.window);
        OA_CHECK(screen(c).list.hide_slider_only == 1);
        OA_CHECK(std::string_view(file) == "RC1Line.gui");
        screen(c).events.push_back({"file"});
    };
    h.wrap = [](void* c,
                const char* text,
                uint32_t width,
                KingdomsListBox& list,
                uint8_t flag,
                const char* font,
                int32_t style) {
        OA_CHECK(&list == &screen(c).list && std::string_view(text) == "text");
        OA_CHECK(width == (screen(c).width == 201 ? 181u : 180u));
        OA_CHECK(
            flag == 0 && std::string_view(font) == "B_Times New Roman (100).gaf" && style == -1
        );
        list.item_count = int32_t(screen(c).rows);
        screen(c).events.push_back({"wrap"});
    };
    h.layout = [](void* c, KingdomsListBox& list) {
        OA_CHECK(&list == &screen(c).list);
        screen(c).events.push_back({"layout"});
    };
    h.captured = [](void* c) {
        screen(c).events.push_back({"captured"});
        return screen(c).captured;
    };
    h.capture = [](void* c, KingdomsDialog& w) {
        OA_CHECK(&w == &screen(c).popup.window);
        screen(c).events.push_back({"capture"});
        screen(c).captured = 4;
    };
    return h;
}

void check_vertices(const HelpPopup& popup) {
    const float corners[][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    for (size_t i = 0; i < 4; ++i) {
        const auto& v = popup.vertices[i];
        OA_CHECK(v.x == corners[i][0] && v.u == corners[i][0]);
        OA_CHECK(v.y == corners[i][1] && v.v == corners[i][1]);
        OA_CHECK(v.z == 0 && v.reciprocal_w == 1);
        OA_CHECK(v.colour == 0xffffffff && v.highlight == 0x55555555);
    }
}

struct PopupCase {
    int32_t x{}, y{};
    uint32_t width{};
    uint8_t timed{};
    uint32_t captured{}, rows{}, texture_rows{}, texture_columns{};
    int32_t height{};
    uint32_t ticks{}, corner{};
    int32_t left{}, top{};
    float scale{};
    bool capture{};
};

void check_popup(const PopupCase& input) {
    Screen s{};
    s.captured = input.captured;
    s.rows = input.rows;
    s.width = input.width;
    s.texture_rows = input.texture_rows;
    s.texture_columns = input.texture_columns;
    auto& popup = s.popup;
    std::array<uint8_t, sizeof(HelpPopup)> initial{};
    initial.fill(0x55);
    popup = std::bit_cast<HelpPopup>(initial);
    auto* result = gui_load_chat_line(
        popup,
        "text",
        input.x,
        input.y,
        input.width,
        199,
        input.timed,
        37,
        {1024, &s.list, &s.slider},
        popup_services(s)
    );
    OA_CHECK(result == &popup);
    OA_CHECK(popup.window.calls == 37 && popup.list == 1024);
    OA_CHECK(popup.background == 81 && popup.border == 82);
    OA_CHECK(popup.visible == 1 && popup.dismissible == 0 && popup.forward_click == 199);
    OA_CHECK(popup.window.left == input.x && popup.window.top == input.y);
    OA_CHECK(popup.origin_x == input.x && popup.origin_y == input.y);
    OA_CHECK(popup.ticks == input.ticks && popup.corner == input.corner);
    OA_CHECK(popup.target_x == input.left && popup.target_y == input.top);
    OA_CHECK(popup.scale == input.scale && popup.fade == input.scale);
    check_vertices(popup);
    std::vector<Event> expected{
        {"dialog"},
        {"graphics"},
        {"acquire"},
        {"property", 10},
        {"property", 9},
        {"property", 10},
        {"property", 9},
        {"surface"},
        {"property", 10},
        {"property", 9},
        {"surface"},
        {"list"},
        {"bounds"},
        {"slider"},
        {"name"},
        {"file"},
        {"wrap"},
        {"lock"},
        {"enter"},
        {"height"},
        {"width"},
        {"set height", 4, input.height},
        {"set width", 4, int32_t(input.width)},
        {"move", 5, input.left, input.top},
        {"set height", 5, input.height},
        {"layout"},
        {"captured"}
    };
    if (input.capture)
        expected.push_back({"capture"});
    expected.insert(expected.end(), {{"lock"}, {"leave"}, {"graphics"}, {"release"}});
    OA_CHECK(s.events == expected);
}

void test_popup_placement() {
    constexpr PopupCase cases[] = {
        {568, 51, 201, 0, 1, 3, 3, 3, 59, 0, 0, 598, 1, 0, true},
        {569, 51, 201, 0, 0, 1, 3, 3, 23, 0, 1, 338, 1, 0, true},
        {568, 50, 201, 0, 0, 2, 3, 3, 41, 0, 2, 598, 100, 0, true},
        {569, 50, 201, 0, 1, 4, 3, 3, 77, 0, 3, 338, 100, 0, true},
        {100, 100, 201, 2, 1, 3, 3, 2, 59, 100, 1, 0, 71, 1, false},
        {50, 15, 200, 1, 0, 0, 0, 3, 5, 100, 1, -50, 13, 1, true},
        {-300, -5, 201, 0, 0, 1, 3, 3, 23, 0, 3, -531, 45, 0, true}
    };
    for (const auto& input : cases)
        check_popup(input);
}

/// A value one call of a fake received: a buffer of the case and an offset, or a plain number
/// (buffer -1) compared as its low 32 bits.
struct Arg {
    int8_t buffer{};
    int64_t offset{};
};

Arg plain(int64_t value) {
    return {-1, int64_t(uint32_t(value))};
}

Arg at(int8_t buffer, int64_t offset = 0) {
    return {buffer, offset};
}

/// Hands each fake the next call of the block's recorded sequence and checks that the call is
/// the recorded one: which routine, its arguments and their order.
template <class Call>
class Replay {
  public:

    Replay(const Call* first, uint32_t count) : first_(first), count_(count) {}

    const Call& take(uint32_t kind, std::initializer_list<Arg> arguments) {
        static constexpr Call none{};
        if (next_ >= count_) {
            OA_CHECK(false);
            return none;
        }
        const Call& call = first_[next_];
        next_ += 1u;
        OA_CHECK(uint32_t(call.called) == kind);
        OA_CHECK(call.argument_count == arguments.size());
        uint32_t index = 0;
        for (const Arg& argument : arguments) {
            if (index < call.argument_count) {
                OA_CHECK(call.arguments[index].buffer == argument.buffer);
                OA_CHECK(call.arguments[index].offset == argument.offset);
            }
            index += 1u;
        }
        return call;
    }

    /// The next recorded call without taking it, or null at the end.
    const Call* peek() const { return next_ < count_ ? &first_[next_] : nullptr; }

    void skip() { next_ += 1u; }

    bool finished() const { return next_ == count_; }

  private:

    const Call* first_{};
    uint32_t count_{};
    uint32_t next_{};
};

bool same_float(float actual, float expected) {
    return std::bit_cast<uint32_t>(actual) == std::bit_cast<uint32_t>(expected) ||
           (std::isnan(actual) && std::isnan(expected));
}

/// The recorded line after the call: the bytes it had before, with the recorded changes.
template <class Change>
MovingLine line_after(
    const MovingLine& before, const Change* changes, uint32_t first, uint32_t count, int8_t buffer
) {
    std::array<uint8_t, sizeof(MovingLine)> image{};
    std::memcpy(image.data(), &before, sizeof(MovingLine));
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        OA_CHECK(change.buffer == buffer && change.offset < image.size());
        image[change.offset] = change.value;
    }
    MovingLine after{};
    std::memcpy(&after, image.data(), sizeof(MovingLine));
    return after;
}

void check_line(const MovingLine& actual, const MovingLine& expected) {
    OA_CHECK(std::memcmp(&actual.text, &expected.text, sizeof actual.text) == 0);
    OA_CHECK(actual.mode == expected.mode);
    OA_CHECK(same_float(actual.remaining, expected.remaining));
    OA_CHECK(same_float(actual.delay, expected.delay));
    OA_CHECK(same_float(actual.x, expected.x));
    OA_CHECK(same_float(actual.y, expected.y));
    OA_CHECK(same_float(actual.step_x, expected.step_x));
    OA_CHECK(same_float(actual.step_y, expected.step_y));
}

constexpr int8_t line_nodes = 1;
constexpr int8_t line_record = 2;
constexpr int8_t line_controls = 3;
static_assert(advance_lines_nodes == line_nodes && advance_lines_line == line_record);
static_assert(draw_lines_nodes == line_nodes && draw_lines_line == line_record);
static_assert(draw_lines_controls == line_controls);

constexpr oa_ref32 head_slot = 1;
constexpr oa_ref32 one_slot = 2;
constexpr oa_ref32 line_slot = 3;
constexpr oa_ref32 first_control_slot = 4;
constexpr int64_t control_spacing = 64;

oa_ref32 line_slot_of(int8_t buffer, int64_t offset) {
    if (buffer == -1) {
        return oa_ref32(offset);
    }
    if (buffer == line_nodes) {
        OA_CHECK(offset == 0 || offset == 12);
        return offset == 0 ? head_slot : one_slot;
    }
    if (buffer == line_record) {
        return line_slot;
    }
    OA_CHECK(buffer == line_controls && offset % control_spacing == 0);
    return first_control_slot + oa_ref32(offset / control_spacing);
}

struct LineRig {
    Replay<DrawLinesCall> replay{draw_lines_calls, 0};
    std::array<LineNode, 2> nodes{};
    MovingLine line{};
    std::array<KingdomsWindow, 3> windows{};
};

LineRig& line_rig(void* context) {
    return *static_cast<LineRig*>(context);
}

template <class Case>
void load_line_rig(LineRig& rig, const Case& row) {
    rig.nodes[0].next = line_slot_of(row.nodes_head_next.buffer, row.nodes_head_next.offset);
    rig.nodes[0].line = line_slot_of(row.nodes_head_line.buffer, row.nodes_head_line.offset);
    rig.nodes[1].next = line_slot_of(row.nodes_one_next.buffer, row.nodes_one_next.offset);
    rig.nodes[1].line = line_slot_of(row.nodes_one_line.buffer, row.nodes_one_line.offset);
    rig.line.mode = row.line_mode;
    rig.line.remaining = std::bit_cast<float>(row.line_remaining);
    rig.line.delay = std::bit_cast<float>(row.line_delay);
    rig.line.x = std::bit_cast<float>(row.line_x);
    rig.line.y = std::bit_cast<float>(row.line_y);
    rig.line.step_x = std::bit_cast<float>(row.line_step_x);
    rig.line.step_y = std::bit_cast<float>(row.line_step_y);
}

PopupHooks line_list_hooks(LineRig& rig) {
    PopupHooks hooks{};
    hooks.context = &rig;
    hooks.node = [](void* c, oa_ref32 slot) -> const LineNode& {
        OA_CHECK(slot == head_slot || slot == one_slot);
        return line_rig(c).nodes[slot == one_slot ? 1 : 0];
    };
    hooks.line = [](void* c, oa_ref32 slot) -> MovingLine& {
        OA_CHECK(slot == line_slot);
        return line_rig(c).line;
    };
    return hooks;
}

void test_recorded_advance_lines() {
    for (const AdvanceLinesCase& row : advance_lines_cases) {
        LineRig rig{};
        load_line_rig(rig, row);
        const MovingLine before = rig.line;
        LineDisplay display{};
        display.enabled = row.display_enabled;
        display.head = line_slot_of(row.display_head.buffer, row.display_head.offset);
        advance_moving_lines(display, std::bit_cast<float>(row.elapsed), line_list_hooks(rig));
        check_line(
            rig.line,
            line_after(
                before,
                advance_lines_changes,
                row.first_change,
                row.change_count,
                advance_lines_line
            )
        );
    }
}

void test_recorded_draw_lines() {
    for (const DrawLinesCase& row : draw_lines_cases) {
        LineRig rig{};
        rig.replay = Replay<DrawLinesCall>(draw_lines_calls + row.first_call, row.call_count);
        load_line_rig(rig, row);
        rig.windows[0].width = row.controls_width0;
        rig.windows[1].width = row.controls_width1;
        rig.windows[2].width = row.controls_width2;
        const MovingLine before = rig.line;
        LineDisplay display{};
        display.enabled = row.display_enabled;
        display.first = line_slot_of(row.display_first.buffer, row.display_first.offset);
        display.second = line_slot_of(row.display_second.buffer, row.display_second.offset);
        display.third = line_slot_of(row.display_third.buffer, row.display_third.offset);
        display.head = line_slot_of(row.display_head.buffer, row.display_head.offset);
        PopupHooks hooks = line_list_hooks(rig);
        hooks.window = [](void* c, oa_ref32 slot) -> KingdomsWindow& {
            OA_CHECK(slot >= first_control_slot && slot < first_control_slot + 3);
            return line_rig(c).windows[(slot - first_control_slot) % 3];
        };
        hooks.desktop_lock = [](void* c) {
            return oa_ref32(line_rig(c).replay.take(draw_lines_calls_lock, {}).result.offset);
        };
        hooks.enter = [](void* c, oa_ref32 lock) {
            line_rig(c).replay.take(draw_lines_calls_enter, {plain(lock)});
            return 0u;
        };
        hooks.leave = [](void* c, oa_ref32 lock) {
            line_rig(c).replay.take(draw_lines_calls_leave, {plain(lock)});
        };
        hooks.width = [](void* c) {
            return int32_t(
                line_rig(c).replay.take(draw_lines_calls_desktop_width, {}).result.offset
            );
        };
        hooks.set_width = [](void* c, KingdomsWindow& window, int32_t width) {
            auto& rig = line_rig(c);
            const auto index = &window - rig.windows.data();
            rig.replay.take(
                draw_lines_calls_set_width,
                {at(draw_lines_controls, index * control_spacing), plain(width)}
            );
        };
        hooks.move = [](void* c, KingdomsWindow& window, int32_t x, int32_t y) {
            auto& rig = line_rig(c);
            const auto index = &window - rig.windows.data();
            rig.replay.take(
                draw_lines_calls_move,
                {at(draw_lines_controls, index * control_spacing), plain(x), plain(y)}
            );
        };
        hooks.draw = [](void* c, KingdomsWindow& window) {
            auto& rig = line_rig(c);
            const auto index = &window - rig.windows.data();
            rig.replay.take(
                draw_lines_calls_draw, {at(draw_lines_controls, index * control_spacing)}
            );
        };
        draw_moving_lines(display, std::bit_cast<float>(row.elapsed), hooks);
        OA_CHECK(rig.replay.finished());
        check_line(
            rig.line,
            line_after(
                before, draw_lines_changes, row.first_change, row.change_count, draw_lines_line
            )
        );
    }
}

constexpr int8_t console_buffer = 0;
constexpr int8_t console_control = 1;
static_assert(registration_console_console == console_buffer);
static_assert(registration_console_control == console_control);
static_assert(update_console_console == console_buffer);
static_assert(update_console_control == console_control);
static_assert(uint32_t(registration_console_calls_draw) == uint32_t(update_console_calls_draw));
static_assert(uint32_t(registration_console_calls_height) == uint32_t(update_console_calls_height));
static_assert(
    uint32_t(registration_console_calls_desktop_width) ==
    uint32_t(update_console_calls_desktop_width)
);
static_assert(uint32_t(registration_console_calls_fill) == uint32_t(update_console_calls_fill));
static_assert(uint32_t(registration_console_calls_dialog) == uint32_t(update_console_calls_dialog));

constexpr uint32_t console_draw = registration_console_calls_draw;
constexpr uint32_t console_height = registration_console_calls_height;
constexpr uint32_t console_width = registration_console_calls_desktop_width;
constexpr uint32_t console_fill = registration_console_calls_fill;
constexpr uint32_t console_dialog = registration_console_calls_dialog;
constexpr oa_ref32 console_child_slot = 1;

template <class Call>
struct ConsoleRig {
    Replay<Call> replay;
    KingdomsWindow control{};
    const KingdomsDialog* dialog{};
};

/// Runs one console routine against its recorded calls and checks the child's final enabled byte.
template <class Console, class Case, class Call, class Change, class Draw>
void run_console_case(const Case& row, const Call* calls, const Change* changes, Draw draw) {
    ConsoleRig<Call> rig{Replay<Call>(calls + row.first_call, row.call_count), {}, nullptr};
    rig.control.enabled = row.control_enabled;
    Console console{};
    console.child = console_child_slot;
    console.brush = int32_t(row.console_brush);
    PopupHooks hooks{};
    hooks.context = &rig;
    hooks.window = [](void* c, oa_ref32 slot) -> KingdomsWindow& {
        OA_CHECK(slot == console_child_slot);
        return static_cast<ConsoleRig<Call>*>(c)->control;
    };
    hooks.draw = [](void* c, KingdomsWindow& window) {
        auto& rig = *static_cast<ConsoleRig<Call>*>(c);
        OA_CHECK(&window == &rig.control && window.enabled == 1);
        rig.replay.take(console_draw, {at(console_control)});
    };
    hooks.height = [](void* c) {
        auto& rig = *static_cast<ConsoleRig<Call>*>(c);
        return int32_t(rig.replay.take(console_height, {}).result.offset);
    };
    hooks.width = [](void* c) {
        auto& rig = *static_cast<ConsoleRig<Call>*>(c);
        return int32_t(rig.replay.take(console_width, {}).result.offset);
    };
    hooks.fill = [](void* c, int32_t x, int32_t y, int32_t width, int32_t height, int32_t brush) {
        auto& rig = *static_cast<ConsoleRig<Call>*>(c);
        OA_CHECK(rig.control.enabled == 1);
        rig.replay.take(
            console_fill, {plain(x), plain(y), plain(width), plain(height), plain(brush)}
        );
    };
    hooks.draw_dialog = [](void* c, KingdomsDialog& dialog) {
        auto& rig = *static_cast<ConsoleRig<Call>*>(c);
        OA_CHECK(rig.control.enabled == 0);
        rig.replay.take(console_dialog, {at(console_buffer)});
        OA_CHECK(&dialog == rig.dialog);
    };
    rig.dialog = &console.window;
    draw(console, hooks);
    OA_CHECK(rig.replay.finished());
    uint8_t enabled = row.control_enabled;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const Change& change = changes[row.first_change + i];
        OA_CHECK(change.buffer == console_control && change.offset == 20);
        enabled = change.value;
    }
    OA_CHECK(rig.control.enabled == enabled);
}

void test_recorded_consoles() {
    for (const RegistrationConsoleCase& row : registration_console_cases) {
        run_console_case<RegistrationConsole>(
            row,
            registration_console_calls,
            registration_console_changes,
            [](RegistrationConsole& console, const PopupHooks& hooks) {
                draw_registration_console(console, hooks);
            }
        );
    }
    for (const UpdateConsoleCase& row : update_console_cases) {
        run_console_case<UpdateConsole>(
            row,
            update_console_calls,
            update_console_changes,
            [](UpdateConsole& console, const PopupHooks& hooks) {
                draw_update_console(console, hooks);
            }
        );
    }
}

struct PaneRig {
    KingdomsWindow control{};
    uint32_t requests{};
};

void test_recorded_pane_state() {
    for (const PaneStateCase& row : pane_state_cases) {
        PaneRig rig{};
        rig.control.state_index = row.control_state;
        rig.control.state_count = row.control_states;
        PaneControls pane{};
        pane.control = 1;
        PopupHooks hooks{};
        hooks.context = &rig;
        hooks.window = [](void* c, oa_ref32 slot) -> KingdomsWindow& {
            OA_CHECK(slot == 1);
            return static_cast<PaneRig*>(c)->control;
        };
        hooks.set_value = [](void* c, KingdomsWindow& window, int32_t value) {
            auto& rig = *static_cast<PaneRig*>(c);
            OA_CHECK(&window == &rig.control && value == 2);
            rig.requests += 1u;
            if (value >= 0 && value < window.state_count) {
                window.state_index = value;
            }
        };
        gui_disable_pane_whisper_icon(pane, hooks);
        OA_CHECK(rig.requests == 1u);
        std::array<uint8_t, 4> state{};
        std::memcpy(state.data(), &row.control_state, state.size());
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const PaneStateChange& change = pane_state_changes[row.first_change + i];
            OA_CHECK(change.buffer == pane_state_control && change.offset >= 60);
            OA_CHECK(change.offset < 64);
            state[change.offset - 60] = change.value;
        }
        int32_t expected{};
        std::memcpy(&expected, state.data(), state.size());
        OA_CHECK(rig.control.state_index == expected);
    }
}

constexpr uint32_t popup_pixel_buffer_bytes_unset = 0xffffffffu;

struct PopupRig {
    Replay<HelpPopupCall> replay;
    HelpPopup popup{};
    KingdomsListBox list{};
    KingdomsSlider slider{};
    std::array<uint8_t, 512> heap{};
    const char* text{};
    uint32_t pixel_bytes{popup_pixel_buffer_bytes_unset};
    uint32_t surfaces{};
};

PopupRig& popup_rig(void* context) {
    return *static_cast<PopupRig*>(context);
}

/// Takes the next call, first passing over the recorded allocations: the engine's records come
/// from the caller, so the only things to check are the sizes the program asked for.
const HelpPopupCall&
take_popup(PopupRig& rig, uint32_t kind, std::initializer_list<Arg> arguments) {
    while (const HelpPopupCall* next = rig.replay.peek()) {
        if (next->called == help_popup_calls_release_memory) {
            rig.replay.skip();
        } else if (next->called == help_popup_calls_allocate && next->argument_count == 1) {
            const int64_t bytes = next->arguments[0].offset;
            if (bytes == 152) {
                OA_CHECK(sizeof(KingdomsListBox) == 152u);
            } else if (bytes == 149) {
                OA_CHECK(sizeof(KingdomsSlider) == 149u);
            } else {
                rig.pixel_bytes = uint32_t(bytes);
            }
            rig.replay.skip();
        } else {
            break;
        }
    }
    return rig.replay.take(kind, arguments);
}

Arg popup_window(const PopupRig& rig, const KingdomsWindow& window) {
    if (&window == &rig.popup.window) {
        return at(help_popup_popup);
    }
    OA_CHECK(&window == &rig.list.window);
    return at(help_popup_heap);
}

void test_recorded_help_popup() {
    for (const HelpPopupCase& row : help_popup_cases) {
        PopupRig rig{Replay<HelpPopupCall>(help_popup_calls + row.first_call, row.call_count)};
        std::array<uint8_t, sizeof(HelpPopup)> popup_image{};
        popup_image.fill(0x55);
        std::array<uint8_t, sizeof(HelpPopup)> expected_popup = popup_image;
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const HelpPopupChange& change = help_popup_changes[row.first_change + i];
            if (change.buffer == help_popup_popup) {
                OA_CHECK(change.offset < expected_popup.size());
                expected_popup[change.offset] = change.value;
            } else {
                OA_CHECK(change.buffer == help_popup_heap && change.offset < rig.heap.size());
                rig.heap[change.offset] = change.value;
            }
        }
        std::memcpy(&rig.popup, popup_image.data(), popup_image.size());
        uint32_t calls_slot{};
        std::memcpy(&calls_slot, expected_popup.data(), sizeof calls_slot);
        char text[8] = "text";
        rig.text = text;
        PopupHooks hooks{};
        hooks.context = &rig;
        hooks.dialog =
            [](void* c, KingdomsDialog& window, uint32_t backdrop, uint8_t first, uint8_t second) {
                auto& rig = popup_rig(c);
                take_popup(
                    rig,
                    help_popup_calls_dialog,
                    {popup_window(rig, window), plain(backdrop), plain(first), plain(second)}
                );
                return &window;
            };
        hooks.graphics_lock = [](void* c) {
            return oa_ref32(take_popup(popup_rig(c), help_popup_calls_graphics, {}).result.offset);
        };
        hooks.acquire = [](void* c, oa_ref32 lock) {
            const auto& call = take_popup(popup_rig(c), help_popup_calls_acquire, {plain(lock)});
            OA_CHECK(call.result.buffer == help_popup_renderer);
            return 512u;
        };
        hooks.release = [](void* c, oa_ref32 lock) {
            take_popup(popup_rig(c), help_popup_calls_release, {plain(lock)});
        };
        hooks.property = [](void* c, oa_ref32 renderer, uint32_t key) {
            OA_CHECK(renderer == 512);
            return uint32_t(
                take_popup(
                    popup_rig(c), help_popup_calls_property, {at(help_popup_renderer), plain(key)}
                )
                    .result.offset
            );
        };
        hooks.surface = [](void* c,
                           oa_ref32 renderer,
                           uint32_t kind,
                           uint32_t width,
                           uint32_t height,
                           std::span<const uint16_t> pixels,
                           uint32_t a,
                           uint32_t b) {
            auto& rig = popup_rig(c);
            OA_CHECK(renderer == 512);
            const auto& call = take_popup(
                rig,
                help_popup_calls_surface,
                {at(help_popup_renderer),
                 plain(kind),
                 plain(width),
                 plain(height),
                 at(help_popup_heap),
                 plain(a),
                 plain(b)}
            );
            OA_CHECK(pixels.size() * 2u == rig.pixel_bytes);
            for (const uint16_t pixel : pixels) {
                OA_CHECK(pixel == (rig.surfaces == 0 ? 0x8000 : 0xb148));
            }
            rig.surfaces += 1u;
            return oa_ref32(call.result.offset);
        };
        hooks.init_list = [](void* c, KingdomsListBox& list) {
            take_popup(popup_rig(c), help_popup_calls_list, {at(help_popup_heap)});
            return &list;
        };
        hooks.place_list = [](void* c,
                              KingdomsListBox* list,
                              int32_t x,
                              int32_t y,
                              int32_t width,
                              int32_t height,
                              KingdomsDialog& parent,
                              uint8_t enabled) {
            auto& rig = popup_rig(c);
            OA_CHECK(list == &rig.list);
            take_popup(
                rig,
                help_popup_calls_bounds,
                {at(help_popup_heap),
                 plain(x),
                 plain(y),
                 plain(width),
                 plain(height),
                 popup_window(rig, parent),
                 plain(enabled)}
            );
        };
        hooks.init_slider = [](void* c, KingdomsSlider& slider) {
            take_popup(popup_rig(c), help_popup_calls_slider, {at(help_popup_heap)});
            return &slider;
        };
        hooks.place_slider = [](void* c,
                                KingdomsSlider* slider,
                                const char* name,
                                int32_t x,
                                int32_t y,
                                int32_t width,
                                int32_t height,
                                KingdomsListBox* list,
                                uint8_t enabled) {
            auto& rig = popup_rig(c);
            OA_CHECK(slider == &rig.slider && list == &rig.list);
            OA_CHECK(std::string_view(name) == "slider");
            take_popup(
                rig,
                help_popup_calls_name,
                {at(help_popup_heap),
                 at(-3),
                 plain(x),
                 plain(y),
                 plain(width),
                 plain(height),
                 at(help_popup_heap),
                 plain(enabled)}
            );
        };
        hooks.load_dialog = [](void* c, KingdomsDialog& dialog, const char* file) {
            auto& rig = popup_rig(c);
            OA_CHECK(std::string_view(file) == "RC1Line.gui");
            take_popup(rig, help_popup_calls_file, {popup_window(rig, dialog), at(-3)});
        };
        hooks.wrap = [](void* c,
                        const char* text,
                        uint32_t width,
                        KingdomsListBox& list,
                        uint8_t flag,
                        const char* font,
                        int32_t style) {
            auto& rig = popup_rig(c);
            OA_CHECK(text == rig.text);
            OA_CHECK(std::string_view(font) == "B_Times New Roman (100).gaf");
            take_popup(
                rig,
                help_popup_calls_wrap,
                {at(help_popup_words),
                 plain(width),
                 at(help_popup_heap),
                 plain(flag),
                 at(-3),
                 plain(style)}
            );
            std::memcpy(&list.item_count, rig.heap.data() + 125, sizeof list.item_count);
        };
        hooks.layout = [](void* c, KingdomsListBox&) {
            take_popup(popup_rig(c), help_popup_calls_layout, {at(help_popup_heap)});
        };
        hooks.desktop_lock = [](void* c) {
            return oa_ref32(take_popup(popup_rig(c), help_popup_calls_lock, {}).result.offset);
        };
        hooks.enter = [](void* c, oa_ref32 lock) {
            take_popup(popup_rig(c), help_popup_calls_enter, {plain(lock)});
            return 0u;
        };
        hooks.leave = [](void* c, oa_ref32 lock) {
            take_popup(popup_rig(c), help_popup_calls_leave, {plain(lock)});
        };
        hooks.height = [](void* c) {
            return int32_t(take_popup(popup_rig(c), help_popup_calls_height, {}).result.offset);
        };
        hooks.width = [](void* c) {
            return int32_t(
                take_popup(popup_rig(c), help_popup_calls_desktop_width, {}).result.offset
            );
        };
        hooks.set_height = [](void* c, KingdomsWindow& window, int32_t height) {
            auto& rig = popup_rig(c);
            take_popup(
                rig, help_popup_calls_set_height, {popup_window(rig, window), plain(height)}
            );
        };
        hooks.set_width = [](void* c, KingdomsWindow& window, int32_t width) {
            auto& rig = popup_rig(c);
            take_popup(rig, help_popup_calls_set_width, {popup_window(rig, window), plain(width)});
        };
        hooks.move = [](void* c, KingdomsWindow& window, int32_t x, int32_t y) {
            auto& rig = popup_rig(c);
            take_popup(rig, help_popup_calls_move, {popup_window(rig, window), plain(x), plain(y)});
        };
        hooks.captured = [](void* c) {
            return oa_ref32(take_popup(popup_rig(c), help_popup_calls_captured, {}).result.offset);
        };
        hooks.capture = [](void* c, KingdomsDialog& dialog) {
            auto& rig = popup_rig(c);
            take_popup(rig, help_popup_calls_capture, {popup_window(rig, dialog)});
        };
        auto* result = gui_load_chat_line(
            rig.popup,
            text,
            row.x,
            row.y,
            row.width,
            row.forward,
            row.timed,
            calls_slot,
            {1024, &rig.list, &rig.slider},
            hooks
        );
        while (const HelpPopupCall* rest = rig.replay.peek()) {
            OA_CHECK(rest->called == help_popup_calls_release_memory);
            rig.replay.skip();
        }
        OA_CHECK(result == &rig.popup);
        OA_CHECK(rig.replay.finished());
        OA_CHECK(rig.surfaces == 2u);
        OA_CHECK(rig.popup.list == 1024u);
        std::array<uint8_t, sizeof(HelpPopup)> actual{};
        std::memcpy(actual.data(), &rig.popup, actual.size());
        for (size_t i = 0; i < actual.size(); ++i) {
            if (i >= offsetof(HelpPopup, list) &&
                i < offsetof(HelpPopup, list) + sizeof(oa_ref32)) {
                continue;
            }
            OA_CHECK(actual[i] == expected_popup[i]);
        }
        std::array<uint8_t, sizeof(KingdomsListBox)> list_bytes{};
        std::memcpy(list_bytes.data(), &rig.list, list_bytes.size());
        for (size_t i = 0; i < list_bytes.size(); ++i) {
            // The program's one scratch area holds the pixels first and the list over them.
            if (i >= rig.pixel_bytes) {
                OA_CHECK(list_bytes[i] == rig.heap[i]);
            }
        }
    }
}
} // namespace

int main() {
    test_line_timers_and_drawing();
    test_line_boundaries();
    test_zero_and_unordered_timers();
    test_consoles_and_pane();
#ifndef _WIN32
    test_missing_node_service();
#endif
    test_popup_placement();
    test_recorded_advance_lines();
    test_recorded_draw_lines();
    test_recorded_consoles();
    test_recorded_pane_state();
    test_recorded_help_popup();
    return oa::test::check_exit_status();
}
