// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The ticker's six routines against cases recorded from the program: drawing, closing, the
// click, queueing a line, saving an announcement and the pulse. Also how the stores grow.
#include "oa/kingdoms/ui/gui/text_ticker.hpp"

#include "oa/base/rand15.hpp"
#include "oa/boneyards/toolkit.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstring>
#include <span>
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
using namespace oa::kingdoms::ui::gui;
namespace bone = oa::boneyards;

// Reference cases, generated: set grvqttgtqp, 11 cases. Do not edit by hand.
enum ClickBuffer : int8_t {
    click_ticker,
    click_thread,
    click_message,
    click_line,
    click_newtext,
    click_newnode,
    click_queue,
    click_queue0,
    click_queue1,
    click_queue2,
    click_source,
    click_source0,
    click_source1,
    click_source2,
    click_global,
    click_global0,
    click_global1,
    click_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClickRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClickCase {
    const char* name{};
    ClickRef self{};
    uint32_t unused{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    uint8_t result{};
    /// Index into click_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into click_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ClickCase click_cases[] = {
    {"pick0", {click_ticker, 0}, 3u, 0, 3, 0, 0, 0, 2708534849u, 2u, 1u, 0, 22, 0, 2},
    {"pick10922", {click_ticker, 0}, 3u, 0, 3, 0, 0, 0, 1440937537u, 2u, 1u, 22, 22, 2, 2},
    {"pick10923", {click_ticker, 0}, 3u, 0, 3, 0, 0, 0, 2268591681u, 2u, 1u, 44, 22, 4, 2},
    {"pick21845", {click_ticker, 0}, 3u, 0, 3, 0, 0, 0, 1000994369u, 2u, 1u, 66, 22, 6, 2},
    {"pick32767", {click_ticker, 0}, 3u, 0, 3, 0, 0, 0, 4028364353u, 2u, 1u, 88, 16, 8, 2},
    {"first", {click_ticker, 0}, 3u, 1, 0, 1, 7, 95, 1u, 0u, 1u, 104, 2, 10, 0},
    {"alert", {click_ticker, 0}, 3u, 0, 1, 2, 7, 95, 1u, 0u, 1u, 106, 0, 10, 0},
    {"queued", {click_ticker, 0}, 3u, 1, 1, 0, 0, 0, 1u, 1u, 1u, 106, 0, 10, 0},
    {"empty", {click_ticker, 0}, 3u, 0, 0, 0, 0, 0, 1u, 0u, 1u, 106, 0, 10, 0},
    {"saturated", {click_ticker, 0}, 3u, 0, 1, 0, 0, 0, 2708534849u, 254u, 1u, 106, 25, 10, 3},
    {"share", {click_ticker, 0}, 3u, 0, 1, 0, 0, 0, 2708534849u, 253u, 1u, 131, 22, 13, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClickChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClickChange click_changes[] = {
    {click_ticker, 134, 0x01}, {click_thread, 20, 0x00},  {click_thread, 21, 0x00},
    {click_thread, 22, 0x00},  {click_thread, 23, 0x00},  {click_line, 0, 0x03},
    {click_newnode, 1, 0x16},  {click_newnode, 3, 0x38},  {click_newnode, 5, 0x16},
    {click_newnode, 7, 0x38},  {click_newnode, 8, 0x01},  {click_newnode, 12, 0x02},
    {click_newnode, 16, 0x5b}, {click_newnode, 20, 0x02}, {click_newnode, 24, 0x2a},
    {click_newnode, 28, 0x01}, {click_newnode, 29, 0x13}, {click_newnode, 31, 0x38},
    {click_newnode, 32, 0x04}, {click_newnode, 36, 0x1f}, {click_queue, 1, 0x15},
    {click_queue, 5, 0x15},    {click_ticker, 134, 0x01}, {click_thread, 20, 0x00},
    {click_thread, 21, 0x00},  {click_thread, 22, 0xaa},  {click_thread, 23, 0x2a},
    {click_line, 0, 0x03},     {click_newnode, 1, 0x16},  {click_newnode, 3, 0x38},
    {click_newnode, 5, 0x16},  {click_newnode, 7, 0x38},  {click_newnode, 8, 0x01},
    {click_newnode, 12, 0x02}, {click_newnode, 16, 0x5b}, {click_newnode, 20, 0x02},
    {click_newnode, 24, 0x2a}, {click_newnode, 28, 0x01}, {click_newnode, 29, 0x13},
    {click_newnode, 31, 0x38}, {click_newnode, 32, 0x04}, {click_newnode, 36, 0x1f},
    {click_queue, 1, 0x15},    {click_queue, 5, 0x15},    {click_ticker, 134, 0x01},
    {click_thread, 20, 0x00},  {click_thread, 21, 0x00},  {click_thread, 22, 0xab},
    {click_thread, 23, 0x2a},  {click_line, 0, 0x03},     {click_newnode, 1, 0x16},
    {click_newnode, 3, 0x38},  {click_newnode, 5, 0x16},  {click_newnode, 7, 0x38},
    {click_newnode, 8, 0x01},  {click_newnode, 12, 0x03}, {click_newnode, 16, 0x5c},
    {click_newnode, 20, 0x03}, {click_newnode, 24, 0x2b}, {click_newnode, 28, 0x01},
    {click_newnode, 29, 0x13}, {click_newnode, 31, 0x38}, {click_newnode, 32, 0x04},
    {click_newnode, 36, 0x1f}, {click_queue, 1, 0x15},    {click_queue, 5, 0x15},
    {click_ticker, 134, 0x01}, {click_thread, 20, 0x00},  {click_thread, 21, 0x00},
    {click_thread, 22, 0x55},  {click_thread, 23, 0x55},  {click_line, 0, 0x03},
    {click_newnode, 1, 0x16},  {click_newnode, 3, 0x38},  {click_newnode, 5, 0x16},
    {click_newnode, 7, 0x38},  {click_newnode, 8, 0x01},  {click_newnode, 12, 0x04},
    {click_newnode, 16, 0x5d}, {click_newnode, 20, 0x04}, {click_newnode, 24, 0x2c},
    {click_newnode, 28, 0x01}, {click_newnode, 29, 0x13}, {click_newnode, 31, 0x38},
    {click_newnode, 32, 0x04}, {click_newnode, 36, 0x1f}, {click_queue, 1, 0x15},
    {click_queue, 5, 0x15},    {click_ticker, 134, 0x01}, {click_thread, 20, 0x00},
    {click_thread, 21, 0x00},  {click_thread, 22, 0xff},  {click_thread, 23, 0x7f},
    {click_newnode, 1, 0x16},  {click_newnode, 3, 0x38},  {click_newnode, 5, 0x16},
    {click_newnode, 7, 0x38},  {click_newnode, 8, 0x11},  {click_newnode, 12, 0x01},
    {click_newnode, 16, 0x5a}, {click_newnode, 20, 0x12}, {click_newnode, 24, 0x29},
    {click_queue, 1, 0x15},    {click_queue, 5, 0x15},    {click_ticker, 154, 0x0e},
    {click_ticker, 158, 0x00}, {click_ticker, 134, 0x01}, {click_thread, 20, 0x00},
    {click_thread, 21, 0x00},  {click_thread, 22, 0x00},  {click_thread, 23, 0x00},
    {click_newtext, 1, 0x6e},  {click_newtext, 2, 0x65},  {click_newtext, 3, 0x77},
    {click_newtext, 4, 0x73},  {click_newnode, 1, 0x16},  {click_newnode, 3, 0x38},
    {click_newnode, 5, 0x16},  {click_newnode, 7, 0x38},  {click_newnode, 8, 0x01},
    {click_newnode, 12, 0x02}, {click_newnode, 16, 0x5b}, {click_newnode, 20, 0x02},
    {click_newnode, 24, 0x2a}, {click_newnode, 28, 0x01}, {click_newnode, 29, 0x14},
    {click_newnode, 31, 0x38}, {click_newnode, 32, 0x04}, {click_newnode, 36, 0x1f},
    {click_queue, 1, 0x15},    {click_queue, 5, 0x15},    {click_ticker, 134, 0x01},
    {click_thread, 20, 0x00},  {click_thread, 21, 0x00},  {click_thread, 22, 0x00},
    {click_thread, 23, 0x00},  {click_line, 0, 0xfe},     {click_newnode, 1, 0x16},
    {click_newnode, 3, 0x38},  {click_newnode, 5, 0x16},  {click_newnode, 7, 0x38},
    {click_newnode, 8, 0x01},  {click_newnode, 12, 0x02}, {click_newnode, 16, 0x5b},
    {click_newnode, 20, 0x02}, {click_newnode, 24, 0x2a}, {click_newnode, 28, 0x01},
    {click_newnode, 29, 0x13}, {click_newnode, 31, 0x38}, {click_newnode, 32, 0x04},
    {click_newnode, 36, 0x1f}, {click_queue, 1, 0x15},    {click_queue, 5, 0x15},
};

enum ClickCalled : uint8_t {
    click_calls_release,
    click_calls_release_sound,
    click_calls_draw,
    click_calls_draw_text,
    click_calls_measure,
    click_calls_set_font,
    click_calls_play,
    click_calls_window_release,
    click_calls_thread_state,
    click_calls_allocate,
    click_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ClickCall {
    ClickCalled called{};
    uint8_t argument_count{};
    ClickRef arguments[1]{};
    ClickRef result{};
};

inline constexpr ClickCall click_calls[] = {
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
    {click_calls_allocate, 1, {{-1, 33}}, {click_newtext, 0}},
    {click_calls_thread_state, 0, {}, {click_thread, 0}},
    {click_calls_allocate, 1, {{-1, 40}}, {click_newnode, 0}},
};
// End of reference cases grvqttgtqp.

// Reference cases, generated: set krnsmmyvpq, 4 cases. Do not edit by hand.
enum DrawBuffer : int8_t {
    draw_ticker,
    draw_thread,
    draw_message,
    draw_line,
    draw_newtext,
    draw_newnode,
    draw_queue,
    draw_queue0,
    draw_queue1,
    draw_queue2,
    draw_source,
    draw_source0,
    draw_source1,
    draw_source2,
    draw_global,
    draw_global0,
    draw_global1,
    draw_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawCase {
    const char* name{};
    DrawRef self{};
    int32_t ticker_kind{};
    DrawRef ticker_text{};
    int32_t ticker_back{};
    int32_t ticker_corners{};
    uint8_t ticker_enabled{};
    uint8_t result{};
    /// Index into draw_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawCase draw_cases[] = {
    {"full", {draw_ticker, 0}, 1, {draw_line, 1}, 45, 46, 1u, 1u, 0, 3},
    {"corners", {draw_ticker, 0}, 2, {-1, 0}, 0, 46, 1u, 1u, 3, 2},
    {"back", {draw_ticker, 0}, 0, {-1, 0}, 45, 0, 1u, 1u, 5, 1},
    {"hidden", {draw_ticker, 0}, 1, {-1, 0}, 45, 46, 0u, 1u, 6, 0},
};

enum DrawCalled : uint8_t {
    draw_calls_release,
    draw_calls_release_sound,
    draw_calls_draw,
    draw_calls_draw_text,
    draw_calls_measure,
    draw_calls_set_font,
    draw_calls_play,
    draw_calls_window_release,
    draw_calls_thread_state,
    draw_calls_allocate,
    draw_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawCall {
    DrawCalled called{};
    uint8_t argument_count{};
    DrawRef arguments[7]{};
    DrawRef result{};
};

inline constexpr DrawCall draw_calls[] = {
    {draw_calls_draw, 5, {{-1, 8}, {-1, 9}, {-1, 101}, {-1, 15}, {-1, 45}}, {-1, 0}},
    {draw_calls_draw_text,
     7,
     {{-1, 13}, {-1, 57}, {-1, 2}, {-1, 25}, {-1, 15}, {draw_line, 1}, {-1, 5}},
     {-1, 0}},
    {draw_calls_draw, 5, {{-1, 8}, {-1, 9}, {-1, 101}, {-1, 15}, {-1, 46}}, {-1, 0}},
    {draw_calls_draw, 5, {{-1, 8}, {-1, 9}, {-1, 101}, {-1, 15}, {-1, 0}}, {-1, 0}},
    {draw_calls_draw_text,
     7,
     {{-1, 13}, {-1, 57}, {-1, 2}, {-1, 25}, {-1, 15}, {-3, 0}, {-1, 5}},
     {-1, 0}},
    {draw_calls_draw, 5, {{-1, 8}, {-1, 9}, {-1, 101}, {-1, 15}, {-1, 0}}, {-1, 0}},
};
// End of reference cases krnsmmyvpq.

// Reference cases, generated: set rjqrwxqqhq, 9 cases. Do not edit by hand.
enum EnqueueBuffer : int8_t {
    enqueue_ticker,
    enqueue_thread,
    enqueue_message,
    enqueue_line,
    enqueue_newtext,
    enqueue_newnode,
    enqueue_queue,
    enqueue_queue0,
    enqueue_queue1,
    enqueue_queue2,
    enqueue_source,
    enqueue_source0,
    enqueue_source1,
    enqueue_source2,
    enqueue_global,
    enqueue_global0,
    enqueue_global1,
    enqueue_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EnqueueRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EnqueueCase {
    const char* name{};
    EnqueueRef self{};
    int32_t mode{};
    EnqueueRef input{};
    int32_t ticker_n{};
    uint32_t thread_seed{};
    uint32_t message_word0{};
    uint32_t message_word1{};
    uint8_t line_owners{};
    uint8_t result{};
    /// Index into enqueue_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into enqueue_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EnqueueCase enqueue_cases[] = {
    {"case0",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     2708534849u,
     1769238382u,
     25955u,
     0u,
     1u,
     0,
     26,
     0,
     3},
    {"case8191",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     270267969u,
     1769238382u,
     25955u,
     1u,
     1u,
     26,
     26,
     3,
     3},
    {"case8192",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     1097922113u,
     1769238382u,
     25955u,
     1u,
     1u,
     52,
     27,
     6,
     3},
    {"case16384",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     3782276673u,
     1769238382u,
     25955u,
     1u,
     1u,
     79,
     26,
     9,
     3},
    {"case24576",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     2171663937u,
     1769238382u,
     25955u,
     1u,
     1u,
     105,
     26,
     12,
     3},
    {"case32767",
     {enqueue_ticker, 0},
     1,
     {enqueue_message, 0},
     1,
     4028364353u,
     1769238382u,
     25955u,
     1u,
     1u,
     131,
     26,
     15,
     3},
    {"case2",
     {enqueue_ticker, 0},
     2,
     {enqueue_message, 0},
     1,
     68875841u,
     1769238382u,
     25955u,
     1u,
     1u,
     157,
     22,
     18,
     2},
    {"case3",
     {enqueue_ticker, 0},
     3,
     {enqueue_message, 0},
     1,
     896529985u,
     1769238382u,
     25955u,
     1u,
     1u,
     179,
     0,
     20,
     0},
    {"empty_message",
     {enqueue_ticker, 0},
     2,
     {enqueue_message, 0},
     0,
     1u,
     0u,
     0u,
     0u,
     1u,
     179,
     12,
     20,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EnqueueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EnqueueChange enqueue_changes[] = {
    {enqueue_ticker, 134, 0x02}, {enqueue_thread, 20, 0x00},  {enqueue_thread, 21, 0x00},
    {enqueue_thread, 22, 0x00},  {enqueue_thread, 23, 0x00},  {enqueue_newtext, 1, 0x6e},
    {enqueue_newtext, 2, 0x6f},  {enqueue_newtext, 3, 0x74},  {enqueue_newtext, 4, 0x69},
    {enqueue_newtext, 5, 0x63},  {enqueue_newtext, 6, 0x65},  {enqueue_newnode, 1, 0x16},
    {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x17},  {enqueue_newnode, 7, 0x38},
    {enqueue_newnode, 8, 0x01},  {enqueue_newnode, 12, 0x01}, {enqueue_newnode, 16, 0x64},
    {enqueue_newnode, 20, 0x01}, {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01},
    {enqueue_newnode, 29, 0x14}, {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06},
    {enqueue_newnode, 36, 0x1f}, {enqueue_queue, 5, 0x15},    {enqueue_ticker, 134, 0x02},
    {enqueue_thread, 20, 0x00},  {enqueue_thread, 21, 0x00},  {enqueue_thread, 22, 0xff},
    {enqueue_thread, 23, 0x1f},  {enqueue_newtext, 1, 0x6e},  {enqueue_newtext, 2, 0x6f},
    {enqueue_newtext, 3, 0x74},  {enqueue_newtext, 4, 0x69},  {enqueue_newtext, 5, 0x63},
    {enqueue_newtext, 6, 0x65},  {enqueue_newnode, 1, 0x16},  {enqueue_newnode, 3, 0x38},
    {enqueue_newnode, 5, 0x17},  {enqueue_newnode, 7, 0x38},  {enqueue_newnode, 8, 0x01},
    {enqueue_newnode, 12, 0x01}, {enqueue_newnode, 16, 0x64}, {enqueue_newnode, 20, 0x01},
    {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01}, {enqueue_newnode, 29, 0x14},
    {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06}, {enqueue_newnode, 36, 0x1f},
    {enqueue_queue, 5, 0x15},    {enqueue_ticker, 134, 0x02}, {enqueue_thread, 20, 0x00},
    {enqueue_thread, 21, 0x00},  {enqueue_thread, 22, 0x00},  {enqueue_thread, 23, 0x20},
    {enqueue_newtext, 1, 0x6e},  {enqueue_newtext, 2, 0x6f},  {enqueue_newtext, 3, 0x74},
    {enqueue_newtext, 4, 0x69},  {enqueue_newtext, 5, 0x63},  {enqueue_newtext, 6, 0x65},
    {enqueue_newnode, 1, 0x16},  {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x17},
    {enqueue_newnode, 7, 0x38},  {enqueue_newnode, 8, 0x01},  {enqueue_newnode, 12, 0x01},
    {enqueue_newnode, 16, 0x90}, {enqueue_newnode, 17, 0x01}, {enqueue_newnode, 20, 0x02},
    {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01}, {enqueue_newnode, 29, 0x14},
    {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06}, {enqueue_newnode, 36, 0x1f},
    {enqueue_queue, 5, 0x15},    {enqueue_ticker, 134, 0x02}, {enqueue_thread, 20, 0x00},
    {enqueue_thread, 21, 0x00},  {enqueue_thread, 22, 0x00},  {enqueue_thread, 23, 0x40},
    {enqueue_newtext, 1, 0x6e},  {enqueue_newtext, 2, 0x6f},  {enqueue_newtext, 3, 0x74},
    {enqueue_newtext, 4, 0x69},  {enqueue_newtext, 5, 0x63},  {enqueue_newtext, 6, 0x65},
    {enqueue_newnode, 1, 0x16},  {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x17},
    {enqueue_newnode, 7, 0x38},  {enqueue_newnode, 8, 0x01},  {enqueue_newnode, 12, 0x01},
    {enqueue_newnode, 16, 0xc8}, {enqueue_newnode, 20, 0x03}, {enqueue_newnode, 24, 0x38},
    {enqueue_newnode, 28, 0x01}, {enqueue_newnode, 29, 0x14}, {enqueue_newnode, 31, 0x38},
    {enqueue_newnode, 32, 0x06}, {enqueue_newnode, 36, 0x1f}, {enqueue_queue, 5, 0x15},
    {enqueue_ticker, 134, 0x02}, {enqueue_thread, 20, 0x00},  {enqueue_thread, 21, 0x00},
    {enqueue_thread, 22, 0x00},  {enqueue_thread, 23, 0x60},  {enqueue_newtext, 1, 0x6e},
    {enqueue_newtext, 2, 0x6f},  {enqueue_newtext, 3, 0x74},  {enqueue_newtext, 4, 0x69},
    {enqueue_newtext, 5, 0x63},  {enqueue_newtext, 6, 0x65},  {enqueue_newnode, 1, 0x16},
    {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x17},  {enqueue_newnode, 7, 0x38},
    {enqueue_newnode, 8, 0x01},  {enqueue_newnode, 12, 0x01}, {enqueue_newnode, 16, 0xc8},
    {enqueue_newnode, 20, 0x04}, {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01},
    {enqueue_newnode, 29, 0x14}, {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06},
    {enqueue_newnode, 36, 0x1f}, {enqueue_queue, 5, 0x15},    {enqueue_ticker, 134, 0x02},
    {enqueue_thread, 20, 0x00},  {enqueue_thread, 21, 0x00},  {enqueue_thread, 22, 0xff},
    {enqueue_thread, 23, 0x7f},  {enqueue_newtext, 1, 0x6e},  {enqueue_newtext, 2, 0x6f},
    {enqueue_newtext, 3, 0x74},  {enqueue_newtext, 4, 0x69},  {enqueue_newtext, 5, 0x63},
    {enqueue_newtext, 6, 0x65},  {enqueue_newnode, 1, 0x16},  {enqueue_newnode, 3, 0x38},
    {enqueue_newnode, 5, 0x17},  {enqueue_newnode, 7, 0x38},  {enqueue_newnode, 8, 0x01},
    {enqueue_newnode, 12, 0x01}, {enqueue_newnode, 16, 0x64}, {enqueue_newnode, 20, 0x05},
    {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01}, {enqueue_newnode, 29, 0x14},
    {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06}, {enqueue_newnode, 36, 0x1f},
    {enqueue_queue, 5, 0x15},    {enqueue_ticker, 134, 0x02}, {enqueue_newtext, 1, 0x6e},
    {enqueue_newtext, 2, 0x6f},  {enqueue_newtext, 3, 0x74},  {enqueue_newtext, 4, 0x69},
    {enqueue_newtext, 5, 0x63},  {enqueue_newtext, 6, 0x65},  {enqueue_newnode, 1, 0x17},
    {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x16},  {enqueue_newnode, 7, 0x38},
    {enqueue_newnode, 8, 0x02},  {enqueue_newnode, 12, 0x01}, {enqueue_newnode, 16, 0x64},
    {enqueue_newnode, 20, 0x01}, {enqueue_newnode, 24, 0x38}, {enqueue_newnode, 28, 0x01},
    {enqueue_newnode, 29, 0x14}, {enqueue_newnode, 31, 0x38}, {enqueue_newnode, 32, 0x06},
    {enqueue_newnode, 36, 0x1f}, {enqueue_queue, 1, 0x15},    {enqueue_ticker, 134, 0x01},
    {enqueue_newnode, 1, 0x16},  {enqueue_newnode, 3, 0x38},  {enqueue_newnode, 5, 0x16},
    {enqueue_newnode, 7, 0x38},  {enqueue_newnode, 8, 0x02},  {enqueue_newnode, 12, 0x01},
    {enqueue_newnode, 16, 0x64}, {enqueue_newnode, 20, 0x01}, {enqueue_newnode, 24, 0x38},
    {enqueue_queue, 1, 0x15},    {enqueue_queue, 5, 0x15},
};

enum EnqueueCalled : uint8_t {
    enqueue_calls_release,
    enqueue_calls_release_sound,
    enqueue_calls_draw,
    enqueue_calls_draw_text,
    enqueue_calls_measure,
    enqueue_calls_set_font,
    enqueue_calls_play,
    enqueue_calls_window_release,
    enqueue_calls_thread_state,
    enqueue_calls_allocate,
    enqueue_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EnqueueCall {
    EnqueueCalled called{};
    uint8_t argument_count{};
    EnqueueRef arguments[1]{};
    EnqueueRef result{};
};

inline constexpr EnqueueCall enqueue_calls[] = {
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_thread_state, 0, {}, {enqueue_thread, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 33}}, {enqueue_newtext, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
    {enqueue_calls_allocate, 1, {{-1, 40}}, {enqueue_newnode, 0}},
};
// End of reference cases rjqrwxqqhq.

// Reference cases, generated: set grmktqvgsp, 8 cases. Do not edit by hand.
enum PublishBuffer : int8_t {
    publish_ticker,
    publish_thread,
    publish_message,
    publish_line,
    publish_newtext,
    publish_newnode,
    publish_queue,
    publish_queue0,
    publish_queue1,
    publish_queue2,
    publish_source,
    publish_source0,
    publish_source1,
    publish_source2,
    publish_global,
    publish_global0,
    publish_global1,
    publish_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PublishRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PublishCase {
    const char* name{};
    int32_t mode{};
    PublishRef input{};
    int32_t ticker_n{};
    uint32_t thread_seed{};
    uint32_t message_word0{};
    uint32_t message_word1{};
    uint8_t line_owners{};
    int32_t global0_kind{};
    uint32_t global0_length{};
    int32_t global1_kind{};
    uint8_t result{};
    bool total_written{};
    uint32_t total_after{};
    /// Index into publish_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into publish_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PublishCase publish_cases[] = {
    {"case0",
     2,
     {publish_message, 0},
     1,
     2708534849u,
     1769238382u,
     25955u,
     0u,
     0,
     0u,
     0,
     1u,
     true,
     1u,
     0,
     22,
     0,
     2},
    {"case1",
     2,
     {publish_message, 0},
     1,
     3536188993u,
     1769238382u,
     25955u,
     1u,
     2,
     4u,
     0,
     1u,
     true,
     2u,
     22,
     21,
     2,
     2},
    {"case2",
     2,
     {publish_message, 0},
     1,
     68875841u,
     1937204590u,
     0u,
     1u,
     2,
     4u,
     0,
     1u,
     false,
     0,
     43,
     0,
     4,
     0},
    {"case3",
     1,
     {publish_message, 0},
     1,
     896529985u,
     1769238382u,
     25955u,
     1u,
     2,
     4u,
     0,
     1u,
     false,
     0,
     43,
     0,
     4,
     0},
    {"case4",
     2,
     {publish_message, 0},
     1,
     1724184129u,
     0u,
     0u,
     1u,
     2,
     0u,
     0,
     1u,
     false,
     0,
     43,
     0,
     4,
     0},
    {"case5",
     2,
     {publish_message, 0},
     1,
     2551838273u,
     1400333678u,
     0u,
     1u,
     2,
     4u,
     0,
     1u,
     true,
     2u,
     43,
     19,
     4,
     2},
    {"repeat_tail",
     2,
     {publish_message, 0},
     0,
     1u,
     1769238382u,
     25955u,
     1u,
     2,
     4u,
     2,
     1u,
     true,
     3u,
     62,
     21,
     6,
     2},
    {"empty_message",
     2,
     {publish_message, 0},
     0,
     1u,
     0u,
     0u,
     0u,
     0,
     0u,
     0,
     1u,
     true,
     1u,
     83,
     11,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PublishChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PublishChange publish_changes[] = {
    {publish_newtext, 1, 0x6e},  {publish_newtext, 2, 0x6f},  {publish_newtext, 3, 0x74},
    {publish_newtext, 4, 0x69},  {publish_newtext, 5, 0x63},  {publish_newtext, 6, 0x65},
    {publish_newnode, 1, 0x1e},  {publish_newnode, 3, 0x38},  {publish_newnode, 5, 0x1e},
    {publish_newnode, 7, 0x38},  {publish_newnode, 8, 0x02},  {publish_newnode, 12, 0x01},
    {publish_newnode, 16, 0x64}, {publish_newnode, 20, 0x01}, {publish_newnode, 24, 0x38},
    {publish_newnode, 28, 0x01}, {publish_newnode, 29, 0x14}, {publish_newnode, 31, 0x38},
    {publish_newnode, 32, 0x06}, {publish_newnode, 36, 0x1f}, {publish_global, 1, 0x15},
    {publish_global, 5, 0x15},   {publish_newtext, 1, 0x6e},  {publish_newtext, 2, 0x6f},
    {publish_newtext, 3, 0x74},  {publish_newtext, 4, 0x69},  {publish_newtext, 5, 0x63},
    {publish_newtext, 6, 0x65},  {publish_newnode, 1, 0x1e},  {publish_newnode, 3, 0x38},
    {publish_newnode, 5, 0x1f},  {publish_newnode, 7, 0x38},  {publish_newnode, 8, 0x02},
    {publish_newnode, 12, 0x01}, {publish_newnode, 16, 0x64}, {publish_newnode, 20, 0x01},
    {publish_newnode, 24, 0x38}, {publish_newnode, 28, 0x01}, {publish_newnode, 29, 0x14},
    {publish_newnode, 31, 0x38}, {publish_newnode, 32, 0x06}, {publish_newnode, 36, 0x1f},
    {publish_global, 5, 0x15},   {publish_newtext, 1, 0x6e},  {publish_newtext, 2, 0x65},
    {publish_newtext, 3, 0x77},  {publish_newtext, 4, 0x53},  {publish_newnode, 1, 0x1e},
    {publish_newnode, 3, 0x38},  {publish_newnode, 5, 0x1f},  {publish_newnode, 7, 0x38},
    {publish_newnode, 8, 0x02},  {publish_newnode, 12, 0x01}, {publish_newnode, 16, 0x64},
    {publish_newnode, 20, 0x01}, {publish_newnode, 24, 0x38}, {publish_newnode, 28, 0x01},
    {publish_newnode, 29, 0x14}, {publish_newnode, 31, 0x38}, {publish_newnode, 32, 0x04},
    {publish_newnode, 36, 0x1f}, {publish_global, 5, 0x15},   {publish_newtext, 1, 0x6e},
    {publish_newtext, 2, 0x6f},  {publish_newtext, 3, 0x74},  {publish_newtext, 4, 0x69},
    {publish_newtext, 5, 0x63},  {publish_newtext, 6, 0x65},  {publish_newnode, 1, 0x1e},
    {publish_newnode, 3, 0x38},  {publish_newnode, 5, 0x20},  {publish_newnode, 7, 0x38},
    {publish_newnode, 8, 0x02},  {publish_newnode, 12, 0x01}, {publish_newnode, 16, 0x64},
    {publish_newnode, 20, 0x01}, {publish_newnode, 24, 0x38}, {publish_newnode, 28, 0x01},
    {publish_newnode, 29, 0x14}, {publish_newnode, 31, 0x38}, {publish_newnode, 32, 0x06},
    {publish_newnode, 36, 0x1f}, {publish_global, 5, 0x15},   {publish_newnode, 1, 0x1e},
    {publish_newnode, 3, 0x38},  {publish_newnode, 5, 0x1e},  {publish_newnode, 7, 0x38},
    {publish_newnode, 8, 0x02},  {publish_newnode, 12, 0x01}, {publish_newnode, 16, 0x64},
    {publish_newnode, 20, 0x01}, {publish_newnode, 24, 0x38}, {publish_global, 1, 0x15},
    {publish_global, 5, 0x15},
};

enum PublishCalled : uint8_t {
    publish_calls_release,
    publish_calls_release_sound,
    publish_calls_draw,
    publish_calls_draw_text,
    publish_calls_measure,
    publish_calls_set_font,
    publish_calls_play,
    publish_calls_window_release,
    publish_calls_thread_state,
    publish_calls_allocate,
    publish_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PublishCall {
    PublishCalled called{};
    uint8_t argument_count{};
    PublishRef arguments[1]{};
    PublishRef result{};
};

inline constexpr PublishCall publish_calls[] = {
    {publish_calls_allocate, 1, {{-1, 33}}, {publish_newtext, 0}},
    {publish_calls_allocate, 1, {{-1, 40}}, {publish_newnode, 0}},
    {publish_calls_allocate, 1, {{-1, 33}}, {publish_newtext, 0}},
    {publish_calls_allocate, 1, {{-1, 40}}, {publish_newnode, 0}},
    {publish_calls_allocate, 1, {{-1, 33}}, {publish_newtext, 0}},
    {publish_calls_allocate, 1, {{-1, 40}}, {publish_newnode, 0}},
    {publish_calls_allocate, 1, {{-1, 33}}, {publish_newtext, 0}},
    {publish_calls_allocate, 1, {{-1, 40}}, {publish_newnode, 0}},
    {publish_calls_allocate, 1, {{-1, 40}}, {publish_newnode, 0}},
};
// End of reference cases grmktqvgsp.

// Reference cases, generated: set qnzjpzvgmx, 50 cases. Do not edit by hand.
enum PulsePlays0Buffer : int8_t {
    pulse_plays_0_ticker,
    pulse_plays_0_thread,
    pulse_plays_0_message,
    pulse_plays_0_line,
    pulse_plays_0_newtext,
    pulse_plays_0_newnode,
    pulse_plays_0_queue,
    pulse_plays_0_queue0,
    pulse_plays_0_queue1,
    pulse_plays_0_queue2,
    pulse_plays_0_source,
    pulse_plays_0_source0,
    pulse_plays_0_source1,
    pulse_plays_0_source2,
    pulse_plays_0_global,
    pulse_plays_0_global0,
    pulse_plays_0_global1,
    pulse_plays_0_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PulsePlays0Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct PulsePlays0Case {
    const char* name{};
    PulsePlays0Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_0_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_0_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PulsePlays0Case pulse_plays_0_cases[] = {
    {"pop1", {pulse_plays_0_ticker, 0},
     101,    2,
     0,      0,
     0,      0,
     0,      0,
     0,      4,
     3,      57,
     9,      71,
     72,     1u,
     1u,     1u,
     1u,     2,
     1,      0,
     0,      false,
     0,      0,
     17,     0,
     3},
    {"pop2", {pulse_plays_0_ticker, 0},
     101,    2,
     0,      0,
     0,      0,
     0,      0,
     0,      4,
     3,      57,
     9,      71,
     72,     1u,
     1u,     1u,
     1u,     1,
     2,      0,
     0,      false,
     0,      17,
     20,     3,
     3},
    {"pop3", {pulse_plays_0_ticker, 0},
     15,     2,
     0,      0,
     0,      0,
     0,      0,
     0,      4,
     3,      57,
     9,      71,
     72,     1u,
     1u,     1u,
     1u,     1,
     3,      0,
     0,      false,
     0,      37,
     23,     6,
     3},
    {"pop4", {pulse_plays_0_ticker, 0},
     101,    2,
     0,      0,
     0,      0,
     0,      0,
     0,      4,
     3,      57,
     9,      71,
     72,     1u,
     1u,     1u,
     1u,     1,
     4,      0,
     0,      false,
     0,      60,
     17,     9,
     3},
    {"pop5", {pulse_plays_0_ticker, 0},
     101,    2,
     0,      0,
     0,      0,
     0,      0,
     0,      4,
     3,      57,
     9,      71,
     72,     1u,
     1u,     1u,
     1u,     1,
     5,      0,
     0,      false,
     0,      77,
     15,     12,
     3},
    {"replace", {pulse_plays_0_ticker, 0},
     101,       2,
     0,         0,
     0,         0,
     0,         4,
     31,        4,
     3,         57,
     9,         71,
     72,        1u,
     1u,        1u,
     2u,        1,
     2,         0,
     0,         false,
     0,         92,
     16,        15,
     3},
    {"move0", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     1,       2,
     1,       0,
     0,       20,
     6,       40,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       108,
     2,       18,
     0},
    {"move1", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     2,       1,
     1,       0,
     0,       20,
     6,       42,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       110,
     1,       18,
     0},
    {"move2", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     2,       1,
     1,       0,
     0,       20,
     6,       39,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       111,
     1,       18,
     0},
    {"move3", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     2,       1,
     1,       0,
     0,       20,
     6,       40,
     1,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       112,
     1,       18,
     0},
    {"move4", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     2,       0,
     1,       0,
     0,       20,
     6,       40,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       113,
     1,       18,
     0},
    {"move5", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       1,
     2,       0,
     1,       0,
     0,       20,
     6,       73,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       114,
     1,       18,
     1},
    {"move6", {pulse_plays_0_ticker, 0},
     101,     0,
     0,       2,
     2,       0,
     1,       0,
     0,       20,
     6,       74,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       true,
     1u,      115,
     1,       19,
     1},
    {"move10", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     1,        0,
     0,        20,
     6,        -18,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        116,
     2,        20,
     0},
    {"move11", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     1,        0,
     0,        20,
     6,        -17,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        118,
     1,        20,
     0},
    {"move12", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        2,
     1,        5,
     2,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        true,
     1u,       119,
     1,        20,
     1},
    {"move13", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        0,
     2,        0,
     0,        20,
     6,        40,
     0,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        120,
     1,        21,
     0},
    {"move14", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        0,
     2,        0,
     0,        20,
     6,        40,
     1,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        121,
     2,        21,
     0},
    {"move15", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        0,
     2,        0,
     0,        20,
     6,        40,
     -4,       71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        123,
     1,        21,
     0},
    {"move16", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     1,        0,
     2,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        124,
     2,        21,
     0},
    {"move17", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        5,
     3,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        126,
     1,        21,
     1},
    {"move18", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        2,
     1,        0,
     3,        0,
     0,        20,
     6,        40,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        127,
     1,        22,
     0},
    {"move19", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     3,        0,
     0,        20,
     6,        -18,
     2,        71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        128,
     2,        22,
     0},
    {"move20", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     3,        0,
     3,        0,
     0,        20,
     6,        40,
     1,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        130,
     1,        22,
     0},
    {"move21", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     4,        0,
     0,        20,
     6,        42,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        131,
     1,        22,
     0},
    {"move22", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     4,        0,
     0,        20,
     6,        41,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        132,
     2,        22,
     0},
    {"move24", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        0,
     4,        0,
     0,        20,
     6,        40,
     -4,       71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        134,
     1,        22,
     0},
    {"move25", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     1,        0,
     4,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        135,
     2,        22,
     0},
    {"move27", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     1,        0,
     0,        20,
     6,        73,
     2,        0,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        137,
     1,        22,
     0},
    {"move28", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     1,        0,
     0,        20,
     6,        73,
     2,        71,
     0,        0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        138,
     1,        22,
     0},
    {"move29", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     1,        5,
     2,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        139,
     1,        22,
     1},
    {"move31", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        1,
     1,        0,
     0,        20,
     6,        41,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        140,
     2,        23,
     0},
    {"move32",
     {pulse_plays_0_ticker, 0},
     101,
     0,
     0,
     1,
     -2147483647,
     1,
     1,
     0,
     0,
     20,
     6,
     39,
     2,
     71,
     72,
     0u,
     1u,
     1u,
     0u,
     0,
     0,
     0,
     0,
     false,
     0,
     142,
     3,
     23,
     1},
    {"move33",
     {pulse_plays_0_ticker, 0},
     101,
     0,
     0,
     1,
     -2147483647,
     0,
     1,
     0,
     0,
     20,
     6,
     -2147483577,
     2,
     71,
     72,
     0u,
     1u,
     1u,
     0u,
     0,
     0,
     0,
     0,
     false,
     0,
     145,
     2,
     24,
     0},
    {"move35", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        5,
     2,        0,
     0,        20,
     6,        40,
     -5,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        147,
     1,        24,
     0},
    {"move36", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     8,        0,
     2,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        148,
     2,        24,
     0},
    {"move37", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     1,        0,
     4,        0,
     0,        20,
     6,        71,
     2,        71,
     72,       1u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        150,
     1,        24,
     1},
    {"move38", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     4,        0,
     0,        20,
     6,        43,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        151,
     1,        25,
     0},
    {"move40", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     1,        0,
     0,        20,
     6,        -19,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        152,
     2,        25,
     0},
    {"move42", {pulse_plays_0_ticker, 0},
     101,      0,
     0,        1,
     1,        5,
     3,        0,
     0,        20,
     6,        40,
     -5,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        154,
     1,        25,
     0},
    {"idle23_16",
     {pulse_plays_0_ticker, 0},
     101,
     0,
     3,
     0,
     0,
     0,
     0,
     0,
     0,
     20,
     6,
     57,
     2,
     71,
     72,
     0u,
     1u,
     3066099265u,
     4u,
     0,
     0,
     2,
     2,
     false,
     0,
     155,
     22,
     25,
     3},
    {"idle23_17",
     {pulse_plays_0_ticker, 0},
     101,
     0,
     3,
     0,
     0,
     0,
     0,
     0,
     0,
     20,
     6,
     57,
     2,
     71,
     72,
     0u,
     1u,
     3893753409u,
     4u,
     0,
     0,
     2,
     2,
     false,
     0,
     177,
     4,
     28,
     2},
    {"idle03_4", {pulse_plays_0_ticker, 0},
     101,        0,
     3,          0,
     0,          0,
     0,          0,
     0,          20,
     6,          57,
     2,          71,
     72,         0u,
     1u,         1724184129u,
     2u,         0,
     0,          0,
     0,          false,
     0,          181,
     22,         30,
     3},
    {"idle03_5", {pulse_plays_0_ticker, 0},
     101,        0,
     3,          0,
     0,          0,
     0,          0,
     0,          20,
     6,          57,
     2,          71,
     72,         0u,
     1u,         2551838273u,
     2u,         0,
     0,          0,
     0,          false,
     0,          203,
     4,          33,
     1},
    {"idle00_1", {pulse_plays_0_ticker, 0},
     101,        0,
     0,          0,
     0,          0,
     0,          0,
     0,          20,
     6,          57,
     2,          71,
     72,         0u,
     1u,         3536188993u,
     0u,         0,
     0,          0,
     0,          false,
     0,          207,
     0,          34,
     0},
    {"idle20_17",
     {pulse_plays_0_ticker, 0},
     101,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     0,
     20,
     6,
     57,
     2,
     71,
     72,
     0u,
     1u,
     3893753409u,
     1u,
     0,
     0,
     2,
     2,
     false,
     0,
     207,
     4,
     34,
     1},
    {"idle20_0", {pulse_plays_0_ticker, 0},
     101,        0,
     0,          0,
     0,          0,
     0,          0,
     0,          20,
     6,          57,
     2,          71,
     72,         0u,
     1u,         2708534849u,
     1u,         0,
     0,          2,
     2,          false,
     0,          211,
     22,         35,
     3},
    {"fallback", {pulse_plays_0_ticker, 0},
     101,        0,
     3,          0,
     0,          0,
     0,          0,
     0,          20,
     6,          57,
     2,          71,
     72,         0u,
     1u,         295u,
     4u,         0,
     0,          2,
     2,          false,
     0,          233,
     22,         38,
     4},
    {"exit", {pulse_plays_0_ticker, 0},
     101,    0,
     3,      1,
     2,      0,
     1,      0,
     0,      20,
     6,      -18,
     2,      71,
     72,     0u,
     1u,     1724184129u,
     2u,     0,
     0,      0,
     0,      false,
     0,      255,
     24,     42,
     3},
    {"nonempty", {pulse_plays_0_ticker, 0},
     101,        1,
     3,          1,
     2,          0,
     1,          0,
     0,          20,
     6,          -18,
     2,          71,
     72,         0u,
     1u,         1724184129u,
     5u,         1,
     1,          2,
     2,          false,
     0,          279,
     2,          45,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PulsePlays0Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PulsePlays0Change pulse_plays_0_changes[] = {
    {pulse_plays_0_ticker, 32, 0x33},  {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_ticker, 150, 0x02}, {pulse_plays_0_ticker, 154, 0x02},
    {pulse_plays_0_ticker, 158, 0x5b}, {pulse_plays_0_ticker, 162, 0x01},
    {pulse_plays_0_ticker, 170, 0x01}, {pulse_plays_0_ticker, 171, 0x13},
    {pulse_plays_0_ticker, 173, 0x38}, {pulse_plays_0_ticker, 174, 0x04},
    {pulse_plays_0_ticker, 178, 0x1f}, {pulse_plays_0_ticker, 182, 0x00},
    {pulse_plays_0_ticker, 183, 0x14}, {pulse_plays_0_ticker, 187, 0x06},
    {pulse_plays_0_ticker, 191, 0x65}, {pulse_plays_0_ticker, 195, 0x02},
    {pulse_plays_0_queue, 1, 0x18},    {pulse_plays_0_ticker, 32, 0x33},
    {pulse_plays_0_ticker, 134, 0x01}, {pulse_plays_0_ticker, 150, 0x01},
    {pulse_plays_0_ticker, 154, 0x02}, {pulse_plays_0_ticker, 158, 0x5b},
    {pulse_plays_0_ticker, 162, 0x02}, {pulse_plays_0_ticker, 170, 0x01},
    {pulse_plays_0_ticker, 171, 0x13}, {pulse_plays_0_ticker, 173, 0x38},
    {pulse_plays_0_ticker, 174, 0x04}, {pulse_plays_0_ticker, 178, 0x1f},
    {pulse_plays_0_ticker, 182, 0x00}, {pulse_plays_0_ticker, 183, 0x14},
    {pulse_plays_0_ticker, 187, 0x06}, {pulse_plays_0_ticker, 191, 0x28},
    {pulse_plays_0_ticker, 195, 0xfa}, {pulse_plays_0_ticker, 196, 0xff},
    {pulse_plays_0_ticker, 197, 0xff}, {pulse_plays_0_ticker, 198, 0xff},
    {pulse_plays_0_queue, 1, 0x18},    {pulse_plays_0_ticker, 32, 0x33},
    {pulse_plays_0_ticker, 134, 0x01}, {pulse_plays_0_ticker, 150, 0x01},
    {pulse_plays_0_ticker, 154, 0x02}, {pulse_plays_0_ticker, 158, 0x5b},
    {pulse_plays_0_ticker, 162, 0x03}, {pulse_plays_0_ticker, 170, 0x01},
    {pulse_plays_0_ticker, 171, 0x13}, {pulse_plays_0_ticker, 173, 0x38},
    {pulse_plays_0_ticker, 174, 0x04}, {pulse_plays_0_ticker, 178, 0x1f},
    {pulse_plays_0_ticker, 182, 0x00}, {pulse_plays_0_ticker, 183, 0x14},
    {pulse_plays_0_ticker, 187, 0x06}, {pulse_plays_0_ticker, 191, 0xfe},
    {pulse_plays_0_ticker, 192, 0xff}, {pulse_plays_0_ticker, 193, 0xff},
    {pulse_plays_0_ticker, 194, 0xff}, {pulse_plays_0_ticker, 195, 0xfa},
    {pulse_plays_0_ticker, 196, 0xff}, {pulse_plays_0_ticker, 197, 0xff},
    {pulse_plays_0_ticker, 198, 0xff}, {pulse_plays_0_queue, 1, 0x18},
    {pulse_plays_0_ticker, 32, 0x33},  {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_ticker, 150, 0x01}, {pulse_plays_0_ticker, 154, 0x02},
    {pulse_plays_0_ticker, 158, 0x5b}, {pulse_plays_0_ticker, 162, 0x04},
    {pulse_plays_0_ticker, 170, 0x01}, {pulse_plays_0_ticker, 171, 0x13},
    {pulse_plays_0_ticker, 173, 0x38}, {pulse_plays_0_ticker, 174, 0x04},
    {pulse_plays_0_ticker, 178, 0x1f}, {pulse_plays_0_ticker, 182, 0x00},
    {pulse_plays_0_ticker, 183, 0x14}, {pulse_plays_0_ticker, 187, 0x06},
    {pulse_plays_0_ticker, 191, 0x65}, {pulse_plays_0_ticker, 195, 0x02},
    {pulse_plays_0_queue, 1, 0x18},    {pulse_plays_0_ticker, 32, 0x33},
    {pulse_plays_0_ticker, 134, 0x01}, {pulse_plays_0_ticker, 150, 0x01},
    {pulse_plays_0_ticker, 154, 0x02}, {pulse_plays_0_ticker, 158, 0x5b},
    {pulse_plays_0_ticker, 162, 0x05}, {pulse_plays_0_ticker, 170, 0x01},
    {pulse_plays_0_ticker, 171, 0x13}, {pulse_plays_0_ticker, 173, 0x38},
    {pulse_plays_0_ticker, 174, 0x04}, {pulse_plays_0_ticker, 178, 0x1f},
    {pulse_plays_0_ticker, 182, 0x00}, {pulse_plays_0_ticker, 183, 0x14},
    {pulse_plays_0_ticker, 187, 0x06}, {pulse_plays_0_queue, 1, 0x18},
    {pulse_plays_0_ticker, 32, 0x33},  {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_ticker, 150, 0x01}, {pulse_plays_0_ticker, 154, 0x02},
    {pulse_plays_0_ticker, 158, 0x5b}, {pulse_plays_0_ticker, 162, 0x02},
    {pulse_plays_0_ticker, 182, 0x00}, {pulse_plays_0_ticker, 183, 0x14},
    {pulse_plays_0_ticker, 187, 0x06}, {pulse_plays_0_ticker, 191, 0x28},
    {pulse_plays_0_ticker, 195, 0xfa}, {pulse_plays_0_ticker, 196, 0xff},
    {pulse_plays_0_ticker, 197, 0xff}, {pulse_plays_0_ticker, 198, 0xff},
    {pulse_plays_0_line, 0, 0x01},     {pulse_plays_0_queue, 1, 0x18},
    {pulse_plays_0_ticker, 158, 0x01}, {pulse_plays_0_ticker, 182, 0x01},
    {pulse_plays_0_ticker, 191, 0x28}, {pulse_plays_0_ticker, 191, 0x25},
    {pulse_plays_0_ticker, 191, 0x26}, {pulse_plays_0_ticker, 191, 0x26},
    {pulse_plays_0_ticker, 191, 0x47}, {pulse_plays_0_ticker, 191, 0x48},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 191, 0xec},
    {pulse_plays_0_ticker, 191, 0xed}, {pulse_plays_0_ticker, 195, 0xfb},
    {pulse_plays_0_ticker, 195, 0x02}, {pulse_plays_0_ticker, 182, 0x01},
    {pulse_plays_0_ticker, 195, 0x02}, {pulse_plays_0_ticker, 195, 0xfa},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 195, 0xf9},
    {pulse_plays_0_ticker, 195, 0xfc}, {pulse_plays_0_ticker, 182, 0x01},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 191, 0xec},
    {pulse_plays_0_ticker, 195, 0x02}, {pulse_plays_0_ticker, 191, 0x28},
    {pulse_plays_0_ticker, 182, 0x01}, {pulse_plays_0_ticker, 191, 0x27},
    {pulse_plays_0_ticker, 195, 0xfa}, {pulse_plays_0_ticker, 150, 0x00},
    {pulse_plays_0_ticker, 195, 0xf9}, {pulse_plays_0_ticker, 191, 0x47},
    {pulse_plays_0_ticker, 191, 0x47}, {pulse_plays_0_ticker, 195, 0xfb},
    {pulse_plays_0_ticker, 158, 0x00}, {pulse_plays_0_ticker, 182, 0x01},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 191, 0x26},
    {pulse_plays_0_ticker, 194, 0x80}, {pulse_plays_0_ticker, 191, 0x46},
    {pulse_plays_0_ticker, 194, 0x00}, {pulse_plays_0_ticker, 195, 0xfd},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 195, 0xf8},
    {pulse_plays_0_ticker, 195, 0x01}, {pulse_plays_0_ticker, 191, 0x29},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 191, 0xeb},
    {pulse_plays_0_ticker, 195, 0xfc}, {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_thread, 20, 0xc3},  {pulse_plays_0_thread, 21, 0x9e},
    {pulse_plays_0_thread, 22, 0xf6},  {pulse_plays_0_thread, 23, 0x3f},
    {pulse_plays_0_line, 0, 0x05},     {pulse_plays_0_newnode, 1, 0x16},
    {pulse_plays_0_newnode, 3, 0x38},  {pulse_plays_0_newnode, 5, 0x16},
    {pulse_plays_0_newnode, 7, 0x38},  {pulse_plays_0_newnode, 8, 0x02},
    {pulse_plays_0_newnode, 12, 0x02}, {pulse_plays_0_newnode, 16, 0x5b},
    {pulse_plays_0_newnode, 20, 0x01}, {pulse_plays_0_newnode, 24, 0x2a},
    {pulse_plays_0_newnode, 28, 0x01}, {pulse_plays_0_newnode, 29, 0x13},
    {pulse_plays_0_newnode, 31, 0x38}, {pulse_plays_0_newnode, 32, 0x04},
    {pulse_plays_0_newnode, 36, 0x1f}, {pulse_plays_0_queue, 1, 0x15},
    {pulse_plays_0_queue, 5, 0x15},    {pulse_plays_0_thread, 20, 0xc3},
    {pulse_plays_0_thread, 21, 0x9e},  {pulse_plays_0_thread, 22, 0xf3},
    {pulse_plays_0_thread, 23, 0x83},  {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_thread, 20, 0xc3},  {pulse_plays_0_thread, 21, 0x9e},
    {pulse_plays_0_thread, 22, 0x1a},  {pulse_plays_0_thread, 23, 0x10},
    {pulse_plays_0_line, 0, 0x03},     {pulse_plays_0_newnode, 1, 0x16},
    {pulse_plays_0_newnode, 3, 0x38},  {pulse_plays_0_newnode, 5, 0x16},
    {pulse_plays_0_newnode, 7, 0x38},  {pulse_plays_0_newnode, 8, 0x01},
    {pulse_plays_0_newnode, 12, 0x02}, {pulse_plays_0_newnode, 16, 0x5b},
    {pulse_plays_0_newnode, 20, 0x02}, {pulse_plays_0_newnode, 24, 0x2a},
    {pulse_plays_0_newnode, 28, 0x01}, {pulse_plays_0_newnode, 29, 0x13},
    {pulse_plays_0_newnode, 31, 0x38}, {pulse_plays_0_newnode, 32, 0x04},
    {pulse_plays_0_newnode, 36, 0x1f}, {pulse_plays_0_queue, 1, 0x15},
    {pulse_plays_0_queue, 5, 0x15},    {pulse_plays_0_thread, 20, 0x00},
    {pulse_plays_0_thread, 21, 0x00},  {pulse_plays_0_thread, 22, 0x05},
    {pulse_plays_0_thread, 23, 0x00},  {pulse_plays_0_thread, 20, 0x00},
    {pulse_plays_0_thread, 21, 0x00},  {pulse_plays_0_thread, 22, 0x11},
    {pulse_plays_0_thread, 23, 0x00},  {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_thread, 20, 0xc3},  {pulse_plays_0_thread, 21, 0x9e},
    {pulse_plays_0_thread, 22, 0x26},  {pulse_plays_0_thread, 23, 0x00},
    {pulse_plays_0_line, 0, 0x02},     {pulse_plays_0_newnode, 1, 0x16},
    {pulse_plays_0_newnode, 3, 0x38},  {pulse_plays_0_newnode, 5, 0x16},
    {pulse_plays_0_newnode, 7, 0x38},  {pulse_plays_0_newnode, 8, 0x02},
    {pulse_plays_0_newnode, 12, 0x02}, {pulse_plays_0_newnode, 16, 0x5b},
    {pulse_plays_0_newnode, 20, 0x01}, {pulse_plays_0_newnode, 24, 0x2a},
    {pulse_plays_0_newnode, 28, 0x01}, {pulse_plays_0_newnode, 29, 0x13},
    {pulse_plays_0_newnode, 31, 0x38}, {pulse_plays_0_newnode, 32, 0x04},
    {pulse_plays_0_newnode, 36, 0x1f}, {pulse_plays_0_queue, 1, 0x15},
    {pulse_plays_0_queue, 5, 0x15},    {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_thread, 20, 0x38},  {pulse_plays_0_thread, 21, 0xf0},
    {pulse_plays_0_thread, 22, 0xa0},  {pulse_plays_0_thread, 23, 0x3c},
    {pulse_plays_0_line, 0, 0x05},     {pulse_plays_0_newnode, 1, 0x16},
    {pulse_plays_0_newnode, 3, 0x38},  {pulse_plays_0_newnode, 5, 0x16},
    {pulse_plays_0_newnode, 7, 0x38},  {pulse_plays_0_newnode, 8, 0x01},
    {pulse_plays_0_newnode, 12, 0x03}, {pulse_plays_0_newnode, 16, 0x5c},
    {pulse_plays_0_newnode, 20, 0x03}, {pulse_plays_0_newnode, 24, 0x2b},
    {pulse_plays_0_newnode, 28, 0x01}, {pulse_plays_0_newnode, 29, 0x13},
    {pulse_plays_0_newnode, 31, 0x38}, {pulse_plays_0_newnode, 32, 0x04},
    {pulse_plays_0_newnode, 36, 0x1f}, {pulse_plays_0_queue, 1, 0x15},
    {pulse_plays_0_queue, 5, 0x15},    {pulse_plays_0_ticker, 134, 0x01},
    {pulse_plays_0_ticker, 150, 0x00}, {pulse_plays_0_ticker, 191, 0xec},
    {pulse_plays_0_thread, 20, 0xc3},  {pulse_plays_0_thread, 21, 0x9e},
    {pulse_plays_0_thread, 22, 0x1a},  {pulse_plays_0_thread, 23, 0x10},
    {pulse_plays_0_line, 0, 0x03},     {pulse_plays_0_newnode, 1, 0x16},
    {pulse_plays_0_newnode, 3, 0x38},  {pulse_plays_0_newnode, 5, 0x16},
    {pulse_plays_0_newnode, 7, 0x38},  {pulse_plays_0_newnode, 8, 0x01},
    {pulse_plays_0_newnode, 12, 0x02}, {pulse_plays_0_newnode, 16, 0x5b},
    {pulse_plays_0_newnode, 20, 0x02}, {pulse_plays_0_newnode, 24, 0x2a},
    {pulse_plays_0_newnode, 28, 0x01}, {pulse_plays_0_newnode, 29, 0x13},
    {pulse_plays_0_newnode, 31, 0x38}, {pulse_plays_0_newnode, 32, 0x04},
    {pulse_plays_0_newnode, 36, 0x1f}, {pulse_plays_0_queue, 1, 0x15},
    {pulse_plays_0_queue, 5, 0x15},    {pulse_plays_0_ticker, 150, 0x00},
    {pulse_plays_0_ticker, 191, 0xec},
};

enum PulsePlays0Called : uint8_t {
    pulse_plays_0_calls_release,
    pulse_plays_0_calls_release_sound,
    pulse_plays_0_calls_draw,
    pulse_plays_0_calls_draw_text,
    pulse_plays_0_calls_measure,
    pulse_plays_0_calls_set_font,
    pulse_plays_0_calls_play,
    pulse_plays_0_calls_window_release,
    pulse_plays_0_calls_thread_state,
    pulse_plays_0_calls_allocate,
    pulse_plays_0_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PulsePlays0Call {
    PulsePlays0Called called{};
    uint8_t argument_count{};
    PulsePlays0Ref arguments[4]{};
    PulsePlays0Ref result{};
};

inline constexpr PulsePlays0Call pulse_plays_0_calls[] = {
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 16728894}},
     {-1, 0}},
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 4294967295}},
     {-1, 0}},
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 4294967295}},
     {-1, 0}},
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 4294967295}},
     {-1, 0}},
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 4294967295}},
     {-1, 0}},
    {pulse_plays_0_calls_free, 1, {{pulse_plays_0_queue0, 0}}, {-1, 0}},
    {pulse_plays_0_calls_measure,
     4,
     {{-1, 13}, {pulse_plays_0_ticker, 183}, {pulse_plays_0_ticker, 187}, {pulse_plays_0_line, 1}},
     {-1, 0}},
    {pulse_plays_0_calls_set_font,
     3,
     {{pulse_plays_0_ticker, 0}, {-3, 0}, {-1, 4294967295}},
     {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_0_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_allocate, 1, {{-1, 40}}, {pulse_plays_0_newnode, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_allocate, 1, {{-1, 40}}, {pulse_plays_0_newnode, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_allocate, 1, {{-1, 40}}, {pulse_plays_0_newnode, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_allocate, 1, {{-1, 40}}, {pulse_plays_0_newnode, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_thread_state, 0, {}, {pulse_plays_0_thread, 0}},
    {pulse_plays_0_calls_allocate, 1, {{-1, 40}}, {pulse_plays_0_newnode, 0}},
};
// End of reference cases qnzjpzvgmx.

// Reference cases, generated: set hssjkrqkyt, 6 cases. Do not edit by hand.
enum PulsePlays1Buffer : int8_t {
    pulse_plays_1_ticker,
    pulse_plays_1_thread,
    pulse_plays_1_message,
    pulse_plays_1_line,
    pulse_plays_1_newtext,
    pulse_plays_1_newnode,
    pulse_plays_1_queue,
    pulse_plays_1_queue0,
    pulse_plays_1_queue1,
    pulse_plays_1_queue2,
    pulse_plays_1_source,
    pulse_plays_1_source0,
    pulse_plays_1_source1,
    pulse_plays_1_source2,
    pulse_plays_1_global,
    pulse_plays_1_global0,
    pulse_plays_1_global1,
    pulse_plays_1_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PulsePlays1Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct PulsePlays1Case {
    const char* name{};
    PulsePlays1Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_1_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_1_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PulsePlays1Case pulse_plays_1_cases[] = {
    {"move7", {pulse_plays_1_ticker, 0},
     101,     0,
     0,       2,
     2,       0,
     1,       0,
     0,       20,
     6,       75,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       0,
     1,       0,
     0},
    {"move8", {pulse_plays_1_ticker, 0},
     101,     0,
     0,       2,
     2,       0,
     1,       0,
     0,       20,
     6,       72,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       false,
     0,       1,
     1,       0,
     0},
    {"move9", {pulse_plays_1_ticker, 0},
     101,     0,
     0,       2,
     2,       0,
     1,       0,
     0,       20,
     6,       73,
     2,       71,
     72,      0u,
     1u,      1u,
     0u,      0,
     0,       0,
     0,       true,
     2u,      2,
     3,       0,
     3},
    {"move23", {pulse_plays_1_ticker, 0},
     101,      0,
     0,        2,
     2,        0,
     4,        0,
     0,        20,
     6,        73,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        true,
     2u,       5,
     3,        3,
     3},
    {"move30", {pulse_plays_1_ticker, 0},
     101,      0,
     0,        1,
     1,        5,
     3,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        8,
     1,        6,
     1},
    {"move34", {pulse_plays_1_ticker, 0},
     101,      0,
     0,        2,
     8,        0,
     3,        0,
     0,        20,
     6,        40,
     -6,       71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        true,
     2u,       9,
     3,        7,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PulsePlays1Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PulsePlays1Change pulse_plays_1_changes[] = {
    {pulse_plays_1_ticker, 191, 0x49},
    {pulse_plays_1_ticker, 191, 0x46},
    {pulse_plays_1_ticker, 191, 0x47},
    {pulse_plays_1_ticker, 207, 0x00},
    {pulse_plays_1_ticker, 211, 0x00},
    {pulse_plays_1_ticker, 191, 0x47},
    {pulse_plays_1_ticker, 207, 0x00},
    {pulse_plays_1_ticker, 211, 0x00},
    {pulse_plays_1_ticker, 195, 0xfb},
    {pulse_plays_1_ticker, 195, 0xfc},
    {pulse_plays_1_ticker, 207, 0x00},
    {pulse_plays_1_ticker, 211, 0x00},
};

enum PulsePlays1Called : uint8_t {
    pulse_plays_1_calls_release,
    pulse_plays_1_calls_release_sound,
    pulse_plays_1_calls_draw,
    pulse_plays_1_calls_draw_text,
    pulse_plays_1_calls_measure,
    pulse_plays_1_calls_set_font,
    pulse_plays_1_calls_play,
    pulse_plays_1_calls_window_release,
    pulse_plays_1_calls_thread_state,
    pulse_plays_1_calls_allocate,
    pulse_plays_1_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PulsePlays1Call {
    PulsePlays1Called called{};
    uint8_t argument_count{};
    PulsePlays1Ref arguments[1]{};
    PulsePlays1Ref result{};
};

inline constexpr PulsePlays1Call pulse_plays_1_calls[] = {
    {pulse_plays_1_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_1_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_1_calls_play, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_1_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_1_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases hssjkrqkyt.

// Reference cases, generated: set zyzxkntkzp, 4 cases. Do not edit by hand.
enum PulsePlays2Buffer : int8_t {
    pulse_plays_2_ticker,
    pulse_plays_2_thread,
    pulse_plays_2_message,
    pulse_plays_2_line,
    pulse_plays_2_newtext,
    pulse_plays_2_newnode,
    pulse_plays_2_queue,
    pulse_plays_2_queue0,
    pulse_plays_2_queue1,
    pulse_plays_2_queue2,
    pulse_plays_2_source,
    pulse_plays_2_source0,
    pulse_plays_2_source1,
    pulse_plays_2_source2,
    pulse_plays_2_global,
    pulse_plays_2_global0,
    pulse_plays_2_global1,
    pulse_plays_2_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PulsePlays2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct PulsePlays2Case {
    const char* name{};
    PulsePlays2Ref self{};
    int32_t ticker_width{};
    int32_t ticker_n{};
    int32_t ticker_m{};
    int32_t ticker_kind{};
    int32_t ticker_speed{};
    int32_t ticker_time{};
    int32_t ticker_style{};
    int32_t ticker_length{};
    int32_t ticker_capacity{};
    int32_t ticker_w{};
    int32_t ticker_h{};
    int32_t ticker_x{};
    int32_t ticker_y{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    uint8_t ticker_hold{};
    uint8_t ticker_enabled{};
    uint32_t thread_seed{};
    uint8_t line_owners{};
    int32_t queue0_kind{};
    int32_t queue0_style{};
    int32_t global0_kind{};
    int32_t global1_kind{};
    bool plays_written{};
    uint32_t plays_after{};
    /// Index into pulse_plays_2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pulse_plays_2_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PulsePlays2Case pulse_plays_2_cases[] = {
    {"hidden", {pulse_plays_2_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     0,        0,
     0,        20,
     6,        57,
     2,        71,
     72,       0u,
     0u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        0,
     0,        0,
     0},
    {"move26", {pulse_plays_2_ticker, 0},
     101,      0,
     0,        1,
     2,        0,
     5,        0,
     0,        20,
     6,        40,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        0,
     2,        0,
     2},
    {"move39", {pulse_plays_2_ticker, 0},
     101,      0,
     0,        2,
     1,        2,
     2,        0,
     0,        20,
     6,        40,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        false,
     0,        2,
     4,        2,
     2},
    {"move41", {pulse_plays_2_ticker, 0},
     101,      0,
     0,        2,
     2,        0,
     1,        0,
     0,        20,
     6,        73,
     2,        71,
     72,       0u,
     1u,       1u,
     0u,       0,
     0,        0,
     0,        true,
     3u,       6,
     3,        4,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PulsePlays2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PulsePlays2Change pulse_plays_2_changes[] = {
    {pulse_plays_2_ticker, 207, 0x00},
    {pulse_plays_2_ticker, 211, 0x00},
    {pulse_plays_2_ticker, 158, 0x01},
    {pulse_plays_2_ticker, 182, 0x01},
    {pulse_plays_2_ticker, 207, 0x00},
    {pulse_plays_2_ticker, 211, 0x00},
    {pulse_plays_2_ticker, 191, 0x47},
    {pulse_plays_2_ticker, 207, 0x00},
    {pulse_plays_2_ticker, 211, 0x00},
};

enum PulsePlays2Called : uint8_t {
    pulse_plays_2_calls_release,
    pulse_plays_2_calls_release_sound,
    pulse_plays_2_calls_draw,
    pulse_plays_2_calls_draw_text,
    pulse_plays_2_calls_measure,
    pulse_plays_2_calls_set_font,
    pulse_plays_2_calls_play,
    pulse_plays_2_calls_window_release,
    pulse_plays_2_calls_thread_state,
    pulse_plays_2_calls_allocate,
    pulse_plays_2_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PulsePlays2Call {
    PulsePlays2Called called{};
    uint8_t argument_count{};
    PulsePlays2Ref arguments[1]{};
    PulsePlays2Ref result{};
};

inline constexpr PulsePlays2Call pulse_plays_2_calls[] = {
    {pulse_plays_2_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_2_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_2_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_2_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_2_calls_play, 1, {{-1, 72}}, {-1, 0}},
    {pulse_plays_2_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {pulse_plays_2_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
};
// End of reference cases zyzxkntkzp.

// Reference cases, generated: set njvzzyxrhm, 2 cases. Do not edit by hand.
enum ReleaseBuffer : int8_t {
    release_ticker,
    release_thread,
    release_message,
    release_line,
    release_newtext,
    release_newnode,
    release_queue,
    release_queue0,
    release_queue1,
    release_queue2,
    release_source,
    release_source0,
    release_source1,
    release_source2,
    release_global,
    release_global0,
    release_global1,
    release_global2
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseCase {
    const char* name{};
    ReleaseRef self{};
    int32_t ticker_back{};
    int32_t ticker_corners{};
    int32_t ticker_sound{};
    int32_t ticker_alert{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseCase release_cases[] = {
    {"pictures_and_sounds", {release_ticker, 0}, 45, 46, 71, 72, 0, 7},
    {"empty", {release_ticker, 0}, 0, 0, 0, 0, 7, 3},
};

enum ReleaseCalled : uint8_t {
    release_calls_release,
    release_calls_release_sound,
    release_calls_draw,
    release_calls_draw_text,
    release_calls_measure,
    release_calls_set_font,
    release_calls_play,
    release_calls_window_release,
    release_calls_thread_state,
    release_calls_allocate,
    release_calls_free
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseCall {
    ReleaseCalled called{};
    uint8_t argument_count{};
    ReleaseRef arguments[1]{};
    ReleaseRef result{};
};

inline constexpr ReleaseCall release_calls[] = {
    {release_calls_release, 1, {{-1, 46}}, {-1, 0}},
    {release_calls_release, 1, {{-1, 45}}, {-1, 0}},
    {release_calls_release_sound, 1, {{-1, 71}}, {-1, 0}},
    {release_calls_release_sound, 1, {{-1, 72}}, {-1, 0}},
    {release_calls_free, 1, {{release_source, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_queue, 0}}, {-1, 0}},
    {release_calls_window_release, 1, {{release_ticker, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_source, 0}}, {-1, 0}},
    {release_calls_free, 1, {{release_queue, 0}}, {-1, 0}},
    {release_calls_window_release, 1, {{release_ticker, 0}}, {-1, 0}},
};
// End of reference cases njvzzyxrhm.

// The buffers of every block, in the order the descriptions list them.
enum Buffer : int8_t {
    buffer_ticker,
    buffer_thread,
    buffer_message,
    buffer_line,
    buffer_newtext,
    buffer_newnode,
    buffer_queue,
    buffer_queue0,
    buffer_queue1,
    buffer_queue2,
    buffer_source,
    buffer_source0,
    buffer_source1,
    buffer_source2,
    buffer_global,
    buffer_global0,
    buffer_global1,
    buffer_global2
};

// The routines the blocks list as called, in their order. The first eight are the screen's
// services; the program's storage routines are not services here.
enum Service : int64_t {
    service_image_release,
    service_sound_release,
    service_image_draw,
    service_text_draw,
    service_measure,
    service_set_font,
    service_sound_play,
    service_window_release,
    service_thread_state,
    service_allocate,
    service_free
};

constexpr uint32_t ticker_bytes = 215;
constexpr uint32_t host_offset = 0x7a;
constexpr uint32_t queue_sentinel_offset = 0x82;
constexpr uint32_t tips_sentinel_offset = 0x8e;
constexpr uint32_t text_offset = 170;
constexpr uint32_t seed_offset = 20;
constexpr uint32_t node_size = 40;
constexpr uint32_t node_line = 8;
constexpr const char* font_face = "B_Times New Roman (100).gaf";
constexpr const char* shared_text = "news";

/// The slot a buffer of the cases has in the screen's node store.
oa_ref32 slot_of(int buffer) {
    switch (buffer) {
    case buffer_queue:
    case buffer_queue0:
    case buffer_queue1:
    case buffer_queue2:
        return static_cast<oa_ref32>(1 + buffer - buffer_queue);
    case buffer_source:
    case buffer_source0:
    case buffer_source1:
    case buffer_source2:
        return static_cast<oa_ref32>(6 + buffer - buffer_source);
    default:
        return static_cast<oa_ref32>(11 + buffer - buffer_global);
    }
}

/// A short code for a string the screen was given: the shared text, nothing, or other.
int64_t text_code(const char* text) {
    return std::string_view(text) == shared_text ? 1 : std::string_view(text).empty() ? 0 : 2;
}

struct Screen {
    TextTicker ticker{};
    TickerState state{};
    TickerHooks hooks{};
    std::vector<std::vector<int64_t>> calls;
    uint32_t colour{};
    bone::ImageService images{};
    bone::TextService texts{};
    bone::SoundService sounds{};
    bone::Services previous{};

    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    ~Screen() { bone::services_install(previous); }

    TickerNode& node(oa_ref32 id) { return state.nodes.at(id - 1); }

    static Screen& from(void* self) { return *static_cast<Screen*>(self); }

    // The sentinel has a distinct value so a walk one step too far is visible.
    void fill(TickerList& list, uint32_t id, uint32_t count, int32_t kind, int32_t style) {
        list = {0, {}, id, count};
        node(id) = {count ? id + 1 : id, id + count, {17, 1, 90, 18, 41}};
        for (uint32_t i = 1; i <= count; ++i) {
            node(id + i) = {
                i == count ? id : id + i + 1,
                id + i - 1,
                {kind,
                 i + 1,
                 90 + i,
                 style + static_cast<int32_t>(i) - 1,
                 static_cast<uint8_t>(41 + i),
                 {},
                 1,
                 4,
                 31}
            };
        }
        state.strings[0].owners += count;
    }

    Screen(
        uint32_t queued = 0,
        uint32_t tips = 0,
        uint32_t saved = 0,
        int32_t kind = 1,
        int32_t style = 1
    ) {
        state.nodes.resize(18);
        state.strings.resize(12);
        state.strings[0].bytes = shared_text;
        auto& w = ticker.window;
        w.enabled = 1;
        w.left = 8;
        w.top = 9;
        w.width = 101;
        w.height = 15;
        w.font_id = 13;
        ticker.x = 57;
        ticker.y = 2;
        ticker.text_width = 20;
        ticker.text_height = 6;
        ticker.background = 45;
        ticker.corners = 46;
        ticker.tip_sound = 71;
        ticker.alert_sound = 72;
        fill(ticker.queue, 1, queued, kind, style);
        fill(ticker.tips, 6, tips, 1, 2);
        fill(state.announcements, 11, saved, 2, 1);

        images.self = this;
        images.release = [](void* self, bone::Handle image) {
            from(self).calls.push_back({service_image_release, image});
        };
        images.draw = [](
                          void* self, int32_t x, int32_t y, int32_t w, int32_t h, bone::Handle image
                      ) { from(self).calls.push_back({service_image_draw, x, y, w, h, image}); };
        texts.self = this;
        texts.draw_string = [](void* self,
                               bone::Handle font,
                               int32_t x,
                               int32_t y,
                               int32_t w,
                               int32_t h,
                               const char* text,
                               int32_t align) {
            from(self).calls.push_back(
                {service_text_draw, font, x, y, w, h, text_code(text), align}
            );
        };
        texts.measure_string =
            [](void* self, bone::Handle font, int32_t* width, int32_t* height, const char* text) {
                OA_CHECK(width && height && width != height);
                *width = 20;
                *height = 6;
                from(self).calls.push_back({service_measure, font, 1, 1, text_code(text)});
            };
        sounds.self = this;
        sounds.release = [](void* self, bone::Handle sound) {
            from(self).calls.push_back({service_sound_release, sound});
        };
        sounds.play = [](void* self, bone::Handle sound) {
            from(self).calls.push_back({service_sound_play, sound});
        };
        previous = bone::services_install(
            {nullptr, &images, &texts, nullptr, nullptr, nullptr, nullptr, &sounds, nullptr}
        );

        hooks.context = this;
        hooks.shown = [](void*, const KingdomsWindow& window) { return window.enabled; };
        hooks.set_font = [](void* self, KingdomsWindow& window, const char* face, uint32_t colour) {
            auto& screen = from(self);
            screen.calls.push_back(
                {service_set_font,
                 &window == &screen.ticker.window ? 1 : 9,
                 std::string_view(face) == font_face ? 0 : 9,
                 colour}
            );
            screen.colour = colour;
            window.font_id = 51;
        };
        hooks.release_window = [](void* self, KingdomsWindow& window) {
            auto& screen = from(self);
            OA_CHECK(
                &window == &screen.ticker.window && !screen.ticker.queue.sentinel &&
                !screen.ticker.tips.sentinel
            );
            screen.calls.push_back({service_window_release, 1});
            window.font_id = -1;
        };
    }
};

/// A message from the two words the cases keep of it, up to its end.
std::string message_of(uint32_t first, uint32_t second) {
    std::array<char, 9> bytes{};
    std::memcpy(bytes.data(), &first, 4);
    std::memcpy(bytes.data() + 4, &second, 4);
    return bytes.data();
}

/// What a case's call changed in the buffers, as the block lists it.
template <typename Change>
struct Rows {
    std::span<const Change> rows;

    bool any(int buffer) const {
        return std::any_of(rows.begin(), rows.end(), [&](const Change& r) {
            return r.buffer == buffer;
        });
    }

    bool touches(int buffer, uint32_t first, uint32_t last) const {
        return std::any_of(rows.begin(), rows.end(), [&](const Change& r) {
            return r.buffer == buffer && r.offset >= first && r.offset < last;
        });
    }

    uint8_t byte(int buffer, uint32_t offset, uint8_t before) const {
        for (auto& r : rows)
            if (r.buffer == buffer && r.offset == offset)
                before = r.value;
        return before;
    }

    uint32_t word(int buffer, uint32_t offset, uint32_t before) const {
        for (uint32_t i = 0; i < 4; ++i) {
            const auto b = byte(buffer, offset + i, static_cast<uint8_t>(before >> (8 * i)));
            before = (before & ~(0xffu << (8 * i))) | (static_cast<uint32_t>(b) << (8 * i));
        }
        return before;
    }
};

/// The services a call row names, as the screen logs them. Arguments that are plain numbers
/// stay as they are, a reference to the game's own data is nothing, and any other reference
/// is one, which is what the screen logs for the text "news" and for a pointer it was given.
template <typename Call>
std::vector<std::vector<int64_t>> expected_calls(std::span<const Call> calls) {
    std::vector<std::vector<int64_t>> expected;
    for (auto& call : calls) {
        if (static_cast<int64_t>(call.called) >= service_thread_state)
            continue;
        std::vector<int64_t> row{static_cast<int64_t>(call.called)};
        for (int i = 0; i < call.argument_count; ++i) {
            const auto& a = call.arguments[i];
            row.push_back(a.buffer == -1 ? a.offset : a.buffer == -3 ? 0 : 1);
        }
        expected.push_back(row);
    }
    return expected;
}

#define CASE_CHECK(condition)                                                                      \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "case %s: ", name);                                               \
            ::oa::test::report_failed_check(__FILE__, __LINE__, #condition);                       \
        }                                                                                          \
    } while (false)

/// Everything a recorded call that changes the ticker says about the screen afterwards:
/// the record's bytes, the services used, the line added to a list and where, the freed
/// nodes, the text's owners and the draws taken from the random stream.
template <typename Change, typename Call>
void verify(
    Screen& s,
    const char* name,
    std::span<const Change> changes,
    std::span<const Call> calls,
    const TextTicker& before,
    uint32_t seed,
    uint32_t owners,
    const TickerList& list,
    int list_buffer,
    bool made
) {
    const Rows<Change> rows{changes};
    using Bytes = std::array<uint8_t, ticker_bytes>;
    auto expected = std::bit_cast<Bytes>(before);
    auto actual = std::bit_cast<Bytes>(s.ticker);
    for (auto& r : changes)
        if (r.buffer == buffer_ticker)
            expected.at(r.offset) = r.value;
    // References are slots here and addresses in the cases: the lists' ends, the host and the
    // current text are checked by what they stand for.
    for (const auto start : {host_offset, queue_sentinel_offset, tips_sentinel_offset, text_offset})
        for (uint32_t i = 0; i < 4; ++i)
            expected.at(start + i) = actual.at(start + i) = 0;
    CASE_CHECK(actual == expected);
    for (uint32_t i = 0; i < ticker_bytes; ++i)
        if (actual[i] != expected[i])
            std::fprintf(
                stderr,
                "case %s: record byte %u is 0x%02x, not 0x%02x\n",
                name,
                i,
                actual[i],
                expected[i]
            );
    CASE_CHECK(s.ticker.queue.sentinel == before.queue.sentinel);
    CASE_CHECK(s.ticker.tips.sentinel == before.tips.sentinel);
    // A line has text exactly when it has a length.
    CASE_CHECK((s.ticker.current.text != 0) == (s.ticker.current.length != 0));

    CASE_CHECK(s.calls == expected_calls(calls));

    // The program keeps one less than the count of owners.
    const auto owners_after = rows.byte(buffer_line, 0, static_cast<uint8_t>(owners)) + 1u;
    CASE_CHECK(s.state.strings[0].owners == owners_after);

    if (rows.any(buffer_newnode)) {
        std::array<uint8_t, node_size> image{};
        for (auto& r : changes)
            if (r.buffer == buffer_newnode)
                image.at(r.offset) = r.value;
        const auto field = [&](uint32_t offset) {
            uint32_t value = 0;
            std::memcpy(&value, image.data() + offset, 4);
            return value;
        };
        const auto& head = s.node(list.sentinel);
        const auto id = rows.touches(list_buffer, 0, 4) ? head.next : head.previous;
        const auto& line = s.node(id).line;
        CASE_CHECK(static_cast<uint32_t>(line.kind) == field(node_line));
        CASE_CHECK(line.speed == field(node_line + 4));
        CASE_CHECK(line.countdown == field(node_line + 8));
        CASE_CHECK(static_cast<uint32_t>(line.style) == field(node_line + 12));
        // A line made here has a byte of its allocator, which a line made here does not take from anywhere.
        CASE_CHECK(made || line.allocator == image.at(node_line + 16));
        CASE_CHECK(line.length == field(32) && line.capacity == field(36));
        CASE_CHECK((line.text != 0) == (line.length != 0));
        if (line.text) {
            const auto& string = s.state.strings.at(line.text - 1);
            if (rows.any(buffer_newtext)) {
                std::string text;
                std::array<uint8_t, 64> own{};
                for (auto& r : changes)
                    if (r.buffer == buffer_newtext)
                        own.at(r.offset) = r.value;
                for (size_t i = 1; i < own.size() && own[i]; ++i)
                    text += static_cast<char>(own[i]);
                CASE_CHECK(string.bytes == text && string.owners == own[0] + 1u);
            } else {
                CASE_CHECK(line.text == 1 && string.bytes == shared_text);
            }
        }
    }

    for (auto& call : calls)
        if (static_cast<int64_t>(call.called) == service_free)
            CASE_CHECK(!s.node(slot_of(call.arguments[0].buffer)).next);
    // The list is whole in both directions and has as many lines as it says.
    {
        uint32_t seen = 0;
        auto id = list.sentinel;
        for (auto next = s.node(id).next; next != list.sentinel && seen <= list.count;
             next = s.node(next).next) {
            CASE_CHECK(s.node(next).previous == id);
            id = next;
            ++seen;
        }
        CASE_CHECK(seen == list.count && s.node(list.sentinel).previous == id);
    }

    uint32_t stream = rows.word(buffer_thread, seed_offset, seed);
    CASE_CHECK(oa::base::rand15::rand15_step(&stream) == oa::base::rand15::rand15());
}

template <typename Case, typename Call, size_t Cases, size_t Calls>
void run_draw(const Case (&cases)[Cases], const Call (&calls)[Calls]) {
    for (auto& c : cases) {
        const char* name = c.name;
        Screen s;
        auto& t = s.ticker;
        t.current.kind = c.ticker_kind;
        t.current.text = c.ticker_text.buffer == buffer_line ? 1 : 0;
        t.background = c.ticker_back;
        t.corners = c.ticker_corners;
        t.window.enabled = c.ticker_enabled;
        CASE_CHECK(draw_text_ticker(t, s.state, s.hooks) == c.result);
        CASE_CHECK(s.calls == expected_calls(std::span(calls).subspan(c.first_call, c.call_count)));
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_click(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        Screen s(static_cast<uint32_t>(c.ticker_n), static_cast<uint32_t>(c.ticker_m));
        s.ticker.current = {
            c.ticker_kind,
            static_cast<uint32_t>(c.ticker_speed),
            static_cast<uint32_t>(c.ticker_time)
        };
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        CASE_CHECK(click_text_ticker(s.ticker, s.state, c.unused) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.ticker.queue,
            buffer_queue,
            false
        );
        CASE_CHECK(s.state.announcements.count == 0);
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_enqueue(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        Screen s(static_cast<uint32_t>(c.ticker_n));
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        const auto text = message_of(c.message_word0, c.message_word1);
        CASE_CHECK(queue_ticker_line(s.ticker, s.state, c.mode, text.c_str()) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.ticker.queue,
            buffer_queue,
            true
        );
        CASE_CHECK(s.state.announcements.count == 0);
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_publish(
    const Case (&cases)[Cases], const Change (&changes)[Changes], const Call (&calls)[Calls]
) {
    for (auto& c : cases) {
        const char* name = c.name;
        const uint32_t saved = (c.global0_kind ? 1u : 0u) + (c.global1_kind ? 1u : 0u);
        Screen s(0, 0, saved);
        if (saved && !c.global0_length) {
            // The first saved announcement has no text.
            auto& line = s.node(12).line;
            line.text = line.length = line.capacity = 0;
        }
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = s.ticker;
        const auto text = message_of(c.message_word0, c.message_word1);
        CASE_CHECK(save_ticker_announcement(s.state, c.mode, text.c_str()) == c.result);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            s.state.announcements,
            buffer_global,
            true
        );
        CASE_CHECK(s.state.announcements.count == (c.total_written ? c.total_after : saved));
    }
}

template <typename Case, typename Change, typename Call, size_t Cases, size_t Changes, size_t Calls>
void run_pulse(
    const Case (&cases)[Cases],
    const Change (&changes)[Changes],
    const Call (&calls)[Calls],
    int32_t plays
) {
    for (auto& c : cases) {
        const char* name = c.name;
        const auto queued = static_cast<uint32_t>(c.ticker_n);
        const uint32_t saved = (c.global0_kind ? 1u : 0u) + (c.global1_kind ? 1u : 0u);
        Screen s(
            queued,
            static_cast<uint32_t>(c.ticker_m),
            saved,
            queued ? c.queue0_kind : 1,
            queued ? c.queue0_style : 1
        );
        auto& t = s.ticker;
        t.window.width = c.ticker_width;
        t.window.enabled = c.ticker_enabled;
        t.text_width = c.ticker_w;
        t.text_height = c.ticker_h;
        t.x = c.ticker_x;
        t.y = c.ticker_y;
        t.held = c.ticker_hold;
        t.tip_sound = c.ticker_sound;
        t.alert_sound = c.ticker_alert;
        t.current = {
            c.ticker_kind,
            static_cast<uint32_t>(c.ticker_speed),
            static_cast<uint32_t>(c.ticker_time),
            c.ticker_style
        };
        if (c.ticker_length) {
            t.current.text = 1;
            t.current.length = static_cast<uint32_t>(c.ticker_length);
            t.current.capacity = static_cast<uint32_t>(c.ticker_capacity);
        }
        s.state.alerts_played = plays;
        s.state.strings[0].owners = c.line_owners + 1u;
        oa::base::rand15::rand15_seed(c.thread_seed);
        const auto before = t;
        gui_layout_text_line(t, s.state, s.hooks);
        verify<Change, Call>(
            s,
            name,
            std::span(changes).subspan(c.first_change, c.change_count),
            std::span(calls).subspan(c.first_call, c.call_count),
            before,
            c.thread_seed,
            c.line_owners,
            t.queue,
            buffer_queue,
            false
        );
        CASE_CHECK(
            s.state.alerts_played == (c.plays_written ? static_cast<int32_t>(c.plays_after) : plays)
        );
        CASE_CHECK(s.state.announcements.count == saved);
    }
}

void test_recorded() {
    run_draw(draw_cases, draw_calls);
    for (auto& c : release_cases) {
        const char* name = c.name;
        Screen s;
        s.ticker.background = c.ticker_back;
        s.ticker.corners = c.ticker_corners;
        s.ticker.tip_sound = c.ticker_sound;
        s.ticker.alert_sound = c.ticker_alert;
        destroy_text_ticker(s.ticker, s.state, s.hooks);
        const auto rows = std::span(release_calls).subspan(c.first_call, c.call_count);
        CASE_CHECK(s.calls == expected_calls(rows));
        for (auto& call : rows)
            if (static_cast<int64_t>(call.called) == service_free)
                CASE_CHECK(!s.node(slot_of(call.arguments[0].buffer)).next);
    }
    run_click(click_cases, click_changes, click_calls);
    run_enqueue(enqueue_cases, enqueue_changes, enqueue_calls);
    run_publish(publish_cases, publish_changes, publish_calls);
    run_pulse(pulse_plays_0_cases, pulse_plays_0_changes, pulse_plays_0_calls, 0);
    run_pulse(pulse_plays_1_cases, pulse_plays_1_changes, pulse_plays_1_calls, 1);
    run_pulse(pulse_plays_2_cases, pulse_plays_2_changes, pulse_plays_2_calls, 2);
}

/// Closing a ticker with lines in both lists frees every line and its text.
void test_release() {
    Screen s(2, 2);
    auto& t = s.ticker;
    t.current.text = 1;
    t.current.length = 4;
    t.current.capacity = 31;
    ++s.state.strings[0].owners;
    destroy_text_ticker(t, s.state, s.hooks);
    const std::vector<std::vector<int64_t>> expected{
        {service_image_release, 46},
        {service_image_release, 45},
        {service_sound_release, 71},
        {service_sound_release, 72},
        {service_window_release, 1}
    };
    OA_CHECK(s.calls == expected);
    OA_CHECK(!t.current.text && !t.current.length && !t.current.capacity);
    OA_CHECK(t.queue.count == 0 && t.tips.count == 0);
    OA_CHECK(!s.state.strings[0].owners && s.state.strings[0].bytes.empty());
    for (auto id : {1, 2, 3, 6, 7, 8})
        OA_CHECK(!s.node(id).next && !s.node(id).previous && !s.node(id).line.text);
    OA_CHECK(t.corners == 46 && t.background == 45 && t.tip_sound == 71 && t.alert_sound == 72);
}

/// Lines keep coming past the storage the screen gave: both stores grow and the list stays whole.
void test_growth() {
    Screen s;
    s.state.nodes.resize(11);
    s.state.strings.resize(2);
    s.state.strings[0].owners = 0;
    for (int i = 0; i < 20; ++i)
        OA_CHECK(
            queue_ticker_line(s.ticker, s.state, 2, ("line " + std::to_string(i)).c_str()) == 1
        );
    OA_CHECK(s.ticker.queue.count == 20);
    OA_CHECK(s.state.nodes.size() > 11 && s.state.strings.size() > 2);
    auto id = s.node(1).next;
    for (int i = 19; i >= 0; --i) {
        const auto& n = s.node(id);
        OA_CHECK(s.node(n.next).previous == id);
        OA_CHECK(s.state.strings.at(n.line.text - 1).bytes == "line " + std::to_string(i));
        id = n.next;
    }
    OA_CHECK(id == 1);
}

/// A text with the most owners is copied into a new string, which the store grows to hold.
void test_copy_grows() {
    Screen s(0, 1);
    s.state.strings.resize(1);
    s.state.strings[0].owners = 255;
    OA_CHECK(click_text_ticker(s.ticker, s.state, 0) == 1);
    OA_CHECK(s.state.strings.size() == 2 && s.state.strings[1].owners == 1);
    OA_CHECK(s.state.strings[1].bytes == shared_text && s.state.strings[0].owners == 255);
    OA_CHECK(s.node(s.node(1).next).line.text == 2);
}

#ifndef _WIN32
/// Runs a call that must end the program and returns what it wrote before.
std::string died_writing(void (*body)()) {
    int channel[2]{};
    if (pipe(channel) != 0) {
        OA_CHECK(false);
        return {};
    }
    std::fflush(nullptr);
    const auto child = fork();
    if (child == 0) {
        close(channel[0]);
        if (dup2(channel[1], STDERR_FILENO) < 0)
            _exit(1);
        close(channel[1]);
        body();
        _exit(0);
    }
    close(channel[1]);
    OA_CHECK(child > 0);
    char message[128]{};
    if (child > 0) {
        int status = 0;
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        OA_CHECK(read(channel[0], message, sizeof(message) - 1) > 0);
    }
    close(channel[0]);
    return message;
}

void queue_when_nodes_full() {
    Screen s;
    s.state.nodes.resize(1);
    s.state.limit = 1;
    queue_ticker_line(s.ticker, s.state, 2, "");
}

void queue_when_strings_full() {
    Screen s;
    s.state.strings.resize(1);
    s.state.strings[0].owners = 1;
    s.state.limit = 1;
    queue_ticker_line(s.ticker, s.state, 2, "text");
}

void queue_into_missing_slot() {
    Screen s;
    s.state.nodes.resize(3);
    s.ticker.queue.sentinel = 6;
    queue_ticker_line(s.ticker, s.state, 2, "");
}

void test_storage_limits() {
    OA_CHECK(died_writing(queue_when_nodes_full) == "ticker lines full\n");
    OA_CHECK(died_writing(queue_when_strings_full) == "ticker strings full\n");
    OA_CHECK(died_writing(queue_into_missing_slot) == "invalid ticker slot\n");
}
#endif

} // namespace

int main() {
    // A one-pulse change to either interval leaves the same 15-bit draws eligible.
    OA_CHECK(ticker_alert_interval == 2000.0f);
    OA_CHECK(ticker_tip_interval == 8000.0f);
    OA_CHECK(ticker_store_limit == 65536);
#ifndef _WIN32
    test_storage_limits();
#endif
    test_recorded();
    test_release();
    test_growth();
    test_copy_grows();
    return oa::test::check_exit_status();
}
