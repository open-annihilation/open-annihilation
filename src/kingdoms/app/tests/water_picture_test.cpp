// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' four water rows, on the shared Full 3D picture: each chosen
// strength changes that picture, and none of them leaves it as it stands.

#include "live_water.hpp"
#include "match_sea.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_live_gpu.hpp"
#include "renderer_live_scene.hpp"

#include "oa/app/shell/live_picture.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/kingdoms/present/terrain/sections.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace live = oa::app::renderer_live_scene;
namespace scene = oa::present::scene;
namespace models = oa::formats::objects3d;
using oa::app::renderer_water::Disturbance;
using oa::app::renderer_water::SurfaceCache;
using oa::app::renderer_water::WindState;

constexpr int32_t side = 64;
constexpr int32_t sea_height = 16;
constexpr float moved_enough = 0.001F;
constexpr uint32_t picture_tick = 30;

/// A coast: the left half under a sea of 16, the right half dry ground.
struct Coast {
    std::vector<uint8_t> picture =
        std::vector<uint8_t>(std::size_t{scene::terrain_cell_edge} * scene::terrain_cell_edge);
    scene::TerrainSource source{};
    scene::Frame frame{};
    oa::PaletteBytes palette{};
    oa::formats::tnt::Map sea_map{};
    oa::formats::gaf::RenderedFrame bed{};
    std::shared_ptr<models::Model> hull = std::make_shared<models::Model>();
    std::vector<scene::MeshFace> faces{1};
    std::vector<scene::MeshObject> objects{};
    scene::MeshModel model{};
    std::vector<models::FixedVector3> points{};
    SurfaceCache cache{};
    WindState wind{};
    const void* sampled{};
    std::vector<Disturbance> stirs{};

    Coast() {
        source.context = this;
        source.revision = scene::new_terrain_revision();
        source.cells_x = source.cells_y = side / scene::terrain_cell_edge;
        source.pictures = 1;
        source.picture_side = scene::terrain_cell_edge;
        source.cell = [](void*, int32_t, int32_t) { return scene::TerrainCell{}; };
        source.indices = [](void* owner, uint32_t) -> const uint8_t* {
            return static_cast<Coast*>(owner)->picture.data();
        };
        source.height = [](void*, int32_t x, int32_t) -> int32_t { return x < side / 2 ? 0 : 40; };
        frame.view.sea_level = sea_height;
        frame.shadow_level = 0;
        bed.width = bed.height = 24;
        bed.pixels.assign(24 * 24, 1);
        bed.coverage.assign(24 * 24, 1);
        sea_map.attribute_width = 4;
        sea_map.attribute_height = 4;
        sea_map.sea_level = sea_height;
        sea_map.attributes.resize(16);
        for (std::size_t cell = 0; cell < sea_map.attributes.size(); ++cell)
            sea_map.attributes[cell].height = (cell % 4) < 2 ? 0 : 40;

        constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
        hull->objects.resize(1);
        hull->objects[0].vertices = {{0, 0, 0}, {fixed, 0, 0}, {0, 0, fixed}};
        hull->objects[0].primitives.resize(1);
        hull->objects[0].primitives[0].vertex_indices = {0, 1, 2};
        hull->objects[0].primitives[0].is_colored = 1;
        faces[0].flags = scene::face_colored;
        faces[0].color = 1;
        objects.push_back({faces, false});
        model = {hull.get(), hull, objects, false, false};
        points = hull->objects[0].vertices;
    }

    /// Lays a feature on the wet half's sea bed. The ground itself moves in
    /// the card's vertex stage; what lies on the bed moves with it here.
    void plant_bed() {
        scene::SpriteDraw sprite{};
        sprite.frame = &bed;
        sprite.place = {16, 16};
        sprite.on_map = true;
        sprite.terrain_decal = true;
        constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
        sprite.world_position = scene::FixedPoint{16 * fixed, 0, 16 * fixed};
        frame.sprites.push_back(sprite);
    }

