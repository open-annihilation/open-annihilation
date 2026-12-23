// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Window names, brushes, cursors, fonts, focus, keys and the saved layout.

#include "oa/kingdoms/ui/gui/desktop_routing.hpp"
#include "oa/kingdoms/ui/gui/window_record.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <type_traits>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set zxksqkxppw, 14 cases. Do not edit by hand.
enum SumFlaggedLinksBuffer : int8_t {
    sum_flagged_links_unit,
    sum_flagged_links_a,
    sum_flagged_links_b,
    sum_flagged_links_c
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SumFlaggedLinksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SumFlaggedLinksCase {
    const char* name{};
    SumFlaggedLinksRef unit_ref{};
    uint32_t id{};
    SumFlaggedLinksRef unit_plain{};
    SumFlaggedLinksRef unit_flagged{};
    uint32_t a_parameter{};
    int32_t a_amount{};
    uint32_t a_marks{};
    SumFlaggedLinksRef a_next{};
    uint32_t b_parameter{};
    int32_t b_amount{};
    uint32_t b_marks{};
    SumFlaggedLinksRef b_next{};
    uint32_t c_parameter{};
    int32_t c_amount{};
    uint32_t c_marks{};
    SumFlaggedLinksRef c_next{};
    int32_t result{};
};

inline constexpr SumFlaggedLinksCase sum_flagged_links_cases[] = {
    {"both empty",
     {sum_flagged_links_unit, 0},
     7u,
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"plain match",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     3,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     3},
    {"flag clear",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     3,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"other bit",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     3,
     128u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"extra bit",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     3,
     257u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     3},
    {"other id",
     {sum_flagged_links_unit, 0},
     8u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     3,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"flagged list",
     {sum_flagged_links_unit, 0},
     4u,
     {-1, 0},
     {sum_flagged_links_b, 0},
     0u,
     0,
     0u,
     {-1, 0},
     4u,
     9,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     9},
    {"both lists",
     {sum_flagged_links_unit, 0},
     4u,
     {sum_flagged_links_a, 0},
     {sum_flagged_links_b, 0},
     4u,
     5,
     256u,
     {-1, 0},
     4u,
     9,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     14},
    {"skip then match",
     {sum_flagged_links_unit, 0},
     4u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     1u,
     100,
     256u,
     {sum_flagged_links_b, 0},
     4u,
     6,
     256u,
     {sum_flagged_links_c, 0},
     4u,
     1,
     0u,
     {-1, 0},
     6},
    {"negative",
     {sum_flagged_links_unit, 0},
     1u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     1u,
     -5,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     -5},
    {"wrap",
     {sum_flagged_links_unit, 0},
     1u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     1u,
     2147483647,
     256u,
     {sum_flagged_links_b, 0},
     1u,
     2,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     -2147483647},
    {"zero amount",
     {sum_flagged_links_unit, 0},
     1u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     1u,
     0,
     256u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"low bit alone",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     99,
     1u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
    {"all other bits",
     {sum_flagged_links_unit, 0},
     7u,
     {sum_flagged_links_a, 0},
     {-1, 0},
     7u,
     7,
     4294967039u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0u,
     0,
     0u,
     {-1, 0},
     0},
};
// End of reference cases zxksqkxppw.

// Reference cases, generated: set hxygykmmjv, 14 cases. Do not edit by hand.
enum FindIdForNameBuffer : int8_t {
    find_id_for_name_query,
    find_id_for_name_catalog,
    find_id_for_name_pairs,
    find_id_for_name_n0,
    find_id_for_name_n1,
    find_id_for_name_n2,
    find_id_for_name_n3
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindIdForNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindIdForNameCase {
    const char* name{};
    FindIdForNameRef query_ref{};
    uint8_t query_chars[8]{};
    FindIdForNameRef catalog_begin{};
    FindIdForNameRef catalog_end{};
    uint32_t pairs_id0{};
    FindIdForNameRef pairs_name0{};
    uint32_t pairs_id1{};
    FindIdForNameRef pairs_name1{};
    uint32_t pairs_id2{};
    FindIdForNameRef pairs_name2{};
    uint32_t pairs_id3{};
    FindIdForNameRef pairs_name3{};
    uint8_t n0_chars[8]{};
    uint8_t n1_chars[8]{};
    uint8_t n2_chars[8]{};
    uint8_t n3_chars[8]{};
    FindIdForNameRef catalog_global{};
    uint32_t result{};
};

inline constexpr FindIdForNameCase find_id_for_name_cases[] = {
    {"null query",
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 16},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"null catalog",
     {find_id_for_name_query, 0},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 0},
     0u},
    {"empty range",
     {find_id_for_name_query, 0},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"different case",
     {find_id_for_name_query, 0},
     {97u, 98u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     11u},
    {"second pair",
     {find_id_for_name_query, 0},
     {122u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 16},
     11u,
     {find_id_for_name_n0, 0},
     22u,
     {find_id_for_name_n1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {90u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     22u},
    {"past the end",
     {find_id_for_name_query, 0},
     {123u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     99u,
     {find_id_for_name_n1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {91u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {123u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"empty names",
     {find_id_for_name_query, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     33u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     33u},
    {"high byte",
     {find_id_for_name_query, 0},
     {192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 16},
     44u,
     {find_id_for_name_n0, 0},
     55u,
     {find_id_for_name_n1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {224u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {192u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     55u},
    {"unequal letters",
     {find_id_for_name_query, 0},
     {98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"common prefix",
     {find_id_for_name_query, 0},
     {65u, 66u, 67u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"prefix reversed",
     {find_id_for_name_query, 0},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {65u, 98u, 67u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"different last letter",
     {find_id_for_name_query, 0},
     {65u, 98u, 68u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {65u, 66u, 67u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
    {"first of two matches",
     {find_id_for_name_query, 0},
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 16},
     11u,
     {find_id_for_name_n0, 0},
     22u,
     {find_id_for_name_n1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     11u},
    {"before alphabet",
     {find_id_for_name_query, 0},
     {64u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_pairs, 0},
     {find_id_for_name_pairs, 8},
     11u,
     {find_id_for_name_n0, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     0u,
     {-1, 0},
     {96u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {find_id_for_name_catalog, 0},
     0u},
};
// End of reference cases hxygykmmjv.

// Reference cases, generated: set mgxqhjkqhs, 4 cases. Do not edit by hand.
enum ClearBrushBuffer : int8_t { clear_brush_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearBrushRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearBrushCase {
    const char* name{};
    ClearBrushRef window_ref{};
    int32_t window_brush{};
    /// Index into clear_brush_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into clear_brush_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClearBrushCase clear_brush_cases[] = {
    {"live", {clear_brush_window, 0}, 5, 0, 4, 0, 1},
    {"none", {clear_brush_window, 0}, -1, 4, 0, 1, 0},
    {"zero", {clear_brush_window, 0}, 0, 4, 4, 1, 1},
    {"other negative", {clear_brush_window, 0}, -2, 8, 1, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearBrushChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearBrushChange clear_brush_changes[] = {
    {clear_brush_window, 24, 0xff},
    {clear_brush_window, 25, 0xff},
    {clear_brush_window, 26, 0xff},
    {clear_brush_window, 27, 0xff},
    {clear_brush_window, 24, 0xff},
    {clear_brush_window, 25, 0xff},
    {clear_brush_window, 26, 0xff},
    {clear_brush_window, 27, 0xff},
    {clear_brush_window, 24, 0xff},
};

enum ClearBrushCalled : uint8_t { clear_brush_calls_release_brush };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClearBrushCall {
    ClearBrushCalled called{};
    uint8_t argument_count{};
    ClearBrushRef arguments[1]{};
    ClearBrushRef result{};
};

inline constexpr ClearBrushCall clear_brush_calls[] = {
    {clear_brush_calls_release_brush, 1, {{-1, 5}}, {-1, 0}},
    {clear_brush_calls_release_brush, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases mgxqhjkqhs.

// Reference cases, generated: set grnspzhxny, 6 cases. Do not edit by hand.
enum SetWidgetCursorBuffer : int8_t {
    set_widget_cursor_window,
    set_widget_cursor_first,
    set_widget_cursor_second
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetWidgetCursorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetWidgetCursorCase {
    const char* name{};
    SetWidgetCursorRef window_ref{};
    SetWidgetCursorRef first_ref{};
    SetWidgetCursorRef second_ref{};
    int32_t window_cursor{};
    uint8_t first_chars[8]{};
    uint8_t second_chars[8]{};
    /// Index into set_widget_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_cursor_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetWidgetCursorCase set_widget_cursor_cases[] = {
    {"null first",
     {set_widget_cursor_window, 0},
     {-1, 0},
     {set_widget_cursor_second, 0},
     3,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     4,
     0,
     0},
    {"empty first",
     {set_widget_cursor_window, 0},
     {set_widget_cursor_first, 0},
     {set_widget_cursor_second, 0},
     0,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     4,
     0,
     0},
    {"second null",
     {set_widget_cursor_window, 0},
     {set_widget_cursor_first, 0},
     {-1, 0},
     0,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     8,
     1,
     0,
     1},
    {"second empty",
     {set_widget_cursor_window, 0},
     {set_widget_cursor_first, 0},
     {set_widget_cursor_second, 0},
     0,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     9,
     1,
     1,
     1},
    {"both names",
     {set_widget_cursor_window, 0},
     {set_widget_cursor_first, 0},
     {set_widget_cursor_second, 0},
     0,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     10,
     1,
     2,
     1},
    {"file and sequence",
     {set_widget_cursor_window, 0},
     {set_widget_cursor_first, 0},
     {set_widget_cursor_second, 0},
     0,
     {65u, 114u, 114u, 111u, 119u, 0u, 0u, 0u},
     {72u, 97u, 110u, 100u, 0u, 0u, 0u, 0u},
     11,
     1,
     3,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetWidgetCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetWidgetCursorChange set_widget_cursor_changes[] = {
    {set_widget_cursor_window, 28, 0xff},
    {set_widget_cursor_window, 29, 0xff},
    {set_widget_cursor_window, 30, 0xff},
    {set_widget_cursor_window, 31, 0xff},
    {set_widget_cursor_window, 28, 0xff},
    {set_widget_cursor_window, 29, 0xff},
    {set_widget_cursor_window, 30, 0xff},
    {set_widget_cursor_window, 31, 0xff},
    {set_widget_cursor_window, 28, 0x07},
    {set_widget_cursor_window, 28, 0x07},
    {set_widget_cursor_window, 28, 0x2a},
    {set_widget_cursor_window, 28, 0x2a},
};

enum SetWidgetCursorCalled : uint8_t {
    set_widget_cursor_calls_load_pair,
    set_widget_cursor_calls_load_name
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetWidgetCursorCall {
    SetWidgetCursorCalled called{};
    uint8_t argument_count{};
    SetWidgetCursorRef arguments[2]{};
    SetWidgetCursorRef result{};
};

inline constexpr SetWidgetCursorCall set_widget_cursor_calls[] = {
    {set_widget_cursor_calls_load_name, 1, {{set_widget_cursor_first, 0}}, {-1, 7}},
    {set_widget_cursor_calls_load_name, 1, {{set_widget_cursor_first, 0}}, {-1, 7}},
    {set_widget_cursor_calls_load_pair,
     2,
     {{set_widget_cursor_first, 0}, {set_widget_cursor_second, 0}},
     {-1, 42}},
    {set_widget_cursor_calls_load_pair,
     2,
     {{set_widget_cursor_first, 0}, {set_widget_cursor_second, 0}},
     {-1, 42}},
};
// End of reference cases grnspzhxny.

// Reference cases, generated: set jrpgvwpwyk, 4 cases. Do not edit by hand.
enum SetWidgetFontBuffer : int8_t { set_widget_font_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetWidgetFontRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetWidgetFontCase {
    const char* name{};
    SetWidgetFontRef window_ref{};
    uint32_t first_ref{};
    uint32_t second_ref{};
    int32_t window_font{};
    /// Index into set_widget_font_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_font_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetWidgetFontCase set_widget_font_cases[] = {
    {"none yet", {set_widget_font_window, 0}, 11u, 22u, -1, 0, 4, 0, 1},
    {"replace", {set_widget_font_window, 0}, 11u, 22u, 4, 4, 1, 1, 2},
    {"zero handle", {set_widget_font_window, 0}, 11u, 22u, 0, 5, 1, 3, 2},
    {"other negative", {set_widget_font_window, 0}, 33u, 44u, -2, 6, 4, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetWidgetFontChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetWidgetFontChange set_widget_font_changes[] = {
    {set_widget_font_window, 32, 0x09},
    {set_widget_font_window, 33, 0x00},
    {set_widget_font_window, 34, 0x00},
    {set_widget_font_window, 35, 0x00},
    {set_widget_font_window, 32, 0x09},
    {set_widget_font_window, 32, 0x09},
    {set_widget_font_window, 32, 0x09},
    {set_widget_font_window, 33, 0x00},
    {set_widget_font_window, 34, 0x00},
    {set_widget_font_window, 35, 0x00},
};

enum SetWidgetFontCalled : uint8_t {
    set_widget_font_calls_release_font,
    set_widget_font_calls_create_font
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetWidgetFontCall {
    SetWidgetFontCalled called{};
    uint8_t argument_count{};
    SetWidgetFontRef arguments[2]{};
    SetWidgetFontRef result{};
};

inline constexpr SetWidgetFontCall set_widget_font_calls[] = {
    {set_widget_font_calls_create_font, 2, {{-1, 11}, {-1, 22}}, {-1, 9}},
    {set_widget_font_calls_release_font, 1, {{-1, 4}}, {-1, 0}},
    {set_widget_font_calls_create_font, 2, {{-1, 11}, {-1, 22}}, {-1, 9}},
    {set_widget_font_calls_release_font, 1, {{-1, 0}}, {-1, 0}},
    {set_widget_font_calls_create_font, 2, {{-1, 11}, {-1, 22}}, {-1, 9}},
    {set_widget_font_calls_create_font, 2, {{-1, 33}, {-1, 44}}, {-1, 9}},
};
// End of reference cases jrpgvwpwyk.

// Reference cases, generated: set khkskpgvnw, 9 cases. Do not edit by hand.
enum SetNamedStateFrameBuffer : int8_t {
    set_named_state_frame_window,
    set_named_state_frame_hooks,
    set_named_state_frame_label,
    set_named_state_frame_text,
    set_named_state_frame_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetNamedStateFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetNamedStateFrameCase {
    const char* name{};
    SetNamedStateFrameRef window_ref{};
    SetNamedStateFrameRef name_ref{};
    SetNamedStateFrameRef text_ref{};
    uint32_t extra{};
    SetNamedStateFrameRef window_calls{};
    int32_t window_count{};
    SetNamedStateFrameRef window_begin{};
    uint32_t hooks_state{};
    uint8_t label_chars[8]{};
    uint8_t text_chars[8]{};
    int32_t slots_ids[3]{};
    /// Index into set_named_state_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_named_state_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetNamedStateFrameCase set_named_state_frame_cases[] = {
    {"null label",
     {set_named_state_frame_window, 0},
     {-1, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     0,
     0,
     0,
     0},
    {"empty label",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     0,
     0,
     0,
     0},
    {"named",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     0,
     1,
     0,
     3},
    {"missing state",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     1,
     0,
     3,
     1},
    {"clear",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {-1, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     1,
     4,
     4,
     2},
    {"empty resource",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     5,
     4,
     6,
     2},
    {"no label",
     {set_named_state_frame_window, 0},
     {-1, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     9,
     0,
     8,
     0},
    {"first state",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {102u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 5, 6},
     9,
     4,
     8,
     2},
    {"longer state name",
     {set_named_state_frame_window, 0},
     {set_named_state_frame_label, 0},
     {set_named_state_frame_text, 0},
     99u,
     {set_named_state_frame_hooks, 0},
     3,
     {set_named_state_frame_slots, 0},
     12606224u,
     {80u, 114u, 101u, 115u, 115u, 101u, 100u, 0u},
     {66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u},
     {-1, 5, 6},
     13,
     4,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetNamedStateFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetNamedStateFrameChange set_named_state_frame_changes[] = {
    {set_named_state_frame_slots, 8, 0x3f},
    {set_named_state_frame_slots, 8, 0xff},
    {set_named_state_frame_slots, 9, 0xff},
    {set_named_state_frame_slots, 10, 0xff},
    {set_named_state_frame_slots, 11, 0xff},
    {set_named_state_frame_slots, 8, 0xff},
    {set_named_state_frame_slots, 9, 0xff},
    {set_named_state_frame_slots, 10, 0xff},
    {set_named_state_frame_slots, 11, 0xff},
    {set_named_state_frame_slots, 0, 0x3f},
    {set_named_state_frame_slots, 1, 0x00},
    {set_named_state_frame_slots, 2, 0x00},
    {set_named_state_frame_slots, 3, 0x00},
    {set_named_state_frame_slots, 0, 0x3f},
    {set_named_state_frame_slots, 1, 0x00},
    {set_named_state_frame_slots, 2, 0x00},
    {set_named_state_frame_slots, 3, 0x00},
};

enum SetNamedStateFrameCalled : uint8_t {
    set_named_state_frame_calls_state_index,
    set_named_state_frame_calls_release,
    set_named_state_frame_calls_create
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetNamedStateFrameCall {
    SetNamedStateFrameCalled called{};
    uint8_t argument_count{};
    SetNamedStateFrameRef arguments[2]{};
    SetNamedStateFrameRef result{};
};

inline constexpr SetNamedStateFrameCall set_named_state_frame_calls[] = {
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 2}},
    {set_named_state_frame_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {set_named_state_frame_calls_create, 2, {{set_named_state_frame_text, 0}, {-1, 99}}, {-1, 63}},
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 4294967295}},
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 2}},
    {set_named_state_frame_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 2}},
    {set_named_state_frame_calls_release, 1, {{-1, 6}}, {-1, 0}},
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 0}},
    {set_named_state_frame_calls_create, 2, {{set_named_state_frame_text, 0}, {-1, 99}}, {-1, 63}},
    {set_named_state_frame_calls_state_index,
     2,
     {{set_named_state_frame_window, 0}, {set_named_state_frame_label, 0}},
     {-1, 0}},
    {set_named_state_frame_calls_create, 2, {{set_named_state_frame_text, 0}, {-1, 99}}, {-1, 63}},
};
// End of reference cases khkskpgvnw.

// Reference cases, generated: set yrkjzskrgr, 8 cases. Do not edit by hand.
enum SetNamedStateTextBuffer : int8_t {
    set_named_state_text_window,
    set_named_state_text_hooks,
    set_named_state_text_label,
    set_named_state_text_text,
    set_named_state_text_slots
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetNamedStateTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetNamedStateTextCase {
    const char* name{};
    SetNamedStateTextRef window_ref{};
    SetNamedStateTextRef name_ref{};
    SetNamedStateTextRef text_ref{};
    uint32_t extra{};
    SetNamedStateTextRef window_calls{};
    int32_t window_count{};
    SetNamedStateTextRef window_begin{};
    uint32_t hooks_state{};
    uint8_t label_chars[8]{};
    uint8_t text_chars[8]{};
    int32_t slots_ids[3]{};
    /// Index into set_named_state_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_named_state_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetNamedStateTextCase set_named_state_text_cases[] = {
    {"empty label",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     0,
     0,
     0,
     0},
    {"named",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     0,
     1,
     0,
     3},
    {"missing state",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     1,
     0,
     3,
     1},
    {"clear",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {-1, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     1,
     4,
     4,
     2},
    {"empty resource",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     5,
     4,
     6,
     2},
    {"no label",
     {set_named_state_text_window, 0},
     {-1, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {4, 5, 6},
     9,
     0,
     8,
     0},
    {"first state",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {110u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     {-1, 5, 6},
     9,
     4,
     8,
     2},
    {"longer state name",
     {set_named_state_text_window, 0},
     {set_named_state_text_label, 0},
     {set_named_state_text_text, 0},
     5u,
     {set_named_state_text_hooks, 0},
     3,
     {set_named_state_text_slots, 0},
     12606224u,
     {80u, 114u, 101u, 115u, 115u, 101u, 100u, 0u},
     {66u, 117u, 116u, 116u, 111u, 110u, 0u, 0u},
     {-1, 5, 6},
     13,
     4,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetNamedStateTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetNamedStateTextChange set_named_state_text_changes[] = {
    {set_named_state_text_slots, 4, 0x3f},
    {set_named_state_text_slots, 4, 0xff},
    {set_named_state_text_slots, 5, 0xff},
    {set_named_state_text_slots, 6, 0xff},
    {set_named_state_text_slots, 7, 0xff},
    {set_named_state_text_slots, 4, 0xff},
    {set_named_state_text_slots, 5, 0xff},
    {set_named_state_text_slots, 6, 0xff},
    {set_named_state_text_slots, 7, 0xff},
    {set_named_state_text_slots, 0, 0x3f},
    {set_named_state_text_slots, 1, 0x00},
    {set_named_state_text_slots, 2, 0x00},
    {set_named_state_text_slots, 3, 0x00},
    {set_named_state_text_slots, 0, 0x3f},
    {set_named_state_text_slots, 1, 0x00},
    {set_named_state_text_slots, 2, 0x00},
    {set_named_state_text_slots, 3, 0x00},
};

enum SetNamedStateTextCalled : uint8_t {
    set_named_state_text_calls_state_index,
    set_named_state_text_calls_release,
    set_named_state_text_calls_create
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetNamedStateTextCall {
    SetNamedStateTextCalled called{};
    uint8_t argument_count{};
    SetNamedStateTextRef arguments[2]{};
    SetNamedStateTextRef result{};
};

inline constexpr SetNamedStateTextCall set_named_state_text_calls[] = {
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 1}},
    {set_named_state_text_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {set_named_state_text_calls_create, 2, {{set_named_state_text_text, 0}, {-1, 5}}, {-1, 63}},
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 4294967295}},
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 1}},
    {set_named_state_text_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 1}},
    {set_named_state_text_calls_release, 1, {{-1, 5}}, {-1, 0}},
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 0}},
    {set_named_state_text_calls_create, 2, {{set_named_state_text_text, 0}, {-1, 5}}, {-1, 63}},
    {set_named_state_text_calls_state_index,
     2,
     {{set_named_state_text_window, 0}, {set_named_state_text_label, 0}},
     {-1, 0}},
    {set_named_state_text_calls_create, 2, {{set_named_state_text_text, 0}, {-1, 5}}, {-1, 63}},
};
// End of reference cases yrkjzskrgr.

// Reference cases, generated: set wqmvsqknnh, 7 cases. Do not edit by hand.
enum SetWidgetTextBuffer : int8_t { set_widget_text_window, set_widget_text_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetWidgetTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetWidgetTextCase {
    const char* name{};
    SetWidgetTextRef window_ref{};
    SetWidgetTextRef text_ref{};
    int32_t window_help{};
    uint8_t text_chars[8]{};
    /// Index into set_widget_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_widget_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetWidgetTextCase set_widget_text_cases[] = {
    {"new text",
     {set_widget_text_window, 0},
     {set_widget_text_text, 0},
     -1,
     {104u, 105u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     4,
     0,
     1},
    {"null text",
     {set_widget_text_window, 0},
     {-1, 0},
     -1,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     0,
     1,
     0},
    {"empty text",
     {set_widget_text_window, 0},
     {set_widget_text_text, 0},
     -1,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     0,
     1,
     0},
    {"replace",
     {set_widget_text_window, 0},
     {set_widget_text_text, 0},
     5,
     {104u, 105u, 0u, 0u, 0u, 0u, 0u, 0u},
     4,
     1,
     1,
     2},
    {"other negative",
     {set_widget_text_window, 0},
     {-1, 0},
     -2,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     5,
     1,
     3,
     1},
    {"zero handle",
     {set_widget_text_window, 0},
     {set_widget_text_text, 0},
     0,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6,
     1,
     4,
     2},
    {"longer caption",
     {set_widget_text_window, 0},
     {set_widget_text_text, 0},
     -1,
     {67u, 97u, 112u, 116u, 105u, 111u, 110u, 0u},
     7,
     4,
     6,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetWidgetTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetWidgetTextChange set_widget_text_changes[] = {
    {set_widget_text_window, 116, 0x0f},
    {set_widget_text_window, 117, 0x00},
    {set_widget_text_window, 118, 0x00},
    {set_widget_text_window, 119, 0x00},
    {set_widget_text_window, 116, 0x0f},
    {set_widget_text_window, 116, 0xff},
    {set_widget_text_window, 116, 0x0f},
    {set_widget_text_window, 116, 0x0f},
    {set_widget_text_window, 117, 0x00},
    {set_widget_text_window, 118, 0x00},
    {set_widget_text_window, 119, 0x00},
};

enum SetWidgetTextCalled : uint8_t {
    set_widget_text_calls_release_text,
    set_widget_text_calls_create_text
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetWidgetTextCall {
    SetWidgetTextCalled called{};
    uint8_t argument_count{};
    SetWidgetTextRef arguments[2]{};
    SetWidgetTextRef result{};
};

inline constexpr SetWidgetTextCall set_widget_text_calls[] = {
    {set_widget_text_calls_create_text, 2, {{set_widget_text_text, 0}, {-1, 0}}, {-1, 15}},
    {set_widget_text_calls_release_text, 1, {{-1, 5}}, {-1, 0}},
    {set_widget_text_calls_create_text, 2, {{set_widget_text_text, 0}, {-1, 0}}, {-1, 15}},
    {set_widget_text_calls_release_text, 1, {{-1, 4294967294}}, {-1, 0}},
    {set_widget_text_calls_release_text, 1, {{-1, 0}}, {-1, 0}},
    {set_widget_text_calls_create_text, 2, {{set_widget_text_text, 0}, {-1, 0}}, {-1, 15}},
    {set_widget_text_calls_create_text, 2, {{set_widget_text_text, 0}, {-1, 0}}, {-1, 15}},
};
// End of reference cases wqmvsqknnh.

// Reference cases, generated: set njhsrtprys, 9 cases. Do not edit by hand.
enum SetStateSampleBuffer : int8_t {
    set_state_sample_window,
    set_state_sample_sounds,
    set_state_sample_sample
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetStateSampleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetStateSampleCase {
    const char* name{};
    SetStateSampleRef window_ref{};
    int32_t index{};
    SetStateSampleRef sample_ref{};
    int32_t window_state_count{};
    SetStateSampleRef window_sound_begin{};
    int32_t sounds_s0{};
    int32_t sounds_s1{};
    uint8_t sample_chars[8]{};
    /// Index into set_state_sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into set_state_sample_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SetStateSampleCase set_state_sample_cases[] = {
    {"below",
     {set_state_sample_window, 0},
     -1,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     4,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     0,
     0,
     0},
    {"at count",
     {set_state_sample_window, 0},
     2,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     4,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     0,
     0,
     0},
    {"load",
     {set_state_sample_window, 0},
     0,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     4,
     {97u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     1,
     0,
     2},
    {"empty name",
     {set_state_sample_window, 0},
     0,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     4,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     1,
     4,
     2,
     1},
    {"null name",
     {set_state_sample_window, 0},
     0,
     {-1, 0},
     2,
     {set_state_sample_sounds, 0},
     -1,
     4,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     5,
     0,
     3,
     0},
    {"keep negative",
     {set_state_sample_window, 0},
     0,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     -2,
     4,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     5,
     1,
     3,
     0},
    {"release zero",
     {set_state_sample_window, 0},
     1,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     0,
     {98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     6,
     1,
     3,
     2},
    {"last slot",
     {set_state_sample_window, 0},
     1,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     -1,
     {98u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     7,
     4,
     5,
     1},
    {"longer name",
     {set_state_sample_window, 0},
     0,
     {set_state_sample_sample, 0},
     2,
     {set_state_sample_sounds, 0},
     3,
     4,
     {67u, 108u, 105u, 99u, 107u, 0u, 0u, 0u},
     11,
     1,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetStateSampleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetStateSampleChange set_state_sample_changes[] = {
    {set_state_sample_sounds, 0, 0x13},
    {set_state_sample_sounds, 0, 0xff},
    {set_state_sample_sounds, 1, 0xff},
    {set_state_sample_sounds, 2, 0xff},
    {set_state_sample_sounds, 3, 0xff},
    {set_state_sample_sounds, 0, 0xff},
    {set_state_sample_sounds, 4, 0x13},
    {set_state_sample_sounds, 4, 0x13},
    {set_state_sample_sounds, 5, 0x00},
    {set_state_sample_sounds, 6, 0x00},
    {set_state_sample_sounds, 7, 0x00},
    {set_state_sample_sounds, 0, 0x13},
};

enum SetStateSampleCalled : uint8_t {
    set_state_sample_calls_release_sound,
    set_state_sample_calls_load_sound
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SetStateSampleCall {
    SetStateSampleCalled called{};
    uint8_t argument_count{};
    SetStateSampleRef arguments[1]{};
    SetStateSampleRef result{};
};

inline constexpr SetStateSampleCall set_state_sample_calls[] = {
    {set_state_sample_calls_release_sound, 1, {{-1, 3}}, {-1, 0}},
    {set_state_sample_calls_load_sound, 1, {{set_state_sample_sample, 0}}, {-1, 19}},
    {set_state_sample_calls_release_sound, 1, {{-1, 3}}, {-1, 0}},
    {set_state_sample_calls_release_sound, 1, {{-1, 0}}, {-1, 0}},
    {set_state_sample_calls_load_sound, 1, {{set_state_sample_sample, 0}}, {-1, 19}},
    {set_state_sample_calls_load_sound, 1, {{set_state_sample_sample, 0}}, {-1, 19}},
    {set_state_sample_calls_release_sound, 1, {{-1, 3}}, {-1, 0}},
    {set_state_sample_calls_load_sound, 1, {{set_state_sample_sample, 0}}, {-1, 19}},
};
// End of reference cases njhsrtprys.

// Reference cases, generated: set grpvngpmpt, 5 cases. Do not edit by hand.
enum LoadFromStreamBuffer : int8_t {
    load_from_stream_window,
    load_from_stream_stream,
    load_from_stream_frames,
    load_from_stream_texts,
    load_from_stream_sounds,
    load_from_stream_namebuf,
    load_from_stream_child,
    load_from_stream_children
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadFromStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadFromStreamCase {
    const char* name{};
    LoadFromStreamRef window_ref{};
    LoadFromStreamRef stream_ref{};
    int32_t window_left{};
    int32_t window_top{};
    int32_t window_width{};
    int32_t window_height{};
    uint8_t window_enabled{};
    uint8_t window_hittable{};
    uint8_t window_active{};
    uint8_t window_close{};
    int32_t window_brush{};
    int32_t window_cursor{};
    int32_t window_font{};
    LoadFromStreamRef window_name{};
    LoadFromStreamRef window_parent{};
    int32_t window_state_index{};
    int32_t window_state_count{};
    LoadFromStreamRef window_frame_begin{};
    LoadFromStreamRef window_frame_end{};
    LoadFromStreamRef window_frame_cap{};
    LoadFromStreamRef window_text_begin{};
    LoadFromStreamRef window_text_end{};
    LoadFromStreamRef window_text_cap{};
    LoadFromStreamRef window_sound_begin{};
    LoadFromStreamRef window_sound_end{};
    LoadFromStreamRef window_sound_cap{};
    int32_t window_help{};
    LoadFromStreamRef window_kids{};
    LoadFromStreamRef window_kids_end{};
    LoadFromStreamRef window_kids_cap{};
    int32_t stream_numbers[12]{};
    uint8_t stream_flags[4]{};
    uint8_t stream_letters[2]{};
    LoadFromStreamRef result{};
    /// Index into load_from_stream_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into load_from_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadFromStreamCase load_from_stream_cases[] = {
    {"empty",
     {load_from_stream_window, 0},
     {load_from_stream_stream, 0},
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     3u,
     0,
     0,
     0,
     {-1, 0},
     {load_from_stream_child, 0},
     0,
     5,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {load_from_stream_children, 0},
     {load_from_stream_children, 0},
     {load_from_stream_children, 8},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0u, 0u, 0u, 0u},
     {65u, 66u},
     {load_from_stream_window, 0},
     0,
     11,
     0,
     20},
    {"filled",
     {load_from_stream_window, 0},
     {load_from_stream_stream, 0},
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     3u,
     0,
     0,
     0,
     {-1, 0},
     {load_from_stream_child, 0},
     0,
     5,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {load_from_stream_children, 0},
     {load_from_stream_children, 0},
     {load_from_stream_children, 8},
     {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2},
     {1u, 1u, 1u, 1u},
     {65u, 66u},
     {load_from_stream_window, 0},
     11,
     75,
     20,
     34},
    {"layout 1 inactive",
     {load_from_stream_window, 0},
     {load_from_stream_stream, 0},
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     3u,
     0,
     0,
     0,
     {-1, 0},
     {load_from_stream_child, 0},
     0,
     5,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {load_from_stream_children, 0},
     {load_from_stream_children, 0},
     {load_from_stream_children, 8},
     {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
     {0u, 0u, 0u, 0u},
     {65u, 66u},
     {load_from_stream_window, 0},
     86,
     61,
     54,
     28},
    {"layout 2 inactive",
     {load_from_stream_window, 0},
     {load_from_stream_stream, 0},
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     3u,
     0,
     0,
     0,
     {-1, 0},
     {load_from_stream_child, 0},
     0,
     5,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {load_from_stream_children, 0},
     {load_from_stream_children, 0},
     {load_from_stream_children, 8},
     {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2},
     {0u, 0u, 0u, 0u},
     {65u, 66u},
     {load_from_stream_window, 0},
     147,
     72,
     82,
     33},
    {"unequal counts",
     {load_from_stream_window, 0},
     {load_from_stream_stream, 0},
     0,
     0,
     0,
     0,
     0u,
     0u,
     0u,
     0u,
     0,
     0,
     0,
     {-1, 0},
     {-1, 0},
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {1, 17, 31, 68, 45, 0, 0, 0, 1, 2, 3, 0},
     {1u, 0u, 0u, 1u},
     {0u, 0u},
     {load_from_stream_window, 0},
     219,
     69,
     115,
     32},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LoadFromStreamChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LoadFromStreamChange load_from_stream_changes[] = {
    {load_from_stream_window, 23, 0x00},  {load_from_stream_window, 24, 0x65},
    {load_from_stream_window, 28, 0x66},  {load_from_stream_window, 32, 0x67},
    {load_from_stream_window, 41, 0x00},  {load_from_stream_window, 43, 0x00},
    {load_from_stream_window, 64, 0x00},  {load_from_stream_window, 116, 0xff},
    {load_from_stream_window, 117, 0xff}, {load_from_stream_window, 118, 0xff},
    {load_from_stream_window, 119, 0xff}, {load_from_stream_window, 4, 0x02},
    {load_from_stream_window, 8, 0x02},   {load_from_stream_window, 12, 0x02},
    {load_from_stream_window, 16, 0x02},  {load_from_stream_window, 20, 0x01},
    {load_from_stream_window, 21, 0x01},  {load_from_stream_window, 22, 0x01},
    {load_from_stream_window, 23, 0x00},  {load_from_stream_window, 24, 0x65},
    {load_from_stream_window, 28, 0x66},  {load_from_stream_window, 32, 0x67},
    {load_from_stream_window, 37, 0x15},  {load_from_stream_window, 39, 0x38},
    {load_from_stream_window, 41, 0x00},  {load_from_stream_window, 43, 0x00},
    {load_from_stream_window, 52, 0x04},  {load_from_stream_window, 60, 0x02},
    {load_from_stream_window, 64, 0x02},  {load_from_stream_window, 73, 0x12},
    {load_from_stream_window, 75, 0x38},  {load_from_stream_window, 76, 0x08},
    {load_from_stream_window, 77, 0x12},  {load_from_stream_window, 79, 0x38},
    {load_from_stream_window, 80, 0x08},  {load_from_stream_window, 81, 0x12},
    {load_from_stream_window, 83, 0x38},  {load_from_stream_window, 89, 0x13},
    {load_from_stream_window, 91, 0x38},  {load_from_stream_window, 92, 0x08},
    {load_from_stream_window, 93, 0x13},  {load_from_stream_window, 95, 0x38},
    {load_from_stream_window, 96, 0x08},  {load_from_stream_window, 97, 0x13},
    {load_from_stream_window, 99, 0x38},  {load_from_stream_window, 105, 0x14},
    {load_from_stream_window, 107, 0x38}, {load_from_stream_window, 108, 0x08},
    {load_from_stream_window, 109, 0x14}, {load_from_stream_window, 111, 0x38},
    {load_from_stream_window, 112, 0x08}, {load_from_stream_window, 113, 0x14},
    {load_from_stream_window, 115, 0x38}, {load_from_stream_window, 116, 0x2f},
    {load_from_stream_window, 117, 0x01}, {load_from_stream_frames, 0, 0xc9},
    {load_from_stream_frames, 1, 0x00},   {load_from_stream_frames, 2, 0x00},
    {load_from_stream_frames, 3, 0x00},   {load_from_stream_frames, 4, 0xca},
    {load_from_stream_frames, 5, 0x00},   {load_from_stream_frames, 6, 0x00},
    {load_from_stream_frames, 7, 0x00},   {load_from_stream_texts, 0, 0x2d},
    {load_from_stream_texts, 1, 0x01},    {load_from_stream_texts, 2, 0x00},
    {load_from_stream_texts, 3, 0x00},    {load_from_stream_texts, 4, 0x2e},
    {load_from_stream_texts, 5, 0x01},    {load_from_stream_texts, 6, 0x00},
    {load_from_stream_texts, 7, 0x00},    {load_from_stream_sounds, 0, 0x91},
    {load_from_stream_sounds, 1, 0x01},   {load_from_stream_sounds, 2, 0x00},
    {load_from_stream_sounds, 3, 0x00},   {load_from_stream_sounds, 4, 0x92},
    {load_from_stream_sounds, 5, 0x01},   {load_from_stream_sounds, 6, 0x00},
    {load_from_stream_sounds, 7, 0x00},   {load_from_stream_namebuf, 0, 0x41},
    {load_from_stream_namebuf, 1, 0x42},  {load_from_stream_namebuf, 2, 0x00},
    {load_from_stream_child, 41, 0x10},   {load_from_stream_child, 43, 0x38},
    {load_from_stream_children, 1, 0x16}, {load_from_stream_children, 3, 0x38},
    {load_from_stream_window, 4, 0x01},   {load_from_stream_window, 8, 0x01},
    {load_from_stream_window, 12, 0x01},  {load_from_stream_window, 16, 0x01},
    {load_from_stream_window, 23, 0x00},  {load_from_stream_window, 24, 0x65},
    {load_from_stream_window, 28, 0x66},  {load_from_stream_window, 32, 0x67},
    {load_from_stream_window, 37, 0x15},  {load_from_stream_window, 39, 0x38},
    {load_from_stream_window, 41, 0x00},  {load_from_stream_window, 43, 0x00},
    {load_from_stream_window, 52, 0x04},  {load_from_stream_window, 60, 0x01},
    {load_from_stream_window, 64, 0x01},  {load_from_stream_window, 73, 0x12},
    {load_from_stream_window, 75, 0x38},  {load_from_stream_window, 76, 0x04},
    {load_from_stream_window, 77, 0x12},  {load_from_stream_window, 79, 0x38},
    {load_from_stream_window, 80, 0x04},  {load_from_stream_window, 81, 0x12},
    {load_from_stream_window, 83, 0x38},  {load_from_stream_window, 89, 0x13},
    {load_from_stream_window, 91, 0x38},  {load_from_stream_window, 92, 0x04},
    {load_from_stream_window, 93, 0x13},  {load_from_stream_window, 95, 0x38},
    {load_from_stream_window, 96, 0x04},  {load_from_stream_window, 97, 0x13},
    {load_from_stream_window, 99, 0x38},  {load_from_stream_window, 105, 0x14},
    {load_from_stream_window, 107, 0x38}, {load_from_stream_window, 108, 0x04},
    {load_from_stream_window, 109, 0x14}, {load_from_stream_window, 111, 0x38},
    {load_from_stream_window, 112, 0x04}, {load_from_stream_window, 113, 0x14},
    {load_from_stream_window, 115, 0x38}, {load_from_stream_window, 116, 0xff},
    {load_from_stream_window, 117, 0xff}, {load_from_stream_window, 118, 0xff},
    {load_from_stream_window, 119, 0xff}, {load_from_stream_frames, 0, 0xc9},
    {load_from_stream_frames, 1, 0x00},   {load_from_stream_frames, 2, 0x00},
    {load_from_stream_frames, 3, 0x00},   {load_from_stream_texts, 0, 0x2d},
    {load_from_stream_texts, 1, 0x01},    {load_from_stream_texts, 2, 0x00},
    {load_from_stream_texts, 3, 0x00},    {load_from_stream_sounds, 0, 0x91},
    {load_from_stream_sounds, 1, 0x01},   {load_from_stream_sounds, 2, 0x00},
    {load_from_stream_sounds, 3, 0x00},   {load_from_stream_namebuf, 0, 0x41},
    {load_from_stream_namebuf, 1, 0x00},  {load_from_stream_child, 41, 0x10},
    {load_from_stream_child, 43, 0x38},   {load_from_stream_children, 1, 0x16},
    {load_from_stream_children, 3, 0x38}, {load_from_stream_window, 4, 0x02},
    {load_from_stream_window, 8, 0x02},   {load_from_stream_window, 12, 0x02},
    {load_from_stream_window, 16, 0x02},  {load_from_stream_window, 23, 0x00},
    {load_from_stream_window, 24, 0x65},  {load_from_stream_window, 28, 0x66},
    {load_from_stream_window, 32, 0x67},  {load_from_stream_window, 37, 0x15},
    {load_from_stream_window, 39, 0x38},  {load_from_stream_window, 41, 0x00},
    {load_from_stream_window, 43, 0x00},  {load_from_stream_window, 52, 0x04},
    {load_from_stream_window, 60, 0x02},  {load_from_stream_window, 64, 0x02},
    {load_from_stream_window, 73, 0x12},  {load_from_stream_window, 75, 0x38},
    {load_from_stream_window, 76, 0x08},  {load_from_stream_window, 77, 0x12},
    {load_from_stream_window, 79, 0x38},  {load_from_stream_window, 80, 0x08},
    {load_from_stream_window, 81, 0x12},  {load_from_stream_window, 83, 0x38},
    {load_from_stream_window, 89, 0x13},  {load_from_stream_window, 91, 0x38},
    {load_from_stream_window, 92, 0x08},  {load_from_stream_window, 93, 0x13},
    {load_from_stream_window, 95, 0x38},  {load_from_stream_window, 96, 0x08},
    {load_from_stream_window, 97, 0x13},  {load_from_stream_window, 99, 0x38},
    {load_from_stream_window, 105, 0x14}, {load_from_stream_window, 107, 0x38},
    {load_from_stream_window, 108, 0x08}, {load_from_stream_window, 109, 0x14},
    {load_from_stream_window, 111, 0x38}, {load_from_stream_window, 112, 0x08},
    {load_from_stream_window, 113, 0x14}, {load_from_stream_window, 115, 0x38},
    {load_from_stream_window, 116, 0x2f}, {load_from_stream_window, 117, 0x01},
    {load_from_stream_frames, 0, 0xc9},   {load_from_stream_frames, 1, 0x00},
    {load_from_stream_frames, 2, 0x00},   {load_from_stream_frames, 3, 0x00},
    {load_from_stream_frames, 4, 0xca},   {load_from_stream_frames, 5, 0x00},
    {load_from_stream_frames, 6, 0x00},   {load_from_stream_frames, 7, 0x00},
    {load_from_stream_texts, 0, 0x2d},    {load_from_stream_texts, 1, 0x01},
    {load_from_stream_texts, 2, 0x00},    {load_from_stream_texts, 3, 0x00},
    {load_from_stream_texts, 4, 0x2e},    {load_from_stream_texts, 5, 0x01},
    {load_from_stream_texts, 6, 0x00},    {load_from_stream_texts, 7, 0x00},
    {load_from_stream_sounds, 0, 0x91},   {load_from_stream_sounds, 1, 0x01},
    {load_from_stream_sounds, 2, 0x00},   {load_from_stream_sounds, 3, 0x00},
    {load_from_stream_sounds, 4, 0x92},   {load_from_stream_sounds, 5, 0x01},
    {load_from_stream_sounds, 6, 0x00},   {load_from_stream_sounds, 7, 0x00},
    {load_from_stream_namebuf, 0, 0x41},  {load_from_stream_namebuf, 1, 0x42},
    {load_from_stream_namebuf, 2, 0x00},  {load_from_stream_child, 41, 0x10},
    {load_from_stream_child, 43, 0x38},   {load_from_stream_children, 1, 0x16},
    {load_from_stream_children, 3, 0x38}, {load_from_stream_window, 4, 0x11},
    {load_from_stream_window, 8, 0x1f},   {load_from_stream_window, 12, 0x44},
    {load_from_stream_window, 16, 0x2d},  {load_from_stream_window, 20, 0x01},
    {load_from_stream_window, 24, 0xff},  {load_from_stream_window, 25, 0xff},
    {load_from_stream_window, 26, 0xff},  {load_from_stream_window, 27, 0xff},
    {load_from_stream_window, 28, 0xff},  {load_from_stream_window, 29, 0xff},
    {load_from_stream_window, 30, 0xff},  {load_from_stream_window, 31, 0xff},
    {load_from_stream_window, 32, 0xff},  {load_from_stream_window, 33, 0xff},
    {load_from_stream_window, 34, 0xff},  {load_from_stream_window, 35, 0xff},
    {load_from_stream_window, 73, 0x12},  {load_from_stream_window, 75, 0x38},
    {load_from_stream_window, 76, 0x04},  {load_from_stream_window, 77, 0x12},
    {load_from_stream_window, 79, 0x38},  {load_from_stream_window, 80, 0x04},
    {load_from_stream_window, 81, 0x12},  {load_from_stream_window, 83, 0x38},
    {load_from_stream_window, 89, 0x13},  {load_from_stream_window, 91, 0x38},
    {load_from_stream_window, 92, 0x08},  {load_from_stream_window, 93, 0x13},
    {load_from_stream_window, 95, 0x38},  {load_from_stream_window, 96, 0x08},
    {load_from_stream_window, 97, 0x13},  {load_from_stream_window, 99, 0x38},
    {load_from_stream_window, 105, 0x14}, {load_from_stream_window, 107, 0x38},
    {load_from_stream_window, 108, 0x0c}, {load_from_stream_window, 109, 0x14},
    {load_from_stream_window, 111, 0x38}, {load_from_stream_window, 112, 0x0c},
    {load_from_stream_window, 113, 0x14}, {load_from_stream_window, 115, 0x38},
    {load_from_stream_window, 116, 0xff}, {load_from_stream_window, 117, 0xff},
    {load_from_stream_window, 118, 0xff}, {load_from_stream_window, 119, 0xff},
    {load_from_stream_frames, 0, 0xff},   {load_from_stream_frames, 1, 0xff},
    {load_from_stream_frames, 2, 0xff},   {load_from_stream_frames, 3, 0xff},
    {load_from_stream_texts, 0, 0xff},    {load_from_stream_texts, 1, 0xff},
    {load_from_stream_texts, 2, 0xff},    {load_from_stream_texts, 3, 0xff},
    {load_from_stream_texts, 4, 0xff},    {load_from_stream_texts, 5, 0xff},
    {load_from_stream_texts, 6, 0xff},    {load_from_stream_texts, 7, 0xff},
    {load_from_stream_sounds, 0, 0xff},   {load_from_stream_sounds, 1, 0xff},
    {load_from_stream_sounds, 2, 0xff},   {load_from_stream_sounds, 3, 0xff},
    {load_from_stream_sounds, 4, 0xff},   {load_from_stream_sounds, 5, 0xff},
    {load_from_stream_sounds, 6, 0xff},   {load_from_stream_sounds, 7, 0xff},
    {load_from_stream_sounds, 8, 0xff},   {load_from_stream_sounds, 9, 0xff},
    {load_from_stream_sounds, 10, 0xff},  {load_from_stream_sounds, 11, 0xff},
};

enum LoadFromStreamCalled : uint8_t {
    load_from_stream_calls_read_int,
    load_from_stream_calls_read_byte,
    load_from_stream_calls_read_brush,
    load_from_stream_calls_read_cursor,
    load_from_stream_calls_read_font,
    load_from_stream_calls_allocate,
    load_from_stream_calls_skip_space,
    load_from_stream_calls_read_chars,
    load_from_stream_calls_set_count,
    load_from_stream_calls_read_frame,
    load_from_stream_calls_read_text,
    load_from_stream_calls_read_sound,
    load_from_stream_calls_read_child,
    load_from_stream_calls_focus,
    load_from_stream_calls_detach,
    load_from_stream_calls_grow,
    load_from_stream_calls_drop
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadFromStreamCall {
    LoadFromStreamCalled called{};
    uint8_t argument_count{};
    LoadFromStreamRef arguments[3]{};
    LoadFromStreamRef result{};
};

inline constexpr LoadFromStreamCall load_from_stream_calls[] = {
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 4}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 8}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 12}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 16}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 20}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 21}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 22}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 23}},
     {-1, 0}},
    {load_from_stream_calls_read_brush, 1, {{load_from_stream_stream, 0}}, {-1, 101}},
    {load_from_stream_calls_read_cursor, 1, {{load_from_stream_stream, 0}}, {-1, 102}},
    {load_from_stream_calls_read_font, 1, {{load_from_stream_stream, 0}}, {-1, 103}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 60}},
     {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_set_count, 2, {{load_from_stream_window, 0}, {-1, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 4}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 8}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 12}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 16}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 20}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 21}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 22}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 23}},
     {-1, 0}},
    {load_from_stream_calls_read_brush, 1, {{load_from_stream_stream, 0}}, {-1, 101}},
    {load_from_stream_calls_read_cursor, 1, {{load_from_stream_stream, 0}}, {-1, 102}},
    {load_from_stream_calls_read_font, 1, {{load_from_stream_stream, 0}}, {-1, 103}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_allocate, 1, {{-1, 3}}, {load_from_stream_namebuf, 0}},
    {load_from_stream_calls_skip_space,
     3,
     {{load_from_stream_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {-1, 0}},
    {load_from_stream_calls_read_chars,
     3,
     {{load_from_stream_stream, 0}, {load_from_stream_namebuf, 0}, {-1, 2}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 60}},
     {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_set_count, 2, {{load_from_stream_window, 0}, {-1, 2}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 201}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 202}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 301}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 302}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 401}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 402}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 303}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_child, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_detach, 1, {{load_from_stream_child, 0}}, {-1, 0}},
    {load_from_stream_calls_read_child, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_focus, 1, {{load_from_stream_window, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 4}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 8}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 12}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 16}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 20}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 21}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 22}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 23}},
     {-1, 0}},
    {load_from_stream_calls_read_brush, 1, {{load_from_stream_stream, 0}}, {-1, 101}},
    {load_from_stream_calls_read_cursor, 1, {{load_from_stream_stream, 0}}, {-1, 102}},
    {load_from_stream_calls_read_font, 1, {{load_from_stream_stream, 0}}, {-1, 103}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_allocate, 1, {{-1, 2}}, {load_from_stream_namebuf, 0}},
    {load_from_stream_calls_skip_space,
     3,
     {{load_from_stream_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {-1, 0}},
    {load_from_stream_calls_read_chars,
     3,
     {{load_from_stream_stream, 0}, {load_from_stream_namebuf, 0}, {-1, 1}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 60}},
     {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_set_count, 2, {{load_from_stream_window, 0}, {-1, 1}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 201}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 301}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 401}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_child, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_detach, 1, {{load_from_stream_child, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 4}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 8}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 12}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 16}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 20}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 21}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 22}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 23}},
     {-1, 0}},
    {load_from_stream_calls_read_brush, 1, {{load_from_stream_stream, 0}}, {-1, 101}},
    {load_from_stream_calls_read_cursor, 1, {{load_from_stream_stream, 0}}, {-1, 102}},
    {load_from_stream_calls_read_font, 1, {{load_from_stream_stream, 0}}, {-1, 103}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_allocate, 1, {{-1, 3}}, {load_from_stream_namebuf, 0}},
    {load_from_stream_calls_skip_space,
     3,
     {{load_from_stream_stream, 0}, {-1, 2147483647}, {-1, 32}},
     {-1, 0}},
    {load_from_stream_calls_read_chars,
     3,
     {{load_from_stream_stream, 0}, {load_from_stream_namebuf, 0}, {-1, 2}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 60}},
     {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_set_count, 2, {{load_from_stream_window, 0}, {-1, 2}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 201}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 202}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 301}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 302}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 401}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 402}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 303}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_child, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_detach, 1, {{load_from_stream_child, 0}}, {-1, 0}},
    {load_from_stream_calls_read_child, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 4}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 8}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 12}},
     {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 16}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 20}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 21}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 22}},
     {-1, 0}},
    {load_from_stream_calls_read_byte,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 23}},
     {-1, 0}},
    {load_from_stream_calls_read_brush, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_cursor, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_font, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int,
     2,
     {{load_from_stream_stream, 0}, {load_from_stream_window, 60}},
     {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_set_count, 2, {{load_from_stream_window, 0}, {-1, 0}}, {-1, 0}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_grow, 1, {{-1, 4}}, {load_from_stream_frames, 0}},
    {load_from_stream_calls_drop, 1, {{-1, 0}}, {-1, 0}},
    {load_from_stream_calls_read_frame, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_grow, 1, {{-1, 8}}, {load_from_stream_texts, 0}},
    {load_from_stream_calls_drop, 1, {{-1, 0}}, {-1, 0}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_text, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
    {load_from_stream_calls_grow, 1, {{-1, 12}}, {load_from_stream_sounds, 0}},
    {load_from_stream_calls_drop, 1, {{-1, 0}}, {-1, 0}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_sound, 1, {{load_from_stream_stream, 0}}, {-1, 4294967295}},
    {load_from_stream_calls_read_int, 2, {{load_from_stream_stream, 0}, {-2, 0}}, {-1, 0}},
};
// End of reference cases grpvngpmpt.

// Reference cases, generated: set qnnxyxyhgw, 6 cases. Do not edit by hand.
enum FocusTargetBuffer : int8_t {
    focus_target_window,
    focus_target_parent,
    focus_target_from,
    focus_target_hooks,
    focus_target_target
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FocusTargetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FocusTargetCase {
    const char* name{};
    FocusTargetRef window_ref{};
    FocusTargetRef from_ref{};
    uint32_t backwards{};
    FocusTargetRef window_calls{};
    uint8_t window_hittable{};
    FocusTargetRef window_parent{};
    FocusTargetRef parent_calls{};
    uint32_t hooks_focus{};
    FocusTargetRef result{};
    /// Index into focus_target_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FocusTargetCase focus_target_cases[] = {
    {"shown and hittable",
     {focus_target_window, 0},
     {focus_target_from, 0},
     1u,
     {-1, 0},
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     {focus_target_window, 0},
     0,
     1},
    {"shown not hittable",
     {focus_target_window, 0},
     {focus_target_from, 0},
     1u,
     {-1, 0},
     0u,
     {focus_target_parent, 0},
     {focus_target_hooks, 0},
     10476816u,
     {focus_target_target, 0},
     1,
     2},
    {"hidden no parent",
     {focus_target_window, 0},
     {focus_target_from, 0},
     1u,
     {-1, 0},
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     3,
     1},
    {"hidden parent is from",
     {focus_target_window, 0},
     {focus_target_parent, 0},
     7u,
     {-1, 0},
     1u,
     {focus_target_parent, 0},
     {focus_target_hooks, 0},
     10476816u,
     {-1, 0},
     4,
     1},
    {"hidden asks parent",
     {focus_target_window, 0},
     {focus_target_from, 0},
     7u,
     {-1, 0},
     1u,
     {focus_target_parent, 0},
     {focus_target_hooks, 0},
     10476816u,
     {focus_target_target, 0},
     5,
     2},
    {"shown low byte only",
     {focus_target_window, 0},
     {focus_target_from, 0},
     0u,
     {-1, 0},
     1u,
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     7,
     1},
};

enum FocusTargetCalled : uint8_t { focus_target_calls_is_shown, focus_target_calls_parent_focus };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FocusTargetCall {
    FocusTargetCalled called{};
    uint8_t argument_count{};
    FocusTargetRef arguments[3]{};
    FocusTargetRef result{};
};

inline constexpr FocusTargetCall focus_target_calls[] = {
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 1}},
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 1}},
    {focus_target_calls_parent_focus,
     3,
     {{focus_target_parent, 0}, {focus_target_window, 0}, {-1, 0}},
     {focus_target_target, 0}},
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 0}},
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 0}},
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 0}},
    {focus_target_calls_parent_focus,
     3,
     {{focus_target_parent, 0}, {focus_target_window, 0}, {-1, 0}},
     {focus_target_target, 0}},
    {focus_target_calls_is_shown, 1, {{focus_target_window, 0}}, {-1, 256}},
};

