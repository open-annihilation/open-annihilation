// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Models a game draws as two pictures over one depth plane
// (MeshDraw::layered), on SDL's software renderer: what each picture hides of
// the other, how one that fades mixes, its colours in the light, under water
// and dying, and its shadow. Every model is made here of plates that face the
// viewer, so each expected pixel is worked out by hand.

#include "oa/present/card_scene/battle_stage.hpp"
#include "oa/present/card_scene/full_supersampling.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"
#include "oa/present/drawing/rle.hpp"
#include "oa/present/scene/model_values.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scene_card.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace {

namespace scene = oa::present::scene;
using oa::formats::objects3d::FixedVector3;
using oa::present::ColourTables;
using oa::present::PictureUse;
using oa::present::TextureTie;

using Colour = oa::test::CardColour;

constexpr int32_t canvas_width = 128;
constexpr int32_t canvas_height = 96;
constexpr int32_t fixed_one = 65536;
/// The map pixel every model stands on.
constexpr int32_t stand_x = 40;
constexpr int32_t stand_y = 40;
constexpr Colour ground{200, 120, 64};
constexpr uint8_t body = 20;
constexpr uint8_t part = 40;
constexpr uint8_t third = 60;
constexpr uint8_t clear_index = 9;
constexpr uint8_t left_out_texel = 5;
constexpr uint8_t dying = 255;
/// What the table under water adds to an index, and a shade row to one.
constexpr uint8_t blue_step = 100;

/// The palette: every index a colour of its own.
Colour colour_of(uint8_t index) {
    return {index, static_cast<uint8_t>(255 - index), static_cast<uint8_t>(index * 7 & 0xFF)};
}

/// The rules of a game that draws its models so.
struct Rules {
    std::array<uint8_t, 1024> palette{};
    std::array<uint8_t, 256> blue{};
    std::array<uint8_t, 8192> shade{};
    oa::present::GameRenderProfile profile{};

    Rules() {
        for (std::size_t index = 0; index < 256; ++index) {
            const Colour colour = colour_of(static_cast<uint8_t>(index));
            std::copy(colour.begin(), colour.end(), palette.begin() + index * 4);
            blue[index] = static_cast<uint8_t>(index + blue_step);
            for (std::size_t row = 0; row < 32; ++row)
                shade[row * 256 + index] = static_cast<uint8_t>(index + row);
        }
        profile.context = this;
        profile.colours = [](void* context, PictureUse, uint8_t) {
            const auto& rules = *static_cast<Rules*>(context);
            ColourTables colours;
            colours.palette = rules.palette;
            colours.blue = rules.blue;
            colours.shade = rules.shade;
            return colours;
        };
        profile.model.shading = oa::present::ModelShading::face_ambient;
        profile.model.light = {0.6F, 0.8F, 0.0F};
        profile.model.light_scale = 20.0F;
        profile.model.ambient = 3;
        profile.model.texture_key = left_out_texel;
        profile.model.image_key = clear_index;
        profile.model.textured_triangles = true;
        profile.model.unlit_texture_tie = TextureTie::first;
        profile.model.texture_inset = 0;
        profile.blend_steps = 32;
    }

    Rules(const Rules&) = delete;
    Rules& operator=(const Rules&) = delete;
};

/// A plate by the frame pixels it covers from the model's position, with a
/// height at its left edge and at its right one.
struct Plate {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    int32_t height{};
    uint8_t colour{};
    std::optional<int32_t> right_height{};
    const scene::FacePicture* picture{};
    bool triangle{};                                   ///< without its bottom left corner
    std::optional<std::array<int32_t, 2>> top_right{}; ///< where that corner is instead
    /// A graphics pack's picture in colours of its own, and where the
    /// plate's corners lie on it.
    const scene::ColourPicture* colours{};
    std::span<const scene::PicturePoint> corners{};
};

/// A pack's picture of one index's colour, and a plate's corners on the whole of it.
struct PackPicture {
    std::array<uint8_t, 256> texels{};
    std::array<scene::PicturePoint, 4> corners{
        {{0, 0}, {fixed_one, 0}, {fixed_one, fixed_one}, {0, fixed_one}}
    };
    scene::ColourPicture picture{};

    explicit PackPicture(uint8_t index) : PackPicture(colour_of(index)) {}

    explicit PackPicture(const Colour& colour) {
        for (std::size_t at = 0; at < texels.size(); at += 4) {
            std::copy(colour.begin(), colour.end(), texels.begin() + at);
            texels[at + 3] = 255;
        }
        picture = {"pack", texels.data(), 8, 8};
    }

    /// Leaves out the right half of the picture.
    void cut_right_half() {
        for (std::size_t at = 3; at < texels.size(); at += 4)
            if (at / 4 % 8 >= 4)
                texels[at] = 0;
        picture.cut_out = true;
    }

    /// Returns a plate covered by the picture.
    [[nodiscard]] Plate over(Plate plate) const {
        plate.colours = &picture;
        plate.corners = corners;
        return plate;
    }

    PackPicture(const PackPicture&) = delete;
    PackPicture& operator=(const PackPicture&) = delete;
};

/// A model of one piece kept in the first picture and one in the second.
struct Layers {
    std::shared_ptr<oa::formats::objects3d::Model> source =
        std::make_shared<oa::formats::objects3d::Model>();
    std::array<std::vector<scene::MeshFace>, 2> faces;
    std::array<scene::MeshObject, 2> objects;
    std::array<std::vector<FixedVector3>, 2> points;
    scene::MeshModel model;

    Layers(const std::vector<Plate>& kept, const std::vector<Plate>& moving) {
        source->objects.resize(2);
        source->objects[0].first_child = 1;
        source->objects[1].parent = 0;
        for (std::size_t piece = 0; piece < 2; ++piece) {
            auto& object = source->objects[piece];
            for (const Plate& plate : piece == 0 ? kept : moving)
                add(piece, object, plate);
            object.vertices.resize(points[piece].size());
            for (std::size_t at = 0; at < points[piece].size(); ++at) {
                const FixedVector3& point = points[piece][at];
                object.vertices[at] = {-point.x, point.y, -point.z};
            }
            objects[piece].faces = faces[piece];
        }
        model.model = source.get();
        model.owner = source;
        model.objects = objects;
        for (const auto& piece : faces)
            for (const auto& face : piece)
                model.from_pack = model.from_pack || face.colours != nullptr;
    }

