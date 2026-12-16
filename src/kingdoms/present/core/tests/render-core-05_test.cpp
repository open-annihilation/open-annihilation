// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed samples, strict polygon edges and the drawing requests of open paths,
// blend lines and XOR rectangles.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <iterator>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {
using namespace oa::kingdoms::present::core;
namespace palette = oa::kingdoms::present::palette;

// Reference cases, generated: set nvnnmyynvz, 7 cases. Do not edit by hand.
enum SampleBuffer : int8_t { sample_surface, sample_pixels };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SampleRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SampleCase {
    SampleRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t surface_width{};
    int32_t surface_pitch{};
    SampleRef surface_data{};
    int32_t surface_clip[4]{};
    uint8_t pixels_values[16]{};
    uint32_t result{};
};

inline constexpr SampleCase sample_cases[] = {
    {{sample_surface, 0},
     0,
     0,
     4,
     5,
     {sample_pixels, 0},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     0u},
    {{sample_surface, 0},
     1,
     1,
     4,
     5,
     {sample_pixels, 0},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     255u},
    {{sample_surface, 0},
     2,
     2,
     4,
     5,
     {sample_pixels, 0},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     234u},
    {{sample_surface, 0},
     -1,
     1,
     4,
     5,
     {sample_pixels, 3},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     93u},
    {{sample_surface, 0},
     3,
     1,
     4,
     -5,
     {sample_pixels, 10},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     41u},
    {{sample_surface, 0},
     1,
     0,
     4,
     5,
     {sample_pixels, 0},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     24u},
    {{sample_surface, 0},
     2,
     4,
     4,
     1073741826,
     {sample_pixels, 0},
     {1, 0, 2, 1},
     {0u, 24u, 11u, 6u, 60u, 81u, 255u, 93u, 41u, 98u, 180u, 4u, 234u, 177u, 25u, 126u},
     180u},
};
// End of reference cases nvnnmyynvz.

// Reference cases, generated: set rvzpmgrxxt, 26 cases. Do not edit by hand.
enum PolygonBuffer : int8_t { polygon_points };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PolygonRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PolygonCase {
    PolygonRef points_arg{};
    int32_t count{};
    int32_t x{};
    int32_t y{};
    int32_t points_xy[8]{};
    int32_t result{};
};

inline constexpr PolygonCase polygon_cases[] = {
    {{polygon_points, 0}, 4, 0, 0, {-2, -3, -2, 6, 9, 6, 9, -3}, 1},
    {{polygon_points, 0}, 4, 9, 1, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, -2, -3, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, -3, 1, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, 0, -3, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, 2, -4, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, 4, 7, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 4, 12, 0, {-2, -3, -2, 6, 9, 6, 9, -3}, 0},
    {{polygon_points, 0}, 3, 3, 4, {0, 0, 2, 10, 9, 3, 0, 0}, 1},
    {{polygon_points, 0}, 3, 1, 5, {0, 0, 2, 10, 9, 3, 0, 0}, 0},
    {{polygon_points, 0}, 3, 6, 2, {0, 0, 2, 10, 9, 3, 0, 0}, 0},
    {{polygon_points, 0}, 3, 0, 3, {0, 0, 2, 10, 9, 3, 0, 0}, 0},
    {{polygon_points, 0}, 4, 0, 0, {-6, 0, 0, 8, 5, 1, 1, -4}, 1},
    {{polygon_points, 0}, 4, 4, 2, {-6, 0, 0, 8, 5, 1, 1, -4}, 1},
    {{polygon_points, 0}, 4, 2, -4, {-6, 0, 0, 8, 5, 1, 1, -4}, 0},
    {{polygon_points, 0}, 4, 50000, 50000, {0, 0, 0, 100000, 100000, 100000, 100000, 0}, 1},
    {{polygon_points, 0}, 4, 30000, 50000, {0, 0, 0, 100000, 100000, 100000, 100000, 0}, 0},
    {{polygon_points, 0}, 4, 12345, 30000, {0, 0, 0, 100000, 100000, 100000, 100000, 0}, 0},
    {{polygon_points, 0},
     4,
     (-2147483647 - 1),
     1,
     {2147483646, -1, 2147483646, 6, -2147483641, 6, -2147483641, -1},
     1},
    {{polygon_points, 0},
     4,
     4,
     5,
     {2147483646, -1, 2147483646, 6, -2147483641, 6, -2147483641, -1},
     0},
    {{polygon_points, 0}, 3, 1, 1, {0, 0, 7, 0, 0, 6, 0, 0}, 0},
    {{polygon_points, 0}, 4, 3, 1, {0, 0, 1, 6, 1, 6, 9, 0}, 0},
    {{polygon_points, 0}, -1, 1, 32768, {0, 0, 65536, 1, 0, 0, 0, 0}, 0},
    {{polygon_points, 0}, 0, 1, 32768, {0, 0, 65536, 1, 0, 0, 0, 0}, 0},
    {{polygon_points, 0}, 1, 1, 32768, {0, 0, 65536, 1, 0, 0, 0, 0}, 0},
    {{polygon_points, 0}, 2, 1, 32768, {0, 0, 65536, 1, 0, 0, 0, 0}, 0},
};
// End of reference cases rvzpmgrxxt.

