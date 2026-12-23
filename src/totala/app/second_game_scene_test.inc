// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live scene over the rules a second game's profile brings: colours by the
// kind of picture and the set a draw names, pictures of 16-bit colours, ground
// that darkens out of sight, lines, rings and bolts with a place in the world, and models whose
// textures leave holes, are covered by one picture or shown as one index.

/// The rules of a game that is not Total Annihilation.
struct SecondGame {
    std::array<oa::PaletteBytes, 2> palettes{};
    std::array<uint8_t, 32 * OA_PALETTE_COLORS> shades{};
    oa::present::GameRenderProfile profile{};

    /// Paints an index of one of its sets.
    void paint(std::size_t set, uint8_t index, std::array<uint8_t, 3> colour) {
        std::ranges::copy(colour, palettes[set].begin() + index * oa::palette_entry_bytes);
    }

    SecondGame() {
        for (std::size_t at = 0; at < shades.size(); ++at)
            shades[at] = static_cast<uint8_t>(at % OA_PALETTE_COLORS);
        profile.context = this;
        profile.colours = [](void* context, oa::present::PictureUse use, uint8_t set) {
            auto& game = *static_cast<SecondGame*>(context);
            oa::present::ColourTables tables{};
            if (use != oa::present::PictureUse::terrain)
                tables.palette = game.palettes[set % 2];
            tables.shade = game.shades;
            return tables;
        };
    }
};

/// Looks straight down a painted map, a pixel to a map pixel.
void look_down(Fixture& fixture) {
    fixture.inputs.clip_projection = {1, 0, 0, 0, 0, -0.5F, 1, 0, 0, -0.001F, 0, 0.5F};
    fixture.inputs.clip_width = fixture.inputs.clip_height = tile_edge;
}

/// A line lies between its ends' places a pixel wide, in its own colour. One
/// with no place, or over ground never seen, is left out.
void placed_lines() {
    Fixture fixture;
    look_down(fixture);
    constexpr int32_t fixed = 65536;
    oa::present::scene::LineDraw line{};
    line.color = {255, 51, 0};
    fixture.draws.lines.push_back(line);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.line_count == 0);
    OA_CHECK(fixture.scene.vertices.size() == fixture.scene.terrain_vertex_count);
    line.world = {{{4 * fixed, 2 * fixed, 9 * fixed}, {20 * fixed, 2 * fixed, 9 * fixed}}};
    fixture.draws.lines.push_back(line);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.line_count == 1);
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices.size() == first + 6);
    float left = 100, right = 0, top = 100, bottom = 0;
    for (std::size_t at = first; at < fixture.scene.vertices.size(); ++at) {
        const auto& vertex = fixture.scene.vertices[at];
        OA_CHECK(vertex.red == 1 && std::abs(vertex.green - 0.2F) < tolerance && vertex.blue == 0);
        const float row = vertex.z - vertex.height * 0.5F;
        left = std::min(left, vertex.x);
        right = std::max(right, vertex.x);
        top = std::min(top, row);
        bottom = std::max(bottom, row);
    }
    OA_CHECK(std::abs(left - 3.5F) < tolerance && std::abs(right - 20.5F) < tolerance);
    OA_CHECK(std::abs(top - 7.5F) < tolerance && std::abs(bottom - 8.5F) < tolerance);
    fixture.mapped[0] = 0;
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.line_count == 0);
}