    void add(std::size_t piece, oa::formats::objects3d::Object& object, const Plate& plate) {
        const auto first = static_cast<uint16_t>(points[piece].size());
        const int32_t far = plate.right_height.value_or(plate.height);
        const auto corner = [&](int32_t x, int32_t y, int32_t height) {
            points[piece].push_back(
                {x * fixed_one, height * fixed_one, -(y + (height >> 1)) * fixed_one}
            );
        };
        corner(plate.left, plate.top, plate.height);
        const auto second = plate.top_right.value_or(std::array{plate.right, plate.top});
        corner(second[0], second[1], far);
        corner(plate.right, plate.bottom, far);
        corner(plate.left, plate.bottom, plate.height);
        oa::formats::objects3d::Primitive primitive;
        primitive.vertex_indices = {
            first, static_cast<uint16_t>(first + 1), static_cast<uint16_t>(first + 2)
        };
        if (!plate.triangle)
            primitive.vertex_indices.push_back(static_cast<uint16_t>(first + 3));
        scene::MeshFace face;
        face.primitive = static_cast<uint32_t>(object.primitives.size());
        face.color = plate.colour;
        face.picture = plate.picture;
        face.colours = plate.colours;
        face.corners = plate.corners;
        if (plate.picture == nullptr && plate.colours == nullptr)
            face.flags = scene::face_colored;
        else if (plate.picture != nullptr)
            primitive.texture_name = "t" + std::to_string(piece) + std::to_string(face.primitive);
        object.primitives.push_back(primitive);
        faces[piece].push_back(face);
    }

    Layers(const Layers&) = delete;
    Layers& operator=(const Layers&) = delete;
};

/// A frame of the canvas's size and the card it is drawn on.
struct Fixture : oa::test::SceneCard {
    Rules rules;
    scene::Frame frame;
    bool new_unit_shadows{};
    oa::app::full_supersampling::WorldTarget world;
    std::size_t sampled_vertices{}; ///< the vertices draw_sampled handed the card last

    Fixture() : SceneCard(canvas_width, canvas_height) { fit(frame); }

    /// Puts a model in the frame and returns its mesh.
    scene::MeshDraw& stand(const Layers& layers) {
        frame.draws.clear();
        frame.meshes.clear();
        frame.mesh_pieces.clear();
        for (uint32_t piece = 0; piece < 2; ++piece)
            frame.mesh_pieces.push_back(
                {piece,
                 static_cast<uint8_t>(
                     scene::piece_visible | scene::piece_lit |
                     (piece == 0 ? scene::piece_cached : 0)
                 ),
                 layers.points[piece]}
            );
        scene::MeshDraw mesh;
        mesh.id = 1;
        mesh.model = &layers.model;
        mesh.piece_count = 2;
        mesh.position = {stand_x * fixed_one, 0, stand_y * fixed_one};
        mesh.drawn = true;
        mesh.layered = true;
        mesh.piece_still = true;
        frame.meshes.push_back(mesh);
        frame.draws.push_back({scene::DrawKind::model, 0});
        return frame.meshes.back();
    }

    /// Draws the frame over the ground's colour.
    void draw() {
        auto read = inputs(frame, rules.profile);
        read.models.new_unit_shadows = new_unit_shadows;
        SceneCard::draw(read, ground);
    }

    /// Draws the frame over the ground's colour with anti-aliasing, as the
    /// games do: through a world target of `factor` samples along each axis of
    /// a pixel, reduced onto the canvas.
    void draw_sampled(uint32_t factor) {
        namespace card = oa::present::card;
        namespace sampling = oa::app::full_supersampling;
        const auto plan = sampling::plan_world_target(
            1.0F, factor, canvas_width, canvas_height, sampling::ZoomedOut::world_target
        );
        sampling::ensure_world_target(
            executor, world, factor, plan.factor, plan.size_width, plan.size_height, {}
        );
        OA_CHECK(plan.factor == factor && world.supersample == factor);
        auto read = inputs(frame, rules.profile);
        read.models.new_unit_shadows = new_unit_shadows;
        read.sprites.view.target = world.world_target;
        read.sprites.view.target_factor = factor;
        card::CardFrame built;
        card::Batch clear;
        clear.operation = card::Operation::clear;
        clear.target = world.world_target;
        clear.colour = {ground[0] / 255.0F, ground[1] / 255.0F, ground[2] / 255.0F, 1.0F};
        built.batches.push_back(clear);
        stage.begin_frame({}, false);
        stage.emit(read, built);
        card::Batch reduce;
        reduce.operation = card::Operation::resolve;
        reduce.source = world.world_target;
        reduce.destination = plan.destination;
        built.batches.push_back(reduce);
        OA_CHECK(card::check_frame(built).empty());
        OA_CHECK(executor.execute(built, nullptr));
        OA_CHECK(SDL_FlushRenderer(renderer));
        sampled_vertices = built.vertices.size();
    }

    /// Returns a pixel of the canvas counted from the model's position.
    [[nodiscard]] Colour at(int32_t x, int32_t y) const {
        return SceneCard::at(stand_x + x, stand_y + y);
    }

    /// Tells whether a pixel shows an index of the palette.
    [[nodiscard]] bool shows(int32_t x, int32_t y, uint8_t index) const {
        const Colour drawn = at(x, y);
        const bool same = drawn == colour_of(index);
        if (!same)
            std::fprintf(
                stderr,
                "pixel %d, %d: index %d expected, drawn %d %d %d\n",
                x,
                y,
                index,
                drawn[0],
                drawn[1],
                drawn[2]
            );
        return same;
    }
};

