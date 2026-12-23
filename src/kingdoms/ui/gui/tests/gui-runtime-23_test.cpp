// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Grid, dock, page and frame routines, checked against cases recorded from the
// Kingdoms program. Each case's buffers become blocks of a small store of
// 32-bit references; the calls it made to other routines become the order in
// which the hooks must be asked and what each answers; a save's recorded calls
// become the text it must write.
#include "oa/kingdoms/ui/gui/grid_page.hpp"
#include "oa/kingdoms/ui/gui/toolkit_access.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;

namespace {

// ===========================================================================
// Recorded cases
// clang-format off
// Reference cases, generated: set rpkrjkkmjv, 5 cases. Do not edit by hand.
enum ReplaceFrameBuffer : int8_t { replace_frame_box, replace_frame_path_a, replace_frame_path_b, replace_frame_empty };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceFrameRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReplaceFrameCase {
    const char* name{};
    ReplaceFrameRef grid{};
    ReplaceFrameRef first{};
    ReplaceFrameRef second{};
    int32_t box_frame{};
    /// Index into replace_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReplaceFrameCase replace_frame_cases[] = {
    {"clear a live id", {replace_frame_box, 0}, {-1, 0}, {-1, 0}, 5, 0, 4, 0, 2},
    {"empty first path", {replace_frame_box, 0}, {replace_frame_empty, 0}, {replace_frame_path_b, 0}, -1, 4, 0, 2, 1},
    {"one path", {replace_frame_box, 0}, {replace_frame_path_a, 0}, {-1, 0}, -1, 4, 4, 3, 2},
    {"two paths", {replace_frame_box, 0}, {replace_frame_path_a, 0}, {replace_frame_path_b, 0}, 3, 8, 1, 5, 3},
    {"picture 0 is released", {replace_frame_box, 0}, {replace_frame_path_a, 0}, {-1, 0}, 0, 9, 1, 8, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReplaceFrameChange replace_frame_changes[] = {
    {replace_frame_box, 157, 0xff},
    {replace_frame_box, 158, 0xff},
    {replace_frame_box, 159, 0xff},
    {replace_frame_box, 160, 0xff},
    {replace_frame_box, 157, 0x29},
    {replace_frame_box, 158, 0x00},
    {replace_frame_box, 159, 0x00},
    {replace_frame_box, 160, 0x00},
    {replace_frame_box, 157, 0x2a},
    {replace_frame_box, 157, 0x29},
};
enum ReplaceFrameCalled : uint8_t { replace_frame_calls_release_frame, replace_frame_calls_load_one, replace_frame_calls_load_indexed, replace_frame_calls_note_grid };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceFrameCall {
    ReplaceFrameCalled called{};
    uint8_t argument_count{};
    ReplaceFrameRef arguments[4]{};
    ReplaceFrameRef result{};
};
inline constexpr ReplaceFrameCall replace_frame_calls[] = {
    {replace_frame_calls_release_frame, 1, {{-1, 5}}, {-1, 0}},
    {replace_frame_calls_note_grid, 1, {{replace_frame_box, 0}}, {-1, 0}},
    {replace_frame_calls_note_grid, 1, {{replace_frame_box, 0}}, {-1, 0}},
    {replace_frame_calls_load_one, 2, {{replace_frame_path_a, 0}, {-1, 9}}, {-1, 41}},
    {replace_frame_calls_note_grid, 1, {{replace_frame_box, 0}}, {-1, 0}},
    {replace_frame_calls_release_frame, 1, {{-1, 3}}, {-1, 0}},
    {replace_frame_calls_load_indexed, 4, {{replace_frame_path_a, 0}, {replace_frame_path_b, 0}, {-1, 0}, {-1, 9}}, {-1, 42}},
    {replace_frame_calls_note_grid, 1, {{replace_frame_box, 0}}, {-1, 0}},
    {replace_frame_calls_release_frame, 1, {{-1, 0}}, {-1, 0}},
    {replace_frame_calls_load_one, 2, {{replace_frame_path_a, 0}, {-1, 9}}, {-1, 41}},
    {replace_frame_calls_note_grid, 1, {{replace_frame_box, 0}}, {-1, 0}},
};
// End of reference cases rpkrjkkmjv.
// Reference cases, generated: set hqxzkqwtqv, 6 cases. Do not edit by hand.
enum ReplaceChildBuffer : int8_t { replace_child_box, replace_child_kids, replace_child_child, replace_child_label };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceChildRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReplaceChildCase {
    const char* name{};
    ReplaceChildRef grid{};
    int32_t index{};
    ReplaceChildRef sound_name{};
    ReplaceChildRef box_children_begin{};
    ReplaceChildRef box_children_end{};
    int32_t box_sound_first{};
    int32_t box_sound_second{};
    int32_t box_sound_third{};
    ReplaceChildRef kids_entries[4]{};
    /// Index into replace_child_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_child_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReplaceChildCase replace_child_cases[] = {
    {"index too high", {replace_child_box, 0}, 3, {-1, 0}, {-1, 0}, {-1, 0}, 8, 0, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, 0, 0, 0},
    {"index negative", {replace_child_box, 0}, -1, {-1, 0}, {-1, 0}, {-1, 0}, 8, 0, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, 0, 0, 0},
    {"clear the first sound", {replace_child_box, 0}, 0, {-1, 0}, {-1, 0}, {-1, 0}, 8, 0, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0, 4, 0, 1},
    {"second sound and one child", {replace_child_box, 0}, 1, {replace_child_label, 0}, {replace_child_kids, 0}, {replace_child_kids, 4}, 0, -1, 0, {{replace_child_child, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 4, 4, 1, 2},
    {"skip a null child", {replace_child_box, 0}, 2, {replace_child_label, 0}, {replace_child_kids, 0}, {replace_child_kids, 8}, 0, 0, -1, {{-1, 0}, {replace_child_child, 0}, {-1, 0}, {-1, 0}}, 8, 4, 3, 2},
    {"sound 0 is released", {replace_child_box, 0}, 0, {-1, 0}, {-1, 0}, {-1, 0}, 0, 0, 0, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 12, 4, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceChildChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReplaceChildChange replace_child_changes[] = {
    {replace_child_box, 161, 0xff},
    {replace_child_box, 162, 0xff},
    {replace_child_box, 163, 0xff},
    {replace_child_box, 164, 0xff},
    {replace_child_box, 165, 0x0f},
    {replace_child_box, 166, 0x00},
    {replace_child_box, 167, 0x00},
    {replace_child_box, 168, 0x00},
    {replace_child_box, 169, 0x0f},
    {replace_child_box, 170, 0x00},
    {replace_child_box, 171, 0x00},
    {replace_child_box, 172, 0x00},
    {replace_child_box, 161, 0xff},
    {replace_child_box, 162, 0xff},
    {replace_child_box, 163, 0xff},
    {replace_child_box, 164, 0xff},
};
enum ReplaceChildCalled : uint8_t { replace_child_calls_release_sound, replace_child_calls_load_sound, replace_child_calls_set_child_sample };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceChildCall {
    ReplaceChildCalled called{};
    uint8_t argument_count{};
    ReplaceChildRef arguments[3]{};
    ReplaceChildRef result{};
};
inline constexpr ReplaceChildCall replace_child_calls[] = {
    {replace_child_calls_release_sound, 1, {{-1, 8}}, {-1, 0}},
    {replace_child_calls_load_sound, 1, {{replace_child_label, 0}}, {-1, 15}},
    {replace_child_calls_set_child_sample, 3, {{replace_child_child, 0}, {-1, 1}, {replace_child_label, 0}}, {-1, 0}},
    {replace_child_calls_load_sound, 1, {{replace_child_label, 0}}, {-1, 15}},
    {replace_child_calls_set_child_sample, 3, {{replace_child_child, 0}, {-1, 2}, {replace_child_label, 0}}, {-1, 0}},
    {replace_child_calls_release_sound, 1, {{-1, 0}}, {-1, 0}},
};
// End of reference cases hqxzkqwtqv.
// Reference cases, generated: set qsggzjvgvh, 6 cases. Do not edit by hand.
enum AppendNodeBuffer : int8_t { append_node_box, append_node_slots, append_node_node, append_node_copied, append_node_label, append_node_first_path, append_node_second_path, append_node_grown };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AppendNodeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AppendNodeCase {
    const char* name{};
    AppendNodeRef grid{};
    AppendNodeRef cell_name{};
    AppendNodeRef path_a{};
    AppendNodeRef path_b{};
    AppendNodeRef box_cells_begin{};
    AppendNodeRef box_cells_end{};
    AppendNodeRef box_cells_cap{};
    /// Index into append_node_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_node_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AppendNodeCase append_node_cases[] = {
    {"missing name", {append_node_box, 0}, {-1, 0}, {append_node_first_path, 0}, {append_node_second_path, 0}, {append_node_slots, 0}, {append_node_slots, 0}, {append_node_slots, 16}, 0, 0, 0, 1},
    {"two pictures", {append_node_box, 0}, {append_node_label, 0}, {append_node_first_path, 0}, {append_node_second_path, 0}, {append_node_slots, 0}, {append_node_slots, 0}, {append_node_slots, 16}, 0, 28, 1, 5},
    {"full vector moves", {append_node_box, 0}, {append_node_label, 0}, {append_node_first_path, 0}, {append_node_second_path, 0}, {append_node_slots, 0}, {append_node_slots, 4}, {append_node_slots, 4}, 28, 36, 6, 7},
    {"missing second path", {append_node_box, 0}, {append_node_label, 0}, {append_node_first_path, 0}, {-1, 0}, {append_node_slots, 0}, {append_node_slots, 0}, {append_node_slots, 16}, 64, 0, 13, 1},
    {"an empty block moves", {append_node_box, 0}, {append_node_label, 0}, {append_node_first_path, 0}, {append_node_second_path, 0}, {append_node_slots, 0}, {append_node_slots, 0}, {append_node_slots, 0}, 64, 32, 14, 7},
    {"no block for the name", {append_node_box, 0}, {append_node_label, 0}, {append_node_first_path, 0}, {append_node_second_path, 0}, {append_node_slots, 0}, {append_node_slots, 0}, {append_node_slots, 16}, 96, 25, 21, 5},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AppendNodeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AppendNodeChange append_node_changes[] = {
    {append_node_box, 137, 0x04},
    {append_node_slots, 0, 0x00},
    {append_node_slots, 1, 0x12},
    {append_node_slots, 2, 0x00},
    {append_node_slots, 3, 0x38},
    {append_node_node, 0, 0x00},
    {append_node_node, 1, 0x13},
    {append_node_node, 2, 0x00},
    {append_node_node, 3, 0x38},
    {append_node_node, 4, 0x02},
    {append_node_node, 5, 0x00},
    {append_node_node, 6, 0x00},
    {append_node_node, 7, 0x00},
    {append_node_node, 8, 0xff},
    {append_node_node, 9, 0xff},
    {append_node_node, 10, 0xff},
    {append_node_node, 11, 0xff},
    {append_node_node, 12, 0x2a},
    {append_node_node, 13, 0x00},
    {append_node_node, 14, 0x00},
    {append_node_node, 15, 0x00},
    {append_node_node, 16, 0x29},
    {append_node_node, 17, 0x00},
    {append_node_node, 18, 0x00},
    {append_node_node, 19, 0x00},
    {append_node_copied, 0, 0x61},
    {append_node_copied, 1, 0x62},
    {append_node_copied, 2, 0x00},
    {append_node_box, 134, 0x17},
    {append_node_box, 137, 0x08},
    {append_node_box, 138, 0x17},
    {append_node_box, 141, 0x08},
    {append_node_box, 142, 0x17},
    {append_node_node, 0, 0x00},
    {append_node_node, 1, 0x13},
    {append_node_node, 2, 0x00},
    {append_node_node, 3, 0x38},
    {append_node_node, 4, 0x02},
    {append_node_node, 5, 0x00},
    {append_node_node, 6, 0x00},
    {append_node_node, 7, 0x00},
    {append_node_node, 8, 0xff},
    {append_node_node, 9, 0xff},
    {append_node_node, 10, 0xff},
    {append_node_node, 11, 0xff},
    {append_node_node, 12, 0x2a},
    {append_node_node, 13, 0x00},
    {append_node_node, 14, 0x00},
    {append_node_node, 15, 0x00},
    {append_node_node, 16, 0x29},
    {append_node_node, 17, 0x00},
    {append_node_node, 18, 0x00},
    {append_node_node, 19, 0x00},
    {append_node_copied, 0, 0x61},
    {append_node_copied, 1, 0x62},
    {append_node_copied, 2, 0x00},
    {append_node_grown, 0, 0x11},
    {append_node_grown, 1, 0x22},
    {append_node_grown, 2, 0x33},
    {append_node_grown, 3, 0x44},
    {append_node_grown, 4, 0x00},
    {append_node_grown, 5, 0x12},
    {append_node_grown, 6, 0x00},
    {append_node_grown, 7, 0x38},
    {append_node_box, 134, 0x17},
    {append_node_box, 137, 0x04},
    {append_node_box, 138, 0x17},
    {append_node_box, 141, 0x04},
    {append_node_box, 142, 0x17},
    {append_node_node, 0, 0x00},
    {append_node_node, 1, 0x13},
    {append_node_node, 2, 0x00},
    {append_node_node, 3, 0x38},
    {append_node_node, 4, 0x02},
    {append_node_node, 5, 0x00},
    {append_node_node, 6, 0x00},
    {append_node_node, 7, 0x00},
    {append_node_node, 8, 0xff},
    {append_node_node, 9, 0xff},
    {append_node_node, 10, 0xff},
    {append_node_node, 11, 0xff},
    {append_node_node, 12, 0x2a},
    {append_node_node, 13, 0x00},
    {append_node_node, 14, 0x00},
    {append_node_node, 15, 0x00},
    {append_node_node, 16, 0x29},
    {append_node_node, 17, 0x00},
    {append_node_node, 18, 0x00},
    {append_node_node, 19, 0x00},
    {append_node_copied, 0, 0x61},
    {append_node_copied, 1, 0x62},
    {append_node_copied, 2, 0x00},
    {append_node_grown, 0, 0x00},
    {append_node_grown, 1, 0x12},
    {append_node_grown, 2, 0x00},
    {append_node_grown, 3, 0x38},
    {append_node_box, 137, 0x04},
    {append_node_slots, 0, 0x00},
    {append_node_slots, 1, 0x12},
    {append_node_slots, 2, 0x00},
    {append_node_slots, 3, 0x38},
    {append_node_node, 0, 0x00},
    {append_node_node, 1, 0x00},
    {append_node_node, 2, 0x00},
    {append_node_node, 3, 0x00},
    {append_node_node, 4, 0x02},
    {append_node_node, 5, 0x00},
    {append_node_node, 6, 0x00},
    {append_node_node, 7, 0x00},
    {append_node_node, 8, 0xff},
    {append_node_node, 9, 0xff},
    {append_node_node, 10, 0xff},
    {append_node_node, 11, 0xff},
    {append_node_node, 12, 0x2a},
    {append_node_node, 13, 0x00},
    {append_node_node, 14, 0x00},
    {append_node_node, 15, 0x00},
    {append_node_node, 16, 0x29},
    {append_node_node, 17, 0x00},
    {append_node_node, 18, 0x00},
    {append_node_node, 19, 0x00},
};
enum AppendNodeCalled : uint8_t { append_node_calls_alloc, append_node_calls_load_one, append_node_calls_note_grid, append_node_calls_grow, append_node_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AppendNodeCall {
    AppendNodeCalled called{};
    uint8_t argument_count{};
    AppendNodeRef arguments[2]{};
    AppendNodeRef result{};
};
inline constexpr AppendNodeCall append_node_calls[] = {
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 3}}, {append_node_copied, 0}},
    {append_node_calls_load_one, 2, {{append_node_first_path, 0}, {-1, 9}}, {-1, 41}},
    {append_node_calls_load_one, 2, {{append_node_second_path, 0}, {-1, 9}}, {-1, 42}},
    {append_node_calls_note_grid, 1, {{append_node_box, 0}}, {-1, 0}},
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 3}}, {append_node_copied, 0}},
    {append_node_calls_load_one, 2, {{append_node_first_path, 0}, {-1, 9}}, {-1, 41}},
    {append_node_calls_load_one, 2, {{append_node_second_path, 0}, {-1, 9}}, {-1, 42}},
    {append_node_calls_grow, 1, {{-1, 8}}, {append_node_grown, 0}},
    {append_node_calls_free, 1, {{append_node_slots, 0}}, {-1, 0}},
    {append_node_calls_note_grid, 1, {{append_node_box, 0}}, {-1, 0}},
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 3}}, {append_node_copied, 0}},
    {append_node_calls_load_one, 2, {{append_node_first_path, 0}, {-1, 9}}, {-1, 41}},
    {append_node_calls_load_one, 2, {{append_node_second_path, 0}, {-1, 9}}, {-1, 42}},
    {append_node_calls_grow, 1, {{-1, 4}}, {append_node_grown, 0}},
    {append_node_calls_free, 1, {{append_node_slots, 0}}, {-1, 0}},
    {append_node_calls_note_grid, 1, {{append_node_box, 0}}, {-1, 0}},
    {append_node_calls_alloc, 1, {{-1, 20}}, {append_node_node, 0}},
    {append_node_calls_alloc, 1, {{-1, 3}}, {-1, 0}},
    {append_node_calls_load_one, 2, {{append_node_first_path, 0}, {-1, 9}}, {-1, 41}},
    {append_node_calls_load_one, 2, {{append_node_second_path, 0}, {-1, 9}}, {-1, 42}},
    {append_node_calls_note_grid, 1, {{append_node_box, 0}}, {-1, 0}},
};
// End of reference cases qsggzjvgvh.
// Reference cases, generated: set ynwxknpxmz, 4 cases. Do not edit by hand.
enum AppendNamedBuffer : int8_t { append_named_box, append_named_slots, append_named_node, append_named_copied, append_named_label, append_named_first_path, append_named_second_path };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AppendNamedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AppendNamedCase {
    const char* name{};
    AppendNamedRef grid{};
    AppendNamedRef cell_name{};
    AppendNamedRef path_a{};
    AppendNamedRef path_b{};
    int32_t extra{};
    AppendNamedRef box_cells_begin{};
    AppendNamedRef box_cells_end{};
    AppendNamedRef box_cells_cap{};
    /// Index into append_named_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_named_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AppendNamedCase append_named_cases[] = {
    {"two frames", {append_named_box, 0}, {append_named_label, 0}, {append_named_first_path, 0}, {append_named_second_path, 0}, 9, {append_named_slots, 0}, {append_named_slots, 0}, {append_named_slots, 16}, 0, 28, 0, 6},
    {"three frames", {append_named_box, 0}, {append_named_label, 0}, {append_named_first_path, 0}, {append_named_second_path, 0}, 4, {append_named_slots, 0}, {append_named_slots, 0}, {append_named_slots, 16}, 28, 28, 6, 7},
    {"missing second path", {append_named_box, 0}, {append_named_label, 0}, {append_named_first_path, 0}, {-1, 0}, 9, {append_named_slots, 0}, {append_named_slots, 0}, {append_named_slots, 16}, 56, 0, 13, 1},
    {"no block for the cell", {append_named_box, 0}, {append_named_label, 0}, {append_named_first_path, 0}, {append_named_second_path, 0}, 9, {append_named_slots, 0}, {append_named_slots, 0}, {append_named_slots, 16}, 56, 0, 14, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AppendNamedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AppendNamedChange append_named_changes[] = {
    {append_named_box, 137, 0x04},
    {append_named_slots, 0, 0x00},
    {append_named_slots, 1, 0x12},
    {append_named_slots, 2, 0x00},
    {append_named_slots, 3, 0x38},
    {append_named_node, 0, 0x00},
    {append_named_node, 1, 0x13},
    {append_named_node, 2, 0x00},
    {append_named_node, 3, 0x38},
    {append_named_node, 4, 0x02},
    {append_named_node, 5, 0x00},
    {append_named_node, 6, 0x00},
    {append_named_node, 7, 0x00},
    {append_named_node, 8, 0xff},
    {append_named_node, 9, 0xff},
    {append_named_node, 10, 0xff},
    {append_named_node, 11, 0xff},
    {append_named_node, 12, 0x34},
    {append_named_node, 13, 0x00},
    {append_named_node, 14, 0x00},
    {append_named_node, 15, 0x00},
    {append_named_node, 16, 0x33},
    {append_named_node, 17, 0x00},
    {append_named_node, 18, 0x00},
    {append_named_node, 19, 0x00},
    {append_named_copied, 0, 0x61},
    {append_named_copied, 1, 0x62},
    {append_named_copied, 2, 0x00},
    {append_named_box, 137, 0x04},
    {append_named_slots, 0, 0x00},
    {append_named_slots, 1, 0x12},
    {append_named_slots, 2, 0x00},
    {append_named_slots, 3, 0x38},
    {append_named_node, 0, 0x00},
    {append_named_node, 1, 0x13},
    {append_named_node, 2, 0x00},
    {append_named_node, 3, 0x38},
    {append_named_node, 4, 0x02},
    {append_named_node, 5, 0x00},
    {append_named_node, 6, 0x00},
    {append_named_node, 7, 0x00},
    {append_named_node, 8, 0x3d},
    {append_named_node, 9, 0x00},
    {append_named_node, 10, 0x00},
    {append_named_node, 11, 0x00},
    {append_named_node, 12, 0x3f},
    {append_named_node, 13, 0x00},
    {append_named_node, 14, 0x00},
    {append_named_node, 15, 0x00},
    {append_named_node, 16, 0x3e},
    {append_named_node, 17, 0x00},
    {append_named_node, 18, 0x00},
    {append_named_node, 19, 0x00},
    {append_named_copied, 0, 0x61},
    {append_named_copied, 1, 0x62},
    {append_named_copied, 2, 0x00},
};
enum AppendNamedCalled : uint8_t { append_named_calls_alloc, append_named_calls_frame_count, append_named_calls_load_indexed, append_named_calls_note_grid };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AppendNamedCall {
    AppendNamedCalled called{};
    uint8_t argument_count{};
    AppendNamedRef arguments[4]{};
    AppendNamedRef result{};
};
inline constexpr AppendNamedCall append_named_calls[] = {
    {append_named_calls_alloc, 1, {{-1, 20}}, {append_named_node, 0}},
    {append_named_calls_frame_count, 3, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 0}}, {-1, 2}},
    {append_named_calls_alloc, 1, {{-1, 3}}, {append_named_copied, 0}},
    {append_named_calls_load_indexed, 4, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 0}, {-1, 9}}, {-1, 51}},
    {append_named_calls_load_indexed, 4, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 1}, {-1, 9}}, {-1, 52}},
    {append_named_calls_note_grid, 1, {{append_named_box, 0}}, {-1, 0}},
    {append_named_calls_alloc, 1, {{-1, 20}}, {append_named_node, 0}},
    {append_named_calls_frame_count, 3, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 0}}, {-1, 3}},
    {append_named_calls_alloc, 1, {{-1, 3}}, {append_named_copied, 0}},
    {append_named_calls_load_indexed, 4, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 2}, {-1, 4}}, {-1, 61}},
    {append_named_calls_load_indexed, 4, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 0}, {-1, 4}}, {-1, 62}},
    {append_named_calls_load_indexed, 4, {{append_named_first_path, 0}, {append_named_second_path, 0}, {-1, 1}, {-1, 4}}, {-1, 63}},
    {append_named_calls_note_grid, 1, {{append_named_box, 0}}, {-1, 0}},
    {append_named_calls_alloc, 1, {{-1, 20}}, {append_named_node, 0}},
    {append_named_calls_alloc, 1, {{-1, 20}}, {-1, 0}},
};
// End of reference cases ynwxknpxmz.
// Reference cases, generated: set yshssqykzj, 4 cases. Do not edit by hand.
enum ReleaseNamedBuffer : int8_t { release_named_box, release_named_slots, release_named_node, release_named_stored, release_named_query };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseNamedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseNamedCase {
    const char* name{};
    ReleaseNamedRef grid{};
    ReleaseNamedRef wanted{};
    ReleaseNamedRef box_cells_begin{};
    ReleaseNamedRef box_cells_end{};
    ReleaseNamedRef slots_entries[4]{};
    ReleaseNamedRef node_name{};
};
inline constexpr ReleaseNamedCase release_named_cases[] = {
    {"empty list", {release_named_box, 0}, {release_named_query, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {"null slot then a different name", {release_named_box, 0}, {release_named_query, 0}, {release_named_slots, 0}, {release_named_slots, 8}, {{-1, 0}, {release_named_node, 0}, {-1, 0}, {-1, 0}}, {release_named_stored, 0}},
    {"first byte differs", {release_named_box, 0}, {release_named_query, 0}, {release_named_slots, 0}, {release_named_slots, 8}, {{-1, 0}, {release_named_node, 0}, {-1, 0}, {-1, 0}}, {release_named_stored, 0}},
    {"third byte differs", {release_named_box, 0}, {release_named_query, 0}, {release_named_slots, 0}, {release_named_slots, 8}, {{-1, 0}, {release_named_node, 0}, {-1, 0}, {-1, 0}}, {release_named_stored, 0}},
};
// End of reference cases yshssqykzj.
// Reference cases, generated: set jzshyjrsxp, 6 cases. Do not edit by hand.
enum GridClassBuffer : int8_t { grid_class_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GridClassRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GridClassCase {
    const char* name{};
    GridClassRef class_name{};
    uint32_t result{};
};
inline constexpr GridClassCase grid_class_cases[] = {
    {"exact", {grid_class_text, 0}, 1u},
    {"longer", {grid_class_text, 0}, 4294967040u},
    {"shorter", {grid_class_text, 0}, 0u},
    {"lower", {grid_class_text, 0}, 4294967040u},
    {"empty", {grid_class_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};
// End of reference cases jzshyjrsxp.
// Reference cases, generated: set vyqzvznrrm, 3 cases. Do not edit by hand.
enum GridWriteBuffer : int8_t { grid_write_box, grid_write_slots, grid_write_node, grid_write_label, grid_write_source, grid_write_adjust, grid_write_buf, grid_write_bufcalls, grid_write_mark_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GridWriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GridWriteCase {
    const char* name{};
    GridWriteRef grid{};
    GridWriteRef stream{};
    int32_t box_cell_width{};
    int32_t box_cell_height{};
    GridWriteRef box_cells_begin{};
    GridWriteRef box_cells_end{};
    int32_t box_row_count{};
    int32_t box_column_count{};
    int32_t box_cell_spare{};
    int32_t box_frame{};
    int32_t box_sound_first{};
    int32_t box_sound_second{};
    int32_t box_sound_third{};
    GridWriteRef slots_entries[2]{};
    GridWriteRef node_name{};
    int32_t node_value{};
    int32_t node_later_frame{};
    int32_t node_second{};
    int32_t node_first{};
    GridWriteRef source_calls{};
    uint32_t source_state{};
    uint32_t source_shifted_state{};
    GridWriteRef source_buffer{};
    GridWriteRef source_shifted_buffer{};
    int32_t adjust_adjustment{};
    GridWriteRef buf_calls{};
    uint32_t bufcalls_position{};
    uint32_t result{};
    /// Index into grid_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GridWriteCase grid_write_cases[] = {
    {"no cells", {grid_write_box, 0}, {grid_write_source, 0}, 8, 9, {-1, 0}, {-1, 0}, 2, 3, 4, 5, 6, 7, 8, {{-1, 0}, {-1, 0}}, {-1, 0}, 0, 0, 0, 0, {grid_write_adjust, 0}, 0u, 0u, {grid_write_buf, 0}, {-1, 0}, 0, {grid_write_bufcalls, 0}, 9531152u, 60u, 0, 21},
    {"named cell", {grid_write_box, 0}, {grid_write_source, 0}, 8, 9, {grid_write_slots, 0}, {grid_write_slots, 4}, 2, 3, 4, 5, 6, 7, 8, {{grid_write_node, 0}, {-1, 0}}, {grid_write_label, 0}, 2, 10, 11, 12, {grid_write_adjust, 0}, 0u, 0u, {grid_write_buf, 0}, {-1, 0}, 0, {grid_write_bufcalls, 0}, 9531152u, 60u, 21, 30},
    {"unnamed cell", {grid_write_box, 0}, {grid_write_source, 0}, 1, 1, {grid_write_slots, 0}, {grid_write_slots, 4}, 0, 0, 0, 0, 0, 0, 0, {{grid_write_node, 0}, {-1, 0}}, {-1, 0}, 2, -1, -1, -1, {grid_write_adjust, 0}, 0u, 0u, {grid_write_buf, 0}, {-1, 0}, 0, {grid_write_bufcalls, 0}, 9531152u, 60u, 51, 28},
};
enum GridWriteCalled : uint8_t { grid_write_calls_write_integer, grid_write_calls_write_mark, grid_write_calls_write_field_byte, grid_write_calls_write_line, grid_write_calls_position, grid_write_calls_report_state, grid_write_calls_write_chars, grid_write_calls_write_frame, grid_write_calls_write_sound, grid_write_calls_write_gadget };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GridWriteCall {
    GridWriteCalled called{};
    uint8_t argument_count{};
    GridWriteRef arguments[2]{};
    GridWriteRef result{};
};
inline constexpr GridWriteCall grid_write_calls[] = {
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 8}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 9}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 2}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 3}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 4}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 5}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 6}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 7}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 8}}, {-1, 0}},
    {grid_write_calls_write_line, 2, {{grid_write_source, 0}, {-1, 10}}, {-1, 0}},
    {grid_write_calls_position, 1, {{grid_write_buf, 0}}, {-1, 0}},
    {grid_write_calls_write_gadget, 2, {{grid_write_box, 0}, {grid_write_source, 0}}, {-1, 60}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 8}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 9}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 2}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_chars, 2, {{grid_write_source, 0}, {grid_write_label, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 2}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 10}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 11}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 12}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 2}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 3}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 4}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 5}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 6}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 7}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 8}}, {-1, 0}},
    {grid_write_calls_write_line, 2, {{grid_write_source, 0}, {-1, 10}}, {-1, 0}},
    {grid_write_calls_position, 1, {{grid_write_buf, 0}}, {-1, 0}},
    {grid_write_calls_write_gadget, 2, {{grid_write_box, 0}, {grid_write_source, 0}}, {-1, 60}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 1}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 2}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 4294967295}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 4294967295}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 4294967295}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_integer, 2, {{grid_write_source, 0}, {-1, 0}}, {grid_write_source, 0}},
    {grid_write_calls_write_mark, 2, {{grid_write_source, 0}, {-1, 32}}, {-1, 0}},
    {grid_write_calls_write_frame, 2, {{grid_write_source, 0}, {-1, 0}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 0}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 0}}, {-1, 0}},
    {grid_write_calls_write_sound, 2, {{grid_write_source, 0}, {-1, 0}}, {-1, 0}},
    {grid_write_calls_write_line, 2, {{grid_write_source, 0}, {-1, 10}}, {-1, 0}},
    {grid_write_calls_position, 1, {{grid_write_buf, 0}}, {-1, 0}},
    {grid_write_calls_write_gadget, 2, {{grid_write_box, 0}, {grid_write_source, 0}}, {-1, 60}},
};
// End of reference cases vyqzvznrrm.
// Reference cases, generated: set tyxpkhytqh, 2 cases. Do not edit by hand.
enum GridLoadBuffer : int8_t { grid_load_box, grid_load_source, grid_load_slots, grid_load_node, grid_load_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GridLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GridLoadCase {
    const char* name{};
    GridLoadRef grid{};
    GridLoadRef stream{};
    GridLoadRef box_cells_begin{};
    GridLoadRef box_cells_end{};
    GridLoadRef box_cells_cap{};
    GridLoadRef result{};
    /// Index into grid_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into grid_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr GridLoadCase grid_load_cases[] = {
    {"no cells", {grid_load_box, 0}, {grid_load_source, 0}, {grid_load_slots, 0}, {grid_load_slots, 0}, {grid_load_slots, 16}, {grid_load_box, 0}, 0, 36, 0, 12},
    {"one named cell", {grid_load_box, 0}, {grid_load_source, 0}, {grid_load_slots, 0}, {grid_load_slots, 0}, {grid_load_slots, 16}, {grid_load_box, 0}, 36, 60, 12, 21},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GridLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GridLoadChange grid_load_changes[] = {
    {grid_load_box, 121, 0x00},
    {grid_load_box, 122, 0x00},
    {grid_load_box, 123, 0x00},
    {grid_load_box, 124, 0x00},
    {grid_load_box, 125, 0x00},
    {grid_load_box, 126, 0x00},
    {grid_load_box, 127, 0x00},
    {grid_load_box, 128, 0x00},
    {grid_load_box, 145, 0x00},
    {grid_load_box, 146, 0x00},
    {grid_load_box, 147, 0x00},
    {grid_load_box, 148, 0x00},
    {grid_load_box, 149, 0x00},
    {grid_load_box, 150, 0x00},
    {grid_load_box, 151, 0x00},
    {grid_load_box, 152, 0x00},
    {grid_load_box, 153, 0x00},
    {grid_load_box, 154, 0x00},
    {grid_load_box, 155, 0x00},
    {grid_load_box, 156, 0x00},
    {grid_load_box, 157, 0x15},
    {grid_load_box, 158, 0x00},
    {grid_load_box, 159, 0x00},
    {grid_load_box, 160, 0x00},
    {grid_load_box, 161, 0x1f},
    {grid_load_box, 162, 0x00},
    {grid_load_box, 163, 0x00},
    {grid_load_box, 164, 0x00},
    {grid_load_box, 165, 0x1f},
    {grid_load_box, 166, 0x00},
    {grid_load_box, 167, 0x00},
    {grid_load_box, 168, 0x00},
    {grid_load_box, 169, 0x1f},
    {grid_load_box, 170, 0x00},
    {grid_load_box, 171, 0x00},
    {grid_load_box, 172, 0x00},
    {grid_load_box, 121, 0x01},
    {grid_load_box, 122, 0x00},
    {grid_load_box, 123, 0x00},
    {grid_load_box, 124, 0x00},
    {grid_load_box, 125, 0x01},
    {grid_load_box, 126, 0x00},
    {grid_load_box, 127, 0x00},
    {grid_load_box, 128, 0x00},
    {grid_load_box, 137, 0x04},
    {grid_load_box, 145, 0x01},
    {grid_load_box, 146, 0x00},
    {grid_load_box, 147, 0x00},
    {grid_load_box, 148, 0x00},
    {grid_load_box, 149, 0x01},
    {grid_load_box, 150, 0x00},
    {grid_load_box, 151, 0x00},
    {grid_load_box, 152, 0x00},
    {grid_load_box, 153, 0x01},
    {grid_load_box, 154, 0x00},
    {grid_load_box, 155, 0x00},
    {grid_load_box, 156, 0x00},
    {grid_load_box, 157, 0x15},
    {grid_load_box, 158, 0x00},
    {grid_load_box, 159, 0x00},
    {grid_load_box, 160, 0x00},
    {grid_load_box, 161, 0x1f},
    {grid_load_box, 162, 0x00},
    {grid_load_box, 163, 0x00},
    {grid_load_box, 164, 0x00},
    {grid_load_box, 165, 0x1f},
    {grid_load_box, 166, 0x00},
    {grid_load_box, 167, 0x00},
    {grid_load_box, 168, 0x00},
    {grid_load_box, 169, 0x1f},
    {grid_load_box, 170, 0x00},
    {grid_load_box, 171, 0x00},
    {grid_load_box, 172, 0x00},
    {grid_load_slots, 1, 0x13},
    {grid_load_slots, 3, 0x38},
    {grid_load_node, 0, 0x00},
    {grid_load_node, 1, 0x14},
    {grid_load_node, 2, 0x00},
    {grid_load_node, 3, 0x38},
    {grid_load_node, 4, 0x01},
    {grid_load_node, 5, 0x00},
    {grid_load_node, 6, 0x00},
    {grid_load_node, 7, 0x00},
    {grid_load_node, 8, 0x15},
    {grid_load_node, 9, 0x00},
    {grid_load_node, 10, 0x00},
    {grid_load_node, 11, 0x00},
    {grid_load_node, 12, 0x15},
    {grid_load_node, 13, 0x00},
    {grid_load_node, 14, 0x00},
    {grid_load_node, 15, 0x00},
    {grid_load_node, 16, 0x15},
    {grid_load_node, 17, 0x00},
    {grid_load_node, 18, 0x00},
    {grid_load_node, 19, 0x00},
    {grid_load_text, 1, 0x00},
};
enum GridLoadCalled : uint8_t { grid_load_calls_read_integer, grid_load_calls_ignore_stream, grid_load_calls_read_chars, grid_load_calls_read_frame, grid_load_calls_read_sound, grid_load_calls_load_gadget, grid_load_calls_alloc };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GridLoadCall {
    GridLoadCalled called{};
    uint8_t argument_count{};
    GridLoadRef arguments[3]{};
    GridLoadRef result{};
};
inline constexpr GridLoadCall grid_load_calls[] = {
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {-2, 0}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 121}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 125}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {-2, 0}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 145}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 149}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 153}}, {-1, 0}},
    {grid_load_calls_read_frame, 1, {{grid_load_source, 0}}, {-1, 21}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_load_gadget, 2, {{grid_load_box, 0}, {grid_load_source, 0}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {-2, 0}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 121}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 125}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {-2, 0}}, {-1, 0}},
    {grid_load_calls_alloc, 1, {{-1, 20}}, {grid_load_node, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {-2, 0}}, {-1, 0}},
    {grid_load_calls_alloc, 1, {{-1, 2}}, {grid_load_text, 0}},
    {grid_load_calls_ignore_stream, 3, {{grid_load_source, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {grid_load_calls_read_chars, 3, {{grid_load_source, 0}, {grid_load_text, 0}, {-1, 1}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_node, 4}}, {-1, 0}},
    {grid_load_calls_read_frame, 1, {{grid_load_source, 0}}, {-1, 21}},
    {grid_load_calls_read_frame, 1, {{grid_load_source, 0}}, {-1, 21}},
    {grid_load_calls_read_frame, 1, {{grid_load_source, 0}}, {-1, 21}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 145}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 149}}, {-1, 0}},
    {grid_load_calls_read_integer, 2, {{grid_load_source, 0}, {grid_load_box, 153}}, {-1, 0}},
    {grid_load_calls_read_frame, 1, {{grid_load_source, 0}}, {-1, 21}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_read_sound, 1, {{grid_load_source, 0}}, {-1, 31}},
    {grid_load_calls_load_gadget, 2, {{grid_load_box, 0}, {grid_load_source, 0}}, {-1, 0}},
};
// End of reference cases tyxpkhytqh.
// Reference cases, generated: set yrtnmywzpy, 2 cases. Do not edit by hand.
enum DockBarWriteBuffer : int8_t { dock_bar_write_dock, dock_bar_write_source, dock_bar_write_adjust, dock_bar_write_buf, dock_bar_write_bufcalls, dock_bar_write_mark_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockBarWriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DockBarWriteCase {
    const char* name{};
    DockBarWriteRef bar{};
    DockBarWriteRef stream{};
    int32_t dock_spare_lead{};
    int32_t dock_place_sent{};
    int32_t dock_place_stored{};
    uint8_t dock_draw_frame{};
    int32_t dock_rect_left{};
    int32_t dock_rect_top{};
    int32_t dock_rect_width{};
    int32_t dock_rect_height{};
    int32_t dock_spare_first{};
    int32_t dock_spare_second{};
    int32_t dock_spare_third{};
    int32_t dock_spare_fourth{};
    int32_t dock_point_x{};
    int32_t dock_point_y{};
    int32_t dock_child_gap{};
    DockBarWriteRef source_calls{};
    uint32_t source_state{};
    uint32_t source_shifted_state{};
    DockBarWriteRef source_buffer{};
    DockBarWriteRef source_shifted_buffer{};
    int32_t adjust_adjustment{};
    DockBarWriteRef buf_calls{};
    uint32_t bufcalls_position{};
    uint32_t result{};
    /// Index into dock_bar_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DockBarWriteCase dock_bar_write_cases[] = {
    {"fields and a holding buffer", {dock_bar_write_dock, 0}, {dock_bar_write_source, 0}, 11, 22, 33, 7u, 44, 55, 66, 77, 88, 99, 111, 122, 133, 144, 155, {dock_bar_write_adjust, 0}, 0u, 0u, {dock_bar_write_buf, 0}, {-1, 0}, 0, {dock_bar_write_bufcalls, 0}, 9531152u, 60u, 0, 35},
    {"full buffer", {dock_bar_write_dock, 0}, {dock_bar_write_source, 0}, 0, 0, 0, 0u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {dock_bar_write_adjust, 0}, 0u, 0u, {dock_bar_write_buf, 0}, {-1, 0}, 0, {dock_bar_write_bufcalls, 0}, 9531152u, 60u, 35, 36},
};
enum DockBarWriteCalled : uint8_t { dock_bar_write_calls_write_integer, dock_bar_write_calls_write_mark, dock_bar_write_calls_write_field_byte, dock_bar_write_calls_write_line, dock_bar_write_calls_position, dock_bar_write_calls_report_state, dock_bar_write_calls_write_panel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DockBarWriteCall {
    DockBarWriteCalled called{};
    uint8_t argument_count{};
    DockBarWriteRef arguments[3]{};
    DockBarWriteRef result{};
};
inline constexpr DockBarWriteCall dock_bar_write_calls[] = {
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 1}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 11}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 22}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 33}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_field_byte, 2, {{dock_bar_write_source, 0}, {-1, 7}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 44}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 55}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 66}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 77}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 88}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 99}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 111}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 122}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 133}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 144}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 155}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_line, 2, {{dock_bar_write_source, 0}, {-1, 10}}, {-1, 0}},
    {dock_bar_write_calls_position, 1, {{dock_bar_write_buf, 0}}, {-1, 0}},
    {dock_bar_write_calls_write_panel, 2, {{dock_bar_write_dock, 0}, {dock_bar_write_source, 0}}, {-1, 60}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 1}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_field_byte, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_integer, 2, {{dock_bar_write_source, 0}, {-1, 0}}, {dock_bar_write_source, 0}},
    {dock_bar_write_calls_write_mark, 2, {{dock_bar_write_source, 0}, {-1, 32}}, {-1, 0}},
    {dock_bar_write_calls_write_line, 2, {{dock_bar_write_source, 0}, {-1, 10}}, {-1, 0}},
    {dock_bar_write_calls_position, 1, {{dock_bar_write_buf, 0}}, {-1, 4294967295}},
    {dock_bar_write_calls_report_state, 3, {{dock_bar_write_source, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {dock_bar_write_calls_write_panel, 2, {{dock_bar_write_dock, 0}, {dock_bar_write_source, 0}}, {-1, 60}},
};
// End of reference cases yrtnmywzpy.
// Reference cases, generated: set kxxywsvmnk, 2 cases. Do not edit by hand.
enum DockRightDownBuffer : int8_t { dock_right_down_dock, dock_right_down_table, dock_right_down_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockRightDownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DockRightDownCase {
    const char* name{};
    DockRightDownRef self{};
    DockRightDownRef msg_ref{};
    DockRightDownRef dock_calls{};
    uint32_t table_slot{};
    uint8_t result{};
    /// Index into dock_right_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DockRightDownCase dock_right_down_cases[] = {
    {"handled", {dock_right_down_dock, 0}, {dock_right_down_msg, 0}, {dock_right_down_table, 0}, 4198400u, 1u, 0, 1},
    {"not handled", {dock_right_down_dock, 0}, {dock_right_down_msg, 0}, {dock_right_down_table, 0}, 4198400u, 0u, 1, 1},
};
enum DockRightDownCalled : uint8_t { dock_right_down_calls_handler };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DockRightDownCall {
    DockRightDownCalled called{};
    uint8_t argument_count{};
    DockRightDownRef arguments[2]{};
    DockRightDownRef result{};
};
inline constexpr DockRightDownCall dock_right_down_calls[] = {
    {dock_right_down_calls_handler, 2, {{dock_right_down_dock, 0}, {dock_right_down_msg, 0}}, {-1, 1}},
    {dock_right_down_calls_handler, 2, {{dock_right_down_dock, 0}, {dock_right_down_msg, 0}}, {-1, 0}},
};
// End of reference cases kxxywsvmnk.
// Reference cases, generated: set kznhhsqyxh, 2 cases. Do not edit by hand.
enum DockRightUpBuffer : int8_t { dock_right_up_dock, dock_right_up_table, dock_right_up_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockRightUpRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DockRightUpCase {
    const char* name{};
    DockRightUpRef self{};
    DockRightUpRef msg_ref{};
    DockRightUpRef dock_calls{};
    uint32_t table_slot{};
    uint8_t result{};
    /// Index into dock_right_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DockRightUpCase dock_right_up_cases[] = {
    {"handled", {dock_right_up_dock, 0}, {dock_right_up_msg, 0}, {dock_right_up_table, 0}, 4198400u, 1u, 0, 1},
    {"not handled", {dock_right_up_dock, 0}, {dock_right_up_msg, 0}, {dock_right_up_table, 0}, 4198400u, 0u, 1, 1},
};
enum DockRightUpCalled : uint8_t { dock_right_up_calls_handler };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DockRightUpCall {
    DockRightUpCalled called{};
    uint8_t argument_count{};
    DockRightUpRef arguments[2]{};
    DockRightUpRef result{};
};
inline constexpr DockRightUpCall dock_right_up_calls[] = {
    {dock_right_up_calls_handler, 2, {{dock_right_up_dock, 0}, {dock_right_up_msg, 0}}, {-1, 1}},
    {dock_right_up_calls_handler, 2, {{dock_right_up_dock, 0}, {dock_right_up_msg, 0}}, {-1, 0}},
};
// End of reference cases kznhhsqyxh.
// Reference cases, generated: set yvrjsgmkkx, 2 cases. Do not edit by hand.
enum DockMiddleDownBuffer : int8_t { dock_middle_down_dock, dock_middle_down_table, dock_middle_down_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockMiddleDownRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DockMiddleDownCase {
    const char* name{};
    DockMiddleDownRef self{};
    DockMiddleDownRef msg_ref{};
    DockMiddleDownRef dock_calls{};
    uint32_t table_slot{};
    uint8_t result{};
    /// Index into dock_middle_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DockMiddleDownCase dock_middle_down_cases[] = {
    {"handled", {dock_middle_down_dock, 0}, {dock_middle_down_msg, 0}, {dock_middle_down_table, 0}, 4198400u, 1u, 0, 1},
    {"not handled", {dock_middle_down_dock, 0}, {dock_middle_down_msg, 0}, {dock_middle_down_table, 0}, 4198400u, 0u, 1, 1},
};
enum DockMiddleDownCalled : uint8_t { dock_middle_down_calls_handler };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DockMiddleDownCall {
    DockMiddleDownCalled called{};
    uint8_t argument_count{};
    DockMiddleDownRef arguments[2]{};
    DockMiddleDownRef result{};
};
inline constexpr DockMiddleDownCall dock_middle_down_calls[] = {
    {dock_middle_down_calls_handler, 2, {{dock_middle_down_dock, 0}, {dock_middle_down_msg, 0}}, {-1, 1}},
    {dock_middle_down_calls_handler, 2, {{dock_middle_down_dock, 0}, {dock_middle_down_msg, 0}}, {-1, 0}},
};
// End of reference cases yvrjsgmkkx.
// Reference cases, generated: set tghzgprxjn, 2 cases. Do not edit by hand.
enum DockMiddleUpBuffer : int8_t { dock_middle_up_dock, dock_middle_up_table, dock_middle_up_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DockMiddleUpRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DockMiddleUpCase {
    const char* name{};
    DockMiddleUpRef self{};
    DockMiddleUpRef msg_ref{};
    DockMiddleUpRef dock_calls{};
    uint32_t table_slot{};
    uint8_t result{};
    /// Index into dock_middle_up_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DockMiddleUpCase dock_middle_up_cases[] = {
    {"handled", {dock_middle_up_dock, 0}, {dock_middle_up_msg, 0}, {dock_middle_up_table, 0}, 4198400u, 1u, 0, 1},
    {"not handled", {dock_middle_up_dock, 0}, {dock_middle_up_msg, 0}, {dock_middle_up_table, 0}, 4198400u, 0u, 1, 1},
};
enum DockMiddleUpCalled : uint8_t { dock_middle_up_calls_handler };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DockMiddleUpCall {
    DockMiddleUpCalled called{};
    uint8_t argument_count{};
    DockMiddleUpRef arguments[2]{};
    DockMiddleUpRef result{};
};
inline constexpr DockMiddleUpCall dock_middle_up_calls[] = {
    {dock_middle_up_calls_handler, 2, {{dock_middle_up_dock, 0}, {dock_middle_up_msg, 0}}, {-1, 1}},
    {dock_middle_up_calls_handler, 2, {{dock_middle_up_dock, 0}, {dock_middle_up_msg, 0}}, {-1, 0}},
};
// End of reference cases tghzgprxjn.
// Reference cases, generated: set ktwmyzwpgp, 2 cases. Do not edit by hand.
enum PageConstructBuffer : int8_t { page_construct_control };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageConstructRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageConstructCase {
    const char* name{};
    PageConstructRef page{};
    PageConstructRef result{};
    /// Index into page_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageConstructCase page_construct_cases[] = {
    {"fresh page", {page_construct_control, 0}, {page_construct_control, 0}, 0, 21, 0, 1},
    {"again", {page_construct_control, 0}, {page_construct_control, 0}, 21, 21, 1, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageConstructChange page_construct_changes[] = {
    {page_construct_control, 0, 0x10},
    {page_construct_control, 1, 0x48},
    {page_construct_control, 2, 0xae},
    {page_construct_control, 3, 0x00},
    {page_construct_control, 121, 0x00},
    {page_construct_control, 122, 0x00},
    {page_construct_control, 123, 0x00},
    {page_construct_control, 124, 0x00},
    {page_construct_control, 125, 0x00},
    {page_construct_control, 129, 0x00},
    {page_construct_control, 130, 0x00},
    {page_construct_control, 131, 0x00},
    {page_construct_control, 132, 0x00},
    {page_construct_control, 133, 0x00},
    {page_construct_control, 134, 0x00},
    {page_construct_control, 135, 0x00},
    {page_construct_control, 136, 0x00},
    {page_construct_control, 137, 0x00},
    {page_construct_control, 138, 0x00},
    {page_construct_control, 139, 0x00},
    {page_construct_control, 140, 0x00},
    {page_construct_control, 0, 0x10},
    {page_construct_control, 1, 0x48},
    {page_construct_control, 2, 0xae},
    {page_construct_control, 3, 0x00},
    {page_construct_control, 121, 0x00},
    {page_construct_control, 122, 0x00},
    {page_construct_control, 123, 0x00},
    {page_construct_control, 124, 0x00},
    {page_construct_control, 125, 0x00},
    {page_construct_control, 129, 0x00},
    {page_construct_control, 130, 0x00},
    {page_construct_control, 131, 0x00},
    {page_construct_control, 132, 0x00},
    {page_construct_control, 133, 0x00},
    {page_construct_control, 134, 0x00},
    {page_construct_control, 135, 0x00},
    {page_construct_control, 136, 0x00},
    {page_construct_control, 137, 0x00},
    {page_construct_control, 138, 0x00},
    {page_construct_control, 139, 0x00},
    {page_construct_control, 140, 0x00},
};
enum PageConstructCalled : uint8_t { page_construct_calls_construct_panel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageConstructCall {
    PageConstructCalled called{};
    uint8_t argument_count{};
    PageConstructRef arguments[1]{};
    PageConstructRef result{};
};
inline constexpr PageConstructCall page_construct_calls[] = {
    {page_construct_calls_construct_panel, 1, {{page_construct_control, 0}}, {-1, 0}},
    {page_construct_calls_construct_panel, 1, {{page_construct_control, 0}}, {-1, 0}},
};
// End of reference cases ktwmyzwpgp.
// Reference cases, generated: set tymmxgqngv, 2 cases. Do not edit by hand.
enum PageDestroyBuffer : int8_t { page_destroy_control, page_destroy_slots, page_destroy_pair };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageDestroyCase {
    const char* name{};
    PageDestroyRef page{};
    uint32_t control_current_page{};
    PageDestroyRef control_pages_begin{};
    PageDestroyRef control_pages_end{};
    PageDestroyRef control_pages_cap{};
    PageDestroyRef slots_entries[4]{};
    uint32_t result{};
    /// Index into page_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageDestroyCase page_destroy_cases[] = {
    {"no pages", {page_destroy_control, 0}, 9u, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 77u, 0, 5, 0, 2},
    {"one pair and a null slot", {page_destroy_control, 0}, 9u, {page_destroy_slots, 0}, {page_destroy_slots, 8}, {page_destroy_slots, 16}, {{-1, 0}, {page_destroy_pair, 0}, {-1, 0}, {-1, 0}}, 77u, 5, 13, 2, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageDestroyChange page_destroy_changes[] = {
    {page_destroy_control, 0, 0x10},
    {page_destroy_control, 1, 0x48},
    {page_destroy_control, 2, 0xae},
    {page_destroy_control, 3, 0x00},
    {page_destroy_control, 121, 0x00},
    {page_destroy_control, 0, 0x10},
    {page_destroy_control, 1, 0x48},
    {page_destroy_control, 2, 0xae},
    {page_destroy_control, 3, 0x00},
    {page_destroy_control, 121, 0x00},
    {page_destroy_control, 130, 0x00},
    {page_destroy_control, 132, 0x00},
    {page_destroy_control, 133, 0x00},
    {page_destroy_control, 134, 0x00},
    {page_destroy_control, 136, 0x00},
    {page_destroy_control, 137, 0x00},
    {page_destroy_control, 138, 0x00},
    {page_destroy_control, 140, 0x00},
};
enum PageDestroyCalled : uint8_t { page_destroy_calls_release_pair, page_destroy_calls_release_storage, page_destroy_calls_destroy_panel };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageDestroyCall {
    PageDestroyCalled called{};
    uint8_t argument_count{};
    PageDestroyRef arguments[1]{};
    PageDestroyRef result{};
};
inline constexpr PageDestroyCall page_destroy_calls[] = {
    {page_destroy_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_destroy_calls_destroy_panel, 1, {{page_destroy_control, 0}}, {-1, 77}},
    {page_destroy_calls_release_pair, 1, {{page_destroy_pair, 0}}, {-1, 0}},
    {page_destroy_calls_release_storage, 1, {{page_destroy_slots, 0}}, {-1, 0}},
    {page_destroy_calls_destroy_panel, 1, {{page_destroy_control, 0}}, {-1, 77}},
};
// End of reference cases tymmxgqngv.
// Reference cases, generated: set rxtprnjwht, 6 cases. Do not edit by hand.
enum PageClassBuffer : int8_t { page_class_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageClassRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageClassCase {
    const char* name{};
    PageClassRef class_name{};
    uint32_t result{};
};
inline constexpr PageClassCase page_class_cases[] = {
    {"exact", {page_class_text, 0}, 1u},
    {"longer", {page_class_text, 0}, 4294967040u},
    {"shorter", {page_class_text, 0}, 0u},
    {"lower", {page_class_text, 0}, 4294967040u},
    {"empty", {page_class_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};
// End of reference cases rxtprnjwht.
// Reference cases, generated: set vjtxgpxhxy, 6 cases. Do not edit by hand.
enum GuiContainsObjectBuffer : int8_t { gui_contains_object_page, gui_contains_object_slots, gui_contains_object_pair0, gui_contains_object_pair1 };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiContainsObjectRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GuiContainsObjectCase {
    const char* name{};
    GuiContainsObjectRef control{};
    uint32_t object{};
    GuiContainsObjectRef page_pages_begin{};
    GuiContainsObjectRef page_pages_end{};
    GuiContainsObjectRef slots_entries[4]{};
    uint32_t pair0_page_id{};
    uint32_t pair1_page_id{};
    uint32_t result{};
};
inline constexpr GuiContainsObjectCase gui_contains_object_cases[] = {
    {"null object", {gui_contains_object_page, 0}, 0u, {-1, 2779096485}, {-1, 2779096485}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, 2863267840u},
    {"match first", {gui_contains_object_page, 0}, 42u, {gui_contains_object_slots, 0}, {gui_contains_object_slots, 8}, {{gui_contains_object_pair0, 0}, {gui_contains_object_pair1, 0}, {-1, 0}, {-1, 0}}, 42u, 7u, 939528449u},
    {"null slot then match", {gui_contains_object_page, 0}, 7u, {gui_contains_object_slots, 0}, {gui_contains_object_slots, 8}, {{-1, 0}, {gui_contains_object_pair1, 0}, {-1, 0}, {-1, 0}}, 0u, 7u, 939528449u},
    {"miss", {gui_contains_object_page, 0}, 99u, {gui_contains_object_slots, 0}, {gui_contains_object_slots, 8}, {{gui_contains_object_pair0, 0}, {gui_contains_object_pair1, 0}, {-1, 0}, {-1, 0}}, 42u, 7u, 939528448u},
    {"empty span", {gui_contains_object_page, 0}, 42u, {gui_contains_object_slots, 0}, {gui_contains_object_slots, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, 939528448u},
    {"null begin", {gui_contains_object_page, 0}, 42u, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, 0u, 0u, 0u},
};
// End of reference cases vjtxgpxhxy.
// Reference cases, generated: set qqmzyphwvt, 6 cases. Do not edit by hand.
enum AppendPairBuffer : int8_t { append_pair_control, append_pair_slots, append_pair_made, append_pair_child_a, append_pair_child_b, append_pair_existing, append_pair_held, append_pair_grown };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct AppendPairRef {
    int8_t buffer{};
    int64_t offset{};
};
struct AppendPairCase {
    const char* name{};
    AppendPairRef page{};
    AppendPairRef first{};
    AppendPairRef second{};
    AppendPairRef control_pages_begin{};
    AppendPairRef control_pages_end{};
    AppendPairRef control_pages_cap{};
    AppendPairRef slots_entries[4]{};
    AppendPairRef existing_page_id{};
    AppendPairRef held_entries[2]{};
    /// Index into append_pair_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into append_pair_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr AppendPairCase append_pair_cases[] = {
    {"first missing", {append_pair_control, 0}, {-1, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 0}, {append_pair_slots, 16}, {{-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}}, {-1, 0}, {{-1, 0}, {-1, 0}}, 0, 0, 0, 0},
    {"not in the tree", {append_pair_control, 0}, {append_pair_child_a, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 0}, {append_pair_slots, 16}, {{-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}}, {-1, 0}, {{-1, 0}, {-1, 0}}, 0, 0, 0, 1},
    {"low byte clear", {append_pair_control, 0}, {append_pair_child_a, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 0}, {append_pair_slots, 16}, {{-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}}, {-1, 0}, {{-1, 0}, {-1, 0}}, 0, 0, 1, 1},
    {"both accepted", {append_pair_control, 0}, {append_pair_child_a, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 0}, {append_pair_slots, 16}, {{-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}, {-1, 4008636142}}, {-1, 0}, {{-1, 0}, {-1, 0}}, 0, 13, 2, 3},
    {"a full list of two moves", {append_pair_control, 0}, {append_pair_child_a, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 8}, {append_pair_slots, 8}, {{append_pair_existing, 0}, {append_pair_existing, 0}, {-1, 0}, {-1, 0}}, {append_pair_held, 0}, {{-1, 0}, {-1, 0}}, 13, 25, 5, 5},
    {"already listed", {append_pair_control, 0}, {append_pair_child_a, 0}, {append_pair_child_b, 0}, {append_pair_slots, 0}, {append_pair_slots, 4}, {append_pair_slots, 16}, {{append_pair_existing, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {append_pair_child_a, 0}, {{-1, 0}, {-1, 0}}, 38, 0, 10, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct AppendPairChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr AppendPairChange append_pair_changes[] = {
    {append_pair_control, 133, 0x04},
    {append_pair_slots, 0, 0x00},
    {append_pair_slots, 1, 0x12},
    {append_pair_slots, 2, 0x00},
    {append_pair_slots, 3, 0x38},
    {append_pair_made, 0, 0x00},
    {append_pair_made, 1, 0x13},
    {append_pair_made, 2, 0x00},
    {append_pair_made, 3, 0x38},
    {append_pair_made, 4, 0x00},
    {append_pair_made, 5, 0x14},
    {append_pair_made, 6, 0x00},
    {append_pair_made, 7, 0x38},
    {append_pair_control, 130, 0x17},
    {append_pair_control, 133, 0x0c},
    {append_pair_control, 134, 0x17},
    {append_pair_control, 137, 0x10},
    {append_pair_control, 138, 0x17},
    {append_pair_made, 0, 0x00},
    {append_pair_made, 1, 0x13},
    {append_pair_made, 2, 0x00},
    {append_pair_made, 3, 0x38},
    {append_pair_made, 4, 0x00},
    {append_pair_made, 5, 0x14},
    {append_pair_made, 6, 0x00},
    {append_pair_made, 7, 0x38},
    {append_pair_grown, 0, 0x00},
    {append_pair_grown, 1, 0x15},
    {append_pair_grown, 2, 0x00},
    {append_pair_grown, 3, 0x38},
    {append_pair_grown, 4, 0x00},
    {append_pair_grown, 5, 0x15},
    {append_pair_grown, 6, 0x00},
    {append_pair_grown, 7, 0x38},
    {append_pair_grown, 8, 0x00},
    {append_pair_grown, 9, 0x12},
    {append_pair_grown, 10, 0x00},
    {append_pair_grown, 11, 0x38},
};
enum AppendPairCalled : uint8_t { append_pair_calls_in_tree, append_pair_calls_alloc, append_pair_calls_grow, append_pair_calls_free };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct AppendPairCall {
    AppendPairCalled called{};
    uint8_t argument_count{};
    AppendPairRef arguments[2]{};
    AppendPairRef result{};
};
inline constexpr AppendPairCall append_pair_calls[] = {
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_a, 0}}, {-1, 0}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_a, 0}}, {-1, 256}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_a, 0}}, {-1, 1}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_b, 0}}, {-1, 1}},
    {append_pair_calls_alloc, 1, {{-1, 8}}, {append_pair_made, 0}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_a, 0}}, {-1, 1}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_b, 0}}, {-1, 1}},
    {append_pair_calls_alloc, 1, {{-1, 8}}, {append_pair_made, 0}},
    {append_pair_calls_grow, 1, {{-1, 16}}, {append_pair_grown, 0}},
    {append_pair_calls_free, 1, {{append_pair_slots, 0}}, {-1, 0}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_a, 0}}, {-1, 1}},
    {append_pair_calls_in_tree, 2, {{append_pair_control, 0}, {append_pair_child_b, 0}}, {-1, 1}},
};
// End of reference cases qqmzyphwvt.
// Reference cases, generated: set rvwtggnnxx, 4 cases. Do not edit by hand.
enum RemovePageBuffer : int8_t { remove_page_control, remove_page_slots, remove_page_pair };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RemovePageRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RemovePageCase {
    const char* name{};
    RemovePageRef page{};
    uint32_t object{};
    RemovePageRef control_pages_begin{};
    RemovePageRef control_pages_end{};
    RemovePageRef slots_entries[2]{};
    uint32_t pair_page_id{};
};
inline constexpr RemovePageCase remove_page_cases[] = {
    {"null object", {remove_page_control, 0}, 0u, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}}, 0u},
    {"empty list", {remove_page_control, 0}, 5u, {remove_page_slots, 0}, {remove_page_slots, 0}, {{-1, 0}, {-1, 0}}, 0u},
    {"different page", {remove_page_control, 0}, 5u, {remove_page_slots, 0}, {remove_page_slots, 4}, {{remove_page_pair, 0}, {-1, 0}}, 9u},
    {"null object and a page 0", {remove_page_control, 0}, 0u, {remove_page_slots, 0}, {remove_page_slots, 4}, {{remove_page_pair, 0}, {-1, 0}}, 0u},
};
// End of reference cases rvwtggnnxx.
// Reference cases, generated: set yxnrwnssms, 5 cases. Do not edit by hand.
enum PageNotifyBuffer : int8_t { page_notify_control, page_notify_slots, page_notify_pair, page_notify_page_a, page_notify_page_b, page_notify_tab, page_notify_note, page_notify_parent_obj, page_notify_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageNotifyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageNotifyCase {
    const char* name{};
    PageNotifyRef self{};
    PageNotifyRef note_ref{};
    PageNotifyRef control_parent{};
    PageNotifyRef control_current_page{};
    PageNotifyRef control_pages_begin{};
    PageNotifyRef control_pages_end{};
    PageNotifyRef slots_entries[2]{};
    PageNotifyRef pair_page{};
    PageNotifyRef pair_tab{};
    uint8_t page_a_shown{};
    uint8_t page_b_shown{};
    int32_t note_code{};
    PageNotifyRef note_source{};
    PageNotifyRef parent_obj_calls{};
    uint32_t table_notify{};
    /// Index into page_notify_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_notify_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageNotifyCase page_notify_cases[] = {
    {"no event", {page_notify_control, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, 0u, 0u, 0, {-1, 0}, {-1, 0}, 0u, 0, 0, 0, 0},
    {"tab shows its page", {page_notify_control, 0}, {page_notify_note, 0}, {-1, 0}, {page_notify_page_b, 0}, {page_notify_slots, 0}, {page_notify_slots, 8}, {{-1, 0}, {page_notify_pair, 0}}, {page_notify_page_a, 0}, {page_notify_tab, 0}, 0u, 1u, 1, {page_notify_tab, 0}, {-1, 0}, 0u, 0, 3, 0, 0},
    {"unknown tab", {page_notify_control, 0}, {page_notify_note, 0}, {-1, 0}, {page_notify_page_b, 0}, {page_notify_slots, 0}, {page_notify_slots, 8}, {{-1, 0}, {page_notify_pair, 0}}, {page_notify_page_a, 0}, {page_notify_page_b, 0}, 0u, 1u, 1, {page_notify_tab, 0}, {-1, 0}, 0u, 3, 0, 0, 0},
    {"other event to the parent", {page_notify_control, 0}, {page_notify_note, 0}, {page_notify_parent_obj, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, 0u, 0u, 2, {page_notify_tab, 0}, {page_notify_table, 0}, 4198400u, 3, 0, 0, 1},
    {"other event and no parent", {page_notify_control, 0}, {page_notify_note, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, 0u, 0u, 2, {page_notify_tab, 0}, {-1, 0}, 0u, 3, 0, 1, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageNotifyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageNotifyChange page_notify_changes[] = {
    {page_notify_control, 122, 0x13},
    {page_notify_page_a, 20, 0x01},
    {page_notify_page_b, 20, 0x00},
};
enum PageNotifyCalled : uint8_t { page_notify_calls_notify };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageNotifyCall {
    PageNotifyCalled called{};
    uint8_t argument_count{};
    PageNotifyRef arguments[2]{};
    PageNotifyRef result{};
};
inline constexpr PageNotifyCall page_notify_calls[] = {
    {page_notify_calls_notify, 2, {{page_notify_parent_obj, 0}, {page_notify_note, 0}}, {-1, 0}},
};
// End of reference cases yxnrwnssms.
// Reference cases, generated: set pkmmsnzgvh, 9 cases. Do not edit by hand.
enum CycleFocusBuffer : int8_t { cycle_focus_control, cycle_focus_slots, cycle_focus_child_a, cycle_focus_child_b, cycle_focus_parent_obj, cycle_focus_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CycleFocusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CycleFocusCase {
    const char* name{};
    CycleFocusRef page{};
    CycleFocusRef child{};
    uint32_t flag{};
    CycleFocusRef control_parent{};
    CycleFocusRef control_children_begin{};
    CycleFocusRef control_children_end{};
    CycleFocusRef slots_entries[4]{};
    CycleFocusRef child_a_calls{};
    CycleFocusRef child_b_calls{};
    CycleFocusRef parent_obj_calls{};
    uint32_t methods_focus{};
    uint32_t result{};
    /// Index into cycle_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr CycleFocusCase cycle_focus_cases[] = {
    {"no children and no parent", {cycle_focus_control, 0}, {-1, 0}, 0u, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, {-1, 0}, 13419280u, 0u, 0, 0},
    {"no children asks the parent", {cycle_focus_control, 0}, {-1, 0}, 7u, {cycle_focus_parent_obj, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, {cycle_focus_methods, 0}, 13419280u, 9u, 0, 1},
    {"forward walks both", {cycle_focus_control, 0}, {-1, 0}, 0u, {-1, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 8}, {{cycle_focus_child_a, 0}, {cycle_focus_child_b, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, {-1, 0}, 13419280u, 9u, 1, 2},
    {"forward starts after the match", {cycle_focus_control, 0}, {cycle_focus_child_a, 0}, 0u, {cycle_focus_parent_obj, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 8}, {{cycle_focus_child_a, 0}, {cycle_focus_child_b, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, 13419280u, 0u, 3, 2},
    {"high byte does not reverse", {cycle_focus_control, 0}, {-1, 0}, 256u, {-1, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 4}, {{cycle_focus_child_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {-1, 0}, {-1, 0}, 13419280u, 4u, 5, 1},
    {"backward passes the whole flag", {cycle_focus_control, 0}, {-1, 0}, 257u, {cycle_focus_parent_obj, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 4}, {{cycle_focus_child_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {-1, 0}, {cycle_focus_methods, 0}, 13419280u, 0u, 6, 2},
    {"backward from the first child asks the parent", {cycle_focus_control, 0}, {cycle_focus_child_a, 0}, 1u, {cycle_focus_parent_obj, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 8}, {{cycle_focus_child_a, 0}, {cycle_focus_child_b, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, 13419280u, 5u, 8, 1},
    {"backward from the second child asks the first", {cycle_focus_control, 0}, {cycle_focus_child_b, 0}, 1u, {cycle_focus_parent_obj, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 8}, {{cycle_focus_child_a, 0}, {cycle_focus_child_b, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, {cycle_focus_methods, 0}, 13419280u, 5u, 9, 1},
    {"an empty list asks the parent", {cycle_focus_control, 0}, {-1, 0}, 0u, {cycle_focus_parent_obj, 0}, {cycle_focus_slots, 0}, {cycle_focus_slots, 0}, {{cycle_focus_child_a, 0}, {-1, 0}, {-1, 0}, {-1, 0}}, {cycle_focus_methods, 0}, {-1, 0}, {cycle_focus_methods, 0}, 13419280u, 6u, 10, 1},
};
enum CycleFocusCalled : uint8_t { cycle_focus_calls_focus };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CycleFocusCall {
    CycleFocusCalled called{};
    uint8_t argument_count{};
    CycleFocusRef arguments[3]{};
    CycleFocusRef result{};
};
inline constexpr CycleFocusCall cycle_focus_calls[] = {
    {cycle_focus_calls_focus, 3, {{cycle_focus_parent_obj, 0}, {cycle_focus_control, 0}, {-1, 7}}, {-1, 9}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_a, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 0}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_b, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 9}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_b, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 0}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_parent_obj, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 0}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_a, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 4}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_a, 0}, {cycle_focus_control, 0}, {-1, 257}}, {-1, 0}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_parent_obj, 0}, {cycle_focus_control, 0}, {-1, 257}}, {-1, 0}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_parent_obj, 0}, {cycle_focus_control, 0}, {-1, 1}}, {-1, 5}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_child_a, 0}, {cycle_focus_control, 0}, {-1, 1}}, {-1, 5}},
    {cycle_focus_calls_focus, 3, {{cycle_focus_parent_obj, 0}, {cycle_focus_control, 0}, {-1, 0}}, {-1, 6}},
};
// End of reference cases pkmmsnzgvh.
// Reference cases, generated: set jzztzhswnq, 2 cases. Do not edit by hand.
enum PageLoadBuffer : int8_t { page_load_control, page_load_source, page_load_kids, page_load_child, page_load_slots, page_load_child_b, page_load_col_a, page_load_col_b, page_load_pair };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageLoadCase {
    const char* name{};
    PageLoadRef page{};
    PageLoadRef stream{};
    PageLoadRef control_children_begin{};
    PageLoadRef control_pages_begin{};
    PageLoadRef control_pages_end{};
    PageLoadRef control_pages_cap{};
    PageLoadRef kids_entries[2]{};
    PageLoadRef result{};
    /// Index into page_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageLoadCase page_load_cases[] = {
    {"no pairs", {page_load_control, 0}, {page_load_source, 0}, {page_load_kids, 0}, {page_load_slots, 0}, {page_load_slots, 0}, {page_load_slots, 16}, {{page_load_child, 0}, {-1, 0}}, {page_load_control, 0}, 0, 4, 0, 6},
    {"one pair", {page_load_control, 0}, {page_load_source, 0}, {page_load_kids, 0}, {page_load_slots, 0}, {page_load_slots, 0}, {page_load_slots, 16}, {{page_load_child, 0}, {page_load_child_b, 0}}, {page_load_control, 0}, 4, 25, 6, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageLoadChange page_load_changes[] = {
    {page_load_control, 121, 0x00},
    {page_load_control, 122, 0x13},
    {page_load_control, 123, 0x00},
    {page_load_control, 124, 0x38},
    {page_load_control, 121, 0x00},
    {page_load_control, 122, 0x15},
    {page_load_control, 123, 0x00},
    {page_load_control, 124, 0x38},
    {page_load_control, 133, 0x04},
    {page_load_slots, 0, 0x00},
    {page_load_slots, 1, 0x18},
    {page_load_slots, 2, 0x00},
    {page_load_slots, 3, 0x38},
    {page_load_col_a, 0, 0x01},
    {page_load_col_a, 1, 0x00},
    {page_load_col_a, 2, 0x00},
    {page_load_col_a, 3, 0x00},
    {page_load_col_b, 0, 0x01},
    {page_load_col_b, 1, 0x00},
    {page_load_col_b, 2, 0x00},
    {page_load_col_b, 3, 0x00},
    {page_load_pair, 0, 0x00},
    {page_load_pair, 1, 0x15},
    {page_load_pair, 2, 0x00},
    {page_load_pair, 3, 0x38},
    {page_load_pair, 4, 0x00},
    {page_load_pair, 5, 0x15},
    {page_load_pair, 6, 0x00},
    {page_load_pair, 7, 0x38},
};
enum PageLoadCalled : uint8_t { page_load_calls_read_integer, page_load_calls_load_panel, page_load_calls_release_storage, page_load_calls_new, page_load_calls_alloc };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageLoadCall {
    PageLoadCalled called{};
    uint8_t argument_count{};
    PageLoadRef arguments[2]{};
    PageLoadRef result{};
};
inline constexpr PageLoadCall page_load_calls[] = {
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_load_panel, 2, {{page_load_control, 0}, {page_load_source, 0}}, {-1, 0}},
    {page_load_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_load_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {-2, 0}}, {-1, 0}},
    {page_load_calls_new, 1, {{-1, 4}}, {page_load_col_a, 0}},
    {page_load_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_load_calls_new, 1, {{-1, 4}}, {page_load_col_b, 0}},
    {page_load_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {page_load_col_a, 0}}, {-1, 0}},
    {page_load_calls_read_integer, 2, {{page_load_source, 0}, {page_load_col_b, 0}}, {-1, 0}},
    {page_load_calls_load_panel, 2, {{page_load_control, 0}, {page_load_source, 0}}, {-1, 0}},
    {page_load_calls_alloc, 1, {{-1, 8}}, {page_load_pair, 0}},
    {page_load_calls_release_storage, 1, {{page_load_col_b, 0}}, {-1, 0}},
    {page_load_calls_release_storage, 1, {{page_load_col_a, 0}}, {-1, 0}},
};
// End of reference cases jzztzhswnq.
// Reference cases, generated: set svghvzzrsg, 4 cases. Do not edit by hand.
enum PageWriteBuffer : int8_t { page_write_control, page_write_kids, page_write_child, page_write_source, page_write_adjust, page_write_buf, page_write_bufcalls, page_write_mark_stream, page_write_child_b, page_write_slots, page_write_pair, page_write_col_a, page_write_col_b };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PageWriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PageWriteCase {
    const char* name{};
    PageWriteRef page{};
    PageWriteRef stream{};
    PageWriteRef control_children_begin{};
    PageWriteRef control_children_end{};
    PageWriteRef control_current_page{};
    PageWriteRef control_pages_begin{};
    PageWriteRef control_pages_end{};
    PageWriteRef kids_entries[2]{};
    PageWriteRef source_calls{};
    uint32_t source_state{};
    uint32_t source_shifted_state{};
    PageWriteRef source_buffer{};
    PageWriteRef source_shifted_buffer{};
    int32_t adjust_adjustment{};
    PageWriteRef buf_calls{};
    uint32_t bufcalls_position{};
    PageWriteRef slots_entries[2]{};
    PageWriteRef pair_page{};
    PageWriteRef pair_tab{};
    uint32_t result{};
    /// Index into page_write_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into page_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PageWriteCase page_write_cases[] = {
    {"no pages", {page_write_control, 0}, {page_write_source, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {-1, 0}, {{-1, 0}, {-1, 0}}, {page_write_adjust, 0}, 0u, 0u, {page_write_buf, 0}, {-1, 0}, 0, {page_write_bufcalls, 0}, 9531152u, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, 0u, 0, 0, 0, 12},
    {"current is the first child", {page_write_control, 0}, {page_write_source, 0}, {page_write_kids, 0}, {page_write_kids, 4}, {page_write_child, 0}, {-1, 0}, {-1, 0}, {{page_write_child, 0}, {-1, 0}}, {page_write_adjust, 0}, 0u, 0u, {page_write_buf, 0}, {-1, 0}, 0, {page_write_bufcalls, 0}, 9531152u, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, 0u, 0, 0, 12, 12},
    {"one pair", {page_write_control, 0}, {page_write_source, 0}, {page_write_kids, 0}, {page_write_kids, 8}, {page_write_child, 0}, {page_write_slots, 0}, {page_write_slots, 4}, {{page_write_child, 0}, {page_write_child_b, 0}}, {page_write_adjust, 0}, 0u, 0u, {page_write_buf, 0}, {-1, 0}, 0, {page_write_bufcalls, 0}, 9531152u, {{page_write_pair, 0}, {-1, 0}}, {page_write_child_b, 0}, {page_write_child, 0}, 0u, 0, 8, 24, 20},
    {"a tab that is not a child", {page_write_control, 0}, {page_write_source, 0}, {page_write_kids, 0}, {page_write_kids, 8}, {page_write_child, 0}, {page_write_slots, 0}, {page_write_slots, 4}, {{page_write_child, 0}, {page_write_child_b, 0}}, {page_write_adjust, 0}, 0u, 0u, {page_write_buf, 0}, {-1, 0}, 0, {page_write_bufcalls, 0}, 9531152u, {{page_write_pair, 0}, {-1, 0}}, {page_write_child_b, 0}, {page_write_pair, 0}, 0u, 8, 8, 44, 20},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PageWriteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PageWriteChange page_write_changes[] = {
    {page_write_col_a, 0, 0x01},
    {page_write_col_a, 1, 0x00},
    {page_write_col_a, 2, 0x00},
    {page_write_col_a, 3, 0x00},
    {page_write_col_b, 0, 0x00},
    {page_write_col_b, 1, 0x00},
    {page_write_col_b, 2, 0x00},
    {page_write_col_b, 3, 0x00},
    {page_write_col_a, 0, 0x01},
    {page_write_col_a, 1, 0x00},
    {page_write_col_a, 2, 0x00},
    {page_write_col_a, 3, 0x00},
    {page_write_col_b, 0, 0xff},
    {page_write_col_b, 1, 0xff},
    {page_write_col_b, 2, 0xff},
    {page_write_col_b, 3, 0xff},
};
enum PageWriteCalled : uint8_t { page_write_calls_write_integer, page_write_calls_write_mark, page_write_calls_write_field_byte, page_write_calls_write_line, page_write_calls_position, page_write_calls_report_state, page_write_calls_set_stream_state, page_write_calls_write_panel, page_write_calls_release_storage, page_write_calls_new };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PageWriteCall {
    PageWriteCalled called{};
    uint8_t argument_count{};
    PageWriteRef arguments[3]{};
    PageWriteRef result{};
};
inline constexpr PageWriteCall page_write_calls[] = {
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 4294967295}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_line, 2, {{page_write_source, 0}, {-1, 10}}, {-1, 0}},
    {page_write_calls_position, 1, {{page_write_buf, 0}}, {-1, 0}},
    {page_write_calls_set_stream_state, 3, {{page_write_source, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {page_write_calls_write_panel, 2, {{page_write_control, 0}, {page_write_source, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_line, 2, {{page_write_source, 0}, {-1, 10}}, {-1, 0}},
    {page_write_calls_position, 1, {{page_write_buf, 0}}, {-1, 4294967295}},
    {page_write_calls_set_stream_state, 3, {{page_write_source, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {page_write_calls_write_panel, 2, {{page_write_control, 0}, {page_write_source, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_new, 1, {{-1, 4}}, {page_write_col_a, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_new, 1, {{-1, 4}}, {page_write_col_b, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_line, 2, {{page_write_source, 0}, {-1, 10}}, {-1, 0}},
    {page_write_calls_position, 1, {{page_write_buf, 0}}, {-1, 0}},
    {page_write_calls_set_stream_state, 3, {{page_write_source, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {page_write_calls_write_panel, 2, {{page_write_control, 0}, {page_write_source, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{page_write_col_b, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{page_write_col_a, 0}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_new, 1, {{-1, 4}}, {page_write_col_a, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_new, 1, {{-1, 4}}, {page_write_col_b, 0}},
    {page_write_calls_release_storage, 1, {{-1, 0}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 0}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 1}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_integer, 2, {{page_write_source, 0}, {-1, 4294967295}}, {page_write_source, 0}},
    {page_write_calls_write_mark, 2, {{page_write_source, 0}, {-1, 32}}, {-1, 0}},
    {page_write_calls_write_line, 2, {{page_write_source, 0}, {-1, 10}}, {-1, 0}},
    {page_write_calls_position, 1, {{page_write_buf, 0}}, {-1, 0}},
    {page_write_calls_set_stream_state, 3, {{page_write_source, 0}, {-1, 0}, {-1, 0}}, {-1, 0}},
    {page_write_calls_write_panel, 2, {{page_write_control, 0}, {page_write_source, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{page_write_col_b, 0}}, {-1, 0}},
    {page_write_calls_release_storage, 1, {{page_write_col_a, 0}}, {-1, 0}},
};
// End of reference cases svghvzzrsg.
// Reference cases, generated: set vqrpzwqmmy, 1 case. Do not edit by hand.
enum IwindowLoadBuffer : int8_t { iwindow_load_wnd, iwindow_load_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwindowLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwindowLoadCase {
    const char* name{};
    IwindowLoadRef window{};
    IwindowLoadRef stream{};
    IwindowLoadRef result{};
    /// Index into iwindow_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into iwindow_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IwindowLoadCase iwindow_load_cases[] = {
    {"eight stored words", {iwindow_load_wnd, 0}, {iwindow_load_source, 0}, {iwindow_load_wnd, 0}, 0, 33, 0, 11},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IwindowLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr IwindowLoadChange iwindow_load_changes[] = {
    {iwindow_load_wnd, 121, 0x2a},
    {iwindow_load_wnd, 122, 0x00},
    {iwindow_load_wnd, 123, 0x00},
    {iwindow_load_wnd, 124, 0x00},
    {iwindow_load_wnd, 125, 0x2a},
    {iwindow_load_wnd, 126, 0x00},
    {iwindow_load_wnd, 127, 0x00},
    {iwindow_load_wnd, 128, 0x00},
    {iwindow_load_wnd, 129, 0x2a},
    {iwindow_load_wnd, 130, 0x00},
    {iwindow_load_wnd, 131, 0x00},
    {iwindow_load_wnd, 132, 0x00},
    {iwindow_load_wnd, 133, 0x2a},
    {iwindow_load_wnd, 134, 0x00},
    {iwindow_load_wnd, 135, 0x00},
    {iwindow_load_wnd, 136, 0x00},
    {iwindow_load_wnd, 137, 0x2a},
    {iwindow_load_wnd, 138, 0x00},
    {iwindow_load_wnd, 139, 0x00},
    {iwindow_load_wnd, 140, 0x00},
    {iwindow_load_wnd, 141, 0x2a},
    {iwindow_load_wnd, 142, 0x00},
    {iwindow_load_wnd, 143, 0x00},
    {iwindow_load_wnd, 144, 0x00},
    {iwindow_load_wnd, 145, 0x2a},
    {iwindow_load_wnd, 146, 0x00},
    {iwindow_load_wnd, 147, 0x00},
    {iwindow_load_wnd, 148, 0x00},
    {iwindow_load_wnd, 149, 0x2a},
    {iwindow_load_wnd, 150, 0x00},
    {iwindow_load_wnd, 151, 0x00},
    {iwindow_load_wnd, 152, 0x00},
    {iwindow_load_wnd, 153, 0x01},
};
enum IwindowLoadCalled : uint8_t { iwindow_load_calls_read_integer, iwindow_load_calls_read_byte, iwindow_load_calls_load_window };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IwindowLoadCall {
    IwindowLoadCalled called{};
    uint8_t argument_count{};
    IwindowLoadRef arguments[2]{};
    IwindowLoadRef result{};
};
inline constexpr IwindowLoadCall iwindow_load_calls[] = {
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {-2, 0}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 121}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 125}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 129}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 133}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 137}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 141}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 145}}, {-1, 0}},
    {iwindow_load_calls_read_integer, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 149}}, {-1, 0}},
    {iwindow_load_calls_read_byte, 2, {{iwindow_load_source, 0}, {iwindow_load_wnd, 153}}, {-1, 0}},
    {iwindow_load_calls_load_window, 2, {{iwindow_load_wnd, 0}, {iwindow_load_source, 0}}, {-1, 0}},
};
// End of reference cases vqrpzwqmmy.
// Reference cases, generated: set strmgqvvgv, 6 cases. Do not edit by hand.
enum IwndClassBuffer : int8_t { iwnd_class_text };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwndClassRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwndClassCase {
    const char* name{};
    IwndClassRef class_name{};
    uint32_t result{};
};
inline constexpr IwndClassCase iwnd_class_cases[] = {
    {"exact", {iwnd_class_text, 0}, 1u},
    {"longer", {iwnd_class_text, 0}, 4294967040u},
    {"shorter", {iwnd_class_text, 0}, 0u},
    {"lower", {iwnd_class_text, 0}, 4294967040u},
    {"empty", {iwnd_class_text, 0}, 0u},
    {"absent", {-1, 0}, 0u},
};
// End of reference cases strmgqvvgv.
// Reference cases, generated: set vpvgggqmqj, 6 cases. Do not edit by hand.
enum IwndFocusBuffer : int8_t { iwnd_focus_frame, iwnd_focus_slots, iwnd_focus_kid_a, iwnd_focus_kid_b, iwnd_focus_parent_obj, iwnd_focus_table };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwndFocusRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwndFocusCase {
    const char* name{};
    IwndFocusRef self{};
    IwndFocusRef from{};
    uint32_t flag{};
    uint8_t frame_shown{};
    uint8_t frame_focusable{};
    IwndFocusRef frame_parent{};
    IwndFocusRef frame_children_begin{};
    IwndFocusRef frame_children_end{};
    uint8_t frame_minimized{};
    IwndFocusRef slots_entries[2]{};
    IwndFocusRef kid_a_calls{};
    IwndFocusRef kid_b_calls{};
    IwndFocusRef parent_obj_calls{};
    uint32_t table_focus{};
    IwndFocusRef result{};
    /// Index into iwnd_focus_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IwndFocusCase iwnd_focus_cases[] = {
    {"forward from none", {iwnd_focus_frame, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, {iwnd_focus_slots, 0}, {iwnd_focus_slots, 8}, 0u, {{iwnd_focus_kid_a, 0}, {iwnd_focus_kid_b, 0}}, {iwnd_focus_table, 0}, {iwnd_focus_table, 0}, {-1, 0}, 4198400u, {iwnd_focus_kid_b, 0}, 0, 2},
    {"backward from the first wraps", {iwnd_focus_frame, 0}, {iwnd_focus_kid_a, 0}, 1u, 0u, 0u, {-1, 0}, {iwnd_focus_slots, 0}, {iwnd_focus_slots, 8}, 0u, {{iwnd_focus_kid_a, 0}, {iwnd_focus_kid_b, 0}}, {iwnd_focus_table, 0}, {iwnd_focus_table, 0}, {-1, 0}, 4198400u, {iwnd_focus_kid_b, 0}, 2, 1},
    {"forward from the last wraps", {iwnd_focus_frame, 0}, {iwnd_focus_kid_b, 0}, 0u, 0u, 0u, {-1, 0}, {iwnd_focus_slots, 0}, {iwnd_focus_slots, 8}, 0u, {{iwnd_focus_kid_a, 0}, {iwnd_focus_kid_b, 0}}, {iwnd_focus_table, 0}, {iwnd_focus_table, 0}, {-1, 0}, 4198400u, {iwnd_focus_kid_a, 0}, 3, 1},
    {"all decline, shown and focusable", {iwnd_focus_frame, 0}, {-1, 0}, 0u, 1u, 1u, {-1, 0}, {iwnd_focus_slots, 0}, {iwnd_focus_slots, 8}, 0u, {{iwnd_focus_kid_a, 0}, {-1, 0}}, {iwnd_focus_table, 0}, {-1, 0}, {-1, 0}, 4198400u, {iwnd_focus_frame, 0}, 4, 1},
    {"minimised asks the parent forwards", {iwnd_focus_frame, 0}, {-1, 0}, 1u, 0u, 0u, {iwnd_focus_parent_obj, 0}, {iwnd_focus_slots, 0}, {iwnd_focus_slots, 8}, 1u, {{iwnd_focus_kid_a, 0}, {iwnd_focus_kid_b, 0}}, {-1, 0}, {-1, 0}, {iwnd_focus_table, 0}, 4198400u, {iwnd_focus_parent_obj, 0}, 5, 1},
    {"no children and no parent", {iwnd_focus_frame, 0}, {-1, 0}, 0u, 0u, 0u, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {{-1, 0}, {-1, 0}}, {-1, 0}, {-1, 0}, {-1, 0}, 0u, {-1, 0}, 6, 0},
};
enum IwndFocusCalled : uint8_t { iwnd_focus_calls_focus };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IwndFocusCall {
    IwndFocusCalled called{};
    uint8_t argument_count{};
    IwndFocusRef arguments[3]{};
    IwndFocusRef result{};
};
inline constexpr IwndFocusCall iwnd_focus_calls[] = {
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_kid_a, 0}, {iwnd_focus_frame, 0}, {-1, 0}}, {-1, 0}},
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_kid_b, 0}, {iwnd_focus_frame, 0}, {-1, 0}}, {iwnd_focus_kid_b, 0}},
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_kid_b, 0}, {iwnd_focus_frame, 0}, {-1, 1}}, {iwnd_focus_kid_b, 0}},
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_kid_a, 0}, {iwnd_focus_frame, 0}, {-1, 0}}, {iwnd_focus_kid_a, 0}},
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_kid_a, 0}, {iwnd_focus_frame, 0}, {-1, 0}}, {-1, 0}},
    {iwnd_focus_calls_focus, 3, {{iwnd_focus_parent_obj, 0}, {iwnd_focus_frame, 0}, {-1, 0}}, {iwnd_focus_parent_obj, 0}},
};
// End of reference cases vpvgggqmqj.
// Reference cases, generated: set hzjhjvmmjq, 5 cases. Do not edit by hand.
enum IwndMinimizeBuffer : int8_t { iwnd_minimize_frame, iwnd_minimize_source, iwnd_minimize_text, iwnd_minimize_note };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwndMinimizeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwndMinimizeCase {
    const char* name{};
    IwndMinimizeRef self{};
    IwndMinimizeRef note_ref{};
    uint8_t frame_minimized{};
    IwndMinimizeRef source_name{};
    int32_t note_code{};
    IwndMinimizeRef note_source{};
    /// Index into iwnd_minimize_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IwndMinimizeCase iwnd_minimize_cases[] = {
    {"no event", {iwnd_minimize_frame, 0}, {-1, 0}, 0u, {-1, 0}, 0, {-1, 0}, 0, 0},
    {"button activated", {iwnd_minimize_frame, 0}, {iwnd_minimize_note, 0}, 0u, {iwnd_minimize_text, 0}, 1, {iwnd_minimize_source, 0}, 0, 1},
    {"button other code", {iwnd_minimize_frame, 0}, {iwnd_minimize_note, 0}, 0u, {iwnd_minimize_text, 0}, 2, {iwnd_minimize_source, 0}, 1, 0},
    {"already minimised", {iwnd_minimize_frame, 0}, {iwnd_minimize_note, 0}, 1u, {iwnd_minimize_text, 0}, 1, {iwnd_minimize_source, 0}, 1, 0},
    {"another child", {iwnd_minimize_frame, 0}, {iwnd_minimize_note, 0}, 0u, {iwnd_minimize_text, 0}, 1, {iwnd_minimize_source, 0}, 1, 0},
};
enum IwndMinimizeCalled : uint8_t { iwnd_minimize_calls_minimize };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IwndMinimizeCall {
    IwndMinimizeCalled called{};
    uint8_t argument_count{};
    IwndMinimizeRef arguments[1]{};
    IwndMinimizeRef result{};
};
inline constexpr IwndMinimizeCall iwnd_minimize_calls[] = {
    {iwnd_minimize_calls_minimize, 1, {{iwnd_minimize_frame, 0}}, {-1, 0}},
};
// End of reference cases hzjhjvmmjq.
// Reference cases, generated: set spyqqrtzsg, 3 cases. Do not edit by hand.
enum BeginDragBuffer : int8_t { begin_drag_frame, begin_drag_table, begin_drag_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginDragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BeginDragCase {
    const char* name{};
    BeginDragRef self{};
    BeginDragRef msg_ref{};
    BeginDragRef frame_calls{};
    uint8_t frame_dragging{};
    int32_t frame_anchor_x{};
    int32_t frame_anchor_y{};
    uint32_t table_contains{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into begin_drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr BeginDragCase begin_drag_cases[] = {
    {"press inside", {begin_drag_frame, 0}, {begin_drag_msg, 0}, {begin_drag_table, 0}, 0u, 3, 4, 4198400u, 31, 41, 1u, 0, 3, 0, 2},
    {"press outside", {begin_drag_frame, 0}, {begin_drag_msg, 0}, {begin_drag_table, 0}, 0u, 3, 4, 4198400u, 31, 41, 1u, 3, 0, 2, 1},
    {"no message", {begin_drag_frame, 0}, {-1, 0}, {begin_drag_table, 0}, 0u, 0, 0, 4198400u, 0, 0, 0u, 3, 0, 3, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BeginDragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BeginDragChange begin_drag_changes[] = {
    {begin_drag_frame, 154, 0x01},
    {begin_drag_frame, 155, 0x1f},
    {begin_drag_frame, 159, 0x29},
};
enum BeginDragCalled : uint8_t { begin_drag_calls_contains, begin_drag_calls_capture };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BeginDragCall {
    BeginDragCalled called{};
    uint8_t argument_count{};
    BeginDragRef arguments[3]{};
    BeginDragRef result{};
};
inline constexpr BeginDragCall begin_drag_calls[] = {
    {begin_drag_calls_contains, 3, {{begin_drag_frame, 0}, {-1, 31}, {-1, 41}}, {-1, 1}},
    {begin_drag_calls_capture, 1, {{begin_drag_frame, 0}}, {-1, 0}},
    {begin_drag_calls_contains, 3, {{begin_drag_frame, 0}, {-1, 31}, {-1, 41}}, {-1, 0}},
};
// End of reference cases spyqqrtzsg.
// Reference cases, generated: set zppsspxygy, 6 cases. Do not edit by hand.
enum DragBuffer : int8_t { drag_frame, drag_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DragRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DragCase {
    const char* name{};
    DragRef self{};
    DragRef msg_ref{};
    int32_t frame_left{};
    int32_t frame_top{};
    int32_t frame_width{};
    int32_t frame_height{};
    uint8_t frame_minimized{};
    uint8_t frame_dragging{};
    int32_t frame_anchor_x{};
    int32_t frame_anchor_y{};
    int32_t msg_x{};
    int32_t msg_y{};
    uint8_t result{};
    /// Index into drag_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into drag_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr DragCase drag_cases[] = {
    {"no message", {drag_frame, 0}, {-1, 0}, 0, 0, 0, 0, 0u, 1u, 0, 0, 0, 0, 0u, 0, 0, 0, 0},
    {"not dragging", {drag_frame, 0}, {drag_msg, 0}, 10, 20, 100, 50, 0u, 0u, 1, 2, 30, 40, 1u, 0, 0, 0, 0},
    {"open frame moves", {drag_frame, 0}, {drag_msg, 0}, 10, 20, 100, 50, 0u, 1u, 100, 100, 130, 90, 1u, 0, 4, 0, 2},
    {"open frame keeps five pixels", {drag_frame, 0}, {drag_msg, 0}, 500, 400, 100, 50, 0u, 1u, 100, 100, 700, 600, 1u, 4, 7, 2, 2},
    {"open frame keeps five pixels at the start", {drag_frame, 0}, {drag_msg, 0}, 10, 20, 100, 50, 0u, 1u, 300, 300, 0, 0, 1u, 11, 12, 4, 2},
    {"icon stays on the desktop", {drag_frame, 0}, {drag_msg, 0}, 10, 400, 32, 32, 1u, 1u, 50, 50, 20, 200, 1u, 23, 4, 6, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DragChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DragChange drag_changes[] = {
    {drag_frame, 4, 0x28},
    {drag_frame, 8, 0x0a},
    {drag_frame, 155, 0x82},
    {drag_frame, 159, 0x5a},
    {drag_frame, 4, 0x7b},
    {drag_frame, 5, 0x02},
    {drag_frame, 8, 0xdb},
    {drag_frame, 155, 0xbc},
    {drag_frame, 156, 0x02},
    {drag_frame, 159, 0x58},
    {drag_frame, 160, 0x02},
    {drag_frame, 4, 0xa1},
    {drag_frame, 5, 0xff},
    {drag_frame, 6, 0xff},
    {drag_frame, 7, 0xff},
    {drag_frame, 8, 0xd3},
    {drag_frame, 9, 0xff},
    {drag_frame, 10, 0xff},
    {drag_frame, 11, 0xff},
    {drag_frame, 155, 0x00},
    {drag_frame, 156, 0x00},
    {drag_frame, 159, 0x00},
    {drag_frame, 160, 0x00},
    {drag_frame, 4, 0x00},
    {drag_frame, 8, 0xc0},
    {drag_frame, 155, 0x14},
    {drag_frame, 159, 0xc8},
};
enum DragCalled : uint8_t { drag_calls_desktop_width, drag_calls_desktop_height };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DragCall {
    DragCalled called{};
    uint8_t argument_count{};
    DragRef arguments[1]{};
    DragRef result{};
};
inline constexpr DragCall drag_calls[] = {
    {drag_calls_desktop_width, 0, {}, {-1, 640}},
    {drag_calls_desktop_height, 0, {}, {-1, 480}},
    {drag_calls_desktop_width, 0, {}, {-1, 640}},
    {drag_calls_desktop_height, 0, {}, {-1, 480}},
    {drag_calls_desktop_width, 0, {}, {-1, 640}},
    {drag_calls_desktop_height, 0, {}, {-1, 480}},
    {drag_calls_desktop_height, 0, {}, {-1, 480}},
    {drag_calls_desktop_height, 0, {}, {-1, 480}},
};
// End of reference cases zppsspxygy.
// Reference cases, generated: set svwyxwwytn, 5 cases. Do not edit by hand.
enum HandleEnterBuffer : int8_t { handle_enter_frame, handle_enter_msg };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HandleEnterRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HandleEnterCase {
    const char* name{};
    HandleEnterRef self{};
    HandleEnterRef msg_ref{};
    uint8_t frame_minimized{};
    int32_t msg_key{};
    uint32_t result{};
    /// Index into handle_enter_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr HandleEnterCase handle_enter_cases[] = {
    {"no message", {handle_enter_frame, 0}, {-1, 0}, 0u, 0, 0u, 0, 0},
    {"enter on an open frame", {handle_enter_frame, 0}, {handle_enter_msg, 0}, 0u, 13, 939528448u, 0, 0},
    {"enter restores", {handle_enter_frame, 0}, {handle_enter_msg, 0}, 1u, 13, 1u, 0, 1},
    {"another key", {handle_enter_frame, 0}, {handle_enter_msg, 0}, 0u, 65, 1u, 1, 1},
    {"another key not handled", {handle_enter_frame, 0}, {handle_enter_msg, 0}, 1u, 27, 0u, 2, 1},
};
enum HandleEnterCalled : uint8_t { handle_enter_calls_default_key, handle_enter_calls_restore };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct HandleEnterCall {
    HandleEnterCalled called{};
    uint8_t argument_count{};
    HandleEnterRef arguments[2]{};
    HandleEnterRef result{};
};
inline constexpr HandleEnterCall handle_enter_calls[] = {
    {handle_enter_calls_restore, 1, {{handle_enter_frame, 0}}, {-1, 0}},
    {handle_enter_calls_default_key, 2, {{handle_enter_frame, 0}, {handle_enter_msg, 0}}, {-1, 1}},
    {handle_enter_calls_default_key, 2, {{handle_enter_frame, 0}, {handle_enter_msg, 0}}, {-1, 0}},
};
// End of reference cases svwyxwwytn.
// Reference cases, generated: set svspwrphnq, 1 case. Do not edit by hand.
enum IwndLoadBuffer : int8_t { iwnd_load_wnd, iwnd_load_source };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwndLoadRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwndLoadCase {
    const char* name{};
    IwndLoadRef window{};
    IwndLoadRef stream{};
    IwndLoadRef result{};
    /// Index into iwnd_load_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into iwnd_load_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IwndLoadCase iwnd_load_cases[] = {
    {"drag then the window", {iwnd_load_wnd, 0}, {iwnd_load_source, 0}, {iwnd_load_wnd, 0}, 0, 42, 0, 15},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IwndLoadChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr IwndLoadChange iwnd_load_changes[] = {
    {iwnd_load_wnd, 121, 0x2b},
    {iwnd_load_wnd, 122, 0x00},
    {iwnd_load_wnd, 123, 0x00},
    {iwnd_load_wnd, 124, 0x00},
    {iwnd_load_wnd, 125, 0x2b},
    {iwnd_load_wnd, 126, 0x00},
    {iwnd_load_wnd, 127, 0x00},
    {iwnd_load_wnd, 128, 0x00},
    {iwnd_load_wnd, 129, 0x2b},
    {iwnd_load_wnd, 130, 0x00},
    {iwnd_load_wnd, 131, 0x00},
    {iwnd_load_wnd, 132, 0x00},
    {iwnd_load_wnd, 133, 0x2b},
    {iwnd_load_wnd, 134, 0x00},
    {iwnd_load_wnd, 135, 0x00},
    {iwnd_load_wnd, 136, 0x00},
    {iwnd_load_wnd, 137, 0x2b},
    {iwnd_load_wnd, 138, 0x00},
    {iwnd_load_wnd, 139, 0x00},
    {iwnd_load_wnd, 140, 0x00},
    {iwnd_load_wnd, 141, 0x2b},
    {iwnd_load_wnd, 142, 0x00},
    {iwnd_load_wnd, 143, 0x00},
    {iwnd_load_wnd, 144, 0x00},
    {iwnd_load_wnd, 145, 0x2b},
    {iwnd_load_wnd, 146, 0x00},
    {iwnd_load_wnd, 147, 0x00},
    {iwnd_load_wnd, 148, 0x00},
    {iwnd_load_wnd, 149, 0x2b},
    {iwnd_load_wnd, 150, 0x00},
    {iwnd_load_wnd, 151, 0x00},
    {iwnd_load_wnd, 152, 0x00},
    {iwnd_load_wnd, 153, 0x01},
    {iwnd_load_wnd, 154, 0x01},
    {iwnd_load_wnd, 155, 0x2b},
    {iwnd_load_wnd, 156, 0x00},
    {iwnd_load_wnd, 157, 0x00},
    {iwnd_load_wnd, 158, 0x00},
    {iwnd_load_wnd, 159, 0x2b},
    {iwnd_load_wnd, 160, 0x00},
    {iwnd_load_wnd, 161, 0x00},
    {iwnd_load_wnd, 162, 0x00},
};
enum IwndLoadCalled : uint8_t { iwnd_load_calls_read_integer, iwnd_load_calls_read_byte, iwnd_load_calls_load_window };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IwndLoadCall {
    IwndLoadCalled called{};
    uint8_t argument_count{};
    IwndLoadRef arguments[2]{};
    IwndLoadRef result{};
};
inline constexpr IwndLoadCall iwnd_load_calls[] = {
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {-2, 0}}, {-1, 0}},
    {iwnd_load_calls_read_byte, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 154}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 155}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 159}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {-2, 0}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 121}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 125}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 129}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 133}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 137}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 141}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 145}}, {-1, 0}},
    {iwnd_load_calls_read_integer, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 149}}, {-1, 0}},
    {iwnd_load_calls_read_byte, 2, {{iwnd_load_source, 0}, {iwnd_load_wnd, 153}}, {-1, 0}},
    {iwnd_load_calls_load_window, 2, {{iwnd_load_wnd, 0}, {iwnd_load_source, 0}}, {-1, 0}},
};
// End of reference cases svspwrphnq.
// Reference cases, generated: set zgsgyxpgmp, 2 cases. Do not edit by hand.
enum IwndWriteBuffer : int8_t { iwnd_write_wnd, iwnd_write_source, iwnd_write_adjust, iwnd_write_buf, iwnd_write_bufcalls, iwnd_write_mark_stream };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IwndWriteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct IwndWriteCase {
    const char* name{};
    IwndWriteRef window{};
    IwndWriteRef stream{};
    uint8_t wnd_dragging{};
    int32_t wnd_anchor_x{};
    int32_t wnd_anchor_y{};
    IwndWriteRef source_calls{};
    uint32_t source_state{};
    uint32_t source_shifted_state{};
    IwndWriteRef source_buffer{};
    IwndWriteRef source_shifted_buffer{};
    int32_t adjust_adjustment{};
    IwndWriteRef buf_calls{};
    uint32_t bufcalls_position{};
    uint32_t result{};
    /// Index into iwnd_write_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr IwndWriteCase iwnd_write_cases[] = {
    {"anchors", {iwnd_write_wnd, 0}, {iwnd_write_source, 0}, 1u, 30, 40, {iwnd_write_adjust, 0}, 0u, 0u, {iwnd_write_buf, 0}, {-1, 0}, 0, {iwnd_write_bufcalls, 0}, 9531152u, 60u, 0, 11},
    {"full buffer", {iwnd_write_wnd, 0}, {iwnd_write_source, 0}, 1u, 30, 40, {iwnd_write_adjust, 0}, 0u, 0u, {iwnd_write_buf, 0}, {-1, 0}, 0, {iwnd_write_bufcalls, 0}, 9531152u, 60u, 11, 12},
};
enum IwndWriteCalled : uint8_t { iwnd_write_calls_write_integer, iwnd_write_calls_write_mark, iwnd_write_calls_write_field_byte, iwnd_write_calls_write_line, iwnd_write_calls_position, iwnd_write_calls_report_state, iwnd_write_calls_write_window };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IwndWriteCall {
    IwndWriteCalled called{};
    uint8_t argument_count{};
    IwndWriteRef arguments[3]{};
    IwndWriteRef result{};
};
inline constexpr IwndWriteCall iwnd_write_calls[] = {
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 1}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_field_byte, 2, {{iwnd_write_source, 0}, {-1, 1}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 30}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 40}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_line, 2, {{iwnd_write_source, 0}, {-1, 10}}, {-1, 0}},
    {iwnd_write_calls_position, 1, {{iwnd_write_buf, 0}}, {-1, 0}},
    {iwnd_write_calls_write_window, 2, {{iwnd_write_wnd, 0}, {iwnd_write_source, 0}}, {-1, 60}},
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 1}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_field_byte, 2, {{iwnd_write_source, 0}, {-1, 1}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 30}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_integer, 2, {{iwnd_write_source, 0}, {-1, 40}}, {iwnd_write_source, 0}},
    {iwnd_write_calls_write_mark, 2, {{iwnd_write_source, 0}, {-1, 32}}, {-1, 0}},
    {iwnd_write_calls_write_line, 2, {{iwnd_write_source, 0}, {-1, 10}}, {-1, 0}},
    {iwnd_write_calls_position, 1, {{iwnd_write_buf, 0}}, {-1, 4294967295}},
    {iwnd_write_calls_report_state, 3, {{iwnd_write_source, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {iwnd_write_calls_write_window, 2, {{iwnd_write_wnd, 0}, {iwnd_write_source, 0}}, {-1, 60}},
};
// End of reference cases zgsgyxpgmp.
// Reference cases, generated: set zrmjzsjmsm, 2 cases. Do not edit by hand.
enum GuiInitBlankMainframeBuffer : int8_t { gui_init_blank_mainframe_frame };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GuiInitBlankMainframeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GuiInitBlankMainframeCase {
    const char* name{};
    GuiInitBlankMainframeRef record{};
    GuiInitBlankMainframeRef result{};
    /// Index into gui_init_blank_mainframe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GuiInitBlankMainframeCase gui_init_blank_mainframe_cases[] = {
    {"marked", {gui_init_blank_mainframe_frame, 0}, {gui_init_blank_mainframe_frame, 0}, 0, 112},
    {"second", {gui_init_blank_mainframe_frame, 0}, {gui_init_blank_mainframe_frame, 0}, 112, 112},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GuiInitBlankMainframeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GuiInitBlankMainframeChange gui_init_blank_mainframe_changes[] = {
    {gui_init_blank_mainframe_frame, 0, 0x00},
    {gui_init_blank_mainframe_frame, 1, 0x00},
    {gui_init_blank_mainframe_frame, 2, 0x00},
    {gui_init_blank_mainframe_frame, 3, 0x00},
    {gui_init_blank_mainframe_frame, 4, 0x00},
    {gui_init_blank_mainframe_frame, 5, 0x00},
    {gui_init_blank_mainframe_frame, 6, 0x00},
    {gui_init_blank_mainframe_frame, 7, 0x00},
    {gui_init_blank_mainframe_frame, 8, 0x00},
    {gui_init_blank_mainframe_frame, 9, 0x00},
    {gui_init_blank_mainframe_frame, 10, 0x00},
    {gui_init_blank_mainframe_frame, 11, 0x00},
    {gui_init_blank_mainframe_frame, 12, 0x00},
    {gui_init_blank_mainframe_frame, 13, 0x00},
    {gui_init_blank_mainframe_frame, 14, 0x00},
    {gui_init_blank_mainframe_frame, 15, 0x00},
    {gui_init_blank_mainframe_frame, 16, 0x00},
    {gui_init_blank_mainframe_frame, 17, 0x00},
    {gui_init_blank_mainframe_frame, 18, 0x00},
    {gui_init_blank_mainframe_frame, 19, 0x00},
    {gui_init_blank_mainframe_frame, 20, 0x00},
    {gui_init_blank_mainframe_frame, 21, 0x00},
    {gui_init_blank_mainframe_frame, 22, 0x00},
    {gui_init_blank_mainframe_frame, 23, 0x00},
    {gui_init_blank_mainframe_frame, 24, 0x00},
    {gui_init_blank_mainframe_frame, 25, 0x00},
    {gui_init_blank_mainframe_frame, 26, 0x00},
    {gui_init_blank_mainframe_frame, 27, 0x00},
    {gui_init_blank_mainframe_frame, 28, 0x00},
    {gui_init_blank_mainframe_frame, 29, 0x00},
    {gui_init_blank_mainframe_frame, 30, 0x00},
    {gui_init_blank_mainframe_frame, 31, 0x00},
    {gui_init_blank_mainframe_frame, 32, 0x00},
    {gui_init_blank_mainframe_frame, 33, 0x00},
    {gui_init_blank_mainframe_frame, 34, 0x00},
    {gui_init_blank_mainframe_frame, 35, 0x00},
    {gui_init_blank_mainframe_frame, 80, 0x00},
    {gui_init_blank_mainframe_frame, 81, 0x00},
    {gui_init_blank_mainframe_frame, 82, 0x00},
    {gui_init_blank_mainframe_frame, 83, 0x00},
    {gui_init_blank_mainframe_frame, 84, 0x00},
    {gui_init_blank_mainframe_frame, 85, 0x00},
    {gui_init_blank_mainframe_frame, 86, 0x00},
    {gui_init_blank_mainframe_frame, 87, 0x00},
    {gui_init_blank_mainframe_frame, 88, 0x00},
    {gui_init_blank_mainframe_frame, 89, 0x00},
    {gui_init_blank_mainframe_frame, 90, 0x00},
    {gui_init_blank_mainframe_frame, 91, 0x00},
    {gui_init_blank_mainframe_frame, 92, 0x00},
    {gui_init_blank_mainframe_frame, 93, 0x00},
    {gui_init_blank_mainframe_frame, 94, 0x00},
    {gui_init_blank_mainframe_frame, 95, 0x00},
    {gui_init_blank_mainframe_frame, 96, 0x00},
    {gui_init_blank_mainframe_frame, 97, 0x00},
    {gui_init_blank_mainframe_frame, 98, 0x00},
    {gui_init_blank_mainframe_frame, 99, 0x00},
    {gui_init_blank_mainframe_frame, 100, 0x00},
    {gui_init_blank_mainframe_frame, 101, 0x00},
    {gui_init_blank_mainframe_frame, 102, 0x00},
    {gui_init_blank_mainframe_frame, 103, 0x00},
    {gui_init_blank_mainframe_frame, 104, 0x00},
    {gui_init_blank_mainframe_frame, 105, 0x00},
    {gui_init_blank_mainframe_frame, 106, 0x00},
    {gui_init_blank_mainframe_frame, 107, 0x00},
    {gui_init_blank_mainframe_frame, 108, 0x00},
    {gui_init_blank_mainframe_frame, 109, 0x00},
    {gui_init_blank_mainframe_frame, 110, 0x00},
    {gui_init_blank_mainframe_frame, 111, 0x00},
    {gui_init_blank_mainframe_frame, 112, 0x00},
    {gui_init_blank_mainframe_frame, 113, 0x00},
    {gui_init_blank_mainframe_frame, 114, 0x00},
    {gui_init_blank_mainframe_frame, 115, 0x00},
    {gui_init_blank_mainframe_frame, 116, 0x00},
    {gui_init_blank_mainframe_frame, 117, 0x00},
    {gui_init_blank_mainframe_frame, 118, 0x00},
    {gui_init_blank_mainframe_frame, 119, 0x00},
    {gui_init_blank_mainframe_frame, 120, 0x00},
    {gui_init_blank_mainframe_frame, 121, 0x00},
    {gui_init_blank_mainframe_frame, 122, 0x00},
    {gui_init_blank_mainframe_frame, 123, 0x00},
    {gui_init_blank_mainframe_frame, 124, 0x00},
    {gui_init_blank_mainframe_frame, 125, 0x00},
    {gui_init_blank_mainframe_frame, 126, 0x00},
    {gui_init_blank_mainframe_frame, 127, 0x00},
    {gui_init_blank_mainframe_frame, 128, 0x00},
    {gui_init_blank_mainframe_frame, 129, 0x00},
    {gui_init_blank_mainframe_frame, 130, 0x00},
    {gui_init_blank_mainframe_frame, 131, 0x00},
    {gui_init_blank_mainframe_frame, 132, 0x00},
    {gui_init_blank_mainframe_frame, 133, 0x00},
    {gui_init_blank_mainframe_frame, 134, 0x00},
    {gui_init_blank_mainframe_frame, 135, 0x00},
    {gui_init_blank_mainframe_frame, 136, 0x00},
    {gui_init_blank_mainframe_frame, 137, 0x00},
    {gui_init_blank_mainframe_frame, 138, 0x00},
    {gui_init_blank_mainframe_frame, 139, 0x00},
    {gui_init_blank_mainframe_frame, 140, 0x00},
    {gui_init_blank_mainframe_frame, 141, 0x00},
    {gui_init_blank_mainframe_frame, 142, 0x00},
    {gui_init_blank_mainframe_frame, 143, 0x00},
    {gui_init_blank_mainframe_frame, 144, 0x00},
    {gui_init_blank_mainframe_frame, 145, 0x00},
    {gui_init_blank_mainframe_frame, 146, 0x00},
    {gui_init_blank_mainframe_frame, 147, 0x00},
    {gui_init_blank_mainframe_frame, 148, 0x00},
    {gui_init_blank_mainframe_frame, 149, 0x00},
    {gui_init_blank_mainframe_frame, 150, 0x00},
    {gui_init_blank_mainframe_frame, 151, 0x00},
    {gui_init_blank_mainframe_frame, 152, 0x00},
    {gui_init_blank_mainframe_frame, 153, 0x00},
    {gui_init_blank_mainframe_frame, 154, 0x00},
    {gui_init_blank_mainframe_frame, 155, 0x00},
    {gui_init_blank_mainframe_frame, 0, 0x00},
    {gui_init_blank_mainframe_frame, 1, 0x00},
    {gui_init_blank_mainframe_frame, 2, 0x00},
    {gui_init_blank_mainframe_frame, 3, 0x00},
    {gui_init_blank_mainframe_frame, 4, 0x00},
    {gui_init_blank_mainframe_frame, 5, 0x00},
    {gui_init_blank_mainframe_frame, 6, 0x00},
    {gui_init_blank_mainframe_frame, 7, 0x00},
    {gui_init_blank_mainframe_frame, 8, 0x00},
    {gui_init_blank_mainframe_frame, 9, 0x00},
    {gui_init_blank_mainframe_frame, 10, 0x00},
    {gui_init_blank_mainframe_frame, 11, 0x00},
    {gui_init_blank_mainframe_frame, 12, 0x00},
    {gui_init_blank_mainframe_frame, 13, 0x00},
    {gui_init_blank_mainframe_frame, 14, 0x00},
    {gui_init_blank_mainframe_frame, 15, 0x00},
    {gui_init_blank_mainframe_frame, 16, 0x00},
    {gui_init_blank_mainframe_frame, 17, 0x00},
    {gui_init_blank_mainframe_frame, 18, 0x00},
    {gui_init_blank_mainframe_frame, 19, 0x00},
    {gui_init_blank_mainframe_frame, 20, 0x00},
    {gui_init_blank_mainframe_frame, 21, 0x00},
    {gui_init_blank_mainframe_frame, 22, 0x00},
    {gui_init_blank_mainframe_frame, 23, 0x00},
    {gui_init_blank_mainframe_frame, 24, 0x00},
    {gui_init_blank_mainframe_frame, 25, 0x00},
    {gui_init_blank_mainframe_frame, 26, 0x00},
    {gui_init_blank_mainframe_frame, 27, 0x00},
    {gui_init_blank_mainframe_frame, 28, 0x00},
    {gui_init_blank_mainframe_frame, 29, 0x00},
    {gui_init_blank_mainframe_frame, 30, 0x00},
    {gui_init_blank_mainframe_frame, 31, 0x00},
    {gui_init_blank_mainframe_frame, 32, 0x00},
    {gui_init_blank_mainframe_frame, 33, 0x00},
    {gui_init_blank_mainframe_frame, 34, 0x00},
    {gui_init_blank_mainframe_frame, 35, 0x00},
    {gui_init_blank_mainframe_frame, 80, 0x00},
    {gui_init_blank_mainframe_frame, 81, 0x00},
    {gui_init_blank_mainframe_frame, 82, 0x00},
    {gui_init_blank_mainframe_frame, 83, 0x00},
    {gui_init_blank_mainframe_frame, 84, 0x00},
    {gui_init_blank_mainframe_frame, 85, 0x00},
    {gui_init_blank_mainframe_frame, 86, 0x00},
    {gui_init_blank_mainframe_frame, 87, 0x00},
    {gui_init_blank_mainframe_frame, 88, 0x00},
    {gui_init_blank_mainframe_frame, 89, 0x00},
    {gui_init_blank_mainframe_frame, 90, 0x00},
    {gui_init_blank_mainframe_frame, 91, 0x00},
    {gui_init_blank_mainframe_frame, 92, 0x00},
    {gui_init_blank_mainframe_frame, 93, 0x00},
    {gui_init_blank_mainframe_frame, 94, 0x00},
    {gui_init_blank_mainframe_frame, 95, 0x00},
    {gui_init_blank_mainframe_frame, 96, 0x00},
    {gui_init_blank_mainframe_frame, 97, 0x00},
    {gui_init_blank_mainframe_frame, 98, 0x00},
    {gui_init_blank_mainframe_frame, 99, 0x00},
    {gui_init_blank_mainframe_frame, 100, 0x00},
    {gui_init_blank_mainframe_frame, 101, 0x00},
    {gui_init_blank_mainframe_frame, 102, 0x00},
    {gui_init_blank_mainframe_frame, 103, 0x00},
    {gui_init_blank_mainframe_frame, 104, 0x00},
    {gui_init_blank_mainframe_frame, 105, 0x00},
    {gui_init_blank_mainframe_frame, 106, 0x00},
    {gui_init_blank_mainframe_frame, 107, 0x00},
    {gui_init_blank_mainframe_frame, 108, 0x00},
    {gui_init_blank_mainframe_frame, 109, 0x00},
    {gui_init_blank_mainframe_frame, 110, 0x00},
    {gui_init_blank_mainframe_frame, 111, 0x00},
    {gui_init_blank_mainframe_frame, 112, 0x00},
    {gui_init_blank_mainframe_frame, 113, 0x00},
    {gui_init_blank_mainframe_frame, 114, 0x00},
    {gui_init_blank_mainframe_frame, 115, 0x00},
    {gui_init_blank_mainframe_frame, 116, 0x00},
    {gui_init_blank_mainframe_frame, 117, 0x00},
    {gui_init_blank_mainframe_frame, 118, 0x00},
    {gui_init_blank_mainframe_frame, 119, 0x00},
    {gui_init_blank_mainframe_frame, 120, 0x00},
    {gui_init_blank_mainframe_frame, 121, 0x00},
    {gui_init_blank_mainframe_frame, 122, 0x00},
    {gui_init_blank_mainframe_frame, 123, 0x00},
    {gui_init_blank_mainframe_frame, 124, 0x00},
    {gui_init_blank_mainframe_frame, 125, 0x00},
    {gui_init_blank_mainframe_frame, 126, 0x00},
    {gui_init_blank_mainframe_frame, 127, 0x00},
    {gui_init_blank_mainframe_frame, 128, 0x00},
    {gui_init_blank_mainframe_frame, 129, 0x00},
    {gui_init_blank_mainframe_frame, 130, 0x00},
    {gui_init_blank_mainframe_frame, 131, 0x00},
    {gui_init_blank_mainframe_frame, 132, 0x00},
    {gui_init_blank_mainframe_frame, 133, 0x00},
    {gui_init_blank_mainframe_frame, 134, 0x00},
    {gui_init_blank_mainframe_frame, 135, 0x00},
    {gui_init_blank_mainframe_frame, 136, 0x00},
    {gui_init_blank_mainframe_frame, 137, 0x00},
    {gui_init_blank_mainframe_frame, 138, 0x00},
    {gui_init_blank_mainframe_frame, 139, 0x00},
    {gui_init_blank_mainframe_frame, 140, 0x00},
    {gui_init_blank_mainframe_frame, 141, 0x00},
    {gui_init_blank_mainframe_frame, 142, 0x00},
    {gui_init_blank_mainframe_frame, 143, 0x00},
    {gui_init_blank_mainframe_frame, 144, 0x00},
    {gui_init_blank_mainframe_frame, 145, 0x00},
    {gui_init_blank_mainframe_frame, 146, 0x00},
    {gui_init_blank_mainframe_frame, 147, 0x00},
    {gui_init_blank_mainframe_frame, 148, 0x00},
    {gui_init_blank_mainframe_frame, 149, 0x00},
    {gui_init_blank_mainframe_frame, 150, 0x00},
    {gui_init_blank_mainframe_frame, 151, 0x00},
    {gui_init_blank_mainframe_frame, 152, 0x00},
    {gui_init_blank_mainframe_frame, 153, 0x00},
    {gui_init_blank_mainframe_frame, 154, 0x00},
    {gui_init_blank_mainframe_frame, 155, 0x00},
};
// End of reference cases zrmjzsjmsm.
// clang-format on

// ===========================================================================
// The owner: blocks in one arena, a reference being a byte address in it. A
// case's buffers sit where the recording placed them, so a reference the
// routine stores reads the same as the recorded bytes.

constexpr oa_ref32 arena_base = 0x38000000;
constexpr uint32_t arena_bytes = 0x8000;
constexpr uint32_t first_buffer = 0x1000;

struct Arena {
    alignas(16) uint8_t bytes[arena_bytes]{};
    uint32_t used{};
};

Arena g_arena;

void reset_arena() {
    std::memset(g_arena.bytes, 0, sizeof g_arena.bytes);
    g_arena.used = 16;
}

uint8_t* arena_byte(void*, oa_ref32 reference) {
    if (reference < arena_base || reference >= arena_base + arena_bytes) {
        std::fprintf(stderr, "a reference outside the arena: %08x\n", reference);
        std::abort();
    }
    return g_arena.bytes + (reference - arena_base);
}

bool in_arena(const void* record) {
    const auto* at = static_cast<const uint8_t*>(record);
    return at >= g_arena.bytes && at < g_arena.bytes + arena_bytes;
}

oa_ref32 arena_reference(void*, const void* byte) {
    if (!in_arena(byte)) {
        std::fprintf(stderr, "a record outside the arena\n");
        std::abort();
    }
    return arena_base + static_cast<oa_ref32>(static_cast<const uint8_t*>(byte) - g_arena.bytes);
}

oa_ref32 arena_take(uint32_t bytes) {
    const uint32_t start = (g_arena.used + 15u) & ~15u;
    if (start + bytes > arena_bytes) {
        std::abort();
    }
    g_arena.used = start + bytes;
    return arena_base + start;
}

template <class R>
R& record(oa_ref32 reference) {
    return *reinterpret_cast<R*>(arena_byte(nullptr, reference));
}

void put_word(oa_ref32 at, uint32_t value) {
    std::memcpy(arena_byte(nullptr, at), &value, sizeof value);
}

void put_text(oa_ref32 at, const char* text) {
    std::memcpy(arena_byte(nullptr, at), text, std::strlen(text) + 1);
}

/// A buffer of a case: its size and the byte it is filled with.
struct Spec {
    uint32_t size{};
    uint8_t fill{};
};

constexpr int32_t max_buffers = 14;
constexpr uint32_t max_bytes = 256;

struct Blocks {
    oa_ref32 at[max_buffers]{};
    uint32_t size[max_buffers]{};
    int32_t count{};
};

template <std::size_t N>
Blocks make_blocks(const Spec (&spec)[N]) {
    static_assert(N <= max_buffers);
    Blocks blocks{};
    uint32_t at = first_buffer;
    for (std::size_t i = 0; i < N; ++i) {
        blocks.at[i] = arena_base + at;
        blocks.size[i] = spec[i].size;
        std::memset(arena_byte(nullptr, blocks.at[i]), spec[i].fill, spec[i].size);
        at += (spec[i].size + 0x10fu) & ~0xffu;
    }
    g_arena.used = at;
    blocks.count = static_cast<int32_t>(N);
    return blocks;
}

// A recorded reference: a buffer and an offset, -1 a plain number, -2 the
// caller's stack (any value), -3 the game's own data.
constexpr int64_t any_value = INT64_MIN;

template <class Ref>
oa_ref32 ref_of(const Blocks& blocks, const Ref& ref) {
    if (ref.buffer >= 0) {
        return blocks.at[ref.buffer] + static_cast<oa_ref32>(ref.offset);
    }
    return ref.buffer == -1 ? static_cast<oa_ref32>(ref.offset) : 0;
}

template <class Ref>
int64_t value_of(const Blocks& blocks, const Ref& ref) {
    if (ref.buffer >= 0) {
        return blocks.at[ref.buffer] + ref.offset;
    }
    return ref.buffer == -1 ? static_cast<int64_t>(static_cast<uint32_t>(ref.offset)) : any_value;
}

/// A recorded number as the 32-bit value the routine saw.
template <class Ref>
int32_t number_of(const Ref& ref) {
    return static_cast<int32_t>(static_cast<uint32_t>(ref.offset));
}

template <class Ref>
void put_ref(const Blocks& blocks, int32_t buffer, uint32_t offset, const Ref& ref) {
    put_word(blocks.at[buffer] + offset, ref_of(blocks, ref));
}

template <class Ref>
const char* text_at(const Blocks& blocks, const Ref& ref) {
    return ref.buffer >= 0 ? reinterpret_cast<const char*>(arena_byte(nullptr, ref_of(blocks, ref)))
                           : nullptr;
}

void expect(bool ok, const char* name, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "case \"%s\": %s\n", name, what);
    }
    OA_CHECK(ok);
}

// Copies of every buffer of a case, to compare with the recorded changes.
struct Images {
    uint8_t bytes[max_buffers][max_bytes]{};
};

void snapshot(const Blocks& blocks, Images& images) {
    for (int32_t i = 0; i < blocks.count; ++i) {
        std::memcpy(images.bytes[i], arena_byte(nullptr, blocks.at[i]), blocks.size[i]);
    }
}

/// The buffers hold the bytes they held before the call with the case's
/// recorded changes applied, and nothing else changed.
template <class Change, std::size_t N>
void check_changes(
    const Blocks& blocks,
    const Images& before,
    const Change (&changes)[N],
    uint32_t first,
    uint32_t count,
    const char* name
) {
    Images expected = before;
    for (uint32_t i = first; i < first + count; ++i) {
        expected.bytes[changes[i].buffer][changes[i].offset] = changes[i].value;
    }
    for (int32_t i = 0; i < blocks.count; ++i) {
        for (uint32_t at = 0; at < blocks.size[i]; ++at) {
            if (arena_byte(nullptr, blocks.at[i])[at] != expected.bytes[i][at]) {
                std::fprintf(stderr, "case \"%s\": buffer %d byte %u\n", name, i, at);
                OA_CHECK(false);
                return;
            }
        }
    }
}

/// No buffer changed.
void check_unchanged(const Blocks& blocks, const Images& before, const char* name) {
    for (int32_t i = 0; i < blocks.count; ++i) {
        expect(
            std::memcmp(arena_byte(nullptr, blocks.at[i]), before.bytes[i], blocks.size[i]) == 0,
            name,
            "no buffer changed"
        );
    }
}

// ===========================================================================
// The hooks: each call is checked against the next recorded one and answers
// what the recorded case answered.

enum class Hook : uint8_t {
    allocate,
    release,
    release_frame,
    load_one,
    load_indexed,
    frame_count,
    note_grid,
    release_sound,
    load_sound,
    set_child_sample,
    in_tree,
    construct_panel,
    destroy_panel,
    focus,
    read_frame,
    read_sound,
    load_gadget,
    load_panel,
    load_window,
    write_frame,
    write_sound,
    write_gadget,
    write_panel,
    write_window,
    handle,
    focus_target,
    notify,
    default_key_down,
    contains,
};

struct Expect {
    Hook hook{};
    int32_t argument_count{};
    int64_t arguments[4]{};
    int64_t result{};
};

struct Script {
    const char* name = "";
    Expect items[32]{};
    int32_t count = 0;
    int32_t next = 0;
    bool open = false; // an unscripted call answers 0 without failing
};

Script g_script;

void begin_script(const char* name) {
    g_script = Script{};
    g_script.name = name;
}

void push(Hook hook, std::initializer_list<int64_t> arguments, int64_t result) {
    Expect& e = g_script.items[g_script.count++];
    e.hook = hook;
    for (const int64_t argument : arguments) {
        e.arguments[e.argument_count++] = argument;
    }
    e.result = result;
}

int64_t take(Hook hook, std::initializer_list<int64_t> arguments) {
    if (g_script.open) {
        return 0;
    }
    if (g_script.next >= g_script.count) {
        expect(false, g_script.name, "a hook was asked after the last recorded call");
        return 0;
    }
    const Expect& e = g_script.items[g_script.next++];
    expect(e.hook == hook, g_script.name, "the hooks were asked in the recorded order");
    int32_t i = 0;
    for (const int64_t argument : arguments) {
        if (i < e.argument_count && e.arguments[i] != any_value && argument != any_value) {
            expect(
                e.arguments[i] == argument, g_script.name, "a hook's argument is the recorded one"
            );
        }
        ++i;
    }
    return e.result;
}

void end_script() {
    expect(g_script.next == g_script.count, g_script.name, "every recorded call was made");
}

int64_t ref_arg(const void* record) {
    if (record == nullptr) {
        return 0;
    }
    return in_arena(record) ? arena_reference(nullptr, record) : any_value;
}

// What a write hook puts in the text, so its place among the numbers shows.
// It goes to the buffer itself, so it shows after a failed flush too.
void mark_text(std::ostream& stream, char kind, int64_t value) {
    const std::string text =
        '<' + std::string(1, kind) + std::to_string(static_cast<int32_t>(value)) + '>';
    stream.rdbuf()->sputn(text.data(), static_cast<std::streamsize>(text.size()));
}

oa_ref32 g_page_calls = 0; // the call table the page control's hook returns

ToolkitStore arena_store(bool scripted) {
    ToolkitStore store;
    store.bytes = arena_byte;
    store.reference_of = arena_reference;
    if (scripted) {
        store.allocate = [](void*, uint32_t size) {
            return static_cast<oa_ref32>(take(Hook::allocate, {size}));
        };
        store.release = [](void*, oa_ref32 block) { take(Hook::release, {block}); };
    } else {
        store.allocate = [](void*, uint32_t size) { return arena_take(size); };
        store.release = [](void*, oa_ref32) {};
    }
    store.name_text = [](void*, oa_ref32 name) {
        return name == 0 ? nullptr : reinterpret_cast<char*>(arena_byte(nullptr, name));
    };
    return store;
}

GridPageHooks grid_hooks() {
    GridPageHooks h;
    h.records = arena_store(true);
    h.release_frame = [](void*, int32_t id) { take(Hook::release_frame, {id}); };
    h.load_one_frame = [](void*, const char* path, int32_t kind) {
        return static_cast<int32_t>(take(Hook::load_one, {ref_arg(path), kind}));
    };
    h.load_indexed_frame = [](void*, const char* a, const char* b, int32_t index, int32_t kind) {
        return static_cast<int32_t>(
            take(Hook::load_indexed, {ref_arg(a), ref_arg(b), index, kind})
        );
    };
    h.frame_count = [](void*, const char* a, const char* b, int32_t index) {
        return static_cast<int32_t>(take(Hook::frame_count, {ref_arg(a), ref_arg(b), index}));
    };
    h.note_grid = [](void*, KingdomsGridBox& grid) { take(Hook::note_grid, {ref_arg(&grid)}); };
    h.release_sound = [](void*, int32_t id) { take(Hook::release_sound, {id}); };
    h.load_sound = [](void*, const char* name) {
        return static_cast<int32_t>(take(Hook::load_sound, {ref_arg(name)}));
    };
    h.set_child_sample = [](void*, oa_ref32 child, int32_t index, const char* name) {
        take(Hook::set_child_sample, {child, index, ref_arg(name)});
    };
    h.in_child_tree = [](void*, KingdomsPageControl& page, oa_ref32 child) {
        return static_cast<uint8_t>(take(Hook::in_tree, {ref_arg(&page), child}));
    };
    h.construct_panel = [](void*, KingdomsWindow& window) {
        take(Hook::construct_panel, {ref_arg(&window)});
    };
    h.destroy_panel = [](void*, KingdomsWindow& window) {
        return static_cast<uint32_t>(take(Hook::destroy_panel, {ref_arg(&window)}));
    };
    h.page_calls = [](void*) { return g_page_calls; };
    h.focus = [](void*, oa_ref32 window, KingdomsPageControl& page, uint32_t flag) {
        return static_cast<int32_t>(take(Hook::focus, {window, ref_arg(&page), flag}));
    };
    h.read_frame = [](void*, std::istream&) {
        return static_cast<int32_t>(take(Hook::read_frame, {}));
    };
    h.read_sound = [](void*, std::istream&) {
        return static_cast<int32_t>(take(Hook::read_sound, {}));
    };
    h.load_gadget = [](void*, KingdomsWindow& window, std::istream&) {
        take(Hook::load_gadget, {ref_arg(&window)});
    };
    h.load_panel = [](void*, KingdomsWindow& window, std::istream&) {
        take(Hook::load_panel, {ref_arg(&window)});
    };
    h.load_window = [](void*, KingdomsWindow& window, std::istream&) {
        take(Hook::load_window, {ref_arg(&window)});
    };
    h.write_frame = [](void*, std::ostream& stream, int32_t id) {
        take(Hook::write_frame, {id});
        mark_text(stream, 'F', id);
    };
    h.write_sound = [](void*, std::ostream& stream, int32_t id) {
        take(Hook::write_sound, {id});
        mark_text(stream, 'S', id);
    };
    h.write_gadget = [](void*, const KingdomsWindow& window, std::ostream& stream) {
        mark_text(stream, 'G', 0);
        return static_cast<uint32_t>(take(Hook::write_gadget, {ref_arg(&window)}));
    };
    h.write_panel = [](void*, const KingdomsWindow& window, std::ostream& stream) {
        mark_text(stream, 'P', 0);
        return static_cast<uint32_t>(take(Hook::write_panel, {ref_arg(&window)}));
    };
    h.write_window_base = [](void*, const KingdomsWindow& window, std::ostream& stream) {
        mark_text(stream, 'W', 0);
        return static_cast<uint32_t>(take(Hook::write_window, {ref_arg(&window)}));
    };
    return h;
}

ToolkitHooks access_hooks() {
    ToolkitHooks h;
    h.handle = [](void*, oa_ref32 w, int32_t code, const WindowMessage* message) {
        return take(Hook::handle, {w, code, ref_arg(message)}) != 0;
    };
    h.focus_target = [](void*, oa_ref32 w, oa_ref32 from, bool backwards) {
        return static_cast<oa_ref32>(take(Hook::focus_target, {w, from, backwards ? 1 : 0}));
    };
    h.notify = [](void*, oa_ref32 w, const WindowNotify* note) {
        take(Hook::notify, {w, ref_arg(note)});
    };
    h.default_key_down = [](void*, oa_ref32 w, const WindowMessage* message) {
        return take(Hook::default_key_down, {w, ref_arg(message)}) != 0;
    };
    h.contains = [](void*, oa_ref32 w, int32_t x, int32_t y) {
        return take(Hook::contains, {w, x, y}) != 0;
    };
    h.refresh = [](void*, oa_ref32) {};
    return h;
}

/// A desktop of 640 by 480 pixels in the store, with its capture set so a
/// capture or a release shows.
constexpr int32_t desktop_width = 640;
constexpr int32_t desktop_height = 480;
constexpr oa_ref32 capture_mark = arena_base + 8;

oa_ref32 make_desktop() {
    const oa_ref32 desk = arena_take(sizeof(KingdomsUiBlock));
    auto& block = record<KingdomsUiBlock>(desk);
    block.leading[toolkit_rules::desktop_width_word] = desktop_width;
    block.leading[toolkit_rules::desktop_height_word] = desktop_height;
    block.leading[toolkit_rules::desktop_capture_word] = static_cast<int32_t>(capture_mark);
    return desk;
}

// A stream buffer whose flush fails when asked to, as a full buffer does.
class TextBuffer : public std::stringbuf {
  public:

    bool refuse_flush = false;

  protected:

    int sync() override { return refuse_flush ? -1 : 0; }
};

/// The text a save's recorded calls write: each number, each mark, each byte
/// field as a number, each name, the line end, and the marks of the hooks.
struct SaveText {
    std::string text;
    bool flush_failed = false;

    void number(int64_t value) { text += std::to_string(static_cast<int32_t>(value)); }

    void mark(int64_t value) { text += static_cast<char>(value); }

    void hook(char kind, int64_t value) {
        text += '<';
        text += kind;
        text += std::to_string(static_cast<int32_t>(value));
        text += '>';
    }
};

// ===========================================================================
// Grid box

void run_replace_frame() {
    constexpr Spec spec[] = {{173, 0x00}, {8, 0x00}, {8, 0x00}, {4, 0x00}};
    for (const ReplaceFrameCase& c : replace_frame_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[replace_frame_path_a], "pic");
        put_text(b.at[replace_frame_path_b], "b");
        record<KingdomsGridBox>(b.at[replace_frame_box]).frame = c.box_frame;
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const ReplaceFrameCall& call = replace_frame_calls[k];
            const auto arg = [&](int i) { return value_of(b, call.arguments[i]); };
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case replace_frame_calls_release_frame:
                push(Hook::release_frame, {arg(0)}, result);
                break;
            case replace_frame_calls_load_one:
                push(Hook::load_one, {arg(0), arg(1)}, result);
                break;
            case replace_frame_calls_load_indexed:
                push(Hook::load_indexed, {arg(0), arg(1), arg(2), arg(3)}, result);
                break;
            case replace_frame_calls_note_grid:
                push(Hook::note_grid, {arg(0)}, result);
                break;
            }
        }
        gui_replace_frame_id(
            record<KingdomsGridBox>(b.at[replace_frame_box]),
            text_at(b, c.first),
            text_at(b, c.second),
            grid_hooks()
        );
        end_script();
        check_changes(b, before, replace_frame_changes, c.first_change, c.change_count, c.name);
    }
}

