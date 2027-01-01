// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "team_glow.hpp"
#include "renderer_live_gpu.hpp"
#include "ground_index_build.hpp"
#include "renderer_live_models.hpp"
#include "renderer_water.hpp"
#include "oa/present/card_scene/runtime_full.hpp"
#include "world_draws.hpp"
#include "oa/present/card_scene/body_lod_counts.hpp"
#include "scene_model_work_counts.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/platform/job_pool.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace oa::app::renderer_live_scene {

/// A material rectangle in the experimental renderer's bounded atlas.
struct AtlasRect {
    uint32_t x{};
    uint32_t y{};
    uint32_t width{};
    uint32_t height{};

    [[nodiscard]] bool operator==(const AtlasRect&) const = default;
};

/// Bytes of one tile's palette indices.
inline constexpr std::size_t terrain_tile_bytes =
    std::size_t{present::scene::terrain_cell_edge} * present::scene::terrain_cell_edge;

/// The scene's own copy of the map's grids, taken again when the terrain
/// source has another revision, so that the drawing threads never ask the
/// source.
struct TerrainGrid {
    const void* context{};       ///< TerrainSource::context it was taken from
    uint64_t revision{};         ///< TerrainSource::revision it was taken at
    uint32_t attribute_width{};  ///< height cells across, two to a tile's edge
    uint32_t attribute_height{}; ///< height cells down
    uint32_t tile_width{};       ///< tiles across
    uint32_t tile_height{};      ///< tiles down
    /// A graphics pack's picture covers the map (Inputs::ground_picture), so
    /// each place is a tile of its own.
    bool covered{};
    /// Tiles along one edge of each of the source's pictures.
    uint32_t picture_tiles{};
    /// The tiles the source's pictures hold. A place without a picture names
    /// this one, which there is not.
    uint32_t tile_count{};
    std::vector<uint8_t> heights{}; ///< row by row
    /// Each place's tile: its picture's tiles before it, row by row, and
    /// those of the pictures before.
    std::vector<uint32_t> tile_indices{};
};

/// How bright the art of a map's banks is, by which a bank tells the rows of
/// its own rock from the snow, sand or grass at its edges. It is read once a
/// map, on the thread that builds the frame, for the drawing threads.
struct GroundTones {
    static constexpr int32_t across = 8; ///< pixels a tone is of
    static constexpr int32_t columns = present::scene::terrain_cell_edge / across; ///< in a tile
    static constexpr uint32_t none = 0xFFFFFFFF; ///< a tile no bank shows
    using Tile = std::array<uint8_t, std::size_t{present::scene::terrain_cell_edge} * columns>;

    std::vector<uint32_t> places{}; ///< each tile's place in tiles, or none
    std::vector<Tile> tiles{};      ///< the tones of each row of a tile, row by row
    const void* map{};              ///< TerrainGrid::context they were read from
    uint64_t revision{};            ///< TerrainGrid::revision then
    bool covered{};                 ///< TerrainGrid::covered then
    PaletteBytes palette{};         ///< the colours they were read in
    uint64_t number{};              ///< differs between any two readings; 0 before the first
};

/// Exact source bytes backing a reusable terrain atlas rectangle.
struct TerrainMaterial {
    std::array<uint8_t, terrain_tile_bytes> pixels{};
    AtlasRect rectangle{};
    uint64_t drawn{}; ///< the last terrain pass to draw it (Scene::terrain_passes)
};

/// One terrain tile a frame draws, and its nearest painted cell's depth.
struct TileDemand {
    uint64_t key{};
    float nearest{};
};

/// The exact inputs of a terrain tile survey, beside its owned source bytes.
struct TerrainDemandKey {
    const void* map{};                    ///< TerrainGrid::context
    std::array<uint32_t, 4> dimensions{}; ///< height and tile grids, across then down
    std::array<int32_t, 4> crop{};
    std::array<uint32_t, 4> depth{}; ///< exact bits of the projection's depth row
    std::array<uint64_t, 3> float_control{};

    /// Compares the survey's scalar sources exactly.
    /// @param other the other survey's scalar sources
    /// @return true when every scalar matches
    [[nodiscard]] bool operator==(const TerrainDemandKey& other) const = default;
};

/// Retains one tile survey only while its complete source still matches.
struct TerrainDemandCache {
    /// The cache and its owned buffers retain at most four MiB.
    static constexpr std::size_t storage_limit = 4U * 1024U * 1024U;
    TerrainDemandKey key{};
    /// Heights, tile indices, then each tile origin's black-fog classification.
    std::vector<uint8_t> source{};
    std::vector<TileDemand> demand{};
    bool valid{};

    /// Returns the cache and its owned buffer capacities in bytes.
    /// @return retained bytes, excluding allocator bookkeeping
    [[nodiscard]] std::size_t storage_bytes() const noexcept {
        return sizeof(*this) + source.capacity() + demand.capacity() * sizeof(TileDemand);
    }
};

static_assert(sizeof(TerrainDemandCache) < TerrainDemandCache::storage_limit);

/// What a frame's ground is drawn from, beside the tiles' art and their
/// squares in the atlas: the map's heights and tiles, the crop, the
/// picture, the detail and the fog. Two frames drawn from the same, with
/// the same squares, draw the same ground; so do two whose pictures differ
/// by no more than the margin the ground was drawn with.
struct GroundSource {
    const void* map{};      ///< TerrainGrid::context
    uint32_t map_width{};   ///< height cells across
    uint32_t map_height{};  ///< height cells down
    uint32_t tile_width{};  ///< tiles across
    uint32_t tile_height{}; ///< tiles down
    uint32_t tile_count{};  ///< every tile drawn is below it
    std::vector<uint8_t> heights{};
    uint8_t lowest{};  ///< the least of heights
    uint8_t highest{}; ///< the greatest of heights
    std::vector<uint32_t> tile_indices{};
    /// The painted rectangle drawn, in map pixels.
    std::array<int32_t, 4> crop{};
    int32_t step{}; ///< height cells a side of each square of ground drawn
    bool distant{}; ///< planar tiles are drawn whole
    int32_t fog_divisions{};
    /// The picture the ground was drawn for.
    std::array<float, 12> clip_projection{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    /// How much further beyond the picture's edges, in its pixels, the
    /// ground was drawn, for the pictures of the frames after it while the
    /// camera moves: none for the picture's own ground.
    float picture_margin{};
    uint32_t texture_width{};
    uint32_t texture_height{};
    /// What the fog shows of each sight cell: in sight, out of sight or
    /// never mapped, the ground's whole dependence on the sight.
    std::vector<uint8_t> fog{};
    int32_t sight_width{};
    int32_t sight_height{};
    bool mapping{}; ///< ground beyond the sight cells is never mapped
    bool dithered{};
    float unseen{};         ///< the brightness of ground out of sight
    bool greys{};           ///< which the grey palette shows, and not black
    bool unmapped_greys{};  ///< ground greys as it fades to ground never mapped
    bool contained_views{}; ///< contained camera pictures may share this ground
    /// Where the map's picture shows its water art, which each ground
    /// vertex takes (Vertex::water_art), and the sample of it the ground
    /// was drawn from (renderer_water::SurfaceCache::sample_number); none
    /// takes all the ground under the sea as water art.
    const renderer_water::SurfaceCache* water_surface{};
    uint64_t water_sample{};
    /// The tones of the banks' art, and their GroundTones::number; none until
    /// a view shows the back of a bank.
    const GroundTones* tones{};
    uint64_t tones_number{};
    std::array<uint64_t, 3> float_control{};

    [[nodiscard]] bool operator==(const GroundSource&) const = default;
};

/// One band of a frame's ground, rows of it drawn apart from the others on
/// a drawing thread, into a list of its own: a row of tiles, or a row of
/// the squares drawn far out. Until its tiles are packed and the band is
/// placed in the atlas, each vertex holds in place of its atlas coordinates
/// its tile's left edge (u), its painted row (v), its tile's top edge
/// (terrain_x) and its tile's place in tiles (terrain_size), each a whole
/// number below 2^24 but the row, so that a float holds every one exactly.
struct GroundBand {
    int32_t top{};    ///< the first painted row of the band's cells
    int32_t bottom{}; ///< the row after its last
    std::vector<renderer_live_gpu::Vertex> vertices{};
    /// The tile keys the band draws, each once, in the order it first draws them.
    std::vector<uint64_t> tiles{};
    std::unordered_map<uint64_t, uint32_t> places{}; ///< each key's place in tiles
    std::vector<AtlasRect> squares{};                ///< each tile's square, once packed
    /// The band's height samples and their fog, reused from frame to frame.
    std::vector<std::array<float, 2>> samples{};
    std::vector<bool> merged_columns{}; ///< the columns of tiles drawn whole
    std::exception_ptr failure{};       ///< a failure, raised in the bands' order
    bool overflow{};                    ///< it held more vertices than a frame may
    uint64_t nanoseconds{};             ///< for the bench: the time drawing it took
};

/// A structure's plot, the ground levelled under it: the map rectangle it
/// covers, in map pixels across and world rows down, and the height the
/// ground lies at inside it.
struct Foundation {
    float left{};
    float right{};
    float top{};
    float bottom{};
    float height{};

