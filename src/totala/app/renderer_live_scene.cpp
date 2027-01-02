// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "renderer_live_scene.hpp"
#include "pack_unit_state.hpp"
#include "ground_index.hpp"
#include "bench_timers.hpp"
#include "renderer_live_camera.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_live_sight.hpp"
#include "renderer_effect_sources.hpp"
#include "oa/present/card_scene/renderer_aircraft_shadow.hpp"
#include "oa/present/card_scene/renderer_water_appearance.hpp"
#include "renderer_water_surface.hpp"
#include "model_shadow_metadata.hpp"
#include "parallel_model_cards.hpp"
#include "oa/present/card_scene/renderer_model_shading.hpp"

#include "oa/present/effects_shared/effects.hpp"
#include "oa/present/scene/model_values.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/visibility_state.hpp"
#include "oa/present/rle.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/present/gpu_world/sprite_pictures.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/ui/hud/shared_views.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/app/shell/structure_ground.hpp"

#include <algorithm>
#include <initializer_list>
#include <bit>
#include <array>
#include <atomic>
#include <exception>
#include <cstring>
#include <functional>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <numeric>
#include <cmath>
#include <optional>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_set>

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

namespace oa::app::renderer_live_scene {
namespace {
using renderer_live_gpu::Vertex;
using renderer_live_sight::Fog;
using renderer_live_sight::fog_at;
namespace model = present::model;
using present::scene::FacePicture;
using present::scene::MeshDraw;
using present::scene::MeshFace;
using present::scene::MeshPiece;
using FixedPoint = present::scene::FixedPoint;
constexpr uint32_t channels = 4;
constexpr int32_t tile_edge = present::scene::terrain_cell_edge;
/// Edge of the squares the map has a height for, in map pixels.
constexpr int32_t cell_edge = 16;
/// Height cells along a tile's edge.
constexpr uint32_t tile_cells = tile_edge / cell_edge;
/// The most height cells along a map's side.
constexpr uint32_t most_height_cells = 2040;
constexpr float fixed_scale = 65536.0F;
constexpr float height_lift = 0.5F;
/// Ceiling of the greatest TNT height projected into painted map rows.
constexpr int32_t maximum_terrain_row_shift = 128;
/// The least height a wall falls by whose face lends its art to the walls
/// hidden from above (cliff_picture).
constexpr int32_t minimum_cliff_drop = 4 * cell_edge;
constexpr uint64_t hash_start = 14695981039346656037ULL;
/// The multipliers and addend of the digest's rounds, odd numbers with
/// their bits well spread (those of XXH64).
constexpr uint64_t digest_prime_1 = 0x9E3779B185EBCA87ULL;
constexpr uint64_t digest_prime_2 = 0xC2B2AE3D27D4EB4FULL;
constexpr uint64_t digest_prime_4 = 0x85EBCA77C2B2AE63ULL;
constexpr uint64_t digest_prime_5 = 0x27D4EB2F165667C5ULL;
constexpr std::size_t maximum_vertices = renderer_live_gpu::largest_vertex_count;
/// The most shadows with distinct depths in the map's 16-bit depth target.
constexpr uint32_t most_cast_depths = 65000;
/// Surface vertices available to a unit's reflected geometry.
constexpr std::size_t reflection_vertex_allowance = 24576;
constexpr uint32_t maximum_atlas_edge = 4096;
/// A terrain material's square in the atlas at full detail: the tile's 32
/// pixels in its own palette and in the grey one side by side, each with its
/// smaller levels under it.
constexpr uint32_t full_terrain_square = 2 * tile_edge;
/// The smallest square a frame packs a terrain tile into when its terrain
/// needs more room than the atlas has: the tile at 4 by 4 pixels.
constexpr uint32_t smallest_terrain_square = 8;
/// The bits of all four quarters of a split terrain square
/// (Scene::split_terrain_squares): the quarter at its corner's is the
/// lowest, then the one beside it, then the two under them.
constexpr uint8_t all_quarters = 0b1111;
/// The room the terrain leaves the other materials at least, and in
/// proportion to what they took when last measured: they are packed after
/// it, and a battle brings more into view.
constexpr uint64_t least_material_room = uint64_t{maximum_atlas_edge} * maximum_atlas_edge / 16;

/// A moving camera's ground packed in the frame that takes it that finds
/// the atlas pressed, or that takes a ground that could not be packed
/// ahead, leaves at least this share of its tiles' count in spare squares
/// of the size it packs, for the grounds packed ahead of it, which cannot
/// take the kept ground's squares: about the tiles that come into view from
/// one ground to the next.
constexpr std::size_t ahead_room_share = 8;

/// The rows kept for the frame's own materials (Scene::frame_rows) are a
/// whole number of these.
constexpr uint32_t frame_row_step = 16;
/// The most height cells a side of a square of ground drawn as one, far
/// out over a large map.
constexpr int32_t coarsest_terrain_step = 8;
/// The frames a camera that has moved stands still for before it counts as
/// settled (Inputs::tiles_hold_while_moving): a pause in a drag is no stop.
constexpr uint32_t camera_settle_frames = 10;
/// The most times a frame halves its pictures' edges for room
/// (Scene::coarseness): the largest effect is then a few texels.
constexpr uint32_t coarsest_pictures = 4;
/// The frames a picture size refused to a camera at rest is remembered for
/// (Scene::finer_wait_frames): about a minute. Trying it builds the frame
/// several times over, which a player sees as a pause.
constexpr uint32_t refused_size_frames = 3600;

/// A frame that needs more room than the renderer has: a camera that drew
/// can still draw.
class OutOfRoom : public std::runtime_error {
  public:

    using std::runtime_error::runtime_error;
};

/// Signals a full atlas so the next attempt can discard old frame materials.
class AtlasFull : public OutOfRoom {
  public:

    /// Names a persistent material whose height must fit outside frame rows.
    /// @param height its texel height, or zero when terrain ran out of room
    explicit AtlasFull(uint32_t height = 0)
        : OutOfRoom("experimental material atlas is full"), material_height(height) {}

    uint32_t material_height{};
};

/// A ground packed ahead of the frame that takes it that would have to
/// give back a square the kept ground draws: it is packed in that frame.
class AheadFull : public std::exception {
  public:

    [[nodiscard]] const char* what() const noexcept override {
        return "experimental ground drawn ahead needs the kept ground's room";
    }
};

/// More triangles than the frame's geometry budget.
class GeometryFull : public OutOfRoom {
  public:

    GeometryFull() : OutOfRoom("experimental scene exceeds its geometry budget") {}
};

/// What a game's fog makes of ground out of sight.
struct FogStrength {
    float unseen{0.35F}; ///< its brightness, 1 in sight
    bool greys{true};    ///< it takes the grey palette, and not black, as it darkens
    /// Ground never mapped counts as out of sight too, so that ground greys as
    /// it fades to black.
    bool unmapped_greys{true};

    [[nodiscard]] bool operator==(const FogStrength&) const = default;
};

/// Returns what the frame's fog makes of ground out of sight.
///
/// @param fog the game's look of the fog
/// @param sight the frame's sight: whether ground out of sight is shaded, and
///     whether the fog clears every other pixel instead
/// @return its strength
FogStrength fog_strength(const present::FogLook& fog, const full::SightView& sight) noexcept {
    constexpr float darkest = 256;
    if (fog.explored == present::ExploredLook::darkened)
        return {1 - static_cast<float>(fog.darkness) / darkest, false, false};
    const bool shades =
        present::scene::view_greys({sight.line_of_sight, sight.mapping, sight.shared_bits});
    return {sight.dithered ? 0.5F : 0.35F, true, shades};
}

/// What the fog shows of each sight cell, as fog_at reads it, held for a
/// frame's ground: every point of it reads a dozen cells.
struct FogCells {
    std::span<const uint8_t> cells{}; ///< a Fog for each sight cell, row by row
    int32_t width{};                  ///< cells across
    int32_t height{};                 ///< cells down
    bool mapping{};                   ///< ground beyond the cells is never mapped
    FogStrength strength{};

    /// @param x a painted map column
    /// @param z a painted map row
    /// @return the fog there, as fog_at gives it
    [[nodiscard]] Fog at(int32_t x, int32_t z) const {
        constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
        const int32_t column = x / fog_edge;
        const int32_t row = z / fog_edge;
        if (x < 0 || z < 0 || column >= width || row >= height)
            return mapping ? Fog::black : Fog::seen;
        return static_cast<Fog>(cells[static_cast<std::size_t>(row) * width + column]);
    }
};

/// The brightness of the sight cells a point lies between, by what each shows.
struct FogShades {
    float black{}; ///< a cell never mapped
    float grey{};  ///< a cell out of sight
    float seen{1}; ///< a cell in sight
};

/// The ground's brightness, as the fog darkens it.
constexpr FogShades lit_shades(float unseen) noexcept {
    return {0, unseen, 1};
}

/// Blends the four sight cells about a point, each in full at its middle, as
/// the view from above fades each fog tile from corner to corner. The edge of
/// the known ground so lies where it does from above: it fades from the middle
/// of its last cell to the middle of the next, and all beyond is black.
///
/// @param fog_at_point the fog at a painted map point, as fog_at gives it
/// @param width the sight's cells across
/// @param height its cells down
/// @param x a painted map column
/// @param y a painted map row
/// @param shades what each cell adds
/// @return the blend, from the least of the shades to the most
template <typename FogAt>
float fog_blend(
    const FogAt& fog_at_point, int32_t width, int32_t height, float x, float y, FogShades shades
) {
    if (width <= 0 || height <= 0)
        return fog_at_point(0, 0) == Fog::black ? shades.black : shades.seen;
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    constexpr float edge = fog_edge;
    const auto sample = [&](int32_t column, int32_t row) {
        const auto fog = fog_at_point(
            std::clamp(column, 0, width - 1) * fog_edge, std::clamp(row, 0, height - 1) * fog_edge
        );
        return fog == Fog::black ? shades.black : fog == Fog::grey ? shades.grey : shades.seen;
    };
    // Past the map's edge the last cells go on.
    const float grid_x = std::clamp(x / edge - 0.5F, 0.0F, static_cast<float>(width - 1));
    const float grid_y = std::clamp(y / edge - 0.5F, 0.0F, static_cast<float>(height - 1));
    const auto column = static_cast<int32_t>(grid_x);
    const auto row = static_cast<int32_t>(grid_y);
    const float dx = grid_x - static_cast<float>(column);
    const float dy = grid_y - static_cast<float>(row);
    return std::lerp(
        std::lerp(sample(column, row), sample(column + 1, row), dx),
        std::lerp(sample(column, row + 1), sample(column + 1, row + 1), dx),
        dy
    );
}

/// fog_blend over the frame's sight.
float fog_blend(const full::SightView& sight, float x, float y, FogShades shades) {
    // With neither visibility restriction, every sample is seen, including
    // samples beyond the sight grid, so interpolation is uniformly one.
    if (!sight.mapping && !sight.line_of_sight)
        return shades.seen;
    return fog_blend(
        [&sight](int32_t column, int32_t row) { return fog_at(sight, column, row); },
        sight.width,
        sight.height,
        x,
        y,
        shades
    );
}

/// fog_blend over the fog's cells held for the frame.
float fog_blend(const FogCells& fog, float x, float y, FogShades shades) {
    return fog_blend(
        [&fog](int32_t column, int32_t row) { return fog.at(column, row); },
        fog.width,
        fog.height,
        x,
        y,
        shades
    );
}

/// Returns the brightness the fog leaves a painted map point.
///
/// @param sight the frame's sight, or its fog's cells (FogCells)
/// @param x a painted map column
/// @param y a painted map row
/// @param unseen the brightness of ground out of sight
/// @return the brightness, 0 for unknown ground to 1 in sight
template <typename Sight>
float brightness_at(const Sight& sight, float x, float y, float unseen) {
    return fog_blend(sight, x, y, lit_shades(unseen));
}

/// Tells whether all of a sight cell's ground is black: it was never mapped,
/// and neither was a cell beside it, whose ground fades into it (fog_blend).
///
/// Nothing fades past the sight's own cells.
///
/// @param fog_at_point the fog at a painted map point, as fog_at gives it
/// @param width the sight's cells across
/// @param height its cells down
/// @param x a painted map column in the cell
/// @param y a painted map row in it
template <typename FogAt>
bool wholly_black(const FogAt& fog_at_point, int32_t width, int32_t height, int32_t x, int32_t y) {
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    if (fog_at_point(x, y) != Fog::black)
        return false;
    if (x < 0 || y < 0 || x / fog_edge >= width || y / fog_edge >= height)
        return true;
    for (int32_t row = y - fog_edge; row <= y + fog_edge; row += fog_edge)
        for (int32_t column = x - fog_edge; column <= x + fog_edge; column += fog_edge)
            if (fog_at_point(column, row) != Fog::black)
                return false;
    return true;
}

/// wholly_black over the frame's sight.
bool wholly_black(const full::SightView& sight, int32_t x, int32_t y) {
    return wholly_black(
        [&sight](int32_t column, int32_t row) { return fog_at(sight, column, row); },
        sight.width,
        sight.height,
        x,
        y
    );
}

/// wholly_black over the fog's cells held for the frame.
bool wholly_black(const FogCells& fog, int32_t x, int32_t y) {
    return wholly_black(
        [&fog](int32_t column, int32_t row) { return fog.at(column, row); },
        fog.width,
        fog.height,
        x,
        y
    );
}

/// brightness_at at the strength of the frame's fog.
float brightness_at(const FogCells& fog, float x, float y) {
    return brightness_at(fog, x, y, fog.strength.unseen);
}

/// brightness_at at the strength of the frame's fog.
float brightness_at(const Inputs& in, float x, float y) {
    return brightness_at(in.sight, x, y, fog_strength(in.fog, in.sight).unseen);
}

/// The ground's fog at a painted map point: how much of it is known, and how
/// far the known part blends toward the grey palette. The same figures the
/// terrain stores on each vertex, so a feature can grey with the ground.
struct GroundFog {
    float known{1};
    float grey{};
};

/// @param sight the frame's sight, or its fog's cells (FogCells)
/// @param strength what the fog makes of ground out of sight
/// @param painted_x a painted map column
/// @param painted_y a painted map row
/// @param brightness the point's brightness (brightness_at)
/// @return the ground's fog there
template <typename Sight>
GroundFog fog_of_ground(
    const Sight& sight,
    const FogStrength& strength,
    float painted_x,
    float painted_y,
    float brightness
) {
    // Black mixes into what is there: the ground keeps its own colours.
    if (!strength.greys)
        return {brightness, 0};
    // Grey and black fade apart, as from above.
    const FogShades out_of_sight{strength.unmapped_greys ? 1.0F : 0.0F, 1, 0};
    GroundFog ground;
    ground.known = brightness >= 1   ? 1
                   : brightness <= 0 ? 0
                                     : brightness_at(sight, painted_x, painted_y, 1);
    ground.grey = ground.known > 0 && brightness < 1
                      ? fog_blend(sight, painted_x, painted_y, out_of_sight)
                      : 0;
    return ground;
}

GroundFog fog_of_ground(const Inputs& in, float painted_x, float painted_y, float brightness) {
    return fog_of_ground(
        in.sight, fog_strength(in.fog, in.sight), painted_x, painted_y, brightness
    );
}

/// How many times a fog boundary splits a cell. Distant views keep fewer.
int32_t fog_divisions(const Inputs& in) {
    constexpr int32_t most = 4;
    const bool distant =
        std::isfinite(in.detail_scale) && in.detail_scale > 0 && in.detail_scale < 1;
    if (distant && in.detail_scale <= 0.25F)
        return 1;
    if (distant && in.detail_scale <= 0.5F)
        return 2;
    return most;
}

/// One of the frame's meshes, with its pieces.
struct Drawn {
    const MeshDraw& mesh;
    std::span<const MeshPiece> pieces{};
    /// The body the card places from its own points, instead of the pieces'
    /// (ModelDraw::root_prefix); null for every other mesh.
    const RootPrefixRecipe* prefix{};
    /// The pieces and points of one that turns to face the camera
    /// (facing_camera); none for every other mesh.
    std::vector<MeshPiece> turned{};
    std::vector<present::scene::FixedPoint> points{};
    /// Those pieces as they stood, which its light falls on: a picture shows
    /// the same from every side.
    std::span<const MeshPiece> unturned{};
};

/// Finds one of the frame's meshes.
///
/// @param in the frame
/// @param index its place in Frame::meshes
/// @return the mesh
Drawn drawn_at(const Inputs& in, std::size_t index) {
    const MeshDraw& mesh = in.frame->meshes[index];
    const auto* planned = index < in.planned.size() ? &in.planned[index] : nullptr;
    return {
        mesh,
        present::scene::pieces_of(*in.frame, mesh),
        planned != nullptr && planned->root_prefix ? &*planned->root_prefix : nullptr
    };
}

/// The size of a sprite's picture and the texel its place lies on, whether its
/// file holds palette indices or colours.
struct SpriteArt {
    int32_t width{};
    int32_t height{};
    int32_t origin_x{};
    int32_t origin_y{};
};

/// Returns a sprite's picture's size, or none for a sprite without one and for
/// one a model wears instead (SpriteDraw::worn).
std::optional<SpriteArt> art_of(const SpriteDraw& sprite) noexcept {
    if (sprite.worn)
        return std::nullopt;
    if (sprite.frame != nullptr)
        return SpriteArt{
            sprite.frame->width,
            sprite.frame->height,
            sprite.frame->origin_x,
            sprite.frame->origin_y
        };
    if (sprite.packed != nullptr && sprite.packed->pixels != nullptr)
        return SpriteArt{
            sprite.packed->width,
            sprite.packed->height,
            sprite.packed->origin_x,
            sprite.packed->origin_y
        };
    return std::nullopt;
}

/// Returns the picture a graphics pack gives in place of a sprite's, drawn
/// over the sprite's own box.
///
/// @param in the frame
/// @param sprite the sprite
/// @return the picture, rgba8; one of no width where there is none
present::materials::Picture given_picture(const Inputs& in, const SpriteDraw& sprite) {
    if (!in.pack_sprites || sprite.name == nullptr || sprite.name->sequence.empty())
        return {};
    const auto given = present::gpu_world::sprite_picture(
        sprite.name->sequence,
        sprite.name->frame,
        true,
        present::gpu_world::bound_drawing_replacements()
    );
    const auto& picture = given.picture;
    const std::size_t bytes = std::size_t{picture.width} * picture.height * channels;
    const bool whole = given.enhanced && bytes != 0 && picture.pixels.size() == bytes &&
                       picture.format == present::materials::PixelFormat::rgba8;
    return whole ? picture : present::materials::Picture{};
}

/// Tells whether a texel of a sprite's picture shows, counted row by row.
bool covers(const SpriteDraw& sprite, std::size_t texel) noexcept {
    if (sprite.frame == nullptr)
        return sprite.packed->pixels[texel] != 0;
    const auto& frame = *sprite.frame;
    return frame.coverage.empty()
               ? texel < frame.pixels.size() && frame.pixels[texel] != frame.transparency_index
               : texel < frame.coverage.size() && frame.coverage[texel] != 0;
}

/// How dark the frame's own shadows are drawn (Frame::shadow_level).
uint32_t shadow_level(const Inputs& in) noexcept {
    return in.drawn_shadows ? in.frame->shadow_level : 0;
}

/// The height of the frame's sea.
int32_t sea_level(const Inputs& in) noexcept {
    return in.frame->view.sea_level;
}

/// What a graphics pack's shader asks about a unit.
present::shader_packs::UnitState pack_unit_state(const MeshDraw& mesh) noexcept {
    return {
        static_cast<uint16_t>(mesh.type),
        mesh.condition.health,
        std::max(mesh.to_build, mesh.condition.to_build),
        mesh.condition.damage_countdown,
        mesh.condition.kills,
        mesh.condition.cloaked,
        mesh.condition.veterancy
    };
}

/// The number a pick knows a unit by; 0 for a model it never takes.
uint16_t picked_id(const MeshDraw& mesh) noexcept {
    return mesh.on_map || mesh.scenery ? uint16_t{0} : static_cast<uint16_t>(mesh.id);
}

/// Samples the canonical world grid at a bounded world coordinate.
float height_at(const TerrainGrid& map, int32_t x, int32_t y) {
    const auto column = std::clamp(x / cell_edge, 0, static_cast<int32_t>(map.attribute_width) - 1);
    const auto row = std::clamp(y / cell_edge, 0, static_cast<int32_t>(map.attribute_height) - 1);
    return map.heights[static_cast<std::size_t>(row) * map.attribute_width + column];
}

/// Tells whether a terrain source has cells, no more than a map may have,
/// and everything that is asked of it.
bool whole_terrain(const present::scene::TerrainSource& source) noexcept {
    constexpr auto most_cells = static_cast<int32_t>(most_height_cells / tile_cells);
    return source.cells_x > 0 && source.cells_y > 0 && source.cells_x <= most_cells &&
           source.cells_y <= most_cells && source.cell != nullptr && source.indices != nullptr &&
           source.height != nullptr && source.picture_side >= tile_edge;
}

/// Takes the map's grids from the frame's terrain source, unless the scene
/// holds them at its revision.
///
/// @param source the terrain, whole (whole_terrain)
/// @param covered a graphics pack's picture covers the map
/// @param[in,out] grid the scene's copy
void take_terrain(const present::scene::TerrainSource& source, bool covered, TerrainGrid& grid) {
    if (grid.context == source.context && grid.revision == source.revision && grid.revision != 0 &&
        grid.covered == covered)
        return;
    grid.covered = covered;
    grid.context = source.context;
    grid.revision = source.revision;
    grid.tile_width = static_cast<uint32_t>(source.cells_x);
    grid.tile_height = static_cast<uint32_t>(source.cells_y);
    grid.attribute_width = grid.tile_width * tile_cells;
    grid.attribute_height = grid.tile_height * tile_cells;
    grid.picture_tiles = static_cast<uint32_t>(source.picture_side / tile_edge);
    const uint32_t tiles_each = grid.picture_tiles * grid.picture_tiles;
    grid.tile_count = source.pictures * tiles_each;
    grid.heights.resize(std::size_t{grid.attribute_width} * grid.attribute_height);
    auto height = grid.heights.begin();
    for (uint32_t row = 0; row < grid.attribute_height; ++row)
        for (uint32_t column = 0; column < grid.attribute_width; ++column)
            *height++ = static_cast<uint8_t>(source.height(
                source.context,
                static_cast<int32_t>(column) * cell_edge,
                static_cast<int32_t>(row) * cell_edge
            ));
    grid.tile_indices.resize(std::size_t{grid.tile_width} * grid.tile_height);
    if (covered) {
        grid.tile_count = static_cast<uint32_t>(grid.tile_indices.size());
        std::iota(grid.tile_indices.begin(), grid.tile_indices.end(), 0U);
        return;
    }
    auto tile = grid.tile_indices.begin();
    for (int32_t row = 0; row < source.cells_y; ++row)
        for (int32_t column = 0; column < source.cells_x; ++column) {
            const auto cell = source.cell(source.context, column, row);
            const uint32_t across = cell.u / static_cast<uint32_t>(tile_edge);
            const uint32_t down = cell.v / static_cast<uint32_t>(tile_edge);
            const bool held = cell.picture < source.pictures && across < grid.picture_tiles &&
                              down < grid.picture_tiles;
            *tile++ = held ? cell.picture * tiles_each + down * grid.picture_tiles + across
                           : grid.tile_count;
        }
}

/// Gives a tile's palette indices, on the thread that builds the frame.
///
/// @param in the frame, its grids taken
/// @param tile the tile (TerrainGrid::tile_indices)
/// @param[out] room holds them where the picture is wider than the tile
/// @return the indices, good until the source is next asked; none for a tile
///     whose picture is not there. A map a graphics pack's picture covers has
///     no indices, and each of its tiles gives the same ones
std::span<const uint8_t>
tile_art(const Inputs& in, uint64_t tile, std::array<uint8_t, terrain_tile_bytes>& room) {
    const auto& map = *in.map;
    const auto& source = *in.terrain;
    if (tile >= map.tile_count)
        return {};
    if (map.covered) {
        room.fill(0);
        return room;
    }
    const uint32_t each = map.picture_tiles * map.picture_tiles;
    const auto* picture = source.indices(source.context, static_cast<uint32_t>(tile / each));
    if (picture == nullptr)
        return {};
    if (map.picture_tiles == 1 && source.picture_side == tile_edge)
        return {picture, terrain_tile_bytes};
    const auto place = static_cast<uint32_t>(tile % each);
    const auto side = static_cast<std::size_t>(source.picture_side);
    const auto* corner = picture + std::size_t{place / map.picture_tiles} * tile_edge * side +
                         std::size_t{place % map.picture_tiles} * tile_edge;
    for (std::size_t row = 0; row < static_cast<std::size_t>(tile_edge); ++row)
        std::copy_n(corner + row * side, tile_edge, room.begin() + row * tile_edge);
    return room;
}

/// A tile of the picture that covers the map, one texel a map pixel.
using CoveringTile = std::array<uint8_t, terrain_tile_bytes * channels>;

/// Gives a tile's colours where a graphics pack's picture covers the map.
///
/// @param in the frame, its grids taken
/// @param key the tile's key: its number by three, and its fog
/// @param[out] room holds them
/// @return the colours, or null for a map drawn from its own tiles
const uint8_t* covering_tile(const Inputs& in, uint64_t key, CoveringTile& room) {
    const auto& map = *in.map;
    if (!map.covered)
        return nullptr;
    const auto tile = static_cast<uint32_t>(key / 3);
    present::gpu_world::average_covering_tile(
        in.ground_picture.picture,
        in.ground_picture.texels_per_pixel,
        tile % map.tile_width,
        tile / map.tile_width,
        room
    );
    return room.data();
}

/// Tells whether a packed tile's art is the map's as it is now.
///
/// @param in the frame, its grids taken
/// @param key the tile's key: its number by three, and its fog
/// @param packed the tile as it was packed
/// @return true when every texel is the same
bool art_holds(const Inputs& in, uint64_t key, const TerrainMaterial& packed) {
    std::array<uint8_t, terrain_tile_bytes> room;
    const auto art = tile_art(in, key / 3, room);
    return art.size() == packed.pixels.size() &&
           std::memcmp(packed.pixels.data(), art.data(), art.size()) == 0;
}

/// Reads the tones of every tile a steep rise of the map is painted on, unless
/// the scene holds them.
///
/// @param in the frame, its grids taken
/// @param[in,out] tones the scene's
void read_ground_tones(const Inputs& in, GroundTones& tones) {
    const auto& map = *in.map;
    if (tones.number != 0 && map.revision != 0 && tones.map == map.context &&
        tones.revision == map.revision && tones.covered == map.covered &&
        tones.palette == *in.palette)
        return;
    std::vector<uint32_t> places(map.tile_count, GroundTones::none);
    std::vector<GroundTones::Tile> tiles;
    const auto width = static_cast<int32_t>(map.attribute_width);
    const auto rows = static_cast<int32_t>(map.attribute_height);
    const auto read = [&](uint32_t tile) {
        if (tile >= map.tile_count || places[tile] != GroundTones::none)
            return;
        CoveringTile colours;
        std::array<uint8_t, terrain_tile_bytes> room;
        const auto* covering = covering_tile(in, uint64_t{tile} * 3, colours);
        const auto art = tile_art(in, tile, room);
        if (art.size() != terrain_tile_bytes)
            return;
        std::array<uint32_t, std::tuple_size_v<GroundTones::Tile>> sums{};
        for (std::size_t pixel = 0; pixel < art.size(); ++pixel) {
            const uint8_t* colour =
                covering ? covering + pixel * channels
                         : in.palette->data() + std::size_t{art[pixel]} * palette_entry_bytes;
            sums[pixel / GroundTones::across] += uint32_t{colour[0]} + colour[1] + colour[2];
        }
        places[tile] = static_cast<uint32_t>(tiles.size());
        auto& held = tiles.emplace_back();
        std::ranges::transform(sums, held.begin(), [](uint32_t sum) {
            return static_cast<uint8_t>(sum / (3 * GroundTones::across));
        });
    };
    for (int32_t column = 0; column < width; ++column) {
        const auto at = [&](int32_t row) {
            return static_cast<int32_t>(
                map.heights[static_cast<std::size_t>(row) * map.attribute_width + column]
            );
        };
        for (int32_t first = 0; first + 1 < rows;) {
            int32_t last = first;
            bool steep = false;
            while (last + 1 < rows && at(last + 1) > at(last)) {
                steep |= at(last + 1) - at(last) > cell_edge;
                ++last;
            }
            if (steep) {
                // The columns beside a rise look at its art too.
                const int32_t top = (first * cell_edge - at(first) / 2) / tile_edge - 1;
                const int32_t bottom = (last * cell_edge - at(last) / 2) / tile_edge + 1;
                const int32_t left = std::max(0, column - 2) / tile_cells;
                const int32_t right = std::min(width - 1, column + 2) / tile_cells;
                for (int32_t y = std::max(0, top);
                     y <= std::min(bottom, static_cast<int32_t>(map.tile_height) - 1);
                     ++y)
                    for (int32_t x = left; x <= right; ++x)
                        read(map.tile_indices[static_cast<std::size_t>(y) * map.tile_width + x]);
            }
            first = last + 1;
        }
    }
    tones.map = map.context;
    tones.revision = map.revision;
    tones.covered = map.covered;
    tones.palette = *in.palette;
    if (tones.number != 0 && tones.places == places && tones.tiles == tiles)
        return;
    static std::atomic<uint64_t> last{};
    tones.number = ++last;
    tones.places = std::move(places);
    tones.tiles = std::move(tiles);
}

/// Checks whether the view departs from the painted projection.
bool turned_ground(const std::array<float, 12>& projection) {
    return projection[2] != 0 || projection[0] < 0 || projection[5] != -height_lift * projection[6];
}

/// Tests whether a tilt exposes at least one pixel of a rise painted
/// on one line. Looking along the slope hides it until a side or the
/// back comes into view.
bool hidden_faces(const std::array<float, 12>& projection) {
    const float exposed = (projection[6] + projection[5] / height_lift) * cell_edge;
    return exposed >= 1 || std::abs(projection[2]) > height_lift * projection[0] ||
           projection[5] < -projection[0];
}

/// Finds the foot of a straight wall where the height grid spreads its
/// back over several rows. Require a level floor, a parallel flat roof
/// and an abrupt drop on the painted side. Natural slopes keep their rise.
int32_t wall_foot(const GroundSource& source, int32_t column, int32_t row, int32_t height) {
    const auto width = static_cast<int32_t>(source.map_width);
    const auto rows = static_cast<int32_t>(source.map_height);
    const auto at = [&](int32_t x, int32_t z) {
        return static_cast<int32_t>(source.heights[static_cast<std::size_t>(z) * width + x]);
    };
    constexpr int32_t shortest_wall = 4 * cell_edge;
    constexpr int32_t limit = maximum_terrain_row_shift / cell_edge;
    const auto rising = [](int32_t rise) { return rise >= cell_edge / 2 && rise <= tile_edge; };
    if (row == 0 || row + 1 >= rows || !rising(height - at(column, row - 1)))
        return height;
    // The two outside columns can end a little below the roof. Follow
    // the matching rise just inside the corner to find the full profile.
    for (int32_t x : {column - 1, column + 1}) {
        if (x < 0 || x >= width || std::abs(at(x, row) - height) > cell_edge ||
            !rising(at(x, row) - at(x, row - 1)) || !rising(at(x, row + 1) - at(x, row)))
            continue;
        int32_t first = row - 1, last = row + 1;
        while (first > 0 && row - first < limit && rising(at(x, first) - at(x, first - 1)))
            --first;
        while (last + 1 < rows && last - first < limit && rising(at(x, last + 1) - at(x, last)))
            ++last;
        const auto floor = at(x, first);
        const auto roof = at(x, last);
        if (roof - floor < shortest_wall || first == 0 || at(x, first - 1) != floor ||
            at(column, first) != floor || std::abs(at(column, last) - roof) > cell_edge)
            continue;
        for (int32_t z = last + 1; z + 1 < rows && z - last <= limit && at(x, z) == roof; ++z)
            if (at(x, z + 1) == floor)
                return floor;
    }
    return height;
}

/// Samples the heights a frame's ground is drawn from as height_at samples
/// the map's.
float height_at(const GroundSource& source, int32_t x, int32_t y) {
    const auto column = std::clamp(x / cell_edge, 0, static_cast<int32_t>(source.map_width) - 1);
    const auto row = std::clamp(y / cell_edge, 0, static_cast<int32_t>(source.map_height) - 1);
    const auto index = static_cast<std::size_t>(row) * source.map_width + column;
    const auto& h = source.heights;
    const int32_t height = h[index];
    if (!hidden_faces(source.clip_projection))
        return static_cast<float>(height);
    // A lone high sample makes a needle. Keep the ridge below it.
    if (column > 0 && row > 0 && column + 1 < static_cast<int32_t>(source.map_width) &&
        row + 1 < static_cast<int32_t>(source.map_height)) {
        const int32_t shoulder = std::max(
            {h[index - 1], h[index + 1], h[index - source.map_width], h[index + source.map_width]}
        );
        if (height - shoulder >= cell_edge)
            return static_cast<float>(shoulder);
    }
    return static_cast<float>(wall_foot(source, column, row, height));
}

/// Returns the height the simulation gives the middle of a height cell, as
/// unit_movement::Terrain::height interpolates between the cell's corners,
/// in whole steps.
///
/// @param map the map, or the heights a frame's ground is drawn from
/// @param x the cell's left edge, in map pixels
/// @param y the cell's top edge
/// @return the height
template <typename Heights>
float cell_middle_height(const Heights& map, int32_t x, int32_t y) {
    constexpr int32_t half = cell_edge / 2;
    const auto corner = [&](int32_t dx, int32_t dy) {
        return static_cast<int32_t>(height_at(map, x + dx, y + dy));
    };
    const int32_t top = corner(0, 0) + (corner(cell_edge, 0) - corner(0, 0)) * half / cell_edge;
    const int32_t bottom = corner(0, cell_edge) +
                           (corner(cell_edge, cell_edge) - corner(0, cell_edge)) * half / cell_edge;
    return static_cast<float>(top + (bottom - top) * half / cell_edge);
}

/// Tells whether a height cell's corners lie off one plane, so that two
/// triangles across one diagonal would leave the ground the simulation
/// interpolates between them: up to a quarter of the twist away at the
/// middle. Such a cell is drawn as four triangles about its middle, at the
/// simulation's height there, which leaves it a sixteenth of the twist away
/// at most.
///
/// @param top_left the cell's top left corner's height
/// @param top_right its top right corner's
/// @param bottom_right its bottom right corner's
/// @param bottom_left its bottom left corner's
/// @return true when the corners do not lie in one plane
bool twisted_cell(float top_left, float top_right, float bottom_right, float bottom_left) {
    return top_left - top_right + bottom_right - bottom_left != 0.0F;
}

/// Makes room in a list for count items: a quarter more when it must
/// grow, so that a list that grows a little from frame to frame is not
/// moved each frame.
///
/// @param[in,out] list the list
/// @param count the items it is to hold
template <typename Item>
void reserve_room(std::vector<Item>& list, std::size_t count) {
    if (list.capacity() < count)
        list.reserve(count + count / 4);
}

/// Grows a list a share of the way to the items it is about to be filled
/// with, so that the frame that fills it need not find memory for them all.
///
/// @param[in,out] list the list; what it holds is not kept
/// @param count the items expected
template <typename Item>
void grow_towards(std::vector<Item>& list, std::size_t count) {
    constexpr std::size_t shares = 4;
    if (list.capacity() < count)
        list.clear();
    reserve_room(list, count);
    if (list.size() < count)
        list.resize(std::min(count, list.size() + count / shares + 1));
}

/// Adds a triangle fan after checking the frame's memory budget.
void polygon(Scene& scene, std::span<const Vertex> vertices) {
    if (vertices.size() < 3)
        return;
    if (scene.vertices.size() + (vertices.size() - 2) * 3 > maximum_vertices)
        throw GeometryFull();
    for (std::size_t corner = 1; corner + 1 < vertices.size(); ++corner)
        scene.vertices.insert(
            scene.vertices.end(), {vertices[0], vertices[corner], vertices[corner + 1]}
        );
}

/// A material a pass running beside the others did not find packed: only
/// the thread that builds the frame packs materials, in the passes' order,
/// so the pass stops at the draw that needs it (PassList::stopped).
class Unpacked : public std::exception {
  public:

    [[nodiscard]] const char* what() const noexcept override {
        return "experimental scene pass needs a material not yet packed";
    }
};

/// A scene pass at work: where it lists its triangles, and what it may do
/// with the atlas.
struct GroundIndices;

struct Pass {
    Scene& scene;   ///< the atlas and the frame's ground
    PassList& list; ///< where the pass lists its triangles
    /// The pass may pack materials: it runs on the thread that builds the
    /// frame, after the passes before it. Otherwise it only finds them, and
    /// one it does not find stops it (Unpacked).
    bool packing{};
    /// The frame's vertices listed before the list, which the geometry
    /// budget counts: none while the passes run at once, when the budget is
    /// held to as their lists are joined (PassList::peak).
    std::size_t listed_before{};
    /// The frame's ground triangles as the foundations leave them, which
    /// the cards standing up are lifted clear of.
    std::span<const Vertex> ground{};
    /// The ground's indices the bands of the cards standing up share, and
    /// the lock the first to need them lists them under; none for a pass
    /// that lists its own.
    GroundIndices* shared_ground{};
    std::mutex* ground_lock{};
};

/// Makes room in a pass's list for more vertices within the frame's
/// geometry budget, noting the most the list has held.
///
/// @param[in,out] pass the pass
/// @param count the vertices to be added
/// @return the list's vertices
std::vector<Vertex>& listing(Pass& pass, std::size_t count) {
    auto& list = pass.list;
    // The models the pass draws on the card count as the vertices they
    // would have listed.
    const std::size_t held = list.vertices.size() + list.cards.vertices + count;
    list.peak = std::max(list.peak, held);
    if (held > maximum_vertices - std::min(maximum_vertices, pass.listed_before))
        throw GeometryFull();
    return list.vertices;
}

/// Adds a triangle fan to a pass's list after checking the frame's memory budget.
void polygon(Pass& pass, std::span<const Vertex> vertices) {
    if (vertices.size() < 3)
        return;
    auto& listed = listing(pass, (vertices.size() - 2) * 3);
    for (std::size_t corner = 1; corner + 1 < vertices.size(); ++corner) {
        listed.push_back(vertices[0]);
        listed.push_back(vertices[corner]);
        listed.push_back(vertices[corner + 1]);
    }
}

/// Notes the draw a pass begins: should it stop in it (Unpacked), the draw
/// is listed again from the start.
///
/// @param[in,out] pass the pass
/// @param draw the draw's index among the pass's draws
void begin_draw(Pass& pass, std::size_t draw) {
    auto& list = pass.list;
    list.stopped = draw;
    list.draw_vertices = list.vertices.size();
    list.draw_translucent = list.translucent_vertices.size();
    list.draw_ranges = list.unit_ranges.size();
    list.draw_checked = list.checked.size();
    mark_cards(list.cards);
}

/// Adds completed unit emissions without changing any draw or budget state.
void add_body_counts(BodyLodCounts& into, const BodyLodCounts& from) noexcept {
    into.full_mesh_models += from.full_mesh_models;
    into.body_lod_models += from.body_lod_models;
    into.distance_markers += from.distance_markers;
    into.budget_markers += from.budget_markers;
    into.full_mesh_vertices += from.full_mesh_vertices;
    into.body_lod_vertices += from.body_lod_vertices;
    into.shadow_vertices += from.shadow_vertices;
}

/// Counts only geometry a completed canonical-unit draw actually retained.
class UnitEmission {
  public:

    /// @param pass the exclusive model or marker pass
    /// @param id complete canonical unit ID, or zero for scenery
    /// @param marker this draw selected a strategic or adaptive marker
    /// @param budget the marker was selected by geometry pressure
    UnitEmission(Pass& pass, uint16_t id, bool marker = false, bool budget = false) noexcept
        : list_(pass.list), id_(id), marker_(marker), budget_(budget),
          vertices_(list_.vertices.size() + list_.translucent_vertices.size()),
          card_vertices_(list_.cards.vertices), units_(list_.cards.units.size()),
          shadow_(list_.cards.cast_corners), exceptions_(std::uncaught_exceptions()) {}

    UnitEmission(const UnitEmission&) = delete;
    UnitEmission& operator=(const UnitEmission&) = delete;

    /// Commits telemetry only after material retries and ordinary fallbacks finish.
    ~UnitEmission() {
        if (id_ == 0 || std::uncaught_exceptions() != exceptions_)
            return;
        auto& counts = list_.body_lod_counts;
        counts.shadow_vertices += list_.cards.cast_corners - shadow_;
        // A draw in its type's group counts the corners the card draws.
        std::size_t listed = 0;
        for (std::size_t at = units_; at < list_.cards.units.size(); ++at)
            if (list_.cards.units[at].listed)
                listed += list_.cards.units[at].index_count;
        const auto count = list_.vertices.size() + list_.translucent_vertices.size() - vertices_ +
                           list_.cards.vertices - card_vertices_ + listed;
        if (count == 0)
            return;
        if (marker_) {
            if (budget_)
                ++counts.budget_markers;
            else
                ++counts.distance_markers;
            return;
        }
        bool coarse = false;
        for (std::size_t at = units_; at < list_.cards.units.size(); ++at)
            coarse |= list_.cards.units[at].body_lod && list_.cards.units[at].index_count != 0;
        if (coarse) {
            ++counts.body_lod_models;
            counts.body_lod_vertices += count;
        } else {
            ++counts.full_mesh_models;
            counts.full_mesh_vertices += count;
        }
    }

  private:

    PassList& list_;
    uint16_t id_{};
    bool marker_{}, budget_{};
    std::size_t vertices_{}, card_vertices_{}, units_{}, shadow_{};
    int exceptions_{};
};

/// Mixes eight bytes into a digest at once: every bit of the word reaches
/// every bit of the digest.
///
/// @param digest the digest so far
/// @param word the next eight bytes, or a value
/// @return the digest with the word mixed in
constexpr uint64_t mix_word(uint64_t digest, uint64_t word) {
    digest ^= std::rotl(word * digest_prime_2, 31) * digest_prime_1;
    return std::rotl(digest, 27) * digest_prime_1 + digest_prime_4;
}

/// Mixes bytes into a digest eight at a time, then the last few one by one.
///
/// @param digest the digest so far
/// @param bytes the bytes
/// @return the digest with the bytes mixed in
uint64_t mix_bytes(uint64_t digest, std::span<const uint8_t> bytes) {
    std::size_t at = 0;
    for (; at + sizeof(uint64_t) <= bytes.size(); at += sizeof(uint64_t)) {
        uint64_t word{};
        std::memcpy(&word, bytes.data() + at, sizeof(word));
        digest = mix_word(digest, word);
    }
    for (; at < bytes.size(); ++at)
        digest = std::rotl(digest ^ (bytes[at] * digest_prime_5), 11) * digest_prime_1;
    return digest;
}

/// @return the digest of a palette's bytes: the frame's own palette's
///     digest once taken this frame (Scene::frame_palette)
uint64_t palette_digest(const Scene& scene, const PaletteBytes& palette) {
    if (&palette == scene.frame_palette)
        return scene.frame_palette_digest;
    for (const auto& colours : scene.colours)
        if (&palette == &colours.palette)
            return colours.digest;
    return mix_bytes(hash_start, palette);
}

/// Finds the colours a kind of picture and a set take, among those the frame
/// was found to name (find_colours).
const FrameColours& colours_of(const Scene& scene, present::PictureUse use, uint8_t set) {
    for (const auto& colours : scene.colours)
        if (colours.use == use && colours.set == set)
            return colours;
    throw std::logic_error("a draw names colours its frame does not");
}

/// Takes the colours of a kind of picture and a set from the game, and makes
/// their shade rows' palettes where either differs from the last frame's.
///
/// @param in the frame
/// @param[in,out] scene the colours held
/// @param use the kind of picture
/// @param set the set the draw names
void take_colours(const Inputs& in, Scene& scene, present::PictureUse use, uint8_t set) {
    constexpr std::size_t rows = renderer_model_shading::shade_rows;
    present::ColourTables tables;
    if (in.profile != nullptr && in.profile->colours != nullptr)
        tables = in.profile->colours(in.profile->context, use, set);
    if (tables.palette.size() < in.palette->size()) {
        tables.palette = *in.palette;
        tables.shade = in.shade_table;
    }
    FrameColours* held = nullptr;
    for (auto& colours : scene.colours)
        if (colours.use == use && colours.set == set)
            held = &colours;
    if (held == nullptr) {
        held = &scene.colours.emplace_back();
        held->use = use;
        held->set = set;
    }
    std::copy_n(tables.palette.begin(), held->palette.size(), held->palette.begin());
    held->digest = mix_bytes(hash_start, held->palette);
    if (tables.shade.size() < rows * OA_PALETTE_COLORS) {
        held->shade.clear();
        return;
    }
    const auto table = tables.shade.first(rows * OA_PALETTE_COLORS);
    const uint64_t source = mix_bytes(held->digest, table);
    if (!held->shade.empty() && source == held->shade_source)
        return;
    held->shade.assign(table.begin(), table.end());
    held->shade_source = source;
    for (std::size_t row = 0; row < rows; ++row) {
        auto& shaded = held->shade_palettes[row];
        for (std::size_t index = 0; index < OA_PALETTE_COLORS; ++index)
            std::copy_n(
                held->palette.data() + table[row * OA_PALETTE_COLORS + index] * palette_entry_bytes,
                palette_entry_bytes,
                shaded.data() + index * palette_entry_bytes
            );
        held->shade_digests[row] = mix_bytes(hash_start, shaded);
    }
}

/// Finds the colours of everything the frame draws, before its passes run.
void find_colours(const Inputs& in, Scene& scene) {
    std::vector<std::pair<present::PictureUse, uint8_t>> named;
    const auto name = [&](present::PictureUse use, uint8_t set) {
        const std::pair both{use, set};
        if (std::find(named.begin(), named.end(), both) != named.end())
            return;
        named.push_back(both);
        take_colours(in, scene, use, set);
    };
    for (const auto& mesh : in.frame->meshes) {
        name(present::PictureUse::unit, mesh.colour_set);
        if (mesh.glow)
            name(present::PictureUse::unit, mesh.glow->colour_set);
    }
    for (const auto& shot : in.frame->projectiles)
        name(present::PictureUse::unit, shot.colour_set);
    for (const auto& sprite : in.frame->sprites)
        name(sprite.use, sprite.colour_set);
}

/// @return the rows of the atlas the materials kept from frame to frame
///     may take: all but the frame's own (Scene::frame_rows)
uint32_t kept_rows(const Scene& scene) {
    return scene.texture_height - std::min(scene.frame_rows, scene.texture_height);
}

/// The room the terrain leaves the other materials: least_material_room,
/// half again the area they took when last measured, or the room they
/// needed when the frame's own last overflowed its rows
/// (Scene::frame_material_room), whichever is most.
///
/// @param scene the atlas
/// @return the room, in texels of the atlas at its largest
uint64_t material_room(const Scene& scene) {
    return std::max({least_material_room, scene.material_area / 2 * 3, scene.frame_material_room});
}

/// Notes a rectangle's rows among those the frame uploads
/// (Scene::atlas_update), and the row on either side: a filtered material
/// samples the texels one beyond its edge, which must be on the card as
/// they are here, though an emptied atlas leaves the rows it was not packed
/// in again unsent.
///
/// @param scene the atlas
/// @param[in,out] first_row the first row the frame uploads
/// @param[in,out] end_row the row after the last
/// @param rect the rectangle written
void note_rows(const Scene& scene, uint32_t& first_row, uint32_t& end_row, const AtlasRect& rect) {
    first_row = std::min(first_row, rect.y - std::min(rect.y, 1U));
    end_row = std::max(end_row, std::min(rect.y + rect.height + 1, scene.texture_height));
}

/// @param scene the frame, for how much it reduces its pictures
/// @param edge a picture's width or height
/// @return the edge the atlas holds it at (Scene::coarseness)
uint32_t packed_edge(const Scene& scene, uint32_t edge) {
    return (edge + (1U << scene.coarseness) - 1) >> scene.coarseness;
}

/// The place where the atlas's rows take the next picture.
struct Shelf {
    uint32_t x{};
    uint32_t y{};
    uint32_t row_height{};

    /// Moves to the next row where the picture is too wide for this one.
    ///
    /// @param width the picture's width in the atlas
    /// @param height its height
    /// @param across the atlas's width
    /// @param rows the rows it may take
    /// @return false where the rows have no room for it
    [[nodiscard]] bool fits(uint32_t width, uint32_t height, uint32_t across, uint32_t rows) {
        if (x + width > across) {
            x = 0;
            y += row_height;
            row_height = 0;
        }
        return y + height <= rows;
    }

    /// Takes the picture that fits.
    void take(uint32_t width, uint32_t height) {
        x += width;
        row_height = std::max(row_height, height);
    }
};

/// The rows the pictures this frame packs under the ground take, shelved
/// across the atlas as the passes shelve them. A model the card draws is
/// left out: its picture is not in this atlas. None when the frame has no
/// such picture.
///
/// @param inputs the frame
/// @param scene the atlas, for the edge a picture is packed at
/// @return the rows those pictures take. A picture that does not fit is left
///     out and the rows already taken are what the ground stays clear of;
///     the whole atlas only when nothing could be placed
uint32_t picture_rows(const Inputs& inputs, const Scene& scene) {
    if (inputs.frame == nullptr)
        return 0;
    std::vector<std::pair<uint32_t, uint32_t>> pictures;
    const auto add = [&](int32_t width, int32_t height) {
        if (width <= 0 || height <= 0)
            return;
        const auto packed_width = packed_edge(scene, static_cast<uint32_t>(width));
        const auto packed_height = packed_edge(scene, static_cast<uint32_t>(height));
        if (packed_width == 0 || packed_height == 0 || packed_width > maximum_atlas_edge)
            return;
        pictures.emplace_back(packed_width, packed_height);
    };
    for (const auto& sprite : inputs.frame->sprites)
        if (sprite.frame != nullptr)
            add(sprite.frame->width, sprite.frame->height);
    const auto pack_model = [&](const present::scene::MeshDraw& mesh) {
        if (mesh.model == nullptr || !mesh.model->from_pack)
            return;
        // The card draws an unlit finished model from its own texture.
        const bool card = inputs.models_on_card && !mesh.lit && mesh.cover == nullptr &&
                          !mesh.silhouette && !mesh.glow && !(mesh.to_build > 0);
        if (card)
            return;
        std::vector<const present::scene::ColourPicture*> seen;
        for (const auto& object : mesh.model->objects)
            for (const auto& face : object.faces) {
                const auto* picture = face.colours;
                if (picture == nullptr || picture->texels == nullptr)
                    continue;
                if (std::find(seen.begin(), seen.end(), picture) != seen.end())
                    continue;
                seen.push_back(picture);
                add(picture->width, picture->height);
            }
    };
    for (const auto& mesh : inputs.frame->meshes) {
        pack_model(mesh);
        for (const auto& carried : mesh.carried)
            pack_model(carried);
    }
    Shelf rows;
    for (const auto& [width, height] : pictures) {
        if (!rows.fits(width, height, maximum_atlas_edge, maximum_atlas_edge)) {
            // The rows already taken are real. Reporting the whole atlas
            // made the ground plan ignore them, fill the atlas and halve
            // until the pictures were packed coarse.
            const uint32_t taken = rows.y + rows.row_height;
            return taken == 0 ? maximum_atlas_edge : taken;
        }
        rows.take(width, height);
    }
    return rows.y + rows.row_height;
}

/// Copies pictures on the drawing threads, a band of them at a time.
///
/// @param pool the drawing threads
/// @param count the pictures
/// @param copy copies the picture of an index, which no other writes
template <typename Copy>
void run_copies(platform::job_pool::Pool* pool, std::size_t count, Copy&& copy) {
    constexpr uint32_t band_pictures = 32;
    platform::job_pool::run_bands(
        pool,
        platform::job_pool::bands_of_rows(static_cast<uint32_t>(count), band_pictures),
        [&](uint32_t band) {
            const std::size_t first = std::size_t{band} * band_pictures;
            const std::size_t last = std::min(count, first + band_pictures);
            for (std::size_t index = first; index < last; ++index)
                copy(index);
        }
    );
}

/// Takes the texels of the pictures the last frame drew with
/// (Scene::last_used) from the atlas about to be emptied, once a build.
///
/// @param[in,out] scene the atlas
/// @param pool the drawing threads
void hold_texels(Scene& scene, platform::job_pool::Pool* pool) {
    auto& held = scene.held_texels;
    if (held.taken)
        return;
    held.taken = true;
    held.coarseness = scene.coarseness;
    std::vector<std::pair<AtlasRect, std::size_t>> copies;
    std::size_t bytes = 0;
    for (const auto& use : scene.last_used) {
        const bool installed =
            use.kind == MaterialUseKind::installed || use.kind == MaterialUseKind::needed;
        const auto& packed = installed ? scene.installed_faces : scene.materials;
        auto found = packed.find(use.digest);
        if (found == packed.end()) {
            // One of the last frame's own, in its rows.
            found = held.frame_materials.find(use.digest);
            if (use.kind != MaterialUseKind::effect || found == held.frame_materials.end())
                continue;
        }
        const auto& rect = found->second;
        if (rect.width != 0 &&
            (installed ? held.installed_faces : held.materials)
                .try_emplace(use.digest, HeldTexels::Place{bytes, rect.width, rect.height})
                .second) {
            copies.emplace_back(rect, bytes);
            bytes += static_cast<std::size_t>(rect.width) * rect.height * channels;
        }
    }
    held.texels = std::make_shared_for_overwrite<uint8_t[]>(bytes);
    run_copies(pool, copies.size(), [&](std::size_t index) {
        const auto& [rect, first] = copies[index];
        const std::size_t row_bytes = static_cast<std::size_t>(rect.width) * channels;
        for (uint32_t row = 0; row < rect.height; ++row)
            std::memcpy(
                held.texels.get() + first + row * row_bytes,
                scene.texture_rgba.data() +
                    (static_cast<std::size_t>(rect.y + row) * scene.texture_width + rect.x) *
                        channels,
                row_bytes
            );
    });
}

/// @param scene the atlas
/// @param installed the picture is one of Scene::installed_faces
/// @param digest its key there, or among Scene::materials
/// @param width its width in the atlas
/// @param height its height there
/// @return the texels it had before the atlas was emptied (hold_texels), or
///     null where they were not held, or are held at another size
const uint8_t*
texels_held(const Scene& scene, bool installed, uint64_t digest, uint32_t width, uint32_t height) {
    const auto& held = scene.held_texels;
    if (!held.taken || held.coarseness != scene.coarseness)
        return nullptr;
    const auto& places = installed ? held.installed_faces : held.materials;
    const auto found = places.find(digest);
    if (found == places.end() || found->second.width != width || found->second.height != height)
        return nullptr;
    return held.texels.get() + found->second.first;
}

/// Puts a picture's held texels back into the atlas.
///
/// @param[in,out] scene the atlas
/// @param texels the texels (texels_held)
/// @param rect the picture's new place
void put_back_texels(Scene& scene, const uint8_t* texels, const AtlasRect& rect) {
    const std::size_t row_bytes = static_cast<std::size_t>(rect.width) * channels;
    for (uint32_t row = 0; row < rect.height; ++row)
        std::memcpy(
            scene.texture_rgba.data() +
                (static_cast<std::size_t>(rect.y + row) * scene.texture_width + rect.x) * channels,
            texels + row * row_bytes,
            row_bytes
        );
}

/// Where a picture's texels are written.
struct TexelRows {
    uint8_t* first{};        ///< its first texel
    std::size_t row_bytes{}; ///< from one row to the next
};

/// Averages a picture into the smaller rectangle that holds it, each colour
/// weighted by how much its texel covers.
///
/// @param[in,out] scene the atlas
/// @param rect the rectangle
/// @param texels the picture, packed red, green, blue, alpha
/// @param width its width
/// @param height its height
/// @param hard a texel covers wholly or not at all: one covered by half or
///     more covers
void write_average(
    Scene& scene,
    const AtlasRect& rect,
    std::span<const uint8_t> texels,
    uint32_t width,
    uint32_t height,
    bool hard
) {
    const uint32_t step = 1U << scene.coarseness;
    for (uint32_t y = 0; y < rect.height; ++y)
        for (uint32_t x = 0; x < rect.width; ++x) {
            const uint32_t right = std::min(width, (x + 1) * step);
            const uint32_t bottom = std::min(height, (y + 1) * step);
            std::array<uint32_t, 3> plain{};
            std::array<uint32_t, 3> weighted{};
            uint32_t alpha = 0;
            uint32_t count = 0;
            for (uint32_t row = y * step; row < bottom; ++row)
                for (uint32_t column = x * step; column < right; ++column, ++count) {
                    const auto* texel =
                        texels.data() + (static_cast<std::size_t>(row) * width + column) * channels;
                    for (std::size_t channel = 0; channel < plain.size(); ++channel) {
                        plain[channel] += texel[channel];
                        weighted[channel] += uint32_t{texel[channel]} * texel[3];
                    }
                    alpha += texel[3];
                }
            auto* out = scene.texture_rgba.data() +
                        (static_cast<std::size_t>(rect.y + y) * scene.texture_width + rect.x + x) *
                            channels;
            const bool clear = hard && alpha * 2 < count * 255;
            for (std::size_t channel = 0; channel < plain.size(); ++channel)
                out[channel] = static_cast<uint8_t>(
                    clear        ? 0
                    : alpha != 0 ? (weighted[channel] + alpha / 2) / alpha
                                 : (plain[channel] + count / 2) / count
                );
            out[3] = static_cast<uint8_t>(clear ? 0 : hard ? 255 : (alpha + count / 2) / count);
        }
}

/// Writes a picture into the rectangle that holds it: as it is, or averaged
/// where the frame reduces its pictures (Scene::coarseness).
///
/// @param[in,out] scene the atlas
/// @param rect the rectangle
/// @param width the picture's own width
/// @param height its height
/// @param hard its texels cover wholly or not at all (write_average)
/// @param write writes the picture at its own size, given a TexelRows
template <typename Write>
void write_picture(
    Scene& scene, const AtlasRect& rect, uint32_t width, uint32_t height, bool hard, Write write
) {
    if (rect.width == width && rect.height == height) {
        write(
            TexelRows{
                scene.texture_rgba.data() +
                    (static_cast<std::size_t>(rect.y) * scene.texture_width + rect.x) * channels,
                static_cast<std::size_t>(scene.texture_width) * channels
            }
        );
        return;
    }
    std::vector<uint8_t> whole(static_cast<std::size_t>(width) * height * channels);
    write(TexelRows{whole.data(), static_cast<std::size_t>(width) * channels});
    write_average(scene, rect, whole, width, height, hard);
}

/// Writes a black material's texels: black, and opaque where covered or
/// as much as the coverage says.
///
/// @param target where the material goes
/// @param width its width
/// @param height its height
/// @param pixels its palette indices, read where it has no coverage
/// @param coverage each texel's coverage, zero where clear, or none
/// @param transparent the index of a clear pixel where it has no coverage
/// @param alpha_coverage the coverage is each texel's alpha
void write_black(
    const TexelRows& target,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> coverage,
    int32_t transparent,
    bool alpha_coverage
) {
    for (uint32_t y = 0; y < height; ++y) {
        auto* row = target.first + y * target.row_bytes;
        for (uint32_t x = 0; x < width; ++x) {
            const auto source = static_cast<std::size_t>(y) * width + x;
            const bool covered =
                coverage.empty() ? pixels[source] != transparent : coverage[source] != 0;
            row[x * channels] = row[x * channels + 1] = row[x * channels + 2] = 0;
            row[x * channels + 3] = static_cast<uint8_t>(
                alpha_coverage && !coverage.empty() ? coverage[source] : (covered ? 255 : 0)
            );
        }
    }
}

/// The part of material_digest the palette has no part in: the whole
/// digest of a black material, and what the palette's digest is mixed into
/// for any other.
uint64_t material_content_digest(
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> coverage,
    int32_t transparent,
    Fog fog,
    bool light_mask,
    FlashStrength flash_strength,
    bool alpha_coverage
) {
    const std::size_t count = static_cast<std::size_t>(width) * height;
    const bool black = fog == Fog::black && !light_mask;
    uint64_t digest = hash_start;
    digest = mix_word(digest, width);
    digest = mix_word(digest, height);
    digest = mix_word(digest, static_cast<uint64_t>(fog));
    digest = mix_word(digest, light_mask);
    digest = mix_word(digest, alpha_coverage);
    if (light_mask)
        digest = mix_word(digest, static_cast<uint64_t>(flash_strength));
    if (!black || coverage.empty()) {
        digest = mix_word(digest, static_cast<uint64_t>(transparent + 1));
        digest = mix_bytes(digest, pixels.first(count));
    }
    return mix_bytes(digest, coverage);
}

/// The digest material() looks a material up by. A black material
/// (Fog::black, no light mask) is black whatever the palette: it is shared
/// by every material of its size whose texels are covered alike, keyed on
/// its coverage alone where it has one.
uint64_t material_digest(
    const Scene& scene,
    const PaletteBytes& palette,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> coverage,
    int32_t transparent,
    Fog fog,
    bool light_mask,
    FlashStrength flash_strength,
    bool alpha_coverage
) {
    const uint64_t digest = material_content_digest(
        width,
        height,
        pixels,
        coverage,
        transparent,
        fog,
        light_mask,
        flash_strength,
        alpha_coverage
    );
    // A palette change must invalidate the cached material colours too.
    if (fog == Fog::black && !light_mask)
        return digest;
    return mix_word(digest, palette_digest(scene, palette));
}

/// Writes exactly the palette, coverage, fog and flash representation of a material.
/// @param target where the material goes
/// @param width its width
/// @param height its height
/// @param palette its palette bytes
/// @param pixels its row-major indices
/// @param coverage its row-major coverage, or empty for its transparent index
/// @param transparent its transparent index, or minus one for none
/// @param fog its material fog mode
/// @param light_mask its indices name flash light-table rows
/// @param flash_strength the flash brightness choice
/// @param alpha_coverage its coverage bytes hold alpha values
void write_material(
    const TexelRows& target,
    uint32_t width,
    uint32_t height,
    const PaletteBytes& palette,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> coverage,
    int32_t transparent,
    Fog fog,
    bool light_mask,
    FlashStrength flash_strength,
    bool alpha_coverage
) {
    const bool black = fog == Fog::black && !light_mask;
    if (black)
        write_black(target, width, height, pixels, coverage, transparent, alpha_coverage);
    for (uint32_t y = 0; y < height && !black; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const auto source = static_cast<std::size_t>(y) * width + x;
            auto* texel = target.first + y * target.row_bytes + x * channels;
            const auto color = static_cast<std::size_t>(pixels[source]) * palette_entry_bytes;
            const bool covered =
                coverage.empty() ? pixels[source] != transparent : coverage[source] != 0;
            for (std::size_t channel = 0; channel < 3; ++channel) {
                uint8_t value = palette[color + channel];
                if (fog == Fog::grey)
                    value = static_cast<uint8_t>(
                        (uint32_t{palette[color]} + palette[color + 1] + palette[color + 2]) / 6
                    );
                if (fog == Fog::black)
                    value = 0;
                texel[channel] = value;
            }
            texel[3] = static_cast<uint8_t>(
                alpha_coverage && !coverage.empty() ? coverage[source] : (covered ? 255 : 0)
            );
            // Transparent texels carry zero RGB so filtered effect edges interpolate premultiplied colour.
            if (!covered)
                std::fill_n(texel, 3, 0);
            if (light_mask) {
                // Flash bytes name light-table rows, not palette colours. The
                // spatial pass approximates relighting with a translucent mask.
                constexpr float maximum_flash_opacity = 0.55F;
                const float white = present::scene::flash_white_level(flash_strength);
                const int32_t row = pixels[source] - present::shade_ramp_base;
                const bool valid = covered && row >= 0 && row < present::ramp_table_rows;
                const int32_t strength = flash_strength == FlashStrength::reduced ? row / 2 : row;
                const float alpha =
                    !valid ? 0.0F
                    : white > 0.0F
                        ? white * static_cast<float>(row) / present::scene::flash_white_shares
                        : maximum_flash_opacity * strength / (present::ramp_table_rows - 1);
                std::fill_n(texel, 3, 255);
                texel[3] = static_cast<uint8_t>(std::lround(alpha * 255));
            }
        }
    }
}

std::optional<AtlasRect> material_square(Scene& scene, uint32_t width, uint32_t height);

/// Notes a picture placed in the material rows, whose texels are written
/// apart.
///
/// @param[in,out] scene the atlas
/// @param shelf the rows as found for the picture (Shelf::fits), before it
///     is taken
/// @param rect the picture's place in them
/// @param kind which persistent material the timers count
void take_rows(Scene& scene, Shelf shelf, const AtlasRect& rect, bench_timers::MaterialKind kind) {
    const uint32_t rows_before = scene.next_y + scene.row_height;
    shelf.take(rect.width, rect.height);
    scene.next_x = shelf.x;
    scene.next_y = shelf.y;
    scene.row_height = shelf.row_height;
    const uint32_t rows_after = shelf.y + shelf.row_height;
    const uint32_t rows = rows_after - std::min(rows_before, rows_after);
    const uint64_t area = uint64_t{rect.width} * rect.height;
    scene.packed_material_area += area;
    scene.packed_material_rows += rows;
    bench_timers::count_persistent_material(kind, area, uint64_t{rows} * scene.texture_width);
    ++scene.texture_revision;
    note_rows(scene, scene.atlas_update.first_row, scene.atlas_update.end_row, rect);
}

/// Places one picture in the material rows, or in a terrain square where a
/// moving camera's frame finds the rows full (Scene::moving_packing).
///
/// The writer fills the rectangle. The refusal runs when the picture does
/// not fit: too large for the atlas, or past the rows with no square. The
/// place is then empty. Counters move before that, as a palette material's
/// do when it throws.
///
/// @param[in,out] pass the pass that packs
/// @param[in,out] kept the rectangles already placed, keyed by digest
/// @param digest the picture's key in kept
/// @param width the picture's width
/// @param height its height
/// @param kind which persistent material the timers count
/// @param write fills the rectangle in the atlas
/// @param refuse runs when the picture does not fit; oversize is true when
///     it is larger than the atlas
/// @return the rectangle, or none when refuse returned
template <typename Write, typename Refuse>
std::optional<AtlasRect> place_kept_material(
    Pass& pass,
    std::unordered_map<uint64_t, AtlasRect>& kept,
    uint64_t digest,
    uint32_t width,
    uint32_t height,
    bench_timers::MaterialKind kind,
    Write write,
    Refuse refuse
) {
    auto& scene = pass.scene;
    ++pass.list.materials_packed;
    pass.list.texels_packed += uint64_t{width} * height;
    if (width > scene.texture_width || height > scene.texture_height) {
        refuse(true);
        return std::nullopt;
    }
    Shelf shelf{scene.next_x, scene.next_y, scene.row_height};
    // Past the rows, a moving camera's material takes a terrain square.
    std::optional<AtlasRect> square;
    if (!shelf.fits(width, height, scene.texture_width, kept_rows(scene))) {
        if (scene.moving_packing)
            square = material_square(scene, width, height);
        if (!square) {
            refuse(false);
            return std::nullopt;
        }
    }
    const AtlasRect rect{square ? square->x : shelf.x, square ? square->y : shelf.y, width, height};
    if (const auto* held =
            texels_held(scene, &kept == &scene.installed_faces, digest, width, height))
        put_back_texels(scene, held, rect);
    else
        write(rect);
    kept.emplace(digest, rect);
    if (!square) {
        take_rows(scene, shelf, rect, kind);
        return rect;
    }
    const uint64_t area = uint64_t{width} * height;
    scene.packed_material_area += area;
    bench_timers::count_persistent_material(kind, area, 0);
    ++scene.texture_revision;
    scene.atlas_update.regions.push_back({rect.x, rect.y, rect.width, rect.height});
    return rect;
}

/// Packs palette pixels with coverage and fog, sharing identical materials
/// (material_digest), in the rows, or in a terrain square where a moving
/// camera's frame finds the rows full (Scene::moving_packing). A pass that
/// may not pack (Pass::packing) only finds them.
AtlasRect material(
    Pass& pass,
    const PaletteBytes& palette,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> coverage,
    int32_t transparent,
    Fog fog,
    bool light_mask = false,
    FlashStrength flash_strength = FlashStrength::full,
    bool alpha_coverage = false,
    bench_timers::MaterialKind kind = bench_timers::MaterialKind::surface
) {
    auto& scene = pass.scene;
    const std::size_t count = static_cast<std::size_t>(width) * height;
    if (width == 0 || height == 0 || pixels.size() < count ||
        (!coverage.empty() && coverage.size() < count))
        throw std::runtime_error("experimental scene received an invalid material");
    if (!coverage.empty())
        coverage = coverage.first(count);
    const uint64_t digest = material_digest(
        scene,
        palette,
        width,
        height,
        pixels,
        coverage,
        transparent,
        fog,
        light_mask,
        flash_strength,
        alpha_coverage
    );
    const MaterialUse use{digest, width, height, MaterialUseKind::palette};
    if (const auto found = scene.materials.find(digest); found != scene.materials.end()) {
        pass.list.used.push_back(use);
        return found->second;
    }
    if (!pass.packing)
        throw Unpacked();
    const auto placed = place_kept_material(
        pass,
        scene.materials,
        digest,
        packed_edge(scene, width),
        packed_edge(scene, height),
        kind,
        [&](const AtlasRect& rect) {
            write_picture(
                scene,
                rect,
                width,
                height,
                !light_mask && !alpha_coverage,
                [&](const TexelRows& target) {
                    write_material(
                        target,
                        width,
                        height,
                        palette,
                        pixels,
                        coverage,
                        transparent,
                        fog,
                        light_mask,
                        flash_strength,
                        alpha_coverage
                    );
                }
            );
        },
        [&](bool oversize) {
            if (oversize)
                throw std::runtime_error("experimental material is larger than its atlas");
            throw AtlasFull(packed_edge(scene, height));
        }
    );
    pass.list.used.push_back(use);
    return placed.value();
}

/// The digest a frame's own material is found by: material_digest of a
/// black material of its coverage, which no palette changes.
///
/// @param scene the frame
/// @param palette the frame's palette
/// @param width the material's width
/// @param height its height
/// @param coverage each texel's coverage, zero where clear
/// @param alpha_coverage the coverage is each texel's alpha
/// @return the digest
uint64_t frame_material_digest(
    const Scene& scene,
    const PaletteBytes& palette,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> coverage,
    bool alpha_coverage
) {
    return material_digest(
        scene,
        palette,
        width,
        height,
        coverage,
        coverage,
        -1,
        Fog::black,
        false,
        FlashStrength::full,
        alpha_coverage
    );
}

/// Writes a shadow's texels: black, covering as its coverage says.
///
/// @param[in,out] scene the atlas
/// @param rect the shadow's place
/// @param width its own width
/// @param height its height
/// @param coverage where it covers, or how much
/// @param alpha_coverage the coverage is an alpha
void write_shadow_texels(
    Scene& scene,
    const AtlasRect& rect,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> coverage,
    bool alpha_coverage
) {
    write_picture(scene, rect, width, height, !alpha_coverage, [&](const TexelRows& target) {
        write_black(target, width, height, coverage, coverage, -1, alpha_coverage);
    });
}

/// Writes a frame's own material into the rows kept for them, noting its
/// rows among those the frame uploads.
///
/// @param[in,out] scene the atlas
/// @param rect where the material goes
/// @param width the material's width
/// @param height its height
/// @param coverage each texel's coverage, zero where clear
/// @param alpha_coverage the coverage is each texel's alpha
void write_frame_material(
    Scene& scene,
    const AtlasRect& rect,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> coverage,
    bool alpha_coverage
) {
    write_shadow_texels(scene, rect, width, height, coverage, alpha_coverage);
    ++scene.texture_revision;
    note_rows(scene, scene.atlas_update.frame_first_row, scene.atlas_update.frame_end_row, rect);
}

/// Tries the frame's reserved rows without spilling into persistent storage.
/// @param[in,out] pass the calling thread's packing pass
/// @param[in,out] frame the frame's shared skyline and previous order
/// @param digest the exact material digest
/// @param width the material's texel width
/// @param height its texel height
/// @param[out] written its bytes differ from the rectangle's previous contents
/// @return its frame-local rectangle, or nothing when its rows cannot hold it
std::optional<AtlasRect> frame_rectangle(
    Pass& pass, FramePacking& frame, uint64_t digest, uint32_t width, uint32_t height, bool& written
) {
    auto& scene = pass.scene;
    width = packed_edge(scene, width);
    height = packed_edge(scene, height);
    written = false;
    uint32_t x = frame.next_x;
    uint32_t y = frame.next_y;
    uint32_t row_height = frame.row_height;
    if (x + width > scene.texture_width) {
        x = 0;
        y += row_height;
        row_height = 0;
    }
    frame.row_demand = std::max(frame.row_demand, y + height);
    if (width > scene.texture_width || y + height > scene.frame_rows ||
        scene.frame_rows >= scene.texture_height)
        return std::nullopt;
    ++pass.list.materials_packed;
    pass.list.texels_packed += uint64_t{width} * height;
    frame.next_x = x + width;
    frame.next_y = y;
    frame.row_height = std::max(row_height, height);
    const AtlasRect rect{x, kept_rows(scene) + y, width, height};
    frame.materials.emplace(digest, rect);
    const std::size_t index = frame.packed++;
    if (index < frame.order.size() && frame.order[index] == digest)
        return rect;
    frame.order.resize(index);
    frame.order.push_back(digest);
    written = true;
    return rect;
}

/// Packs a black material that changes from frame to frame, the shadow a
/// unit casts from its picture, into the rows kept for the frame's own
/// materials (Scene::frame_rows); with the other materials when those rows
/// are full or there are none.
///
/// @param[in,out] pass the pass packing it, which may stop here when the
///     material goes with the others (Unpacked)
/// @param[in,out] frame the frame's own materials packed so far
/// @param digest the material's digest (frame_material_digest)
/// @param width the material's width
/// @param height its height
/// @param coverage each texel's coverage, zero where clear
/// @param alpha_coverage the coverage is each texel's alpha; otherwise a
///     covered texel is opaque
/// @param[out] written the material is new in the rows: its texels are to
///     be written there (write_frame_material), as the caller does
/// @return the material's rectangle, good for this frame
AtlasRect frame_material(
    Pass& pass,
    FramePacking& frame,
    uint64_t digest,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> coverage,
    bool alpha_coverage,
    bool& written
) {
    auto& scene = pass.scene;
    written = false;
    const std::size_t count = static_cast<std::size_t>(width) * height;
    if (width == 0 || height == 0 || coverage.size() < count)
        throw std::runtime_error("experimental scene received an invalid material");
    coverage = coverage.first(count);
    if (const auto found = frame.materials.find(digest); found != frame.materials.end())
        return found->second;
    const uint64_t area = uint64_t{packed_edge(scene, width)} * packed_edge(scene, height);
    frame.material_area += area;
    if (const auto rect = frame_rectangle(pass, frame, digest, width, height, written))
        return *rect;
    frame.spilled_area += area;
    // Measured with the frame's own materials, not twice.
    const uint64_t packed = scene.packed_material_area;
    const auto rect = material(
        pass,
        *scene.frame_palette,
        width,
        height,
        coverage,
        coverage,
        -1,
        Fog::black,
        false,
        FlashStrength::full,
        alpha_coverage,
        bench_timers::MaterialKind::shadow
    );
    scene.packed_material_area = packed;
    return rect;
}

/// One point on a terrain triangle, in painted coordinates and world height.
struct GroundPoint {
    float x{};
    float y{};
    float height{};
    float brightness{1};
    float row_shift{};    ///< texture displacement on an exposed bank
    float drawn_height{}; ///< height after easing a high plain into the rim
    float bank_offset{};  ///< shift to the centre of the available grain
    float fine_shift{};   ///< short folds across a narrow strip of paint
    float column_shift{}; ///< displacement along that strip
};

/// A triangle clipped to a tile and a height band has at most nine corners.
template <typename Point>
struct GroundPiece {
    std::array<Point, 10> points{};
    std::size_t count{};
};

using GroundPolygon = GroundPiece<GroundPoint>;

/// Clip one convex triangle fragment without allocating transient storage.
template <typename Point>
GroundPiece<Point> clip_ground_fixed(
    const GroundPiece<Point>& source,
    bool horizontal,
    float edge,
    bool greater,
    bool elevation = false
) {
    const auto coordinate = [=](const Point& p) {
        return elevation ? p.height : horizontal ? p.x : p.y;
    };
    // Most fragments lie wholly on the side that is kept, as they are.
    const std::span corners(source.points.data(), source.count);
    if (std::ranges::all_of(corners, [&](const Point& p) {
            return greater ? coordinate(p) >= edge : coordinate(p) <= edge;
        }))
        return source;
    GroundPiece<Point> result{};
    auto previous = source.points[source.count - 1];
    bool previous_inside = greater ? coordinate(previous) >= edge : coordinate(previous) <= edge;
    for (std::size_t index = 0; index < source.count; ++index) {
        const auto& current = source.points[index];
        const bool inside = greater ? coordinate(current) >= edge : coordinate(current) <= edge;
        if (inside != previous_inside) {
            const float t =
                (edge - coordinate(previous)) / (coordinate(current) - coordinate(previous));
            auto& intersection = result.points[result.count++];
            intersection.x = std::lerp(previous.x, current.x, t);
            intersection.y = std::lerp(previous.y, current.y, t);
            intersection.height = std::lerp(previous.height, current.height, t);
            if constexpr (requires { intersection.brightness; }) {
                intersection.brightness = std::lerp(previous.brightness, current.brightness, t);
                intersection.row_shift = std::lerp(previous.row_shift, current.row_shift, t);
                intersection.drawn_height =
                    std::lerp(previous.drawn_height, current.drawn_height, t);
                intersection.bank_offset = std::lerp(previous.bank_offset, current.bank_offset, t);
                intersection.fine_shift = std::lerp(previous.fine_shift, current.fine_shift, t);
                intersection.column_shift =
                    std::lerp(previous.column_shift, current.column_shift, t);
            }
            (elevation ? intersection.height : horizontal ? intersection.x : intersection.y) = edge;
        }
        if (inside)
            result.points[result.count++] = current;
        previous = current;
        previous_inside = inside;
    }
    return result;
}

/// The squares a frame packs its terrain tiles into: full squares, unless
/// the tiles it draws need more room than the atlas has.
struct TerrainPlan {
    /// Each tile key's square where any is smaller than full.
    std::unordered_map<uint64_t, uint32_t> squares{};
    /// The square of a tile the survey did not foresee.
    uint32_t fallback{full_terrain_square};
    /// The larger of the two sizes, the nearest tiles' square: full where
    /// every tile fits.
    uint32_t larger{full_terrain_square};
    /// The camera is moving, or has not yet settled
    /// (Inputs::tiles_hold_while_moving): each tile keeps any square no
    /// more than one size smaller than its own, and a tile packed takes the
    /// size below the larger, which it keeps however near it comes.
    bool holding{};
    /// A camera that has moved has settled (Scene::moving_packing): each
    /// tile takes the plan's square, neither smaller nor larger, the detail
    /// it would have had had the camera never moved.
    bool exact{};

    /// @param key a tile key, as the terrain pass makes it
    /// @return the edge of the square the plan gives it
    [[nodiscard]] uint32_t square(uint64_t key) const {
        const auto found = squares.find(key);
        return found == squares.end() ? fallback : found->second;
    }

    /// @param key a tile key, as the terrain pass makes it
    /// @return the edge of the least square it may keep
    [[nodiscard]] uint32_t least(uint64_t key) const {
        const uint32_t edge = square(key);
        return holding && !squares.empty() ? std::max(edge / 2, smallest_terrain_square) : edge;
    }

    /// @param key a tile key, as the terrain pass makes it
    /// @return the edge of the square to pack it into
    [[nodiscard]] uint32_t packed(uint64_t key) const {
        // A moving view still has room for full tiles when the whole
        // survey fits. Mixing half tiles among them leaves visible seams.
        return holding && !squares.empty() ? std::max(larger / 2, smallest_terrain_square)
                                           : square(key);
    }

    /// @param key a tile key, as the terrain pass makes it
    /// @param edge the edge of a square it is packed in
    /// @return true when it may keep that square
    [[nodiscard]] bool keeps(uint64_t key, uint32_t edge) const {
        return exact && !holding ? edge == square(key) : edge >= least(key);
    }

    /// Tells whether a ground being drawn may take a tile as it is packed.
    /// A moving camera's takes it at least as large as it packs a new one.
    /// The view may have grown nearer since the tile was packed smaller, and
    /// tiles like it, outgrowing their squares one after another, would each
    /// have the whole ground drawn again in a frame of its own.
    ///
    /// @param key a tile key, as the terrain pass makes it
    /// @param edge the edge of the square it is packed in
    /// @return true when the ground may take it in that square
    [[nodiscard]] bool takes(uint64_t key, uint32_t edge) const {
        return keeps(key, edge) && (!holding || squares.empty() || edge >= packed(key));
    }
};

/// @return the spare squares of a terrain square's edge
///     (Scene::spare_terrain_squares)
std::vector<AtlasRect>& spare_terrain_squares(Scene& scene, uint32_t edge) {
    return scene.spare_terrain_squares.at(
        static_cast<std::size_t>(std::countr_zero(full_terrain_square / edge))
    );
}

/// @return a square's key in Scene::split_terrain_squares
uint64_t split_square_key(uint32_t x, uint32_t y, uint32_t edge) {
    return (uint64_t{x} << 32) | (uint64_t{y} << 8) | edge;
}

/// Finds the split square a terrain square smaller than full is a quarter
/// of: the one split square of twice its edge among the four that would
/// hold it.
///
/// @param scene the split squares
/// @param square the quarter
/// @return the split square's entry, or the end of the split squares; and
///     the quarter's bit in it
std::pair<std::unordered_map<uint64_t, uint8_t>::iterator, uint8_t>
split_parent(Scene& scene, const AtlasRect& square) {
    const uint32_t edge = square.width;
    for (uint32_t row = 0; row < 2; ++row)
        for (uint32_t column = 0; column < 2; ++column) {
            if (square.x < column * edge || square.y < row * edge)
                continue;
            const auto found = scene.split_terrain_squares.find(
                split_square_key(square.x - column * edge, square.y - row * edge, edge * 2)
            );
            if (found != scene.split_terrain_squares.end())
                return {found, static_cast<uint8_t>(1U << (row * 2 + column))};
        }
    return {scene.split_terrain_squares.end(), 0};
}

/// Takes a square of the atlas for a terrain material: a spare one of its
/// size when there is one; otherwise a full square from the rows as every
/// other material is packed, and a smaller one as a quarter of a square
/// split for its size, so that small squares waste no rows.
///
/// @param[in,out] scene the atlas and its spare squares
/// @param edge the square's edge: full_terrain_square or a power of two
///     down to smallest_terrain_square
/// @param rows whether a full square may be taken from the rows; otherwise
///     only spare squares are
/// @param left_rows the rows a square from the rows leaves the other
///     materials at least
/// @return the square, or none when there is no room left for it
std::optional<AtlasRect>
take_terrain_square(Scene& scene, uint32_t edge, bool rows, uint32_t left_rows = 0) {
    auto& spare = spare_terrain_squares(scene, edge);
    if (!spare.empty()) {
        const auto square = spare.back();
        spare.pop_back();
        if (edge < full_terrain_square) {
            const auto [parent, quarter] = split_parent(scene, square);
            if (parent != scene.split_terrain_squares.end())
                parent->second &= static_cast<uint8_t>(~quarter);
        }
        return square;
    }
    if (edge >= full_terrain_square) {
        if (!rows)
            return std::nullopt;
        uint32_t x = scene.next_x;
        uint32_t y = scene.next_y;
        uint32_t row_height = scene.row_height;
        if (x + full_terrain_square > scene.texture_width) {
            x = 0;
            y += row_height;
            row_height = 0;
        }
        if (y + full_terrain_square + left_rows > kept_rows(scene))
            return std::nullopt;
        scene.next_x = x + full_terrain_square;
        scene.next_y = y;
        scene.row_height = std::max(row_height, full_terrain_square);
        return AtlasRect{x, y, full_terrain_square, full_terrain_square};
    }
    const auto parent = take_terrain_square(scene, edge * 2, rows, left_rows);
    if (!parent)
        return std::nullopt;
    // Every quarter but the first is spare.
    constexpr uint8_t first_quarter = 1;
    scene.split_terrain_squares[split_square_key(parent->x, parent->y, parent->width)] =
        all_quarters & ~first_quarter;
    spare.push_back({parent->x + edge, parent->y + edge, edge, edge});
    spare.push_back({parent->x, parent->y + edge, edge, edge});
    spare.push_back({parent->x + edge, parent->y, edge, edge});
    return AtlasRect{parent->x, parent->y, edge, edge};
}

/// Gives a terrain material's square back, to be packed again: to the
/// spare squares of its size, or, when the other three quarters of the
/// square it was split from are spare too, that square whole, as far up as
/// that goes. No triangle the frame draws or the kept ground holds may
/// still sample it.
///
/// @param[in,out] scene the spare and split squares
/// @param square the square
void give_back_terrain_square(Scene& scene, AtlasRect square) {
    while (square.width < full_terrain_square) {
        auto& spare = spare_terrain_squares(scene, square.width);
        const auto [parent, quarter] = split_parent(scene, square);
        if (parent == scene.split_terrain_squares.end() ||
            (parent->second | quarter) != all_quarters) {
            if (parent != scene.split_terrain_squares.end())
                parent->second |= quarter;
            spare.push_back(square);
            return;
        }
        // The other three quarters, the spare squares of this edge inside
        // the split square, make it whole with this one.
        const uint32_t edge = square.width * 2;
        const AtlasRect whole{
            static_cast<uint32_t>(parent->first >> 32),
            static_cast<uint32_t>(parent->first >> 8) & 0xFFFFFFU,
            edge,
            edge
        };
        std::erase_if(spare, [&](const AtlasRect& quarter_square) {
            return quarter_square.x >= whole.x && quarter_square.x < whole.x + edge &&
                   quarter_square.y >= whole.y && quarter_square.y < whole.y + edge;
        });
        scene.split_terrain_squares.erase(parent);
        square = whole;
    }
    spare_terrain_squares(scene, full_terrain_square).push_back(square);
}

/// Drops the terrain materials that no terrain pass since the given one
/// has drawn, giving their squares back (give_back_terrain_square).
///
/// @param[in,out] scene the terrain materials and spare squares
/// @param since the pass (Scene::terrain_passes); a material last drawn by
///     an earlier one is dropped
/// @return true when any was dropped
bool drop_terrain_materials(Scene& scene, uint64_t since) {
    bool dropped = false;
    for (auto entry = scene.terrain_materials.begin(); entry != scene.terrain_materials.end();) {
        if (entry->second.drawn >= since) {
            ++entry;
            continue;
        }
        give_back_terrain_square(scene, entry->second.rectangle);
        entry = scene.terrain_materials.erase(entry);
        dropped = true;
    }
    return dropped;
}

/// The atlas rows a moving camera's terrain leaves the other materials
/// while it can make room of its own (MovingRoom): the room the terrain's
/// plan leaves them (material_room), in whole rows.
///
/// @param scene the atlas
/// @return the rows
uint32_t moving_material_rows(const Scene& scene) {
    if (scene.texture_width == 0)
        return scene.texture_height;
    const uint64_t room = material_room(scene);
    return static_cast<uint32_t>(std::min<uint64_t>(
        scene.texture_height, (room + scene.texture_width - 1) / scene.texture_width
    ));
}

/// How a moving camera's ground finds room for its tiles in the atlas
/// (terrain_square), when it replaces the kept ground: every tile it draws
/// is marked drawn by it before any is packed, so that any other tile may
/// give its square back. Once the rows it leaves the other materials are
/// all it could take, the tiles that have left the picture give their
/// squares back, then its own tiles held in larger squares than the moving
/// camera packs them into, to be packed again at that size, before it
/// takes those rows too.
struct MovingRoom {
    const TerrainPlan& plan;
    std::span<const uint64_t> tiles; ///< the ground's tile keys, in the order it draws them
    std::size_t next_tile{};         ///< the next of them that may give its square back
    /// The tiles that gave their squares back, to be packed again.
    std::vector<uint64_t> unpacked{};
    uint32_t material_rows{}; ///< the atlas rows left to the other materials
    /// The terrain pass that last dropped the tiles this ground does not draw.
    uint64_t dropped_unseen{};
    /// The ground is packed ahead of the frame that takes it, while the kept
    /// ground still draws, whose tiles keep their squares (AheadFull).
    bool ahead{};
    /// For a ground packed ahead, the tiles the kept ground draws.
    const std::unordered_set<uint64_t>* kept_tiles{};
};

/// Gives back the square of the next tile of a moving camera's ground held
/// in a larger square than the moving camera packs it into, for it to be
/// packed again at that size (MovingRoom::unpacked).
///
/// @param[in,out] scene the terrain materials and spare squares
/// @param[in,out] room the ground's tiles
/// @return true when a tile gave its square back
bool unpack_larger_tile(Scene& scene, MovingRoom& room) {
    while (room.next_tile < room.tiles.size()) {
        const uint64_t key = room.tiles[room.next_tile++];
        const auto cached = scene.terrain_materials.find(key);
        if (cached == scene.terrain_materials.end() ||
            cached->second.rectangle.width <= room.plan.packed(key) ||
            (room.kept_tiles && room.kept_tiles->contains(key)))
            continue;
        give_back_terrain_square(scene, cached->second.rectangle);
        scene.terrain_materials.erase(cached);
        room.unpacked.push_back(key);
        return true;
    }
    return false;
}

/// Takes whole spare terrain squares side by side, a block of them, from
/// the first spare square that is the block's top left corner.
///
/// @param[in,out] scene the spare squares
/// @param across the squares across
/// @param down the squares down
/// @return the block, or none
std::optional<AtlasRect> take_spare_block(Scene& scene, uint32_t across, uint32_t down) {
    auto& spare = spare_terrain_squares(scene, full_terrain_square);
    const auto place = [](uint32_t x, uint32_t y) { return (uint64_t{x} << 32) | y; };
    std::unordered_set<uint64_t> spare_places;
    for (const auto& square : spare)
        spare_places.insert(place(square.x, square.y));
    for (const auto& corner : spare) {
        bool whole = true;
        for (uint32_t row = 0; row < down && whole; ++row)
            for (uint32_t column = 0; column < across && whole; ++column)
                whole = spare_places.contains(place(
                    corner.x + column * full_terrain_square, corner.y + row * full_terrain_square
                ));
        if (!whole)
            continue;
        const AtlasRect block{
            corner.x, corner.y, across * full_terrain_square, down * full_terrain_square
        };
        std::erase_if(spare, [&](const AtlasRect& square) {
            return square.x >= block.x && square.x < block.x + block.width && square.y >= block.y &&
                   square.y < block.y + block.height;
        });
        return block;
    }
    return std::nullopt;
}

/// Takes terrain squares for a material that finds the rows full while the
/// camera moves (Scene::moving_packing): a spare square large enough, or a
/// block of whole spare squares side by side for a larger material, or the
/// same given back by the tiles neither the frame's ground nor a ground
/// packed ahead of it draws. They hold the material until the atlas is emptied.
///
/// @param[in,out] scene the spare squares and terrain materials
/// @param width the material's width
/// @param height its height
/// @return the square or block, or none when there is none for it
std::optional<AtlasRect> material_square(Scene& scene, uint32_t width, uint32_t height) {
    const uint32_t size = std::max(width, height);
    const auto take = [&]() -> std::optional<AtlasRect> {
        if (size > full_terrain_square)
            return take_spare_block(
                scene,
                (width + full_terrain_square - 1) / full_terrain_square,
                (height + full_terrain_square - 1) / full_terrain_square
            );
        uint32_t edge = smallest_terrain_square;
        while (edge < size)
            edge *= 2;
        return take_terrain_square(scene, edge, false);
    };
    auto square = take();
    if (!square && drop_terrain_materials(scene, scene.ground_pass))
        square = take();
    return square;
}

/// Takes a square of the atlas for a terrain material (take_terrain_square),
/// keeping the rows for the other materials while the terrain can make room
/// of its own: a spare square; else one given back by the tiles neither this
/// terrain pass nor the last has drawn; else one from the rows; else one
/// given back by the tiles this pass has not drawn yet. The frame draws none
/// of the tiles that give their squares back, nor does the kept ground,
/// which this pass draws again; none gives its square back while a kept
/// ground may still be taken (Scene::ground_kept). A moving camera's
/// ground (MovingRoom) leaves the other materials rows while it can make
/// room of its own: from the tiles it does not draw, then by packing its
/// tiles held in larger squares again at the moving camera's size. One
/// packed ahead, while the kept ground draws, gives back only squares
/// neither ground draws and leaves the other materials their rows
/// (AheadFull).
///
/// @param[in,out] scene the atlas, its spare squares and the terrain
///     materials
/// @param edge the square's edge
/// @param moving how a moving camera's ground finds room; none for a
///     settled camera's
/// @return the square
/// @throws AtlasFull when the atlas has no room left for it
/// @throws AheadFull when a ground packed ahead finds none without the kept
///     ground's
AtlasRect terrain_square(Scene& scene, uint32_t edge, MovingRoom* moving) {
    const uint64_t pass = scene.terrain_passes;
    auto square = take_terrain_square(scene, edge, false);
    // Tiles drawn by neither pass cannot be drawn by this one until it ends.
    if (!square && !scene.ground_kept && scene.stale_terrain_dropped != pass) {
        scene.stale_terrain_dropped = pass;
        if (drop_terrain_materials(scene, pass - 1))
            square = take_terrain_square(scene, edge, false);
    }
    // One packed ahead, while the kept ground draws, from the tiles neither
    // draws.
    if (moving && moving->ahead && !square && moving->dropped_unseen != pass) {
        moving->dropped_unseen = pass;
        if (drop_terrain_materials(scene, scene.ground_pass))
            square = take_terrain_square(scene, edge, false);
    }
    if (!square)
        square = take_terrain_square(scene, edge, true, moving ? moving->material_rows : 0);
    // A moving camera's ground, having marked every tile it draws, makes
    // room of its own before it takes the rows left to the other materials:
    // first from the tiles that have left the picture, then from its own
    // held in larger squares than it packs into; one packed ahead, from its
    // own the kept ground does not draw, and it leaves those rows.
    if (moving && !moving->ahead && !square && moving->dropped_unseen != pass) {
        moving->dropped_unseen = pass;
        if (drop_terrain_materials(scene, pass))
            square = take_terrain_square(scene, edge, false);
    }
    while (!square && moving && unpack_larger_tile(scene, *moving))
        square = take_terrain_square(scene, edge, false);
    if (!square && moving && !moving->ahead)
        square = take_terrain_square(scene, edge, true);
    // One packed ahead, last, from all but a quarter of the rows left to
    // the other materials, which take spare terrain squares once the rows
    // are full (material_square).
    if (!square && moving && moving->ahead)
        square = take_terrain_square(scene, edge, true, moving->material_rows / 4);
    if (!square && !scene.ground_kept && drop_terrain_materials(scene, pass))
        square = take_terrain_square(scene, edge, true);
    if (!square && moving && moving->ahead)
        throw AheadFull();
    if (!square)
        throw AtlasFull();
    return *square;
}

/// A terrain tile packed into a square whose texels are written after the
/// tiles before it are packed (write_terrain_fills).
struct TerrainFill {
    uint64_t key{};   ///< the tile's key
    AtlasRect rect{}; ///< its square
    Fog fog{};
};

/// Writes a terrain tile's colour and classic grey palettes with
/// independently clamped mip chains into its square of the atlas, and
/// nothing else, so that tiles in squares apart may be written at once.
/// A full square holds the tile's 32 pixels; a smaller one starts its chain
/// at a smaller level, each level averaged from the whole tile as a full
/// square's same level is.
///
/// @param[out] texture the atlas's texels
/// @param texture_width the atlas's width
/// @param palette the tile's colours
/// @param grey the colours of ground out of sight
/// @param pixels the tile's palette indices
/// @param fog black for undiscovered ground
/// @param rect the square, whose top left levels are its edge / 2 pixels wide
/// @param covering the tile's own colours, drawn in place of its indices
///     (covering_tile) in sight and out of it; null for none
void terrain_texels(
    uint8_t* texture,
    uint32_t texture_width,
    const PaletteBytes& palette,
    const PaletteBytes& grey,
    std::span<const uint8_t> pixels,
    Fog fog,
    AtlasRect rect,
    const uint8_t* covering
) {
    const uint32_t detail = rect.width / 2;
    const auto pixel_at = [&](uint32_t x, uint32_t y) {
        return texture +
               (static_cast<std::size_t>(rect.y + y) * texture_width + rect.x + x) * channels;
    };
    // The sums of each block of the tile's pixels, a channel at a time: a
    // level's blocks are made of four of the level above's, so each level
    // is summed from the last at a quarter of the work of summing the
    // pixels again. The sums are whole, so every level rounds exactly as
    // the mean of its pixels.
    constexpr std::size_t tile_pixels = static_cast<std::size_t>(tile_edge) * tile_edge;
    std::array<uint32_t, tile_pixels * channels> sums{};
    for (uint32_t variant = 0; variant < 2; ++variant) {
        const auto& colours = variant == 0 ? palette : grey;
        const uint32_t origin = variant * detail;
        const auto colour_at = [&](std::size_t pixel) {
            return covering != nullptr ? covering + pixel * channels
                                       : colours.data() + static_cast<std::size_t>(pixels[pixel]) *
                                                              palette_entry_bytes;
        };
        // The sums hold blocks of 2^shift pixels, blocks of them across: of a
        // pixel each, or of four where every level is of larger blocks.
        const bool halved = detail <= tile_edge / 2;
        auto blocks = static_cast<uint32_t>(halved ? tile_edge / 2 : tile_edge);
        uint32_t shift = halved ? 2 : 0;
        if (fog == Fog::black) {
            for (std::size_t block = 0; block < std::size_t{blocks} * blocks; ++block) {
                std::fill_n(&sums[block * channels], 3, 0);
                sums[block * channels + 3] = uint32_t{255} << shift;
            }
        } else if (halved) {
            for (std::size_t y = 0; y < blocks; ++y)
                for (std::size_t x = 0; x < blocks; ++x) {
                    const std::size_t pixel = (2 * y * tile_edge) + 2 * x;
                    const auto* const a = colour_at(pixel);
                    const auto* const b = colour_at(pixel + 1);
                    const auto* const c = colour_at(pixel + tile_edge);
                    const auto* const d = colour_at(pixel + tile_edge + 1);
                    auto* const sum = &sums[(y * blocks + x) * channels];
                    for (uint32_t channel = 0; channel < 3; ++channel)
                        sum[channel] = uint32_t{a[channel]} + b[channel] + c[channel] + d[channel];
                    sum[3] = uint32_t{255} << shift;
                }
        } else {
            for (std::size_t pixel = 0; pixel < tile_pixels; ++pixel) {
                std::copy_n(colour_at(pixel), 3, &sums[pixel * channels]);
                sums[pixel * channels + 3] = 255;
            }
        }
        uint32_t row = 0;
        for (uint32_t level = detail; level != 0; level /= 2) {
            while (blocks > level) {
                const uint32_t half = blocks / 2;
                const std::size_t across = static_cast<std::size_t>(blocks) * channels;
                for (uint32_t y = 0; y < half; ++y)
                    for (uint32_t x = 0; x < half; ++x) {
                        const uint32_t* const from =
                            &sums[2 * y * across + std::size_t{2} * x * channels];
                        std::array<uint32_t, channels> sum;
                        for (uint32_t channel = 0; channel < channels; ++channel)
                            sum[channel] = from[channel] + from[channels + channel] +
                                           from[across + channel] +
                                           from[across + channels + channel];
                        // Written in place: block (x, y) lies at or before
                        // the four it is summed from.
                        std::copy_n(
                            sum.data(),
                            channels,
                            &sums[(static_cast<std::size_t>(y) * half + x) * channels]
                        );
                    }
                blocks = half;
                shift += 2;
            }
            const uint32_t half_block = (uint32_t{1} << shift) / 2;
            for (uint32_t y = 0; y < level; ++y)
                for (uint32_t x = 0; x < level; ++x) {
                    auto* out = pixel_at(origin + x, row + y);
                    for (uint32_t channel = 0; channel < channels; ++channel)
                        out[channel] = static_cast<uint8_t>(
                            (sums[(static_cast<std::size_t>(y) * level + x) * channels + channel] +
                             half_block) >>
                            shift
                        );
                }
            row += level;
        }
    }
}

/// Packs a terrain tile into a square of the atlas (terrain_square) and
/// writes its texels (terrain_texels), or leaves them to be written with
/// the tiles packed after it.
///
/// @param[in,out] scene the atlas
/// @param palette the tile's colours
/// @param grey the colours of ground out of sight
/// @param pixels the tile's palette indices
/// @param covering the tile's colours in place of them (terrain_texels)
/// @param fog black for undiscovered ground
/// @param edge the square's edge, full_terrain_square or smaller
/// @param moving how a moving camera's ground finds room (terrain_square)
/// @param[out] fills where the tile's texels are left to be written, with
///     its key; none writes them now
/// @param key the tile's key
/// @return the square, whose top left levels are edge / 2 pixels wide
AtlasRect terrain_material(
    Scene& scene,
    const PaletteBytes& palette,
    const PaletteBytes& grey,
    std::span<const uint8_t> pixels,
    const uint8_t* covering,
    Fog fog,
    uint32_t edge = full_terrain_square,
    MovingRoom* moving = nullptr,
    std::vector<TerrainFill>* fills = nullptr,
    uint64_t key = 0
) {
    bench_timers::count_terrain_square();
    const std::array cursor{scene.next_x, scene.next_y};
    const AtlasRect rect = terrain_square(scene, edge, moving);
    if (fills)
        fills->push_back({key, rect, fog});
    else
        terrain_texels(
            scene.texture_rgba.data(),
            scene.texture_width,
            palette,
            grey,
            pixels,
            fog,
            rect,
            covering
        );
    ++scene.texture_revision;
    // A spare square, anywhere in the atlas, is uploaded alone; one cut from
    // the rows with the rows packed this frame.
    if (cursor == std::array{scene.next_x, scene.next_y}) {
        scene.atlas_update.regions.push_back({rect.x, rect.y, rect.width, rect.height});
        return rect;
    }
    note_rows(scene, scene.atlas_update.first_row, scene.atlas_update.end_row, rect);
    return rect;
}

/// The tile key of a painted tile position: its tile, and black for
/// undiscovered ground, as the terrain pass packs it.
uint64_t terrain_tile_key(const Inputs& in, int32_t tile_x, int32_t tile_y) {
    const auto& map = *in.map;
    const auto tile = map.tile_indices.at(
        static_cast<std::size_t>(tile_y / tile_edge) * map.tile_width + tile_x / tile_edge
    );
    const auto fog = wholly_black(in.sight, tile_x, tile_y) ? Fog::black : Fog::seen;
    return static_cast<uint64_t>(tile) * 3 + static_cast<uint64_t>(fog);
}

/// The painted rectangle the terrain pass draws, in map pixels: whole cells
/// from the left and top, and as far below as the highest ground lifts.
struct TerrainCrop {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// @param map the map
/// @param left the painted rectangle's least map x
/// @param top its least painted row
/// @param right its greatest map x
/// @param bottom its greatest painted row
/// @return the terrain pass's crop of the painted rectangle
TerrainCrop
terrain_crop(const TerrainGrid& map, int32_t left, int32_t top, int32_t right, int32_t bottom) {
    const int32_t width = static_cast<int32_t>(map.attribute_width) * cell_edge;
    const int32_t height = static_cast<int32_t>(map.attribute_height) * cell_edge;
    return {
        std::clamp(left, 0, width) / cell_edge * cell_edge,
        std::clamp(top, 0, height) / cell_edge * cell_edge,
        std::clamp(right, 0, width),
        std::clamp(bottom + maximum_terrain_row_shift, 0, height)
    };
}

TerrainCrop terrain_crop(const Inputs& in) {
    return terrain_crop(*in.map, in.left, in.top, in.right, in.bottom);
}

/// How far beyond the picture's edges, in its pixels, the terrain pass still
/// draws ground: what lies near the picture, such as the ground under an
/// explosion's card that reaches into it, keeps its ground.
constexpr float screen_ground_margin = 128;

/// How much further beyond the picture's edges a moving camera's ground is
/// drawn, as a share of the picture's larger side: the frames after it take
/// that ground while their pictures move no further (Scene::ground_vertices).
constexpr float moving_ground_margin_share = 0.1F;

/// The least of that margin drawn where the whole does not fit the frame's
/// geometry budget (Scene::moving_margin_part); ground that leaves no room
/// for this much is drawn no wider than the picture.
constexpr float least_margin_part = 0.25F;

/// Tells whether a box of ground lies wholly beyond the picture, more than
/// margin pixels past one of its edges. Every triangle the terrain pass
/// draws in the box lies inside it, so none of them would show. Without the
/// picture's size (clip_width or clip_height zero) no ground is left out.
///
/// @param m the picture's projection
/// @param clip_width the picture's width
/// @param clip_height its height
/// @param left the box's least map x
/// @param top its least map z (row)
/// @param right its greatest map x
/// @param bottom its greatest map z
/// @param low the least height in the box
/// @param high the greatest
/// @param margin the pixels beyond the picture's edges still drawn
/// @return true when the box lies wholly beyond the picture
bool ground_off_screen(
    const std::array<float, 12>& m,
    uint32_t clip_width,
    uint32_t clip_height,
    float left,
    float top,
    float right,
    float bottom,
    float low,
    float high,
    float margin
) {
    if (clip_width == 0 || clip_height == 0)
        return false;
    // An affine row's least and greatest value over the box.
    const auto span = [&](std::size_t row) {
        const float x0 = m[row] * left, x1 = m[row] * right;
        const float h0 = m[row + 1] * low, h1 = m[row + 1] * high;
        const float z0 = m[row + 2] * top, z1 = m[row + 2] * bottom;
        return std::array{
            std::min(x0, x1) + std::min(h0, h1) + std::min(z0, z1) + m[row + 3],
            std::max(x0, x1) + std::max(h0, h1) + std::max(z0, z1) + m[row + 3]
        };
    };
    const auto across = span(0);
    const auto down = span(4);
    // A bound that is not a number fails every test, and its box is kept.
    return across[1] < -margin || across[0] > static_cast<float>(clip_width) + margin ||
           down[1] < -margin || down[0] > static_cast<float>(clip_height) + margin;
}

/// ground_off_screen for the frame's own picture.
bool ground_off_screen(
    const Inputs& in,
    float left,
    float top,
    float right,
    float bottom,
    float low,
    float high,
    float margin = screen_ground_margin
) {
    return ground_off_screen(
        in.clip_projection,
        in.clip_width,
        in.clip_height,
        left,
        top,
        right,
        bottom,
        low,
        high,
        margin
    );
}

/// The crop of a picture widened by margin pixels beyond its edges, past
/// screen_ground_margin: the painted rectangle in which any ground drawn
/// within that margin lies, as the runtime crops the picture itself.
///
/// @param map the map
/// @param projection the picture's projection
/// @param clip_width the picture's width
/// @param clip_height its height
/// @param margin the pixels the picture is widened by
/// @return the widened crop, or none when the picture cannot be bounded
std::optional<TerrainCrop> widened_bounds(
    const TerrainGrid& map,
    const std::array<float, 12>& projection,
    uint32_t clip_width,
    uint32_t clip_height,
    float margin
) {
    const float widening = screen_ground_margin + margin;
    // The picture widened: its origin moved up and left by the widening.
    auto widened = projection;
    widened[3] += widening;
    widened[7] += widening;
    renderer_live_camera::TerrainBounds bounds{};
    constexpr float crop_margin = 2 * cell_edge;
    if (!renderer_live_camera::visible_terrain_bounds(
            widened,
            static_cast<float>(clip_width) + 2 * widening,
            static_cast<float>(clip_height) + 2 * widening,
            crop_margin,
            bounds
        ))
        return std::nullopt;
    const auto width = static_cast<float>(map.attribute_width * cell_edge);
    const auto height = static_cast<float>(map.attribute_height * cell_edge);
    return terrain_crop(
        map,
        static_cast<int32_t>(std::clamp(std::floor(bounds.min_x), 0.0F, width)),
        static_cast<int32_t>(std::clamp(std::floor(bounds.min_y), 0.0F, height)),
        static_cast<int32_t>(std::clamp(std::ceil(bounds.max_x), 0.0F, width)),
        static_cast<int32_t>(std::clamp(std::ceil(bounds.max_y), 0.0F, height))
    );
}

/// The crop of the frame's picture widened by margin pixels
/// (widened_bounds), and at least the frame's own crop.
///
/// @param in the frame and its picture
/// @param margin the pixels the picture is widened by
/// @return the widened crop, or none when the picture cannot be bounded
std::optional<TerrainCrop> widened_crop(const Inputs& in, float margin) {
    const auto bounds =
        widened_bounds(*in.map, in.clip_projection, in.clip_width, in.clip_height, margin);
    if (!bounds)
        return std::nullopt;
    const auto& wide = *bounds;
    const auto crop = terrain_crop(in);
    return TerrainCrop{
        std::min(crop.left, wide.left),
        std::min(crop.top, wide.top),
        std::max(crop.right, wide.right),
        std::max(crop.bottom, wide.bottom)
    };
}

/// Surveys the tiles the terrain pass will draw: for each height cell of
/// the crop, every tile its painted rows reach, as the pass clips its
/// triangles to tiles. Returns nothing when even every painted tile
/// position in reach would fit in full squares.
///
/// @param in the frame
/// @param room the atlas area the terrain may take
/// @return each tile key once, nearest the camera first
std::vector<TileDemand> measure_terrain_demand(const Inputs& in, uint64_t room) {
    const auto& map = *in.map;
    const auto crop = terrain_crop(in);
    std::vector<TileDemand> demand;
    if (crop.right <= crop.left || crop.bottom <= crop.top)
        return demand;
    constexpr uint64_t full_area = uint64_t{full_terrain_square} * full_terrain_square;
    const auto reach =
        static_cast<uint64_t>((crop.right - crop.left) / tile_edge + 2) *
        static_cast<uint64_t>((crop.bottom - crop.top + maximum_terrain_row_shift) / tile_edge + 2);
    if (reach * full_area <= room)
        return demand;
    const int32_t columns = static_cast<int32_t>(map.tile_width);
    const int32_t rows = static_cast<int32_t>(map.tile_height);
    constexpr float unreached = -std::numeric_limits<float>::infinity();
    std::vector<float> nearest(static_cast<std::size_t>(columns) * rows, unreached);
    const auto& m = in.clip_projection;
    for (int32_t y = crop.top; y < crop.bottom; y += cell_edge)
        for (int32_t x = crop.left; x < crop.right; x += cell_edge) {
            const std::array corners{
                height_at(map, x, y),
                height_at(map, x + cell_edge, y),
                height_at(map, x + cell_edge, y + cell_edge),
                height_at(map, x, y + cell_edge)
            };
            const auto [low, high] = std::minmax_element(corners.begin(), corners.end());
            const float top = static_cast<float>(y) - *high * height_lift;
            const float bottom = static_cast<float>(y + cell_edge) - *low * height_lift;
            const int32_t column = x / tile_edge;
            const int32_t first = std::max(0, static_cast<int32_t>(std::floor(top / tile_edge)));
            const int32_t last = std::min(
                rows, std::max(first + 1, static_cast<int32_t>(std::ceil(bottom / tile_edge)))
            );
            if (column >= columns)
                continue;
            const float middle = (*low + *high) * 0.5F;
            const float depth = m[8] * (static_cast<float>(x) + cell_edge * 0.5F) + m[9] * middle +
                                m[10] * (static_cast<float>(y) + cell_edge * 0.5F) + m[11];
            for (int32_t row = first; row < last; ++row) {
                auto& point = nearest[static_cast<std::size_t>(row) * columns + column];
                point = std::max(point, depth);
            }
        }
    std::unordered_map<uint64_t, std::size_t> found;
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t column = 0; column < columns; ++column) {
            const float depth = nearest[static_cast<std::size_t>(row) * columns + column];
            if (depth == unreached)
                continue;
            const auto key = terrain_tile_key(in, column * tile_edge, row * tile_edge);
            const auto [entry, added] = found.try_emplace(key, demand.size());
            if (added)
                demand.push_back({key, depth});
            else
                demand[entry->second].nearest = std::max(demand[entry->second].nearest, depth);
        }
    std::sort(demand.begin(), demand.end(), [](const TileDemand& a, const TileDemand& b) {
        return a.nearest != b.nearest ? a.nearest > b.nearest : a.key < b.key;
    });
    return demand;
}

/// Returns the bounded bytes needed to retain the survey's exact sources.
/// @param map the height and tile grids
/// @return source bytes, or none when they exceed the retained storage limit
std::optional<std::size_t> terrain_demand_source_bytes(const TerrainGrid& map) {
    constexpr std::size_t room = TerrainDemandCache::storage_limit - sizeof(TerrainDemandCache);
    const uint64_t heights = uint64_t{map.attribute_width} * map.attribute_height;
    const uint64_t tiles = uint64_t{map.tile_width} * map.tile_height;
    constexpr std::size_t tile_bytes = sizeof(uint32_t) + sizeof(uint8_t);
    if (heights > room || tiles > (room - heights) / tile_bytes)
        return std::nullopt;
    return static_cast<std::size_t>(heights + tiles * tile_bytes);
}

/// Names every scalar that the survey's depth and source reads depend on.
/// @param in the frame's map and projection
/// @param crop the painted rectangle surveyed
/// @return the scalar sources, with exact projection and rounding settings
TerrainDemandKey terrain_demand_key(const Inputs& in, const TerrainCrop& crop) {
    const auto& map = *in.map;
    const auto control = base::float_precision::save_float_control();
    return {
        map.context,
        {map.attribute_width, map.attribute_height, map.tile_width, map.tile_height},
        {crop.left, crop.top, crop.right, crop.bottom},
        {std::bit_cast<uint32_t>(in.clip_projection[8]),
         std::bit_cast<uint32_t>(in.clip_projection[9]),
         std::bit_cast<uint32_t>(in.clip_projection[10]),
         std::bit_cast<uint32_t>(in.clip_projection[11])},
        {control.older_unit, control.vector_unit, control.arm_unit}
    };
}

/// Tells which tiles of one of the map's rows are black all over
/// (wholly_black), where ground never mapped is black.
///
/// @param in the frame, whose mapping rule is on
/// @param cells the fog of each of its sight cells (Scene::sight_fog)
/// @param row the row of tiles
/// @param[out] black a byte for each tile across: 1 for a black one
void black_tiles(
    const Inputs& in, std::span<const uint8_t> cells, uint32_t row, std::vector<uint8_t>& black
) {
    static_assert(tile_edge == present::world_renderer::fog_cell_pixels);
    const std::size_t tiles = in.map->tile_width;
    const auto width = static_cast<std::size_t>(std::max(in.sight.width, 0));
    const auto height = static_cast<std::size_t>(std::max(in.sight.height, 0));
    black.assign(tiles, 1);
    if (width == 0 || row >= height)
        return;
    // A tile is black unless the fog shows some of it or of one beside it,
    // and no ground is known past the sight's cells.
    const std::size_t across = std::min(tiles, width);
    for (std::size_t line = row - std::min(row, 1U); line < std::min<std::size_t>(row + 2, height);
         ++line) {
        const auto* fog = cells.data() + line * width;
        constexpr auto unknown = static_cast<uint8_t>(Fog::black);
        for (std::size_t column = 0; column < across; ++column)
            black[column] &= static_cast<uint8_t>(fog[column] == unknown);
        for (std::size_t column = 1; column < across; ++column)
            black[column] &= static_cast<uint8_t>(fog[column - 1] == unknown);
        for (std::size_t column = 0; column < std::min(across, width - 1); ++column)
            black[column] &= static_cast<uint8_t>(fog[column + 1] == unknown);
    }
}

/// Compares every owned height, tile and black-fog byte before a survey reuse.
/// @param cache the retained survey and source bytes
/// @param in the frame's current sources
/// @param cells the fog of each of its sight cells (Scene::sight_fog)
/// @param key the current scalar sources
/// @param source_bytes the current source byte count
/// @return true when the retained survey was measured from these exact sources
bool terrain_demand_matches(
    const TerrainDemandCache& cache,
    const Inputs& in,
    std::span<const uint8_t> cells,
    const TerrainDemandKey& key,
    std::size_t source_bytes
) {
    if (!cache.valid || cache.key != key || cache.source.size() != source_bytes)
        return false;
    const auto& map = *in.map;
    const auto heights = static_cast<std::size_t>(map.attribute_width) * map.attribute_height;
    for (std::size_t cell = 0; cell < heights; ++cell)
        if (cache.source[cell] != map.heights[cell])
            return false;
    const auto tiles = static_cast<std::size_t>(map.tile_width) * map.tile_height;
    const auto tile_bytes = tiles * sizeof(uint32_t);
    if (std::memcmp(cache.source.data() + heights, map.tile_indices.data(), tile_bytes) != 0)
        return false;
    const auto* black = cache.source.data() + heights + tile_bytes;
    if (!in.sight.mapping)
        return std::all_of(black, black + tiles, [](uint8_t value) { return value == 0; });
    std::vector<uint8_t> now;
    for (uint32_t row = 0; row < map.tile_height; ++row) {
        black_tiles(in, cells, row, now);
        if (!std::equal(now.begin(), now.end(), black + std::size_t{row} * map.tile_width))
            return false;
    }
    return true;
}

/// Retains one exact survey when its complete owned storage fits the limit.
/// @param[in,out] cache the bounded survey storage
/// @param in the frame's current sources
/// @param cells the fog of each of its sight cells (Scene::sight_fog)
/// @param key the scalar sources measured
/// @param source_bytes the current source byte count
/// @param demand the measured tile keys and depths
void remember_terrain_demand(
    TerrainDemandCache& cache,
    const Inputs& in,
    std::span<const uint8_t> cells,
    const TerrainDemandKey& key,
    std::size_t source_bytes,
    std::span<const TileDemand> demand
) {
    constexpr std::size_t room = TerrainDemandCache::storage_limit - sizeof(TerrainDemandCache);
    if (source_bytes > room || demand.size() > (room - source_bytes) / sizeof(TileDemand))
        return;
    // Release the old entry before allocating its replacement. The ordinary
    // measured result stays with the caller even if the optional copy fails.
    cache = {};
    try {
        cache.source.resize(source_bytes);
        cache.demand.assign(demand.begin(), demand.end());
        if (cache.storage_bytes() > TerrainDemandCache::storage_limit) {
            cache = {};
            return;
        }
        const auto& map = *in.map;
        const auto heights = static_cast<std::size_t>(map.attribute_width) * map.attribute_height;
        for (std::size_t cell = 0; cell < heights; ++cell)
            cache.source[cell] = map.heights[cell];
        const auto tiles = static_cast<std::size_t>(map.tile_width) * map.tile_height;
        const auto tile_bytes = tiles * sizeof(uint32_t);
        std::memcpy(cache.source.data() + heights, map.tile_indices.data(), tile_bytes);
        auto* black = cache.source.data() + heights + tile_bytes;
        if (!in.sight.mapping)
            std::fill_n(black, tiles, uint8_t{0});
        else {
            std::vector<uint8_t> line;
            for (uint32_t row = 0; row < map.tile_height; ++row) {
                black_tiles(in, cells, row, line);
                std::ranges::copy(line, black + std::size_t{row} * map.tile_width);
            }
        }
        cache.key = key;
        cache.valid = true;
    } catch (const std::bad_alloc&) {
        cache = {};
    }
}

/// Reuses a survey only after its exact sources have been compared afresh.
/// @param in the frame's current sources
/// @param[in,out] scene the retained survey and this build's hit counter
/// @param room the atlas area available for terrain
/// @param[out] measured the ordinary result when the retained survey cannot be reused
/// @return tile keys and depths in the retained cache or measured result
std::span<const TileDemand>
terrain_demand(const Inputs& in, Scene& scene, uint64_t room, std::vector<TileDemand>& measured) {
    const auto crop = terrain_crop(in);
    if (crop.right <= crop.left || crop.bottom <= crop.top)
        return {};
    constexpr uint64_t full_area = uint64_t{full_terrain_square} * full_terrain_square;
    const auto reach =
        static_cast<uint64_t>((crop.right - crop.left) / tile_edge + 2) *
        static_cast<uint64_t>((crop.bottom - crop.top + maximum_terrain_row_shift) / tile_edge + 2);
    if (reach * full_area <= room)
        return {};
    const auto bytes = terrain_demand_source_bytes(*in.map);
    const auto key = terrain_demand_key(in, crop);
    auto& cache = scene.terrain_demand_cache;
    if (bytes && terrain_demand_matches(cache, in, scene.sight_fog, key, *bytes)) {
        ++scene.terrain_demand_hits;
        return cache.demand;
    }
    measured = measure_terrain_demand(in, room);
    if (bytes)
        remember_terrain_demand(cache, in, scene.sight_fog, key, *bytes, measured);
    return measured;
}

/// Chooses each surveyed tile's square so that the terrain fits the room:
/// every tile full where they all fit; otherwise the nearest tiles in the
/// larger of two neighbouring sizes and the rest in the smaller, at the
/// largest pair that fits, the smallest squares at the least.
///
/// @param demand the surveyed tiles, nearest first
/// @param room the atlas area the terrain may take
/// @param holding the camera is moving (TerrainPlan::holding)
/// @return the plan
TerrainPlan plan_terrain(std::span<const TileDemand> demand, uint64_t room, bool holding) {
    TerrainPlan plan;
    plan.holding = holding;
    const uint64_t count = demand.size();
    if (count * full_terrain_square * full_terrain_square <= room)
        return plan;
    for (uint32_t larger = full_terrain_square; larger > smallest_terrain_square; larger /= 2) {
        const uint32_t smaller = larger / 2;
        const uint64_t smaller_area = uint64_t{smaller} * smaller;
        const uint64_t larger_area = uint64_t{larger} * larger;
        if (count * smaller_area > room && smaller != smallest_terrain_square)
            continue;
        const uint64_t larger_count =
            count * smaller_area > room
                ? 0
                : std::min(count, (room - count * smaller_area) / (larger_area - smaller_area));
        plan.squares.reserve(demand.size());
        for (std::size_t index = 0; index < demand.size(); ++index)
            plan.squares.emplace(demand[index].key, index < larger_count ? larger : smaller);
        plan.fallback = smaller;
        plan.larger = larger;
        break;
    }
    return plan;
}

/// @return the atlas area a plan's tiles take
uint64_t planned_area(std::span<const TileDemand> demand, const TerrainPlan& plan) {
    uint64_t area = 0;
    for (const auto& tile : demand) {
        const uint64_t edge = plan.square(tile.key);
        area += edge * edge;
    }
    return area;
}

/// The sight cells whose fog a ground drawn for a crop may read.
struct FogReach {
    int32_t left{};   ///< the first column
    int32_t top{};    ///< the first row
    int32_t right{};  ///< the column after the last
    int32_t bottom{}; ///< the row after the last
};

/// Bounds the sight cells a ground reads the fog of (draw_ground_rows): those
/// its painted points blend, as far above its rows as the greatest height
/// lifts them, and those beside its tiles. The art of a bank is taken less
/// than a tile from its painted point (bank_reach). One more square drawn
/// far out and three tiles on every side leave room for both. Points past the
/// grid read its last cells. The one tile a wall's art may be taken from
/// (cliff_picture) can lie anywhere and is not counted.
///
/// @param source the ground's source, for its sight cells and its squares
/// @param crop the crop it is drawn for
/// @return the cells, none outside the grid
FogReach fog_reach(const GroundSource& source, const std::array<int32_t, 4>& crop) {
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    const int32_t beside = std::max(source.step, 1) * cell_edge + 3 * tile_edge + fog_edge;
    const auto first = [&](int32_t place, int32_t cells) {
        return std::clamp(std::max(place, 0) / fog_edge, 0, std::max(cells - 1, 0));
    };
    return {
        first(crop[0] - beside, source.sight_width),
        first(crop[1] - beside - maximum_terrain_row_shift, source.sight_height),
        first(crop[2] + beside, source.sight_width) + 1,
        first(crop[3] + beside, source.sight_height) + 1
    };
}

/// What of a ground's source changed since the last frame.
struct GroundChange {
    bool ground{}; ///< what the last frame's ground reads (GroundSource::crop)
    bool bands{};  ///< what the bands held read (DrawnBands::crop)
};

/// Makes the fog a ground is drawn from that of the frame's sight cells, and
/// tells whether a ground drawn before would now be drawn otherwise. Fog that
/// changes only where neither ground reads it leaves both as they were.
///
/// @param[in,out] source what the last frame's ground was drawn from, its
///     sight cells already the frame's
/// @param scene the frame's fog and the bands held
/// @param picture_drawn the ground may show a wall's art (cliff_picture)
/// @return what changed
GroundChange note_ground_fog(GroundSource& source, const Scene& scene, bool picture_drawn) {
    GroundChange changed;
    const auto width = static_cast<std::size_t>(std::max(source.sight_width, 0));
    if (source.fog.size() != scene.sight_fog.size()) {
        source.fog = scene.sight_fog;
        return {true, true};
    }
    if (width == 0)
        return changed;
    const auto ground = fog_reach(source, source.crop);
    const auto bands = fog_reach(source, scene.drawn_bands.crop);
    const auto height = static_cast<int32_t>(source.fog.size() / width);
    for (int32_t row = 0; row < height; ++row) {
        auto* kept = source.fog.data() + static_cast<std::size_t>(row) * width;
        const auto* now = scene.sight_fog.data() + static_cast<std::size_t>(row) * width;
        if (std::memcmp(kept, now, width) == 0)
            continue;
        const auto differs = [&](const FogReach& reach) {
            return row >= reach.top && row < reach.bottom &&
                   std::memcmp(
                       kept + reach.left,
                       now + reach.left,
                       static_cast<std::size_t>(reach.right - reach.left)
                   ) != 0;
        };
        changed.ground = changed.ground || differs(ground);
        changed.bands = changed.bands || differs(bands);
        // Only whether a cell is black decides the picture of the walls.
        constexpr auto black = static_cast<uint8_t>(Fog::black);
        if (picture_drawn && !(changed.ground && changed.bands) &&
            !std::equal(kept, kept + width, now, [](uint8_t a, uint8_t b) {
                return (a == black) == (b == black);
            }))
            changed = {true, true};
        std::memcpy(kept, now, width);
    }
    return changed;
}

/// Makes source what the frame's ground is drawn from (GroundSource), but
/// for the crop and the picture, which the terrain pass notes when it draws
/// the ground (ground_covers).
///
/// @param[in,out] source what the last frame's ground was drawn from
/// @param in the frame
/// @param scene the atlas, the frame's fog and the bands held
/// @param step the height cells a side of each drawn square of ground
/// @return what changed of what the grounds drawn before read
GroundChange
note_ground_source(GroundSource& source, const Inputs& in, const Scene& scene, int32_t step) {
    const auto& map = *in.map;
    bool same = true;
    const auto note = [&same](auto& kept, const auto& now) {
        if (!(kept == now)) {
            kept = now;
            same = false;
        }
    };
    const auto note_values = [&same](auto& kept, const auto& now) {
        if (!std::equal(kept.begin(), kept.end(), now.begin(), now.end())) {
            kept.assign(now.begin(), now.end());
            same = false;
        }
    };
    note(source.map, map.context);
    note(source.map_width, map.attribute_width);
    note(source.map_height, map.attribute_height);
    note(source.tile_width, map.tile_width);
    note(source.tile_height, map.tile_height);
    note(source.tile_count, map.tile_count);
    if (source.heights != map.heights) {
        source.heights = map.heights;
        const auto [lowest, highest] =
            std::minmax_element(source.heights.begin(), source.heights.end());
        source.lowest = *lowest;
        source.highest = *highest;
        same = false;
    }
    note_values(source.tile_indices, map.tile_indices);
    note(source.step, step);
    note(
        source.distant, std::isfinite(in.detail_scale) && in.detail_scale > 0 && in.detail_scale < 1
    );
    note(source.fog_divisions, fog_divisions(in));
    note(source.texture_width, scene.texture_width);
    note(source.texture_height, scene.texture_height);
    // The ground reads the sight only as fog_at reads each sight cell, so
    // that a count of sight stamps changing in a cell still in sight
    // changes nothing drawn.
    note(source.sight_width, in.sight.width);
    note(source.sight_height, in.sight.height);
    note(source.mapping, in.sight.mapping);
    note(source.dithered, in.sight.dithered);
    const auto strength = fog_strength(in.fog, in.sight);
    note(source.unseen, strength.unseen);
    note(source.greys, strength.greys);
    note(source.unmapped_greys, strength.unmapped_greys);
    note(source.water_surface, in.water_surface);
    note(source.water_sample, in.water_surface ? in.water_surface->sample_number() : 0);
    note(source.tones, scene.ground_tones.number != 0 ? &scene.ground_tones : nullptr);
    note(source.tones_number, scene.ground_tones.number);
    note(source.contained_views, in.ground_holds_contained_views);
    if (source.contained_views) {
        const auto control = base::float_precision::save_float_control();
        note(
            source.float_control,
            std::array<uint64_t, 3>{control.older_unit, control.vector_unit, control.arm_unit}
        );
    }
    const bool picture_drawn =
        step == 1 && source.highest - source.lowest >= minimum_cliff_drop &&
        (hidden_faces(in.clip_projection) || hidden_faces(source.clip_projection));
    const auto fog = note_ground_fog(source, scene, picture_drawn);
    return {!same || fog.ground, !same || fog.bands};
}

/// The furthest, in a picture's pixels, that any ground the picture shows
/// within screen_ground_margin has moved since a picture of the same size
/// drawn by another projection.
///
/// A box of ground the picture shows within screen_ground_margin holds a
/// point that lies, at its height, under the picture so widened. The
/// projection is affine, so such ground has moved furthest at one of the
/// widened picture's corners at the map's lowest or highest ground.
///
/// @param from the other picture's projection
/// @param to the picture's projection
/// @param clip_width the pictures' width
/// @param clip_height their height
/// @param lowest the map's lowest ground
/// @param highest its highest
/// @return the distance; infinity where it is not a number
float picture_shift(
    const std::array<float, 12>& from,
    const std::array<float, 12>& to,
    uint32_t clip_width,
    uint32_t clip_height,
    uint8_t lowest,
    uint8_t highest
) {
    constexpr float unbounded = std::numeric_limits<float>::infinity();
    const float right = static_cast<float>(clip_width) + screen_ground_margin;
    const float bottom = static_cast<float>(clip_height) + screen_ground_margin;
    float furthest = 0;
    for (const float height : {float(lowest), float(highest)})
        for (const float screen_y : {-screen_ground_margin, bottom})
            for (const float screen_x : {-screen_ground_margin, right}) {
                float x{}, z{};
                if (!renderer_live_camera::world_at_height(to, screen_x, screen_y, height, x, z))
                    return unbounded;
                const std::array point{x, height, z, 1.0F};
                for (const std::size_t row : {std::size_t{0}, std::size_t{4}}) {
                    float shift = 0;
                    for (std::size_t column = 0; column < point.size(); ++column)
                        shift += (to[row + column] - from[row + column]) * point[column];
                    // A shift that is not a number is unbounded.
                    if (!(std::abs(shift) <= furthest))
                        furthest = std::isnan(shift) ? unbounded : std::abs(shift);
                }
            }
    return furthest;
}

/// Tells whether the complete widened picture lies inside the kept ground's
/// picture. An affine projection reaches each coordinate's extremes at a
/// picture corner and at the least or greatest terrain height. The inverse
/// and projection are evaluated in double; a conservative float rounding
/// allowance keeps boundary cases on the ordinary redraw path.
///
/// @param source the kept ground and its picture
/// @param picture the new affine picture
/// @return true only when every widened corner is strictly inside
bool ground_contains_picture(const GroundSource& source, const std::array<float, 12>& picture) {
    if (!source.contained_views || source.clip_width == 0 || source.clip_height == 0)
        return false;
    if (!std::all_of(picture.begin(), picture.end(), [](float value) {
            return std::isfinite(value);
        }))
        return false;
    const double a = picture[0], b = picture[2], c = picture[4], d = picture[6];
    const double determinant = a * d - b * c;
    constexpr double rounding_share = 64 * std::numeric_limits<float>::epsilon();
    if (!(std::abs(determinant) > rounding_share * (std::abs(a * d) + std::abs(b * c))))
        return false;
    const double right = source.clip_width + double(screen_ground_margin);
    const double bottom = source.clip_height + double(screen_ground_margin);
    const double margin = screen_ground_margin + double(source.picture_margin);
    for (const double height : {double(source.lowest), double(source.highest)})
        for (const double screen_y : {-double(screen_ground_margin), bottom})
            for (const double screen_x : {-double(screen_ground_margin), right}) {
                const double horizontal = screen_x - picture[1] * height - picture[3];
                const double vertical = screen_y - picture[5] * height - picture[7];
                const double x = (d * horizontal - b * vertical) / determinant;
                const double z = (a * vertical - c * horizontal) / determinant;
                for (const std::size_t row : {std::size_t{0}, std::size_t{4}}) {
                    const auto& old = source.clip_projection;
                    const double terms[] = {
                        old[row] * x, old[row + 1] * height, old[row + 2] * z, old[row + 3]
                    };
                    double coordinate = 0, magnitude = 1;
                    for (const double term : terms) {
                        coordinate += term;
                        magnitude += std::abs(term);
                    }
                    const double allowance = rounding_share * magnitude;
                    const double edge = row == 0 ? source.clip_width : source.clip_height;
                    if (!(coordinate > -margin + allowance &&
                          coordinate < edge + margin - allowance))
                        return false;
                }
            }
    return true;
}

/// Tells whether the ground drawn from source holds every cell the frame's
/// picture shows: it was drawn for the same picture, or for one of the
/// same size whose margin (GroundSource::picture_margin) is wider than any
/// ground the frame's picture shows has moved in the picture since
/// (picture_shift). Moved no further than the margin, a box of ground the
/// frame shows was shown within the margin more by the kept ground's
/// picture, lies in its crop (widened_bounds), and was drawn.
///
/// @param source what the kept ground was drawn from
/// @param in the frame
/// @param crop the frame's crop
/// @param holding the camera is moving or has not settled yet
/// @return true when the frame may take the kept ground
bool ground_covers(
    const GroundSource& source, const Inputs& in, const TerrainCrop& crop, bool holding
) {
    if (source.clip_width != in.clip_width || source.clip_height != in.clip_height ||
        turned_ground(source.clip_projection) != turned_ground(in.clip_projection) ||
        hidden_faces(source.clip_projection) != hidden_faces(in.clip_projection))
        return false;
    const int32_t edge = cell_edge * std::max(source.step, 1);
    if (in.ground_holds_contained_views && holding && (crop.left - source.crop[0]) % edge == 0 &&
        (crop.top - source.crop[1]) % edge == 0 && source.crop[0] <= crop.left &&
        source.crop[1] <= crop.top && source.crop[2] >= crop.right &&
        source.crop[3] >= crop.bottom && ground_contains_picture(source, in.clip_projection))
        return true;
    if (source.picture_margin == 0)
        return source.clip_projection == in.clip_projection &&
               source.crop == std::array{crop.left, crop.top, crop.right, crop.bottom};
    return picture_shift(
               source.clip_projection,
               in.clip_projection,
               in.clip_width,
               in.clip_height,
               source.lowest,
               source.highest
           ) <= source.picture_margin;
}

/// A ground revision no scene has had before.
uint64_t new_ground_revision() {
    static std::atomic<uint64_t> last{};
    return ++last;
}

/// Keeps exact coordinate bits while their newly generated ground is still hot.
/// A failed optional allocation leaves every query on its original vertex span.
void remember_ground_points(
    const Inputs& in, Scene& scene, std::span<const Vertex> ground, uint64_t revision
) {
    scene.ground_points_revision = 0;
    auto& points = scene.ground_points;
    if (revision == 0 || ground.size() > maximum_vertices)
        return;
    try {
        // Grow from empty rather than retaining a geometric capacity beyond
        // the frame's vertex budget; there is only one coordinate cache.
        if (ground.size() > points.capacity())
            std::vector<GroundCoordinate>().swap(points);
        points.resize(ground.size());
    } catch (const std::bad_alloc&) {
        std::vector<GroundCoordinate>().swap(points);
        return;
    }
    if (points.capacity() > maximum_vertices) {
        std::vector<GroundCoordinate>().swap(points);
        return;
    }
    constexpr uint32_t band_points = 16'384;
    platform::job_pool::run_bands(
        in.pool,
        platform::job_pool::bands_of_rows(static_cast<uint32_t>(ground.size()), band_points),
        [&](uint32_t band) {
            const std::size_t first = std::size_t{band} * band_points;
            const std::size_t last = std::min(ground.size(), first + band_points);
            for (std::size_t index = first; index < last; ++index) {
                std::memcpy(&points[index].x, &ground[index].x, sizeof(float));
                std::memcpy(&points[index].z, &ground[index].z, sizeof(float));
                std::memcpy(&points[index].height, &ground[index].height, sizeof(float));
            }
        }
    );
    scene.ground_points_revision = revision;
}

/// Tells whether every tile of a ground is still where it was packed, from the
/// map's art as it is now, and in a square the plan lets it keep.
///
/// @param tiles the ground's tiles and the rectangles they were packed in
bool tiles_hold(
    const Inputs& in,
    const Scene& scene,
    const TerrainPlan& plan,
    const decltype(Scene::ground_tiles)& tiles
) {
    for (const auto& [key, rectangle] : tiles) {
        const auto cached = scene.terrain_materials.find(key);
        if (cached == scene.terrain_materials.end() || !(cached->second.rectangle == rectangle) ||
            !plan.keeps(key, rectangle.width) || !art_holds(in, key, cached->second))
            return false;
    }
    return true;
}

/// Tells whether every tile the kept ground draws would come out of the
/// atlas where it did: still packed in its square, no smaller than the plan
/// lets it keep, from the map's art as it is now.
///
/// @param in the frame
/// @param scene the kept ground and the atlas
/// @param plan the square of each tile
/// @return true when none of its tiles would be packed again
bool ground_tiles_hold(const Inputs& in, const Scene& scene, const TerrainPlan& plan) {
    return tiles_hold(in, scene, plan, scene.ground_tiles);
}

/// Finds a broad, painted face for walls hidden in the view from above.
/// Level edges across an entire tile exclude narrow shadows and isolated
/// peaks. Only explored artwork may be reused.
std::optional<std::array<int32_t, 2>>
cliff_picture(const GroundSource& source, const FogCells& fog) {
    if (!hidden_faces(source.clip_projection) || source.step != 1 ||
        source.highest - source.lowest < minimum_cliff_drop)
        return {};
    int32_t best = minimum_cliff_drop - 1;
    std::optional<std::array<int32_t, 2>> result;
    constexpr int32_t span = tile_cells;
    const auto width = static_cast<int32_t>(source.map_width);
    const auto rows = static_cast<int32_t>(source.map_height);
    for (int32_t row = 0; row + 1 < rows; ++row) {
        const auto* top = source.heights.data() + static_cast<std::size_t>(row) * width;
        const auto* bottom = top + width;
        for (int32_t col = 0; col + span < width; col += span) {
            int32_t high = top[col], low = bottom[col];
            if (high - low <= best)
                continue;
            for (int32_t i = 1; i <= span; ++i) {
                if (top[col + i] != high || bottom[col + i] != low) {
                    high = low;
                    break;
                }
            }
            if (high - low <= best)
                continue;
            const auto middle = row * cell_edge + cell_edge / 2 - (high + low) / 4;
            const auto x = col * cell_edge;
            const auto y = middle / tile_edge * tile_edge;
            // The entire square must lie on the face. A tile crossing
            // the foot may carry a road or water from below the wall.
            if (middle < 0 || y < row * cell_edge - high * height_lift ||
                y + tile_edge > (row + 1) * cell_edge - low * height_lift ||
                fog.at(x, y) == Fog::black)
                continue;
            result = std::array{x, y};
            best = high - low;
        }
    }
    return result;
}

/// Tells a column of a face that was built from one of a natural bank by its
/// shape: four columns side by side rise alike, two do and climb evenly as
/// steps, or the top behind the crest is one sloping plane, as a bridge's deck
/// is. A top that is level or nearly so does not tell, since many natural
/// hills are flat.
///
/// @param source the ground's heights
/// @param column the height column
/// @param row a row of its rise
/// @return true for a built face
bool built_column(const GroundSource& source, int32_t column, int32_t row) {
    const auto width = static_cast<int32_t>(source.map_width);
    const auto rows = static_cast<int32_t>(source.map_height);
    const auto at = [&](int32_t c, int32_t r) {
        return static_cast<int32_t>(source.heights[static_cast<std::size_t>(r) * width + c]);
    };
    if (column < 0 || column >= width)
        return false;
    int32_t first = row, last = row;
    int32_t least_step = tile_edge * 8, most_step = 0;
    const auto climbs = [&](int32_t r) {
        const int32_t step = at(column, r) - at(column, r - 1);
        if (step <= 0)
            return false;
        least_step = std::min(least_step, step);
        most_step = std::max(most_step, step);
        return true;
    };
    while (first > 0 && climbs(first))
        --first;
    while (last + 1 < rows && climbs(last + 1))
        ++last;
    if (at(column, last) - at(column, first) < tile_edge)
        return false;
    const auto alike = [&](int32_t c) {
        if (c < 0 || c >= width)
            return false;
        for (int32_t r = first; r <= last; ++r)
            if (at(c, r) != at(column, r))
                return false;
        return true;
    };
    int32_t left = column, right = column;
    constexpr int32_t least_columns = 4;
    while (right - left + 1 < least_columns && alike(left - 1))
        --left;
    while (right - left + 1 < least_columns && alike(right + 1))
        ++right;
    // The rounding of the height map may lift or lower a sample by one step.
    constexpr int32_t least_steps = 4;
    if (right - left + 1 == least_columns ||
        (right > left && last - first >= least_steps && most_step - least_step <= 1))
        return true;
    // The plane is this many cells a side, and climbs this much at least over them.
    constexpr int32_t span = 4;
    constexpr int32_t least_slope = 6;
    const auto sloping_plane = [&](int32_t c, int32_t r) {
        const int32_t corner = at(c, r);
        const int32_t across = at(c + span, r) - corner;
        const int32_t down = at(c, r + span) - corner;
        if (std::max(std::abs(across), std::abs(down)) < least_slope ||
            std::abs(at(c + span, r + span) - corner - across - down) > 2)
            return false;
        for (int32_t y = 0; y <= span; ++y)
            for (int32_t x = 0; x <= span; ++x)
                if (std::abs((at(c + x, r + y) - corner) * span - across * x - down * y) > span)
                    return false;
        return true;
    };
    // A parapet may stand between the crest and the plane.
    constexpr int32_t parapet = 3;
    for (int32_t r = last; r <= std::min(last + parapet, rows - 1 - span); ++r)
        for (int32_t c = std::max(0, column - span - 1);
             c <= std::min(column + 1, width - 1 - span);
             ++c)
            if (sloping_plane(c, r))
                return true;
    return false;
}

/// Tells a face that was built from a natural bank. The corner of a built
/// face has a profile of its own, and goes with the column beside it.
///
/// @param source the ground's heights
/// @param column the height column
/// @param row a row of its rise
/// @return true for a built face
bool built_face(const GroundSource& source, int32_t column, int32_t row) {
    return built_column(source, column, row) || built_column(source, column - 1, row) ||
           built_column(source, column + 1, row);
}

/// Reads how bright a bank's art is on one row of it.
///
/// @param source the ground, with tones
/// @param x a map column, of the GroundTones::across pixels the tone is of
/// @param y the painted row
/// @return the tone; none off the map and on tiles no bank shows
std::optional<int32_t> bank_tone(const GroundSource& source, int32_t x, int32_t y) {
    if (x < 0 || y < 0 || x >= static_cast<int32_t>(source.tile_width) * tile_edge ||
        y >= static_cast<int32_t>(source.tile_height) * tile_edge)
        return {};
    const auto& tones = *source.tones;
    const auto tile =
        source.tile_indices
            [static_cast<std::size_t>(y / tile_edge) * source.tile_width + x / tile_edge];
    const auto place = tile < tones.places.size() ? tones.places[tile] : GroundTones::none;
    if (place == GroundTones::none)
        return {};
    return tones.tiles[place]
                      [static_cast<std::size_t>(y % tile_edge) * GroundTones::columns +
                       x % tile_edge / GroundTones::across];
}

/// The brightest and the darkest of some places of a bank's art.
struct ToneRange {
    int32_t low = std::numeric_limits<int32_t>::max();
    int32_t high = 0;

    void add(int32_t tone) {
        low = std::min(low, tone);
        high = std::max(high, tone);
    }

    /// @param share hundredths of both tones together
    /// @return true when the two differ by no more than that
    [[nodiscard]] bool within(int32_t share) const {
        constexpr int32_t darkest = 4;
        return high <= low || (high - low) * 100 <= (high + low + darkest) * share;
    }
};

/// Tones further apart than this are a border, as of rock and snow.
constexpr int32_t border_share = 30;

/// Finds how far a bank's art may fold about a point's own rows. Where the
/// bank meets snow or sand, or a dark line is painted along it, a wide fold
/// repeats that border as stripes all the way up. The fold keeps to rows that
/// are about as bright as each other, however few those are. Next to a strong
/// border there is no fold, so that the bank crosses it once.
///
/// @param source the ground
/// @param point the point, at its painted place
/// @param beside the painted rows of the height samples below and above it
/// @param middle the middle of the bank's painted rows
/// @param half how far from the middle the art may be taken
/// @param reach the widest fold, at most half
/// @return the widest even fold up to reach, or 0
float even_reach(
    const GroundSource& source,
    const GroundPoint& point,
    const std::array<float, 2>& beside,
    float middle,
    float half,
    float reach
) {
    if (source.tones == nullptr)
        return reach;
    const auto x = static_cast<int32_t>(point.x);
    // The art on both sides of the point, as wide as a height cell.
    const auto even = [&](float first, float last, int32_t share) {
        ToneRange range;
        for (auto y = static_cast<int32_t>(first); y <= static_cast<int32_t>(last); ++y) {
            const auto left = bank_tone(source, x - GroundTones::across, y);
            const auto right = bank_tone(source, x, y);
            if (left || right)
                range.add(
                    (left.value_or(*(right ? right : left)) +
                     right.value_or(*(left ? left : right))) /
                    2
                );
        }
        return range.within(share);
    };
    const auto [first, last] = std::minmax({beside[0], point.y, beside[1]});
    if (!even(std::max(first, middle - half), std::min(last, middle + half), border_share))
        return 0;
    constexpr int32_t grain_share = 12;
    for (float fold = reach; fold >= 1; --fold) {
        const float room = half - fold;
        const float centre = std::clamp(point.y, middle - room, middle + room);
        if (even(centre - fold, centre + fold, grain_share))
            return fold;
    }
    return 0;
}

/// Tells whether a bank's art is about as bright along it as at a point, as far
/// as its walk goes. The neighbouring columns can be snow or sand on the rows
/// where the point's own is rock.
///
/// @param source the ground
/// @param x the point's map column
/// @param y the painted row its art is taken about
/// @return false when the walk would cross a border
bool even_walk(const GroundSource& source, float x, float y) {
    if (source.tones == nullptr)
        return true;
    // Single texels differ in rock, so take a few rows together.
    constexpr int32_t rows = 2;
    ToneRange range;
    for (int32_t side = -2; side < 2; ++side) {
        int32_t sum = 0, count = 0;
        for (int32_t row = -rows; row <= rows; ++row)
            if (const auto tone = bank_tone(
                    source,
                    static_cast<int32_t>(x) + side * GroundTones::across,
                    static_cast<int32_t>(y) + row
                )) {
                sum += *tone;
                ++count;
            }
        if (count > 0)
            range.add(sum / count);
    }
    return range.within(border_share);
}

/// Measures the exposed bank around a shared height sample. Include
/// both adjoining columns and a tile in either direction along the
/// slope, so a small step on a shoulder does not interrupt the grain.
void bank_reach(const GroundSource& source, GroundPoint& point, float z) {
    const auto width = static_cast<int32_t>(source.map_width);
    const auto rows = static_cast<int32_t>(source.map_height);
    const auto column = std::min(static_cast<int32_t>(point.x) / cell_edge, width - 1);
    const auto row = std::min(static_cast<int32_t>(z) / cell_edge, rows - 1);
    int32_t steepest = 0;
    int32_t foot = 255, crest = 0, low = 255, high = 0;
    for (int32_t c = std::max(0, column - 1); c <= std::min(width - 1, column + 1); ++c) {
        const auto at = [&](int32_t r) {
            return static_cast<int32_t>(source.heights[static_cast<std::size_t>(r) * width + c]);
        };
        steepest = std::max(
            {steepest,
             at(row) - at(std::max(0, row - 1)),
             at(std::min(rows - 1, row + 1)) - at(row)}
        );
        low = std::min(low, at(row));
        high = std::max(high, at(row));
        for (int32_t step = 1; step <= static_cast<int32_t>(tile_cells); ++step) {
            foot = std::min(foot, at(std::max(0, row - step)));
            crest = std::max(crest, at(std::min(rows - 1, row + step)));
        }
    }
    const auto rise = std::max(high - foot, crest - low);
    // A long, gentle incline can gain a tile in height without
    // losing even half of any cell's painting.
    if (steepest <= cell_edge || std::max(rise, crest - foot) < tile_edge)
        return;
    // Stay close to the painted rows of a smooth bank. On the side
    // of a peak or where less than a quarter of a tile remains painted,
    // sample a wider strip to replace the lost depth.
    constexpr float grain = cell_edge / 8.0F;
    constexpr int32_t steep = tile_edge * 3 / 2;
    const auto lost = high - low + std::max(0, rise - steep);
    point.row_shift = std::min(3 * grain, grain + lost * height_lift);

    // Follow this rise only. Neighbouring columns tell us how much
    // detail the bank needs, but their sand or water can start earlier.
    const float across = std::min(1.0F, point.x / cell_edge - column);
    const auto height = [&](int32_t r) {
        const auto* line = source.heights.data() + static_cast<std::size_t>(r) * width;
        return std::lerp(float(line[column]), float(line[std::min(column + 1, width - 1)]), across);
    };
    int32_t first = row, last = row;
    while (first > 0 && height(first) > height(first - 1))
        --first;
    while (last + 1 < rows && height(last + 1) > height(last))
        ++last;
    if (z > last * cell_edge)
        return;
    const float top = first * cell_edge - height(first) * height_lift;
    const float bottom = last * cell_edge - height(last) * height_lift;
    // A hidden face with no painted depth still needs nearby grain.
    if (bottom <= top)
        return;
    // When fewer than four rows remain, take detail along the bank
    // as well. Keep the short folds inside the strip, leaving room for
    // the painted boundaries to slope towards the neighbouring columns.
    const float depth = bottom - top;
    constexpr float full_fold_depth = cell_edge / 4.0F;
    if (depth < full_fold_depth) {
        const float margin = depth / 8;
        point.bank_offset = (top + bottom) / 2 - point.y;
        point.row_shift = 0;
        point.fine_shift = depth / 2 - margin;
        point.column_shift = std::min({grain, point.x, source.tile_width * tile_edge - point.x});
        const int32_t left = across > 0 ? column : std::max(0, column - 1);
        for (int32_t c : {left, std::min(width - 1, column + 1)}) {
            const auto at = [&](int32_t r) {
                return source.heights[static_cast<std::size_t>(r) * width + c];
            };
            const float inset =
                std::max(height(first) - at(first), at(last) - height(last)) * height_lift;
            if (inset > 0) {
                const float distance = std::abs(point.x - c * cell_edge);
                point.column_shift = std::min(point.column_shift, distance * margin / inset);
            }
        }
        return;
    }
    // Fit the whole fold between texel centres. Its centre and radius
    // travel along the same edges when we cut at a height contour.
    const float half = (depth - 1) / 2;
    const float middle = (top + bottom) / 2;
    const auto painted = [&](int32_t r) { return r * cell_edge - height(r) * height_lift; };
    const std::array beside{painted(std::max(row - 1, first)), painted(std::min(row + 1, last))};
    point.row_shift =
        even_reach(source, point, beside, middle, half, std::min(point.row_shift, half));
    const float room = half - point.row_shift;
    point.bank_offset = std::clamp(point.y, middle - room, middle + room) - point.y;
    // The fold alone repeats the same few rows all the way up a tall bank, as
    // long streaks. Walk along the bank too, no further than its painted edges
    // let the neighbouring columns follow.
    point.column_shift =
        std::min({cell_edge / 2.0F, point.x, source.tile_width * tile_edge - point.x});
    const float margin = room - std::abs(point.y + point.bank_offset - middle);
    for (int32_t c = std::max(0, column - 1); c <= std::min(width - 1, column + 1); ++c) {
        const auto at = [&](int32_t r) {
            return source.heights[static_cast<std::size_t>(r) * width + c];
        };
        const float inset =
            std::max(height(first) - at(first), at(last) - height(last)) * height_lift;
        if (inset > margin)
            point.column_shift = std::min(point.column_shift, cell_edge * margin / inset);
    }
    // What was built straight stays straight.
    if (point.column_shift > 0 && (!even_walk(source, point.x, point.y + point.bank_offset) ||
                                   built_face(source, column, row)))
        point.column_shift = 0;
}

/// Where the art of a wide bank walks to along it, at a height of the ground:
/// from place to place between whole steps, and back to the start only after
/// more height than most banks have.
///
/// @param step the height, in folds of the bank's grain
/// @return the place, from -1 to 1
float bank_walk(float step) {
    constexpr std::array places{
        0.0F, 0.8F, 0.3F, -0.5F, -1.0F, -0.2F, 0.6F, 1.0F, 0.1F, -0.7F, 0.2F, 0.9F, -0.1F, -0.8F
    };
    const auto from = static_cast<std::size_t>(step);
    return std::lerp(
        places[from % places.size()],
        places[(from + 1) % places.size()],
        step - static_cast<float>(from)
    );
}

/// Clips a textured triangle to the tiles it samples.
template <typename Emit>
void draw_ground_tiles(const GroundSource& source, const GroundPolygon& face, Emit& emit_tile) {
    float min_x = face.points[0].x, max_x = min_x;
    float min_y = face.points[0].y, max_y = min_y;
    for (std::size_t i = 1; i < face.count; ++i) {
        min_x = std::min(min_x, face.points[i].x);
        max_x = std::max(max_x, face.points[i].x);
        min_y = std::min(min_y, face.points[i].y);
        max_y = std::max(max_y, face.points[i].y);
    }
    // A bank's walk can fold a piece's art flat onto the edge of a tile. The
    // piece still covers ground, and takes the tile after the edge, or the
    // map's last.
    const int32_t first_x = std::clamp(
        static_cast<int32_t>(std::floor(min_x / tile_edge)) * tile_edge,
        0,
        static_cast<int32_t>(source.tile_width - 1) * tile_edge
    );
    const int32_t first_y =
        std::max(0, static_cast<int32_t>(std::floor(min_y / tile_edge)) * tile_edge);
    const int32_t last_x = std::min(
        static_cast<int32_t>(source.tile_width) * tile_edge,
        std::max(
            first_x + tile_edge, static_cast<int32_t>(std::ceil(max_x / tile_edge)) * tile_edge
        )
    );
    const int32_t last_y = std::min(
        static_cast<int32_t>(source.tile_height) * tile_edge,
        std::max(
            first_y + tile_edge, static_cast<int32_t>(std::ceil(max_y / tile_edge)) * tile_edge
        )
    );
    if (min_x >= first_x && min_y >= first_y && max_x <= first_x + tile_edge &&
        max_y <= first_y + tile_edge && first_x < last_x && first_y < last_y) {
        emit_tile(face, first_x, first_y);
        return;
    }
    for (int32_t ty = first_y; ty < last_y; ty += tile_edge)
        for (int32_t tx = first_x; tx < last_x; tx += tile_edge) {
            // Only the tile's edges that the face crosses cut it.
            auto clipped = face;
            if (min_x < float(tx))
                clipped = clip_ground_fixed(clipped, true, float(tx), true);
            if (max_x > float(tx + tile_edge))
                clipped = clip_ground_fixed(clipped, true, float(tx + tile_edge), false);
            if (min_y < float(ty))
                clipped = clip_ground_fixed(clipped, false, float(ty), true);
            if (max_y > float(ty + tile_edge))
                clipped = clip_ground_fixed(clipped, false, float(ty + tile_edge), false);
            emit_tile(clipped, tx, ty);
        }
}

/// Folds the bank's local grain along contours. Split at the turns of
/// the fold before looking up tiles, so neither a triangle nor a tile
/// boundary restarts the pattern.
template <typename Draw>
void draw_bank(const GroundSource& source, const GroundPolygon& points, Draw& draw) {
    constexpr int32_t span = cell_edge / 2;
    constexpr int32_t half = span / 2;
    const auto [lo, hi] = std::minmax_element(
        points.points.begin(),
        points.points.begin() + points.count,
        [](const auto& a, const auto& b) { return a.height < b.height; }
    );
    // A level triangle at a crest still shares its edge with the bank.
    const int32_t first = (static_cast<int32_t>(lo->height) + half) / span * span - half;
    const auto end = std::max(float(first + span), hi->height);
    for (int32_t start = first; start < end; start += span) {
        auto strip = clip_ground_fixed(points, false, float(start), true, true);
        strip = clip_ground_fixed(strip, false, float(start + span), false, true);
        bool narrow = false;
        for (std::size_t i = 0; i < strip.count; ++i) {
            auto& point = strip.points[i];
            const float phase = (point.height - start - half) / half;
            const int32_t band = (start + half) / span;
            const float fold = band % 2 ? -phase : phase;
            point.row_shift = point.bank_offset + point.row_shift * fold;
            // A narrow strip's own short folds take its rows; the long fold only
            // leans it.
            point.column_shift *=
                point.fine_shift > 0 ? fold : bank_walk(static_cast<float>(band) + (phase + 1) / 2);
            point.x += point.column_shift;
            point.y += point.row_shift;
            narrow |= point.fine_shift > 0;
        }
        // Cut the short folds after the long one. Extra cuts on a bank
        // that narrows must interpolate the wide edge exactly as before.
        constexpr int32_t short_span = span / 4;
        const int32_t step = narrow ? short_span : span;
        for (int32_t base = start; base < start + span; base += step) {
            if (base + step <= lo->height || base > hi->height)
                continue;
            auto piece = strip;
            if (narrow) {
                piece = clip_ground_fixed(piece, false, float(base), true, true);
                piece = clip_ground_fixed(piece, false, float(base + step), false, true);
                for (std::size_t i = 0; i < piece.count; ++i) {
                    auto& point = piece.points[i];
                    const float phase = 2 * (point.height - base) / step - 1;
                    const float shift = point.fine_shift * (base / step % 2 ? -phase : phase);
                    point.row_shift += shift;
                    point.y += shift;
                }
            }
            for (std::size_t i = 2; i < piece.count; ++i) {
                GroundPolygon triangle{};
                triangle.count = 3;
                triangle.points[0] = piece.points[0];
                triangle.points[1] = piece.points[i - 1];
                triangle.points[2] = piece.points[i];
                draw_ground_tiles(source, triangle, draw);
            }
        }
    }
}

/// What a ground's rows are drawn from: its source, with the crop, the
/// picture and the margin it is drawn for (GroundSource), the fog of each
/// sight cell as the source holds it, and the pixels beyond the picture's
/// edges drawn.
struct GroundDraw {
    const GroundSource& source;
    FogCells cells{};
    float margin{};
    std::optional<std::array<int32_t, 2>> cliff{};
};

/// @return what a ground drawn from source is drawn from
GroundDraw ground_draw(const GroundSource& source) {
    GroundDraw draw{
        source,
        {source.fog,
         source.sight_width,
         source.sight_height,
         source.mapping,
         {source.unseen, source.greys, source.unmapped_greys}},
        screen_ground_margin + source.picture_margin
    };
    draw.cliff = cliff_picture(source, draw.cells);
    return draw;
}

/// Fills in a terrain vertex's place in its tile's square of the atlas.
///
/// @param[in,out] vertex the vertex
/// @param rect the tile's square
/// @param x the vertex's map x
/// @param painted_y its painted row
/// @param tile_x the tile's left edge
/// @param tile_y its top edge
/// @param atlas_width the atlas's width
/// @param atlas_height its height
void place_in_square(
    Vertex& vertex,
    const AtlasRect& rect,
    float x,
    float painted_y,
    int32_t tile_x,
    int32_t tile_y,
    uint32_t atlas_width,
    uint32_t atlas_height
) {
    // A smaller square holds the tile at a fraction of its pixels.
    const bool full = rect.width == full_terrain_square;
    const float scale = static_cast<float>(rect.width) / full_terrain_square;
    vertex.u = (full ? rect.x + x - tile_x : rect.x + (x - tile_x) * scale) / atlas_width;
    vertex.v =
        (full ? rect.y + painted_y - tile_y : rect.y + (painted_y - tile_y) * scale) / atlas_height;
    vertex.terrain_x = static_cast<float>(rect.x);
    vertex.terrain_y = static_cast<float>(rect.y);
    vertex.terrain_size = static_cast<float>(rect.width / 2);
}

/// What bank_reach found for the corners of the ground's cells. Every corner
/// is one of several triangles, in two rows of cells, and has the same reach
/// in each.
class BankReaches {
  public:

    /// Gives a point its bank's reach, as bank_reach does.
    ///
    /// @param source the ground
    /// @param[in,out] point the point, with its place, height and no reach
    /// @param z its place down the map
    void reach(const GroundSource& source, GroundPoint& point, float z) {
        if (kept_.empty())
            kept_.resize(places);
        constexpr uint32_t row_places = 1283; // spreads the rows, and is odd
        const auto column = static_cast<uint32_t>(static_cast<int32_t>(point.x)) / half_cell;
        const auto row = static_cast<uint32_t>(static_cast<int32_t>(z)) / half_cell;
        Kept& kept = kept_[(column + row * row_places) % places];
        if (!kept.held || kept.x != point.x || kept.z != z || kept.point.y != point.y ||
            kept.point.height != point.height) {
            kept = {point.x, z, point, true};
            bank_reach(source, kept.point, z);
        }
        point.row_shift = kept.point.row_shift;
        point.bank_offset = kept.point.bank_offset;
        point.fine_shift = kept.point.fine_shift;
        point.column_shift = kept.point.column_shift;
    }

  private:

    static constexpr uint32_t places = 4096;
    static constexpr uint32_t half_cell = cell_edge / 2;

    struct Kept {
        float x{};
        float z{};
        GroundPoint point{}; ///< the point with its reach
        bool held{};
    };

    std::vector<Kept> kept_;
};

/// Emits a ground's terrain cells from its first painted row to before its
/// end, with tile UVs and a separate fog material per cell, as the rows of
/// the whole crop are drawn one after another: rows of whole tiles, or of
/// the squares drawn far out, list the same triangles alone as among the
/// others.
///
/// @param draw what the ground is drawn from
/// @param first the first row: the crop's top, or the top of a row of tiles
///     (of squares far out) within it
/// @param end the row after the last, at most the crop's bottom
/// @param[in,out] samples the rows' height samples and their fog, held while
///     they are drawn
/// @param[in,out] merged_columns the columns of tiles drawn whole
/// @param tiles finds each tile drawn (tile(x, y)), places each vertex in it
///     (place(vertex, point, x, y, tile)) and lists each triangle
///     (triangle(triangle))
template <typename Tiles>
void draw_ground_rows(
    const GroundDraw& draw,
    int32_t first,
    int32_t end,
    std::vector<std::array<float, 2>>& samples,
    std::vector<bool>& merged_columns,
    Tiles& tiles
) {
    const auto& source = draw.source;
    const auto& cells = draw.cells;
    const int32_t left = source.crop[0];
    const int32_t right = source.crop[2];
    const int32_t bottom = source.crop[3];
    const float margin = draw.margin;
    // Whether a box of ground lies wholly beyond the picture.
    const auto off_screen = [&](float x0, float y0, float x1, float y1, float low, float high) {
        return ground_off_screen(
            source.clip_projection,
            source.clip_width,
            source.clip_height,
            x0,
            y0,
            x1,
            y1,
            low,
            high,
            margin
        );
    };
    // Geometry follows world X/Z. Artwork is indexed by its classic projected
    // position and can cross several source tiles on one steep terrain face.
    const bool turned = turned_ground(source.clip_projection);
    const bool backs = hidden_faces(source.clip_projection);
    const auto rim_height = [&](std::size_t start) {
        std::array<uint32_t, 256> counts{};
        // A shore or valley cutting through the rim has its own
        // silhouette. Only a continuous high plain has a common edge.
        for (uint32_t x = 0; x < source.map_width; ++x) {
            const auto height = source.heights[start + x];
            if (height * height_lift < 2 * tile_edge)
                return 0.0F;
            ++counts[height];
        }
        return float(std::max_element(counts.begin(), counts.end()) - counts.begin());
    };
    const auto last_row = static_cast<int32_t>(source.map_height) * cell_edge;
    const int32_t painted_end =
        source.mapping
            ? std::min(last_row, source.sight_height * present::world_renderer::fog_cell_pixels)
            : last_row;
    constexpr int32_t border = maximum_terrain_row_shift;
    const float top_rim = turned && first <= border + maximum_terrain_row_shift ? rim_height(0) : 0;
    const float bottom_rim = turned && end >= painted_end - border
                                 ? rim_height(source.heights.size() - source.map_width)
                                 : 0;
    BankReaches reaches;
    const auto emit = [&](std::span<const Vertex> polygon_corners, bool extension = false) {
        for (std::size_t corner = 1; corner + 1 < polygon_corners.size(); ++corner) {
            const std::array vertices{
                polygon_corners[0], polygon_corners[corner], polygon_corners[corner + 1]
            };
            GroundPolygon points{};
            points.count = 3;
            bool bank = false;
            for (std::size_t i = 0; i < vertices.size(); ++i) {
                const auto& v = vertices[i];
                auto& point = points.points[i];
                point = {v.x, v.z - v.height * height_lift, v.height, v.brightness};
                // Shape the rim at the original samples. An extra texture
                // cut on just one side of an edge must interpolate along
                // that edge, not bend it away from its neighbour.
                const bool upper = point.y < painted_end / 2;
                const float distance = upper ? point.y : painted_end - point.y;
                const float rim = upper ? top_rim : bottom_rim;
                point.drawn_height =
                    rim > 0 && distance < border
                        ? std::lerp(rim, point.height, std::max(0.0F, distance / border))
                        : point.height;
                // Leave the margin of the painting fixed where it meets
                // the map boundary or continues onto the rim.
                if (backs && !extension && !draw.cliff && source.step == 1 &&
                    point.y >= cell_edge && point.y <= painted_end - cell_edge) {
                    reaches.reach(source, point, v.z);
                    bank |= point.row_shift > 0 || point.fine_shift > 0 || point.bank_offset != 0 ||
                            point.column_shift > 0;
                }
            }
            const auto& [a, b, c] = vertices;
            // The painted area collapses when the slope rises two pixels
            // per row, or shears away on a side wall. In that case lay
            // the wall out across its longer horizontal axis and height.
            const float dx =
                (b.z - a.z) * (c.height - a.height) - (c.z - a.z) * (b.height - a.height);
            const float dz =
                (b.height - a.height) * (c.x - a.x) - (c.height - a.height) * (b.x - a.x);
            const float up = (b.x - a.x) * (c.z - a.z) - (b.z - a.z) * (c.x - a.x);
            const bool side = std::abs(dx) > std::abs(dz);
            const float painted = up + height_lift * dz;
            const bool wall =
                draw.cliff && !extension && painted * painted < (dx * dx + dz * dz + up * up) / 4;
            const auto emit_piece = [&](const GroundPolygon& clipped,
                                        int32_t tx,
                                        int32_t ty,
                                        int32_t band) {
                if (clipped.count < 3)
                    return;
                const auto tile = tiles.tile(tx, ty);
                std::array<Vertex, 10> output{};
                for (std::size_t index = 0; index < clipped.count; ++index) {
                    // Only the art moved. Geometry, fog and water still
                    // follow the original projected position.
                    auto point = clipped.points[index];
                    point.x -= point.column_shift;
                    point.y -= point.row_shift;
                    // A clip at the boundary itself ends on the rim,
                    // including when the first sample lay outside the map.
                    if (top_rim > 0 && point.y == 0)
                        point.drawn_height = top_rim;
                    if (bottom_rim > 0 && point.y == painted_end)
                        point.drawn_height = bottom_rim;
                    output[index] = {
                        point.x,
                        point.drawn_height,
                        point.y + point.drawn_height * height_lift,
                        0,
                        0,
                        point.brightness
                    };
                    auto& vertex = output[index];
                    auto art = clipped.points[index];
                    if (band >= 0) {
                        // Mirror successive strips so their last texels meet.
                        const float across = side ? point.y + point.height * height_lift : point.x;
                        const auto base =
                            static_cast<int32_t>(
                                side ? std::min({a.z, b.z, c.z}) : std::min({a.x, b.x, c.x})
                            ) /
                            tile_edge * tile_edge;
                        art.x = tx + (base / tile_edge % 2 ? tile_edge - (across - base)
                                                           : across - base);
                        art.y = ty + (band / tile_edge % 2 ? point.height - band
                                                           : tile_edge - (point.height - band));
                    }
                    tiles.place(vertex, art, tx, ty, tile);
                    const auto ground =
                        fog_of_ground(cells, cells.strength, point.x, point.y, point.brightness);
                    vertex.terrain_known = ground.known;
                    vertex.terrain_grey = ground.grey;
                    // The picture's water art at the vertex's painted point,
                    // which the water's effects on the ground keep to.
                    vertex.water_art = source.water_surface
                                           ? source.water_surface->water_art(point.x, point.y)
                                           : 1.0F;
                }
                for (std::size_t index = 1; index + 1 < clipped.count; ++index) {
                    const auto& first = output[0];
                    const auto& second = output[index];
                    const auto& third = output[index + 1];
                    const float area = (second.x - first.x) * (third.z - first.z) -
                                       (third.x - first.x) * (second.z - first.z);
                    if (std::abs(area) > 0.000001F)
                        tiles.triangle(std::array{first, second, third});
                }
            };
            const auto emit_tile = [&](const GroundPolygon& clipped, int32_t tx, int32_t ty) {
                if (clipped.count < 3)
                    return;
                if (!wall || wholly_black(cells, tx, ty)) {
                    emit_piece(clipped, tx, ty, -1);
                    return;
                }
                const auto [lo, hi] = std::minmax_element(
                    clipped.points.begin(),
                    clipped.points.begin() + clipped.count,
                    [](const auto& left, const auto& right) { return left.height < right.height; }
                );
                for (int32_t band = static_cast<int32_t>(lo->height) / tile_edge * tile_edge;
                     band < hi->height;
                     band += tile_edge) {
                    auto strip = clip_ground_fixed(clipped, false, float(band), true, true);
                    strip = clip_ground_fixed(strip, false, float(band + tile_edge), false, true);
                    emit_piece(strip, (*draw.cliff)[0], (*draw.cliff)[1], band);
                }
            };
            if (bank)
                draw_bank(source, points, emit_tile);
            else
                draw_ground_tiles(source, points, emit_tile);
        }
    };
    // The final height sample can lift the last world row above the
    // bottom of the painting. Return to the prevailing height of the rim
    // at the last row of art so a tilt cannot cut into the silhouette.
    if (end == last_row && turned) {
        const int32_t stride = source.step * cell_edge;
        const auto end_point = [&](int32_t x, bool extend) {
            const float height = height_at(source, x, last_row);
            const float z = extend ? std::max(float(last_row), painted_end + height * height_lift)
                                   : float(last_row);
            return Vertex{
                float(x), height, z, 0, 0, brightness_at(cells, float(x), z - height * height_lift)
            };
        };
        for (int32_t x = left / stride * stride; x < right; x += stride) {
            const auto next =
                std::min(x + stride, static_cast<int32_t>(source.map_width) * cell_edge);
            const std::array edge{
                end_point(x, false),
                end_point(next, false),
                end_point(next, true),
                end_point(x, true)
            };
            const auto far = std::max(edge[2].z, edge[3].z);
            if (far > last_row && !off_screen(
                                      float(x),
                                      float(last_row),
                                      float(next),
                                      far,
                                      std::min(edge[0].height, edge[1].height),
                                      std::max(edge[0].height, edge[1].height)
                                  ))
                emit(edge, true);
        }
    }
    if (source.step > 1) {
        // Seen from this far out, a cell is a pixel or two: the ground is
        // drawn from every step-th height sample, each square as four
        // triangles about its middle sample, or two where all five lie
        // level and in even fog. Each still samples its own tiles' art.
        const int32_t edge = cell_edge * source.step;
        const int32_t map_width = static_cast<int32_t>(source.map_width) * cell_edge;
        const int32_t map_height = static_cast<int32_t>(source.map_height) * cell_edge;
        const auto ground = [&](int32_t x, int32_t y) {
            const float h = height_at(source, x, y);
            return Vertex{
                static_cast<float>(x),
                h,
                static_cast<float>(y),
                0,
                0,
                brightness_at(cells, float(x), y - h * height_lift)
            };
        };
        for (int32_t y = first / edge * edge; y < end; y += edge)
            for (int32_t x = left / edge * edge; x < right; x += edge) {
                const int32_t far_x = std::min(x + edge, map_width);
                const int32_t far_y = std::min(y + edge, map_height);
                const std::array heights{
                    height_at(source, x, y),
                    height_at(source, far_x, y),
                    height_at(source, far_x, far_y),
                    height_at(source, x, far_y),
                    height_at(source, (x + far_x) / 2, (y + far_y) / 2)
                };
                const auto [low, high] = std::minmax_element(heights.begin(), heights.end());
                if (off_screen(float(x), float(y), float(far_x), float(far_y), *low, *high))
                    continue;
                const std::array corners{
                    ground(x, y), ground(far_x, y), ground(far_x, far_y), ground(x, far_y)
                };
                const auto middle = ground((x + far_x) / 2, (y + far_y) / 2);
                const bool level =
                    std::all_of(corners.begin(), corners.end(), [&](const Vertex& v) {
                        return v.height == middle.height &&
                               std::abs(v.brightness - middle.brightness) < 0.001F;
                    });
                if (level) {
                    emit(corners);
                    continue;
                }
                for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                    const std::array fan{
                        middle, corners[corner], corners[(corner + 1) % corners.size()]
                    };
                    emit(fan);
                }
            }
        return;
    }
    // The height samples of the rows and of a tile's further down, which a
    // tile drawn whole reads.
    const int32_t columns = (right - left + cell_edge - 1) / cell_edge + 1;
    const int32_t rows = (end - first + tile_edge + cell_edge - 1) / cell_edge + 1;
    samples.assign(static_cast<std::size_t>(columns) * rows, {0, -1});
    const auto sample = [&](int32_t x, int32_t y) {
        const int32_t row = (y - first) / cell_edge;
        const int32_t column = (x - left) / cell_edge;
        const bool held = y >= first && x >= left && row < rows && column < columns;
        const auto index =
            static_cast<std::size_t>(row) * columns + static_cast<std::size_t>(column);
        if (held && samples[index][1] >= 0)
            return samples[index];
        const float height = height_at(source, x, y);
        const std::array result{height, brightness_at(cells, float(x), y - height * height_lift)};
        if (held)
            samples[index] = result;
        return result;
    };
    const bool distant = source.distant;
    // Whether the square of ground at x, y, edge pixels a side, lies wholly
    // beyond the picture, by the heights at every height sample in it.
    const auto square_off_screen = [&](int32_t x, int32_t y, int32_t edge) {
        float low = std::numeric_limits<float>::infinity();
        float high = -low;
        for (int32_t dy = 0; dy <= edge; dy += cell_edge)
            for (int32_t dx = 0; dx <= edge; dx += cell_edge) {
                const float height = height_at(source, x + dx, y + dy);
                low = std::min(low, height);
                high = std::max(high, height);
            }
        return off_screen(float(x), float(y), float(x + edge), float(y + edge), low, high);
    };
    merged_columns.assign(static_cast<std::size_t>(columns), false);
    for (int32_t y = first; y < end; y += cell_edge) {
        if (y % tile_edge == 0)
            std::fill(merged_columns.begin(), merged_columns.end(), false);
        for (int32_t x = left; x < right; x += cell_edge) {
            if (y % tile_edge != 0 && merged_columns[(x - left) / cell_edge])
                continue;
            const auto vertex = [&](int32_t dx, int32_t dy) {
                const auto values = sample(x + dx, y + dy);
                const float h = values[0];
                return Vertex{
                    static_cast<float>(x + dx), h, static_cast<float>(y + dy), 0, 0, values[1]
                };
            };
            // A complete flat or planar tile needs no internal height edges.
            // Keep every original cell wherever relief or fog changes within it.
            if (distant && x % tile_edge == 0 && y % tile_edge == 0 && x + tile_edge <= right &&
                y + tile_edge <= bottom) {
                // A tile wholly beyond the picture is left out, merged or
                // not: each of its cells is then left out in turn.
                if (square_off_screen(x, y, tile_edge))
                    continue;
                const auto a = sample(x, y), b = sample(x + tile_edge, y);
                const auto c = sample(x + tile_edge, y + tile_edge), d = sample(x, y + tile_edge);
                bool planar = !twisted_cell(a[0], b[0], c[0], d[0]);
                for (int32_t row = 0; row <= 2; ++row)
                    for (int32_t column = 0; column <= 2; ++column) {
                        const auto point = sample(x + column * cell_edge, y + row * cell_edge);
                        const float u = column * 0.5F, v = row * 0.5F;
                        const float height = u >= v ? a[0] + u * (b[0] - a[0]) + v * (c[0] - b[0])
                                                    : a[0] + v * (d[0] - a[0]) + u * (c[0] - d[0]);
                        planar = planar && std::abs(point[0] - height) < 0.00001F &&
                                 std::abs(point[1] - a[1]) < 0.00001F;
                    }
                if (planar) {
                    const std::array tile_corners{
                        vertex(0, 0),
                        vertex(tile_edge, 0),
                        vertex(tile_edge, tile_edge),
                        vertex(0, tile_edge)
                    };
                    emit(tile_corners);
                    merged_columns[(x - left) / cell_edge] = true;
                    merged_columns[(x - left) / cell_edge + 1] = true;
                    x += cell_edge;
                    continue;
                }
            }
            if (square_off_screen(x, y, cell_edge))
                continue;
            const std::array corners{
                vertex(0, 0),
                vertex(cell_edge, 0),
                vertex(cell_edge, cell_edge),
                vertex(0, cell_edge)
            };
            // A twisted cell is four triangles about its middle at the
            // simulation's height, so that the ground drawn stays where units
            // stand on it (twisted_cell).
            std::optional<Vertex> middle;
            if (twisted_cell(
                    corners[0].height, corners[1].height, corners[2].height, corners[3].height
                )) {
                const float h = cell_middle_height(source, x, y);
                const float middle_x = static_cast<float>(x + cell_edge / 2);
                const float middle_y = static_cast<float>(y + cell_edge / 2);
                middle = Vertex{
                    middle_x,
                    h,
                    middle_y,
                    0,
                    0,
                    brightness_at(cells, middle_x, middle_y - h * height_lift)
                };
            }
            const auto [minimum, maximum] = std::minmax_element(
                corners.begin(), corners.end(), [](const Vertex& a, const Vertex& b) {
                    return a.brightness < b.brightness;
                }
            );
            const bool even_fog =
                maximum->brightness - minimum->brightness < 0.001F &&
                (!middle || std::abs(middle->brightness - minimum->brightness) < 0.001F);
            if (even_fog && !middle) {
                emit(corners);
                continue;
            }
            if (even_fog) {
                for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                    const std::array fan{
                        *middle, corners[corner], corners[(corner + 1) % corners.size()]
                    };
                    emit(fan);
                }
                continue;
            }
            // Refine only sight transitions, retaining each original terrain plane.
            constexpr int32_t maximum_divisions = 4;
            const int32_t divisions = source.fog_divisions;
            const auto triangle = [&](const Vertex& a, const Vertex& b, const Vertex& c) {
                const auto make_point = [&](int32_t column, int32_t row) {
                    const float u = static_cast<float>(column) / divisions;
                    const float v = static_cast<float>(row) / divisions;
                    const auto blend = [u, v](float a, float b, float c) {
                        return a + u * (b - a) + v * (c - a);
                    };
                    Vertex result{
                        blend(a.x, b.x, c.x),
                        blend(a.height, b.height, c.height),
                        blend(a.z, b.z, c.z),
                        blend(a.u, b.u, c.u),
                        blend(a.v, b.v, c.v)
                    };
                    result.brightness =
                        brightness_at(cells, result.x, result.z - result.height * height_lift);
                    return result;
                };
                constexpr int32_t row_stride = maximum_divisions + 1;
                std::array<Vertex, row_stride * row_stride> points{};
                for (int32_t row = 0; row <= divisions; ++row)
                    for (int32_t column = 0; column <= divisions - row; ++column)
                        points[row * row_stride + column] = make_point(column, row);
                const auto point = [&](int32_t column, int32_t row) -> const Vertex& {
                    return points[row * row_stride + column];
                };
                for (int32_t row = 0; row < divisions; ++row)
                    for (int32_t column = 0; column < divisions - row; ++column) {
                        const std::array first_triangle{
                            point(column, row), point(column + 1, row), point(column, row + 1)
                        };
                        emit(first_triangle);
                        if (column + row + 1 < divisions) {
                            const std::array second{
                                point(column + 1, row),
                                point(column + 1, row + 1),
                                point(column, row + 1)
                            };
                            emit(second);
                        }
                    }
            };
            if (middle) {
                for (std::size_t corner = 0; corner < corners.size(); ++corner)
                    triangle(*middle, corners[corner], corners[(corner + 1) % corners.size()]);
            } else {
                triangle(corners[0], corners[1], corners[2]);
                triangle(corners[0], corners[2], corners[3]);
            }
        }
    }
}

/// Lists a ground's triangles straight into the frame, packing each tile
/// as the ground first draws it: the ground drawn row after row on the
/// thread that builds the frame, which gives up where the frame's geometry
/// budget runs out (GeometryFull) or a tile cannot be drawn, with the tiles
/// met before then packed.
class PackingTiles {
  public:

    /// @param in the frame
    /// @param[in,out] scene the atlas and terrain materials
    /// @param plan the square of each tile
    /// @param draw what the ground is drawn from
    /// @param[out] vertices where the triangles are listed, empty
    PackingTiles(
        const Inputs& in,
        Scene& scene,
        const TerrainPlan& plan,
        const GroundDraw& draw,
        std::vector<Vertex>& vertices
    )
        : in_(in), scene_(scene), plan_(plan), draw_(draw), vertices_(vertices) {}

    /// @return the square of the tile at a painted tile position, packed
    ///     now when this ground meets it first and has no square for it
    AtlasRect tile(int32_t tile_x, int32_t tile_y) {
        // Room for every tile of the largest map at least once in full and
        // once black, so that a wide view of one does not empty the cache
        // each frame.
        constexpr std::size_t maximum_cached_tiles = 32768;
        const auto tile = draw_.source.tile_indices.at(
            static_cast<std::size_t>(tile_y / tile_edge) * draw_.source.tile_width +
            tile_x / tile_edge
        );
        const auto fog = wholly_black(draw_.cells, tile_x, tile_y) ? Fog::black : Fog::seen;
        const uint64_t key = static_cast<uint64_t>(tile) * 3 + static_cast<uint64_t>(fog);
        // A tile's texels are reused by all four height cells and every
        // repeated tile: tiles_ holds each key's square once it is found.
        auto found = tiles_.find(key);
        if (found != tiles_.end())
            return found->second;
        std::array<uint8_t, terrain_tile_bytes> room;
        const auto pixels = tile_art(in_, tile, room);
        if (pixels.empty())
            throw std::runtime_error("experimental terrain tile is out of bounds");
        // A tile packed larger in an earlier frame keeps its detail.
        auto& scene = scene_;
        auto cached = scene.terrain_materials.find(key);
        if (cached == scene.terrain_materials.end() ||
            !plan_.takes(key, cached->second.rectangle.width) ||
            std::memcmp(cached->second.pixels.data(), pixels.data(), pixels.size()) != 0) {
            // The square it leaves is given back: nothing this pass has
            // drawn samples it, and the kept ground is drawn again.
            if (cached != scene.terrain_materials.end() && !scene.ground_kept) {
                give_back_terrain_square(scene, cached->second.rectangle);
                scene.terrain_materials.erase(cached);
            }
            CoveringTile covering;
            const auto rectangle = terrain_material(
                scene,
                *in_.palette,
                scene.terrain_grey_palette,
                pixels,
                covering_tile(in_, key, covering),
                fog,
                plan_.packed(key)
            );
            if (scene.terrain_materials.size() >= maximum_cached_tiles && !scene.ground_kept)
                drop_terrain_materials(scene, scene.terrain_passes);
            scene.frame.aircraft_shadows.clear();
            auto& entry = scene.terrain_materials[key];
            std::copy(pixels.begin(), pixels.end(), entry.pixels.begin());
            entry.rectangle = rectangle;
            cached = scene.terrain_materials.find(key);
        }
        cached->second.drawn = scene.terrain_passes;
        found = tiles_.emplace(key, cached->second.rectangle).first;
        return found->second;
    }

    /// Places a vertex in its tile's square.
    void place(
        Vertex& vertex, const GroundPoint& point, int32_t tile_x, int32_t tile_y, AtlasRect square
    ) const {
        place_in_square(
            vertex,
            square,
            point.x,
            point.y,
            tile_x,
            tile_y,
            scene_.texture_width,
            scene_.texture_height
        );
    }

    /// Lists a triangle after checking the frame's geometry budget.
    void triangle(const std::array<Vertex, 3>& triangle) {
        if (vertices_.size() + triangle.size() > maximum_vertices)
            throw GeometryFull();
        vertices_.insert(vertices_.end(), triangle.begin(), triangle.end());
    }

    /// @return each tile key drawn, with its square
    [[nodiscard]] const std::unordered_map<uint64_t, AtlasRect>& tiles() const { return tiles_; }

  private:

    const Inputs& in_;
    Scene& scene_;
    const TerrainPlan& plan_;
    const GroundDraw& draw_;
    std::vector<Vertex>& vertices_;
    std::unordered_map<uint64_t, AtlasRect> tiles_;
};

/// A band of ground that holds more vertices than the frame may.
class BandFull : public std::exception {
  public:

    [[nodiscard]] const char* what() const noexcept override {
        return "experimental ground band exceeds the geometry budget";
    }
};

/// Lists a band of ground's triangles into the band, noting each tile it
/// draws for the thread that builds the frame to pack, and each vertex's
/// place in its tile for it to place (GroundBand).
class BandTiles {
  public:

    /// @param draw what the ground is drawn from
    /// @param[in,out] band the band, empty
    BandTiles(const GroundDraw& draw, GroundBand& band) : draw_(draw), band_(band) {}

    /// @return the place among the band's tiles of the tile at a painted
    ///     tile position
    uint32_t tile(int32_t tile_x, int32_t tile_y) {
        const auto& source = draw_.source;
        const auto tile = source.tile_indices.at(
            static_cast<std::size_t>(tile_y / tile_edge) * source.tile_width + tile_x / tile_edge
        );
        const auto fog = wholly_black(draw_.cells, tile_x, tile_y) ? Fog::black : Fog::seen;
        const uint64_t key = static_cast<uint64_t>(tile) * 3 + static_cast<uint64_t>(fog);
        // The cells of a row meet the same tile one after another.
        if (key == last_key_ && !band_.tiles.empty())
            return last_place_;
        const auto [entry, added] =
            band_.places.try_emplace(key, static_cast<uint32_t>(band_.tiles.size()));
        if (added) {
            if (tile >= source.tile_count) {
                band_.places.erase(entry);
                throw std::runtime_error("experimental terrain tile is out of bounds");
            }
            band_.tiles.push_back(key);
        }
        last_key_ = key;
        last_place_ = entry->second;
        return entry->second;
    }

    /// Notes a vertex's place in its tile, to be placed in its square.
    static void
    place(Vertex& vertex, const GroundPoint& point, int32_t tile_x, int32_t tile_y, uint32_t tile) {
        vertex.u = static_cast<float>(tile_x);
        vertex.terrain_y = point.x;
        vertex.v = point.y;
        vertex.terrain_x = static_cast<float>(tile_y);
        vertex.terrain_size = static_cast<float>(tile);
    }

    /// Lists a triangle, unless the band would hold more than the frame may.
    void triangle(const std::array<Vertex, 3>& triangle) {
        auto& vertices = band_.vertices;
        if (vertices.size() + triangle.size() > maximum_vertices)
            throw BandFull();
        vertices.insert(vertices.end(), triangle.begin(), triangle.end());
    }

  private:

    const GroundDraw& draw_;
    GroundBand& band_;
    uint64_t last_key_{};
    uint32_t last_place_{};
};

/// Splits the rows of a ground's crop into its bands (GroundBand): a row of
/// tiles each, or a row of the squares drawn far out.
///
/// @param source what the ground is drawn from, with its crop
/// @param[in,out] bands the bands, as many as there are rows
void plan_ground_bands(const GroundSource& source, std::vector<GroundBand>& bands) {
    const int32_t top = source.crop[1];
    const int32_t bottom = source.crop[3];
    std::size_t count = 0;
    const auto add = [&](int32_t first, int32_t end) {
        if (bands.size() <= count)
            bands.resize(count + 1);
        bands[count].top = first;
        bands[count].bottom = std::min(end, bottom);
        ++count;
    };
    if (source.step > 1) {
        const int32_t edge = cell_edge * source.step;
        for (int32_t y = top / edge * edge; y < bottom; y += edge)
            add(y, y + edge);
    } else {
        for (int32_t y = top; y < bottom; y = (y / tile_edge + 1) * tile_edge)
            add(y, (y / tile_edge + 1) * tile_edge);
    }
    bands.resize(count);
}

/// Draws a band of ground into its list (GroundBand), on any thread: it
/// reads only what the ground is drawn from.
///
/// @param draw what the ground is drawn from
/// @param[in,out] band the band, its rows planned (plan_ground_bands)
/// @param timing the stage timers measure
void draw_ground_band(const GroundDraw& draw, GroundBand& band, bool timing) {
    const uint64_t start = timing ? bench_timers::now_ns() : 0;
    band.vertices.clear();
    band.tiles.clear();
    band.places.clear();
    band.squares.clear();
    band.failure = nullptr;
    band.overflow = false;
    BandTiles tiles(draw, band);
    try {
        draw_ground_rows(draw, band.top, band.bottom, band.samples, band.merged_columns, tiles);
    } catch (const BandFull&) {
        band.overflow = true;
    } catch (...) {
        band.failure = std::current_exception();
    }
    band.nanoseconds = timing ? bench_timers::now_ns() - start : 0;
}

/// Packs one tile of a ground, as PackingTiles::tile takes it: still
/// packed in a large enough square from the same art, or packed now, and
/// marked drawn by the terrain pass.
///
/// @param in the frame
/// @param[in,out] scene the atlas and terrain materials
/// @param plan the square of each tile
/// @param key the tile's key
/// @param room how a moving camera's ground finds room; none for a settled
///     camera's
/// @param pass the terrain pass that draws it
/// @param[out] fills where a tile packed now leaves its texels to be
///     written (terrain_material); none writes them now
/// @return its square
AtlasRect pack_ground_tile(
    const Inputs& in,
    Scene& scene,
    const TerrainPlan& plan,
    uint64_t key,
    MovingRoom* room,
    uint64_t pass,
    std::vector<TerrainFill>* fills = nullptr
) {
    constexpr std::size_t maximum_cached_tiles = 32768;
    std::array<uint8_t, terrain_tile_bytes> own_room;
    const auto pixels = tile_art(in, key / 3, own_room);
    if (pixels.empty())
        throw std::runtime_error("experimental terrain tile is out of bounds");
    const auto fog = static_cast<Fog>(key % 3);
    auto cached = scene.terrain_materials.find(key);
    if (cached == scene.terrain_materials.end() ||
        !plan.takes(key, cached->second.rectangle.width) ||
        std::memcmp(cached->second.pixels.data(), pixels.data(), pixels.size()) != 0) {
        if (cached != scene.terrain_materials.end() && !scene.ground_kept) {
            give_back_terrain_square(scene, cached->second.rectangle);
            scene.terrain_materials.erase(cached);
        }
        // A tile whose texels are left to be written takes them then.
        CoveringTile covering;
        const auto rectangle = terrain_material(
            scene,
            *in.palette,
            scene.terrain_grey_palette,
            pixels,
            fills != nullptr ? nullptr : covering_tile(in, key, covering),
            fog,
            plan.packed(key),
            room,
            fills,
            key
        );
        if (scene.terrain_materials.size() >= maximum_cached_tiles && !scene.ground_kept)
            drop_terrain_materials(scene, scene.terrain_passes);
        scene.frame.aircraft_shadows.clear();
        auto& entry = scene.terrain_materials[key];
        std::copy(pixels.begin(), pixels.end(), entry.pixels.begin());
        entry.rectangle = rectangle;
        cached = scene.terrain_materials.find(key);
    }
    cached->second.drawn = pass;
    return cached->second.rectangle;
}

/// The tiles whose texels each band of write_terrain_fills writes.
constexpr std::size_t terrain_fill_band_tiles = 32;

/// Writes the texels of the terrain tiles packed with their texels left to
/// be written (TerrainFill), those still holding the squares they were
/// packed into, in bands on the drawing threads: their squares lie apart,
/// so the atlas holds the same on any number of threads.
///
/// @param in the frame
/// @param[in,out] scene the atlas
/// @param[in,out] fills the tiles, emptied
void write_terrain_fills(const Inputs& in, Scene& scene, std::vector<TerrainFill>& fills) {
    std::erase_if(fills, [&](const TerrainFill& fill) {
        const auto held = scene.terrain_materials.find(fill.key);
        return held == scene.terrain_materials.end() || !(held->second.rectangle == fill.rect);
    });
    const auto bands = (fills.size() + terrain_fill_band_tiles - 1) / terrain_fill_band_tiles;
    platform::job_pool::run_bands(in.pool, static_cast<uint32_t>(bands), [&](uint32_t band) {
        const std::size_t first = band * terrain_fill_band_tiles;
        const std::size_t end = std::min(fills.size(), first + terrain_fill_band_tiles);
        for (std::size_t index = first; index < end; ++index) {
            const auto& fill = fills[index];
            CoveringTile covering;
            terrain_texels(
                scene.texture_rgba.data(),
                scene.texture_width,
                *in.palette,
                scene.terrain_grey_palette,
                scene.terrain_materials.at(fill.key).pixels,
                fill.fog,
                fill.rect,
                covering_tile(in, fill.key, covering)
            );
        }
    });
    fills.clear();
}

/// Places every vertex of a ground's bands in its tile's square and lists
/// them in order, each band on a drawing thread of its own.
///
/// @param in the frame
/// @param scene the atlas
/// @param[in,out] bands the ground's bands, drawn
/// @param squares each tile key's square
/// @param[out] vertices the ground's vertices; what it held before is
///     overwritten in place
void place_ground_bands(
    const Inputs& in,
    const Scene& scene,
    std::span<GroundBand> bands,
    const std::unordered_map<uint64_t, AtlasRect>& squares,
    std::vector<Vertex>& vertices
) {
    const auto atlas_width = scene.texture_width;
    const auto atlas_height = scene.texture_height;
    std::vector<std::size_t> starts(bands.size() + 1);
    for (std::size_t index = 0; index < bands.size(); ++index) {
        bands[index].squares.resize(bands[index].tiles.size());
        starts[index + 1] = starts[index] + bands[index].vertices.size();
    }
    reserve_room(vertices, starts.back());
    vertices.resize(starts.back());
    platform::job_pool::run_bands(
        in.pool, static_cast<uint32_t>(bands.size()), [&](uint32_t index) {
            auto& band = bands[index];
            for (std::size_t tile = 0; tile < band.tiles.size(); ++tile)
                if (const auto found = squares.find(band.tiles[tile]); found != squares.end())
                    band.squares[tile] = found->second;
            auto listed = vertices.begin() + static_cast<std::ptrdiff_t>(starts[index]);
            for (auto vertex : band.vertices) {
                place_in_square(
                    vertex,
                    band.squares[static_cast<std::size_t>(vertex.terrain_size)],
                    vertex.terrain_y,
                    vertex.v,
                    static_cast<int32_t>(vertex.u),
                    static_cast<int32_t>(vertex.terrain_x),
                    atlas_width,
                    atlas_height
                );
                *listed++ = vertex;
            }
        }
    );
}

/// @param scene the atlas
/// @param left_rows the rows the terrain leaves the other materials
/// @return the full terrain squares the atlas's rows still hold for the
///     terrain (take_terrain_square)
std::size_t terrain_row_squares(const Scene& scene, uint32_t left_rows) {
    const uint32_t limit = kept_rows(scene) - std::min(kept_rows(scene), left_rows);
    std::size_t squares = 0;
    if (scene.next_y + full_terrain_square <= limit)
        squares += (scene.texture_width - std::min(scene.texture_width, scene.next_x)) /
                   full_terrain_square;
    const uint32_t below = scene.next_y + scene.row_height;
    if (below < limit)
        squares += std::size_t{(limit - below) / full_terrain_square} *
                   (scene.texture_width / full_terrain_square);
    return squares;
}

/// @param bands a ground's bands
/// @return the tiles they draw, each once, in the order they are first drawn
std::vector<uint64_t> tiles_in_order(std::span<const GroundBand> bands) {
    std::unordered_set<uint64_t> found;
    std::vector<uint64_t> order;
    for (const auto& band : bands)
        for (const uint64_t key : band.tiles)
            if (found.insert(key).second)
                order.push_back(key);
    return order;
}

void foresee_full(Scene& scene, const TerrainPlan& plan, std::span<const uint64_t> tiles);
void pack_foreseen(const Inputs& in, Scene& scene);

/// Packs the tiles a ground's bands draw, as drawing them row after row
/// packs them, and lists the bands' vertices, each placed in its tile's
/// square.
///
/// The tiles are taken in the order the ground first draws them, each as
/// PackingTiles::tile takes it (pack_ground_tile). The atlas then holds
/// what drawing the ground row after row leaves it holding. A moving
/// camera's ground (MovingRoom) marks its tiles drawn first. One that
/// finds the atlas pressed, having had to give back the squares of tiles
/// it does not draw or to pack its own smaller, or that was to have been
/// packed ahead, leaves room for the grounds packed ahead of it: it packs
/// more of its tiles smaller until spare squares of the size it packs, and
/// the rows it leaves them, would hold a share of its tiles
/// (ahead_room_share).
///
/// @param in the frame
/// @param[in,out] scene the atlas and terrain materials
/// @param plan the square of each tile
/// @param[in,out] bands the ground's bands, drawn
/// @param order their tiles (tiles_in_order)
/// @param moving the ground is a moving camera's, which replaces the kept ground
/// @param leave_room a moving camera's ground leaves room for the grounds
///     packed ahead of it however much room it found
/// @param[out] vertices the ground's vertices; what it held before is
///     overwritten in place
/// @return each tile key drawn, with its square
std::vector<std::pair<uint64_t, AtlasRect>> pack_ground_tiles(
    const Inputs& in,
    Scene& scene,
    const TerrainPlan& plan,
    std::span<GroundBand> bands,
    std::span<const uint64_t> order,
    bool moving,
    bool leave_room,
    std::vector<Vertex>& vertices
) {
    if (scene.foresees)
        foresee_full(scene, plan, order);
    if (scene.next_x == 0 && scene.next_y == 0 && scene.terrain_materials.empty())
        ++scene.repacks;
    std::optional<MovingRoom> room;
    if (moving) {
        room.emplace(MovingRoom{plan, order});
        room->material_rows = moving_material_rows(scene);
        for (const uint64_t key : order)
            if (const auto cached = scene.terrain_materials.find(key);
                cached != scene.terrain_materials.end())
                cached->second.drawn = scene.terrain_passes;
    }
    MovingRoom* moving_room = room ? &*room : nullptr;
    // The tiles' texels are written once every tile is packed, on the
    // drawing threads, and before an exception leaves the atlas.
    std::vector<TerrainFill> fills;
    try {
        for (const uint64_t key : order)
            pack_ground_tile(in, scene, plan, key, moving_room, scene.terrain_passes, &fills);
        // Tiles that gave their squares back after they were packed are
        // packed again, at the size a moving camera packs them.
        for (std::size_t index = 0; room && index < room->unpacked.size(); ++index)
            if (!scene.terrain_materials.contains(room->unpacked[index]))
                pack_ground_tile(
                    in,
                    scene,
                    plan,
                    room->unpacked[index],
                    moving_room,
                    scene.terrain_passes,
                    &fills
                );
        if (room && (leave_room || room->dropped_unseen == scene.terrain_passes ||
                     !room->unpacked.empty())) {
            const uint32_t edge = plan.squares.empty()
                                      ? full_terrain_square
                                      : std::max(plan.larger / 2, smallest_terrain_square);
            const auto spare = [&] {
                std::size_t count = spare_terrain_squares(scene, edge).size();
                for (uint32_t larger = edge * 2; larger <= full_terrain_square; larger *= 2)
                    count += spare_terrain_squares(scene, larger).size() * (larger / edge) *
                             (larger / edge);
                const std::size_t quarters = full_terrain_square / edge;
                return count +
                       terrain_row_squares(scene, room->material_rows) * quarters * quarters;
            };
            while (spare() < order.size() / ahead_room_share && unpack_larger_tile(scene, *room))
                pack_ground_tile(
                    in,
                    scene,
                    plan,
                    room->unpacked.back(),
                    moving_room,
                    scene.terrain_passes,
                    &fills
                );
        }
    } catch (const AtlasFull&) {
        // The atlas is emptied and the tiles packed again, unless the frame
        // is given up.
        if (scene.last_attempt)
            write_terrain_fills(in, scene, fills);
        throw;
    } catch (...) {
        write_terrain_fills(in, scene, fills);
        throw;
    }
    write_terrain_fills(in, scene, fills);
    std::unordered_map<uint64_t, AtlasRect> squares;
    squares.reserve(order.size());
    for (const uint64_t key : order)
        squares.emplace(key, scene.terrain_materials.at(key).rectangle);
    place_ground_bands(in, scene, bands, squares, vertices);
    return {squares.begin(), squares.end()};
}

/// Draws a ground's bands (Scene::ground_bands), unless they already hold it:
/// a frame tried again, or one whose bands were drawn by the frame before,
/// draws the same, since only its tiles' squares differ, which the bands do
/// not hold.
///
/// @param in the frame
/// @param[in,out] scene the bands
/// @param draw the ground
void draw_bands(const Inputs& in, Scene& scene, const GroundDraw& draw) {
    auto& bands = scene.ground_bands;
    auto& drawn = scene.drawn_bands;
    const auto& source = draw.source;
    if (drawn.held && drawn.crop == source.crop &&
        drawn.clip_projection == source.clip_projection && drawn.margin == draw.margin)
        return;
    drawn.held = false;
    plan_ground_bands(source, bands);
    platform::job_pool::run_bands(in.pool, static_cast<uint32_t>(bands.size()), [&](uint32_t band) {
        draw_ground_band(draw, bands[band], false);
    });
    drawn = {source.crop, source.clip_projection, draw.margin, tiles_in_order(bands), true};
}

/// Draws a frame's ground (draw_ground_rows) in bands on the drawing
/// threads at once, packs their tiles and lists them in order: the same
/// triangles and the same atlas as drawing it row after row on the calling
/// thread, with any number of threads. A ground the frame's geometry budget
/// cannot hold, or that cannot be drawn, is drawn row after row instead, to
/// give up where that gives up.
///
/// @param in the frame
/// @param[in,out] scene the atlas, the terrain materials and the bands
/// @param plan the square of each tile
/// @param draw what the ground is drawn from, with the crop, the picture and
///     the margin it is drawn for
/// @param[out] vertices where the ground is listed
/// @param moving the ground is a moving camera's (pack_ground_tiles)
/// @param leave_room a moving camera's ground leaves room for the grounds
///     packed ahead of it however much room it found (pack_ground_tiles)
/// @return each tile key drawn, with its square
std::vector<std::pair<uint64_t, AtlasRect>> draw_ground(
    const Inputs& in,
    Scene& scene,
    const TerrainPlan& plan,
    const GroundDraw& draw,
    std::vector<Vertex>& vertices,
    bool moving,
    bool leave_room = false
) {
    scene.ground_pass = ++scene.terrain_passes;
    auto& bands = scene.ground_bands;
    auto& drawn = scene.drawn_bands;
    draw_bands(in, scene, draw);
    std::size_t listed = 0;
    bool whole = true;
    for (const auto& band : bands) {
        listed += band.vertices.size();
        whole = whole && !band.overflow && !band.failure;
    }
    if (!whole || listed > maximum_vertices) {
        drawn.held = false;
        vertices.clear();
        PackingTiles tiles(in, scene, plan, draw, vertices);
        std::vector<std::array<float, 2>> samples;
        std::vector<bool> merged_columns;
        draw_ground_rows(
            draw, draw.source.crop[1], draw.source.crop[3], samples, merged_columns, tiles
        );
        return {tiles.tiles().begin(), tiles.tiles().end()};
    }
    return pack_ground_tiles(in, scene, plan, bands, drawn.tiles, moving, leave_room, vertices);
}

/// The frames the ground drawn ahead of a moving camera (GroundAhead) is
/// drawn over, a share of its bands each.
constexpr std::size_t ground_ahead_frames = 4;
/// The most of its tiles a frame packs (pack_ground_ahead), their texels
/// written on the drawing threads.
constexpr std::size_t ground_ahead_packs = 256;
/// The ground's triangles each band of the plots' cut into it takes.
constexpr std::size_t ground_band_triangles = 8192;
/// The frames its plots are cut over, from the frame after the one that
/// places its vertices, a share of its bands each.
constexpr std::size_t ground_cut_frames = 4;
/// The frames it is sent to the card over once cut, a share of its
/// vertices each.
constexpr std::size_t ground_send_frames = 4;
/// The frames from the first of its bands to the frame that takes it.
constexpr std::size_t ground_ahead_pipeline =
    ground_ahead_frames + 1 + ground_cut_frames + ground_send_frames;

/// Tells whether two grounds' sources draw the same ground for the same
/// crop and picture: all but the crop and the picture alike.
///
/// @param a one ground's source
/// @param b the other's
/// @return true when they are drawn alike
bool drawn_alike(const GroundSource& a, const GroundSource& b) {
    return a.map == b.map && a.map_width == b.map_width && a.map_height == b.map_height &&
           a.tile_width == b.tile_width && a.tile_height == b.tile_height &&
           a.tile_count == b.tile_count && a.heights == b.heights &&
           a.tile_indices == b.tile_indices && a.step == b.step && a.distant == b.distant &&
           a.fog_divisions == b.fog_divisions && a.fog == b.fog && a.sight_width == b.sight_width &&
           a.sight_height == b.sight_height && a.mapping == b.mapping && a.dithered == b.dithered &&
           a.unseen == b.unseen && a.greys == b.greys && a.unmapped_greys == b.unmapped_greys &&
           a.tones_number == b.tones_number && a.contained_views == b.contained_views &&
           (!a.contained_views || a.float_control == b.float_control);
}

/// Starts drawing the ground ahead of a moving camera (GroundAhead) once
/// the kept ground would not cover the picture the camera is expected to
/// show after the frames it takes to be drawn, packed, cut and sent to the
/// card, and one more, moving on as it moved since the last frame: for the
/// picture expected half a margin further on than that, from what the kept
/// ground is drawn from, so that the camera comes to it with half its
/// margin behind it.
///
/// @param in the frame, which takes the kept ground
/// @param[in,out] scene the kept ground and the ground ahead
/// @param motion the frame's projection less the last frame's
void plan_ground_ahead(const Inputs& in, Scene& scene, const std::array<float, 12>& motion) {
    auto& ahead = scene.ground_ahead;
    const auto& source = scene.ground_source;
    const float margin = source.picture_margin;
    if (ahead.active || margin == 0)
        return;
    // The picture expected so many frames on.
    const auto expected = [&](float frames) {
        std::array<float, 12> picture{};
        for (std::size_t index = 0; index < picture.size(); ++index)
            picture[index] = in.clip_projection[index] + frames * motion[index];
        return picture;
    };
    const auto shift = [&](const std::array<float, 12>& from, const std::array<float, 12>& to) {
        return picture_shift(
            from, to, in.clip_width, in.clip_height, source.lowest, source.highest
        );
    };
    constexpr auto drawing_frames = static_cast<float>(ground_ahead_pipeline);
    if (in.ground_holds_contained_views &&
        ground_contains_picture(source, expected(drawing_frames + 1)))
        return;
    if (shift(source.clip_projection, expected(drawing_frames + 1)) <= margin)
        return;
    const float pace = shift(expected(-1), in.clip_projection);
    if (!(pace > 0) || !std::isfinite(pace))
        return;
    const auto picture = expected(drawing_frames + margin / (2 * pace));
    if (!std::all_of(picture.begin(), picture.end(), [](float value) {
            return std::isfinite(value);
        }))
        return;
    const auto crop = widened_bounds(*in.map, picture, in.clip_width, in.clip_height, margin);
    if (!crop)
        return;
    ahead.source = source;
    ahead.source.crop = {crop->left, crop->top, crop->right, crop->bottom};
    ahead.source.clip_projection = picture;
    plan_ground_bands(ahead.source, ahead.bands);
    ahead.bands_drawn = 0;
    ahead.bands_a_frame = (ahead.bands.size() + ground_ahead_frames - 1) / ground_ahead_frames;
    ahead.pass = 0;
    ahead.kept_tiles.clear();
    ahead.bands_listed = 0;
    ahead.order.clear();
    ahead.squares.clear();
    ahead.tiles_packed = 0;
    ahead.unpacked.clear();
    ahead.next_unpack = 0;
    ahead.placed = ahead.packed_late = ahead.cut = ahead.cut_waits = false;
    ahead.cut_begun = false;
    ahead.cut_queue.clear();
    ahead.sent = 0;
    ahead.send_rest = false;
    ahead.active = !ahead.bands.empty();
}

/// Draws bands of the ground ahead of a moving camera, on the drawing
/// threads at once, from the first not yet drawn.
///
/// @param in the frame
/// @param[in,out] ahead the ground ahead
/// @param count the bands to draw
/// @param timing the stage timers measure
void draw_ground_ahead(const Inputs& in, GroundAhead& ahead, std::size_t count, bool timing) {
    const auto draw = ground_draw(ahead.source);
    const std::size_t first = ahead.bands_drawn;
    platform::job_pool::run_bands(in.pool, static_cast<uint32_t>(count), [&](uint32_t band) {
        draw_ground_band(draw, ahead.bands[first + band], timing);
    });
    ahead.bands_drawn += count;
}

/// @return whether every band of the ground ahead was drawn whole, within
///     the frame's geometry budget
bool ground_ahead_whole(const GroundAhead& ahead) {
    std::size_t listed = 0;
    for (const auto& band : ahead.bands) {
        if (band.overflow || band.failure)
            return false;
        listed += band.vertices.size();
    }
    return listed <= maximum_vertices;
}

/// @return the vertices of a ground drawn ahead that the card takes once it
///     is the kept ground: the cut ground where its plots were cut into it,
///     else the ground
std::span<const Vertex> ahead_card_vertices(const GroundAhead& ahead) {
    return ahead.cut_plots.empty() ? std::span<const Vertex>(ahead.vertices)
                                   : std::span<const Vertex>(ahead.cut_vertices);
}

/// Packs a share of the tiles of the ground drawn ahead of a moving camera,
/// in a frame that still takes the kept ground, without giving back any
/// square the kept ground draws (MovingRoom::ahead), and places its
/// vertices once every band is drawn and every tile packed. It lists the
/// tiles of the bands drawn since, in the order the ground first draws
/// them, marking those already packed drawn by its terrain pass; then it
/// packs at most ground_ahead_packs of them, those packed again first, as
/// pack_ground_tile does. A ground that would have to give back the kept
/// ground's room is packed in the frame that takes it
/// (GroundAhead::packed_late).
///
/// @param in the frame
/// @param[in,out] scene the atlas and the ground ahead
/// @param plan the square of each tile
void pack_ground_ahead(const Inputs& in, Scene& scene, const TerrainPlan& plan) {
    auto& ahead = scene.ground_ahead;
    if (ahead.pass == 0) {
        ahead.pass = ++scene.terrain_passes;
        for (const auto& tile : scene.ground_tiles)
            ahead.kept_tiles.insert(tile.first);
    }
    for (; ahead.bands_listed < ahead.bands_drawn; ++ahead.bands_listed)
        for (const uint64_t key : ahead.bands[ahead.bands_listed].tiles)
            if (ahead.squares.emplace(key, AtlasRect{}).second) {
                ahead.order.push_back(key);
                if (const auto cached = scene.terrain_materials.find(key);
                    cached != scene.terrain_materials.end())
                    cached->second.drawn = ahead.pass;
            }
    MovingRoom room{plan, ahead.order};
    room.material_rows = moving_material_rows(scene);
    room.ahead = true;
    room.kept_tiles = &ahead.kept_tiles;
    room.next_tile = ahead.next_unpack;
    std::size_t packs = 0;
    // The tiles' texels are written once this frame's are packed, on the
    // drawing threads.
    std::vector<TerrainFill> fills;
    try {
        while (packs < ground_ahead_packs) {
            if (!ahead.unpacked.empty()) {
                const uint64_t key = ahead.unpacked.back();
                ahead.unpacked.pop_back();
                if (!scene.terrain_materials.contains(key)) {
                    pack_ground_tile(in, scene, plan, key, &room, ahead.pass, &fills);
                    ++packs;
                }
            } else if (ahead.tiles_packed < ahead.order.size()) {
                const uint64_t key = ahead.order[ahead.tiles_packed];
                const auto cached = scene.terrain_materials.find(key);
                if (cached != scene.terrain_materials.end()) {
                    if (plan.takes(key, cached->second.rectangle.width) &&
                        art_holds(in, key, cached->second)) {
                        ++ahead.tiles_packed;
                        continue;
                    }
                    if (ahead.kept_tiles.contains(key))
                        throw AheadFull();
                    give_back_terrain_square(scene, cached->second.rectangle);
                    scene.terrain_materials.erase(cached);
                }
                pack_ground_tile(in, scene, plan, key, &room, ahead.pass, &fills);
                ++ahead.tiles_packed;
                ++packs;
            } else {
                break;
            }
            ahead.unpacked.insert(ahead.unpacked.end(), room.unpacked.begin(), room.unpacked.end());
            room.unpacked.clear();
        }
    } catch (const AheadFull&) {
        write_terrain_fills(in, scene, fills);
        ahead.packed_late = true;
        return;
    } catch (...) {
        write_terrain_fills(in, scene, fills);
        throw;
    }
    write_terrain_fills(in, scene, fills);
    ahead.next_unpack = room.next_tile;
    if (ahead.bands_drawn < ahead.bands.size() || ahead.tiles_packed < ahead.order.size() ||
        !ahead.unpacked.empty()) {
        // It will hold about as much as the ground it replaces.
        grow_towards(ahead.vertices, scene.ground_vertices.size());
        return;
    }
    for (auto& [key, square] : ahead.squares) {
        const auto cached = scene.terrain_materials.find(key);
        if (cached == scene.terrain_materials.end()) {
            ahead.packed_late = true;
            return;
        }
        square = cached->second.rectangle;
    }
    place_ground_bands(in, scene, ahead.bands, ahead.squares, ahead.vertices);
    ahead.tiles.assign(ahead.squares.begin(), ahead.squares.end());
    ahead.revision = new_ground_revision();
    ahead.placed = true;
    ahead.cut_waits = true;
}

/// Tells whether the camera, moving on as it moved since the last frame, is
/// expected to show a picture past the kept ground's margin in the next.
///
/// @param in the frame, which takes the kept ground
/// @param scene the kept ground
/// @param motion the frame's projection less the last frame's
/// @return true when it is
bool kept_ground_runs_out(
    const Inputs& in, const Scene& scene, const std::array<float, 12>& motion
) {
    const auto& source = scene.ground_source;
    std::array<float, 12> next{};
    for (std::size_t index = 0; index < next.size(); ++index)
        next[index] = in.clip_projection[index] + motion[index];
    if (in.ground_holds_contained_views && ground_contains_picture(source, next))
        return false;
    return !(
        picture_shift(
            source.clip_projection,
            next,
            in.clip_width,
            in.clip_height,
            source.lowest,
            source.highest
        ) <= source.picture_margin
    );
}

/// Tells whether every tile a ground packed ahead draws is still where it
/// was packed, from the map's art as it is now, and in a square the plan
/// lets it keep, as ground_tiles_hold tells of the kept ground.
bool ground_ahead_holds(const Inputs& in, const Scene& scene, const TerrainPlan& plan) {
    return tiles_hold(in, scene, plan, scene.ground_ahead.tiles);
}

/// Takes the ground drawn ahead of a moving camera as the kept ground, its
/// crop and picture the kept ground's: packed and placed ahead, with its
/// cut kept for the frame's plots where it was cut with the same; or its
/// tiles packed now (pack_ground_tiles) and its bands listed.
///
/// @param in the frame
/// @param[in,out] scene the kept ground and the ground ahead
/// @param plan the square of each tile
void take_ground_ahead(const Inputs& in, Scene& scene, const TerrainPlan& plan) {
    auto& ahead = scene.ground_ahead;
    auto& source = scene.ground_source;
    ahead.active = false;
    source.crop = ahead.source.crop;
    source.clip_projection = ahead.source.clip_projection;
    source.clip_width = ahead.source.clip_width;
    source.clip_height = ahead.source.clip_height;
    source.picture_margin = ahead.source.picture_margin;
    if (ahead.placed && ground_ahead_holds(in, scene, plan)) {
        scene.ground_points_revision = 0;
        std::swap(scene.ground_vertices, ahead.vertices);
        scene.ground_tiles = std::move(ahead.tiles);
        scene.ground_kept = true;
        scene.ground_revision = scene.kept_ground_revision = ahead.revision;
        scene.ground_pass = ahead.pass;
        scene.terrain_vertex_count = scene.ground_vertices.size();
        // The cut, kept as the foundations keep theirs (run_passes), which
        // take it when the frame's plots are the same.
        // Its bands too, so that a frame whose plots changed since cuts
        // again only the bands a changed plot reaches.
        if (ahead.cut && !ahead.cut_plots.empty()) {
            std::swap(scene.cut_ground, ahead.cut_vertices);
            std::swap(scene.cut_plots, ahead.cut_plots);
            scene.cut_source = ahead.revision;
            scene.cut_revision = ahead.cut_revision;
            auto& passes = scene.passes;
            const std::size_t bands =
                (scene.ground_vertices.size() / 3 + ground_band_triangles - 1) /
                ground_band_triangles;
            if (passes.ground.size() < bands)
                passes.ground.resize(bands);
            for (std::size_t band = 0; band < bands; ++band) {
                auto& list = passes.ground[band];
                std::swap(list.vertices, ahead.cut_bands[band].vertices);
                list.cut = ahead.cut_bands[band].cut;
                list.failure = nullptr;
            }
            passes.ground_plots = scene.cut_plots;
            passes.ground_source = ahead.revision;
        }
        return;
    }
    scene.ground_pass = ++scene.terrain_passes;
    scene.ground_kept = false;
    scene.ground_points_revision = 0;
    scene.ground_revision = new_ground_revision();
    auto drawn = pack_ground_tiles(
        in,
        scene,
        plan,
        ahead.bands,
        tiles_in_order(ahead.bands),
        true,
        ahead.packed_late,
        scene.ground_vertices
    );
    scene.ground_tiles = std::move(drawn);
    scene.ground_kept = true;
    scene.kept_ground_revision = scene.ground_revision;
    scene.terrain_vertex_count = scene.ground_vertices.size();
    scene.ground_points_due = true;
}

/// Emits the frame's ground (draw_ground), or takes a kept ground: the kept
/// ground again when it was drawn from the same, covers the frame's picture
/// and its tiles keep their squares, or the ground drawn ahead of a moving
/// camera once it covers the picture. A kept ground it leaves in
/// Scene::ground_vertices, for the passes after it to list as the
/// foundations leave it (run_passes). While the camera moves
/// (TerrainPlan::holding) the ground is drawn beyond the picture by a
/// margin and kept, so that the frames after it take it until their
/// pictures move past the margin, and the next is drawn ahead of the camera
/// on the drawing threads (plan_ground_ahead) to take over before then;
/// otherwise it is kept once two frames running are drawn from the same,
/// so that a recording's moving camera does not copy its ground every
/// frame.
///
/// @param in the frame
/// @param[in,out] scene the geometry, the atlas and the kept ground
/// @param plan the square of each tile
/// @param step the height cells a side of each drawn square of ground
/// @param camera_still the frame has a picture, which the camera drew the
///     last frame from too
/// @param widen the ground may be drawn beyond the picture's margin
/// @param motion the frame's projection less the last frame's
/// @return true when the frame's ground is a kept ground, not yet listed
///     in Scene::vertices; its vertices are counted in
///     Scene::terrain_vertex_count either way
bool terrain(
    const Inputs& in,
    Scene& scene,
    const TerrainPlan& plan,
    int32_t step,
    bool camera_still,
    bool widen,
    const std::array<float, 12>& motion
) {
    // Compare palette bytes once per pass and tile bytes once per visible key.
    // The retained copies detect edits even when the same map object is reused.
    present::ColourTables colours;
    colours.palette = *in.palette;
    colours.gray = in.gray_table;
    PaletteBytes grey_palette{};
    present::write_gray_palette(colours, grey_palette);
    if (scene.terrain_palette != *in.palette || scene.terrain_grey_palette != grey_palette) {
        // No tile keeps its square, so the kept ground is drawn again, and
        // any ground drawn ahead is drawn afresh.
        scene.ground_kept = false;
        scene.ground_ahead.active = false;
        drop_terrain_materials(scene, std::numeric_limits<uint64_t>::max());
        scene.terrain_palette = *in.palette;
        scene.terrain_grey_palette = grey_palette;
    }
    if (step == 1 && hidden_faces(in.clip_projection))
        read_ground_tones(in, scene.ground_tones);
    auto& source = scene.ground_source;
    const auto crop = terrain_crop(in);
    const auto change = note_ground_source(source, in, scene, step);
    const bool same_source = !change.ground;
    if (change.bands)
        scene.drawn_bands.held = false;
    const bool same_picture = ground_covers(source, in, crop, plan.holding);
    // A moving camera's ground reaches beyond the picture for the frames
    // after it.
    const bool moving = plan.holding && widen && scene.moving_margin_part != 0 &&
                        in.clip_width != 0 && in.clip_height != 0;
    // The ground ahead is the kept ground's successor, drawn from the same.
    auto& ahead = scene.ground_ahead;
    if (ahead.active && (!moving || !drawn_alike(ahead.source, source)))
        ahead.active = false;
    // A settled camera's ground reaches no further than its picture's.
    const bool kept = same_source && same_picture && scene.ground_kept &&
                      ground_tiles_hold(in, scene, plan) &&
                      (source.picture_margin == 0 || (plan.holding && widen));
    // Past the kept ground's margin before the ground ahead is done, the
    // rest of it is drawn now.
    if (ahead.active && !kept && ahead.bands_drawn < ahead.bands.size())
        draw_ground_ahead(in, ahead, ahead.bands.size() - ahead.bands_drawn, false);
    if (ahead.active && ahead.bands_drawn == ahead.bands.size()) {
        const bool whole = ground_ahead_whole(ahead);
        // While the kept ground covers the picture, the ground ahead waits
        // until it is cut and sent to the card.
        const bool ready =
            !kept || ahead.packed_late ||
            (ahead.placed && ahead.cut && ahead.sent == ahead_card_vertices(ahead).size());
        if (whole && ready && ground_covers(ahead.source, in, crop, plan.holding)) {
            take_ground_ahead(in, scene, plan);
            return true;
        }
        if (!whole || !kept)
            ahead.active = false;
    }
    if (kept) {
        scene.terrain_vertex_count = scene.ground_vertices.size();
        scene.ground_revision = scene.kept_ground_revision;
        // The ground ahead's tiles, packed as its bands are drawn, and its
        // vertices placed.
        if (ahead.active && ahead.bands_drawn != 0 && !ahead.placed && !ahead.packed_late)
            pack_ground_ahead(in, scene, plan);
        ahead.send_rest = ahead.active && moving && kept_ground_runs_out(in, scene, motion);
        // The next frame takes a camera still at rest for settled, and draws
        // its ground no wider than its picture: the bands of that one now.
        if (camera_still && scene.camera_settling_frames == 1 && source.picture_margin != 0) {
            GroundSource settled = source;
            settled.crop = {crop.left, crop.top, crop.right, crop.bottom};
            settled.clip_projection = in.clip_projection;
            settled.clip_width = in.clip_width;
            settled.clip_height = in.clip_height;
            settled.picture_margin = 0;
            draw_bands(in, scene, ground_draw(settled));
        }
        if (moving)
            plan_ground_ahead(in, scene, motion);
        return true;
    }
    ahead.active = false;
    // A move's first ground, replacing a settled camera's, leaves room for
    // the grounds drawn ahead of it: the settled camera's tiles hold
    // squares larger than a moving camera packs, which those grounds draw
    // too and so cannot give back.
    const bool first_of_move = moving && scene.ground_kept && source.picture_margin == 0;
    scene.ground_kept = false;
    scene.ground_points_revision = 0;
    scene.ground_revision = new_ground_revision();
    float margin = 0;
    std::optional<TerrainCrop> widened;
    if (moving) {
        margin = static_cast<float>(std::max(in.clip_width, in.clip_height)) *
                 moving_ground_margin_share * scene.moving_margin_part;
        widened = widened_crop(in, margin);
    }
    if (!widened)
        margin = 0;
    const auto drawn = widened.value_or(crop);
    // Was the ground last drawn for this very picture?
    const bool drawn_before = margin == 0 && source.picture_margin == 0 && same_picture;
    source.crop = {drawn.left, drawn.top, drawn.right, drawn.bottom};
    source.clip_projection = in.clip_projection;
    source.clip_width = in.clip_width;
    source.clip_height = in.clip_height;
    source.picture_margin = margin;
    if (margin == 0 && !(same_source && (drawn_before || camera_still)) &&
        !(in.ground_holds_contained_views && plan.holding)) {
        scene.listed_ground_revision = 0;
        draw_ground(in, scene, plan, ground_draw(source), scene.vertices, moving);
        scene.terrain_vertex_count = scene.vertices.size();
        return false;
    }
    scene.ground_tiles = draw_ground(
        in, scene, plan, ground_draw(source), scene.ground_vertices, moving, first_of_move
    );
    scene.ground_kept = true;
    scene.kept_ground_revision = scene.ground_revision;
    scene.terrain_vertex_count = scene.ground_vertices.size();
    scene.ground_points_due = true;
    return true;
}

/// Moves a corner lying under the water by the swells the vertex stage
/// moves the ground under it by (shaders/live_scene_vertex.glsl), so that
/// what lies on the sea bed moves with the water's art; a corner standing
/// out of the water stays. A corner under the water takes the share of
/// the picture's water art the ground under it shows (Vertex::water_art),
/// so that what lies on a bank painted under the sea stays still and takes
/// no shimmer, as the bank does.
void move_with_swells(const Inputs& in, Vertex& vertex) {
    const float depth = float(sea_level(in)) - vertex.height;
    if (sea_level(in) <= 0 || !(depth > 0))
        return;
    if (in.water_surface)
        vertex.water_art =
            in.water_surface->water_art(vertex.x, vertex.z - vertex.height * height_lift);
    if (!(in.water.ripples > 0) || !(in.water.detail > 0))
        return;
    const auto offset =
        renderer_water_surface::art_offset(vertex.x, vertex.z + depth * 0.5F, in.water.wind, 0);
    const float share = std::clamp(in.water.ripples, 0.0F, 2.0F) *
                        std::clamp(in.water.detail, 0.0F, 1.0F) *
                        renderer_water_surface::art_depth_weight(depth) * vertex.water_art;
    vertex.x += offset[0] * share;
    vertex.z += offset[1] * share;
}

/// The part of the map whose ground is drawn, in painted map pixels: the fog
/// is black past its last cells, and nothing is painted above the first row.
struct DrawnMap {
    float right{};
    float bottom{};
};

DrawnMap drawn_map(const Inputs& in) {
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    int32_t right = static_cast<int32_t>(in.map->attribute_width) * cell_edge;
    int32_t bottom = static_cast<int32_t>(in.map->attribute_height) * cell_edge;
    if (in.sight.mapping) {
        right = std::min(right, in.sight.width * fog_edge);
        bottom = std::min(bottom, in.sight.height * fog_edge);
    }
    return {static_cast<float>(right), static_cast<float>(bottom)};
}

/// Cuts a piece of a picture on the ground where the drawn ground ends.
///
/// @param in the frame
/// @param piece the piece, inside one height cell
/// @param lift how far above its points' map rows they are given
/// @return what lies on drawn ground
GroundPolygon cut_at_drawn_ground(const Inputs& in, GroundPolygon piece, float lift) {
    const auto points = std::span(piece.points).first(piece.count);
    for (auto& point : points)
        point.y += lift - point.height * height_lift;
    const float bottom = drawn_map(in).bottom;
    // No cell reaches from the first painted row to the last.
    const bool above = std::ranges::any_of(points, [](const auto& point) { return point.y < 0; });
    piece = clip_ground_fixed(piece, false, above ? 0 : bottom, above);
    for (auto& point : std::span(piece.points).first(piece.count))
        point.y -= lift - point.height * height_lift;
    return piece;
}

/// How a picture that lies on the ground is turned about its place, to lie as
/// the camera sees it from above: the map's x and z a picture pixel across
/// and one down move by.
struct PictureTurn {
    std::array<float, 2> across{1, 0};
    std::array<float, 2> down{0, 1};
};

/// Returns the turn of the pictures that face the camera.
/// @param view_direction direction toward the camera, in x,height,z order
PictureTurn picture_turn(const std::array<float, 3>& view_direction) {
    const float reach = std::hypot(view_direction[0], view_direction[2]);
    constexpr float straight_down = 0.0001F;
    if (reach < straight_down)
        return {};
    const float x = view_direction[0] / reach;
    const float z = view_direction[2] / reach;
    return {{z, -x}, {x, z}};
}

/// The painted part of the map a picture that faces the camera lies on, or
/// shows before.
struct PaintedBox {
    float left{};
    float top{};
    float right{};
    float bottom{};
};

/// Bounds a picture and its anchor after turning its offsets about that anchor.
PaintedBox turned_box(const PictureTurn& turn, float x, float y, PaintedBox offsets) {
    PaintedBox box{x, y, x, y};
    for (const float across : {offsets.left, offsets.right})
        for (const float down : {offsets.top, offsets.bottom}) {
            const float at_x = x + turn.across[0] * across + turn.down[0] * down;
            const float at_y = y + turn.across[1] * across + turn.down[1] * down;
            box = {
                std::min(box.left, at_x),
                std::min(box.top, at_y),
                std::max(box.right, at_x),
                std::max(box.bottom, at_y)
            };
        }
    return box;
}

/// Turns a painted model (present::scene::MeshModel::painted) about its place
/// to face the camera, as standing scenery does; any other stays as it is.
Drawn facing_camera(const Inputs& in, Drawn drawn) {
    if (drawn.mesh.model == nullptr || !drawn.mesh.model->painted)
        return drawn;
    const auto turn = picture_turn(in.view_direction);
    if (turn.across[0] == 1)
        return drawn;
    std::size_t count = 0;
    for (const auto& piece : drawn.pieces)
        count += piece.points.size();
    // The pieces' spans point into the list, so it is never moved.
    drawn.points.reserve(count);
    const auto whole = [](float at) { return static_cast<int32_t>(std::lround(at)); };
    for (auto piece : drawn.pieces) {
        const auto first = drawn.points.size();
        for (const auto& point : piece.points) {
            // The points' z runs north, and the map's rows south.
            const auto x = static_cast<float>(point.x);
            const auto down = -static_cast<float>(point.z);
            drawn.points.push_back(
                {whole(turn.across[0] * x + turn.down[0] * down),
                 point.y,
                 -whole(turn.across[1] * x + turn.down[1] * down)}
            );
        }
        piece.points = std::span(drawn.points).subspan(first);
        drawn.turned.push_back(piece);
    }
    drawn.unturned = std::exchange(drawn.pieces, drawn.turned);
    return drawn;
}

/// The corners of a height cell, and the indices of its two triangles,
/// or the four about the middle of a twisted cell.
template <typename Point>
struct CellGround {
    std::array<Point, 5> corners{};
    std::span<const uint8_t> indices{};
};

/// Lists the terrain's own triangles in a height cell.
///
/// @param map the map
/// @param x the cell's left map pixel
/// @param y its first map row
/// @param placed returns the point at a place in the cell, across and down
///     from its corner, on ground of a height
/// @return the triangles
template <typename Placed>
auto cell_ground(const TerrainGrid& map, int32_t x, int32_t y, const Placed& placed) {
    const auto point = [&](int32_t dx, int32_t dy) {
        return placed(float(dx), float(dy), height_at(map, x + dx, y + dy));
    };
    static constexpr uint8_t plain[]{0, 1, 2, 0, 2, 3};
    static constexpr uint8_t twisted[]{4, 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0};
    CellGround<decltype(point(0, 0))> ground{
        {point(0, 0), point(cell_edge, 0), point(cell_edge, cell_edge), point(0, cell_edge)}, plain
    };
    auto& cell = ground.corners;
    if (twisted_cell(cell[0].height, cell[1].height, cell[2].height, cell[3].height)) {
        constexpr float half = cell_edge / 2;
        cell[4] = placed(half, half, cell_middle_height(map, x, y));
        ground.indices = twisted;
    }
    return ground;
}

/// Keeps nearest reads just inside the picture. A pixel centre on the
/// closing edge otherwise reads the next column or row of the atlas.
float scenery_texel(float at, uint32_t size) {
    // Allow for rounding at the largest atlas coordinate. A wider margin
    // shifts the nearest texel boundaries inside the picture as well.
    constexpr float inset = maximum_atlas_edge * std::numeric_limits<float>::epsilon();
    return std::clamp(at, inset, float(size) - inset);
}

/// Drapes a cutout over the exact terrain triangles, preserving its painted footprint.
/// A turned one lies about its anchor as the camera sees it from above.
void decal(
    const Inputs& in,
    Pass& pass,
    const AtlasRect& rect,
    float left,
    float top,
    float opacity,
    bool shadow,
    const present::scene::FixedPoint* anchor = nullptr,
    float footprint_scale = 1,
    bool water_receiver = false,
    bool soft_edges = false,
    bool scenery = false,
    const AtlasRect* grey = nullptr,
    std::array<float, 2> box = {},
    bool ends_with_ground = false,
    const PictureTurn* turn = nullptr
) {
    constexpr float surface_lift = 0.05F;
    const auto& scene = pass.scene;
    if (in.detail_scale > 0 && in.detail_scale < 1) {
        const float diameter = std::min(rect.width, rect.height) *
                               static_cast<float>(1U << scene.coarseness) * in.detail_scale *
                               footprint_scale;
        opacity *= std::clamp((diameter - 0.25F) / 0.75F, 0.0F, 1.0F);
        if (opacity == 0)
            return;
    }
    // The map pixels a texel covers: the picture's own size, or the size of
    // the box a graphics pack's picture, or a reduced one, is stretched over.
    const float texel_x = box[0] > 0 ? box[0] / rect.width : footprint_scale;
    const float texel_y = box[1] > 0 ? box[1] / rect.height : footprint_scale;
    const float right = left + (box[0] > 0 ? box[0] : rect.width * footprint_scale);
    const float bottom = top + (box[1] > 0 ? box[1] : rect.height * footprint_scale);
    const auto& map = *in.map;
    // A canonical feature anchor selects its world footprint even where two
    // surfaces overlap in the original painted projection. Shadow images without
    // an anchor retain their projected silhouette.
    const float anchor_lift = anchor ? anchor->y / fixed_scale * height_lift : 0;
    // A turned picture's box is upright in the picture's own axes, whose origin
    // is the anchor's place; the ground it lies on is found on the map's.
    const std::array<float, 2> centre{
        anchor ? anchor->x / fixed_scale : 0, anchor ? anchor->z / fixed_scale - anchor_lift : 0
    };
    const auto onto_picture = [&](GroundPoint point) {
        const float x = point.x - centre[0];
        const float y = point.y - centre[1];
        point.x = centre[0] + turn->across[0] * x + turn->across[1] * y;
        point.y = centre[1] + turn->down[0] * x + turn->down[1] * y;
        return point;
    };
    const auto onto_map = [&](GroundPoint point) {
        const float x = point.x - centre[0];
        const float y = point.y - centre[1];
        point.x = centre[0] + turn->across[0] * x + turn->down[0] * y;
        point.y = centre[1] + turn->across[1] * x + turn->down[1] * y;
        return point;
    };
    if (!anchor)
        turn = nullptr;
    float least_x = left, most_x = right, least_y = top, most_y = bottom;
    if (turn != nullptr) {
        least_x = least_y = std::numeric_limits<float>::infinity();
        most_x = most_y = -least_x;
        for (const float x : {left, right})
            for (const float y : {top, bottom}) {
                const auto corner = onto_map({x, y, 0});
                least_x = std::min(least_x, corner.x);
                most_x = std::max(most_x, corner.x);
                least_y = std::min(least_y, corner.y);
                most_y = std::max(most_y, corner.y);
            }
    }
    const float first_world_y = least_y + anchor_lift;
    const float last_world_y = most_y + (anchor ? anchor_lift : maximum_terrain_row_shift);
    const int32_t first_x = std::max(
        {0,
         static_cast<int32_t>(std::floor(least_x / cell_edge)) * cell_edge,
         static_cast<int32_t>(std::floor(float(in.left) / cell_edge)) * cell_edge}
    );
    const int32_t first_y = std::max(
        {0,
         static_cast<int32_t>(std::floor(first_world_y / cell_edge)) * cell_edge,
         static_cast<int32_t>(std::floor(float(in.top) / cell_edge)) * cell_edge}
    );
    const float last_x = std::min(
        {most_x,
         static_cast<float>(map.attribute_width * cell_edge),
         std::ceil(float(in.right) / cell_edge) * cell_edge}
    );
    const float last_y = std::min(
        {last_world_y,
         static_cast<float>(map.attribute_height * cell_edge),
         std::ceil(float(in.bottom + maximum_terrain_row_shift) / cell_edge) * cell_edge}
    );
    for (int32_t y = first_y; y < last_y; y += cell_edge)
        for (int32_t x = first_x; x < last_x; x += cell_edge) {
            const auto placed = [&](float dx, float dy, float ground_height) {
                const float height =
                    water_receiver ? std::max(ground_height, float(sea_level(in))) : ground_height;
                return GroundPoint{
                    static_cast<float>(x) + dx,
                    static_cast<float>(y) + dy - (anchor ? anchor_lift : height * height_lift),
                    height
                };
            };
            const auto [points, indices] = cell_ground(map, x, y, placed);
            for (std::size_t first = 0; first < indices.size(); first += 3) {
                GroundPolygon clipped{};
                clipped.count = 3;
                for (std::size_t n = 0; n < 3; ++n)
                    clipped.points[n] = points[indices[first + n]];
                if (turn != nullptr)
                    for (auto& corner : std::span(clipped.points).first(clipped.count))
                        corner = onto_picture(corner);
                clipped = clip_ground_fixed(clipped, true, left, true);
                clipped = clip_ground_fixed(clipped, true, right, false);
                clipped = clip_ground_fixed(clipped, false, top, true);
                clipped = clip_ground_fixed(clipped, false, bottom, false);
                if (turn != nullptr)
                    for (auto& corner : std::span(clipped.points).first(clipped.count))
                        corner = onto_map(corner);
                if (ends_with_ground && anchor)
                    clipped = cut_at_drawn_ground(in, clipped, anchor_lift);
                if (clipped.count < 3)
                    continue;
                std::array<Vertex, 8> corners{};
                for (std::size_t corner = 0; corner < clipped.count; ++corner) {
                    const auto& p = clipped.points[corner];
                    // Where the corner lies on the picture; rounding takes a
                    // turned one no further than its edge.
                    auto shown = p;
                    if (turn != nullptr) {
                        shown = onto_picture(p);
                        shown.x = std::clamp(shown.x, left, right);
                        shown.y = std::clamp(shown.y, top, bottom);
                    }
                    float u = (shown.x - left) / texel_x;
                    float v = (shown.y - top) / texel_y;
                    if (turn != nullptr) {
                        u = scenery_texel(u, rect.width);
                        v = scenery_texel(v, rect.height);
                    }
                    const float h = p.height + surface_lift;
                    const float painted_y =
                        p.y + (anchor ? anchor_lift - p.height * height_lift : 0);
                    corners[corner] = {
                        p.x,
                        h,
                        p.y + (anchor ? anchor_lift : p.height * height_lift),
                        (rect.x + u) / scene.texture_width,
                        (rect.y + v) / scene.texture_height,
                        shadow ? 1.0F : brightness_at(in, p.x, painted_y),
                        opacity
                    };
                    // A map feature keeps the ground's sampling. Its grey image
                    // shares the colour image's place in the frame, and the
                    // fragment stage reads that from terrain_x and terrain_y.
                    if (scenery) {
                        corners[corner].terrain_size = soft_edges ? -7.0F : -6.0F;
                        if (grey != nullptr) {
                            corners[corner].terrain_x = (grey->x + u) / scene.texture_width;
                            corners[corner].terrain_y = (grey->y + v) / scene.texture_height;
                            const auto ground =
                                fog_of_ground(in, p.x, painted_y, corners[corner].brightness);
                            corners[corner].terrain_known = ground.known;
                            corners[corner].terrain_grey = ground.grey;
                        }
                    } else if (soft_edges) {
                        corners[corner].terrain_size = -1;
                    }
                }
                float low_brightness = corners[0].brightness;
                float high_brightness = low_brightness;
                for (std::size_t corner = 1; corner < clipped.count; ++corner) {
                    low_brightness = std::min(low_brightness, corners[corner].brightness);
                    high_brightness = std::max(high_brightness, corners[corner].brightness);
                }
                // Even fog keeps the polygon the ground pass has always emitted.
                // A boundary is split as the terrain under the feature is, in
                // map space, before the swells move the sea bed.
                const int32_t divisions = fog_divisions(in);
                if (grey == nullptr || high_brightness - low_brightness < 0.001F ||
                    divisions <= 1) {
                    for (std::size_t corner = 0; corner < clipped.count; ++corner)
                        move_with_swells(in, corners[corner]);
                    polygon(pass, std::span(corners).first(clipped.count));
                    continue;
                }
                const auto sample_point = [&](const Vertex& a,
                                              const Vertex& b,
                                              const Vertex& c,
                                              int32_t column,
                                              int32_t row) {
                    const float u = static_cast<float>(column) / divisions;
                    const float v = static_cast<float>(row) / divisions;
                    const auto blend = [u, v](float first, float second, float third) {
                        return first + u * (second - first) + v * (third - first);
                    };
                    Vertex result{
                        blend(a.x, b.x, c.x),
                        blend(a.height, b.height, c.height),
                        blend(a.z, b.z, c.z),
                        blend(a.u, b.u, c.u),
                        blend(a.v, b.v, c.v),
                        1.0F,
                        blend(a.opacity, b.opacity, c.opacity),
                        blend(a.emission_r, b.emission_r, c.emission_r),
                        blend(a.emission_g, b.emission_g, c.emission_g),
                        blend(a.emission_b, b.emission_b, c.emission_b),
                        blend(a.terrain_x, b.terrain_x, c.terrain_x),
                        blend(a.terrain_y, b.terrain_y, c.terrain_y),
                        a.terrain_size
                    };
                    const float painted_x = result.x;
                    const float painted_y = result.z - (result.height - surface_lift) * height_lift;
                    result.brightness = brightness_at(in, painted_x, painted_y);
                    const auto ground = fog_of_ground(in, painted_x, painted_y, result.brightness);
                    result.terrain_known = ground.known;
                    result.terrain_grey = ground.grey;
                    move_with_swells(in, result);
                    return result;
                };
                constexpr int32_t row_stride = 5;
                for (std::size_t fan = 1; fan + 1 < clipped.count; ++fan) {
                    const Vertex& a = corners[0];
                    const Vertex& b = corners[fan];
                    const Vertex& c = corners[fan + 1];
                    std::array<Vertex, row_stride * row_stride> samples{};
                    for (int32_t row = 0; row <= divisions; ++row)
                        for (int32_t column = 0; column <= divisions - row; ++column)
                            samples[static_cast<std::size_t>(row * row_stride + column)] =
                                sample_point(a, b, c, column, row);
                    for (int32_t row = 0; row < divisions; ++row)
                        for (int32_t column = 0; column < divisions - row; ++column) {
                            const auto at = [&](int32_t point_column, int32_t point_row) {
                                return samples[static_cast<std::size_t>(
                                    point_row * row_stride + point_column
                                )];
                            };
                            polygon(
                                pass,
                                std::array{
                                    at(column, row), at(column + 1, row), at(column, row + 1)
                                }
                            );
                            if (column + row + 1 < divisions)
                                polygon(
                                    pass,
                                    std::array{
                                        at(column + 1, row),
                                        at(column + 1, row + 1),
                                        at(column, row + 1)
                                    }
                                );
                        }
                }
            }
        }
}

/// Qualifies every packet point through its global raw box, including hidden pieces.
/// The GPU validates that box after its four-corner turn; per-piece boxes alone
/// could admit a wider global-box corner beyond the same local or world limits.
bool root_prefix_packet_in_domain(const ModelDraw& draw, const RootPrefixRecipe& recipe) noexcept {
    const auto& geometry = recipe.geometry;
    if (!geometry || !draw.model.unit || geometry->objects.empty() ||
        geometry->piece_bounds.size() != geometry->objects.size() ||
        geometry->piece_vertices.size() != geometry->objects.size() + 1 ||
        geometry->piece_vertices.front() != 0 ||
        geometry->piece_vertices.back() != geometry->points.size() ||
        !root_prefix_detail::valid_rotation(recipe.rotation))
        return false;
    RootPrefixBounds raw{};
    bool found = false;
    for (std::size_t piece = 0; piece < geometry->objects.size(); ++piece) {
        const auto first = geometry->piece_vertices[piece];
        const auto last = geometry->piece_vertices[piece + 1];
        if (first > last || last > geometry->points.size())
            return false;
        if (first == last)
            continue;
        const auto& box = geometry->piece_bounds[piece];
        if (!root_prefix_detail::bounded_point(box.low) ||
            !root_prefix_detail::bounded_point(box.high) || box.low.x > box.high.x ||
            box.low.y > box.high.y || box.low.z > box.high.z)
            return false;
        if (!found)
            raw = box;
        else {
            raw.low = {
                std::min(raw.low.x, box.low.x),
                std::min(raw.low.y, box.low.y),
                std::min(raw.low.z, box.low.z)
            };
            raw.high = {
                std::max(raw.high.x, box.high.x),
                std::max(raw.high.y, box.high.y),
                std::max(raw.high.z, box.high.z)
            };
        }
        found = true;
    }
    if (!found)
        return false;
    std::array<int64_t, 3> low{
        std::numeric_limits<int64_t>::max(),
        int64_t{raw.low.y} + recipe.placement.y,
        std::numeric_limits<int64_t>::max()
    };
    std::array<int64_t, 3> high{
        std::numeric_limits<int64_t>::min(),
        int64_t{raw.high.y} + recipe.placement.y,
        std::numeric_limits<int64_t>::min()
    };
    for (const auto x : {raw.low.x, raw.high.x})
        for (const auto z : {raw.low.z, raw.high.z}) {
            const auto point = rotate_root_prefix_point({x, 0, z}, recipe.rotation);
            const int64_t placed_x = int64_t{point.x} + recipe.placement.x;
            const int64_t placed_z = int64_t{point.z} + recipe.placement.z;
            low[0] = std::min(low[0], placed_x);
            high[0] = std::max(high[0], placed_x);
            low[2] = std::min(low[2], placed_z);
            high[2] = std::max(high[2], placed_z);
        }
    for (std::size_t axis = 0; axis < low.size(); ++axis)
        if (low[axis] < -root_prefix_local_limit || high[axis] > root_prefix_local_limit)
            return false;
    const auto position = draw.shown_position.value_or(draw.model.unit->position);
    const std::array origin{
        position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
    };
    const std::array placed_low{
        static_cast<float>(low[0]) / fixed_scale,
        static_cast<float>(low[1]) / fixed_scale,
        -(static_cast<float>(high[2]) / fixed_scale)
    };
    const std::array placed_high{
        static_cast<float>(high[0]) / fixed_scale,
        static_cast<float>(high[1]) / fixed_scale,
        -(static_cast<float>(low[2]) / fixed_scale)
    };
    constexpr float world_limit = 32768;
    for (std::size_t axis = 0; axis < origin.size(); ++axis)
        if (origin[axis] < -world_limit || origin[axis] > world_limit ||
            origin[axis] + placed_low[axis] < -world_limit ||
            origin[axis] + placed_high[axis] > world_limit)
            return false;
    return true;
}

/// Encloses a recipe through piece boxes, without resolving source points.
std::optional<RootPrefixViewBounds> root_prefix_view_bounds_uncached(
    const Inputs& in,
    const ModelDraw& draw,
    const RootPrefixRecipe& recipe,
    uint64_t mask = std::numeric_limits<uint64_t>::max()
) noexcept {
    if (!recipe.geometry || !draw.model.instance || !draw.model.unit ||
        recipe.geometry->objects.size() != draw.model.instance->pieces().size() ||
        recipe.geometry->piece_vertices.size() != recipe.geometry->objects.size() + 1)
        return std::nullopt;
    const auto position = draw.shown_position.value_or(draw.model.unit->position);
    const std::array origin{
        position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
    };
    RootPrefixViewBounds result;
    result.low.fill(std::numeric_limits<float>::infinity());
    result.high.fill(-std::numeric_limits<float>::infinity());
    const auto pieces = draw.model.instance->pieces();
    bool found = false;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if (piece >= root_prefix_piece_limit || (mask & (uint64_t{1} << piece)) == 0 ||
            (pieces[piece].flags & static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible)) ==
                0 ||
            recipe.geometry->piece_vertices[piece] == recipe.geometry->piece_vertices[piece + 1])
            continue;
        const auto bounds = root_prefix_piece_bounds(recipe, static_cast<uint32_t>(piece));
        if (!bounds)
            return std::nullopt;
        const std::array low{
            origin[0] + bounds->low.x / fixed_scale,
            origin[1] + bounds->low.y / fixed_scale,
            origin[2] - bounds->high.z / fixed_scale
        };
        const std::array high{
            origin[0] + bounds->high.x / fixed_scale,
            origin[1] + bounds->high.y / fixed_scale,
            origin[2] - bounds->low.z / fixed_scale
        };
        for (std::size_t axis = 0; axis < low.size(); ++axis) {
            if (!std::isfinite(low[axis]) || !std::isfinite(high[axis]))
                return std::nullopt;
            result.low[axis] = std::min(result.low[axis], low[axis]);
            result.high[axis] = std::max(result.high[axis], high[axis]);
        }
        found = true;
    }
    if (!found)
        return std::nullopt;
    for (std::size_t row = 0; row < 2; ++row) {
        float low = in.clip_projection[row * 4 + 3], high = low;
        for (std::size_t axis = 0; axis < result.low.size(); ++axis) {
            const auto coefficient = in.clip_projection[row * 4 + axis];
            low += coefficient * (coefficient < 0 ? result.high[axis] : result.low[axis]);
            high += coefficient * (coefficient < 0 ? result.low[axis] : result.high[axis]);
        }
        if (!std::isfinite(low) || !std::isfinite(high))
            return std::nullopt;
        result.picture[row] = low;
        result.picture[row + 2] = high;
    }
    return result;
}

/// Checks the frame identity and arithmetic before looking at any retained draw.
bool root_prefix_bounds_context(const Inputs& in) noexcept {
    const auto* memo = in.root_prefix_bounds;
    if (!in.root_prefix_enabled || !memo || in.planned.empty() ||
        in.root_prefix_bounds_epoch != memo->epoch || memo->epoch == 0 ||
        memo->draws.size() != in.planned.size() ||
        memo->first_draw != reinterpret_cast<uintptr_t>(in.planned.data()))
        return false;
    for (std::size_t at = 0; at < memo->projection.size(); ++at)
        if (memo->projection[at] != std::bit_cast<uint32_t>(in.clip_projection[at]))
            return false;
    const auto control = base::float_precision::save_float_control();
    return memo->float_control ==
           std::array<uint64_t, 3>{control.older_unit, control.vector_unit, control.arm_unit};
}

/// Maps only an actual current draw-array element; copied references stay uncached.
std::optional<std::size_t>
root_prefix_bounds_index(const Inputs& in, const ModelDraw& draw) noexcept {
    if (!root_prefix_bounds_context(in))
        return std::nullopt;
    const auto address = reinterpret_cast<uintptr_t>(&draw);
    const auto first = in.root_prefix_bounds->first_draw;
    if (address < first || (address - first) % sizeof(ModelDraw) != 0)
        return std::nullopt;
    const auto index = (address - first) / sizeof(ModelDraw);
    return index < in.root_prefix_bounds->draws.size() ? std::optional<std::size_t>{index}
                                                       : std::nullopt;
}

/// Names every piece whose visibility can affect a bounds request.
uint64_t root_prefix_visible_mask(const ModelDraw& draw) noexcept {
    uint64_t mask{};
    const auto pieces = draw.model.instance->pieces();
    for (std::size_t piece = 0; piece < pieces.size(); ++piece)
        if ((pieces[piece].flags & static_cast<uint16_t>(sim::model_runtime::PieceFlag::visible)) !=
            0)
            mask |= uint64_t{1} << piece;
    return mask;
}

/// Returns only a complete matching record; an epoch key never changes under workers.
const RootPrefixBoundsRecord* root_prefix_bounds_record(
    const Inputs& in, const ModelDraw& draw, const RootPrefixRecipe& recipe
) noexcept {
    if (!recipe.geometry || !draw.model.instance || !draw.model.unit ||
        recipe.geometry->objects.size() != draw.model.instance->pieces().size() ||
        recipe.geometry->objects.size() > root_prefix_piece_limit ||
        recipe.geometry->piece_vertices.size() != recipe.geometry->objects.size() + 1)
        return nullptr;
    const auto index = root_prefix_bounds_index(in, draw);
    if (!index)
        return nullptr;
    const auto& memo = *in.root_prefix_bounds;
    const auto& record = memo.draws[*index];
    const auto position = draw.shown_position.value_or(draw.model.unit->position);
    const auto& owned = record.recipe.geometry;
    if (record.epoch != memo.epoch || !owned || owned.get() != recipe.geometry.get() ||
        owned.owner_before(recipe.geometry) || recipe.geometry.owner_before(owned) ||
        record.recipe.rotation.sine != recipe.rotation.sine ||
        record.recipe.rotation.cosine != recipe.rotation.cosine ||
        !root_prefix_detail::same_point(record.recipe.placement, recipe.placement) ||
        record.origin != std::array<int32_t, 3>{position.x, position.y, position.z} ||
        record.visible_mask != root_prefix_visible_mask(draw) ||
        record.piece_count != recipe.geometry->objects.size() ||
        record.first_piece > memo.pieces.size() ||
        record.piece_count > memo.pieces.size() - record.first_piece)
        return nullptr;
    return &record;
}

/// Merges world endpoints in original piece order, then projects the same containing box.
std::optional<RootPrefixViewBounds> merge_root_prefix_bounds(
    const Inputs& in, const RootPrefixBoundsRecord& record, uint64_t mask
) noexcept {
    RootPrefixViewBounds result;
    result.low.fill(std::numeric_limits<float>::infinity());
    result.high.fill(-std::numeric_limits<float>::infinity());
    const uint64_t selected = mask & record.visible_mask & record.nonempty_mask;
    if (selected == 0)
        return std::nullopt;
    for (std::size_t piece = 0; piece < record.piece_count; ++piece) {
        if ((selected & (uint64_t{1} << piece)) == 0)
            continue;
        const auto& bounds = in.root_prefix_bounds->pieces[record.first_piece + piece];
        if (!bounds.valid)
            return std::nullopt;
        for (std::size_t axis = 0; axis < bounds.low.size(); ++axis) {
            if (!std::isfinite(bounds.low[axis]) || !std::isfinite(bounds.high[axis]))
                return std::nullopt;
            result.low[axis] = std::min(result.low[axis], bounds.low[axis]);
            result.high[axis] = std::max(result.high[axis], bounds.high[axis]);
        }
    }
    for (std::size_t row = 0; row < 2; ++row) {
        float low = in.clip_projection[row * 4 + 3], high = low;
        for (std::size_t axis = 0; axis < result.low.size(); ++axis) {
            const auto coefficient = in.clip_projection[row * 4 + axis];
            low += coefficient * (coefficient < 0 ? result.high[axis] : result.low[axis]);
            high += coefficient * (coefficient < 0 ? result.low[axis] : result.high[axis]);
        }
        if (!std::isfinite(low) || !std::isfinite(high))
            return std::nullopt;
        result.picture[row] = low;
        result.picture[row + 2] = high;
    }
    return result;
}

/// Seeds only an unused slot on the caller thread, before any Scene worker starts.
const RootPrefixBoundsRecord* seed_root_prefix_bounds(
    const Inputs& in, const ModelDraw& draw, const RootPrefixRecipe& recipe
) noexcept {
    if (const auto* existing = root_prefix_bounds_record(in, draw, recipe))
        return existing;
    const auto index = root_prefix_bounds_index(in, draw);
    if (!index || !recipe.geometry || !draw.model.instance || !draw.model.unit ||
        recipe.geometry->objects.size() != draw.model.instance->pieces().size() ||
        recipe.geometry->objects.size() > root_prefix_piece_limit ||
        recipe.geometry->piece_vertices.size() != recipe.geometry->objects.size() + 1)
        return nullptr;
    auto& memo = *in.root_prefix_bounds;
    auto& record = memo.draws[*index];
    // A scalar mutation during this epoch deliberately keeps the old uncached path.
    if (record.epoch == memo.epoch || record.piece_count != recipe.geometry->objects.size() ||
        record.first_piece > memo.pieces.size() ||
        record.piece_count > memo.pieces.size() - record.first_piece)
        return nullptr;
    record.recipe = recipe;
    const auto position = draw.shown_position.value_or(draw.model.unit->position);
    record.origin = {position.x, position.y, position.z};
    record.visible_mask = root_prefix_visible_mask(draw);
    record.nonempty_mask = 0;
    record.domain = root_prefix_packet_in_domain(draw, recipe);
    record.full_view_valid = false;
    record.epoch = memo.epoch;
    if (!record.domain)
        return &record;
    const std::array origin{
        position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
    };
    for (std::size_t piece = 0; piece < record.piece_count; ++piece) {
        auto& cached = memo.pieces[record.first_piece + piece];
        cached = {};
        const auto bit = uint64_t{1} << piece;
        if (recipe.geometry->piece_vertices[piece] == recipe.geometry->piece_vertices[piece + 1])
            continue;
        record.nonempty_mask |= bit;
        if ((record.visible_mask & bit) == 0)
            continue;
        const auto box = root_prefix_piece_bounds(recipe, static_cast<uint32_t>(piece));
        if (!box)
            continue;
        cached.fixed = *box;
        cached.low = {
            origin[0] + box->low.x / fixed_scale,
            origin[1] + box->low.y / fixed_scale,
            origin[2] - box->high.z / fixed_scale
        };
        cached.high = {
            origin[0] + box->high.x / fixed_scale,
            origin[1] + box->high.y / fixed_scale,
            origin[2] - box->low.z / fixed_scale
        };
        cached.valid = true;
    }
    const auto full = merge_root_prefix_bounds(in, record, std::numeric_limits<uint64_t>::max());
    if (full) {
        record.full_view = *full;
        record.full_view_valid = true;
    }
    return &record;
}

/// Reuses serially seeded pieces without changing worker-owned state or float order.
std::optional<RootPrefixViewBounds> root_prefix_view_bounds(
    const Inputs& in,
    const ModelDraw& draw,
    const RootPrefixRecipe& recipe,
    uint64_t mask = std::numeric_limits<uint64_t>::max()
) noexcept {
    if (const auto* record = root_prefix_bounds_record(in, draw, recipe)) {
        if ((mask & record->visible_mask) == record->visible_mask)
            return record->full_view_valid ? std::optional{record->full_view} : std::nullopt;
        return merge_root_prefix_bounds(in, *record, mask);
    }
    return root_prefix_view_bounds_uncached(in, draw, recipe, mask);
}

/// How a model's draw casts its shadow, as the game lays it from its
/// picture (read_shadows), before the picture is read.
struct DrawShadow {
    bool casts{};    ///< it casts one
    bool building{}; ///< a building's sheared silhouette (ShadowShape::leaning)
    bool digger{};
    /// An aircraft above what lies under it, with New unit shadows on.
    bool aircraft{};
    /// Its soft shadow, which lies on the water under it: an aircraft's
    /// whose picture is at most 256 pixels a side.
    bool soft{};
    FixedPoint position{}; ///< where the model is drawn
    float receiver{};      ///< the height under it, never below the sea's
    float altitude{};      ///< its height above that
};

/// Returns how a model's draw casts its shadow, if it casts one: as the frame
/// says the game shapes it (MeshShadow), from the picture that says what it
/// covers. Ordinary draws require that picture's pixels or verified metadata;
/// owned root bodies cast their declared physical mesh.
///
/// @param in the frame
/// @param drawn the model's draw
/// @return how it casts
DrawShadow shadow_of_draw(const Inputs& in, const Drawn& drawn) {
    using present::scene::ShadowShape;
    DrawShadow shadow;
    const MeshDraw& mesh = drawn.mesh;
    if (shadow_level(in) == 0 || !mesh.drawn || mesh.shadow.shape == ShadowShape::none)
        return shadow;
    const bool building = mesh.shadow.shape == ShadowShape::leaning;
    if (drawn.prefix == nullptr) {
        const auto width = building ? mesh.shadow.picture.width : mesh.image.width;
        const auto height = building ? mesh.shadow.picture.height : mesh.image.height;
        // A picture left undrawn was checked against the current card type
        // before the passes began. Only its geometry casts; no reader sees it.
        const bool readable = building ? !mesh.shadow.picture.rows.empty()
                                       : mesh.image.indices != nullptr ||
                                             (in.geometry_shadow_metadata && mesh.image.held);
        if (!readable || width <= 0 || height <= 0 ||
            static_cast<std::size_t>(width) * static_cast<std::size_t>(height) > maximum_vertices)
            return shadow;
    }
    shadow.casts = true;
    shadow.building = building;
    shadow.digger = mesh.digger;
    shadow.position = mesh.position;
    const auto& position = shadow.position;
    shadow.receiver =
        std::max(height_at(*in.map, position.x / 65536, position.z / 65536), float(sea_level(in)));
    shadow.altitude = std::max(0.0F, position.y / fixed_scale - shadow.receiver);
    if (drawn.prefix != nullptr)
        return shadow;
    shadow.aircraft = in.new_unit_shadows && mesh.flies && shadow.altitude > 0;
    shadow.soft = shadow.aircraft && mesh.image.width <= 256 && mesh.image.height <= 256;
    return shadow;
}

/// Whether the card casts a model's shadow from its type's model rather
/// than the scene laying it from its picture: with models on the card, for
/// a model whose type the card holds, any shadow but an aircraft's soft one.
///
/// @param in the frame
/// @param scene the frame, whose draws' types are found
/// @param index the draw's place in Frame::meshes
/// @param shadow how it casts (shadow_of_draw)
/// @return true where the models pass casts it
bool shadow_on_card(
    const Inputs& in, const Scene& scene, std::size_t index, const DrawShadow& shadow
) {
    const auto& types = scene.card_types.draw_types;
    return in.models_on_card && shadow.casts && !shadow.soft && index < types.size() &&
           types[index] >= 0 && !in.frame->meshes[index].layered;
}

/// The models' draws each band of the shadow pass reads and draws.
constexpr std::size_t shadow_band_draws = 32;
/// The cards' draws in each band of the effect cards laid on the ground.
constexpr std::size_t ground_card_band_draws = 64;

/// Reads the shadows a band of the models' draws casts from their units'
/// pictures, restoring each picture's real silhouette without synthesising
/// a shape: each shadow's material and where it lies, before the frame's
/// own materials are packed (pack_shadows).
///
/// @param in the frame
/// @param scene the frame, for the materials' digests
/// @param[out] band the band's shadows, read afresh
/// @param first the band's first draw in Frame::meshes
/// @param last the draw after its last
void read_shadows(
    const Inputs& in, const Scene& scene, ShadowBand& band, std::size_t first, std::size_t last
) {
    band.pictures.clear();
    band.texels.clear();
    band.failure = nullptr;
    if (shadow_level(in) == 0)
        return;
    for (std::size_t index = first; index < last; ++index) {
        if (index < scene.unit_detail.size() && scene.unit_detail[index].marker)
            continue;
        const auto drawn = drawn_at(in, index);
        const auto shadow = shadow_of_draw(in, drawn);
        // A shadow the card casts from its model is not read here.
        if (!shadow.casts || shadow_on_card(in, scene, index, shadow))
            continue;
        const auto& cast = drawn.mesh.shadow;
        const auto& own = drawn.mesh.image;
        const bool building = shadow.building;
        const int32_t width = building ? cast.picture.width : own.width;
        const int32_t height = building ? cast.picture.height : own.height;
        const int32_t image_x = building ? cast.picture.origin_x : own.origin_x;
        const int32_t image_y = building ? cast.picture.origin_y : own.origin_y;
        const auto count = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
        const auto position = shadow.position;
        const float shadow_x = position.x / fixed_scale + present::scene::shadow_offset_x - image_x;
        const float shadow_y = position.z / fixed_scale - cast.ground * height_lift - image_y;
        std::optional<present::scene::FixedPoint> turns_about;
        PaintedBox bounds{shadow_x, shadow_y, shadow_x + width, shadow_y + height};
        if (building && drawn.mesh.model != nullptr && drawn.mesh.model->painted) {
            const auto turn = picture_turn(in.view_direction);
            if (turn.across[0] != 1) {
                const auto ground = static_cast<int32_t>(cast.ground * fixed_scale);
                turns_about = {position.x, ground, position.z};
                // An anchored decal walks the ground in world rows.
                const float x = position.x / fixed_scale;
                const float y = position.z / fixed_scale;
                const float left = shadow_x - x;
                const float top = -static_cast<float>(image_y);
                bounds = turned_box(turn, x, y, {left, top, left + width, top + height});
            }
        }
        if (bounds.right <= std::floor(float(in.left) / cell_edge) * cell_edge ||
            bounds.bottom <= std::floor(float(in.top) / cell_edge) * cell_edge ||
            bounds.left >= std::ceil(float(in.right) / cell_edge) * cell_edge ||
            bounds.top >= std::ceil(float(in.bottom) / cell_edge) * cell_edge)
            continue;
        // The coverage goes after the band's other materials.
        const std::size_t start = band.texels.size();
        if (building) {
            // A row stream draws what it writes: over two fills, what either
            // changed.
            const Rect32 rectangle{0, 0, width - 1, height - 1};
            auto& pixels = band.pixels;
            pixels.assign(2 * count, 0x00);
            std::fill(
                pixels.begin() + static_cast<std::ptrdiff_t>(count), pixels.end(), uint8_t{0xff}
            );
            if (!present::decode_rle_rows(
                    pixels.data(), width, rectangle, cast.picture.rows, rectangle
                ) ||
                !present::decode_rle_rows(
                    pixels.data() + count, width, rectangle, cast.picture.rows, rectangle
                ))
                continue;
            band.texels.resize(start + count);
            for (std::size_t pixel = 0; pixel < count; ++pixel)
                band.texels[start + pixel] = pixels[pixel] != 0x00 || pixels[count + pixel] != 0xff;
        } else if (own.indices != nullptr) {
            band.texels.resize(start + count);
            for (std::size_t pixel = 0; pixel < count; ++pixel)
                band.texels[start + pixel] =
                    own.indices[pixel] != own.key &&
                    (cast.clear_up_to < 0 || own.depth == nullptr ||
                     own.depth[pixel] > static_cast<uint8_t>(cast.clear_up_to));
        } else {
            continue;
        }
        const auto coverage = std::span(band.texels).subspan(start, count);
        const float receiver = shadow.receiver;
        const float altitude = shadow.altitude;
        const bool aircraft = shadow.aircraft;
        ShadowPicture picture;
        picture.texels = start;
        picture.turns_about = turns_about;
        if (cast.opacity)
            picture.strength = static_cast<float>(*cast.opacity) / (0.5F * 255.0F);
        if (aircraft && width <= 256 && height <= 256) {
            const uint32_t radius = renderer_aircraft_shadow::edge_radius(altitude);
            uint64_t key = hash_start;
            key = mix_word(key, static_cast<uint64_t>(width));
            key = mix_word(key, static_cast<uint64_t>(height));
            key = mix_word(key, radius);
            key = mix_bytes(key, coverage);
            // The blurred silhouette takes the coverage's place.
            const auto alpha = renderer_aircraft_shadow::soften(
                coverage, static_cast<uint32_t>(width), static_cast<uint32_t>(height), radius
            );
            band.texels.resize(start);
            band.texels.insert(band.texels.end(), alpha.begin(), alpha.end());
            const float padding = static_cast<float>(radius) * 2.0F;
            picture.width = static_cast<uint32_t>(width) + radius * 4;
            picture.height = static_cast<uint32_t>(height) + radius * 4;
            picture.aircraft_key = key;
            picture.left =
                position.x / fixed_scale + present::scene::shadow_offset_x - (image_x + padding);
            picture.top = position.z / fixed_scale - receiver * height_lift - (image_y + padding);
            picture.soft = true;
            picture.digest = frame_material_digest(
                scene, *in.palette, picture.width, picture.height, alpha, true
            );
        } else {
            picture.width = static_cast<uint32_t>(width);
            picture.height = static_cast<uint32_t>(height);
            picture.left = shadow_x;
            picture.top = shadow_y;
            picture.digest = frame_material_digest(
                scene, *in.palette, picture.width, picture.height, coverage, false
            );
        }
        band.pictures.push_back(picture);
    }
}

/// Packs a band's shadows' materials among the frame's own, in the band's
/// order (frame_material): an aircraft's soft shadow cast before by the
/// same silhouette, blurred alike, takes the same material.
///
/// @param[in,out] pass the shadow pass: one that may not pack the other
///     materials stops at a shadow whose material goes with them, or that
///     fails
/// @param[in,out] frame the frame's own materials packed so far
/// @param[in,out] band the band, each shadow packed given its rectangle
/// @param band_index the band's place among the pass's bands
/// @param first the first shadow to pack
/// @param last the shadow after the last
/// @param[out] writes the materials new in the rows, whose texels are
///     written once the passes before are joined; null writes them now
/// @return the first shadow not packed, last once all are
std::size_t pack_shadows(
    Pass& pass,
    FramePacking& frame,
    ShadowBand& band,
    std::size_t band_index,
    std::size_t first,
    std::size_t last,
    std::vector<FrameWrite>* writes
) {
    for (std::size_t index = first; index < last; ++index) {
        auto& picture = band.pictures[index];
        const auto texels =
            std::span<const uint8_t>(band.texels)
                .subspan(picture.texels, static_cast<std::size_t>(picture.width) * picture.height);
        if (picture.soft) {
            const auto found = frame.aircraft_shadows.find(picture.aircraft_key);
            if (found != frame.aircraft_shadows.end()) {
                picture.rectangle = found->second;
                continue;
            }
        }
        // A shadow that stops the pass is packed again from the start, by
        // the thread that builds the frame, which raises any failure in it
        // in the passes' order.
        const uint64_t material_area = frame.material_area;
        const uint64_t spilled_area = frame.spilled_area;
        bool written{};
        try {
            picture.rectangle = frame_material(
                pass,
                frame,
                picture.digest,
                picture.width,
                picture.height,
                texels,
                picture.soft,
                written
            );
        } catch (...) {
            if (pass.packing)
                throw;
            frame.material_area = material_area;
            frame.spilled_area = spilled_area;
            return index;
        }
        if (picture.soft)
            frame.aircraft_shadows.emplace(picture.aircraft_key, picture.rectangle);
        if (!written)
            continue;
        if (writes != nullptr)
            writes->push_back(
                {picture.rectangle,
                 picture.width,
                 picture.height,
                 band_index,
                 picture.texels,
                 picture.soft}
            );
        else
            write_frame_material(
                pass.scene, picture.rectangle, picture.width, picture.height, texels, picture.soft
            );
    }
    return last;
}

/// Lays a band's packed shadows on the ground under their units.
///
/// @param in the frame
/// @param[in,out] pass the shadow pass, listing the band
/// @param band the band, its shadows packed
/// @param first the first shadow to lay
/// @param last the shadow after the last
void draw_shadows(
    const Inputs& in, Pass& pass, const ShadowBand& band, std::size_t first, std::size_t last
) {
    const float half =
        0.5F * std::min(shadow_level(in), model::shadow_full_level) / model::shadow_full_level;
    const auto turn = picture_turn(in.view_direction);
    for (std::size_t index = first; index < last; ++index) {
        const auto& picture = band.pictures[index];
        const float opacity = half * picture.strength;
        const auto* anchor = picture.turns_about ? &*picture.turns_about : nullptr;
        decal(
            in,
            pass,
            picture.rectangle,
            picture.left,
            picture.top,
            opacity,
            true,
            anchor,
            1,
            picture.soft,
            picture.soft,
            false,
            nullptr,
            {static_cast<float>(picture.width), static_cast<float>(picture.height)},
            anchor != nullptr,
            anchor != nullptr ? &turn : nullptr
        );
        ++pass.list.drawn;
    }
}

/// Splits ground geometry at a world map coordinate, retaining its material and fog.
///
/// @param source a convex piece of ground
/// @param horizontal split at a map column, rather than a world row
/// @param edge the column or row
/// @param greater keep the side at or past the edge, rather than before it
/// @param[out] result the piece's side of the edge, emptied first, and left
///     empty when it has no area; its storage is reused
void clip_foundation(
    std::span<const Vertex> source,
    bool horizontal,
    float edge,
    bool greater,
    std::vector<Vertex>& result
) {
    result.clear();
    if (source.empty())
        return;
    const auto coordinate = [horizontal](const Vertex& vertex) {
        return horizontal ? vertex.x : vertex.z;
    };
    auto previous = source.back();
    bool previous_inside = greater ? coordinate(previous) >= edge : coordinate(previous) <= edge;
    for (const auto& current : source) {
        const bool inside = greater ? coordinate(current) >= edge : coordinate(current) <= edge;
        if (inside != previous_inside) {
            const float t =
                (edge - coordinate(previous)) / (coordinate(current) - coordinate(previous));
            result.push_back(
                {std::lerp(previous.x, current.x, t),
                 std::lerp(previous.height, current.height, t),
                 std::lerp(previous.z, current.z, t),
                 std::lerp(previous.u, current.u, t),
                 std::lerp(previous.v, current.v, t),
                 std::lerp(previous.brightness, current.brightness, t),
                 std::lerp(previous.opacity, current.opacity, t),
                 std::lerp(previous.emission_r, current.emission_r, t),
                 std::lerp(previous.emission_g, current.emission_g, t),
                 std::lerp(previous.emission_b, current.emission_b, t),
                 std::lerp(previous.terrain_x, current.terrain_x, t),
                 std::lerp(previous.terrain_y, current.terrain_y, t),
                 previous.terrain_size,
                 std::lerp(previous.terrain_known, current.terrain_known, t),
                 std::lerp(previous.terrain_grey, current.terrain_grey, t)}
            );
            result.back().water_art = std::lerp(previous.water_art, current.water_art, t);
        }
        if (inside)
            result.push_back(current);
        previous = current;
        previous_inside = inside;
    }
    double area{};
    for (std::size_t i = 0; i < result.size(); ++i) {
        const auto& a = result[i];
        const auto& b = result[(i + 1) % result.size()];
        area += double(a.x) * (b.z) - double(b.x) * (a.z);
    }
    if (std::abs(area) < 0.000001)
        result.clear();
}

/// Where a structure's base piece, the root every other piece of its model
/// hangs from, meets the ground. The reach and the depth live with the
/// shared levelling both games call.
using BasePiece = oa::app::structure_ground::BasePiece;

/// Measures a structure's base piece as the models pass draws it: every face
/// but the selection plate, at the piece's pose this frame. The other pieces
/// move (guns, doors, hatches) and may sink below the ground by design, so
/// they leave the ground as it is.
///
/// @param drawn the structure's draw
/// @param x the map column its model stands on, in map pixels
/// @param z the world row its model stands on
/// @return the base piece; at no depth and empty when the model draws none
BasePiece base_piece(const Drawn& drawn, float x, float z) {
    BasePiece result;
    if (drawn.mesh.model == nullptr || drawn.mesh.model->model == nullptr)
        return result;
    // The model's first object is the one its others hang from.
    const auto root =
        std::find_if(drawn.pieces.begin(), drawn.pieces.end(), [](const MeshPiece& piece) {
            return piece.object == 0;
        });
    const auto& objects = drawn.mesh.model->model->objects;
    const auto covers = drawn.mesh.model->objects;
    if (root == drawn.pieces.end() || (root->flags & present::scene::piece_visible) == 0 ||
        objects.empty() || covers.empty())
        return result;
    const auto& object = objects.front();
    for (const auto& face : covers.front().faces) {
        if (static_cast<int32_t>(face.primitive) == object.selection_primitive ||
            face.primitive >= object.primitives.size())
            continue;
        const auto& source = object.primitives[face.primitive];
        if (source.vertex_indices.size() < 3)
            continue;
        for (const auto index : source.vertex_indices) {
            if (index >= root->points.size())
                continue;
            const auto& point = root->points[index];
            const float below = -(point.y / fixed_scale);
            const float corner_x = x + point.x / fixed_scale;
            const float corner_z = z - point.z / fixed_scale;
            oa::app::structure_ground::note_base_corner(result, below, corner_x, corner_z);
        }
    }
    return result;
}

/// Where the frame's drawn structures level the ground: their plots,
/// sorted, with an index of them by place so that each triangle cut visits
/// only the structures near it. Very large plots retain a bounded global
/// fallback.
struct Plots {
    std::vector<Foundation> plots{};
    /// The plots that reach each bin of the map, in plot order, by
    /// plot_bin_key.
    std::unordered_map<uint64_t, std::vector<std::size_t>> bins{};
    std::vector<std::size_t> global{}; ///< the plots every triangle visits
    /// The bounds of every plot with the ground blended around it.
    float left{};
    float right{};
    float top{};
    float bottom{};
};

/// The ground rises back to the terrain over this many map pixels around a plot.
constexpr float plot_blend_width = cell_edge;

/// A plot bin's edge, in map pixels.
constexpr float plot_bin_edge = 128;

/// The most bins one plot is listed in; a larger one is visited by every triangle.
constexpr std::size_t maximum_plot_bins = 64;

/// @param coordinate a map column, or a world row
/// @return the bin holding it along its axis
int32_t plot_bin(float coordinate) {
    return static_cast<int32_t>(std::floor(coordinate / plot_bin_edge));
}

/// @param x a bin along the map's columns
/// @param y a bin along its world rows
/// @return the bin's key in Plots::bins
uint64_t plot_bin_key(int32_t x, int32_t y) {
    return (uint64_t{static_cast<uint32_t>(y)} << 32) | static_cast<uint32_t>(x);
}

/// @return whether one plot comes before another in a frame's plots
bool plot_before(const Foundation& a, const Foundation& b) {
    return std::array{a.left, a.right, a.top, a.bottom, a.height} <
           std::array{b.left, b.right, b.top, b.bottom, b.height};
}

/// Lists the plots of the frame's drawn structures on the ground
/// (foundations), without changing map or unit records.
///
/// @param in the frame
/// @param[out] plots the plots, sorted and indexed; none when no structure
///     levels the ground
void plan_plots(const Inputs& in, Plots& plots) {
    plots = {};
    for (std::size_t index = 0; index < in.frame->meshes.size(); ++index) {
        const auto drawn = drawn_at(in, index);
        const auto& mesh = drawn.mesh;
        if (!mesh.drawn || mesh.on_map || !mesh.structure || mesh.footprint_x <= 0 ||
            mesh.footprint_z <= 0 || mesh.flies || mesh.hovers || mesh.floats || mesh.digger)
            continue;
        const float height = mesh.position.y / fixed_scale;
        if (height < sea_level(in))
            continue;
        const float centre_x = mesh.position.x / fixed_scale;
        const float centre_y = mesh.position.z / fixed_scale;
        if (fog_at(
                in.sight,
                static_cast<int32_t>(centre_x),
                static_cast<int32_t>(centre_y - height * height_lift)
            ) == Fog::black)
            continue;
        // Canonical footprints already include the building's facing.
        const float half_width = mesh.footprint_x * cell_edge * 0.5F;
        const float half_depth = mesh.footprint_z * cell_edge * 0.5F;
        const auto footing = base_piece(drawn, centre_x, centre_y);
        const float left = std::min(centre_x - half_width, footing.left);
        const float right = std::max(centre_x + half_width, footing.right);
        const float top = std::min(centre_y - half_depth, footing.top);
        const float bottom = std::max(centre_y + half_depth, footing.bottom);
        plots.plots.push_back({left, right, top, bottom, height - footing.depth});
    }
    auto& sorted = plots.plots;
    if (sorted.empty())
        return;
    std::sort(sorted.begin(), sorted.end(), plot_before);
    std::size_t references{};
    for (std::size_t index = 0; index < sorted.size(); ++index) {
        const auto& plot = sorted[index];
        const int32_t x0 = plot_bin(plot.left - plot_blend_width);
        const int32_t x1 = plot_bin(plot.right + plot_blend_width);
        const int32_t y0 = plot_bin(plot.top - plot_blend_width);
        const int32_t y1 = plot_bin(plot.bottom + plot_blend_width);
        const auto count = static_cast<uint64_t>(int64_t{x1} - x0 + 1) *
                           static_cast<uint64_t>(int64_t{y1} - y0 + 1);
        if (count > maximum_plot_bins || count + references > maximum_vertices) {
            plots.global.push_back(index);
            continue;
        }
        references += static_cast<std::size_t>(count);
        for (int32_t y = y0; y <= y1; ++y)
            for (int32_t x = x0; x <= x1; ++x)
                plots.bins[plot_bin_key(x, y)].push_back(index);
    }
    plots.left = sorted[0].left - plot_blend_width;
    plots.right = sorted[0].right + plot_blend_width;
    plots.top = sorted[0].top - plot_blend_width;
    plots.bottom = sorted[0].bottom + plot_blend_width;
    for (const auto& plot : sorted) {
        plots.left = std::min(plots.left, plot.left - plot_blend_width);
        plots.right = std::max(plots.right, plot.right + plot_blend_width);
        plots.top = std::min(plots.top, plot.top - plot_blend_width);
        plots.bottom = std::max(plots.bottom, plot.bottom + plot_blend_width);
    }
}

/// Finds the plots whose bins an area reaches, in plot order.
///
/// @param plots the frame's plots
/// @param[in,out] indices memory for the plots of an area of several bins
/// @param min_x the area's least map column
/// @param max_x its greatest
/// @param min_y its least world row
/// @param max_y its greatest
/// @return the plots, good until indices changes
std::span<const std::size_t> nearby_plots(
    const Plots& plots,
    std::vector<std::size_t>& indices,
    float min_x,
    float max_x,
    float min_y,
    float max_y
) {
    const int32_t x0 = plot_bin(min_x), x1 = plot_bin(max_x);
    const int32_t y0 = plot_bin(min_y), y1 = plot_bin(max_y);
    // Most triangles occupy one bin. Its entries already follow plot order.
    if (x0 == x1 && y0 == y1 && plots.global.empty()) {
        if (const auto found = plots.bins.find(plot_bin_key(x0, y0)); found != plots.bins.end())
            return found->second;
        return {};
    }
    indices.assign(plots.global.begin(), plots.global.end());
    const auto count =
        static_cast<uint64_t>(int64_t{x1} - x0 + 1) * static_cast<uint64_t>(int64_t{y1} - y0 + 1);
    if (count > maximum_plot_bins) {
        indices.resize(plots.plots.size());
        for (std::size_t i = 0; i < plots.plots.size(); ++i)
            indices[i] = i;
        return indices;
    }
    for (int32_t y = y0; y <= y1; ++y)
        for (int32_t x = x0; x <= x1; ++x)
            if (const auto found = plots.bins.find(plot_bin_key(x, y)); found != plots.bins.end())
                indices.insert(indices.end(), found->second.begin(), found->second.end());
    std::sort(indices.begin(), indices.end());
    indices.erase(std::unique(indices.begin(), indices.end()), indices.end());
    return indices;
}

/// What a thread cutting plots keeps from triangle to triangle and from
/// frame to frame, so that cutting allocates almost nothing.
struct PlotCutting {
    std::vector<std::size_t> indices{}; ///< nearby_plots' memory
    /// The pieces of the triangle being cut, and those of its next split.
    std::vector<std::vector<Vertex>> pieces{};
    std::vector<std::vector<Vertex>> split{};
    /// The vertices listed for the triangles a plot reached.
    std::vector<std::array<std::size_t, 2>> affected_ranges{};
};

/// Cuts the frame's plots into triangles of the ground, or of what lies on
/// it, and levels them there (foundations). Each triangle a plot reaches is
/// split at the plot's edges and the blend's, and its pieces take its
/// place; the others are copied as they are. Each triangle is cut alone,
/// so a run of triangles cut in parts gives the triangles it gives whole.
///
/// The ground under a plot lies flat a little below the structure's
/// height, or below its base piece's lowest corner where that is lower, so
/// that no part of the base is hidden at any angle; it rises back to the
/// terrain over one cell around. Ground decals share the split geometry and
/// keep their small lift above the levelled ground.
///
/// @param plots the frame's plots, at least one
/// @param source the triangles
/// @param decals the triangles lie on the ground, rather than being it
/// @param[in,out] out where the triangles go, after what it holds already:
///     a whole number of triangles
/// @return true when a plot reached any of the triangles
bool cut_plots(
    const Plots& plots, std::span<const Vertex> source, bool decals, std::vector<Vertex>& out
) {
    constexpr float blend_width = plot_blend_width;
    constexpr float ground_separation = 0.1F;
    constexpr float decal_lift = 0.05F;
    thread_local PlotCutting cutting;
    auto& indices = cutting.indices;
    auto& pieces = cutting.pieces;
    auto& split = cutting.split;
    auto& affected_ranges = cutting.affected_ranges;
    affected_ranges.clear();
    const auto& sorted = plots.plots;
    bool reached{};
    std::size_t piece_count{};
    std::size_t split_count{};
    const auto next_split = [&split, &split_count]() -> std::vector<Vertex>& {
        if (split_count == split.size())
            split.emplace_back();
        return split[split_count++];
    };
    const auto fan = [&out](std::span<const Vertex> corners) {
        if (corners.size() < 3)
            return;
        for (std::size_t corner = 1; corner + 1 < corners.size(); ++corner)
            out.insert(out.end(), {corners[0], corners[corner], corners[corner + 1]});
    };
    std::size_t pending_begin{};
    // Most geometry lies outside foundations. Copy each untouched run once.
    const auto copy_pending = [&](std::size_t end) {
        out.insert(out.end(), source.begin() + pending_begin, source.begin() + end);
        pending_begin = end;
    };
    for (std::size_t first = 0; first + 2 < source.size(); first += 3) {
        const auto triangle = source.subspan(first, 3);
        float min_x = triangle[0].x, max_x = min_x;
        float min_y = triangle[0].z, max_y = min_y;
        for (const auto& vertex : triangle) {
            min_x = std::min(min_x, vertex.x);
            max_x = std::max(max_x, vertex.x);
            const float y = vertex.z;
            min_y = std::min(min_y, y);
            max_y = std::max(max_y, y);
        }
        if (max_x <= plots.left || min_x >= plots.right || max_y <= plots.top ||
            min_y >= plots.bottom) {
            continue;
        }
        piece_count = 0;
        bool affected{};
        for (const auto plot_index : nearby_plots(plots, indices, min_x, max_x, min_y, max_y)) {
            const auto& [left, right, top, bottom, height] = sorted[plot_index];
            if (max_x <= left - blend_width || min_x >= right + blend_width ||
                max_y <= top - blend_width || min_y >= bottom + blend_width)
                continue;
            affected = true;
            if (piece_count == 0) {
                if (pieces.empty())
                    pieces.emplace_back();
                pieces.front().assign(triangle.begin(), triangle.end());
                piece_count = 1;
            }
            for (const bool horizontal : {true, false}) {
                const float low = horizontal ? left : top;
                const float high = horizontal ? right : bottom;
                for (const float edge : {low - blend_width, low, high, high + blend_width}) {
                    split_count = 0;
                    for (std::size_t index = 0; index < piece_count; ++index) {
                        auto& piece = pieces[index];
                        float minimum = std::numeric_limits<float>::infinity();
                        float maximum = -minimum;
                        double area{};
                        for (std::size_t i = 0; i < piece.size(); ++i) {
                            const auto& a = piece[i];
                            const auto& b = piece[(i + 1) % piece.size()];
                            const float coordinate = horizontal ? a.x : a.z;
                            minimum = std::min(minimum, coordinate);
                            maximum = std::max(maximum, coordinate);
                            area += double(a.x) * (b.z) - double(b.x) * (a.z);
                        }
                        if (minimum >= edge || maximum <= edge) {
                            // Neither half needs new vertices. Keep the same area
                            // rejection as clipping, including degenerate borders.
                            if (std::abs(area) >= 0.000001)
                                std::swap(next_split(), piece);
                            continue;
                        }
                        for (const bool greater : {false, true}) {
                            auto& side = next_split();
                            clip_foundation(piece, horizontal, edge, greater, side);
                            if (side.size() < 3)
                                --split_count;
                        }
                    }
                    std::swap(pieces, split);
                    piece_count = split_count;
                }
            }
        }
        if (!affected)
            continue;
        reached = true;
        copy_pending(first);
        const auto output_begin = out.size();
        if (piece_count == 0)
            fan(triangle);
        else
            for (std::size_t index = 0; index < piece_count; ++index)
                fan(pieces[index]);
        if (!affected_ranges.empty() && affected_ranges.back()[1] == output_begin)
            affected_ranges.back()[1] = out.size();
        else
            affected_ranges.push_back({output_begin, out.size()});
        pending_begin = first + 3;
    }
    copy_pending(source.size());
    // Blend once from the original terrain. An interior always wins over a
    // neighbouring skirt; tied skirts choose a stable height, not draw order.
    std::span<const std::size_t> candidates;
    for (const auto& range : affected_ranges)
        for (std::size_t index = range[0]; index < range[1]; ++index) {
            if (index % 3 == 0) {
                const auto& a = out[index];
                const auto& b = out[index + 1];
                const auto& c = out[index + 2];
                const float ay = a.z;
                const float by = b.z;
                const float cy = c.z;
                candidates = nearby_plots(
                    plots,
                    indices,
                    std::min({a.x, b.x, c.x}),
                    std::max({a.x, b.x, c.x}),
                    std::min({ay, by, cy}),
                    std::max({ay, by, cy})
                );
            }
            if (candidates.empty())
                continue;
            auto& vertex = out[index];
            const float y = vertex.z;
            const std::size_t first = index / 3 * 3;
            float centre_x{}, centre_y{};
            for (std::size_t corner = first; corner < first + 3; ++corner) {
                centre_x += out[corner].x / 3;
                centre_y += out[corner].z / 3;
            }
            const auto levelled = oa::app::structure_ground::levelled_ground(
                vertex.x,
                y,
                centre_x,
                centre_y,
                vertex.height,
                std::span<const Foundation>{sorted},
                candidates,
                blend_width,
                ground_separation,
                decals ? decal_lift : 0.0F
            );
            if (levelled.applied)
                vertex.height = levelled.height;
        }
    return reached;
}

/// The camera-facing card's float basis.
struct StandingAxes {
    std::array<float, 3> right{}, up{};
    std::array<float, 3> toward{}; ///< the unit step towards the camera
};

/// Tests the fog cells that contribute to a painted rectangle. A building
/// takes its shade at the base and only needs the edge of explored ground.
bool uneven_fog(
    const Inputs& in,
    const std::array<float, 2>& least,
    const std::array<float, 2>& most,
    bool exploration_only = false
) {
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    if (in.sight.width <= 0 || in.sight.height <= 0)
        return false;
    // Each cell blends into the ones about it.
    const auto cell = [](float at, int32_t more, int32_t count) {
        return std::clamp(static_cast<int32_t>(std::floor(at / fog_edge)) + more, 0, count - 1);
    };
    const int32_t left = cell(least[0], -1, in.sight.width);
    const int32_t right = cell(most[0], 1, in.sight.width);
    const int32_t top = cell(least[1], -1, in.sight.height);
    const int32_t bottom = cell(most[1], 1, in.sight.height);
    const auto shade = [&](int32_t column, int32_t row) {
        const auto fog = fog_at(in.sight, column * fog_edge, row * fog_edge);
        return exploration_only && fog == Fog::grey ? Fog::seen : fog;
    };
    const auto fog = shade(left, top);
    for (int32_t row = top; row <= bottom; ++row)
        for (int32_t column = left; column <= right; ++column)
            if (shade(column, row) != fog)
                return true;
    return false;
}

/// Where the ground behind a model or card point is painted on the map.
std::array<float, 2> fog_place(
    const TerrainGrid& map,
    const std::array<float, 3>& toward,
    float ground,
    const std::array<float, 3>& point
);

/// Computes the basis of every standing effect card.
/// @param view_direction direction toward the camera, in x,height,z order
/// @return the exact across and above vectors used by standing effects
StandingAxes standing_axes(const std::array<float, 3>& view_direction) {
    auto direction = view_direction;
    float horizontal = std::hypot(direction[0], direction[2]);
    std::array<float, 3> toward{};
    if (const float reach = std::hypot(horizontal, direction[1]); reach > 0)
        for (std::size_t axis = 0; axis < toward.size(); ++axis)
            toward[axis] = direction[axis] / reach;
    if (horizontal < 0.0001F) {
        direction = {0, 1, height_lift};
        horizontal = height_lift;
    }
    const float length = std::hypot(horizontal, direction[1]);
    const std::array right{direction[2] / horizontal, 0.0F, -direction[0] / horizontal};
    const float vertical_scale = std::sqrt(1 + height_lift * height_lift);
    const std::array up{
        direction[1] * right[2] / length / vertical_scale,
        horizontal / length / vertical_scale,
        -direction[1] * right[0] / length / vertical_scale
    };
    return {right, up, toward};
}

/// Finds the way a face of a model turns.
///
/// @param corners a face's corners, in the world
/// @return its normal, of no set length, outward
template <typename Corner>
std::array<float, 3> corners_normal(std::span<const Corner> corners) {
    std::array<float, 3> normal{};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const auto& a = corners[index];
        const auto& b = corners[(index + 1) % corners.size()];
        normal[0] += (a.height - b.height) * (a.z + b.z);
        normal[1] += (a.z - b.z) * (a.x + b.x);
        normal[2] += (a.x - b.x) * (a.height + b.height);
    }
    return normal;
}

/// Tells whether a face of a model turns its back to the camera.
///
/// @param normal the face's normal (corners_normal)
/// @param view the camera's direction; all zero for none, which sees every face
/// @return whether it does
bool faces_away(const std::array<float, 3>& normal, const std::array<float, 3>& view) {
    if (view == std::array<float, 3>{})
        return false;
    // Source faces wind clockwise when seen from outside in world coordinates.
    return normal[0] * view[0] + normal[1] * view[1] + normal[2] * view[2] >= 0;
}

/// Compares two places in the atlas.
///
/// @return whether they are one
bool same_rect(const AtlasRect& a, const AtlasRect& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

/// Rejects the back of a model face, including opposite faces sharing one
/// plane, from its corners' x, height and z.
template <typename Corner>
bool back_facing_corners(std::span<const Corner> corners, const std::array<float, 3>& view) {
    return faces_away(corners_normal(corners), view);
}

/// Rejects the back of a model face, including opposite faces sharing one plane.
bool back_facing(std::span<const Vertex> corners, const std::array<float, 3>& view) {
    return back_facing_corners(corners, view);
}

/// Draws each source polygon edge as a narrow camera-facing nanoframe ribbon.
void nanoframe(
    const Inputs& in,
    Pass& pass,
    std::span<const Vertex> corners,
    float remaining,
    std::optional<AtlasRect>& cached,
    std::optional<uint8_t> preview_colour = std::nullopt,
    std::optional<GlowTint> team = std::nullopt
) {
    auto palette = *in.palette;
    if (preview_colour) {
        const auto at = *preview_colour * palette_entry_bytes;
        for (std::size_t channel = 0; channel < palette_entry_bytes; ++channel)
            palette[channel] = (*in.palette)[at + channel];
    } else if (team) {
        for (std::size_t channel = 0; channel < team->size(); ++channel)
            palette[channel] = static_cast<uint8_t>((*team)[channel] * 224.0F);
    } else {
        palette[0] = 48;
        palette[1] = 224;
        palette[2] = 80;
    }
    constexpr std::array<uint8_t, 1> pixel{0};
    if (!cached)
        cached = material(pass, palette, 1, 1, pixel, {}, -1, Fog::seen);
    const auto rect = *cached;
    auto view = in.view_direction;
    if (view == std::array<float, 3>{})
        view = {0, 1, height_lift};
    constexpr float half_width = 0.35F;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const auto& a = corners[i];
        const auto& b = corners[(i + 1) % corners.size()];
        const std::array edge{b.x - a.x, b.height - a.height, b.z - a.z};
        std::array side{
            edge[1] * view[2] - edge[2] * view[1],
            edge[2] * view[0] - edge[0] * view[2],
            edge[0] * view[1] - edge[1] * view[0]
        };
        const float length = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
        if (length < 0.0001F)
            continue;
        for (auto& value : side)
            value *= half_width / length;
        const auto point = [&](const Vertex& end, float sign) {
            auto result = end;
            result.x += side[0] * sign;
            result.height += side[1] * sign;
            result.z += side[2] * sign;
            result.u = (rect.x + 0.5F) / pass.scene.texture_width;
            result.v = (rect.y + 0.5F) / pass.scene.texture_height;
            result.opacity = std::min(1.0F, remaining * 4);
            result.red = result.green = result.blue = 1;
            return result;
        };
        const std::array ribbon{point(a, -1), point(b, -1), point(b, 1), point(a, 1)};
        polygon(pass, ribbon);
    }
}

/// Interpolates a water cutout edge while retaining its atlas material.
Vertex water_edge(const Vertex& a, const Vertex& b, float t) {
    auto out = a;
    out.x = std::lerp(a.x, b.x, t);
    out.height = std::lerp(a.height, b.height, t);
    out.z = std::lerp(a.z, b.z, t);
    out.u = std::lerp(a.u, b.u, t);
    out.v = std::lerp(a.v, b.v, t);
    out.brightness = std::lerp(a.brightness, b.brightness, t);
    out.red = std::lerp(a.red, b.red, t);
    out.green = std::lerp(a.green, b.green, t);
    out.blue = std::lerp(a.blue, b.blue, t);
    out.opacity = std::lerp(a.opacity, b.opacity, t);
    out.terrain_x = std::lerp(a.terrain_x, b.terrain_x, t);
    out.terrain_y = std::lerp(a.terrain_y, b.terrain_y, t);
    return out;
}

/// A corner of a model's face cut at a shade row's line: every attribute
/// the face's triangles carry, by the fraction along the edge. The same
/// corners and fraction give the same corner every time, as the cut needs
/// (renderer_model_shading).
template <class Corner>
Corner band_edge(const Corner& a, const Corner& b, float t) {
    const auto mix = [t](float from, float to) { return from + t * (to - from); };
    Corner out = a;
    auto& vertex = out.vertex;
    const auto& from = a.vertex;
    const auto& to = b.vertex;
    vertex.x = mix(from.x, to.x);
    vertex.height = mix(from.height, to.height);
    vertex.z = mix(from.z, to.z);
    vertex.u = mix(from.u, to.u);
    vertex.v = mix(from.v, to.v);
    vertex.brightness = mix(from.brightness, to.brightness);
    vertex.red = mix(from.red, to.red);
    vertex.green = mix(from.green, to.green);
    vertex.blue = mix(from.blue, to.blue);
    vertex.opacity = mix(from.opacity, to.opacity);
    vertex.emission_r = mix(from.emission_r, to.emission_r);
    vertex.emission_g = mix(from.emission_g, to.emission_g);
    vertex.emission_b = mix(from.emission_b, to.emission_b);
    vertex.terrain_x = mix(from.terrain_x, to.terrain_x);
    vertex.terrain_y = mix(from.terrain_y, to.terrain_y);
    out.row = mix(a.row, b.row);
    return out;
}

/// Cuts a face along a line and keeps the part on one side of it.
///
/// @param source the face's corners, in their order round it
/// @param edge the line's place
/// @param keep_above keep what lies at the line or past it, not before it
/// @param along gives a corner's place across the line
/// @return the part's corners; none where nothing is left
template <class Along>
std::vector<Vertex>
cut_face(std::span<const Vertex> source, float edge, bool keep_above, const Along& along) {
    std::vector<Vertex> clipped;
    if (source.empty())
        return clipped;
    auto previous = source.back();
    float previous_at = along(previous);
    for (const auto& current : source) {
        const float current_at = along(current);
        const bool previous_inside = keep_above ? previous_at >= edge : previous_at <= edge;
        const bool current_inside = keep_above ? current_at >= edge : current_at <= edge;
        if (previous_inside != current_inside)
            clipped.push_back(
                water_edge(previous, current, (edge - previous_at) / (current_at - previous_at))
            );
        if (current_inside)
            clipped.push_back(current);
        previous = current;
        previous_at = current_at;
    }
    return clipped;
}

/// Clips visible preview surfaces to one boundary of the ground-plane strip.
std::vector<Vertex> preview_scan_edge(
    std::span<const Vertex> source,
    const model::BuildEffectScan& scan,
    float x,
    float z,
    float edge,
    bool keep_above
) {
    return cut_face(source, edge, keep_above, [&](const Vertex& vertex) {
        return scan.axis_x * (vertex.x - x) + scan.axis_z * (vertex.z - z);
    });
}

/// The materials a sweeping build preview draws with, by palette entry,
/// each made the first time the preview needs it: its surfaces'
/// (preview_surface) and its outline's (nanoframe).
struct PreviewMaterials {
    std::array<std::optional<AtlasRect>, 256> surfaces{};
    std::array<std::optional<AtlasRect>, 256> outlines{};
};

/// Draws a preview surface with its unshaded palette colour.
void preview_surface(
    const Inputs& in,
    Pass& pass,
    std::span<Vertex> corners,
    uint8_t colour,
    std::array<std::optional<AtlasRect>, 256>& materials
) {
    auto& cached = materials[colour];
    if (!cached) {
        const std::array pixel{colour};
        cached = material(pass, *in.palette, 1, 1, pixel, {}, -1, Fog::seen);
    }
    for (auto& corner : corners) {
        corner.u = (cached->x + 0.5F) / pass.scene.texture_width;
        corner.v = (cached->y + 0.5F) / pass.scene.texture_height;
        corner.brightness = corner.opacity = corner.red = corner.green = corner.blue = 1;
    }
    polygon(pass, corners);
}

/// Clips a triangle to positive water depth, including the shoreline intersection.
///
/// @param[in,out] listing the scene, or a pass, the triangle is listed in
/// @param triangle the triangle
template <typename Listing>
void wet_polygon(Listing& listing, const std::array<Vertex, 3>& triangle) {
    std::array<Vertex, 6> clipped{};
    std::size_t count{};
    auto previous = triangle.back();
    for (const auto& current : triangle) {
        const bool inside = current.terrain_x > 0;
        if (inside != (previous.terrain_x > 0)) {
            const float t = previous.terrain_x / (previous.terrain_x - current.terrain_x);
            clipped[count] = water_edge(previous, current, t);
            clipped[count++].terrain_x = 0;
        }
        if (inside)
            clipped[count++] = current;
        previous = current;
    }
    polygon(listing, {clipped.data(), count});
}

/// Samples the height grid continuously so reflected triangles cannot bridge a beach.
float water_depth(const Inputs& in, float x, float z) {
    if (x < 0 || z < 0 || x >= in.terrain->cells_x * tile_edge ||
        z >= in.terrain->cells_y * tile_edge)
        return 0;
    const float left = std::floor(x / cell_edge) * cell_edge;
    const float top = std::floor(z / cell_edge) * cell_edge;
    const float tx = (x - left) / cell_edge;
    const float tz = (z - top) / cell_edge;
    const auto sample = [&](int dx, int dz) {
        const auto across = static_cast<int32_t>(left) + dx;
        const auto down = static_cast<int32_t>(top) + dz;
        // A caller of root_prefix_supported has no copy of the grids yet.
        return in.map != nullptr
                   ? height_at(*in.map, across, down)
                   : static_cast<float>(in.terrain->height(in.terrain->context, across, down));
    };
    return sea_level(in) - std::lerp(
                               std::lerp(sample(0, 0), sample(cell_edge, 0), tx),
                               std::lerp(sample(0, cell_edge), sample(cell_edge, cell_edge), tx),
                               tz
                           );
}

/// Subdivides only large reflected faces before clipping against shallow coast relief.
void reflection_triangle(
    const Inputs& in,
    Pass& pass,
    std::array<Vertex, 3> triangle,
    uint32_t depth,
    std::size_t& remaining
) {
    if (remaining < 6)
        return;
    float longest{};
    std::size_t edge{};
    for (std::size_t i = 0; i < 3; ++i) {
        const auto& a = triangle[i];
        const auto& b = triangle[(i + 1) % 3];
        const float length = std::hypot(a.x - b.x, a.z - b.z);
        if (length > longest) {
            longest = length;
            edge = i;
        }
    }
    if (longest > cell_edge && depth < 5) {
        const auto middle = water_edge(triangle[edge], triangle[(edge + 1) % 3], 0.5F);
        auto first = triangle;
        auto second = triangle;
        first[edge] = middle;
        second[(edge + 1) % 3] = middle;
        reflection_triangle(in, pass, first, depth + 1, remaining);
        reflection_triangle(in, pass, second, depth + 1, remaining);
        return;
    }
    for (auto& vertex : triangle) {
        vertex.terrain_x = water_depth(in, vertex.x, vertex.z);
        vertex.brightness *= brightness_at(in, vertex.x, vertex.z - sea_level(in) * height_lift);
    }
    const auto begin = pass.list.vertices.size();
    wet_polygon(pass, triangle);
    remaining -= pass.list.vertices.size() - begin;
}

/// Mirrors visible floating hulls onto water without a second scene render pass.
void naval_reflection(
    const Inputs& in, Pass& pass, std::span<const Vertex> source, std::size_t& budget
) {
    const float elevation = std::abs(in.view_direction[1]);
    const float horizon = std::clamp((elevation - 0.01F) / 0.14F, 0.0F, 1.0F);
    const float angle_fade = horizon * horizon * (3 - 2 * horizon);
    if (in.water.reflections <= 0 || in.water.detail <= 0 || angle_fade <= 0)
        return;
    const float dx = in.view_direction[0] / in.view_direction[1];
    const float dz = in.view_direction[2] / in.view_direction[1];
    for (std::size_t index = 0; index + 2 < source.size() && budget >= 6; index += 3) {
        const auto triangle = source.subspan(index, 3);
        std::array<Vertex, 6> clipped{};
        std::size_t count{};
        auto previous = triangle.back();
        for (const auto& current : triangle) {
            const bool inside = current.height >= sea_level(in);
            if (inside != (previous.height >= sea_level(in))) {
                const float t =
                    (sea_level(in) - previous.height) / (current.height - previous.height);
                clipped[count++] = water_edge(previous, current, t);
            }
            if (inside)
                clipped[count++] = current;
            previous = current;
        }
        for (std::size_t corner = 0; corner < count; ++corner) {
            auto& vertex = clipped[corner];
            const float altitude = std::max(0.0F, vertex.height - sea_level(in));
            // Intersect the ray from the mirrored point with the water plane.
            // One world-space altitude shift gives the full doubled screen displacement.
            const float travel = std::hypot(dx, dz) * altitude;
            const float travel_fade = std::clamp((384.0F - travel) / 128.0F, 0.0F, 1.0F);
            const float bounded_altitude = travel > 384 ? altitude * 384 / travel : altitude;
            vertex.x += dx * bounded_altitude;
            vertex.z += dz * bounded_altitude;
            vertex.x += std::sin(vertex.z * 0.12F + in.water.seconds * 1.3F) * 0.65F;
            vertex.height = sea_level(in) + 0.12F;
            vertex.opacity *=
                std::min(
                    renderer_water_appearance::reflection_cap,
                    renderer_water_appearance::reflection_opacity * in.water.reflections
                ) *
                in.water.detail * angle_fade * travel_fade *
                std::clamp(1 - altitude / 100, 0.0F, 1.0F);
            vertex.brightness *= renderer_water_appearance::reflection_brightness;
            vertex.emission_r = vertex.emission_g = vertex.emission_b = 0;
            vertex.terrain_size = -3;
            vertex.terrain_x = vertex.terrain_y = 0;
        }
        for (std::size_t corner = 1; corner + 1 < count; ++corner)
            reflection_triangle(
                in, pass, {clipped[0], clipped[corner], clipped[corner + 1]}, 0, budget
            );
    }
}

/// Whether the draw follows the material rules of a model drawn by way of a
/// picture of it: its faces of the clear colour are holes. A mesh of layers is
/// such pictures, one over the other.
bool uses_model_image(const Drawn& drawn) {
    return drawn.mesh.image.held || drawn.mesh.layered;
}

/// Whether an image draw keeps depth for construction, water and attachments.
bool model_image_has_depth(const Drawn& drawn) {
    return drawn.mesh.image.deep || drawn.mesh.layered;
}

/// Tells whether a piece's animated textures show their first frame, as the
/// classic tiers draw the piece (the processor's cached image, and the Full
/// tier's model stage): a piece the unit's image holds always does, and an
/// unfinished unit's whole depth image does while its moving pieces wait
/// for it to be built; a moving piece shows the running frame, unless the
/// unit is drawn unlit over an image without a depth plane. A unit drawn
/// without an image shows the first frame while it is unlit. A mesh of layers
/// says so itself (MeshDraw::piece_still).
///
/// @param drawn the model's draw
/// @param cached the piece is one the unit's image holds
/// @param moving_pieces_once_built Inputs::moving_pieces_once_built
/// @return true for the first frame, false for the running one
bool shows_first_frame(const Drawn& drawn, bool cached, bool moving_pieces_once_built) {
    const auto& mesh = drawn.mesh;
    if (mesh.layered)
        return cached && mesh.piece_still;
    if (!uses_model_image(drawn))
        return mesh.still;
    const bool depth_image = model_image_has_depth(drawn);
    if (depth_image && mesh.to_build != 0.0F)
        return mesh.structure || moving_pieces_once_built;
    if (cached)
        return true;
    return !depth_image && mesh.still;
}

/// The inverse camera's first two columns: one pixel across and down at
/// constant depth. A singular or nonfinite projection keeps full models.
bool marker_axes(const Inputs& in, std::array<float, 3>& across, std::array<float, 3>& down) {
    const auto& p = in.clip_projection;
    const std::array a{p[0], p[1], p[2]}, b{p[4], p[5], p[6]}, c{p[8], p[9], p[10]};
    across = {b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2], b[0] * c[1] - b[1] * c[0]};
    down = {c[1] * a[2] - c[2] * a[1], c[2] * a[0] - c[0] * a[2], c[0] * a[1] - c[1] * a[0]};
    const float determinant = a[0] * across[0] + a[1] * across[1] + a[2] * across[2];
    if (!std::isfinite(determinant) || std::abs(determinant) < 1e-12F)
        return false;
    for (std::size_t axis = 0; axis < 3; ++axis) {
        across[axis] /= determinant;
        down[axis] /= determinant;
        if (!std::isfinite(across[axis]) || !std::isfinite(down[axis]))
            return false;
    }
    return true;
}

/// A conservative body and construction-ribbon allowance, shared by all
/// draws of a prepared model. No posed vertices or triangle streams are made.
struct ModelAllowance {
    std::size_t body{};
    std::size_t ribbons{};
};

ModelAllowance model_allowance(const Drawn& drawn) {
    ModelAllowance result;
    const auto& source = *drawn.mesh.model->model;
    for (const auto& piece : drawn.pieces) {
        const auto& object = source.objects.at(piece.object);
        if (piece.object >= drawn.mesh.model->objects.size())
            continue;
        for (const auto& face : drawn.mesh.model->objects[piece.object].faces) {
            if (static_cast<int32_t>(face.primitive) == object.selection_primitive)
                continue;
            const auto corners = object.primitives.at(face.primitive).vertex_indices.size();
            if (corners >= 3) {
                result.body += (corners - 2) * 3;
                result.ribbons += corners * 6;
            }
        }
    }
    return result;
}

/// Whether a face of so many corners shows a texture.
bool textured_corners(const Inputs& in, std::size_t corners) noexcept {
    return corners == 4 || (corners == 3 && in.policy.textured_triangles);
}

/// Returns the corners a face is drawn with: its primitive's, or, for a face
/// of a pack's model, as many of the first of them as it has coordinates of
/// its own for (MeshFace::corners).
///
/// @param face the face
/// @param source its primitive
/// @return the vertices its corners name
std::span<const uint16_t>
drawn_corners(const MeshFace& face, const formats::objects3d::Primitive& source) noexcept {
    const std::span<const uint16_t> all(source.vertex_indices);
    return face.corners.empty() ? all : all.first(std::min(all.size(), face.corners.size()));
}

/// Tells whether a face of a pack's model, which lies on its picture where
/// its own coordinates put it, has a picture to show: the pack's own in its
/// colours, or the one of its owner's team.
///
/// @param face a face with corners of its own
/// @param first_frame as shown_picture takes it
/// @param team the team colour it draws with
/// @return true when it has
bool own_face_shows(const MeshFace& face, bool first_frame, uint8_t team) noexcept {
    if (face.colours != nullptr)
        return face.colours->texels != nullptr && face.colours->width > 0 &&
               face.colours->height > 0;
    return shown_picture(face, first_frame, team) != nullptr;
}

/// A marker must have at least one drawable front face. Hidden pieces,
/// selection polygons, image-key walls and missing textures cannot reveal
/// a unit through an owner-coloured marker.
bool marker_has_face(const Inputs& in, const Drawn& drawn, std::vector<Vertex>& corners) {
    const bool image = uses_model_image(drawn);
    for (const auto& piece : drawn.pieces) {
        if ((piece.flags & present::scene::piece_visible) == 0 ||
            piece.object >= drawn.mesh.model->objects.size())
            continue;
        const auto& object = drawn.mesh.model->model->objects.at(piece.object);
        const bool first = shows_first_frame(
            drawn, (piece.flags & present::scene::piece_cached) != 0, in.moving_pieces_once_built
        );
        for (const auto& cover : drawn.mesh.model->objects[piece.object].faces) {
            if (static_cast<int32_t>(cover.primitive) == object.selection_primitive)
                continue;
            const auto& face = object.primitives.at(cover.primitive);
            const auto named = drawn_corners(cover, face);
            const bool colored = (cover.flags & present::scene::face_colored) != 0;
            if (named.size() < 3 || (colored && image && cover.color == in.policy.image_key))
                continue;
            // A face of a pack's model shows its picture whatever its corners
            // number.
            const bool shows = !cover.corners.empty()
                                   ? own_face_shows(cover, first, drawn.mesh.team)
                                   : textured_corners(in, named.size()) &&
                                         shown_picture(cover, first, drawn.mesh.team) != nullptr;
            if (!colored && !shows)
                continue;
            corners.clear();
            for (const auto vertex : named) {
                if (vertex >= piece.points.size())
                    throw std::out_of_range("a model's face names a point it has not got");
                const auto& point = piece.points[vertex];
                corners.push_back(
                    {point.x / fixed_scale, point.y / fixed_scale, -point.z / fixed_scale}
                );
            }
            if (!back_facing(corners, in.view_direction))
                return true;
        }
    }
    return false;
}

constexpr std::size_t detail_pose_limit = 1024;
constexpr std::size_t detail_pose_point_limit = 131072;
constexpr std::size_t detail_pose_piece_limit = 32768;
constexpr std::size_t detail_pose_lookup_slots = detail_pose_limit * 2;
constexpr std::size_t detail_pose_lookup_probes = 8;

/// What a detail pose measures of its visible points: their exact local
/// extrema and, for its lookup, a digest in six lanes. Each lane takes every
/// sixth word of the points, so no lane's round waits on another's.
struct PoseMeasure {
    std::array<int32_t, 3> least{}, greatest{};
    std::array<uint64_t, 6> lanes{};
};

/// One round of a pose digest's lane: the word is spread, added and the
/// lane turned and spread again (XXH64's round).
constexpr uint64_t pose_digest_round(uint64_t lane, uint64_t word) {
    return std::rotl(lane + word * digest_prime_2, 31) * digest_prime_1;
}

/// Measures a piece's points four at a time: twelve coordinates, each with
/// running extrema of its own, and two to a word of a digest's lane. The
/// last points are measured one by one.
///
/// @tparam digest the points are mixed into the lanes too
/// @param[in,out] measure the pose's measure so far
/// @param points the piece's exact points
template <bool digest>
void measure_pose_points(
    PoseMeasure& measure, std::span<const formats::objects3d::FixedVector3> points
) noexcept {
    using formats::objects3d::FixedVector3;
    static_assert(sizeof(FixedVector3) == 3 * sizeof(int32_t));
    constexpr std::size_t block_points = 4;
    constexpr std::size_t block_coordinates = block_points * 3;
    static_assert(block_coordinates == 2 * std::tuple_size_v<decltype(PoseMeasure::lanes)>);
    std::array<int32_t, block_coordinates> least{}, greatest{};
    for (std::size_t at = 0; at < block_coordinates; ++at) {
        least[at] = measure.least[at % 3];
        greatest[at] = measure.greatest[at % 3];
    }
    std::size_t point = 0;
    for (; point + block_points <= points.size(); point += block_points) {
        std::array<int32_t, block_coordinates> block{};
        std::memcpy(block.data(), points.data() + point, sizeof(block));
        for (std::size_t at = 0; at < block_coordinates; ++at) {
            least[at] = std::min(least[at], block[at]);
            greatest[at] = std::max(greatest[at], block[at]);
        }
        if constexpr (digest)
            for (std::size_t lane = 0; lane < measure.lanes.size(); ++lane) {
                uint64_t word{};
                std::memcpy(&word, block.data() + lane * 2, sizeof(word));
                measure.lanes[lane] = pose_digest_round(measure.lanes[lane], word);
            }
    }
    for (std::size_t at = 0; at < block_coordinates; ++at) {
        measure.least[at % 3] = std::min(measure.least[at % 3], least[at]);
        measure.greatest[at % 3] = std::max(measure.greatest[at % 3], greatest[at]);
    }
    for (std::size_t lane = 0; point < points.size(); ++point, lane += 2) {
        const std::array coordinates{points[point].x, points[point].y, points[point].z};
        for (std::size_t axis = 0; axis < coordinates.size(); ++axis) {
            measure.least[axis] = std::min(measure.least[axis], coordinates[axis]);
            measure.greatest[axis] = std::max(measure.greatest[axis], coordinates[axis]);
        }
        if constexpr (digest) {
            measure.lanes[lane] = pose_digest_round(
                measure.lanes[lane],
                uint64_t{static_cast<uint32_t>(coordinates[0])} |
                    (uint64_t{static_cast<uint32_t>(coordinates[1])} << 32)
            );
            measure.lanes[lane + 1] =
                pose_digest_round(measure.lanes[lane + 1], static_cast<uint32_t>(coordinates[2]));
        }
    }
}

/// Asks the processor to bring a line of memory into its caches ahead of a
/// read; a hint, which changes nothing read.
inline void prefetch_line(const void* address) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    __builtin_prefetch(address);
#elif defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
    _mm_prefetch(static_cast<const char*>(address), _MM_HINT_T0);
#elif defined(_MSC_VER) && defined(_M_ARM64)
    __prefetch(address);
#else
    static_cast<void>(address);
#endif
}

/// The bytes between the lines prefetch_span asks for: the shortest cache
/// line of the processors the engine runs on.
constexpr std::size_t prefetch_stride = 64;

/// Asks for the lines of a span ahead of reading it.
template <typename Value>
void prefetch_span(std::span<Value> values) noexcept {
    const auto bytes = std::as_bytes(values);
    for (std::size_t at = 0; at < bytes.size(); at += prefetch_stride)
        prefetch_line(bytes.data() + at);
}

/// Asks for a mesh and its pieces, which a detail pose reads first.
void prefetch_detail_pieces(const Inputs& in, std::size_t index) noexcept {
    const auto& mesh = in.frame->meshes[index];
    prefetch_line(mesh.model);
    prefetch_span(present::scene::pieces_of(*in.frame, mesh));
}

/// Asks for the points of a mesh's visible pieces, which its detail pose
/// bounds and compares.
void prefetch_detail_points(const Inputs& in, std::size_t index) noexcept {
    for (const auto& piece : present::scene::pieces_of(*in.frame, in.frame->meshes[index]))
        if ((piece.flags & present::scene::piece_visible) != 0)
            prefetch_span(piece.points);
}

/// Clears the bounded lookup while retaining its storage between frames.
template <typename Memo>
void clear_detail_poses(Memo& scene) {
    scene.detail_poses.clear();
    scene.detail_pose_points.clear();
    scene.detail_pose_pieces.clear();
    scene.detail_pose_hits = 0;
    scene.detail_pose_slots.assign(detail_pose_lookup_slots, {});
    scene.detail_pose_recent.assign(detail_pose_limit, 0);
}

/// Finds exact local geometry already measured in this build, or measures it.
/// Source points, piece visibility and texture context are compared exactly;
/// a full lookup falls back to the caller's summary without retaining it.
template <typename Memo>
DetailPose& detail_pose(const Inputs& in, Memo& scene, const Drawn& drawn, DetailPose& unshared) {
    const auto& mesh = drawn.mesh;
    const auto pieces = drawn.pieces;
    const bool image = uses_model_image(drawn);
    const DetailPoseContext context{
        mesh.team,
        image,
        image && model_image_has_depth(drawn),
        mesh.still,
        mesh.to_build != 0,
        mesh.structure,
        in.moving_pieces_once_built
    };
    const auto matches = [&](const DetailPose& pose) {
        if (pose.mesh != mesh.model || pose.model != mesh.model->model || pose.context != context ||
            pose.piece_count != pieces.size())
            return false;
        std::size_t at = pose.first_point;
        for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
            const auto& saved = scene.detail_pose_pieces[pose.first_piece + piece];
            const auto& source = pieces[piece];
            if (saved.object_index != source.object || saved.flags != source.flags)
                return false;
            if ((source.flags & present::scene::piece_visible) == 0)
                continue;
            const auto points = source.points;
            if (saved.point_count != points.size() ||
                (!points.empty() &&
                 std::memcmp(
                     scene.detail_pose_points.data() + at, points.data(), points.size_bytes()
                 ) != 0))
                return false;
            at += points.size();
        }
        return true;
    };
    const auto recent =
        std::hash<const present::scene::MeshModel*>{}(mesh.model) % scene.detail_pose_recent.size();
    const auto found = [&](uint32_t named) -> DetailPose* {
        if (named != 0 && named <= scene.detail_poses.size() &&
            matches(scene.detail_poses[named - 1])) {
            ++scene.detail_pose_hits;
            scene.detail_pose_recent[recent] = named;
            return &scene.detail_poses[named - 1];
        }
        return nullptr;
    };
    if (auto* pose = found(scene.detail_pose_recent[recent]))
        return *pose;
    unshared = {};
    unshared.mesh = mesh.model;
    unshared.model = mesh.model->model;
    unshared.context = context;
    unshared.least.fill(std::numeric_limits<int32_t>::max());
    unshared.greatest.fill(std::numeric_limits<int32_t>::min());
    const bool lookup = scene.detail_poses.size() < detail_pose_limit &&
                        scene.detail_pose_points.size() < detail_pose_point_limit &&
                        pieces.size() <= detail_pose_piece_limit - scene.detail_pose_pieces.size();
    uint64_t digest =
        mix_word(hash_start, std::hash<const present::scene::MeshModel*>{}(mesh.model));
    digest = mix_word(digest, context.team);
    digest = mix_word(digest, context.image);
    digest = mix_word(digest, context.depth_image);
    digest = mix_word(digest, context.unlit);
    digest = mix_word(digest, context.unfinished);
    digest = mix_word(digest, context.building);
    digest = mix_word(digest, context.moving_pieces_once_built);
    // The digest only finds candidates, which matches() then compares
    // exactly, so its lanes may take the points in any fixed order.
    PoseMeasure measure{
        unshared.least,
        unshared.greatest,
        {digest_prime_1, digest_prime_2, digest_prime_4, digest_prime_5, hash_start, 0}
    };
    std::size_t point_count{};
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if (lookup)
            measure.lanes[0] = pose_digest_round(
                measure.lanes[0],
                uint64_t{pieces[piece].object} | (uint64_t{pieces[piece].flags} << 32)
            );
        if ((pieces[piece].flags & present::scene::piece_visible) == 0)
            continue;
        const auto points = pieces[piece].points;
        point_count += points.size();
        if (lookup) {
            measure.lanes[1] = pose_digest_round(measure.lanes[1], points.size());
            measure_pose_points<true>(measure, points);
        } else {
            measure_pose_points<false>(measure, points);
        }
    }
    unshared.least = measure.least;
    unshared.greatest = measure.greatest;
    unshared.bounded = point_count != 0;
    if (lookup)
        for (const auto lane : measure.lanes)
            digest = mix_word(digest, lane);
    std::size_t empty = scene.detail_pose_slots.size();
    for (std::size_t probe = 0; lookup && probe < detail_pose_lookup_probes; ++probe) {
        const auto at = (digest + probe) & (detail_pose_lookup_slots - 1);
        const auto& slot = scene.detail_pose_slots[at];
        if (slot.pose == 0) {
            empty = at;
            break;
        }
        if (slot.digest == digest)
            if (auto* pose = found(slot.pose))
                return *pose;
    }
    if (empty == scene.detail_pose_slots.size() || scene.detail_poses.size() >= detail_pose_limit ||
        point_count > detail_pose_point_limit - scene.detail_pose_points.size() ||
        pieces.size() > detail_pose_piece_limit - scene.detail_pose_pieces.size())
        return unshared;
    unshared.first_piece = static_cast<uint32_t>(scene.detail_pose_pieces.size());
    unshared.piece_count = static_cast<uint32_t>(pieces.size());
    unshared.first_point = static_cast<uint32_t>(scene.detail_pose_points.size());
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        const bool visible = (pieces[piece].flags & present::scene::piece_visible) != 0;
        const auto points =
            visible ? pieces[piece].points : std::span<const formats::objects3d::FixedVector3>{};
        scene.detail_pose_pieces.push_back(
            {pieces[piece].object, static_cast<uint32_t>(points.size()), pieces[piece].flags}
        );
        scene.detail_pose_points.insert(
            scene.detail_pose_points.end(), points.begin(), points.end()
        );
    }
    scene.detail_poses.push_back(unshared);
    const auto named = static_cast<uint32_t>(scene.detail_poses.size());
    scene.detail_pose_slots[empty] = {digest, named};
    scene.detail_pose_recent[recent] = named;
    return scene.detail_poses.back();
}

/// Bounded pose scratch retained separately by each drawing thread. No
/// borrowed source pointer is used again before the next invocation clears it.
struct DetailPoseMemo {
    std::vector<DetailPose> detail_poses{};
    std::vector<formats::objects3d::FixedVector3> detail_pose_points{};
    std::vector<DetailPosePiece> detail_pose_pieces{};
    std::vector<DetailPoseSlot> detail_pose_slots{};
    std::vector<uint32_t> detail_pose_recent{};
    std::size_t detail_pose_hits{};
};

/// Returns the active shadow-map rectangle, including its rounded edge texels.
/// @param in the frame's world crop
/// @return the map drawn by the shadow pass
renderer_live_gpu::ShadowMap shadow_map_for(const Inputs& in);

/// Whether a mesh is a finished unit on the ground whose own faces can cast its
/// shadow: linked to no other, at or above the sea, and no building, digger,
/// ship, hovercraft or aircraft.
bool ordinary_ground_unit(const Inputs& in, const MeshDraw& mesh) noexcept {
    return !mesh.on_map && !mesh.scenery && mesh.model != nullptr && mesh.id != 0 &&
           mesh.type != 0 && mesh.to_build == 0.0F && !mesh.linked && !mesh.structure &&
           !mesh.digger && !mesh.flies && !mesh.floats && !mesh.hovers &&
           int64_t{mesh.position.y} >= int64_t{sea_level(in)} * 65536;
}

/// Proves an ordinary ground shadow lies beyond one shadow-map clipping plane.
///
/// Every visible vertex is enclosed, including pieces not in the cached
/// shadow. The world addition, subtraction and floor order follows the
/// cast's placement. Wider bounds and two texels of margin keep uncertain
/// edge and filtering cases on their ordinary path.
///
/// @param in the frame and its conservative shadow policy
/// @param mesh the completed unlinked ground draw
/// @param shadow the ordinary geometry shadow
/// @param map the actual active shadow map
/// @param origin the instance's world origin
/// @param low least translated coordinates of all visible vertices
/// @param high greatest translated coordinates of all visible vertices
/// @return true only when the complete laid bounds cannot touch the map
bool ground_shadow_outside(
    const Inputs& in,
    const MeshDraw& mesh,
    const DrawShadow& shadow,
    const renderer_live_gpu::ShadowMap& map,
    const std::array<float, 3>& origin,
    const std::array<float, 3>& low,
    const std::array<float, 3>& high
) noexcept {
    if (!in.geometry_shadows_in_view || !shadow.casts || shadow.building || shadow.digger ||
        shadow.soft || !ordinary_ground_unit(in, mesh) || in.translucent_units ||
        mesh.condition.cloaked || map.width == 0 || map.height == 0 || !std::isfinite(map.scale) ||
        !(map.scale > 0))
        return false;
    constexpr float coordinate_limit = 32768;
    for (std::size_t axis = 0; axis < low.size(); ++axis)
        if (!std::isfinite(low[axis]) || !std::isfinite(high[axis]) ||
            low[axis] < -coordinate_limit || high[axis] > coordinate_limit)
            return false;
    std::array<float, 3> least{}, greatest{};
    for (std::size_t axis = 0; axis < least.size(); ++axis) {
        least[axis] = std::floor(low[axis] - origin[axis]);
        greatest[axis] = std::floor(high[axis] - origin[axis]);
    }
    const float ground_half = static_cast<float>(mesh.shadow.ground) * height_lift;
    const float across = origin[0] + 0.0F;
    const float down = origin[2] + -ground_half;
    const float left = across + (present::scene::shadow_offset_x + least[0]);
    const float right = across + (present::scene::shadow_offset_x + greatest[0]);
    const float top = down + (least[2] - std::floor(greatest[1] * 0.5F));
    const float bottom = down + (greatest[2] - std::floor(least[1] * 0.5F));
    constexpr float margin_texels = 2;
    constexpr float margin_world = 1;
    const float margin = margin_texels * map.scale + margin_world;
    const float map_right = map.left + map.width * map.scale;
    const float map_bottom = map.top + map.height * map.scale;
    return right < map.left - margin || left > map_right + margin || bottom < map.top - margin ||
           top > map_bottom + margin;
}

/// The physical body bands use screen pixels, independently of map zoom.
constexpr float body_lod_minimum_pixels = 6;
constexpr float body_lod_medium_pixels = 12;
constexpr float body_lod_mesh_pixels = 20;
constexpr float body_lod_hysteresis = 0.05F;
constexpr float body_lod_small_piece_pixels = 0.45F;
constexpr std::size_t body_lod_low_piece_limit = 6;
constexpr std::size_t body_lod_piece_limit = 64;

/// Retains the prior physical detail across small camera or pose changes.
uint8_t desired_body_detail(float pixels, uint8_t previous) noexcept {
    const float low = body_lod_medium_pixels;
    const float high = body_lod_mesh_pixels;
    if (previous == 1 && pixels <= low * (1 + body_lod_hysteresis))
        return 1;
    if (previous == 2 && pixels >= low * (1 - body_lod_hysteresis) &&
        pixels <= high * (1 + body_lod_hysteresis))
        return 2;
    if (previous == 3 && pixels >= high * (1 - body_lod_hysteresis))
        return 0;
    return pixels <= low ? 1 : pixels <= high ? 2 : 0;
}

/// Checks every coarse representative material before it can replace a mesh.
bool body_materials_ready(const CardType& type, uint8_t team) {
    for (const auto& slot : type.slots) {
        if (slot.face == nullptr)
            continue;
        const auto* picture = shown_picture(*slot.face, slot.first_frame, team);
        if (picture == nullptr || picture->width <= 0 || picture->height <= 0)
            return false;
    }
    return true;
}

/// Material results owned by one read-only detail-planning range. They are
/// discarded before atlas packing, texture animation or another build can run.
struct BodyMaterialMemo {
    struct Entry {
        const CardType* type{};
        uint8_t team{};
        bool ready{};
    };

    static constexpr std::size_t capacity = 128;
    std::array<Entry, capacity> entries{};
};

/// Reuses only a live model library entry's result for this immutable range.
/// An occupied different key or an unknown owner keeps the ordinary check.
bool body_materials_ready(
    const CardType& type, uint32_t type_index, uint8_t team, BodyMaterialMemo& memo
) {
    const auto at = (std::size_t{type_index} * 37 + std::size_t{team} * 13) % memo.capacity;
    auto& entry = memo.entries[at];
    if (entry.type != nullptr) {
        if (entry.type == &type && entry.team == team)
            return entry.ready;
        return body_materials_ready(type, team);
    }
    if (type.mesh == nullptr || type.mesh->model == nullptr)
        return body_materials_ready(type, team);
    const auto owner = type.mesh->owner.lock();
    const auto model_owner = type.model.lock();
    if (!owner || !model_owner || owner.get() != type.mesh->model ||
        model_owner.get() != type.mesh->model || type.model.owner_before(owner) ||
        owner.owner_before(type.model))
        return body_materials_ready(type, team);
    const bool ready = body_materials_ready(type, team);
    entry = {&type, team, ready};
    return ready;
}

/// The construction lights a body is kept on its lit path near: of sixteen
/// particles sampled evenly through the frame's, those that glow in sight.
struct BodyLights {
    static constexpr std::size_t samples = 16;
    std::array<std::array<float, 3>, samples> positions{};
    std::size_t count{};
};

/// Finds the frame's construction lights once for a detail range.
/// @param in the frame, its particles and sight
/// @return the lights, none without nanolathe lighting
BodyLights body_lights(const Inputs& in) {
    BodyLights result;
    if (!in.nanolathe_lighting)
        return result;
    const auto& particles = in.frame->spatial_particles;
    const auto stride = std::max<std::size_t>(1, particles.size() / BodyLights::samples);
    for (std::size_t at = 0, count = 0; at < particles.size() && count < BodyLights::samples;
         at += stride, ++count) {
        const auto& light = particles[at];
        if (!light.emissive ||
            fog_at(
                in.sight,
                light.position.x / 65536,
                static_cast<int32_t>((light.position.z - light.position.y * 0.5F) / fixed_scale)
            ) != Fog::seen)
            continue;
        result.positions[result.count++] = {
            light.position.x / fixed_scale,
            light.position.y / fixed_scale,
            light.position.z / fixed_scale
        };
    }
    return result;
}

/// Leaves models reached by construction light on their original lit path.
bool body_light_near(
    const BodyLights& lights, const std::array<float, 3>& low, const std::array<float, 3>& high
) {
    constexpr float radius = 32;
    for (std::size_t at = 0; at < lights.count; ++at) {
        const auto& position = lights.positions[at];
        float distance{};
        for (std::size_t axis = 0; axis < position.size(); ++axis) {
            const auto gap =
                std::max({0.0F, low[axis] - position[axis], position[axis] - high[axis]});
            distance += gap * gap;
        }
        if (distance < radius * radius)
            return true;
    }
    return false;
}

/// Counts only visible selected pieces of a retained physical body type.
std::size_t body_allowance(const CardType& type, uint64_t mask) noexcept {
    std::size_t count{};
    for (std::size_t piece = 0; piece + 1 < type.piece_polygons.size(); ++piece)
        if ((mask & (uint64_t{1} << piece)) != 0)
            for (auto polygon = type.piece_polygons[piece];
                 polygon < type.piece_polygons[piece + 1];
                 ++polygon)
                count += (type.polygons[polygon].corners - 2) * 3;
    return count;
}

/// Measures physical piece choices from native points or declared root-piece boxes.
/// A read-only detail range fixes the view and types for every measured pose.
void measure_body_geometry(
    const Inputs& in,
    std::size_t index,
    const Drawn& drawn,
    const CardType& low_type,
    const CardType& medium_type,
    DetailBodyGeometry& geometry
) {
    geometry = {};
    geometry.low_type = &low_type;
    geometry.medium_type = &medium_type;
    geometry.measured = true;

    struct PieceSize {
        std::size_t piece{};
        float pixels{};
        bool moving{};
    };

    std::array<PieceSize, body_lod_piece_limit> visible{};
    std::size_t count{};
    const auto pieces = drawn.pieces;
    const auto* cached =
        drawn.prefix ? root_prefix_bounds_record(in, in.planned[index], *drawn.prefix) : nullptr;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if ((pieces[piece].flags & present::scene::piece_visible) == 0 ||
            low_type.piece_polygons[piece] == low_type.piece_polygons[piece + 1])
            continue;
        std::array<float, 2> least{
            std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()
        };
        std::array<float, 2> greatest{-least[0], -least[1]};
        if (drawn.prefix) {
            const auto box =
                cached && in.root_prefix_bounds->pieces[cached->first_piece + piece].valid
                    ? std::optional{in.root_prefix_bounds->pieces[cached->first_piece + piece]
                                        .fixed}
                    : root_prefix_piece_bounds(*drawn.prefix, static_cast<uint32_t>(piece));
            if (!box)
                return;
            const std::array low{
                box->low.x / fixed_scale, box->low.y / fixed_scale, -(box->high.z / fixed_scale)
            };
            const std::array high{
                box->high.x / fixed_scale, box->high.y / fixed_scale, -(box->low.z / fixed_scale)
            };
            for (std::size_t row = 0; row < least.size(); ++row) {
                least[row] = greatest[row] = 0;
                for (std::size_t axis = 0; axis < low.size(); ++axis) {
                    const auto coefficient = in.clip_projection[row * 4 + axis];
                    least[row] += coefficient * (coefficient < 0 ? high[axis] : low[axis]);
                    greatest[row] += coefficient * (coefficient < 0 ? low[axis] : high[axis]);
                }
            }
        } else {
            for (const auto& point : pieces[piece].points) {
                const std::array position{
                    point.x / fixed_scale, point.y / fixed_scale, -(point.z / fixed_scale)
                };
                for (std::size_t row = 0; row < least.size(); ++row) {
                    float projected{};
                    for (std::size_t axis = 0; axis < position.size(); ++axis)
                        projected += in.clip_projection[row * 4 + axis] * position[axis];
                    least[row] = std::min(least[row], projected);
                    greatest[row] = std::max(greatest[row], projected);
                }
            }
        }
        const auto pixels = std::max(greatest[0] - least[0], greatest[1] - least[1]);
        if (!std::isfinite(pixels) || pixels < 0)
            return;
        const auto moving = (pieces[piece].flags & present::scene::piece_cached) == 0;
        visible[count++] = {piece, pixels, moving};
        if (pixels >= body_lod_small_piece_pixels)
            geometry.medium_piece_mask |= uint64_t{1} << piece;
    }
    if (count == 0)
        return;
    std::sort(
        visible.begin(),
        visible.begin() + static_cast<std::ptrdiff_t>(count),
        [](const PieceSize& a, const PieceSize& b) {
            return a.pixels != b.pixels ? a.pixels > b.pixels : a.piece < b.piece;
        }
    );
    std::size_t kept{};
    bool moving_kept = false;
    for (std::size_t at = 0; at < count && kept < body_lod_low_piece_limit; ++at) {
        const auto& part = visible[at];
        if (kept != 0 && part.pixels < body_lod_small_piece_pixels)
            continue;
        geometry.low_piece_mask |= uint64_t{1} << part.piece;
        moving_kept |= part.moving;
        ++kept;
    }
    // A budget body retains a moving part whenever one is visible. The largest
    // part remains its anchor, even when a small limb replaces its last detail.
    if (!moving_kept && kept > 1)
        for (std::size_t at = 0; at < count; ++at)
            if (visible[at].moving && visible[at].pixels >= body_lod_small_piece_pixels) {
                for (std::size_t last = count; last-- > 1;)
                    if ((geometry.low_piece_mask & (uint64_t{1} << visible[last].piece)) != 0) {
                        geometry.low_piece_mask &= ~(uint64_t{1} << visible[last].piece);
                        break;
                    }
                geometry.low_piece_mask |= uint64_t{1} << visible[at].piece;
                break;
            }
    if (geometry.medium_piece_mask == 0)
        geometry.medium_piece_mask = uint64_t{1} << visible[0].piece;
    geometry.low_surface = body_allowance(low_type, geometry.low_piece_mask);
    geometry.medium_surface = body_allowance(medium_type, geometry.medium_piece_mask);
    geometry.valid = true;
}

/// Finds physical hull choices from the same visible animated pieces as the mesh.
void plan_body_detail(
    const Inputs& in,
    const Scene& scene,
    const Drawn& drawn,
    std::size_t index,
    UnitDetail& detail,
    DetailPose& pose,
    const std::array<float, 3>& low,
    const std::array<float, 3>& high,
    BodyMaterialMemo& materials,
    const BodyLights& lights
) {
    if (!in.body_lod_enabled || !in.models_on_card ||
        in.frame->meshes.size() >= renderer_live_gpu::largest_model_instance_count ||
        index >= scene.card_types.body_draw_types_low.size() ||
        index >= scene.card_types.body_draw_types_medium.size() ||
        drawn.pieces.size() > body_lod_piece_limit || body_light_near(lights, low, high))
        return;
    const auto low_index = scene.card_types.body_draw_types_low[index];
    const auto medium_index = scene.card_types.body_draw_types_medium[index];
    if (low_index < 0 || medium_index < 0)
        return;
    const auto& low_type = scene.card_types.types[static_cast<std::size_t>(low_index)];
    const auto& medium_type = scene.card_types.types[static_cast<std::size_t>(medium_index)];
    const auto team = drawn.mesh.team;
    if (!body_materials_ready(low_type, static_cast<uint32_t>(low_index), team, materials) ||
        !body_materials_ready(medium_type, static_cast<uint32_t>(medium_index), team, materials))
        return;
    // Hidden points are not part of the shared visible-pose key, but their
    // layout still has to match before a physical body can use this type.
    for (std::size_t piece = 0; piece < low_type.source_vertex_counts.size(); ++piece)
        if ((drawn.prefix
                 ? drawn.prefix->geometry->piece_vertices[piece + 1] -
                       drawn.prefix->geometry->piece_vertices[piece]
                 : drawn.pieces[piece].points.size()) != low_type.source_vertex_counts[piece])
            return;
    auto& geometry = pose.body_geometry;
    if (!geometry.measured || geometry.low_type != &low_type ||
        geometry.medium_type != &medium_type)
        measure_body_geometry(in, index, drawn, low_type, medium_type, geometry);
    detail.body_piece_mask = geometry.low_piece_mask;
    detail.body_medium_piece_mask = geometry.medium_piece_mask;
    detail.body_low_surface = geometry.low_surface;
    detail.body_medium_surface = geometry.medium_surface;
    if (!geometry.valid)
        return;
    detail.body_low_shadow = detail.shadow == 0 ? 0 : detail.body_low_surface;
    detail.body_medium_shadow = detail.shadow == 0 ? 0 : detail.body_medium_surface;
    detail.body_available = detail.body_low_surface > 0 && detail.body_low_surface < detail.surface;
    if (detail.body_available) {
        const auto id = drawn.mesh.id;
        const auto previous =
            id < scene.body_detail_history.size() ? scene.body_detail_history[id] : uint8_t{};
        detail.desired_body_lod = desired_body_detail(detail.pixels, previous);
    }
}

/// Summarizes the declared root-body policy from at most one box per visible piece.
DetailPose root_prefix_detail_pose(
    const Inputs& in, const Scene& scene, const Drawn& drawn, std::size_t index
) {
    DetailPose result;
    result.least.fill(std::numeric_limits<int32_t>::max());
    result.greatest.fill(std::numeric_limits<int32_t>::min());
    if (!drawn.prefix || !drawn.prefix->geometry)
        return result;
    const auto pieces = drawn.pieces;
    const auto& geometry = *drawn.prefix->geometry;
    const auto* cached = root_prefix_bounds_record(in, in.planned[index], *drawn.prefix);
    const auto named =
        index < scene.card_types.draw_types.size() ? scene.card_types.draw_types[index] : -1;
    const auto* type =
        named >= 0 ? &scene.card_types.types[static_cast<std::size_t>(named)] : nullptr;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if ((pieces[piece].flags & present::scene::piece_visible) == 0 ||
            geometry.piece_vertices[piece] == geometry.piece_vertices[piece + 1])
            continue;
        const auto box =
            cached && in.root_prefix_bounds->pieces[cached->first_piece + piece].valid
                ? std::optional{in.root_prefix_bounds->pieces[cached->first_piece + piece].fixed}
                : root_prefix_piece_bounds(*drawn.prefix, static_cast<uint32_t>(piece));
        if (!box)
            return {};
        const std::array low{box->low.x, box->low.y, box->low.z};
        const std::array high{box->high.x, box->high.y, box->high.z};
        for (std::size_t axis = 0; axis < low.size(); ++axis) {
            result.least[axis] = std::min(result.least[axis], low[axis]);
            result.greatest[axis] = std::max(result.greatest[axis], high[axis]);
        }
        result.bounded = true;
        if (result.has_face || type == nullptr || piece + 1 >= type->piece_polygons.size())
            continue;
        const bool first = shows_first_frame(
            drawn,
            (pieces[piece].flags & present::scene::piece_cached) != 0,
            in.moving_pieces_once_built
        );
        for (auto polygon = type->piece_polygons[piece]; polygon < type->piece_polygons[piece + 1];
             ++polygon) {
            const auto& face = type->polygons[polygon];
            if (face.colored) {
                result.has_face = face.color != in.policy.image_key;
            } else {
                const auto slot = first ? face.first_slot : face.running_slot;
                if (slot < type->slots.size() && type->slots[slot].face) {
                    const auto& material = type->slots[slot];
                    const auto* picture =
                        shown_picture(*material.face, material.first_frame, drawn.mesh.team);
                    result.has_face = picture && picture->width > 0 && picture->height > 0;
                }
            }
            if (result.has_face)
                break;
        }
    }
    // This policy submits visible source fans for GPU triangle-facing tests.
    result.face_checked = true;
    return result;
}

/// How many draws ahead detail planning asks for a draw's pieces and its
/// points: each read waits on the one before.
constexpr std::size_t detail_prefetch_pieces = 10;
constexpr std::size_t detail_prefetch_points = 5;

/// Classifies a disjoint range without changing materials, model types or
/// canonical state. Each range owns its pose memo and corner scratch.
template <typename Memo>
bool plan_unit_details(
    const Inputs& in, Scene& scene, Memo& memo, std::size_t first, std::size_t last
) {
    clear_detail_poses(memo);
    std::optional<BodyMaterialMemo> materials;
    if (in.body_lod_enabled)
        materials.emplace();
    const auto lights = in.body_lod_enabled ? body_lights(in) : BodyLights{};
    const auto& draws = in.frame->meshes;
    // Removing an invisible cast must not admit a later draw past the
    // depth-slot or instance limit. A model contributes at most one slot.
    const bool bounded_shadows =
        in.geometry_shadows_in_view &&
        draws.size() < std::min<std::size_t>(
                           most_cast_depths, renderer_live_gpu::largest_model_instance_count
                       );
    const auto shadow_map = bounded_shadows ? shadow_map_for(in) : renderer_live_gpu::ShadowMap{};
    std::unordered_map<const present::scene::MeshModel*, ModelAllowance> allowances;
    std::vector<Vertex> corners;
    bool eligible{};
    for (std::size_t index = first; index < last; ++index) {
        // A battle's points are far more than the caches hold: the lines
        // of the draws ahead are asked for while this one is read.
        if (index + detail_prefetch_pieces < last)
            prefetch_detail_pieces(in, index + detail_prefetch_pieces);
        if (index + detail_prefetch_points < last)
            prefetch_detail_points(in, index + detail_prefetch_points);
        const auto drawn = drawn_at(in, index);
        const auto& mesh = drawn.mesh;
        auto& detail = scene.unit_detail[index];
        if (!mesh.drawn || mesh.model == nullptr)
            continue;
        auto [allowance, inserted] = allowances.try_emplace(mesh.model);
        if (inserted)
            allowance->second = model_allowance(drawn);
        detail.surface = allowance->second.body;
        if (mesh.to_build > 0)
            detail.surface += allowance->second.ribbons;
        const bool reflecting = mesh.floats && in.water.reflections > 0 && in.water.detail > 0;
        if (reflecting)
            detail.surface += reflection_vertex_allowance;
        // A shadow the card casts takes nothing of the shadows' allowance: it
        // is cast in its type's group, its corners those its body draws.
        const auto shadow = shadow_of_draw(in, drawn);
        const bool casts_on_card = shadow_on_card(in, scene, index, shadow);
        const auto& position = mesh.position;
        const std::array origin{
            position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
        };
        const auto fog = fog_at(
            in.sight,
            static_cast<int32_t>(origin[0]),
            static_cast<int32_t>(origin[2] - origin[1] * height_lift)
        );
        // The ordinary model path casts before testing fog. Only its
        // surface allowance disappears here; its shadow is still reserved.
        if (fog == Fog::black) {
            detail.surface = 0;
            continue;
        }
        detail.brightness = brightness_at(in, origin[0], origin[2] - origin[1] * height_lift);
        DetailPose unshared;
        if (drawn.prefix)
            unshared = root_prefix_detail_pose(in, scene, drawn, index);
        auto& pose = drawn.prefix ? unshared : detail_pose(in, memo, drawn, unshared);
        // Translate the extrema before finding their centre or extent. This
        // keeps the same rounding as translating every vertex separately.
        const std::array low{
            origin[0] + pose.least[0] / fixed_scale,
            origin[1] + pose.least[1] / fixed_scale,
            origin[2] - pose.greatest[2] / fixed_scale
        };
        const std::array high{
            origin[0] + pose.greatest[0] / fixed_scale,
            origin[1] + pose.greatest[1] / fixed_scale,
            origin[2] - pose.least[2] / fixed_scale
        };
        bool valid = pose.bounded;
        for (std::size_t axis = 0; axis < 3; ++axis) {
            valid &= std::isfinite(low[axis]) && std::isfinite(high[axis]);
            detail.center[axis] = (low[axis] + high[axis]) * 0.5F;
        }
        if (!valid) {
            detail.surface = detail.shadow = 0;
            continue;
        }
        if (bounded_shadows && casts_on_card &&
            ground_shadow_outside(in, mesh, shadow, shadow_map, origin, low, high))
            detail.shadow_outside = true;
        const auto& p = in.clip_projection;
        detail.depth =
            p[11] + p[8] * detail.center[0] + p[9] * detail.center[1] + p[10] * detail.center[2];
        // Project the containing box, using all three axes; animated
        // extended pieces can only increase this conservative diameter.
        bool outside = false;
        for (std::size_t row = 0; row < 2; ++row) {
            float extent{}, center = p[row * 4 + 3], margin{};
            for (std::size_t axis = 0; axis < 3; ++axis) {
                extent += std::abs(p[row * 4 + axis]) * (high[axis] - low[axis]);
                center += p[row * 4 + axis] * detail.center[axis];
                margin += std::abs(p[row * 4 + axis]);
            }
            detail.pixels = std::max(detail.pixels, extent);
            const float edge = static_cast<float>(row == 0 ? in.clip_width : in.clip_height);
            outside |=
                center + extent * 0.5F + margin < 0 || center - extent * 0.5F - margin > edge;
        }
        if (outside && !reflecting) {
            detail.surface = 0;
            detail.surface_outside = true;
            continue;
        }
        // Complex/transparent geometry keeps its full path and opacity.
        // Attachments are kept together with their transported unit.
        if (picked_id(mesh) == 0 || mesh.structure || mesh.to_build != 0 || mesh.opacity ||
            mesh.condition.cloaked || in.translucent_units ||
            (in.unit_shading != nullptr && in.unit_shading->draws(pack_unit_state(mesh))) ||
            mesh.linked || reflecting || shadow.digger || fog != Fog::seen ||
            (origin[1] < sea_level(in) && water_depth(in, origin[0], origin[2]) > 0))
            continue;
        if (!std::isfinite(detail.pixels))
            continue;
        if (!pose.face_checked) {
            pose.has_face = marker_has_face(in, drawn, corners);
            pose.face_checked = true;
        }
        if (!pose.has_face) {
            detail.surface = 0;
            continue;
        }
        // A later budget decision must not leave a decoded CPU silhouette
        // behind. Distant units are decided now, before shadow decoding;
        // near soft/CPU shadows retain their full model.
        if (detail.pixels > in.unit_marker_pixels && shadow.casts &&
            !shadow_on_card(in, scene, index, shadow))
            continue;
        detail.eligible = true;
        detail.marker = detail.pixels <= in.unit_marker_pixels;
        if (in.body_lod_enabled) {
            detail.marker = detail.pixels < body_lod_minimum_pixels;
            plan_body_detail(in, scene, drawn, index, detail, pose, low, high, *materials, lights);
        }
        detail.distance_marker = detail.marker;
        eligible = true;
    }
    return eligible;
}

/// Classifies presented vertices or owned animated piece boxes before shadow
/// decoding, card positions or triangle emission. Static footprint bounds do
/// not contain arbitrary current piece translations and cannot replace either.
void plan_unit_detail(const Inputs& in, Scene& scene) {
    scene.unit_detail.clear();
    scene.unit_detail_active = false;
    scene.detail_water.clear();
    scene.detail_poses.clear();
    scene.detail_pose_points.clear();
    scene.detail_pose_pieces.clear();
    scene.detail_pose_hits = 0;
    scene.unit_marker_radius = 0;
    std::array<float, 3> across{}, down{};
    constexpr float strategic_marker_pixels = 5;
    const bool adaptive = in.unit_marker_pixels > 0 && std::isfinite(in.unit_marker_pixels);
    const float marker_pixels =
        adaptive ? in.unit_marker_pixels
                 : (in.frame->unit_markers.empty() ? 0 : strategic_marker_pixels);
    if (!(marker_pixels > 0) || in.clip_width == 0 || in.clip_height == 0 ||
        !std::all_of(
            in.clip_projection.begin(),
            in.clip_projection.end(),
            [](float value) { return std::isfinite(value); }
        ) ||
        !marker_axes(in, across, down))
        return;
    scene.unit_marker_across = across;
    scene.unit_marker_down = down;
    scene.unit_marker_radius = std::min(64.0F, marker_pixels) * 0.5F;
    if (!adaptive)
        return;
    const auto& draws = in.frame->meshes;
    scene.unit_detail.resize(draws.size());
    if (in.body_lod_enabled && scene.body_detail_history.empty())
        scene.body_detail_history.resize(std::size_t{1} << 16);
    constexpr std::size_t draws_per_detail_band = 512;
    const auto threads =
        in.pool ? std::min(in.pool->threads(), platform::job_pool::max_threads) : uint32_t{1};
    const auto bands = static_cast<uint32_t>(std::max<std::size_t>(
        1, std::min<std::size_t>(threads, draws.size() / draws_per_detail_band)
    ));
    if (bands == 1) {
        scene.unit_detail_active = plan_unit_details(in, scene, scene, 0, draws.size());
        return;
    }
    std::array<bool, platform::job_pool::max_threads> eligible{};
    std::array<std::size_t, platform::job_pool::max_threads> hits{};
    std::array<std::exception_ptr, platform::job_pool::max_threads> failures{};
    const auto control = base::float_precision::save_float_control();
    platform::job_pool::run_bands(in.pool, bands, [&](uint32_t band) noexcept {
        // A pool can hand successive ranges to one thread; clear before
        // each one, so no pose or texture context survives an invocation.
        thread_local DetailPoseMemo memo;
        const auto previous = base::float_precision::save_float_control();
        base::float_precision::restore_float_control(control);
        try {
            const auto first = draws.size() * band / bands;
            const auto last = draws.size() * (band + 1) / bands;
            eligible[band] = plan_unit_details(in, scene, memo, first, last);
            hits[band] = memo.detail_pose_hits;
        } catch (...) {
            failures[band] = std::current_exception();
        }
        base::float_precision::restore_float_control(previous);
    });
    // Ranges cover consecutive draw indices; report the same first
    // failing range and retain the original serial budget and draw order.
    for (uint32_t band = 0; band < bands; ++band) {
        if (failures[band])
            std::rethrow_exception(failures[band]);
        scene.unit_detail_active |= eligible[band];
        scene.detail_pose_hits += hits[band];
    }
}

/// Orders two units the budget may draw in full: the nearer the viewer
/// first, since the turned view's projection draws a unit one size at every
/// depth, then the larger on screen, then the lower unit ID, independently
/// of planning order.
///
/// @param in the frame's inputs
/// @param scene the scene, its unit details planned
/// @param a one unit's draw
/// @param b the other's
/// @return true when a keeps its model before b
bool keeps_model_before(const Inputs& in, const Scene& scene, std::size_t a, std::size_t b) {
    const auto& left = scene.unit_detail[a];
    const auto& right = scene.unit_detail[b];
    if (left.depth != right.depth)
        return left.depth > right.depth;
    if (left.pixels != right.pixels)
        return left.pixels > right.pixels;
    return in.frame->meshes[a].id < in.frame->meshes[b].id;
}

/// Bounds distinct posed points even when every unit has a unique animation.
/// Omitted pieces still belong to a coarse type's shared point layout.
std::size_t body_position_allowance(const Scene& scene, std::size_t index, uint8_t detail) {
    const auto& choices = detail == 1   ? scene.card_types.body_draw_types_low
                          : detail == 2 ? scene.card_types.body_draw_types_medium
                                        : scene.card_types.draw_types;
    if (index >= choices.size() || choices[index] < 0)
        return 0;
    const auto& type = scene.card_types.types[static_cast<std::size_t>(choices[index])];
    return type.drawable && !type.piece_vertices.empty() ? type.piece_vertices.back() : 0;
}

/// Reserves animated low hulls before spending room on nearer mesh detail.
void budget_physical_bodies(const Inputs& in, Scene& scene, std::size_t rest) {
    std::size_t surface = rest, shadow{}, positions{};
    // Full meshes can safely fall back to their already reserved CPU geometry.
    // Keep their worst-case upload ahead of coarse bodies, whose CPU fallback
    // would otherwise be larger than the physical hull reservation.
    for (std::size_t index = 0; index < scene.unit_detail.size(); ++index)
        if (!scene.unit_detail[index].eligible)
            positions =
                std::min(maximum_vertices, positions + body_position_allowance(scene, index, 0));
    std::vector<std::size_t> near;
    for (std::size_t index = 0; index < scene.unit_detail.size(); ++index) {
        auto& detail = scene.unit_detail[index];
        if (!detail.eligible) {
            surface += detail.surface;
            shadow += detail.shadow;
            continue;
        }
        detail.body_lod = 0;
        if (detail.distance_marker) {
            detail.marker = true;
            surface += 6;
        } else {
            near.push_back(index);
            if (detail.body_available) {
                detail.marker = false;
                detail.body_lod = 1;
                surface += detail.body_low_surface;
                shadow += detail.body_low_shadow;
                positions += body_position_allowance(scene, index, 1);
            } else {
                detail.marker = true;
                detail.budget_marker = true;
                surface += 6;
            }
        }
        const auto id = in.frame->meshes[index].id;
        if (id < scene.body_detail_history.size())
            scene.body_detail_history[id] = detail.distance_marker ? 0
                                            : detail.desired_body_lod == 0
                                                ? 3
                                                : detail.desired_body_lod;
    }
    std::sort(near.begin(), near.end(), [&](std::size_t a, std::size_t b) {
        return keeps_model_before(in, scene, a, b);
    });
    // Exceptional models may still exceed a frame's physical minimum. Give
    // room back from the farthest hulls first; every such marker is reported.
    for (auto at = near.rbegin();
         at != near.rend() &&
         (surface > maximum_vertices || shadow > maximum_vertices || positions > maximum_vertices);
         ++at) {
        auto& detail = scene.unit_detail[*at];
        if (detail.body_lod == 0)
            continue;
        surface -= detail.body_low_surface;
        surface += 6;
        shadow -= detail.body_low_shadow;
        positions -= body_position_allowance(scene, *at, 1);
        detail.body_lod = 0;
        detail.marker = detail.budget_marker = true;
    }
    if (surface > maximum_vertices || shadow > maximum_vertices)
        throw GeometryFull();
    for (const auto index : near) {
        auto& detail = scene.unit_detail[index];
        const auto held_surface = detail.marker          ? std::size_t{6}
                                  : detail.body_lod == 1 ? detail.body_low_surface
                                                         : detail.surface;
        const auto held_shadow = detail.marker          ? std::size_t{}
                                 : detail.body_lod == 1 ? detail.body_low_shadow
                                                        : detail.shadow;
        const auto held_positions =
            detail.marker ? std::size_t{} : body_position_allowance(scene, index, detail.body_lod);
        const auto wanted = detail.body_available ? detail.desired_body_lod : uint8_t{};
        const auto wanted_positions = body_position_allowance(scene, index, wanted);
        const auto wanted_surface = wanted == 1   ? detail.body_low_surface
                                    : wanted == 2 ? detail.body_medium_surface
                                                  : detail.surface;
        const auto wanted_shadow = wanted == 1   ? detail.body_low_shadow
                                   : wanted == 2 ? detail.body_medium_shadow
                                                 : detail.shadow;
        const auto surface_without = surface - held_surface;
        const auto shadow_without = shadow - held_shadow;
        const auto positions_without = positions - held_positions;
        if (wanted_surface <= maximum_vertices - surface_without &&
            wanted_shadow <= maximum_vertices - shadow_without &&
            wanted_positions <= maximum_vertices - positions_without) {
            surface = surface_without + wanted_surface;
            shadow = shadow_without + wanted_shadow;
            positions = positions_without + wanted_positions;
            detail.body_lod = wanted;
            detail.marker = detail.budget_marker = false;
        }
    }
}

/// Reserves every marker first, then keeps the nearest full models that fit
/// both the remaining surface allowance and the shadow index limit, the
/// larger first at one depth (keeps_model_before).
void budget_unit_detail(const Inputs& in, Scene& scene, std::size_t rest) {
    if (in.body_lod_enabled) {
        budget_physical_bodies(in, scene, rest);
        return;
    }
    std::size_t surface = rest, shadow{};
    std::vector<std::size_t> near;
    for (std::size_t index = 0; index < scene.unit_detail.size(); ++index) {
        auto& detail = scene.unit_detail[index];
        if (!detail.eligible) {
            surface += detail.surface;
            shadow += detail.shadow;
        } else {
            surface += 6;
            if (!detail.marker)
                near.push_back(index);
            detail.marker = true;
            detail.budget_marker = !detail.distance_marker;
        }
    }
    std::sort(near.begin(), near.end(), [&](std::size_t a, std::size_t b) {
        return keeps_model_before(in, scene, a, b);
    });
    if (surface > maximum_vertices || shadow > maximum_vertices)
        throw GeometryFull();
    for (const auto index : near) {
        auto& detail = scene.unit_detail[index];
        const auto extra = detail.surface > 6 ? detail.surface - 6 : 0;
        if (extra <= maximum_vertices - surface && detail.shadow <= maximum_vertices - shadow) {
            detail.marker = false;
            detail.budget_marker = false;
            surface += extra;
            shadow += detail.shadow;
        }
    }
}

/// Counts a card draw against the same logical triangle budget as vertices.
/// @param[in,out] pass the pass receiving its geometry
/// @param count its logical vertices
void count_on_card(Pass& pass, std::size_t count) {
    auto& list = pass.list;
    const std::size_t held = list.vertices.size() + list.cards.vertices + count;
    list.peak = std::max(list.peak, held);
    if (held > maximum_vertices - std::min(maximum_vertices, pass.listed_before))
        throw GeometryFull();
    list.cards.vertices += count;
}

/// Lists the same billboard corners on the card with its picking metadata.
void marker_on_card(
    const Inputs& in, Pass& pass, const std::array<Vertex, 4>& corners, uint16_t unit
) {
    count_on_card(pass, 6);
    auto& cards = pass.list.cards;
    const std::array uv{corners[0].u, corners[0].v};
    if (cards.markers.empty()) {
        cards.marker_uv = uv;
        cards.marker_first_index = static_cast<uint32_t>(cards.indices.size());
        constexpr std::array<uint32_t, 6> fan{0, 1, 2, 0, 2, 3};
        cards.indices.insert(cards.indices.end(), fan.begin(), fan.end());
    }
    if (cards.marker_uv != uv)
        throw std::runtime_error("Strategic marker material changed within one list");
    renderer_live_gpu::MarkerInstance marker{};
    std::array<std::array<float, 3>, 4> points{};
    constexpr float none = std::numeric_limits<float>::infinity();
    std::array<float, 4> bounds{none, none, -none, -none};
    const auto& m = in.clip_projection;
    for (std::size_t index = 0; index < corners.size(); ++index) {
        const auto& corner = corners[index];
        marker.corners[index] = {corner.x, corner.height, corner.z};
        const auto point = points[index] = {
            m[0] * corner.x + m[1] * corner.height + m[2] * corner.z + m[3],
            m[4] * corner.x + m[5] * corner.height + m[6] * corner.z + m[7],
            m[8] * corner.x + m[9] * corner.height + m[10] * corner.z + m[11]
        };
        bounds[0] = std::min(bounds[0], point[0]);
        bounds[1] = std::min(bounds[1], point[1]);
        bounds[2] = std::max(bounds[2], point[0]);
        bounds[3] = std::max(bounds[3], point[1]);
    }
    marker.brightness = corners[0].brightness;
    marker.color = {corners[0].red, corners[0].green, corners[0].blue};
    const auto instance = static_cast<uint32_t>(cards.markers.size());
    cards.markers.push_back(marker);
    const auto vertex = pass.list.vertices.size();
    if (cards.marker_runs.empty() || cards.marker_runs.back().vertex != vertex)
        cards.marker_runs.push_back({vertex, instance, 0});
    ++cards.marker_runs.back().instance_count;
    auto& drawn = cards.units.emplace_back();
    drawn.unit_id = unit;
    drawn.vertex = vertex;
    drawn.instance = instance;
    drawn.first_index = cards.marker_first_index;
    drawn.index_count = 6;
    drawn.left = bounds[0];
    drawn.top = bounds[1];
    drawn.right = bounds[2];
    drawn.bottom = bounds[3];
    drawn.bounded = renderer_live_camera::triangle_hit_bounded({points[0], points[1], points[2]}) &&
                    renderer_live_camera::triangle_hit_bounded({points[0], points[2], points[3]});
    drawn.marker = true;
}

/// Draws a fixed-pixel billboard through the ordinary triangle stream, so
/// the same visible surface supplies unit picking and HUD bounds.
void unit_marker(
    const Inputs& in,
    Pass& pass,
    const UnitDetail& detail,
    uint16_t id,
    uint8_t owner,
    std::optional<AtlasRect>& white_material,
    const PaletteBytes& white_palette,
    bool strategic = false
) {
    const auto& across = pass.scene.unit_marker_across;
    const auto& down = pass.scene.unit_marker_down;
    const float radius = pass.scene.unit_marker_radius;
    auto center = detail.center;
    // Keep the complete billboard above its anchor, including
    // at shallow camera angles where its down axis changes world height.
    center[1] += radius * (std::abs(across[1]) + std::abs(down[1])) + 0.25F;
    const auto& p = in.clip_projection;
    const float sx = p[0] * center[0] + p[1] * center[1] + p[2] * center[2] + p[3];
    const float sy = p[4] * center[0] + p[5] * center[1] + p[6] * center[2] + p[7];
    if (sx + radius < 0 || sy + radius < 0 || sx - radius > in.clip_width ||
        sy - radius > in.clip_height)
        return;
    if (!white_material) {
        constexpr std::array<uint8_t, 1> pixel{0};
        white_material = material(pass, white_palette, 1, 1, pixel, {}, -1, Fog::seen);
    }
    const auto rect = *white_material;
    const auto& color = in.owner_colors[owner % in.owner_colors.size()];
    const auto corner = [&](float x, float y) {
        Vertex vertex{
            center[0] + radius * (x * across[0] + y * down[0]),
            center[1] + radius * (x * across[1] + y * down[1]),
            center[2] + radius * (x * across[2] + y * down[2]),
            (rect.x + 0.5F) / pass.scene.texture_width,
            (rect.y + 0.5F) / pass.scene.texture_height,
            detail.brightness
        };
        vertex.red = color[0] / 255.0F;
        vertex.green = color[1] / 255.0F;
        vertex.blue = color[2] / 255.0F;
        return vertex;
    };
    const auto first = pass.list.vertices.size();
    const std::array corners{corner(-1, -1), corner(1, -1), corner(1, 1), corner(-1, 1)};
    if (strategic && in.markers_on_card)
        marker_on_card(in, pass, corners, id);
    else {
        polygon(pass, corners);
        pass.list.unit_ranges.push_back({id, first, 6});
    }
    ++pass.list.drawn;
}

/// The palette colour a team's mask mixes in. An absent palette mixes black.
///
/// @param in the frame
/// @param team the team's colour number
/// @return red, green, blue and alpha
present::materials::Colour team_draw_colour(const Inputs& in, uint8_t team) noexcept {
    present::materials::Colour colour{};
    if (in.palette == nullptr)
        return colour;
    const uint8_t index = oa::ui::hud::colour_dot_index(team);
    const std::size_t at = static_cast<std::size_t>(index) * palette_entry_bytes;
    colour.red = (*in.palette)[at];
    colour.green = (*in.palette)[at + 1];
    colour.blue = (*in.palette)[at + 2];
    return colour;
}

/// The atlas key of one face.
///
/// The key holds what the bake reads. A face whose stored surface changes
/// nothing keeps the picture's size and bytes, so teams share one place while
/// the sun is off. A base map, a base colour, a tiling other than one, or a
/// team range on a palette picture is mixed in as well, and the team colour
/// with that range, sun or not. With the sun on, the key also holds the sun,
/// the team and the maps the shade reads. A back face that is lit is mixed
/// only when the surface says so.
///
/// @param pixels the unlit bytes, rgba or palette indices
/// @param width the picture's width
/// @param height its height
/// @param texture the texture's name
/// @param team the colour a mask or a team range mixes in
/// @param picture how `pixels` are stored
/// @return the key
uint64_t face_place_digest(
    std::span<const uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    std::string_view texture,
    present::materials::Colour team,
    present::materials::PixelFormat picture
) {
    const std::size_t bytes = static_cast<std::size_t>(width) * height * 4;
    uint64_t digest = mix_word(hash_start, width);
    digest = mix_word(digest, height);
    digest = mix_bytes(digest, pixels.size() < bytes ? pixels : pixels.first(bytes));
    const present::materials::MapLight sun = present::materials::draw_light();
    const present::materials::Lookup* lookup = present::materials::card_lookup();
    present::materials::SurfaceRecord surface;
    if (lookup != nullptr)
        surface = lookup->surface(texture);
    const present::materials::FacePlaceKey parts =
        present::materials::face_place_key(surface, picture);
    // Size and bytes alone. A declaration that changes nothing is not mixed,
    // and neither is the team.
    if (!sun.enabled && !parts.declaration)
        return digest;
    if (parts.declaration) {
        const uint8_t colour_bytes[4] = {
            surface.base_colour.red,
            surface.base_colour.green,
            surface.base_colour.blue,
            surface.base_colour.alpha
        };
        digest = mix_bytes(digest, colour_bytes);
        digest = mix_word(digest, surface.tiling_256);
        digest = mix_word(digest, surface.base.width);
        digest = mix_word(digest, surface.base.height);
        digest = mix_bytes(digest, surface.base.pixels);
        if (parts.team) {
            digest = mix_word(digest, static_cast<uint64_t>(surface.team_first));
            digest = mix_word(digest, static_cast<uint64_t>(surface.team_count));
            const uint8_t range_team[4] = {team.red, team.green, team.blue, team.alpha};
            digest = mix_bytes(digest, range_team);
        }
    }
    if (!sun.enabled)
        return digest;
    const uint8_t sun_bytes[3] = {sun.sun_x, sun.sun_y, sun.sun_z};
    digest = mix_bytes(digest, sun_bytes);
    const uint8_t team_bytes[4] = {team.red, team.green, team.blue, team.alpha};
    digest = mix_bytes(digest, team_bytes);
    if (lookup == nullptr)
        return digest;
    const uint8_t factors[3] = {
        surface.roughness_factor, surface.metallic, surface.emissive_strength
    };
    digest = mix_bytes(digest, factors);
    for (const present::materials::Picture* map :
         {&surface.normal, &surface.roughness, &surface.emissive, &surface.team_colour}) {
        digest = mix_word(digest, map->width);
        digest = mix_word(digest, map->height);
        digest = mix_bytes(digest, map->pixels);
    }
    if (surface.two_sided)
        digest = mix_word(digest, static_cast<uint64_t>(surface.two_sided));
    return digest;
}

/// The atlas places of the colours and frames the models pass has found
/// this frame for one set of colours, which its draws on the card and in the
/// vertices share.
struct ModelMaterials {
    const FrameColours& colours;
    std::array<std::optional<AtlasRect>, 256> colors{};
    std::unordered_map<const FacePicture*, AtlasRect> textures{};
    /// A replacement packed earlier in this pass, by the face's atlas key, so
    /// one picture, sun, surface and team is placed once.
    std::unordered_map<uint64_t, AtlasRect> replacements{};
    /// The places of the pictures a pack's model brings its own faces
    /// (MeshFace::colours), by the picture and the team that draws it, found
    /// once a pass however many faces show it; none for one the atlas cannot
    /// hold.
    std::map<std::pair<const present::scene::ColourPicture*, uint8_t>, std::optional<AtlasRect>>
        own_pictures{};
};

/// What becomes of the alpha a truecolour picture's texels hold when it is
/// packed.
enum class PackedAlpha : uint8_t {
    stored,  ///< kept as the picture holds it
    opaque,  ///< every texel covers
    cut_out, ///< a texel below scene::colour_cut_out_alpha is left out, the others cover
};

/// Returns where a type's textures for a team start in the frame's model
/// draws, made unfound the first time the frame draws the type for it.
///
/// @param[in,out] cards the frame's model draws
/// @param type the type's place in the types kept
/// @param slots its textures
/// @param team the team colour it draws with
/// @param colour_set the set of colours it draws in
/// @return the first texture's place
uint32_t
card_table(ModelCards& cards, uint32_t type, std::size_t slots, uint8_t team, uint8_t colour_set) {
    for (auto table = cards.tables.rbegin(); table != cards.tables.rend(); ++table)
        if (table->type == type && table->team == team && table->colour_set == colour_set)
            return table->first;
    const auto first = static_cast<uint32_t>(cards.slot_states.size());
    cards.slot_states.resize(cards.slot_states.size() + slots, 0);
    cards.textures.resize(
        cards.textures.size() + 4 * slots, renderer_live_gpu::model_texture_unfound
    );
    cards.tables.push_back({type, team, first, colour_set});
    return first;
}

/// Packs a truecolour replacement at its own size, or finds one already packed.
///
/// `digest` is the face's atlas key. The rectangle is kept apart from palette
/// materials. A picture the rows cannot hold returns null, and the face keeps
/// its palette frame. A pass that may not pack stops when the picture is not
/// yet packed (Unpacked). The bytes are copied as stored, their alpha as
/// `alpha` says.
///
/// @param[in,out] pass the models pass
/// @param width the picture's width
/// @param height its height
/// @param pixels packed red, green, blue, alpha
/// @param digest the atlas key of the unlit face, the sun, the surface and the
///     team, and of what becomes of the alpha where that is not as stored
/// @param alpha what becomes of each texel's alpha
/// @param use what the frame does without the picture
/// @return the rectangle, or null when the picture cannot be packed
std::optional<AtlasRect> replacement_material(
    Pass& pass,
    uint32_t width,
    uint32_t height,
    std::span<const uint8_t> pixels,
    uint64_t digest,
    PackedAlpha alpha = PackedAlpha::stored,
    MaterialUseKind use = MaterialUseKind::installed
) {
    auto& scene = pass.scene;
    if (width == 0)
        return std::nullopt;
    if (height == 0)
        return std::nullopt;
    if (height > (std::numeric_limits<std::size_t>::max() / channels) / width)
        return std::nullopt;
    const std::size_t bytes = static_cast<std::size_t>(width) * height * channels;
    if (pixels.size() < bytes)
        return std::nullopt;
    if (const auto found = scene.installed_faces.find(digest);
        found != scene.installed_faces.end()) {
        pass.list.used.push_back({digest, width, height, use});
        return found->second.width == 0 ? std::nullopt : std::optional<AtlasRect>{found->second};
    }
    if (!pass.packing)
        throw Unpacked();
    pass.list.used.push_back({digest, width, height, use});
    // A picture that does not fit is remembered empty, so a pass that may
    // not pack falls back to the palette frame instead of waiting for it.
    return place_kept_material(
        pass,
        scene.installed_faces,
        digest,
        packed_edge(scene, width),
        packed_edge(scene, height),
        bench_timers::MaterialKind::surface,
        [&](const AtlasRect& rect) {
            const auto copy = [&](const TexelRows& target) {
                for (uint32_t y = 0; y != height; ++y) {
                    const std::size_t source = static_cast<std::size_t>(y) * width * channels;
                    auto* row = target.first + y * target.row_bytes;
                    std::copy_n(
                        pixels.data() + source, static_cast<std::size_t>(width) * channels, row
                    );
                    if (alpha == PackedAlpha::stored)
                        continue;
                    constexpr std::size_t alpha_byte = 3;
                    for (uint32_t x = 0; x != width; ++x) {
                        uint8_t& cover = row[x * channels + alpha_byte];
                        const bool clear = alpha == PackedAlpha::cut_out &&
                                           cover < present::scene::colour_cut_out_alpha;
                        cover = clear ? 0 : 255;
                    }
                }
            };
            write_picture(scene, rect, width, height, alpha != PackedAlpha::stored, copy);
        },
        [&](bool) { scene.installed_faces.emplace(digest, AtlasRect{}); }
    );
}

/// Returns a face picture's palette indices, row by row.
std::span<const uint8_t> picture_indices(const FacePicture& picture) noexcept {
    return {
        picture.indices,
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height)
    };
}

/// Returns the frame an animated face's sequence is at; 0 for any other face.
uint16_t running_frame(const MeshFace& face) noexcept {
    const bool runs = (face.flags & present::scene::face_animated) != 0 &&
                      (face.flags & present::scene::face_team) == 0 && face.cursor != nullptr &&
                      face.cursor->sequence != nullptr;
    return runs ? face.cursor->frame_index : uint16_t{0};
}

/// Finds the atlas place of the picture an installed pack gives a face, packed
/// once a pass by the face's atlas key: the card's faces and the faces drawn
/// from the frame's vertices take the same place. A face no pack names, or
/// whose picture cannot be packed, has none, and keeps its palette frame. A
/// pass that may not pack stops at a picture not yet packed (Unpacked).
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param[in,out] materials the places the pass has found
/// @param texture_name the face's texture name, as the model stores it
/// @param team_face true when the face is coloured by the owner's team
/// @param animated_frame the running frame of an animated face; 0 otherwise
/// @param team the team colour it draws with
/// @param alpha what becomes of each texel's alpha; a picture packed one way
///     is not the place of the same picture packed another
/// @param doubled packs it twice as bright, for a face whose shade is halved
///     to match
/// @return the picture's place, or nothing
std::optional<AtlasRect> installed_face(
    const Inputs& in,
    Pass& pass,
    ModelMaterials& materials,
    std::string_view texture_name,
    bool team_face,
    uint16_t animated_frame,
    uint8_t team,
    PackedAlpha alpha = PackedAlpha::stored,
    bool doubled = false
) {
    const present::gpu_world::FacePicture picture =
        present::gpu_world::card_face_picture(texture_name, team_face, animated_frame);
    std::optional<AtlasRect> replaced;
    const bool indexed = picture.format == present::materials::PixelFormat::palette8;
    if (!picture.pixels.empty()) {
        if (picture.truecolour || indexed) {
            present::materials::Colour team_colour = team_draw_colour(in, team);
            if (in.pack_faces_by_profile && in.profile != nullptr)
                if (const auto own = present::team_middle_colour(
                        *in.profile, materials.colours.palette, materials.colours.set, team
                    ))
                    team_colour = {(*own)[0], (*own)[1], (*own)[2]};
            uint64_t place = face_place_digest(
                picture.pixels,
                picture.width,
                picture.height,
                texture_name,
                team_colour,
                picture.format
            );
            if (alpha != PackedAlpha::stored)
                place = mix_word(place, static_cast<uint64_t>(alpha));
            // A word no PackedAlpha has, so that the two never share a place.
            constexpr uint64_t doubled_word = 0x100;
            if (doubled)
                place = mix_word(place, doubled_word);
            // A picture of indices is another in each set of the game's colours.
            if (indexed && in.pack_faces_by_profile)
                place = mix_word(place, materials.colours.digest);
            const auto cached = materials.replacements.find(place);
            const auto kept = pass.scene.installed_faces.find(place);
            if (cached != materials.replacements.end())
                replaced = cached->second;
            else if (kept != pass.scene.installed_faces.end() && kept->second.width) {
                pass.list.used.push_back(
                    {place, picture.width, picture.height, MaterialUseKind::installed}
                );
                replaced = materials.replacements.emplace(place, kept->second).first->second;
            } else {
                std::vector<uint8_t> lit_storage;
                std::span<const uint8_t> palette;
                palette = materials.colours.palette;
                std::span<const uint8_t> packed = present::materials::lit_card_pixels(
                    picture.pixels,
                    picture.width,
                    texture_name,
                    picture.height,
                    team_colour,
                    lit_storage,
                    palette,
                    picture.format
                );
                if (doubled) {
                    std::vector<uint8_t> bright(packed.begin(), packed.end());
                    for (std::size_t at = 0; at < bright.size(); ++at)
                        if (at % channels != channels - 1)
                            bright[at] = static_cast<uint8_t>(std::min(255, 2 * int{bright[at]}));
                    lit_storage = std::move(bright);
                    packed = lit_storage;
                }
                replaced =
                    replacement_material(pass, picture.width, picture.height, packed, place, alpha);
                if (replaced)
                    materials.replacements.emplace(place, *replaced);
            }
        }
    }
    return replaced;
}

/// Finds the atlas place of the picture a pack's model brings a face of its
/// own (MeshFace::colours), once a pass for the picture and a team. The
/// picture is asked of the installed packs by the name its pack stores it
/// under (installed_face), so that the sun of the map and the maps the pack
/// declares for it light it as they light any installed picture; where no
/// installed picture answers to the name, the texels the match kept are
/// packed as they are. A texel covers or is left out as the picture's
/// material says (ColourPicture::cut_out), as in the view from above. A pass
/// that may not pack stops at a picture not yet packed (Unpacked).
///
/// The faces have no other picture to show, so one that finds no room has
/// the frame tried again in an emptied atlas, and then with smaller pictures
/// (Scene::coarseness), as a shipped material does. One that finds none at the
/// last attempt (Scene::last_attempt) is left out, and is not asked for again
/// until the atlas is next emptied.
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param[in,out] materials the places the pass has found
/// @param picture the pack's picture
/// @param team the team colour it draws with
/// @return the picture's place, or nothing for a picture without texels or
///     one the smallest pictures leave no room for, whose faces are not drawn
/// @throws AtlasFull when an emptied atlas, or smaller pictures, may have room
std::optional<AtlasRect> own_picture_place(
    const Inputs& in,
    Pass& pass,
    ModelMaterials& materials,
    const present::scene::ColourPicture& picture,
    uint8_t team
) {
    const std::pair key{&picture, team};
    if (const auto found = materials.own_pictures.find(key); found != materials.own_pictures.end())
        return found->second;
    const PackedAlpha alpha = picture.cut_out ? PackedAlpha::cut_out : PackedAlpha::opaque;
    std::optional<AtlasRect> place =
        installed_face(in, pass, materials, picture.name, false, 0, team, alpha);
    if (!place && picture.texels != nullptr && picture.width > 0 && picture.height > 0) {
        const auto width = static_cast<uint32_t>(picture.width);
        const auto height = static_cast<uint32_t>(picture.height);
        const std::span<const uint8_t> texels(
            picture.texels, static_cast<std::size_t>(width) * height * channels
        );
        // Kept apart from the place of the same bytes lit by a pack.
        constexpr uint64_t kept_texels = 0x6b657074;
        uint64_t digest = mix_word(mix_word(mix_word(hash_start, kept_texels), width), height);
        digest = mix_word(mix_bytes(digest, texels), static_cast<uint64_t>(alpha));
        const bool left_out = pass.scene.installed_faces.contains(digest);
        place = replacement_material(
            pass, width, height, texels, digest, alpha, MaterialUseKind::needed
        );
        if (!place && !left_out && !pass.scene.last_attempt)
            throw AtlasFull(packed_edge(pass.scene, height));
    }
    materials.own_pictures.emplace(key, place);
    return place;
}

/// Returns where a corner of a face of a pack's model lies in the atlas: its
/// own coordinate along each edge of the picture's rectangle, held half a
/// texel inside it (scene::texel_place), so that it never reads the material
/// packed beside it.
///
/// @param scene the scene, for its atlas's size
/// @param rect the picture's place in the atlas
/// @param corner the corner's place on its picture
/// @return the atlas coordinates, across and down
std::array<float, 2> own_corner_place(
    const Scene& scene, const AtlasRect& rect, const present::scene::PicturePoint& corner
) noexcept {
    constexpr float texel = 65536.0F;
    const auto along = [](int32_t coordinate, uint32_t edge) {
        return static_cast<float>(
                   present::scene::texel_place(coordinate, static_cast<int32_t>(edge))
               ) /
               texel;
    };
    return {
        (static_cast<float>(rect.x) + along(corner.u, rect.width)) /
            static_cast<float>(scene.texture_width),
        (static_cast<float>(rect.y) + along(corner.v, rect.height)) /
            static_cast<float>(scene.texture_height)
    };
}

/// Tells whether a game's model textures leave out an index of their own,
/// apart from the one that leaves a hole in a unit's picture.
bool textures_have_key(const present::ModelPolicy& policy) noexcept {
    return policy.texture_key != policy.image_key;
}

/// Returns which texels of a model's texture cover, where its game's textures
/// have a key of their own (textures_have_key): all but that key's, and those
/// the shade turns into a hole.
///
/// @param policy the game's rules
/// @param pixels the texture's indices
/// @param shade the index each becomes; none for a texture that is not shaded
/// @param[out] coverage takes the texels' coverage
/// @return the coverage
std::span<const uint8_t> texture_coverage(
    const present::ModelPolicy& policy,
    std::span<const uint8_t> pixels,
    std::span<const uint8_t> shade,
    std::vector<uint8_t>& coverage
) {
    coverage.resize(pixels.size());
    std::ranges::transform(pixels, coverage.begin(), [&](uint8_t index) {
        const uint8_t shown = shade.empty() ? index : shade[index];
        return static_cast<uint8_t>(index != policy.texture_key && shown != policy.image_key);
    });
    return coverage;
}

/// Returns where a model's unshaded texture lies in the atlas, packed the
/// first time a picture asks for it.
///
/// @param pass the pass the atlas is packed in
/// @param policy the game's rules
/// @param palette the colours it is drawn in
/// @param frame the texture
/// @param[in,out] textures those packed in these colours before
AtlasRect plain_texture(
    Pass& pass,
    const present::ModelPolicy& policy,
    const PaletteBytes& palette,
    const FacePicture& frame,
    std::unordered_map<const FacePicture*, AtlasRect>& textures
) {
    if (const auto found = textures.find(&frame); found != textures.end())
        return found->second;
    const auto pixels = picture_indices(frame);
    std::vector<uint8_t> coverage;
    if (textures_have_key(policy))
        texture_coverage(policy, pixels, {}, coverage);
    const auto rect = material(
        pass,
        palette,
        static_cast<uint32_t>(frame.width),
        static_cast<uint32_t>(frame.height),
        pixels,
        coverage,
        -1,
        Fog::seen
    );
    textures.emplace(&frame, rect);
    return rect;
}

/// Finds a texture of a type in the atlas for a team, as the models pass
/// finds a polygon's: its colour's material, or its frame's, which a frame
/// that is not drawn leaves drawn nowhere. A truecolour replacement packed
/// for the face's name takes the place of that frame. A pass that may not
/// pack stops at a material not yet packed (Unpacked).
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param[in,out] materials the places the pass has found
/// @param slot the texture
/// @param at its place in the frame's model draws
/// @param team the team colour it draws with
void find_card_slot(
    const Inputs& in,
    Pass& pass,
    ModelMaterials& materials,
    const CardSlot& slot,
    uint32_t at,
    uint8_t team
) {
    auto& cards = pass.list.cards;
    const bool colored = slot.face == nullptr;
    AtlasRect rect{};
    bool installed = false;
    if (colored) {
        auto& cached = materials.colors[slot.color];
        if (!cached) {
            const std::array pixel{slot.color};
            cached = material(pass, materials.colours.palette, 1, 1, pixel, {}, -1, Fog::seen);
        }
        rect = *cached;
    } else {
        const bool team_face = (slot.face->flags & present::scene::face_team) != 0;
        const std::optional<AtlasRect> replaced = installed_face(
            in,
            pass,
            materials,
            slot.texture_name,
            team_face,
            slot.first_frame ? uint16_t{0} : running_frame(*slot.face),
            team
        );
        if (replaced) {
            rect = *replaced;
            installed = true;
        } else {
            const auto* frame = shown_picture(*slot.face, slot.first_frame, team);
            if (frame == nullptr) {
                cards.slot_states[at] = 2;
                return;
            }
            rect = plain_texture(
                pass, in.policy, materials.colours.palette, *frame, materials.textures
            );
        }
    }
    // A polygon's first and third corners' places, as the vertices take them.
    // A palette face is addressed at a texel centre. An installed picture is
    // addressed at the left of each texel, which is where draw_unit_frame's
    // floor of u times one less than the edge reads that picture.
    constexpr std::array<float, 4> u{0, 1, 1, 0};
    constexpr std::array<float, 4> v{0, 0, 1, 1};
    const float along = installed && rect.width > 1 ? 0.0F : 0.5F;
    const float down = installed && rect.height > 1 ? 0.0F : 0.5F;
    float* place = cards.textures.data() + std::size_t{at} * 4;
    for (const std::size_t index : {std::size_t{0}, std::size_t{2}}) {
        *place++ = (rect.x + along + (colored ? 0 : u[index] * (rect.width - 1))) /
                   pass.scene.texture_width;
        *place++ = (rect.y + down + (colored ? 0 : v[index] * (rect.height - 1))) /
                   pass.scene.texture_height;
    }
    cards.slot_states[at] = 1;
}

/// Returns the instance of the draw the models pass is listing, made the
/// first time the draw asks for it: its model's vertices placed as its
/// vertices would be, by the card from its pieces' records where the frame
/// places them (Inputs::models_placed_on_card), each piece's first or
/// running frame, and its type's textures for its team, found as its
/// polygons need them; its brightness full until its surface is drawn.
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param index the draw's place in Frame::meshes
/// @param drawn the model's draw
/// @param type_index its type (CardTypes::draw_types)
/// @return the instance's place in ModelCards::instances, or -1 where the
///     card cannot hold it
int64_t card_instance(
    const Inputs& in, Pass& pass, std::size_t index, const Drawn& drawn, uint32_t type_index
) {
    auto& cards = pass.list.cards;
    if (cards.draw_instance >= 0)
        return cards.draw_instance;
    if (cards.instances.size() >= renderer_live_gpu::largest_model_instance_count)
        return -1;
    const auto& type = pass.scene.card_types.types[type_index];
    const auto pieces = drawn.pieces;
    // Its exact posed vertices can be shared; each instance places them.
    const auto& position = drawn.mesh.position;
    const float x = position.x / fixed_scale;
    const float h = position.y / fixed_scale;
    const float z = position.z / fixed_scale;
    const int64_t prefix =
        drawn.prefix ? card_root_prefix(cards, type_index, type, *drawn.prefix) : -1;
    // The card places a model whose pieces' transformed vertices are its
    // instance's, built from the pose its records give; vertices taken
    // before the instance could build them again stay the processor's.
    const auto* planned = index < in.planned.size() ? &in.planned[index] : nullptr;
    const int64_t placement =
        !drawn.prefix && in.models_placed_on_card && planned != nullptr &&
                planned->model.instance != nullptr && planned->shown_vertices.empty()
            ? card_placement(cards, type_index, type, *planned->model.instance)
            : -1;
    const int64_t first_position =
        drawn.prefix     ? (prefix >= 0 ? 0 : -1)
        : placement >= 0 ? cards.placements[static_cast<std::size_t>(placement)].first_vertex
                         : card_positions(cards, type_index, type, pieces);
    if (first_position < 0)
        return -1;
    // Each piece's first frame or its running one.
    const bool first_cached = shows_first_frame(drawn, true, in.moving_pieces_once_built);
    const bool first_moving = shows_first_frame(drawn, false, in.moving_pieces_once_built);
    const auto first_piece = static_cast<uint32_t>(cards.piece_frames.size());
    for (const auto& piece : pieces)
        cards.piece_frames.push_back(
            (piece.flags & present::scene::piece_cached) != 0 ? first_cached : first_moving
        );
    const uint32_t table =
        card_table(cards, type_index, type.slots.size(), drawn.mesh.team, drawn.mesh.colour_set);
    cards.draw_instance = static_cast<int64_t>(cards.instances.size());
    cards.instances.push_back(
        {type.first_record,
         type.record_count,
         static_cast<uint32_t>(first_position),
         type.piece_vertices.back(),
         first_piece,
         static_cast<uint32_t>(pieces.size()),
         table,
         static_cast<uint32_t>(type.slots.size()),
         1.0F,
         {x, h, z},
         drawn.prefix ? static_cast<uint32_t>(prefix + 1) : 0U,
         placement >= 0 ? static_cast<uint32_t>(placement + 1) : 0U}
    );
    return cards.draw_instance;
}

/// Returns a point of a card instance's type as the card has it before its
/// instance's origin is added: from the processor's floats, or, for an
/// instance the card places, from the draw's posed vertex, as the card
/// writes it.
///
/// @param cards the frame's model draws
/// @param instance the draw's instance
/// @param type its type
/// @param draw the model's draw
/// @param piece the point's piece
/// @param point the point, among its type's
/// @return the point's x/65536, height/65536 and -(z/65536)
std::array<float, 3> card_point(
    const ModelCards& cards,
    const renderer_live_gpu::ModelInstance& instance,
    const CardType& type,
    const Drawn& drawn,
    std::size_t piece,
    std::size_t point
) {
    if (instance.placement == 0) {
        const float* local = cards.positions.data() + (std::size_t{instance.positions} + point) * 3;
        return {local[0], local[1], local[2]};
    }
    const auto& posed =
        drawn.pieces[piece].points
            [type.body_detail ? type.source_vertices[point] : point - type.piece_vertices[piece]];
    return {posed.x / fixed_scale, posed.y / fixed_scale, -(posed.z / fixed_scale)};
}

/// Calls an action with every point of a card instance's type, as card_point
/// gives it, piece after piece, until the action returns false.
///
/// @param cards the frame's model draws
/// @param instance the draw's instance
/// @param type its type
/// @param draw the model's draw
/// @param action takes a point; false stops the visit
/// @return false where the action stopped it
template <typename Action>
bool visit_card_points(
    const ModelCards& cards,
    const renderer_live_gpu::ModelInstance& instance,
    const CardType& type,
    const Drawn& drawn,
    Action&& action
) {
    for (std::size_t piece = 0; piece + 1 < type.piece_vertices.size(); ++piece)
        for (std::size_t point = type.piece_vertices[piece]; point < type.piece_vertices[piece + 1];
             ++point)
            if (!action(card_point(cards, instance, type, drawn, piece, point)))
                return false;
    return true;
}

/// Casts the shadow of the draw the models pass is listing into the
/// shadows' map, where the card casts it (shadow_on_card): a building's
/// silhouette of its cached pieces sheared a quarter across and up, its
/// picture taken out of it; any other model's picture, without the part of
/// a digger under the ground or of a unit under the water where its picture
/// has a depth plane. The picture is the pieces its cached image holds,
/// without its walls of the image key. Each lies shadow_offset_x right of
/// the model, at the ground's height under it, at the frame's shadow level,
/// its corners at the whole pixels from the model's place that its picture
/// takes them at; the card leaves out the faces whose corners run
/// anticlockwise as laid, as the game's fill does. The pieces each kind
/// casts are marked in its instance's piece words, and the card casts it in
/// its type's group (group_card_casts).
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param index the draw's place in Frame::meshes
/// @param drawn the model's draw
/// @param shadow how it casts (shadow_of_draw)
/// @param type_index its type (CardTypes::draw_types)
void cast_on_card(
    const Inputs& in,
    Pass& pass,
    std::size_t index,
    const Drawn& drawn,
    const DrawShadow& shadow,
    uint32_t type_index,
    uint64_t piece_mask = std::numeric_limits<uint64_t>::max()
) {
    auto& cards = pass.list.cards;
    if (cards.cast_depths >= most_cast_depths)
        return;
    const int64_t made = card_instance(in, pass, index, drawn, type_index);
    if (made < 0) {
        if (drawn.prefix)
            throw GeometryFull();
        return;
    }
    const auto instance = static_cast<uint32_t>(made);
    const auto& type = pass.scene.card_types.types[type_index];
    const auto pieces = drawn.pieces;
    const auto& mesh = drawn.mesh;
    // The model's place, as its instance's vertices are placed from it.
    const float across = shadow.position.x / fixed_scale;
    const float down = shadow.position.z / fixed_scale;
    const float base = shadow.position.y / fixed_scale;
    const float ground_half = static_cast<float>(mesh.shadow.ground) * height_lift;
    float opacity =
        0.5F * std::min(shadow_level(in), model::shadow_full_level) / model::shadow_full_level;
    // Far out, a small shadow fades as its decal would, by the size of
    // the picture it is laid from.
    if (in.detail_scale > 0 && in.detail_scale < 1) {
        const auto& record = cards.instances[instance];
        float left = std::numeric_limits<float>::infinity();
        float top = left;
        float right = -left;
        float bottom = -left;
        if (drawn.prefix) {
            const auto bounds =
                root_prefix_view_bounds(in, in.planned[index], *drawn.prefix, piece_mask);
            if (!bounds)
                return;
            left = bounds->low[0];
            right = bounds->high[0];
            top = bounds->low[2] - (bounds->high[1] - base) * 0.5F;
            bottom = bounds->high[2] - (bounds->low[1] - base) * 0.5F;
        } else {
            visit_card_points(cards, record, type, drawn, [&](const std::array<float, 3>& local) {
                const float corner_across = record.origin[0] + local[0];
                const float corner_height = record.origin[1] + local[1];
                const float corner_z = record.origin[2] + local[2];
                const float corner_down = corner_z - (corner_height - base) * 0.5F;
                left = std::min(left, corner_across);
                right = std::max(right, corner_across);
                top = std::min(top, corner_down);
                bottom = std::max(bottom, corner_down);
                return true;
            });
        }
        const float diameter = std::min(right - left, bottom - top) * in.detail_scale;
        opacity *= std::clamp((diameter - 0.25F) / 0.75F, 0.0F, 1.0F);
        if (!(opacity > 0))
            return;
    }
    const float depth = static_cast<float>(65534U - cards.cast_depths++) / 65535.0F;
    // The part of a digger under the ground, or of a unit under the water,
    // casts none where its picture has a depth plane.
    constexpr float every_height = -std::numeric_limits<float>::max();
    float least_height = every_height;
    const int32_t lift = std::max(0, sea_level(in) - shadow.position.y / 65536);
    if (!drawn.prefix && !shadow.building && mesh.image.depth != nullptr &&
        (shadow.digger || lift > 0))
        least_height = shadow.digger ? 0.0F : static_cast<float>(lift);
    // The pieces the cached picture holds.
    const bool every_piece = drawn.prefix != nullptr || mesh.to_build != 0.0F || mesh.image.whole;
    // The pieces its picture casts and those its silhouette casts, marked in
    // its instance's piece words, and the corners each takes.
    std::size_t picture_corners{}, silhouette_corners{};
    auto* words = cards.piece_frames.data() + cards.instances[instance].pieces;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if (type.body_detail &&
            (piece >= body_lod_piece_limit || (piece_mask & (uint64_t{1} << piece)) == 0))
            continue;
        const uint8_t flags = pieces[piece].flags;
        const bool cached = (flags & present::scene::piece_cached) != 0;
        if ((flags & present::scene::piece_visible) == 0 || (!cached && !every_piece))
            continue;
        words[piece] |= renderer_live_gpu::model_piece_cast;
        picture_corners += type.piece_picture_corners[piece];
        if (shadow.building && cached) {
            words[piece] |= renderer_live_gpu::model_piece_silhouette;
            silhouette_corners += type.piece_silhouette_corners[piece];
        }
    }
    const auto add_cast = [&](uint32_t kind, float light) {
        cards.casts.push_back(
            {instance, kind, base, ground_half, least_height, light, depth, across, down}
        );
        cards.cast_types.push_back(type_index);
        cards.cast_corners +=
            kind == renderer_live_gpu::shadow_cast_sheared ? silhouette_corners : picture_corners;
    };
    if (shadow.building) {
        // The building's own picture first, at the silhouette's depth.
        add_cast(renderer_live_gpu::shadow_cast_cut, 1.0F);
        add_cast(renderer_live_gpu::shadow_cast_sheared, 1.0F - opacity);
    } else {
        add_cast(renderer_live_gpu::shadow_cast_picture, 1.0F - opacity);
    }
}

/// Says once a model, with its name, that the card cannot draw it and why:
/// it is drawn from the frame's vertices instead, every face still taking
/// the picture an installed pack gives it.
///
/// @param planned what the game's planner knows of it; null for no name to give
/// @param[in,out] refusal why, which is emptied
void note_card_refusal(const ModelDraw* planned, std::string& refusal) {
    static std::mutex guard;
    static std::unordered_set<std::string> noted;
    std::string name = "a model";
    if (planned != nullptr && planned->model.def != nullptr) {
        const char* object_name = planned->model.def->object_name;
        const char* end = object_name + sizeof(planned->model.def->object_name);
        name.assign(object_name, std::find(object_name, end, '\0'));
    }
    {
        const std::lock_guard lock(guard);
        if (noted.insert(name).second)
            std::cerr << "open-annihilation: graphics: the card cannot draw " << name << ": "
                      << refusal << "; it is drawn from the frame's vertices, keeping its "
                      << "installed pictures\n";
    }
    refusal.clear();
}

/// Finds the type on the card of every model the frame draws, before the
/// scene's passes run, so that the passes, at once on the drawing threads,
/// only read them (CardTypes::draw_types); none without models on the card.
///
/// @param in the frame
/// @param[in,out] types the types kept
void find_card_types(const Inputs& in, CardTypes& types) {
    types.image_key = in.policy.image_key;
    const auto& meshes = in.frame->meshes;
    types.draw_types.assign(in.models_on_card ? meshes.size() : 0, -1);
    const auto physical = in.models_on_card && in.body_lod_enabled ? meshes.size() : 0;
    types.body_draw_types_low.assign(physical, -1);
    types.body_draw_types_medium.assign(physical, -1);
    // Poses the frames no longer draw are forgotten now and then.
    if (types.by_pose.size() > 4 * meshes.size() + 1024)
        types.by_pose.clear();
    constexpr int32_t unfound = -2;
    for (std::size_t index = 0; index < types.draw_types.size(); ++index) {
        const auto drawn = drawn_at(in, index);
        const auto& mesh = drawn.mesh;
        const auto* planned = index < in.planned.size() ? &in.planned[index] : nullptr;
        const bool found = mesh.model != nullptr && !mesh.model->owner.expired();
        // A pose keeps its model's pieces: the types found for it under these
        // types' revision hold while it draws the same model.
        CardInstanceTypes* memo = nullptr;
        if (found) {
            memo = &types.by_pose[mesh.pose];
            const auto& owner = mesh.model->owner;
            if (memo->revision != types.revision || types.revision == 0 ||
                memo->mesh != mesh.model || memo->model.owner_before(owner) ||
                owner.owner_before(memo->model))
                *memo = {types.revision, mesh.model, owner, {unfound, unfound, unfound}};
        }
        const auto type_of = [&](std::size_t detail) {
            auto& known = memo->types[detail];
            if (known == unfound) {
                std::optional<body_lod::Quality> quality;
                if (detail != 0)
                    quality = detail == 1 ? body_lod::Quality::low : body_lod::Quality::medium;
                known = card_type(
                    types, *mesh.model, drawn.pieces, in.policy.textured_triangles, quality
                );
            }
            return known;
        };
        if ((mesh.drawn || (planned != nullptr && planned->preplan_omitted)) && found) {
            types.draw_types[index] = type_of(0);
            if (!types.refusal.empty())
                note_card_refusal(planned, types.refusal);
        }
        if (drawn.prefix && types.draw_types[index] < 0)
            throw std::runtime_error("Root prefix draw has no supported GPU type");
        if (index < physical && mesh.drawn && found &&
            drawn.pieces.size() <= body_lod_piece_limit) {
            types.body_draw_types_low[index] = type_of(1);
            types.body_draw_types_medium[index] = type_of(2);
        }
    }
}

/// Rechecks an omitted plan's producer before any policy can bypass validation.
/// Tagged records retain their references and original indices but no geometry.
/// @param in the frame's current policy and sight
/// @param types the types freshly found after registry trimming
void verify_preplanned_omissions(const Inputs& in, const CardTypes& types) {
    const auto& draws = in.planned;
    for (std::size_t index = 0; index < draws.size(); ++index) {
        const auto& draw = draws[index];
        if (!draw.preplan_omitted)
            continue;
        if (!in.geometry_shadows_in_view || !in.geometry_shadow_metadata || !in.models_on_card ||
            draw.plan.linked.drawn || draw.plan.level != model::UnitSupersampling::off ||
            !draw.plan.model.carried.empty() || !draw.shown_vertices.empty() ||
            !draw.shown_position ||
            draws.size() >= std::min<std::size_t>(
                                most_cast_depths, renderer_live_gpu::largest_model_instance_count
                            ) ||
            index >= types.draw_types.size() || types.draw_types[index] < 0 ||
            !geometry_shadow_metadata_candidate(draw, sea_level(in)) || in.translucent_units ||
            (draw.model.unit->state_flags & model::unit_state_cloaked) != 0 ||
            (draw.model.unit->flags & OA_UNIT_FLAG_SELECTED) != 0)
            throw std::runtime_error("3D preplanned model needs its ordinary plan");
        const auto position = *draw.shown_position;
        const float x = position.x / fixed_scale;
        const float h = position.y / fixed_scale;
        const float z = position.z / fixed_scale;
        if (fog_at(in.sight, static_cast<int32_t>(x), static_cast<int32_t>(z - h * height_lift)) !=
            Fog::seen)
            throw std::runtime_error("3D preplanned model needs its ordinary sight plan");
    }
}

/// Refuses deferred shadow pixels without the current frame's geometry support.
/// @param in the frame and its image policy
/// @param types the model types freshly found for every draw
void verify_geometry_shadow_metadata(const Inputs& in, const CardTypes& types) {
    if (!in.geometry_shadow_metadata || !in.planned_shadows || shadow_level(in) == 0)
        return;
    const auto& draws = in.planned;
    for (std::size_t index = 0; index < draws.size(); ++index) {
        const auto& draw = draws[index];
        if (draw.root_prefix)
            continue;
        if (draw.preplan_omitted)
            continue;
        if (draw.model.state == nullptr || !draw.model.state->deferred_image)
            continue;
        const auto& image = *draw.model.state->deferred_image;
        if (!in.models_on_card || index >= types.draw_types.size() || types.draw_types[index] < 0 ||
            !geometry_shadow_metadata_candidate(draw, sea_level(in)) || image.width <= 0 ||
            image.height <= 0 || uint64_t(image.width) * uint64_t(image.height) > maximum_vertices)
            throw std::runtime_error("3D model shadow needs its cached image pixels");
    }
}

/// Returns the shadows' map for the part of the map, as the game paints it,
/// the frame shows: a texel a map pixel, or 2, 4 or 8 where the part is
/// wider or taller than the largest map.
///
/// @param in the frame
/// @return the map
renderer_live_gpu::ShadowMap shadow_map_for(const Inputs& in) {
    return renderer_live_frame::shadow_map_for_crop(in.left, in.top, in.right, in.bottom);
}

/// Draws a model on the card where it can (Inputs::models_on_card), in its
/// type's group: the card draws every triangle corner of its type from its
/// vertices placed as they would have been, with the textures they would
/// have taken, leaving out the pieces it does not draw, the polygons whose
/// textures have no frame or of the image key where it draws its picture,
/// and the triangles facing away. The caller has found it drawn whole, unlit
/// by its build, uncloaked, unreflected and unshaded.
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param[in,out] materials the places the pass has found
/// @param index the draw's place in Frame::meshes
/// @param drawn_mesh the model's draw
/// @param type_index its type (CardTypes::draw_types)
/// @param place its world place: x, height and z
/// @param brightness its light from the fog
/// @param image it draws from its picture
/// @param lights the nanolathe particles that light units' vertices
/// @param piece_mask the pieces a coarse body type draws
/// @return false where the card cannot draw it, having added nothing
bool draw_on_card(
    const Inputs& in,
    Pass& pass,
    ModelMaterials& materials,
    std::size_t index,
    const Drawn& drawn_mesh,
    uint32_t type_index,
    const std::array<float, 3>& place,
    float brightness,
    bool image,
    std::span<const std::array<float, 3>> lights,
    uint64_t piece_mask = std::numeric_limits<uint64_t>::max()
) {
    auto& cards = pass.list.cards;
    const auto& mesh = drawn_mesh.mesh;
    const auto* prefix = drawn_mesh.prefix;
    const int64_t made = card_instance(in, pass, index, drawn_mesh, type_index);
    if (made < 0)
        return false;
    const auto instance = static_cast<uint32_t>(made);
    const auto& type = pass.scene.card_types.types[type_index];
    const auto pieces = drawn_mesh.pieces;
    const auto& made_instance = cards.instances[instance];
    const auto& origin = made_instance.origin;
    // A nanolathe particle within a light's reach of a vertex would light
    // it; such a model's surface stays in the vertices. A particle that far
    // from the box around the vertices reaches none of them, as the
    // vertices' distances are worked out. A placement's box is its
    // vertices': each world coordinate rounds in their order.
    if (!prefix && !lights.empty()) {
        std::array<float, 3> low{place};
        std::array<float, 3> high{place};
        if (made_instance.placement != 0) {
            const auto& placement = cards.placements[made_instance.placement - 1];
            for (std::size_t axis = 0; axis < low.size(); ++axis) {
                low[axis] = std::min(low[axis], origin[axis] + placement.low[axis]);
                high[axis] = std::max(high[axis], origin[axis] + placement.high[axis]);
            }
        } else
            visit_card_points(
                cards, made_instance, type, drawn_mesh, [&](const std::array<float, 3>& local) {
                    for (std::size_t axis = 0; axis < low.size(); ++axis) {
                        const float coordinate = origin[axis] + local[axis];
                        low[axis] = std::min(low[axis], coordinate);
                        high[axis] = std::max(high[axis], coordinate);
                    }
                    return true;
                }
            );
        constexpr float light_radius = 32.0F;
        for (const auto& light : lights) {
            std::array<float, 3> gap{};
            for (std::size_t axis = 0; axis < gap.size(); ++axis)
                gap[axis] = std::max({0.0F, low[axis] - light[axis], light[axis] - high[axis]});
            if (gap[0] * gap[0] + gap[1] * gap[1] + gap[2] * gap[2] >= light_radius * light_radius)
                continue;
            if (!visit_card_points(
                    cards, made_instance, type, drawn_mesh, [&](const std::array<float, 3>& local) {
                        const float dx = (origin[0] + local[0]) - light[0];
                        const float dy = (origin[1] + local[1]) - light[1];
                        const float dz = (origin[2] + local[2]) - light[2];
                        return !(dx * dx + dy * dy + dz * dz < light_radius * light_radius);
                    }
                ))
                return false;
        }
    }
    cards.instances[instance].brightness = brightness;
    const uint32_t first_piece = cards.instances[instance].pieces;
    const uint32_t table = cards.instances[instance].textures;
    const uint8_t team = mesh.team;
    const std::size_t vertex = pass.list.vertices.size();
    // The pieces it draws, their textures found. The pick takes the bounds
    // of their vertices through the camera, as it projects vertices.
    const auto& camera = in.clip_projection;
    std::array<float, 4> bounds{
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity()
    };
    uint32_t corner_count = 0;
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if (type.body_detail &&
            (piece >= body_lod_piece_limit || (piece_mask & (uint64_t{1} << piece)) == 0))
            continue;
        if ((pieces[piece].flags & present::scene::piece_visible) == 0)
            continue;
        auto& word = cards.piece_frames[first_piece + piece];
        const bool first = (word & renderer_live_gpu::model_piece_first_frame) != 0;
        const uint32_t drawn_before = corner_count;
        for (uint32_t at = type.piece_polygons[piece]; at < type.piece_polygons[piece + 1]; ++at) {
            const auto& polygon = type.polygons[at];
            // A polygon of the image key is clear in a unit's picture.
            if (polygon.colored && image && polygon.color == in.policy.image_key)
                continue;
            const uint32_t slot = table + (first ? polygon.first_slot : polygon.running_slot);
            if (cards.slot_states[slot] == 0)
                find_card_slot(in, pass, materials, type.slots[slot - table], slot, team);
            if (cards.slot_states[slot] == 1)
                corner_count += (polygon.corners - 2) * 3;
        }
        if (corner_count == drawn_before)
            continue;
        word |= renderer_live_gpu::model_piece_drawn |
                (image ? renderer_live_gpu::model_piece_picture : 0);
        if (prefix)
            continue;
        for (std::size_t point = type.piece_vertices[piece]; point < type.piece_vertices[piece + 1];
             ++point) {
            const auto local = card_point(cards, made_instance, type, drawn_mesh, piece, point);
            const float x = origin[0] + local[0];
            const float height = origin[1] + local[1];
            const float z = origin[2] + local[2];
            const float across = camera[0] * x + camera[1] * height + camera[2] * z + camera[3];
            const float down = camera[4] * x + camera[5] * height + camera[6] * z + camera[7];
            bounds = {
                std::min(bounds[0], across),
                std::min(bounds[1], down),
                std::max(bounds[2], across),
                std::max(bounds[3], down)
            };
        }
    }
    cards.listings.push_back({vertex, type_index, instance});
    auto& drawn = cards.units.emplace_back();
    drawn.unit_id = picked_id(mesh);
    drawn.vertex = vertex;
    drawn.instance = instance;
    drawn.type = type_index;
    drawn.index_count = corner_count;
    drawn.listed = true;
    drawn.body_lod = type.body_detail.has_value() && corner_count != 0;
    drawn.root_prefix = prefix != nullptr;
    if (prefix)
        drawn.displayed_anchor = {
            std::round(
                camera[0] * origin[0] + camera[1] * origin[1] + camera[2] * origin[2] + camera[3]
            ),
            std::round(
                camera[4] * origin[0] + camera[5] * origin[1] + camera[6] * origin[2] + camera[7]
            )
        };
    if (corner_count == 0)
        return true;
    // The pick takes a triangle only inside its own bounds, which a root
    // prefix's proxy holds with a pixel to spare.
    if (prefix) {
        constexpr float margin = 1;
        const auto proxy = root_prefix_view_bounds(in, in.planned[index], *prefix, piece_mask);
        if (!proxy)
            throw std::runtime_error("Root prefix draw has no bounded selection proxy");
        const float radius_x = std::ceil(
            std::max(
                std::abs(proxy->picture[0] - drawn.displayed_anchor[0]),
                std::abs(proxy->picture[2] - drawn.displayed_anchor[0])
            ) +
            margin
        );
        const float radius_y = std::ceil(
            std::max(
                std::abs(proxy->picture[1] - drawn.displayed_anchor[1]),
                std::abs(proxy->picture[3] - drawn.displayed_anchor[1])
            ) +
            margin
        );
        bounds = {
            drawn.displayed_anchor[0] - radius_x,
            drawn.displayed_anchor[1] - radius_y,
            drawn.displayed_anchor[0] + radius_x,
            drawn.displayed_anchor[1] + radius_y
        };
    }
    drawn.left = bounds[0];
    drawn.top = bounds[1];
    drawn.right = bounds[2];
    drawn.bottom = bounds[3];
    return true;
}

/// Lists one strategic marker using only the immutable frame inputs.
/// @param in the frame
/// @param[in,out] pass the marker's exclusive output list
/// @param index the marker's position in WorldDrawList::unit_markers
/// @param[in,out] white_material the ordinary marker material, found once
/// @param white_palette the marker's fixed white palette
void strategic_marker(
    const Inputs& in,
    Pass& pass,
    std::size_t index,
    std::optional<AtlasRect>& white_material,
    const PaletteBytes& white_palette
) {
    const auto& marker = in.frame->unit_markers[index];
    if (marker.id == 0 || !(pass.scene.unit_marker_radius > 0))
        return;
    const auto id = static_cast<uint16_t>(marker.id);
    const auto& position = marker.position;
    const float x = position.x / fixed_scale;
    const float y = position.y / fixed_scale;
    const float z = position.z / fixed_scale;
    const float fog_z = z - y * height_lift;
    if (fog_at(in.sight, static_cast<int32_t>(x), static_cast<int32_t>(fog_z)) == Fog::black)
        return;
    UnitDetail detail{};
    // Strategic dots sit above their terrain or water receiver;
    // an aircraft retains its displayed altitude. No record moves.
    detail.center = {
        x,
        std::max(
            {y,
             float(sea_level(in)),
             height_at(*in.map, static_cast<int32_t>(x), static_cast<int32_t>(z))}
        ),
        z
    };
    detail.brightness = brightness_at(in, x, fog_z);
    UnitEmission emitted(pass, id, true);
    unit_marker(in, pass, detail, id, marker.owner, white_material, white_palette, true);
    return;
}

/// Lists a consecutive marker range with an already persistent white material.
void marker_range(
    const Inputs& in,
    Pass& pass,
    std::size_t first,
    std::size_t last,
    AtlasRect white,
    const PaletteBytes& palette
) {
    std::optional<AtlasRect> material = white;
    for (auto index = first; index < last; ++index) {
        begin_draw(pass, in.frame->meshes.size() + index);
        strategic_marker(in, pass, index, material, palette);
    }
}

/// The glow one model wears (present::scene::MeshGlow), as the faces that show
/// it. They are listed at once when the model's own are, since only the
/// nearest of them may cover what is behind it.
class WornGlow {
  public:

    /// Finds the glow's colours, packed with the frame's effects.
    ///
    /// @param in the frame
    /// @param[in,out] pass the models pass
    /// @param glow the glow, with a pattern
    /// @param place the model's place, x, height and z
    /// @param brightness how bright the map is there
    WornGlow(
        const Inputs& in,
        Pass& pass,
        const present::scene::MeshGlow& glow,
        std::array<float, 3> place,
        float brightness
    )
        : scene_(pass.scene), pattern_(*glow.pattern),
          palette_(colours_of(pass.scene, present::PictureUse::unit, glow.colour_set).palette),
          place_(place), brightness_(brightness),
          strength_(present::blend_strength(glow.opacity, in.blend_steps)),
          toward_(standing_axes(in.view_direction).toward) {
        const auto& p = in.clip_projection;
        const float scale = std::hypot(p[0], p[1], p[2]);
        if (in.clip_width > 0 && in.clip_height > 0 && std::isfinite(scale) && scale > 0) {
            across_ = {p[0] / scale, p[1] / scale, p[2] / scale, float(glow.origin.x)};
            down_ = {p[4] / scale, p[5] / scale, p[6] / scale, float(glow.origin.y)};
        } else {
            across_ = {1, 0, 0, float(glow.origin.x)};
            down_ = {0, -height_lift, 1, float(glow.origin.y)};
        }
        const auto& glows = pass.scene.passes.glow_materials;
        const auto found = glows.find({glow.pattern, glow.colour_set});
        if (found != glows.end() && found->second.rectangle) {
            colours_ = *found->second.rectangle;
            pass.list.used.push_back(
                {found->second.digest, pattern_.width, pattern_.height, MaterialUseKind::effect}
            );
        } else {
            colours_ = material(
                pass,
                palette_,
                pattern_.width,
                pattern_.height,
                pattern_.pixels,
                pattern_.coverage,
                pattern_.transparency_index,
                Fog::seen,
                false,
                FlashStrength::full,
                false,
                bench_timers::MaterialKind::effect
            );
            // The frame's own rows may hold it in the frame that asks again.
            pass.list.used.back().kind = MaterialUseKind::effect;
        }
    }

    /// Lays the glow over a face, a little nearer the camera than the face.
    ///
    /// @param face the face's corners
    /// @param mask where each lies in the atlas on a white picture of the parts
    ///     the face covers; none for a face without holes
    void wear(std::span<const Vertex> face, std::span<const std::array<float, 2>> mask) {
        constexpr float over_face = 0.25F;
        // How much of the pattern a piece of a face with holes shows as one
        // blend of its corners' colours, in the pattern's pixels.
        constexpr float cell = 16;
        if (strength_ <= 0)
            return;
        std::vector<Vertex> corners;
        corners.reserve(face.size());
        for (std::size_t index = 0; index < face.size(); ++index) {
            auto& corner = corners.emplace_back();
            corner.x = face[index].x + toward_[0] * over_face;
            corner.height = face[index].height + toward_[1] * over_face;
            corner.z = face[index].z + toward_[2] * over_face;
            corner.brightness = brightness_;
            if (!mask.empty()) {
                corner.u = mask[index][0];
                corner.v = mask[index][1];
            }
        }
        const auto across = [this](const Vertex& corner) { return along(across_, corner); };
        const auto down = [this](const Vertex& corner) { return along(down_, corner); };
        const float width = mask.empty() ? float(pattern_.width) : cell;
        const float height = mask.empty() ? float(pattern_.height) : cell;
        cut_in_bands(corners, width, across, [&](float left, std::span<const Vertex> strip) {
            cut_in_bands(strip, height, down, [&](float top, std::span<const Vertex> part) {
                std::vector<Vertex> shown(part.begin(), part.end());
                for (auto& corner : shown) {
                    if (mask.empty())
                        lay(corner, across(corner) - left, down(corner) - top);
                    else
                        colour(corner, across(corner), down(corner));
                }
                for (std::size_t corner = 2; corner < shown.size(); ++corner)
                    faces_.insert(faces_.end(), {shown[0], shown[corner - 1], shown[corner]});
            });
        });
    }

    /// Hands the glow's faces on, first to keep their depth and then to show,
    /// so that of those one behind another only the nearest is seen, once.
    ///
    /// @param draw takes a triangle
    template <class Draw>
    void list(const Draw& draw) {
        for (const float opacity : {renderer_live_gpu::depth_only_opacity, strength_}) {
            for (auto& corner : faces_)
                corner.opacity = opacity;
            for (std::size_t first = 0; first < faces_.size(); first += 3)
                draw(std::span<const Vertex>(faces_).subspan(first, 3));
        }
    }

  private:

    /// How far a place moves over the pattern for each map pixel along x,
    /// height and z, and where the model's own place lies.
    using Axis = std::array<float, 4>;

    [[nodiscard]] float along(const Axis& axis, const Vertex& corner) const noexcept {
        return axis[0] * (corner.x - place_[0]) + axis[1] * (corner.height - place_[1]) +
               axis[2] * (corner.z - place_[2]) + axis[3];
    }

    /// Cuts a face into bands of one width across an axis of the pattern.
    /// @param emit takes where a band begins and the face's part in it
    template <class Along, class Emit>
    static void
    cut_in_bands(std::span<const Vertex> face, float width, const Along& along, const Emit& emit) {
        if (face.size() < 3)
            return;
        const auto [low, high] = std::ranges::minmax(face | std::views::transform(along));
        if (!std::isfinite(low) || !std::isfinite(high))
            return;
        const float first = std::floor(low / width);
        const auto bands =
            static_cast<std::size_t>(std::max(1.0F, std::ceil(high / width) - first));
        if (bands == 1) {
            emit(first * width, face);
            return;
        }
        for (std::size_t band = 0; band < bands; ++band) {
            const float start = (first + static_cast<float>(band)) * width;
            const auto after = cut_face(face, start, true, along);
            const auto part = cut_face(after, start + width, false, along);
            if (part.size() >= 3)
                emit(start, std::span<const Vertex>(part));
        }
    }

    /// Lays a corner on the pattern.
    void lay(Vertex& corner, float x, float y) const {
        const float texels_across = float(colours_.width) / pattern_.width;
        const float texels_down = float(colours_.height) / pattern_.height;
        corner.u =
            (colours_.x + scenery_texel(x * texels_across, colours_.width)) / scene_.texture_width;
        corner.v =
            (colours_.y + scenery_texel(y * texels_down, colours_.height)) / scene_.texture_height;
    }

    /// Gives a corner the colour of the pattern where it lies.
    void colour(Vertex& corner, float x, float y) const {
        const auto within = [](float at, uint32_t size) {
            const float turns = std::floor(at / size);
            return std::min(static_cast<std::size_t>(at - turns * size), std::size_t{size - 1});
        };
        const std::size_t pixel =
            within(y, pattern_.height) * pattern_.width + within(x, pattern_.width);
        const auto* entry = &palette_[pattern_.pixels[pixel] * std::size_t{palette_entry_bytes}];
        constexpr float full = 255;
        corner.red = entry[0] / full;
        corner.green = entry[1] / full;
        corner.blue = entry[2] / full;
    }

    const Scene& scene_;
    const formats::gaf::RenderedFrame& pattern_;
    const PaletteBytes& palette_;
    std::array<float, 3> place_;
    float brightness_;
    float strength_;
    std::array<float, 3> toward_;
    Axis across_{};
    Axis down_{};
    AtlasRect colours_{};
    std::vector<Vertex> faces_{};
};

/// Finds the kept body of each standing lit model the frame draws, before
/// the scene's passes run, so that each is touched by its own draw alone.
/// One that moved, turned or changed its look starts again, and is kept once
/// it has stood for a frame. Those no longer drawn are let go.
///
/// @param in the frame
/// @param[in,out] scene the bodies (Scene::kept_bodies, Scene::kept_draws)
void find_kept_bodies(const Inputs& in, Scene& scene) {
    const auto& meshes = in.frame->meshes;
    scene.kept_draws.assign(meshes.size(), nullptr);
    const uint64_t frame = ++scene.kept_body_frame;
    std::size_t held = 0;
    for (const auto& [key, body] : scene.kept_bodies)
        held += body.vertices.size();
    const auto& policy = in.policy;
    uint64_t look = mix_word(hash_start, scene.texture_width);
    look = mix_word(look, scene.texture_height);
    for (const float value : policy.light)
        look = mix_word(look, std::bit_cast<uint32_t>(value));
    look = mix_word(look, std::bit_cast<uint32_t>(policy.light_scale));
    look = mix_word(look, static_cast<uint64_t>(policy.shading));
    look = mix_word(look, static_cast<uint32_t>(policy.ambient));
    look = mix_word(look, static_cast<uint32_t>(policy.zero_row));
    look = mix_word(look, uint64_t{policy.texture_key} << 8U | policy.image_key);
    look = mix_word(look, policy.textured_triangles);
    look = mix_word(look, in.pack_faces_by_profile);
    for (std::size_t index = 0; index < meshes.size(); ++index) {
        const auto& mesh = meshes[index];
        // What the camera, the build, the water or a glow changes is not kept.
        if (!mesh.drawn || mesh.model == nullptr || mesh.model->owner.expired() || !mesh.lit ||
            !(mesh.structure || mesh.scenery) || mesh.to_build != 0 || mesh.build || mesh.glow ||
            mesh.cover != nullptr || mesh.silhouette || mesh.opacity || mesh.translucent)
            continue;
        const auto& colours = colours_of(scene, present::PictureUse::unit, mesh.colour_set);
        uint64_t key = mix_word(hash_start, reinterpret_cast<uintptr_t>(mesh.model));
        key = mix_word(key, mesh.id);
        key = mix_word(key, static_cast<uint32_t>(mesh.position.x));
        key = mix_word(key, static_cast<uint32_t>(mesh.position.y));
        key = mix_word(key, static_cast<uint32_t>(mesh.position.z));
        auto& body = scene.kept_bodies[key];
        if (body.frame == frame)
            continue;
        uint64_t own_look = mix_word(look, colours.shade_source);
        own_look = mix_word(own_look, colours.digest);
        own_look = mix_word(
            own_look,
            uint64_t{mesh.layered} | uint64_t{mesh.image.deep} << 1U |
                uint64_t{mesh.image.held} << 2U | uint64_t{mesh.still} << 3U |
                uint64_t{mesh.piece_still} << 4U | uint64_t{mesh.team} << 8U
        );
        const auto pieces = present::scene::pieces_of(*in.frame, mesh);
        bool same = !body.stale && body.model == mesh.model &&
                    !body.owner.owner_before(mesh.model->owner) &&
                    !mesh.model->owner.owner_before(body.owner) && body.look == own_look &&
                    body.position.x == mesh.position.x && body.position.y == mesh.position.y &&
                    body.position.z == mesh.position.z && body.pieces.size() == pieces.size();
        std::size_t at = 0;
        for (std::size_t piece = 0; same && piece < pieces.size(); ++piece) {
            const auto& points = pieces[piece].points;
            same = body.pieces[piece] ==
                       KeptBody::Piece{
                           pieces[piece].object,
                           pieces[piece].flags,
                           static_cast<uint32_t>(points.size())
                       } &&
                   std::ranges::equal(
                       points,
                       std::span(body.points).subspan(at, points.size()),
                       [](const auto& a, const auto& b) {
                           return a.x == b.x && a.y == b.y && a.z == b.z;
                       }
                   );
            at += points.size();
        }
        if (!same) {
            held -= body.vertices.size();
            body.model = mesh.model;
            body.owner = mesh.model->owner;
            body.look = own_look;
            body.position = mesh.position;
            body.pieces.clear();
            body.points.clear();
            for (const auto& piece : pieces) {
                body.pieces.push_back(
                    {piece.object, piece.flags, static_cast<uint32_t>(piece.points.size())}
                );
                body.points.insert(body.points.end(), piece.points.begin(), piece.points.end());
            }
            body.faces.clear();
            body.rows.clear();
            body.vertices.clear();
            body.faces_listed = 0;
            body.stale = false;
        }
        body.stands = same;
        body.records = held < kept_body_vertex_limit;
        body.frame = frame;
        scene.kept_draws[index] = body.stands ? &body : nullptr;
    }
    std::erase_if(scene.kept_bodies, [&](const auto& kept) { return kept.second.frame != frame; });
    if (!in.models_on_card)
        return;
    // The faces cut since join the vertices the card keeps.
    const auto unlist = [](KeptBody& body) {
        body.faces_listed = 0;
        for (auto& face : body.faces)
            face.listed = renderer_live_gpu::CheckedVertices::sent;
    };
    std::size_t added = 0;
    for (const auto& [key, body] : scene.kept_bodies)
        added += body.vertices.size() - body.faces_listed;
    if (scene.kept_vertices_revision == 0 ||
        scene.kept_vertices.size() + added > kept_body_vertex_limit / 2 * 3) {
        for (auto& [key, body] : scene.kept_bodies)
            unlist(body);
        scene.kept_vertices.clear();
        scene.kept_vertices_revision = new_ground_revision();
    }
    for (auto& [key, body] : scene.kept_bodies) {
        if (body.faces_listed == body.vertices.size())
            continue;
        for (auto& face : body.faces) {
            if (!face.cut || face.listed != renderer_live_gpu::CheckedVertices::sent)
                continue;
            const auto from =
                std::span(body.vertices).subspan(face.first_vertex, face.vertex_count);
            face.listed = scene.kept_vertices.size();
            scene.kept_vertices.insert(scene.kept_vertices.end(), from.begin(), from.end());
        }
        body.faces_listed = body.vertices.size();
    }
}

/// Lists the animated model geometry, including owned GPU root recipes.
///
/// @param in the frame
/// @param[in,out] pass the models pass
/// @param first the first draw, models followed by strategic unit markers
/// @param last the draw after the last
void models(const Inputs& in, Pass& pass, std::size_t first, std::size_t last) {
    auto& list = pass.list;
    std::size_t reflection_budget = reflection_vertex_allowance;

    // A lit texture's rows: each frame's digest without its palette, taken
    // once, and the material of each row a face reads, by the frame and
    // whether its image key is clear.
    struct ShadedFrame {
        std::optional<uint64_t> content;
        std::array<std::optional<AtlasRect>, renderer_model_shading::shade_rows> rows;
    };

    // A lit face whose rows cannot be read through the table is drawn as
    // before the rows: its row a multiplier, over a bright palette where its
    // brightest corner is a bright row.
    struct SetMaterials {
        ModelMaterials found;
        std::array<std::unordered_map<const FacePicture*, ShadedFrame>, 2> shaded_frames{};
        std::unordered_map<const FacePicture*, AtlasRect> bright_textures{};
        /// Textures filled with one index, by that index (MeshDraw::silhouette).
        std::map<std::pair<const FacePicture*, uint8_t>, std::optional<AtlasRect>> solid_textures{};
        std::optional<PaletteBytes> bright_palette{};
    };

    // What each set of colours has found, and the drawn model's.
    std::map<uint8_t, SetMaterials> sets;
    SetMaterials* set = nullptr;
    PaletteBytes white_palette{};
    white_palette[0] = white_palette[1] = white_palette[2] = 255;
    std::optional<AtlasRect> white_material;
    std::vector<present::gpu_world::VertexNormal> normals;
    const bool light_ready =
        std::isfinite(in.policy.light_scale) && in.policy.light_scale > 0 &&
        std::all_of(
            in.policy.light.begin(),
            in.policy.light.end(),
            [](float value) { return std::isfinite(value); }
        ) &&
        std::any_of(in.policy.light.begin(), in.policy.light.end(), [](float value) {
            return value != 0;
        });

    struct ShadeCorner {
        Vertex vertex;
        float row{};
    };

    // Each row keeps the original indices and coverage; only its palette
    // changes. The scene keeps the rows' palettes and their digests, so a
    // row's material is found by the frame's digest, taken once, and the
    // row's palette's.
    const auto shaded_texture = [&](const FacePicture& frame, uint8_t row, bool keyed) {
        const auto& colours = set->found.colours;
        auto& entry = set->shaded_frames[keyed ? 1 : 0][&frame];
        auto& rect = entry.rows[row];
        if (rect)
            return *rect;
        const auto pixels = picture_indices(frame);
        const auto width = static_cast<uint32_t>(frame.width);
        const auto height = static_cast<uint32_t>(frame.height);
        const int32_t transparent = keyed ? int32_t{in.policy.image_key} : -1;
        auto& scene = pass.scene;
        if (keyed && textures_have_key(in.policy)) {
            const auto shade =
                std::span<const uint8_t>(colours.shade)
                    .subspan(std::size_t{row} * OA_PALETTE_COLORS, OA_PALETTE_COLORS);
            std::vector<uint8_t> coverage;
            texture_coverage(in.policy, pixels, shade, coverage);
            rect = material(
                pass, colours.shade_palettes[row], width, height, pixels, coverage, -1, Fog::seen
            );
            return *rect;
        }
        if (!entry.content)
            entry.content = material_content_digest(
                width, height, pixels, {}, transparent, Fog::seen, false, FlashStrength::full, false
            );
        const uint64_t digest = mix_word(*entry.content, colours.shade_digests[row]);
        if (const auto found = scene.materials.find(digest); found != scene.materials.end()) {
            pass.list.used.push_back({digest, width, height, MaterialUseKind::palette});
            rect = found->second;
        } else
            rect = material(
                pass, colours.shade_palettes[row], width, height, pixels, {}, transparent, Fog::seen
            );
        return *rect;
    };
    // A texture's covered texels, all in one colour of the set's palette.
    const auto silhouette_texture = [&](const FacePicture& frame, uint8_t solid) {
        auto& rect = set->solid_textures[{&frame, solid}];
        if (rect)
            return *rect;
        const auto indices = picture_indices(frame);
        std::vector<uint8_t> coverage;
        if (textures_have_key(in.policy))
            texture_coverage(in.policy, indices, {}, coverage);
        const std::vector<uint8_t> filled(indices.size(), solid);
        rect = material(
            pass,
            set->found.colours.palette,
            static_cast<uint32_t>(frame.width),
            static_cast<uint32_t>(frame.height),
            filled,
            coverage,
            -1,
            Fog::seen
        );
        return *rect;
    };
    // The parts of a texture a glow covers, in white; none for a texture
    // without holes, which it covers whole. A lit texture's holes are those of
    // its row, since the shade makes holes and fills them.
    std::map<std::tuple<const FacePicture*, uint8_t, int32_t>, std::optional<AtlasRect>> glow_masks;
    const auto glow_mask = [&](const FacePicture* frame,
                               uint8_t colour_set,
                               std::optional<int32_t> row) -> const AtlasRect* {
        if (frame == nullptr || frame->indices == nullptr)
            return nullptr;
        const auto [found, first] = glow_masks.try_emplace({frame, colour_set, row.value_or(-1)});
        auto& rect = found->second;
        if (first) {
            std::vector<uint8_t> coverage;
            const auto shade =
                row ? std::span<const uint8_t>(set->found.colours.shade)
                          .subspan(
                              static_cast<std::size_t>(*row) * OA_PALETTE_COLORS, OA_PALETTE_COLORS
                          )
                    : std::span<const uint8_t>{};
            texture_coverage(in.policy, picture_indices(*frame), shade, coverage);
            if (std::ranges::find(coverage, uint8_t{0}) != coverage.end())
                rect = material(
                    pass,
                    white_palette,
                    static_cast<uint32_t>(frame->width),
                    static_cast<uint32_t>(frame->height),
                    std::vector<uint8_t>(coverage.size()),
                    coverage,
                    -1,
                    Fog::seen
                );
        }
        return rect ? &*rect : nullptr;
    };
    std::vector<std::array<float, 2>> mask_places;
    // Cuts a face's fan into the bands of its corners' rows, each handed
    // on with its row. The bands of faces that share an edge meet on it
    // at the same points (renderer_model_shading). The bands are built in
    // the pass's own scratch, kept from face to face.
    std::vector<ShadeCorner> band_scratch(renderer_model_shading::maximum_band_corners);
    std::vector<Vertex> band_vertices;
    const auto band_surface =
        [&](std::span<const Vertex> corners, std::span<const int32_t> rows, auto&& on_band) {
            for (std::size_t corner = 1; corner + 1 < corners.size(); ++corner) {
                const std::array triangle{
                    ShadeCorner{corners[0], float(rows[0])},
                    ShadeCorner{corners[corner], float(rows[corner])},
                    ShadeCorner{corners[corner + 1], float(rows[corner + 1])}
                };
                const auto emit_band = [&](uint8_t row, std::span<const ShadeCorner> band) {
                    band_vertices.clear();
                    for (const auto& corner : band)
                        band_vertices.push_back(corner.vertex);
                    on_band(row, std::span<Vertex>(band_vertices));
                };
                // The caller checked the rows (valid_rows): the bands refuse
                // none. Should they, the triangle is still drawn, whole, at
                // its first corner's row.
                if (!renderer_model_shading::for_shade_bands<ShadeCorner>(
                        triangle,
                        [](const ShadeCorner& vertex) { return vertex.row; },
                        band_edge<ShadeCorner>,
                        emit_band,
                        std::span<ShadeCorner>(band_scratch)
                    ))
                    emit_band(
                        static_cast<uint8_t>(
                            std::clamp(rows[0], 0, renderer_model_shading::shade_rows - 1)
                        ),
                        triangle
                    );
            }
        };
    // The rows the last face was cut into, for a body that keeps it.
    std::vector<KeptBody::Row> cut_rows;
    // A textured face: each band drawn from its row's material.
    const auto shade_surface = [&](std::span<const Vertex> corners,
                                   const FacePicture& frame,
                                   const AtlasRect& source,
                                   std::span<const int32_t> rows,
                                   bool keyed,
                                   auto emit) {
        // The face's rows' materials, each found once for the face.
        cut_rows.clear();
        std::array<std::optional<AtlasRect>, renderer_model_shading::shade_rows> targets{};
        band_surface(corners, rows, [&](uint8_t row, std::span<Vertex> band) {
            auto& found = targets[row];
            if (!found)
                cut_rows.push_back({row, *(found = shaded_texture(frame, row, keyed))});
            const AtlasRect target = *found;
            for (auto& vertex : band) {
                vertex.u += (float(target.x) - source.x) / pass.scene.texture_width;
                vertex.v += (float(target.y) - source.y) / pass.scene.texture_height;
            }
            emit(std::span<const Vertex>(band));
        });
    };
    // A colour face of a lit piece, cut along the same lines as its textured
    // neighbours, its corners' colours carried along: the edges they share
    // then meet at the same points, with no pinhole where one face's cut
    // would land a rounding off the other's edge.
    const auto split_surface =
        [&](std::span<const Vertex> corners, std::span<const int32_t> rows, auto emit) {
            band_surface(corners, rows, [&](uint8_t, std::span<Vertex> band) {
                emit(std::span<const Vertex>(band));
            });
        };
    // Whether every corner's row is one of the table's.
    const auto valid_rows = [](std::span<const int32_t> rows) {
        return std::all_of(rows.begin(), rows.end(), [](int32_t row) {
            return renderer_model_shading::valid_shade_row(static_cast<float>(row));
        });
    };
    // By owner: under ui.team-coloured-nanolathe each has a colour of its own.
    std::array<std::optional<AtlasRect>, OA_PLAYER_COUNT> frame_materials;
    // Made for the first sweeping build preview drawn, and none without one.
    std::optional<PreviewMaterials> preview_materials;
    const auto& projection = in.clip_projection;
    const bool screen_bounds = in.clip_width > 0 && in.clip_height > 0 &&
                               std::all_of(projection.begin(), projection.end(), [](float value) {
                                   return std::isfinite(value);
                               });
    // The nanolathe particles that light units' vertices: the emissive ones
    // in sight among an even sample of at most 16 of the frame's particles,
    // the same for every vertex, in map pixels.
    constexpr std::size_t light_samples = 16;
    constexpr float light_radius = 32.0F;
    constexpr GlowTint green{0.12F, 1.0F, 0.25F};
    std::vector<std::array<float, 3>> nanolathe_lights;
    std::vector<GlowTint> nanolathe_tints;
    if (in.nanolathe_lighting) {
        const auto& particles = in.frame->spatial_particles;
        const auto stride = std::max<std::size_t>(1, particles.size() / light_samples);
        for (std::size_t sample = 0, count = 0; sample < particles.size() && count < light_samples;
             sample += stride, ++count) {
            const auto& particle = particles[sample];
            if (!particle.emissive ||
                fog_at(
                    in.sight,
                    particle.position.x / 65536,
                    static_cast<int32_t>(
                        (particle.position.z - particle.position.y * 0.5F) / fixed_scale
                    )
                ) != Fog::seen)
                continue;
            nanolathe_lights.push_back(
                {particle.position.x / fixed_scale,
                 particle.position.y / fixed_scale,
                 particle.position.z / fixed_scale}
            );
            nanolathe_tints.push_back(in.team_glow != nullptr ? glow_tint(particle.color) : green);
        }
    }
    uint32_t faces_copied = 0;
    uint32_t faces_cut = 0;
    for (std::size_t draw_index = first; draw_index < last; ++draw_index) {
        // A nondrawn model changes only the retry snapshot. Keep the final
        // snapshot of this range; the next actual draw replaces earlier ones.
        if (in.body_lod_enabled && draw_index < in.frame->meshes.size() &&
            !in.frame->meshes[draw_index].drawn) {
            if (draw_index == last - 1)
                begin_draw(pass, draw_index);
            continue;
        }
        begin_draw(pass, draw_index);
        if (draw_index >= in.frame->meshes.size()) {
            strategic_marker(
                in, pass, draw_index - in.frame->meshes.size(), white_material, white_palette
            );
            continue;
        }
        const auto drawn = facing_camera(in, drawn_at(in, draw_index));
        const auto& mesh = drawn.mesh;
        const std::size_t first_vertex = list.vertices.size();
        if (!mesh.drawn || mesh.model == nullptr)
            continue;
        const uint16_t id = picked_id(mesh);
        const auto& colours = colours_of(pass.scene, present::PictureUse::unit, mesh.colour_set);
        auto held = sets.find(mesh.colour_set);
        if (held == sets.end())
            held = sets.emplace(mesh.colour_set, SetMaterials{{colours}}).first;
        set = &held->second;
        auto& materials = set->found;
        const bool shade_ready = light_ready && !colours.shade.empty();
        const auto* detail = draw_index < pass.scene.unit_detail.size()
                                 ? &pass.scene.unit_detail[draw_index]
                                 : nullptr;
        UnitEmission emitted(pass, id, detail && detail->marker, detail && detail->budget_marker);
        if (detail && detail->marker) {
            unit_marker(
                in,
                pass,
                pass.scene.unit_detail[draw_index],
                id,
                mesh.owner,
                white_material,
                white_palette
            );
            continue;
        }
        // Its type on the card, and the shadow the card casts from it, on
        // screen or not.
        const auto& draw_types = pass.scene.card_types.draw_types;
        int32_t card_type_index =
            in.models_on_card && draw_index < draw_types.size() ? draw_types[draw_index] : -1;
        uint64_t body_piece_mask = std::numeric_limits<uint64_t>::max();
        if (detail && detail->body_lod != 0) {
            const auto& choices = detail->body_lod == 1
                                      ? pass.scene.card_types.body_draw_types_low
                                      : pass.scene.card_types.body_draw_types_medium;
            if (draw_index < choices.size() && choices[draw_index] >= 0) {
                card_type_index = choices[draw_index];
                body_piece_mask = detail->body_lod == 1 ? detail->body_piece_mask
                                                        : detail->body_medium_piece_mask;
            }
        }
        // Its type on the card has not turned with it.
        if (!drawn.turned.empty())
            card_type_index = -1;
        if (card_type_index >= 0) {
            const auto shadow = shadow_of_draw(in, drawn);
            const bool outside = draw_index < pass.scene.unit_detail.size() &&
                                 pass.scene.unit_detail[draw_index].shadow_outside;
            if (!outside && shadow_on_card(in, pass.scene, draw_index, shadow))
                cast_on_card(
                    in,
                    pass,
                    draw_index,
                    drawn,
                    shadow,
                    static_cast<uint32_t>(card_type_index),
                    body_piece_mask
                );
        }
        // Detail planning already enclosed every posed vertex with the same
        // surface margin. Its retained ground cast above is independent of
        // that proof, so an offscreen caster needs no second full point scan.
        // That proof leaves out the pieces that show a glow alone.
        if (detail && detail->surface_outside && !mesh.glow)
            continue;
        // A cloaked unit, or every unit under the debug overlay, is blended
        // at half its opacity, as the classic view blends its picture.
        constexpr float translucent_opacity = 0.5F;
        const bool translucent = in.translucent_units || (mesh.translucent && !mesh.opacity);
        // A unit a graphics pack's shader draws is held back with the
        // translucent ones and drawn from its vertices, never on the card.
        const auto shading = in.unit_shading != nullptr && id != 0
                                 ? in.unit_shading->choose(
                                       pack_unit_state(mesh),
                                       in.owner_colors[mesh.owner % in.owner_colors.size()],
                                       in.tick
                                   )
                                 : std::nullopt;
        const bool held_back = translucent || shading.has_value() || mesh.opacity.has_value();
        const auto& position = mesh.position;
        const float x = position.x / fixed_scale;
        const float h = position.y / fixed_scale;
        const float z = position.z / fixed_scale;
        const auto fog =
            fog_at(in.sight, static_cast<int32_t>(x), static_cast<int32_t>(z - h * height_lift));
        if (fog == Fog::black)
            continue;
        if (drawn.prefix) {
            if (card_type_index < 0)
                throw std::runtime_error("Root prefix draw needs its retained GPU type");
            const auto proxy =
                root_prefix_view_bounds(in, in.planned[draw_index], *drawn.prefix, body_piece_mask);
            if (!proxy)
                throw std::runtime_error("Root prefix draw has no finite piece bounds");
            constexpr float proxy_margin = 1;
            if (proxy->picture[2] + proxy_margin < 0 ||
                proxy->picture[0] - proxy_margin > in.clip_width ||
                proxy->picture[3] + proxy_margin < 0 ||
                proxy->picture[1] - proxy_margin > in.clip_height)
                continue;
            const float brightness = brightness_at(in, x, z - h * height_lift);
            if (!draw_on_card(
                    in,
                    pass,
                    materials,
                    draw_index,
                    drawn,
                    static_cast<uint32_t>(card_type_index),
                    {x, h, z},
                    brightness,
                    true,
                    {},
                    body_piece_mask
                ))
                throw std::runtime_error("Root prefix draw exceeds its bounded GPU packet");
            ++list.drawn;
            continue;
        }
        const bool reflects = !mesh.on_map && mesh.floats && !mesh.flies && !mesh.hovers &&
                              water_depth(in, x, z) > 1 && mesh.to_build == 0 &&
                              in.water.reflections > 0 && in.water.detail > 0 &&
                              reflection_budget >= 6;
        // Bound the actual animated geometry in the same screen space as the GPU.
        // Without a projection the painted crop only guarantees heights 0..255.
        constexpr float nanoframe_margin = 1;
        const float margin_x =
            screen_bounds ? nanoframe_margin * (std::abs(projection[0]) + std::abs(projection[1]) +
                                                std::abs(projection[2]))
                          : nanoframe_margin;
        const float margin_y =
            screen_bounds ? nanoframe_margin * (std::abs(projection[4]) + std::abs(projection[5]) +
                                                std::abs(projection[6]))
                          : nanoframe_margin;
        const float left = screen_bounds ? 0.0F : static_cast<float>(in.left);
        const float top = screen_bounds ? 0.0F : static_cast<float>(in.top);
        const float right = screen_bounds ? float(in.clip_width) : in.right;
        const float bottom = screen_bounds ? float(in.clip_height) : in.bottom;
        float min_x = std::numeric_limits<float>::infinity();
        float min_y = min_x, max_x = -min_x, max_y = -min_x;
        bool bounded = true;
        const uint8_t shown_pieces =
            present::scene::piece_visible | (mesh.glow ? present::scene::piece_glows : 0);
        for (const auto& piece : drawn.pieces) {
            if ((piece.flags & shown_pieces) == 0)
                continue;
            for (const auto& point : piece.points) {
                const float height = h + point.y / fixed_scale;
                constexpr float maximum_ground_height = 255;
                if (!screen_bounds && (height < 0 || height > maximum_ground_height)) {
                    bounded = false;
                    break;
                }
                const float world_x = x + point.x / fixed_scale;
                const float world_z = z - point.z / fixed_scale;
                const float bound_x = screen_bounds
                                          ? projection[0] * world_x + projection[1] * height +
                                                projection[2] * world_z + projection[3]
                                          : world_x;
                const float bound_y = screen_bounds
                                          ? projection[4] * world_x + projection[5] * height +
                                                projection[6] * world_z + projection[7]
                                          : world_z - height * height_lift;
                if (!std::isfinite(bound_x) || !std::isfinite(bound_y)) {
                    bounded = false;
                    break;
                }
                min_x = std::min(min_x, bound_x);
                max_x = std::max(max_x, bound_x);
                min_y = std::min(min_y, bound_y);
                max_y = std::max(max_y, bound_y);
                // Further vertices only widen these extrema. Once their prefix
                // cannot be rejected on any side, the complete box cannot be
                // rejected either; later nonfinite points also keep the draw.
                if (screen_bounds && max_x + margin_x >= left && min_x - margin_x <= right &&
                    max_y + margin_y >= top && min_y - margin_y <= bottom) {
                    bounded = false;
                    break;
                }
                // A hull outside the viewport can still cast an on-screen reflection.
                if (reflects && height >= sea_level(in)) {
                    const float mirrored_height = 2 * sea_level(in) - height;
                    const float reflected_x =
                        screen_bounds ? projection[0] * world_x + projection[1] * mirrored_height +
                                            projection[2] * world_z + projection[3]
                                      : world_x;
                    const float reflected_y =
                        screen_bounds ? projection[4] * world_x + projection[5] * mirrored_height +
                                            projection[6] * world_z + projection[7]
                                      : world_z - mirrored_height * height_lift;
                    min_x = std::min(min_x, reflected_x);
                    max_x = std::max(max_x, reflected_x);
                    min_y = std::min(min_y, reflected_y);
                    max_y = std::max(max_y, reflected_y);
                }
            }
            if (!bounded)
                break;
        }
        if (bounded && (max_x + margin_x < left || min_x - margin_x > right ||
                        max_y + margin_y < top || min_y - margin_y > bottom))
            continue;
        const float brightness = brightness_at(in, x, z - h * height_lift);
        // How much of it still shows as a frame about its faces; a game that
        // builds its models otherwise names no bands.
        const float remaining = mesh.build ? std::clamp(mesh.to_build, 0.0F, 1.0F) : 0.0F;
        // The card draws a model whose vertices would all be drawn whole,
        // unlit by its build and unshaded, from its type's model.
        if (in.models_on_card && !held_back && !reflects && remaining == 0 && !mesh.glow) {
            const bool image = uses_model_image(drawn);
            const bool shaded = shade_ready && image && mesh.lit;
            const bool recoloured = mesh.cover != nullptr || mesh.silhouette;
            if (!shaded && !recoloured && card_type_index >= 0 &&
                draw_on_card(
                    in,
                    pass,
                    materials,
                    draw_index,
                    drawn,
                    static_cast<uint32_t>(card_type_index),
                    {x, h, z},
                    brightness,
                    image,
                    nanolathe_lights,
                    body_piece_mask
                )) {
                ++list.drawn;
                continue;
            }
        }
        const std::array reflected_view{
            in.view_direction[0], -in.view_direction[1], in.view_direction[2]
        };
        std::vector<Vertex> reflected_faces;
        // What stands on the map and was made to be seen from the south alone
        // has no walls to the north: the insides of the others show there.
        const bool open_behind = in.profile != nullptr && in.profile->models_open_behind &&
                                 (mesh.structure || mesh.scenery) && !mesh.model->from_pack;
        const auto away = standing_axes(in.view_direction).toward;
        // When the game darkens what stands on the ground with it, a building
        // can straddle the edge of the explored area. Its place alone cannot
        // tell how much of its entrance shows.
        const bool ground_fog = mesh.structure && in.sight.mapping &&
                                in.fog.explored == present::ExploredLook::darkened;

        // Cut in the painted map's coordinates. Even a wall whose corners
        // are all in sight can span a whole unexplored cell.
        struct FogCorner {
            Vertex vertex;
            std::array<float, 2> place;
        };

        using FogTriangle = std::array<FogCorner, 3>;
        // A triangle cut by another triangle has at most six corners,
        // one cut by a fog rectangle at most seven.
        constexpr std::size_t capacity = 7;
        using Fragment = std::array<FogCorner, capacity>;
        const auto split_at = [&](std::span<const FogCorner> part,
                                  auto distance,
                                  Fragment& before,
                                  Fragment& after,
                                  auto snap) {
            std::size_t left = 0, right = 0;
            auto previous = part.back();
            float last = distance(previous.place);
            for (const auto& point : part) {
                const float next = distance(point.place);
                if ((last < 0 && next > 0) || (last > 0 && next < 0)) {
                    const auto& from = last < 0 ? previous : point;
                    const auto& to = last < 0 ? point : previous;
                    const auto [low, high] = std::minmax(last, next);
                    const float t = low / (low - high);
                    FogCorner cut{
                        band_edge(ShadeCorner{from.vertex}, ShadeCorner{to.vertex}, t).vertex,
                        {std::lerp(from.place[0], to.place[0], t),
                         std::lerp(from.place[1], to.place[1], t)}
                    };
                    snap(cut.place);
                    before[left++] = after[right++] = cut;
                }
                if (next <= 0)
                    before[left++] = point;
                if (next >= 0)
                    after[right++] = point;
                previous = point;
                last = next;
            }
            return std::pair{left, right};
        };
        const auto draw_piece = [&](auto& self, std::span<const FogCorner> part) -> void {
            // Keep a sample in the middle of an isolated visible cell.
            constexpr float edge = present::world_renderer::fog_cell_pixels / 2;
            for (std::size_t axis = 0; axis < 2; ++axis) {
                const auto at = [axis](const FogCorner& corner) { return corner.place[axis]; };
                const auto [low, high] = std::ranges::minmax_element(part, {}, at);
                const float first = std::floor(at(*low) / edge);
                const float last = std::ceil(at(*high) / edge);
                if (last - first <= 1)
                    continue;
                const float line = std::floor((first + last) / 2) * edge;
                Fragment before, after;
                const auto [left, right] = split_at(
                    part,
                    [&](auto place) { return place[axis] - line; },
                    before,
                    after,
                    [&](auto& place) { place[axis] = line; }
                );
                self(self, std::span(before).first(left));
                self(self, std::span(after).first(right));
                return;
            }
            std::array<Vertex, capacity> vertices;
            bool known = false;
            for (std::size_t i = 0; i < part.size(); ++i) {
                auto& point = vertices[i] = part[i].vertex;
                const auto [column, row] = part[i].place;
                const float light = brightness_at(in.sight, column, row, 1);
                known = known || light > 0;
                point.brightness *= light;
                point.emission_r *= light;
                point.emission_g *= light;
                point.emission_b *= light;
            }
            if (known)
                polygon(pass, std::span(vertices).first(part.size()));
        };
        // Use the point where each sight line crosses height zero as
        // its coordinates. At height y it moves by y times the slope.
        const float dx = away[1] > 0 ? away[0] / away[1] : 0;
        const float dz = away[1] > 0 ? away[2] / away[1] : height_lift;
        const bool straight = dx == 0 && dz == height_lift;
        const auto project = [&](const Vertex& v) {
            if (straight)
                return FogCorner{v, fog_place(*in.map, away, h, {v.x, v.height, v.z})};
            return FogCorner{v, {v.x - dx * v.height, v.z - dz * v.height}};
        };
        const auto paint = [&](FogCorner& point, float height) {
            point.place[0] += dx * height;
            point.place[1] += (dz - height_lift) * height;
        };
        std::vector<FogTriangle> pending;
        // Take the part over each ground triangle, nearest cells first.
        // Only within one such triangle is the painted place linear.
        const auto over_ground = [&](GroundPoint a, GroundPoint b, GroundPoint c) {
            const auto side = [](GroundPoint p, GroundPoint q, auto at) {
                return (q.x - p.x) * (at[1] - p.y) - (q.y - p.y) * (at[0] - p.x);
            };
            const float area = side(a, b, std::array{c.x, c.y});
            if (area <= 0)
                return;
            const std::array corners{a, b, c};
            for (std::size_t index = pending.size(); index-- > 0;) {
                Fragment inside, outside, kept;
                std::copy_n(pending[index].begin(), 3, inside.begin());
                std::size_t count = 3;
                const auto start = pending.size();
                for (std::size_t edge = 0; edge < 3 && count >= 3; ++edge) {
                    const auto distance = [&](auto place) {
                        return side(corners[edge], corners[(edge + 1) % 3], place);
                    };
                    const auto part = std::span(inside).first(count);
                    if (std::ranges::none_of(part, [&](const FogCorner& point) {
                            return distance(point.place) > 0;
                        })) {
                        count = 0;
                        break;
                    }
                    const auto [left, right] =
                        split_at(part, distance, outside, kept, [](auto&) {});
                    for (std::size_t j = 2; j < left; ++j)
                        pending.push_back({outside[0], outside[j - 1], outside[j]});
                    count = right;
                    std::copy_n(kept.begin(), count, inside.begin());
                }
                // A miss leaves the original triangle whole. On a hit only
                // the pieces outside the three edges still need ground.
                if (count < 3) {
                    pending.resize(start);
                    continue;
                }
                pending[index] = pending.back();
                pending.pop_back();
                for (auto& point : std::span(inside).first(count)) {
                    const float u = side(c, a, point.place) / area;
                    const float v = side(a, b, point.place) / area;
                    paint(point, a.height + u * (b.height - a.height) + v * (c.height - a.height));
                }
                for (std::size_t j = 2; j < count; ++j)
                    draw_piece(draw_piece, FogTriangle{inside[0], inside[j - 1], inside[j]});
            }
        };
        const auto draw_surface = [&](std::span<const Vertex> face) {
            if (!ground_fog) {
                polygon(pass, face);
                return;
            }
            for (std::size_t i = 2; i < face.size(); ++i) {
                const FogTriangle triangle{
                    project(face[0]), project(face[i - 1]), project(face[i])
                };
                auto low = triangle.front().place, high = low;
                float top = 0;
                for (const auto& point : triangle) {
                    top = std::max(top, point.vertex.height);
                    for (std::size_t axis = 0; axis < low.size(); ++axis) {
                        low[axis] = std::min(low[axis], point.place[axis]);
                        high[axis] = std::max(high[axis], point.place[axis]);
                    }
                }
                // Bound the fog along the whole ray behind each corner.
                constexpr float highest_ground = 255;
                top = std::min(top, highest_ground);
                const std::array least{
                    low[0] + std::min(0.0F, dx * top),
                    low[1] + std::min(0.0F, (dz - height_lift) * top)
                };
                const std::array most{
                    high[0] + std::max(0.0F, dx * top),
                    high[1] + std::max(0.0F, (dz - height_lift) * top)
                };
                if (!uneven_fog(in, least, most, !straight)) {
                    if (brightness_at(in.sight, low[0], low[1], 1) > 0)
                        polygon(pass, std::array{face[0], face[i - 1], face[i]});
                    continue;
                }
                if (straight) {
                    draw_piece(draw_piece, triangle);
                    continue;
                }
                const auto& map = *in.map;
                const auto cell = [](float at, uint32_t cells) {
                    return static_cast<int32_t>(
                               std::clamp(std::floor(at / cell_edge), 0.0F, float(cells - 1))
                           ) *
                           cell_edge;
                };
                const int32_t x0 = cell(least[0], map.attribute_width);
                const int32_t x1 = cell(most[0], map.attribute_width);
                const int32_t z0 = cell(low[1] + std::min(0.0F, dz * top), map.attribute_height);
                const int32_t z1 = cell(high[1] + std::max(0.0F, dz * top), map.attribute_height);
                pending.assign(1, triangle);
                for (int32_t row = z0; row <= z1 && !pending.empty(); row += cell_edge)
                    for (int32_t column = x0; column <= x1 && !pending.empty();
                         column += cell_edge) {
                        const int32_t left = dx > 0 ? x1 - (column - x0) : column;
                        const int32_t first = dz > 0 ? z1 - (row - z0) : row;
                        const auto [points, indices] =
                            cell_ground(map, left, first, [&](float u, float v, float height) {
                                return GroundPoint{
                                    left + u - dx * height, first + v - dz * height, height
                                };
                            });
                        for (std::size_t j = 0; j < indices.size(); j += 3) {
                            const auto& a = points[indices[j]];
                            const auto& b = points[indices[j + 1]];
                            const auto& c = points[indices[j + 2]];
                            if (std::max({a.x, b.x, c.x}) <= low[0] ||
                                std::min({a.x, b.x, c.x}) >= high[0] ||
                                std::max({a.y, b.y, c.y}) <= low[1] ||
                                std::min({a.y, b.y, c.y}) >= high[1])
                                continue;
                            over_ground(a, b, c);
                        }
                    }
                // A part beyond the map has no terrain triangle under it.
                for (auto& part : pending) {
                    for (auto& point : part)
                        point.place = fog_place(
                            map, away, h, {point.vertex.x, point.vertex.height, point.vertex.z}
                        );
                    draw_piece(draw_piece, part);
                }
            }
        };
        const bool image = uses_model_image(drawn);
        // The faces kept from the frames before, where the camera alone can
        // have changed them: no light falls on them, and nothing cuts them.
        KeptBody* kept =
            draw_index < pass.scene.kept_draws.size() ? pass.scene.kept_draws[draw_index] : nullptr;
        if (held_back || reflects || open_behind || ground_fog || !shade_ready || !image ||
            !drawn.turned.empty())
            kept = nullptr;
        if (kept != nullptr && !nanolathe_lights.empty()) {
            constexpr float none = std::numeric_limits<float>::infinity();
            std::array low{none, none, none}, high{-none, -none, -none};
            for (const auto& point : kept->points) {
                const std::array at{
                    x + point.x / fixed_scale, h + point.y / fixed_scale, z - point.z / fixed_scale
                };
                for (std::size_t axis = 0; axis < at.size(); ++axis) {
                    low[axis] = std::min(low[axis], at[axis]);
                    high[axis] = std::max(high[axis], at[axis]);
                }
            }
            for (const auto& light : nanolathe_lights) {
                float squared = 0;
                for (std::size_t axis = 0; axis < light.size(); ++axis) {
                    const float gap =
                        std::max({0.0F, low[axis] - light[axis], light[axis] - high[axis]});
                    squared += gap * gap;
                }
                if (squared < light_radius * light_radius)
                    kept = nullptr;
                if (kept == nullptr)
                    break;
            }
        }
        if (kept != nullptr && kept->brightness != brightness) {
            for (auto& vertex : kept->vertices)
                vertex.brightness = brightness;
            kept->brightness = brightness;
            kept->faces_listed = 0;
            for (auto& face : kept->faces)
                face.listed = renderer_live_gpu::CheckedVertices::sent;
        }
        std::size_t next_face = 0;
        std::optional<WornGlow> glow;
        if (mesh.glow && mesh.glow->pattern != nullptr)
            glow.emplace(in, pass, *mesh.glow, std::array{x, h, z}, brightness);
        for (const auto& piece : drawn.pieces) {
            if ((piece.flags & shown_pieces) == 0 || piece.object >= mesh.model->objects.size())
                continue;
            const bool visible = (piece.flags & present::scene::piece_visible) != 0;
            const bool glows = glow && (piece.flags & present::scene::piece_glows) != 0;
            const auto points = piece.points;
            const auto& object = mesh.model->model->objects.at(piece.object);
            const auto& prepared = mesh.model->objects[piece.object];
            const bool cached_piece = (piece.flags & present::scene::piece_cached) != 0;
            const bool keyed = image && (model_image_has_depth(drawn) || cached_piece);
            // One index of a silhouette takes no shade, and keeps the holes.
            const bool rows = shade_ready && image && mesh.lit && !mesh.silhouette &&
                              (mesh.to_build > 0 || cached_piece || mesh.layered);
            const bool lit = rows && (piece.flags & present::scene::piece_lit) != 0;
            const bool first_frame =
                shows_first_frame(drawn, cached_piece, in.moving_pieces_once_built);
            const bool by_face = in.policy.shading == present::ModelShading::face_ambient;
            const auto lit_points =
                drawn.unturned.empty()
                    ? points
                    : drawn.unturned[static_cast<std::size_t>(&piece - drawn.pieces.data())].points;
            bool normals_known = !lit || by_face;

            for (const auto& primitive : prepared.faces) {
                const std::size_t face_index = next_face++;
                if (kept != nullptr && face_index < kept->faces.size() &&
                    kept->faces[face_index].faced) {
                    const auto& face = kept->faces[face_index];
                    const bool turned_away = faces_away(face.normal, in.view_direction);
                    const auto held_rows =
                        std::span(kept->rows).subspan(face.first_row, face.row_count);
                    if (turned_away || face.cut) {
                        // Its materials are asked for as when it is cut: one
                        // facing away asks for its first corner's alone.
                        bool there = true;
                        if (face.textured) {
                            const auto* frame =
                                shown_picture(primitive, face.first_frame, mesh.team);
                            there = frame != nullptr && frame->indices != nullptr;
                            for (std::size_t row = 0;
                                 there && row < (turned_away ? std::size_t{1} : held_rows.size());
                                 ++row)
                                there = same_rect(
                                    shaded_texture(*frame, held_rows[row].row, face.keyed),
                                    held_rows[row].rect
                                );
                        } else {
                            if (!white_material) {
                                const std::array<uint8_t, 1> pixel{0};
                                white_material =
                                    material(pass, white_palette, 1, 1, pixel, {}, -1, Fog::seen);
                            }
                            there = same_rect(*white_material, held_rows.front().rect);
                        }
                        if (there) {
                            if (turned_away)
                                continue;
                            const auto from = std::span(kept->vertices)
                                                  .subspan(face.first_vertex, face.vertex_count);
                            auto& listed = listing(pass, from.size());
                            constexpr auto sent = renderer_live_gpu::CheckedVertices::sent;
                            auto* run = list.checked.size() > list.draw_checked
                                            ? &list.checked.back()
                                            : nullptr;
                            if (run != nullptr &&
                                run->first_vertex + run->vertex_count == listed.size() &&
                                (run->kept_first == sent
                                     ? face.listed == sent
                                     : run->kept_first + run->vertex_count == face.listed))
                                run->vertex_count += from.size();
                            else
                                list.checked.push_back({listed.size(), from.size(), face.listed});
                            listed.insert(listed.end(), from.begin(), from.end());
                            ++faces_copied;
                            continue;
                        }
                        kept->stale = true;
                        kept = nullptr;
                    }
                }
                if (!normals_known) {
                    present::gpu_world::vertex_normals(object, prepared, lit_points, normals);
                    normals_known = true;
                }
                if (static_cast<int32_t>(primitive.primitive) == object.selection_primitive)
                    continue;
                const auto& source = object.primitives.at(primitive.primitive);
                // A face of a pack's model is the corners it has coordinates
                // of its own for, and shows its picture whatever they number.
                const bool own = !primitive.corners.empty();
                const auto named = drawn_corners(primitive, source);
                if (named.size() < 3)
                    continue;
                // Stone or ice has four corners to give a face's, so it covers
                // no face of a pack's model with more.
                const bool textured = own ? mesh.cover == nullptr || named.size() <= 4
                                          : textured_corners(in, named.size());
                // A dying model shows one index wherever it shows anything. A
                // pack's own picture has no indices to take it by, so the
                // index fills the face, as it fills a face of one colour.
                const bool filled = mesh.silhouette && own && primitive.colours != nullptr;
                const bool colored =
                    mesh.cover == nullptr &&
                    (filled || (primitive.flags & present::scene::face_colored) != 0);
                std::vector<int32_t> shade_rows(named.size(), present::scene::unlit_shade);
                if (lit && by_face) {
                    const auto row = present::gpu_world::face_shade_row(
                        lit_points, {named[0], named[1], named[2]}, in.policy
                    );
                    shade_rows.assign(named.size(), row.value_or(present::scene::unlit_shade));
                } else if (lit)
                    for (std::size_t i = 0; i < named.size(); ++i) {
                        const auto vertex = named[i];
                        if (vertex < normals.size()) {
                            const auto& normal = normals[vertex];
                            shade_rows[i] = present::gpu_world::shade_row(
                                normal.x, normal.y, normal.z, in.policy
                            );
                        }
                    }
                const bool shaded_color = colored && rows;
                // A polygon of the image key at every corner is clear in a
                // unit's picture: a wall that hides the pieces sunk below the
                // ground, which the terrain hides here, so it draws nothing.
                // Drawn flat, it is a colour like any other.
                if (colored && !filled && image &&
                    std::all_of(shade_rows.begin(), shade_rows.end(), [&](int32_t row) {
                        return (shaded_color ? colours.shade[row * 256 + primitive.color]
                                             : primitive.color) == in.policy.image_key;
                    }))
                    continue;
                AtlasRect rect{};
                const FacePicture* texture_frame = nullptr;
                // A textured face whose rows can be read is cut into their
                // bands (shade_surface); one whose rows cannot falls back.
                bool banded = false;
                bool bright = false;
                // A face an installed pack names takes its picture, as on the
                // card, unless it is shaded in rows as a building is built
                // and its game keeps its own there.
                // A face of a pack's model that shows the pack's own picture
                // takes it shaded in rows too, each corner's row darkening it;
                // its primitive's name is the game's own piece's, and names
                // no picture of its.
                std::optional<AtlasRect> installed;
                if (own && primitive.colours != nullptr && mesh.cover == nullptr &&
                    !mesh.silhouette) {
                    installed =
                        own_picture_place(in, pass, materials, *primitive.colours, mesh.team);
                    if (!installed)
                        continue;
                } else if (
                    !own && !colored && (!rows || in.pack_faces_by_profile) &&
                    mesh.cover == nullptr && !mesh.silhouette && textured
                ) {
                    bright = rows && *std::max_element(shade_rows.begin(), shade_rows.end()) >= 16;
                    installed = installed_face(
                        in,
                        pass,
                        materials,
                        source.texture_name,
                        (primitive.flags & present::scene::face_team) != 0,
                        first_frame ? uint16_t{0} : running_frame(primitive),
                        mesh.team,
                        PackedAlpha::stored,
                        bright
                    );
                }
                if (installed) {
                    rect = *installed;
                } else if (shaded_color) {
                    if (!white_material) {
                        const std::array<uint8_t, 1> pixel{0};
                        white_material =
                            material(pass, white_palette, 1, 1, pixel, {}, -1, Fog::seen);
                    }
                    rect = *white_material;
                } else if (colored) {
                    const uint8_t index = mesh.silhouette.value_or(primitive.color);
                    auto& cached = materials.colors[index];
                    if (!cached) {
                        const std::array pixel{index};
                        cached = material(pass, colours.palette, 1, 1, pixel, {}, -1, Fog::seen);
                    }
                    rect = *cached;
                } else {
                    const auto* frame = mesh.cover != nullptr
                                            ? mesh.cover
                                            : shown_picture(primitive, first_frame, mesh.team);
                    if (frame == nullptr || frame->indices == nullptr || !textured)
                        continue;
                    texture_frame = frame;
                    banded = rows && valid_rows(shade_rows);
                    bright = rows && !banded &&
                             *std::max_element(shade_rows.begin(), shade_rows.end()) >= 16;
                    if (bright && !set->bright_palette) {
                        set->bright_palette = colours.palette;
                        for (auto& channel : *set->bright_palette)
                            channel = static_cast<uint8_t>(std::min(255, 2 * int(channel)));
                    }
                    // shown_picture already selects animation and team colour.
                    // Its frame pointer is stable only for this build's read-only pass.
                    // A banded face's corners take its first corner's row's
                    // material, which each band moves from to its own: the
                    // unshaded frame is never packed for it.
                    if (banded) {
                        rect = shaded_texture(*frame, static_cast<uint8_t>(shade_rows[0]), keyed);
                    } else if (mesh.silhouette) {
                        rect = silhouette_texture(*frame, *mesh.silhouette);
                    } else {
                        rect = plain_texture(
                            pass,
                            in.policy,
                            bright ? *set->bright_palette : colours.palette,
                            *frame,
                            bright ? set->bright_textures : materials.textures
                        );
                    }
                }
                constexpr std::array<float, 4> u{0, 1, 1, 0};
                constexpr std::array<float, 4> v{0, 0, 1, 1};
                // An installed picture is addressed at the left of each
                // texel, as the card addresses it (find_card_slot).
                const float along = installed && rect.width > 1 ? 0.0F : 0.5F;
                const float down = installed && rect.height > 1 ? 0.0F : 0.5F;
                std::vector<Vertex> corners;
                corners.reserve(named.size());
                for (std::size_t index = 0; index < named.size(); ++index) {
                    if (named[index] >= points.size())
                        throw std::out_of_range("a model's face names a point it has not got");
                    const auto& point = points[named[index]];
                    // A corner of a pack's face lies where its own coordinate
                    // puts it on the picture the face shows. Stone or ice is
                    // no picture of the face's: it is stretched over the
                    // corners as over the game's own face, each corner at a
                    // corner of the picture and a triangle's at the first
                    // three, so the pack's coordinates, which may keep a whole
                    // face inside one texel of so small a picture, are not
                    // read.
                    const std::array<float, 2> place =
                        own && !colored && mesh.cover == nullptr
                            ? own_corner_place(pass.scene, rect, primitive.corners[index])
                            : std::array{
                                  (rect.x + along + (colored ? 0 : u[index] * (rect.width - 1))) /
                                      pass.scene.texture_width,
                                  (rect.y + down + (colored ? 0 : v[index] * (rect.height - 1))) /
                                      pass.scene.texture_height
                              };
                    corners.push_back(
                        {x + point.x / fixed_scale,
                         h + point.y / fixed_scale,
                         z - point.z / fixed_scale,
                         place[0],
                         place[1],
                         brightness}
                    );
                    auto& corner = corners.back();
                    if (shaded_color) {
                        const auto palette_index =
                            colours.shade[shade_rows[index] * 256 + primitive.color];
                        corner.red = colours.palette[palette_index * palette_entry_bytes] / 255.0F;
                        corner.green =
                            colours.palette[palette_index * palette_entry_bytes + 1] / 255.0F;
                        corner.blue =
                            colours.palette[palette_index * palette_entry_bytes + 2] / 255.0F;
                    } else if (!colored && rows && !banded) {
                        corner.brightness *= std::clamp(
                            shade_rows[index] * 0.06875F * (bright ? 0.5F : 1.0F), 0.0F, 1.0F
                        );
                    }
                }
                if (glows && (open_behind || !back_facing(corners, in.view_direction))) {
                    const auto* shape = own && primitive.colours != nullptr ? primitive.indexed
                                        : mesh.cover != nullptr
                                            ? mesh.cover
                                            : shown_picture(primitive, first_frame, mesh.team);
                    const auto* mask =
                        colored ? nullptr
                                : glow_mask(
                                      shape,
                                      mesh.colour_set,
                                      banded ? std::optional(shade_rows[0]) : std::nullopt
                                  );
                    mask_places.clear();
                    for (std::size_t index = 0; mask != nullptr && index < corners.size(); ++index)
                        mask_places.push_back(
                            own && mesh.cover == nullptr
                                ? own_corner_place(pass.scene, *mask, primitive.corners[index])
                                : std::array{
                                      (mask->x + 0.5F + u[index] * (mask->width - 1)) /
                                          pass.scene.texture_width,
                                      (mask->y + 0.5F + v[index] * (mask->height - 1)) /
                                          pass.scene.texture_height
                                  }
                        );
                    glow->wear(corners, mask_places);
                }
                if (!visible)
                    continue;
                // A build preview that sweeps along the ground
                // (ui.build-preview sweep: facing) is drawn in its own
                // bands: its fill, its strip and its outline. One that
                // climbs is drawn as a building just begun.
                if (mesh.build && mesh.build->scan) {
                    // Only its faces toward the camera, as in the processor's
                    // picture: without the fill nothing hides the faces
                    // behind them, where the strip and the outline would
                    // show through.
                    if (back_facing(corners, in.view_direction))
                        continue;
                    const auto& bands = *mesh.build;
                    const auto& scan = *bands.scan;
                    auto& preview =
                        preview_materials ? *preview_materials : preview_materials.emplace();
                    if (bands.band >= 0)
                        preview_surface(
                            in, pass, corners, static_cast<uint8_t>(bands.band), preview.surfaces
                        );
                    if (scan.low < scan.high) {
                        auto clipped = preview_scan_edge(corners, scan, x, z, scan.low, true);
                        clipped = preview_scan_edge(clipped, scan, x, z, scan.high, false);
                        if (clipped.size() >= 3)
                            preview_surface(in, pass, clipped, scan.colour, preview.surfaces);
                    }
                    nanoframe(in, pass, corners, 1, preview.outlines[bands.outline], bands.outline);
                    continue;
                }
                const float built = 1 - remaining;
                const bool split = shaded_color && lit && valid_rows(shade_rows);
                if (reflects && !back_facing(corners, reflected_view)) {
                    const auto reflect_surface = [&](std::span<const Vertex> surface) {
                        for (std::size_t corner = 1;
                             corner + 1 < surface.size() &&
                             reflected_faces.size() + 3 <= reflection_budget;
                             ++corner)
                            reflected_faces.insert(
                                reflected_faces.end(),
                                {surface[0], surface[corner], surface[corner + 1]}
                            );
                    };
                    if (banded)
                        shade_surface(
                            corners, *texture_frame, rect, shade_rows, keyed, reflect_surface
                        );
                    else if (split)
                        split_surface(corners, shade_rows, reflect_surface);
                    else
                        reflect_surface(corners);
                }
                const bool keeps = kept != nullptr && kept->records && !installed &&
                                   (banded || split) && remaining == 0;
                if (keeps) {
                    if (kept->faces.size() <= face_index)
                        kept->faces.resize(face_index + 1);
                    auto& face = kept->faces[face_index];
                    face = {};
                    face.faced = true;
                    face.textured = banded;
                    face.first_frame = first_frame;
                    face.keyed = keyed;
                    face.normal = corners_normal(std::span<const Vertex>(corners));
                    face.first_row = static_cast<uint32_t>(kept->rows.size());
                    face.row_count = 1;
                    kept->rows.push_back({static_cast<uint8_t>(banded ? shade_rows[0] : 0), rect});
                }
                if (remaining == 0 && back_facing(corners, in.view_direction)) {
                    if (!open_behind)
                        continue;
                    // Behind the face's own front, where one shares its plane.
                    constexpr float inside = 0.25F;
                    for (auto& vertex : corners) {
                        vertex.x -= away[0] * inside;
                        vertex.height -= away[1] * inside;
                        vertex.z -= away[2] * inside;
                    }
                }
                for (auto& vertex : corners) {
                    const bool construction = in.nanolathe_lighting && remaining > 0;
                    float vertex_glow =
                        construction ? 0.65F * remaining *
                                           renderer_effect_sources::construction_pulse(in.tick)
                                     : 0.0F;
                    GlowTint tint = player_glow(in.team_glow, mesh.owner, green);
                    for (std::size_t at = 0; at < nanolathe_lights.size(); ++at) {
                        const auto& light = nanolathe_lights[at];
                        const float light_x = vertex.x - light[0];
                        const float light_y = vertex.height - light[1];
                        const float light_z = vertex.z - light[2];
                        const float distance_squared =
                            light_x * light_x + light_y * light_y + light_z * light_z;
                        // A light a radius or more away adds nothing.
                        if (distance_squared >= light_radius * light_radius)
                            continue;
                        const float distance = std::sqrt(distance_squared);
                        const float near = 0.5F * std::max(0.0F, 1 - distance / light_radius);
                        if (near > vertex_glow) {
                            vertex_glow = near;
                            tint = nanolathe_tints[at];
                        }
                    }
                    const float visible_glow = vertex_glow * vertex.brightness *
                                               std::clamp(in.nanolathe_intensity, 0.0F, 2.0F);
                    vertex.emission_r = std::min(1.0F, visible_glow * tint[0]);
                    vertex.emission_g = std::min(1.0F, visible_glow * tint[1]);
                    vertex.emission_b = std::min(1.0F, visible_glow * tint[2]);
                    vertex.opacity = built * built * (3 - 2 * built);
                    if (translucent)
                        vertex.opacity *= translucent_opacity;
                    else if (mesh.opacity)
                        vertex.opacity *= present::blend_strength(*mesh.opacity, in.blend_steps);
                }
                const std::size_t first_listed = list.vertices.size();
                if (built > 0) {
                    faces_cut += banded || split;
                    if (banded)
                        shade_surface(
                            corners, *texture_frame, rect, shade_rows, keyed, draw_surface
                        );
                    else if (split)
                        split_surface(corners, shade_rows, draw_surface);
                    else
                        draw_surface(corners);
                }
                // One the card could not draw is not kept, and fails the frame.
                if (keeps && renderer_live_gpu::drawable_vertices(
                                 std::span(list.vertices).subspan(first_listed),
                                 pass.scene.texture_width,
                                 pass.scene.texture_height
                             )) {
                    auto& face = kept->faces[face_index];
                    face.cut = true;
                    if (banded) {
                        kept->rows.insert(kept->rows.end(), cut_rows.begin(), cut_rows.end());
                        face.row_count += static_cast<uint32_t>(cut_rows.size());
                    }
                    face.first_vertex = static_cast<uint32_t>(kept->vertices.size());
                    face.vertex_count = static_cast<uint32_t>(list.vertices.size() - first_listed);
                    kept->vertices.insert(
                        kept->vertices.end(),
                        list.vertices.begin() + static_cast<std::ptrdiff_t>(first_listed),
                        list.vertices.end()
                    );
                }
                if (remaining > 0)
                    nanoframe(
                        in,
                        pass,
                        corners,
                        remaining,
                        frame_materials[in.team_glow != nullptr ? mesh.owner % OA_PLAYER_COUNT : 0],
                        std::nullopt,
                        in.team_glow != nullptr
                            ? std::optional(player_glow(in.team_glow, mesh.owner, green))
                            : std::nullopt
                    );
            }
        }
        ++list.drawn;
        // Holds back the faces listed from one on, to be drawn over the opaque
        // scene, and tells where they went.
        const auto hold_back = [&](std::size_t from) {
            const std::size_t held = list.translucent_vertices.size();
            const auto begin = list.vertices.begin() + static_cast<std::ptrdiff_t>(from);
            list.translucent_vertices.insert(
                list.translucent_vertices.end(), begin, list.vertices.end()
            );
            list.vertices.erase(begin, list.vertices.end());
            if (id != 0)
                list.translucent_ranges.push_back(
                    {id, held, list.translucent_vertices.size() - held}
                );
            return held;
        };
        if (held_back && list.vertices.size() > first_vertex) {
            const std::size_t first_held = hold_back(first_vertex);
            if (shading)
                list.shaded_ranges.push_back(
                    {first_held,
                     list.translucent_vertices.size() - first_held,
                     shading->shader,
                     shading->block}
                );
        } else if (id != 0 && list.vertices.size() > first_vertex)
            list.unit_ranges.push_back({id, first_vertex, list.vertices.size() - first_vertex});
        if (glow) {
            const std::size_t first_glow = list.vertices.size();
            glow->list(draw_surface);
            if (list.vertices.size() > first_glow)
                hold_back(first_glow);
        }
        if (!reflected_faces.empty())
            naval_reflection(in, pass, reflected_faces, reflection_budget);
    }
    list.kept_faces_copied += faces_copied;
    list.kept_faces_cut += faces_cut;
}

/// Draws canonical 3DO shots and their child pieces at their presented simulation depth.
///
/// @param in the frame
/// @param[in,out] pass the projectiles pass
/// @param first the first shot listed, in WorldDrawList::projectiles
/// @param last the shot after the last
void projectiles(const Inputs& in, Pass& pass, std::size_t first, std::size_t last) {
    std::map<uint8_t, ModelMaterials> sets;
    for (std::size_t shot_index = first; shot_index < last; ++shot_index) {
        begin_draw(pass, shot_index);
        const auto& shot = in.frame->projectiles[shot_index];
        const float x = in.frame->view.camera_x + shot.position.x / fixed_scale;
        const float height = shot.position.y / fixed_scale;
        const float z = in.frame->view.camera_y + shot.position.z / fixed_scale;
        if (fog_at(
                in.sight, static_cast<int32_t>(x), static_cast<int32_t>(z - height * height_lift)
            ) != Fog::seen)
            continue;
        const auto& colours = colours_of(pass.scene, present::PictureUse::unit, shot.colour_set);
        auto held = sets.find(shot.colour_set);
        if (held == sets.end())
            held = sets.emplace(shot.colour_set, ModelMaterials{colours}).first;
        auto& materials = held->second;
        const auto object = [&](const present::scene::ObjectPart& part) {
            const auto* source = part.object;
            if (source == nullptr)
                return;
            const sim::model_runtime::RotationWords rotation = rotation_words(part.turn);
            std::vector<formats::objects3d::FixedVector3> points;
            points.reserve(source->vertices.size());
            for (const auto& point : source->vertices)
                points.push_back(
                    sim::model_runtime::rotate_vector(
                        {std::bit_cast<int32_t>(0U - static_cast<uint32_t>(point.x)),
                         point.y,
                         std::bit_cast<int32_t>(0U - static_cast<uint32_t>(point.z))},
                        rotation
                    )
                );
            for (const auto& primitive : part.faces.faces) {
                if (primitive.primitive >= source->primitives.size() ||
                    static_cast<int32_t>(primitive.primitive) == source->selection_primitive)
                    continue;
                const auto& face = source->primitives[primitive.primitive];
                const bool colored = (primitive.flags & present::scene::face_colored) != 0;
                if (face.vertex_indices.size() < 3 ||
                    (!colored && !textured_corners(in, face.vertex_indices.size())) ||
                    std::any_of(
                        face.vertex_indices.begin(),
                        face.vertex_indices.end(),
                        [&](uint16_t index) { return index >= points.size(); }
                    ))
                    continue;
                AtlasRect rect{};
                if (colored) {
                    auto& cached = materials.colors[primitive.color];
                    if (!cached) {
                        const std::array pixel{primitive.color};
                        cached = material(pass, colours.palette, 1, 1, pixel, {}, -1, Fog::seen);
                    }
                    rect = *cached;
                } else {
                    const auto* frame = shown_picture(primitive, false, 0);
                    if (frame == nullptr)
                        continue;
                    auto found = materials.textures.find(frame);
                    if (found == materials.textures.end())
                        found = materials.textures
                                    .emplace(
                                        frame,
                                        material(
                                            pass,
                                            colours.palette,
                                            static_cast<uint32_t>(frame->width),
                                            static_cast<uint32_t>(frame->height),
                                            picture_indices(*frame),
                                            {},
                                            -1,
                                            Fog::seen
                                        )
                                    )
                                    .first;
                    rect = found->second;
                }
                constexpr std::array<float, 4> u{0, 1, 1, 0}, v{0, 0, 1, 1};
                std::vector<Vertex> corners;
                corners.reserve(face.vertex_indices.size());
                for (std::size_t index = 0; index < face.vertex_indices.size(); ++index) {
                    const auto& point = points[face.vertex_indices[index]];
                    corners.push_back(
                        {x + point.x / fixed_scale,
                         height + point.y / fixed_scale,
                         z - point.z / fixed_scale,
                         (rect.x + 0.5F + (colored ? 0 : u[index] * (rect.width - 1))) /
                             pass.scene.texture_width,
                         (rect.y + 0.5F + (colored ? 0 : v[index] * (rect.height - 1))) /
                             pass.scene.texture_height,
                         brightness_at(in, x, z - height * height_lift)}
                    );
                }
                // Small weapon faces are two-sided in the classic projectile pass.
                polygon(pass, corners);
            }
        };
        object(shot.body);
        object(shot.child);
    }
}

/// How many draws the particles pass lists: the frame's particles, then its
/// lines, its rings and its bolts.
std::size_t point_draws(const present::scene::Frame& frame) noexcept {
    return frame.spatial_particles.size() + frame.lines.size() + frame.rings.size() +
           frame.bolts.size();
}

/// Draws a line between two places in the world as a ribbon one pixel wide,
/// facing the camera at each end's own depth.
///
/// @param in the frame
/// @param[in,out] pass the particles pass
/// @param places the line's ends
/// @param color its colour
/// @param[in,out] plain the white material every line is tinted from
void world_line(
    const Inputs& in,
    Pass& pass,
    const std::array<present::scene::FixedPoint, 2>& places,
    const present::scene::Rgb& color,
    std::optional<AtlasRect>& plain
) {
    std::array<float, 3> across{}, down{};
    if (!marker_axes(in, across, down))
        return;
    std::array<Vertex, 2> ends{};
    std::array<std::array<float, 2>, 2> screen{};
    const auto& m = in.clip_projection;
    for (std::size_t end = 0; end < ends.size(); ++end) {
        const auto& place = places[end];
        auto& vertex = ends[end];
        vertex.x = place.x / fixed_scale;
        vertex.height = place.y / fixed_scale;
        vertex.z = place.z / fixed_scale;
        vertex.brightness = brightness_at(in, vertex.x, vertex.z - vertex.height * height_lift);
        vertex.red = color[0] / 255.0F;
        vertex.green = color[1] / 255.0F;
        vertex.blue = color[2] / 255.0F;
        for (std::size_t row = 0; row < 2; ++row)
            screen[end][row] = m[row * 4] * vertex.x + m[row * 4 + 1] * vertex.height +
                               m[row * 4 + 2] * vertex.z + m[row * 4 + 3];
    }
    if (ends[0].brightness <= 0 && ends[1].brightness <= 0)
        return;
    if (!plain) {
        PaletteBytes white{};
        white[0] = white[1] = white[2] = 255;
        constexpr std::array<uint8_t, 1> pixel{0};
        plain = material(pass, white, 1, 1, pixel, {}, -1, Fog::seen);
    }
    const float along_x = screen[1][0] - screen[0][0];
    const float along_y = screen[1][1] - screen[0][1];
    const float length = std::hypot(along_x, along_y);
    // A point drawn as a line of no length is a pixel.
    constexpr float half = 0.5F;
    const std::array<float, 2> along =
        length > 0 ? std::array{along_x / length, along_y / length} : std::array{1.0F, 0.0F};
    const auto corner = [&](std::size_t end, float side) {
        Vertex vertex = ends[end];
        const float forward = end == 0 ? -half : half;
        const float right = along[0] * forward - along[1] * side * half;
        const float below = along[1] * forward + along[0] * side * half;
        vertex.x += across[0] * right + down[0] * below;
        vertex.height += across[1] * right + down[1] * below;
        vertex.z += across[2] * right + down[2] * below;
        vertex.u = (plain->x + 0.5F) / pass.scene.texture_width;
        vertex.v = (plain->y + 0.5F) / pass.scene.texture_height;
        return vertex;
    };
    polygon(pass, std::array{corner(0, -1), corner(1, -1), corner(1, 1), corner(0, 1)});
    ++pass.list.lines;
}

/// Draws one of the frame's lines, rings or bolts at its places in the world.
///
/// @param in the frame
/// @param[in,out] pass the particles pass
/// @param index the draw, counted through Frame::lines, then Frame::rings and
///     then Frame::bolts. A line with no place is left out
/// @param[in,out] plain the white material every line is tinted from
void world_path(const Inputs& in, Pass& pass, std::size_t index, std::optional<AtlasRect>& plain) {
    const auto& frame = *in.frame;
    if (index < frame.lines.size()) {
        const auto& line = frame.lines[index];
        if (line.world)
            world_line(in, pass, *line.world, line.color, plain);
        return;
    }
    index -= frame.lines.size();
    const std::span<const present::scene::PathPoint> points(frame.path_points);
    if (index < frame.rings.size()) {
        const auto& ring = frame.rings[index];
        const auto path = points.subspan(ring.first, ring.count);
        for (std::size_t at = 1; at < path.size(); at += 2)
            world_line(in, pass, {path[at - 1].world, path[at].world}, ring.color, plain);
        return;
    }
    const auto& bolt = frame.bolts[index - frame.rings.size()];
    const auto path = points.subspan(bolt.first, bolt.count);
    for (std::size_t at = 1; at < path.size(); ++at) {
        const auto& from = path[at - 1];
        const auto& to = path[at];
        // A line beside the centre one lies as far beside it on the map.
        const auto beside = [](const present::scene::PathPoint& point,
                               const present::scene::FramePoint& place) {
            constexpr int32_t map_pixel = 65536;
            auto world = point.world;
            world.x += (place.x - point.place.x) * map_pixel;
            world.z += (place.y - point.place.y) * map_pixel;
            return world;
        };
        present::effects::draw_bolt_lines(
            from.place,
            to.place,
            bolt.inner,
            bolt.middle,
            bolt.outer,
            [&](const present::scene::FramePoint& start,
                const present::scene::FramePoint& end,
                const present::scene::Rgb& color) {
                world_line(in, pass, {beside(from, start), beside(to, end)}, color, plain);
            }
        );
    }
}

/// Draws the actual sight-gated particle stream at its interpolated world height.
///
/// @param in the frame
/// @param[in,out] pass the particles pass
/// @param first the first particle listed, in Frame::spatial_particles, and
///     after them the frame's lines, rings and bolts (world_path)
/// @param last the draw after the last
void particles(const Inputs& in, Pass& pass, std::size_t first, std::size_t last) {
    auto& list = pass.list;
    constexpr std::array<std::array<float, 3>, 6> axes{
        {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}}
    };
    constexpr std::array<uint8_t, 24> faces{0, 2, 4, 4, 2, 1, 1, 2, 5, 5, 2, 0,
                                            0, 4, 3, 4, 1, 3, 1, 5, 3, 5, 0, 3};
    constexpr std::array<uint8_t, 1> pixel{0};
    std::unordered_map<uint32_t, AtlasRect> colors;
    std::optional<AtlasRect> plain;
    const auto& projection = in.clip_projection;
    const bool screen_bounds = in.clip_width > 0 && in.clip_height > 0 &&
                               std::all_of(projection.begin(), projection.end(), [](float value) {
                                   return std::isfinite(value);
                               });
    for (std::size_t particle_index = first; particle_index < last; ++particle_index) {
        begin_draw(pass, particle_index);
        if (particle_index >= in.frame->spatial_particles.size()) {
            world_path(in, pass, particle_index - in.frame->spatial_particles.size(), plain);
            continue;
        }
        const auto& particle = in.frame->spatial_particles[particle_index];
        const float x = particle.position.x / fixed_scale;
        const float h = particle.position.y / fixed_scale;
        const float z = particle.position.z / fixed_scale;
        if (fog_at(in.sight, static_cast<int32_t>(x), static_cast<int32_t>(z - h * height_lift)) !=
            Fog::seen)
            continue;
        const float intensity = std::clamp(in.nanolathe_intensity, 0.0F, 2.0F);
        const bool glowing = particle.emissive && in.nanolathe_lighting && intensity > 0;
        const bool distant =
            std::isfinite(in.detail_scale) && in.detail_scale > 0 && in.detail_scale < 1;
        const float core_opacity =
            distant ? std::clamp((2 * in.detail_scale - 0.25F) / 0.75F, 0.0F, 1.0F) : 1;
        const float halo_opacity =
            distant ? std::clamp((6 * in.detail_scale - 0.5F) / 1.5F, 0.0F, 1.0F) : 1;
        if (core_opacity == 0 && (!glowing || halo_opacity == 0))
            continue;
        if (screen_bounds) {
            const float screen_x =
                projection[0] * x + projection[1] * h + projection[2] * z + projection[3];
            const float screen_y =
                projection[4] * x + projection[5] * h + projection[6] * z + projection[7];
            const float radius = glowing ? 3.0F : 1.0F;
            // The octahedron extrema are its six axis vertices; include the glow shell.
            const float reach_x =
                radius *
                std::max(
                    {std::abs(projection[0]), std::abs(projection[1]), std::abs(projection[2])}
                );
            const float reach_y =
                radius *
                std::max(
                    {std::abs(projection[4]), std::abs(projection[5]), std::abs(projection[6])}
                );
            if (std::isfinite(screen_x) && std::isfinite(screen_y) &&
                (screen_x + reach_x < 0 || screen_y + reach_y < 0 ||
                 screen_x - reach_x > in.clip_width || screen_y - reach_y > in.clip_height))
                continue;
        }
        const uint32_t color = (uint32_t{particle.color[0]} << 16) |
                               (uint32_t{particle.color[1]} << 8) | particle.color[2];
        auto found = colors.find(color);
        if (found == colors.end()) {
            auto palette = *in.palette;
            std::copy(particle.color.begin(), particle.color.end(), palette.begin());
            found = colors.emplace(color, material(pass, palette, 1, 1, pixel, {}, -1, Fog::seen))
                        .first;
        }
        const auto rect = found->second;
        const float u = (rect.x + 0.5F) / pass.scene.texture_width;
        const float v = (rect.y + 0.5F) / pass.scene.texture_height;
        const auto shell = [&](float radius, float opacity) {
            std::array<Vertex, faces.size()> triangles;
            for (std::size_t index = 0; index < faces.size(); ++index) {
                const auto& axis = axes[faces[index]];
                triangles[index] = {
                    x + axis[0] * radius,
                    h + axis[1] * radius,
                    z + axis[2] * radius,
                    u,
                    v,
                    glowing ? std::max(0.0F, 1 - intensity) : 1.0F,
                    opacity,
                    glowing ? std::min(1.0F, particle.color[0] / 255.0F * intensity) : 0.0F,
                    glowing ? std::min(1.0F, particle.color[1] / 255.0F * intensity) : 0.0F,
                    glowing ? std::min(1.0F, particle.color[2] / 255.0F * intensity) : 0.0F
                };
            }
            auto& listed = listing(pass, triangles.size());
            listed.insert(listed.end(), triangles.begin(), triangles.end());
        };
        if (core_opacity > 0)
            shell(1.0F, core_opacity);
        if (glowing && halo_opacity > 0)
            shell(3.0F, 0.16F * halo_opacity * intensity);
        if (particle.emissive)
            ++list.nano_particles;
        ++list.drawn;
    }
}

/// The ground index of a sprite pass, listed when first needed.
struct GroundIndices {
    uint64_t revision{}; ///< a known retained geometry, zero for an uncached ground
    bool listed{};       ///< list_ground has run for the pass
    /// The triangles along world x and z, which both the ground's height
    /// below a point and the ground a standing card covers are found from;
    /// none when a ground vertex lies nowhere finite, and a query then tests
    /// every triangle itself.
    std::optional<GroundIndex> world{};
    /// A caller-prepared list awaits its first real query. A different
    /// query thread's controls retain the original lazy build.
    std::optional<GroundIndexKey> prepared{};
};

/// Names exactly the geometry and arithmetic a ground list is built with.
///
/// A 64-bit program calculates in the vector unit alone. The older unit's
/// settings are left out there, as Windows starts the first thread and the
/// drawing threads with different ones, and each would list the ground again.
GroundIndexKey ground_index_key(uint64_t revision, std::size_t vertices) {
    auto control = base::float_precision::save_float_control();
#if defined(__x86_64__) || defined(_M_X64)
    control.older_unit = {};
#endif
    return {revision, vertices, {control.older_unit, control.vector_unit, control.arm_unit}};
}

/// A query reads compact coordinates only for the exact retained generation.
struct GroundCoordinates {
    std::span<const Vertex> vertices{};
    std::span<const GroundCoordinate> points{};

    [[nodiscard]] std::size_t size() const { return vertices.size(); }

    [[nodiscard]] GroundCoordinate operator[](std::size_t index) const {
        if (!points.empty())
            return points[index];
        const auto& vertex = vertices[index];
        return {vertex.x, vertex.z, vertex.height};
    }
};

GroundCoordinates
ground_coordinates(const Scene& scene, std::span<const Vertex> ground, uint64_t revision) {
    const bool remembered = revision != 0 && revision == scene.ground_points_revision &&
                            ground.size() == scene.ground_points.size();
    return {
        ground,
        remembered ? std::span<const GroundCoordinate>(scene.ground_points)
                   : std::span<const GroundCoordinate>{}
    };
}

/// Lists the frame's ground triangles along world x and z, reading each
/// ground vertex once.
///
/// @param[in,out] scene the frame; the list is kept in its
///        ground_index_memory
/// @param ground the frame's ground triangles, cut by foundations
/// @param[out] indices the pass's ground index, listed afresh
/// @param pool the free pool for independent bounds, or none for the lazy path
void list_ground(
    Scene& scene,
    std::span<const Vertex> ground,
    GroundIndices& indices,
    platform::job_pool::Pool* pool = nullptr
) {
    indices.listed = true;
    indices.world.reset();
    const std::size_t triangles = ground.size() / 3;
    const auto coordinates = ground_coordinates(scene, ground, indices.revision);
    const auto control = base::float_precision::save_float_control();
    const auto key = ground_index_key(indices.revision, ground.size());
    auto& cache = scene.ground_index_cache;
    auto& work = scene.passes.ground_indices;
    auto& memory = scene.ground_index_memory;
    constexpr GroundIndex::Axes world_axes{1, 0, 0, 1};
    if (key.revision != 0 && cache.valid && cache.key == key) {
        indices.world.emplace(world_axes, memory, cache.layout);
        ++work.hits;
        return;
    }
    const auto old_cache = cache;
    const bool compare_bounds = old_cache.valid && old_cache.key.revision != 0 &&
                                key.revision != 0 && old_cache.key.vertices == key.vertices &&
                                old_cache.key.float_control == key.float_control &&
                                memory.bounds.size() == triangles;
    GroundIndexBuild* diagnostic = nullptr;
    if (bench_timers::timers.on) {
        auto& records = work.diagnostics;
        if (records.size < records.capacity) {
            diagnostic = &records.records[records.size++];
            *diagnostic = {};
            diagnostic->before = cache.key;
            diagnostic->requested = key;
            diagnostic->previous_attempts = cache.attempts;
            diagnostic->was_valid = cache.valid;
            diagnostic->reasons =
                (!cache.valid ? static_cast<uint32_t>(GroundIndexMiss::index_invalid) : 0U) |
                (key.revision == 0 ? static_cast<uint32_t>(GroundIndexMiss::index_uncached) : 0U) |
                (cache.key.revision != key.revision
                     ? static_cast<uint32_t>(GroundIndexMiss::index_revision)
                     : 0U) |
                (cache.key.vertices != key.vertices
                     ? static_cast<uint32_t>(GroundIndexMiss::index_vertices)
                     : 0U) |
                (cache.key.float_control != key.float_control
                     ? static_cast<uint32_t>(GroundIndexMiss::index_float_control)
                     : 0U);
        } else
            ++records.dropped;
    }
    ++cache.attempts;
    cache.valid = false;
    ++work.builds;
    work.triangles += triangles;
    const uint64_t began = bench_timers::timers.on ? bench_timers::now_ns() : 0;

    struct BuildTime {
        GroundIndexWork& work;
        uint64_t began{};
        GroundIndexBuild* diagnostic{};
        uint64_t phase_started{};
        uint64_t* phase{};

        void next(uint64_t* following) {
            if (!diagnostic)
                return;
            const auto now = bench_timers::now_ns();
            if (phase != nullptr)
                *phase += now - phase_started;
            phase = following;
            phase_started = now;
        }

        ~BuildTime() {
            if (began) {
                const auto ended = bench_timers::now_ns();
                work.build_nanoseconds += ended - began;
                if (diagnostic) {
                    diagnostic->total_nanoseconds = ended - began;
                    if (phase != nullptr)
                        *phase += ended - phase_started;
                }
            }
        }
    } build_time{
        work, began, diagnostic, began, diagnostic ? &diagnostic->bounds_nanoseconds : nullptr
    };

    auto& world_bounds = memory.bounds;
    world_bounds.resize(triangles);
    constexpr float none = std::numeric_limits<float>::infinity();

    struct BoundSummary {
        double reach{};
        bool finite{true};
        bool same{};
    };

    const auto same_bound = [](const std::array<float, 4>& a, const std::array<float, 4>& b) {
        for (std::size_t coordinate = 0; coordinate < a.size(); ++coordinate)
            if (std::bit_cast<uint32_t>(a[coordinate]) != std::bit_cast<uint32_t>(b[coordinate]))
                return false;
        return true;
    };

    const auto bounds = [&](std::size_t first, std::size_t last) {
        BoundSummary result;
        result.same = compare_bounds;
        for (std::size_t triangle = first; triangle < last; ++triangle) {
            std::array<float, 4> world{none, -none, none, -none};
            for (std::size_t corner = 0; corner < 3; ++corner) {
                const auto vertex = coordinates[triangle * 3 + corner];
                if (!std::isfinite(vertex.x) || !std::isfinite(vertex.z) ||
                    !std::isfinite(vertex.height))
                    return BoundSummary{0, false, false};
                world = {
                    std::min(world[0], vertex.x),
                    std::max(world[1], vertex.x),
                    std::min(world[2], vertex.z),
                    std::max(world[3], vertex.z)
                };
            }
            result.reach = std::max(
                {result.reach,
                 std::abs(double{world[0]}),
                 std::abs(double{world[1]}),
                 std::abs(double{world[2]}),
                 std::abs(double{world[3]})}
            );
            if (result.same && !same_bound(world_bounds[triangle], world))
                result.same = false;
            world_bounds[triangle] = world;
        }
        return result;
    };
    // Every band keeps the original corner order and writes only its own
    // triangles. Finite nonnegative maxima reduce exactly in any order.
    constexpr std::size_t triangles_per_band = 16'384;
    constexpr std::size_t maximum_bands =
        (maximum_vertices / 3 + triangles_per_band - 1) / triangles_per_band;
    std::array<BoundSummary, maximum_bands> summaries{};
    const auto bands = static_cast<uint32_t>(
        pool != nullptr && pool->threads() > 1
            ? std::min(maximum_bands, (triangles + triangles_per_band - 1) / triangles_per_band)
            : 1
    );
    platform::job_pool::run_bands(pool, bands, [&](uint32_t band) {
        const auto previous = base::float_precision::save_float_control();
        base::float_precision::restore_float_control(control);
        summaries[band] = bounds(triangles * band / bands, triangles * (band + 1) / bands);
        base::float_precision::restore_float_control(previous);
    });
    double reach{};
    bool same = compare_bounds;
    for (uint32_t band = 0; band < bands; ++band) {
        if (!summaries[band].finite)
            return;
        reach = std::max(reach, summaries[band].reach);
        same = same && summaries[band].same;
    }
    // Revision labels may change without changing any triangle's index
    // bounds. Restore only an exactly identical ordered list and reach.
    if (same && std::bit_cast<uint64_t>(reach) == std::bit_cast<uint64_t>(old_cache.layout.reach)) {
        indices.world.emplace(world_axes, memory, old_cache.layout);
        cache.key = key;
        cache.layout = old_cache.layout;
        cache.valid = true;
        if (diagnostic)
            diagnostic->completed = true;
        return;
    }
    build_time.next(diagnostic ? &diagnostic->world_nanoseconds : nullptr);
    indices.world.emplace(world_axes, memory, reach);
    cache.key = key;
    cache.layout = indices.world->layout();
    cache.valid = key.revision != 0;
    if (diagnostic)
        diagnostic->completed = true;
}

/// Finds the rendered ground's height on one triangle below a world point.
///
/// @param ground the frame's ground triangles
/// @param first the index of the triangle's first vertex
/// @param x the point's world x, in map pixels
/// @param z its world z, in map pixels
/// @return the height there, or nothing when the triangle does not hold the point
std::optional<float>
ground_on_triangle(GroundCoordinates ground, std::size_t first, float x, float z) {
    const auto& a = ground[first];
    const auto& b = ground[first + 1];
    const auto& c = ground[first + 2];
    if (x < std::min({a.x, b.x, c.x}) || x > std::max({a.x, b.x, c.x}) ||
        z < std::min({a.z, b.z, c.z}) || z > std::max({a.z, b.z, c.z}))
        return std::nullopt;
    const float determinant = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
    if (std::abs(determinant) < 0.000001F)
        return std::nullopt;
    const float u = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / determinant;
    const float v = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / determinant;
    constexpr float edge_tolerance = 0.00001F;
    if (u < -edge_tolerance || v < -edge_tolerance || u + v > 1 + edge_tolerance)
        return std::nullopt;
    return u * a.height + v * b.height + (1 - u - v) * c.height;
}

/// Finds the rendered ground, including leveled foundations, below a world point.
///
/// The highest triangle holding the point gives it, whatever order they are
/// tested in.
///
/// @param ground the frame's ground triangles
/// @param indices the pass's ground indices, listed
/// @param x the point's world x, in map pixels
/// @param z its world z, in map pixels
/// @return the ground's height there, or nothing off the ground
std::optional<float>
rendered_ground(GroundCoordinates ground, const GroundIndices& indices, float x, float z) {
    std::optional<float> result;
    const auto test = [&](std::size_t first) {
        const auto height = ground_on_triangle(ground, first, x, z);
        if (height && (!result || *height > *result))
            result = height;
    };
    if (indices.world && std::isfinite(x) && std::isfinite(z)) {
        // A triangle holds the point only when its bounds, its corners'
        // least and greatest x and z, hold it.
        const auto place = indices.world->along(x, z);
        indices.world->visit(place[0], place[0], place[1], place[1], test);
    } else {
        for (std::size_t first = 0; first + 2 < ground.size(); first += 3)
            test(first);
    }
    return result;
}

/// The inverse of a standing card's basis on the ground plane, which its
/// ground query works along.
struct SurfaceAxes {
    float determinant{};
    bool facing{};
    GroundIndex::Axes card{};
};

SurfaceAxes surface_axes(const std::array<float, 3>& right, const std::array<float, 3>& up) {
    const float determinant = right[0] * up[2] - right[2] * up[0];
    const bool facing = std::abs(determinant) >= 0.000001F;
    const double inverse = 1.0 / static_cast<double>(determinant);
    return {
        determinant,
        facing,
        {up[2] * inverse, -up[0] * inverse, -right[2] * inverse, right[0] * inverse}
    };
}

/// Finds a ground triangle's least and greatest places along two axes of
/// the ground plane, each worked out in doubles from its corners in order
/// and rounded to a float.
///
/// @param ground the frame's ground triangles
/// @param first the index of the triangle's first vertex
/// @param axes the axes, as GroundIndex::Axes holds them
/// @return its least and greatest place along the first axis, then along the second
std::array<float, 4>
ground_bounds_along(GroundCoordinates ground, std::size_t first, const GroundIndex::Axes& axes) {
    constexpr double none = std::numeric_limits<double>::infinity();
    std::array<double, 4> bound{none, -none, none, -none};
    for (std::size_t corner = 0; corner < 3; ++corner) {
        const auto vertex = ground[first + corner];
        const double across = axes[0] * vertex.x + axes[1] * vertex.z;
        const double above = axes[2] * vertex.x + axes[3] * vertex.z;
        bound = {
            std::min(bound[0], across),
            std::max(bound[1], across),
            std::min(bound[2], above),
            std::max(bound[3], above)
        };
    }
    return {
        static_cast<float>(bound[0]),
        static_cast<float>(bound[1]),
        static_cast<float>(bound[2]),
        static_cast<float>(bound[3])
    };
}

/// Keeps a near-ground explosion's covered card above every intersected terrain plane.
/// The translation leaves its UVs and shape intact; airborne effects retain their altitude.
float surface_effect_lift(
    Scene& scene,
    std::span<const Vertex> ground_triangles,
    GroundIndices& listed,
    std::mutex* lock,
    const SpriteDraw& sprite,
    float x,
    float height,
    float z,
    const std::array<float, 3>& right,
    const std::array<float, 3>& up
) {
    constexpr float ground_near_distance = 4;
    constexpr float clearance = 0.1F;
    const auto frame = art_of(sprite).value_or(SpriteArt{});
    const auto projected = surface_axes(right, up);
    const float determinant = projected.determinant;
    const bool facing = projected.facing;
    // The card's own axes: a ground vertex lies at its place along them less
    // the card origin's, as the test below works it out.
    const auto& axes = projected.card;
    // The index shared by a pass's bands is listed once, by the first band
    // that needs it, and only read after.
    if (lock != nullptr) {
        const std::lock_guard guard(*lock);
        if (listed.prepared) {
            const auto requested = ground_index_key(listed.revision, ground_triangles.size());
            const bool matches = requested == *listed.prepared;
            listed.prepared.reset();
            if (!matches) {
                listed.listed = false;
                listed.world.reset();
            }
        }
        if (!listed.listed)
            list_ground(scene, ground_triangles, listed);
    } else if (!listed.listed) {
        list_ground(scene, ground_triangles, listed);
    }
    const auto& indices = listed;
    const auto coordinates = ground_coordinates(scene, ground_triangles, indices.revision);
    const auto ground = rendered_ground(coordinates, indices, x, z);
    if (!ground || height > *ground + ground_near_distance)
        return 0;
    int32_t left = frame.width, top = frame.height, right_pixel{}, bottom{};
    for (int32_t row = 0; row < frame.height; ++row)
        for (int32_t column = 0; column < frame.width; ++column) {
            const auto pixel =
                static_cast<std::size_t>(row) * static_cast<std::size_t>(frame.width) +
                static_cast<std::size_t>(column);
            const bool covered = covers(sprite, pixel);
            if (covered) {
                left = std::min(left, column);
                top = std::min(top, row);
                right_pixel = std::max(right_pixel, column + 1);
                bottom = std::max(bottom, row + 1);
            }
        }
    if (left >= right_pixel || top >= bottom)
        return 0;
    const float min_across = static_cast<float>(left - frame.origin_x);
    const float max_across = static_cast<float>(right_pixel - frame.origin_x);
    const float min_above = static_cast<float>(frame.origin_y - bottom);
    const float max_above = static_cast<float>(frame.origin_y - top);
    if (!facing)
        return 0;
    float lift{};
    const auto test = [&](std::size_t first) {
        GroundPolygon local{};
        local.count = 3;
        for (std::size_t corner = 0; corner < local.count; ++corner) {
            const auto vertex = coordinates[first + corner];
            const float dx = vertex.x - x;
            const float dz = vertex.z - z;
            local.points[corner] = {
                (dx * up[2] - dz * up[0]) / determinant,
                (right[0] * dz - right[2] * dx) / determinant,
                vertex.height
            };
        }
        const auto& points = local.points;
        if (std::max({points[0].x, points[1].x, points[2].x}) < min_across ||
            std::min({points[0].x, points[1].x, points[2].x}) > max_across ||
            std::max({points[0].y, points[1].y, points[2].y}) < min_above ||
            std::min({points[0].y, points[1].y, points[2].y}) > max_above)
            return;
        auto clipped = clip_ground_fixed(local, true, min_across, true);
        clipped = clip_ground_fixed(clipped, true, max_across, false);
        clipped = clip_ground_fixed(clipped, false, min_above, true);
        clipped = clip_ground_fixed(clipped, false, max_above, false);
        // Both surfaces are planar over each clipped polygon, so its corners
        // include the greatest clearance needed, even for an interior crest.
        for (std::size_t corner = 0; corner < clipped.count; ++corner) {
            const auto& point = clipped.points[corner];
            lift = std::max(lift, point.height + clearance - (height + up[1] * point.y));
        }
    };
    if (!indices.world) {
        for (std::size_t first = 0; first + 2 < ground_triangles.size(); first += 3)
            test(first);
        return lift;
    }
    // The test above rounds each place by less than a 2^-21 part of the
    // reach times the axis's scale, and a triangle's bounds along the axes
    // by less than a 2^-23 part; the area is widened by a 2^-16 part, so
    // that every triangle the test would keep is tested.
    const double reach =
        std::max({indices.world->reach(), std::abs(double{x}), std::abs(double{z})});
    constexpr double rounding_share = 0x1p-16;
    constexpr double least_margin = 0x1p-8;
    const double across_margin =
        (std::abs(axes[0]) + std::abs(axes[1])) * reach * rounding_share + least_margin;
    const double above_margin =
        (std::abs(axes[2]) + std::abs(axes[3])) * reach * rounding_share + least_margin;
    const double origin_across = axes[0] * double{x} + axes[1] * double{z};
    const double origin_above = axes[2] * double{x} + axes[3] * double{z};
    const double first_low = origin_across + min_across - across_margin;
    const double first_high = origin_across + max_across + across_margin;
    const double second_low = origin_above + min_above - above_margin;
    const double second_high = origin_above + max_above + above_margin;
    // The world index offers the triangles that may lie in the area along
    // the card's axes; each is tested whose bounds along them, worked out
    // from its corners as an index along them would list it, overlap the
    // area. The greatest lift is the same whatever order they come in.
    indices.world->visit_along(
        axes, first_low, first_high, second_low, second_high, [&](std::size_t first) {
            const auto bound = ground_bounds_along(coordinates, first, axes);
            if (bound[1] >= first_low && bound[0] <= first_high && bound[3] >= second_low &&
                bound[2] <= second_high)
                test(first);
        }
    );
    return lift;
}

/// Packs a picture of 16-bit texels in its own colours, or finds it packed.
///
/// @param in the frame, whose game widens a texel of 5 bits a channel
/// @param[in,out] pass the sprites pass
/// @param picture the picture
/// @return its place, or none where the smallest pictures leave it no room
/// @throws AtlasFull when an emptied atlas, or smaller pictures, may have room
std::optional<AtlasRect>
packed_material(const Inputs& in, Pass& pass, const present::scene::PackedPicture& picture) {
    if (picture.width <= 0 || picture.height <= 0)
        return std::nullopt;
    const auto count =
        static_cast<std::size_t>(picture.width) * static_cast<std::size_t>(picture.height);
    const std::span texels{picture.pixels, count};
    const auto widen = in.profile != nullptr ? in.profile->widen_sample : nullptr;
    std::vector<uint8_t> pixels(count * channels);
    for (std::size_t at = 0; at < count; ++at) {
        const uint16_t texel = texels[at];
        auto* out = pixels.data() + at * channels;
        if (picture.format == present::scene::PackedFormat::argb4444) {
            constexpr uint32_t repeat = 0x11;
            for (std::size_t channel = 0; channel < 3; ++channel)
                out[channel] =
                    static_cast<uint8_t>((uint32_t{texel} >> (8 - 4 * channel) & 0xf) * repeat);
            out[3] = static_cast<uint8_t>((uint32_t{texel} >> 12) * repeat);
            continue;
        }
        if (texel == 0)
            continue;
        const auto wide = [&](uint32_t shift) {
            const uint32_t five = uint32_t{texel} >> shift & 0x1f;
            return static_cast<uint8_t>(five << 3 | five >> 2);
        };
        const auto colour =
            widen != nullptr ? widen(texel) : std::array<uint8_t, 3>{wide(10), wide(5), wide(0)};
        std::copy(colour.begin(), colour.end(), out);
        out[3] = std::numeric_limits<uint8_t>::max();
    }
    uint64_t digest = mix_word(hash_start, static_cast<uint64_t>(picture.width));
    digest = mix_word(digest, static_cast<uint64_t>(picture.height));
    digest = mix_bytes(digest, pixels);
    const auto& scene = pass.scene;
    const bool left_out = scene.installed_faces.contains(digest);
    const auto place = replacement_material(
        pass,
        static_cast<uint32_t>(picture.width),
        static_cast<uint32_t>(picture.height),
        pixels,
        digest,
        PackedAlpha::stored,
        MaterialUseKind::needed
    );
    // The sprite has no other picture to show: the frame makes room for it.
    if (!place && !left_out && !scene.last_attempt)
        throw AtlasFull(packed_edge(scene, static_cast<uint32_t>(picture.height)));
    return place;
}

/// Returns how many pixels of a standing picture a step along the ground
/// towards the camera moves what it shows down by, for one map pixel: 1 from
/// above, and less the lower the camera looks.
float ground_foreshortening(const std::array<float, 3>& toward) {
    return toward[1] * std::sqrt(1 + height_lift * height_lift);
}

/// Returns the box of a picture that faces the camera, which has a place in
/// the world.
PaintedBox scenery_box(const Inputs& in, const SpriteDraw& sprite, const SpriteArt& frame) {
    const auto turn = picture_turn(in.view_direction);
    const auto& place = *sprite.world_position;
    const float x = place.x / fixed_scale;
    const float y = (place.z - place.y * height_lift) / fixed_scale;
    const float scale = sprite.effect_scale;
    // What stands shows before the ground behind it, the further back the
    // lower the camera looks.
    constexpr float least = 0.05F;
    const float reach =
        std::hypot(in.view_direction[0], in.view_direction[1], in.view_direction[2]);
    const float shown =
        !sprite.terrain_decal && !sprite.shadow && reach > 0
            ? std::max(
                  least, std::min(1.0F, ground_foreshortening({0, in.view_direction[1] / reach, 0}))
              )
            : 1.0F;
    return turned_box(
        turn,
        x,
        y,
        {-frame.origin_x * scale,
         -frame.origin_y * scale / shown,
         (frame.width - frame.origin_x) * scale,
         (frame.height - frame.origin_y) * scale}
    );
}

/// Tells whether any ground of a painted part of the map shows.
bool any_mapped(const Inputs& in, const PaintedBox& box) {
    if (!in.sight.mapping)
        return true;
    constexpr int32_t fog_edge = present::world_renderer::fog_cell_pixels;
    const auto cell = [](float at) {
        return static_cast<int32_t>(std::floor(at / fog_edge)) * fog_edge;
    };
    for (int32_t y = std::max(0, cell(box.top)); y <= cell(box.bottom); y += fog_edge)
        for (int32_t x = std::max(0, cell(box.left)); x <= cell(box.right); x += fog_edge)
            if (!wholly_black(in.sight, x, y))
                return true;
    return false;
}

/// Tells whether a picture that faces the camera can reach the view.
bool scenery_in_view(const Inputs& in, const SpriteDraw& sprite, const SpriteArt& frame) {
    if (in.clip_width == 0 || in.clip_height == 0)
        return true;
    const auto& place = *sprite.world_position;
    const std::array at{place.x / fixed_scale, place.y / fixed_scale, place.z / fixed_scale};
    // Its foot is raised by less than its height.
    const float most = 2 * static_cast<float>(frame.width + frame.height) * sprite.effect_scale;
    const std::array limits{float(in.clip_width), float(in.clip_height)};
    for (std::size_t row = 0; row < limits.size(); ++row) {
        const auto* axis = in.clip_projection.data() + row * 4;
        const float shown = axis[0] * at[0] + axis[1] * at[1] + axis[2] * at[2] + axis[3];
        const float reach = most * std::hypot(axis[0], axis[1], axis[2]);
        if (shown + reach < 0 || shown - reach > limits[row])
            return false;
    }
    return true;
}

/// Applies the same visibility and crop tests before sprite material packing and drawing.
/// @param in the frame
/// @param sprite the card being considered
/// @param light_mask its indices name light-table rows
/// @param ground_pass the card is drawn on terrain rather than standing up
/// @return whether its current pass can draw it
bool sprite_drawn(const Inputs& in, const SpriteDraw& sprite, bool light_mask, bool ground_pass) {
    const bool submerged_effect = sprite.world_position && !sprite.on_map &&
                                  sprite.world_position->y / fixed_scale < sea_level(in);
    const auto art = art_of(sprite);
    if (!art ||
        (sprite.terrain_decal || sprite.shadow || (light_mask && !submerged_effect)) != ground_pass)
        return false;
    // A unit's shadow that is a picture goes where the sun casts its own.
    if (sprite.under_unit && !in.drawn_shadows)
        return false;
    const auto& frame = *art;
    const int32_t x = in.frame->view.camera_x + sprite.place.x;
    const int32_t y = in.frame->view.camera_y + sprite.place.y;
    const bool facing = sprite.grounded && sprite.world_position;
    // Its part before known ground shows, wherever its place is.
    if (facing && !ground_pass)
        return scenery_in_view(in, sprite, frame) && any_mapped(in, scenery_box(in, sprite, frame));
    const auto fog = fog_at(in.sight, x, y);
    if ((fog == Fog::black || (light_mask && fog != Fog::seen)) && !ground_pass)
        return false;
    if (facing) {
        if (sprite.shadow && shadow_level(in) == 0)
            return false;
        const auto box = scenery_box(in, sprite, frame);
        return box.right > float(in.left) - cell_edge && box.left < float(in.right) + cell_edge &&
               box.bottom > float(in.top) - cell_edge && box.top < float(in.bottom) + cell_edge &&
               any_mapped(in, box);
    }
    if (ground_pass) {
        if (sprite.shadow && shadow_level(in) == 0)
            return false;
        const float left = float(x) - frame.origin_x;
        const float top = float(y) - frame.origin_y;
        const float right = left + frame.width;
        const float bottom = top + frame.height;
        const float crop_left = std::floor(float(in.left) / cell_edge) * cell_edge;
        const float crop_top = std::floor(float(in.top) / cell_edge) * cell_edge;
        const float crop_right = std::ceil(float(in.right) / cell_edge) * cell_edge;
        const float crop_bottom = std::ceil(float(in.bottom) / cell_edge) * cell_edge;
        if (right <= crop_left || bottom <= crop_top || left >= crop_right || top >= crop_bottom)
            return false;
        // A black origin can overlap mapped ground. Match decal's cell fog
        // tests rather than discarding its still-visible edge.
        bool mapped = false;
        const int32_t first_x = static_cast<int32_t>(
            std::max({0.0F, crop_left, std::floor(left / cell_edge) * cell_edge})
        );
        const int32_t first_y = static_cast<int32_t>(
            std::max({0.0F, crop_top, std::floor(top / cell_edge) * cell_edge})
        );
        const float last_x =
            std::min({right, crop_right, float(in.map->attribute_width * cell_edge)});
        const float last_y =
            std::min({bottom, crop_bottom, float(in.map->attribute_height * cell_edge)});
        for (int32_t row = first_y; row < last_y && !mapped; row += cell_edge)
            for (int32_t column = first_x; column < last_x; column += cell_edge)
                if (!wholly_black(in.sight, column, row)) {
                    mapped = true;
                    break;
                }
        if (!mapped)
            return false;
    }
    return true;
}

/// Keeps one immutable lookup for each eligible frame and light-mask variant.
struct PreparedEffectMaterial {
    bool visited{};
    uint64_t digest{};
    std::optional<AtlasRect> rectangle{};
};

/// Packs a colored effect among the frame's own materials, noting the room
/// it asks for whether or not their rows hold it.
///
/// @param[in,out] pass the pass that packs
/// @param[in,out] frame the frame's own materials packed so far
/// @param[in,out] wanted where the rows would take it had they room for all
/// @param digest the effect's digest
/// @param width its width
/// @param height its height
/// @param[out] written its texels are to be written (frame_rectangle)
/// @return its place, or none where the rows cannot hold it
std::optional<AtlasRect> frame_effect(
    Pass& pass,
    FramePacking& frame,
    Shelf& wanted,
    uint64_t digest,
    uint32_t width,
    uint32_t height,
    bool& written
) {
    const auto& scene = pass.scene;
    const uint32_t packed_width = packed_edge(scene, width);
    const uint32_t packed_height = packed_edge(scene, height);
    const uint64_t area = uint64_t{packed_width} * packed_height;
    frame.material_area += area;
    frame.effect_area += area;
    std::ignore = wanted.fits(packed_width, packed_height, scene.texture_width, 0);
    wanted.take(packed_width, packed_height);
    frame.row_demand = std::max(frame.row_demand, wanted.y + wanted.row_height);
    const auto place = frame_rectangle(pass, frame, digest, width, height, written);
    if (!place)
        frame.spilled_area += area;
    return place;
}

/// Marks the sprites a frame draws as flashes, whose indices are light.
///
/// @param frame the frame
/// @return one mark a sprite
std::vector<bool> flash_sprites(const present::scene::Frame& frame) {
    std::vector<bool> lights(frame.sprites.size());
    for (const auto& draw : frame.draws)
        if (draw.kind == present::scene::DrawKind::lit_sprite && draw.index < lights.size())
            lights[draw.index] = true;
    return lights;
}

/// Packs world effects, and the colours of the glows models wear, beside unit
/// shadows before any worker reads the atlas.
/// @param in the frame's immutable draw list and art
/// @param[in,out] scene the shared frame rows and per-draw rectangle table
/// @param find_surface_query also check for a guaranteed standing ground query
/// @return a standing band reaches a surface query using only prepared materials
bool prepare_frame_effects(const Inputs& in, Scene& scene, bool find_surface_query) {
    // Above this bound, every draw retains the ordinary material path.
    constexpr std::size_t maximum_effect_draws = 65'536;
    auto& passes = scene.passes;
    auto& rectangles = passes.effect_materials;
    const auto& sprites = in.frame->sprites;
    rectangles.clear();
    passes.effect_digests.clear();
    passes.effects_wanted.clear();
    passes.glow_materials.clear();
    if (sprites.size() > maximum_effect_draws)
        return false;
    rectangles.resize(sprites.size());
    passes.effect_digests.resize(sprites.size());
    const auto lights = flash_sprites(*in.frame);
    std::map<
        std::pair<const formats::gaf::RenderedFrame*, const PaletteBytes*>,
        std::array<PreparedEffectMaterial, 2>>
        prepared;
    std::unordered_map<uint64_t, std::optional<AtlasRect>> digests;
    auto& frame = passes.frame;
    Shelf wanted{frame.next_x, frame.next_y, frame.row_height};
    Pass pass{scene, passes.effect_packing, false, 0};
    bool ready_prefix = true;
    bool surface_query = false;
    // Packs a picture once in its colours, as far as the frame's rows hold it.
    const auto prepare = [&](const formats::gaf::RenderedFrame& art,
                             const PaletteBytes& palette,
                             bool light,
                             PreparedEffectMaterial& cached) {
        if (std::exchange(cached.visited, true))
            return;
        // A taller picture cannot fit the bounded frame arena. Keep its
        // existing persistent path, including its atlas-room fallback.
        if (art.height > maximum_atlas_edge / 2)
            return;
        const uint64_t count = uint64_t{art.width} * art.height;
        if (art.width == 0 || art.height == 0 || art.pixels.size() < count ||
            (!art.coverage.empty() && art.coverage.size() < count))
            throw std::runtime_error("experimental scene received an invalid material");
        if (art.width > scene.texture_width || art.height > scene.texture_height)
            throw std::runtime_error("experimental material is larger than its atlas");
        const auto coverage =
            std::span<const uint8_t>(art.coverage)
                .first(art.coverage.empty() ? 0 : static_cast<std::size_t>(count));
        const uint64_t digest = material_digest(
            scene,
            palette,
            art.width,
            art.height,
            art.pixels,
            coverage,
            art.transparency_index,
            Fog::seen,
            light,
            in.frame->flash_strength,
            false
        );
        cached.digest = digest;
        passes.effects_wanted.push_back({digest, art.width, art.height, MaterialUseKind::effect});
        if (const auto scene_found = scene.materials.find(digest);
            scene_found != scene.materials.end()) {
            // Retain already cached art without moving its texels. New
            // animation variants use the frame rows rather than growing it.
            cached.rectangle = scene_found->second;
        } else if (
            const auto frame_found = frame.materials.find(digest);
            frame_found != frame.materials.end()
        ) {
            cached.rectangle = frame_found->second;
        } else if (const auto digest_found = digests.find(digest); digest_found != digests.end()) {
            cached.rectangle = digest_found->second;
        } else {
            bool written{};
            cached.rectangle =
                frame_effect(pass, frame, wanted, digest, art.width, art.height, written);
            if (cached.rectangle && written) {
                write_picture(
                    scene,
                    *cached.rectangle,
                    art.width,
                    art.height,
                    !light,
                    [&](const TexelRows& target) {
                        write_material(
                            target,
                            art.width,
                            art.height,
                            palette,
                            art.pixels,
                            coverage,
                            art.transparency_index,
                            Fog::seen,
                            light,
                            in.frame->flash_strength,
                            false
                        );
                    }
                );
                ++scene.texture_revision;
                note_rows(
                    scene,
                    scene.atlas_update.frame_first_row,
                    scene.atlas_update.frame_end_row,
                    *cached.rectangle
                );
            }
            digests.emplace(digest, cached.rectangle);
        }
    };
    for (std::size_t index = 0; index < sprites.size(); ++index) {
        const auto& sprite = sprites[index];
        if (index % ground_card_band_draws == 0)
            ready_prefix = true;
        const bool light = lights[index];
        const bool standing = find_surface_query && ready_prefix && !surface_query &&
                              sprite_drawn(in, sprite, light, false);
        if (standing && (!sprite.world_position || sprite.on_map || sprite.shadow))
            ready_prefix = false;
        if (!sprite.world_position || sprite.on_map || sprite.shadow || !sprite.frame)
            continue;
        const bool submerged = sprite.world_position->y / fixed_scale < sea_level(in);
        const bool ground = sprite.terrain_decal || (light && !submerged);
        if (!sprite_drawn(in, sprite, light, ground))
            continue;
        const auto& palette = colours_of(scene, sprite.use, sprite.colour_set).palette;
        auto& cached = prepared[{sprite.frame, &palette}][light ? 1 : 0];
        prepare(*sprite.frame, palette, light, cached);
        rectangles[index] = cached.rectangle;
        passes.effect_digests[index] = cached.digest;
        if (standing && ready_prefix) {
            if (!cached.rectangle)
                ready_prefix = false;
            // Another sprite worker may round the fixed height differently.
            // A fixed height at or above sea level guarantees its query too.
            else if (
                sprite.surface_effect && !sprite.explosion && !submerged &&
                int64_t{sprite.world_position->y} >= int64_t{sea_level(in)} * 65536
            )
                surface_query = true;
        }
    }
    for (const auto& mesh : in.frame->meshes) {
        if (!mesh.drawn || !mesh.glow || mesh.glow->pattern == nullptr)
            continue;
        const auto [place, first] =
            passes.glow_materials.try_emplace({mesh.glow->pattern, mesh.glow->colour_set});
        if (!first)
            continue;
        PreparedEffectMaterial prepared_glow;
        const auto& palette =
            colours_of(scene, present::PictureUse::unit, mesh.glow->colour_set).palette;
        prepare(*mesh.glow->pattern, palette, false, prepared_glow);
        place->second = {prepared_glow.digest, prepared_glow.rectangle};
    }
    return surface_query;
}

/// A standing picture of scenery that faces the camera: a point of it lies
/// `right` and `up` from its place for each of its pixels across and above.
struct SceneryCard {
    std::array<float, 3> place{};  ///< x, height, z
    std::array<float, 3> right{};  ///< map pixels a picture pixel across moves by
    std::array<float, 3> up{};     ///< and one above
    std::array<float, 3> toward{}; ///< the unit step towards the camera
    float left{};                  ///< its box, in picture pixels from its place
    float right_edge{};
    float bottom{};
    float top{};

    /// Returns a point of the card, moved a number of steps towards the camera.
    [[nodiscard]] std::array<float, 3> at(float across, float above, float nearer) const noexcept {
        std::array<float, 3> point{};
        for (std::size_t axis = 0; axis < point.size(); ++axis)
            point[axis] =
                place[axis] + right[axis] * across + up[axis] * above + toward[axis] * nearer;
        return point;
    }
};

/// A corner of a piece of a card, and how far towards the camera it is moved,
/// which changes nothing of where it shows.
struct CardCorner {
    float across{};
    float above{};
    float nearer{};
};

/// A convex piece of a card. A band of it is cut at most three times for
/// each of the map's two edges that face the camera, and four for the fog.
struct CardPiece {
    std::array<CardCorner, 16> corners{};
    std::size_t count{};
};

/// Cuts a piece by a line, and returns what lies where `side` is not negative.
///
/// @param piece the piece
/// @param side gives a corner's signed distance from the line, in any unit
template <typename Side>
CardPiece cut_piece(const CardPiece& piece, const Side& side) {
    CardPiece kept{};
    for (std::size_t index = 0; index < piece.count; ++index) {
        const auto& from = piece.corners[index];
        const auto& to = piece.corners[(index + 1) % piece.count];
        const float before = side(from);
        const float after = side(to);
        if (before >= 0)
            kept.corners[kept.count++] = from;
        if ((before >= 0) != (after >= 0)) {
            const float share = before / (before - after);
            kept.corners[kept.count++] = {
                std::lerp(from.across, to.across, share),
                std::lerp(from.above, to.above, share),
                std::lerp(from.nearer, to.nearer, share)
            };
        }
    }
    return kept;
}

/// Tells whether a piece has an area: a cut along its side or through a corner
/// of the map leaves a line.
bool shows(const CardPiece& piece) {
    float doubled = 0;
    for (std::size_t index = 2; index < piece.count; ++index) {
        const auto& first = piece.corners[0];
        const auto& second = piece.corners[index - 1];
        const auto& third = piece.corners[index];
        doubled += (second.across - first.across) * (third.above - first.above) -
                   (third.across - first.across) * (second.above - first.above);
    }
    constexpr float least = 0.001F;
    return std::abs(doubled) > least;
}

/// Returns the height of the drawn ground at a place of the map, on the
/// triangles the terrain pass draws its cell with; none off the map.
std::optional<float> drawn_ground(const TerrainGrid& map, float x, float z) {
    const auto width = static_cast<float>(map.attribute_width * cell_edge);
    const auto height = static_cast<float>(map.attribute_height * cell_edge);
    if (!(x >= 0 && z >= 0 && x <= width && z <= height))
        return std::nullopt;
    const int32_t left =
        std::min(
            static_cast<int32_t>(x) / cell_edge, static_cast<int32_t>(map.attribute_width) - 1
        ) *
        cell_edge;
    const int32_t top =
        std::min(
            static_cast<int32_t>(z) / cell_edge, static_cast<int32_t>(map.attribute_height) - 1
        ) *
        cell_edge;
    const float a = height_at(map, left, top);
    const float b = height_at(map, left + cell_edge, top);
    const float c = height_at(map, left + cell_edge, top + cell_edge);
    const float d = height_at(map, left, top + cell_edge);
    const float u = (x - left) / cell_edge;
    const float v = (z - top) / cell_edge;
    if (!twisted_cell(a, b, c, d))
        return a + (b - a) * u + (d - a) * v;
    // Four triangles about the middle: along the nearest edge its corners
    // give the height, which nears the middle's with the distance from it.
    const float middle = cell_middle_height(map, left, top);
    const float off_x = u - 0.5F;
    const float off_z = v - 0.5F;
    const float out = 2 * std::max(std::abs(off_x), std::abs(off_z));
    if (out == 0)
        return middle;
    const float along_x = 0.5F + off_x / out;
    const float along_z = 0.5F + off_z / out;
    const float edge = std::abs(off_x) > std::abs(off_z)
                           ? (off_x < 0 ? std::lerp(a, d, along_z) : std::lerp(b, c, along_z))
                           : (off_z < 0 ? std::lerp(a, b, along_x) : std::lerp(d, c, along_x));
    return std::lerp(middle, edge, out);
}

/// How far above the ground a card stands, and the longest step it is moved
/// out of the ground by, in map pixels.
constexpr float ground_clearance = 1;
constexpr float longest_ground_step = cell_edge / 2;

/// Returns how far towards the camera a point of a card has to move to come
/// out of the ground it is in: 0 for one above the ground, and for one that
/// a hill in front of the card hides.
float out_of_ground(const TerrainGrid& map, const SceneryCard& card, float across, float above) {
    // Ground that rises towards the camera is left later than level ground
    // is. What takes longer than this many times is a hill in front.
    constexpr float longest = 8;
    constexpr float shortest_step = 1;
    const float rise = card.toward[1];
    if (!(rise > 0))
        return 0;
    float limit = -1;
    for (float nearer = 0;;) {
        const auto point = card.at(across, above, nearer);
        const auto ground = drawn_ground(map, point[0], point[2]);
        if (!ground)
            return 0;
        const float under = *ground + ground_clearance - point[1];
        constexpr float level = 0.01F;
        if (under <= level)
            return nearer;
        if (limit < 0)
            limit = longest * under / rise;
        nearer += std::clamp(under / rise, shortest_step, longest_ground_step);
        if (nearer > limit)
            return 0;
    }
}

/// The heights of the ground a card shows before.
struct GroundUnderCard {
    float highest{};
    bool level{}; ///< all of it, and what the card moves over, has one height
};

/// Finds the heights of the ground a card shows before.
GroundUnderCard ground_under(const TerrainGrid& map, const SceneryCard& card) {
    float least = std::numeric_limits<float>::infinity();
    float most = -least;
    bool on_map = true;
    const auto look = [&](float reach) {
        std::array<float, 2> from{
            std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()
        };
        std::array<float, 2> to{-from[0], -from[1]};
        for (const float across : {card.left, card.right_edge})
            for (const float above : {card.bottom, card.top})
                for (const float nearer : {0.0F, reach}) {
                    const auto point = card.at(across, above, nearer);
                    from = {std::min(from[0], point[0]), std::min(from[1], point[2])};
                    to = {std::max(to[0], point[0]), std::max(to[1], point[2])};
                }
        const auto columns = static_cast<int32_t>(map.attribute_width);
        const auto rows = static_cast<int32_t>(map.attribute_height);
        const auto cell = [](float at) { return static_cast<int32_t>(std::floor(at / cell_edge)); };
        on_map =
            cell(from[0]) >= 0 && cell(from[1]) >= 0 && cell(to[0]) < columns && cell(to[1]) < rows;
        for (int32_t row = std::max(0, cell(from[1])); row <= std::min(rows, cell(to[1]) + 1);
             ++row)
            for (int32_t column = std::max(0, cell(from[0]));
                 column <= std::min(columns, cell(to[0]) + 1);
                 ++column) {
                const float height = height_at(map, column * cell_edge, row * cell_edge);
                least = std::min(least, height);
                most = std::max(most, height);
            }
    };
    look(0);
    const float highest = most;
    if (!on_map || least != most || !(card.toward[1] > 0))
        return {highest, false};
    const float under = highest + ground_clearance - card.at(card.left, card.bottom, 0)[1];
    look(std::max(0.0F, under) / card.toward[1] + longest_ground_step);
    return {highest, on_map && least == most};
}

/// Returns how far towards the camera a row of a card above its place has to
/// move to be as near as what stands upright there and shows in that row, so
/// that it hides what is behind the scenery and nothing before it. Nothing is
/// taken to be higher than the view from above shows it.
float upright(const SceneryCard& card, float above) {
    if (!(above > 0))
        return 0;
    const float rise = card.toward[1];
    const float level = std::hypot(card.toward[0], card.toward[2]);
    const float highest = above / height_lift * rise;
    const float shown = above * std::hypot(card.up[0], card.up[1], card.up[2]) * rise;
    return shown < highest * level ? shown / level : highest;
}

/// Returns how far towards the camera a card may be moved and still be behind
/// the hill that hides it: the whole way where none does.
///
/// @param map the map
/// @param card the card
/// @param way how far it is to be moved
float way_before_hill(const TerrainGrid& map, const SceneryCard& card, float way) {
    constexpr float stride = cell_edge / 4;
    // What hides no more than the foot of the picture is a bump, not a hill.
    const float above = card.top / 4;
    // The ground its place lies in is its own, not a hill.
    const float out = out_of_ground(map, card, 0, above);
    float last = 0;
    for (float nearer = std::min(out, way);; nearer = std::min(nearer + stride, way)) {
        const auto point = card.at(0, above, nearer);
        const auto ground = drawn_ground(map, point[0], point[2]);
        if (!ground)
            return way;
        if (*ground > point[1] && nearer >= out)
            return last;
        if (nearer >= way)
            return way;
        last = nearer;
    }
}

/// Cuts a card into bands across it and moves each band's edges towards the
/// camera, out of the ground: on level ground what is above its place stands
/// upright there, and what is below lies on the ground in front.
///
/// @param map the map
/// @param card the card
/// @param[out] pieces the bands
void stand_on_ground(
    const TerrainGrid& map, const SceneryCard& card, std::vector<CardPiece>& pieces
) {
    constexpr int most_parts = 16;
    constexpr float part_edge = cell_edge / 2;
    const auto parts = [&](float length) {
        return std::clamp(static_cast<int>(std::ceil(length / part_edge)), 1, most_parts);
    };
    const auto under = ground_under(map, card);
    const auto row = [&](float above) {
        // Clear of all the ground there is, or as deep in it all across.
        if (card.at(card.left, above, 0)[1] >= under.highest + ground_clearance)
            return CardCorner{0, above, upright(card, above)};
        if (under.level)
            return CardCorner{
                0, above, std::max(upright(card, above), out_of_ground(map, card, card.left, above))
            };
        const int columns = parts(card.right_edge - card.left);
        float nearer = upright(card, above);
        for (int column = 0; column <= columns; ++column) {
            const float across =
                std::lerp(card.left, card.right_edge, static_cast<float>(column) / columns);
            nearer = std::max(nearer, out_of_ground(map, card, across, above));
        }
        return CardCorner{0, above, nearer};
    };
    std::array<CardCorner, 2 * most_parts + 1> rows{};
    std::size_t count = 0;
    // A row between two that lie in one plane with it changes nothing.
    const auto add = [&](const CardCorner& next) {
        constexpr float flat = 0.02F;
        if (count >= 2) {
            const auto& first = rows[count - 2];
            const auto& last = rows[count - 1];
            const float share = (last.above - first.above) / (next.above - first.above);
            if (std::abs(std::lerp(first.nearer, next.nearer, share) - last.nearer) < flat)
                --count;
        }
        rows[count++] = next;
    };
    const float place = std::clamp(0.0F, card.bottom, card.top);
    add(row(card.bottom));
    for (const auto& [from, to] : {std::pair{card.bottom, place}, {place, card.top}}) {
        if (from == to)
            continue;
        const int steps = parts(to - from);
        for (int step = 1; step <= steps; ++step)
            add(row(std::lerp(from, to, static_cast<float>(step) / steps)));
    }
    pieces.clear();
    for (std::size_t index = 1; index < count; ++index) {
        const auto& low = rows[index - 1];
        const auto& high = rows[index];
        CardPiece band{};
        band.count = 4;
        band.corners[0] = {card.left, high.above, high.nearer};
        band.corners[1] = {card.right_edge, high.above, high.nearer};
        band.corners[2] = {card.right_edge, low.above, low.nearer};
        band.corners[3] = {card.left, low.above, low.nearer};
        pieces.push_back(band);
    }
}

/// Returns where the drawn ground ends in a column of the map's height cells.
///
/// @param map the map
/// @param x the column's map x
/// @param painted the painted row the ground ends at
/// @param southern the ground ends below that row, not above it
/// @return the place's x, height and z
std::array<float, 3> ground_end(const TerrainGrid& map, int32_t x, float painted, bool southern) {
    const int32_t rows = static_cast<int32_t>(map.attribute_height) * cell_edge;
    const int32_t step = southern ? -cell_edge : cell_edge;
    int32_t z = southern ? rows : 0;
    float height = height_at(map, x, z);
    // How far the ground here is painted past the row.
    const auto past = [&](int32_t row, float at) {
        const float over = static_cast<float>(row) - at * height_lift - painted;
        return southern ? over : -over;
    };
    float over = past(z, height);
    while (over > 0 && z + step >= 0 && z + step <= rows) {
        const float next = height_at(map, x, z + step);
        const float next_over = past(z + step, next);
        if (next_over <= 0) {
            const float share = over / (over - next_over);
            return {
                static_cast<float>(x),
                std::lerp(height, next, share),
                static_cast<float>(z) + static_cast<float>(step) * share
            };
        }
        z += step;
        height = next;
        over = next_over;
    }
    return {static_cast<float>(x), height, static_cast<float>(z)};
}

/// Cuts off what would show below the edges of the drawn map that face the
/// camera, where there is no ground.
///
/// @param in the frame
/// @param card the card
/// @param[in,out] pieces the card's pieces
void cut_at_map_edges(const Inputs& in, const SceneryCard& card, std::vector<CardPiece>& pieces) {
    constexpr float facing = 0.0001F;
    constexpr float highest_ground = 255;
    const auto& map = *in.map;
    const auto drawn = drawn_map(in);
    const std::array cells{
        static_cast<int32_t>(map.attribute_width), static_cast<int32_t>(map.attribute_height)
    };
    // An edge lies across one axis of the map, x or z, and runs along the other.
    constexpr std::array<std::size_t, 2> axes{0, 2};
    const auto dot = [](const std::array<float, 3>& a, const std::array<float, 3>& b) {
        return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    };
    // Where a place of the map shows, in the card's pixels.
    const float up_length = dot(card.up, card.up);
    const auto on_card = [&](const std::array<float, 3>& point) {
        const std::array from{
            point[0] - card.place[0], point[1] - card.place[1], point[2] - card.place[2]
        };
        return CardCorner{dot(from, card.right), dot(from, card.up) / up_length, 0};
    };
    std::vector<CardPiece> kept;
    for (std::size_t over = 0; over < axes.size(); ++over) {
        const std::size_t across_axis = axes[over];
        const std::size_t along_axis = axes[1 - over];
        const float step = card.toward[across_axis];
        if (std::abs(step) < facing)
            continue;
        const bool far_side = step > 0;
        const float place = !far_side ? 0 : over == 0 ? drawn.right : drawn.bottom;
        const int32_t count = cells[1 - over];
        // High ground is painted further up, so that the ground ends up to
        // this far from the painted row, to either side.
        const float lifted = over == 0 ? 0 : highest_ground * height_lift;
        // What lies along the edge between a piece and the camera, and
        // whether the piece shows above all the ground there.
        float first = std::numeric_limits<float>::infinity();
        float last = -first;
        float lowest = first;
        for (const auto& piece : pieces)
            for (std::size_t index = 0; index < piece.count; ++index) {
                const auto& corner = piece.corners[index];
                const auto point = card.at(corner.across, corner.above, 0);
                for (const float end : {place, place + lifted}) {
                    const float nearer = (end - point[across_axis]) / step;
                    const float along = point[along_axis] + card.toward[along_axis] * nearer;
                    first = std::min(first, along);
                    last = std::max(last, along);
                    lowest = std::min(lowest, point[1] + card.toward[1] * nearer);
                }
            }
        if (!(lowest < highest_ground))
            continue;
        // The end of the ground at a corner of the edge's cells. The cells
        // before the first and after the last stand for all that is beyond.
        const auto end_at = [&](int32_t corner) {
            constexpr float beyond = 8192;
            const int32_t along = std::clamp(corner, 0, count) * cell_edge;
            auto point =
                over == 0
                    ? std::
                          array{place, height_at(map, static_cast<int32_t>(place), along), static_cast<float>(along)}
                    : ground_end(map, along, place, far_side);
            if (corner < 0)
                point[along_axis] -= beyond;
            else if (corner > count)
                point[along_axis] += beyond;
            return on_card(point);
        };
        // Past an end where the next edge faces the camera too, that edge cuts.
        const float turn = card.toward[along_axis];
        const auto next_edge_cuts = [&](int32_t cell) {
            return (cell < 0 && turn < -facing) || (cell >= count && turn > facing);
        };
        const auto cell_of = [&](float along, int32_t more) {
            return std::clamp(
                static_cast<int32_t>(
                    std::clamp(std::floor(along / cell_edge), -1.0F, static_cast<float>(count))
                ) + more,
                -1,
                count
            );
        };
        const int32_t low = cell_of(first, -1);
        const int32_t high = cell_of(last, 1);
        // From left to right as the edge shows.
        const int32_t ahead = card.right[along_axis] > 0 ? 1 : -1;
        const int32_t begin = ahead > 0 ? low : high;
        const int32_t finish = ahead > 0 ? high : low;
        kept.clear();
        float start = -std::numeric_limits<float>::infinity();
        for (int32_t cell = begin;; cell += ahead) {
            const auto left = end_at(ahead > 0 ? cell : cell + 1);
            const auto right = end_at(ahead > 0 ? cell + 1 : cell);
            const float stop = std::max(start, right.across);
            const float width = right.across - left.across;
            for (const auto& piece : pieces) {
                auto part = piece;
                if (cell != begin)
                    part = cut_piece(part, [&](const CardCorner& corner) {
                        return corner.across - start;
                    });
                if (cell != finish)
                    part = cut_piece(part, [&](const CardCorner& corner) {
                        return stop - corner.across;
                    });
                if (width > 0 && !next_edge_cuts(cell))
                    part = cut_piece(part, [&](const CardCorner& corner) {
                        const float share = (corner.across - left.across) / width;
                        return corner.above - std::lerp(left.above, right.above, share);
                    });
                if (shows(part))
                    kept.push_back(part);
            }
            start = stop;
            if (cell == finish)
                break;
        }
        pieces.swap(kept);
    }
}

/// Where the ground behind a model or card point is painted on the map.
std::array<float, 2> fog_place(
    const TerrainGrid& map,
    const std::array<float, 3>& toward,
    float ground,
    const std::array<float, 3>& point
) {
    const float rise = toward[1];
    if (!(rise > 0))
        return {point[0], point[2] - point[1] * height_lift};
    // The ground there is as high as at the object's place, or as it is where
    // the last try found it.
    constexpr int tries = 3;
    std::array<float, 2> behind{};
    for (int attempt = 0; attempt < tries; ++attempt) {
        const float back = std::max(0.0F, point[1] - ground) / rise;
        behind = {point[0] - toward[0] * back, point[2] - toward[2] * back};
        const auto found = drawn_ground(map, behind[0], behind[1]);
        if (!found || *found == ground)
            break;
        ground = *found;
    }
    return {behind[0], behind[1] - ground * height_lift};
}

/// Returns the painted place of the ground a point of a card shows before.
std::array<float, 2>
fog_place(const TerrainGrid& map, const SceneryCard& card, const CardCorner& corner) {
    const auto point = card.at(corner.across, corner.above, corner.nearer);
    return fog_place(map, card.toward, card.place[1], point);
}

/// The fog on a point of a card, as the ground's (GroundFog), and how bright
/// it leaves the point.
struct CardFog {
    float brightness{1};
    GroundFog ground{};
};

/// Returns the fog on a point of a card. Nothing shows before ground nobody
/// has seen, as from above. What stands where the player sees is no darker
/// than its place.
///
/// @param in the frame
/// @param card the card
/// @param corner the point
CardFog card_fog(const Inputs& in, const SceneryCard& card, const CardCorner& corner) {
    if (!in.sight.mapping && !in.sight.line_of_sight)
        return {};
    const auto strength = fog_strength(in.fog, in.sight);
    const auto level = [&](float x, float y, float known) {
        return known > 0 ? brightness_at(in, x, y) / known : 0.0F;
    };
    const auto [x, y] = fog_place(*in.map, card, corner);
    const float known = brightness_at(in.sight, x, y, 1);
    float light = level(x, y, known);
    if (corner.above > 0) {
        const float place_y = card.place[2] - card.place[1] * height_lift;
        light = std::max(
            light, level(card.place[0], place_y, brightness_at(in.sight, card.place[0], place_y, 1))
        );
    }
    light = std::min(light, 1.0F);
    const float brightness = known * light;
    if (!strength.greys)
        return {brightness, {brightness, 0}};
    return {
        brightness,
        {known, known > 0 ? std::clamp((1 - light) / (1 - strength.unseen), 0.0F, 1.0F) : 0}
    };
}

/// Tells whether the fog is not the same all over a card.
bool uneven_fog(const Inputs& in, const SceneryCard& card, std::span<const CardPiece> pieces) {
    if (pieces.empty() || (!in.sight.mapping && !in.sight.line_of_sight))
        return false;
    constexpr float infinity = std::numeric_limits<float>::infinity();
    std::array<float, 2> least{infinity, infinity};
    std::array<float, 2> most{-infinity, -infinity};
    for (const auto& piece : pieces)
        for (std::size_t index = 0; index < piece.count; ++index) {
            const auto place = fog_place(*in.map, card, piece.corners[index]);
            for (std::size_t axis = 0; axis < place.size(); ++axis) {
                least[axis] = std::min(least[axis], place[axis]);
                most[axis] = std::max(most[axis], place[axis]);
            }
        }
    return uneven_fog(in, least, most);
}

/// Cuts pieces into squares small enough for the fog to change across each
/// as it does on the ground.
void split_for_fog(std::vector<CardPiece>& pieces) {
    constexpr float square = cell_edge / 2;
    std::vector<CardPiece> kept;
    for (const auto& piece : pieces) {
        const auto corners = std::span(piece.corners).first(piece.count);
        const auto [lowest, highest] = std::ranges::minmax(corners, {}, &CardCorner::above);
        const auto [leftmost, rightmost] = std::ranges::minmax(corners, {}, &CardCorner::across);
        for (float row = std::floor(lowest.above / square) * square; row < highest.above;
             row += square) {
            auto band = cut_piece(piece, [&](const CardCorner& at) { return at.above - row; });
            band = cut_piece(band, [&](const CardCorner& at) { return row + square - at.above; });
            if (!shows(band))
                continue;
            for (float column = std::floor(leftmost.across / square) * square;
                 column < rightmost.across;
                 column += square) {
                auto part =
                    cut_piece(band, [&](const CardCorner& at) { return at.across - column; });
                part = cut_piece(part, [&](const CardCorner& at) {
                    return column + square - at.across;
                });
                if (shows(part))
                    kept.push_back(part);
            }
        }
    }
    pieces.swap(kept);
}

/// Returns how many rows of a picture show below its place, down to the last
/// with a pixel of it: less than none for a picture that ends above.
int32_t picture_foot(const SpriteDraw& sprite, const SpriteArt& frame) {
    for (int32_t row = frame.height; row > 0; --row) {
        const auto first =
            static_cast<std::size_t>(row - 1) * static_cast<std::size_t>(frame.width);
        for (int32_t column = 0; column < frame.width; ++column)
            if (covers(sprite, first + static_cast<std::size_t>(column)))
                return row - frame.origin_y;
    }
    return 0;
}

/// Returns the lowest foot of all layers together and whether the picture
/// covers its anchor or the column below it. A window leaves the foot in
/// place, but ground seen through an open arch cannot lift the arch.
///
/// @param in the frame
/// @param index one of the pictures, in WorldDrawList::sprites
/// @param[in,out] feet the feet found so far, by the picture's art
std::pair<int32_t, bool>
scenery_foot(const Inputs& in, std::size_t index, std::unordered_map<const void*, int32_t>& feet) {
    const auto& sprites = in.frame->sprites;
    const auto& place = *sprites[index].world_position;
    const auto together = [&](const SpriteDraw& other) {
        return other.grounded && other.world_position && other.world_position->x == place.x &&
               other.world_position->y == place.y && other.world_position->z == place.z;
    };
    std::size_t first = index;
    while (first > 0 && together(sprites[first - 1]))
        --first;
    std::optional<int32_t> lowest;
    bool supported = false;
    for (std::size_t at = first; at < sprites.size() && together(sprites[at]); ++at) {
        const auto& sprite = sprites[at];
        const auto art = art_of(sprite);
        if (!art || sprite.terrain_decal || sprite.shadow)
            continue;
        const void* key = sprite.frame != nullptr ? static_cast<const void*>(sprite.frame)
                                                  : static_cast<const void*>(sprite.packed);
        auto [found, fresh] = feet.try_emplace(key, 0);
        if (fresh)
            found->second = picture_foot(sprite, *art);
        lowest = std::max(lowest.value_or(found->second), found->second);
        if (!supported && art->origin_x >= 0 && art->origin_x < art->width) {
            for (int32_t row = std::max(0, art->origin_y); row < art->height; ++row) {
                const auto first_texel = static_cast<std::size_t>(row) * art->width;
                if (covers(sprite, first_texel + art->origin_x)) {
                    supported = true;
                    break;
                }
            }
        }
    }
    return {lowest.value_or(0), supported};
}

/// Returns the card an effect or scenery facing the camera is drawn on.
///
/// @param sprite the sprite, which has a place in the world
/// @param frame its picture's size
/// @param basis the camera's axes
/// @param raised how far up the card the picture is moved
/// @return the card
SceneryCard facing_card(
    const SpriteDraw& sprite, const SpriteArt& frame, const StandingAxes& basis, float raised = 0
) {
    const float scale = sprite.effect_scale;
    return {
        {sprite.world_position->x / fixed_scale,
         sprite.world_position->y / fixed_scale,
         sprite.world_position->z / fixed_scale},
        basis.right,
        basis.up,
        basis.toward,
        -frame.origin_x * scale,
        (frame.width - frame.origin_x) * scale,
        (frame.origin_y - frame.height) * scale + raised,
        frame.origin_y * scale + raised
    };
}

/// Bounds of the texels a flash can light, as the atlas holds its picture
/// (packed_edge). A round flash leaves much of its rectangle clear,
/// especially along the edges that cost cuts.
struct FlashInk {
    static constexpr int bands = 16;

    struct Band {
        int left{std::numeric_limits<int>::max()};
        int right{};
    };

    std::array<Band, bands> rows{};
};

/// Find the occupied columns in each band once per picture in the pass.
/// Keep even the weakest row and let the material decide its strength.
///
/// @param scene the frame, for how much it reduces its pictures
/// @param sprite the flash
/// @return the bounds, in texels of the atlas
FlashInk flash_ink(const Scene& scene, const SpriteDraw& sprite) {
    const auto& art = *sprite.frame;
    const int packed_height = static_cast<int>(packed_edge(scene, art.height));
    FlashInk ink;
    for (int y = 0; y < art.height; ++y) {
        auto& band = ink.rows[(y >> scene.coarseness) * FlashInk::bands / packed_height];
        const auto lit = [&](int x) {
            const auto pixel = std::size_t(y) * art.width + x;
            if (!covers(sprite, pixel))
                return false;
            const int row = art.pixels[pixel] - present::shade_ramp_base;
            return row >= 0 && row < present::ramp_table_rows;
        };
        int x = 0;
        while (x < band.left && x < art.width && !lit(x))
            ++x;
        band.left = std::min(band.left, x);
        x = art.width;
        while (x > band.right && !lit(x - 1))
            --x;
        band.right = x;
    }
    for (auto& band : ink.rows) {
        band.left >>= scene.coarseness;
        band.right = static_cast<int>(packed_edge(scene, static_cast<uint32_t>(band.right)));
    }
    return ink;
}

/// Lights the ground round an explosion with its flash. The flash is laid on
/// the ground along the camera's view, not down from above, so that from
/// every side it is as round as it is painted and lies about its fireball,
/// however high that is. Ground that rises between the camera and the blast
/// is not lit: it hides the blast.
///
/// @param in the frame
/// @param[in,out] pass the pass of the cards laid on the ground
/// @param rect the flash's place in the atlas
/// @param card the card the flash would stand on
/// @param opacity how strong the flash is
/// @param nearer how far over the ground, towards the camera, it lies
/// @param ink the mask's occupied columns, or none for a packed picture
void flash_on_ground(
    const Inputs& in,
    Pass& pass,
    const AtlasRect& rect,
    const SceneryCard& card,
    float opacity,
    float nearer,
    const FlashInk* ink
) {
    constexpr float highest_ground = 255;
    const auto& scene = pass.scene;
    const auto& map = *in.map;
    // The ground the card's corners can lie on, whatever its height.
    std::array<float, 2> least{
        std::numeric_limits<float>::infinity(), std::numeric_limits<float>::infinity()
    };
    std::array<float, 2> most{-least[0], -least[1]};
    for (const float across : {card.left, card.right_edge})
        for (const float above : {card.bottom, card.top}) {
            const auto corner = card.at(across, above, 0);
            for (const float ground : {0.0F, highest_ground}) {
                const float along = (ground - corner[1]) / card.toward[1];
                for (std::size_t axis = 0; axis < least.size(); ++axis) {
                    const float at = corner[axis * 2] + card.toward[axis * 2] * along;
                    least[axis] = std::min(least[axis], at);
                    most[axis] = std::max(most[axis], at);
                }
            }
        }
    const auto cell_before = [](float low, int32_t crop) {
        return std::max(
                   {0,
                    static_cast<int32_t>(std::floor(low / cell_edge)),
                    static_cast<int32_t>(std::floor(float(crop) / cell_edge))}
               ) *
               cell_edge;
    };
    const int32_t first_x = cell_before(least[0], in.left);
    const int32_t first_z = cell_before(least[1], in.top);
    const float last_x = std::min(
        {most[0],
         static_cast<float>(map.attribute_width * cell_edge),
         std::ceil(float(in.right) / cell_edge) * cell_edge}
    );
    const float last_z = std::min(
        {most[1],
         static_cast<float>(map.attribute_height * cell_edge),
         std::ceil(float(in.bottom + maximum_terrain_row_shift) / cell_edge) * cell_edge}
    );
    const float up_length =
        card.up[0] * card.up[0] + card.up[1] * card.up[1] + card.up[2] * card.up[2];
    const float texel_x = (card.right_edge - card.left) / rect.width;
    const float texel_y = (card.top - card.bottom) / rect.height;
    // The flash's edge reads its own texels, not the next picture's.
    constexpr float inside = 0.02F;
    // The light fades out over ground this much higher than the blast.
    const float highest_lit =
        std::max(card.right_edge - card.left, card.top - card.bottom) / 2 * card.toward[1];

    // Flashes need only the three coordinates of a ground point, even
    // where a cut interpolates a new corner.
    struct Point {
        float x, y, height;
    };

    const auto unseen = fog_strength(in.fog, in.sight).unseen;
    const bool clear = !in.sight.mapping && !in.sight.line_of_sight;
    const auto vertex_at = [&](const Point& p, bool& lit) {
        const auto at = card.at(p.x, p.y, p.height + nearer);
        const float rise = card.at(p.x, p.y, p.height)[1] - card.place[1];
        const float share = std::clamp(2 - 2 * rise / highest_lit, 0.0F, 1.0F);
        lit = share > 0;
        Vertex vertex{
            at[0],
            at[1],
            at[2],
            (rect.x + std::clamp((p.x - card.left) / texel_x, inside, rect.width - inside)) /
                scene.texture_width,
            (rect.y + std::clamp((card.top - p.y) / texel_y, inside, rect.height - inside)) /
                scene.texture_height,
            clear ? 1.0F : brightness_at(in.sight, at[0], at[2] - at[1] * height_lift, unseen),
            opacity * share
        };
        move_with_swells(in, vertex);
        return vertex;
    };
    // At a shallow angle the box for all possible heights can cover much
    // of the map. Test the cell on the card's axes before splitting it.
    // Across is independent of height. Above includes the full height range
    // of the four corners, which also contains a twisted cell's middle.
    for (int32_t z = first_z; z < last_z; z += cell_edge) {
        const float front = static_cast<float>(z) - card.place[2];
        const float back = static_cast<float>(z + cell_edge) - card.place[2];
        const float across_z = front * card.right[2];
        const float far_across_z = back * card.right[2];
        const float above_z = front * card.up[2];
        const float far_above_z = back * card.up[2];
        const float low_z = std::min(across_z, far_across_z);
        const float high_z = std::max(across_z, far_across_z);
        // Intersect this row with the strip between the card's sides.
        // Leave a cell for rounding. Nearly parallel sides need no division.
        int32_t start = first_x;
        float end = last_x;
        if (std::abs(card.right[0]) > 0.01F) {
            const float x0 = (card.left - high_z) / card.right[0] + card.place[0];
            const float x1 = (card.right_edge - low_z) / card.right[0] + card.place[0];
            start = cell_before(std::min(x0, x1) - cell_edge, first_x);
            end = std::min(last_x, std::max(x0, x1) + cell_edge);
        }
        // Retain the right two vertices for the next cell in this row.
        std::array<Vertex, 5> vertices{};
        std::array<bool, 5> lit{};
        int32_t adjoining = -1;
        for (int32_t x = start; x < end; x += cell_edge) {
            const float left = static_cast<float>(x) - card.place[0];
            const float right = static_cast<float>(x + cell_edge) - card.place[0];
            const float across_x = left * card.right[0];
            const float far_across_x = right * card.right[0];
            const float low = std::min(across_x, far_across_x) + low_z;
            const float high = std::max(across_x, far_across_x) + high_z;
            if (high < card.left || low > card.right_edge)
                continue;
            const float a = height_at(map, x, z);
            const float b = height_at(map, x + cell_edge, z);
            const float c = height_at(map, x + cell_edge, z + cell_edge);
            const float d = height_at(map, x, z + cell_edge);
            const auto above = [&](float horizontal, float height, float depth) {
                return (horizontal + (height - card.place[1]) * card.up[1] + depth) / up_length;
            };
            const float above_x = left * card.up[0];
            const float far_above_x = right * card.up[0];
            const float top = above(
                std::max(above_x, far_above_x),
                std::max({a, b, c, d}),
                std::max(above_z, far_above_z)
            );
            const float bottom = above(
                std::min(above_x, far_above_x),
                std::min({a, b, c, d}),
                std::min(above_z, far_above_z)
            );
            if (top < card.bottom || bottom > card.top)
                continue;
            if (ink) {
                // Include a texel on either side for the inset at the
                // card's edges and rounding in the atlas.
                const auto band = [&](float y) {
                    return static_cast<int>(std::clamp(
                        y * FlashInk::bands / rect.height, 0.0F, float(FlashInk::bands - 1)
                    ));
                };
                const int first = band((card.top - top) / texel_y - 1);
                const int last = band((card.top - bottom) / texel_y + 1);
                const float x0 = (low - card.left) / texel_x - 1;
                const float x1 = (high - card.left) / texel_x + 1;
                int row = first;
                for (; row <= last; ++row) {
                    const auto range = ink->rows[row];
                    if (range.left < range.right && x0 < range.right && x1 >= range.left)
                        break;
                }
                if (row > last)
                    continue;
            }
            ++pass.list.flash_cells;
            // A point of the ground on the card's axes: across, above, and in
            // the place of its height how far it lies towards the camera.
            const auto [points, indices] =
                cell_ground(map, x, z, [&](float dx, float dz, float height) {
                    const std::array from{
                        static_cast<float>(x) + dx - card.place[0],
                        height - card.place[1],
                        static_cast<float>(z) + dz - card.place[2]
                    };
                    const auto along = [&](const std::array<float, 3>& axis) {
                        return from[0] * axis[0] + from[1] * axis[1] + from[2] * axis[2];
                    };
                    return Point{along(card.right), along(card.up) / up_length, along(card.toward)};
                });
            // Inside the card every face can use the cell's own corners.
            // At its edge only cut faces along the sides they cross.
            const bool whole = low >= card.left && high <= card.right_edge &&
                               bottom >= card.bottom && top <= card.top;
            std::array<unsigned, 5> outside{};
            const std::size_t count = indices.size() == 6 ? 4 : 5;
            if (!whole) {
                for (std::size_t n = 0; n < count; ++n) {
                    const auto& p = points[n];
                    outside[n] = (p.x < card.left ? 1U : 0U) | (p.x > card.right_edge ? 2U : 0U) |
                                 (p.y < card.bottom ? 4U : 0U) | (p.y > card.top ? 8U : 0U);
                }
            }
            if (x == adjoining) {
                vertices[0] = vertices[1];
                vertices[3] = vertices[2];
                lit[0] = lit[1];
                lit[3] = lit[2];
            }
            for (std::size_t n = 0; n < count; ++n) {
                if (outside[n])
                    continue;
                if (x != adjoining || (n != 0 && n != 3))
                    vertices[n] = vertex_at(points[n], lit[n]);
            }
            adjoining = whole ? x + cell_edge : -1;
            for (std::size_t first = 0; first < indices.size(); first += 3) {
                const auto i = indices[first];
                const auto j = indices[first + 1];
                const auto k = indices[first + 2];
                const unsigned edges = outside[i] | outside[j] | outside[k];
                if (!edges) {
                    if (lit[i] || lit[j] || lit[k]) {
                        auto& out = listing(pass, 3);
                        out.push_back(vertices[i]);
                        out.push_back(vertices[j]);
                        out.push_back(vertices[k]);
                    }
                    continue;
                }
                if (outside[i] & outside[j] & outside[k])
                    continue;
                GroundPiece<Point> clipped{{points[i], points[j], points[k]}, 3};
                if (edges & 1U)
                    clipped = clip_ground_fixed(clipped, true, card.left, true);
                if (edges & 2U)
                    clipped = clip_ground_fixed(clipped, true, card.right_edge, false);
                if (edges & 4U)
                    clipped = clip_ground_fixed(clipped, false, card.bottom, true);
                if (edges & 8U)
                    clipped = clip_ground_fixed(clipped, false, card.top, false);
                if (clipped.count < 3)
                    continue;
                // Only a lit fan counts against the geometry budget.
                bool any = false;
                std::array<Vertex, 8> corners{};
                for (std::size_t n = 0; n < clipped.count; ++n) {
                    bool bright = false;
                    corners[n] = vertex_at(clipped.points[n], bright);
                    any = any || bright;
                }
                if (any)
                    polygon(pass, std::span(corners).first(clipped.count));
            }
        }
    }
}

/// Finds how far towards the camera each effect's card is moved
/// (PassLists::effect_steps). It shows where it did: the camera has no
/// perspective.
///
/// An explosion is a ball of fire, whose front its card stands at: clear of
/// what stands in the ball, and out of the ground its lower half would lie
/// in. The effects drawn over it, its smoke above all, move with it. A flash
/// laid on the ground is moved clear of the ground, and each clear of the one
/// before it, whose light it adds to. The fire of a feature that is destroyed
/// is moved out of the ground alone. Nothing is moved through a hill that
/// hides its place.
///
/// @param in the frame
/// @param[in,out] passes the frame's passes, which keep the steps
void step_effects(const Inputs& in, PassLists& passes) {
    // Smoke is moved no more than this many explosions ask for.
    constexpr std::size_t most_explosions = 512;
    auto& steps = passes.effect_steps;
    steps.clear();
    const auto basis = standing_axes(in.view_direction);
    if (!(basis.toward[1] > 0))
        return;

    struct Drawn {
        float across{};
        float above{};
        float reach{};
        float nearer{};
    };

    std::vector<Drawn> explosions;
    const auto& sprites = in.frame->sprites;
    const auto lights = flash_sprites(*in.frame);
    // The depths of a large map are kept to about a hundredth of a pixel.
    constexpr float flash_over_ground = 0.5F;
    constexpr float flash_over_flash = 0.125F;
    std::vector<Drawn> flashes;
    for (std::size_t index = 0; index < sprites.size(); ++index) {
        const auto& sprite = sprites[index];
        const auto art = art_of(sprite);
        if (!art || !sprite.world_position)
            continue;
        const bool light = lights[index];
        const bool fire = sprite.on_map && sprite.one_card;
        if (!light && !fire &&
            (sprite.on_map || sprite.shadow || sprite.terrain_decal ||
             sprite.world_position->y / fixed_scale < sea_level(in)))
            continue;
        const bool ball = !light && sprite.explosion && sprite.surface_effect;
        if (!light && !ball && !fire && explosions.empty())
            continue;
        const auto card = facing_card(sprite, *art, basis);
        const auto along = [&card](const std::array<float, 3>& axis) {
            return card.place[0] * axis[0] + card.place[1] * axis[1] + card.place[2] * axis[2];
        };
        Drawn drawn{
            along(basis.right),
            along(basis.up),
            std::max({-card.left, card.right_edge, -card.bottom, card.top}),
            along(basis.toward)
        };
        const auto overlaps = [&drawn](const Drawn& other) {
            return std::abs(other.across - drawn.across) < other.reach + drawn.reach &&
                   std::abs(other.above - drawn.above) < other.reach + drawn.reach;
        };
        float step = 0;
        if (light) {
            // Laid on the ground, a flash is nearer by its step alone.
            drawn.nearer = flash_over_ground;
            for (const auto& other : flashes)
                if (overlaps(other))
                    drawn.nearer = std::max(drawn.nearer, other.nearer + flash_over_flash);
            steps.resize(sprites.size());
            steps[index] = drawn.nearer;
            if (flashes.size() < most_explosions)
                flashes.push_back(drawn);
            continue;
        }
        if (ball || fire) {
            if (ball)
                step = drawn.reach;
            auto moved = card;
            // Ground that rises towards the camera asks for more, seldom twice.
            constexpr int most_tries = 4;
            for (int tries = 0; tries < most_tries; ++tries) {
                moved.place = card.at(0, 0, step);
                float under = 0;
                // A slope steeper than the card reaches over its upper half.
                for (const float above :
                     {card.bottom, card.bottom * 0.5F, 0.0F, card.top * 0.5F, card.top})
                    for (const float across :
                         {card.left,
                          card.left * 0.5F,
                          0.0F,
                          card.right_edge * 0.5F,
                          card.right_edge})
                        under = std::max(under, out_of_ground(*in.map, moved, across, above));
                if (!(under > 0))
                    break;
                step += under;
            }
        }
        // What is drawn after an explosion it overlaps shows over it.
        constexpr float over = 0.05F;
        if (!fire)
            for (const auto& other : explosions)
                if (overlaps(other))
                    step = std::max(step, other.nearer + over - drawn.nearer);
        if (step > 0)
            step = way_before_hill(*in.map, card, step);
        if (step > 0) {
            steps.resize(sprites.size());
            steps[index] = step;
        }
        if (ball && explosions.size() < most_explosions) {
            drawn.nearer += step;
            explosions.push_back(drawn);
        }
    }
}

/// Tells whether a card may show below an edge of the map that faces the
/// camera (cut_at_map_edges): one whose foot is painted well inside the
/// ground does not.
bool nears_map_edge(const Inputs& in, const SceneryCard& card) {
    constexpr float highest_ground = 255;
    constexpr float least_rise = 0.05F;
    const float extent = std::max({-card.left, card.right_edge, -card.bottom, card.top});
    const float reach = extent + (extent + std::max(card.place[1], highest_ground)) /
                                     std::max(card.toward[1], least_rise);
    const auto drawn = drawn_map(in);
    return card.place[0] < reach || card.place[2] < reach || card.place[0] > drawn.right - reach ||
           card.place[2] > drawn.bottom - reach;
}

/// The wall nearest the viewer can project through an overlapping
/// crown when the depth buffer takes over from the order of the pictures.
struct BuildingFront {
    PaintedBox bounds;
    float nearest{};
};

/// Returns the extent of the visible pieces from the south or north.
/// Measuring from the north reverses the rows of the straight view.
BuildingFront building_front(
    const present::scene::Frame& frame, const present::scene::MeshDraw& mesh, float side
) {
    constexpr float far = std::numeric_limits<float>::infinity();
    BuildingFront front{{far, far, -far, -far}, -far};
    for (const auto& piece : present::scene::pieces_of(frame, mesh)) {
        if (!(piece.flags & present::scene::piece_visible))
            continue;
        for (const auto& point : piece.points) {
            const float x = (float(mesh.position.x) + point.x) / fixed_scale;
            const float z = side * (float(mesh.position.z) - point.z) / fixed_scale;
            const float y = z - (float(mesh.position.y) + point.y) * height_lift / fixed_scale;
            front.bounds.left = std::min(front.bounds.left, x);
            front.bounds.right = std::max(front.bounds.right, x);
            front.bounds.top = std::min(front.bounds.top, y);
            front.bounds.bottom = std::max(front.bounds.bottom, y);
            front.nearest = std::max(front.nearest, z);
        }
    }
    return front;
}

/// Keeps the crown ahead of protruding pieces of a building behind it.
/// The correction is along the line of sight and disappears side on.
float crown_depth(
    const TerrainGrid& map,
    const SceneryCard& card,
    std::span<const BuildingFront> buildings,
    float side
) {
    const float x = card.place[0];
    const float z = card.place[2] * side;
    const float y = z - card.place[1] * height_lift;
    float forward = 0;
    for (const auto& building : buildings) {
        const auto& box = building.bounds;
        if (box.right <= x + card.left || box.left >= x + card.right_edge ||
            box.bottom <= y - card.top || box.top >= y - card.bottom)
            continue;
        forward = std::max(forward, building.nearest - z);
    }
    const float reach = std::hypot(card.toward[0], card.toward[2]);
    if (forward <= 0 || reach == 0)
        return 0;
    return way_before_hill(
        map, card, (forward + ground_clearance) * std::abs(card.toward[2]) / (reach * reach)
    );
}

/// Lifts sprites into upright cutouts preserving their classic pixel placement.
///
/// @param in the frame
/// @param[in,out] pass the pass of the cards laid on the ground, or of
///     those standing up
/// @param ground_pass the cards laid on the ground, rather than those
///     standing up
/// @param first the first card listed, in WorldDrawList::sprites
/// @param last the card after the last
void sprites(const Inputs& in, Pass& pass, bool ground_pass, std::size_t first, std::size_t last) {
    auto& scene = pass.scene;
    // Frame pixels and palette are immutable during this pass; the cache never
    // survives a build, so animated or recoloured frames are hashed again.
    std::map<
        std::pair<const formats::gaf::RenderedFrame*, const PaletteBytes*>,
        std::array<std::optional<AtlasRect>, 4>>
        prepared;
    std::unordered_map<const present::scene::PackedPicture*, std::optional<AtlasRect>> packed;
    std::unordered_map<const uint8_t*, std::optional<AtlasRect>> given_places;
    std::unordered_map<const formats::gaf::RenderedFrame*, FlashInk> flash_masks;
    std::unordered_map<const formats::gaf::RenderedFrame*, std::optional<AtlasRect>> grey_frames;
    // The ground is cut and stays as it is for the whole pass.
    GroundIndices own_ground;
    GroundIndices& ground_indices = pass.shared_ground ? *pass.shared_ground : own_ground;
    std::vector<CardPiece> pieces;
    std::unordered_map<const void*, int32_t> feet;
    const auto turn = picture_turn(in.view_direction);
    const auto light_masks = flash_sprites(*in.frame);
    std::vector<bool> blended_sprites(in.frame->sprites.size());
    // From the north it is the later buildings that lie behind the tree.
    const float side = turn.down[1] < 0 ? -1.0F : 1.0F;
    std::vector<BuildingFront> buildings;
    std::vector<std::size_t> preceding;
    for (const auto& draw : in.frame->draws) {
        using Kind = present::scene::DrawKind;
        if (!ground_pass && draw.kind == Kind::model && draw.index < in.frame->meshes.size()) {
            const auto& mesh = in.frame->meshes[draw.index];
            if (mesh.drawn && mesh.layered && mesh.structure) {
                if (buildings.empty())
                    preceding.resize(in.frame->sprites.size());
                buildings.push_back(building_front(*in.frame, mesh, side));
            }
        }
        if (!buildings.empty() &&
            (draw.kind == Kind::sprite || draw.kind == Kind::blended_sprite) &&
            draw.index < preceding.size())
            preceding[draw.index] = buildings.size();
        if (draw.index >= light_masks.size())
            continue;
        if (draw.kind == present::scene::DrawKind::blended_sprite)
            blended_sprites[draw.index] = true;
    }
    for (std::size_t index = first; index < last; ++index) {
        begin_draw(pass, index);
        const auto& sprite = in.frame->sprites[index];
        const bool light_mask = light_masks[index];
        if (!sprite_drawn(in, sprite, light_mask, ground_pass))
            continue;
        const auto frame = *art_of(sprite);
        const int32_t x = in.frame->view.camera_x + sprite.place.x;
        const int32_t y = in.frame->view.camera_y + sprite.place.y;
        const bool submerged_effect = sprite.world_position && !sprite.on_map &&
                                      sprite.world_position->y / fixed_scale < sea_level(in);
        constexpr unsigned shadow_material = 1;
        constexpr unsigned light_material = 2;
        const unsigned variant =
            (sprite.shadow ? shadow_material : 0) | (light_mask ? light_material : 0);
        const auto& palette = colours_of(scene, sprite.use, sprite.colour_set).palette;
        const auto given =
            sprite.shadow || light_mask ? present::materials::Picture{} : given_picture(in, sprite);
        std::optional<AtlasRect> own_place;
        if (given.width != 0) {
            auto& place = given_places[given.pixels.data()];
            if (!place)
                place = replacement_material(
                    pass,
                    given.width,
                    given.height,
                    given.pixels,
                    mix_bytes(
                        mix_word(mix_word(hash_start, given.width), given.height), given.pixels
                    )
                );
            own_place = place;
        }
        auto& cached = own_place                 ? own_place
                       : sprite.frame != nullptr ? prepared[{sprite.frame, &palette}][variant]
                                                 : packed[sprite.packed];
        if (!cached && sprite.frame == nullptr) {
            cached = packed_material(in, pass, *sprite.packed);
            if (!cached)
                continue;
        }
        const uint64_t effect = !cached && sprite.world_position && !sprite.on_map &&
                                        !sprite.shadow &&
                                        index < scene.passes.effect_materials.size()
                                    ? scene.passes.effect_digests[index]
                                    : 0;
        if (effect != 0)
            cached = scene.passes.effect_materials[index];
        const bool prepared_effect = cached && effect != 0;
        if (!cached)
            cached = material(
                pass,
                palette,
                sprite.frame->width,
                sprite.frame->height,
                sprite.frame->pixels,
                sprite.frame->coverage,
                sprite.frame->transparency_index,
                sprite.shadow ? Fog::black : Fog::seen,
                light_mask,
                in.frame->flash_strength,
                false,
                sprite.shadow                             ? bench_timers::MaterialKind::shadow
                : light_mask                              ? bench_timers::MaterialKind::light
                : sprite.world_position && !sprite.on_map ? bench_timers::MaterialKind::effect
                                                          : bench_timers::MaterialKind::scenery
            );
        // Whether the frame's rows held the effect or not, they may in the
        // frame that asks for it again.
        if (prepared_effect)
            pass.list.used.push_back(
                {effect, sprite.frame->width, sprite.frame->height, MaterialUseKind::effect}
            );
        else if (effect != 0)
            pass.list.used.back().kind = MaterialUseKind::effect;
        const auto rect = *cached;
        // How much of what is behind it the picture covers: its own strength,
        // or half for one mixed with what is under it where the game gives
        // it no other.
        const bool half =
            blended_sprites[index] && in.profile != nullptr && in.profile->turned_blends_half;
        const float strength = sprite.opacity
                                   ? present::blend_strength(*sprite.opacity, in.blend_steps)
                               : half ? 0.5F
                                      : 1.0F;
        // Scenery keeps its colours under the water. An opaque frame also
        // greys with the ground; a blended frame does not, as the classic
        // view leaves a blended feature's fog to the cell it is drawn in.
        const bool scenery = sprite.on_map && !sprite.shadow && !light_mask;
        const bool ground_fog = scenery && !blended_sprites[index] && sprite.frame != nullptr &&
                                given.width == 0 && fog_strength(in.fog, in.sight).greys;
        std::optional<AtlasRect> grey_rect;
        if (ground_fog) {
            auto& cached_grey = grey_frames[sprite.frame];
            if (!cached_grey)
                cached_grey = material(
                    pass,
                    scene.terrain_grey_palette,
                    sprite.frame->width,
                    sprite.frame->height,
                    sprite.frame->pixels,
                    sprite.frame->coverage,
                    sprite.frame->transparency_index,
                    Fog::seen,
                    false,
                    FlashStrength::full,
                    false,
                    bench_timers::MaterialKind::scenery
                );
            grey_rect = cached_grey;
        }
        if (ground_pass) {
            if (sprite.shadow && shadow_level(in) == 0)
                continue;
            const float opacity =
                sprite.shadow ? 0.5F * std::min(shadow_level(in), model::shadow_full_level) /
                                    model::shadow_full_level
                              : strength;
            if (light_mask && sprite.world_position)
                if (const auto axes = standing_axes(in.view_direction); axes.toward[1] > 0) {
                    const FlashInk* ink = nullptr;
                    if (sprite.frame && sprite.effect_scale > 0) {
                        auto [entry, fresh] = flash_masks.try_emplace(sprite.frame);
                        if (fresh)
                            entry->second = flash_ink(scene, sprite);
                        ink = &entry->second;
                    }
                    flash_on_ground(
                        in,
                        pass,
                        rect,
                        facing_card(sprite, frame, axes),
                        opacity,
                        index < scene.passes.effect_steps.size() ? scene.passes.effect_steps[index]
                                                                 : 0.0F,
                        ink
                    );
                    ++pass.list.drawn;
                    continue;
                }
            decal(
                in,
                pass,
                rect,
                (sprite.world_position ? sprite.world_position->x / fixed_scale : x) -
                    frame.origin_x,
                (sprite.world_position
                     ? (sprite.world_position->z - sprite.world_position->y * height_lift) /
                           fixed_scale
                     : y) -
                    frame.origin_y,
                opacity,
                sprite.shadow,
                sprite.world_position ? &*sprite.world_position : nullptr,
                1,
                false,
                false,
                scenery,
                grey_rect ? &*grey_rect : nullptr,
                {static_cast<float>(frame.width), static_cast<float>(frame.height)},
                sprite.terrain_decal || sprite.grounded,
                sprite.grounded ? &turn : nullptr
            );
            ++pass.list.drawn;
            continue;
        }
        const float ground = height_at(*in.map, x, y);
        const float origin_x = sprite.world_position ? sprite.world_position->x / fixed_scale : x;
        const float origin_h =
            sprite.world_position ? sprite.world_position->y / fixed_scale : ground;
        const float origin_z = sprite.world_position ? sprite.world_position->z / fixed_scale
                                                     : y + ground * height_lift;
        // Effects face the camera at their actual altitude. Scenery keeps its upright card.
        const auto basis = standing_axes(in.view_direction);
        const auto& right = basis.right;
        const auto& up = basis.up;
        // An explosion is moved out of the ground towards the camera, any
        // other effect up from it.
        const float step =
            index < scene.passes.effect_steps.size() ? scene.passes.effect_steps[index] : 0.0F;
        const float surface_lift = sprite.surface_effect && !sprite.explosion &&
                                           sprite.world_position && !submerged_effect && step == 0
                                       ? surface_effect_lift(
                                             scene,
                                             pass.ground,
                                             ground_indices,
                                             pass.ground_lock,
                                             sprite,
                                             origin_x,
                                             origin_h,
                                             origin_z,
                                             right,
                                             up
                                         )
                                       : 0;
        // A pack's picture may have more texels than the box it is drawn over,
        // and a reduced one has fewer.
        const float texels_across = float(rect.width) / frame.width;
        const float texels_down = float(rect.height) / frame.height;
        const auto& toward = basis.toward;
        const bool stands = sprite.grounded && sprite.world_position;
        // The picture keeps its size, and the ground does not: its foot goes
        // where the ground under it goes, as its shadow does.
        float raised = 0;
        if (stands && !sprite.one_card) {
            const auto [rows, supported] = scenery_foot(in, index, feet);
            const float foot = rows * sprite.effect_scale;
            raised = foot * (1 - ground_foreshortening(toward));
            if (supported && foot != 0) {
                // The placed height can differ from the ground at the anchor.
                // Only the slope beyond those two heights moves the picture.
                const float base = drawn_ground(*in.map, origin_x, origin_z).value_or(origin_h);
                const auto under = drawn_ground(
                    *in.map, origin_x + turn.down[0] * foot, origin_z + turn.down[1] * foot
                );
                const float height = under.value_or(origin_h);
                const auto [low, high] = std::minmax(base, origin_h);
                const float rise = height - std::clamp(height, low, high);
                const float vertical =
                    std::hypot(toward[0], toward[2]) * std::sqrt(1 + height_lift * height_lift);
                raised += rise * vertical;
            }
        }
        const auto vertex = [&](float box_x, float box_y, float nearer = 0) {
            const float across = (box_x - frame.origin_x) * sprite.effect_scale;
            const float above = (frame.origin_y - box_y) * sprite.effect_scale + raised;
            float dx = box_x * texels_across;
            float dy = box_y * texels_down;
            if (stands && !sprite.one_card) {
                dx = scenery_texel(dx, rect.width);
                dy = scenery_texel(dy, rect.height);
            }
            const bool facing = sprite.world_position.has_value() && (!sprite.on_map || stands);
            const float sample_x =
                sprite.soft_effect ? std::clamp(dx, 0.5F, float(rect.width) - 0.5F) : dx;
            const float sample_y =
                sprite.soft_effect ? std::clamp(dy, 0.5F, float(rect.height) - 0.5F) : dy;
            Vertex result{
                origin_x + (facing ? right[0] * across + up[0] * above : across) +
                    toward[0] * nearer,
                origin_h + surface_lift + (facing ? up[1] * above : above / height_lift) +
                    toward[1] * nearer,
                origin_z + (facing ? right[2] * across + up[2] * above : 0) + toward[2] * nearer,
                (rect.x + (sprite.soft_effect || submerged_effect ? sample_x : dx)) /
                    scene.texture_width,
                (rect.y + (sprite.soft_effect || submerged_effect ? sample_y : dy)) /
                    scene.texture_height,
                brightness_at(in, static_cast<float>(x), static_cast<float>(y)),
                sprite.effect_opacity * strength
            };
            if ((sprite.soft_effect || submerged_effect) && !scenery)
                result.terrain_size = -1;
            if (submerged_effect) {
                // The event's depth, which the water tints the whole halo by;
                // an explosion keeps its colours, as the game draws it, so it
                // takes none.
                result.terrain_size = -5;
                result.terrain_x = sprite.explosion ? 0.0F : sea_level(in) - origin_h;
            } else if (scenery) {
                result.terrain_size = sprite.soft_effect ? -7.0F : -6.0F;
                if (ground_fog && grey_rect) {
                    result.terrain_x = (grey_rect->x + sample_x) / scene.texture_width;
                    result.terrain_y = (grey_rect->y + sample_y) / scene.texture_height;
                }
                if (ground_fog && grey_rect && (!stands || sprite.one_card)) {
                    // A card moved as one takes the fog of its place.
                    const float painted_x = sprite.one_card ? static_cast<float>(x) : result.x;
                    const float painted_y = sprite.one_card
                                                ? static_cast<float>(y)
                                                : result.z - result.height * height_lift;
                    result.brightness = brightness_at(in, painted_x, painted_y);
                    const auto ground = fog_of_ground(in, painted_x, painted_y, result.brightness);
                    result.terrain_known = ground.known;
                    result.terrain_grey = ground.grey;
                }
                if (!facing || stands)
                    move_with_swells(in, result);
            } else if (!facing) {
                move_with_swells(in, result);
            }
            return result;
        };
        if (stands && !sprite.one_card) {
            const float scale = sprite.effect_scale;
            const auto card = facing_card(sprite, frame, basis, raised);
            const auto walls = std::span(buildings);
            const auto count = preceding.empty() ? 0 : preceding[index];
            const auto behind = side > 0 ? walls.first(count) : walls.subspan(count);
            const float depth = crown_depth(*in.map, card, behind, side);
            stand_on_ground(*in.map, card, pieces);
            cut_at_map_edges(in, card, pieces);
            if (uneven_fog(in, card, pieces))
                split_for_fog(pieces);
            for (const auto& piece : pieces) {
                std::array<Vertex, std::tuple_size_v<decltype(piece.corners)>> shown{};
                bool known = false;
                for (std::size_t corner = 0; corner < piece.count; ++corner) {
                    const auto& at = piece.corners[corner];
                    // Rounding takes no corner past the picture's edge.
                    shown[corner] = vertex(
                        std::clamp(
                            at.across / scale + frame.origin_x,
                            0.0F,
                            static_cast<float>(frame.width)
                        ),
                        std::clamp(
                            frame.origin_y - (at.above - raised) / scale,
                            0.0F,
                            static_cast<float>(frame.height)
                        ),
                        at.nearer + depth
                    );
                    const auto fog = card_fog(in, card, at);
                    shown[corner].brightness = fog.brightness;
                    if (scenery) {
                        shown[corner].terrain_known = fog.ground.known;
                        shown[corner].terrain_grey = ground_fog ? fog.ground.grey : 0.0F;
                    }
                    known = known || shown[corner].brightness > 0;
                }
                // Nobody has seen what stands on unknown ground.
                if (known)
                    polygon(pass, std::span(shown).first(piece.count));
            }
            ++pass.list.drawn;
            continue;
        }
        const std::array corners{
            vertex(0, 0, step),
            vertex(static_cast<float>(frame.width), 0, step),
            vertex(static_cast<float>(frame.width), static_cast<float>(frame.height), step),
            vertex(0, static_cast<float>(frame.height), step)
        };
        if ((sprite.ends_with_map || sprite.one_card) && sprite.world_position)
            if (const auto card = facing_card(sprite, frame, basis); nears_map_edge(in, card)) {
                CardPiece whole{};
                whole.count = 4;
                whole.corners[0] = {card.left, card.top, step};
                whole.corners[1] = {card.right_edge, card.top, step};
                whole.corners[2] = {card.right_edge, card.bottom, step};
                whole.corners[3] = {card.left, card.bottom, step};
                pieces.assign(1, whole);
                cut_at_map_edges(in, card, pieces);
                const float scale = sprite.effect_scale;
                for (const auto& piece : pieces) {
                    std::array<Vertex, std::tuple_size_v<decltype(piece.corners)>> shown{};
                    for (std::size_t corner = 0; corner < piece.count; ++corner) {
                        const auto& at = piece.corners[corner];
                        shown[corner] = vertex(
                            at.across / scale + frame.origin_x,
                            frame.origin_y - at.above / scale,
                            at.nearer
                        );
                    }
                    polygon(pass, std::span(shown).first(piece.count));
                }
                ++pass.list.drawn;
                continue;
            }
        float low_brightness = corners[0].brightness;
        float high_brightness = low_brightness;
        for (const auto& point : corners) {
            low_brightness = std::min(low_brightness, point.brightness);
            high_brightness = std::max(high_brightness, point.brightness);
        }
        // A frame standing in even fog stays one card. A fog boundary splits
        // it on the map, as the ground under it is split.
        if (!ground_fog || high_brightness - low_brightness < 0.001F) {
            polygon(pass, corners);
        } else {
            const int fog_step = std::max(1, cell_edge / fog_divisions(in));
            for (int top_row = 0; top_row < frame.height; top_row += fog_step) {
                const int bottom_row = std::min(static_cast<int>(frame.height), top_row + fog_step);
                for (int left_column = 0; left_column < frame.width; left_column += fog_step) {
                    const int right_column =
                        std::min(static_cast<int>(frame.width), left_column + fog_step);
                    polygon(
                        pass,
                        std::array{
                            vertex(static_cast<float>(left_column), static_cast<float>(top_row)),
                            vertex(static_cast<float>(right_column), static_cast<float>(top_row)),
                            vertex(
                                static_cast<float>(right_column), static_cast<float>(bottom_row)
                            ),
                            vertex(static_cast<float>(left_column), static_cast<float>(bottom_row))
                        }
                    );
                }
            }
        }
        ++pass.list.drawn;
    }
}

/// Draws expanding rings and brief droplets from already visibility-gated weapon events.
void water_disturbances(const Inputs& in, Scene& scene) {
    if (in.water.detail <= 0 || in.water.ripples <= 0)
        return;
    constexpr uint32_t lifetime = renderer_water::lifetime_ticks;
    constexpr uint32_t segments = 24;
    constexpr float circle = 6.283185307F;
    std::size_t emitted{};
    const float intensity = std::clamp(in.water.ripples, 0.0F, 2.0F) * in.water.detail;
    for (auto event = in.water_disturbances.rbegin();
         event != in.water_disturbances.rend() && emitted < 32;
         ++event) {
        const auto age = in.tick - event->birth;
        if (age >= lifetime || water_depth(in, event->x, event->z) <= 0 ||
            fog_at(
                in.sight,
                static_cast<int32_t>(event->x),
                static_cast<int32_t>(event->z - sea_level(in) * height_lift)
            ) != Fog::seen)
            continue;
        ++emitted;
        const float strength = std::clamp(event->strength, 0.2F, 2.0F);
        const float remaining = 1 - static_cast<float>(age) / lifetime;
        const float opacity = std::min(0.7F, 0.32F * strength * intensity * remaining * remaining);
        const float radius = 2 + age * (0.45F + strength * 0.15F);
        const float width = 1.1F + strength * 0.55F;
        const auto point = [&](float x, float z, float height, float alpha) {
            Vertex vertex{};
            vertex.x = x;
            vertex.z = z;
            vertex.height = height;
            vertex.opacity = alpha;
            vertex.brightness = brightness_at(in, x, z - sea_level(in) * height_lift);
            vertex.terrain_size = -4;
            vertex.terrain_x = water_depth(in, x, z);
            return vertex;
        };
        const auto ring_point = [&](float angle, float distance, float alpha) {
            return point(
                event->x + std::cos(angle) * distance,
                event->z + std::sin(angle) * distance,
                sea_level(in) + 0.2F,
                alpha
            );
        };
        for (uint32_t segment = 0; segment < segments; ++segment) {
            const float a = circle * segment / segments;
            const float b = circle * (segment + 1) / segments;
            for (const float side : {-1.0F, 1.0F}) {
                const auto inner_a = ring_point(a, radius, opacity);
                const auto inner_b = ring_point(b, radius, opacity);
                const auto outer_a = ring_point(a, std::max(0.0F, radius + side * width), 0);
                const auto outer_b = ring_point(b, std::max(0.0F, radius + side * width), 0);
                wet_polygon(scene, {inner_a, inner_b, outer_a});
                wet_polygon(scene, {outer_a, inner_b, outer_b});
            }
        }
        if (age >= 16 || event->kind == renderer_water::Kind::firing)
            continue;
        const float time = age / 16.0F;
        const float right_length = std::hypot(in.clip_projection[0], in.clip_projection[2]);
        const float right_x = right_length > 0.001F ? in.clip_projection[0] / right_length : 1;
        const float right_z = right_length > 0.001F ? in.clip_projection[2] / right_length : 0;
        const float height = std::sin(time * 3.141592654F) * (8 + strength * 8);
        for (uint32_t drop = 0; drop < 6; ++drop) {
            const float angle = circle * drop / 6;
            const float x = event->x + std::cos(angle) * (1 + time * 7 * strength);
            const float z = event->z + std::sin(angle) * (1 + time * 7 * strength);
            const float half_width = 0.45F + strength * 0.2F;
            const float bottom = sea_level(in) + std::max(0.3F, height - 3);
            const float top = sea_level(in) + height + 0.5F;
            const float alpha = opacity * (1 - time);
            const auto a =
                point(x - half_width * right_x, z - half_width * right_z, bottom, alpha * 0.5F);
            const auto b =
                point(x + half_width * right_x, z + half_width * right_z, bottom, alpha * 0.5F);
            const auto c = point(x, z, top, alpha);
            wet_polygon(scene, {a, b, c});
        }
    }
}

/// Adds a transparent water sheet for the coastal waves only over the
/// already visible wet ground triangles of the shallows, where the
/// fragment stage's foam lies: none over deep water, so that however far
/// the view zooms out the budget holds the whole shore. Water ripples need
/// none: they move the ground's own art (shaders/live_scene_vertex.glsl).
/// The shallows are counted from the picture's painted waterline
/// (renderer_water::SurfaceCache::shore_depth), and the foam keeps to the
/// picture's water art (Vertex::water_art), so that it runs along a bank
/// painted under the sea rather than lying on it.
void water_surface(const Inputs& in, Scene& scene) {
    if (in.water.detail <= 0 || in.water.coastal_waves <= 0)
        return;
    // The foam fades out by this depth, in map pixels.
    constexpr float foam_depth = 24;
    constexpr std::size_t vertex_budget = 196608;
    const auto begin = scene.vertices.size();
    for (std::size_t index = 0; index + 2 < scene.terrain_vertex_count &&
                                scene.vertices.size() - begin + 6 <= vertex_budget;
         index += 3) {
        std::array<Vertex, 3> triangle{
            scene.vertices[index], scene.vertices[index + 1], scene.vertices[index + 2]
        };
        if (std::all_of(
                triangle.begin(),
                triangle.end(),
                [&](const Vertex& vertex) { return vertex.height >= sea_level(in); }
            ) ||
            std::all_of(
                triangle.begin(),
                triangle.end(),
                [](const Vertex& vertex) { return !(vertex.water_art > 0); }
            ) ||
            std::all_of(triangle.begin(), triangle.end(), [](const Vertex& vertex) {
                return vertex.brightness == 0;
            }))
            continue;
        // Each corner's depth below the painted shore's, at the point of the
        // picture it shows.
        std::array<float, 3> below_shore{};
        for (std::size_t corner = 0; corner < triangle.size(); ++corner) {
            const auto& vertex = triangle[corner];
            const float shore = in.water_surface
                                    ? in.water_surface->shore_depth(
                                          vertex.x, vertex.z - vertex.height * height_lift
                                      )
                                    : 0.0F;
            below_shore[corner] = float(sea_level(in)) - vertex.height - shore;
        }
        if (std::all_of(below_shore.begin(), below_shore.end(), [](float depth) {
                return depth >= foam_depth;
            }))
            continue;
        // Ground drawn beyond the picture for a moving camera's next frames
        // (Scene::ground_vertices) has no foam, so that it never takes the
        // budget from the picture's.
        if (scene.ground_source.picture_margin != 0) {
            const auto [least_x, greatest_x] =
                std::minmax({triangle[0].x, triangle[1].x, triangle[2].x});
            const auto [least_z, greatest_z] =
                std::minmax({triangle[0].z, triangle[1].z, triangle[2].z});
            const auto [low, high] =
                std::minmax({triangle[0].height, triangle[1].height, triangle[2].height});
            if (ground_off_screen(in, least_x, least_z, greatest_x, greatest_z, low, high))
                continue;
        }
        for (std::size_t corner = 0; corner < triangle.size(); ++corner) {
            auto& vertex = triangle[corner];
            // The foam takes the colour of the picture the ground under it
            // shows (SurfaceCache::foam_colour); the fragment stage draws it
            // in the vertex's material colour.
            const auto foam = in.water_surface
                                  ? in.water_surface->foam_colour(
                                        vertex.x, vertex.z - vertex.height * height_lift
                                    )
                                  : std::array<float, 3>{
                                        renderer_water_appearance::foam_red,
                                        renderer_water_appearance::foam_green,
                                        renderer_water_appearance::foam_blue
                                    };
            vertex.red = foam[0];
            vertex.green = foam[1];
            vertex.blue = foam[2];
            vertex.terrain_x = below_shore[corner];
            vertex.terrain_y = in.water_surface ? in.water_surface->fetch(vertex.x, vertex.z) : 1;
            vertex.terrain_size = -2;
            vertex.height = sea_level(in) + 0.05F;
            vertex.emission_r = vertex.emission_g = vertex.emission_b = 0;
        }
        wet_polygon(scene, triangle);
    }
}

/// The deferred frame materials each band of their writing takes.
constexpr std::size_t frame_write_band = 16;

/// Lists bands' vertices one after another, each band copied on a drawing
/// thread of its own.
///
/// @param in the frame
/// @param bands the bands, each with its vertices
/// @param[out] vertices the bands' vertices, in order; what it held before
///     is overwritten in place
template <typename Band>
void list_bands(const Inputs& in, std::span<Band> bands, std::vector<Vertex>& vertices) {
    std::vector<std::size_t> starts(bands.size() + 1);
    for (std::size_t band = 0; band < bands.size(); ++band)
        starts[band + 1] = starts[band] + bands[band].vertices.size();
    reserve_room(vertices, starts.back());
    vertices.resize(starts.back());
    platform::job_pool::run_bands(in.pool, static_cast<uint32_t>(bands.size()), [&](uint32_t band) {
        std::copy(
            bands[band].vertices.begin(),
            bands[band].vertices.end(),
            vertices.begin() + static_cast<std::ptrdiff_t>(starts[band])
        );
    });
}

/// Empties a pass's list for the frame, keeping its memory.
///
/// @param[out] list the list
/// @param end the pass's draws, which it has listed none of
void clear_list(PassList& list, std::size_t end) {
    list.vertices.clear();
    list.unit_ranges.clear();
    list.translucent_vertices.clear();
    list.translucent_ranges.clear();
    list.shaded_ranges.clear();
    list.cut_vertices.clear();
    list.cut_from = 0;
    list.cut = false;
    list.cut_nanoseconds = 0;
    list.flash_cells = 0;
    list.peak = 0;
    list.drawn = 0;
    list.nano_particles = 0;
    list.lines = 0;
    list.kept_faces_copied = 0;
    list.kept_faces_cut = 0;
    list.checked.clear();
    list.draw_checked = 0;
    list.body_lod_counts = {};
    list.stopped = end;
    list.draw_vertices = 0;
    list.draw_translucent = 0;
    list.draw_ranges = 0;
    clear_cards(list.cards);
    list.failure = nullptr;
    list.used.clear();
    list.nanoseconds = 0;
    list.materials_packed = 0;
    list.texels_packed = 0;
}

/// The bench's clock, while the stage timers measure.
///
/// @param timing the stage timers measure
/// @return nanoseconds since the clock's epoch, or 0
uint64_t pass_clock(bool timing) {
    return timing ? bench_timers::now_ns() : 0;
}

/// Tells whether any of some plots reaches any of some triangles, with the
/// ground blended around it, as cut_plots finds the plots that reach a
/// triangle: a band of triangles no changed plot reaches is cut by the
/// plots it was cut by before, in the same order, into the same triangles.
///
/// @param plots the plots
/// @param triangles the triangles
/// @return true when one does
bool plots_reach(std::span<const Foundation> plots, std::span<const Vertex> triangles) {
    constexpr float blend_width = plot_blend_width;
    if (plots.empty())
        return false;
    for (std::size_t first = 0; first + 2 < triangles.size(); first += 3) {
        const auto triangle = triangles.subspan(first, 3);
        float min_x = triangle[0].x, max_x = min_x;
        float min_y = triangle[0].z, max_y = min_y;
        for (const auto& vertex : triangle) {
            min_x = std::min(min_x, vertex.x);
            max_x = std::max(max_x, vertex.x);
            min_y = std::min(min_y, vertex.z);
            max_y = std::max(max_y, vertex.z);
        }
        for (const auto& plot : plots)
            if (!(max_x <= plot.left - blend_width || min_x >= plot.right + blend_width ||
                  max_y <= plot.top - blend_width || min_y >= plot.bottom + blend_width))
                return true;
    }
    return false;
}

/// @return the bands of the cut of the ground drawn ahead a frame cuts at
///     most: its bands over ground_cut_frames frames
std::size_t cut_share(const GroundAhead& ahead) {
    const std::size_t bands =
        (ahead.vertices.size() / 3 + ground_band_triangles - 1) / ground_band_triangles;
    return (bands + ground_cut_frames - 1) / ground_cut_frames;
}

/// The bands of the cut of the ground drawn ahead a frame cuts: the first
/// of GroundAhead::cut_queue.
struct AheadCut {
    std::size_t count{}; ///< how many
};

/// Plans the frame's share of the cut of the ground drawn ahead of a moving
/// camera, once it is placed (GroundAhead::cut_bands): bands of the
/// triangles the terrain's cut takes (ground_band_triangles), a share of
/// them a frame over ground_cut_frames frames, with the frame's plots. When
/// the plots change, the bands already cut that a changed plot reaches
/// (plots_reach) join those still to cut, and a cut that was done is done
/// again and sent to the card again; no plots leave the ground uncut.
///
/// @param[in,out] ahead the ground ahead
/// @param plots the frame's plots
/// @return the bands to cut this frame
AheadCut plan_ground_ahead_cut(GroundAhead& ahead, const Plots& plots) {
    if (!ahead.active || !ahead.placed)
        return {};
    if (ahead.cut_waits) {
        ahead.cut_waits = false;
        return {};
    }
    if (ahead.cut_begun && ahead.cut_plots == plots.plots)
        return {ahead.cut ? 0 : std::min(ahead.cut_queue.size(), cut_share(ahead))};
    const std::size_t bands =
        (ahead.vertices.size() / 3 + ground_band_triangles - 1) / ground_band_triangles;
    if (ahead.cut_bands.size() < bands)
        ahead.cut_bands.resize(bands);
    const bool was_cut = ahead.cut;
    const bool had_plots = ahead.cut_begun && !ahead.cut_plots.empty();
    if (plots.plots.empty()) {
        ahead.cut_queue.clear();
        ahead.cut_vertices.clear();
        ahead.cut_revision = ahead.revision;
        ahead.cut = true;
    } else if (!had_plots) {
        ahead.cut_queue.resize(bands);
        for (std::size_t band = 0; band < bands; ++band)
            ahead.cut_queue[band] = band;
        ahead.cut = false;
    } else {
        std::vector<Foundation> changed;
        std::set_symmetric_difference(
            ahead.cut_plots.begin(),
            ahead.cut_plots.end(),
            plots.plots.begin(),
            plots.plots.end(),
            std::back_inserter(changed),
            plot_before
        );
        std::vector<bool> queued(bands);
        for (const auto band : ahead.cut_queue)
            queued[band] = true;
        for (std::size_t band = 0; band < bands; ++band) {
            const std::size_t first = band * ground_band_triangles * 3;
            const auto triangles =
                std::span<const Vertex>(ahead.vertices)
                    .subspan(
                        first, std::min(ground_band_triangles * 3, ahead.vertices.size() - first)
                    );
            if (!queued[band] && plots_reach(changed, triangles))
                ahead.cut_queue.push_back(band);
        }
        // A cut done, which no changed plot reaches, stands.
        ahead.cut = was_cut && ahead.cut_queue.empty();
    }
    ahead.cut_plots = plots.plots;
    // What the card takes changed: it is sent again.
    if (was_cut && (!ahead.cut || plots.plots.empty() == had_plots))
        ahead.sent = 0;
    ahead.cut_begun = true;
    if (ahead.cut)
        return {};
    return {std::min(ahead.cut_queue.size(), cut_share(ahead))};
}

/// Cuts the frame's plots into a band of the ground drawn ahead, on any
/// thread, as the terrain's cut cuts a band of the kept ground.
///
/// @param[in,out] ahead the ground ahead
/// @param plots the frame's plots, the ones its cut was begun with
/// @param index the band
/// @param timing the stage timers measure
void cut_ground_ahead_band(GroundAhead& ahead, const Plots& plots, std::size_t index, bool timing) {
    auto& band = ahead.cut_bands[index];
    const uint64_t began = pass_clock(timing);
    band.vertices.clear();
    band.failure = nullptr;
    const std::size_t first = index * ground_band_triangles * 3;
    const auto triangles =
        std::span<const Vertex>(ahead.vertices)
            .subspan(first, std::min(ground_band_triangles * 3, ahead.vertices.size() - first));
    try {
        band.cut = cut_plots(plots, triangles, false, band.vertices);
    } catch (...) {
        band.failure = std::current_exception();
    }
    band.nanoseconds = pass_clock(timing) - began;
}

/// Counts the bands of the ground drawn ahead cut this frame and, once
/// every band is, lists the cut ground and gives it the revision a cut
/// takes: a new one where a plot reached the ground, else the ground's.
/// A band that failed leaves the cut to the frame that takes the ground.
///
/// @param in the frame
/// @param[in,out] ahead the ground ahead
/// @param share the bands cut this frame
/// @return for the bench: the time cutting them took on their threads
uint64_t finish_ground_ahead_cut(const Inputs& in, GroundAhead& ahead, const AheadCut& share) {
    uint64_t nanoseconds = 0;
    if (share.count == 0)
        return nanoseconds;
    for (std::size_t index = 0; index < share.count; ++index)
        nanoseconds += ahead.cut_bands[ahead.cut_queue[index]].nanoseconds;
    ahead.cut_queue.erase(
        ahead.cut_queue.begin(), ahead.cut_queue.begin() + static_cast<std::ptrdiff_t>(share.count)
    );
    if (!ahead.cut_queue.empty()) {
        grow_towards(ahead.cut_vertices, ahead.vertices.size());
        return nanoseconds;
    }
    const std::size_t bands =
        (ahead.vertices.size() / 3 + ground_band_triangles - 1) / ground_band_triangles;
    const auto cut_bands = std::span(ahead.cut_bands).first(bands);
    bool reached = false;
    for (const auto& band : cut_bands) {
        if (band.failure) {
            ahead.cut_plots.clear();
            ahead.cut_vertices.clear();
            ahead.cut_revision = ahead.revision;
            ahead.cut = true;
            return nanoseconds;
        }
        reached = reached || band.cut;
    }
    list_bands(in, cut_bands, ahead.cut_vertices);
    ahead.cut_revision = reached ? new_ground_revision() : ahead.revision;
    ahead.cut = true;
    return nanoseconds;
}

/// Runs a pass on a drawing thread, beside the other passes, into its own
/// list: emptied first, then listed until the pass ends, stops for a
/// material not yet packed (PassList::stopped, the list as that draw
/// began) or fails (PassList::failure).
///
/// @param scene the frame, read alone
/// @param[out] list the pass's list
/// @param end the pass's draws
/// @param timing the stage timers measure
/// @param draws lists the pass's draws from the first, given the pass
template <typename Draws>
void run_beside(Scene& scene, PassList& list, std::size_t end, bool timing, Draws&& draws) {
    clear_list(list, end);
    const uint64_t start = pass_clock(timing);
    Pass pass{scene, list, false, 0};
    try {
        draws(pass);
        list.stopped = end;
    } catch (const Unpacked&) {
        list.vertices.resize(list.draw_vertices);
        list.translucent_vertices.resize(list.draw_translucent);
        list.unit_ranges.resize(list.draw_ranges);
        list.checked.resize(list.draw_checked);
        unmark_cards(list.cards);
    } catch (...) {
        list.failure = std::current_exception();
    }
    list.nanoseconds += pass_clock(timing) - start;
}

/// Cuts the frame's plots into what a pass has laid on the ground since
/// the last cut (PassList::cut_vertices).
///
/// @param plots the frame's plots, at least one
/// @param[in,out] list the pass's list
/// @param timing the stage timers measure
void cut_list(const Plots& plots, PassList& list, bool timing) {
    const uint64_t start = pass_clock(timing);
    const auto added = std::span<const Vertex>(list.vertices).subspan(list.cut_from);
    list.cut = cut_plots(plots, added, true, list.cut_vertices) || list.cut;
    list.cut_from = list.vertices.size();
    list.cut_nanoseconds += pass_clock(timing) - start;
}

/// Takes a pass's list into the frame once the passes before it are in:
/// holds the frame to its geometry budget, raises the pass's failure, and
/// lists the draws it stopped at, packing the materials they need, as the
/// pass would have one after the others.
///
/// @param scene the frame
/// @param[in,out] list the pass's list
/// @param end the pass's draws
/// @param[in,out] listed the frame's vertices before the list, then after it
/// @param timing the stage timers measure
/// @param draws lists the pass's draws from a first one, given the pass
///     and that draw
template <typename Draws>
void take_list(
    Scene& scene, PassList& list, std::size_t end, std::size_t& listed, bool timing, Draws&& draws
) {
    if (listed + list.peak > maximum_vertices)
        throw GeometryFull();
    if (list.failure)
        std::rethrow_exception(list.failure);
    if (list.stopped < end) {
        const uint64_t start = pass_clock(timing);
        Pass pass{scene, list, true, listed};
        draws(pass, list.stopped);
        list.stopped = end;
        list.nanoseconds += pass_clock(timing) - start;
    }
    auto& used = scene.passes.used;
    used.insert(used.end(), list.used.begin(), list.used.end());
    listed += list.vertices.size();
}

/// Adds what the passes took to the bench's stage timers when a frame's
/// passes are done with, built or not.
class PassTimes {
  public:

    /// @param scene the frame, whose lists hold the passes' times
    /// @param timing the stage timers measure
    PassTimes(const Scene& scene, bool timing) : scene_(scene), timing_(timing) {}

    PassTimes(const PassTimes&) = delete;
    PassTimes& operator=(const PassTimes&) = delete;

    /// Adds the passes' times and the materials they packed.
    ~PassTimes() {
        if (!timing_)
            return;
        using bench_timers::Stage;
        const auto& passes = scene_.passes;
        const auto& indices = passes.ground_indices;
        bench_timers::count_ground_indices(
            indices.builds, indices.hits, indices.triangles, indices.build_nanoseconds
        );
        bench_timers::count_ground_index_builds(indices.diagnostics);
        const auto add = [](Stage stage, const PassList& list) {
            bench_timers::add_nanoseconds(stage, list.nanoseconds);
            bench_timers::count_packed_materials(stage, list.materials_packed, list.texels_packed);
        };
        for (std::size_t band = 0; band < ground_card_bands; ++band) {
            add(Stage::ground_sprites, passes.ground_cards[band]);
            bench_timers::add_nanoseconds(
                Stage::foundations, passes.ground_cards[band].cut_nanoseconds
            );
        }
        add(Stage::shadows, passes.shadow_packing);
        add(Stage::sprites, passes.effect_packing);
        for (std::size_t band = 0; band < shadow_bands; ++band) {
            add(Stage::shadows, passes.shadows[band]);
            bench_timers::add_nanoseconds(Stage::shadows, passes.shadow_bands[band].nanoseconds);
            bench_timers::add_nanoseconds(Stage::foundations, passes.shadows[band].cut_nanoseconds);
        }
        for (std::size_t band = 0; band < ground_bands; ++band)
            bench_timers::add_nanoseconds(Stage::foundations, passes.ground[band].nanoseconds);
        bench_timers::add_nanoseconds(Stage::foundations, foundations + ground_listing);
        add(Stage::models, passes.models);
        for (const auto& band : passes.model_bands)
            add(Stage::models, band);
        for (const auto& band : passes.marker_bands)
            add(Stage::models, band);
        add(Stage::projectiles, passes.projectiles);
        for (std::size_t band = 0; band < ground_card_bands; ++band)
            add(Stage::sprites, passes.cards[band]);
        add(Stage::particles, passes.particles);
        bench_timers::add_nanoseconds(Stage::water, joining);
        bench_timers::add_nanoseconds(Stage::terrain, ground_ahead);
        bench_timers::add_nanoseconds(Stage::foundations, ahead_cut);
    }

    std::size_t ground_bands{};      ///< the ground's bands cut this frame
    std::size_t shadow_bands{};      ///< the shadows' bands read this frame
    std::size_t ground_card_bands{}; ///< the bands of the cards laid on the ground
    uint64_t foundations{};          ///< the plots' planning and the cut ground's taking
    uint64_t ground_listing{};       ///< the kept ground's listing beside the passes
    uint64_t joining{};              ///< the lists' joining
    uint64_t ground_ahead{};         ///< the bands of the ground drawn ahead of a moving camera
    uint64_t ahead_cut{};            ///< the plots' cut of the ground drawn ahead

  private:

    const Scene& scene_;
    bool timing_{};
};

/// Writes the frame's own materials the shadows packed while the passes
/// ran at once, now that the passes before them are in, on the drawing
/// threads: each into its own rectangle.
///
/// @param in the frame
/// @param[in,out] scene the atlas
void write_frame_materials(const Inputs& in, Scene& scene) {
    const auto& writes = scene.passes.frame_writes;
    const auto& bands = scene.passes.shadow_bands;
    const auto texels = [&](const FrameWrite& write) {
        return std::span<const uint8_t>(bands[write.band].texels)
            .subspan(write.texels, static_cast<std::size_t>(write.width) * write.height);
    };
    platform::job_pool::run_bands(
        in.pool,
        platform::job_pool::bands_of_rows(static_cast<uint32_t>(writes.size()), frame_write_band),
        [&](uint32_t band) {
            const std::size_t first = std::size_t{band} * frame_write_band;
            const std::size_t last = std::min(writes.size(), first + frame_write_band);
            for (std::size_t index = first; index < last; ++index) {
                const auto& write = writes[index];
                write_shadow_texels(
                    scene,
                    write.rectangle,
                    write.width,
                    write.height,
                    texels(write),
                    write.alpha_coverage
                );
            }
        }
    );
    for (const auto& write : writes) {
        ++scene.texture_revision;
        note_rows(
            scene,
            scene.atlas_update.frame_first_row,
            scene.atlas_update.frame_end_row,
            write.rectangle
        );
    }
}

/// Joins a marker band's owned packets and picks in the original band order.
void append_marker_cards(ModelCards& into, const ModelCards& from, std::size_t vertex) {
    if (from.markers.empty())
        return;
    if (into.markers.empty()) {
        into.marker_uv = from.marker_uv;
        into.marker_first_index = static_cast<uint32_t>(into.indices.size());
        constexpr std::array<uint32_t, 6> fan{0, 1, 2, 0, 2, 3};
        into.indices.insert(into.indices.end(), fan.begin(), fan.end());
    }
    if (into.marker_uv != from.marker_uv)
        throw std::runtime_error("Strategic marker bands use different white materials");
    const auto first = static_cast<uint32_t>(into.markers.size());
    into.markers.insert(into.markers.end(), from.markers.begin(), from.markers.end());
    for (auto run : from.marker_runs) {
        run.vertex += vertex;
        run.first_instance += first;
        if (!into.marker_runs.empty() && into.marker_runs.back().vertex == run.vertex &&
            into.marker_runs.back().first_instance + into.marker_runs.back().instance_count ==
                run.first_instance)
            into.marker_runs.back().instance_count += run.instance_count;
        else
            into.marker_runs.push_back(run);
    }
    for (auto unit : from.units) {
        unit.vertex += vertex;
        unit.instance += first;
        unit.first_index = into.marker_first_index;
        into.units.push_back(unit);
    }
    into.vertices += from.vertices;
}

/// Retained packet storage for at most four independent unit ranges.
/// No scene or game pointers survive an invocation.
struct ParallelModelLists {
    static constexpr uint32_t maximum_bands = 4;
    std::array<PassList, maximum_bands> lists{};
};

/// One independently prepared interval in the original draw order.
struct ParallelModelSpan {
    std::size_t first{}, last{};
};

/// Completed packet intervals beside the ordinary draws between them.
struct ParallelModelRange {
    ParallelModelLists* storage{};
    std::array<ParallelModelSpan, ParallelModelLists::maximum_bands> spans{};
    uint32_t bands{};
    uint32_t slots{};
    uint64_t nanoseconds{};
};

/// Selects an ordinary, independently owned GPU unit, or a draw already omitted.
/// Complex and marker draws stay on the serial side of the range.
bool parallel_model_candidate(const Inputs& in, const Scene& scene, std::size_t index) {
    const auto& mesh = in.frame->meshes[index];
    if (!mesh.drawn)
        return true;
    return index < scene.unit_detail.size() && !scene.unit_detail[index].marker &&
           index < scene.card_types.draw_types.size() && scene.card_types.draw_types[index] >= 0 &&
           ordinary_ground_unit(in, mesh) && !mesh.image.whole && !mesh.condition.cloaked &&
           (in.unit_shading == nullptr || !in.unit_shading->draws(pack_unit_state(mesh)));
}

/// Prepares substantial unit intervals while the pool is free, with at most
/// four packets in total. Smaller intervening draws keep their ordinary path.
/// Workers only read the atlas. Any retry, CPU fallback or marker packet leaves
/// the complete ordinary model pass responsible for the frame instead.
ParallelModelRange prepare_parallel_models(const Inputs& in, Scene& scene, bool timing) {
    ParallelModelRange result;
    constexpr std::size_t minimum_draws_per_band = 256;
    if (!in.geometry_shadow_metadata || !in.models_on_card || in.translucent_units ||
        in.pool == nullptr || in.pool->threads() < 2 || !scene.unit_detail_active ||
        in.frame->meshes.size() >=
            std::min<std::size_t>(
                most_cast_depths, renderer_live_gpu::largest_model_instance_count
            ))
        return result;
    const uint64_t started = pass_clock(timing);
    // A segmented pass must not reset the original shared reflection allowance.
    for (const auto& mesh : in.frame->meshes)
        if (mesh.drawn && mesh.floats)
            return result;

    struct Candidate {
        std::size_t first{}, last{};
        uint64_t weight{};
    };

    constexpr auto maximum_bands = ParallelModelLists::maximum_bands;
    const auto available = std::min(maximum_bands, in.pool->threads());
    std::array<Candidate, maximum_bands> candidates{};
    std::size_t candidate_count{};
    std::size_t run_first{}, run_drawn{};
    uint64_t run_weight{};
    const auto draw_weight = [&](std::size_t index) {
        if (!in.frame->meshes[index].drawn)
            return uint64_t{0};
        const auto& detail = scene.unit_detail[index];
        return uint64_t{1} +
               (detail.body_lod == 1   ? detail.body_low_surface + detail.body_low_shadow
                : detail.body_lod == 2 ? detail.body_medium_surface + detail.body_medium_shadow
                                       : detail.surface + detail.shadow);
    };
    for (std::size_t index = 0; index <= in.frame->meshes.size(); ++index) {
        if (index != in.frame->meshes.size() && parallel_model_candidate(in, scene, index)) {
            run_weight += draw_weight(index);
            run_drawn += in.frame->meshes[index].drawn;
            continue;
        }
        if (run_drawn >= minimum_draws_per_band) {
            const Candidate candidate{run_first, index, run_weight};
            std::size_t at{};
            while (at < candidate_count && candidates[at].weight >= candidate.weight)
                ++at;
            if (at < available) {
                const auto count = std::min<std::size_t>(candidate_count + 1, available);
                for (auto move = count; move-- > at + 1;)
                    candidates[move] = candidates[move - 1];
                candidates[at] = candidate;
                candidate_count = count;
            }
        }
        run_first = index + 1;
        run_drawn = 0;
        run_weight = 0;
    }
    // Minimise estimated worker work plus the candidate work left serial.
    // Giving every small interval a packet could leave the largest army on
    // one worker. The fixed packet limit makes these allocations bounded.
    std::array<uint32_t, maximum_bands> proposed{}, chosen{};
    uint32_t bands{};
    uint64_t saved{};
    const auto allocate = [&](auto&& self,
                              std::size_t at,
                              uint32_t assigned,
                              uint64_t selected,
                              uint64_t longest) -> void {
        if (at == candidate_count) {
            if (assigned >= 2 &&
                (selected - longest > saved || (selected - longest == saved && assigned > bands))) {
                chosen = proposed;
                bands = assigned;
                saved = selected - longest;
            }
            return;
        }
        const auto& candidate = candidates[at];
        const auto capacity = static_cast<uint32_t>(std::min<std::size_t>(
            available - assigned, (candidate.last - candidate.first) / minimum_draws_per_band
        ));
        for (uint32_t count = 0; count <= capacity; ++count) {
            proposed[at] = count;
            const auto work =
                count == 0 ? uint64_t{}
                           : candidate.weight / count + (candidate.weight % count != 0 ? 1 : 0);
            self(
                self,
                at + 1,
                assigned + count,
                selected + (count == 0 ? 0 : candidate.weight),
                std::max(longest, work)
            );
        }
    };
    allocate(allocate, 0, 0, 0, 0);
    if (bands < 2)
        return result;
    // Each invocation clears all records; only bounded packet capacities remain.
    // The lists are made on the first such range a thread prepares, so the
    // game's other threads do not each carry their room.
    thread_local std::unique_ptr<ParallelModelLists> storage;
    if (!storage)
        storage = std::make_unique<ParallelModelLists>();
    result.storage = storage.get();
    result.bands = bands;
    scene.model_work_counts.candidate_bands = bands;
    std::array<std::size_t, maximum_bands> order{};
    for (std::size_t at = 0; at < candidate_count; ++at)
        order[at] = at;
    std::sort(
        order.begin(),
        order.begin() + static_cast<std::ptrdiff_t>(candidate_count),
        [&](std::size_t a, std::size_t b) { return candidates[a].first < candidates[b].first; }
    );
    uint32_t packet{};
    for (std::size_t at = 0; at < candidate_count; ++at) {
        const auto choice = order[at];
        const auto count = chosen[choice];
        if (count == 0)
            continue;
        const auto& candidate = candidates[choice];
        std::size_t first = candidate.first, next = first;
        uint64_t preceding{};
        for (uint32_t band = 0; band < count; ++band) {
            auto last = candidate.last;
            if (band + 1 < count) {
                const uint64_t target = candidate.weight / count * (band + 1) +
                                        candidate.weight % count * (band + 1) / count;
                const auto limit = candidate.last - (count - band - 1);
                while (next < limit && (preceding < target || next == first)) {
                    preceding += draw_weight(next);
                    ++next;
                }
                last = next;
            }
            result.spans[packet++] = {first, last};
            result.slots += static_cast<uint32_t>(last - first);
            first = last;
        }
    }
    scene.model_work_counts.candidate_slots = result.slots;
    const auto control = base::float_precision::save_float_control();
    platform::job_pool::run_bands(in.pool, bands, [&](uint32_t band) noexcept {
        const auto previous = base::float_precision::save_float_control();
        base::float_precision::restore_float_control(control);
        // Resolve the caller's TLS once, rather than each worker's own storage.
        run_beside(
            scene, result.storage->lists[band], result.spans[band].last, timing, [&](Pass& pass) {
                models(in, pass, result.spans[band].first, result.spans[band].last);
            }
        );
        base::float_precision::restore_float_control(previous);
    });
    for (uint32_t band = 0; band < bands; ++band) {
        const auto& list = storage->lists[band];
        if (list.failure || list.stopped != result.spans[band].last || !list.vertices.empty() ||
            !list.translucent_vertices.empty() || !list.unit_ranges.empty() ||
            !list.translucent_ranges.empty() || !list.shaded_ranges.empty() ||
            !list.cards.markers.empty() || !list.cards.marker_runs.empty() ||
            list.materials_packed != 0 || list.texels_packed != 0) {
            // A partial worker allocation must not consume the memory
            // the ordinary serial retry needs.
            for (auto& temporary : storage->lists)
                temporary = {};
            result.bands = 0;
            scene.model_work_counts.fallback_frames = 1;
            break;
        }
    }
    result.nanoseconds = pass_clock(timing) - started;
    return result;
}

/// Keeps at most sixteen MiB of packet capacity for each idle worker band.
/// Larger frames may use their ordinary bounded geometry while being built,
/// but their temporary storage is released once the ordered list owns it.
void trim_parallel_model_lists(const ParallelModelRange& range, bool release = false) {
    if (range.storage == nullptr)
        return;
    constexpr std::size_t retained_bytes = 16 * 1024 * 1024;
    for (auto& list : range.storage->lists) {
        std::size_t bytes{};
        const auto holds = [&]<typename T>(const std::vector<T>& values) {
            if (values.capacity() > (retained_bytes - bytes) / sizeof(T))
                return false;
            bytes += values.capacity() * sizeof(T);
            return true;
        };
        const auto& cards = list.cards;
        const bool bounded =
            !release && holds(list.vertices) && holds(list.unit_ranges) && holds(list.used) &&
            holds(list.translucent_vertices) && holds(list.translucent_ranges) &&
            holds(list.cut_vertices) && holds(list.checked) && holds(cards.instances) &&
            holds(cards.positions) && holds(cards.root_prefix_points) &&
            holds(cards.root_prefix_poses) && holds(cards.root_prefix_recipes) &&
            holds(cards.root_prefix_ranges) && holds(cards.root_prefix_slots) &&
            holds(cards.piece_records) && holds(cards.placements) && holds(cards.placement_slots) &&
            holds(cards.piece_frames) && holds(cards.textures) && holds(cards.slot_states) &&
            holds(cards.tables) && holds(cards.indices) && holds(cards.runs) &&
            holds(cards.listings) && holds(cards.listed) && holds(cards.groups) &&
            holds(cards.units) && holds(cards.markers) && holds(cards.marker_runs) &&
            holds(cards.casts) && holds(cards.cast_types) && holds(cards.cast_listed) &&
            holds(cards.cast_groups) && holds(cards.poses) && holds(cards.pose_points) &&
            holds(cards.pose_slots) && holds(cards.recent_poses);
        if (!bounded)
            list = {};
    }
}

/// Lists serial gaps and completed packet intervals in their original order.
/// A rejected join is discarded before the ordinary complete pass is retried.
bool models_with_parallel_range(
    const Inputs& in, Pass& pass, std::size_t end, const ParallelModelRange& range
) {
    auto& work = pass.scene.model_work_counts;
    work.accepted_bands = work.accepted_slots = 0;
    if (range.bands == 0) {
        models(in, pass, 0, end);
        return false;
    }
    bool retrying_serial = false;
    const auto serial_retry = [&] {
        retrying_serial = true;
        work.accepted_bands = work.accepted_slots = 0;
        work.fallback_frames = 1;
        trim_parallel_model_lists(range, true);
        const auto packed = pass.list.materials_packed;
        const auto texels = pass.list.texels_packed;
        clear_list(pass.list, end);
        // Ordered Enhanced gaps can have packed persistent materials. Their
        // atlas entries and packing counters survive this geometry retry.
        pass.list.materials_packed = packed;
        pass.list.texels_packed = texels;
        models(in, pass, 0, end);
        return false;
    };
    try {
        std::size_t next{};
        for (uint32_t first_band = 0; first_band < range.bands;) {
            models(in, pass, next, range.spans[first_band].first);
            auto last_band = first_band + 1;
            while (last_band < range.bands &&
                   range.spans[last_band - 1].last == range.spans[last_band].first)
                ++last_band;
            bool batch_joined = false;
            if (in.body_lod_enabled) {
                std::array<const ModelCards*, ParallelModelLists::maximum_bands> cards{};
                auto held = pass.list.vertices.size() + pass.list.cards.vertices;
                const auto allowance =
                    maximum_vertices - std::min(maximum_vertices, pass.listed_before);
                bool admitted = true;
                for (uint32_t band = first_band; band < last_band; ++band) {
                    const auto& from = range.storage->lists[band].cards;
                    cards[band - first_band] = &from;
                    if (from.vertices > maximum_vertices - std::min(maximum_vertices, held)) {
                        admitted = false;
                        break;
                    }
                    held += from.vertices;
                    if (held > allowance) {
                        admitted = false;
                        break;
                    }
                }
                // Budget failures retain per-packet admission and the
                // original first-crossing peak/GeometryFull behavior.
                if (admitted) {
                    if (!append_parallel_model_card_bands(
                            pass.list.cards,
                            std::span<const ModelCards* const>{
                                cards.data(), last_band - first_band
                            },
                            pass.list.vertices.size()
                        ))
                        return serial_retry();
                    batch_joined = true;
                }
            }
            for (uint32_t band = first_band; band < last_band; ++band) {
                const auto& from = range.storage->lists[band];
                if (!batch_joined) {
                    const auto held = pass.list.vertices.size() + pass.list.cards.vertices;
                    if (from.cards.vertices > maximum_vertices - std::min(maximum_vertices, held) ||
                        !append_parallel_model_cards(
                            pass.list.cards, from.cards, pass.list.vertices.size()
                        ))
                        return serial_retry();
                }
                pass.list.used.insert(pass.list.used.end(), from.used.begin(), from.used.end());
                pass.list.drawn += from.drawn;
                pass.list.nano_particles += from.nano_particles;
                add_body_counts(pass.list.body_lod_counts, from.body_lod_counts);
                (void)listing(pass, 0);
            }
            next = range.spans[last_band - 1].last;
            first_band = last_band;
        }
        // Only complete coverage is published. These exact packets remain
        // retained if the serial suffix pauses for its own missing material.
        work.accepted_bands = range.bands;
        work.accepted_slots = range.slots;
        models(in, pass, next, end);
        return true;
    } catch (const Unpacked&) {
        // A middle material pause cannot leave an unreported subset of the
        // proposed packets retained. Its ordinary retry may pause again;
        // that exception then reaches the original ordered packing path.
        if (work.accepted_bands == 0 && !retrying_serial)
            return serial_retry();
        throw;
    } catch (const std::bad_alloc&) {
        // Worker packets are only temporary. Give their memory back before
        // the ordinary pass retries the complete draw order.
        return serial_retry();
    } catch (...) {
        if (work.accepted_bands == 0)
            work.fallback_frames = 1;
        throw;
    }
}

/// The models' draws in one band of them, where the drawing threads list
/// them at once.
constexpr std::size_t model_band_draws = 24;

/// Tells how many bands the models are listed in.
///
/// @param in the frame
/// @param scene the frame, its units' detail planned, and where there is any
///     to choose, chosen within the frame's budget
/// @param marker_bands the bands the strategic markers are listed in beside them
/// @return the bands; one where the models are listed one after another
std::size_t count_model_bands(const Inputs& in, const Scene& scene, std::size_t marker_bands) {
    const auto& meshes = in.frame->meshes;
    // Markers among the models' own draws share one fan.
    if (in.pool == nullptr || in.pool->threads() < 2 ||
        (marker_bands == 0 && !in.frame->unit_markers.empty()) ||
        (scene.unit_detail_active &&
         std::ranges::any_of(scene.unit_detail, [](const auto& unit) { return unit.marker; })))
        return 1;
    // The reflections of what floats share one allowance, in the draws' order.
    for (const auto& mesh : meshes)
        if (mesh.drawn && mesh.floats)
            return 1;
    return std::clamp<std::size_t>(meshes.size() / model_band_draws, 1, most_joined_model_bands);
}

/// Joins the bands of the models to the first, in their order, the cards
/// they draw on the card with them.
///
/// @param[in,out] passes the lists, each band's draws all listed
/// @return false where the cards do not join, with no list changed
bool join_model_bands(PassLists& passes) {
    auto& models = passes.models;
    auto& bands = passes.model_bands;
    std::array<const ModelCards*, most_joined_model_bands> cards{};
    std::array<std::size_t, most_joined_model_bands> bases{};
    std::size_t vertices = models.vertices.size();
    for (std::size_t band = 0; band < bands.size(); ++band) {
        cards[band] = &bands[band].cards;
        bases[band] = vertices;
        vertices += bands[band].vertices.size();
    }
    if (!append_parallel_model_card_bands(
            models.cards,
            std::span<const ModelCards* const>(cards).first(bands.size()),
            std::span<const std::size_t>(bases).first(bands.size())
        ))
        return false;
    for (std::size_t band = 0; band < bands.size(); ++band) {
        const auto& from = bands[band];
        const auto append = [](auto& into, const auto& ranges, std::size_t base) {
            for (auto range : ranges) {
                range.first_vertex += base;
                into.push_back(range);
            }
        };
        append(models.unit_ranges, from.unit_ranges, bases[band]);
        append(models.checked, from.checked, bases[band]);
        const std::size_t held = models.translucent_vertices.size();
        append(models.translucent_ranges, from.translucent_ranges, held);
        append(models.shaded_ranges, from.shaded_ranges, held);
        models.translucent_vertices.insert(
            models.translucent_vertices.end(),
            from.translucent_vertices.begin(),
            from.translucent_vertices.end()
        );
        models.drawn += from.drawn;
        models.nano_particles += from.nano_particles;
        models.kept_faces_copied += from.kept_faces_copied;
        models.kept_faces_cut += from.kept_faces_cut;
        add_body_counts(models.body_lod_counts, from.body_lod_counts);
    }
    return true;
}

/// Builds what the frame draws after its terrain: the cards laid on the
/// ground, the units' shadows, the foundations, the models, the
/// projectiles, the standing cards and the particles, each pass listing
/// its own triangles (PassList) on the drawing threads at once, then their
/// lists joined in that order after the terrain.
///
/// The passes read the frame and the atlas and change neither. The shadows'
/// materials are packed among the frame's own beforehand, on the calling
/// thread, in their order. The lists are then taken in the passes' order:
/// each held to the geometry budget, its failure raised, the frame's own
/// materials written, the plots' cut ground taken, and the draws of a pass
/// that stopped for a material not yet packed listed now, after the passes
/// before it, packing what they need. Every step is the one the passes
/// make one after another, and an exception leaves the scene where they
/// would have left it.
///
/// The bands of the ground drawn ahead of a moving camera (GroundAhead)
/// due this frame run among the passes, after them, and its cut with the
/// frame's plots beside the terrain's (cut_ground_ahead).
///
/// @param in the frame
/// @param[in,out] scene the frame, its terrain listed (Scene::vertices)
/// @param ground_kept the frame's terrain is the kept ground, not yet
///     listed (terrain)
/// @param ahead_bands the bands of the ground ahead to draw
void run_passes(const Inputs& in, Scene& scene, bool ground_kept, std::size_t ahead_bands) {
    auto& passes = scene.passes;
    passes.ground_indices = {};
    passes.used.clear();
    scene.held_texels.frame_materials.clear();
    scene.model_work_counts = {};
    const auto& draws = *in.frame;
    const std::size_t model_draws = draws.meshes.size() + draws.unit_markers.size();
    const bool timing = bench_timers::timers.on;
    trim_card_types(scene.card_types);
    find_card_types(in, scene.card_types);
    verify_preplanned_omissions(in, scene.card_types);
    verify_geometry_shadow_metadata(in, scene.card_types);
    plan_unit_detail(in, scene);
    find_kept_bodies(in, scene);
    // The ordinary model pass packs a missing marker material in its
    // original order. Only its already persistent rectangle may be read
    // concurrently, after detail planning has kept the full-model policy.
    PaletteBytes marker_palette{};
    marker_palette[0] = marker_palette[1] = marker_palette[2] = 255;
    std::optional<AtlasRect> marker_white;
    uint64_t marker_digest{};
    constexpr std::size_t markers_per_band = 512;
    std::size_t marker_bands = 0;
    if (in.pool != nullptr && !scene.unit_detail_active && scene.unit_marker_radius > 0) {
        marker_bands =
            std::min<std::size_t>(in.pool->threads(), draws.unit_markers.size() / markers_per_band);
        if (marker_bands > 1) {
            constexpr std::array<uint8_t, 1> pixel{0};
            marker_digest = material_digest(
                scene,
                marker_palette,
                1,
                1,
                pixel,
                {},
                -1,
                Fog::seen,
                false,
                FlashStrength::full,
                false
            );
            if (const auto found = scene.materials.find(marker_digest);
                found != scene.materials.end())
                marker_white = found->second;
        }
    }
    if (!marker_white)
        marker_bands = 0;
    try {
        passes.marker_bands.resize(marker_bands);
    } catch (const std::bad_alloc&) {
        passes.marker_bands.clear();
        marker_bands = 0;
    }
    for (auto& band : passes.marker_bands)
        clear_list(band, 0);
    const auto models_end = marker_bands != 0 ? draws.meshes.size() : model_draws;
    // The detail of units is chosen once the other passes are in: only then
    // are its models' bands counted.
    std::size_t model_bands =
        scene.unit_detail_active ? 1 : count_model_bands(in, scene, marker_bands);
    const auto model_band_end = [&](std::size_t band) {
        return band + 1 == model_bands ? models_end
                                       : draws.meshes.size() * (band + 1) / model_bands;
    };
    passes.model_bands.resize(model_bands - 1);
    for (auto& band : passes.model_bands)
        clear_list(band, 0);
    for (auto* list :
         {&passes.shadow_packing,
          &passes.effect_packing,
          &passes.models,
          &passes.projectiles,
          &passes.particles})
        clear_list(*list, 0);
    PassTimes times(scene, timing);
    // The cards laid on the ground, in bands of their draws.
    const std::size_t cards = draws.sprites.size();
    const std::size_t card_bands =
        std::max<std::size_t>(1, (cards + ground_card_band_draws - 1) / ground_card_band_draws);
    if (passes.ground_cards.size() < card_bands)
        passes.ground_cards.resize(card_bands);
    if (passes.cards.size() < card_bands)
        passes.cards.resize(card_bands);
    for (std::size_t band = 0; band < card_bands; ++band) {
        clear_list(passes.ground_cards[band], 0);
        clear_list(passes.cards[band], 0);
    }
    // The ground's indices the bands of the cards standing up share.
    GroundIndices standing_ground;
    std::mutex standing_ground_lock;
    times.ground_card_bands = card_bands;
    const auto card_band_end = [&](std::size_t band) {
        return std::min(cards, (band + 1) * ground_card_band_draws);
    };
    uint64_t start = pass_clock(timing);
    // The structures' plots, and the ground they are cut into: the cut kept
    // from the frame before when it has the same plots in the same kept
    // ground, or the terrain cut now.
    Plots plots;
    plan_plots(in, plots);
    const bool plotted = !plots.plots.empty();
    const auto source = scene.ground_revision;
    const bool kept = scene.ground_kept && source == scene.kept_ground_revision;
    const bool cut_before =
        plotted && kept && scene.cut_source == source && scene.cut_plots == plots.plots;
    const std::size_t terrain_count = scene.terrain_vertex_count;
    const auto& ground = ground_kept ? scene.ground_vertices : scene.vertices;
    times.ground_bands = plotted && !cut_before ? (terrain_count / 3 + ground_band_triangles - 1) /
                                                      ground_band_triangles
                                                : 0;
    times.shadow_bands = (draws.meshes.size() + shadow_band_draws - 1) / shadow_band_draws;
    passes.shadow_bands_read = times.shadow_bands;
    const std::size_t ground_bands = times.ground_bands;
    const std::size_t shadow_bands = times.shadow_bands;
    if (passes.ground.size() < ground_bands)
        passes.ground.resize(ground_bands);
    if (passes.shadows.size() < shadow_bands) {
        passes.shadows.resize(shadow_bands);
        passes.shadow_bands.resize(shadow_bands);
    }
    for (std::size_t band = 0; band < shadow_bands; ++band)
        clear_list(passes.shadows[band], 0);
    // The kept ground's bands cut before with other plots: only those a
    // changed plot reaches are cut again.
    std::vector<Foundation> changed_plots;
    const bool recut = ground_bands != 0 && kept && passes.ground_source == source;
    if (recut)
        std::set_symmetric_difference(
            passes.ground_plots.begin(),
            passes.ground_plots.end(),
            plots.plots.begin(),
            plots.plots.end(),
            std::back_inserter(changed_plots),
            plot_before
        );
    if (ground_bands != 0)
        passes.ground_source = 0;
    const auto ahead_cut = plan_ground_ahead_cut(scene.ground_ahead, plots);
    // A ground cut now is remembered as cut.
    if (scene.ground_points_due && ground_bands == 0)
        remember_ground_points(in, scene, scene.ground_vertices, source);
    scene.ground_points_due = false;
    times.foundations += pass_clock(timing) - start;
    // The terrain's cut, the shadows read from the units' pictures, and the
    // cut of the ground drawn ahead.
    platform::job_pool::run_bands(
        in.pool,
        static_cast<uint32_t>(ground_bands + shadow_bands + ahead_cut.count),
        [&](uint32_t band) {
            if (band >= ground_bands + shadow_bands) {
                cut_ground_ahead_band(
                    scene.ground_ahead,
                    plots,
                    scene.ground_ahead.cut_queue[band - ground_bands - shadow_bands],
                    timing
                );
                return;
            }
            if (band < ground_bands) {
                auto& list = passes.ground[band];
                const uint64_t began = pass_clock(timing);
                const std::size_t first = band * ground_band_triangles * 3;
                const auto triangles = std::span<const Vertex>(ground).subspan(
                    first, std::min(ground_band_triangles * 3, terrain_count - first)
                );
                if (recut && !plots_reach(changed_plots, triangles)) {
                    list.nanoseconds = pass_clock(timing) - began;
                    return;
                }
                clear_list(list, 0);
                try {
                    list.cut = cut_plots(plots, triangles, false, list.vertices);
                } catch (...) {
                    list.failure = std::current_exception();
                }
                list.nanoseconds = pass_clock(timing) - began;
                return;
            }
            const std::size_t index = band - ground_bands;
            auto& shadow = passes.shadow_bands[index];
            const uint64_t began = pass_clock(timing);
            try {
                read_shadows(
                    in,
                    scene,
                    shadow,
                    index * shadow_band_draws,
                    std::min(draws.meshes.size(), (index + 1) * shadow_band_draws)
                );
            } catch (...) {
                shadow.failure = std::current_exception();
            }
            shadow.nanoseconds = pass_clock(timing) - began;
        }
    );
    times.ahead_cut += finish_ground_ahead_cut(in, scene.ground_ahead, ahead_cut);
    // The ground as the foundations leave it: the cut kept, the kept ground
    // cut now, which is kept, or the ground kept, is listed beside the
    // passes, which find it where it is kept.
    start = pass_clock(timing);
    bool ground_cut{};
    std::span<const Vertex> cut_ground = ground;
    const bool cut_now = kept && ground_bands != 0;
    if (cut_before) {
        cut_ground = scene.cut_ground;
    } else if (cut_now) {
        // The cut is kept for the frames after; until the passes are in it
        // is kept for none.
        scene.cut_source = 0;
        scene.ground_points_revision = 0;
        list_bands(in, std::span(passes.ground).first(ground_bands), scene.cut_ground);
        for (std::size_t band = 0; band < ground_bands; ++band)
            ground_cut |= passes.ground[band].cut;
        cut_ground = scene.cut_ground;
    } else if (ground_bands != 0) {
        scene.listed_ground_revision = 0;
        scene.vertices.clear();
        for (std::size_t band = 0; band < ground_bands; ++band) {
            const auto& cut = passes.ground[band];
            scene.vertices.insert(scene.vertices.end(), cut.vertices.begin(), cut.vertices.end());
            ground_cut |= cut.cut;
        }
        cut_ground = scene.vertices;
    }
    scene.terrain_vertex_count = cut_ground.size();
    standing_ground.revision =
        cut_before ? scene.cut_revision : (kept && ground_bands == 0 ? source : 0);
    const bool list_ground_beside = cut_before || cut_now || (ground_kept && ground_bands == 0);
    times.foundations += pass_clock(timing) - start;
    // The shadows' materials packed among the frame's own, as far as one
    // that goes with the other materials.
    start = pass_clock(timing);
    auto& frame = passes.frame;
    frame.next_x = frame.next_y = frame.row_height = 0;
    frame.materials.clear();
    frame.order.assign(scene.frame.order.begin(), scene.frame.order.end());
    frame.packed = 0;
    frame.material_area = frame.spilled_area = 0;
    frame.effect_area = 0;
    frame.row_demand = 0;
    frame.aircraft_shadows.clear();
    passes.frame_writes.clear();
    // The first shadow not packed.
    std::size_t stop_band{};
    std::size_t stop_shadow{};
    const auto pack_shadow_bands = [&] {
        Pass packing{scene, passes.shadow_packing, false, 0};
        while (stop_band < shadow_bands) {
            auto& shadow = passes.shadow_bands[stop_band];
            if (shadow.failure)
                return;
            stop_shadow = pack_shadows(
                packing,
                frame,
                shadow,
                stop_band,
                stop_shadow,
                shadow.pictures.size(),
                &passes.frame_writes
            );
            if (stop_shadow < shadow.pictures.size())
                return;
            ++stop_band;
            stop_shadow = 0;
        }
    };
    pack_shadow_bands();
    passes.shadow_packing.nanoseconds += pass_clock(timing) - start;
    start = pass_clock(timing);
    // A large, actually queried cold ground can list its independent bounds
    // on the free pool here. Inside a sprite job the same pool is busy.
    constexpr std::size_t parallel_index_vertices = 3 * 32'768;
    const bool prepare_index = in.ground_index_before_passes && in.pool != nullptr &&
                               in.pool->threads() > 1 &&
                               cut_ground.size() >= parallel_index_vertices;
    const bool surface_query = prepare_frame_effects(in, scene, prepare_index);
    step_effects(in, passes);
    if (surface_query) {
        const auto key = ground_index_key(standing_ground.revision, cut_ground.size());
        if (key.revision == 0 || !scene.ground_index_cache.valid ||
            scene.ground_index_cache.key != key) {
            try {
                list_ground(scene, cut_ground, standing_ground, in.pool);
                standing_ground.prepared = key;
            } catch (...) {
                // Preparation cannot move a failure before the original material
                // or pass failures. Its first real query retries the lazy path.
                const auto revision = standing_ground.revision;
                standing_ground = {};
                standing_ground.revision = revision;
            }
        }
    }
    passes.effect_packing.nanoseconds += pass_clock(timing) - start;
    // The pictures foreseen, once the effects are measured, and with them
    // the shadows left.
    if (scene.foresees) {
        start = pass_clock(timing);
        pack_foreseen(in, scene);
        pack_shadow_bands();
        passes.shadow_packing.nanoseconds += pass_clock(timing) - start;
    }
    // Every pass at once, the longest first, then the ground ahead.
    const auto shadows_drawn = [&](std::size_t band) {
        return band < stop_band    ? passes.shadow_bands[band].pictures.size()
               : band == stop_band ? stop_shadow
                                   : 0;
    };
    constexpr uint32_t first_model_band = 4;
    const auto first_shadow_band = static_cast<uint32_t>(first_model_band + model_bands - 1);
    // The cards standing up's first band runs second and the cards laid on
    // the ground's third; the rest of each after the particles.
    const auto pass_bands =
        static_cast<uint32_t>(first_shadow_band + shadow_bands + 2 + 2 * (card_bands - 1));
    const auto first_card_band = static_cast<uint32_t>(first_shadow_band + shadow_bands + 2);
    const auto first_standing_band = static_cast<uint32_t>(first_card_band + card_bands - 1);
    const auto standing = [&](Pass& pass) {
        pass.ground = cut_ground;
        pass.shared_ground = &standing_ground;
        pass.ground_lock = &standing_ground_lock;
    };
    // The ground listed beside the passes, a band of its vertices at a time.
    constexpr std::size_t listing_vertices = ground_band_triangles * 3;
    std::size_t listing_bands{};
    if (list_ground_beside) {
        start = pass_clock(timing);
        // The ground the last frame listed, when it is this one: a cut
        // kept, or a kept ground no plot cuts. One cut now is new.
        const uint64_t listing = cut_before ? scene.cut_revision
                                 : cut_now  ? 0
                                            : scene.ground_revision;
        if (listing == 0 || listing != scene.listed_ground_revision ||
            scene.listed_ground_count != cut_ground.size() ||
            scene.vertices.size() < cut_ground.size())
            listing_bands = (cut_ground.size() + listing_vertices - 1) / listing_vertices;
        reserve_room(scene.vertices, cut_ground.size());
        scene.vertices.resize(cut_ground.size());
        scene.listed_ground_revision = listing;
        scene.listed_ground_count = cut_ground.size();
        times.ground_listing = pass_clock(timing) - start;
    }
    const auto list_ground_band = [&](std::size_t band) {
        if (band >= listing_bands)
            return;
        const auto listed_band = cut_ground.subspan(
            band * listing_vertices,
            std::min(listing_vertices, cut_ground.size() - band * listing_vertices)
        );
        std::ranges::copy(
            listed_band,
            scene.vertices.begin() + static_cast<std::ptrdiff_t>(band * listing_vertices)
        );
    };
    const auto first_listing_band = static_cast<uint32_t>(pass_bands + marker_bands + ahead_bands);
    const auto bands =
        static_cast<uint32_t>(first_listing_band + std::max<std::size_t>(listing_bands, 1) - 1);
    auto& ahead = scene.ground_ahead;
    const auto ahead_draw = ahead_bands ? ground_draw(ahead.source) : GroundDraw{ahead.source};
    const std::size_t first_ahead = ahead.bands_drawn;
    const auto marker_control = base::float_precision::save_float_control();
    const auto list_model_band = [&](uint32_t band) {
        auto& list = band == 0 ? passes.models : passes.model_bands[band - 1];
        const std::size_t end = model_band_end(band);
        const auto previous = base::float_precision::save_float_control();
        base::float_precision::restore_float_control(marker_control);
        run_beside(scene, list, end, timing, [&](Pass& pass) {
            models(in, pass, band == 0 ? 0 : model_band_end(band - 1), end);
        });
        base::float_precision::restore_float_control(previous);
    };
    platform::job_pool::run_bands(in.pool, bands, [&](uint32_t band) {
        if (band >= first_listing_band) {
            list_ground_band(band - first_listing_band + 1);
        } else if (band >= pass_bands + marker_bands) {
            draw_ground_band(
                ahead_draw, ahead.bands[first_ahead + band - pass_bands - marker_bands], timing
            );
        } else if (band >= pass_bands) {
            const auto index = band - pass_bands;
            const auto first = draws.unit_markers.size() * index / marker_bands;
            const auto last = draws.unit_markers.size() * (index + 1) / marker_bands;
            const auto previous = base::float_precision::save_float_control();
            base::float_precision::restore_float_control(marker_control);
            run_beside(
                scene,
                passes.marker_bands[index],
                draws.meshes.size() + last,
                timing,
                [&](Pass& pass) {
                    marker_range(in, pass, first, last, *marker_white, marker_palette);
                }
            );
            base::float_precision::restore_float_control(previous);
        } else if (band == 0) {
            if (scene.unit_detail_active)
                return;
            list_model_band(0);
        } else if (band == 1 || band >= first_standing_band) {
            const std::size_t index = band == 1 ? 0 : band - first_standing_band + 1;
            const std::size_t end = card_band_end(index);
            run_beside(scene, passes.cards[index], end, timing, [&](Pass& pass) {
                standing(pass);
                sprites(in, pass, false, index * ground_card_band_draws, end);
            });
        } else if (band == 3) {
            // The first of the ground's listing, whose others come last.
            list_ground_band(0);
        } else if (band == 2 || band >= first_card_band) {
            const std::size_t index = band == 2 ? 0 : band - first_card_band + 1;
            auto& list = passes.ground_cards[index];
            const std::size_t end = card_band_end(index);
            run_beside(scene, list, end, timing, [&](Pass& pass) {
                sprites(in, pass, true, index * ground_card_band_draws, end);
            });
            if (plotted && !list.failure)
                cut_list(plots, list, timing);
        } else if (band < first_shadow_band) {
            list_model_band(band - first_model_band + 1);
        } else if (band < first_shadow_band + shadow_bands) {
            const std::size_t index = band - first_shadow_band;
            auto& list = passes.shadows[index];
            const auto drawn = shadows_drawn(index);
            run_beside(scene, list, 0, timing, [&](Pass& pass) {
                draw_shadows(in, pass, passes.shadow_bands[index], 0, drawn);
            });
            if (plotted && !list.failure)
                cut_list(plots, list, timing);
        } else if (band == first_shadow_band + shadow_bands) {
            const std::size_t shots = draws.projectiles.size();
            run_beside(scene, passes.projectiles, shots, timing, [&](Pass& pass) {
                projectiles(in, pass, 0, shots);
            });
        } else {
            const std::size_t count = point_draws(draws);
            run_beside(scene, passes.particles, count, timing, [&](Pass& pass) {
                particles(in, pass, 0, count);
            });
        }
    });
    for (std::size_t band = 0; band < ahead_bands; ++band)
        times.ground_ahead += ahead.bands[first_ahead + band].nanoseconds;
    ahead.bands_drawn += ahead_bands;
    // The lists taken in the passes' order, from the terrain's end as the
    // passes before the foundations found it.
    std::size_t listed = terrain_count;
    for (std::size_t band = 0; band < card_bands; ++band) {
        auto& list = passes.ground_cards[band];
        const std::size_t end = card_band_end(band);
        take_list(scene, list, end, listed, timing, [&](Pass& pass, std::size_t from) {
            sprites(in, pass, true, from, end);
        });
        if (plotted && list.cut_from < list.vertices.size())
            cut_list(plots, list, timing);
    }
    // The shadows: their bands as drawn, then the frame's own materials as
    // packed, then the shadows from the one that stopped the packing.
    passes.used.push_back({0, 0, 0, MaterialUseKind::shadows});
    std::size_t shadows_listed = listed;
    for (std::size_t band = 0; band < shadow_bands; ++band) {
        const auto& list = passes.shadows[band];
        if (shadows_listed + list.peak > maximum_vertices)
            throw GeometryFull();
        if (list.failure)
            std::rethrow_exception(list.failure);
        shadows_listed += list.vertices.size();
    }
    start = pass_clock(timing);
    std::swap(scene.frame.next_x, frame.next_x);
    std::swap(scene.frame.next_y, frame.next_y);
    std::swap(scene.frame.row_height, frame.row_height);
    std::swap(scene.frame.materials, frame.materials);
    std::swap(scene.frame.order, frame.order);
    std::swap(scene.frame.packed, frame.packed);
    std::swap(scene.frame.material_area, frame.material_area);
    std::swap(scene.frame.spilled_area, frame.spilled_area);
    std::swap(scene.frame.effect_area, frame.effect_area);
    std::swap(scene.frame.row_demand, frame.row_demand);
    std::swap(scene.frame.aircraft_shadows, frame.aircraft_shadows);
    write_frame_materials(in, scene);
    if (stop_band < shadow_bands) {
        auto& list = passes.shadows[stop_band];
        std::size_t before = listed;
        for (std::size_t band = 0; band < stop_band; ++band)
            before += passes.shadows[band].vertices.size();
        Pass pass{scene, list, true, before};
        for (std::size_t band = stop_band; band < shadow_bands; ++band) {
            auto& shadow = passes.shadow_bands[band];
            if (shadow.failure)
                std::rethrow_exception(shadow.failure);
            for (std::size_t index = band == stop_band ? stop_shadow : 0;
                 index < shadow.pictures.size();
                 ++index) {
                pack_shadows(pass, scene.frame, shadow, band, index, index + 1, nullptr);
                draw_shadows(in, pass, shadow, index, index + 1);
            }
        }
        if (plotted)
            cut_list(plots, list, timing);
    }
    passes.shadow_packing.nanoseconds += pass_clock(timing) - start;
    for (std::size_t band = 0; band < shadow_bands; ++band)
        listed += passes.shadows[band].vertices.size();
    // The foundations: the cut ground and what lies on it, held to the
    // budget, then the cut kept for the frames after.
    if (plotted) {
        start = pass_clock(timing);
        for (std::size_t band = 0; band < ground_bands; ++band)
            if (passes.ground[band].failure)
                std::rethrow_exception(passes.ground[band].failure);
        listed = scene.terrain_vertex_count;
        for (std::size_t band = 0; band < card_bands; ++band)
            listed += passes.ground_cards[band].cut_vertices.size();
        for (std::size_t band = 0; band < shadow_bands; ++band)
            listed += passes.shadows[band].cut_vertices.size();
        if (listed > maximum_vertices)
            throw GeometryFull();
        // A plot cut into the ground makes it new.
        if (cut_before)
            scene.ground_revision = scene.cut_revision;
        else if (ground_cut)
            scene.ground_revision = new_ground_revision();
        if (kept && !cut_before) {
            if (!cut_now)
                scene.cut_ground.assign(
                    scene.vertices.begin(),
                    scene.vertices.begin() + static_cast<std::ptrdiff_t>(scene.terrain_vertex_count)
                );
            if (cut_now) {
                passes.ground_plots = plots.plots;
                passes.ground_source = source;
                scene.listed_ground_revision = scene.ground_revision;
            }
            scene.cut_plots = std::move(plots.plots);
            scene.cut_source = source;
            scene.cut_revision = scene.ground_revision;
            remember_ground_points(in, scene, scene.cut_ground, scene.cut_revision);
        }
        times.foundations += pass_clock(timing) - start;
    }
    const std::size_t models_first = listed;
    const auto take_models = [&] {
        const std::size_t models_listed = listed;
        for (std::size_t band = 0; band < model_bands; ++band) {
            auto& list = band == 0 ? passes.models : passes.model_bands[band - 1];
            const std::size_t end = model_band_end(band);
            take_list(scene, list, end, listed, timing, [&](Pass& pass, std::size_t from) {
                models(in, pass, from, end);
            });
            listed += list.cards.vertices;
        }
        // Cards past what one list of them may hold are listed again one
        // after another, as far as it goes.
        if (!join_model_bands(passes)) {
            scene.model_work_counts.fallback_frames = 1;
            for (auto& band : passes.model_bands)
                clear_list(band, 0);
            clear_list(passes.models, models_end);
            listed = models_listed;
            Pass pass{scene, passes.models, true, listed};
            models(in, pass, 0, models_end);
            listed += passes.models.vertices.size() + passes.models.cards.vertices;
        }
        if (marker_bands != 0)
            passes.used.push_back({marker_digest, 1, 1, MaterialUseKind::palette});
        for (std::size_t band = 0; band < marker_bands; ++band) {
            const auto end =
                draws.meshes.size() + draws.unit_markers.size() * (band + 1) / marker_bands;
            take_list(
                scene,
                passes.marker_bands[band],
                end,
                listed,
                timing,
                [&](Pass& pass, std::size_t from) {
                    marker_range(
                        in,
                        pass,
                        from - draws.meshes.size(),
                        end - draws.meshes.size(),
                        *marker_white,
                        marker_palette
                    );
                }
            );
            listed += passes.marker_bands[band].cards.vertices;
        }
    };
    const auto take_effects = [&] {
        take_list(
            scene,
            passes.projectiles,
            draws.projectiles.size(),
            listed,
            timing,
            [&](Pass& pass, std::size_t from) {
                projectiles(in, pass, from, draws.projectiles.size());
            }
        );
        for (std::size_t band = 0; band < card_bands; ++band) {
            const std::size_t end = card_band_end(band);
            take_list(
                scene, passes.cards[band], end, listed, timing, [&](Pass& pass, std::size_t from) {
                    standing(pass);
                    sprites(in, pass, false, from, end);
                }
            );
        }
        take_list(
            scene,
            passes.particles,
            point_draws(draws),
            listed,
            timing,
            [&](Pass& pass, std::size_t from) { particles(in, pass, from, point_draws(draws)); }
        );
    };
    if (scene.unit_detail_active) {
        // Finalise each other pass once, then budget from its actual
        // geometry. Joining below still uses the original draw order.
        take_effects();
        // These passes depend only on the ground and frame inputs. Build
        // them once now to reserve their actual geometry, then place them
        // after the translucent units as before.
        const auto before_water = scene.vertices.size();
        water_surface(in, scene);
        water_disturbances(in, scene);
        scene.detail_water.assign(
            scene.vertices.begin() + static_cast<std::ptrdiff_t>(before_water), scene.vertices.end()
        );
        scene.vertices.resize(before_water);
        constexpr std::size_t marker_vertices = 6;
        if (draws.unit_markers.size() > maximum_vertices / marker_vertices)
            throw GeometryFull();
        budget_unit_detail(
            in,
            scene,
            listed + scene.detail_water.size() + draws.unit_markers.size() * marker_vertices
        );
        const auto parallel = prepare_parallel_models(in, scene, timing);
        if (parallel.bands == 0)
            model_bands = count_model_bands(in, scene, marker_bands);
        if (model_bands > 1) {
            passes.model_bands.resize(model_bands - 1);
            platform::job_pool::run_bands(
                in.pool, static_cast<uint32_t>(model_bands), list_model_band
            );
        } else {
            run_beside(scene, passes.models, model_draws, timing, [&](Pass& pass) {
                // Worker packets have joined and the other passes' geometry has
                // finalized the physical-body budget. Only this ordered Enhanced
                // model pass may now pack serial gap materials on the atlas owner.
                auto ordered = pass;
                if (in.body_lod_enabled) {
                    ordered.packing = true;
                    ordered.listed_before = listed;
                }
                (void)models_with_parallel_range(in, ordered, model_draws, parallel);
            });
            passes.models.nanoseconds += parallel.nanoseconds;
            trim_parallel_model_lists(parallel);
        }
        take_models();
    } else {
        // With no eligible units the existing pass schedule is unchanged.
        take_models();
        take_effects();
    }
    // The lists joined after the ground in the passes' order.
    start = pass_clock(timing);
    const auto laid = [plotted](const PassList& list) -> const std::vector<Vertex>& {
        return plotted ? list.cut_vertices : list.vertices;
    };
    reserve_room(scene.vertices, listed);
    const auto join = [&scene](const std::vector<Vertex>& vertices) {
        scene.vertices.insert(scene.vertices.end(), vertices.begin(), vertices.end());
    };
    uint32_t ground_cards{};
    for (std::size_t band = 0; band < card_bands; ++band) {
        join(laid(passes.ground_cards[band]));
        ground_cards += passes.ground_cards[band].drawn;
    }
    const std::size_t shadows_first = scene.vertices.size();
    uint32_t shadows{};
    for (std::size_t band = 0; band < shadow_bands; ++band) {
        join(laid(passes.shadows[band]));
        shadows += passes.shadows[band].drawn;
    }
    join(passes.models.vertices);
    for (const auto& band : passes.model_bands)
        join(band.vertices);
    auto& on_card = passes.models.cards;
    for (auto range : passes.models.unit_ranges) {
        range.first_vertex += models_first;
        scene.unit_ranges.push_back(range);
    }
    scene.checked.clear();
    for (auto run : passes.models.checked) {
        run.first_vertex += models_first;
        scene.checked.push_back(run);
    }
    uint32_t markers_drawn{};
    for (const auto& band : passes.marker_bands) {
        const auto first = scene.vertices.size();
        join(band.vertices);
        for (auto range : band.unit_ranges) {
            range.first_vertex += first;
            scene.unit_ranges.push_back(range);
        }
        append_marker_cards(on_card, band.cards, first - models_first);
        markers_drawn += band.drawn;
    }
    // The models drawn on the card, among the models' vertices.
    for (auto& run : on_card.runs)
        run.vertex += models_first;
    group_card_listings(on_card, models_first);
    group_card_casts(on_card);
    for (auto& run : on_card.marker_runs)
        run.vertex += models_first;
    for (auto& unit : on_card.units)
        unit.vertex += models_first;
    // The shadows the card casts lie on the ground where the shadows lie
    // among the vertices.
    on_card.shadow_map = shadow_map_for(in);
    on_card.shadow_vertex = shadows_first;
    on_card.shadow_ground = scene.terrain_vertex_count;
    std::swap(scene.cards, on_card);
    std::swap(scene.translucent_vertices, passes.models.translucent_vertices);
    std::swap(scene.translucent_ranges, passes.models.translucent_ranges);
    std::swap(scene.shaded_ranges, passes.models.shaded_ranges);
    join(passes.projectiles.vertices);
    uint32_t standing_cards{};
    for (std::size_t band = 0; band < card_bands; ++band) {
        join(passes.cards[band].vertices);
        standing_cards += passes.cards[band].drawn;
    }
    join(passes.particles.vertices);
    scene.shadow_count = shadows + scene.cards.cast_depths;
    scene.model_count = passes.models.drawn + markers_drawn;
    scene.body_lod_counts = passes.models.body_lod_counts;
    for (const auto& band : passes.marker_bands)
        add_body_counts(scene.body_lod_counts, band.body_lod_counts);
    scene.sprite_count = ground_cards + standing_cards;
    scene.particle_count = passes.particles.drawn;
    scene.kept_faces_copied = passes.models.kept_faces_copied;
    scene.kept_faces_cut = passes.models.kept_faces_cut;
    scene.nano_particle_count = passes.particles.nano_particles;
    scene.line_count = passes.particles.lines;
    times.joining += pass_clock(timing) - start;
}

/// Notes the frame's kept ground for the card (Scene::card_ground), and,
/// once the ground drawn ahead of a moving camera is cut, the share of the
/// vertices the card will take from it sent this frame: whole triangles,
/// over ground_send_frames frames, or all that are left in a frame after
/// which the camera is expected to pass the kept ground's margin.
///
/// @param[in,out] scene the frame and the ground ahead
void card_ground(Scene& scene) {
    scene.card_ground = {scene.terrain_vertex_count, scene.ground_revision};
    scene.card_ground.checked = scene.checked;
    scene.card_ground.kept = scene.kept_vertices;
    scene.card_ground.kept_revision = scene.kept_vertices_revision;
    auto& ahead = scene.ground_ahead;
    if (!ahead.active || !ahead.placed || !ahead.cut)
        return;
    const auto next = ahead_card_vertices(ahead);
    const std::size_t triangles = next.size() / 3;
    const std::size_t share = (triangles + ground_send_frames - 1) / ground_send_frames * 3;
    auto& card = scene.card_ground;
    card.next = next;
    card.next_revision = ahead.cut_plots.empty() ? ahead.revision : ahead.cut_revision;
    card.next_first = ahead.sent;
    card.next_count =
        ahead.send_rest ? next.size() - ahead.sent : std::min(share, next.size() - ahead.sent);
    ahead.sent += card.next_count;
}

/// A picture that goes below the ground in an emptied atlas, as the last
/// frame tells it (foresee_pictures).
struct ForeseenPicture {
    uint64_t digest{};
    bool installed{}; ///< one of Scene::installed_faces, else of Scene::materials
    AtlasRect rect{};
    Shelf shelf{};                 ///< the rows it was found in, before it takes its place
    const ShadowBand* band{};      ///< for a shadow, the band that holds its coverage
    const ShadowPicture* shadow{}; ///< and the shadow
};

/// Finds the places of the pictures a frame's passes will ask for, from
/// those the last frame drew (Scene::last_used): the shadows and the effects
/// in the frame's own rows, and the rest, with what those rows cannot hold,
/// below the ground in the order the passes ask for them.
///
/// @param scene the atlas; only the frame's own materials measured
///     (PassLists::frame) are written, before it throws
/// @param rows the rows below the ground
/// @param place takes each picture below the ground, given its
///     ForeseenPicture, and returns false to be given no more
/// @throws AtlasFull as the passes would throw it, with the frame's own
///     materials measured as they would have left them
template <typename Place>
void foresee_pictures(Scene& scene, Shelf rows, Place&& place) {
    auto& passes = scene.passes;
    std::unordered_set<uint64_t> materials;
    std::unordered_set<uint64_t> installed_faces;
    FramePacking frame;
    PassList counts;
    Pass pass{scene, counts, false, 0};
    bool written{};
    bool wanted_more = true;
    // Whether the picture has its place, now or before.
    const auto keep = [&](const MaterialUse& use,
                          const ShadowBand* band = nullptr,
                          const ShadowPicture* shadow = nullptr) {
        const bool installed =
            use.kind == MaterialUseKind::installed || use.kind == MaterialUseKind::needed;
        if (!(installed ? installed_faces : materials).insert(use.digest).second)
            return true;
        const uint32_t width = packed_edge(scene, use.width);
        const uint32_t height = packed_edge(scene, use.height);
        if (width > scene.texture_width ||
            !rows.fits(width, height, scene.texture_width, kept_rows(scene)))
            return false;
        wanted_more = place(
            ForeseenPicture{
                use.digest, installed, {rows.x, rows.y, width, height}, rows, band, shadow
            }
        );
        rows.take(width, height);
        return true;
    };
    const auto refuse = [&](const MaterialUse& use) {
        passes.frame.material_area = frame.material_area;
        passes.frame.row_demand = frame.row_demand;
        throw AtlasFull(packed_edge(scene, use.height));
    };
    // The shadows as far as the first the frame's rows cannot hold, then the
    // effects, then, in their place among the passes, the shadows left.
    std::unordered_set<uint64_t> aircraft;
    std::size_t next_shadow = 0;
    const auto shadows = [&](bool spill) {
        std::size_t index = 0;
        for (std::size_t band = 0; band < passes.shadow_bands_read; ++band)
            for (const auto& picture : passes.shadow_bands[band].pictures) {
                if (index++ < next_shadow)
                    continue;
                if ((!picture.soft || !aircraft.contains(picture.aircraft_key)) &&
                    !frame.materials.contains(picture.digest)) {
                    const uint64_t area = uint64_t{packed_edge(scene, picture.width)} *
                                          packed_edge(scene, picture.height);
                    frame.material_area += area;
                    if (!frame_rectangle(
                            pass, frame, picture.digest, picture.width, picture.height, written
                        )) {
                        if (!spill) {
                            frame.material_area -= area;
                            return;
                        }
                        const MaterialUse use{
                            picture.digest, picture.width, picture.height, MaterialUseKind::palette
                        };
                        if (!keep(use, &passes.shadow_bands[band], &picture))
                            refuse(use);
                        if (!wanted_more)
                            return;
                    }
                }
                if (picture.soft)
                    aircraft.insert(picture.aircraft_key);
                next_shadow = index;
            }
    };
    shadows(false);
    Shelf wanted{frame.next_x, frame.next_y, frame.row_height};
    std::unordered_set<uint64_t> effects;
    for (const auto& use : passes.effects_wanted)
        if (!frame.materials.contains(use.digest) && effects.insert(use.digest).second)
            std::ignore =
                frame_effect(pass, frame, wanted, use.digest, use.width, use.height, written);
    for (const auto& use : scene.last_used) {
        if (use.kind == MaterialUseKind::shadows)
            shadows(true);
        else if (use.kind != MaterialUseKind::effect || !frame.materials.contains(use.digest)) {
            if (!keep(use)) {
                // A face takes a picture of the game's own instead, which the
                // last frame does not name.
                if (use.kind == MaterialUseKind::installed)
                    return;
                refuse(use);
            }
        }
        if (!wanted_more)
            return;
    }
}

/// Tells before anything is packed that a frame will not fit an emptied
/// atlas, by finding places alone: the ground's squares, then the pictures
/// the last frame drew (foresee_pictures).
///
/// @param[in,out] scene the atlas, empty
/// @param plan the square of each tile
/// @param tiles the tiles the ground draws, each once
/// @throws AtlasFull as the ground or the passes would throw it
void foresee_full(Scene& scene, const TerrainPlan& plan, std::span<const uint64_t> tiles) {
    // How many squares of each edge are taken, the largest first: four of
    // one edge are a square of the edge above split (take_terrain_square),
    // and only full ones take the rows.
    std::array<std::size_t, 4> squares{};
    for (const uint64_t key : tiles)
        ++squares.at(
            static_cast<std::size_t>(std::countr_zero(full_terrain_square / plan.packed(key)))
        );
    for (std::size_t size = squares.size(); --size != 0;)
        squares[size - 1] += (squares[size] + 3) / 4;
    Shelf rows{scene.next_x, scene.next_y, scene.row_height};
    for (std::size_t square = 0; square < squares[0]; ++square) {
        if (!rows.fits(
                full_terrain_square, full_terrain_square, scene.texture_width, kept_rows(scene)
            ))
            throw AtlasFull();
        rows.take(full_terrain_square, full_terrain_square);
    }
    foresee_pictures(scene, rows, [](const ForeseenPicture&) { return true; });
}

/// Packs the pictures the last frame drew below the ground of an emptied
/// atlas, in the places the passes would give them, so that the passes find
/// them and run at once rather than each packing its own in turn. It stops
/// at the first whose texels are not at hand, which its pass packs.
///
/// @param in the frame, its shadows read
/// @param[in,out] scene the atlas, its ground packed
/// @throws AtlasFull as the passes would throw it
void pack_foreseen(const Inputs& in, Scene& scene) {
    std::vector<std::pair<ForeseenPicture, const uint8_t*>> pictures;
    foresee_pictures(
        scene, {scene.next_x, scene.next_y, scene.row_height}, [&](const ForeseenPicture& picture) {
            const auto& rect = picture.rect;
            const auto* held =
                picture.shadow != nullptr
                    ? nullptr
                    : texels_held(
                          scene, picture.installed, picture.digest, rect.width, rect.height
                      );
            if (picture.shadow == nullptr && held == nullptr)
                return false;
            (picture.installed ? scene.installed_faces : scene.materials)
                .emplace(picture.digest, rect);
            // The shadows are measured with the frame's own materials, not
            // twice (frame_material).
            const uint64_t packed = scene.packed_material_area;
            take_rows(
                scene,
                picture.shelf,
                rect,
                picture.shadow != nullptr ? bench_timers::MaterialKind::shadow
                                          : bench_timers::MaterialKind::surface
            );
            if (picture.shadow != nullptr)
                scene.packed_material_area = packed;
            pictures.emplace_back(picture, held);
            return true;
        }
    );
    run_copies(in.pool, pictures.size(), [&](std::size_t index) {
        const auto& [picture, held] = pictures[index];
        if (held != nullptr) {
            put_back_texels(scene, held, picture.rect);
            return;
        }
        const auto& shadow = *picture.shadow;
        write_shadow_texels(
            scene,
            picture.rect,
            shadow.width,
            shadow.height,
            std::span<const uint8_t>(picture.band->texels)
                .subspan(shadow.texels, static_cast<std::size_t>(shadow.width) * shadow.height),
            shadow.soft
        );
    });
}

/// Gives the frame's own materials more rows (Scene::frame_rows) when some
/// of this frame's found no room in theirs and were packed with the other
/// materials, where they stay until the atlas is emptied: as many more as
/// would hold twice their area, from the foot of the other materials' rows,
/// as far as those have not been packed. The frames after it pack their
/// own materials afresh in the rows as moved.
///
/// @param[in,out] scene the atlas
void grow_frame_rows(Scene& scene) {
    if (scene.frame.spilled_area == 0 || (scene.frame_rows == 0 && scene.frame.effect_area == 0))
        return;
    const uint64_t step_area = uint64_t{scene.texture_width} * frame_row_step;
    const uint64_t area_rows =
        (scene.frame.spilled_area * 2 + step_area - 1) / step_area * frame_row_step;
    const uint64_t skyline_rows =
        (uint64_t{scene.frame.row_demand} + frame_row_step - 1) / frame_row_step * frame_row_step;
    const uint64_t wanted =
        std::max(area_rows, skyline_rows - std::min(skyline_rows, uint64_t{scene.frame_rows}));
    const uint32_t packed = std::min(scene.next_y + scene.row_height, kept_rows(scene));
    const uint32_t free_steps = (kept_rows(scene) - packed) / frame_row_step;
    const uint32_t limit = scene.texture_height / 2 / frame_row_step * frame_row_step;
    const uint32_t most = limit - std::min(scene.frame_rows, limit);
    const auto rows = std::min<uint64_t>({wanted, uint64_t{free_steps} * frame_row_step, most});
    if (rows == 0)
        return;
    scene.frame_rows += static_cast<uint32_t>(rows);
    scene.frame.order.clear();
}
} // namespace

void begin_root_prefix_bounds(Inputs& inputs, Scene& scene, std::size_t byte_limit) noexcept {
    inputs.root_prefix_bounds = nullptr;
    inputs.root_prefix_bounds_epoch = 0;
    if (!inputs.root_prefix_enabled || inputs.planned.empty()) {
        auto& memo = scene.root_prefix_bounds;
        if (memo.prepared) {
            // Only an abandoned preflight needs ownership cleanup here.
            for (auto& record : memo.draws)
                record.recipe = {};
            memo.prepared = false;
        }
        return;
    }
    auto& memo = scene.root_prefix_bounds;
    memo.prepared = true;
    if (++memo.epoch == 0)
        ++memo.epoch;
    memo.first_draw = reinterpret_cast<uintptr_t>(inputs.planned.data());
    for (std::size_t at = 0; at < memo.projection.size(); ++at)
        memo.projection[at] = std::bit_cast<uint32_t>(inputs.clip_projection[at]);
    const auto control = base::float_precision::save_float_control();
    memo.float_control = {control.older_unit, control.vector_unit, control.arm_unit};
    inputs.root_prefix_bounds = &memo;
    inputs.root_prefix_bounds_epoch = memo.epoch;
    const auto release = [&] {
        memo.draws = std::vector<RootPrefixBoundsRecord>{};
        memo.pieces = std::vector<RootPrefixPieceView>{};
    };
    const auto limit = std::min(byte_limit, RootPrefixBoundsMemo::storage_limit);
    const auto count = inputs.planned.size();
    if (limit < sizeof(memo) || count > (limit - sizeof(memo)) / sizeof(RootPrefixBoundsRecord)) {
        release();
        return;
    }
    const auto piece_limit = (limit - sizeof(memo) - count * sizeof(RootPrefixBoundsRecord)) /
                             sizeof(RootPrefixPieceView);
    std::size_t pieces{};
    for (const auto& draw : inputs.planned) {
        if (!draw.root_prefix || !draw.root_prefix->geometry)
            continue;
        const auto size = draw.root_prefix->geometry->objects.size();
        if (size > root_prefix_piece_limit)
            continue;
        if (size > piece_limit - pieces) {
            release();
            return;
        }
        pieces += size;
    }
    try {
        const auto draw_capacity = std::max(count, memo.draws.capacity());
        const auto piece_capacity = std::max(pieces, memo.pieces.capacity());
        if (draw_capacity > (limit - sizeof(memo)) / sizeof(RootPrefixBoundsRecord) ||
            piece_capacity >
                (limit - sizeof(memo) - draw_capacity * sizeof(RootPrefixBoundsRecord)) /
                    sizeof(RootPrefixPieceView))
            release();
        memo.draws.reserve(count);
        memo.pieces.reserve(pieces);
        if (memo.storage_bytes() > limit) {
            release();
            return;
        }
        memo.draws.resize(count);
        memo.pieces.resize(pieces);
        uint32_t first{};
        for (std::size_t at = 0; at < count; ++at) {
            auto& record = memo.draws[at];
            record.recipe = {};
            record.epoch = 0;
            record.first_piece = first;
            record.piece_count = 0;
            const auto& draw = inputs.planned[at];
            if (!draw.root_prefix || !draw.root_prefix->geometry)
                continue;
            const auto size = draw.root_prefix->geometry->objects.size();
            if (size > root_prefix_piece_limit)
                continue;
            record.piece_count = static_cast<uint32_t>(size);
            first += record.piece_count;
        }
    } catch (...) {
        // Cache storage never changes whether the original bounds recipe can draw.
        release();
    }
}

bool root_prefix_supported(
    const Inputs& in, const ModelDraw& draw, const RootPrefixRecipe& recipe
) noexcept {
    if (!in.root_prefix_enabled || !in.models_on_card || !in.terrain || in.planned.empty() ||
        in.clip_width == 0 || in.clip_height == 0 || in.translucent_units ||
        !draw.shown_vertices.empty() || draw.plan.level != present::model::UnitSupersampling::off ||
        !draw.plan.model.carried.empty() ||
        !geometry_shadow_metadata_candidate(draw, sea_level(in)))
        return false;
    if (!whole_terrain(*in.terrain))
        return false;
    const auto& ref = draw.model;
    const auto& unit = *ref.unit;
    const auto& handle = ref.instance->model_handle();
    if (!recipe.geometry || !recipe.geometry->model || !handle ||
        recipe.geometry->model.get() != handle.get() ||
        recipe.geometry->model.owner_before(handle) ||
        handle.owner_before(recipe.geometry->model) ||
        recipe.geometry->objects.size() != ref.instance->pieces().size() ||
        recipe.geometry->objects.size() > root_prefix_piece_limit ||
        (unit.state_flags & present::model::unit_state_cloaked) != 0 ||
        (in.unit_shading != nullptr && in.unit_shading->draws(oa::app::pack_unit_state(unit))) ||
        ref.state->finer || ref.state->build_bands || ref.state->image_unfinished ||
        !std::all_of(in.clip_projection.begin(), in.clip_projection.end(), [](float value) {
            return std::isfinite(value);
        }))
        return false;
    const auto* cached = seed_root_prefix_bounds(in, draw, recipe);
    if (cached ? !cached->domain : !root_prefix_packet_in_domain(draw, recipe))
        return false;
    const auto bounds = root_prefix_view_bounds(in, draw, recipe);
    if (!bounds)
        return false;
    // Integer proxy endpoints and their symmetric centres stay exactly representable.
    constexpr float picture_limit = 1048576;
    for (const auto value : bounds->picture)
        if (std::abs(value) > picture_limit)
            return false;
    const auto position = draw.shown_position.value_or(unit.position);
    const float x = position.x / fixed_scale, y = position.y / fixed_scale;
    const float z = position.z / fixed_scale;
    for (std::size_t row = 0; row < 2; ++row) {
        const float anchor = in.clip_projection[row * 4] * x + in.clip_projection[row * 4 + 1] * y +
                             in.clip_projection[row * 4 + 2] * z + in.clip_projection[row * 4 + 3];
        if (!std::isfinite(anchor) || std::abs(anchor) > picture_limit)
            return false;
        float magnitude = std::abs(in.clip_projection[row * 4 + 3]);
        for (std::size_t axis = 0; axis < bounds->low.size(); ++axis)
            magnitude += std::abs(in.clip_projection[row * 4 + axis]) *
                         std::max(std::abs(bounds->low[axis]), std::abs(bounds->high[axis]));
        // Leave half a pixel for affine rounding inside the one-pixel proxy margin.
        constexpr float rounding_allowance = 0.5F;
        constexpr float rounding_operations = 16;
        if (rounding_operations * std::numeric_limits<float>::epsilon() * magnitude >
            rounding_allowance)
            return false;
    }
    if (water_depth(in, x, z) > 0 ||
        fog_at(in.sight, static_cast<int32_t>(x), static_cast<int32_t>(z - y * height_lift)) !=
            Fog::seen)
        return false;
    if (!in.nanolathe_lighting)
        return true;
    constexpr std::size_t samples = 16;
    constexpr float radius = 32;
    const auto& particles = in.frame->spatial_particles;
    const auto stride = std::max<std::size_t>(1, particles.size() / samples);
    for (std::size_t at = 0, count = 0; at < particles.size() && count < samples;
         at += stride, ++count) {
        const auto& light = particles[at];
        if (!light.emissive ||
            fog_at(
                in.sight,
                light.position.x / 65536,
                static_cast<int32_t>((light.position.z - light.position.y * 0.5F) / fixed_scale)
            ) != Fog::seen)
            continue;
        const std::array point{
            light.position.x / fixed_scale,
            light.position.y / fixed_scale,
            light.position.z / fixed_scale
        };
        float distance{};
        for (std::size_t axis = 0; axis < point.size(); ++axis) {
            const float gap =
                std::max({0.0F, bounds->low[axis] - point[axis], point[axis] - bounds->high[axis]});
            distance += gap * gap;
        }
        if (distance < radius * radius)
            return false;
    }
    return true;
}

namespace {

/// Empties the atlas for a frame that packs everything it draws afresh from
/// the first row. Only what it writes is uploaded, against the revision the
/// frame began with: no triangle samples the rest, which may hold texels
/// written here by the attempts before and never sent (note_rows).
///
/// @param[in,out] scene the atlas, left at its largest
/// @param pool the drawing threads
void empty_atlas(Scene& scene, platform::job_pool::Pool* pool) {
    hold_texels(scene, pool);
    scene.texture_width = maximum_atlas_edge;
    scene.texture_height = maximum_atlas_edge;
    auto& update = scene.atlas_update;
    update.first_row = update.frame_first_row = scene.texture_height;
    update.end_row = update.frame_end_row = 0;
    update.regions.clear();
    scene.materials.clear();
    scene.installed_faces.clear();
    scene.terrain_materials.clear();
    scene.frame.order.clear();
    scene.frame.aircraft_shadows.clear();
    for (auto& spare : scene.spare_terrain_squares)
        spare.clear();
    scene.split_terrain_squares.clear();
    scene.next_x = 0;
    scene.next_y = 0;
    scene.row_height = 0;
    ++scene.texture_revision;
}

/// Has the frames from here on hold their pictures at half their present
/// edges, in a quarter of the room: every figure measured from the larger
/// ones goes with them.
///
/// @param[in,out] scene the frame that did not fit
void coarsen_pictures(Scene& scene) {
    ++scene.coarseness;
    scene.finer_refused = true;
    scene.frame_rows = 0;
    scene.frame_material_room = 0;
    scene.material_area /= 4;
    scene.material_rows /= 4;
    scene.last_frame_material_area /= 4;
}

} // namespace

bool shaders_draw(
    const oa::present::scene::Frame& frame, const present::shader_packs::UnitShading& shading
) noexcept {
    return std::ranges::any_of(frame.meshes, [&](const MeshDraw& mesh) {
        return mesh.drawn && picked_id(mesh) != 0 && shading.draws(pack_unit_state(mesh));
    });
}

bool build(const Inputs& supplied, Scene& scene, std::string& error) {
    Inputs inputs = supplied;
    if (inputs.root_prefix_enabled) {
        const auto& memo = scene.root_prefix_bounds;
        if (inputs.root_prefix_bounds != &memo || inputs.root_prefix_bounds_epoch != memo.epoch ||
            !memo.prepared)
            begin_root_prefix_bounds(inputs, scene);
        scene.root_prefix_bounds.prepared = false;
    }

    struct BoundsLease {
        RootPrefixBoundsMemo* memo{};

        ~BoundsLease() {
            if (memo)
                for (auto& record : memo->draws)
                    record.recipe = {};
        }
    } bounds_lease{inputs.root_prefix_enabled ? &scene.root_prefix_bounds : nullptr};

    auto& update = scene.atlas_update;
    update.previous_revision = scene.texture_revision;
    update.first_row = update.frame_first_row = scene.texture_height;
    update.end_row = update.frame_end_row = 0;
    update.regions.clear();
    scene.out_of_room = false;
    scene.frame_palette = nullptr;
    scene.terrain_demand_hits = 0;

    struct TexelsLease {
        HeldTexels& held;

        ~TexelsLease() { held = {}; }
    } texels_lease{scene.held_texels};

    scene.held_texels.frame_materials = std::move(scene.frame.materials);
    scene.frame.materials.clear();

    try {
        if (inputs.terrain == nullptr || inputs.palette == nullptr || inputs.frame == nullptr ||
            (!inputs.planned.empty() && inputs.planned.size() != inputs.frame->meshes.size()))
            throw std::runtime_error("experimental renderer has no prepared match scene");
        scene.frame_palette_digest = mix_bytes(hash_start, *inputs.palette);
        scene.frame_palette = inputs.palette;
        find_colours(inputs, scene);
        if (!whole_terrain(*inputs.terrain))
            throw std::runtime_error("experimental renderer received incomplete terrain");
        take_terrain(
            *inputs.terrain, inputs.ground_picture.texels_per_pixel != 0, scene.terrain_grid
        );
        inputs.map = &scene.terrain_grid;
        for (const auto& draw : inputs.planned)
            if (draw.root_prefix && !root_prefix_supported(inputs, draw, *draw.root_prefix))
                throw std::runtime_error("Root prefix draw needs ordinary model preparation");
        if (inputs.left > inputs.right || inputs.top > inputs.bottom)
            throw std::runtime_error("experimental renderer received a reversed terrain crop");
        if (scene.texture_width == 0 || scene.texture_height == 0 ||
            scene.texture_width > maximum_atlas_edge || scene.texture_height > maximum_atlas_edge)
            throw std::runtime_error("experimental renderer received an invalid atlas size");
        // A camera that has moved since the last frame holds the tiles in
        // their squares until it has stood still for camera_settle_frames
        // frames. A move is from one picture to another.
        const bool camera_known = scene.camera_width != 0 && scene.camera_height != 0 &&
                                  inputs.clip_width != 0 && inputs.clip_height != 0;
        const bool camera_moved =
            camera_known &&
            (scene.camera_projection != inputs.clip_projection ||
             scene.camera_width != inputs.clip_width || scene.camera_height != inputs.clip_height);
        if (camera_moved)
            scene.camera_settling_frames = camera_settle_frames;
        else if (scene.camera_settling_frames != 0)
            --scene.camera_settling_frames;
        // How the picture moved since the last frame, which the ground drawn
        // ahead of a moving camera expects it to go on moving by.
        std::array<float, 12> motion{};
        if (camera_moved && scene.camera_width == inputs.clip_width &&
            scene.camera_height == inputs.clip_height)
            for (std::size_t index = 0; index < motion.size(); ++index)
                motion[index] = inputs.clip_projection[index] - scene.camera_projection[index];
        scene.camera_projection = inputs.clip_projection;
        scene.camera_width = inputs.clip_width;
        scene.camera_height = inputs.clip_height;
        bool holding = inputs.tiles_hold_while_moving && scene.camera_settling_frames != 0;
        // Once a moving camera has packed the atlas, it holds what no
        // settled camera's would until it is next emptied.
        scene.moving_packing = scene.moving_packing || holding;
        // The terrain takes the atlas at its largest, less room for the other
        // materials: in full squares while every tile it draws fits so, and
        // otherwise the tiles nearest the camera in the larger squares that fit.
        constexpr uint64_t atlas_area = uint64_t{maximum_atlas_edge} * maximum_atlas_edge;
        // A camera at rest tries its reduced pictures at twice their edges.
        // While it moves it keeps them, so that they do not change with
        // every frame, and it asks at most once each time it comes to rest.
        // A size refused at rest, or a larger one, is not asked for again for
        // a while, unless the last frame drew a quarter less than the one
        // refused.
        if (camera_moved)
            scene.finer_refused = false;
        if (scene.finer_wait_frames != 0)
            --scene.finer_wait_frames;
        const uint64_t last_draws = uint64_t{scene.model_count} + scene.sprite_count;
        const bool may_try = scene.finer_wait_frames == 0 ||
                             scene.coarseness > scene.finer_refused_coarseness + 1 ||
                             last_draws * 4 < scene.finer_refused_draws * 3;
        const bool finer = scene.coarseness != 0 && scene.camera_settling_frames == 0 &&
                           !scene.finer_refused && may_try;
        if (finer) {
            empty_atlas(scene, inputs.pool);
            --scene.coarseness;
            scene.material_area *= 4;
            scene.material_rows *= 4;
            scene.last_frame_material_area *= 4;
            scene.moving_packing = false;
            scene.ground_ahead.active = false;
        }
        const uint32_t first_coarseness = scene.coarseness;
        uint64_t starting_room = atlas_area - std::min(atlas_area, material_room(scene));
        // Pictures packed below the ground take whole rows. An area budget
        // still plans every tile full, the squares fill the atlas, and the
        // pictures miss, so the next try halves the ground. Leave this
        // frame's picture rows out of the plan, the same way a new scene
        // would: the ground keeps the largest squares that fit beside them.
        const uint32_t rows = picture_rows(inputs, scene);
        if (rows != 0) {
            // A band of full squares, or of the next size down when the
            // pictures leave less than one full band. No band at all is a
            // room of one, which plans the smallest squares, rather than
            // the whole atlas: that plan fills it and the pictures miss.
            const uint32_t used = std::min(rows, maximum_atlas_edge);
            uint32_t edge = full_terrain_square;
            uint32_t bands = used >= maximum_atlas_edge ? 0 : (maximum_atlas_edge - used) / edge;
            while (bands == 0 && edge > smallest_terrain_square) {
                edge /= 2;
                bands = (maximum_atlas_edge - used) / edge;
            }
            const uint64_t by_rows =
                bands == 0 ? uint64_t{1} : uint64_t{bands} * edge * maximum_atlas_edge;
            if (by_rows < starting_room)
                starting_room = by_rows;
        }
        bench_timers::Span surveying(bench_timers::Stage::survey);
        renderer_live_sight::read_fog_cells(inputs.sight, scene.sight_fog);
        std::vector<TileDemand> measured_demand;
        const auto demand = terrain_demand(inputs, scene, starting_room, measured_demand);
        // A view whose terrain last had to halve its room, surveying as many
        // tiles, starts in the room it fitted (Scene::terrain_room) rather
        // than emptying the atlas twice more to find it again. Fewer
        // pictures than that frame drew leave more room, so the ground is
        // planned in the room this frame starts with when that is finer.
        uint64_t room = starting_room;
        // The frame lists the sprites and models this build will pack. Fewer
        // than the frame that last reduced the ground is what lets that
        // ground be planned finer (Scene::terrain_room_pictures).
        const std::size_t pictures =
            inputs.frame == nullptr ? 0
                                    : inputs.frame->sprites.size() + inputs.frame->meshes.size();
        if (!demand.empty() && demand.size() == scene.terrain_room_tiles) {
            const auto fitted = std::min(room, scene.terrain_room);
            const bool fewer_pictures =
                scene.terrain_room_pictures != 0 && pictures < scene.terrain_room_pictures;
            const bool finer_ground =
                fewer_pictures &&
                planned_area(demand, plan_terrain(demand, starting_room, holding)) >
                    planned_area(demand, plan_terrain(demand, fitted, holding));
            if (!finer_ground)
                room = fitted;
        }
        auto plan = plan_terrain(demand, room, holding);
        plan.exact = scene.moving_packing;
        surveying.stop();
        // Far out over a large map, the ground is drawn from fewer height
        // samples, as few as keep its triangles within the frame's
        // geometry budget: fewer than the last frame that ran out found
        // too many, and twice as few each time this frame runs out.
        const auto crop = terrain_crop(inputs);
        const uint64_t cells = static_cast<uint64_t>((crop.right - crop.left) / cell_edge + 1) *
                               static_cast<uint64_t>((crop.bottom - crop.top) / cell_edge + 1);
        int32_t step = 1;
        while (cells / (static_cast<uint64_t>(step) * step) > scene.terrain_square_limit &&
               step < coarsest_terrain_step)
            step *= 2;
        // Retry with only this frame's materials, growing to the bounded
        // maximum when the smaller atlas has filled. Old map and animation
        // variants therefore cannot exhaust the cache permanently. A frame
        // whose materials still do not fit gives its terrain half the room,
        // and then a quarter. One that is still too much holds its pictures
        // at half their edges, and again, before the frame is given up.
        constexpr uint32_t attempts = 4;
        // A ground held in smaller squares, or beside reduced pictures, that
        // now takes a quarter fewer tiles is a closer view. Pack it from the
        // first row, as a new scene does, rather than into the squares the
        // wider view left. A view that only scrolls keeps its atlas, and so
        // does one whose pictures would not fit at their own edges.
        const bool pictures_fit =
            scene.coarseness == 0 ||
            uint64_t{scene.material_rows} << (2U * scene.coarseness) <= maximum_atlas_edge;
        if (!holding && pictures_fit && !demand.empty() &&
            demand.size() * 4 <= scene.terrain_cut_tiles * 3) {
            // A coarser picture scale belonged to the view that ran out of
            // room. This view packs as a new scene does, at the pictures'
            // own edges.
            while (scene.coarseness != 0) {
                scene.material_area *= 4;
                scene.material_rows *= 4;
                scene.last_frame_material_area *= 4;
                --scene.coarseness;
            }
            scene.finer_refused = false;
            empty_atlas(scene, inputs.pool);
            scene.last_used.clear();
            scene.terrain_cut_tiles = 0;
        }
        bool emptied = scene.next_x == 0 && scene.next_y == 0 && scene.materials.empty() &&
                       scene.terrain_materials.empty();
        bool frame_rows_released = false;
        // A moving camera's ground may reach beyond the picture's margin
        // until its triangles do not fit.
        bool widen = true;
        bool contained_ground_retried = false;
        for (uint32_t attempt = 0; attempt < attempts;) {
            scene.last_attempt = attempt + 1 == attempts && scene.coarseness == coarsest_pictures;
            scene.foresees = emptied && camera_known && !camera_moved && !holding &&
                             !scene.last_attempt && !scene.last_used.empty();
            // The ground listed from a kept ground stays at the head of the
            // vertices for a frame that lists the same (run_passes).
            if (scene.listed_ground_revision != 0)
                scene.vertices.resize(std::min(scene.vertices.size(), scene.listed_ground_count));
            else
                scene.vertices.clear();
            scene.unit_ranges.clear();
            scene.translucent_vertices.clear();
            scene.translucent_ranges.clear();
            scene.shaded_ranges.clear();
            clear_cards(scene.cards);
            scene.shadow_count = 0;
            scene.model_count = 0;
            scene.body_lod_counts = {};
            scene.sprite_count = 0;
            scene.particle_count = 0;
            scene.nano_particle_count = 0;
            scene.line_count = 0;
            scene.packed_material_area = 0;
            scene.packed_material_rows = 0;
            scene.frame.next_x = 0;
            scene.frame.next_y = 0;
            scene.frame.row_height = 0;
            scene.frame.materials.clear();
            scene.frame.packed = 0;
            scene.frame.material_area = 0;
            scene.frame.spilled_area = 0;
            scene.frame.effect_area = 0;
            scene.frame.row_demand = 0;
            scene.passes.frame.material_area = 0;
            scene.passes.frame.spilled_area = 0;
            scene.passes.frame.effect_area = 0;
            scene.passes.frame.row_demand = 0;
            scene.frame.aircraft_shadows.clear();
            scene.texture_rgba.resize(
                static_cast<std::size_t>(scene.texture_width) * scene.texture_height * channels
            );
            // How much of the geometry budget the ground took, once drawn.
            std::size_t ground_vertices = maximum_vertices;
            try {
                using bench_timers::Span;
                using bench_timers::Stage;
                bool ground_kept{};
                {
                    const Span timed(Stage::terrain);
                    ground_kept = terrain(
                        inputs, scene, plan, step, camera_known && !camera_moved, widen, motion
                    );
                }
                ground_vertices = scene.terrain_vertex_count;
                const auto& ahead = scene.ground_ahead;
                run_passes(
                    inputs,
                    scene,
                    ground_kept,
                    ahead.active
                        ? std::min(ahead.bands_a_frame, ahead.bands.size() - ahead.bands_drawn)
                        : 0
                );
                const Span water_and_rest(Stage::water);
                // The half-transparent units over everything opaque, under
                // the water's surface.
                for (auto range : scene.translucent_ranges) {
                    range.first_vertex += scene.vertices.size();
                    scene.unit_ranges.push_back(range);
                }
                for (auto& range : scene.shaded_ranges)
                    range.first_vertex += scene.vertices.size();
                scene.vertices.insert(
                    scene.vertices.end(),
                    scene.translucent_vertices.begin(),
                    scene.translucent_vertices.end()
                );
                if (scene.unit_detail_active) {
                    scene.vertices.insert(
                        scene.vertices.end(), scene.detail_water.begin(), scene.detail_water.end()
                    );
                } else {
                    water_surface(inputs, scene);
                    water_disturbances(inputs, scene);
                }
                const std::size_t listed = scene.vertices.size() + scene.cards.vertices;
                if (listed > maximum_vertices)
                    throw GeometryFull();
                // A frame with a third of the budget to spare has room for
                // the next wider margin.
                if (scene.moving_margin_part != 1 && listed < maximum_vertices / 3 * 2)
                    scene.moving_margin_part =
                        std::max(scene.moving_margin_part * 2, least_margin_part);
                // Every other material this frame draws was packed into the
                // emptied atlas, so their area is what they need.
                if (emptied) {
                    scene.material_area = scene.packed_material_area + scene.frame.material_area;
                    scene.material_rows = scene.packed_material_rows;
                }
                scene.last_frame_material_area = scene.frame.material_area;
                std::swap(scene.last_used, scene.passes.used);
                if (room < starting_room) {
                    scene.terrain_room = room;
                    scene.terrain_room_tiles = demand.size();
                    scene.terrain_room_pictures = pictures;
                } else {
                    scene.terrain_room_tiles = 0;
                    scene.terrain_room_pictures = 0;
                }
                if (!demand.empty())
                    scene.terrain_cut_tiles =
                        plan.squares.empty() && scene.coarseness == 0
                            ? 0
                            : std::max(scene.terrain_cut_tiles, demand.size());
                break;
            } catch (const GeometryFull&) {
                // A frame tried again draws its ground afresh.
                scene.ground_ahead.active = false;
                // A contained picture can use wider ground than it needs.
                // Give its own crop room before reducing terrain detail.
                if (inputs.ground_holds_contained_views && !contained_ground_retried &&
                    scene.ground_kept &&
                    scene.ground_source.clip_projection != inputs.clip_projection) {
                    contained_ground_retried = true;
                    scene.ground_kept = false;
                    widen = false;
                    continue;
                }
                // The ground beyond a moving camera's picture goes first.
                if (widen && scene.ground_source.picture_margin != 0) {
                    widen = false;
                    // The frames after this one try less of it.
                    scene.moving_margin_part = scene.moving_margin_part > least_margin_part
                                                   ? scene.moving_margin_part / 2
                                                   : 0;
                    scene.ground_kept = false;
                    continue;
                }
                // Fewer height samples help only where the ground takes
                // most of the budget.
                if (step >= coarsest_terrain_step || ground_vertices < maximum_vertices / 2)
                    throw;
                scene.terrain_square_limit = std::min(
                    scene.terrain_square_limit, cells / (static_cast<uint64_t>(step) * step) / 2
                );
                step *= 2;
            } catch (const AtlasFull& full) {
                scene.ground_ahead.active = false;
                bench_timers::count_atlas_emptied();
                // What a moving camera packs beyond a settled one's, its
                // wider ground and the squares it holds, goes before the
                // ground's detail and the pictures' do: an emptied atlas
                // that could not hold it packs this frame as a settled
                // camera's, so that a view always fits moving if it fits at
                // rest.
                if (holding && emptied) {
                    holding = false;
                    widen = false;
                    scene.moving_packing = false;
                    attempt = 0;
                    room = starting_room;
                    plan = plan_terrain(demand, room, holding);
                    empty_atlas(scene, inputs.pool);
                    continue;
                }
                scene.moving_packing = holding;
                // Rows kept for the frame's own materials are given up once
                // before the ground's squares are cut. A picture that missed,
                // or the ground itself where those rows were what left it
                // short, is tried again in the room it started with. Do not
                // spend the ordinary detail-reduction attempts on that retry.
                const bool release_frame_rows =
                    !frame_rows_released && emptied && scene.frame_rows != 0;
                if (release_frame_rows) {
                    frame_rows_released = true;
                } else if (++attempt == attempts) {
                    if (scene.coarseness == coarsest_pictures)
                        throw;
                    coarsen_pictures(scene);
                    empty_atlas(scene, inputs.pool);
                    attempt = 1;
                    emptied = true;
                    frame_rows_released = false;
                    starting_room = atlas_area - std::min(atlas_area, material_room(scene));
                    room = std::min(starting_room, atlas_area / 2);
                    plan = plan_terrain(demand, room, holding);
                    plan.exact = scene.moving_packing;
                    continue;
                }
                // The rows kept for the frame's own materials hold half as
                // much again as a frame packs, as the terrain leaves the
                // other materials room.
                const uint64_t frame_need = std::max(
                    {scene.last_frame_material_area,
                     scene.frame.material_area,
                     scene.passes.frame.material_area}
                );
                const uint32_t row_demand =
                    std::max(scene.frame.row_demand, scene.passes.frame.row_demand);
                const uint32_t frame_limit = frame_rows_released ? 0 : maximum_atlas_edge / 2;
                const auto frame_rows = std::min(
                    frame_limit,
                    std::max(
                        static_cast<uint32_t>(
                            (frame_need / 2 * 3 + uint64_t{maximum_atlas_edge} * frame_row_step -
                             1) /
                            (uint64_t{maximum_atlas_edge} * frame_row_step)
                        ) * frame_row_step,
                        (row_demand + frame_row_step - 1) / frame_row_step * frame_row_step
                    )
                );
                scene.frame_rows = frame_rows;
                // The terrain leaves the rows now kept for the frame's own
                // materials beside the others', from this attempt on and in
                // the frames after it (Scene::frame_material_room). Only a
                // material the atlas at its largest refused moves it; an
                // atlas growing to its largest does not.
                if (frame_rows == 0)
                    scene.frame_material_room = 0;
                else if (
                    full.material_height != 0 && scene.texture_width == maximum_atlas_edge &&
                    scene.texture_height == maximum_atlas_edge
                )
                    scene.frame_material_room =
                        (uint64_t{scene.material_rows} / 2 * 3 + frame_rows) * maximum_atlas_edge;
                const uint64_t left = atlas_area - std::min(atlas_area, material_room(scene));
                if (left < starting_room) {
                    starting_room = left;
                    if (room > starting_room) {
                        room = starting_room;
                        plan = plan_terrain(demand, room, holding);
                    }
                }
                // An emptied atlas at its largest could not hold the plan.
                // Otherwise the atlas is emptied for it, and the frame plans
                // from the room it would start with had none been
                // remembered, as the frames before it did.
                if (release_frame_rows) {
                    // Try this ground with the persistent path's original room
                    // before reducing its detail further.
                } else if (
                    emptied && scene.texture_width == maximum_atlas_edge &&
                    scene.texture_height == maximum_atlas_edge
                ) {
                    room = std::min(room, planned_area(demand, plan)) / 2;
                    plan = plan_terrain(demand, room, holding);
                } else if (room != starting_room) {
                    room = starting_room;
                    plan = plan_terrain(demand, room, holding);
                }
                plan.exact = scene.moving_packing;
                emptied = true;
                empty_atlas(scene, inputs.pool);
            }
        }
        if (finer) {
            if (scene.coarseness != first_coarseness) {
                scene.finer_wait_frames = refused_size_frames;
                scene.finer_refused_coarseness = first_coarseness;
                scene.finer_refused_draws = uint64_t{scene.model_count} + scene.sprite_count;
            } else if (first_coarseness <= scene.finer_refused_coarseness) {
                scene.finer_wait_frames = 0;
            }
        }
        grow_frame_rows(scene);
        card_ground(scene);
        if (scene.atlas_update.first_row > scene.atlas_update.end_row) {
            scene.atlas_update.first_row = 0;
            scene.atlas_update.end_row = 0;
        }
        if (scene.atlas_update.frame_first_row > scene.atlas_update.frame_end_row) {
            scene.atlas_update.frame_first_row = 0;
            scene.atlas_update.frame_end_row = 0;
        }
        scene.frame_palette = nullptr;
        error.clear();
        return true;
    } catch (const std::exception& exception) {
        scene.frame_palette = nullptr;
        scene.card_ground = {};
        scene.out_of_room = dynamic_cast<const OutOfRoom*>(&exception) != nullptr;
        scene.last_used.clear();
        scene.listed_ground_revision = 0;
        scene.vertices.clear();
        scene.unit_ranges.clear();
        clear_cards(scene.cards);
        scene.shadow_count = 0;
        scene.terrain_vertex_count = 0;
        scene.model_count = 0;
        scene.body_lod_counts = {};
        scene.sprite_count = 0;
        scene.particle_count = 0;
        scene.nano_particle_count = 0;
        scene.line_count = 0;
        error = exception.what();
        return false;
    }
}

bool prepare_ground_queries(Scene& scene, platform::job_pool::Pool* pool) noexcept {
    const auto count = scene.terrain_vertex_count;
    const auto revision = scene.ground_revision;
    const bool retained_base =
        revision == scene.kept_ground_revision && scene.ground_vertices.size() == count;
    const bool retained_cut = scene.cut_source == scene.kept_ground_revision &&
                              scene.cut_revision == revision && scene.cut_ground.size() == count;
    if (scene.frame_palette != nullptr || !scene.ground_kept || scene.kept_ground_revision == 0 ||
        revision == 0 || (!retained_base && !retained_cut) || count == 0 || count % 3 != 0 ||
        count > maximum_vertices || count > scene.vertices.size() ||
        scene.card_ground.revision != revision || scene.card_ground.vertex_count != count)
        return false;
    try {
        GroundIndices indices;
        indices.revision = revision;
        list_ground(scene, std::span<const Vertex>(scene.vertices).first(count), indices, pool);
        const auto key = ground_index_key(revision, count);
        return indices.world.has_value() && scene.ground_index_cache.valid &&
               scene.ground_index_cache.key == key;
    } catch (...) {
        // No query can observe a partially prepared index. The first actual
        // effect retains its ordinary build and failure order.
        scene.ground_index_cache.valid = false;
        return false;
    }
}
} // namespace oa::app::renderer_live_scene
