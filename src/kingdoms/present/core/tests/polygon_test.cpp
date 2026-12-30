// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/polygon.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstring>

namespace {
using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/polygon_test.txt"
};

enum PolygonEdgesBuffer : int8_t {
    polygon_edges_points,
    polygon_edges_mapping,
    polygon_edges_clip,
    polygon_edges_image
};

struct PolygonEdgesCase {
    const char* name{};
    oa::test::Ref image_ref{};
    oa::test::Ref points_ref{};
    oa::test::Ref mapping_ref{};
    int32_t count{};
    oa::test::Ref clip_ref{};
    int32_t points_xyz[12]{};
    int32_t mapping_uv[8]{};
    int32_t clip_box[4]{};
    uint16_t image_width{};
    uint16_t image_height{};
    int32_t bottom{};
    int32_t top{};
    int32_t left0{};
    int32_t right0{};
    int32_t left_u0{};
    int32_t left_v0{};
    int32_t right_u0{};
    int32_t right_v0{};
    int32_t left_depth0{};
    int32_t right_depth0{};
    int32_t left1{};
    int32_t right1{};
    int32_t left_u1{};
    int32_t left_v1{};
    int32_t right_u1{};
    int32_t right_v1{};
    int32_t left_depth1{};
    int32_t right_depth1{};
    int32_t left2{};
    int32_t right2{};
    int32_t left_u2{};
    int32_t left_v2{};
    int32_t right_u2{};
    int32_t right_v2{};
    int32_t left_depth2{};
    int32_t right_depth2{};
    uint8_t result{};
    bool bottom_written{};
    int32_t bottom_after{};
    bool top_written{};
    int32_t top_after{};
    bool left0_written{};
    int32_t left0_after{};
    bool right0_written{};
    int32_t right0_after{};
    bool left_u0_written{};
    int32_t left_u0_after{};
    bool left_v0_written{};
    int32_t left_v0_after{};
    bool right_u0_written{};
    int32_t right_u0_after{};
    bool right_v0_written{};
    int32_t right_v0_after{};
    bool left_depth0_written{};
    int32_t left_depth0_after{};
    bool right_depth0_written{};
    int32_t right_depth0_after{};
    bool left1_written{};
    int32_t left1_after{};
    bool right1_written{};
    int32_t right1_after{};
    bool left_u1_written{};
    int32_t left_u1_after{};
    bool left_v1_written{};
    int32_t left_v1_after{};
    bool right_u1_written{};
    int32_t right_u1_after{};
    bool right_v1_written{};
    int32_t right_v1_after{};
    bool left_depth1_written{};
    int32_t left_depth1_after{};
    bool right_depth1_written{};
    int32_t right_depth1_after{};
    bool left2_written{};
    int32_t left2_after{};
    bool right2_written{};
    int32_t right2_after{};
    bool left_u2_written{};
    int32_t left_u2_after{};
    bool left_v2_written{};
    int32_t left_v2_after{};
    bool right_u2_written{};
    int32_t right_u2_after{};
    bool right_v2_written{};
    int32_t right_v2_after{};
    bool left_depth2_written{};
    int32_t left_depth2_after{};
    bool right_depth2_written{};
    int32_t right_depth2_after{};
    /// Index into polygon_edges_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& polygon_edges_cases =
    reference_file.cases<PolygonEdgesCase, 13>("polygon_edges");
inline const auto& polygon_edges_changes = reference_file.changes<16>("polygon_edges");

/// Checks the range, both crossings of each row and the caller's mapping after each walk.
void edges() {
    for (const auto& c : polygon_edges_cases) {
        auto points = std::bit_cast<std::array<DepthVertex, 4>>(c.points_xyz);
        auto uv = std::bit_cast<std::array<FaceUV, 4>>(c.mapping_uv);
        const auto box = std::bit_cast<PictureRect>(c.clip_box);
        const Picture picture{.width = c.image_width, .height = c.image_height};
        std::array<PolygonSpanRow, 3> rows{};
        FaceRows face{rows, c.top, c.bottom};
        const auto ok = ui_hud_polygon_bounds(
            face,
            c.image_ref.buffer < 0 ? nullptr : &picture,
            std::span(points).first(c.count),
            c.mapping_ref.buffer < 0 ? std::span<FaceUV>{} : std::span<FaceUV>{uv},
            c.clip_ref.buffer < 0 ? nullptr : &box
        );
        OA_CHECK(static_cast<uint8_t>(ok) == c.result);
        OA_CHECK(face.top == (c.top_written ? c.top_after : c.top));
        OA_CHECK(face.bottom == (c.bottom_written ? c.bottom_after : c.bottom));
        OA_CHECK(rows[0].left == (c.left0_written ? c.left0_after : c.left0));
        OA_CHECK(rows[0].right == (c.right0_written ? c.right0_after : c.right0));
        OA_CHECK(rows[0].left_u == (c.left_u0_written ? c.left_u0_after : c.left_u0));
        OA_CHECK(rows[0].left_v == (c.left_v0_written ? c.left_v0_after : c.left_v0));
        OA_CHECK(rows[0].right_u == (c.right_u0_written ? c.right_u0_after : c.right_u0));
        OA_CHECK(rows[0].right_v == (c.right_v0_written ? c.right_v0_after : c.right_v0));
        OA_CHECK(
            rows[0].left_depth == (c.left_depth0_written ? c.left_depth0_after : c.left_depth0)
        );
        OA_CHECK(
            rows[0].right_depth == (c.right_depth0_written ? c.right_depth0_after : c.right_depth0)
        );
        OA_CHECK(rows[1].left == (c.left1_written ? c.left1_after : c.left1));
        OA_CHECK(rows[1].right == (c.right1_written ? c.right1_after : c.right1));
        OA_CHECK(rows[1].left_u == (c.left_u1_written ? c.left_u1_after : c.left_u1));
        OA_CHECK(rows[1].left_v == (c.left_v1_written ? c.left_v1_after : c.left_v1));
        OA_CHECK(rows[1].right_u == (c.right_u1_written ? c.right_u1_after : c.right_u1));
        OA_CHECK(rows[1].right_v == (c.right_v1_written ? c.right_v1_after : c.right_v1));
        OA_CHECK(
            rows[1].left_depth == (c.left_depth1_written ? c.left_depth1_after : c.left_depth1)
        );
        OA_CHECK(
            rows[1].right_depth == (c.right_depth1_written ? c.right_depth1_after : c.right_depth1)
        );
        OA_CHECK(rows[2].left == (c.left2_written ? c.left2_after : c.left2));
        OA_CHECK(rows[2].right == (c.right2_written ? c.right2_after : c.right2));
        OA_CHECK(rows[2].left_u == (c.left_u2_written ? c.left_u2_after : c.left_u2));
        OA_CHECK(rows[2].left_v == (c.left_v2_written ? c.left_v2_after : c.left_v2));
        OA_CHECK(rows[2].right_u == (c.right_u2_written ? c.right_u2_after : c.right_u2));
        OA_CHECK(rows[2].right_v == (c.right_v2_written ? c.right_v2_after : c.right_v2));
        OA_CHECK(
            rows[2].left_depth == (c.left_depth2_written ? c.left_depth2_after : c.left_depth2)
        );
        OA_CHECK(
            rows[2].right_depth == (c.right_depth2_written ? c.right_depth2_after : c.right_depth2)
        );
        auto expected = std::bit_cast<std::array<uint8_t, 32>>(c.mapping_uv);
        for (const auto& change :
             std::span(polygon_edges_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == polygon_edges_mapping);
            expected.at(change.offset) = change.value;
        }
        OA_CHECK(std::memcmp(expected.data(), uv.data(), expected.size()) == 0);
    }
}

enum SolidFaceBuffer : int8_t {
    solid_face_points,
    solid_face_target,
    solid_face_colour,
    solid_face_depth,
    solid_face_display,
    solid_face_lut
};

struct SolidFaceCase {
    const char* name{};
    oa::test::Ref target_ref{};
    oa::test::Ref points_ref{};
    int32_t count{};
    uint32_t index{};
    uint32_t depth_test{};
    uint32_t shade{};
    uint32_t inside{};
    uint32_t level{};
    int32_t points_xyz[12]{};
    uint16_t target_width{};
    uint16_t target_height{};
    oa::test::Ref target_data{};
    oa::test::Ref target_aux{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    oa::test::Ref active{};
    /// Index into solid_face_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& solid_face_cases = reference_file.cases<SolidFaceCase, 12>("solid_face");
inline const auto& solid_face_changes = reference_file.changes<154>("solid_face");

/// Two indexed planes and the table used by the lit faces.
struct TestPlanes {
    std::array<uint8_t, 16> samples{};
    std::array<uint8_t, 24> pixels{}, depth{};
    std::array<uint8_t, 512> shades{};
    std::array<PolygonSpanRow, 4> rows{};

    TestPlanes() {
        pixels.fill(0xa1);
        depth.fill(11);
        shades.fill(0x67);
    }

    PictureAccess access{this, [](void* ctx, PictureReference ref) {
                             auto& owner = *static_cast<TestPlanes*>(ctx);
                             if (ref == 3)
                                 return owner.samples.data();
                             return ref == 1 ? owner.pixels.data() : owner.depth.data();
                         }};
};

/// Checks the complete indexed picture and its depth plane, including unchanged samples.
void solid() {
    for (const auto& c : solid_face_cases) {
        TestPlanes actual, expected;
        if (c.shade)
            actual.shades[313] = c.depth_test ? 0xad : 0x7f;
        const Picture picture{
            .width = c.target_width, .height = c.target_height, .data = 1, .aux = 2
        };
        const FaceTarget target{
            picture,
            actual.access,
            actual.rows,
            c.shade ? std::span<const uint8_t>(actual.shades) : std::span<const uint8_t>{},
            static_cast<uint8_t>(c.level),
            c.depth_test != 0,
            c.inside != 0
        };
        const auto points = std::bit_cast<std::array<DepthVertex, 4>>(c.points_xyz);
        ui_hud_project_overlay_span(
            target, std::span(points).first(c.count), static_cast<uint8_t>(c.index)
        );
        for (const auto& change :
             std::span(solid_face_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == solid_face_colour || change.buffer == solid_face_depth);
            (change.buffer == solid_face_colour ? expected.pixels : expected.depth)
                .at(change.offset) = change.value;
        }
        OA_CHECK(actual.pixels == expected.pixels);
        OA_CHECK(actual.depth == expected.depth);
    }
}

enum OrdinaryRowBuffer : int8_t {
    ordinary_row_line,
    ordinary_row_source,
    ordinary_row_colour,
    ordinary_row_depth,
    ordinary_row_display,
    ordinary_row_lut,
    ordinary_row_samples
};

struct OrdinaryRowCase {
    const char* name{};
    oa::test::Ref line_ref{};
    oa::test::Ref source_ref{};
    oa::test::Ref colour_ref{};
    oa::test::Ref depth_ref{};
    int32_t left{};
    int32_t limit{};
    int32_t stride{};
    int32_t shade{};
    int32_t key{};
    int32_t line_spans[10]{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    uint8_t samples_texels[16]{};
    oa::test::Ref active{};
    /// Index into ordinary_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& ordinary_row_cases = reference_file.cases<OrdinaryRowCase, 20>("ordinary_row");
inline const auto& ordinary_row_changes = reference_file.changes<168>("ordinary_row");

enum ShiftRowBuffer : int8_t {
    shift_row_line,
    shift_row_source,
    shift_row_colour,
    shift_row_depth,
    shift_row_display,
    shift_row_lut,
    shift_row_samples
};

struct ShiftRowCase {
    const char* name{};
    oa::test::Ref line_ref{};
    oa::test::Ref source_ref{};
    oa::test::Ref colour_ref{};
    oa::test::Ref depth_ref{};
    int32_t left{};
    int32_t limit{};
    int32_t stride{};
    int32_t shade{};
    int32_t key{};
    int32_t level{};
    int32_t line_spans[10]{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    uint8_t samples_texels[16]{};
    oa::test::Ref active{};
    /// Index into shift_row_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shift_row_cases = reference_file.cases<ShiftRowCase, 20>("shift_row");
inline const auto& shift_row_changes = reference_file.changes<153>("shift_row");

enum TexturedFaceBuffer : int8_t {
    textured_face_points,
    textured_face_mapping,
    textured_face_target,
    textured_face_colour,
    textured_face_depth,
    textured_face_display,
    textured_face_lut,
    textured_face_source,
    textured_face_samples
};

struct TexturedFaceCase {
    const char* name{};
    oa::test::Ref target_ref{};
    oa::test::Ref source_ref{};
    oa::test::Ref points_ref{};
    oa::test::Ref mapping_ref{};
    int32_t count{};
    uint32_t depth_test{};
    uint32_t shade{};
    uint32_t inside{};
    uint32_t level{};
    int32_t points_xyz[12]{};
    int32_t mapping_uv[8]{};
    uint16_t target_width{};
    uint16_t target_height{};
    oa::test::Ref target_data{};
    oa::test::Ref target_aux{};
    oa::test::Ref display_lookup{};
    uint32_t display_key{};
    uint16_t source_width{};
    uint16_t source_height{};
    oa::test::Ref source_data{};
    uint8_t samples_texels[16]{};
    oa::test::Ref active{};
    /// Index into textured_face_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& textured_face_cases =
    reference_file.cases<TexturedFaceCase, 17>("textured_face");
inline const auto& textured_face_changes = reference_file.changes<215>("textured_face");

/// Reconstructs the two shade rows used by the texture pictures.
std::span<const uint8_t> lighting(TestPlanes& planes, bool enabled) {
    constexpr uint8_t row[]{
        0x41,
        0x52,
        0x43,
        0x44,
        0x55,
        0x66,
        0x77,
        0x88,
        0x99,
        0x90,
        0x91,
        0x92,
        0x93,
        0x94,
        0x95,
        0x96
    };
    std::copy_n(row, 16, planes.shades.data() + 257);
    return enabled ? std::span<const uint8_t>(planes.shades) : std::span<const uint8_t>{};
}

/// Checks every write to the output rows, including adjustments at clipped edges.
template <class Case, class Changes>
void sample_row(const Case& c, const Changes& changes, int colour, int depth, int span) {
    TestPlanes actual, expected;
    auto row = std::bit_cast<PolygonSpanRow>(c.line_spans);
    auto wanted = std::bit_cast<std::array<uint8_t, 40>>(c.line_spans);
    const FaceLine line{
        actual.pixels.data(),
        c.depth_ref.buffer < 0 ? nullptr : actual.depth.data(),
        c.left,
        c.limit
    };
    FaceTexture texture{
        c.samples_texels, lighting(actual, c.shade != 0), static_cast<uint8_t>(c.key)
    };
    if constexpr (requires { c.level; }) {
        texture.level = static_cast<uint8_t>(c.level);
        ui_hud_overlay_span_case(row, line, texture, static_cast<uint8_t>(c.stride));
    } else
        ui_hud_overlay_span_edge(row, line, texture, c.stride);
    for (const auto& change : std::span(changes).subspan(c.first_change, c.change_count)) {
        if (change.buffer == span)
            wanted.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == colour || change.buffer == depth);
            (change.buffer == colour ? expected.pixels : expected.depth).at(change.offset) =
                change.value;
        }
    }
    OA_CHECK(std::memcmp(&row, wanted.data(), wanted.size()) == 0);
    OA_CHECK(actual.pixels == expected.pixels);
    OA_CHECK(actual.depth == expected.depth);
}

/// Exercises texture selection and sampling together on clipped and uncut faces.
void textured() {
    for (const auto& c : ordinary_row_cases)
        sample_row(
            c, ordinary_row_changes, ordinary_row_colour, ordinary_row_depth, ordinary_row_line
        );
    for (const auto& c : shift_row_cases)
        sample_row(c, shift_row_changes, shift_row_colour, shift_row_depth, shift_row_line);
    for (const auto& c : textured_face_cases) {
        TestPlanes actual, expected;
        std::copy_n(c.samples_texels, 16, actual.samples.data());
        const Picture picture{
            .width = c.target_width, .height = c.target_height, .data = 1, .aux = 2
        };
        const Picture source{.width = c.source_width, .height = c.source_height, .data = 3};
        const FaceTarget target{
            picture,
            actual.access,
            actual.rows,
            lighting(actual, c.shade != 0),
            static_cast<uint8_t>(c.level),
            c.depth_test != 0,
            c.inside != 0
        };
        const auto points = std::bit_cast<std::array<DepthVertex, 4>>(c.points_xyz);
        ui_hud_build_overlay_span(
            target,
            source,
            std::span(points).first(c.count),
            {},
            static_cast<uint8_t>(c.display_key)
        );
        for (const auto& change :
             std::span(textured_face_changes).subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == textured_face_colour || change.buffer == textured_face_depth);
            (change.buffer == textured_face_colour ? expected.pixels : expected.depth)
                .at(change.offset) = change.value;
        }
        OA_CHECK(actual.pixels == expected.pixels);
        OA_CHECK(actual.depth == expected.depth);
    }
}

} // namespace

int main() {
    edges();
    solid();
    textured();
    return oa::test::check_exit_status();
}
