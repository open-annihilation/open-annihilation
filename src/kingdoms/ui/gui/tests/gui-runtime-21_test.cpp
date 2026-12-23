// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text table, font glyph widths, image names, and the button that never takes focus.

#include "oa/kingdoms/ui/gui/text_handler.hpp"

#include "oa/boneyards/toolkit.hpp"
#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/test/check.hpp"

#include <algorithm>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

// Reference cases, generated: set tjvwtqktng, 4 cases. Do not edit by hand.
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct IsKeyDownRef {
    int8_t buffer{};
    int64_t offset{};
};

struct IsKeyDownCase {
    const char* name{};
    uint32_t key{};
    uint32_t result{};
    /// Index into is_key_down_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr IsKeyDownCase is_key_down_cases[] = {
    {"up", 0u, 0u, 0, 1},
    {"down", 65u, 1u, 1, 1},
    {"wide", 405u, 257u, 2, 1},
    {"mixed", 9u, 16909057u, 3, 1},
};

enum IsKeyDownCalled : uint8_t { is_key_down_calls_key_down };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct IsKeyDownCall {
    IsKeyDownCalled called{};
    uint8_t argument_count{};
    IsKeyDownRef arguments[1]{};
    IsKeyDownRef result{};
};

inline constexpr IsKeyDownCall is_key_down_calls[] = {
    {is_key_down_calls_key_down, 1, {{-1, 0}}, {-1, 0}},
    {is_key_down_calls_key_down, 1, {{-1, 65}}, {-1, 1}},
    {is_key_down_calls_key_down, 1, {{-1, 405}}, {-1, 256}},
    {is_key_down_calls_key_down, 1, {{-1, 9}}, {-1, 16909060}},
};
// End of reference cases tjvwtqktng.

// Reference cases, generated: set znqxksyxhq, 13 cases. Do not edit by hand.
enum GlyphExtentBuffer : int8_t { glyph_extent_fonts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GlyphExtentRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GlyphExtentCase {
    const char* name{};
    GlyphExtentRef self{};
    int32_t font_index{};
    uint32_t character{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span0{};
    int32_t fonts_extra0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    uint8_t fonts_base1{};
    int32_t fonts_loaded1{};
    int32_t fonts_span_b{};
    int32_t fonts_extra_b{};
    uint8_t fonts_base11{};
    int32_t fonts_loaded11{};
    int32_t fonts_span11{};
    int32_t fonts_extra11{};
    int32_t result{};
};

inline constexpr GlyphExtentCase glyph_extent_cases[] = {
    {"letter", {glyph_extent_fonts, 0}, 0, 65u, 0, 0u, 1, 0, 0, 10, 3, 0u, 0, 0, 0, 0u, 0, 0, 0,
     13},
    {"no current",
     {glyph_extent_fonts, 0},
     -1,
     65u,
     -1,
     0u,
     1,
     0,
     0,
     10,
     3,
     0u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0},
    {"current zero",
     {glyph_extent_fonts, 0},
     -1,
     65u,
     0,
     0u,
     1,
     0,
     0,
     10,
     3,
     0u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     13},
    {"below", {glyph_extent_fonts, 0}, -2, 65u, 0, 0u, 1, 0, 0, 10, 3, 0u, 0, 0, 0, 0u, 0, 0, 0, 0},
    {"past end", {glyph_extent_fonts, 0}, 12, 65u, 0, 0u, 1, 0, 0, 10, 3, 0u, 0, 0, 0, 0u, 0, 0, 0,
     0},
    {"unloaded", {glyph_extent_fonts, 0}, 0, 65u, 0, 0u, 0, 0, 0, 10, 3, 0u, 0, 0, 0, 0u, 0, 0, 0,
     0},
    {"second font",
     {glyph_extent_fonts, 0},
     1,
     0u,
     0,
     0u,
     0,
     0,
     0,
     0,
     0,
     0u,
     1,
     7,
     1,
     0u,
     0,
     0,
     0,
     8},
    {"low byte", {glyph_extent_fonts, 0}, 0, 321u, 0, 0u, 1, 0, 0, 10, 3, 0u, 0, 0, 0, 0u, 0, 0, 0,
     13},
    {"last font", {glyph_extent_fonts, 0}, 11, 0u, 0, 0u, 0, 0, 0, 0, 0, 0u, 0, 0, 0, 0u, 1, 4, 6,
     10},
    {"current last",
     {glyph_extent_fonts, 0},
     -1,
     0u,
     11,
     0u,
     0,
     0,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     1,
     4,
     6,
     10},
    {"current below",
     {glyph_extent_fonts, 0},
     -1,
     0u,
     -5,
     0u,
     1,
     9,
     9,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0},
    {"base shifts",
     {glyph_extent_fonts, 0},
     0,
     65u,
     0,
     1u,
     1,
     0,
     0,
     10,
     3,
     0u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     0},
    {"first glyph",
     {glyph_extent_fonts, 0},
     0,
     0u,
     0,
     0u,
     1,
     8,
     2,
     0,
     0,
     0u,
     0,
     0,
     0,
     0u,
     0,
     0,
     0,
     10},
};
// End of reference cases znqxksyxhq.

// Reference cases, generated: set jvxxpyrhyr, 1 case. Do not edit by hand.
enum NofocusConstructBuffer : int8_t { nofocus_construct_button };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NofocusConstructRef {
    int8_t buffer{};
    int64_t offset{};
};

struct NofocusConstructCase {
    const char* name{};
    NofocusConstructRef self{};
    NofocusConstructRef result{};
    /// Index into nofocus_construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into nofocus_construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr NofocusConstructCase nofocus_construct_cases[] = {
    {"stores the focus free word",
     {nofocus_construct_button, 0},
     {nofocus_construct_button, 0},
     0,
     4,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct NofocusConstructChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr NofocusConstructChange nofocus_construct_changes[] = {
    {nofocus_construct_button, 0, 0x10},
    {nofocus_construct_button, 1, 0x94},
    {nofocus_construct_button, 2, 0xef},
    {nofocus_construct_button, 3, 0x00},
};

enum NofocusConstructCalled : uint8_t { nofocus_construct_calls_construct_button };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct NofocusConstructCall {
    NofocusConstructCalled called{};
    uint8_t argument_count{};
    NofocusConstructRef arguments[1]{};
    NofocusConstructRef result{};
};

inline constexpr NofocusConstructCall nofocus_construct_calls[] = {
    {nofocus_construct_calls_construct_button, 1, {{nofocus_construct_button, 0}}, {-1, 0}},
};
// End of reference cases jvxxpyrhyr.

// Reference cases, generated: set jjsypvjjpz, 2 cases. Do not edit by hand.
enum LoadStreamBuffer : int8_t { load_stream_button, load_stream_source };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LoadStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LoadStreamCase {
    const char* name{};
    LoadStreamRef self{};
    LoadStreamRef stream{};
    LoadStreamRef result{};
    /// Index into load_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LoadStreamCase load_stream_cases[] = {
    {"reads then loads",
     {load_stream_button, 0},
     {load_stream_source, 0},
     {load_stream_button, 0},
     0,
     2},
    {"null stream", {load_stream_button, 0}, {-1, 0}, {load_stream_button, 0}, 2, 2},
};

enum LoadStreamCalled : uint8_t { load_stream_calls_read_number, load_stream_calls_load_button };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LoadStreamCall {
    LoadStreamCalled called{};
    uint8_t argument_count{};
    LoadStreamRef arguments[2]{};
    LoadStreamRef result{};
};

inline constexpr LoadStreamCall load_stream_calls[] = {
    {load_stream_calls_read_number, 2, {{load_stream_source, 0}, {-2, 0}}, {-1, 0}},
    {load_stream_calls_load_button, 2, {{load_stream_button, 0}, {load_stream_source, 0}}, {-1, 0}},
    {load_stream_calls_read_number, 2, {{-1, 0}, {-2, 0}}, {-1, 0}},
    {load_stream_calls_load_button, 2, {{load_stream_button, 0}, {-1, 0}}, {-1, 0}},
};
// End of reference cases jjsypvjjpz.

// Reference cases, generated: set xrztvwmqks, 4 cases. Do not edit by hand.
enum WriteStreamBuffer : int8_t {
    write_stream_button,
    write_stream_stream,
    write_stream_adjust,
    write_stream_box,
    write_stream_flush_words
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteStreamRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteStreamCase {
    const char* name{};
    WriteStreamRef self{};
    WriteStreamRef form{};
    WriteStreamRef stream_methods{};
    uint32_t stream_state{};
    WriteStreamRef stream_buffer{};
    uint32_t stream_state_at_4{};
    WriteStreamRef stream_buffer_at_4{};
    int32_t adjust_value{};
    WriteStreamRef box_methods{};
    uint32_t flush_words_flush{};
    int32_t result{};
    /// Index into write_stream_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteStreamCase write_stream_cases[] = {
    {"already marked",
     {write_stream_button, 0},
     {write_stream_stream, 0},
     {write_stream_adjust, 0},
     6u,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     {write_stream_flush_words, 0},
     10900752u,
     77,
     0,
     4},
    {"bit one set",
     {write_stream_button, 0},
     {write_stream_stream, 0},
     {write_stream_adjust, 0},
     2u,
     {-1, 0},
     0u,
     {-1, 0},
     0,
     {write_stream_flush_words, 0},
     10900752u,
     77,
     4,
     4},
    {"flush fails",
     {write_stream_button, 0},
     {write_stream_stream, 0},
     {write_stream_adjust, 0},
     0u,
     {write_stream_box, 0},
     0u,
     {-1, 0},
     0,
     {write_stream_flush_words, 0},
     10900752u,
     77,
     8,
     6},
    {"adjust skips",
     {write_stream_button, 0},
     {write_stream_stream, 0},
     {write_stream_adjust, 0},
     0u,
     {-1, 0},
     6u,
     {-1, 0},
     4,
     {write_stream_flush_words, 0},
     10900752u,
     77,
     14,
     4},
};

enum WriteStreamCalled : uint8_t {
    write_stream_calls_write_number,
    write_stream_calls_write_fill,
    write_stream_calls_write_byte,
    write_stream_calls_flush,
    write_stream_calls_report,
    write_stream_calls_write_button
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteStreamCall {
    WriteStreamCalled called{};
    uint8_t argument_count{};
    WriteStreamRef arguments[3]{};
    WriteStreamRef result{};
};

inline constexpr WriteStreamCall write_stream_calls[] = {
    {write_stream_calls_write_number, 2, {{write_stream_stream, 0}, {-1, 1}}, {-1, 11}},
    {write_stream_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_stream_calls_write_byte, 2, {{write_stream_stream, 0}, {-1, 10}}, {-1, 0}},
    {write_stream_calls_write_button,
     2,
     {{write_stream_button, 0}, {write_stream_stream, 0}},
     {-1, 77}},
    {write_stream_calls_write_number, 2, {{write_stream_stream, 0}, {-1, 1}}, {-1, 11}},
    {write_stream_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_stream_calls_write_byte, 2, {{write_stream_stream, 0}, {-1, 10}}, {-1, 0}},
    {write_stream_calls_write_button,
     2,
     {{write_stream_button, 0}, {write_stream_stream, 0}},
     {-1, 77}},
    {write_stream_calls_write_number, 2, {{write_stream_stream, 0}, {-1, 1}}, {-1, 11}},
    {write_stream_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_stream_calls_write_byte, 2, {{write_stream_stream, 0}, {-1, 10}}, {-1, 0}},
    {write_stream_calls_flush, 1, {{write_stream_box, 0}}, {-1, 4294967295}},
    {write_stream_calls_report, 3, {{write_stream_stream, 0}, {-1, 4}, {-1, 0}}, {-1, 0}},
    {write_stream_calls_write_button,
     2,
     {{write_stream_button, 0}, {write_stream_stream, 0}},
     {-1, 77}},
    {write_stream_calls_write_number, 2, {{write_stream_stream, 0}, {-1, 1}}, {-1, 11}},
    {write_stream_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_stream_calls_write_byte, 2, {{write_stream_stream, 0}, {-1, 10}}, {-1, 0}},
    {write_stream_calls_write_button,
     2,
     {{write_stream_button, 0}, {write_stream_stream, 0}},
     {-1, 77}},
};
// End of reference cases xrztvwmqks.

// Reference cases, generated: set wrqmvzvgrt, 9 cases. Do not edit by hand.
enum PeekMessageBuffer : int8_t { peek_message_watch, peek_message_message };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PeekMessageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PeekMessageCase {
    const char* name{};
    PeekMessageRef self{};
    PeekMessageRef out{};
    int32_t watch_seen{};
    uint32_t result{};
    /// Index into peek_message_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into peek_message_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PeekMessageCase peek_message_cases[] = {
    {"null out", {peek_message_watch, 0}, {-1, 0}, 0, 2863267840u, 0, 0, 0, 0},
    {"mouse", {peek_message_watch, 0}, {peek_message_message, 0}, 0, 1u, 0, 20, 0, 1},
    {"wide y", {peek_message_watch, 0}, {peek_message_message, 0}, 0, 257u, 20, 20, 1, 1},
    {"key", {peek_message_watch, 0}, {peek_message_message, 0}, 0, 1u, 40, 20, 2, 2},
    {"wide key", {peek_message_watch, 0}, {peek_message_message, 0}, 0, 257u, 60, 20, 4, 2},
    {"display", {peek_message_watch, 0}, {peek_message_message, 0}, 1, 1u, 80, 20, 6, 3},
    {"wide display", {peek_message_watch, 0}, {peek_message_message, 0}, 1, 257u, 100, 20, 9, 3},
    {"same generation",
     {peek_message_watch, 0},
     {peek_message_message, 0},
     261,
     256u,
     120,
     4,
     12,
     3},
    {"nothing", {peek_message_watch, 0}, {peek_message_message, 0}, 4, 0u, 124, 4, 15, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PeekMessageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PeekMessageChange peek_message_changes[] = {
    {peek_message_message, 0, 0x05},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x04},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x08}, {peek_message_message, 13, 0x00},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x00}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 0, 0x05},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x04},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x00}, {peek_message_message, 13, 0x01},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x00}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 0, 0x06},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x41},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x00},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x00}, {peek_message_message, 13, 0x00},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x00}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 0, 0x06},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x01},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x00},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x00}, {peek_message_message, 13, 0x00},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x00}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 0, 0x03},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x09},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x08}, {peek_message_message, 13, 0x00},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x07}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 0, 0x03},  {peek_message_message, 1, 0x00},
    {peek_message_message, 2, 0x00},  {peek_message_message, 3, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 8, 0x09},  {peek_message_message, 9, 0x00},
    {peek_message_message, 10, 0x00}, {peek_message_message, 11, 0x00},
    {peek_message_message, 12, 0x00}, {peek_message_message, 13, 0x01},
    {peek_message_message, 14, 0x00}, {peek_message_message, 15, 0x00},
    {peek_message_message, 16, 0x07}, {peek_message_message, 17, 0x00},
    {peek_message_message, 18, 0x00}, {peek_message_message, 19, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
    {peek_message_message, 4, 0x00},  {peek_message_message, 5, 0x00},
    {peek_message_message, 6, 0x00},  {peek_message_message, 7, 0x00},
};

