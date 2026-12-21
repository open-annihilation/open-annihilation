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

PictureRect rectangle(const int32_t (&xy)[4]) {
    return {xy[0], xy[1], xy[2], xy[3]};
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

// Reference cases, generated: set hpvvpzpwtv, 9 cases. Do not edit by hand.
enum ClipLine2Buffer : int8_t { clip_line2_surface, clip_line2_out, clip_line2_coords };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipLine2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipLine2Case {
    const char* name{};
    ClipLine2Ref surface_arg{};
    ClipLine2Ref x0_arg{};
    ClipLine2Ref y0_arg{};
    ClipLine2Ref x1_arg{};
    ClipLine2Ref y1_arg{};
    ClipLine2Ref ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ClipLine2Ref surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t coords_x0{};
    int32_t coords_y0{};
    int32_t coords_x1{};
    int32_t coords_y1{};
    int32_t result{};
    /// Index into clip_line2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClipLine2Case clip_line2_cases[] = {
    {"inside",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     5,
     3,
     1,
     0,
     0},
    {"clip left",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     5,
     3,
     1,
     0,
     1},
    {"outside left",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     0,
     3,
     0,
     1,
     0},
    {"clip corner",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     7,
     5,
     1,
     1,
     4},
    {"reversed",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     5,
     3,
     2,
     2,
     1,
     5,
     0},
    {"start below",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     3,
     5,
     5,
     6,
     0,
     5,
     0},
    {"end on left edge",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     1,
     3,
     1,
     5,
     2},
    {"end above reversed",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     3,
     5,
     5,
     0,
     1,
     7,
     2},
    {"end below reversed",
     {clip_line2_surface, 0},
     {clip_line2_coords, 0},
     {clip_line2_coords, 4},
     {clip_line2_coords, 8},
     {clip_line2_coords, 12},
     {clip_line2_surface, 0},
     8,
     6,
     12,
     {clip_line2_out, 0},
     1,
     1,
     6,
     4,
     3,
     6,
     5,
     5,
     0,
     9,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClipLine2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClipLine2Change clip_line2_changes[] = {
    {clip_line2_coords, 0, 0x01},
    {clip_line2_coords, 0, 0x02},
    {clip_line2_coords, 4, 0x01},
    {clip_line2_coords, 8, 0x05},
    {clip_line2_coords, 12, 0x04},
    {clip_line2_coords, 0, 0x01},
    {clip_line2_coords, 4, 0x03},
    {clip_line2_coords, 4, 0x04},
    {clip_line2_coords, 12, 0x01},
    {clip_line2_coords, 0, 0x07},
    {clip_line2_coords, 4, 0x04},
};
// End of reference cases hpvvpzpwtv.

// Reference cases, generated: set swjjtywsyy, 4 cases. Do not edit by hand.
enum ClippedLineBuffer : int8_t { clipped_line_surface, clipped_line_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClippedLineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ClippedLineCase {
    const char* name{};
    ClippedLineRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    uint32_t ink{};
    ClippedLineRef ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ClippedLineRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t result{};
    /// Index into clipped_line_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClippedLineCase clipped_line_cases[] = {
    {"inside",
     {clipped_line_surface, 0},
     2,
     2,
     5,
     3,
     90u,
     {clipped_line_surface, 0},
     8,
     6,
     12,
     {clipped_line_out, 0},
     1,
     1,
     6,
     4,
     1,
     0,
     4},
    {"clip left",
     {clipped_line_surface, 0},
     0,
     2,
     5,
     2,
     90u,
     {clipped_line_surface, 0},
     8,
     6,
     12,
     {clipped_line_out, 0},
     1,
     1,
     6,
     4,
     1,
     4,
     5},
    {"outside",
     {clipped_line_surface, 0},
     0,
     2,
     0,
     3,
     90u,
     {clipped_line_surface, 0},
     8,
     6,
     12,
     {clipped_line_out, 0},
     1,
     1,
     6,
     4,
     0,
     9,
     0},
    {"vertical",
     {clipped_line_surface, 0},
     3,
     0,
     3,
     5,
     90u,
     {clipped_line_surface, 0},
     8,
     6,
     12,
     {clipped_line_out, 0},
     1,
     1,
     6,
     4,
     1,
     9,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClippedLineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClippedLineChange clipped_line_changes[] = {
    {clipped_line_out, 26, 0x5a},
    {clipped_line_out, 27, 0x5a},
    {clipped_line_out, 40, 0x5a},
    {clipped_line_out, 41, 0x5a},
    {clipped_line_out, 25, 0x5a},
    {clipped_line_out, 26, 0x5a},
    {clipped_line_out, 27, 0x5a},
    {clipped_line_out, 28, 0x5a},
    {clipped_line_out, 29, 0x5a},
    {clipped_line_out, 15, 0x5a},
    {clipped_line_out, 27, 0x5a},
    {clipped_line_out, 39, 0x5a},
    {clipped_line_out, 51, 0x5a},
};
// End of reference cases swjjtywsyy.

// Reference cases, generated: set ssrkyjzhhx, 9 cases. Do not edit by hand.
enum ClipRect2Buffer : int8_t { clip_rect2_surface, clip_rect2_out, clip_rect2_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ClipRect2Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct ClipRect2Case {
    const char* name{};
    ClipRect2Ref surface_arg{};
    ClipRect2Ref area_arg{};
    ClipRect2Ref ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ClipRect2Ref surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into clip_rect2_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ClipRect2Case clip_rect2_cases[] = {
    {"inside",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     5,
     3,
     1,
     0,
     0},
    {"clamp",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     7,
     5,
     1,
     0,
     4},
    {"outside",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     7,
     2,
     8,
     3,
     0,
     4,
     0},
    {"absent right",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     -1,
     3,
     0,
     4,
     0},
    {"empty after clamp",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     0,
     3,
     0,
     4,
     0},
    {"above",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     2,
     0,
     5,
     0,
     0,
     4,
     0},
    {"touching left",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     1,
     3,
     1,
     4,
     1},
    {"touching top",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     2,
     0,
     5,
     1,
     1,
     5,
     1},
    {"touching bottom",
     {clip_rect2_surface, 0},
     {clip_rect2_area, 0},
     {clip_rect2_surface, 0},
     8,
     6,
     12,
     {clip_rect2_out, 0},
     1,
     1,
     6,
     4,
     2,
     4,
     5,
     5,
     1,
     6,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ClipRect2Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ClipRect2Change clip_rect2_changes[] = {
    {clip_rect2_area, 0, 0x01},
    {clip_rect2_area, 4, 0x01},
    {clip_rect2_area, 8, 0x06},
    {clip_rect2_area, 12, 0x04},
    {clip_rect2_area, 0, 0x01},
    {clip_rect2_area, 4, 0x01},
    {clip_rect2_area, 12, 0x04},
};
// End of reference cases ssrkyjzhhx.

// Reference cases, generated: set zjnnqxvwrz, 3 cases. Do not edit by hand.
enum FillClippedBuffer : int8_t { fill_clipped_surface, fill_clipped_out, fill_clipped_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FillClippedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FillClippedCase {
    const char* name{};
    FillClippedRef surface_arg{};
    FillClippedRef area_arg{};
    uint32_t ink{};
    FillClippedRef ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    FillClippedRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into fill_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr FillClippedCase fill_clipped_cases[] = {
    {"inside",
     {fill_clipped_surface, 0},
     {fill_clipped_area, 0},
     90u,
     {fill_clipped_surface, 0},
     8,
     6,
     12,
     {fill_clipped_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     5,
     3,
     1,
     0,
     8},
    {"clamp",
     {fill_clipped_surface, 0},
     {fill_clipped_area, 0},
     90u,
     {fill_clipped_surface, 0},
     8,
     6,
     12,
     {fill_clipped_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     7,
     5,
     1,
     8,
     24},
    {"outside",
     {fill_clipped_surface, 0},
     {fill_clipped_area, 0},
     90u,
     {fill_clipped_surface, 0},
     8,
     6,
     12,
     {fill_clipped_out, 0},
     1,
     1,
     6,
     4,
     7,
     2,
     8,
     3,
     0,
     32,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct FillClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr FillClippedChange fill_clipped_changes[] = {
    {fill_clipped_out, 26, 0x5a}, {fill_clipped_out, 27, 0x5a}, {fill_clipped_out, 28, 0x5a},
    {fill_clipped_out, 29, 0x5a}, {fill_clipped_out, 38, 0x5a}, {fill_clipped_out, 39, 0x5a},
    {fill_clipped_out, 40, 0x5a}, {fill_clipped_out, 41, 0x5a}, {fill_clipped_out, 13, 0x5a},
    {fill_clipped_out, 14, 0x5a}, {fill_clipped_out, 15, 0x5a}, {fill_clipped_out, 16, 0x5a},
    {fill_clipped_out, 17, 0x5a}, {fill_clipped_out, 18, 0x5a}, {fill_clipped_out, 25, 0x5a},
    {fill_clipped_out, 26, 0x5a}, {fill_clipped_out, 27, 0x5a}, {fill_clipped_out, 28, 0x5a},
    {fill_clipped_out, 29, 0x5a}, {fill_clipped_out, 30, 0x5a}, {fill_clipped_out, 37, 0x5a},
    {fill_clipped_out, 38, 0x5a}, {fill_clipped_out, 39, 0x5a}, {fill_clipped_out, 40, 0x5a},
    {fill_clipped_out, 41, 0x5a}, {fill_clipped_out, 42, 0x5a}, {fill_clipped_out, 49, 0x5a},
    {fill_clipped_out, 50, 0x5a}, {fill_clipped_out, 51, 0x5a}, {fill_clipped_out, 52, 0x5a},
    {fill_clipped_out, 53, 0x5a}, {fill_clipped_out, 54, 0x5a},
};
// End of reference cases zjnnqxvwrz.

// Reference cases, generated: set hwqmyskxjm, 2 cases. Do not edit by hand.
enum StrokeEdgesBuffer : int8_t { stroke_edges_surface, stroke_edges_out, stroke_edges_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct StrokeEdgesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct StrokeEdgesCase {
    const char* name{};
    StrokeEdgesRef surface_arg{};
    StrokeEdgesRef area_arg{};
    uint32_t ink{};
    StrokeEdgesRef ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    StrokeEdgesRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into stroke_edges_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr StrokeEdgesCase stroke_edges_cases[] = {
    {"inside",
     {stroke_edges_surface, 0},
     {stroke_edges_area, 0},
     90u,
     {stroke_edges_surface, 0},
     8,
     6,
     12,
     {stroke_edges_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     5,
     3,
     1,
     0,
     8},
    {"clamp",
     {stroke_edges_surface, 0},
     {stroke_edges_area, 0},
     90u,
     {stroke_edges_surface, 0},
     8,
     6,
     12,
     {stroke_edges_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     7,
     5,
     1,
     8,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct StrokeEdgesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr StrokeEdgesChange stroke_edges_changes[] = {
    {stroke_edges_out, 26, 0x5a},
    {stroke_edges_out, 27, 0x5a},
    {stroke_edges_out, 28, 0x5a},
    {stroke_edges_out, 29, 0x5a},
    {stroke_edges_out, 38, 0x5a},
    {stroke_edges_out, 39, 0x5a},
    {stroke_edges_out, 40, 0x5a},
    {stroke_edges_out, 41, 0x5a},
};
// End of reference cases hwqmyskxjm.

// Reference cases, generated: set rhhgqvnsqg, 3 cases. Do not edit by hand.
enum PaintClippedBuffer : int8_t { paint_clipped_surface, paint_clipped_out, paint_clipped_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PaintClippedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PaintClippedCase {
    const char* name{};
    PaintClippedRef surface_arg{};
    PaintClippedRef area_arg{};
    uint32_t ink{};
    PaintClippedRef ecx{};
    int32_t surface_width{};
    PaintClippedRef surface_height{};
    int32_t surface_pitch{};
    PaintClippedRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into paint_clipped_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PaintClippedCase paint_clipped_cases[] = {
    {"inside",
     {paint_clipped_surface, 0},
     {paint_clipped_area, 0},
     182u,
     {paint_clipped_surface, 0},
     12,
     {paint_clipped_out, 0},
     99,
     {paint_clipped_out, 0},
     1,
     1,
     6,
     4,
     2,
     2,
     5,
     3,
     1,
     0,
     8},
    {"clamp",
     {paint_clipped_surface, 0},
     {paint_clipped_area, 0},
     182u,
     {paint_clipped_surface, 0},
     12,
     {paint_clipped_out, 0},
     99,
     {paint_clipped_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     7,
     5,
     1,
     8,
     24},
    {"outside",
     {paint_clipped_surface, 0},
     {paint_clipped_area, 0},
     182u,
     {paint_clipped_surface, 0},
     12,
     {paint_clipped_out, 0},
     99,
     {paint_clipped_out, 0},
     1,
     1,
     6,
     4,
     7,
     2,
     8,
     3,
     0,
     32,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PaintClippedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PaintClippedChange paint_clipped_changes[] = {
    {paint_clipped_out, 26, 0x6d}, {paint_clipped_out, 27, 0x5a}, {paint_clipped_out, 28, 0x4b},
    {paint_clipped_out, 29, 0xb8}, {paint_clipped_out, 38, 0x11}, {paint_clipped_out, 39, 0x0e},
    {paint_clipped_out, 40, 0x7f}, {paint_clipped_out, 41, 0x6c}, {paint_clipped_out, 13, 0x48},
    {paint_clipped_out, 14, 0xb9}, {paint_clipped_out, 15, 0x96}, {paint_clipped_out, 16, 0x87},
    {paint_clipped_out, 17, 0xf4}, {paint_clipped_out, 18, 0xe5}, {paint_clipped_out, 25, 0x7c},
    {paint_clipped_out, 26, 0x6d}, {paint_clipped_out, 27, 0x5a}, {paint_clipped_out, 28, 0x4b},
    {paint_clipped_out, 29, 0xb8}, {paint_clipped_out, 30, 0xa9}, {paint_clipped_out, 37, 0x20},
    {paint_clipped_out, 38, 0x11}, {paint_clipped_out, 39, 0x0e}, {paint_clipped_out, 40, 0x7f},
    {paint_clipped_out, 41, 0x6c}, {paint_clipped_out, 42, 0x5d}, {paint_clipped_out, 49, 0xd4},
    {paint_clipped_out, 50, 0xc5}, {paint_clipped_out, 51, 0x32}, {paint_clipped_out, 52, 0x23},
    {paint_clipped_out, 53, 0x10}, {paint_clipped_out, 54, 0x01},
};
// End of reference cases rhhgqvnsqg.

// Reference cases, generated: set rxqxgssyjm, 2 cases. Do not edit by hand.
enum PolylineBuffer : int8_t { polyline_surface, polyline_out, polyline_points };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PolylineRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PolylineCase {
    const char* name{};
    PolylineRef surface_arg{};
    PolylineRef points_arg{};
    int32_t count{};
    uint32_t ink{};
    PolylineRef ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    PolylineRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t points_x0{};
    int32_t points_y0{};
    int32_t points_x1{};
    int32_t points_y1{};
    int32_t points_x2{};
    int32_t points_y2{};
    int32_t points_x3{};
    int32_t points_y3{};
    int32_t result{};
    /// Index into polyline_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PolylineCase polyline_cases[] = {
    {"three edges",
     {polyline_surface, 0},
     {polyline_points, 0},
     4,
     90u,
     {polyline_surface, 0},
     8,
     6,
     12,
     {polyline_out, 0},
     0,
     0,
     7,
     5,
     1,
     1,
     4,
     1,
     4,
     4,
     6,
     4,
     1,
     0,
     9},
    {"one point",
     {polyline_surface, 0},
     {polyline_points, 0},
     1,
     90u,
     {polyline_surface, 0},
     8,
     6,
     12,
     {polyline_out, 0},
     0,
     0,
     7,
     5,
     1,
     1,
     0,
     0,
     0,
     0,
     0,
     0,
     1,
     9,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PolylineChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PolylineChange polyline_changes[] = {
    {polyline_out, 13, 0x5a},
    {polyline_out, 14, 0x5a},
    {polyline_out, 15, 0x5a},
    {polyline_out, 16, 0x5a},
    {polyline_out, 28, 0x5a},
    {polyline_out, 40, 0x5a},
    {polyline_out, 52, 0x5a},
    {polyline_out, 53, 0x5a},
    {polyline_out, 54, 0x5a},
};
// End of reference cases rxqxgssyjm.

/// Builds the surface a core-05 line case describes over a 96-byte frame.
PictureSurface case_surface(const auto& c, std::array<uint8_t, 96>& frame) {
    PictureSurface surface{};
    surface.width = c.surface_width;
    surface.height = c.surface_height;
    surface.pitch = c.surface_pitch;
    surface.pixels = 0;
    surface.clip = {c.surface_clip_x1, c.surface_clip_y1, c.surface_clip_x2, c.surface_clip_y2};
    (void)frame;
    return surface;
}

PictureAccess frame_access(std::array<uint8_t, 96>& frame) {
    PictureAccess access{};
    access.context = frame.data();
    access.resolve = [](void* context, PictureReference) { return static_cast<uint8_t*>(context); };
    return access;
}

void fill_frame_pattern(std::array<uint8_t, 96>& frame) {
    for (size_t i = 0; i < frame.size(); ++i)
        frame[i] = static_cast<uint8_t>(0x21 + 0x11 * i);
}

template <typename Change>
void check_frame(
    const std::array<uint8_t, 96>& before,
    const std::array<uint8_t, 96>& after,
    const Change* changes,
    uint32_t first,
    uint32_t count
) {
    auto expected = before;
    for (uint32_t i = first; i < first + count; ++i)
        expected[changes[i].offset] = changes[i].value;
    OA_CHECK(expected == after);
}

// Reference cases, generated: set stpkpptsmh, 1 case. Do not edit by hand.
enum PolylinesBuffer : int8_t {
    polylines_surface,
    polylines_out,
    polylines_points,
    polylines_counts
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PolylinesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PolylinesCase {
    const char* name{};
    PolylinesRef surface_arg{};
    PolylinesRef points_arg{};
    PolylinesRef counts_arg{};
    int32_t count{};
    uint32_t ink{};
    PolylinesRef ecx{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    PolylinesRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t points_x0{};
    int32_t points_y0{};
    int32_t points_x1{};
    int32_t points_y1{};
    int32_t points_x2{};
    int32_t points_y2{};
    int32_t points_x3{};
    int32_t points_y3{};
    int32_t points_x4{};
    int32_t points_y4{};
    int32_t points_x5{};
    int32_t points_y5{};
    int32_t counts_c0{};
    int32_t counts_c1{};
    int32_t result{};
    /// Index into polylines_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr PolylinesCase polylines_cases[] = {
    {"two paths",
     {polylines_surface, 0},
     {polylines_points, 0},
     {polylines_counts, 0},
     2,
     90u,
     {polylines_surface, 0},
     8,
     6,
     12,
     {polylines_out, 0},
     0,
     0,
     7,
     5,
     1,
     1,
     4,
     1,
     4,
     4,
     6,
     4,
     1,
     4,
     3,
     4,
     3,
     2,
     1,
     0,
     12},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PolylinesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PolylinesChange polylines_changes[] = {
    {polylines_out, 13, 0x5a},
    {polylines_out, 14, 0x5a},
    {polylines_out, 15, 0x5a},
    {polylines_out, 16, 0x5a},
    {polylines_out, 28, 0x5a},
    {polylines_out, 40, 0x5a},
    {polylines_out, 49, 0x5a},
    {polylines_out, 50, 0x5a},
    {polylines_out, 51, 0x5a},
    {polylines_out, 52, 0x5a},
    {polylines_out, 53, 0x5a},
    {polylines_out, 54, 0x5a},
};
// End of reference cases stpkpptsmh.

void check_recorded_core05_lines() {
    for (const auto& c : clip_line2_cases) {
        std::array<uint8_t, 96> frame{};
        auto surface = case_surface(c, frame);
        PictureRect segment{c.coords_x0, c.coords_y0, c.coords_x1, c.coords_y1};
        OA_CHECK(render_clip_line(surface, segment) == c.result);
        std::array<int32_t, 4> coords{segment.x1, segment.y1, segment.x2, segment.y2};
        const std::array<int32_t, 4> before{c.coords_x0, c.coords_y0, c.coords_x1, c.coords_y1};
        auto expected = before;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = clip_line2_changes[i];
            auto& word = expected[change.offset / 4];
            const auto shift = (change.offset % 4) * 8;
            word = static_cast<int32_t>(
                (static_cast<uint32_t>(word) & ~(0xffu << shift)) |
                (static_cast<uint32_t>(change.value) << shift)
            );
        }
        OA_CHECK(coords == expected);
    }
    for (const auto& c : clipped_line_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        auto surface = case_surface(c, frame);
        auto access = frame_access(frame);
        const auto before = frame;
        OA_CHECK(
            render_draw_clipped_line(access, surface, {c.x, c.y, c.end_x, c.end_y}, c.ink) ==
            c.result
        );
        check_frame(before, frame, clipped_line_changes, c.first_change, c.change_count);
    }
    for (const auto& c : clip_rect2_cases) {
        std::array<uint8_t, 96> frame{};
        auto surface = case_surface(c, frame);
        PictureRect rect{c.area_x1, c.area_y1, c.area_x2, c.area_y2};
        OA_CHECK(render_clip_rect(surface, rect) == c.result);
        std::array<int32_t, 4> values{rect.x1, rect.y1, rect.x2, rect.y2};
        const std::array<int32_t, 4> before{c.area_x1, c.area_y1, c.area_x2, c.area_y2};
        auto expected = before;
        for (uint32_t i = c.first_change; i < c.first_change + c.change_count; ++i) {
            const auto& change = clip_rect2_changes[i];
            auto& word = expected[change.offset / 4];
            const auto shift = (change.offset % 4) * 8;
            word = static_cast<int32_t>(
                (static_cast<uint32_t>(word) & ~(0xffu << shift)) |
                (static_cast<uint32_t>(change.value) << shift)
            );
        }
        OA_CHECK(values == expected);
    }
    for (const auto& c : fill_clipped_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        auto surface = case_surface(c, frame);
        auto access = frame_access(frame);
        const auto before = frame;
        OA_CHECK(
            render_fill_clipped_rect(
                access, surface, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
            ) == c.result
        );
        check_frame(before, frame, fill_clipped_changes, c.first_change, c.change_count);
    }
    for (const auto& c : stroke_edges_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        auto surface = case_surface(c, frame);
        auto access = frame_access(frame);
        const auto before = frame;
        OA_CHECK(
            render_stroke_rect_edges(
                access, surface, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
            ) == c.result
        );
        check_frame(before, frame, stroke_edges_changes, c.first_change, c.change_count);
    }
    for (const auto& c : paint_clipped_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        PictureSurface surface{};
        surface.width = c.surface_width;
        surface.height = 3;
        surface.pitch = c.surface_pitch;
        surface.clip = {c.surface_clip_x1, c.surface_clip_y1, c.surface_clip_x2, c.surface_clip_y2};
        PictureAccess access{};
        access.context = frame.data();
        access.resolve = [](void* context, PictureReference reference) {
            return static_cast<uint8_t*>(context) + (reference == 3 ? 0 : 48);
        };
        const auto before = frame;
        OA_CHECK(
            render_paint_clipped_rect(
                access, surface, {c.area_x1, c.area_y1, c.area_x2, c.area_y2}, c.ink
            ) == c.result
        );
        check_frame(before, frame, paint_clipped_changes, c.first_change, c.change_count);
    }
    for (const auto& c : polyline_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        auto surface = case_surface(c, frame);
        auto access = frame_access(frame);
        const PicturePoint points[4] = {
            {c.points_x0, c.points_y0},
            {c.points_x1, c.points_y1},
            {c.points_x2, c.points_y2},
            {c.points_x3, c.points_y3}
        };
        const auto before = frame;
        OA_CHECK(render_draw_polyline(surface, points, c.count, c.ink, access) == c.result);
        check_frame(before, frame, polyline_changes, c.first_change, c.change_count);
    }
    for (const auto& c : polylines_cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        auto surface = case_surface(c, frame);
        auto access = frame_access(frame);
        const PicturePoint points[6] = {
            {c.points_x0, c.points_y0},
            {c.points_x1, c.points_y1},
            {c.points_x2, c.points_y2},
            {c.points_x3, c.points_y3},
            {c.points_x4, c.points_y4},
            {c.points_x5, c.points_y5}
        };
        const int32_t counts[2] = {c.counts_c0, c.counts_c1};
        const auto before = frame;
        OA_CHECK(
            render_draw_polylines(surface, points, counts, c.count, c.ink, access) == c.result
        );
        check_frame(before, frame, polylines_changes, c.first_change, c.change_count);
    }
}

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
    {{surface_dot_surface, 0},
     0,
     0,
     2542711075u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     0,
     0},
    {{surface_dot_surface, 0},
     1,
     1,
     395846054u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     0,
     1},
    {{surface_dot_surface, 0},
     6,
     4,
     41971699u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     1,
     1},
    {{surface_dot_surface, 0},
     6,
     5,
     1435557293u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     2,
     0},
    {{surface_dot_surface, 0},
     0,
     2,
     3334095905u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     2,
     0},
    {{surface_dot_surface, 0},
     7,
     4,
     854441900u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     2,
     0},
    {{surface_dot_surface, 0},
     3,
     0,
     958539213u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     2,
     0},
    {{surface_dot_surface, 0},
     3,
     2,
     3351825602u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     2,
     1},
    {{surface_dot_surface, 0},
     1,
     4,
     1092089011u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     3,
     1},
    {{surface_dot_surface, 0},
     6,
     1,
     2982649460u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     4,
     1},
    {{surface_dot_surface, 0},
     -1,
     2,
     2093557687u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     5,
     0},
    {{surface_dot_surface, 0},
     3,
     -1,
     1693672018u,
     {8, 6, 10},
     {surface_dot_pixels, 0},
     {1, 1, 6, 4},
     1u,
     5,
     0},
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
    "render_draw_lut_line",
    "render_remap_rect_lut",
    "render_stroke_rect",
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
    check_recorded_core05_lines();
    {
        // The blend line clips with the shared clip and remaps through
        // the alpha table: a clipped-away line draws nothing.
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        PictureSurface surface{};
        surface.width = 8;
        surface.height = 6;
        surface.pitch = 12;
        surface.clip = {1, 1, 6, 4};
        auto access = frame_access(frame);
        std::array<uint8_t, 256> alpha{};
        for (size_t i = 0; i < alpha.size(); ++i)
            alpha[i] = static_cast<uint8_t>(i + 1);
        palette::Set tables{};
        tables.alpha = alpha.data();
        const auto before = frame;
        OA_CHECK(render_draw_other_lut_line(surface, {0, 2}, {0, 3}, 0, tables, access) == 0);
        OA_CHECK(frame == before);
        OA_CHECK(render_draw_other_lut_line(surface, {2, 2}, {5, 2}, 0, tables, access) == 1);
        OA_CHECK(frame[2 * 12 + 2] == static_cast<uint8_t>(before[2 * 12 + 2] + 1));
    }
}