void run_replace_child() {
    constexpr Spec spec[] = {{173, 0x00}, {16, 0x00}, {4, 0x00}, {8, 0x00}};
    for (const ReplaceChildCase& c : replace_child_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[replace_child_label], "hi");
        auto& grid = record<KingdomsGridBox>(b.at[replace_child_box]);
        grid.window.children_begin = ref_of(b, c.box_children_begin);
        grid.window.children_end = ref_of(b, c.box_children_end);
        grid.sound_first = c.box_sound_first;
        grid.sound_second = c.box_sound_second;
        grid.sound_third = c.box_sound_third;
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, replace_child_kids, 4 * i, c.kids_entries[i]);
        }
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const ReplaceChildCall& call = replace_child_calls[k];
            const auto arg = [&](int i) { return value_of(b, call.arguments[i]); };
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case replace_child_calls_release_sound:
                push(Hook::release_sound, {arg(0)}, result);
                break;
            case replace_child_calls_load_sound:
                push(Hook::load_sound, {arg(0)}, result);
                break;
            case replace_child_calls_set_child_sample:
                push(Hook::set_child_sample, {arg(0), arg(1), arg(2)}, result);
                break;
            }
        }
        gui_replace_page_child_id(grid, c.index, text_at(b, c.sound_name), grid_hooks());
        end_script();
        check_changes(b, before, replace_child_changes, c.first_change, c.change_count, c.name);
    }
}

