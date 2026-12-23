// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Progress bars, group boxes, and the desktop list, with the cases recorded
// from the original program.

#include "oa/kingdoms/ui/gui/progress_group.hpp"

#include "oa/kingdoms/ui/gui/toolkit_access.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>
#include <string_view>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

// Reference cases, generated: set vkwjywrhnw, 16 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PropertyNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PropertyNameCase {
    const char* name{};
    int32_t index{};
    PropertyNameRef result{};
};

inline constexpr PropertyNameCase property_name_cases[] = {
    {"x", 0, {-3, 0}},
    {"y", 1, {-3, 0}},
    {"width", 2, {-3, 0}},
    {"height", 3, {-3, 0}},
    {"visible", 4, {-3, 0}},
    {"accepts focus", 5, {-3, 0}},
    {"name", 6, {-3, 0}},
    {"parent", 7, {-3, 0}},
    {"cursor", 8, {-3, 0}},
    {"image", 9, {-3, 0}},
    {"string", 10, {-3, 0}},
    {"sound", 11, {-3, 0}},
    {"value", 12, {-3, 0}},
    {"step", 13, {-3, 0}},
    {"range", 14, {-3, 0}},
    {"accepts children", 15, {-3, 0}},
};
// End of reference cases vkwjywrhnw.

// Reference cases, generated: set tkmwymhvtm, 1 case. Do not edit by hand.
enum ProgressConstructBuffer : int8_t { progress_construct_progress };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressConstructCase {
    const char* name{};
    ProgressConstructRef self{};
    ProgressConstructRef result{};
    /// Index into progress_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProgressConstructCase progress_construct_cases[] = {
    {"fresh progress",
     {progress_construct_progress, 0},
     {progress_construct_progress, 0},
     0,
     18,
     0,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProgressConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProgressConstructChange progress_construct_changes[] = {
    {progress_construct_progress, 0, 0x10},
    {progress_construct_progress, 1, 0x08},
    {progress_construct_progress, 2, 0xa1},
    {progress_construct_progress, 3, 0x00},
    {progress_construct_progress, 21, 0x00},
    {progress_construct_progress, 121, 0x00},
    {progress_construct_progress, 122, 0x00},
    {progress_construct_progress, 123, 0x00},
    {progress_construct_progress, 124, 0x00},
    {progress_construct_progress, 125, 0x01},
    {progress_construct_progress, 126, 0x00},
    {progress_construct_progress, 127, 0x00},
    {progress_construct_progress, 128, 0x00},
    {progress_construct_progress, 129, 0x64},
    {progress_construct_progress, 130, 0x00},
    {progress_construct_progress, 131, 0x00},
    {progress_construct_progress, 132, 0x00},
    {progress_construct_progress, 133, 0x00},
};

enum ProgressConstructCalled : uint8_t {
    progress_construct_calls_gadget_construct,
    progress_construct_calls_set_state_count,
    progress_construct_calls_set_state
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProgressConstructCall {
    ProgressConstructCalled called{};
    uint8_t argument_count{};
    ProgressConstructRef arguments[2]{};
    ProgressConstructRef result{};
};

inline constexpr ProgressConstructCall progress_construct_calls[] = {
    {progress_construct_calls_gadget_construct,
     1,
     {{progress_construct_progress, 0}},
     {progress_construct_progress, 0}},
    {progress_construct_calls_set_state_count,
     2,
     {{progress_construct_progress, 0}, {-1, 4}},
     {-1, 0}},
    {progress_construct_calls_set_state, 2, {{progress_construct_progress, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases tkmwymhvtm.

// Reference cases, generated: set hythnzpgxm, 5 cases. Do not edit by hand.
enum ProgressInputBuffer : int8_t { progress_input_progress, progress_input_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressInputRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressInputCase {
    const char* name{};
    ProgressInputRef self{};
    ProgressInputRef file{};
    int32_t stream_number{};
    int32_t stream_direction{};
    ProgressInputRef result{};
    /// Index into progress_input_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_input_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProgressInputCase progress_input_cases[] = {
    {"version 1, direction 0",
     {progress_input_progress, 0},
     {progress_input_stream, 0},
     1,
     0,
     {progress_input_progress, 0},
     0,
     13,
     0,
     5},
    {"version -1, direction 0",
     {progress_input_progress, 0},
     {progress_input_stream, 0},
     -1,
     0,
     {progress_input_progress, 0},
     13,
     13,
     5,
     5},
    {"version 2, direction 1",
     {progress_input_progress, 0},
     {progress_input_stream, 0},
     2,
     1,
     {progress_input_progress, 0},
     26,
     13,
     10,
     6},
    {"version 3, direction 0",
     {progress_input_progress, 0},
     {progress_input_stream, 0},
     3,
     0,
     {progress_input_progress, 0},
     39,
     13,
     16,
     6},
    {"version 2, direction 2",
     {progress_input_progress, 0},
     {progress_input_stream, 0},
     2,
     2,
     {progress_input_progress, 0},
     52,
     12,
     22,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProgressInputChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProgressInputChange progress_input_changes[] = {
    {progress_input_progress, 121, 0x01}, {progress_input_progress, 122, 0x00},
    {progress_input_progress, 123, 0x00}, {progress_input_progress, 124, 0x00},
    {progress_input_progress, 125, 0x01}, {progress_input_progress, 126, 0x00},
    {progress_input_progress, 127, 0x00}, {progress_input_progress, 128, 0x00},
    {progress_input_progress, 129, 0x01}, {progress_input_progress, 130, 0x00},
    {progress_input_progress, 131, 0x00}, {progress_input_progress, 132, 0x00},
    {progress_input_progress, 133, 0x00}, {progress_input_progress, 121, 0xff},
    {progress_input_progress, 122, 0xff}, {progress_input_progress, 123, 0xff},
    {progress_input_progress, 124, 0xff}, {progress_input_progress, 125, 0xff},
    {progress_input_progress, 126, 0xff}, {progress_input_progress, 127, 0xff},
    {progress_input_progress, 128, 0xff}, {progress_input_progress, 129, 0xff},
    {progress_input_progress, 130, 0xff}, {progress_input_progress, 131, 0xff},
    {progress_input_progress, 132, 0xff}, {progress_input_progress, 133, 0x00},
    {progress_input_progress, 121, 0x02}, {progress_input_progress, 122, 0x00},
    {progress_input_progress, 123, 0x00}, {progress_input_progress, 124, 0x00},
    {progress_input_progress, 125, 0x02}, {progress_input_progress, 126, 0x00},
    {progress_input_progress, 127, 0x00}, {progress_input_progress, 128, 0x00},
    {progress_input_progress, 129, 0x02}, {progress_input_progress, 130, 0x00},
    {progress_input_progress, 131, 0x00}, {progress_input_progress, 132, 0x00},
    {progress_input_progress, 133, 0x01}, {progress_input_progress, 121, 0x03},
    {progress_input_progress, 122, 0x00}, {progress_input_progress, 123, 0x00},
    {progress_input_progress, 124, 0x00}, {progress_input_progress, 125, 0x03},
    {progress_input_progress, 126, 0x00}, {progress_input_progress, 127, 0x00},
    {progress_input_progress, 128, 0x00}, {progress_input_progress, 129, 0x03},
    {progress_input_progress, 130, 0x00}, {progress_input_progress, 131, 0x00},
    {progress_input_progress, 132, 0x00}, {progress_input_progress, 133, 0x00},
    {progress_input_progress, 121, 0x02}, {progress_input_progress, 122, 0x00},
    {progress_input_progress, 123, 0x00}, {progress_input_progress, 124, 0x00},
    {progress_input_progress, 125, 0x02}, {progress_input_progress, 126, 0x00},
    {progress_input_progress, 127, 0x00}, {progress_input_progress, 128, 0x00},
    {progress_input_progress, 129, 0x02}, {progress_input_progress, 130, 0x00},
    {progress_input_progress, 131, 0x00}, {progress_input_progress, 132, 0x00},
};

enum ProgressInputCalled : uint8_t {
    progress_input_calls_read_int,
    progress_input_calls_read_byte,
    progress_input_calls_load_gadget
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProgressInputCall {
    ProgressInputCalled called{};
    uint8_t argument_count{};
    ProgressInputRef arguments[2]{};
    ProgressInputRef result{};
};

inline constexpr ProgressInputCall progress_input_calls[] = {
    {progress_input_calls_read_int, 2, {{progress_input_stream, 0}, {-2, 0}}, {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 121}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 125}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 129}},
     {-1, 0}},
    {progress_input_calls_load_gadget,
     2,
     {{progress_input_progress, 0}, {progress_input_stream, 0}},
     {-1, 0}},
    {progress_input_calls_read_int, 2, {{progress_input_stream, 0}, {-2, 0}}, {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 121}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 125}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 129}},
     {-1, 0}},
    {progress_input_calls_load_gadget,
     2,
     {{progress_input_progress, 0}, {progress_input_stream, 0}},
     {-1, 0}},
    {progress_input_calls_read_int, 2, {{progress_input_stream, 0}, {-2, 0}}, {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 121}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 125}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 129}},
     {-1, 0}},
    {progress_input_calls_read_byte,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 133}},
     {-1, 0}},
    {progress_input_calls_load_gadget,
     2,
     {{progress_input_progress, 0}, {progress_input_stream, 0}},
     {-1, 0}},
    {progress_input_calls_read_int, 2, {{progress_input_stream, 0}, {-2, 0}}, {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 121}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 125}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 129}},
     {-1, 0}},
    {progress_input_calls_read_byte,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 133}},
     {-1, 0}},
    {progress_input_calls_load_gadget,
     2,
     {{progress_input_progress, 0}, {progress_input_stream, 0}},
     {-1, 0}},
    {progress_input_calls_read_int, 2, {{progress_input_stream, 0}, {-2, 0}}, {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 121}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 125}},
     {-1, 0}},
    {progress_input_calls_read_int,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 129}},
     {-1, 0}},
    {progress_input_calls_read_byte,
     2,
     {{progress_input_stream, 0}, {progress_input_progress, 133}},
     {-1, 0}},
    {progress_input_calls_load_gadget,
     2,
     {{progress_input_progress, 0}, {progress_input_stream, 0}},
     {-1, 0}},
};
// End of reference cases hythnzpgxm.

// Reference cases, generated: set qmrxmyxntz, 1 case. Do not edit by hand.
enum GroupLoadBuffer : int8_t { group_load_box, group_load_stream };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupLoadRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupLoadCase {
    const char* name{};
    GroupLoadRef self{};
    GroupLoadRef file{};
    GroupLoadRef result{};
    /// Index into group_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupLoadCase group_load_cases[] = {
    {"loads the panel and clears the brush",
     {group_load_box, 0},
     {group_load_stream, 0},
     {group_load_box, 0},
     0,
     3},
};