    [[nodiscard]] bool operator==(const Foundation&) const = default;
};

/// A band of a ground's triangles with the structures' plots cut into it.
struct GroundCutBand {
    std::vector<renderer_live_gpu::Vertex> vertices{};
    bool cut{}; ///< a plot reached its triangles
    std::exception_ptr failure{};
    uint64_t nanoseconds{}; ///< for the bench: the time cutting it took
};

/// The ground of a moving camera drawn ahead of it: band by band on the
/// drawing threads, over the frames before the kept ground's margin runs
/// out, for the picture the camera is expected to show by then, from the
/// same as the kept ground. While the kept ground still draws, its tiles
/// are packed a share a frame as its bands are drawn, its vertices placed
/// once every band is drawn and every tile packed, the structures' plots
/// cut into it a share of its bands a frame, and what the card takes sent
/// to it a share a frame. It is taken as the kept ground as soon as it
/// covers the frame's picture, once sent; or, past the kept ground's
/// margin first, as it is, the rest done in the frame that takes it.
struct GroundAhead {
    bool active{}; ///< a ground is being drawn ahead
    /// What it is drawn from, with the crop, the picture and the margin it
    /// is drawn for.
    GroundSource source{};
    std::vector<GroundBand> bands{};
    std::size_t bands_drawn{};   ///< the bands drawn so far, from the first
    std::size_t bands_a_frame{}; ///< the bands each frame draws
    /// Its tiles, packed a share a frame without giving back any square the
    /// kept ground draws (the kept ground's tiles): the terrain pass that
    /// packs them, zero before the first; the bands whose tiles are listed;
    /// each tile key listed, in the order the ground first draws them, with
    /// its square once placed; the keys looked at so far; and those that
    /// gave their squares back, to be packed again, with the next key that
    /// may (unpack_larger_tile). One that cannot be packed so is packed in
    /// the frame that takes it.
    uint64_t pass{};
    std::unordered_set<uint64_t> kept_tiles{};
    std::size_t bands_listed{};
    std::vector<uint64_t> order{};
    std::unordered_map<uint64_t, AtlasRect> squares{};
    std::size_t tiles_packed{};
    std::vector<uint64_t> unpacked{};
    std::size_t next_unpack{};
    bool packed_late{};
    /// Every tile packed and its vertices placed in their squares; its cut
    /// begins the frame after.
    bool placed{};
    bool cut_waits{};
    uint64_t revision{}; ///< the revision it takes as the kept ground
    std::vector<renderer_live_gpu::Vertex> vertices{};
    std::vector<std::pair<uint64_t, AtlasRect>>
        tiles{}; ///< each tile key it draws, with its square
    /// The structures' plots cut into it, a share of its bands a frame, with
    /// the plots of the frame that cuts them: the cut ground, its bands,
    /// whether its cut began, the bands still to cut, the plots, and the
    /// revision the cut takes. No plots leave it uncut. When the plots
    /// change, the bands cut already that a changed plot reaches are cut
    /// again, and a cut sent to the card is sent again.
    bool cut{};
    bool cut_begun{};
    std::vector<std::size_t> cut_queue{};
    std::vector<GroundCutBand> cut_bands{};
    std::vector<Foundation> cut_plots{};
    std::vector<renderer_live_gpu::Vertex> cut_vertices{};
    uint64_t cut_revision{};
    /// Its vertices the card takes, the cut ground or the ground, sent to
    /// the card a share a frame once cut (renderer_live_gpu::KeptGround::next),
    /// and the rest at once in a frame after which the camera is expected
    /// to pass the kept ground's margin.
    std::size_t sent{};
    bool send_rest{};
};

/// Emitted triangle range belonging to a visible canonical unit.
struct UnitRange {
    uint16_t unit_id{};
    std::size_t first_vertex{};
    std::size_t vertex_count{};
};

/// A model's conservative geometry allowance and projected size, found
/// before the passes. Only finished, visible mobile units may become
/// markers; every other model keeps its ordinary rendering path.
struct UnitDetail {
    std::size_t surface{};
    std::size_t shadow{};
    float pixels{};
    /// How near the viewer its centre is, by the projection's depth row:
    /// larger is nearer, as renderer_live_camera's depths are.
    float depth{};
    float brightness{1};
    std::array<float, 3> center{};
    bool eligible{};
    bool marker{};
    /// The full conservative surface bound lies outside the active target.
    bool surface_outside{};
    /// The ordinary ground shadow is wholly outside the active shadow map.
    bool shadow_outside{};
    /// Coarse, animated physical geometry reserved before full meshes.
    std::size_t body_low_surface{}, body_low_shadow{};
    std::size_t body_medium_surface{}, body_medium_shadow{};
    uint64_t body_piece_mask{};
    uint64_t body_medium_piece_mask{};
    /// Zero keeps the original mesh, one is the low hull and two the medium hull.
    uint8_t body_lod{}, desired_body_lod{};
    bool body_available{};
    bool distance_marker{}, budget_marker{};
};

/// Texture choices that affect whether a local pose has a drawable face.
struct DetailPoseContext {
    uint8_t team{};
    bool image{}, depth_image{}, unlit{}, unfinished{}, building{}, moving_pieces_once_built{};