/// Each pair of a ring's points is a line between their places, and each step
/// of a bolt is five: the inner colour, then the two others to either side.
void placed_paths() {
    Fixture fixture;
    look_down(fixture);
    constexpr int32_t fixed = 65536;
    constexpr oa::present::scene::Rgb red{255, 0, 0}, green{0, 255, 0}, blue{0, 0, 255};
    auto& draws = fixture.draws;
    const auto point = [&](int32_t x, int32_t z) {
        // Their places in the frame are from another view, further left.
        draws.path_points.push_back({{x - 3, z - 1}, {x * fixed, 2 * fixed, z * fixed}});
    };
    point(4, 9);
    point(20, 9);
    point(20, 9);
    point(20, 21);
    draws.rings.push_back({0, 4, red, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.line_count == 2);
    // The span of the lines of one colour across the map, and down the view.
    const auto span = [&](const oa::present::scene::Rgb& color) {
        std::array<float, 4> box{100, 0, 100, 0};
        for (std::size_t at = fixture.scene.terrain_vertex_count;
             at < fixture.scene.vertices.size();
             ++at) {
            const auto& vertex = fixture.scene.vertices[at];
            if (vertex.red != color[0] / 255.0F || vertex.green != color[1] / 255.0F ||
                vertex.blue != color[2] / 255.0F)
                continue;
            const float row = vertex.z - vertex.height * 0.5F;
            box = {
                std::min(box[0], vertex.x),
                std::max(box[1], vertex.x),
                std::min(box[2], row),
                std::max(box[3], row)
            };
        }
        return box;
    };
    const auto spans = [&](const oa::present::scene::Rgb& color, std::array<float, 4> expected) {
        const auto box = span(color);
        for (std::size_t side = 0; side < box.size(); ++side)
            OA_CHECK(std::abs(box[side] - expected[side]) < tolerance);
    };
    spans(red, {3.5F, 20.5F, 7.5F, 20.5F});

    draws.rings.clear();
    draws.path_points.clear();
    point(4, 9);
    point(20, 9);
    draws.bolts.push_back({0, 2, red, green, blue, true});
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.line_count == 5);
    spans(red, {3.5F, 20.5F, 7.5F, 8.5F});
    spans(green, {3.5F, 20.5F, 6.5F, 9.5F});
    spans(blue, {3.5F, 20.5F, 5.5F, 10.5F});
}

/// A picture of 16-bit colours stands where its place is, in those colours, and
/// a texel of 0 leaves a hole. A draw's own strength is lowered to
/// the game's steps.
void packed_pictures() {
    Fixture fixture;
    SecondGame game;
    fixture.inputs.profile = &game.profile;
    fixture.inputs.blend_steps = 32;
    constexpr int32_t fixed = 65536;
    constexpr std::array<uint16_t, 4> texels{0xfc00, 0, 0x801f, 0x83e0};
    const oa::present::scene::PackedPicture picture{
        texels.data(), 2, 2, 1, 1, false, oa::present::scene::PackedFormat::argb1555
    };
    oa::present::scene::SpriteDraw sprite{};
    sprite.packed = &picture;
    sprite.key = 77;
    sprite.place = {12, 12};
    sprite.world_position = oa::present::scene::FixedPoint{12 * fixed, 0, 12 * fixed};
    sprite.opacity = 130;
    fixture.draws.sprites.push_back(sprite);
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 1);
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices.size() == first + 6);
    if (fixture.scene.vertices.size() < first + 6)
        return;
    // 130 of 256 is sixteen whole steps of 32.
    OA_CHECK(std::abs(fixture.scene.vertices[first].opacity - 0.5F) < tolerance);
    float u = 1, v = 1;
    for (std::size_t at = first; at < first + 6; ++at) {
        u = std::min(u, fixture.scene.vertices[at].u);
        v = std::min(v, fixture.scene.vertices[at].v);
    }
    const auto texel = [&](uint32_t x, uint32_t y) {
        const auto column = static_cast<uint32_t>(std::lround(u * fixture.scene.texture_width)) + x;
        const auto row = static_cast<uint32_t>(std::lround(v * fixture.scene.texture_height)) + y;
        const auto at = (std::size_t{row} * fixture.scene.texture_width + column) * 4;
        return std::array<uint8_t, 4>{
            fixture.scene.texture_rgba[at],
            fixture.scene.texture_rgba[at + 1],
            fixture.scene.texture_rgba[at + 2],
            fixture.scene.texture_rgba[at + 3]
        };
    };
    OA_CHECK((texel(0, 0) == std::array<uint8_t, 4>{255, 0, 0, 255}));
    OA_CHECK(texel(1, 0)[3] == 0);
    OA_CHECK((texel(0, 1) == std::array<uint8_t, 4>{0, 0, 255, 255}));
    OA_CHECK((texel(1, 1) == std::array<uint8_t, 4>{0, 255, 0, 255}));
}

