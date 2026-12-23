// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Frame locks, masked cursors, grouped row copies and texture level placement.

#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

// Reference cases, generated: set gmzpgzsqgh, 9 cases. Do not edit by hand.
enum BeginFrameBuffer : int8_t {
    begin_frame_backend,
    begin_frame_table,
    begin_frame_display,
    begin_frame_src,
    begin_frame_alt,
    begin_frame_dst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BeginFrameCase {
    BeginFrameRef self{};
    int32_t backend_width{};
    int32_t backend_height{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    int32_t backend_hot_x{};
    int32_t backend_hot_y{};
    int32_t backend_x{};
    int32_t backend_y{};
    /// Bit pattern.
    uint32_t backend_sx{};
    /// Bit pattern.
    uint32_t backend_sy{};
    uint8_t backend_active{};
    uint8_t backend_marked{};
    uint8_t backend_saved{};
    BeginFrameRef backend_picture{};
    BeginFrameRef backend_mask{};
    BeginFrameRef backend_under{};
    BeginFrameRef backend_surface{};
    BeginFrameRef display_calls{};
    uint16_t src_data[20]{};
    uint16_t alt_data[20]{};
    uint32_t exchange_fn{};
    uint32_t wait_fn{};
    uint32_t signal_fn{};
    uint32_t owner{};
    uint32_t event{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into begin_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into begin_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BeginFrameCase begin_frame_cases[] = {
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     0,
     15,
     0,
     5},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     15,
     0,
     5,
     3},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     1,
     4,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     15,
     11,
     8,
     5},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     0u,
     0u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     26,
     1,
     13,
     3},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 0},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     27,
     1,
     16,
     3},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     2u,
     0u,
     0u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     28,
     16,
     19,
     5},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     2u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     4660u,
     345u,
     false,
     0,
     44,
     16,
     24,
     3},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     17185u,
     345u,
     true,
     0u,
     60,
     15,
     27,
     7},
    {{begin_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 11},
     {begin_frame_alt, 0},
     {begin_frame_dst, 0},
     {begin_frame_display, 0},
     {begin_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     75,
     1,
     34,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BeginFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BeginFrameChange begin_frame_changes[] = {
    {begin_frame_backend, 31, 0x01}, {begin_frame_src, 16, 0x03},
    {begin_frame_src, 17, 0x80},     {begin_frame_src, 28, 0x07},
    {begin_frame_src, 29, 0x00},     {begin_frame_src, 30, 0x00},
    {begin_frame_src, 31, 0x80},     {begin_frame_dst, 0, 0xff},
    {begin_frame_dst, 1, 0xff},      {begin_frame_dst, 2, 0x77},
    {begin_frame_dst, 3, 0x00},      {begin_frame_dst, 6, 0xed},
    {begin_frame_dst, 7, 0xfe},      {begin_frame_dst, 8, 0xff},
    {begin_frame_dst, 9, 0x00},      {begin_frame_backend, 31, 0x01},
    {begin_frame_src, 24, 0x03},     {begin_frame_src, 25, 0x80},
    {begin_frame_src, 28, 0x0d},     {begin_frame_src, 29, 0x00},
    {begin_frame_dst, 0, 0xe0},      {begin_frame_dst, 1, 0x7f},
    {begin_frame_dst, 2, 0xcd},      {begin_frame_dst, 3, 0xab},
    {begin_frame_dst, 4, 0xed},      {begin_frame_dst, 5, 0xfe},
    {begin_frame_backend, 31, 0x01}, {begin_frame_backend, 31, 0x01},
    {begin_frame_backend, 31, 0x01}, {begin_frame_backend, 325, 0x01},
    {begin_frame_src, 16, 0x03},     {begin_frame_src, 17, 0x80},
    {begin_frame_src, 28, 0x07},     {begin_frame_src, 29, 0x00},
    {begin_frame_src, 30, 0x00},     {begin_frame_src, 31, 0x80},
    {begin_frame_dst, 0, 0xff},      {begin_frame_dst, 1, 0xff},
    {begin_frame_dst, 2, 0x77},      {begin_frame_dst, 3, 0x00},
    {begin_frame_dst, 6, 0xed},      {begin_frame_dst, 7, 0xfe},
    {begin_frame_dst, 8, 0xff},      {begin_frame_dst, 9, 0x00},
    {begin_frame_backend, 31, 0x01}, {begin_frame_backend, 325, 0x01},
    {begin_frame_src, 16, 0x03},     {begin_frame_src, 17, 0x80},
    {begin_frame_src, 28, 0x07},     {begin_frame_src, 29, 0x00},
    {begin_frame_src, 30, 0x00},     {begin_frame_src, 31, 0x80},
    {begin_frame_dst, 0, 0xff},      {begin_frame_dst, 1, 0xff},
    {begin_frame_dst, 2, 0x77},      {begin_frame_dst, 3, 0x00},
    {begin_frame_dst, 6, 0xed},      {begin_frame_dst, 7, 0xfe},
    {begin_frame_dst, 8, 0xff},      {begin_frame_dst, 9, 0x00},
    {begin_frame_backend, 31, 0x01}, {begin_frame_src, 16, 0x03},
    {begin_frame_src, 17, 0x80},     {begin_frame_src, 28, 0x07},
    {begin_frame_src, 29, 0x00},     {begin_frame_src, 30, 0x00},
    {begin_frame_src, 31, 0x80},     {begin_frame_dst, 0, 0xff},
    {begin_frame_dst, 1, 0xff},      {begin_frame_dst, 2, 0x77},
    {begin_frame_dst, 3, 0x00},      {begin_frame_dst, 6, 0xed},
    {begin_frame_dst, 7, 0xfe},      {begin_frame_dst, 8, 0xff},
    {begin_frame_dst, 9, 0x00},      {begin_frame_backend, 31, 0x01},
};

enum BeginFrameCalled : uint8_t {
    begin_frame_calls_exchange,
    begin_frame_calls_wait,
    begin_frame_calls_signal,
    begin_frame_calls_lock,
    begin_frame_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BeginFrameCall {
    BeginFrameCalled called{};
    uint8_t argument_count{};
    BeginFrameRef arguments[5]{};
    BeginFrameRef result{};
};

inline constexpr BeginFrameCall begin_frame_calls[] = {
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {begin_frame_calls_unlock, 2, {{begin_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {begin_frame_calls_unlock, 2, {{begin_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {begin_frame_calls_unlock, 2, {{begin_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {begin_frame_calls_unlock, 2, {{begin_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 17185}},
    {begin_frame_calls_wait, 2, {{-1, 345}, {-1, 4294967295}}, {-1, 0}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {begin_frame_calls_unlock, 2, {{begin_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {begin_frame_calls_lock,
     5,
     {{begin_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967295}},
    {begin_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {begin_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
};

// End of reference cases gmzpgzsqgh.
// Reference cases, generated: set vnmmpktsyw, 5 cases. Do not edit by hand.
enum BitsBuffer : int8_t { bits_backend, bits_output };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BitsCase {
    BitsRef self{};
    BitsRef stride{};
    int32_t backend_width{};
    int32_t backend_depth{};
    BitsRef backend_pixels{};
    BitsRef result{};
    /// Index into bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BitsCase bits_cases[] = {
    {{bits_backend, 0}, {bits_output, 0}, 7, 16, {-1, 4321}, {-1, 4321}, 0, 4},
    {{bits_backend, 0}, {bits_output, 0}, 19, -15, {-1, 7654}, {-1, 7654}, 4, 4},
    {{bits_backend, 0}, {bits_output, 0}, 3, 7, {-1, 0}, {-1, 0}, 8, 4},
    {{bits_backend, 0}, {bits_output, 0}, 2147483647, 24, {-1, 99}, {-1, 99}, 12, 4},
    {{bits_backend, 0}, {bits_output, 0}, -4, 31, {-1, 123}, {-1, 123}, 16, 4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BitsChange bits_changes[] = {
    {bits_output, 0, 0x0e}, {bits_output, 1, 0x00}, {bits_output, 2, 0x00}, {bits_output, 3, 0x00},
    {bits_output, 0, 0xed}, {bits_output, 1, 0xff}, {bits_output, 2, 0xff}, {bits_output, 3, 0xff},
    {bits_output, 0, 0x00}, {bits_output, 1, 0x00}, {bits_output, 2, 0x00}, {bits_output, 3, 0x00},
    {bits_output, 0, 0xfd}, {bits_output, 1, 0xff}, {bits_output, 2, 0xff}, {bits_output, 3, 0x7f},
    {bits_output, 0, 0xf4}, {bits_output, 1, 0xff}, {bits_output, 2, 0xff}, {bits_output, 3, 0xff},
};

// End of reference cases vnmmpktsyw.
// Reference cases, generated: set sqqxwvtnjw, 9 cases. Do not edit by hand.
enum EndFrameBuffer : int8_t {
    end_frame_backend,
    end_frame_table,
    end_frame_display,
    end_frame_src,
    end_frame_alt,
    end_frame_dst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndFrameRef {
    int8_t buffer{};
    int64_t offset{};
};

struct EndFrameCase {
    EndFrameRef self{};
    int32_t backend_width{};
    int32_t backend_height{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    int32_t backend_hot_x{};
    int32_t backend_hot_y{};
    int32_t backend_x{};
    int32_t backend_y{};
    /// Bit pattern.
    uint32_t backend_sx{};
    /// Bit pattern.
    uint32_t backend_sy{};
    uint8_t backend_active{};
    uint8_t backend_marked{};
    uint8_t backend_saved{};
    EndFrameRef backend_picture{};
    EndFrameRef backend_mask{};
    EndFrameRef backend_under{};
    EndFrameRef backend_surface{};
    EndFrameRef display_calls{};
    uint16_t src_data[20]{};
    uint16_t alt_data[20]{};
    uint32_t exchange_fn{};
    uint32_t wait_fn{};
    uint32_t signal_fn{};
    uint32_t owner{};
    uint32_t event{};
    bool owner_written{};
    uint32_t owner_after{};
    /// Index into end_frame_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into end_frame_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr EndFrameCase end_frame_cases[] = {
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     0,
     9,
     0,
     5},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     0u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     9,
     0,
     5,
     3},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     1,
     4,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     9,
     7,
     8,
     5},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     0u,
     1u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     16,
     1,
     13,
     3},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 0},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     17,
     1,
     16,
     3},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     2u,
     1u,
     0u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     18,
     1,
     19,
     5},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     2u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     4660u,
     345u,
     false,
     0,
     19,
     9,
     24,
     3},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     17185u,
     345u,
     true,
     0u,
     28,
     9,
     27,
     7},
    {{end_frame_backend, 0},
     4,
     3,
     3,
     2,
     1,
     2,
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     1u,
     1u,
     1u,
     {-1, 11},
     {end_frame_alt, 0},
     {end_frame_dst, 0},
     {end_frame_display, 0},
     {end_frame_table, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32771u, 0u, 13u, 7u, 32768u, 1u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     131840u,
     132096u,
     132352u,
     0u,
     345u,
     false,
     0,
     37,
     1,
     34,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct EndFrameChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr EndFrameChange end_frame_changes[] = {
    {end_frame_backend, 31, 0x00}, {end_frame_src, 16, 0xa5},     {end_frame_src, 17, 0xa5},
    {end_frame_src, 18, 0xa5},     {end_frame_src, 19, 0xa5},     {end_frame_src, 28, 0xa5},
    {end_frame_src, 29, 0xa5},     {end_frame_src, 30, 0xa5},     {end_frame_src, 31, 0xa5},
    {end_frame_backend, 31, 0x00}, {end_frame_src, 24, 0xa5},     {end_frame_src, 25, 0xa5},
    {end_frame_src, 26, 0xa5},     {end_frame_src, 27, 0xa5},     {end_frame_src, 28, 0xa5},
    {end_frame_src, 29, 0xa5},     {end_frame_backend, 31, 0x00}, {end_frame_backend, 31, 0x00},
    {end_frame_backend, 31, 0x00}, {end_frame_backend, 31, 0x00}, {end_frame_src, 16, 0xa5},
    {end_frame_src, 17, 0xa5},     {end_frame_src, 18, 0xa5},     {end_frame_src, 19, 0xa5},
    {end_frame_src, 28, 0xa5},     {end_frame_src, 29, 0xa5},     {end_frame_src, 30, 0xa5},
    {end_frame_src, 31, 0xa5},     {end_frame_backend, 31, 0x00}, {end_frame_src, 16, 0xa5},
    {end_frame_src, 17, 0xa5},     {end_frame_src, 18, 0xa5},     {end_frame_src, 19, 0xa5},
    {end_frame_src, 28, 0xa5},     {end_frame_src, 29, 0xa5},     {end_frame_src, 30, 0xa5},
    {end_frame_src, 31, 0xa5},     {end_frame_backend, 31, 0x00},
};

enum EndFrameCalled : uint8_t {
    end_frame_calls_exchange,
    end_frame_calls_wait,
    end_frame_calls_signal,
    end_frame_calls_lock,
    end_frame_calls_unlock
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct EndFrameCall {
    EndFrameCalled called{};
    uint8_t argument_count{};
    EndFrameRef arguments[5]{};
    EndFrameRef result{};
};

inline constexpr EndFrameCall end_frame_calls[] = {
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {end_frame_calls_unlock, 2, {{end_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 1}},
    {end_frame_calls_unlock, 2, {{end_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {end_frame_calls_unlock, 2, {{end_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 4660}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {end_frame_calls_unlock, 2, {{end_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 17185}},
    {end_frame_calls_wait, 2, {{-1, 345}, {-1, 4294967295}}, {-1, 0}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 0}},
    {end_frame_calls_unlock, 2, {{end_frame_display, 0}, {-1, 0}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 4660}}, {-1, 0}},
    {end_frame_calls_lock,
     5,
     {{end_frame_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 4294967295}},
    {end_frame_calls_exchange, 2, {{-3, 0}, {-1, 0}}, {-1, 4660}},
    {end_frame_calls_signal, 1, {{-1, 345}}, {-1, 1}},
};

// End of reference cases sqqxwvtnjw.
// Reference cases, generated: set nmjxkvxhtt, 6 cases. Do not edit by hand.
enum GetBitsBuffer : int8_t {
    get_bits_backend,
    get_bits_table,
    get_bits_display,
    get_bits_output,
    get_bits_stride
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GetBitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GetBitsCase {
    GetBitsRef self{};
    uint8_t request{};
    GetBitsRef pixel_out{};
    GetBitsRef pitch_out{};
    int32_t backend_width{};
    uint8_t backend_active{};
    GetBitsRef backend_pixels{};
    GetBitsRef backend_surface{};
    GetBitsRef display_calls{};
    uint8_t result{};
    /// Index into get_bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into get_bits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GetBitsCase get_bits_cases[] = {
    {{get_bits_backend, 0},
     1u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     1u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     1u,
     0,
     8,
     0,
     1},
    {{get_bits_backend, 0},
     3u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     2u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     1u,
     8,
     8,
     1,
     1},
    {{get_bits_backend, 0},
     1u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     0u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     1u,
     16,
     8,
     2,
     0},
    {{get_bits_backend, 0},
     0u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     1u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     1u,
     24,
     8,
     2,
     0},
    {{get_bits_backend, 0},
     1u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     1u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     0u,
     32,
     0,
     2,
     1},
    {{get_bits_backend, 0},
     0u,
     {get_bits_output, 0},
     {get_bits_stride, 0},
     9,
     0u,
     {-1, 787},
     {get_bits_display, 0},
     {get_bits_table, 0},
     1u,
     32,
     8,
     3,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GetBitsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GetBitsChange get_bits_changes[] = {
    {get_bits_output, 0, 0x8d}, {get_bits_output, 1, 0x03}, {get_bits_output, 2, 0x00},
    {get_bits_output, 3, 0x00}, {get_bits_stride, 0, 0xfa}, {get_bits_stride, 1, 0xff},
    {get_bits_stride, 2, 0xff}, {get_bits_stride, 3, 0xff}, {get_bits_output, 0, 0x28},
    {get_bits_output, 1, 0x03}, {get_bits_output, 2, 0x00}, {get_bits_output, 3, 0x00},
    {get_bits_stride, 0, 0x09}, {get_bits_stride, 1, 0x00}, {get_bits_stride, 2, 0x00},
    {get_bits_stride, 3, 0x00}, {get_bits_output, 0, 0x13}, {get_bits_output, 1, 0x03},
    {get_bits_output, 2, 0x00}, {get_bits_output, 3, 0x00}, {get_bits_stride, 0, 0x09},
    {get_bits_stride, 1, 0x00}, {get_bits_stride, 2, 0x00}, {get_bits_stride, 3, 0x00},
    {get_bits_output, 0, 0x13}, {get_bits_output, 1, 0x03}, {get_bits_output, 2, 0x00},
    {get_bits_output, 3, 0x00}, {get_bits_stride, 0, 0x09}, {get_bits_stride, 1, 0x00},
    {get_bits_stride, 2, 0x00}, {get_bits_stride, 3, 0x00}, {get_bits_output, 0, 0x13},
    {get_bits_output, 1, 0x03}, {get_bits_output, 2, 0x00}, {get_bits_output, 3, 0x00},
    {get_bits_stride, 0, 0x09}, {get_bits_stride, 1, 0x00}, {get_bits_stride, 2, 0x00},
    {get_bits_stride, 3, 0x00},
};

enum GetBitsCalled : uint8_t { get_bits_calls_lock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GetBitsCall {
    GetBitsCalled called{};
    uint8_t argument_count{};
    GetBitsRef arguments[5]{};
    GetBitsRef result{};
};

inline constexpr GetBitsCall get_bits_calls[] = {
    {get_bits_calls_lock, 5, {{get_bits_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 0}},
    {get_bits_calls_lock, 5, {{get_bits_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}}, {-1, 1}},
    {get_bits_calls_lock,
     5,
     {{get_bits_display, 0}, {-1, 0}, {-2, 0}, {-1, 1}, {-1, 0}},
     {-1, 2147483648}},
};

// End of reference cases nmjxkvxhtt.
// Reference cases, generated: set vgxtvknkqq, 13 cases. Do not edit by hand.
enum MaskedBuffer : int8_t { masked_backend, masked_picture, masked_src, masked_alt, masked_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MaskedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MaskedCase {
    MaskedRef self{};
    uint8_t mode{};
    MaskedRef target{};
    int32_t x{};
    int32_t y{};
    int32_t right{};
    int32_t bottom{};
    int32_t pitch{};
    MaskedRef backend_picture{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    /// Bit pattern.
    uint32_t backend_sx{};
    /// Bit pattern.
    uint32_t backend_sy{};
    MaskedRef backend_mask{};
    MaskedRef picture_pixels{};
    uint16_t src_data[20]{};
    uint16_t alt_data[20]{};
    /// Index into masked_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr MaskedCase masked_cases[] = {
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     0,
     0,
     5,
     4,
     6,
     {masked_picture, 0},
     5,
     4,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     0,
     38},
    {{masked_backend, 0},
     0u,
     {masked_dst, 0},
     1,
     1,
     5,
     4,
     6,
     {masked_picture, 0},
     4,
     3,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     38,
     10},
    {{masked_backend, 0},
     2u,
     {masked_dst, 0},
     -1,
     -1,
     4,
     4,
     6,
     {masked_picture, 0},
     4,
     4,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     48,
     16},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     0,
     0,
     6,
     5,
     6,
     {masked_picture, 0},
     5,
     4,
     0x3f4a3d71u,
     0x3f3d70a4u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     64,
     12},
    {{masked_backend, 0},
     0u,
     {masked_dst, 0},
     -1,
     0,
     2,
     2,
     6,
     {masked_picture, 0},
     4,
     3,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     76,
     4},
    {{masked_backend, 0},
     0u,
     {masked_dst, 0},
     0,
     0,
     1,
     2,
     6,
     {-1, 0},
     2,
     2,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     0,
     0,
     3,
     4,
     6,
     {-1, 0},
     3,
     3,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     3,
     1,
     3,
     3,
     6,
     {masked_picture, 0},
     2,
     2,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     0u,
     {masked_dst, 0},
     1,
     3,
     4,
     3,
     6,
     {masked_picture, 0},
     2,
     2,
     0x3f800000u,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     0,
     0,
     3,
     3,
     6,
     {masked_picture, 0},
     3,
     3,
     0x3eaaaaaau,
     0x3f800000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     0,
     0,
     3,
     3,
     6,
     {masked_picture, 0},
     3,
     3,
     0x3f800000u,
     0x3eaaaaaau,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     0},
    {{masked_backend, 0},
     0u,
     {masked_dst, 0},
     1,
     1,
     3,
     3,
     6,
     {masked_picture, 0},
     3,
     3,
     0x3f333333u,
     0x3f333333u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     80,
     4},
    {{masked_backend, 0},
     1u,
     {masked_dst, 0},
     1,
     0,
     4,
     3,
     6,
     {masked_picture, 0},
     2,
     2,
     0x3fc00000u,
     0x3fc00000u,
     {masked_alt, 0},
     {masked_src, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     {32770u, 4660u,  992u,   1108u,  255u, 65261u, 43981u, 32736u, 31u, 273u,
      119u,   65535u, 17185u, 32769u, 0u,   36863u, 30720u, 61455u, 1u,  32768u},
     84,
     18},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MaskedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MaskedChange masked_changes[] = {
    {masked_dst, 0, 0x02},  {masked_dst, 1, 0x80},  {masked_dst, 2, 0x34},  {masked_dst, 3, 0x12},
    {masked_dst, 4, 0xe0},  {masked_dst, 5, 0x03},  {masked_dst, 6, 0x54},  {masked_dst, 7, 0x04},
    {masked_dst, 8, 0xff},  {masked_dst, 9, 0x00},  {masked_dst, 12, 0xed}, {masked_dst, 13, 0xfe},
    {masked_dst, 14, 0xcd}, {masked_dst, 15, 0xab}, {masked_dst, 16, 0xe0}, {masked_dst, 17, 0x7f},
    {masked_dst, 18, 0x1f}, {masked_dst, 19, 0x00}, {masked_dst, 20, 0x11}, {masked_dst, 21, 0x01},
    {masked_dst, 24, 0x77}, {masked_dst, 25, 0x00}, {masked_dst, 26, 0xff}, {masked_dst, 27, 0xff},
    {masked_dst, 28, 0x21}, {masked_dst, 29, 0x43}, {masked_dst, 30, 0x01}, {masked_dst, 31, 0x80},
    {masked_dst, 36, 0xff}, {masked_dst, 37, 0x8f}, {masked_dst, 38, 0x00}, {masked_dst, 39, 0x78},
    {masked_dst, 40, 0x0f}, {masked_dst, 41, 0xf0}, {masked_dst, 42, 0x01}, {masked_dst, 43, 0x00},
    {masked_dst, 44, 0x00}, {masked_dst, 45, 0x80}, {masked_dst, 14, 0x00}, {masked_dst, 15, 0x80},
    {masked_dst, 18, 0x0f}, {masked_dst, 19, 0xf0}, {masked_dst, 26, 0xff}, {masked_dst, 27, 0x8f},
    {masked_dst, 30, 0x01}, {masked_dst, 31, 0x80}, {masked_dst, 38, 0xff}, {masked_dst, 39, 0xff},
    {masked_dst, 0, 0xed},  {masked_dst, 1, 0xfe},  {masked_dst, 2, 0xcd},  {masked_dst, 3, 0xab},
    {masked_dst, 4, 0xe0},  {masked_dst, 5, 0x7f},  {masked_dst, 12, 0x11}, {masked_dst, 13, 0x01},
    {masked_dst, 14, 0x77}, {masked_dst, 15, 0x00}, {masked_dst, 16, 0xff}, {masked_dst, 17, 0xff},
    {masked_dst, 24, 0x01}, {masked_dst, 25, 0x80}, {masked_dst, 28, 0xff}, {masked_dst, 29, 0x8f},
    {masked_dst, 0, 0x02},  {masked_dst, 1, 0x80},  {masked_dst, 2, 0x34},  {masked_dst, 3, 0x12},
    {masked_dst, 4, 0xe0},  {masked_dst, 5, 0x03},  {masked_dst, 12, 0xed}, {masked_dst, 13, 0xfe},
    {masked_dst, 14, 0xcd}, {masked_dst, 15, 0xab}, {masked_dst, 16, 0xe0}, {masked_dst, 17, 0x7f},
    {masked_dst, 2, 0x0f},  {masked_dst, 3, 0xf0},  {masked_dst, 14, 0x01}, {masked_dst, 15, 0x80},
    {masked_dst, 14, 0x00}, {masked_dst, 15, 0x80}, {masked_dst, 28, 0xff}, {masked_dst, 29, 0x8f},
    {masked_dst, 2, 0x02},  {masked_dst, 3, 0x80},  {masked_dst, 4, 0x34},  {masked_dst, 5, 0x12},
    {masked_dst, 6, 0xe0},  {masked_dst, 7, 0x03},  {masked_dst, 14, 0xe0}, {masked_dst, 15, 0x03},
    {masked_dst, 16, 0x54}, {masked_dst, 17, 0x04}, {masked_dst, 18, 0xff}, {masked_dst, 19, 0x00},
    {masked_dst, 26, 0xff}, {masked_dst, 27, 0x00}, {masked_dst, 28, 0xed}, {masked_dst, 29, 0xfe},
    {masked_dst, 30, 0xcd}, {masked_dst, 31, 0xab},
};

// End of reference cases vgxtvknkqq.
// Reference cases, generated: set srnzhvhywx, 15 cases. Do not edit by hand.
enum MetricsBuffer : int8_t {
    metrics_texture,
    metrics_device,
    metrics_src,
    metrics_dst,
    metrics_ids
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MetricsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MetricsCase {
    MetricsRef self{};
    MetricsRef driver{};
    int32_t format{};
    int32_t width{};
    int32_t height{};
    MetricsRef source{};
    int32_t mips{};
    int32_t tag{};
    uint8_t copy{};
    int32_t device_alignment{};
    uint16_t src_data[20]{};
    uint32_t ids_source{};
    uint32_t ids_target{};
    MetricsRef result{};
    /// Index into metrics_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into metrics_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MetricsCase metrics_cases[] = {
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     0,
     0,
     {metrics_src, 0},
     0,
     123456,
     0u,
     4,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     0,
     69,
     0,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     2,
     -1,
     5,
     {metrics_src, 0},
     0,
     123456,
     0u,
     4,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     69,
     69,
     1,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     5,
     1,
     {metrics_src, 0},
     0,
     123456,
     0u,
     4,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     138,
     69,
     2,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     1,
     3,
     2,
     {metrics_src, 0},
     0,
     123456,
     0u,
     16,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     207,
     69,
     3,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     2,
     2,
     5,
     {metrics_src, 0},
     1,
     123456,
     1u,
     8,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     276,
     91,
     4,
     2},
    {{metrics_texture, 0},
     {metrics_device, 0},
     3,
     4,
     1,
     {metrics_src, 0},
     1,
     123456,
     0u,
     7,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     367,
     75,
     6,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     5,
     3,
     {metrics_src, 0},
     1,
     123456,
     2u,
     8,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     442,
     83,
     7,
     2},
    {{metrics_texture, 0},
     {metrics_device, 0},
     6,
     3,
     5,
     {metrics_src, 0},
     1,
     123456,
     1u,
     4,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     525,
     79,
     9,
     2},
    {{metrics_texture, 0},
     {metrics_device, 0},
     5,
     1,
     1,
     {metrics_src, 0},
     0,
     123456,
     0u,
     8,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     604,
     61,
     11,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     9,
     7,
     6,
     {metrics_src, 0},
     0,
     123456,
     0u,
     5,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     665,
     61,
     12,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     1,
     1,
     {metrics_src, 0},
     1,
     123456,
     1u,
     64,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     726,
     69,
     13,
     2},
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     1,
     4,
     {metrics_src, 0},
     256,
     123456,
     0u,
     2,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     795,
     72,
     15,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     1,
     0,
     2,
     {metrics_src, 0},
     0,
     123456,
     0u,
     3,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     867,
     69,
     16,
     1},
    {{metrics_texture, 0},
     {metrics_device, 0},
     2,
     2,
     2,
     {metrics_src, 0},
     0,
     123456,
     1u,
     8,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     936,
     74,
     17,
     2},
    {{metrics_texture, 0},
     {metrics_device, 0},
     4,
     2,
     2,
     {metrics_src, 0},
     0,
     123456,
     0u,
     3,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     939528960u,
     939529216u,
     {metrics_texture, 0},
     1010,
     69,
     19,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MetricsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MetricsChange metrics_changes[] = {
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x04},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x00}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x00}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x00}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x00},
    {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00},
    {metrics_texture, 36, 0x00}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x03}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x04}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0xc0}, {metrics_texture, 68, 0xff}, {metrics_texture, 69, 0x01},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x02},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0xff}, {metrics_texture, 13, 0xff}, {metrics_texture, 14, 0xff},
    {metrics_texture, 15, 0xff}, {metrics_texture, 16, 0x05}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x03}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x03}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0xfd},
    {metrics_texture, 33, 0xff}, {metrics_texture, 34, 0xff}, {metrics_texture, 35, 0xff},
    {metrics_texture, 36, 0x0b}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x19}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x1c}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0xcd}, {metrics_texture, 62, 0xcc}, {metrics_texture, 63, 0x4c},
    {metrics_texture, 64, 0xc2}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x02},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x04},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x05}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x01}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x03}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x03}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x03},
    {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00},
    {metrics_texture, 36, 0x00}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x11}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x14}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0xcd}, {metrics_texture, 66, 0xcc},
    {metrics_texture, 67, 0x4c}, {metrics_texture, 68, 0x42}, {metrics_texture, 69, 0x01},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x01},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x03}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x02}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x02}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x02}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x01},
    {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00},
    {metrics_texture, 36, 0x0a}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x0c}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x10}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0xab}, {metrics_texture, 66, 0xaa},
    {metrics_texture, 67, 0x2a}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x02},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x02},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x02}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x05}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x03}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0xfe},
    {metrics_texture, 33, 0xff}, {metrics_texture, 34, 0xff}, {metrics_texture, 35, 0xff},
    {metrics_texture, 36, 0x0b}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x14},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x01},
    {metrics_texture, 45, 0x20}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x20}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0xcd}, {metrics_texture, 62, 0xcc}, {metrics_texture, 63, 0xcc},
    {metrics_texture, 64, 0x42}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x02},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_dst, 1, 0x80},      {metrics_dst, 2, 0x01},      {metrics_dst, 4, 0x0f},
    {metrics_dst, 5, 0xf0},      {metrics_dst, 7, 0x78},      {metrics_dst, 8, 0xff},
    {metrics_dst, 9, 0x8f},      {metrics_dst, 12, 0x01},     {metrics_dst, 13, 0x80},
    {metrics_dst, 14, 0x21},     {metrics_dst, 15, 0x43},     {metrics_dst, 16, 0xff},
    {metrics_dst, 17, 0xff},     {metrics_dst, 18, 0x77},     {metrics_dst, 20, 0x04},
    {metrics_dst, 21, 0x38},     {metrics_dst, 22, 0xc8},     {metrics_dst, 23, 0x11},
    {metrics_dst, 24, 0x2a},     {metrics_dst, 25, 0x29},     {metrics_dst, 26, 0x2a},
    {metrics_dst, 27, 0x29},     {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},
    {metrics_texture, 2, 0x00},  {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},
    {metrics_texture, 5, 0x00},  {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},
    {metrics_texture, 8, 0x03},  {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00},
    {metrics_texture, 11, 0x00}, {metrics_texture, 12, 0x04}, {metrics_texture, 13, 0x00},
    {metrics_texture, 14, 0x00}, {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x01},
    {metrics_texture, 17, 0x00}, {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00},
    {metrics_texture, 20, 0x40}, {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01},
    {metrics_texture, 23, 0x00}, {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00},
    {metrics_texture, 26, 0x00}, {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x02},
    {metrics_texture, 29, 0x00}, {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00},
    {metrics_texture, 32, 0x02}, {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00},
    {metrics_texture, 35, 0x00}, {metrics_texture, 36, 0x0c}, {metrics_texture, 37, 0x00},
    {metrics_texture, 38, 0x00}, {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00},
    {metrics_texture, 41, 0x13}, {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38},
    {metrics_texture, 44, 0x00}, {metrics_texture, 45, 0x0e}, {metrics_texture, 46, 0x00},
    {metrics_texture, 47, 0x00}, {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x0e},
    {metrics_texture, 50, 0x00}, {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00},
    {metrics_texture, 53, 0xff}, {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff},
    {metrics_texture, 56, 0xff}, {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00},
    {metrics_texture, 63, 0x80}, {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00},
    {metrics_texture, 66, 0x00}, {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x42},
    {metrics_texture, 69, 0x02}, {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00},
    {metrics_texture, 72, 0x00}, {metrics_src, 8, 0x00},      {metrics_src, 9, 0x40},
    {metrics_src, 10, 0x07},     {metrics_src, 11, 0xb4},     {metrics_src, 12, 0x04},
    {metrics_src, 13, 0x72},     {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},
    {metrics_texture, 2, 0x00},  {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},
    {metrics_texture, 5, 0x00},  {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},
    {metrics_texture, 8, 0x04},  {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00},
    {metrics_texture, 11, 0x00}, {metrics_texture, 12, 0x05}, {metrics_texture, 13, 0x00},
    {metrics_texture, 14, 0x00}, {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x03},
    {metrics_texture, 17, 0x00}, {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00},
    {metrics_texture, 20, 0x40}, {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01},
    {metrics_texture, 23, 0x00}, {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00},
    {metrics_texture, 26, 0x00}, {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x03},
    {metrics_texture, 29, 0x00}, {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00},
    {metrics_texture, 32, 0x01}, {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00},
    {metrics_texture, 35, 0x00}, {metrics_texture, 36, 0x00}, {metrics_texture, 37, 0x00},
    {metrics_texture, 38, 0x00}, {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00},
    {metrics_texture, 41, 0x14}, {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38},
    {metrics_texture, 44, 0x02}, {metrics_texture, 45, 0x16}, {metrics_texture, 46, 0x00},
    {metrics_texture, 47, 0x00}, {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x18},
    {metrics_texture, 50, 0x00}, {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00},
    {metrics_texture, 53, 0xff}, {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff},
    {metrics_texture, 56, 0xff}, {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00},
    {metrics_texture, 63, 0x80}, {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x9a},
    {metrics_texture, 66, 0x99}, {metrics_texture, 67, 0x19}, {metrics_texture, 68, 0x43},
    {metrics_texture, 69, 0x01}, {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00},
    {metrics_texture, 72, 0x00}, {metrics_dst, 1, 0x80},      {metrics_dst, 2, 0x01},
    {metrics_dst, 4, 0x0f},      {metrics_dst, 5, 0xf0},      {metrics_dst, 7, 0x78},
    {metrics_dst, 8, 0xff},      {metrics_dst, 9, 0x8f},      {metrics_dst, 12, 0x01},
    {metrics_dst, 13, 0x80},     {metrics_dst, 14, 0x21},     {metrics_dst, 15, 0x20},
    {metrics_dst, 16, 0x48},     {metrics_dst, 17, 0x44},     {metrics_dst, 18, 0x44},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x06},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x03}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x05}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x03}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x03}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0xff},
    {metrics_texture, 33, 0xff}, {metrics_texture, 34, 0xff}, {metrics_texture, 35, 0xff},
    {metrics_texture, 36, 0x05}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x14},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x01},
    {metrics_texture, 45, 0x0f}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x10}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x9a}, {metrics_texture, 62, 0x99}, {metrics_texture, 63, 0x19},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x01},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_dst, 1, 0x80},      {metrics_dst, 2, 0x01},      {metrics_dst, 4, 0x0f},
    {metrics_dst, 5, 0xf0},      {metrics_dst, 7, 0x78},      {metrics_dst, 8, 0xff},
    {metrics_dst, 9, 0x8f},      {metrics_dst, 12, 0x01},     {metrics_dst, 13, 0x80},
    {metrics_dst, 14, 0x21},     {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},
    {metrics_texture, 2, 0x00},  {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},
    {metrics_texture, 5, 0x00},  {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},
    {metrics_texture, 8, 0x05},  {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00},
    {metrics_texture, 11, 0x00}, {metrics_texture, 12, 0x01}, {metrics_texture, 13, 0x00},
    {metrics_texture, 14, 0x00}, {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x01},
    {metrics_texture, 17, 0x00}, {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00},
    {metrics_texture, 20, 0x40}, {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01},
    {metrics_texture, 23, 0x00}, {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00},
    {metrics_texture, 26, 0x00}, {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x00},
    {metrics_texture, 29, 0x00}, {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00},
    {metrics_texture, 32, 0x00}, {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00},
    {metrics_texture, 35, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x10}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x10}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 0, 0x00},
    {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},  {metrics_texture, 3, 0x00},
    {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},  {metrics_texture, 6, 0x00},
    {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x09},  {metrics_texture, 9, 0x00},
    {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00}, {metrics_texture, 12, 0x07},
    {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00}, {metrics_texture, 15, 0x00},
    {metrics_texture, 16, 0x06}, {metrics_texture, 17, 0x00}, {metrics_texture, 18, 0x00},
    {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40}, {metrics_texture, 21, 0xe2},
    {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00}, {metrics_texture, 24, 0x03},
    {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00}, {metrics_texture, 27, 0x00},
    {metrics_texture, 28, 0x03}, {metrics_texture, 29, 0x00}, {metrics_texture, 30, 0x00},
    {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x00}, {metrics_texture, 33, 0x00},
    {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00}, {metrics_texture, 40, 0x00},
    {metrics_texture, 41, 0x13}, {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38},
    {metrics_texture, 44, 0x00}, {metrics_texture, 45, 0x7b}, {metrics_texture, 46, 0x00},
    {metrics_texture, 47, 0x00}, {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x7d},
    {metrics_texture, 50, 0x00}, {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00},
    {metrics_texture, 53, 0xff}, {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff},
    {metrics_texture, 56, 0xff}, {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00},
    {metrics_texture, 63, 0x80}, {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0xb7},
    {metrics_texture, 66, 0x6d}, {metrics_texture, 67, 0x5b}, {metrics_texture, 68, 0x43},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x04},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x01}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x01}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x00}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x00},
    {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00},
    {metrics_texture, 36, 0x00}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x14},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x01},
    {metrics_texture, 45, 0x01}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x40}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x01},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x04},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x01}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x04}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x00}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x02}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0xfe},
    {metrics_texture, 33, 0xff}, {metrics_texture, 34, 0xff}, {metrics_texture, 35, 0xff},
    {metrics_texture, 36, 0x00}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x09}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x0a}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x42}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x01},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_src, 4, 0x40},      {metrics_src, 5, 0x00},      {metrics_src, 6, 0x20},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x01},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x00}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x02}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x01}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x01}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0xff},
    {metrics_texture, 33, 0xff}, {metrics_texture, 34, 0xff}, {metrics_texture, 35, 0xff},
    {metrics_texture, 36, 0x0a}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00},
    {metrics_texture, 45, 0x00}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x00}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x00},
    {metrics_texture, 64, 0x00}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x02},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_texture, 0, 0x00},  {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},
    {metrics_texture, 3, 0x00},  {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},
    {metrics_texture, 6, 0x00},  {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x02},
    {metrics_texture, 9, 0x00},  {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00},
    {metrics_texture, 12, 0x02}, {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00},
    {metrics_texture, 15, 0x00}, {metrics_texture, 16, 0x02}, {metrics_texture, 17, 0x00},
    {metrics_texture, 18, 0x00}, {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40},
    {metrics_texture, 21, 0xe2}, {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00},
    {metrics_texture, 24, 0x01}, {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00},
    {metrics_texture, 27, 0x00}, {metrics_texture, 28, 0x01}, {metrics_texture, 29, 0x00},
    {metrics_texture, 30, 0x00}, {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x00},
    {metrics_texture, 33, 0x00}, {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00},
    {metrics_texture, 36, 0x0b}, {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00},
    {metrics_texture, 39, 0x00}, {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x14},
    {metrics_texture, 42, 0x00}, {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x01},
    {metrics_texture, 45, 0x08}, {metrics_texture, 46, 0x00}, {metrics_texture, 47, 0x00},
    {metrics_texture, 48, 0x00}, {metrics_texture, 49, 0x08}, {metrics_texture, 50, 0x00},
    {metrics_texture, 51, 0x00}, {metrics_texture, 52, 0x00}, {metrics_texture, 53, 0xff},
    {metrics_texture, 54, 0xff}, {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff},
    {metrics_texture, 61, 0x00}, {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80},
    {metrics_texture, 64, 0x43}, {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00},
    {metrics_texture, 67, 0x80}, {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x02},
    {metrics_texture, 70, 0x00}, {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
    {metrics_dst, 1, 0x80},      {metrics_dst, 2, 0x01},      {metrics_dst, 4, 0x0f},
    {metrics_dst, 5, 0xf0},      {metrics_dst, 7, 0x78},      {metrics_texture, 0, 0x00},
    {metrics_texture, 1, 0x00},  {metrics_texture, 2, 0x00},  {metrics_texture, 3, 0x00},
    {metrics_texture, 4, 0x00},  {metrics_texture, 5, 0x00},  {metrics_texture, 6, 0x00},
    {metrics_texture, 7, 0x00},  {metrics_texture, 8, 0x04},  {metrics_texture, 9, 0x00},
    {metrics_texture, 10, 0x00}, {metrics_texture, 11, 0x00}, {metrics_texture, 12, 0x02},
    {metrics_texture, 13, 0x00}, {metrics_texture, 14, 0x00}, {metrics_texture, 15, 0x00},
    {metrics_texture, 16, 0x02}, {metrics_texture, 17, 0x00}, {metrics_texture, 18, 0x00},
    {metrics_texture, 19, 0x00}, {metrics_texture, 20, 0x40}, {metrics_texture, 21, 0xe2},
    {metrics_texture, 22, 0x01}, {metrics_texture, 23, 0x00}, {metrics_texture, 24, 0x01},
    {metrics_texture, 25, 0x00}, {metrics_texture, 26, 0x00}, {metrics_texture, 27, 0x00},
    {metrics_texture, 28, 0x01}, {metrics_texture, 29, 0x00}, {metrics_texture, 30, 0x00},
    {metrics_texture, 31, 0x00}, {metrics_texture, 32, 0x00}, {metrics_texture, 33, 0x00},
    {metrics_texture, 34, 0x00}, {metrics_texture, 35, 0x00}, {metrics_texture, 36, 0x00},
    {metrics_texture, 37, 0x00}, {metrics_texture, 38, 0x00}, {metrics_texture, 39, 0x00},
    {metrics_texture, 40, 0x00}, {metrics_texture, 41, 0x13}, {metrics_texture, 42, 0x00},
    {metrics_texture, 43, 0x38}, {metrics_texture, 44, 0x00}, {metrics_texture, 45, 0xff},
    {metrics_texture, 46, 0xff}, {metrics_texture, 47, 0xff}, {metrics_texture, 48, 0x7f},
    {metrics_texture, 49, 0x01}, {metrics_texture, 50, 0x00}, {metrics_texture, 51, 0x00},
    {metrics_texture, 52, 0x80}, {metrics_texture, 53, 0xff}, {metrics_texture, 54, 0xff},
    {metrics_texture, 55, 0xff}, {metrics_texture, 56, 0xff}, {metrics_texture, 61, 0x00},
    {metrics_texture, 62, 0x00}, {metrics_texture, 63, 0x80}, {metrics_texture, 64, 0x43},
    {metrics_texture, 65, 0x00}, {metrics_texture, 66, 0x00}, {metrics_texture, 67, 0x80},
    {metrics_texture, 68, 0x43}, {metrics_texture, 69, 0x01}, {metrics_texture, 70, 0x00},
    {metrics_texture, 71, 0x00}, {metrics_texture, 72, 0x00},
};