// Reference cases, generated: set xxvxsxpkwm, 5 cases. Do not edit by hand.
enum PathBuffer : int8_t { path_surface, path_points };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathCase {
    PathRef surface_arg{};
    PathRef points_arg{};
    int32_t count{};
    uint32_t colour{};
    int32_t points_xy[8]{};
    int32_t result{};
    /// Index into path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathCase path_cases[] = {
    {{path_surface, 0}, {path_points, 0}, -3, 2882400001u, {-2, 1, 4, 6, 7, -8, 9, 10}, 1, 0, 0},
    {{path_surface, 0}, {path_points, 0}, 0, 2882400001u, {-2, 1, 4, 6, 7, -8, 9, 10}, 1, 0, 0},
    {{path_surface, 0}, {path_points, 0}, 1, 2882400001u, {-2, 1, 4, 6, 7, -8, 9, 10}, 1, 0, 0},
    {{path_surface, 0}, {path_points, 0}, 2, 2882400001u, {-2, 1, 4, 6, 7, -8, 9, 10}, 1, 0, 1},
    {{path_surface, 0}, {path_points, 0}, 4, 2882400001u, {-2, 1, 4, 6, 7, -8, 9, 10}, 1, 1, 3},
};

enum PathCalled : uint8_t { path_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathCall {
    PathCalled called{};
    uint8_t argument_count{};
    PathRef arguments[6]{};
    PathRef result{};
};

inline constexpr PathCall path_calls[] = {
    {path_calls_draw,
     6,
     {{path_surface, 0}, {-1, 4294967294}, {-1, 1}, {-1, 4}, {-1, 6}, {-1, 2882400001}},
     {-1, 0}},
    {path_calls_draw,
     6,
     {{path_surface, 0}, {-1, 4294967294}, {-1, 1}, {-1, 4}, {-1, 6}, {-1, 2882400001}},
     {-1, 0}},
    {path_calls_draw,
     6,
     {{path_surface, 0}, {-1, 4}, {-1, 6}, {-1, 7}, {-1, 4294967288}, {-1, 2882400001}},
     {-1, 0}},
    {path_calls_draw,
     6,
     {{path_surface, 0}, {-1, 7}, {-1, 4294967288}, {-1, 9}, {-1, 10}, {-1, 2882400001}},
     {-1, 0}},
};
// End of reference cases xxvxsxpkwm.

// Reference cases, generated: set ntspqmyjmw, 7 cases. Do not edit by hand.
enum PathsBuffer : int8_t { paths_surface, paths_points, paths_counts };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PathsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PathsCase {
    PathsRef surface_arg{};
    PathsRef points_arg{};
    PathsRef counts_arg{};
    int32_t count{};
    uint32_t colour{};
    int32_t points_xy[14]{};
    int32_t counts_lengths[3]{};
    int32_t result{};
    /// Index into paths_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PathsCase paths_cases[] = {
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     -1,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {3, 0, 0},
     1,
     0,
     0},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     0,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {4, 0, 0},
     1,
     0,
     0},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     1,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {2, 2, 0},
     1,
     0,
     1},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     2,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {3, 4, 0},
     1,
     1,
     5},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     3,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {0, 1, 3},
     1,
     6,
     2},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     3,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {2, -2, 2},
     1,
     8,
     2},
    {{paths_surface, 0},
     {paths_points, 0},
     {paths_counts, 0},
     3,
     305419896u,
     {-2, 1, 4, 6, 7, -8, 9, 10, 11, 12, 0, 4, 3, 5},
     {1, 1, 1},
     1,
     10,
     0},
};

