// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed samples, strict polygon edges and the drawing requests of open paths,
// table lines, rectangles, circles and fitted text.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/present/drawing/fnt.hpp"
#include "oa/present/drawing/indexed.hpp"
#include "oa/present/drawing/rings.hpp"
#include "oa/test/check.hpp"
#include "picture_cases.hpp"

#include <algorithm>
#include <array>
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

// Reference cases, generated: set ttwqjpzkzq, 7 cases. Do not edit by hand.
enum LightPathBuffer : int8_t {
    light_path_surface,
    light_path_out,
    light_path_display,
    light_path_light
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LightPathRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LightPathCase {
    const char* name{};
    LightPathRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t level{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    LightPathRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    LightPathRef display_light{};
    int32_t result{};
    /// Index into light_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into light_path_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LightPathCase light_path_cases[] = {
    {"across", {light_path_surface, 0}, 9, 2, -2, 2, 3, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,        {light_path_light, 128}, 1, 0, 6,  0, 1},
    {"vertical", {light_path_surface, 0}, 2, 5, 2, 0, 1, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,          {light_path_light, 128}, 1, 6, 4, 1, 1},
    {"shallow", {light_path_surface, 0}, 1, 1,  6, 3, 2, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,         {light_path_light, 128}, 1, 10, 3, 2, 1},
    {"steep", {light_path_surface, 0}, 5, 1,  4, 4, 2, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,       {light_path_light, 128}, 1, 13, 4, 3, 1},
    {"up", {light_path_surface, 0}, 1, 4,  4, 1, 0, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,    {light_path_light, 128}, 1, 17, 4, 4, 1},
    {"point", {light_path_surface, 0}, 3, 2,  3, 2, 31, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,       {light_path_light, 128}, 1, 21, 1, 5, 1},
    {"away", {light_path_surface, 0}, 0, 5,  0, 0, 2, 8, 6, 12, {light_path_out, 0}, 1, 1, 6,
     4,      {light_path_light, 128}, 0, 22, 0, 6, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LightPathChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LightPathChange light_path_changes[] = {
    {light_path_out, 25, 0x5f}, {light_path_out, 26, 0x3c}, {light_path_out, 27, 0x19},
    {light_path_out, 28, 0xf6}, {light_path_out, 29, 0xc0}, {light_path_out, 30, 0x9d},
    {light_path_out, 10, 0x46}, {light_path_out, 22, 0xa2}, {light_path_out, 34, 0xeb},
    {light_path_out, 46, 0x47}, {light_path_out, 13, 0x3a}, {light_path_out, 25, 0xd3},
    {light_path_out, 37, 0x92}, {light_path_out, 14, 0xba}, {light_path_out, 27, 0x06},
    {light_path_out, 39, 0x62}, {light_path_out, 52, 0x9b}, {light_path_out, 13, 0xca},
    {light_path_out, 25, 0x26}, {light_path_out, 37, 0x82}, {light_path_out, 49, 0xcb},
    {light_path_out, 19, 0x32},
};

enum LightPathCalled : uint8_t { light_path_calls_palette };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LightPathCall {
    LightPathCalled called{};
    uint8_t argument_count{};
    LightPathRef arguments[1]{};
    LightPathRef result{};
};

inline constexpr LightPathCall light_path_calls[] = {
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
    {light_path_calls_palette, 0, {}, {light_path_display, 0}},
};
// End of reference cases ttwqjpzkzq.

// Reference cases, generated: set qwktmmyvxv, 10 cases. Do not edit by hand.
enum ToneBuffer : int8_t {
    tone_surface,
    tone_out,
    tone_area,
    tone_display,
    tone_shade,
    tone_light
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ToneRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ToneCase {
    const char* name{};
    ToneRef surface_arg{};
    ToneRef area_arg{};
    int32_t level{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ToneRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    ToneRef display_shade{};
    ToneRef display_light{};
    int32_t display_width{};
    int32_t display_height{};
    int32_t result{};
    /// Index into tone_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into tone_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr ToneCase tone_cases[] = {
    {"all sides",
     {tone_surface, 0},
     {tone_area, 0},
     -33,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     -4,
     -3,
     9,
     8,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     0,
     24,
     0,
     1},
    {"darkest",
     {tone_surface, 0},
     {tone_area, 0},
     -32,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     24,
     16,
     1,
     1},
    {"shade",
     {tone_surface, 0},
     {tone_area, 0},
     -31,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     40,
     16,
     2,
     1},
    {"last shade",
     {tone_surface, 0},
     {tone_area, 0},
     -1,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     56,
     16,
     3,
     1},
    {"light",
     {tone_surface, 0},
     {tone_area, 0},
     0,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     72,
     16,
     4,
     1},
    {"brightest",
     {tone_surface, 0},
     {tone_area, 0},
     31,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     88,
     16,
     5,
     1},
    {"above",
     {tone_surface, 0},
     {tone_area, 0},
     32,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     104,
     16,
     6,
     1},
    {"display",
     {tone_surface, 0},
     {-1, 0},
     2,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     0,
     0,
     0,
     0,
     {tone_shade, 128},
     {tone_light, 128},
     4,
     3,
     1,
     120,
     12,
     7,
     1},
    {"outside missing",
     {tone_surface, 0},
     {tone_area, 0},
     0,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     8,
     1,
     10,
     3,
     {tone_shade, 128},
     {-1, 0},
     4,
     3,
     1,
     132,
     0,
     8,
     1},
    {"missing",
     {tone_surface, 0},
     {tone_area, 0},
     0,
     8,
     6,
     12,
     {tone_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {tone_shade, 128},
     {-1, 0},
     4,
     3,
     0,
     132,
     0,
     9,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ToneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ToneChange tone_changes[] = {
    {tone_out, 9, 0xf9},  {tone_out, 10, 0xd6}, {tone_out, 11, 0xb3}, {tone_out, 12, 0x90},
    {tone_out, 13, 0x6d}, {tone_out, 14, 0x4a}, {tone_out, 17, 0xe1}, {tone_out, 18, 0xbe},
    {tone_out, 19, 0x9b}, {tone_out, 20, 0x78}, {tone_out, 21, 0x55}, {tone_out, 22, 0x32},
    {tone_out, 25, 0xc9}, {tone_out, 26, 0xa6}, {tone_out, 27, 0x83}, {tone_out, 28, 0x60},
    {tone_out, 29, 0x3d}, {tone_out, 30, 0x1a}, {tone_out, 33, 0xb1}, {tone_out, 34, 0x8e},
    {tone_out, 35, 0x6b}, {tone_out, 36, 0x48}, {tone_out, 37, 0x25}, {tone_out, 38, 0x02},
    {tone_out, 10, 0xd6}, {tone_out, 11, 0xb3}, {tone_out, 12, 0x90}, {tone_out, 13, 0x6d},
    {tone_out, 18, 0xbe}, {tone_out, 19, 0x9b}, {tone_out, 20, 0x78}, {tone_out, 21, 0x55},
    {tone_out, 26, 0xa6}, {tone_out, 27, 0x83}, {tone_out, 28, 0x60}, {tone_out, 29, 0x3d},
    {tone_out, 34, 0x8e}, {tone_out, 35, 0x6b}, {tone_out, 36, 0x48}, {tone_out, 37, 0x25},
    {tone_out, 10, 0xe9}, {tone_out, 11, 0xc6}, {tone_out, 12, 0xa3}, {tone_out, 13, 0x80},
    {tone_out, 18, 0xd1}, {tone_out, 19, 0xae}, {tone_out, 20, 0x8b}, {tone_out, 21, 0x68},
    {tone_out, 26, 0xb9}, {tone_out, 27, 0x96}, {tone_out, 28, 0x73}, {tone_out, 29, 0x50},
    {tone_out, 34, 0xa1}, {tone_out, 35, 0x7e}, {tone_out, 36, 0x5b}, {tone_out, 37, 0x38},
    {tone_out, 10, 0x23}, {tone_out, 11, 0x00}, {tone_out, 12, 0xdd}, {tone_out, 13, 0xba},
    {tone_out, 18, 0x0b}, {tone_out, 19, 0xe8}, {tone_out, 20, 0xc5}, {tone_out, 21, 0xa2},
    {tone_out, 26, 0xf3}, {tone_out, 27, 0xd0}, {tone_out, 28, 0xad}, {tone_out, 29, 0x8a},
    {tone_out, 34, 0xdb}, {tone_out, 35, 0xb8}, {tone_out, 36, 0x95}, {tone_out, 37, 0x72},
    {tone_out, 10, 0x20}, {tone_out, 11, 0xfd}, {tone_out, 12, 0xda}, {tone_out, 13, 0xb7},
    {tone_out, 18, 0x08}, {tone_out, 19, 0xe5}, {tone_out, 20, 0xc2}, {tone_out, 21, 0x9f},
    {tone_out, 26, 0xf0}, {tone_out, 27, 0xcd}, {tone_out, 28, 0xaa}, {tone_out, 29, 0x87},
    {tone_out, 34, 0xd8}, {tone_out, 35, 0xb5}, {tone_out, 36, 0x92}, {tone_out, 37, 0x6f},
    {tone_out, 10, 0x6d}, {tone_out, 11, 0x4a}, {tone_out, 12, 0x27}, {tone_out, 13, 0x04},
    {tone_out, 18, 0x55}, {tone_out, 19, 0x32}, {tone_out, 20, 0x0f}, {tone_out, 21, 0xec},
    {tone_out, 26, 0x3d}, {tone_out, 27, 0x1a}, {tone_out, 28, 0xf7}, {tone_out, 29, 0xd4},
    {tone_out, 34, 0x25}, {tone_out, 35, 0x02}, {tone_out, 36, 0xdf}, {tone_out, 37, 0xbc},
    {tone_out, 10, 0x6d}, {tone_out, 11, 0x4a}, {tone_out, 12, 0x27}, {tone_out, 13, 0x04},
    {tone_out, 18, 0x55}, {tone_out, 19, 0x32}, {tone_out, 20, 0x0f}, {tone_out, 21, 0xec},
    {tone_out, 26, 0x3d}, {tone_out, 27, 0x1a}, {tone_out, 28, 0xf7}, {tone_out, 29, 0xd4},
    {tone_out, 34, 0x25}, {tone_out, 35, 0x02}, {tone_out, 36, 0xdf}, {tone_out, 37, 0xbc},
    {tone_out, 9, 0x69},  {tone_out, 10, 0x46}, {tone_out, 11, 0x23}, {tone_out, 12, 0x00},
    {tone_out, 17, 0x51}, {tone_out, 18, 0x2e}, {tone_out, 19, 0x0b}, {tone_out, 20, 0xe8},
    {tone_out, 25, 0x39}, {tone_out, 26, 0x16}, {tone_out, 27, 0xf3}, {tone_out, 28, 0xd0},
};

enum ToneCalled : uint8_t { tone_calls_palette };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct ToneCall {
    ToneCalled called{};
    uint8_t argument_count{};
    ToneRef arguments[1]{};
    ToneRef result{};
};

inline constexpr ToneCall tone_calls[] = {
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
    {tone_calls_palette, 0, {}, {tone_display, 0}},
};
// End of reference cases qwktmmyvxv.

// Reference cases, generated: set tmjkvwmmrx, 4 cases. Do not edit by hand.
enum LightBoxBuffer : int8_t {
    light_box_surface,
    light_box_out,
    light_box_area,
    light_box_display,
    light_box_light
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LightBoxRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LightBoxCase {
    const char* name{};
    LightBoxRef surface_arg{};
    LightBoxRef area_arg{};
    int32_t level{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    LightBoxRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    LightBoxRef display_light{};
    LightBoxRef active{};
    int32_t result{};
    /// Index into light_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr LightBoxCase light_box_cases[] = {
    {"corners",
     {light_box_surface, 0},
     {light_box_area, 0},
     1,
     8,
     6,
     12,
     {light_box_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     {light_box_light, 128},
     {light_box_display, 0},
     1,
     0,
     16},
    {"clipped",
     {light_box_surface, 0},
     {light_box_area, 0},
     3,
     8,
     6,
     12,
     {light_box_out, 0},
     1,
     1,
     6,
     4,
     0,
     2,
     5,
     6,
     {light_box_light, 128},
     {light_box_display, 0},
     1,
     16,
     8},
    {"away",
     {light_box_surface, 0},
     {light_box_area, 0},
     2,
     8,
     6,
     12,
     {light_box_out, 0},
     1,
     1,
     6,
     4,
     8,
     1,
     10,
     3,
     {light_box_light, 128},
     {light_box_display, 0},
     1,
     24,
     0},
    {"point",
     {light_box_surface, 0},
     {light_box_area, 0},
     0,
     8,
     6,
     12,
     {light_box_out, 0},
     1,
     1,
     6,
     4,
     3,
     2,
     3,
     2,
     {light_box_light, 128},
     {light_box_display, 0},
     1,
     24,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LightBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LightBoxChange light_box_changes[] = {
    {light_box_out, 10, 0x46}, {light_box_out, 13, 0xdd}, {light_box_out, 14, 0xa7},
    {light_box_out, 15, 0x84}, {light_box_out, 16, 0x61}, {light_box_out, 17, 0x3e},
    {light_box_out, 22, 0xa2}, {light_box_out, 25, 0x39}, {light_box_out, 34, 0xeb},
    {light_box_out, 37, 0x95}, {light_box_out, 46, 0x47}, {light_box_out, 49, 0xde},
    {light_box_out, 50, 0xbb}, {light_box_out, 51, 0xab}, {light_box_out, 52, 0x88},
    {light_box_out, 53, 0x65}, {light_box_out, 21, 0xeb}, {light_box_out, 25, 0x5f},
    {light_box_out, 26, 0x3c}, {light_box_out, 27, 0x19}, {light_box_out, 28, 0xf6},
    {light_box_out, 29, 0xc0}, {light_box_out, 33, 0x34}, {light_box_out, 45, 0x90},
    {light_box_out, 19, 0x45},
};
// End of reference cases tmjkvwmmrx.

// Reference cases, generated: set yrghmmmwkt, 3 cases. Do not edit by hand.
enum GrayBoxBuffer : int8_t {
    gray_box_surface,
    gray_box_out,
    gray_box_area,
    gray_box_display,
    gray_box_gray
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct GrayBoxRef {
    int8_t buffer{};
    int64_t offset{};
};

struct GrayBoxCase {
    const char* name{};
    GrayBoxRef surface_arg{};
    GrayBoxRef area_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    GrayBoxRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    GrayBoxRef display_gray{};
    int32_t result{};
    /// Index into gray_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into gray_box_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr GrayBoxCase gray_box_cases[] = {
    {"all sides",
     {gray_box_surface, 0},
     {gray_box_area, 0},
     8,
     6,
     12,
     {gray_box_out, 0},
     1,
     1,
     6,
     4,
     -4,
     -3,
     9,
     8,
     {gray_box_gray, 0},
     1,
     0,
     24,
     0,
     1},
    {"aligned gray",
     {gray_box_surface, 0},
     {gray_box_area, 0},
     8,
     6,
     12,
     {gray_box_out, 0},
     0,
     1,
     7,
     4,
     0,
     1,
     7,
     3,
     {gray_box_gray, 0},
     1,
     24,
     24,
     1,
     1},
    {"away",
     {gray_box_surface, 0},
     {gray_box_area, 0},
     8,
     6,
     12,
     {gray_box_out, 0},
     1,
     1,
     6,
     4,
     8,
     1,
     10,
     3,
     {gray_box_gray, 0},
     0,
     48,
     0,
     2,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct GrayBoxChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr GrayBoxChange gray_box_changes[] = {
    {gray_box_out, 13, 0x8d}, {gray_box_out, 14, 0x6a}, {gray_box_out, 15, 0x47},
    {gray_box_out, 16, 0x24}, {gray_box_out, 17, 0x01}, {gray_box_out, 18, 0xde},
    {gray_box_out, 25, 0xe9}, {gray_box_out, 26, 0xc6}, {gray_box_out, 27, 0xa3},
    {gray_box_out, 28, 0x80}, {gray_box_out, 29, 0x5d}, {gray_box_out, 30, 0x3a},
    {gray_box_out, 37, 0x45}, {gray_box_out, 38, 0x22}, {gray_box_out, 39, 0xff},
    {gray_box_out, 40, 0xdc}, {gray_box_out, 41, 0xb9}, {gray_box_out, 42, 0x96},
    {gray_box_out, 49, 0xa1}, {gray_box_out, 50, 0x7e}, {gray_box_out, 51, 0x5b},
    {gray_box_out, 52, 0x38}, {gray_box_out, 53, 0x15}, {gray_box_out, 54, 0xf2},
    {gray_box_out, 12, 0xb0}, {gray_box_out, 13, 0x8d}, {gray_box_out, 14, 0x6a},
    {gray_box_out, 15, 0x47}, {gray_box_out, 16, 0x24}, {gray_box_out, 17, 0x01},
    {gray_box_out, 18, 0xde}, {gray_box_out, 19, 0xbb}, {gray_box_out, 24, 0x0c},
    {gray_box_out, 25, 0xe9}, {gray_box_out, 26, 0xc6}, {gray_box_out, 27, 0xa3},
    {gray_box_out, 28, 0x80}, {gray_box_out, 29, 0x5d}, {gray_box_out, 30, 0x3a},
    {gray_box_out, 31, 0x17}, {gray_box_out, 36, 0x68}, {gray_box_out, 37, 0x45},
    {gray_box_out, 38, 0x22}, {gray_box_out, 39, 0xff}, {gray_box_out, 40, 0xdc},
    {gray_box_out, 41, 0xb9}, {gray_box_out, 42, 0x96}, {gray_box_out, 43, 0x73},
};

enum GrayBoxCalled : uint8_t { gray_box_calls_palette };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct GrayBoxCall {
    GrayBoxCalled called{};
    uint8_t argument_count{};
    GrayBoxRef arguments[1]{};
    GrayBoxRef result{};
};

inline constexpr GrayBoxCall gray_box_calls[] = {
    {gray_box_calls_palette, 0, {}, {gray_box_display, 0}},
    {gray_box_calls_palette, 0, {}, {gray_box_display, 0}},
    {gray_box_calls_palette, 0, {}, {gray_box_display, 0}},
};
// End of reference cases yrghmmmwkt.

// Reference cases, generated: set pgwzyqxjwr, 6 cases. Do not edit by hand.
enum CheckerBuffer : int8_t { checker_surface, checker_out, checker_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckerRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckerCase {
    const char* name{};
    CheckerRef surface_arg{};
    CheckerRef area_arg{};
    int32_t phase{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    CheckerRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into checker_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr CheckerCase checker_cases[] = {
    {"all sides",
     {checker_surface, 0},
     {checker_area, 0},
     0,
     8,
     6,
     12,
     {checker_out, 0},
     1,
     1,
     6,
     4,
     -4,
     -3,
     9,
     8,
     1,
     0,
     14},
    {"odd",
     {checker_surface, 0},
     {checker_area, 0},
     1,
     8,
     6,
     12,
     {checker_out, 0},
     1,
     1,
     6,
     4,
     2,
     1,
     5,
     4,
     1,
     14,
     12},
    {"narrow",
     {checker_surface, 0},
     {checker_area, 0},
     0,
     8,
     6,
     12,
     {checker_out, 0},
     1,
     1,
     6,
     4,
     1,
     1,
     1,
     1,
     1,
     26,
     2},
    {"end aligned",
     {checker_surface, 0},
     {checker_area, 0},
     2147483647,
     8,
     6,
     12,
     {checker_out, 0},
     1,
     1,
     6,
     4,
     3,
     1,
     4,
     2,
     1,
     28,
     2},
    {"away",
     {checker_surface, 0},
     {checker_area, 0},
     0,
     8,
     6,
     12,
     {checker_out, 0},
     1,
     1,
     6,
     4,
     8,
     1,
     10,
     3,
     0,
     30,
     0},
    {"last row padded",
     {checker_surface, 0},
     {checker_area, 0},
     1,
     6,
     6,
     6,
     {checker_out, 0},
     1,
     1,
     5,
     5,
     1,
     5,
     5,
     5,
     1,
     30,
     3},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckerChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckerChange checker_changes[] = {
    {checker_out, 13, 0x00}, {checker_out, 15, 0x00}, {checker_out, 17, 0x00},
    {checker_out, 19, 0x00}, {checker_out, 26, 0x00}, {checker_out, 28, 0x00},
    {checker_out, 30, 0x00}, {checker_out, 37, 0x00}, {checker_out, 39, 0x00},
    {checker_out, 41, 0x00}, {checker_out, 43, 0x00}, {checker_out, 50, 0x00},
    {checker_out, 52, 0x00}, {checker_out, 54, 0x00}, {checker_out, 14, 0x00},
    {checker_out, 16, 0x00}, {checker_out, 18, 0x00}, {checker_out, 27, 0x00},
    {checker_out, 29, 0x00}, {checker_out, 31, 0x00}, {checker_out, 38, 0x00},
    {checker_out, 40, 0x00}, {checker_out, 42, 0x00}, {checker_out, 51, 0x00},
    {checker_out, 53, 0x00}, {checker_out, 55, 0x00}, {checker_out, 13, 0x00},
    {checker_out, 15, 0x00}, {checker_out, 16, 0x00}, {checker_out, 27, 0x00},
    {checker_out, 32, 0x00}, {checker_out, 34, 0x00}, {checker_out, 36, 0x00},
};
// End of reference cases pgwzyqxjwr.

// Reference cases, generated: set vzrxzpnmjq, 1 case. Do not edit by hand.
enum CheckerClipBuffer : int8_t { checker_clip_surface, checker_clip_out, checker_clip_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct CheckerClipRef {
    int8_t buffer{};
    int64_t offset{};
};

struct CheckerClipCase {
    const char* name{};
    CheckerClipRef surface_arg{};
    CheckerClipRef area_arg{};
    int32_t phase{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    CheckerClipRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into checker_clip_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into checker_clip_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr CheckerClipCase checker_clip_cases[] = {
    {"narrow",
     {checker_clip_surface, 0},
     {checker_clip_area, 0},
     0,
     8,
     6,
     12,
     {checker_clip_out, 0},
     1,
     1,
     6,
     4,
     1,
     1,
     1,
     1,
     1,
     0,
     2,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct CheckerClipChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr CheckerClipChange checker_clip_changes[] = {
    {checker_clip_out, 13, 0x00},
    {checker_clip_out, 15, 0x00},
};

enum CheckerClipCalled : uint8_t { checker_clip_calls_clip };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct CheckerClipCall {
    CheckerClipCalled called{};
    uint8_t argument_count{};
    CheckerClipRef arguments[2]{};
    CheckerClipRef result{};
};

inline constexpr CheckerClipCall checker_clip_calls[] = {
    {checker_clip_calls_clip, 2, {{checker_clip_surface, 0}, {-2, 0}}, {-1, 1}},
};
// End of reference cases vzrxzpnmjq.

// Reference cases, generated: set zkmvmkrzws, 4 cases. Do not edit by hand.
enum SolidRingBuffer : int8_t { solid_ring_surface, solid_ring_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SolidRingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SolidRingCase {
    const char* name{};
    SolidRingRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    SolidRingRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    /// Index into solid_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SolidRingCase solid_ring_cases[] = {
    {"round",
     {solid_ring_surface, 0},
     4,
     3,
     2,
     370u,
     8,
     6,
     12,
     {solid_ring_out, 0},
     1,
     1,
     6,
     4,
     0,
     13},
    {"clipped",
     {solid_ring_surface, 0},
     2,
     1,
     3,
     81u,
     8,
     6,
     12,
     {solid_ring_out, 0},
     1,
     1,
     6,
     4,
     13,
     6},
    {"point",
     {solid_ring_surface, 0},
     3,
     3,
     0,
     15u,
     8,
     6,
     12,
     {solid_ring_out, 0},
     1,
     1,
     6,
     4,
     19,
     1},
    {"away",
     {solid_ring_surface, 0},
     15,
     2,
     1,
     81u,
     8,
     6,
     12,
     {solid_ring_out, 0},
     1,
     1,
     6,
     4,
     20,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SolidRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SolidRingChange solid_ring_changes[] = {
    {solid_ring_out, 15, 0x72}, {solid_ring_out, 16, 0x72}, {solid_ring_out, 17, 0x72},
    {solid_ring_out, 26, 0x72}, {solid_ring_out, 27, 0x72}, {solid_ring_out, 29, 0x72},
    {solid_ring_out, 30, 0x72}, {solid_ring_out, 38, 0x72}, {solid_ring_out, 42, 0x72},
    {solid_ring_out, 50, 0x72}, {solid_ring_out, 51, 0x72}, {solid_ring_out, 53, 0x72},
    {solid_ring_out, 54, 0x72}, {solid_ring_out, 17, 0x51}, {solid_ring_out, 29, 0x51},
    {solid_ring_out, 40, 0x51}, {solid_ring_out, 49, 0x51}, {solid_ring_out, 50, 0x51},
    {solid_ring_out, 51, 0x51}, {solid_ring_out, 39, 0x0f},
};
// End of reference cases zkmvmkrzws.

// Reference cases, generated: set xgwqvjwvtr, 4 cases. Do not edit by hand.
enum BrokenRingBuffer : int8_t { broken_ring_surface, broken_ring_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BrokenRingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BrokenRingCase {
    const char* name{};
    BrokenRingRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    int32_t segments{};
    int32_t phase{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    BrokenRingRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    /// Index into broken_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr BrokenRingCase broken_ring_cases[] = {
    {"odd",
     {broken_ring_surface, 0},
     4,
     3,
     2,
     370u,
     8,
     1,
     8,
     6,
     12,
     {broken_ring_out, 0},
     1,
     1,
     6,
     4,
     0,
     7},
    {"even",
     {broken_ring_surface, 0},
     4,
     3,
     2,
     370u,
     8,
     0,
     8,
     6,
     12,
     {broken_ring_out, 0},
     1,
     1,
     6,
     4,
     7,
     7},
    {"partial",
     {broken_ring_surface, 0},
     2,
     1,
     3,
     81u,
     7,
     2147483647,
     8,
     6,
     12,
     {broken_ring_out, 0},
     1,
     1,
     6,
     4,
     14,
     4},
    {"one",
     {broken_ring_surface, 0},
     3,
     2,
     2,
     42u,
     1,
     0,
     8,
     6,
     12,
     {broken_ring_out, 0},
     1,
     1,
     6,
     4,
     18,
     0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct BrokenRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr BrokenRingChange broken_ring_changes[] = {
    {broken_ring_out, 16, 0x72},
    {broken_ring_out, 27, 0x72},
    {broken_ring_out, 29, 0x72},
    {broken_ring_out, 38, 0x72},
    {broken_ring_out, 42, 0x72},
    {broken_ring_out, 51, 0x72},
    {broken_ring_out, 53, 0x72},
    {broken_ring_out, 16, 0x72},
    {broken_ring_out, 27, 0x72},
    {broken_ring_out, 29, 0x72},
    {broken_ring_out, 38, 0x72},
    {broken_ring_out, 42, 0x72},
    {broken_ring_out, 51, 0x72},
    {broken_ring_out, 53, 0x72},
    {broken_ring_out, 17, 0x51},
    {broken_ring_out, 29, 0x51},
    {broken_ring_out, 40, 0x51},
    {broken_ring_out, 49, 0x51},
};
// End of reference cases xgwqvjwvtr.

// Reference cases, generated: set kqzsshnvqp, 1 case. Do not edit by hand.
enum ReverseRingBuffer : int8_t { reverse_ring_surface, reverse_ring_out };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ReverseRingRef {
    int8_t buffer{};
    int64_t offset{};
};

struct ReverseRingCase {
    const char* name{};
    ReverseRingRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    int32_t segments{};
    int32_t phase{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    ReverseRingRef surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    /// Index into reverse_ring_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr ReverseRingCase reverse_ring_cases[] = {
    {"negative",
     {reverse_ring_surface, 0},
     3,
     2,
     2,
     42u,
     -1,
     1,
     8,
     6,
     12,
     {reverse_ring_out, 0},
     1,
     1,
     6,
     4,
     0,
     1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ReverseRingChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr ReverseRingChange reverse_ring_changes[] = {
    {reverse_ring_out, 29, 0x2a},
};
// End of reference cases kqzsshnvqp.

// Reference cases, generated: set mmhgqnrprq, 1 case. Do not edit by hand.
enum BoxEdgesBuffer : int8_t { box_edges_surface, box_edges_area };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BoxEdgesRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BoxEdgesCase {
    const char* name{};
    BoxEdgesRef surface_arg{};
    BoxEdgesRef area_arg{};
    int32_t level{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    int32_t result{};
    /// Index into box_edges_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BoxEdgesCase box_edges_cases[] = {
    {"order", {box_edges_surface, 0}, {box_edges_area, 0}, 3, 2, 1, 5, 4, 1, 0, 4},
};

enum BoxEdgesCalled : uint8_t { box_edges_calls_line };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BoxEdgesCall {
    BoxEdgesCalled called{};
    uint8_t argument_count{};
    BoxEdgesRef arguments[6]{};
    BoxEdgesRef result{};
};

inline constexpr BoxEdgesCall box_edges_calls[] = {
    {box_edges_calls_line,
     6,
     {{box_edges_surface, 0}, {-1, 2}, {-1, 1}, {-1, 5}, {-1, 1}, {-1, 3}},
     {-1, 1}},
    {box_edges_calls_line,
     6,
     {{box_edges_surface, 0}, {-1, 5}, {-1, 1}, {-1, 5}, {-1, 4}, {-1, 3}},
     {-1, 1}},
    {box_edges_calls_line,
     6,
     {{box_edges_surface, 0}, {-1, 2}, {-1, 4}, {-1, 5}, {-1, 4}, {-1, 3}},
     {-1, 1}},
    {box_edges_calls_line,
     6,
     {{box_edges_surface, 0}, {-1, 2}, {-1, 1}, {-1, 2}, {-1, 4}, {-1, 3}},
     {-1, 1}},
};
// End of reference cases mmhgqnrprq.

// Reference cases, generated: set xytxysxzys, 1 case. Do not edit by hand.
enum SolidChordsBuffer : int8_t { solid_chords_surface };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SolidChordsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SolidChordsCase {
    const char* name{};
    SolidChordsRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    /// Index into solid_chords_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr SolidChordsCase solid_chords_cases[] = {
    {"wrapped centre", {solid_chords_surface, 0}, 2147483640, 3, 20, 267u, 0, 32},
};

enum SolidChordsCalled : uint8_t { solid_chords_calls_line };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SolidChordsCall {
    SolidChordsCalled called{};
    uint8_t argument_count{};
    SolidChordsRef arguments[6]{};
    SolidChordsRef result{};
};

inline constexpr SolidChordsCall solid_chords_calls[] = {
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483660}, {-1, 3}, {-1, 2147483660}, {-1, 7}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483660}, {-1, 7}, {-1, 2147483658}, {-1, 11}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483658}, {-1, 11}, {-1, 2147483657}, {-1, 14}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483657}, {-1, 14}, {-1, 2147483654}, {-1, 17}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483654}, {-1, 17}, {-1, 2147483651}, {-1, 20}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483651}, {-1, 20}, {-1, 2147483648}, {-1, 21}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483648}, {-1, 21}, {-1, 2147483644}, {-1, 23}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483644}, {-1, 23}, {-1, 2147483640}, {-1, 23}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483640}, {-1, 23}, {-1, 2147483636}, {-1, 23}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483636}, {-1, 23}, {-1, 2147483632}, {-1, 21}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483632}, {-1, 21}, {-1, 2147483629}, {-1, 20}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483629}, {-1, 20}, {-1, 2147483626}, {-1, 17}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483626}, {-1, 17}, {-1, 2147483623}, {-1, 14}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483623}, {-1, 14}, {-1, 2147483622}, {-1, 11}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483622}, {-1, 11}, {-1, 2147483620}, {-1, 7}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0}, {-1, 2147483620}, {-1, 7}, {-1, 2147483620}, {-1, 3}, {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483620},
      {-1, 3},
      {-1, 2147483620},
      {-1, 4294967295},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483620},
      {-1, 4294967295},
      {-1, 2147483622},
      {-1, 4294967291},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483622},
      {-1, 4294967291},
      {-1, 2147483623},
      {-1, 4294967288},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483623},
      {-1, 4294967288},
      {-1, 2147483626},
      {-1, 4294967285},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483626},
      {-1, 4294967285},
      {-1, 2147483629},
      {-1, 4294967282},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483629},
      {-1, 4294967282},
      {-1, 2147483632},
      {-1, 4294967281},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483632},
      {-1, 4294967281},
      {-1, 2147483636},
      {-1, 4294967279},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483636},
      {-1, 4294967279},
      {-1, 2147483640},
      {-1, 4294967279},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483640},
      {-1, 4294967279},
      {-1, 2147483644},
      {-1, 4294967279},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483644},
      {-1, 4294967279},
      {-1, 2147483648},
      {-1, 4294967281},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483648},
      {-1, 4294967281},
      {-1, 2147483651},
      {-1, 4294967282},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483651},
      {-1, 4294967282},
      {-1, 2147483654},
      {-1, 4294967285},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483654},
      {-1, 4294967285},
      {-1, 2147483657},
      {-1, 4294967288},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483657},
      {-1, 4294967288},
      {-1, 2147483658},
      {-1, 4294967291},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483658},
      {-1, 4294967291},
      {-1, 2147483660},
      {-1, 4294967295},
      {-1, 267}},
     {-1, 1}},
    {solid_chords_calls_line,
     6,
     {{solid_chords_surface, 0},
      {-1, 2147483660},
      {-1, 4294967295},
      {-1, 2147483660},
      {-1, 3},
      {-1, 267}},
     {-1, 1}},
};
// End of reference cases xytxysxzys.

// Reference cases, generated: set wjrmzytmkv, 2 cases. Do not edit by hand.
enum BrokenChordsBuffer : int8_t { broken_chords_surface };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct BrokenChordsRef {
    int8_t buffer{};
    int64_t offset{};
};

struct BrokenChordsCase {
    const char* name{};
    BrokenChordsRef surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    int32_t segments{};
    int32_t phase{};
    /// Index into broken_chords_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr BrokenChordsCase broken_chords_cases[] = {
    {"uneven step", {broken_chords_surface, 0}, 4, 3, 93, 370u, 7, 2147483647, 0, 4},
    {"even", {broken_chords_surface, 0}, 0, 0, 93, 260u, 6, 0, 4, 3},
};

enum BrokenChordsCalled : uint8_t { broken_chords_calls_line };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct BrokenChordsCall {
    BrokenChordsCalled called{};
    uint8_t argument_count{};
    BrokenChordsRef arguments[6]{};
    BrokenChordsRef result{};
};

inline constexpr BrokenChordsCall broken_chords_calls[] = {
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0}, {-1, 97}, {-1, 3}, {-1, 62}, {-1, 76}, {-1, 370}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0},
      {-1, 4294967280},
      {-1, 94},
      {-1, 4294967216},
      {-1, 44},
      {-1, 370}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0},
      {-1, 4294967216},
      {-1, 4294967259},
      {-1, 4294967279},
      {-1, 4294967209},
      {-1, 370}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0}, {-1, 62}, {-1, 4294967226}, {-1, 97}, {-1, 3}, {-1, 370}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0}, {-1, 47}, {-1, 80}, {-1, 4294967250}, {-1, 81}, {-1, 260}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0},
      {-1, 4294967203},
      {-1, 0},
      {-1, 4294967249},
      {-1, 4294967216},
      {-1, 260}},
     {-1, 1}},
    {broken_chords_calls_line,
     6,
     {{broken_chords_surface, 0}, {-1, 46}, {-1, 4294967215}, {-1, 93}, {-1, 0}, {-1, 260}},
     {-1, 1}},
};
// End of reference cases wjrmzytmkv.