// End of reference cases qnnxyxyhgw.
// Reference cases, generated: set qrvqytqypn, 11 cases. Do not edit by hand.
enum KeyDownBuffer : int8_t {
    key_down_window,
    key_down_parent,
    key_down_self_vt,
    key_down_parent_vt,
    key_down_message,
    key_down_target
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct KeyDownCase {
    const char* name{};
    KeyDownRef window_ref{};
    KeyDownRef message_ref{};
    KeyDownRef window_calls{};
    KeyDownRef window_parent{};
    KeyDownRef parent_calls{};
    uint32_t self_vt_focus{};
    uint32_t parent_vt_focus{};
    uint32_t parent_vt_key{};
    int32_t message_code{};
    uint32_t result{};
    /// Index into key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr KeyDownCase key_down_cases[] = {
    {"null message",
     {key_down_window, 0},
     {-1, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     0,
     0u,
     0,
     0},
    {"other key no parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     8,
     939529216u,
     0,
     0},
    {"tab no parent misses",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     9,
     1u,
     0,
     2},
    {"tab no parent hits",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     9,
     287453953u,
     2,
     3},
    {"tab control high byte",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     9,
     1u,
     5,
     2},
    {"other key to parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {key_down_parent, 0},
     {key_down_parent_vt, 0},
     14687760u,
     10476816u,
     14673936u,
     10,
     16909060u,
     7,
     1},
    {"tab to parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {key_down_parent, 0},
     {key_down_parent_vt, 0},
     14687760u,
     10476816u,
     14673936u,
     9,
     287453953u,
     8,
     3},
    {"near tab",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {-1, 0},
     {-1, 0},
     14687760u,
     0u,
     0u,
     8,
     939529216u,
     11,
     0},
    {"down goes to parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {key_down_parent, 0},
     {key_down_parent_vt, 0},
     14687760u,
     10476816u,
     14673936u,
     406,
     256u,
     11,
     1},
    {"key before shift goes to parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {key_down_parent, 0},
     {key_down_parent_vt, 0},
     14687760u,
     10476816u,
     14673936u,
     407,
     1u,
     12,
     1},
    {"tab low byte only goes to parent",
     {key_down_window, 0},
     {key_down_message, 0},
     {key_down_self_vt, 0},
     {key_down_parent, 0},
     {key_down_parent_vt, 0},
     14687760u,
     10476816u,
     14673936u,
     265,
     256u,
     13,
     1},
};

enum KeyDownCalled : uint8_t {
    key_down_calls_key_is_down,
    key_down_calls_focus,
    key_down_calls_self_focus,
    key_down_calls_parent_focus,
    key_down_calls_parent_key
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KeyDownCall {
    KeyDownCalled called{};
    uint8_t argument_count{};
    KeyDownRef arguments[3]{};
    KeyDownRef result{};
};

inline constexpr KeyDownCall key_down_calls[] = {
    {key_down_calls_key_is_down, 1, {{-1, 408}}, {-1, 0}},
    {key_down_calls_self_focus,
     3,
     {{key_down_window, 0}, {key_down_window, 0}, {key_down_message, 0}},
     {-1, 0}},
    {key_down_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {key_down_calls_self_focus,
     3,
     {{key_down_window, 0}, {key_down_window, 0}, {key_down_message, 1}},
     {key_down_target, 0}},
    {key_down_calls_focus, 1, {{key_down_target, 0}}, {-1, 287454020}},
    {key_down_calls_key_is_down, 1, {{-1, 408}}, {-1, 256}},
    {key_down_calls_self_focus,
     3,
     {{key_down_window, 0}, {key_down_window, 0}, {key_down_message, 0}},
     {-1, 0}},
    {key_down_calls_parent_key, 2, {{key_down_parent, 0}, {key_down_message, 0}}, {-1, 16909060}},
    {key_down_calls_key_is_down, 1, {{-1, 408}}, {-1, 1}},
    {key_down_calls_parent_focus,
     3,
     {{key_down_parent, 0}, {key_down_window, 0}, {key_down_message, 1}},
     {key_down_target, 0}},
    {key_down_calls_focus, 1, {{key_down_target, 0}}, {-1, 287454020}},
    {key_down_calls_parent_key, 2, {{key_down_parent, 0}, {key_down_message, 0}}, {-1, 256}},
    {key_down_calls_parent_key, 2, {{key_down_parent, 0}, {key_down_message, 0}}, {-1, 1}},
    {key_down_calls_parent_key, 2, {{key_down_parent, 0}, {key_down_message, 0}}, {-1, 256}},
};

// End of reference cases qrvqytqypn.
// Reference cases, generated: set gxvtqqhqzz, 5 cases. Do not edit by hand.
enum RaiseWindowBuffer : int8_t {
    raise_window_child,
    raise_window_parent,
    raise_window_hooks,
    raise_window_kids,
    raise_window_other,
    raise_window_tail,
    raise_window_spare
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RaiseWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RaiseWindowCase {
    const char* name{};
    RaiseWindowRef window_ref{};
    RaiseWindowRef child_parent{};
    RaiseWindowRef parent_calls{};
    RaiseWindowRef parent_begin{};
    RaiseWindowRef parent_end{};
    RaiseWindowRef parent_cap{};
    uint32_t hooks_raise{};
    RaiseWindowRef kids_k0{};
    RaiseWindowRef kids_k1{};
    RaiseWindowRef kids_k2{};
    RaiseWindowRef kids_k3{};
    /// Index into raise_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into raise_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RaiseWindowCase raise_window_cases[] = {
    {"no parent",
     {raise_window_child, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     1},
    {"middle",
     {raise_window_child, 0},
     {raise_window_parent, 0},
     {raise_window_hooks, 0},
     {raise_window_kids, 0},
     {raise_window_kids, 12},
     {raise_window_kids, 16},
     16754960u,
     {raise_window_other, 0},
     {raise_window_child, 0},
     {raise_window_tail, 0},
     {-1, 0},
     0,
     2,
     1,
     1},
    {"already last",
     {raise_window_child, 0},
     {raise_window_parent, 0},
     {raise_window_hooks, 0},
     {raise_window_kids, 0},
     {raise_window_kids, 8},
     {raise_window_kids, 16},
     16754960u,
     {raise_window_other, 0},
     {raise_window_child, 0},
     {-1, 0},
     {-1, 0},
     2,
     0,
     2,
     1},
    {"missing",
     {raise_window_child, 0},
     {raise_window_parent, 0},
     {raise_window_hooks, 0},
     {raise_window_kids, 0},
     {raise_window_kids, 4},
     {raise_window_kids, 8},
     16754960u,
     {raise_window_other, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     0,
     3,
     1},
    {"full list",
     {raise_window_child, 0},
     {raise_window_parent, 0},
     {raise_window_hooks, 0},
     {raise_window_kids, 0},
     {raise_window_kids, 8},
     {raise_window_kids, 8},
     16754960u,
     {raise_window_child, 0},
     {raise_window_other, 0},
     {-1, 0},
     {-1, 0},
     2,
     2,
     4,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RaiseWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RaiseWindowChange raise_window_changes[] = {
    {raise_window_kids, 5, 0x15},
    {raise_window_kids, 9, 0x10},
    {raise_window_kids, 1, 0x14},
    {raise_window_kids, 5, 0x10},
};

enum RaiseWindowCalled : uint8_t {
    raise_window_calls_desktop_raise,
    raise_window_calls_parent_raise,
    raise_window_calls_allocate,
    raise_window_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RaiseWindowCall {
    RaiseWindowCalled called{};
    uint8_t argument_count{};
    RaiseWindowRef arguments[1]{};
    RaiseWindowRef result{};
};

inline constexpr RaiseWindowCall raise_window_calls[] = {
    {raise_window_calls_desktop_raise, 1, {{raise_window_child, 0}}, {-1, 0}},
    {raise_window_calls_parent_raise, 1, {{raise_window_parent, 0}}, {-1, 0}},
    {raise_window_calls_parent_raise, 1, {{raise_window_parent, 0}}, {-1, 0}},
    {raise_window_calls_parent_raise, 1, {{raise_window_parent, 0}}, {-1, 0}},
    {raise_window_calls_parent_raise, 1, {{raise_window_parent, 0}}, {-1, 0}},
};
// End of reference cases gxvtqqhqzz.

// Each small buffer starts on its own 256-byte boundary. Keeping their
// spacing lets us apply the recorded byte changes to child references.
constexpr oa_ref32 default_block(int buffer) {
    return static_cast<oa_ref32>(16 + buffer) * 256u;
}

template <class Ref>
oa_ref32 default_ref(Ref ref) {
    const auto offset = static_cast<oa_ref32>(ref.offset);
    return ref.buffer < 0 ? offset : default_block(ref.buffer) + offset;
}

template <class Call>
struct DefaultScript {
    const Call* calls{};
    uint32_t remaining{};
    void* blocks[8]{};

    Call take() {
        OA_CHECK(remaining != 0);
        if (remaining == 0)
            return {};
        --remaining;
        return *calls++;
    }

    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& script = *static_cast<DefaultScript*>(context);
        const auto buffer = (ref - default_block(0)) / 256u;
        OA_CHECK(buffer < 8 && script.blocks[buffer] != nullptr);
        if (buffer >= 8 || script.blocks[buffer] == nullptr)
            return nullptr;
        return static_cast<uint8_t*>(script.blocks[buffer]) + ref % 256u;
    }

    static oa_ref32 reference(void* context, const void* object) {
        if (object == nullptr)
            return 0;
        auto& script = *static_cast<DefaultScript*>(context);
        for (int buffer = 0; buffer < 8; ++buffer) {
            if (script.blocks[buffer] == object)
                return default_block(buffer);
        }
        OA_CHECK(false);
        return 0;
    }

    DesktopRecords records() {
        DesktopRecords result{};
        result.store = {this, bytes, reference};
        result.hooks.context = this;
        return result;
    }
};

void check_default_focus() {
    for (const auto& row : focus_target_cases) {
        using Script = DefaultScript<FocusTargetCall>;
        Script script{focus_target_calls + row.first_call, row.call_count};
        KingdomsWindow window{}, parent{}, from{}, target{};
        script.blocks[focus_target_window] = &window;
        script.blocks[focus_target_parent] = &parent;
        script.blocks[focus_target_from] = &from;
        script.blocks[focus_target_target] = &target;
        window.calls = default_ref(row.window_calls);
        window.parent = default_ref(row.window_parent);
        window.hittable = row.window_hittable;
        parent.calls = default_ref(row.parent_calls);

        // The shared body computes visibility from these bytes itself.
        const auto shown = script.take();
        OA_CHECK(shown.called == focus_target_calls_is_shown);
        OA_CHECK(default_ref(shown.arguments[0]) == default_ref(row.window_ref));
        window.enabled = static_cast<uint8_t>(shown.result.offset);
        parent.enabled = 1;
        auto records = script.records();
        records.hooks.focus_target = [](void* context, oa_ref32 owner, oa_ref32 child, bool back) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == focus_target_calls_parent_focus);
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(child == default_ref(call.arguments[1]));
            OA_CHECK(static_cast<int64_t>(back) == call.arguments[2].offset);
            return default_ref(call.result);
        };
        const auto before = window;
        const auto parent_before = parent;
        auto* start = static_cast<KingdomsWindow*>(script.blocks[row.from_ref.buffer]);
        auto* result = window_focus_target(records, window, start, row.backwards != 0);
        OA_CHECK(Script::reference(&script, result) == default_ref(row.result));
        OA_CHECK(script.remaining == 0);
        OA_CHECK(std::memcmp(&before, &window, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent_before, &parent, sizeof parent) == 0);
    }
}

void check_default_keys() {
    for (const auto& row : key_down_cases) {
        using Script = DefaultScript<KeyDownCall>;
        Script script{key_down_calls + row.first_call, row.call_count};
        KingdomsWindow window{}, parent{}, target{};
        WindowMessage message{};
        KingdomsUiBlock desktop{};
        script.blocks[key_down_window] = &window;
        script.blocks[key_down_parent] = &parent;
        script.blocks[key_down_target] = &target;
        script.blocks[key_down_message] = &message;
        script.blocks[6] = &desktop;
        window.calls = default_ref(row.window_calls);
        window.parent = default_ref(row.window_parent);
        parent.calls = default_ref(row.parent_calls);
        message.key = row.message_code;
        auto records = script.records();
        records.desktop = default_block(6);
        records.hooks.key_is_down = [](void* context, int32_t code) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == key_down_calls_key_is_down);
            OA_CHECK(code == call.arguments[0].offset);
            return static_cast<uint8_t>(call.result.offset) != 0;
        };
        records.hooks.focus_target = [](void* context, oa_ref32 owner, oa_ref32 child, bool back) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(
                call.called ==
                (owner == child ? key_down_calls_self_focus : key_down_calls_parent_focus)
            );
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(child == default_ref(call.arguments[1]));
            // Only the low byte of the direction word describes the key.
            OA_CHECK(
                static_cast<uint8_t>(back) == static_cast<uint8_t>(default_ref(call.arguments[2]))
            );
            return default_ref(call.result);
        };
        records.hooks.handle =
            [](void* context, oa_ref32 owner, int32_t code, const WindowMessage* key) {
                const auto call = static_cast<Script*>(context)->take();
                OA_CHECK(call.called == key_down_calls_parent_key);
                OA_CHECK(owner == default_ref(call.arguments[0]));
                OA_CHECK(code == 6);
                OA_CHECK(Script::reference(context, key) == default_ref(call.arguments[1]));
                return static_cast<uint8_t>(call.result.offset) != 0;
            };
        // Observe the desktop's focus assignment as it notifies the new owner.
        records.hooks.dispatch = [](void* context, oa_ref32 owner, const WindowMessage* note) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == key_down_calls_focus);
            OA_CHECK(owner == default_ref(call.arguments[0]));
            OA_CHECK(note != nullptr && note->code == 4);
            return true;
        };

        const auto before = window;
        const auto parent_before = parent;
        const auto key_before = message;
        const auto* key = row.message_ref.buffer < 0
                              ? nullptr
                              : static_cast<WindowMessage*>(script.blocks[row.message_ref.buffer]);
        auto* receiver = static_cast<KingdomsWindow*>(script.blocks[row.window_ref.buffer]);
        const bool handled = window_key_down(records, *receiver, key);
        OA_CHECK(handled == (static_cast<uint8_t>(row.result) != 0));
        OA_CHECK(script.remaining == 0);
        oa_ref32 focus = 0;
        for (uint32_t i = 0; i < row.call_count; ++i) {
            const auto& call = key_down_calls[row.first_call + i];
            if (call.called == key_down_calls_focus)
                focus = default_ref(call.arguments[0]);
        }
        OA_CHECK(static_cast<oa_ref32>(desktop.leading[4]) == focus);
        OA_CHECK(std::memcmp(&before, &window, sizeof window) == 0);
        OA_CHECK(std::memcmp(&parent_before, &parent, sizeof parent) == 0);
        OA_CHECK(std::memcmp(&key_before, &message, sizeof message) == 0);
    }
}

void check_default_raise() {
    for (const auto& row : raise_window_cases) {
        using Script = DefaultScript<RaiseWindowCall>;
        Script script{raise_window_calls + row.first_call, row.call_count};
        KingdomsWindow child{}, parent{};
        oa_ref32 slots[8]{
            default_ref(row.kids_k0),
            default_ref(row.kids_k1),
            default_ref(row.kids_k2),
            default_ref(row.kids_k3)
        };
        script.blocks[raise_window_child] = &child;
        script.blocks[raise_window_parent] = &parent;
        script.blocks[raise_window_kids] = slots;
        child.parent = default_ref(row.child_parent);
        parent.calls = default_ref(row.parent_calls);
        parent.children_begin = default_ref(row.parent_begin);
        parent.children_end = default_ref(row.parent_end);
        parent.children_cap = default_ref(row.parent_cap);
        uint8_t expected[sizeof slots];
        std::memcpy(expected, slots, sizeof slots);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = raise_window_changes[row.first_change + i];
            OA_CHECK(change.buffer == raise_window_kids && change.offset < sizeof slots);
            expected[change.offset] = change.value;
        }
        auto records = script.records();
        records.hooks.desktop_raise = [](void* context, oa_ref32 ref) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == raise_window_calls_desktop_raise);
            OA_CHECK(ref == default_ref(call.arguments[0]));
        };
        records.hooks.raise = [](void* context, oa_ref32 ref) {
            const auto call = static_cast<Script*>(context)->take();
            OA_CHECK(call.called == raise_window_calls_parent_raise);
            OA_CHECK(ref == default_ref(call.arguments[0]));
        };