    /// Stands one ship on the wet half, above the sea.
    void plant_ship() {
        constexpr int32_t fixed = models::kThreeDoUnitsPerWorldUnit;
        scene::MeshDraw draw{};
        draw.id = 7;
        draw.model = &model;
        draw.drawn = true;
        draw.floats = true;
        draw.position = {16 * fixed, 24 * fixed, 16 * fixed};
        draw.piece_count = 1;
        frame.meshes.push_back(std::move(draw));
        scene::MeshPiece piece{};
        piece.flags = scene::piece_visible;
        piece.points = points;
        frame.mesh_pieces.push_back(piece);
    }
};

/// One picture, and the scene it was built from.
struct Picture {
    live::Scene scene{};
    live::Inputs inputs{};
    bool built{};
};

/// Builds the coast's picture. `apply` false never asks for water.
Picture draw(Coast& coast, const oa::app::LiveWater& water, bool ship, bool apply) {
    coast.frame.meshes.clear();
    coast.frame.mesh_pieces.clear();
    coast.frame.sprites.clear();
    coast.plant_bed();
    if (ship)
        coast.plant_ship();
    const auto camera = oa::app::renderer_live_frame::prepare(
        coast.source, {-12.0F, -25.0F, true}, {0, 0}, 1, side, side, true, false, 0
    );
    OA_CHECK(camera.projected);
    oa::app::LiveView view{};
    view.frame = &coast.frame;
    view.zoom = 1;
    view.tick = picture_tick;
    view.width = side;
    view.height = side;
    view.camera.projection = camera.projection;
    view.camera.crop = camera.crop;
    view.water = water;
    Picture picture;
    auto& inputs = picture.inputs;
    inputs.terrain = &coast.source;
    inputs.palette = &coast.palette;
    inputs.frame = &coast.frame;
    inputs.sight.mapping = false;
    inputs.sight.line_of_sight = false;
    inputs.detail_scale = 1;
    inputs.tick = picture_tick;
    inputs.nanolathe_lighting = false;
    inputs.new_unit_shadows = false;
    inputs.models_on_card = false;
    inputs.models_placed_on_card = false;
    inputs.view_direction =
        ship ? std::array<float, 3>{0, 0.5F, 0.5F}
             : std::array<float, 3>{
                   camera.projection[8], camera.projection[9], camera.projection[10]
               };
    inputs.clip_projection = camera.projection;
    inputs.clip_width = side;
    inputs.clip_height = side;
    inputs.left = camera.crop[0];
    inputs.top = camera.crop[1];
    inputs.right = camera.crop[2];
    inputs.bottom = camera.crop[3];
    if (apply)
        oa::app::apply_live_water(
            view, inputs, coast.cache, coast.wind, coast.sampled, coast.stirs
        );
    std::string error;
    picture.built = live::build(inputs, picture.scene, error);
    if (!picture.built)
        std::cout << error << '\n';
    return picture;
}

/// Whether the ground's corners lie on the same points.
bool same_ground(const live::Scene& left, const live::Scene& right) {
    if (left.terrain_vertex_count != right.terrain_vertex_count)
        return false;
    const auto count = std::min(left.terrain_vertex_count, left.vertices.size());
    if (count == 0 || right.vertices.size() < count)
        return false;
    for (std::size_t index = 0; index < count; ++index) {
        const auto& a = left.vertices[index];
        const auto& b = right.vertices[index];
        if (std::abs(a.x - b.x) > moved_enough || std::abs(a.height - b.height) > moved_enough ||
            std::abs(a.z - b.z) > moved_enough)
            return false;
    }
    return true;
}