void run_append_node() {
    constexpr Spec spec[] = {
        {173, 0x00}, {20, 0xee}, {20, 0xa5}, {8, 0xa5}, {8, 0x00}, {8, 0x00}, {8, 0x00}, {16, 0xee}
    };
    for (const AppendNodeCase& c : append_node_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[append_node_label], "ab");
        put_text(b.at[append_node_first_path], "p");
        put_text(b.at[append_node_second_path], "q");
        if (std::strcmp(c.name, "full vector moves") == 0) {
            put_word(b.at[append_node_slots], 0x44332211u);
        }
        auto& grid = record<KingdomsGridBox>(b.at[append_node_box]);
        grid.cells_begin = ref_of(b, c.box_cells_begin);
        grid.cells_end = ref_of(b, c.box_cells_end);
        grid.cells_cap = ref_of(b, c.box_cells_cap);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const AppendNodeCall& call = append_node_calls[k];
            const auto arg = [&](int i) { return value_of(b, call.arguments[i]); };
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case append_node_calls_alloc:
            case append_node_calls_grow:
                push(Hook::allocate, {arg(0)}, result);
                break;
            case append_node_calls_free:
                push(Hook::release, {arg(0)}, result);
                break;
            case append_node_calls_load_one:
                push(Hook::load_one, {arg(0), arg(1)}, result);
                break;
            case append_node_calls_note_grid:
                push(Hook::note_grid, {arg(0)}, result);
                break;
            }
        }
        gui_append_grid_node(
            grid, text_at(b, c.cell_name), text_at(b, c.path_a), text_at(b, c.path_b), grid_hooks()
        );
        end_script();
        check_changes(b, before, append_node_changes, c.first_change, c.change_count, c.name);
    }
}