enum PathsCalled : uint8_t { paths_calls_draw };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PathsCall {
    PathsCalled called{};
    uint8_t argument_count{};
    PathsRef arguments[6]{};
    PathsRef result{};
};

inline constexpr PathsCall paths_calls[] = {
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 4294967294}, {-1, 1}, {-1, 4}, {-1, 6}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 4294967294}, {-1, 1}, {-1, 4}, {-1, 6}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 4}, {-1, 6}, {-1, 7}, {-1, 4294967288}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 9}, {-1, 10}, {-1, 11}, {-1, 12}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 11}, {-1, 12}, {-1, 0}, {-1, 4}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 0}, {-1, 4}, {-1, 3}, {-1, 5}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 7}, {-1, 4294967288}, {-1, 9}, {-1, 10}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 9}, {-1, 10}, {-1, 11}, {-1, 12}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 4294967294}, {-1, 1}, {-1, 4}, {-1, 6}, {-1, 305419896}},
     {-1, 0}},
    {paths_calls_draw,
     6,
     {{paths_surface, 0}, {-1, 9}, {-1, 10}, {-1, 11}, {-1, 12}, {-1, 305419896}},
     {-1, 0}},
};
// End of reference cases ntspqmyjmw.

// Reference cases, generated: set nxqkxhvvpj, 6 cases. Do not edit by hand.
enum LineClipBuffer : int8_t { line_clip_surface, line_clip_coords };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineClipRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LineClipCase {
    LineClipRef surface_arg{};
    LineClipRef x1_arg{};
    LineClipRef y1_arg{};
    LineClipRef x2_arg{};
    LineClipRef y2_arg{};
    int32_t surface_clip[4]{};
    int32_t coords_x1{};
    int32_t coords_y1{};
    int32_t coords_x2{};
    int32_t coords_y2{};
    int32_t result{};
    /// Index into line_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LineClipCase line_clip_cases[] = {
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     -1,
     1,
     9,
     6,
     1,
     0,
     7},
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     6,
     3,
     4,
     5,
     1,
     7,
     0},
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     0,
     3,
     0,
     7,
     0,
     7,
     0},
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     5,
     8,
     5,
     1,
     1,
     7,
     2},
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     6,
     2,
     6,
     2,
     1,
     9,
     0},
    {{line_clip_surface, 0},
     {line_clip_coords, 0},
     {line_clip_coords, 4},
     {line_clip_coords, 8},
     {line_clip_coords, 12},
     {1, 2, 7, 6},
     9,
     3,
     8,
     5,
     0,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LineClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LineClipChange line_clip_changes[] = {
    {line_clip_coords, 0, 0x01},
    {line_clip_coords, 1, 0x00},
    {line_clip_coords, 2, 0x00},
    {line_clip_coords, 3, 0x00},
    {line_clip_coords, 4, 0x02},
    {line_clip_coords, 8, 0x07},
    {line_clip_coords, 12, 0x05},
    {line_clip_coords, 4, 0x06},
    {line_clip_coords, 12, 0x02},
    {line_clip_coords, 0, 0x07},
    {line_clip_coords, 4, 0x07},
};
// End of reference cases nxqkxhvvpj.

// Reference cases, generated: set nkzvrqmgrk, 6 cases. Do not edit by hand.
enum BlendLineBuffer : int8_t { blend_line_surface, blend_line_display, blend_line_tables };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BlendLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BlendLineCase {
    BlendLineRef surface_arg{};
    int32_t x1{};
    int32_t y1{};
    int32_t x2{};
    int32_t y2{};
    int32_t level{};
    int32_t surface_clip[4]{};
    BlendLineRef display_alpha{};
    BlendLineRef display_light{};
    BlendLineRef current{};
    int32_t result{};
    /// Index into blend_line_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BlendLineCase blend_line_cases[] = {
    {{blend_line_surface, 0},
     -1,
     1,
     9,
     6,
     13,
     {1, 2, 7, 6},
     {blend_line_tables, 3},
     {blend_line_tables, 45},
     {blend_line_display, 0},
     1,
     0,
     1},
    {{blend_line_surface, 0},
     6,
     3,
     4,
     5,
     14,
     {1, 2, 7, 6},
     {blend_line_tables, 4},
     {blend_line_tables, 46},
     {blend_line_display, 0},
     1,
     1,
     1},
    {{blend_line_surface, 0},
     0,
     3,
     0,
     7,
     15,
     {1, 2, 7, 6},
     {blend_line_tables, 5},
     {blend_line_tables, 47},
     {blend_line_display, 0},
     0,
     2,
     0},
    {{blend_line_surface, 0},
     5,
     8,
     5,
     1,
     16,
     {1, 2, 7, 6},
     {blend_line_tables, 6},
     {blend_line_tables, 48},
     {blend_line_display, 0},
     1,
     2,
     1},
    {{blend_line_surface, 0},
     6,
     2,
     6,
     2,
     17,
     {1, 2, 7, 6},
     {blend_line_tables, 7},
     {blend_line_tables, 49},
     {blend_line_display, 0},
     1,
     3,
     1},
    {{blend_line_surface, 0},
     9,
     3,
     8,
     5,
     18,
     {1, 2, 7, 6},
     {blend_line_tables, 8},
     {blend_line_tables, 50},
     {blend_line_display, 0},
     0,
     4,
     0},
};

enum BlendLineCalled : uint8_t { blend_line_calls_remap };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BlendLineCall {
    BlendLineCalled called{};
    uint8_t argument_count{};
    BlendLineRef arguments[7]{};
    BlendLineRef result{};
};

inline constexpr BlendLineCall blend_line_calls[] = {
    {blend_line_calls_remap,
     7,
     {{blend_line_surface, 0},
      {-1, 1},
      {-1, 2},
      {-1, 7},
      {-1, 5},
      {-1, 13},
      {blend_line_tables, 3}},
     {-1, 0}},
    {blend_line_calls_remap,
     7,
     {{blend_line_surface, 0},
      {-1, 6},
      {-1, 3},
      {-1, 4},
      {-1, 5},
      {-1, 14},
      {blend_line_tables, 4}},
     {-1, 0}},
    {blend_line_calls_remap,
     7,
     {{blend_line_surface, 0},
      {-1, 5},
      {-1, 6},
      {-1, 5},
      {-1, 2},
      {-1, 16},
      {blend_line_tables, 6}},
     {-1, 0}},
    {blend_line_calls_remap,
     7,
     {{blend_line_surface, 0},
      {-1, 6},
      {-1, 2},
      {-1, 6},
      {-1, 2},
      {-1, 17},
      {blend_line_tables, 7}},
     {-1, 0}},
};
// End of reference cases nkzvrqmgrk.

// Reference cases, generated: set xxnzvxwwgy, 6 cases. Do not edit by hand.
enum BoxClipBuffer : int8_t { box_clip_surface, box_clip_bounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxClipRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxClipCase {
    BoxClipRef surface_arg{};
    BoxClipRef bounds_arg{};
    int32_t surface_clip[4]{};
    int32_t bounds_xy[4]{};
    int32_t result{};
    /// Index into box_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BoxClipCase box_clip_cases[] = {
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {-3, 0, 10, 11}, 1, 0, 7},
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {3, 4, 6, 5}, 1, 7, 0},
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {9, 3, 11, 6}, 0, 7, 0},
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {0, 0, -1, 3}, 0, 7, 0},
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {2, 3, 2, 3}, 1, 7, 0},
    {{box_clip_surface, 0}, {box_clip_bounds, 0}, {1, 2, 7, 6}, {5, 3, 4, 6}, 0, 7, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BoxClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BoxClipChange box_clip_changes[] = {
    {box_clip_bounds, 0, 0x01},
    {box_clip_bounds, 1, 0x00},
    {box_clip_bounds, 2, 0x00},
    {box_clip_bounds, 3, 0x00},
    {box_clip_bounds, 4, 0x02},
    {box_clip_bounds, 8, 0x07},
    {box_clip_bounds, 12, 0x06},
};
// End of reference cases xxnzvxwwgy.

// Reference cases, generated: set snvzkmtxjw, 6 cases. Do not edit by hand.
enum PaintBuffer : int8_t { paint_surface, paint_bounds };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PaintRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PaintCase {
    PaintRef surface_arg{};
    PaintRef bounds_arg{};
    uint32_t colour{};
    int32_t surface_clip[4]{};
    int32_t bounds_xy[4]{};
    int32_t result{};
    /// Index into paint_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PaintCase paint_cases[] = {
    {{paint_surface, 0}, {paint_bounds, 0}, 826366246u, {1, 2, 7, 6}, {-3, 0, 10, 11}, 1, 0, 1},
    {{paint_surface, 0}, {paint_bounds, 0}, 826366247u, {1, 2, 7, 6}, {3, 4, 6, 5}, 1, 1, 1},
    {{paint_surface, 0}, {paint_bounds, 0}, 826366248u, {1, 2, 7, 6}, {9, 3, 11, 6}, 0, 2, 0},
    {{paint_surface, 0}, {paint_bounds, 0}, 826366249u, {1, 2, 7, 6}, {0, 0, -1, 3}, 0, 2, 0},
    {{paint_surface, 0}, {paint_bounds, 0}, 826366250u, {1, 2, 7, 6}, {2, 3, 2, 3}, 1, 2, 1},
    {{paint_surface, 0}, {paint_bounds, 0}, 826366251u, {1, 2, 7, 6}, {5, 3, 4, 6}, 0, 3, 0},
};

enum PaintCalled : uint8_t { paint_calls_paint };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PaintCall {
    PaintCalled called{};
    uint8_t argument_count{};
    PaintRef arguments[3]{};
    PaintRef result{};
};

inline constexpr PaintCall paint_calls[] = {
    {paint_calls_paint, 3, {{paint_surface, 0}, {-2, 0}, {-1, 826366246}}, {-1, 0}},
    {paint_calls_paint, 3, {{paint_surface, 0}, {-2, 0}, {-1, 826366247}}, {-1, 0}},
    {paint_calls_paint, 3, {{paint_surface, 0}, {-2, 0}, {-1, 826366250}}, {-1, 0}},
};
// End of reference cases snvzkmtxjw.

PictureRect rectangle(const int32_t (&xy)[4]) {
    return {xy[0], xy[1], xy[2], xy[3]};
}

bool same(PictureRect a, PictureRect b) {
    return a.x1 == b.x1 && a.y1 == b.y1 && a.x2 == b.x2 && a.y2 == b.y2;
}

template <size_t N>
auto vertices(const int32_t (&xy)[N]) {
    std::array<PicturePoint, N / 2> points{};
    for (size_t i = 0; i < points.size(); ++i) {
        points[i] = {xy[i * 2], xy[i * 2 + 1]};
    }
    return points;
}

void check_samples() {
    for (const auto& row : sample_cases) {
        PictureSurface surface{};
        surface.width = row.surface_width;
        surface.pitch = row.surface_pitch;
        surface.clip = rectangle(row.surface_clip);
        surface.pixels = static_cast<uint32_t>(row.surface_data.offset);
        auto data = std::to_array(row.pixels_values);
        PictureAccess access{};
        access.context = data.data();
        access.resolve = [](void* context, PictureReference offset) {
            return static_cast<uint8_t*>(context) + offset;
        };
        OA_CHECK(render_read_surface_pixel(surface, row.x, row.y, access) == row.result);
        OA_CHECK(std::ranges::equal(data, row.pixels_values));
    }
}

void check_polygons() {
    for (const auto& row : polygon_cases) {
        const auto points = vertices(row.points_xy);
        OA_CHECK(render_point_in_polygon(points.data(), row.count, row.x, row.y) == row.result);
    }
}

struct Edge {
    PicturePoint first{};
    PicturePoint last{};
    uint32_t colour{};
};

struct PathLog {
    PictureSurface surface{};
    std::vector<Edge> edges{};

    static int32_t draw(
        void* context,
        PictureSurface& target,
        PicturePoint first,
        PicturePoint last,
        uint32_t colour
    ) {
        auto& log = *static_cast<PathLog*>(context);
        OA_CHECK(&target == &log.surface);
        log.edges.push_back({first, last, colour});
        return 0;
    }

    template <class Row, class Call>
    void check(const Row& row, const Call* calls) const {
        OA_CHECK(edges.size() == row.call_count);
        for (size_t i = 0; i < edges.size() && i < row.call_count; ++i) {
            const auto& edge = edges[i];
            const auto& call = calls[row.first_call + i];
            OA_CHECK(call.argument_count == 6);
            OA_CHECK(call.arguments[0].buffer == row.surface_arg.buffer);
            OA_CHECK(call.arguments[0].offset == row.surface_arg.offset);
            OA_CHECK(static_cast<uint32_t>(edge.first.x) == call.arguments[1].offset);
            OA_CHECK(static_cast<uint32_t>(edge.first.y) == call.arguments[2].offset);
            OA_CHECK(static_cast<uint32_t>(edge.last.x) == call.arguments[3].offset);
            OA_CHECK(static_cast<uint32_t>(edge.last.y) == call.arguments[4].offset);
            OA_CHECK(edge.colour == call.arguments[5].offset);
            OA_CHECK(call.result.offset == 0);
        }
    }
};

void check_paths() {
    for (const auto& row : path_cases) {
        const auto points = vertices(row.points_xy);
        PathLog log{};
        PictureRasterHooks hooks{};
        hooks.context = &log;
        hooks.draw_clipped_line = PathLog::draw;
        OA_CHECK(
            render_draw_polyline(log.surface, points.data(), row.count, row.colour, hooks) ==
            row.result
        );
        log.check(row, path_calls);
    }
    for (const auto& row : paths_cases) {
        const auto points = vertices(row.points_xy);
        PathLog log{};
        PictureRasterHooks hooks{};
        hooks.context = &log;
        hooks.draw_clipped_line = PathLog::draw;
        OA_CHECK(
            render_draw_polylines(
                log.surface, points.data(), row.counts_lengths, row.count, row.colour, hooks
            ) == row.result
        );
        log.check(row, paths_calls);
    }
}

// Supply the independent clip results. The line and rectangle draws have
// their own observations of what reached the pixel operations.
template <class Row, class Change>
PictureRect clipped(PictureRect before, const Row& row, const Change* changes) {
    int32_t values[] = {before.x1, before.y1, before.x2, before.y2};
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto change = changes[row.first_change + i];
        auto& word = values[change.offset / 4];
        const auto shift = (change.offset % 4) * 8;
        word = static_cast<int32_t>(
            (static_cast<uint32_t>(word) & ~(0xffu << shift)) |
            (static_cast<uint32_t>(change.value) << shift)
        );
    }
    return rectangle(values);
}

