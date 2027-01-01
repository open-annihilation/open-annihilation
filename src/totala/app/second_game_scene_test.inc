// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live scene over the rules a second game's profile brings: colours by the
// kind of picture and the set a draw names, pictures of 16-bit colours, ground
// that darkens out of sight, scenery that turns to the camera, lines, rings and
// bolts with a place in the world, and models whose textures leave holes, are
// covered by one picture or shown as one index.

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

    // A glow over it keeps the texture's holes, over the pieces that glow alone,
    // and covers one face behind another once: first they keep their depth.
    constexpr uint8_t ember = 60;
    game.paint(1, ember, {255, 120, 0});
    oa::formats::gaf::RenderedFrame pattern{};
    pattern.width = 64;
    pattern.height = 32;
    pattern.transparency_index = hole;
    pattern.pixels.assign(std::size_t{64} * 32, ember);
    for (const bool body_shows : {true, false}) {
        live::BoundTestInputs bound(fixture.inputs);
        auto& mesh = fixture.draws.meshes[0];
        mesh.layered = true;
        mesh.glow = oa::present::scene::MeshGlow{&pattern, {12, 12}, 1, 200};
        auto& flags = fixture.draws.mesh_pieces[0].flags;
        flags |= oa::present::scene::piece_glows;
        if (!body_shows)
            flags &= static_cast<uint8_t>(~oa::present::scene::piece_visible);
        OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
        const auto& vertices = fixture.scene.vertices;
        const auto glow = fixture.scene.terrain_vertex_count + (body_shows ? 6 : 0);
        OA_CHECK(vertices.size() == glow + 12);
        if (vertices.size() != glow + 12)
            continue;
        for (const std::size_t pass : {std::size_t{0}, std::size_t{6}}) {
            const auto& masked = vertices[glow + pass];
            shown = texture_of(glow + pass);
            OA_CHECK(alpha(shown) == holes);
            OA_CHECK((shown[0] == Colour{255, 255, 255, 255}));
            OA_CHECK(masked.red == 1 && masked.green == 120 / 255.0F && masked.blue == 0);
            OA_CHECK((triangle_color(fixture.scene, glow + pass + 3) == Colour{255, 120, 0, 255}));
            for (std::size_t at = glow + pass; at < glow + pass + 6; ++at)
                OA_CHECK(
                    pass == 0 ? vertices[at].opacity > 0 && vertices[at].opacity < 1.0F / 510
                              : vertices[at].opacity > 0.7F && vertices[at].opacity < 0.9F
                );
        }
    }

    // A game whose textures show four corners alone draws the coloured face only.
    policy.textured_triangles = false;
    OA_CHECK(built(nullptr, {}) == 3);
}

namespace {

/// A map of 256 pixels a side with one picture of scenery on it, 16 across and
/// 24 down, whose place is at its middle.
struct SceneryStage {
    static constexpr uint32_t cells = 16;
    static constexpr float side = cells * cell_edge;
    static constexpr int32_t width = 16, height = 24, half = height / 2;
    static constexpr int32_t fixed = 65536;

    Fixture fixture;
    std::vector<uint16_t> seen = std::vector<uint16_t>(cells * cells / 4, 1);
    std::vector<uint16_t> known = std::vector<uint16_t>(cells * cells / 4, viewer_bit);
    oa::formats::gaf::RenderedFrame picture{};
    oa::app::renderer_live_camera::Matrix camera{};

    /// @param ground gives the height at a corner of the map's height cells
    template <typename Ground>
    explicit SceneryStage(const Ground& ground) {
        auto& map = fixture.map;
        map.attribute_width = map.attribute_height = cells;
        map.tile_width = map.tile_height = cells / 2;
        map.tile_indices.assign(std::size_t{cells} * cells / 4, 0);
        map.attributes.resize(std::size_t{cells} * cells);
        for (uint32_t row = 0; row < cells; ++row)
            for (uint32_t column = 0; column < cells; ++column)
                map.attributes[row * cells + column].height =
                    static_cast<uint8_t>(ground(static_cast<int>(column), static_cast<int>(row)));
        auto& inputs = fixture.inputs;
        inputs.sight.coverage = seen;
        inputs.sight.player_bits = known;
        inputs.sight.width = inputs.sight.height = cells / 2;
        inputs.right = inputs.bottom = cells * cell_edge;
        picture.width = width;
        picture.height = height;
        picture.origin_x = width / 2;
        picture.origin_y = half;
        picture.pixels.assign(std::size_t{width} * height, ground_index);
        picture.coverage.assign(picture.pixels.size(), 1);
    }

    /// What a picture of scenery is drawn as.
    enum class As : uint8_t {
        standing,   ///< it faces the camera
        lying,      ///< it is painted on the ground, and turns with it
        shadow,     ///< it lies on the ground as the shadow of one that faces the camera
        map_feature ///< it faces the camera, and is a feature of Total Annihilation's
    };

    /// Draws the picture with its place at a point of the map.
    /// @return the first of its vertices
    std::size_t draw(float yaw, float pitch, std::array<int32_t, 3> place, As as = As::standing) {
        namespace camera_of = oa::app::renderer_live_camera;
        OA_CHECK(camera_of::projection({yaw, pitch, true}, {}, camera));
        fixture.inputs.view_direction = {camera[8], camera[9], camera[10]};
        oa::present::scene::SpriteDraw sprite{};
        sprite.frame = &picture;
        sprite.key = 9;
        sprite.place = {place[0], place[2] - place[1] / 2};
        sprite.world_position =
            oa::present::scene::FixedPoint{place[0] * fixed, place[1] * fixed, place[2] * fixed};
        sprite.grounded = as != As::lying;
        sprite.terrain_decal = as == As::lying || as == As::shadow;
        sprite.on_map = as == As::map_feature;
        fixture.draws.sprites = {sprite};
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.sprite_count == 1);
        return fixture.scene.terrain_vertex_count;
    }

    /// Finds this picture by its size in the atlas, independently of
    /// the triangle coordinates used to read it.
    [[nodiscard]] std::optional<live::AtlasRect> material() const {
        const auto& scene = fixture.scene;
        for (const auto* list : {&scene.materials, &scene.frame.materials})
            for (const auto& [key, rect] : *list)
                if (rect.width == width && rect.height == height)
                    return rect;
        return scene.passes.effect_materials.at(0);
    }

    /// Where a point of the map shows.
    [[nodiscard]] std::array<float, 2> shown(float x, float up, float z) const {
        return {
            camera[0] * x + camera[1] * up + camera[2] * z + camera[3],
            camera[4] * x + camera[5] * up + camera[6] * z + camera[7]
        };
    }

    /// How many pixels down a step of one map pixel towards the camera shows.
    [[nodiscard]] float down_a_step() const {
        const auto& toward = fixture.inputs.view_direction;
        const float reach = std::hypot(toward[0], toward[2]);
        return shown(toward[0] / reach, 0, toward[2] / reach)[1] - shown(0, 0, 0)[1];
    }

