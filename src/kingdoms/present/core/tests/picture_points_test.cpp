// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed points, strict polygon edges and the drawing requests of rectangles.
#include "oa/kingdoms/present/core.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/present/drawing/fnt.hpp"
#include "oa/present/drawing/indexed.hpp"
#include "oa/present/drawing/rings.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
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

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/picture_points_test.txt"
};

enum PolygonBuffer : int8_t { polygon_points };

struct PolygonCase {
    oa::test::Ref points_arg{};
    int32_t count{};
    int32_t x{};
    int32_t y{};
    int32_t points_xy[8]{};
    int32_t result{};
};

inline const auto& polygon_cases = reference_file.cases<PolygonCase, 26>("polygon");

template <size_t N>
auto vertices(const int32_t (&xy)[N]) {
    std::array<PicturePoint, N / 2> points{};
    for (size_t i = 0; i < points.size(); ++i) {
        points[i] = {xy[i * 2], xy[i * 2 + 1]};
    }
    return points;
}

void check_polygons() {
    for (const auto& row : polygon_cases) {
        const auto points = vertices(row.points_xy);
        OA_CHECK(render_point_in_polygon(points.data(), row.count, row.x, row.y) == row.result);
    }
}

enum SurfaceDotBuffer : int8_t { surface_dot_surface, surface_dot_pixels };