struct DrawLog {
    PictureSurface surface{};
    PictureRect input{};
    PictureRect output{};
    int32_t visible{};
    int clips{};
    int draws{};
    PictureRect drawn{};
    uint32_t colour{};
    int32_t level{};
    const uint8_t* table{};

    static int32_t clip_line(
        void* context, const PictureSurface& target, PicturePoint& first, PicturePoint& last
    ) {
        auto& log = *static_cast<DrawLog*>(context);
        OA_CHECK(&target == &log.surface);
        OA_CHECK(same({first.x, first.y, last.x, last.y}, log.input));
        ++log.clips;
        first = {log.output.x1, log.output.y1};
        last = {log.output.x2, log.output.y2};
        return log.visible;
    }

    static void remap(
        void* context,
        PictureSurface& target,
        PicturePoint first,
        PicturePoint last,
        int32_t level,
        const uint8_t* table
    ) {
        auto& log = *static_cast<DrawLog*>(context);
        OA_CHECK(log.clips == 1);
        OA_CHECK(&target == &log.surface);
        ++log.draws;
        log.drawn = {first.x, first.y, last.x, last.y};
        log.level = level;
        log.table = table;
    }

    static int32_t clip_rect(void* context, const PictureSurface& target, PictureRect& rect) {
        auto& log = *static_cast<DrawLog*>(context);
        OA_CHECK(&target == &log.surface);
        OA_CHECK(same(rect, log.input));
        ++log.clips;
        rect = log.output;
        return log.visible;
    }

