// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercises console dialog lifetime, placement, keys and typed unit selection.

#include "oa/kingdoms/ui/console.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::ui::console::ConsoleDialog;
using oa::kingdoms::ui::console::ConsoleKeyEvent;
using oa::kingdoms::ui::console::DialogHooks;
using oa::kingdoms::ui::console::SelectHooks;
using oa::kingdoms::ui::console::UnitMask;

// clang-format off
// Reference cases, generated: set kgkzrpsvnq, 4 cases. Do not edit by hand.
enum OpeningBuffer : int8_t { opening_game, opening_storage, opening_dialog };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpeningRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpeningCase {
    const char* name{};
    OpeningRef game_slot{};
    OpeningRef current{};
    int32_t result{};
    /// Index into opening_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into opening_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr OpeningCase opening_cases[] = {
    {"construct result", {-1, 0}, {opening_game, 0}, 8738, 0, 3, 0, 3},
    {"same storage", {-1, 0}, {opening_game, 0}, 8738, 3, 3, 3, 3},
    {"no storage", {-1, 0}, {opening_game, 0}, 8738, 6, 0, 6, 2},
    {"no dialog", {-1, 0}, {opening_game, 0}, 8738, 6, 0, 8, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpeningChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpeningChange opening_changes[] = {
    {opening_game, 85757, 0x61},
    {opening_game, 85758, 0x01},
    {opening_game, 85759, 0x38},
    {opening_game, 85757, 0x60},
    {opening_game, 85758, 0x01},
    {opening_game, 85759, 0x38},
};
enum OpeningCalled : uint8_t { opening_calls_allocate, opening_calls_construct, opening_calls_finish };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct OpeningCall {
    OpeningCalled called{};
    uint8_t argument_count{};
    OpeningRef arguments[1]{};
    OpeningRef result{};
};
inline constexpr OpeningCall opening_calls[] = {
    {opening_calls_allocate, 1, {{-1, 186}}, {opening_storage, 0}},
    {opening_calls_construct, 1, {{opening_storage, 0}}, {opening_dialog, 0}},
    {opening_calls_finish, 1, {{opening_dialog, 0}}, {-1, 8738}},
    {opening_calls_allocate, 1, {{-1, 186}}, {opening_storage, 0}},
    {opening_calls_construct, 1, {{opening_storage, 0}}, {opening_storage, 0}},
    {opening_calls_finish, 1, {{opening_storage, 0}}, {-1, 8738}},
    {opening_calls_allocate, 1, {{-1, 186}}, {-1, 0}},
    {opening_calls_finish, 1, {{-1, 0}}, {-1, 8738}},
    {opening_calls_allocate, 1, {{-1, 186}}, {opening_storage, 0}},
    {opening_calls_construct, 1, {{opening_storage, 0}}, {-1, 0}},
    {opening_calls_finish, 1, {{-1, 0}}, {-1, 8738}},
};
// End of reference cases kgkzrpsvnq.

// Reference cases, generated: set rsyrynzssz, 4 cases. Do not edit by hand.
enum ClosingBuffer : int8_t { closing_game, closing_dialog, closing_replacement, closing_methods };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClosingRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ClosingCase {
    const char* name{};
    ClosingRef game_slot{};
    ClosingRef dialog_table{};
    ClosingRef replacement_table{};
    ClosingRef current{};
    /// Index into closing_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into closing_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ClosingCase closing_cases[] = {
    {"detach clears slot", {closing_dialog, 0}, {-1, 0}, {-1, 0}, {closing_game, 0}, 0, 3, 0, 1},
    {"empty", {-1, 0}, {-1, 0}, {-1, 0}, {closing_game, 0}, 3, 0, 1, 0},
    {"same dialog", {closing_dialog, 0}, {closing_methods, 0}, {closing_methods, 0}, {closing_game, 0}, 3, 3, 1, 2},
    {"new dialog", {closing_dialog, 0}, {closing_methods, 0}, {closing_methods, 0}, {closing_game, 0}, 6, 3, 3, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClosingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ClosingChange closing_changes[] = {
    {closing_game, 85757, 0x00},
    {closing_game, 85758, 0x00},
    {closing_game, 85759, 0x00},
    {closing_game, 85757, 0x00},
    {closing_game, 85758, 0x00},
    {closing_game, 85759, 0x00},
    {closing_game, 85757, 0x00},
    {closing_game, 85758, 0x00},
    {closing_game, 85759, 0x00},
};
enum ClosingCalled : uint8_t { closing_calls_detach, closing_calls_destroy };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClosingCall {
    ClosingCalled called{};
    uint8_t argument_count{};
    ClosingRef arguments[2]{};
    ClosingRef result{};
};
inline constexpr ClosingCall closing_calls[] = {
    {closing_calls_detach, 1, {{closing_dialog, 0}}, {-1, 0}},
    {closing_calls_detach, 1, {{closing_dialog, 0}}, {-1, 0}},
    {closing_calls_destroy, 2, {{closing_dialog, 0}, {-1, 1}}, {-1, 0}},
    {closing_calls_detach, 1, {{closing_dialog, 0}}, {-1, 0}},
    {closing_calls_destroy, 2, {{closing_replacement, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases rsyrynzssz.

// Reference cases, generated: set txsmzjzzrv, 7 cases. Do not edit by hand.
enum PlacementBuffer : int8_t { placement_dialog, placement_desktop, placement_parent, placement_children, placement_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PlacementRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PlacementCase {
    const char* name{};
    PlacementRef window{};
    int32_t dialog_left{};
    int32_t dialog_top{};
    int32_t dialog_width{};
    int32_t dialog_height{};
    PlacementRef dialog_parent{};
    PlacementRef dialog_begin{};
    PlacementRef dialog_end{};
    int32_t desktop_width{};
    int32_t desktop_height{};
    int32_t parent_left{};
    int32_t parent_top{};
    int32_t parent_width{};
    int32_t parent_height{};
    PlacementRef children_first{};
    int32_t child_left{};
    int32_t child_top{};
    int32_t child_width{};
    int32_t child_height{};
    PlacementRef child_parent{};
    PlacementRef screen{};
    int32_t result{};
    /// Index into placement_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr PlacementCase placement_cases[] = {
    {"bottom", {placement_dialog, 0}, 12, 18, 80, 20, {-1, 0}, {-1, 0}, {-1, 0}, 640, 480, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 1, 0, 3},
    {"margin", {placement_dialog, 0}, 12, 18, 2, 4, {-1, 0}, {-1, 0}, {-1, 0}, 640, 12, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 1, 3, 2},
    {"parent", {placement_dialog, 0}, 12, 18, 80, 20, {placement_parent, 0}, {-1, 0}, {-1, 0}, 640, 480, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 1, 5, 2},
    {"wrap", {placement_dialog, 0}, 12, 18, 80, 20, {placement_parent, 0}, {-1, 0}, {-1, 0}, 640, (-2147483647 - 1), 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 1, 7, 2},
    {"tall", {placement_dialog, 0}, 12, 18, 88, 45, {-1, 0}, {-1, 0}, {-1, 0}, 640, 1200, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 1, 9, 3},
    {"carry child", {placement_dialog, 0}, 12, 18, 80, 20, {-1, 0}, {placement_children, 252}, {placement_children, 256}, 640, 480, 0, 0, 0, 0, {placement_child, 0}, 17, 21, 8, 9, {placement_dialog, 0}, {placement_desktop, 0}, 939529217, 12, 6},
    {"reserved", {placement_dialog, 0}, 12, 18, 80, 20, {-1, 0}, {placement_children, 0}, {placement_children, 0}, 640, 480, 0, 0, 0, 0, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {placement_desktop, 0}, 939528961, 18, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PlacementChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PlacementChange placement_changes[] = {
    {placement_dialog, 4, 0x00},
    {placement_dialog, 8, 0xc4},
    {placement_dialog, 9, 0x01},
    {placement_dialog, 4, 0x03},
    {placement_dialog, 8, 0x01},
    {placement_dialog, 4, 0x03},
    {placement_dialog, 8, 0x50},
    {placement_dialog, 4, 0x03},
    {placement_dialog, 8, 0x50},
    {placement_dialog, 4, 0x00},
    {placement_dialog, 8, 0x7b},
    {placement_dialog, 9, 0x04},
    {placement_dialog, 4, 0x00},
    {placement_dialog, 8, 0xc4},
    {placement_dialog, 9, 0x01},
    {placement_child, 4, 0x05},
    {placement_child, 8, 0xc7},
    {placement_child, 9, 0x01},
    {placement_dialog, 4, 0x00},
    {placement_dialog, 8, 0xc4},
    {placement_dialog, 9, 0x01},
};
// End of reference cases txsmzjzzrv.

// Reference cases, generated: set swrwtxpgmj, 7 cases. Do not edit by hand.
enum MovementBuffer : int8_t { movement_dialog, movement_desktop, movement_parent, movement_children, movement_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MovementRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MovementCase {
    const char* name{};
    MovementRef window{};
    int32_t x{};
    int32_t y{};
    int32_t dialog_left{};
    int32_t dialog_top{};
    int32_t dialog_width{};
    int32_t dialog_height{};
    MovementRef dialog_parent{};
    MovementRef dialog_begin{};
    MovementRef dialog_end{};
    int32_t desktop_width{};
    int32_t desktop_height{};
    int32_t parent_left{};
    int32_t parent_top{};
    int32_t parent_width{};
    int32_t parent_height{};
    MovementRef children_first{};
    int32_t child_left{};
    int32_t child_top{};
    int32_t child_width{};
    int32_t child_height{};
    MovementRef child_parent{};
    MovementRef screen{};
    int32_t result{};
    /// Index into movement_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr MovementCase movement_cases[] = {
    {"bottom", {movement_dialog, 0}, 0, 452, 12, 18, 80, 20, {-1, 0}, {-1, 0}, {-1, 0}, 640, 480, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 0, 0, 3},
    {"margin", {movement_dialog, 0}, 0, 0, 12, 18, 2, 4, {-1, 0}, {-1, 0}, {-1, 0}, 640, 12, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 0, 3, 2},
    {"parent", {movement_dialog, 0}, 0, 452, 12, 18, 80, 20, {movement_parent, 0}, {-1, 0}, {-1, 0}, 640, 480, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 0, 5, 2},
    {"wrap", {movement_dialog, 0}, 0, 2147483620, 12, 18, 80, 20, {movement_parent, 0}, {-1, 0}, {-1, 0}, 640, (-2147483647 - 1), 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 0, 7, 2},
    {"tall", {movement_dialog, 0}, 0, 1147, 12, 18, 88, 45, {-1, 0}, {-1, 0}, {-1, 0}, 640, 1200, 3, 10, 180, 90, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 0, 9, 3},
    {"carry child", {movement_dialog, 0}, 0, 452, 12, 18, 80, 20, {-1, 0}, {movement_children, 252}, {movement_children, 256}, 640, 480, 0, 0, 0, 0, {movement_child, 0}, 17, 21, 8, 9, {movement_dialog, 0}, {movement_desktop, 0}, 939529216, 12, 6},
    {"reserved", {movement_dialog, 0}, 0, 452, 12, 18, 80, 20, {-1, 0}, {movement_children, 0}, {movement_children, 0}, 640, 480, 0, 0, 0, 0, {-1, 0}, 0, 0, 0, 0, {-1, 0}, {movement_desktop, 0}, 939528960, 18, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MovementChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MovementChange movement_changes[] = {
    {movement_dialog, 4, 0x00},
    {movement_dialog, 8, 0xc4},
    {movement_dialog, 9, 0x01},
    {movement_dialog, 4, 0x03},
    {movement_dialog, 8, 0x01},
    {movement_dialog, 4, 0x03},
    {movement_dialog, 8, 0x50},
    {movement_dialog, 4, 0x03},
    {movement_dialog, 8, 0x50},
    {movement_dialog, 4, 0x00},
    {movement_dialog, 8, 0x7b},
    {movement_dialog, 9, 0x04},
    {movement_dialog, 4, 0x00},
    {movement_dialog, 8, 0xc4},
    {movement_dialog, 9, 0x01},
    {movement_child, 4, 0x05},
    {movement_child, 8, 0xc7},
    {movement_child, 9, 0x01},
    {movement_dialog, 4, 0x00},
    {movement_dialog, 8, 0xc4},
    {movement_dialog, 9, 0x01},
};
// End of reference cases swrwtxpgmj.

// Reference cases, generated: set twkwqjprjz, 5 cases. Do not edit by hand.
enum SelectionBuffer : int8_t { selection_tokens, selection_first, selection_second, selection_storage, selection_mask };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SelectionCase {
    const char* name{};
    SelectionRef source{};
    int32_t add{};
    int32_t screen{};
    /// Index into selection_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SelectionCase selection_cases[] = {
    {"count drops", {selection_tokens, 0}, 9, 8, 0, 11},
    {"expression", {selection_tokens, 0}, 9, 8, 11, 10},
    {"definition", {selection_tokens, 0}, 9, 8, 21, 11},
    {"category", {selection_tokens, 0}, 9, 8, 32, 12},
    {"no words", {selection_tokens, 0}, 9, 8, 44, 5},
};
enum SelectionCalled : uint8_t { selection_calls_count, selection_calls_word, selection_calls_expression, selection_calls_definition, selection_calls_category, selection_calls_apply, selection_calls_allocate, selection_calls_free, selection_calls_compile_expression, selection_calls_compile_name };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionCall {
    SelectionCalled called{};
    uint8_t argument_count{};
    SelectionRef arguments[3]{};
    SelectionRef result{};
};
inline constexpr SelectionCall selection_calls[] = {
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 1}, {-3, 0}}, {selection_first, 0}},
    {selection_calls_allocate, 1, {{-1, 33}}, {selection_storage, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 2}, {-3, 0}}, {selection_second, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 2}},
    {selection_calls_expression, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_definition, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_category, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_apply, 3, {{-2, 0}, {-1, 9}, {-1, 8}}, {-1, 0}},
    {selection_calls_free, 1, {{selection_storage, 0}}, {-1, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 1}, {-3, 0}}, {selection_first, 0}},
    {selection_calls_allocate, 1, {{-1, 33}}, {selection_storage, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 2}, {-3, 0}}, {selection_second, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 2}},
    {selection_calls_expression, 1, {{selection_storage, 1}}, {-1, 1}},
    {selection_calls_compile_expression, 2, {{-2, 0}, {-2, 0}}, {selection_mask, 0}},
    {selection_calls_apply, 3, {{-2, 0}, {-1, 9}, {-1, 8}}, {-1, 0}},
    {selection_calls_free, 1, {{selection_storage, 0}}, {-1, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 1}, {-3, 0}}, {selection_first, 0}},
    {selection_calls_allocate, 1, {{-1, 33}}, {selection_storage, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 4}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 2}, {-3, 0}}, {selection_second, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 2}},
    {selection_calls_expression, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_definition, 1, {{selection_storage, 1}}, {-1, 1}},
    {selection_calls_compile_name, 1, {{selection_storage, 1}}, {selection_mask, 0}},
    {selection_calls_apply, 3, {{-2, 0}, {-1, 9}, {-1, 8}}, {-1, 0}},
    {selection_calls_free, 1, {{selection_storage, 0}}, {-1, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 3}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 1}, {-3, 0}}, {selection_first, 0}},
    {selection_calls_allocate, 1, {{-1, 33}}, {selection_storage, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 3}},
    {selection_calls_word, 3, {{selection_tokens, 0}, {-1, 2}, {-3, 0}}, {selection_second, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 3}},
    {selection_calls_expression, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_definition, 1, {{selection_storage, 1}}, {-1, 0}},
    {selection_calls_category, 1, {{selection_storage, 1}}, {-1, 1}},
    {selection_calls_compile_name, 1, {{selection_storage, 1}}, {selection_mask, 0}},
    {selection_calls_apply, 3, {{-2, 0}, {-1, 9}, {-1, 8}}, {-1, 0}},
    {selection_calls_free, 1, {{selection_storage, 0}}, {-1, 0}},
    {selection_calls_count, 1, {{selection_tokens, 0}}, {-1, 1}},
    {selection_calls_expression, 1, {{-3, 0}}, {-1, 0}},
    {selection_calls_definition, 1, {{-3, 0}}, {-1, 0}},
    {selection_calls_category, 1, {{-3, 0}}, {-1, 0}},
    {selection_calls_apply, 3, {{-2, 0}, {-1, 9}, {-1, 8}}, {-1, 0}},
};
// End of reference cases twkwqjprjz.

// Reference cases, generated: set khrhzvxskg, 4 cases. Do not edit by hand.
enum KeypressBuffer : int8_t { keypress_dialog, keypress_event, keypress_control };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct KeypressRef {
    int8_t buffer{};
    int64_t offset{};
};
struct KeypressCase {
    const char* name{};
    KeypressRef window{};
    KeypressRef key{};
    KeypressRef dialog_edit{};
    int32_t event_code{};
    int32_t result{};
    /// Index into keypress_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr KeypressCase keypress_cases[] = {
    {"enter without edit", {keypress_dialog, 0}, {keypress_event, 0}, {-1, 0}, 13, 1, 0, 0},
    {"escape", {keypress_dialog, 0}, {keypress_event, 0}, {keypress_control, 0}, 27, 1113857, 0, 2},
    {"escape without edit", {keypress_dialog, 0}, {keypress_event, 0}, {-1, 0}, 27, 1113857, 2, 1},
    {"forward", {keypress_dialog, 0}, {keypress_event, 0}, {keypress_control, 0}, 65, -1716864052, 3, 1},
};
enum KeypressCalled : uint8_t { keypress_calls_focus, keypress_calls_close, keypress_calls_other };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct KeypressCall {
    KeypressCalled called{};
    uint8_t argument_count{};
    KeypressRef arguments[2]{};
    KeypressRef result{};
};
inline constexpr KeypressCall keypress_calls[] = {
    {keypress_calls_focus, 1, {{keypress_control, 0}}, {-1, 0}},
    {keypress_calls_close, 1, {{keypress_dialog, 0}}, {-1, 1113856}},
    {keypress_calls_close, 1, {{keypress_dialog, 0}}, {-1, 1113856}},
    {keypress_calls_other, 2, {{keypress_dialog, 0}, {keypress_event, 0}}, {-1, 2578103244}},
};
// End of reference cases khrhzvxskg.

// Reference cases, generated: set ryzxhrmzmx, 22 cases. Do not edit by hand.
enum SubmitBuffer : int8_t { submit_dialog, submit_event, submit_control, submit_game, submit_line };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SubmitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SubmitCase {
    const char* name{};
    SubmitRef window{};
    SubmitRef key{};
    SubmitRef dialog_edit{};
    uint8_t dialog_command[10]{};
    uint8_t dialog_chat[10]{};
    int32_t event_code{};
    uint8_t game_seat{};
    uint16_t game_link{};
    SubmitRef current{};
    SubmitRef copy_line{};
    int32_t result{};
    /// Index into submit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SubmitCase submit_cases[] = {
    {"line 0", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 1u, {submit_game, 0}, {-1, 0}, 1113857, 0, 4},
    {"line 1", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 2u, {submit_game, 0}, {-1, 0}, 1, 4, 2},
    {"line 2", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 4u, {submit_game, 0}, {-1, 0}, 1113857, 6, 4},
    {"line 3", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 2u, {submit_game, 0}, {-1, 0}, 180149761, 10, 3},
    {"line 4", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 13, 4},
    {"line 5", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 17, 4},
    {"line 6", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 21, 4},
    {"line 7", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 25, 4},
    {"line 8", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 29, 5},
    {"line 9", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 34, 5},
    {"line 10", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 39, 5},
    {"line 11", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 44, 4},
    {"line 12", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 48, 4},
    {"line 13", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 52, 5},
    {"line 14", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 57, 5},
    {"line 15", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 62, 4},
    {"line 16", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 66, 3},
    {"line 17", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 69, 4},
    {"line 18", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 73, 4},
    {"line 19", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 77, 4},
    {"line 20", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 2u, {submit_game, 0}, {-1, 0}, 180149761, 81, 3},
    {"line 21", {submit_dialog, 0}, {submit_event, 0}, {submit_control, 0}, {11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u}, {31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 13, 3u, 0u, {submit_game, 0}, {-1, 0}, 1113857, 84, 5},
};
enum SubmitCalled : uint8_t { submit_calls_close, submit_calls_read_line, submit_calls_copy, submit_calls_send, submit_calls_dispatch };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SubmitCall {
    SubmitCalled called{};
    uint8_t argument_count{};
    SubmitRef arguments[5]{};
    SubmitRef result{};
};
inline constexpr SubmitCall submit_calls[] = {
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 171}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 171}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 171}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 171}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 171}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_read_line, 4, {{-2, 0}, {submit_control, 121}, {-1, 0}, {-1, 4294967295}}, {-1, 0}},
    {submit_calls_copy, 3, {{-2, 0}, {submit_line, 1}, {-1, 257}}, {-1, 0}},
    {submit_calls_dispatch, 2, {{-2, 0}, {-1, 1}}, {-1, 180149760}},
    {submit_calls_send, 5, {{submit_game, 10036}, {submit_dialog, 161}, {-2, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {submit_calls_close, 1, {{submit_dialog, 0}}, {-1, 1113856}},
};
// End of reference cases ryzxhrmzmx.

// clang-format on

/// Pointed-to bytes recorded with the calls, in case order.
struct SelectionBytes {
    const char* first{};
    const char* second{};
    const char* text{};
    UnitMask compiled;
    UnitMask applied;
};

constexpr SelectionBytes selection_bytes[] = {
    {"alpha",
     "beta",
     "alpha beta",
     {{0x36251403u,
       0x7a695847u,
       0xbead9c8bu,
       0x02f1e0cfu,
       0x46352413u,
       0x8a796857u,
       0xcebdac9bu,
       0x1201f0dfu,
       0x56453423u,
       0x9a897867u,
       0xdecdbcabu,
       0x221100efu,
       0x66554433u,
       0xaa998877u,
       0xeeddccbbu,
       0x322110ffu}},
     {{0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x53423120u,
       0x97867564u,
       0xdbcab9a8u,
       0x1f0efdecu,
       0x63524130u,
       0xa7968574u,
       0xebdac9b8u,
       0x2f1e0dfcu,
       0x73625140u,
       0xb7a69584u,
       0xfbead9c8u,
       0x3f2e1d0cu,
       0x83726150u,
       0xc7b6a594u,
       0x0bfae9d8u,
       0x4f3e2d1cu}},
     {{0x53423120u,
       0x97867564u,
       0xdbcab9a8u,
       0x1f0efdecu,
       0x63524130u,
       0xa7968574u,
       0xebdac9b8u,
       0x2f1e0dfcu,
       0x73625140u,
       0xb7a69584u,
       0xfbead9c8u,
       0x3f2e1d0cu,
       0x83726150u,
       0xc7b6a594u,
       0x0bfae9d8u,
       0x4f3e2d1cu}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x705f4e3du,
       0xb4a39281u,
       0xf8e7d6c5u,
       0x3c2b1a09u,
       0x806f5e4du,
       0xc4b3a291u,
       0x08f7e6d5u,
       0x4c3b2a19u,
       0x907f6e5du,
       0xd4c3b2a1u,
       0x1807f6e5u,
       0x5c4b3a29u,
       0xa08f7e6du,
       0xe4d3c2b1u,
       0x281706f5u,
       0x6c5b4a39u}},
     {{0x705f4e3du,
       0xb4a39281u,
       0xf8e7d6c5u,
       0x3c2b1a09u,
       0x806f5e4du,
       0xc4b3a291u,
       0x08f7e6d5u,
       0x4c3b2a19u,
       0x907f6e5du,
       0xd4c3b2a1u,
       0x1807f6e5u,
       0x5c4b3a29u,
       0xa08f7e6du,
       0xe4d3c2b1u,
       0x281706f5u,
       0x6c5b4a39u}}},
    {"alpha",
     "beta",
     "alpha beta",
     {{0x8d7c6b5au,
       0xd1c0af9eu,
       0x1504f3e2u,
       0x59483726u,
       0x9d8c7b6au,
       0xe1d0bfaeu,
       0x251403f2u,
       0x69584736u,
       0xad9c8b7au,
       0xf1e0cfbeu,
       0x35241302u,
       0x79685746u,
       0xbdac9b8au,
       0x01f0dfceu,
       0x45342312u,
       0x89786756u}},
     {{0x8d7c6b5au,
       0xd1c0af9eu,
       0x1504f3e2u,
       0x59483726u,
       0x9d8c7b6au,
       0xe1d0bfaeu,
       0x251403f2u,
       0x69584736u,
       0xad9c8b7au,
       0xf1e0cfbeu,
       0x35241302u,
       0x79685746u,
       0xbdac9b8au,
       0x01f0dfceu,
       0x45342312u,
       0x89786756u}}},
    {"alpha",
     "beta",
     "",
     {{0xaa998877u,
       0xeeddccbbu,
       0x322110ffu,
       0x76655443u,
       0xbaa99887u,
       0xfeeddccbu,
       0x4231200fu,
       0x86756453u,
       0xcab9a897u,
       0x0efdecdbu,
       0x5241301fu,
       0x96857463u,
       0xdac9b8a7u,
       0x1e0dfcebu,
       0x6251402fu,
       0xa6958473u}},
     {{0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u,
       0x00000000u}}},
};
static_assert(std::size(selection_cases) == std::size(selection_bytes));

/// Text at copy, dispatch and delivery, and the ten bytes read by delivery.
struct LineBytes {
    const char* input{};
    const char* command{};
    const char* sent{};
    std::array<uint8_t, 10> recipients;
};

constexpr LineBytes line_bytes[] = {
    {"hello", nullptr, "hello", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"hello", nullptr, nullptr, {}},
    {"hello", nullptr, "hello", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"+page", "page", nullptr, {}},
    {"+PAGE", "PAGE", nullptr, {}},
    {"+Page extra", "Page extra", nullptr, {}},
    {"+p", "p", nullptr, {}},
    {"+p down", "p down", nullptr, {}},
    {"+pagex", "pagex", "+pagex", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"+pX", "pX", "+pX", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"+", "", "+", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"   hi", nullptr, "hi", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {" ", nullptr, "", {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"+xage extra", "xage extra", "+xage extra", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"  +x down", "x down", "+x down", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
    {"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbb",
     nullptr,
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
     "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb",
     {31, 32, 33, 34, 35, 36, 37, 38, 39, 40}},
    {"", nullptr, nullptr, {}},
    {"+page", "page", nullptr, {}},
    {" +P up", "P up", nullptr, {}},
    {"+pAge X", "pAge X", nullptr, {}},
    {"+x", "x", nullptr, {}},
    {"+page\t", "page\t", "+page\t", {11, 12, 13, 14, 15, 16, 17, 18, 19, 20}},
};
static_assert(std::size(submit_cases) == std::size(line_bytes));
namespace gui = oa::kingdoms::ui::gui;
namespace console = oa::kingdoms::ui::console;
using oa::kingdoms::oa_ref32;

struct Owner {
    oa_ref32 slot{};
    oa_ref32 allocation{};
    oa_ref32 constructed{};
    oa_ref32 after_detach{};
    oa_ref32 finished{};
    oa_ref32 destroyed{};
    oa_ref32 released{};
    int32_t flag{};
    int32_t result{};
    std::string order;

    static Owner& from(void* context) { return *static_cast<Owner*>(context); }

    gui::ToolkitStore store() {
        gui::ToolkitStore s{};
        s.context = this;
        s.allocate = [](void* context, uint32_t size) {
            auto& owner = from(context);
            owner.order += " allocate";
            OA_CHECK(size == 186);
            return owner.allocation;
        };
        s.release = [](void* context, oa_ref32 ref) {
            auto& owner = from(context);
            owner.order += " release";
            OA_CHECK(ref == owner.slot);
            OA_CHECK(ref == owner.destroyed);
            owner.released = ref;
        };
        return s;
    }

    DialogHooks hooks() {
        DialogHooks h{};
        h.context = this;
        h.get_dialog = [](void* context) {
            auto& owner = from(context);
            owner.order += " get";
            return owner.slot;
        };
        h.set_dialog = [](void* context, oa_ref32 ref) {
            auto& owner = from(context);
            owner.order += " set";
            owner.slot = ref;
        };
        h.construct_dialog = [](void* context, oa_ref32 ref) {
            auto& owner = from(context);
            owner.order += " construct";
            OA_CHECK(ref == owner.allocation && owner.slot == 0);
            return owner.constructed;
        };
        h.finish_window = [](void* context, oa_ref32 ref) {
            auto& owner = from(context);
            owner.order += " finish";
            OA_CHECK(ref == owner.slot);
            owner.finished = ref;
            return owner.result;
        };
        h.detach_dialog = [](void* context, oa_ref32 ref) {
            auto& owner = from(context);
            owner.order += " detach";
            OA_CHECK(ref == owner.slot);
            owner.slot = owner.after_detach;
        };
        h.destroy_dialog_body = [](void* context, oa_ref32 ref, int32_t flag) {
            auto& owner = from(context);
            owner.order += " destroy";
            OA_CHECK(ref == owner.slot);
            owner.destroyed = ref;
            owner.flag = flag;
        };
        return h;
    }
};

void check_lifetime() {
    // References of the two blocks in the recorded game slot.
    constexpr oa_ref32 storage = 0x38016000;
    constexpr oa_ref32 dialog = 0x38016100;
    for (const auto& c : opening_cases) {
        Owner owner{};
        const auto* calls = opening_calls + c.first_call;
        const auto& finish = calls[c.call_count - 1];
        owner.allocation = calls[0].result.buffer == opening_storage ? storage : 0;
        if (owner.allocation != 0) {
            const auto& construct = calls[1];
            OA_CHECK(construct.called == opening_calls_construct);
            OA_CHECK(construct.arguments[0].buffer == opening_storage);
            if (construct.result.buffer == opening_dialog)
                owner.constructed = dialog;
            if (construct.result.buffer == opening_storage)
                owner.constructed = storage;
        }
        owner.result = static_cast<int32_t>(finish.result.offset);
        OA_CHECK(console::console_create_dialog(owner.store(), owner.hooks()) == c.result);
        OA_CHECK(
            owner.order ==
            (owner.allocation ? " get allocate construct set finish" : " get allocate set finish")
        );
        OA_CHECK(owner.slot == owner.constructed);
        OA_CHECK(owner.finished == owner.constructed);
        OA_CHECK(
            owner.finished == (finish.arguments[0].buffer == opening_dialog    ? dialog
                               : finish.arguments[0].buffer == opening_storage ? storage
                                                                               : 0)
        );
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = opening_changes[c.first_change + i];
            OA_CHECK(change.buffer == opening_game);
            OA_CHECK(
                reinterpret_cast<const uint8_t*>(&owner.slot)[change.offset - 85756] == change.value
            );
        }
    }
    Owner occupied{};
    occupied.slot = dialog;
    console::console_create_dialog(occupied.store(), occupied.hooks());
    OA_CHECK(occupied.order == " get" && occupied.slot == dialog);

    for (const auto& c : closing_cases) {
        Owner owner{};
        owner.slot = c.game_slot.buffer == closing_dialog ? dialog : 0;
        if (c.call_count == 2) {
            // The detach operation either leaves the dialog in place or installs another.
            owner.after_detach = c.replacement_table.buffer == closing_methods &&
                                         std::strcmp(c.name, "new dialog") == 0
                                     ? storage
                                     : dialog;
        }
        console::console_destroy_dialog(owner.store(), owner.hooks());
        OA_CHECK(owner.slot == 0);
        if (c.call_count == 2) {
            const auto& destroy = closing_calls[c.first_call + 1];
            const auto live = destroy.arguments[0].buffer == closing_replacement ? storage : dialog;
            OA_CHECK(owner.order == " get detach get destroy release set");
            OA_CHECK(owner.destroyed == live);
            OA_CHECK(owner.flag == destroy.arguments[1].offset);
            OA_CHECK(owner.released == live);
        } else {
            OA_CHECK(owner.order == (c.call_count ? " get detach get set" : " get"));
            OA_CHECK(owner.destroyed == 0 && owner.released == 0);
        }
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto change = closing_changes[c.first_change + i];
            OA_CHECK(change.buffer == closing_game);
            OA_CHECK(
                reinterpret_cast<const uint8_t*>(&owner.slot)[change.offset - 85756] == change.value
            );
        }
    }
}

struct Windows {
    ConsoleDialog dialog{};
    oa::kingdoms::KingdomsWindow parent{};
    oa::kingdoms::KingdomsWindow child{};
    oa::kingdoms::KingdomsUiBlock desktop{};
    oa_ref32 entry{};
    // The vector's first occupied entry straddles a change in the upper result bytes.
    static constexpr oa_ref32 children = 0x38001300;

    static uint8_t* bytes(void* context, oa_ref32 ref) {
        auto& w = *static_cast<Windows*>(context);
        switch (ref) {
        case 1:
            return reinterpret_cast<uint8_t*>(&w.desktop);
        case 2:
            return reinterpret_cast<uint8_t*>(&w.parent);
        case 3:
            return reinterpret_cast<uint8_t*>(&w.dialog);
        case 4:
            return reinterpret_cast<uint8_t*>(&w.child);
        case children + 252:
            return reinterpret_cast<uint8_t*>(&w.entry);
        default:
            OA_CHECK(false);
            return nullptr;
        }
    }
};

void check_placement() {
    static_assert(std::size(movement_cases) == std::size(placement_cases));
    for (std::size_t i = 0; i < std::size(placement_cases); ++i) {
        const auto& c = placement_cases[i];
        const auto& move = movement_cases[i];
        Windows w{};
        auto& window = w.dialog.window;
        window.left = c.dialog_left;
        window.top = c.dialog_top;
        window.width = c.dialog_width;
        window.height = c.dialog_height;
        window.parent = c.dialog_parent.buffer == placement_parent ? 2 : 0;
        if (c.dialog_begin.buffer == placement_children) {
            window.children_begin =
                Windows::children + static_cast<oa_ref32>(c.dialog_begin.offset);
            window.children_end = Windows::children + static_cast<oa_ref32>(c.dialog_end.offset);
        }
        w.entry = c.children_first.buffer == placement_child ? 4 : 0;
        w.child.parent = c.child_parent.buffer == placement_dialog ? 3 : 0;
        w.child.left = c.child_left;
        w.child.top = c.child_top;
        w.child.width = c.child_width;
        w.child.height = c.child_height;
        w.parent.left = c.parent_left;
        w.parent.top = c.parent_top;
        w.parent.width = c.parent_width;
        w.parent.height = c.parent_height;
        w.desktop.leading[gui::toolkit_rules::desktop_width_word] = c.desktop_width;
        w.desktop.leading[gui::toolkit_rules::desktop_height_word] = c.desktop_height;
        auto expected = w;
        for (uint32_t j = 0; j < c.change_count; ++j) {
            const auto change = placement_changes[c.first_change + j];
            OA_CHECK(change.buffer == placement_dialog || change.buffer == placement_child);
            auto* bytes = Windows::bytes(&expected, change.buffer == placement_dialog ? 3 : 4);
            bytes[change.offset] = change.value;
        }
        gui::ToolkitStore store{};
        store.context = &w;
        store.bytes = Windows::bytes;
        const gui::ToolkitAccess access(store, {}, 1);
        OA_CHECK(access.desktop_height() == c.desktop_height);
        const int32_t result = console::console_place_dialog_bottom(w.dialog, access);
        OA_CHECK(result == c.result);
        OA_CHECK((result & ~255) == (move.result & ~255));
        OA_CHECK(std::memcmp(&w.dialog, &expected.dialog, sizeof w.dialog) == 0);
        OA_CHECK(std::memcmp(&w.child, &expected.child, sizeof w.child) == 0);
        OA_CHECK(std::memcmp(&w.parent, &expected.parent, sizeof w.parent) == 0);
        OA_CHECK(std::memcmp(&w.desktop, &expected.desktop, sizeof w.desktop) == 0);
        OA_CHECK(w.entry == expected.entry);
        OA_CHECK(c.change_count == move.change_count);
        for (uint32_t j = 0; j < move.change_count; ++j) {
            const auto change = movement_changes[move.first_change + j];
            const auto* bytes = Windows::bytes(&w, change.buffer == movement_dialog ? 3 : 4);
            OA_CHECK(bytes[change.offset] == change.value);
        }
    }
}

struct Selection {
    const SelectionBytes& bytes;
    std::span<const SelectionCall> calls;
    int tokens{};
    int names{};
    UnitMask applied{};
    int applies{};

    static Selection& from(void* context) { return *static_cast<Selection*>(context); }

    SelectionCall take(SelectionCalled kind) {
        // The local string owns its storage. Only its allocator calls are internal.
        while (!calls.empty() && (calls.front().called == selection_calls_allocate ||
                                  calls.front().called == selection_calls_free)) {
            calls = calls.subspan(1);
        }
        if (calls.empty()) {
            OA_CHECK(false);
            return {};
        }
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    SelectionCall parse(SelectionCalled kind, const char* text) {
        const std::string copy(text);
        OA_CHECK(copy == bytes.text);
        return take(kind);
    }

    SelectHooks hooks() {
        SelectHooks h{};
        h.context = this;
        h.token_count = [](void* context, const void* source) {
            auto& s = from(context);
            OA_CHECK(source == &s.tokens);
            return static_cast<int32_t>(s.take(selection_calls_count).result.offset);
        };
        h.token_word = [](void* context, const void* source, int32_t index, const void* fallback) {
            auto& s = from(context);
            OA_CHECK(source == &s.tokens && fallback == &s.names);
            const auto call = s.take(selection_calls_word);
            OA_CHECK(index == call.arguments[1].offset);
            return call.result.buffer == selection_first ? s.bytes.first : s.bytes.second;
        };
        h.has_operator = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_expression, text).result.offset
            );
        };
        h.is_definition = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_definition, text).result.offset
            );
        };
        h.is_category = [](void* context, const char* text) {
            return static_cast<int32_t>(
                from(context).parse(selection_calls_category, text).result.offset
            );
        };
        h.compile_expression = [](void* context, const char* text) {
            auto& s = from(context);
            OA_CHECK(
                s.parse(selection_calls_compile_expression, text).result.buffer == selection_mask
            );
            return s.bytes.compiled;
        };
        h.compile_name = [](void* context, const char* text) {
            auto& s = from(context);
            OA_CHECK(s.parse(selection_calls_compile_name, text).result.buffer == selection_mask);
            return s.bytes.compiled;
        };
        h.apply_mask = [](void* context, const UnitMask& mask, int32_t add, int32_t screen) {
            auto& s = from(context);
            const auto call = s.take(selection_calls_apply);
            OA_CHECK(add == call.arguments[1].offset && screen == call.arguments[2].offset);
            s.applied = mask;
            ++s.applies;
        };
        return h;
    }
};