enum MetricsCalled : uint8_t { metrics_calls_measure, metrics_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MetricsCall {
    MetricsCalled called{};
    uint8_t argument_count{};
    MetricsRef arguments[2]{};
    MetricsRef result{};
};

inline constexpr MetricsCall metrics_calls[] = {
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 3}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 25}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 17}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 12}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 32}},
    {metrics_calls_allocate, 2, {{-3, 0}, {-1, 32}}, {metrics_dst, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 14}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 22}},
    {metrics_calls_allocate, 2, {{-3, 0}, {-1, 22}}, {metrics_dst, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 15}},
    {metrics_calls_allocate, 2, {{-3, 0}, {-1, 15}}, {metrics_dst, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 16}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 123}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 1}},
    {metrics_calls_allocate, 2, {{-3, 0}, {-1, 1}}, {metrics_dst, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 9}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 8}},
    {metrics_calls_allocate, 2, {{-3, 0}, {-1, 8}}, {metrics_dst, 0}},
    {metrics_calls_measure, 2, {{-1, 3}, {metrics_texture, 24}}, {-1, 2147483647}},
};

// End of reference cases srnzhvhywx.
// Reference cases, generated: set xmghqygsnx, 9 cases. Do not edit by hand.
enum PutUnderBuffer : int8_t { put_under_backend, put_under_src, put_under_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PutUnderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PutUnderCase {
    PutUnderRef self{};
    PutUnderRef source{};
    PutUnderRef target{};
    int32_t pitch{};
    int32_t backend_width{};
    int32_t backend_height{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    int32_t backend_hot_x{};
    int32_t backend_hot_y{};
    int32_t backend_x{};
    int32_t backend_y{};
    uint8_t backend_saved{};
    uint16_t src_data[20]{};
    /// Index into put_under_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PutUnderCase put_under_cases[] = {
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     7,
     6,
     3,
     3,
     2,
     1,
     3,
     3,
     4,
     2u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     0,
     12},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     6,
     8,
     5,
     4,
     3,
     2,
     4,
     1,
     3,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     12,
     12},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     6,
     4,
     3,
     3,
     3,
     0,
     0,
     3,
     2,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     24,
     2},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     4,
     3,
     3,
     2,
     2,
     2,
     1,
     5,
     1,
     0u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     26,
     0},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     4,
     4,
     4,
     3,
     2,
     0,
     1,
     1,
     6,
     3u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     26,
     0},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     5,
     5,
     4,
     3,
     4,
     3,
     2,
     0,
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     26,
     0},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     5,
     4,
     4,
     2,
     2,
     0,
     0,
     0,
     0,
     0u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     26,
     0},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_src, 2},
     6,
     5,
     3,
     5,
     2,
     0,
     0,
     0,
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     26,
     19},
    {{put_under_backend, 0},
     {put_under_src, 0},
     {put_under_dst, 0},
     4,
     3,
     2,
     2,
     2,
     2147483647,
     0,
     (-2147483647 - 1),
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     45,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PutUnderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PutUnderChange put_under_changes[] = {
    {put_under_dst, 18, 0x00}, {put_under_dst, 19, 0x80}, {put_under_dst, 20, 0x01},
    {put_under_dst, 21, 0x00}, {put_under_dst, 22, 0x0f}, {put_under_dst, 23, 0xf0},
    {put_under_dst, 32, 0x00}, {put_under_dst, 33, 0x78}, {put_under_dst, 34, 0xff},
    {put_under_dst, 35, 0x8f}, {put_under_dst, 36, 0x00}, {put_under_dst, 37, 0x00},
    {put_under_dst, 0, 0x00},  {put_under_dst, 1, 0x00},  {put_under_dst, 2, 0x01},
    {put_under_dst, 3, 0x80},  {put_under_dst, 4, 0x21},  {put_under_dst, 5, 0x43},
    {put_under_dst, 12, 0x77}, {put_under_dst, 13, 0x00}, {put_under_dst, 14, 0x11},
    {put_under_dst, 15, 0x01}, {put_under_dst, 16, 0x1f}, {put_under_dst, 17, 0x00},
    {put_under_dst, 30, 0x00}, {put_under_dst, 31, 0x80}, {put_under_src, 2, 0x00},
    {put_under_src, 3, 0x80},  {put_under_src, 4, 0x01},  {put_under_src, 5, 0x00},
    {put_under_src, 6, 0x01},  {put_under_src, 7, 0x00},  {put_under_src, 8, 0x00},
    {put_under_src, 9, 0x78},  {put_under_src, 11, 0x78}, {put_under_src, 14, 0x00},
    {put_under_src, 15, 0x78}, {put_under_src, 16, 0x01}, {put_under_src, 17, 0x80},
    {put_under_src, 18, 0x00}, {put_under_src, 19, 0x78}, {put_under_src, 20, 0x01},
    {put_under_src, 21, 0x80}, {put_under_src, 22, 0x00}, {put_under_src, 23, 0x78},
    {put_under_dst, 2, 0x00},  {put_under_dst, 3, 0x80},  {put_under_dst, 4, 0x01},
    {put_under_dst, 5, 0x00},  {put_under_dst, 10, 0x0f}, {put_under_dst, 11, 0xf0},
    {put_under_dst, 12, 0x00}, {put_under_dst, 13, 0x78},
};

// End of reference cases xmghqygsnx.
// Reference cases, generated: set wvkvjxmxxk, 6 cases. Do not edit by hand.
enum ReleaseBitsBuffer : int8_t {
    release_bits_backend,
    release_bits_table,
    release_bits_display,
    release_bits_output,
    release_bits_stride
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseBitsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseBitsCase {
    ReleaseBitsRef self{};
    uint8_t request{};
    int32_t backend_width{};
    uint8_t backend_active{};
    ReleaseBitsRef backend_pixels{};
    ReleaseBitsRef backend_surface{};
    ReleaseBitsRef display_calls{};
    /// Index into release_bits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseBitsCase release_bits_cases[] = {
    {{release_bits_backend, 0},
     1u,
     9,
     1u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     0,
     1},
    {{release_bits_backend, 0},
     3u,
     9,
     2u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     1,
     1},
    {{release_bits_backend, 0},
     1u,
     9,
     0u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     2,
     0},
    {{release_bits_backend, 0},
     0u,
     9,
     1u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     2,
     0},
    {{release_bits_backend, 0},
     1u,
     9,
     1u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     2,
     1},
    {{release_bits_backend, 0},
     0u,
     9,
     0u,
     {-1, 787},
     {release_bits_display, 0},
     {release_bits_table, 0},
     3,
     0},
};

enum ReleaseBitsCalled : uint8_t { release_bits_calls_unlock };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseBitsCall {
    ReleaseBitsCalled called{};
    uint8_t argument_count{};
    ReleaseBitsRef arguments[2]{};
    ReleaseBitsRef result{};
};

inline constexpr ReleaseBitsCall release_bits_calls[] = {
    {release_bits_calls_unlock, 2, {{release_bits_display, 0}, {-1, 0}}, {-1, 1}},
    {release_bits_calls_unlock, 2, {{release_bits_display, 0}, {-1, 0}}, {-1, 1}},
    {release_bits_calls_unlock, 2, {{release_bits_display, 0}, {-1, 0}}, {-1, 1}},
};

// End of reference cases wvkvjxmxxk.
// Reference cases, generated: set rrvtyqwwyp, 9 cases. Do not edit by hand.
enum SaveUnderBuffer : int8_t { save_under_backend, save_under_src, save_under_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveUnderRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SaveUnderCase {
    SaveUnderRef self{};
    SaveUnderRef target{};
    SaveUnderRef source{};
    int32_t pitch{};
    int32_t backend_width{};
    int32_t backend_height{};
    int32_t backend_columns{};
    int32_t backend_rows{};
    int32_t backend_hot_x{};
    int32_t backend_hot_y{};
    int32_t backend_x{};
    int32_t backend_y{};
    uint8_t backend_saved{};
    uint16_t src_data[20]{};
    /// Index into save_under_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SaveUnderCase save_under_cases[] = {
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     7,
     6,
     3,
     3,
     2,
     1,
     3,
     3,
     4,
     2u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     0,
     13},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     6,
     8,
     5,
     4,
     3,
     2,
     4,
     1,
     3,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     13,
     12},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     6,
     4,
     3,
     3,
     3,
     0,
     0,
     3,
     2,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     25,
     2},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     4,
     3,
     3,
     2,
     2,
     2,
     1,
     5,
     1,
     0u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     27,
     0},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     4,
     4,
     4,
     3,
     2,
     0,
     1,
     1,
     6,
     3u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     27,
     1},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     5,
     5,
     4,
     3,
     4,
     3,
     2,
     0,
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     28,
     0},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     5,
     4,
     4,
     2,
     2,
     0,
     0,
     0,
     0,
     0u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     28,
     9},
    {{save_under_backend, 0},
     {save_under_src, 2},
     {save_under_src, 0},
     6,
     5,
     3,
     5,
     2,
     0,
     0,
     0,
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     37,
     9},
    {{save_under_backend, 0},
     {save_under_dst, 0},
     {save_under_src, 0},
     4,
     3,
     2,
     2,
     2,
     2147483647,
     0,
     (-2147483647 - 1),
     0,
     1u,
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     46,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveUnderChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SaveUnderChange save_under_changes[] = {
    {save_under_backend, 325, 0x01}, {save_under_dst, 0, 0x77},       {save_under_dst, 1, 0x00},
    {save_under_dst, 2, 0x11},       {save_under_dst, 3, 0x01},       {save_under_dst, 4, 0x1f},
    {save_under_dst, 5, 0x00},       {save_under_dst, 6, 0x54},       {save_under_dst, 7, 0x04},
    {save_under_dst, 8, 0xe0},       {save_under_dst, 9, 0x03},       {save_under_dst, 10, 0x34},
    {save_under_dst, 11, 0x12},      {save_under_dst, 10, 0x00},      {save_under_dst, 11, 0x80},
    {save_under_dst, 12, 0x01},      {save_under_dst, 13, 0x00},      {save_under_dst, 14, 0x0f},
    {save_under_dst, 15, 0xf0},      {save_under_dst, 18, 0x01},      {save_under_dst, 19, 0x80},
    {save_under_dst, 20, 0x21},      {save_under_dst, 21, 0x43},      {save_under_dst, 22, 0xff},
    {save_under_dst, 23, 0xff},      {save_under_dst, 0, 0xff},       {save_under_dst, 1, 0x00},
    {save_under_backend, 325, 0x01}, {save_under_backend, 325, 0x01}, {save_under_dst, 0, 0x00},
    {save_under_dst, 1, 0x80},       {save_under_dst, 2, 0x01},       {save_under_dst, 3, 0x00},
    {save_under_dst, 4, 0x00},       {save_under_dst, 5, 0x00},       {save_under_dst, 6, 0x01},
    {save_under_dst, 7, 0x80},       {save_under_src, 2, 0x00},       {save_under_src, 3, 0x80},
    {save_under_src, 4, 0x01},       {save_under_src, 5, 0x00},       {save_under_src, 6, 0x01},
    {save_under_src, 7, 0x00},       {save_under_src, 8, 0x00},       {save_under_src, 9, 0x78},
    {save_under_src, 11, 0x78},      {save_under_dst, 0, 0x01},       {save_under_dst, 1, 0x00},
    {save_under_dst, 2, 0x0f},       {save_under_dst, 3, 0xf0},       {save_under_dst, 4, 0x00},
    {save_under_dst, 5, 0x00},       {save_under_dst, 6, 0x01},       {save_under_dst, 7, 0x80},
};

// End of reference cases rrvtyqwwyp.
// Reference cases, generated: set wmryqjqvzh, 1 case. Do not edit by hand.
enum StoreWordsBuffer : int8_t { store_words_backend };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StoreWordsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StoreWordsCase {
    StoreWordsRef self{};
    uint32_t arg0{};
    uint32_t arg1{};
    uint32_t arg2{};
    uint32_t arg3{};
    uint32_t arg4{};
    uint32_t arg5{};
    uint32_t arg6{};
    /// Index into store_words_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StoreWordsCase store_words_cases[] = {
    {{store_words_backend, 0}, 9u, 0u, 501u, 4294967295u, 8u, 29057u, 2147483649u, 0, 28},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StoreWordsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StoreWordsChange store_words_changes[] = {
    {store_words_backend, 352, 0x09}, {store_words_backend, 353, 0x00},
    {store_words_backend, 354, 0x00}, {store_words_backend, 355, 0x00},
    {store_words_backend, 356, 0x00}, {store_words_backend, 357, 0x00},
    {store_words_backend, 358, 0x00}, {store_words_backend, 359, 0x00},
    {store_words_backend, 360, 0xf5}, {store_words_backend, 361, 0x01},
    {store_words_backend, 362, 0x00}, {store_words_backend, 363, 0x00},
    {store_words_backend, 364, 0xff}, {store_words_backend, 365, 0xff},
    {store_words_backend, 366, 0xff}, {store_words_backend, 367, 0xff},
    {store_words_backend, 368, 0x08}, {store_words_backend, 369, 0x00},
    {store_words_backend, 370, 0x00}, {store_words_backend, 371, 0x00},
    {store_words_backend, 372, 0x81}, {store_words_backend, 373, 0x71},
    {store_words_backend, 374, 0x00}, {store_words_backend, 375, 0x00},
    {store_words_backend, 376, 0x01}, {store_words_backend, 377, 0x00},
    {store_words_backend, 378, 0x00}, {store_words_backend, 379, 0x80},
};

// End of reference cases wmryqjqvzh.
// Reference cases, generated: set wvjmzmqnwj, 7 cases. Do not edit by hand.
enum WideClearBuffer : int8_t { wide_clear_backend, wide_clear_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideClearRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideClearCase {
    WideClearRef self{};
    uint32_t colour{};
    int32_t unused_a{};
    int32_t unused_b{};
    int32_t backend_width{};
    int32_t backend_height{};
    WideClearRef backend_pixels{};
    /// Index into wide_clear_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WideClearCase wide_clear_cases[] = {
    {{wide_clear_backend, 0}, 4281834738u, 77, 91, 5, 2, {wide_clear_dst, 0}, 0, 16},
    {{wide_clear_backend, 0}, 4294967295u, 77, 91, 3, 1, {-1, 0}, 16, 0},
    {{wide_clear_backend, 0}, 4294967295u, 77, 91, 4, 1, {wide_clear_dst, 0}, 16, 8},
    {{wide_clear_backend, 0}, 526344u, 77, 91, 1, 7, {wide_clear_dst, 0}, 24, 8},
    {{wide_clear_backend, 0}, 16302087u, 77, 91, 3, 3, {wide_clear_dst, 0}, 32, 16},
    {{wide_clear_backend, 0}, 1193046u, 77, 91, 1073741825, 4, {wide_clear_dst, 0}, 48, 8},
    {{wide_clear_backend, 0}, 65280u, 77, 91, 2, -2, {wide_clear_dst, 0}, 56, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideClearChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideClearChange wide_clear_changes[] = {
    {wide_clear_dst, 0, 0x7e},  {wide_clear_dst, 1, 0x1a},  {wide_clear_dst, 2, 0x7e},
    {wide_clear_dst, 3, 0x1a},  {wide_clear_dst, 4, 0x7e},  {wide_clear_dst, 5, 0x1a},
    {wide_clear_dst, 6, 0x7e},  {wide_clear_dst, 7, 0x1a},  {wide_clear_dst, 8, 0x7e},
    {wide_clear_dst, 9, 0x1a},  {wide_clear_dst, 10, 0x7e}, {wide_clear_dst, 11, 0x1a},
    {wide_clear_dst, 12, 0x7e}, {wide_clear_dst, 13, 0x1a}, {wide_clear_dst, 14, 0x7e},
    {wide_clear_dst, 15, 0x1a}, {wide_clear_dst, 0, 0xff},  {wide_clear_dst, 1, 0x7f},
    {wide_clear_dst, 2, 0xff},  {wide_clear_dst, 3, 0x7f},  {wide_clear_dst, 4, 0xff},
    {wide_clear_dst, 5, 0x7f},  {wide_clear_dst, 6, 0xff},  {wide_clear_dst, 7, 0x7f},
    {wide_clear_dst, 0, 0x21},  {wide_clear_dst, 1, 0x04},  {wide_clear_dst, 2, 0x21},
    {wide_clear_dst, 3, 0x04},  {wide_clear_dst, 4, 0x21},  {wide_clear_dst, 5, 0x04},
    {wide_clear_dst, 6, 0x21},  {wide_clear_dst, 7, 0x04},  {wide_clear_dst, 0, 0x00},
    {wide_clear_dst, 1, 0x7f},  {wide_clear_dst, 2, 0x00},  {wide_clear_dst, 3, 0x7f},
    {wide_clear_dst, 4, 0x00},  {wide_clear_dst, 5, 0x7f},  {wide_clear_dst, 6, 0x00},
    {wide_clear_dst, 7, 0x7f},  {wide_clear_dst, 8, 0x00},  {wide_clear_dst, 9, 0x7f},
    {wide_clear_dst, 10, 0x00}, {wide_clear_dst, 11, 0x7f}, {wide_clear_dst, 12, 0x00},
    {wide_clear_dst, 13, 0x7f}, {wide_clear_dst, 14, 0x00}, {wide_clear_dst, 15, 0x7f},
    {wide_clear_dst, 0, 0xca},  {wide_clear_dst, 1, 0x08},  {wide_clear_dst, 2, 0xca},
    {wide_clear_dst, 3, 0x08},  {wide_clear_dst, 4, 0xca},  {wide_clear_dst, 5, 0x08},
    {wide_clear_dst, 6, 0xca},  {wide_clear_dst, 7, 0x08},
};

// End of reference cases wvjmzmqnwj.
// Reference cases, generated: set wywxyszzpt, 9 cases. Do not edit by hand.
enum WideConvertBuffer : int8_t {
    wide_convert_backend,
    wide_convert_desc,
    wide_convert_src,
    wide_convert_dst
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideConvertRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideConvertCase {
    WideConvertRef self{};
    WideConvertRef surface{};
    int32_t backend_width{};
    WideConvertRef backend_pixels{};
    uint32_t desc_height{};
    int32_t desc_pitch{};
    WideConvertRef desc_data{};
    uint16_t src_data[20]{};
    /// Index into wide_convert_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WideConvertCase wide_convert_cases[] = {
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     5,
     {wide_convert_src, 0},
     2u,
     14,
     {wide_convert_dst, 1},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     0,
     16},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     8,
     {wide_convert_src, 0},
     2u,
     18,
     {wide_convert_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     16,
     32},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     7,
     {wide_convert_src, 0},
     2u,
     16,
     {wide_convert_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     48,
     16},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     4,
     {wide_convert_src, 0},
     1u,
     10,
     {wide_convert_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     64,
     8},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     5,
     {wide_convert_src, 0},
     2u,
     -12,
     {wide_convert_dst, 12},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     72,
     16},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     5,
     {-1, 0},
     0u,
     10,
     {-1, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     88,
     0},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     8,
     {wide_convert_src, 6},
     1u,
     16,
     {wide_convert_src, 8},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     88,
     16},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     8,
     {wide_convert_src, 0},
     1u,
     16,
     {wide_convert_src, 2},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     104,
     14},
    {{wide_convert_backend, 0},
     {wide_convert_desc, 0},
     4,
     {wide_convert_src, 6},
     1u,
     8,
     {wide_convert_src, 8},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     118,
     8},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideConvertChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideConvertChange wide_convert_changes[] = {
    {wide_convert_dst, 1, 0x00},  {wide_convert_dst, 2, 0x00},  {wide_convert_dst, 3, 0x01},
    {wide_convert_dst, 4, 0x00},  {wide_convert_dst, 5, 0x0f},  {wide_convert_dst, 6, 0xe0},
    {wide_convert_dst, 7, 0x00},  {wide_convert_dst, 8, 0xf0},  {wide_convert_dst, 15, 0x00},
    {wide_convert_dst, 16, 0x00}, {wide_convert_dst, 17, 0x01}, {wide_convert_dst, 18, 0x00},
    {wide_convert_dst, 19, 0x41}, {wide_convert_dst, 20, 0x86}, {wide_convert_dst, 21, 0xdf},
    {wide_convert_dst, 22, 0xff}, {wide_convert_dst, 0, 0x00},  {wide_convert_dst, 1, 0x00},
    {wide_convert_dst, 2, 0x01},  {wide_convert_dst, 3, 0x00},  {wide_convert_dst, 4, 0x0f},
    {wide_convert_dst, 5, 0xe0},  {wide_convert_dst, 6, 0x00},  {wide_convert_dst, 7, 0xf0},
    {wide_convert_dst, 8, 0xdf},  {wide_convert_dst, 9, 0x1f},  {wide_convert_dst, 10, 0x00},
    {wide_convert_dst, 11, 0x00}, {wide_convert_dst, 12, 0x01}, {wide_convert_dst, 13, 0x00},
    {wide_convert_dst, 14, 0x41}, {wide_convert_dst, 15, 0x86}, {wide_convert_dst, 18, 0xdf},
    {wide_convert_dst, 19, 0xff}, {wide_convert_dst, 20, 0xd7}, {wide_convert_dst, 21, 0x00},
    {wide_convert_dst, 22, 0x11}, {wide_convert_dst, 23, 0x02}, {wide_convert_dst, 24, 0x1f},
    {wide_convert_dst, 25, 0x00}, {wide_convert_dst, 26, 0xc0}, {wide_convert_dst, 27, 0xff},
    {wide_convert_dst, 28, 0x8d}, {wide_convert_dst, 29, 0x57}, {wide_convert_dst, 30, 0xcd},
    {wide_convert_dst, 31, 0xfd}, {wide_convert_dst, 32, 0xdf}, {wide_convert_dst, 33, 0x01},
    {wide_convert_dst, 0, 0x00},  {wide_convert_dst, 1, 0x00},  {wide_convert_dst, 2, 0x01},
    {wide_convert_dst, 3, 0x00},  {wide_convert_dst, 4, 0x0f},  {wide_convert_dst, 5, 0xe0},
    {wide_convert_dst, 6, 0x00},  {wide_convert_dst, 7, 0xf0},  {wide_convert_dst, 16, 0x41},
    {wide_convert_dst, 17, 0x86}, {wide_convert_dst, 18, 0xdf}, {wide_convert_dst, 19, 0xff},
    {wide_convert_dst, 20, 0xd7}, {wide_convert_dst, 21, 0x00}, {wide_convert_dst, 22, 0x11},
    {wide_convert_dst, 23, 0x02}, {wide_convert_dst, 0, 0x00},  {wide_convert_dst, 1, 0x00},
    {wide_convert_dst, 2, 0x01},  {wide_convert_dst, 3, 0x00},  {wide_convert_dst, 4, 0x0f},
    {wide_convert_dst, 5, 0xe0},  {wide_convert_dst, 6, 0x00},  {wide_convert_dst, 7, 0xf0},
    {wide_convert_dst, 0, 0x00},  {wide_convert_dst, 1, 0x00},  {wide_convert_dst, 2, 0x01},
    {wide_convert_dst, 3, 0x00},  {wide_convert_dst, 4, 0x41},  {wide_convert_dst, 5, 0x86},
    {wide_convert_dst, 6, 0xdf},  {wide_convert_dst, 7, 0xff},  {wide_convert_dst, 12, 0x00},
    {wide_convert_dst, 13, 0x00}, {wide_convert_dst, 14, 0x01}, {wide_convert_dst, 15, 0x00},
    {wide_convert_dst, 16, 0x0f}, {wide_convert_dst, 17, 0xe0}, {wide_convert_dst, 18, 0x00},
    {wide_convert_dst, 19, 0xf0}, {wide_convert_src, 8, 0x00},  {wide_convert_src, 9, 0xf0},
    {wide_convert_src, 10, 0xdf}, {wide_convert_src, 11, 0x1f}, {wide_convert_src, 12, 0x00},
    {wide_convert_src, 13, 0x00}, {wide_convert_src, 14, 0x01}, {wide_convert_src, 15, 0x00},
    {wide_convert_src, 16, 0x01}, {wide_convert_src, 17, 0x00}, {wide_convert_src, 18, 0xdf},
    {wide_convert_src, 19, 0xff}, {wide_convert_src, 20, 0xd7}, {wide_convert_src, 21, 0x00},
    {wide_convert_src, 22, 0x11}, {wide_convert_src, 23, 0x02}, {wide_convert_src, 2, 0x00},
    {wide_convert_src, 4, 0x01},  {wide_convert_src, 5, 0x00},  {wide_convert_src, 6, 0x0f},
    {wide_convert_src, 7, 0xe0},  {wide_convert_src, 8, 0x00},  {wide_convert_src, 9, 0xf0},
    {wide_convert_src, 11, 0xe0}, {wide_convert_src, 12, 0x00}, {wide_convert_src, 13, 0x00},
    {wide_convert_src, 14, 0x01}, {wide_convert_src, 15, 0x00}, {wide_convert_src, 16, 0x41},
    {wide_convert_src, 17, 0x86}, {wide_convert_src, 8, 0x00},  {wide_convert_src, 9, 0xf0},
    {wide_convert_src, 10, 0xdf}, {wide_convert_src, 11, 0x1f}, {wide_convert_src, 12, 0x00},
    {wide_convert_src, 13, 0x00}, {wide_convert_src, 14, 0x01}, {wide_convert_src, 15, 0x00},
};

// End of reference cases wywxyszzpt.
// Reference cases, generated: set wyqvzrgmrw, 14 cases. Do not edit by hand.
enum WideCopyBuffer : int8_t { wide_copy_backend, wide_copy_desc, wide_copy_src, wide_copy_dst };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideCopyRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideCopyCase {
    WideCopyRef self{};
    WideCopyRef surface{};
    int32_t backend_width{};
    WideCopyRef backend_pixels{};
    uint32_t desc_height{};
    int32_t desc_pitch{};
    WideCopyRef desc_data{};
    uint16_t src_data[20]{};
    /// Index into wide_copy_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr WideCopyCase wide_copy_cases[] = {
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     5,
     {wide_copy_src, 0},
     2u,
     14,
     {wide_copy_dst, 1},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     0,
     20},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 0},
     2u,
     18,
     {wide_copy_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     20,
     32},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     7,
     {wide_copy_src, 0},
     2u,
     16,
     {wide_copy_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     52,
     28},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     4,
     {wide_copy_src, 0},
     1u,
     10,
     {wide_copy_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     80,
     8},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     5,
     {wide_copy_src, 0},
     2u,
     -12,
     {wide_copy_dst, 12},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     88,
     20},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     5,
     {-1, 0},
     0u,
     10,
     {-1, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     108,
     0},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 6},
     1u,
     16,
     {wide_copy_src, 8},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     108,
     16},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 0},
     1u,
     16,
     {wide_copy_src, 2},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     124,
     15},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     4,
     {wide_copy_src, 6},
     1u,
     8,
     {wide_copy_src, 8},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     139,
     8},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 0},
     1u,
     16,
     {wide_copy_src, 1},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     147,
     15},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 0},
     1u,
     16,
     {wide_copy_src, 4},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     162,
     13},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     8,
     {wide_copy_src, 0},
     1u,
     16,
     {wide_copy_src, 3},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     175,
     14},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     1,
     {wide_copy_src, 0},
     2u,
     5,
     {wide_copy_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     189,
     4},
    {{wide_copy_backend, 0},
     {wide_copy_desc, 0},
     3,
     {wide_copy_src, 0},
     2u,
     7,
     {wide_copy_dst, 0},
     {32768u, 1u,  61455u, 30720u, 36863u, 0u,   32769u, 17185u, 65535u, 119u,
      273u,   31u, 32736u, 43981u, 65261u, 255u, 1108u,  992u,   4660u,  32770u},
     193,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideCopyChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideCopyChange wide_copy_changes[] = {
    {wide_copy_dst, 1, 0x00},  {wide_copy_dst, 2, 0x80},  {wide_copy_dst, 3, 0x01},
    {wide_copy_dst, 4, 0x00},  {wide_copy_dst, 5, 0x0f},  {wide_copy_dst, 6, 0xf0},
    {wide_copy_dst, 7, 0x00},  {wide_copy_dst, 8, 0x78},  {wide_copy_dst, 9, 0xff},
    {wide_copy_dst, 10, 0x8f}, {wide_copy_dst, 15, 0x00}, {wide_copy_dst, 16, 0x00},
    {wide_copy_dst, 17, 0x01}, {wide_copy_dst, 18, 0x80}, {wide_copy_dst, 19, 0x21},
    {wide_copy_dst, 20, 0x43}, {wide_copy_dst, 21, 0xff}, {wide_copy_dst, 22, 0xff},
    {wide_copy_dst, 23, 0x77}, {wide_copy_dst, 24, 0x00}, {wide_copy_dst, 0, 0x00},
    {wide_copy_dst, 1, 0x80},  {wide_copy_dst, 2, 0x01},  {wide_copy_dst, 3, 0x00},
    {wide_copy_dst, 4, 0x0f},  {wide_copy_dst, 5, 0xf0},  {wide_copy_dst, 6, 0x00},
    {wide_copy_dst, 7, 0x78},  {wide_copy_dst, 8, 0xff},  {wide_copy_dst, 9, 0x8f},
    {wide_copy_dst, 10, 0x00}, {wide_copy_dst, 11, 0x00}, {wide_copy_dst, 12, 0x01},
    {wide_copy_dst, 13, 0x80}, {wide_copy_dst, 14, 0x21}, {wide_copy_dst, 15, 0x43},
    {wide_copy_dst, 18, 0xff}, {wide_copy_dst, 19, 0xff}, {wide_copy_dst, 20, 0x77},
    {wide_copy_dst, 21, 0x00}, {wide_copy_dst, 22, 0x11}, {wide_copy_dst, 23, 0x01},
    {wide_copy_dst, 24, 0x1f}, {wide_copy_dst, 25, 0x00}, {wide_copy_dst, 26, 0xe0},
    {wide_copy_dst, 27, 0x7f}, {wide_copy_dst, 28, 0xcd}, {wide_copy_dst, 29, 0xab},
    {wide_copy_dst, 30, 0xed}, {wide_copy_dst, 31, 0xfe}, {wide_copy_dst, 32, 0xff},
    {wide_copy_dst, 33, 0x00}, {wide_copy_dst, 0, 0x00},  {wide_copy_dst, 1, 0x80},
    {wide_copy_dst, 2, 0x01},  {wide_copy_dst, 3, 0x00},  {wide_copy_dst, 4, 0x0f},
    {wide_copy_dst, 5, 0xf0},  {wide_copy_dst, 6, 0x00},  {wide_copy_dst, 7, 0x78},
    {wide_copy_dst, 8, 0xff},  {wide_copy_dst, 9, 0x8f},  {wide_copy_dst, 10, 0x00},
    {wide_copy_dst, 11, 0x00}, {wide_copy_dst, 12, 0x01}, {wide_copy_dst, 13, 0x80},
    {wide_copy_dst, 16, 0x21}, {wide_copy_dst, 17, 0x43}, {wide_copy_dst, 18, 0xff},
    {wide_copy_dst, 19, 0xff}, {wide_copy_dst, 20, 0x77}, {wide_copy_dst, 21, 0x00},
    {wide_copy_dst, 22, 0x11}, {wide_copy_dst, 23, 0x01}, {wide_copy_dst, 24, 0x1f},
    {wide_copy_dst, 25, 0x00}, {wide_copy_dst, 26, 0xe0}, {wide_copy_dst, 27, 0x7f},
    {wide_copy_dst, 28, 0xcd}, {wide_copy_dst, 29, 0xab}, {wide_copy_dst, 0, 0x00},
    {wide_copy_dst, 1, 0x80},  {wide_copy_dst, 2, 0x01},  {wide_copy_dst, 3, 0x00},
    {wide_copy_dst, 4, 0x0f},  {wide_copy_dst, 5, 0xf0},  {wide_copy_dst, 6, 0x00},
    {wide_copy_dst, 7, 0x78},  {wide_copy_dst, 0, 0x00},  {wide_copy_dst, 1, 0x00},
    {wide_copy_dst, 2, 0x01},  {wide_copy_dst, 3, 0x80},  {wide_copy_dst, 4, 0x21},
    {wide_copy_dst, 5, 0x43},  {wide_copy_dst, 6, 0xff},  {wide_copy_dst, 7, 0xff},
    {wide_copy_dst, 8, 0x77},  {wide_copy_dst, 9, 0x00},  {wide_copy_dst, 12, 0x00},
    {wide_copy_dst, 13, 0x80}, {wide_copy_dst, 14, 0x01}, {wide_copy_dst, 15, 0x00},
    {wide_copy_dst, 16, 0x0f}, {wide_copy_dst, 17, 0xf0}, {wide_copy_dst, 18, 0x00},
    {wide_copy_dst, 19, 0x78}, {wide_copy_dst, 20, 0xff}, {wide_copy_dst, 21, 0x8f},
    {wide_copy_src, 8, 0x00},  {wide_copy_src, 9, 0x78},  {wide_copy_src, 10, 0xff},
    {wide_copy_src, 11, 0x8f}, {wide_copy_src, 12, 0x00}, {wide_copy_src, 13, 0x00},
    {wide_copy_src, 14, 0x01}, {wide_copy_src, 15, 0x80}, {wide_copy_src, 16, 0x01},
    {wide_copy_src, 17, 0x80}, {wide_copy_src, 18, 0xff}, {wide_copy_src, 19, 0xff},
    {wide_copy_src, 20, 0x77}, {wide_copy_src, 21, 0x00}, {wide_copy_src, 22, 0x11},
    {wide_copy_src, 23, 0x01}, {wide_copy_src, 2, 0x00},  {wide_copy_src, 3, 0x80},
    {wide_copy_src, 4, 0x01},  {wide_copy_src, 5, 0x00},  {wide_copy_src, 6, 0x01},
    {wide_copy_src, 7, 0x00},  {wide_copy_src, 8, 0x00},  {wide_copy_src, 9, 0x78},
    {wide_copy_src, 11, 0x78}, {wide_copy_src, 12, 0x00}, {wide_copy_src, 13, 0x00},
    {wide_copy_src, 14, 0x00}, {wide_copy_src, 15, 0x00}, {wide_copy_src, 16, 0x21},
    {wide_copy_src, 17, 0x43}, {wide_copy_src, 8, 0x00},  {wide_copy_src, 9, 0x78},
    {wide_copy_src, 10, 0xff}, {wide_copy_src, 11, 0x8f}, {wide_copy_src, 12, 0xff},
    {wide_copy_src, 13, 0x8f}, {wide_copy_src, 14, 0x01}, {wide_copy_src, 15, 0x80},
    {wide_copy_src, 1, 0x00},  {wide_copy_src, 2, 0x80},  {wide_copy_src, 3, 0x01},
    {wide_copy_src, 4, 0x00},  {wide_copy_src, 5, 0x00},  {wide_copy_src, 6, 0xf0},
    {wide_copy_src, 7, 0x00},  {wide_copy_src, 8, 0x78},  {wide_copy_src, 9, 0x78},
    {wide_copy_src, 10, 0x8f}, {wide_copy_src, 12, 0x00}, {wide_copy_src, 13, 0x00},
    {wide_copy_src, 14, 0x80}, {wide_copy_src, 15, 0x21}, {wide_copy_src, 16, 0x43},
    {wide_copy_src, 4, 0x00},  {wide_copy_src, 5, 0x80},  {wide_copy_src, 6, 0x01},
    {wide_copy_src, 7, 0x00},  {wide_copy_src, 8, 0x00},  {wide_copy_src, 9, 0x80},
    {wide_copy_src, 10, 0x01}, {wide_copy_src, 12, 0x00}, {wide_copy_src, 14, 0x01},
    {wide_copy_src, 15, 0x00}, {wide_copy_src, 16, 0x00}, {wide_copy_src, 17, 0x80},
    {wide_copy_src, 18, 0x01}, {wide_copy_src, 4, 0x80},  {wide_copy_src, 5, 0x01},
    {wide_copy_src, 7, 0x80},  {wide_copy_src, 8, 0x01},  {wide_copy_src, 9, 0x00},
    {wide_copy_src, 10, 0x78}, {wide_copy_src, 11, 0x01}, {wide_copy_src, 12, 0x00},
    {wide_copy_src, 13, 0x78}, {wide_copy_src, 14, 0x00}, {wide_copy_src, 15, 0x00},
    {wide_copy_src, 16, 0x78}, {wide_copy_src, 17, 0x00}, {wide_copy_src, 18, 0x43},
    {wide_copy_dst, 0, 0x00},  {wide_copy_dst, 1, 0x80},  {wide_copy_dst, 5, 0x01},
    {wide_copy_dst, 6, 0x00},  {wide_copy_dst, 0, 0x00},  {wide_copy_dst, 1, 0x80},
    {wide_copy_dst, 2, 0x01},  {wide_copy_dst, 3, 0x00},  {wide_copy_dst, 4, 0x0f},
    {wide_copy_dst, 5, 0xf0},  {wide_copy_dst, 7, 0x00},  {wide_copy_dst, 8, 0x78},
    {wide_copy_dst, 9, 0xff},  {wide_copy_dst, 10, 0x8f}, {wide_copy_dst, 11, 0x00},
    {wide_copy_dst, 12, 0x00},
};

// End of reference cases wyqvzrgmrw.
// Reference cases, generated: set nwyjvqxkpq, 1 case. Do not edit by hand.
enum WideInitBuffer : int8_t { wide_init_backend };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideInitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WideInitCase {
    WideInitRef self{};
    WideInitRef result{};
    /// Index into wide_init_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into wide_init_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WideInitCase wide_init_cases[] = {
    {{wide_init_backend, 0}, {wide_init_backend, 0}, 0, 111, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideInitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr WideInitChange wide_init_changes[] = {
    {wide_init_backend, 29, 0x01},  {wide_init_backend, 60, 0x40},  {wide_init_backend, 61, 0x0a},
    {wide_init_backend, 62, 0x5b},  {wide_init_backend, 65, 0x0b},  {wide_init_backend, 66, 0x5b},
    {wide_init_backend, 68, 0xe0},  {wide_init_backend, 70, 0x5b},  {wide_init_backend, 73, 0x0b},
    {wide_init_backend, 74, 0x5b},  {wide_init_backend, 76, 0x10},  {wide_init_backend, 77, 0x16},
    {wide_init_backend, 78, 0x5b},  {wide_init_backend, 80, 0xd0},  {wide_init_backend, 82, 0x5b},
    {wide_init_backend, 84, 0x30},  {wide_init_backend, 85, 0x1c},  {wide_init_backend, 86, 0x5b},
    {wide_init_backend, 88, 0xd0},  {wide_init_backend, 90, 0x5b},  {wide_init_backend, 92, 0xe0},
    {wide_init_backend, 94, 0x5b},  {wide_init_backend, 97, 0x0b},  {wide_init_backend, 98, 0x5b},
    {wide_init_backend, 100, 0xe0}, {wide_init_backend, 102, 0x5b}, {wide_init_backend, 105, 0x0b},
    {wide_init_backend, 106, 0x5b}, {wide_init_backend, 108, 0x10}, {wide_init_backend, 109, 0x16},
    {wide_init_backend, 110, 0x5b}, {wide_init_backend, 112, 0xd0}, {wide_init_backend, 114, 0x5b},
    {wide_init_backend, 116, 0x30}, {wide_init_backend, 117, 0x1c}, {wide_init_backend, 118, 0x5b},
    {wide_init_backend, 120, 0xd0}, {wide_init_backend, 122, 0x5b}, {wide_init_backend, 124, 0xe0},
    {wide_init_backend, 126, 0x5b}, {wide_init_backend, 129, 0x0b}, {wide_init_backend, 130, 0x5b},
    {wide_init_backend, 132, 0xe0}, {wide_init_backend, 134, 0x5b}, {wide_init_backend, 137, 0x0b},
    {wide_init_backend, 138, 0x5b}, {wide_init_backend, 140, 0x10}, {wide_init_backend, 141, 0x16},
    {wide_init_backend, 142, 0x5b}, {wide_init_backend, 144, 0xd0}, {wide_init_backend, 146, 0x5b},
    {wide_init_backend, 148, 0x30}, {wide_init_backend, 149, 0x1c}, {wide_init_backend, 150, 0x5b},
    {wide_init_backend, 152, 0xd0}, {wide_init_backend, 154, 0x5b}, {wide_init_backend, 156, 0xe0},
    {wide_init_backend, 158, 0x5b}, {wide_init_backend, 161, 0x0b}, {wide_init_backend, 162, 0x5b},
    {wide_init_backend, 164, 0xe0}, {wide_init_backend, 166, 0x5b}, {wide_init_backend, 169, 0x0b},
    {wide_init_backend, 170, 0x5b}, {wide_init_backend, 172, 0x10}, {wide_init_backend, 173, 0x16},
    {wide_init_backend, 174, 0x5b}, {wide_init_backend, 176, 0xd0}, {wide_init_backend, 178, 0x5b},
    {wide_init_backend, 180, 0x30}, {wide_init_backend, 181, 0x1c}, {wide_init_backend, 182, 0x5b},
    {wide_init_backend, 184, 0xd0}, {wide_init_backend, 186, 0x5b}, {wide_init_backend, 188, 0xe0},
    {wide_init_backend, 190, 0x5b}, {wide_init_backend, 193, 0x0b}, {wide_init_backend, 194, 0x5b},
    {wide_init_backend, 196, 0xe0}, {wide_init_backend, 198, 0x5b}, {wide_init_backend, 201, 0x0b},
    {wide_init_backend, 202, 0x5b}, {wide_init_backend, 204, 0x10}, {wide_init_backend, 205, 0x16},
    {wide_init_backend, 206, 0x5b}, {wide_init_backend, 208, 0xd0}, {wide_init_backend, 210, 0x5b},
    {wide_init_backend, 212, 0x30}, {wide_init_backend, 213, 0x1c}, {wide_init_backend, 214, 0x5b},
    {wide_init_backend, 216, 0xd0}, {wide_init_backend, 218, 0x5b}, {wide_init_backend, 220, 0xe0},
    {wide_init_backend, 222, 0x5b}, {wide_init_backend, 225, 0x0b}, {wide_init_backend, 226, 0x5b},
    {wide_init_backend, 228, 0xe0}, {wide_init_backend, 230, 0x5b}, {wide_init_backend, 233, 0x0b},
    {wide_init_backend, 234, 0x5b}, {wide_init_backend, 236, 0x10}, {wide_init_backend, 237, 0x16},
    {wide_init_backend, 238, 0x5b}, {wide_init_backend, 240, 0xd0}, {wide_init_backend, 242, 0x5b},
    {wide_init_backend, 244, 0x30}, {wide_init_backend, 245, 0x1c}, {wide_init_backend, 246, 0x5b},
    {wide_init_backend, 248, 0xd0}, {wide_init_backend, 250, 0x5b}, {wide_init_backend, 320, 0x02},
};

enum WideInitCalled : uint8_t { wide_init_calls_worker };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WideInitCall {
    WideInitCalled called{};
    uint8_t argument_count{};
    WideInitRef arguments[3]{};
    WideInitRef result{};
};

inline constexpr WideInitCall wide_init_calls[] = {
    {wide_init_calls_worker, 3, {{-3, 0}, {-1, 0}, {wide_init_backend, 0}}, {-1, 1}},
};
// End of reference cases nwyjvqxkpq.

using Bytes = std::array<uint8_t, 48>;

/// Applies all recorded changes to a copy of the initial buffer.
template <class T>
T expected(T before, int buffer, const auto& c, const auto& changes) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == buffer)
            bytes.at(change.offset) = change.value;
    }
    return std::bit_cast<T>(bytes);
}