    static void
    paint(void* context, PictureSurface& target, const PictureRect& rect, uint32_t colour) {
        auto& log = *static_cast<DrawLog*>(context);
        OA_CHECK(log.clips == 1);
        OA_CHECK(&target == &log.surface);
        ++log.draws;
        log.drawn = rect;
        log.colour = colour;
    }
};

void check_blend_lines() {
    static_assert(std::size(blend_line_cases) == std::size(line_clip_cases));
    uint8_t tables[128]{};
    for (size_t i = 0; i < std::size(blend_line_cases); ++i) {
        const auto& row = blend_line_cases[i];
        const auto& clip = line_clip_cases[i];
        DrawLog log{};
        log.surface.clip = rectangle(row.surface_clip);
        log.input = {clip.coords_x1, clip.coords_y1, clip.coords_x2, clip.coords_y2};
        log.output = clipped(log.input, clip, line_clip_changes);
        log.visible = clip.result;
        PictureRasterHooks hooks{};
        hooks.context = &log;
        hooks.clip_line = DrawLog::clip_line;
        hooks.remap_line = DrawLog::remap;
        palette::Set palette{};
        palette.alpha = tables + row.display_alpha.offset;
        palette.light = tables + row.display_light.offset;
        OA_CHECK(
            render_draw_other_lut_line(
                log.surface, {row.x1, row.y1}, {row.x2, row.y2}, row.level, palette, hooks
            ) == row.result
        );
        OA_CHECK(log.clips == 1);
        OA_CHECK(log.draws == static_cast<int>(row.call_count));
        if (row.call_count) {
            const auto& args = blend_line_calls[row.first_call].arguments;
            OA_CHECK(args[0].buffer == blend_line_surface);
            OA_CHECK(log.drawn.x1 == args[1].offset);
            OA_CHECK(log.drawn.y1 == args[2].offset);
            OA_CHECK(log.drawn.x2 == args[3].offset);
            OA_CHECK(log.drawn.y2 == args[4].offset);
            OA_CHECK(log.level == args[5].offset);
            OA_CHECK(args[6].buffer == blend_line_tables);
            OA_CHECK(log.table == tables + args[6].offset);
        }
    }
}