void run_append_named() {
    constexpr Spec spec[] = {
        {173, 0x00}, {20, 0xee}, {20, 0xa5}, {8, 0xa5}, {8, 0x00}, {8, 0x00}, {8, 0x00}
    };
    for (const AppendNamedCase& c : append_named_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[append_named_label], "ab");
        put_text(b.at[append_named_first_path], "p");
        put_text(b.at[append_named_second_path], "q");
        auto& grid = record<KingdomsGridBox>(b.at[append_named_box]);
        grid.cells_begin = ref_of(b, c.box_cells_begin);
        grid.cells_end = ref_of(b, c.box_cells_end);
        grid.cells_cap = ref_of(b, c.box_cells_cap);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const AppendNamedCall& call = append_named_calls[k];
            const auto arg = [&](int i) { return value_of(b, call.arguments[i]); };
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case append_named_calls_alloc:
                push(Hook::allocate, {arg(0)}, result);
                break;
            case append_named_calls_frame_count:
                push(Hook::frame_count, {arg(0), arg(1), arg(2)}, result);
                break;
            case append_named_calls_load_indexed:
                push(Hook::load_indexed, {arg(0), arg(1), arg(2), arg(3)}, result);
                break;
            case append_named_calls_note_grid:
                push(Hook::note_grid, {arg(0)}, result);
                break;
            }
        }
        gui_append_named_frames(
            grid,
            text_at(b, c.cell_name),
            text_at(b, c.path_a),
            text_at(b, c.path_b),
            c.extra,
            grid_hooks()
        );
        end_script();
        check_changes(b, before, append_named_changes, c.first_change, c.change_count, c.name);
    }
}

