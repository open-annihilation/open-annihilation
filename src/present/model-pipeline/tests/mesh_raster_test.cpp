// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The processor's drawing of a posed model's faces, and a pack's picture as
// palette indices. Each case lays its faces on a small pair of planes with a
// projection of its own: a point's x is its column, its z its row and its
// height its depth.
#include "oa/present/model_pipeline/mesh_raster.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace {

using namespace oa::present::model_pipeline;
namespace scene = oa::present::scene;
using oa::present::ModelPolicy;
using oa::present::ModelShading;
using oa::present::TextureTie;

constexpr int32_t side = 24;
constexpr uint8_t empty = 0xee;

/// A pair of planes, each pixel empty and at height 0.
struct Planes {
    std::vector<uint8_t> indices = std::vector<uint8_t>(side * side, empty);
    std::vector<uint8_t> depth = std::vector<uint8_t>(side * side, 0);

    [[nodiscard]] MeshPlanes planes() { return {indices.data(), depth.data(), side, side}; }

    [[nodiscard]] uint8_t at(int32_t column, int32_t row) const {
        return indices[static_cast<std::size_t>(row * side + column)];
    }

    [[nodiscard]] uint8_t height(int32_t column, int32_t row) const {
        return depth[static_cast<std::size_t>(row * side + column)];
    }
};

oa::present::drawing::DepthVertex place(void*, const scene::FixedPoint& point) {
    return {point.x >> 16, point.z >> 16, point.y >> 16};
}

/// One object of flat faces, each a rectangle or a triangle at one height,
/// and the faces a game would hand the shared backends for it.
struct Shape {
    oa::formats::objects3d::Model model{};
    std::vector<scene::MeshFace> faces{};
    std::vector<scene::MeshObject> objects{};
    std::vector<scene::MeshPiece> pieces{};
    scene::MeshModel mesh{};

    Shape() { model.objects.emplace_back(); }

    /// Adds a rectangle from (left, top) to (right, bottom), wound so that
    /// it is drawn: its corners run top left, top right, bottom right,
    /// bottom left.
    scene::MeshFace&
    rectangle(int32_t left, int32_t top, int32_t right, int32_t bottom, int32_t up) {
        return polygon({{left, top}, {right, top}, {right, bottom}, {left, bottom}}, up);
    }

    /// Adds a face of the given corners, in order, at one height.
    scene::MeshFace& polygon(std::initializer_list<std::array<int32_t, 2>> corners, int32_t up) {
        auto& object = model.objects[0];
        oa::formats::objects3d::Primitive primitive;
        for (const auto& corner : corners) {
            primitive.vertex_indices.push_back(static_cast<uint16_t>(object.vertices.size()));
            object.vertices.push_back({corner[0] << 16, up << 16, corner[1] << 16});
        }
        scene::MeshFace& face = faces.emplace_back();
        face.primitive = static_cast<uint32_t>(object.primitives.size());
        object.primitives.push_back(primitive);
        return face;
    }

    /// Readies the mesh and its one piece, posed as the object stands.
    void ready(uint8_t flags = scene::piece_visible) {
        objects.assign(1, scene::MeshObject{faces, false});
        mesh.model = &model;
        mesh.objects = objects;
        pieces.assign(1, scene::MeshPiece{0, flags, model.objects[0].vertices});
    }
};

/// A picture of four blocks, two texels a side each: 11 and 12 over 13 and 14.
const std::array<uint8_t, 16> block_texels{
    11, 11, 12, 12, 11, 11, 12, 12, 13, 13, 14, 14, 13, 13, 14, 14
};
const scene::FacePicture blocks{block_texels.data(), 4, 4};

/// The corners of a picture, each part 65536 for its far edge.
constexpr scene::PicturePoint top_left{0, 0};
constexpr scene::PicturePoint top_right{65536, 0};
constexpr scene::PicturePoint bottom_right{65536, 65536};
constexpr scene::PicturePoint bottom_left{0, 65536};

