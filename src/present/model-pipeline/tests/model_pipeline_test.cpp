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

oa::formats::gaf::Sequence sequence_of(std::string name, std::size_t frames) {
    oa::formats::gaf::Sequence sequence;
    sequence.name = std::move(name);
    sequence.frames.resize(frames);
    return sequence;
}

void check_texture_index() {
    oa::formats::gaf::Archive first, second;
    first.sequences.push_back(sequence_of("Foo", 1));
    first.sequences.push_back(sequence_of("UnitLogo1", 10));
    second.sequences.push_back(sequence_of("FOO", 2));
    second.sequences.push_back(sequence_of("Bar", 10));

    // One game's rule: the logo archive with ten frames; the other's: a
    // name holding logo with ten frames in any archive.
    oa::present::GameRenderProfile by_archive{};
    by_archive.team_sequence =
        [](void*, std::string_view archive, std::string_view, std::size_t frames) {
            return fold_texture_name(archive) == "textures/logos.gaf" && frames == 10;
        };
    oa::present::GameRenderProfile by_name{};
    by_name.team_sequence =
        [](void*, std::string_view, std::string_view sequence, std::size_t frames) {
            return fold_texture_name(sequence).find("logo") != std::string::npos && frames == 10;
        };

    const std::array<TextureArchiveInput, 2> archives{{
        {"textures/other.gaf", &first},
        {"textures/logos.gaf", &second},
    }};
    const TextureIndex index = build_texture_index(archives, by_archive);
    OA_CHECK(index.sequences.size() == 4);
    OA_CHECK(index.sequences[0].link == 1 && !index.sequences[0].team && index.sequences[0].first);
    OA_CHECK(index.sequences[1].link == 2 && !index.sequences[1].team);
    OA_CHECK(index.sequences[2].link == 3 && !index.sequences[2].first);
    OA_CHECK(index.sequences[3].link == 4 && index.sequences[3].team);

    const auto* found = find_texture_sequence(index, "fOO");
    OA_CHECK(found != nullptr && found->sequence == &first.sequences[0] && found->link == 1);
    OA_CHECK(find_texture_sequence(index, "missing") == nullptr);

    const TextureIndex named = build_texture_index(archives, by_name);
    OA_CHECK(!named.sequences[0].team && named.sequences[1].team && !named.sequences[3].team);
    const oa::present::GameRenderProfile none{};
    OA_CHECK(!is_team_sequence(none, "textures/logos.gaf", "UnitLogo1", 10));

    OA_CHECK(fold_texture_name("AbC-1.X") == "abc-1.x");
}

void check_texture_binding() {
    OA_CHECK(classify_texture_binding(0, false) == TextureBinding::empty);
    OA_CHECK(classify_texture_binding(1, false) == TextureBinding::single);
    OA_CHECK(classify_texture_binding(1, true) == TextureBinding::single);
    OA_CHECK(classify_texture_binding(2, false) == TextureBinding::animated);
    OA_CHECK(classify_texture_binding(10, true) == TextureBinding::team);
}

void check_step_cursors() {
    std::array<int, 3> order{};
    std::size_t at = 0;
    step_cursors_last_first(3, [&](std::size_t place) { order[at++] = static_cast<int>(place); });
    OA_CHECK((order == std::array<int, 3>{2, 1, 0}));
    step_cursors_last_first(0, [&](std::size_t) { OA_CHECK(false); });
}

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
    check_texture_index();
    check_texture_binding();
    check_step_cursors();
    check_two_planes();
    return oa::test::check_exit_status();
}