    [[nodiscard]] bool operator==(const DetailPoseContext&) const = default;
};

/// One piece's exact visible vertices beside a shared detail-pose summary.
struct DetailPosePiece {
    uint32_t object_index{};
    uint32_t point_count{};
    uint8_t flags{}; ///< MeshPiece::flags
};

/// Piece choices measured from one exact local pose in a read-only detail range.
/// The range fixes the projection and type registry; unit lighting, materials,
/// shadow allowance and final detail remain the current draw's decisions.
struct DetailBodyGeometry {
    const CardType* low_type{};
    const CardType* medium_type{};
    uint64_t low_piece_mask{}, medium_piece_mask{};
    std::size_t low_surface{}, medium_surface{};
    bool measured{}, valid{};
};

/// Exact local extrema and front-face eligibility shared within one build.
struct DetailPose {
    const present::scene::MeshModel* mesh{};
    const formats::objects3d::Model* model{};
    DetailPoseContext context{};
    uint32_t first_piece{}, piece_count{}, first_point{};
    std::array<int32_t, 3> least{}, greatest{};
    bool bounded{}, face_checked{}, has_face{};
    DetailBodyGeometry body_geometry{};
};

/// One bounded detail-pose lookup slot; zero names no summary.
struct DetailPoseSlot {
    uint64_t digest{};
    uint32_t pose{}; ///< the summary's index plus one
};

/// The bucket a ground triangle is listed in, the one holding its least
/// place along both axes, and how many buckets further its bounds reach.
struct GroundBucket {
    uint16_t bucket{}; ///< counted row by row
    uint8_t columns{}; ///< the further buckets along the first axis, at most 255
    uint8_t rows{};    ///< the further buckets along the second axis, at most 255
};

/// Scalar geometry of one owned ground index, sufficient to restore its queries.
struct GroundIndexLayout {
    double reach{};
    std::array<double, 2> low{}, high{};
    double edge{}, inverse_edge{};
    std::size_t columns{}, rows{};
    std::array<std::size_t, 2> listed_reach{};
    std::array<double, 2> listed_extent{}; ///< a listed triangle's greatest extent along each axis
};

/// Exact world coordinates of one rendered ground vertex, without its GPU attributes.
struct GroundCoordinate {
    float x{}, z{}, height{};
};

static_assert(sizeof(GroundCoordinate) == 3 * sizeof(float));

/// Restores the index only while its retained geometry matches. The index
/// lies along world x and z, so the camera's turning never changes it.
struct GroundIndexCache {
    GroundIndexKey key{};
    GroundIndexLayout layout{};
    bool valid{};
    uint64_t attempts{}; ///< Scene-cache-local build attempts, including unfinished ones
};

/// Per-build index work, written before sprite jobs or under their shared index lock.
struct GroundIndexWork {
    uint64_t builds{}, hits{}, triangles{}, build_nanoseconds{};
    GroundIndexBuilds diagnostics{};
};

/// The memory a frame lists its ground's triangles in by place, for the
/// effect cards' ground queries; the scene keeps it so that each frame
/// reuses it.
struct GroundIndexMemory {
    /// Each triangle's least and greatest place along the index's first
    /// axis, then along its second.
    std::vector<std::array<float, 4>> bounds{};
    std::vector<GroundBucket> buckets{}; ///< each triangle's bucket
    /// Where each bucket's triangles begin in triangles, and after the last
    /// bucket the end of triangles.
    std::vector<uint32_t> starts{};
    std::vector<uint32_t> triangles{}; ///< the triangles of every bucket
    /// The triangles reaching too many buckets to be listed in one, which
    /// every query tests.
    std::vector<uint32_t> oversized{};
};

/// The frame's own materials, packed into the rows the atlas keeps for them
/// (Scene::frame_rows): the shadows units cast from their pictures and new
/// colored effect variants, packed afresh each frame.
struct FramePacking {
    uint32_t next_x{};
    uint32_t next_y{}; ///< counted from the first of Scene::frame_rows
    uint32_t row_height{};
    /// The materials packed this frame, by digest.
    std::unordered_map<uint64_t, AtlasRect> materials{};
    /// The digests of the materials the rows hold, in the order they were
    /// packed: a frame that packs the same ones in the same order finds
    /// each where it is and writes none of them again.
    std::vector<uint64_t> order{};
    std::size_t packed{}; ///< the materials packed into the rows this frame
    /// The area of this frame's own materials so far; the rows are sized
    /// for the last whole frame's (Scene::last_frame_material_area).
    uint64_t material_area{};
    /// The area of this frame's own materials packed with the other
    /// materials for want of room in the rows.
    uint64_t spilled_area{};
    /// Unique colored effect texels requested from the frame rows.
    uint64_t effect_area{};
    /// Height reached by the packing requests, including the skyline of
    /// colored variants that do not fit their reserved rows yet.
    uint32_t row_demand{};
    /// The frame's blurred aircraft silhouettes, by their picture and blur.
    std::unordered_map<uint64_t, AtlasRect> aircraft_shadows{};
};

/// One unit's shadow, read from its picture before the frame's own
/// materials are packed: the material it casts, and where it lies.
struct ShadowPicture {
    uint32_t width{};  ///< the material's width
    uint32_t height{}; ///< its height
    /// The material's digest, as the atlas finds materials by.
    uint64_t digest{};
    /// For a soft aircraft shadow, its silhouette and blur, which the frame
    /// finds its blurred materials by (FramePacking::aircraft_shadows).
    uint64_t aircraft_key{};
    /// Where its material's coverage, or alpha, starts in its band's
    /// ShadowBand::texels.
    std::size_t texels{};
    float left{};      ///< the shadow's left edge, in map pixels
    float top{};       ///< its top edge, in world rows
    float strength{1}; ///< how dark it is, of the frame's own shadows' half
    /// An aircraft's soft shadow, which lies on the water under it.
    bool soft{};
    /// The place a painted model's shadow turns about with it
    /// (present::scene::MeshModel::painted).
    std::optional<present::scene::FixedPoint> turns_about{};
    AtlasRect rectangle{}; ///< its material in the atlas, once packed
};

/// The shadows of one band of the models' draws, in their order.
struct ShadowBand {
    std::vector<ShadowPicture> pictures{};
    /// Every shadow's material, its coverage or its alpha, one after another.
    std::vector<uint8_t> texels{};
    std::vector<uint8_t> pixels{}; ///< a picture decoded, reused from shadow to shadow
    /// A failure reading the band's pictures, raised in the passes' order.
    std::exception_ptr failure{};
    uint64_t nanoseconds{}; ///< for the bench: the time reading them took
};

/// A frame's own material that a frame packed while its passes ran at
/// once, and whose texels are written once the passes before are joined.
struct FrameWrite {
    AtlasRect rectangle{};
    uint32_t width{};     ///< the material's own width
    uint32_t height{};    ///< its height
    std::size_t band{};   ///< the ShadowBand holding its coverage
    std::size_t texels{}; ///< where its coverage starts in that band's texels
    bool alpha_coverage{};
};

/// How a pass came by a picture it draws with (MaterialUse).
enum class MaterialUseKind : uint8_t {
    palette,   ///< one of Scene::materials
    installed, ///< one of Scene::installed_faces, which a face can do without
    needed,    ///< one of Scene::installed_faces, which the frame makes room for
    effect,    ///< a colored effect, among the frame's own where its rows hold it
    shadows,   ///< no picture: here the units' shadows are packed
};

/// The colours of a glow, packed beside the frame's effects.
struct GlowMaterial {
    uint64_t digest{};
    std::optional<AtlasRect> rectangle{}; ///< none where the frame's rows had no room
};

/// A picture a pass drew with, at its own size.
struct MaterialUse {
    uint64_t digest{}; ///< its key among the pictures of its kind
    uint32_t width{};
    uint32_t height{};
    MaterialUseKind kind{};
};

/// The texels of the pictures a frame is expected to draw, taken from the
/// atlas before it is emptied, to be put back rather than made again. They
/// last for one build.
struct HeldTexels {
    /// Where a picture's rows start in texels, and its size in the atlas.
    struct Place {
        std::size_t first{};
        uint32_t width{};
        uint32_t height{};
    };