void check_rectangles() {
    // Bounds passed to the three bitmap draws, in call order.
    constexpr PictureRect painted[] = {{1, 2, 7, 6}, {3, 4, 6, 5}, {2, 3, 2, 3}};
    static_assert(std::size(painted) == std::size(paint_calls));
    static_assert(std::size(paint_cases) == std::size(box_clip_cases));
    for (size_t i = 0; i < std::size(paint_cases); ++i) {
        const auto& row = paint_cases[i];
        const auto& clip = box_clip_cases[i];
        DrawLog log{};
        log.surface.clip = rectangle(row.surface_clip);
        log.input = rectangle(clip.bounds_xy);
        log.output = clipped(log.input, clip, box_clip_changes);
        log.visible = clip.result;
        PictureRasterHooks hooks{};
        hooks.context = &log;
        hooks.clip_rect = DrawLog::clip_rect;
        hooks.xor_rect = DrawLog::paint;
        PictureRect rect = rectangle(row.bounds_xy);
        OA_CHECK(render_paint_clipped_rect(log.surface, rect, row.colour, hooks) == row.result);
        OA_CHECK(same(rect, log.input));
        OA_CHECK(log.clips == 1);
        OA_CHECK(log.draws == static_cast<int>(row.call_count));
        if (row.call_count) {
            const auto& args = paint_calls[row.first_call].arguments;
            OA_CHECK(args[0].buffer == paint_surface);
            OA_CHECK(args[1].buffer == -2);
            OA_CHECK(same(log.drawn, painted[row.first_call]));
            OA_CHECK(log.colour == args[2].offset);
        }
    }
}