        const auto before = child;
        const auto parent_before = parent;
        auto* receiver = static_cast<KingdomsWindow*>(script.blocks[row.window_ref.buffer]);
        window_raise(records, *receiver);
        OA_CHECK(script.remaining == 0);
        OA_CHECK(std::memcmp(&before, &child, sizeof child) == 0);
        OA_CHECK(std::memcmp(&parent_before, &parent, sizeof parent) == 0);
        OA_CHECK(std::memcmp(expected, slots, sizeof slots) == 0);
    }
}

void check_default_cases() {
    check_default_focus();
    check_default_keys();
    check_default_raise();
}

// Reference cases, generated: set rkxpyqxxyn, 8 cases. Do not edit by hand.
enum LastChildHitBuffer : int8_t {
    last_child_hit_windows,
    last_child_hit_slots,
    last_child_hit_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LastChildHitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LastChildHitCase {
    const char* name{};
    LastChildHitRef root{};
    int32_t x{};
    int32_t y{};
    LastChildHitRef windows_begin{};
    LastChildHitRef windows_end{};
    LastChildHitRef windows_branch{};
    LastChildHitRef windows_branch_end{};
    LastChildHitRef windows_calls0{};
    LastChildHitRef windows_calls1{};
    LastChildHitRef windows_calls2{};
    LastChildHitRef windows_calls3{};
    LastChildHitRef windows_parent1{};
    LastChildHitRef windows_parent2{};
    LastChildHitRef windows_parent3{};
    uint8_t windows_enabled0{};
    uint8_t windows_enabled1{};
    uint8_t windows_enabled2{};
    uint8_t windows_enabled3{};
    LastChildHitRef slots_children[4]{};
    LastChildHitRef result{};
    /// Index into last_child_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LastChildHitCase last_child_hit_cases[] = {
    {"hidden root",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     0u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {-1, 0},
     0,
     0},
    {"outside root",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {-1, 0},
     0,
     1},
    {"no children",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 0},
     1,
     1},
    {"last direct child",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 242},
     2,
     4},
    {"earlier descendant",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 363},
     6,
     4},
    {"hidden branch",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     0u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 242},
     10,
     2},
    {"root alone",
     {last_child_hit_windows, 0},
     126,
     57,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 0},
     12,
     3},
    {"negative point",
     {last_child_hit_windows, 0},
     -27,
     -128,
     {last_child_hit_slots, 0},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 12},
     {last_child_hit_slots, 16},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_methods, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 0},
     {last_child_hit_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{last_child_hit_windows, 121},
      {-1, 0},
      {last_child_hit_windows, 242},
      {last_child_hit_windows, 363}},
     {last_child_hit_windows, 242},
     15,
     4},
};

