// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// List rows, control streams, edit keys and the caret.

#include "oa/kingdoms/ui/gui/list_edit.hpp"

#include "oa/boneyards/operations.hpp"
#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/gadget_panel.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set qnynzkyrkh, 4 cases. Do not edit by hand.
enum FocusByteBuffer : int8_t { focus_byte_edit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusByteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FocusByteCase {
    const char* name{};
    FocusByteRef self{};
    uint32_t eax{};
    uint8_t edit_active{};
    uint32_t result{};
};

inline constexpr FocusByteCase focus_byte_cases[] = {
    {"zero", {focus_byte_edit, 0}, 287453952u, 0u, 287453952u},
    {"one", {focus_byte_edit, 0}, 287453952u, 1u, 287453953u},
    {"full", {focus_byte_edit, 0}, 287453952u, 255u, 287454207u},
    {"sixteen", {focus_byte_edit, 0}, 287453952u, 16u, 287453968u},
};
// End of reference cases qnynzkyrkh.

// Reference cases, generated: set hrqgvvrqrv, 3 cases. Do not edit by hand.
enum CaretColourBuffer : int8_t { caret_colour_edit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaretColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CaretColourCase {
    const char* name{};
    CaretColourRef self{};
    uint32_t edit_colour{};
    uint32_t result{};
};

inline constexpr CaretColourCase caret_colour_cases[] = {
    {"zero", {caret_colour_edit, 0}, 0u, 0u},
    {"all bits", {caret_colour_edit, 0}, 4294967295u, 4294967295u},
    {"mixed", {caret_colour_edit, 0}, 16909060u, 16909060u},
};
// End of reference cases hrqgvvrqrv.

// Reference cases, generated: set mhtyzkhqpq, 17 cases. Do not edit by hand.
enum SelectRowBuffer : int8_t { select_row_list };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectRowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectRowCase {
    const char* name{};
    SelectRowRef self{};
    int32_t index{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selection{};
    int32_t list_page{};
    /// Index into select_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into select_row_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectRowCase select_row_cases[] = {
    {"clamp low", {select_row_list, 0}, -1, 5, 1, 3, 4, 0, 2, 0, 2},
    {"clamp high", {select_row_list, 0}, 10, 5, 0, 0, 2, 2, 2, 2, 2},
    {"same row", {select_row_list, 0}, 2, 5, 0, 2, 1, 4, 0, 4, 0},
    {"empty", {select_row_list, 0}, 0, 0, 0, 1, 0, 4, 8, 4, 2},
    {"clamp to current", {select_row_list, 0}, -5, 3, 0, 0, 0, 12, 0, 6, 0},
    {"keep span", {select_row_list, 0}, 1, 4, 3, 0, 3, 12, 2, 6, 2},
    {"page zero", {select_row_list, 0}, 1, 4, 0, 0, 0, 14, 2, 8, 2},
    {"past window", {select_row_list, 0}, 3, 5, 0, 0, 2, 16, 2, 10, 2},
    {"negative page", {select_row_list, 0}, 1, 10, 5, 0, 0, 18, 2, 12, 2},
    {"high is current", {select_row_list, 0}, 100, 3, 1, 2, 1, 20, 0, 14, 0},
    {"negative count", {select_row_list, 0}, 0, -1, 0, 5, 0, 20, 8, 14, 2},
    {"window exact", {select_row_list, 0}, 2, 5, 0, 0, 2, 28, 2, 16, 2},
    {"exact count", {select_row_list, 0}, 5, 5, 0, 0, 1, 30, 2, 18, 2},
    {"one past page", {select_row_list, 0}, 2, 4, 0, 3, 2, 32, 2, 20, 2},
    {"wrapped span", {select_row_list, 0}, 6, 10, (-2147483647 - 1), 1, 6, 34, 3, 22, 2},
    {"wrapped end", {select_row_list, 0}, 4, 10, 0, 3, 2147483645, 37, 2, 24, 2},
    {"minimum count", {select_row_list, 0}, 0, (-2147483647 - 1), 0, 1, 3, 39, 8, 26, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectRowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectRowChange select_row_changes[] = {
    {select_row_list, 129, 0x00}, {select_row_list, 133, 0x00}, {select_row_list, 129, 0x02},
    {select_row_list, 133, 0x04}, {select_row_list, 129, 0xff}, {select_row_list, 130, 0xff},
    {select_row_list, 131, 0xff}, {select_row_list, 132, 0xff}, {select_row_list, 133, 0xff},
    {select_row_list, 134, 0xff}, {select_row_list, 135, 0xff}, {select_row_list, 136, 0xff},
    {select_row_list, 129, 0x01}, {select_row_list, 133, 0x01}, {select_row_list, 129, 0x01},
    {select_row_list, 133, 0x01}, {select_row_list, 129, 0x02}, {select_row_list, 133, 0x03},
    {select_row_list, 129, 0x01}, {select_row_list, 133, 0x01}, {select_row_list, 129, 0xfe},
    {select_row_list, 130, 0xff}, {select_row_list, 131, 0xff}, {select_row_list, 132, 0xff},
    {select_row_list, 133, 0xfe}, {select_row_list, 134, 0xff}, {select_row_list, 135, 0xff},
    {select_row_list, 136, 0xff}, {select_row_list, 129, 0x02}, {select_row_list, 133, 0x02},
    {select_row_list, 129, 0x03}, {select_row_list, 133, 0x04}, {select_row_list, 129, 0x01},
    {select_row_list, 133, 0x02}, {select_row_list, 129, 0x06}, {select_row_list, 132, 0x00},
    {select_row_list, 133, 0x06}, {select_row_list, 129, 0x04}, {select_row_list, 133, 0x04},
    {select_row_list, 129, 0xfc}, {select_row_list, 130, 0xff}, {select_row_list, 131, 0xff},
    {select_row_list, 132, 0x7f}, {select_row_list, 133, 0xff}, {select_row_list, 134, 0xff},
    {select_row_list, 135, 0xff}, {select_row_list, 136, 0x7f},
};

enum SelectRowCalled : uint8_t { select_row_calls_layout, select_row_calls_notice };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectRowCall {
    SelectRowCalled called{};
    uint8_t argument_count{};
    SelectRowRef arguments[1]{};
    SelectRowRef result{};
};

inline constexpr SelectRowCall select_row_calls[] = {
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_layout, 1, {{select_row_list, 0}}, {-1, 0}},
    {select_row_calls_notice, 1, {{select_row_list, 0}}, {-1, 0}},
};
// End of reference cases mhtyzkhqpq.

// Reference cases, generated: set pqqknxgjjz, 15 cases. Do not edit by hand.
enum FirstChildHitBuffer : int8_t {
    first_child_hit_list,
    first_child_hit_list_vt,
    first_child_hit_kids,
    first_child_hit_child0,
    first_child_hit_child1,
    first_child_hit_child_vt,
    first_child_hit_mark,
    first_child_hit_parent
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FirstChildHitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FirstChildHitCase {
    const char* name{};
    FirstChildHitRef self{};
    int32_t x{};
    int32_t y{};
    FirstChildHitRef list_calls{};
    FirstChildHitRef list_begin{};
    FirstChildHitRef list_end{};
    uint8_t list_enabled{};
    FirstChildHitRef list_parent{};
    uint32_t list_vt_accept{};
    FirstChildHitRef kids_first{};
    FirstChildHitRef kids_second{};
    FirstChildHitRef child0_calls{};
    FirstChildHitRef child1_calls{};
    uint32_t child_vt_hit{};
    uint8_t parent_enabled{};
    FirstChildHitRef result{};
    /// Index into first_child_hit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into first_child_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FirstChildHitCase first_child_hit_cases[] = {
    {"list refuses",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {-1, 0},
     {-1, 0},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     0,
     0,
     0,
     1},
    {"parent hidden",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {-1, 0},
     {-1, 0},
     1u,
     {first_child_hit_parent, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     0,
     0,
     1,
     1},
    {"no children",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {-1, 0},
     {-1, 0},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     2,
     1},
    {"empty span",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 0},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     3,
     1},
    {"short span",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 2},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     4,
     1},
    {"one byte",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 1},
     1u,
     {-1, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {-1, 0},
     {first_child_hit_child_vt, 0},
     {-1, 0},
     15656976u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     5,
     1},
    {"null child",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 4},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     6,
     1},
    {"child hit",
     {first_child_hit_list, 0},
     -1,
     1000,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 4},
     1u,
     {-1, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {-1, 0},
     {first_child_hit_child_vt, 0},
     {-1, 0},
     15656976u,
     0u,
     {first_child_hit_mark, 0},
     0,
     0,
     7,
     2},
    {"second child",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 8},
     1u,
     {-1, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {first_child_hit_child1, 0},
     {first_child_hit_child_vt, 0},
     {first_child_hit_child_vt, 0},
     15656976u,
     0u,
     {first_child_hit_mark, 0},
     0,
     0,
     9,
     3},
    {"accept high byte",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {-1, 0},
     {-1, 0},
     1u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     0,
     0,
     12,
     1},
    {"list disabled",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     12852496u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0u,
     {-1, 0},
     0,
     0,
     13,
     1},
    {"child misses",
     {first_child_hit_list, 0},
     8,
     2,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 4},
     1u,
     {-1, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {-1, 0},
     {first_child_hit_child_vt, 0},
     {-1, 0},
     15656976u,
     0u,
     {first_child_hit_list, 0},
     0,
     0,
     14,
     2},
    {"first wins",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 8},
     1u,
     {first_child_hit_parent, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {first_child_hit_child1, 0},
     {first_child_hit_child_vt, 0},
     {first_child_hit_child_vt, 0},
     15656976u,
     1u,
     {first_child_hit_child1, 0},
     0,
     0,
     16,
     2},
    {"empty slot before hit",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 8},
     1u,
     {first_child_hit_parent, 0},
     12852496u,
     {-1, 0},
     {first_child_hit_child1, 0},
     {first_child_hit_child_vt, 0},
     {first_child_hit_child_vt, 0},
     15656976u,
     1u,
     {first_child_hit_child1, 0},
     0,
     0,
     18,
     2},
    {"first child shortens the list",
     {first_child_hit_list, 0},
     3,
     9,
     {first_child_hit_list_vt, 0},
     {first_child_hit_kids, 0},
     {first_child_hit_kids, 8},
     1u,
     {-1, 0},
     12852496u,
     {first_child_hit_child0, 0},
     {first_child_hit_child1, 0},
     {first_child_hit_child_vt, 0},
     {first_child_hit_child_vt, 0},
     15656976u,
     0u,
     {first_child_hit_list, 0},
     0,
     1,
     20,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FirstChildHitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FirstChildHitChange first_child_hit_changes[] = {
    {first_child_hit_list, 52, 0x04},
};

enum FirstChildHitCalled : uint8_t { first_child_hit_calls_accept, first_child_hit_calls_child };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FirstChildHitCall {
    FirstChildHitCalled called{};
    uint8_t argument_count{};
    FirstChildHitRef arguments[3]{};
    FirstChildHitRef result{};
};

inline constexpr FirstChildHitCall first_child_hit_calls[] = {
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept,
     3,
     {{first_child_hit_list, 0}, {-1, 4294967295}, {-1, 1000}},
     {-1, 1}},
    {first_child_hit_calls_child,
     3,
     {{first_child_hit_child0, 0}, {-1, 4294967295}, {-1, 1000}},
     {first_child_hit_mark, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_child, 3, {{first_child_hit_child0, 0}, {-1, 3}, {-1, 9}}, {-1, 0}},
    {first_child_hit_calls_child,
     3,
     {{first_child_hit_child1, 0}, {-1, 3}, {-1, 9}},
     {first_child_hit_mark, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 256}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 8}, {-1, 2}}, {-1, 1}},
    {first_child_hit_calls_child, 3, {{first_child_hit_child0, 0}, {-1, 8}, {-1, 2}}, {-1, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_child,
     3,
     {{first_child_hit_child0, 0}, {-1, 3}, {-1, 9}},
     {first_child_hit_child1, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_child,
     3,
     {{first_child_hit_child1, 0}, {-1, 3}, {-1, 9}},
     {first_child_hit_child1, 0}},
    {first_child_hit_calls_accept, 3, {{first_child_hit_list, 0}, {-1, 3}, {-1, 9}}, {-1, 1}},
    {first_child_hit_calls_child, 3, {{first_child_hit_child0, 0}, {-1, 3}, {-1, 9}}, {-1, 0}},
};
// End of reference cases pqqknxgjjz.

// Reference cases, generated: set wkkwvrzqgr, 24 cases. Do not edit by hand.
enum ListKeyBuffer : int8_t {
    list_key_list,
    list_key_list_vt,
    list_key_message,
    list_key_parent,
    list_key_parent_vt
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListKeyCase {
    const char* name{};
    ListKeyRef self{};
    ListKeyRef note{};
    ListKeyRef list_calls{};
    int32_t list_count{};
    int32_t list_top{};
    int32_t list_selection{};
    int32_t list_page{};
    ListKeyRef list_parent{};
    uint32_t list_vt_choose{};
    int32_t message_kind{};
    int32_t message_key{};
    ListKeyRef parent_calls{};
    uint32_t parent_vt_handle{};
    uint32_t result{};
    /// Index into list_key_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into list_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ListKeyCase list_key_cases[] = {
    {"null message",
     {list_key_list, 0},
     {-1, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     0,
     0,
     {list_key_parent_vt, 0},
     9860624u,
     0u,
     0,
     0,
     0,
     0},
    {"home",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     1,
     2,
     3,
     {list_key_parent, 0},
     12851984u,
     6,
     399,
     {list_key_parent_vt, 0},
     9860624u,
     513u,
     0,
     0,
     0,
     1},
    {"end",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     0,
     0,
     {list_key_parent, 0},
     12851984u,
     6,
     400,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     0,
     0,
     1,
     1},
    {"end empty",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     0,
     0,
     0,
     0,
     {list_key_parent, 0},
     12851984u,
     6,
     400,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     0,
     0,
     2,
     1},
    {"page up",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     9,
     1,
     5,
     4,
     {list_key_parent, 0},
     12851984u,
     6,
     401,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     0,
     1,
     3,
     2},
    {"page down",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     12,
     1,
     5,
     4,
     {list_key_parent, 0},
     12851984u,
     6,
     402,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     1,
     2,
     5,
     2},
    {"key 403",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     403,
     {list_key_parent_vt, 0},
     9860624u,
     127u,
     3,
     0,
     7,
     1},
    {"up at zero",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     0,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     404,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     0,
     8,
     0},
    {"up below",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     -1,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     404,
     {list_key_parent_vt, 0},
     9860624u,
     4294967041u,
     3,
     0,
     8,
     0},
    {"up moves",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     3,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     404,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     0,
     8,
     1},
    {"key 405",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     405,
     {list_key_parent_vt, 0},
     9860624u,
     255u,
     3,
     0,
     9,
     1},
    {"down at end",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     6,
     0,
     5,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     406,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     0,
     10,
     0},
    {"down high",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     257,
     0,
     256,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     406,
     {list_key_parent_vt, 0},
     9860624u,
     257u,
     3,
     0,
     10,
     0},
    {"down moves",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     6,
     0,
     4,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     406,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     0,
     10,
     1},
    {"other type",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     5,
     399,
     {list_key_parent_vt, 0},
     9860624u,
     127u,
     3,
     0,
     11,
     1},
    {"key below",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     398,
     {list_key_parent_vt, 0},
     9860624u,
     127u,
     3,
     0,
     12,
     1},
    {"key above",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     0,
     1,
     2,
     {list_key_parent, 0},
     12851984u,
     6,
     407,
     {list_key_parent_vt, 0},
     9860624u,
     127u,
     3,
     0,
     13,
     1},
    {"r695",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     4,
     2,
     0,
     3,
     {list_key_parent, 0},
     12851984u,
     6,
     401,
     {list_key_parent_vt, 0},
     9860624u,
     4294967041u,
     3,
     0,
     14,
     0},
    {"r910",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     1,
     5,
     0,
     28,
     {list_key_parent, 0},
     12851984u,
     6,
     401,
     {list_key_parent_vt, 0},
     9860624u,
     4294967041u,
     3,
     0,
     14,
     0},
    {"up from one",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     7,
     0,
     1,
     4,
     {list_key_parent, 0},
     12851984u,
     6,
     404,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     0,
     14,
     1},
    {"page down wraps",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     12,
     2,
     7,
     2147483647,
     {list_key_parent, 0},
     12851984u,
     6,
     402,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     3,
     3,
     15,
     2},
    {"page up wraps",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     8,
     0,
     -4,
     2147483647,
     {list_key_parent, 0},
     12851984u,
     6,
     401,
     {list_key_parent_vt, 0},
     9860624u,
     1u,
     6,
     5,
     17,
     2},
    {"parent declines",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     1,
     2,
     4,
     {list_key_parent, 0},
     12851984u,
     6,
     405,
     {list_key_parent_vt, 0},
     9860624u,
     256u,
     11,
     0,
     19,
     1},
    {"no parent",
     {list_key_list, 0},
     {list_key_message, 0},
     {list_key_list_vt, 0},
     5,
     1,
     2,
     4,
     {-1, 0},
     12851984u,
     6,
     403,
     {-1, 0},
     0u,
     939528704u,
     11,
     0,
     20,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ListKeyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ListKeyChange list_key_changes[] = {
    {list_key_list, 133, 0x01},
    {list_key_list, 129, 0x08},
    {list_key_list, 133, 0x09},
    {list_key_list, 129, 0x0e},
    {list_key_list, 132, 0x80},
    {list_key_list, 133, 0x00},
    {list_key_list, 129, 0x07},
    {list_key_list, 133, 0x07},
    {list_key_list, 134, 0x00},
    {list_key_list, 135, 0x00},
    {list_key_list, 136, 0x00},
};

enum ListKeyCalled : uint8_t {
    list_key_calls_choose,
    list_key_calls_pass,
    list_key_calls_layout,
    list_key_calls_notice
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListKeyCall {
    ListKeyCalled called{};
    uint8_t argument_count{};
    ListKeyRef arguments[2]{};
    ListKeyRef result{};
};

inline constexpr ListKeyCall list_key_calls[] = {
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 0}}, {-1, 512}},
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 4}}, {-1, 0}},
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 4294967295}}, {-1, 0}},
    {list_key_calls_layout, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_notice, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_layout, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_notice, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 127}},
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 2}}, {-1, 0}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 255}},
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 5}}, {-1, 0}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 127}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 127}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 127}},
    {list_key_calls_choose, 2, {{list_key_list, 0}, {-1, 0}}, {-1, 0}},
    {list_key_calls_layout, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_notice, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_layout, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_notice, 1, {{list_key_list, 0}}, {-1, 0}},
    {list_key_calls_pass, 2, {{list_key_parent, 0}, {list_key_message, 0}}, {-1, 256}},
};
// End of reference cases wkkwvrzqgr.