/// Tells whether two colours differ by no more than the rounding of a blend.
bool near(const Colour& drawn, const Colour& expected) {
    bool same = true;
    for (std::size_t channel = 0; channel < drawn.size(); ++channel)
        same = same && std::abs(int{drawn[channel]} - int{expected[channel]}) <= 2;
    return same;
}

/// The colour left where a share of 32nds of a colour lies over another.
Colour mixed(const Colour& over, const Colour& under, int steps) {
    Colour out{};
    for (std::size_t channel = 0; channel < out.size(); ++channel)
        out[channel] =
            static_cast<uint8_t>((over[channel] * steps + under[channel] * (32 - steps)) / 32);
    return out;
}

/// The higher of the two pictures shows, whichever is drawn first.
void test_depth() {
    Fixture fixture;
    const Layers lower({{0, 0, 16, 16, 10, body}}, {{8, 8, 24, 24, 4, part}});
    fixture.stand(lower);
    fixture.draw();
    OA_CHECK(fixture.shows(2, 2, body));
    OA_CHECK(fixture.shows(12, 12, body));
    OA_CHECK(fixture.shows(20, 20, part));
    OA_CHECK(fixture.at(20, 2) == ground);
    const Layers higher({{0, 0, 16, 16, 10, body}}, {{8, 8, 24, 24, 20, part}});
    fixture.stand(higher);
    fixture.draw();
    OA_CHECK(fixture.shows(2, 2, body));
    OA_CHECK(fixture.shows(12, 12, part));
    OA_CHECK(fixture.shows(20, 20, part));
}

/// Each picture of one that fades is laid down once: faces that overlap in
/// one picture mix once, and both pictures where the second is not hidden.
void test_fading() {
    Fixture fixture;
    const Colour half_body = mixed(colour_of(body), ground, 16);
    const std::vector<Plate> kept{{0, 0, 16, 16, 10, body}, {0, 0, 6, 6, 12, third}};
    const Layers over(kept, {{8, 8, 24, 24, 20, part}});
    const Layers under(kept, {{8, 8, 24, 24, 4, part}});
    for (const bool by_opacity : {true, false}) {
        auto& mesh = fixture.stand(over);
        if (by_opacity)
            mesh.opacity = uint8_t{135}; // 16 of 32
        else
            mesh.translucent = true;
        fixture.draw();
        OA_CHECK(near(fixture.at(2, 2), mixed(colour_of(third), ground, 16)));
        OA_CHECK(near(fixture.at(12, 3), half_body));
        OA_CHECK(near(fixture.at(12, 12), mixed(colour_of(part), half_body, 16)));
        OA_CHECK(near(fixture.at(20, 20), mixed(colour_of(part), ground, 16)));
        OA_CHECK(fixture.at(30, 30) == ground);
    }
    fixture.stand(under).opacity = uint8_t{135};
    fixture.draw();
    OA_CHECK(near(fixture.at(12, 12), half_body));
    OA_CHECK(near(fixture.at(20, 20), mixed(colour_of(part), ground, 16)));
    // At the strongest it still lets one part in 32 through.
    fixture.stand(under).opacity = uint8_t{255};
    fixture.draw();
    OA_CHECK(near(fixture.at(2, 12), mixed(colour_of(body), ground, 31)));
    OA_CHECK(fixture.at(2, 12) != colour_of(body));
}

/// A see-through model is smoothed as finely as the battlefield it is drawn
/// into: a pixel an edge crosses takes the part of the model's share that lies
/// on it. The plates' slanted edge runs from corner to corner of its pixels.
void test_fading_smoothed() {
    std::array<uint8_t, 64> texels{};
    texels.fill(third);
    const scene::FacePicture picture{texels.data(), 8, 8};
    Fixture fixture;
    // As a game does whose own drawing samples a pixel at its corner.
    fixture.rules.profile.model.sampled_at_corner = true;
    Plate plain{0, 0, 16, 16, 10, body};
    plain.triangle = true;
    Plate textured{24, 0, 40, 16, 10, 0};
    textured.triangle = true;
    textured.picture = &picture;
    // Its top slants, so that no row of pixels stays on one row of texels: SDL's
    // software renderer fills a rectangle that reads no height of its texture
    // with the vertices' colour.
    textured.top_right = {40, 1};
    const Layers layers({plain, textured}, {});
    fixture.stand(layers).opacity = uint8_t{135}; // 16 of 32
    const auto edge_shares = [&](int32_t left, uint8_t index) {
        const Colour half = mixed(colour_of(index), ground, 16);
        int between = 0;
        for (int32_t step = 2; step < 14; ++step) {
            OA_CHECK(near(fixture.at(left + step + 2, step), half));
            OA_CHECK(fixture.at(left + step - 2, step) == ground);
            // The edge halves the pixel it crosses, give or take the samples
            // that lie on it. Red tells the plates from the ground best.
            for (int32_t beside = -1; beside <= 1; ++beside) {
                const int covered = int{ground[0]} - int{fixture.at(left + step + beside, step)[0]};
                const int whole = int{ground[0]} - int{half[0]};
                between += covered * 5 > whole && covered * 5 < whole * 4 ? 1 : 0;
            }
        }
        return between;
    };
    fixture.draw();
    const Colour drawn_plain = fixture.at(8, 8);
    OA_CHECK(edge_shares(0, body) == 0 && edge_shares(24, third) == 0);
    for (const uint32_t samples : {4U, 2U, 4U}) {
        fixture.draw_sampled(samples);
        OA_CHECK(edge_shares(0, body) >= 12);
        OA_CHECK(edge_shares(24, third) >= 12);
    }
    // One sample a pixel after them is the picture before them.
    fixture.draw();
    OA_CHECK(edge_shares(0, body) == 0 && edge_shares(24, third) == 0);
    OA_CHECK(fixture.at(8, 8) == drawn_plain);
}