enum LastChildHitCalled : uint8_t { last_child_hit_calls_contains };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LastChildHitCall {
    LastChildHitCalled called{};
    uint8_t argument_count{};
    LastChildHitRef arguments[3]{};
    LastChildHitRef result{};
};

inline constexpr LastChildHitCall last_child_hit_calls[] = {
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 0}},
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 121}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 363}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 242}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 121}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 363}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 242}, {-1, 126}, {-1, 57}},
     {-1, 0}},
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 242}, {-1, 126}, {-1, 57}},
     {-1, 1}},
    {last_child_hit_calls_contains, 3, {{last_child_hit_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 121}, {-1, 126}, {-1, 57}},
     {-1, 0}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 242}, {-1, 126}, {-1, 57}},
     {-1, 0}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 0}, {-1, 4294967269}, {-1, 4294967168}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 121}, {-1, 4294967269}, {-1, 4294967168}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 363}, {-1, 4294967269}, {-1, 4294967168}},
     {-1, 1}},
    {last_child_hit_calls_contains,
     3,
     {{last_child_hit_windows, 242}, {-1, 4294967269}, {-1, 4294967168}},
     {-1, 1}},
};

// End of reference cases rkxpyqxxyn.
// Reference cases, generated: set typxqpphgt, 7 cases. Do not edit by hand.
enum ChildAtPointBuffer : int8_t {
    child_at_point_windows,
    child_at_point_slots,
    child_at_point_methods
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChildAtPointRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChildAtPointCase {
    const char* name{};
    ChildAtPointRef root{};
    int32_t x{};
    int32_t y{};
    ChildAtPointRef windows_begin{};
    ChildAtPointRef windows_end{};
    ChildAtPointRef windows_branch{};
    ChildAtPointRef windows_branch_end{};
    ChildAtPointRef windows_calls0{};
    ChildAtPointRef windows_calls1{};
    ChildAtPointRef windows_calls2{};
    ChildAtPointRef windows_calls3{};
    ChildAtPointRef windows_parent1{};
    ChildAtPointRef windows_parent2{};
    ChildAtPointRef windows_parent3{};
    uint8_t windows_enabled0{};
    uint8_t windows_enabled1{};
    uint8_t windows_enabled2{};
    uint8_t windows_enabled3{};
    ChildAtPointRef slots_children[4]{};
    ChildAtPointRef result{};
    /// Index into child_at_point_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChildAtPointCase child_at_point_cases[] = {
    {"hidden root",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     0u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {-1, 0},
     0,
     1},
    {"outside root",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {-1, 0},
     1,
     1},
    {"no children",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {child_at_point_windows, 0},
     2,
     1},
    {"last child",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {child_at_point_windows, 242},
     3,
     3},
    {"keep earlier match",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {child_at_point_windows, 363},
     6,
     3},
    {"root alone",
     {child_at_point_windows, 0},
     126,
     57,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {child_at_point_windows, 0},
     9,
     3},
    {"negative point",
     {child_at_point_windows, 0},
     -27,
     -128,
     {child_at_point_slots, 0},
     {child_at_point_slots, 12},
     {child_at_point_slots, 12},
     {child_at_point_slots, 16},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_methods, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 0},
     {child_at_point_windows, 121},
     1u,
     1u,
     1u,
     1u,
     {{child_at_point_windows, 121},
      {-1, 0},
      {child_at_point_windows, 242},
      {child_at_point_windows, 363}},
     {child_at_point_windows, 242},
     12,
     3},
};