    /// The box a picture's triangles show in, from where a point of the map
    /// shows: left, right, top and bottom.
    [[nodiscard]] std::array<float, 4> box(std::size_t first, std::array<float, 3> about) const {
        const auto place = shown(about[0], about[1], about[2]);
        std::array<float, 4> found{1000, -1000, 1000, -1000};
        each_point(first, [&](float x, float up, float z) {
            const auto at = shown(x, up, z);
            found = {
                std::min(found[0], at[0] - place[0]),
                std::max(found[1], at[0] - place[0]),
                std::min(found[2], at[1] - place[1]),
                std::max(found[3], at[1] - place[1])
            };
        });
        return found;
    }

    /// The share of the picture that shows, whatever lies in front of it.
    [[nodiscard]] float share(std::size_t first) const {
        const auto& vertices = fixture.scene.vertices;
        float area = 0;
        for (std::size_t at = first; at + 2 < vertices.size(); at += 3) {
            std::array<std::array<float, 2>, 3> corner{};
            for (std::size_t index = 0; index < corner.size(); ++index) {
                const auto& vertex = vertices[at + index];
                corner[index] = shown(vertex.x, vertex.height, vertex.z);
            }
            area += std::abs(
                        (corner[1][0] - corner[0][0]) * (corner[2][1] - corner[0][1]) -
                        (corner[2][0] - corner[0][0]) * (corner[1][1] - corner[0][1])
                    ) /
                    2;
        }
        return area / (width * height);
    }

    /// Calls a function for points all over the picture's triangles.
    template <typename Visit>
    void each_point(std::size_t first, const Visit& visit) const {
        constexpr int steps = 8;
        const auto& vertices = fixture.scene.vertices;
        for (std::size_t at = first; at + 2 < vertices.size(); at += 3)
            for (int one = 0; one <= steps; ++one)
                for (int two = 0; one + two <= steps; ++two) {
                    const float u = static_cast<float>(one) / steps;
                    const float v = static_cast<float>(two) / steps;
                    const auto mix = [&](float a, float b, float c) {
                        return a * (1 - u - v) + b * u + c * v;
                    };
                    const auto &a = vertices[at], &b = vertices[at + 1], &c = vertices[at + 2];
                    visit(
                        mix(a.x, b.x, c.x), mix(a.height, b.height, c.height), mix(a.z, b.z, c.z)
                    );
                }
    }
};

} // namespace

/// Scenery is whole however the camera is turned and tilted, on level ground
/// and on slopes: all of its picture shows, in its own size, its foot where the
/// ground at its foot shows, and none of it is under the ground.
void scenery_stands_whole(SceneryStage::As as) {
    constexpr float level = 0.01F;
    for (const auto& [east, south] : {std::pair{0, 0}, {3, 0}, {-3, 0}, {0, 3}, {0, -3}, {2, -2}}) {
        const int across = east, down = south;
        const auto ground = [&](int column, int row) {
            return 100 + across * (column - 8) + down * (row - 8);
        };
        SceneryStage stage(ground);
        // As low as the camera goes. Where the ground rises towards a camera that
        // low, the picture's foot reaches further than this map's ground does.
        const float lowest = across == 0 && down == 0 ? -53.0F : -44.0F;
        for (int yaw = -180; yaw < 180; yaw += 30)
            for (const float pitch : {lowest, -38.0F, -20.0F, 0.0F, 17.0F, 21.0F}) {
                const auto first = stage.draw(static_cast<float>(yaw), pitch, {128, 100, 128}, as);
                OA_CHECK(std::abs(stage.share(first) - 1) < level);
                bool above_ground = true;
                stage.each_point(first, [&](float x, float up, float z) {
                    const float under =
                        100 + across * (x - 128) / cell_edge + down * (z - 128) / cell_edge;
                    above_ground = above_ground && up > under - level;
                });
                OA_CHECK(above_ground);
                const auto box = stage.box(first, {128, 100, 128});
                constexpr float half_across = SceneryStage::width / 2;
                // The shadow touches the centre of the last row, on the slope.
                const auto& view = stage.fixture.inputs.view_direction;
                const float reach = SceneryStage::half / std::hypot(view[0], view[2]);
                const float dx = view[0] * reach, dz = view[2] * reach;
                const float rise = (across * dx + down * dz) / cell_edge;
                const float foot = stage.shown(dx, rise, dz)[1] - stage.shown(0, 0, 0)[1];
                OA_CHECK(
                    std::abs(box[0] + half_across) < level &&
                    std::abs(box[1] - half_across) < level &&
                    std::abs(box[2] - (foot - SceneryStage::height)) < level &&
                    std::abs(box[3] - foot) < level
                );
            }
    }
}

/// Nothing of the scenery shows below an edge of the map, from whichever side
/// the camera looks, and what is above the edge stays.
void scenery_ends_with_the_map() {
    constexpr float level = 0.01F;
    constexpr float side = SceneryStage::side;
    SceneryStage stage([](int, int) { return 0; });
    for (const auto& [x, z] :
         {std::pair{128, 250}, {128, 6}, {250, 128}, {6, 128}, {250, 250}, {6, 6}})
        for (int yaw = -180; yaw < 180; yaw += 30)
            for (const float pitch : {-53.0F, -38.0F, 0.0F, 17.0F, 21.0F}) {
                const auto first = stage.draw(static_cast<float>(yaw), pitch, {x, 0, z});
                const auto& toward = stage.fixture.inputs.view_direction;
                bool over_ground = true;
                stage.each_point(first, [&](float px, float up, float pz) {
                    // The place on the map's floor the point shows over.
                    const float back = up / toward[1];
                    const float on_x = px - toward[0] * back;
                    const float on_z = pz - toward[2] * back;
                    constexpr float facing = 0.001F;
                    over_ground = over_ground && (toward[2] < facing || on_z < side + level) &&
                                  (toward[2] > -facing || on_z > -level) &&
                                  (toward[0] < facing || on_x < side + level) &&
                                  (toward[0] > -facing || on_x > -level);
                });
                OA_CHECK(over_ground);
                OA_CHECK(stage.share(first) >= 0.5F - level || (x != 128 && z != 128));
            }
    // Six of the twelve rows below its place are on the map.
    OA_CHECK(std::abs(stage.share(stage.draw(0, 0, {128, 0, 250})) - 0.75F) < level);
    OA_CHECK(std::abs(stage.share(stage.draw(0, 0, {128, 0, 128})) - 1) < level);
    // A ledge along the edge hides the rows its height covers.
    SceneryStage ledge([](int, int row) { return row >= 15 ? 8 : 0; });
    OA_CHECK(std::abs(ledge.share(ledge.draw(0, 0, {128, 8, 254})) - 14.0F / 24) < level);
}