/// Builds distinct input rows, including the half row before each ramp.
template <size_t N>
std::array<uint8_t, N> table_pattern(unsigned bias) {
    std::array<uint8_t, N> bytes{};
    for (size_t i = 0; i < N; ++i)
        bytes[i] = static_cast<uint8_t>(i * 13 + (i / 256) * 19 + bias);
    return bytes;
}

/// Resolves an input table on the display returned to a draw.
template <class Case, class Call, class Ref, size_t N>
const uint8_t* draw_table(
    const Case& c, const Call* calls, int8_t display, Ref table, const std::array<uint8_t, N>& bytes
) {
    const auto& call = calls[c.first_call];
    if (c.call_count != 1 || call.argument_count != 0 || call.result.buffer != display ||
        call.result.offset != 0 || table.buffer < 0)
        return nullptr;
    return bytes.data() + table.offset;
}

/// Checks all 96 bytes after a picture draw, including the padding.
template <class Cases, class Change, class Draw>
void check_picture_draws(const Cases& cases, const Change* changes, Draw draw) {
    for (const auto& c : cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        const auto before = frame;
        auto surface = case_surface(c, frame);
        draw(c, frame_access(frame), surface);
        check_frame(before, frame, changes, c.first_change, c.change_count);
    }
}

/// Reads the inclusive input rectangle.
PictureRect case_area(const auto& c) {
    return {c.area_x1, c.area_y1, c.area_x2, c.area_y2};
}