/// Whether a feature lying under the sea has moved across the map. The
/// ground's own corners stay, and move later in the card's vertex stage.
bool underwater_moved(const live::Scene& quiet, const live::Scene& moved) {
    if (quiet.vertices.size() != moved.vertices.size() || quiet.terrain_vertex_count == 0 ||
        quiet.terrain_vertex_count != moved.terrain_vertex_count ||
        quiet.terrain_vertex_count >= quiet.vertices.size())
        return false;
    for (std::size_t index = quiet.terrain_vertex_count; index < quiet.vertices.size(); ++index) {
        const auto& before = quiet.vertices[index];
        const auto& after = moved.vertices[index];
        if (!(before.height < sea_height))
            continue;
        if (std::abs(before.x - after.x) > moved_enough ||
            std::abs(before.z - after.z) > moved_enough)
            return true;
    }
    return false;
}

std::size_t marked(const live::Scene& scene, float kind) {
    return static_cast<std::size_t>(std::ranges::count_if(scene.vertices, [&](const auto& vertex) {
        return vertex.terrain_size == kind;
    }));
}

/// The ground Kingdoms draws, laid onto a map that has heights and no tiles.
void check_laid_ground() {
    struct Sheet {
        std::vector<uint8_t> picture;
        scene::TerrainSource source{};

        Sheet() {
            picture.assign(
                static_cast<std::size_t>(scene::terrain_cell_edge) * scene::terrain_cell_edge, 3
            );
            source.context = this;
            source.cells_x = source.cells_y = 2;
            source.pictures = 1;
            source.picture_side = scene::terrain_cell_edge;
            source.cell = [](void*, int32_t, int32_t) { return scene::TerrainCell{}; };
            source.indices = [](void* owner, uint32_t) -> const uint8_t* {
                return static_cast<Sheet*>(owner)->picture.data();
            };
            source.height = [](void*, int32_t, int32_t) { return 0; };
        }
    };

    oa::formats::tnt::Map map;
    map.attribute_width = 4;
    map.attribute_height = 4;
    map.tile_width = 2;
    map.tile_height = 2;
    map.sea_level = 20;
    map.kingdoms.emplace();
    map.kingdoms->heights.assign(16, 0);
    map.kingdoms->heights.back() = 80;
    Sheet sheet;
    OA_CHECK(oa::kingdoms::app::lay_sea_ground(map, sheet.source));
    OA_CHECK(map.tile_count == 1);
    OA_CHECK(map.tile_indices.size() == 4);
    OA_CHECK(map.tile_palette_indices.size() == oa::formats::tnt::layout::tile_bytes);
    OA_CHECK(map.attributes.size() == 16);
    OA_CHECK(map.attributes.front().height == 0);
    OA_CHECK(map.attributes.back().height == 80);
    OA_CHECK(oa::kingdoms::app::lay_sea_ground(map, sheet.source));
    OA_CHECK(map.tile_count == 1);
}

/// Rings collected where a shot meets the sea, and nowhere else.
void check_rings() {
    oa::formats::tnt::Map map;
    map.attribute_width = 4;
    map.attribute_height = 4;
    map.sea_level = 20;
    map.attributes.resize(16);
    map.attributes.back().height = 80;
    std::vector<oa::app::LiveStir> stirs;
    constexpr int32_t unit = 1 << 16;
    const auto note =
        [&](
            int32_t x, int32_t y, int32_t z, uint8_t kind, bool lava = false, bool swallows = false
        ) { oa::kingdoms::app::note_sea_shot(stirs, &map, 10, lava, swallows, x, y, z, kind); };
    note(8 * unit, 20 * unit, 8 * unit, 2);
    OA_CHECK(stirs.size() == 1);
    OA_CHECK(stirs.front().kind == 2 && stirs.front().strength == 1);
    note(8 * unit, 40 * unit, 8 * unit, 2);
    OA_CHECK(stirs.size() == 1);
    note(8 * unit, 20 * unit, 8 * unit, 2, true, false);
    OA_CHECK(stirs.size() == 1);
    note(8 * unit, 20 * unit, 8 * unit, 2, false, true);
    OA_CHECK(stirs.size() == 1);
    note(56 * unit, 20 * unit, 56 * unit, 2);
    OA_CHECK(stirs.size() == 1);
    note(8 * unit, 20 * unit, 8 * unit, 0);
    OA_CHECK(stirs.size() == 2);
    OA_CHECK(stirs.back().kind == 0 && stirs.back().strength == 0.45F);
    note(8 * unit, 10 * unit, 8 * unit, 0);
    OA_CHECK(stirs.size() == 2);
    const float before = stirs.back().strength;
    oa::kingdoms::app::note_sea_shot(
        stirs, &map, 12, false, false, 8 * unit, 20 * unit, 8 * unit, 0
    );
    OA_CHECK(stirs.size() == 2);
    OA_CHECK(stirs.back().strength > before);
    oa::kingdoms::app::freshen_sea_stirs(stirs, 80);
    OA_CHECK(stirs.empty());
}