// Reference cases, generated: set zghkrqxvxr, 17 cases. Do not edit by hand.
enum EditKeyBuffer : int8_t { edit_key_edit, edit_key_table, edit_key_msg };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditKeyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditKeyCase {
    const char* name{};
    EditKeyRef self{};
    EditKeyRef msg_ref{};
    EditKeyRef edit_calls{};
    int32_t edit_selection_start{};
    int32_t edit_selection_end{};
    uint8_t edit_notifies_typing{};
    uint8_t edit_enabled{};
    int32_t edit_state{};
    uint32_t table_changed{};
    uint32_t table_takes{};
    int32_t msg_code{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into edit_key_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditKeyCase edit_key_cases[] = {
    {"letter over a selection, typing noticed",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     1,
     3,
     1u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     65,
     1u,
     0,
     4},
    {"letter, nothing selected",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     66,
     1u,
     4,
     2},
    {"end with shift",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     400,
     1u,
     6,
     3},
    {"left with control",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     403,
     1u,
     9,
     4},
    {"right without control",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     405,
     1u,
     13,
     4},
    {"backspace, nothing selected",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     8,
     1u,
     17,
     2},
    {"delete over a selection",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     398,
     1u,
     19,
     2},
    {"home without shift",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     399,
     1u,
     21,
     3},
    {"a key the edit leaves",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     31,
     939528704u,
     24,
     1},
    {"left without control",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     403,
     1u,
     25,
     4},
    {"right with control",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     405,
     1u,
     29,
     4},
    {"no message",
     {edit_key_edit, 0},
     {-1, 0},
     {edit_key_table, 0},
     0,
     0,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     65,
     2863267840u,
     33,
     0},
    {"left without shift",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     403,
     1u,
     33,
     4},
    {"delete forward",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     398,
     1u,
     37,
     2},
    {"disabled edit",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     0u,
     0,
     15416336u,
     8900624u,
     6,
     88,
     1u,
     39,
     2},
    {"last typed byte",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     255,
     1u,
     41,
     2},
    {"above typed range",
     {edit_key_edit, 0},
     {edit_key_msg, 0},
     {edit_key_table, 0},
     2,
     2,
     0u,
     1u,
     1,
     15416336u,
     8900624u,
     6,
     256,
     939528704u,
     43,
     1},
};

enum EditKeyCalled : uint8_t {
    edit_key_calls_takes,
    edit_key_calls_changed,
    edit_key_calls_erase_selection,
    edit_key_calls_insert,
    edit_key_calls_key_is_down,
    edit_key_calls_move_end,
    edit_key_calls_erase_char,
    edit_key_calls_move_home,
    edit_key_calls_move_left,
    edit_key_calls_move_word_left,
    edit_key_calls_move_right,
    edit_key_calls_move_word_right
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditKeyCall {
    EditKeyCalled called{};
    uint8_t argument_count{};
    EditKeyRef arguments[2]{};
    EditKeyRef result{};
};

inline constexpr EditKeyCall edit_key_calls[] = {
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 65}}, {-1, 1}},
    {edit_key_calls_erase_selection, 1, {{edit_key_edit, 0}}, {-1, 0}},
    {edit_key_calls_insert, 2, {{edit_key_edit, 0}, {-1, 65}}, {-1, 0}},
    {edit_key_calls_changed, 1, {{edit_key_edit, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 66}}, {-1, 1}},
    {edit_key_calls_insert, 2, {{edit_key_edit, 0}, {-1, 66}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 400}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {edit_key_calls_move_end, 2, {{edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 403}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 1}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {edit_key_calls_move_word_left, 2, {{edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 405}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {edit_key_calls_move_right, 2, {{edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 8}}, {-1, 0}},
    {edit_key_calls_erase_char, 2, {{edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 398}}, {-1, 0}},
    {edit_key_calls_erase_selection, 1, {{edit_key_edit, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 399}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {edit_key_calls_move_home, 2, {{edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 31}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 403}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {edit_key_calls_move_left, 2, {{edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 405}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 1}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {edit_key_calls_move_word_right, 2, {{edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 403}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 409}}, {-1, 0}},
    {edit_key_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {edit_key_calls_move_left, 2, {{edit_key_edit, 0}, {-1, 0}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 398}}, {-1, 0}},
    {edit_key_calls_erase_char, 2, {{edit_key_edit, 0}, {-1, 1}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 88}}, {-1, 1}},
    {edit_key_calls_insert, 2, {{edit_key_edit, 0}, {-1, 88}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 255}}, {-1, 1}},
    {edit_key_calls_insert, 2, {{edit_key_edit, 0}, {-1, 255}}, {-1, 0}},
    {edit_key_calls_takes, 2, {{edit_key_edit, 0}, {-1, 256}}, {-1, 0}},
};
// End of reference cases zghkrqxvxr.

// Reference cases, generated: set nvmqshhgyn, 12 cases. Do not edit by hand.
enum DrawBandBuffer : int8_t { draw_band_edit };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawBandRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawBandCase {
    const char* name{};
    DrawBandRef self{};
    int32_t edit_left{};
    int32_t edit_top{};
    int32_t edit_width{};
    int32_t edit_content{};
    uint32_t edit_font{};
    uint32_t edit_colour{};
    int32_t edit_band{};
    int32_t edit_inset{};
    /// Index into draw_band_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawBandCase draw_band_cases[] = {
    {"fits", {draw_band_edit, 0}, 4, 8, 100, 30, 7u, 16909060u, 10, 6, 0, 2},
    {"font height", {draw_band_edit, 0}, 4, 8, 100, 30, 7u, 16909060u, -1, 6, 2, 3},
    {"font too wide", {draw_band_edit, 0}, 4, 8, 100, 30, 7u, 16909060u, -1, 6, 5, 2},
    {"exact fit", {draw_band_edit, 0}, 4, 8, 100, 30, 7u, 16909060u, 10, 6, 7, 2},
    {"toward zero", {draw_band_edit, 0}, 8, 5, 80, 0, 7u, 16909060u, 1, 0, 9, 2},
    {"inset shift", {draw_band_edit, 0}, 0, 0, 10, 10, 1u, 1u, 10, 1, 11, 1},
    {"negative run", {draw_band_edit, 0}, 0, 0, 10, 10, 1u, 255u, 4, 0, 12, 2},
    {"font minus two", {draw_band_edit, 0}, 0, 0, 40, 11, 9u, 3u, -1, 0, 14, 3},
    {"low run", {draw_band_edit, 0}, 1, 2, 100, 8, 1u, 4u, 2, 0, 17, 2},
    {"wrapped centre",
     {draw_band_edit, 0},
     2147483647,
     2147483647,
     100,
     20,
     7u,
     16909060u,
     10,
     6,
     19,
     2},
    {"wrapped height",
     {draw_band_edit, 0},
     4,
     8,
     100,
     (-2147483647 - 1),
     7u,
     16909060u,
     10,
     6,
     21,
     2},
    {"wrapped width",
     {draw_band_edit, 0},
     4,
     8,
     (-2147483647 - 1),
     30,
     7u,
     16909060u,
     10,
     2,
     23,
     2},
};

enum DrawBandCalled : uint8_t {
    draw_band_calls_measure,
    draw_band_calls_line,
    draw_band_calls_paint
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawBandCall {
    DrawBandCalled called{};
    uint8_t argument_count{};
    DrawBandRef arguments[5]{};
    DrawBandRef result{};
};

inline constexpr DrawBandCall draw_band_calls[] = {
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 20}},
    {draw_band_calls_paint, 5, {{-1, 28}, {-1, 18}, {-1, 2}, {-1, 10}, {-1, 16909060}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 20}},
    {draw_band_calls_line, 1, {{-1, 7}}, {-1, 12}},
    {draw_band_calls_paint, 5, {{-1, 28}, {-1, 18}, {-1, 2}, {-1, 10}, {-1, 16909060}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 89}},
    {draw_band_calls_line, 1, {{-1, 7}}, {-1, 12}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 88}},
    {draw_band_calls_paint, 5, {{-1, 96}, {-1, 18}, {-1, 2}, {-1, 10}, {-1, 16909060}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 0}},
    {draw_band_calls_paint, 5, {{-1, 6}, {-1, 5}, {-1, 2}, {-1, 1}, {-1, 16909060}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 9}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 4294967295}},
    {draw_band_calls_paint, 5, {{-1, 4294967293}, {-1, 3}, {-1, 2}, {-1, 4}, {-1, 255}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 1}},
    {draw_band_calls_line, 1, {{-1, 9}}, {-1, 5}},
    {draw_band_calls_paint, 5, {{-1, 4294967295}, {-1, 4}, {-1, 2}, {-1, 3}, {-1, 3}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 2147483648}},
    {draw_band_calls_paint, 5, {{-1, 2147483647}, {-1, 5}, {-1, 2}, {-1, 2}, {-1, 4}}, {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 20}},
    {draw_band_calls_paint,
     5,
     {{-1, 2147483671}, {-1, 2147483652}, {-1, 2}, {-1, 10}, {-1, 16909060}},
     {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 20}},
    {draw_band_calls_paint,
     5,
     {{-1, 28}, {-1, 1073741827}, {-1, 2}, {-1, 10}, {-1, 16909060}},
     {-1, 0}},
    {draw_band_calls_measure, 1, {{draw_band_edit, 0}}, {-1, 20}},
    {draw_band_calls_paint, 5, {{-1, 24}, {-1, 18}, {-1, 2}, {-1, 10}, {-1, 16909060}}, {-1, 0}},
};
// End of reference cases nvmqshhgyn.

// Reference cases, generated: set xjxwnvzkph, 3 cases. Do not edit by hand.
enum SliderWriteBuffer : int8_t {
    slider_write_widget,
    slider_write_stream,
    slider_write_format,
    slider_write_held,
    slider_write_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SliderWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SliderWriteCase {
    const char* name{};
    SliderWriteRef self{};
    SliderWriteRef out{};
    int32_t widget_a{};
    int32_t widget_b{};
    int32_t widget_c{};
    int32_t widget_d{};
    int32_t widget_e{};
    SliderWriteRef stream_calls{};
    uint32_t stream_state{};
    SliderWriteRef stream_buffer{};
    SliderWriteRef held_vt{};
    uint32_t slot_put{};
    /// Index into slider_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SliderWriteCase slider_write_cases[] = {
    {"rejected",
     {slider_write_widget, 0},
     {slider_write_stream, 0},
     10,
     20,
     30,
     40,
     50,
     {slider_write_format, 0},
     0u,
     {slider_write_held, 0},
     {slider_write_slot, 0},
     8900624u,
     0,
     16},
    {"signed limits",
     {slider_write_widget, 0},
     {slider_write_stream, 0},
     -1,
     0,
     2147483647,
     (-2147483647 - 1),
     99,
     {slider_write_format, 0},
     0u,
     {slider_write_held, 0},
     {slider_write_slot, 0},
     8900624u,
     16,
     15},
    {"accepted",
     {slider_write_widget, 0},
     {slider_write_stream, 0},
     1,
     2,
     3,
     4,
     5,
     {slider_write_format, 0},
     0u,
     {slider_write_held, 0},
     {slider_write_slot, 0},
     8900624u,
     31,
     15},
};

enum SliderWriteCalled : uint8_t {
    slider_write_calls_number,
    slider_write_calls_mark,
    slider_write_calls_line,
    slider_write_calls_sync,
    slider_write_calls_report,
    slider_write_calls_base
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SliderWriteCall {
    SliderWriteCalled called{};
    uint8_t argument_count{};
    SliderWriteRef arguments[3]{};
    SliderWriteRef result{};
};

inline constexpr SliderWriteCall slider_write_calls[] = {
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 1}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 10}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 20}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 30}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 40}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 50}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_line, 2, {{slider_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {slider_write_calls_sync, 1, {{slider_write_held, 0}}, {-1, 4294967295}},
    {slider_write_calls_report, 3, {{slider_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {slider_write_calls_base, 2, {{slider_write_widget, 0}, {slider_write_stream, 0}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 1}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number,
     2,
     {{slider_write_stream, 0}, {-1, 4294967295}},
     {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 0}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number,
     2,
     {{slider_write_stream, 0}, {-1, 2147483647}},
     {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number,
     2,
     {{slider_write_stream, 0}, {-1, 2147483648}},
     {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 99}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_line, 2, {{slider_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {slider_write_calls_sync, 1, {{slider_write_held, 0}}, {-1, 0}},
    {slider_write_calls_base, 2, {{slider_write_widget, 0}, {slider_write_stream, 0}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 1}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 1}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 2}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 3}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 4}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_number, 2, {{slider_write_stream, 0}, {-1, 5}}, {slider_write_stream, 0}},
    {slider_write_calls_mark, 2, {{slider_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {slider_write_calls_line, 2, {{slider_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {slider_write_calls_sync, 1, {{slider_write_held, 0}}, {-1, 0}},
    {slider_write_calls_base, 2, {{slider_write_widget, 0}, {slider_write_stream, 0}}, {-1, 0}},
};
// End of reference cases xjxwnvzkph.

// Reference cases, generated: set pjgwhrxwrw, 4 cases. Do not edit by hand.
enum ListWriteBuffer : int8_t {
    list_write_widget,
    list_write_stream,
    list_write_format,
    list_write_held,
    list_write_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ListWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ListWriteCase {
    const char* name{};
    ListWriteRef self{};
    ListWriteRef out{};
    int32_t widget_count{};
    int32_t widget_top{};
    int32_t widget_selection{};
    int32_t widget_page{};
    int32_t widget_brush{};
    ListWriteRef stream_calls{};
    uint32_t stream_state{};
    ListWriteRef stream_buffer{};
    ListWriteRef held_vt{};
    uint32_t slot_put{};
    /// Index into list_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ListWriteCase list_write_cases[] = {
    {"rejected",
     {list_write_widget, 0},
     {list_write_stream, 0},
     4,
     1,
     2,
     3,
     77,
     {list_write_format, 0},
     0u,
     {list_write_held, 0},
     {list_write_slot, 0},
     8900624u,
     0,
     18},
    {"signed limits",
     {list_write_widget, 0},
     {list_write_stream, 0},
     -2,
     8,
     0,
     1,
     -5,
     {list_write_format, 0},
     0u,
     {list_write_held, 0},
     {list_write_slot, 0},
     8900624u,
     18,
     16},
    {"accepted",
     {list_write_widget, 0},
     {list_write_stream, 0},
     1,
     0,
     0,
     6,
     9,
     {list_write_format, 0},
     0u,
     {list_write_held, 0},
     {list_write_slot, 0},
     8900624u,
     34,
     16},
    {"second line rejected",
     {list_write_widget, 0},
     {list_write_stream, 0},
     1,
     0,
     0,
     6,
     9,
     {list_write_format, 0},
     0u,
     {list_write_held, 0},
     {list_write_slot, 0},
     8900624u,
     50,
     17},
};

enum ListWriteCalled : uint8_t {
    list_write_calls_number,
    list_write_calls_mark,
    list_write_calls_line,
    list_write_calls_sync,
    list_write_calls_report,
    list_write_calls_base,
    list_write_calls_brush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ListWriteCall {
    ListWriteCalled called{};
    uint8_t argument_count{};
    ListWriteRef arguments[3]{};
    ListWriteRef result{};
};

inline constexpr ListWriteCall list_write_calls[] = {
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 2}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_brush, 2, {{list_write_stream, 0}, {-1, 77}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 4294967295}},
    {list_write_calls_report, 3, {{list_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 4}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 1}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 2}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 3}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 4294967295}},
    {list_write_calls_report, 3, {{list_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {list_write_calls_base, 2, {{list_write_widget, 0}, {list_write_stream, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 2}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_brush, 2, {{list_write_stream, 0}, {-1, 4294967291}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 0}},
    {list_write_calls_number,
     2,
     {{list_write_stream, 0}, {-1, 4294967294}},
     {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 8}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 0}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 1}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 0}},
    {list_write_calls_base, 2, {{list_write_widget, 0}, {list_write_stream, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 2}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_brush, 2, {{list_write_stream, 0}, {-1, 9}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 1}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 0}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 0}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 6}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 0}},
    {list_write_calls_base, 2, {{list_write_widget, 0}, {list_write_stream, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 2}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_brush, 2, {{list_write_stream, 0}, {-1, 9}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 1}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 0}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 0}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_number, 2, {{list_write_stream, 0}, {-1, 6}}, {list_write_stream, 0}},
    {list_write_calls_mark, 2, {{list_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {list_write_calls_line, 2, {{list_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {list_write_calls_sync, 1, {{list_write_held, 0}}, {-1, 4294967295}},
    {list_write_calls_report, 3, {{list_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {list_write_calls_base, 2, {{list_write_widget, 0}, {list_write_stream, 0}}, {-1, 0}},
};
// End of reference cases pjgwhrxwrw.

// Reference cases, generated: set gkwwqpkwth, 3 cases. Do not edit by hand.
enum StaticWriteBuffer : int8_t {
    static_write_widget,
    static_write_stream,
    static_write_format,
    static_write_held,
    static_write_slot
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StaticWriteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StaticWriteCase {
    const char* name{};
    StaticWriteRef self{};
    StaticWriteRef out{};
    StaticWriteRef stream_calls{};
    uint32_t stream_state{};
    StaticWriteRef stream_buffer{};
    StaticWriteRef held_vt{};
    uint32_t slot_put{};
    /// Index into static_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StaticWriteCase static_write_cases[] = {
    {"rejected",
     {static_write_widget, 0},
     {static_write_stream, 0},
     {static_write_format, 0},
     0u,
     {static_write_held, 0},
     {static_write_slot, 0},
     8900624u,
     0,
     6},
    {"accepted",
     {static_write_widget, 0},
     {static_write_stream, 0},
     {static_write_format, 0},
     0u,
     {static_write_held, 0},
     {static_write_slot, 0},
     8900624u,
     6,
     5},
    {"other position",
     {static_write_widget, 0},
     {static_write_stream, 0},
     {static_write_format, 0},
     0u,
     {static_write_held, 0},
     {static_write_slot, 0},
     8900624u,
     11,
     5},
};

enum StaticWriteCalled : uint8_t {
    static_write_calls_number,
    static_write_calls_mark,
    static_write_calls_line,
    static_write_calls_sync,
    static_write_calls_report,
    static_write_calls_base
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StaticWriteCall {
    StaticWriteCalled called{};
    uint8_t argument_count{};
    StaticWriteRef arguments[3]{};
    StaticWriteRef result{};
};

inline constexpr StaticWriteCall static_write_calls[] = {
    {static_write_calls_number, 2, {{static_write_stream, 0}, {-1, 1}}, {static_write_stream, 0}},
    {static_write_calls_mark, 2, {{static_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {static_write_calls_line, 2, {{static_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {static_write_calls_sync, 1, {{static_write_held, 0}}, {-1, 4294967295}},
    {static_write_calls_report, 3, {{static_write_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {static_write_calls_base, 2, {{static_write_widget, 0}, {static_write_stream, 0}}, {-1, 0}},
    {static_write_calls_number, 2, {{static_write_stream, 0}, {-1, 1}}, {static_write_stream, 0}},
    {static_write_calls_mark, 2, {{static_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {static_write_calls_line, 2, {{static_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {static_write_calls_sync, 1, {{static_write_held, 0}}, {-1, 0}},
    {static_write_calls_base, 2, {{static_write_widget, 0}, {static_write_stream, 0}}, {-1, 0}},
    {static_write_calls_number, 2, {{static_write_stream, 0}, {-1, 1}}, {static_write_stream, 0}},
    {static_write_calls_mark, 2, {{static_write_stream, 0}, {-1, 32}}, {-1, 0}},
    {static_write_calls_line, 2, {{static_write_stream, 0}, {-1, 10}}, {-1, 0}},
    {static_write_calls_sync, 1, {{static_write_held, 0}}, {-1, 4294967294}},
    {static_write_calls_base, 2, {{static_write_widget, 0}, {static_write_stream, 0}}, {-1, 0}},
};
// End of reference cases gkwwqpkwth.

template <typename Ref>
void check_number(const Ref& ref, int32_t value) {
    OA_CHECK(ref.buffer == -1);
    OA_CHECK(static_cast<uint32_t>(ref.offset) == static_cast<uint32_t>(value));
}

template <typename T, typename Change>
void expect_bytes(
    const T& before,
    const T& after,
    uint32_t first,
    uint32_t count,
    const Change* changes,
    int8_t buffer
) {
    auto expected = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (uint32_t i = 0; i < count; ++i) {
        const auto& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < expected.size());
        if (change.offset < expected.size()) {
            expected[change.offset] = change.value;
        }
    }
    OA_CHECK((std::bit_cast<std::array<uint8_t, sizeof(T)>>(after) == expected));
}

template <typename Call>
struct Play {
    const Call* at{};
    uint32_t left{};

    const Call& take(uint8_t kind) {
        static const Call none{};
        OA_CHECK(left > 0);
        if (left == 0) {
            return none;
        }
        const auto& call = *at;
        OA_CHECK(static_cast<uint8_t>(call.called) == kind);
        ++at;
        --left;
        return call;
    }
};

void fill_bytes(void* object, std::size_t size, uint8_t byte) {
    auto* bytes = static_cast<uint8_t*>(object);
    for (std::size_t i = 0; i < size; ++i) {
        bytes[i] = byte;
    }
}

// Reference cases, generated: set pxpsrhtphs, 5 cases. Do not edit by hand.
enum EditClassBuffer : int8_t { edit_class_edit, edit_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditClassCase {
    const char* name{};
    EditClassRef self{};
    EditClassRef query{};
    int32_t edit_count{};
    uint8_t word_chars[12]{};
    uint8_t result{};
};

inline constexpr EditClassCase edit_class_cases[] = {
    {"null",
     {edit_class_edit, 0},
     {-1, 0},
     2,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"empty2",
     {edit_class_edit, 0},
     {edit_class_word, 0},
     2,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"SingleEdit2",
     {edit_class_edit, 0},
     {edit_class_word, 0},
     2,
     {83u, 105u, 110u, 103u, 108u, 101u, 69u, 100u, 105u, 116u, 0u, 0u},
     1u},
    {"singleedit2",
     {edit_class_edit, 0},
     {edit_class_word, 0},
     2,
     {115u, 105u, 110u, 103u, 108u, 101u, 101u, 100u, 105u, 116u, 0u, 0u},
     0u},
    {"SingleEditX2",
     {edit_class_edit, 0},
     {edit_class_word, 0},
     2,
     {83u, 105u, 110u, 103u, 108u, 101u, 69u, 100u, 105u, 116u, 88u, 0u},
     0u},
};
// End of reference cases pxpsrhtphs.

// Reference cases, generated: set vqqzgtngpn, 7 cases. Do not edit by hand.
enum EditIndexBuffer : int8_t { edit_index_edit, edit_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditIndexCase {
    const char* name{};
    EditIndexRef self{};
    EditIndexRef query{};
    int32_t edit_count{};
    uint8_t word_chars[12]{};
    int32_t result{};
};

inline constexpr EditIndexCase edit_index_cases[] = {
    {"null",
     {edit_index_edit, 0},
     {-1, 0},
     2,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"empty2",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     2,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"Disabled2",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     2,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     0},
    {"Enabled2",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     2,
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     1},
    {"enabled2",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     2,
     {101u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"Enabled1",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     1,
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"Disabled0",
     {edit_index_edit, 0},
     {edit_index_word, 0},
     0,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     -1},
};
// End of reference cases vqqzgtngpn.

// Reference cases, generated: set tpsjtzsykg, 6 cases. Do not edit by hand.
enum EditNameBuffer : int8_t { edit_name_edit, edit_name_off, edit_name_on };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditNameCase {
    const char* name{};
    EditNameRef self{};
    int32_t index{};
    int32_t edit_count{};
    uint8_t off_chars[12]{};
    uint8_t on_chars[12]{};
    EditNameRef first{};
    EditNameRef second{};
    EditNameRef result{};
};

inline constexpr EditNameCase edit_name_cases[] = {
    {"-1 of 2",
     {edit_name_edit, 0},
     -1,
     2,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {-1, 0}},
    {"0 of 0",
     {edit_name_edit, 0},
     0,
     0,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {-1, 0}},
    {"0 of 1",
     {edit_name_edit, 0},
     0,
     1,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {edit_name_off, 0}},
    {"1 of 1",
     {edit_name_edit, 0},
     1,
     1,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {-1, 0}},
    {"1 of 2",
     {edit_name_edit, 0},
     1,
     2,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {edit_name_on, 0}},
    {"2 of 2",
     {edit_name_edit, 0},
     2,
     2,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     {69u, 110u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u, 0u},
     {edit_name_off, 0},
     {edit_name_on, 0},
     {-1, 0}},
};
// End of reference cases tpsjtzsykg.

void test_edit_names() {
    const DesktopRecords records{};
    for (const auto& c : edit_class_cases) {
        const auto name = std::bit_cast<std::array<char, 12>>(c.word_chars);
        const auto* asked = c.query.buffer < 0 ? nullptr : name.data();
        OA_CHECK(single_edit_class_name_is(asked) == (c.result != 0));
    }
    for (const auto& c : edit_index_cases) {
        KingdomsSingleEdit edit{};
        edit.window.state_count = c.edit_count;
        const auto name = std::bit_cast<std::array<char, 12>>(c.word_chars);
        const auto* asked = c.query.buffer < 0 ? nullptr : name.data();
        OA_CHECK(single_edit_state_index_for_name(edit, asked, records) == c.result);
    }
    for (const auto& c : edit_name_cases) {
        KingdomsSingleEdit edit{};
        edit.window.state_count = c.edit_count;
        const char* got = single_edit_state_name(edit, c.index, records);
        if (c.result.buffer < 0) {
            OA_CHECK(got == nullptr);
        } else {
            OA_CHECK(c.result.buffer == c.first.buffer || c.result.buffer == c.second.buffer);
            const auto& bytes = c.result.buffer == c.first.buffer ? c.off_chars : c.on_chars;
            const auto name = std::bit_cast<std::array<char, 12>>(bytes);
            OA_CHECK(got != nullptr && std::strcmp(got, name.data()) == 0);
        }
    }
}

void test_focus() {
    for (const auto& c : focus_byte_cases) {
        KingdomsSingleEdit edit{};
        fill_bytes(&edit, sizeof edit, 0xab);
        edit.window.active = c.edit_active;
        OA_CHECK(single_edit_focus_byte(edit) == static_cast<uint8_t>(c.result));
    }
}

void test_caret() {
    for (const auto& c : caret_colour_cases) {
        KingdomsSingleEdit edit{};
        fill_bytes(&edit, sizeof edit, 0xaa);
        edit.colour = static_cast<int32_t>(c.edit_colour);
        OA_CHECK(single_edit_caret_colour(edit) == c.result);
    }
}

void test_select() {
    for (const auto& c : select_row_cases) {
        KingdomsListBox list{};
        list.item_count = c.list_count;
        list.first_visible = c.list_top;
        list.selection = c.list_selection;
        list.last_visible = c.list_page;
        const auto before = list;

        struct SelectPlay {
            Play<SelectRowCall> play;
            KingdomsListBox* list{};
        } play{{select_row_calls + c.first_call, c.call_count}, &list};

        ListSelectHooks hooks{
            &play,
            [](void* p, KingdomsListBox& rows) {
                auto& play = *static_cast<SelectPlay*>(p);
                const auto& call = play.play.take(select_row_calls_layout);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == select_row_list);
                OA_CHECK(&rows == play.list);
            },
            [](void* p, KingdomsListBox& rows) {
                auto& play = *static_cast<SelectPlay*>(p);
                const auto& call = play.play.take(select_row_calls_notice);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == select_row_list);
                OA_CHECK(&rows == play.list);
            },
        };
        gui_select_list_index(list, c.index, hooks);
        expect_bytes(
            before, list, c.first_change, c.change_count, select_row_changes, select_row_list
        );
        OA_CHECK(play.play.left == 0);
    }
}

/// Each buffer has its own block. Offsets within it are byte positions.
template <typename Ref>
oa_ref32 address(Ref ref) {
    if (ref.buffer < 0) {
        OA_CHECK(ref.offset == 0);
        return 0;
    }
    return static_cast<oa_ref32>((ref.buffer + 1) * 256 + ref.offset);
}

struct TestStore {
    struct Entry {
        oa_ref32 ref{};
        void* object{};
    };

    std::vector<Entry> entries{};

    ToolkitStore store() {
        ToolkitStore result{};
        result.context = this;
        result.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            for (const auto& entry : static_cast<TestStore*>(context)->entries) {
                if (ref == entry.ref) {
                    return static_cast<uint8_t*>(entry.object);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        result.reference_of = [](void* context, const void* object) -> oa_ref32 {
            for (const auto& entry : static_cast<TestStore*>(context)->entries) {
                if (object == entry.object) {
                    return entry.ref;
                }
            }
            OA_CHECK(false);
            return 0;
        };
        return result;
    }
};

void test_hit() {
    for (const auto& c : first_child_hit_cases) {
        KingdomsListBox list{};
        auto& window = list.window;
        window.children_begin = address(c.list_begin);
        window.children_end = address(c.list_end);
        window.enabled = c.list_enabled;
        window.parent = address(c.list_parent);
        KingdomsWindow parent{}, child0{}, child1{}, mark{};
        parent.enabled = c.parent_enabled;
        oa_ref32 slots[] = {address(c.kids_first), address(c.kids_second)};
        TestStore owner{{
            {address(c.self), &window},
            {address(FirstChildHitRef{first_child_hit_kids, 0}), &slots[0]},
            {address(FirstChildHitRef{first_child_hit_kids, 4}), &slots[1]},
            {address(FirstChildHitRef{first_child_hit_child0, 0}), &child0},
            {address(FirstChildHitRef{first_child_hit_child1, 0}), &child1},
            {address(FirstChildHitRef{first_child_hit_mark, 0}), &mark},
            {address(FirstChildHitRef{first_child_hit_parent, 0}), &parent},
        }};

        struct HitPlay {
            Play<FirstChildHitCall> calls{};
            KingdomsWindow* list{};
            bool shorten{};
        } play{
            {first_child_hit_calls + c.first_call, c.call_count},
            &window,
            std::string_view(c.name) == "first child shortens the list"
        };

        DesktopRecords records{owner.store()};
        records.hooks.context = &play;
        records.hooks.contains = [](void* p, oa_ref32 ref, int32_t x, int32_t y) {
            const auto& call = static_cast<HitPlay*>(p)->calls.take(first_child_hit_calls_accept);
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(address(call.arguments[0]) == ref);
            check_number(call.arguments[1], x);
            check_number(call.arguments[2], y);
            return (call.result.offset & 0xff) != 0;
        };
        records.hooks.hit_test = [](void* p, oa_ref32 child, int32_t x, int32_t y) {
            auto& state = *static_cast<HitPlay*>(p);
            const auto& call = state.calls.take(first_child_hit_calls_child);
            if (state.shorten) {
                state.list->children_end = state.list->children_begin + 4;
            }
            OA_CHECK(call.argument_count == 3);
            OA_CHECK(address(call.arguments[0]) == child);
            check_number(call.arguments[1], x);
            check_number(call.arguments[2], y);
            return address(call.result);
        };
        const auto before = list;
        OA_CHECK(gui_first_child_hit(list, c.x, c.y, records) == address(c.result));
        OA_CHECK(play.calls.left == 0);
        expect_bytes(
            before,
            list,
            c.first_change,
            c.change_count,
            first_child_hit_changes,
            first_child_hit_list
        );
    }
}

struct KeyPlay {
    Play<ListKeyCall> play{};
    KingdomsListBox* list{};
    const WindowMessage* message{};

    const ListKeyCall& receive(ListKeyCalled kind, KingdomsListBox& rows) {
        const auto& call = play.take(kind);
        OA_CHECK(&rows == list);
        OA_CHECK(call.arguments[0].buffer == list_key_list);
        return call;
    }
};

void test_key() {
    for (const auto& c : list_key_cases) {
        KingdomsListBox list{};
        list.item_count = c.list_count;
        list.first_visible = c.list_top;
        list.selection = c.list_selection;
        list.last_visible = c.list_page;
        list.window.parent = address(c.list_parent);
        KingdomsWindow parent{};
        TestStore owner{{{address(c.self), &list.window}, {address(c.list_parent), &parent}}};
        const WindowMessage message{c.message_kind, c.message_key};
        const WindowMessage* passed = c.note.buffer < 0 ? nullptr : &message;
        const auto before = list;
        KeyPlay play{{list_key_calls + c.first_call, c.call_count}, &list, passed};
        DesktopRecords records{owner.store()};
        records.hooks.context = &play;
        records.hooks.handle =
            [](void* p, oa_ref32 target, int32_t code, const WindowMessage* key) {
                auto& state = *static_cast<KeyPlay*>(p);
                const auto& call = state.play.take(list_key_calls_pass);
                OA_CHECK(code == 6);
                OA_CHECK(call.argument_count == 2);
                OA_CHECK(address(call.arguments[0]) == target);
                OA_CHECK(call.arguments[1].buffer == list_key_message);
                OA_CHECK(key == state.message);
                return (call.result.offset & 0xff) != 0;
            };
        ListSelectHooks hooks{
            &play,
            [](void* p, KingdomsListBox& rows) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_layout, rows);
                OA_CHECK(call.argument_count == 1);
            },
            [](void* p, KingdomsListBox& rows) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_notice, rows);
                OA_CHECK(call.argument_count == 1);
            },
            [](void* p, KingdomsListBox& rows, int32_t index) {
                const auto& call = static_cast<KeyPlay*>(p)->receive(list_key_calls_choose, rows);
                OA_CHECK(call.argument_count == 2);
                check_number(call.arguments[1], index);
            },
        };
        OA_CHECK(list_box_on_key(list, passed, hooks, records) == ((c.result & 0xff) != 0));
        expect_bytes(before, list, c.first_change, c.change_count, list_key_changes, list_key_list);
        OA_CHECK(play.play.left == 0);
    }
}

struct EditPlay {
    Play<EditKeyCall> play{};
    bool inserted{};

    template <EditKeyCalled Kind>
    static void action(void* p, oa_ref32 edit) {
        const auto& call = static_cast<EditPlay*>(p)->play.take(Kind);
        OA_CHECK(call.argument_count == 1);
        OA_CHECK(address(call.arguments[0]) == edit);
    }

    template <EditKeyCalled Kind, typename Value = bool>
    static void command(void* p, oa_ref32 edit, Value value) {
        auto& state = *static_cast<EditPlay*>(p);
        const auto& call = state.play.take(Kind);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(address(call.arguments[0]) == edit);
        check_number(call.arguments[1], value);
        if constexpr (Kind == edit_key_calls_insert) {
            state.inserted = true;
        }
    }
};

// Reference cases, generated: set trmmjvvsgs, 20 cases. Do not edit by hand.
enum EditLeftBuffer : int8_t { edit_left_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditLeftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditLeftCase {
    const char* name{};
    EditLeftRef self{};
    uint8_t extend{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr EditLeftCase edit_left_cases[] = {
    {"line 0 plain", {edit_left_line, 0}, 0u, 6, 0, 0, 0, 0, 0},
    {"line 0 extend", {edit_left_line, 0}, 1u, 6, 0, 0, 0, 0, 0},
    {"line 1 plain", {edit_left_line, 0}, 0u, 6, 0, 0, 1, 0, 1},
    {"line 1 extend", {edit_left_line, 0}, 1u, 6, 0, 0, 1, 1, 2},
    {"line 2 plain", {edit_left_line, 0}, 0u, 6, 0, 0, 3, 3, 1},
    {"line 2 extend", {edit_left_line, 0}, 1u, 6, 0, 0, 3, 4, 3},
    {"line 3 plain", {edit_left_line, 0}, 0u, 6, 0, 0, 5, 7, 1},
    {"line 3 extend", {edit_left_line, 0}, 1u, 6, 0, 0, 5, 8, 3},
    {"line 4 plain", {edit_left_line, 0}, 0u, 6, 0, 0, 6, 11, 1},
    {"line 4 extend", {edit_left_line, 0}, 1u, 6, 0, 0, 6, 12, 3},
    {"line 5 plain", {edit_left_line, 0}, 0u, 6, 1, 3, 1, 15, 3},
    {"line 5 extend", {edit_left_line, 0}, 1u, 6, 1, 3, 1, 18, 2},
    {"line 6 plain", {edit_left_line, 0}, 0u, 6, 1, 3, 3, 20, 3},
    {"line 6 extend", {edit_left_line, 0}, 1u, 6, 1, 3, 3, 23, 2},
    {"line 7 plain", {edit_left_line, 0}, 0u, 6, 0, 3, 0, 25, 1},
    {"line 7 extend", {edit_left_line, 0}, 1u, 6, 0, 3, 0, 26, 0},
    {"line 8 plain", {edit_left_line, 0}, 0u, 6, 3, 6, 6, 26, 3},
    {"line 8 extend", {edit_left_line, 0}, 1u, 6, 3, 6, 6, 29, 2},
    {"line 9 plain", {edit_left_line, 0}, 0u, 6, 3, 3, 3, 31, 3},
    {"line 9 extend", {edit_left_line, 0}, 1u, 6, 3, 3, 3, 34, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditLeftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditLeftChange edit_left_changes[] = {
    {edit_left_line, 149, 0x00}, {edit_left_line, 145, 0x01}, {edit_left_line, 149, 0x00},
    {edit_left_line, 149, 0x02}, {edit_left_line, 141, 0x02}, {edit_left_line, 145, 0x03},
    {edit_left_line, 149, 0x02}, {edit_left_line, 149, 0x04}, {edit_left_line, 141, 0x04},
    {edit_left_line, 145, 0x05}, {edit_left_line, 149, 0x04}, {edit_left_line, 149, 0x05},
    {edit_left_line, 141, 0x05}, {edit_left_line, 145, 0x06}, {edit_left_line, 149, 0x05},
    {edit_left_line, 141, 0x00}, {edit_left_line, 145, 0x00}, {edit_left_line, 149, 0x00},
    {edit_left_line, 141, 0x00}, {edit_left_line, 149, 0x00}, {edit_left_line, 141, 0x00},
    {edit_left_line, 145, 0x00}, {edit_left_line, 149, 0x02}, {edit_left_line, 145, 0x02},
    {edit_left_line, 149, 0x02}, {edit_left_line, 145, 0x00}, {edit_left_line, 141, 0x00},
    {edit_left_line, 145, 0x00}, {edit_left_line, 149, 0x05}, {edit_left_line, 145, 0x05},
    {edit_left_line, 149, 0x05}, {edit_left_line, 141, 0x00}, {edit_left_line, 145, 0x00},
    {edit_left_line, 149, 0x02}, {edit_left_line, 141, 0x02}, {edit_left_line, 149, 0x02},
};
// End of reference cases trmmjvvsgs.

// Reference cases, generated: set vqtgzrvhyw, 20 cases. Do not edit by hand.
enum EditRightBuffer : int8_t { edit_right_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditRightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditRightCase {
    const char* name{};
    EditRightRef self{};
    uint8_t extend{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr EditRightCase edit_right_cases[] = {
    {"line 0 plain", {edit_right_line, 0}, 0u, 6, 0, 0, 0, 0, 1},
    {"line 0 extend", {edit_right_line, 0}, 1u, 6, 0, 0, 0, 1, 2},
    {"line 1 plain", {edit_right_line, 0}, 0u, 6, 0, 0, 1, 3, 1},
    {"line 1 extend", {edit_right_line, 0}, 1u, 6, 0, 0, 1, 4, 3},
    {"line 2 plain", {edit_right_line, 0}, 0u, 6, 0, 0, 3, 7, 1},
    {"line 2 extend", {edit_right_line, 0}, 1u, 6, 0, 0, 3, 8, 3},
    {"line 3 plain", {edit_right_line, 0}, 0u, 6, 0, 0, 5, 11, 1},
    {"line 3 extend", {edit_right_line, 0}, 1u, 6, 0, 0, 5, 12, 3},
    {"line 4 plain", {edit_right_line, 0}, 0u, 6, 0, 0, 6, 15, 0},
    {"line 4 extend", {edit_right_line, 0}, 1u, 6, 0, 0, 6, 15, 0},
    {"line 5 plain", {edit_right_line, 0}, 0u, 6, 1, 3, 1, 15, 3},
    {"line 5 extend", {edit_right_line, 0}, 1u, 6, 1, 3, 1, 18, 2},
    {"line 6 plain", {edit_right_line, 0}, 0u, 6, 1, 3, 3, 20, 3},
    {"line 6 extend", {edit_right_line, 0}, 1u, 6, 1, 3, 3, 23, 2},
    {"line 7 plain", {edit_right_line, 0}, 0u, 6, 0, 3, 0, 25, 2},
    {"line 7 extend", {edit_right_line, 0}, 1u, 6, 0, 3, 0, 27, 2},
    {"line 8 plain", {edit_right_line, 0}, 0u, 6, 3, 6, 6, 29, 2},
    {"line 8 extend", {edit_right_line, 0}, 1u, 6, 3, 6, 6, 31, 0},
    {"line 9 plain", {edit_right_line, 0}, 0u, 6, 3, 3, 3, 31, 3},
    {"line 9 extend", {edit_right_line, 0}, 1u, 6, 3, 3, 3, 34, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditRightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditRightChange edit_right_changes[] = {
    {edit_right_line, 149, 0x01}, {edit_right_line, 145, 0x01}, {edit_right_line, 149, 0x01},
    {edit_right_line, 149, 0x02}, {edit_right_line, 141, 0x01}, {edit_right_line, 145, 0x02},
    {edit_right_line, 149, 0x02}, {edit_right_line, 149, 0x04}, {edit_right_line, 141, 0x03},
    {edit_right_line, 145, 0x04}, {edit_right_line, 149, 0x04}, {edit_right_line, 149, 0x06},
    {edit_right_line, 141, 0x05}, {edit_right_line, 145, 0x06}, {edit_right_line, 149, 0x06},
    {edit_right_line, 141, 0x00}, {edit_right_line, 145, 0x00}, {edit_right_line, 149, 0x02},
    {edit_right_line, 141, 0x02}, {edit_right_line, 149, 0x02}, {edit_right_line, 141, 0x00},
    {edit_right_line, 145, 0x00}, {edit_right_line, 149, 0x04}, {edit_right_line, 145, 0x04},
    {edit_right_line, 149, 0x04}, {edit_right_line, 145, 0x00}, {edit_right_line, 149, 0x01},
    {edit_right_line, 141, 0x01}, {edit_right_line, 149, 0x01}, {edit_right_line, 141, 0x00},
    {edit_right_line, 145, 0x00}, {edit_right_line, 141, 0x00}, {edit_right_line, 145, 0x00},
    {edit_right_line, 149, 0x04}, {edit_right_line, 145, 0x04}, {edit_right_line, 149, 0x04},
};
// End of reference cases vqtgzrvhyw.

// Reference cases, generated: set ythkzgsrnr, 10 cases. Do not edit by hand.
enum EditSpanBuffer : int8_t { edit_span_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditSpanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditSpanCase {
    const char* name{};
    EditSpanRef self{};
    int32_t line_length{};
    int32_t line_start{};
    int32_t line_end{};
    int32_t line_caret{};
    /// Index into edit_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditSpanCase edit_span_cases[] = {
    {"line 0 plain", {edit_span_line, 0}, 6, 0, 0, 0, 0, 0, 0, 0},
    {"line 1 plain", {edit_span_line, 0}, 6, 0, 0, 1, 0, 1, 0, 0},
    {"line 2 plain", {edit_span_line, 0}, 6, 0, 0, 3, 1, 1, 0, 0},
    {"line 3 plain", {edit_span_line, 0}, 6, 0, 0, 5, 2, 1, 0, 0},
    {"line 4 plain", {edit_span_line, 0}, 6, 0, 0, 6, 3, 1, 0, 0},
    {"line 5 plain", {edit_span_line, 0}, 6, 1, 3, 1, 4, 2, 0, 2},
    {"line 6 plain", {edit_span_line, 0}, 6, 1, 3, 3, 6, 3, 2, 2},
    {"line 7 plain", {edit_span_line, 0}, 6, 0, 3, 0, 9, 1, 4, 3},
    {"line 8 plain", {edit_span_line, 0}, 6, 3, 6, 6, 10, 3, 7, 3},
    {"line 9 plain", {edit_span_line, 0}, 6, 3, 3, 3, 13, 2, 10, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditSpanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditSpanChange edit_span_changes[] = {
    {edit_span_line, 149, 0x00},
    {edit_span_line, 149, 0x00},
    {edit_span_line, 149, 0x00},
    {edit_span_line, 149, 0x00},
    {edit_span_line, 141, 0x00},
    {edit_span_line, 145, 0x00},
    {edit_span_line, 141, 0x00},
    {edit_span_line, 145, 0x00},
    {edit_span_line, 149, 0x01},
    {edit_span_line, 145, 0x00},
    {edit_span_line, 141, 0x00},
    {edit_span_line, 145, 0x00},
    {edit_span_line, 149, 0x03},
    {edit_span_line, 141, 0x00},
    {edit_span_line, 145, 0x00},
};

enum EditSpanCalled : uint8_t { edit_span_calls_erase };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditSpanCall {
    EditSpanCalled called{};
    uint8_t argument_count{};
    EditSpanRef arguments[2]{};
    EditSpanRef result{};
};

inline constexpr EditSpanCall edit_span_calls[] = {
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
    {edit_span_calls_erase, 2, {{edit_span_line, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases ythkzgsrnr.

/// Checks fixed-line editing through the same key handler as the menu.
void test_edit_steps() {
    const auto initial = [](const auto& c) {
        KingdomsSingleEdit line{};
        line.text_length = c.line_length;
        line.selection_start = c.line_start;
        line.selection_end = c.line_end;
        line.caret = c.line_caret;
        return line;
    };
    const auto step = [&](const auto& c, int32_t key, const auto* changes, int8_t buffer) {
        auto line = initial(c);
        const auto before = line;
        TestStore owner{{{address(c.self), &line}}};
        OA_CHECK(!edit_line_key(line, {6, key}, owner.store(), {.shift = c.extend != 0}));
        expect_bytes(before, line, c.first_change, c.change_count, changes, buffer);
    };
    for (const auto& c : edit_left_cases)
        step(c, 403, edit_left_changes, edit_left_line);
    for (const auto& c : edit_right_cases)
        step(c, 405, edit_right_changes, edit_right_line);
    for (const auto& c : edit_span_cases) {
        auto line = initial(c);
        const auto before = line;
        Play<EditSpanCall> play{edit_span_calls + c.first_call, c.call_count};
        oa::boneyards::ops::gui_erase_edit_span(
            &line, [&](KingdomsSingleEdit* field, bool forward) {
                const auto& call = play.take(edit_span_calls_erase);
                OA_CHECK(call.argument_count == 2);
                OA_CHECK(field == &line);
                OA_CHECK(address(call.arguments[0]) == address(c.self));
                check_number(call.arguments[1], forward);
            }
        );
        OA_CHECK(play.left == 0);
        expect_bytes(
            before, line, c.first_change, c.change_count, edit_span_changes, edit_span_line
        );
    }
}

void test_edit_key() {
    for (const auto& c : edit_key_cases) {
        KingdomsSingleEdit edit{};
        edit.window.enabled = c.edit_enabled;
        edit.window.state_index = c.edit_state;
        edit.selection_start = c.edit_selection_start;
        edit.selection_end = c.edit_selection_end;
        edit.notifies_typing = c.edit_notifies_typing;
        const WindowMessage message{c.msg_code, c.msg_key};
        const WindowMessage* passed = c.msg_ref.buffer < 0 ? nullptr : &message;
        const auto before = edit;
        TestStore owner{{{address(c.self), &edit}}};
        EditPlay state{{edit_key_calls + c.first_call, c.call_count}};
        DesktopRecords records{owner.store()};
        auto& hooks = records.hooks;
        hooks.context = &state;
        hooks.key_is_down = [](void* p, int32_t key) {
            const auto& call = static_cast<EditPlay*>(p)->play.take(edit_key_calls_key_is_down);
            OA_CHECK(call.argument_count == 1);
            check_number(call.arguments[0], key);
            return (call.result.offset & 0xff) != 0;
        };
        hooks.edit_changed = EditPlay::action<edit_key_calls_changed>;
        hooks.edit_erase_selection = EditPlay::action<edit_key_calls_erase_selection>;
        hooks.edit_insert_character = EditPlay::command<edit_key_calls_insert, int32_t>;
        hooks.edit_erase_character = EditPlay::command<edit_key_calls_erase_char>;
        hooks.edit_move_end = EditPlay::command<edit_key_calls_move_end>;
        hooks.edit_move_home = EditPlay::command<edit_key_calls_move_home>;
        hooks.edit_move_left = EditPlay::command<edit_key_calls_move_left>;
        hooks.edit_move_right = EditPlay::command<edit_key_calls_move_right>;
        hooks.edit_move_word_left = EditPlay::command<edit_key_calls_move_word_left>;
        hooks.edit_move_word_right = EditPlay::command<edit_key_calls_move_word_right>;

        // The shared handler decides whether a key types a character internally.
        bool typed = false;
        if (passed != nullptr) {
            const auto& takes = state.play.take(edit_key_calls_takes);
            OA_CHECK(address(takes.arguments[0]) == address(c.self));
            check_number(takes.arguments[1], message.key);
            typed = (takes.result.offset & 0xff) != 0;
        }
        OA_CHECK(gui_dispatch_edit_key(edit, passed, records) == ((c.result & 0xff) != 0));
        OA_CHECK(state.inserted == typed);
        OA_CHECK(state.play.left == 0);
        OA_CHECK(std::memcmp(&before, &edit, sizeof edit) == 0);
    }
}

/// One line in a block with not a byte to spare: its text, and the terminator at the limit.
struct TypedLine {
    KingdomsSingleEdit edit{};
    std::vector<char> text{};

    TypedLine(std::string_view typed, int32_t limit) : text(static_cast<std::size_t>(limit) + 1) {
        edit.text.characters = text_place;
        edit.length_limit = limit;
        set_edit_line(edit, typed, store());
    }

    [[nodiscard]] ToolkitStore store() {
        ToolkitStore made{};
        made.context = this;
        made.bytes = [](void* p, oa_ref32 place) -> uint8_t* {
            auto& line = *static_cast<TypedLine*>(p);
            return place == edit_place ? reinterpret_cast<uint8_t*>(&line.edit)
                                       : reinterpret_cast<uint8_t*>(line.text.data()) +
                                             (static_cast<std::ptrdiff_t>(place) - text_place);
        };
        made.reference_of = [](void*, const void*) -> oa_ref32 { return edit_place; };
        return made;
    }

    bool press(int32_t key, LineModifiers held = {}) {
        return edit_line_key(edit, {ToolkitAccess::codes().key_down, key}, store(), held);
    }

    void mark(int32_t from, int32_t to) {
        edit.selection_start = from;
        edit.selection_end = edit.caret = to;
    }

    [[nodiscard]] bool marks(int32_t from, int32_t to, int32_t caret) const {
        return edit.selection_start == from && edit.selection_end == to && edit.caret == caret;
    }

    static constexpr oa_ref32 edit_place = 1;
    static constexpr oa_ref32 text_place = 0x10000;
};

/// Every key comes back from an empty, a full and a marked line, whatever is held with it.
void test_line_takes_every_key() {
    constexpr std::string_view full = "Lord Darien";
    constexpr auto limit = static_cast<int32_t>(full.size());
    // Past Alt and the system key, and a few codes that are no key of the toolkit.
    std::vector<int32_t> pressed{-1, INT32_MIN, INT32_MAX, 0x4000004a, 0x4000004d};
    for (int32_t key = 0; key <= 0x1a0; ++key)
        pressed.push_back(key);
    for (const auto typed : {std::string_view{}, full})
        for (const bool marked : {false, true})
            for (const LineModifiers held :
                 {LineModifiers{false, false},
                  LineModifiers{true, false},
                  LineModifiers{false, true},
                  LineModifiers{true, true}})
                for (const auto key : pressed) {
                    TypedLine line(typed, limit);
                    // A window of its own and a change notice alter nothing here.
                    line.edit.window.parent = TypedLine::edit_place;
                    line.edit.notifies_typing = line.edit.scrolls = 1;
                    if (marked)
                        line.mark(0, line.edit.text_length);
                    const bool changed = line.press(key, held);
                    const auto& edit = line.edit;
                    OA_CHECK(edit.text_length >= 0 && edit.text_length <= limit);
                    OA_CHECK(edit.caret >= 0 && edit.caret <= edit.text_length);
                    OA_CHECK(
                        edit.selection_start >= 0 && edit.selection_start <= edit.selection_end &&
                        edit.selection_end <= edit.text_length
                    );
                    OA_CHECK(line.text[static_cast<std::size_t>(edit.text_length)] == 0);
                    OA_CHECK(
                        changed || std::string_view(line.text.data(), line.text.size() - 1)
                                           .substr(0, typed.size()) == typed
                    );
                }
}

/// The caret keys move by a letter, a word or the whole line, and Shift marks what they pass.
void test_line_caret_keys() {
    constexpr auto keys = toolkit_rules::keys();
    constexpr LineModifiers shift{true, false}, control{false, true}, both{true, true};
    TypedLine line("Lord of Darien", 20);
    OA_CHECK(!line.press(keys.home) && line.marks(0, 0, 0));
    OA_CHECK(!line.press(keys.end) && line.marks(0, 0, 14));
    OA_CHECK(!line.press(keys.left, control) && line.marks(0, 0, 8));
    OA_CHECK(!line.press(keys.left, control) && line.marks(0, 0, 5));
    OA_CHECK(!line.press(keys.right, control) && line.marks(0, 0, 8));
    OA_CHECK(!line.press(keys.home, shift) && line.marks(0, 8, 0));
    OA_CHECK(!line.press(keys.right, both) && line.marks(5, 8, 5));
    OA_CHECK(!line.press(keys.end, shift) && line.marks(8, 14, 14));
    OA_CHECK(line.press('X') && std::string_view(line.text.data()) == "Lord of X");
    OA_CHECK(line.marks(0, 0, 9));
    OA_CHECK(!line.press(keys.home) && line.press(keys.del));
    OA_CHECK(std::string_view(line.text.data()) == "ord of X" && line.marks(0, 0, 0));
    // Control with a letter, a digit or a mark is a command and types nothing.
    for (int32_t key = toolkit_rules::first_typed_key + 1; key < keys.del; ++key)
        for (const auto held : {control, both})
            OA_CHECK(!line.press(key, held));
    OA_CHECK(std::string_view(line.text.data()) == "ord of X" && line.marks(0, 0, 0));
}

/// A letter of several bytes is typed, passed, marked and rubbed out as one.
void test_line_takes_whole_letters() {
    constexpr auto keys = toolkit_rules::keys();
    constexpr LineModifiers shift{true, false};
    const auto shown = [](const TypedLine& line) { return std::string_view(line.text.data()); };
    // Cyrillic, Japanese and Bengali letters beside ASCII; a line feed types nothing.
    constexpr std::string_view typed = "a\xd0\x96\n\xe5\x9f\x8e\xe0\xa6\x95z";
    const auto letters = letter_keys(typed);
    OA_CHECK(letters.size() == 5 && letters.front() == 'a' && letters.back() == 'z');
    TypedLine line("", 20);
    for (const auto key : letters) {
        OA_CHECK(edits_line(key));
        OA_CHECK(is_letter_key(key) == (key != 'a' && key != 'z'));
        OA_CHECK(line.press(key));
    }
    OA_CHECK(shown(line) == "a\xd0\x96\xe5\x9f\x8e\xe0\xa6\x95z");
    OA_CHECK(!line.press(keys.left) && line.marks(0, 0, 9));
    OA_CHECK(!line.press(keys.left) && line.marks(0, 0, 6));
    OA_CHECK(line.press(keys.backspace) && shown(line) == "a\xd0\x96\xe0\xa6\x95z");
    OA_CHECK(line.press(keys.del) && shown(line) == "a\xd0\x96z" && line.marks(0, 0, 3));
    OA_CHECK(!line.press(keys.left, shift) && line.marks(1, 3, 1));
    OA_CHECK(line.press(letters[2]) && shown(line) == "a\xe5\x9f\x8ez" && line.marks(0, 0, 4));
    OA_CHECK(!line.press(keys.home) && !line.press(keys.right) && !line.press(keys.right));
    OA_CHECK(line.marks(0, 0, 4));
    // A letter never goes in by halves: one byte is left, then a narrower letter still fits.
    TypedLine full("abc", 4);
    OA_CHECK(!full.press(letters[1]) && shown(full) == "abc");
    OA_CHECK(full.press('d') && shown(full) == "abcd");
}

void test_draw() {
    for (const auto& c : draw_band_cases) {
        KingdomsSingleEdit edit{};
        edit.window.left = c.edit_left;
        edit.window.top = c.edit_top;
        edit.window.width = c.edit_width;
        edit.window.height = c.edit_content;
        edit.window.font_id = static_cast<int32_t>(c.edit_font);
        edit.colour = static_cast<int32_t>(c.edit_colour);
        edit.text_size = c.edit_band;
        edit.inset = c.edit_inset;
        const auto before = edit;

        struct DrawPlay {
            Play<DrawBandCall> play;
            const KingdomsSingleEdit* edit{};
        } play{{draw_band_calls + c.first_call, c.call_count}, &edit};

        EditDrawHooks hooks{
            &play,
            [](void* p, const KingdomsSingleEdit& band) -> int32_t {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_measure);
                OA_CHECK(call.argument_count == 1);
                OA_CHECK(call.arguments[0].buffer == draw_band_edit);
                OA_CHECK(&band == play.edit);
                return static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
            },
            [](void* p, int32_t font) -> int32_t {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_line);
                OA_CHECK(call.argument_count == 1);
                check_number(call.arguments[0], font);
                return static_cast<int32_t>(static_cast<uint32_t>(call.result.offset));
            },
            [](void* p, int32_t x, int32_t y, int32_t width, int32_t height, uint32_t colour) {
                auto& play = *static_cast<DrawPlay*>(p);
                const auto& call = play.play.take(draw_band_calls_paint);
                OA_CHECK(call.argument_count == 5);
                check_number(call.arguments[0], x);
                check_number(call.arguments[1], y);
                check_number(call.arguments[2], width);
                check_number(call.arguments[3], height);
                check_number(call.arguments[4], static_cast<int32_t>(colour));
            },
        };
        gui_draw_inset_centered(edit, hooks);
        OA_CHECK(
            (std::bit_cast<std::array<uint8_t, sizeof edit>>(edit) ==
             std::bit_cast<std::array<uint8_t, sizeof edit>>(before))
        );
        OA_CHECK(play.play.left == 0);
    }
}

/// Answers tellp at each completed line and checks exactly what preceded it.
struct Lines : std::stringbuf {
    struct Position {
        std::string text{};
        int32_t answer{};
    };

    std::vector<Position> positions{};
    size_t next{};

    pos_type seekoff(off_type distance, std::ios::seekdir from, std::ios::openmode mode) override {
        OA_CHECK(distance == 0);
        OA_CHECK(from == std::ios::cur);
        OA_CHECK(mode == std::ios::out);
        OA_CHECK(next < positions.size());
        if (next >= positions.size()) {
            return pos_type(-1);
        }
        const auto& position = positions[next++];
        OA_CHECK(str() == position.text);
        return pos_type(position.answer);
    }
};

struct Save : BrushCalls {
    Lines buffer{};
    std::ostream stream{&buffer};
    std::string text{};
    std::string before_brush{};
    uint32_t brush{};
    KingdomsWindow* window{};
    bool brush_pending{};
    bool base_pending{};
    bool bad{};

    StreamHooks hooks(KingdomsWindow& record) {
        window = &record;
        write_color = [](BrushCalls* handler, const void* out, uint32_t id) {
            auto& save = *static_cast<Save*>(handler);
            OA_CHECK(out == &save.stream);
            OA_CHECK(save.brush_pending);
            OA_CHECK(save.buffer.str() == save.before_brush);
            OA_CHECK(id == save.brush);
            save.brush_pending = false;
            save.stream << static_cast<int32_t>(id) << ' ';
        };
        StreamHooks result{};
        result.brushes = this;
        result.context = this;
        result.write_fields = [](void* p, KingdomsWindow& widget, std::ostream& out) {
            auto& save = *static_cast<Save*>(p);
            OA_CHECK(&out == &save.stream);
            OA_CHECK(&widget == save.window);
            OA_CHECK(save.base_pending);
            OA_CHECK(!save.brush_pending);
            save.check_output();
            save.base_pending = false;
        };
        return result;
    }

    void check_output() const {
        OA_CHECK(buffer.str() == text);
        OA_CHECK(buffer.next == buffer.positions.size());
        OA_CHECK(stream.bad() == bad);
    }

    void check() const {
        check_output();
        OA_CHECK(!base_pending);
        OA_CHECK(!brush_pending);
    }

    template <typename Case, typename Call, typename Kind>
    void expect(
        const Case& c,
        const Call* calls,
        Kind number,
        Kind mark,
        Kind line,
        Kind position,
        Kind report,
        Kind base
    ) {
        for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
            const auto& call = calls[i];
            if (call.called == base) {
                OA_CHECK(call.arguments[0].buffer == c.self.buffer);
                OA_CHECK(call.arguments[1].buffer == c.out.buffer);
                base_pending = true;
            } else if (call.called == report) {
                OA_CHECK((call.arguments[1].offset & 4) != 0);
                bad = true;
            } else if (!bad) {
                // A failed standard stream accepts no more characters.
                if (call.called == position) {
                    buffer.positions.push_back({text, static_cast<int32_t>(call.result.offset)});
                } else {
                    OA_CHECK(call.arguments[0].buffer == c.out.buffer);
                    const auto value = static_cast<int32_t>(call.arguments[1].offset);
                    if (call.called == number) {
                        text += std::to_string(value);
                    } else if (call.called == mark || call.called == line) {
                        text += static_cast<char>(value);
                    } else if constexpr (std::is_same_v<Kind, ListWriteCalled>) {
                        OA_CHECK(call.called == list_write_calls_brush);
                        before_brush = text;
                        brush_pending = true;
                        brush = static_cast<uint32_t>(value);
                        text += std::to_string(value) + ' ';
                    } else {
                        OA_CHECK(false);
                    }
                }
            }
        }
    }
};

void test_static() {
    for (const auto& c : static_write_cases) {
        Save save;
        save.expect(
            c,
            static_write_calls,
            static_write_calls_number,
            static_write_calls_mark,
            static_write_calls_line,
            static_write_calls_sync,
            static_write_calls_report,
            static_write_calls_base
        );
        KingdomsWindow label{};
        gui_write_stream_type_tag(label, save.stream, save.hooks(label));
        save.check();
    }
}

void test_slider() {
    for (const auto& c : slider_write_cases) {
        Save save;
        save.expect(
            c,
            slider_write_calls,
            slider_write_calls_number,
            slider_write_calls_mark,
            slider_write_calls_line,
            slider_write_calls_sync,
            slider_write_calls_report,
            slider_write_calls_base
        );
        KingdomsSlider slider{};
        slider.maximum = c.widget_a;
        slider.value = c.widget_b;
        slider.step = c.widget_c;
        slider.track_start = c.widget_d;
        slider.track_end = c.widget_e;
        const auto before = slider;
        gui_write_widget_fields(slider, save.stream, save.hooks(slider.window));
        save.check();
        OA_CHECK(std::memcmp(&before, &slider, sizeof slider) == 0);
    }
}

void test_list_write() {
    for (const auto& c : list_write_cases) {
        Save save;
        save.expect(
            c,
            list_write_calls,
            list_write_calls_number,
            list_write_calls_mark,
            list_write_calls_line,
            list_write_calls_sync,
            list_write_calls_report,
            list_write_calls_base
        );
        KingdomsListBox list{};
        list.item_count = c.widget_count;
        list.first_visible = c.widget_top;
        list.selection = c.widget_selection;
        list.last_visible = c.widget_page;
        list.selected_brush = c.widget_brush;
        const auto before = list;
        gui_write_widget_type_and_fields(list, save.stream, save.hooks(list.window));
        save.check();
        OA_CHECK(std::memcmp(&before, &list, sizeof list) == 0);
    }
}

#ifndef _WIN32
void expect_program_end(const char* expected, void (*body)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0) {
        return;
    }
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        body();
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
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void test_unset_ends() {
    expect_program_end("not implemented: write base fields\n", [] {
        KingdomsWindow label{};
        std::ostringstream out;
        gui_write_stream_type_tag(label, out, {});
    });
    expect_program_end("not implemented: list chooses row\n", [] {
        KingdomsListBox list{};
        const WindowMessage message{6, 399};
        (void)list_box_on_key(list, &message, {}, {});
    });
    expect_program_end("not implemented: list slider layout\n", [] {
        KingdomsListBox list{};
        gui_select_list_index(list, 1, {});
    });
    expect_program_end("not implemented: list selection notice\n", [] {
        KingdomsListBox list{};
        ListSelectHooks hooks{};
        hooks.layout_slider = [](void*, KingdomsListBox&) {};
        gui_select_list_index(list, 1, hooks);
    });
    expect_program_end("not implemented: edit text width\n", [] {
        gui_draw_inset_centered({}, {});
    });
    expect_program_end("not implemented: font line height\n", [] {
        KingdomsSingleEdit edit{};
        edit.text_size = -1;
        EditDrawHooks hooks{};
        hooks.text_width = [](void*, const KingdomsSingleEdit&) { return 0; };
        gui_draw_inset_centered(edit, hooks);
    });
    expect_program_end("not implemented: draw centered run\n", [] {
        EditDrawHooks hooks{};
        hooks.text_width = [](void*, const KingdomsSingleEdit&) { return 0; };
        gui_draw_inset_centered({}, hooks);
    });
}
#endif

} // namespace

int main() {
    test_edit_names();
    test_focus();
    test_caret();
    test_select();
    test_hit();
    test_key();
    test_edit_key();
    test_line_takes_every_key();
    test_line_caret_keys();
    test_line_takes_whole_letters();
    test_edit_steps();
    test_draw();
    test_slider();
    test_list_write();
    test_static();
#ifndef _WIN32
    test_unset_ends();
#endif
    return oa::test::check_exit_status();
}