/// A face of the image key leaves a hole in its own picture alone, and one of
/// the first picture hides what the second has behind it.
void test_holes() {
    Fixture fixture;
    const Layers moving(
        {{0, 0, 16, 16, 10, body}}, {{8, 8, 24, 24, 20, part}, {12, 12, 24, 24, 30, clear_index}}
    );
    fixture.stand(moving);
    fixture.draw();
    OA_CHECK(fixture.shows(10, 10, part));
    OA_CHECK(fixture.shows(14, 14, body));
    OA_CHECK(fixture.at(20, 20) == ground);
    const Layers kept(
        {{0, 0, 16, 16, 10, body}, {4, 4, 12, 12, 30, clear_index}}, {{8, 8, 24, 24, 20, part}}
    );
    fixture.stand(kept);
    fixture.draw();
    OA_CHECK(fixture.shows(2, 2, body));
    OA_CHECK(fixture.at(6, 6) == ground);
    OA_CHECK(fixture.at(10, 10) == ground);
    OA_CHECK(fixture.shows(14, 14, part));
}

/// A texture shows whole, without the texels it leaves out, on faces of four
/// corners and of three.
void test_textures() {
    std::array<uint8_t, 64> texels{};
    for (std::size_t at = 0; at < texels.size(); ++at)
        texels[at] = static_cast<uint8_t>(64 + at);
    texels[0] = left_out_texel;
    const scene::FacePicture picture{texels.data(), 8, 8};
    Fixture fixture;
    Plate plate{0, 0, 16, 16, 10, 0};
    plate.picture = &picture;
    Plate corner{24, 0, 40, 16, 10, 0};
    corner.picture = &picture;
    corner.triangle = true;
    const Layers layers({plate, corner}, {});
    fixture.stand(layers);
    fixture.draw();
    // Two pixels to a texel, the last texel as wide as the others.
    OA_CHECK(fixture.at(0, 0) == ground);
    for (int32_t y = 0; y < 16; ++y)
        for (int32_t x = y < 2 ? 2 : 0; x < 16; ++x)
            OA_CHECK(fixture.shows(x, y, texels[static_cast<std::size_t>(y / 2 * 8 + x / 2)]));
    OA_CHECK(fixture.shows(24 + 13, 2, texels[1 * 8 + 6]));
    OA_CHECK(fixture.at(24 + 3, 12) == ground);
    fixture.rules.profile.model.textured_triangles = false;
    fixture.stage.end_match();
    const Layers again({plate, corner}, {});
    fixture.stand(again);
    fixture.draw();
    OA_CHECK(fixture.at(24 + 13, 2) == ground);
}

/// A plate folded over the line between its first and third corners: those
/// three turn away, and the whole of it does not.
void test_facing() {
    Fixture fixture;
    Plate folded{0, 0, 16, 16, 10, body};
    folded.top_right = {4, 12};
    const Layers layers({folded}, {});
    fixture.stand(layers);
    fixture.draw();
    OA_CHECK(fixture.shows(2, 12, body));
    fixture.rules.profile.model.faced_by_first_corners = true;
    fixture.draw();
    OA_CHECK(fixture.at(2, 12) == ground);
    const Layers flat({{0, 0, 16, 16, 10, body}}, {});
    fixture.stage.end_match();
    fixture.stand(flat);
    fixture.draw();
    OA_CHECK(fixture.shows(2, 12, body));
}

/// Of two faces at one height the later shows, but for an unlit texture a
/// power of two wide where the game's rule is the first's.
void test_ties() {
    std::array<uint8_t, 64> texels{};
    texels.fill(part);
    const scene::FacePicture eight{texels.data(), 8, 8};
    const scene::FacePicture six{texels.data(), 6, 8};
    Fixture fixture;
    Plate over{0, 0, 16, 16, 10, 0};
    for (const bool lit : {false, true})
        for (const scene::FacePicture* picture : {&eight, &six}) {
            over.picture = picture;
            const Layers same({{0, 0, 16, 16, 10, body}, over}, {});
            auto& mesh = fixture.stand(same);
            mesh.lit = lit;
            // A lit plate's row: a face that looks up has its normal down.
            const auto row = static_cast<uint8_t>(
                lit ? oa::present::model_pipeline::shade_row(
                          fixture.rules.profile.model, 0.0F, -1.0F, 0.0F
                      )
                    : 0
            );
            fixture.draw();
            const bool yields = !lit && picture == &eight;
            OA_CHECK(fixture.shows(8, 8, static_cast<uint8_t>((yields ? body : part) + row)));
        }
    fixture.rules.profile.model.unlit_texture_tie = TextureTie::later;
    over.picture = &eight;
    const Layers same({{0, 0, 16, 16, 10, body}, over}, {});
    fixture.stand(same);
    fixture.draw();
    OA_CHECK(fixture.shows(8, 8, part));
}

/// A lit face has one shade row, from its own normal: 3 of ambient light and
/// 20 times the light's height, 0.8, for a plate that looks straight up, less
/// where it leans away from the light.
void test_light() {
    Fixture fixture;
    Plate leaning{24, 0, 40, 16, 0, body};
    leaning.right_height = 16;
    const Layers layers({{0, 0, 16, 16, 10, body}, leaning}, {});
    fixture.stand(layers).lit = true;
    fixture.draw();
    OA_CHECK(fixture.shows(8, 8, body + 3 + 16));
    const auto across = fixture.at(30, 8);
    OA_CHECK(across != colour_of(body + 3 + 16) && across != ground);
    for (int32_t x = 24; x < 40; ++x)
        OA_CHECK(fixture.at(x, 8) == across);
}

/// Every pixel of a dying unit is its one index, in both pictures.
void test_silhouette() {
    std::array<uint8_t, 64> texels{};
    texels.fill(third);
    texels[0] = left_out_texel;
    const scene::FacePicture picture{texels.data(), 8, 8};
    Fixture fixture;
    Plate plate{24, 0, 40, 16, 10, 0};
    plate.picture = &picture;
    const Layers layers({{0, 0, 16, 16, 10, body}, plate}, {{8, 8, 24, 24, 20, part}});
    // The sea covers it, and shows nothing of itself.
    fixture.frame.view.sea_level = 100;
    fixture.stand(layers).silhouette = dying;
    fixture.draw();
    OA_CHECK(fixture.shows(2, 2, dying));
    OA_CHECK(fixture.shows(20, 20, dying));
    OA_CHECK(fixture.shows(34, 8, dying));
    OA_CHECK(fixture.at(24, 0) == ground);
}