/// Underwater shimmer changes a corner under the sea, and nothing else.
void check_shimmer() {
    oa::app::renderer_live_gpu::WaterEffects water;
    water.shimmer = 1;
    water.detail = 1;
    water.sea_level = static_cast<float>(sea_height);
    water.seconds = 1;
    oa::app::renderer_live_gpu::Vertex wet;
    wet.x = 16;
    wet.z = 16;
    wet.height = 0;
    wet.water_art = 1;
    wet.red = wet.green = wet.blue = 1;
    wet.terrain_size = 32;
    auto dry = wet;
    dry.height = 40;
    auto bank = wet;
    bank.water_art = 0;
    auto foam = wet;
    foam.terrain_size = -2;
    oa::app::tint_shown_shimmer(&water, wet);
    OA_CHECK(
        std::abs(wet.red - 1) > 0.01F || std::abs(wet.green - 1) > 0.01F ||
        std::abs(wet.blue - 1) > 0.01F
    );
    oa::app::tint_shown_shimmer(&water, dry);
    oa::app::tint_shown_shimmer(&water, bank);
    oa::app::tint_shown_shimmer(&water, foam);
    OA_CHECK(dry.red == 1 && dry.green == 1 && dry.blue == 1);
    OA_CHECK(bank.red == 1 && bank.green == 1 && bank.blue == 1);
    OA_CHECK(foam.red == 1 && foam.green == 1 && foam.blue == 1);
    water.shimmer = 0;
    oa::app::renderer_live_gpu::Vertex quiet = dry;
    quiet.height = 0;
    oa::app::tint_shown_shimmer(&water, quiet);
    OA_CHECK(quiet.red == 1 && quiet.green == 1 && quiet.blue == 1);
}

/// The kingdom an installed map's description names, in lower case.
std::string kingdom_of(std::span<const uint8_t> bytes) {
    std::string text(bytes.begin(), bytes.end());
    for (char& letter : text)
        letter = static_cast<char>(std::tolower(static_cast<unsigned char>(letter)));
    auto cursor = text.find("kingdom");
    while (cursor != std::string::npos) {
        auto at = cursor + 7;
        while (at < text.size() && (text[at] == ' ' || text[at] == '\t'))
            ++at;
        if (at < text.size() && text[at] == '=') {
            ++at;
            while (at < text.size() && (text[at] == ' ' || text[at] == '\t'))
                ++at;
            const auto end = text.find_first_of("\r\n;# \t", at);
            return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
        }
        cursor = text.find("kingdom", cursor + 7);
    }
    return {};
}