void run_release_named() {
    constexpr Spec spec[] = {{173, 0x00}, {16, 0x00}, {20, 0x00}, {8, 0x00}, {8, 0x00}};
    // The names the recorded cases searched for, and the stored names.
    const char* const queries[] = {"a", "ab", "b", "abc"};
    const char* const stored[] = {"ac", "ac", "ac", "abd"};
    static_assert(std::size(queries) == std::size(release_named_cases));
    for (std::size_t n = 0; n < std::size(release_named_cases); ++n) {
        const ReleaseNamedCase& c = release_named_cases[n];
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[release_named_query], queries[n]);
        put_text(b.at[release_named_stored], stored[n]);
        auto& grid = record<KingdomsGridBox>(b.at[release_named_box]);
        grid.cells_begin = ref_of(b, c.box_cells_begin);
        grid.cells_end = ref_of(b, c.box_cells_end);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, release_named_slots, 4 * i, c.slots_entries[i]);
        }
        put_ref(b, release_named_node, 0, c.node_name);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        gui_release_named_frame(grid, text_at(b, c.wanted), grid_hooks());
        end_script();
        check_unchanged(b, before, c.name);
    }
}

void run_grid_class() {
    // The names the recorded cases asked about, in the description's order.
    const auto run = [](auto& cases, const char* const* names, bool (*is)(const char*)) {
        std::size_t n = 0;
        for (const auto& c : cases) {
            const char* asked = c.class_name.buffer < 0 ? nullptr : names[n];
            expect(is(asked) == ((c.result & 0xffU) != 0), c.name, "the class test");
            ++n;
        }
    };
    const char* const grid_names[] = {"GridBox", "GridBoxX", "GridBo", "gridbox", "", nullptr};
    const char* const page_names[] = {
        "PageControl", "PageControlX", "PageContro", "pagecontrol", "", nullptr
    };
    const char* const iwnd_names[] = {"IWnd", "IWndX", "IWn", "iwnd", "", nullptr};
    static_assert(std::size(grid_class_cases) == 6);
    static_assert(std::size(page_class_cases) == 6);
    static_assert(std::size(iwnd_class_cases) == 6);
    run(grid_class_cases, grid_names, grid_box_class_name_is);
    run(page_class_cases, page_names, page_control_class_name_is);
    run(iwnd_class_cases, iwnd_names, iwnd_class_name_is);
}