/// Checks table choices, clipping, pitch and signed indexing.
void check_table_draws() {
    const auto shade = table_pattern<8320>(7);
    const auto light = table_pattern<8320>(81);
    const auto gray = table_pattern<256>(167);
    check_picture_draws(
        light_path_cases,
        light_path_changes,
        [&](const auto& c, const auto& access, auto& surface) {
            palette::Set tables{};
            tables.light =
                draw_table(c, light_path_calls, light_path_display, c.display_light, light);
            OA_CHECK(
                render_draw_lut_line(
                    access, surface, {c.x, c.y, c.end_x, c.end_y}, c.level, tables
                ) == c.result
            );
        }
    );
    check_picture_draws(
        light_box_cases, light_box_changes, [&](const auto& c, const auto& access, auto& surface) {
            palette::Set tables{};
            tables.light = light.data() + c.display_light.offset;
            OA_CHECK(
                render_stroke_rect(access, surface, case_area(c), c.level, tables) == c.result
            );
        }
    );
    check_picture_draws(
        tone_cases, tone_changes, [&](const auto& c, const auto& access, auto& surface) {
            palette::Set tables{};
            tables.shade = draw_table(c, tone_calls, tone_display, c.display_shade, shade);
            tables.light = draw_table(c, tone_calls, tone_display, c.display_light, light);
            const auto area = case_area(c);
            const auto* rect = c.area_arg.buffer == tone_area ? &area : nullptr;
            const auto prefix = std::span{c.level < 0 ? shade : light}.template first<128>();
            OA_CHECK(
                render_remap_rect_lut(
                    access,
                    surface,
                    rect,
                    c.level,
                    tables,
                    {c.display_width, c.display_height},
                    prefix
                ) == c.result
            );
        }
    );
    check_picture_draws(
        gray_box_cases, gray_box_changes, [&](const auto& c, const auto& access, auto& surface) {
            palette::Set tables{};
            tables.gray = draw_table(c, gray_box_calls, gray_box_display, c.display_gray, gray);
            OA_CHECK(render_mask_clipped_rect(access, surface, case_area(c), tables) == c.result);
        }
    );
}