    std::unordered_map<uint64_t, Place> materials{};
    std::unordered_map<uint64_t, Place> installed_faces{};
    /// The places of the last frame's own materials, until this one writes
    /// its own there.
    std::unordered_map<uint64_t, AtlasRect> frame_materials{};
    std::shared_ptr<uint8_t[]> texels{};
    uint32_t coarseness{}; ///< the Scene::coarseness they were packed at
    bool taken{};          ///< this build has taken them
};

/// What the bands of a ground drawn within a frame (Scene::ground_bands)
/// were drawn from, beside the rest of Scene::ground_source, so that they are
/// not drawn again for the same ground.
struct DrawnBands {
    std::array<int32_t, 4> crop{};
    std::array<float, 12> clip_projection{};
    float margin{};
    std::vector<uint64_t> tiles{}; ///< the tiles they draw, each once, in order
    bool held{};                   ///< they hold that ground
};

/// The triangles one scene pass lists, apart from the other passes' so that
/// the passes can run at once, each on a drawing thread of its own; build()
/// joins the lists afterwards in the order the passes run in, one after
/// another. The scene keeps every list, so that each frame reuses it.
struct PassList {
    BodyLodCounts body_lod_counts{};
    std::vector<renderer_live_gpu::Vertex> vertices{};
    /// The units' ranges, counted from the list's first vertex.
    std::vector<UnitRange> unit_ranges{};
    /// The half-transparent units held back (Scene::translucent_vertices),
    /// their ranges counted from the first of them.
    std::vector<renderer_live_gpu::Vertex> translucent_vertices{};
    std::vector<UnitRange> translucent_ranges{};
    /// The held-back units a graphics pack's shader draws, counted from the
    /// first of the translucent vertices.
    std::vector<renderer_live_gpu::PackShadedRange> shaded_ranges{};
    /// The list with the structures' plots cut into it, for what lies on
    /// the ground, cut as far as cut_from.
    std::vector<renderer_live_gpu::Vertex> cut_vertices{};
    std::size_t cut_from{};     ///< the vertices of the list cut so far
    bool cut{};                 ///< a plot reached the vertices cut so far
    uint64_t cut_nanoseconds{}; ///< for the bench: the time cutting them took
    uint64_t flash_cells{};     ///< terrain cells split into triangles for flashes
    std::size_t peak{};         ///< the most vertices the list held at once
    uint32_t drawn{};           ///< the shadows, models, cards or particles listed
    uint32_t nano_particles{};
    uint32_t lines{}; ///< the lines listed after the particles
    /// The first of its draws the pass did not list, for want of a material
    /// not yet packed: the thread that builds the frame lists them once the
    /// passes before it are joined, and packs it. The pass's end once it
    /// has listed them all.
    std::size_t stopped{};
    /// The list's sizes as its draw began, which a pass stopped in it goes
    /// back to.
    std::size_t draw_vertices{};
    std::size_t draw_translucent{};
    std::size_t draw_ranges{};
    std::exception_ptr failure{}; ///< a failure, raised in the passes' order
    /// The pictures the pass drew with, in the order it first asked for them;
    /// one it asked for again may be listed again.
    std::vector<MaterialUse> used{};
    /// The models the pass draws on the card (Inputs::models_on_card), whose
    /// sizes go back with the list's when a draw stops.
    ModelCards cards{};
    /// For the bench: the time the pass took on the threads it ran on, and
    /// the materials it packed and their texels.
    uint64_t nanoseconds{};
    uint64_t materials_packed{};
    uint64_t texels_packed{};
    uint32_t kept_faces_copied{}; ///< faces of kept bodies copied (KeptBody)
    uint32_t kept_faces_cut{};    ///< lit faces cut into their rows
    /// The runs of the list copied from kept bodies, and how many there were
    /// when its draw began.
    std::vector<renderer_live_gpu::CheckedVertices> checked{};
    std::size_t draw_checked{};
};

/// The memory the passes after the terrain run in, kept by the scene so
/// that each frame reuses it.
struct PassLists {
    GroundIndexWork ground_indices{};
    /// The ground with the plots cut into it, by band of its triangles.
    std::vector<PassList> ground{};
    /// The kept ground those bands were cut from, by revision, zero for
    /// none, and the plots they were cut with: when the plots change, only
    /// the bands a changed plot reaches are cut again.
    uint64_t ground_source{};
    std::vector<Foundation> ground_plots{};
    /// The effect cards laid on the ground, by band of the cards' draws.
    std::vector<PassList> ground_cards{};
    /// The units' shadows read from their pictures, and drawn, by band of
    /// the models' draws.
    std::vector<ShadowBand> shadow_bands{};
    std::size_t shadow_bands_read{}; ///< how many of them the last frame read
    std::vector<PassList> shadows{};
    /// The frame's own materials as the shadows pack them before the
    /// scene takes them (Scene::frame), and the texels they write then;
    /// the materials the packing packed, for the bench.
    FramePacking frame{};
    std::vector<FrameWrite> frame_writes{};
    PassList shadow_packing{};
    /// Colored effects packed into the same frame rows before the workers.
    PassList effect_packing{};
    /// Each transient effect's immutable rectangle for this frame; none
    /// retains the ordinary persistent-material path.
    std::vector<std::optional<AtlasRect>> effect_materials{};
    /// The digest of each of those effects, zero for a card that is none, and
    /// each effect once, in the order they are packed.
    std::vector<uint64_t> effect_digests{};
    /// Where the colours of the frame's glows lie, by the pattern and its set
    /// of colours (present::scene::MeshGlow), as the effects' own.
    std::map<std::pair<const formats::gaf::RenderedFrame*, uint8_t>, GlowMaterial> glow_materials{};
    /// How far towards the camera each effect's card is moved, map pixels; a
    /// sprite past the end is not moved.
    std::vector<float> effect_steps{};
    std::vector<MaterialUse> effects_wanted{};
    /// The pictures the passes drew with (PassList::used), in the order the
    /// passes are joined and so pack them.
    std::vector<MaterialUse> used{};
    PassList models{};
    /// The models after the first band's, by band of their draws, where the
    /// drawing threads list them at once; joined to models in their order.
    std::vector<PassList> model_bands{};
    /// Consecutive strategic-marker ranges listed independently when their
    /// ordinary white material is already persistent. No source pointer is kept.
    std::vector<PassList> marker_bands{};
    PassList projectiles{};
    /// The effect cards standing up, by band of the cards' draws.
    std::vector<PassList> cards{};
    PassList particles{};
};

/// World and picture extrema of a selected set of owned root pieces.
struct RootPrefixViewBounds {
    std::array<float, 3> low{}, high{};
    std::array<float, 4> picture{};
};

/// One visible piece's unchanged fixed bounds and translated world endpoints.
struct RootPrefixPieceView {
    RootPrefixBounds fixed{};
    std::array<float, 3> low{}, high{}; ///< world endpoints, including displayed origin
    bool valid{};
};

/// One draw's exact scalar key and serially prepared bounds for the current epoch.
struct RootPrefixBoundsRecord {
    RootPrefixRecipe recipe{};
    std::array<int32_t, 3> origin{};
    uint64_t visible_mask{};
    uint64_t nonempty_mask{};
    uint64_t epoch{};
    uint32_t first_piece{}, piece_count{};
    RootPrefixViewBounds full_view{};
    bool domain{};
    bool full_view_valid{};
};

/// Same-frame CPU bounds only; workers never change its owned records.
struct RootPrefixBoundsMemo {
    static constexpr std::size_t storage_limit = 32U * 1024U * 1024U;
    std::vector<RootPrefixBoundsRecord> draws{};
    std::vector<RootPrefixPieceView> pieces{};
    uintptr_t first_draw{}; ///< numeric identity of the current immutable draw array
    std::array<uint32_t, 12> projection{};
    std::array<uint64_t, 3> float_control{};
    uint64_t epoch{};
    bool prepared{}; ///< one caller preflight awaits build's consumption