/// Checks untouched bytes as well as the reported changes.
template <class T>
void check_buffer(const T& before, const T& after, int buffer, const auto& c, const auto& changes) {
    const auto want = expected(before, buffer, c, changes);
    OA_CHECK(std::memcmp(&after, &want, sizeof(T)) == 0);
}

/// Builds a display without writing across the blend and key fields.
KingdomsSoftwareBackend display(
    DrawSettings mode,
    SoftwareDisplay storage,
    SoftwareFrame state = {},
    CursorShape cursor = {},
    DrawFlags switches = {}
) {
    KingdomsSoftwareBackend backend{};
    std::memcpy(backend.draw.block_before_marks, &mode, sizeof mode);
    std::memcpy(backend.draw.block_between_marks, &switches, sizeof switches);
    std::memcpy(backend.draw.stored_words, &cursor, sizeof cursor);
    set_software_fields(backend, {storage, state});
    return backend;
}

/// Keeps the alignment of a pixel address independent of its reference number.
oa_ref32 token(auto ref) {
    if (ref.buffer < 0)
        return static_cast<oa_ref32>(ref.offset);
    return (uint32_t(ref.buffer) + 1) * 256 + (uint32_t(ref.offset) ^ 1u);
}

struct Pictures {
    alignas(8) std::array<Bytes, 6> buffers{};
    PictureSurface picture{};