/// Checks the checker phase, the aligned right edge and the clip result.
void check_checker_draws() {
    const auto clear = [](const auto& c, const auto& access, auto& surface) {
        OA_CHECK(render_checker_rect(access, surface, case_area(c), c.phase, 96) == c.result);
    };
    check_picture_draws(checker_cases, checker_changes, clear);
    check_picture_draws(
        checker_clip_cases,
        checker_clip_changes,
        [&](const auto& c, const auto& access, auto& surface) {
            OA_CHECK(c.call_count == 1);
            const auto& call = checker_clip_calls[c.first_call];
            OA_CHECK(call.arguments[0].buffer == c.surface_arg.buffer);
            auto rect = case_area(c);
            OA_CHECK(render_clip_rect(surface, rect) == call.result.offset);
            clear(c, access, surface);
        }
    );
}

/// Checks the pixels of clipped solid and alternating circles.
void check_circle_draws() {
    check_picture_draws(
        solid_ring_cases, solid_ring_changes, [](const auto& c, const auto& access, auto& surface) {
            render_stroke_circle(access, surface, {c.x, c.y}, c.radius, c.ink);
        }
    );
    const auto dashed = [](const auto& c, const auto& access, auto& surface) {
        render_stroke_dashed_circle(
            access, surface, {c.x, c.y}, c.radius, c.ink, c.segments, c.phase
        );
    };
    check_picture_draws(broken_ring_cases, broken_ring_changes, dashed);
    check_picture_draws(reverse_ring_cases, reverse_ring_changes, dashed);
}