/// Water tints what lies up to its level, whole or in part of a face, and a
/// digger's lower part is left out up to the ground.
void test_levels() {
    std::array<uint8_t, 64> texels{};
    texels.fill(third);
    const scene::FacePicture picture{texels.data(), 8, 8};
    Fixture fixture;
    Plate slope{0, 0, 16, 16, 0, body};
    slope.right_height = 16;
    Plate textured{0, 20, 16, 36, 0, 0};
    textured.right_height = 16;
    textured.picture = &picture;
    const std::vector<Plate> kept{slope, textured, {24, 0, 40, 16, 4, part}};
    const Layers layers(kept, {{24, 20, 40, 36, 20, part}});
    fixture.frame.view.sea_level = 8;
    fixture.stand(layers);
    fixture.draw();
    // The slope climbs a height a pixel: heights 0 to 8 are under the sea.
    for (int32_t x = 0; x < 16; ++x) {
        const uint8_t step = x <= 8 ? blue_step : uint8_t{0};
        OA_CHECK(fixture.shows(x, 8, static_cast<uint8_t>(body + step)));
        OA_CHECK(fixture.shows(x, 28, static_cast<uint8_t>(third + step)));
    }
    OA_CHECK(fixture.shows(30, 8, part + blue_step));
    OA_CHECK(fixture.shows(30, 28, part));
    fixture.frame.view.sea_level = 0;
    fixture.stand(layers).digger = true;
    fixture.draw();
    OA_CHECK(fixture.at(0, 8) == ground);
    for (int32_t x = 1; x < 16; ++x) {
        OA_CHECK(fixture.shows(x, 8, body));
        OA_CHECK(fixture.shows(x, 28, third));
    }
    OA_CHECK(fixture.shows(30, 8, part));
}

/// A pack's picture goes under water, below the ground and into a dying
/// unit's one colour as a texture of the game's does: up to the water's level
/// it shows what the game's table gives for the index of its colour.
void test_pack_levels() {
    const PackPicture pack(third);
    Fixture fixture;
    Plate slope{0, 0, 16, 16, 0, 0};
    slope.right_height = 16;
    const Layers layers({pack.over(slope), pack.over({24, 0, 40, 16, 4, 0})}, {});
    fixture.frame.view.sea_level = 8;
    fixture.stand(layers);
    fixture.draw();
    for (int32_t x = 0; x < 16; ++x)
        OA_CHECK(fixture.shows(x, 8, static_cast<uint8_t>(third + (x <= 8 ? blue_step : 0))));
    OA_CHECK(fixture.shows(30, 8, third + blue_step));
    fixture.frame.view.sea_level = 0;
    fixture.stand(layers).digger = true;
    fixture.draw();
    OA_CHECK(fixture.at(0, 8) == ground);
    OA_CHECK(fixture.shows(2, 8, third));
    OA_CHECK(fixture.shows(30, 8, third));
    fixture.stand(layers).silhouette = dying;
    fixture.draw();
    OA_CHECK(fixture.shows(2, 8, dying));
    OA_CHECK(fixture.shows(30, 8, dying));
}

/// The colour a multiplier makes of another, each channel stopped at white.
Colour lit(const Colour& colour, double multiplier) {
    Colour out{};
    for (std::size_t channel = 0; channel < out.size(); ++channel)
        out[channel] =
            static_cast<uint8_t>(std::min(255.0, std::round(colour[channel] * multiplier)));
    return out;
}