enum PeekMessageCalled : uint8_t {
    peek_message_calls_mouse,
    peek_message_calls_key,
    peek_message_calls_display
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PeekMessageCall {
    PeekMessageCalled called{};
    uint8_t argument_count{};
    PeekMessageRef arguments[1]{};
    PeekMessageRef result{};
};

inline constexpr PeekMessageCall peek_message_calls[] = {
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 1}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 1}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 65}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 256}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 0}},
    {peek_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 0}},
    {peek_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 0}},
    {peek_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {peek_message_calls_key, 0, {}, {-1, 0}},
    {peek_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases wrqmvzvgrt.

// Reference cases, generated: set kgyvvxhmpx, 6 cases. Do not edit by hand.
enum PopMessageBuffer : int8_t { pop_message_watch, pop_message_message };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PopMessageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PopMessageCase {
    const char* name{};
    PopMessageRef self{};
    PopMessageRef out{};
    int32_t watch_seen{};
    uint32_t result{};
    /// Index into pop_message_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pop_message_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PopMessageCase pop_message_cases[] = {
    {"null out", {pop_message_watch, 0}, {-1, 0}, 0, 2863267840u, 0, 0, 0, 0},
    {"mouse", {pop_message_watch, 0}, {pop_message_message, 0}, 0, 257u, 0, 20, 0, 2},
    {"key", {pop_message_watch, 0}, {pop_message_message, 0}, 0, 1u, 20, 20, 2, 3},
    {"wide taken", {pop_message_watch, 0}, {pop_message_message, 0}, 0, 257u, 40, 20, 5, 3},
    {"display", {pop_message_watch, 0}, {pop_message_message, 0}, 1, 257u, 60, 22, 8, 3},
    {"same generation", {pop_message_watch, 0}, {pop_message_message, 0}, 261, 256u, 82, 4, 11, 3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PopMessageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PopMessageChange pop_message_changes[] = {
    {pop_message_message, 0, 0x05},  {pop_message_message, 1, 0x00},
    {pop_message_message, 2, 0x00},  {pop_message_message, 3, 0x00},
    {pop_message_message, 4, 0x00},  {pop_message_message, 5, 0x00},
    {pop_message_message, 6, 0x00},  {pop_message_message, 7, 0x00},
    {pop_message_message, 8, 0x00},  {pop_message_message, 9, 0x01},
    {pop_message_message, 10, 0x00}, {pop_message_message, 11, 0x00},
    {pop_message_message, 12, 0x08}, {pop_message_message, 13, 0x00},
    {pop_message_message, 14, 0x00}, {pop_message_message, 15, 0x00},
    {pop_message_message, 16, 0x00}, {pop_message_message, 17, 0x00},
    {pop_message_message, 18, 0x00}, {pop_message_message, 19, 0x00},
    {pop_message_message, 0, 0x06},  {pop_message_message, 1, 0x00},
    {pop_message_message, 2, 0x00},  {pop_message_message, 3, 0x00},
    {pop_message_message, 4, 0x46},  {pop_message_message, 5, 0x00},
    {pop_message_message, 6, 0x00},  {pop_message_message, 7, 0x00},
    {pop_message_message, 8, 0x00},  {pop_message_message, 9, 0x00},
    {pop_message_message, 10, 0x00}, {pop_message_message, 11, 0x00},
    {pop_message_message, 12, 0x00}, {pop_message_message, 13, 0x00},
    {pop_message_message, 14, 0x00}, {pop_message_message, 15, 0x00},
    {pop_message_message, 16, 0x00}, {pop_message_message, 17, 0x00},
    {pop_message_message, 18, 0x00}, {pop_message_message, 19, 0x00},
    {pop_message_message, 0, 0x06},  {pop_message_message, 1, 0x00},
    {pop_message_message, 2, 0x00},  {pop_message_message, 3, 0x00},
    {pop_message_message, 4, 0x00},  {pop_message_message, 5, 0x01},
    {pop_message_message, 6, 0x00},  {pop_message_message, 7, 0x00},
    {pop_message_message, 8, 0x00},  {pop_message_message, 9, 0x00},
    {pop_message_message, 10, 0x00}, {pop_message_message, 11, 0x00},
    {pop_message_message, 12, 0x00}, {pop_message_message, 13, 0x00},
    {pop_message_message, 14, 0x00}, {pop_message_message, 15, 0x00},
    {pop_message_message, 16, 0x00}, {pop_message_message, 17, 0x00},
    {pop_message_message, 18, 0x00}, {pop_message_message, 19, 0x00},
    {pop_message_watch, 12, 0x05},   {pop_message_watch, 13, 0x01},
    {pop_message_message, 0, 0x03},  {pop_message_message, 1, 0x00},
    {pop_message_message, 2, 0x00},  {pop_message_message, 3, 0x00},
    {pop_message_message, 4, 0x00},  {pop_message_message, 5, 0x00},
    {pop_message_message, 6, 0x00},  {pop_message_message, 7, 0x00},
    {pop_message_message, 8, 0x09},  {pop_message_message, 9, 0x00},
    {pop_message_message, 10, 0x00}, {pop_message_message, 11, 0x00},
    {pop_message_message, 12, 0x08}, {pop_message_message, 13, 0x00},
    {pop_message_message, 14, 0x00}, {pop_message_message, 15, 0x00},
    {pop_message_message, 16, 0x07}, {pop_message_message, 17, 0x00},
    {pop_message_message, 18, 0x00}, {pop_message_message, 19, 0x00},
    {pop_message_message, 4, 0x00},  {pop_message_message, 5, 0x00},
    {pop_message_message, 6, 0x00},  {pop_message_message, 7, 0x00},
};

enum PopMessageCalled : uint8_t {
    pop_message_calls_mouse,
    pop_message_calls_take_mouse,
    pop_message_calls_key,
    pop_message_calls_take_key,
    pop_message_calls_display
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PopMessageCall {
    PopMessageCalled called{};
    uint8_t argument_count{};
    PopMessageRef arguments[1]{};
    PopMessageRef result{};
};

inline constexpr PopMessageCall pop_message_calls[] = {
    {pop_message_calls_mouse, 1, {{-2, 0}}, {-1, 1}},
    {pop_message_calls_take_mouse, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_key, 0, {}, {-1, 65}},
    {pop_message_calls_take_key, 0, {}, {-1, 70}},
    {pop_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_key, 0, {}, {-1, 9}},
    {pop_message_calls_take_key, 0, {}, {-1, 256}},
    {pop_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_key, 0, {}, {-1, 0}},
    {pop_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_mouse, 1, {{-2, 0}}, {-1, 0}},
    {pop_message_calls_key, 0, {}, {-1, 0}},
    {pop_message_calls_display, 1, {{-2, 0}}, {-1, 0}},
};
// End of reference cases kgyvvxhmpx.

// Reference cases, generated: set sssppjgphn, 1 case. Do not edit by hand.
enum BuildTableBuffer : int8_t { build_table_table, build_table_heap };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BuildTableRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BuildTableCase {
    const char* name{};
    BuildTableRef self{};
    BuildTableRef result{};
    /// Index into build_table_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BuildTableCase build_table_cases[] = {
    {"empty slots", {build_table_table, 0}, {build_table_table, 0}, 0, 3003, 0, 1500},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BuildTableChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BuildTableChange build_table_changes[] = {
    {build_table_table, 0, 0x10},     {build_table_table, 1, 0xd9},
    {build_table_table, 2, 0xba},     {build_table_table, 13, 0x57},
    {build_table_table, 15, 0x38},    {build_table_table, 25, 0x57},
    {build_table_table, 27, 0x38},    {build_table_table, 37, 0x57},
    {build_table_table, 39, 0x38},    {build_table_table, 49, 0x57},
    {build_table_table, 51, 0x38},    {build_table_table, 61, 0x57},
    {build_table_table, 63, 0x38},    {build_table_table, 73, 0x57},
    {build_table_table, 75, 0x38},    {build_table_table, 85, 0x57},
    {build_table_table, 87, 0x38},    {build_table_table, 97, 0x57},
    {build_table_table, 99, 0x38},    {build_table_table, 109, 0x57},
    {build_table_table, 111, 0x38},   {build_table_table, 121, 0x57},
    {build_table_table, 123, 0x38},   {build_table_table, 133, 0x57},
    {build_table_table, 135, 0x38},   {build_table_table, 145, 0x57},
    {build_table_table, 147, 0x38},   {build_table_table, 157, 0x57},
    {build_table_table, 159, 0x38},   {build_table_table, 169, 0x57},
    {build_table_table, 171, 0x38},   {build_table_table, 181, 0x57},
    {build_table_table, 183, 0x38},   {build_table_table, 193, 0x57},
    {build_table_table, 195, 0x38},   {build_table_table, 205, 0x57},
    {build_table_table, 207, 0x38},   {build_table_table, 217, 0x57},
    {build_table_table, 219, 0x38},   {build_table_table, 229, 0x57},
    {build_table_table, 231, 0x38},   {build_table_table, 241, 0x57},
    {build_table_table, 243, 0x38},   {build_table_table, 253, 0x57},
    {build_table_table, 255, 0x38},   {build_table_table, 265, 0x57},
    {build_table_table, 267, 0x38},   {build_table_table, 277, 0x57},
    {build_table_table, 279, 0x38},   {build_table_table, 289, 0x57},
    {build_table_table, 291, 0x38},   {build_table_table, 301, 0x57},
    {build_table_table, 303, 0x38},   {build_table_table, 313, 0x57},
    {build_table_table, 315, 0x38},   {build_table_table, 325, 0x57},
    {build_table_table, 327, 0x38},   {build_table_table, 337, 0x57},
    {build_table_table, 339, 0x38},   {build_table_table, 349, 0x57},
    {build_table_table, 351, 0x38},   {build_table_table, 361, 0x57},
    {build_table_table, 363, 0x38},   {build_table_table, 373, 0x57},
    {build_table_table, 375, 0x38},   {build_table_table, 385, 0x57},
    {build_table_table, 387, 0x38},   {build_table_table, 397, 0x57},
    {build_table_table, 399, 0x38},   {build_table_table, 409, 0x57},
    {build_table_table, 411, 0x38},   {build_table_table, 421, 0x57},
    {build_table_table, 423, 0x38},   {build_table_table, 433, 0x57},
    {build_table_table, 435, 0x38},   {build_table_table, 445, 0x57},
    {build_table_table, 447, 0x38},   {build_table_table, 457, 0x57},
    {build_table_table, 459, 0x38},   {build_table_table, 469, 0x57},
    {build_table_table, 471, 0x38},   {build_table_table, 481, 0x57},
    {build_table_table, 483, 0x38},   {build_table_table, 493, 0x57},
    {build_table_table, 495, 0x38},   {build_table_table, 505, 0x57},
    {build_table_table, 507, 0x38},   {build_table_table, 517, 0x57},
    {build_table_table, 519, 0x38},   {build_table_table, 529, 0x57},
    {build_table_table, 531, 0x38},   {build_table_table, 541, 0x57},
    {build_table_table, 543, 0x38},   {build_table_table, 553, 0x57},
    {build_table_table, 555, 0x38},   {build_table_table, 565, 0x57},
    {build_table_table, 567, 0x38},   {build_table_table, 577, 0x57},
    {build_table_table, 579, 0x38},   {build_table_table, 589, 0x57},
    {build_table_table, 591, 0x38},   {build_table_table, 601, 0x57},
    {build_table_table, 603, 0x38},   {build_table_table, 613, 0x57},
    {build_table_table, 615, 0x38},   {build_table_table, 625, 0x57},
    {build_table_table, 627, 0x38},   {build_table_table, 637, 0x57},
    {build_table_table, 639, 0x38},   {build_table_table, 649, 0x57},
    {build_table_table, 651, 0x38},   {build_table_table, 661, 0x57},
    {build_table_table, 663, 0x38},   {build_table_table, 673, 0x57},
    {build_table_table, 675, 0x38},   {build_table_table, 685, 0x57},
    {build_table_table, 687, 0x38},   {build_table_table, 697, 0x57},
    {build_table_table, 699, 0x38},   {build_table_table, 709, 0x57},
    {build_table_table, 711, 0x38},   {build_table_table, 721, 0x57},
    {build_table_table, 723, 0x38},   {build_table_table, 733, 0x57},
    {build_table_table, 735, 0x38},   {build_table_table, 745, 0x57},
    {build_table_table, 747, 0x38},   {build_table_table, 757, 0x57},
    {build_table_table, 759, 0x38},   {build_table_table, 769, 0x57},
    {build_table_table, 771, 0x38},   {build_table_table, 781, 0x57},
    {build_table_table, 783, 0x38},   {build_table_table, 793, 0x57},
    {build_table_table, 795, 0x38},   {build_table_table, 805, 0x57},
    {build_table_table, 807, 0x38},   {build_table_table, 817, 0x57},
    {build_table_table, 819, 0x38},   {build_table_table, 829, 0x57},
    {build_table_table, 831, 0x38},   {build_table_table, 841, 0x57},
    {build_table_table, 843, 0x38},   {build_table_table, 853, 0x57},
    {build_table_table, 855, 0x38},   {build_table_table, 865, 0x57},
    {build_table_table, 867, 0x38},   {build_table_table, 877, 0x57},
    {build_table_table, 879, 0x38},   {build_table_table, 889, 0x57},
    {build_table_table, 891, 0x38},   {build_table_table, 901, 0x57},
    {build_table_table, 903, 0x38},   {build_table_table, 913, 0x57},
    {build_table_table, 915, 0x38},   {build_table_table, 925, 0x57},
    {build_table_table, 927, 0x38},   {build_table_table, 937, 0x57},
    {build_table_table, 939, 0x38},   {build_table_table, 949, 0x57},
    {build_table_table, 951, 0x38},   {build_table_table, 961, 0x57},
    {build_table_table, 963, 0x38},   {build_table_table, 973, 0x57},
    {build_table_table, 975, 0x38},   {build_table_table, 985, 0x57},
    {build_table_table, 987, 0x38},   {build_table_table, 997, 0x57},
    {build_table_table, 999, 0x38},   {build_table_table, 1009, 0x57},
    {build_table_table, 1011, 0x38},  {build_table_table, 1021, 0x57},
    {build_table_table, 1023, 0x38},  {build_table_table, 1033, 0x57},
    {build_table_table, 1035, 0x38},  {build_table_table, 1045, 0x57},
    {build_table_table, 1047, 0x38},  {build_table_table, 1057, 0x57},
    {build_table_table, 1059, 0x38},  {build_table_table, 1069, 0x57},
    {build_table_table, 1071, 0x38},  {build_table_table, 1081, 0x57},
    {build_table_table, 1083, 0x38},  {build_table_table, 1093, 0x57},
    {build_table_table, 1095, 0x38},  {build_table_table, 1105, 0x57},
    {build_table_table, 1107, 0x38},  {build_table_table, 1117, 0x57},
    {build_table_table, 1119, 0x38},  {build_table_table, 1129, 0x57},
    {build_table_table, 1131, 0x38},  {build_table_table, 1141, 0x57},
    {build_table_table, 1143, 0x38},  {build_table_table, 1153, 0x57},
    {build_table_table, 1155, 0x38},  {build_table_table, 1165, 0x57},
    {build_table_table, 1167, 0x38},  {build_table_table, 1177, 0x57},
    {build_table_table, 1179, 0x38},  {build_table_table, 1189, 0x57},
    {build_table_table, 1191, 0x38},  {build_table_table, 1201, 0x57},
    {build_table_table, 1203, 0x38},  {build_table_table, 1213, 0x57},
    {build_table_table, 1215, 0x38},  {build_table_table, 1225, 0x57},
    {build_table_table, 1227, 0x38},  {build_table_table, 1237, 0x57},
    {build_table_table, 1239, 0x38},  {build_table_table, 1249, 0x57},
    {build_table_table, 1251, 0x38},  {build_table_table, 1261, 0x57},
    {build_table_table, 1263, 0x38},  {build_table_table, 1273, 0x57},
    {build_table_table, 1275, 0x38},  {build_table_table, 1285, 0x57},
    {build_table_table, 1287, 0x38},  {build_table_table, 1297, 0x57},
    {build_table_table, 1299, 0x38},  {build_table_table, 1309, 0x57},
    {build_table_table, 1311, 0x38},  {build_table_table, 1321, 0x57},
    {build_table_table, 1323, 0x38},  {build_table_table, 1333, 0x57},
    {build_table_table, 1335, 0x38},  {build_table_table, 1345, 0x57},
    {build_table_table, 1347, 0x38},  {build_table_table, 1357, 0x57},
    {build_table_table, 1359, 0x38},  {build_table_table, 1369, 0x57},
    {build_table_table, 1371, 0x38},  {build_table_table, 1381, 0x57},
    {build_table_table, 1383, 0x38},  {build_table_table, 1393, 0x57},
    {build_table_table, 1395, 0x38},  {build_table_table, 1405, 0x57},
    {build_table_table, 1407, 0x38},  {build_table_table, 1417, 0x57},
    {build_table_table, 1419, 0x38},  {build_table_table, 1429, 0x57},
    {build_table_table, 1431, 0x38},  {build_table_table, 1441, 0x57},
    {build_table_table, 1443, 0x38},  {build_table_table, 1453, 0x57},
    {build_table_table, 1455, 0x38},  {build_table_table, 1465, 0x57},
    {build_table_table, 1467, 0x38},  {build_table_table, 1477, 0x57},
    {build_table_table, 1479, 0x38},  {build_table_table, 1489, 0x57},
    {build_table_table, 1491, 0x38},  {build_table_table, 1501, 0x57},
    {build_table_table, 1503, 0x38},  {build_table_table, 1513, 0x57},
    {build_table_table, 1515, 0x38},  {build_table_table, 1525, 0x57},
    {build_table_table, 1527, 0x38},  {build_table_table, 1537, 0x57},
    {build_table_table, 1539, 0x38},  {build_table_table, 1549, 0x57},
    {build_table_table, 1551, 0x38},  {build_table_table, 1561, 0x57},
    {build_table_table, 1563, 0x38},  {build_table_table, 1573, 0x57},
    {build_table_table, 1575, 0x38},  {build_table_table, 1585, 0x57},
    {build_table_table, 1587, 0x38},  {build_table_table, 1597, 0x57},
    {build_table_table, 1599, 0x38},  {build_table_table, 1609, 0x57},
    {build_table_table, 1611, 0x38},  {build_table_table, 1621, 0x57},
    {build_table_table, 1623, 0x38},  {build_table_table, 1633, 0x57},
    {build_table_table, 1635, 0x38},  {build_table_table, 1645, 0x57},
    {build_table_table, 1647, 0x38},  {build_table_table, 1657, 0x57},
    {build_table_table, 1659, 0x38},  {build_table_table, 1669, 0x57},
    {build_table_table, 1671, 0x38},  {build_table_table, 1681, 0x57},
    {build_table_table, 1683, 0x38},  {build_table_table, 1693, 0x57},
    {build_table_table, 1695, 0x38},  {build_table_table, 1705, 0x57},
    {build_table_table, 1707, 0x38},  {build_table_table, 1717, 0x57},
    {build_table_table, 1719, 0x38},  {build_table_table, 1729, 0x57},
    {build_table_table, 1731, 0x38},  {build_table_table, 1741, 0x57},
    {build_table_table, 1743, 0x38},  {build_table_table, 1753, 0x57},
    {build_table_table, 1755, 0x38},  {build_table_table, 1765, 0x57},
    {build_table_table, 1767, 0x38},  {build_table_table, 1777, 0x57},
    {build_table_table, 1779, 0x38},  {build_table_table, 1789, 0x57},
    {build_table_table, 1791, 0x38},  {build_table_table, 1801, 0x57},
    {build_table_table, 1803, 0x38},  {build_table_table, 1813, 0x57},
    {build_table_table, 1815, 0x38},  {build_table_table, 1825, 0x57},
    {build_table_table, 1827, 0x38},  {build_table_table, 1837, 0x57},
    {build_table_table, 1839, 0x38},  {build_table_table, 1849, 0x57},
    {build_table_table, 1851, 0x38},  {build_table_table, 1861, 0x57},
    {build_table_table, 1863, 0x38},  {build_table_table, 1873, 0x57},
    {build_table_table, 1875, 0x38},  {build_table_table, 1885, 0x57},
    {build_table_table, 1887, 0x38},  {build_table_table, 1897, 0x57},
    {build_table_table, 1899, 0x38},  {build_table_table, 1909, 0x57},
    {build_table_table, 1911, 0x38},  {build_table_table, 1921, 0x57},
    {build_table_table, 1923, 0x38},  {build_table_table, 1933, 0x57},
    {build_table_table, 1935, 0x38},  {build_table_table, 1945, 0x57},
    {build_table_table, 1947, 0x38},  {build_table_table, 1957, 0x57},
    {build_table_table, 1959, 0x38},  {build_table_table, 1969, 0x57},
    {build_table_table, 1971, 0x38},  {build_table_table, 1981, 0x57},
    {build_table_table, 1983, 0x38},  {build_table_table, 1993, 0x57},
    {build_table_table, 1995, 0x38},  {build_table_table, 2005, 0x57},
    {build_table_table, 2007, 0x38},  {build_table_table, 2017, 0x57},
    {build_table_table, 2019, 0x38},  {build_table_table, 2029, 0x57},
    {build_table_table, 2031, 0x38},  {build_table_table, 2041, 0x57},
    {build_table_table, 2043, 0x38},  {build_table_table, 2053, 0x57},
    {build_table_table, 2055, 0x38},  {build_table_table, 2065, 0x57},
    {build_table_table, 2067, 0x38},  {build_table_table, 2077, 0x57},
    {build_table_table, 2079, 0x38},  {build_table_table, 2089, 0x57},
    {build_table_table, 2091, 0x38},  {build_table_table, 2101, 0x57},
    {build_table_table, 2103, 0x38},  {build_table_table, 2113, 0x57},
    {build_table_table, 2115, 0x38},  {build_table_table, 2125, 0x57},
    {build_table_table, 2127, 0x38},  {build_table_table, 2137, 0x57},
    {build_table_table, 2139, 0x38},  {build_table_table, 2149, 0x57},
    {build_table_table, 2151, 0x38},  {build_table_table, 2161, 0x57},
    {build_table_table, 2163, 0x38},  {build_table_table, 2173, 0x57},
    {build_table_table, 2175, 0x38},  {build_table_table, 2185, 0x57},
    {build_table_table, 2187, 0x38},  {build_table_table, 2197, 0x57},
    {build_table_table, 2199, 0x38},  {build_table_table, 2209, 0x57},
    {build_table_table, 2211, 0x38},  {build_table_table, 2221, 0x57},
    {build_table_table, 2223, 0x38},  {build_table_table, 2233, 0x57},
    {build_table_table, 2235, 0x38},  {build_table_table, 2245, 0x57},
    {build_table_table, 2247, 0x38},  {build_table_table, 2257, 0x57},
    {build_table_table, 2259, 0x38},  {build_table_table, 2269, 0x57},
    {build_table_table, 2271, 0x38},  {build_table_table, 2281, 0x57},
    {build_table_table, 2283, 0x38},  {build_table_table, 2293, 0x57},
    {build_table_table, 2295, 0x38},  {build_table_table, 2305, 0x57},
    {build_table_table, 2307, 0x38},  {build_table_table, 2317, 0x57},
    {build_table_table, 2319, 0x38},  {build_table_table, 2329, 0x57},
    {build_table_table, 2331, 0x38},  {build_table_table, 2341, 0x57},
    {build_table_table, 2343, 0x38},  {build_table_table, 2353, 0x57},
    {build_table_table, 2355, 0x38},  {build_table_table, 2365, 0x57},
    {build_table_table, 2367, 0x38},  {build_table_table, 2377, 0x57},
    {build_table_table, 2379, 0x38},  {build_table_table, 2389, 0x57},
    {build_table_table, 2391, 0x38},  {build_table_table, 2401, 0x57},
    {build_table_table, 2403, 0x38},  {build_table_table, 2413, 0x57},
    {build_table_table, 2415, 0x38},  {build_table_table, 2425, 0x57},
    {build_table_table, 2427, 0x38},  {build_table_table, 2437, 0x57},
    {build_table_table, 2439, 0x38},  {build_table_table, 2449, 0x57},
    {build_table_table, 2451, 0x38},  {build_table_table, 2461, 0x57},
    {build_table_table, 2463, 0x38},  {build_table_table, 2473, 0x57},
    {build_table_table, 2475, 0x38},  {build_table_table, 2485, 0x57},
    {build_table_table, 2487, 0x38},  {build_table_table, 2497, 0x57},
    {build_table_table, 2499, 0x38},  {build_table_table, 2509, 0x57},
    {build_table_table, 2511, 0x38},  {build_table_table, 2521, 0x57},
    {build_table_table, 2523, 0x38},  {build_table_table, 2533, 0x57},
    {build_table_table, 2535, 0x38},  {build_table_table, 2545, 0x57},
    {build_table_table, 2547, 0x38},  {build_table_table, 2557, 0x57},
    {build_table_table, 2559, 0x38},  {build_table_table, 2569, 0x57},
    {build_table_table, 2571, 0x38},  {build_table_table, 2581, 0x57},
    {build_table_table, 2583, 0x38},  {build_table_table, 2593, 0x57},
    {build_table_table, 2595, 0x38},  {build_table_table, 2605, 0x57},
    {build_table_table, 2607, 0x38},  {build_table_table, 2617, 0x57},
    {build_table_table, 2619, 0x38},  {build_table_table, 2629, 0x57},
    {build_table_table, 2631, 0x38},  {build_table_table, 2641, 0x57},
    {build_table_table, 2643, 0x38},  {build_table_table, 2653, 0x57},
    {build_table_table, 2655, 0x38},  {build_table_table, 2665, 0x57},
    {build_table_table, 2667, 0x38},  {build_table_table, 2677, 0x57},
    {build_table_table, 2679, 0x38},  {build_table_table, 2689, 0x57},
    {build_table_table, 2691, 0x38},  {build_table_table, 2701, 0x57},
    {build_table_table, 2703, 0x38},  {build_table_table, 2713, 0x57},
    {build_table_table, 2715, 0x38},  {build_table_table, 2725, 0x57},
    {build_table_table, 2727, 0x38},  {build_table_table, 2737, 0x57},
    {build_table_table, 2739, 0x38},  {build_table_table, 2749, 0x57},
    {build_table_table, 2751, 0x38},  {build_table_table, 2761, 0x57},
    {build_table_table, 2763, 0x38},  {build_table_table, 2773, 0x57},
    {build_table_table, 2775, 0x38},  {build_table_table, 2785, 0x57},
    {build_table_table, 2787, 0x38},  {build_table_table, 2797, 0x57},
    {build_table_table, 2799, 0x38},  {build_table_table, 2809, 0x57},
    {build_table_table, 2811, 0x38},  {build_table_table, 2821, 0x57},
    {build_table_table, 2823, 0x38},  {build_table_table, 2833, 0x57},
    {build_table_table, 2835, 0x38},  {build_table_table, 2845, 0x57},
    {build_table_table, 2847, 0x38},  {build_table_table, 2857, 0x57},
    {build_table_table, 2859, 0x38},  {build_table_table, 2869, 0x57},
    {build_table_table, 2871, 0x38},  {build_table_table, 2881, 0x57},
    {build_table_table, 2883, 0x38},  {build_table_table, 2893, 0x57},
    {build_table_table, 2895, 0x38},  {build_table_table, 2905, 0x57},
    {build_table_table, 2907, 0x38},  {build_table_table, 2917, 0x57},
    {build_table_table, 2919, 0x38},  {build_table_table, 2929, 0x57},
    {build_table_table, 2931, 0x38},  {build_table_table, 2941, 0x57},
    {build_table_table, 2943, 0x38},  {build_table_table, 2953, 0x57},
    {build_table_table, 2955, 0x38},  {build_table_table, 2965, 0x57},
    {build_table_table, 2967, 0x38},  {build_table_table, 2977, 0x57},
    {build_table_table, 2979, 0x38},  {build_table_table, 2989, 0x57},
    {build_table_table, 2991, 0x38},  {build_table_table, 3001, 0x57},
    {build_table_table, 3003, 0x38},  {build_table_table, 3013, 0x57},
    {build_table_table, 3015, 0x38},  {build_table_table, 3025, 0x57},
    {build_table_table, 3027, 0x38},  {build_table_table, 3037, 0x57},
    {build_table_table, 3039, 0x38},  {build_table_table, 3049, 0x57},
    {build_table_table, 3051, 0x38},  {build_table_table, 3061, 0x57},
    {build_table_table, 3063, 0x38},  {build_table_table, 3073, 0x57},
    {build_table_table, 3075, 0x38},  {build_table_table, 3085, 0x57},
    {build_table_table, 3087, 0x38},  {build_table_table, 3097, 0x57},
    {build_table_table, 3099, 0x38},  {build_table_table, 3109, 0x57},
    {build_table_table, 3111, 0x38},  {build_table_table, 3121, 0x57},
    {build_table_table, 3123, 0x38},  {build_table_table, 3133, 0x57},
    {build_table_table, 3135, 0x38},  {build_table_table, 3145, 0x57},
    {build_table_table, 3147, 0x38},  {build_table_table, 3157, 0x57},
    {build_table_table, 3159, 0x38},  {build_table_table, 3169, 0x57},
    {build_table_table, 3171, 0x38},  {build_table_table, 3181, 0x57},
    {build_table_table, 3183, 0x38},  {build_table_table, 3193, 0x57},
    {build_table_table, 3195, 0x38},  {build_table_table, 3205, 0x57},
    {build_table_table, 3207, 0x38},  {build_table_table, 3217, 0x57},
    {build_table_table, 3219, 0x38},  {build_table_table, 3229, 0x57},
    {build_table_table, 3231, 0x38},  {build_table_table, 3241, 0x57},
    {build_table_table, 3243, 0x38},  {build_table_table, 3253, 0x57},
    {build_table_table, 3255, 0x38},  {build_table_table, 3265, 0x57},
    {build_table_table, 3267, 0x38},  {build_table_table, 3277, 0x57},
    {build_table_table, 3279, 0x38},  {build_table_table, 3289, 0x57},
    {build_table_table, 3291, 0x38},  {build_table_table, 3301, 0x57},
    {build_table_table, 3303, 0x38},  {build_table_table, 3313, 0x57},
    {build_table_table, 3315, 0x38},  {build_table_table, 3325, 0x57},
    {build_table_table, 3327, 0x38},  {build_table_table, 3337, 0x57},
    {build_table_table, 3339, 0x38},  {build_table_table, 3349, 0x57},
    {build_table_table, 3351, 0x38},  {build_table_table, 3361, 0x57},
    {build_table_table, 3363, 0x38},  {build_table_table, 3373, 0x57},
    {build_table_table, 3375, 0x38},  {build_table_table, 3385, 0x57},
    {build_table_table, 3387, 0x38},  {build_table_table, 3397, 0x57},
    {build_table_table, 3399, 0x38},  {build_table_table, 3409, 0x57},
    {build_table_table, 3411, 0x38},  {build_table_table, 3421, 0x57},
    {build_table_table, 3423, 0x38},  {build_table_table, 3433, 0x57},
    {build_table_table, 3435, 0x38},  {build_table_table, 3445, 0x57},
    {build_table_table, 3447, 0x38},  {build_table_table, 3457, 0x57},
    {build_table_table, 3459, 0x38},  {build_table_table, 3469, 0x57},
    {build_table_table, 3471, 0x38},  {build_table_table, 3481, 0x57},
    {build_table_table, 3483, 0x38},  {build_table_table, 3493, 0x57},
    {build_table_table, 3495, 0x38},  {build_table_table, 3505, 0x57},
    {build_table_table, 3507, 0x38},  {build_table_table, 3517, 0x57},
    {build_table_table, 3519, 0x38},  {build_table_table, 3529, 0x57},
    {build_table_table, 3531, 0x38},  {build_table_table, 3541, 0x57},
    {build_table_table, 3543, 0x38},  {build_table_table, 3553, 0x57},
    {build_table_table, 3555, 0x38},  {build_table_table, 3565, 0x57},
    {build_table_table, 3567, 0x38},  {build_table_table, 3577, 0x57},
    {build_table_table, 3579, 0x38},  {build_table_table, 3589, 0x57},
    {build_table_table, 3591, 0x38},  {build_table_table, 3601, 0x57},
    {build_table_table, 3603, 0x38},  {build_table_table, 3613, 0x57},
    {build_table_table, 3615, 0x38},  {build_table_table, 3625, 0x57},
    {build_table_table, 3627, 0x38},  {build_table_table, 3637, 0x57},
    {build_table_table, 3639, 0x38},  {build_table_table, 3649, 0x57},
    {build_table_table, 3651, 0x38},  {build_table_table, 3661, 0x57},
    {build_table_table, 3663, 0x38},  {build_table_table, 3673, 0x57},
    {build_table_table, 3675, 0x38},  {build_table_table, 3685, 0x57},
    {build_table_table, 3687, 0x38},  {build_table_table, 3697, 0x57},
    {build_table_table, 3699, 0x38},  {build_table_table, 3709, 0x57},
    {build_table_table, 3711, 0x38},  {build_table_table, 3721, 0x57},
    {build_table_table, 3723, 0x38},  {build_table_table, 3733, 0x57},
    {build_table_table, 3735, 0x38},  {build_table_table, 3745, 0x57},
    {build_table_table, 3747, 0x38},  {build_table_table, 3757, 0x57},
    {build_table_table, 3759, 0x38},  {build_table_table, 3769, 0x57},
    {build_table_table, 3771, 0x38},  {build_table_table, 3781, 0x57},
    {build_table_table, 3783, 0x38},  {build_table_table, 3793, 0x57},
    {build_table_table, 3795, 0x38},  {build_table_table, 3805, 0x57},
    {build_table_table, 3807, 0x38},  {build_table_table, 3817, 0x57},
    {build_table_table, 3819, 0x38},  {build_table_table, 3829, 0x57},
    {build_table_table, 3831, 0x38},  {build_table_table, 3841, 0x57},
    {build_table_table, 3843, 0x38},  {build_table_table, 3853, 0x57},
    {build_table_table, 3855, 0x38},  {build_table_table, 3865, 0x57},
    {build_table_table, 3867, 0x38},  {build_table_table, 3877, 0x57},
    {build_table_table, 3879, 0x38},  {build_table_table, 3889, 0x57},
    {build_table_table, 3891, 0x38},  {build_table_table, 3901, 0x57},
    {build_table_table, 3903, 0x38},  {build_table_table, 3913, 0x57},
    {build_table_table, 3915, 0x38},  {build_table_table, 3925, 0x57},
    {build_table_table, 3927, 0x38},  {build_table_table, 3937, 0x57},
    {build_table_table, 3939, 0x38},  {build_table_table, 3949, 0x57},
    {build_table_table, 3951, 0x38},  {build_table_table, 3961, 0x57},
    {build_table_table, 3963, 0x38},  {build_table_table, 3973, 0x57},
    {build_table_table, 3975, 0x38},  {build_table_table, 3985, 0x57},
    {build_table_table, 3987, 0x38},  {build_table_table, 3997, 0x57},
    {build_table_table, 3999, 0x38},  {build_table_table, 4009, 0x57},
    {build_table_table, 4011, 0x38},  {build_table_table, 4021, 0x57},
    {build_table_table, 4023, 0x38},  {build_table_table, 4033, 0x57},
    {build_table_table, 4035, 0x38},  {build_table_table, 4045, 0x57},
    {build_table_table, 4047, 0x38},  {build_table_table, 4057, 0x57},
    {build_table_table, 4059, 0x38},  {build_table_table, 4069, 0x57},
    {build_table_table, 4071, 0x38},  {build_table_table, 4081, 0x57},
    {build_table_table, 4083, 0x38},  {build_table_table, 4093, 0x57},
    {build_table_table, 4095, 0x38},  {build_table_table, 4105, 0x57},
    {build_table_table, 4107, 0x38},  {build_table_table, 4117, 0x57},
    {build_table_table, 4119, 0x38},  {build_table_table, 4129, 0x57},
    {build_table_table, 4131, 0x38},  {build_table_table, 4141, 0x57},
    {build_table_table, 4143, 0x38},  {build_table_table, 4153, 0x57},
    {build_table_table, 4155, 0x38},  {build_table_table, 4165, 0x57},
    {build_table_table, 4167, 0x38},  {build_table_table, 4177, 0x57},
    {build_table_table, 4179, 0x38},  {build_table_table, 4189, 0x57},
    {build_table_table, 4191, 0x38},  {build_table_table, 4201, 0x57},
    {build_table_table, 4203, 0x38},  {build_table_table, 4213, 0x57},
    {build_table_table, 4215, 0x38},  {build_table_table, 4225, 0x57},
    {build_table_table, 4227, 0x38},  {build_table_table, 4237, 0x57},
    {build_table_table, 4239, 0x38},  {build_table_table, 4249, 0x57},
    {build_table_table, 4251, 0x38},  {build_table_table, 4261, 0x57},
    {build_table_table, 4263, 0x38},  {build_table_table, 4273, 0x57},
    {build_table_table, 4275, 0x38},  {build_table_table, 4285, 0x57},
    {build_table_table, 4287, 0x38},  {build_table_table, 4297, 0x57},
    {build_table_table, 4299, 0x38},  {build_table_table, 4309, 0x57},
    {build_table_table, 4311, 0x38},  {build_table_table, 4321, 0x57},
    {build_table_table, 4323, 0x38},  {build_table_table, 4333, 0x57},
    {build_table_table, 4335, 0x38},  {build_table_table, 4345, 0x57},
    {build_table_table, 4347, 0x38},  {build_table_table, 4357, 0x57},
    {build_table_table, 4359, 0x38},  {build_table_table, 4369, 0x57},
    {build_table_table, 4371, 0x38},  {build_table_table, 4381, 0x57},
    {build_table_table, 4383, 0x38},  {build_table_table, 4393, 0x57},
    {build_table_table, 4395, 0x38},  {build_table_table, 4405, 0x57},
    {build_table_table, 4407, 0x38},  {build_table_table, 4417, 0x57},
    {build_table_table, 4419, 0x38},  {build_table_table, 4429, 0x57},
    {build_table_table, 4431, 0x38},  {build_table_table, 4441, 0x57},
    {build_table_table, 4443, 0x38},  {build_table_table, 4453, 0x57},
    {build_table_table, 4455, 0x38},  {build_table_table, 4465, 0x57},
    {build_table_table, 4467, 0x38},  {build_table_table, 4477, 0x57},
    {build_table_table, 4479, 0x38},  {build_table_table, 4489, 0x57},
    {build_table_table, 4491, 0x38},  {build_table_table, 4501, 0x57},
    {build_table_table, 4503, 0x38},  {build_table_table, 4513, 0x57},
    {build_table_table, 4515, 0x38},  {build_table_table, 4525, 0x57},
    {build_table_table, 4527, 0x38},  {build_table_table, 4537, 0x57},
    {build_table_table, 4539, 0x38},  {build_table_table, 4549, 0x57},
    {build_table_table, 4551, 0x38},  {build_table_table, 4561, 0x57},
    {build_table_table, 4563, 0x38},  {build_table_table, 4573, 0x57},
    {build_table_table, 4575, 0x38},  {build_table_table, 4585, 0x57},
    {build_table_table, 4587, 0x38},  {build_table_table, 4597, 0x57},
    {build_table_table, 4599, 0x38},  {build_table_table, 4609, 0x57},
    {build_table_table, 4611, 0x38},  {build_table_table, 4621, 0x57},
    {build_table_table, 4623, 0x38},  {build_table_table, 4633, 0x57},
    {build_table_table, 4635, 0x38},  {build_table_table, 4645, 0x57},
    {build_table_table, 4647, 0x38},  {build_table_table, 4657, 0x57},
    {build_table_table, 4659, 0x38},  {build_table_table, 4669, 0x57},
    {build_table_table, 4671, 0x38},  {build_table_table, 4681, 0x57},
    {build_table_table, 4683, 0x38},  {build_table_table, 4693, 0x57},
    {build_table_table, 4695, 0x38},  {build_table_table, 4705, 0x57},
    {build_table_table, 4707, 0x38},  {build_table_table, 4717, 0x57},
    {build_table_table, 4719, 0x38},  {build_table_table, 4729, 0x57},
    {build_table_table, 4731, 0x38},  {build_table_table, 4741, 0x57},
    {build_table_table, 4743, 0x38},  {build_table_table, 4753, 0x57},
    {build_table_table, 4755, 0x38},  {build_table_table, 4765, 0x57},
    {build_table_table, 4767, 0x38},  {build_table_table, 4777, 0x57},
    {build_table_table, 4779, 0x38},  {build_table_table, 4789, 0x57},
    {build_table_table, 4791, 0x38},  {build_table_table, 4801, 0x57},
    {build_table_table, 4803, 0x38},  {build_table_table, 4813, 0x57},
    {build_table_table, 4815, 0x38},  {build_table_table, 4825, 0x57},
    {build_table_table, 4827, 0x38},  {build_table_table, 4837, 0x57},
    {build_table_table, 4839, 0x38},  {build_table_table, 4849, 0x57},
    {build_table_table, 4851, 0x38},  {build_table_table, 4861, 0x57},
    {build_table_table, 4863, 0x38},  {build_table_table, 4873, 0x57},
    {build_table_table, 4875, 0x38},  {build_table_table, 4885, 0x57},
    {build_table_table, 4887, 0x38},  {build_table_table, 4897, 0x57},
    {build_table_table, 4899, 0x38},  {build_table_table, 4909, 0x57},
    {build_table_table, 4911, 0x38},  {build_table_table, 4921, 0x57},
    {build_table_table, 4923, 0x38},  {build_table_table, 4933, 0x57},
    {build_table_table, 4935, 0x38},  {build_table_table, 4945, 0x57},
    {build_table_table, 4947, 0x38},  {build_table_table, 4957, 0x57},
    {build_table_table, 4959, 0x38},  {build_table_table, 4969, 0x57},
    {build_table_table, 4971, 0x38},  {build_table_table, 4981, 0x57},
    {build_table_table, 4983, 0x38},  {build_table_table, 4993, 0x57},
    {build_table_table, 4995, 0x38},  {build_table_table, 5005, 0x57},
    {build_table_table, 5007, 0x38},  {build_table_table, 5017, 0x57},
    {build_table_table, 5019, 0x38},  {build_table_table, 5029, 0x57},
    {build_table_table, 5031, 0x38},  {build_table_table, 5041, 0x57},
    {build_table_table, 5043, 0x38},  {build_table_table, 5053, 0x57},
    {build_table_table, 5055, 0x38},  {build_table_table, 5065, 0x57},
    {build_table_table, 5067, 0x38},  {build_table_table, 5077, 0x57},
    {build_table_table, 5079, 0x38},  {build_table_table, 5089, 0x57},
    {build_table_table, 5091, 0x38},  {build_table_table, 5101, 0x57},
    {build_table_table, 5103, 0x38},  {build_table_table, 5113, 0x57},
    {build_table_table, 5115, 0x38},  {build_table_table, 5125, 0x57},
    {build_table_table, 5127, 0x38},  {build_table_table, 5137, 0x57},
    {build_table_table, 5139, 0x38},  {build_table_table, 5149, 0x57},
    {build_table_table, 5151, 0x38},  {build_table_table, 5161, 0x57},
    {build_table_table, 5163, 0x38},  {build_table_table, 5173, 0x57},
    {build_table_table, 5175, 0x38},  {build_table_table, 5185, 0x57},
    {build_table_table, 5187, 0x38},  {build_table_table, 5197, 0x57},
    {build_table_table, 5199, 0x38},  {build_table_table, 5209, 0x57},
    {build_table_table, 5211, 0x38},  {build_table_table, 5221, 0x57},
    {build_table_table, 5223, 0x38},  {build_table_table, 5233, 0x57},
    {build_table_table, 5235, 0x38},  {build_table_table, 5245, 0x57},
    {build_table_table, 5247, 0x38},  {build_table_table, 5257, 0x57},
    {build_table_table, 5259, 0x38},  {build_table_table, 5269, 0x57},
    {build_table_table, 5271, 0x38},  {build_table_table, 5281, 0x57},
    {build_table_table, 5283, 0x38},  {build_table_table, 5293, 0x57},
    {build_table_table, 5295, 0x38},  {build_table_table, 5305, 0x57},
    {build_table_table, 5307, 0x38},  {build_table_table, 5317, 0x57},
    {build_table_table, 5319, 0x38},  {build_table_table, 5329, 0x57},
    {build_table_table, 5331, 0x38},  {build_table_table, 5341, 0x57},
    {build_table_table, 5343, 0x38},  {build_table_table, 5353, 0x57},
    {build_table_table, 5355, 0x38},  {build_table_table, 5365, 0x57},
    {build_table_table, 5367, 0x38},  {build_table_table, 5377, 0x57},
    {build_table_table, 5379, 0x38},  {build_table_table, 5389, 0x57},
    {build_table_table, 5391, 0x38},  {build_table_table, 5401, 0x57},
    {build_table_table, 5403, 0x38},  {build_table_table, 5413, 0x57},
    {build_table_table, 5415, 0x38},  {build_table_table, 5425, 0x57},
    {build_table_table, 5427, 0x38},  {build_table_table, 5437, 0x57},
    {build_table_table, 5439, 0x38},  {build_table_table, 5449, 0x57},
    {build_table_table, 5451, 0x38},  {build_table_table, 5461, 0x57},
    {build_table_table, 5463, 0x38},  {build_table_table, 5473, 0x57},
    {build_table_table, 5475, 0x38},  {build_table_table, 5485, 0x57},
    {build_table_table, 5487, 0x38},  {build_table_table, 5497, 0x57},
    {build_table_table, 5499, 0x38},  {build_table_table, 5509, 0x57},
    {build_table_table, 5511, 0x38},  {build_table_table, 5521, 0x57},
    {build_table_table, 5523, 0x38},  {build_table_table, 5533, 0x57},
    {build_table_table, 5535, 0x38},  {build_table_table, 5545, 0x57},
    {build_table_table, 5547, 0x38},  {build_table_table, 5557, 0x57},
    {build_table_table, 5559, 0x38},  {build_table_table, 5569, 0x57},
    {build_table_table, 5571, 0x38},  {build_table_table, 5581, 0x57},
    {build_table_table, 5583, 0x38},  {build_table_table, 5593, 0x57},
    {build_table_table, 5595, 0x38},  {build_table_table, 5605, 0x57},
    {build_table_table, 5607, 0x38},  {build_table_table, 5617, 0x57},
    {build_table_table, 5619, 0x38},  {build_table_table, 5629, 0x57},
    {build_table_table, 5631, 0x38},  {build_table_table, 5641, 0x57},
    {build_table_table, 5643, 0x38},  {build_table_table, 5653, 0x57},
    {build_table_table, 5655, 0x38},  {build_table_table, 5665, 0x57},
    {build_table_table, 5667, 0x38},  {build_table_table, 5677, 0x57},
    {build_table_table, 5679, 0x38},  {build_table_table, 5689, 0x57},
    {build_table_table, 5691, 0x38},  {build_table_table, 5701, 0x57},
    {build_table_table, 5703, 0x38},  {build_table_table, 5713, 0x57},
    {build_table_table, 5715, 0x38},  {build_table_table, 5725, 0x57},
    {build_table_table, 5727, 0x38},  {build_table_table, 5737, 0x57},
    {build_table_table, 5739, 0x38},  {build_table_table, 5749, 0x57},
    {build_table_table, 5751, 0x38},  {build_table_table, 5761, 0x57},
    {build_table_table, 5763, 0x38},  {build_table_table, 5773, 0x57},
    {build_table_table, 5775, 0x38},  {build_table_table, 5785, 0x57},
    {build_table_table, 5787, 0x38},  {build_table_table, 5797, 0x57},
    {build_table_table, 5799, 0x38},  {build_table_table, 5809, 0x57},
    {build_table_table, 5811, 0x38},  {build_table_table, 5821, 0x57},
    {build_table_table, 5823, 0x38},  {build_table_table, 5833, 0x57},
    {build_table_table, 5835, 0x38},  {build_table_table, 5845, 0x57},
    {build_table_table, 5847, 0x38},  {build_table_table, 5857, 0x57},
    {build_table_table, 5859, 0x38},  {build_table_table, 5869, 0x57},
    {build_table_table, 5871, 0x38},  {build_table_table, 5881, 0x57},
    {build_table_table, 5883, 0x38},  {build_table_table, 5893, 0x57},
    {build_table_table, 5895, 0x38},  {build_table_table, 5905, 0x57},
    {build_table_table, 5907, 0x38},  {build_table_table, 5917, 0x57},
    {build_table_table, 5919, 0x38},  {build_table_table, 5929, 0x57},
    {build_table_table, 5931, 0x38},  {build_table_table, 5941, 0x57},
    {build_table_table, 5943, 0x38},  {build_table_table, 5953, 0x57},
    {build_table_table, 5955, 0x38},  {build_table_table, 5965, 0x57},
    {build_table_table, 5967, 0x38},  {build_table_table, 5977, 0x57},
    {build_table_table, 5979, 0x38},  {build_table_table, 5989, 0x57},
    {build_table_table, 5991, 0x38},  {build_table_table, 6001, 0x57},
    {build_table_table, 6003, 0x38},  {build_table_table, 6013, 0x57},
    {build_table_table, 6015, 0x38},  {build_table_table, 6025, 0x57},
    {build_table_table, 6027, 0x38},  {build_table_table, 6037, 0x57},
    {build_table_table, 6039, 0x38},  {build_table_table, 6049, 0x57},
    {build_table_table, 6051, 0x38},  {build_table_table, 6061, 0x57},
    {build_table_table, 6063, 0x38},  {build_table_table, 6073, 0x57},
    {build_table_table, 6075, 0x38},  {build_table_table, 6085, 0x57},
    {build_table_table, 6087, 0x38},  {build_table_table, 6097, 0x57},
    {build_table_table, 6099, 0x38},  {build_table_table, 6109, 0x57},
    {build_table_table, 6111, 0x38},  {build_table_table, 6121, 0x57},
    {build_table_table, 6123, 0x38},  {build_table_table, 6133, 0x57},
    {build_table_table, 6135, 0x38},  {build_table_table, 6145, 0x57},
    {build_table_table, 6147, 0x38},  {build_table_table, 6157, 0x57},
    {build_table_table, 6159, 0x38},  {build_table_table, 6169, 0x57},
    {build_table_table, 6171, 0x38},  {build_table_table, 6181, 0x57},
    {build_table_table, 6183, 0x38},  {build_table_table, 6193, 0x57},
    {build_table_table, 6195, 0x38},  {build_table_table, 6205, 0x57},
    {build_table_table, 6207, 0x38},  {build_table_table, 6217, 0x57},
    {build_table_table, 6219, 0x38},  {build_table_table, 6229, 0x57},
    {build_table_table, 6231, 0x38},  {build_table_table, 6241, 0x57},
    {build_table_table, 6243, 0x38},  {build_table_table, 6253, 0x57},
    {build_table_table, 6255, 0x38},  {build_table_table, 6265, 0x57},
    {build_table_table, 6267, 0x38},  {build_table_table, 6277, 0x57},
    {build_table_table, 6279, 0x38},  {build_table_table, 6289, 0x57},
    {build_table_table, 6291, 0x38},  {build_table_table, 6301, 0x57},
    {build_table_table, 6303, 0x38},  {build_table_table, 6313, 0x57},
    {build_table_table, 6315, 0x38},  {build_table_table, 6325, 0x57},
    {build_table_table, 6327, 0x38},  {build_table_table, 6337, 0x57},
    {build_table_table, 6339, 0x38},  {build_table_table, 6349, 0x57},
    {build_table_table, 6351, 0x38},  {build_table_table, 6361, 0x57},
    {build_table_table, 6363, 0x38},  {build_table_table, 6373, 0x57},
    {build_table_table, 6375, 0x38},  {build_table_table, 6385, 0x57},
    {build_table_table, 6387, 0x38},  {build_table_table, 6397, 0x57},
    {build_table_table, 6399, 0x38},  {build_table_table, 6409, 0x57},
    {build_table_table, 6411, 0x38},  {build_table_table, 6421, 0x57},
    {build_table_table, 6423, 0x38},  {build_table_table, 6433, 0x57},
    {build_table_table, 6435, 0x38},  {build_table_table, 6445, 0x57},
    {build_table_table, 6447, 0x38},  {build_table_table, 6457, 0x57},
    {build_table_table, 6459, 0x38},  {build_table_table, 6469, 0x57},
    {build_table_table, 6471, 0x38},  {build_table_table, 6481, 0x57},
    {build_table_table, 6483, 0x38},  {build_table_table, 6493, 0x57},
    {build_table_table, 6495, 0x38},  {build_table_table, 6505, 0x57},
    {build_table_table, 6507, 0x38},  {build_table_table, 6517, 0x57},
    {build_table_table, 6519, 0x38},  {build_table_table, 6529, 0x57},
    {build_table_table, 6531, 0x38},  {build_table_table, 6541, 0x57},
    {build_table_table, 6543, 0x38},  {build_table_table, 6553, 0x57},
    {build_table_table, 6555, 0x38},  {build_table_table, 6565, 0x57},
    {build_table_table, 6567, 0x38},  {build_table_table, 6577, 0x57},
    {build_table_table, 6579, 0x38},  {build_table_table, 6589, 0x57},
    {build_table_table, 6591, 0x38},  {build_table_table, 6601, 0x57},
    {build_table_table, 6603, 0x38},  {build_table_table, 6613, 0x57},
    {build_table_table, 6615, 0x38},  {build_table_table, 6625, 0x57},
    {build_table_table, 6627, 0x38},  {build_table_table, 6637, 0x57},
    {build_table_table, 6639, 0x38},  {build_table_table, 6649, 0x57},
    {build_table_table, 6651, 0x38},  {build_table_table, 6661, 0x57},
    {build_table_table, 6663, 0x38},  {build_table_table, 6673, 0x57},
    {build_table_table, 6675, 0x38},  {build_table_table, 6685, 0x57},
    {build_table_table, 6687, 0x38},  {build_table_table, 6697, 0x57},
    {build_table_table, 6699, 0x38},  {build_table_table, 6709, 0x57},
    {build_table_table, 6711, 0x38},  {build_table_table, 6721, 0x57},
    {build_table_table, 6723, 0x38},  {build_table_table, 6733, 0x57},
    {build_table_table, 6735, 0x38},  {build_table_table, 6745, 0x57},
    {build_table_table, 6747, 0x38},  {build_table_table, 6757, 0x57},
    {build_table_table, 6759, 0x38},  {build_table_table, 6769, 0x57},
    {build_table_table, 6771, 0x38},  {build_table_table, 6781, 0x57},
    {build_table_table, 6783, 0x38},  {build_table_table, 6793, 0x57},
    {build_table_table, 6795, 0x38},  {build_table_table, 6805, 0x57},
    {build_table_table, 6807, 0x38},  {build_table_table, 6817, 0x57},
    {build_table_table, 6819, 0x38},  {build_table_table, 6829, 0x57},
    {build_table_table, 6831, 0x38},  {build_table_table, 6841, 0x57},
    {build_table_table, 6843, 0x38},  {build_table_table, 6853, 0x57},
    {build_table_table, 6855, 0x38},  {build_table_table, 6865, 0x57},
    {build_table_table, 6867, 0x38},  {build_table_table, 6877, 0x57},
    {build_table_table, 6879, 0x38},  {build_table_table, 6889, 0x57},
    {build_table_table, 6891, 0x38},  {build_table_table, 6901, 0x57},
    {build_table_table, 6903, 0x38},  {build_table_table, 6913, 0x57},
    {build_table_table, 6915, 0x38},  {build_table_table, 6925, 0x57},
    {build_table_table, 6927, 0x38},  {build_table_table, 6937, 0x57},
    {build_table_table, 6939, 0x38},  {build_table_table, 6949, 0x57},
    {build_table_table, 6951, 0x38},  {build_table_table, 6961, 0x57},
    {build_table_table, 6963, 0x38},  {build_table_table, 6973, 0x57},
    {build_table_table, 6975, 0x38},  {build_table_table, 6985, 0x57},
    {build_table_table, 6987, 0x38},  {build_table_table, 6997, 0x57},
    {build_table_table, 6999, 0x38},  {build_table_table, 7009, 0x57},
    {build_table_table, 7011, 0x38},  {build_table_table, 7021, 0x57},
    {build_table_table, 7023, 0x38},  {build_table_table, 7033, 0x57},
    {build_table_table, 7035, 0x38},  {build_table_table, 7045, 0x57},
    {build_table_table, 7047, 0x38},  {build_table_table, 7057, 0x57},
    {build_table_table, 7059, 0x38},  {build_table_table, 7069, 0x57},
    {build_table_table, 7071, 0x38},  {build_table_table, 7081, 0x57},
    {build_table_table, 7083, 0x38},  {build_table_table, 7093, 0x57},
    {build_table_table, 7095, 0x38},  {build_table_table, 7105, 0x57},
    {build_table_table, 7107, 0x38},  {build_table_table, 7117, 0x57},
    {build_table_table, 7119, 0x38},  {build_table_table, 7129, 0x57},
    {build_table_table, 7131, 0x38},  {build_table_table, 7141, 0x57},
    {build_table_table, 7143, 0x38},  {build_table_table, 7153, 0x57},
    {build_table_table, 7155, 0x38},  {build_table_table, 7165, 0x57},
    {build_table_table, 7167, 0x38},  {build_table_table, 7177, 0x57},
    {build_table_table, 7179, 0x38},  {build_table_table, 7189, 0x57},
    {build_table_table, 7191, 0x38},  {build_table_table, 7201, 0x57},
    {build_table_table, 7203, 0x38},  {build_table_table, 7213, 0x57},
    {build_table_table, 7215, 0x38},  {build_table_table, 7225, 0x57},
    {build_table_table, 7227, 0x38},  {build_table_table, 7237, 0x57},
    {build_table_table, 7239, 0x38},  {build_table_table, 7249, 0x57},
    {build_table_table, 7251, 0x38},  {build_table_table, 7261, 0x57},
    {build_table_table, 7263, 0x38},  {build_table_table, 7273, 0x57},
    {build_table_table, 7275, 0x38},  {build_table_table, 7285, 0x57},
    {build_table_table, 7287, 0x38},  {build_table_table, 7297, 0x57},
    {build_table_table, 7299, 0x38},  {build_table_table, 7309, 0x57},
    {build_table_table, 7311, 0x38},  {build_table_table, 7321, 0x57},
    {build_table_table, 7323, 0x38},  {build_table_table, 7333, 0x57},
    {build_table_table, 7335, 0x38},  {build_table_table, 7345, 0x57},
    {build_table_table, 7347, 0x38},  {build_table_table, 7357, 0x57},
    {build_table_table, 7359, 0x38},  {build_table_table, 7369, 0x57},
    {build_table_table, 7371, 0x38},  {build_table_table, 7381, 0x57},
    {build_table_table, 7383, 0x38},  {build_table_table, 7393, 0x57},
    {build_table_table, 7395, 0x38},  {build_table_table, 7405, 0x57},
    {build_table_table, 7407, 0x38},  {build_table_table, 7417, 0x57},
    {build_table_table, 7419, 0x38},  {build_table_table, 7429, 0x57},
    {build_table_table, 7431, 0x38},  {build_table_table, 7441, 0x57},
    {build_table_table, 7443, 0x38},  {build_table_table, 7453, 0x57},
    {build_table_table, 7455, 0x38},  {build_table_table, 7465, 0x57},
    {build_table_table, 7467, 0x38},  {build_table_table, 7477, 0x57},
    {build_table_table, 7479, 0x38},  {build_table_table, 7489, 0x57},
    {build_table_table, 7491, 0x38},  {build_table_table, 7501, 0x57},
    {build_table_table, 7503, 0x38},  {build_table_table, 7513, 0x57},
    {build_table_table, 7515, 0x38},  {build_table_table, 7525, 0x57},
    {build_table_table, 7527, 0x38},  {build_table_table, 7537, 0x57},
    {build_table_table, 7539, 0x38},  {build_table_table, 7549, 0x57},
    {build_table_table, 7551, 0x38},  {build_table_table, 7561, 0x57},
    {build_table_table, 7563, 0x38},  {build_table_table, 7573, 0x57},
    {build_table_table, 7575, 0x38},  {build_table_table, 7585, 0x57},
    {build_table_table, 7587, 0x38},  {build_table_table, 7597, 0x57},
    {build_table_table, 7599, 0x38},  {build_table_table, 7609, 0x57},
    {build_table_table, 7611, 0x38},  {build_table_table, 7621, 0x57},
    {build_table_table, 7623, 0x38},  {build_table_table, 7633, 0x57},
    {build_table_table, 7635, 0x38},  {build_table_table, 7645, 0x57},
    {build_table_table, 7647, 0x38},  {build_table_table, 7657, 0x57},
    {build_table_table, 7659, 0x38},  {build_table_table, 7669, 0x57},
    {build_table_table, 7671, 0x38},  {build_table_table, 7681, 0x57},
    {build_table_table, 7683, 0x38},  {build_table_table, 7693, 0x57},
    {build_table_table, 7695, 0x38},  {build_table_table, 7705, 0x57},
    {build_table_table, 7707, 0x38},  {build_table_table, 7717, 0x57},
    {build_table_table, 7719, 0x38},  {build_table_table, 7729, 0x57},
    {build_table_table, 7731, 0x38},  {build_table_table, 7741, 0x57},
    {build_table_table, 7743, 0x38},  {build_table_table, 7753, 0x57},
    {build_table_table, 7755, 0x38},  {build_table_table, 7765, 0x57},
    {build_table_table, 7767, 0x38},  {build_table_table, 7777, 0x57},
    {build_table_table, 7779, 0x38},  {build_table_table, 7789, 0x57},
    {build_table_table, 7791, 0x38},  {build_table_table, 7801, 0x57},
    {build_table_table, 7803, 0x38},  {build_table_table, 7813, 0x57},
    {build_table_table, 7815, 0x38},  {build_table_table, 7825, 0x57},
    {build_table_table, 7827, 0x38},  {build_table_table, 7837, 0x57},
    {build_table_table, 7839, 0x38},  {build_table_table, 7849, 0x57},
    {build_table_table, 7851, 0x38},  {build_table_table, 7861, 0x57},
    {build_table_table, 7863, 0x38},  {build_table_table, 7873, 0x57},
    {build_table_table, 7875, 0x38},  {build_table_table, 7885, 0x57},
    {build_table_table, 7887, 0x38},  {build_table_table, 7897, 0x57},
    {build_table_table, 7899, 0x38},  {build_table_table, 7909, 0x57},
    {build_table_table, 7911, 0x38},  {build_table_table, 7921, 0x57},
    {build_table_table, 7923, 0x38},  {build_table_table, 7933, 0x57},
    {build_table_table, 7935, 0x38},  {build_table_table, 7945, 0x57},
    {build_table_table, 7947, 0x38},  {build_table_table, 7957, 0x57},
    {build_table_table, 7959, 0x38},  {build_table_table, 7969, 0x57},
    {build_table_table, 7971, 0x38},  {build_table_table, 7981, 0x57},
    {build_table_table, 7983, 0x38},  {build_table_table, 7993, 0x57},
    {build_table_table, 7995, 0x38},  {build_table_table, 8005, 0x57},
    {build_table_table, 8007, 0x38},  {build_table_table, 8017, 0x57},
    {build_table_table, 8019, 0x38},  {build_table_table, 8029, 0x57},
    {build_table_table, 8031, 0x38},  {build_table_table, 8041, 0x57},
    {build_table_table, 8043, 0x38},  {build_table_table, 8053, 0x57},
    {build_table_table, 8055, 0x38},  {build_table_table, 8065, 0x57},
    {build_table_table, 8067, 0x38},  {build_table_table, 8077, 0x57},
    {build_table_table, 8079, 0x38},  {build_table_table, 8089, 0x57},
    {build_table_table, 8091, 0x38},  {build_table_table, 8101, 0x57},
    {build_table_table, 8103, 0x38},  {build_table_table, 8113, 0x57},
    {build_table_table, 8115, 0x38},  {build_table_table, 8125, 0x57},
    {build_table_table, 8127, 0x38},  {build_table_table, 8137, 0x57},
    {build_table_table, 8139, 0x38},  {build_table_table, 8149, 0x57},
    {build_table_table, 8151, 0x38},  {build_table_table, 8161, 0x57},
    {build_table_table, 8163, 0x38},  {build_table_table, 8173, 0x57},
    {build_table_table, 8175, 0x38},  {build_table_table, 8185, 0x57},
    {build_table_table, 8187, 0x38},  {build_table_table, 8197, 0x57},
    {build_table_table, 8199, 0x38},  {build_table_table, 8209, 0x57},
    {build_table_table, 8211, 0x38},  {build_table_table, 8221, 0x57},
    {build_table_table, 8223, 0x38},  {build_table_table, 8233, 0x57},
    {build_table_table, 8235, 0x38},  {build_table_table, 8245, 0x57},
    {build_table_table, 8247, 0x38},  {build_table_table, 8257, 0x57},
    {build_table_table, 8259, 0x38},  {build_table_table, 8269, 0x57},
    {build_table_table, 8271, 0x38},  {build_table_table, 8281, 0x57},
    {build_table_table, 8283, 0x38},  {build_table_table, 8293, 0x57},
    {build_table_table, 8295, 0x38},  {build_table_table, 8305, 0x57},
    {build_table_table, 8307, 0x38},  {build_table_table, 8317, 0x57},
    {build_table_table, 8319, 0x38},  {build_table_table, 8329, 0x57},
    {build_table_table, 8331, 0x38},  {build_table_table, 8341, 0x57},
    {build_table_table, 8343, 0x38},  {build_table_table, 8353, 0x57},
    {build_table_table, 8355, 0x38},  {build_table_table, 8365, 0x57},
    {build_table_table, 8367, 0x38},  {build_table_table, 8377, 0x57},
    {build_table_table, 8379, 0x38},  {build_table_table, 8389, 0x57},
    {build_table_table, 8391, 0x38},  {build_table_table, 8401, 0x57},
    {build_table_table, 8403, 0x38},  {build_table_table, 8413, 0x57},
    {build_table_table, 8415, 0x38},  {build_table_table, 8425, 0x57},
    {build_table_table, 8427, 0x38},  {build_table_table, 8437, 0x57},
    {build_table_table, 8439, 0x38},  {build_table_table, 8449, 0x57},
    {build_table_table, 8451, 0x38},  {build_table_table, 8461, 0x57},
    {build_table_table, 8463, 0x38},  {build_table_table, 8473, 0x57},
    {build_table_table, 8475, 0x38},  {build_table_table, 8485, 0x57},
    {build_table_table, 8487, 0x38},  {build_table_table, 8497, 0x57},
    {build_table_table, 8499, 0x38},  {build_table_table, 8509, 0x57},
    {build_table_table, 8511, 0x38},  {build_table_table, 8521, 0x57},
    {build_table_table, 8523, 0x38},  {build_table_table, 8533, 0x57},
    {build_table_table, 8535, 0x38},  {build_table_table, 8545, 0x57},
    {build_table_table, 8547, 0x38},  {build_table_table, 8557, 0x57},
    {build_table_table, 8559, 0x38},  {build_table_table, 8569, 0x57},
    {build_table_table, 8571, 0x38},  {build_table_table, 8581, 0x57},
    {build_table_table, 8583, 0x38},  {build_table_table, 8593, 0x57},
    {build_table_table, 8595, 0x38},  {build_table_table, 8605, 0x57},
    {build_table_table, 8607, 0x38},  {build_table_table, 8617, 0x57},
    {build_table_table, 8619, 0x38},  {build_table_table, 8629, 0x57},
    {build_table_table, 8631, 0x38},  {build_table_table, 8641, 0x57},
    {build_table_table, 8643, 0x38},  {build_table_table, 8653, 0x57},
    {build_table_table, 8655, 0x38},  {build_table_table, 8665, 0x57},
    {build_table_table, 8667, 0x38},  {build_table_table, 8677, 0x57},
    {build_table_table, 8679, 0x38},  {build_table_table, 8689, 0x57},
    {build_table_table, 8691, 0x38},  {build_table_table, 8701, 0x57},
    {build_table_table, 8703, 0x38},  {build_table_table, 8713, 0x57},
    {build_table_table, 8715, 0x38},  {build_table_table, 8725, 0x57},
    {build_table_table, 8727, 0x38},  {build_table_table, 8737, 0x57},
    {build_table_table, 8739, 0x38},  {build_table_table, 8749, 0x57},
    {build_table_table, 8751, 0x38},  {build_table_table, 8761, 0x57},
    {build_table_table, 8763, 0x38},  {build_table_table, 8773, 0x57},
    {build_table_table, 8775, 0x38},  {build_table_table, 8785, 0x57},
    {build_table_table, 8787, 0x38},  {build_table_table, 8797, 0x57},
    {build_table_table, 8799, 0x38},  {build_table_table, 8809, 0x57},
    {build_table_table, 8811, 0x38},  {build_table_table, 8821, 0x57},
    {build_table_table, 8823, 0x38},  {build_table_table, 8833, 0x57},
    {build_table_table, 8835, 0x38},  {build_table_table, 8845, 0x57},
    {build_table_table, 8847, 0x38},  {build_table_table, 8857, 0x57},
    {build_table_table, 8859, 0x38},  {build_table_table, 8869, 0x57},
    {build_table_table, 8871, 0x38},  {build_table_table, 8881, 0x57},
    {build_table_table, 8883, 0x38},  {build_table_table, 8893, 0x57},
    {build_table_table, 8895, 0x38},  {build_table_table, 8905, 0x57},
    {build_table_table, 8907, 0x38},  {build_table_table, 8917, 0x57},
    {build_table_table, 8919, 0x38},  {build_table_table, 8929, 0x57},
    {build_table_table, 8931, 0x38},  {build_table_table, 8941, 0x57},
    {build_table_table, 8943, 0x38},  {build_table_table, 8953, 0x57},
    {build_table_table, 8955, 0x38},  {build_table_table, 8965, 0x57},
    {build_table_table, 8967, 0x38},  {build_table_table, 8977, 0x57},
    {build_table_table, 8979, 0x38},  {build_table_table, 8989, 0x57},
    {build_table_table, 8991, 0x38},  {build_table_table, 9001, 0x57},
    {build_table_table, 9003, 0x38},  {build_table_table, 9013, 0x57},
    {build_table_table, 9015, 0x38},  {build_table_table, 9025, 0x57},
    {build_table_table, 9027, 0x38},  {build_table_table, 9037, 0x57},
    {build_table_table, 9039, 0x38},  {build_table_table, 9049, 0x57},
    {build_table_table, 9051, 0x38},  {build_table_table, 9061, 0x57},
    {build_table_table, 9063, 0x38},  {build_table_table, 9073, 0x57},
    {build_table_table, 9075, 0x38},  {build_table_table, 9085, 0x57},
    {build_table_table, 9087, 0x38},  {build_table_table, 9097, 0x57},
    {build_table_table, 9099, 0x38},  {build_table_table, 9109, 0x57},
    {build_table_table, 9111, 0x38},  {build_table_table, 9121, 0x57},
    {build_table_table, 9123, 0x38},  {build_table_table, 9133, 0x57},
    {build_table_table, 9135, 0x38},  {build_table_table, 9145, 0x57},
    {build_table_table, 9147, 0x38},  {build_table_table, 9157, 0x57},
    {build_table_table, 9159, 0x38},  {build_table_table, 9169, 0x57},
    {build_table_table, 9171, 0x38},  {build_table_table, 9181, 0x57},
    {build_table_table, 9183, 0x38},  {build_table_table, 9193, 0x57},
    {build_table_table, 9195, 0x38},  {build_table_table, 9205, 0x57},
    {build_table_table, 9207, 0x38},  {build_table_table, 9217, 0x57},
    {build_table_table, 9219, 0x38},  {build_table_table, 9229, 0x57},
    {build_table_table, 9231, 0x38},  {build_table_table, 9241, 0x57},
    {build_table_table, 9243, 0x38},  {build_table_table, 9253, 0x57},
    {build_table_table, 9255, 0x38},  {build_table_table, 9265, 0x57},
    {build_table_table, 9267, 0x38},  {build_table_table, 9277, 0x57},
    {build_table_table, 9279, 0x38},  {build_table_table, 9289, 0x57},
    {build_table_table, 9291, 0x38},  {build_table_table, 9301, 0x57},
    {build_table_table, 9303, 0x38},  {build_table_table, 9313, 0x57},
    {build_table_table, 9315, 0x38},  {build_table_table, 9325, 0x57},
    {build_table_table, 9327, 0x38},  {build_table_table, 9337, 0x57},
    {build_table_table, 9339, 0x38},  {build_table_table, 9349, 0x57},
    {build_table_table, 9351, 0x38},  {build_table_table, 9361, 0x57},
    {build_table_table, 9363, 0x38},  {build_table_table, 9373, 0x57},
    {build_table_table, 9375, 0x38},  {build_table_table, 9385, 0x57},
    {build_table_table, 9387, 0x38},  {build_table_table, 9397, 0x57},
    {build_table_table, 9399, 0x38},  {build_table_table, 9409, 0x57},
    {build_table_table, 9411, 0x38},  {build_table_table, 9421, 0x57},
    {build_table_table, 9423, 0x38},  {build_table_table, 9433, 0x57},
    {build_table_table, 9435, 0x38},  {build_table_table, 9445, 0x57},
    {build_table_table, 9447, 0x38},  {build_table_table, 9457, 0x57},
    {build_table_table, 9459, 0x38},  {build_table_table, 9469, 0x57},
    {build_table_table, 9471, 0x38},  {build_table_table, 9481, 0x57},
    {build_table_table, 9483, 0x38},  {build_table_table, 9493, 0x57},
    {build_table_table, 9495, 0x38},  {build_table_table, 9505, 0x57},
    {build_table_table, 9507, 0x38},  {build_table_table, 9517, 0x57},
    {build_table_table, 9519, 0x38},  {build_table_table, 9529, 0x57},
    {build_table_table, 9531, 0x38},  {build_table_table, 9541, 0x57},
    {build_table_table, 9543, 0x38},  {build_table_table, 9553, 0x57},
    {build_table_table, 9555, 0x38},  {build_table_table, 9565, 0x57},
    {build_table_table, 9567, 0x38},  {build_table_table, 9577, 0x57},
    {build_table_table, 9579, 0x38},  {build_table_table, 9589, 0x57},
    {build_table_table, 9591, 0x38},  {build_table_table, 9601, 0x57},
    {build_table_table, 9603, 0x38},  {build_table_table, 9613, 0x57},
    {build_table_table, 9615, 0x38},  {build_table_table, 9625, 0x57},
    {build_table_table, 9627, 0x38},  {build_table_table, 9637, 0x57},
    {build_table_table, 9639, 0x38},  {build_table_table, 9649, 0x57},
    {build_table_table, 9651, 0x38},  {build_table_table, 9661, 0x57},
    {build_table_table, 9663, 0x38},  {build_table_table, 9673, 0x57},
    {build_table_table, 9675, 0x38},  {build_table_table, 9685, 0x57},
    {build_table_table, 9687, 0x38},  {build_table_table, 9697, 0x57},
    {build_table_table, 9699, 0x38},  {build_table_table, 9709, 0x57},
    {build_table_table, 9711, 0x38},  {build_table_table, 9721, 0x57},
    {build_table_table, 9723, 0x38},  {build_table_table, 9733, 0x57},
    {build_table_table, 9735, 0x38},  {build_table_table, 9745, 0x57},
    {build_table_table, 9747, 0x38},  {build_table_table, 9757, 0x57},
    {build_table_table, 9759, 0x38},  {build_table_table, 9769, 0x57},
    {build_table_table, 9771, 0x38},  {build_table_table, 9781, 0x57},
    {build_table_table, 9783, 0x38},  {build_table_table, 9793, 0x57},
    {build_table_table, 9795, 0x38},  {build_table_table, 9805, 0x57},
    {build_table_table, 9807, 0x38},  {build_table_table, 9817, 0x57},
    {build_table_table, 9819, 0x38},  {build_table_table, 9829, 0x57},
    {build_table_table, 9831, 0x38},  {build_table_table, 9841, 0x57},
    {build_table_table, 9843, 0x38},  {build_table_table, 9853, 0x57},
    {build_table_table, 9855, 0x38},  {build_table_table, 9865, 0x57},
    {build_table_table, 9867, 0x38},  {build_table_table, 9877, 0x57},
    {build_table_table, 9879, 0x38},  {build_table_table, 9889, 0x57},
    {build_table_table, 9891, 0x38},  {build_table_table, 9901, 0x57},
    {build_table_table, 9903, 0x38},  {build_table_table, 9913, 0x57},
    {build_table_table, 9915, 0x38},  {build_table_table, 9925, 0x57},
    {build_table_table, 9927, 0x38},  {build_table_table, 9937, 0x57},
    {build_table_table, 9939, 0x38},  {build_table_table, 9949, 0x57},
    {build_table_table, 9951, 0x38},  {build_table_table, 9961, 0x57},
    {build_table_table, 9963, 0x38},  {build_table_table, 9973, 0x57},
    {build_table_table, 9975, 0x38},  {build_table_table, 9985, 0x57},
    {build_table_table, 9987, 0x38},  {build_table_table, 9997, 0x57},
    {build_table_table, 9999, 0x38},  {build_table_table, 10009, 0x57},
    {build_table_table, 10011, 0x38}, {build_table_table, 10021, 0x57},
    {build_table_table, 10023, 0x38}, {build_table_table, 10033, 0x57},
    {build_table_table, 10035, 0x38}, {build_table_table, 10045, 0x57},
    {build_table_table, 10047, 0x38}, {build_table_table, 10057, 0x57},
    {build_table_table, 10059, 0x38}, {build_table_table, 10069, 0x57},
    {build_table_table, 10071, 0x38}, {build_table_table, 10081, 0x57},
    {build_table_table, 10083, 0x38}, {build_table_table, 10093, 0x57},
    {build_table_table, 10095, 0x38}, {build_table_table, 10105, 0x57},
    {build_table_table, 10107, 0x38}, {build_table_table, 10117, 0x57},
    {build_table_table, 10119, 0x38}, {build_table_table, 10129, 0x57},
    {build_table_table, 10131, 0x38}, {build_table_table, 10141, 0x57},
    {build_table_table, 10143, 0x38}, {build_table_table, 10153, 0x57},
    {build_table_table, 10155, 0x38}, {build_table_table, 10165, 0x57},
    {build_table_table, 10167, 0x38}, {build_table_table, 10177, 0x57},
    {build_table_table, 10179, 0x38}, {build_table_table, 10189, 0x57},
    {build_table_table, 10191, 0x38}, {build_table_table, 10201, 0x57},
    {build_table_table, 10203, 0x38}, {build_table_table, 10213, 0x57},
    {build_table_table, 10215, 0x38}, {build_table_table, 10225, 0x57},
    {build_table_table, 10227, 0x38}, {build_table_table, 10237, 0x57},
    {build_table_table, 10239, 0x38}, {build_table_table, 10249, 0x57},
    {build_table_table, 10251, 0x38}, {build_table_table, 10261, 0x57},
    {build_table_table, 10263, 0x38}, {build_table_table, 10273, 0x57},
    {build_table_table, 10275, 0x38}, {build_table_table, 10285, 0x57},
    {build_table_table, 10287, 0x38}, {build_table_table, 10297, 0x57},
    {build_table_table, 10299, 0x38}, {build_table_table, 10309, 0x57},
    {build_table_table, 10311, 0x38}, {build_table_table, 10321, 0x57},
    {build_table_table, 10323, 0x38}, {build_table_table, 10333, 0x57},
    {build_table_table, 10335, 0x38}, {build_table_table, 10345, 0x57},
    {build_table_table, 10347, 0x38}, {build_table_table, 10357, 0x57},
    {build_table_table, 10359, 0x38}, {build_table_table, 10369, 0x57},
    {build_table_table, 10371, 0x38}, {build_table_table, 10381, 0x57},
    {build_table_table, 10383, 0x38}, {build_table_table, 10393, 0x57},
    {build_table_table, 10395, 0x38}, {build_table_table, 10405, 0x57},
    {build_table_table, 10407, 0x38}, {build_table_table, 10417, 0x57},
    {build_table_table, 10419, 0x38}, {build_table_table, 10429, 0x57},
    {build_table_table, 10431, 0x38}, {build_table_table, 10441, 0x57},
    {build_table_table, 10443, 0x38}, {build_table_table, 10453, 0x57},
    {build_table_table, 10455, 0x38}, {build_table_table, 10465, 0x57},
    {build_table_table, 10467, 0x38}, {build_table_table, 10477, 0x57},
    {build_table_table, 10479, 0x38}, {build_table_table, 10489, 0x57},
    {build_table_table, 10491, 0x38}, {build_table_table, 10501, 0x57},
    {build_table_table, 10503, 0x38}, {build_table_table, 10513, 0x57},
    {build_table_table, 10515, 0x38}, {build_table_table, 10525, 0x57},
    {build_table_table, 10527, 0x38}, {build_table_table, 10537, 0x57},
    {build_table_table, 10539, 0x38}, {build_table_table, 10549, 0x57},
    {build_table_table, 10551, 0x38}, {build_table_table, 10561, 0x57},
    {build_table_table, 10563, 0x38}, {build_table_table, 10573, 0x57},
    {build_table_table, 10575, 0x38}, {build_table_table, 10585, 0x57},
    {build_table_table, 10587, 0x38}, {build_table_table, 10597, 0x57},
    {build_table_table, 10599, 0x38}, {build_table_table, 10609, 0x57},
    {build_table_table, 10611, 0x38}, {build_table_table, 10621, 0x57},
    {build_table_table, 10623, 0x38}, {build_table_table, 10633, 0x57},
    {build_table_table, 10635, 0x38}, {build_table_table, 10645, 0x57},
    {build_table_table, 10647, 0x38}, {build_table_table, 10657, 0x57},
    {build_table_table, 10659, 0x38}, {build_table_table, 10669, 0x57},
    {build_table_table, 10671, 0x38}, {build_table_table, 10681, 0x57},
    {build_table_table, 10683, 0x38}, {build_table_table, 10693, 0x57},
    {build_table_table, 10695, 0x38}, {build_table_table, 10705, 0x57},
    {build_table_table, 10707, 0x38}, {build_table_table, 10717, 0x57},
    {build_table_table, 10719, 0x38}, {build_table_table, 10729, 0x57},
    {build_table_table, 10731, 0x38}, {build_table_table, 10741, 0x57},
    {build_table_table, 10743, 0x38}, {build_table_table, 10753, 0x57},
    {build_table_table, 10755, 0x38}, {build_table_table, 10765, 0x57},
    {build_table_table, 10767, 0x38}, {build_table_table, 10777, 0x57},
    {build_table_table, 10779, 0x38}, {build_table_table, 10789, 0x57},
    {build_table_table, 10791, 0x38}, {build_table_table, 10801, 0x57},
    {build_table_table, 10803, 0x38}, {build_table_table, 10813, 0x57},
    {build_table_table, 10815, 0x38}, {build_table_table, 10825, 0x57},
    {build_table_table, 10827, 0x38}, {build_table_table, 10837, 0x57},
    {build_table_table, 10839, 0x38}, {build_table_table, 10849, 0x57},
    {build_table_table, 10851, 0x38}, {build_table_table, 10861, 0x57},
    {build_table_table, 10863, 0x38}, {build_table_table, 10873, 0x57},
    {build_table_table, 10875, 0x38}, {build_table_table, 10885, 0x57},
    {build_table_table, 10887, 0x38}, {build_table_table, 10897, 0x57},
    {build_table_table, 10899, 0x38}, {build_table_table, 10909, 0x57},
    {build_table_table, 10911, 0x38}, {build_table_table, 10921, 0x57},
    {build_table_table, 10923, 0x38}, {build_table_table, 10933, 0x57},
    {build_table_table, 10935, 0x38}, {build_table_table, 10945, 0x57},
    {build_table_table, 10947, 0x38}, {build_table_table, 10957, 0x57},
    {build_table_table, 10959, 0x38}, {build_table_table, 10969, 0x57},
    {build_table_table, 10971, 0x38}, {build_table_table, 10981, 0x57},
    {build_table_table, 10983, 0x38}, {build_table_table, 10993, 0x57},
    {build_table_table, 10995, 0x38}, {build_table_table, 11005, 0x57},
    {build_table_table, 11007, 0x38}, {build_table_table, 11017, 0x57},
    {build_table_table, 11019, 0x38}, {build_table_table, 11029, 0x57},
    {build_table_table, 11031, 0x38}, {build_table_table, 11041, 0x57},
    {build_table_table, 11043, 0x38}, {build_table_table, 11053, 0x57},
    {build_table_table, 11055, 0x38}, {build_table_table, 11065, 0x57},
    {build_table_table, 11067, 0x38}, {build_table_table, 11077, 0x57},
    {build_table_table, 11079, 0x38}, {build_table_table, 11089, 0x57},
    {build_table_table, 11091, 0x38}, {build_table_table, 11101, 0x57},
    {build_table_table, 11103, 0x38}, {build_table_table, 11113, 0x57},
    {build_table_table, 11115, 0x38}, {build_table_table, 11125, 0x57},
    {build_table_table, 11127, 0x38}, {build_table_table, 11137, 0x57},
    {build_table_table, 11139, 0x38}, {build_table_table, 11149, 0x57},
    {build_table_table, 11151, 0x38}, {build_table_table, 11161, 0x57},
    {build_table_table, 11163, 0x38}, {build_table_table, 11173, 0x57},
    {build_table_table, 11175, 0x38}, {build_table_table, 11185, 0x57},
    {build_table_table, 11187, 0x38}, {build_table_table, 11197, 0x57},
    {build_table_table, 11199, 0x38}, {build_table_table, 11209, 0x57},
    {build_table_table, 11211, 0x38}, {build_table_table, 11221, 0x57},
    {build_table_table, 11223, 0x38}, {build_table_table, 11233, 0x57},
    {build_table_table, 11235, 0x38}, {build_table_table, 11245, 0x57},
    {build_table_table, 11247, 0x38}, {build_table_table, 11257, 0x57},
    {build_table_table, 11259, 0x38}, {build_table_table, 11269, 0x57},
    {build_table_table, 11271, 0x38}, {build_table_table, 11281, 0x57},
    {build_table_table, 11283, 0x38}, {build_table_table, 11293, 0x57},
    {build_table_table, 11295, 0x38}, {build_table_table, 11305, 0x57},
    {build_table_table, 11307, 0x38}, {build_table_table, 11317, 0x57},
    {build_table_table, 11319, 0x38}, {build_table_table, 11329, 0x57},
    {build_table_table, 11331, 0x38}, {build_table_table, 11341, 0x57},
    {build_table_table, 11343, 0x38}, {build_table_table, 11353, 0x57},
    {build_table_table, 11355, 0x38}, {build_table_table, 11365, 0x57},
    {build_table_table, 11367, 0x38}, {build_table_table, 11377, 0x57},
    {build_table_table, 11379, 0x38}, {build_table_table, 11389, 0x57},
    {build_table_table, 11391, 0x38}, {build_table_table, 11401, 0x57},
    {build_table_table, 11403, 0x38}, {build_table_table, 11413, 0x57},
    {build_table_table, 11415, 0x38}, {build_table_table, 11425, 0x57},
    {build_table_table, 11427, 0x38}, {build_table_table, 11437, 0x57},
    {build_table_table, 11439, 0x38}, {build_table_table, 11449, 0x57},
    {build_table_table, 11451, 0x38}, {build_table_table, 11461, 0x57},
    {build_table_table, 11463, 0x38}, {build_table_table, 11473, 0x57},
    {build_table_table, 11475, 0x38}, {build_table_table, 11485, 0x57},
    {build_table_table, 11487, 0x38}, {build_table_table, 11497, 0x57},
    {build_table_table, 11499, 0x38}, {build_table_table, 11509, 0x57},
    {build_table_table, 11511, 0x38}, {build_table_table, 11521, 0x57},
    {build_table_table, 11523, 0x38}, {build_table_table, 11533, 0x57},
    {build_table_table, 11535, 0x38}, {build_table_table, 11545, 0x57},
    {build_table_table, 11547, 0x38}, {build_table_table, 11557, 0x57},
    {build_table_table, 11559, 0x38}, {build_table_table, 11569, 0x57},
    {build_table_table, 11571, 0x38}, {build_table_table, 11581, 0x57},
    {build_table_table, 11583, 0x38}, {build_table_table, 11593, 0x57},
    {build_table_table, 11595, 0x38}, {build_table_table, 11605, 0x57},
    {build_table_table, 11607, 0x38}, {build_table_table, 11617, 0x57},
    {build_table_table, 11619, 0x38}, {build_table_table, 11629, 0x57},
    {build_table_table, 11631, 0x38}, {build_table_table, 11641, 0x57},
    {build_table_table, 11643, 0x38}, {build_table_table, 11653, 0x57},
    {build_table_table, 11655, 0x38}, {build_table_table, 11665, 0x57},
    {build_table_table, 11667, 0x38}, {build_table_table, 11677, 0x57},
    {build_table_table, 11679, 0x38}, {build_table_table, 11689, 0x57},
    {build_table_table, 11691, 0x38}, {build_table_table, 11701, 0x57},
    {build_table_table, 11703, 0x38}, {build_table_table, 11713, 0x57},
    {build_table_table, 11715, 0x38}, {build_table_table, 11725, 0x57},
    {build_table_table, 11727, 0x38}, {build_table_table, 11737, 0x57},
    {build_table_table, 11739, 0x38}, {build_table_table, 11749, 0x57},
    {build_table_table, 11751, 0x38}, {build_table_table, 11761, 0x57},
    {build_table_table, 11763, 0x38}, {build_table_table, 11773, 0x57},
    {build_table_table, 11775, 0x38}, {build_table_table, 11785, 0x57},
    {build_table_table, 11787, 0x38}, {build_table_table, 11797, 0x57},
    {build_table_table, 11799, 0x38}, {build_table_table, 11809, 0x57},
    {build_table_table, 11811, 0x38}, {build_table_table, 11821, 0x57},
    {build_table_table, 11823, 0x38}, {build_table_table, 11833, 0x57},
    {build_table_table, 11835, 0x38}, {build_table_table, 11845, 0x57},
    {build_table_table, 11847, 0x38}, {build_table_table, 11857, 0x57},
    {build_table_table, 11859, 0x38}, {build_table_table, 11869, 0x57},
    {build_table_table, 11871, 0x38}, {build_table_table, 11881, 0x57},
    {build_table_table, 11883, 0x38}, {build_table_table, 11893, 0x57},
    {build_table_table, 11895, 0x38}, {build_table_table, 11905, 0x57},
    {build_table_table, 11907, 0x38}, {build_table_table, 11917, 0x57},
    {build_table_table, 11919, 0x38}, {build_table_table, 11929, 0x57},
    {build_table_table, 11931, 0x38}, {build_table_table, 11941, 0x57},
    {build_table_table, 11943, 0x38}, {build_table_table, 11953, 0x57},
    {build_table_table, 11955, 0x38}, {build_table_table, 11965, 0x57},
    {build_table_table, 11967, 0x38}, {build_table_table, 11977, 0x57},
    {build_table_table, 11979, 0x38}, {build_table_table, 11989, 0x57},
    {build_table_table, 11991, 0x38}, {build_table_table, 12001, 0x57},
    {build_table_table, 12003, 0x38}, {build_table_table, 12013, 0x57},
    {build_table_table, 12015, 0x38}, {build_table_table, 12025, 0x57},
    {build_table_table, 12027, 0x38}, {build_table_table, 12037, 0x57},
    {build_table_table, 12039, 0x38}, {build_table_table, 12049, 0x57},
    {build_table_table, 12051, 0x38}, {build_table_table, 12061, 0x57},
    {build_table_table, 12063, 0x38}, {build_table_table, 12073, 0x57},
    {build_table_table, 12075, 0x38}, {build_table_table, 12085, 0x57},
    {build_table_table, 12087, 0x38}, {build_table_table, 12097, 0x57},
    {build_table_table, 12099, 0x38}, {build_table_table, 12109, 0x57},
    {build_table_table, 12111, 0x38}, {build_table_table, 12121, 0x57},
    {build_table_table, 12123, 0x38}, {build_table_table, 12133, 0x57},
    {build_table_table, 12135, 0x38}, {build_table_table, 12145, 0x57},
    {build_table_table, 12147, 0x38}, {build_table_table, 12157, 0x57},
    {build_table_table, 12159, 0x38}, {build_table_table, 12169, 0x57},
    {build_table_table, 12171, 0x38}, {build_table_table, 12181, 0x57},
    {build_table_table, 12183, 0x38}, {build_table_table, 12193, 0x57},
    {build_table_table, 12195, 0x38}, {build_table_table, 12205, 0x57},
    {build_table_table, 12207, 0x38}, {build_table_table, 12217, 0x57},
    {build_table_table, 12219, 0x38}, {build_table_table, 12229, 0x57},
    {build_table_table, 12231, 0x38}, {build_table_table, 12241, 0x57},
    {build_table_table, 12243, 0x38}, {build_table_table, 12253, 0x57},
    {build_table_table, 12255, 0x38}, {build_table_table, 12265, 0x57},
    {build_table_table, 12267, 0x38}, {build_table_table, 12277, 0x57},
    {build_table_table, 12279, 0x38}, {build_table_table, 12289, 0x57},
    {build_table_table, 12291, 0x38}, {build_table_table, 12301, 0x57},
    {build_table_table, 12303, 0x38}, {build_table_table, 12313, 0x57},
    {build_table_table, 12315, 0x38}, {build_table_table, 12325, 0x57},
    {build_table_table, 12327, 0x38}, {build_table_table, 12337, 0x57},
    {build_table_table, 12339, 0x38}, {build_table_table, 12349, 0x57},
    {build_table_table, 12351, 0x38}, {build_table_table, 12361, 0x57},
    {build_table_table, 12363, 0x38}, {build_table_table, 12373, 0x57},
    {build_table_table, 12375, 0x38}, {build_table_table, 12385, 0x57},
    {build_table_table, 12387, 0x38}, {build_table_table, 12397, 0x57},
    {build_table_table, 12399, 0x38}, {build_table_table, 12409, 0x57},
    {build_table_table, 12411, 0x38}, {build_table_table, 12421, 0x57},
    {build_table_table, 12423, 0x38}, {build_table_table, 12433, 0x57},
    {build_table_table, 12435, 0x38}, {build_table_table, 12445, 0x57},
    {build_table_table, 12447, 0x38}, {build_table_table, 12457, 0x57},
    {build_table_table, 12459, 0x38}, {build_table_table, 12469, 0x57},
    {build_table_table, 12471, 0x38}, {build_table_table, 12481, 0x57},
    {build_table_table, 12483, 0x38}, {build_table_table, 12493, 0x57},
    {build_table_table, 12495, 0x38}, {build_table_table, 12505, 0x57},
    {build_table_table, 12507, 0x38}, {build_table_table, 12517, 0x57},
    {build_table_table, 12519, 0x38}, {build_table_table, 12529, 0x57},
    {build_table_table, 12531, 0x38}, {build_table_table, 12541, 0x57},
    {build_table_table, 12543, 0x38}, {build_table_table, 12553, 0x57},
    {build_table_table, 12555, 0x38}, {build_table_table, 12565, 0x57},
    {build_table_table, 12567, 0x38}, {build_table_table, 12577, 0x57},
    {build_table_table, 12579, 0x38}, {build_table_table, 12589, 0x57},
    {build_table_table, 12591, 0x38}, {build_table_table, 12601, 0x57},
    {build_table_table, 12603, 0x38}, {build_table_table, 12613, 0x57},
    {build_table_table, 12615, 0x38}, {build_table_table, 12625, 0x57},
    {build_table_table, 12627, 0x38}, {build_table_table, 12637, 0x57},
    {build_table_table, 12639, 0x38}, {build_table_table, 12649, 0x57},
    {build_table_table, 12651, 0x38}, {build_table_table, 12661, 0x57},
    {build_table_table, 12663, 0x38}, {build_table_table, 12673, 0x57},
    {build_table_table, 12675, 0x38}, {build_table_table, 12685, 0x57},
    {build_table_table, 12687, 0x38}, {build_table_table, 12697, 0x57},
    {build_table_table, 12699, 0x38}, {build_table_table, 12709, 0x57},
    {build_table_table, 12711, 0x38}, {build_table_table, 12721, 0x57},
    {build_table_table, 12723, 0x38}, {build_table_table, 12733, 0x57},
    {build_table_table, 12735, 0x38}, {build_table_table, 12745, 0x57},
    {build_table_table, 12747, 0x38}, {build_table_table, 12757, 0x57},
    {build_table_table, 12759, 0x38}, {build_table_table, 12769, 0x57},
    {build_table_table, 12771, 0x38}, {build_table_table, 12781, 0x57},
    {build_table_table, 12783, 0x38}, {build_table_table, 12793, 0x57},
    {build_table_table, 12795, 0x38}, {build_table_table, 12805, 0x57},
    {build_table_table, 12807, 0x38}, {build_table_table, 12817, 0x57},
    {build_table_table, 12819, 0x38}, {build_table_table, 12829, 0x57},
    {build_table_table, 12831, 0x38}, {build_table_table, 12841, 0x57},
    {build_table_table, 12843, 0x38}, {build_table_table, 12853, 0x57},
    {build_table_table, 12855, 0x38}, {build_table_table, 12865, 0x57},
    {build_table_table, 12867, 0x38}, {build_table_table, 12877, 0x57},
    {build_table_table, 12879, 0x38}, {build_table_table, 12889, 0x57},
    {build_table_table, 12891, 0x38}, {build_table_table, 12901, 0x57},
    {build_table_table, 12903, 0x38}, {build_table_table, 12913, 0x57},
    {build_table_table, 12915, 0x38}, {build_table_table, 12925, 0x57},
    {build_table_table, 12927, 0x38}, {build_table_table, 12937, 0x57},
    {build_table_table, 12939, 0x38}, {build_table_table, 12949, 0x57},
    {build_table_table, 12951, 0x38}, {build_table_table, 12961, 0x57},
    {build_table_table, 12963, 0x38}, {build_table_table, 12973, 0x57},
    {build_table_table, 12975, 0x38}, {build_table_table, 12985, 0x57},
    {build_table_table, 12987, 0x38}, {build_table_table, 12997, 0x57},
    {build_table_table, 12999, 0x38}, {build_table_table, 13009, 0x57},
    {build_table_table, 13011, 0x38}, {build_table_table, 13021, 0x57},
    {build_table_table, 13023, 0x38}, {build_table_table, 13033, 0x57},
    {build_table_table, 13035, 0x38}, {build_table_table, 13045, 0x57},
    {build_table_table, 13047, 0x38}, {build_table_table, 13057, 0x57},
    {build_table_table, 13059, 0x38}, {build_table_table, 13069, 0x57},
    {build_table_table, 13071, 0x38}, {build_table_table, 13081, 0x57},
    {build_table_table, 13083, 0x38}, {build_table_table, 13093, 0x57},
    {build_table_table, 13095, 0x38}, {build_table_table, 13105, 0x57},
    {build_table_table, 13107, 0x38}, {build_table_table, 13117, 0x57},
    {build_table_table, 13119, 0x38}, {build_table_table, 13129, 0x57},
    {build_table_table, 13131, 0x38}, {build_table_table, 13141, 0x57},
    {build_table_table, 13143, 0x38}, {build_table_table, 13153, 0x57},
    {build_table_table, 13155, 0x38}, {build_table_table, 13165, 0x57},
    {build_table_table, 13167, 0x38}, {build_table_table, 13177, 0x57},
    {build_table_table, 13179, 0x38}, {build_table_table, 13189, 0x57},
    {build_table_table, 13191, 0x38}, {build_table_table, 13201, 0x57},
    {build_table_table, 13203, 0x38}, {build_table_table, 13213, 0x57},
    {build_table_table, 13215, 0x38}, {build_table_table, 13225, 0x57},
    {build_table_table, 13227, 0x38}, {build_table_table, 13237, 0x57},
    {build_table_table, 13239, 0x38}, {build_table_table, 13249, 0x57},
    {build_table_table, 13251, 0x38}, {build_table_table, 13261, 0x57},
    {build_table_table, 13263, 0x38}, {build_table_table, 13273, 0x57},
    {build_table_table, 13275, 0x38}, {build_table_table, 13285, 0x57},
    {build_table_table, 13287, 0x38}, {build_table_table, 13297, 0x57},
    {build_table_table, 13299, 0x38}, {build_table_table, 13309, 0x57},
    {build_table_table, 13311, 0x38}, {build_table_table, 13321, 0x57},
    {build_table_table, 13323, 0x38}, {build_table_table, 13333, 0x57},
    {build_table_table, 13335, 0x38}, {build_table_table, 13345, 0x57},
    {build_table_table, 13347, 0x38}, {build_table_table, 13357, 0x57},
    {build_table_table, 13359, 0x38}, {build_table_table, 13369, 0x57},
    {build_table_table, 13371, 0x38}, {build_table_table, 13381, 0x57},
    {build_table_table, 13383, 0x38}, {build_table_table, 13393, 0x57},
    {build_table_table, 13395, 0x38}, {build_table_table, 13405, 0x57},
    {build_table_table, 13407, 0x38}, {build_table_table, 13417, 0x57},
    {build_table_table, 13419, 0x38}, {build_table_table, 13429, 0x57},
    {build_table_table, 13431, 0x38}, {build_table_table, 13441, 0x57},
    {build_table_table, 13443, 0x38}, {build_table_table, 13453, 0x57},
    {build_table_table, 13455, 0x38}, {build_table_table, 13465, 0x57},
    {build_table_table, 13467, 0x38}, {build_table_table, 13477, 0x57},
    {build_table_table, 13479, 0x38}, {build_table_table, 13489, 0x57},
    {build_table_table, 13491, 0x38}, {build_table_table, 13501, 0x57},
    {build_table_table, 13503, 0x38}, {build_table_table, 13513, 0x57},
    {build_table_table, 13515, 0x38}, {build_table_table, 13525, 0x57},
    {build_table_table, 13527, 0x38}, {build_table_table, 13537, 0x57},
    {build_table_table, 13539, 0x38}, {build_table_table, 13549, 0x57},
    {build_table_table, 13551, 0x38}, {build_table_table, 13561, 0x57},
    {build_table_table, 13563, 0x38}, {build_table_table, 13573, 0x57},
    {build_table_table, 13575, 0x38}, {build_table_table, 13585, 0x57},
    {build_table_table, 13587, 0x38}, {build_table_table, 13597, 0x57},
    {build_table_table, 13599, 0x38}, {build_table_table, 13609, 0x57},
    {build_table_table, 13611, 0x38}, {build_table_table, 13621, 0x57},
    {build_table_table, 13623, 0x38}, {build_table_table, 13633, 0x57},
    {build_table_table, 13635, 0x38}, {build_table_table, 13645, 0x57},
    {build_table_table, 13647, 0x38}, {build_table_table, 13657, 0x57},
    {build_table_table, 13659, 0x38}, {build_table_table, 13669, 0x57},
    {build_table_table, 13671, 0x38}, {build_table_table, 13681, 0x57},
    {build_table_table, 13683, 0x38}, {build_table_table, 13693, 0x57},
    {build_table_table, 13695, 0x38}, {build_table_table, 13705, 0x57},
    {build_table_table, 13707, 0x38}, {build_table_table, 13717, 0x57},
    {build_table_table, 13719, 0x38}, {build_table_table, 13729, 0x57},
    {build_table_table, 13731, 0x38}, {build_table_table, 13741, 0x57},
    {build_table_table, 13743, 0x38}, {build_table_table, 13753, 0x57},
    {build_table_table, 13755, 0x38}, {build_table_table, 13765, 0x57},
    {build_table_table, 13767, 0x38}, {build_table_table, 13777, 0x57},
    {build_table_table, 13779, 0x38}, {build_table_table, 13789, 0x57},
    {build_table_table, 13791, 0x38}, {build_table_table, 13801, 0x57},
    {build_table_table, 13803, 0x38}, {build_table_table, 13813, 0x57},
    {build_table_table, 13815, 0x38}, {build_table_table, 13825, 0x57},
    {build_table_table, 13827, 0x38}, {build_table_table, 13837, 0x57},
    {build_table_table, 13839, 0x38}, {build_table_table, 13849, 0x57},
    {build_table_table, 13851, 0x38}, {build_table_table, 13861, 0x57},
    {build_table_table, 13863, 0x38}, {build_table_table, 13873, 0x57},
    {build_table_table, 13875, 0x38}, {build_table_table, 13885, 0x57},
    {build_table_table, 13887, 0x38}, {build_table_table, 13897, 0x57},
    {build_table_table, 13899, 0x38}, {build_table_table, 13909, 0x57},
    {build_table_table, 13911, 0x38}, {build_table_table, 13921, 0x57},
    {build_table_table, 13923, 0x38}, {build_table_table, 13933, 0x57},
    {build_table_table, 13935, 0x38}, {build_table_table, 13945, 0x57},
    {build_table_table, 13947, 0x38}, {build_table_table, 13957, 0x57},
    {build_table_table, 13959, 0x38}, {build_table_table, 13969, 0x57},
    {build_table_table, 13971, 0x38}, {build_table_table, 13981, 0x57},
    {build_table_table, 13983, 0x38}, {build_table_table, 13993, 0x57},
    {build_table_table, 13995, 0x38}, {build_table_table, 14005, 0x57},
    {build_table_table, 14007, 0x38}, {build_table_table, 14017, 0x57},
    {build_table_table, 14019, 0x38}, {build_table_table, 14029, 0x57},
    {build_table_table, 14031, 0x38}, {build_table_table, 14041, 0x57},
    {build_table_table, 14043, 0x38}, {build_table_table, 14053, 0x57},
    {build_table_table, 14055, 0x38}, {build_table_table, 14065, 0x57},
    {build_table_table, 14067, 0x38}, {build_table_table, 14077, 0x57},
    {build_table_table, 14079, 0x38}, {build_table_table, 14089, 0x57},
    {build_table_table, 14091, 0x38}, {build_table_table, 14101, 0x57},
    {build_table_table, 14103, 0x38}, {build_table_table, 14113, 0x57},
    {build_table_table, 14115, 0x38}, {build_table_table, 14125, 0x57},
    {build_table_table, 14127, 0x38}, {build_table_table, 14137, 0x57},
    {build_table_table, 14139, 0x38}, {build_table_table, 14149, 0x57},
    {build_table_table, 14151, 0x38}, {build_table_table, 14161, 0x57},
    {build_table_table, 14163, 0x38}, {build_table_table, 14173, 0x57},
    {build_table_table, 14175, 0x38}, {build_table_table, 14185, 0x57},
    {build_table_table, 14187, 0x38}, {build_table_table, 14197, 0x57},
    {build_table_table, 14199, 0x38}, {build_table_table, 14209, 0x57},
    {build_table_table, 14211, 0x38}, {build_table_table, 14221, 0x57},
    {build_table_table, 14223, 0x38}, {build_table_table, 14233, 0x57},
    {build_table_table, 14235, 0x38}, {build_table_table, 14245, 0x57},
    {build_table_table, 14247, 0x38}, {build_table_table, 14257, 0x57},
    {build_table_table, 14259, 0x38}, {build_table_table, 14269, 0x57},
    {build_table_table, 14271, 0x38}, {build_table_table, 14281, 0x57},
    {build_table_table, 14283, 0x38}, {build_table_table, 14293, 0x57},
    {build_table_table, 14295, 0x38}, {build_table_table, 14305, 0x57},
    {build_table_table, 14307, 0x38}, {build_table_table, 14317, 0x57},
    {build_table_table, 14319, 0x38}, {build_table_table, 14329, 0x57},
    {build_table_table, 14331, 0x38}, {build_table_table, 14341, 0x57},
    {build_table_table, 14343, 0x38}, {build_table_table, 14353, 0x57},
    {build_table_table, 14355, 0x38}, {build_table_table, 14365, 0x57},
    {build_table_table, 14367, 0x38}, {build_table_table, 14377, 0x57},
    {build_table_table, 14379, 0x38}, {build_table_table, 14389, 0x57},
    {build_table_table, 14391, 0x38}, {build_table_table, 14401, 0x57},
    {build_table_table, 14403, 0x38}, {build_table_table, 14413, 0x57},
    {build_table_table, 14415, 0x38}, {build_table_table, 14425, 0x57},
    {build_table_table, 14427, 0x38}, {build_table_table, 14437, 0x57},
    {build_table_table, 14439, 0x38}, {build_table_table, 14449, 0x57},
    {build_table_table, 14451, 0x38}, {build_table_table, 14461, 0x57},
    {build_table_table, 14463, 0x38}, {build_table_table, 14473, 0x57},
    {build_table_table, 14475, 0x38}, {build_table_table, 14485, 0x57},
    {build_table_table, 14487, 0x38}, {build_table_table, 14497, 0x57},
    {build_table_table, 14499, 0x38}, {build_table_table, 14509, 0x57},
    {build_table_table, 14511, 0x38}, {build_table_table, 14521, 0x57},
    {build_table_table, 14523, 0x38}, {build_table_table, 14533, 0x57},
    {build_table_table, 14535, 0x38}, {build_table_table, 14545, 0x57},
    {build_table_table, 14547, 0x38}, {build_table_table, 14557, 0x57},
    {build_table_table, 14559, 0x38}, {build_table_table, 14569, 0x57},
    {build_table_table, 14571, 0x38}, {build_table_table, 14581, 0x57},
    {build_table_table, 14583, 0x38}, {build_table_table, 14593, 0x57},
    {build_table_table, 14595, 0x38}, {build_table_table, 14605, 0x57},
    {build_table_table, 14607, 0x38}, {build_table_table, 14617, 0x57},
    {build_table_table, 14619, 0x38}, {build_table_table, 14629, 0x57},
    {build_table_table, 14631, 0x38}, {build_table_table, 14641, 0x57},
    {build_table_table, 14643, 0x38}, {build_table_table, 14653, 0x57},
    {build_table_table, 14655, 0x38}, {build_table_table, 14665, 0x57},
    {build_table_table, 14667, 0x38}, {build_table_table, 14677, 0x57},
    {build_table_table, 14679, 0x38}, {build_table_table, 14689, 0x57},
    {build_table_table, 14691, 0x38}, {build_table_table, 14701, 0x57},
    {build_table_table, 14703, 0x38}, {build_table_table, 14713, 0x57},
    {build_table_table, 14715, 0x38}, {build_table_table, 14725, 0x57},
    {build_table_table, 14727, 0x38}, {build_table_table, 14737, 0x57},
    {build_table_table, 14739, 0x38}, {build_table_table, 14749, 0x57},
    {build_table_table, 14751, 0x38}, {build_table_table, 14761, 0x57},
    {build_table_table, 14763, 0x38}, {build_table_table, 14773, 0x57},
    {build_table_table, 14775, 0x38}, {build_table_table, 14785, 0x57},
    {build_table_table, 14787, 0x38}, {build_table_table, 14797, 0x57},
    {build_table_table, 14799, 0x38}, {build_table_table, 14809, 0x57},
    {build_table_table, 14811, 0x38}, {build_table_table, 14821, 0x57},
    {build_table_table, 14823, 0x38}, {build_table_table, 14833, 0x57},
    {build_table_table, 14835, 0x38}, {build_table_table, 14845, 0x57},
    {build_table_table, 14847, 0x38}, {build_table_table, 14857, 0x57},
    {build_table_table, 14859, 0x38}, {build_table_table, 14869, 0x57},
    {build_table_table, 14871, 0x38}, {build_table_table, 14881, 0x57},
    {build_table_table, 14883, 0x38}, {build_table_table, 14893, 0x57},
    {build_table_table, 14895, 0x38}, {build_table_table, 14905, 0x57},
    {build_table_table, 14907, 0x38}, {build_table_table, 14917, 0x57},
    {build_table_table, 14919, 0x38}, {build_table_table, 14929, 0x57},
    {build_table_table, 14931, 0x38}, {build_table_table, 14941, 0x57},
    {build_table_table, 14943, 0x38}, {build_table_table, 14953, 0x57},
    {build_table_table, 14955, 0x38}, {build_table_table, 14965, 0x57},
    {build_table_table, 14967, 0x38}, {build_table_table, 14977, 0x57},
    {build_table_table, 14979, 0x38}, {build_table_table, 14989, 0x57},
    {build_table_table, 14991, 0x38}, {build_table_table, 15001, 0x57},
    {build_table_table, 15003, 0x38}, {build_table_table, 15013, 0x57},
    {build_table_table, 15015, 0x38}, {build_table_table, 15025, 0x57},
    {build_table_table, 15027, 0x38}, {build_table_table, 15037, 0x57},
    {build_table_table, 15039, 0x38}, {build_table_table, 15049, 0x57},
    {build_table_table, 15051, 0x38}, {build_table_table, 15061, 0x57},
    {build_table_table, 15063, 0x38}, {build_table_table, 15073, 0x57},
    {build_table_table, 15075, 0x38}, {build_table_table, 15085, 0x57},
    {build_table_table, 15087, 0x38}, {build_table_table, 15097, 0x57},
    {build_table_table, 15099, 0x38}, {build_table_table, 15109, 0x57},
    {build_table_table, 15111, 0x38}, {build_table_table, 15121, 0x57},
    {build_table_table, 15123, 0x38}, {build_table_table, 15133, 0x57},
    {build_table_table, 15135, 0x38}, {build_table_table, 15145, 0x57},
    {build_table_table, 15147, 0x38}, {build_table_table, 15157, 0x57},
    {build_table_table, 15159, 0x38}, {build_table_table, 15169, 0x57},
    {build_table_table, 15171, 0x38}, {build_table_table, 15181, 0x57},
    {build_table_table, 15183, 0x38}, {build_table_table, 15193, 0x57},
    {build_table_table, 15195, 0x38}, {build_table_table, 15205, 0x57},
    {build_table_table, 15207, 0x38}, {build_table_table, 15217, 0x57},
    {build_table_table, 15219, 0x38}, {build_table_table, 15229, 0x57},
    {build_table_table, 15231, 0x38}, {build_table_table, 15241, 0x57},
    {build_table_table, 15243, 0x38}, {build_table_table, 15253, 0x57},
    {build_table_table, 15255, 0x38}, {build_table_table, 15265, 0x57},
    {build_table_table, 15267, 0x38}, {build_table_table, 15277, 0x57},
    {build_table_table, 15279, 0x38}, {build_table_table, 15289, 0x57},
    {build_table_table, 15291, 0x38}, {build_table_table, 15301, 0x57},
    {build_table_table, 15303, 0x38}, {build_table_table, 15313, 0x57},
    {build_table_table, 15315, 0x38}, {build_table_table, 15325, 0x57},
    {build_table_table, 15327, 0x38}, {build_table_table, 15337, 0x57},
    {build_table_table, 15339, 0x38}, {build_table_table, 15349, 0x57},
    {build_table_table, 15351, 0x38}, {build_table_table, 15361, 0x57},
    {build_table_table, 15363, 0x38}, {build_table_table, 15373, 0x57},
    {build_table_table, 15375, 0x38}, {build_table_table, 15385, 0x57},
    {build_table_table, 15387, 0x38}, {build_table_table, 15397, 0x57},
    {build_table_table, 15399, 0x38}, {build_table_table, 15409, 0x57},
    {build_table_table, 15411, 0x38}, {build_table_table, 15421, 0x57},
    {build_table_table, 15423, 0x38}, {build_table_table, 15433, 0x57},
    {build_table_table, 15435, 0x38}, {build_table_table, 15445, 0x57},
    {build_table_table, 15447, 0x38}, {build_table_table, 15457, 0x57},
    {build_table_table, 15459, 0x38}, {build_table_table, 15469, 0x57},
    {build_table_table, 15471, 0x38}, {build_table_table, 15481, 0x57},
    {build_table_table, 15483, 0x38}, {build_table_table, 15493, 0x57},
    {build_table_table, 15495, 0x38}, {build_table_table, 15505, 0x57},
    {build_table_table, 15507, 0x38}, {build_table_table, 15517, 0x57},
    {build_table_table, 15519, 0x38}, {build_table_table, 15529, 0x57},
    {build_table_table, 15531, 0x38}, {build_table_table, 15541, 0x57},
    {build_table_table, 15543, 0x38}, {build_table_table, 15553, 0x57},
    {build_table_table, 15555, 0x38}, {build_table_table, 15565, 0x57},
    {build_table_table, 15567, 0x38}, {build_table_table, 15577, 0x57},
    {build_table_table, 15579, 0x38}, {build_table_table, 15589, 0x57},
    {build_table_table, 15591, 0x38}, {build_table_table, 15601, 0x57},
    {build_table_table, 15603, 0x38}, {build_table_table, 15613, 0x57},
    {build_table_table, 15615, 0x38}, {build_table_table, 15625, 0x57},
    {build_table_table, 15627, 0x38}, {build_table_table, 15637, 0x57},
    {build_table_table, 15639, 0x38}, {build_table_table, 15649, 0x57},
    {build_table_table, 15651, 0x38}, {build_table_table, 15661, 0x57},
    {build_table_table, 15663, 0x38}, {build_table_table, 15673, 0x57},
    {build_table_table, 15675, 0x38}, {build_table_table, 15685, 0x57},
    {build_table_table, 15687, 0x38}, {build_table_table, 15697, 0x57},
    {build_table_table, 15699, 0x38}, {build_table_table, 15709, 0x57},
    {build_table_table, 15711, 0x38}, {build_table_table, 15721, 0x57},
    {build_table_table, 15723, 0x38}, {build_table_table, 15733, 0x57},
    {build_table_table, 15735, 0x38}, {build_table_table, 15745, 0x57},
    {build_table_table, 15747, 0x38}, {build_table_table, 15757, 0x57},
    {build_table_table, 15759, 0x38}, {build_table_table, 15769, 0x57},
    {build_table_table, 15771, 0x38}, {build_table_table, 15781, 0x57},
    {build_table_table, 15783, 0x38}, {build_table_table, 15793, 0x57},
    {build_table_table, 15795, 0x38}, {build_table_table, 15805, 0x57},
    {build_table_table, 15807, 0x38}, {build_table_table, 15817, 0x57},
    {build_table_table, 15819, 0x38}, {build_table_table, 15829, 0x57},
    {build_table_table, 15831, 0x38}, {build_table_table, 15841, 0x57},
    {build_table_table, 15843, 0x38}, {build_table_table, 15853, 0x57},
    {build_table_table, 15855, 0x38}, {build_table_table, 15865, 0x57},
    {build_table_table, 15867, 0x38}, {build_table_table, 15877, 0x57},
    {build_table_table, 15879, 0x38}, {build_table_table, 15889, 0x57},
    {build_table_table, 15891, 0x38}, {build_table_table, 15901, 0x57},
    {build_table_table, 15903, 0x38}, {build_table_table, 15913, 0x57},
    {build_table_table, 15915, 0x38}, {build_table_table, 15925, 0x57},
    {build_table_table, 15927, 0x38}, {build_table_table, 15937, 0x57},
    {build_table_table, 15939, 0x38}, {build_table_table, 15949, 0x57},
    {build_table_table, 15951, 0x38}, {build_table_table, 15961, 0x57},
    {build_table_table, 15963, 0x38}, {build_table_table, 15973, 0x57},
    {build_table_table, 15975, 0x38}, {build_table_table, 15985, 0x57},
    {build_table_table, 15987, 0x38}, {build_table_table, 15997, 0x57},
    {build_table_table, 15999, 0x38}, {build_table_table, 16009, 0x57},
    {build_table_table, 16011, 0x38}, {build_table_table, 16021, 0x57},
    {build_table_table, 16023, 0x38}, {build_table_table, 16033, 0x57},
    {build_table_table, 16035, 0x38}, {build_table_table, 16045, 0x57},
    {build_table_table, 16047, 0x38}, {build_table_table, 16057, 0x57},
    {build_table_table, 16059, 0x38}, {build_table_table, 16069, 0x57},
    {build_table_table, 16071, 0x38}, {build_table_table, 16081, 0x57},
    {build_table_table, 16083, 0x38}, {build_table_table, 16093, 0x57},
    {build_table_table, 16095, 0x38}, {build_table_table, 16105, 0x57},
    {build_table_table, 16107, 0x38}, {build_table_table, 16117, 0x57},
    {build_table_table, 16119, 0x38}, {build_table_table, 16129, 0x57},
    {build_table_table, 16131, 0x38}, {build_table_table, 16141, 0x57},
    {build_table_table, 16143, 0x38}, {build_table_table, 16153, 0x57},
    {build_table_table, 16155, 0x38}, {build_table_table, 16165, 0x57},
    {build_table_table, 16167, 0x38}, {build_table_table, 16177, 0x57},
    {build_table_table, 16179, 0x38}, {build_table_table, 16189, 0x57},
    {build_table_table, 16191, 0x38}, {build_table_table, 16201, 0x57},
    {build_table_table, 16203, 0x38}, {build_table_table, 16213, 0x57},
    {build_table_table, 16215, 0x38}, {build_table_table, 16225, 0x57},
    {build_table_table, 16227, 0x38}, {build_table_table, 16237, 0x57},
    {build_table_table, 16239, 0x38}, {build_table_table, 16249, 0x57},
    {build_table_table, 16251, 0x38}, {build_table_table, 16261, 0x57},
    {build_table_table, 16263, 0x38}, {build_table_table, 16273, 0x57},
    {build_table_table, 16275, 0x38}, {build_table_table, 16285, 0x57},
    {build_table_table, 16287, 0x38}, {build_table_table, 16297, 0x57},
    {build_table_table, 16299, 0x38}, {build_table_table, 16309, 0x57},
    {build_table_table, 16311, 0x38}, {build_table_table, 16321, 0x57},
    {build_table_table, 16323, 0x38}, {build_table_table, 16333, 0x57},
    {build_table_table, 16335, 0x38}, {build_table_table, 16345, 0x57},
    {build_table_table, 16347, 0x38}, {build_table_table, 16357, 0x57},
    {build_table_table, 16359, 0x38}, {build_table_table, 16369, 0x57},
    {build_table_table, 16371, 0x38}, {build_table_table, 16381, 0x57},
    {build_table_table, 16383, 0x38}, {build_table_table, 16393, 0x57},
    {build_table_table, 16395, 0x38}, {build_table_table, 16405, 0x57},
    {build_table_table, 16407, 0x38}, {build_table_table, 16417, 0x57},
    {build_table_table, 16419, 0x38}, {build_table_table, 16429, 0x57},
    {build_table_table, 16431, 0x38}, {build_table_table, 16441, 0x57},
    {build_table_table, 16443, 0x38}, {build_table_table, 16453, 0x57},
    {build_table_table, 16455, 0x38}, {build_table_table, 16465, 0x57},
    {build_table_table, 16467, 0x38}, {build_table_table, 16477, 0x57},
    {build_table_table, 16479, 0x38}, {build_table_table, 16489, 0x57},
    {build_table_table, 16491, 0x38}, {build_table_table, 16501, 0x57},
    {build_table_table, 16503, 0x38}, {build_table_table, 16513, 0x57},
    {build_table_table, 16515, 0x38}, {build_table_table, 16525, 0x57},
    {build_table_table, 16527, 0x38}, {build_table_table, 16537, 0x57},
    {build_table_table, 16539, 0x38}, {build_table_table, 16549, 0x57},
    {build_table_table, 16551, 0x38}, {build_table_table, 16561, 0x57},
    {build_table_table, 16563, 0x38}, {build_table_table, 16573, 0x57},
    {build_table_table, 16575, 0x38}, {build_table_table, 16585, 0x57},
    {build_table_table, 16587, 0x38}, {build_table_table, 16597, 0x57},
    {build_table_table, 16599, 0x38}, {build_table_table, 16609, 0x57},
    {build_table_table, 16611, 0x38}, {build_table_table, 16621, 0x57},
    {build_table_table, 16623, 0x38}, {build_table_table, 16633, 0x57},
    {build_table_table, 16635, 0x38}, {build_table_table, 16645, 0x57},
    {build_table_table, 16647, 0x38}, {build_table_table, 16657, 0x57},
    {build_table_table, 16659, 0x38}, {build_table_table, 16669, 0x57},
    {build_table_table, 16671, 0x38}, {build_table_table, 16681, 0x57},
    {build_table_table, 16683, 0x38}, {build_table_table, 16693, 0x57},
    {build_table_table, 16695, 0x38}, {build_table_table, 16705, 0x57},
    {build_table_table, 16707, 0x38}, {build_table_table, 16717, 0x57},
    {build_table_table, 16719, 0x38}, {build_table_table, 16729, 0x57},
    {build_table_table, 16731, 0x38}, {build_table_table, 16741, 0x57},
    {build_table_table, 16743, 0x38}, {build_table_table, 16753, 0x57},
    {build_table_table, 16755, 0x38}, {build_table_table, 16765, 0x57},
    {build_table_table, 16767, 0x38}, {build_table_table, 16777, 0x57},
    {build_table_table, 16779, 0x38}, {build_table_table, 16789, 0x57},
    {build_table_table, 16791, 0x38}, {build_table_table, 16801, 0x57},
    {build_table_table, 16803, 0x38}, {build_table_table, 16813, 0x57},
    {build_table_table, 16815, 0x38}, {build_table_table, 16825, 0x57},
    {build_table_table, 16827, 0x38}, {build_table_table, 16837, 0x57},
    {build_table_table, 16839, 0x38}, {build_table_table, 16849, 0x57},
    {build_table_table, 16851, 0x38}, {build_table_table, 16861, 0x57},
    {build_table_table, 16863, 0x38}, {build_table_table, 16873, 0x57},
    {build_table_table, 16875, 0x38}, {build_table_table, 16885, 0x57},
    {build_table_table, 16887, 0x38}, {build_table_table, 16897, 0x57},
    {build_table_table, 16899, 0x38}, {build_table_table, 16909, 0x57},
    {build_table_table, 16911, 0x38}, {build_table_table, 16921, 0x57},
    {build_table_table, 16923, 0x38}, {build_table_table, 16933, 0x57},
    {build_table_table, 16935, 0x38}, {build_table_table, 16945, 0x57},
    {build_table_table, 16947, 0x38}, {build_table_table, 16957, 0x57},
    {build_table_table, 16959, 0x38}, {build_table_table, 16969, 0x57},
    {build_table_table, 16971, 0x38}, {build_table_table, 16981, 0x57},
    {build_table_table, 16983, 0x38}, {build_table_table, 16993, 0x57},
    {build_table_table, 16995, 0x38}, {build_table_table, 17005, 0x57},
    {build_table_table, 17007, 0x38}, {build_table_table, 17017, 0x57},
    {build_table_table, 17019, 0x38}, {build_table_table, 17029, 0x57},
    {build_table_table, 17031, 0x38}, {build_table_table, 17041, 0x57},
    {build_table_table, 17043, 0x38}, {build_table_table, 17053, 0x57},
    {build_table_table, 17055, 0x38}, {build_table_table, 17065, 0x57},
    {build_table_table, 17067, 0x38}, {build_table_table, 17077, 0x57},
    {build_table_table, 17079, 0x38}, {build_table_table, 17089, 0x57},
    {build_table_table, 17091, 0x38}, {build_table_table, 17101, 0x57},
    {build_table_table, 17103, 0x38}, {build_table_table, 17113, 0x57},
    {build_table_table, 17115, 0x38}, {build_table_table, 17125, 0x57},
    {build_table_table, 17127, 0x38}, {build_table_table, 17137, 0x57},
    {build_table_table, 17139, 0x38}, {build_table_table, 17149, 0x57},
    {build_table_table, 17151, 0x38}, {build_table_table, 17161, 0x57},
    {build_table_table, 17163, 0x38}, {build_table_table, 17173, 0x57},
    {build_table_table, 17175, 0x38}, {build_table_table, 17185, 0x57},
    {build_table_table, 17187, 0x38}, {build_table_table, 17197, 0x57},
    {build_table_table, 17199, 0x38}, {build_table_table, 17209, 0x57},
    {build_table_table, 17211, 0x38}, {build_table_table, 17221, 0x57},
    {build_table_table, 17223, 0x38}, {build_table_table, 17233, 0x57},
    {build_table_table, 17235, 0x38}, {build_table_table, 17245, 0x57},
    {build_table_table, 17247, 0x38}, {build_table_table, 17257, 0x57},
    {build_table_table, 17259, 0x38}, {build_table_table, 17269, 0x57},
    {build_table_table, 17271, 0x38}, {build_table_table, 17281, 0x57},
    {build_table_table, 17283, 0x38}, {build_table_table, 17293, 0x57},
    {build_table_table, 17295, 0x38}, {build_table_table, 17305, 0x57},
    {build_table_table, 17307, 0x38}, {build_table_table, 17317, 0x57},
    {build_table_table, 17319, 0x38}, {build_table_table, 17329, 0x57},
    {build_table_table, 17331, 0x38}, {build_table_table, 17341, 0x57},
    {build_table_table, 17343, 0x38}, {build_table_table, 17353, 0x57},
    {build_table_table, 17355, 0x38}, {build_table_table, 17365, 0x57},
    {build_table_table, 17367, 0x38}, {build_table_table, 17377, 0x57},
    {build_table_table, 17379, 0x38}, {build_table_table, 17389, 0x57},
    {build_table_table, 17391, 0x38}, {build_table_table, 17401, 0x57},
    {build_table_table, 17403, 0x38}, {build_table_table, 17413, 0x57},
    {build_table_table, 17415, 0x38}, {build_table_table, 17425, 0x57},
    {build_table_table, 17427, 0x38}, {build_table_table, 17437, 0x57},
    {build_table_table, 17439, 0x38}, {build_table_table, 17449, 0x57},
    {build_table_table, 17451, 0x38}, {build_table_table, 17461, 0x57},
    {build_table_table, 17463, 0x38}, {build_table_table, 17473, 0x57},
    {build_table_table, 17475, 0x38}, {build_table_table, 17485, 0x57},
    {build_table_table, 17487, 0x38}, {build_table_table, 17497, 0x57},
    {build_table_table, 17499, 0x38}, {build_table_table, 17509, 0x57},
    {build_table_table, 17511, 0x38}, {build_table_table, 17521, 0x57},
    {build_table_table, 17523, 0x38}, {build_table_table, 17533, 0x57},
    {build_table_table, 17535, 0x38}, {build_table_table, 17545, 0x57},
    {build_table_table, 17547, 0x38}, {build_table_table, 17557, 0x57},
    {build_table_table, 17559, 0x38}, {build_table_table, 17569, 0x57},
    {build_table_table, 17571, 0x38}, {build_table_table, 17581, 0x57},
    {build_table_table, 17583, 0x38}, {build_table_table, 17593, 0x57},
    {build_table_table, 17595, 0x38}, {build_table_table, 17605, 0x57},
    {build_table_table, 17607, 0x38}, {build_table_table, 17617, 0x57},
    {build_table_table, 17619, 0x38}, {build_table_table, 17629, 0x57},
    {build_table_table, 17631, 0x38}, {build_table_table, 17641, 0x57},
    {build_table_table, 17643, 0x38}, {build_table_table, 17653, 0x57},
    {build_table_table, 17655, 0x38}, {build_table_table, 17665, 0x57},
    {build_table_table, 17667, 0x38}, {build_table_table, 17677, 0x57},
    {build_table_table, 17679, 0x38}, {build_table_table, 17689, 0x57},
    {build_table_table, 17691, 0x38}, {build_table_table, 17701, 0x57},
    {build_table_table, 17703, 0x38}, {build_table_table, 17713, 0x57},
    {build_table_table, 17715, 0x38}, {build_table_table, 17725, 0x57},
    {build_table_table, 17727, 0x38}, {build_table_table, 17737, 0x57},
    {build_table_table, 17739, 0x38}, {build_table_table, 17749, 0x57},
    {build_table_table, 17751, 0x38}, {build_table_table, 17761, 0x57},
    {build_table_table, 17763, 0x38}, {build_table_table, 17773, 0x57},
    {build_table_table, 17775, 0x38}, {build_table_table, 17785, 0x57},
    {build_table_table, 17787, 0x38}, {build_table_table, 17797, 0x57},
    {build_table_table, 17799, 0x38}, {build_table_table, 17809, 0x57},
    {build_table_table, 17811, 0x38}, {build_table_table, 17821, 0x57},
    {build_table_table, 17823, 0x38}, {build_table_table, 17833, 0x57},
    {build_table_table, 17835, 0x38}, {build_table_table, 17845, 0x57},
    {build_table_table, 17847, 0x38}, {build_table_table, 17857, 0x57},
    {build_table_table, 17859, 0x38}, {build_table_table, 17869, 0x57},
    {build_table_table, 17871, 0x38}, {build_table_table, 17881, 0x57},
    {build_table_table, 17883, 0x38}, {build_table_table, 17893, 0x57},
    {build_table_table, 17895, 0x38}, {build_table_table, 17905, 0x57},
    {build_table_table, 17907, 0x38}, {build_table_table, 17917, 0x57},
    {build_table_table, 17919, 0x38}, {build_table_table, 17929, 0x57},
    {build_table_table, 17931, 0x38}, {build_table_table, 17941, 0x57},
    {build_table_table, 17943, 0x38}, {build_table_table, 17953, 0x57},
    {build_table_table, 17955, 0x38}, {build_table_table, 17965, 0x57},
    {build_table_table, 17967, 0x38}, {build_table_table, 17977, 0x57},
    {build_table_table, 17979, 0x38}, {build_table_table, 17989, 0x57},
    {build_table_table, 17991, 0x38}, {build_table_table, 18001, 0x57},
    {build_table_table, 18003, 0x38},
};

enum BuildTableCalled : uint8_t { build_table_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BuildTableCall {
    BuildTableCalled called{};
    uint8_t argument_count{};
    BuildTableRef arguments[1]{};
    BuildTableRef result{};
};

inline constexpr BuildTableCall build_table_calls[] = {
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
    {build_table_calls_allocate, 1, {{-1, 1}}, {build_table_heap, 0}},
};
// End of reference cases sssppjgphn.

// Reference cases, generated: set ssygjtprjx, 8 cases. Do not edit by hand.
enum InternTextBuffer : int8_t {
    intern_text_table,
    intern_text_text,
    intern_text_shown,
    intern_text_stored,
    intern_text_stored_b,
    intern_text_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct InternTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct InternTextCase {
    const char* name{};
    InternTextRef self{};
    InternTextRef words{};
    uint32_t style{};
    uint32_t table_methods{};
    InternTextRef table_fonts{};
    int32_t table_count0{};
    InternTextRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count1{};
    InternTextRef table_text1{};
    uint32_t table_style1{};
    int32_t table_count_last{};
    InternTextRef table_text_last{};
    uint32_t table_style_last{};
    int32_t result{};
    /// Index into intern_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into intern_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr InternTextCase intern_text_cases[] = {
    {"null text", {intern_text_table, 0},
     {-1, 0},     0u,
     0u,          {-1, 0},
     0,           {-1, 0},
     0u,          0,
     {-1, 0},     0u,
     0,           {-1, 0},
     0u,          -1,
     0,           0,
     0,           0},
    {"empty",
     {intern_text_table, 0},
     {intern_text_text, 0},
     0u,
     0u,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     -1,
     0,
     0,
     0,
     0},
    {"direct new",
     {intern_text_table, 0},
     {intern_text_text, 0},
     32768u,
     0u,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0,
     6,
     0,
     2},
    {"direct again",
     {intern_text_table, 0},
     {intern_text_text, 0},
     32768u,
     0u,
     {-1, 0},
     3,
     {intern_text_stored, 0},
     32768u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     6,
     1,
     2,
     0},
    {"style differs",
     {intern_text_table, 0},
     {intern_text_text, 0},
     1u,
     0u,
     {-1, 0},
     1,
     {intern_text_stored, 0},
     32768u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     1,
     7,
     4,
     2,
     3},
    {"resolved",
     {intern_text_table, 0},
     {intern_text_text, 0},
     0u,
     0u,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     11,
     8,
     5,
     3},
    {"resolved empty",
     {intern_text_table, 0},
     {intern_text_text, 0},
     0u,
     0u,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     19,
     3,
     8,
     3},
    {"last free",
     {intern_text_table, 0},
     {intern_text_text, 0},
     32768u,
     0u,
     {-1, 0},
     1,
     {-1, 0},
     0u,
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     1499,
     22,
     5,
     11,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct InternTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr InternTextChange intern_text_changes[] = {
    {intern_text_table, 8, 0x01},     {intern_text_table, 13, 0x5b},
    {intern_text_table, 15, 0x38},    {intern_text_table, 17, 0x80},
    {intern_text_heap, 0, 0x48},      {intern_text_heap, 1, 0x69},
    {intern_text_table, 8, 0x04},     {intern_text_table, 20, 0x01},
    {intern_text_table, 25, 0x5b},    {intern_text_table, 27, 0x38},
    {intern_text_table, 28, 0x01},    {intern_text_table, 8, 0x01},
    {intern_text_table, 13, 0x5b},    {intern_text_table, 15, 0x38},
    {intern_text_heap, 0, 0x53},      {intern_text_heap, 1, 0x68},
    {intern_text_heap, 2, 0x6f},      {intern_text_heap, 3, 0x77},
    {intern_text_heap, 4, 0x6e},      {intern_text_table, 8, 0x01},
    {intern_text_table, 13, 0x5b},    {intern_text_table, 15, 0x38},
    {intern_text_table, 17996, 0x01}, {intern_text_table, 18001, 0x5b},
    {intern_text_table, 18003, 0x38}, {intern_text_table, 18005, 0x80},
    {intern_text_heap, 0, 0x5a},
};

enum InternTextCalled : uint8_t {
    intern_text_calls_resolve,
    intern_text_calls_release,
    intern_text_calls_allocate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct InternTextCall {
    InternTextCalled called{};
    uint8_t argument_count{};
    InternTextRef arguments[1]{};
    InternTextRef result{};
};

inline constexpr InternTextCall intern_text_calls[] = {
    {intern_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {intern_text_calls_allocate, 1, {{-1, 3}}, {intern_text_heap, 0}},
    {intern_text_calls_resolve, 1, {{intern_text_text, 0}}, {intern_text_shown, 0}},
    {intern_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {intern_text_calls_allocate, 1, {{-1, 1}}, {intern_text_heap, 0}},
    {intern_text_calls_resolve, 1, {{intern_text_text, 0}}, {intern_text_shown, 0}},
    {intern_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {intern_text_calls_allocate, 1, {{-1, 6}}, {intern_text_heap, 0}},
    {intern_text_calls_resolve, 1, {{intern_text_text, 0}}, {intern_text_shown, 0}},
    {intern_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {intern_text_calls_allocate, 1, {{-1, 1}}, {intern_text_heap, 0}},
    {intern_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {intern_text_calls_allocate, 1, {{-1, 2}}, {intern_text_heap, 0}},
};
// End of reference cases ssygjtprjx.

// Reference cases, generated: set qyqptnwsqz, 7 cases. Do not edit by hand.
enum ReleaseTextBuffer : int8_t { release_text_table, release_text_stored, release_text_heap };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseTextCase {
    const char* name{};
    ReleaseTextRef self{};
    int32_t index{};
    int32_t table_count0{};
    ReleaseTextRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    ReleaseTextRef table_text_last{};
    uint32_t table_style_last{};
    /// Index into release_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseTextCase release_text_cases[] = {
    {"drop one",
     {release_text_table, 0},
     0,
     3,
     {release_text_stored, 0},
     33u,
     0,
     {-1, 0},
     0u,
     0,
     1,
     0,
     0},
    {"last reference",
     {release_text_table, 0},
     0,
     1,
     {release_text_stored, 0},
     33u,
     0,
     {-1, 0},
     0u,
     1,
     2,
     0,
     2},
    {"already zero", {release_text_table, 0}, 0, 0, {-1, 0}, 4u, 0, {-1, 0}, 0u, 3, 0, 2, 0},
    {"minus one", {release_text_table, 0}, -1, 2, {-1, 0}, 0u, 0, {-1, 0}, 0u, 3, 0, 2, 0},
    {"below", {release_text_table, 0}, -2, 2, {-1, 0}, 0u, 0, {-1, 0}, 0u, 3, 0, 2, 0},
    {"too big", {release_text_table, 0}, 1500, 2, {-1, 0}, 0u, 0, {-1, 0}, 0u, 3, 0, 2, 0},
    {"last slot",
     {release_text_table, 0},
     1499,
     0,
     {-1, 0},
     0u,
     1,
     {release_text_stored, 0},
     9u,
     3,
     2,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseTextChange release_text_changes[] = {
    {release_text_table, 8, 0x02},
    {release_text_table, 8, 0x00},
    {release_text_table, 13, 0x58},
    {release_text_table, 17996, 0x00},
    {release_text_table, 18001, 0x58},
};

enum ReleaseTextCalled : uint8_t { release_text_calls_release, release_text_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseTextCall {
    ReleaseTextCalled called{};
    uint8_t argument_count{};
    ReleaseTextRef arguments[1]{};
    ReleaseTextRef result{};
};

inline constexpr ReleaseTextCall release_text_calls[] = {
    {release_text_calls_release, 1, {{release_text_stored, 0}}, {-1, 0}},
    {release_text_calls_allocate, 1, {{-1, 1}}, {release_text_heap, 0}},
    {release_text_calls_release, 1, {{release_text_stored, 0}}, {-1, 0}},
    {release_text_calls_allocate, 1, {{-1, 1}}, {release_text_heap, 0}},
};
// End of reference cases qyqptnwsqz.

// Reference cases, generated: set wmzqyhmhxm, 2 cases. Do not edit by hand.
enum ApplyZeroBuffer : int8_t { apply_zero_table, apply_zero_text, apply_zero_heap };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ApplyZeroRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ApplyZeroCase {
    const char* name{};
    ApplyZeroRef self{};
    ApplyZeroRef words{};
    uint32_t table_methods{};
    int32_t result{};
    /// Index into apply_zero_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into apply_zero_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ApplyZeroCase apply_zero_cases[] = {
    {"stores with zero", {apply_zero_table, 0}, {apply_zero_text, 0}, 12245264u, 0, 0, 5, 0, 2},
    {"empty", {apply_zero_table, 0}, {apply_zero_text, 0}, 12245264u, -1, 5, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ApplyZeroChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ApplyZeroChange apply_zero_changes[] = {
    {apply_zero_table, 8, 0x01},
    {apply_zero_table, 13, 0x58},
    {apply_zero_table, 15, 0x38},
    {apply_zero_heap, 0, 0x48},
    {apply_zero_heap, 1, 0x69},
};

enum ApplyZeroCalled : uint8_t { apply_zero_calls_release, apply_zero_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ApplyZeroCall {
    ApplyZeroCalled called{};
    uint8_t argument_count{};
    ApplyZeroRef arguments[1]{};
    ApplyZeroRef result{};
};

inline constexpr ApplyZeroCall apply_zero_calls[] = {
    {apply_zero_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {apply_zero_calls_allocate, 1, {{-1, 3}}, {apply_zero_heap, 0}},
};
// End of reference cases wmzqyhmhxm.

// Reference cases, generated: set xvrqktzmty, 3 cases. Do not edit by hand.
enum ReadTextBuffer : int8_t { read_text_table, read_text_source, read_text_heap };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReadTextCase {
    const char* name{};
    ReadTextRef self{};
    ReadTextRef stream{};
    uint32_t table_methods{};
    int32_t result{};
    /// Index into read_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into read_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReadTextCase read_text_cases[] = {
    {"old version", {read_text_table, 0}, {read_text_source, 0}, 12245264u, 0, 0, 4, 0, 8},
    {"with style", {read_text_table, 0}, {read_text_source, 0}, 12245264u, 0, 4, 6, 8, 9},
    {"blank", {read_text_table, 0}, {read_text_source, 0}, 12245264u, -1, 10, 0, 17, 6},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReadTextChange read_text_changes[] = {
    {read_text_table, 8, 0x01},
    {read_text_table, 13, 0x58},
    {read_text_table, 15, 0x38},
    {read_text_heap, 0, 0x41},
    {read_text_table, 8, 0x01},
    {read_text_table, 13, 0x58},
    {read_text_table, 15, 0x38},
    {read_text_table, 16, 0x02},
    {read_text_heap, 0, 0x41},
    {read_text_heap, 1, 0x42},
};

enum ReadTextCalled : uint8_t {
    read_text_calls_read_number,
    read_text_calls_allocate,
    read_text_calls_skip,
    read_text_calls_read_characters,
    read_text_calls_release
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReadTextCall {
    ReadTextCalled called{};
    uint8_t argument_count{};
    ReadTextRef arguments[3]{};
    ReadTextRef result{};
};

inline constexpr ReadTextCall read_text_calls[] = {
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_allocate, 1, {{-1, 2}}, {read_text_heap, 0}},
    {read_text_calls_skip, 3, {{read_text_source, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {read_text_calls_read_characters,
     3,
     {{read_text_source, 0}, {read_text_heap, 0}, {-1, 1}},
     {-1, 0}},
    {read_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {read_text_calls_allocate, 1, {{-1, 2}}, {read_text_heap, 0}},
    {read_text_calls_release, 1, {{read_text_heap, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_allocate, 1, {{-1, 3}}, {read_text_heap, 0}},
    {read_text_calls_skip, 3, {{read_text_source, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {read_text_calls_read_characters,
     3,
     {{read_text_source, 0}, {read_text_heap, 0}, {-1, 2}},
     {-1, 0}},
    {read_text_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {read_text_calls_allocate, 1, {{-1, 3}}, {read_text_heap, 0}},
    {read_text_calls_release, 1, {{read_text_heap, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_read_number, 2, {{read_text_source, 0}, {-2, 0}}, {-1, 0}},
    {read_text_calls_allocate, 1, {{-1, 2}}, {read_text_heap, 0}},
    {read_text_calls_skip, 3, {{read_text_source, 0}, {-1, 2147483647}, {-1, 32}}, {-1, 0}},
    {read_text_calls_read_characters,
     3,
     {{read_text_source, 0}, {read_text_heap, 0}, {-1, 1}},
     {-1, 0}},
    {read_text_calls_release, 1, {{read_text_heap, 0}}, {-1, 0}},
};
// End of reference cases xvrqktzmty.

// Reference cases, generated: set hnytxjksgq, 7 cases. Do not edit by hand.
enum WriteTextBuffer : int8_t {
    write_text_table,
    write_text_source,
    write_text_stored,
    write_text_shown
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct WriteTextCase {
    const char* name{};
    WriteTextRef self{};
    WriteTextRef stream{};
    int32_t index{};
    int32_t table_count0{};
    WriteTextRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    WriteTextRef table_text_last{};
    uint32_t table_style_last{};
    /// Index into write_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr WriteTextCase write_text_cases[] = {
    {"dead",
     {write_text_table, 0},
     {write_text_source, 0},
     0,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     6},
    {"minus one",
     {write_text_table, 0},
     {write_text_source, 0},
     -1,
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     6,
     6},
    {"too big",
     {write_text_table, 0},
     {write_text_source, 0},
     1500,
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     12,
     6},
    {"direct",
     {write_text_table, 0},
     {write_text_source, 0},
     0,
     1,
     {write_text_stored, 0},
     32768u,
     0,
     {-1, 0},
     0u,
     18,
     8},
    {"lookup",
     {write_text_table, 0},
     {write_text_source, 0},
     0,
     1,
     {write_text_stored, 0},
     3u,
     0,
     {-1, 0},
     0u,
     26,
     9},
    {"lookup missing",
     {write_text_table, 0},
     {write_text_source, 0},
     0,
     1,
     {write_text_stored, 0},
     3u,
     0,
     {-1, 0},
     0u,
     35,
     9},
    {"last slot",
     {write_text_table, 0},
     {write_text_source, 0},
     1499,
     0,
     {-1, 0},
     0u,
     2,
     {write_text_stored, 0},
     32768u,
     44,
     8},
};

enum WriteTextCalled : uint8_t {
    write_text_calls_write_number,
    write_text_calls_write_length,
    write_text_calls_write_fill,
    write_text_calls_write_characters,
    write_text_calls_find
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct WriteTextCall {
    WriteTextCalled called{};
    uint8_t argument_count{};
    WriteTextRef arguments[3]{};
    WriteTextRef result{};
};

inline constexpr WriteTextCall write_text_calls[] = {
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 0}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 32768}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_length, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 22}},
    {write_text_calls_write_fill, 2, {{-1, 22}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_characters,
     3,
     {{write_text_source, 0}, {write_text_stored, 0}, {-1, 32}},
     {-1, 33}},
    {write_text_calls_write_fill, 2, {{-1, 33}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 3}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_find, 1, {{write_text_stored, 0}}, {write_text_shown, 0}},
    {write_text_calls_write_length, 2, {{write_text_source, 0}, {-1, 5}}, {-1, 22}},
    {write_text_calls_write_fill, 2, {{-1, 22}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_characters,
     3,
     {{write_text_source, 0}, {write_text_shown, 0}, {-1, 32}},
     {-1, 33}},
    {write_text_calls_write_fill, 2, {{-1, 33}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 3}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_find, 1, {{write_text_stored, 0}}, {-1, 0}},
    {write_text_calls_write_length, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 22}},
    {write_text_calls_write_fill, 2, {{-1, 22}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_characters,
     3,
     {{write_text_source, 0}, {write_text_stored, 0}, {-1, 32}},
     {-1, 33}},
    {write_text_calls_write_fill, 2, {{-1, 33}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 2}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_number, 2, {{write_text_source, 0}, {-1, 32768}}, {-1, 11}},
    {write_text_calls_write_fill, 2, {{-1, 11}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_length, 2, {{write_text_source, 0}, {-1, 1}}, {-1, 22}},
    {write_text_calls_write_fill, 2, {{-1, 22}, {-1, 32}}, {-1, 0}},
    {write_text_calls_write_characters,
     3,
     {{write_text_source, 0}, {write_text_stored, 0}, {-1, 32}},
     {-1, 33}},
    {write_text_calls_write_fill, 2, {{-1, 33}, {-1, 32}}, {-1, 0}},
};
// End of reference cases hnytxjksgq.

// Reference cases, generated: set ggvhrvjrtv, 1 case. Do not edit by hand.
enum ReleaseTableBuffer : int8_t {
    release_table_table,
    release_table_stored,
    release_table_stored_b,
    release_table_shown,
    release_table_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseTableRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReleaseTableCase {
    const char* name{};
    ReleaseTableRef self{};
    uint32_t table_methods{};
    ReleaseTableRef table_fonts{};
    int32_t table_count0{};
    ReleaseTableRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count1{};
    ReleaseTableRef table_text1{};
    uint32_t table_style1{};
    int32_t table_count_last{};
    ReleaseTableRef table_text_last{};
    uint32_t table_style_last{};
    /// Index into release_table_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into release_table_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReleaseTableCase release_table_cases[] = {
    {"mixed",
     {release_table_table, 0},
     0u,
     {-1, 0},
     1,
     {release_table_stored, 0},
     3u,
     1,
     {release_table_stored_b, 0},
     32768u,
     2,
     {release_table_stored, 0},
     1u,
     0,
     6,
     0,
     1502},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReleaseTableChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReleaseTableChange release_table_changes[] = {
    {release_table_table, 0, 0x10},
    {release_table_table, 1, 0xcb},
    {release_table_table, 2, 0xf5},
    {release_table_table, 8, 0x00},
    {release_table_table, 20, 0x00},
    {release_table_table, 17996, 0x00},
};

enum ReleaseTableCalled : uint8_t { release_table_calls_find, release_table_calls_release };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseTableCall {
    ReleaseTableCalled called{};
    uint8_t argument_count{};
    ReleaseTableRef arguments[1]{};
    ReleaseTableRef result{};
};

inline constexpr ReleaseTableCall release_table_calls[] = {
    {release_table_calls_find, 1, {{release_table_stored, 0}}, {release_table_shown, 0}},
    {release_table_calls_release, 1, {{release_table_stored, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{release_table_stored_b, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_release, 1, {{-1, 0}}, {-1, 0}},
    {release_table_calls_find, 1, {{release_table_stored, 0}}, {release_table_shown, 0}},
    {release_table_calls_release, 1, {{release_table_stored, 0}}, {-1, 0}},
};
// End of reference cases ggvhrvjrtv.

// Reference cases, generated: set rvptntnvrj, 4 cases. Do not edit by hand.
enum LimitWidthBuffer : int8_t { limit_width_fonts, limit_width_text, limit_width_heap };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LimitWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LimitWidthCase {
    const char* name{};
    LimitWidthRef self{};
    int32_t font{};
    LimitWidthRef source{};
    uint32_t count{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    int32_t result{};
    /// Index into limit_width_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into limit_width_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LimitWidthCase limit_width_cases[] = {
    {"prefix",
     {limit_width_fonts, 0},
     3,
     {limit_width_text, 0},
     2u,
     0,
     0u,
     0,
     0,
     0,
     21,
     0,
     2,
     0,
     2},
    {"whole", {limit_width_fonts, 0}, 1, {limit_width_text, 0}, 5u, 0, 0u, 0, 0, 0, 21, 2, 5, 2, 2},
    {"zero", {limit_width_fonts, 0}, 4, {limit_width_text, 0}, 0u, 0, 0u, 0, 0, 0, 21, 7, 0, 4, 2},
    {"past end",
     {limit_width_fonts, 0},
     2,
     {limit_width_text, 0},
     8u,
     0,
     0u,
     0,
     0,
     0,
     21,
     7,
     2,
     6,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LimitWidthChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LimitWidthChange limit_width_changes[] = {
    {limit_width_heap, 0, 0x48},
    {limit_width_heap, 1, 0x65},
    {limit_width_heap, 0, 0x48},
    {limit_width_heap, 1, 0x65},
    {limit_width_heap, 2, 0x6c},
    {limit_width_heap, 3, 0x6c},
    {limit_width_heap, 4, 0x6f},
    {limit_width_heap, 0, 0x48},
    {limit_width_heap, 1, 0x69},
};

enum LimitWidthCalled : uint8_t { limit_width_calls_allocate, limit_width_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LimitWidthCall {
    LimitWidthCalled called{};
    uint8_t argument_count{};
    LimitWidthRef arguments[5]{};
    LimitWidthRef result{};
};

inline constexpr LimitWidthCall limit_width_calls[] = {
    {limit_width_calls_allocate, 1, {{-1, 6}}, {limit_width_heap, 0}},
    {limit_width_calls_measure,
     5,
     {{limit_width_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 3}, {limit_width_heap, 0}},
     {-1, 0}},
    {limit_width_calls_allocate, 1, {{-1, 6}}, {limit_width_heap, 0}},
    {limit_width_calls_measure,
     5,
     {{limit_width_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 1}, {limit_width_heap, 0}},
     {-1, 0}},
    {limit_width_calls_allocate, 1, {{-1, 3}}, {limit_width_heap, 0}},
    {limit_width_calls_measure,
     5,
     {{limit_width_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 4}, {limit_width_heap, 0}},
     {-1, 0}},
    {limit_width_calls_allocate, 1, {{-1, 3}}, {limit_width_heap, 0}},
    {limit_width_calls_measure,
     5,
     {{limit_width_fonts, 0}, {-2, 0}, {-2, 0}, {-1, 2}, {limit_width_heap, 0}},
     {-1, 0}},
};
// End of reference cases rvptntnvrj.

// Reference cases, generated: set mnrjphmykh, 6 cases. Do not edit by hand.
enum MeasureSlotBuffer : int8_t {
    measure_slot_table,
    measure_slot_fonts,
    measure_slot_stored,
    measure_slot_wide,
    measure_slot_high
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeasureSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeasureSlotCase {
    const char* name{};
    MeasureSlotRef self{};
    int32_t font{};
    MeasureSlotRef width_at{};
    MeasureSlotRef height_at{};
    int32_t index{};
    MeasureSlotRef table_fonts{};
    int32_t table_count0{};
    MeasureSlotRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    MeasureSlotRef table_text_last{};
    uint32_t table_style_last{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into measure_slot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeasureSlotCase measure_slot_cases[] = {
    {"live",
     {measure_slot_table, 0},
     3,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     0,
     {-1, 0},
     1,
     {measure_slot_stored, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     1,
     0,
     0,
     0,
     8,
     0,
     1},
    {"empty",
     {measure_slot_table, 0},
     3,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     0,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     8,
     0,
     1,
     0},
    {"minus one",
     {measure_slot_table, 0},
     3,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     -1,
     {-1, 0},
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     8,
     0,
     1,
     0},
    {"below",
     {measure_slot_table, 0},
     3,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     -2,
     {-1, 0},
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     8,
     0,
     1,
     0},
    {"too big",
     {measure_slot_table, 0},
     3,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     1500,
     {-1, 0},
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     8,
     0,
     1,
     0},
    {"last",
     {measure_slot_table, 0},
     6,
     {measure_slot_wide, 0},
     {measure_slot_high, 0},
     1499,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     2,
     {measure_slot_stored, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     8,
     8,
     1,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MeasureSlotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MeasureSlotChange measure_slot_changes[] = {
    {measure_slot_wide, 0, 0x15},
    {measure_slot_wide, 1, 0x00},
    {measure_slot_wide, 2, 0x00},
    {measure_slot_wide, 3, 0x00},
    {measure_slot_high, 0, 0x09},
    {measure_slot_high, 1, 0x00},
    {measure_slot_high, 2, 0x00},
    {measure_slot_high, 3, 0x00},
    {measure_slot_wide, 0, 0x15},
    {measure_slot_wide, 1, 0x00},
    {measure_slot_wide, 2, 0x00},
    {measure_slot_wide, 3, 0x00},
    {measure_slot_high, 0, 0x09},
    {measure_slot_high, 1, 0x00},
    {measure_slot_high, 2, 0x00},
    {measure_slot_high, 3, 0x00},
};

enum MeasureSlotCalled : uint8_t { measure_slot_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeasureSlotCall {
    MeasureSlotCalled called{};
    uint8_t argument_count{};
    MeasureSlotRef arguments[5]{};
    MeasureSlotRef result{};
};

inline constexpr MeasureSlotCall measure_slot_calls[] = {
    {measure_slot_calls_measure,
     5,
     {{-1, 0}, {measure_slot_wide, 0}, {measure_slot_high, 0}, {-1, 3}, {measure_slot_stored, 0}},
     {-1, 0}},
    {measure_slot_calls_measure,
     5,
     {{-1, 0}, {measure_slot_wide, 0}, {measure_slot_high, 0}, {-1, 6}, {measure_slot_stored, 0}},
     {-1, 0}},
};
// End of reference cases mnrjphmykh.

// Reference cases, generated: set wgrzvqgrtz, 2 cases. Do not edit by hand.
enum GlyphSpanBuffer : int8_t { glyph_span_table, glyph_span_fonts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GlyphSpanRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GlyphSpanCase {
    const char* name{};
    GlyphSpanRef self{};
    int32_t font_index{};
    uint32_t character{};
    GlyphSpanRef table_fonts{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    int32_t result{};
};

inline constexpr GlyphSpanCase glyph_span_cases[] = {
    {"letter", {glyph_span_table, 0}, 0, 65u, {glyph_span_fonts, 0}, 0, 0u, 1, 10, 3, 13},
    {"missing", {glyph_span_table, 0}, 0, 65u, {glyph_span_fonts, 0}, 0, 0u, 0, 0, 0, 0},
};
// End of reference cases wgrzvqgrtz.

// Reference cases, generated: set wkqpzqqrsg, 6 cases. Do not edit by hand.
enum MeasureStoredBuffer : int8_t {
    measure_stored_table,
    measure_stored_fonts,
    measure_stored_stored,
    measure_stored_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeasureStoredRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeasureStoredCase {
    const char* name{};
    MeasureStoredRef self{};
    int32_t font{};
    int32_t index{};
    uint32_t count{};
    MeasureStoredRef table_fonts{};
    int32_t table_count0{};
    MeasureStoredRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    MeasureStoredRef table_text_last{};
    uint32_t table_style_last{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    int32_t result{};
    /// Index into measure_stored_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_stored_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeasureStoredCase measure_stored_cases[] = {
    {"prefix", {measure_stored_table, 0},
     3,        0,
     1u,       {-1, 0},
     1,        {measure_stored_stored, 0},
     0u,       0,
     {-1, 0},  0u,
     0,        0u,
     0,        0,
     0,        21,
     0,        1,
     0,        2},
    {"rejected", {measure_stored_table, 0},
     3,          -1,
     1u,         {-1, 0},
     1,          {-1, 0},
     0u,         0,
     {-1, 0},    0u,
     0,          0u,
     0,          0,
     0,          0,
     1,          0,
     2,          0},
    {"below", {measure_stored_table, 0},
     3,       -2,
     1u,      {-1, 0},
     1,       {-1, 0},
     0u,      0,
     {-1, 0}, 0u,
     0,       0u,
     0,       0,
     0,       0,
     1,       0,
     2,       0},
    {"too big", {measure_stored_table, 0},
     3,         1500,
     1u,        {-1, 0},
     1,         {-1, 0},
     0u,        0,
     {-1, 0},   0u,
     0,         0u,
     0,         0,
     0,         0,
     1,         0,
     2,         0},
    {"empty", {measure_stored_table, 0},
     3,       0,
     2u,      {-1, 0},
     0,       {-1, 0},
     0u,      0,
     {-1, 0}, 0u,
     0,       0u,
     0,       0,
     0,       0,
     1,       0,
     2,       0},
    {"last",
     {measure_stored_table, 0},
     8,
     1499,
     1u,
     {-1, 0},
     0,
     {-1, 0},
     0u,
     1,
     {measure_stored_stored, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     21,
     1,
     1,
     2,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MeasureStoredChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MeasureStoredChange measure_stored_changes[] = {
    {measure_stored_heap, 0, 0x48},
    {measure_stored_heap, 0, 0x5a},
};

enum MeasureStoredCalled : uint8_t { measure_stored_calls_allocate, measure_stored_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeasureStoredCall {
    MeasureStoredCalled called{};
    uint8_t argument_count{};
    MeasureStoredRef arguments[5]{};
    MeasureStoredRef result{};
};

inline constexpr MeasureStoredCall measure_stored_calls[] = {
    {measure_stored_calls_allocate, 1, {{-1, 3}}, {measure_stored_heap, 0}},
    {measure_stored_calls_measure,
     5,
     {{-1, 0}, {-2, 0}, {-2, 0}, {-1, 3}, {measure_stored_heap, 0}},
     {-1, 0}},
    {measure_stored_calls_allocate, 1, {{-1, 2}}, {measure_stored_heap, 0}},
    {measure_stored_calls_measure,
     5,
     {{-1, 0}, {-2, 0}, {-2, 0}, {-1, 8}, {measure_stored_heap, 0}},
     {-1, 0}},
};
// End of reference cases wkqpzqqrsg.

// Reference cases, generated: set gywxnnhzxs, 2 cases. Do not edit by hand.
enum MeasureCharsBuffer : int8_t {
    measure_chars_table,
    measure_chars_fonts,
    measure_chars_text,
    measure_chars_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeasureCharsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeasureCharsCase {
    const char* name{};
    MeasureCharsRef self{};
    int32_t font{};
    MeasureCharsRef words{};
    uint32_t count{};
    MeasureCharsRef table_fonts{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into measure_chars_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_chars_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeasureCharsCase measure_chars_cases[] = {
    {"prefix",
     {measure_chars_table, 0},
     2,
     {measure_chars_text, 0},
     2u,
     {-1, 0},
     0,
     0u,
     0,
     0,
     0,
     0,
     2,
     0,
     2},
    {"null text", {measure_chars_table, 0}, 2, {-1, 0}, 2u, {-1, 0}, 0, 0u, 0, 0, 0, 2, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MeasureCharsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MeasureCharsChange measure_chars_changes[] = {
    {measure_chars_heap, 0, 0x48},
    {measure_chars_heap, 1, 0x65},
};

enum MeasureCharsCalled : uint8_t { measure_chars_calls_allocate, measure_chars_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeasureCharsCall {
    MeasureCharsCalled called{};
    uint8_t argument_count{};
    MeasureCharsRef arguments[5]{};
    MeasureCharsRef result{};
};

inline constexpr MeasureCharsCall measure_chars_calls[] = {
    {measure_chars_calls_allocate, 1, {{-1, 6}}, {measure_chars_heap, 0}},
    {measure_chars_calls_measure,
     5,
     {{-1, 0}, {-2, 0}, {-2, 0}, {-1, 2}, {measure_chars_heap, 0}},
     {-1, 0}},
};
// End of reference cases gywxnnhzxs.

// Reference cases, generated: set hzjwynsjjg, 2 cases. Do not edit by hand.
enum DrawCharsBuffer : int8_t { draw_chars_table, draw_chars_fonts, draw_chars_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawCharsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawCharsCase {
    const char* name{};
    DrawCharsRef self{};
    int32_t font{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    DrawCharsRef words{};
    uint32_t style{};
    DrawCharsRef table_fonts{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into draw_chars_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawCharsCase draw_chars_cases[] = {
    {"draws",
     {draw_chars_table, 0},
     3,
     10,
     20,
     30,
     40,
     {draw_chars_text, 0},
     17u,
     {-1, 0},
     0,
     0u,
     0,
     0,
     0,
     0,
     1},
    {"null text", {draw_chars_table, 0}, 3, 1, 2, 3, 4, {-1, 0}, 5u, {-1, 0}, 0, 0u, 0, 0, 0, 1, 0},
};

enum DrawCharsCalled : uint8_t { draw_chars_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawCharsCall {
    DrawCharsCalled called{};
    uint8_t argument_count{};
    DrawCharsRef arguments[8]{};
    DrawCharsRef result{};
};

inline constexpr DrawCharsCall draw_chars_calls[] = {
    {draw_chars_calls_draw,
     8,
     {{-1, 0}, {-1, 10}, {-1, 20}, {-1, 30}, {-1, 40}, {draw_chars_text, 0}, {-1, 17}, {-1, 3}},
     {-1, 0}},
};
// End of reference cases hzjwynsjjg.

// Reference cases, generated: set khxqwmwknw, 2 cases. Do not edit by hand.
enum MeasurePlainBuffer : int8_t {
    measure_plain_table,
    measure_plain_fonts,
    measure_plain_text,
    measure_plain_wide,
    measure_plain_high
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeasurePlainRef {
    int8_t buffer{};
    int64_t offset{};
};

struct MeasurePlainCase {
    const char* name{};
    MeasurePlainRef self{};
    int32_t font{};
    MeasurePlainRef width_at{};
    MeasurePlainRef height_at{};
    MeasurePlainRef words{};
    MeasurePlainRef table_fonts{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into measure_plain_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into measure_plain_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr MeasurePlainCase measure_plain_cases[] = {
    {"measures",
     {measure_plain_table, 0},
     4,
     {measure_plain_wide, 0},
     {measure_plain_high, 0},
     {measure_plain_text, 0},
     {-1, 0},
     0,
     0u,
     0,
     0,
     0,
     0,
     8,
     0,
     1},
    {"null text",
     {measure_plain_table, 0},
     4,
     {measure_plain_wide, 0},
     {measure_plain_high, 0},
     {-1, 0},
     {-1, 0},
     0,
     0u,
     0,
     0,
     0,
     8,
     0,
     1,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MeasurePlainChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr MeasurePlainChange measure_plain_changes[] = {
    {measure_plain_wide, 0, 0x15},
    {measure_plain_wide, 1, 0x00},
    {measure_plain_wide, 2, 0x00},
    {measure_plain_wide, 3, 0x00},
    {measure_plain_high, 0, 0x09},
    {measure_plain_high, 1, 0x00},
    {measure_plain_high, 2, 0x00},
    {measure_plain_high, 3, 0x00},
};

enum MeasurePlainCalled : uint8_t { measure_plain_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MeasurePlainCall {
    MeasurePlainCalled called{};
    uint8_t argument_count{};
    MeasurePlainRef arguments[5]{};
    MeasurePlainRef result{};
};

inline constexpr MeasurePlainCall measure_plain_calls[] = {
    {measure_plain_calls_measure,
     5,
     {{-1, 0}, {measure_plain_wide, 0}, {measure_plain_high, 0}, {-1, 4}, {measure_plain_text, 0}},
     {-1, 0}},
};
// End of reference cases khxqwmwknw.

// Reference cases, generated: set wtjsynnhzp, 5 cases. Do not edit by hand.
enum DrawSlotBuffer : int8_t { draw_slot_table, draw_slot_fonts, draw_slot_stored };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawSlotRef {
    int8_t buffer{};
    int64_t offset{};
};

struct DrawSlotCase {
    const char* name{};
    DrawSlotRef self{};
    int32_t font{};
    int32_t x{};
    int32_t y{};
    int32_t width{};
    int32_t height{};
    int32_t index{};
    DrawSlotRef table_fonts{};
    int32_t table_count0{};
    DrawSlotRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    DrawSlotRef table_text_last{};
    uint32_t table_style_last{};
    int32_t fonts_current_font{};
    uint8_t fonts_base0{};
    int32_t fonts_loaded0{};
    int32_t fonts_span_a{};
    int32_t fonts_extra_a{};
    /// Index into draw_slot_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr DrawSlotCase draw_slot_cases[] = {
    {"live",
     {draw_slot_table, 0},
     3,
     10,
     20,
     30,
     40,
     0,
     {-1, 0},
     1,
     {draw_slot_stored, 0},
     21u,
     0,
     {-1, 0},
     0u,
     0,
     0u,
     0,
     0,
     0,
     0,
     1},
    {"empty", {draw_slot_table, 0},
     3,       1,
     2,       3,
     4,       0,
     {-1, 0}, 0,
     {-1, 0}, 0u,
     0,       {-1, 0},
     0u,      0,
     0u,      0,
     0,       0,
     1,       0},
    {"minus one", {draw_slot_table, 0},
     3,           1,
     2,           3,
     4,           -1,
     {-1, 0},     1,
     {-1, 0},     0u,
     0,           {-1, 0},
     0u,          0,
     0u,          0,
     0,           0,
     1,           0},
    {"too big", {draw_slot_table, 0},
     3,         1,
     2,         3,
     4,         1500,
     {-1, 0},   1,
     {-1, 0},   0u,
     0,         {-1, 0},
     0u,        0,
     0u,        0,
     0,         0,
     1,         0},
    {"last", {draw_slot_table, 0},  7,  1, 2,  3, 4, 1499, {-1, 0}, 0, {-1, 0}, 0u,
     1,      {draw_slot_stored, 0}, 8u, 0, 0u, 0, 0, 0,    1,       1},
};

enum DrawSlotCalled : uint8_t { draw_slot_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct DrawSlotCall {
    DrawSlotCalled called{};
    uint8_t argument_count{};
    DrawSlotRef arguments[8]{};
    DrawSlotRef result{};
};

inline constexpr DrawSlotCall draw_slot_calls[] = {
    {draw_slot_calls_draw,
     8,
     {{-1, 0}, {-1, 10}, {-1, 20}, {-1, 30}, {-1, 40}, {draw_slot_stored, 0}, {-1, 21}, {-1, 3}},
     {-1, 0}},
    {draw_slot_calls_draw,
     8,
     {{-1, 0}, {-1, 1}, {-1, 2}, {-1, 3}, {-1, 4}, {draw_slot_stored, 0}, {-1, 8}, {-1, 7}},
     {-1, 0}},
};
// End of reference cases wtjsynnhzp.

// Reference cases, generated: set sqwkyxrngm, 8 cases. Do not edit by hand.
enum CopyOneBuffer : int8_t {
    copy_one_table,
    copy_one_stored,
    copy_one_shown,
    copy_one_heap,
    copy_one_style
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyOneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyOneCase {
    const char* name{};
    CopyOneRef self{};
    int32_t index{};
    CopyOneRef style_out{};
    CopyOneRef table_fonts{};
    int32_t table_count0{};
    CopyOneRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count_last{};
    CopyOneRef table_text_last{};
    uint32_t table_style_last{};
    CopyOneRef result{};
    /// Index into copy_one_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_one_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyOneCase copy_one_cases[] = {
    {"missing",
     {copy_one_table, 0},
     -1,
     {copy_one_style, 0},
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     0,
     4,
     0,
     1},
    {"below",
     {copy_one_table, 0},
     -2,
     {copy_one_style, 0},
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     4,
     4,
     1,
     1},
    {"too big",
     {copy_one_table, 0},
     1500,
     {copy_one_style, 0},
     {-1, 0},
     1,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     8,
     4,
     2,
     1},
    {"empty",
     {copy_one_table, 0},
     0,
     {copy_one_style, 0},
     {-1, 0},
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     12,
     4,
     3,
     1},
    {"direct",
     {copy_one_table, 0},
     0,
     {copy_one_style, 0},
     {-1, 0},
     1,
     {copy_one_stored, 0},
     32768u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     16,
     6,
     4,
     1},
    {"lookup",
     {copy_one_table, 0},
     0,
     {copy_one_style, 0},
     {-1, 0},
     2,
     {copy_one_stored, 0},
     4u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     22,
     9,
     5,
     2},
    {"lookup missing",
     {copy_one_table, 0},
     0,
     {copy_one_style, 0},
     {-1, 0},
     1,
     {copy_one_stored, 0},
     4u,
     0,
     {-1, 0},
     0u,
     {copy_one_heap, 0},
     31,
     6,
     7,
     2},
    {"last",
     {copy_one_table, 0},
     1499,
     {copy_one_style, 0},
     {-1, 0},
     0,
     {-1, 0},
     0u,
     1,
     {copy_one_stored, 0},
     32768u,
     {copy_one_heap, 0},
     37,
     5,
     9,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyOneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyOneChange copy_one_changes[] = {
    {copy_one_style, 0, 0x00}, {copy_one_style, 1, 0x00}, {copy_one_style, 2, 0x00},
    {copy_one_style, 3, 0x00}, {copy_one_style, 0, 0x00}, {copy_one_style, 1, 0x00},
    {copy_one_style, 2, 0x00}, {copy_one_style, 3, 0x00}, {copy_one_style, 0, 0x00},
    {copy_one_style, 1, 0x00}, {copy_one_style, 2, 0x00}, {copy_one_style, 3, 0x00},
    {copy_one_style, 0, 0x00}, {copy_one_style, 1, 0x00}, {copy_one_style, 2, 0x00},
    {copy_one_style, 3, 0x00}, {copy_one_heap, 0, 0x48},  {copy_one_heap, 1, 0x69},
    {copy_one_style, 0, 0x00}, {copy_one_style, 1, 0x80}, {copy_one_style, 2, 0x00},
    {copy_one_style, 3, 0x00}, {copy_one_heap, 0, 0x53},  {copy_one_heap, 1, 0x68},
    {copy_one_heap, 2, 0x6f},  {copy_one_heap, 3, 0x77},  {copy_one_heap, 4, 0x6e},
    {copy_one_style, 0, 0x04}, {copy_one_style, 1, 0x00}, {copy_one_style, 2, 0x00},
    {copy_one_style, 3, 0x00}, {copy_one_heap, 0, 0x69},  {copy_one_heap, 1, 0x64},
    {copy_one_style, 0, 0x04}, {copy_one_style, 1, 0x00}, {copy_one_style, 2, 0x00},
    {copy_one_style, 3, 0x00}, {copy_one_heap, 0, 0x5a},  {copy_one_style, 0, 0x00},
    {copy_one_style, 1, 0x80}, {copy_one_style, 2, 0x00}, {copy_one_style, 3, 0x00},
};

enum CopyOneCalled : uint8_t { copy_one_calls_allocate, copy_one_calls_find };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyOneCall {
    CopyOneCalled called{};
    uint8_t argument_count{};
    CopyOneRef arguments[1]{};
    CopyOneRef result{};
};

inline constexpr CopyOneCall copy_one_calls[] = {
    {copy_one_calls_allocate, 1, {{-1, 1}}, {copy_one_heap, 0}},
    {copy_one_calls_allocate, 1, {{-1, 1}}, {copy_one_heap, 0}},
    {copy_one_calls_allocate, 1, {{-1, 1}}, {copy_one_heap, 0}},
    {copy_one_calls_allocate, 1, {{-1, 1}}, {copy_one_heap, 0}},
    {copy_one_calls_allocate, 1, {{-1, 3}}, {copy_one_heap, 0}},
    {copy_one_calls_find, 1, {{copy_one_stored, 0}}, {copy_one_shown, 0}},
    {copy_one_calls_allocate, 1, {{-1, 6}}, {copy_one_heap, 0}},
    {copy_one_calls_find, 1, {{copy_one_stored, 0}}, {-1, 0}},
    {copy_one_calls_allocate, 1, {{-1, 3}}, {copy_one_heap, 0}},
    {copy_one_calls_allocate, 1, {{-1, 2}}, {copy_one_heap, 0}},
};
// End of reference cases sqwkyxrngm.

// Reference cases, generated: set gjgnpmxqhq, 2 cases. Do not edit by hand.
enum ReplaceCopiesBuffer : int8_t {
    replace_copies_table,
    replace_copies_stored,
    replace_copies_stored_b,
    replace_copies_shown,
    replace_copies_heap
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReplaceCopiesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReplaceCopiesCase {
    const char* name{};
    ReplaceCopiesRef self{};
    uint32_t table_methods{};
    ReplaceCopiesRef table_fonts{};
    int32_t table_count0{};
    ReplaceCopiesRef table_text0{};
    uint32_t table_style0{};
    int32_t table_count1{};
    ReplaceCopiesRef table_text1{};
    uint32_t table_style1{};
    int32_t table_count_last{};
    ReplaceCopiesRef table_text_last{};
    uint32_t table_style_last{};
    /// Index into replace_copies_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into replace_copies_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ReplaceCopiesCase replace_copies_cases[] = {
    {"mixed",
     {replace_copies_table, 0},
     0u,
     {-1, 0},
     1,
     {replace_copies_stored, 0},
     3u,
     1,
     {replace_copies_stored_b, 0},
     32768u,
     1,
     {replace_copies_stored, 0},
     2u,
     0,
     8,
     0,
     8},
    {"lookup missing",
     {replace_copies_table, 0},
     0u,
     {-1, 0},
     1,
     {replace_copies_stored, 0},
     1u,
     0,
     {-1, 0},
     0u,
     0,
     {-1, 0},
     0u,
     8,
     0,
     8,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReplaceCopiesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReplaceCopiesChange replace_copies_changes[] = {
    {replace_copies_table, 13, 0x5a},
    {replace_copies_table, 25, 0x5a},
    {replace_copies_table, 18001, 0x5a},
    {replace_copies_heap, 0, 0x53},
    {replace_copies_heap, 1, 0x68},
    {replace_copies_heap, 2, 0x6f},
    {replace_copies_heap, 3, 0x77},
    {replace_copies_heap, 4, 0x6e},
};

enum ReplaceCopiesCalled : uint8_t {
    replace_copies_calls_find,
    replace_copies_calls_release,
    replace_copies_calls_allocate
};

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReplaceCopiesCall {
    ReplaceCopiesCalled called{};
    uint8_t argument_count{};
    ReplaceCopiesRef arguments[1]{};
    ReplaceCopiesRef result{};
};

inline constexpr ReplaceCopiesCall replace_copies_calls[] = {
    {replace_copies_calls_find, 1, {{replace_copies_stored, 0}}, {replace_copies_shown, 0}},
    {replace_copies_calls_release, 1, {{replace_copies_stored, 0}}, {-1, 0}},
    {replace_copies_calls_allocate, 1, {{-1, 6}}, {replace_copies_heap, 0}},
    {replace_copies_calls_release, 1, {{replace_copies_stored_b, 0}}, {-1, 0}},
    {replace_copies_calls_allocate, 1, {{-1, 2}}, {replace_copies_heap, 0}},
    {replace_copies_calls_find, 1, {{replace_copies_stored, 0}}, {replace_copies_shown, 0}},
    {replace_copies_calls_release, 1, {{replace_copies_stored, 0}}, {-1, 0}},
    {replace_copies_calls_allocate, 1, {{-1, 6}}, {replace_copies_heap, 0}},
    {replace_copies_calls_find, 1, {{replace_copies_stored, 0}}, {-1, 0}},
};
// End of reference cases gjgnpmxqhq.

// Reference cases, generated: set phygvzngng, 6 cases. Do not edit by hand.
enum CopyImageBuffer : int8_t {
    copy_image_images,
    copy_image_caption,
    copy_image_heap,
    copy_image_name_out,
    copy_image_caption_out,
    copy_image_primary,
    copy_image_secondary
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyImageRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CopyImageCase {
    const char* name{};
    CopyImageRef self{};
    int32_t index{};
    CopyImageRef name_at{};
    CopyImageRef caption_at{};
    CopyImageRef primary_at{};
    CopyImageRef secondary_at{};
    int32_t images_live{};
    int32_t images_primary{};
    int32_t images_secondary{};
    CopyImageRef images_caption{};
    int32_t images_live_last{};
    int32_t images_primary_last{};
    int32_t images_secondary_last{};
    CopyImageRef images_caption_last{};
    /// Index into copy_image_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into copy_image_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CopyImageCase copy_image_cases[] = {
    {"minus one",
     {copy_image_images, 0},
     -1,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     8,
     0,
     2},
    {"below",
     {copy_image_images, 0},
     -2,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     0,
     0,
     {-1, 0},
     8,
     8,
     2,
     2},
    {"too big",
     {copy_image_images, 0},
     1024,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     0,
     0,
     0,
     {-1, 0},
     0,
     0,
     0,
     {-1, 0},
     16,
     8,
     4,
     2},
    {"dead",
     {copy_image_images, 0},
     0,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     0,
     5,
     6,
     {-1, 0},
     0,
     0,
     0,
     {-1, 0},
     24,
     8,
     6,
     2},
    {"live",
     {copy_image_images, 0},
     0,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     1,
     5,
     6,
     {copy_image_caption, 0},
     0,
     0,
     0,
     {-1, 0},
     32,
     24,
     8,
     2},
    {"last",
     {copy_image_images, 0},
     1023,
     {copy_image_name_out, 0},
     {copy_image_caption_out, 0},
     {copy_image_primary, 0},
     {copy_image_secondary, 0},
     0,
     0,
     0,
     {-1, 0},
     1,
     11,
     13,
     {copy_image_caption, 0},
     56,
     23,
     10,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyImageChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CopyImageChange copy_image_changes[] = {
    {copy_image_name_out, 0, 0x00},    {copy_image_name_out, 1, 0x72},
    {copy_image_name_out, 2, 0x04},    {copy_image_name_out, 3, 0x38},
    {copy_image_caption_out, 0, 0x20}, {copy_image_caption_out, 1, 0x72},
    {copy_image_caption_out, 2, 0x04}, {copy_image_caption_out, 3, 0x38},
    {copy_image_name_out, 0, 0x00},    {copy_image_name_out, 1, 0x72},
    {copy_image_name_out, 2, 0x04},    {copy_image_name_out, 3, 0x38},
    {copy_image_caption_out, 0, 0x20}, {copy_image_caption_out, 1, 0x72},
    {copy_image_caption_out, 2, 0x04}, {copy_image_caption_out, 3, 0x38},
    {copy_image_name_out, 0, 0x00},    {copy_image_name_out, 1, 0x72},
    {copy_image_name_out, 2, 0x04},    {copy_image_name_out, 3, 0x38},
    {copy_image_caption_out, 0, 0x20}, {copy_image_caption_out, 1, 0x72},
    {copy_image_caption_out, 2, 0x04}, {copy_image_caption_out, 3, 0x38},
    {copy_image_name_out, 0, 0x00},    {copy_image_name_out, 1, 0x72},
    {copy_image_name_out, 2, 0x04},    {copy_image_name_out, 3, 0x38},
    {copy_image_caption_out, 0, 0x20}, {copy_image_caption_out, 1, 0x72},
    {copy_image_caption_out, 2, 0x04}, {copy_image_caption_out, 3, 0x38},
    {copy_image_heap, 0, 0x61},        {copy_image_heap, 1, 0x72},
    {copy_image_heap, 2, 0x63},        {copy_image_heap, 3, 0x68},
    {copy_image_heap, 32, 0x6b},       {copy_image_heap, 33, 0x65},
    {copy_image_heap, 34, 0x65},       {copy_image_heap, 35, 0x70},
    {copy_image_name_out, 0, 0x00},    {copy_image_name_out, 1, 0x72},
    {copy_image_name_out, 2, 0x04},    {copy_image_name_out, 3, 0x38},
    {copy_image_caption_out, 0, 0x20}, {copy_image_caption_out, 1, 0x72},
    {copy_image_caption_out, 2, 0x04}, {copy_image_caption_out, 3, 0x38},
    {copy_image_primary, 0, 0x05},     {copy_image_primary, 1, 0x00},
    {copy_image_primary, 2, 0x00},     {copy_image_primary, 3, 0x00},
    {copy_image_secondary, 0, 0x06},   {copy_image_secondary, 1, 0x00},
    {copy_image_secondary, 2, 0x00},   {copy_image_secondary, 3, 0x00},
    {copy_image_heap, 0, 0x6c},        {copy_image_heap, 1, 0x61},
    {copy_image_heap, 2, 0x73},        {copy_image_heap, 3, 0x74},
    {copy_image_heap, 32, 0x65},       {copy_image_heap, 33, 0x6e},
    {copy_image_heap, 34, 0x64},       {copy_image_name_out, 0, 0x00},
    {copy_image_name_out, 1, 0x72},    {copy_image_name_out, 2, 0x04},
    {copy_image_name_out, 3, 0x38},    {copy_image_caption_out, 0, 0x20},
    {copy_image_caption_out, 1, 0x72}, {copy_image_caption_out, 2, 0x04},
    {copy_image_caption_out, 3, 0x38}, {copy_image_primary, 0, 0x0b},
    {copy_image_primary, 1, 0x00},     {copy_image_primary, 2, 0x00},
    {copy_image_primary, 3, 0x00},     {copy_image_secondary, 0, 0x0d},
    {copy_image_secondary, 1, 0x00},   {copy_image_secondary, 2, 0x00},
    {copy_image_secondary, 3, 0x00},
};

enum CopyImageCalled : uint8_t { copy_image_calls_allocate };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CopyImageCall {
    CopyImageCalled called{};
    uint8_t argument_count{};
    CopyImageRef arguments[1]{};
    CopyImageRef result{};
};

inline constexpr CopyImageCall copy_image_calls[] = {
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 32}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 32}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 32}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 1}}, {copy_image_heap, 32}},
    {copy_image_calls_allocate, 1, {{-1, 5}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 5}}, {copy_image_heap, 32}},
    {copy_image_calls_allocate, 1, {{-1, 5}}, {copy_image_heap, 0}},
    {copy_image_calls_allocate, 1, {{-1, 4}}, {copy_image_heap, 32}},
};
// End of reference cases phygvzngng.

// Reference cases, generated: set wmyhkpjmnt, 7 cases. Do not edit by hand.
enum ClassNameIsBuffer : int8_t { class_name_is_text };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClassNameIsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClassNameIsCase {
    const char* name{};
    ClassNameIsRef class_name{};
    uint32_t result{};
};

inline constexpr ClassNameIsCase class_name_is_cases[] = {
    {"match", {class_name_is_text, 0}, 1u},
    {"after", {class_name_is_text, 0}, 4294967040u},
    {"before", {class_name_is_text, 0}, 0u},
    {"empty", {class_name_is_text, 0}, 0u},
    {"prefix", {class_name_is_text, 0}, 0u},
    {"longer", {class_name_is_text, 0}, 4294967040u},
    {"null name", {-1, 0}, 0u},
};
// End of reference cases wmyhkpjmnt.

// Reference cases, generated: set phryvjpjss, 1 case. Do not edit by hand.
enum ClearStatusByteBuffer : int8_t { clear_status_byte_draw };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClearStatusByteRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClearStatusByteCase {
    const char* name{};
    ClearStatusByteRef self{};
    /// Index into clear_status_byte_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClearStatusByteCase clear_status_byte_cases[] = {
    {"clear", {clear_status_byte_draw, 0}, 0, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClearStatusByteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClearStatusByteChange clear_status_byte_changes[] = {
    {clear_status_byte_draw, 4, 0x00},
};
// End of reference cases phryvjpjss.

// Reference cases, generated: set yhvnxkntks, 6 cases. Do not edit by hand.
enum RetainStringBuffer : int8_t { retain_string_table };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RetainStringRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RetainStringCase {
    const char* name{};
    RetainStringRef self{};
    int32_t index{};
    int32_t table_count0{};
    int32_t table_count_last{};
    /// Index into retain_string_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr RetainStringCase retain_string_cases[] = {
    {"live", {retain_string_table, 0}, 0, 3, 0, 0, 1},
    {"zero", {retain_string_table, 0}, 0, 0, 0, 1, 0},
    {"minus one", {retain_string_table, 0}, -1, 3, 0, 1, 0},
    {"below", {retain_string_table, 0}, -2, 3, 0, 1, 0},
    {"last", {retain_string_table, 0}, 1499, 0, 2, 1, 1},
    {"too big", {retain_string_table, 0}, 1500, 4, 0, 2, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RetainStringChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RetainStringChange retain_string_changes[] = {
    {retain_string_table, 8, 0x04},
    {retain_string_table, 17996, 0x03},
};
// End of reference cases yhvnxkntks.

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::ui::gui;
using oa::kingdoms::oa_ref32;

struct TextOwner;

/// Owner stand-in. The engine stores references; this map holds the blocks.
TextOwner* g_owner = nullptr;

struct TextOwner {
    KingdomsTextHandler handler{};
    oa_ref32 font_reference{};
    std::vector<int32_t> counts;
    std::vector<oa_ref32> texts;
    std::vector<uint32_t> styles;
    std::vector<char*> held;
    const KingdomsFontHandler* fonts = nullptr;
    uint32_t last_bytes = 0;

    TextOwner() {
        g_owner = this;
        // A live guard after the last slot exposes a walk past the table.
        counts.assign(1501, 0);
        texts.assign(1501, 0);
        styles.assign(1501, 0);
        counts.back() = 11;
    }

    TextOwner(const TextOwner&) = delete;
    TextOwner& operator=(const TextOwner&) = delete;

    ~TextOwner() {
        OA_CHECK(counts.back() == 11);
        for (char* text : held) {
            std::free(text);
        }
        if (g_owner == this) {
            g_owner = nullptr;
        }
    }

    TextSpans spans() { return TextSpans{font_reference, counts, texts, styles}; }

    char* chars_of(oa_ref32 ref) const {
        if (ref == 0 || ref > held.size()) {
            return nullptr;
        }
        return held[ref - 1];
    }

    char* text_at(int32_t index) const { return chars_of(texts[static_cast<std::size_t>(index)]); }

    oa_ref32 adopt(std::span<char> text) {
        OA_CHECK(!text.empty() && text.back() == 0);
        held.push_back(text.data());
        last_bytes = static_cast<uint32_t>(text.size());
        return static_cast<oa_ref32>(held.size());
    }

    void forget(oa_ref32 ref) {
        if (ref == 0 || ref > held.size()) {
            return;
        }
        held[ref - 1] = nullptr;
    }

    void set_slot(int32_t index, int32_t count, const char* text, uint32_t style) {
        const auto at = static_cast<std::size_t>(index);
        if (texts[at] != 0) {
            std::free(chars_of(texts[at]));
            forget(texts[at]);
            texts[at] = 0;
        }
        counts[at] = count;
        styles[at] = style;
        if (text == nullptr) {
            return;
        }
        const std::size_t bytes = std::strlen(text) + 1;
        char* copy = static_cast<char*>(std::malloc(bytes));
        std::memcpy(copy, text, bytes);
        texts[at] = adopt({copy, bytes});
    }
};

void paint(void* dest, uint8_t value, std::size_t size) {
    auto* bytes = static_cast<uint8_t*>(dest);
    for (std::size_t index = 0; index < size; ++index) {
        bytes[index] = value;
    }
}

template <typename Change>
uint32_t word_after(
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int buffer,
    uint32_t offset,
    uint32_t before
) {
    uint8_t bytes[4];
    std::memcpy(bytes, &before, 4);
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset >= offset && change.offset < offset + 4) {
            bytes[change.offset - offset] = change.value;
        }
    }
    uint32_t after = 0;
    std::memcpy(&after, bytes, 4);
    return after;
}

template <typename Change>
void expect_region(
    const void* actual,
    uint32_t size,
    uint8_t fill,
    const Change* changes,
    uint32_t first,
    uint32_t count,
    int buffer
) {
    std::vector<uint8_t> expected(size, fill);
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset < size) {
            expected[change.offset] = change.value;
        }
    }
    OA_CHECK(std::memcmp(actual, expected.data(), size) == 0);
}

template <typename Change>
std::string
recorded_text(const Change* changes, uint32_t first, uint32_t count, int buffer, uint32_t origin) {
    char raw[64]{};
    for (uint32_t i = 0; i < count; ++i) {
        const Change& change = changes[first + i];
        if (change.buffer == buffer && change.offset >= origin &&
            change.offset < origin + sizeof raw) {
            raw[change.offset - origin] = static_cast<char>(change.value);
        }
    }
    return std::string(raw);
}

template <typename Call>
uint32_t count_kind(const Call* calls, uint32_t first, uint32_t count, int kind) {
    uint32_t found = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (calls[first + i].called == kind) {
            found += 1;
        }
    }
    return found;
}

void arm(TextHooks& hooks) {
    hooks.text_of = [](void*, oa_ref32 ref) -> char* {
        return g_owner == nullptr ? nullptr : g_owner->chars_of(ref);
    };
    hooks.adopt_text = [](void*, std::span<char> text) -> oa_ref32 { return g_owner->adopt(text); };
    hooks.forget_text = [](void*, oa_ref32 ref) {
        if (g_owner != nullptr) {
            g_owner->forget(ref);
        }
    };
    hooks.font_handler = [](void*, const KingdomsTextHandler&) -> const KingdomsFontHandler* {
        return g_owner == nullptr ? nullptr : g_owner->fonts;
    };
}

void fill_font(
    KingdomsFontHandler& handler,
    int32_t current,
    uint8_t base0,
    int32_t loaded0,
    int32_t span0,
    int32_t extra0,
    int32_t span_a,
    int32_t extra_a,
    uint8_t base1,
    int32_t loaded1,
    int32_t span_b,
    int32_t extra_b,
    uint8_t base11,
    int32_t loaded11,
    int32_t span11,
    int32_t extra11
) {
    auto& words = ui::text::fonts::font_words(handler);
    words.current = current;
    auto& first = words.slots[0];
    first.first_code = base0;
    first.references = loaded0;
    first.glyphs[0].width = span0;
    first.glyphs[0].extra = extra0;
    first.glyphs[65].width = span_a;
    first.glyphs[65].extra = extra_a;
    auto& second = words.slots[1];
    second.first_code = base1;
    second.references = loaded1;
    second.glyphs[0].width = span_b;
    second.glyphs[0].extra = extra_b;
    auto& last = words.slots[11];
    last.first_code = base11;
    last.references = loaded11;
    last.glyphs[0].width = span11;
    last.glyphs[0].extra = extra11;
}

void check_shared_services() {
    const char* names[] = {"NoFocusBtn", "Z", "A", "", "NoFocus", "NoFocusBtnX", nullptr};
    std::size_t index = 0;
    for (const auto& item : class_name_is_cases) {
        OA_CHECK(no_focus_class_name_is(names[index]) == (static_cast<uint8_t>(item.result) != 0));
        ++index;
    }
    for (const auto& item : clear_status_byte_cases) {
        oa::boneyards::DrawService draw{};
        draw.box_close_flag = 0xa5;
        draw.self = &draw;
        oa::boneyards::draw_service_clear_flag(&draw);
        OA_CHECK(draw.box_close_flag == clear_status_byte_changes[item.first_change].value);
        OA_CHECK(draw.self == &draw);
    }
}

void check_key() {
    for (const IsKeyDownCase& item : is_key_down_cases) {
        const IsKeyDownCall& call = is_key_down_calls[item.first_call];

        struct Probe {
            uint32_t seen = 0;
            uint32_t give = 0;
        } probe;

        probe.give = static_cast<uint32_t>(call.result.offset);
        TextHooks hooks{};
        hooks.context = &probe;
        hooks.key_down = [](void* context, uint32_t key) {
            auto* probe = static_cast<Probe*>(context);
            probe->seen = key;
            return probe->give;
        };
        OA_CHECK(is_key_down(item.key, hooks) == item.result);
        OA_CHECK(probe.seen == item.key);
        OA_CHECK(call.arguments[0].offset == static_cast<int64_t>(item.key));
    }
}

void check_glyphs() {
    KingdomsFontHandler fonts{};
    for (const GlyphExtentCase& item : glyph_extent_cases) {
        fill_font(
            fonts,
            item.fonts_current_font,
            item.fonts_base0,
            item.fonts_loaded0,
            item.fonts_span0,
            item.fonts_extra0,
            item.fonts_span_a,
            item.fonts_extra_a,
            item.fonts_base1,
            item.fonts_loaded1,
            item.fonts_span_b,
            item.fonts_extra_b,
            item.fonts_base11,
            item.fonts_loaded11,
            item.fonts_span11,
            item.fonts_extra11
        );
        OA_CHECK(glyph_extent(fonts, item.font_index, item.character) == item.result);
    }
    for (const GlyphSpanCase& item : glyph_span_cases) {
        fill_font(
            fonts,
            item.fonts_current_font,
            item.fonts_base0,
            item.fonts_loaded0,
            0,
            0,
            item.fonts_span_a,
            item.fonts_extra_a,
            0,
            0,
            0,
            0,
            0,
            0,
            0,
            0
        );
        TextOwner owner;
        owner.fonts = &fonts;
        TextHooks hooks{};
        arm(hooks);
        OA_CHECK(glyph_span(owner.handler, item.font_index, item.character, hooks) == item.result);
    }
}

void check_button() {
    for (const NofocusConstructCase& item : nofocus_construct_cases) {
        KingdomsNoFocusButton button{};
        uint32_t during = 0xffffffffu;
        const uint32_t methods = word_after(
            nofocus_construct_changes,
            item.first_change,
            item.change_count,
            nofocus_construct_button,
            0,
            0
        );
        TextHooks hooks{};
        hooks.no_focus_calls = methods;
        hooks.context = &during;
        hooks.construct_button = [](void* context, KingdomsNoFocusButton* button) {
            *static_cast<uint32_t*>(context) = button->calls;
        };
        OA_CHECK(construct(button, hooks) == &button);
        OA_CHECK(during == 0u);
        OA_CHECK(button.calls == methods);
        OA_CHECK(item.call_count == 1u);
    }
    for (const LoadStreamCase& item : load_stream_cases) {
        KingdomsNoFocusButton button{};
        std::istringstream source("7 body");
        std::istream* passed = item.stream.buffer < 0 ? nullptr : &source;

        struct Probe {
            std::istream* stream{};
            KingdomsNoFocusButton* button{};
        } probe;

        TextHooks hooks{};
        hooks.context = &probe;
        hooks.load_button = [](void* context, KingdomsNoFocusButton* target, std::istream* stream) {
            auto& seen = *static_cast<Probe*>(context);
            seen = {stream, target};
            if (stream != nullptr) {
                std::string body;
                *stream >> body;
                OA_CHECK(body == "body");
            }
        };
        OA_CHECK(load_from_stream(button, passed, hooks) == &button);
        OA_CHECK(probe.stream == passed);
        OA_CHECK(probe.button == &button);
        OA_CHECK(item.call_count == 2u);
        OA_CHECK(load_stream_calls[item.first_call].called == load_stream_calls_read_number);
        OA_CHECK(load_stream_calls[item.first_call + 1].called == load_stream_calls_load_button);
    }
}

struct ButtonBuffer : std::stringbuf {
    int syncs{};
    int result{};

    int sync() override {
        ++syncs;
        return result;
    }
};

void check_stream_write() {
    for (const WriteStreamCase& item : write_stream_cases) {
        KingdomsNoFocusButton button{};
        ButtonBuffer buffer;
        std::ostream destination(&buffer);
        const uint32_t state = item.adjust_value == 0 ? item.stream_state : item.stream_state_at_4;
        if (state != 0) {
            destination.setstate(std::ios::failbit);
        }
        const auto* calls = write_stream_calls + item.first_call;
        const auto& body = calls[item.call_count - 1];
        const bool flush = calls[3].called == write_stream_calls_flush;
        if (flush) {
            buffer.result = static_cast<int32_t>(calls[3].result.offset);
        }

        struct Probe {
            KingdomsNoFocusButton* button{};
            std::ostream* stream{};
            int32_t result{};
            bool failed{};
        } probe{&button, &destination, static_cast<int32_t>(body.result.offset)};

        TextHooks hooks{};
        hooks.context = &probe;
        hooks.write_button =
            [](void* context, KingdomsNoFocusButton* target, std::ostream& stream) {
                auto& seen = *static_cast<Probe*>(context);
                OA_CHECK(target == seen.button && &stream == seen.stream);
                seen.failed = stream.fail();
                return seen.result;
            };
        OA_CHECK(write_to_stream(button, destination, hooks) == item.result);
        OA_CHECK(buffer.syncs == static_cast<int>(flush));
        OA_CHECK(probe.failed == (state != 0 || calls[4].called == write_stream_calls_report));
        std::string prefix;
        if (state == 0) {
            prefix = std::to_string(calls[0].arguments[1].offset);
            prefix += static_cast<char>(calls[1].arguments[1].offset);
            prefix += static_cast<char>(calls[2].arguments[1].offset);
        }
        OA_CHECK(buffer.str() == prefix);
    }
}

struct MessageProbe {
    int32_t generation{};
    PointerSample sample{};
    int mouse = 0;
    uint32_t key = 0;
    uint32_t taken = 0;
    std::vector<int> order;
};

void bind_message(TextHooks& hooks, MessageProbe& probe, bool pop) {
    hooks.context = &probe;
    hooks.mouse_sample = [](void* context, PointerSample* sample) {
        auto* probe = static_cast<MessageProbe*>(context);
        *sample = probe->sample;
        probe->order.push_back(0);
        return probe->mouse;
    };
    hooks.pending_key = [](void* context) {
        auto* probe = static_cast<MessageProbe*>(context);
        probe->order.push_back(1);
        return probe->key;
    };
    hooks.display_sample = [](void* context, PointerSample* sample) {
        auto* probe = static_cast<MessageProbe*>(context);
        *sample = probe->sample;
        probe->order.push_back(2);
    };
    hooks.generation = [](void* context, const KingdomsInputHandler&) {
        return static_cast<MessageProbe*>(context)->generation;
    };
    if (pop) {
        hooks.take_mouse = [](void* context, PointerSample*) {
            static_cast<MessageProbe*>(context)->order.push_back(3);
        };
        hooks.take_key = [](void* context) {
            auto* probe = static_cast<MessageProbe*>(context);
            probe->order.push_back(4);
            return probe->taken;
        };
        hooks.set_generation = [](void* context, KingdomsInputHandler&, int32_t seen) {
            static_cast<MessageProbe*>(context)->generation = seen;
        };
    }
}

void load_peek(MessageProbe& probe, const char* name) {
    probe = {};
    if (std::strcmp(name, "mouse") == 0) {
        probe.mouse = 1;
        probe.sample = {4, 8, 3, 1, 5, 0};
    } else if (std::strcmp(name, "wide y") == 0) {
        probe.mouse = 1;
        probe.sample = {4, 256, 3, 1, 5, 0};
    } else if (std::strcmp(name, "key") == 0) {
        probe.key = 65;
    } else if (std::strcmp(name, "wide key") == 0) {
        probe.key = 256;
    } else if (std::strcmp(name, "display") == 0) {
        probe.sample = {9, 8, 7, 2, 3, 0};
    } else if (std::strcmp(name, "wide display") == 0) {
        probe.sample = {9, 256, 7, 3, 3, 0};
    } else if (std::strcmp(name, "same generation") == 0) {
        probe.sample = {9, 8, 7, 0x105, 3, 0};
    } else if (std::strcmp(name, "nothing") == 0) {
        probe.sample = {1, 2, 3, 4, 5, 0};
    }
}

void load_pop(MessageProbe& probe, const char* name) {
    probe = {};
    if (std::strcmp(name, "mouse") == 0) {
        probe.mouse = 1;
        probe.sample = {256, 8, 3, 1, 5, 0};
    } else if (std::strcmp(name, "key") == 0) {
        probe.key = 65;
        probe.taken = 70;
    } else if (std::strcmp(name, "wide taken") == 0) {
        probe.key = 9;
        probe.taken = 256;
    } else if (std::strcmp(name, "display") == 0 || std::strcmp(name, "same generation") == 0) {
        probe.sample = {9, 8, 7, 0x105, 3, 0};
    }
}

template <typename Call>
void expect_order(
    const std::vector<int>& order, const Call* calls, uint32_t first, uint32_t count, const int* map
) {
    OA_CHECK(order.size() == count);
    for (uint32_t i = 0; i < count && i < order.size(); ++i) {
        OA_CHECK(order[i] == map[calls[first + i].called]);
    }
}

void check_messages() {
    const int peek_map[] = {0, 1, 2};
    for (const PeekMessageCase& item : peek_message_cases) {
        MessageProbe probe;
        load_peek(probe, item.name);
        TextHooks hooks{};
        bind_message(hooks, probe, false);
        KingdomsInputHandler handler{};
        probe.generation = item.watch_seen;
        if (item.out.buffer < 0) {
            const int32_t result = gui_peek_display_message(handler, nullptr, hooks);
            OA_CHECK(result == 0);
            OA_CHECK((item.result & 0xffu) == 0u);
            OA_CHECK(item.change_count == 0u);
            OA_CHECK(item.call_count == 0u);
            continue;
        }
        WindowMessage message{};
        paint(&message, 0xa5, sizeof message);
        const int32_t result = gui_peek_display_message(handler, &message, hooks);
        OA_CHECK(static_cast<uint32_t>(result) == item.result);
        expect_region(
            &message,
            sizeof message,
            0xa5,
            peek_message_changes,
            item.first_change,
            item.change_count,
            peek_message_message
        );
        expect_order(probe.order, peek_message_calls, item.first_call, item.call_count, peek_map);
    }
    const int pop_map[] = {0, 3, 1, 4, 2};
    for (const PopMessageCase& item : pop_message_cases) {
        MessageProbe probe;
        load_pop(probe, item.name);
        TextHooks hooks{};
        bind_message(hooks, probe, true);
        KingdomsInputHandler handler{};
        probe.generation = item.watch_seen;
        if (item.out.buffer < 0) {
            const int32_t result = gui_pop_display_message(handler, nullptr, hooks);
            OA_CHECK(result == 0);
            OA_CHECK((item.result & 0xffu) == 0u);
            OA_CHECK(item.change_count == 0u);
            OA_CHECK(item.call_count == 0u);
            continue;
        }
        WindowMessage message{};
        paint(&message, 0xa5, sizeof message);
        const int32_t result = gui_pop_display_message(handler, &message, hooks);
        OA_CHECK(static_cast<uint32_t>(result) == item.result);
        expect_region(
            &message,
            sizeof message,
            0xa5,
            pop_message_changes,
            item.first_change,
            item.change_count,
            pop_message_message
        );
        OA_CHECK(
            static_cast<uint32_t>(probe.generation) == word_after(
                                                           pop_message_changes,
                                                           item.first_change,
                                                           item.change_count,
                                                           pop_message_watch,
                                                           12,
                                                           static_cast<uint32_t>(item.watch_seen)
                                                       )
        );
        expect_order(probe.order, pop_message_calls, item.first_call, item.call_count, pop_map);
    }
}

const char* intern_input(const char* name) {
    if (std::strcmp(name, "null text") == 0) {
        return nullptr;
    }
    if (std::strcmp(name, "empty") == 0 || std::strcmp(name, "style differs") == 0 ||
        std::strcmp(name, "resolved empty") == 0) {
        return "";
    }
    if (std::strcmp(name, "resolved") == 0) {
        return "Shown";
    }
    if (std::strcmp(name, "last free") == 0) {
        return "Z";
    }
    return "Hi";
}

const char* resolve_result(void* context, const char*) {
    return static_cast<const char*>(context);
}

void check_intern() {
    for (const InternTextCase& item : intern_text_cases) {
        TextOwner owned;
        const char* incoming = "Hi";
        if (std::strcmp(item.name, "null text") == 0) {
            incoming = nullptr;
        } else if (std::strcmp(item.name, "empty") == 0) {
            incoming = "";
        } else if (
            std::strcmp(item.name, "resolved") == 0 || std::strcmp(item.name, "resolved empty") == 0
        ) {
            incoming = "id";
        } else if (std::strcmp(item.name, "last free") == 0) {
            incoming = "Z";
            for (int32_t index = 0; index < 1499; ++index) {
                owned.set_slot(index, 1, nullptr, 0);
            }
        }
        if (std::strcmp(item.name, "direct again") == 0 ||
            std::strcmp(item.name, "style differs") == 0) {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
        }
        const char* resolved = intern_input(item.name);
        TextHooks hooks{};
        arm(hooks);
        hooks.context = const_cast<char*>(resolved);
        hooks.resolve_text = resolve_result;
        const int32_t slot =
            intern_string(owned.handler, owned.spans(), incoming, item.style, hooks);
        OA_CHECK(slot == item.result);
        const uint32_t resolves = count_kind(
            intern_text_calls, item.first_call, item.call_count, intern_text_calls_resolve
        );
        OA_CHECK(
            resolves == (std::strcmp(item.name, "style differs") == 0 ||
                                 std::strcmp(item.name, "resolved") == 0 ||
                                 std::strcmp(item.name, "resolved empty") == 0
                             ? 1u
                             : 0u)
        );
        if (slot < 0) {
            continue;
        }
        const uint32_t at = 8u + static_cast<uint32_t>(slot) * 12u;
        const uint32_t before_count = std::strcmp(item.name, "direct again") == 0
                                          ? static_cast<uint32_t>(item.table_count0)
                                          : 0u;
        const uint32_t before_style =
            std::strcmp(item.name, "direct again") == 0 ? item.table_style0 : 0u;
        OA_CHECK(
            static_cast<uint32_t>(owned.counts[static_cast<std::size_t>(slot)]) ==
            word_after(
                intern_text_changes,
                item.first_change,
                item.change_count,
                intern_text_table,
                at,
                before_count
            )
        );
        OA_CHECK(
            owned.styles[static_cast<std::size_t>(slot)] == word_after(
                                                                intern_text_changes,
                                                                item.first_change,
                                                                item.change_count,
                                                                intern_text_table,
                                                                at + 8,
                                                                before_style
                                                            )
        );
        if (count_kind(
                intern_text_calls, item.first_call, item.call_count, intern_text_calls_allocate
            ) != 0u) {
            const std::string text = recorded_text(
                intern_text_changes, item.first_change, item.change_count, intern_text_heap, 0
            );
            OA_CHECK(owned.text_at(slot) != nullptr);
            OA_CHECK(
                owned.text_at(slot) != nullptr &&
                std::strcmp(owned.text_at(slot), text.c_str()) == 0
            );
        }
    }
}

void check_release() {
    for (const ReleaseTextCase& item : release_text_cases) {
        TextOwner owned;
        TextHooks hooks{};
        arm(hooks);
        const char* first = item.table_text0.buffer == release_text_stored ? "Hi" : nullptr;
        const char* last = item.table_text_last.buffer == release_text_stored ? "A" : nullptr;
        owned.set_slot(0, item.table_count0, first, item.table_style0);
        if (item.index == 1499 || last != nullptr) {
            owned.set_slot(1499, item.table_count_last, last, item.table_style_last);
        }
        release_string(owned.spans(), item.index, hooks);
        const int32_t index = item.index == 1499 ? 1499 : 0;
        if (item.index >= 0 && item.index < 1500) {
            const uint32_t at = 8u + static_cast<uint32_t>(index) * 12u;
            const uint32_t before =
                static_cast<uint32_t>(index == 1499 ? item.table_count_last : item.table_count0);
            OA_CHECK(
                static_cast<uint32_t>(owned.counts[static_cast<std::size_t>(index)]) ==
                word_after(
                    release_text_changes,
                    item.first_change,
                    item.change_count,
                    release_text_table,
                    at,
                    before
                )
            );
            const uint32_t style_before = index == 1499 ? item.table_style_last : item.table_style0;
            OA_CHECK(
                owned.styles[static_cast<std::size_t>(index)] == word_after(
                                                                     release_text_changes,
                                                                     item.first_change,
                                                                     item.change_count,
                                                                     release_text_table,
                                                                     at + 8,
                                                                     style_before
                                                                 )
            );
        } else {
            OA_CHECK(owned.counts[0] == item.table_count0);
        }
        if (count_kind(
                release_text_calls, item.first_call, item.call_count, release_text_calls_allocate
            ) != 0u) {
            OA_CHECK(owned.text_at(index) != nullptr);
            OA_CHECK(owned.text_at(index)[0] == '\0');
            for (uint32_t i = 0; i < item.call_count; ++i) {
                const ReleaseTextCall& call = release_text_calls[item.first_call + i];
                if (call.called == release_text_calls_allocate) {
                    OA_CHECK(call.arguments[0].offset == owned.last_bytes);
                }
            }
        }
    }
}

void check_apply() {
    for (const ApplyZeroCase& item : apply_zero_cases) {
        TextOwner owned;
        const char* text = std::strcmp(item.name, "empty") == 0 ? "" : "Hi";
        TextHooks hooks{};
        arm(hooks);
        hooks.context = const_cast<char*>(text);
        hooks.resolve_text = resolve_result;
        const int32_t slot = apply_with_zero(owned.handler, owned.spans(), text, hooks);
        OA_CHECK(slot == item.result);
        if (slot < 0) {
            OA_CHECK(item.call_count == 0u);
            continue;
        }
        const std::string stored = recorded_text(
            apply_zero_changes, item.first_change, item.change_count, apply_zero_heap, 0
        );
        OA_CHECK(std::strcmp(owned.text_at(slot), stored.c_str()) == 0);
        OA_CHECK(
            static_cast<uint32_t>(owned.counts[0]) ==
            word_after(
                apply_zero_changes, item.first_change, item.change_count, apply_zero_table, 8, 0
            )
        );
        OA_CHECK(owned.styles[0] == 0u);
    }
}

void check_read() {
    for (const ReadTextCase& item : read_text_cases) {
        TextOwner owned;
        owned.handler.calls = item.table_methods;
        TextHooks hooks{};
        arm(hooks);
        hooks.resolve_text = [](void*, const char* name) { return name; };
        std::string input = "1 1 A";
        if (std::strcmp(item.name, "with style") == 0) {
            input = "2 2 2 AB";
        } else if (std::strcmp(item.name, "blank") == 0) {
            input.back() = '\0';
        }
        std::istringstream stream(input + "!");
        const int32_t slot = read_string(owned.handler, owned.spans(), stream, hooks);
        OA_CHECK(slot == item.result);
        OA_CHECK(stream.get() == '!');
        if (slot < 0) {
            OA_CHECK(owned.text_at(0) == nullptr);
            continue;
        }
        const std::string text = recorded_text(
            read_text_changes, item.first_change, item.change_count, read_text_heap, 0
        );
        OA_CHECK(owned.text_at(slot) && text == owned.text_at(slot));
        OA_CHECK(
            owned.styles[0] ==
            word_after(
                read_text_changes, item.first_change, item.change_count, read_text_table, 16, 0
            )
        );
    }
    for (const char* broken : {"2 0 -1 ", "2 123 5 a", "2 7"}) {
        TextOwner owned;
        std::istringstream stream(broken);
        TextHooks hooks{};
        OA_CHECK(read_string(owned.handler, owned.spans(), stream, hooks) == -1);
        OA_CHECK(stream.fail() && owned.counts[0] == 0);
    }
}

void check_write_text() {
    for (const WriteTextCase& item : write_text_cases) {
        TextOwner owned;
        const char* stored = "";
        if (std::strcmp(item.name, "direct") == 0) {
            stored = "Hi";
        } else if (
            std::strcmp(item.name, "lookup") == 0 || std::strcmp(item.name, "lookup missing") == 0
        ) {
            stored = "id";
        } else if (std::strcmp(item.name, "last slot") == 0) {
            stored = "A";
        }
        if (item.table_count0 != 0 && item.table_text0.buffer == write_text_stored) {
            owned.set_slot(0, item.table_count0, stored, item.table_style0);
        }
        if (item.table_count_last != 0 && item.table_text_last.buffer == write_text_stored) {
            owned.set_slot(1499, item.table_count_last, stored, item.table_style_last);
        }

        struct Lookup {
            const char* stored{};
            const char* result{};
            int calls{};
        } lookup{stored};

        int finds = 0;
        std::string expected;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const auto& call = write_text_calls[item.first_call + i];
            switch (call.called) {
            case write_text_calls_write_number:
            case write_text_calls_write_length:
                expected += std::to_string(call.arguments[1].offset);
                break;
            case write_text_calls_write_fill:
                expected += static_cast<char>(call.arguments[1].offset);
                break;
            case write_text_calls_find:
                ++finds;
                lookup.result = call.result.buffer < 0 ? nullptr : "Shown";
                break;
            case write_text_calls_write_characters:
                expected += call.arguments[1].buffer == write_text_shown ? "Shown" : stored;
                break;
            }
        }
        TextHooks hooks{};
        arm(hooks);
        hooks.context = &lookup;
        hooks.find_text = [](void* context, const char* text) {
            auto& seen = *static_cast<Lookup*>(context);
            OA_CHECK(std::strcmp(text, seen.stored) == 0);
            ++seen.calls;
            return seen.result;
        };
        std::ostringstream stream;
        write_string(owned.spans(), stream, item.index, hooks);
        OA_CHECK(stream.str() == expected);
        OA_CHECK(lookup.calls == finds);
        if (std::strcmp(item.name, "dead") == 0) {
            // A saved empty slot consumes its separator and leaves the next entry intact.
            std::istringstream pair(expected + "1 1 A");
            hooks.resolve_text = [](void*, const char* name) { return name; };
            OA_CHECK(read_string(owned.handler, owned.spans(), pair, hooks) == -1);
            OA_CHECK(read_string(owned.handler, owned.spans(), pair, hooks) == 0);
            OA_CHECK(owned.text_at(0) && std::string_view(owned.text_at(0)) == "A");
        }
    }
}

void check_build_and_release() {
    const BuildTableCase& built = build_table_cases[0];
    TextOwner owned;
    TextHooks hooks{};
    arm(hooks);
    hooks.text_calls = read_text_cases[0].table_methods;
    owned.font_reference = 17;
    std::fill_n(owned.counts.begin(), 1500, 1);
    std::fill_n(owned.styles.begin(), 1500, 2u);
    auto storage = owned.spans();
    storage.counts = storage.counts.first(1500);
    storage.texts = storage.texts.first(1500);
    storage.styles = storage.styles.first(1500);
    OA_CHECK(construct(owned.handler, storage, hooks) == &owned.handler);
    OA_CHECK(owned.font_reference == 0);
    OA_CHECK(owned.held.size() == built.call_count);
    OA_CHECK(owned.last_bytes == 1u);
    OA_CHECK(
        owned.handler.calls ==
        word_after(
            build_table_changes, built.first_change, built.change_count, build_table_table, 0, 0
        )
    );
    OA_CHECK(built.call_count == 1500u);
    for (uint32_t i = 0; i < built.call_count; ++i) {
        OA_CHECK(build_table_calls[built.first_call + i].arguments[0].offset == 1);
    }
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(owned.counts[static_cast<std::size_t>(index)] == 0);
        OA_CHECK(owned.styles[static_cast<std::size_t>(index)] == 0u);
        OA_CHECK(owned.text_at(index) != nullptr && owned.text_at(index)[0] == '\0');
    }
    hooks.find_text = [](void*, const char*) {
        OA_CHECK(false);
        return "";
    };
    destroy(owned.handler, owned.spans(), hooks);
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(owned.text_at(index) == nullptr);
    }

    const ReleaseTableCase& item = release_table_cases[0];
    TextOwner mixed;
    mixed.set_slot(0, item.table_count0, "Hi", item.table_style0);
    mixed.set_slot(1, item.table_count1, "Z", item.table_style1);
    mixed.set_slot(1499, item.table_count_last, "Hi", item.table_style_last);

    struct Finds {
        int count = 0;
        int wrong = 0;
    } finds;

    TextHooks lookup{};
    arm(lookup);
    lookup.context = &finds;
    lookup.find_text = [](void* context, const char* text) {
        auto* finds = static_cast<Finds*>(context);
        finds->count += 1;
        if (std::strcmp(text, "Hi") != 0) {
            finds->wrong += 1;
        }
        return "Shown";
    };
    lookup.text_calls = read_text_cases[0].table_methods;
    lookup.base_calls = word_after(
        release_table_changes, item.first_change, item.change_count, release_table_table, 0, 0
    );
    mixed.font_reference = 23;
    destroy(mixed.handler, mixed.spans(), lookup);
    OA_CHECK(mixed.font_reference == 0);
    OA_CHECK(
        finds.count ==
        static_cast<int>(count_kind(
            release_table_calls, item.first_call, item.call_count, release_table_calls_find
        ))
    );
    OA_CHECK(finds.wrong == 0);
    OA_CHECK(
        mixed.handler.calls ==
        word_after(
            release_table_changes, item.first_change, item.change_count, release_table_table, 0, 0
        )
    );
    OA_CHECK(mixed.counts[0] == 0);
    OA_CHECK(mixed.counts[1] == 0);
    OA_CHECK(mixed.counts[1499] == 0);
    for (int32_t index = 0; index < 1500; ++index) {
        OA_CHECK(mixed.text_at(index) == nullptr);
    }
}

struct MeasureProbe {
    int32_t font = 0;
    std::string text;
    int calls = 0;
    int32_t width = 21;
    int32_t height = 9;
};

void bind_measure(TextHooks& hooks, MeasureProbe& probe) {
    hooks.context = &probe;
    hooks.measure_text = [](void* context,
                            const KingdomsFontHandler*,
                            int32_t* width,
                            int32_t* height,
                            int32_t font,
                            const char* text) {
        auto* probe = static_cast<MeasureProbe*>(context);
        probe->font = font;
        probe->text = text == nullptr ? "" : text;
        probe->calls += 1;
        if (width != nullptr) {
            *width = probe->width;
        }
        if (height != nullptr) {
            *height = probe->height;
        }
    };
}

struct DrawProbe {
    int32_t x = 0;
    int32_t y = 0;
    int32_t width = 0;
    int32_t height = 0;
    int32_t font = 0;
    uint32_t style = 0;
    std::string text;
    int calls = 0;
};

void bind_draw(TextHooks& hooks, DrawProbe& probe) {
    hooks.context = &probe;
    hooks.draw_wrapped = [](void* context,
                            const KingdomsFontHandler*,
                            int32_t x,
                            int32_t y,
                            int32_t width,
                            int32_t height,
                            const char* text,
                            uint32_t style,
                            int32_t font) {
        auto* probe = static_cast<DrawProbe*>(context);
        probe->x = x;
        probe->y = y;
        probe->width = width;
        probe->height = height;
        probe->font = font;
        probe->style = style;
        probe->text = text == nullptr ? "" : text;
        probe->calls += 1;
    };
}

const char* limited_source(const char* name) {
    if (std::strcmp(name, "zero") == 0 || std::strcmp(name, "past end") == 0) {
        return "Hi";
    }
    return "Hello";
}

void check_limited() {
    KingdomsFontHandler fonts{};
    for (const LimitWidthCase& item : limit_width_cases) {
        MeasureProbe probe;
        TextHooks hooks{};
        bind_measure(hooks, probe);
        const int32_t width = gui_insert_limited_string(
            fonts, item.font, limited_source(item.name), item.count, hooks
        );
        OA_CHECK(width == item.result);
        const std::string text = recorded_text(
            limit_width_changes, item.first_change, item.change_count, limit_width_heap, 0
        );
        OA_CHECK(probe.text == text);
        OA_CHECK(
            probe.calls ==
            static_cast<int>(count_kind(
                limit_width_calls, item.first_call, item.call_count, limit_width_calls_measure
            ))
        );
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const LimitWidthCall& call = limit_width_calls[item.first_call + i];
            if (call.called == limit_width_calls_measure) {
                OA_CHECK(probe.font == static_cast<int32_t>(call.arguments[3].offset));
            }
            if (call.called == limit_width_calls_allocate) {
                const char* source = limited_source(item.name);
                OA_CHECK(
                    std::strlen(source) + 1 == static_cast<std::size_t>(call.arguments[0].offset)
                );
            }
        }
    }
}

void check_measure_draw() {
    auto fonts = std::make_unique<KingdomsFontHandler>();
    for (const MeasureSlotCase& item : measure_slot_cases) {
        TextOwner owned;
        owned.fonts = fonts.get();
        if (item.table_text0.buffer == measure_slot_stored) {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
        } else if (item.table_count0 != 0) {
            owned.set_slot(0, item.table_count0, nullptr, item.table_style0);
        }
        if (item.table_text_last.buffer == measure_slot_stored) {
            owned.set_slot(1499, item.table_count_last, "A", item.table_style_last);
        }
        int32_t width = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t height = static_cast<int32_t>(0xa5a5a5a5u);
        MeasureProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_measure(hooks, probe);
        measure_id(owned.handler, owned.spans(), item.font, &width, &height, item.index, hooks);
        expect_region(
            &width,
            4,
            0xa5,
            measure_slot_changes,
            item.first_change,
            item.change_count,
            measure_slot_wide
        );
        expect_region(
            &height,
            4,
            0xa5,
            measure_slot_changes,
            item.first_change,
            item.change_count,
            measure_slot_high
        );
        OA_CHECK(probe.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0u) {
            OA_CHECK(
                probe.font ==
                static_cast<int32_t>(measure_slot_calls[item.first_call].arguments[3].offset)
            );
        }
    }
    for (const MeasureStoredCase& item : measure_stored_cases) {
        TextOwner owned;
        owned.fonts = fonts.get();
        if (item.table_text0.buffer == measure_stored_stored) {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
        }
        if (item.table_text_last.buffer == measure_stored_stored) {
            owned.set_slot(1499, item.table_count_last, "Z", item.table_style_last);
        }
        MeasureProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_measure(hooks, probe);
        const int32_t width =
            copy_string(owned.handler, owned.spans(), item.font, item.index, item.count, hooks);
        OA_CHECK(width == item.result);
        if (item.call_count != 0u) {
            const std::string text = recorded_text(
                measure_stored_changes, item.first_change, item.change_count, measure_stored_heap, 0
            );
            OA_CHECK(probe.text == text);
            OA_CHECK(
                probe.font ==
                static_cast<int32_t>(measure_stored_calls[item.first_call + 1].arguments[3].offset)
            );
        } else {
            OA_CHECK(probe.calls == 0);
        }
    }
    for (const MeasureCharsCase& item : measure_chars_cases) {
        TextOwner owner;
        owner.fonts = fonts.get();
        MeasureProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_measure(hooks, probe);
        const char* text = item.words.buffer < 0 ? nullptr : "Hello";
        copy_chars(owner.handler, item.font, text, item.count, hooks);
        OA_CHECK(
            probe.calls ==
            static_cast<int>(count_kind(
                measure_chars_calls, item.first_call, item.call_count, measure_chars_calls_measure
            ))
        );
        if (probe.calls != 0) {
            OA_CHECK(
                probe.text == recorded_text(
                                  measure_chars_changes,
                                  item.first_change,
                                  item.change_count,
                                  measure_chars_heap,
                                  0
                              )
            );
            OA_CHECK(
                probe.font ==
                static_cast<int32_t>(measure_chars_calls[item.first_call + 1].arguments[3].offset)
            );
        }
    }
    for (const DrawCharsCase& item : draw_chars_cases) {
        TextOwner owner;
        owner.fonts = fonts.get();
        DrawProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_draw(hooks, probe);
        const char* text = item.words.buffer < 0 ? nullptr : "Hi";
        draw_text(
            owner.handler,
            item.font,
            item.x,
            item.y,
            item.width,
            item.height,
            text,
            item.style,
            hooks
        );
        OA_CHECK(probe.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0u) {
            const DrawCharsCall& call = draw_chars_calls[item.first_call];
            OA_CHECK(probe.x == static_cast<int32_t>(call.arguments[1].offset));
            OA_CHECK(probe.y == static_cast<int32_t>(call.arguments[2].offset));
            OA_CHECK(probe.width == static_cast<int32_t>(call.arguments[3].offset));
            OA_CHECK(probe.height == static_cast<int32_t>(call.arguments[4].offset));
            OA_CHECK(probe.style == static_cast<uint32_t>(call.arguments[6].offset));
            OA_CHECK(probe.font == static_cast<int32_t>(call.arguments[7].offset));
            OA_CHECK(probe.text == "Hi");
        }
    }
    for (const MeasurePlainCase& item : measure_plain_cases) {
        TextOwner owner;
        owner.fonts = fonts.get();
        int32_t width = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t height = static_cast<int32_t>(0xa5a5a5a5u);
        MeasureProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_measure(hooks, probe);
        const char* text = item.words.buffer < 0 ? nullptr : "Hi";
        measure_text(owner.handler, item.font, &width, &height, text, hooks);
        expect_region(
            &width,
            4,
            0xa5,
            measure_plain_changes,
            item.first_change,
            item.change_count,
            measure_plain_wide
        );
        expect_region(
            &height,
            4,
            0xa5,
            measure_plain_changes,
            item.first_change,
            item.change_count,
            measure_plain_high
        );
        OA_CHECK(probe.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0u) {
            OA_CHECK(
                probe.font ==
                static_cast<int32_t>(measure_plain_calls[item.first_call].arguments[3].offset)
            );
            OA_CHECK(probe.text == "Hi");
        }
    }
    for (const DrawSlotCase& item : draw_slot_cases) {
        TextOwner owned;
        owned.fonts = fonts.get();
        if (item.table_text0.buffer == draw_slot_stored) {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
        } else if (item.table_count0 != 0) {
            owned.set_slot(0, item.table_count0, nullptr, item.table_style0);
        }
        if (item.table_text_last.buffer == draw_slot_stored) {
            owned.set_slot(1499, item.table_count_last, "Z", item.table_style_last);
        }
        DrawProbe probe;
        TextHooks hooks{};
        arm(hooks);
        bind_draw(hooks, probe);
        draw_id(
            owned.handler,
            owned.spans(),
            item.font,
            item.x,
            item.y,
            item.width,
            item.height,
            item.index,
            hooks
        );
        OA_CHECK(probe.calls == static_cast<int>(item.call_count));
        if (item.call_count != 0u) {
            const DrawSlotCall& call = draw_slot_calls[item.first_call];
            OA_CHECK(probe.x == static_cast<int32_t>(call.arguments[1].offset));
            OA_CHECK(probe.y == static_cast<int32_t>(call.arguments[2].offset));
            OA_CHECK(probe.width == static_cast<int32_t>(call.arguments[3].offset));
            OA_CHECK(probe.height == static_cast<int32_t>(call.arguments[4].offset));
            OA_CHECK(probe.style == static_cast<uint32_t>(call.arguments[6].offset));
            OA_CHECK(probe.font == static_cast<int32_t>(call.arguments[7].offset));
        }
    }
}

void check_copy_one() {
    for (const CopyOneCase& item : copy_one_cases) {
        TextOwner owned;
        const char* stored = "Hi";
        const char* shown = "Shown";
        if (std::strcmp(item.name, "lookup") == 0 ||
            std::strcmp(item.name, "lookup missing") == 0) {
            stored = "id";
        } else if (std::strcmp(item.name, "last") == 0) {
            stored = "Z";
        }
        if (item.table_text0.buffer == copy_one_stored) {
            owned.set_slot(0, item.table_count0, stored, item.table_style0);
        }
        if (item.table_text_last.buffer == copy_one_stored) {
            owned.set_slot(1499, item.table_count_last, stored, item.table_style_last);
        }
        const char* found = nullptr;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const CopyOneCall& call = copy_one_calls[item.first_call + i];
            if (call.called == copy_one_calls_find) {
                found = call.result.buffer < 0 ? nullptr : shown;
            }
        }
        TextHooks hooks{};
        arm(hooks);
        hooks.context = const_cast<char*>(found == nullptr ? "" : found);
        hooks.find_text = [](void* context, const char*) {
            const char* text = static_cast<const char*>(context);
            return text[0] == '\0' ? nullptr : text;
        };
        uint32_t style = 0xa5a5a5a5u;
        char* copy = gui_copy_indexed_string(owned.spans(), item.index, &style, hooks);
        OA_CHECK(
            style == word_after(
                         copy_one_changes,
                         item.first_change,
                         item.change_count,
                         copy_one_style,
                         0,
                         0xa5a5a5a5u
                     )
        );
        const std::string text =
            recorded_text(copy_one_changes, item.first_change, item.change_count, copy_one_heap, 0);
        OA_CHECK(copy != nullptr && std::strcmp(copy, text.c_str()) == 0);
        std::free(copy);
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const CopyOneCall& call = copy_one_calls[item.first_call + i];
            if (call.called == copy_one_calls_allocate) {
                OA_CHECK(
                    std::strlen(text.c_str()) + 1 ==
                    static_cast<std::size_t>(call.arguments[0].offset)
                );
            }
        }
    }
}

void check_replace() {
    for (const ReplaceCopiesCase& item : replace_copies_cases) {
        TextOwner owned;
        if (std::strcmp(item.name, "mixed") == 0) {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
            owned.set_slot(1, item.table_count1, "Z", item.table_style1);
            owned.set_slot(1499, item.table_count_last, "Hi", item.table_style_last);
        } else {
            owned.set_slot(0, item.table_count0, "Hi", item.table_style0);
        }
        const bool missing = std::strcmp(item.name, "lookup missing") == 0;
        TextHooks hooks{};
        arm(hooks);
        hooks.context = const_cast<char*>(missing ? "" : "Shown");
        hooks.find_text = [](void* context, const char*) {
            const char* text = static_cast<const char*>(context);
            return text[0] == '\0' ? nullptr : text;
        };
        owned.set_slot(1500, 11, "guard", 32768);
        const auto before = owned.texts;
        const auto old_size = owned.held.size();
        gui_replace_text_copies(owned.spans(), hooks);
        OA_CHECK(
            owned.held.size() - old_size == count_kind(
                                                replace_copies_calls,
                                                item.first_call,
                                                item.call_count,
                                                replace_copies_calls_allocate
                                            )
        );
        if (missing) {
            OA_CHECK(owned.texts == before);
        } else {
            OA_CHECK(owned.texts[1] != before[1]);
            OA_CHECK(std::strcmp(owned.text_at(1), "Z") == 0);
        }
        std::vector<const char*> live;
        if (owned.counts[0] != 0) {
            live.push_back(owned.text_at(0));
        }
        if (owned.counts[1] != 0) {
            live.push_back(owned.text_at(1));
        }
        if (owned.counts[1499] != 0) {
            live.push_back(owned.text_at(1499));
        }
        uint32_t allocs = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const ReplaceCopiesCall& call = replace_copies_calls[item.first_call + i];
            if (call.called == replace_copies_calls_allocate) {
                OA_CHECK(allocs < live.size());
                if (allocs < live.size()) {
                    OA_CHECK(
                        std::strlen(live[allocs]) + 1 ==
                        static_cast<std::size_t>(call.arguments[0].offset)
                    );
                }
                allocs += 1;
            }
        }
        OA_CHECK(
            allocs == count_kind(
                          replace_copies_calls,
                          item.first_call,
                          item.call_count,
                          replace_copies_calls_allocate
                      )
        );
        if (missing) {
            OA_CHECK(std::strcmp(owned.text_at(0), "Hi") == 0);
        }
    }
}

struct ImageBag {
    const KingdomsImageHandler* images = nullptr;
    const char* names[1024]{};
    const char* captions[1024]{};
};

const char* image_name_of(void* context, const KingdomsImageSlot& slot) {
    auto* bag = static_cast<ImageBag*>(context);
    const auto index = static_cast<std::size_t>(&slot - bag->images->slots);
    if (index >= static_cast<std::size_t>(1024)) {
        return nullptr;
    }
    return bag->names[index];
}

const char* image_caption_of(void* context, oa_ref32 name) {
    auto* bag = static_cast<ImageBag*>(context);
    if (name == 0 || name > static_cast<oa_ref32>(1024)) {
        return nullptr;
    }
    return bag->captions[name - 1];
}

void plant_image(
    KingdomsImageHandler& images,
    ImageBag& bag,
    int32_t index,
    const char* name,
    const char* caption,
    int32_t live,
    int32_t primary,
    int32_t secondary
) {
    KingdomsImageSlot& slot = images.slots[index];
    slot.cleared_after_name = live;
    slot.name_tag = primary;
    slot.kind_code = secondary;
    slot.name = static_cast<oa_ref32>(index + 1);
    bag.names[index] = name;
    bag.captions[index] = caption;
}

void bind_images(TextHooks& hooks, ImageBag& bag) {
    hooks.context = &bag;
    hooks.image_name = image_name_of;
    hooks.image_caption = image_caption_of;
}

void check_images() {
    OA_CHECK(image_slot_count == 1024);
    if (image_slot_count != 1024) {
        return;
    }
    // An out-of-range index must miss even when the next catalog is full.
    auto catalogs = std::make_unique<KingdomsImageHandler[]>(2);
    paint(&catalogs[1], 0xa5, sizeof catalogs[1]);
    auto* images = &catalogs[0];
    ImageBag bag;
    bag.images = images;
    for (const CopyImageCase& item : copy_image_cases) {
        paint(images, 0, sizeof *images);
        bag = {};
        bag.images = images;
        if (std::strcmp(item.name, "live") == 0) {
            plant_image(
                *images,
                bag,
                0,
                "arch",
                "keep",
                item.images_live,
                item.images_primary,
                item.images_secondary
            );
        } else if (std::strcmp(item.name, "last") == 0) {
            plant_image(
                *images,
                bag,
                1023,
                "last",
                "end",
                item.images_live_last,
                item.images_primary_last,
                item.images_secondary_last
            );
        } else if (std::strcmp(item.name, "dead") == 0) {
            plant_image(
                *images,
                bag,
                0,
                "",
                nullptr,
                item.images_live,
                item.images_primary,
                item.images_secondary
            );
        }
        char* name = nullptr;
        char* caption = nullptr;
        int32_t primary = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t secondary = static_cast<int32_t>(0xa5a5a5a5u);
        TextHooks hooks{};
        bind_images(hooks, bag);
        gui_copy_indexed_strings(*images, item.index, &name, &caption, &primary, &secondary, hooks);
        const std::string copied_name = recorded_text(
            copy_image_changes, item.first_change, item.change_count, copy_image_heap, 0
        );
        const std::string copied_caption = recorded_text(
            copy_image_changes, item.first_change, item.change_count, copy_image_heap, 32
        );
        OA_CHECK(name != nullptr && std::strcmp(name, copied_name.c_str()) == 0);
        OA_CHECK(caption != nullptr && std::strcmp(caption, copied_caption.c_str()) == 0);
        expect_region(
            &primary,
            4,
            0xa5,
            copy_image_changes,
            item.first_change,
            item.change_count,
            copy_image_primary
        );
        expect_region(
            &secondary,
            4,
            0xa5,
            copy_image_changes,
            item.first_change,
            item.change_count,
            copy_image_secondary
        );
        uint32_t allocs = 0;
        for (uint32_t i = 0; i < item.call_count; ++i) {
            const CopyImageCall& call = copy_image_calls[item.first_call + i];
            if (call.called == copy_image_calls_allocate) {
                const std::size_t length = allocs == 0 ? copied_name.size() : copied_caption.size();
                OA_CHECK(length + 1 == static_cast<std::size_t>(call.arguments[0].offset));
                allocs += 1;
            }
        }
        OA_CHECK(allocs == 2u);
        std::free(name);
        std::free(caption);
    }

    char* extra_name = nullptr;
    char* extra_caption = nullptr;
    int32_t primary = 0;
    int32_t secondary = 0;
    TextHooks hooks{};
    bind_images(hooks, bag);
    gui_copy_indexed_strings(
        *images, 1024, &extra_name, &extra_caption, &primary, &secondary, hooks
    );
    OA_CHECK(extra_name != nullptr && extra_name[0] == '\0');
    OA_CHECK(extra_caption != nullptr && extra_caption[0] == '\0');
    std::free(extra_name);
    std::free(extra_caption);
}

void check_second_hold() {
    TextOwner owned;
    TextHooks hooks{};
    arm(hooks);
    const int32_t first = intern_string(owned.handler, owned.spans(), "Hi", 32768u, hooks);
    const int32_t once = owned.counts[0];
    const int32_t second = intern_string(owned.handler, owned.spans(), "Hi", 32768u, hooks);
    OA_CHECK(first == 0);
    OA_CHECK(second == first);
    OA_CHECK(owned.counts[0] == once + 1);
    OA_CHECK(owned.last_bytes == 3u);
    OA_CHECK(std::strcmp(owned.text_at(0), "Hi") == 0);
}

void check_retain() {
    for (const auto& c : retain_string_cases) {
        TextOwner owned;
        owned.counts[0] = c.table_count0;
        owned.counts[1499] = c.table_count_last;
        auto expected = owned.counts;
        for (uint32_t i = 0; i < c.change_count; ++i) {
            const auto& change = retain_string_changes[c.first_change + i];
            const auto slot = static_cast<std::size_t>((change.offset - 8u) / 12u);
            expected[slot] = static_cast<int32_t>(
                (static_cast<uint32_t>(expected[slot]) & 0xffffff00u) | change.value
            );
        }
        retain_string(owned.spans(), c.index);
        OA_CHECK(owned.counts == expected);
    }
}

void check_release_edges() {
    TextOwner low;
    TextHooks hooks{};
    arm(hooks);
    low.counts[0] = 5;
    release_string(low.spans(), -2, hooks);
    OA_CHECK(low.counts[0] == 5);

    TextOwner high;
    high.counts[1499] = 5;
    release_string(high.spans(), 1500, hooks);
    OA_CHECK(high.counts[1499] == 5);
}

void quiet_measure(void*, const KingdomsFontHandler*, int32_t*, int32_t*, int32_t, const char*) {
}

void die_load_button() {
    KingdomsNoFocusButton button{};
    std::istringstream stream("1");
    TextHooks hooks{};
    (void)load_from_stream(button, &stream, hooks);
}

void die_write_button() {
    KingdomsNoFocusButton button{};
    std::ostringstream stream;
    TextHooks hooks{};
    (void)write_to_stream(button, stream, hooks);
}

void check_occupied_miss() {
    TextOwner owned;
    owned.set_slot(0, 1, nullptr, 0);
    TextHooks hooks{};
    arm(hooks);
    const int32_t found = intern_string(owned.handler, owned.spans(), "Yo", 32768u, hooks);
    OA_CHECK(found == 1);
    OA_CHECK(owned.text_at(1) != nullptr);
    OA_CHECK(std::strcmp(owned.text_at(1), "Yo") == 0);
    std::fill_n(owned.counts.begin(), 1500, 1);
    owned.set_slot(1499, 1, "Z", 32768u);
    OA_CHECK(intern_string(owned.handler, owned.spans(), "Z", 32768u, hooks) == 1499);
    OA_CHECK(owned.counts[1499] == 2);
    // The extra storage is free but outside the table.
    owned.counts.back() = 0;
    OA_CHECK(intern_string(owned.handler, owned.spans(), "full", 32768u, hooks) == -1);
    OA_CHECK(owned.counts.back() == 0);
    owned.counts.back() = 11;
}

void check_truncated_tail() {
    TextOwner owner;
    auto fonts = std::make_unique<KingdomsFontHandler>();
    owner.fonts = fonts.get();
    const char source[] = {'H', 'i', '\0', 'x', '\0'};
    uint8_t tail = 0xff;
    TextHooks hooks{};
    arm(hooks);
    hooks.context = &tail;
    hooks.measure_text = [](void* context,
                            const KingdomsFontHandler*,
                            int32_t* width,
                            int32_t* height,
                            int32_t,
                            const char* text) {
        *static_cast<uint8_t*>(context) = text == nullptr ? 0xff : static_cast<uint8_t>(text[3]);
        if (width != nullptr) {
            *width = 0;
        }
        if (height != nullptr) {
            *height = 0;
        }
    };
    copy_chars(owner.handler, 0, source, 4, hooks);
    OA_CHECK(tail == 0);
}

void die_image_name() {
    auto images = std::make_unique<KingdomsImageHandler>();
    char* caption = nullptr;
    int32_t primary = 0;
    int32_t secondary = 0;
    TextHooks hooks{};
    gui_copy_indexed_strings(*images, 0, nullptr, &caption, &primary, &secondary, hooks);
}

void die_image_primary() {
    auto images = std::make_unique<KingdomsImageHandler>();
    ImageBag bag;
    bag.images = images.get();
    images->slots[0].cleared_after_name = 1;
    images->slots[0].name = 1;
    bag.names[0] = "H";
    bag.captions[0] = "Cap";
    char* name = nullptr;
    char* caption = nullptr;
    int32_t secondary = 0;
    TextHooks hooks{};
    bind_images(hooks, bag);
    gui_copy_indexed_strings(*images, 0, &name, &caption, nullptr, &secondary, hooks);
}

void die_measure_plain() {
    TextOwner owner;
    int32_t width = 0;
    int32_t height = 0;
    TextHooks hooks{};
    measure_text(owner.handler, 0, &width, &height, "Hi", hooks);
}

void die_fonts() {
    TextOwner owned;
    owned.set_slot(0, 1, "Hi", 32768u);
    int32_t width = 0;
    int32_t height = 0;
    TextHooks hooks{};
    arm(hooks);
    hooks.measure_text = quiet_measure;
    measure_id(owned.handler, owned.spans(), 3, &width, &height, 0, hooks);
}

void die_draw() {
    TextOwner owner;
    TextHooks hooks{};
    draw_text(owner.handler, 0, 0, 0, 0, 0, "Hi", 0, hooks);
}

#ifndef _WIN32
void expect_end(const char* name, void (*invoke)()) {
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
        invoke();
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
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}
#endif

void check_missing_calls() {
#ifndef _WIN32
    expect_end("text storage", [] {
        TextOwner owner;
        auto slots = owner.spans();
        slots.styles = slots.styles.first(1499);
        TextHooks hooks{};
        release_string(slots, 0, hooks);
    });
    expect_end("text storage", [] {
        TextOwner owner;
        auto slots = owner.spans();
        slots.counts = slots.counts.first(1499);
        TextHooks hooks{};
        release_string(slots, 0, hooks);
    });
    expect_end("stored text", [] {
        TextOwner owner;
        owner.set_slot(0, 1, "A", 32768u);
        TextHooks hooks{};
        uint32_t style{};
        (void)gui_copy_indexed_string(owner.spans(), 0, &style, hooks);
    });
    expect_end("text storage", [] {
        TextOwner owner;
        TextHooks hooks{};
        (void)intern_string(owner.handler, owner.spans(), "A", 32768u, hooks);
    });
    expect_end("text storage", [] {
        TextOwner owner;
        owner.set_slot(0, 1, "A", 32768u);
        TextHooks hooks{};
        arm(hooks);
        hooks.forget_text = nullptr;
        release_string(owner.spans(), 0, hooks);
    });
    expect_end("font handler", [] {
        TextOwner owner;
        TextHooks hooks{};
        (void)glyph_span(owner.handler, 0, 0, hooks);
    });
    expect_end("button load", die_load_button);
    expect_end("button write", die_write_button);
    expect_end("font handler", die_fonts);
    expect_end("draw text", die_draw);
    expect_end("image copy", die_image_name);
    expect_end("image copy", die_image_primary);
    expect_end("measure text", [] {
        KingdomsFontHandler fonts{};
        TextHooks hooks{};
        (void)gui_insert_limited_string(fonts, 0, "A", 1, hooks);
    });
    expect_end("measure text", die_measure_plain);
#endif
}

} // namespace

void check_text_handler() {
    const auto capacity = static_cast<int32_t>(build_table_cases[0].call_count);
    OA_CHECK(oa::kingdoms::ui::gui::text_slot_count == capacity);
    if (oa::kingdoms::ui::gui::text_slot_count != capacity) {
        return;
    }
    check_shared_services();
    check_key();
    check_glyphs();
    check_button();
    check_stream_write();
    check_messages();
    check_build_and_release();
    check_intern();
    check_release();
    check_apply();
    check_read();
    check_write_text();
    check_limited();
    check_measure_draw();
    check_copy_one();
    check_replace();
    check_images();
    check_second_hold();
    check_occupied_miss();
    check_truncated_tail();
    check_release_edges();
    check_retain();
    check_missing_calls();
    const auto pending = oa::kingdoms::ui::gui::not_implemented_text_handler();
    OA_CHECK(pending.empty());
}