void check_select() {
    for (std::size_t i = 0; i < std::size(selection_cases); ++i) {
        const auto& c = selection_cases[i];
        Selection selection{
            selection_bytes[i], std::span(selection_calls).subspan(c.first_call, c.call_count)
        };
        console::console_select_unit_mask(
            &selection.tokens, c.add, c.screen, &selection.names, selection.hooks()
        );
        OA_CHECK(selection.applies == 1);
        OA_CHECK(
            std::memcmp(&selection.applied, &selection_bytes[i].applied, sizeof(UnitMask)) == 0
        );
        OA_CHECK(
            selection.calls.empty() ||
            (selection.calls.size() == 1 && selection.calls.front().called == selection_calls_free)
        );
    }
}

struct Keys {
    ConsoleDialog dialog{};
    ConsoleKeyEvent event{};
    const char* line{};
    std::vector<KeypressCalled> keys{};
    std::vector<SubmitCalled> submit{};
    std::string command{};
    std::string sent{};
    std::array<uint8_t, 10> recipients{};
    oa::kingdoms::KingdomsPlayer* player{};
    int32_t flag{};
    int32_t kind{};
    int32_t extra{};

    static Keys& from(void* context) { return *static_cast<Keys*>(context); }

    int32_t press(oa::kingdoms::KingdomsGame& game, int32_t code) {
        event.code = code;
        DialogHooks h{};
        h.context = this;
        h.close_edit = [](void* context, ConsoleDialog* dialog) {
            auto& k = from(context);
            OA_CHECK(dialog == &k.dialog);
            k.keys.push_back(keypress_calls_close);
            k.submit.push_back(submit_calls_close);
            return 0x10ff00;
        };
        h.edit_text = [](void* context, oa_ref32 edit) {
            auto& k = from(context);
            OA_CHECK(edit == 37);
            k.submit.push_back(submit_calls_read_line);
            return k.line;
        };
        h.focus_edit = [](void* context, oa_ref32 edit) {
            OA_CHECK(edit == 37);
            from(context).keys.push_back(keypress_calls_focus);
        };
        h.other_key = [](void* context, ConsoleDialog* dialog, const ConsoleKeyEvent* event) {
            auto& k = from(context);
            OA_CHECK(dialog == &k.dialog && event == &k.event);
            k.keys.push_back(keypress_calls_other);
            return static_cast<int32_t>(0x99aabbcc);
        };
        h.dispatch_command = [](void* context, const char* text, int32_t flag) {
            auto& k = from(context);
            k.submit.push_back(submit_calls_dispatch);
            k.command = text;
            k.flag = flag;
            return 0xabcde00;
        };
        h.send_line = [](void* context,
                         oa::kingdoms::KingdomsPlayer* player,
                         std::span<const uint8_t, 10> recipients,
                         const char* text,
                         int32_t kind,
                         int32_t extra) {
            auto& k = from(context);
            k.submit.push_back(submit_calls_send);
            k.player = player;
            std::copy(recipients.begin(), recipients.end(), k.recipients.begin());
            k.sent = text;
            k.kind = kind;
            k.extra = extra;
        };
        return console::console_handle_dialog_keys(dialog, event, game, h);
    }
};