/// Where the fog's last row ends before the map does, the ground beyond is
/// black, and the scenery ends with what is seen of the ground. High ground is
/// painted further up, so that it ends further down the map.
void scenery_ends_with_the_seen_ground() {
    constexpr float level = 0.01F;
    constexpr int32_t rows = 6;
    constexpr float painted_end = rows * 32;
    for (const int height : {0, 40}) {
        SceneryStage stage([&](int, int) { return height; });
        stage.fixture.inputs.sight.mapping = true;
        stage.fixture.inputs.sight.height = rows;
        const float end = painted_end + static_cast<float>(height) / 2;
        const auto place = static_cast<int32_t>(end) - 6;
        // Six of the twelve rows below its place are on that ground.
        OA_CHECK(std::abs(stage.share(stage.draw(0, 0, {128, height, place})) - 0.75F) < level);
        for (int yaw = -60; yaw <= 60; yaw += 30)
            for (const float pitch : {-53.0F, -38.0F, 0.0F, 17.0F, 21.0F}) {
                const auto first = stage.draw(static_cast<float>(yaw), pitch, {128, height, place});
                const auto& toward = stage.fixture.inputs.view_direction;
                bool over_ground = true;
                stage.each_point(first, [&](float, float up, float z) {
                    const float back = (up - static_cast<float>(height)) / toward[1];
                    over_ground = over_ground && z - toward[2] * back < end + level;
                });
                OA_CHECK(over_ground);
            }
    }
    // High ground above the first painted row is not drawn either.
    SceneryStage stage([](int, int) { return 40; });
    stage.fixture.inputs.sight.mapping = true;
    OA_CHECK(std::abs(stage.share(stage.draw(-180, 0, {128, 40, 26})) - 0.75F) < level);
}

/// What lies on the ground, such as a shadow, ends with the ground drawn too.
void lying_scenery_ends_with_the_seen_ground() {
    constexpr float level = 0.01F;
    constexpr int32_t rows = 6;
    for (const int height : {0, 40}) {
        SceneryStage stage([&](int, int) { return height; });
        stage.fixture.inputs.sight.mapping = true;
        stage.fixture.inputs.sight.height = rows;
        const int32_t end = rows * 32 + height / 2;
        const auto reach = [&](int32_t z) {
            std::array<float, 2> rows_drawn{1000, -1000};
            const auto first = stage.draw(30, -30, {128, height, z}, SceneryStage::As::lying);
            stage.each_point(first, [&](float, float, float at) {
                rows_drawn = {std::min(rows_drawn[0], at), std::max(rows_drawn[1], at)};
            });
            return rows_drawn;
        };
        const auto southern = reach(end - 6);
        OA_CHECK(std::abs(southern[0] - static_cast<float>(end - 18)) < level);
        OA_CHECK(std::abs(southern[1] - static_cast<float>(end)) < level);
        const auto northern = reach(height / 2 + 6);
        OA_CHECK(std::abs(northern[0] - static_cast<float>(height) / 2) < level);
        OA_CHECK(std::abs(northern[1] - static_cast<float>(height / 2 + 18)) < level);
    }
}

/// What stands is as near as an upright thing at its place, so that its crown
/// hides what is behind it and shows no part of that before itself.
void scenery_is_upright() {
    constexpr float level = 0.01F;
    SceneryStage stage([](int, int) { return 100; });
    for (int yaw = -180; yaw < 180; yaw += 45)
        for (const float pitch : {-53.0F, -30.0F, 0.0F}) {
            const auto first = stage.draw(static_cast<float>(yaw), pitch, {128, 100, 128});
            const auto& toward = stage.fixture.inputs.view_direction;
            const float reach = std::hypot(toward[0], toward[2]);
            float highest = 0;
            float nearer = 1000;
            stage.each_point(first, [&](float x, float up, float z) {
                if (up - 100 <= highest)
                    return;
                highest = up - 100;
                nearer = ((x - 128) * toward[0] + (z - 128) * toward[2]) / reach;
            });
            // The top of its crown is right above its place.
            OA_CHECK(std::abs(nearer) < level);
            const float step = stage.shown(0, 0, 0)[1] - stage.shown(0, 1, 0)[1];
            const float top = SceneryStage::height - SceneryStage::half * stage.down_a_step();
            OA_CHECK(std::abs(highest * step - top) < level);
        }
}

/// Place the anchor at the centre pixel of a battle view.
constexpr std::array<std::array<int, 2>, 3> scenery_views{{{640, 480}, {1920, 1080}, {2560, 1080}}};

void centre_scenery(SceneryStage& stage, std::array<int, 2> view, float zoom) {
    for (int i = 0; i < 8; ++i)
        stage.camera[i] *= zoom;
    const auto anchor = stage.shown(128, 0, 128);
    stage.camera[3] += view[0] / 2 + 0.5F - anchor[0];
    stage.camera[7] += view[1] / 2 + 0.5F - anchor[1];
}

/// Reads the foremost texel at a screen point from the submitted triangles.
std::array<uint8_t, 4> scenery_pixel(const SceneryStage& stage, float x, float y) {
    const auto& scene = stage.fixture.scene;
    std::array<uint8_t, 4> result{};
    float nearest = -std::numeric_limits<float>::infinity();
    for (std::size_t first = scene.terrain_vertex_count; first + 2 < scene.vertices.size();
         first += 3) {
        std::array<std::array<float, 3>, 3> triangle{};
        const auto& view = stage.fixture.inputs.view_direction;
        for (std::size_t i = 0; i < triangle.size(); ++i) {
            const auto& v = scene.vertices[first + i];
            const auto at = stage.shown(v.x, v.height, v.z);
            triangle[i] = {at[0], at[1], view[0] * v.x + view[1] * v.height + view[2] * v.z};
        }
        std::array<float, 3> weights{};
        float depth{};
        if (!oa::app::renderer_live_camera::triangle_hit(triangle, x, y, weights, depth) ||
            depth < nearest)
            continue;
        float u = 0, v = 0;
        for (std::size_t i = 0; i < weights.size(); ++i) {
            u += weights[i] * scene.vertices[first + i].u;
            v += weights[i] * scene.vertices[first + i].v;
        }
        const auto column = static_cast<std::size_t>(u * scene.texture_width);
        const auto row = static_cast<std::size_t>(v * scene.texture_height);
        const auto offset = (row * scene.texture_width + column) * 4;
        if (offset + 3 < scene.texture_rgba.size() && scene.texture_rgba[offset + 3]) {
            std::copy_n(scene.texture_rgba.data() + offset, 4, result.begin());
            nearest = depth;
        }
    }
    return result;
}