/// Athri Cay's own ground, sampled: water under the sea, and none on dry land.
int check_installed_sea() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("kingdoms sea ground"));
    store.discover(oa::kingdoms_discovery_plan());
    const auto file = store.read("maps/athri cay.tnt");
    const auto parsed = oa::formats::tnt::parse(file.bytes, oa::formats::tnt::Accepted::kingdoms);
    OA_CHECK(parsed.ok() && parsed.map && parsed.map->kingdoms);
    if (!parsed.ok() || !parsed.map || !parsed.map->kingdoms)
        return oa::test::check_exit_status();
    auto map = *parsed.map;
    const auto kingdom = kingdom_of(store.read("maps/athri cay.ota").bytes);
    std::cout << "kingdom " << kingdom << " sea " << map.sea_level << " tiles " << map.tile_width
              << "x" << map.tile_height << " heights " << map.kingdoms->heights.size() << '\n';
    OA_CHECK(!kingdom.empty());
    if (kingdom.empty())
        return oa::test::check_exit_status();
    const auto colours = store.read("palettes/" + kingdom + ".pcx");
    const auto ground = oa::kingdoms::present::terrain::ground_palette(colours.bytes);
    OA_CHECK(ground.has_value());
    if (!ground)
        return oa::test::check_exit_status();

    struct Files {
        const oa::AssetStore& store;
        oa::kingdoms::present::terrain::GroundPalette palette{};
        std::vector<oa::kingdoms::KingdomsTerrainTile> sections{};
        oa::kingdoms::present::terrain::GroundSheet sheet{};
        std::array<uint8_t, oa::kingdoms::present::terrain::section_bytes> plane{};

        static const uint8_t* section(void* context, uint32_t index) {
            auto& self = *static_cast<Files*>(context);
            const bool read = oa::kingdoms::present::terrain::read_section(
                self.store, self.sections[index], self.palette, self.sheet, self.plane
            );
            return read ? self.plane.data() : nullptr;
        }
    };

    const auto cells = oa::kingdoms::present::terrain::graphic_cells(*map.kingdoms);
    std::vector<oa::kingdoms::KingdomsTerrainTexel> squares(cells.size());
    Files files{store, *ground};
    files.sections = oa::kingdoms::present::terrain::place_sections(cells, squares);
    oa::kingdoms::present::scene::TerrainBinding binding;
    binding.squares = squares;
    binding.columns = static_cast<int32_t>(map.tile_width);
    binding.rows = static_cast<int32_t>(map.tile_height);
    binding.sections = static_cast<uint32_t>(files.sections.size());
    binding.context = &files;
    binding.section = Files::section;
    binding.heights = map.kingdoms->heights.data();
    scene::TerrainSource source;
    oa::kingdoms::present::scene::bind_terrain_source(source, binding);
    const bool laid = oa::kingdoms::app::lay_sea_ground(map, source);
    std::cout << "laid " << laid << " tile_count " << map.tile_count << " attributes "
              << map.attributes.size() << '\n';
    OA_CHECK(laid);
    if (!laid)
        return oa::test::check_exit_status();
    SurfaceCache cache;
    cache.reset(map, *ground);
    std::cout << "sample " << cache.sample_number() << '\n';
    OA_CHECK(cache.sample_number() != 0);
    bool wet = false;
    bool dry = false;
    float wet_share = 0;
    float dry_share = 1;
    for (uint32_t row = 0; row < map.attribute_height && !(wet && dry); row += 4) {
        for (uint32_t column = 0; column < map.attribute_width && !(wet && dry); column += 4) {
            const auto index = static_cast<std::size_t>(row) * map.attribute_width + column;
            const auto height = static_cast<uint32_t>(map.attributes[index].height);
            const float x = static_cast<float>(column * 16 + 8);
            const float y = static_cast<float>(row * 16 + 8);
            const float share = cache.water_art(x, y);
            if (height + 8 < map.sea_level && share > 0.5F) {
                wet = true;
                wet_share = share;
            }
            if (height > map.sea_level + 8 && share < 0.05F) {
                dry = true;
                dry_share = share;
            }
        }
    }
    std::cout << "wet " << wet << " share " << wet_share << " dry " << dry << " share " << dry_share
              << '\n';
    OA_CHECK(wet);
    OA_CHECK(dry);
    return oa::test::check_exit_status();
}

oa::app::LiveWater asked(float ripples, float coast, float shimmer, float reflections) {
    oa::app::LiveWater water{};
    water.ripples = ripples;
    water.coastal_waves = coast;
    water.shimmer = shimmer;
    water.reflections = reflections;
    return water;
}

} // namespace