    uint8_t* pixels(oa_ref32 ref) {
        OA_CHECK(ref != 0);
        if (!ref)
            return nullptr;
        return &buffers.at(ref / 256 - 1).at((ref % 256) ^ 1u);
    }

    FrameHooks hooks() {
        FrameHooks result{};
        result.context = this;
        result.pixels = [](void* p, oa_ref32 ref) {
            return static_cast<Pictures*>(p)->pixels(ref);
        };
        return result;
    }

    void check(const Pictures& before, const auto& c, const auto& changes) const {
        for (int i = 1; i < 6; ++i)
            check_buffer(before.buffers[i], buffers[i], i, c, changes);
    }
};

void check_stride_and_state() {
    for (const auto& c : bits_cases) {
        DrawSettings mode{};
        mode.width = c.backend_width;
        mode.depth = c.backend_depth;
        SoftwareDisplay state{};
        state.frame = token(c.backend_pixels);
        const auto backend = display(mode, state);
        const int32_t before = static_cast<int32_t>(0xababababu);
        int32_t pitch = before;
        OA_CHECK(SoftwareBackend::lock_bits(backend, pitch) == token(c.result));
        check_buffer(before, pitch, c.stride.buffer, c, bits_changes);
    }
    for (const auto& c : store_words_cases) {
        KingdomsSoftwareBackend backend{};
        std::memset(&backend, 0x55, sizeof backend);
        const auto before = backend;
        SoftwareBackend::set_pending_cursor(
            backend, {c.arg0, c.arg1, c.arg2, c.arg3, c.arg4, c.arg5, c.arg6}
        );
        check_buffer(before, backend, c.self.buffer, c, store_words_changes);
    }
}

