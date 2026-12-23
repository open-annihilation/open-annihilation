// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Clipped runs, pointer samples, cursor buffers and owned surfaces.
#include "picture_cases.hpp"
#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/present/drawing/cursor.hpp"
#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <span>
#include <string_view>

namespace {
using namespace oa::kingdoms::present::core::picture_cases;

// clang-format off
// Reference cases, generated: set qrwyhhnwwz, 31 cases. Do not edit by hand.
enum SpanRowsBuffer : int8_t { span_rows_pixels, span_rows_dst, span_rows_rows, span_rows_src };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SpanRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SpanRowsCase {
    const char* name{};
    SpanRowsRef pixels_arg{};
    int32_t pitch{};
    SpanRowsRef dst_arg{};
    SpanRowsRef rows_arg{};
    SpanRowsRef src_arg{};
    int32_t dst_edges[4]{};
    uint8_t rows_data[36]{};
    int32_t src_edges[4]{};
    /// Index into span_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SpanRowsCase span_rows_cases[] = {
    {"left 0", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 10, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 8, 0}, 0, 6},
    {"left 1", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 9, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 0, 8, 0}, 6, 8},
    {"left 2", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 8, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {2, 0, 8, 0}, 14, 7},
    {"left 3", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 7, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {3, 0, 8, 0}, 21, 7},
    {"left 4", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 6, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {4, 0, 8, 0}, 28, 7},
    {"left 5", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 5, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {5, 0, 8, 0}, 35, 7},
    {"left 6", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 4, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {6, 0, 8, 0}, 42, 7},
    {"left 7", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 3, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {7, 0, 8, 0}, 49, 7},
    {"left 8", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 2, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {8, 0, 8, 0}, 56, 7},
    {"right 0", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 2, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 0, 0}, 63, 0},
    {"right 1", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 3, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 1, 0}, 63, 0},
    {"right 2", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 4, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 2, 0}, 63, 1},
    {"right 3", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 5, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 3, 0}, 64, 2},
    {"right 4", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 6, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 4, 0}, 66, 3},
    {"right 5", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 7, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 5, 0}, 69, 3},
    {"right 6", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 8, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 6, 0}, 72, 4},
    {"right 7", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 9, 1}, {10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 7, 0}, 76, 5},
    {"rows", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 10, 3}, {9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 128u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u}, {0, 1, 8, 3}, 81, 13},
    {"skip long", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 9, 1}, {128u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u}, {0, 2, 7, 2}, 94, 7},
    {"short", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 9, 2}, {1u, 0u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 7, 1}, 101, 7},
    {"zero counts", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 10, 2}, {7u, 0u, 0u, 1u, 2u, 76u, 77u, 0u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 8, 1}, 108, 8},
    {"clip and advance", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 6, 3}, {128u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u}, {1, 0, 5, 2}, 116, 16},
    {"partial initial", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 5, 1}, {9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {3, 0, 6, 0}, 132, 7},
    {"one literal", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 2, 1}, {3u, 0u, 1u, 56u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 0, 0}, 139, 1},
    {"left inside literal", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 7, 1}, {9u, 0u, 2u, 33u, 55u, 2u, 3u, 3u, 4u, 5u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 0, 6, 0}, 140, 5},
    {"trailing literal count", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 8, 2}, {2u, 0u, 2u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 6, 1}, 145, 7},
    {"adjacent rows", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 10, 2}, {3u, 0u, 1u, 69u, 10u, 2u, 3u, 31u, 32u, 33u, 1u, 3u, 42u, 43u, 44u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 8, 1}, 152, 7},
    {"last skip", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 8, 2}, {4u, 0u, 1u, 70u, 0u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 6, 1}, 159, 8},
    {"single skip left", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 5, 2}, {1u, 2u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 0, 4, 1}, 167, 5},
    {"last column", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 2, 1}, {4u, 1u, 2u, 7u, 8u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {1, 0, 1, 0}, 172, 1},
    {"adjacent literals at edge", {span_rows_pixels, 0}, 18, {span_rows_dst, 0}, {span_rows_rows, 0}, {span_rows_src, 0}, {2, 1, 4, 1}, {7u, 0u, 2u, 71u, 72u, 0u, 1u, 73u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {0, 0, 2, 0}, 173, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SpanRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SpanRowsChange span_rows_changes[] = {
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 24, 0x21},
    {span_rows_pixels, 26, 0x2a},
    {span_rows_pixels, 27, 0x2b},
    {span_rows_pixels, 28, 0x2c},
    {span_rows_pixels, 20, 0x20},
    {span_rows_pixels, 21, 0x21},
    {span_rows_pixels, 22, 0x01},
    {span_rows_pixels, 23, 0x03},
    {span_rows_pixels, 24, 0x2a},
    {span_rows_pixels, 25, 0x2b},
    {span_rows_pixels, 26, 0x2c},
    {span_rows_pixels, 27, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x01},
    {span_rows_pixels, 22, 0x03},
    {span_rows_pixels, 23, 0x2a},
    {span_rows_pixels, 24, 0x2b},
    {span_rows_pixels, 25, 0x2c},
    {span_rows_pixels, 26, 0x00},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 24, 0x21},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 24, 0x21},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 24, 0x21},
    {span_rows_pixels, 26, 0x2a},
    {span_rows_pixels, 22, 0x1f},
    {span_rows_pixels, 23, 0x20},
    {span_rows_pixels, 24, 0x21},
    {span_rows_pixels, 26, 0x2a},
    {span_rows_pixels, 27, 0x2b},
    {span_rows_pixels, 40, 0x1f},
    {span_rows_pixels, 41, 0x20},
    {span_rows_pixels, 42, 0x21},
    {span_rows_pixels, 44, 0x2a},
    {span_rows_pixels, 45, 0x2b},
    {span_rows_pixels, 46, 0x2c},
    {span_rows_pixels, 56, 0x33},
    {span_rows_pixels, 57, 0x34},
    {span_rows_pixels, 58, 0x35},
    {span_rows_pixels, 59, 0x36},
    {span_rows_pixels, 60, 0x37},
    {span_rows_pixels, 61, 0x38},
    {span_rows_pixels, 62, 0x39},
    {span_rows_pixels, 20, 0x33},
    {span_rows_pixels, 21, 0x34},
    {span_rows_pixels, 22, 0x35},
    {span_rows_pixels, 23, 0x36},
    {span_rows_pixels, 24, 0x37},
    {span_rows_pixels, 25, 0x38},
    {span_rows_pixels, 26, 0x39},
    {span_rows_pixels, 38, 0x33},
    {span_rows_pixels, 39, 0x34},
    {span_rows_pixels, 40, 0x35},
    {span_rows_pixels, 41, 0x36},
    {span_rows_pixels, 42, 0x37},
    {span_rows_pixels, 43, 0x38},
    {span_rows_pixels, 44, 0x39},
    {span_rows_pixels, 21, 0x4c},
    {span_rows_pixels, 22, 0x4d},
    {span_rows_pixels, 40, 0x1f},
    {span_rows_pixels, 41, 0x20},
    {span_rows_pixels, 42, 0x21},
    {span_rows_pixels, 44, 0x2a},
    {span_rows_pixels, 45, 0x2b},
    {span_rows_pixels, 46, 0x2c},
    {span_rows_pixels, 20, 0x20},
    {span_rows_pixels, 21, 0x21},
    {span_rows_pixels, 22, 0x01},
    {span_rows_pixels, 23, 0x03},
    {span_rows_pixels, 24, 0x2a},
    {span_rows_pixels, 38, 0x20},
    {span_rows_pixels, 39, 0x21},
    {span_rows_pixels, 40, 0x01},
    {span_rows_pixels, 41, 0x03},
    {span_rows_pixels, 42, 0x2a},
    {span_rows_pixels, 56, 0x33},
    {span_rows_pixels, 57, 0x34},
    {span_rows_pixels, 58, 0x35},
    {span_rows_pixels, 59, 0x36},
    {span_rows_pixels, 60, 0x37},
    {span_rows_pixels, 61, 0x38},
    {span_rows_pixels, 20, 0x33},
    {span_rows_pixels, 21, 0x34},
    {span_rows_pixels, 22, 0x35},
    {span_rows_pixels, 23, 0x36},
    {span_rows_pixels, 24, 0x37},
    {span_rows_pixels, 25, 0x38},
    {span_rows_pixels, 26, 0x39},
    {span_rows_pixels, 20, 0x38},
    {span_rows_pixels, 20, 0x21},
    {span_rows_pixels, 21, 0x37},
    {span_rows_pixels, 24, 0x03},
    {span_rows_pixels, 25, 0x04},
    {span_rows_pixels, 26, 0x05},
    {span_rows_pixels, 38, 0x33},
    {span_rows_pixels, 39, 0x34},
    {span_rows_pixels, 40, 0x35},
    {span_rows_pixels, 41, 0x36},
    {span_rows_pixels, 42, 0x37},
    {span_rows_pixels, 43, 0x38},
    {span_rows_pixels, 44, 0x39},
    {span_rows_pixels, 20, 0x45},
    {span_rows_pixels, 40, 0x1f},
    {span_rows_pixels, 41, 0x20},
    {span_rows_pixels, 42, 0x21},
    {span_rows_pixels, 44, 0x2a},
    {span_rows_pixels, 45, 0x2b},
    {span_rows_pixels, 46, 0x2c},
    {span_rows_pixels, 20, 0x46},
    {span_rows_pixels, 38, 0x33},
    {span_rows_pixels, 39, 0x34},
    {span_rows_pixels, 40, 0x35},
    {span_rows_pixels, 41, 0x36},
    {span_rows_pixels, 42, 0x37},
    {span_rows_pixels, 43, 0x38},
    {span_rows_pixels, 44, 0x39},
    {span_rows_pixels, 38, 0x33},
    {span_rows_pixels, 39, 0x34},
    {span_rows_pixels, 40, 0x35},
    {span_rows_pixels, 41, 0x36},
    {span_rows_pixels, 42, 0x37},
    {span_rows_pixels, 20, 0x08},
    {span_rows_pixels, 20, 0x47},
    {span_rows_pixels, 21, 0x48},
    {span_rows_pixels, 22, 0x49},
};
// End of reference cases qrwyhhnwwz.
// Reference cases, generated: set zntnjgsysg, 2 cases. Do not edit by hand.
enum WideRowsBuffer : int8_t { wide_rows_pixels, wide_rows_dst, wide_rows_rows, wide_rows_src };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WideRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WideRowsCase {
    const char* name{};
    WideRowsRef pixels_arg{};
    int32_t pitch{};
    WideRowsRef dst_arg{};
    WideRowsRef rows_arg{};
    WideRowsRef src_arg{};
    int32_t dst_edges[4]{};
    uint8_t rows_data[268]{};
    int32_t src_edges[4]{};
    /// Index into wide_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WideRowsCase wide_rows_cases[] = {
    {"wide high byte", {wide_rows_pixels, 0}, 18, {wide_rows_dst, 0}, {wide_rows_rows, 0}, {wide_rows_src, 0}, {2, 1, 5, 1}, {129u, 0u, 0u, 2u, 34u, 35u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u}, {0, 1, 3, 1}, 0, 4},
    {"wide visible", {wide_rows_pixels, 0}, 18, {wide_rows_dst, 0}, {wide_rows_rows, 0}, {wide_rows_src, 0}, {2, 1, 6, 2}, {129u, 0u, 0u, 2u, 34u, 35u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 9u, 0u, 7u, 51u, 52u, 53u, 54u, 55u, 56u, 57u}, {0, 0, 4, 1}, 4, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WideRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WideRowsChange wide_rows_changes[] = {
    {wide_rows_pixels, 20, 0x33},
    {wide_rows_pixels, 21, 0x34},
    {wide_rows_pixels, 22, 0x35},
    {wide_rows_pixels, 23, 0x36},
    {wide_rows_pixels, 20, 0x22},
    {wide_rows_pixels, 21, 0x23},
    {wide_rows_pixels, 38, 0x33},
    {wide_rows_pixels, 39, 0x34},
    {wide_rows_pixels, 40, 0x35},
    {wide_rows_pixels, 41, 0x36},
    {wide_rows_pixels, 42, 0x37},
};
// End of reference cases zntnjgsysg.
// Reference cases, generated: set vngpnrxzrs, 1 case. Do not edit by hand.
enum SaveSampleBuffer : int8_t { save_sample_display, save_sample_sample };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SaveSampleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SaveSampleCase {
    SaveSampleRef sample_arg{};
    int32_t display_sample[6]{};
    int32_t sample_words[6]{};
    SaveSampleRef current{};
    /// Index into save_sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SaveSampleCase save_sample_cases[] = {
    {{save_sample_sample, 0}, {-3, 49, 252, 257, 1000, -117}, {256, -100, 30002, 444, 5, 6}, {save_sample_display, 0}, 0, 17},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SaveSampleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SaveSampleChange save_sample_changes[] = {
    {save_sample_sample, 0, 0xfd},
    {save_sample_sample, 1, 0xff},
    {save_sample_sample, 2, 0xff},
    {save_sample_sample, 3, 0xff},
    {save_sample_sample, 4, 0x31},
    {save_sample_sample, 5, 0x00},
    {save_sample_sample, 6, 0x00},
    {save_sample_sample, 7, 0x00},
    {save_sample_sample, 8, 0xfc},
    {save_sample_sample, 9, 0x00},
    {save_sample_sample, 12, 0x01},
    {save_sample_sample, 16, 0xe8},
    {save_sample_sample, 17, 0x03},
    {save_sample_sample, 20, 0x8b},
    {save_sample_sample, 21, 0xff},
    {save_sample_sample, 22, 0xff},
    {save_sample_sample, 23, 0xff},
};
// End of reference cases vngpnrxzrs.
// Reference cases, generated: set pgtytjyqhw, 1 case. Do not edit by hand.
enum RestoreSampleBuffer : int8_t { restore_sample_display, restore_sample_sample };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RestoreSampleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RestoreSampleCase {
    RestoreSampleRef sample_arg{};
    int32_t display_sample[6]{};
    int32_t sample_words[6]{};
    RestoreSampleRef current{};
    /// Index into restore_sample_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RestoreSampleCase restore_sample_cases[] = {
    {{restore_sample_sample, 0}, {-3, 49, 252, 257, 1000, -117}, {256, -100, 30002, 444, 5, 6}, {restore_sample_display, 0}, 0, 17},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RestoreSampleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RestoreSampleChange restore_sample_changes[] = {
    {restore_sample_display, 232, 0x00},
    {restore_sample_display, 233, 0x01},
    {restore_sample_display, 234, 0x00},
    {restore_sample_display, 235, 0x00},
    {restore_sample_display, 236, 0x9c},
    {restore_sample_display, 237, 0xff},
    {restore_sample_display, 238, 0xff},
    {restore_sample_display, 239, 0xff},
    {restore_sample_display, 240, 0x32},
    {restore_sample_display, 241, 0x75},
    {restore_sample_display, 244, 0xbc},
    {restore_sample_display, 248, 0x05},
    {restore_sample_display, 249, 0x00},
    {restore_sample_display, 252, 0x06},
    {restore_sample_display, 253, 0x00},
    {restore_sample_display, 254, 0x00},
    {restore_sample_display, 255, 0x00},
};
// End of reference cases pgtytjyqhw.
// Reference cases, generated: set gmsywjwghv, 5 cases. Do not edit by hand.
enum DrawPointerBuffer : int8_t { draw_pointer_display, draw_pointer_screen, draw_pointer_back, draw_pointer_capture, draw_pointer_composed, draw_pointer_pic, draw_pointer_frame, draw_pointer_saved, draw_pointer_fresh, draw_pointer_mixed, draw_pointer_ink };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DrawPointerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DrawPointerCase {
    const char* name{};
    int32_t display_sample[6]{};
    DrawPointerRef display_active{};
    int32_t display_hide{};
    DrawPointerRef display_picture{};
    int32_t display_old[2]{};
    DrawPointerRef display_back{};
    DrawPointerRef display_capture{};
    DrawPointerRef display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    DrawPointerRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    DrawPointerRef back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    DrawPointerRef capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    DrawPointerRef composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    DrawPointerRef pic_data{};
    DrawPointerRef pic_aux{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    DrawPointerRef current{};
    /// Index into draw_pointer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DrawPointerCase draw_pointer_cases[] = {
    {"first", {3, 1, 4, 5, 6, 7}, {draw_pointer_screen, 0}, 0, {draw_pointer_pic, 0}, {1, 0}, {draw_pointer_back, 0}, {draw_pointer_capture, 0}, {draw_pointer_composed, 0}, 0, 0, {6, 5, 7}, {draw_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {draw_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {draw_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {draw_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {draw_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_pointer_display, 0}, 0, 4},
    {"thread", {3, 1, 4, 5, 6, 7}, {draw_pointer_screen, 0}, 0, {draw_pointer_pic, 0}, {1, 0}, {draw_pointer_back, 0}, {draw_pointer_capture, 0}, {draw_pointer_composed, 0}, 1, 1, {6, 5, 7}, {draw_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {draw_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {draw_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {draw_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {draw_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_pointer_display, 0}, 4, 0},
    {"nested", {3, 1, 4, 5, 6, 7}, {draw_pointer_screen, 0}, 1, {draw_pointer_pic, 0}, {1, 0}, {draw_pointer_back, 0}, {draw_pointer_capture, 0}, {draw_pointer_composed, 0}, 0, 1, {6, 5, 7}, {draw_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {draw_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {draw_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {draw_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {draw_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_pointer_display, 0}, 4, 0},
    {"visible", {1, -1, 4, 5, 6, 7}, {draw_pointer_screen, 0}, -1, {draw_pointer_pic, 0}, {1, 0}, {draw_pointer_back, 0}, {draw_pointer_capture, 0}, {draw_pointer_composed, 0}, 2, 1, {6, 5, 7}, {draw_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {draw_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {draw_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {draw_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {draw_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {draw_pointer_display, 0}, 4, 4},
    {"encoded", {3, 1, 4, 5, 6, 7}, {draw_pointer_screen, 0}, 0, {draw_pointer_pic, 0}, {1, 0}, {draw_pointer_back, 0}, {draw_pointer_capture, 0}, {draw_pointer_composed, 0}, 0, 1, {6, 5, 7}, {draw_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {draw_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {draw_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {draw_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 2u, {draw_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {5u, 0u, 3u, 101u, 102u, 103u, 5u, 0u, 3u, 104u, 105u, 106u}, {draw_pointer_display, 0}, 8, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DrawPointerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DrawPointerChange draw_pointer_changes[] = {
    {draw_pointer_frame, 16, 0x65},
    {draw_pointer_frame, 18, 0x67},
    {draw_pointer_frame, 24, 0x69},
    {draw_pointer_frame, 25, 0x6a},
    {draw_pointer_frame, 0, 0x65},
    {draw_pointer_frame, 2, 0x67},
    {draw_pointer_frame, 8, 0x69},
    {draw_pointer_frame, 9, 0x6a},
    {draw_pointer_frame, 16, 0x65},
    {draw_pointer_frame, 17, 0x66},
    {draw_pointer_frame, 18, 0x67},
    {draw_pointer_frame, 23, 0x68},
    {draw_pointer_frame, 24, 0x69},
    {draw_pointer_frame, 25, 0x6a},
};
// End of reference cases gmsywjwghv.
// Reference cases, generated: set ttjjhzwknq, 7 cases. Do not edit by hand.
enum HidePointerBuffer : int8_t { hide_pointer_display, hide_pointer_screen, hide_pointer_back, hide_pointer_capture, hide_pointer_composed, hide_pointer_pic, hide_pointer_frame, hide_pointer_saved, hide_pointer_fresh, hide_pointer_mixed, hide_pointer_ink };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct HidePointerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct HidePointerCase {
    const char* name{};
    int32_t display_sample[6]{};
    HidePointerRef display_active{};
    int32_t display_hide{};
    HidePointerRef display_picture{};
    int32_t display_old[2]{};
    HidePointerRef display_back{};
    HidePointerRef display_capture{};
    HidePointerRef display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    HidePointerRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    HidePointerRef back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    HidePointerRef capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    HidePointerRef composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    HidePointerRef pic_data{};
    HidePointerRef pic_aux{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    HidePointerRef current{};
    /// Index into hide_pointer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr HidePointerCase hide_pointer_cases[] = {
    {"first", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 0, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 0, 0, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 0, 13},
    {"offset", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 0, {hide_pointer_pic, 0}, {3, 1}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 0, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 13, 13},
    {"thread", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 0, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 1, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 26, 0},
    {"nested", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 1, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 0, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 26, 1},
    {"negative", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, -1, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 2, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 27, 4},
    {"wrap", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 2147483647, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 0, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 31, 4},
    {"other thread value", {3, 1, 4, 5, 6, 7}, {hide_pointer_screen, 0}, 0, {hide_pointer_pic, 0}, {1, 0}, {hide_pointer_back, 0}, {hide_pointer_capture, 0}, {hide_pointer_composed, 0}, 2, 1, {6, 5, 7}, {hide_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {hide_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {hide_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {hide_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {hide_pointer_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {hide_pointer_display, 0}, 35, 13},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct HidePointerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr HidePointerChange hide_pointer_changes[] = {
    {hide_pointer_display, 256, 0x01},
    {hide_pointer_frame, 7, 0x3c},
    {hide_pointer_frame, 8, 0x3d},
    {hide_pointer_frame, 9, 0x3e},
    {hide_pointer_frame, 10, 0x3f},
    {hide_pointer_frame, 14, 0x40},
    {hide_pointer_frame, 15, 0x41},
    {hide_pointer_frame, 16, 0x42},
    {hide_pointer_frame, 17, 0x43},
    {hide_pointer_frame, 21, 0x44},
    {hide_pointer_frame, 22, 0x45},
    {hide_pointer_frame, 23, 0x46},
    {hide_pointer_frame, 24, 0x47},
    {hide_pointer_display, 256, 0x01},
    {hide_pointer_frame, 16, 0x3c},
    {hide_pointer_frame, 17, 0x3d},
    {hide_pointer_frame, 18, 0x3e},
    {hide_pointer_frame, 19, 0x3f},
    {hide_pointer_frame, 23, 0x40},
    {hide_pointer_frame, 24, 0x41},
    {hide_pointer_frame, 25, 0x42},
    {hide_pointer_frame, 26, 0x43},
    {hide_pointer_frame, 30, 0x44},
    {hide_pointer_frame, 31, 0x45},
    {hide_pointer_frame, 32, 0x46},
    {hide_pointer_frame, 33, 0x47},
    {hide_pointer_display, 256, 0x02},
    {hide_pointer_display, 256, 0x00},
    {hide_pointer_display, 257, 0x00},
    {hide_pointer_display, 258, 0x00},
    {hide_pointer_display, 259, 0x00},
    {hide_pointer_display, 256, 0x00},
    {hide_pointer_display, 257, 0x00},
    {hide_pointer_display, 258, 0x00},
    {hide_pointer_display, 259, 0x80},
    {hide_pointer_display, 256, 0x01},
    {hide_pointer_frame, 7, 0x3c},
    {hide_pointer_frame, 8, 0x3d},
    {hide_pointer_frame, 9, 0x3e},
    {hide_pointer_frame, 10, 0x3f},
    {hide_pointer_frame, 14, 0x40},
    {hide_pointer_frame, 15, 0x41},
    {hide_pointer_frame, 16, 0x42},
    {hide_pointer_frame, 17, 0x43},
    {hide_pointer_frame, 21, 0x44},
    {hide_pointer_frame, 22, 0x45},
    {hide_pointer_frame, 23, 0x46},
    {hide_pointer_frame, 24, 0x47},
};
// End of reference cases ttjjhzwknq.
// Reference cases, generated: set gppmqzqmgm, 3 cases. Do not edit by hand.
enum PutBackBuffer : int8_t { put_back_display, put_back_screen, put_back_back, put_back_capture, put_back_composed, put_back_pic, put_back_frame, put_back_saved, put_back_fresh, put_back_mixed, put_back_ink };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PutBackRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PutBackCase {
    const char* name{};
    PutBackRef display_arg{};
    int32_t display_sample[6]{};
    PutBackRef display_active{};
    int32_t display_hide{};
    PutBackRef display_picture{};
    int32_t display_old[2]{};
    PutBackRef display_back{};
    PutBackRef display_capture{};
    PutBackRef display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    PutBackRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    PutBackRef back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    PutBackRef capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    PutBackRef composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    PutBackRef pic_data{};
    PutBackRef pic_aux{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    int32_t result{};
    /// Index into put_back_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into put_back_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PutBackCase put_back_cases[] = {
    {"off", {put_back_display, 0}, {3, 1, 4, 5, 6, 7}, {put_back_screen, 0}, 0, {put_back_pic, 0}, {1, 0}, {put_back_back, 0}, {put_back_capture, 0}, {put_back_composed, 0}, 0, 0, {6, 5, 7}, {put_back_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {put_back_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {put_back_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {put_back_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {put_back_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, 0, 0, 0, 0, 0},
    {"overlap", {put_back_display, 0}, {3, 1, 4, 5, 6, 7}, {put_back_screen, 0}, 0, {put_back_pic, 0}, {1, 0}, {put_back_back, 0}, {put_back_capture, 0}, {put_back_composed, 0}, 0, 1, {6, 5, 7}, {put_back_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {put_back_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {put_back_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {put_back_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {put_back_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, 1, 0, 12, 0, 2},
    {"nonzero", {put_back_display, 0}, {3, 1, 4, 5, 6, 7}, {put_back_screen, 0}, 1, {put_back_pic, 0}, {1, 0}, {put_back_back, 0}, {put_back_capture, 0}, {put_back_composed, 0}, 1, -1, {6, 5, 7}, {put_back_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {put_back_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {put_back_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {put_back_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {put_back_ink, 0}, {-1, 0}, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, 1, 12, 12, 2, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PutBackChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PutBackChange put_back_changes[] = {
    {put_back_frame, 1, 0x3c},
    {put_back_frame, 2, 0x3d},
    {put_back_frame, 3, 0x3e},
    {put_back_frame, 4, 0x3f},
    {put_back_frame, 8, 0x40},
    {put_back_frame, 9, 0x41},
    {put_back_frame, 10, 0x42},
    {put_back_frame, 11, 0x43},
    {put_back_frame, 15, 0x44},
    {put_back_frame, 16, 0x45},
    {put_back_frame, 17, 0x46},
    {put_back_frame, 18, 0x47},
    {put_back_frame, 1, 0x3c},
    {put_back_frame, 2, 0x3d},
    {put_back_frame, 3, 0x3e},
    {put_back_frame, 4, 0x3f},
    {put_back_frame, 8, 0x40},
    {put_back_frame, 9, 0x41},
    {put_back_frame, 10, 0x42},
    {put_back_frame, 11, 0x43},
    {put_back_frame, 15, 0x44},
    {put_back_frame, 16, 0x45},
    {put_back_frame, 17, 0x46},
    {put_back_frame, 18, 0x47},
};
enum PutBackCalled : uint8_t { put_back_calls_begin, put_back_calls_finish };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PutBackCall {
    PutBackCalled called{};
    uint8_t argument_count{};
    PutBackRef arguments[3]{};
    PutBackRef result{};
};
inline constexpr PutBackCall put_back_calls[] = {
    {put_back_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {put_back_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {put_back_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {put_back_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
};
// End of reference cases gppmqzqmgm.
// Reference cases, generated: set vxymkpkvvm, 6 cases. Do not edit by hand.
enum ShowPointerBuffer : int8_t { show_pointer_display, show_pointer_screen, show_pointer_back, show_pointer_capture, show_pointer_composed, show_pointer_pic, show_pointer_frame, show_pointer_saved, show_pointer_fresh, show_pointer_mixed, show_pointer_ink, show_pointer_parts, show_pointer_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ShowPointerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ShowPointerCase {
    const char* name{};
    ShowPointerRef display_arg{};
    int32_t display_sample[6]{};
    ShowPointerRef display_active{};
    int32_t display_hide{};
    ShowPointerRef display_picture{};
    int32_t display_old[2]{};
    ShowPointerRef display_back{};
    ShowPointerRef display_capture{};
    ShowPointerRef display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    ShowPointerRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    ShowPointerRef back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    ShowPointerRef capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    ShowPointerRef composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    ShowPointerRef pic_data{};
    ShowPointerRef pic_aux{};
    uint8_t pic_count{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    ShowPointerRef parts_part{};
    uint16_t child_size[2]{};
    int16_t child_origin[2]{};
    uint8_t child_key{};
    uint8_t child_encoding{};
    ShowPointerRef child_data{};
    ShowPointerRef child_aux{};
    int32_t result{};
    /// Index into show_pointer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into show_pointer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ShowPointerCase show_pointer_cases[] = {
    {"off", {show_pointer_display, 0}, {3, 1, 4, 5, 6, 7}, {show_pointer_screen, 0}, 0, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 0, 0, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {show_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 0, 0, 0, 0, 0},
    {"move", {show_pointer_display, 0}, {0, -1, 4, 5, 6, 7}, {show_pointer_screen, 0}, 2, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 1, 1, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {show_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 0, 20, 0, 3},
    {"edge", {show_pointer_display, 0}, {-4, 0, 4, 5, 6, 7}, {show_pointer_screen, 0}, 0, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 0, -1, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {4, 1}, 9u, 0u, {show_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 20, 19, 3, 3},
    {"other edge", {show_pointer_display, 0}, {5, 0, 4, 5, 6, 7}, {show_pointer_screen, 0}, 0, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 0, 1, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {-2, -3}, 9u, 0u, {show_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 39, 9, 6, 3},
    {"alternating", {show_pointer_display, 0}, {0, 0, 4, 5, 6, 7}, {show_pointer_screen, 0}, 0, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 0, 1, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 2u, {show_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {5u, 0u, 3u, 101u, 102u, 103u, 5u, 0u, 3u, 104u, 105u, 106u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 48, 19, 9, 3},
    {"composite", {show_pointer_display, 0}, {0, -1, 4, 5, 6, 7}, {show_pointer_screen, 0}, 2, {show_pointer_pic, 0}, {1, 0}, {show_pointer_back, 0}, {show_pointer_capture, 0}, {show_pointer_composed, 0}, 1, 1, {6, 5, 7}, {show_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {show_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {show_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {show_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {show_pointer_parts, 0}, {-1, 0}, 1u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {show_pointer_child, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {show_pointer_ink, 0}, {-1, 0}, 1, 67, 20, 12, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ShowPointerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ShowPointerChange show_pointer_changes[] = {
    {show_pointer_display, 232, 0x03},
    {show_pointer_display, 236, 0x01},
    {show_pointer_display, 237, 0x00},
    {show_pointer_display, 238, 0x00},
    {show_pointer_display, 239, 0x00},
    {show_pointer_display, 264, 0x02},
    {show_pointer_display, 268, 0x02},
    {show_pointer_back, 0, 0x03},
    {show_pointer_back, 4, 0x02},
    {show_pointer_back, 8, 0x03},
    {show_pointer_frame, 16, 0x65},
    {show_pointer_frame, 18, 0x67},
    {show_pointer_frame, 24, 0x69},
    {show_pointer_frame, 25, 0x6a},
    {show_pointer_saved, 0, 0x1a},
    {show_pointer_saved, 1, 0x1b},
    {show_pointer_saved, 2, 0x1c},
    {show_pointer_saved, 3, 0x21},
    {show_pointer_saved, 4, 0x22},
    {show_pointer_saved, 5, 0x23},
    {show_pointer_display, 232, 0x03},
    {show_pointer_display, 233, 0x00},
    {show_pointer_display, 234, 0x00},
    {show_pointer_display, 235, 0x00},
    {show_pointer_display, 236, 0x01},
    {show_pointer_display, 264, 0xff},
    {show_pointer_display, 265, 0xff},
    {show_pointer_display, 266, 0xff},
    {show_pointer_display, 267, 0xff},
    {show_pointer_back, 0, 0x03},
    {show_pointer_back, 4, 0x02},
    {show_pointer_back, 8, 0x03},
    {show_pointer_frame, 1, 0x67},
    {show_pointer_frame, 7, 0x69},
    {show_pointer_frame, 8, 0x6a},
    {show_pointer_saved, 1, 0x0a},
    {show_pointer_saved, 2, 0x0b},
    {show_pointer_saved, 4, 0x11},
    {show_pointer_saved, 5, 0x12},
    {show_pointer_display, 232, 0x03},
    {show_pointer_display, 236, 0x01},
    {show_pointer_display, 264, 0x05},
    {show_pointer_display, 268, 0x04},
    {show_pointer_back, 0, 0x03},
    {show_pointer_back, 4, 0x02},
    {show_pointer_back, 8, 0x03},
    {show_pointer_frame, 33, 0x65},
    {show_pointer_saved, 0, 0x2b},
    {show_pointer_display, 232, 0x03},
    {show_pointer_display, 236, 0x01},
    {show_pointer_display, 264, 0x02},
    {show_pointer_display, 268, 0x02},
    {show_pointer_back, 0, 0x03},
    {show_pointer_back, 4, 0x02},
    {show_pointer_back, 8, 0x03},
    {show_pointer_frame, 16, 0x65},
    {show_pointer_frame, 17, 0x66},
    {show_pointer_frame, 18, 0x67},
    {show_pointer_frame, 23, 0x68},
    {show_pointer_frame, 24, 0x69},
    {show_pointer_frame, 25, 0x6a},
    {show_pointer_saved, 0, 0x1a},
    {show_pointer_saved, 1, 0x1b},
    {show_pointer_saved, 2, 0x1c},
    {show_pointer_saved, 3, 0x21},
    {show_pointer_saved, 4, 0x22},
    {show_pointer_saved, 5, 0x23},
    {show_pointer_display, 232, 0x03},
    {show_pointer_display, 236, 0x01},
    {show_pointer_display, 237, 0x00},
    {show_pointer_display, 238, 0x00},
    {show_pointer_display, 239, 0x00},
    {show_pointer_display, 264, 0x02},
    {show_pointer_display, 268, 0x02},
    {show_pointer_back, 0, 0x03},
    {show_pointer_back, 4, 0x02},
    {show_pointer_back, 8, 0x03},
    {show_pointer_frame, 16, 0x65},
    {show_pointer_frame, 18, 0x67},
    {show_pointer_frame, 24, 0x69},
    {show_pointer_frame, 25, 0x6a},
    {show_pointer_saved, 0, 0x1a},
    {show_pointer_saved, 1, 0x1b},
    {show_pointer_saved, 2, 0x1c},
    {show_pointer_saved, 3, 0x21},
    {show_pointer_saved, 4, 0x22},
    {show_pointer_saved, 5, 0x23},
};
enum ShowPointerCalled : uint8_t { show_pointer_calls_begin, show_pointer_calls_position, show_pointer_calls_finish };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ShowPointerCall {
    ShowPointerCalled called{};
    uint8_t argument_count{};
    ShowPointerRef arguments[3]{};
    ShowPointerRef result{};
};
inline constexpr ShowPointerCall show_pointer_calls[] = {
    {show_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {show_pointer_calls_position, 2, {{show_pointer_display, 232}, {show_pointer_display, 236}}, {-1, 0}},
    {show_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {show_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {show_pointer_calls_position, 2, {{show_pointer_display, 232}, {show_pointer_display, 236}}, {-1, 0}},
    {show_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {show_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {show_pointer_calls_position, 2, {{show_pointer_display, 232}, {show_pointer_display, 236}}, {-1, 0}},
    {show_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {show_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {show_pointer_calls_position, 2, {{show_pointer_display, 232}, {show_pointer_display, 236}}, {-1, 0}},
    {show_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
    {show_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {show_pointer_calls_position, 2, {{show_pointer_display, 232}, {show_pointer_display, 236}}, {-1, 0}},
    {show_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-1, 0}}, {-1, 1}},
};
// End of reference cases vxymkpkvvm.
// Reference cases, generated: set pyqyvzmjjk, 6 cases. Do not edit by hand.
enum MovePointerBuffer : int8_t { move_pointer_display, move_pointer_screen, move_pointer_back, move_pointer_capture, move_pointer_composed, move_pointer_pic, move_pointer_frame, move_pointer_saved, move_pointer_fresh, move_pointer_mixed, move_pointer_ink, move_pointer_parts, move_pointer_child };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MovePointerRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MovePointerCase {
    const char* name{};
    MovePointerRef display_arg{};
    int32_t display_sample[6]{};
    MovePointerRef display_active{};
    int32_t display_hide{};
    MovePointerRef display_picture{};
    int32_t display_old[2]{};
    MovePointerRef display_back{};
    MovePointerRef display_capture{};
    MovePointerRef display_composed{};
    int32_t display_threaded{};
    int32_t display_enabled{};
    int32_t screen_dims[3]{};
    MovePointerRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    int32_t back_dims[3]{};
    MovePointerRef back_data{};
    int16_t back_origin[2]{};
    int32_t back_clip[4]{};
    int32_t capture_dims[3]{};
    MovePointerRef capture_data{};
    int16_t capture_origin[2]{};
    int32_t capture_clip[4]{};
    int32_t composed_dims[3]{};
    MovePointerRef composed_data{};
    int16_t composed_origin[2]{};
    int32_t composed_clip[4]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    MovePointerRef pic_data{};
    MovePointerRef pic_aux{};
    uint8_t pic_count{};
    uint8_t frame_pixels[35]{};
    uint8_t saved_pixels[12]{};
    uint8_t ink_pixels[12]{};
    MovePointerRef parts_part{};
    uint16_t child_size[2]{};
    int16_t child_origin[2]{};
    uint8_t child_key{};
    uint8_t child_encoding{};
    MovePointerRef child_data{};
    MovePointerRef child_aux{};
    int32_t result{};
    /// Index into move_pointer_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into move_pointer_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr MovePointerCase move_pointer_cases[] = {
    {"off", {move_pointer_display, 0}, {3, 1, 4, 5, 6, 7}, {move_pointer_screen, 0}, 0, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 0, 0, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {move_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 0, 0, 0, 0, 0},
    {"move", {move_pointer_display, 0}, {0, -1, 4, 5, 6, 7}, {move_pointer_screen, 0}, 2, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 1, 1, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {move_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 0, 52, 0, 3},
    {"edge", {move_pointer_display, 0}, {-4, 0, 4, 5, 6, 7}, {move_pointer_screen, 0}, 0, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 0, -1, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {4, 1}, 9u, 0u, {move_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 52, 49, 3, 3},
    {"other edge", {move_pointer_display, 0}, {5, 0, 4, 5, 6, 7}, {move_pointer_screen, 0}, 0, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 0, 1, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {-2, -3}, 9u, 0u, {move_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 101, 41, 6, 3},
    {"alternating", {move_pointer_display, 0}, {0, 0, 4, 5, 6, 7}, {move_pointer_screen, 0}, 0, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 0, 1, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 2u, {move_pointer_ink, 0}, {-1, 0}, 0u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {5u, 0u, 3u, 101u, 102u, 103u, 5u, 0u, 3u, 104u, 105u, 106u}, {-1, 0}, {0u, 0u}, {0, 0}, 0u, 0u, {-1, 0}, {-1, 0}, 1, 142, 51, 9, 3},
    {"composite", {move_pointer_display, 0}, {0, -1, 4, 5, 6, 7}, {move_pointer_screen, 0}, 2, {move_pointer_pic, 0}, {1, 0}, {move_pointer_back, 0}, {move_pointer_capture, 0}, {move_pointer_composed, 0}, 1, 1, {6, 5, 7}, {move_pointer_frame, 0}, {2, 1}, {0, 0, 5, 4}, {4, 3, 4}, {move_pointer_saved, 0}, {1, -1}, {0, 0, 3, 2}, {12, 1, 12}, {move_pointer_fresh, 0}, {0, 0}, {0, 0, 11, 0}, {12, 1, 12}, {move_pointer_mixed, 0}, {0, 0}, {0, 0, 11, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {move_pointer_parts, 0}, {-1, 0}, 1u, {10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u}, {60u, 61u, 62u, 63u, 64u, 65u, 66u, 67u, 68u, 69u, 70u, 71u}, {101u, 9u, 103u, 9u, 105u, 106u, 0u, 0u, 0u, 0u, 0u, 0u}, {move_pointer_child, 0}, {3u, 2u}, {1, -1}, 9u, 0u, {move_pointer_ink, 0}, {-1, 0}, 1, 193, 52, 12, 3},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct MovePointerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr MovePointerChange move_pointer_changes[] = {
    {move_pointer_display, 232, 0x03},
    {move_pointer_display, 236, 0x01},
    {move_pointer_display, 237, 0x00},
    {move_pointer_display, 238, 0x00},
    {move_pointer_display, 239, 0x00},
    {move_pointer_display, 264, 0x02},
    {move_pointer_display, 268, 0x02},
    {move_pointer_back, 0, 0x03},
    {move_pointer_back, 4, 0x02},
    {move_pointer_back, 8, 0x03},
    {move_pointer_capture, 0, 0x03},
    {move_pointer_capture, 4, 0x02},
    {move_pointer_capture, 8, 0x03},
    {move_pointer_composed, 0, 0x03},
    {move_pointer_composed, 4, 0x02},
    {move_pointer_composed, 8, 0x03},
    {move_pointer_composed, 36, 0x02},
    {move_pointer_composed, 40, 0x01},
    {move_pointer_frame, 1, 0x3c},
    {move_pointer_frame, 2, 0x3d},
    {move_pointer_frame, 3, 0x3e},
    {move_pointer_frame, 4, 0x3f},
    {move_pointer_frame, 8, 0x40},
    {move_pointer_frame, 9, 0x41},
    {move_pointer_frame, 10, 0x42},
    {move_pointer_frame, 11, 0x43},
    {move_pointer_frame, 15, 0x44},
    {move_pointer_frame, 16, 0x65},
    {move_pointer_frame, 17, 0x46},
    {move_pointer_frame, 18, 0x67},
    {move_pointer_frame, 24, 0x69},
    {move_pointer_frame, 25, 0x6a},
    {move_pointer_saved, 0, 0x45},
    {move_pointer_saved, 1, 0x46},
    {move_pointer_saved, 2, 0x47},
    {move_pointer_saved, 3, 0x21},
    {move_pointer_saved, 4, 0x22},
    {move_pointer_saved, 5, 0x23},
    {move_pointer_saved, 9, 0x65},
    {move_pointer_saved, 11, 0x67},
    {move_pointer_fresh, 0, 0x45},
    {move_pointer_fresh, 1, 0x46},
    {move_pointer_fresh, 2, 0x47},
    {move_pointer_fresh, 3, 0x21},
    {move_pointer_fresh, 4, 0x22},
    {move_pointer_fresh, 5, 0x23},
    {move_pointer_mixed, 0, 0x65},
    {move_pointer_mixed, 1, 0x46},
    {move_pointer_mixed, 2, 0x67},
    {move_pointer_mixed, 3, 0x21},
    {move_pointer_mixed, 4, 0x69},
    {move_pointer_mixed, 5, 0x6a},
    {move_pointer_display, 232, 0x03},
    {move_pointer_display, 233, 0x00},
    {move_pointer_display, 234, 0x00},
    {move_pointer_display, 235, 0x00},
    {move_pointer_display, 236, 0x01},
    {move_pointer_display, 264, 0xff},
    {move_pointer_display, 265, 0xff},
    {move_pointer_display, 266, 0xff},
    {move_pointer_display, 267, 0xff},
    {move_pointer_back, 0, 0x03},
    {move_pointer_back, 4, 0x02},
    {move_pointer_back, 8, 0x03},
    {move_pointer_capture, 0, 0x03},
    {move_pointer_capture, 4, 0x02},
    {move_pointer_capture, 8, 0x03},
    {move_pointer_composed, 0, 0x03},
    {move_pointer_composed, 4, 0x02},
    {move_pointer_composed, 8, 0x03},
    {move_pointer_composed, 36, 0x02},
    {move_pointer_composed, 40, 0x01},
    {move_pointer_frame, 1, 0x67},
    {move_pointer_frame, 2, 0x3d},
    {move_pointer_frame, 3, 0x3e},
    {move_pointer_frame, 4, 0x3f},
    {move_pointer_frame, 7, 0x69},
    {move_pointer_frame, 8, 0x6a},
    {move_pointer_frame, 9, 0x41},
    {move_pointer_frame, 10, 0x42},
    {move_pointer_frame, 11, 0x43},
    {move_pointer_frame, 15, 0x44},
    {move_pointer_frame, 16, 0x45},
    {move_pointer_frame, 17, 0x46},
    {move_pointer_frame, 18, 0x47},
    {move_pointer_saved, 0, 0xdd},
    {move_pointer_saved, 1, 0x0a},
    {move_pointer_saved, 2, 0x3c},
    {move_pointer_saved, 3, 0xdd},
    {move_pointer_saved, 4, 0x11},
    {move_pointer_saved, 5, 0x40},
    {move_pointer_fresh, 1, 0x0a},
    {move_pointer_fresh, 2, 0x3c},
    {move_pointer_fresh, 4, 0x11},
    {move_pointer_fresh, 5, 0x40},
    {move_pointer_mixed, 0, 0x65},
    {move_pointer_mixed, 1, 0x0a},
    {move_pointer_mixed, 2, 0x67},
    {move_pointer_mixed, 3, 0xdd},
    {move_pointer_mixed, 4, 0x69},
    {move_pointer_mixed, 5, 0x6a},
    {move_pointer_display, 232, 0x03},
    {move_pointer_display, 236, 0x01},
    {move_pointer_display, 264, 0x05},
    {move_pointer_display, 268, 0x04},
    {move_pointer_back, 0, 0x03},
    {move_pointer_back, 4, 0x02},
    {move_pointer_back, 8, 0x03},
    {move_pointer_capture, 0, 0x03},
    {move_pointer_capture, 4, 0x02},
    {move_pointer_capture, 8, 0x03},
    {move_pointer_composed, 0, 0x03},
    {move_pointer_composed, 4, 0x02},
    {move_pointer_composed, 8, 0x03},
    {move_pointer_composed, 36, 0x02},
    {move_pointer_composed, 40, 0x01},
    {move_pointer_frame, 1, 0x3c},
    {move_pointer_frame, 2, 0x3d},
    {move_pointer_frame, 3, 0x3e},
    {move_pointer_frame, 4, 0x3f},
    {move_pointer_frame, 8, 0x40},
    {move_pointer_frame, 9, 0x41},
    {move_pointer_frame, 10, 0x42},
    {move_pointer_frame, 11, 0x43},
    {move_pointer_frame, 15, 0x44},
    {move_pointer_frame, 16, 0x45},
    {move_pointer_frame, 17, 0x46},
    {move_pointer_frame, 18, 0x47},
    {move_pointer_frame, 33, 0x65},
    {move_pointer_saved, 0, 0x2b},
    {move_pointer_saved, 1, 0xdd},
    {move_pointer_saved, 2, 0xdd},
    {move_pointer_saved, 3, 0xdd},
    {move_pointer_saved, 4, 0xdd},
    {move_pointer_saved, 5, 0xdd},
    {move_pointer_fresh, 0, 0x2b},
    {move_pointer_mixed, 0, 0x65},
    {move_pointer_mixed, 1, 0xdd},
    {move_pointer_mixed, 2, 0x67},
    {move_pointer_mixed, 3, 0xdd},
    {move_pointer_mixed, 4, 0x69},
    {move_pointer_mixed, 5, 0x6a},
    {move_pointer_display, 232, 0x03},
    {move_pointer_display, 236, 0x01},
    {move_pointer_display, 264, 0x02},
    {move_pointer_display, 268, 0x02},
    {move_pointer_back, 0, 0x03},
    {move_pointer_back, 4, 0x02},
    {move_pointer_back, 8, 0x03},
    {move_pointer_capture, 0, 0x03},
    {move_pointer_capture, 4, 0x02},
    {move_pointer_capture, 8, 0x03},
    {move_pointer_composed, 0, 0x03},
    {move_pointer_composed, 4, 0x02},
    {move_pointer_composed, 8, 0x03},
    {move_pointer_composed, 36, 0x02},
    {move_pointer_composed, 40, 0x01},
    {move_pointer_frame, 1, 0x3c},
    {move_pointer_frame, 2, 0x3d},
    {move_pointer_frame, 3, 0x3e},
    {move_pointer_frame, 4, 0x3f},
    {move_pointer_frame, 8, 0x40},
    {move_pointer_frame, 9, 0x41},
    {move_pointer_frame, 10, 0x42},
    {move_pointer_frame, 11, 0x43},
    {move_pointer_frame, 15, 0x44},
    {move_pointer_frame, 16, 0x65},
    {move_pointer_frame, 17, 0x66},
    {move_pointer_frame, 18, 0x67},
    {move_pointer_frame, 23, 0x68},
    {move_pointer_frame, 24, 0x69},
    {move_pointer_frame, 25, 0x6a},
    {move_pointer_saved, 0, 0x45},
    {move_pointer_saved, 1, 0x46},
    {move_pointer_saved, 2, 0x47},
    {move_pointer_saved, 3, 0x21},
    {move_pointer_saved, 4, 0x22},
    {move_pointer_saved, 5, 0x23},
    {move_pointer_saved, 9, 0x65},
    {move_pointer_saved, 10, 0x66},
    {move_pointer_saved, 11, 0x67},
    {move_pointer_fresh, 0, 0x45},
    {move_pointer_fresh, 1, 0x46},
    {move_pointer_fresh, 2, 0x47},
    {move_pointer_fresh, 3, 0x21},
    {move_pointer_fresh, 4, 0x22},
    {move_pointer_fresh, 5, 0x23},
    {move_pointer_mixed, 0, 0x65},
    {move_pointer_mixed, 1, 0x66},
    {move_pointer_mixed, 2, 0x67},
    {move_pointer_mixed, 3, 0x68},
    {move_pointer_mixed, 4, 0x69},
    {move_pointer_mixed, 5, 0x6a},
    {move_pointer_display, 232, 0x03},
    {move_pointer_display, 236, 0x01},
    {move_pointer_display, 237, 0x00},
    {move_pointer_display, 238, 0x00},
    {move_pointer_display, 239, 0x00},
    {move_pointer_display, 264, 0x02},
    {move_pointer_display, 268, 0x02},
    {move_pointer_back, 0, 0x03},
    {move_pointer_back, 4, 0x02},
    {move_pointer_back, 8, 0x03},
    {move_pointer_capture, 0, 0x03},
    {move_pointer_capture, 4, 0x02},
    {move_pointer_capture, 8, 0x03},
    {move_pointer_composed, 0, 0x03},
    {move_pointer_composed, 4, 0x02},
    {move_pointer_composed, 8, 0x03},
    {move_pointer_composed, 36, 0x02},
    {move_pointer_composed, 40, 0x01},
    {move_pointer_frame, 1, 0x3c},
    {move_pointer_frame, 2, 0x3d},
    {move_pointer_frame, 3, 0x3e},
    {move_pointer_frame, 4, 0x3f},
    {move_pointer_frame, 8, 0x40},
    {move_pointer_frame, 9, 0x41},
    {move_pointer_frame, 10, 0x42},
    {move_pointer_frame, 11, 0x43},
    {move_pointer_frame, 15, 0x44},
    {move_pointer_frame, 16, 0x65},
    {move_pointer_frame, 17, 0x46},
    {move_pointer_frame, 18, 0x67},
    {move_pointer_frame, 24, 0x69},
    {move_pointer_frame, 25, 0x6a},
    {move_pointer_saved, 0, 0x45},
    {move_pointer_saved, 1, 0x46},
    {move_pointer_saved, 2, 0x47},
    {move_pointer_saved, 3, 0x21},
    {move_pointer_saved, 4, 0x22},
    {move_pointer_saved, 5, 0x23},
    {move_pointer_saved, 9, 0x65},
    {move_pointer_saved, 11, 0x67},
    {move_pointer_fresh, 0, 0x45},
    {move_pointer_fresh, 1, 0x46},
    {move_pointer_fresh, 2, 0x47},
    {move_pointer_fresh, 3, 0x21},
    {move_pointer_fresh, 4, 0x22},
    {move_pointer_fresh, 5, 0x23},
    {move_pointer_mixed, 0, 0x65},
    {move_pointer_mixed, 1, 0x46},
    {move_pointer_mixed, 2, 0x67},
    {move_pointer_mixed, 3, 0x21},
    {move_pointer_mixed, 4, 0x69},
    {move_pointer_mixed, 5, 0x6a},
};
enum MovePointerCalled : uint8_t { move_pointer_calls_begin, move_pointer_calls_position, move_pointer_calls_finish };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct MovePointerCall {
    MovePointerCalled called{};
    uint8_t argument_count{};
    MovePointerRef arguments[3]{};
    MovePointerRef result{};
};
inline constexpr MovePointerCall move_pointer_calls[] = {
    {move_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_pointer_calls_position, 2, {{move_pointer_display, 232}, {move_pointer_display, 236}}, {-1, 0}},
    {move_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {move_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_pointer_calls_position, 2, {{move_pointer_display, 232}, {move_pointer_display, 236}}, {-1, 0}},
    {move_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {move_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_pointer_calls_position, 2, {{move_pointer_display, 232}, {move_pointer_display, 236}}, {-1, 0}},
    {move_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {move_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_pointer_calls_position, 2, {{move_pointer_display, 232}, {move_pointer_display, 236}}, {-1, 0}},
    {move_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
    {move_pointer_calls_begin, 1, {{-2, 0}}, {-1, 1}},
    {move_pointer_calls_position, 2, {{move_pointer_display, 232}, {move_pointer_display, 236}}, {-1, 0}},
    {move_pointer_calls_finish, 3, {{-2, 0}, {-2, 0}, {-2, 0}}, {-1, 1}},
};
// End of reference cases pyqyvzmjjk.
// Reference cases, generated: set prwxnmkyky, 1 case. Do not edit by hand.
enum BeginUpdateBuffer : int8_t { begin_update_screen };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BeginUpdateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BeginUpdateCase {
    BeginUpdateRef screen_arg{};
    int32_t result{};
};
inline constexpr BeginUpdateCase begin_update_cases[] = {
    {{begin_update_screen, 0}, 1},
};
// End of reference cases prwxnmkyky.
// Reference cases, generated: set ystgjnmwxh, 2 cases. Do not edit by hand.
enum EndUpdateBuffer : int8_t { end_update_screen, end_update_first, end_update_second };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct EndUpdateRef {
    int8_t buffer{};
    int64_t offset{};
};
struct EndUpdateCase {
    EndUpdateRef screen_arg{};
    EndUpdateRef first_arg{};
    EndUpdateRef second_arg{};
    int32_t result{};
};
inline constexpr EndUpdateCase end_update_cases[] = {
    {{end_update_screen, 0}, {end_update_first, 0}, {end_update_second, 0}, 1},
    {{end_update_screen, 0}, {end_update_first, 0}, {-1, 0}, 1},
};
// End of reference cases ystgjnmwxh.
// Reference cases, generated: set xmmxpnnkqh, 7 cases. Do not edit by hand.
enum ReleaseSurfaceBuffer : int8_t { release_surface_surface };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReleaseSurfaceRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReleaseSurfaceCase {
    ReleaseSurfaceRef surface_arg{};
    uint32_t surface_flags{};
    int32_t surface_dims[3]{};
    ReleaseSurfaceRef surface_pixels{};
    /// Index into release_surface_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr ReleaseSurfaceCase release_surface_cases[] = {
    {{release_surface_surface, 0}, 0u, {7, 3, 7}, {release_surface_surface, 48}, 0, 0},
    {{release_surface_surface, 0}, 1u, {7, 3, 7}, {release_surface_surface, 48}, 0, 1},
    {{release_surface_surface, 0}, 2u, {7, 3, 7}, {release_surface_surface, 48}, 1, 0},
    {{release_surface_surface, 0}, 3u, {7, 3, 7}, {release_surface_surface, 48}, 1, 1},
    {{release_surface_surface, 0}, 256u, {7, 3, 7}, {release_surface_surface, 48}, 2, 0},
    {{release_surface_surface, 0}, 4294967295u, {7, 3, 7}, {release_surface_surface, 48}, 2, 1},
    {{-1, 0}, 0u, {7, 3, 7}, {release_surface_surface, 48}, 3, 0},
};
enum ReleaseSurfaceCalled : uint8_t { release_surface_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ReleaseSurfaceCall {
    ReleaseSurfaceCalled called{};
    uint8_t argument_count{};
    ReleaseSurfaceRef arguments[1]{};
    ReleaseSurfaceRef result{};
};
inline constexpr ReleaseSurfaceCall release_surface_calls[] = {
    {release_surface_calls_release, 1, {{release_surface_surface, 0}}, {-1, 0}},
    {release_surface_calls_release, 1, {{release_surface_surface, 0}}, {-1, 0}},
    {release_surface_calls_release, 1, {{release_surface_surface, 0}}, {-1, 0}},
};
// End of reference cases xmmxpnnkqh.
// Reference cases, generated: set tpzqhyyxsh, 4 cases. Do not edit by hand.
enum ReadClipBuffer : int8_t { read_clip_surface, read_clip_out };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReadClipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ReadClipCase {
    ReadClipRef surface_arg{};
    ReadClipRef out_arg{};
    int32_t surface_edges[4]{};
    ReadClipRef result{};
    /// Index into read_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ReadClipCase read_clip_cases[] = {
    {{read_clip_surface, 0}, {read_clip_out, 0}, {1, 2, 99, 33}, {read_clip_out, 0}, 0, 16},
    {{read_clip_surface, 0}, {read_clip_out, 0}, {-4, -2, -8, -10}, {read_clip_out, 0}, 16, 16},
    {{read_clip_surface, 0}, {read_clip_out, 0}, {0, 0, 0, 0}, {read_clip_out, 0}, 32, 16},
    {{read_clip_surface, 0}, {read_clip_out, 0}, {(-2147483647 - 1), 2147483647, -1, 65536}, {read_clip_out, 0}, 48, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReadClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ReadClipChange read_clip_changes[] = {
    {read_clip_out, 0, 0x01},
    {read_clip_out, 1, 0x00},
    {read_clip_out, 2, 0x00},
    {read_clip_out, 3, 0x00},
    {read_clip_out, 4, 0x02},
    {read_clip_out, 5, 0x00},
    {read_clip_out, 6, 0x00},
    {read_clip_out, 7, 0x00},
    {read_clip_out, 8, 0x63},
    {read_clip_out, 9, 0x00},
    {read_clip_out, 10, 0x00},
    {read_clip_out, 11, 0x00},
    {read_clip_out, 12, 0x21},
    {read_clip_out, 13, 0x00},
    {read_clip_out, 14, 0x00},
    {read_clip_out, 15, 0x00},
    {read_clip_out, 0, 0xfc},
    {read_clip_out, 1, 0xff},
    {read_clip_out, 2, 0xff},
    {read_clip_out, 3, 0xff},
    {read_clip_out, 4, 0xfe},
    {read_clip_out, 5, 0xff},
    {read_clip_out, 6, 0xff},
    {read_clip_out, 7, 0xff},
    {read_clip_out, 8, 0xf8},
    {read_clip_out, 9, 0xff},
    {read_clip_out, 10, 0xff},
    {read_clip_out, 11, 0xff},
    {read_clip_out, 12, 0xf6},
    {read_clip_out, 13, 0xff},
    {read_clip_out, 14, 0xff},
    {read_clip_out, 15, 0xff},
    {read_clip_out, 0, 0x00},
    {read_clip_out, 1, 0x00},
    {read_clip_out, 2, 0x00},
    {read_clip_out, 3, 0x00},
    {read_clip_out, 4, 0x00},
    {read_clip_out, 5, 0x00},
    {read_clip_out, 6, 0x00},
    {read_clip_out, 7, 0x00},
    {read_clip_out, 8, 0x00},
    {read_clip_out, 9, 0x00},
    {read_clip_out, 10, 0x00},
    {read_clip_out, 11, 0x00},
    {read_clip_out, 12, 0x00},
    {read_clip_out, 13, 0x00},
    {read_clip_out, 14, 0x00},
    {read_clip_out, 15, 0x00},
    {read_clip_out, 0, 0x00},
    {read_clip_out, 1, 0x00},
    {read_clip_out, 2, 0x00},
    {read_clip_out, 3, 0x80},
    {read_clip_out, 4, 0xff},
    {read_clip_out, 5, 0xff},
    {read_clip_out, 6, 0xff},
    {read_clip_out, 7, 0x7f},
    {read_clip_out, 8, 0xff},
    {read_clip_out, 9, 0xff},
    {read_clip_out, 10, 0xff},
    {read_clip_out, 11, 0xff},
    {read_clip_out, 12, 0x00},
    {read_clip_out, 13, 0x00},
    {read_clip_out, 14, 0x01},
    {read_clip_out, 15, 0x00},
};
// End of reference cases tpzqhyyxsh.
// Reference cases, generated: set ysvxsvrvgh, 9 cases. Do not edit by hand.
enum TreeBuffer : int8_t { tree_screen, tree_frame, tree_pic, tree_parts, tree_a, tree_b, tree_ink, tree_tint, tree_rows, tree_display, tree_alpha, tree_light, tree_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TreeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TreeCase {
    const char* name{};
    TreeRef screen_arg{};
    TreeRef pic_arg{};
    int32_t x{};
    int32_t y{};
    uint32_t leaf{};
    int32_t screen_dims[3]{};
    TreeRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    TreeRef pic_data{};
    TreeRef parts_first{};
    TreeRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    TreeRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    TreeRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    TreeRef display_active{};
    TreeRef display_alpha{};
    TreeRef display_light{};
    TreeRef display_gray{};
    int32_t display_xy[2]{};
    TreeRef display_picture{};
    TreeRef current{};
    /// Index into tree_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr TreeCase tree_cases[] = {
    {"raw", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 0, 6},
    {"rows", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {tree_rows, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 6, 8},
    {"children", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {tree_parts, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 14, 6},
    {"clipped", {tree_screen, 0}, {tree_pic, 0}, 1, 3, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {1, 3}, {tree_pic, 0}, {tree_display, 0}, 20, 2},
    {"nonzero high byte", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 256u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {tree_parts, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 22, 6},
    {"forced", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 1u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {tree_parts, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 28, 3},
    {"forced high bit", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 384u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {tree_parts, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 31, 3},
    {"alternating", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 2u, 0u, 0u, {tree_rows, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {tree_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {6u, 0u, 4u, 8u, 7u, 5u, 1u, 5u, 1u, 3u, 3u, 4u, 6u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 34, 7},
    {"alternating child", {tree_screen, 0}, {tree_pic, 0}, 3, 1, 0u, {7, 4, 8}, {tree_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {tree_parts, 0}, {tree_a, 0}, {tree_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 2u, 0u, 0u, {tree_rows, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {tree_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {6u, 0u, 4u, 8u, 7u, 5u, 1u, 5u, 1u, 3u, 3u, 4u, 6u, 0u, 0u, 0u}, {tree_screen, 0}, {tree_alpha, 0}, {tree_light, 0}, {tree_gray, 0}, {3, 1}, {tree_pic, 0}, {tree_display, 0}, 41, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TreeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TreeChange tree_changes[] = {
    {tree_frame, 10, 0x04},
    {tree_frame, 12, 0x03},
    {tree_frame, 13, 0x07},
    {tree_frame, 18, 0x06},
    {tree_frame, 19, 0x01},
    {tree_frame, 21, 0x08},
    {tree_frame, 10, 0x03},
    {tree_frame, 11, 0x04},
    {tree_frame, 12, 0x06},
    {tree_frame, 13, 0x07},
    {tree_frame, 18, 0x08},
    {tree_frame, 19, 0x08},
    {tree_frame, 20, 0x08},
    {tree_frame, 21, 0x08},
    {tree_frame, 10, 0x04},
    {tree_frame, 12, 0x03},
    {tree_frame, 13, 0x07},
    {tree_frame, 18, 0x06},
    {tree_frame, 19, 0x22},
    {tree_frame, 21, 0x60},
    {tree_frame, 26, 0x03},
    {tree_frame, 27, 0x07},
    {tree_frame, 10, 0x04},
    {tree_frame, 12, 0x03},
    {tree_frame, 13, 0x07},
    {tree_frame, 18, 0x06},
    {tree_frame, 19, 0x22},
    {tree_frame, 21, 0x60},
    {tree_frame, 10, 0x07},
    {tree_frame, 12, 0x0a},
    {tree_frame, 13, 0x08},
    {tree_frame, 10, 0x07},
    {tree_frame, 12, 0x0a},
    {tree_frame, 13, 0x08},
    {tree_frame, 10, 0x08},
    {tree_frame, 11, 0x07},
    {tree_frame, 12, 0x05},
    {tree_frame, 13, 0x01},
    {tree_frame, 19, 0x03},
    {tree_frame, 20, 0x04},
    {tree_frame, 21, 0x06},
    {tree_frame, 10, 0x08},
    {tree_frame, 11, 0x07},
    {tree_frame, 12, 0x05},
    {tree_frame, 13, 0x01},
    {tree_frame, 19, 0x30},
    {tree_frame, 20, 0x04},
    {tree_frame, 21, 0x52},
};
// End of reference cases ysvxsvrvgh.
// Reference cases, generated: set myknknpnzq, 5 cases. Do not edit by hand.
enum OpaqueBuffer : int8_t { opaque_screen, opaque_frame, opaque_pic, opaque_parts, opaque_a, opaque_b, opaque_ink, opaque_tint, opaque_rows, opaque_display, opaque_alpha, opaque_light, opaque_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OpaqueRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OpaqueCase {
    const char* name{};
    OpaqueRef screen_arg{};
    OpaqueRef pic_arg{};
    int32_t x{};
    int32_t y{};
    int32_t screen_dims[3]{};
    OpaqueRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    OpaqueRef pic_data{};
    OpaqueRef parts_first{};
    OpaqueRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    OpaqueRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    OpaqueRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    OpaqueRef display_active{};
    OpaqueRef display_alpha{};
    OpaqueRef display_light{};
    OpaqueRef display_gray{};
    int32_t display_xy[2]{};
    OpaqueRef display_picture{};
    OpaqueRef current{};
    /// Index into opaque_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OpaqueCase opaque_cases[] = {
    {"raw", {opaque_screen, 0}, {opaque_pic, 0}, 3, 1, {7, 4, 8}, {opaque_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {opaque_a, 0}, {opaque_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {opaque_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {opaque_screen, 0}, {opaque_alpha, 0}, {opaque_light, 0}, {opaque_gray, 0}, {3, 1}, {opaque_pic, 0}, {opaque_display, 0}, 0, 8},
    {"rows", {opaque_screen, 0}, {opaque_pic, 0}, 3, 1, {7, 4, 8}, {opaque_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {opaque_rows, 0}, {opaque_a, 0}, {opaque_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {opaque_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {opaque_screen, 0}, {opaque_alpha, 0}, {opaque_light, 0}, {opaque_gray, 0}, {3, 1}, {opaque_pic, 0}, {opaque_display, 0}, 8, 8},
    {"children", {opaque_screen, 0}, {opaque_pic, 0}, 3, 1, {7, 4, 8}, {opaque_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {opaque_parts, 0}, {opaque_a, 0}, {opaque_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {opaque_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {opaque_screen, 0}, {opaque_alpha, 0}, {opaque_light, 0}, {opaque_gray, 0}, {3, 1}, {opaque_pic, 0}, {opaque_display, 0}, 16, 6},
    {"clipped", {opaque_screen, 0}, {opaque_pic, 0}, 1, 3, {7, 4, 8}, {opaque_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {opaque_a, 0}, {opaque_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {opaque_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {opaque_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {opaque_screen, 0}, {opaque_alpha, 0}, {opaque_light, 0}, {opaque_gray, 0}, {1, 3}, {opaque_pic, 0}, {opaque_display, 0}, 22, 3},
    {"alternating child", {opaque_screen, 0}, {opaque_pic, 0}, 3, 1, {7, 4, 8}, {opaque_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {opaque_parts, 0}, {opaque_a, 0}, {opaque_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 2u, 0u, 0u, {opaque_rows, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {opaque_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {6u, 0u, 4u, 8u, 7u, 5u, 1u, 5u, 1u, 3u, 3u, 4u, 6u, 0u, 0u, 0u}, {opaque_screen, 0}, {opaque_alpha, 0}, {opaque_light, 0}, {opaque_gray, 0}, {3, 1}, {opaque_pic, 0}, {opaque_display, 0}, 25, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OpaqueChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OpaqueChange opaque_changes[] = {
    {opaque_frame, 10, 0x04},
    {opaque_frame, 11, 0x09},
    {opaque_frame, 12, 0x03},
    {opaque_frame, 13, 0x07},
    {opaque_frame, 18, 0x06},
    {opaque_frame, 19, 0x01},
    {opaque_frame, 20, 0x09},
    {opaque_frame, 21, 0x08},
    {opaque_frame, 10, 0x03},
    {opaque_frame, 11, 0x04},
    {opaque_frame, 12, 0x06},
    {opaque_frame, 13, 0x07},
    {opaque_frame, 18, 0x08},
    {opaque_frame, 19, 0x08},
    {opaque_frame, 20, 0x08},
    {opaque_frame, 21, 0x08},
    {opaque_frame, 10, 0x04},
    {opaque_frame, 12, 0x03},
    {opaque_frame, 13, 0x07},
    {opaque_frame, 18, 0x06},
    {opaque_frame, 19, 0x22},
    {opaque_frame, 21, 0x60},
    {opaque_frame, 25, 0x09},
    {opaque_frame, 26, 0x03},
    {opaque_frame, 27, 0x07},
    {opaque_frame, 10, 0x08},
    {opaque_frame, 11, 0x07},
    {opaque_frame, 12, 0x05},
    {opaque_frame, 13, 0x01},
    {opaque_frame, 19, 0x30},
    {opaque_frame, 20, 0x04},
    {opaque_frame, 21, 0x52},
};
// End of reference cases myknknpnzq.
// Reference cases, generated: set sstrythmsh, 6 cases. Do not edit by hand.
enum LitBuffer : int8_t { lit_screen, lit_frame, lit_pic, lit_parts, lit_a, lit_b, lit_ink, lit_tint, lit_rows, lit_display, lit_alpha, lit_light, lit_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LitRef {
    int8_t buffer{};
    int64_t offset{};
};
struct LitCase {
    const char* name{};
    LitRef screen_arg{};
    LitRef pic_arg{};
    int32_t x{};
    int32_t y{};
    int32_t level{};
    int32_t screen_dims[3]{};
    LitRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    LitRef pic_data{};
    LitRef parts_first{};
    LitRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    LitRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    LitRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    LitRef display_active{};
    LitRef display_alpha{};
    LitRef display_light{};
    LitRef display_gray{};
    int32_t display_xy[2]{};
    LitRef display_picture{};
    LitRef current{};
    /// Index into lit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr LitCase lit_cases[] = {
    {"raw", {lit_screen, 0}, {lit_pic, 0}, 3, 1, 3, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {3, 1}, {lit_pic, 0}, {lit_display, 0}, 0, 7},
    {"rows", {lit_screen, 0}, {lit_pic, 0}, 3, 1, 3, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {lit_rows, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {3, 1}, {lit_pic, 0}, {lit_display, 0}, 7, 8},
    {"children", {lit_screen, 0}, {lit_pic, 0}, 3, 1, 3, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {lit_parts, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {3, 1}, {lit_pic, 0}, {lit_display, 0}, 15, 6},
    {"clipped", {lit_screen, 0}, {lit_pic, 0}, 1, 3, 3, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {1, 3}, {lit_pic, 0}, {lit_display, 0}, 21, 2},
    {"different key", {lit_screen, 0}, {lit_pic, 0}, 3, 1, 7, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {3, 1}, {lit_pic, 0}, {lit_display, 0}, 23, 7},
    {"different ramp", {lit_screen, 0}, {lit_pic, 0}, 3, 1, 5, {7, 4, 8}, {lit_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {lit_rows, 0}, {lit_a, 0}, {lit_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {lit_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {lit_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {lit_screen, 0}, {lit_alpha, 0}, {lit_light, 0}, {lit_gray, 0}, {3, 1}, {lit_pic, 0}, {lit_display, 0}, 30, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr LitChange lit_changes[] = {
    {lit_frame, 10, 0x3f},
    {lit_frame, 11, 0xd5},
    {lit_frame, 13, 0xa5},
    {lit_frame, 18, 0xa1},
    {lit_frame, 19, 0x15},
    {lit_frame, 20, 0x02},
    {lit_frame, 21, 0xea},
    {lit_frame, 10, 0x69},
    {lit_frame, 11, 0x6e},
    {lit_frame, 12, 0x78},
    {lit_frame, 13, 0x7d},
    {lit_frame, 18, 0x82},
    {lit_frame, 19, 0x82},
    {lit_frame, 20, 0x82},
    {lit_frame, 21, 0x82},
    {lit_frame, 10, 0x4d},
    {lit_frame, 12, 0x4e},
    {lit_frame, 13, 0x89},
    {lit_frame, 18, 0x9f},
    {lit_frame, 19, 0xde},
    {lit_frame, 21, 0xca},
    {lit_frame, 25, 0x1b},
    {lit_frame, 27, 0xeb},
    {lit_frame, 10, 0x3f},
    {lit_frame, 11, 0xd5},
    {lit_frame, 12, 0x2c},
    {lit_frame, 18, 0xa1},
    {lit_frame, 19, 0x15},
    {lit_frame, 20, 0x02},
    {lit_frame, 21, 0xea},
    {lit_frame, 10, 0xa3},
    {lit_frame, 11, 0xa8},
    {lit_frame, 12, 0xb2},
    {lit_frame, 13, 0xb7},
    {lit_frame, 18, 0xbc},
    {lit_frame, 19, 0xbc},
    {lit_frame, 20, 0xbc},
    {lit_frame, 21, 0xbc},
};
// End of reference cases sstrythmsh.
// Reference cases, generated: set rkyrsmhpmn, 4 cases. Do not edit by hand.
enum BlendBuffer : int8_t { blend_screen, blend_frame, blend_pic, blend_parts, blend_a, blend_b, blend_ink, blend_tint, blend_rows, blend_display, blend_alpha, blend_light, blend_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlendRef {
    int8_t buffer{};
    int64_t offset{};
};
struct BlendCase {
    const char* name{};
    BlendRef screen_arg{};
    BlendRef pic_arg{};
    int32_t x{};
    int32_t y{};
    int32_t screen_dims[3]{};
    BlendRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    BlendRef pic_data{};
    BlendRef parts_first{};
    BlendRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    BlendRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    BlendRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    BlendRef display_active{};
    BlendRef display_alpha{};
    BlendRef display_light{};
    BlendRef display_gray{};
    int32_t display_xy[2]{};
    BlendRef display_picture{};
    BlendRef current{};
    /// Index into blend_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr BlendCase blend_cases[] = {
    {"raw", {blend_screen, 0}, {blend_pic, 0}, 3, 1, {7, 4, 8}, {blend_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {blend_a, 0}, {blend_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {blend_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {blend_screen, 0}, {blend_alpha, 0}, {blend_light, 0}, {blend_gray, 0}, {3, 1}, {blend_pic, 0}, {blend_display, 0}, 0, 6},
    {"rows", {blend_screen, 0}, {blend_pic, 0}, 3, 1, {7, 4, 8}, {blend_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {blend_rows, 0}, {blend_a, 0}, {blend_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {blend_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {blend_screen, 0}, {blend_alpha, 0}, {blend_light, 0}, {blend_gray, 0}, {3, 1}, {blend_pic, 0}, {blend_display, 0}, 6, 8},
    {"children", {blend_screen, 0}, {blend_pic, 0}, 3, 1, {7, 4, 8}, {blend_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {blend_parts, 0}, {blend_a, 0}, {blend_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {blend_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {blend_screen, 0}, {blend_alpha, 0}, {blend_light, 0}, {blend_gray, 0}, {3, 1}, {blend_pic, 0}, {blend_display, 0}, 14, 6},
    {"clipped", {blend_screen, 0}, {blend_pic, 0}, 1, 3, {7, 4, 8}, {blend_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {blend_a, 0}, {blend_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {blend_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {blend_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {blend_screen, 0}, {blend_alpha, 0}, {blend_light, 0}, {blend_gray, 0}, {1, 3}, {blend_pic, 0}, {blend_display, 0}, 20, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BlendChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr BlendChange blend_changes[] = {
    {blend_frame, 10, 0x4d},
    {blend_frame, 12, 0x4e},
    {blend_frame, 13, 0x89},
    {blend_frame, 18, 0x9f},
    {blend_frame, 19, 0x65},
    {blend_frame, 21, 0xce},
    {blend_frame, 10, 0x40},
    {blend_frame, 11, 0x54},
    {blend_frame, 12, 0x75},
    {blend_frame, 13, 0x89},
    {blend_frame, 18, 0xb9},
    {blend_frame, 19, 0xc0},
    {blend_frame, 20, 0xc7},
    {blend_frame, 21, 0xce},
    {blend_frame, 10, 0x4d},
    {blend_frame, 12, 0x4e},
    {blend_frame, 13, 0x89},
    {blend_frame, 18, 0x9f},
    {blend_frame, 19, 0xde},
    {blend_frame, 21, 0xca},
    {blend_frame, 26, 0xb0},
    {blend_frame, 27, 0xeb},
};
// End of reference cases rkyrsmhpmn.
// Reference cases, generated: set psskhyvymg, 4 cases. Do not edit by hand.
enum GrayBuffer : int8_t { gray_screen, gray_frame, gray_pic, gray_parts, gray_a, gray_b, gray_ink, gray_tint, gray_rows, gray_display, gray_alpha, gray_light, gray_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GrayRef {
    int8_t buffer{};
    int64_t offset{};
};
struct GrayCase {
    const char* name{};
    GrayRef screen_arg{};
    GrayRef pic_arg{};
    int32_t x{};
    int32_t y{};
    int32_t screen_dims[3]{};
    GrayRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    GrayRef pic_data{};
    GrayRef parts_first{};
    GrayRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    GrayRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    GrayRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    GrayRef display_active{};
    GrayRef display_alpha{};
    GrayRef display_light{};
    GrayRef display_gray{};
    int32_t display_xy[2]{};
    GrayRef display_picture{};
    GrayRef current{};
    /// Index into gray_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr GrayCase gray_cases[] = {
    {"raw", {gray_screen, 0}, {gray_pic, 0}, 3, 1, {7, 4, 8}, {gray_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {gray_a, 0}, {gray_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {gray_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {gray_screen, 0}, {gray_alpha, 0}, {gray_light, 0}, {gray_gray, 0}, {3, 1}, {gray_pic, 0}, {gray_display, 0}, 0, 6},
    {"rows", {gray_screen, 0}, {gray_pic, 0}, 3, 1, {7, 4, 8}, {gray_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {gray_rows, 0}, {gray_a, 0}, {gray_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {gray_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {gray_screen, 0}, {gray_alpha, 0}, {gray_light, 0}, {gray_gray, 0}, {3, 1}, {gray_pic, 0}, {gray_display, 0}, 6, 0},
    {"children", {gray_screen, 0}, {gray_pic, 0}, 3, 1, {7, 4, 8}, {gray_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {gray_parts, 0}, {gray_a, 0}, {gray_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {gray_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {gray_screen, 0}, {gray_alpha, 0}, {gray_light, 0}, {gray_gray, 0}, {3, 1}, {gray_pic, 0}, {gray_display, 0}, 6, 6},
    {"clipped", {gray_screen, 0}, {gray_pic, 0}, 1, 3, {7, 4, 8}, {gray_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {gray_a, 0}, {gray_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {gray_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {gray_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {gray_screen, 0}, {gray_alpha, 0}, {gray_light, 0}, {gray_gray, 0}, {1, 3}, {gray_pic, 0}, {gray_display, 0}, 12, 2},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GrayChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr GrayChange gray_changes[] = {
    {gray_frame, 10, 0x87},
    {gray_frame, 12, 0x81},
    {gray_frame, 13, 0x7e},
    {gray_frame, 18, 0x6f},
    {gray_frame, 19, 0x6c},
    {gray_frame, 21, 0x66},
    {gray_frame, 10, 0x87},
    {gray_frame, 12, 0x81},
    {gray_frame, 13, 0x7e},
    {gray_frame, 18, 0x6f},
    {gray_frame, 19, 0xbb},
    {gray_frame, 21, 0xcd},
    {gray_frame, 26, 0x57},
    {gray_frame, 27, 0x54},
};
// End of reference cases psskhyvymg.
// Reference cases, generated: set zkhqzjxwmz, 5 cases. Do not edit by hand.
enum DitherBuffer : int8_t { dither_screen, dither_frame, dither_pic, dither_parts, dither_a, dither_b, dither_ink, dither_tint, dither_rows, dither_display, dither_alpha, dither_light, dither_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DitherRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DitherCase {
    const char* name{};
    DitherRef screen_arg{};
    DitherRef pic_arg{};
    int32_t x{};
    int32_t y{};
    int32_t phase{};
    int32_t screen_dims[3]{};
    DitherRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    DitherRef pic_data{};
    DitherRef parts_first{};
    DitherRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    DitherRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    DitherRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    DitherRef display_active{};
    DitherRef display_alpha{};
    DitherRef display_light{};
    DitherRef display_gray{};
    int32_t display_xy[2]{};
    DitherRef display_picture{};
    DitherRef current{};
    /// Index into dither_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DitherCase dither_cases[] = {
    {"raw", {dither_screen, 0}, {dither_pic, 0}, 3, 1, 0, {7, 4, 8}, {dither_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {dither_a, 0}, {dither_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {dither_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {dither_screen, 0}, {dither_alpha, 0}, {dither_light, 0}, {dither_gray, 0}, {3, 1}, {dither_pic, 0}, {dither_display, 0}, 0, 2},
    {"rows", {dither_screen, 0}, {dither_pic, 0}, 3, 1, 0, {7, 4, 8}, {dither_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 1u, 0u, 0u, {dither_rows, 0}, {dither_a, 0}, {dither_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {dither_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {dither_screen, 0}, {dither_alpha, 0}, {dither_light, 0}, {dither_gray, 0}, {3, 1}, {dither_pic, 0}, {dither_display, 0}, 2, 0},
    {"children", {dither_screen, 0}, {dither_pic, 0}, 3, 1, 0, {7, 4, 8}, {dither_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {dither_parts, 0}, {dither_a, 0}, {dither_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {dither_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {dither_screen, 0}, {dither_alpha, 0}, {dither_light, 0}, {dither_gray, 0}, {3, 1}, {dither_pic, 0}, {dither_display, 0}, 2, 2},
    {"clipped", {dither_screen, 0}, {dither_pic, 0}, 1, 3, 0, {7, 4, 8}, {dither_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {dither_a, 0}, {dither_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {dither_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {dither_screen, 0}, {dither_alpha, 0}, {dither_light, 0}, {dither_gray, 0}, {1, 3}, {dither_pic, 0}, {dither_display, 0}, 4, 1},
    {"other parity", {dither_screen, 0}, {dither_pic, 0}, 3, 1, 1, {7, 4, 8}, {dither_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {dither_a, 0}, {dither_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 0u, 0u, 0u, {dither_ink, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {dither_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {5u, 0u, 12u, 3u, 4u, 6u, 7u, 2u, 0u, 14u, 8u, 0u, 0u, 0u, 0u, 0u}, {dither_screen, 0}, {dither_alpha, 0}, {dither_light, 0}, {dither_gray, 0}, {3, 1}, {dither_pic, 0}, {dither_display, 0}, 5, 4},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DitherChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DitherChange dither_changes[] = {
    {dither_frame, 13, 0x00},
    {dither_frame, 18, 0x00},
    {dither_frame, 13, 0x00},
    {dither_frame, 18, 0x00},
    {dither_frame, 27, 0x00},
    {dither_frame, 10, 0x00},
    {dither_frame, 12, 0x00},
    {dither_frame, 19, 0x00},
    {dither_frame, 21, 0x00},
};
// End of reference cases zkhqzjxwmz.
// Reference cases, generated: set vzjqpzvqqv, 1 case. Do not edit by hand.
enum CompositeCursorBuffer : int8_t { composite_cursor_screen, composite_cursor_frame, composite_cursor_pic, composite_cursor_parts, composite_cursor_a, composite_cursor_b, composite_cursor_ink, composite_cursor_tint, composite_cursor_rows, composite_cursor_display, composite_cursor_alpha, composite_cursor_light, composite_cursor_gray };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CompositeCursorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CompositeCursorCase {
    const char* name{};
    int32_t screen_dims[3]{};
    CompositeCursorRef screen_data{};
    int16_t screen_origin[2]{};
    int32_t screen_clip[4]{};
    uint8_t frame_pixels[32]{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    CompositeCursorRef pic_data{};
    CompositeCursorRef parts_first{};
    CompositeCursorRef parts_second{};
    uint8_t parts_tail[4]{};
    uint16_t a_size[2]{};
    int16_t a_origin[2]{};
    uint8_t a_key{};
    uint8_t a_encoding{};
    uint8_t a_children{};
    uint8_t a_mode{};
    CompositeCursorRef a_data{};
    uint16_t b_size[2]{};
    int16_t b_origin[2]{};
    uint8_t b_key{};
    uint8_t b_encoding{};
    uint8_t b_children{};
    uint8_t b_mode{};
    CompositeCursorRef b_data{};
    uint8_t ink_pixels[8]{};
    uint8_t tint_pixels[3]{};
    uint8_t rows_pixels[16]{};
    CompositeCursorRef display_active{};
    CompositeCursorRef display_alpha{};
    CompositeCursorRef display_light{};
    CompositeCursorRef display_gray{};
    int32_t display_xy[2]{};
    CompositeCursorRef display_picture{};
    CompositeCursorRef current{};
    /// Index into composite_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CompositeCursorCase composite_cursor_cases[] = {
    {"keyed and blended children", {7, 4, 8}, {composite_cursor_frame, 0}, {0, 0}, {1, 1, 6, 3}, {30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u, 41u, 42u, 43u, 44u, 45u, 46u, 47u, 48u, 49u, 50u, 51u, 52u, 53u, 54u, 55u, 56u, 57u, 58u, 59u, 60u, 61u}, {4u, 3u}, {1, 2}, 9u, 0u, 2u, 0u, {composite_cursor_parts, 0}, {composite_cursor_a, 0}, {composite_cursor_b, 0}, {7u, 9u, 10u, 8u}, {4u, 2u}, {1, 0}, 9u, 2u, 0u, 0u, {composite_cursor_rows, 0}, {3u, 1u}, {0, -1}, 5u, 0u, 0u, 2u, {composite_cursor_tint, 0}, {4u, 9u, 3u, 7u, 6u, 1u, 9u, 8u}, {2u, 5u, 3u}, {6u, 0u, 4u, 8u, 7u, 5u, 1u, 5u, 1u, 3u, 3u, 4u, 6u, 0u, 0u, 0u}, {composite_cursor_screen, 0}, {composite_cursor_alpha, 0}, {composite_cursor_light, 0}, {composite_cursor_gray, 0}, {3, 1}, {composite_cursor_pic, 0}, {composite_cursor_display, 0}, 0, 7},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CompositeCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CompositeCursorChange composite_cursor_changes[] = {
    {composite_cursor_frame, 10, 0x08},
    {composite_cursor_frame, 11, 0x07},
    {composite_cursor_frame, 12, 0x05},
    {composite_cursor_frame, 13, 0x01},
    {composite_cursor_frame, 19, 0x30},
    {composite_cursor_frame, 20, 0x04},
    {composite_cursor_frame, 21, 0x52},
};
// End of reference cases vzjqpzvqqv.
// Reference cases, generated: set nykzmkhgqy, 3 cases. Do not edit by hand.
enum TrimBuffer : int8_t { trim_src, trim_dst, trim_clip };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TrimRef {
    int8_t buffer{};
    int64_t offset{};
};
struct TrimCase {
    TrimRef src_arg{};
    TrimRef dst_arg{};
    TrimRef clip_arg{};
    int32_t src_edges[4]{};
    int32_t dst_edges[4]{};
    int32_t clip_edges[4]{};
    /// Index into trim_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr TrimCase trim_cases[] = {
    {{trim_src, 0}, {trim_dst, 0}, {trim_clip, 0}, {1, 2, 9, 12}, {-3, -4, 5, 6}, {0, 0, 4, 4}, 0, 14},
    {{trim_src, 0}, {trim_dst, 0}, {trim_clip, 0}, {1, 2, 9, 12}, {-3, -4, 5, 6}, {9, 8, 17, 22}, 14, 10},
    {{trim_src, 0}, {trim_dst, 0}, {trim_clip, 0}, {1, 2, 9, 12}, {-3, -4, 5, 6}, {-5, -6, 7, 8}, 24, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TrimChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr TrimChange trim_changes[] = {
    {trim_src, 0, 0x04},
    {trim_src, 4, 0x06},
    {trim_src, 8, 0x08},
    {trim_src, 12, 0x0a},
    {trim_dst, 0, 0x00},
    {trim_dst, 1, 0x00},
    {trim_dst, 2, 0x00},
    {trim_dst, 3, 0x00},
    {trim_dst, 4, 0x00},
    {trim_dst, 5, 0x00},
    {trim_dst, 6, 0x00},
    {trim_dst, 7, 0x00},
    {trim_dst, 8, 0x04},
    {trim_dst, 12, 0x04},
    {trim_src, 0, 0x0d},
    {trim_src, 4, 0x0e},
    {trim_dst, 0, 0x09},
    {trim_dst, 1, 0x00},
    {trim_dst, 2, 0x00},
    {trim_dst, 3, 0x00},
    {trim_dst, 4, 0x08},
    {trim_dst, 5, 0x00},
    {trim_dst, 6, 0x00},
    {trim_dst, 7, 0x00},
};
// End of reference cases nykzmkhgqy.
// Reference cases, generated: set yjvjkmhyrg, 2 cases. Do not edit by hand.
enum CopyBoxBuffer : int8_t { copy_box_dst, copy_box_src, copy_box_box, copy_box_pos, copy_box_input, copy_box_output };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CopyBoxRef {
    int8_t buffer{};
    int64_t offset{};
};
struct CopyBoxCase {
    CopyBoxRef dst_arg{};
    CopyBoxRef src_arg{};
    CopyBoxRef box_arg{};
    CopyBoxRef pos_arg{};
    int32_t dst_dims[3]{};
    CopyBoxRef dst_data{};
    int16_t dst_origin[2]{};
    int32_t dst_clip[4]{};
    int32_t src_dims[3]{};
    CopyBoxRef src_data{};
    int16_t src_origin[2]{};
    int32_t src_clip[4]{};
    int32_t box_edges[4]{};
    int32_t pos_edges[4]{};
    uint8_t input_pixels[21]{};
    /// Index into copy_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr CopyBoxCase copy_box_cases[] = {
    {{copy_box_dst, 0}, {copy_box_src, 0}, {copy_box_box, 0}, {copy_box_pos, 0}, {7, 4, 8}, {copy_box_output, 0}, {0, 0}, {1, 1, 6, 3}, {6, 3, 7}, {copy_box_input, 0}, {0, 0}, {1, 1, 5, 2}, {1, 1, 4, 2}, {2, 0, 0, 0}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 0, 8},
    {{copy_box_dst, 0}, {copy_box_src, 0}, {copy_box_box, 0}, {copy_box_pos, 0}, {7, 4, 8}, {copy_box_output, 0}, {0, 0}, {1, 1, 6, 3}, {6, 3, 7}, {copy_box_input, 0}, {0, 0}, {1, 1, 5, 2}, {0, 0, 2, 1}, {3, 1, 1, 2}, {20u, 21u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 30u, 31u, 32u, 33u, 34u, 35u, 36u, 37u, 38u, 39u, 40u}, 8, 6},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CopyBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr CopyBoxChange copy_box_changes[] = {
    {copy_box_output, 2, 0x1c},
    {copy_box_output, 3, 0x1d},
    {copy_box_output, 4, 0x1e},
    {copy_box_output, 5, 0x1f},
    {copy_box_output, 10, 0x23},
    {copy_box_output, 11, 0x24},
    {copy_box_output, 12, 0x25},
    {copy_box_output, 13, 0x26},
    {copy_box_output, 11, 0x14},
    {copy_box_output, 12, 0x15},
    {copy_box_output, 13, 0x16},
    {copy_box_output, 19, 0x1b},
    {copy_box_output, 20, 0x1c},
    {copy_box_output, 21, 0x1d},
};
// End of reference cases yjvjkmhyrg.
// Reference cases, generated: set gvrzkpnxmp, 1 case. Do not edit by hand.
enum ViewBuffer : int8_t { view_target, view_pic, view_ink };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ViewRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ViewCase {
    ViewRef target_arg{};
    ViewRef pic_arg{};
    uint16_t pic_size[2]{};
    int16_t pic_origin[2]{};
    uint8_t pic_key{};
    uint8_t pic_encoding{};
    uint8_t pic_children{};
    uint8_t pic_mode{};
    ViewRef pic_data{};
    /// Index into view_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ViewCase view_cases[] = {
    {{view_target, 0}, {view_pic, 0}, {4u, 2u}, {-3, 2}, 9u, 0u, 0u, 0u, {view_ink, 0}, 0, 45},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ViewChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ViewChange view_changes[] = {
    {view_target, 0, 0x04},
    {view_target, 1, 0x00},
    {view_target, 2, 0x00},
    {view_target, 3, 0x00},
    {view_target, 4, 0x02},
    {view_target, 5, 0x00},
    {view_target, 6, 0x00},
    {view_target, 7, 0x00},
    {view_target, 8, 0x04},
    {view_target, 9, 0x00},
    {view_target, 10, 0x00},
    {view_target, 11, 0x00},
    {view_target, 12, 0x00},
    {view_target, 13, 0x12},
    {view_target, 14, 0x00},
    {view_target, 15, 0x38},
    {view_target, 16, 0x10},
    {view_target, 17, 0x27},
    {view_target, 18, 0x00},
    {view_target, 19, 0x00},
    {view_target, 20, 0xff},
    {view_target, 21, 0xff},
    {view_target, 22, 0xff},
    {view_target, 23, 0xff},
    {view_target, 24, 0xfd},
    {view_target, 25, 0xff},
    {view_target, 26, 0x02},
    {view_target, 27, 0x00},
    {view_target, 28, 0x00},
    {view_target, 29, 0x00},
    {view_target, 30, 0x00},
    {view_target, 31, 0x00},
    {view_target, 32, 0x00},
    {view_target, 33, 0x00},
    {view_target, 34, 0x00},
    {view_target, 35, 0x00},
    {view_target, 36, 0x03},
    {view_target, 37, 0x00},
    {view_target, 38, 0x00},
    {view_target, 39, 0x00},
    {view_target, 40, 0x01},
    {view_target, 41, 0x00},
    {view_target, 42, 0x00},
    {view_target, 43, 0x00},
    {view_target, 44, 0xfd},
};
// End of reference cases gvrzkpnxmp.
// Reference cases, generated: set gwxkyjwygq, 1 case. Do not edit by hand.
enum DescribeBuffer : int8_t { describe_target, describe_plane };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct DescribeRef {
    int8_t buffer{};
    int64_t offset{};
};
struct DescribeCase {
    DescribeRef target_arg{};
    int32_t width{};
    int32_t height{};
    int32_t pitch{};
    DescribeRef plane_arg{};
    /// Index into describe_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr DescribeCase describe_cases[] = {
    {{describe_target, 0}, 6, 4, 9, {describe_plane, 0}, 0, 45},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct DescribeChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr DescribeChange describe_changes[] = {
    {describe_target, 0, 0x06},
    {describe_target, 1, 0x00},
    {describe_target, 2, 0x00},
    {describe_target, 3, 0x00},
    {describe_target, 4, 0x04},
    {describe_target, 5, 0x00},
    {describe_target, 6, 0x00},
    {describe_target, 7, 0x00},
    {describe_target, 8, 0x09},
    {describe_target, 9, 0x00},
    {describe_target, 10, 0x00},
    {describe_target, 11, 0x00},
    {describe_target, 12, 0x00},
    {describe_target, 13, 0x11},
    {describe_target, 14, 0x00},
    {describe_target, 15, 0x38},
    {describe_target, 16, 0x10},
    {describe_target, 17, 0x27},
    {describe_target, 18, 0x00},
    {describe_target, 19, 0x00},
    {describe_target, 20, 0xff},
    {describe_target, 21, 0xff},
    {describe_target, 22, 0xff},
    {describe_target, 23, 0xff},
    {describe_target, 24, 0x00},
    {describe_target, 25, 0x00},
    {describe_target, 26, 0x00},
    {describe_target, 27, 0x00},
    {describe_target, 28, 0x00},
    {describe_target, 29, 0x00},
    {describe_target, 30, 0x00},
    {describe_target, 31, 0x00},
    {describe_target, 32, 0x00},
    {describe_target, 33, 0x00},
    {describe_target, 34, 0x00},
    {describe_target, 35, 0x00},
    {describe_target, 36, 0x05},
    {describe_target, 37, 0x00},
    {describe_target, 38, 0x00},
    {describe_target, 39, 0x00},
    {describe_target, 40, 0x03},
    {describe_target, 41, 0x00},
    {describe_target, 42, 0x00},
    {describe_target, 43, 0x00},
    {describe_target, 44, 0xfd},
};
// End of reference cases gwxkyjwygq.
// Reference cases, generated: set kxwymttqqv, 2 cases. Do not edit by hand.
enum ResetBuffer : int8_t { reset_target };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ResetRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ResetCase {
    ResetRef target_arg{};
    int32_t target_dims[2]{};
    /// Index into reset_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ResetCase reset_cases[] = {
    {{reset_target, 0}, {7, 5}, 0, 16},
    {{reset_target, 0}, {0, 0}, 16, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ResetChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ResetChange reset_changes[] = {
    {reset_target, 28, 0x00},
    {reset_target, 29, 0x00},
    {reset_target, 30, 0x00},
    {reset_target, 31, 0x00},
    {reset_target, 32, 0x00},
    {reset_target, 33, 0x00},
    {reset_target, 34, 0x00},
    {reset_target, 35, 0x00},
    {reset_target, 36, 0x06},
    {reset_target, 37, 0x00},
    {reset_target, 38, 0x00},
    {reset_target, 39, 0x00},
    {reset_target, 40, 0x04},
    {reset_target, 41, 0x00},
    {reset_target, 42, 0x00},
    {reset_target, 43, 0x00},
    {reset_target, 28, 0x00},
    {reset_target, 29, 0x00},
    {reset_target, 30, 0x00},
    {reset_target, 31, 0x00},
    {reset_target, 32, 0x00},
    {reset_target, 33, 0x00},
    {reset_target, 34, 0x00},
    {reset_target, 35, 0x00},
    {reset_target, 36, 0xff},
    {reset_target, 37, 0xff},
    {reset_target, 38, 0xff},
    {reset_target, 39, 0xff},
    {reset_target, 40, 0xff},
    {reset_target, 41, 0xff},
    {reset_target, 42, 0xff},
    {reset_target, 43, 0xff},
};
// End of reference cases kxwymttqqv.
// Reference cases, generated: set vnmptnpjwq, 1 case. Do not edit by hand.
enum WriteClipBuffer : int8_t { write_clip_target };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct WriteClipRef {
    int8_t buffer{};
    int64_t offset{};
};
struct WriteClipCase {
    WriteClipRef target_arg{};
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    /// Index into write_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr WriteClipCase write_clip_cases[] = {
    {{write_clip_target, 0}, -3, 1, 18, -2, 0, 16},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct WriteClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr WriteClipChange write_clip_changes[] = {
    {write_clip_target, 28, 0xfd},
    {write_clip_target, 29, 0xff},
    {write_clip_target, 30, 0xff},
    {write_clip_target, 31, 0xff},
    {write_clip_target, 32, 0x01},
    {write_clip_target, 33, 0x00},
    {write_clip_target, 34, 0x00},
    {write_clip_target, 35, 0x00},
    {write_clip_target, 36, 0x12},
    {write_clip_target, 37, 0x00},
    {write_clip_target, 38, 0x00},
    {write_clip_target, 39, 0x00},
    {write_clip_target, 40, 0xfe},
    {write_clip_target, 41, 0xff},
    {write_clip_target, 42, 0xff},
    {write_clip_target, 43, 0xff},
};
// End of reference cases vnmptnpjwq.
// clang-format on

/// Reads all four edges without normalising an inverted rectangle.
void check_clip() {
    for (const auto& c : read_clip_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(16, 0xab);
        auto& source = b.record<core::PictureSurface>(read_clip_surface);
        source.clip = {
            c.surface_edges[0], c.surface_edges[1], c.surface_edges[2], c.surface_edges[3]
        };
        const Buffers before = b;
        auto& out = b.record<core::PictureRect>(read_clip_out);
        const auto* result = core::surface_clip(source, out, access_for(b));
        OA_CHECK(result == &b.record<core::PictureRect>(static_cast<size_t>(c.result.buffer)));
        OA_CHECK(matches(before, b, read_clip_changes, c.first_change, c.change_count));
    }
}

/// Makes a rectangle from the four edges of a case.
core::PictureRect edges(const int32_t (&values)[4]) {
    return {values[0], values[1], values[2], values[3]};
}

/// Checks every byte, including the padding between successive rows.
template <class Cases, class Changes>
void check_rows(const Cases& cases, const Changes& changes) {
    for (const auto& c : cases) {
        Buffers b;
        b.add(108, 0xcc);
        const Buffers before = b;
        core::render_blit_span_row(
            b.bytes.front(), c.pitch, edges(c.dst_edges), c.rows_data, edges(c.src_edges)
        );
        OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    }
}

/// Stops at incomplete headers and rows, and at the end of either buffer.
void check_short_buffers() {
    constexpr uint8_t rows[]{128, 3, 0, 1, 45};
    uint8_t out[4]{};
    const core::PictureRect corner{};
    for (size_t i = 0; i < sizeof(rows); ++i) {
        core::render_blit_span_row(out, 2, corner, {rows, i}, corner);
        OA_CHECK(out[0] == 0);
    }
    core::render_blit_span_row(out, 2, {2, 0, 2, 0}, rows, corner);
    core::render_blit_span_row(out, 2, {0, 2, 0, 2}, rows, corner);
    // A partial last row cannot hold the destination pitch.
    core::render_blit_span_row({out, 3}, 2, {0, 1, 0, 1}, rows, corner);
    core::render_blit_span_row(out, 2, {0, -1, 0, -1}, rows, corner);
    core::render_blit_span_row(out, 2, {-1, 0, 0, 0}, rows, corner);
    constexpr uint8_t short_literal[]{3, 0, 2, 99};
    core::render_blit_span_row(out, 2, corner, short_literal, {0, 0, 1, 0});
    OA_CHECK(out[0] == 0 && out[1] == 0 && out[2] == 0 && out[3] == 0);
    // A complete literal must fit in the writable span, including the initial skip.
    constexpr uint8_t long_literal[]{4, 1, 2, 17, 31};
    core::render_blit_span_row({out, 2}, 2, corner, long_literal, {0, 0, 2, 0});
    OA_CHECK(out[1] == 0 && out[2] == 0);
}

/// Restores the six input words without interpreting the event.
core::CursorSample sample(const int32_t (&words)[6]) {
    core::CursorSample result{};
    std::memcpy(static_cast<void*>(&result), words, sizeof(words));
    return result;
}

/// Checks both sides of a sample copy.
template <class Cases, class Changes, class Copy>
void check_samples(const Cases& cases, const Changes& changes, Copy copy) {
    for (const auto& c : cases) {
        Buffers b;
        b.add(296, 0);
        b.add(24, 0);
        auto& d = b.record<core::CursorDisplay>(0);
        d.sample = sample(c.display_sample);
        auto& event = b.record<core::CursorSample>(1);
        event = sample(c.sample_words);
        const Buffers before = b;
        copy(d, event);
        OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
    }
}

/// Converts a case reference into a handle for the picture store.
template <class Ref>
uint32_t handle(const Ref& ref) {
    return ref.buffer < 0 ? 0
                          : Buffers::reference(
                                static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset)
                            );
}

/// Describes a surface without changing its previous clip.
template <class Ref>
core::PictureSurface surface(
    const int32_t (&dims)[3], const Ref& data, const int16_t (&origin)[2], const int32_t (&clip)[4]
) {
    return {dims[0], dims[1], dims[2], handle(data), 0, 0, origin[0], origin[1], edges(clip), 0};
}

/// Makes a picture with the case's placement, drawing mode and data reference.
template <class Ref>
core::Picture make_picture(
    const uint16_t (&size)[2],
    const int16_t (&origin)[2],
    uint8_t key,
    uint8_t encoding,
    uint8_t children,
    uint8_t mode,
    const Ref& data
) {
    return {
        size[0], size[1], origin[0], origin[1], key, encoding, children, mode, 0, handle(data), 0
    };
}

/// Sets up the complete picture tree. With a forced leaf the clip exposes
/// the row of pixels following the two child references.
template <class Case>
Buffers picture_buffers(const Case& c) {
    Buffers b;
    b.add(48, 0);
    b.add(32, 0);
    b.add(24, 0);
    b.add(12, 0);
    b.add(24, 0);
    b.add(24, 0);
    b.add(8, 0);
    b.add(3, 0);
    b.add(16, 0);
    b.add(296, 0);
    b.add(4096, 0);
    b.add(4096, 0);
    b.add(256, 0);
    write_record(
        b, tree_screen, surface(c.screen_dims, c.screen_data, c.screen_origin, c.screen_clip)
    );
    std::memcpy(b.bytes[tree_frame].data(), c.frame_pixels, sizeof(c.frame_pixels));
    write_record(
        b,
        tree_pic,
        make_picture(
            c.pic_size,
            c.pic_origin,
            c.pic_key,
            c.pic_encoding,
            c.pic_children,
            c.pic_mode,
            c.pic_data
        )
    );
    write_record(
        b,
        tree_a,
        make_picture(c.a_size, c.a_origin, c.a_key, c.a_encoding, c.a_children, c.a_mode, c.a_data)
    );
    write_record(
        b,
        tree_b,
        make_picture(c.b_size, c.b_origin, c.b_key, c.b_encoding, c.b_children, c.b_mode, c.b_data)
    );
    b.put_ref(tree_parts, 0, c.parts_first);
    b.put_ref(tree_parts, 4, c.parts_second);
    std::memcpy(b.bytes[tree_parts].data() + 8, c.parts_tail, sizeof(c.parts_tail));
    std::memcpy(b.bytes[tree_ink].data(), c.ink_pixels, sizeof(c.ink_pixels));
    std::memcpy(b.bytes[tree_tint].data(), c.tint_pixels, sizeof(c.tint_pixels));
    std::memcpy(b.bytes[tree_rows].data(), c.rows_pixels, sizeof(c.rows_pixels));
    auto& display = b.record<core::CursorDisplay>(tree_display);
    display.active = handle(c.display_active);
    display.alpha = handle(c.display_alpha);
    display.light = handle(c.display_light);
    display.gray = handle(c.display_gray);
    display.sample.x = c.display_xy[0];
    display.sample.y = c.display_xy[1];
    display.picture = handle(c.display_picture);
    fill_table(b, tree_alpha, Table::alpha);
    fill_table(b, tree_light, Table::light);
    fill_table(b, tree_gray, Table::gray);
    // Only the first sixteen rows of each two-index table have colours.
    b.bytes[tree_alpha].resize(65536);
    b.bytes[tree_light].resize(65536);
    return b;
}

/// Supplies the alternating rows of the root picture or its keyed child.
std::span<const uint8_t> picture_runs(void* context, uint32_t data) {
    auto& b = *static_cast<Buffers*>(context);
    OA_CHECK(resolve_reference(&b, data) == b.bytes[tree_rows].data());
    return b.bytes[tree_rows];
}

/// Exercises each drawing mode on the same display, including its row padding.
void check_pictures() {
    check_cases(
        "tree", tree_cases, tree_changes, picture_buffers<TreeCase>, [](Buffers& b, const auto& c) {
            core::render_blit_frame_tree(
                b.record<core::PictureSurface>(tree_screen),
                b.record<core::Picture>(tree_pic),
                c.x,
                c.y,
                c.leaf,
                access_for(b),
                b.record<core::CursorDisplay>(tree_display),
                {&b, nullptr, picture_runs}
            );
        }
    );
    check_cases(
        "opaque",
        opaque_cases,
        opaque_changes,
        picture_buffers<OpaqueCase>,
        [](Buffers& b, const auto& c) {
            core::render_blit_radar_frame(
                b.record<core::PictureSurface>(opaque_screen),
                b.record<core::Picture>(opaque_pic),
                c.x,
                c.y,
                access_for(b),
                b.record<core::CursorDisplay>(opaque_display),
                {&b, nullptr, picture_runs}
            );
        }
    );
    check_cases(
        "lit", lit_cases, lit_changes, picture_buffers<LitCase>, [](Buffers& b, const auto& c) {
            core::draw_sprite_lit(
                b.record<core::PictureSurface>(lit_screen),
                b.record<core::Picture>(lit_pic),
                c.x,
                c.y,
                c.level,
                access_for(b),
                b.record<core::CursorDisplay>(lit_display)
            );
        }
    );
    check_cases(
        "blend",
        blend_cases,
        blend_changes,
        picture_buffers<BlendCase>,
        [](Buffers& b, const auto& c) {
            core::render_blit_frame(
                b.record<core::PictureSurface>(blend_screen),
                b.record<core::Picture>(blend_pic),
                c.x,
                c.y,
                access_for(b),
                b.record<core::CursorDisplay>(blend_display)
            );
        }
    );
    check_cases(
        "gray", gray_cases, gray_changes, picture_buffers<GrayCase>, [](Buffers& b, const auto& c) {
            core::draw_sprite_gray(
                b.record<core::PictureSurface>(gray_screen),
                b.record<core::Picture>(gray_pic),
                c.x,
                c.y,
                access_for(b),
                b.record<core::CursorDisplay>(gray_display)
            );
        }
    );
    check_cases(
        "dither",
        dither_cases,
        dither_changes,
        picture_buffers<DitherCase>,
        [](Buffers& b, const auto& c) {
            core::erase_sprite_dithered(
                b.record<core::PictureSurface>(dither_screen),
                b.record<core::Picture>(dither_pic),
                c.x,
                c.y,
                c.phase,
                access_for(b)
            );
        }
    );
    check_cases(
        "composite cursor",
        composite_cursor_cases,
        composite_cursor_changes,
        picture_buffers<CompositeCursorCase>,
        [](Buffers& b, const auto&) {
            core::draw_software_cursor(
                b.record<core::CursorDisplay>(composite_cursor_display),
                access_for(b),
                {&b, nullptr, picture_runs}
            );
        }
    );
}

/// Checks the pixel reference separately because the store assigns its own handles.
template <class Case, class Change>
void check_description(
    const Buffers& before, Buffers& b, const Case& c, const Change* changes, uint32_t pixels
) {
    OA_CHECK(b.record<core::PictureSurface>(0).pixels == pixels);
    constexpr size_t start = offsetof(core::PictureSurface, pixels);
    OA_CHECK(matches(
        before,
        b,
        changes,
        c.first_change,
        c.change_count,
        {{0, start, start + sizeof(core::PictureReference)}}
    ));
}

/// Checks both kinds of surface, including flag preservation, origins and pitch.
void check_surfaces() {
    for (const auto& c : describe_cases) {
        Buffers b;
        b.add(48, 0xfe);
        const auto& target = b.bytes[describe_target];
        OA_CHECK(refer_to(&b, target.data() + target.size()) == 0);
        b.add(40, 0);
        const Buffers before = b;
        core::init_surface(
            b.record<core::PictureSurface>(describe_target),
            c.width,
            c.height,
            c.pitch,
            b.bytes[describe_plane].data(),
            access_for(b)
        );
        check_description(before, b, c, describe_changes, handle(c.plane_arg));
    }
    for (const auto& c : view_cases) {
        Buffers b;
        b.add(48, 0xfe);
        b.add(24, 0);
        b.add(8, 0);
        write_record(
            b,
            view_pic,
            make_picture(
                c.pic_size,
                c.pic_origin,
                c.pic_key,
                c.pic_encoding,
                c.pic_children,
                c.pic_mode,
                c.pic_data
            )
        );
        const Buffers before = b;
        core::surface_from_sprite(
            b.record<core::PictureSurface>(view_target),
            b.record<core::Picture>(view_pic),
            access_for(b)
        );
        check_description(before, b, c, view_changes, handle(c.pic_data));
    }
    for (const auto& c : reset_cases) {
        Buffers b;
        b.add(48, 0xbb);
        auto& target = b.record<core::PictureSurface>(reset_target);
        target.width = c.target_dims[0];
        target.height = c.target_dims[1];
        const Buffers before = b;
        core::reset_clip(target, access_for(b));
        OA_CHECK(matches(before, b, reset_changes, c.first_change, c.change_count));
    }
    for (const auto& c : write_clip_cases) {
        Buffers b;
        b.add(48, 0xbb);
        const Buffers before = b;
        core::set_surface_clip(
            b.record<core::PictureSurface>(write_clip_target),
            c.left,
            c.top,
            c.right,
            c.bottom,
            access_for(b)
        );
        OA_CHECK(matches(before, b, write_clip_changes, c.first_change, c.change_count));
    }
}

/// Checks the paired clip adjustments and an unclipped copy between unequal pitches.
void check_rectangles() {
    for (const auto& c : trim_cases) {
        Buffers b;
        for (int i = 0; i < 3; ++i)
            b.add(16, 0);
        write_record(b, trim_src, edges(c.src_edges));
        write_record(b, trim_dst, edges(c.dst_edges));
        write_record(b, trim_clip, edges(c.clip_edges));
        const Buffers before = b;
        core::trim_to_clip(
            b.record<core::PictureRect>(trim_src),
            b.record<core::PictureRect>(trim_dst),
            b.record<core::PictureRect>(trim_clip)
        );
        OA_CHECK(matches(before, b, trim_changes, c.first_change, c.change_count));
    }
    for (const auto& c : copy_box_cases) {
        Buffers b;
        b.add(48, 0);
        b.add(48, 0);
        b.add(16, 0);
        b.add(16, 0);
        b.add(21, 0);
        b.add(32, 0xaa);
        write_record(b, copy_box_dst, surface(c.dst_dims, c.dst_data, c.dst_origin, c.dst_clip));
        write_record(b, copy_box_src, surface(c.src_dims, c.src_data, c.src_origin, c.src_clip));
        write_record(b, copy_box_box, edges(c.box_edges));
        write_record(b, copy_box_pos, edges(c.pos_edges));
        std::memcpy(b.bytes[copy_box_input].data(), c.input_pixels, sizeof(c.input_pixels));
        const Buffers before = b;
        core::blit_rect(
            b.record<core::PictureSurface>(copy_box_dst),
            b.record<core::PictureSurface>(copy_box_src),
            b.record<core::PictureRect>(copy_box_box),
            b.record<core::PictureRect>(copy_box_pos),
            access_for(b)
        );
        OA_CHECK(matches(before, b, copy_box_changes, c.first_change, c.change_count));
    }
}

/// Builds the same display and planes for the five cursor operations.
template <class Case>
Buffers cursor_buffers(const Case& c) {
    Buffers b;
    b.add(296, 0);
    for (int i = 0; i < 4; ++i)
        b.add(48, 0);
    b.add(24, 0);
    b.add(35, 0);
    b.add(12, 0);
    b.add(12, 0xdd);
    b.add(12, 0xaa);
    b.add(12, 0);
    auto& display = b.record<core::CursorDisplay>(move_pointer_display);
    display.active = handle(c.display_active);
    display.sample = sample(c.display_sample);
    display.hide_count = c.display_hide;
    display.picture = handle(c.display_picture);
    display.saved_x = c.display_old[0];
    display.saved_y = c.display_old[1];
    display.backing = handle(c.display_back);
    display.capture = handle(c.display_capture);
    display.composed = handle(c.display_composed);
    display.threaded = c.display_threaded;
    display.enabled = c.display_enabled;
    write_record(
        b,
        move_pointer_screen,
        surface(c.screen_dims, c.screen_data, c.screen_origin, c.screen_clip)
    );
    write_record(
        b, move_pointer_back, surface(c.back_dims, c.back_data, c.back_origin, c.back_clip)
    );
    write_record(
        b,
        move_pointer_capture,
        surface(c.capture_dims, c.capture_data, c.capture_origin, c.capture_clip)
    );
    write_record(
        b,
        move_pointer_composed,
        surface(c.composed_dims, c.composed_data, c.composed_origin, c.composed_clip)
    );
    auto& picture = b.record<core::Picture>(move_pointer_pic);
    picture.width = c.pic_size[0];
    picture.height = c.pic_size[1];
    picture.origin_x = c.pic_origin[0];
    picture.origin_y = c.pic_origin[1];
    picture.key = c.pic_key;
    picture.encoding = c.pic_encoding;
    picture.data = handle(c.pic_data);
    picture.aux = handle(c.pic_aux);
    if constexpr (requires { c.pic_count; }) {
        picture.child_count = c.pic_count;
        b.add(8, 0);
        b.add(24, 0);
        b.put_ref(move_pointer_parts, 0, c.parts_part);
        auto& child = b.record<core::Picture>(move_pointer_child);
        child = make_picture(
            c.child_size, c.child_origin, c.child_key, c.child_encoding, 0, 0, c.child_data
        );
        child.aux = handle(c.child_aux);
    }
    std::memcpy(b.bytes[move_pointer_frame].data(), c.frame_pixels, sizeof(c.frame_pixels));
    std::memcpy(b.bytes[move_pointer_saved].data(), c.saved_pixels, sizeof(c.saved_pixels));
    std::memcpy(b.bytes[move_pointer_ink].data(), c.ink_pixels, sizeof(c.ink_pixels));
    return b;
}

struct PointerInput {
    Buffers& buffers;
    uint32_t queries{};

    /// Supplies the observed screen position.
    static void position(void* context, int32_t& x, int32_t& y) {
        ++static_cast<PointerInput*>(context)->queries;
        x = 3;
        y = 1;
    }

    /// Returns the cursor picture's encoded rows.
    static std::span<const uint8_t> runs(void* context, uint32_t data) {
        auto& b = static_cast<PointerInput*>(context)->buffers;
        OA_CHECK(resolve_reference(&b, data) == b.bytes[move_pointer_ink].data());
        return b.bytes[move_pointer_ink];
    }

    /// Binds the position and the picture store.
    core::CursorHooks hooks() { return {this, position, runs}; }
};

namespace drawing = oa::present::drawing;

/// Subtracts screen coordinates with 32-bit wraparound.
int32_t apart(int32_t position, int32_t origin) {
    return static_cast<int32_t>(static_cast<uint32_t>(position) - static_cast<uint32_t>(origin));
}

/// Gets the area up to but excluding the next column and row.
core::CursorArea area_at(int32_t x, int32_t y, int32_t width, int32_t height) {
    return {
        x,
        y,
        static_cast<int32_t>(static_cast<uint32_t>(x) + static_cast<uint32_t>(width)),
        static_cast<int32_t>(static_cast<uint32_t>(y) + static_cast<uint32_t>(height))
    };
}

/// Resolves a picture or surface of the cursor display.
template <class T>
T& cursor_record(const core::PictureAccess& access, core::PictureReference reference) {
    return *reinterpret_cast<T*>(access.resolve(access.context, reference));
}

/// Gives a cursor surface the picture's shape and leaves its clip.
void shape_to(core::PictureSurface& surface, const core::Picture& picture) {
    surface.width = picture.width;
    surface.height = picture.height;
    surface.pitch = picture.width;
}

/// Asks where the pointer is and keeps it in the display's sample.
void read_pointer(core::CursorDisplay& display, const core::CursorHooks& hooks) {
    int32_t x{}, y{};
    hooks.position(hooks.context, x, y);
    display.sample.x = x;
    display.sample.y = y;
}

// The recorded hides, put-backs, shows and moves of the drawn cursor run on
// the shared restore_under, save_under and move_cursor. What the display
// keeps around them (its hide count, the kept place, the areas it reports)
// is written out here, since the engine's one caller is the video worker.

/// Counts one more hide; the first puts the kept pixels back on the screen.
void hide_cursor(core::CursorDisplay& display, const core::PictureAccess& access) {
    constexpr int32_t worker_draws = 1;
    if (display.threaded == worker_draws)
        return;
    const int32_t previous = display.hide_count;
    display.hide_count = static_cast<int32_t>(static_cast<uint32_t>(previous) + 1u);
    if (previous != 0)
        return;
    const auto& saved = cursor_record<core::PictureSurface>(access, display.backing);
    auto screen =
        drawing::plane_of(access, cursor_record<core::PictureSurface>(access, display.active));
    drawing::restore_under(
        screen,
        drawing::plane_of(access, saved),
        apart(display.saved_x, saved.origin_x),
        apart(display.saved_y, saved.origin_y)
    );
}

/// Puts the kept pixels back on the update's screen and reports their area.
int32_t put_back_cursor(
    const core::CursorDisplay& display,
    const core::PictureAccess& access,
    core::CursorUpdate& update
) {
    if (!display.enabled || !core::begin_cursor_update(update.target))
        return 0;
    const auto& saved = cursor_record<core::PictureSurface>(access, display.backing);
    auto screen = drawing::plane_of(access, update.target);
    drawing::restore_under(
        screen, drawing::plane_of(access, saved), display.saved_x, display.saved_y
    );
    update.first = area_at(display.saved_x, display.saved_y, saved.width, saved.height);
    return core::end_cursor_update(update.target, update.first, nullptr);
}

/// Keeps the screen under the pointer, then draws the cursor there.
int32_t show_cursor(
    core::CursorDisplay& display,
    const core::PictureAccess& access,
    const core::CursorHooks& hooks,
    core::CursorUpdate& update
) {
    if (!display.enabled || !core::begin_cursor_update(update.target))
        return 0;
    read_pointer(display, hooks);
    const auto& picture = cursor_record<core::Picture>(access, display.picture);
    display.saved_x = apart(display.sample.x, picture.origin_x);
    display.saved_y = apart(display.sample.y, picture.origin_y);
    auto& saved = cursor_record<core::PictureSurface>(access, display.backing);
    shape_to(saved, picture);
    auto kept = drawing::plane_of(access, saved);
    drawing::save_under(
        kept, drawing::plane_of(access, update.target), display.saved_x, display.saved_y
    );
    core::render_blit_frame_tree(
        update.target, picture, display.sample.x, display.sample.y, 0, access, display, hooks
    );
    update.first = area_at(display.saved_x, display.saved_y, picture.width, picture.height);
    return core::end_cursor_update(update.target, update.first, nullptr);
}

/// Moves the drawn cursor to the pointer and reports the old and new areas.
int32_t move_drawn_cursor(
    core::CursorDisplay& display,
    const core::PictureAccess& access,
    const core::CursorHooks& hooks,
    core::CursorUpdate& update
) {
    if (!display.enabled || !core::begin_cursor_update(update.target))
        return 0;
    read_pointer(display, hooks);
    const auto& picture = cursor_record<core::Picture>(access, display.picture);
    const int32_t x = apart(display.sample.x, picture.origin_x);
    const int32_t y = apart(display.sample.y, picture.origin_y);
    auto& capture = cursor_record<core::PictureSurface>(access, display.capture);
    auto& composed = cursor_record<core::PictureSurface>(access, display.composed);
    auto& saved = cursor_record<core::PictureSurface>(access, display.backing);
    shape_to(capture, picture);
    shape_to(composed, picture);
    update.first = area_at(display.saved_x, display.saved_y, saved.width, saved.height);
    update.second = area_at(x, y, picture.width, picture.height);
    auto screen = drawing::plane_of(access, update.target);
    auto kept = drawing::plane_of(access, saved);
    auto fresh = drawing::plane_of(access, capture);
    auto mixed = drawing::plane_of(access, composed);
    drawing::move_cursor(
        screen,
        kept,
        fresh,
        mixed,
        display.saved_x,
        display.saved_y,
        x,
        y,
        [&](drawing::Plane<uint8_t>&) {
            core::reset_clip(composed, access);
            core::render_blit_frame_tree(
                composed, picture, picture.origin_x, picture.origin_y, 0, access, display, hooks
            );
        }
    );
    shape_to(saved, picture);
    return core::end_cursor_update(update.target, update.first, &update.second);
}

/// Checks cursor draws and restores on the active display.
void check_active() {
    check_cases(
        "draw",
        draw_pointer_cases,
        draw_pointer_changes,
        [](const auto& c) { return cursor_buffers(c); },
        [](Buffers& b, const auto&) {
            PointerInput input{b};
            core::draw_software_cursor(
                b.record<core::CursorDisplay>(draw_pointer_display), access_for(b), input.hooks()
            );
            OA_CHECK(input.queries == 0);
        }
    );
    check_cases(
        "hide",
        hide_pointer_cases,
        hide_pointer_changes,
        [](const auto& c) { return cursor_buffers(c); },
        [](Buffers& b, const auto&) {
            hide_cursor(b.record<core::CursorDisplay>(hide_pointer_display), access_for(b));
        }
    );
}

/// Checks a region against the four edges sent to the display.
void check_area(core::CursorArea got, core::CursorArea expected) {
    OA_CHECK(got.left == expected.left);
    OA_CHECK(got.top == expected.top);
    OA_CHECK(got.right == expected.right);
    OA_CHECK(got.bottom == expected.bottom);
}

enum class CursorAction { restore, show, move };

/// Checks the screen, all three cursor planes and the areas sent to the display.
template <class Cases, class Changes, class Calls>
void check_updates(
    CursorAction operation, const Cases& cases, const Changes& changes, const Calls& calls
) {
    for (const auto& c : cases) {
        Buffers b = cursor_buffers(c);
        const Buffers before = b;
        auto& display = b.record<core::CursorDisplay>(move_pointer_display);
        PointerInput input{b};
        core::CursorUpdate update{};
        update.target = read_record<core::PictureSurface>(b, move_pointer_screen);
        update.target.origin_x = 0;
        update.target.origin_y = 0;
        update.target.flags = 1;
        int32_t result{};
        switch (operation) {
        case CursorAction::restore:
            result = put_back_cursor(display, access_for(b), update);
            break;
        case CursorAction::show:
            result = show_cursor(display, access_for(b), input.hooks(), update);
            break;
        case CursorAction::move:
            result = move_drawn_cursor(display, access_for(b), input.hooks(), update);
            break;
        }
        OA_CHECK(matches(before, b, changes, c.first_change, c.change_count));
        OA_CHECK(result == c.result);
        if (c.call_count == 0) {
            OA_CHECK(input.queries == 0);
            check_area(update.first, {});
            check_area(update.second, {});
            continue;
        }
        OA_CHECK(c.call_count == input.queries + 2);
        const auto& begin = calls[c.first_call];
        const auto& finish = calls[c.first_call + c.call_count - 1];
        OA_CHECK(core::begin_cursor_update(update.target) == begin.result.offset);
        const bool moved = finish.arguments[2].buffer == -2;
        OA_CHECK(
            core::end_cursor_update(
                update.target, update.first, moved ? &update.second : nullptr
            ) == finish.result.offset
        );
        // Screen areas recorded with the finish call, in case order.
        constexpr core::CursorArea previous{1, 0, 5, 3};
        const core::CursorArea next[] = {
            {2, 2, 5, 4}, {-1, 0, 2, 2}, {5, 4, 8, 6}, {2, 2, 5, 4}, {2, 2, 5, 4}
        };
        if (operation == CursorAction::restore) {
            check_area(update.first, previous);
        } else {
            const auto& current = next[c.first_call / 3];
            check_area(update.first, moved ? previous : current);
            check_area(update.second, moved ? current : core::CursorArea{});
        }
    }
}

/// Checks the cursor bracket leaves the caller's descriptor unchanged.
void check_bracket() {
    core::PictureSurface screen{};
    core::CursorArea first{}, second{};
    std::memset(static_cast<void*>(&screen), 0xb2, sizeof(screen));
    const auto before = screen;
    for (const auto& c : begin_update_cases)
        OA_CHECK(core::begin_cursor_update(screen) == c.result);
    for (const auto& c : end_update_cases)
        OA_CHECK(
            core::end_cursor_update(screen, first, c.second_arg.buffer < 0 ? nullptr : &second) ==
            c.result
        );
    OA_CHECK(std::memcmp(&screen, &before, sizeof(screen)) == 0);
}

/// Frees only blocks the surface owns.
void check_release() {
    for (const auto& c : release_surface_cases) {
        // A seven by three image and its header share one allocation.
        auto* block =
            static_cast<core::PictureSurface*>(std::malloc(sizeof(core::PictureSurface) + 21));
        OA_CHECK(block != nullptr);
        if (!block)
            continue;
        *block = {};
        block->width = c.surface_dims[0];
        block->height = c.surface_dims[1];
        block->pitch = c.surface_dims[2];
        block->pixels = handle(c.surface_pixels);
        block->flags = c.surface_flags;
        const bool released =
            core::release_picture_surface(c.surface_arg.buffer < 0 ? nullptr : block);
        const bool owns_block = c.call_count == 1 && release_surface_calls[c.first_call].called ==
                                                         release_surface_calls_release;
        OA_CHECK(released == owns_block);
        if (!released)
            std::free(block);
    }
}
} // namespace

void check_render_core_01() {
    const auto pending = core::pending_render_core_01();
    OA_CHECK(pending.size() == 3);
    if (pending.size() == 3) {
        OA_CHECK(pending[0].starts_with("draw_sprite_shadow "));
        OA_CHECK(pending[1].starts_with("composite_depth_sprite "));
        OA_CHECK(pending[2].starts_with("capture_under_sprite "));
    }
    check_pictures();
    check_surfaces();
    check_rectangles();
    check_rows(span_rows_cases, span_rows_changes);
    check_rows(wide_rows_cases, wide_rows_changes);
    check_short_buffers();
    check_samples(save_sample_cases, save_sample_changes, core::save_cursor_sample);
    check_samples(restore_sample_cases, restore_sample_changes, core::restore_cursor_sample);
    check_active();
    check_updates(CursorAction::restore, put_back_cases, put_back_changes, put_back_calls);
    check_updates(CursorAction::show, show_pointer_cases, show_pointer_changes, show_pointer_calls);
    check_updates(CursorAction::move, move_pointer_cases, move_pointer_changes, move_pointer_calls);
    check_clip();
    check_bracket();
    check_release();
}
