// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded edit inputs, changed bytes and service calls.
#pragma once
#include <cstdint>

namespace edit_cases {
// Reference cases, generated: set ytpqzgxvkq, 2 cases. Do not edit by hand.
enum BoxBoundsBuffer : int8_t { box_bounds_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxBoundsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxBoundsCase {
    BoxBoundsRef self{};
    int32_t widget_font{};
    /// Index into box_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_bounds_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoxBoundsCase box_bounds_cases[] = {
    {{box_bounds_widget, 0}, 27, 0, 1, 0, 1},
    {{box_bounds_widget, 0}, 11, 1, 2, 1, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoxBoundsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoxBoundsChange box_bounds_changes[] = {
    {box_bounds_widget, 133, 0x0f},
    {box_bounds_widget, 133, 0x01},
    {box_bounds_widget, 136, 0x80},
};

enum BoxBoundsCalled : uint8_t { box_bounds_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoxBoundsCall {
    BoxBoundsCalled called{};
    uint8_t argument_count{};
    BoxBoundsRef arguments[4]{};
    BoxBoundsRef result{};
};

inline constexpr BoxBoundsCall box_bounds_calls[] = {
    {box_bounds_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
    {box_bounds_calls_measure, 4, {{-1, 11}, {-2, 0}, {-2, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases ytpqzgxvkq.
// Reference cases, generated: set pjrsmwnhyq, 4 cases. Do not edit by hand.
enum BoxClassBuffer : int8_t { box_class_widget, box_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxClassCase {
    const char* name{};
    BoxClassRef self{};
    BoxClassRef text{};
    int32_t widget_count{};
    uint8_t result{};
};

inline constexpr BoxClassCase box_class_cases[] = {
    {"EditBox", {box_class_widget, 0}, {box_class_word, 0}, 2, 1u},
    {"editbox", {box_class_widget, 0}, {box_class_word, 0}, 2, 0u},
    {"EditBoxX", {box_class_widget, 0}, {box_class_word, 0}, 2, 0u},
    {"null", {box_class_widget, 0}, {-1, 0}, 2, 0u},
};

// End of reference cases pjrsmwnhyq.
// Reference cases, generated: set nxgzmyxhnj, 12 cases. Do not edit by hand.
enum BoxDeleteBuffer : int8_t { box_delete_widget, box_delete_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxDeleteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxDeleteCase {
    BoxDeleteRef self{};
    int32_t forward{};
    int32_t widget_width{};
    int32_t widget_font{};
    BoxDeleteRef widget_data{};
    int32_t widget_length{};
    int32_t widget_caret{};
    int32_t widget_inset{};
    /// Index into box_delete_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_delete_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoxDeleteCase box_delete_cases[] = {
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 4, 0, 4, 0, 0, 0, 1},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 4, 4, 4, 0, 0, 1, 1},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 4, 1, 4, 0, 4, 2, 0},
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 4, 3, 4, 4, 4, 2, 0},
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 4, 4, 4, 8, 3, 2, 0},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 4, 0, 4, 11, 5, 2, 0},
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 0, 0, 4, 16, 0, 2, 1},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 0, 0, 4, 16, 0, 3, 1},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 4, 3, 4, 16, 2, 4, 0},
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 4, 1, 4, 18, 6, 4, 0},
    {{box_delete_widget, 0}, 0, 62, 27, {box_delete_word, 0}, 128, 128, 4, 24, 3, 4, 0},
    {{box_delete_widget, 0}, 1, 62, 27, {box_delete_word, 0}, 128, 0, 4, 27, 6, 4, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoxDeleteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoxDeleteChange box_delete_changes[] = {
    {box_delete_widget, 125, 0x03}, {box_delete_word, 1, 0xa9},     {box_delete_word, 2, 0x7a},
    {box_delete_word, 3, 0x00},     {box_delete_widget, 125, 0x03}, {box_delete_widget, 129, 0x02},
    {box_delete_word, 2, 0x7a},     {box_delete_word, 3, 0x00},     {box_delete_widget, 125, 0x03},
    {box_delete_widget, 129, 0x03}, {box_delete_word, 3, 0x00},     {box_delete_widget, 125, 0x03},
    {box_delete_word, 0, 0xc3},     {box_delete_word, 1, 0xa9},     {box_delete_word, 2, 0x7a},
    {box_delete_word, 3, 0x00},     {box_delete_widget, 125, 0x03}, {box_delete_word, 3, 0x00},
    {box_delete_widget, 125, 0x03}, {box_delete_widget, 129, 0x00}, {box_delete_word, 0, 0xc3},
    {box_delete_word, 1, 0xa9},     {box_delete_word, 2, 0x7a},     {box_delete_word, 3, 0x00},
    {box_delete_widget, 125, 0x7f}, {box_delete_widget, 129, 0x7f}, {box_delete_word, 127, 0x00},
    {box_delete_widget, 125, 0x7f}, {box_delete_word, 0, 0xc3},     {box_delete_word, 1, 0xa9},
    {box_delete_word, 2, 0x7a},     {box_delete_word, 3, 0x77},     {box_delete_word, 127, 0x00},
};

enum BoxDeleteCalled : uint8_t { box_delete_calls_beep };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoxDeleteCall {
    BoxDeleteCalled called{};
    uint8_t argument_count{};
    BoxDeleteRef arguments[1]{};
    BoxDeleteRef result{};
};

inline constexpr BoxDeleteCall box_delete_calls[] = {
    {box_delete_calls_beep, 0, {}, {-1, 0}},
    {box_delete_calls_beep, 0, {}, {-1, 0}},
    {box_delete_calls_beep, 0, {}, {-1, 0}},
    {box_delete_calls_beep, 0, {}, {-1, 0}},
};

// End of reference cases nxgzmyxhnj.
// Reference cases, generated: set zwpggvtxqt, 11 cases. Do not edit by hand.
enum BoxInsertBuffer : int8_t { box_insert_widget, box_insert_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxInsertRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxInsertCase {
    BoxInsertRef self{};
    int32_t key{};
    int32_t widget_width{};
    int32_t widget_font{};
    BoxInsertRef widget_data{};
    int32_t widget_length{};
    int32_t widget_caret{};
    int32_t widget_inset{};
    /// Index into box_insert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into box_insert_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoxInsertCase box_insert_cases[] = {
    {{box_insert_widget, 0}, 233, 62, 27, {box_insert_word, 0}, 4, 2, 4, 0, 6, 0, 2},
    {{box_insert_widget, 0}, 1, 63, 27, {box_insert_word, 0}, 4, 0, 4, 6, 8, 2, 2},
    {{box_insert_widget, 0}, 256, 62, 27, {box_insert_word, 0}, 4, 4, 4, 14, 3, 4, 2},
    {{box_insert_widget, 0}, 90, 62, 27, {box_insert_word, 0}, 0, 0, 4, 17, 4, 6, 2},
    {{box_insert_widget, 0}, 65, 61, 27, {box_insert_word, 0}, 4, 2, 4, 21, 0, 8, 3},
    {{box_insert_widget, 0}, 72, 62, 27, {box_insert_word, 0}, 127, 1, 4, 21, 8, 11, 2},
    {{box_insert_widget, 0}, 66, 62, 27, {box_insert_word, 0}, 127, 127, 4, 29, 4, 13, 2},
    {{box_insert_widget, 0}, 67, 62, 27, {box_insert_word, 0}, 128, 128, 4, 33, 0, 15, 3},
    {{box_insert_widget, 0}, 65, 62, 27, {box_insert_word, 0}, 4, 2, 4, 33, 6, 18, 2},
    {{box_insert_widget, 0}, 36, 52, 27, {box_insert_word, 0}, 4, 1, 2147483647, 39, 7, 20, 2},
    {{box_insert_widget, 0}, 91, 62, 27, {box_insert_word, 0}, 4, 2, 4, 46, 6, 22, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoxInsertChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoxInsertChange box_insert_changes[] = {
    {box_insert_widget, 125, 0x05}, {box_insert_widget, 129, 0x03}, {box_insert_word, 2, 0xe9},
    {box_insert_word, 3, 0xa9},     {box_insert_word, 4, 0x7a},     {box_insert_word, 5, 0x00},
    {box_insert_widget, 125, 0x05}, {box_insert_widget, 129, 0x01}, {box_insert_word, 0, 0x01},
    {box_insert_word, 1, 0x61},     {box_insert_word, 2, 0xc3},     {box_insert_word, 3, 0xa9},
    {box_insert_word, 4, 0x7a},     {box_insert_word, 5, 0x00},     {box_insert_widget, 125, 0x05},
    {box_insert_widget, 129, 0x05}, {box_insert_word, 5, 0x00},     {box_insert_widget, 125, 0x01},
    {box_insert_widget, 129, 0x01}, {box_insert_word, 0, 0x5a},     {box_insert_word, 1, 0x00},
    {box_insert_widget, 125, 0x80}, {box_insert_widget, 129, 0x02}, {box_insert_word, 1, 0x48},
    {box_insert_word, 2, 0xc3},     {box_insert_word, 3, 0xa9},     {box_insert_word, 4, 0x7a},
    {box_insert_word, 127, 0x77},   {box_insert_word, 128, 0x00},   {box_insert_widget, 125, 0x80},
    {box_insert_widget, 129, 0x80}, {box_insert_word, 127, 0x42},   {box_insert_word, 128, 0x00},
    {box_insert_widget, 125, 0x05}, {box_insert_widget, 129, 0x03}, {box_insert_word, 2, 0x41},
    {box_insert_word, 3, 0xa9},     {box_insert_word, 4, 0x7a},     {box_insert_word, 5, 0x00},
    {box_insert_widget, 125, 0x05}, {box_insert_widget, 129, 0x02}, {box_insert_word, 1, 0x24},
    {box_insert_word, 2, 0xc3},     {box_insert_word, 3, 0xa9},     {box_insert_word, 4, 0x7a},
    {box_insert_word, 5, 0x00},     {box_insert_widget, 125, 0x05}, {box_insert_widget, 129, 0x03},
    {box_insert_word, 2, 0x5b},     {box_insert_word, 3, 0xa9},     {box_insert_word, 4, 0x7a},
    {box_insert_word, 5, 0x00},
};

enum BoxInsertCalled : uint8_t {
    box_insert_calls_measure,
    box_insert_calls_glyph,
    box_insert_calls_beep
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoxInsertCall {
    BoxInsertCalled called{};
    uint8_t argument_count{};
    BoxInsertRef arguments[4]{};
    BoxInsertRef result{};
};

inline constexpr BoxInsertCall box_insert_calls[] = {
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 233}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 1}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 256}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 90}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 65}}, {-1, 12}},
    {box_insert_calls_beep, 0, {}, {-1, 0}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 72}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 66}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 67}}, {-1, 12}},
    {box_insert_calls_beep, 0, {}, {-1, 0}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 65}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 36}}, {-1, 12}},
    {box_insert_calls_measure, 4, {{-1, 27}, {-2, 0}, {-2, 0}, {box_insert_word, 0}}, {-1, 0}},
    {box_insert_calls_glyph, 2, {{-1, 27}, {-1, 91}}, {-1, 12}},
};