enum ChildAtPointCalled : uint8_t { child_at_point_calls_contains, child_at_point_calls_child };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChildAtPointCall {
    ChildAtPointCalled called{};
    uint8_t argument_count{};
    ChildAtPointRef arguments[3]{};
    ChildAtPointRef result{};
};

inline constexpr ChildAtPointCall child_at_point_calls[] = {
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 0}},
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {child_at_point_calls_child,
     3,
     {{child_at_point_windows, 121}, {-1, 126}, {-1, 57}},
     {child_at_point_windows, 363}},
    {child_at_point_calls_child,
     3,
     {{child_at_point_windows, 242}, {-1, 126}, {-1, 57}},
     {child_at_point_windows, 242}},
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {child_at_point_calls_child,
     3,
     {{child_at_point_windows, 121}, {-1, 126}, {-1, 57}},
     {child_at_point_windows, 363}},
    {child_at_point_calls_child, 3, {{child_at_point_windows, 242}, {-1, 126}, {-1, 57}}, {-1, 0}},
    {child_at_point_calls_contains, 3, {{child_at_point_windows, 0}, {-1, 126}, {-1, 57}}, {-1, 1}},
    {child_at_point_calls_child, 3, {{child_at_point_windows, 121}, {-1, 126}, {-1, 57}}, {-1, 0}},
    {child_at_point_calls_child, 3, {{child_at_point_windows, 242}, {-1, 126}, {-1, 57}}, {-1, 0}},
    {child_at_point_calls_contains,
     3,
     {{child_at_point_windows, 0}, {-1, 4294967269}, {-1, 4294967168}},
     {-1, 1}},
    {child_at_point_calls_child,
     3,
     {{child_at_point_windows, 121}, {-1, 4294967269}, {-1, 4294967168}},
     {child_at_point_windows, 363}},
    {child_at_point_calls_child,
     3,
     {{child_at_point_windows, 242}, {-1, 4294967269}, {-1, 4294967168}},
     {child_at_point_windows, 242}},
};

// End of reference cases typxqpphgt.
// Reference cases, generated: set gzmtkskxhr, 8 cases. Do not edit by hand.
enum FindChildByNameBuffer : int8_t {
    find_child_by_name_windows,
    find_child_by_name_slots,
    find_child_by_name_methods,
    find_child_by_name_names
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindChildByNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindChildByNameCase {
    const char* name{};
    FindChildByNameRef root{};
    FindChildByNameRef query{};
    FindChildByNameRef kind{};
    FindChildByNameRef windows_begin{};
    FindChildByNameRef windows_end{};
    FindChildByNameRef windows_branch{};
    FindChildByNameRef windows_branch_end{};
    FindChildByNameRef windows_calls0{};
    FindChildByNameRef windows_calls1{};
    FindChildByNameRef windows_calls2{};
    FindChildByNameRef windows_calls3{};
    FindChildByNameRef windows_first{};
    FindChildByNameRef windows_last{};
    FindChildByNameRef windows_inner{};
    FindChildByNameRef slots_children[4]{};
    uint8_t names_text[12]{};
    FindChildByNameRef result{};
    /// Index into find_child_by_name_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindChildByNameCase find_child_by_name_cases[] = {
    {"null query",
     {find_child_by_name_windows, 0},
     {-1, 0},
     {-1, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 4},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {-1, 0},
     0,
     0},
    {"empty list",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {-1, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 4},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {-1, 0},
     0,
     0},
    {"case and depth",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {-1, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 4},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {find_child_by_name_windows, 363},
     0,
     0},
    {"check class then descend",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 8},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {find_child_by_name_windows, 363},
     0,
     2},
    {"reject all classes",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 8},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {-1, 0},
     2,
     3},
    {"unnamed first",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 8},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {-1, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 4},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {find_child_by_name_windows, 242},
     5,
     1},
    {"first match",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 0},
     {-1, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {find_child_by_name_windows, 121},
     6,
     0},
    {"no match",
     {find_child_by_name_windows, 0},
     {find_child_by_name_names, 8},
     {-1, 0},
     {find_child_by_name_slots, 0},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 12},
     {find_child_by_name_slots, 16},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_methods, 0},
     {find_child_by_name_names, 4},
     {find_child_by_name_names, 0},
     {find_child_by_name_names, 0},
     {{find_child_by_name_windows, 121},
      {-1, 0},
      {find_child_by_name_windows, 242},
      {find_child_by_name_windows, 363}},
     {66u, 111u, 120u, 0u, 98u, 111u, 120u, 0u, 84u, 111u, 112u, 0u},
     {-1, 0},
     6,
     0},
};

enum FindChildByNameCalled : uint8_t { find_child_by_name_calls_kind };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindChildByNameCall {
    FindChildByNameCalled called{};
    uint8_t argument_count{};
    FindChildByNameRef arguments[2]{};
    FindChildByNameRef result{};
};

inline constexpr FindChildByNameCall find_child_by_name_calls[] = {
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 121}, {find_child_by_name_names, 8}},
     {-1, 0}},
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 363}, {find_child_by_name_names, 8}},
     {-1, 1}},
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 121}, {find_child_by_name_names, 8}},
     {-1, 0}},
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 363}, {find_child_by_name_names, 8}},
     {-1, 0}},
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 242}, {find_child_by_name_names, 8}},
     {-1, 0}},
    {find_child_by_name_calls_kind,
     2,
     {{find_child_by_name_windows, 242}, {find_child_by_name_names, 8}},
     {-1, 1}},
};