int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--ground")
        return check_installed_sea();
    Coast coast;
    oa::app::LiveWater quiet_water{};
    quiet_water.map = &coast.sea_map;
    const auto untouched = draw(coast, {}, false, false);
    const auto quiet = draw(coast, quiet_water, false, true);
    OA_CHECK(untouched.built && quiet.built);
    OA_CHECK(quiet.inputs.water_surface == nullptr);
    OA_CHECK(quiet.inputs.water.ripples == 0 && quiet.inputs.water.shimmer == 0);
    OA_CHECK(same_ground(untouched.scene, quiet.scene));
    OA_CHECK(marked(quiet.scene, -2) == 0 && marked(quiet.scene, -3) == 0);

    auto ripples = asked(1, 0, 0, 0);
    ripples.map = &coast.sea_map;
    const auto rippled = draw(coast, ripples, false, true);
    OA_CHECK(rippled.built);
    OA_CHECK(rippled.inputs.water_surface != nullptr);
    OA_CHECK(rippled.inputs.water.ripples == 1);
    OA_CHECK(underwater_moved(quiet.scene, rippled.scene));
    OA_CHECK(marked(rippled.scene, -2) == 0);

    auto no_map = asked(1, 0, 0, 0);
    const auto unsampled = draw(coast, no_map, false, true);
    OA_CHECK(unsampled.built);
    OA_CHECK(unsampled.inputs.water_surface == nullptr);
    OA_CHECK(underwater_moved(quiet.scene, unsampled.scene));

    auto coast_waves = asked(0, 1, 0, 0);
    coast_waves.map = &coast.sea_map;
    const auto foamed = draw(coast, coast_waves, false, true);
    OA_CHECK(foamed.built);
    OA_CHECK(marked(foamed.scene, -2) > 0);
    OA_CHECK(same_ground(quiet.scene, foamed.scene));

    auto shimmer = asked(0, 0, 1, 0);
    shimmer.map = &coast.sea_map;
    const auto tinted = draw(coast, shimmer, false, true);
    OA_CHECK(tinted.built);
    OA_CHECK(tinted.inputs.water.shimmer == 1);
    OA_CHECK(same_ground(quiet.scene, tinted.scene));
    OA_CHECK(marked(tinted.scene, -2) == 0 && marked(tinted.scene, -3) == 0);

    auto mirror = asked(0, 0, 0, 1);
    mirror.map = &coast.sea_map;
    const auto reflected = draw(coast, mirror, true, true);
    const auto plain_ship = draw(coast, quiet_water, true, true);
    OA_CHECK(reflected.built && plain_ship.built);
    OA_CHECK(marked(reflected.scene, -3) > 0);
    OA_CHECK(marked(plain_ship.scene, -3) == 0);

    auto lava = asked(1, 1, 1, 1);
    lava.lava = true;
    lava.map = &coast.sea_map;
    const auto lava_sea = draw(coast, lava, true, true);
    OA_CHECK(lava_sea.built);
    OA_CHECK(lava_sea.inputs.water.ripples == 0 && lava_sea.inputs.water_surface == nullptr);
    OA_CHECK(same_ground(untouched.scene, lava_sea.scene));
    OA_CHECK(marked(lava_sea.scene, -3) == 0);

    const oa::app::LiveStir stir{16, 16, 0, 1, 2};
    auto stirred = asked(1, 0, 0, 0);
    stirred.map = &coast.sea_map;
    stirred.stirs = std::span{&stir, 1};
    const auto rings = draw(coast, stirred, false, true);
    OA_CHECK(rings.built);
    OA_CHECK(marked(rings.scene, -4) > 0);
    auto swallowed = stirred;
    swallowed.swallows_shots = true;
    const auto gone = draw(coast, swallowed, false, true);
    OA_CHECK(gone.built);
    OA_CHECK(marked(gone.scene, -4) == 0);

    check_laid_ground();
    check_rings();
    check_shimmer();

    return oa::test::check_exit_status();
}