/// A pack's bright picture in the light keeps its colour, each channel up to
/// white: on a level face, one that slopes and one laid mirrored, with parts
/// left out, fading, cloaked and under water. A face that looks up is lit by
/// row 19, 19 times 0.06875 of its colour.
void test_pack_light() {
    constexpr double multiplier = 19 * 0.06875;
    constexpr Colour white{255, 251, 255};
    constexpr Colour gold{239, 211, 90};
    const PackPicture bone(white);
    const PackPicture golden(gold);
    PackPicture half(gold);
    half.cut_right_half();
    PackPicture mirrored(gold);
    mirrored.cut_right_half();
    std::ranges::swap(mirrored.corners[0], mirrored.corners[1]);
    std::ranges::swap(mirrored.corners[2], mirrored.corners[3]);
    // A plate whose top edge is cut slantwise is no rectangle on the screen.
    Plate slanted{24, 0, 40, 16, 10, 0};
    slanted.top_right = {40, 4};
    const Layers layers(
        {bone.over({0, 0, 16, 16, 10, 0}),
         golden.over(slanted),
         half.over({0, 24, 16, 40, 10, 0}),
         mirrored.over({24, 24, 40, 40, 10, 0})},
        {}
    );
    Fixture fixture;
    const auto shows = [&](int32_t x, int32_t y, const Colour& expected) {
        const Colour drawn = fixture.at(x, y);
        const bool same = near(drawn, expected);
        if (!same)
            std::fprintf(
                stderr,
                "pixel %d, %d: %d %d %d expected, drawn %d %d %d\n",
                x,
                y,
                expected[0],
                expected[1],
                expected[2],
                drawn[0],
                drawn[1],
                drawn[2]
            );
        return same;
    };
    // Every plate's own colour as `look` leaves it, and the ground through
    // the parts left out.
    const auto all_show = [&](const auto& look) {
        OA_CHECK(shows(8, 8, look(lit(white, multiplier))));
        OA_CHECK(shows(30, 10, look(lit(gold, multiplier))));
        OA_CHECK(shows(4, 32, look(lit(gold, multiplier))));
        OA_CHECK(fixture.at(12, 32) == ground);
        OA_CHECK(shows(36, 32, look(lit(gold, multiplier))));
        OA_CHECK(fixture.at(28, 32) == ground);
    };
    const auto as_lit = [](const Colour& colour) { return colour; };
    const auto half_through = [](const Colour& colour) { return mixed(colour, ground, 16); };
    fixture.stand(layers).lit = true;
    fixture.draw();
    all_show(as_lit);
    auto* mesh = &fixture.stand(layers);
    mesh->lit = true;
    mesh->translucent = true;
    fixture.draw();
    all_show(half_through);

    // As a game that keeps one picture of a model draws it: solid, cloaked,
    // and under water with no table of the game's for it, where the lit
    // colour is halved and its blue raised.
    const std::array<uint8_t, 1> kept{};
    const auto stand_whole = [&]() -> scene::MeshDraw& {
        auto& whole = fixture.stand(layers);
        whole.layered = false;
        whole.lit = true;
        whole.own = true;
        whole.image.indices = kept.data();
        whole.image.depth = kept.data();
        return whole;
    };
    fixture.stage.end_match();
    stand_whole();
    fixture.draw();
    all_show(as_lit);
    stand_whole().translucent = true;
    fixture.draw();
    all_show(half_through);
    // Anti-aliasing changes neither the strength nor the place: a pixel
    // inside each side of the level plate, and one outside it.
    for (const uint32_t factor : {2U, 4U}) {
        stand_whole();
        fixture.draw_sampled(factor);
        all_show(as_lit);
        stand_whole().translucent = true;
        fixture.draw_sampled(factor);
        all_show(half_through);
        for (const int32_t across : {1, 14})
            for (const int32_t down : {1, 14})
                OA_CHECK(shows(across, down, half_through(lit(white, multiplier))));
        for (const auto& [across, down] :
             {std::array{-2, 8}, std::array{17, 8}, std::array{8, -2}, std::array{8, 17}})
            OA_CHECK(shows(across, down, ground));
    }
    fixture.frame.view.sea_level = 60;
    stand_whole();
    fixture.draw();
    constexpr int blue_lift = 0x32;
    const auto under_water = [](const Colour& colour) {
        return Colour{
            static_cast<uint8_t>(colour[0] / 2),
            static_cast<uint8_t>(colour[1] / 2),
            static_cast<uint8_t>(colour[2] / 2 + blue_lift)
        };
    };
    // SDL's software renderer lays the raised blue of a level rectangle over
    // it by alpha, so only the plate that is none tells.
    OA_CHECK(shows(30, 10, under_water(lit(gold, multiplier))));
}

/// Draws a pack's model on the card, in a game whose own renderer samples a
/// pixel at its corner, and compares every pixel with the software raster's.
///
/// @param fixture the canvas, whose rules sample at the corner
/// @param layers the model
/// @param width how far right of the model's position to compare
/// @param height how far below it
/// @return how many pixels the software raster covers
int compare_with_software(Fixture& fixture, const Layers& layers, int32_t width, int32_t height) {
    fixture.stand(layers);
    std::vector<uint8_t> shown(static_cast<std::size_t>(width * height), clear_index);
    std::vector<uint8_t> depth(shown.size());
    oa::present::model_pipeline::MeshLook look;
    look.policy = &fixture.rules.profile.model;
    oa::present::model_pipeline::draw_mesh(
        {shown.data(), depth.data(), width, height},
        layers.model,
        fixture.frame.mesh_pieces,
        {},
        look,
        [](void*, const scene::FixedPoint& point) {
            return oa::present::drawing::DepthVertex{
                point.x / fixed_one, (-point.z - point.y / 2) / fixed_one, point.y / fixed_one
            };
        },
        nullptr
    );
    // As the game asks of a renderer that would keep whole pixels alone.
    auto read = fixture.inputs(fixture.frame, fixture.rules.profile);
    read.sprites.view.keeps_fractions = true;
    fixture.SceneCard::draw(read, ground);
    int covered = 0;
    for (int32_t y = 0; y < height; ++y)
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t index = shown[static_cast<std::size_t>(y * width + x)];
            if (index == clear_index) {
                OA_CHECK(fixture.at(x, y) == ground);
                continue;
            }
            ++covered;
            OA_CHECK(fixture.shows(x, y, index));
        }
    return covered;
}

/// In a game whose own renderer samples a pixel at its corner, a pack's face
/// shows at every pixel the texel the software raster shows there: a level
/// plate, one cut slantwise, one of three corners, each turned another way on
/// a picture whose texels all differ.
void test_pack_texels() {
    constexpr int32_t edge = 12;
    constexpr uint8_t first_index = 64;
    std::array<uint8_t, edge * edge> indices{};
    std::array<uint8_t, edge * edge * 4> texels{};
    for (std::size_t at = 0; at < indices.size(); ++at) {
        indices[at] = static_cast<uint8_t>(first_index + at);
        const Colour colour = colour_of(indices[at]);
        std::copy(colour.begin(), colour.end(), texels.begin() + at * 4);
        texels[at * 4 + 3] = 255;
    }
    const scene::ColourPicture picture{"pack", texels.data(), edge, edge};
    const scene::FacePicture indexed{indices.data(), edge, edge};
    const auto share = [](int32_t percent) { return fixed_one / 100 * percent; };
    const std::array<scene::PicturePoint, 4> whole{
        {{0, 0}, {fixed_one, 0}, {fixed_one, fixed_one}, {0, fixed_one}}
    };
    const std::array<scene::PicturePoint, 4> turned{
        {{share(93), share(8)},
         {share(88), share(97)},
         {share(4), share(81)},
         {share(17), share(3)}}
    };
    Plate level{0, 0, 19, 17, 10, 0};
    level.corners = whole;
    Plate slanted{22, 0, 45, 21, 10, 0};
    slanted.top_right = {47, 6};
    slanted.corners = turned;
    Plate corner{50, 0, 81, 27, 10, 0};
    corner.top_right = {77, 3};
    corner.triangle = true;
    corner.corners = std::span(turned).first(3);
    for (Plate* plate : {&level, &slanted, &corner})
        plate->colours = &picture;
    Layers layers({level, slanted, corner}, {});
    for (auto& face : layers.faces[0])
        face.indexed = &indexed;

    Fixture fixture;
    fixture.rules.profile.model.sampled_at_corner = true;
    const int covered = compare_with_software(fixture, layers, 88, 32);
    // The level plate alone covers 19 by 17 pixels.
    OA_CHECK(covered > 19 * 17 * 2);
}