void run_grid_write() {
    constexpr Spec spec[] = {
        {173, 0x00},
        {8, 0x00},
        {20, 0x00},
        {8, 0x00},
        {64, 0x00},
        {8, 0x00},
        {4, 0x00},
        {48, 0x00},
        {4, 0x00}
    };
    for (const GridWriteCase& c : grid_write_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        put_text(b.at[grid_write_label], "ab");
        auto& grid = record<KingdomsGridBox>(b.at[grid_write_box]);
        grid.cell_width = c.box_cell_width;
        grid.cell_height = c.box_cell_height;
        grid.cells_begin = ref_of(b, c.box_cells_begin);
        grid.cells_end = ref_of(b, c.box_cells_end);
        grid.row_count = c.box_row_count;
        grid.column_count = c.box_column_count;
        grid.cell_spare = c.box_cell_spare;
        grid.frame = c.box_frame;
        grid.sound_first = c.box_sound_first;
        grid.sound_second = c.box_sound_second;
        grid.sound_third = c.box_sound_third;
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, grid_write_slots, 4 * i, c.slots_entries[i]);
        }
        auto& cell = record<GridCell>(b.at[grid_write_node]);
        cell.name = ref_of(b, c.node_name);
        cell.state = c.node_value;
        cell.images[0] = c.node_later_frame;
        cell.images[1] = c.node_second;
        cell.images[2] = c.node_first;
        Images before;
        snapshot(b, before);
        SaveText save;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const GridWriteCall& call = grid_write_calls[k];
            const int64_t value = value_of(b, call.arguments[1]);
            switch (call.called) {
            case grid_write_calls_write_integer:
            case grid_write_calls_write_field_byte:
                save.number(value);
                break;
            case grid_write_calls_write_mark:
            case grid_write_calls_write_line:
                save.mark(value);
                break;
            case grid_write_calls_write_chars:
                save.text += text_at(b, call.arguments[1]);
                break;
            case grid_write_calls_write_frame:
                push(Hook::write_frame, {number_of(call.arguments[1])}, 0);
                save.hook('F', number_of(call.arguments[1]));
                break;
            case grid_write_calls_write_sound:
                push(Hook::write_sound, {number_of(call.arguments[1])}, 0);
                save.hook('S', number_of(call.arguments[1]));
                break;
            case grid_write_calls_report_state:
                save.flush_failed = true;
                break;
            case grid_write_calls_write_gadget:
                push(
                    Hook::write_gadget, {value_of(b, call.arguments[0])}, value_of(b, call.result)
                );
                save.hook('G', 0);
                break;
            case grid_write_calls_position:
                break;
            }
        }
        TextBuffer buffer;
        std::ostream stream(&buffer);
        const uint32_t result = grid_box_write_to_stream(grid, stream, grid_hooks());
        end_script();
        expect(result == c.result, c.name, "the gadget write's result");
        expect(buffer.str() == save.text, c.name, "the written text");
        expect(stream.bad() == save.flush_failed, c.name, "the stream's state");
        check_unchanged(b, before, c.name);
    }
}