/// Checks the order and direction of every line before clipping.
template <class Case, class Call, class Walk>
void check_segments(const Case& c, const Call* calls, uint32_t ink, Walk walk) {
    uint32_t count = 0;
    walk([&](int32_t x, int32_t y, int32_t u, int32_t v) {
        if (count++ >= c.call_count)
            return;
        const auto& call = calls[c.first_call + count - 1];
        OA_CHECK(call.argument_count == 6);
        const auto& args = call.arguments;
        OA_CHECK(args[0].buffer == c.surface_arg.buffer);
        OA_CHECK(args[1].offset == static_cast<uint32_t>(x));
        OA_CHECK(args[2].offset == static_cast<uint32_t>(y));
        OA_CHECK(args[3].offset == static_cast<uint32_t>(u));
        OA_CHECK(args[4].offset == static_cast<uint32_t>(v));
        OA_CHECK(args[5].offset == ink);
    });
    OA_CHECK(count == c.call_count);
}

/// Checks the outline and circle walks with all their lines visible to the check.
void check_outline_segments() {
    namespace drawing = oa::present::drawing;
    for (const auto& c : box_edges_cases) {
        std::array<uint8_t, 96> frame{};
        auto surface = case_surface(light_box_cases[0], frame);
        const auto light = table_pattern<8320>(81);
        palette::Set tables{};
        tables.light = light.data() + light_box_cases[0].display_light.offset;
        OA_CHECK(
            render_stroke_rect(frame_access(frame), surface, case_area(c), c.level, tables) ==
            c.result
        );
        check_segments(c, box_edges_calls, static_cast<uint32_t>(c.level), [&](auto draw) {
            drawing::for_each_edge(case_area(c), draw);
        });
    }
    for (const auto& c : solid_chords_cases) {
        check_segments(c, solid_chords_calls, c.ink, [&](auto draw) {
            drawing::ring_chords(c.x, c.y, c.radius, draw);
        });
    }
    for (const auto& c : broken_chords_cases) {
        check_segments(c, broken_chords_calls, c.ink, [&](auto draw) {
            drawing::dashed_ring_chords(c.x, c.y, c.radius, c.segments, c.phase, draw);
        });
    }
}