    /// Returns retained bytes, excluding allocator bookkeeping.
    /// @return the memo and its owned buffer capacities
    [[nodiscard]] std::size_t storage_bytes() const noexcept {
        return sizeof(*this) + draws.capacity() * sizeof(RootPrefixBoundsRecord) +
               pieces.capacity() * sizeof(RootPrefixPieceView);
    }
};

static_assert(sizeof(RootPrefixBoundsMemo) < RootPrefixBoundsMemo::storage_limit);

/// One of the game's sets of colours, as a frame draws in it.
struct FrameColours {
    present::PictureUse use{};
    uint8_t set{};
    PaletteBytes palette{};
    uint64_t digest{};            ///< of the palette's bytes
    std::vector<uint8_t> shade{}; ///< 32 rows of 256 indices, or none
    /// The palette through each row of the shade table, which a lit model's
    /// textures are drawn in, with the digests material() finds them by: made
    /// once for each palette and table. Of no use without a table.
    std::array<PaletteBytes, 32> shade_palettes{};
    std::array<uint64_t, 32> shade_digests{};
    uint64_t shade_source{}; ///< the digest of the palette and table they were made from
};

/// The lit faces of a model that stands still, cut along its light's rows as
/// the last frames drew them: a building is thousands of triangles, and only
/// the faces turned to the camera change with it.
struct KeptBody {
    /// A row of the light's table and where the face's texture in it lies.
    struct Row {
        uint8_t row{};
        AtlasRect rect{};
    };

    struct Face {
        bool faced{};       ///< its normal is known, and its first row
        bool cut{};         ///< its triangles are
        bool textured{};    ///< it shows a texture, in rows; else one colour
        bool first_frame{}; ///< of a running texture
        bool keyed{};       ///< its texture's image key is clear
        std::array<float, 3> normal{};
        uint32_t first_row{}, row_count{};       ///< in rows
        uint32_t first_vertex{}, vertex_count{}; ///< in vertices
        /// Its place among Scene::kept_vertices, once there.
        std::size_t listed{renderer_live_gpu::CheckedVertices::sent};
    };

    struct Piece {
        uint32_t object{};
        uint8_t flags{};
        uint32_t points{}; ///< how many
        bool operator==(const Piece&) const = default;
    };

    // What the faces were cut from.
    const void* model{};
    std::weak_ptr<const void> owner{};
    oa::present::scene::FixedPoint position{};
    std::vector<Piece> pieces{};
    std::vector<oa::present::scene::FixedPoint> points{};
    uint64_t look{}; ///< the digest of the colours, the light and the rest