/// The frame column or row of a cursor's first pixel: its place less its hot spot.
int32_t cursor_edge(int32_t place, int32_t hot) {
    return static_cast<int32_t>(static_cast<uint32_t>(place) - static_cast<uint32_t>(hot));
}

/// The recorded saves and puts of the pixels under the cursor, on the shared
/// save and restore with the display's own rule for its saved mark.
void check_background(const auto& cases, const auto& changes, bool save) {
    namespace drawing = oa::present::drawing;
    for (const auto& c : cases) {
        DrawSettings mode{};
        mode.width = c.backend_width;
        mode.height = c.backend_height;
        SoftwareFrame state{};
        state.phase = c.backend_saved;
        state.cursor_x = c.backend_x;
        state.cursor_y = c.backend_y;
        auto backend = display(
            mode,
            {},
            state,
            {0, c.backend_columns, c.backend_rows, c.backend_hot_x, c.backend_hot_y}
        );
        const auto initial = backend;
        Pictures pictures{};
        pictures.buffers[save_under_dst].fill(0xa5);
        std::memcpy(pictures.buffers[c.source.buffer].data(), c.src_data, sizeof c.src_data);
        const auto before = pictures;
        const int32_t x = cursor_edge(c.backend_x, c.backend_hot_x);
        const int32_t y = cursor_edge(c.backend_y, c.backend_hot_y);
        auto frame = frame_plane(
            pictures.pixels(token(save ? c.source : c.target)), c.pitch, mode.width, mode.height
        );
        auto under = frame_plane(
            pictures.pixels(token(save ? c.target : c.source)),
            c.backend_columns,
            c.backend_columns,
            c.backend_rows
        );
        if (save) {
            drawing::save_under(under, frame, x, y, copy_sample_pairs);
            if (cursor_reaches_columns(x, c.backend_columns, mode.width)) {
                auto fields = software_fields(backend);
                fields.frame.phase = 1;
                set_software_fields(backend, fields);
            }
        } else if (c.backend_saved) {
            drawing::restore_under(frame, under, x, y, copy_sample_pairs);
        }
        check_buffer(initial, backend, c.self.buffer, c, changes);
        pictures.check(before, c, changes);
    }
}