void run_grid_load() {
    constexpr Spec spec[] = {{173, 0xa5}, {4, 0x00}, {20, 0x00}, {20, 0xa5}, {8, 0xa5}};
    // Every number the case's reads returned was 0 or 1, as the description
    // made them; the one name character is the byte its buffer held.
    const char* const texts[] = {"0 0 0 0 0 0 0", "1 1 1 1 1 \xa5 1 1 1 1"};
    static_assert(std::size(texts) == std::size(grid_load_cases));
    for (std::size_t n = 0; n < std::size(grid_load_cases); ++n) {
        const GridLoadCase& c = grid_load_cases[n];
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& grid = record<KingdomsGridBox>(b.at[grid_load_box]);
        grid.cells_begin = ref_of(b, c.box_cells_begin);
        grid.cells_end = ref_of(b, c.box_cells_end);
        grid.cells_cap = ref_of(b, c.box_cells_cap);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const GridLoadCall& call = grid_load_calls[k];
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case grid_load_calls_alloc:
                push(Hook::allocate, {value_of(b, call.arguments[0])}, result);
                break;
            case grid_load_calls_read_frame:
                push(Hook::read_frame, {}, result);
                break;
            case grid_load_calls_read_sound:
                push(Hook::read_sound, {}, result);
                break;
            case grid_load_calls_load_gadget:
                push(Hook::load_gadget, {value_of(b, call.arguments[0])}, result);
                break;
            case grid_load_calls_read_integer:
            case grid_load_calls_ignore_stream:
            case grid_load_calls_read_chars:
                break;
            }
        }
        std::istringstream stream(texts[n]);
        KingdomsGridBox* loaded = grid_box_load_from_stream(grid, stream, grid_hooks());
        end_script();
        expect(ref_arg(loaded) == ref_of(b, c.result), c.name, "the loaded grid");
        check_changes(b, before, grid_load_changes, c.first_change, c.change_count, c.name);
    }
}

// ===========================================================================
// Dock bar

void run_dock_write() {
    constexpr Spec spec[] = {{178, 0x00}, {64, 0x00}, {8, 0x00}, {4, 0x00}, {48, 0x00}, {4, 0x00}};
    for (const DockBarWriteCase& c : dock_bar_write_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& bar = record<KingdomsDockBar>(b.at[dock_bar_write_dock]);
        bar.spare_lead = c.dock_spare_lead;
        bar.place_sent = c.dock_place_sent;
        bar.place_stored = c.dock_place_stored;
        bar.draw_frame = c.dock_draw_frame;
        bar.rect_left = c.dock_rect_left;
        bar.rect_top = c.dock_rect_top;
        bar.rect_width = c.dock_rect_width;
        bar.rect_height = c.dock_rect_height;
        bar.spare_first = c.dock_spare_first;
        bar.spare_second = c.dock_spare_second;
        bar.spare_third = c.dock_spare_third;
        bar.spare_fourth = c.dock_spare_fourth;
        bar.point_x = c.dock_point_x;
        bar.point_y = c.dock_point_y;
        bar.child_gap = c.dock_child_gap;
        Images before;
        snapshot(b, before);
        SaveText save;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const DockBarWriteCall& call = dock_bar_write_calls[k];
            const int64_t value = value_of(b, call.arguments[1]);
            switch (call.called) {
            case dock_bar_write_calls_write_integer:
            case dock_bar_write_calls_write_field_byte:
                save.number(value);
                break;
            case dock_bar_write_calls_write_mark:
            case dock_bar_write_calls_write_line:
                save.mark(value);
                break;
            case dock_bar_write_calls_report_state:
                save.flush_failed = true;
                break;
            case dock_bar_write_calls_write_panel:
                push(Hook::write_panel, {value_of(b, call.arguments[0])}, value_of(b, call.result));
                save.hook('P', 0);
                break;
            case dock_bar_write_calls_position:
                break;
            }
        }
        TextBuffer buffer;
        buffer.refuse_flush = save.flush_failed;
        std::ostream stream(&buffer);
        const uint32_t result = dock_bar_write_to_stream(bar, stream, grid_hooks());
        end_script();
        expect(result == c.result, c.name, "the panel write's result");
        expect(buffer.str() == save.text, c.name, "the written text");
        expect(stream.bad() == save.flush_failed, c.name, "the stream's state");
        check_unchanged(b, before, c.name);
    }
}

/// One of the dock bar's pointer forwards: the event goes to the bar's own
/// handler, the window's slot the recorded call reached.
template <class Case, std::size_t N, class Call, std::size_t M>
void run_dock_forward(
    const Case (&cases)[N],
    const Call (&calls)[M],
    int32_t handler_code,
    bool (*forward)(KingdomsDockBar&, const WindowMessage*, const ToolkitAccess&)
) {
    constexpr Spec spec[] = {{178, 0x00}, {128, 0x00}, {20, 0x00}};
    for (const Case& c : cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const ToolkitAccess access(arena_store(false), access_hooks());
        auto& bar = record<KingdomsDockBar>(b.at[0]);
        const auto* message =
            c.msg_ref.buffer < 0 ? nullptr : &record<WindowMessage>(ref_of(b, c.msg_ref));
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const Call& call = calls[k];
            push(
                Hook::handle,
                {value_of(b, c.self), handler_code, value_of(b, call.arguments[1])},
                value_of(b, call.result)
            );
        }
        const bool handled = forward(bar, message, access);
        end_script();
        expect(handled == ((c.result & 0xffU) != 0), c.name, "the handler's answer");
    }
}

void run_dock_forwards() {
    const auto codes = toolkit_rules::dispatch_codes();
    run_dock_forward(
        dock_right_down_cases, dock_right_down_calls, codes.left_down, dock_bar_right_down
    );
    run_dock_forward(dock_right_up_cases, dock_right_up_calls, codes.left_up, dock_bar_right_up);
    run_dock_forward(
        dock_middle_down_cases, dock_middle_down_calls, codes.left_down, dock_bar_middle_down
    );
    run_dock_forward(dock_middle_up_cases, dock_middle_up_calls, codes.left_up, dock_bar_middle_up);
}

// ===========================================================================
// Page control

void run_page_construct() {
    constexpr Spec spec[] = {{141, 0xa5}};
    for (const PageConstructCase& c : page_construct_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        // The call table is the word the routine stored in the calls slot.
        uint8_t table[4]{};
        std::memcpy(table, arena_byte(nullptr, b.at[0]), 4);
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            if (page_construct_changes[i].offset < 4) {
                table[page_construct_changes[i].offset] = page_construct_changes[i].value;
            }
        }
        std::memcpy(&g_page_calls, table, 4);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageConstructCall& call = page_construct_calls[k];
            push(Hook::construct_panel, {value_of(b, call.arguments[0])}, 0);
        }
        auto& page = record<KingdomsPageControl>(b.at[0]);
        KingdomsPageControl* built = page_control_construct(page, grid_hooks());
        end_script();
        expect(ref_arg(built) == ref_of(b, c.result), c.name, "the page");
        check_changes(b, before, page_construct_changes, c.first_change, c.change_count, c.name);
    }
}

void run_page_destroy() {
    constexpr Spec spec[] = {{141, 0xa5}, {20, 0x00}, {8, 0x00}};
    for (const PageDestroyCase& c : page_destroy_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[page_destroy_control]);
        page.current_page = c.control_current_page;
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        page.pages_cap = ref_of(b, c.control_pages_cap);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, page_destroy_slots, 4 * i, c.slots_entries[i]);
        }
        uint8_t table[4]{};
        std::memcpy(table, arena_byte(nullptr, b.at[0]), 4);
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            if (page_destroy_changes[i].offset < 4 && page_destroy_changes[i].buffer == 0) {
                table[page_destroy_changes[i].offset] = page_destroy_changes[i].value;
            }
        }
        std::memcpy(&g_page_calls, table, 4);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageDestroyCall& call = page_destroy_calls[k];
            const int64_t arg = value_of(b, call.arguments[0]);
            if (call.called == page_destroy_calls_destroy_panel) {
                push(Hook::destroy_panel, {arg}, value_of(b, call.result));
            } else {
                push(Hook::release, {arg}, 0);
            }
        }
        const uint32_t result = page_control_destroy(page, grid_hooks());
        end_script();
        expect(result == c.result, c.name, "the panel drop's result");
        check_changes(b, before, page_destroy_changes, c.first_change, c.change_count, c.name);
    }
}

void run_contains() {
    constexpr Spec spec[] = {{141, 0xa5}, {16, 0x00}, {8, 0x00}, {8, 0x00}};
    for (const GuiContainsObjectCase& c : gui_contains_object_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[gui_contains_object_page]);
        page.pages_begin = ref_of(b, c.page_pages_begin);
        page.pages_end = ref_of(b, c.page_pages_end);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, gui_contains_object_slots, 4 * i, c.slots_entries[i]);
        }
        put_word(b.at[gui_contains_object_pair0], c.pair0_page_id);
        put_word(b.at[gui_contains_object_pair1], c.pair1_page_id);
        begin_script(c.name);
        const uint32_t found = gui_contains_object(page, c.object, grid_hooks());
        end_script();
        expect((found & 0xffU) == (c.result & 0xffU), c.name, "the answer's low byte");
    }
}

void run_append_pair() {
    constexpr Spec spec[] = {
        {141, 0x00}, {20, 0xee}, {8, 0xa5}, {4, 0x00}, {4, 0x00}, {8, 0x00}, {8, 0x00}, {20, 0xee}
    };
    for (const AppendPairCase& c : append_pair_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[append_pair_control]);
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        page.pages_cap = ref_of(b, c.control_pages_cap);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, append_pair_slots, 4 * i, c.slots_entries[i]);
        }
        put_ref(b, append_pair_existing, 0, c.existing_page_id);
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, append_pair_held, 4 * i, c.held_entries[i]);
        }
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const AppendPairCall& call = append_pair_calls[k];
            const int64_t result = value_of(b, call.result);
            if (call.called == append_pair_calls_in_tree) {
                push(
                    Hook::in_tree,
                    {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])},
                    result
                );
            } else if (call.called == append_pair_calls_free) {
                push(Hook::release, {value_of(b, call.arguments[0])}, result);
            } else {
                push(Hook::allocate, {value_of(b, call.arguments[0])}, result);
            }
        }
        gui_append_page_pair(page, ref_of(b, c.first), ref_of(b, c.second), grid_hooks());
        end_script();
        check_changes(b, before, append_pair_changes, c.first_change, c.change_count, c.name);
    }
}

void run_remove_page() {
    constexpr Spec spec[] = {{141, 0x00}, {8, 0x00}, {8, 0x00}};
    for (const RemovePageCase& c : remove_page_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[remove_page_control]);
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, remove_page_slots, 4 * i, c.slots_entries[i]);
        }
        put_word(b.at[remove_page_pair], c.pair_page_id);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        gui_remove_page(page, c.object, grid_hooks());
        end_script();
        check_unchanged(b, before, c.name);
    }
}