enum GroupLoadCalled : uint8_t {
    group_load_calls_read_int,
    group_load_calls_load_panel,
    group_load_calls_clear_brush
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupLoadCall {
    GroupLoadCalled called{};
    uint8_t argument_count{};
    GroupLoadRef arguments[2]{};
    GroupLoadRef result{};
};

inline constexpr GroupLoadCall group_load_calls[] = {
    {group_load_calls_read_int, 2, {{group_load_stream, 0}, {-2, 0}}, {-1, 0}},
    {group_load_calls_load_panel, 2, {{group_load_box, 0}, {group_load_stream, 0}}, {-1, 0}},
    {group_load_calls_clear_brush, 1, {{group_load_box, 0}}, {-1, 0}},
};
// End of reference cases qmrxmyxntz.

// Reference cases, generated: set jzgztqknyk, 4 cases. Do not edit by hand.
enum ProgressLineBuffer : int8_t {
    progress_line_progress,
    progress_line_stream,
    progress_line_vt,
    progress_line_bufobj,
    progress_line_bvt,
    progress_line_facet,
    progress_line_methods,
    progress_line_digit
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressLineCase {
    const char* name{};
    ProgressLineRef self{};
    ProgressLineRef out{};
    int32_t progress_value{};
    int32_t progress_block_after_value{};
    int32_t progress_range{};
    uint8_t progress_reverse{};
    ProgressLineRef stream_calls{};
    int32_t stream_state{};
    ProgressLineRef stream_buffer{};
    int32_t vt_adjust{};
    ProgressLineRef bufobj_calls{};
    ProgressLineRef facet_table{};
    /// Index into progress_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into progress_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ProgressLineCase progress_line_cases[] = {
    {"direction two",
     {progress_line_progress, 0},
     {progress_line_stream, 0},
     7,
     -3,
     140,
     2u,
     {progress_line_vt, 0},
     0,
     {progress_line_bufobj, 0},
     0,
     {progress_line_bvt, 0},
     {progress_line_methods, 0},
     0,
     1,
     0,
     26},
    {"direction clear",
     {progress_line_progress, 0},
     {progress_line_stream, 0},
     -9,
     8,
     7,
     0u,
     {progress_line_vt, 0},
     0,
     {progress_line_bufobj, 0},
     0,
     {progress_line_bvt, 0},
     {progress_line_methods, 0},
     1,
     1,
     26,
     26},
    {"failed flush",
     {progress_line_progress, 0},
     {progress_line_stream, 0},
     3,
     1,
     5,
     1u,
     {progress_line_vt, 0},
     0,
     {progress_line_bufobj, 0},
     0,
     {progress_line_bvt, 0},
     {progress_line_methods, 0},
     2,
     1,
     52,
     27},
    {"failed stream",
     {progress_line_progress, 0},
     {progress_line_stream, 0},
     3,
     1,
     5,
     1u,
     {progress_line_vt, 0},
     2,
     {progress_line_bufobj, 0},
     0,
     {progress_line_bvt, 0},
     {progress_line_methods, 0},
     3,
     1,
     79,
     25},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ProgressLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ProgressLineChange progress_line_changes[] = {
    {progress_line_digit, 1, 0x31},
    {progress_line_digit, 1, 0x30},
    {progress_line_digit, 1, 0x31},
    {progress_line_digit, 1, 0x31},
};

enum ProgressLineCalled : uint8_t {
    progress_line_calls_write_number,
    progress_line_calls_write_filled,
    progress_line_calls_write_byte,
    progress_line_calls_sync_buffer,
    progress_line_calls_report_stream,
    progress_line_calls_write_gadget,
    progress_line_calls_ready,
    progress_line_calls_retain,
    progress_line_calls_lock,
    progress_line_calls_id,
    progress_line_calls_lookup,
    progress_line_calls_unlock,
    progress_line_calls_copy_locale,
    progress_line_calls_allocate,
    progress_line_calls_put,
    progress_line_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ProgressLineCall {
    ProgressLineCalled called{};
    uint8_t argument_count{};
    ProgressLineRef arguments[3]{};
    ProgressLineRef result{};
};

inline constexpr ProgressLineCall progress_line_calls[] = {
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 2}}, {-1, 101}},
    {progress_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 7}}, {-1, 102}},
    {progress_line_calls_write_filled, 2, {{-1, 102}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 4294967293}}, {-1, 103}},
    {progress_line_calls_write_filled, 2, {{-1, 103}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 140}}, {-1, 104}},
    {progress_line_calls_write_filled, 2, {{-1, 104}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_ready, 1, {{progress_line_stream, 0}}, {-1, 1}},
    {progress_line_calls_retain, 1, {{-1, 0}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_copy_locale, 2, {{-2, 0}, {progress_line_stream, 32}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_allocate, 1, {{-1, 33}}, {progress_line_digit, 0}},
    {progress_line_calls_put, 2, {{-2, 0}, {-1, 939529009}}, {-1, 0}},
    {progress_line_calls_release, 1, {{progress_line_digit, 0}}, {-1, 0}},
    {progress_line_calls_write_filled, 2, {{progress_line_stream, 0}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_byte, 2, {{progress_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {progress_line_calls_sync_buffer, 1, {{progress_line_bufobj, 0}}, {-1, 0}},
    {progress_line_calls_write_gadget,
     2,
     {{progress_line_progress, 0}, {progress_line_stream, 0}},
     {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 2}}, {-1, 101}},
    {progress_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 4294967287}}, {-1, 102}},
    {progress_line_calls_write_filled, 2, {{-1, 102}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 8}}, {-1, 103}},
    {progress_line_calls_write_filled, 2, {{-1, 103}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 7}}, {-1, 104}},
    {progress_line_calls_write_filled, 2, {{-1, 104}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_ready, 1, {{progress_line_stream, 0}}, {-1, 1}},
    {progress_line_calls_retain, 1, {{-1, 0}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_copy_locale, 2, {{-2, 0}, {progress_line_stream, 32}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_allocate, 1, {{-1, 33}}, {progress_line_digit, 0}},
    {progress_line_calls_put, 2, {{-2, 0}, {-1, 939529008}}, {-1, 0}},
    {progress_line_calls_release, 1, {{progress_line_digit, 0}}, {-1, 0}},
    {progress_line_calls_write_filled, 2, {{progress_line_stream, 0}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_byte, 2, {{progress_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {progress_line_calls_sync_buffer, 1, {{progress_line_bufobj, 0}}, {-1, 0}},
    {progress_line_calls_write_gadget,
     2,
     {{progress_line_progress, 0}, {progress_line_stream, 0}},
     {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 2}}, {-1, 101}},
    {progress_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 3}}, {-1, 102}},
    {progress_line_calls_write_filled, 2, {{-1, 102}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 1}}, {-1, 103}},
    {progress_line_calls_write_filled, 2, {{-1, 103}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 5}}, {-1, 104}},
    {progress_line_calls_write_filled, 2, {{-1, 104}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_ready, 1, {{progress_line_stream, 0}}, {-1, 1}},
    {progress_line_calls_retain, 1, {{-1, 0}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_copy_locale, 2, {{-2, 0}, {progress_line_stream, 32}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_allocate, 1, {{-1, 33}}, {progress_line_digit, 0}},
    {progress_line_calls_put, 2, {{-2, 0}, {-1, 939529009}}, {-1, 0}},
    {progress_line_calls_release, 1, {{progress_line_digit, 0}}, {-1, 0}},
    {progress_line_calls_write_filled, 2, {{progress_line_stream, 0}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_byte, 2, {{progress_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {progress_line_calls_sync_buffer, 1, {{progress_line_bufobj, 0}}, {-1, 4294967295}},
    {progress_line_calls_report_stream, 3, {{progress_line_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {progress_line_calls_write_gadget,
     2,
     {{progress_line_progress, 0}, {progress_line_stream, 0}},
     {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 2}}, {-1, 101}},
    {progress_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 3}}, {-1, 102}},
    {progress_line_calls_write_filled, 2, {{-1, 102}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 1}}, {-1, 103}},
    {progress_line_calls_write_filled, 2, {{-1, 103}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_number, 2, {{progress_line_stream, 0}, {-1, 5}}, {-1, 104}},
    {progress_line_calls_write_filled, 2, {{-1, 104}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_ready, 1, {{progress_line_stream, 0}}, {-1, 1}},
    {progress_line_calls_retain, 1, {{-1, 0}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_copy_locale, 2, {{-2, 0}, {progress_line_stream, 32}}, {-1, 0}},
    {progress_line_calls_lock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_id, 1, {{-3, 0}}, {-1, 1}},
    {progress_line_calls_lookup, 3, {{-2, 0}, {-1, 1}, {-1, 1}}, {progress_line_facet, 0}},
    {progress_line_calls_unlock, 1, {{-2, 0}}, {-1, 0}},
    {progress_line_calls_allocate, 1, {{-1, 33}}, {progress_line_digit, 0}},
    {progress_line_calls_put, 2, {{-2, 0}, {-1, 939529009}}, {-1, 0}},
    {progress_line_calls_release, 1, {{progress_line_digit, 0}}, {-1, 0}},
    {progress_line_calls_write_filled, 2, {{progress_line_stream, 0}, {-1, 32}}, {-1, 0}},
    {progress_line_calls_write_byte, 2, {{progress_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {progress_line_calls_write_gadget,
     2,
     {{progress_line_progress, 0}, {progress_line_stream, 0}},
     {-1, 0}},
};
// End of reference cases jzgztqknyk.

// Reference cases, generated: set ztjgmvhxxr, 3 cases. Do not edit by hand.
enum GroupLineBuffer : int8_t {
    group_line_box,
    group_line_stream,
    group_line_vt,
    group_line_bufobj,
    group_line_bvt
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupLineCase {
    const char* name{};
    GroupLineRef self{};
    GroupLineRef out{};
    GroupLineRef stream_calls{};
    int32_t stream_state{};
    GroupLineRef stream_buffer{};
    int32_t vt_adjust{};
    GroupLineRef bufobj_calls{};
    /// Index into group_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupLineCase group_line_cases[] = {
    {"successful flush",
     {group_line_box, 0},
     {group_line_stream, 0},
     {group_line_vt, 0},
     0,
     {group_line_bufobj, 0},
     0,
     {group_line_bvt, 0},
     0,
     5},
    {"sync fails",
     {group_line_box, 0},
     {group_line_stream, 0},
     {group_line_vt, 0},
     0,
     {group_line_bufobj, 0},
     0,
     {group_line_bvt, 0},
     5,
     6},
    {"already failed",
     {group_line_box, 0},
     {group_line_stream, 0},
     {group_line_vt, 0},
     2,
     {group_line_bufobj, 0},
     0,
     {group_line_bvt, 0},
     11,
     4},
};

enum GroupLineCalled : uint8_t {
    group_line_calls_write_number,
    group_line_calls_write_filled,
    group_line_calls_write_byte,
    group_line_calls_sync_buffer,
    group_line_calls_report_stream,
    group_line_calls_write_panel
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupLineCall {
    GroupLineCalled called{};
    uint8_t argument_count{};
    GroupLineRef arguments[3]{};
    GroupLineRef result{};
};

inline constexpr GroupLineCall group_line_calls[] = {
    {group_line_calls_write_number, 2, {{group_line_stream, 0}, {-1, 1}}, {-1, 101}},
    {group_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {group_line_calls_write_byte, 2, {{group_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {group_line_calls_sync_buffer, 1, {{group_line_bufobj, 0}}, {-1, 0}},
    {group_line_calls_write_panel, 2, {{group_line_box, 0}, {group_line_stream, 0}}, {-1, 0}},
    {group_line_calls_write_number, 2, {{group_line_stream, 0}, {-1, 1}}, {-1, 101}},
    {group_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {group_line_calls_write_byte, 2, {{group_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {group_line_calls_sync_buffer, 1, {{group_line_bufobj, 0}}, {-1, 4294967295}},
    {group_line_calls_report_stream, 3, {{group_line_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {group_line_calls_write_panel, 2, {{group_line_box, 0}, {group_line_stream, 0}}, {-1, 0}},
    {group_line_calls_write_number, 2, {{group_line_stream, 0}, {-1, 1}}, {-1, 101}},
    {group_line_calls_write_filled, 2, {{-1, 101}, {-1, 32}}, {-1, 0}},
    {group_line_calls_write_byte, 2, {{group_line_stream, 0}, {-1, 10}}, {-1, 0}},
    {group_line_calls_write_panel, 2, {{group_line_box, 0}, {group_line_stream, 0}}, {-1, 0}},
};
// End of reference cases ztjgmvhxxr.

// Reference cases, generated: set xtsjpznmgw, 5 cases. Do not edit by hand.
enum GroupClassBuffer : int8_t { group_class_box, group_class_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupClassCase {
    const char* name{};
    GroupClassRef self{};
    GroupClassRef text{};
    uint8_t label_chars[12]{};
    uint8_t result{};
};

inline constexpr GroupClassCase group_class_cases[] = {
    {"GroupBox",
     {group_class_box, 0},
     {group_class_label, 0},
     {71u, 114u, 111u, 117u, 112u, 66u, 111u, 120u, 0u, 0u, 0u, 0u},
     1u},
    {"groupbox",
     {group_class_box, 0},
     {group_class_label, 0},
     {103u, 114u, 111u, 117u, 112u, 98u, 111u, 120u, 0u, 0u, 0u, 0u},
     0u},
    {"Group",
     {group_class_box, 0},
     {group_class_label, 0},
     {71u, 114u, 111u, 117u, 112u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
    {"GroupBoxX",
     {group_class_box, 0},
     {group_class_label, 0},
     {71u, 114u, 111u, 117u, 112u, 66u, 111u, 120u, 88u, 0u, 0u, 0u},
     0u},
    {"null name",
     {group_class_box, 0},
     {-1, 0},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
};
// End of reference cases xtsjpznmgw.

// Reference cases, generated: set nzsgvnmryz, 3 cases. Do not edit by hand.
enum GroupForwardBuffer : int8_t {
    group_forward_box,
    group_forward_parent,
    group_forward_note,
    group_forward_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupForwardRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupForwardCase {
    const char* name{};
    GroupForwardRef self{};
    GroupForwardRef event{};
    GroupForwardRef box_parent{};
    GroupForwardRef parent_calls{};
    /// Index into group_forward_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupForwardCase group_forward_cases[] = {
    {"pass the event",
     {group_forward_box, 0},
     {group_forward_note, 0},
     {group_forward_parent, 0},
     {group_forward_table, 0},
     0,
     1},
    {"no event",
     {group_forward_box, 0},
     {-1, 0},
     {group_forward_parent, 0},
     {group_forward_table, 0},
     1,
     0},
    {"no parent",
     {group_forward_box, 0},
     {group_forward_note, 0},
     {-1, 0},
     {group_forward_table, 0},
     1,
     0},
};

enum GroupForwardCalled : uint8_t { group_forward_calls_notify };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupForwardCall {
    GroupForwardCalled called{};
    uint8_t argument_count{};
    GroupForwardRef arguments[2]{};
    GroupForwardRef result{};
};

inline constexpr GroupForwardCall group_forward_calls[] = {
    {group_forward_calls_notify, 2, {{group_forward_parent, 0}, {group_forward_note, 0}}, {-1, 0}},
};
// End of reference cases nzsgvnmryz.

// Reference cases, generated: set mhnqwhmzpq, 10 cases. Do not edit by hand.
enum GroupCycleBuffer : int8_t {
    group_cycle_box,
    group_cycle_parent,
    group_cycle_first,
    group_cycle_middle,
    group_cycle_last,
    group_cycle_target,
    group_cycle_slots,
    group_cycle_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupCycleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupCycleCase {
    const char* name{};
    GroupCycleRef self{};
    GroupCycleRef origin{};
    uint8_t backwards{};
    GroupCycleRef box_parent{};
    GroupCycleRef box_begin{};
    GroupCycleRef box_end{};
    GroupCycleRef parent_calls{};
    GroupCycleRef first_calls{};
    GroupCycleRef middle_calls{};
    GroupCycleRef last_calls{};
    GroupCycleRef slots_children[4]{};
    GroupCycleRef result{};
    /// Index into group_cycle_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupCycleCase group_cycle_cases[] = {
    {"forward from first",
     {group_cycle_box, 0},
     {group_cycle_first, 0},
     0u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     0,
     1},
    {"back from last",
     {group_cycle_box, 0},
     {group_cycle_last, 0},
     1u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     1,
     2},
    {"forward past last",
     {group_cycle_box, 0},
     {group_cycle_last, 0},
     0u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     3,
     1},
    {"back past first",
     {group_cycle_box, 0},
     {group_cycle_first, 0},
     1u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     4,
     1},
    {"parent asks",
     {group_cycle_box, 0},
     {group_cycle_parent, 0},
     0u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {-1, 0},
     5,
     3},
    {"start from outside",
     {group_cycle_box, 0},
     {group_cycle_target, 0},
     1u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_first, 0},
     8,
     2},
    {"children decline",
     {group_cycle_box, 0},
     {group_cycle_first, 0},
     0u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     10,
     3},
    {"no parent",
     {group_cycle_box, 0},
     {group_cycle_last, 0},
     0u,
     {-1, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 16},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {-1, 0},
     13,
     0},
    {"empty",
     {group_cycle_box, 0},
     {group_cycle_first, 0},
     1u,
     {group_cycle_parent, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {group_cycle_target, 0},
     13,
     1},
    {"no children or parent",
     {group_cycle_box, 0},
     {group_cycle_first, 0},
     1u,
     {-1, 0},
     {group_cycle_slots, 0},
     {group_cycle_slots, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {group_cycle_table, 0},
     {{group_cycle_first, 0}, {-1, 0}, {group_cycle_middle, 0}, {group_cycle_last, 0}},
     {-1, 0},
     14,
     0},
};

enum GroupCycleCalled : uint8_t { group_cycle_calls_focus };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupCycleCall {
    GroupCycleCalled called{};
    uint8_t argument_count{};
    GroupCycleRef arguments[3]{};
    GroupCycleRef result{};
};

inline constexpr GroupCycleCall group_cycle_calls[] = {
    {group_cycle_calls_focus,
     3,
     {{group_cycle_middle, 0}, {group_cycle_box, 0}, {-1, 0}},
     {group_cycle_target, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_middle, 0}, {group_cycle_box, 0}, {-1, 1}}, {-1, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_first, 0}, {group_cycle_box, 0}, {-1, 1}},
     {group_cycle_target, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_parent, 0}, {group_cycle_box, 0}, {-1, 0}},
     {group_cycle_target, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_parent, 0}, {group_cycle_box, 0}, {-1, 1}},
     {group_cycle_target, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_first, 0}, {group_cycle_box, 0}, {-1, 0}}, {-1, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_middle, 0}, {group_cycle_box, 0}, {-1, 0}}, {-1, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_last, 0}, {group_cycle_box, 0}, {-1, 0}}, {-1, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_last, 0}, {group_cycle_box, 0}, {-1, 1}}, {-1, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_middle, 0}, {group_cycle_box, 0}, {-1, 1}},
     {group_cycle_first, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_middle, 0}, {group_cycle_box, 0}, {-1, 0}}, {-1, 0}},
    {group_cycle_calls_focus, 3, {{group_cycle_last, 0}, {group_cycle_box, 0}, {-1, 0}}, {-1, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_parent, 0}, {group_cycle_box, 0}, {-1, 0}},
     {group_cycle_target, 0}},
    {group_cycle_calls_focus,
     3,
     {{group_cycle_parent, 0}, {group_cycle_box, 0}, {-1, 1}},
     {group_cycle_target, 0}},
};
// End of reference cases mhnqwhmzpq.

// Reference cases, generated: set qxtwhxkqvq, 11 cases. Do not edit by hand.
enum GroupDrawBuffer : int8_t {
    group_draw_box,
    group_draw_frames,
    group_draw_texts,
    group_draw_ops
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupDrawCase {
    const char* name{};
    GroupDrawRef self{};
    GroupDrawRef box_calls{};
    int32_t box_left{};
    int32_t box_top{};
    int32_t box_width{};
    int32_t box_height{};
    int32_t box_brush{};
    int32_t box_font{};
    int32_t box_state{};
    GroupDrawRef box_frames{};
    GroupDrawRef box_texts{};
    int32_t frames_a{};
    int32_t frames_b{};
    int32_t texts_a{};
    int32_t texts_b{};
    /// Index into group_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupDrawCase group_draw_cases[] = {
    {"hidden",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     13,
     98,
     23,
     0,
     2},
    {"hidden when only the low byte is clear",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     13,
     98,
     23,
     2,
     2},
    {"frame and caption",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     13,
     98,
     23,
     4,
     5},
    {"first state uses the first entry",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     0,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     13,
     98,
     23,
     9,
     5},
    {"brush when the frame is absent",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     17,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     -1,
     98,
     -1,
     14,
     4},
    {"nothing to paint still draws the children",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     0,
     -1,
     0,
     -1,
     18,
     3},
    {"caption without a frame",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     0,
     -1,
     98,
     23,
     21,
     4},
    {"a zero frame is painted",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     0,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     0,
     -1,
     -1,
     -1,
     25,
     4},
    {"a zero brush fills",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     0,
     19,
     0,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     -1,
     99,
     -1,
     -1,
     29,
     4},
    {"a zero caption is painted",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     0,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     -1,
     99,
     0,
     -1,
     33,
     4},
    {"state offset wraps at a full table of words",
     {group_draw_box, 0},
     {group_draw_ops, 0},
     3,
     5,
     7,
     11,
     -1,
     19,
     1073741825,
     {group_draw_frames, 0},
     {group_draw_texts, 0},
     99,
     13,
     98,
     23,
     37,
     5},
};

enum GroupDrawCalled : uint8_t {
    group_draw_calls_shown,
    group_draw_calls_draw_image,
    group_draw_calls_fill_rect,
    group_draw_calls_draw_text,
    group_draw_calls_draw_children,
    group_draw_calls_plain_draw
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupDrawCall {
    GroupDrawCalled called{};
    uint8_t argument_count{};
    GroupDrawRef arguments[6]{};
    GroupDrawRef result{};
};

inline constexpr GroupDrawCall group_draw_calls[] = {
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 256}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_image, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 13}}, {-1, 0}},
    {group_draw_calls_draw_text,
     6,
     {{-1, 19}, {-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 23}},
     {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_image, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 99}}, {-1, 0}},
    {group_draw_calls_draw_text,
     6,
     {{-1, 19}, {-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 98}},
     {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_fill_rect, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 17}}, {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_text,
     6,
     {{-1, 19}, {-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 23}},
     {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_image, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 0}}, {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_fill_rect, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 0}}, {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_text,
     6,
     {{-1, 19}, {-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 0}},
     {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_shown, 1, {{group_draw_box, 0}}, {-1, 1}},
    {group_draw_calls_draw_image, 5, {{-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 13}}, {-1, 0}},
    {group_draw_calls_draw_text,
     6,
     {{-1, 19}, {-1, 3}, {-1, 5}, {-1, 7}, {-1, 11}, {-1, 23}},
     {-1, 0}},
    {group_draw_calls_draw_children, 1, {{group_draw_box, 0}}, {-1, 0}},
    {group_draw_calls_plain_draw, 1, {{group_draw_box, 0}}, {-1, 1}},
};
// End of reference cases qxtwhxkqvq.

// Reference cases, generated: set xmggrmntyt, 15 cases. Do not edit by hand.
enum GroupHitBuffer : int8_t {
    group_hit_box,
    group_hit_ops,
    group_hit_slots,
    group_hit_child_a,
    group_hit_child_b
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupHitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupHitCase {
    const char* name{};
    GroupHitRef self{};
    int32_t x{};
    int32_t y{};
    GroupHitRef box_calls{};
    GroupHitRef box_children_begin{};
    GroupHitRef box_children_end{};
    GroupHitRef slots_s0{};
    GroupHitRef slots_s1{};
    GroupHitRef slots_s2{};
    GroupHitRef result{};
    /// Index into group_hit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupHitCase group_hit_cases[] = {
    {"hidden",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {group_hit_child_a, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {-1, 0},
     0,
     1},
    {"hidden when only the low byte is clear",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {group_hit_child_a, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {-1, 0},
     1,
     1},
    {"outside the group",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     2,
     2},
    {"outside when only the low byte is clear",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     4,
     2},
    {"inside on the low byte",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_hit_child_a, 0},
     6,
     3},
    {"a short child span is empty",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 2},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     9,
     2},
    {"no child list",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     11,
     2},
    {"the later child wins",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {group_hit_child_a, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {group_hit_child_b, 0},
     13,
     4},
    {"a miss keeps the earlier hit",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {group_hit_child_a, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {group_hit_child_a, 0},
     17,
     4},
    {"a null child is skipped",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {-1, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {group_hit_child_b, 0},
     21,
     3},
    {"every child misses",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 8},
     {group_hit_child_a, 0},
     {group_hit_child_b, 0},
     {-1, 0},
     {-1, 0},
     24,
     4},
    {"any nonzero hit is kept",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 256},
     28,
     3},
    {"a one byte child span is empty",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {group_hit_slots, 0},
     {group_hit_slots, 1},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     31,
     2},
    {"a null list with a later end misses",
     {group_hit_box, 0},
     30,
     40,
     {group_hit_ops, 0},
     {-1, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     33,
     2},
    {"negative coordinates",
     {group_hit_box, 0},
     -21,
     -35,
     {group_hit_ops, 0},
     {-1, 0},
     {group_hit_slots, 4},
     {group_hit_child_a, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     35,
     2},
};

enum GroupHitCalled : uint8_t {
    group_hit_calls_shown,
    group_hit_calls_contains,
    group_hit_calls_child_hit
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupHitCall {
    GroupHitCalled called{};
    uint8_t argument_count{};
    GroupHitRef arguments[3]{};
    GroupHitRef result{};
};

inline constexpr GroupHitCall group_hit_calls[] = {
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 256}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 256}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 257}},
    {group_hit_calls_child_hit,
     3,
     {{group_hit_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_hit_child_a, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_child_hit,
     3,
     {{group_hit_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_hit_child_a, 0}},
    {group_hit_calls_child_hit,
     3,
     {{group_hit_child_b, 0}, {-1, 30}, {-1, 40}},
     {group_hit_child_b, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_child_hit,
     3,
     {{group_hit_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_hit_child_a, 0}},
    {group_hit_calls_child_hit, 3, {{group_hit_child_b, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_child_hit,
     3,
     {{group_hit_child_b, 0}, {-1, 30}, {-1, 40}},
     {group_hit_child_b, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_child_hit, 3, {{group_hit_child_a, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_hit_calls_child_hit, 3, {{group_hit_child_b, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_child_hit, 3, {{group_hit_child_a, 0}, {-1, 30}, {-1, 40}}, {-1, 256}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains, 3, {{group_hit_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_hit_calls_shown, 1, {{group_hit_box, 0}}, {-1, 1}},
    {group_hit_calls_contains,
     3,
     {{group_hit_box, 0}, {-1, 4294967275}, {-1, 4294967261}},
     {-1, 1}},
};
// End of reference cases xmggrmntyt.

// Reference cases, generated: set stnnpnjwqx, 11 cases. Do not edit by hand.
enum GroupChildAtBuffer : int8_t {
    group_child_at_box,
    group_child_at_ops,
    group_child_at_slots,
    group_child_at_child_a,
    group_child_at_child_b,
    group_child_at_cvt
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GroupChildAtRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GroupChildAtCase {
    const char* name{};
    GroupChildAtRef self{};
    int32_t x{};
    int32_t y{};
    GroupChildAtRef box_calls{};
    GroupChildAtRef box_children_begin{};
    GroupChildAtRef box_children_end{};
    GroupChildAtRef slots_s0{};
    GroupChildAtRef slots_s1{};
    GroupChildAtRef slots_s2{};
    GroupChildAtRef child_a_calls{};
    GroupChildAtRef child_b_calls{};
    GroupChildAtRef result{};
    /// Index into group_child_at_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GroupChildAtCase group_child_at_cases[] = {
    {"outside the group",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     0,
     1},
    {"outside when only the low byte is clear",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     1,
     1},
    {"inside on the low byte",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {group_child_at_child_a, 0},
     2,
     2},
    {"a short child span is empty",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 2},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     4,
     1},
    {"no child list",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 286331153},
     {-1, 572662306},
     {-1, 0},
     5,
     1},
    {"the later child wins",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 8},
     {group_child_at_child_a, 0},
     {group_child_at_child_b, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {group_child_at_child_b, 0},
     6,
     3},
    {"a miss keeps the earlier hit",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 8},
     {group_child_at_child_a, 0},
     {group_child_at_child_b, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {group_child_at_child_a, 0},
     9,
     3},
    {"any nonzero hit is kept",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 256},
     12,
     2},
    {"a one byte child span is empty",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 1},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     14,
     1},
    {"a null list with a later end misses",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {-1, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     15,
     1},
    {"no child is at the point",
     {group_child_at_box, 0},
     30,
     40,
     {group_child_at_ops, 0},
     {group_child_at_slots, 0},
     {group_child_at_slots, 4},
     {group_child_at_child_a, 0},
     {-1, 0},
     {-1, 0},
     {group_child_at_cvt, 0},
     {group_child_at_cvt, 0},
     {-1, 0},
     16,
     2},
};

enum GroupChildAtCalled : uint8_t { group_child_at_calls_contains, group_child_at_calls_child_at };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GroupChildAtCall {
    GroupChildAtCalled called{};
    uint8_t argument_count{};
    GroupChildAtRef arguments[3]{};
    GroupChildAtRef result{};
};

inline constexpr GroupChildAtCall group_child_at_calls[] = {
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 256}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 257}},
    {group_child_at_calls_child_at,
     3,
     {{group_child_at_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_child_at_child_a, 0}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_child_at,
     3,
     {{group_child_at_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_child_at_child_a, 0}},
    {group_child_at_calls_child_at,
     3,
     {{group_child_at_child_b, 0}, {-1, 30}, {-1, 40}},
     {group_child_at_child_b, 0}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_child_at,
     3,
     {{group_child_at_child_a, 0}, {-1, 30}, {-1, 40}},
     {group_child_at_child_a, 0}},
    {group_child_at_calls_child_at, 3, {{group_child_at_child_b, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_child_at,
     3,
     {{group_child_at_child_a, 0}, {-1, 30}, {-1, 40}},
     {-1, 256}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_contains, 3, {{group_child_at_box, 0}, {-1, 30}, {-1, 40}}, {-1, 1}},
    {group_child_at_calls_child_at, 3, {{group_child_at_child_a, 0}, {-1, 30}, {-1, 40}}, {-1, 0}},
};
// End of reference cases stnnpnjwqx.

// Reference cases, generated: set qgvyymjhhm, 6 cases. Do not edit by hand.
enum DestroyChildrenBuffer : int8_t {
    destroy_children_desktop,
    destroy_children_slots,
    destroy_children_window,
    destroy_children_vt
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyChildrenRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyChildrenCase {
    const char* name{};
    DestroyChildrenRef self{};
    DestroyChildrenRef desktop_windows_begin{};
    DestroyChildrenRef desktop_windows_end{};
    DestroyChildrenRef desktop_windows_cap{};
    DestroyChildrenRef slots_s0{};
    DestroyChildrenRef window_calls{};
    /// Index into destroy_children_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_children_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyChildrenCase destroy_children_cases[] = {
    {"one window",
     {destroy_children_desktop, 0},
     {destroy_children_slots, 0},
     {destroy_children_slots, 4},
     {destroy_children_slots, 8},
     {destroy_children_window, 0},
     {destroy_children_vt, 0},
     0,
     8,
     0,
     3},
    {"an empty pointer still releases the list",
     {destroy_children_desktop, 0},
     {destroy_children_slots, 0},
     {destroy_children_slots, 0},
     {destroy_children_slots, 8},
     {-1, 0},
     {-1, 286331153},
     8,
     7,
     3,
     1},
    {"a null list still releases",
     {destroy_children_desktop, 0},
     {-1, 0},
     {-1, 0},
     {destroy_children_slots, 4},
     {-1, 0},
     {-1, 286331153},
     15,
     3,
     4,
     1},
    {"a one byte span keeps its window",
     {destroy_children_desktop, 0},
     {destroy_children_slots, 0},
     {destroy_children_slots, 1},
     {destroy_children_slots, 8},
     {destroy_children_window, 0},
     {destroy_children_vt, 0},
     18,
     8,
     5,
     1},
    {"a two byte span keeps its window",
     {destroy_children_desktop, 0},
     {destroy_children_slots, 0},
     {destroy_children_slots, 2},
     {destroy_children_slots, 8},
     {destroy_children_window, 0},
     {destroy_children_vt, 0},
     26,
     8,
     6,
     1},
    {"a null list with a later end still releases",
     {destroy_children_desktop, 0},
     {-1, 0},
     {destroy_children_slots, 4},
     {destroy_children_slots, 8},
     {destroy_children_window, 0},
     {destroy_children_vt, 0},
     34,
     6,
     7,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyChildrenChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyChildrenChange destroy_children_changes[] = {
    {destroy_children_desktop, 33, 0x00}, {destroy_children_desktop, 35, 0x00},
    {destroy_children_desktop, 36, 0x00}, {destroy_children_desktop, 37, 0x00},
    {destroy_children_desktop, 39, 0x00}, {destroy_children_desktop, 40, 0x00},
    {destroy_children_desktop, 41, 0x00}, {destroy_children_desktop, 43, 0x00},
    {destroy_children_desktop, 33, 0x00}, {destroy_children_desktop, 35, 0x00},
    {destroy_children_desktop, 37, 0x00}, {destroy_children_desktop, 39, 0x00},
    {destroy_children_desktop, 40, 0x00}, {destroy_children_desktop, 41, 0x00},
    {destroy_children_desktop, 43, 0x00}, {destroy_children_desktop, 40, 0x00},
    {destroy_children_desktop, 41, 0x00}, {destroy_children_desktop, 43, 0x00},
    {destroy_children_desktop, 33, 0x00}, {destroy_children_desktop, 35, 0x00},
    {destroy_children_desktop, 36, 0x00}, {destroy_children_desktop, 37, 0x00},
    {destroy_children_desktop, 39, 0x00}, {destroy_children_desktop, 40, 0x00},
    {destroy_children_desktop, 41, 0x00}, {destroy_children_desktop, 43, 0x00},
    {destroy_children_desktop, 33, 0x00}, {destroy_children_desktop, 35, 0x00},
    {destroy_children_desktop, 36, 0x00}, {destroy_children_desktop, 37, 0x00},
    {destroy_children_desktop, 39, 0x00}, {destroy_children_desktop, 40, 0x00},
    {destroy_children_desktop, 41, 0x00}, {destroy_children_desktop, 43, 0x00},
    {destroy_children_desktop, 36, 0x00}, {destroy_children_desktop, 37, 0x00},
    {destroy_children_desktop, 39, 0x00}, {destroy_children_desktop, 40, 0x00},
    {destroy_children_desktop, 41, 0x00}, {destroy_children_desktop, 43, 0x00},
};

enum DestroyChildrenCalled : uint8_t {
    destroy_children_calls_detach,
    destroy_children_calls_destroy_window,
    destroy_children_calls_release_list
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyChildrenCall {
    DestroyChildrenCalled called{};
    uint8_t argument_count{};
    DestroyChildrenRef arguments[2]{};
    DestroyChildrenRef result{};
};

inline constexpr DestroyChildrenCall destroy_children_calls[] = {
    {destroy_children_calls_detach, 1, {{destroy_children_window, 0}}, {-1, 0}},
    {destroy_children_calls_destroy_window, 2, {{destroy_children_window, 0}, {-1, 1}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{destroy_children_slots, 0}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{destroy_children_slots, 0}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{-1, 0}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{destroy_children_slots, 0}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{destroy_children_slots, 0}}, {-1, 0}},
    {destroy_children_calls_release_list, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases qgvyymjhhm.

// Reference cases, generated: set mhvyghwzrq, 7 cases. Do not edit by hand.
enum RaiseWindowBuffer : int8_t { raise_window_desktop, raise_window_slots };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RaiseWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RaiseWindowCase {
    const char* name{};
    RaiseWindowRef self{};
    uint32_t window{};
    RaiseWindowRef desktop_windows_begin{};
    RaiseWindowRef desktop_windows_end{};
    RaiseWindowRef desktop_windows_cap{};
    uint32_t slots_s0{};
    uint32_t slots_s1{};
    uint32_t slots_s2{};
    /// Index into raise_window_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RaiseWindowCase raise_window_cases[] = {
    {"the first window moves to the end",
     {raise_window_desktop, 0},
     286331153u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     286331153u,
     572662306u,
     858993459u,
     0,
     12},
    {"a middle window moves to the end",
     {raise_window_desktop, 0},
     572662306u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     286331153u,
     572662306u,
     858993459u,
     12,
     8},
    {"the last window stays",
     {raise_window_desktop, 0},
     858993459u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     286331153u,
     572662306u,
     858993459u,
     20,
     0},
    {"a missing window stays put",
     {raise_window_desktop, 0},
     1145324612u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     286331153u,
     572662306u,
     858993459u,
     20,
     0},
    {"a null window stays put",
     {raise_window_desktop, 0},
     0u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     286331153u,
     572662306u,
     858993459u,
     20,
     0},
    {"an empty list stays put",
     {raise_window_desktop, 0},
     286331153u,
     {raise_window_slots, 0},
     {raise_window_slots, 0},
     {raise_window_slots, 0},
     0u,
     0u,
     0u,
     20,
     0},
    {"a null argument leaves a zero slot",
     {raise_window_desktop, 0},
     0u,
     {raise_window_slots, 0},
     {raise_window_slots, 12},
     {raise_window_slots, 12},
     0u,
     572662306u,
     858993459u,
     20,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RaiseWindowChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RaiseWindowChange raise_window_changes[] = {
    {raise_window_slots, 0, 0x22},  {raise_window_slots, 1, 0x22},  {raise_window_slots, 2, 0x22},
    {raise_window_slots, 3, 0x22},  {raise_window_slots, 4, 0x33},  {raise_window_slots, 5, 0x33},
    {raise_window_slots, 6, 0x33},  {raise_window_slots, 7, 0x33},  {raise_window_slots, 8, 0x11},
    {raise_window_slots, 9, 0x11},  {raise_window_slots, 10, 0x11}, {raise_window_slots, 11, 0x11},
    {raise_window_slots, 4, 0x33},  {raise_window_slots, 5, 0x33},  {raise_window_slots, 6, 0x33},
    {raise_window_slots, 7, 0x33},  {raise_window_slots, 8, 0x22},  {raise_window_slots, 9, 0x22},
    {raise_window_slots, 10, 0x22}, {raise_window_slots, 11, 0x22},
};
// End of reference cases mhvyghwzrq.

// Reference cases, generated: set pmgkhypzvr, 15 cases. Do not edit by hand.
enum FindWindowBuffer : int8_t {
    find_window_desktop,
    find_window_slots,
    find_window_window_a,
    find_window_window_b,
    find_window_found,
    find_window_vt,
    find_window_label,
    find_window_klass
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FindWindowRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FindWindowCase {
    const char* name{};
    FindWindowRef self{};
    FindWindowRef title{};
    FindWindowRef group{};
    FindWindowRef desktop_windows_begin{};
    FindWindowRef desktop_windows_end{};
    FindWindowRef desktop_windows_cap{};
    FindWindowRef slots_s0{};
    FindWindowRef slots_s1{};
    FindWindowRef window_a_calls{};
    FindWindowRef window_b_calls{};
    FindWindowRef result{};
    /// Index into find_window_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FindWindowCase find_window_cases[] = {
    {"a null title misses",
     {find_window_desktop, 0},
     {-1, 0},
     {find_window_klass, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     0,
     0},
    {"an empty list misses",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 0},
     {find_window_slots, 0},
     {-1, 0},
     {-1, 0},
     {-1, 286331153},
     {-1, 572662306},
     {-1, 0},
     0,
     0},
    {"the title matches",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {find_window_window_a, 0},
     0,
     1},
    {"a child of a different title matches",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {find_window_found, 0},
     1,
     2},
    {"the title and the class match",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {find_window_klass, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {find_window_window_a, 0},
     3,
     2},
    {"a failed class searches the children",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {find_window_klass, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {find_window_found, 0},
     5,
     3},
    {"the second window matches",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 8},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {find_window_window_b, 0},
     {find_window_vt, 0},
     {find_window_vt, 0},
     {find_window_window_b, 0},
     8,
     3},
    {"a null window is skipped",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 8},
     {find_window_slots, 8},
     {-1, 0},
     {find_window_window_b, 0},
     {-1, 286331153},
     {find_window_vt, 0},
     {find_window_window_b, 0},
     11,
     1},
    {"a one byte list misses",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 1},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     12,
     0},
    {"a two byte list misses",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 2},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     12,
     0},
    {"a null list with a later end misses",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {-1, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     12,
     0},
    {"a nonzero child reference ends the search",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 1},
     12,
     2},
    {"a class filter skips a window with another name",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {find_window_klass, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {find_window_found, 0},
     14,
     2},
    {"a class filter can miss every child",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {find_window_klass, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     16,
     2},
    {"a high byte alone does not match the name",
     {find_window_desktop, 0},
     {find_window_label, 0},
     {-1, 0},
     {find_window_slots, 0},
     {find_window_slots, 4},
     {find_window_slots, 8},
     {find_window_window_a, 0},
     {-1, 0},
     {find_window_vt, 0},
     {-1, 572662306},
     {-1, 0},
     18,
     2},
};

enum FindWindowCalled : uint8_t {
    find_window_calls_is_named,
    find_window_calls_is_class,
    find_window_calls_find_child
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FindWindowCall {
    FindWindowCalled called{};
    uint8_t argument_count{};
    FindWindowRef arguments[3]{};
    FindWindowRef result{};
};

inline constexpr FindWindowCall find_window_calls[] = {
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 1}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 0}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {-1, 0}},
     {find_window_found, 0}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 1}},
    {find_window_calls_is_class, 2, {{find_window_window_a, 0}, {find_window_klass, 0}}, {-1, 1}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 1}},
    {find_window_calls_is_class, 2, {{find_window_window_a, 0}, {find_window_klass, 0}}, {-1, 256}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {find_window_klass, 0}},
     {find_window_found, 0}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 0}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {-1, 0}},
     {-1, 0}},
    {find_window_calls_is_named, 2, {{find_window_window_b, 0}, {find_window_label, 0}}, {-1, 1}},
    {find_window_calls_is_named, 2, {{find_window_window_b, 0}, {find_window_label, 0}}, {-1, 1}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 0}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {-1, 0}},
     {-1, 1}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 0}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {find_window_klass, 0}},
     {find_window_found, 0}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 0}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {find_window_klass, 0}},
     {-1, 0}},
    {find_window_calls_is_named, 2, {{find_window_window_a, 0}, {find_window_label, 0}}, {-1, 256}},
    {find_window_calls_find_child,
     3,
     {{find_window_window_a, 0}, {find_window_label, 0}, {-1, 0}},
     {-1, 0}},
};
// End of reference cases pmgkhypzvr.

constexpr oa_ref32 k_list_base = 0x10000;
constexpr oa_ref32 k_frame_base = 0x20000;
constexpr oa_ref32 k_text_base = 0x30000;

enum class Role : uint16_t {
    notify,
    focus,
    tick,
    load_gadget,
    load_panel,
    clear_brush,
    gadget_construct,
    set_state_count,
    set_state,
    shown,
    contains,
    child_hit,
    child_at,
    draw_image,
    fill_rect,
    draw_text,
    draw_children,
    plain_draw,
    detach,
    destroy_window,
    release_list,
    is_named,
    is_class,
    find_child,
    count
};

struct RefArg {
    int8_t buffer{};
    int64_t offset{};
};

struct Step {
    uint16_t called{};
    uint8_t nargs{};
    RefArg args[6]{};
    RefArg result{};
};

struct Actual {
    const void* pointer{};
    int64_t number{};
};

Actual as_number(int64_t number) {
    // Recorded arguments are unsigned words, including negative coordinates.
    return {nullptr, static_cast<uint32_t>(number)};
}

Actual as_pointer(const void* pointer) {
    return {pointer, 0};
}

struct Identity {
    int8_t buffer = -1;
    const uint8_t* pointer = nullptr;
    uint32_t size = 0;
    oa_ref32 token = 0;
    bool has_token = false;
};

struct Range {
    oa_ref32 base = 0;
    uint8_t* bytes = nullptr;
    uint32_t size = 0;
};

struct Replay {
    const char* case_name = "";
    Step steps[48]{};
    uint32_t count = 0;
    uint32_t index = 0;
    Identity ids[16]{};
    int id_count = 0;
    Range ranges[4]{};
    int range_count = 0;
    uint16_t role[static_cast<int>(Role::count)]{};
    KingdomsUiBlock* desktop{};

    Replay() {
        for (uint16_t& id : role) {
            id = 0xffff;
        }
    }

    Identity* find(int8_t buffer) {
        for (int i = 0; i < id_count; ++i) {
            if (ids[i].buffer == buffer) {
                return &ids[i];
            }
        }
        return nullptr;
    }

    void add_pointer(int8_t buffer, const void* pointer, uint32_t size) {
        Identity* id = find(buffer);
        if (id == nullptr) {
            id = &ids[id_count++];
            id->buffer = buffer;
        }
        id->pointer = static_cast<const uint8_t*>(pointer);
        id->size = size;
    }

    oa_ref32 token(int8_t buffer) {
        Identity* id = find(buffer);
        if (id == nullptr) {
            id = &ids[id_count++];
            id->buffer = buffer;
        }
        if (!id->has_token) {
            id->has_token = true;
            id->token = 0xA100u + static_cast<oa_ref32>(buffer) * 0x10u;
        }
        return id->token;
    }

    void add_range(oa_ref32 base, void* bytes, uint32_t size) {
        ranges[range_count++] = {base, static_cast<uint8_t*>(bytes), size};
    }

    int8_t buffer_holding(const void* pointer) const {
        const auto* bytes = static_cast<const uint8_t*>(pointer);
        for (int i = 0; i < id_count; ++i) {
            const Identity& id = ids[i];
            if (id.pointer != nullptr && bytes >= id.pointer && bytes < id.pointer + id.size) {
                return id.buffer;
            }
        }
        return -1;
    }

    bool matches(RefArg expected, Actual actual) {
        if (expected.buffer == -1) {
            return actual.pointer == nullptr && actual.number == expected.offset;
        }
        if (expected.buffer == -2) {
            return actual.pointer != nullptr && buffer_holding(actual.pointer) < 0;
        }
        Identity* id = find(expected.buffer);
        if (id == nullptr) {
            return false;
        }
        if (actual.pointer != nullptr) {
            return id->pointer != nullptr &&
                   actual.pointer == id->pointer + static_cast<uint32_t>(expected.offset);
        }
        return id->has_token && actual.number == static_cast<int64_t>(id->token) + expected.offset;
    }

    Step& take(Role which, std::initializer_list<Actual> args) {
        if (index >= count) {
            std::fprintf(stderr, "%s: extra call\n", case_name);
            OA_CHECK(index < count);
            static Step dummy{};
            return dummy;
        }
        Step& step = steps[index++];
        if (step.called != role[static_cast<int>(which)]) {
            std::fprintf(stderr, "%s: call %u\n", case_name, index - 1);
        }
        OA_CHECK(step.called == role[static_cast<int>(which)]);
        OA_CHECK(args.size() == step.nargs);
        uint8_t arg = 0;
        for (const Actual& actual : args) {
            if (arg < step.nargs) {
                OA_CHECK(matches(step.args[arg], actual));
            }
            ++arg;
        }
        return step;
    }

    oa_ref32 read_word(oa_ref32 address) {
        for (int i = 0; i < range_count; ++i) {
            const Range& range = ranges[i];
            if (address >= range.base && address - range.base + 4 <= range.size) {
                oa_ref32 value = 0;
                std::memcpy(&value, range.bytes + (address - range.base), sizeof value);
                return value;
            }
        }
        std::fprintf(stderr, "%s: word %u\n", case_name, address);
        OA_CHECK(false);
        return 0;
    }

    void write_word(oa_ref32 address, oa_ref32 value) {
        for (int i = 0; i < range_count; ++i) {
            const Range& range = ranges[i];
            if (address >= range.base && address - range.base + 4 <= range.size) {
                std::memcpy(range.bytes + (address - range.base), &value, sizeof value);
                return;
            }
        }
        std::fprintf(stderr, "%s: write %u\n", case_name, address);
        OA_CHECK(false);
    }
};

template <class Call>
void load_calls(Replay& replay, const Call* calls, uint32_t first, uint32_t count) {
    for (uint32_t i = 0; i < count; ++i) {
        const Call& call = calls[first + i];
        Step& step = replay.steps[replay.count++];
        step.called = call.called;
        step.nargs = call.argument_count;
        for (uint8_t arg = 0; arg < call.argument_count; ++arg) {
            step.args[arg] = {call.arguments[arg].buffer, call.arguments[arg].offset};
        }
        step.result = {call.result.buffer, call.result.offset};
    }
}

template <class Change>
void expect_memory(
    const void* actual_ptr,
    const void* initial_ptr,
    size_t size,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int8_t buffer,
    bool skip_calls_slot
) {
    const auto* actual = static_cast<const uint8_t*>(actual_ptr);
    const auto* initial = static_cast<const uint8_t*>(initial_ptr);
    OA_CHECK(size <= 256);
    uint8_t expected[256];
    std::memcpy(expected, initial, size);
    bool saw_calls = false;
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        OA_CHECK(change.buffer == buffer);
        OA_CHECK(change.offset < size);
        if (skip_calls_slot && change.offset < 4) {
            saw_calls = true;
            OA_CHECK(actual[change.offset] == initial[change.offset]);
            continue;
        }
        expected[change.offset] = change.value;
    }
    if (skip_calls_slot) {
        OA_CHECK(saw_calls);
    }
    OA_CHECK(std::memcmp(actual, expected, size) == 0);
}

template <class Ref>
oa_ref32 list_address(Ref ref) {
    if (ref.buffer < 0) {
        return static_cast<oa_ref32>(ref.offset);
    }
    return k_list_base + static_cast<oa_ref32>(ref.offset);
}

template <class Ref>
oa_ref32 object_token(Replay& replay, Ref ref) {
    if (ref.buffer < 0) {
        return static_cast<oa_ref32>(ref.offset);
    }
    return replay.token(ref.buffer);
}

int32_t scripted_int(const Step& step) {
    return static_cast<int32_t>(step.result.offset);
}

ProgressGroupServices bind(Replay& replay) {
    ProgressGroupServices services{};
    services.context = &replay;
    services.load_gadget = [](void* context, KingdomsProgress& self, std::istream& stream) {
        static_cast<Replay*>(context)->take(
            Role::load_gadget, {as_pointer(&self), as_pointer(&stream)}
        );
    };
    services.load_panel = [](void* context, KingdomsGroupBox& box, std::istream& stream) {
        static_cast<Replay*>(context)->take(
            Role::load_panel, {as_pointer(&box), as_pointer(&stream)}
        );
    };
    services.clear_brush = [](void* context, KingdomsGroupBox& box) {
        static_cast<Replay*>(context)->take(Role::clear_brush, {as_pointer(&box)});
    };
    services.gadget_construct = [](void* context, KingdomsProgress& self) -> KingdomsProgress& {
        static_cast<Replay*>(context)->take(Role::gadget_construct, {as_pointer(&self)});
        return self;
    };
    services.contains = [](void* context, KingdomsGroupBox& box, int32_t x, int32_t y) {
        const Step& step = static_cast<Replay*>(context)->take(
            Role::contains, {as_pointer(&box), as_number(x), as_number(y)}
        );
        return scripted_int(step);
    };
    services.child_hit = [](void* context, oa_ref32 child, int32_t x, int32_t y) {
        auto& live = *static_cast<Replay*>(context);
        const Step& step =
            live.take(Role::child_hit, {as_number(child), as_number(x), as_number(y)});
        return object_token(live, step.result);
    };
    services.child_at = [](void* context, oa_ref32 child, int32_t x, int32_t y) {
        auto& live = *static_cast<Replay*>(context);
        const Step& step =
            live.take(Role::child_at, {as_number(child), as_number(x), as_number(y)});
        return object_token(live, step.result);
    };
    services.draw_image = [](void* context,
                             int32_t left,
                             int32_t top,
                             int32_t width,
                             int32_t height,
                             int32_t frame) {
        static_cast<Replay*>(context)->take(
            Role::draw_image,
            {as_number(left), as_number(top), as_number(width), as_number(height), as_number(frame)}
        );
    };
    services.fill_rect = [](void* context,
                            int32_t left,
                            int32_t top,
                            int32_t width,
                            int32_t height,
                            int32_t brush) {
        static_cast<Replay*>(context)->take(
            Role::fill_rect,
            {as_number(left), as_number(top), as_number(width), as_number(height), as_number(brush)}
        );
    };
    services.draw_text = [](void* context,
                            int32_t font,
                            int32_t left,
                            int32_t top,
                            int32_t width,
                            int32_t height,
                            int32_t text) {
        static_cast<Replay*>(context)->take(
            Role::draw_text,
            {as_number(font),
             as_number(left),
             as_number(top),
             as_number(width),
             as_number(height),
             as_number(text)}
        );
    };
    services.draw_children = [](void* context, KingdomsGroupBox& box) {
        static_cast<Replay*>(context)->take(Role::draw_children, {as_pointer(&box)});
    };
    services.detach = [](void* context, oa_ref32 window) {
        auto& live = *static_cast<Replay*>(context);
        live.take(Role::detach, {as_number(window)});
        if (live.desktop != nullptr) {
            live.desktop->end = live.desktop->begin;
        }
    };
    services.destroy_window = [](void* context, oa_ref32 window, int32_t flag) {
        static_cast<Replay*>(context)->take(
            Role::destroy_window, {as_number(window), as_number(flag)}
        );
    };
    services.release_list = [](void* context, oa_ref32 begin) {
        auto& live = *static_cast<Replay*>(context);
        OA_CHECK(live.desktop->begin == begin);
        live.take(Role::release_list, {as_number(begin)});
    };
    services.is_named = [](void* context, oa_ref32 window, oa_ref32 title) {
        const Step& step = static_cast<Replay*>(context)->take(
            Role::is_named, {as_number(window), as_number(title)}
        );
        return scripted_int(step);
    };
    services.is_class = [](void* context, oa_ref32 window, oa_ref32 group) {
        const Step& step = static_cast<Replay*>(context)->take(
            Role::is_class, {as_number(window), as_number(group)}
        );
        return scripted_int(step);
    };
    services.find_child = [](void* context, oa_ref32 window, oa_ref32 title, oa_ref32 group) {
        auto& live = *static_cast<Replay*>(context);
        const Step& step =
            live.take(Role::find_child, {as_number(window), as_number(title), as_number(group)});
        return object_token(live, step.result);
    };
    services.read_word = [](void* context, oa_ref32 address) {
        return static_cast<Replay*>(context)->read_word(address);
    };
    services.write_word = [](void* context, oa_ref32 address, oa_ref32 value) {
        static_cast<Replay*>(context)->write_word(address, value);
    };
    return services;
}

void finish(Replay& replay) {
    OA_CHECK(replay.index == replay.count);
}

// Reference cases, generated: set hrsyhprwks, 3 cases. Do not edit by hand.
enum ProgressClassBuffer : int8_t { progress_class_bar, progress_class_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressClassCase {
    const char* name{};
    ProgressClassRef self{};
    ProgressClassRef text{};
    int32_t bar_count{};
    uint8_t label_chars[12]{};
    uint8_t result{};
};

inline constexpr ProgressClassCase progress_class_cases[] = {
    {"Progress",
     {progress_class_bar, 0},
     {progress_class_label, 0},
     4,
     {80u, 114u, 111u, 103u, 114u, 101u, 115u, 115u, 0u, 0u, 0u, 0u},
     1u},
    {"progress",
     {progress_class_bar, 0},
     {progress_class_label, 0},
     4,
     {112u, 114u, 111u, 103u, 114u, 101u, 115u, 115u, 0u, 0u, 0u, 0u},
     0u},
    {"null",
     {progress_class_bar, 0},
     {-1, 0},
     4,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0u},
};
// End of reference cases hrsyhprwks.

// Reference cases, generated: set qjgjszvktw, 7 cases. Do not edit by hand.
enum ProgressLookupBuffer : int8_t { progress_lookup_bar, progress_lookup_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressLookupRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressLookupCase {
    const char* name{};
    ProgressLookupRef self{};
    ProgressLookupRef text{};
    int32_t bar_count{};
    uint8_t label_chars[12]{};
    int32_t result{};
};

inline constexpr ProgressLookupCase progress_lookup_cases[] = {
    {"Disabled",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     4,
     {68u, 105u, 115u, 97u, 98u, 108u, 101u, 100u, 0u, 0u, 0u, 0u},
     0},
    {"Left Side",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     4,
     {76u, 101u, 102u, 116u, 32u, 83u, 105u, 100u, 101u, 0u, 0u, 0u},
     1},
    {"Center",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     4,
     {67u, 101u, 110u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u},
     2},
    {"Right Side",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     4,
     {82u, 105u, 103u, 104u, 116u, 32u, 83u, 105u, 100u, 101u, 0u, 0u},
     3},
    {"center",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     4,
     {99u, 101u, 110u, 116u, 101u, 114u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"null",
     {progress_lookup_bar, 0},
     {-1, 0},
     4,
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     -1},
    {"Right Side",
     {progress_lookup_bar, 0},
     {progress_lookup_label, 0},
     3,
     {82u, 105u, 103u, 104u, 116u, 32u, 83u, 105u, 100u, 101u, 0u, 0u},
     -1},
};
// End of reference cases qjgjszvktw.

// Reference cases, generated: set gqvykkgtnn, 7 cases. Do not edit by hand.
enum ProgressLabelBuffer : int8_t { progress_label_bar };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ProgressLabelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ProgressLabelCase {
    const char* name{};
    ProgressLabelRef self{};
    int32_t index{};
    int32_t bar_count{};
    ProgressLabelRef result{};
};

inline constexpr ProgressLabelCase progress_label_cases[] = {
    {"state -1", {progress_label_bar, 0}, -1, 4, {-1, 0}},
    {"state 0", {progress_label_bar, 0}, 0, 4, {-3, 0}},
    {"state 1", {progress_label_bar, 0}, 1, 4, {-3, 0}},
    {"state 2", {progress_label_bar, 0}, 2, 4, {-3, 0}},
    {"state 3", {progress_label_bar, 0}, 3, 4, {-3, 0}},
    {"state 4", {progress_label_bar, 0}, 4, 4, {-1, 0}},
    {"short", {progress_label_bar, 0}, 3, 3, {-1, 0}},
};
// End of reference cases gqvykkgtnn.

// Reference cases, generated: set mnwrhxqkpt, 2 cases. Do not edit by hand.
enum DesktopExtentBuffer : int8_t {
    desktop_extent_desk,
    desktop_extent_slots,
    desktop_extent_window,
    desktop_extent_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DesktopExtentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DesktopExtentCase {
    const char* name{};
    DesktopExtentRef self{};
    int32_t width{};
    int32_t height{};
    DesktopExtentRef desk_begin{};
    DesktopExtentRef desk_end{};
    DesktopExtentRef slots_slot{};
    DesktopExtentRef window_calls{};
    /// Index into desktop_extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into desktop_extent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DesktopExtentCase desktop_extent_cases[] = {
    {"resize",
     {desktop_extent_desk, 0},
     800,
     600,
     {desktop_extent_slots, 0},
     {desktop_extent_slots, 4},
     {desktop_extent_window, 0},
     {desktop_extent_table, 0},
     0,
     4,
     0,
     1},
    {"empty", {desktop_extent_desk, 0}, 0, -1, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, 4, 4, 1, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DesktopExtentChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DesktopExtentChange desktop_extent_changes[] = {
    {desktop_extent_desk, 8, 0x20},
    {desktop_extent_desk, 9, 0x03},
    {desktop_extent_desk, 12, 0x58},
    {desktop_extent_desk, 13, 0x02},
    {desktop_extent_desk, 12, 0xff},
    {desktop_extent_desk, 13, 0xff},
    {desktop_extent_desk, 14, 0xff},
    {desktop_extent_desk, 15, 0xff},
};

enum DesktopExtentCalled : uint8_t { desktop_extent_calls_tick };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DesktopExtentCall {
    DesktopExtentCalled called{};
    uint8_t argument_count{};
    DesktopExtentRef arguments[1]{};
    DesktopExtentRef result{};
};

inline constexpr DesktopExtentCall desktop_extent_calls[] = {
    {desktop_extent_calls_tick, 1, {{desktop_extent_window, 0}}, {-1, 0}},
};
// End of reference cases mnwrhxqkpt.

void check_progress_names() {
    const ToolkitAccess access({}, {});
    KingdomsProgress bar{};
    for (const auto& item : progress_class_cases) {
        const char* name =
            item.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(item.label_chars);
        OA_CHECK(progress_class_name_is(name) == (item.result != 0));
    }
    for (const auto& item : progress_lookup_cases) {
        bar.window.state_count = item.bar_count;
        const char* name =
            item.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(item.label_chars);
        OA_CHECK(progress_state_index_for_name(bar, name, access) == item.result);
    }
    for (const auto& item : progress_label_cases) {
        bar.window.state_count = item.bar_count;
        const char* name = progress_state_name(bar, item.index, access);
        OA_CHECK((name != nullptr) == (item.result.buffer == -3));
        if (name && item.result.buffer == -3) {
            const auto& lookup = progress_lookup_cases[item.index];
            OA_CHECK(lookup.result == item.index);
            OA_CHECK(std::strcmp(name, reinterpret_cast<const char*>(lookup.label_chars)) == 0);
        }
    }
}

void check_desktop_extent() {
    for (const auto& item : desktop_extent_cases) {
        KingdomsUiBlock desk{};
        KingdomsWindow window{};
        Replay live;
        live.add_pointer(desktop_extent_desk, &desk, sizeof desk);
        live.add_pointer(desktop_extent_window, &window, sizeof window);
        oa_ref32 slot = object_token(live, item.slots_slot);
        live.add_pointer(desktop_extent_slots, &slot, sizeof slot);
        desk.begin = object_token(live, item.desk_begin);
        desk.end = desk.begin + static_cast<oa_ref32>(item.desk_end.offset);
        desk.cap = desk.end;
        const auto initial = desk;
        ToolkitStore store{};
        store.context = &live;
        store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& replay = *static_cast<Replay*>(context);
            for (int i = 0; i < replay.id_count; ++i) {
                auto& id = replay.ids[i];
                if (id.token == ref) {
                    return const_cast<uint8_t*>(id.pointer);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        store.reference_of = [](void* context, const void* ptr) {
            auto& replay = *static_cast<Replay*>(context);
            return replay.token(replay.buffer_holding(ptr));
        };
        ToolkitHooks hooks{};
        hooks.context = &live;
        hooks.tick = [](void* context, oa_ref32 ref) {
            static_cast<Replay*>(context)->take(Role::tick, {as_number(ref)});
        };
        live.role[static_cast<int>(Role::tick)] = desktop_extent_calls_tick;
        load_calls(live, desktop_extent_calls, item.first_call, item.call_count);
        const ToolkitAccess access(store, hooks, live.token(desktop_extent_desk));
        access.gui_set_top_and_width(item.width, item.height);
        expect_memory(
            &desk,
            &initial,
            sizeof desk,
            desktop_extent_changes,
            item.first_change,
            item.change_count,
            desktop_extent_desk,
            false
        );
        finish(live);
    }
}

void check_property_names() {
    for (const PropertyNameCase& item : property_name_cases) {
        OA_CHECK(item.result.buffer == -3);
        OA_CHECK(item.result.offset == 0);
        OA_CHECK(std::strcmp(property_name(item.index), item.name) == 0);
    }
}

// Reference cases, generated: set pjghkmywvm, 8 cases. Do not edit by hand.
enum MaskAmountBuffer : int8_t { mask_amount_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MaskAmountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MaskAmountCase {
    const char* name{};
    MaskAmountRef self{};
    int32_t amount{};
    int32_t widget_prior{};
    int32_t widget_limit{};
    /// Index into mask_amount_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MaskAmountCase mask_amount_cases[] = {
    {"-1 of 57", {mask_amount_widget, 0}, -1, 12, 57, 0, 0},
    {"0 of 57", {mask_amount_widget, 0}, 0, 12, 57, 0, 1},
    {"1 of 57", {mask_amount_widget, 0}, 1, 12, 57, 1, 1},
    {"41 of 57", {mask_amount_widget, 0}, 41, 12, 57, 2, 1},
    {"57 of 57", {mask_amount_widget, 0}, 57, 12, 57, 3, 1},
    {"58 of 57", {mask_amount_widget, 0}, 58, 12, 57, 4, 0},
    {"0 of 0", {mask_amount_widget, 0}, 0, 12, 0, 4, 1},
    {"0 of -1", {mask_amount_widget, 0}, 0, 12, -1, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MaskAmountChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MaskAmountChange mask_amount_changes[] = {
    {mask_amount_widget, 121, 0x00},
    {mask_amount_widget, 121, 0x01},
    {mask_amount_widget, 121, 0x29},
    {mask_amount_widget, 121, 0x39},
    {mask_amount_widget, 121, 0x00},
};
// End of reference cases pjghkmywvm.

void check_progress_value() {
    for (const auto& item : mask_amount_cases) {
        KingdomsProgress bar{};
        bar.range = item.widget_limit;
        bar.value = item.widget_prior;
        const auto initial = bar;
        progress_set_value(bar, item.amount);
        expect_memory(
            &bar,
            &initial,
            sizeof bar,
            mask_amount_changes,
            item.first_change,
            item.change_count,
            mask_amount_widget,
            false
        );
    }
}

void check_progress_construct() {
    for (const ProgressConstructCase& item : progress_construct_cases) {
        KingdomsProgress progress{};
        std::memset(&progress, 0xa5, sizeof progress);
        progress.window.frame_begin = 0;
        progress.window.text_begin = 0;
        progress.window.sound_begin = 0;
        progress.window.state_count = 0;
        KingdomsProgress initial = progress;
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(progress_construct_progress, &progress, sizeof progress);
        replay.role[static_cast<int>(Role::gadget_construct)] =
            progress_construct_calls_gadget_construct;
        replay.role[static_cast<int>(Role::set_state_count)] =
            progress_construct_calls_set_state_count;
        replay.role[static_cast<int>(Role::set_state)] = progress_construct_calls_set_state;
        load_calls(replay, progress_construct_calls, item.first_call, item.call_count);

        // The recorder stubbed the two state setters. Run both for real
        // and check the stored values against their recorded arguments.
        struct Rows {
            uint8_t bytes[48]{};
            oa_ref32 used{};
        } rows;

        auto services = bind(replay);
        services.store.context = &rows;
        services.store.allocate = [](void* context, uint32_t size) -> oa_ref32 {
            auto& storage = *static_cast<Rows*>(context);
            if (size > sizeof storage.bytes - storage.used) {
                return 0;
            }
            const oa_ref32 block = storage.used + 1;
            storage.used += size;
            return block;
        };
        services.store.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& storage = *static_cast<Rows*>(context);
            return ref && ref <= storage.used ? &storage.bytes[ref - 1] : nullptr;
        };
        OA_CHECK(&progress_construct(progress, services, {}) == &progress);
        replay.take(
            Role::set_state_count, {as_pointer(&progress), as_number(progress.window.state_count)}
        );
        replay.take(
            Role::set_state, {as_pointer(&progress), as_number(progress.window.state_index)}
        );
        // The test store allocates three contiguous rows starting at 1.
        initial.window.frame_begin = 1;
        initial.window.frame_end = 17;
        initial.window.frame_cap = 17;
        initial.window.text_begin = 17;
        initial.window.text_end = 33;
        initial.window.text_cap = 33;
        initial.window.sound_begin = 33;
        initial.window.sound_end = 49;
        initial.window.sound_cap = 49;
        initial.window.state_count = static_cast<int32_t>(replay.steps[1].args[1].offset);
        initial.window.state_index = static_cast<int32_t>(replay.steps[2].args[1].offset);
        expect_memory(
            &progress,
            &initial,
            sizeof progress,
            progress_construct_changes,
            item.first_change,
            item.change_count,
            progress_construct_progress,
            true
        );
        finish(replay);
    }
}

void check_progress_load() {
    for (const auto& item : progress_input_cases) {
        KingdomsProgress progress{};
        std::memset(&progress, 0xa5, sizeof progress);
        const auto initial = progress;
        std::stringstream stream;
        const uint32_t base = item.first_call + item.call_count - 1;
        for (uint32_t i = item.first_call; i < base; ++i) {
            const auto& call = progress_input_calls[i];
            stream << (call.called == progress_input_calls_read_int ? item.stream_number
                                                                    : item.stream_direction)
                   << ' ';
        }
        stream << "gadget";
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(progress_input_progress, &progress, sizeof progress);
        replay.add_pointer(progress_input_stream, static_cast<std::istream*>(&stream), 1);
        replay.role[static_cast<int>(Role::load_gadget)] = progress_input_calls_load_gadget;
        load_calls(replay, progress_input_calls, base, 1);
        OA_CHECK(&progress_load(progress, stream, bind(replay)) == &progress);
        expect_memory(
            &progress,
            &initial,
            sizeof progress,
            progress_input_changes,
            item.first_change,
            item.change_count,
            progress_input_progress,
            false
        );
        OA_CHECK(stream.fail() == (item.stream_direction == 2));
        stream.clear();
        std::string rest;
        stream >> rest;
        OA_CHECK(rest == "gadget");
        finish(replay);
    }
}

void check_group_load() {
    for (const auto& item : group_load_cases) {
        KingdomsGroupBox box{};
        std::memset(&box, 0xa5, sizeof box);
        const auto initial = box;
        std::stringstream stream{"1 \npanel"};
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(group_load_box, &box, sizeof box);
        replay.add_pointer(group_load_stream, static_cast<std::istream*>(&stream), 1);
        replay.role[static_cast<int>(Role::load_panel)] = group_load_calls_load_panel;
        replay.role[static_cast<int>(Role::clear_brush)] = group_load_calls_clear_brush;
        load_calls(replay, group_load_calls, item.first_call + 1, item.call_count - 1);
        OA_CHECK(&group_box_load(box, stream, bind(replay)) == &box);
        OA_CHECK(std::memcmp(&box, &initial, sizeof box) == 0);
        std::string rest;
        stream >> rest;
        OA_CHECK(rest == "panel");
        finish(replay);
    }
}

struct LineBuffer : std::stringbuf {
    int flushes{};
    int result{};
    std::string flushed;

    int sync() override {
        ++flushes;
        flushed = str();
        return result;
    }
};

struct LineCheck {
    LineBuffer buffer{};
    std::ostream out{&buffer};
    std::string expected;
    int flushes{};
    std::ios::iostate expected_state{std::ios::goodbit};
    int base_writes{};

    void start_failed() {
        out.width(8);
        out.setstate(std::ios::failbit);
        expected.clear();
        expected_state = std::ios::failbit | std::ios::badbit;
    }

    void base(std::ostream& stream) {
        ++base_writes;
        OA_CHECK(&stream == &out);
        OA_CHECK(buffer.flushes == flushes);
        OA_CHECK(buffer.str() == expected);
        OA_CHECK(buffer.flushed == expected);
        OA_CHECK(stream.rdstate() == expected_state);
        OA_CHECK(stream.width() == 0);
    }
};

template <class Call>
void check_flush(LineCheck& line, const Call& call, int sync, int report) {
    if (call.called == sync) {
        ++line.flushes;
        line.buffer.result = static_cast<int32_t>(call.result.offset);
    } else if (call.called == report && (call.arguments[1].offset & 4) != 0) {
        line.expected_state = std::ios::badbit;
    }
}

void check_progress_write() {
    for (const auto& item : progress_line_cases) {
        KingdomsProgress progress{};
        progress.value = item.progress_value;
        progress.block_after_value = item.progress_block_after_value;
        progress.range = item.progress_range;
        progress.reverse = item.progress_reverse;
        const auto initial = progress;
        LineCheck line;
        for (uint32_t i = item.first_call; i < item.first_call + item.call_count; ++i) {
            const auto& call = progress_line_calls[i];
            if (call.called == progress_line_calls_write_number) {
                line.expected += std::to_string(static_cast<int32_t>(call.arguments[1].offset));
            } else if (call.called == progress_line_calls_put) {
                const auto& digit = progress_line_changes[item.first_change];
                OA_CHECK(static_cast<uint8_t>(call.arguments[1].offset) == digit.value);
                line.expected += static_cast<char>(digit.value);
            } else if (
                call.called == progress_line_calls_write_filled ||
                call.called == progress_line_calls_write_byte
            ) {
                line.expected += static_cast<char>(call.arguments[1].offset);
            }
            check_flush(
                line, call, progress_line_calls_sync_buffer, progress_line_calls_report_stream
            );
        }
        if (item.stream_state != 0) {
            line.start_failed();
        }
        ProgressGroupServices services{};
        services.context = &line;
        services.write_gadget = [](void* context, KingdomsProgress&, std::ostream& out) {
            static_cast<LineCheck*>(context)->base(out);
        };
        progress_write(progress, line.out, services);
        OA_CHECK(line.base_writes == 1);
        OA_CHECK(std::memcmp(&progress, &initial, sizeof progress) == 0);
    }
}

void check_group_write() {
    for (const auto& item : group_line_cases) {
        KingdomsGroupBox box{};
        const auto initial = box;
        LineCheck line;
        for (uint32_t i = item.first_call; i < item.first_call + item.call_count; ++i) {
            const auto& call = group_line_calls[i];
            if (call.called == group_line_calls_write_number) {
                line.expected += std::to_string(call.arguments[1].offset);
            } else if (
                call.called == group_line_calls_write_filled ||
                call.called == group_line_calls_write_byte
            ) {
                line.expected += static_cast<char>(call.arguments[1].offset);
            }
            check_flush(line, call, group_line_calls_sync_buffer, group_line_calls_report_stream);
        }
        if (item.stream_state != 0) {
            line.start_failed();
        }
        ProgressGroupServices services{};
        services.context = &line;
        services.write_panel = [](void* context, KingdomsGroupBox&, std::ostream& out) {
            static_cast<LineCheck*>(context)->base(out);
        };
        group_box_write(box, line.out, services);
        OA_CHECK(line.base_writes == 1);
        OA_CHECK(std::memcmp(&box, &initial, sizeof box) == 0);
    }
}

void check_widget_text() {
    const auto& item = progress_line_cases[0];
    KingdomsProgress progress{};
    progress.value = item.progress_value;
    progress.block_after_value = item.progress_block_after_value;
    progress.range = item.progress_range;
    progress.reverse = item.progress_reverse;
    KingdomsGroupBox box{};
    std::stringstream stream;
    ProgressGroupServices services{};
    services.write_gadget = [](void*, KingdomsProgress&, std::ostream& out) { out << "gadget "; };
    services.write_panel = [](void*, KingdomsGroupBox&, std::ostream& out) { out << "panel"; };
    progress_write(progress, stream, services);
    group_box_write(box, stream, services);
    OA_CHECK(stream.str() == "2 7 -3 140 1 \ngadget 1 \npanel");
    services.load_gadget = [](void*, KingdomsProgress&, std::istream& in) {
        std::string tag;
        in >> tag;
        OA_CHECK(tag == "gadget");
    };
    KingdomsProgress loaded{};
    progress_load(loaded, stream, services);
    OA_CHECK(loaded.value == 7);
    OA_CHECK(loaded.block_after_value == -3);
    OA_CHECK(loaded.range == 140);
    OA_CHECK(loaded.reverse == 1);
}

struct GroupWindows {
    KingdomsWindow records[6]{};
    oa_ref32 slots[4]{};
    Replay replay;

    ToolkitStore store() {
        ToolkitStore result{};
        result.context = this;
        result.bytes = [](void* context, oa_ref32 ref) -> uint8_t* {
            auto& self = *static_cast<GroupWindows*>(context);
            if (ref >= k_list_base && ref < k_list_base + sizeof self.slots) {
                return reinterpret_cast<uint8_t*>(self.slots) + (ref - k_list_base);
            }
            for (int8_t i = 0; i < 6; ++i) {
                if (self.replay.token(i) == ref) {
                    return reinterpret_cast<uint8_t*>(&self.records[i]);
                }
            }
            OA_CHECK(false);
            return nullptr;
        };
        result.reference_of = [](void* context, const void* pointer) -> oa_ref32 {
            auto& self = *static_cast<GroupWindows*>(context);
            for (int8_t i = 0; i < 6; ++i) {
                if (&self.records[i] == pointer) {
                    return self.replay.token(i);
                }
            }
            OA_CHECK(false);
            return 0;
        };
        return result;
    }
};

void check_group_routing() {
    for (const auto& item : group_class_cases) {
        const char* text =
            item.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(item.label_chars);
        OA_CHECK(group_box_class_name_is(text) == (item.result != 0));
    }
    for (const auto& item : group_forward_cases) {
        GroupWindows owner;
        auto& replay = owner.replay;
        replay.case_name = item.name;
        WindowNotify note{};
        replay.add_pointer(group_forward_note, &note, sizeof note);
        auto& box = owner.records[group_forward_box];
        box.parent = object_token(replay, item.box_parent);
        replay.role[static_cast<int>(Role::notify)] = group_forward_calls_notify;
        load_calls(replay, group_forward_calls, item.first_call, item.call_count);
        ToolkitHooks hooks{};
        hooks.context = &replay;
        hooks.notify = [](void* context, oa_ref32 window, const WindowNotify* event) {
            static_cast<Replay*>(context)->take(
                Role::notify, {as_number(window), as_pointer(event)}
            );
        };
        const auto store = owner.store();
        const ToolkitAccess access(store, hooks);
        group_box_forward_message(box, item.event.buffer < 0 ? nullptr : &note, access);
        finish(replay);
    }
    for (const auto& item : group_cycle_cases) {
        GroupWindows owner;
        auto& replay = owner.replay;
        replay.case_name = item.name;
        auto& box = owner.records[group_cycle_box];
        box.parent = object_token(replay, item.box_parent);
        box.children_begin = list_address(item.box_begin);
        box.children_end = list_address(item.box_end);
        for (size_t i = 0; i < std::size(owner.slots); ++i) {
            owner.slots[i] = object_token(replay, item.slots_children[i]);
        }
        replay.role[static_cast<int>(Role::focus)] = group_cycle_calls_focus;
        load_calls(replay, group_cycle_calls, item.first_call, item.call_count);
        ToolkitHooks hooks{};
        hooks.context = &replay;
        hooks.focus_target = [](void* context, oa_ref32 window, oa_ref32 from, bool backwards) {
            auto& live = *static_cast<Replay*>(context);
            const Step& step =
                live.take(Role::focus, {as_number(window), as_number(from), as_number(backwards)});
            return object_token(live, step.result);
        };
        const auto store = owner.store();
        const ToolkitAccess access(store, hooks);
        auto* from = access.resolve<KingdomsWindow>(object_token(replay, item.origin));
        auto* target = group_box_cycle_focus(box, from, item.backwards != 0, access);
        OA_CHECK(access.reference(target) == object_token(replay, item.result));
        finish(replay);
    }
}

void check_group_draw() {
    for (const GroupDrawCase& item : group_draw_cases) {
        KingdomsGroupBox box{};
        std::memset(&box, 0xa5, sizeof box);
        box.left = item.box_left;
        box.top = item.box_top;
        box.width = item.box_width;
        box.height = item.box_height;
        box.brush_id = item.box_brush;
        box.font_id = item.box_font;
        box.state_index = item.box_state;
        int32_t frames[2] = {item.frames_a, item.frames_b};
        int32_t texts[2] = {item.texts_a, item.texts_b};
        box.frame_begin = k_frame_base + static_cast<oa_ref32>(item.box_frames.offset);
        box.text_begin = k_text_base + static_cast<oa_ref32>(item.box_texts.offset);
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(group_draw_box, &box, sizeof box);
        replay.add_range(k_frame_base, frames, sizeof frames);
        replay.add_range(k_text_base, texts, sizeof texts);
        replay.role[static_cast<int>(Role::shown)] = group_draw_calls_shown;
        replay.role[static_cast<int>(Role::draw_image)] = group_draw_calls_draw_image;
        replay.role[static_cast<int>(Role::fill_rect)] = group_draw_calls_fill_rect;
        replay.role[static_cast<int>(Role::draw_text)] = group_draw_calls_draw_text;
        replay.role[static_cast<int>(Role::draw_children)] = group_draw_calls_draw_children;
        replay.role[static_cast<int>(Role::plain_draw)] = group_draw_calls_plain_draw;
        load_calls(replay, group_draw_calls, item.first_call, item.call_count);
        // Real ancestor walk, using the recorded visibility as the root flag.
        const Step& shown = replay.take(Role::shown, {as_pointer(&box)});
        box.parent = 0;
        box.enabled = static_cast<uint8_t>(scripted_int(shown));
        group_box_draw(box, bind(replay));
        // The shared plain draw is a constant return with no observable effects.
        replay.take(Role::plain_draw, {as_pointer(&box)});
        finish(replay);
    }
}

template <class Ref>
void store_child(Replay& replay, oa_ref32* slot, Ref ref) {
    *slot = object_token(replay, ref);
}

template <class Case>
void prepare_children(Replay& replay, KingdomsGroupBox& box, oa_ref32* slots, const Case& item) {
    std::memset(slots, 0, sizeof(oa_ref32) * 4);
    store_child(replay, &slots[0], item.slots_s0);
    store_child(replay, &slots[1], item.slots_s1);
    store_child(replay, &slots[2], item.slots_s2);
    replay.add_range(k_list_base, slots, sizeof(oa_ref32) * 4);
    box.children_begin = list_address(item.box_children_begin);
    box.children_end = list_address(item.box_children_end);
    replay.add_pointer(item.self.buffer, &box, sizeof box);
}

void check_group_hit() {
    for (const GroupHitCase& item : group_hit_cases) {
        KingdomsGroupBox box{};
        std::memset(&box, 0xa5, sizeof box);
        oa_ref32 slots[4];
        Replay replay;
        replay.case_name = item.name;
        prepare_children(replay, box, slots, item);
        replay.role[static_cast<int>(Role::shown)] = group_hit_calls_shown;
        replay.role[static_cast<int>(Role::contains)] = group_hit_calls_contains;
        replay.role[static_cast<int>(Role::child_hit)] = group_hit_calls_child_hit;
        load_calls(replay, group_hit_calls, item.first_call, item.call_count);
        // Real ancestor walk, using the recorded visibility as the root flag.
        const Step& shown = replay.take(Role::shown, {as_pointer(&box)});
        box.parent = 0;
        box.enabled = static_cast<uint8_t>(scripted_int(shown));
        OA_CHECK(
            group_box_hit_test_children(box, item.x, item.y, bind(replay)) ==
            object_token(replay, item.result)
        );
        finish(replay);
    }
}

void check_group_child_at() {
    for (const GroupChildAtCase& item : group_child_at_cases) {
        KingdomsGroupBox box{};
        std::memset(&box, 0xa5, sizeof box);
        oa_ref32 slots[4];
        Replay replay;
        replay.case_name = item.name;
        prepare_children(replay, box, slots, item);
        replay.role[static_cast<int>(Role::contains)] = group_child_at_calls_contains;
        replay.role[static_cast<int>(Role::child_at)] = group_child_at_calls_child_at;
        load_calls(replay, group_child_at_calls, item.first_call, item.call_count);
        OA_CHECK(
            group_box_child_at_point(box, item.x, item.y, bind(replay)) ==
            object_token(replay, item.result)
        );
        finish(replay);
    }
}

void check_destroy() {
    for (const DestroyChildrenCase& item : destroy_children_cases) {
        KingdomsUiBlock desktop{};
        std::memset(&desktop, 0xa5, sizeof desktop);
        oa_ref32 slots[4] = {};
        Replay replay;
        replay.case_name = item.name;
        replay.desktop = &desktop;
        replay.add_pointer(destroy_children_desktop, &desktop, sizeof desktop);
        slots[0] = object_token(replay, item.slots_s0);
        replay.add_range(k_list_base, slots, sizeof slots);
        desktop.begin = list_address(item.desktop_windows_begin);
        desktop.end = list_address(item.desktop_windows_end);
        desktop.cap = list_address(item.desktop_windows_cap);
        replay.role[static_cast<int>(Role::detach)] = destroy_children_calls_detach;
        replay.role[static_cast<int>(Role::destroy_window)] = destroy_children_calls_destroy_window;
        replay.role[static_cast<int>(Role::release_list)] = destroy_children_calls_release_list;
        replay.add_pointer(destroy_children_slots, slots, sizeof slots);
        auto* list = replay.find(destroy_children_slots);
        list->token = k_list_base;
        list->has_token = true;
        load_calls(replay, destroy_children_calls, item.first_call, item.call_count);
        destroy_child_windows(desktop, bind(replay));
        OA_CHECK(desktop.begin == 0);
        OA_CHECK(desktop.end == 0);
        OA_CHECK(desktop.cap == 0);
        for (uint32_t i = 0; i < item.change_count; ++i) {
            const DestroyChildrenChange& change = destroy_children_changes[item.first_change + i];
            OA_CHECK(change.buffer == destroy_children_desktop);
            OA_CHECK(change.value == 0);
            OA_CHECK(change.offset >= 32 && change.offset < 44);
        }
        finish(replay);
    }
}

void check_raise() {
    for (const RaiseWindowCase& item : raise_window_cases) {
        KingdomsUiBlock desktop{};
        std::memset(&desktop, 0xa5, sizeof desktop);
        uint32_t slots[4] = {item.slots_s0, item.slots_s1, item.slots_s2, 0};
        uint8_t initial_slots[sizeof slots];
        std::memcpy(initial_slots, slots, sizeof slots);
        uint8_t initial_desktop[sizeof desktop];
        desktop.begin = list_address(item.desktop_windows_begin);
        desktop.end = list_address(item.desktop_windows_end);
        desktop.cap = list_address(item.desktop_windows_cap);
        std::memcpy(initial_desktop, &desktop, sizeof desktop);
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(raise_window_desktop, &desktop, sizeof desktop);
        replay.add_range(k_list_base, slots, sizeof slots);
        raise_window(desktop, item.window, bind(replay));
        OA_CHECK(std::memcmp(&desktop, initial_desktop, sizeof desktop) == 0);
        expect_memory(
            slots,
            initial_slots,
            sizeof slots,
            raise_window_changes,
            item.first_change,
            item.change_count,
            raise_window_slots,
            false
        );
    }
}

void check_find() {
    for (const FindWindowCase& item : find_window_cases) {
        KingdomsUiBlock desktop{};
        std::memset(&desktop, 0xa5, sizeof desktop);
        oa_ref32 slots[4] = {};
        Replay replay;
        replay.case_name = item.name;
        replay.add_pointer(find_window_desktop, &desktop, sizeof desktop);
        slots[0] = object_token(replay, item.slots_s0);
        slots[1] = object_token(replay, item.slots_s1);
        replay.add_range(k_list_base, slots, sizeof slots);
        desktop.begin = list_address(item.desktop_windows_begin);
        desktop.end = list_address(item.desktop_windows_end);
        desktop.cap = list_address(item.desktop_windows_cap);
        const oa_ref32 title = object_token(replay, item.title);
        const oa_ref32 group = object_token(replay, item.group);
        replay.role[static_cast<int>(Role::is_named)] = find_window_calls_is_named;
        replay.role[static_cast<int>(Role::is_class)] = find_window_calls_is_class;
        replay.role[static_cast<int>(Role::find_child)] = find_window_calls_find_child;
        load_calls(replay, find_window_calls, item.first_call, item.call_count);
        OA_CHECK(
            find_window_by_name(desktop, title, group, bind(replay)) ==
            object_token(replay, item.result)
        );
        finish(replay);
    }
}

} // namespace

void check_progress_group() {
    OA_CHECK(not_implemented_progress_group().empty());
    check_progress_names();
    check_desktop_extent();
    check_property_names();
    check_progress_value();
    check_progress_construct();
    check_progress_load();
    check_group_load();
    check_progress_write();
    check_group_write();
    check_widget_text();
    check_group_routing();
    check_group_draw();
    check_group_hit();
    check_group_child_at();
    check_destroy();
    check_raise();
    check_find();
}