/// The recorded cursor stamps, on the shared paint with the display's two
/// rules for a clear sample.
void check_masks() {
    namespace drawing = oa::present::drawing;
    for (const auto& c : masked_cases) {
        SoftwareFrame state{};
        state.cursor = token(c.backend_mask);
        CursorShape cursor{};
        cursor.texture = token(c.backend_picture);
        cursor.width = c.backend_columns;
        cursor.height = c.backend_rows;
        cursor.scale_x = c.backend_sx;
        cursor.scale_y = c.backend_sy;
        Pictures pictures{};
        pictures.picture.pixels = token(c.picture_pixels);
        pictures.buffers[masked_dst].fill(0xa5);
        std::memcpy(pictures.buffers[masked_src].data(), c.src_data, sizeof c.src_data);
        std::memcpy(pictures.buffers[masked_alt].data(), c.alt_data, sizeof c.alt_data);
        const auto before = pictures;
        const auto extent = drawn_extent(cursor);
        if (cursor.texture && cursor_reaches_columns(c.x, extent.width, c.right)) {
            auto frame = frame_plane(pictures.pixels(token(c.target)), c.pitch, c.right, c.bottom);
            const auto shape = frame_plane(
                pictures.pixels(c.mode ? state.cursor : pictures.picture.pixels),
                cursor.width,
                extent.width,
                extent.height
            );
            if (c.mode)
                drawing::paint_cursor(frame, shape, c.x, c.y, put_cached_sample);
            else
                drawing::paint_cursor(frame, shape, c.x, c.y, put_opaque_sample);
        }
        pictures.check(before, c, masked_changes);
    }
}