    uint64_t frame{};           ///< the last frame that drew it (Scene::kept_body_frame)
    bool stands{};              ///< as it was in the frame before
    bool records{};             ///< faces are added to it
    bool stale{};               ///< a texture has moved in the atlas: it starts again
    std::size_t faces_listed{}; ///< vertices whose faces have a place (Face::listed)
    float brightness{1};        ///< its vertices'
    std::vector<Face> faces{};
    std::vector<Row> rows{};
    std::vector<renderer_live_gpu::Vertex> vertices{};
};

/// The vertices all kept bodies together hold before no more are added.
inline constexpr std::size_t kept_body_vertex_limit = 786432;

/// Presentation geometry and cached pixels; no simulation state is retained.
struct Scene {
    /// The bodies kept (KeptBody), by their model and place, and the frame's
    /// draws' own, null for a draw that keeps none.
    std::unordered_map<uint64_t, KeptBody> kept_bodies{};
    std::vector<KeptBody*> kept_draws{};
    uint64_t kept_body_frame{};
    /// The faces' vertices, as the card keeps them
    /// (renderer_live_gpu::KeptGround::kept): added to while they have room,
    /// then begun again.
    std::vector<renderer_live_gpu::Vertex> kept_vertices{};
    uint64_t kept_vertices_revision{};
    uint32_t kept_faces_copied{}; ///< faces copied in the last frame
    uint32_t kept_faces_cut{};    ///< and lit faces cut anew
    /// The runs of the frame's vertices copied from them
    /// (renderer_live_gpu::KeptGround::checked).
    std::vector<renderer_live_gpu::CheckedVertices> checked{};
    std::vector<renderer_live_gpu::Vertex> vertices{};
    std::vector<UnitRange> unit_ranges{};
    std::vector<uint8_t> texture_rgba{};
    uint32_t texture_width{2048};
    uint32_t texture_height{2048};
    uint64_t texture_revision{};
    /// The times a ground has been packed into an empty atlas, and all else
    /// its frame draws after it, since the scene began: each is time the
    /// player waits.
    uint64_t repacks{};
    renderer_live_gpu::AtlasUpdate atlas_update{};
    uint32_t next_x{};
    uint32_t next_y{};
    uint32_t row_height{};
    /// The frame is tried again neither in an emptied atlas nor with smaller
    /// pictures: a picture of a pack's that finds no room now is left out,
    /// instead of asking for one.
    bool last_attempt{};
    /// How many times the pictures' edges are halved in the atlas: none while
    /// a frame's pictures fit at their own size beside the smallest ground.
    /// Everything but the ground is a picture; the ground takes less room by
    /// its own plan. A frame draws a reduced picture over the same place.
    uint32_t coarseness{};
    /// The pictures do not fit at twice their edges, or have not been tried
    /// since the camera last moved and came to rest.
    bool finer_refused{};
    /// The frames before a camera at rest tries twice the edges again, since
    /// it was last refused them there: none once they fit. A frame that draws
    /// far less than the refused one does not wait, and nor does one whose
    /// next size is smaller than the refused one.
    uint32_t finer_wait_frames{};
    /// The coarseness a camera at rest was last refused.
    uint32_t finer_refused_coarseness{};
    /// The models and sprites the frame drew when a camera at rest was last
    /// refused twice the edges.
    uint64_t finer_refused_draws{};
    /// Rows at the atlas's foot kept for the materials that change from
    /// frame to frame, unit shadows and colored effects: packed
    /// afresh each frame, they never fill the rows the ground and the other
    /// materials keep. They begin in unused rows after a colored effect
    /// spills, or when the atlas is emptied for the frame's materials.
    uint32_t frame_rows{};
    /// The room the terrain leaves the other materials, at least, since the
    /// frame's own last found too few rows and the atlas was emptied for
    /// them: the rows they were then given and half again the rows of the
    /// materials kept from frame to frame (material_rows); none before, or
    /// once the frame's rows are given up. Without it a battle's tall effects, needing more
    /// rows than the others' room holds under ground that takes the rest,
    /// would empty the atlas and have the ground packed again frame after
    /// frame.
    uint64_t frame_material_room{};
    /// The frame's own materials packed into frame_rows.
    FramePacking frame{};
    /// The area of the last whole frame's own materials, which frame_rows
    /// are sized for.
    uint64_t last_frame_material_area{};
    std::unordered_map<uint64_t, AtlasRect> materials{};
    /// Installed truecolour faces, kept apart from palette materials so a
    /// picture and a palette frame never share a rectangle. An empty
    /// rectangle is a picture the rows could not hold.
    std::unordered_map<uint64_t, AtlasRect> installed_faces{};
    std::unordered_map<uint64_t, TerrainMaterial> terrain_materials{};
    uint64_t terrain_passes{}; ///< the terrain passes drawn since the scene began
    /// The last terrain pass to drop the terrain materials neither it nor
    /// the pass before drew, giving their squares back.
    uint64_t stale_terrain_dropped{};
    /// Atlas squares free for terrain materials: those given back by the
    /// tiles packed in them, and the unused quarters of squares split for
    /// smaller ones. The full, 32, 16 and 8 texel squares, in that order.
    std::array<std::vector<AtlasRect>, 4> spare_terrain_squares{};
    /// The squares split into quarters for smaller terrain materials, each
    /// by its corner and edge, with a bit set for each of its quarters that
    /// is spare: a square whose four quarters are spare is whole again.
    std::unordered_map<uint64_t, uint8_t> split_terrain_squares{};
    /// The atlas area of the materials other than terrain, the frame's own
    /// among them, all packed by the last frame that started from an
    /// emptied atlas; the terrain leaves them this much room and more.
    uint64_t material_area{};
    /// The area the frame being built has packed for materials other than
    /// terrain and its own (FramePacking::material_area).
    uint64_t packed_material_area{};
    /// The rows of the atlas the materials other than terrain took, all
    /// packed by the last frame that started from an emptied atlas: each
    /// one's rows below the rows packed before it. Tall pictures take far
    /// more rows than their area fills.
    uint32_t material_rows{};
    /// The rows the frame being built has taken for materials other than
    /// terrain, as material_rows counts them.
    uint32_t packed_material_rows{};
    /// The most squares of ground a frame draws before it draws them from
    /// fewer height samples: lowered when a frame's triangles do not fit.
    uint64_t terrain_square_limit{400'000};
    /// How much of a moving camera's margin its ground is drawn with: halved
    /// when a frame's triangles do not fit with it, down to none, and doubled
    /// again once a frame leaves room, so that a full view is not built twice
    /// every frame.
    float moving_margin_part{1};
    /// The atlas area the terrain of the last frame that halved its room
    /// fitted in, and the number of tiles that frame surveyed: a frame that
    /// surveys as many plans its terrain in that room from the start, so
    /// that it finds every tile and material where the last frame packed
    /// them. None (no tiles) once a frame fits in the room it starts with.
    uint64_t terrain_room{};
    std::size_t terrain_room_tiles{};
    /// How many sprites and models the frame drew when terrain_room was
    /// remembered. A later frame that draws fewer, and whose starting room
    /// holds a finer ground, plans that ground. None once a frame fits the
    /// room it starts with.
    std::size_t terrain_room_pictures{};
    /// The most tiles the ground has taken since the atlas was last packed
    /// for a closer view, while it was held in smaller squares or beside
    /// reduced pictures. A frame that takes a quarter fewer empties the atlas
    /// and packs as a new scene does. None while the ground is whole.
    std::size_t terrain_cut_tiles{};
    /// A bounded exact survey, reused before any terrain or atlas decisions.
    TerrainDemandCache terrain_demand_cache{};
    /// Exact survey reuses during the current build, for focused checks.
    std::size_t terrain_demand_hits{};
    /// A moving camera (Inputs::tiles_hold_while_moving) has packed the
    /// atlas since it was last emptied: a material that finds no room left
    /// in the rows takes a spare terrain square, or one the frame's ground
    /// does not draw, rather than the atlas being emptied for it. A camera
    /// that has not moved packs the atlas as it always has.
    bool moving_packing{};
    /// The camera of the last frame built: its clip_projection and picture
    /// size, none before a frame with a picture.
    std::array<float, 12> camera_projection{};
    uint32_t camera_width{};
    uint32_t camera_height{};
    /// The frames still to be built before the camera, which has moved,
    /// counts as settled: none once it has stood still that long.
    uint32_t camera_settling_frames{};
    /// The last frame could not be built for lack of room: its materials
    /// would not fit the atlas at its largest, or its triangles the geometry
    /// budget. Any other failure leaves it false.
    bool out_of_room{};
    /// The palette of the frame being built and the digest of its bytes,
    /// taken once a frame for every material drawn in it; null outside a
    /// build.
    const PaletteBytes* frame_palette{};
    uint64_t frame_palette_digest{};
    /// The colours the frame's pictures and models draw in, one for each kind
    /// and set they name, found before the passes run and read by the drawing
    /// threads. Kept from frame to frame, each at its address.
    std::deque<FrameColours> colours{};
    PaletteBytes terrain_palette{};
    PaletteBytes terrain_grey_palette{};
    std::size_t terrain_vertex_count{};
    /// The ground's triangles listed along world x and z.
    GroundIndexMemory ground_index_memory{};
    GroundIndexCache ground_index_cache{};
    /// Coordinates copied while one final kept ground is produced, never lazily
    /// from a retained vertex arena. A zero revision selects the original vertices.
    std::vector<GroundCoordinate> ground_points{};
    uint64_t ground_points_revision{};
    /// The ground was drawn this frame, and its coordinates are still to be
    /// copied, from it or from what the foundations' plots leave of it.
    bool ground_points_due{};
    /// The fog of each of the frame's sight cells, as a build begins
    /// (renderer_live_sight::read_fog_cells).
    std::vector<uint8_t> sight_fog{};
    /// What the last frame's ground was drawn from.
    GroundSource ground_source{};
    GroundTones ground_tones{}; ///< the art of the map's banks, for ground_source
    /// The ground of the last frame drawn from the same as the frame before
    /// it, or drawn beyond a moving camera's picture, while ground_kept: a
    /// frame drawn from the same again, whose picture it covers and whose
    /// tiles keep their squares, takes it rather than drawing it again.
    std::vector<renderer_live_gpu::Vertex> ground_vertices{};
    /// The tile keys that ground draws, each with its square.
    std::vector<std::pair<uint64_t, AtlasRect>> ground_tiles{};
    bool ground_kept{};
    /// The bands of a ground drawn within the frame, reused from frame to frame.
    std::vector<GroundBand> ground_bands{};
    DrawnBands drawn_bands{};
    /// The pictures the last frame built drew with (PassLists::used), from
    /// which a camera at rest foresees that a frame does not fit an emptied
    /// atlas, before anything is written into it; none after a frame that
    /// could not be built.
    std::vector<MaterialUse> last_used{};
    /// The frame being tried packs an emptied atlas for the camera of the
    /// last frame, so that last_used says what it packs after its ground.
    bool foresees{};
    HeldTexels held_texels{};
    /// The ground drawn ahead of a moving camera, to take over from the
    /// kept ground before its margin runs out.
    GroundAhead ground_ahead{};
    /// The terrain pass that drew the frame's ground: the last, but while a
    /// ground drawn ahead has its tiles packed before it is taken.
    uint64_t ground_pass{};
    /// The frame's kept ground for the card, with the next kept ground's
    /// slice to send ahead (renderer_live_gpu::KeptGround).
    renderer_live_gpu::KeptGround card_ground{};
    /// The revision of the ground the frame's vertices begin with, listed
    /// from a kept ground, and its vertices: a frame listing the same keeps
    /// them rather than copying them again. Zero for none.
    uint64_t listed_ground_revision{};
    std::size_t listed_ground_count{};
    /// The revision of the kept ground, which a frame that takes it takes too.
    uint64_t kept_ground_revision{};
    /// The revision of the frame's ground, its first terrain_vertex_count
    /// vertices: a new one, never had by any scene before, whenever they may
    /// differ from the last frame's (renderer_live_gpu::KeptGround).
    uint64_t ground_revision{};
    /// The kept ground with the plots cut into it, the ground a frame that
    /// takes the kept ground of cut_source and has the same plots takes,
    /// with its revision, rather than cutting them into it again.
    std::vector<renderer_live_gpu::Vertex> cut_ground{};
    std::vector<Foundation> cut_plots{}; ///< sorted, as foundations cuts them
    uint64_t cut_source{};               ///< the kept ground's revision; 0 for none
    uint64_t cut_revision{};
    uint32_t model_count{};
    BodyLodCounts body_lod_counts{};
    SceneModelWorkCounts model_work_counts{};
    uint32_t sprite_count{};
    uint32_t shadow_count{};
    uint32_t particle_count{};
    uint32_t nano_particle_count{};
    uint32_t line_count{};
    /// Reuse the previous ground buffer while splitting presentation foundations.
    std::vector<renderer_live_gpu::Vertex> foundation_vertices{};
    /// Half-transparent units held back while the opaque scene is built, then
    /// drawn over it so that their depth hides nothing drawn after them;
    /// their ranges count from the start of this buffer until then.
    std::vector<renderer_live_gpu::Vertex> translucent_vertices{};
    std::vector<UnitRange> translucent_ranges{};
    /// The units graphics packs' shaders draw, held back with the
    /// translucent ones; once the frame is built, counted from its first
    /// vertex, for renderer_live_gpu::Context::pack_shaded.
    std::vector<renderer_live_gpu::PackShadedRange> shaded_ranges{};
    /// The lists of the passes after the terrain.
    PassLists passes{};
    TerrainGrid terrain_grid{}; ///< the map as the last frame took it
    /// The model types the card keeps (Inputs::models_on_card), and the
    /// frame's models drawn from them: each run among the vertices before
    /// its ModelRun::vertex, which the pick takes too.
    CardTypes card_types{};
    ModelCards cards{};
    RootPrefixBoundsMemo root_prefix_bounds{};
    /// Per-draw detail decisions, read by the model and shadow workers.
    std::vector<UnitDetail> unit_detail{};
    /// Distance hysteresis by the complete unit ID; no unit or model is retained.
    std::vector<uint8_t> body_detail_history{};
    bool unit_detail_active{};
    /// Exact pose summaries for the current detail prepass. At most 1,024
    /// summaries, 131,072 visible points and 32,768 pieces are retained.
    /// Eight lookup probes bound a miss; an uncached pose is still measured.
    std::vector<DetailPose> detail_poses{};
    std::vector<formats::objects3d::FixedVector3> detail_pose_points{};
    std::vector<DetailPosePiece> detail_pose_pieces{};
    std::vector<DetailPoseSlot> detail_pose_slots{};
    std::vector<uint32_t> detail_pose_recent{};
    std::size_t detail_pose_hits{};
    /// Camera axes and radius shared by every marker in the frame.
    std::array<float, 3> unit_marker_across{}, unit_marker_down{};
    float unit_marker_radius{};
    /// Water generated once before the detail budget, then joined in its
    /// usual place after translucent units. Bounded by the water passes.
    std::vector<renderer_live_gpu::Vertex> detail_water{};
};

/// A picture a graphics pack gives a map's ground, which covers every tile.
struct GroundPicture {
    present::materials::Picture picture{}; ///< rgba8, `texels_per_pixel` times the map's size
    uint32_t texels_per_pixel{};           ///< gpu_world::covering_scale; 0 for no picture
};

/// Read-only frame inputs. The planner owns all model and sprite references.
struct Inputs {
    /// The map's cells, pictures and heights. Required.
    const present::scene::TerrainSource* terrain{};
    /// The picture drawn in place of `terrain`'s. A caller that changes it
    /// empties the scene first.
    GroundPicture ground_picture{};
    /// The pictures of a graphics pack stand in for those of the sprites
    /// they name (present::scene::SpriteDraw::name).
    bool pack_sprites{};
    /// A graphics pack's picture also covers a face lit by its shade rows, in
    /// a game whose every finished model is lit so, and its team mask takes
    /// the team's middle shade (present::team_middle_colour). False keeps the
    /// game's own on such a face, and mixes in the colour of the team's dot.
    bool pack_faces_by_profile{};
    /// The scene's copy of `terrain`, which build() takes; a caller leaves it
    /// null.
    const TerrainGrid* map{};
    const PaletteBytes* palette{};
    /// The game's rules, which give each picture and model the colours of its
    /// kind and set. Null: every one takes `palette` and `shade_table`.
    const present::GameRenderProfile* profile{};
    /// The battlefield's draws, whose view gives the camera and the sea. Required.
    const present::scene::Frame* frame{};
    /// Beside each of the frame's meshes, what only the game that plans models
    /// ahead of the card knows of it: a body placed by the card alone
    /// (ModelDraw::root_prefix), a draw it left out, and the instance whose
    /// pieces the card may place. Empty for a game that does not.
    std::span<const ModelDraw> planned{};
    /// The player has models cast shadows, so one of `planned` without the
    /// pixels for its shadow is refused, whatever it casts.
    bool planned_shadows{};
    full::SightView sight{};
    std::span<const uint8_t> shade_table{}; ///< classic indexed building shade rows
    /// The entry each index of the ground takes out of sight
    /// (present::ColourTables::gray); empty draws it there as it is.
    std::span<const uint8_t> gray_table{};
    /// The frame's own shadows, of models and pictures, are drawn. False where
    /// the map's sun lays theirs instead.
    bool drawn_shadows{true};
    present::FogLook fog{}; ///< what the game's fog makes of ground out of sight
    /// How lit models are lit: the game's model policy, independent of camera.
    oa::present::ModelPolicy policy{};
    /// The steps a strength of a draw's own is lowered to
    /// (GameRenderProfile::blend_steps).
    uint8_t blend_steps{};
    /// Each player's construction light (ui.team-coloured-nanolathe); null for the game's green.
    const TeamGlow* team_glow{};
    float detail_scale{
        1
    }; ///< pixels per world pixel; values below one enable distant detail reduction
    renderer_live_gpu::WaterEffects water{};             ///< optional bounded water presentation
    const renderer_water::SurfaceCache* water_surface{}; ///< cached local water fetch
    std::span<const renderer_water::Disturbance> water_disturbances{}; ///< visible shot events
    bool nanolathe_lighting{true}; ///< construction emission, particle halos and stream lighting
    float nanolathe_intensity{
        1
    }; ///< emission multiplier in [0,2], independent of construction progress
    /// Direction toward the camera, in x,height,z order; zero disables face culling.
    std::array<float, 3> view_direction{};
    /// Affine GPU screen x, screen y and depth rows over world x,height,z,1.
    /// A zero viewport disables screen culling and uses the painted crop instead.
    std::array<float, 12> clip_projection{};
    uint32_t clip_width{};
    uint32_t clip_height{};
    /// Projected models no larger than this many pixels become owner
    /// coloured markers. Zero preserves the full-model policy. When
    /// enabled, the same markers also bound crowded scenes to the GPU's
    /// existing surface and shadow index limits.
    float unit_marker_pixels{};
    /// Preserve articulated physical bodies at middle distance and under budget pressure.
    bool body_lod_enabled{};
    /// Private Enhanced Full prototype; ordinary frames retain native geometry and picking.
    bool root_prefix_enabled{};
    /// Optional same-frame CPU sidecar, seeded by caller-thread admission only.
    RootPrefixBoundsMemo* root_prefix_bounds{};
    uint64_t root_prefix_bounds_epoch{};
    std::array<std::array<uint8_t, 3>, full::team_colour_players> owner_colors{};
    /// Painted map rectangle needed by the camera, clipped to the map.
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    uint32_t tick{}; ///< simulation time for construction emission; unchanged when paused
    /// An unfinished mobile unit waits to be built before its moving pieces
    /// show their running texture frames, as a building does
    /// (ModelRenderer::moving_pieces_once_built).
    bool moving_pieces_once_built{};
    /// Every unit drawn half transparent, as the debug overlay draws them;
    /// a cloaked unit is drawn so whatever this says.
    bool translucent_units{};
    /// The graphics packs' unit shaders the frame may draw with; null for
    /// none. A unit a ready shader chooses is drawn from the vertices, held
    /// back with the translucent units, and listed in Scene::shaded_ranges
    /// with its inputs; it never goes to the card.
    const present::shader_packs::UnitShading* unit_shading{};
    /// An aircraft's shadow has a soft edge and lies on the water under it
    /// (New unit shadows); false lays the game's silhouette where the game
    /// does, on the ground or the sea bed, as every other unit's.
    bool new_unit_shadows{true};
    /// The frames follow the player's camera, not a recording's: while it
    /// moves, and for a few frames after, each terrain tile is packed one
    /// square size smaller than the plan gives it and keeps any square at
    /// least that large, so that the atlas is not packed again as tiles come
    /// nearer and new ones into view. Once the camera has settled, every
    /// tile takes the plan's square again.
    bool tiles_hold_while_moving{};
    /// Retain unchanged ground when its picture contains the new camera's,
    /// including inward zooms that move further than the usual margin.
    bool ground_holds_contained_views{};
    /// List the ground the standing cards read on the drawing threads
    /// before the passes start, instead of in the first card band that
    /// reads it, beside the models.
    bool ground_index_before_passes{};
    /// The drawing threads the passes after the terrain run on, at once;
    /// none runs them one after another on the calling thread. Either way
    /// the frame is the same.
    platform::job_pool::Pool* pool{};
    /// The card draws units and features from their types' models
    /// (renderer_live_gpu::draws_models): each model draw it can serve goes
    /// to Scene::cards rather than to the vertices, drawing what its
    /// vertices would have, in their place. A model under construction,
    /// cloaked or under the debug overlay, reflected in the water, shaded as
    /// a building, lit by nanolathe particles, or of a model the card cannot
    /// hold stays in the vertices.
    bool models_on_card{};
    /// The card places the vertices of the models it draws
    /// (renderer_live_gpu::draws_placements): each model on the card whose
    /// pieces' transformed vertices its instance last built gives the card
    /// its pieces' records instead of its vertices. A draw whose vertices
    /// were taken before its instance could build them again
    /// (ModelDraw::shown_vertices), or whose instance never built them, gives
    /// its vertices as before.
    bool models_placed_on_card{true};
    /// Accept deferred image frames only for verified ordinary ground
    /// shadows cast from the current GPU model type. A missing type makes
    /// the frame fail so its caller can plan genuine pixels instead.
    bool geometry_shadow_metadata{};
    /// Omit only ordinary ground geometry shadows proven outside their
    /// active shadow map, before both geometry budgeting and emission.
    bool geometry_shadows_in_view{};
    /// Draw explicit strategic markers from their exact four CPU corners.
    /// False retains the ordinary vertices and picking ranges.
    bool markers_on_card{};
};

/// Starts an exact bounds epoch before recipe admission.
/// Flag-off calls do no work unless an abandoned preflight still owns recipes.
/// Allocation or the bounded byte allowance may decline caching without refusing a draw.
/// Build consumes a prepared epoch once; standalone builds start their own epoch.
/// @param[in,out] inputs immutable draw context and the optional CPU memo reference
/// @param[in,out] scene the owner of the bounded, serially seeded records
/// @param byte_limit allowed retained bytes, capped by RootPrefixBoundsMemo::storage_limit
void begin_root_prefix_bounds(
    Inputs& inputs, Scene& scene, std::size_t byte_limit = RootPrefixBoundsMemo::storage_limit
) noexcept;

/// Checks an owned root recipe against the completed frame's declared body policy.
///
/// The caller resolves refused recipes through ordinary model planning before
/// parallel Scene workers begin. This check reads piece bounds and at most the
/// frame's sixteen sampled construction lights; it never reads posed points.
/// A matching optional bounds epoch is seeded here on the calling thread;
/// Scene workers only read it. All other admission gates are checked each time.
///
/// @param inputs completed immutable frame policy, map, camera and effects
/// @param draw the ordinary ground unit whose recipe may replace posed vertices
/// @param recipe owned unplaced prefix and Q30 root placement
/// @return true when Scene can consume the recipe without an eager vertex fallback
[[nodiscard]] bool root_prefix_supported(
    const Inputs& inputs, const ModelDraw& draw, const RootPrefixRecipe& recipe
) noexcept;

/// Rebuilds live terrain, visible models and GAF cutouts from a frame's plan.
///
/// Terrain follows the canonical world height grid and samples artwork at its
/// classic projected coordinates. GAF
/// scenery uses upright cutouts; effect sprites face the camera at their
/// original altitude. Light-table flashes follow the ground. Low features and
/// cached unit shadow silhouettes follow the terrain triangles. Fog attenuation
/// is interpolated within mapped ground; undiscovered ground stays black.
/// Construction and nanolathe particles emit green light. Unit transforms retain
/// the planner's interpolated pose; the canonical simulation records are untouched.
/// Models are drawn without the classic shading and palette blending.
///
/// After the terrain, the passes (the cards on the ground, the shadows, the
/// foundations, the models, the projectiles, the standing cards and the
/// particles) each list their triangles apart, on the drawing threads at
/// once, and their lists are joined in that order: the vertices, their
/// order and the atlas are those the passes give one after another, with
/// any number of threads. Only the calling thread packs materials, in the
/// passes' order: a pass that needs one not yet packed stops there, and the
/// calling thread lists the rest of it once the passes before it are in.
///
/// @param inputs borrowed map, palette, visibility and prepared draw list
/// @param[in,out] scene reusable geometry and bounded material atlas
/// @param[out] error explanation when the frame cannot be built
/// @return true when the frame can be rendered
[[nodiscard]] bool build(const Inputs& inputs, Scene& scene, std::string& error);

/// Tells whether a ready shader of a graphics pack draws a unit of a frame.
///
/// @param frame the frame
/// @param shading the set the frame would be drawn with
/// @return true when build() would hold a unit back for one
[[nodiscard]] bool shaders_draw(
    const oa::present::scene::Frame& frame, const present::shader_packs::UnitShading& shading
) noexcept;

/// Prepares the ground-effect query index from one successfully published retained frame.
///
/// This explicit preparation changes only the Scene's owned query cache and its
/// work counters. It does not build a frame, read the World or submit GPU work.
/// The caller owns the Scene exclusively after build has returned; no drawing
/// job or query may still use its index buffers. Ordinary build calls remain
/// lazy. Later geometry or floating-point changes retain the normal exact-key
/// invalidation and first-query rebuild; the camera's view never changes the
/// index.
///
/// Preparation spends the index build cost here, including bounded allocation,
/// rather than at a later effect. Failure leaves the ordinary lazy path available.
///
/// @param[in,out] scene the successful frame and its owned retained terrain prefix
/// @param pool a free drawing pool, or null to prepare on the calling thread
/// @return true only when the index matches the exact current key
[[nodiscard]] bool
prepare_ground_queries(Scene& scene, platform::job_pool::Pool* pool = nullptr) noexcept;

} // namespace oa::app::renderer_live_scene