void covers_by_height_whatever_the_order() {
    Shape shape;
    // A high face first, a lower one over half of it after, and a third at
    // the first's height over its corner.
    scene::MeshFace& high = shape.rectangle(2, 2, 10, 10, 5);
    high.flags = scene::face_colored;
    high.color = 40;
    scene::MeshFace& low = shape.rectangle(6, 6, 14, 14, 3);
    low.flags = scene::face_colored;
    low.color = 50;
    scene::MeshFace& level = shape.rectangle(2, 2, 5, 5, 5);
    level.flags = scene::face_colored;
    level.color = 60;
    shape.ready();
    const ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    Planes drawn;
    draw_mesh(drawn.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(drawn.at(1, 1) == empty && drawn.height(1, 1) == 0);
    OA_CHECK(drawn.at(7, 4) == 40 && drawn.height(7, 4) == 5);
    // The lower face is drawn later and still lies under the higher one.
    OA_CHECK(drawn.at(8, 8) == 40 && drawn.height(8, 8) == 5);
    OA_CHECK(drawn.at(12, 12) == 50 && drawn.height(12, 12) == 3);
    // At one height the later face shows.
    OA_CHECK(drawn.at(3, 3) == 60);
    // The planes' last column and row are left as they were.
    Shape wide;
    scene::MeshFace& all = wide.rectangle(0, 0, side, side, 1);
    all.flags = scene::face_colored;
    all.color = 70;
    wide.ready();
    Planes whole;
    draw_mesh(whole.planes(), wide.mesh, wide.pieces, {}, look, place, nullptr);
    OA_CHECK(whole.at(side - 2, side - 2) == 70);
    OA_CHECK(whole.at(side - 1, 4) == empty && whole.at(4, side - 1) == empty);
}

void lays_a_packs_picture_by_its_own_corners() {
    // A square of two triangles, as a pack's model has them: each names its
    // last corner twice and lies on the picture by coordinates of its own.
    const std::array<scene::PicturePoint, 3> upper{top_left, top_right, bottom_right};
    const std::array<scene::PicturePoint, 3> lower{top_left, bottom_right, bottom_left};
    Shape shape;
    scene::MeshFace& first = shape.polygon({{0, 0}, {16, 0}, {16, 16}, {16, 16}}, 2);
    first.corners = upper;
    first.indexed = &blocks;
    scene::MeshFace& second = shape.polygon({{0, 0}, {16, 16}, {0, 16}, {0, 16}}, 2);
    second.corners = lower;
    second.indexed = &blocks;
    shape.ready();
    ModelPolicy policy{};
    policy.texture_key = 9;
    MeshLook look;
    look.policy = &policy;
    Planes drawn;
    draw_mesh(drawn.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    // A point well inside each block, on either side of the line the two
    // triangles share.
    OA_CHECK(drawn.at(5, 2) == 11);
    OA_CHECK(drawn.at(12, 3) == 12);
    OA_CHECK(drawn.at(14, 11) == 14);
    OA_CHECK(drawn.at(2, 5) == 11);
    OA_CHECK(drawn.at(3, 12) == 13);
    OA_CHECK(drawn.at(11, 14) == 14);
    OA_CHECK(drawn.height(12, 3) == 2 && drawn.at(18, 18) == empty);

    // A texel equal to the texture key is left out, with its height.
    std::array<uint8_t, 16> holed = block_texels;
    for (const std::size_t texel : {0U, 1U, 4U, 5U})
        holed[texel] = 9;
    const scene::FacePicture cut{holed.data(), 4, 4};
    shape.faces[0].indexed = &cut;
    shape.faces[1].indexed = &cut;
    Planes keyed;
    draw_mesh(keyed.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(keyed.at(5, 2) == empty && keyed.height(5, 2) == 0);
    OA_CHECK(keyed.at(2, 5) == empty);
    OA_CHECK(keyed.at(12, 3) == 12 && keyed.at(3, 12) == 13);
}

void stretches_a_picture_over_four_corners() {
    // One texel a column, so a pixel says which column it shows.
    const std::array<uint8_t, 4> column_texels{20, 21, 22, 23};
    const scene::FacePicture columns{column_texels.data(), 4, 1};
    Shape shape;
    shape.rectangle(0, 0, 16, 8, 1).picture = &columns;
    // A face of three corners shows a stretched picture only where the game
    // says so.
    shape.polygon({{0, 12}, {16, 12}, {16, 20}}, 1).picture = &columns;
    shape.ready();
    ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    // The far corners lie one texel short of the picture's edge: the
    // thirteenth of sixteen pixels shows the third of four columns.
    policy.texture_inset = 1;
    Planes inset;
    draw_mesh(inset.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(inset.at(1, 3) == 20 && inset.at(6, 3) == 21 && inset.at(13, 3) == 22);
    OA_CHECK(inset.at(14, 14) == empty);
    // With the corners on the edge it shows the fourth.
    policy.texture_inset = 0;
    policy.textured_triangles = true;
    Planes edge;
    draw_mesh(edge.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(edge.at(1, 3) == 20 && edge.at(6, 3) == 21 && edge.at(13, 3) == 23);
    OA_CHECK(edge.at(14, 14) != empty);
}

void shows_the_draws_team_and_the_running_picture() {
    std::array<uint8_t, 10> texels{};
    std::array<scene::FacePicture, 10> pictures{};
    for (std::size_t index = 0; index < pictures.size(); ++index) {
        texels[index] = static_cast<uint8_t>(100 + index);
        pictures[index] = {&texels[index], 1, 1};
    }
    oa::sim::sprite_animation::Cursor cursor;
    cursor.frame_index = 2;
    Shape shape;
    scene::MeshFace& team = shape.rectangle(0, 0, 8, 8, 1);
    team.flags = scene::face_animated | scene::face_team;
    team.sequence = pictures;
    scene::MeshFace& running = shape.rectangle(10, 0, 18, 8, 1);
    running.flags = scene::face_animated;
    running.sequence = pictures;
    running.cursor = &cursor;
    shape.ready();
    const ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    look.team = 3;
    Planes moving;
    draw_mesh(moving.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(moving.at(4, 4) == 103 && moving.at(14, 4) == 102);
    look.team = 7;
    look.still = true;
    Planes still;
    draw_mesh(still.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(still.at(4, 4) == 107 && still.at(14, 4) == 100);
}

void reads_a_lit_mesh_through_the_shade_table() {
    // Row r of the table makes of index i the index i + r.
    std::vector<uint8_t> table(32 * 256);
    for (std::size_t row = 0; row < 32; ++row)
        for (std::size_t index = 0; index < 256; ++index)
            table[row * 256 + index] = static_cast<uint8_t>(index + row);
    const std::array<scene::PicturePoint, 3> upper{top_left, top_right, bottom_right};
    Shape shape;
    scene::MeshFace& picture = shape.polygon({{0, 0}, {16, 0}, {16, 16}, {16, 16}}, 1);
    picture.corners = upper;
    picture.indexed = &blocks;
    scene::MeshFace& plain = shape.rectangle(0, 18, 8, 22, 1);
    plain.flags = scene::face_colored;
    plain.color = 14;
    // No light: every lit face takes the ambient row, 5.
    ModelPolicy policy{};
    policy.shading = ModelShading::face_ambient;
    policy.ambient = 5;
    policy.texture_key = 9;
    // The index a texel of 14 becomes at row 5.
    policy.image_key = 19;
    MeshLook look;
    look.policy = &policy;
    look.lit = true;
    look.shade = table;
    shape.ready(scene::piece_visible | scene::piece_lit);
    Planes lit;
    draw_mesh(lit.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(lit.at(5, 2) == 11 + 5 && lit.at(12, 3) == 12 + 5);
    // A pack's texel the shade would make the image's key takes the row
    // above, so it is no hole; a face of one colour keeps the game's rule.
    OA_CHECK(lit.at(14, 11) == 14 + 6);
    OA_CHECK(lit.at(3, 20) == 19);
    // A piece that does not take the light reads the unlit row.
    shape.ready(scene::piece_visible);
    Planes unlit;
    draw_mesh(unlit.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(unlit.at(5, 2) == 11 + unlit_shade_row);
    // A mesh that is not lit reads no table.
    look.lit = false;
    Planes direct;
    draw_mesh(direct.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(direct.at(5, 2) == 11 && direct.at(14, 11) == 14 && direct.at(3, 20) == 14);
}

void draws_the_pieces_a_pass_names() {
    Shape shape;
    scene::MeshFace& face = shape.rectangle(2, 2, 10, 10, 1);
    face.flags = scene::face_colored;
    face.color = 33;
    const ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    const PiecePass kept{
        scene::piece_visible | scene::piece_cached, scene::piece_visible | scene::piece_cached
    };
    const PiecePass moving{scene::piece_visible | scene::piece_cached, scene::piece_visible};
    const auto shows = [&](uint8_t flags, PiecePass pass) {
        shape.ready(flags);
        Planes drawn;
        draw_mesh(drawn.planes(), shape.mesh, shape.pieces, pass, look, place, nullptr);
        return drawn.at(5, 5) == 33;
    };
    OA_CHECK(shows(scene::piece_visible | scene::piece_cached, kept));
    OA_CHECK(!shows(scene::piece_visible, kept));
    OA_CHECK(shows(scene::piece_visible, moving));
    OA_CHECK(!shows(scene::piece_visible | scene::piece_cached, moving));
    OA_CHECK(shows(scene::piece_visible | scene::piece_cached, {}));
    OA_CHECK(!shows(scene::piece_cached, {}));
}

void an_unlit_picture_can_yield_at_one_height() {
    const std::array<uint8_t, 1> first_texel{81};
    const std::array<uint8_t, 1> second_texel{82};
    const scene::FacePicture first{first_texel.data(), 1, 1};
    const scene::FacePicture second{second_texel.data(), 1, 1};
    Shape shape;
    shape.rectangle(2, 2, 10, 10, 4).picture = &first;
    shape.rectangle(2, 2, 10, 10, 4).picture = &second;
    shape.ready();
    ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    Planes later;
    draw_mesh(later.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(later.at(5, 5) == 82);
    policy.unlit_texture_tie = TextureTie::first;
    Planes earlier;
    draw_mesh(earlier.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(earlier.at(5, 5) == 81);
}

void a_cover_lies_over_every_face_in_place_of_its_own() {
    // A face of one colour, a square of a pack's two triangles with a picture
    // and coordinates of their own, and a game's own face with a picture.
    const std::array<uint8_t, 1> plain_texel{99};
    const scene::FacePicture plain{plain_texel.data(), 1, 1};
    const std::array<scene::PicturePoint, 3> upper{top_left, top_left, top_left};
    const std::array<scene::PicturePoint, 3> lower{top_left, top_left, top_left};
    Shape shape;
    scene::MeshFace& colour = shape.rectangle(0, 0, 8, 8, 1);
    colour.flags = scene::face_colored;
    colour.color = 40;
    scene::MeshFace& first = shape.polygon({{12, 0}, {20, 0}, {20, 8}, {20, 8}}, 1);
    first.corners = upper;
    first.indexed = &plain;
    scene::MeshFace& second = shape.polygon({{12, 0}, {20, 8}, {12, 8}, {12, 8}}, 1);
    second.corners = lower;
    second.indexed = &plain;
    shape.rectangle(0, 12, 8, 20, 1).picture = &plain;
    shape.ready();
    ModelPolicy policy{};
    policy.texture_inset = 0;
    MeshLook look;
    look.policy = &policy;
    Planes own;
    draw_mesh(own.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(own.at(2, 2) == 40 && own.at(6, 6) == 40);
    OA_CHECK(own.at(18, 2) == 99 && own.at(14, 6) == 99 && own.at(2, 14) == 99);
    // In stone each shows the four blocks of the cover, stretched over its
    // corners: the pack's first triangle from the picture's top left, top
    // right and bottom right, though every corner of its own names one texel.
    look.cover = &blocks;
    Planes stone;
    draw_mesh(stone.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(stone.at(1, 1) == 11 && stone.at(6, 1) == 12);
    OA_CHECK(stone.at(1, 6) == 13 && stone.at(6, 6) == 14);
    OA_CHECK(stone.at(15, 1) == 11 && stone.at(18, 1) == 12 && stone.at(19, 5) == 14);
    OA_CHECK(stone.at(1, 13) == 11 && stone.at(6, 18) == 14);
    for (const uint8_t index : stone.indices)
        OA_CHECK(index != 40 && index != 99);
    // A cover without texels covers nothing.
    const scene::FacePicture none{};
    look.cover = &none;
    Planes bare;
    draw_mesh(bare.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
    OA_CHECK(bare.indices == own.indices);
}

void leaves_out_a_face_turned_away() {
    // The same square with its corners in the other order: bottom left, bottom
    // right, top right, top left.
    Shape shape;
    scene::MeshFace& away = shape.polygon({{2, 10}, {10, 10}, {10, 2}, {2, 2}}, 1);
    away.flags = scene::face_colored;
    away.color = 44;
    shape.ready();
    ModelPolicy policy{};
    MeshLook look;
    look.policy = &policy;
    for (const bool from_pack : {false, true})
        for (const bool by_first_corners : {false, true}) {
            shape.mesh.from_pack = from_pack;
            policy.faced_by_first_corners = by_first_corners;
            Planes planes;
            draw_mesh(planes.planes(), shape.mesh, shape.pieces, {}, look, place, nullptr);
            OA_CHECK(planes.at(5, 5) == empty);
        }
}

void indexes_a_packs_picture() {
    // A grey palette whose index is its level; 0 and 255 are the game's keys.
    std::array<uint8_t, 1024> palette{};
    for (std::size_t index = 0; index < 256; ++index)
        for (std::size_t channel = 0; channel < 3; ++channel)
            palette[index * 4 + channel] = static_cast<uint8_t>(index);
    ModelPolicy policy{};
    policy.texture_key = 0;
    policy.image_key = 255;
    // Black, white, the grey of level 128 and a clear white.
    const std::array<uint8_t, 16> texels{
        0, 0, 0, 255, 255, 255, 255, 255, 128, 128, 128, 255, 255, 255, 255, 0
    };
    scene::ColourPicture picture{"body", texels.data(), 2, 2, false};
    PaletteMatch match(palette, policy);
    std::array<uint8_t, 4> indices{7, 7, 7, 7};
    index_picture(picture, match, policy.texture_key, indices);
    // Black's own index is the texture key and white's the image key: each
    // takes the nearest index that is neither.
    OA_CHECK(indices[0] == 1 && indices[1] == 254 && indices[2] == 128 && indices[3] == 254);
    // A cut-out picture's clear texel takes the texture key.
    picture.cut_out = true;
    index_picture(picture, match, policy.texture_key, indices);
    OA_CHECK(indices[0] == 1 && indices[3] == 0);
    // A span of another size is left as it is.
    std::array<uint8_t, 3> short_span{7, 7, 7};
    index_picture(picture, match, policy.texture_key, short_span);
    OA_CHECK(short_span[0] == 7 && short_span[2] == 7);
}

} // namespace

int main() {
    covers_by_height_whatever_the_order();
    lays_a_packs_picture_by_its_own_corners();
    stretches_a_picture_over_four_corners();
    shows_the_draws_team_and_the_running_picture();
    reads_a_lit_mesh_through_the_shade_table();
    draws_the_pieces_a_pass_names();
    an_unlit_picture_can_yield_at_one_height();
    a_cover_lies_over_every_face_in_place_of_its_own();
    leaves_out_a_face_turned_away();
    indexes_a_packs_picture();
    return oa::test::check_exit_status();
}