/// A tower's front wall is nearer than a tree on the same row. Where
/// the straight battle draws the crown last, it still covers that wall
/// on the first tilt in either direction and on the way back.
void crown_over_tower() {
    SceneryStage stage([](int, int) { return 0; });
    auto& fixture = stage.fixture;
    SecondGame game;
    game.profile.models_open_behind = true;
    game.paint(0, alternate_index, alternate_color);
    game.paint(0, ground_index, ground_color);
    fixture.inputs.profile = &game.profile;
    stage.draw(0, 0, {128, 0, 128});
    SingleWall tower(fixture, alternate_index);
    constexpr int32_t fixed = SceneryStage::fixed;
    tower.unit.position = {120 * fixed, 0, 128 * fixed};
    live::BoundTestInputs bound(fixture.inputs);
    auto& mesh = fixture.draws.meshes[0];
    mesh.layered = mesh.structure = true;
    std::array<oa::present::scene::FixedPoint, 3> wall{
        {{0, 0, -4 * fixed}, {32 * fixed, 0, -4 * fixed}, {0, 32 * fixed, -4 * fixed}}
    };
    fixture.draws.mesh_pieces[0].points = wall;
    using Kind = oa::present::scene::DrawKind;
    fixture.draws.draws = {{Kind::model, 0}, {Kind::sprite, 0}};
    for (const auto view : scenery_views) {
        for (const float pitch : {0.0F, -1.0F, 0.0F, 1.0F, 0.0F}) {
            OA_CHECK(oa::app::renderer_live_camera::projection({0, pitch, true}, {}, stage.camera));
            bound.get().view_direction = {stage.camera[8], stage.camera[9], stage.camera[10]};
            fixture.inputs.view_direction = bound.get().view_direction;
            OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
            centre_scenery(stage, view, 1);
            const auto anchor = stage.shown(128, 0, 128);
            const auto in_front = scenery_pixel(stage, anchor[0] - 2, anchor[1] - 4);
            OA_CHECK(std::ranges::equal(std::span(in_front).first(3), ground_color));
            std::ranges::reverse(fixture.draws.draws);
            OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
            const auto behind = scenery_pixel(stage, anchor[0] - 2, anchor[1] - 4);
            OA_CHECK(std::ranges::equal(std::span(behind).first(3), alternate_color));
            std::ranges::reverse(fixture.draws.draws);
        }
    }

    // Half a turn later, the building on the next row is behind the
    // tree. Two dark points project towards us past the tree's row.
    // Both points lie inside solid ink, away from its transparent edge.
    mesh.position.z = 132 * fixed;
    std::ranges::reverse(fixture.draws.draws);
    game.paint(0, alternate_index, {0, 0, 0});
    for (const auto view : scenery_views) {
        OA_CHECK(oa::app::renderer_live_camera::projection({180, 0, true}, {}, stage.camera));
        bound.get().view_direction = {stage.camera[8], stage.camera[9], stage.camera[10]};
        fixture.inputs.view_direction = bound.get().view_direction;
        centre_scenery(stage, view, 1);
        const auto anchor = stage.shown(128, 0, 128);
        for (const int offset : {-3, 3}) {
            const int x = 8 + offset;
            wall = {
                {{(x - 2) * fixed, 12 * fixed, 8 * fixed},
                 {(x + 2) * fixed, 12 * fixed, 8 * fixed},
                 {x * fixed, 24 * fixed, 8 * fixed}}
            };
            OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
            const auto leaf = scenery_pixel(stage, anchor[0] - offset, anchor[1] - 4);
            OA_CHECK(std::ranges::equal(std::span(leaf).first(3), ground_color));
        }
    }
}

/// A transparent last row over grass must stay clear, even when a pixel
/// centre lands on its lower edge and the next atlas row holds dark ink.
void clear_row_over_grass() {
    SceneryStage stage([](int, int) { return 0; });
    std::fill_n(stage.picture.coverage.end() - SceneryStage::width, SceneryStage::width, 0);
    auto& scene = stage.fixture.scene;
    stage.draw(0, 0, {128, 0, 128});
    const auto rect = stage.material();
    OA_CHECK(rect && rect->y + rect->height < scene.texture_height);
    if (!rect || rect->y + rect->height >= scene.texture_height)
        return;
    for (unsigned x = 0; x < rect->width; ++x) {
        const auto offset = ((rect->y + rect->height) * scene.texture_width + rect->x + x) * 4;
        std::fill_n(scene.texture_rgba.data() + offset, 3, 0);
        scene.texture_rgba[offset + 3] = 255;
    }
    const auto camera = stage.camera;
    for (const auto view : scenery_views)
        for (const float zoom : {0.5F, 0.75F, 1.0F}) {
            stage.camera = camera;
            centre_scenery(stage, view, zoom);
            const auto anchor = stage.shown(128, 0, 128);
            for (int x = 0; x < SceneryStage::width * zoom; ++x) {
                const float column = anchor[0] - SceneryStage::width * zoom / 2 + x;
                OA_CHECK(scenery_pixel(stage, column, anchor[1] + 12 * zoom)[3] == 0);
                OA_CHECK(scenery_pixel(stage, column, anchor[1] + 12 * zoom - 2)[3] == 255);
            }
        }
}

/// No corner of what stands, or of its shadow, shows from past the edge of its
/// picture, by however little: the card refuses a frame that reaches out of
/// the atlas.
void scenery_keeps_to_its_picture() {
    SceneryStage stage([](int, int) { return 100; });
    // The part of the atlas a picture is taken from: left, right, top and bottom.
    const auto part = [&](std::size_t first) {
        std::array<float, 4> found{1, 0, 1, 0};
        const auto& vertices = stage.fixture.scene.vertices;
        for (std::size_t at = first; at < vertices.size(); ++at)
            found = {
                std::min(found[0], vertices[at].u),
                std::max(found[1], vertices[at].u),
                std::min(found[2], vertices[at].v),
                std::max(found[3], vertices[at].v)
            };
        return found;
    };
    const std::array<int32_t, 3> place{128, 100, 128};
    const auto& scene = stage.fixture.scene;
    bool kept = true;
    bool aligned = true;
    for (int yaw = -180; yaw < 180; yaw += 15)
        for (int pitch = -50; pitch <= 20; pitch += 5) {
            for (const auto as : {SceneryStage::As::standing, SceneryStage::As::shadow}) {
                const auto first =
                    stage.draw(static_cast<float>(yaw), static_cast<float>(pitch), place, as);
                const auto rect = stage.material();
                OA_CHECK(rect.has_value());
                if (!rect)
                    return;
                const auto taken = part(first);
                const float left = float(rect->x) / scene.texture_width;
                const float right = float(rect->x + rect->width) / scene.texture_width;
                const float top = float(rect->y) / scene.texture_height;
                const float bottom = float(rect->y + rect->height) / scene.texture_height;
                // The same column of both pictures shows at the same screen x.
                const float middle = stage.shown(128, 100, 128)[0];
                const auto& vertices = stage.fixture.scene.vertices;
                for (std::size_t at = first; at < vertices.size(); ++at) {
                    const auto& v = vertices[at];
                    const float x = stage.shown(v.x, v.height, v.z)[0] - middle;
                    const float column = (v.u - left) / (right - left);
                    constexpr float level = 0.01F;
                    const float offset = (column - 0.5F) * SceneryStage::width;
                    aligned = aligned && std::abs(x - offset) < level;
                }
                kept = kept && taken[0] >= left && taken[1] < right && taken[2] >= top &&
                       taken[3] < bottom;
            }
        }
    OA_CHECK(kept);
    OA_CHECK(aligned);
}