struct SurfaceDotCase {
    oa::test::Ref target{};
    int32_t x{};
    int32_t y{};
    uint32_t colour{};
    int32_t surface_dims[3]{};
    oa::test::Ref surface_plane{};
    int32_t surface_clip[4]{};
    uint32_t surface_flags{};
    /// Index into surface_dot_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& surface_dot_cases = reference_file.cases<SurfaceDotCase, 12>("surface_dot");
inline const auto& surface_dot_changes = reference_file.changes<5>("surface_dot");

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

/// Builds the surface a case describes over a 96-byte frame.
PictureSurface case_surface(const auto& c) {
    PictureSurface surface{};
    surface.width = c.surface_width;
    surface.height = c.surface_height;
    surface.pitch = c.surface_pitch;
    surface.pixels = 0;
    surface.clip = {c.surface_clip_x1, c.surface_clip_y1, c.surface_clip_x2, c.surface_clip_y2};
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

enum LightPathBuffer : int8_t {
    light_path_surface,
    light_path_out,
    light_path_display,
    light_path_light
};

struct LightPathCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t end_x{};
    int32_t end_y{};
    int32_t level{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    oa::test::Ref display_light{};
    int32_t result{};
    /// Index into light_path_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// The palette call before the draw, which this test does not read.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline const auto& light_path_cases = reference_file.cases<LightPathCase, 7>("light_path");
inline const auto& light_path_changes = reference_file.changes<22>("light_path");

enum LightBoxBuffer : int8_t {
    light_box_surface,
    light_box_out,
    light_box_area,
    light_box_display,
    light_box_light
};

struct LightBoxCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    oa::test::Ref area_arg{};
    int32_t level{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    oa::test::Ref display_light{};
    oa::test::Ref active{};
    int32_t result{};
    /// Index into light_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& light_box_cases = reference_file.cases<LightBoxCase, 4>("light_box");
inline const auto& light_box_changes = reference_file.changes<25>("light_box");

enum GrayBoxBuffer : int8_t {
    gray_box_surface,
    gray_box_out,
    gray_box_area,
    gray_box_display,
    gray_box_gray
};

struct GrayBoxCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    oa::test::Ref area_arg{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    int32_t area_x1{};
    int32_t area_y1{};
    int32_t area_x2{};
    int32_t area_y2{};
    oa::test::Ref display_gray{};
    int32_t result{};
    /// Index into gray_box_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// The palette call before the draw, which this test does not read.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline const auto& gray_box_cases = reference_file.cases<GrayBoxCase, 3>("gray_box");
inline const auto& gray_box_changes = reference_file.changes<48>("gray_box");

enum BoxEdgesBuffer : int8_t { box_edges_surface, box_edges_area };

struct BoxEdgesCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    oa::test::Ref area_arg{};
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

enum BoxEdgesCalled : uint8_t { box_edges_calls_line };

inline const auto& box_edges_cases = reference_file.cases<BoxEdgesCase, 1>("box_edges");
inline const auto& box_edges_calls = reference_file.calls<BoxEdgesCalled, 6, 4>("box_edges");

enum SolidChordsBuffer : int8_t { solid_chords_surface };

struct SolidChordsCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    int32_t x{};
    int32_t y{};
    int32_t radius{};
    uint32_t ink{};
    /// Index into solid_chords_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SolidChordsCalled : uint8_t { solid_chords_calls_line };

inline const auto& solid_chords_cases = reference_file.cases<SolidChordsCase, 1>("solid_chords");
inline const auto& solid_chords_calls =
    reference_file.calls<SolidChordsCalled, 6, 32>("solid_chords");

enum BrokenChordsBuffer : int8_t { broken_chords_surface };

struct BrokenChordsCase {
    const char* name{};
    oa::test::Ref surface_arg{};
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

enum BrokenChordsCalled : uint8_t { broken_chords_calls_line };

inline const auto& broken_chords_cases = reference_file.cases<BrokenChordsCase, 2>("broken_chords");
inline const auto& broken_chords_calls =
    reference_file.calls<BrokenChordsCalled, 6, 7>("broken_chords");

/// Reads the inclusive input rectangle.
PictureRect case_area(const auto& c) {
    return {c.area_x1, c.area_y1, c.area_x2, c.area_y2};
}

/// Builds distinct input rows, including the half row before each ramp.
template <size_t N>
std::array<uint8_t, N> table_pattern(unsigned bias) {
    std::array<uint8_t, N> bytes{};
    for (size_t i = 0; i < N; ++i)
        bytes[i] = static_cast<uint8_t>(i * 13 + (i / 256) * 19 + bias);
    return bytes;
}

/// Checks all 96 bytes after a picture draw, including the padding.
template <class Cases, class Change, class Draw>
void check_picture_draws(const Cases& cases, const Change* changes, Draw draw) {
    for (const auto& c : cases) {
        std::array<uint8_t, 96> frame{};
        fill_frame_pattern(frame);
        const auto before = frame;
        auto surface = case_surface(c);
        draw(c, frame_access(frame), surface);
        check_frame(before, frame, changes, c.first_change, c.change_count);
    }
}

/// Checks table choices, clipping, pitch and signed indexing.
void check_table_draws() {
    namespace drawing = oa::present::drawing;
    const auto light = table_pattern<8320>(81);
    const auto gray = table_pattern<256>(167);
    const auto remap_line =
        [&](const auto& c, const auto& access, const auto& surface, const PictureRect& line) {
            return drawing::remap_clipped_line(
                surface.clip, line, {light.data() + c.display_light.offset, c.level}, [&] {
                    return drawing::plane_of(access, surface);
                }
            );
        };
    check_picture_draws(
        light_path_cases,
        light_path_changes,
        [&](const auto& c, const auto& access, auto& surface) {
            const PictureRect line{c.x, c.y, c.end_x, c.end_y};
            OA_CHECK(remap_line(c, access, surface, line) == c.result);
        }
    );
    check_picture_draws(
        light_box_cases, light_box_changes, [&](const auto& c, const auto& access, auto& surface) {
            drawing::for_each_edge(case_area(c), [&](int32_t x, int32_t y, int32_t u, int32_t v) {
                (void)remap_line(c, access, surface, {x, y, u, v});
            });
        }
    );
    check_picture_draws(
        gray_box_cases, gray_box_changes, [&](const auto& c, const auto& access, auto& surface) {
            auto area = case_area(c);
            const bool shown = drawing::clip_rect(surface.clip, area, true);
            OA_CHECK(shown == (c.result != 0));
            if (shown)
                drawing::remap_rect(
                    drawing::plane_of(access, surface), area, gray.data() + c.display_gray.offset
                );
        }
    );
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

} // namespace

void check_picture_points() {
    check_dots();
    check_table_draws();
    check_outline_segments();
    check_polygons();
}