// End of reference cases zwpggvtxqt.
// Reference cases, generated: set mxzzswxjjq, 4 cases. Do not edit by hand.
enum CaretColorBuffer : int8_t { caret_color_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaretColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CaretColorCase {
    CaretColorRef self{};
    int32_t red{};
    int32_t green{};
    int32_t blue{};
    int32_t alpha{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    /// Index into caret_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into caret_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CaretColorCase caret_color_cases[] = {
    {{caret_color_widget, 0}, 8, 57, 153, 244, 7, 9, 0, 2, 0, 2},
    {{caret_color_widget, 0}, 8, 57, 153, 244, 0, 0, 2, 2, 2, 2},
    {{caret_color_widget, 0}, 8, 57, 153, 244, -1, -1, 4, 4, 4, 1},
    {{caret_color_widget, 0}, 8, 57, 153, 244, -2, -3, 8, 4, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CaretColorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CaretColorChange caret_color_changes[] = {
    {caret_color_widget, 153, 0xd2},
    {caret_color_widget, 154, 0x04},
    {caret_color_widget, 153, 0xd2},
    {caret_color_widget, 154, 0x04},
    {caret_color_widget, 153, 0xd2},
    {caret_color_widget, 154, 0x04},
    {caret_color_widget, 155, 0x00},
    {caret_color_widget, 156, 0x00},
    {caret_color_widget, 153, 0xd2},
    {caret_color_widget, 154, 0x04},
    {caret_color_widget, 155, 0x00},
    {caret_color_widget, 156, 0x00},
};

enum CaretColorCalled : uint8_t { caret_color_calls_release, caret_color_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CaretColorCall {
    CaretColorCalled called{};
    uint8_t argument_count{};
    CaretColorRef arguments[4]{};
    CaretColorRef result{};
};

inline constexpr CaretColorCall caret_color_calls[] = {
    {caret_color_calls_release, 1, {{-1, 7}}, {-1, 0}},
    {caret_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {caret_color_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {caret_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {caret_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {caret_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
};

// End of reference cases mxzzswxjjq.
// Reference cases, generated: set msgjhqxxrg, 1 case. Do not edit by hand.
enum EditCreateBuffer : int8_t { edit_create_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditCreateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditCreateCase {
    EditCreateRef self{};
    int32_t widget_brush{};
    EditCreateRef result{};
    /// Index into edit_create_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_create_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditCreateCase edit_create_cases[] = {
    {{edit_create_widget, 0}, -1, {edit_create_widget, 0}, 0, 82, 0, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditCreateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditCreateChange edit_create_changes[] = {
    {edit_create_widget, 0, 0x10},   {edit_create_widget, 1, 0x40},
    {edit_create_widget, 2, 0xcd},   {edit_create_widget, 3, 0x00},
    {edit_create_widget, 24, 0x29},  {edit_create_widget, 25, 0x00},
    {edit_create_widget, 26, 0x00},  {edit_create_widget, 27, 0x00},
    {edit_create_widget, 121, 0x38}, {edit_create_widget, 125, 0x00},
    {edit_create_widget, 126, 0x00}, {edit_create_widget, 127, 0x00},
    {edit_create_widget, 128, 0x00}, {edit_create_widget, 129, 0x00},
    {edit_create_widget, 130, 0x00}, {edit_create_widget, 131, 0x00},
    {edit_create_widget, 132, 0x00}, {edit_create_widget, 133, 0x00},
    {edit_create_widget, 134, 0x00}, {edit_create_widget, 135, 0x00},
    {edit_create_widget, 136, 0x00}, {edit_create_widget, 137, 0x00},
    {edit_create_widget, 138, 0x00}, {edit_create_widget, 139, 0x00},
    {edit_create_widget, 140, 0x00}, {edit_create_widget, 141, 0x00},
    {edit_create_widget, 142, 0x00}, {edit_create_widget, 143, 0x00},
    {edit_create_widget, 144, 0x00}, {edit_create_widget, 145, 0x00},
    {edit_create_widget, 146, 0x00}, {edit_create_widget, 147, 0x00},
    {edit_create_widget, 148, 0x00}, {edit_create_widget, 149, 0x00},
    {edit_create_widget, 150, 0x00}, {edit_create_widget, 151, 0x00},
    {edit_create_widget, 152, 0x00}, {edit_create_widget, 153, 0x2b},
    {edit_create_widget, 154, 0x00}, {edit_create_widget, 155, 0x00},
    {edit_create_widget, 156, 0x00}, {edit_create_widget, 157, 0xff},
    {edit_create_widget, 158, 0xff}, {edit_create_widget, 159, 0xff},
    {edit_create_widget, 160, 0xff}, {edit_create_widget, 161, 0x2a},
    {edit_create_widget, 162, 0x00}, {edit_create_widget, 163, 0x00},
    {edit_create_widget, 164, 0x00}, {edit_create_widget, 165, 0xff},
    {edit_create_widget, 166, 0xff}, {edit_create_widget, 167, 0xff},
    {edit_create_widget, 168, 0xff}, {edit_create_widget, 169, 0x00},
    {edit_create_widget, 170, 0x00}, {edit_create_widget, 171, 0x00},
    {edit_create_widget, 172, 0x00}, {edit_create_widget, 173, 0x06},
    {edit_create_widget, 174, 0x00}, {edit_create_widget, 175, 0x00},
    {edit_create_widget, 176, 0x00}, {edit_create_widget, 177, 0x00},
    {edit_create_widget, 178, 0x00}, {edit_create_widget, 179, 0x00},
    {edit_create_widget, 180, 0x00}, {edit_create_widget, 181, 0x10},
    {edit_create_widget, 182, 0x00}, {edit_create_widget, 183, 0x00},
    {edit_create_widget, 184, 0x00}, {edit_create_widget, 185, 0x01},
    {edit_create_widget, 186, 0x01}, {edit_create_widget, 187, 0x00},
    {edit_create_widget, 188, 0x00}, {edit_create_widget, 189, 0x00},
    {edit_create_widget, 190, 0x00}, {edit_create_widget, 191, 0x00},
    {edit_create_widget, 192, 0x00}, {edit_create_widget, 193, 0x00},
    {edit_create_widget, 194, 0x00}, {edit_create_widget, 195, 0x00},
    {edit_create_widget, 196, 0x00}, {edit_create_widget, 197, 0x00},
};

enum EditCreateCalled : uint8_t {
    edit_create_calls_base,
    edit_create_calls_count,
    edit_create_calls_state,
    edit_create_calls_color
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditCreateCall {
    EditCreateCalled called{};
    uint8_t argument_count{};
    EditCreateRef arguments[4]{};
    EditCreateRef result{};
};

inline constexpr EditCreateCall edit_create_calls[] = {
    {edit_create_calls_base, 1, {{edit_create_widget, 0}}, {edit_create_widget, 0}},
    {edit_create_calls_count, 2, {{edit_create_widget, 0}, {-1, 2}}, {-1, 0}},
    {edit_create_calls_state, 2, {{edit_create_widget, 0}, {-1, 1}}, {-1, 0}},
    {edit_create_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 41}},
    {edit_create_calls_color, 4, {{-1, 0}, {-1, 0}, {-1, 255}, {-1, 255}}, {-1, 42}},
    {edit_create_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 43}},
};

// End of reference cases msgjhqxxrg.
// Reference cases, generated: set vzwvpjppzg, 7 cases. Do not edit by hand.
enum EditDestroyBuffer : int8_t { edit_destroy_widget, edit_destroy_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditDestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditDestroyCase {
    EditDestroyRef self{};
    int32_t widget_brush{};
    int32_t widget_font{};
    int32_t widget_help{};
    uint8_t widget_lead{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    EditDestroyRef widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t word_share{};
    /// Index into edit_destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditDestroyCase edit_destroy_cases[] = {
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     8,
     9,
     {edit_destroy_word, 1},
     3,
     5,
     0u,
     0,
     12,
     0,
     8},
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     8,
     9,
     {edit_destroy_word, 1},
     3,
     5,
     1u,
     12,
     13,
     8,
     7},
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     8,
     9,
     {edit_destroy_word, 1},
     3,
     5,
     2u,
     25,
     13,
     15,
     7},
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     8,
     9,
     {edit_destroy_word, 1},
     3,
     5,
     254u,
     38,
     13,
     22,
     7},
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     8,
     9,
     {edit_destroy_word, 1},
     3,
     5,
     255u,
     51,
     12,
     29,
     8},
    {{edit_destroy_widget, 0}, 50, -1, -1, 56u, 8, 9, {-1, 0}, 3, 5, 2u, 63, 9, 37, 7},
    {{edit_destroy_widget, 0},
     50,
     -1,
     -1,
     56u,
     -1,
     -1,
     {edit_destroy_word, 1},
     3,
     5,
     255u,
     72,
     12,
     44,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditDestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditDestroyChange edit_destroy_changes[] = {
    {edit_destroy_widget, 0, 0x10},   {edit_destroy_widget, 1, 0x3d},
    {edit_destroy_widget, 2, 0x98},   {edit_destroy_widget, 24, 0xff},
    {edit_destroy_widget, 25, 0xff},  {edit_destroy_widget, 26, 0xff},
    {edit_destroy_widget, 27, 0xff},  {edit_destroy_widget, 125, 0x00},
    {edit_destroy_widget, 126, 0x00}, {edit_destroy_widget, 128, 0x00},
    {edit_destroy_widget, 129, 0x00}, {edit_destroy_widget, 133, 0x00},
    {edit_destroy_widget, 0, 0x10},   {edit_destroy_widget, 1, 0x3d},
    {edit_destroy_widget, 2, 0x98},   {edit_destroy_widget, 24, 0xff},
    {edit_destroy_widget, 25, 0xff},  {edit_destroy_widget, 26, 0xff},
    {edit_destroy_widget, 27, 0xff},  {edit_destroy_widget, 125, 0x00},
    {edit_destroy_widget, 126, 0x00}, {edit_destroy_widget, 128, 0x00},
    {edit_destroy_widget, 129, 0x00}, {edit_destroy_widget, 133, 0x00},
    {edit_destroy_word, 0, 0x00},     {edit_destroy_widget, 0, 0x10},
    {edit_destroy_widget, 1, 0x3d},   {edit_destroy_widget, 2, 0x98},
    {edit_destroy_widget, 24, 0xff},  {edit_destroy_widget, 25, 0xff},
    {edit_destroy_widget, 26, 0xff},  {edit_destroy_widget, 27, 0xff},
    {edit_destroy_widget, 125, 0x00}, {edit_destroy_widget, 126, 0x00},
    {edit_destroy_widget, 128, 0x00}, {edit_destroy_widget, 129, 0x00},
    {edit_destroy_widget, 133, 0x00}, {edit_destroy_word, 0, 0x01},
    {edit_destroy_widget, 0, 0x10},   {edit_destroy_widget, 1, 0x3d},
    {edit_destroy_widget, 2, 0x98},   {edit_destroy_widget, 24, 0xff},
    {edit_destroy_widget, 25, 0xff},  {edit_destroy_widget, 26, 0xff},
    {edit_destroy_widget, 27, 0xff},  {edit_destroy_widget, 125, 0x00},
    {edit_destroy_widget, 126, 0x00}, {edit_destroy_widget, 128, 0x00},
    {edit_destroy_widget, 129, 0x00}, {edit_destroy_widget, 133, 0x00},
    {edit_destroy_word, 0, 0xfd},     {edit_destroy_widget, 0, 0x10},
    {edit_destroy_widget, 1, 0x3d},   {edit_destroy_widget, 2, 0x98},
    {edit_destroy_widget, 24, 0xff},  {edit_destroy_widget, 25, 0xff},
    {edit_destroy_widget, 26, 0xff},  {edit_destroy_widget, 27, 0xff},
    {edit_destroy_widget, 125, 0x00}, {edit_destroy_widget, 126, 0x00},
    {edit_destroy_widget, 128, 0x00}, {edit_destroy_widget, 129, 0x00},
    {edit_destroy_widget, 133, 0x00}, {edit_destroy_widget, 0, 0x10},
    {edit_destroy_widget, 1, 0x3d},   {edit_destroy_widget, 2, 0x98},
    {edit_destroy_widget, 24, 0xff},  {edit_destroy_widget, 25, 0xff},
    {edit_destroy_widget, 26, 0xff},  {edit_destroy_widget, 27, 0xff},
    {edit_destroy_widget, 129, 0x00}, {edit_destroy_widget, 133, 0x00},
    {edit_destroy_widget, 0, 0x10},   {edit_destroy_widget, 1, 0x3d},
    {edit_destroy_widget, 2, 0x98},   {edit_destroy_widget, 24, 0xff},
    {edit_destroy_widget, 25, 0xff},  {edit_destroy_widget, 26, 0xff},
    {edit_destroy_widget, 27, 0xff},  {edit_destroy_widget, 125, 0x00},
    {edit_destroy_widget, 126, 0x00}, {edit_destroy_widget, 128, 0x00},
    {edit_destroy_widget, 129, 0x00}, {edit_destroy_widget, 133, 0x00},
};

enum EditDestroyCalled : uint8_t { edit_destroy_calls_release, edit_destroy_calls_free };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditDestroyCall {
    EditDestroyCalled called{};
    uint8_t argument_count{};
    EditDestroyRef arguments[1]{};
    EditDestroyRef result{};
};

inline constexpr EditDestroyCall edit_destroy_calls[] = {
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{edit_destroy_word, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{edit_destroy_word, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 8}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 4294967295}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 4294967295}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{edit_destroy_word, 0}}, {-1, 0}},
    {edit_destroy_calls_release, 1, {{-1, 50}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {edit_destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
};

// End of reference cases vzwvpjppzg.
// Reference cases, generated: set nrpqzxgntr, 6 cases. Do not edit by hand.
enum EditIndexBuffer : int8_t { edit_index_widget, edit_index_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditIndexRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditIndexCase {
    const char* name{};
    EditIndexRef self{};
    EditIndexRef text{};
    int32_t widget_count{};
    int32_t result{};
};

inline constexpr EditIndexCase edit_index_cases[] = {
    {"Disabled", {edit_index_widget, 0}, {edit_index_word, 0}, 2, 0},
    {"Enabled", {edit_index_widget, 0}, {edit_index_word, 0}, 2, 1},
    {"enabled", {edit_index_widget, 0}, {edit_index_word, 0}, 2, -1},
    {"null", {edit_index_widget, 0}, {-1, 0}, 2, -1},
    {"Enabled", {edit_index_widget, 0}, {edit_index_word, 0}, 1, -1},
    {"Disabled", {edit_index_widget, 0}, {edit_index_word, 0}, 0, -1},
};

// End of reference cases nrpqzxgntr.
// Reference cases, generated: set qxmthmygzw, 1 case. Do not edit by hand.
enum EditInitialBuffer : int8_t { edit_initial_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditInitialRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditInitialCase {
    EditInitialRef self{};
    int32_t widget_brush{};
    EditInitialRef result{};
    /// Index into edit_initial_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into edit_initial_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EditInitialCase edit_initial_cases[] = {
    {{edit_initial_widget, 0}, -1, {edit_initial_widget, 0}, 0, 82, 0, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EditInitialChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EditInitialChange edit_initial_changes[] = {
    {edit_initial_widget, 0, 0x10},   {edit_initial_widget, 1, 0x40},
    {edit_initial_widget, 2, 0xcd},   {edit_initial_widget, 3, 0x00},
    {edit_initial_widget, 24, 0x29},  {edit_initial_widget, 25, 0x00},
    {edit_initial_widget, 26, 0x00},  {edit_initial_widget, 27, 0x00},
    {edit_initial_widget, 121, 0x38}, {edit_initial_widget, 125, 0x00},
    {edit_initial_widget, 126, 0x00}, {edit_initial_widget, 127, 0x00},
    {edit_initial_widget, 128, 0x00}, {edit_initial_widget, 129, 0x00},
    {edit_initial_widget, 130, 0x00}, {edit_initial_widget, 131, 0x00},
    {edit_initial_widget, 132, 0x00}, {edit_initial_widget, 133, 0x00},
    {edit_initial_widget, 134, 0x00}, {edit_initial_widget, 135, 0x00},
    {edit_initial_widget, 136, 0x00}, {edit_initial_widget, 137, 0x00},
    {edit_initial_widget, 138, 0x00}, {edit_initial_widget, 139, 0x00},
    {edit_initial_widget, 140, 0x00}, {edit_initial_widget, 141, 0x00},
    {edit_initial_widget, 142, 0x00}, {edit_initial_widget, 143, 0x00},
    {edit_initial_widget, 144, 0x00}, {edit_initial_widget, 145, 0x00},
    {edit_initial_widget, 146, 0x00}, {edit_initial_widget, 147, 0x00},
    {edit_initial_widget, 148, 0x00}, {edit_initial_widget, 149, 0x00},
    {edit_initial_widget, 150, 0x00}, {edit_initial_widget, 151, 0x00},
    {edit_initial_widget, 152, 0x00}, {edit_initial_widget, 153, 0xff},
    {edit_initial_widget, 154, 0xff}, {edit_initial_widget, 155, 0xff},
    {edit_initial_widget, 156, 0xff}, {edit_initial_widget, 157, 0xff},
    {edit_initial_widget, 158, 0xff}, {edit_initial_widget, 159, 0xff},
    {edit_initial_widget, 160, 0xff}, {edit_initial_widget, 161, 0xff},
    {edit_initial_widget, 162, 0xff}, {edit_initial_widget, 163, 0xff},
    {edit_initial_widget, 164, 0xff}, {edit_initial_widget, 165, 0xff},
    {edit_initial_widget, 166, 0xff}, {edit_initial_widget, 167, 0xff},
    {edit_initial_widget, 168, 0xff}, {edit_initial_widget, 169, 0x00},
    {edit_initial_widget, 170, 0x00}, {edit_initial_widget, 171, 0x00},
    {edit_initial_widget, 172, 0x00}, {edit_initial_widget, 173, 0x06},
    {edit_initial_widget, 174, 0x00}, {edit_initial_widget, 175, 0x00},
    {edit_initial_widget, 176, 0x00}, {edit_initial_widget, 177, 0x00},
    {edit_initial_widget, 178, 0x00}, {edit_initial_widget, 179, 0x00},
    {edit_initial_widget, 180, 0x00}, {edit_initial_widget, 181, 0x10},
    {edit_initial_widget, 182, 0x00}, {edit_initial_widget, 183, 0x00},
    {edit_initial_widget, 184, 0x00}, {edit_initial_widget, 185, 0x01},
    {edit_initial_widget, 186, 0x01}, {edit_initial_widget, 187, 0x00},
    {edit_initial_widget, 188, 0x00}, {edit_initial_widget, 189, 0x00},
    {edit_initial_widget, 190, 0x00}, {edit_initial_widget, 191, 0x00},
    {edit_initial_widget, 192, 0x00}, {edit_initial_widget, 193, 0x00},
    {edit_initial_widget, 194, 0x00}, {edit_initial_widget, 195, 0x00},
    {edit_initial_widget, 196, 0x00}, {edit_initial_widget, 197, 0x00},
};

enum EditInitialCalled : uint8_t {
    edit_initial_calls_base,
    edit_initial_calls_count,
    edit_initial_calls_state,
    edit_initial_calls_color,
    edit_initial_calls_selection,
    edit_initial_calls_caret
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EditInitialCall {
    EditInitialCalled called{};
    uint8_t argument_count{};
    EditInitialRef arguments[5]{};
    EditInitialRef result{};
};

inline constexpr EditInitialCall edit_initial_calls[] = {
    {edit_initial_calls_base, 1, {{edit_initial_widget, 0}}, {edit_initial_widget, 0}},
    {edit_initial_calls_count, 2, {{edit_initial_widget, 0}, {-1, 2}}, {-1, 0}},
    {edit_initial_calls_state, 2, {{edit_initial_widget, 0}, {-1, 1}}, {-1, 0}},
    {edit_initial_calls_color, 4, {{-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}}, {-1, 41}},
    {edit_initial_calls_selection,
     5,
     {{edit_initial_widget, 0}, {-1, 0}, {-1, 0}, {-1, 255}, {-1, 255}},
     {-1, 0}},
    {edit_initial_calls_caret,
     5,
     {{edit_initial_widget, 0}, {-1, 255}, {-1, 255}, {-1, 255}, {-1, 255}},
     {-1, 0}},
};

// End of reference cases qxmthmygzw.
// Reference cases, generated: set nhpwygrxsy, 6 cases. Do not edit by hand.
enum EditNameBuffer : int8_t { edit_name_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EditNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EditNameCase {
    EditNameRef self{};
    int32_t index{};
    int32_t widget_count{};
    EditNameRef result{};
};

inline constexpr EditNameCase edit_name_cases[] = {
    {{edit_name_widget, 0}, -1, 2, {-1, 0}},
    {{edit_name_widget, 0}, 0, 2, {-3, 0}},
    {{edit_name_widget, 0}, 1, 2, {-3, 0}},
    {{edit_name_widget, 0}, 2, 2, {-1, 0}},
    {{edit_name_widget, 0}, 1, 1, {-1, 0}},
    {{edit_name_widget, 0}, 0, 0, {-1, 0}},
};

// End of reference cases nhpwygrxsy.
// Reference cases, generated: set hmnnszsgrg, 6 cases. Do not edit by hand.
enum EraseSpanBuffer : int8_t { erase_span_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EraseSpanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EraseSpanCase {
    EraseSpanRef self{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into erase_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into erase_span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EraseSpanCase erase_span_cases[] = {
    {{erase_span_widget, 0}, 8, 1, 4, 7, 1u, 0, 3, 0, 3},
    {{erase_span_widget, 0}, 8, 2, 3, 7, 1u, 3, 3, 3, 1},
    {{erase_span_widget, 0}, 8, 3, 3, 7, 1u, 6, 3, 4, 0},
    {{erase_span_widget, 0}, 8, 5, 2, 7, 1u, 9, 3, 4, 0},
    {{erase_span_widget, 0}, 8, 0, 0, 7, 1u, 12, 1, 4, 0},
    {{erase_span_widget, 0}, 8, (-2147483647 - 1), 2147483647, 7, 1u, 13, 7, 4, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EraseSpanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EraseSpanChange erase_span_changes[] = {
    {erase_span_widget, 141, 0x00}, {erase_span_widget, 145, 0x00}, {erase_span_widget, 149, 0x01},
    {erase_span_widget, 141, 0x00}, {erase_span_widget, 145, 0x00}, {erase_span_widget, 149, 0x02},
    {erase_span_widget, 141, 0x00}, {erase_span_widget, 145, 0x00}, {erase_span_widget, 149, 0x03},
    {erase_span_widget, 141, 0x00}, {erase_span_widget, 145, 0x00}, {erase_span_widget, 149, 0x05},
    {erase_span_widget, 149, 0x00}, {erase_span_widget, 144, 0x00}, {erase_span_widget, 145, 0x00},
    {erase_span_widget, 146, 0x00}, {erase_span_widget, 147, 0x00}, {erase_span_widget, 148, 0x00},
    {erase_span_widget, 149, 0x00}, {erase_span_widget, 152, 0x80},
};

enum EraseSpanCalled : uint8_t { erase_span_calls_erase };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EraseSpanCall {
    EraseSpanCalled called{};
    uint8_t argument_count{};
    EraseSpanRef arguments[2]{};
    EraseSpanRef result{};
};

inline constexpr EraseSpanCall erase_span_calls[] = {
    {erase_span_calls_erase, 2, {{erase_span_widget, 0}, {-1, 1}}, {-1, 0}},
    {erase_span_calls_erase, 2, {{erase_span_widget, 0}, {-1, 1}}, {-1, 0}},
    {erase_span_calls_erase, 2, {{erase_span_widget, 0}, {-1, 1}}, {-1, 0}},
    {erase_span_calls_erase, 2, {{erase_span_widget, 0}, {-1, 1}}, {-1, 0}},
};

// End of reference cases hmnnszsgrg.
// Reference cases, generated: set pshsngkgyn, 12 cases. Do not edit by hand.
enum MoveEndBuffer : int8_t { move_end_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveEndRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveEndCase {
    MoveEndRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_end_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_end_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveEndCase move_end_cases[] = {
    {{move_end_widget, 0}, 0, 8, 1, 5, 8, 1u, 0, 2, 0, 0},
    {{move_end_widget, 0}, 1, 8, 1, 5, 8, 1u, 2, 0, 0, 0},
    {{move_end_widget, 0}, 0, 8, 2, 6, 3, 1u, 2, 3, 0, 1},
    {{move_end_widget, 0}, 0, 8, 2, 6, 3, 0u, 5, 3, 1, 0},
    {{move_end_widget, 0}, 1, 8, 0, 0, 4, 1u, 8, 3, 1, 1},
    {{move_end_widget, 0}, 1, 8, 4, 7, 4, 1u, 11, 3, 2, 1},
    {{move_end_widget, 0}, 1, 8, 1, 4, 4, 1u, 14, 2, 3, 1},
    {{move_end_widget, 0}, 1, 8, 1, 7, 4, 0u, 16, 2, 4, 0},
    {{move_end_widget, 0}, 1, 8, 1, 1, 1, 1u, 18, 2, 4, 1},
    {{move_end_widget, 0}, 1, 8, 3, 3, 7, 1u, 20, 3, 5, 1},
    {{move_end_widget, 0}, 0, 8, 1, 5, 9, 1u, 23, 3, 6, 1},
    {{move_end_widget, 0}, 0, 8, 1, 3, (-2147483647 - 1), 0u, 26, 4, 7, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveEndChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveEndChange move_end_changes[] = {
    {move_end_widget, 141, 0x00}, {move_end_widget, 145, 0x00}, {move_end_widget, 141, 0x00},
    {move_end_widget, 145, 0x00}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x00},
    {move_end_widget, 145, 0x00}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x04},
    {move_end_widget, 145, 0x08}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x07},
    {move_end_widget, 145, 0x08}, {move_end_widget, 149, 0x08}, {move_end_widget, 145, 0x08},
    {move_end_widget, 149, 0x08}, {move_end_widget, 145, 0x08}, {move_end_widget, 149, 0x08},
    {move_end_widget, 145, 0x08}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x07},
    {move_end_widget, 145, 0x08}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x00},
    {move_end_widget, 145, 0x00}, {move_end_widget, 149, 0x08}, {move_end_widget, 141, 0x00},
    {move_end_widget, 145, 0x00}, {move_end_widget, 149, 0x08}, {move_end_widget, 152, 0x00},
};

enum MoveEndCalled : uint8_t { move_end_calls_adjust };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveEndCall {
    MoveEndCalled called{};
    uint8_t argument_count{};
    MoveEndRef arguments[1]{};
    MoveEndRef result{};
};

inline constexpr MoveEndCall move_end_calls[] = {
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
    {move_end_calls_adjust, 1, {{move_end_widget, 0}}, {-1, 0}},
};

// End of reference cases pshsngkgyn.
// Reference cases, generated: set pjptptmjrr, 12 cases. Do not edit by hand.
enum MoveHomeBuffer : int8_t { move_home_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveHomeRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveHomeCase {
    MoveHomeRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_home_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_home_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveHomeCase move_home_cases[] = {
    {{move_home_widget, 0}, 0, 8, 1, 5, 0, 1u, 0, 2, 0, 0},
    {{move_home_widget, 0}, 1, 8, 1, 5, 0, 1u, 2, 0, 0, 0},
    {{move_home_widget, 0}, 0, 8, 2, 6, 3, 1u, 2, 3, 0, 1},
    {{move_home_widget, 0}, 0, 8, 2, 6, 3, 0u, 5, 3, 1, 0},
    {{move_home_widget, 0}, 1, 8, 0, 0, 4, 1u, 8, 2, 1, 1},
    {{move_home_widget, 0}, 1, 8, 4, 7, 4, 1u, 10, 2, 2, 1},
    {{move_home_widget, 0}, 1, 8, 1, 4, 4, 1u, 12, 3, 3, 1},
    {{move_home_widget, 0}, 1, 8, 1, 7, 4, 0u, 15, 2, 4, 0},
    {{move_home_widget, 0}, 1, 8, 1, 1, 1, 1u, 17, 2, 4, 1},
    {{move_home_widget, 0}, 1, 8, 3, 3, 7, 1u, 19, 3, 5, 1},
    {{move_home_widget, 0}, 0, 8, 1, 5, 9, 1u, 22, 3, 6, 1},
    {{move_home_widget, 0}, 0, 8, 1, 3, (-2147483647 - 1), 0u, 25, 3, 7, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveHomeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveHomeChange move_home_changes[] = {
    {move_home_widget, 141, 0x00}, {move_home_widget, 145, 0x00}, {move_home_widget, 141, 0x00},
    {move_home_widget, 145, 0x00}, {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00},
    {move_home_widget, 145, 0x00}, {move_home_widget, 149, 0x00}, {move_home_widget, 145, 0x04},
    {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00}, {move_home_widget, 149, 0x00},
    {move_home_widget, 141, 0x00}, {move_home_widget, 145, 0x01}, {move_home_widget, 149, 0x00},
    {move_home_widget, 141, 0x00}, {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00},
    {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00}, {move_home_widget, 145, 0x07},
    {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00}, {move_home_widget, 145, 0x00},
    {move_home_widget, 149, 0x00}, {move_home_widget, 141, 0x00}, {move_home_widget, 145, 0x00},
    {move_home_widget, 152, 0x00},
};

enum MoveHomeCalled : uint8_t { move_home_calls_adjust };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveHomeCall {
    MoveHomeCalled called{};
    uint8_t argument_count{};
    MoveHomeRef arguments[1]{};
    MoveHomeRef result{};
};

inline constexpr MoveHomeCall move_home_calls[] = {
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
    {move_home_calls_adjust, 1, {{move_home_widget, 0}}, {-1, 0}},
};

// End of reference cases pjptptmjrr.
// Reference cases, generated: set hgkkjtgjxx, 12 cases. Do not edit by hand.
enum MoveLeftBuffer : int8_t { move_left_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveLeftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveLeftCase {
    MoveLeftRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveLeftCase move_left_cases[] = {
    {{move_left_widget, 0}, 0, 8, 1, 5, 0, 1u, 0, 2, 0, 0},
    {{move_left_widget, 0}, 1, 8, 1, 5, 0, 1u, 2, 0, 0, 0},
    {{move_left_widget, 0}, 0, 8, 2, 6, 3, 1u, 2, 3, 0, 1},
    {{move_left_widget, 0}, 0, 8, 2, 6, 3, 0u, 5, 3, 1, 0},
    {{move_left_widget, 0}, 1, 8, 0, 0, 4, 1u, 8, 3, 1, 1},
    {{move_left_widget, 0}, 1, 8, 4, 7, 4, 1u, 11, 2, 2, 1},
    {{move_left_widget, 0}, 1, 8, 1, 4, 4, 1u, 13, 2, 3, 1},
    {{move_left_widget, 0}, 1, 8, 1, 7, 4, 0u, 15, 2, 4, 0},
    {{move_left_widget, 0}, 1, 8, 1, 1, 1, 1u, 17, 2, 4, 1},
    {{move_left_widget, 0}, 1, 8, 3, 3, 7, 1u, 19, 3, 5, 1},
    {{move_left_widget, 0}, 0, 8, 1, 5, 9, 1u, 22, 3, 6, 1},
    {{move_left_widget, 0}, 0, 8, 1, 3, (-2147483647 - 1), 0u, 25, 6, 7, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveLeftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveLeftChange move_left_changes[] = {
    {move_left_widget, 141, 0x00}, {move_left_widget, 145, 0x00}, {move_left_widget, 141, 0x00},
    {move_left_widget, 145, 0x00}, {move_left_widget, 149, 0x02}, {move_left_widget, 141, 0x00},
    {move_left_widget, 145, 0x00}, {move_left_widget, 149, 0x02}, {move_left_widget, 141, 0x03},
    {move_left_widget, 145, 0x04}, {move_left_widget, 149, 0x03}, {move_left_widget, 141, 0x03},
    {move_left_widget, 149, 0x03}, {move_left_widget, 145, 0x03}, {move_left_widget, 149, 0x03},
    {move_left_widget, 145, 0x03}, {move_left_widget, 149, 0x03}, {move_left_widget, 141, 0x00},
    {move_left_widget, 149, 0x00}, {move_left_widget, 141, 0x06}, {move_left_widget, 145, 0x07},
    {move_left_widget, 149, 0x06}, {move_left_widget, 141, 0x00}, {move_left_widget, 145, 0x00},
    {move_left_widget, 149, 0x08}, {move_left_widget, 141, 0x00}, {move_left_widget, 145, 0x00},
    {move_left_widget, 149, 0xff}, {move_left_widget, 150, 0xff}, {move_left_widget, 151, 0xff},
    {move_left_widget, 152, 0x7f},
};

enum MoveLeftCalled : uint8_t { move_left_calls_adjust };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveLeftCall {
    MoveLeftCalled called{};
    uint8_t argument_count{};
    MoveLeftRef arguments[1]{};
    MoveLeftRef result{};
};

inline constexpr MoveLeftCall move_left_calls[] = {
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
    {move_left_calls_adjust, 1, {{move_left_widget, 0}}, {-1, 0}},
};

// End of reference cases hgkkjtgjxx.
// Reference cases, generated: set zswmsyyxtz, 12 cases. Do not edit by hand.
enum MoveRightBuffer : int8_t { move_right_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MoveRightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MoveRightCase {
    MoveRightRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into move_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MoveRightCase move_right_cases[] = {
    {{move_right_widget, 0}, 0, 8, 1, 5, 8, 1u, 0, 2, 0, 0},
    {{move_right_widget, 0}, 1, 8, 1, 5, 8, 1u, 2, 0, 0, 0},
    {{move_right_widget, 0}, 0, 8, 2, 6, 3, 1u, 2, 3, 0, 1},
    {{move_right_widget, 0}, 0, 8, 2, 6, 3, 0u, 5, 3, 1, 0},
    {{move_right_widget, 0}, 1, 8, 0, 0, 4, 1u, 8, 3, 1, 1},
    {{move_right_widget, 0}, 1, 8, 4, 7, 4, 1u, 11, 2, 2, 1},
    {{move_right_widget, 0}, 1, 8, 1, 4, 4, 1u, 13, 2, 3, 1},
    {{move_right_widget, 0}, 1, 8, 1, 7, 4, 0u, 15, 2, 4, 0},
    {{move_right_widget, 0}, 1, 8, 1, 1, 1, 1u, 17, 2, 4, 1},
    {{move_right_widget, 0}, 1, 8, 3, 3, 7, 1u, 19, 3, 5, 1},
    {{move_right_widget, 0}, 0, 8, 1, 5, 9, 1u, 22, 2, 6, 0},
    {{move_right_widget, 0}, 0, 8, 1, 3, (-2147483647 - 1), 0u, 24, 3, 6, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MoveRightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MoveRightChange move_right_changes[] = {
    {move_right_widget, 141, 0x00}, {move_right_widget, 145, 0x00}, {move_right_widget, 141, 0x00},
    {move_right_widget, 145, 0x00}, {move_right_widget, 149, 0x04}, {move_right_widget, 141, 0x00},
    {move_right_widget, 145, 0x00}, {move_right_widget, 149, 0x04}, {move_right_widget, 141, 0x04},
    {move_right_widget, 145, 0x05}, {move_right_widget, 149, 0x05}, {move_right_widget, 141, 0x05},
    {move_right_widget, 149, 0x05}, {move_right_widget, 145, 0x05}, {move_right_widget, 149, 0x05},
    {move_right_widget, 141, 0x05}, {move_right_widget, 149, 0x05}, {move_right_widget, 145, 0x02},
    {move_right_widget, 149, 0x02}, {move_right_widget, 141, 0x07}, {move_right_widget, 145, 0x08},
    {move_right_widget, 149, 0x08}, {move_right_widget, 141, 0x00}, {move_right_widget, 145, 0x00},
    {move_right_widget, 141, 0x00}, {move_right_widget, 145, 0x00}, {move_right_widget, 149, 0x01},
};

enum MoveRightCalled : uint8_t { move_right_calls_adjust };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MoveRightCall {
    MoveRightCalled called{};
    uint8_t argument_count{};
    MoveRightRef arguments[1]{};
    MoveRightRef result{};
};

inline constexpr MoveRightCall move_right_calls[] = {
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
    {move_right_calls_adjust, 1, {{move_right_widget, 0}}, {-1, 0}},
};

// End of reference cases zswmsyyxtz.
// Reference cases, generated: set tjknhmwnnh, 9 cases. Do not edit by hand.
enum SelectSpanBuffer : int8_t { select_span_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectSpanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectSpanCase {
    SelectSpanRef self{};
    int32_t start{};
    int32_t finish{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    /// Index into select_span_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SelectSpanCase select_span_cases[] = {
    {{select_span_widget, 0}, 3, 3, 8, 1, 5, 4, 1u, 0, 2},
    {{select_span_widget, 0}, 2, 6, 8, 1, 5, 4, 1u, 2, 2},
    {{select_span_widget, 0}, 6, 2, 8, 1, 5, 4, 1u, 4, 2},
    {{select_span_widget, 0}, -2, 9, 8, 1, 5, 4, 1u, 6, 2},
    {{select_span_widget, 0}, 9, -2, 8, 1, 5, 4, 1u, 8, 2},
    {{select_span_widget, 0}, 0, 8, 8, 1, 5, 4, 1u, 10, 2},
    {{select_span_widget, 0}, 8, 0, 8, 1, 5, 4, 1u, 12, 2},
    {{select_span_widget, 0}, -3, -2, 8, 1, 5, 4, 1u, 14, 5},
    {{select_span_widget, 0}, 10, 9, 8, 1, 5, 4, 1u, 19, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectSpanChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectSpanChange select_span_changes[] = {
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0x00},
    {select_span_widget, 141, 0x02}, {select_span_widget, 145, 0x06},
    {select_span_widget, 141, 0x02}, {select_span_widget, 145, 0x06},
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0x08},
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0x08},
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0x08},
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0x08},
    {select_span_widget, 141, 0x00}, {select_span_widget, 145, 0xfe},
    {select_span_widget, 146, 0xff}, {select_span_widget, 147, 0xff},
    {select_span_widget, 148, 0xff}, {select_span_widget, 141, 0x09},
    {select_span_widget, 145, 0x08},
};

// End of reference cases tjknhmwnnh.
// Reference cases, generated: set pyhqgzzrrj, 4 cases. Do not edit by hand.
enum SelectionColorBuffer : int8_t { selection_color_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectionColorRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectionColorCase {
    SelectionColorRef self{};
    int32_t red{};
    int32_t green{};
    int32_t blue{};
    int32_t alpha{};
    int32_t widget_caret_color{};
    int32_t widget_selection_color{};
    /// Index into selection_color_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into selection_color_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SelectionColorCase selection_color_cases[] = {
    {{selection_color_widget, 0}, 8, 57, 153, 244, 7, 9, 0, 2, 0, 2},
    {{selection_color_widget, 0}, 8, 57, 153, 244, 0, 0, 2, 2, 2, 2},
    {{selection_color_widget, 0}, 8, 57, 153, 244, -1, -1, 4, 4, 4, 1},
    {{selection_color_widget, 0}, 8, 57, 153, 244, -2, -3, 8, 4, 5, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectionColorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectionColorChange selection_color_changes[] = {
    {selection_color_widget, 161, 0xd2},
    {selection_color_widget, 162, 0x04},
    {selection_color_widget, 161, 0xd2},
    {selection_color_widget, 162, 0x04},
    {selection_color_widget, 161, 0xd2},
    {selection_color_widget, 162, 0x04},
    {selection_color_widget, 163, 0x00},
    {selection_color_widget, 164, 0x00},
    {selection_color_widget, 161, 0xd2},
    {selection_color_widget, 162, 0x04},
    {selection_color_widget, 163, 0x00},
    {selection_color_widget, 164, 0x00},
};

enum SelectionColorCalled : uint8_t { selection_color_calls_release, selection_color_calls_create };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SelectionColorCall {
    SelectionColorCalled called{};
    uint8_t argument_count{};
    SelectionColorRef arguments[4]{};
    SelectionColorRef result{};
};

inline constexpr SelectionColorCall selection_color_calls[] = {
    {selection_color_calls_release, 1, {{-1, 9}}, {-1, 0}},
    {selection_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {selection_color_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {selection_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {selection_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
    {selection_color_calls_create, 4, {{-1, 8}, {-1, 57}, {-1, 153}, {-1, 244}}, {-1, 1234}},
};

// End of reference cases pyhqgzzrrj.
// Reference cases, generated: set gzsggyrmhk, 4 cases. Do not edit by hand.
enum SingleClassBuffer : int8_t { single_class_widget, single_class_word };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SingleClassRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SingleClassCase {
    const char* name{};
    SingleClassRef self{};
    SingleClassRef text{};
    int32_t widget_count{};
    uint8_t result{};
};

inline constexpr SingleClassCase single_class_cases[] = {
    {"SingleEdit", {single_class_widget, 0}, {single_class_word, 0}, 2, 1u},
    {"singleedit", {single_class_widget, 0}, {single_class_word, 0}, 2, 0u},
    {"SingleEditX", {single_class_widget, 0}, {single_class_word, 0}, 2, 0u},
    {"null", {single_class_widget, 0}, {-1, 0}, 2, 0u},
};

// End of reference cases gzsggyrmhk.
// Reference cases, generated: set szjtnkjwqg, 19 cases. Do not edit by hand.
enum WordLeftBuffer : int8_t { word_left_widget, word_left_word, word_left_fresh };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordLeftRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WordLeftCase {
    WordLeftRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    WordLeftRef widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_left_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_left_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WordLeftCase word_left_cases[] = {
    {{word_left_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 0, 0, 0, 0},
    {{word_left_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 0, 3, 0, 1},
    {{word_left_widget, 0}, 1, 8, 0, 0, 1, 0u, {word_left_word, 1}, 8, 8, 56u, 255u, 3, 2, 1, 0},
    {{word_left_widget, 0}, 1, 8, 0, 2, 2, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 5, 2, 1, 2},
    {{word_left_widget, 0}, 1, 8, 0, 0, 3, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 7, 2, 3, 3},
    {{word_left_widget, 0}, 1, 8, 4, 7, 4, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 9, 2, 6, 1},
    {{word_left_widget, 0}, 1, 8, 1, 5, 5, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 11, 2, 7, 1},
    {{word_left_widget, 0}, 0, 8, 0, 0, 7, 1u, {word_left_word, 1}, 8, 8, 56u, 255u, 13, 1, 8, 3},
    {{word_left_widget, 0}, 1, 8, 0, 0, 8, 0u, {word_left_word, 1}, 8, 8, 56u, 255u, 14, 3, 11, 0},
    {{word_left_widget, 0}, 1, 1, 0, 0, 1, 1u, {word_left_word, 1}, 1, 8, 56u, 255u, 17, 2, 11, 1},
    {{word_left_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_left_word, 1}, 8, 8, 56u, 0u, 19, 4, 12, 1},
    {{word_left_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_left_word, 1}, 8, 8, 56u, 1u, 23, 16, 13, 2},
    {{word_left_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_left_word, 1}, 8, 8, 56u, 2u, 39, 16, 15, 2},
    {{word_left_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_left_word, 1}, 8, 8, 56u, 254u, 55, 16, 17, 2},
    {{word_left_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_left_word, 1}, 8, 8, 56u, 0u, 71, 0, 19, 0},
    {{word_left_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_left_word, 1}, 8, 8, 56u, 2u, 71, 0, 19, 0},
    {{word_left_widget, 0}, 1, 8, 1, 3, 8, 0u, {word_left_word, 1}, 8, 31, 56u, 2u, 71, 14, 19, 1},
    {{word_left_widget, 0},
     0,
     31,
     1,
     3,
     31,
     1u,
     {word_left_word, 1},
     31,
     31,
     56u,
     2u,
     85,
     38,
     20,
     4},
    {{word_left_widget, 0}, 0, 8, 1, 3, 4, 1u, {word_left_word, 1}, 8, 31, 56u, 1u, 123, 15, 24, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WordLeftChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WordLeftChange word_left_changes[] = {
    {word_left_widget, 141, 0x00}, {word_left_widget, 145, 0x00}, {word_left_widget, 149, 0x07},
    {word_left_widget, 145, 0x01}, {word_left_widget, 149, 0x00}, {word_left_widget, 145, 0x00},
    {word_left_widget, 149, 0x00}, {word_left_widget, 145, 0x03}, {word_left_widget, 149, 0x00},
    {word_left_widget, 141, 0x03}, {word_left_widget, 149, 0x03}, {word_left_widget, 145, 0x04},
    {word_left_widget, 149, 0x04}, {word_left_widget, 149, 0x04}, {word_left_widget, 141, 0x07},
    {word_left_widget, 145, 0x08}, {word_left_widget, 149, 0x07}, {word_left_widget, 145, 0x01},
    {word_left_widget, 149, 0x00}, {word_left_widget, 141, 0x00}, {word_left_widget, 145, 0x00},
    {word_left_widget, 149, 0x07}, {word_left_word, 0, 0xff},     {word_left_widget, 126, 0x12},
    {word_left_widget, 133, 0x1f}, {word_left_widget, 141, 0x00}, {word_left_widget, 145, 0x00},
    {word_left_widget, 149, 0x07}, {word_left_word, 0, 0x00},     {word_left_fresh, 0, 0xff},
    {word_left_fresh, 1, 0x61},    {word_left_fresh, 2, 0x62},    {word_left_fresh, 3, 0x20},
    {word_left_fresh, 4, 0x20},    {word_left_fresh, 5, 0x63},    {word_left_fresh, 6, 0x64},
    {word_left_fresh, 7, 0x20},    {word_left_fresh, 8, 0x65},    {word_left_fresh, 9, 0x00},
    {word_left_widget, 126, 0x12}, {word_left_widget, 133, 0x1f}, {word_left_widget, 141, 0x00},
    {word_left_widget, 145, 0x00}, {word_left_widget, 149, 0x07}, {word_left_word, 0, 0x01},
    {word_left_fresh, 0, 0xff},    {word_left_fresh, 1, 0x61},    {word_left_fresh, 2, 0x62},
    {word_left_fresh, 3, 0x20},    {word_left_fresh, 4, 0x20},    {word_left_fresh, 5, 0x63},
    {word_left_fresh, 6, 0x64},    {word_left_fresh, 7, 0x20},    {word_left_fresh, 8, 0x65},
    {word_left_fresh, 9, 0x00},    {word_left_widget, 126, 0x12}, {word_left_widget, 133, 0x1f},
    {word_left_widget, 141, 0x00}, {word_left_widget, 145, 0x00}, {word_left_widget, 149, 0x07},
    {word_left_word, 0, 0xfd},     {word_left_fresh, 0, 0xff},    {word_left_fresh, 1, 0x61},
    {word_left_fresh, 2, 0x62},    {word_left_fresh, 3, 0x20},    {word_left_fresh, 4, 0x20},
    {word_left_fresh, 5, 0x63},    {word_left_fresh, 6, 0x64},    {word_left_fresh, 7, 0x20},
    {word_left_fresh, 8, 0x65},    {word_left_fresh, 9, 0x00},    {word_left_widget, 126, 0x12},
    {word_left_widget, 145, 0x07}, {word_left_widget, 149, 0x07}, {word_left_word, 0, 0x01},
    {word_left_fresh, 0, 0xff},    {word_left_fresh, 1, 0x61},    {word_left_fresh, 2, 0x62},
    {word_left_fresh, 3, 0x20},    {word_left_fresh, 4, 0x20},    {word_left_fresh, 5, 0x63},
    {word_left_fresh, 6, 0x64},    {word_left_fresh, 7, 0x20},    {word_left_fresh, 8, 0x65},
    {word_left_fresh, 9, 0x00},    {word_left_widget, 126, 0x12}, {word_left_widget, 141, 0x00},
    {word_left_widget, 145, 0x00}, {word_left_widget, 149, 0x1c}, {word_left_word, 0, 0x01},
    {word_left_fresh, 0, 0xff},    {word_left_fresh, 1, 0x61},    {word_left_fresh, 2, 0x62},
    {word_left_fresh, 3, 0x20},    {word_left_fresh, 4, 0x20},    {word_left_fresh, 5, 0x63},
    {word_left_fresh, 6, 0x64},    {word_left_fresh, 7, 0x20},    {word_left_fresh, 8, 0x65},
    {word_left_fresh, 9, 0x61},    {word_left_fresh, 10, 0x62},   {word_left_fresh, 11, 0x20},
    {word_left_fresh, 12, 0x20},   {word_left_fresh, 13, 0x63},   {word_left_fresh, 14, 0x64},
    {word_left_fresh, 15, 0x20},   {word_left_fresh, 16, 0x65},   {word_left_fresh, 17, 0x61},
    {word_left_fresh, 18, 0x62},   {word_left_fresh, 19, 0x20},   {word_left_fresh, 20, 0x20},
    {word_left_fresh, 21, 0x63},   {word_left_fresh, 22, 0x64},   {word_left_fresh, 23, 0x20},
    {word_left_fresh, 24, 0x65},   {word_left_fresh, 25, 0x61},   {word_left_fresh, 26, 0x62},
    {word_left_fresh, 27, 0x20},   {word_left_fresh, 28, 0x20},   {word_left_fresh, 29, 0x63},
    {word_left_fresh, 30, 0x64},   {word_left_fresh, 31, 0x20},   {word_left_fresh, 32, 0x00},
    {word_left_widget, 126, 0x12}, {word_left_widget, 141, 0x00}, {word_left_widget, 145, 0x00},
    {word_left_widget, 149, 0x03}, {word_left_word, 0, 0x00},     {word_left_fresh, 0, 0xff},
    {word_left_fresh, 1, 0x61},    {word_left_fresh, 2, 0x62},    {word_left_fresh, 3, 0x20},
    {word_left_fresh, 4, 0x20},    {word_left_fresh, 5, 0x63},    {word_left_fresh, 6, 0x64},
    {word_left_fresh, 7, 0x20},    {word_left_fresh, 8, 0x65},    {word_left_fresh, 9, 0x00},
};

enum WordLeftCalled : uint8_t { word_left_calls_adjust, word_left_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WordLeftCall {
    WordLeftCalled called{};
    uint8_t argument_count{};
    WordLeftRef arguments[1]{};
    WordLeftRef result{};
};

inline constexpr WordLeftCall word_left_calls[] = {
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
    {word_left_calls_alloc, 1, {{-1, 33}}, {word_left_fresh, 0}},
    {word_left_calls_adjust, 1, {{word_left_widget, 0}}, {-1, 0}},
};

// End of reference cases szjtnkjwqg.
// Reference cases, generated: set mrvnhxvxqj, 3 cases. Do not edit by hand.
enum WordLeftLongBuffer : int8_t {
    word_left_long_widget,
    word_left_long_word,
    word_left_long_fresh
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordLeftLongRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WordLeftLongCase {
    WordLeftLongRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    WordLeftLongRef widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_left_long_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_left_long_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WordLeftLongCase word_left_long_cases[] = {
    {{word_left_long_widget, 0},
     0,
     32,
     1,
     3,
     32,
     1u,
     {word_left_long_word, 1},
     32,
     63,
     56u,
     2u,
     0,
     39,
     0,
     2},
    {{word_left_long_widget, 0},
     1,
     32,
     1,
     3,
     32,
     1u,
     {word_left_long_word, 1},
     32,
     32,
     56u,
     1u,
     39,
     39,
     2,
     2},
    {{word_left_long_widget, 0},
     0,
     8,
     1,
     3,
     8,
     1u,
     {word_left_long_word, 1},
     8,
     63,
     56u,
     2u,
     78,
     16,
     4,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WordLeftLongChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WordLeftLongChange word_left_long_changes[] = {
    {word_left_long_widget, 126, 0x12}, {word_left_long_widget, 141, 0x00},
    {word_left_long_widget, 145, 0x00}, {word_left_long_widget, 149, 0x1f},
    {word_left_long_word, 0, 0x01},     {word_left_long_fresh, 0, 0xff},
    {word_left_long_fresh, 1, 0x61},    {word_left_long_fresh, 2, 0x62},
    {word_left_long_fresh, 3, 0x20},    {word_left_long_fresh, 4, 0x20},
    {word_left_long_fresh, 5, 0x63},    {word_left_long_fresh, 6, 0x64},
    {word_left_long_fresh, 7, 0x20},    {word_left_long_fresh, 8, 0x65},
    {word_left_long_fresh, 9, 0x61},    {word_left_long_fresh, 10, 0x62},
    {word_left_long_fresh, 11, 0x20},   {word_left_long_fresh, 12, 0x20},
    {word_left_long_fresh, 13, 0x63},   {word_left_long_fresh, 14, 0x64},
    {word_left_long_fresh, 15, 0x20},   {word_left_long_fresh, 16, 0x65},
    {word_left_long_fresh, 17, 0x61},   {word_left_long_fresh, 18, 0x62},
    {word_left_long_fresh, 19, 0x20},   {word_left_long_fresh, 20, 0x20},
    {word_left_long_fresh, 21, 0x63},   {word_left_long_fresh, 22, 0x64},
    {word_left_long_fresh, 23, 0x20},   {word_left_long_fresh, 24, 0x65},
    {word_left_long_fresh, 25, 0x61},   {word_left_long_fresh, 26, 0x62},
    {word_left_long_fresh, 27, 0x20},   {word_left_long_fresh, 28, 0x20},
    {word_left_long_fresh, 29, 0x63},   {word_left_long_fresh, 30, 0x64},
    {word_left_long_fresh, 31, 0x20},   {word_left_long_fresh, 32, 0x65},
    {word_left_long_fresh, 33, 0x00},   {word_left_long_widget, 126, 0x12},
    {word_left_long_widget, 133, 0x3f}, {word_left_long_widget, 145, 0x1f},
    {word_left_long_widget, 149, 0x1f}, {word_left_long_word, 0, 0x00},
    {word_left_long_fresh, 0, 0xff},    {word_left_long_fresh, 1, 0x61},
    {word_left_long_fresh, 2, 0x62},    {word_left_long_fresh, 3, 0x20},
    {word_left_long_fresh, 4, 0x20},    {word_left_long_fresh, 5, 0x63},
    {word_left_long_fresh, 6, 0x64},    {word_left_long_fresh, 7, 0x20},
    {word_left_long_fresh, 8, 0x65},    {word_left_long_fresh, 9, 0x61},
    {word_left_long_fresh, 10, 0x62},   {word_left_long_fresh, 11, 0x20},
    {word_left_long_fresh, 12, 0x20},   {word_left_long_fresh, 13, 0x63},
    {word_left_long_fresh, 14, 0x64},   {word_left_long_fresh, 15, 0x20},
    {word_left_long_fresh, 16, 0x65},   {word_left_long_fresh, 17, 0x61},
    {word_left_long_fresh, 18, 0x62},   {word_left_long_fresh, 19, 0x20},
    {word_left_long_fresh, 20, 0x20},   {word_left_long_fresh, 21, 0x63},
    {word_left_long_fresh, 22, 0x64},   {word_left_long_fresh, 23, 0x20},
    {word_left_long_fresh, 24, 0x65},   {word_left_long_fresh, 25, 0x61},
    {word_left_long_fresh, 26, 0x62},   {word_left_long_fresh, 27, 0x20},
    {word_left_long_fresh, 28, 0x20},   {word_left_long_fresh, 29, 0x63},
    {word_left_long_fresh, 30, 0x64},   {word_left_long_fresh, 31, 0x20},
    {word_left_long_fresh, 32, 0x65},   {word_left_long_fresh, 33, 0x00},
    {word_left_long_widget, 126, 0x12}, {word_left_long_widget, 133, 0x1f},
    {word_left_long_widget, 141, 0x00}, {word_left_long_widget, 145, 0x00},
    {word_left_long_widget, 149, 0x07}, {word_left_long_word, 0, 0x01},
    {word_left_long_fresh, 0, 0xff},    {word_left_long_fresh, 1, 0x61},
    {word_left_long_fresh, 2, 0x62},    {word_left_long_fresh, 3, 0x20},
    {word_left_long_fresh, 4, 0x20},    {word_left_long_fresh, 5, 0x63},
    {word_left_long_fresh, 6, 0x64},    {word_left_long_fresh, 7, 0x20},
    {word_left_long_fresh, 8, 0x65},    {word_left_long_fresh, 9, 0x00},
};

enum WordLeftLongCalled : uint8_t { word_left_long_calls_adjust, word_left_long_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WordLeftLongCall {
    WordLeftLongCalled called{};
    uint8_t argument_count{};
    WordLeftLongRef arguments[1]{};
    WordLeftLongRef result{};
};

inline constexpr WordLeftLongCall word_left_long_calls[] = {
    {word_left_long_calls_alloc, 1, {{-1, 65}}, {word_left_long_fresh, 0}},
    {word_left_long_calls_adjust, 1, {{word_left_long_widget, 0}}, {-1, 0}},
    {word_left_long_calls_alloc, 1, {{-1, 65}}, {word_left_long_fresh, 0}},
    {word_left_long_calls_adjust, 1, {{word_left_long_widget, 0}}, {-1, 0}},
    {word_left_long_calls_alloc, 1, {{-1, 33}}, {word_left_long_fresh, 0}},
    {word_left_long_calls_adjust, 1, {{word_left_long_widget, 0}}, {-1, 0}},
};

// End of reference cases mrvnhxvxqj.
// Reference cases, generated: set mzmygmxmhz, 22 cases. Do not edit by hand.
enum WordRightBuffer : int8_t { word_right_widget, word_right_word, word_right_fresh };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordRightRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WordRightCase {
    WordRightRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    WordRightRef widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_right_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_right_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WordRightCase word_right_cases[] = {
    {{word_right_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_right_word, 1}, 8, 8, 56u, 255u, 0, 3, 0, 4},
    {{word_right_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_right_word, 1}, 8, 8, 56u, 255u, 3, 0, 4, 0},
    {{word_right_widget, 0}, 1, 8, 0, 0, 1, 0u, {word_right_word, 1}, 8, 8, 56u, 255u, 3, 3, 4, 0},
    {{word_right_widget, 0}, 1, 8, 0, 2, 2, 1u, {word_right_word, 1}, 8, 8, 56u, 255u, 6, 2, 4, 2},
    {{word_right_widget, 0}, 1, 8, 0, 0, 3, 1u, {word_right_word, 1}, 8, 8, 56u, 255u, 8, 3, 6, 1},
    {{word_right_widget, 0}, 1, 8, 4, 7, 4, 1u, {word_right_word, 1}, 8, 8, 56u, 255u, 11, 2, 7, 3},
    {{word_right_widget, 0},
     1,
     8,
     1,
     5,
     5,
     1u,
     {word_right_word, 1},
     8,
     8,
     56u,
     255u,
     13,
     2,
     10,
     2},
    {{word_right_widget, 0},
     0,
     8,
     0,
     0,
     7,
     1u,
     {word_right_word, 1},
     8,
     8,
     56u,
     255u,
     15,
     1,
     12,
     1},
    {{word_right_widget, 0},
     1,
     8,
     0,
     0,
     8,
     0u,
     {word_right_word, 1},
     8,
     8,
     56u,
     255u,
     16,
     0,
     13,
     0},
    {{word_right_widget, 0},
     1,
     1,
     0,
     0,
     0,
     1u,
     {word_right_word, 1},
     1,
     8,
     56u,
     255u,
     16,
     2,
     13,
     1},
    {{word_right_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_right_word, 1}, 8, 8, 56u, 0u, 18, 4, 14, 4},
    {{word_right_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_right_word, 1}, 8, 8, 56u, 1u, 22, 16, 18, 5},
    {{word_right_widget, 0}, 0, 8, 1, 3, 0, 1u, {word_right_word, 1}, 8, 8, 56u, 2u, 38, 16, 23, 5},
    {{word_right_widget, 0},
     0,
     8,
     1,
     3,
     0,
     1u,
     {word_right_word, 1},
     8,
     8,
     56u,
     254u,
     54,
     16,
     28,
     5},
    {{word_right_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_right_word, 1}, 8, 8, 56u, 0u, 70, 0, 33, 0},
    {{word_right_widget, 0}, 0, 8, 1, 3, 8, 1u, {word_right_word, 1}, 8, 8, 56u, 2u, 70, 0, 33, 0},
    {{word_right_widget, 0},
     1,
     8,
     1,
     3,
     0,
     0u,
     {word_right_word, 1},
     8,
     31,
     56u,
     2u,
     70,
     15,
     33,
     1},
    {{word_right_widget, 0},
     0,
     31,
     1,
     3,
     0,
     1u,
     {word_right_word, 1},
     31,
     31,
     56u,
     2u,
     85,
     38,
     34,
     5},
    {{word_right_widget, 0},
     0,
     8,
     1,
     3,
     4,
     1u,
     {word_right_word, 1},
     8,
     31,
     56u,
     1u,
     123,
     15,
     39,
     4},
    {{word_right_widget, 0},
     0,
     9,
     1,
     3,
     8,
     1u,
     {word_right_word, 1},
     8,
     8,
     56u,
     2u,
     138,
     16,
     43,
     2},
    {{word_right_widget, 0},
     0,
     10,
     1,
     3,
     9,
     1u,
     {word_right_word, 1},
     8,
     8,
     56u,
     2u,
     154,
     3,
     45,
     1},
    {{word_right_widget, 0}, 0, 8, 1, 3, 7, 1u, {-1, 0}, 8, 8, 56u, 2u, 157, 3, 46, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WordRightChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WordRightChange word_right_changes[] = {
    {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x04},
    {word_right_widget, 141, 0x01}, {word_right_widget, 145, 0x04}, {word_right_widget, 149, 0x04},
    {word_right_widget, 145, 0x04}, {word_right_widget, 149, 0x04}, {word_right_widget, 141, 0x03},
    {word_right_widget, 145, 0x04}, {word_right_widget, 149, 0x04}, {word_right_widget, 141, 0x07},
    {word_right_widget, 149, 0x07}, {word_right_widget, 145, 0x07}, {word_right_widget, 149, 0x07},
    {word_right_widget, 149, 0x08}, {word_right_widget, 145, 0x01}, {word_right_widget, 149, 0x01},
    {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x04},
    {word_right_word, 0, 0xff},     {word_right_widget, 126, 0x12}, {word_right_widget, 133, 0x1f},
    {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x04},
    {word_right_word, 0, 0x00},     {word_right_fresh, 0, 0xff},    {word_right_fresh, 1, 0x61},
    {word_right_fresh, 2, 0x62},    {word_right_fresh, 3, 0x20},    {word_right_fresh, 4, 0x20},
    {word_right_fresh, 5, 0x63},    {word_right_fresh, 6, 0x64},    {word_right_fresh, 7, 0x20},
    {word_right_fresh, 8, 0x65},    {word_right_fresh, 9, 0x00},    {word_right_widget, 126, 0x12},
    {word_right_widget, 133, 0x1f}, {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00},
    {word_right_widget, 149, 0x04}, {word_right_word, 0, 0x01},     {word_right_fresh, 0, 0xff},
    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},    {word_right_fresh, 3, 0x20},
    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},    {word_right_fresh, 6, 0x64},
    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},    {word_right_fresh, 9, 0x00},
    {word_right_widget, 126, 0x12}, {word_right_widget, 133, 0x1f}, {word_right_widget, 141, 0x00},
    {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x04}, {word_right_word, 0, 0xfd},
    {word_right_fresh, 0, 0xff},    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},
    {word_right_fresh, 3, 0x20},    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},
    {word_right_fresh, 6, 0x64},    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},
    {word_right_fresh, 9, 0x00},    {word_right_widget, 126, 0x12}, {word_right_widget, 141, 0x03},
    {word_right_widget, 145, 0x04}, {word_right_widget, 149, 0x04}, {word_right_word, 0, 0x01},
    {word_right_fresh, 0, 0xff},    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},
    {word_right_fresh, 3, 0x20},    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},
    {word_right_fresh, 6, 0x64},    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},
    {word_right_fresh, 9, 0x00},    {word_right_widget, 126, 0x12}, {word_right_widget, 141, 0x00},
    {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x04}, {word_right_word, 0, 0x01},
    {word_right_fresh, 0, 0xff},    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},
    {word_right_fresh, 3, 0x20},    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},
    {word_right_fresh, 6, 0x64},    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},
    {word_right_fresh, 9, 0x61},    {word_right_fresh, 10, 0x62},   {word_right_fresh, 11, 0x20},
    {word_right_fresh, 12, 0x20},   {word_right_fresh, 13, 0x63},   {word_right_fresh, 14, 0x64},
    {word_right_fresh, 15, 0x20},   {word_right_fresh, 16, 0x65},   {word_right_fresh, 17, 0x61},
    {word_right_fresh, 18, 0x62},   {word_right_fresh, 19, 0x20},   {word_right_fresh, 20, 0x20},
    {word_right_fresh, 21, 0x63},   {word_right_fresh, 22, 0x64},   {word_right_fresh, 23, 0x20},
    {word_right_fresh, 24, 0x65},   {word_right_fresh, 25, 0x61},   {word_right_fresh, 26, 0x62},
    {word_right_fresh, 27, 0x20},   {word_right_fresh, 28, 0x20},   {word_right_fresh, 29, 0x63},
    {word_right_fresh, 30, 0x64},   {word_right_fresh, 31, 0x20},   {word_right_fresh, 32, 0x00},
    {word_right_widget, 126, 0x12}, {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00},
    {word_right_widget, 149, 0x07}, {word_right_word, 0, 0x00},     {word_right_fresh, 0, 0xff},
    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},    {word_right_fresh, 3, 0x20},
    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},    {word_right_fresh, 6, 0x64},
    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},    {word_right_fresh, 9, 0x00},
    {word_right_widget, 126, 0x12}, {word_right_widget, 133, 0x1f}, {word_right_widget, 141, 0x00},
    {word_right_widget, 145, 0x00}, {word_right_widget, 149, 0x09}, {word_right_word, 0, 0x01},
    {word_right_fresh, 0, 0xff},    {word_right_fresh, 1, 0x61},    {word_right_fresh, 2, 0x62},
    {word_right_fresh, 3, 0x20},    {word_right_fresh, 4, 0x20},    {word_right_fresh, 5, 0x63},
    {word_right_fresh, 6, 0x64},    {word_right_fresh, 7, 0x20},    {word_right_fresh, 8, 0x65},
    {word_right_fresh, 9, 0x00},    {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00},
    {word_right_widget, 149, 0x0a}, {word_right_widget, 141, 0x00}, {word_right_widget, 145, 0x00},
    {word_right_widget, 149, 0x08},
};

enum WordRightCalled : uint8_t { word_right_calls_adjust, word_right_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WordRightCall {
    WordRightCalled called{};
    uint8_t argument_count{};
    WordRightRef arguments[1]{};
    WordRightRef result{};
};

inline constexpr WordRightCall word_right_calls[] = {
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_alloc, 1, {{-1, 33}}, {word_right_fresh, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
    {word_right_calls_adjust, 1, {{word_right_widget, 0}}, {-1, 0}},
};

// End of reference cases mzmygmxmhz.
// Reference cases, generated: set rkxmvxpjjn, 3 cases. Do not edit by hand.
enum WordRightLongBuffer : int8_t {
    word_right_long_widget,
    word_right_long_word,
    word_right_long_fresh
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WordRightLongRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WordRightLongCase {
    WordRightLongRef self{};
    int32_t extend{};
    int32_t widget_length{};
    int32_t widget_first{};
    int32_t widget_last{};
    int32_t widget_caret{};
    uint8_t widget_scroll{};
    WordRightLongRef widget_data{};
    int32_t widget_used{};
    int32_t widget_capacity{};
    uint8_t widget_lead{};
    uint8_t word_share{};
    /// Index into word_right_long_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into word_right_long_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WordRightLongCase word_right_long_cases[] = {
    {{word_right_long_widget, 0},
     0,
     32,
     1,
     3,
     0,
     1u,
     {word_right_long_word, 1},
     32,
     63,
     56u,
     2u,
     0,
     39,
     0,
     5},
    {{word_right_long_widget, 0},
     1,
     32,
     1,
     3,
     0,
     1u,
     {word_right_long_word, 1},
     32,
     32,
     56u,
     1u,
     39,
     40,
     5,
     5},
    {{word_right_long_widget, 0},
     0,
     8,
     1,
     3,
     0,
     1u,
     {word_right_long_word, 1},
     8,
     63,
     56u,
     2u,
     79,
     16,
     10,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WordRightLongChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WordRightLongChange word_right_long_changes[] = {
    {word_right_long_widget, 126, 0x12}, {word_right_long_widget, 141, 0x00},
    {word_right_long_widget, 145, 0x00}, {word_right_long_widget, 149, 0x04},
    {word_right_long_word, 0, 0x01},     {word_right_long_fresh, 0, 0xff},
    {word_right_long_fresh, 1, 0x61},    {word_right_long_fresh, 2, 0x62},
    {word_right_long_fresh, 3, 0x20},    {word_right_long_fresh, 4, 0x20},
    {word_right_long_fresh, 5, 0x63},    {word_right_long_fresh, 6, 0x64},
    {word_right_long_fresh, 7, 0x20},    {word_right_long_fresh, 8, 0x65},
    {word_right_long_fresh, 9, 0x61},    {word_right_long_fresh, 10, 0x62},
    {word_right_long_fresh, 11, 0x20},   {word_right_long_fresh, 12, 0x20},
    {word_right_long_fresh, 13, 0x63},   {word_right_long_fresh, 14, 0x64},
    {word_right_long_fresh, 15, 0x20},   {word_right_long_fresh, 16, 0x65},
    {word_right_long_fresh, 17, 0x61},   {word_right_long_fresh, 18, 0x62},
    {word_right_long_fresh, 19, 0x20},   {word_right_long_fresh, 20, 0x20},
    {word_right_long_fresh, 21, 0x63},   {word_right_long_fresh, 22, 0x64},
    {word_right_long_fresh, 23, 0x20},   {word_right_long_fresh, 24, 0x65},
    {word_right_long_fresh, 25, 0x61},   {word_right_long_fresh, 26, 0x62},
    {word_right_long_fresh, 27, 0x20},   {word_right_long_fresh, 28, 0x20},
    {word_right_long_fresh, 29, 0x63},   {word_right_long_fresh, 30, 0x64},
    {word_right_long_fresh, 31, 0x20},   {word_right_long_fresh, 32, 0x65},
    {word_right_long_fresh, 33, 0x00},   {word_right_long_widget, 126, 0x12},
    {word_right_long_widget, 133, 0x3f}, {word_right_long_widget, 141, 0x03},
    {word_right_long_widget, 145, 0x04}, {word_right_long_widget, 149, 0x04},
    {word_right_long_word, 0, 0x00},     {word_right_long_fresh, 0, 0xff},
    {word_right_long_fresh, 1, 0x61},    {word_right_long_fresh, 2, 0x62},
    {word_right_long_fresh, 3, 0x20},    {word_right_long_fresh, 4, 0x20},
    {word_right_long_fresh, 5, 0x63},    {word_right_long_fresh, 6, 0x64},
    {word_right_long_fresh, 7, 0x20},    {word_right_long_fresh, 8, 0x65},
    {word_right_long_fresh, 9, 0x61},    {word_right_long_fresh, 10, 0x62},
    {word_right_long_fresh, 11, 0x20},   {word_right_long_fresh, 12, 0x20},
    {word_right_long_fresh, 13, 0x63},   {word_right_long_fresh, 14, 0x64},
    {word_right_long_fresh, 15, 0x20},   {word_right_long_fresh, 16, 0x65},
    {word_right_long_fresh, 17, 0x61},   {word_right_long_fresh, 18, 0x62},
    {word_right_long_fresh, 19, 0x20},   {word_right_long_fresh, 20, 0x20},
    {word_right_long_fresh, 21, 0x63},   {word_right_long_fresh, 22, 0x64},
    {word_right_long_fresh, 23, 0x20},   {word_right_long_fresh, 24, 0x65},
    {word_right_long_fresh, 25, 0x61},   {word_right_long_fresh, 26, 0x62},
    {word_right_long_fresh, 27, 0x20},   {word_right_long_fresh, 28, 0x20},
    {word_right_long_fresh, 29, 0x63},   {word_right_long_fresh, 30, 0x64},
    {word_right_long_fresh, 31, 0x20},   {word_right_long_fresh, 32, 0x65},
    {word_right_long_fresh, 33, 0x00},   {word_right_long_widget, 126, 0x12},
    {word_right_long_widget, 133, 0x1f}, {word_right_long_widget, 141, 0x00},
    {word_right_long_widget, 145, 0x00}, {word_right_long_widget, 149, 0x04},
    {word_right_long_word, 0, 0x01},     {word_right_long_fresh, 0, 0xff},
    {word_right_long_fresh, 1, 0x61},    {word_right_long_fresh, 2, 0x62},
    {word_right_long_fresh, 3, 0x20},    {word_right_long_fresh, 4, 0x20},
    {word_right_long_fresh, 5, 0x63},    {word_right_long_fresh, 6, 0x64},
    {word_right_long_fresh, 7, 0x20},    {word_right_long_fresh, 8, 0x65},
    {word_right_long_fresh, 9, 0x00},
};

enum WordRightLongCalled : uint8_t { word_right_long_calls_adjust, word_right_long_calls_alloc };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WordRightLongCall {
    WordRightLongCalled called{};
    uint8_t argument_count{};
    WordRightLongRef arguments[1]{};
    WordRightLongRef result{};
};

inline constexpr WordRightLongCall word_right_long_calls[] = {
    {word_right_long_calls_alloc, 1, {{-1, 65}}, {word_right_long_fresh, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_alloc, 1, {{-1, 65}}, {word_right_long_fresh, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_alloc, 1, {{-1, 33}}, {word_right_long_fresh, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
    {word_right_long_calls_adjust, 1, {{word_right_long_widget, 0}}, {-1, 0}},
};
// End of reference cases rkxmvxpjjn.
} // namespace edit_cases