// End of reference cases gzmtkskxhr.
// Reference cases, generated: set qrhpkyrghr, 6 cases. Do not edit by hand.
enum ClampWidgetBuffer : int8_t { clamp_widget_windows, clamp_widget_slots, clamp_widget_desk };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClampWidgetRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClampWidgetCase {
    const char* name{};
    ClampWidgetRef root{};
    int32_t x{};
    int32_t y{};
    ClampWidgetRef windows_begin{};
    ClampWidgetRef windows_end{};
    ClampWidgetRef windows_parent{};
    ClampWidgetRef windows_child_parent{};
    int32_t windows_box[4]{};
    int32_t windows_child[4]{};
    int32_t windows_bounds[4]{};
    ClampWidgetRef slots_children[4]{};
    int32_t desk_width{};
    int32_t desk_height{};
    ClampWidgetRef desktop{};
    /// Index into clamp_widget_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClampWidgetCase clamp_widget_cases[] = {
    {"desktop low",
     {clamp_widget_windows, 0},
     -200,
     -100,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 8},
     {-1, 0},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     0,
     16},
    {"desktop high",
     {clamp_widget_windows, 0},
     700,
     650,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 0},
     {-1, 0},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     16,
     4},
    {"inside",
     {clamp_widget_windows, 0},
     91,
     113,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 8},
     {-1, 0},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     20,
     4},
    {"parent low and high",
     {clamp_widget_windows, 0},
     10,
     290,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 8},
     {clamp_widget_windows, 242},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     24,
     5},
    {"parent high and low",
     {clamp_widget_windows, 0},
     109,
     2,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 0},
     {clamp_widget_windows, 242},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     29,
     2},
    {"same position",
     {clamp_widget_windows, 0},
     52,
     61,
     {clamp_widget_slots, 0},
     {clamp_widget_slots, 8},
     {clamp_widget_windows, 242},
     {clamp_widget_windows, 0},
     {52, 61, 40, 27},
     {58, 65, 4, 7},
     {20, 30, 120, 250},
     {{clamp_widget_windows, 121},
      {-1, 0},
      {clamp_widget_windows, 242},
      {clamp_widget_windows, 363}},
     640,
     480,
     {clamp_widget_desk, 0},
     31,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClampWidgetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClampWidgetChange clamp_widget_changes[] = {
    {clamp_widget_windows, 4, 0xdd},   {clamp_widget_windows, 5, 0xff},
    {clamp_widget_windows, 6, 0xff},   {clamp_widget_windows, 7, 0xff},
    {clamp_widget_windows, 8, 0xea},   {clamp_widget_windows, 9, 0xff},
    {clamp_widget_windows, 10, 0xff},  {clamp_widget_windows, 11, 0xff},
    {clamp_widget_windows, 125, 0xe3}, {clamp_widget_windows, 126, 0xff},
    {clamp_widget_windows, 127, 0xff}, {clamp_widget_windows, 128, 0xff},
    {clamp_widget_windows, 129, 0xee}, {clamp_widget_windows, 130, 0xff},
    {clamp_widget_windows, 131, 0xff}, {clamp_widget_windows, 132, 0xff},
    {clamp_widget_windows, 4, 0x7b},   {clamp_widget_windows, 5, 0x02},
    {clamp_widget_windows, 8, 0xdb},   {clamp_widget_windows, 9, 0x01},
    {clamp_widget_windows, 4, 0x5b},   {clamp_widget_windows, 8, 0x71},
    {clamp_widget_windows, 125, 0x61}, {clamp_widget_windows, 129, 0x75},
    {clamp_widget_windows, 4, 0x14},   {clamp_widget_windows, 8, 0xfd},
    {clamp_widget_windows, 125, 0x1a}, {clamp_widget_windows, 129, 0x01},
    {clamp_widget_windows, 130, 0x01}, {clamp_widget_windows, 4, 0x64},
    {clamp_widget_windows, 8, 0x1e},
};
// End of reference cases qrhpkyrghr.

// Each block has its own range of byte references. The first two blocks
// always hold the windows and child references. The move cases put the
// desktop where the searches put their method table.
constexpr oa_ref32 routing_block = 1024;

oa_ref32 routing_ref(const auto& ref) {
    return static_cast<oa_ref32>(ref.buffer + 1) * routing_block +
           static_cast<oa_ref32>(ref.offset);
}

struct RoutingTree {
    KingdomsWindow windows[4]{};
    oa_ref32 slots[4]{};
    KingdomsUiBlock desktop{};
    char names[12]{};

    explicit RoutingTree(const auto& row) {
        windows[0].children_begin = routing_ref(row.windows_begin);
        windows[0].children_end = routing_ref(row.windows_end);
        for (uint32_t i = 0; i < 4; ++i) {
            slots[i] = routing_ref(row.slots_children[i]);
        }
    }

    void branch(const auto& row) {
        windows[1].children_begin = routing_ref(row.windows_branch);
        windows[1].children_end = routing_ref(row.windows_branch_end);
        windows[0].calls = routing_ref(row.windows_calls0);
        windows[1].calls = routing_ref(row.windows_calls1);
        windows[2].calls = routing_ref(row.windows_calls2);
        windows[3].calls = routing_ref(row.windows_calls3);
    }

    void check(const RoutingTree& expected) const {
        OA_CHECK(std::memcmp(windows, expected.windows, sizeof windows) == 0);
        OA_CHECK(std::memcmp(slots, expected.slots, sizeof slots) == 0);
        OA_CHECK(std::memcmp(&desktop, &expected.desktop, sizeof desktop) == 0);
        OA_CHECK(std::memcmp(names, expected.names, sizeof names) == 0);
    }

    KingdomsWindow* window(const auto& ref) {
        const oa_ref32 value = routing_ref(ref);
        if (value == 0) {
            return nullptr;
        }
        for (uint32_t i = 0; i < 4; ++i) {
            if (value == routing_block + i * sizeof(KingdomsWindow)) {
                return &windows[i];
            }
        }
        std::abort();
    }

    char* text(oa_ref32 ref) {
        if (ref == 0) {
            return nullptr;
        }
        const auto offset = ref - 4 * routing_block;
        if (offset >= sizeof names) {
            std::abort();
        }
        return names + offset;
    }

    DesktopRecords records() {
        DesktopRecords result{};
        result.store.context = this;
        result.store.bytes = [](void* context, oa_ref32 value) -> uint8_t* {
            auto& tree = *static_cast<RoutingTree*>(context);
            if (value - routing_block < sizeof tree.windows) {
                return reinterpret_cast<uint8_t*>(&tree.windows) + (value - routing_block);
            }
            if (value - 2 * routing_block < sizeof tree.slots) {
                return reinterpret_cast<uint8_t*>(&tree.slots) + (value - 2 * routing_block);
            }
            if (value == 3 * routing_block) {
                return reinterpret_cast<uint8_t*>(&tree.desktop);
            }
            std::abort();
        };
        result.store.reference_of = [](void* context, const void* window) -> oa_ref32 {
            auto& tree = *static_cast<RoutingTree*>(context);
            for (uint32_t i = 0; i < 4; ++i) {
                if (window == &tree.windows[i]) {
                    return routing_block + i * static_cast<oa_ref32>(sizeof(KingdomsWindow));
                }
            }
            std::abort();
        };
        result.store.name_text = [](void* context, oa_ref32 ref) {
            return static_cast<RoutingTree*>(context)->text(ref);
        };
        return result;
    }
};

template <class Call>
struct RoutingCalls {
    const Call* next{};
    const Call* end{};

    const Call& take(oa_ref32 window) {
        if (next == end) {
            std::abort();
        }
        const auto& call = *next++;
        OA_CHECK(window == routing_ref(call.arguments[0]));
        return call;
    }

    const Call& point(oa_ref32 window, int32_t x, int32_t y) {
        const auto& call = take(window);
        OA_CHECK(call.argument_count == 3);
        OA_CHECK(static_cast<uint32_t>(x) == call.arguments[1].offset);
        OA_CHECK(static_cast<uint32_t>(y) == call.arguments[2].offset);
        return call;
    }
};

template <class Call>
void check_point_search(const auto& row, const Call* calls) {
    RoutingTree tree(row);
    tree.branch(row);
    tree.windows[0].enabled = row.windows_enabled0;
    tree.windows[1].enabled = row.windows_enabled1;
    tree.windows[2].enabled = row.windows_enabled2;
    tree.windows[3].enabled = row.windows_enabled3;
    tree.windows[1].parent = routing_ref(row.windows_parent1);
    tree.windows[2].parent = routing_ref(row.windows_parent2);
    tree.windows[3].parent = routing_ref(row.windows_parent3);
    const RoutingTree before = tree;
    auto records = tree.records();
    RoutingCalls<Call> script{calls + row.first_call, calls + row.first_call + row.call_count};
    records.hooks.context = &script;
    records.hooks.contains = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
        auto& answers = *static_cast<RoutingCalls<Call>*>(context);
        const auto& call = answers.point(window, x, y);
        if constexpr (std::is_same_v<Call, LastChildHitCall>) {
            OA_CHECK(call.called == last_child_hit_calls_contains);
        } else {
            OA_CHECK(call.called == child_at_point_calls_contains);
        }
        return call.result.offset != 0;
    };
    auto& root = *tree.window(row.root);
    KingdomsWindow* hit = nullptr;
    if constexpr (std::is_same_v<Call, LastChildHitCall>) {
        hit = window_hit(records, root, row.x, row.y);
    } else {
        records.hooks.child_hit = [](void* context, oa_ref32 window, int32_t x, int32_t y) {
            auto& answers = *static_cast<RoutingCalls<Call>*>(context);
            const auto& call = answers.point(window, x, y);
            OA_CHECK(call.called == child_at_point_calls_child);
            return routing_ref(call.result);
        };
        hit = window_child_at(records, root, row.x, row.y);
    }
    OA_CHECK(hit == tree.window(row.result));
    OA_CHECK(script.next == script.end);
    tree.check(before);
}

void check_child_names(const FindChildByNameCase& row) {
    RoutingTree tree(row);
    tree.branch(row);
    std::memcpy(tree.names, row.names_text, sizeof tree.names);
    tree.windows[1].name = routing_ref(row.windows_first);
    tree.windows[2].name = routing_ref(row.windows_last);
    tree.windows[3].name = routing_ref(row.windows_inner);
    const RoutingTree before = tree;
    auto records = tree.records();
    const auto* first = find_child_by_name_calls + row.first_call;

    struct ClassTest {
        RoutingTree& tree;
        RoutingCalls<FindChildByNameCall> answers;
    } script{tree, {first, first + row.call_count}};

    records.hooks.context = &script;
    records.hooks.is_class = [](void* context, oa_ref32 window, const char* kind) {
        auto& test = *static_cast<ClassTest*>(context);
        const auto& call = test.answers.take(window);
        OA_CHECK(call.called == find_child_by_name_calls_kind);
        OA_CHECK(call.argument_count == 2);
        OA_CHECK(std::strcmp(kind, test.tree.text(routing_ref(call.arguments[1]))) == 0);
        return call.result.offset != 0;
    };
    const auto* found = window_named(
        records,
        *tree.window(row.root),
        tree.text(routing_ref(row.query)),
        tree.text(routing_ref(row.kind))
    );
    OA_CHECK(found == tree.window(row.result));
    OA_CHECK(script.answers.next == script.answers.end);
    tree.check(before);
}

void check_move_case(const ClampWidgetCase& row) {
    RoutingTree tree(row);
    tree.desktop.leading[2] = row.desk_width;
    tree.desktop.leading[3] = row.desk_height;
    tree.windows[0].parent = routing_ref(row.windows_parent);
    tree.windows[1].parent = routing_ref(row.windows_child_parent);
    auto box = [](KingdomsWindow& window, const int32_t* coords) {
        window.left = coords[0];
        window.top = coords[1];
        window.width = coords[2];
        window.height = coords[3];
    };
    box(tree.windows[0], row.windows_box);
    box(tree.windows[1], row.windows_child);
    box(tree.windows[2], row.windows_bounds);

    RoutingTree expected = tree;
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = clamp_widget_changes[row.first_change + i];
        OA_CHECK(change.buffer == clamp_widget_windows);
        reinterpret_cast<uint8_t*>(&expected.windows)[change.offset] = change.value;
    }
    auto records = tree.records();
    records.desktop = routing_ref(row.desktop);
    gui_clamp_widget_in_parent(records, *tree.window(row.root), row.x, row.y);
    tree.check(expected);
}

