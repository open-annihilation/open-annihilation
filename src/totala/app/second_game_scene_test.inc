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

    /// Draws the picture with its place at a point of the map.
    /// @return the first of its vertices
    std::size_t draw(float yaw, float pitch, std::array<int32_t, 3> place, bool lying = false) {
        namespace camera_of = oa::app::renderer_live_camera;
        OA_CHECK(camera_of::projection({yaw, pitch, true}, {}, camera));
        fixture.inputs.view_direction = {camera[8], camera[9], camera[10]};
        oa::present::scene::SpriteDraw sprite{};
        sprite.frame = &picture;
        sprite.key = 9;
        sprite.place = {place[0], place[2] - place[1] / 2};
        sprite.world_position =
            oa::present::scene::FixedPoint{place[0] * fixed, place[1] * fixed, place[2] * fixed};
        sprite.grounded = !lying;
        sprite.terrain_decal = lying;
        fixture.draws.sprites = {sprite};
        OA_CHECK(live::build(fixture.inputs, fixture.scene, fixture.error));
        OA_CHECK(fixture.scene.sprite_count == 1);
        return fixture.scene.terrain_vertex_count;
    }

    /// Where a point of the map shows.
    [[nodiscard]] std::array<float, 2> shown(float x, float up, float z) const {
        return {
            camera[0] * x + camera[1] * up + camera[2] * z + camera[3],
            camera[4] * x + camera[5] * up + camera[6] * z + camera[7]
        };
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
/// and on slopes: all of its picture shows where it does from above, turned
/// about its place, and none of it is under the ground.
void scenery_stands_whole() {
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
                const auto first = stage.draw(static_cast<float>(yaw), pitch, {128, 100, 128});
                OA_CHECK(std::abs(stage.share(first) - 1) < level);
                const auto place = stage.shown(128, 100, 128);
                bool above_ground = true;
                std::array<float, 4> box{1000, -1000, 1000, -1000};
                stage.each_point(first, [&](float x, float up, float z) {
                    const float under =
                        100 + across * (x - 128) / cell_edge + down * (z - 128) / cell_edge;
                    above_ground = above_ground && up > under - level;
                    const auto at = stage.shown(x, up, z);
                    box = {
                        std::min(box[0], at[0] - place[0]),
                        std::max(box[1], at[0] - place[0]),
                        std::min(box[2], at[1] - place[1]),
                        std::max(box[3], at[1] - place[1])
                    };
                });
                OA_CHECK(above_ground);
                constexpr float half_across = SceneryStage::width / 2;
                constexpr float half_down = SceneryStage::half;
                OA_CHECK(
                    std::abs(box[0] + half_across) < level &&
                    std::abs(box[1] - half_across) < level &&
                    std::abs(box[2] + half_down) < level && std::abs(box[3] - half_down) < level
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
            const auto first = stage.draw(30, -30, {128, height, z}, true);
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

/// The part of the scenery that lies on ground nobody has seen does not show,
/// and what stands on seen ground is not dark.
void scenery_takes_the_fog_of_its_ground() {
    SceneryStage stage([](int, int) { return 0; });
    stage.fixture.inputs.sight.mapping = true;
    // The camera looks from the south. All from the fifth row of the fog on
    // is unknown.
    constexpr std::size_t across = SceneryStage::cells / 2;
    std::fill(stage.known.begin() + 4 * across, stage.known.end(), uint16_t{0});
    const auto first = stage.draw(0, 0, {128, 0, 120});
    const auto& vertices = stage.fixture.scene.vertices;
    float darkest_standing = 1, furthest = 0;
    for (std::size_t at = first; at < vertices.size(); ++at) {
        const auto& vertex = vertices[at];
        if (vertex.z <= 120)
            darkest_standing = std::min(darkest_standing, vertex.brightness);
        if (vertex.brightness > 0)
            furthest = std::max(furthest, vertex.z);
    }
    OA_CHECK(darkest_standing > 0);
    OA_CHECK(furthest > 120 && furthest < 128);
    OA_CHECK(vertices.size() > first);
    // Beside unknown ground it is no darker than explored ground.
    std::fill(stage.known.begin(), stage.known.end(), viewer_bit);
    for (std::size_t cell = 4; cell < stage.known.size(); cell += across)
        std::fill_n(stage.known.begin() + static_cast<std::ptrdiff_t>(cell), 4, uint16_t{0});
    const auto beside = stage.draw(0, 0, {124, 0, 120});
    float darkest = 1;
    for (std::size_t at = beside; at < vertices.size(); ++at)
        if (vertices[at].z < 119)
            darkest = std::min(darkest, vertices[at].brightness);
    OA_CHECK(darkest > 0);
    OA_CHECK(vertices.size() > beside);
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
    scenery_stands_whole();
    scenery_ends_with_the_map();
    scenery_ends_with_the_seen_ground();
    lying_scenery_ends_with_the_seen_ground();
    scenery_takes_the_fog_of_its_ground();
    scenery_behind_a_hill();
}