/// A row too short for any group needs no pixel storage.
void check_short_conversion() {
    DrawSettings mode{};
    mode.width = 3;
    SurfaceDescription surface{};
    surface.height = 1;
    Pictures pictures{};
    SoftwareMmxBackend::convert_rows(display(mode, {}), surface, pictures.hooks());
}

void check_wide_backend() {
    for (const auto& c : wide_init_cases) {
        KingdomsSoftwareMmxBackend backend{};
        backend.draw.calls = OA_KINGDOMS_RENDERER_SOFTWARE_MMX;
        const auto before = backend;

        const auto want = expected(before, c.self.buffer, c, wide_init_changes);
        const auto initialized = software_fields(want).display;
        SoftwareHooks hooks{};
        hooks.software_calls = OA_KINGDOMS_RENDERER_SOFTWARE;
        hooks.copy_indexed = initialized.spans[0][0];
        hooks.sample_span = initialized.spans[0][1];
        hooks.blend_span = initialized.spans[0][2];
        hooks.indexed_span = initialized.spans[0][4];
        hooks.skip_span = initialized.spans[0][5];
        hooks.scaled_span = initialized.spans[0][6];

        struct Setup {
            KingdomsSoftwareBackend& backend;
            std::span<const WideInitCall> calls;
        };

        Setup setup{backend, std::span(wide_init_calls).subspan(c.first_call, c.call_count)};
        hooks.context = &setup;
        hooks.start_worker = [](void* p, KingdomsSoftwareBackend& object, uint32_t stack) {
            auto& init = *static_cast<Setup*>(p);
            OA_CHECK(!init.calls.empty());
            if (init.calls.empty())
                return;
            const auto& call = init.calls.front();
            OA_CHECK(call.called == wide_init_calls_worker);
            OA_CHECK(stack == call.arguments[1].offset);
            OA_CHECK(call.arguments[2].buffer == wide_init_backend && &object == &init.backend);
            OA_CHECK(object.draw.calls == OA_KINGDOMS_RENDERER_SOFTWARE);
            init.calls = init.calls.subspan(1);
        };
        auto& result =
            SoftwareMmxBackend::construct(backend, OA_KINGDOMS_RENDERER_SOFTWARE_MMX, hooks);
        OA_CHECK(setup.calls.empty());
        OA_CHECK(c.result.buffer == c.self.buffer && &result == &backend);
        OA_CHECK(std::memcmp(&backend, &want, sizeof backend) == 0);
    }
    for (const auto& c : wide_clear_cases) {
        DrawSettings mode{};
        mode.width = c.backend_width;
        mode.height = c.backend_height;
        SoftwareDisplay state{};
        state.frame = token(c.backend_pixels);
        Pictures pictures{};
        pictures.buffers[wide_clear_dst].fill(0xa5);
        const auto before = pictures;
        SoftwareMmxBackend::clear(
            display(mode, state), c.colour, c.unused_a, c.unused_b, pictures.hooks()
        );
        pictures.check(before, c, wide_clear_changes);
    }
}