/// The shadow of what faces the camera lies on the ground, turned as the
/// picture is, and reaches from the picture's own foot.
void shadows_stay_with_their_scenery() {
    constexpr float level = 0.1F;
    const auto downhill = [](int, int row) { return 100 - 3 * (row - 8); };
    SceneryStage slope(downhill);
    const auto bottom = slope.box(slope.draw(0, -38, {128, 100, 128}), {128, 100, 128});
    slope.picture.origin_y = -12;
    const auto start =
        slope.box(slope.draw(0, -38, {128, 100, 128}, SceneryStage::As::shadow), {128, 100, 128});
    OA_CHECK(std::abs(bottom[3] - start[2]) < level);

    // A window at the anchor leaves the solid foot against the same shadow.
    SceneryStage window(downhill);
    auto& picture = window.picture;
    picture.coverage[picture.origin_y * picture.width + picture.origin_x] = 0;
    const auto window_body = window.box(window.draw(0, -38, {128, 100, 128}), {128, 100, 128});
    OA_CHECK(std::abs(window_body[3] - start[2]) < level);

    SceneryStage stage([](int, int) { return 100; });
    for (int yaw = -180; yaw < 180; yaw += 45)
        for (const float pitch : {-53.0F, -30.0F, 0.0F, 17.0F}) {
            const auto turned = static_cast<float>(yaw);
            const auto body =
                stage.box(stage.draw(turned, pitch, {128, 100, 128}), {128, 100, 128});
            const auto first = stage.draw(turned, pitch, {128, 100, 128}, SceneryStage::As::shadow);
            const auto shadow = stage.box(first, {128, 100, 128});
            OA_CHECK(
                std::abs(shadow[0] - body[0]) < level && std::abs(shadow[1] - body[1]) < level
            );
            OA_CHECK(std::abs(shadow[3] - body[3]) < level);
            const float rows = SceneryStage::height * stage.down_a_step();
            OA_CHECK(std::abs(shadow[3] - shadow[2] - rows) < level);
            bool lies = true;
            stage.each_point(first, [&](float, float up, float) {
                lies = lies && std::abs(up - 100) < level;
            });
            OA_CHECK(lies);
        }
}

/// A picture that ends above its place, or well below it, has its foot on the
/// ground there, and the layers of one piece stay together.
void scenery_meets_the_ground_at_its_foot() {
    constexpr float level = 0.01F;
    SceneryStage stage([](int, int) { return 0; });
    // Only the upper eighteen rows have pixels: six of them below the place.
    std::fill(stage.picture.coverage.begin() + 18 * 16, stage.picture.coverage.end(), uint8_t{0});
    for (const float pitch : {-53.0F, -30.0F, 0.0F, 17.0F}) {
        const auto box = stage.box(stage.draw(45, pitch, {128, 0, 128}), {128, 0, 128});
        // The empty rows go with the picture.
        OA_CHECK(std::abs(box[2] - (6 * stage.down_a_step() - 18)) < level);
    }
    // A second layer that ends higher moves as the first does.
    auto higher = stage.picture;
    std::fill(higher.coverage.begin() + 10 * 16, higher.coverage.end(), uint8_t{0});
    const auto alone = stage.draw(45, -53, {128, 0, 128});
    const auto one = stage.box(alone, {128, 0, 128});
    auto layer = stage.fixture.draws.sprites.front();
    layer.frame = &higher;
    layer.key = 10;
    stage.fixture.draws.sprites = {layer, stage.fixture.draws.sprites.front()};
    OA_CHECK(live::build(stage.fixture.inputs, stage.fixture.scene, stage.fixture.error));
    const auto both = stage.box(stage.fixture.scene.terrain_vertex_count, {128, 0, 128});
    OA_CHECK(std::abs(one[2] - both[2]) < level && std::abs(one[3] - both[3]) < level);
}

/// Nothing shows before ground that is black from above, half a cell past the
/// known ground, whatever the turn and tilt, and what shows before known ground
/// shows, wherever its place is.
void scenery_takes_the_fog_of_its_ground() {
    using As = SceneryStage::As;
    constexpr std::size_t across = SceneryStage::cells / 2;
    constexpr float level = 0.01F;
    constexpr float black_from = 144;
    // Where a point shows on the level ground.
    const auto over = [](const SceneryStage& stage, const oa::app::renderer_live_gpu::Vertex& at) {
        const auto& toward = stage.fixture.inputs.view_direction;
        const float back = at.height / toward[1];
        return std::array{at.x - toward[0] * back, at.z - toward[2] * back};
    };
    for (const auto as : {As::standing, As::map_feature})
        for (int yaw = -180; yaw < 180; yaw += 45)
            for (const float pitch : {-44.0F, 0.0F, 17.0F}) {
                SceneryStage stage([](int, int) { return 0; });
                stage.fixture.inputs.sight.mapping = true;
                // All from the fifth column of the fog on is unknown.
                for (std::size_t cell = 4; cell < stage.known.size(); cell += across)
                    std::fill_n(
                        stage.known.begin() + static_cast<std::ptrdiff_t>(cell), 4, uint16_t{0}
                    );
                const auto& vertices = stage.fixture.scene.vertices;
                // Where the known ground fades, and beside what is black.
                for (const int32_t x : {132, 140}) {
                    const auto first = stage.draw(static_cast<float>(yaw), pitch, {x, 0, 128}, as);
                    float brightest_unknown = 0, brightest_known = 0;
                    for (std::size_t at = first; at < vertices.size(); ++at) {
                        const float shown = as == As::map_feature ? vertices[at].terrain_known
                                                                  : vertices[at].brightness;
                        auto& most = over(stage, vertices[at])[0] > black_from + level
                                         ? brightest_unknown
                                         : brightest_known;
                        most = std::max(most, shown);
                    }
                    OA_CHECK(brightest_unknown == 0);
                    OA_CHECK(brightest_known > 0);
                }
            }
}

/// The turned view shows the inside of a wall seen from behind for a building
/// of a game that gave its buildings no walls to the north, and for no other
/// game, and for nothing that moves.
void open_buildings_have_backs() {
    Fixture fixture;
    SecondGame game;
    fixture.inputs.profile = &game.profile;
    SingleWall model(fixture, alternate_index);
    const auto corners = [&](bool open, bool structure, float side) {
        game.profile.models_open_behind = open;
        fixture.inputs.view_direction = {0, 0.5F, side};
        live::BoundTestInputs bound(fixture.inputs);
        fixture.draws.meshes[0].structure = structure;
        OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
        return fixture.scene.vertices.size() - fixture.scene.terrain_vertex_count;
    };
    // The side its one wall faces, and the other.
    const float front = corners(false, true, 1) > 0 ? 1.0F : -1.0F;
    OA_CHECK(corners(false, true, front) == 3);
    OA_CHECK(corners(false, true, -front) == 0);
    OA_CHECK(corners(true, true, -front) == 3);
    OA_CHECK(corners(true, false, -front) == 0);
}