// Reference cases, generated: set yyjhqqtmzg, 4 cases. Do not edit by hand.
enum TextInksBuffer : int8_t { text_inks_display };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct TextInksRef {
    int8_t buffer{};
    int64_t offset{};
};

struct TextInksCase {
    const char* name{};
    int32_t ink{};
    int32_t paper{};
    int32_t display_foreground{};
    int32_t display_background{};
    uint32_t display_skip{};
    /// Index into text_inks_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into text_inks_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr TextInksCase text_inks_cases[] = {
    {"both", -1234, 402578618, 2018775604, 84281096, 2147549699u, 0, 8, 0, 1},
    {"keep ink", -1, 0, 2018775604, 84281096, 2147549699u, 8, 4, 1, 1},
    {"keep paper", 255, -1, 2018775604, 84281096, 2147549699u, 12, 4, 2, 1},
    {"keep both", -1, -1, 2018775604, 84281096, 2147549699u, 16, 0, 3, 1},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct TextInksChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr TextInksChange text_inks_changes[] = {
    {text_inks_display, 346, 0x2e},
    {text_inks_display, 347, 0xfb},
    {text_inks_display, 348, 0xff},
    {text_inks_display, 349, 0xff},
    {text_inks_display, 350, 0xba},
    {text_inks_display, 351, 0xdc},
    {text_inks_display, 352, 0xfe},
    {text_inks_display, 353, 0x17},
    {text_inks_display, 350, 0x00},
    {text_inks_display, 351, 0x00},
    {text_inks_display, 352, 0x00},
    {text_inks_display, 353, 0x00},
    {text_inks_display, 346, 0xff},
    {text_inks_display, 347, 0x00},
    {text_inks_display, 348, 0x00},
    {text_inks_display, 349, 0x00},
};

enum TextInksCalled : uint8_t { text_inks_calls_display };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct TextInksCall {
    TextInksCalled called{};
    uint8_t argument_count{};
    TextInksRef arguments[1]{};
    TextInksRef result{};
};

inline constexpr TextInksCall text_inks_calls[] = {
    {text_inks_calls_display, 0, {}, {text_inks_display, 0}},
    {text_inks_calls_display, 0, {}, {text_inks_display, 0}},
    {text_inks_calls_display, 0, {}, {text_inks_display, 0}},
    {text_inks_calls_display, 0, {}, {text_inks_display, 0}},
};
// End of reference cases yyjhqqtmzg.

// Reference cases, generated: set jnshtgnkmn, 11 cases. Do not edit by hand.
enum LineWidthBuffer : int8_t { line_width_font, line_width_line };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LineWidthRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LineWidthCase {
    const char* name{};
    LineWidthRef face{};
    LineWidthRef text{};
    uint8_t font_bytes_in[16]{};
    uint8_t line_codes[8]{};
    int32_t result{};
};

inline constexpr LineWidthCase line_width_cases[] = {
    {"no font",
     {-1, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0},
    {"no text",
     {line_width_font, 0},
     {-1, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {66u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0},
    {"empty",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     0},
    {"newline",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 10u, 66u, 0u, 0u, 0u, 0u},
     5},
    {"below first",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {64u, 66u, 65u, 0u, 0u, 0u, 0u, 0u},
     5},
    {"absent",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 67u, 66u, 0u, 0u, 0u, 0u, 0u},
     5},
    {"unsigned codes",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 254u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {254u, 255u, 253u, 0u, 0u, 0u, 0u, 0u},
     5},
    {"ends at zero",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {66u, 0u, 65u, 65u, 0u, 0u, 0u, 0u},
     2},
    {"full label",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 65u, 0u, 0u, 0u, 0u, 0u},
     8},
    {"first cut",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     5},
    {"second cut",
     {line_width_font, 0},
     {line_width_line, 0},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 0u, 0u, 0u, 0u, 0u, 0u, 0u},
     3},
};
// End of reference cases jnshtgnkmn.