/// One picture drawn from two of a game's sets shows each one's colours.
void colours_by_set() {
    Fixture fixture;
    SecondGame game;
    constexpr uint8_t index = 6;
    game.paint(0, index, {200, 10, 20});
    game.paint(1, index, {20, 10, 200});
    fixture.inputs.profile = &game.profile;
    constexpr int32_t fixed = 65536;
    oa::formats::gaf::RenderedFrame frame{};
    frame.width = frame.height = 2;
    frame.pixels.assign(4, index);
    frame.coverage.assign(4, 1);
    for (const uint8_t set : {uint8_t{0}, uint8_t{1}}) {
        oa::present::scene::SpriteDraw sprite{};
        sprite.frame = &frame;
        sprite.key = 5;
        sprite.colour_set = set;
        sprite.use = oa::present::PictureUse::unit;
        sprite.place = {8 + 8 * set, 12};
        sprite.world_position =
            oa::present::scene::FixedPoint{(8 + 8 * set) * fixed, 0, 12 * fixed};
        fixture.draws.sprites.push_back(sprite);
    }
    OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
    OA_CHECK(fixture.scene.sprite_count == 2);
    const auto first = fixture.scene.terrain_vertex_count;
    OA_CHECK(fixture.scene.vertices.size() == first + 12);
    if (fixture.scene.vertices.size() < first + 12)
        return;
    std::array<std::array<uint8_t, 4>, 2> shown{};
    for (std::size_t at = 0; at < 2; ++at)
        shown[fixture.scene.vertices[first + at * 6].x > 12 ? 1 : 0] =
            triangle_color(fixture.scene, first + at * 6);
    OA_CHECK((shown[0] == std::array<uint8_t, 4>{200, 10, 20, 255}));
    OA_CHECK((shown[1] == std::array<uint8_t, 4>{20, 10, 200, 255}));
}

/// Ground out of sight keeps its colour and darkens by the game's own share, or
/// turns to the grey table where the game's fog greys it.
void darkened_fog() {
    Fixture fixture;
    std::fill_n(fixture.palette.begin() + 3 * oa::palette_entry_bytes, 3, 70);
    fixture.set_gray_table();
    fixture.coverage[0] = 0;
    const auto unseen = [&] {
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        const auto& vertex = fixture.scene.vertices.front();
        return std::array{vertex.terrain_known, vertex.terrain_grey};
    };
    const auto greyed = unseen();
    OA_CHECK(greyed[1] == 1);
    fixture.inputs.fog.explored = oa::present::ExploredLook::darkened;
    for (const uint8_t darkness : {uint8_t{0x80}, uint8_t{0x40}}) {
        fixture.inputs.fog.darkness = darkness;
        const auto darkened = unseen();
        OA_CHECK(std::abs(darkened[0] - (1 - darkness / 256.0F)) < tolerance);
        OA_CHECK(darkened[1] == 0);
    }
    fixture.coverage[0] = 1;
    OA_CHECK(unseen()[0] == 1);
}