/// A building can stand on known ground while its entrance reaches into
/// black fog. Only the part over ground that is black from above disappears.
void building_at_the_edge_of_sight() {
    SceneryStage stage([](int, int) { return 0; });
    auto& fixture = stage.fixture;
    SecondGame game;
    game.profile.models_open_behind = true;
    game.paint(0, alternate_index, alternate_color);
    const auto setup = [&](Fixture& scene) {
        scene.inputs.profile = &game.profile;
        scene.inputs.fog.explored = oa::present::ExploredLook::darkened;
        scene.inputs.sight.mapping = true;
        scene.inputs.view_direction = {0, 1, 1};
    };
    setup(fixture);
    SingleWall model(fixture, alternate_index);
    constexpr int32_t fixed = SceneryStage::fixed;
    model.unit.position = {112 * fixed, 0, 112 * fixed};
    // The ground from the fifth column on is unknown, and black from the
    // middle of that. One corner of the wall reaches past it.
    constexpr std::size_t across = SceneryStage::cells / 2;
    live::BoundTestInputs bound(fixture.inputs);
    fixture.draws.meshes[0].structure = true;
    auto& piece = fixture.draws.mesh_pieces[0];
    std::vector<oa::present::scene::FixedPoint> points(piece.points.begin(), piece.points.end());
    points[1].x = 33 * fixed;
    piece.points = points;
    for (std::size_t cell = 4; cell < stage.known.size(); cell += across)
        std::fill_n(stage.known.begin() + static_cast<std::ptrdiff_t>(cell), 4, uint16_t{0});
    OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
    const auto wall = std::span(fixture.scene.vertices).subspan(fixture.scene.terrain_vertex_count);
    OA_CHECK(wall.size() > 3);
    float nearest = 0;
    for (const auto& vertex : wall) {
        OA_CHECK(vertex.x >= 144 ? vertex.brightness == 0 : vertex.brightness > 0);
        nearest = std::max(nearest, vertex.x);
    }
    OA_CHECK(nearest >= 144 && nearest <= 145);

    // Both ends are visible. The two middle columns are unexplored even
    // where no corner lands in them. Sample the interiors as the card does.
    for (std::size_t cell = 6; cell < stage.known.size(); cell += across)
        std::fill_n(stage.known.begin() + static_cast<std::ptrdiff_t>(cell), 2, viewer_bit);
    points[1].x = 96 * fixed;
    points[2].y = 16 * fixed;
    OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
    const auto wide = std::span(fixture.scene.vertices).subspan(fixture.scene.terrain_vertex_count);
    bool left = false, right = false;
    float leak = 0;
    for (std::size_t i = 0; i + 2 < wide.size(); i += 3) {
        const auto &a = wide[i], &b = wide[i + 1], &c = wide[i + 2];
        constexpr int steps = 12;
        for (int u = 1; u < steps; ++u)
            for (int v = 1; u + v < steps; ++v) {
                const int w = steps - u - v;
                const float x = (a.x * u + b.x * v + c.x * w) / steps;
                const float light =
                    (a.brightness * u + b.brightness * v + c.brightness * w) / steps;
                if (x < 144)
                    left = left || light > 0;
                else if (x >= 176)
                    right = right || light > 0;
                else
                    leak = std::max(leak, light);
            }
    }
    OA_CHECK(left && right);
    OA_CHECK(leak == 0);

    // The wall's ends stand high, but through the middle we look down
    // into the unexplored row, and the wall fades as the ground it hides
    // there does. The same ray keeps x and z - height.
    points[1].x = 64 * fixed;
    SceneryStage dip([](int column, int) { return column >= 8 && column <= 10 ? 0 : 16; });
    auto& valley = dip.fixture;
    setup(valley);
    SingleWall raised(valley, alternate_index);
    raised.unit.position = {112 * fixed, 16 * fixed, 112 * fixed};
    live::BoundTestInputs over_dip(valley.inputs);
    valley.draws.meshes[0].structure = true;
    valley.draws.mesh_pieces[0].points = points;
    dip.known[2 * (SceneryStage::cells / 2) + 4] = 0;
    OA_CHECK(live::build(over_dip.get(), valley.scene, valley.error));

    const auto vertices = std::span(valley.scene.vertices);
    const auto terrain = vertices.first(valley.scene.terrain_vertex_count);
    const auto face = vertices.subspan(terrain.size());
    const auto light_at = [](auto layer, float x, float row) {
        float front = -std::numeric_limits<float>::infinity();
        float light = 0;
        for (std::size_t i = 0; i + 2 < layer.size(); i += 3) {
            std::array<std::array<float, 3>, 3> triangle{};
            for (std::size_t k = 0; k < triangle.size(); ++k) {
                const auto& v = layer[i + k];
                triangle[k] = {v.x, v.z - v.height, v.z + v.height};
            }
            std::array<float, 3> weights{};
            float depth{};
            if (!oa::app::renderer_live_camera::triangle_hit(triangle, x, row, weights, depth) ||
                depth < front)
                continue;
            float brightness = 0;
            for (std::size_t k = 0; k < weights.size(); ++k)
                brightness += weights[k] * layer[i + k].brightness;
            light = depth > front ? brightness : std::max(light, brightness);
            front = depth;
        }
        return std::pair{front, light};
    };
    const auto [depth, ground] = light_at(terrain, 136, 92);
    constexpr float near = 0.03F;
    OA_CHECK(std::abs(depth - 92) < tolerance && ground > 0 && ground < 0.7F);
    OA_CHECK(std::abs(light_at(face, 136, 92).second - ground) < near);
    OA_CHECK(light_at(face, 120, 92).second > ground + near);
    OA_CHECK(light_at(face, 164, 94).second > ground + near);
}

/// A model painted to be seen from the south faces the camera at every turn,
/// as scenery does, in the light it has from the south, and the shadow its game
/// drew for it turns with it.
void painted_models_face_the_camera() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace camera_of = oa::app::renderer_live_camera;
    constexpr int32_t fixed = SceneryStage::fixed;
    constexpr float level = 0.05F;
    SceneryStage stage([](int, int) { return 0; });
    auto& fixture = stage.fixture;
    // Each row of its shade shows a grey of its own.
    SecondGame game;
    constexpr uint8_t first_grey = 100;
    for (std::size_t row = 0; row < game.shades.size() / OA_PALETTE_COLORS; ++row) {
        const auto grey = static_cast<uint8_t>(first_grey + row);
        game.shades[row * OA_PALETTE_COLORS + alternate_index] = grey;
        game.paint(0, grey, {grey, grey, grey});
    }
    fixture.inputs.profile = &game.profile;
    fixture.inputs.policy.light = {0.3F, 0.8F, 0.5F};
    fixture.inputs.policy.light_scale = 30;
    // An upright plate with a front to either side, 16 wide and 24 high.
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    source->objects[0].vertices = {
        {-8 * fixed, 0, 0},
        {8 * fixed, 0, 0},
        {8 * fixed, 24 * fixed, 0},
        {-8 * fixed, 24 * fixed, 0}
    };
    auto& corners = source->objects[0].vertices;
    corners.insert(corners.end(), {corners[3], corners[2], corners[1], corners[0]});
    source->objects[0].primitives.resize(2);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    source->objects[0].primitives[1].vertex_indices = {4, 5, 6, 7};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel plate{};
    plate.objects.resize(1);
    plate.objects[0].primitives.resize(2);
    for (uint32_t face = 0; face < 2; ++face) {
        plate.objects[0].primitives[face].source_index = face;
        plate.objects[0].primitives[face].flags = drawing::primitive_colored;
        plate.objects[0].primitives[face].color = alternate_index;
    }
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {128 * fixed, 0, 128 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &plate;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    fixture.draws.shadow_level = drawing::shadow_full_level;
    // A shadow of 8 by 4, each row one run of 8 pixels.
    static constexpr std::array<uint8_t, 16> rows{
        2, 0, 30, 1, 2, 0, 30, 1, 2, 0, 30, 1, 2, 0, 30, 1
    };
    const auto box = [&](float yaw, float pitch, bool shadow) {
        OA_CHECK(camera_of::projection({yaw, pitch, true}, {}, stage.camera));
        fixture.inputs.view_direction = {stage.camera[8], stage.camera[9], stage.camera[10]};
        live::BoundTestInputs bound(fixture.inputs);
        auto& mesh = fixture.draws.meshes[0];
        auto painted = *mesh.model;
        painted.painted = true;
        mesh.model = &painted;
        mesh.layered = mesh.lit = true;
        mesh.shadow = {};
        for (auto& piece : fixture.draws.mesh_pieces)
            piece.flags |= oa::present::scene::piece_lit;
        if (shadow) {
            mesh.shadow.shape = oa::present::scene::ShadowShape::leaning;
            mesh.shadow.picture = {rows, 8, 4, 0, 6};
            for (auto& piece : fixture.draws.mesh_pieces)
                piece.flags = 0;
        }
        OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.shadow_count == (shadow ? 1U : 0U));
        return stage.box(fixture.scene.terrain_vertex_count, {128, 0, 128});
    };
    for (const bool shadow : {false, true})
        for (const float pitch : {-53.0F, -30.0F, 0.0F}) {
            const auto straight = box(0, pitch, shadow);
            OA_CHECK(std::abs(straight[1] - straight[0] - (shadow ? 8 : 16)) < level);
            const auto first_colour = [&] {
                const auto first = fixture.scene.terrain_vertex_count;
                OA_CHECK(fixture.scene.vertices.size() >= first + 3);
                return fixture.scene.vertices.size() >= first + 3
                           ? triangle_color(fixture.scene, first)
                           : std::array<uint8_t, 4>{};
            };
            const auto lit = first_colour();
            OA_CHECK(shadow || lit[0] > first_grey);
            for (int yaw = -180; yaw < 180; yaw += 45) {
                const auto turned = box(static_cast<float>(yaw), pitch, shadow);
                for (std::size_t edge = 0; edge < turned.size(); ++edge)
                    OA_CHECK(std::abs(turned[edge] - straight[edge]) < level);
                OA_CHECK(first_colour() == lit);
            }
        }
}