// Reference cases, generated: set hhqpwmpvzp, 17 cases. Do not edit by hand.
enum PictureTextBuffer : int8_t {
    picture_text_display,
    picture_text_surface,
    picture_text_out,
    picture_text_font,
    picture_text_line
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PictureTextRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PictureTextCase {
    const char* name{};
    PictureTextRef target{};
    PictureTextRef text{};
    int32_t x{};
    int32_t y{};
    int32_t limit{};
    PictureTextRef display_active{};
    int32_t display_use_active{};
    PictureTextRef display_font_ref{};
    int32_t display_foreground{};
    int32_t display_background{};
    uint32_t display_skip{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    PictureTextRef surface_pixels{};
    int32_t surface_clip[4]{};
    uint8_t font_bytes_in[16]{};
    uint8_t line_codes[8]{};
    /// Index into picture_text_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into picture_text_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr PictureTextCase picture_text_cases[] = {
    {"touches all four sides",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     0,
     10,
     0,
     2},
    {"one left",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     1,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     10,
     0,
     2,
     2},
    {"one right",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     3,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     10,
     0,
     4,
     2},
    {"one above",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     1,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     10,
     0,
     6,
     2},
    {"one below",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     3,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     10,
     0,
     8,
     2},
    {"drop three trailing letters",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     5,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 66u, 65u, 65u, 0u, 0u, 0u},
     10,
     10,
     10,
     2},
    {"exact limit",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     5,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     20,
     10,
     12,
     2},
    {"only first fits",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     4,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 5, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     30,
     6,
     14,
     2},
    {"none fit",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     0,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     36,
     0,
     16,
     2},
    {"unlimited outside",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 65u, 0u, 0u, 0u, 0u, 0u},
     36,
     0,
     18,
     2},
    {"first line",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 10u, 66u, 0u, 0u, 0u, 0u, 0u},
     36,
     6,
     20,
     2},
    {"skip missing",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {64u, 65u, 67u, 66u, 0u, 0u, 0u, 0u},
     42,
     10,
     22,
     2},
    {"active surface",
     {-1, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {picture_text_surface, 0},
     -1,
     {picture_text_font, 0},
     476,
     564,
     308u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 1u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     52,
     6,
     24,
     3},
    {"active clipped",
     {-1, 0},
     {picture_text_line, 0},
     3,
     2,
     -1,
     {picture_text_surface, 0},
     -1,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     58,
     0,
     27,
     3},
    {"skip ink",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     220u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 255u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     58,
     4,
     30,
     2},
    {"right wraps",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2147483646,
     2,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {0, 0, 2147483647, 6},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     62,
     0,
     32,
     2},
    {"bottom wraps",
     {picture_text_surface, 0},
     {picture_text_line, 0},
     2,
     2147483647,
     -1,
     {-1, 0},
     0,
     {picture_text_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {picture_text_out, 0},
     {0, 0, 7, 2147483647},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 0u, 0u, 0u, 0u, 0u, 0u},
     62,
     0,
     34,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PictureTextChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr PictureTextChange picture_text_changes[] = {
    {picture_text_out, 26, 0xdc}, {picture_text_out, 27, 0x34}, {picture_text_out, 28, 0xdc},
    {picture_text_out, 29, 0xdc}, {picture_text_out, 30, 0x34}, {picture_text_out, 38, 0x34},
    {picture_text_out, 39, 0xdc}, {picture_text_out, 40, 0xdc}, {picture_text_out, 41, 0x34},
    {picture_text_out, 42, 0xdc}, {picture_text_out, 26, 0xdc}, {picture_text_out, 27, 0x34},
    {picture_text_out, 28, 0xdc}, {picture_text_out, 29, 0xdc}, {picture_text_out, 30, 0x34},
    {picture_text_out, 38, 0x34}, {picture_text_out, 39, 0xdc}, {picture_text_out, 40, 0xdc},
    {picture_text_out, 41, 0x34}, {picture_text_out, 42, 0xdc}, {picture_text_out, 26, 0xdc},
    {picture_text_out, 27, 0x34}, {picture_text_out, 28, 0xdc}, {picture_text_out, 29, 0xdc},
    {picture_text_out, 30, 0x34}, {picture_text_out, 38, 0x34}, {picture_text_out, 39, 0xdc},
    {picture_text_out, 40, 0xdc}, {picture_text_out, 41, 0x34}, {picture_text_out, 42, 0xdc},
    {picture_text_out, 26, 0xdc}, {picture_text_out, 27, 0x34}, {picture_text_out, 28, 0xdc},
    {picture_text_out, 38, 0x34}, {picture_text_out, 39, 0xdc}, {picture_text_out, 40, 0xdc},
    {picture_text_out, 26, 0xdc}, {picture_text_out, 27, 0x34}, {picture_text_out, 28, 0xdc},
    {picture_text_out, 38, 0x34}, {picture_text_out, 39, 0xdc}, {picture_text_out, 40, 0xdc},
    {picture_text_out, 26, 0xdc}, {picture_text_out, 27, 0x34}, {picture_text_out, 28, 0xdc},
    {picture_text_out, 29, 0xdc}, {picture_text_out, 30, 0x34}, {picture_text_out, 38, 0x34},
    {picture_text_out, 39, 0xdc}, {picture_text_out, 40, 0xdc}, {picture_text_out, 41, 0x34},
    {picture_text_out, 42, 0xdc}, {picture_text_out, 14, 0xdc}, {picture_text_out, 16, 0xdc},
    {picture_text_out, 17, 0xdc}, {picture_text_out, 27, 0xdc}, {picture_text_out, 28, 0xdc},
    {picture_text_out, 30, 0xdc}, {picture_text_out, 39, 0x34}, {picture_text_out, 42, 0x34},
    {picture_text_out, 50, 0x34}, {picture_text_out, 53, 0x34},
};

enum PictureTextCalled : uint8_t { picture_text_calls_display };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PictureTextCall {
    PictureTextCalled called{};
    uint8_t argument_count{};
    PictureTextRef arguments[1]{};
    PictureTextRef result{};
};

inline constexpr PictureTextCall picture_text_calls[] = {
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
    {picture_text_calls_display, 0, {}, {picture_text_display, 0}},
};
// End of reference cases hhqpwmpvzp.

// Reference cases, generated: set rxtxzwprjj, 1 case. Do not edit by hand.
enum LongLabelBuffer : int8_t {
    long_label_display,
    long_label_surface,
    long_label_out,
    long_label_font,
    long_label_line
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LongLabelRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LongLabelCase {
    const char* name{};
    LongLabelRef target{};
    LongLabelRef text{};
    int32_t x{};
    int32_t y{};
    int32_t limit{};
    LongLabelRef display_active{};
    int32_t display_use_active{};
    LongLabelRef display_font_ref{};
    int32_t display_foreground{};
    int32_t display_background{};
    uint32_t display_skip{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    LongLabelRef surface_pixels{};
    int32_t surface_clip[4]{};
    uint8_t font_bytes_in[16]{};
    uint8_t line_codes[301]{};
    /// Index into long_label_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into long_label_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LongLabelCase long_label_cases[] = {
    {"trim from the copy limit",
     {long_label_surface, 0},
     {long_label_line, 0},
     2,
     2,
     5,
     {-1, 0},
     0,
     {long_label_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {long_label_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u,
      64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 64u, 66u, 65u, 0u},
     0,
     6,
     0,
     2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LongLabelChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LongLabelChange long_label_changes[] = {
    {long_label_out, 26, 0xdc},
    {long_label_out, 27, 0x34},
    {long_label_out, 28, 0xdc},
    {long_label_out, 38, 0x34},
    {long_label_out, 39, 0xdc},
    {long_label_out, 40, 0xdc},
};

enum LongLabelCalled : uint8_t { long_label_calls_display };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LongLabelCall {
    LongLabelCalled called{};
    uint8_t argument_count{};
    LongLabelRef arguments[1]{};
    LongLabelRef result{};
};

inline constexpr LongLabelCall long_label_calls[] = {
    {long_label_calls_display, 0, {}, {long_label_display, 0}},
    {long_label_calls_display, 0, {}, {long_label_display, 0}},
};
// End of reference cases rxtxzwprjj.

// Reference cases, generated: set hwpkxqpryp, 1 case. Do not edit by hand.
enum LabelFitBuffer : int8_t {
    label_fit_display,
    label_fit_surface,
    label_fit_out,
    label_fit_font,
    label_fit_line
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct LabelFitRef {
    int8_t buffer{};
    int64_t offset{};
};

struct LabelFitCase {
    const char* name{};
    LabelFitRef target{};
    LabelFitRef text{};
    int32_t x{};
    int32_t y{};
    int32_t limit{};
    LabelFitRef display_active{};
    int32_t display_use_active{};
    LabelFitRef display_font_ref{};
    int32_t display_foreground{};
    int32_t display_background{};
    uint32_t display_skip{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    LabelFitRef surface_pixels{};
    int32_t surface_clip[4]{};
    uint8_t font_bytes_in[16]{};
    uint8_t line_codes[8]{};
    /// Index into label_fit_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into label_fit_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr LabelFitCase label_fit_cases[] = {
    {"measure each shorter line",
     {label_fit_surface, 0},
     {label_fit_line, 0},
     2,
     2,
     3,
     {-1, 0},
     0,
     {label_fit_font, 0},
     476,
     564,
     254u,
     10,
     8,
     12,
     {label_fit_out, 0},
     {2, 2, 7, 4},
     {2u, 0u, 0u, 65u, 10u, 0u, 12u, 0u, 0u, 0u, 3u, 172u, 2u, 144u, 0u, 0u},
     {65u, 66u, 65u, 0u, 0u, 0u, 0u, 0u},
     0,
     6,
     0,
     5},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct LabelFitChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr LabelFitChange label_fit_changes[] = {
    {label_fit_out, 26, 0xdc},
    {label_fit_out, 27, 0x34},
    {label_fit_out, 28, 0xdc},
    {label_fit_out, 38, 0x34},
    {label_fit_out, 39, 0xdc},
    {label_fit_out, 40, 0xdc},
};

enum LabelFitCalled : uint8_t { label_fit_calls_display, label_fit_calls_measure };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct LabelFitCall {
    LabelFitCalled called{};
    uint8_t argument_count{};
    LabelFitRef arguments[2]{};
    LabelFitRef result{};
};

inline constexpr LabelFitCall label_fit_calls[] = {
    {label_fit_calls_display, 0, {}, {label_fit_display, 0}},
    {label_fit_calls_measure, 2, {{label_fit_font, 0}, {label_fit_line, 0}}, {-1, 8}},
    {label_fit_calls_measure, 2, {{label_fit_font, 0}, {-2, 0}}, {-1, 5}},
    {label_fit_calls_measure, 2, {{label_fit_font, 0}, {-2, 0}}, {-1, 3}},
    {label_fit_calls_display, 0, {}, {label_fit_display, 0}},
};
// End of reference cases hwpkxqpryp.

using picture_cases::Buffers;

Buffers text_settings(const auto& c) {
    Buffers memory;
    memory.add(sizeof(PaletteDisplay), 0);
    auto& display = memory.record<PaletteDisplay>(text_inks_display);
    display.text_color = c.display_foreground;
    display.text_background = c.display_background;
    display.text_transparent = c.display_skip;
    return memory;
}

void check_text_settings() {
    picture_cases::check_cases(
        "text colours",
        text_inks_cases,
        text_inks_changes,
        text_settings<TextInksCase>,
        [](Buffers& memory, const TextInksCase& c) {
            OA_CHECK(c.call_count == 1);
            const auto& call = text_inks_calls[c.first_call];
            OA_CHECK(call.called == text_inks_calls_display && call.argument_count == 0);
            OA_CHECK(call.result.buffer == text_inks_display && call.result.offset == 0);
            render_set_text_colours(
                memory.record<PaletteDisplay>(text_inks_display), c.ink, c.paper
            );
        }
    );
    for (const auto& c : line_width_cases) {
        const auto* font = c.face.buffer < 0 ? nullptr : c.font_bytes_in;
        const auto* text =
            c.text.buffer < 0 ? nullptr : reinterpret_cast<const char*>(c.line_codes);
        OA_CHECK(render_measure_line(font, text) == c.result);
    }
}

PictureReference text_reference(const auto& ref) {
    return ref.buffer < 0 ? 0
                          : Buffers::reference(
                                static_cast<size_t>(ref.buffer), static_cast<size_t>(ref.offset)
                            );
}

Buffers text_picture(const auto& c) {
    Buffers memory = text_settings(c);
    memory.add(sizeof(PictureSurface), 0);
    memory.add(96, 0x37);
    memory.add(sizeof(c.font_bytes_in), 0);
    memory.add(sizeof(c.line_codes), 0);
    std::ranges::copy(c.font_bytes_in, memory.bytes[picture_text_font].begin());
    std::ranges::copy(c.line_codes, memory.bytes[picture_text_line].begin());
    auto& display = memory.record<PaletteDisplay>(picture_text_display);
    display.font = text_reference(c.display_font_ref);
    display.cursor.active = text_reference(c.display_active);
    display.cursor.use_active = c.display_use_active;
    auto& surface = memory.record<PictureSurface>(picture_text_surface);
    surface.width = c.surface_width;
    surface.height = c.surface_height;
    surface.pitch = c.surface_pitch;
    surface.pixels = text_reference(c.surface_pixels);
    surface.clip = {c.surface_clip[0], c.surface_clip[1], c.surface_clip[2], c.surface_clip[3]};
    return memory;
}

template <typename Case, size_t N, typename Change, typename Call>
void check_picture_text(const Case (&cases)[N], const Change* changes, const Call* calls) {
    picture_cases::check_cases(
        "picture text", cases, changes, text_picture<Case>, [&](Buffers& memory, const Case& c) {
            const auto access = picture_cases::access_for(memory);
            auto* target = reinterpret_cast<PictureSurface*>(
                access.resolve(access.context, text_reference(c.target))
            );
            const auto* text = reinterpret_cast<const char*>(
                access.resolve(access.context, text_reference(c.text))
            );
            const auto& display = memory.record<PaletteDisplay>(picture_text_display);
            // The font, its height and any active surface all use the same display.
            OA_CHECK(c.call_count == (target ? 2u : 3u));
            for (uint32_t i = c.first_call; i < c.first_call + c.call_count; ++i) {
                OA_CHECK(calls[i].argument_count == 0);
                OA_CHECK(
                    calls[i].result.buffer == picture_text_display && calls[i].result.offset == 0
                );
            }
            render_draw_text(access, display, target, text, c.x, c.y, c.limit);
        }
    );
}

void check_line_cuts() {
    picture_cases::check_cases(
        "line cuts",
        label_fit_cases,
        label_fit_changes,
        text_picture<LabelFitCase>,
        [](Buffers& memory, const LabelFitCase& c) {
            const auto access = picture_cases::access_for(memory);
            const auto& display = memory.record<PaletteDisplay>(label_fit_display);
            const auto& surface = memory.record<PictureSurface>(label_fit_surface);
            const auto* font = access.resolve(access.context, display.font);
            const auto* text = reinterpret_cast<const char*>(memory.bytes[label_fit_line].data());
            uint32_t next = c.first_call;
            const uint32_t end = next + c.call_count;
            OA_CHECK(label_fit_calls[next++].called == label_fit_calls_display);
            auto measure = [&](const uint8_t* face, const char* line) {
                if (next >= end) {
                    OA_CHECK(next < end);
                    return 0;
                }
                const auto& call = label_fit_calls[next++];
                OA_CHECK(call.called == label_fit_calls_measure && call.argument_count == 2);
                OA_CHECK(face == access.resolve(access.context, text_reference(call.arguments[0])));
                OA_CHECK(call.arguments[1].buffer == (line == text ? label_fit_line : -2));
                const int32_t width = render_measure_line(face, line);
                OA_CHECK(width == call.result.offset);
                return width;
            };
            oa::present::drawing::draw_text(
                access, surface, display, font, text, c.x, c.y, c.limit, measure
            );
            OA_CHECK(next + 1 == end && label_fit_calls[next].called == label_fit_calls_display);
        }
    );
}
} // namespace

void check_render_core_05() {
    check_dots();
    check_table_draws();
    check_checker_draws();
    check_circle_draws();
    check_outline_segments();
    check_text_settings();
    check_picture_text(picture_text_cases, picture_text_changes, picture_text_calls);
    check_picture_text(long_label_cases, long_label_changes, long_label_calls);
    check_line_cuts();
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