void check_rows(const auto& cases, const auto& changes, auto transfer) {
    for (const auto& c : cases) {
        DrawSettings mode{};
        mode.width = c.backend_width;
        SoftwareDisplay state{};
        state.frame = token(c.backend_pixels);
        SurfaceDescription surface{};
        surface.height = c.desc_height;
        surface.pitch = c.desc_pitch;
        surface.pixels = token(c.desc_data);
        Pictures pictures{};
        pictures.buffers[wide_copy_dst].fill(0xa5);
        std::memcpy(pictures.buffers[wide_copy_src].data(), c.src_data, sizeof c.src_data);
        const auto before = pictures;
        transfer(display(mode, state), surface, pictures.hooks());
        pictures.check(before, c, changes);
    }
}

/// Checks the complete descriptor at entry and the surface lock arguments.
int32_t check_lock(const auto& call, oa_ref32 ref, SurfaceDescription& out, uint32_t flags) {
    OA_CHECK(call.argument_count == 5);
    OA_CHECK(ref == token(call.arguments[0]));
    OA_CHECK(call.arguments[1].offset == 0 && call.arguments[2].buffer == -2);
    OA_CHECK(flags == call.arguments[3].offset && call.arguments[4].offset == 0);
    const SurfaceDescription initial{108};
    OA_CHECK(std::memcmp(&out, &initial, sizeof out) == 0);
    return static_cast<int32_t>(call.result.offset);
}

void check_unlock(const auto& call, oa_ref32 ref) {
    OA_CHECK(call.argument_count == 2);
    OA_CHECK(ref == token(call.arguments[0]) && call.arguments[1].offset == 0);
}

KingdomsSoftwareBackend lock_display(const auto& c) {
    DrawSettings mode{};
    mode.width = c.backend_width;
    SoftwareDisplay state{};
    state.frame = token(c.backend_pixels);
    state.primary = token(c.backend_surface);
    return display(mode, state, {}, {}, {c.backend_active});
}

void check_locks() {
    for (const auto& c : get_bits_cases) {
        auto calls = std::span(get_bits_calls).subspan(c.first_call, c.call_count);
        FrameHooks hooks{};
        hooks.context = &calls;
        hooks.lock = [](void* p, oa_ref32 ref, SurfaceDescription& out, uint32_t flags) {
            auto& queue = *static_cast<std::span<const GetBitsCall>*>(p);
            OA_CHECK(!queue.empty());
            if (queue.empty())
                return -1;
            const auto& call = queue.front();
            queue = queue.subspan(1);
            OA_CHECK(call.called == get_bits_calls_lock);
            const auto status = check_lock(call, ref, out, flags);
            out.pitch = status == 1 ? 19 : -13;
            out.pixels = status == 1 ? 808 : 909;
            return status;
        };
        const oa_ref32 pixel_fill = 0xababababu;
        const int32_t pitch_fill = static_cast<int32_t>(0xcdcdcdcdu);
        auto pixels = pixel_fill;
        auto pitch = pitch_fill;
        OA_CHECK(
            render_lock_or_cached_bits(lock_display(c), c.request, pixels, pitch, hooks) == c.result
        );
        OA_CHECK(calls.empty());
        check_buffer(pixel_fill, pixels, c.pixel_out.buffer, c, get_bits_changes);
        check_buffer(pitch_fill, pitch, c.pitch_out.buffer, c, get_bits_changes);
    }
    for (const auto& c : release_bits_cases) {
        auto calls = std::span(release_bits_calls).subspan(c.first_call, c.call_count);
        FrameHooks hooks{};
        hooks.context = &calls;
        hooks.unlock = [](void* p, oa_ref32 ref) {
            auto& queue = *static_cast<std::span<const ReleaseBitsCall>*>(p);
            OA_CHECK(!queue.empty());
            if (queue.empty())
                return;
            OA_CHECK(queue.front().called == release_bits_calls_unlock);
            check_unlock(queue.front(), ref);
            queue = queue.subspan(1);
        };
        render_unlock_surface_if_flag(lock_display(c), c.request, hooks);
        OA_CHECK(calls.empty());
    }
}

template <class Call>
struct FrameRun {
    std::span<const Call> calls{};
    PaletteLock lock{};
    Pictures pictures{};
    uint32_t event{};

    Call next(uint8_t kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    FrameHooks bind() {
        lock.hooks.context = this;
        lock.hooks.exchange = [](void* p, uint32_t word) {
            auto& run = *static_cast<FrameRun*>(p);
            const auto call = run.next(begin_frame_calls_exchange);
            OA_CHECK(call.arguments[0].buffer == -3);
            OA_CHECK(word == call.arguments[1].offset);
            if (!word)
                OA_CHECK(run.lock.owner == 0);
            return uint32_t(call.result.offset);
        };
        lock.hooks.wait = [](void* p) {
            auto& run = *static_cast<FrameRun*>(p);
            const auto call = run.next(begin_frame_calls_wait);
            OA_CHECK(call.arguments[0].offset == run.event);
            OA_CHECK(call.arguments[1].offset == 4294967295u);
        };
        lock.hooks.signal = [](void* p) {
            auto& run = *static_cast<FrameRun*>(p);
            const auto call = run.next(begin_frame_calls_signal);
            OA_CHECK(call.arguments[0].offset == run.event);
        };
        FrameHooks hooks{};
        hooks.context = this;
        hooks.pixels = [](void* p, oa_ref32 ref) {
            return static_cast<FrameRun*>(p)->pictures.pixels(ref);
        };
        hooks.lock = [](void* p, oa_ref32 ref, SurfaceDescription& surface, uint32_t flags) {
            auto& run = *static_cast<FrameRun*>(p);
            OA_CHECK(run.lock.owner == 4660);
            const auto call = run.next(begin_frame_calls_lock);
            const auto status = check_lock(call, ref, surface, flags);
            surface.pitch = 12;
            surface.pixels = token(BeginFrameRef{begin_frame_src, 0});
            return status;
        };
        hooks.unlock = [](void* p, oa_ref32 ref) {
            auto& run = *static_cast<FrameRun*>(p);
            OA_CHECK(run.lock.owner == 4660);
            check_unlock(run.next(begin_frame_calls_unlock), ref);
        };
        return hooks;
    }
};

template <class Call, size_t N>
void check_frames(const auto& cases, const auto& changes, const Call (&calls)[N], auto operation) {
    for (const auto& c : cases) {
        DrawSettings mode{};
        mode.width = c.backend_width;
        mode.height = c.backend_height;
        SoftwareFrame state{};
        state.phase = c.backend_saved;
        state.cursor_x = c.backend_x;
        state.cursor_y = c.backend_y;
        SoftwareDisplay storage{};
        storage.primary = token(c.backend_surface);
        state.cursor = token(c.backend_mask);
        state.saved[0] = token(c.backend_under);
        const CursorShape cursor{
            token(c.backend_picture),
            c.backend_columns,
            c.backend_rows,
            c.backend_hot_x,
            c.backend_hot_y,
            c.backend_sx,
            c.backend_sy
        };
        auto backend = display(mode, storage, state, cursor, {c.backend_active});
        backend.draw.draw_mark = c.backend_marked;
        const auto initial = backend;
        FrameRun<Call> run{};
        run.calls = std::span(calls).subspan(c.first_call, c.call_count);
        run.event = c.event;
        run.lock.owner = c.owner;
        auto& pictures = run.pictures;
        pictures.buffers[begin_frame_dst].fill(0xa5);
        std::memcpy(pictures.buffers[begin_frame_src].data(), c.src_data, sizeof c.src_data);
        std::memcpy(pictures.buffers[begin_frame_alt].data(), c.alt_data, sizeof c.alt_data);
        const auto before = pictures;
        operation(backend, run.lock, run.bind());
        OA_CHECK(run.calls.empty());
        OA_CHECK(run.lock.owner == (c.owner_written ? c.owner_after : c.owner));
        check_buffer(initial, backend, c.self.buffer, c, changes);
        pictures.check(before, c, changes);
    }
}

struct TextureRun {
    std::span<const MetricsCall> calls{};
    ImageBuffers images{};
    TextureMetrics texture{};
    TextureMetrics want{};
    oa_ref32 source{};
    oa_ref32 operation{};

    MetricsCall next(MetricsCalled kind) {
        OA_CHECK(!calls.empty());
        if (calls.empty())
            return {};
        const auto call = calls.front();
        calls = calls.subspan(1);
        OA_CHECK(call.called == kind);
        return call;
    }

    void check_allocation() {
        if (calls.empty() || calls.front().called != metrics_calls_allocate)
            return;
        auto call = next(metrics_calls_allocate);
        OA_CHECK(call.arguments[0].buffer == -3);
        OA_CHECK(texture.pixels != source && call.result.buffer == metrics_dst);
        OA_CHECK(images.bytes(texture.pixels).size() == uint32_t(call.arguments[1].offset));
    }

    static int32_t measure(void* p, oa_ref32 operation, uint32_t mask, TextureLevels levels) {
        auto& run = *static_cast<TextureRun*>(p);
        const auto call = run.next(metrics_calls_measure);
        OA_CHECK(operation == run.operation && mask == call.arguments[0].offset);
        OA_CHECK(call.arguments[1].buffer == metrics_texture);
        OA_CHECK(call.arguments[1].offset == offsetof(TextureMetrics, levels));
        const auto wanted_levels = run.want.levels;
        OA_CHECK(std::memcmp(&levels, &wanted_levels, sizeof levels) == 0);
        return int32_t(call.result.offset);
    }
};

void check_metrics() {
    for (const auto& c : metrics_cases) {
        TextureRun run{};
        run.calls = std::span(metrics_calls).subspan(c.first_call, c.call_count);
        std::array<uint8_t, 73> initial{};
        initial.fill(0xa5);
        run.texture = std::bit_cast<TextureMetrics>(initial);
        run.want = expected(run.texture, metrics_texture, c, metrics_changes);
        TextureDevice device{};
        device.alignment = c.device_alignment;
        device.measure = 67;
        run.operation = device.measure;
        Bytes src{};
        std::memcpy(src.data(), c.src_data, sizeof c.src_data);
        run.source = run.images.allocate(src.size());
        std::memcpy(run.images.bytes(run.source).data(), src.data(), src.size());
        auto& result = render_init_texture_metrics(
            run.texture,
            device,
            c.format,
            c.width,
            c.height,
            run.source,
            c.mips,
            c.tag,
            c.copy,
            run.images,
            {&run, TextureRun::measure}
        );
        OA_CHECK(c.result.buffer == c.self.buffer && &result == &run.texture);
        run.check_allocation();
        OA_CHECK(run.calls.empty());
        const auto want_src = expected(src, metrics_src, c, metrics_changes);
        OA_CHECK(std::ranges::equal(run.images.bytes(run.source), want_src));
        auto actual = run.texture;
        if (actual.pixels == run.source)
            actual.pixels = c.ids_source;
        else {
            const auto dst = run.images.bytes(actual.pixels);
            const auto want_dst = expected(Bytes{}, metrics_dst, c, metrics_changes);
            OA_CHECK(
                dst.size() <= want_dst.size() &&
                std::equal(dst.begin(), dst.end(), want_dst.begin())
            );
            actual.pixels = c.ids_target;
        }
        OA_CHECK(std::memcmp(&actual, &run.want, sizeof actual) == 0);
    }
}

} // namespace

void check_render_core_18() {
    OA_CHECK(oa::kingdoms::present::core::pending_render_core_18().empty());
    check_stride_and_state();
    check_background(save_under_cases, save_under_changes, true);
    check_background(put_under_cases, put_under_changes, false);
    check_masks();
    check_locks();
    check_frames(
        begin_frame_cases, begin_frame_changes, begin_frame_calls, SoftwareBackend::lock_frame
    );
    check_frames(
        end_frame_cases, end_frame_changes, end_frame_calls, SoftwareBackend::unlock_frame
    );
    check_wide_backend();
    check_short_conversion();
    check_rows(wide_copy_cases, wide_copy_changes, SoftwareMmxBackend::copy_rows);
    check_rows(wide_convert_cases, wide_convert_changes, SoftwareMmxBackend::convert_rows);
    check_metrics();
}