/// The lit faces of a building that stands still are cut into the rows of its
/// shade once, and copied in the frames after; those the camera turns to are
/// cut when first seen, and all of them again once the building has moved or
/// its light has.
void standing_models_keep_their_faces() {
    namespace models = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace camera_of = oa::app::renderer_live_camera;
    constexpr int32_t fixed = SceneryStage::fixed;
    SceneryStage stage([](int, int) { return 0; });
    auto& fixture = stage.fixture;
    SecondGame game;
    constexpr uint8_t first_grey = 100;
    for (std::size_t row = 0; row < game.shades.size() / OA_PALETTE_COLORS; ++row) {
        const auto grey = static_cast<uint8_t>(first_grey + row);
        game.shades[row * OA_PALETTE_COLORS + alternate_index] = grey;
        game.paint(0, grey, {grey, grey, grey});
    }
    fixture.inputs.profile = &game.profile;
    fixture.inputs.policy.light = {0.3F, 0.8F, 0.5F};
    fixture.inputs.policy.light_scale = 30;
    // An upright plate with a front to either side.
    auto source = std::make_shared<models::Model>();
    source->objects.resize(1);
    auto& corners = source->objects[0].vertices;
    corners = {
        {-8 * fixed, 0, 0},
        {8 * fixed, 0, 0},
        {8 * fixed, 24 * fixed, 0},
        {-8 * fixed, 24 * fixed, 0}
    };
    corners.insert(corners.end(), {corners[3], corners[2], corners[1], corners[0]});
    source->objects[0].primitives.resize(2);
    source->objects[0].primitives[0].vertex_indices = {0, 1, 2, 3};
    source->objects[0].primitives[1].vertex_indices = {4, 5, 6, 7};
    auto instance = oa::sim::model_runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel plate{};
    plate.objects.resize(1);
    plate.objects[0].primitives.resize(2);
    for (uint32_t face = 0; face < 2; ++face) {
        plate.objects[0].primitives[face].source_index = face;
        plate.objects[0].primitives[face].flags = drawing::primitive_colored;
        plate.objects[0].primitives[face].color = alternate_index;
    }
    oa::Unit unit{};
    unit.id = 7;
    unit.position = {128 * fixed, 0, 128 * fixed};
    fixture.draws.models.resize(1);
    auto& draw = fixture.draws.models[0];
    draw.model.instance = &instance;
    draw.model.prepared = &plate;
    draw.model.unit = &unit;
    draw.plan.linked.drawn = true;
    const auto listed = [&](float yaw, uint32_t copied, uint32_t cut) {
        OA_CHECK(camera_of::projection({yaw, -40, true}, {}, stage.camera));
        fixture.inputs.view_direction = {stage.camera[8], stage.camera[9], stage.camera[10]};
        live::BoundTestInputs bound(fixture.inputs);
        auto& mesh = fixture.draws.meshes[0];
        mesh.layered = mesh.lit = mesh.structure = true;
        mesh.shadow = {};
        for (auto& piece : fixture.draws.mesh_pieces)
            piece.flags |= oa::present::scene::piece_lit;
        OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
        const auto& scene = fixture.scene;
        OA_CHECK(scene.kept_faces_copied == copied && scene.kept_faces_cut == cut);
        // What was copied is not checked again.
        std::size_t checked = 0;
        for (const auto& run : scene.card_ground.checked) {
            OA_CHECK(run.first_vertex == scene.terrain_vertex_count);
            checked += run.vertex_count;
        }
        const auto first = static_cast<std::ptrdiff_t>(scene.terrain_vertex_count);
        std::vector<std::array<float, 8>> shown;
        for (auto at = scene.vertices.begin() + first; at != scene.vertices.end(); ++at)
            shown.push_back(
                {at->x, at->height, at->z, at->red, at->green, at->blue, at->brightness, at->u}
            );
        OA_CHECK(!shown.empty() && checked == (copied != 0 ? shown.size() : 0));
        return shown;
    };
    const auto front = listed(0, 0, 1);
    OA_CHECK(listed(0, 0, 1) == front);
    OA_CHECK(listed(0, 1, 0) == front);
    OA_CHECK(listed(20, 1, 0) == front);
    const auto back = listed(180, 0, 1);
    OA_CHECK(back != front);
    OA_CHECK(listed(180, 1, 0) == back);
    OA_CHECK(listed(0, 1, 0) == front);
    fixture.inputs.policy.light = {0.3F, 0.2F, 0.9F};
    const auto relit = listed(0, 0, 1);
    OA_CHECK(relit != front);
    unit.position.x += 8 * fixed;
    const auto moved = listed(0, 0, 1);
    OA_CHECK(moved.front()[0] == relit.front()[0] + 8);
    OA_CHECK(listed(0, 0, 1) == moved);
    OA_CHECK(listed(0, 1, 0) == moved);
}