void run_page_notify() {
    constexpr Spec spec[] = {
        {141, 0x00},
        {12, 0x00},
        {8, 0x00},
        {121, 0x00},
        {121, 0x00},
        {121, 0x00},
        {12, 0x00},
        {4, 0x00},
        {64, 0x00}
    };
    for (const PageNotifyCase& c : page_notify_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const ToolkitAccess access(arena_store(false), access_hooks());
        auto& page = record<KingdomsPageControl>(b.at[page_notify_control]);
        page.window.parent = ref_of(b, c.control_parent);
        page.current_page = ref_of(b, c.control_current_page);
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, page_notify_slots, 4 * i, c.slots_entries[i]);
        }
        auto& pair = record<PagePair>(b.at[page_notify_pair]);
        pair.page = ref_of(b, c.pair_page);
        pair.tab = ref_of(b, c.pair_tab);
        record<KingdomsWindow>(b.at[page_notify_page_a]).enabled = c.page_a_shown;
        record<KingdomsWindow>(b.at[page_notify_page_b]).enabled = c.page_b_shown;
        auto& note = record<WindowNotify>(b.at[page_notify_note]);
        note.code = c.note_code;
        note.source = ref_of(b, c.note_source);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageNotifyCall& call = page_notify_calls[k];
            push(Hook::notify, {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])}, 0);
        }
        page_control_select_notified_page(page, c.note_ref.buffer < 0 ? nullptr : &note, access);
        end_script();
        check_changes(b, before, page_notify_changes, c.first_change, c.change_count, c.name);
    }
}

void run_cycle_focus() {
    constexpr Spec spec[] = {{141, 0x00}, {16, 0x00}, {4, 0x00}, {4, 0x00}, {4, 0x00}, {32, 0x00}};
    for (const CycleFocusCase& c : cycle_focus_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[cycle_focus_control]);
        page.window.parent = ref_of(b, c.control_parent);
        page.window.children_begin = ref_of(b, c.control_children_begin);
        page.window.children_end = ref_of(b, c.control_children_end);
        for (uint32_t i = 0; i < 4; ++i) {
            put_ref(b, cycle_focus_slots, 4 * i, c.slots_entries[i]);
        }
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const CycleFocusCall& call = cycle_focus_calls[k];
            push(
                Hook::focus,
                {value_of(b, call.arguments[0]),
                 value_of(b, call.arguments[1]),
                 value_of(b, call.arguments[2])},
                value_of(b, call.result)
            );
        }
        const int32_t answer =
            page_control_cycle_focus(page, ref_of(b, c.child), c.flag, grid_hooks());
        end_script();
        expect(static_cast<uint32_t>(answer) == c.result, c.name, "the focus answer");
    }
}

void run_page_load() {
    constexpr Spec spec[] = {
        {141, 0xa5},
        {4, 0x00},
        {8, 0x00},
        {4, 0x00},
        {20, 0xee},
        {4, 0x00},
        {8, 0xee},
        {8, 0xee},
        {8, 0xa5}
    };
    // The numbers the case's reads returned, as the description made them.
    const char* const texts[] = {"0 0 0", "1 1 1 1 1"};
    static_assert(std::size(texts) == std::size(page_load_cases));
    for (std::size_t n = 0; n < std::size(page_load_cases); ++n) {
        const PageLoadCase& c = page_load_cases[n];
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[page_load_control]);
        page.window.children_begin = ref_of(b, c.control_children_begin);
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        page.pages_cap = ref_of(b, c.control_pages_cap);
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, page_load_kids, 4 * i, c.kids_entries[i]);
        }
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageLoadCall& call = page_load_calls[k];
            const int64_t arg = value_of(b, call.arguments[0]);
            const int64_t result = value_of(b, call.result);
            switch (call.called) {
            case page_load_calls_new:
            case page_load_calls_alloc:
                push(Hook::allocate, {arg}, result);
                break;
            case page_load_calls_release_storage:
                push(Hook::release, {arg}, result);
                break;
            case page_load_calls_load_panel:
                push(Hook::load_panel, {arg}, result);
                break;
            case page_load_calls_read_integer:
                break;
            }
        }
        std::istringstream stream(texts[n]);
        KingdomsPageControl* loaded = page_control_load_from_stream(page, stream, grid_hooks());
        end_script();
        expect(ref_arg(loaded) == ref_of(b, c.result), c.name, "the loaded page");
        check_changes(b, before, page_load_changes, c.first_change, c.change_count, c.name);
    }
}

void run_page_write() {
    constexpr Spec spec[] = {
        {141, 0x00},
        {12, 0x00},
        {4, 0x00},
        {64, 0x00},
        {8, 0x00},
        {4, 0x00},
        {48, 0x00},
        {4, 0x00},
        {4, 0x00},
        {12, 0x00},
        {8, 0x00},
        {8, 0xee},
        {8, 0xee}
    };
    for (const PageWriteCase& c : page_write_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& page = record<KingdomsPageControl>(b.at[page_write_control]);
        page.window.children_begin = ref_of(b, c.control_children_begin);
        page.window.children_end = ref_of(b, c.control_children_end);
        page.current_page = ref_of(b, c.control_current_page);
        page.pages_begin = ref_of(b, c.control_pages_begin);
        page.pages_end = ref_of(b, c.control_pages_end);
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, page_write_kids, 4 * i, c.kids_entries[i]);
            put_ref(b, page_write_slots, 4 * i, c.slots_entries[i]);
        }
        auto& pair = record<PagePair>(b.at[page_write_pair]);
        pair.page = ref_of(b, c.pair_page);
        pair.tab = ref_of(b, c.pair_tab);
        Images before;
        snapshot(b, before);
        SaveText save;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const PageWriteCall& call = page_write_calls[k];
            const int64_t value = value_of(b, call.arguments[1]);
            switch (call.called) {
            case page_write_calls_write_integer:
            case page_write_calls_write_field_byte:
                save.number(value);
                break;
            case page_write_calls_write_mark:
            case page_write_calls_write_line:
                save.mark(value);
                break;
            case page_write_calls_report_state:
            case page_write_calls_set_stream_state:
                save.flush_failed = save.flush_failed || value != 0;
                break;
            case page_write_calls_write_panel:
                push(Hook::write_panel, {value_of(b, call.arguments[0])}, value_of(b, call.result));
                save.hook('P', 0);
                break;
            case page_write_calls_new:
                push(Hook::allocate, {value_of(b, call.arguments[0])}, value_of(b, call.result));
                break;
            case page_write_calls_release_storage:
                push(Hook::release, {value_of(b, call.arguments[0])}, 0);
                break;
            case page_write_calls_position:
                break;
            }
        }
        TextBuffer buffer;
        buffer.refuse_flush = save.flush_failed;
        std::ostream stream(&buffer);
        const uint32_t result = page_control_write_to_stream(page, stream, grid_hooks());
        end_script();
        expect(result == c.result, c.name, "the save's result");
        expect(buffer.str() == save.text, c.name, "the written text");
        expect(stream.bad() == save.flush_failed, c.name, "the stream's state");
        check_changes(b, before, page_write_changes, c.first_change, c.change_count, c.name);
    }
}

// ===========================================================================
// Frames

/// The text a load reads: the number the description had every integer read
/// return, and 1 for the byte field.
template <class Call, std::size_t M>
std::string load_text(
    const Call (&calls)[M],
    uint32_t first,
    uint32_t count,
    int integer_read,
    int byte_read,
    int32_t number
) {
    std::string text;
    for (uint32_t k = first; k < first + count; ++k) {
        if (calls[k].called == integer_read) {
            text += std::to_string(number) + " ";
        } else if (calls[k].called == byte_read) {
            text += "1 ";
        }
    }
    return text;
}

void run_iwindow_load() {
    constexpr Spec spec[] = {{154, 0xa5}, {4, 0x00}};
    for (const IwindowLoadCase& c : iwindow_load_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const IwindowLoadCall& call = iwindow_load_calls[k];
            if (call.called == iwindow_load_calls_load_window) {
                push(Hook::load_window, {value_of(b, call.arguments[0])}, 0);
            }
        }
        std::istringstream stream(load_text(
            iwindow_load_calls,
            c.first_call,
            c.call_count,
            iwindow_load_calls_read_integer,
            iwindow_load_calls_read_byte,
            42
        ));
        auto& window = record<KingdomsIWindow>(b.at[iwindow_load_wnd]);
        KingdomsIWindow* loaded = iwindow_load_from_stream(window, stream, grid_hooks());
        end_script();
        expect(ref_arg(loaded) == ref_of(b, c.result), c.name, "the loaded window");
        check_changes(b, before, iwindow_load_changes, c.first_change, c.change_count, c.name);
    }
}

void run_iwnd_load() {
    constexpr Spec spec[] = {{163, 0xa5}, {4, 0x00}};
    for (const IwndLoadCase& c : iwnd_load_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const IwndLoadCall& call = iwnd_load_calls[k];
            if (call.called == iwnd_load_calls_load_window) {
                push(Hook::load_window, {value_of(b, call.arguments[0])}, 0);
            }
        }
        std::istringstream stream(load_text(
            iwnd_load_calls,
            c.first_call,
            c.call_count,
            iwnd_load_calls_read_integer,
            iwnd_load_calls_read_byte,
            43
        ));
        auto& window = record<KingdomsIWnd>(b.at[iwnd_load_wnd]);
        KingdomsIWnd* loaded = iwnd_load_from_stream(window, stream, grid_hooks());
        end_script();
        expect(ref_arg(loaded) == ref_of(b, c.result), c.name, "the loaded frame");
        check_changes(b, before, iwnd_load_changes, c.first_change, c.change_count, c.name);
    }
}

void run_iwnd_write() {
    constexpr Spec spec[] = {{163, 0x00}, {64, 0x00}, {8, 0x00}, {4, 0x00}, {48, 0x00}, {4, 0x00}};
    for (const IwndWriteCase& c : iwnd_write_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        auto& window = record<KingdomsIWnd>(b.at[iwnd_write_wnd]);
        window.dragging = c.wnd_dragging;
        window.anchor_x = c.wnd_anchor_x;
        window.anchor_y = c.wnd_anchor_y;
        Images before;
        snapshot(b, before);
        SaveText save;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const IwndWriteCall& call = iwnd_write_calls[k];
            const int64_t value = value_of(b, call.arguments[1]);
            switch (call.called) {
            case iwnd_write_calls_write_integer:
            case iwnd_write_calls_write_field_byte:
                save.number(value);
                break;
            case iwnd_write_calls_write_mark:
            case iwnd_write_calls_write_line:
                save.mark(value);
                break;
            case iwnd_write_calls_report_state:
                save.flush_failed = true;
                break;
            case iwnd_write_calls_write_window:
                push(
                    Hook::write_window, {value_of(b, call.arguments[0])}, value_of(b, call.result)
                );
                save.hook('W', 0);
                break;
            case iwnd_write_calls_position:
                break;
            }
        }
        TextBuffer buffer;
        buffer.refuse_flush = save.flush_failed;
        std::ostream stream(&buffer);
        const uint32_t result = iwnd_write_to_stream(window, stream, grid_hooks());
        end_script();
        expect(result == c.result, c.name, "the window write's result");
        expect(buffer.str() == save.text, c.name, "the written text");
        expect(stream.bad() == save.flush_failed, c.name, "the stream's state");
        check_unchanged(b, before, c.name);
    }
}

void run_iwnd_focus() {
    constexpr Spec spec[] = {{163, 0x00}, {12, 0x00}, {4, 0x00}, {4, 0x00}, {4, 0x00}, {32, 0x00}};
    for (const IwndFocusCase& c : iwnd_focus_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const ToolkitAccess access(arena_store(false), access_hooks());
        auto& frame = record<KingdomsIWnd>(b.at[iwnd_focus_frame]);
        KingdomsWindow& window = frame.window.window;
        window.enabled = c.frame_shown;
        window.hittable = c.frame_focusable;
        window.parent = ref_of(b, c.frame_parent);
        window.children_begin = ref_of(b, c.frame_children_begin);
        window.children_end = ref_of(b, c.frame_children_end);
        frame.window.filled = c.frame_minimized;
        for (uint32_t i = 0; i < 2; ++i) {
            put_ref(b, iwnd_focus_slots, 4 * i, c.slots_entries[i]);
        }
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const IwndFocusCall& call = iwnd_focus_calls[k];
            // The window's focus slot: asked with the frame and the direction.
            push(
                Hook::focus_target,
                {value_of(b, call.arguments[0]),
                 value_of(b, call.arguments[1]),
                 (value_of(b, call.arguments[2]) & 0xff) != 0 ? 1 : 0},
                value_of(b, call.result)
            );
        }
        auto* from = access.resolve<KingdomsIWnd>(ref_of(b, c.from));
        KingdomsIWnd* target = iwnd_cycle_focus(frame, from, (c.flag & 0xffU) != 0, access);
        end_script();
        expect(ref_arg(target) == ref_of(b, c.result), c.name, "the focus target");
    }
}

void run_iwnd_minimize() {
    constexpr Spec spec[] = {{163, 0x00}, {121, 0x00}, {16, 0x00}, {12, 0x00}};
    // The child names the recorded cases sent, in the description's order.
    const char* const names[] = {
        "", "MINIMIZE_BUTTON", "MINIMIZE_BUTTON", "MINIMIZE_BUTTON", "CLOSE_BUTTON"
    };
    static_assert(std::size(names) == std::size(iwnd_minimize_cases));
    for (std::size_t n = 0; n < std::size(iwnd_minimize_cases); ++n) {
        const IwndMinimizeCase& c = iwnd_minimize_cases[n];
        reset_arena();
        const Blocks b = make_blocks(spec);
        const ToolkitFrameAccess access(arena_store(false), access_hooks());
        put_text(b.at[iwnd_minimize_text], names[n]);
        auto& frame = record<KingdomsIWnd>(b.at[iwnd_minimize_frame]);
        frame.window.filled = c.frame_minimized;
        frame.window.window.state_count = 3;
        record<KingdomsWindow>(b.at[iwnd_minimize_source]).name = ref_of(b, c.source_name);
        auto& note = record<WindowNotify>(b.at[iwnd_minimize_note]);
        note.code = c.note_code;
        note.source = ref_of(b, c.note_source);
        // The minimise itself is the shared body's, checked on its own cases;
        // here only whether the frame was minimised.
        begin_script(c.name);
        g_script.open = true;
        iwnd_minimize(frame, c.note_ref.buffer < 0 ? nullptr : &note, access);
        bool asked = false;
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            asked = asked || (iwnd_minimize_calls[k].called == iwnd_minimize_calls_minimize &&
                              ref_of(b, iwnd_minimize_calls[k].arguments[0]) == b.at[0]);
        }
        const bool minimized = frame.window.filled != c.frame_minimized;
        expect(minimized == asked, c.name, "whether the frame was minimised");
    }
}

void run_begin_drag() {
    constexpr Spec spec[] = {{163, 0x00}, {64, 0x00}, {20, 0x00}};
    for (const BeginDragCase& c : begin_drag_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const oa_ref32 desk = make_desktop();
        const ToolkitAccess access(arena_store(false), access_hooks(), desk);
        auto& frame = record<KingdomsIWnd>(b.at[begin_drag_frame]);
        frame.dragging = c.frame_dragging;
        frame.anchor_x = c.frame_anchor_x;
        frame.anchor_y = c.frame_anchor_y;
        auto& message = record<WindowMessage>(b.at[begin_drag_msg]);
        message.x = c.msg_x;
        message.y = c.msg_y;
        Images before;
        snapshot(b, before);
        oa_ref32 captured = capture_mark;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const BeginDragCall& call = begin_drag_calls[k];
            if (call.called == begin_drag_calls_contains) {
                push(
                    Hook::contains,
                    {value_of(b, call.arguments[0]),
                     value_of(b, call.arguments[1]),
                     value_of(b, call.arguments[2])},
                    value_of(b, call.result)
                );
            } else {
                captured = ref_of(b, call.arguments[0]);
            }
        }
        const bool handled =
            iwnd_begin_drag(frame, c.msg_ref.buffer < 0 ? nullptr : &message, access);
        end_script();
        expect(handled == (c.result != 0), c.name, "the press's answer");
        expect(
            static_cast<oa_ref32>(
                record<KingdomsUiBlock>(desk).leading[toolkit_rules::desktop_capture_word]
            ) == captured,
            c.name,
            "the capture"
        );
        check_changes(b, before, begin_drag_changes, c.first_change, c.change_count, c.name);
    }
}

void run_drag() {
    constexpr Spec spec[] = {{163, 0x00}, {20, 0x00}};
    for (const DragCase& c : drag_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const oa_ref32 desk = make_desktop();
        const ToolkitAccess access(arena_store(false), access_hooks(), desk);
        auto& frame = record<KingdomsIWnd>(b.at[drag_frame]);
        KingdomsWindow& window = frame.window.window;
        window.left = c.frame_left;
        window.top = c.frame_top;
        window.width = c.frame_width;
        window.height = c.frame_height;
        frame.window.filled = c.frame_minimized;
        frame.dragging = c.frame_dragging;
        frame.anchor_x = c.frame_anchor_x;
        frame.anchor_y = c.frame_anchor_y;
        auto& message = record<WindowMessage>(b.at[drag_msg]);
        message.x = c.msg_x;
        message.y = c.msg_y;
        // The desktop's size is the one the description's stubs answered.
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const int32_t size = number_of(drag_calls[k].result);
            expect(
                size == (drag_calls[k].called == drag_calls_desktop_width ? desktop_width
                                                                          : desktop_height),
                c.name,
                "the desktop's size"
            );
        }
        Images before;
        snapshot(b, before);
        begin_script(c.name);
        const bool handled = iwnd_drag(frame, c.msg_ref.buffer < 0 ? nullptr : &message, access);
        end_script();
        expect(handled == ((c.result & 0xffU) != 0), c.name, "the move's answer");
        check_changes(b, before, drag_changes, c.first_change, c.change_count, c.name);
    }
}

void run_handle_enter() {
    constexpr Spec spec[] = {{163, 0x00}, {20, 0x00}};
    for (const HandleEnterCase& c : handle_enter_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        const ToolkitAccess access(arena_store(false), access_hooks());
        auto& frame = record<KingdomsIWnd>(b.at[handle_enter_frame]);
        frame.window.filled = c.frame_minimized;
        frame.window.window.state_count = 3;
        auto& message = record<WindowMessage>(b.at[handle_enter_msg]);
        message.key = c.msg_key;
        bool restored = false;
        begin_script(c.name);
        for (uint32_t k = c.first_call; k < c.first_call + c.call_count; ++k) {
            const HandleEnterCall& call = handle_enter_calls[k];
            if (call.called == handle_enter_calls_default_key) {
                push(
                    Hook::default_key_down,
                    {value_of(b, call.arguments[0]), value_of(b, call.arguments[1])},
                    value_of(b, call.result)
                );
            } else {
                // The restore is the shared body's, checked on its own cases.
                restored = true;
            }
        }
        const bool handled =
            iwnd_handle_enter(frame, c.msg_ref.buffer < 0 ? nullptr : &message, access);
        end_script();
        expect(handled == ((c.result & 0xffU) != 0), c.name, "the key's answer");
        expect(
            (frame.window.filled != c.frame_minimized) == restored,
            c.name,
            "whether the frame was restored"
        );
    }
}

void run_init_frame() {
    constexpr Spec spec[] = {{156, 0xa5}};
    for (const GuiInitBlankMainframeCase& c : gui_init_blank_mainframe_cases) {
        reset_arena();
        const Blocks b = make_blocks(spec);
        Images before;
        snapshot(b, before);
        BlankMainFrame* cleared = gui_init_blank_mainframe(record<BlankMainFrame>(b.at[0]));
        expect(ref_arg(cleared) == ref_of(b, c.result), c.name, "the frame");
        check_changes(
            b, before, gui_init_blank_mainframe_changes, c.first_change, c.change_count, c.name
        );
    }
}

// ===========================================================================
// Engine-side stops. These are not the program's behaviour: where the program
// walks off its own data or has no bound, the engine ends the program naming
// the list, and these checks show it does.

#ifndef _WIN32
template <class Function>
void expect_abort(const char* name, Function function) {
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
        function();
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
    char expected[160];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    expect(std::strcmp(buffer, expected) == 0, name, "the program names the list");
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void run_stops() {
    // A full cell list and an owner with no block left.
    expect_abort("grid frames", [] {
        reset_arena();
        const oa_ref32 box = arena_take(sizeof(KingdomsGridBox));
        const oa_ref32 cell = arena_take(sizeof(GridCell));
        const oa_ref32 name = arena_take(4);
        begin_script("full list");
        push(Hook::allocate, {sizeof(GridCell)}, cell);
        push(Hook::allocate, {3}, name);
        push(Hook::load_one, {any_value, 9}, 1);
        push(Hook::load_one, {any_value, 9}, 2);
        push(Hook::allocate, {4}, 0);
        static const char ab[] = "ab";
        gui_append_grid_node(record<KingdomsGridBox>(box), ab, "p", "q", grid_hooks());
    });
    // A call the screen did not bind.
    expect_abort("release frame", [] {
        reset_arena();
        const oa_ref32 box = arena_take(sizeof(KingdomsGridBox));
        record<KingdomsGridBox>(box).frame = 3;
        GridPageHooks hooks = grid_hooks();
        hooks.release_frame = nullptr;
        gui_replace_frame_id(record<KingdomsGridBox>(box), nullptr, nullptr, hooks);
    });
    // An empty entry where the save needs a cell.
    expect_abort("an empty list entry", [] {
        reset_arena();
        const oa_ref32 box = arena_take(sizeof(KingdomsGridBox));
        const oa_ref32 slots = arena_take(4);
        auto& grid = record<KingdomsGridBox>(box);
        grid.cells_begin = slots;
        grid.cells_end = slots + 4;
        begin_script("empty entry");
        std::ostringstream stream;
        (void)grid_box_write_to_stream(grid, stream, grid_hooks());
    });
    // A matching name: the program keeps releasing the same picture.
    expect_abort("named frame", [] {
        reset_arena();
        const oa_ref32 box = arena_take(sizeof(KingdomsGridBox));
        const oa_ref32 slots = arena_take(4);
        const oa_ref32 cell = arena_take(sizeof(GridCell));
        const oa_ref32 name = arena_take(4);
        put_text(name, "ab");
        record<GridCell>(cell).name = name;
        record<GridCell>(cell).images[0] = 7;
        put_word(slots, cell);
        auto& grid = record<KingdomsGridBox>(box);
        grid.cells_begin = slots;
        grid.cells_end = slots + 4;
        begin_script("named frame");
        push(Hook::release_frame, {7}, 0);
        gui_release_named_frame(grid, "ab", grid_hooks());
    });
    // A matching page: the program's copy never reaches the list's end.
    expect_abort("page pairs", [] {
        reset_arena();
        const oa_ref32 control = arena_take(sizeof(KingdomsPageControl));
        const oa_ref32 slots = arena_take(4);
        const oa_ref32 pair = arena_take(sizeof(PagePair));
        record<PagePair>(pair).page = 5;
        put_word(slots, pair);
        auto& page = record<KingdomsPageControl>(control);
        page.pages_begin = slots;
        page.pages_end = slots + 4;
        begin_script("remove page");
        gui_remove_page(page, 5, grid_hooks());
    });
}
#endif

} // namespace

int main() {
    run_replace_frame();
    run_replace_child();
    run_append_node();
    run_append_named();
    run_release_named();
    run_grid_class();
    run_grid_write();
    run_grid_load();
    run_dock_write();
    run_dock_forwards();
    run_page_construct();
    run_page_destroy();
    run_contains();
    run_append_pair();
    run_remove_page();
    run_page_notify();
    run_cycle_focus();
    run_page_load();
    run_page_write();
    run_iwindow_load();
    run_iwnd_load();
    run_iwnd_write();
    run_iwnd_focus();
    run_iwnd_minimize();
    run_begin_drag();
    run_drag();
    run_handle_enter();
    run_init_frame();
#ifndef _WIN32
    run_stops();
#endif
    return oa::test::check_exit_status();
}