/// A layered model of three-cornered faces: its texture shows, less the index
/// its game's textures leave out and the one that leaves a hole; one picture
/// covers it all, its coloured face too; a silhouette is one index; and a face
/// of the hole's colour draws nothing.
void layered_models() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    Fixture fixture;
    SecondGame game;
    constexpr uint8_t clear = 1, hole = 9, body = 5, stone = 7, dying = 200;
    game.paint(0, body, {10, 200, 10});
    game.paint(0, stone, {120, 120, 120});
    game.paint(0, dying, {250, 250, 0});
    fixture.inputs.profile = &game.profile;
    auto& policy = fixture.inputs.policy;
    policy.texture_key = clear;
    policy.image_key = hole;
    policy.textured_triangles = true;
    constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {{0, 0, 0}, {8 * fixed, 0, 0}, {0, 8 * fixed, 0}};
    source->objects[0].primitives.resize(3);
    for (auto& face : source->objects[0].primitives)
        face.vertex_indices = {0, 1, 2};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    std::array<uint8_t, 4> texels{body, clear, hole, body};
    oa::Sprite texture{};
    texture.data = texels.data();
    texture.width = texture.height = 2;
    texture.encoding = OA_SPRITE_RAW;
    drawing::PreparedModel prepared{};
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(3);
    for (uint32_t face = 0; face < 3; ++face)
        prepared.objects[0].primitives[face].source_index = face;
    prepared.objects[0].primitives[0].frame = &texture;
    for (const auto& [face, colour] : {std::pair{1, stone}, {2, hole}}) {
        prepared.objects[0].primitives[face].flags = drawing::primitive_colored;
        prepared.objects[0].primitives[face].color = colour;
    }
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {8 * fixed, 0, 8 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;

    using Colour = std::array<uint8_t, 4>;
    // The colours of a texture's four texels under a face's first triangle.
    const auto texture_of = [&](std::size_t first) {
        float u = 1, v = 1;
        for (std::size_t at = first; at < first + 3; ++at) {
            u = std::min(u, fixture.scene.vertices[at].u);
            v = std::min(v, fixture.scene.vertices[at].v);
        }
        const auto column = static_cast<std::size_t>(u * fixture.scene.texture_width);
        const auto row = static_cast<std::size_t>(v * fixture.scene.texture_height);
        std::array<Colour, 4> shown{};
        for (std::size_t at = 0; at < shown.size(); ++at)
            std::copy_n(
                fixture.scene.texture_rgba.begin() +
                    static_cast<std::ptrdiff_t>(
                        ((row + at / 2) * fixture.scene.texture_width + column + at % 2) * 4
                    ),
                4,
                shown[at].begin()
            );
        return shown;
    };
    const auto built = [&](const oa::present::scene::FacePicture* cover,
                           std::optional<uint8_t> silhouette) {
        live::BoundTestInputs bound(fixture.inputs);
        auto& mesh = fixture.draws.meshes[0];
        mesh.layered = true;
        mesh.cover = cover;
        mesh.silhouette = silhouette;
        OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
        return fixture.scene.vertices.size() - fixture.scene.terrain_vertex_count;
    };
    const auto alpha = [](const std::array<Colour, 4>& shown) {
        return std::array{shown[0][3], shown[1][3], shown[2][3], shown[3][3]};
    };
    const std::array<uint8_t, 4> holes{255, 0, 0, 255};

    // The hole's face goes; the textured triangle and the coloured one stay.
    OA_CHECK(built(nullptr, {}) == 6);
    const auto first = fixture.scene.terrain_vertex_count;
    auto shown = texture_of(first);
    OA_CHECK(alpha(shown) == holes);
    OA_CHECK((shown[0] == Colour{10, 200, 10, 255}));
    OA_CHECK((triangle_color(fixture.scene, first + 3) == Colour{120, 120, 120, 255}));

    const std::array<uint8_t, 4> slab{stone, stone, clear, stone};
    const oa::present::scene::FacePicture cover{slab.data(), 2, 2};
    OA_CHECK(built(&cover, {}) == 9);
    for (std::size_t face = 0; face < 3; ++face) {
        shown = texture_of(fixture.scene.terrain_vertex_count + face * 3);
        OA_CHECK((alpha(shown) == std::array<uint8_t, 4>{255, 255, 0, 255}));
        OA_CHECK((shown[0] == Colour{120, 120, 120, 255}));
    }

    OA_CHECK(built(nullptr, dying) == 6);
    shown = texture_of(fixture.scene.terrain_vertex_count);
    OA_CHECK(alpha(shown) == holes);
    OA_CHECK((shown[0] == Colour{250, 250, 0, 255}));
    OA_CHECK(
        (triangle_color(fixture.scene, fixture.scene.terrain_vertex_count + 3) ==
         Colour{250, 250, 0, 255})
    );

    // A game whose textures show four corners alone draws the coloured face only.
    policy.textured_triangles = false;
    OA_CHECK(built(nullptr, {}) == 3);
}

void second_game_scene_tests() {
    placed_lines();
    placed_paths();
    packed_pictures();
    colours_by_set();
    darkened_fog();
    layered_models();
}