/// Where a model's faces pass through one another, every pixel shows the face
/// the software raster shows there, and none the ground between two of them:
/// two faces with slantwise edges, three, one that shows at a pixel alone, and
/// one whose picture leaves out texels, of a pack's model and of a game's own.
void test_overlaps() {
    const std::array<uint8_t, 3> colours{body, part, third};
    std::array<std::array<uint8_t, 64>, 3> indices{};
    std::array<scene::FacePicture, 3> indexed{};
    for (std::size_t at = 0; at < colours.size(); ++at) {
        indices[at].fill(colours[at]);
        indexed[at] = {indices[at].data(), 8, 8};
    }
    const PackPicture first(colours[0]);
    const PackPicture second(colours[1]);
    const PackPicture last(colours[2]);
    // Edges that cross whole pixels at some of their rows alone. Even
    // heights place every corner on a whole pixel, and none is 0, the height
    // an empty plane holds, which such a face yields to.
    Plate rising{2, 24, 26, 30, 2, 0, 22};
    rising.top_right = {18, 0};
    Plate falling{0, 21, 30, 27, 22, 0, 2};
    falling.top_right = {27, 3};
    Plate level{4, 31, 29, 33, 12, 0};
    level.top_right = {13, 4};
    Fixture fixture;
    fixture.rules.profile.model.sampled_at_corner = true;
    const auto matches = [&](const std::vector<Plate>& plates) {
        Layers layers(plates, {});
        for (std::size_t at = 0; at < plates.size(); ++at)
            layers.faces[0][at].indexed = &indexed[at];
        return compare_with_software(fixture, layers, 40, 40);
    };
    OA_CHECK(matches({first.over(rising), second.over(falling)}) > 400);
    OA_CHECK(matches({first.over(falling), second.over(rising)}) > 400);
    OA_CHECK(matches({first.over(rising), second.over(level), last.over(falling)}) > 400);
    OA_CHECK(matches({first.over(falling), second.over(rising), last.over(level)}) > 400);
    // A corner that rises through a plate by a fifth of a pixel's area shows
    // the one pixel it holds.
    Plate corner = second.over({10, 10, 15, 12, 12, 0, 2});
    corner.triangle = true;
    corner.corners = corner.corners.first(3);
    OA_CHECK(matches({first.over({4, 4, 24, 24, 10, 0}), corner}) == 20 * 20);

    // So do the faces of a game's own models, stretched over their pictures.
    // A game that draws them rounds each step down and the raster here rounds
    // it toward zero, so no step of these is both below 0 and inexact.
    Plate steep{2, 32, 27, 36, 2, 0, 22};
    steep.top_right = {18, 0};
    const Plate shallow{0, 4, 30, 33, 10, 0, 14};
    Plate between{4, 28, 29, 35, 6, 0, 18};
    between.top_right = {18, 0};
    const auto stretched_match = [&](std::vector<Plate> plates) {
        for (std::size_t at = 0; at < plates.size(); ++at)
            plates[at].picture = &indexed[at];
        return compare_with_software(fixture, Layers(plates, {}), 40, 40);
    };
    OA_CHECK(stretched_match({steep, shallow}) > 400);
    OA_CHECK(stretched_match({shallow, steep}) > 400);
    OA_CHECK(stretched_match({steep, between, shallow}) > 400);
    OA_CHECK(stretched_match({shallow, steep, between}) > 400);

    // Where the nearer one's picture leaves out a texel, the one under it
    // shows: the right half of a pack's, and every other column of a game's.
    PackPicture halved(part);
    halved.cut_right_half();
    std::array<uint8_t, 64> half = indices[1];
    std::array<uint8_t, 64> columns = indices[1];
    for (std::size_t at = 0; at < half.size(); ++at) {
        if (at % 8 >= 4)
            half[at] = left_out_texel;
        if (at % 2 != 0)
            columns[at] = left_out_texel;
    }
    const scene::FacePicture half_indexed{half.data(), 8, 8};
    const scene::FacePicture striped{columns.data(), 8, 8};
    for (const bool nearer_first : {false, true}) {
        const Plate under = first.over({2, 2, 30, 30, 10, 0});
        // Lower over the greater part, so that it is drawn first, and of a
        // width no pixel of which lies on a texel's edge.
        const Plate over = halved.over({3, 4, 26, 32, 2, 0, 14});
        Layers layers(nearer_first ? std::vector{over, under} : std::vector{under, over}, {});
        layers.faces[0][nearer_first ? 1 : 0].indexed = &indexed[0];
        layers.faces[0][nearer_first ? 0 : 1].indexed = &half_indexed;
        OA_CHECK(compare_with_software(fixture, layers, 40, 40) > 400);

        Plate far{0, 0, 16, 16, 10, 0};
        far.picture = &indexed[0];
        Plate high{0, 0, 16, 16, 4, 0, 14};
        high.picture = &striped;
        const Layers striped_over(
            nearer_first ? std::vector{high, far} : std::vector{far, high}, {}
        );
        fixture.stand(striped_over);
        auto read = fixture.inputs(fixture.frame, fixture.rules.profile);
        read.sprites.view.keeps_fractions = true;
        fixture.SceneCard::draw(read, ground);
        // It is higher from the eleventh column on, or the twelfth. Two
        // pixels to a texel, of which the second lies inside it.
        for (int32_t y = 0; y < 16; ++y)
            for (int32_t x = 0; x < 16; ++x)
                if (x < 10)
                    OA_CHECK(fixture.shows(x, y, body));
                else if (x > 12 && x % 2 != 0)
                    OA_CHECK(fixture.shows(x, y, x / 2 % 2 == 0 ? part : body));
                else
                    OA_CHECK(fixture.at(x, y) != ground);
    }
}