/// A glow a model wears covers the faces the camera sees, from every side, in
/// colours that lie still on the screen, and nothing beside them: its picture
/// from above does not stand up behind the model.
void glows_stay_on_their_models() {
    SceneryStage stage([](int, int) { return 0; });
    auto& fixture = stage.fixture;
    SecondGame game;
    fixture.inputs.profile = &game.profile;
    constexpr uint8_t dark = 40, bright = 41;
    constexpr std::array<uint8_t, 3> dark_colour{90, 30, 0}, bright_colour{255, 160, 20};
    game.paint(1, dark, dark_colour);
    game.paint(1, bright, bright_colour);
    game.paint(0, alternate_index, alternate_color);
    // Squares of eight pixels, which the walls run past the edges of.
    constexpr int across = 32, down = 16, square = 8;
    const auto lit = [](int x, int y) { return ((x / square) + (y / square)) % 2 != 0; };
    oa::formats::gaf::RenderedFrame pattern{};
    pattern.width = across;
    pattern.height = down;
    for (int y = 0; y < down; ++y)
        for (int x = 0; x < across; ++x)
            pattern.pixels.push_back(lit(x, y) ? bright : dark);
    constexpr oa::present::scene::FramePoint origin{5, 3};
    constexpr int32_t fixed = SceneryStage::fixed;
    SingleWall tower(fixture, alternate_index);
    tower.unit.position = {128 * fixed, 0, 128 * fixed};
    // Two walls back to back, so that one of them faces every camera here.
    auto source = std::make_shared<oa::formats::objects3d::Model>(tower.instance.model());
    source->objects[0].primitives.resize(2);
    source->objects[0].primitives[1].vertex_indices = {0, 2, 1};
    tower.instance = oa::sim::model_runtime::make_instance(source);
    tower.instance.rebuild_transforms();
    auto& prepared = tower.wall.objects[0].primitives;
    prepared.push_back(prepared[0]);
    prepared[1].source_index = 1;
    std::array<oa::present::scene::FixedPoint, 3> wall{
        {{-20 * fixed, 0, 0}, {20 * fixed, 0, 0}, {0, 50 * fixed, 12 * fixed}}
    };
    std::size_t sampled = 0;
    for (const bool body_shows : {true, false})
        for (const float yaw : {0.0F, 45.0F, 135.0F, -160.0F, -60.0F})
            for (const float pitch : {-38.0F, -10.0F, 0.0F}) {
                stage.draw(yaw, pitch, {128, 0, 128});
                constexpr std::array<int, 2> view{640, 480};
                centre_scenery(stage, view, 1);
                live::BoundTestInputs bound(fixture.inputs);
                bound.get().clip_projection = stage.camera;
                bound.get().clip_width = view[0];
                bound.get().clip_height = view[1];
                fixture.draws.sprites[0].worn = true;
                auto& mesh = fixture.draws.meshes[0];
                mesh.glow = oa::present::scene::MeshGlow{&pattern, origin, 1, 128};
                auto& piece = fixture.draws.mesh_pieces[0];
                piece.points = wall;
                piece.flags |= oa::present::scene::piece_glows;
                if (!body_shows)
                    piece.flags &= static_cast<uint8_t>(~oa::present::scene::piece_visible);
                OA_CHECK(live::build(bound.get(), fixture.scene, fixture.error));
                const auto& scene = fixture.scene;
                OA_CHECK(scene.sprite_count == 0);
                std::array<std::array<float, 2>, 3> seen{};
                for (std::size_t at = 0; at < wall.size(); ++at)
                    seen[at] = stage.shown(
                        128 + static_cast<float>(wall[at].x) / fixed,
                        static_cast<float>(wall[at].y) / fixed,
                        128 - static_cast<float>(wall[at].z) / fixed
                    );
                const auto place = stage.shown(128, 0, 128);
                const auto glow = scene.terrain_vertex_count + (body_shows ? 3 : 0);
                OA_CHECK(scene.vertices.size() > glow);
                float covered = 0;
                for (std::size_t first = glow; first + 2 < scene.vertices.size(); first += 3) {
                    std::array<std::array<float, 2>, 3> corner{};
                    float u = 0, v = 0;
                    for (std::size_t at = 0; at < corner.size(); ++at) {
                        const auto& vertex = scene.vertices[first + at];
                        corner[at] = stage.shown(vertex.x, vertex.height, vertex.z);
                        u += vertex.u / 3;
                        v += vertex.v / 3;
                    }
                    const auto area = [](const auto& part) {
                        return std::abs(
                                   (part[1][0] - part[0][0]) * (part[2][1] - part[0][1]) -
                                   (part[2][0] - part[0][0]) * (part[1][1] - part[0][1])
                               ) /
                               2;
                    };
                    covered += area(corner);
                    // Every corner lies on the wall: no part of it is outside.
                    for (const auto& at : corner) {
                        float parts = 0;
                        for (std::size_t side = 0; side < seen.size(); ++side) {
                            auto part = seen;
                            part[side] = at;
                            parts += area(part);
                        }
                        OA_CHECK(std::abs(parts - area(seen)) < 0.5F);
                    }
                    // The colour at its middle is the pattern's there.
                    const float x = (corner[0][0] + corner[1][0] + corner[2][0]) / 3 - place[0] +
                                    origin.x + 10 * across;
                    const float y = (corner[0][1] + corner[1][1] + corner[2][1]) / 3 - place[1] +
                                    origin.y + 10 * down;
                    const auto near_edge = [](float at) {
                        const float within = at - std::floor(at / square) * square;
                        return within < 0.25F || within > square - 0.25F;
                    };
                    if (near_edge(x) || near_edge(y))
                        continue;
                    ++sampled;
                    const auto column = static_cast<std::size_t>(u * scene.texture_width);
                    const auto row = static_cast<std::size_t>(v * scene.texture_height);
                    const auto* texel =
                        scene.texture_rgba.data() + (row * scene.texture_width + column) * 4;
                    OA_CHECK(
                        std::ranges::equal(
                            std::span(texel, 3),
                            lit(static_cast<int>(x), static_cast<int>(y)) ? bright_colour
                                                                          : dark_colour
                        )
                    );
                }
                // It is whole, once to keep its depth and once to show.
                OA_CHECK(
                    std::abs(
                        covered - 2 *
                                      std::abs(
                                          (seen[1][0] - seen[0][0]) * (seen[2][1] - seen[0][1]) -
                                          (seen[2][0] - seen[0][0]) * (seen[1][1] - seen[0][1])
                                      ) /
                                      2
                    ) < 1
                );
            }
    OA_CHECK(sampled > 50);
}

/// A hill between the camera and the scenery goes on hiding it.
void scenery_behind_a_hill() {
    SceneryStage stage([](int, int row) { return row >= 9 ? 200 : 0; });
    const auto first = stage.draw(0, -38, {128, 0, 126});
    bool behind = true;
    stage.each_point(first, [&](float, float, float z) { behind = behind && z < 144; });
    OA_CHECK(behind);
}

void second_game_scene_tests() {
    placed_lines();
    placed_paths();
    packed_pictures();
    colours_by_set();
    darkened_fog();
    layered_models();
    scenery_stands_whole(SceneryStage::As::standing);
    scenery_stands_whole(SceneryStage::As::map_feature);
    scenery_ends_with_the_map();
    scenery_ends_with_the_seen_ground();
    lying_scenery_ends_with_the_seen_ground();
    scenery_is_upright();
    crown_over_tower();
    clear_row_over_grass();
    scenery_keeps_to_its_picture();
    shadows_stay_with_their_scenery();
    scenery_meets_the_ground_at_its_foot();
    scenery_takes_the_fog_of_its_ground();
    open_buildings_have_backs();
    building_at_the_edge_of_sight();
    painted_models_face_the_camera();
    standing_models_keep_their_faces();
    glows_stay_on_their_models();
    scenery_behind_a_hill();
}
