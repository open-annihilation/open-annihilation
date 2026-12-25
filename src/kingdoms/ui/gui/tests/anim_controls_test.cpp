// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks animated widget state, drawing order, chat layout and dialog layering.
#include "oa/kingdoms/ui/gui/anim_controls.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <sstream>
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

// Reference cases, generated: set qqgwxzqnzm, 6 cases. Do not edit by hand.
enum BackdropBuffer : int8_t { backdrop_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BackdropRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BackdropCase {
    BackdropRef self{};
    uint8_t widget_enabled{};
    int32_t widget_brush{};
    uint8_t result{};
    bool remaining_written{};
    uint32_t remaining_after{};
    /// Index into backdrop_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BackdropCase backdrop_cases[] = {
    {{backdrop_widget, 0}, 0u, 82, 0u, false, 0, 0, 1},
    {{backdrop_widget, 0}, 1u, 82, 1u, true, 0u, 1, 6},
    {{backdrop_widget, 0}, 1u, 82, 255u, true, 1u, 7, 2},
    {{backdrop_widget, 0}, 1u, 82, 0u, true, 4294967295u, 9, 2},
    {{backdrop_widget, 0}, 1u, 82, 128u, false, 0, 11, 3},
    {{backdrop_widget, 0}, 1u, 82, 0u, false, 0, 14, 2},
};

enum BackdropCalled : uint8_t {
    backdrop_calls_shown,
    backdrop_calls_brush,
    backdrop_calls_background,
    backdrop_calls_width,
    backdrop_calls_height
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BackdropCall {
    BackdropCalled called{};
    uint8_t argument_count{};
    BackdropRef arguments[5]{};
    BackdropRef result{};
};

inline constexpr BackdropCall backdrop_calls[] = {
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 0}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 1}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 1}},
    {backdrop_calls_height, 0, {}, {-1, 613}},
    {backdrop_calls_width, 0, {}, {-1, 811}},
    {backdrop_calls_brush, 5, {{-1, 0}, {-1, 0}, {-1, 811}, {-1, 613}, {-1, 82}}, {-1, 0}},
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 1}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 1}},
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 305398015}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 1}},
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 256}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 0}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 0}},
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 128}},
    {backdrop_calls_shown, 1, {{backdrop_widget, 0}}, {-1, 0}},
    {backdrop_calls_background, 1, {{backdrop_widget, 0}}, {-1, 0}},
};

// End of reference cases qqgwxzqnzm.
// Reference cases, generated: set thyrhtntrp, 9 cases. Do not edit by hand.
enum ButtonDrawBuffer : int8_t {
    button_draw_widget,
    button_draw_rows,
    button_draw_pics,
    button_draw_delays,
    button_draw_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ButtonDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ButtonDrawCase {
    ButtonDrawRef self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    ButtonDrawRef widget_start{};
    ButtonDrawRef widget_end{};
    ButtonDrawRef widget_delays{};
    ButtonDrawRef widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    ButtonDrawRef rows_first{};
    ButtonDrawRef rows_limit{};
    ButtonDrawRef rows_next{};
    ButtonDrawRef rows_stop{};
    ButtonDrawRef rows_cap{};
    ButtonDrawRef rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    int32_t texts_ids[2]{};
    uint8_t result{};
    /// Index into button_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into button_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ButtonDrawCase button_draw_cases[] = {
    {{button_draw_widget, 0},
     1,
     2,
     1,
     0,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     0,
     5,
     0,
     5},
    {{button_draw_widget, 0},
     1,
     2,
     1,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     0u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, -1},
     1u,
     5,
     0,
     5,
     3},
    {{button_draw_widget, 0},
     0,
     2,
     1,
     0,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     5,
     0,
     8,
     5},
    {{button_draw_widget, 0},
     0,
     2,
     1,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     5,
     5,
     13,
     2},
    {{button_draw_widget, 0},
     1,
     2,
     2,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     10,
     1,
     15,
     5},
    {{button_draw_widget, 0},
     1,
     2,
     -1,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 0, -2, 0},
     {4275878552u, 4294963199u},
     {101, 0},
     1u,
     11,
     4,
     20,
     5},
    {{button_draw_widget, 0},
     1,
     2,
     1,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 16},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     25,
     0},
    {{button_draw_widget, 0},
     0,
     2,
     1,
     0,
     {-1, 0},
     {-1, 0},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     25,
     0},
    {{button_draw_widget, 0},
     1,
     2,
     0,
     1,
     {button_draw_rows, 0},
     {button_draw_rows, 32},
     {button_draw_delays, 0},
     {button_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {button_draw_pics, 0},
     {button_draw_pics, 8},
     {button_draw_pics, 8},
     {button_draw_pics, 16},
     {button_draw_pics, 8},
     {button_draw_pics, 20},
     {65, 87, -1, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     25,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ButtonDrawChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ButtonDrawChange button_draw_changes[] = {
    {button_draw_widget, 129, 0x00},
    {button_draw_widget, 133, 0x01},
    {button_draw_delays, 5, 0x0f},
    {button_draw_delays, 6, 0x00},
    {button_draw_delays, 7, 0x00},
    {button_draw_widget, 129, 0x00},
    {button_draw_widget, 133, 0x00},
    {button_draw_delays, 1, 0x0a},
    {button_draw_delays, 2, 0x00},
    {button_draw_delays, 3, 0x00},
    {button_draw_widget, 129, 0x00},
    {button_draw_widget, 129, 0x00},
    {button_draw_widget, 130, 0x00},
    {button_draw_widget, 131, 0x00},
    {button_draw_widget, 132, 0x00},
};

enum ButtonDrawCalled : uint8_t {
    button_draw_calls_shown,
    button_draw_calls_brush,
    button_draw_calls_image,
    button_draw_calls_text,
    button_draw_calls_focus,
    button_draw_calls_children,
    button_draw_calls_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ButtonDrawCall {
    ButtonDrawCalled called{};
    uint8_t argument_count{};
    ButtonDrawRef arguments[6]{};
    ButtonDrawRef result{};
};

inline constexpr ButtonDrawCall button_draw_calls[] = {
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 12}},
     {-1, 0}},
    {button_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967290}, {-1, 12}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {button_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_brush,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 73}},
     {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 87}},
     {-1, 0}},
    {button_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 101}},
     {-1, 0}},
    {button_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 12}},
     {-1, 0}},
    {button_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967290}, {-1, 12}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {button_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 0}},
     {-1, 0}},
    {button_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967290}, {-1, 12}, {-1, 55}, {-1, 19}, {-1, 0}},
     {-1, 0}},
    {button_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_shown, 1, {{button_draw_widget, 0}}, {-1, 1}},
    {button_draw_calls_brush,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 73}},
     {-1, 0}},
    {button_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967290}, {-1, 12}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {button_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {button_draw_calls_plain, 1, {{button_draw_widget, 0}}, {-1, 1}},
};

// End of reference cases thyrhtntrp.
// Reference cases, generated: set hrmvxzhxyz, 1 case. Do not edit by hand.
enum CaptionsBuffer : int8_t { captions_widget, captions_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CaptionsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CaptionsCase {
    CaptionsRef self{};
    CaptionsRef text{};
    int32_t style{};
    /// Index into captions_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CaptionsCase captions_cases[] = {
    {{captions_widget, 0}, {captions_label, 0}, 77, 0, 7},
};

enum CaptionsCalled : uint8_t { captions_calls_caption };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CaptionsCall {
    CaptionsCalled called{};
    uint8_t argument_count{};
    CaptionsRef arguments[4]{};
    CaptionsRef result{};
};

inline constexpr CaptionsCall captions_calls[] = {
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 1}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 2}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 3}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 4}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 5}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 6}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
    {captions_calls_caption,
     4,
     {{captions_widget, 0}, {-1, 7}, {captions_label, 0}, {-1, 77}},
     {-1, 0}},
};