/// With anti-aliasing no face is drawn as rows. A plate that a corner rises
/// through by less than a quarter of a pixel, which only the rows would show,
/// is then drawn from its own four corners, as where the corner lies clear of
/// it.
void test_overlaps_smoothed() {
    std::array<std::array<uint8_t, 64>, 2> indices{};
    std::array<scene::FacePicture, 2> pictures{};
    for (std::size_t at = 0; at < pictures.size(); ++at) {
        indices[at].fill(at == 0 ? body : part);
        pictures[at] = {indices[at].data(), 8, 8};
    }
    Fixture fixture;
    fixture.rules.profile.model.sampled_at_corner = true;
    for (const int32_t aside : {24, 0}) {
        Plate plate{4, 4, 24, 24, 10, 0};
        plate.picture = &pictures[0];
        Plate corner{10 + aside, 10, 15 + aside, 12, 12, 0, 2};
        corner.triangle = true;
        corner.picture = &pictures[1];
        const Layers layers({plate, corner}, {});
        fixture.stand(layers);
        fixture.draw_sampled(2);
        OA_CHECK(near(fixture.at(6, 6), colour_of(body)));
        OA_CHECK(near(fixture.at(20, 20), colour_of(body)));
        OA_CHECK(fixture.sampled_vertices == 4 + 3);
    }
}

/// A stone or ice cover replaces every face's own look.
void test_cover() {
    std::array<uint8_t, 64> texels{};
    texels.fill(third);
    const scene::FacePicture stone{texels.data(), 8, 8};
    Fixture fixture;
    const Layers layers({{0, 0, 16, 16, 10, body}}, {{20, 0, 36, 16, 10, part}});
    fixture.stand(layers).cover = &stone;
    fixture.draw();
    OA_CHECK(fixture.shows(8, 8, third));
    OA_CHECK(fixture.shows(28, 8, third));
    // On a pack's face the cover is stretched over the plate, wherever the
    // face lies on its own picture.
    for (std::size_t at = 0; at < texels.size(); ++at)
        texels[at] = static_cast<uint8_t>(64 + at);
    const scene::FacePicture grain{texels.data(), 8, 8};
    const PackPicture pack(body);
    const std::array<scene::PicturePoint, 4> middle{
        {{fixed_one / 2, fixed_one / 2},
         {fixed_one / 2, fixed_one / 2},
         {fixed_one / 2, fixed_one / 2},
         {fixed_one / 2, fixed_one / 2}}
    };
    Plate small = pack.over({0, 0, 16, 16, 10, 0});
    small.corners = middle;
    const Layers replaced({small}, {});
    fixture.stand(replaced).cover = &grain;
    fixture.draw();
    OA_CHECK(fixture.shows(2, 2, texels[1 * 8 + 1]));
    OA_CHECK(fixture.shows(12, 6, texels[3 * 8 + 6]));
}

/// A shadow with a draw of its own falls where that draw stands in the list,
/// once, whichever shadows the player chose, and fades in by the game's steps.
void test_shadow() {
    std::array<uint8_t, 8> row{};
    row.fill(1);
    std::vector<uint8_t> rows;
    oa::present::drawing::RleEncoder encoder{};
    for (int line = 0; line < 8; ++line) {
        std::array<uint8_t, 64> encoded{};
        const int32_t size =
            oa::present::drawing::encode_rle_row(encoder, encoded.data(), row.data(), 8, 0);
        rows.push_back(static_cast<uint8_t>(size));
        rows.push_back(static_cast<uint8_t>(size >> 8));
        rows.insert(rows.end(), encoded.begin(), encoded.begin() + size);
    }
    Fixture fixture;
    const Layers layers({{0, 0, 4, 4, 0, body}}, {});
    for (const bool chosen : {false, true})
        for (const std::optional<uint8_t> opacity :
             {std::optional<uint8_t>{}, std::optional<uint8_t>{63}}) {
            fixture.new_unit_shadows = chosen;
            auto& mesh = fixture.stand(layers);
            mesh.shadow.shape = scene::ShadowShape::leaning;
            mesh.shadow.picture = {rows, 8, 8, 0, 0};
            mesh.shadow.opacity = opacity;
            mesh.shadow.placed = true;
            fixture.frame.draws.insert(
                fixture.frame.draws.begin(), {scene::DrawKind::model_shadow, 0}
            );
            fixture.draw();
            // Colour 0 of the palette, 16 of 32 parts of it or 7.
            const Colour shaded = mixed(colour_of(0), ground, opacity ? 7 : 16);
            const int32_t left = oa::present::scene::shadow_offset_x;
            OA_CHECK(near(fixture.at(left + 1, 6), shaded));
            OA_CHECK(near(fixture.at(left + 7, 0), shaded));
            OA_CHECK(fixture.at(left + 8, 0) == ground);
            OA_CHECK(fixture.shows(2, 2, body));
        }
    // Without its own draw the model casts it.
    fixture.new_unit_shadows = false;
    auto& mesh = fixture.stand(layers);
    mesh.shadow.shape = scene::ShadowShape::leaning;
    mesh.shadow.picture = {rows, 8, 8, 0, 0};
    fixture.draw();
    OA_CHECK(near(
        fixture.at(oa::present::scene::shadow_offset_x + 1, 6), mixed(colour_of(0), ground, 16)
    ));
}

} // namespace

int main() {
    test_depth();
    test_fading();
    test_fading_smoothed();
    test_holes();
    test_textures();
    test_facing();
    test_ties();
    test_light();
    test_silhouette();
    test_levels();
    test_pack_levels();
    test_pack_light();
    test_pack_texels();
    test_overlaps();
    test_overlaps_smoothed();
    test_cover();
    test_shadow();
    return oa::test::check_exit_status();
}
