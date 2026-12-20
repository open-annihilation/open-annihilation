// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/model_pipeline.hpp"

#include "oa/present/drawing/planes.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

namespace {

using namespace oa::present::model_pipeline;
using oa::present::ModelPolicy;
using oa::present::ModelShading;

void check_projection() {
    const auto body = project_fixed(2 << 16, 3 << 16, 4 << 16, 1, false, false);
    OA_CHECK(body.x == 2 && body.y == -5 && body.depth == 3);
    const auto shadow = project_fixed(2 << 16, 3 << 16, 4 << 16, 1, true, false);
    OA_CHECK(shadow.x == 2 && shadow.y == -4 && shadow.depth == 3);
    const auto doubled = project_fixed(2 << 16, 3 << 16, 4 << 16, 1, false, true);
    OA_CHECK(doubled.x == 4 && doubled.y == -11 && doubled.depth == 3);
    const auto detailed = project_fixed(2 << 16, 3 << 16, 4 << 16, 2, false, false);
    OA_CHECK(detailed.x == 1 && detailed.y == -2 && detailed.depth == 3);

    const auto past = project_fixed(0, 0, (1 << 16) + 1, 1, false, false);
    OA_CHECK(past.x == 0 && past.y == -2 && past.depth == 0);

    const auto screen = project_screen(10, 8, -5, false);
    OA_CHECK(screen.x == 10 && screen.y == -9 && screen.depth == 8);
    const auto screen_shadow = project_screen(10, 8, -5, true);
    OA_CHECK(screen_shadow.x == 12 && screen_shadow.y == -7 && screen_shadow.depth == 8);
}

void check_shade() {
    ModelPolicy corner{};
    corner.light = {-0.8F, 1.0F, 0.25F};
    corner.light_scale = 5.0F;
    corner.shading = ModelShading::corner_wrapped;
    OA_CHECK(shade_row(corner, 0.0F, 1.0F, 0.0F) == 5);
    OA_CHECK(shade_row(corner, 0.0F, -1.0F, 0.0F) == 27);
    OA_CHECK(shade_row(corner, 1.0F, 0.0F, 0.0F) == 28);

    ModelPolicy face{};
    face.light = {-0.464991F, 0.813733F, -0.348743F};
    face.light_scale = 19.0F;
    face.shading = ModelShading::face_ambient;
    face.ambient = 5;
    OA_CHECK(shade_row(face, 0.0F, 1.0F, 0.0F) == 5);
    OA_CHECK(shade_row(face, 0.0F, -1.0F, 0.0F) == 20);
    OA_CHECK(shade_row(face, 1.0F, 0.0F, 0.0F) == 13);
    OA_CHECK(shade_row(face, 0.0F, 0.0F, 1.0F) == 11);
}

void check_sort() {
    std::array<int32_t, 4> items{0, 1, 2, 3};
    std::array<int32_t, 4> heights{10, 30, 20, 40};
    const bool selected = sort_piece_faces(heights, 2, [&](uint32_t a, uint32_t b) {
        std::swap(items[a], items[b]);
    });
    OA_CHECK(selected);
    OA_CHECK((items == std::array<int32_t, 4>{2, 0, 1, 3}));
    OA_CHECK((heights == std::array<int32_t, 4>{20, 10, 30, 40}));

    std::array<int32_t, 3> plain{0, 1, 2};
    std::array<int32_t, 3> plain_heights{30, 20, 10};
    const bool none = sort_piece_faces(plain_heights, -1, [&](uint32_t a, uint32_t b) {
        std::swap(plain[a], plain[b]);
    });
    OA_CHECK(!none);
    OA_CHECK((plain == std::array<int32_t, 3>{0, 2, 1}));
}

void check_bounds() {
    Bounds bounds;
    bounds.extend(5, -3);
    bounds.extend(-2, 7);
    bounds.extend(0, 0);
    const Frame frame = frame_of(bounds, 2);
    OA_CHECK(frame.width == 11 && frame.height == 14);
    OA_CHECK(frame.origin_x == 4 && frame.origin_y == 5);

    Bounds origin;
    origin.extend(-5, 3);
    OA_CHECK(origin.min_x == -5 && origin.max_x == 0 && origin.min_y == 0 && origin.max_y == 3);

    Bounds empty(true);
    OA_CHECK(empty.empty());
    empty.extend(5, -3);
    empty.extend(-2, 7);
    OA_CHECK(!empty.empty());
    OA_CHECK(empty.min_x == -2 && empty.max_x == 5 && empty.min_y == -3 && empty.max_y == 7);
}

void check_normal() {
    // Two corners at one point give no direction: the walks, not this
    // function, keep the straight-up normal for a repeated corner index.
    const auto coincident = face_normal(1, 2, 3, 4, 5, 6, 1, 2, 3);
    OA_CHECK(std::isnan(coincident.y));
    const auto flat = face_normal(1, 0, 0, 0, 0, 0, 0, 0, 1);
    OA_CHECK(flat.x == 0.0F && flat.y == -1.0F && flat.z == 0.0F);
    const auto level = face_normal(0, 0, 1, 0, 0, 0, 1, 0, 0);
    OA_CHECK(level.x == 0.0F && level.y == 1.0F && level.z == 0.0F);
}

struct FakePicture {
    uint16_t width{}, height{};
    int data{}, aux{};
};

void check_two_planes() {
    std::size_t pixels = 0;
    OA_CHECK(two_plane_size(3, 2, 65535, 100, pixels) && pixels == 6);
    OA_CHECK(two_plane_size(2, 2, 2, 100, pixels) && pixels == 4);
    OA_CHECK(!two_plane_size(-1, 0, 65535, 100, pixels));
    OA_CHECK(!two_plane_size(-1, 2, 65535, 100, pixels));
    OA_CHECK(!two_plane_size(3, 2, 2, 100, pixels));
    OA_CHECK(!two_plane_size(30, 20, 65535, 100, pixels));

    FakePicture picture;
    oa::present::drawing::create_two_planes(picture, 3, 2, [](std::size_t bytes) {
        OA_CHECK(bytes == 12);
        return 100;
    });
    OA_CHECK(picture.width == 3 && picture.height == 2);
    OA_CHECK(picture.data == 100 && picture.aux == 106);
}

} // namespace

int main() {
    check_projection();
    check_shade();
    check_sort();
    check_bounds();
    check_normal();
    check_two_planes();
    return oa::test::check_exit_status();
}