// End of reference cases hrmvxzhxyz.
// Reference cases, generated: set jssnmwqnmt, 6 cases. Do not edit by hand.
enum ChatBuffer : int8_t {
    chat_widget,
    chat_table,
    chat_stream,
    chat_player,
    chat_message,
    chat_listbox,
    chat_row,
    chat_who,
    chat_what,
    chat_stream_table
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChatRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ChatCase {
    ChatRef self{};
    ChatRef author{};
    ChatRef content{};
    int32_t span{};
    ChatRef widget_table{};
    uint8_t widget_status{};
    ChatRef widget_stream{};
    ChatRef stream_table{};
    ChatRef player_table{};
    int32_t player_width{};
    ChatRef message_table{};
    int32_t message_x{};
    int32_t message_width{};
    int32_t listbox_count{};
    /// Index into chat_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into chat_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ChatCase chat_cases[] = {
    {{chat_widget, 0},
     {chat_who, 0},
     {chat_what, 0},
     20,
     {chat_stream_table, 0},
     0u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     0,
     2,
     0,
     11},
    {{chat_widget, 0},
     {-1, 0},
     {chat_what, 0},
     20,
     {chat_stream_table, 0},
     2u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     2,
     2,
     11,
     9},
    {{chat_widget, 0},
     {chat_who, 0},
     {-1, 0},
     20,
     {chat_stream_table, 0},
     4u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     4,
     0,
     20,
     3},
    {{chat_widget, 0},
     {chat_who, 0},
     {chat_what, 0},
     20,
     {chat_stream_table, 0},
     1u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     4,
     0,
     23,
     4},
    {{chat_widget, 0},
     {chat_who, 0},
     {chat_what, 0},
     20,
     {chat_stream_table, 0},
     6u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     4,
     0,
     27,
     3},
    {{chat_widget, 0},
     {chat_who, 0},
     {chat_what, 0},
     72,
     {chat_stream_table, 0},
     0u,
     {chat_stream, 0},
     {chat_table, 0},
     {chat_table, 0},
     50,
     {chat_table, 0},
     60,
     110,
     6,
     4,
     1,
     30,
     9},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChatChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ChatChange chat_changes[] = {
    {chat_message, 4, 0x1e},
    {chat_listbox, 125, 0x07},
    {chat_message, 4, 0x1e},
    {chat_listbox, 125, 0x07},
    {chat_message, 4, 0x52},
};

enum ChatCalled : uint8_t {
    chat_calls_seek,
    chat_calls_factory,
    chat_calls_find,
    chat_calls_caption,
    chat_calls_set_width,
    chat_calls_insert,
    chat_calls_select
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ChatCall {
    ChatCalled called{};
    uint8_t argument_count{};
    ChatRef arguments[5]{};
    ChatRef result{};
};

inline constexpr ChatCall chat_calls[] = {
    {chat_calls_seek, 5, {{chat_stream, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_player, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_message, 0}},
    {chat_calls_caption, 3, {{chat_player, 0}, {chat_who, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_set_width, 2, {{chat_player, 0}, {-1, 20}}, {-1, 0}},
    {chat_calls_set_width, 2, {{chat_message, 0}, {-1, 140}}, {-1, 0}},
    {chat_calls_caption, 3, {{chat_message, 0}, {chat_what, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_find, 3, {{chat_widget, 0}, {-3, 0}, {-3, 0}}, {chat_listbox, 0}},
    {chat_calls_insert, 2, {{chat_listbox, 0}, {chat_row, 0}}, {-1, 0}},
    {chat_calls_select, 2, {{chat_listbox, 0}, {-1, 7}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_player, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_message, 0}},
    {chat_calls_caption, 3, {{chat_player, 0}, {-3, 0}, {-1, 0}}, {-1, 0}},
    {chat_calls_set_width, 2, {{chat_message, 0}, {-1, 140}}, {-1, 0}},
    {chat_calls_caption, 3, {{chat_message, 0}, {chat_what, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_find, 3, {{chat_widget, 0}, {-3, 0}, {-3, 0}}, {chat_listbox, 0}},
    {chat_calls_insert, 2, {{chat_listbox, 0}, {chat_row, 0}}, {-1, 0}},
    {chat_calls_select, 2, {{chat_listbox, 0}, {-1, 7}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_player, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_message, 0}},
    {chat_calls_seek, 5, {{chat_stream, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_player, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
    {chat_calls_seek, 5, {{chat_stream, 0}, {-2, 0}, {-1, 0}, {-1, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_factory, 2, {{chat_widget, 284}, {-2, 0}}, {chat_widget, 284}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_player, 0}},
    {chat_calls_find, 3, {{chat_row, 0}, {-3, 0}, {-3, 0}}, {chat_message, 0}},
    {chat_calls_caption, 3, {{chat_player, 0}, {chat_who, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_set_width, 2, {{chat_player, 0}, {-1, 72}}, {-1, 0}},
    {chat_calls_set_width, 2, {{chat_message, 0}, {-1, 88}}, {-1, 0}},
    {chat_calls_caption, 3, {{chat_message, 0}, {chat_what, 0}, {-1, 1}}, {-1, 0}},
    {chat_calls_find, 3, {{chat_widget, 0}, {-3, 0}, {-3, 0}}, {-1, 0}},
};

// End of reference cases jssnmwqnmt.
// Reference cases, generated: set ysrpxkhkkj, 4 cases. Do not edit by hand.
enum ClassNameBuffer : int8_t { class_name_widget, class_name_label };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClassNameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClassNameCase {
    ClassNameRef self{};
    ClassNameRef label_ptr{};
    uint8_t result{};
};

inline constexpr ClassNameCase class_name_cases[] = {
    {{class_name_widget, 0}, {class_name_label, 0}, 1u},
    {{class_name_widget, 0}, {class_name_label, 0}, 0u},
    {{class_name_widget, 0}, {class_name_label, 0}, 0u},
    {{class_name_widget, 0}, {-1, 0}, 0u},
};

// End of reference cases ysrpxkhkkj.
// Reference cases, generated: set zwkxszwkxm, 1 case. Do not edit by hand.
enum CopyButtonBuffer : int8_t {
    copy_button_widget,
    copy_button_fill,
    copy_button_source,
    copy_button_handles,
    copy_button_file,
    copy_button_sequence,
    copy_button_title,
    copy_button_parent,
    copy_button_lock,
    copy_button_resources
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyButtonRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyButtonCase {
    CopyButtonRef self{};
    CopyButtonRef original{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    uint8_t widget_pressed{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t source_w{};
    int32_t source_h{};
    uint8_t source_accept{};
    uint8_t source_active{};
    CopyButtonRef source_label{};
    CopyButtonRef source_parent{};
    int32_t source_count{};
    CopyButtonRef source_frames{};
    CopyButtonRef source_texts{};
    CopyButtonRef source_sounds{};
    int32_t handles_ids[5]{};
    CopyButtonRef result{};
    /// Index into copy_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyButtonCase copy_button_cases[] = {
    {{copy_button_widget, 0},
     {copy_button_source, 0},
     -7,
     123,
     4,
     1,
     1u,
     19,
     26,
     107,
     58,
     8u,
     1u,
     {copy_button_title, 0},
     {copy_button_parent, 0},
     2,
     {copy_button_handles, 0},
     {copy_button_handles, 4},
     {copy_button_handles, 8},
     {103, 99, 74, 54, -1},
     {copy_button_widget, 0},
     0,
     20,
     0,
     38},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyButtonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyButtonChange copy_button_changes[] = {
    {copy_button_widget, 0, 0x10},   {copy_button_widget, 1, 0xdc},
    {copy_button_widget, 2, 0xc9},   {copy_button_widget, 60, 0x02},
    {copy_button_widget, 64, 0x08},  {copy_button_widget, 121, 0x01},
    {copy_button_widget, 122, 0x00}, {copy_button_widget, 123, 0x00},
    {copy_button_widget, 124, 0x00}, {copy_button_widget, 125, 0x00},
    {copy_button_widget, 129, 0x00}, {copy_button_widget, 133, 0x00},
    {copy_button_widget, 137, 0x38}, {copy_button_widget, 153, 0x38},
    {copy_button_widget, 169, 0x00}, {copy_button_fill, 0, 0xff},
    {copy_button_fill, 1, 0xff},     {copy_button_fill, 2, 0xff},
    {copy_button_fill, 3, 0xff},     {copy_button_source, 23, 0x01},
};

enum CopyButtonCalled : uint8_t {
    copy_button_calls_base,
    copy_button_calls_resize,
    copy_button_calls_allocate,
    copy_button_calls_pictures,
    copy_button_calls_delays,
    copy_button_calls_free,
    copy_button_calls_set_state,
    copy_button_calls_parent,
    copy_button_calls_lock,
    copy_button_calls_acquire,
    copy_button_calls_info,
    copy_button_calls_set_frames,
    copy_button_calls_label,
    copy_button_calls_caption,
    copy_button_calls_unlock,
    copy_button_calls_init,
    copy_button_calls_stream,
    copy_button_calls_write,
    copy_button_calls_read,
    copy_button_calls_load,
    copy_button_calls_sound,
    copy_button_calls_retain,
    copy_button_calls_close,
    copy_button_calls_finish
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyButtonCall {
    CopyButtonCalled called{};
    uint8_t argument_count{};
    CopyButtonRef arguments[6]{};
    CopyButtonRef result{};
};

inline constexpr CopyButtonCall copy_button_calls[] = {
    {copy_button_calls_base, 1, {{copy_button_widget, 0}}, {copy_button_widget, 0}},
    {copy_button_calls_init, 1, {{-2, 0}}, {-1, 0}},
    {copy_button_calls_stream, 2, {{-2, 0}, {-1, 0}}, {-1, 0}},
    {copy_button_calls_write, 2, {{-2, 0}, {copy_button_source, 0}}, {-1, 0}},
    {copy_button_calls_read, 2, {{-2, 0}, {-2, 0}}, {-1, 0}},
    {copy_button_calls_load, 2, {{copy_button_widget, 0}, {-2, 0}}, {-1, 0}},
    {copy_button_calls_resize, 2, {{copy_button_widget, 0}, {-1, 8}}, {-1, 0}},
    {copy_button_calls_set_state, 2, {{copy_button_widget, 0}, {-1, 2}}, {-1, 0}},
    {copy_button_calls_allocate, 1, {{-1, 4}}, {copy_button_fill, 0}},
    {copy_button_calls_pictures,
     4,
     {{copy_button_widget, 137}, {-1, 0}, {-1, 8}, {-2, 0}},
     {-1, 0}},
    {copy_button_calls_delays, 4, {{copy_button_widget, 153}, {-1, 0}, {-1, 8}, {-2, 0}}, {-1, 0}},
    {copy_button_calls_parent, 2, {{copy_button_widget, 0}, {copy_button_parent, 0}}, {-1, 0}},
    {copy_button_calls_lock, 0, {}, {copy_button_lock, 0}},
    {copy_button_calls_acquire, 1, {{copy_button_lock, 0}}, {copy_button_resources, 0}},
    {copy_button_calls_info,
     6,
     {{copy_button_resources, 0}, {-1, 103}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}},
     {-1, 0}},
    {copy_button_calls_set_frames,
     5,
     {{copy_button_widget, 0},
      {copy_button_file, 0},
      {copy_button_sequence, 0},
      {-1, 21},
      {-1, 23}},
     {-1, 0}},
    {copy_button_calls_free, 1, {{copy_button_file, 0}}, {-1, 0}},
    {copy_button_calls_free, 1, {{copy_button_sequence, 0}}, {-1, 0}},
    {copy_button_calls_label,
     3,
     {{copy_button_resources, 0}, {-1, 74}, {-2, 0}},
     {copy_button_title, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 1}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 2}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 3}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 4}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 5}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 6}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_caption,
     4,
     {{copy_button_widget, 0}, {-1, 7}, {copy_button_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_button_calls_free, 1, {{copy_button_title, 0}}, {-1, 0}},
    {copy_button_calls_sound, 3, {{copy_button_widget, 0}, {-1, 0}, {-1, 74}}, {-1, 0}},
    {copy_button_calls_retain, 1, {{-1, 74}}, {-1, 0}},
    {copy_button_calls_sound, 3, {{copy_button_widget, 0}, {-1, 1}, {-1, 54}}, {-1, 0}},
    {copy_button_calls_retain, 1, {{-1, 54}}, {-1, 0}},
    {copy_button_calls_sound, 3, {{copy_button_widget, 0}, {-1, 2}, {-1, 4294967295}}, {-1, 0}},
    {copy_button_calls_retain, 1, {{-1, 4294967295}}, {-1, 0}},
    {copy_button_calls_lock, 0, {}, {copy_button_lock, 0}},
    {copy_button_calls_unlock, 1, {{copy_button_lock, 0}}, {-1, 0}},
    {copy_button_calls_free, 1, {{copy_button_fill, 0}}, {-1, 0}},
    {copy_button_calls_close, 1, {{-2, 0}}, {-1, 0}},
    {copy_button_calls_finish, 1, {{-2, 0}}, {-1, 0}},
};

// End of reference cases zwkxszwkxm.
// Reference cases, generated: set ghvhkyknmm, 2 cases. Do not edit by hand.
enum CopyStaticBuffer : int8_t {
    copy_static_widget,
    copy_static_fill,
    copy_static_source,
    copy_static_handles,
    copy_static_file,
    copy_static_sequence,
    copy_static_title,
    copy_static_parent,
    copy_static_lock,
    copy_static_resources
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyStaticRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyStaticCase {
    CopyStaticRef self{};
    CopyStaticRef original{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    int32_t source_x{};
    int32_t source_y{};
    int32_t source_w{};
    int32_t source_h{};
    uint8_t source_accept{};
    uint8_t source_active{};
    CopyStaticRef source_label{};
    CopyStaticRef source_parent{};
    int32_t source_count{};
    CopyStaticRef source_frames{};
    CopyStaticRef source_texts{};
    CopyStaticRef source_sounds{};
    int32_t handles_ids[5]{};
    CopyStaticRef result{};
    /// Index into copy_static_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_static_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyStaticCase copy_static_cases[] = {
    {{copy_static_widget, 0},
     {copy_static_source, 0},
     -7,
     123,
     4,
     1,
     19,
     26,
     107,
     58,
     8u,
     1u,
     {copy_static_title, 0},
     {copy_static_parent, 0},
     2,
     {copy_static_handles, 0},
     {copy_static_handles, 4},
     {copy_static_handles, 8},
     {103, 99, 74, 54, -1},
     {copy_static_widget, 0},
     0,
     23,
     0,
     27},
    {{copy_static_widget, 0},
     {copy_static_source, 0},
     -7,
     123,
     4,
     1,
     19,
     26,
     107,
     58,
     0u,
     0u,
     {copy_static_title, 0},
     {copy_static_parent, 0},
     3,
     {copy_static_handles, 0},
     {copy_static_handles, 4},
     {copy_static_handles, 8},
     {103, 99, 74, 54, -1},
     {copy_static_widget, 0},
     23,
     21,
     27,
     27},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyStaticChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyStaticChange copy_static_changes[] = {
    {copy_static_widget, 0, 0x10},   {copy_static_widget, 1, 0x2d},
    {copy_static_widget, 2, 0xdb},   {copy_static_widget, 4, 0x13},
    {copy_static_widget, 8, 0x1a},   {copy_static_widget, 20, 0x01},
    {copy_static_widget, 21, 0x01},  {copy_static_widget, 60, 0x01},
    {copy_static_widget, 64, 0x02},  {copy_static_widget, 121, 0x01},
    {copy_static_widget, 122, 0x00}, {copy_static_widget, 123, 0x00},
    {copy_static_widget, 124, 0x00}, {copy_static_widget, 125, 0x00},
    {copy_static_widget, 129, 0x00}, {copy_static_widget, 133, 0x00},
    {copy_static_widget, 137, 0x38}, {copy_static_widget, 153, 0x38},
    {copy_static_fill, 0, 0xff},     {copy_static_fill, 1, 0xff},
    {copy_static_fill, 2, 0xff},     {copy_static_fill, 3, 0xff},
    {copy_static_source, 23, 0x01},  {copy_static_widget, 0, 0x10},
    {copy_static_widget, 1, 0x2d},   {copy_static_widget, 2, 0xdb},
    {copy_static_widget, 4, 0x13},   {copy_static_widget, 8, 0x1a},
    {copy_static_widget, 60, 0x01},  {copy_static_widget, 64, 0x03},
    {copy_static_widget, 121, 0x01}, {copy_static_widget, 122, 0x00},
    {copy_static_widget, 123, 0x00}, {copy_static_widget, 124, 0x00},
    {copy_static_widget, 125, 0x00}, {copy_static_widget, 129, 0x00},
    {copy_static_widget, 133, 0x00}, {copy_static_widget, 137, 0x38},
    {copy_static_widget, 153, 0x38}, {copy_static_fill, 0, 0xff},
    {copy_static_fill, 1, 0xff},     {copy_static_fill, 2, 0xff},
    {copy_static_fill, 3, 0xff},     {copy_static_source, 23, 0x01},
};

enum CopyStaticCalled : uint8_t {
    copy_static_calls_base,
    copy_static_calls_resize,
    copy_static_calls_allocate,
    copy_static_calls_pictures,
    copy_static_calls_delays,
    copy_static_calls_free,
    copy_static_calls_set_state,
    copy_static_calls_parent,
    copy_static_calls_lock,
    copy_static_calls_acquire,
    copy_static_calls_info,
    copy_static_calls_set_frames,
    copy_static_calls_label,
    copy_static_calls_caption,
    copy_static_calls_unlock,
    copy_static_calls_set_width,
    copy_static_calls_set_height,
    copy_static_calls_shown,
    copy_static_calls_focus,
    copy_static_calls_name
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyStaticCall {
    CopyStaticCalled called{};
    uint8_t argument_count{};
    CopyStaticRef arguments[6]{};
    CopyStaticRef result{};
};

inline constexpr CopyStaticCall copy_static_calls[] = {
    {copy_static_calls_base, 1, {{copy_static_widget, 0}}, {copy_static_widget, 0}},
    {copy_static_calls_resize, 2, {{copy_static_widget, 0}, {-1, 2}}, {-1, 0}},
    {copy_static_calls_set_state, 2, {{copy_static_widget, 0}, {-1, 1}}, {-1, 0}},
    {copy_static_calls_set_width, 2, {{copy_static_widget, 0}, {-1, 107}}, {-1, 0}},
    {copy_static_calls_set_height, 2, {{copy_static_widget, 0}, {-1, 58}}, {-1, 0}},
    {copy_static_calls_shown, 1, {{copy_static_source, 0}}, {-1, 1}},
    {copy_static_calls_focus, 1, {{copy_static_widget, 0}}, {-1, 0}},
    {copy_static_calls_name, 2, {{copy_static_widget, 0}, {copy_static_title, 0}}, {-1, 0}},
    {copy_static_calls_parent, 2, {{copy_static_widget, 0}, {copy_static_parent, 0}}, {-1, 0}},
    {copy_static_calls_resize, 2, {{copy_static_widget, 0}, {-1, 2}}, {-1, 0}},
    {copy_static_calls_set_state, 2, {{copy_static_widget, 0}, {-1, 1}}, {-1, 0}},
    {copy_static_calls_allocate, 1, {{-1, 4}}, {copy_static_fill, 0}},
    {copy_static_calls_pictures,
     4,
     {{copy_static_widget, 137}, {-1, 0}, {-1, 2}, {-2, 0}},
     {-1, 0}},
    {copy_static_calls_delays, 4, {{copy_static_widget, 153}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {copy_static_calls_lock, 0, {}, {copy_static_lock, 0}},
    {copy_static_calls_acquire, 1, {{copy_static_lock, 0}}, {copy_static_resources, 0}},
    {copy_static_calls_info,
     6,
     {{copy_static_resources, 0}, {-1, 103}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}},
     {-1, 0}},
    {copy_static_calls_set_frames,
     5,
     {{copy_static_widget, 0},
      {copy_static_file, 0},
      {copy_static_sequence, 0},
      {-1, 21},
      {-1, 23}},
     {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_file, 0}}, {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_sequence, 0}}, {-1, 0}},
    {copy_static_calls_label,
     3,
     {{copy_static_resources, 0}, {-1, 74}, {-2, 0}},
     {copy_static_title, 0}},
    {copy_static_calls_caption,
     4,
     {{copy_static_widget, 0}, {-1, 0}, {copy_static_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_static_calls_caption,
     4,
     {{copy_static_widget, 0}, {-1, 1}, {copy_static_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_title, 0}}, {-1, 0}},
    {copy_static_calls_lock, 0, {}, {copy_static_lock, 0}},
    {copy_static_calls_unlock, 1, {{copy_static_lock, 0}}, {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_fill, 0}}, {-1, 0}},
    {copy_static_calls_base, 1, {{copy_static_widget, 0}}, {copy_static_widget, 0}},
    {copy_static_calls_resize, 2, {{copy_static_widget, 0}, {-1, 2}}, {-1, 0}},
    {copy_static_calls_set_state, 2, {{copy_static_widget, 0}, {-1, 1}}, {-1, 0}},
    {copy_static_calls_set_width, 2, {{copy_static_widget, 0}, {-1, 107}}, {-1, 0}},
    {copy_static_calls_set_height, 2, {{copy_static_widget, 0}, {-1, 58}}, {-1, 0}},
    {copy_static_calls_shown, 1, {{copy_static_source, 0}}, {-1, 0}},
    {copy_static_calls_name, 2, {{copy_static_widget, 0}, {copy_static_title, 0}}, {-1, 0}},
    {copy_static_calls_parent, 2, {{copy_static_widget, 0}, {copy_static_parent, 0}}, {-1, 0}},
    {copy_static_calls_resize, 2, {{copy_static_widget, 0}, {-1, 3}}, {-1, 0}},
    {copy_static_calls_set_state, 2, {{copy_static_widget, 0}, {-1, 1}}, {-1, 0}},
    {copy_static_calls_allocate, 1, {{-1, 4}}, {copy_static_fill, 0}},
    {copy_static_calls_pictures,
     4,
     {{copy_static_widget, 137}, {-1, 0}, {-1, 3}, {-2, 0}},
     {-1, 0}},
    {copy_static_calls_delays, 4, {{copy_static_widget, 153}, {-1, 0}, {-1, 3}, {-2, 0}}, {-1, 0}},
    {copy_static_calls_lock, 0, {}, {copy_static_lock, 0}},
    {copy_static_calls_acquire, 1, {{copy_static_lock, 0}}, {copy_static_resources, 0}},
    {copy_static_calls_info,
     6,
     {{copy_static_resources, 0}, {-1, 103}, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}},
     {-1, 0}},
    {copy_static_calls_set_frames,
     5,
     {{copy_static_widget, 0},
      {copy_static_file, 0},
      {copy_static_sequence, 0},
      {-1, 21},
      {-1, 23}},
     {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_file, 0}}, {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_sequence, 0}}, {-1, 0}},
    {copy_static_calls_label,
     3,
     {{copy_static_resources, 0}, {-1, 74}, {-2, 0}},
     {copy_static_title, 0}},
    {copy_static_calls_caption,
     4,
     {{copy_static_widget, 0}, {-1, 0}, {copy_static_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_static_calls_caption,
     4,
     {{copy_static_widget, 0}, {-1, 1}, {copy_static_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_static_calls_caption,
     4,
     {{copy_static_widget, 0}, {-1, 2}, {copy_static_title, 0}, {-1, 0}},
     {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_title, 0}}, {-1, 0}},
    {copy_static_calls_lock, 0, {}, {copy_static_lock, 0}},
    {copy_static_calls_unlock, 1, {{copy_static_lock, 0}}, {-1, 0}},
    {copy_static_calls_free, 1, {{copy_static_fill, 0}}, {-1, 0}},
};

// End of reference cases ghvhkyknmm.
// Reference cases, generated: set vtjhqtsqnj, 2 cases. Do not edit by hand.
enum DestroyBuffer : int8_t { destroy_widget, destroy_rows, destroy_pics, destroy_delays };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DestroyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DestroyCase {
    DestroyRef self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    DestroyRef widget_start{};
    DestroyRef widget_end{};
    DestroyRef widget_delays{};
    DestroyRef widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    DestroyRef rows_first{};
    DestroyRef rows_limit{};
    DestroyRef rows_next{};
    DestroyRef rows_stop{};
    DestroyRef rows_cap{};
    DestroyRef rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    /// Index into destroy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into destroy_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DestroyCase destroy_cases[] = {
    {{destroy_widget, 0},
     0,
     2,
     0,
     0,
     {destroy_rows, 0},
     {destroy_rows, 32},
     {destroy_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {destroy_pics, 0},
     {destroy_pics, 8},
     {destroy_pics, 8},
     {destroy_pics, 16},
     {destroy_pics, 8},
     {destroy_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     0,
     27,
     0,
     9},
    {{destroy_widget, 0},
     0,
     0,
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0u,
     0,
     0,
     0,
     0,
     0,
     0,
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {0, 0, 0, 0, 0},
     {0u, 0u},
     27,
     3,
     9,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DestroyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr DestroyChange destroy_changes[] = {
    {destroy_widget, 0, 0x10},   {destroy_widget, 1, 0x82},   {destroy_widget, 2, 0xf4},
    {destroy_widget, 142, 0x00}, {destroy_widget, 144, 0x00}, {destroy_widget, 145, 0x00},
    {destroy_widget, 146, 0x00}, {destroy_widget, 148, 0x00}, {destroy_widget, 158, 0x00},
    {destroy_widget, 160, 0x00}, {destroy_rows, 5, 0x00},     {destroy_rows, 7, 0x00},
    {destroy_rows, 8, 0x00},     {destroy_rows, 9, 0x00},     {destroy_rows, 11, 0x00},
    {destroy_rows, 12, 0x00},    {destroy_rows, 13, 0x00},    {destroy_rows, 15, 0x00},
    {destroy_rows, 20, 0x00},    {destroy_rows, 21, 0x00},    {destroy_rows, 23, 0x00},
    {destroy_rows, 24, 0x00},    {destroy_rows, 25, 0x00},    {destroy_rows, 27, 0x00},
    {destroy_rows, 28, 0x00},    {destroy_rows, 29, 0x00},    {destroy_rows, 31, 0x00},
    {destroy_widget, 0, 0x10},   {destroy_widget, 1, 0x82},   {destroy_widget, 2, 0xf4},
};

enum DestroyCalled : uint8_t {
    destroy_calls_release,
    destroy_calls_free,
    destroy_calls_destroy_base
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DestroyCall {
    DestroyCalled called{};
    uint8_t argument_count{};
    DestroyRef arguments[1]{};
    DestroyRef result{};
};

inline constexpr DestroyCall destroy_calls[] = {
    {destroy_calls_release, 1, {{-1, 65}}, {-1, 0}},
    {destroy_calls_release, 1, {{-1, 87}}, {-1, 0}},
    {destroy_calls_release, 1, {{-1, 12}}, {-1, 0}},
    {destroy_calls_release, 1, {{-1, 4294967294}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_delays, 0}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_pics, 0}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_pics, 8}}, {-1, 0}},
    {destroy_calls_free, 1, {{destroy_rows, 0}}, {-1, 0}},
    {destroy_calls_destroy_base, 1, {{destroy_widget, 0}}, {-1, 0}},
    {destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_free, 1, {{-1, 0}}, {-1, 0}},
    {destroy_calls_destroy_base, 1, {{destroy_widget, 0}}, {-1, 0}},
};

// End of reference cases vtjhqtsqnj.
// Reference cases, generated: set rhxhhnxmwg, 1 case. Do not edit by hand.
enum FitBuffer : int8_t { fit_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FitCase {
    FitRef self{};
    uint8_t result{};
    /// Index into fit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr FitCase fit_cases[] = {
    {{fit_widget, 0}, 1u, 0, 4},
};

enum FitCalled : uint8_t {
    fit_calls_width,
    fit_calls_height,
    fit_calls_set_width,
    fit_calls_set_height
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct FitCall {
    FitCalled called{};
    uint8_t argument_count{};
    FitRef arguments[2]{};
    FitRef result{};
};

inline constexpr FitCall fit_calls[] = {
    {fit_calls_width, 0, {}, {-1, 811}},
    {fit_calls_set_width, 2, {{fit_widget, 0}, {-1, 811}}, {-1, 0}},
    {fit_calls_height, 0, {}, {-1, 613}},
    {fit_calls_set_height, 2, {{fit_widget, 0}, {-1, 613}}, {-1, 0}},
};

// End of reference cases rhxhhnxmwg.
// Reference cases, generated: set kmrqmrvpsy, 4 cases. Do not edit by hand.
enum IntervalBuffer : int8_t { interval_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IntervalRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IntervalCase {
    IntervalRef self{};
    int32_t requested{};
    int32_t widget_period{};
    int32_t result{};
    /// Index into interval_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr IntervalCase interval_cases[] = {
    {{interval_widget, 0}, -1, -19, -19, 0, 0},
    {{interval_widget, 0}, 0, -19, -19, 0, 0},
    {{interval_widget, 0}, 1, -19, -19, 0, 4},
    {{interval_widget, 0}, 2147483647, -19, -19, 4, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct IntervalChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr IntervalChange interval_changes[] = {
    {interval_widget, 121, 0x01},
    {interval_widget, 122, 0x00},
    {interval_widget, 123, 0x00},
    {interval_widget, 124, 0x00},
    {interval_widget, 121, 0xff},
    {interval_widget, 124, 0x7f},
};

// End of reference cases kmrqmrvpsy.
// Reference cases, generated: set yqytgznnms, 1 case. Do not edit by hand.
enum MakeButtonBuffer : int8_t { make_button_widget, make_button_fill };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeButtonRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MakeButtonCase {
    MakeButtonRef self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    uint8_t widget_pressed{};
    MakeButtonRef result{};
    /// Index into make_button_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_button_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MakeButtonCase make_button_cases[] = {
    {{make_button_widget, 0}, -7, 123, 4, 1, 1u, {make_button_widget, 0}, 0, 17, 0, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeButtonChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MakeButtonChange make_button_changes[] = {
    {make_button_widget, 0, 0x10},
    {make_button_widget, 1, 0xdc},
    {make_button_widget, 2, 0xc9},
    {make_button_widget, 60, 0x02},
    {make_button_widget, 64, 0x08},
    {make_button_widget, 121, 0x01},
    {make_button_widget, 122, 0x00},
    {make_button_widget, 123, 0x00},
    {make_button_widget, 124, 0x00},
    {make_button_widget, 125, 0x00},
    {make_button_widget, 129, 0x00},
    {make_button_widget, 133, 0x00},
    {make_button_widget, 169, 0x00},
    {make_button_fill, 0, 0xff},
    {make_button_fill, 1, 0xff},
    {make_button_fill, 2, 0xff},
    {make_button_fill, 3, 0xff},
};

enum MakeButtonCalled : uint8_t {
    make_button_calls_base,
    make_button_calls_resize,
    make_button_calls_allocate,
    make_button_calls_pictures,
    make_button_calls_delays,
    make_button_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MakeButtonCall {
    MakeButtonCalled called{};
    uint8_t argument_count{};
    MakeButtonRef arguments[4]{};
    MakeButtonRef result{};
};

inline constexpr MakeButtonCall make_button_calls[] = {
    {make_button_calls_base, 1, {{make_button_widget, 0}}, {make_button_widget, 0}},
    {make_button_calls_resize, 2, {{make_button_widget, 0}, {-1, 8}}, {-1, 0}},
    {make_button_calls_allocate, 1, {{-1, 4}}, {make_button_fill, 0}},
    {make_button_calls_pictures,
     4,
     {{make_button_widget, 137}, {-1, 0}, {-1, 8}, {-2, 0}},
     {-1, 0}},
    {make_button_calls_delays, 4, {{make_button_widget, 153}, {-1, 0}, {-1, 8}, {-2, 0}}, {-1, 0}},
    {make_button_calls_free, 1, {{make_button_fill, 0}}, {-1, 0}},
};

// End of reference cases yqytgznnms.
// Reference cases, generated: set kpmnnmwzhy, 1 case. Do not edit by hand.
enum MakeStaticBuffer : int8_t { make_static_widget, make_static_fill };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MakeStaticRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MakeStaticCase {
    MakeStaticRef self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    int32_t widget_index{};
    int32_t widget_last{};
    MakeStaticRef result{};
    /// Index into make_static_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into make_static_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MakeStaticCase make_static_cases[] = {
    {{make_static_widget, 0}, -7, 123, 4, 1, {make_static_widget, 0}, 0, 16, 0, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MakeStaticChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MakeStaticChange make_static_changes[] = {
    {make_static_widget, 0, 0x10},
    {make_static_widget, 1, 0x2d},
    {make_static_widget, 2, 0xdb},
    {make_static_widget, 60, 0x01},
    {make_static_widget, 64, 0x02},
    {make_static_widget, 121, 0x01},
    {make_static_widget, 122, 0x00},
    {make_static_widget, 123, 0x00},
    {make_static_widget, 124, 0x00},
    {make_static_widget, 125, 0x00},
    {make_static_widget, 129, 0x00},
    {make_static_widget, 133, 0x00},
    {make_static_fill, 0, 0xff},
    {make_static_fill, 1, 0xff},
    {make_static_fill, 2, 0xff},
    {make_static_fill, 3, 0xff},
};

enum MakeStaticCalled : uint8_t {
    make_static_calls_base,
    make_static_calls_resize,
    make_static_calls_allocate,
    make_static_calls_pictures,
    make_static_calls_delays,
    make_static_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MakeStaticCall {
    MakeStaticCalled called{};
    uint8_t argument_count{};
    MakeStaticRef arguments[4]{};
    MakeStaticRef result{};
};

inline constexpr MakeStaticCall make_static_calls[] = {
    {make_static_calls_base, 1, {{make_static_widget, 0}}, {make_static_widget, 0}},
    {make_static_calls_resize, 2, {{make_static_widget, 0}, {-1, 2}}, {-1, 0}},
    {make_static_calls_allocate, 1, {{-1, 4}}, {make_static_fill, 0}},
    {make_static_calls_pictures,
     4,
     {{make_static_widget, 137}, {-1, 0}, {-1, 2}, {-2, 0}},
     {-1, 0}},
    {make_static_calls_delays, 4, {{make_static_widget, 153}, {-1, 0}, {-1, 2}, {-2, 0}}, {-1, 0}},
    {make_static_calls_free, 1, {{make_static_fill, 0}}, {-1, 0}},
};

// End of reference cases kpmnnmwzhy.
// Reference cases, generated: set rpkjtsswvv, 4 cases. Do not edit by hand.
enum NamesBuffer : int8_t { names_widget, names_file, names_sequence };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NamesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NamesCase {
    NamesRef self{};
    NamesRef filename{};
    NamesRef seq{};
    int32_t index{};
    int32_t options{};
    int32_t widget_count{};
    uint8_t result{};
    /// Index into names_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NamesCase names_cases[] = {
    {{names_widget, 0}, {names_file, 0}, {names_sequence, 0}, 3, 15, 3, 0u, 0, 3},
    {{names_widget, 0}, {names_file, 0}, {names_sequence, 0}, 3, 15, 0, 0u, 3, 0},
    {{names_widget, 0}, {names_file, 0}, {names_sequence, 0}, 3, 15, 1, 0u, 3, 1},
    {{names_widget, 0}, {names_file, 0}, {names_sequence, 0}, 3, 15, 10, 0u, 4, 10},
};

enum NamesCalled : uint8_t { names_calls_replace };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NamesCall {
    NamesCalled called{};
    uint8_t argument_count{};
    NamesRef arguments[6]{};
    NamesRef result{};
};

inline constexpr NamesCall names_calls[] = {
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 0}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 1}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 2}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 0}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 0}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 1}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 2}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 3}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 4}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 5}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 6}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 7}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 8}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
    {names_calls_replace,
     6,
     {{names_widget, 0}, {-1, 9}, {names_file, 0}, {-2, 0}, {-1, 15}, {-1, 1}},
     {-1, 0}},
};

// End of reference cases rpkjtsswvv.
// Reference cases, generated: set npqpmqjymv, 8 cases. Do not edit by hand.
enum ReplaceBuffer : int8_t {
    replace_widget,
    replace_rows,
    replace_pics,
    replace_delays,
    replace_file,
    replace_sequence
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReplaceCase {
    ReplaceRef self{};
    int32_t slot{};
    ReplaceRef filename{};
    ReplaceRef seq{};
    int32_t options{};
    int32_t flags{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    ReplaceRef widget_start{};
    ReplaceRef widget_end{};
    ReplaceRef widget_delays{};
    ReplaceRef widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    ReplaceRef rows_first{};
    ReplaceRef rows_limit{};
    ReplaceRef rows_next{};
    ReplaceRef rows_stop{};
    ReplaceRef rows_cap{};
    ReplaceRef rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    /// Index into replace_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReplaceCase replace_cases[] = {
    {{replace_widget, 0},
     1,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     0,
     11,
     0,
     6},
    {{replace_widget, 0},
     0,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     11,
     9,
     6,
     3},
    {{replace_widget, 0},
     1,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     20,
     5,
     9,
     3},
    {{replace_widget, 0},
     -1,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     25,
     0,
     12,
     0},
    {{replace_widget, 0},
     2,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     3,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     25,
     0,
     12,
     0},
    {{replace_widget, 0},
     1,
     {replace_file, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     1,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     25,
     0,
     12,
     0},
    {{replace_widget, 0},
     0,
     {-1, 0},
     {replace_sequence, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     25,
     0,
     12,
     0},
    {{replace_widget, 0},
     1,
     {replace_file, 0},
     {-1, 0},
     71,
     9876,
     0,
     2,
     0,
     0,
     {replace_rows, 0},
     {replace_rows, 32},
     {replace_delays, 0},
     {-1, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {replace_pics, 0},
     {replace_pics, 8},
     {replace_pics, 8},
     {replace_pics, 16},
     {replace_pics, 8},
     {replace_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     25,
     0,
     12,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReplaceChange replace_changes[] = {
    {replace_rows, 24, 0x14},  {replace_pics, 8, 0x3d},   {replace_pics, 12, 0x3e},
    {replace_pics, 13, 0x00},  {replace_pics, 14, 0x00},  {replace_pics, 15, 0x00},
    {replace_pics, 16, 0x3f},  {replace_delays, 4, 0x94}, {replace_delays, 5, 0x26},
    {replace_delays, 6, 0x00}, {replace_delays, 7, 0x00}, {replace_rows, 8, 0x04},
    {replace_pics, 0, 0xff},   {replace_pics, 1, 0xff},   {replace_pics, 2, 0xff},
    {replace_pics, 3, 0xff},   {replace_delays, 0, 0x94}, {replace_delays, 1, 0x26},
    {replace_delays, 2, 0x00}, {replace_delays, 3, 0x00}, {replace_rows, 24, 0x08},
    {replace_delays, 4, 0x94}, {replace_delays, 5, 0x26}, {replace_delays, 6, 0x00},
    {replace_delays, 7, 0x00},
};

enum ReplaceCalled : uint8_t { replace_calls_release, replace_calls_count, replace_calls_frame };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceCall {
    ReplaceCalled called{};
    uint8_t argument_count{};
    ReplaceRef arguments[4]{};
    ReplaceRef result{};
};

inline constexpr ReplaceCall replace_calls[] = {
    {replace_calls_release, 1, {{-1, 12}}, {-1, 0}},
    {replace_calls_release, 1, {{-1, 4294967294}}, {-1, 0}},
    {replace_calls_count, 3, {{replace_file, 0}, {replace_sequence, 0}, {-1, 0}}, {-1, 3}},
    {replace_calls_frame,
     4,
     {{replace_file, 0}, {replace_sequence, 0}, {-1, 0}, {-1, 71}},
     {-1, 61}},
    {replace_calls_frame,
     4,
     {{replace_file, 0}, {replace_sequence, 0}, {-1, 1}, {-1, 71}},
     {-1, 62}},
    {replace_calls_frame,
     4,
     {{replace_file, 0}, {replace_sequence, 0}, {-1, 2}, {-1, 71}},
     {-1, 63}},
    {replace_calls_release, 1, {{-1, 65}}, {-1, 0}},
    {replace_calls_release, 1, {{-1, 87}}, {-1, 0}},
    {replace_calls_count, 3, {{replace_file, 0}, {replace_sequence, 0}, {-1, 0}}, {-1, 0}},
    {replace_calls_release, 1, {{-1, 12}}, {-1, 0}},
    {replace_calls_release, 1, {{-1, 4294967294}}, {-1, 0}},
    {replace_calls_count, 3, {{replace_file, 0}, {replace_sequence, 0}, {-1, 0}}, {-1, 4294967295}},
};

// End of reference cases npqpmqjymv.
// Reference cases, generated: set qzwrxmtqxk, 9 cases. Do not edit by hand.
enum StaticDrawBuffer : int8_t {
    static_draw_widget,
    static_draw_rows,
    static_draw_pics,
    static_draw_delays,
    static_draw_texts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StaticDrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StaticDrawCase {
    StaticDrawRef self{};
    int32_t widget_state{};
    int32_t widget_count{};
    int32_t widget_frame{};
    int32_t widget_last{};
    StaticDrawRef widget_start{};
    StaticDrawRef widget_end{};
    StaticDrawRef widget_delays{};
    StaticDrawRef widget_texts{};
    uint8_t widget_focus{};
    int32_t widget_x{};
    int32_t widget_y{};
    int32_t widget_w{};
    int32_t widget_h{};
    int32_t widget_brush{};
    int32_t widget_font{};
    StaticDrawRef rows_first{};
    StaticDrawRef rows_limit{};
    StaticDrawRef rows_next{};
    StaticDrawRef rows_stop{};
    StaticDrawRef rows_cap{};
    StaticDrawRef rows_second_cap{};
    int32_t pics_ids[5]{};
    uint32_t delays_bits[2]{};
    int32_t texts_ids[2]{};
    uint8_t result{};
    /// Index into static_draw_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into static_draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr StaticDrawCase static_draw_cases[] = {
    {{static_draw_widget, 0},
     1,
     2,
     1,
     0,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     0,
     5,
     0,
     6},
    {{static_draw_widget, 0},
     1,
     2,
     1,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     0u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, -1},
     1u,
     5,
     0,
     6,
     4},
    {{static_draw_widget, 0},
     0,
     2,
     1,
     0,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     5,
     0,
     10,
     6},
    {{static_draw_widget, 0},
     0,
     2,
     1,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     5,
     5,
     16,
     2},
    {{static_draw_widget, 0},
     1,
     2,
     2,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     10,
     1,
     18,
     6},
    {{static_draw_widget, 0},
     1,
     2,
     -1,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 0, -2, 0},
     {4275878552u, 4294963199u},
     {101, 0},
     1u,
     11,
     4,
     24,
     6},
    {{static_draw_widget, 0},
     1,
     2,
     1,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 16},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     30,
     0},
    {{static_draw_widget, 0},
     0,
     2,
     1,
     0,
     {-1, 0},
     {-1, 0},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, 12, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     30,
     0},
    {{static_draw_widget, 0},
     1,
     2,
     0,
     1,
     {static_draw_rows, 0},
     {static_draw_rows, 32},
     {static_draw_delays, 0},
     {static_draw_texts, 0},
     1u,
     -7,
     11,
     55,
     19,
     73,
     44,
     {static_draw_pics, 0},
     {static_draw_pics, 8},
     {static_draw_pics, 8},
     {static_draw_pics, 16},
     {static_draw_pics, 8},
     {static_draw_pics, 20},
     {65, 87, -1, -2, 0},
     {4275878552u, 4294963199u},
     {101, 17},
     1u,
     15,
     0,
     30,
     6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StaticDrawChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StaticDrawChange static_draw_changes[] = {
    {static_draw_widget, 129, 0x00},
    {static_draw_widget, 133, 0x01},
    {static_draw_delays, 5, 0x0f},
    {static_draw_delays, 6, 0x00},
    {static_draw_delays, 7, 0x00},
    {static_draw_widget, 129, 0x00},
    {static_draw_widget, 133, 0x00},
    {static_draw_delays, 1, 0x0a},
    {static_draw_delays, 2, 0x00},
    {static_draw_delays, 3, 0x00},
    {static_draw_widget, 129, 0x00},
    {static_draw_widget, 129, 0x00},
    {static_draw_widget, 130, 0x00},
    {static_draw_widget, 131, 0x00},
    {static_draw_widget, 132, 0x00},
};

enum StaticDrawCalled : uint8_t {
    static_draw_calls_shown,
    static_draw_calls_brush,
    static_draw_calls_image,
    static_draw_calls_text,
    static_draw_calls_focus,
    static_draw_calls_children,
    static_draw_calls_plain
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct StaticDrawCall {
    StaticDrawCalled called{};
    uint8_t argument_count{};
    StaticDrawRef arguments[6]{};
    StaticDrawRef result{};
};

inline constexpr StaticDrawCall static_draw_calls[] = {
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 12}},
     {-1, 0}},
    {static_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {static_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_brush,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 73}},
     {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 87}},
     {-1, 0}},
    {static_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 101}},
     {-1, 0}},
    {static_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 12}},
     {-1, 0}},
    {static_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {static_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_image,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 0}},
     {-1, 0}},
    {static_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 0}},
     {-1, 0}},
    {static_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_shown, 1, {{static_draw_widget, 0}}, {-1, 1}},
    {static_draw_calls_brush,
     5,
     {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 73}},
     {-1, 0}},
    {static_draw_calls_text,
     6,
     {{-1, 44}, {-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}, {-1, 17}},
     {-1, 0}},
    {static_draw_calls_focus, 4, {{-1, 4294967289}, {-1, 11}, {-1, 55}, {-1, 19}}, {-1, 0}},
    {static_draw_calls_children, 1, {{static_draw_widget, 0}}, {-1, 0}},
    {static_draw_calls_plain, 1, {{static_draw_widget, 0}}, {-1, 1}},
};
// End of reference cases qzwrxmtqxk.

/// Applies all recorded edits to a copy so unchanged fields are checked too.
template <class T, class Case, class Change>
T edited(T before, const Case& c, const Change* changes, int buffer) {
    auto bytes = std::as_writable_bytes(std::span(&before, 1));
    for (const auto& change : std::span(changes + c.first_change, c.change_count)) {
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < bytes.size());
            bytes[change.offset] = static_cast<std::byte>(change.value);
        }
    }
    return before;
}

template <class T>
void same(const T& a, const T& b) {
    OA_CHECK(std::memcmp(&a, &b, sizeof(T)) == 0);
}

struct Argument {
    int buffer{};
    uint32_t value{};

    Argument(int32_t number) : buffer(-1), value(static_cast<uint32_t>(number)) {}

    Argument(int id, int64_t offset) : buffer(id), value(static_cast<uint32_t>(offset)) {}

    bool operator==(const Argument&) const = default;
};

struct Call {
    std::string_view name;
    std::vector<Argument> args;
    Argument result{0};
};

/// Replays the service results in order and checks the arguments at each step.
struct Trace {
    std::vector<Call> calls;
    size_t cursor{};
    std::span<const int32_t> ids{};
    const KingdomsWindow* target{};
    KingdomsUi ui{};
    KingdomsWindow source{};
    KingdomsWindow row{};
    KingdomsWindow player{};
    KingdomsWindow message{};
    KingdomsListBox list{};
    std::vector<std::string> sequences;
    int32_t state_slots{};
    int32_t flag_slots{};

    oa::boneyards::Desktop desktop{};
    oa::boneyards::ImageService images{};
    oa::boneyards::ColorService colors{};
    oa::boneyards::DrawService draw{};
    oa::boneyards::TextService texts{};
    oa::boneyards::Services previous{};

    Trace() {
        oa::boneyards::Services current{};
        current.desktop = &desktop;
        current.images = &images;
        current.colors = &colors;
        current.draw = &draw;
        current.texts = &texts;
        images.self = colors.self = draw.self = texts.self = this;
        previous = oa::boneyards::services_install(current);
    }

    ~Trace() { oa::boneyards::services_install(previous); }

    template <class Case, class Entry>
    void read(const Case& c, const Entry* entries, std::initializer_list<std::string_view> names) {
        for (const auto& e : std::span(entries + c.first_call, c.call_count)) {
            const auto name = names.begin()[e.called];
            if constexpr (std::extent_v<decltype(e.arguments)> >= 3) {
                if (name == "pictures") {
                    state_slots = static_cast<int32_t>(e.arguments[2].offset);
                    continue;
                } else if (name == "delays") {
                    flag_slots = static_cast<int32_t>(e.arguments[2].offset);
                    continue;
                }
            }
            // The two dimension queries read the installed desktop directly.
            if (name == "width") {
                desktop.width = static_cast<int32_t>(e.result.offset);
                continue;
            }
            if (name == "height") {
                desktop.height = static_cast<int32_t>(e.result.offset);
                continue;
            }
            if (!name.empty()) {
                Call call{name, {}, Argument(e.result.buffer, e.result.offset)};
                for (const auto& arg : std::span(e.arguments, e.argument_count)) {
                    call.args.emplace_back(arg.buffer, arg.offset);
                }
                calls.push_back(call);
            }
        }
    }

    Argument next(std::string_view name, std::initializer_list<Argument> args = {}) {
        OA_CHECK(cursor < calls.size());
        if (cursor >= calls.size())
            return 0;
        const auto& e = calls[cursor++];
        OA_CHECK(e.name == name);
        OA_CHECK(std::ranges::equal(args, e.args));
        return e.result;
    }

    Argument object(const KingdomsWindow& w) const {
        if (&w == target)
            return {0, 0};
        if (&w == &source)
            return {copy_static_source, 0};
        if (&w == &row)
            return {chat_row, 0};
        if (&w == &player)
            return {chat_player, 0};
        if (&w == &message)
            return {chat_message, 0};
        OA_CHECK(&w == &list.window);
        return {chat_listbox, 0};
    }
};

Trace& trace(void* context) {
    return *static_cast<Trace*>(context);
}

AnimHooks window_hooks(Trace& t) {
    AnimHooks h{};
    h.context = &t;
    h.shown = [](void* p, const KingdomsWindow& w) {
        return trace(p).next("shown", {trace(p).object(w)}).value != 0;
    };
    t.colors.fill = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
        trace(p).next("brush", {x, y, w, height, id});
    };
    t.images.draw = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
        trace(p).next("image", {x, y, w, height, id});
    };
    t.texts.draw =
        [](void* p, int32_t font, int32_t x, int32_t y, int32_t w, int32_t height, int32_t id) {
            trace(p).next("text", {font, x, y, w, height, id});
        };
    t.draw.focus_frame = [](void* p, int32_t x, int32_t y, int32_t w, int32_t height) {
        trace(p).next("focus", {x, y, w, height});
    };
    h.children = [](void* p, KingdomsWindow& w) {
        trace(p).next("children", {trace(p).object(w)});
    };
    h.plain_draw = [](void* p, KingdomsWindow& w) {
        return trace(p).next("plain", {trace(p).object(w)}).value != 0;
    };
    h.background = [](void* p, KingdomsWindow& w) {
        return static_cast<uint8_t>(trace(p).next("background", {trace(p).object(w)}).value);
    };
    h.set_width = [](void* p, KingdomsWindow& w, int32_t width) {
        trace(p).next("set_width", {trace(p).object(w), width});
        w.width = width;
    };
    h.set_height = [](void* p, KingdomsWindow& w, int32_t height) {
        trace(p).next("set_height", {trace(p).object(w), height});
        w.height = height;
    };
    h.handles = [](void* p, oa_ref32 base) { return trace(p).ids.subspan(base - 1); };
    t.images.release = [](void* p, int32_t id) { trace(p).next("release", {id}); };
    return h;
}

// Reference cases, generated: set rsqhvhwpgk, 8 cases. Do not edit by hand.
enum LabelTickBuffer : int8_t { label_tick_widget };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LabelTickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LabelTickCase {
    const char* name{};
    LabelTickRef self{};
    int32_t widget_period{};
    int32_t widget_elapsed{};
    /// Index into label_tick_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into label_tick_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LabelTickCase label_tick_cases[] = {
    {"0 of 5", {label_tick_widget, 0}, 5, 0, 0, 1, 0, 0},
    {"3 of 5", {label_tick_widget, 0}, 5, 3, 1, 1, 0, 0},
    {"4 of 5", {label_tick_widget, 0}, 5, 4, 2, 1, 0, 1},
    {"8 of 5", {label_tick_widget, 0}, 5, 8, 3, 1, 1, 1},
    {"0 of 1", {label_tick_widget, 0}, 1, 0, 4, 0, 2, 1},
    {"0 of 0", {label_tick_widget, 0}, 0, 0, 4, 0, 3, 1},
    {"1 of -1", {label_tick_widget, 0}, -1, 1, 4, 1, 4, 1},
    {"2147483647 of 5", {label_tick_widget, 0}, 5, 2147483647, 5, 4, 5, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LabelTickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LabelTickChange label_tick_changes[] = {
    {label_tick_widget, 125, 0x01},
    {label_tick_widget, 125, 0x04},
    {label_tick_widget, 125, 0x00},
    {label_tick_widget, 125, 0x00},
    {label_tick_widget, 125, 0x00},
    {label_tick_widget, 125, 0x00},
    {label_tick_widget, 126, 0x00},
    {label_tick_widget, 127, 0x00},
    {label_tick_widget, 128, 0x80},
};

enum LabelTickCalled : uint8_t { label_tick_calls_advance };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LabelTickCall {
    LabelTickCalled called{};
    uint8_t argument_count{};
    LabelTickRef arguments[1]{};
    LabelTickRef result{};
};

inline constexpr LabelTickCall label_tick_calls[] = {
    {label_tick_calls_advance, 1, {{label_tick_widget, 0}}, {-1, 0}},
    {label_tick_calls_advance, 1, {{label_tick_widget, 0}}, {-1, 0}},
    {label_tick_calls_advance, 1, {{label_tick_widget, 0}}, {-1, 0}},
    {label_tick_calls_advance, 1, {{label_tick_widget, 0}}, {-1, 0}},
    {label_tick_calls_advance, 1, {{label_tick_widget, 0}}, {-1, 0}},
};
// End of reference cases rsqhvhwpgk.

// Reference cases, generated: set yrsnywngvp, 9 cases. Do not edit by hand.
enum LabelAdvanceBuffer : int8_t {
    label_advance_widget,
    label_advance_owner,
    label_advance_table,
    label_advance_rows,
    label_advance_bits,
    label_advance_frames
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LabelAdvanceRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LabelAdvanceCase {
    const char* name{};
    LabelAdvanceRef self{};
    LabelAdvanceRef widget_parent{};
    int32_t widget_state{};
    int32_t widget_period{};
    int32_t widget_frame{};
    LabelAdvanceRef widget_lists{};
    LabelAdvanceRef widget_flags{};
    LabelAdvanceRef owner_methods{};
    LabelAdvanceRef table_handler{};
    LabelAdvanceRef rows_first{};
    LabelAdvanceRef rows_end{};
    LabelAdvanceRef rows_other{};
    LabelAdvanceRef rows_limit{};
    uint32_t bits_play{};
    int32_t frames_a{};
    int32_t frames_b{};
    int32_t frames_c{};
    int32_t frames_d{};
    int32_t frames_e{};
    int32_t frames_f{};
    /// Index into label_advance_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into label_advance_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LabelAdvanceCase label_advance_cases[] = {
    {"first",
     {label_advance_widget, 0},
     {-1, 0},
     0,
     5,
     0,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     0u,
     -1,
     38,
     34,
     92,
     21,
     69,
     0,
     2,
     0,
     5},
    {"last",
     {label_advance_widget, 0},
     {label_advance_owner, 0},
     0,
     5,
     1,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     1u,
     -1,
     38,
     34,
     92,
     21,
     69,
     2,
     2,
     5,
     5},
    {"wrap",
     {label_advance_widget, 0},
     {-1, 0},
     0,
     5,
     2,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     1u,
     -1,
     38,
     34,
     92,
     21,
     69,
     4,
     2,
     10,
     5},
    {"repeat",
     {label_advance_widget, 0},
     {label_advance_owner, 0},
     0,
     5,
     2,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     9u,
     -1,
     38,
     34,
     92,
     21,
     69,
     6,
     2,
     15,
     6},
    {"stop",
     {label_advance_widget, 0},
     {-1, 0},
     0,
     5,
     2,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     8u,
     -1,
     38,
     34,
     92,
     21,
     69,
     8,
     2,
     21,
     5},
    {"notify",
     {label_advance_widget, 0},
     {label_advance_owner, 0},
     0,
     5,
     2,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     0u,
     -1,
     38,
     34,
     92,
     21,
     69,
     10,
     2,
     26,
     6},
    {"again",
     {label_advance_widget, 0},
     {label_advance_owner, 0},
     0,
     5,
     3,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     4096u,
     -1,
     38,
     34,
     92,
     21,
     69,
     12,
     2,
     32,
     6},
    {"switch",
     {label_advance_widget, 0},
     {label_advance_owner, 0},
     0,
     5,
     2,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     1u,
     -1,
     38,
     34,
     92,
     21,
     69,
     14,
     3,
     38,
     6},
    {"missing",
     {label_advance_widget, 0},
     {-1, 0},
     0,
     5,
     -1,
     {label_advance_rows, 0},
     {label_advance_bits, 0},
     {label_advance_table, 0},
     {-1, 12852496},
     {label_advance_frames, 0},
     {label_advance_frames, 12},
     {label_advance_frames, 12},
     {-1, 939529496},
     1u,
     -1,
     38,
     34,
     92,
     21,
     69,
     17,
     5,
     44,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LabelAdvanceChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LabelAdvanceChange label_advance_changes[] = {
    {label_advance_widget, 121, 0x0a}, {label_advance_widget, 129, 0x01},
    {label_advance_widget, 121, 0x0a}, {label_advance_widget, 129, 0x02},
    {label_advance_widget, 121, 0x0a}, {label_advance_widget, 129, 0x00},
    {label_advance_widget, 121, 0x0a}, {label_advance_widget, 129, 0x00},
    {label_advance_widget, 121, 0x0a}, {label_advance_bits, 1, 0x10},
    {label_advance_widget, 121, 0x0a}, {label_advance_bits, 1, 0x10},
    {label_advance_widget, 121, 0x0a}, {label_advance_widget, 129, 0x02},
    {label_advance_widget, 60, 0x01},  {label_advance_widget, 121, 0x0a},
    {label_advance_widget, 129, 0x00}, {label_advance_widget, 121, 0x0a},
    {label_advance_widget, 129, 0x00}, {label_advance_widget, 130, 0x00},
    {label_advance_widget, 131, 0x00}, {label_advance_widget, 132, 0x00},
};

enum LabelAdvanceCalled : uint8_t {
    label_advance_calls_notice,
    label_advance_calls_owner,
    label_advance_calls_lock,
    label_advance_calls_delay,
    label_advance_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LabelAdvanceCall {
    LabelAdvanceCalled called{};
    uint8_t argument_count{};
    LabelAdvanceRef arguments[2]{};
    LabelAdvanceRef result{};
};

inline constexpr LabelAdvanceCall label_advance_calls[] = {
    {label_advance_calls_owner, 1, {{label_advance_frames, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 38}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_frames, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 34}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{-1, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 4294967295}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_notice, 2, {{label_advance_owner, 0}, {-2, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 4294967295}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{-1, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 34}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_notice, 2, {{label_advance_owner, 0}, {-2, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 34}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_notice, 2, {{label_advance_owner, 0}, {-2, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 34}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_notice, 2, {{label_advance_owner, 0}, {-2, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 92}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
    {label_advance_calls_owner, 1, {{label_advance_frames, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_lock, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_delay, 2, {{label_advance_owner, 0}, {-1, 4294967295}}, {-1, 10}},
    {label_advance_calls_owner, 1, {{label_advance_owner, 0}}, {label_advance_owner, 0}},
    {label_advance_calls_unlock, 1, {{label_advance_owner, 0}}, {-1, 0}},
};
// End of reference cases yrsnywngvp.

struct LabelClock {
    KingdomsUi ui{};
    bool locked{};
    bool switch_state{};
    int notifications{};
    int reads{};
    int32_t image{};
    uint32_t delay{};

    AnimHooks hooks() {
        AnimHooks h{};
        h.context = this;
        h.acquire = [](void* p) -> const KingdomsUi& {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(!playback.locked);
            playback.locked = true;
            return playback.ui;
        };
        h.unlock = [](void* p) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(playback.locked);
            playback.locked = false;
        };
        h.frame_delay = [](void* p, oa_ref32 images, int32_t id) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(playback.locked && images == playback.ui.image_handler);
            ++playback.reads;
            playback.image = id;
            return playback.delay;
        };
        h.notify_parent = [](void* p, KingdomsWindow& label, int32_t code) {
            auto& playback = *static_cast<LabelClock*>(p);
            OA_CHECK(!playback.locked && playback.reads == 0);
            OA_CHECK(label.parent && code == 200);
            ++playback.notifications;
            if (playback.switch_state) {
                label.state_index = 1;
            }
        };
        return h;
    }
};

void check_playback() {
    std::array<AnimRange, 2> rows{};
    std::array<uint32_t, 2> flags{};
    std::array<int32_t, 6> ids{};
    AnimBuffer<int32_t> pictures[] = {{64, std::span(ids).first(3)}, {76, std::span(ids).last(3)}};
    for (size_t i = 0; i < rows.size(); ++i) {
        rows[i].begin = pictures[i].base;
        rows[i].end = rows[i].begin + 12;
    }
    AnimStore store{{8, rows}, {48, flags}, pictures};
    for (const auto& c : label_tick_cases) {
        AnimStatic label{};
        LabelClock playback{};
        label.animation.interval = c.widget_period;
        label.animation.elapsed = c.widget_elapsed;
        const auto expected = edited(label, c, label_tick_changes, label_tick_widget);
        label.pulse(store, playback.hooks());
        OA_CHECK(label.animation.elapsed == expected.animation.elapsed);
        int advances = 0;
        for (const auto& call : std::span(label_tick_calls + c.first_call, c.call_count)) {
            if (call.called == label_tick_calls_advance &&
                call.arguments[0].buffer == c.self.buffer &&
                call.arguments[0].offset == c.self.offset) {
                ++advances;
            }
        }
        OA_CHECK(playback.reads == advances);
        OA_CHECK(label.animation.frame == advances);
        OA_CHECK(!playback.locked);
    }
    for (const auto& c : label_advance_cases) {
        AnimStatic label{};
        auto& a = label.animation;
        a.window.state_index = c.widget_state;
        a.window.parent = c.widget_parent.buffer == label_advance_owner ? 1 : 0;
        a.interval = c.widget_period;
        a.frame = c.widget_frame;
        flags = {c.bits_play, 0};
        ids = {c.frames_a, c.frames_b, c.frames_c, c.frames_d, c.frames_e, c.frames_f};
        const auto expected = edited(label, c, label_advance_changes, label_advance_widget);
        const auto expected_flags = edited(flags, c, label_advance_changes, label_advance_bits);
        LabelClock playback{};
        playback.ui.image_handler = 42;
        playback.switch_state = std::string_view(c.name) == "switch";
        int notices = 0;
        int32_t image = 0;
        for (const auto& call : std::span(label_advance_calls + c.first_call, c.call_count)) {
            if (call.called == label_advance_calls_notice) {
                ++notices;
            } else if (call.called == label_advance_calls_delay) {
                image = static_cast<int32_t>(call.arguments[1].offset);
                playback.delay = static_cast<uint32_t>(call.result.offset);
            }
        }
        label.gui_advance_button_notify(store, playback.hooks());
        OA_CHECK(playback.notifications == notices);
        OA_CHECK(playback.reads == 1 && playback.image == image && !playback.locked);
        same(label, expected);
        same(flags, expected_flags);
    }
}

void check_simple() {
    for (const auto& c : interval_cases) {
        AnimStatic label{};
        label.animation.interval = c.widget_period;
        auto expected = edited(label, c, interval_changes, interval_widget);
        OA_CHECK(label.set_interval(c.requested) == c.result);
        same(label, expected);
    }
    const char* labels[] = {"AnimStatic", "animStatic", "AnimStatic1", nullptr};
    size_t index = 0;
    for (const auto& c : class_name_cases) {
        OA_CHECK(static_cast<int>(AnimStatic::class_name_is(labels[index++])) == c.result);
    }
    for (const auto& c : captions_cases) {
        AnimButton button{};
        Trace t{};
        t.target = &button.animation.window;
        t.read(c, captions_calls, {"caption"});
        auto h = window_hooks(t);
        h.state_text =
            [](void* p, KingdomsWindow& w, int32_t state, const char* text, int32_t style) {
                OA_CHECK(std::string_view(text) == "Ready");
                trace(p).next("caption", {trace(p).object(w), state, {captions_label, 0}, style});
            };
        gui_init_control_slots(button, "Ready", c.style, h);
        OA_CHECK(t.cursor == t.calls.size());
    }
    for (const auto& c : fit_cases) {
        Trace t{};
        KingdomsWindow w{};
        t.target = &w;
        t.read(c, fit_calls, {"width", "height", "set_width", "set_height"});
        OA_CHECK(static_cast<int>(fit_game_desktop(w, window_hooks(t))) == c.result);
        OA_CHECK(t.cursor == t.calls.size());
    }
    constexpr uint32_t counts[] = {1, 1, 2, 0, 0, 1};
    index = 0;
    for (const auto& c : backdrop_cases) {
        Trace t{};
        BackdropDialog dialog{};
        dialog.panel.filled = c.widget_enabled;
        dialog.brush = c.widget_brush;
        t.target = &dialog.panel.window;
        t.read(c, backdrop_calls, {"shown", "brush", "background", "width", "height"});
        auto remaining = counts[index++];
        const auto expected = c.remaining_written ? c.remaining_after : remaining;
        OA_CHECK(draw_dialog_backdrop(dialog, remaining, window_hooks(t)) == c.result);
        OA_CHECK(remaining == expected);
        OA_CHECK(t.cursor == t.calls.size());
    }
}

/// Uses distinct ranges for the two states so a wrong row or frame is visible.
struct Playback {
    std::array<AnimRange, 2> rows{};
    std::array<int32_t, 5> pictures{};
    std::array<uint32_t, 2> flags{};
    AnimBuffer<int32_t> buffers[2]{};

    template <class Case>
    AnimStore setup(Animation& a, const Case& c) {
        auto& w = a.window;
        w.left = c.widget_x;
        w.top = c.widget_y;
        w.width = c.widget_w;
        w.height = c.widget_h;
        w.brush_id = c.widget_brush;
        w.font_id = c.widget_font;
        w.text_begin = 1;
        w.active = c.widget_focus;
        w.state_index = c.widget_state;
        w.state_count = c.widget_count;
        a.frame = c.widget_frame;
        a.last_state = c.widget_last;
        if (c.widget_start.buffer >= 0) {
            a.sequences.begin = 256;
            a.sequences.end = 256 + static_cast<uint32_t>(c.widget_end.offset);
            a.flags.begin = 512;
            rows[0].begin = 768;
            rows[0].end = 768 + static_cast<uint32_t>(c.rows_limit.offset);
            rows[0].capacity = 768 + static_cast<uint32_t>(c.rows_cap.offset);
            rows[1].begin = 768 + static_cast<uint32_t>(c.rows_next.offset);
            rows[1].end = 768 + static_cast<uint32_t>(c.rows_stop.offset);
            rows[1].capacity = 768 + static_cast<uint32_t>(c.rows_second_cap.offset);
        }
        std::ranges::copy(c.pics_ids, pictures.begin());
        std::ranges::copy(c.delays_bits, flags.begin());
        buffers[0] = {rows[0].begin, std::span(pictures).first(2)};
        buffers[1] = {rows[1].begin, std::span(pictures).subspan(2)};
        return {{256, rows}, {512, flags}, buffers};
    }
};

template <class Widget, class Case, class Entry, class Change>
void check_draw(const Case& c, const Entry* calls, const Change* changes) {
    Trace t{};
    Widget widget{};
    Playback data{};
    auto store = data.setup(widget.animation, c);
    t.ids = c.texts_ids;
    t.target = &widget.animation.window;
    t.read(c, calls, {"shown", "brush", "image", "text", "focus", "children", "plain"});
    const auto expected = edited(widget, c, changes, c.self.buffer);
    const auto expected_flags = edited(data.flags, c, changes, c.widget_delays.buffer);
    OA_CHECK(static_cast<int>(widget.draw(store, window_hooks(t))) == c.result);
    same(widget, expected);
    same(data.flags, expected_flags);
    OA_CHECK(t.cursor == t.calls.size());
}

void check_sequences() {
    for (const auto& c : replace_cases) {
        Trace t{};
        AnimStatic label{};
        Playback data{};
        auto store = data.setup(label.animation, c);
        const auto expected = edited(data.rows, c, replace_changes, replace_rows);
        const auto flags = edited(data.flags, c, replace_changes, replace_delays);
        const auto pictures = edited(data.pictures, c, replace_changes, replace_pics);
        t.read(c, replace_calls, {"release", "count", "frame"});
        window_hooks(t);
        t.images.frame_count = [](void* p, const char* file, const char* seq, int32_t flags) {
            OA_CHECK(std::string_view(file) == "a.gaf" && std::string_view(seq) == "idle");
            return static_cast<int32_t>(
                trace(p).next("count", {{replace_file, 0}, {replace_sequence, 0}, flags}).value
            );
        };
        t.images.load = [](void* p, const char* file, const char* seq, int32_t i, int32_t options) {
            OA_CHECK(std::string_view(file) == "a.gaf" && std::string_view(seq) == "idle");
            return static_cast<int32_t>(
                trace(p).next("frame", {{replace_file, 0}, {replace_sequence, 0}, i, options}).value
            );
        };
        label.set_state_frames(
            c.slot,
            c.filename.buffer < 0 ? nullptr : "a.gaf",
            c.seq.buffer < 0 ? nullptr : "idle",
            c.options,
            c.flags,
            store
        );
        const auto check_replacement = [&] {
            same(data.rows, expected);
            same(data.pictures, pictures);
            same(data.flags, flags);
        };
        check_replacement();
        if (std::ranges::any_of(t.calls, [](const Call& call) {
                return call.name == "count" && call.result.value == 0;
            })) {
            // With no image service, the same sequence has no frames.
            store = data.setup(label.animation, c);
            oa::boneyards::services_install({});
            label.set_state_frames(c.slot, "a.gaf", "idle", c.options, c.flags, store);
            check_replacement();
        }
        OA_CHECK(t.cursor == t.calls.size());
    }
    for (const auto& c : destroy_cases) {
        Trace t{};
        AnimStatic label{};
        Playback data{};
        auto store = data.setup(label.animation, c);
        auto expected = edited(label, c, destroy_changes, destroy_widget);
        auto expected_rows = edited(data.rows, c, destroy_changes, destroy_rows);
        t.target = &label.animation.window;
        t.read(c, destroy_calls, {"release", "", "destroy_base"});
        auto h = window_hooks(t);
        h.static_calls = 17;
        h.release_window = [](void* p, KingdomsWindow& w) {
            OA_CHECK(w.calls == 17);
            trace(p).next("destroy_base", {trace(p).object(w)});
        };
        label.destroy(store, h);
        OA_CHECK(t.cursor == t.calls.size());
        expected.animation.window.calls = 17;
        same(label, expected);
        same(data.rows, expected_rows);
    }
}

struct Slots {
    AnimRange rows[10]{};
    uint32_t flags[10]{};
    int32_t ids[10]{};
    AnimBuffer<int32_t> buffers[10]{};

    AnimStore storage(size_t size) {
        for (uint32_t i = 0; i < 10; ++i) {
            buffers[i] = {1024 + i * 4, std::span(ids + i, 1)};
            flags[i] = 75;
            ids[i] = 43;
        }
        return {
            {256, std::span(rows, size)}, {512, std::span(flags, size)}, std::span(buffers, size)
        };
    }
};

#ifndef _WIN32
/// Checks the widget host's failure contract without stopping the test runner.
template <class F>
void expect_stop(const char* diagnostic, F run) {
    int fds[2]{};
    if (pipe(fds) != 0) {
        OA_CHECK(false);
        return;
    }
    std::fflush(nullptr);
    const auto child = fork();
    if (child == 0) {
        close(fds[0]);
        dup2(fds[1], STDERR_FILENO);
        close(fds[1]);
        run();
        _exit(0);
    }
    close(fds[1]);
    char buffer[128]{};
    const auto length = read(fds[0], buffer, sizeof buffer - 1);
    close(fds[0]);
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        OA_CHECK(length > 0 && std::string_view(buffer) == diagnostic);
    }
}

void check_limits() {
    expect_stop("not implemented: set_width\n", [] {
        KingdomsWindow window{};
        fit_game_desktop(window, {});
    });
    AnimHooks h{};
    h.static_init = [](void*, KingdomsWindow&) {};
    h.resize_states = [](void*, KingdomsWindow& w, int32_t count) { w.state_count = count; };
    Slots slots{};
    auto store = slots.storage(2);
    AnimStatic label{};
    expect_stop("animation states full\n", [&] { label.construct(slots.storage(1), h); });
    expect_stop("animation states full\n", [&] {
        store.sequences.base = 0;
        label.construct(store, h);
    });
    expect_stop("animation flags full\n", [&] {
        store.flags.base = UINT32_MAX - 7;
        label.construct(store, h);
    });
    expect_stop("animation picture lists full\n", [&] {
        store.pictures = store.pictures.first(1);
        label.construct(store, h);
    });
    store.flags.base = UINT32_MAX - 8;
    label.construct(store, h);
    OA_CHECK(label.animation.flags.end == UINT32_MAX);
    Trace t{};
    t.images.release = [](void*, int32_t) {};
    t.images.frame_count = [](void*, const char*, const char*, int32_t) { return 2; };
    t.images.load = [](void*, const char*, const char*, int32_t, int32_t) { return 3; };
    expect_stop("animation pictures full\n", [&] {
        label.set_state_frames(0, "a", "b", 0, 1, store);
    });
    expect_stop("animation sequence name full\n", [&] {
        label.set_frames({std::string(255, 'a'), "b"}, store);
    });
    expect_stop("animation sequence name full\n", [&] {
        label.animation.window.state_count = 0;
        label.set_frames({std::string(256, 'a'), "b"}, store);
    });
}
#endif

void check_names() {
    const std::string files[] = {"foo.bar.gaf", "none", "dotless", std::string(254, 'z')};
    const std::string sequences[] = {
        "foo.bar0",
        "foo.bar1",
        "foo.bar2",
        "dotless0",
        std::string(254, 'z') + "0",
        std::string(254, 'z') + "1",
        std::string(254, 'z') + "2",
        std::string(254, 'z') + "3",
        std::string(254, 'z') + "4",
        std::string(254, 'z') + "5",
        std::string(254, 'z') + "6",
        std::string(254, 'z') + "7",
        std::string(254, 'z') + "8",
        std::string(254, 'z') + "9"
    };
    size_t index = 0;
    for (const auto& c : names_cases) {
        Trace t{};
        Slots slots{};
        auto store = slots.storage(10);
        AnimStatic label{};
        label.animation.window.state_count = c.widget_count;
        label.animation.sequences.begin = 256;
        label.animation.sequences.end = 416;
        for (size_t i = 0; i < 10; ++i) {
            slots.rows[i].begin = slots.buffers[i].base;
            slots.rows[i].end = slots.rows[i].begin;
            slots.rows[i].capacity = slots.rows[i].begin + 4;
        }
        window_hooks(t);
        t.images.frame_count = [](void* p, const char* file, const char* sequence, int32_t flags) {
            OA_CHECK(flags == 0);
            trace(p).sequences.emplace_back(file);
            trace(p).sequences.emplace_back(sequence);
            return 1;
        };
        t.images.load = [](void*, const char*, const char*, int32_t frame, int32_t options) {
            OA_CHECK(frame == 0);
            return options;
        };
        PictureInfo picture{files[index++], "unused", c.index, c.options};
        OA_CHECK(label.set_frames(picture, store) == c.result);
        OA_CHECK(t.sequences.size() == c.call_count * 2);
        for (uint32_t i = 0; i < c.call_count; ++i) {
            const auto& call = names_calls[c.first_call + i];
            const auto slot = static_cast<size_t>(call.arguments[1].offset);
            OA_CHECK(slots.ids[slot] == call.arguments[4].offset);
            OA_CHECK(slots.flags[slot] == call.arguments[5].offset);
            if (i * 2 + 1 < t.sequences.size()) {
                OA_CHECK(t.sequences[i * 2] == picture.file);
                OA_CHECK(t.sequences[i * 2 + 1] == sequences[c.first_call + i]);
            }
        }
    }
}

AnimHooks construction_hooks(Trace& t) {
    auto h = window_hooks(t);
    h.button_calls = 23;
    h.static_calls = 29;
    h.button_init = [](void* p, KingdomsWindow& w) {
        trace(p).next("button", {trace(p).object(w)});
        w.state_index = 2;
        w.state_count = 3;
    };
    h.static_init = [](void* p, KingdomsWindow& w) {
        trace(p).next("static", {trace(p).object(w)});
        w.state_index = 1;
        w.state_count = 2;
    };
    h.resize_states = [](void* p, KingdomsWindow& w, int32_t n) {
        trace(p).next("resize", {trace(p).object(w), n});
        w.state_count = n;
    };
    h.set_state = [](void* p, KingdomsWindow& w, int32_t state) {
        trace(p).next("set_state", {trace(p).object(w), state});
        w.state_index = state;
    };
    h.widget_type = [](void* p, KingdomsWindow& w) {
        trace(p).next("write", {{-2, 0}, trace(p).object(w)});
        return 4;
    };
    h.write_fields = [](void* p, KingdomsWindow& w, std::ostream& out) {
        OA_CHECK(&trace(p).source == &w);
        out << 42;
    };
    h.load_button = [](void* p, KingdomsWindow& w, std::istream& in) {
        trace(p).next("load", {trace(p).object(w), {-2, 0}});
        int version{};
        in >> version;
        OA_CHECK(version == 42);
    };
    h.focus = [](void* p, KingdomsWindow& w) { trace(p).next("focus", {trace(p).object(w)}); };
    h.set_name = [](void* p, KingdomsWindow& w, oa_ref32 id) {
        trace(p).next("name", {trace(p).object(w), {static_cast<int>(id), 0}});
        w.name = id;
    };
    h.set_parent = [](void* p, KingdomsWindow& w, oa_ref32 parent) {
        trace(p).next("parent", {trace(p).object(w), {static_cast<int>(parent), 0}});
        w.parent = parent;
    };
    h.acquire = [](void* p) -> const KingdomsUi& {
        auto lock = trace(p).next("lock");
        trace(p).next("acquire", {lock});
        trace(p).ui.image_handler = 33;
        return trace(p).ui;
    };
    h.images.context = &t;
    h.images.copy_indexed_strings = [](void* p,
                                       oa_ref32 handler,
                                       int32_t id,
                                       oa_ref32& file,
                                       oa_ref32& sequence,
                                       uint32_t& index,
                                       uint32_t& options) {
        OA_CHECK(handler == 33);
        trace(p).next("info", {{copy_button_resources, 0}, id, {-2, 0}, {-2, 0}, {-2, 0}, {-2, 0}});
        file = copy_button_file;
        sequence = copy_button_sequence;
        index = 21;
        options = 23;
    };
    h.take_name = [](void*, oa_ref32 id) {
        OA_CHECK(id == copy_button_file || id == copy_button_sequence);
        return std::string(id == copy_button_file ? "ready.gaf" : "Rest");
    };
    h.button_frames = [](void* p, AnimButton& b, AnimStore store, const PictureInfo& info) {
        OA_CHECK(info.file == "ready.gaf" && info.sequence == "Rest");
        OA_CHECK(store.sequences.entries.size() == 8);
        trace(p).next(
            "set_frames",
            {trace(p).object(b.animation.window),
             {copy_button_file, 0},
             {copy_button_sequence, 0},
             info.index,
             info.options}
        );
    };
    t.images.release = [](void*, int32_t id) { OA_CHECK(id == -1); };
    t.images.frame_count = [](void* p, const char* file, const char* seq, int32_t flags) {
        OA_CHECK(std::string_view(file) == "ready.gaf");
        OA_CHECK(flags == 0);
        trace(p).sequences.emplace_back(seq);
        return 0;
    };
    h.label = [](void* p, const KingdomsUi& owner, int32_t id) {
        OA_CHECK(&owner == &trace(p).ui);
        trace(p).next("label", {{copy_button_resources, 0}, id, {-2, 0}});
        return std::string("Play");
    };
    h.state_text = [](void* p, KingdomsWindow& w, int32_t state, const char* text, int32_t style) {
        OA_CHECK(std::string_view(text) == "Play");
        trace(p).next("caption", {trace(p).object(w), state, {copy_button_title, 0}, style});
    };
    h.state_sound = [](void* p, KingdomsWindow& w, int32_t state, int32_t id) {
        trace(p).next("sound", {trace(p).object(w), state, id});
    };
    h.retain_sound = [](void* p, int32_t id) { trace(p).next("retain", {id}); };
    h.unlock = [](void* p) {
        OA_CHECK(trace(p).source.close == 1);
        auto lock = trace(p).next("lock");
        trace(p).next("unlock", {lock});
    };
    return h;
}

template <class Widget, class Case, class Change>
void check_construction(Trace& t, const Case& c, const Change* changes) {
    constexpr bool button = std::is_same_v<Widget, AnimButton>;
    constexpr bool copy = requires { c.original; };
    Widget widget{};
    auto& a = widget.animation;
    a.interval = c.widget_period;
    a.elapsed = c.widget_elapsed;
    a.frame = c.widget_index;
    a.last_state = c.widget_last;
    if constexpr (button)
        widget.pressed = c.widget_pressed;
    t.target = &a.window;
    auto& source = t.source;
    if constexpr (copy) {
        source.left = c.source_x;
        source.top = c.source_y;
        source.width = c.source_w;
        source.height = c.source_h;
        source.hittable = c.source_accept;
        source.active = c.source_active;
        source.name = c.source_label.buffer;
        source.parent = c.source_parent.buffer;
        source.state_count = c.source_count;
        source.frame_begin = 1 + static_cast<uint32_t>(c.source_frames.offset / 4);
        source.text_begin = 1 + static_cast<uint32_t>(c.source_texts.offset / 4);
        source.sound_begin = 1 + static_cast<uint32_t>(c.source_sounds.offset / 4);
        t.ids = c.handles_ids;
    }
    auto expected = edited(widget, c, changes, c.self.buffer);
    auto expected_source = edited(source, c, changes, copy_button_source);
    auto fill = edited(int32_t{}, c, changes, make_button_fill);
    const auto h = construction_hooks(t);
    Slots slots{};
    auto store = slots.storage(t.state_slots);
    if constexpr (!copy) {
        OA_CHECK(&widget.construct(store, h) == &widget);
    } else if constexpr (button) {
        OA_CHECK(&widget.construct(source, store, h) == &widget);
    } else {
        OA_CHECK(&gui_load_progress_widget(widget, source, store, h) == &widget);
        OA_CHECK(t.sequences.size() == static_cast<size_t>(c.source_count));
        constexpr std::string_view names[] = {"ready0", "ready1", "ready2"};
        OA_CHECK(std::ranges::equal(t.sequences, std::span(names, t.state_slots)));
        expected.animation.window.width = c.source_w;
        expected.animation.window.height = c.source_h;
        expected.animation.window.name = source.name;
    }
    if constexpr (copy)
        expected.animation.window.parent = source.parent;
    same(source, expected_source);
    OA_CHECK(t.cursor == t.calls.size());
    OA_CHECK(c.result.buffer == c.self.buffer);
    // The host supplies the dispatch slots and storage. Check each list separately.
    expected.animation.window.calls = button ? 23 : 29;
    expected.animation.sequences = {};
    expected.animation.flags = {};
    expected.animation.sequences.begin = 256;
    expected.animation.sequences.capacity = expected.animation.sequences.end =
        256 + t.state_slots * 16;
    expected.animation.flags.begin = 512;
    expected.animation.flags.capacity = expected.animation.flags.end = 512 + t.flag_slots * 4;
    same(widget, expected);
    for (int32_t i = 0; i < t.state_slots; ++i) {
        OA_CHECK(slots.ids[i] == fill);
        OA_CHECK(slots.flags[i] == (copy && !button ? 1u : 0u));
        OA_CHECK(slots.rows[i].begin == slots.buffers[i].base);
        OA_CHECK(slots.rows[i].end == slots.buffers[i].base + 4);
        OA_CHECK(slots.rows[i].capacity == slots.rows[i].end);
    }
    if (t.state_slots < 8) {
        OA_CHECK(slots.ids[t.state_slots] == 43);
        OA_CHECK(slots.flags[t.state_slots] == 75);
    }
}

void check_constructors() {
    for (const auto& c : make_static_cases) {
        Trace t{};
        t.read(c, make_static_calls, {"static", "resize", "", "pictures", "delays", ""});
        check_construction<AnimStatic>(t, c, make_static_changes);
    }
    for (const auto& c : make_button_cases) {
        Trace t{};
        t.read(c, make_button_calls, {"button", "resize", "", "pictures", "delays", ""});
        check_construction<AnimButton>(t, c, make_button_changes);
    }
    for (const auto& c : copy_static_cases) {
        Trace t{};
        t.read(c, copy_static_calls, {"static",    "resize",     "",       "pictures", "delays",
                                      "",          "set_state",  "parent", "lock",     "acquire",
                                      "info",      "",           "label",  "caption",  "unlock",
                                      "set_width", "set_height", "shown",  "focus",    "name"});
        check_construction<AnimStatic>(t, c, copy_static_changes);
    }
    for (const auto& c : copy_button_cases) {
        Trace t{};
        t.read(c, copy_button_calls, {"button", "resize",     "",       "pictures", "delays",
                                      "",       "set_state",  "parent", "lock",     "acquire",
                                      "info",   "set_frames", "label",  "caption",  "unlock",
                                      "",       "",           "write",  "",         "load",
                                      "sound",  "retain",     "",       ""});
        check_construction<AnimButton>(t, c, copy_button_changes);
    }
}

void check_chat() {
    for (const auto& c : chat_cases) {
        Trace t{};
        KingdomsWindow panel{};
        t.target = &panel;
        t.read(
            c, chat_calls, {"seek", "factory", "find", "caption", "set_width", "insert", "select"}
        );
        t.player.width = c.player_width;
        t.message.left = c.message_x;
        t.message.width = c.message_width;
        t.list.item_count = c.listbox_count;
        const auto message = edited(t.message, c, chat_changes, chat_message);
        const auto list = edited(t.list, c, chat_changes, chat_listbox);
        std::istringstream rows("row");
        rows.seekg(2);
        if (c.widget_status & 1)
            rows.setstate(std::ios::eofbit);
        if (c.widget_status & 2)
            rows.setstate(std::ios::failbit);
        if (c.widget_status & 4)
            rows.setstate(std::ios::badbit);
        auto h = window_hooks(t);
        h.read_row = [](void* p, std::istream& stream) -> KingdomsWindow& {
            auto& log = trace(p);
            if (stream.rdbuf()->sgetc() == 'r')
                log.next("seek", {{chat_stream, 0}, {-2, 0}, 0, 0, 1});
            log.next("factory", {{chat_widget, 284}, {-2, 0}});
            return log.row;
        };
        h.find =
            [](void* p, KingdomsWindow& w, const char* name, const char* type) -> KingdomsWindow* {
            auto& log = trace(p);
            auto result = log.next("find", {log.object(w), {-3, 0}, {-3, 0}});
            if (std::string_view(type) == "ListBox") {
                OA_CHECK(std::string_view(name) == "UserChat");
                return result.buffer == chat_listbox ? &log.list.window : nullptr;
            }
            OA_CHECK(std::string_view(type) == "Static");
            if (std::string_view(name) == "ChatPlayerName")
                return result.buffer == chat_player ? &log.player : nullptr;
            OA_CHECK(std::string_view(name) == "Message");
            return result.buffer == chat_message ? &log.message : nullptr;
        };
        h.caption = [](void* p, KingdomsWindow& w, const char* text, int32_t style) {
            const std::string_view value = text;
            OA_CHECK(value == "Name" || value == "Text" || value.empty());
            trace(p).next(
                "caption",
                {trace(p).object(w),
                 {value.empty()     ? -3
                  : value == "Name" ? chat_who
                                    : chat_what,
                  0},
                 style}
            );
        };
        h.insert = [](void* p, KingdomsListBox& list, KingdomsWindow& row) {
            trace(p).next("insert", {trace(p).object(list.window), trace(p).object(row)});
            ++list.item_count;
        };
        h.select = [](void* p, KingdomsListBox& list, int32_t index) {
            trace(p).next("select", {trace(p).object(list.window), index});
        };
        gui_bind_user_chat(
            panel,
            rows,
            c.author.buffer < 0 ? nullptr : "Name",
            c.content.buffer < 0 ? nullptr : "Text",
            c.span,
            h
        );
        OA_CHECK(t.cursor == t.calls.size());
        OA_CHECK(t.message.left == message.left);
        same(t.list, list);
    }
}
} // namespace

void check_anim_controls() {
    OA_CHECK(not_implemented_anim_controls().empty());
    check_playback();
    check_simple();
    for (const auto& c : button_draw_cases)
        check_draw<AnimButton>(c, button_draw_calls, button_draw_changes);
    for (const auto& c : static_draw_cases)
        check_draw<AnimStatic>(c, static_draw_calls, static_draw_changes);
    check_sequences();
    check_names();
    check_constructors();
    check_chat();
#ifndef _WIN32
    check_limits();
#endif
}