#ifndef _WIN32
void check_missing_operation(const char* message, auto draw) {
    std::fflush(nullptr);
    auto* output = std::tmpfile();
    OA_CHECK(output != nullptr);
    if (!output)
        return;
    const pid_t child = fork();
    if (child == 0) {
        if (dup2(fileno(output), STDERR_FILENO) != -1)
            draw();
        _exit(1);
    }
    OA_CHECK(child > 0);
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
        std::rewind(output);
        char line[128]{};
        OA_CHECK(std::fgets(line, sizeof line, output) != nullptr);
        OA_CHECK(std::string_view(line) == message);
    }
    std::fclose(output);
}

void check_required_operations() {
    PictureSurface surface{};
    check_missing_operation("not implemented: PictureAccess::resolve\n", [&] {
        (void)render_read_surface_pixel(surface, 0, 0, {});
    });
    check_missing_operation("not implemented: render_draw_clipped_line\n", [&] {
        const PicturePoint segment[] = {{2, 1}, {3, 4}};
        (void)render_draw_polyline(surface, segment, 2, 8, {});
    });
}
#endif

// clang-format off
// Reference cases, generated: set sqtkxyvmxy, 12 cases. Do not edit by hand.
enum SurfaceDotBuffer : int8_t { surface_dot_surface, surface_dot_pixels };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SurfaceDotRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SurfaceDotCase {
    SurfaceDotRef target{};
    int32_t x{};
    int32_t y{};
    uint32_t colour{};
    int32_t surface_dims[3]{};
    SurfaceDotRef surface_plane{};
    int32_t surface_clip[4]{};
    uint32_t surface_flags{};
    /// Index into surface_dot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr SurfaceDotCase surface_dot_cases[] = {
    {{surface_dot_surface, 0}, 0, 0, 2542711075u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 0, 0},
    {{surface_dot_surface, 0}, 1, 1, 395846054u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 0, 1},
    {{surface_dot_surface, 0}, 6, 4, 41971699u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 1, 1},
    {{surface_dot_surface, 0}, 6, 5, 1435557293u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 2, 0},
    {{surface_dot_surface, 0}, 0, 2, 3334095905u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 2, 0},
    {{surface_dot_surface, 0}, 7, 4, 854441900u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 2, 0},
    {{surface_dot_surface, 0}, 3, 0, 958539213u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 2, 0},
    {{surface_dot_surface, 0}, 3, 2, 3351825602u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 2, 1},
    {{surface_dot_surface, 0}, 1, 4, 1092089011u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 3, 1},
    {{surface_dot_surface, 0}, 6, 1, 2982649460u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 4, 1},
    {{surface_dot_surface, 0}, -1, 2, 2093557687u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 5, 0},
    {{surface_dot_surface, 0}, 3, -1, 1693672018u, {8, 6, 10}, {surface_dot_pixels, 0}, {1, 1, 6, 4}, 1u, 5, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SurfaceDotChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SurfaceDotChange surface_dot_changes[] = {
    {surface_dot_pixels, 11, 0xa6},
    {surface_dot_pixels, 46, 0xf3},
    {surface_dot_pixels, 23, 0xc2},
    {surface_dot_pixels, 41, 0xb3},
    {surface_dot_pixels, 16, 0x74},
};
// End of reference cases sqtkxyvmxy.
// clang-format on

void check_dots() {
    using namespace oa::kingdoms::present::core;
    for (const auto& c : surface_dot_cases) {
        std::array<uint8_t, 60> pixels{};
        pixels.fill(0x71);
        auto expected = pixels;
        for (const auto& delta :
             std::span{surface_dot_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(delta.buffer == surface_dot_pixels && delta.offset < pixels.size());
            if (delta.offset < pixels.size())
                expected[delta.offset] = delta.value;
        }
        PictureSurface target{};
        target.width = c.surface_dims[0];
        target.height = c.surface_dims[1];
        target.pitch = c.surface_dims[2];
        target.pixels = static_cast<PictureReference>(c.surface_plane.buffer);
        target.clip = {c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]};
        target.flags = c.surface_flags;
        PictureAccess access{};
        access.context = pixels.data();
        access.resolve = [](void* context, PictureReference ref) {
            OA_CHECK(ref == surface_dot_pixels);
            return static_cast<uint8_t*>(context);
        };
        render_draw_point(access, target, c.x, c.y, c.colour);
        OA_CHECK(pixels == expected);
    }
}

constexpr std::string_view k_names[] = {
    "render_draw_clipped_line",
    "render_clip_line",
    "render_draw_lut_line",
    "render_remap_rect_lut",
    "render_clip_rect",
    "render_fill_clipped_rect",
    "render_stroke_rect",
    "render_stroke_rect_edges",
    "render_mask_clipped_rect",
    "render_checker_rect",
    "render_stroke_circle",
    "render_stroke_dashed_circle",
    "render_set_text_colours",
    "render_measure_line",
    "render_draw_text",
};
} // namespace

void check_render_core_05() {
    const auto names = oa::kingdoms::present::core::pending_render_core_05();
    check_dots();
    OA_CHECK(std::ranges::equal(names, k_names));
    for (const auto name : names) {
        std::printf("%.*s\n", static_cast<int>(name.size()), name.data());
    }
    check_samples();
    check_polygons();
    check_paths();
    check_blend_lines();
    check_rectangles();
#ifndef _WIN32
    check_required_operations();
#endif
}