void check_keys() {
    auto game = std::make_unique<oa::kingdoms::KingdomsGame>();
    for (const auto& c : keypress_cases) {
        Keys k{};
        k.dialog.edit = c.dialog_edit.buffer == keypress_control ? 37 : 0;
        OA_CHECK(k.press(*game, c.event_code) == c.result);
        std::vector<KeypressCalled> expected;
        for (uint32_t i = 0; i < c.call_count; ++i)
            expected.push_back(keypress_calls[c.first_call + i].called);
        OA_CHECK(k.keys == expected);
        for (auto call : k.submit)
            OA_CHECK(call == submit_calls_close);
    }
    for (std::size_t i = 0; i < std::size(submit_cases); ++i) {
        const auto& c = submit_cases[i];
        const auto& bytes = line_bytes[i];
        Keys k{};
        game->local_seat = c.game_seat;
        game->link_flags = c.game_link;
        k.dialog.edit = 37;
        std::memcpy(k.dialog.command_recipients, c.dialog_command, 10);
        std::memcpy(k.dialog.chat_recipients, c.dialog_chat, 10);
        k.line = bytes.input;
        OA_CHECK(k.press(*game, c.event_code) == c.result);
        std::vector<SubmitCalled> expected;
        for (uint32_t j = 0; j < c.call_count; ++j) {
            const auto& call = submit_calls[c.first_call + j];
            if (call.called == submit_calls_copy) {
                OA_CHECK(call.arguments[2].offset == 257);
                if (std::strlen(bytes.input) == 300)
                    OA_CHECK(k.sent.size() == 256);
                continue;
            }
            expected.push_back(call.called);
            if (call.called == submit_calls_send) {
                OA_CHECK(k.player == &game->players[c.game_seat]);
                OA_CHECK(k.kind == call.arguments[3].offset && k.extra == call.arguments[4].offset);
                OA_CHECK(bytes.sent && k.sent == bytes.sent);
                OA_CHECK(k.recipients == bytes.recipients);
            }
            if (call.called == submit_calls_dispatch) {
                OA_CHECK(bytes.command && k.command == bytes.command);
                OA_CHECK(k.flag == call.arguments[1].offset);
            }
        }
        OA_CHECK(k.submit == expected);
        if (*bytes.input == '\0') {
            Keys no_text{};
            no_text.dialog.edit = 37;
            OA_CHECK(no_text.press(*game, c.event_code) == c.result);
            OA_CHECK(no_text.submit == expected);
        }
    }
}
#ifndef _WIN32
void check_unset_hook_ends_the_program() {
    int pipe_ends[2] = {-1, -1};
    if (pipe(pipe_ends) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(stdout);
    const pid_t child = fork();
    if (child < 0) {
        close(pipe_ends[0]);
        close(pipe_ends[1]);
        OA_CHECK(false);
        return;
    }
    if (child == 0) {
        if (dup2(pipe_ends[1], STDERR_FILENO) != -1) {
            console::console_create_dialog({}, DialogHooks{});
        }
        _exit(1);
    }
    close(pipe_ends[1]);
    char text[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof text) {
        const ssize_t got = read(pipe_ends[0], text + filled, sizeof text - 1 - filled);
        if (got <= 0) {
            break;
        }
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_ends[0]);
    text[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(WIFSIGNALED(status));
    OA_CHECK(WTERMSIG(status) == SIGABRT);
    OA_CHECK(std::strstr(text, "not implemented: get_dialog") != nullptr);
}
#endif

} // namespace

int main() {
    check_select();
    check_lifetime();
    check_placement();
    check_keys();
#ifndef _WIN32
    check_unset_hook_ends_the_program();
#endif
    return oa::test::check_exit_status();
}