// Reference cases, generated: set rgywyhjtjs, 6 cases. Do not edit by hand.
enum WindowClassBuffer : int8_t { window_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowClassCase {
    const char* name{};
    WindowClassRef asked{};
    uint8_t word_chars[9]{};
    uint8_t result{};
};

inline constexpr WindowClassCase window_class_cases[] = {
    {"null", {-1, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {"empty", {window_class_word, 0}, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, 0u},
    {"Window", {window_class_word, 0}, {87u, 105u, 110u, 100u, 111u, 119u, 0u, 0u, 0u}, 1u},
    {"window", {window_class_word, 0}, {119u, 105u, 110u, 100u, 111u, 119u, 0u, 0u, 0u}, 0u},
    {"Window2", {window_class_word, 0}, {87u, 105u, 110u, 100u, 111u, 119u, 50u, 0u, 0u}, 0u},
    {"Windo", {window_class_word, 0}, {87u, 105u, 110u, 100u, 111u, 0u, 0u, 0u, 0u}, 0u},
};
// End of reference cases rgywyhjtjs.

void check_routing_cases() {
    for (const auto& row : window_class_cases) {
        const auto* name = row.asked.buffer == window_class_word
                               ? reinterpret_cast<const char*>(row.word_chars) + row.asked.offset
                               : nullptr;
        OA_CHECK(window_class_name_is(name) == (row.result != 0));
    }
    for (const auto& row : last_child_hit_cases) {
        check_point_search(row, last_child_hit_calls);
    }
    for (const auto& row : child_at_point_cases) {
        check_point_search(row, child_at_point_calls);
    }
    for (const auto& row : find_child_by_name_cases) {
        check_child_names(row);
    }
    for (const auto& row : clamp_widget_cases) {
        check_move_case(row);
    }
}

// Reference cases, generated: set smksryqqkk, 9 cases. Do not edit by hand.
enum WindowReparentBuffer : int8_t {
    window_reparent_window,
    window_reparent_old,
    window_reparent_next,
    window_reparent_before,
    window_reparent_after,
    window_reparent_other,
    window_reparent_sibling
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowReparentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowReparentCase {
    const char* name{};
    WindowReparentRef self{};
    WindowReparentRef parent{};
    int32_t window_font{};
    WindowReparentRef window_parent{};
    int32_t old_font{};
    WindowReparentRef old_begin{};
    WindowReparentRef old_end{};
    WindowReparentRef old_cap{};
    int32_t next_font{};
    WindowReparentRef next_begin{};
    WindowReparentRef next_end{};
    WindowReparentRef next_cap{};
    WindowReparentRef before_kids[3]{};
    WindowReparentRef after_kids[3]{};
    /// Index into window_reparent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_reparent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowReparentCase window_reparent_cases[] = {
    {"adopt",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     -1,
     {-1, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     39,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{-1, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     0,
     9,
     0,
     2},
    {"same desktop",
     {window_reparent_window, 0},
     {-1, 0},
     5,
     {-1, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     3,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{-1, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     9,
     0,
     2,
     2},
    {"move",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     8,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     9,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     9,
     6,
     4,
     0},
    {"detach",
     {window_reparent_window, 0},
     {-1, 0},
     -1,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     4,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     15,
     4,
     4,
     1},
    {"zero font",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     -1,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     0,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     19,
     10,
     5,
     1},
    {"missing font",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     -1,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     -2,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     29,
     6,
     6,
     0},
    {"own negative font",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     -2,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     9,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     35,
     6,
     6,
     0},
    {"child already present",
     {window_reparent_window, 0},
     {window_reparent_next, 0},
     8,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     9,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_window, 0}, {-1, 0}, {-1, 0}},
     41,
     3,
     6,
     0},
    {"same parent",
     {window_reparent_window, 0},
     {window_reparent_old, 0},
     8,
     {window_reparent_old, 0},
     11,
     {window_reparent_before, 0},
     {window_reparent_before, 8},
     {window_reparent_before, 12},
     9,
     {window_reparent_after, 0},
     {window_reparent_after, 4},
     {window_reparent_after, 12},
     {{window_reparent_window, 0}, {window_reparent_other, 0}, {-1, 0}},
     {{window_reparent_sibling, 0}, {-1, 0}, {-1, 0}},
     44,
     2,
     6,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowReparentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowReparentChange window_reparent_changes[] = {
    {window_reparent_window, 32, 0x27}, {window_reparent_window, 33, 0x00},
    {window_reparent_window, 34, 0x00}, {window_reparent_window, 35, 0x00},
    {window_reparent_window, 41, 0x12}, {window_reparent_window, 43, 0x38},
    {window_reparent_next, 52, 0x08},   {window_reparent_after, 5, 0x10},
    {window_reparent_after, 7, 0x38},   {window_reparent_window, 41, 0x12},
    {window_reparent_old, 52, 0x04},    {window_reparent_next, 52, 0x08},
    {window_reparent_before, 1, 0x15},  {window_reparent_after, 5, 0x10},
    {window_reparent_after, 7, 0x38},   {window_reparent_window, 41, 0x00},
    {window_reparent_window, 43, 0x00}, {window_reparent_old, 52, 0x04},
    {window_reparent_before, 1, 0x15},  {window_reparent_window, 32, 0x00},
    {window_reparent_window, 33, 0x00}, {window_reparent_window, 34, 0x00},
    {window_reparent_window, 35, 0x00}, {window_reparent_window, 41, 0x12},
    {window_reparent_old, 52, 0x04},    {window_reparent_next, 52, 0x08},
    {window_reparent_before, 1, 0x15},  {window_reparent_after, 5, 0x10},
    {window_reparent_after, 7, 0x38},   {window_reparent_window, 41, 0x12},
    {window_reparent_old, 52, 0x04},    {window_reparent_next, 52, 0x08},
    {window_reparent_before, 1, 0x15},  {window_reparent_after, 5, 0x10},
    {window_reparent_after, 7, 0x38},   {window_reparent_window, 41, 0x12},
    {window_reparent_old, 52, 0x04},    {window_reparent_next, 52, 0x08},
    {window_reparent_before, 1, 0x15},  {window_reparent_after, 5, 0x10},
    {window_reparent_after, 7, 0x38},   {window_reparent_window, 41, 0x12},
    {window_reparent_old, 52, 0x04},    {window_reparent_before, 1, 0x15},
    {window_reparent_before, 1, 0x15},  {window_reparent_before, 5, 0x10},
};

enum WindowReparentCalled : uint8_t {
    window_reparent_calls_detach,
    window_reparent_calls_attach,
    window_reparent_calls_add_font
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowReparentCall {
    WindowReparentCalled called{};
    uint8_t argument_count{};
    WindowReparentRef arguments[1]{};
    WindowReparentRef result{};
};

inline constexpr WindowReparentCall window_reparent_calls[] = {
    {window_reparent_calls_detach, 1, {{window_reparent_window, 0}}, {-1, 0}},
    {window_reparent_calls_add_font, 1, {{-1, 39}}, {-1, 0}},
    {window_reparent_calls_detach, 1, {{window_reparent_window, 0}}, {-1, 0}},
    {window_reparent_calls_attach, 1, {{window_reparent_window, 0}}, {-1, 0}},
    {window_reparent_calls_attach, 1, {{window_reparent_window, 0}}, {-1, 0}},
    {window_reparent_calls_add_font, 1, {{-1, 0}}, {-1, 0}},
};

// End of reference cases smksryqqkk.
// Reference cases, generated: set ymqjgktxmr, 4 cases. Do not edit by hand.
enum WindowColourBuffer : int8_t { window_colour_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowColourRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowColourCase {
    const char* name{};
    WindowColourRef self{};
    uint8_t red{};
    uint8_t green{};
    uint8_t blue{};
    uint8_t alpha{};
    int32_t window_brush{};
    /// Index into window_colour_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_colour_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowColourCase window_colour_cases[] = {
    {"replace", {window_colour_window, 0}, 16u, 108u, 238u, 129u, 15, 0, 2, 0, 2},
    {"no brush", {window_colour_window, 0}, 255u, 0u, 33u, 91u, -1, 2, 4, 2, 1},
    {"release zero", {window_colour_window, 0}, 14u, 2u, 169u, 0u, 0, 6, 2, 3, 2},
    {"negative", {window_colour_window, 0}, 0u, 1u, 8u, 255u, -2, 8, 4, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowColourChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowColourChange window_colour_changes[] = {
    {window_colour_window, 24, 0x31},
    {window_colour_window, 25, 0x05},
    {window_colour_window, 24, 0x31},
    {window_colour_window, 25, 0x05},
    {window_colour_window, 26, 0x00},
    {window_colour_window, 27, 0x00},
    {window_colour_window, 24, 0x31},
    {window_colour_window, 25, 0x05},
    {window_colour_window, 24, 0x31},
    {window_colour_window, 25, 0x05},
    {window_colour_window, 26, 0x00},
    {window_colour_window, 27, 0x00},
};

enum WindowColourCalled : uint8_t { window_colour_calls_release, window_colour_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowColourCall {
    WindowColourCalled called{};
    uint8_t argument_count{};
    WindowColourRef arguments[4]{};
    WindowColourRef result{};
};

inline constexpr WindowColourCall window_colour_calls[] = {
    {window_colour_calls_release, 1, {{-1, 15}}, {-1, 0}},
    {window_colour_calls_create, 4, {{-1, 16}, {-1, 108}, {-1, 238}, {-1, 129}}, {-1, 1329}},
    {window_colour_calls_create, 4, {{-1, 255}, {-1, 0}, {-1, 33}, {-1, 91}}, {-1, 1329}},
    {window_colour_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {window_colour_calls_create, 4, {{-1, 14}, {-1, 2}, {-1, 169}, {-1, 0}}, {-1, 1329}},
    {window_colour_calls_create, 4, {{-1, 0}, {-1, 1}, {-1, 8}, {-1, 255}}, {-1, 1329}},
};

// End of reference cases ymqjgktxmr.
// Reference cases, generated: set pwpjkmvmnp, 6 cases. Do not edit by hand.
enum WindowFontHandleBuffer : int8_t { window_font_handle_window };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowFontHandleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowFontHandleCase {
    const char* name{};
    WindowFontHandleRef self{};
    int32_t font{};
    int32_t window_font{};
    /// Index into window_font_handle_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_font_handle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowFontHandleCase window_font_handle_cases[] = {
    {"replace", {window_font_handle_window, 0}, 63, 51, 0, 1, 0, 2},
    {"no font", {window_font_handle_window, 0}, 13, -1, 1, 4, 2, 1},
    {"zero", {window_font_handle_window, 0}, -2, 0, 5, 4, 3, 1},
    {"other negative", {window_font_handle_window, 0}, 0, -2, 9, 4, 4, 1},
    {"same", {window_font_handle_window, 0}, 90, 90, 13, 0, 5, 2},
    {"clear", {window_font_handle_window, 0}, -1, -2, 13, 1, 7, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowFontHandleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowFontHandleChange window_font_handle_changes[] = {
    {window_font_handle_window, 32, 0x3f},
    {window_font_handle_window, 32, 0x0d},
    {window_font_handle_window, 33, 0x00},
    {window_font_handle_window, 34, 0x00},
    {window_font_handle_window, 35, 0x00},
    {window_font_handle_window, 32, 0xff},
    {window_font_handle_window, 33, 0xff},
    {window_font_handle_window, 34, 0xff},
    {window_font_handle_window, 35, 0xff},
    {window_font_handle_window, 32, 0x00},
    {window_font_handle_window, 33, 0x00},
    {window_font_handle_window, 34, 0x00},
    {window_font_handle_window, 35, 0x00},
    {window_font_handle_window, 32, 0xff},
};

enum WindowFontHandleCalled : uint8_t {
    window_font_handle_calls_release,
    window_font_handle_calls_add
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowFontHandleCall {
    WindowFontHandleCalled called{};
    uint8_t argument_count{};
    WindowFontHandleRef arguments[1]{};
    WindowFontHandleRef result{};
};

inline constexpr WindowFontHandleCall window_font_handle_calls[] = {
    {window_font_handle_calls_release, 1, {{-1, 51}}, {-1, 0}},
    {window_font_handle_calls_add, 1, {{-1, 63}}, {-1, 0}},
    {window_font_handle_calls_add, 1, {{-1, 13}}, {-1, 0}},
    {window_font_handle_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {window_font_handle_calls_add, 1, {{-1, 0}}, {-1, 0}},
    {window_font_handle_calls_release, 1, {{-1, 90}}, {-1, 0}},
    {window_font_handle_calls_add, 1, {{-1, 90}}, {-1, 0}},
};

// End of reference cases pwpjkmvmnp.
// Reference cases, generated: set kxmmvypmmw, 7 cases. Do not edit by hand.
enum WindowCaptionBuffer : int8_t {
    window_caption_window,
    window_caption_slots,
    window_caption_caption
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WindowCaptionRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WindowCaptionCase {
    const char* name{};
    WindowCaptionRef self{};
    int32_t state{};
    WindowCaptionRef text{};
    int32_t style{};
    int32_t window_count{};
    WindowCaptionRef window_begin{};
    int32_t slots_texts[4]{};
    uint8_t caption_chars[6]{};
    /// Index into window_caption_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into window_caption_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WindowCaptionCase window_caption_cases[] = {
    {"below",
     {window_caption_window, 0},
     -1,
     {window_caption_caption, 0},
     5,
     2,
     {window_caption_slots, 4},
     {71, 4, 2, 19},
     {107u, 101u, 101u, 112u, 0u, 0u},
     0,
     0,
     0,
     0},
    {"at count",
     {window_caption_window, 0},
     2,
     {window_caption_caption, 0},
     8,
     2,
     {window_caption_slots, 4},
     {71, 4, 2, 19},
     {107u, 101u, 101u, 112u, 0u, 0u},
     0,
     0,
     0,
     0},
    {"replace",
     {window_caption_window, 0},
     0,
     {window_caption_caption, 0},
     3,
     2,
     {window_caption_slots, 4},
     {71, 4, 2, 19},
     {112u, 108u, 97u, 121u, 0u, 0u},
     0,
     2,
     0,
     2},
    {"clear",
     {window_caption_window, 0},
     0,
     {window_caption_caption, 0},
     7,
     2,
     {window_caption_slots, 4},
     {71, 0, 2, 19},
     {0u, 0u, 0u, 0u, 0u, 0u},
     2,
     4,
     2,
     1},
    {"null",
     {window_caption_window, 0},
     1,
     {-1, 0},
     8,
     2,
     {window_caption_slots, 4},
     {71, 4, 2, 19},
     {0u, 0u, 0u, 0u, 0u, 0u},
     6,
     4,
     3,
     1},
    {"last",
     {window_caption_window, 0},
     1,
     {window_caption_caption, 0},
     -7,
     2,
     {window_caption_slots, 4},
     {71, 4, -1, 19},
     {101u, 110u, 100u, 0u, 0u, 0u},
     10,
     4,
     4,
     1},
    {"negative",
     {window_caption_window, 0},
     1,
     {window_caption_caption, 0},
     5,
     2,
     {window_caption_slots, 4},
     {71, 4, -2, 19},
     {0u, 0u, 0u, 0u, 0u, 0u},
     14,
     1,
     5,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WindowCaptionChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WindowCaptionChange window_caption_changes[] = {
    {window_caption_slots, 4, 0xdb},
    {window_caption_slots, 5, 0x02},
    {window_caption_slots, 4, 0xff},
    {window_caption_slots, 5, 0xff},
    {window_caption_slots, 6, 0xff},
    {window_caption_slots, 7, 0xff},
    {window_caption_slots, 8, 0xff},
    {window_caption_slots, 9, 0xff},
    {window_caption_slots, 10, 0xff},
    {window_caption_slots, 11, 0xff},
    {window_caption_slots, 8, 0xdb},
    {window_caption_slots, 9, 0x02},
    {window_caption_slots, 10, 0x00},
    {window_caption_slots, 11, 0x00},
    {window_caption_slots, 8, 0xff},
};

enum WindowCaptionCalled : uint8_t { window_caption_calls_release, window_caption_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WindowCaptionCall {
    WindowCaptionCalled called{};
    uint8_t argument_count{};
    WindowCaptionRef arguments[2]{};
    WindowCaptionRef result{};
};

inline constexpr WindowCaptionCall window_caption_calls[] = {
    {window_caption_calls_release, 1, {{-1, 4}}, {-1, 0}},
    {window_caption_calls_create, 2, {{window_caption_caption, 0}, {-1, 3}}, {-1, 731}},
    {window_caption_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {window_caption_calls_release, 1, {{-1, 2}}, {-1, 0}},
    {window_caption_calls_create, 2, {{window_caption_caption, 0}, {-1, 4294967289}}, {-1, 731}},
};
// End of reference cases kxmmvypmmw.

/// Byte positions in the case store, spaced a page of 256 bytes apart so a
/// reference copied into a child list has the same bytes as in the case.
constexpr oa_ref32 resource_base = 0x38001000u;
constexpr oa_ref32 resource_stride = 256u;

oa_ref32 resource_value(auto ref) {
    const auto offset = static_cast<oa_ref32>(ref.offset);
    return ref.buffer < 0
               ? offset
               : resource_base + resource_stride * static_cast<oa_ref32>(ref.buffer) + offset;
}

/// Holds the case's input records and saves a copy for the byte comparisons.
struct CaseStore {
    struct Block {
        uint8_t* bytes{};
        size_t size{};
        uint8_t expected[sizeof(KingdomsWindow)]{};
    };

    Block blocks[9]{};
    DesktopRecords records{};

    static CaseStore& get(void* context) { return *static_cast<CaseStore*>(context); }

    CaseStore() {
        records.store.context = this;
        records.store.bytes = [](void* context, oa_ref32 ref) { return get(context).resolve(ref); };
        records.store.reference_of = [](void* context, const void* record) -> oa_ref32 {
            auto& scene = get(context);
            oa_ref32 ref = resource_base;
            for (const auto& block : scene.blocks) {
                if (block.bytes == record) {
                    return ref;
                }
                ref += resource_stride;
            }
            OA_CHECK(false);
            return 0;
        };
        records.hooks.context = this;
    }

    template <class T>
    void bind(size_t index, T& value) {
        auto& block = blocks[index];
        static_assert(sizeof(T) <= sizeof(block.expected));
        block.bytes = reinterpret_cast<uint8_t*>(&value);
        block.size = sizeof(T);
        std::memcpy(block.expected, block.bytes, block.size);
    }

    uint8_t* resolve(oa_ref32 ref) {
        if (ref == 0) {
            return nullptr;
        }
        const auto index = (ref - resource_base) / resource_stride;
        const auto offset = ref % resource_stride;
        if (index >= std::size(blocks) || offset >= blocks[index].size) {
            OA_CHECK(false);
            return nullptr;
        }
        return blocks[index].bytes + offset;
    }

    const char* text(auto ref) {
        return reinterpret_cast<const char*>(resolve(resource_value(ref)));
    }

    oa_ref32 reference(const void* object) {
        return records.store.reference_of(records.store.context, object);
    }
};

template <class Call>
struct ResourceCase : CaseStore {
    const Call* calls{};
    uint32_t cursor;
    uint32_t end;

    static ResourceCase& get(void* context) { return *static_cast<ResourceCase*>(context); }

    ResourceCase(const auto& row, const Call* sequence)
        : calls(sequence), cursor(row.first_call), end(cursor + row.call_count) {
        records.hooks.context = this;
    }

    int32_t call(int kind, std::initializer_list<uint32_t> args) {
        if (cursor >= end) {
            OA_CHECK(cursor < end);
            return -1;
        }
        const auto& event = calls[cursor++];
        OA_CHECK(event.called == kind);
        OA_CHECK(event.argument_count == args.size());
        size_t i = 0;
        for (const auto argument : args) {
            if (i < event.argument_count) {
                OA_CHECK(resource_value(event.arguments[i]) == argument);
            }
            ++i;
        }
        return static_cast<int32_t>(event.result.offset);
    }

    void check(const auto& row, const auto& changes) {
        OA_CHECK(cursor == end);
        for (uint32_t i = 0; i < row.change_count; ++i) {
            const auto& change = changes[row.first_change + i];
            auto& block = blocks[static_cast<size_t>(change.buffer)];
            OA_CHECK(change.offset < block.size);
            if (change.offset < block.size) {
                block.expected[change.offset] = change.value;
            }
        }
        for (const auto& block : blocks) {
            if (block.bytes != nullptr) {
                OA_CHECK(std::memcmp(block.bytes, block.expected, block.size) == 0);
            }
        }
    }
};

void check_resource_cases() {
    for (const auto& row : window_reparent_cases) {
        using Scene = ResourceCase<WindowReparentCall>;
        Scene scene(row, window_reparent_calls);
        KingdomsWindow child{}, old{}, next{}, other{}, sibling{};
        child.parent = resource_value(row.window_parent);
        child.font_id = row.window_font;
        old.font_id = row.old_font;
        old.children_begin = resource_value(row.old_begin);
        old.children_end = resource_value(row.old_end);
        old.children_cap = resource_value(row.old_cap);
        next.font_id = row.next_font;
        next.children_begin = resource_value(row.next_begin);
        next.children_end = resource_value(row.next_end);
        next.children_cap = resource_value(row.next_cap);
        oa_ref32 before[4]{}, after[4]{};
        for (size_t i = 0; i < std::size(row.before_kids); ++i) {
            before[i] = resource_value(row.before_kids[i]);
            after[i] = resource_value(row.after_kids[i]);
        }
        scene.bind(window_reparent_window, child);
        scene.bind(window_reparent_old, old);
        scene.bind(window_reparent_next, next);
        scene.bind(window_reparent_before, before);
        scene.bind(window_reparent_after, after);
        scene.bind(window_reparent_other, other);
        scene.bind(window_reparent_sibling, sibling);
        auto& hooks = scene.records.hooks;
        hooks.desktop_remove = [](void* context, oa_ref32 ref) {
            Scene::get(context).call(window_reparent_calls_detach, {ref});
        };
        hooks.desktop_add = [](void* context, oa_ref32 ref) {
            Scene::get(context).call(window_reparent_calls_attach, {ref});
        };
        hooks.add_font = [](void* context, int32_t font) {
            Scene::get(context).call(window_reparent_calls_add_font, {static_cast<uint32_t>(font)});
        };
        auto* parent = reinterpret_cast<KingdomsWindow*>(scene.resolve(resource_value(row.parent)));
        util_set_active_child(scene.records, child, parent);
        scene.check(row, window_reparent_changes);
    }
    for (const auto& row : window_colour_cases) {
        using Scene = ResourceCase<WindowColourCall>;
        Scene scene(row, window_colour_calls);
        KingdomsWindow window{};
        window.brush_id = row.window_brush;
        scene.bind(window_colour_window, window);
        auto& hooks = scene.records.hooks;
        hooks.release_color = [](void* context, int32_t brush) {
            Scene::get(context).call(window_colour_calls_release, {static_cast<uint32_t>(brush)});
        };
        hooks.create_color = [](void* context, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
            return Scene::get(context).call(window_colour_calls_create, {r, g, b, a});
        };
        gui_set_brush(scene.records, window, row.red, row.green, row.blue, row.alpha);
        scene.check(row, window_colour_changes);
    }
    for (const auto& row : window_font_handle_cases) {
        using Scene = ResourceCase<WindowFontHandleCall>;
        Scene scene(row, window_font_handle_calls);
        KingdomsWindow window{};
        window.font_id = row.window_font;
        scene.bind(window_font_handle_window, window);
        auto& hooks = scene.records.hooks;
        hooks.release_font = [](void* context, int32_t font) {
            Scene::get(context).call(
                window_font_handle_calls_release, {static_cast<uint32_t>(font)}
            );
        };
        hooks.add_font = [](void* context, int32_t font) {
            Scene::get(context).call(window_font_handle_calls_add, {static_cast<uint32_t>(font)});
        };
        util_set_handle_ref(scene.records, window, row.font);
        scene.check(row, window_font_handle_changes);
    }
    for (const auto& row : window_caption_cases) {
        using Scene = ResourceCase<WindowCaptionCall>;
        Scene scene(row, window_caption_calls);
        KingdomsWindow window{};
        window.state_count = row.window_count;
        window.text_begin = resource_value(row.window_begin);
        int32_t slots[4]{};
        char caption[6]{};
        std::memcpy(slots, row.slots_texts, sizeof slots);
        std::memcpy(caption, row.caption_chars, sizeof caption);
        scene.bind(window_caption_window, window);
        scene.bind(window_caption_slots, slots);
        scene.bind(window_caption_caption, caption);
        auto& hooks = scene.records.hooks;
        hooks.release_text = [](void* context, int32_t text) {
            Scene::get(context).call(window_caption_calls_release, {static_cast<uint32_t>(text)});
        };
        hooks.create_text = [](void* context, const char* text, int32_t style) {
            auto& replay = Scene::get(context);
            const auto& store = replay.records.store;
            const auto ref = store.reference_of(store.context, text);
            return replay.call(window_caption_calls_create, {ref, static_cast<uint32_t>(style)});
        };
        const auto* text = reinterpret_cast<const char*>(scene.resolve(resource_value(row.text)));
        gui_set_state_text(scene.records, window, row.state, text, row.style);
        scene.check(row, window_caption_changes);
    }
}

void check_sum() {
    for (const auto& row : sum_flagged_links_cases) {
        KingdomsUnit unit{};
        unit.node_list = resource_value(row.unit_plain);
        unit.flagged_node_list = resource_value(row.unit_flagged);
        UnitLinkReader links{};
        auto input = row;
        links.context = &input;
        links.read = [](void* context,
                        oa_ref32 piece,
                        uint32_t& marks,
                        uint32_t& parameter,
                        int32_t& amount) {
            const auto& c = *static_cast<SumFlaggedLinksCase*>(context);
            switch (piece) {
            case resource_base + resource_stride* sum_flagged_links_a:
                marks = c.a_marks;
                parameter = c.a_parameter;
                amount = c.a_amount;
                return resource_value(c.a_next);
            case resource_base + resource_stride* sum_flagged_links_b:
                marks = c.b_marks;
                parameter = c.b_parameter;
                amount = c.b_amount;
                return resource_value(c.b_next);
            default:
                OA_CHECK(piece == resource_base + resource_stride * sum_flagged_links_c);
                marks = c.c_marks;
                parameter = c.c_parameter;
                amount = c.c_amount;
                return resource_value(c.c_next);
            }
        };
        OA_CHECK(gui_sum_flagged_links(unit, links, row.id) == row.result);
    }
}

void check_find() {
    for (auto row : find_id_for_name_cases) {
        NameCatalog catalog{{}, resource_value(row.catalog_begin), resource_value(row.catalog_end)};
        NameId entries[] = {
            {row.pairs_id0, resource_value(row.pairs_name0)},
            {row.pairs_id1, resource_value(row.pairs_name1)},
            {row.pairs_id2, resource_value(row.pairs_name2)},
            {row.pairs_id3, resource_value(row.pairs_name3)}
        };
        CaseStore scene;
        scene.bind(find_id_for_name_catalog, catalog);
        scene.bind(find_id_for_name_pairs, entries);
        scene.bind(find_id_for_name_n0, row.n0_chars);
        scene.bind(find_id_for_name_n1, row.n1_chars);
        scene.bind(find_id_for_name_n2, row.n2_chars);
        scene.bind(find_id_for_name_n3, row.n3_chars);
        scene.bind(find_id_for_name_query, row.query_chars);
        OA_CHECK(
            gui_find_id_for_name(
                scene.text(row.query_ref), resource_value(row.catalog_global), scene.records.store
            ) == row.result
        );
    }
}

struct CursorScript : CursorCalls {
    ResourceCase<SetWidgetCursorCall>* scene{};
};

void check_handles() {
    for (auto row : clear_brush_cases) {
        using Scene = ResourceCase<ClearBrushCall>;
        Scene scene(row, clear_brush_calls);
        KingdomsWindow window{};
        window.brush_id = row.window_brush;
        scene.bind(clear_brush_window, window);
        scene.records.hooks.release_color = [](void* context, int32_t handle) {
            Scene::get(context).call(
                clear_brush_calls_release_brush, {static_cast<uint32_t>(handle)}
            );
        };
        gui_clear_brush(window, scene.records);
        scene.check(row, clear_brush_changes);
    }
    for (auto row : set_widget_cursor_cases) {
        using Scene = ResourceCase<SetWidgetCursorCall>;
        Scene scene(row, set_widget_cursor_calls);
        KingdomsWindow window{};
        window.cursor_id = row.window_cursor;
        scene.bind(set_widget_cursor_window, window);
        scene.bind(set_widget_cursor_first, row.first_chars);
        scene.bind(set_widget_cursor_second, row.second_chars);
        CursorScript cursors{};
        cursors.scene = &scene;
        cursors.load_name = [](CursorCalls* self, const char* name) {
            auto& script = *static_cast<CursorScript*>(self)->scene;
            return script.call(set_widget_cursor_calls_load_name, {script.reference(name)});
        };
        WindowHooks hooks{};
        hooks.context = &scene;
        hooks.load_cursor_pair = [](void* context, const char* first, const char* second) {
            auto& script = Scene::get(context);
            return script.call(
                set_widget_cursor_calls_load_pair,
                {script.reference(first), script.reference(second)}
            );
        };
        gui_set_widget_cursor(
            window, scene.text(row.first_ref), scene.text(row.second_ref), &cursors, hooks
        );
        scene.check(row, set_widget_cursor_changes);
    }
    for (const auto& row : set_widget_font_cases) {
        using Scene = ResourceCase<SetWidgetFontCall>;
        Scene scene(row, set_widget_font_calls);
        KingdomsWindow window{};
        window.font_id = row.window_font;
        scene.bind(set_widget_font_window, window);
        KingdomsFontHandler fonts{};
        scene.records.hooks.release_font = [](void* context, int32_t font) {
            Scene::get(context).call(
                set_widget_font_calls_release_font, {static_cast<uint32_t>(font)}
            );
        };
        DesktopServiceHooks handlers{};
        handlers.context = &scene;
        handlers.load_font =
            [](void* context, KingdomsFontHandler&, oa_ref32 file, uint32_t color) {
                return Scene::get(context).call(set_widget_font_calls_create_font, {file, color});
            };
        gui_set_widget_font(window, row.first_ref, row.second_ref, scene.records, &fonts, handlers);
        scene.check(row, set_widget_font_changes);
    }
    for (auto row : set_widget_text_cases) {
        using Scene = ResourceCase<SetWidgetTextCall>;
        Scene scene(row, set_widget_text_calls);
        KingdomsWindow window{};
        window.help_text = row.window_help;
        scene.bind(set_widget_text_window, window);
        scene.bind(set_widget_text_text, row.text_chars);
        scene.records.hooks.release_text = [](void* context, int32_t id) {
            Scene::get(context).call(
                set_widget_text_calls_release_text, {static_cast<uint32_t>(id)}
            );
        };
        scene.records.hooks.create_text = [](void* context, const char* text, int32_t style) {
            auto& script = Scene::get(context);
            return script.call(
                set_widget_text_calls_create_text,
                {script.reference(text), static_cast<uint32_t>(style)}
            );
        };
        gui_set_widget_text(window, scene.text(row.text_ref), scene.records);
        scene.check(row, set_widget_text_changes);
    }
    for (auto row : set_state_sample_cases) {
        using Scene = ResourceCase<SetStateSampleCall>;
        Scene scene(row, set_state_sample_calls);
        KingdomsWindow window{};
        window.state_count = row.window_state_count;
        window.sound_begin = resource_value(row.window_sound_begin);
        int32_t sounds[4] = {row.sounds_s0, row.sounds_s1};
        scene.bind(set_state_sample_window, window);
        scene.bind(set_state_sample_sounds, sounds);
        scene.bind(set_state_sample_sample, row.sample_chars);
        WindowHooks hooks{};
        hooks.context = &scene;
        hooks.load_sound = [](void* context, const char* text) {
            auto& script = Scene::get(context);
            return script.call(set_state_sample_calls_load_sound, {script.reference(text)});
        };
        scene.records.hooks.release_sound = [](void* context, int32_t id) {
            Scene::get(context).call(
                set_state_sample_calls_release_sound, {static_cast<uint32_t>(id)}
            );
        };
        gui_set_state_sample(window, row.index, scene.text(row.sample_ref), scene.records, hooks);
        scene.check(row, set_state_sample_changes);
    }
}

void check_named() {
    for (auto row : set_named_state_frame_cases) {
        using Scene = ResourceCase<SetNamedStateFrameCall>;
        Scene scene(row, set_named_state_frame_calls);
        KingdomsWindow window{};
        window.calls = resource_value(row.window_calls);
        window.state_count = row.window_count;
        window.frame_begin = resource_value(row.window_begin);
        scene.bind(set_named_state_frame_window, window);
        scene.bind(set_named_state_frame_slots, row.slots_ids);
        scene.bind(set_named_state_frame_label, row.label_chars);
        scene.bind(set_named_state_frame_text, row.text_chars);
        WindowHooks hooks{};
        hooks.context = &scene;
        hooks.state_index = [](void* context, KingdomsWindow& self, const char* label) {
            auto& script = Scene::get(context);
            return script.call(
                set_named_state_frame_calls_state_index,
                {script.reference(&self), script.reference(label)}
            );
        };
        hooks.frames = [](void* context, oa_ref32 ref) {
            return reinterpret_cast<int32_t*>(Scene::get(context).resolve(ref));
        };
        hooks.release_frame = [](void* context, int32_t id) {
            Scene::get(context).call(
                set_named_state_frame_calls_release, {static_cast<uint32_t>(id)}
            );
        };
        hooks.load_frame = [](void* context, const char* text, int32_t option) {
            auto& script = Scene::get(context);
            return script.call(
                set_named_state_frame_calls_create,
                {script.reference(text), static_cast<uint32_t>(option)}
            );
        };
        gui_set_named_state_frame(
            window,
            scene.text(row.name_ref),
            scene.text(row.text_ref),
            static_cast<int32_t>(row.extra),
            hooks
        );
        scene.check(row, set_named_state_frame_changes);
    }
    for (auto row : set_named_state_text_cases) {
        using Scene = ResourceCase<SetNamedStateTextCall>;
        Scene scene(row, set_named_state_text_calls);
        KingdomsWindow window{};
        window.calls = resource_value(row.window_calls);
        window.state_count = row.window_count;
        window.text_begin = resource_value(row.window_begin);
        scene.bind(set_named_state_text_window, window);
        scene.bind(set_named_state_text_slots, row.slots_ids);
        scene.bind(set_named_state_text_label, row.label_chars);
        scene.bind(set_named_state_text_text, row.text_chars);
        WindowHooks hooks{};
        hooks.context = &scene;
        hooks.state_index = [](void* context, KingdomsWindow& self, const char* label) {
            auto& script = Scene::get(context);
            return script.call(
                set_named_state_text_calls_state_index,
                {script.reference(&self), script.reference(label)}
            );
        };

        scene.records.hooks.release_text = [](void* context, int32_t id) {
            Scene::get(context).call(
                set_named_state_text_calls_release, {static_cast<uint32_t>(id)}
            );
        };
        scene.records.hooks.create_text = [](void* context, const char* text, int32_t option) {
            auto& script = Scene::get(context);
            return script.call(
                set_named_state_text_calls_create,
                {script.reference(text), static_cast<uint32_t>(option)}
            );
        };
        gui_set_named_state_text(
            window,
            scene.text(row.name_ref),
            scene.text(row.text_ref),
            static_cast<int32_t>(row.extra),
            hooks,
            scene.records
        );
        scene.check(row, set_named_state_text_changes);
    }
}

/// The standard stream supplies numeric fields and counted bytes. Script only
/// the resource readers, the builder, name ownership and desktop calls.
struct Layout : ResourceCase<LoadFromStreamCall>, BrushCalls, CursorCalls, FontCalls {
    using ResourceCase<LoadFromStreamCall>::ResourceCase;
    KingdomsWindow window{}, child{};
    KingdomsUiBlock desktop{};
    std::istringstream input;
    oa_ref32 stream{};
    int next_block = load_from_stream_frames;
    char* name{};
    uint32_t state_bytes{};

    ~Layout() { std::free(name); }

    static Layout& layout(void* p) { return *static_cast<Layout*>(p); }

    void skip_stream_calls() {
        while (cursor < end) {
            switch (calls[cursor].called) {
            case load_from_stream_calls_read_int:
            case load_from_stream_calls_read_byte:
            case load_from_stream_calls_skip_space:
            case load_from_stream_calls_read_chars:
            case load_from_stream_calls_set_count:
                ++cursor;
                break;
            default:
                return;
            }
        }
    }

    int32_t read(LoadFromStreamCalled kind, const void* source) {
        OA_CHECK(source == &input);
        skip_stream_calls();
        return call(kind, {stream});
    }

    WindowLoadSource source(const LoadFromStreamCase& row) {
        stream = resource_value(row.stream_ref);
        std::ostringstream bytes;
        size_t number = 0, flag = 0;
        for (auto i = cursor; i < end; ++i) {
            const auto& event = calls[i];
            switch (event.called) {
            case load_from_stream_calls_set_count:
                OA_CHECK(resource_value(event.arguments[0]) == resource_value(row.window_ref));
                state_bytes = static_cast<uint32_t>(event.arguments[1].offset) * 4;
                break;
            case load_from_stream_calls_read_int:
                bytes << ' ' << row.stream_numbers[number++];
                break;
            case load_from_stream_calls_read_byte:
                bytes << ' ' << static_cast<int>(row.stream_flags[flag++]);
                break;
            case load_from_stream_calls_skip_space:
                bytes << static_cast<char>(event.arguments[2].offset);
                break;
            case load_from_stream_calls_read_chars:
                bytes.write(
                    reinterpret_cast<const char*>(row.stream_letters), event.arguments[2].offset
                );
                break;
            default:
                break;
            }
        }
        OA_CHECK(number == std::size(row.stream_numbers));
        OA_CHECK(flag == std::size(row.stream_flags));
        input.str(bytes.str());
        records.store.context = this;
        records.store.bytes = [](void* p, oa_ref32 ref) { return layout(p).resolve(ref); };
        records.store.reference_of = [](void* p, const void* object) {
            const auto& blocks = layout(p).blocks;
            for (size_t i = 0; i < std::size(blocks); ++i) {
                if (blocks[i].bytes == object)
                    return resource_base + static_cast<oa_ref32>(i) * resource_stride;
            }
            OA_CHECK(false);
            return oa_ref32{};
        };
        records.store.adopt_name = [](void* p, char* text, oa_ref32 previous) {
            auto& s = layout(p);
            s.skip_stream_calls();
            OA_CHECK(previous == 0);
            s.name = text;
            OA_CHECK(s.cursor < s.end);
            const auto& event = s.calls[s.cursor++];
            OA_CHECK(event.called == load_from_stream_calls_allocate);
            auto& block = s.blocks[load_from_stream_namebuf];
            block.size = static_cast<size_t>(event.arguments[0].offset);
            block.bytes = reinterpret_cast<uint8_t*>(text);
            std::memset(block.expected, 0xee, block.size);
            return resource_value(event.result);
        };
        records.store.allocate = [](void* p, uint32_t bytes) {
            auto& s = layout(p);
            OA_CHECK(s.next_block <= load_from_stream_sounds);
            // The state rows are rebuilt with no old states to release.
            OA_CHECK(s.window.state_count == 0);
            if (s.state_bytes == 0) {
                // Independent rows grow after the empty state list is installed.
                s.skip_stream_calls();
                if (s.cursor == s.end) {
                    OA_CHECK(s.cursor < s.end);
                    return oa_ref32{};
                }
                const auto block = s.calls[s.cursor].result;
                s.call(load_from_stream_calls_grow, {bytes});
                // Each new row replaces a null block, so there is nothing to free.
                s.call(load_from_stream_calls_drop, {0});
                ++s.next_block;
                return resource_value(block);
            }
            OA_CHECK(bytes == s.state_bytes);
            return resource_base + resource_stride * static_cast<oa_ref32>(s.next_block++);
        };
        records.hooks.context = this;
        records.hooks.desktop_remove = [](void* p, oa_ref32 ref) {
            layout(p).call(load_from_stream_calls_detach, {ref});
        };
        records.hooks.dispatch = [](void* p, oa_ref32 ref, const WindowMessage* message) {
            auto& s = layout(p);
            OA_CHECK(message->code == 4);
            s.skip_stream_calls();
            s.call(load_from_stream_calls_focus, {ref});
            return true;
        };
        BrushCalls::load_stream = [](BrushCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_brush, in);
        };
        CursorCalls::load_stream = [](CursorCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_cursor, in);
        };
        FontCalls::load_stream = [](FontCalls* self, const void* in) {
            return static_cast<Layout*>(self)->read(load_from_stream_calls_read_font, in);
        };
        WindowLoadSource result{};
        result.context = this;
        result.brushes = this;
        result.cursors = this;
        result.fonts = this;
        result.stream_ref = stream;
        result.resources.context = this;
        result.resources.read_frame = [](void* p, KingdomsImageHandler&, std::istream& in) {
            return layout(p).read(load_from_stream_calls_read_frame, &in);
        };
        result.resources.read_text = [](void* p, KingdomsTextHandler&, std::istream& in) {
            return layout(p).read(load_from_stream_calls_read_text, &in);
        };
        result.desktop.context = this;
        result.desktop.read_sound = [](void* p, KingdomsSoundHandler&, oa_ref32 ref) {
            auto& s = layout(p);
            s.skip_stream_calls();
            return s.call(load_from_stream_calls_read_sound, {ref});
        };
        result.read_child = [](void* p, std::istream& in) {
            auto& s = layout(p);
            s.skip_stream_calls();
            OA_CHECK(&in == &s.input);
            s.call(load_from_stream_calls_read_child, {s.stream, 0});
            return &s.child;
        };
        return result;
    }
};

void check_load() {
    for (const auto& row : load_from_stream_cases) {
        Layout scene(row, load_from_stream_calls);
        auto& window = scene.window;
        window.left = row.window_left;
        window.top = row.window_top;
        window.width = row.window_width;
        window.height = row.window_height;
        window.enabled = row.window_enabled;
        window.hittable = row.window_hittable;
        window.active = row.window_active;
        window.close = row.window_close;
        window.brush_id = row.window_brush;
        window.cursor_id = row.window_cursor;
        window.font_id = row.window_font;
        window.name = resource_value(row.window_name);
        window.parent = resource_value(row.window_parent);
        window.children_begin = resource_value(row.window_kids);
        window.children_end = resource_value(row.window_kids_end);
        window.children_cap = resource_value(row.window_kids_cap);
        window.state_index = row.window_state_index;
        window.state_count = row.window_state_count;
        window.frame_begin = resource_value(row.window_frame_begin);
        window.frame_end = resource_value(row.window_frame_end);
        window.frame_cap = resource_value(row.window_frame_cap);
        window.text_begin = resource_value(row.window_text_begin);
        window.text_end = resource_value(row.window_text_end);
        window.text_cap = resource_value(row.window_text_cap);
        window.sound_begin = resource_value(row.window_sound_begin);
        window.sound_end = resource_value(row.window_sound_end);
        window.sound_cap = resource_value(row.window_sound_cap);
        window.help_text = row.window_help;
        uint8_t rows[3][12];
        std::memset(rows, 0xa5, sizeof rows);
        oa_ref32 children[3]{};
        scene.bind(load_from_stream_window, window);
        scene.bind(load_from_stream_child, scene.child);
        scene.bind(load_from_stream_children, children);
        scene.bind(load_from_stream_frames, rows[0]);
        scene.bind(load_from_stream_texts, rows[1]);
        scene.bind(load_from_stream_sounds, rows[2]);
        scene.bind(8, scene.desktop);
        scene.records.desktop = scene.reference(&scene.desktop);
        auto source = scene.source(row);
        KingdomsImageHandler pictures{};
        KingdomsTextHandler texts{};
        KingdomsSoundHandler sounds{};
        source.pictures = &pictures;
        source.texts = &texts;
        source.sounds = &sounds;
        auto& result = window_load_from_stream(window, scene.input, source, scene.records);
        OA_CHECK(scene.reference(&result) == resource_value(row.result));
        OA_CHECK(!scene.input.fail());
        OA_CHECK(scene.input.peek() == std::char_traits<char>::eof());
        scene.skip_stream_calls();
        // The recorded focus call stops at the desktop boundary. The shared
        // desktop also stores the new focus and dispatches focus gained.
        KingdomsUiBlock expected_desktop{};
        for (auto i = row.first_call; i < row.first_call + row.call_count; ++i) {
            const auto& call = load_from_stream_calls[i];
            if (call.called == load_from_stream_calls_focus) {
                expected_desktop.leading[4] =
                    static_cast<int32_t>(resource_value(call.arguments[0]));
            }
        }
        std::memcpy(scene.blocks[8].expected, &expected_desktop, sizeof expected_desktop);
        scene.check(row, load_from_stream_changes);
    }
}

template <typename Fn>
void expect_abort(const char* expected, Fn fn) {
#ifndef _WIN32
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
        fn();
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
#else
    (void)expected;
    (void)fn;
#endif
}

void check_load_edges() {
    expect_abort("not implemented: negative window name length\n", [] {
        KingdomsWindow blank{};
        std::istringstream bad("1 0 0 0 0 0 0 0 0 -1");
        (void)window_load_from_stream(blank, bad, {}, {});
    });
    expect_abort("not implemented: child window\n", [] {
        KingdomsWindow blank{};
        std::istringstream bad("1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 1");
        WindowLoadSource source{};
        source.read_child = [](void*, std::istream&) -> KingdomsWindow* { return nullptr; };
        (void)window_load_from_stream(blank, bad, source, {});
    });
    expect_abort("not implemented: state index\n", [] {
        KingdomsWindow blank{};
        gui_set_named_state_frame(blank, "Pressed", "image", 0, {});
    });
}

} // namespace

int main() {
    check_sum();
    check_find();
    check_handles();
    check_named();
    check_resource_cases();
    check_default_cases();
    check_routing_cases();
    check_load();
    check_load_edges();
    return oa::test::check_exit_status();
}
