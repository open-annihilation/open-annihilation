// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Full tier's model stage (runtime_full.hpp): the planner's units, 3D
// features, projectiles, debris pieces and shatter fragments as triangles
// the card draws, and their shadows. A unit's polygons come from its model's
// mesh (model_meshes.hpp), each corner placed from the piece transform the
// planner rebuilt, with today's arithmetic for the path the processor draws
// the piece by: a cached piece as the cached image places it, a moving piece
// as the flat draw places it, a carried unit as its carrier composes it.
// A textured quad is drawn as strips across its rows, so that its texels
// run as the processor's walk runs them.
// Within a unit drawn with a depth plane the polygons are drawn in the order
// the plane shows them: of two that overlap, the one higher where they
// overlap goes later, and at the same height the one the processor draws
// later, as the plane keeps a later pixel of the same height; the rest
// lowest mean depth first. Where no order shows the plane's picture, as
// where two polygons cross or the overlaps go round in a circle, a polygon
// leaves out the parts that lie under polygons drawn before it. A unit
// without one keeps the processor's order. A polygon of a unit's picture
// filled with the image key, which the image leaves clear, draws nothing and
// cuts what it covers out of the polygons drawn before it. The shade table
// is read as the processor reads it: a lit building's textured polygon is
// cut into a band for each whole row it spans (renderer_model_shading.hpp),
// each drawn from its texture's frame remapped through that row, and a lit
// colour polygon is cut along the same lines; a polygon whose rows find no
// room on the pages is drawn with its row as a multiplier, from the bright
// page above the unlit row. A pack's picture is in no table: its row is always
// a multiplier, and the light above its own colours is added over it, so that
// a colour stops at white as the table's rows do. The alpha table is
// approximated as alpha 0.5, the blue table as a halved colour and an additive
// lift, the nanoframe's bands per polygon with its outline as the processor
// finds its pixels.
// The texture frames are placed on sprite pages (sprite_pages.hpp) on first
// sight, in variants: keyed, where the image key is transparent as in a
// cached image, and flat, where it is a colour as in a flat draw; and, on
// pages of their own, of each a frame for each shade row a lit polygon
// reads.
// Nothing here writes the match or the planner's state.
#include "oa/present/card_scene/runtime_full.hpp"
#include "oa/present/card_scene/full_plane_orders.hpp"
#include "oa/present/card_scene/full_polygon_shape.hpp"
#include "oa/present/card_scene/materials_stage.hpp"
#include "oa/present/card_scene/renderer_model_shading.hpp"
#include "oa/present/card_scene/renderer_water_shading.hpp"
#include "oa/present/card_scene/renderer_aircraft_shadow.hpp"
#include "oa/present/card_scene/body_lod_geometry.hpp"

#include "oa/base/float_precision.hpp"
#include "oa/base/game_math/wrap.hpp"

#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/model_pipeline/ground_shadow.hpp"
#include "oa/present/model_pipeline/mesh_raster.hpp"
#include "oa/present/scene/model_values.hpp"
#include "oa/present/surface.hpp"
#include "oa/present/surface/palette.hpp"
#include "oa/present/surface/polygon.hpp"
#include "oa/platform/job_pool.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <numeric>
#include <new>
#include <optional>
#include <span>
#include <tuple>
#include <unordered_map>
#include <utility>

namespace oa::app::full {

namespace {

namespace gw = oa::present::gpu_world;
namespace pipeline = oa::present::model_pipeline;
using oa::base::game_math::signed_high_word;
using oa::base::game_math::wrap_add;
using oa::base::game_math::wrap_sub;
using oa::formats::objects3d::FixedVector3;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::present::scene::BuildBands;
using oa::present::scene::ColourPicture;
using oa::present::scene::FacePicture;
using oa::present::scene::MeshDraw;
using oa::present::scene::MeshFace;
using oa::present::scene::MeshObject;
using oa::present::scene::MeshPiece;
using oa::present::scene::piece_cached;
using oa::present::scene::piece_lit;
using oa::present::scene::piece_visible;
using oa::present::scene::ShadowShape;

/// The multiplier a shade row scales a colour by; row 15, the unlit row, is
/// 1.03, which the normal page draws as 1.
constexpr float shade_row_scale = 0.06875F;
/// The first shade row whose multiplier is above 1: such a polygon draws
/// from the bright page with every multiplier halved.
constexpr int32_t first_bright_row = 16;
/// The alpha a cloaked unit, a shadow and the debug overlay's units draw
/// at: the alpha table's mix of two colours in equal parts.
constexpr float half_alpha = 0.5F;
/// Half the vertex's colour, which with half_alpha gives the 50% mix.
constexpr float half_colour = 0.5F;
/// Where a frame's corner lies within its corner texel. Drawn NEAREST at a
/// whole-number zoom, a hair inside the texel's edge, so that the texel
/// read at each pixel is the one today's walk reads, which floors the
/// interpolated texel coordinate; drawn LINEAR at another zoom, the texel's
/// centre, so that the filter blends the neighbours evenly about it.
constexpr float texel_edge = 1.0F / 64.0F;
constexpr float texel_centre = 0.5F;
/// How far before a texel's edge a pixel that lands on it reads, in texels,
/// so that it shows the texel before (Emitter::emit_texture_rows), and how
/// far into a frame's first texel one that lands on the frame's edge does,
/// or one of a pack's face into any texel whose edge it lands on: each over
/// what a page coordinate's rounding moves it by.
constexpr double texel_tie_margin = 1.0 / 32.0;
constexpr double first_texel_margin = 1.0 / 4096.0;
/// Steps of a texture coordinate to a texel in the game's own walk.
constexpr double texel_steps = 65536.0;
/// The blue table halves a colour and lifts its blue channel by this much.
constexpr uint8_t underwater_blue_lift = 0x32;
/// The corners of a textured primitive the image fills.
constexpr size_t quad_corner_count = 4;
/// The numbers a unit of a match can have, each with its distance choice.
constexpr size_t body_choice_count = size_t{1} << 16;
/// The most a textured quad's strips move its texels along a row from
/// where the processor's walk puts them, in pixels of the target. A strip
/// whose width changes by d pixels from its top to its bottom moves them
/// by up to d / 4, at its middle row.
constexpr float strip_shift_allowed = 0.25F;
/// The most a textured quad's two triangles may move its texels from where
/// the walk puts them, in pixels of the target, for the quad to be drawn as
/// them with no strips: half a pixel, within which no texel shows anywhere
/// but where the walk would show it. Two triangles move them by up to a
/// quarter of how far the quad is from a parallelogram (twist_of), which
/// shrinks with the zoom: over the installed game's units about a third of
/// the textured quads keep their strips at zoom 1, a fifth at 0.5, one in
/// sixteen at 0.25 and one in forty at the Full tier's floor of a sixth.
constexpr double two_triangle_shift_allowed = 0.5;
/// Where a pixel's centre lies within it, across and down.
constexpr float pixel_centre = 0.5F;
/// Past this many vertices or indices in the frame, textured quads are
/// drawn as their two triangles, so that a frame of many models stays
/// small.
constexpr size_t most_strip_frame_vertices = size_t{1} << 19;
constexpr size_t most_strip_frame_indices = size_t{1} << 21;
/// No place in a list's draws: a frame that kept within its strip budget.
constexpr size_t none_spent = std::numeric_limits<size_t>::max();
/// The fewest model draws a frame gathers on the drawing threads ahead of
/// its emission (ModelStage::prepare_draws); a frame of fewer gathers each as
/// it is emitted.
constexpr size_t least_prepared_draws = 64;
/// Model draws a drawing thread takes at a time in prepare_draws, emit_ahead
/// and shadows_ahead: few, as one large model takes as long as many small ones
/// and the frame waits for the last thread.
constexpr size_t prepared_draws_a_run = 2;
/// The empty map pixels kept round the plane a nanoframe's outline is
/// found on, past the rows' last pixels the outline reaches.
constexpr int32_t outline_plane_margin = 2;
/// The most map pixels a side of that plane takes; a model wider or
/// taller than that draws no outline.
constexpr int32_t most_outline_plane_side = 4096;
/// The least area two polygons must share, in square frame pixels at zoom
/// 1, for the depth plane's order to weigh them against each other.
constexpr double least_shared_area = 1.0 / 1024.0;
/// How far outside a fan triangle, as a share of its weights, a point may
/// lie and still be taken as inside it.
constexpr double fan_weight_tolerance = 1e-6;
/// What an interpolated depth may fall short of a whole depth by and still
/// be floored to it: the rounding of the interpolation, so that a point
/// whose depth is whole by its corners takes that depth.
constexpr double depth_rounding_allowance = 1e-6;
/// The least area a part of a polygon under one drawn before it takes to be
/// cut out of it (find_plane_cuts), in square frame pixels at zoom 1: a
/// quarter of a pixel. The plane decides the frame at zoom 1 pixel by pixel,
/// so that a smaller part holds a pixel's centre only now and then, and the
/// order's picture of it shows instead.
constexpr double least_cut_area = 0.25;
/// How far below a sloping polygon's depth a later sloping one may lie and
/// still show over it (shown_margin): half a depth, where the floors of the
/// two depths are as often the same as not.
constexpr double sloped_shown_margin = -0.5;
/// The 64-bit FNV-1a digest a unit's polygon shapes are folded into: its
/// start and its multiplier.
constexpr uint64_t shape_digest_start = 0xcbf29ce484222325ULL;
constexpr uint64_t shape_digest_multiplier = 0x100000001b3ULL;
/// Mixes the upper digest bits into set selection for integer-aligned shapes.
constexpr unsigned shape_digest_fold_shift = 32;
/// The edge of the white page every solid fill draws from, so that each
/// renderer draws the fill with the batch's own blend.
constexpr uint32_t solid_page_edge = 2;
/// Frame numbers on the pages: the projectiles' shadow sprite, then the
/// texture frames as they are first seen.
constexpr uint64_t projectile_shadow_number = 0;
constexpr uint64_t first_texture_number = 1;
/// Generated white cells occupy numbers beside texture and shadow frames.
constexpr uint64_t white_frame_number_mark = uint64_t{1} << 62;
/// The mark on the number of a model's shadow as the game casts it
/// (game_shadow_of_model): the top bit, over a digest of its silhouette, so
/// that no texture frame's number meets it and a silhouette many units
/// share is one frame.
constexpr uint64_t game_picture_mark = uint64_t{1} << 63;

/// Returns how a model's shadow as the game casts it reads its frame at a
/// zoom: as the sprite stage reads a feature's shadow frame
/// (sprite_sampling), nearest at a whole-number zoom, linear below 1 and
/// pixel-art above.
///
/// @param zoom window pixels per map pixel
/// @return the sampling
card::Sampling game_picture_sampling(float zoom) noexcept {
    if (std::floor(zoom) == zoom)
        return card::Sampling::nearest;
    return zoom < 1.0F ? card::Sampling::linear : card::Sampling::pixel_art;
}

/// How many times as bright the bright page holds a picture: what its halved
/// corner colours are multiplied back by.
constexpr uint32_t bright_page_gain = 2;
/// A texture's frames: as it is, in each shade row, both of those read
/// through the table under water, and filled with each index.
constexpr uint64_t first_shade_variant = 1;
constexpr uint64_t blue_variants = first_shade_variant + renderer_model_shading::shade_rows;
constexpr uint64_t first_solid_variant = 2 * blue_variants;
constexpr uint64_t variants = first_solid_variant + OA_PALETTE_COLORS;
/// The key of a texture drawn with every texel it has (Polygon::texel_key).
constexpr int16_t every_texel = -1;
/// Memory the texture pages start with: the installed game's texture
/// library is 1.35 MB of indices, 753 frames.
constexpr size_t page_memory_limit = size_t{32} * 1024 * 1024;
/// The most the texture pages grow to where one frame's textures fill them,
/// as far as the growth hooks allow: a mod's library many times the game's.
constexpr size_t largest_page_memory_limit = size_t{512} * 1024 * 1024;

/// Where on its texture each corner of a face lies, 0 to 1 across and down.
constexpr std::array<std::pair<float, float>, 4> texture_corners{
    std::pair{0.0F, 0.0F}, std::pair{1.0F, 0.0F}, std::pair{1.0F, 1.0F}, std::pair{0.0F, 1.0F}
};

/// Returns where along an edge of its picture a coordinate of a pack's face
/// lies, as a share of the whole edge: held half a texel inside the picture
/// (scene::texel_place), so that what lies between two corners is read
/// between their texels and never beside the picture.
///
/// @param coordinate the face's own coordinate, 16.16
/// @param edge the picture's width or height, in texels
/// @return the share, above 0 and below 1; 0 for an edge of no texels
[[nodiscard]] float picture_share(int32_t coordinate, int32_t edge) noexcept {
    constexpr double one = 65536.0;
    if (edge <= 0)
        return 0.0F;
    return static_cast<float>(
        oa::present::scene::texel_place(coordinate, edge) / (one * static_cast<double>(edge))
    );
}

/// One corner of a polygon: a frame pixel at zoom 1, where on its frame the
/// corner lies and its colour.
struct Corner {
    int32_t x{};
    int32_t y{};
    float u{};
    float v{};
    card::Colour colour{};
    float shade{};        ///< interpolated indexed shade row
    float world_height{}; ///< physical height, independent of cached piece depth bytes
    int32_t depth{};      ///< the depth plane's value at the corner; units' polygons alone
};

// What a unit's depth plane needs of a polygon beside its corners
// (Polygon::order_traits).
constexpr uint8_t order_second_layer = 0x1; ///< of the picture drawn over the first
constexpr uint8_t order_yields = 0x2;       ///< loses to an earlier one of its height
constexpr uint8_t order_in_rows = 0x4;      ///< drawn as rows of whole pixels (mark_row_polygons)

/// What a polygon's colours are turned to once they are shaded.
enum class Recolour : uint8_t {
    none,
    blue,  ///< read through ColourTables::blue
    solid, ///< one index (Polygon::solid)
};

/// One polygon to emit, in the order and the look the processor draws it.
struct Polygon {
    uint32_t first_corner{};
    uint16_t corner_count{};
    /// Under water by the game's depth rule, with Underwater shimmer at 0%:
    /// tinted as the blue table tints, halved, then lifted.
    bool underwater{};
    bool water_geometry{};
    /// Its corners' world heights hold a plane over it (height_x, height_y,
    /// height_origin), which Underwater shimmer shades by where the polygon
    /// dips under the water and Naval reflections mirror its corners by.
    bool height_plane{};
    float height_x{};
    float height_y{};
    float height_origin{};
    bool indexed_shading{}; ///< textured colours read an authored shade-table row
    /// A colour polygon of a lit piece whose corners take more than one shade
    /// row: cut along the rows' lines as its textured neighbours are, so
    /// that the edges they share meet at the same points.
    bool split_rows{};
    bool bright{}; ///< drawn from the bright page
    /// A pack's picture drawn solid and lit above its own colours: its
    /// corners' multipliers go above 1, and the light above 1 is added over
    /// its body (append_body).
    bool over_lit{};
    /// The texel its texture leaves out, or every_texel for none.
    int16_t texel_key{every_texel};
    uint8_t colour_set{};   ///< the set its texture and its colours are read in
    uint8_t order_traits{}; ///< order_second_layer, order_yields and order_in_rows
    Recolour recolour{};
    uint8_t solid{};       ///< Recolour::solid's index
    uint8_t flat_colour{}; ///< the index its corners' colours are, where they share one
    /// A texel that is the image key once shaded is left out too.
    bool image_keyed{};
    /// The mesh whose fan splits the polygon, with the primitive; a null
    /// mesh fans from the first corner. A textured quad is drawn as strips
    /// across its rows instead where it is not a parallelogram on screen.
    const gw::ModelMesh* mesh{};
    uint32_t primitive{};
    /// Null for a polygon filled with its corners' colours, and for one a
    /// pack's picture covers in colours of its own (`colours`).
    const FacePicture* texture{};
    /// The picture of a graphics pack's model that covers it in the
    /// picture's own colours, each corner's colour a multiplier over it;
    /// null for every other polygon.
    const ColourPicture* colours{};
    /// Its corners' u and v are places on the whole of its picture, already
    /// held half a texel inside it (scene::texel_place), for a face of a
    /// pack's model: not shares of the span between its first and last
    /// texels, as a face stretched over its picture has them.
    bool own_coordinates{};
    int32_t depth{}; ///< the depth plane's value, for the sort
    /// Filled with the image key at every corner. In a unit's picture, which
    /// leaves the key's pixels clear, it clears what it covers of the
    /// polygons under it and draws nothing (cut_under_clearing); drawn flat,
    /// it is a colour like any other.
    bool clears{};
    /// Cleared in part by polygons that clear over it: drawn as the pieces
    /// left of it, piece_count of the cut pieces from first_piece, and not
    /// at all when none are left.
    bool cut{};
    uint32_t first_piece{};
    uint32_t piece_count{};
    /// Where it lies under nearer polygons drawn before it, which it leaves
    /// out (cut_under_nearer): hole_count of the unit's holes from
    /// first_hole. The last row_holes of them lie under polygons drawn as
    /// rows as it is itself, so that each pixel is left out by the rows alone
    /// (mark_nearer_rows).
    uint32_t first_hole{};
    uint32_t hole_count{};
    uint32_t row_holes{};
};

/// Recover physical height over a projected face for waterline clipping.
void water_plane(Polygon& polygon, std::span<const Corner> corners) {
    const auto& a = corners[0];
    for (uint32_t k = 1; k + 1 < corners.size(); ++k) {
        const auto& b = corners[k];
        const auto& c = corners[k + 1];
        const float bx = float(b.x) - a.x, by = float(b.y) - a.y;
        const float cx = float(c.x) - a.x, cy = float(c.y) - a.y;
        const float determinant = bx * cy - by * cx;
        if (std::abs(determinant) < 0.01F)
            continue;
        polygon.height_x =
            ((b.world_height - a.world_height) * cy - (c.world_height - a.world_height) * by) /
            determinant;
        polygon.height_y =
            (bx * (c.world_height - a.world_height) - cx * (b.world_height - a.world_height)) /
            determinant;
        polygon.height_origin = a.world_height - polygon.height_x * a.x - polygon.height_y * a.y;
        polygon.water_geometry = true;
        polygon.height_plane = true;
        break;
    }
}

/// A run of one row's pixels of a nanoframe's outline, frame pixels at zoom 1.
struct OutlineRun {
    int32_t x{};
    int32_t y{};
    int32_t width{};
    card::Colour colour{};
};

/// A corner of a piece of a cut polygon: a point in frame pixels at zoom 1,
/// between whole pixels, with where on its frame it lies and its colour, as
/// the polygon's corners give them there.
struct CutPoint {
    double x{};
    double y{};
    double u{};
    double v{};
    card::Colour colour{};
    float shade{}; ///< interpolated indexed shade row
};

/// One convex piece of a cut polygon: count of the cut points from first.
struct CutPiece {
    uint32_t first_point{};
    uint32_t point_count{};
};

/// The executor's page of one of the sprite pages' pages.
struct PageSlot {
    card::PageHandle handle{};
    uint32_t size{}; ///< the page's side when the handle was made
};

/// Where a frame's texels are on the executor's pages.
struct PlacedFrame {
    card::PageHandle page{};
    uint32_t page_size{};
    gw::TexelRect rect{};
};

/// A model's mesh, with the handle it was built for.
struct BodyMesh {
    gw::ModelMesh mesh;
    size_t bytes{};
    bool attempted{};
    bool reduced{};
};

/// A frame's distance choice, retained for its separate shadow and body passes.
struct BodyChoice {
    const MeshDraw* draw{};
    const void* pose{};
    uint64_t frame{};
    float zoom{};
    uint8_t quality{}; ///< zero for the original mesh, one for low and two for medium
    float pixels{};    ///< current drawable diameter in window pixels
    uint64_t pose_revision{};
    uint64_t prepared_serial{};
    int32_t height{};
};

/// Counts only geometry actually appended by a unit body or its shadow pass.
struct BodyEmission {
    BodyLodCounts& counts;
    const card::CardFrame& frame;
    size_t before{};
    bool reduced{};
    bool shadow{};
    bool counted{true};

    /// Records only triangle corners already appended by this scope.
    ~BodyEmission() {
        if (!counted)
            return;
        const auto added = frame.indices.size() - before;
        if (shadow) {
            counts.shadow_vertices += added;
        } else if (added != 0) {
            if (reduced) {
                ++counts.body_lod_models;
                counts.body_lod_vertices += added;
            } else {
                ++counts.full_mesh_models;
                counts.full_mesh_vertices += added;
            }
        }
    }
};

/// Drawable source references visited once when measuring a posed body.
struct BodySources {
    std::vector<std::vector<uint16_t>> pieces;
    size_t bytes{};
    bool attempted{};
    bool retained{};
};

/// The identity of immutable pixels already admitted for one unit slot.
struct BodyImage {
    std::weak_ptr<const Model> owner;
    const void* pose{};
    const void* pixels{};
    uint64_t fingerprint{};
    uint64_t used_frame{};
    uint64_t prepared_serial{};
    uint32_t prepared_page{};
    gw::TexelRect prepared_rect{};
    FixedVector3 prepared_position{};
    oa::present::scene::Turn prepared_turn{};
    uint32_t revision{};
    uint32_t type{};
    int32_t width{}, height{};
    int32_t origin_x{}, origin_y{};
    uint8_t player{};
    uint8_t team{};
    uint8_t colour_set{};
};

/// Values whose changes invalidate image preparation for this view.
[[nodiscard]] auto body_image_batch_key(
    const ModelFrameInputs& in, const SceneView& view, uint64_t colour_revision
) noexcept {
    return std::tuple{
        in.draws,
        colour_revision,
        in.vertex_heights,
        in.water_shimmer,
        in.water_sea_level,
        in.water_seconds,
        in.moving_pieces_once_built,
        in.policy.light,
        in.policy.light_scale,
        in.policy.shading,
        in.policy.ambient,
        in.policy.zero_row,
        in.new_unit_shadows,
        in.share_solid_materials,
        view.origin_x,
        view.origin_y,
        view.scale,
        view.zoom,
        view.offset.x,
        view.offset.y,
        view.width,
        view.height,
        view.camera_x,
        view.camera_y,
        view.target,
        view.target_factor,
        view.truncate_geometry,
        view.strip_anchor_x,
        view.strip_anchor_y,
        view.tile_map_x,
        view.tile_map_y,
        in.draws ? in.draws->view.sea_level : 0
    };
}

/// A successfully uploaded page at the end of whole-view image admission.
struct BodyImagePageReady {
    uint64_t revision{};
    card::PageHandle handle{};
    bool uploaded{};
    bool requested{};
};

/// A preparation remains active even when an image or its page was refused.
struct BodyImageBatch {
    decltype(body_image_batch_key(ModelFrameInputs{}, SceneView{}, uint64_t{})) key{};
    uint64_t frame{};
    uint64_t serial{};
    const card::Executor* executor{};
    std::vector<BodyImagePageReady> pages;
};

/// Returns whether the prepared image still describes this unit's placed pose.
[[nodiscard]] bool body_image_pose_matches(const BodyImage& image, const MeshDraw& mesh) noexcept {
    return image.pose == mesh.pose && image.revision == mesh.image.revision &&
           image.type == mesh.type && image.player == mesh.owner && image.team == mesh.team &&
           image.prepared_position.x == mesh.position.x &&
           image.prepared_position.y == mesh.position.y &&
           image.prepared_position.z == mesh.position.z && image.prepared_turn.xy == mesh.turn.xy &&
           image.prepared_turn.xz == mesh.turn.xz && image.prepared_turn.yz == mesh.turn.yz;
}

/// Cached images use their own bounded pool, leaving material textures available.
constexpr uint32_t body_image_page_side = 256;
constexpr size_t body_image_page_bytes = size_t{body_image_page_side} * body_image_page_side * 4;
constexpr size_t maximum_body_image_bytes = size_t{32} * 1024 * 1024;
constexpr uint32_t maximum_body_image_side = 128;
constexpr size_t maximum_body_image_pixels = size_t{128} * 128;

/// A model's full mesh and its bounded distance variants.
struct MeshEntry {
    gw::ModelMesh mesh;
    std::array<BodyMesh, 2> body_meshes{};
    BodySources body_sources{};
    std::weak_ptr<const Model> owner;
    bool refused{};
};

/// How a polygon's colours are shaded: not at all, or by the shade rows of
/// the lit builder, lit or unlit.
enum class Shading : uint8_t {
    none, ///< the unshaded builder: colours as they are
    rows, ///< the shaded builder: a row per vertex, unlit_shade for an unlit piece
};

/// How a piece's corners are placed: as the cached image places them, as the
/// flat draw does, or as a carried unit's image is composed into its
/// carrier's.
struct Placement {
    bool flat{};         ///< the flat draw: each term floored after the unit's offset is added
    int32_t dx{};        ///< image and composed paths: added to the floored vertex column
    int32_t dy{};        ///< added to the floored vertex row
    int32_t depth_add{}; ///< composed path: the carried unit's height over its carrier
    int32_t flat_dx{};   ///< flat path: the unit's 16.16 offset from the camera
    int32_t flat_dz{};
    int32_t flat_y{}; ///< flat path: the unit's 16.16 height
    int32_t depth_base{};
};

int32_t fixed_of_pixels(int32_t pixels) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(pixels) << 16);
}

/// A level of a channel as the card's float.
float level(uint8_t value) noexcept {
    return static_cast<float>(value) / 255.0F;
}

/// A palette entry through the display gamma, as the pages hold it.
card::Colour palette_colour(const Palette& palette, float gamma, uint8_t index, float alpha) {
    const PaletteEntry& entry = palette.entries[index];
    return {
        level(oa::present::gamma_channel(entry.r, gamma)),
        level(oa::present::gamma_channel(entry.g, gamma)),
        level(oa::present::gamma_channel(entry.b, gamma)),
        alpha
    };
}

/// Tells whether a model far away may be drawn from fewer faces or from its
/// cached image: an ordinary finished unit on dry ground that carries
/// nothing.
bool stands_for_body(const ModelFrameInputs& in, const MeshDraw& mesh) noexcept {
    // A model a graphics pack gives is drawn from its own faces at any
    // distance: the stand-ins are made from the game's own pictures.
    if (mesh.model != nullptr && mesh.model->from_pack)
        return false;
    return mesh.id < body_choice_count && !mesh.on_map && !mesh.scenery && !mesh.structure &&
           !mesh.build && !mesh.translucent && !mesh.plain && !mesh.flies && !mesh.floats &&
           !mesh.hovers && !mesh.digger && mesh.carried.empty() && in.vertex_heights == nullptr &&
           signed_high_word(mesh.position.y) >= in.draws->view.sea_level;
}

int32_t vertex_depth_base(const MeshDraw& mesh) noexcept {
    return oa::present::scene::model_depth_base +
           (mesh.digger ? oa::present::scene::digger_depth_bias : 0);
}

/// What the bands make of a depth: remap_keep, remap_clear or a colour.
int32_t classify_depth(const BuildBands& bands, uint8_t depth) noexcept {
    int32_t value = bands.below;
    if (bands.band_low <= depth) {
        value = bands.above;
        if (depth < bands.band_end)
            value = bands.band;
    }
    return value;
}

/// Renders a texture frame of the library as the pages take a frame: its
/// indices with every texel covered, or every texel but the key's.
void render_texture(const FacePicture& picture, int16_t key, oa::formats::gaf::RenderedFrame& out) {
    out.width = static_cast<uint16_t>(picture.width);
    out.height = static_cast<uint16_t>(picture.height);
    out.origin_x = 0;
    out.origin_y = 0;
    out.transparency_index = static_cast<uint8_t>(std::max<int16_t>(key, 0));
    const auto size = static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height);
    out.pixels.assign(picture.indices, picture.indices + size);
    out.coverage.assign(size, 1);
    if (key != every_texel)
        for (size_t i = 0; i < size; ++i)
            if (out.pixels[i] == key)
                out.coverage[i] = 0;
}

/// Doubles a palette's channels and clamps them: the bright page's palette.
Palette doubled(const Palette& palette) noexcept {
    Palette bright{};
    for (size_t i = 0; i < OA_PALETTE_COLORS; ++i) {
        const PaletteEntry& entry = palette.entries[i];
        bright.entries[i] = {
            static_cast<uint8_t>(std::min(255, 2 * int{entry.r})),
            static_cast<uint8_t>(std::min(255, 2 * int{entry.g})),
            static_cast<uint8_t>(std::min(255, 2 * int{entry.b})),
            entry.flags
        };
    }
    return bright;
}

/// Twice the signed area of a polygon in frame pixels, positive for the
/// winding today's fills draw: forward order runs down the right side.
int64_t winding(std::span<const Corner> corners) noexcept {
    int64_t sum = 0;
    for (size_t i = 0; i < corners.size(); ++i) {
        const Corner& a = corners[i];
        const Corner& b = corners[(i + 1) % corners.size()];
        sum += int64_t{a.x} * b.y - int64_t{b.x} * a.y;
    }
    return sum;
}

/// A point in frame pixels at zoom 1, between pixel centres.
struct PlanePoint {
    double x{};
    double y{};
};

/// What the depth plane's order reads of one polygon: whether it draws, the
/// rectangle round its corners in frame pixels, and its lowest and highest
/// corner depth.
struct PolygonExtent {
    bool drawn{};
    int32_t left{};
    int32_t right{};
    int32_t top{};
    int32_t bottom{};
    int32_t lowest{};
    int32_t highest{};
};

/// A part of a polygon across which its depth runs along one plane: the
/// whole polygon where its corners lie on one, else a fan triangle from its
/// first corner, as depth_at walks them. Its corners are point_count plane
/// points from first_point, in the polygon's winding, and its depth at a
/// point (x, y) is x * along_x + y * along_y + at_origin.
struct DepthFace {
    uint32_t first_point{};
    uint32_t point_count{};
    double along_x{};
    double along_y{};
    double at_origin{};
};

/// A convex part of the frame, point_count of a list of plane points from
/// first_point, in the winding of the polygons it was cut from.
struct PlaneCut {
    uint32_t first_point{};
    uint32_t point_count{};
};

/// A part of a polygon that lies under one drawn before it
/// (find_plane_cuts). Between two drawn as rows that overlap too little to
/// cut, one of no points names the nearer one alone, whose rows still decide
/// single pixels (mark_nearer_rows).
struct NearerCut {
    PlaneCut part{};
    uint32_t nearer{};  ///< the place of the one over it in the drawing order
    bool shows_equal{}; ///< the one over it shows where their depths are the same
};

/// A part of the frame a polygon leaves out under a nearer one
/// (cut_under_nearer), with the nearer one's corners and its picture, whose
/// left out texels show what lies under them.
struct Hole {
    PlaneCut part{};
    uint32_t first_corner{};
    uint16_t corner_count{};
    int16_t texel_key{};            ///< as Polygon::texel_key
    bool shows_equal{};             ///< as NearerCut::shows_equal
    bool own_coordinates{};         ///< as Polygon::own_coordinates
    const FacePicture* texture{};   ///< as Polygon::texture
    const ColourPicture* colours{}; ///< as Polygon::colours
};

/// A hole placed on the surface (leave_out_holes): edge_count of the lines
/// along its edges from first_edge, and the box round it, in pixels of the
/// target.
struct HoleBox {
    uint32_t first_edge{};
    uint32_t edge_count{};
    double left{};
    double right{};
    double top{};
    double bottom{};
};

/// The line along an edge of a hole placed on the surface (leave_out_holes):
/// a point (x, y) lies inside it where across * y - down * x + offset is
/// above 0, on it where that is 0.
struct HoleEdge {
    double across{};
    double down{};
    double offset{};
};

/// A convex polygon being clipped (clip_to_edge): the first `count` of its
/// points, and the buffers the clipping works in, all of one size that only
/// grows.
struct PlaneClip {
    std::vector<PlanePoint> points;
    std::vector<PlanePoint> spare;
    std::vector<double> sides; ///< each point's side of the edge
    size_t count{};

    /// Makes each buffer hold at least this many.
    void make_room(size_t most) {
        if (points.size() >= most)
            return;
        points.resize(most);
        spare.resize(most);
        sides.resize(most);
    }

    /// Returns the polygon's points.
    [[nodiscard]] std::span<const PlanePoint> shape() const noexcept {
        return {points.data(), count};
    }
};

/// Scratch of the order a unit's depth plane gives its polygons, kept from
/// unit to unit.
struct PlaneOrderScratch {
    std::vector<PolygonExtent> extents;
    std::vector<uint32_t> by_mean; ///< the polygons, lowest mean depth first
    std::vector<uint32_t> ranks;   ///< each polygon's place in by_mean
    std::vector<uint32_t> by_left; ///< the drawn polygons, leftmost first
    /// Each pair of overlapping polygons: the one drawn under, then the one
    /// drawn over it.
    std::vector<std::pair<uint32_t, uint32_t>> edges;
    std::vector<uint32_t> first_over; ///< where each polygon's overs start in overs
    std::vector<uint32_t> next_over;  ///< where each polygon's next over goes in overs
    std::vector<uint32_t> overs;
    std::vector<uint32_t> unders_left; ///< each polygon's unders not yet placed
    std::vector<uint32_t> ready;       ///< ranks whose unders are all placed, a heap
    std::vector<uint8_t> placed;
    std::vector<PlanePoint> shared;
    std::vector<PlanePoint> clipped;
    PlaneClip clip;
    std::vector<Polygon> ordered;
    std::vector<uint32_t> places; ///< each polygon's place in the drawing order
    /// The faces of each polygon that has been asked for them (depth_faces):
    /// how many, from which of `faces`.
    std::vector<std::optional<std::pair<uint32_t, uint32_t>>> faces_of;
    std::vector<DepthFace> faces;
    std::vector<PlanePoint> face_points;
    std::vector<double> levels;
    /// The parts found to cut, each with the place of the polygon it cuts,
    /// and their points.
    std::vector<std::pair<uint32_t, NearerCut>> found_cuts;
    std::vector<PlanePoint> found_points;
};

/// A unit's polygon order, kept while its polygons keep their shape.
struct KeptPlaneOrder {
    std::vector<uint32_t> order; ///< the polygons by their place in the processor's order
    /// Where each polygon in drawing order lies under one drawn before it
    /// (find_plane_cuts): its cuts from first_cut[k] to first_cut[k + 1],
    /// their points placed from the first corner of the processor's first
    /// polygon.
    std::vector<uint32_t> first_cut;
    std::vector<NearerCut> cuts;
    std::vector<PlanePoint> cut_points;

    /// Returns the capacity held by the result's buffers.
    /// @return allocated bytes, excluding the vector objects
    [[nodiscard]] size_t bytes() const noexcept {
        return (order.capacity() + first_cut.capacity()) * sizeof(uint32_t) +
               cuts.capacity() * sizeof(NearerCut) + cut_points.capacity() * sizeof(PlanePoint);
    }
};

/// What a polygon of the image key clears of the polygons drawn before it
/// (cut_under_clearing): region_count convex regions from first_region, once
/// found.
struct ClearedRegions {
    bool found{};
    uint32_t first_region{};
    uint32_t region_count{};
};

/// The cuts of a unit's polygons in drawing order (KeptPlaneOrder), with the
/// frame pixel their points are placed from.
struct PlaneCuts {
    std::span<const uint32_t> first_cut;
    std::span<const NearerCut> cuts;
    std::span<const PlanePoint> points;
    PlanePoint origin{};
};

/// Twice the signed area of the triangle a point and an edge make, positive
/// when the point lies on the inner side of an edge of a polygon whose
/// winding is positive.
double edge_side(const PlanePoint& from, const PlanePoint& to, const PlanePoint& point) noexcept {
    return (to.x - from.x) * (point.y - from.y) - (to.y - from.y) * (point.x - from.x);
}

/// Returns a corner's place as a plane point, from an origin of whole frame
/// pixels, so that the same shape gives the same points wherever it lies.
PlanePoint plane_point(const Corner& corner, const Corner& origin) noexcept {
    return {
        static_cast<double>(int64_t{corner.x} - origin.x),
        static_cast<double>(int64_t{corner.y} - origin.y)
    };
}

/// Finds the depth a polygon's corners give a point, interpolated across
/// the fan triangle from the first corner that holds it.
///
/// @param corners the polygon's corners, of positive winding
/// @param origin the corner the point is placed from
/// @param point the point
/// @param[out] depth the interpolated depth, before it is floored
/// @return false when no fan triangle holds the point
bool depth_at(
    std::span<const Corner> corners, const Corner& origin, const PlanePoint& point, double& depth
) noexcept {
    const PlanePoint first = plane_point(corners[0], origin);
    for (size_t k = 1; k + 1 < corners.size(); ++k) {
        const PlanePoint second = plane_point(corners[k], origin);
        const PlanePoint third = plane_point(corners[k + 1], origin);
        const double area = edge_side(first, second, third);
        if (area == 0.0)
            continue;
        const double first_weight = edge_side(second, third, point) / area;
        const double second_weight = edge_side(third, first, point) / area;
        const double third_weight = edge_side(first, second, point) / area;
        if (first_weight < -fan_weight_tolerance || second_weight < -fan_weight_tolerance ||
            third_weight < -fan_weight_tolerance)
            continue;
        depth = first_weight * corners[0].depth + second_weight * corners[k].depth +
                third_weight * corners[k + 1].depth;
        return true;
    }
    return false;
}

/// Keeps the part of a convex polygon of plane points on the inner side of
/// the line along an edge of a polygon of positive winding.
///
/// @param[in,out] clip the polygon, left as the part on that side, its
///     points in the same turn, or nothing where that part has no area
/// @param from the edge's first corner
/// @param to its second
void clip_to_edge(PlaneClip& clip, const PlanePoint& from, const PlanePoint& to) {
    const size_t count = clip.count;
    const PlanePoint* const shape = clip.points.data();
    double* const sides = clip.sides.data();
    size_t inside = 0;
    size_t within = 0;
    for (size_t m = 0; m < count; ++m) {
        sides[m] = edge_side(from, to, shape[m]);
        inside += sides[m] >= 0.0 ? 1U : 0U;
        within += sides[m] > 0.0 ? 1U : 0U;
    }
    // Most polygons lie wholly to one side of most edges.
    if (inside == count)
        return;
    // One that only touches the line, as neighbouring faces do along the edge
    // they share, has no area on the inner side.
    if (within == 0) {
        clip.count = 0;
        return;
    }
    clip.make_room(2 * count);
    const PlanePoint* const from_points = clip.points.data();
    const double* const point_sides = clip.sides.data();
    PlanePoint* next_point = clip.spare.data();
    for (size_t m = 0; m < count; ++m) {
        const size_t n = m + 1 < count ? m + 1 : 0;
        const PlanePoint& here = from_points[m];
        if (point_sides[m] >= 0.0)
            *next_point++ = here;
        if ((point_sides[m] >= 0.0) != (point_sides[n] >= 0.0)) {
            const PlanePoint& next = from_points[n];
            const double along = point_sides[m] / (point_sides[m] - point_sides[n]);
            *next_point++ = {
                here.x + along * (next.x - here.x), here.y + along * (next.y - here.y)
            };
        }
    }
    clip.count = static_cast<size_t>(next_point - clip.spare.data());
    clip.points.swap(clip.spare);
}

/// Twice the signed area of a polygon of plane points, positive for
/// positive winding.
double twice_plane_area(std::span<const PlanePoint> shape) noexcept {
    double sum = 0.0;
    for (size_t m = 0; m < shape.size(); ++m) {
        const PlanePoint& here = shape[m];
        const PlanePoint& next = shape[(m + 1) % shape.size()];
        sum += here.x * next.y - next.x * here.y;
    }
    return sum;
}

/// Finds the centre of the area two polygons of positive winding share,
/// taking them as convex.
///
/// @param first one polygon's corners
/// @param second the other's
/// @param origin the corner the centre is placed from
/// @param[in,out] scratch the clipping scratch
/// @param[out] centre the centre of the shared area
/// @return false when they share less than least_shared_area
bool shared_centre(
    std::span<const Corner> first,
    std::span<const Corner> second,
    const Corner& origin,
    PlaneOrderScratch& scratch,
    PlanePoint& centre
) {
    PlaneClip& clip = scratch.clip;
    clip.make_room(second.size());
    clip.count = second.size();
    std::ranges::transform(second, clip.points.begin(), [&](const Corner& corner) {
        return plane_point(corner, origin);
    });
    for (size_t k = 0; k < first.size() && clip.count != 0; ++k) {
        clip_to_edge(
            clip,
            plane_point(first[k], origin),
            plane_point(first[k + 1 < first.size() ? k + 1 : 0], origin)
        );
    }
    const std::span<const PlanePoint> shared = clip.shape();
    if (shared.size() < 3)
        return false;
    double twice_area = 0.0;
    double x_sum = 0.0;
    double y_sum = 0.0;
    for (size_t m = 0; m < shared.size(); ++m) {
        const PlanePoint& here = shared[m];
        const PlanePoint& next = shared[m + 1 < shared.size() ? m + 1 : 0];
        const double cross = here.x * next.y - next.x * here.y;
        twice_area += cross;
        x_sum += (here.x + next.x) * cross;
        y_sum += (here.y + next.y) * cross;
    }
    if (std::abs(twice_area) < 2.0 * least_shared_area)
        return false;
    centre = {x_sum / (3.0 * twice_area), y_sum / (3.0 * twice_area)};
    return true;
}

/// Returns a corner of a polygon as a cut point.
CutPoint cut_point_of(const Corner& corner) noexcept {
    return {
        static_cast<double>(corner.x),
        static_cast<double>(corner.y),
        static_cast<double>(corner.u),
        static_cast<double>(corner.v),
        corner.colour,
        corner.shade
    };
}

/// Returns the point a share of the way from one cut point to another, with
/// where on its frame it lies and its colour taken the same share of the way.
///
/// @param from the first point
/// @param to the second
/// @param along the share of the way, 0 at `from` and 1 at `to`
/// @return the point between them
CutPoint cut_point_between(const CutPoint& from, const CutPoint& to, double along) noexcept {
    const auto mix = [along](double first, double second) {
        return first + along * (second - first);
    };
    const auto mix_level = [&mix](float first, float second) {
        return static_cast<float>(mix(first, second));
    };
    return {
        mix(from.x, to.x),
        mix(from.y, to.y),
        mix(from.u, to.u),
        mix(from.v, to.v),
        {mix_level(from.colour.red, to.colour.red),
         mix_level(from.colour.green, to.colour.green),
         mix_level(from.colour.blue, to.colour.blue),
         mix_level(from.colour.alpha, to.colour.alpha)},
        mix_level(from.shade, to.shade)
    };
}

/// Keeps the part of a convex polygon on one side of the line along an edge
/// of a polygon of positive winding.
///
/// @param polygon the convex polygon's points, in their turn
/// @param from the edge's first corner
/// @param to its second
/// @param inner true for the side the edge's polygon lies on, false for the other
/// @param[out] kept the part on that side, its points in the same turn;
///     fewer than three where nothing is
void keep_side(
    std::span<const CutPoint> polygon,
    const PlanePoint& from,
    const PlanePoint& to,
    bool inner,
    std::vector<CutPoint>& kept
) {
    kept.clear();
    const double side = inner ? 1.0 : -1.0;
    for (size_t m = 0; m < polygon.size(); ++m) {
        const CutPoint& here = polygon[m];
        const CutPoint& next = polygon[(m + 1) % polygon.size()];
        const double here_side = side * edge_side(from, to, {here.x, here.y});
        const double next_side = side * edge_side(from, to, {next.x, next.y});
        if (here_side >= 0.0)
            kept.push_back(here);
        if ((here_side >= 0.0) != (next_side >= 0.0))
            kept.push_back(cut_point_between(here, next, here_side / (here_side - next_side)));
    }
}

/// Twice the area of a polygon of cut points, in square frame pixels at
/// zoom 1, positive for positive winding.
double twice_cut_area(std::span<const CutPoint> polygon) noexcept {
    double sum = 0.0;
    for (size_t m = 0; m < polygon.size(); ++m) {
        const CutPoint& here = polygon[m];
        const CutPoint& next = polygon[(m + 1) % polygon.size()];
        sum += here.x * next.y - next.x * here.y;
    }
    return sum;
}

/// Digests the shape of a unit's polygons: how many corners each has, and
/// each corner's place from the first polygon's first corner and its depth,
/// all the order the depth plane gives them depends on.
///
/// @param corners the frame's corners
/// @param polygons the unit's polygons
/// @param[out] shape exact normalized values beside the lookup digest
/// @param indexed replaces the sized scratch by index for Enhanced bodies
/// @return the digest
uint64_t polygon_shape(
    std::span<const Corner> corners,
    std::span<const Polygon> polygons,
    std::vector<int64_t>& shape,
    bool indexed
) {
    if (indexed)
        return polygon_shapes::write(
            corners,
            polygons,
            shape,
            shape_digest_start,
            shape_digest_multiplier,
            shape_digest_fold_shift
        );
    uint64_t digest = shape_digest_start;
    shape.clear();
    const auto fold = [&digest, &shape](int64_t value) {
        digest = (digest ^ static_cast<uint64_t>(value)) * shape_digest_multiplier;
        shape.push_back(value);
    };
    fold(static_cast<int64_t>(polygons.size()));
    if (polygons.empty())
        return digest;
    const Corner& origin = corners[polygons.front().first_corner];
    for (const Polygon& polygon : polygons) {
        fold(polygon_shapes::polygon_word(polygon));
        for (const Corner& corner : corners.subspan(polygon.first_corner, polygon.corner_count)) {
            fold(int64_t{corner.x} - origin.x);
            fold(int64_t{corner.y} - origin.y);
            fold(corner.depth);
        }
    }
    return digest ^ (digest >> shape_digest_fold_shift);
}

/// Returns how far below the depth of the earlier of two polygons, in the
/// processor's order, the later's may lie where the plane still shows the
/// later: the plane keeps a pixel whose floored depth is not below the
/// floored depth there. Over one lying flat at a whole depth the later
/// shows from that depth up, so by none; lying flat itself, at a whole
/// depth, it shows over all that lies less than a whole depth higher, so
/// by all but the rounding of the interpolation; over a slope, sloping, by
/// half a depth, between where the floors could take either.
///
/// One that yields (order_yields) shows from a whole depth higher up.
///
/// @param earlier the earlier polygon's extent
/// @param later the later's
/// @param step 1 where the later yields, else 0
/// @return the margin, from 0 down to just above -1, plus the step
double
shown_margin(const PolygonExtent& earlier, const PolygonExtent& later, int32_t step) noexcept {
    const bool earlier_flat = earlier.lowest == earlier.highest;
    const bool later_flat = later.lowest == later.highest;
    if (earlier_flat && !later_flat)
        return step - depth_rounding_allowance;
    if (later_flat && !earlier_flat)
        return step + depth_rounding_allowance - 1.0;
    return step + sloped_shown_margin;
}

/// Returns 1 for a polygon that yields to an earlier one of its height.
[[nodiscard]] constexpr int32_t yield_step(const Polygon& polygon) noexcept {
    return (polygon.order_traits & order_yields) != 0 ? 1 : 0;
}

/// Tells whether a polygon is of the picture drawn over the first.
[[nodiscard]] constexpr bool in_second_layer(const Polygon& polygon) noexcept {
    return (polygon.order_traits & order_second_layer) != 0;
}

/// Tells whether a polygon is drawn as rows of whole pixels.
[[nodiscard]] constexpr bool in_rows(const Polygon& polygon) noexcept {
    return (polygon.order_traits & order_in_rows) != 0;
}

/// Moves the polygons of a unit's second picture after the first's, each
/// picture in the order found, so that what the first hides of the second is
/// cut out of it (find_plane_cuts) and nothing of the first is.
///
/// @param polygons the unit's polygons
/// @param[in,out] order their order
void part_layers(std::span<const Polygon> polygons, std::vector<uint32_t>& order) {
    if (std::ranges::any_of(polygons, in_second_layer))
        std::stable_partition(order.begin(), order.end(), [&](uint32_t index) {
            return !in_second_layer(polygons[index]);
        });
}

/// Finds the order a unit's depth plane shows its polygons in.
///
/// The polygons come in the processor's order. Of two that overlap, the
/// later in the result is the one the plane shows at the centre of their
/// overlap: the higher there, or at the same height the one the processor
/// draws later, which the plane lets over a pixel of the same floored
/// height (shown_margin). Where the overlaps leave the order open, as
/// for polygons apart, the lower mean depth goes first and the processor's
/// order among equals; where they contradict one another, the polygon left
/// with the fewest left to go under it goes next, the lowest mean depth
/// among those. The same shape anywhere gives the same order.
/// Where two polygons cross, or the overlaps contradict one another, the
/// order cannot show the plane's picture alone, and find_plane_cuts finds
/// what each polygon must leave out of its own.
///
/// @param corners the frame's corners
/// @param polygons the unit's polygons, at least one
/// @param[in,out] scratch the scratch
/// @param[out] order the polygons by their place in `polygons`, in drawing order
void find_plane_order(
    std::span<const Corner> corners,
    std::span<const Polygon> polygons,
    PlaneOrderScratch& scratch,
    std::vector<uint32_t>& order
) {
    const auto count = static_cast<uint32_t>(polygons.size());
    const Corner& origin = corners[polygons.front().first_corner];
    const auto corners_of = [&](uint32_t index) {
        const Polygon& polygon = polygons[index];
        return corners.subspan(polygon.first_corner, polygon.corner_count);
    };
    auto& extents = scratch.extents;
    extents.assign(count, PolygonExtent{});
    for (uint32_t i = 0; i < count; ++i) {
        if (polygons[i].corner_count < 3)
            continue;
        const std::span<const Corner> own = corners_of(i);
        PolygonExtent& extent = extents[i];
        extent.drawn = winding(own) > 0;
        extent.left = extent.right = own[0].x;
        extent.top = extent.bottom = own[0].y;
        extent.lowest = extent.highest = own[0].depth;
        for (const Corner& corner : own) {
            extent.left = std::min(extent.left, corner.x);
            extent.right = std::max(extent.right, corner.x);
            extent.top = std::min(extent.top, corner.y);
            extent.bottom = std::max(extent.bottom, corner.y);
            extent.lowest = std::min(extent.lowest, corner.depth);
            extent.highest = std::max(extent.highest, corner.depth);
        }
    }
    auto& by_mean = scratch.by_mean;
    by_mean.resize(count);
    std::iota(by_mean.begin(), by_mean.end(), 0U);
    std::stable_sort(by_mean.begin(), by_mean.end(), [&](uint32_t a, uint32_t b) {
        return polygons[a].depth < polygons[b].depth;
    });
    auto& ranks = scratch.ranks;
    ranks.resize(count);
    for (uint32_t rank = 0; rank < count; ++rank)
        ranks[by_mean[rank]] = rank;
    // The drawn polygons by their left edge, so that each meets only those
    // starting left of its right edge.
    auto& by_left = scratch.by_left;
    by_left.clear();
    for (uint32_t i = 0; i < count; ++i)
        if (extents[i].drawn)
            by_left.push_back(i);
    std::sort(by_left.begin(), by_left.end(), [&](uint32_t a, uint32_t b) {
        return extents[a].left < extents[b].left;
    });
    auto& edges = scratch.edges;
    edges.clear();
    for (size_t first = 0; first < by_left.size(); ++first) {
        for (size_t second = first + 1; second < by_left.size(); ++second) {
            if (extents[by_left[second]].left >= extents[by_left[first]].right)
                break;
            const uint32_t earlier = std::min(by_left[first], by_left[second]);
            const uint32_t later = std::max(by_left[first], by_left[second]);
            const PolygonExtent& under = extents[earlier];
            const PolygonExtent& over = extents[later];
            if (under.bottom <= over.top || over.bottom <= under.top)
                continue;
            const int32_t step = yield_step(polygons[later]);
            bool later_shows = false;
            if (under.highest + step <= over.lowest) {
                later_shows = true;
            } else if (over.highest < under.lowest + step) {
                later_shows = false;
            } else {
                PlanePoint centre;
                double earlier_depth = 0.0;
                double later_depth = 0.0;
                if (!shared_centre(
                        corners_of(earlier), corners_of(later), origin, scratch, centre
                    ) ||
                    !depth_at(corners_of(earlier), origin, centre, earlier_depth) ||
                    !depth_at(corners_of(later), origin, centre, later_depth))
                    continue;
                later_shows = later_depth - earlier_depth >= shown_margin(under, over, step);
            }
            edges.emplace_back(later_shows ? earlier : later, later_shows ? later : earlier);
        }
    }
    // Each polygon's overs, gathered by the polygon under them.
    auto& first_over = scratch.first_over;
    auto& overs = scratch.overs;
    auto& unders_left = scratch.unders_left;
    first_over.assign(count + 1, 0);
    unders_left.assign(count, 0);
    for (const auto& [under, over] : edges) {
        ++first_over[under + 1];
        ++unders_left[over];
    }
    for (uint32_t i = 0; i < count; ++i)
        first_over[i + 1] += first_over[i];
    overs.resize(edges.size());
    auto& next_over = scratch.next_over;
    next_over.assign(first_over.begin(), first_over.end() - 1);
    for (const auto& [under, over] : edges)
        overs[next_over[under]++] = over;
    auto& ready = scratch.ready;
    auto& placed = scratch.placed;
    ready.clear();
    placed.assign(count, 0);
    order.clear();
    // A heap of ranks whose top is the lowest.
    const std::greater<uint32_t> lowest_first;
    for (uint32_t i = 0; i < count; ++i)
        if (unders_left[i] == 0)
            ready.push_back(ranks[i]);
    std::make_heap(ready.begin(), ready.end(), lowest_first);
    uint32_t lowest_left = 0;
    while (order.size() < count) {
        uint32_t next = count;
        while (!ready.empty() && next == count) {
            std::pop_heap(ready.begin(), ready.end(), lowest_first);
            const uint32_t candidate = by_mean[ready.back()];
            ready.pop_back();
            if (placed[candidate] == 0)
                next = candidate;
        }
        if (next == count) {
            // The overlaps go round in a circle: of the polygons left, the
            // one with the fewest left to go under it, the lowest mean depth
            // among those.
            while (placed[by_mean[lowest_left]] != 0)
                ++lowest_left;
            for (uint32_t rank = lowest_left; rank < count; ++rank) {
                const uint32_t candidate = by_mean[rank];
                if (placed[candidate] == 0 &&
                    (next == count || unders_left[candidate] < unders_left[next]))
                    next = candidate;
            }
        }
        placed[next] = 1;
        order.push_back(next);
        for (uint32_t k = first_over[next]; k < first_over[next + 1]; ++k) {
            const uint32_t over = overs[k];
            if (placed[over] == 0 && unders_left[over] != 0 && --unders_left[over] == 0) {
                ready.push_back(ranks[over]);
                std::push_heap(ready.begin(), ready.end(), lowest_first);
            }
        }
    }
    part_layers(polygons, order);
}

/// Gathers the faces of a polygon of positive winding across which its
/// depth runs along one plane (DepthFace): the whole polygon where every
/// corner lies on the plane of its first fan triangle, else each fan
/// triangle of area.
///
/// @param corners the polygon's corners
/// @param origin the corner the faces are placed from
/// @param[in,out] faces its faces, added to these
/// @param[in,out] points their corners, added to these
void depth_faces(
    std::span<const Corner> corners,
    const Corner& origin,
    std::vector<DepthFace>& faces,
    std::vector<PlanePoint>& points
) {
    const size_t first_face = faces.size();
    // The plane through three corners, as a face of them.
    const auto plane_of = [&](size_t a, size_t b, size_t c, DepthFace& face) {
        const PlanePoint pa = plane_point(corners[a], origin);
        const PlanePoint pb = plane_point(corners[b], origin);
        const PlanePoint pc = plane_point(corners[c], origin);
        const double twice_area = edge_side(pa, pb, pc);
        if (twice_area <= 0.0)
            return false;
        const double rise_b = static_cast<double>(corners[b].depth - corners[a].depth);
        const double rise_c = static_cast<double>(corners[c].depth - corners[a].depth);
        face.along_x = (rise_b * (pc.y - pa.y) - rise_c * (pb.y - pa.y)) / twice_area;
        face.along_y = (rise_c * (pb.x - pa.x) - rise_b * (pc.x - pa.x)) / twice_area;
        face.at_origin = corners[a].depth - face.along_x * pa.x - face.along_y * pa.y;
        return true;
    };
    for (size_t k = 1; k + 1 < corners.size(); ++k) {
        DepthFace face;
        if (!plane_of(0, k, k + 1, face))
            continue;
        if (faces.size() == first_face) {
            bool flat = true;
            for (const Corner& corner : corners) {
                const PlanePoint point = plane_point(corner, origin);
                const double off =
                    face.along_x * point.x + face.along_y * point.y + face.at_origin - corner.depth;
                flat = flat && std::abs(off) <= depth_rounding_allowance;
            }
            if (flat) {
                face.first_point = static_cast<uint32_t>(points.size());
                face.point_count = static_cast<uint32_t>(corners.size());
                for (const Corner& corner : corners)
                    points.push_back(plane_point(corner, origin));
                faces.push_back(face);
                return;
            }
        }
        face.first_point = static_cast<uint32_t>(points.size());
        face.point_count = 3;
        points.insert(
            points.end(),
            {plane_point(corners[0], origin),
             plane_point(corners[k], origin),
             plane_point(corners[k + 1], origin)}
        );
        faces.push_back(face);
    }
}

/// Returns the depth a face's plane gives a point, on the face or past it.
double depth_on(const DepthFace& face, const PlanePoint& point) noexcept {
    return face.along_x * point.x + face.along_y * point.y + face.at_origin;
}

/// Finds where each polygon, drawn in a depth plane's order
/// (find_plane_order), lies under one drawn before it, which a whole order
/// cannot show: where two polygons cross, the one drawn later shows over
/// the other on both sides of the line they cross along, and where the
/// overlaps contradict one another, a polygon is drawn over one the plane
/// shows over it. Of each two that overlap, the area they share is the
/// later's in the processor's order where its depth there is not below the
/// earlier's by more than their shown_margin, and the earlier's elsewhere;
/// the parts of it that are the polygon drawn first's, taken a face of each
/// at a time (depth_faces), are cuts of the polygon drawn second, which leaves
/// them out (cut_under_nearer), so that every point shows the polygon the
/// plane shows there whatever the order. Two whose every point the order
/// already shows as the plane does, the one wholly higher drawn later, are
/// not cut.
///
/// @param corners the frame's corners
/// @param polygons the unit's polygons in the processor's order, as find_plane_order took them
/// @param[in,out] scratch the scratch find_plane_order left its overlaps in
/// @param[in,out] entry the order found, whose cuts this sets
void find_plane_cuts(
    std::span<const Corner> corners,
    std::span<const Polygon> polygons,
    PlaneOrderScratch& scratch,
    KeptPlaneOrder& entry
) {
    const auto count = static_cast<uint32_t>(polygons.size());
    const Corner& origin = corners[polygons.front().first_corner];
    const auto corners_of = [&](uint32_t index) {
        const Polygon& polygon = polygons[index];
        return corners.subspan(polygon.first_corner, polygon.corner_count);
    };
    auto& places = scratch.places;
    places.assign(count, 0);
    for (uint32_t place = 0; place < entry.order.size(); ++place)
        places[entry.order[place]] = place;
    auto& found = scratch.found_cuts;
    auto& points = scratch.found_points;
    auto& shared = scratch.shared;
    auto& clipped = scratch.clipped;
    auto& levels = scratch.levels;
    found.clear();
    points.clear();
    // A polygon that meets several others has its faces found once.
    scratch.faces_of.assign(count, std::nullopt);
    scratch.faces.clear();
    scratch.face_points.clear();
    const auto find_faces = [&](uint32_t index) {
        auto& faces = scratch.faces_of[index];
        if (!faces) {
            const auto first = static_cast<uint32_t>(scratch.faces.size());
            depth_faces(corners_of(index), origin, scratch.faces, scratch.face_points);
            faces = {static_cast<uint32_t>(scratch.faces.size()) - first, first};
        }
    };
    const auto faces_of = [&](uint32_t index) {
        const auto [faces, first] = *scratch.faces_of[index];
        return std::span<const DepthFace>(scratch.faces).subspan(first, faces);
    };
    for (const auto& [under, over] : scratch.edges) {
        const uint32_t earlier = std::min(under, over);
        const uint32_t later = std::max(under, over);
        const PolygonExtent& earlier_extent = scratch.extents[earlier];
        const PolygonExtent& later_extent = scratch.extents[later];
        const int32_t step = yield_step(polygons[later]);
        const bool agrees_throughout = earlier_extent.highest + step <= later_extent.lowest ||
                                       later_extent.highest < earlier_extent.lowest + step;
        const bool drawn_in_order = places[under] < places[over];
        if (agrees_throughout && drawn_in_order)
            continue;
        const uint32_t first = drawn_in_order ? under : over;
        const uint32_t second = drawn_in_order ? over : under;
        const double margin = shown_margin(earlier_extent, later_extent, step);
        // Where the polygon drawn first shows: below the margin when it is
        // the earlier, at or above it when it is the later.
        const double first_side = first == later ? 1.0 : -1.0;
        const bool first_shows_equal = (first == later) == (step == 0);
        const size_t cuts_before = found.size();
        find_faces(earlier);
        find_faces(later);
        const std::span<const PlanePoint> face_points(scratch.face_points);
        for (const DepthFace& earlier_face : faces_of(earlier)) {
            const auto earlier_points =
                face_points.subspan(earlier_face.first_point, earlier_face.point_count);
            for (const DepthFace& later_face : faces_of(later)) {
                const auto later_points =
                    face_points.subspan(later_face.first_point, later_face.point_count);
                PlaneClip& clip = scratch.clip;
                clip.make_room(later_points.size());
                clip.count = later_points.size();
                std::ranges::copy(later_points, clip.points.begin());
                for (size_t k = 0; k < earlier_points.size() && clip.count >= 3; ++k) {
                    clip_to_edge(
                        clip,
                        earlier_points[k],
                        earlier_points[k + 1 < earlier_points.size() ? k + 1 : 0]
                    );
                }
                if (clip.count < 3 || twice_plane_area(clip.shape()) < 2.0 * least_shared_area)
                    continue;
                const auto whole = clip.shape();
                // The share is the first's where this level is not below 0;
                // it runs straight across the share, so it is cut along a line.
                levels.clear();
                bool any = false;
                for (const PlanePoint& point : whole) {
                    const double rise =
                        depth_on(later_face, point) - depth_on(earlier_face, point) - margin;
                    levels.push_back(first_side * rise);
                    any = any || levels.back() >= 0.0;
                }
                if (!any)
                    continue;
                clipped.clear();
                for (size_t m = 0; m < whole.size(); ++m) {
                    const size_t n = (m + 1) % whole.size();
                    if (levels[m] >= 0.0)
                        clipped.push_back(whole[m]);
                    if ((levels[m] >= 0.0) != (levels[n] >= 0.0)) {
                        const double along = levels[m] / (levels[m] - levels[n]);
                        clipped.push_back(
                            {whole[m].x + along * (whole[n].x - whole[m].x),
                             whole[m].y + along * (whole[n].y - whole[m].y)}
                        );
                    }
                }
                // Without the points the cuts doubled where they passed
                // through a corner.
                shared.clear();
                for (const PlanePoint& point : clipped)
                    if (shared.empty() || point.x != shared.back().x || point.y != shared.back().y)
                        shared.push_back(point);
                while (shared.size() > 1 && shared.back().x == shared.front().x &&
                       shared.back().y == shared.front().y)
                    shared.pop_back();
                clipped.swap(shared);
                if (clipped.size() < 3 || twice_plane_area(clipped) < 2.0 * least_cut_area)
                    continue;
                found.emplace_back(
                    places[second],
                    NearerCut{
                        {static_cast<uint32_t>(points.size()),
                         static_cast<uint32_t>(clipped.size())},
                        places[first],
                        first_shows_equal
                    }
                );
                points.insert(points.end(), clipped.begin(), clipped.end());
            }
        }
        if (found.size() == cuts_before && in_rows(polygons[first]) && in_rows(polygons[second]))
            found.emplace_back(
                places[second],
                NearerCut{
                    {static_cast<uint32_t>(points.size()), 0}, places[first], first_shows_equal
                }
            );
    }
    // The cuts by the place of the polygon they cut, in the order found.
    std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    entry.first_cut.assign(count + 1, 0);
    entry.cuts.clear();
    entry.cut_points.clear();
    for (const auto& [place, cut] : found) {
        ++entry.first_cut[place + 1];
        const PlaneCut& part = cut.part;
        entry.cuts.push_back(
            {{static_cast<uint32_t>(entry.cut_points.size()), part.point_count},
             cut.nearer,
             cut.shows_equal}
        );
        const auto from = points.begin() + static_cast<std::ptrdiff_t>(part.first_point);
        entry.cut_points.insert(
            entry.cut_points.end(), from, from + static_cast<std::ptrdiff_t>(part.point_count)
        );
    }
    for (uint32_t place = 0; place < count; ++place)
        entry.first_cut[place + 1] += entry.first_cut[place];
}

/// Puts a unit's polygons in the order a kept result gives and returns its
/// cuts.
///
/// @param entry the order and cuts found for the polygons' shape
/// @param corners the frame's corners
/// @param[in,out] polygons the unit's polygons, reordered; not empty
/// @param[in,out] scratch the scratch
/// @return the cuts of the polygons in their new order, which the next call changes
PlaneCuts ordered_plane_cuts(
    const KeptPlaneOrder& entry,
    std::span<const Corner> corners,
    std::vector<Polygon>& polygons,
    PlaneOrderScratch& scratch
) {
    const Corner& origin = corners[polygons.front().first_corner];
    auto& ordered = scratch.ordered;
    ordered.clear();
    for (const uint32_t index : entry.order)
        ordered.push_back(polygons[index]);
    polygons.swap(ordered);
    return {
        entry.first_cut,
        entry.cuts,
        entry.cut_points,
        {static_cast<double>(origin.x), static_cast<double>(origin.y)}
    };
}

/// Orders a unit's polygons as its depth plane shows them (find_plane_order),
/// reusing exact normalized shapes across units and frames.
///
/// The cuts found with the order (find_plane_cuts) are kept with it.
///
/// @param corners the frame's corners
/// @param[in,out] polygons the unit's polygons, reordered
/// @param[in,out] scratch the scratch
/// @param[in,out] kept the bounded orders kept by exact polygon shape
/// @param indexed_shape writes the exact shape into sized Enhanced scratch
/// @return the cuts of the polygons in their new order, which the next call changes
PlaneCuts order_as_depth_plane(
    std::span<const Corner> corners,
    std::vector<Polygon>& polygons,
    PlaneOrderScratch& scratch,
    PlaneOrderCache<KeptPlaneOrder>& kept,
    bool indexed_shape
) {
    if (polygons.empty())
        return {};
    const uint64_t shape = polygon_shape(corners, polygons, kept.shape(), indexed_shape);
    const auto* found = kept.find(shape);
    if (!found) {
        auto& next = kept.scratch();
        find_plane_order(corners, polygons, scratch, next.order);
        find_plane_cuts(corners, polygons, scratch, next);
        found = &kept.publish(shape);
    }
    return ordered_plane_cuts(*found, corners, polygons, scratch);
}

/// Tells whether a convex piece lies apart from a convex part of the frame
/// of positive winding: the rectangles round them do not overlap, or the
/// whole piece lies on the outer side of one of the part's edges or on it.
///
/// @param piece the piece's points
/// @param region the part's corners
/// @return true when no area of the piece lies inside the part
bool lies_apart(std::span<const CutPoint> piece, std::span<const PlanePoint> region) noexcept {
    if (piece.empty() || region.size() < 3)
        return true;
    double piece_left = piece[0].x;
    double piece_right = piece_left;
    double piece_top = piece[0].y;
    double piece_bottom = piece_top;
    for (const CutPoint& point : piece) {
        piece_left = std::min(piece_left, point.x);
        piece_right = std::max(piece_right, point.x);
        piece_top = std::min(piece_top, point.y);
        piece_bottom = std::max(piece_bottom, point.y);
    }
    double region_left = region[0].x;
    double region_right = region_left;
    double region_top = region[0].y;
    double region_bottom = region_top;
    for (const PlanePoint& corner : region) {
        region_left = std::min(region_left, corner.x);
        region_right = std::max(region_right, corner.x);
        region_top = std::min(region_top, corner.y);
        region_bottom = std::max(region_bottom, corner.y);
    }
    if (piece_right <= region_left || region_right <= piece_left || piece_bottom <= region_top ||
        region_bottom <= piece_top)
        return true;
    for (size_t k = 0; k < region.size(); ++k) {
        const PlanePoint& from = region[k];
        const PlanePoint& to = region[(k + 1) % region.size()];
        if (from.x == to.x && from.y == to.y)
            continue;
        if (std::all_of(piece.begin(), piece.end(), [&](const CutPoint& point) {
                return edge_side(from, to, {point.x, point.y}) <= 0.0;
            }))
            return true;
    }
    return false;
}

/// Leaves out of a polygon's pieces what lies inside a convex part of the
/// frame of positive winding: a piece apart from the part is kept whole
/// (lies_apart), and any other keeps its parts outside the part's edges,
/// taken one edge at a time, an edge of no length, where two of the part's
/// corners meet, dividing nothing.
///
/// @param[in,out] left the pieces, each convex
/// @param region the part's corners, in frame pixels at zoom 1
/// @param[in,out] kept scratch, the pieces left
/// @param[in,out] rest scratch, a piece's part inside the edges so far
/// @param[in,out] side scratch, the part on one side of an edge
void cut_away(
    std::vector<std::vector<CutPoint>>& left,
    std::span<const PlanePoint> region,
    std::vector<std::vector<CutPoint>>& kept,
    std::vector<CutPoint>& rest,
    std::vector<CutPoint>& side
) {
    kept.clear();
    for (std::vector<CutPoint>& piece : left) {
        if (lies_apart(piece, region)) {
            kept.push_back(std::move(piece));
            continue;
        }
        rest = piece;
        for (size_t k = 0; k < region.size() && rest.size() >= 3; ++k) {
            const PlanePoint& from = region[k];
            const PlanePoint& to = region[(k + 1) % region.size()];
            if (from.x == to.x && from.y == to.y)
                continue;
            keep_side(rest, from, to, false, side);
            if (side.size() >= 3 && twice_cut_area(side) >= 2.0 * least_shared_area)
                kept.push_back(side);
            keep_side(rest, from, to, true, side);
            rest.swap(side);
        }
    }
    left.swap(kept);
}

} // namespace

// ---------------------------------------------------------------------------
// The stage's state

/// A body vertex with its interpolated indexed shade row (append_row_bands).
struct ShadedVertex {
    card::Vertex vertex{};
    float shade{};
};

/// A point along a body vertex's edge to another, by the fraction along it:
/// its place, colour, texture coordinates and row.
ShadedVertex mix_shaded(const ShadedVertex& from, const ShadedVertex& to, float along) noexcept {
    const auto level = [along](float a, float b) { return a + along * (b - a); };
    return ShadedVertex{
        {level(from.vertex.x, to.vertex.x),
         level(from.vertex.y, to.vertex.y),
         {level(from.vertex.colour.red, to.vertex.colour.red),
          level(from.vertex.colour.green, to.vertex.colour.green),
          level(from.vertex.colour.blue, to.vertex.colour.blue),
          level(from.vertex.colour.alpha, to.vertex.colour.alpha)},
         level(from.vertex.u, to.vertex.u),
         level(from.vertex.v, to.vertex.v)},
        level(from.shade, to.shade)
    };
}

/// One band of a polygon's shade rows (Emitter::append_row_bands): its
/// row and its corners, a fan, in ModelEmissionBuffers::band_corners; or a
/// triangle within one row, kept whole, its corners the polygon's own by
/// their indices from `first` in ModelEmissionBuffers::shaded_indices.
struct BandSpan {
    uint8_t row{};
    bool whole{};
    uint32_t first{};
    uint32_t count{};
};

/// Keeps one draw's geometry and clipping buffers for the next draw.
struct ModelEmissionBuffers {
    /// Retained geometry storage; a larger draw gives its buffers back when it ends.
    static constexpr size_t maximum_kept_bytes = 256 * 1024;
    std::vector<card::Vertex> vertices;
    std::vector<float> vertex_shades;
    std::vector<ShadedVertex> shaded_vertices;
    std::vector<card::Index> shaded_indices;
    std::vector<card::Index> indices;
    std::vector<card::Vertex> wet_vertices;
    std::vector<float> light; ///< a body's multipliers, a vertex each (append_body)
    std::vector<card::Index> wet_indices;
    std::vector<oa::present::drawing::PolygonSpanRow> texture_rows;
    /// A nearer face's rows, and the pixels of the face being drawn it shows
    /// over, 1 each (mark_nearer_rows).
    std::vector<oa::present::drawing::PolygonSpanRow> nearer_rows;
    std::vector<uint8_t> nearer_shows;
    std::vector<card::Vertex> strip_vertices;
    std::vector<float> strip_shades;
    std::vector<card::Index> strip_indices;
    std::vector<card::Vertex> band_corners;
    std::vector<BandSpan> band_spans;
    /// Each of a polygon's corners' place among a page's vertices, with the
    /// row it was placed for, so that whole triangles share their corners.
    std::vector<uint64_t> band_shared;
    /// Where the bands of one triangle are cut (for_shade_bands), never
    /// emptied.
    std::vector<ShadedVertex> band_scratch =
        std::vector<ShadedVertex>(renderer_model_shading::maximum_band_corners);
    std::vector<card::Vertex> hole_vertices;
    std::vector<card::Index> hole_indices;
    std::vector<card::Vertex> hole_points;
    std::vector<uint32_t> hole_ends;
    std::vector<card::Vertex> hole_next_points;
    std::vector<uint32_t> hole_next_ends;
    std::vector<card::Vertex> hole_rest;
    std::vector<card::Vertex> hole_inner;
    std::vector<double> hole_sides;
    std::vector<HoleEdge> hole_edges;
    std::vector<HoleBox> hole_boxes;

    /// Empties the draw while retaining its buffers' capacity.
    void clear() noexcept {
        vertices.clear();
        vertex_shades.clear();
        shaded_vertices.clear();
        shaded_indices.clear();
        indices.clear();
        wet_vertices.clear();
        light.clear();
        wet_indices.clear();
        texture_rows.clear();
        nearer_rows.clear();
        nearer_shows.clear();
        strip_vertices.clear();
        strip_shades.clear();
        strip_indices.clear();
        band_corners.clear();
        band_spans.clear();
        band_shared.clear();
        hole_vertices.clear();
        hole_indices.clear();
        hole_points.clear();
        hole_ends.clear();
        hole_next_points.clear();
        hole_next_ends.clear();
        hole_rest.clear();
        hole_inner.clear();
        hole_sides.clear();
        hole_edges.clear();
        hole_boxes.clear();
    }

    /// Returns the capacity held by the draw's buffers, excluding their vector objects.
    [[nodiscard]] size_t bytes() const noexcept {
        return (vertices.capacity() + wet_vertices.capacity() + strip_vertices.capacity() +
                hole_vertices.capacity() + hole_points.capacity() + hole_next_points.capacity() +
                hole_rest.capacity() + hole_inner.capacity() + band_corners.capacity()) *
                   sizeof(card::Vertex) +
               (texture_rows.capacity() + nearer_rows.capacity()) *
                   sizeof(oa::present::drawing::PolygonSpanRow) +
               nearer_shows.capacity() +
               (indices.capacity() + wet_indices.capacity() + strip_indices.capacity() +
                hole_indices.capacity() + shaded_indices.capacity()) *
                   sizeof(card::Index) +
               (vertex_shades.capacity() + light.capacity() + strip_shades.capacity()) *
                   sizeof(float) +
               shaded_vertices.capacity() * sizeof(ShadedVertex) +
               band_spans.capacity() * sizeof(BandSpan) +
               band_shared.capacity() * sizeof(uint64_t) +
               band_scratch.capacity() * sizeof(ShadedVertex) +
               (hole_ends.capacity() + hole_next_ends.capacity()) * sizeof(uint32_t) +
               hole_sides.capacity() * sizeof(double) + hole_edges.capacity() * sizeof(HoleEdge) +
               hole_boxes.capacity() * sizeof(HoleBox);
    }

    /// Releases buffers whose combined capacity exceeds the retained storage limit.
    void trim() noexcept {
        if (bytes() > maximum_kept_bytes)
            *this = {};
    }
};

/// What one model draw's polygons are gathered, ordered and cut in, kept
/// from draw to draw: the stage's own, and one for each drawing thread that
/// gathers draws ahead of the frame's emission (ModelStage::prepare_draws).
struct ModelDrawScratch {
    /// The draw's polygons, in drawing order, and their corners.
    std::vector<Corner> corners;
    std::vector<Polygon> polygons;
    PlaneOrderScratch plane_order;
    /// The pieces of the unit's polygons that clearing cut, and their
    /// corners; with the scratch the cutting works in.
    std::vector<CutPiece> cut_pieces;
    std::vector<CutPoint> cut_points;
    std::vector<std::vector<CutPoint>> cut_left;
    std::vector<std::vector<CutPoint>> cut_kept;
    std::vector<CutPoint> cut_rest;
    std::vector<CutPoint> cut_side;
    std::vector<std::vector<CutPoint>> cut_clears;
    /// What each polygon of the picture that clears clears (cut_under_clearing),
    /// by its place from the picture's first polygon, found the first time a
    /// polygon under it needs it: its regions, from clear_regions, and their
    /// points, from clear_points.
    std::vector<ClearedRegions> cleared_by;
    std::vector<PlaneCut> clear_regions;
    std::vector<PlanePoint> clear_points;
    /// The parts of the frame the unit's polygons leave out under nearer
    /// polygons (cut_under_nearer), their points in frame pixels at zoom 1.
    std::vector<Hole> holes;
    std::vector<PlanePoint> hole_points;
    std::vector<OutlineRun> outline_runs;
    /// The primitives a nanoframe's outline is found from: their corners,
    /// and how many corners each takes and whether it fills the image.
    std::vector<oa::present::DepthVertex> outline_corners;
    std::vector<std::pair<uint32_t, bool>> outline_primitives;
    /// A sweeping build preview's mark of each of those primitives on the
    /// plane: the image key for a wall of the image key, else a surface.
    std::vector<uint8_t> outline_surface_marks;
    std::vector<oa::present::DepthVertex> outline_scratch;
    std::vector<uint8_t> outline_depth;
    std::vector<uint8_t> outline_marks;
    std::vector<gw::VertexNormal> normals;
};

/// What the emission reads of a draw's gathering (Emitter::gather_model):
/// its polygons, their corners, the pieces clearing cut and the holes, and
/// a nanoframe's outline.
struct GatheredPolygons {
    std::vector<Corner> corners;
    std::vector<Polygon> polygons;
    std::vector<CutPiece> cut_pieces;
    std::vector<CutPoint> cut_points;
    std::vector<Hole> holes;
    std::vector<PlanePoint> hole_points;
    std::vector<OutlineRun> outline_runs;

    /// Exchanges these with a scratch's, buffers and all.
    ///
    /// @param[in,out] scratch the scratch
    void swap_with(ModelDrawScratch& scratch) noexcept {
        corners.swap(scratch.corners);
        polygons.swap(scratch.polygons);
        cut_pieces.swap(scratch.cut_pieces);
        cut_points.swap(scratch.cut_points);
        holes.swap(scratch.holes);
        hole_points.swap(scratch.hole_points);
        outline_runs.swap(scratch.outline_runs);
    }
};

/// An order a drawing thread found in ModelStage::prepare_draws for a shape
/// the kept orders lacked, which the frame's other draws of that shape take
/// too, and which the first of them to be emitted keeps.
struct FoundPlaneOrder {
    uint64_t digest{};
    std::vector<int64_t> shape{};
    KeptPlaneOrder order{};
    /// Set by the thread that claimed the shape once `order` is whole;
    /// nothing changes the order after that until it is kept.
    std::atomic<bool> complete{};
    bool kept{}; ///< the emission has handed it to the kept orders
};

/// The orders a frame's drawing threads found, so that a new shape many
/// draws share is ordered about once a frame, as the emission alone would
/// order it once, and not once a draw. Its shards by digest keep the
/// threads from waiting on one another; its orders keep their buffers from
/// frame to frame.
class FoundPlaneOrders {
  public:

    /// Forgets the frame's orders, keeping their buffers. Call it while no
    /// drawing thread looks.
    void clear() noexcept {
        for (Shard& shard : shards_)
            shard.used = 0;
    }

    /// Finds the frame's order for a shape, or claims the shape for the
    /// caller, which then orders it and marks it complete.
    ///
    /// @param digest the shape's lookup digest
    /// @param shape the normalized shape
    /// @return the shape's order, and whether the caller claimed it
    [[nodiscard]] std::pair<FoundPlaneOrder*, bool>
    find_or_claim(uint64_t digest, const std::vector<int64_t>& shape) {
        Shard& shard = shards_[digest % shard_count];
        const std::lock_guard hold(shard.lock);
        for (size_t at = 0; at < shard.used; ++at) {
            FoundPlaneOrder& found = *shard.orders[at];
            if (found.digest == digest && found.shape == shape)
                return {&found, false};
        }
        if (shard.used == shard.orders.size())
            shard.orders.push_back(std::make_unique<FoundPlaneOrder>());
        FoundPlaneOrder& claimed = *shard.orders[shard.used++];
        claimed.digest = digest;
        claimed.shape = shape;
        claimed.complete.store(false, std::memory_order_relaxed);
        claimed.kept = false;
        return {&claimed, true};
    }

  private:

    static constexpr size_t shard_count = 64;

    struct Shard {
        std::mutex lock;
        std::vector<std::unique_ptr<FoundPlaneOrder>> orders;
        size_t used{}; ///< the frame's orders, the first of `orders`
    };

    std::array<Shard, shard_count> shards_{};
};

/// One model draw's polygons gathered, ordered and cut on a drawing thread
/// ahead of the frame's emission (ModelStage::prepare_draws), which the
/// draw then emits in the list's order as though it had gathered them
/// itself (Emitter::take_prepared).
struct PreparedModelDraw {
    /// The stage's frame they were gathered for (ModelStage::Impl::frame);
    /// another frame's are not used.
    uint64_t frame{};
    const MeshDraw* draw{};      ///< the draw they were gathered for
    const gw::ModelMesh* mesh{}; ///< the mesh they were gathered from
    bool gathered{};             ///< `polygons` are the draw's
    bool kept{};                 ///< what an earlier frame emitted for it is taken instead
    bool hidden{};               ///< nothing of it can show, so it is not drawn
    GatheredPolygons polygons{}; ///< what the draw's gathering left
    uint64_t units{};            ///< ModelStageCounts::units the gathering added
    uint64_t carried{};          ///< ModelStageCounts::carried it added
    uint64_t cleared_regions{};  ///< ModelStageCounts::cleared_regions it added
    /// The frame's found order the draw took (FoundPlaneOrders), which its
    /// emission keeps for later draws and frames unless another draw's did.
    FoundPlaneOrder* found{};
    /// An order the kept orders lacked, found by the thread for the draw
    /// alone while another thread was still finding the shape's, which the
    /// emission keeps likewise.
    bool order_found{};
    uint64_t order_digest{};
    std::vector<int64_t> order_shape{};
    KeptPlaneOrder order{};

    /// Tells whether a thread found that nothing of a draw can show.
    ///
    /// @param asked the draw
    /// @param now the stage's frame
    /// @return true when the draw is left out of that frame
    [[nodiscard]] bool hides(const MeshDraw& asked, uint64_t now) const noexcept {
        return hidden && frame == now && draw == &asked;
    }
};

/// Thrown where a draw emitted ahead on a drawing thread (ModelStage::emit_ahead)
/// meets something only the stage's own emission may change: a frame not
/// yet on the pages, a page the card does not hold yet, a texture not yet
/// numbered or read, a mesh not yet built, a target or a shadow the stage
/// keeps. The draw is then emitted at its place in the list's order.
struct EmittedAheadRefused {};

/// What a model is named by from one frame to the next, so that what was
/// emitted for it in the last frame is found again (EmittedAhead::name).
struct DrawName {
    const void* pose{};
    const void* model{};
    uint32_t id{};

    friend bool operator==(const DrawName&, const DrawName&) = default;
};

/// Hashes a DrawName.
struct DrawNameHash {
    size_t operator()(const DrawName& name) const noexcept {
        return std::hash<const void*>{}(name.pose) ^ (std::hash<const void*>{}(name.model) << 1) ^
               (size_t{name.id} << 20);
    }
};

/// Where a draw lies on its target: its model's place in map pixels from the
/// camera, and the target pixels the view is panned by.
struct DrawPlace {
    int32_t x{};
    int32_t y{};
    float pan_x{};
    float pan_y{};
    bool operator==(const DrawPlace&) const = default;
};

/// A frame a draw emitted ahead found on the pages without counting a use,
/// which its place in the list's order finds again, counting it, before it
/// takes the draw's batches.
struct FoundFrameUse {
    uint8_t set{}; ///< 0 the pages, 1 the bright pages, 2 the shade rows' pages
    uint64_t frame_id{};
    uint8_t colour_set{};
    gw::FrameRecord record{};  ///< where the frame was
    card::PageHandle handle{}; ///< the card's page the draw read it from
    uint32_t page_size{};      ///< that page's side
    /// The pages' own number for it, which finds it again without a lookup
    /// (SpritePages::renew).
    uint32_t entry{std::numeric_limits<uint32_t>::max()};
};

/// The box round the vertices of a draw, in target pixels.
struct PictureBox {
    float left{};
    float right{};
    float top{};
    float bottom{};
};

/// One model draw emitted on a drawing thread ahead of its place in the
/// list (ModelStage::emit_ahead): its batches in a frame of their own, the
/// vertices and indices counted from 0, which emit_draw takes at the draw's
/// place when every frame the draw read is still where it was. The next
/// frame takes it once more where nothing it was made from has changed
/// (ModelStage::Impl::reusable).
struct EmittedAhead {
    DrawName name{}; ///< the model it was emitted for
    /// What it was made from beside the frame's own settings (describe_draw).
    std::vector<uint32_t> made_from{};
    uint64_t settings{};   ///< KeptSettings::number of the settings it was made under
    DrawPlace place{};     ///< where it was emitted
    FixedVector3 stands{}; ///< the model's place on the map then
    /// Target pixels from there to where it is drawn now, as the camera moved.
    float shift_x{};
    float shift_y{};
    int32_t top{};    ///< the topmost row it may reach, in map pixels from its place
    int32_t bottom{}; ///< the lowest
    /// None of it was left out for lying above or below the battlefield, so it
    /// may be drawn elsewhere.
    bool complete{};
    PictureBox box{}; ///< the box round its vertices, where it was emitted
    /// `batches` are the draw's as `made_from` and `settings` describe it, and
    /// nothing in them changes with time.
    bool kept{};
    bool reused{};          ///< this frame takes what an earlier one emitted
    bool timed{};           ///< the match's time shaped it
    uint64_t pass{};        ///< ModelStage::Impl::ahead_pass it was emitted in
    const MeshDraw* draw{}; ///< the draw
    bool ready{};           ///< the thread emitted it whole
    /// It draws only outside the part of the target it keeps to, so its place
    /// leaves it out of the frame (leaves_target).
    bool unseen{};
    /// Emitted as if the frame had spent its budget for texture strips
    /// before it, which its place then must have.
    bool past_budget{};
    card::CardFrame batches{}; ///< what it emitted
    ModelStageCounts counts{}; ///< what it counted
    BodyLodCounts body_counts{};
    std::vector<FoundFrameUse> found; ///< the frames it found, in the order it found them
    /// The page each shared run of polygons began on (Emitter::emit_polygons)
    /// before the draw had batches of its own; a null handle for none. At its
    /// place each would have begun on the page of the frame's last batch
    /// instead, where that is a page of the models.
    std::vector<card::PageHandle> entry_pages;
    /// The page of the models the batch before the draw's first is expected to
    /// be on, which its first shared run then begins on; a null handle where
    /// that batch is expected on none of them.
    card::PageHandle enters_on{};
    /// The page its place did enter on, likewise, which the next frame's draw
    /// here is expected to.
    card::PageHandle entered{};
    /// The gathering it took (take_prepared), whose orders its place keeps.
    PreparedModelDraw* prepared{};
};

/// What every draw of a frame is made from alike: the view but for its camera,
/// the inputs' rules and the stage's own state. Draws emitted under settings
/// of another number are not taken again.
struct KeptSettings {
    std::vector<uint32_t> words{};
    uint64_t number{1};
    std::vector<uint32_t> scratch{}; ///< the next frame's words

    /// Takes the frame's settings, `scratch`, and counts them where they are
    /// not the last frame's.
    void take() {
        if (words == scratch)
            return;
        words.swap(scratch);
        ++number;
    }
};

/// One model's shadow of a frame's shadows (Emitter::shadows): the place of
/// its draw in the list's draws, and which of the two passes casts it.
struct ShadowJob {
    uint32_t at{};
    bool unfinished_pass{};
};

/// What the models of one colour set are drawn in.
struct StageColours {
    Palette palette{};
    float gamma{1.0F};
    bool set{};                 ///< set_colours gave it
    std::vector<uint8_t> shade; ///< ColourTables::shade, or empty
    std::vector<uint8_t> blue;  ///< ColourTables::blue, or empty
};

/// Tells whether a polygon is drawn from a picture on a page: a texture, or
/// a pack's picture in colours of its own.
[[nodiscard]] bool pictured(const Polygon& polygon) noexcept {
    return polygon.texture != nullptr || polygon.colours != nullptr;
}

/// Tells whether the game draws a model by way of a picture of it, whose
/// pixels the frame may leave undrawn.
[[nodiscard]] bool has_picture(const MeshDraw& drawn) noexcept {
    return drawn.image.indices != nullptr || drawn.image.held;
}

/// Tells whether that picture keeps a height for each pixel.
[[nodiscard]] bool has_deep_picture(const MeshDraw& drawn) noexcept {
    return drawn.image.depth != nullptr || (drawn.image.held && drawn.image.deep);
}

/// Tells whether a unit at half alpha is drawn solid on a target of its own
/// and laid down once: a pack's model, whose light above its own colours can
/// be added only over a solid body. A model that floats keeps its own draws,
/// which the water mirrors.
[[nodiscard]] bool laid_down_whole(const MeshDraw& drawn) noexcept {
    return drawn.translucent && !drawn.layered && !drawn.floats && drawn.model->from_pack &&
           has_picture(drawn) && has_deep_picture(drawn);
}

/// Returns the first of a texture's variants for the look of a polygon.
[[nodiscard]] uint64_t look_variant(const Polygon& polygon) noexcept {
    switch (polygon.recolour) {
    case Recolour::none:
        break;
    case Recolour::blue:
        return blue_variants;
    case Recolour::solid:
        return first_solid_variant + polygon.solid;
    }
    return 0;
}

/// Turns a rendered texture's texels, once shaded, to a polygon's look.
///
/// @param polygon the polygon
/// @param colours its set's colours
/// @param[in,out] rendered the texture
void recolour_texture(
    const Polygon& polygon, const StageColours& colours, oa::formats::gaf::RenderedFrame& rendered
) {
    if (polygon.recolour == Recolour::solid)
        std::ranges::fill(rendered.pixels, polygon.solid);
    if (polygon.recolour == Recolour::blue)
        for (uint8_t& index : rendered.pixels)
            index = colours.blue[index];
}

/// Renders a pack's picture in a set's palette, for a table of the game's
/// to read: its shape is the picture's own cut-out.
///
/// @param picture the picture, with texels
/// @param palette the set's palette
/// @param policy the game's model rules
/// @param[out] rendered the picture's indices
void index_colours(
    const ColourPicture& picture,
    const Palette& palette,
    const oa::present::ModelPolicy& policy,
    oa::formats::gaf::RenderedFrame& rendered
) {
    const std::span entries(reinterpret_cast<const uint8_t*>(&palette), sizeof(palette));
    rendered.width = static_cast<uint16_t>(picture.width);
    rendered.height = static_cast<uint16_t>(picture.height);
    rendered.origin_x = 0;
    rendered.origin_y = 0;
    rendered.pixels.resize(
        static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height)
    );
    oa::present::model_pipeline::PaletteMatch match(entries, policy);
    oa::present::model_pipeline::index_picture(picture, match, policy.texture_key, rendered.pixels);
    // No texel that is drawn takes the key.
    rendered.coverage.resize(rendered.pixels.size());
    std::ranges::transform(rendered.pixels, rendered.coverage.begin(), [&](uint8_t index) {
        return static_cast<uint8_t>(index != policy.texture_key);
    });
}

/// A texture as the pages number it: its frame in the library and the texel
/// it leaves out.
struct TextureName {
    const void* picture{};
    int16_t key{every_texel};

    friend bool operator==(const TextureName&, const TextureName&) = default;
};

/// Spreads a texture's name over a table's buckets.
struct TextureNameHash {
    /// @param name the name
    /// @return its hash
    [[nodiscard]] size_t operator()(const TextureName& name) const noexcept {
        return std::hash<const void*>{}(name.picture) + static_cast<size_t>(name.key + 1);
    }
};

struct ModelStage::Impl {
    /// The colour sets by number; one no call has set is black, unshaded.
    std::vector<StageColours> colour_sets{1};
    /// Counts the changes of any set, so that what was prepared before one is
    /// not drawn after it.
    uint64_t colour_revision{};
    std::vector<PageSlot> slots;
    std::vector<PageSlot> bright_slots;
    /// The frames of lit textures remapped through the shade table's rows
    /// (Emitter::place_shaded_texture): a page set of their own, at the
    /// largest page side, so that they neither scatter the other models'
    /// frames over more pages nor take their memory, and a building's rows
    /// lie on few pages.
    gw::SpritePages shade_pages{gw::Limits{
        gw::max_page_size, gw::max_page_size, page_memory_limit, largest_page_memory_limit
    }};
    std::vector<PageSlot> shade_slots;
    /// Each texture's number on the pages, and the next number to give.
    std::unordered_map<TextureName, uint64_t, TextureNameHash> numbers;
    uint64_t next_number{first_texture_number};
    /// Whether each texture has a texel of its key.
    std::unordered_map<TextureName, bool, TextureNameHash> keyed_texels;
    std::unordered_map<const Model*, MeshEntry> meshes;
    bool body_lod_enabled{};
    BodyLodCounts body_lod_counts{};
    size_t body_mesh_bytes{};
    size_t body_source_bytes{};
    uint64_t body_frame{1};
    std::vector<BodyChoice> body_choices{};
    gw::SpritePages body_images{gw::Limits{
        body_image_page_side, body_image_page_side, body_image_page_bytes, maximum_body_image_bytes
    }};
    std::vector<PageSlot> body_image_slots;
    /// At most one record per unit slot (body_choice_count); atlas cells may
    /// be evicted independently.
    std::unordered_map<uint32_t, BodyImage> body_image_records;
    gw::GrowthHooks body_image_growth{};
    uint64_t body_prepare_serial{};
    std::optional<BodyImageBatch> body_image_batch;

    /// Cached soft-edged aircraft silhouettes; at most 256 pages of 256 square texels.
    struct AircraftShadow {
        card::PageHandle page{};
        uint32_t width{}, height{}, radius{}, revision{};
        const void* image_data{};
        uint64_t used_frame{}; ///< aircraft_shadow_frame when last drawn
    };

    std::unordered_map<uint32_t, AircraftShadow> aircraft_shadows;
    /// Frames begun, so that a full shadow cache hands the page drawn
    /// longest ago to a new aircraft.
    uint64_t aircraft_shadow_frame{};
    card::PageHandle solid_page{};
    /// Where a layered model that does not cover all under it is drawn, a
    /// picture at a time (Emitter::blend_layers), of the battlefield's size
    /// and its target's factor, so that its edges are smoothed as every
    /// other model's are.
    card::TargetHandle layer_target{};
    uint32_t layer_width{};
    uint32_t layer_height{};
    uint32_t layer_asked{};  ///< the battlefield's factor the target was made for
    uint32_t layer_factor{}; ///< the factor it has: that one, or the halving there was room for
    card::TargetHandle shadow_target{};
    uint32_t shadow_width{};
    uint32_t shadow_height{};
    /// A model's shadow as the game casts it, and that shadow as a frame for
    /// the pages (game_shadow_of_model), kept from draw to draw.
    pipeline::GroundShadow game_shadow;
    oa::formats::gaf::RenderedFrame game_shadow_frame;
    /// Polygon ordering and cuts shared only by complete equal normalized shapes.
    PlaneOrderCache<KeptPlaneOrder> kept_plane_orders;
    /// Scratch of a frame's emission, kept from frame to frame.
    ModelDrawScratch scratch;
    /// Frames begun (begin_frame), which a prepared draw is gathered for.
    uint64_t frame{};
    /// The draws of the list prepare_draws gathered, by their place in the
    /// list's models, kept with their buffers from frame to frame.
    std::vector<PreparedModelDraw> prepared;
    /// The orders prepare_draws's threads found for shapes the kept orders
    /// lacked.
    FoundPlaneOrders found_plane_orders;
    /// Each drawing thread's scratch for prepare_draws and emit_ahead.
    std::vector<ModelDrawScratch> thread_scratch;
    /// Each drawing thread's emission buffers for emit_ahead.
    std::vector<ModelEmissionBuffers> thread_emission;
    /// The draws emit_ahead emitted, by their place in the list's models.
    std::vector<EmittedAhead> emitted_ahead;
    /// What the last frame emitted ahead, by its own places, from which
    /// prepare_draws hands each model its own again.
    std::vector<EmittedAhead> emitted_before;
    /// What the last frame emitted of the models' shadows, likewise.
    std::vector<EmittedAhead> shadows_before;
    /// The last frame's models by name, filled when one is not at the place
    /// it was.
    std::unordered_map<DrawName, size_t, DrawNameHash> before_by_name;
    KeptSettings body_settings;
    KeptSettings shadow_settings;
    /// Counts what changes the stage's state that settings do not show: its
    /// pages emptied, its colours or a mesh made again.
    uint64_t kept_epoch{};
    /// The places in the list's draws of every draw emitted ahead, now or in
    /// an earlier frame.
    std::vector<uint32_t> ahead_places;
    /// The places in the list's draws of the draws emit_ahead emits.
    std::vector<uint32_t> ahead_jobs;
    /// The frame's model shadows, in the order they are emitted.
    std::vector<ShadowJob> shadow_jobs;
    /// Those shadows as the drawing threads emitted them (Emitter::shadows_ahead),
    /// by their place in shadow_jobs, kept with their buffers from frame to frame.
    std::vector<EmittedAhead> shadows_ahead;
    /// Counts emit_ahead's passes; a draw emitted in another is not taken.
    uint64_t ahead_pass{};
    /// Where the last frame's camera was, with its part of a pixel, and the
    /// frames since it moved.
    DrawPlace camera{};
    uint32_t frames_at_rest{};

    /// Notes where the frame's camera is, and tells whether it moves: whether
    /// it was elsewhere in either of the last two frames, as a slow one may
    /// stand for a frame between two pixels.
    ///
    /// @param now where it is
    /// @return true while it moves
    [[nodiscard]] bool camera_moves(const DrawPlace& now) noexcept {
        constexpr uint32_t resting = 2;
        frames_at_rest = camera == now ? std::min(frames_at_rest + 1, resting) : 0;
        camera = now;
        return frames_at_rest < resting;
    }

    /// emit_ahead's draws may be taken: from emit_ahead to drop_emitted_ahead.
    bool ahead_open{};
    /// The place in the list's draws from which the last frame had spent its
    /// budget for texture strips; none for a frame that did not.
    size_t budget_spent_seen{none_spent};
    /// This frame's guess of that place, from the last frame's: the draws
    /// from it on are emitted ahead as past the budget.
    size_t budget_spent_from{none_spent};
    /// The vertices and indices of the draws left out of this frame as out of
    /// sight (EmittedAhead::unseen). They count against the strip budget, so
    /// that it runs out at the same draw as if they were there.
    size_t unseen_vertices{};
    size_t unseen_indices{};

    /// Tells whether a frame has spent its budget for texture strips
    /// (most_strip_frame_vertices, most_strip_frame_indices) once it holds so
    /// much more.
    ///
    /// @param drawn the frame
    /// @param vertices the vertices it is to take yet
    /// @param indices the indices
    /// @return true when it has
    [[nodiscard]] bool budget_spent(
        const card::CardFrame& drawn, size_t vertices = 0, size_t indices = 0
    ) const noexcept {
        return drawn.vertices.size() + unseen_vertices + vertices >= most_strip_frame_vertices ||
               drawn.indices.size() + unseen_indices + indices >= most_strip_frame_indices;
    }

    /// The places in the list's models of the draws prepare_draws gathers.
    std::vector<uint32_t> prepared_jobs;
    std::vector<FixedVector3> points;
    std::vector<gw::PixelPoint> projected;
    oa::formats::gaf::RenderedFrame rendered;
    ModelEmissionBuffers emission;

    /// Returns what the models of a colour set are drawn in.
    ///
    /// @param set the set
    /// @return its colours; those of a set never set are black, unshaded
    [[nodiscard]] const StageColours& colours_of(uint8_t set) const noexcept {
        static const StageColours unset{};
        return set < colour_sets.size() ? colour_sets[set] : unset;
    }

    /// Whether a page is one the models' pictures or shaded rows lie on.
    ///
    /// @param page the page
    /// @return whether a slot of the models' pages holds it
    [[nodiscard]] bool models_page(card::PageHandle page) const noexcept {
        if (page == card::PageHandle{})
            return false;
        for (const auto* set : {&slots, &bright_slots, &shade_slots})
            if (std::ranges::any_of(*set, [&](const PageSlot& slot) {
                    return slot.handle == page;
                }))
                return true;
        return false;
    }

    /// Whether a draw emitted ahead began as it would after a batch on a page.
    ///
    /// @param ahead the draw
    /// @param last the page of the batch before it
    /// @return false where its first shared runs would have begun on another page
    [[nodiscard]] bool enters_as(const EmittedAhead& ahead, card::PageHandle last) const noexcept {
        if (ahead.entry_pages.empty())
            return true;
        if (!models_page(last))
            return ahead.enters_on == card::PageHandle{};
        return std::ranges::all_of(ahead.entry_pages, [&](card::PageHandle page) {
            return page == last;
        });
    }

    /// Forgets the pages' and meshes' state, keeping the executor's handles
    /// for close or upload to free.
    void forget_contents() {
        // The shade pages' frames are found by the frames' numbers too.
        shade_pages.clear();
        numbers.clear();
        next_number = first_texture_number;
        keyed_texels.clear();
        meshes.clear();
        body_image_records.clear();
        body_image_batch.reset();
        body_mesh_bytes = 0;
        body_source_bytes = 0;
        ++body_frame;
        ++kept_epoch;
    }

    /// Returns the solid page, or none where the card no longer holds it, so
    /// that what was drawn from it is emitted again.
    [[nodiscard]] card::PageHandle live_solid_page(const card::Executor& executor) const {
        return solid_page != card::PageHandle{} && executor.page_alive(solid_page)
                   ? solid_page
                   : card::PageHandle{};
    }

    /// Hands a model what the last frame emitted for it, if it did.
    ///
    /// @param[in,out] before the last frame's
    /// @param at the model's place this frame, where it is looked for first
    /// @param name the model
    /// @param[in,out] named whether before_by_name holds `before`
    /// @param[in,out] now this frame's record, which takes the last one's, or
    ///     is left with nothing to take
    void hand_over(
        std::vector<EmittedAhead>& before,
        size_t at,
        const DrawName& name,
        bool& named,
        EmittedAhead& now
    ) {
        size_t from = at;
        if (at >= before.size() || before[at].name != name) {
            if (!named) {
                named = true;
                before_by_name.clear();
                for (size_t n = 0; n < before.size(); ++n)
                    if (before[n].name != DrawName{})
                        before_by_name.insert_or_assign(before[n].name, n);
            }
            const auto found = before_by_name.find(name);
            from = found != before_by_name.end() ? found->second : before.size();
        }
        if (from < before.size() && before[from].name == name) {
            std::swap(now, before[from]);
            before[from].name = {};
            before[from].kept = false;
        } else {
            now.kept = false;
            now.name = name;
            now.entered = {};
        }
        now.reused = false;
    }

    /// Tells whether what an earlier frame emitted for a draw is what this
    /// one would emit: made from the same, at the same place. One that moved,
    /// even by whole pixels, is emitted again: its corners round by where they
    /// lie, and an edge through a sample's middle may then fall on its other
    /// side. While the camera moves that is let be for a body that stands
    /// still and moved by whole pixels of the target: a few pixels of its
    /// edges may show what lies beside them until the camera rests
    /// (camera_moves). Where it is not the same, the record is readied for the
    /// draw to be emitted.
    ///
    /// @param[in,out] now the draw's record; its shift is set
    /// @param[in,out] made_from what the draw is made from, which is taken
    /// @param settings the number of the frame's settings
    /// @param place where the draw lies
    /// @param stands the model's place on the map, where it may be taken moved
    /// @param scale target pixels to a map pixel
    /// @return true when it is taken again
    [[nodiscard]] static bool reusable(
        EmittedAhead& now,
        std::vector<uint32_t>& made_from,
        uint64_t settings,
        const DrawPlace& place,
        const FixedVector3* stands = nullptr,
        double scale = 1.0
    ) {
        now.reused = false;
        if (now.kept && now.settings == settings && now.made_from == made_from) {
            const double across = (double{place.pan_x} + scale * place.x) -
                                  (double{now.place.pan_x} + scale * now.place.x);
            const double down = (double{place.pan_y} + scale * place.y) -
                                (double{now.place.pan_y} + scale * now.place.y);
            now.reused = now.place == place ||
                         (stands != nullptr && now.complete && now.stands.x == stands->x &&
                          now.stands.y == stands->y && now.stands.z == stands->z &&
                          std::floor(across) == across && std::floor(down) == down);
            now.shift_x = now.reused ? static_cast<float>(across) : 0.0F;
            now.shift_y = now.reused ? static_cast<float>(down) : 0.0F;
        }
        if (now.reused)
            return true;
        now.made_from.swap(made_from);
        now.settings = settings;
        now.place = place;
        now.kept = false;
        return false;
    }
};

namespace {

/// Makes the executor's page of one of the sprite pages' pages, or makes it
/// again when the page was released and made again at another size, and
/// uploads it whole. The page at its old size, which batches of the frame
/// being built may name, is destroyed once the frame has run.
bool ensure_page_slot(
    card::Executor& executor,
    gw::SpritePages& pages,
    std::vector<PageSlot>& slots,
    uint32_t index,
    ModelStageCounts& counts,
    std::string& error
) {
    const auto all = pages.pages();
    if (index >= all.size())
        return false;
    const gw::Page& page = all[index];
    if (slots.size() <= index)
        slots.resize(index + 1);
    PageSlot& slot = slots[index];
    if (slot.handle != card::PageHandle{} && slot.size == page.size &&
        executor.page_alive(slot.handle))
        return true;
    if (slot.handle != card::PageHandle{})
        executor.retire_page(slot.handle);
    slot = {};
    if (page.size == 0)
        return false;
    const card::PageHandle made = executor.create_page({page.size, page.size, 1});
    if (made == card::PageHandle{}) {
        error = "model stage: cannot make a texture page: " + executor.error();
        return false;
    }
    if (!executor.update_page(made, 0, nullptr, page.texels.data(), page.size * gw::texel_bytes)) {
        error = "model stage: cannot upload a texture page: " + executor.error();
        executor.destroy_page(made);
        return false;
    }
    ++counts.page_uploads;
    pages.clear_dirty(index);
    slot = {made, page.size};
    return true;
}

/// Uploads the texels written to the pages since the last upload, and frees
/// the executor's pages of pages released since once the frame being built,
/// whose batches may name them, has run.
bool upload_pages(
    card::Executor& executor,
    gw::SpritePages& pages,
    std::vector<PageSlot>& slots,
    ModelStageCounts& counts,
    std::string& error
) {
    const auto all = pages.pages();
    bool uploaded = true;
    for (uint32_t index = 0; index < slots.size(); ++index) {
        PageSlot& slot = slots[index];
        if (slot.handle == card::PageHandle{})
            continue;
        if (index >= all.size() || all[index].size == 0 || all[index].size != slot.size) {
            executor.retire_page(slot.handle);
            slot = {};
            continue;
        }
        const gw::Page& page = all[index];
        if (page.dirty.empty())
            continue;
        const card::Rect part{page.dirty.x, page.dirty.y, page.dirty.width, page.dirty.height};
        const uint8_t* texels =
            page.texels.data() +
            (size_t{page.dirty.y} * page.size + size_t{page.dirty.x}) * gw::texel_bytes;
        if (!executor.update_page(slot.handle, 0, &part, texels, page.size * gw::texel_bytes)) {
            error = "model stage: cannot upload a texture page: " + executor.error();
            uploaded = false;
            continue;
        }
        ++counts.page_uploads;
        pages.clear_dirty(index);
    }
    return uploaded;
}

/// Frees the executor's pages of a page set.
void free_pages(card::Executor& executor, std::vector<PageSlot>& slots) noexcept {
    for (PageSlot& slot : slots)
        if (slot.handle != card::PageHandle{})
            executor.destroy_page(slot.handle);
    slots.clear();
}

/// The emission of one frame: the inputs, the view and the frame the
/// batches go to, with the stage's state.
/// Keeps the orders a draw's gathering found (PreparedModelDraw::found and
/// order_found) for later draws and frames, unless another draw's did.
///
/// @param[in,out] impl the stage
/// @param[in,out] prepared the gathering its draw took
/// @param[in,out] counts the stage's counts
void keep_orders(ModelStage::Impl& impl, PreparedModelDraw& prepared, ModelStageCounts& counts) {
    if (prepared.found != nullptr) {
        FoundPlaneOrder& found = *prepared.found;
        if (!found.kept) {
            impl.kept_plane_orders.adopt(found.digest, found.shape, found.order);
            found.kept = true;
            ++counts.orders_found;
        }
        prepared.found = nullptr;
    }
    if (prepared.order_found) {
        impl.kept_plane_orders.adopt(prepared.order_digest, prepared.order_shape, prepared.order);
        prepared.order_found = false;
        ++counts.orders_found;
    }
}

/// Adds a value to what a draw is made from, as whole words.
template <typename Value>
void describe(std::vector<uint32_t>& words, const Value& value) {
    static_assert(std::is_trivially_copyable_v<Value>);
    std::array<uint32_t, (sizeof(Value) + sizeof(uint32_t) - 1) / sizeof(uint32_t)> parts{};
    std::memcpy(parts.data(), &value, sizeof(Value));
    words.insert(words.end(), parts.begin(), parts.end());
}

/// Tells whether a layered model lets what is under it through: it is drawn
/// on a target the stage keeps, a picture at a time, so only at its place in
/// the list's order.
[[nodiscard]] bool mixes_layers(const MeshDraw& drawn) noexcept {
    return drawn.layered && (drawn.opacity || drawn.translucent);
}

/// Lists everything the emission of a model's body or shadow reads of its
/// draw but where it lies, in whole map pixels: its pieces as they are posed,
/// its look, the pictures its running textures show, how high it stands where
/// that shows, and the part of the target it keeps to.
///
/// @param in the frame's inputs
/// @param drawn the draw, which carries nothing
/// @param mesh its mesh
/// @param shadow true for its shadow's emission
/// @param scissor the part of the target over the map, for a draw that keeps to it
/// @param[out] words what the draw is made from
/// @param[out] top the topmost row its body may reach, in map pixels from its place
/// @param[out] bottom the lowest
void describe_draw(
    const ModelFrameInputs& in,
    const MeshDraw& drawn,
    const gw::ModelMesh& mesh,
    bool shadow,
    const card::Rect& scissor,
    std::vector<uint32_t>& words,
    int32_t& top,
    int32_t& bottom
) {
    words.clear();
    top = std::numeric_limits<int32_t>::max();
    bottom = std::numeric_limits<int32_t>::lowest();
    describe(words, &mesh);
    describe(words, drawn.model);
    describe(words, drawn.model->objects.data());
    describe(words, drawn.cover);
    const auto& image = drawn.image;
    uint32_t looks = 0;
    for (const bool look :
         {drawn.drawn,
          drawn.still,
          drawn.lit,
          drawn.structure,
          drawn.own,
          drawn.digger,
          drawn.translucent,
          drawn.on_map,
          drawn.scenery,
          drawn.piece_still,
          drawn.layered,
          has_picture(drawn),
          has_deep_picture(drawn),
          image.current,
          shadow,
          drawn.build.has_value(),
          drawn.build && drawn.build->scan.has_value(),
          drawn.opacity.has_value(),
          drawn.silhouette.has_value()})
        looks = (looks << 1) | (look ? 1U : 0U);
    words.push_back(looks);
    words.push_back(
        uint32_t{drawn.owner} | uint32_t{drawn.team} << 8 | uint32_t{drawn.colour_set} << 16 |
        uint32_t{image.key} << 24
    );
    words.push_back(
        uint32_t{drawn.opacity.value_or(0)} | uint32_t{drawn.silhouette.value_or(0)} << 8
    );
    if (drawn.build) {
        const BuildBands& bands = *drawn.build;
        words.push_back(
            uint32_t{bands.band_low} | uint32_t{bands.band_end} << 8 | uint32_t{bands.outline} << 16
        );
        describe(words, bands.below);
        describe(words, bands.band);
        describe(words, bands.above);
        if (bands.scan) {
            describe(words, bands.scan->axis_x);
            describe(words, bands.scan->axis_z);
            describe(words, bands.scan->low);
            describe(words, bands.scan->high);
            words.push_back(bands.scan->colour);
        }
    }
    if (shadow) {
        words.push_back(static_cast<uint32_t>(drawn.shadow.shape));
        describe(words, drawn.shadow.clear_up_to);
    }
    if (drawn.on_map)
        describe(words, scissor);
    // Where the sea cuts a layered model goes by its height above it.
    if (drawn.layered)
        describe(words, in.draws->view.sea_level);
    int32_t lowest = std::numeric_limits<int32_t>::max();
    for (const MeshPiece& piece : oa::present::scene::pieces_of(*in.draws, drawn)) {
        words.push_back(piece.object);
        words.push_back(piece.flags);
        if ((piece.flags & piece_visible) == 0)
            continue;
        const size_t first = words.size();
        static_assert(sizeof(FixedVector3) % sizeof(uint32_t) == 0);
        words.push_back(static_cast<uint32_t>(piece.points.size()));
        words.resize(first + 1 + piece.points.size() * (sizeof(FixedVector3) / sizeof(uint32_t)));
        std::memcpy(words.data() + first + 1, piece.points.data(), piece.points.size_bytes());
        for (const FixedVector3& point : piece.points) {
            const int32_t row =
                signed_high_word(wrap_sub(0, point.z)) - (signed_high_word(point.y) >> 1);
            lowest = std::min(lowest, point.y);
            top = std::min(top, row);
            bottom = std::max(bottom, row);
        }
    }
    if (std::ranges::any_of(mesh.textures, [](const gw::MeshTexture& texture) {
            return texture.kind == gw::TextureKind::animated;
        }))
        for (const MeshObject& object : drawn.model->objects)
            for (const MeshFace& face : object.faces)
                if (face.cursor != nullptr)
                    words.push_back(
                        uint32_t{face.cursor->frame_index} |
                        (face.cursor->sequence != nullptr ? 1U << 16 : 0U)
                    );
    if (shadow)
        return;
    // A picture's pieces are placed by the whole map pixel the model is on.
    // Pieces drawn without one are floored after the model's place is added.
    const FixedVector3& at = drawn.position;
    if (!has_picture(drawn) || !has_deep_picture(drawn)) {
        constexpr int32_t fraction = 0xffff;
        describe(words, at.y);
        words.push_back(static_cast<uint32_t>(at.x & fraction));
        words.push_back(static_cast<uint32_t>(at.z & fraction));
        return;
    }
    // Its height shows only where the sea reaches it.
    const int32_t depth = in.draws->view.sea_level - signed_high_word(at.y);
    words.push_back(static_cast<uint32_t>(std::max(depth, 0)));
    const double foot = (double{static_cast<float>(lowest)} + at.y) / 65536.0;
    if (in.water_shimmer > 0 && foot < double{in.water_sea_level} + 1.0)
        describe(words, at.y);
}

/// Lists what every draw of a frame is emitted from alike (KeptSettings).
///
/// @param in the frame's inputs
/// @param view the frame's view
/// @param epoch ModelStage::Impl::kept_epoch
/// @param solid the stage's solid page
/// @param[out] words the settings
void describe_frame(
    const ModelFrameInputs& in,
    const SceneView& view,
    uint64_t epoch,
    card::PageHandle solid,
    std::vector<uint32_t>& words
) {
    words.clear();
    describe(words, epoch);
    describe(words, solid);
    describe(words, view.origin_x);
    describe(words, view.origin_y);
    describe(words, view.scale);
    describe(words, view.zoom);
    describe(words, view.width);
    describe(words, view.height);
    describe(words, view.target);
    describe(words, view.target_factor);
    describe(words, in.water_shimmer);
    describe(words, in.water_sea_level);
    describe(words, in.draws->view.sea_level);
    describe(words, in.draws->shadow_level);
    describe(words, in.materials);
    const oa::present::ModelPolicy& policy = in.policy;
    describe(words, policy.light);
    describe(words, policy.light_scale);
    describe(words, policy.shading);
    describe(words, policy.ambient);
    describe(words, policy.zero_row);
    describe(words, policy.unlit_texture_tie);
    words.push_back(
        uint32_t{policy.texture_key} | uint32_t{policy.image_key} << 8 |
        uint32_t{policy.texture_inset} << 16 | uint32_t{in.blend_steps} << 24
    );
    uint32_t rules = 0;
    for (const bool rule :
         {view.truncate_geometry,
          view.keeps_fractions,
          in.moving_pieces_once_built,
          in.new_unit_shadows,
          in.share_solid_materials,
          policy.sampled_at_corner,
          policy.textured_triangles,
          policy.faced_by_first_corners})
        rules = (rules << 1) | (rule ? 1U : 0U);
    words.push_back(rules);
}

/// Tells whether a draw of a list may be emitted ahead, and what was emitted
/// for it taken again in a later frame.
///
/// @param lod whether the distance bodies are on
/// @param inputs the frame's inputs
/// @param view the frame's view
/// @return false for the distance bodies, a draw whose heights are wanted and
///     a photo tile
[[nodiscard]] bool
ahead_allowed(bool lod, const ModelFrameInputs& inputs, const SceneView& view) noexcept {
    return !lod && inputs.vertex_heights == nullptr && view.strip_anchor_x == 0.0F &&
           view.strip_anchor_y == 0.0F && view.tile_map_x == 0 && view.tile_map_y == 0;
}

/// Names each frame a draw found once, and marks what it emitted to be taken
/// again in the next frame where nothing in it changes with time.
///
/// @param[in,out] ahead the draw, emitted whole
void keep_emitted(EmittedAhead& ahead) {
    const auto name_of = [](const FoundFrameUse& use) {
        return std::tuple(use.set, use.colour_set, use.frame_id);
    };
    std::ranges::sort(ahead.found, {}, name_of);
    const auto repeated = std::ranges::unique(ahead.found, {}, name_of);
    ahead.found.erase(repeated.begin(), repeated.end());
    // Past the strip budget a body out of sight is left out, which one that
    // comes into sight must not be.
    ahead.kept = !ahead.timed && !(ahead.past_budget && ahead.batches.batches.empty());
}

/// Finds the box round all that a draw emitted.
///
/// @param drawn its batches, in a frame of their own
/// @return the box; one at no place for a draw of no vertices
[[nodiscard]] PictureBox box_of(const card::CardFrame& drawn) noexcept {
    if (drawn.vertices.empty())
        return {};
    const card::Vertex& first = drawn.vertices.front();
    PictureBox box{first.x, first.x, first.y, first.y};
    for (const card::Vertex& vertex : drawn.vertices) {
        box.left = std::min(box.left, vertex.x);
        box.right = std::max(box.right, vertex.x);
        box.top = std::min(box.top, vertex.y);
        box.bottom = std::max(box.bottom, vertex.y);
    }
    return box;
}

/// Tells whether all that a draw emitted lies, where it is drawn now, outside
/// the part of the target each of its batches keeps to, so that none of it
/// shows.
///
/// @param ahead what it emitted, with its box and its shift
/// @return true when it does; false for a draw of no batches
[[nodiscard]] bool leaves_target(const EmittedAhead& ahead) {
    // Room for what the card draws of an edge beside its corners' places.
    constexpr float margin = 2.0F;
    if (ahead.batches.batches.empty() || ahead.batches.vertices.empty())
        return false;
    return std::ranges::all_of(ahead.batches.batches, [&](const card::Batch& batch) {
        const card::Rect& kept = batch.scissor;
        return batch.operation == card::Operation::draw && batch.scissored &&
               (ahead.box.right + ahead.shift_x + margin < static_cast<float>(kept.x) ||
                ahead.box.bottom + ahead.shift_y + margin < static_cast<float>(kept.y) ||
                ahead.box.left + ahead.shift_x - margin > static_cast<float>(kept.x + kept.width) ||
                ahead.box.top + ahead.shift_y - margin > static_cast<float>(kept.y + kept.height));
    });
}

/// Joins to a frame the batches a drawing thread emitted into a frame of
/// their own, as their own emission would have joined them there.
///
/// @param ahead what the thread emitted
/// @param[in,out] frame the frame
void append_batches(const EmittedAhead& ahead, card::CardFrame& frame) {
    const auto base = static_cast<card::Index>(frame.vertices.size());
    const auto first = static_cast<card::Index>(frame.indices.size());
    frame.vertices.insert(
        frame.vertices.end(), ahead.batches.vertices.begin(), ahead.batches.vertices.end()
    );
    if (ahead.shift_x != 0.0F || ahead.shift_y != 0.0F)
        for (card::Vertex& vertex : std::span(frame.vertices).subspan(base)) {
            vertex.x += ahead.shift_x;
            vertex.y += ahead.shift_y;
        }
    frame.indices.resize(frame.indices.size() + ahead.batches.indices.size());
    std::ranges::transform(
        ahead.batches.indices, frame.indices.begin() + first, [base](card::Index index) {
            return base + index;
        }
    );
    size_t from = 0;
    if (!ahead.batches.batches.empty() && !frame.batches.empty()) {
        // As the first batch would have joined the frame's last
        // (Emitter::append_batch).
        card::Batch& last = frame.batches.back();
        const card::Batch& next = ahead.batches.batches.front();
        if (last.operation == card::Operation::draw && next.operation == card::Operation::draw &&
            last.target == next.target && last.page == next.page && last.level == 0 &&
            next.level == 0 && last.blend == next.blend && last.sampling == next.sampling &&
            last.scissored == next.scissored && last.keeps_fractions == next.keeps_fractions &&
            last.scissor.x == next.scissor.x && last.scissor.y == next.scissor.y &&
            last.scissor.width == next.scissor.width &&
            last.scissor.height == next.scissor.height &&
            last.first_index + last.index_count == first + next.first_index) {
            last.index_count += next.index_count;
            from = 1;
        }
    }
    for (size_t at = from; at < ahead.batches.batches.size(); ++at) {
        card::Batch batch = ahead.batches.batches[at];
        batch.first_index += first;
        frame.batches.push_back(batch);
    }
}

/// Joins to a frame what a drawing thread emitted, unless none of it shows
/// there, and adds what it counted.
///
/// @param ahead what the thread emitted
/// @param[in,out] frame the frame
/// @param[in,out] counts the stage's counts
/// @param[in,out] body the stage's body counts
void append_ahead(
    const EmittedAhead& ahead, card::CardFrame& frame, ModelStageCounts& counts, BodyLodCounts& body
) {
    if (!ahead.unseen)
        append_batches(ahead, frame);
    const ModelStageCounts& added = ahead.counts;
    counts.units += added.units;
    counts.carried += added.carried;
    counts.projectiles += added.projectiles;
    counts.debris += added.debris;
    counts.fragments += added.fragments;
    counts.polygons += added.polygons;
    counts.culled += added.culled;
    counts.strip_quads += added.strip_quads;
    counts.widest_twist = std::max(counts.widest_twist, added.widest_twist);
    counts.shadows += added.shadows;
    counts.meshes_built += added.meshes_built;
    counts.frames_placed += added.frames_placed;
    counts.page_uploads += added.page_uploads;
    counts.target_creations += added.target_creations;
    counts.blended_layers += added.blended_layers;
    counts.cleared_regions += added.cleared_regions;
    counts.shade_fallbacks += added.shade_fallbacks;
    body.full_mesh_models += ahead.body_counts.full_mesh_models;
    body.body_lod_models += ahead.body_counts.body_lod_models;
    body.distance_markers += ahead.body_counts.distance_markers;
    body.budget_markers += ahead.body_counts.budget_markers;
    body.full_mesh_vertices += ahead.body_counts.full_mesh_vertices;
    body.body_lod_vertices += ahead.body_counts.body_lod_vertices;
    body.shadow_vertices += ahead.body_counts.shadow_vertices;
}

/// Tells whether a model draw casts the game's shadow at its own place in the
/// list: with New unit shadows off every model does, and with it on one drawn
/// before the list's ground pass, a 3D feature lying on the ground.
///
/// @param inputs the frame's inputs, with its draws
/// @param entry one of their model draws
/// @return false where the frame's shadows or a draw of its own cast it
[[nodiscard]] bool shadow_in_place(const ModelFrameInputs& inputs, const WorldDraw& entry) {
    return (!inputs.new_unit_shadows || before_ground_pass(*inputs.draws, entry)) &&
           !inputs.draws->meshes[entry.index].shadow.placed;
}

class Emitter {
  public:

    Emitter(
        ModelStage::Impl& impl,
        gw::SpritePages& pages,
        gw::SpritePages& bright_pages,
        ModelStageCounts& counts,
        std::string& error,
        const ModelFrameInputs& inputs,
        const SceneView& view,
        card::Executor& executor,
        card::CardFrame& frame,
        PreparedModelDraw* prepared = nullptr,
        ModelDrawScratch* scratch = nullptr,
        ModelEmissionBuffers* emission = nullptr,
        EmittedAhead* ahead = nullptr
    )
        : impl_(impl), s_(scratch != nullptr ? *scratch : impl.scratch), prepared_(prepared),
          ahead_(ahead), emission_(emission != nullptr ? *emission : impl.emission),
          body_lod_counts_(ahead != nullptr ? ahead->body_counts : impl.body_lod_counts),
          pages_(pages), bright_pages_(bright_pages), counts_(counts), error_(error), in_(inputs),
          view_(view), executor_(executor), frame_(frame), scale_(pixels_per_map_pixel(view)),
          whole_scale_(std::floor(scale_) == scale_),
          texel_offset_(whole_scale_ ? texel_edge : texel_centre),
          corner_shift_(in_.policy.sampled_at_corner && scale_ == 1.0F ? pixel_centre : 0.0F),
          camera_x_(fixed_of_pixels(view.camera_x)), camera_z_(fixed_of_pixels(view.camera_y)) {
        // A drawing thread's emitter gathers one draw into its own scratch
        // and leaves the stage's own state alone.
        if (prepared_ == nullptr)
            emission_.clear();
        // A photo tile projects in the whole photo's map pixels, then
        // subtracts the tile's draw origin. A frame leaves both at zero.
        whole_photo_tile_ = view.strip_anchor_x != 0.0F || view.strip_anchor_y != 0.0F ||
                            view.tile_map_x != 0 || view.tile_map_y != 0;
        anchor_x_ = view.strip_anchor_x;
        anchor_y_ = view.strip_anchor_y;
        map_shift_x_ = view.tile_map_x;
        map_shift_y_ = view.tile_map_y;
        // The battlefield's target scales vertices by its factor. The shadow
        // target is made at factor one, so a vertex drawn there is settled
        // at one. A renderer that keeps fractions needs no settlement.
        truncates_ = view.truncate_geometry;
        view_factor_ = static_cast<float>(view.target_factor == 0 ? 1U : view.target_factor);
        // The battlefield's rectangle in the target, and where the frame's
        // pixel (0, 0) lands in it: the view's offset moves every vertex by
        // its negative at the zoom, as the sprite stage moves its own.
        pan_x_ = -static_cast<float>(view.offset.x) * view.zoom * view.scale;
        pan_y_ = -static_cast<float>(view.offset.y) * view.zoom * view.scale;
        origin_x_ = view.origin_x + pan_x_;
        origin_y_ = view.origin_y + pan_y_;
        scissor_.x = static_cast<int32_t>(std::lround(view.origin_x));
        scissor_.y = static_cast<int32_t>(std::lround(view.origin_y));
        scissor_.width =
            static_cast<int32_t>(std::lround(static_cast<double>(view.width) * view.scale));
        scissor_.height =
            static_cast<int32_t>(std::lround(static_cast<double>(view.height) * view.scale));
        if (inputs.draws != nullptr) {
            map_scissor_ = shown_map_scissor(
                view,
                view.origin_x,
                view.origin_y,
                inputs.draws->shown_map_width,
                inputs.draws->shown_map_height,
                scissor_
            );
            shadow_map_scissor_ = shown_map_scissor(
                view,
                0.0F,
                0.0F,
                inputs.draws->shown_map_width,
                inputs.draws->shown_map_height,
                {0, 0, scissor_.width, scissor_.height}
            );
        }
    }

    /// Keeps ordinary draw buffers and releases an unusually large draw's storage.
    ~Emitter() {
        if (prepared_ != nullptr || ahead_ != nullptr)
            return;
        emission_.trim();
        impl_.kept_plane_orders.trim_scratch();
    }

    /// Emits the frame's shadows and composes them.
    ///
    /// @param through_target set to whether the shadow target was used
    /// @param pool the drawing threads the models' shadows are emitted on;
    ///     null, or one thread, emits each at its place
    void shadows(bool& through_target, oa::platform::job_pool::Pool* pool = nullptr);

    /// Emits one draw of the list.
    ///
    /// @param entry the draw
    void emit(const oa::present::scene::Draw& entry);

    /// Returns the part of the battlefield over the map the view shows, which
    /// a draw that lies on the map keeps to.
    [[nodiscard]] const card::Rect& map_scissor() const noexcept { return map_scissor_; }

    /// Returns where a model's body lies on the battlefield.
    ///
    /// @param drawn the model
    /// @return its place, by whole map pixels
    [[nodiscard]] DrawPlace place_of(const MeshDraw& drawn) const noexcept {
        return {
            signed_high_word(wrap_sub(drawn.position.x, camera_x_)),
            signed_high_word(wrap_sub(drawn.position.z, camera_z_)) -
                (signed_high_word(drawn.position.y) >> 1),
            pan_x_,
            pan_y_
        };
    }

    /// Returns where the camera lies, as place_of counts from it.
    [[nodiscard]] DrawPlace camera_place() const noexcept {
        return {camera_x_, camera_z_, pan_x_, pan_y_};
    }

    /// Tells whether no row of a body lies above or below the battlefield,
    /// with room for what a row's cuts reach past it.
    ///
    /// @param place where the body lies
    /// @param top its topmost row from there, in map pixels
    /// @param bottom its lowest
    [[nodiscard]] bool rows_inside(const DrawPlace& place, int32_t top, int32_t bottom) const {
        constexpr double margin = 2.0;
        if (top > bottom)
            return false;
        const double scale = scale_;
        const double first = origin_y_ + (double{1.0} * place.y + top - margin) * scale;
        const double last = origin_y_ + (double{1.0} * place.y + bottom + margin) * scale;
        return first >= scissor_.y && last <= double{1.0} * scissor_.y + scissor_.height;
    }

    /// Returns target pixels to a map pixel.
    [[nodiscard]] float scale() const noexcept { return scale_; }

    /// Emits a model draw's body alone, without a shadow it casts in its place.
    ///
    /// @param drawn the draw
    void emit_body(const MeshDraw& drawn) { draw_model(drawn); }

    /// Emits a model's shadow as the game casts it (New unit shadows Off):
    /// the processor's silhouette as a frame on the texture pages, one quad
    /// at the shadows' own darkness, over what the list drew before it.
    ///
    /// @param drawn the model's draw
    void game_shadow_of_model(const MeshDraw& drawn);

    /// Admits current images for this view, then uploads each page once.
    void prepare_body_images();

    /// Finds, on the stage's own emitter, whether a draw of the list can be
    /// gathered on a drawing thread ahead of the emission, and with which
    /// mesh: a unit or feature model, drawn, carrying nothing, its mesh made
    /// now where it is not yet, with the distance bodies off.
    ///
    /// @param drawn the draw
    /// @param[out] prepared where the draw and its mesh are noted;
    ///     `gathered` is cleared
    /// @return true when a thread may gather it
    bool prepare_start(const MeshDraw& drawn, PreparedModelDraw& prepared);

    /// Gathers, on a drawing thread's emitter, the draw prepare_start
    /// noted, as draw_model would, into the prepared draw's scratch, with
    /// the counts the gathering adds.
    ///
    /// @param drawn the draw
    void gather_prepared(const MeshDraw& drawn);

    /// Tells whether a model of two pictures over one depth plane lies wholly
    /// outside the view, and is then left out. Other models are left out only
    /// once the frame's texture strips are spent (draw_model).
    ///
    /// @param drawn the draw
    /// @return true when nothing of it can show
    [[nodiscard]] bool layers_hidden(const MeshDraw& drawn) const noexcept {
        return drawn.layered && !body_visible(drawn, body_canvas(drawn));
    }

  private:

    /// The target and scissor of the battlefield's own batches.
    struct Canvas {
        card::TargetHandle target{};
        bool scissored{};
        card::Rect scissor{};
        float origin_x{};
        float origin_y{};
        float factor{1.0F}; ///< the target's samples along each axis of a pixel
    };

    /// Keeps any body whose current placed pieces can reach the canvas.
    ///
    /// Shadows are emitted separately; reflecting hulls retain their body
    /// geometry even when its direct projection lies outside the canvas.
    /// @param drawn the draw, with what it carries
    /// @param surface the body's target and scissor
    /// @return true for possible visibility or a context that cannot be bounded here
    [[nodiscard]] bool body_visible(const MeshDraw& drawn, const Canvas& surface) const noexcept;

    /// Returns the part of the battlefield a model's body is drawn into.
    ///
    /// @param drawn the draw
    /// @return the battlefield, cut off where the map ends for a feature
    [[nodiscard]] Canvas body_canvas(const MeshDraw& drawn) const noexcept {
        return drawn.on_map ? on_map(battlefield()) : battlefield();
    }

    /// Returns the battlefield as the bodies draw into it.
    [[nodiscard]] Canvas battlefield() const noexcept {
        return {view_.target, true, scissor_, origin_x_, origin_y_, view_factor_};
    }

    /// Returns the shadow target as the silhouettes draw into it: the
    /// battlefield's size at its own origin, panned as the battlefield is.
    [[nodiscard]] Canvas shadow_surface() const noexcept {
        return {impl_.shadow_target, false, {}, pan_x_, pan_y_};
    }

    /// Returns the battlefield, or the shadow target, which has no scissor
    /// of its own, as a feature's draws go into it: cut off where the map
    /// the view shows ends.
    ///
    /// @param surface the battlefield or the shadow target
    /// @return the surface, its scissor the part over the map
    [[nodiscard]] Canvas on_map(const Canvas& surface) const noexcept {
        Canvas narrowed = surface;
        narrowed.scissored = true;
        narrowed.scissor = surface.scissored ? map_scissor_ : shadow_map_scissor_;
        return narrowed;
    }

    /// Tells whether a feature's draws show anywhere: whether the map the
    /// view shows lies on the battlefield.
    ///
    /// @return false when the map lies wholly off it
    [[nodiscard]] bool map_shown() const noexcept {
        return map_scissor_.width > 0 && map_scissor_.height > 0;
    }

    // Pages and meshes.
    [[nodiscard]] uint64_t frame_number(const TextureName& name);
    [[nodiscard]] bool place_frame(
        gw::SpritePages& pages,
        std::vector<PageSlot>& slots,
        uint64_t frame_id,
        uint8_t colour_set,
        const oa::formats::gaf::RenderedFrame& rendered,
        PlacedFrame& out
    );
    /// Gives the page and rectangle of a frame the pages already hold on a
    /// page the card holds, for a draw emitted ahead, without counting a
    /// use; the draw's place finds it again (FoundFrameUse). Refuses the
    /// draw (EmittedAheadRefused) where either is not so.
    ///
    /// @param pages the pages
    /// @param slots their slots on the card
    /// @param frame_id the frame's number
    /// @param colour_set the colour set it is decoded through
    /// @param[out] out the frame's page and rectangle
    /// @return true
    [[nodiscard]] bool found_ahead(
        gw::SpritePages& pages,
        const std::vector<PageSlot>& slots,
        uint64_t frame_id,
        uint8_t colour_set,
        PlacedFrame& out
    );
    /// Gives the page and rectangle of a frame the pages hold.
    ///
    /// @param pages the pages
    /// @param slots their slots on the card
    /// @param result what the pages said of the frame
    /// @param[out] out the frame's page and rectangle
    /// @return false when the pages do not hold it or its page has no slot
    [[nodiscard]] bool placed_frame(
        gw::SpritePages& pages,
        std::vector<PageSlot>& slots,
        const gw::FrameResult& result,
        PlacedFrame& out
    );
    /// Places a polygon's texture as it is, or the pack's picture that
    /// covers it (Polygon::colours): its colours as stored, or doubled and
    /// held at white on the bright pages, through the display gamma.
    ///
    /// @param polygon the polygon, which has a texture or a pack's picture
    /// @param bright true for the bright pages
    /// @param[out] out the cached frame's page and rectangle
    /// @return false when the frame cannot be placed
    [[nodiscard]] bool place_texture(const Polygon& polygon, bool bright, PlacedFrame& out);
    /// Places a polygon's texture read through one row of its colour set's
    /// shade table, with the texture's own coverage.
    ///
    /// @param polygon the polygon, which has a texture
    /// @param row the shade row
    /// @param[out] out the cached frame's page and rectangle
    /// @return false when the frame cannot be placed
    [[nodiscard]] bool place_shaded_texture(const Polygon& polygon, uint8_t row, PlacedFrame& out);

    /// Remembers an atlas page that a neighbouring body polygon draws from.
    /// @param page the polygon's executor page
    void prefer_body_page(card::PageHandle page) noexcept;

    /// Places exact white on the preferred page without moving existing frames.
    /// @param[out] out the white plateau when space remains on that page
    /// @return true when a colour-only polygon can share the page
    [[nodiscard]] bool place_body_white(PlacedFrame& out);
    [[nodiscard]] bool ensure_solid_page();
    [[nodiscard]] const gw::ModelMesh* mesh_of(const MeshDraw& drawn);
    /// Returns the frame of its texture a textured primitive shows.
    ///
    /// @param mesh the model's mesh
    /// @param run the primitive
    /// @param prepared the primitive's object, for a stepped texture's frame
    /// @param first_frame whether stepped textures show their first frame
    /// @param wearer the owner's colours
    /// @param[out] colours where given, set to the pack's picture that
    ///     covers the primitive in colours of its own, when one does
    /// @return the frame, or null for a primitive that has none: a colour
    ///     primitive, one a pack's picture covers, or a frame that cannot
    ///     be read
    [[nodiscard]] const FacePicture* frame_of(
        const gw::ModelMesh& mesh,
        const gw::MeshPrimitive& run,
        const MeshObject& prepared,
        bool first_frame,
        card_scene::FaceWearer wearer,
        const ColourPicture** colours = nullptr
    ) const;

    /// Selects an original or reduced mesh from the current visible piece poses.
    /// @param drawn the unit's draw, with its pieces as they are posed
    /// @param mesh the original type mesh
    /// @return an immutable cached mesh, or the original on any uncertain state
    [[nodiscard]] const gw::ModelMesh& body_mesh(const MeshDraw& drawn, const gw::ModelMesh& mesh);
    /// Emits a current, complete cached image, or retains the geometry path unchanged.
    [[nodiscard]] bool body_image(const MeshDraw& drawn, const Canvas& surface);
    /// Uploads an image page before any packet may reference its current pixels.
    [[nodiscard]] bool body_image_page(uint32_t page);
    /// Returns bounded unique drawable references, or none to scan the original corners.
    [[nodiscard]] const BodySources* body_sources(const MeshDraw& drawn, const gw::ModelMesh& mesh);
    /// Builds one bounded type/quality variant with original material references.
    [[nodiscard]] const gw::ModelMesh&
    reduced_mesh(const MeshDraw& drawn, const gw::ModelMesh& mesh, uint8_t quality);
    /// Returns whether every active non-flat material can safely fill a coarse face.
    [[nodiscard]] bool body_materials(const MeshDraw& drawn, const gw::ModelMesh& mesh);

    // Placing polygons.
    [[nodiscard]] gw::PixelPoint
    place_vertex(const FixedVector3& v, const Placement& placement) const;

    /// Returns how the flat draw places a model's pieces from the camera.
    ///
    /// @param drawn the model
    /// @return the placement
    [[nodiscard]] Placement flat_placement(const MeshDraw& drawn) const noexcept;
    /// Tells whether the game leaves out a face of a model for the way its
    /// first three corners turn, and counts it.
    [[nodiscard]] bool turned_away(std::span<const Corner> corners);
    void add_piece_polygons(
        const MeshDraw& drawn,
        const gw::ModelMesh& mesh,
        const MeshPiece& state,
        const Placement& placement,
        bool first_frame,
        Shading shading,
        float alpha,
        int16_t texel_key
    );
    void add_unit_pieces(
        const MeshDraw& drawn,
        const gw::ModelMesh& mesh,
        const Placement& placement,
        bool cached_pieces,
        bool moving_pieces,
        bool first_frame,
        Shading shading,
        float alpha,
        int16_t texel_key
    );
    /// Colours a model being built by its bands and outlines it; a finished
    /// one is left as it is.
    void apply_nanoframe(size_t first_polygon, const MeshDraw& drawn, const Placement& placement);
    void
    apply_water_and_digger(size_t first_polygon, int32_t lift_threshold, bool own, bool digger);
    void mark_row_polygons();
    void cut_under_nearer(const PlaneCuts& cuts);
    void cut_under_clearing(size_t first_polygon, size_t end_polygon);
    /// Gathers a mesh the game draws as two pictures over one depth plane.
    void
    gather_layers(const MeshDraw& drawn, const gw::ModelMesh& mesh, const Placement& placement);
    /// Leaves out what of the unit's polygons lies at a height of the depth
    /// plane or below it, or reads it through the table under water, cutting
    /// the polygons that cross the line.
    void split_at_depth(int32_t threshold, bool leave_out);
    /// Turns a polygon's colours, and those of its cut pieces, to another look.
    void recolour(Polygon& polygon, Recolour look, uint8_t solid);
    /// Draws a gathered mesh a picture at a time, each laid down once.
    void blend_layers(const Canvas& surface, float share);

    /// Makes the target blend_layers draws a picture into, at the factor of
    /// the battlefield's own target, or at the largest halving of it the
    /// machine and the renderer allow: a refusal costs samples, never the
    /// model. One made for this size and factor is kept.
    ///
    /// @return false, with the error set, when none could be made
    bool ensure_layer_target();
    /// Finds the shade row of a face from the normal of its first corners.
    [[nodiscard]] int32_t face_row(
        const gw::ModelMesh& mesh,
        const gw::MeshPrimitive& run,
        std::span<const FixedVector3> points
    ) const;
    void pieces_of(const Polygon& polygon, std::vector<std::vector<CutPoint>>& pieces) const;
    void keep_pieces(Polygon& polygon, std::span<const std::vector<CutPoint>> pieces);
    void leave_out_holes(const Canvas& surface, const Polygon& polygon);
    [[nodiscard]] bool has_cut_holes(const Polygon& polygon) const;
    /// Gathers the faces of one free object: a projectile, a flying piece or a
    /// fragment.
    ///
    /// @param object the object
    /// @param faces its faces as they are drawn
    /// @param projected its vertices in frame pixels
    /// @param picture_of gives a textured face's picture
    /// @param team the team colour it is drawn in
    /// @param colour_set the set its colours are read in
    /// @param texel_key the texel its textures leave out, or every_texel
    /// @param world_points its vertices in the world, for the waterline
    void add_flat_object(
        const Object& object,
        const oa::present::scene::MeshObject& faces,
        std::span<const gw::PixelPoint> projected,
        const FacePicture* (*picture_of)(const MeshFace&, uint8_t),
        uint8_t team,
        uint8_t colour_set,
        int16_t texel_key,
        std::span<const FixedVector3> world_points = {}
    );

    // Emitting.
    /// Appends triangles to the frame, joining the last batch where it draws
    /// alike; `sampling` reads the page as given, else nearest at a
    /// whole-number scale and linear at any other.
    void append(
        const Canvas& surface,
        card::PageHandle page,
        card::Blend blend,
        std::span<const card::Vertex> vertices,
        std::span<const card::Index> indices,
        std::optional<card::Sampling> sampling = std::nullopt
    );
    /// Records appended indices, joining the preceding batch when its draw state agrees.
    void append_batch(
        const Canvas& surface,
        card::PageHandle page,
        card::Blend blend,
        card::Index first,
        uint32_t count,
        std::optional<card::Sampling> sampling = std::nullopt
    );
    void emit_polygons(const Canvas& surface, size_t first = 0, size_t end = SIZE_MAX);
    void emit_polygon(const Canvas& surface, const Polygon& polygon);
    /// Appends a dry face directly once the frame can no longer use texture strips.
    /// @return true when the face was emitted without intermediate geometry
    [[nodiscard]] bool append_dry_polygon(
        const Canvas& surface,
        const Polygon& polygon,
        const PlacedFrame& placed,
        std::span<const Corner> corners
    );
    /// Draws the finished face geometry vertices_ and indices_ hold, and over
    /// it the light of a pack's picture above the picture's own colours.
    void append_body(const Canvas& surface, const Polygon& polygon, card::PageHandle page);
    /// Splits the face geometry at sea level before shading its wet part.
    ///
    /// @param blend how it goes over what is under it
    /// @param over the geometry goes over the polygon's body: it takes none
    ///     of the light at the water's line, and the water mirrors it only
    ///     where it adds light
    void append_coat(
        const Canvas& surface,
        const Polygon& polygon,
        card::PageHandle page,
        card::Blend blend,
        bool over = false
    );
    /// Finds the shade rows a polygon whose texture reads them spans, from
    /// its corners, or a cut polygon's kept points.
    ///
    /// @param polygon the polygon
    /// @param[out] rows its bands' first and last row
    /// @return false where a corner's row is not one of the table's
    [[nodiscard]] bool
    shade_rows_of(const Polygon& polygon, renderer_model_shading::BandRows& rows);
    /// Places the frame of every shade row a polygon spans (row_frames_)
    /// before any of it is drawn, so that a polygon is drawn whole or not
    /// from its rows at all.
    ///
    /// @param polygon the polygon, its texture reading the rows
    /// @param rows its bands' rows
    /// @return false when a row's frame cannot be placed
    [[nodiscard]] bool place_rows(const Polygon& polygon, renderer_model_shading::BandRows rows);
    /// A corner's colour as the polygon is drawn: its own, or, for a polygon
    /// whose rows could not be drawn (shade_fallback_), with its row as a
    /// multiplier over the normal or the bright page, as before the rows.
    ///
    /// @param colour the corner's colour
    /// @param shade its row
    /// @return the colour
    [[nodiscard]] card::Colour
    corner_colour(const card::Colour& colour, float shade) const noexcept;
    /// Draws the triangles vertices_ and indices_ hold, their texture
    /// coordinates the frame's own (local_frame), cut into the bands of
    /// their shade rows, each from its row's frame (row_frames_).
    ///
    /// @param surface the canvas receiving the triangles
    /// @param polygon the face and its coverage rules
    /// @param backing draw the triangles whole beneath the bands first
    ///     (append_row_backing)
    void append_row_bands(const Canvas& surface, const Polygon& polygon, bool backing);
    /// Draws the triangles vertices_ holds whole, from the frame of the row
    /// of their corners' mean shade, beneath a polygon's bands: a raster gap
    /// where a band's cut on an edge shared with another polygon lands a
    /// rounding off the edge then shows the face, not what lies behind it.
    /// vertices_ is left on that frame's page.
    ///
    /// @param surface the canvas receiving the triangles
    /// @param polygon the face
    void append_row_backing(const Canvas& surface, const Polygon& polygon);
    /// Cuts the triangles vertices_ and indices_ hold along the lines of
    /// their corners' shade rows (vertex_shades_), leaving their colours,
    /// texture coordinates and page as they are: a colour polygon's edges
    /// then meet its textured neighbours' bands at the same points.
    void split_at_rows();
    void emit_cut_polygon(
        const Canvas& surface, const Polygon& polygon, const PlacedFrame& placed, bool banded
    );
    void emit_texture_rows(
        const Canvas& surface, const Polygon& polygon, const PlacedFrame& placed, bool banded
    );
    void mark_nearer_rows(
        const Polygon& polygon, int32_t top, const oa::present::drawing::PolygonBounds& bounds
    );
    void keep_in_pieces(const Canvas& surface, const Polygon& polygon);
    [[nodiscard]] card::Vertex body_vertex(
        const Canvas& surface,
        const Polygon& polygon,
        const PlacedFrame& placed,
        double x,
        double y,
        double u,
        double v,
        const card::Colour& colour
    ) const;
    void lift_under_water(const Canvas& surface, float gamma);
    [[nodiscard]] bool has_keyed_texels(const FacePicture& picture, int16_t key);
    [[nodiscard]] bool walk_strips(const Canvas& surface, std::span<const Corner> corners);
    void emit_outline(const Canvas& surface);
    void emit_silhouettes(const Canvas& surface, card::Blend blend, const card::Colour& shade);

    // The kinds.
    void draw_model(const MeshDraw& drawn);
    /// Gathers a model draw's polygons into the scratch, ordered and cut as
    /// the emission takes them: everything draw_model does but emit them.
    void gather_model(const MeshDraw& drawn, const gw::ModelMesh& mesh);
    /// Puts into the scratch what a drawing thread gathered for this draw,
    /// when it gathered the draw as this frame emits it, with its counts,
    /// and keeps an order it found.
    /// @return true when it did
    bool take_prepared(const MeshDraw& drawn, const gw::ModelMesh& mesh);
    /// Orders the scratch's polygons as their depth plane shows them and
    /// returns their cuts: through the kept orders, or, on a drawing
    /// thread, reading them and finding a missing order itself.
    /// @return the cuts, which the next call changes
    PlaneCuts depth_plane_cuts();
    void draw_projectile(const ProjectileDraw& shot);
    void draw_debris(const DebrisDraw& piece);
    void draw_fragment(const FragmentDraw& fragment);
    void shadow_of_model(
        const MeshDraw& drawn, const Canvas& surface, card::Blend blend, bool unfinished_pass
    );
    void shadow_of_projectile(const ProjectileDraw& shot, const Canvas& surface);

    /// Tells whether a model's shadow is taken out where its image lies, as an
    /// unfinished building's is in the shadow target.
    ///
    /// @param drawn the model
    /// @param blend how the silhouettes are laid
    [[nodiscard]] static bool shadow_cut(const MeshDraw& drawn, card::Blend blend) noexcept {
        return blend == card::Blend::none && drawn.shadow.shape == ShadowShape::leaning &&
               drawn.build.has_value();
    }

    /// Returns a model's height above the ground or water its shadow falls on.
    ///
    /// @param drawn the model
    /// @return the height in map pixels
    [[nodiscard]] float shadow_altitude(const MeshDraw& drawn) const noexcept {
        const int32_t receiver = std::max(drawn.shadow.ground, in_.draws->view.sea_level);
        return static_cast<float>(signed_high_word(drawn.position.y) - receiver);
    }

    /// Emits the frame's model shadows (ModelStage::Impl::shadow_jobs) on the
    /// drawing threads, each into batches of its own
    /// (ModelStage::Impl::shadows_ahead), from what the stage already holds
    /// alone, as emit_ahead emits the draws: a frame of fewer than
    /// least_prepared_draws shadows, one of distance bodies, a photo tile and
    /// one whose vertices' heights are wanted emit none. A shadow that needs
    /// what only the stage's own emission may change, an aircraft's soft one
    /// or the solid page not yet made, is left not ready, for its place.
    ///
    /// @param surface the battlefield or the shadow target
    /// @param blend how the silhouettes are laid on it
    /// @param pool the drawing threads
    /// @return true when the threads emitted the frame's shadows
    bool
    shadows_ahead(const Canvas& surface, card::Blend blend, oa::platform::job_pool::Pool* pool);
    /// Emits a wreck, a heap or another dry 3D feature as the picture the game
    /// makes of it. The game smooths that picture from one twice the size, so
    /// that faces of a pixel or two still show as pieces of the heap; drawn
    /// from its faces such a heap comes out as thin white lines.
    ///
    /// @param drawn the feature's draw
    /// @return false, with nothing emitted, for a model that is drawn from
    ///     its faces: a unit, a pack's model, one in the sea, one whose
    ///     picture is not up to date, or a target of more samples a pixel
    [[nodiscard]] bool scenery_image(const MeshDraw& drawn);
    /// Lays a picture the game made of a model on the battlefield.
    ///
    /// @param drawn the model's draw
    /// @param frame the picture
    /// @param map_left where its left edge lies, in map pixels from the camera
    /// @param map_top where its top edge lies
    /// @param alpha how much of it covers what is under it
    /// @return false when the pages have no room for it
    [[nodiscard]] bool lay_game_picture(
        const MeshDraw& drawn,
        const oa::formats::gaf::RenderedFrame& frame,
        int32_t map_left,
        int32_t map_top,
        float alpha
    );
    /// Emits a cached, padded silhouette at the shadows' own darkness and
    /// place, its edge softened a little more at altitude.
    bool aircraft_shadow(
        const MeshDraw& drawn, const Canvas& surface, int32_t x, int32_t y, float altitude
    );

    /// Returns the alpha the frame's shadows draw at: the alpha table's half
    /// mix at the game's own darkness, less as the list's shadow level falls.
    ///
    /// @return half_alpha times the shadow level's strength
    [[nodiscard]] float shadow_alpha() const noexcept {
        const uint32_t level =
            in_.draws != nullptr ? in_.draws->shadow_level : oa::present::scene::shadow_full_level;
        return half_alpha * oa::present::scene::shadow_level_strength(level);
    }

    /// Places a map pixel on the surface. A frame places it from the tile,
    /// which is the view. A photo tile places the whole photo's pixel, the
    /// map shift added before the conversion to float, then subtracts the
    /// tile's draw origin.
    [[nodiscard]] float place_x(float origin, double map_pixels) const noexcept {
        if (!whole_photo_tile_)
            return origin + static_cast<float>(map_pixels) * scale_;
        return origin +
               static_cast<float>(map_pixels + static_cast<double>(map_shift_x_)) * scale_ -
               anchor_x_;
    }

    /// Places a map pixel down the surface, as place_x places one across.
    [[nodiscard]] float place_y(float origin, double map_pixels) const noexcept {
        if (!whole_photo_tile_)
            return origin + static_cast<float>(map_pixels) * scale_;
        return origin +
               static_cast<float>(map_pixels + static_cast<double>(map_shift_y_)) * scale_ -
               anchor_y_;
    }

    /// The cached body's rectangle on the surface. A tile computes both
    /// ends in the whole photo before subtracting its draw origin, so adding
    /// the image's width or height keeps the whole photo's rounding.
    [[nodiscard]] std::array<float, 4>
    body_image_bounds(const MeshDraw& drawn, const Canvas& surface) const noexcept {
        const auto& image = drawn.image;
        const FixedVector3& at = drawn.position;
        const int64_t x = signed_high_word(wrap_sub(at.x, camera_x_)) - image.origin_x;
        const int64_t y = signed_high_word(wrap_sub(at.z, camera_z_)) -
                          (signed_high_word(at.y) >> 1) - image.origin_y;
        const float left = surface.origin_x +
                           static_cast<float>(x + (whole_photo_tile_ ? map_shift_x_ : 0)) * scale_;
        const float top = surface.origin_y +
                          static_cast<float>(y + (whole_photo_tile_ ? map_shift_y_ : 0)) * scale_;
        const float right = left + static_cast<float>(image.width) * scale_;
        const float bottom = top + static_cast<float>(image.height) * scale_;
        if (!whole_photo_tile_)
            return {left, top, right, bottom};
        return {left - anchor_x_, top - anchor_y_, right - anchor_x_, bottom - anchor_y_};
    }

    /// The map pixel a placed vertex came from, in the corner space the
    /// height plane was fitted in. A tile adds the draw origin back and
    /// takes off the map shift. A frame keeps the vertex's own division.
    [[nodiscard]] float map_x_of(float placed, float origin) const noexcept {
        if (!whole_photo_tile_)
            return (placed - origin) / scale_;
        return (placed + anchor_x_ - origin) / scale_ - static_cast<float>(map_shift_x_);
    }

    /// The map pixel down, as map_x_of reads one across.
    [[nodiscard]] float map_y_of(float placed, float origin) const noexcept {
        if (!whole_photo_tile_)
            return (placed - origin) / scale_;
        return (placed + anchor_y_ - origin) / scale_ - static_cast<float>(map_shift_y_);
    }

    ModelStage::Impl& impl_;
    /// The scratch the draw's polygons are gathered in: the stage's own, or
    /// a drawing thread's.
    ModelDrawScratch& s_;
    /// The draw a drawing thread gathers for; null on the stage's own emitter.
    PreparedModelDraw* prepared_{};
    /// The draw a drawing thread emits ahead (ModelStage::emit_ahead); null
    /// on the stage's own emitter.
    EmittedAhead* ahead_{};
    /// The buffers the draw's batches are made in: the stage's own, or a
    /// drawing thread's.
    ModelEmissionBuffers& emission_;
    /// The body counts the draw's geometry adds to: the stage's own, or
    /// those of the draw emitted ahead.
    BodyLodCounts& body_lod_counts_;

    /// Tells whether the frame is still within its budget for texture strips
    /// (most_strip_frame_vertices, most_strip_frame_indices). A draw emitted
    /// ahead as past the budget finds it spent from its first check.
    [[nodiscard]] bool strip_budget_left() const noexcept {
        return (ahead_ == nullptr || !ahead_->past_budget) && !impl_.budget_spent(frame_);
    }

    /// Hands the draw back to its place in the list's order, where the
    /// stage's own emission may change what a drawing thread may not.
    void refuse_ahead() const {
        if (ahead_ != nullptr)
            throw EmittedAheadRefused{};
    }

    gw::SpritePages& pages_;
    gw::SpritePages& bright_pages_;
    ModelStageCounts& counts_;
    std::string& error_;
    const ModelFrameInputs& in_;
    const SceneView& view_;
    card::Executor& executor_;
    card::CardFrame& frame_;
    float scale_{1.0F};
    bool whole_scale_{true};
    float texel_offset_{texel_edge}; ///< where a corner lies within its texel
    /// How far faces are moved, in map pixels, for the card's sample at a
    /// pixel's centre to be the game's at its corner.
    double corner_shift_{};
    card::Rect scissor_{};     ///< the battlefield in the target, every batch's scissor
    card::Rect map_scissor_{}; ///< the part of scissor_ over the map the view shows
    /// The part of the shadow target over the map the view shows.
    card::Rect shadow_map_scissor_{};
    float origin_x_{}; ///< where the frame's pixel (0, 0) lands in the target
    float origin_y_{};
    float pan_x_{}; ///< the view's offset in target pixels, on every vertex
    float pan_y_{};
    int32_t camera_x_{}; ///< the camera, 16.16
    int32_t camera_z_{};
    /// A photo tile: vertices are the whole photo's, minus the draw origin.
    bool whole_photo_tile_{false};
    float anchor_x_{}; ///< the tile's draw origin, in the vertices' pixels
    float anchor_y_{};
    int32_t map_shift_x_{}; ///< the tile's place in the whole photo, map pixels
    int32_t map_shift_y_{};
    /// The renderer truncates a vertex times the target's factor toward zero.
    bool truncates_{false};
    /// The battlefield target's factor. The shadow target is drawn at one.
    float view_factor_{1.0F};
    /// The current unit's coarse mesh, already qualified against physical water heights.
    const gw::ModelMesh* body_lod_mesh_{};
    bool preparing_body_images_{};

    /// A page of one of the page sets (page_set): the normal pages, the
    /// bright ones or the shade rows'.
    struct BodyPage {
        uint32_t index{};
        uint8_t set{};
        card::PageHandle handle{};
    };

    [[nodiscard]] gw::SpritePages& page_set(uint8_t set) noexcept {
        return set == 0 ? pages_ : set == 1 ? bright_pages_ : impl_.shade_pages;
    }

    [[nodiscard]] std::vector<PageSlot>& slot_set(uint8_t set) noexcept {
        return set == 0 ? impl_.slots : set == 1 ? impl_.bright_slots : impl_.shade_slots;
    }

    std::optional<BodyPage> body_page_;
    /// body_page_ is the page a draw emitted ahead is expected to enter on,
    /// and nothing has been drawn from it yet.
    bool entry_unread_{};
    PlacedFrame body_white_{};
    bool body_white_checked_{};
    /// The frames of the shade rows of the polygon being emitted (place_rows).
    std::array<PlacedFrame, renderer_model_shading::shade_rows> row_frames_{};
    /// The texture and variant row_frames_ hold frames of, and the rows
    /// they hold: the polygons of a draw that read one texture, as a lit
    /// piece's faces often do, place each row once.
    const FacePicture* row_frames_texture_{};
    int16_t row_frames_key_{every_texel};
    uint8_t row_frames_set_{};
    Recolour row_frames_look_{};
    uint8_t row_frames_solid_{};
    uint32_t row_frames_held_{};
    /// The polygon being emitted reads shade rows it could not be cut into:
    /// it is drawn with them as a multiplier (corner_colour), from the bright
    /// page where its brightest corner is a bright row.
    bool shade_fallback_{};
    bool fallback_bright_{};
    std::vector<card::Vertex>& vertices_{emission_.vertices};
    std::vector<float>& vertex_shades_{emission_.vertex_shades};
    std::vector<ShadedVertex>& shaded_vertices_{emission_.shaded_vertices};
    std::vector<card::Index>& shaded_indices_{emission_.shaded_indices};
    std::vector<card::Index>& indices_{emission_.indices};
    std::vector<card::Vertex>& wet_vertices_{emission_.wet_vertices};
    std::vector<card::Index>& wet_indices_{emission_.wet_indices};
    /// A textured quad's strips, built beside its corners and triangles.
    std::vector<card::Vertex>& strip_vertices_{emission_.strip_vertices};
    std::vector<float>& strip_shades_{emission_.strip_shades};
    std::vector<card::Index>& strip_indices_{emission_.strip_indices};
    /// A polygon's shade bands before they are drawn, page by page.
    std::vector<card::Vertex>& band_corners_{emission_.band_corners};
    std::vector<BandSpan>& band_spans_{emission_.band_spans};
    std::vector<uint64_t>& band_shared_{emission_.band_shared};
    std::vector<ShadedVertex>& band_scratch_{emission_.band_scratch};
    /// A polygon's triangles with its holes left out, and the scratch the
    /// cutting works in (leave_out_holes).
    std::vector<card::Vertex>& hole_vertices_{emission_.hole_vertices};
    std::vector<card::Index>& hole_indices_{emission_.hole_indices};
    std::vector<card::Vertex>& hole_points_{emission_.hole_points};
    std::vector<uint32_t>& hole_ends_{emission_.hole_ends};
    std::vector<card::Vertex>& hole_next_points_{emission_.hole_next_points};
    std::vector<uint32_t>& hole_next_ends_{emission_.hole_next_ends};
    std::vector<card::Vertex>& hole_rest_{emission_.hole_rest};
    std::vector<card::Vertex>& hole_inner_{emission_.hole_inner};
    std::vector<double>& hole_sides_{emission_.hole_sides};
    std::vector<HoleEdge>& hole_edges_{emission_.hole_edges};
    std::vector<HoleBox>& hole_boxes_{emission_.hole_boxes};
};

uint64_t Emitter::frame_number(const TextureName& name) {
    const auto found = impl_.numbers.find(name);
    if (found != impl_.numbers.end())
        return found->second;
    refuse_ahead();
    const uint64_t number = impl_.next_number++;
    impl_.numbers.emplace(name, number);
    return number;
}

bool Emitter::place_frame(
    gw::SpritePages& pages,
    std::vector<PageSlot>& slots,
    uint64_t frame_id,
    uint8_t colour_set,
    const oa::formats::gaf::RenderedFrame& rendered,
    PlacedFrame& out
) {
    if (ahead_ != nullptr)
        return found_ahead(pages, slots, frame_id, colour_set, out);
    gw::FrameResult result = pages.find(frame_id, gw::DrawMode::opaque, colour_set);
    if (result.status == gw::FrameStatus::not_held) {
        result = pages.frame(frame_id, gw::DrawMode::opaque, rendered, colour_set);
        if (result.status == gw::FrameStatus::ok)
            ++counts_.frames_placed;
    }
    return placed_frame(pages, slots, result, out);
}

bool Emitter::found_ahead(
    gw::SpritePages& pages,
    const std::vector<PageSlot>& slots,
    uint64_t frame_id,
    uint8_t colour_set,
    PlacedFrame& out
) {
    const gw::FrameResult result = pages.peek(frame_id, gw::DrawMode::opaque, colour_set);
    if (result.status != gw::FrameStatus::ok)
        throw EmittedAheadRefused{};
    const auto all = pages.pages();
    const uint32_t page = result.record.page;
    if (page >= all.size() || page >= slots.size() || slots[page].handle == card::PageHandle{} ||
        slots[page].size != all[page].size || !executor_.page_alive(slots[page].handle))
        throw EmittedAheadRefused{};
    out = {slots[page].handle, slots[page].size, result.record.rect};
    const uint8_t set = &pages == &pages_ ? 0 : &pages == &bright_pages_ ? 1 : 2;
    ahead_->found.push_back(
        {set,
         frame_id,
         colour_set,
         result.record,
         slots[page].handle,
         slots[page].size,
         pages.entry_of(frame_id, gw::DrawMode::opaque, colour_set)}
    );
    return true;
}

bool Emitter::placed_frame(
    gw::SpritePages& pages,
    std::vector<PageSlot>& slots,
    const gw::FrameResult& result,
    PlacedFrame& out
) {
    if (result.status != gw::FrameStatus::ok)
        return false;
    if (!ensure_page_slot(executor_, pages, slots, result.record.page, counts_, error_))
        return false;
    const PageSlot& slot = slots[result.record.page];
    out = {slot.handle, slot.size, result.record.rect};
    return true;
}

bool Emitter::place_texture(const Polygon& polygon, bool bright, PlacedFrame& out) {
    auto& pages = bright ? bright_pages_ : pages_;
    if (polygon.colours != nullptr) {
        // A pack's picture has one frame on each page in its own colours,
        // and one under the water of a game with a table for it, which it is
        // read through in the game's indices. Its cut-out is the picture's own.
        const ColourPicture& colours = *polygon.colours;
        if (polygon.recolour == Recolour::blue) {
            if (colours.texels == nullptr || colours.width <= 0 || colours.height <= 0)
                return false;
            const uint64_t under = frame_number({&colours, every_texel}) * variants + blue_variants;
            if (!pages.holds(under, gw::DrawMode::opaque, polygon.colour_set)) {
                refuse_ahead();
                const StageColours& set = impl_.colours_of(polygon.colour_set);
                index_colours(colours, set.palette, in_.policy, impl_.rendered);
                recolour_texture(polygon, set, impl_.rendered);
            }
            return place_frame(
                pages,
                bright ? impl_.bright_slots : impl_.slots,
                under,
                polygon.colour_set,
                impl_.rendered,
                out
            );
        }
        const uint64_t frame_id = frame_number({&colours, every_texel}) * variants;
        if (ahead_ != nullptr)
            return found_ahead(
                pages, bright ? impl_.bright_slots : impl_.slots, frame_id, polygon.colour_set, out
            );
        gw::FrameResult result = pages.find(frame_id, gw::DrawMode::opaque, polygon.colour_set);
        if (result.status == gw::FrameStatus::not_held) {
            result = pages.colour_frame(
                frame_id, colours, bright ? bright_page_gain : 1, polygon.colour_set
            );
            if (result.status == gw::FrameStatus::ok)
                ++counts_.frames_placed;
        }
        return placed_frame(pages, bright ? impl_.bright_slots : impl_.slots, result, out);
    }
    const FacePicture& picture = *polygon.texture;
    if (picture.indices == nullptr || picture.width == 0 || picture.height == 0)
        return false;
    const uint64_t frame_id =
        frame_number({&picture, polygon.texel_key}) * variants + look_variant(polygon);
    if (!pages.holds(frame_id, gw::DrawMode::opaque, polygon.colour_set)) {
        refuse_ahead();
        render_texture(picture, polygon.texel_key, impl_.rendered);
        recolour_texture(polygon, impl_.colours_of(polygon.colour_set), impl_.rendered);
    }
    return place_frame(
        pages,
        bright ? impl_.bright_slots : impl_.slots,
        frame_id,
        polygon.colour_set,
        impl_.rendered,
        out
    );
}

bool Emitter::place_shaded_texture(const Polygon& polygon, uint8_t row, PlacedFrame& out) {
    const FacePicture& picture = *polygon.texture;
    const uint64_t frame_id = frame_number({&picture, polygon.texel_key}) * variants +
                              look_variant(polygon) +
                              (polygon.recolour == Recolour::solid ? 0 : first_shade_variant + row);
    auto& pages = impl_.shade_pages;
    if (!pages.holds(frame_id, gw::DrawMode::opaque, polygon.colour_set)) {
        refuse_ahead();
        render_texture(picture, polygon.texel_key, impl_.rendered);
        const StageColours& colours = impl_.colours_of(polygon.colour_set);
        const auto offset = static_cast<size_t>(row) * OA_PALETTE_COLORS;
        for (size_t at = 0; at < impl_.rendered.pixels.size(); ++at) {
            uint8_t& index = impl_.rendered.pixels[at];
            index = colours.shade[offset + index];
            if (polygon.image_keyed && index == in_.policy.image_key)
                impl_.rendered.coverage[at] = 0;
        }
        recolour_texture(polygon, colours, impl_.rendered);
    }
    return place_frame(pages, impl_.shade_slots, frame_id, polygon.colour_set, impl_.rendered, out);
}

bool Emitter::shade_rows_of(const Polygon& polygon, renderer_model_shading::BandRows& rows) {
    float low = static_cast<float>(renderer_model_shading::shade_rows - 1);
    float high = 0;
    bool valid = true;
    const auto take = [&](float shade) {
        valid = valid && renderer_model_shading::valid_shade_row(shade);
        low = std::min(low, shade);
        high = std::max(high, shade);
    };
    if (polygon.cut) {
        const uint32_t end_piece = std::min(
            polygon.first_piece + polygon.piece_count, static_cast<uint32_t>(s_.cut_pieces.size())
        );
        for (uint32_t p = polygon.first_piece; p < end_piece; ++p) {
            const CutPiece& piece = s_.cut_pieces[p];
            for (uint32_t k = 0; k < piece.point_count; ++k)
                take(s_.cut_points[piece.first_point + k].shade);
        }
    } else {
        for (uint32_t k = 0; k < polygon.corner_count; ++k)
            take(s_.corners[polygon.first_corner + k].shade);
    }
    if (!valid || low > high)
        return false;
    rows = renderer_model_shading::band_rows(low, high);
    return true;
}

bool Emitter::place_rows(const Polygon& polygon, renderer_model_shading::BandRows rows) {
    if (polygon.texture != row_frames_texture_ || polygon.texel_key != row_frames_key_ ||
        polygon.colour_set != row_frames_set_ || polygon.recolour != row_frames_look_ ||
        polygon.solid != row_frames_solid_) {
        row_frames_texture_ = polygon.texture;
        row_frames_key_ = polygon.texel_key;
        row_frames_set_ = polygon.colour_set;
        row_frames_look_ = polygon.recolour;
        row_frames_solid_ = polygon.solid;
        row_frames_held_ = 0;
    }
    for (unsigned row = rows.first; row <= rows.last; ++row) {
        const uint32_t bit = uint32_t{1} << row;
        if ((row_frames_held_ & bit) != 0)
            continue;
        if (!place_shaded_texture(polygon, static_cast<uint8_t>(row), row_frames_[row]))
            return false;
        row_frames_held_ |= bit;
    }
    return true;
}

card::Colour Emitter::corner_colour(const card::Colour& colour, float shade) const noexcept {
    if (!shade_fallback_)
        return colour;
    // The row's multiplier, which the normal page clamps at 1 and the bright
    // page halves.
    const float multiplier = std::isfinite(shade) ? std::max(0.0F, shade) * shade_row_scale : 1.0F;
    const float level = std::min(1.0F, fallback_bright_ ? multiplier * half_colour : multiplier);
    return {colour.red * level, colour.green * level, colour.blue * level, colour.alpha};
}

void Emitter::prefer_body_page(card::PageHandle page) noexcept {
    for (uint8_t set = 0; set < 3; ++set) {
        const auto& slots = slot_set(set);
        for (uint32_t at = 0; at < slots.size(); ++at)
            if (slots[at].handle == page && page != card::PageHandle{}) {
                entry_unread_ = false;
                if (!body_page_ || body_page_->handle != page) {
                    body_white_ = {};
                    body_white_checked_ = false;
                }
                body_page_ = BodyPage{at, set, page};
                return;
            }
    }
}

bool Emitter::place_body_white(PlacedFrame& out) {
    if (entry_unread_) {
        entry_unread_ = false;
        ahead_->entry_pages.push_back(body_page_ ? body_page_->handle : card::PageHandle{});
    }
    if (!body_page_)
        return false;
    if (body_white_checked_) {
        out = body_white_;
        return out.page != card::PageHandle{};
    }
    body_white_checked_ = true;
    auto& pages = page_set(body_page_->set);
    auto& slots = slot_set(body_page_->set);
    if (ahead_ != nullptr) {
        // Only a white cell the page already holds, as found there.
        const uint64_t white = white_frame_number_mark + body_page_->index;
        const gw::FrameResult held = pages.peek(white, gw::DrawMode::opaque, 0);
        if (held.status != gw::FrameStatus::ok || held.record.page != body_page_->index)
            refuse_ahead();
        (void)found_ahead(pages, slots, white, 0, out);
        body_white_ = out;
        return true;
    }
    const auto result =
        pages.white_frame(white_frame_number_mark + body_page_->index, body_page_->index);
    if (result.status != gw::FrameStatus::ok ||
        !ensure_page_slot(executor_, pages, slots, result.record.page, counts_, error_))
        return false;
    const auto& slot = slots[result.record.page];
    out = {slot.handle, slot.size, result.record.rect};
    body_white_ = out;
    return true;
}

bool Emitter::ensure_solid_page() {
    if (impl_.solid_page != card::PageHandle{} && executor_.page_alive(impl_.solid_page))
        return true;
    refuse_ahead();
    impl_.solid_page = executor_.create_page({solid_page_edge, solid_page_edge, 1});
    if (impl_.solid_page == card::PageHandle{}) {
        error_ = "model stage: cannot make the solid page: " + executor_.error();
        return false;
    }
    std::array<uint8_t, solid_page_edge * solid_page_edge * card::texel_bytes> white{};
    white.fill(255);
    if (!executor_.update_page(
            impl_.solid_page, 0, nullptr, white.data(), solid_page_edge * card::texel_bytes
        )) {
        error_ = "model stage: cannot upload the solid page: " + executor_.error();
        executor_.destroy_page(impl_.solid_page);
        impl_.solid_page = {};
        return false;
    }
    return true;
}

const gw::ModelMesh* Emitter::mesh_of(const MeshDraw& drawn) {
    if (drawn.model == nullptr)
        return nullptr;
    const Model& source = *drawn.model->model;
    if (ahead_ != nullptr || prepared_ != nullptr) {
        const auto known = impl_.meshes.find(&source);
        if (known == impl_.meshes.end() || known->second.owner.lock().get() != &source)
            throw EmittedAheadRefused{};
        return known->second.refused ? nullptr : &known->second.mesh;
    }
    const auto [place, added] = impl_.meshes.try_emplace(&source);
    MeshEntry& entry = place->second;
    const auto held = entry.owner.lock();
    if (held == nullptr || held.get() != &source) {
        // Another model's mesh stood here, which draws may have been kept of.
        if (!added)
            ++impl_.kept_epoch;
        for (const auto& body : entry.body_meshes)
            impl_.body_mesh_bytes -= std::min(impl_.body_mesh_bytes, body.bytes);
        entry.body_meshes = {};
        impl_.body_source_bytes -= std::min(impl_.body_source_bytes, entry.body_sources.bytes);
        entry.body_sources = {};
        entry.owner = drawn.model->owner;
        entry.refused = false;
        // The stage reads a flat face's colour from its draw's set, so the
        // mesh's own colours are left black.
        const gw::MeshBuildError error =
            gw::build_model_mesh(source, *drawn.model, Palette{}, 1.0F, entry.mesh, in_.policy);
        if (error.message != nullptr) {
            entry.refused = true;
            entry.mesh = {};
        } else {
            ++counts_.meshes_built;
        }
    }
    return entry.refused ? nullptr : &entry.mesh;
}

/// The two coarse tiers bound type-cache storage and distance transitions.
constexpr size_t maximum_body_mesh_bytes = size_t{32} * 1024 * 1024;
/// Bounds references have a separate limit so their admission never displaces body geometry.
constexpr size_t maximum_body_source_bytes = size_t{4} * 1024 * 1024;
constexpr size_t maximum_body_pieces = 256;
constexpr size_t maximum_body_primitives = 4096;
constexpr size_t maximum_body_corners = 65536;
constexpr double body_distance_hysteresis = 0.025;
constexpr float least_body_pixels = 6.0F;
constexpr float medium_body_pixels = 12.0F;
constexpr float full_body_pixels = 20.0F;

/// Returns a conservative count of storage retained by a distance mesh.
/// @param mesh the cached mesh
/// @return its vector capacities, texture names and cache record, in bytes
[[nodiscard]] size_t body_mesh_storage(const gw::ModelMesh& mesh) noexcept {
    size_t bytes = sizeof(BodyMesh) + mesh.vertices.capacity() * sizeof(gw::MeshVertex) +
                   mesh.source_vertex.capacity() * sizeof(uint16_t) +
                   mesh.indices.capacity() * sizeof(uint32_t) +
                   mesh.primitives.capacity() * sizeof(gw::MeshPrimitive) +
                   mesh.pieces.capacity() * sizeof(gw::MeshPiece) +
                   mesh.textures.capacity() * sizeof(gw::MeshTexture);
    for (const auto& texture : mesh.textures)
        bytes += texture.name.capacity();
    return bytes;
}

const BodySources* Emitter::body_sources(const MeshDraw& drawn, const gw::ModelMesh& mesh) {
    auto& cached = impl_.meshes.at(drawn.model->model).body_sources;
    if (cached.attempted)
        return cached.retained ? &cached : nullptr;
    cached.attempted = true;
    if (mesh.pieces.size() > maximum_body_pieces ||
        mesh.source_vertex.size() > maximum_body_corners)
        return nullptr;
    BodySources sources;
    sources.pieces.resize(mesh.pieces.size());
    for (size_t object = 0; object < mesh.pieces.size(); ++object) {
        const auto& piece = mesh.pieces[object];
        if (piece.first_vertex > mesh.source_vertex.size() ||
            piece.vertex_count > mesh.source_vertex.size() - piece.first_vertex)
            return nullptr;
        auto& kept = sources.pieces[object];
        const auto first = mesh.source_vertex.begin() + piece.first_vertex;
        kept.assign(first, first + piece.vertex_count);
        std::sort(kept.begin(), kept.end());
        kept.erase(std::unique(kept.begin(), kept.end()), kept.end());
    }
    size_t bytes = sizeof(BodySources) + sources.pieces.capacity() * sizeof(std::vector<uint16_t>);
    for (const auto& piece : sources.pieces)
        bytes += piece.capacity() * sizeof(uint16_t);
    if (bytes >
        maximum_body_source_bytes - std::min(maximum_body_source_bytes, impl_.body_source_bytes))
        return nullptr;
    sources.bytes = bytes;
    sources.attempted = true;
    sources.retained = true;
    cached = std::move(sources);
    impl_.body_source_bytes += bytes;
    return &cached;
}

bool Emitter::body_materials(const MeshDraw& drawn, const gw::ModelMesh& mesh) {
    const bool image = has_picture(drawn);
    const bool depth = has_deep_picture(drawn);
    for (const auto& state : oa::present::scene::pieces_of(*in_.draws, drawn)) {
        if ((state.flags & piece_visible) == 0)
            continue;
        if (state.object >= mesh.pieces.size() || state.object >= drawn.model->objects.size())
            return false;
        const auto& piece = mesh.pieces[state.object];
        const auto& prepared = drawn.model->objects[state.object];
        const bool cached = (state.flags & piece_cached) != 0;
        const bool flat = !image || (!depth && !cached);
        const bool first = image && cached ? true : depth ? false : drawn.still;
        for (uint32_t at = piece.first_primitive;
             at < piece.first_primitive + piece.primitive_count;
             ++at) {
            if (at >= mesh.primitives.size())
                return false;
            const auto& primitive = mesh.primitives[at];
            if ((primitive.flags & gw::primitive_flag_textured) != 0) {
                const auto* texture =
                    frame_of(mesh, primitive, prepared, first, {drawn.colour_set, drawn.team});
                if (texture == nullptr ||
                    (!flat && has_keyed_texels(*texture, in_.policy.texture_key)))
                    return false;
            } else if (!flat && primitive.palette_index == in_.policy.image_key) {
                return false;
            }
        }
    }
    return true;
}

/// Maps a hull support point through its representative face's rest-space texture basis.
/// @param object the immutable source piece
/// @param mesh the original material mesh
/// @param primitive the original representative face
/// @param source the hull's source vertex
/// @return bounded texture coordinates, or none for an unusable basis
[[nodiscard]] std::optional<std::array<float, 2>> body_corner_uv(
    const Object& object,
    const gw::ModelMesh& mesh,
    const gw::MeshPrimitive& primitive,
    uint16_t source
) {
    for (uint32_t at = 0; at < primitive.corner_count; ++at)
        if (mesh.source_vertex[primitive.first_vertex + at] == source) {
            const auto& corner = mesh.vertices[primitive.first_vertex + at];
            return std::array{corner.u, corner.v};
        }
    if ((primitive.flags & gw::primitive_flag_textured) == 0)
        return std::array{0.0F, 0.0F};
    if (primitive.corner_count != 4 || source >= object.vertices.size())
        return std::nullopt;
    const auto point = [&](uint16_t index) {
        const auto& vertex = object.vertices[index];
        return std::array{double(vertex.x), double(vertex.y), double(vertex.z)};
    };
    const auto first = point(mesh.source_vertex[primitive.first_vertex]);
    const auto second = point(mesh.source_vertex[primitive.first_vertex + 1]);
    const auto fourth = point(mesh.source_vertex[primitive.first_vertex + 3]);
    const auto placed = point(source);
    std::array<double, 3> across{}, down{}, offset{};
    double aa{}, ab{}, bb{}, oa{}, ob{};
    for (size_t axis = 0; axis < across.size(); ++axis) {
        across[axis] = second[axis] - first[axis];
        down[axis] = fourth[axis] - first[axis];
        offset[axis] = placed[axis] - first[axis];
        aa += across[axis] * across[axis];
        ab += across[axis] * down[axis];
        bb += down[axis] * down[axis];
        oa += offset[axis] * across[axis];
        ob += offset[axis] * down[axis];
    }
    const double determinant = aa * bb - ab * ab;
    if (!(determinant > 0) || !std::isfinite(determinant))
        return std::nullopt;
    const double u = (oa * bb - ob * ab) / determinant;
    const double v = (ob * aa - oa * ab) / determinant;
    if (!std::isfinite(u) || !std::isfinite(v))
        return std::nullopt;
    return std::array{
        static_cast<float>(std::clamp(u, 0.0, 1.0)), static_cast<float>(std::clamp(v, 0.0, 1.0))
    };
}

const gw::ModelMesh&
Emitter::reduced_mesh(const MeshDraw& drawn, const gw::ModelMesh& mesh, uint8_t quality) {
    auto& entry = impl_.meshes.at(drawn.model->model);
    auto& cached = entry.body_meshes[quality - 1];
    if (cached.attempted)
        return cached.reduced ? cached.mesh : mesh;
    cached.attempted = true;
    const auto& source = *drawn.model->model;
    if (source.objects.size() > maximum_body_pieces ||
        mesh.primitives.size() > maximum_body_primitives ||
        mesh.vertices.size() > maximum_body_corners)
        return mesh;
    gw::ModelMesh reduced;
    reduced.textures = mesh.textures;
    reduced.pieces = mesh.pieces;
    bool changed = false;
    for (size_t object = 0; object < mesh.pieces.size(); ++object) {
        if (object >= source.objects.size())
            return mesh;
        const auto& original = mesh.pieces[object];
        auto& piece = reduced.pieces[object];
        piece.first_vertex = static_cast<uint32_t>(reduced.vertices.size());
        piece.first_primitive = static_cast<uint32_t>(reduced.primitives.size());
        std::vector<uint32_t> primitives;
        for (uint32_t at = original.first_primitive;
             at < original.first_primitive + original.primitive_count;
             ++at) {
            if (at >= mesh.primitives.size())
                return mesh;
            primitives.push_back(mesh.primitives[at].source_index);
        }
        const auto hull = body_lod::make_piece(
            source.objects[object],
            primitives,
            quality == 1 ? body_lod::Quality::low : body_lod::Quality::medium
        );
        if (!hull.valid)
            return mesh;
        const auto append_original = [&](uint32_t at) {
            const auto& old = mesh.primitives[at];
            auto run = old;
            run.first_vertex = static_cast<uint32_t>(reduced.vertices.size());
            run.first_index = static_cast<uint32_t>(reduced.indices.size());
            for (uint32_t corner = 0; corner < old.corner_count; ++corner) {
                reduced.vertices.push_back(mesh.vertices[old.first_vertex + corner]);
                reduced.source_vertex.push_back(mesh.source_vertex[old.first_vertex + corner]);
            }
            for (uint32_t index = 0; index < old.index_count; ++index)
                reduced.indices.push_back(
                    run.first_vertex + mesh.indices[old.first_index + index] - old.first_vertex
                );
            reduced.primitives.push_back(run);
        };
        if (!hull.reduced) {
            for (uint32_t at = original.first_primitive;
                 at < original.first_primitive + original.primitive_count;
                 ++at)
                append_original(at);
        } else {
            changed = true;
            for (const auto& triangle : hull.triangles) {
                const auto found = std::find_if(
                    mesh.primitives.begin() + original.first_primitive,
                    mesh.primitives.begin() + original.first_primitive + original.primitive_count,
                    [&](const gw::MeshPrimitive& primitive) {
                        return primitive.source_index == triangle.primitive;
                    }
                );
                if (found == mesh.primitives.begin() + original.first_primitive +
                                 original.primitive_count ||
                    found->corner_count < 3)
                    return mesh;
                auto run = *found;
                run.first_vertex = static_cast<uint32_t>(reduced.vertices.size());
                run.first_index = static_cast<uint32_t>(reduced.indices.size());
                run.corner_count = 3;
                run.index_count = 3;
                for (uint32_t corner = 0; corner < 3; ++corner) {
                    auto vertex = mesh.vertices[found->first_vertex + corner];
                    const auto source_vertex = triangle.vertices[corner];
                    if (source_vertex >= source.objects[object].vertices.size())
                        return mesh;
                    const auto uv =
                        body_corner_uv(source.objects[object], mesh, *found, source_vertex);
                    if (!uv)
                        return mesh;
                    vertex.u = (*uv)[0];
                    vertex.v = (*uv)[1];
                    const auto& position = source.objects[object].vertices[source_vertex];
                    vertex.x = -static_cast<float>(position.x) / gw::fixed_units_per_world_unit;
                    vertex.y = position.y / gw::fixed_units_per_world_unit;
                    vertex.z = -static_cast<float>(position.z) / gw::fixed_units_per_world_unit;
                    reduced.vertices.push_back(vertex);
                    reduced.source_vertex.push_back(source_vertex);
                    reduced.indices.push_back(run.first_vertex + corner);
                }
                reduced.primitives.push_back(run);
            }
        }
        piece.vertex_count = static_cast<uint32_t>(reduced.vertices.size()) - piece.first_vertex;
        piece.primitive_count =
            static_cast<uint32_t>(reduced.primitives.size()) - piece.first_primitive;
    }
    const auto bytes = body_mesh_storage(reduced);
    if (!changed ||
        bytes > maximum_body_mesh_bytes - std::min(maximum_body_mesh_bytes, impl_.body_mesh_bytes))
        return mesh;
    cached.mesh = std::move(reduced);
    cached.bytes = bytes;
    cached.reduced = true;
    impl_.body_mesh_bytes += bytes;
    return cached.mesh;
}

const gw::ModelMesh& Emitter::body_mesh(const MeshDraw& drawn, const gw::ModelMesh& mesh) try {
    if (!impl_.body_lod_enabled || !stands_for_body(in_, drawn) || !std::isfinite(view_.zoom) ||
        !(view_.zoom > 0))
        return mesh;
    refuse_ahead();
    if (impl_.body_choices.empty())
        impl_.body_choices.resize(body_choice_count);
    auto& choice = impl_.body_choices[drawn.id];
    bool reuse_choice = !preparing_body_images_;
    if (reuse_choice && impl_.body_image_batch &&
        impl_.body_image_batch->frame == impl_.body_frame) {
        const auto& batch = *impl_.body_image_batch;
        reuse_choice = choice.prepared_serial == batch.serial &&
                       batch.key == body_image_batch_key(in_, view_, impl_.colour_revision);
    }
    if (reuse_choice && choice.frame == impl_.body_frame && choice.draw == &drawn &&
        choice.pose == drawn.pose && choice.zoom == view_.zoom &&
        choice.pose_revision == drawn.pose_revision && choice.height == drawn.position.y)
        return choice.quality == 0 ? mesh : reduced_mesh(drawn, mesh, choice.quality);
    const auto previous = choice.pose == drawn.pose ? choice.quality : uint8_t{};
    choice = {&drawn, drawn.pose, impl_.body_frame, view_.zoom, 0};
    choice.pose_revision = drawn.pose_revision;
    choice.height = drawn.position.y;
    choice.prepared_serial = impl_.body_image_batch ? impl_.body_image_batch->serial : 0;
    int32_t left = std::numeric_limits<int32_t>::max(), top = left;
    int32_t right = std::numeric_limits<int32_t>::min(), bottom = right;
    bool any = false;
    const auto* sources = body_sources(drawn, mesh);
    for (const auto& piece : oa::present::scene::pieces_of(*in_.draws, drawn)) {
        if ((piece.flags & piece_visible) == 0)
            continue;
        if (piece.object >= mesh.pieces.size())
            return mesh;
        const auto& run = mesh.pieces[piece.object];
        if (run.first_vertex > mesh.source_vertex.size() ||
            run.vertex_count > mesh.source_vertex.size() - run.first_vertex)
            return mesh;
        const auto references = sources != nullptr
                                    ? std::span<const uint16_t>(sources->pieces[piece.object])
                                    : std::span<const uint16_t>(mesh.source_vertex)
                                          .subspan(run.first_vertex, run.vertex_count);
        for (const auto source : references) {
            if (source >= piece.points.size())
                return mesh;
            const auto& point = piece.points[source];
            // Shimmer is enabled for the whole map, but only geometry reaching
            // below its waterline needs the original face intersections.
            if (in_.water_shimmer > 0 &&
                point.y / 65536.0F + drawn.position.y / 65536.0F < in_.water_sea_level)
                return mesh;
            const auto pixel = gw::pixel_of_model_point(point, 0);
            left = std::min(left, pixel.x);
            top = std::min(top, pixel.y);
            right = std::max(right, pixel.x);
            bottom = std::max(bottom, pixel.y);
            any = true;
        }
    }
    const double pixels =
        any ? std::max(int64_t{right} - left + 1, int64_t{bottom} - top + 1) * view_.zoom : 0;
    choice.pixels = static_cast<float>(pixels);
    const double full_boundary = full_body_pixels * (previous != 0 ? 1 + body_distance_hysteresis
                                                                   : 1 - body_distance_hysteresis);
    if (!(pixels > 0 && pixels <= full_boundary) || !body_materials(drawn, mesh))
        return mesh;
    const double medium_boundary =
        medium_body_pixels *
        (previous == 1 ? 1 + body_distance_hysteresis : 1 - body_distance_hysteresis);
    choice.quality = pixels <= std::max<double>(least_body_pixels, medium_boundary) ? 1 : 2;
    return reduced_mesh(drawn, mesh, choice.quality);
} catch (const std::bad_alloc&) {
    return mesh;
}

void Emitter::prepare_body_images() {
    impl_.body_image_batch.emplace();
    auto& batch = *impl_.body_image_batch;
    batch.key = body_image_batch_key(in_, view_, impl_.colour_revision);
    batch.frame = impl_.body_frame;
    batch.executor = &executor_;
    if (++impl_.body_prepare_serial == 0) {
        impl_.body_prepare_serial = 1;
        for (auto& [slot, image] : impl_.body_image_records)
            image.prepared_serial = 0;
    }
    batch.serial = impl_.body_prepare_serial;
    if (!impl_.body_lod_enabled || in_.draws == nullptr)
        return;
    preparing_body_images_ = true;
    try {
        for (const auto& entry : in_.draws->draws) {
            if (entry.kind != WorldDrawKind::model || entry.index >= in_.draws->meshes.size())
                continue;
            const auto& drawn = in_.draws->meshes[entry.index];
            if (drawn.model == nullptr || drawn.on_map || drawn.scenery || !drawn.drawn ||
                !drawn.image.current)
                continue;
            // Cached image bounds cheaply reject offscreen records before
            // their distance or material geometry needs inspection.
            const auto surface = battlefield();
            const auto [left, top, right, bottom] = body_image_bounds(drawn, surface);
            if (surface.scissored && (right < surface.scissor.x || bottom < surface.scissor.y ||
                                      left > double(surface.scissor.x) + surface.scissor.width ||
                                      top > double(surface.scissor.y) + surface.scissor.height))
                continue;
            if (const auto* mesh = mesh_of(drawn)) {
                (void)body_mesh(drawn, *mesh);
                (void)body_image(drawn, surface);
            }
        }
        batch.pages.resize(impl_.body_images.pages().size());
        for (uint32_t index = 0; index < batch.pages.size(); ++index) {
            if (!batch.pages[index].requested || !body_image_page(index))
                continue;
            batch.pages[index] = {
                impl_.body_images.pages()[index].revision,
                impl_.body_image_slots[index].handle,
                true,
                true
            };
        }
    } catch (const std::bad_alloc&) {
        // Keep the preparation active: every missing readiness record
        // retains geometry instead of resuming per-unit image uploads.
        batch.pages.clear();
    }
    preparing_body_images_ = false;
}

bool Emitter::body_image_page(uint32_t index) {
    refuse_ahead();
    const auto pages = impl_.body_images.pages();
    if (index >= pages.size() || pages[index].size == 0)
        return false;
    const auto& page = pages[index];
    const bool new_page = index >= impl_.body_image_slots.size() ||
                          impl_.body_image_slots[index].handle == card::PageHandle{} ||
                          impl_.body_image_slots[index].size != page.size ||
                          !executor_.page_alive(impl_.body_image_slots[index].handle);
    std::string error;
    if (!ensure_page_slot(
            executor_, impl_.body_images, impl_.body_image_slots, index, counts_, error
        ))
        return false;
    if (new_page) {
        impl_.body_images.clear_dirty(index);
        return true;
    }
    if (page.dirty.empty())
        return true;
    const card::Rect part{page.dirty.x, page.dirty.y, page.dirty.width, page.dirty.height};
    const auto* pixels =
        page.texels.data() + (size_t{page.dirty.y} * page.size + page.dirty.x) * card::texel_bytes;
    if (!executor_.update_page(
            impl_.body_image_slots[index].handle, 0, &part, pixels, page.size * card::texel_bytes
        ))
        return false;
    ++counts_.page_uploads;
    impl_.body_images.clear_dirty(index);
    return true;
}

bool Emitter::body_image(const MeshDraw& drawn, const Canvas& surface) try {
    if (!impl_.body_lod_enabled || impl_.body_choices.empty() || !drawn.image.current ||
        !(scale_ > 0) || !std::isfinite(scale_))
        return false;
    refuse_ahead();
    const auto* batch = impl_.body_image_batch && impl_.body_image_batch->frame == impl_.body_frame
                            ? &*impl_.body_image_batch
                            : nullptr;
    if (batch != nullptr && !preparing_body_images_ &&
        (batch->executor != &executor_ ||
         batch->key != body_image_batch_key(in_, view_, impl_.colour_revision)))
        return false;
    // This guard precedes reuse of a shadow pass's distance choice too.
    if (!stands_for_body(in_, drawn))
        return false;
    const auto limit = executor_.capabilities().texture_limit;
    if (limit != 0 && body_image_page_side > limit)
        return false;
    const auto& choice = impl_.body_choices[drawn.id];
    if (choice.frame != impl_.body_frame || choice.draw != &drawn || choice.pose != drawn.pose ||
        choice.zoom != view_.zoom || choice.quality == 0 || choice.pixels < least_body_pixels ||
        choice.pixels > full_body_pixels)
        return false;
    const auto& image = drawn.image;
    if (image.key != in_.policy.image_key || image.width <= 0 || image.height <= 0 ||
        uint32_t(image.width) > maximum_body_image_side ||
        uint32_t(image.height) > maximum_body_image_side ||
        size_t(image.width) * size_t(image.height) > maximum_body_image_pixels)
        return false;
    const auto [left, top, right, bottom] = body_image_bounds(drawn, surface);
    if (surface.scissored && (right < surface.scissor.x || bottom < surface.scissor.y ||
                              left > double(surface.scissor.x) + surface.scissor.width ||
                              top > double(surface.scissor.y) + surface.scissor.height))
        return true;
    uint64_t fingerprint = shape_digest_start;
    bool covered = false;
    const auto* pixels = image.indices;
    const auto size = size_t(image.width) * size_t(image.height);
    for (size_t at = 0; at < size; ++at) {
        fingerprint = (fingerprint ^ pixels[at]) * shape_digest_multiplier;
        covered = covered || pixels[at] != image.key;
    }
    if (!covered)
        return false;
    const auto old = impl_.body_image_records.find(drawn.id);
    const auto owner = old != impl_.body_image_records.end() ? old->second.owner.lock() : nullptr;
    const bool same =
        old != impl_.body_image_records.end() && owner.get() == drawn.model->model &&
        old->second.pose == drawn.pose && old->second.pixels == image.indices &&
        old->second.fingerprint == fingerprint && old->second.revision == image.revision &&
        old->second.type == drawn.type && old->second.player == drawn.owner &&
        old->second.team == drawn.team && old->second.colour_set == drawn.colour_set &&
        old->second.width == image.width && old->second.height == image.height &&
        old->second.origin_x == image.origin_x && old->second.origin_y == image.origin_y;
    // A packet already admitted for this slot must retain its original cell
    // until the frame executes, including when the slot's owner changes.
    if (!same && old != impl_.body_image_records.end() &&
        old->second.used_frame == impl_.body_frame)
        return false;
    const uint64_t frame_id = uint64_t{drawn.id} + 1;
    auto placed = same ? impl_.body_images.find(frame_id, gw::DrawMode::opaque, drawn.colour_set)
                       : gw::FrameResult{};
    const bool prepared_draw = batch != nullptr && !preparing_body_images_;
    if (prepared_draw) {
        if (!same || old->second.prepared_serial != batch->serial ||
            !body_image_pose_matches(old->second, drawn) || placed.status != gw::FrameStatus::ok ||
            old->second.prepared_page != placed.record.page ||
            std::tie(
                old->second.prepared_rect.x,
                old->second.prepared_rect.y,
                old->second.prepared_rect.width,
                old->second.prepared_rect.height
            ) !=
                std::tie(
                    placed.record.rect.x,
                    placed.record.rect.y,
                    placed.record.rect.width,
                    placed.record.rect.height
                ) ||
            placed.record.page >= batch->pages.size())
            return false;
        const auto& ready = batch->pages[placed.record.page];
        const auto pages = impl_.body_images.pages();
        if (!ready.uploaded || placed.record.page >= pages.size() ||
            pages[placed.record.page].revision != ready.revision ||
            !pages[placed.record.page].dirty.empty() ||
            placed.record.page >= impl_.body_image_slots.size() ||
            impl_.body_image_slots[placed.record.page].handle != ready.handle ||
            !executor_.page_alive(ready.handle))
            return false;
    } else {
        if (!same || placed.status != gw::FrameStatus::ok) {
            if (impl_.body_image_growth.allow != nullptr &&
                impl_.body_images.memory().page_bytes == 0 &&
                !impl_.body_image_growth.allow(
                    impl_.body_image_growth.context, 2 * body_image_page_bytes
                ))
                return false;
            if (!same)
                impl_.body_images.forget(frame_id);
            render_texture({image.indices, image.width, image.height}, image.key, impl_.rendered);
            placed = impl_.body_images.frame(
                frame_id, gw::DrawMode::opaque, impl_.rendered, drawn.colour_set
            );
            if (placed.status != gw::FrameStatus::ok)
                return false;
            ++counts_.frames_placed;
        }
        BodyImage admitted;
        admitted.owner = drawn.model->owner;
        admitted.pose = drawn.pose;
        admitted.pixels = image.indices;
        admitted.fingerprint = fingerprint;
        admitted.used_frame = same ? old->second.used_frame : 0;
        admitted.revision = image.revision;
        admitted.type = drawn.type;
        admitted.width = image.width;
        admitted.height = image.height;
        admitted.origin_x = image.origin_x;
        admitted.origin_y = image.origin_y;
        admitted.player = drawn.owner;
        admitted.team = drawn.team;
        admitted.colour_set = drawn.colour_set;
        // Associate the CPU atlas cell with its new identity even if the GPU
        // upload fails. A later reversion must not find these pixels under the
        // previous identity. A failed record allocation drops only this unused cell.
        try {
            impl_.body_image_records[drawn.id] = std::move(admitted);
        } catch (const std::bad_alloc&) {
            if (!same)
                impl_.body_images.forget(frame_id);
            throw;
        }
        if (preparing_body_images_) {
            auto& prepared = impl_.body_image_records.at(drawn.id);
            prepared.prepared_serial = batch->serial;
            prepared.prepared_page = placed.record.page;
            prepared.prepared_rect = placed.record.rect;
            prepared.prepared_position = drawn.position;
            prepared.prepared_turn = drawn.turn;
            auto& pages = impl_.body_image_batch->pages;
            if (pages.size() <= placed.record.page)
                pages.resize(size_t{placed.record.page} + 1);
            pages[placed.record.page].requested = true;
            return true;
        }
        if (!body_image_page(placed.record.page))
            return false;
    }
    const auto& page = impl_.body_images.pages()[placed.record.page];
    const auto& rect = placed.record.rect;
    const float side = float(page.size);
    const float u0 = rect.x / side, v0 = rect.y / side;
    const float u1 = (rect.x + rect.width) / side, v1 = (rect.y + rect.height) / side;
    const std::array<card::Vertex, 4> vertices{
        {{left, top, {}, u0, v0},
         {right, top, {}, u1, v0},
         {right, bottom, {}, u1, v1},
         {left, bottom, {}, u0, v1}}
    };
    constexpr std::array<card::Index, 6> indices{0, 1, 2, 0, 2, 3};
    // Reserve before modifying the frame, so an allocation refusal leaves
    // no partial quad for the geometry fallback to inherit.
    if (frame_.vertices.size() > card::most_frame_vertices - vertices.size() ||
        frame_.indices.size() > card::most_frame_indices - indices.size() ||
        frame_.batches.size() >= card::most_frame_batches)
        return false;
    const auto reserve = [](auto& values, size_t extra, size_t maximum) {
        const auto needed = values.size() + extra;
        if (needed > values.capacity())
            values.reserve(std::max(needed, std::min(maximum, values.capacity() * 2)));
    };
    reserve(frame_.vertices, vertices.size(), card::most_frame_vertices);
    reserve(frame_.indices, indices.size(), card::most_frame_indices);
    reserve(frame_.batches, 1, card::most_frame_batches);
    impl_.body_image_records.at(drawn.id).used_frame = impl_.body_frame;
    const BodyEmission emission{body_lod_counts_, frame_, frame_.indices.size(), true, false};
    append(
        surface,
        impl_.body_image_slots[placed.record.page].handle,
        card::Blend::alpha_premultiplied,
        vertices,
        indices
    );
    ++counts_.units;
    ++counts_.polygons;
    return true;
} catch (const std::bad_alloc&) {
    return false;
}

const FacePicture* Emitter::frame_of(
    const gw::ModelMesh& mesh,
    const gw::MeshPrimitive& run,
    const MeshObject& prepared,
    bool first_frame,
    card_scene::FaceWearer wearer,
    const ColourPicture** colours
) const {
    if ((run.flags & gw::primitive_flag_textured) == 0 || run.texture == gw::no_texture ||
        run.texture >= mesh.textures.size())
        return nullptr;
    const gw::MeshTexture& texture = mesh.textures[run.texture];
    if (texture.colours != nullptr) {
        if (colours != nullptr && texture.colours->texels != nullptr)
            *colours = texture.colours;
        return nullptr;
    }
    size_t index = 0;
    if (texture.kind == gw::TextureKind::team) {
        index = wearer.team;
    } else if (texture.kind == gw::TextureKind::animated && !first_frame) {
        if (run.prepared_index >= prepared.faces.size())
            return nullptr;
        const auto* cursor = prepared.faces[run.prepared_index].cursor;
        if (cursor == nullptr || cursor->sequence == nullptr)
            return nullptr;
        index = cursor->frame_index;
    }
    if (index >= texture.frames.size())
        return nullptr;
    if (in_.materials != nullptr && texture.kind != gw::TextureKind::team)
        if (const ColourPicture* const given =
                in_.materials->face(texture.name, static_cast<int32_t>(index), wearer)) {
            if (colours != nullptr)
                *colours = given;
            return nullptr;
        }
    const FacePicture& picture = texture.frames[index];
    return picture.indices != nullptr ? &picture : nullptr;
}

Placement Emitter::flat_placement(const MeshDraw& drawn) const noexcept {
    return {
        true,
        0,
        0,
        0,
        wrap_sub(drawn.position.x, camera_x_),
        wrap_sub(drawn.position.z, camera_z_),
        drawn.position.y,
        vertex_depth_base(drawn)
    };
}

gw::PixelPoint Emitter::place_vertex(const FixedVector3& v, const Placement& placement) const {
    if (placement.flat) {
        // Each term floored after the unit's offset is added, as the flat
        // draw does; the depth goes unread.
        return gw::pixel_of_model_point(
            FixedVector3{
                wrap_add(v.x, placement.flat_dx),
                wrap_add(v.y, placement.flat_y),
                wrap_sub(v.z, placement.flat_dz)
            },
            placement.depth_base
        );
    }
    gw::PixelPoint point = gw::pixel_of_model_point(v, placement.depth_base);
    point.x += placement.dx;
    point.y += placement.dy;
    point.depth += placement.depth_add;
    return point;
}

bool Emitter::turned_away(std::span<const Corner> corners) {
    if (!in_.policy.faced_by_first_corners || corners.size() < 3 || winding(corners.first(3)) >= 0)
        return false;
    ++counts_.culled;
    return true;
}

void Emitter::add_piece_polygons(
    const MeshDraw& drawn,
    const gw::ModelMesh& mesh,
    const MeshPiece& state,
    const Placement& placement,
    bool first_frame,
    Shading shading,
    float alpha,
    int16_t texel_key
) {
    if (state.object >= mesh.pieces.size() || state.object >= drawn.model->objects.size())
        return;
    const gw::MeshPiece& piece = mesh.pieces[state.object];
    const MeshObject& prepared = drawn.model->objects[state.object];
    const bool lit = shading == Shading::rows && (state.flags & piece_lit) != 0;
    const bool by_face = in_.policy.shading == oa::present::ModelShading::face_ambient;
    if (lit && !by_face)
        gw::vertex_normals(
            drawn.model->model->objects[state.object], prepared, state.points, s_.normals
        );
    const StageColours& colours = impl_.colours_of(drawn.colour_set);
    const uint8_t* shade_table =
        shading == Shading::rows && !colours.shade.empty() ? colours.shade.data() : nullptr;
    const auto& points = state.points;
    for (uint32_t p = piece.first_primitive; p < piece.first_primitive + piece.primitive_count;
         ++p) {
        if (p >= mesh.primitives.size())
            break;
        const gw::MeshPrimitive& run = mesh.primitives[p];
        if (run.corner_count < 3)
            continue;
        const FacePicture* const cover = drawn.cover;
        const bool textured = (run.flags & gw::primitive_flag_textured) != 0 || cover != nullptr;
        const FacePicture* texture = nullptr;
        // The picture of a pack's model that covers the face in colours of
        // its own, where no cover hides it.
        const ColourPicture* own_colours = nullptr;
        if (textured) {
            texture = cover != nullptr ? cover
                                       : frame_of(
                                             mesh,
                                             run,
                                             prepared,
                                             first_frame,
                                             {drawn.colour_set, drawn.team},
                                             &own_colours
                                         );
            if ((texture == nullptr && own_colours == nullptr) ||
                (cover != nullptr && run.corner_count > quad_corner_count))
                continue;
        }
        // A face of a pack's model lies on its picture where its own
        // coordinates put it.
        std::span<const oa::present::scene::PicturePoint> own_corners;
        if (cover == nullptr && (run.flags & gw::primitive_flag_own_corners) != 0) {
            if (run.prepared_index >= prepared.faces.size() ||
                prepared.faces[run.prepared_index].corners.size() < run.corner_count)
                continue;
            own_corners = prepared.faces[run.prepared_index].corners;
        }
        const int32_t picture_width = !textured            ? 0
                                      : texture != nullptr ? texture->width
                                                           : own_colours->width;
        const int32_t picture_height = !textured            ? 0
                                       : texture != nullptr ? texture->height
                                                            : own_colours->height;
        const int32_t row_of_face =
            lit && by_face ? face_row(mesh, run, points) : oa::present::scene::unlit_shade;
        Polygon polygon;
        polygon.first_corner = static_cast<uint32_t>(s_.corners.size());
        polygon.corner_count = run.corner_count;
        polygon.mesh = &mesh;
        polygon.primitive = p;
        polygon.texture = texture;
        polygon.colours = own_colours;
        polygon.own_coordinates = !own_corners.empty();
        // A pack's own colours are in no table: its rows are multipliers.
        polygon.indexed_shading = textured && shade_table != nullptr && own_colours == nullptr;
        polygon.texel_key = texel_key;
        polygon.colour_set = drawn.colour_set;
        polygon.clears = !textured;
        if (drawn.layered) {
            polygon.image_keyed = true;
            if ((state.flags & piece_cached) == 0)
                polygon.order_traits |= order_second_layer;
            if (textured && !drawn.lit &&
                in_.policy.unlit_texture_tie == oa::present::TextureTie::first &&
                std::has_single_bit(static_cast<uint32_t>(picture_width)))
                polygon.order_traits |= order_yields;
        }
        int64_t depth_sum = 0;
        int32_t highest_row = 0;
        int32_t lowest_row = oa::present::scene::unlit_shade;
        bool valid = true;
        bool submerged_corner = false;
        for (uint32_t k = 0; k < run.corner_count; ++k) {
            const uint32_t vertex_index = run.first_vertex + k;
            if (vertex_index >= mesh.vertices.size()) {
                valid = false;
                break;
            }
            const gw::MeshVertex& vertex = mesh.vertices[vertex_index];
            const uint16_t source = mesh.source_vertex[vertex_index];
            if (source >= points.size()) {
                valid = false;
                break;
            }
            const gw::PixelPoint placed = place_vertex(points[source], placement);
            Corner corner;
            corner.x = placed.x;
            corner.y = placed.y;
            corner.depth = placed.depth;
            if (in_.water_shimmer > 0 || in_.vertex_heights != nullptr) {
                corner.world_height = points[source].y / 65536.0F + drawn.position.y / 65536.0F;
                submerged_corner = submerged_corner || corner.world_height < in_.water_sea_level;
            }
            if (!own_corners.empty()) {
                corner.u = picture_share(own_corners[k].u, picture_width);
                corner.v = picture_share(own_corners[k].v, picture_height);
            } else {
                corner.u = cover != nullptr ? texture_corners[k].first : vertex.u;
                corner.v = cover != nullptr ? texture_corners[k].second : vertex.v;
            }
            depth_sum += placed.depth;
            int32_t row = row_of_face;
            if (lit && !by_face && source < s_.normals.size()) {
                const gw::VertexNormal& normal = s_.normals[source];
                row = gw::shade_row(normal.x, normal.y, normal.z, in_.policy);
            }
            highest_row = std::max(highest_row, row);
            lowest_row = k == 0 ? row : std::min(lowest_row, row);
            corner.shade = static_cast<float>(row);
            if (textured) {
                // The row's multiplier, which the normal page clamps at 1; the
                // bright page's halving, and a pack's light above 1, come
                // once the rows are known.
                const float multiplier = shading == Shading::rows && !polygon.indexed_shading
                                             ? static_cast<float>(row) * shade_row_scale
                                             : 1.0F;
                corner.colour = {multiplier, multiplier, multiplier, alpha};
            } else {
                const uint8_t index =
                    shade_table != nullptr
                        ? shade_table
                              [static_cast<size_t>(row) * OA_PALETTE_COLORS + vertex.palette_index]
                        : vertex.palette_index;
                corner.colour = palette_colour(colours.palette, colours.gamma, index, alpha);
                polygon.clears = polygon.clears && index == in_.policy.image_key;
                polygon.flat_colour = index;
            }
            s_.corners.push_back(corner);
        }
        if (!valid) {
            s_.corners.resize(polygon.first_corner);
            continue;
        }
        if (turned_away(std::span(s_.corners).subspan(polygon.first_corner))) {
            s_.corners.resize(polygon.first_corner);
            continue;
        }
        polygon.depth = static_cast<int32_t>(depth_sum / run.corner_count);
        if ((in_.water_shimmer > 0 && submerged_corner) || in_.vertex_heights != nullptr) {
            water_plane(
                polygon, std::span(s_.corners.data() + polygon.first_corner, polygon.corner_count)
            );
            // Shaded by the shimmer only where it dips under the water.
            polygon.water_geometry =
                polygon.water_geometry && in_.water_shimmer > 0 && submerged_corner;
        }
        polygon.split_rows = !textured && shade_table != nullptr && lowest_row != highest_row;
        if (textured && !polygon.indexed_shading) {
            const bool lit_above = highest_row >= first_bright_row;
            polygon.over_lit = lit_above && own_colours != nullptr && alpha >= 1.0F;
            polygon.bright = lit_above && !polygon.over_lit;
            for (uint32_t k = 0; k < run.corner_count && !polygon.over_lit; ++k) {
                card::Colour& colour = s_.corners[polygon.first_corner + k].colour;
                const float multiplier =
                    std::min(1.0F, polygon.bright ? colour.red * half_colour : colour.red);
                colour.red = colour.green = colour.blue = multiplier;
            }
        }
        s_.polygons.push_back(polygon);
    }
}

void Emitter::add_unit_pieces(
    const MeshDraw& drawn,
    const gw::ModelMesh& mesh,
    const Placement& placement,
    bool cached_pieces,
    bool moving_pieces,
    bool first_frame,
    Shading shading,
    float alpha,
    int16_t texel_key
) {
    const auto pieces = oa::present::scene::pieces_of(*in_.draws, drawn);
    for (size_t n = pieces.size(); n != 0; --n) {
        const MeshPiece& state = pieces[n - 1];
        if ((state.flags & piece_visible) == 0)
            continue;
        const bool cached = (state.flags & piece_cached) != 0;
        if (!(cached ? cached_pieces : moving_pieces))
            continue;
        add_piece_polygons(drawn, mesh, state, placement, first_frame, shading, alpha, texel_key);
    }
}

void Emitter::apply_nanoframe(
    size_t first_polygon, const MeshDraw& drawn, const Placement& placement
) {
    if (!drawn.build)
        return;
    const BuildBands& bands = *drawn.build;
    const StageColours& colours = impl_.colours_of(drawn.colour_set);
    const uint8_t image_key = in_.policy.image_key;
    for (size_t i = first_polygon; i < s_.polygons.size(); ++i) {
        Polygon& polygon = s_.polygons[i];
        // The bands leave the image key's pixels as they are.
        if (polygon.clears)
            continue;
        const int32_t value = classify_depth(bands, static_cast<uint8_t>(polygon.depth));
        if (value == oa::present::scene::band_keep)
            continue;
        if (value == oa::present::scene::band_clear) {
            polygon.corner_count = 0;
            continue;
        }
        polygon.texture = nullptr;
        polygon.colours = nullptr;
        polygon.over_lit = false;
        for (uint32_t k = 0; k < polygon.corner_count; ++k) {
            card::Colour& colour = s_.corners[polygon.first_corner + k].colour;
            colour = palette_colour(
                colours.palette, colours.gamma, static_cast<uint8_t>(value), colour.alpha
            );
        }
    }
    // The outline, as the processor draws it over the image: each visible
    // piece's primitives, cleared ones too, in the processor's order, the
    // first and the last pixel of each row a primitive spans, where nothing
    // nearer of the image lies. The image's depth plane is found from its
    // primitives on a plane of the model's own.
    s_.outline_corners.clear();
    s_.outline_primitives.clear();
    s_.outline_surface_marks.clear();
    constexpr uint8_t surface_mark = 2;
    const Model& source = *drawn.model->model;
    const auto pieces = oa::present::scene::pieces_of(*in_.draws, drawn);
    for (size_t n = pieces.size(); n != 0; --n) {
        const MeshPiece& state = pieces[n - 1];
        if ((state.flags & piece_visible) == 0 || state.object >= source.objects.size() ||
            state.object >= drawn.model->objects.size())
            continue;
        const Object& object = source.objects[state.object];
        const MeshObject& prepared = drawn.model->objects[state.object];
        const auto& points = state.points;
        for (size_t i = prepared.skips_first ? 1 : 0; i < prepared.faces.size(); ++i) {
            const MeshFace& face = prepared.faces[i];
            if (face.primitive >= object.primitives.size())
                continue;
            const auto& corners = object.primitives[face.primitive].vertex_indices;
            if (corners.empty() || std::any_of(corners.begin(), corners.end(), [&](uint16_t c) {
                    return c >= points.size();
                }))
                continue;
            for (const uint16_t corner : corners) {
                const gw::PixelPoint placed = place_vertex(points[corner], placement);
                s_.outline_corners.push_back({placed.x, placed.y, placed.depth});
            }
            // A face of a pack's model is filled whatever its corners
            // number, as it is drawn.
            const bool fills = (face.flags & oa::present::scene::face_colored) != 0 ||
                               corners.size() == quad_corner_count || !face.corners.empty();
            s_.outline_primitives.emplace_back(static_cast<uint32_t>(corners.size()), fills);
            if (bands.scan)
                s_.outline_surface_marks.push_back(
                    (face.flags & oa::present::scene::face_colored) != 0 && face.color == image_key
                        ? image_key
                        : surface_mark
                );
        }
    }
    if (s_.outline_corners.empty())
        return;
    int32_t left = s_.outline_corners.front().x;
    int32_t right = left;
    int32_t top = s_.outline_corners.front().y;
    int32_t bottom = top;
    for (const auto& corner : s_.outline_corners) {
        left = std::min(left, corner.x);
        right = std::max(right, corner.x);
        top = std::min(top, corner.y);
        bottom = std::max(bottom, corner.y);
    }
    const int64_t wide = int64_t{right} - left + 1 + 2 * outline_plane_margin;
    const int64_t high = int64_t{bottom} - top + 1 + 2 * outline_plane_margin;
    if (wide > most_outline_plane_side || high > most_outline_plane_side)
        return;
    const int32_t shift_x = outline_plane_margin - left;
    const int32_t shift_y = outline_plane_margin - top;
    for (auto& corner : s_.outline_corners) {
        corner.x += shift_x;
        corner.y += shift_y;
    }
    const auto size = static_cast<size_t>(wide * high);
    s_.outline_depth.assign(size, 0);
    s_.outline_marks.assign(size, bands.scan ? image_key : 0);
    Sprite plane{};
    plane.width = static_cast<uint16_t>(wide);
    plane.height = static_cast<uint16_t>(high);
    plane.key = 0;
    plane.data = s_.outline_marks.data();
    plane.aux = s_.outline_depth.data();
    // The depth plane keeps the visible surface for the scan, including
    // walls of the image key that clear surfaces behind them.
    size_t first = 0;
    size_t primitive_index = 0;
    for (const auto& [count, fills] : s_.outline_primitives) {
        if (fills && count >= 3)
            oa::present::fill_depth_polygon(
                plane,
                s_.outline_corners.data() + first,
                static_cast<int32_t>(count),
                bands.scan ? s_.outline_surface_marks[primitive_index] : 0
            );
        first += count;
        ++primitive_index;
    }
    // A scan uses the visible image plane, so an unfilled near face still
    // hides the line on a face behind it.
    if (bands.scan) {
        const auto& scan = *bands.scan;
        const auto colour = palette_colour(colours.palette, colours.gamma, scan.colour, 1.0F);
        const auto lights = [&](int32_t x, int32_t y) {
            const auto at = static_cast<size_t>(y) * plane.width + x;
            if (s_.outline_marks[at] == image_key)
                return false;
            const float ground_x = static_cast<float>(x - shift_x - placement.dx);
            const int32_t height = int32_t{s_.outline_depth[at]} - placement.depth_base;
            const float ground_z = static_cast<float>(y - shift_y - placement.dy + (height >> 1));
            const float along = scan.axis_x * ground_x + scan.axis_z * ground_z;
            return along >= scan.low && along < scan.high;
        };
        for (int32_t y = 0; y < plane.height; ++y)
            for (int32_t x = 0; x < plane.width;) {
                if (!lights(x, y)) {
                    ++x;
                    continue;
                }
                const int32_t start = x;
                while (x < plane.width && lights(x, y))
                    ++x;
                s_.outline_runs.push_back({start - shift_x, y - shift_y, x - start, colour});
            }
        std::fill(s_.outline_marks.begin(), s_.outline_marks.end(), 0);
    }
    // The outline over it, each primitive closed by its first corner again.
    constexpr uint8_t marked = 1;
    first = 0;
    for (const auto& [count, fills] : s_.outline_primitives) {
        s_.outline_scratch.assign(
            s_.outline_corners.begin() + static_cast<std::ptrdiff_t>(first),
            s_.outline_corners.begin() + static_cast<std::ptrdiff_t>(first + count)
        );
        s_.outline_scratch.push_back(s_.outline_scratch.front());
        oa::present::outline_depth_polygon(
            plane,
            s_.outline_scratch.data(),
            static_cast<int32_t>(s_.outline_scratch.size()),
            marked
        );
        first += count;
    }
    const card::Colour colour = palette_colour(colours.palette, colours.gamma, bands.outline, 1.0F);
    for (int32_t y = 0; y < plane.height; ++y) {
        const uint8_t* row = s_.outline_marks.data() + static_cast<size_t>(y) * plane.width;
        for (int32_t x = 0; x < plane.width;) {
            if (row[x] != marked) {
                ++x;
                continue;
            }
            const int32_t start = x;
            while (x < plane.width && row[x] == marked)
                ++x;
            s_.outline_runs.push_back({start - shift_x, y - shift_y, x - start, colour});
        }
    }
}

void Emitter::apply_water_and_digger(
    size_t first_polygon, int32_t lift_threshold, bool own, bool digger
) {
    for (size_t i = first_polygon; i < s_.polygons.size(); ++i) {
        Polygon& polygon = s_.polygons[i];
        if (polygon.corner_count == 0)
            continue;
        const int32_t depth = static_cast<uint8_t>(polygon.depth);
        // Visibility keeps the game's depth rule. With Underwater shimmer
        // off, so does the colour, as 3.1c draws it; on, the colour comes
        // from the physical height instead (append_body).
        if (lift_threshold >= 0 && depth <= lift_threshold) {
            if (!own)
                polygon.corner_count = 0;
            else if (in_.water_shimmer <= 0)
                polygon.underwater = true;
        }
        if (digger && depth <= oa::present::scene::digger_clip_depth)
            polygon.corner_count = 0;
    }
}

/// Returns the pieces of a polygon as clearing leaves it: the pieces cut
/// from it, or its corners whole; its holes (cut_under_nearer) are not cut.
///
/// @param polygon the polygon
/// @param[out] pieces its pieces
void Emitter::pieces_of(const Polygon& polygon, std::vector<std::vector<CutPoint>>& pieces) const {
    if (!polygon.cut) {
        pieces.resize(1);
        pieces[0].clear();
        for (const Corner& corner : std::span<const Corner>(
                 s_.corners.data() + polygon.first_corner, polygon.corner_count
             ))
            pieces[0].push_back(cut_point_of(corner));
        return;
    }
    pieces.resize(polygon.piece_count);
    for (uint32_t p = 0; p < polygon.piece_count; ++p) {
        const CutPiece& piece = s_.cut_pieces[polygon.first_piece + p];
        const auto first = s_.cut_points.begin() + static_cast<std::ptrdiff_t>(piece.first_point);
        pieces[p].assign(first, first + static_cast<std::ptrdiff_t>(piece.point_count));
    }
}

/// Makes a polygon drawn as pieces cut from it, adding them to the unit's
/// cut pieces.
///
/// @param[in,out] polygon the polygon
/// @param pieces the pieces it keeps, none when nothing of it is left
void Emitter::keep_pieces(Polygon& polygon, std::span<const std::vector<CutPoint>> pieces) {
    polygon.cut = true;
    polygon.first_piece = static_cast<uint32_t>(s_.cut_pieces.size());
    polygon.piece_count = static_cast<uint32_t>(pieces.size());
    for (const std::vector<CutPoint>& piece : pieces) {
        CutPiece kept_piece;
        kept_piece.first_point = static_cast<uint32_t>(s_.cut_points.size());
        kept_piece.point_count = static_cast<uint32_t>(piece.size());
        s_.cut_pieces.push_back(kept_piece);
        s_.cut_points.insert(s_.cut_points.end(), piece.begin(), piece.end());
    }
}

/// Marks the unit's polygons that emit_polygon draws as rows of whole pixels
/// (emit_texture_rows): those with a picture, in a game whose own renderer
/// samples a pixel at its corner, at zoom 1.
void Emitter::mark_row_polygons() {
    if (corner_shift_ == 0.0)
        return;
    for (Polygon& polygon : s_.polygons)
        if (pictured(polygon))
            polygon.order_traits |= order_in_rows;
}

/// Gives a depth-plane unit's polygons, in drawing order, the holes they
/// leave out where the plane shows polygons drawn before them
/// (find_plane_cuts), so that those show through there; the holes are cut
/// out of the triangles each polygon is drawn as (leave_out_holes), or its
/// pixels where it and the nearer one are drawn as rows (mark_nearer_rows).
///
/// @param cuts the polygons' cuts, as order_as_depth_plane gave them
void Emitter::cut_under_nearer(const PlaneCuts& cuts) {
    auto& polygons = s_.polygons;
    if (cuts.first_cut.size() != polygons.size() + 1)
        return;
    for (size_t i = 0; i < polygons.size(); ++i) {
        Polygon& polygon = polygons[i];
        polygon.first_hole = static_cast<uint32_t>(s_.holes.size());
        polygon.row_holes = 0;
        for (const bool by_rows : {false, true})
            for (uint32_t c = cuts.first_cut[i]; c < cuts.first_cut[i + 1]; ++c) {
                const NearerCut& cut = cuts.cuts[c];
                const Polygon& nearer = polygons[cut.nearer];
                if ((in_rows(polygon) && in_rows(nearer)) != by_rows)
                    continue;
                polygon.row_holes += by_rows ? 1U : 0U;
                s_.holes.push_back(
                    {{static_cast<uint32_t>(s_.hole_points.size()), cut.part.point_count},
                     nearer.first_corner,
                     nearer.corner_count,
                     nearer.texel_key,
                     cut.shows_equal,
                     nearer.own_coordinates,
                     nearer.texture,
                     nearer.colours}
                );
                for (const PlanePoint& point :
                     cuts.points.subspan(cut.part.first_point, cut.part.point_count))
                    s_.hole_points.push_back({point.x + cuts.origin.x, point.y + cuts.origin.y});
            }
        polygon.hole_count = static_cast<uint32_t>(s_.holes.size()) - polygon.first_hole;
    }
}

/// Clears from a unit's picture what its polygons of the image key cover, as
/// the processor's picture of the unit leaves the key's pixels clear, so
/// that the ground shows there: each polygon drawn before one that clears
/// and sharing area with it keeps only its pieces outside that one, and the
/// polygons that clear draw nothing. One that faces away clears nothing, as
/// it fills nothing, and one with holes under nearer polygons
/// (cut_under_nearer) clears nothing there. A model hides its pieces sunk
/// below the ground behind walls of the key so. What each polygon that
/// clears clears is found once a draw, whatever the polygons under it, and
/// a piece apart from it is kept whole (cut_away), not cut along the lines
/// of its edges.
///
/// @param first_polygon the picture's first polygon, in drawing order
/// @param end_polygon one past its last
void Emitter::cut_under_clearing(size_t first_polygon, size_t end_polygon) {
    auto& polygons = s_.polygons;
    end_polygon = std::min(end_polygon, polygons.size());
    const auto corners_of = [this](const Polygon& polygon) {
        return std::span<const Corner>(
            s_.corners.data() + polygon.first_corner, polygon.corner_count
        );
    };
    const auto clearing = [&](const Polygon& polygon) {
        return polygon.clears && polygon.corner_count >= 3 && winding(corners_of(polygon)) > 0;
    };
    if (std::none_of(
            polygons.begin() + static_cast<std::ptrdiff_t>(first_polygon),
            polygons.begin() + static_cast<std::ptrdiff_t>(end_polygon),
            clearing
        ))
        return;
    auto& left = s_.cut_left;
    // What a polygon that clears clears: where it shows, its corners but its
    // holes. A polygon that clears is never cut, so that is the same for
    // every polygon under it, and is found once, the first time one needs it.
    auto& cleared_by = s_.cleared_by;
    cleared_by.assign(end_polygon - first_polygon, ClearedRegions{});
    s_.clear_regions.clear();
    s_.clear_points.clear();
    const auto regions_of = [&](size_t index) {
        ClearedRegions& cleared = cleared_by[index - first_polygon];
        if (!cleared.found) {
            const Polygon& over = polygons[index];
            std::vector<std::vector<CutPoint>>& clears = s_.cut_clears;
            pieces_of(over, clears);
            for (uint32_t h = over.first_hole; h < over.first_hole + over.hole_count; ++h) {
                const PlaneCut& hole = s_.holes[h].part;
                cut_away(
                    clears,
                    std::span<const PlanePoint>(s_.hole_points)
                        .subspan(hole.first_point, hole.point_count),
                    s_.cut_kept,
                    s_.cut_rest,
                    s_.cut_side
                );
            }
            cleared.found = true;
            cleared.first_region = static_cast<uint32_t>(s_.clear_regions.size());
            cleared.region_count = static_cast<uint32_t>(clears.size());
            counts_.cleared_regions += clears.size();
            for (const std::vector<CutPoint>& clear : clears) {
                s_.clear_regions.push_back(
                    {static_cast<uint32_t>(s_.clear_points.size()),
                     static_cast<uint32_t>(clear.size())}
                );
                for (const CutPoint& point : clear)
                    s_.clear_points.push_back({point.x, point.y});
            }
        }
        return std::span<const PlaneCut>(s_.clear_regions)
            .subspan(cleared.first_region, cleared.region_count);
    };
    for (size_t i = first_polygon; i < end_polygon; ++i) {
        Polygon& polygon = polygons[i];
        if (polygon.clears || polygon.corner_count < 3)
            continue;
        const std::span<const Corner> corners = corners_of(polygon);
        if (winding(corners) <= 0)
            continue;
        bool cut = false;
        for (size_t j = i + 1; j < end_polygon && !(cut && left.empty()); ++j) {
            const Polygon& over = polygons[j];
            // A face of the second picture clears nothing of the first.
            if (!clearing(over) || (in_second_layer(over) && !in_second_layer(polygon)))
                continue;
            const std::span<const Corner> over_corners = corners_of(over);
            PlanePoint centre;
            if (!shared_centre(over_corners, corners, corners[0], s_.plane_order, centre))
                continue;
            if (!cut) {
                pieces_of(polygon, left);
                cut = true;
            }
            for (const PlaneCut& region : regions_of(j))
                cut_away(
                    left,
                    std::span<const PlanePoint>(s_.clear_points)
                        .subspan(region.first_point, region.point_count),
                    s_.cut_kept,
                    s_.cut_rest,
                    s_.cut_side
                );
        }
        if (cut)
            keep_pieces(polygon, left);
    }
    for (size_t i = first_polygon; i < end_polygon; ++i)
        if (polygons[i].clears)
            polygons[i].corner_count = 0;
}

void Emitter::add_flat_object(
    const Object& object,
    const oa::present::scene::MeshObject& faces,
    std::span<const gw::PixelPoint> projected,
    const FacePicture* (*picture_of)(const MeshFace&, uint8_t),
    uint8_t team,
    uint8_t colour_set,
    int16_t texel_key,
    std::span<const FixedVector3> world_points
) {
    const StageColours& colours = impl_.colours_of(colour_set);
    for (size_t i = faces.skips_first ? 1 : 0; i < faces.faces.size(); ++i) {
        const MeshFace& face = faces.faces[i];
        if (face.primitive >= object.primitives.size())
            continue;
        const auto& indices = object.primitives[face.primitive].vertex_indices;
        const bool colored = (face.flags & oa::present::scene::face_colored) != 0;
        const FacePicture* texture = nullptr;
        if (colored) {
            if (indices.size() < 3)
                continue;
        } else {
            if (indices.size() != quad_corner_count &&
                !(in_.policy.textured_triangles && indices.size() == 3))
                continue;
            texture = picture_of(face, team);
            if (texture == nullptr)
                continue;
        }
        Polygon polygon;
        polygon.first_corner = static_cast<uint32_t>(s_.corners.size());
        polygon.corner_count = static_cast<uint16_t>(indices.size());
        polygon.texture = texture;
        polygon.texel_key = texel_key;
        polygon.colour_set = colour_set;
        bool valid = true;
        bool submerged = false;
        for (size_t k = 0; k < indices.size(); ++k) {
            if (indices[k] >= projected.size()) {
                valid = false;
                break;
            }
            const gw::PixelPoint& placed = projected[indices[k]];
            Corner corner;
            corner.x = placed.x;
            corner.y = placed.y;
            if (in_.water_shimmer > 0 && indices[k] < world_points.size()) {
                corner.world_height = world_points[indices[k]].y / 65536.0F;
                submerged = submerged || corner.world_height < in_.water_sea_level;
            }
            if (texture != nullptr) {
                corner.u = texture_corners[k].first;
                corner.v = texture_corners[k].second;
                corner.colour = {1.0F, 1.0F, 1.0F, 1.0F};
            } else {
                corner.colour = palette_colour(colours.palette, colours.gamma, face.color, 1.0F);
            }
            s_.corners.push_back(corner);
        }
        if (!valid) {
            s_.corners.resize(polygon.first_corner);
            continue;
        }
        if (submerged)
            water_plane(
                polygon, std::span(s_.corners.data() + polygon.first_corner, polygon.corner_count)
            );
        s_.polygons.push_back(polygon);
    }
}

void Emitter::append(
    const Canvas& surface,
    card::PageHandle page,
    card::Blend blend,
    std::span<const card::Vertex> vertices,
    std::span<const card::Index> indices,
    std::optional<card::Sampling> asked_sampling
) {
    const auto base = static_cast<card::Index>(frame_.vertices.size());
    const auto first = static_cast<card::Index>(frame_.indices.size());
    // A photo tile on a renderer that truncates toward zero submits the
    // pixel whose truncation is the whole photo's minus a whole number of
    // the target's pixels. The shadow target is factor one. Anywhere the
    // truncation already matches, the vertex is stored unchanged.
    if (whole_photo_tile_ && truncates_) {
        for (card::Vertex vertex : vertices) {
            vertex.x = truncated_tile_pixel(vertex.x, anchor_x_, surface.factor);
            vertex.y = truncated_tile_pixel(vertex.y, anchor_y_, surface.factor);
            frame_.vertices.push_back(vertex);
        }
    } else {
        frame_.vertices.insert(frame_.vertices.end(), vertices.begin(), vertices.end());
    }
    for (const card::Index index : indices)
        frame_.indices.push_back(base + index);
    const auto count = static_cast<uint32_t>(indices.size());
    append_batch(surface, page, blend, first, count, asked_sampling);
}

void Emitter::append_batch(
    const Canvas& surface,
    card::PageHandle page,
    card::Blend blend,
    card::Index first,
    uint32_t count,
    std::optional<card::Sampling> asked_sampling
) {
    const card::Sampling sampling =
        asked_sampling.value_or(whole_scale_ ? card::Sampling::nearest : card::Sampling::linear);
    if (!frame_.batches.empty()) {
        card::Batch& last = frame_.batches.back();
        if (last.operation == card::Operation::draw && last.target == surface.target &&
            last.page == page && last.level == 0 && last.blend == blend &&
            last.sampling == sampling && last.scissored == surface.scissored &&
            last.keeps_fractions == (view_.keeps_fractions && whole_scale_) &&
            last.scissor.x == surface.scissor.x && last.scissor.y == surface.scissor.y &&
            last.scissor.width == surface.scissor.width &&
            last.scissor.height == surface.scissor.height &&
            last.first_index + last.index_count == first) {
            last.index_count += count;
            return;
        }
    }
    card::Batch batch;
    batch.operation = card::Operation::draw;
    batch.target = surface.target;
    batch.page = page;
    batch.level = 0;
    batch.blend = blend;
    batch.sampling = sampling;
    batch.scissored = surface.scissored;
    batch.scissor = surface.scissor;
    batch.first_index = first;
    batch.index_count = count;
    batch.keeps_fractions = view_.keeps_fractions && whole_scale_;
    frame_.batches.push_back(batch);
}

/// Tells whether a texture frame has a texel of the key it is drawn with,
/// which leaves it transparent there. A frame is read once for each key.
///
/// @param picture the frame
/// @param key the texel it leaves out, or every_texel
/// @return true when one of its texels is the key
bool Emitter::has_keyed_texels(const FacePicture& picture, int16_t key) {
    if (key == every_texel)
        return false;
    if (ahead_ != nullptr) {
        const auto known = impl_.keyed_texels.find(TextureName{&picture, key});
        if (known == impl_.keyed_texels.end())
            throw EmittedAheadRefused{};
        return known->second;
    }
    const auto [found, added] = impl_.keyed_texels.try_emplace(TextureName{&picture, key}, false);
    if (added && picture.indices != nullptr) {
        const uint8_t* pixels = picture.indices;
        const auto size = static_cast<size_t>(picture.width) * static_cast<size_t>(picture.height);
        found->second =
            std::find(pixels, pixels + size, static_cast<uint8_t>(key)) != pixels + size;
    }
    return found->second;
}

namespace {

/// Returns how far a quad is from a parallelogram: the length of its
/// first and third corners' sum less its second and fourth's, in map
/// pixels. Its two triangles move its texels from where the processor's
/// walk puts them by up to a quarter of that, at zoom 1.
///
/// @param corners the quad's four corners
/// @return the twist, 0 for a parallelogram
[[nodiscard]] double twist_of(std::span<const Corner> corners) noexcept {
    const auto across =
        static_cast<double>(corners[0].x) + corners[2].x - corners[1].x - corners[3].x;
    const auto down =
        static_cast<double>(corners[0].y) + corners[2].y - corners[1].y - corners[3].y;
    return std::hypot(across, down);
}

} // namespace

/// Cuts a textured quad into strips across its rows, so that its texels
/// run as the processor's walk runs them: in proportion down each side
/// from the topmost corner to the bottommost, then in proportion along
/// each row from the left side to the right. Two triangles would bend them
/// where they meet, unless the quad is a parallelogram.
///
/// @param surface the canvas the quad is drawn on
/// @param corners the quad's corners, which vertices_ holds placed on the
///     surface with their texture coordinates and colours
/// @return true with the strips in strip_vertices_ and strip_indices_, no
///     strip where every row is empty; false, with nothing built, for a
///     quad its two triangles draw as the walk does to within
///     two_triangle_shift_allowed of a pixel (a parallelogram, a quad small
///     at the zoom, or one of no height), for a quad with a side that turns
///     back up or runs along a row between two sloped edges, and once the
///     frame holds most_strip_frame_vertices or most_strip_frame_indices.
///     A photo tile evaluates the cuts in the whole photo's coordinates
///     (SceneView::strip_anchor_x and strip_anchor_y) and takes the anchor
///     back, so the tile's strips are that photo's. An anchor of zero runs
///     the cuts unchanged.
bool Emitter::walk_strips(const Canvas& surface, std::span<const Corner> corners) {
    if (corners.size() != quad_corner_count || vertices_.size() != quad_corner_count ||
        !strip_budget_left())
        return false;
    const double twist = twist_of(corners);
    counts_.widest_twist = std::max(counts_.widest_twist, twist);
    if (twist * static_cast<double>(scale_) / 4.0 <= two_triangle_shift_allowed)
        return false;
    size_t top = 0;
    size_t bottom = 0;
    for (size_t k = 1; k < quad_corner_count; ++k) {
        if (corners[k].y < corners[top].y)
            top = k;
        if (corners[bottom].y < corners[k].y)
            bottom = k;
    }
    if (corners[top].y == corners[bottom].y)
        return false;

    // Each side's sloped edges from the top corner down to the bottom one:
    // the left side runs back through the corners, the right side forward.
    // An edge along a row has no rows of its own.
    struct Edge {
        size_t from{};
        size_t to{};
    };

    using Side = std::array<Edge, quad_corner_count>;
    const auto walk_side = [&](bool forward, Side& edges, size_t& count) {
        size_t reached = top;
        for (size_t k = top; k != bottom;) {
            const size_t next = forward ? (k + 1) % quad_corner_count
                                        : (k + quad_corner_count - 1) % quad_corner_count;
            if (corners[next].y < corners[k].y)
                return false;
            if (corners[k].y < corners[next].y) {
                if (count != 0 && reached != k)
                    return false;
                edges[count++] = {k, next};
                reached = next;
            }
            k = next;
        }
        return count != 0;
    };
    Side left_side{};
    Side right_side{};
    size_t left_count = 0;
    size_t right_count = 0;
    if (!walk_side(false, left_side, left_count) || !walk_side(true, right_side, right_count))
        return false;
    // A tile's corners sit a whole number of draw pixels off the one-piece
    // photo. The vertices already are that photo's, minus the draw origin.
    // The cuts add the origin back, mix there, then subtract it. Zero leaves
    // the mix as it is.
    const bool anchored = whole_photo_tile_;
    const float anchor_x = anchor_x_;
    const float anchor_y = anchor_y_;
    // Where an edge crosses a row of the target: its corners' places,
    // texture coordinates and colours, each in proportion along it.
    const auto on_edge = [&](const Edge& edge, float y) {
        const card::Vertex& from_vertex = vertices_[edge.from];
        const card::Vertex& to_vertex = vertices_[edge.to];
        if (!anchored) {
            const card::Vertex& from = from_vertex;
            const card::Vertex& to = to_vertex;
            const float t = (y - from.y) / (to.y - from.y);
            if (t <= 0.0F)
                return from;
            if (t >= 1.0F)
                return to;
            card::Vertex end;
            end.x = from.x + t * (to.x - from.x);
            end.y = y;
            end.u = from.u + t * (to.u - from.u);
            end.v = from.v + t * (to.v - from.v);
            end.colour.red = from.colour.red + t * (to.colour.red - from.colour.red);
            end.colour.green = from.colour.green + t * (to.colour.green - from.colour.green);
            end.colour.blue = from.colour.blue + t * (to.colour.blue - from.colour.blue);
            end.colour.alpha = from.colour.alpha + t * (to.colour.alpha - from.colour.alpha);
            return end;
        }
        card::Vertex from = from_vertex;
        card::Vertex to = to_vertex;
        from.x += anchor_x;
        from.y += anchor_y;
        to.x += anchor_x;
        to.y += anchor_y;
        const float t = (y - from.y) / (to.y - from.y);
        if (t <= 0.0F)
            return from;
        if (t >= 1.0F)
            return to;
        card::Vertex end;
        end.x = from.x + t * (to.x - from.x);
        end.y = y;
        end.u = from.u + t * (to.u - from.u);
        end.v = from.v + t * (to.v - from.v);
        end.colour.red = from.colour.red + t * (to.colour.red - from.colour.red);
        end.colour.green = from.colour.green + t * (to.colour.green - from.colour.green);
        end.colour.blue = from.colour.blue + t * (to.colour.blue - from.colour.blue);
        end.colour.alpha = from.colour.alpha + t * (to.colour.alpha - from.colour.alpha);
        return end;
    };
    strip_vertices_.clear();
    strip_shades_.clear();
    strip_indices_.clear();
    // Cuts the quad at a row, and adds the strip from the cut above unless
    // neither of its rows reaches right of its left end: the walk draws
    // nothing of a row whose right end is not past its left.
    const auto cut = [&](const Edge& on_left, const Edge& on_right, float y) {
        const auto below = static_cast<card::Index>(strip_vertices_.size());
        for (const Edge& edge : {on_left, on_right}) {
            strip_vertices_.push_back(on_edge(edge, y));
            const float from_y = vertices_[edge.from].y + (anchored ? anchor_y : 0.0F);
            const float to_y = vertices_[edge.to].y + (anchored ? anchor_y : 0.0F);
            const float along = std::clamp((y - from_y) / (to_y - from_y), 0.0F, 1.0F);
            strip_shades_.push_back(
                corners[edge.from].shade +
                along * (corners[edge.to].shade - corners[edge.from].shade)
            );
        }
        if (below == 0)
            return;
        const card::Index above = below - 2;
        if (strip_vertices_[above + 1].x <= strip_vertices_[above].x &&
            strip_vertices_[below + 1].x <= strip_vertices_[below].x)
            return;
        for (const card::Index index : {above, above + 1, below + 1, above, below + 1, below})
            strip_indices_.push_back(index);
    };
    // Between two corners' rows each side runs along one edge. A strip
    // there moves the texels along a row by a quarter of its height times
    // how much faster one edge slopes than the other, at most; the strips
    // are cut at every corner's row, and at rows of pixel centres as many
    // rows apart as keep that within strip_shift_allowed. More than a
    // strip's height outside the surface's scissor only the corners' rows
    // are cut, since nothing there is seen.
    const auto walk_cuts = [&](float view_top, float view_bottom, float y_shift, bool place_rows) {
        size_t left = 0;
        size_t right = 0;
        // An anchor of zero adds nothing: the cut stays the corner's own y.
        cut(left_side[0],
            right_side[0],
            y_shift == 0.0F ? vertices_[top].y : vertices_[top].y + y_shift);
        while (left < left_count && right < right_count) {
            const Edge& left_edge = left_side[left];
            const Edge& right_edge = right_side[right];
            const auto slope = [&](const Edge& edge) {
                return static_cast<float>(corners[edge.to].x - corners[edge.from].x) /
                       static_cast<float>(corners[edge.to].y - corners[edge.from].y);
            };
            const float narrowing = std::fabs(slope(right_edge) - slope(left_edge));
            const int32_t lower_row = std::min(corners[left_edge.to].y, corners[right_edge.to].y);
            const float lower_at = surface.origin_y + static_cast<float>(lower_row) * scale_;
            // A tile's row is the whole photo's corner row: the map shift is
            // added before the conversion to float. A frame keeps the row it
            // already cuts, and an anchor of zero adds nothing to that row.
            const float lower =
                place_rows ? surface.origin_y + static_cast<float>(
                                                    static_cast<int64_t>(lower_row) + map_shift_y_
                                                ) * scale_
                           : (y_shift == 0.0F ? lower_at : lower_at + y_shift);
            if (narrowing > 0.0F) {
                const float rows =
                    std::max(1.0F, std::floor(4.0F * strip_shift_allowed / narrowing));
                const float upper = std::max(strip_vertices_.back().y, view_top - rows);
                const float last = std::min(lower, view_bottom + rows);
                for (float y = std::floor(upper - pixel_centre) + 1.0F + pixel_centre; y < last;
                     y += rows)
                    cut(left_edge, right_edge, y);
            }
            cut(left_edge, right_edge, lower);
            if (corners[left_edge.to].y == lower_row)
                ++left;
            if (corners[right_edge.to].y == lower_row)
                ++right;
        }
    };
    if (!anchored) {
        const float view_top = surface.scissored ? static_cast<float>(surface.scissor.y) : 0.0F;
        const float view_bottom = surface.scissored
                                      ? view_top + static_cast<float>(surface.scissor.height)
                                      : static_cast<float>(card::largest_target_edge);
        walk_cuts(view_top, view_bottom, 0.0F, false);
        return true;
    }
    const float view_top =
        (surface.scissored ? static_cast<float>(surface.scissor.y) : 0.0F) + anchor_y;
    const float view_bottom = surface.scissored
                                  ? view_top + static_cast<float>(surface.scissor.height)
                                  : static_cast<float>(card::largest_target_edge) + anchor_y;
    walk_cuts(view_top, view_bottom, anchor_y, true);
    // The cuts were made where the one-piece photo cuts them. The anchor is a
    // whole number of target pixels, so taking it back leaves each vertex
    // where this tile draws it.
    for (card::Vertex& vertex : strip_vertices_) {
        vertex.x -= anchor_x;
        vertex.y -= anchor_y;
    }
    return true;
}

/// Tells whether a polygon has a hole to cut out of its triangles. One of no
/// points only names a nearer polygon for the rows (mark_nearer_rows), and
/// cuts nothing where the polygon is not drawn as rows: on a target with
/// more samples a pixel, or in a frame past the strips' limits.
///
/// @param polygon the polygon, with its holes
/// @return whether leave_out_holes would cut its triangles
bool Emitter::has_cut_holes(const Polygon& polygon) const {
    const auto holes =
        std::span<const Hole>(s_.holes).subspan(polygon.first_hole, polygon.hole_count);
    return std::ranges::any_of(holes, [](const Hole& hole) { return hole.part.point_count != 0; });
}

/// Leaves out of the triangles vertices_ and indices_ hold the holes of a
/// polygon (cut_under_nearer), placed on the surface: each triangle keeps
/// its parts outside every hole, the vertices on the cuts taken in
/// proportion along its edges, so that a textured quad's strips keep their
/// texels. The parts are drawn as fans. An edge of no length, where two of a
/// hole's corners meet, divides nothing. A photo tile cuts where the
/// one-piece photo cuts, in that photo's coordinates, then places the kept
/// part back on the tile.
///
/// @param surface the canvas the polygon is drawn on
/// @param polygon the polygon, with its holes
void Emitter::leave_out_holes(const Canvas& surface, const Polygon& polygon) {
    const bool anchored = whole_photo_tile_;
    const float anchor_x = anchor_x_;
    const float anchor_y = anchor_y_;
    const auto between = [](const card::Vertex& from, const card::Vertex& to, float along) {
        const auto mix = [along](float first, float second) {
            return first + along * (second - first);
        };
        card::Vertex point;
        point.x = mix(from.x, to.x);
        point.y = mix(from.y, to.y);
        point.u = mix(from.u, to.u);
        point.v = mix(from.v, to.v);
        point.colour = {
            mix(from.colour.red, to.colour.red),
            mix(from.colour.green, to.colour.green),
            mix(from.colour.blue, to.colour.blue),
            mix(from.colour.alpha, to.colour.alpha)
        };
        return point;
    };
    const auto twice_area = [](std::span<const card::Vertex> part) {
        double sum = 0.0;
        for (size_t m = 0; m < part.size(); ++m) {
            const card::Vertex& here = part[m];
            const card::Vertex& next = part[(m + 1) % part.size()];
            sum += static_cast<double>(here.x) * next.y - static_cast<double>(next.x) * here.y;
        }
        return sum;
    };
    const double least_area = 2.0 * least_shared_area * static_cast<double>(scale_ * scale_);
    // The holes placed on the surface: the lines along their edges, each a
    // side function across * y - down * x + offset, positive inside, an edge
    // of no length left out, and the box round each hole, so that a part
    // outside a hole's box is not cut by it.
    auto& edges = hole_edges_;
    auto& boxes = hole_boxes_;
    edges.clear();
    boxes.clear();
    for (uint32_t h = polygon.first_hole; h < polygon.first_hole + polygon.hole_count; ++h) {
        const PlaneCut& hole = s_.holes[h].part;
        if (hole.point_count == 0)
            continue;
        HoleBox box{static_cast<uint32_t>(edges.size()), 0};
        const auto placed = [&](uint32_t k) {
            PlanePoint point = s_.hole_points[hole.first_point + k % hole.point_count];
            point.x += corner_shift_;
            point.y += corner_shift_;
            // A frame places the hole from the tile. A photo tile places it
            // where the whole photo places it: the map shift is added in
            // double before the scale, and the draw origin is not added
            // here. The triangle copies add that origin, so both meet in
            // the whole photo, and the kept part subtracts it afterwards.
            if (!anchored) {
                return PlanePoint{
                    surface.origin_x + point.x * static_cast<double>(scale_),
                    surface.origin_y + point.y * static_cast<double>(scale_)
                };
            }
            return PlanePoint{
                surface.origin_x +
                    (point.x + static_cast<double>(map_shift_x_)) * static_cast<double>(scale_),
                surface.origin_y +
                    (point.y + static_cast<double>(map_shift_y_)) * static_cast<double>(scale_)
            };
        };
        for (uint32_t k = 0; k < hole.point_count; ++k) {
            const PlanePoint from = placed(k);
            const PlanePoint to = placed(k + 1);
            box.left = k == 0 ? from.x : std::min(box.left, from.x);
            box.right = k == 0 ? from.x : std::max(box.right, from.x);
            box.top = k == 0 ? from.y : std::min(box.top, from.y);
            box.bottom = k == 0 ? from.y : std::max(box.bottom, from.y);
            if (from.x == to.x && from.y == to.y)
                continue;
            const double across = to.x - from.x;
            const double down = to.y - from.y;
            edges.push_back({across, down, down * from.x - across * from.y});
            ++box.edge_count;
        }
        boxes.push_back(box);
    }
    const auto outside = [](const HoleBox& box, std::span<const card::Vertex> part) {
        double left = part[0].x;
        double right = left;
        double top = part[0].y;
        double bottom = top;
        for (const card::Vertex& point : part) {
            left = std::min(left, static_cast<double>(point.x));
            right = std::max(right, static_cast<double>(point.x));
            top = std::min(top, static_cast<double>(point.y));
            bottom = std::max(bottom, static_cast<double>(point.y));
        }
        return right <= box.left || box.right <= left || bottom <= box.top || box.bottom <= top;
    };
    // The parts of a triangle left, each a run of points of a pool ending
    // where its end says, cut hole by hole from one pool into the other.
    auto& points = hole_points_;
    auto& ends = hole_ends_;
    auto& next_points = hole_next_points_;
    auto& next_ends = hole_next_ends_;
    auto& rest = hole_rest_;
    auto& inner = hole_inner_;
    auto& sides = hole_sides_;
    const auto keep_part = [&](std::span<const card::Vertex> part) {
        next_points.insert(next_points.end(), part.begin(), part.end());
        next_ends.push_back(static_cast<uint32_t>(next_points.size()));
    };
    hole_vertices_.clear();
    hole_indices_.clear();
    for (size_t t = 0; t + 2 < indices_.size(); t += 3) {
        std::array<card::Vertex, 3> triangle{
            vertices_[indices_[t]], vertices_[indices_[t + 1]], vertices_[indices_[t + 2]]
        };
        if (anchored) {
            for (card::Vertex& vertex : triangle) {
                vertex.x += anchor_x;
                vertex.y += anchor_y;
            }
        }
        // A triangle no hole's box reaches is kept whole.
        if (std::all_of(boxes.begin(), boxes.end(), [&](const HoleBox& box) {
                return outside(box, triangle);
            })) {
            const auto first = static_cast<card::Index>(hole_vertices_.size());
            hole_vertices_.insert(hole_vertices_.end(), triangle.begin(), triangle.end());
            for (card::Index k = 0; k < 3; ++k)
                hole_indices_.push_back(first + k);
            continue;
        }
        points.assign(triangle.begin(), triangle.end());
        ends.assign(1, 3);
        for (const HoleBox& box : boxes) {
            next_points.clear();
            next_ends.clear();
            uint32_t begin = 0;
            for (const uint32_t end : ends) {
                const std::span<const card::Vertex> part(points.data() + begin, end - begin);
                begin = end;
                if (outside(box, part)) {
                    keep_part(part);
                    continue;
                }
                // Each part outside an edge is kept, and the rest goes on to
                // the next edge; what lies inside every edge is the hole's.
                rest.assign(part.begin(), part.end());
                for (uint32_t e = box.first_edge; e < box.first_edge + box.edge_count; ++e) {
                    const HoleEdge& edge = edges[e];
                    sides.clear();
                    bool any_inside = false;
                    bool any_outside = false;
                    for (const card::Vertex& point : rest) {
                        const double side =
                            edge.across * point.y - edge.down * point.x + edge.offset;
                        sides.push_back(side);
                        any_inside = any_inside || side > 0.0;
                        any_outside = any_outside || side < 0.0;
                    }
                    if (!any_inside) {
                        keep_part(rest);
                        rest.clear();
                        break;
                    }
                    if (!any_outside)
                        continue;
                    // The part outside the edge, kept, and the part inside,
                    // a point on the line in both.
                    const auto outer_begin = next_points.size();
                    inner.clear();
                    for (size_t m = 0; m < rest.size(); ++m) {
                        const size_t n = (m + 1) % rest.size();
                        if (sides[m] <= 0.0)
                            next_points.push_back(rest[m]);
                        if (sides[m] >= 0.0)
                            inner.push_back(rest[m]);
                        if ((sides[m] < 0.0 && sides[n] > 0.0) ||
                            (sides[m] > 0.0 && sides[n] < 0.0)) {
                            const card::Vertex point = between(
                                rest[m],
                                rest[n],
                                static_cast<float>(sides[m] / (sides[m] - sides[n]))
                            );
                            next_points.push_back(point);
                            inner.push_back(point);
                        }
                    }
                    const std::span<const card::Vertex> outer(
                        next_points.data() + outer_begin, next_points.size() - outer_begin
                    );
                    if (outer.size() >= 3 && std::abs(twice_area(outer)) >= least_area)
                        next_ends.push_back(static_cast<uint32_t>(next_points.size()));
                    else
                        next_points.resize(outer_begin);
                    rest.swap(inner);
                }
            }
            std::swap(points, next_points);
            std::swap(ends, next_ends);
            if (ends.empty())
                break;
        }
        // Each part as a fan, without the points a cut doubled where it
        // passed through a corner, and without triangles of no area, which
        // a renderer may take for parts of a rectangle.
        uint32_t begin = 0;
        for (const uint32_t end : ends) {
            const std::span<const card::Vertex> part(points.data() + begin, end - begin);
            begin = end;
            const auto first = static_cast<card::Index>(hole_vertices_.size());
            for (const card::Vertex& point : part)
                if (hole_vertices_.size() == first || point.x != hole_vertices_.back().x ||
                    point.y != hole_vertices_.back().y)
                    hole_vertices_.push_back(point);
            while (hole_vertices_.size() > first + 1U &&
                   hole_vertices_.back().x == hole_vertices_[first].x &&
                   hole_vertices_.back().y == hole_vertices_[first].y)
                hole_vertices_.pop_back();
            const auto count = static_cast<card::Index>(hole_vertices_.size() - first);
            for (card::Index k = 1; k + 1 < count; ++k) {
                const card::Vertex& a = hole_vertices_[first];
                const card::Vertex& b = hole_vertices_[first + k];
                const card::Vertex& c = hole_vertices_[first + k + 1];
                if ((b.x - a.x) * (c.y - a.y) == (b.y - a.y) * (c.x - a.x))
                    continue;
                hole_indices_.push_back(first);
                hole_indices_.push_back(static_cast<card::Index>(first + k));
                hole_indices_.push_back(static_cast<card::Index>(first + k + 1));
            }
        }
    }
    if (anchored) {
        for (card::Vertex& vertex : hole_vertices_) {
            vertex.x -= anchor_x;
            vertex.y -= anchor_y;
        }
    }
    std::swap(vertices_, hole_vertices_);
    std::swap(indices_, hole_indices_);
}

void Emitter::split_at_rows() {
    shaded_vertices_.clear();
    for (size_t index = 0; index < vertices_.size(); ++index)
        shaded_vertices_.push_back({vertices_[index], vertex_shades_[index]});
    shaded_indices_ = indices_;
    vertices_.clear();
    vertex_shades_.clear();
    indices_.clear();
    const auto append = [&](std::span<const ShadedVertex> part) {
        const auto first = static_cast<card::Index>(vertices_.size());
        for (const auto& corner : part) {
            vertices_.push_back(corner.vertex);
            vertex_shades_.push_back(corner.shade);
        }
        for (card::Index index = 1; index + 1 < part.size(); ++index)
            indices_.insert(indices_.end(), {first, first + index, first + index + 1});
    };
    for (size_t first = 0; first + 2 < shaded_indices_.size(); first += 3) {
        const std::array triangle{
            shaded_vertices_[shaded_indices_[first]],
            shaded_vertices_[shaded_indices_[first + 1]],
            shaded_vertices_[shaded_indices_[first + 2]]
        };
        // A triangle whose rows the bands refuse is kept whole.
        if (!renderer_model_shading::for_shade_bands<ShadedVertex>(
                triangle,
                [](const ShadedVertex& vertex) { return vertex.shade; },
                mix_shaded,
                [&](uint8_t, std::span<const ShadedVertex> band) { append(band); },
                std::span<ShadedVertex>(band_scratch_)
            ))
            append(triangle);
    }
}

void Emitter::append_row_backing(const Canvas& surface, const Polygon& polygon) {
    renderer_model_shading::BandRows rows{};
    (void)shade_rows_of(polygon, rows);
    float shade = 0;
    for (const float row : vertex_shades_)
        shade += row;
    const auto row = static_cast<uint8_t>(std::clamp(
        std::floor(shade / static_cast<float>(std::max<size_t>(1, vertex_shades_.size()))),
        static_cast<float>(rows.first),
        static_cast<float>(rows.last)
    ));
    const PlacedFrame& frame = row_frames_[row];
    const auto page = static_cast<float>(frame.page_size);
    for (auto& vertex : vertices_) {
        vertex.u = (static_cast<float>(frame.rect.x) + vertex.u) / page;
        vertex.v = (static_cast<float>(frame.rect.y) + vertex.v) / page;
    }
    append_body(surface, polygon, frame.page);
    if (polygon.underwater)
        lift_under_water(surface, impl_.colours_of(polygon.colour_set).gamma);
}

void Emitter::append_row_bands(const Canvas& surface, const Polygon& polygon, bool backing) {
    renderer_model_shading::BandRows rows{};
    (void)shade_rows_of(polygon, rows);
    shaded_vertices_.clear();
    for (size_t index = 0; index < vertices_.size(); ++index)
        shaded_vertices_.push_back({vertices_[index], vertex_shades_[index]});
    shaded_indices_ = indices_;
    // The bands, each a fan of corners still on the frame's own texel
    // coordinates, with its row.
    band_corners_.clear();
    band_spans_.clear();
    const auto keep_band = [&](uint8_t row, std::span<const ShadedVertex> band) {
        band_spans_.push_back(
            {std::clamp(row, rows.first, rows.last),
             false,
             static_cast<uint32_t>(band_corners_.size()),
             static_cast<uint32_t>(band.size())}
        );
        for (const auto& corner : band)
            band_corners_.push_back(corner.vertex);
    };
    const auto clamped = [&](float shade) {
        return std::clamp(shade, static_cast<float>(rows.first), static_cast<float>(rows.last + 1));
    };
    for (size_t first = 0; first + 2 < shaded_indices_.size(); first += 3) {
        const std::array triangle{
            shaded_vertices_[shaded_indices_[first]],
            shaded_vertices_[shaded_indices_[first + 1]],
            shaded_vertices_[shaded_indices_[first + 2]]
        };
        // A triangle within one row, as most of a strip's are, keeps its
        // corners, which it shares with its neighbours.
        const float low = std::min(
            {clamped(triangle[0].shade), clamped(triangle[1].shade), clamped(triangle[2].shade)}
        );
        const float high = std::max(
            {clamped(triangle[0].shade), clamped(triangle[1].shade), clamped(triangle[2].shade)}
        );
        if (const auto band = renderer_model_shading::band_rows(low, high);
            renderer_model_shading::valid_shade_row(low) &&
            renderer_model_shading::valid_shade_row(high) && band.first == band.last) {
            band_spans_.push_back(
                {std::clamp(band.first, rows.first, rows.last),
                 true,
                 static_cast<uint32_t>(first),
                 3}
            );
            continue;
        }
        // The rows were checked when they were placed (shade_rows_of), and a
        // strip's or a cut's lie between its polygon's. Should one not, the
        // triangle is still drawn, whole, from the polygon's first row.
        if (!renderer_model_shading::for_shade_bands<ShadedVertex>(
                triangle,
                [&](const ShadedVertex& vertex) { return clamped(vertex.shade); },
                mix_shaded,
                keep_band,
                std::span<ShadedVertex>(band_scratch_)
            ))
            keep_band(rows.first, triangle);
    }
    // The backing's row: that of the corners' mean shade, which the bands
    // over it show almost everywhere.
    uint8_t backing_row = rows.first;
    if (backing) {
        float shade = 0;
        for (const float row : vertex_shades_)
            shade += row;
        backing_row = static_cast<uint8_t>(std::clamp(
            std::floor(shade / static_cast<float>(std::max<size_t>(1, vertex_shades_.size()))),
            static_cast<float>(rows.first),
            static_cast<float>(rows.last)
        ));
    }
    // A corner moved from the frame's own texel coordinates onto its row's
    // frame's page.
    const auto on_page = [](card::Vertex vertex, const PlacedFrame& frame) {
        const auto page = static_cast<float>(frame.page_size);
        vertex.u = (static_cast<float>(frame.rect.x) + vertex.u) / page;
        vertex.v = (static_cast<float>(frame.rect.y) + vertex.v) / page;
        return vertex;
    };
    // The bands are drawn a page at a time, as one body each, so that the
    // rows on one page take one batch: the backing's page first, the
    // backing beneath its bands, then the others' in their rows' order.
    std::array<card::PageHandle, renderer_model_shading::shade_rows + 1> pages{};
    size_t page_count = 0;
    const auto add_page = [&](card::PageHandle page) {
        if (std::find(pages.begin(), pages.begin() + page_count, page) ==
            pages.begin() + page_count)
            pages[page_count++] = page;
    };
    if (backing)
        add_page(row_frames_[backing_row].page);
    for (unsigned row = rows.first; row <= rows.last; ++row)
        add_page(row_frames_[row].page);
    for (size_t at = 0; at < page_count; ++at) {
        const card::PageHandle page = pages[at];
        vertices_.clear();
        indices_.clear();
        if (backing && row_frames_[backing_row].page == page) {
            for (const auto& corner : shaded_vertices_)
                vertices_.push_back(on_page(corner.vertex, row_frames_[backing_row]));
            indices_ = shaded_indices_;
        }
        band_shared_.assign(shaded_vertices_.size(), 0);
        for (const BandSpan& band : band_spans_) {
            const PlacedFrame& frame = row_frames_[band.row];
            if (frame.page != page)
                continue;
            if (band.whole) {
                for (uint32_t k = 0; k < 3; ++k) {
                    const card::Index corner = shaded_indices_[band.first + k];
                    // Its place on this page, plus one, beside its row.
                    uint64_t& shared = band_shared_[corner];
                    if (shared == 0 || shared >> 32 != band.row) {
                        shared = (uint64_t{band.row} << 32) | (vertices_.size() + 1);
                        vertices_.push_back(on_page(shaded_vertices_[corner].vertex, frame));
                    }
                    indices_.push_back(static_cast<card::Index>((shared & 0xffffffffU) - 1));
                }
                continue;
            }
            const auto base = static_cast<card::Index>(vertices_.size());
            for (uint32_t k = 0; k < band.count; ++k)
                vertices_.push_back(on_page(band_corners_[band.first + k], frame));
            for (card::Index k = 1; k + 1 < band.count; ++k)
                indices_.insert(indices_.end(), {base, base + k, base + k + 1});
        }
        if (indices_.empty())
            continue;
        append_body(surface, polygon, page);
        if (polygon.underwater)
            lift_under_water(surface, impl_.colours_of(polygon.colour_set).gamma);
    }
}

void Emitter::append_body(const Canvas& surface, const Polygon& polygon, card::PageHandle page) {
    if (has_cut_holes(polygon))
        leave_out_holes(surface, polygon);
    if (!polygon.over_lit) {
        append_coat(surface, polygon, page, card::Blend::alpha);
        return;
    }
    // The picture in its own colours, then what its light adds to them, which
    // stops at white. The bright page would not do: it holds the picture
    // doubled and stopped at white already, so that halving greys it.
    auto& light = emission_.light;
    light.clear();
    for (const card::Vertex& vertex : vertices_)
        light.push_back(vertex.colour.red);
    const auto coat = [&](auto&& colour_at) {
        for (size_t at = 0; at < vertices_.size(); ++at)
            vertices_[at].colour = colour_at(light[at]);
    };
    coat([](float lit) {
        const float held = std::min(1.0F, lit);
        return card::Colour{held, held, held, 1.0F};
    });
    append_coat(surface, polygon, page, card::Blend::alpha);
    coat([](float lit) {
        const float added = std::clamp(lit - 1.0F, 0.0F, 1.0F);
        return card::Colour{added, added, added, 1.0F};
    });
    append_coat(surface, polygon, page, card::Blend::additive, true);
    if (!polygon.underwater)
        return;
    // Halved under the water once it is lit, as the blue table halves it.
    coat([](float) { return card::Colour{0.0F, 0.0F, 0.0F, half_alpha}; });
    append_coat(surface, polygon, page, card::Blend::alpha, true);
}

void Emitter::append_coat(
    const Canvas& surface,
    const Polygon& polygon,
    card::PageHandle page,
    card::Blend blend,
    bool over
) {
    const auto height_of = [&](const card::Vertex& vertex) {
        const float x = map_x_of(vertex.x, surface.origin_x);
        const float y = map_y_of(vertex.y, surface.origin_y);
        return polygon.height_origin + polygon.height_x * x + polygon.height_y * y;
    };
    // Each vertex's world height beside the frame's vertices, where they are
    // asked for: NaN for the vertices other draws appended before these.
    const auto record_heights = [&](std::span<const card::Vertex> vertices) {
        if (in_.vertex_heights == nullptr)
            return;
        auto& heights = *in_.vertex_heights;
        heights.resize(frame_.vertices.size(), std::numeric_limits<float>::quiet_NaN());
        for (const card::Vertex& vertex : vertices)
            heights.push_back(
                polygon.height_plane && (!over || blend == card::Blend::additive)
                    ? height_of(vertex)
                    : std::numeric_limits<float>::quiet_NaN()
            );
    };
    if (polygon.water_geometry && in_.water_shimmer > 0) {
        if (ahead_ != nullptr)
            ahead_->timed = true;
        renderer_water_shading::split(
            vertices_,
            indices_,
            wet_vertices_,
            wet_indices_,
            [&](const card::Vertex& vertex) { return in_.water_sea_level - height_of(vertex); },
            [&](card::Vertex& vertex, float depth) {
                const float x = map_x_of(vertex.x, surface.origin_x);
                const float y = map_y_of(vertex.y, surface.origin_y);
                const auto shade = [&](card::Vertex& shaded) {
                    renderer_water_shading::apply(
                        shaded,
                        x + camera_x_ / 65536.0F,
                        y + camera_z_ / 65536.0F + (in_.water_sea_level - depth) * 0.5F,
                        depth,
                        in_.water_seconds,
                        in_.water_shimmer,
                        scale_
                    );
                };
                card::Vertex unlit = vertex;
                shade(vertex);
                if (!over)
                    return;
                // What the water gives a black point is its line's light.
                unlit.colour = {0.0F, 0.0F, 0.0F, 0.0F};
                shade(unlit);
                vertex.colour.red = std::max(0.0F, vertex.colour.red - unlit.colour.red);
                vertex.colour.green = std::max(0.0F, vertex.colour.green - unlit.colour.green);
                vertex.colour.blue = std::max(0.0F, vertex.colour.blue - unlit.colour.blue);
            }
        );
        record_heights(wet_vertices_);
        append(surface, page, blend, wet_vertices_, wet_indices_);
    } else {
        record_heights(vertices_);
        append(surface, page, blend, vertices_, indices_);
    }
}

bool Emitter::append_dry_polygon(
    const Canvas& surface,
    const Polygon& polygon,
    const PlacedFrame& placed,
    std::span<const Corner> corners
) {
    // A triangle cannot use quad strips, so writing it directly preserves
    // the exact frame counts which select the following quads' strip path.
    const bool direct_triangle = impl_.body_lod_enabled && polygon.corner_count == 3;
    const bool dry_body_triangle =
        direct_triangle && body_lod_mesh_ != nullptr && polygon.mesh == body_lod_mesh_;
    if (polygon.cut || polygon.underwater || polygon.water_geometry || polygon.over_lit ||
        (in_.water_shimmer > 0 && !dry_body_triangle) || in_.vertex_heights != nullptr ||
        (!direct_triangle && strip_budget_left()) || has_cut_holes(polygon))
        return false;
    const gw::MeshPrimitive* run = nullptr;
    if (polygon.mesh != nullptr && polygon.primitive < polygon.mesh->primitives.size()) {
        run = &polygon.mesh->primitives[polygon.primitive];
        const auto end = uint64_t{run->first_index} + run->index_count;
        // Unusual or incomplete runs retain the ordinary index filtering and
        // triangle truncation before any frame geometry is changed.
        if (run->index_count < 3 || run->index_count % 3 != 0 || end > polygon.mesh->indices.size())
            return false;
        for (uint64_t at = run->first_index; at < end; ++at)
            if (polygon.mesh->indices[at] - run->first_vertex >= polygon.corner_count)
                return false;
    }
    const auto base = static_cast<card::Index>(frame_.vertices.size());
    const auto first_index = frame_.indices.size();
    const auto first = static_cast<card::Index>(first_index);
    for (const Corner& corner : corners) {
        auto vertex = body_vertex(
            surface, polygon, placed, corner.x, corner.y, corner.u, corner.v, corner.colour
        );
        if (whole_photo_tile_ && truncates_) {
            vertex.x = truncated_tile_pixel(vertex.x, anchor_x_, surface.factor);
            vertex.y = truncated_tile_pixel(vertex.y, anchor_y_, surface.factor);
        }
        frame_.vertices.push_back(vertex);
    }
    if (run != nullptr) {
        const auto end = uint64_t{run->first_index} + run->index_count;
        for (uint64_t at = run->first_index; at < end; ++at)
            frame_.indices.push_back(base + polygon.mesh->indices[at] - run->first_vertex);
    } else {
        for (uint32_t k = 1; k + 1 < polygon.corner_count; ++k) {
            frame_.indices.push_back(base);
            frame_.indices.push_back(base + k);
            frame_.indices.push_back(base + k + 1);
        }
    }
    const auto count = static_cast<uint32_t>(frame_.indices.size() - first_index);
    append_batch(surface, placed.page, card::Blend::alpha, first, count);
    ++counts_.polygons;
    return true;
}

void Emitter::emit_polygon(const Canvas& surface, const Polygon& polygon) {
    if (polygon.corner_count < 3)
        return;
    const std::span<const Corner> corners(
        s_.corners.data() + polygon.first_corner, polygon.corner_count
    );
    if (winding(corners) <= 0) {
        ++counts_.culled;
        return;
    }
    // A texture read through the shade table is cut into its rows' bands,
    // each drawn from its row's frame, once every row's frame is placed. A
    // polygon whose rows cannot be read, or whose frames find no room, is
    // drawn whole as before the rows: its row a multiplier, over the normal
    // or the bright page.
    const bool rows = polygon.indexed_shading && polygon.texture != nullptr;
    renderer_model_shading::BandRows bands{};
    const bool banded = rows && shade_rows_of(polygon, bands) && place_rows(polygon, bands);
    shade_fallback_ = rows && !banded;
    fallback_bright_ = false;
    if (shade_fallback_) {
        ++counts_.shade_fallbacks;
        for (const Corner& corner : corners)
            fallback_bright_ = fallback_bright_ || corner.shade >= first_bright_row;
    }
    PlacedFrame placed;
    if (banded) {
        // The bands' vertices keep the frame's own texel coordinates until
        // each is moved onto its row's frame (append_row_bands).
        placed.page_size = 1;
        placed.rect = {
            0, 0, row_frames_[bands.first].rect.width, row_frames_[bands.first].rect.height
        };
        prefer_body_page(row_frames_[bands.first].page);
    } else if (
        pictured(polygon) &&
        !place_texture(polygon, shade_fallback_ ? fallback_bright_ : polygon.bright, placed)
    ) {
        ++counts_.culled;
        return;
    } else if (pictured(polygon)) {
        prefer_body_page(placed.page);
    } else if (in_.share_solid_materials) {
        (void)place_body_white(placed);
    }
    // The rows are the game's own renderer's, pixel for pixel, for a face
    // stretched over its picture and for one of a pack's model alike: a
    // target with more samples a pixel takes the polygon's own edges, which
    // they smooth.
    if (corner_shift_ != 0.0 && surface.factor == 1.0F && pictured(polygon) &&
        strip_budget_left()) {
        emit_texture_rows(surface, polygon, placed, banded);
        return;
    }
    if (polygon.cut) {
        emit_cut_polygon(surface, polygon, placed, banded);
        return;
    }
    if (!rows && !polygon.split_rows && append_dry_polygon(surface, polygon, placed, corners))
        return;
    vertices_.clear();
    vertex_shades_.clear();
    for (const Corner& corner : corners) {
        vertices_.push_back(body_vertex(
            surface,
            polygon,
            placed,
            corner.x,
            corner.y,
            corner.u,
            corner.v,
            corner_colour(corner.colour, corner.shade)
        ));
        vertex_shades_.push_back(corner.shade);
    }
    indices_.clear();
    if (polygon.mesh != nullptr && polygon.primitive < polygon.mesh->primitives.size()) {
        const gw::MeshPrimitive& run = polygon.mesh->primitives[polygon.primitive];
        for (uint32_t k = run.first_index; k < run.first_index + run.index_count; ++k) {
            if (k >= polygon.mesh->indices.size())
                break;
            const uint32_t corner = polygon.mesh->indices[k] - run.first_vertex;
            if (corner >= polygon.corner_count)
                continue;
            indices_.push_back(corner);
        }
    } else {
        for (uint32_t k = 1; k + 1 < polygon.corner_count; ++k) {
            indices_.push_back(0);
            indices_.push_back(k);
            indices_.push_back(k + 1);
        }
    }
    if (indices_.size() < 3)
        return;
    indices_.resize(indices_.size() - indices_.size() % 3);
    if (polygon.split_rows && polygon.texture == nullptr)
        split_at_rows();
    const auto opaque = [&]() {
        const auto opaque_corner = [](const Corner& corner) { return corner.colour.alpha >= 1.0F; };
        return std::ranges::all_of(corners, opaque_corner) &&
               !has_keyed_texels(*polygon.texture, polygon.texel_key);
    };
    // A textured quad is drawn as strips across its rows. Where a strip's
    // end meets another polygon's edge between that edge's corners, the
    // card may leave a pixel to neither, so a quad that draws every pixel
    // it covers opaque has its two triangles drawn beneath the strips. A
    // polygon cut into its shade rows' bands has them too, strips or not.
    bool backing = banded && bands.first != bands.last && opaque();
    if (polygon.texture != nullptr && walk_strips(surface, corners)) {
        if (strip_indices_.empty())
            return;
        ++counts_.strip_quads;
        if (banded ? backing : opaque()) {
            if (banded)
                append_row_backing(surface, polygon);
            else
                append_body(surface, polygon, placed.page);
        }
        backing = false;
        std::swap(vertices_, strip_vertices_);
        std::swap(vertex_shades_, strip_shades_);
        std::swap(indices_, strip_indices_);
    }
    if (banded)
        append_row_bands(surface, polygon, backing);
    else
        append_body(surface, polygon, placed.page);
    ++counts_.polygons;
    if (polygon.underwater && !banded)
        lift_under_water(surface, impl_.colours_of(polygon.colour_set).gamma);
}

namespace {

/// A corner's place on its picture, in the walk's steps.
struct WalkedTexel {
    uint32_t u{};
    uint32_t v{};
};

/// Steps over a face's picture along the rows drawing::scan_polygon walks.
struct PictureWalk {
    bool own{}; ///< the face has places of its own on its picture (Polygon::own_coordinates)

    /// Returns where a corner lies on the picture, in the walk's steps. A far
    /// corner is the last place inside its frame, not the frame's end. A
    /// pack's face names places inside its picture already.
    [[nodiscard]] uint32_t inside(float share, int32_t edge) const {
        const double place = double{share} * edge * texel_steps;
        if (own)
            return static_cast<uint32_t>(std::llround(place));
        return static_cast<uint32_t>(std::max<int64_t>(0, static_cast<int64_t>(place) - 1));
    }

    /// Returns the rule for a step along an edge or a row. Each step is
    /// rounded down, so that a texel's edge reached on the way still shows
    /// the texel before it. A pack's face steps as the mesh raster divides,
    /// toward zero.
    [[nodiscard]] auto stepped(int32_t extent) const {
        return [whole = own, extent](int32_t delta) {
            return whole ? oa::present::drawing::divide_steps(extent)(delta)
                         : static_cast<int32_t>(std::floor(static_cast<double>(delta) / extent));
        };
    }

    /// Returns the texel coordinate a pixel of a row shows. A place on a
    /// texel's edge shows that texel on a pack's face, and the texel before
    /// it on a stretched one.
    ///
    /// @param from the coordinate at the row's first pixel, in the walk's steps
    /// @param step how far it moves to the next pixel
    /// @param pixel the pixel, counted from the row's first
    [[nodiscard]] double shown(int32_t from, int32_t step, int32_t pixel) const {
        const double texels = static_cast<double>(from + int64_t{step} * pixel) / texel_steps;
        return own ? texels + first_texel_margin
                   : std::max(texels - texel_tie_margin, first_texel_margin);
    }
};

/// Tells whether a face leaves out a texel of its picture, so that what lies
/// under it shows there.
///
/// @param hole the face
/// @param u the texel's column, and past the picture's edge the last one
/// @param v its row, held to the picture likewise
bool leaves_out_texel(const Hole& hole, double u, double v) {
    const auto place = [&](const auto& picture) {
        const auto column = std::clamp(static_cast<int32_t>(u), int32_t{0}, picture.width - 1);
        const auto row = std::clamp(static_cast<int32_t>(v), int32_t{0}, picture.height - 1);
        return static_cast<size_t>(row) * static_cast<size_t>(picture.width) +
               static_cast<size_t>(column);
    };
    if (hole.texture != nullptr)
        return hole.texture->indices[place(*hole.texture)] == hole.texel_key;
    return hole.colours->texels[place(*hole.colours) * 4 + 3] <
           oa::present::scene::colour_cut_out_alpha;
}

} // namespace

/// Draws a textured polygon as the rows of pixels the game's own walk fills
/// at zoom 1 (drawing::scan_polygon), each a rectangle whose texels step from
/// its first pixel to its last as that walk steps them. A face of a pack's
/// model has places of its own on its picture and is walked as the mesh
/// raster walks it (model_pipeline::draw_mesh). A polygon is left out pixel by
/// pixel where a nearer one's rows show over it (mark_nearer_rows), and one
/// cut into pieces keeps the parts of its rows inside them.
///
/// @param surface the canvas the polygon is drawn on
/// @param polygon the polygon, shaded as a whole
/// @param placed where its frame lies on its page
/// @param banded whether its texels are read from its shade row's frame
void Emitter::emit_texture_rows(
    const Canvas& surface, const Polygon& polygon, const PlacedFrame& placed, bool banded
) {
    namespace drawing = oa::present::drawing;
    const std::span<const Corner> corners(
        s_.corners.data() + polygon.first_corner, polygon.corner_count
    );
    vertices_.clear();
    vertex_shades_.clear();
    indices_.clear();
    const auto count = static_cast<int32_t>(corners.size());
    const Corner& front = corners.front();
    const auto bounds =
        drawing::polygon_bounds(corners.data(), count, {front.x, front.x, front.y, front.y});
    int32_t top = bounds.min_y;
    int32_t bottom = bounds.max_y;
    if (surface.scissored) {
        const float above = static_cast<float>(surface.scissor.y) - surface.origin_y;
        const float below = above + static_cast<float>(surface.scissor.height);
        top = std::max(top, static_cast<int32_t>(std::floor(above)));
        bottom = std::min(bottom, static_cast<int32_t>(std::ceil(below)));
    }
    if (top >= bottom)
        return;
    auto& rows = emission_.texture_rows;
    rows.assign(static_cast<size_t>(bottom) - static_cast<size_t>(top), {});

    const PictureWalk walk{polygon.own_coordinates};
    const auto stepped = [&walk](int32_t extent) { return walk.stepped(extent); };
    drawing::scan_polygon(
        std::span(rows), corners.data(), count, bounds, top, bottom, stepped, [&](int32_t k) {
            const Corner& corner = corners[static_cast<size_t>(k)];
            return WalkedTexel{
                walk.inside(corner.u, placed.rect.width), walk.inside(corner.v, placed.rect.height)
            };
        }
    );
    const bool holed = polygon.row_holes != 0;
    if (holed)
        mark_nearer_rows(polygon, top, bounds);
    const float shade = front.shade;
    const card::Colour colour = [&] {
        card::Colour made = corner_colour(front.colour, shade);
        // A light above the picture's own colours is halved once it is laid
        // over them (append_body).
        if (polygon.underwater && !polygon.over_lit) {
            made.red *= half_colour;
            made.green *= half_colour;
            made.blue *= half_colour;
        }
        return made;
    }();
    const auto page = static_cast<double>(placed.page_size);
    for (size_t at = 0; at < rows.size(); ++at) {
        const drawing::PolygonSpanRow& row = rows[at];
        const int32_t width = row.right - row.left;
        if (width <= 0)
            continue;
        const auto step = stepped(width);
        // Lays the row's pixels from one place on it up to another.
        const auto lay = [&](int32_t begin, int32_t end) {
            // The texel coordinate of the rectangle's two ends, half a pixel
            // out from its first and its last pixel's.
            const auto ends = [&](int32_t from, int32_t to, int32_t origin) {
                const double first = walk.shown(from, step(to - from), begin);
                const double last = walk.shown(from, step(to - from), end - 1);
                const int32_t steps = end - begin - 1;
                const double half = steps > 0 ? (last - first) / (2.0 * steps) : 0.0;
                return std::pair{
                    static_cast<float>((origin + first - half) / page),
                    static_cast<float>((origin + last + half) / page)
                };
            };
            const auto [left_u, right_u] = ends(row.left_u, row.right_u, placed.rect.x);
            const auto [left_v, right_v] = ends(row.left_v, row.right_v, placed.rect.y);
            const float y = place_y(surface.origin_y, top + static_cast<double>(at));
            const float left = place_x(surface.origin_x, row.left + begin);
            const float right = place_x(surface.origin_x, row.left + end);
            const auto base = static_cast<card::Index>(vertices_.size());
            vertices_.push_back({left, y, colour, left_u, left_v});
            vertices_.push_back({right, y, colour, right_u, right_v});
            vertices_.push_back({right, y + 1.0F, colour, right_u, right_v});
            vertices_.push_back({left, y + 1.0F, colour, left_u, left_v});
            vertex_shades_.insert(vertex_shades_.end(), quad_corner_count, shade);
            for (const card::Index corner : {0U, 1U, 2U, 0U, 2U, 3U})
                indices_.push_back(base + corner);
        };
        if (!holed) {
            lay(0, width);
            continue;
        }
        // The runs of the row's pixels no nearer face shows over.
        const auto stride = static_cast<size_t>(bounds.max_x - bounds.min_x);
        const uint8_t* const covered = emission_.nearer_shows.data() + at * stride +
                                       static_cast<size_t>(row.left - bounds.min_x);
        for (int32_t begin = 0; begin < width;) {
            const int32_t end =
                static_cast<int32_t>(std::find(covered + begin, covered + width, 1) - covered);
            if (end > begin)
                lay(begin, end);
            begin = static_cast<int32_t>(std::find(covered + end, covered + width, 0) - covered);
        }
    }
    if (polygon.cut)
        keep_in_pieces(surface, polygon);
    if (indices_.empty())
        return;
    // The holes that the rows leave out already are not cut again.
    Polygon left = polygon;
    left.hole_count -= left.row_holes;
    if (banded)
        append_row_bands(surface, left, false);
    else
        append_body(surface, left, placed.page);
    ++counts_.polygons;
    ++counts_.strip_quads;
    if (polygon.underwater && !banded)
        lift_under_water(surface, impl_.colours_of(polygon.colour_set).gamma);
}

/// Marks the pixels of a polygon, drawn as the rows texture_rows holds, where
/// a nearer one drawn as rows shows over it: where that one's own rows lie,
/// its depth is the one the depth plane keeps, and its picture leaves out no
/// texel. The holes' edges would leave a pixel beside a nearer face's row to
/// neither face, or give the pixel at a row's end to the farther one.
///
/// @param polygon the polygon, with its row holes
/// @param top the frame's row the first of its rows lies on
/// @param bounds the box round its corners, a row of nearer_shows its width
void Emitter::mark_nearer_rows(
    const Polygon& polygon, int32_t top, const oa::present::drawing::PolygonBounds& bounds
) {
    namespace drawing = oa::present::drawing;
    const std::span<const drawing::PolygonSpanRow> rows(emission_.texture_rows);
    const auto stride = static_cast<size_t>(bounds.max_x - bounds.min_x);
    auto& shows = emission_.nearer_shows;
    shows.assign(rows.size() * stride, 0);
    const int32_t bottom = top + static_cast<int32_t>(rows.size());
    // The depth of a row's pixels, stepped as its face's texels are.
    const auto depth_along = [](const PictureWalk& walk, const drawing::PolygonSpanRow& row) {
        const int32_t step = walk.stepped(row.right - row.left)(row.right_depth - row.left_depth);
        return [&row, step](int32_t x) {
            return static_cast<uint8_t>((row.left_depth + step * (x - row.left)) >> 16);
        };
    };
    const auto holes = std::span<const Hole>(s_.holes)
                           .subspan(polygon.first_hole, polygon.hole_count)
                           .last(polygon.row_holes);
    const Hole* before = nullptr;
    for (const Hole& hole : holes) {
        // The parts one nearer face cuts follow one another.
        if (before != nullptr && before->first_corner == hole.first_corner)
            continue;
        before = &hole;
        const Corner* const corners = s_.corners.data() + hole.first_corner;
        const auto count = static_cast<int32_t>(hole.corner_count);
        const auto extent = drawing::polygon_bounds(
            corners, count, {corners->x, corners->x, corners->y, corners->y}
        );
        const int32_t first = std::max(top, extent.min_y);
        const int32_t end = std::min(bottom, extent.max_y);
        if (first >= end)
            continue;
        auto& nearer_rows = emission_.nearer_rows;
        nearer_rows.assign(static_cast<size_t>(end - first), {});
        const FacePicture* const texture = hole.texture;
        const bool leaves_out =
            texture != nullptr ? has_keyed_texels(*texture, hole.texel_key) : hole.colours->cut_out;
        const int32_t width = texture != nullptr ? texture->width : hole.colours->width;
        const int32_t height = texture != nullptr ? texture->height : hole.colours->height;
        const PictureWalk walk{hole.own_coordinates};
        drawing::scan_polygon(
            std::span(nearer_rows),
            corners,
            count,
            extent,
            first,
            end,
            [&walk](int32_t rows_crossed) { return walk.stepped(rows_crossed); },
            [&](int32_t k) {
                return WalkedTexel{
                    walk.inside(corners[k].u, width), walk.inside(corners[k].v, height)
                };
            }
        );
        for (int32_t y = first; y < end; ++y) {
            const drawing::PolygonSpanRow& nearer = nearer_rows[static_cast<size_t>(y - first)];
            const drawing::PolygonSpanRow& row = rows[static_cast<size_t>(y - top)];
            const int32_t from = std::max(nearer.left, row.left);
            const int32_t to = std::min(nearer.right, row.right);
            if (from >= to)
                continue;
            const auto nearer_depth = depth_along(walk, nearer);
            const auto depth = depth_along(PictureWalk{polygon.own_coordinates}, row);
            const auto texel_step = walk.stepped(nearer.right - nearer.left);
            const auto texel_u = [&](int32_t x) {
                return walk.shown(
                    nearer.left_u, texel_step(nearer.right_u - nearer.left_u), x - nearer.left
                );
            };
            const auto texel_v = [&](int32_t x) {
                return walk.shown(
                    nearer.left_v, texel_step(nearer.right_v - nearer.left_v), x - nearer.left
                );
            };
            uint8_t* const shown = shows.data() + static_cast<size_t>(y - top) * stride;
            for (int32_t x = from; x < to; ++x) {
                const uint8_t over = nearer_depth(x);
                const uint8_t under = depth(x);
                if (over < under || (over == under && !hole.shows_equal))
                    continue;
                if (leaves_out && leaves_out_texel(hole, texel_u(x), texel_v(x)))
                    continue;
                shown[x - bounds.min_x] = 1;
            }
        }
    }
}

/// Keeps of the triangles vertices_ and indices_ hold the parts inside the
/// pieces a polygon was cut into, the vertices on the cuts taken in
/// proportion along the edges. The polygon has one shade.
///
/// @param surface the canvas the polygon is drawn on
/// @param polygon the cut polygon
void Emitter::keep_in_pieces(const Canvas& surface, const Polygon& polygon) {
    auto& kept = hole_vertices_;
    auto& kept_indices = hole_indices_;
    auto& part = hole_rest_;
    auto& next = hole_inner_;
    kept.clear();
    kept_indices.clear();
    const auto pieces = std::span(s_.cut_pieces).subspan(polygon.first_piece, polygon.piece_count);
    for (size_t t = 0; t + 2 < indices_.size(); t += 3)
        for (const CutPiece& piece : pieces) {
            const auto points =
                std::span(s_.cut_points).subspan(piece.first_point, piece.point_count);
            const auto placed = [&](size_t k) {
                const CutPoint& point = points[k % points.size()];
                return PlanePoint{
                    place_x(surface.origin_x, point.x + corner_shift_),
                    place_y(surface.origin_y, point.y + corner_shift_)
                };
            };
            part.assign(
                {vertices_[indices_[t]], vertices_[indices_[t + 1]], vertices_[indices_[t + 2]]}
            );
            for (size_t k = 0; k < points.size() && part.size() >= 3; ++k) {
                const PlanePoint from = placed(k);
                const PlanePoint to = placed(k + 1);
                const auto side = [&](const card::Vertex& at) {
                    return (to.x - from.x) * (at.y - from.y) - (to.y - from.y) * (at.x - from.x);
                };
                next.clear();
                for (size_t m = 0; m < part.size(); ++m) {
                    const card::Vertex& here = part[m];
                    const card::Vertex& after = part[(m + 1) % part.size()];
                    const double here_side = side(here);
                    const double after_side = side(after);
                    if (here_side >= 0.0)
                        next.push_back(here);
                    if ((here_side >= 0.0) != (after_side >= 0.0)) {
                        const auto along = static_cast<float>(here_side / (here_side - after_side));
                        next.push_back(mix_shaded({here, 0.0F}, {after, 0.0F}, along).vertex);
                    }
                }
                part.swap(next);
            }
            if (part.size() < 3)
                continue;
            const auto base = static_cast<card::Index>(kept.size());
            kept.insert(kept.end(), part.begin(), part.end());
            for (card::Index k = 1; k + 1 < part.size(); ++k)
                kept_indices.insert(kept_indices.end(), {base, base + k, base + k + 1});
        }
    const float shade = vertex_shades_.empty() ? 0.0F : vertex_shades_.front();
    vertices_.swap(kept);
    indices_.swap(kept_indices);
    vertex_shades_.assign(vertices_.size(), shade);
}

/// Emits the pieces a polygon keeps where polygons that clear lie over it
/// (cut_under_clearing), each a fan from its first corner; a polygon with
/// none left draws nothing.
///
/// @param surface the canvas the polygon is drawn on
/// @param polygon the cut polygon
/// @param placed where its frame lies on its page, for a textured polygon
void Emitter::emit_cut_polygon(
    const Canvas& surface, const Polygon& polygon, const PlacedFrame& placed, bool banded
) {
    vertices_.clear();
    vertex_shades_.clear();
    indices_.clear();
    const uint32_t end_piece = std::min(
        polygon.first_piece + polygon.piece_count, static_cast<uint32_t>(s_.cut_pieces.size())
    );
    for (uint32_t p = polygon.first_piece; p < end_piece; ++p) {
        const CutPiece& piece = s_.cut_pieces[p];
        const auto first = static_cast<card::Index>(vertices_.size());
        for (uint32_t k = 0; k < piece.point_count; ++k) {
            const CutPoint& point = s_.cut_points[piece.first_point + k];
            vertices_.push_back(body_vertex(
                surface,
                polygon,
                placed,
                point.x,
                point.y,
                point.u,
                point.v,
                corner_colour(point.colour, point.shade)
            ));
            vertex_shades_.push_back(point.shade);
        }
        for (uint32_t k = 1; k + 1 < piece.point_count; ++k) {
            indices_.push_back(first);
            indices_.push_back(first + k);
            indices_.push_back(first + k + 1);
        }
    }
    if (indices_.empty())
        return;
    if (polygon.split_rows && polygon.texture == nullptr)
        split_at_rows();
    if (banded) {
        renderer_model_shading::BandRows bands{};
        (void)shade_rows_of(polygon, bands);
        bool opaque = !has_keyed_texels(*polygon.texture, polygon.texel_key);
        for (uint32_t p = polygon.first_piece; p < end_piece && opaque; ++p) {
            const CutPiece& piece = s_.cut_pieces[p];
            for (uint32_t k = 0; k < piece.point_count; ++k)
                opaque = opaque && s_.cut_points[piece.first_point + k].colour.alpha >= 1.0F;
        }
        append_row_bands(surface, polygon, opaque && bands.first != bands.last);
    } else {
        append_body(surface, polygon, placed.page);
    }
    ++counts_.polygons;
    if (polygon.underwater && !banded)
        lift_under_water(surface, impl_.colours_of(polygon.colour_set).gamma);
}

/// Makes the vertex of a point of a polygon's body: placed on the surface,
/// its colour halved where the polygon is under water, unless it is lit above
/// its own colours (append_body), and its place on the polygon's frame turned
/// into a place on the frame's page.
///
/// @param surface the canvas the polygon is drawn on
/// @param polygon the polygon
/// @param placed where its frame lies on its page, for a textured polygon
/// @param x the point across, in frame pixels at zoom 1
/// @param y the point down
/// @param u where on the frame it lies across, 0 to 1
/// @param v where down
/// @param colour its colour
/// @return the vertex
card::Vertex Emitter::body_vertex(
    const Canvas& surface,
    const Polygon& polygon,
    const PlacedFrame& placed,
    double x,
    double y,
    double u,
    double v,
    const card::Colour& colour
) const {
    card::Vertex vertex;
    // A frame places the corner from the view. A photo tile places the
    // whole photo's corner, the map shift added before the conversion to
    // float, then subtracts the tile's draw origin.
    if (!whole_photo_tile_) {
        vertex.x = surface.origin_x + static_cast<float>(x + corner_shift_) * scale_;
        vertex.y = surface.origin_y + static_cast<float>(y + corner_shift_) * scale_;
    } else {
        vertex.x = place_x(surface.origin_x, x + corner_shift_);
        vertex.y = place_y(surface.origin_y, y + corner_shift_);
    }
    vertex.colour = colour;
    if (polygon.underwater && !polygon.over_lit) {
        vertex.colour.red *= half_colour;
        vertex.colour.green *= half_colour;
        vertex.colour.blue *= half_colour;
    }
    if (pictured(polygon) && polygon.own_coordinates) {
        // A place on the whole of the picture, held inside it already.
        const auto page = static_cast<float>(placed.page_size);
        vertex.u = (static_cast<float>(placed.rect.x) +
                    static_cast<float>(u) * static_cast<float>(placed.rect.width)) /
                   page;
        vertex.v = (static_cast<float>(placed.rect.y) +
                    static_cast<float>(v) * static_cast<float>(placed.rect.height)) /
                   page;
    } else if (pictured(polygon)) {
        const auto page = static_cast<float>(placed.page_size);
        // Read by filter, the far corners stay at the last texels' centres.
        const float inset =
            whole_scale_ ? static_cast<float>(in_.policy.texture_inset) : 2.0F * texel_offset_;
        vertex.u = (static_cast<float>(placed.rect.x) + texel_offset_ +
                    static_cast<float>(u) * (static_cast<float>(placed.rect.width) - inset)) /
                   page;
        vertex.v = (static_cast<float>(placed.rect.y) + texel_offset_ +
                    static_cast<float>(v) * (static_cast<float>(placed.rect.height) - inset)) /
                   page;
    } else if (placed.page != card::PageHandle{}) {
        // A constant point between the plateau's texel centres stays white
        // with nearest or linear sampling, including clipped polygons.
        const auto page = static_cast<float>(placed.page_size);
        vertex.u = (static_cast<float>(placed.rect.x) +
                    static_cast<float>(placed.rect.width) * texel_centre) /
                   page;
        vertex.v = (static_cast<float>(placed.rect.y) +
                    static_cast<float>(placed.rect.height) * texel_centre) /
                   page;
    }
    return vertex;
}

/// Adds the blue table's lift once over the halved body just appended,
/// whose vertices and indices vertices_ and indices_ still hold.
///
/// @param surface the canvas the body was drawn on
/// @param gamma the display gamma of the body's colours
void Emitter::lift_under_water(const Canvas& surface, float gamma) {
    if (!ensure_solid_page())
        return;
    const card::Colour lift{
        0.0F, 0.0F, level(oa::present::gamma_channel(underwater_blue_lift, gamma)), 1.0F
    };
    for (card::Vertex& vertex : vertices_) {
        vertex.colour = lift;
        vertex.u = texel_centre;
        vertex.v = texel_centre;
    }
    append(surface, impl_.solid_page, card::Blend::additive, vertices_, indices_);
}

void Emitter::emit_polygons(const Canvas& surface, size_t first, size_t end) {
    body_page_.reset();
    body_white_ = {};
    body_white_checked_ = false;
    // Ahead of its place, a draw with no batches yet cannot see the page the
    // frame's last batch is on: it begins on its own first picture's page,
    // which its place checks.
    const bool entered = ahead_ != nullptr && in_.share_solid_materials && frame_.batches.empty();
    if (in_.share_solid_materials && !frame_.batches.empty())
        prefer_body_page(frame_.batches.back().page);
    else if (entered)
        prefer_body_page(ahead_->enters_on);
    if (in_.share_solid_materials && !body_page_)
        for (const auto& polygon : s_.polygons)
            if (pictured(polygon)) {
                PlacedFrame placed;
                renderer_model_shading::BandRows rows{};
                if (polygon.indexed_shading ? shade_rows_of(polygon, rows) &&
                                                  place_shaded_texture(polygon, rows.first, placed)
                                            : place_texture(polygon, polygon.bright, placed))
                    prefer_body_page(placed.page);
                break;
            }
    // Which page that is matters only to a polygon drawn from it before one
    // that has a page of its own.
    entry_unread_ = entered;
    for (size_t index = first; index < std::min(end, s_.polygons.size()); ++index)
        emit_polygon(surface, s_.polygons[index]);
}

void Emitter::emit_outline(const Canvas& surface) {
    if (s_.outline_runs.empty())
        return;
    // Zoomed out, a run of map pixels spans less than a screen pixel and
    // could fall between pixel centres, leaving a nanoframe barely begun
    // with nothing on screen: each run is then drawn at least a screen
    // pixel across and down.
    const float least = scale_ < 1.0F ? 1.0F : 0.0F;
    for (const OutlineRun& run : s_.outline_runs) {
        float x0 = 0.0F;
        float y0 = 0.0F;
        float x1 = 0.0F;
        float y1 = 0.0F;
        if (!whole_photo_tile_) {
            x0 = surface.origin_x + static_cast<float>(run.x) * scale_;
            y0 = surface.origin_y + static_cast<float>(run.y) * scale_;
            x1 = std::max(
                surface.origin_x + static_cast<float>(run.x + run.width) * scale_, x0 + least
            );
            y1 = std::max(surface.origin_y + static_cast<float>(run.y + 1) * scale_, y0 + least);
        } else {
            x0 = place_x(surface.origin_x, run.x);
            y0 = place_y(surface.origin_y, run.y);
            x1 = std::max(
                place_x(surface.origin_x, static_cast<double>(run.x) + run.width), x0 + least
            );
            y1 = std::max(place_y(surface.origin_y, static_cast<double>(run.y) + 1), y0 + least);
        }
        vertices_.clear();
        for (const auto& [x, y] :
             {std::pair{x0, y0}, std::pair{x1, y0}, std::pair{x1, y1}, std::pair{x0, y1}}) {
            card::Vertex vertex;
            vertex.x = x;
            vertex.y = y;
            vertex.colour = run.colour;
            vertices_.push_back(vertex);
        }
        constexpr std::array<card::Index, 6> quad{0, 1, 2, 0, 2, 3};
        append(surface, {}, card::Blend::alpha, vertices_, quad);
    }
    s_.outline_runs.clear();
}

void Emitter::emit_silhouettes(
    const Canvas& surface, card::Blend blend, const card::Colour& shade
) {
    if (!ensure_solid_page())
        return;
    for (const Polygon& polygon : s_.polygons) {
        // The image's pixels of the key cast no shadow.
        if (polygon.corner_count < 3 || polygon.clears)
            continue;
        const std::span<const Corner> corners(
            s_.corners.data() + polygon.first_corner, polygon.corner_count
        );
        if (winding(corners) <= 0)
            continue;
        vertices_.clear();
        for (const Corner& corner : corners) {
            card::Vertex vertex;
            if (!whole_photo_tile_) {
                vertex.x = surface.origin_x + static_cast<float>(corner.x) * scale_;
                vertex.y = surface.origin_y + static_cast<float>(corner.y) * scale_;
            } else {
                vertex.x = place_x(surface.origin_x, corner.x);
                vertex.y = place_y(surface.origin_y, corner.y);
            }
            vertex.colour = shade;
            vertex.u = texel_centre;
            vertex.v = texel_centre;
            vertices_.push_back(vertex);
        }
        indices_.clear();
        for (uint32_t k = 1; k + 1 < polygon.corner_count; ++k) {
            indices_.push_back(0);
            indices_.push_back(k);
            indices_.push_back(k + 1);
        }
        append(surface, impl_.solid_page, blend, vertices_, indices_);
        ++counts_.shadows;
    }
}

// ---------------------------------------------------------------------------
// The kinds

bool Emitter::body_visible(const MeshDraw& drawn, const Canvas& surface) const noexcept {
    if (!surface.scissored || surface.scissor.width <= 0 || surface.scissor.height <= 0 ||
        !(scale_ > 0) || !std::isfinite(scale_) || (in_.vertex_heights && drawn.floats))
        return true;
    int32_t left = std::numeric_limits<int32_t>::max(), top = left;
    int32_t right = std::numeric_limits<int32_t>::lowest(), bottom = right;
    bool any{}, shimmer{};
    const auto include = [&](const MeshDraw& part, const Placement& image) {
        const auto placed_flat = flat_placement(part);
        for (const auto& piece : oa::present::scene::pieces_of(*in_.draws, part)) {
            if ((piece.flags & piece_visible) == 0)
                continue;
            for (const auto& point : piece.points) {
                if (in_.water_shimmer > 0 &&
                    point.y / 65536.0F + part.position.y / 65536.0F < in_.water_sea_level)
                    shimmer = true;
                // Cached and moving pieces use different whole-pixel
                // projections. Their union bounds either path and its cuts.
                for (const auto& placement : {image, placed_flat}) {
                    const auto placed = place_vertex(point, placement);
                    left = std::min(left, placed.x);
                    top = std::min(top, placed.y);
                    right = std::max(right, placed.x);
                    bottom = std::max(bottom, placed.y);
                    any = true;
                }
            }
        }
    };
    const auto x = signed_high_word(wrap_sub(drawn.position.x, camera_x_));
    const auto y = signed_high_word(wrap_sub(drawn.position.z, camera_z_)) -
                   (signed_high_word(drawn.position.y) >> 1);
    include(drawn, {false, x, y, 0, 0, 0, 0, vertex_depth_base(drawn)});
    for (const MeshDraw& child : drawn.carried) {
        if (child.model == nullptr)
            continue;
        const auto dx = wrap_sub(child.position.x, drawn.position.x);
        const auto dy = wrap_sub(child.position.y, drawn.position.y);
        const auto dz = wrap_sub(child.position.z, drawn.position.z);
        include(
            child,
            {false,
             x + signed_high_word(dx),
             y + signed_high_word(dz) - (signed_high_word(dy) >> 1),
             signed_high_word(dy),
             0,
             0,
             0,
             vertex_depth_base(child)}
        );
    }
    if (!any || shimmer)
        return true;
    // Outlines can extend a game pixel beyond a face, and below zoom one
    // occupy at least one target pixel. Leave room on both sides of an edge.
    constexpr float margin_pixels = 2.0F;
    const float margin = margin_pixels * std::max(1.0F, scale_);
    const float clip_left = float(surface.scissor.x), clip_top = float(surface.scissor.y);
    const float clip_right = clip_left + float(surface.scissor.width);
    const float clip_bottom = clip_top + float(surface.scissor.height);
    return place_x(surface.origin_x, right) + margin >= clip_left &&
           place_y(surface.origin_y, bottom) + margin >= clip_top &&
           place_x(surface.origin_x, left) - margin <= clip_right &&
           place_y(surface.origin_y, top) - margin <= clip_bottom;
}

void Emitter::draw_model(const MeshDraw& drawn) {
    // A feature draws only over the map the view shows.
    if (drawn.on_map && !map_shown())
        return;
    const Canvas canvas = body_canvas(drawn);
    if (drawn.model == nullptr || !drawn.drawn)
        return;
    // Earlier bodies also advance the frame's texture-strip budget. Keep
    // that crossover unchanged: omitting them before it would give later
    // visible quads strips where the ordinary frame uses two triangles.
    const bool strip_budget_exhausted = !strip_budget_left();
    if ((strip_budget_exhausted || drawn.layered) && !body_visible(drawn, canvas))
        return;
    const gw::ModelMesh* mesh = mesh_of(drawn);
    if (mesh == nullptr)
        return;
    const auto* prior_mesh = mesh;
    if (!drawn.layered)
        mesh = &body_mesh(drawn, *mesh);
    body_lod_mesh_ = mesh != prior_mesh ? mesh : nullptr;
    if (!drawn.layered && (body_image(drawn, canvas) || scenery_image(drawn)))
        return;
    const BodyEmission emission{
        body_lod_counts_,
        frame_,
        frame_.indices.size(),
        mesh != prior_mesh,
        false,
        !drawn.on_map && !drawn.scenery
    };
    if (!take_prepared(drawn, *mesh))
        gather_model(drawn, *mesh);
    if (mixes_layers(drawn)) {
        blend_layers(
            canvas,
            drawn.opacity ? oa::present::blend_strength(*drawn.opacity, in_.blend_steps)
                          : half_alpha
        );
        return;
    }
    if (laid_down_whole(drawn))
        blend_layers(canvas, half_alpha);
    else
        emit_polygons(canvas);
    emit_outline(canvas);
}

void Emitter::gather_model(const MeshDraw& drawn, const gw::ModelMesh& mesh) {
    refuse_ahead();
    s_.corners.clear();
    s_.polygons.clear();
    s_.cut_pieces.clear();
    s_.cut_points.clear();
    s_.holes.clear();
    s_.hole_points.clear();
    s_.outline_runs.clear();
    const int32_t image_x = signed_high_word(wrap_sub(drawn.position.x, camera_x_));
    const int32_t unit_y = signed_high_word(wrap_sub(drawn.position.z, camera_z_)) -
                           (signed_high_word(drawn.position.y) >> 1);
    const int32_t base = vertex_depth_base(drawn);
    const float body_alpha = drawn.translucent && !laid_down_whole(drawn) ? half_alpha : 1.0F;
    const Shading image_shading = drawn.lit ? Shading::rows : Shading::none;
    const Placement image_placement{false, image_x, unit_y, 0, 0, 0, 0, base};
    ++counts_.units;
    if (drawn.layered) {
        gather_layers(drawn, mesh, image_placement);
        return;
    }
    if (!has_picture(drawn)) {
        // No cached image: every visible piece flat, as draw_model draws it.
        add_unit_pieces(
            drawn,
            mesh,
            flat_placement(drawn),
            true,
            true,
            drawn.still,
            Shading::none,
            1.0F,
            every_texel
        );
        return;
    }
    if (!has_deep_picture(drawn)) {
        // The image's cached pieces, blended whole when translucent; the
        // moving pieces flat over it; then the carried units flat.
        add_unit_pieces(
            drawn,
            mesh,
            image_placement,
            true,
            false,
            true,
            image_shading,
            body_alpha,
            in_.policy.texture_key
        );
        cut_under_clearing(0, s_.polygons.size());
        add_unit_pieces(
            drawn,
            mesh,
            flat_placement(drawn),
            false,
            true,
            drawn.still,
            Shading::none,
            1.0F,
            every_texel
        );
        for (const MeshDraw& child : drawn.carried) {
            const gw::ModelMesh* carried_mesh = mesh_of(child);
            if (carried_mesh == nullptr)
                continue;
            ++counts_.carried;
            add_unit_pieces(
                child,
                *carried_mesh,
                flat_placement(child),
                true,
                true,
                drawn.still,
                Shading::none,
                1.0F,
                every_texel
            );
        }
        return;
    }
    // A depth image: the image's pieces, the moving pieces drawn again over
    // it and the carried units composed into it are one picture whose depth
    // plane the order of its polygons stands in for (order_as_depth_plane),
    // with holes in each polygon where it lies under one drawn before it
    // (cut_under_nearer).
    if (drawn.build) {
        // An unfinished unit's image holds every piece; a mobile one draws
        // them again with the running frames, unless its moving pieces wait
        // for it to be built as a building's do.
        const bool framed = drawn.structure || in_.moving_pieces_once_built;
        add_unit_pieces(
            drawn,
            mesh,
            image_placement,
            true,
            true,
            framed,
            image_shading,
            body_alpha,
            in_.policy.texture_key
        );
        if (framed)
            apply_nanoframe(0, drawn, image_placement);
    } else {
        add_unit_pieces(
            drawn,
            mesh,
            image_placement,
            true,
            false,
            true,
            image_shading,
            body_alpha,
            in_.policy.texture_key
        );
        add_unit_pieces(
            drawn,
            mesh,
            image_placement,
            false,
            true,
            false,
            Shading::none,
            body_alpha,
            in_.policy.texture_key
        );
    }
    for (const MeshDraw& child : drawn.carried) {
        const gw::ModelMesh* carried_mesh = mesh_of(child);
        if (carried_mesh == nullptr)
            continue;
        ++counts_.carried;
        const int32_t cx = wrap_sub(child.position.x, drawn.position.x);
        const int32_t cy = wrap_sub(child.position.y, drawn.position.y);
        const int32_t cz = wrap_sub(child.position.z, drawn.position.z);
        const Placement composed{
            false,
            image_x + signed_high_word(cx),
            unit_y + signed_high_word(cz) - (signed_high_word(cy) >> 1),
            signed_high_word(cy),
            0,
            0,
            0,
            vertex_depth_base(child)
        };
        const size_t first_polygon = s_.polygons.size();
        add_unit_pieces(
            child,
            *carried_mesh,
            composed,
            true,
            true,
            true,
            child.lit ? Shading::rows : Shading::none,
            body_alpha,
            in_.policy.texture_key
        );
        apply_nanoframe(first_polygon, child, composed);
    }
    const int32_t lift = in_.draws->view.sea_level - signed_high_word(drawn.position.y);
    apply_water_and_digger(
        0, lift > 0 ? int32_t{static_cast<uint8_t>(lift + base)} : -1, drawn.own, drawn.digger
    );
    cut_under_nearer(depth_plane_cuts());
    cut_under_clearing(0, s_.polygons.size());
}

void Emitter::gather_layers(
    const MeshDraw& drawn, const gw::ModelMesh& mesh, const Placement& placement
) {
    const Shading shading = drawn.lit ? Shading::rows : Shading::none;
    const auto add = [&](bool cached, bool first_frame) {
        add_unit_pieces(
            drawn,
            mesh,
            placement,
            cached,
            !cached,
            first_frame,
            shading,
            1.0F,
            in_.policy.texture_key
        );
    };
    add(true, drawn.piece_still);
    add(false, false);
    cut_under_nearer(depth_plane_cuts());
    cut_under_clearing(0, s_.polygons.size());
    // One of these alone, in this order: a dying unit shows no water line,
    // and a digger's lower part shows once the sea covers it.
    const int32_t under_sea = in_.draws->view.sea_level - signed_high_word(drawn.position.y);
    if (drawn.silhouette)
        for (Polygon& polygon : s_.polygons)
            recolour(polygon, Recolour::solid, *drawn.silhouette);
    else if (under_sea > 0)
        split_at_depth(static_cast<uint8_t>(under_sea + placement.depth_base), false);
    else if (drawn.digger)
        split_at_depth(oa::present::scene::digger_clip_depth, true);
}

void Emitter::recolour(Polygon& polygon, Recolour look, uint8_t solid) {
    const StageColours& colours = impl_.colours_of(polygon.colour_set);
    if (look == Recolour::blue && colours.blue.empty()) {
        polygon.underwater = true;
        return;
    }
    polygon.recolour = look;
    polygon.solid = solid;
    // A pack's picture goes under water as a texture does (place_texture).
    if (polygon.texture != nullptr || (look == Recolour::blue && polygon.colours != nullptr))
        return;
    // One index over a pack's picture fills the polygon with it.
    polygon.colours = nullptr;
    polygon.over_lit = false;
    const uint8_t index = look == Recolour::solid ? solid : colours.blue[polygon.flat_colour];
    const card::Colour colour = palette_colour(colours.palette, colours.gamma, index, 1.0F);
    for (uint32_t k = 0; k < polygon.corner_count; ++k)
        s_.corners[polygon.first_corner + k].colour = colour;
    if (!polygon.cut)
        return;
    for (const CutPiece& piece :
         std::span(s_.cut_pieces).subspan(polygon.first_piece, polygon.piece_count))
        for (CutPoint& point :
             std::span(s_.cut_points).subspan(piece.first_point, piece.point_count))
            point.colour = colour;
}

void Emitter::split_at_depth(int32_t threshold, bool leave_out) {
    // The plane holds a height floored, so what lies under a line a whole
    // height above the threshold is at it or below.
    const double line = threshold + 1;
    auto& faces = s_.plane_order.faces;
    auto& face_points = s_.plane_order.face_points;
    auto& result = s_.plane_order.ordered;
    auto& above = s_.cut_kept;
    auto& below = s_.cut_clears;
    const auto keep_level = [&](std::span<const CutPoint> piece,
                                const DepthFace& face,
                                const Corner& origin,
                                bool upper,
                                std::vector<std::vector<CutPoint>>& kept) {
        const auto level = [&](const CutPoint& point) {
            const double height = depth_on(face, {point.x - origin.x, point.y - origin.y}) - line;
            return upper ? height : -height;
        };
        std::vector<CutPoint> part;
        for (size_t m = 0; m < piece.size(); ++m) {
            const CutPoint& here = piece[m];
            const CutPoint& next = piece[(m + 1) % piece.size()];
            const double here_level = level(here);
            const double next_level = level(next);
            if (here_level >= 0.0)
                part.push_back(here);
            if ((here_level >= 0.0) != (next_level >= 0.0))
                part.push_back(
                    cut_point_between(here, next, here_level / (here_level - next_level))
                );
        }
        if (part.size() >= 3 && twice_cut_area(part) >= 2.0 * least_shared_area)
            kept.push_back(std::move(part));
    };
    result.clear();
    for (const Polygon& polygon : s_.polygons) {
        const std::span<const Corner> corners(
            s_.corners.data() + polygon.first_corner, polygon.corner_count
        );
        if (polygon.corner_count < 3 || winding(corners) <= 0)
            continue;
        const auto [lowest, highest] = std::ranges::minmax(corners, {}, &Corner::depth);
        if (lowest.depth >= line) {
            result.push_back(polygon);
            continue;
        }
        if (highest.depth < line) {
            if (!leave_out)
                recolour(result.emplace_back(polygon), Recolour::blue, 0);
            continue;
        }
        const Corner origin = corners.front();
        faces.clear();
        face_points.clear();
        depth_faces(corners, origin, faces, face_points);
        pieces_of(polygon, s_.cut_left);
        above.clear();
        below.clear();
        for (const DepthFace& face : faces)
            for (const std::vector<CutPoint>& piece : s_.cut_left) {
                s_.cut_rest = piece;
                for (uint32_t k = 0; faces.size() > 1 && k < face.point_count; ++k) {
                    const PlanePoint& from = face_points[face.first_point + k];
                    const PlanePoint& to =
                        face_points[face.first_point + (k + 1) % face.point_count];
                    keep_side(
                        s_.cut_rest,
                        {from.x + origin.x, from.y + origin.y},
                        {to.x + origin.x, to.y + origin.y},
                        true,
                        s_.cut_side
                    );
                    s_.cut_rest.swap(s_.cut_side);
                }
                keep_level(s_.cut_rest, face, origin, true, above);
                if (!leave_out)
                    keep_level(s_.cut_rest, face, origin, false, below);
            }
        if (!above.empty())
            keep_pieces(result.emplace_back(polygon), above);
        if (!below.empty()) {
            // The two parts have corners of their own, for their colours.
            Polygon& under = result.emplace_back(polygon);
            keep_pieces(under, below);
            under.first_corner = static_cast<uint32_t>(s_.corners.size());
            for (uint32_t k = 0; k < polygon.corner_count; ++k)
                s_.corners.push_back(Corner{s_.corners[polygon.first_corner + k]});
            recolour(under, Recolour::blue, 0);
        }
    }
    s_.polygons.swap(result);
}

int32_t Emitter::face_row(
    const gw::ModelMesh& mesh, const gw::MeshPrimitive& run, std::span<const FixedVector3> points
) const {
    if (uint64_t{run.first_vertex} + 3 > mesh.source_vertex.size())
        return oa::present::scene::unlit_shade;
    return gw::face_shade_row(
               points,
               {mesh.source_vertex[run.first_vertex],
                mesh.source_vertex[run.first_vertex + 1],
                mesh.source_vertex[run.first_vertex + 2]},
               in_.policy
    )
        .value_or(oa::present::scene::unlit_shade);
}

bool Emitter::ensure_layer_target() {
    refuse_ahead();
    const auto width = static_cast<uint32_t>(std::max(scissor_.width, 1));
    const auto height = static_cast<uint32_t>(std::max(scissor_.height, 1));
    const uint32_t asked = std::max(view_.target_factor, 1U);
    if (impl_.layer_target != card::TargetHandle{} &&
        (impl_.layer_width != width || impl_.layer_height != height || impl_.layer_asked != asked ||
         !executor_.target_alive(impl_.layer_target))) {
        executor_.destroy_target(impl_.layer_target);
        impl_.layer_target = {};
    }
    if (impl_.layer_target != card::TargetHandle{})
        return true;
    // Without a word from the machine the target takes the room it needs, as
    // the battlefield's own did.
    const auto& room = impl_.body_image_growth;
    const auto allowed = [&](uint32_t factor) {
        // The halves such a target is made with add under a third.
        const size_t bytes = size_t{width} * factor * height * factor * size_t{card::texel_bytes};
        return factor == 1 || room.allow == nullptr || room.allow(room.context, bytes + bytes / 3);
    };
    uint32_t factor = asked;
    while (true) {
        if (allowed(factor))
            impl_.layer_target = executor_.create_target(width, height, factor);
        if (impl_.layer_target != card::TargetHandle{})
            break;
        if (factor == 1) {
            error_ = "model stage: cannot make the layer target: " + executor_.error();
            return false;
        }
        factor /= 2;
    }
    ++counts_.target_creations;
    impl_.layer_width = width;
    impl_.layer_height = height;
    impl_.layer_asked = asked;
    impl_.layer_factor = factor;
    return true;
}

void Emitter::blend_layers(const Canvas& surface, float share) {
    refuse_ahead();
    if (!ensure_layer_target())
        return;
    const Canvas layer{
        impl_.layer_target, false, {}, pan_x_, pan_y_, static_cast<float>(impl_.layer_factor)
    };
    const auto second = std::ranges::find_if(s_.polygons, in_second_layer);
    const auto boundary = static_cast<size_t>(second - s_.polygons.begin());
    for (const auto& [first, end] :
         {std::pair{size_t{0}, boundary}, std::pair{boundary, s_.polygons.size()}}) {
        if (first == end)
            continue;
        card::Batch clear;
        clear.operation = card::Operation::clear;
        clear.target = impl_.layer_target;
        clear.colour = {0.0F, 0.0F, 0.0F, 0.0F};
        frame_.batches.push_back(clear);
        emit_polygons(layer, first, end);
        card::Batch compose;
        compose.operation = card::Operation::resolve;
        compose.target = surface.target;
        compose.source = impl_.layer_target;
        compose.destination = scissor_;
        compose.blend = card::Blend::alpha_premultiplied;
        compose.opacity = share;
        compose.scissored = true;
        compose.scissor = surface.scissored ? surface.scissor : scissor_;
        frame_.batches.push_back(compose);
        ++counts_.blended_layers;
    }
}

PlaneCuts Emitter::depth_plane_cuts() {
    mark_row_polygons();
    if (prepared_ == nullptr)
        return order_as_depth_plane(
            s_.corners, s_.polygons, s_.plane_order, impl_.kept_plane_orders, impl_.body_lod_enabled
        );
    if (s_.polygons.empty())
        return {};
    // On a drawing thread the kept orders are only read; a shape they lack
    // is ordered here, as order_as_depth_plane orders it, and kept as the
    // draw is emitted. The first thread to meet the shape orders it for the
    // frame's other draws of it; a draw that meets it while that thread is
    // still at it orders it alone, which is no slower than waiting.
    auto& shape = prepared_->order_shape;
    const uint64_t digest = polygon_shape(s_.corners, s_.polygons, shape, impl_.body_lod_enabled);
    if (const KeptPlaneOrder* kept = impl_.kept_plane_orders.peek(digest, shape))
        return ordered_plane_cuts(*kept, s_.corners, s_.polygons, s_.plane_order);
    const auto [found, claimed] = impl_.found_plane_orders.find_or_claim(digest, shape);
    if (claimed) {
        find_plane_order(s_.corners, s_.polygons, s_.plane_order, found->order.order);
        find_plane_cuts(s_.corners, s_.polygons, s_.plane_order, found->order);
        found->complete.store(true, std::memory_order_release);
    }
    if (found->complete.load(std::memory_order_acquire)) {
        prepared_->found = found;
        return ordered_plane_cuts(found->order, s_.corners, s_.polygons, s_.plane_order);
    }
    find_plane_order(s_.corners, s_.polygons, s_.plane_order, prepared_->order.order);
    find_plane_cuts(s_.corners, s_.polygons, s_.plane_order, prepared_->order);
    prepared_->order_found = true;
    prepared_->order_digest = digest;
    return ordered_plane_cuts(prepared_->order, s_.corners, s_.polygons, s_.plane_order);
}

bool Emitter::prepare_start(const MeshDraw& drawn, PreparedModelDraw& prepared) {
    prepared.gathered = false;
    prepared.kept = false;
    prepared.hidden = false;
    prepared.found = nullptr;
    prepared.order_found = false;
    prepared.draw = nullptr;
    // The distance bodies choose a mesh by the frame's own state, and a
    // ship's reflections need its vertices' heights, which the list's
    // order hands to each draw: those draws gather as they are emitted.
    if (impl_.body_lod_enabled || in_.vertex_heights != nullptr || in_.draws == nullptr ||
        (drawn.on_map && !map_shown()))
        return false;
    if (drawn.model == nullptr || !drawn.drawn || drawn.floats)
        return false;
    // The meshes are made here, before the threads read the stage's meshes.
    const gw::ModelMesh* mesh = mesh_of(drawn);
    if (mesh == nullptr)
        return false;
    for (const MeshDraw& child : drawn.carried)
        (void)mesh_of(child);
    prepared.frame = impl_.frame;
    prepared.draw = &drawn;
    prepared.mesh = mesh;
    return true;
}

void Emitter::gather_prepared(const MeshDraw& drawn) {
    PreparedModelDraw& prepared = *prepared_;
    const ModelStageCounts before = counts_;
    gather_model(drawn, *prepared.mesh);
    prepared.polygons.swap_with(s_);
    prepared.units = counts_.units - before.units;
    prepared.carried = counts_.carried - before.carried;
    prepared.cleared_regions = counts_.cleared_regions - before.cleared_regions;
    prepared.gathered = true;
}

bool Emitter::take_prepared(const MeshDraw& drawn, const gw::ModelMesh& mesh) {
    if (prepared_ != nullptr || in_.draws == nullptr || in_.vertex_heights != nullptr ||
        impl_.body_lod_enabled)
        return false;
    const auto& meshes = in_.draws->meshes;
    const std::less<const MeshDraw*> before;
    if (meshes.empty() || before(&drawn, meshes.data()) ||
        !before(&drawn, meshes.data() + meshes.size()))
        return false;
    const auto index = static_cast<size_t>(&drawn - meshes.data());
    if (index >= impl_.prepared.size())
        return false;
    PreparedModelDraw& prepared = impl_.prepared[index];
    if (!prepared.gathered || prepared.frame != impl_.frame || prepared.draw != &drawn ||
        prepared.mesh != &mesh)
        return false;
    prepared.gathered = false;
    // What the emission reads of the gathering, as gather_model leaves it.
    prepared.polygons.swap_with(s_);
    counts_.units += prepared.units;
    counts_.carried += prepared.carried;
    counts_.cleared_regions += prepared.cleared_regions;
    if (ahead_ != nullptr) {
        ahead_->prepared = &prepared;
        return true;
    }
    keep_orders(impl_, prepared, counts_);
    return true;
}

namespace {

/// Returns the picture a projectile's face shows: the running one of a
/// sequence, the first of a sequence with a picture for each team.
const FacePicture* running_picture(const MeshFace& face, uint8_t) {
    const FacePicture* picture = face.picture;
    if ((face.flags & oa::present::scene::face_animated) != 0) {
        const size_t index = face.cursor != nullptr ? face.cursor->frame_index : 0;
        picture = index < face.sequence.size() ? &face.sequence[index] : nullptr;
    }
    return picture != nullptr && picture->indices != nullptr ? picture : nullptr;
}

/// Returns the picture a debris piece's face shows: the running one, the
/// team colour's of a sequence with a picture for each team.
const FacePicture* team_picture(const MeshFace& face, uint8_t team) {
    if ((face.flags & oa::present::scene::face_animated) == 0 || face.cursor != nullptr)
        return running_picture(face, team);
    const FacePicture* picture = team < face.sequence.size() ? &face.sequence[team] : nullptr;
    return picture != nullptr && picture->indices != nullptr ? picture : nullptr;
}

} // namespace

void Emitter::draw_projectile(const ProjectileDraw& shot) {
    if (shot.body.object == nullptr)
        return;
    ++counts_.projectiles;
    s_.corners.clear();
    s_.polygons.clear();
    const auto place_object = [&](const oa::present::scene::ObjectPart& part) {
        impl_.projected.clear();
        impl_.points.clear();
        for (const FixedVector3& v : part.object->vertices) {
            const FixedVector3 p = turned({wrap_sub(0, v.x), v.y, wrap_sub(0, v.z)}, part.turn);
            if (in_.water_shimmer > 0)
                impl_.points.push_back({0, wrap_add(p.y, shot.position.y), 0});
            impl_.projected.push_back(
                gw::pixel_of_model_point(
                    FixedVector3{
                        wrap_add(p.x, shot.position.x),
                        wrap_add(p.y, shot.position.y),
                        wrap_sub(p.z, shot.position.z)
                    },
                    0
                )
            );
        }
        add_flat_object(
            *part.object,
            part.faces,
            impl_.projected,
            running_picture,
            0,
            shot.colour_set,
            in_.policy.shot_key ? int16_t{*in_.policy.shot_key} : every_texel,
            impl_.points
        );
    };
    place_object(shot.body);
    if (shot.child.object != nullptr)
        place_object(shot.child);
    emit_polygons(battlefield());
}

void Emitter::draw_debris(const DebrisDraw& piece) {
    if (piece.body.object == nullptr)
        return;
    const int32_t dx = wrap_sub(piece.origin.x, camera_x_);
    const int32_t dz = wrap_sub(piece.origin.z, camera_z_);
    const int32_t x = signed_high_word(dx);
    const int32_t y = signed_high_word(dz) - (signed_high_word(piece.origin.y) >> 1);
    // Culled on its origin within the visible map rectangle, as today.
    const auto visible_w =
        static_cast<int32_t>(std::ceil(static_cast<float>(scissor_.width) / scale_));
    const auto visible_h =
        static_cast<int32_t>(std::ceil(static_cast<float>(scissor_.height) / scale_));
    if (x < 0 || x > visible_w - 1 || y < 0 || y > visible_h - 1)
        return;
    ++counts_.debris;
    s_.corners.clear();
    s_.polygons.clear();
    impl_.projected.clear();
    const Object& object = *piece.body.object;
    for (const FixedVector3& v : object.vertices) {
        const FixedVector3 p = turned({wrap_sub(0, v.x), v.y, wrap_sub(0, v.z)}, piece.body.turn);
        // Each vertex is lifted by half of (vertex y + origin y), the
        // origin's world height rather than its screen row, as today.
        impl_.projected.push_back(
            gw::pixel_of_model_point(
                FixedVector3{wrap_add(p.x, dx), wrap_add(p.y, piece.origin.y), wrap_sub(p.z, dz)}, 0
            )
        );
    }
    add_flat_object(
        object,
        piece.body.faces,
        impl_.projected,
        team_picture,
        piece.team,
        piece.colour_set,
        every_texel
    );
    emit_polygons(battlefield());
}

void Emitter::draw_fragment(const FragmentDraw& fragment) {
    ++counts_.fragments;
    // The slab: eight points, six faces over the game's fragment corner
    // table, no selection primitive, every face carrying the look of the
    // primitive the fragment broke from.
    static const Object slab = [] {
        Object object;
        object.vertices.resize(oa::present::scene::fragment_points);
        for (const auto& corners : oa::present::scene::fragment_faces) {
            oa::formats::objects3d::Primitive face;
            face.vertex_indices.assign(std::begin(corners), std::end(corners));
            object.primitives.push_back(face);
        }
        return object;
    }();
    // A fragment of a team face is not marked as running: it shows the one
    // picture of the team it broke from.
    MeshFace look = fragment.face;
    constexpr uint32_t shown_bits = oa::present::scene::face_colored |
                                    oa::present::scene::face_animated |
                                    oa::present::scene::face_team;
    if ((look.flags & shown_bits) == oa::present::scene::face_team && look.picture == nullptr &&
        fragment.team < look.sequence.size())
        look.picture = &look.sequence[fragment.team];
    std::array<MeshFace, oa::present::scene::fragment_faces.size()> faces;
    faces.fill(look);
    for (uint32_t i = 0; i < oa::present::scene::fragment_faces.size(); ++i)
        faces[i].primitive = i;
    s_.corners.clear();
    s_.polygons.clear();
    impl_.projected.clear();
    for (uint32_t i = 0; i < oa::present::scene::fragment_points; ++i) {
        const FixedVector3 p = turned(fragment.points[i], fragment.spin);
        impl_.projected.push_back(
            gw::pixel_of_model_point(
                FixedVector3{
                    wrap_add(p.x, fragment.position.x),
                    wrap_add(p.y, fragment.position.y),
                    wrap_sub(p.z, fragment.position.z)
                },
                0
            )
        );
    }
    add_flat_object(
        slab, {faces}, impl_.projected, running_picture, 0, fragment.colour_set, every_texel
    );
    emit_polygons(battlefield());
}

bool Emitter::aircraft_shadow(
    const MeshDraw& drawn, const Canvas& surface, int32_t x, int32_t y, float altitude
) {
    refuse_ahead();
    const auto& image = drawn.image;
    constexpr uint32_t edge = 256;
    constexpr std::size_t capacity = 256;
    const uint32_t radius = renderer_aircraft_shadow::edge_radius(altitude);
    const auto width = static_cast<uint32_t>(image.width);
    const auto height = static_cast<uint32_t>(image.height);
    const uint32_t padding = radius * 2;
    if (width == 0 || height == 0 || width > edge || height > edge || width + padding * 2 > edge ||
        height + padding * 2 > edge || image.indices == nullptr)
        return false;
    auto found = impl_.aircraft_shadows.find(drawn.id);
    if (found == impl_.aircraft_shadows.end()) {
        if (impl_.aircraft_shadows.size() >= capacity) {
            // A full cache gives the page drawn longest ago, never one drawn
            // this frame, to this aircraft; it is drawn afresh.
            auto oldest = impl_.aircraft_shadows.end();
            for (auto entry = impl_.aircraft_shadows.begin(); entry != impl_.aircraft_shadows.end();
                 ++entry)
                if (entry->second.used_frame < impl_.aircraft_shadow_frame &&
                    (oldest == impl_.aircraft_shadows.end() ||
                     entry->second.used_frame < oldest->second.used_frame))
                    oldest = entry;
            if (oldest == impl_.aircraft_shadows.end())
                return false;
            auto node = impl_.aircraft_shadows.extract(oldest);
            node.key() = drawn.id;
            node.mapped() = {.page = node.mapped().page};
            found = impl_.aircraft_shadows.insert(std::move(node)).position;
        } else {
            found = impl_.aircraft_shadows.try_emplace(drawn.id).first;
        }
    }
    auto& cached = found->second;
    cached.used_frame = impl_.aircraft_shadow_frame;
    if (cached.page == card::PageHandle{} || cached.revision != image.revision ||
        cached.image_data != image.indices || cached.width != width || cached.height != height ||
        cached.radius != radius) {
        std::vector<uint8_t> mask(static_cast<std::size_t>(width) * height);
        for (std::size_t i = 0; i < mask.size(); ++i)
            mask[i] = image.indices[i] != image.key;
        if (cached.page == card::PageHandle{})
            cached.page = executor_.create_page({edge, edge, 1});
        if (cached.page == card::PageHandle{})
            return false;
        const auto alpha = renderer_aircraft_shadow::soften(mask, width, height, radius);
        const uint32_t columns = width + padding * 2, rows = height + padding * 2;
        // The shadow alone is written, with a clear column and row past it
        // where the page has them, which smoothing its edge reads; the rest
        // of the page is never read.
        const uint32_t across = std::min(columns + 1, edge), down = std::min(rows + 1, edge);
        std::vector<uint8_t> rgba(std::size_t{across} * down * card::texel_bytes);
        for (uint32_t row = 0; row < rows; ++row)
            for (uint32_t col = 0; col < columns; ++col)
                rgba[(row * across + col) * card::texel_bytes + 3] = alpha[row * columns + col];
        const card::Rect written{0, 0, static_cast<int32_t>(across), static_cast<int32_t>(down)};
        if (!executor_.update_page(
                cached.page, 0, &written, rgba.data(), across * card::texel_bytes
            ))
            return false;
        cached.width = width;
        cached.height = height;
        cached.radius = radius;
        cached.revision = image.revision;
        cached.image_data = image.indices;
        ++counts_.page_uploads;
    }
    // The map shift is added to the integer place before the conversion to
    // float. Adding it to the centre afterwards is a different float.
    float centre_x = 0.0F;
    float centre_y = 0.0F;
    if (!whole_photo_tile_) {
        centre_x = static_cast<float>(x - image.origin_x) + width * 0.5F;
        centre_y = static_cast<float>(y - image.origin_y) + height * 0.5F;
    } else {
        centre_x = static_cast<float>(static_cast<int64_t>(x) + map_shift_x_ - image.origin_x) +
                   width * 0.5F;
        centre_y = static_cast<float>(static_cast<int64_t>(y) + map_shift_y_ - image.origin_y) +
                   height * 0.5F;
    }
    const float half_width = width * 0.5F + padding;
    const float half_height = height * 0.5F + padding;
    vertices_.clear();
    for (const auto& [sx, sy] : {std::pair{0, 0}, {1, 0}, {1, 1}, {0, 1}}) {
        card::Vertex vertex;
        vertex.x = surface.origin_x + (centre_x + (sx * 2 - 1) * half_width) * scale_;
        vertex.y = surface.origin_y + (centre_y + (sy * 2 - 1) * half_height) * scale_;
        if (whole_photo_tile_) {
            vertex.x -= anchor_x_;
            vertex.y -= anchor_y_;
        }
        vertex.u = static_cast<float>(sx * (width + padding * 2)) / edge;
        vertex.v = static_cast<float>(sy * (height + padding * 2)) / edge;
        vertex.colour = {1, 1, 1, shadow_alpha()};
        vertices_.push_back(vertex);
    }
    constexpr std::array<card::Index, 6> quad{0, 1, 2, 0, 2, 3};
    append(surface, cached.page, card::Blend::alpha, vertices_, quad);
    frame_.batches.back().sampling = card::Sampling::linear;
    ++counts_.shadows;
    return true;
}

void Emitter::shadow_of_model(
    const MeshDraw& drawn, const Canvas& surface, card::Blend blend, bool unfinished_pass
) {
    const bool leaning = drawn.shadow.shape == ShadowShape::leaning;
    if (drawn.model == nullptr || !drawn.drawn || !has_picture(drawn) ||
        drawn.shadow.shape == ShadowShape::none)
        return;
    const gw::ModelMesh* mesh = mesh_of(drawn);
    if (mesh == nullptr)
        return;
    // An unfinished building's shadow is taken out where its image lies,
    // which the shadow target alone allows; those shadows are drawn in a
    // pass before the others, so that taking one out leaves the others.
    const bool cut = shadow_cut(drawn, blend);
    if (cut != unfinished_pass)
        return;
    mesh = &body_mesh(drawn, *mesh);
    const BodyEmission emission{
        body_lod_counts_,
        frame_,
        frame_.indices.size(),
        false,
        true,
        !drawn.on_map && !drawn.scenery
    };
    const int32_t shadow_x = signed_high_word(wrap_sub(drawn.position.x, camera_x_)) +
                             oa::present::scene::shadow_offset_x;
    const int32_t shadow_y =
        signed_high_word(wrap_sub(drawn.position.z, camera_z_)) - (drawn.shadow.ground >> 1);
    // An aircraft's shadow lies where every unit's does, at the ground's
    // place, the bed's under water, as the processor lays it; only its
    // soft edge follows the height above the ground or water under it.
    const float altitude = shadow_altitude(drawn);
    if (drawn.shadow.softens && altitude > 0 &&
        aircraft_shadow(drawn, surface, shadow_x, shadow_y, altitude))
        return;
    const int32_t base = vertex_depth_base(drawn);
    s_.corners.clear();
    s_.polygons.clear();
    // The image's silhouette: the pieces the image holds, placed as the
    // image is placed, at the shadow's place.
    const auto image_silhouette = [&](int32_t clear_at_or_below) {
        add_unit_pieces(
            drawn,
            *mesh,
            Placement{false, shadow_x, shadow_y, 0, 0, 0, 0, base},
            true,
            drawn.build.has_value(),
            true,
            Shading::none,
            1.0F,
            in_.policy.texture_key
        );
        if (clear_at_or_below >= 0)
            for (Polygon& polygon : s_.polygons)
                if (static_cast<uint8_t>(polygon.depth) <= clear_at_or_below)
                    polygon.corner_count = 0;
    };
    // The building's silhouette: the cached pieces sheared by a quarter of
    // their height, which leans the shadow away from the light.
    const auto building_silhouette = [&]() {
        const auto pieces = oa::present::scene::pieces_of(*in_.draws, drawn);
        for (size_t n = pieces.size(); n != 0; --n) {
            const MeshPiece& state = pieces[n - 1];
            if ((state.flags & piece_visible) == 0 || (state.flags & piece_cached) == 0 ||
                state.object >= mesh->pieces.size())
                continue;
            const gw::MeshPiece& piece = mesh->pieces[state.object];
            const auto& points = state.points;
            for (uint32_t p = piece.first_primitive;
                 p < piece.first_primitive + piece.primitive_count && p < mesh->primitives.size();
                 ++p) {
                const gw::MeshPrimitive& run = mesh->primitives[p];
                if (run.corner_count < 3)
                    continue;
                Polygon polygon;
                polygon.first_corner = static_cast<uint32_t>(s_.corners.size());
                polygon.corner_count = run.corner_count;
                bool valid = true;
                for (uint32_t k = 0; k < run.corner_count; ++k) {
                    const uint32_t vertex_index = run.first_vertex + k;
                    if (vertex_index >= mesh->source_vertex.size() ||
                        mesh->source_vertex[vertex_index] >= points.size()) {
                        valid = false;
                        break;
                    }
                    const FixedVector3& v = points[mesh->source_vertex[vertex_index]];
                    const int32_t lean = signed_high_word(v.y) >> 2;
                    Corner corner;
                    corner.x = signed_high_word(v.x) + lean + shadow_x;
                    corner.y = signed_high_word(wrap_sub(0, v.z)) - lean + shadow_y;
                    s_.corners.push_back(corner);
                }
                if (!valid || turned_away(std::span(s_.corners).subspan(polygon.first_corner))) {
                    s_.corners.resize(polygon.first_corner);
                    continue;
                }
                s_.polygons.push_back(polygon);
            }
        }
    };
    if (leaning)
        building_silhouette();
    else
        image_silhouette(drawn.shadow.clear_up_to);
    emit_silhouettes(surface, blend, {0.0F, 0.0F, 0.0F, shadow_alpha()});
    // The processor cuts a building's shadow by the mask of its whole
    // image, so that the shadow lies only past the building; over an
    // unfinished building, whose image the bands clear, the ground shows
    // there unshaded. The image's polygons at the shadow's place, moved
    // back by the shadow's offset, clear the target again.
    if (cut) {
        s_.corners.clear();
        s_.polygons.clear();
        add_unit_pieces(
            drawn,
            *mesh,
            Placement{
                false, shadow_x - oa::present::scene::shadow_offset_x, shadow_y, 0, 0, 0, 0, base
            },
            true,
            true,
            true,
            Shading::none,
            1.0F,
            in_.policy.texture_key
        );
        emit_silhouettes(surface, card::Blend::none, {0.0F, 0.0F, 0.0F, 0.0F});
    }
}

void Emitter::shadow_of_projectile(const ProjectileDraw& shot, const Canvas& surface) {
    const oa::formats::gaf::RenderedFrame* shadow = in_.draws->projectile_shadow;
    if (!shot.shadow || shadow == nullptr || shadow->width == 0 || shadow->height == 0)
        return;
    PlacedFrame placed;
    if (!place_frame(pages_, impl_.slots, projectile_shadow_number * variants, 0, *shadow, placed))
        return;
    const oa::formats::gaf::RenderedFrame& sprite = *shadow;
    float left = 0.0F;
    float top = 0.0F;
    if (!whole_photo_tile_) {
        left =
            surface.origin_x + static_cast<float>(shot.shadow_place.x - sprite.origin_x) * scale_;
        top = surface.origin_y + static_cast<float>(shot.shadow_place.y - sprite.origin_y) * scale_;
    } else {
        left = surface.origin_x +
               static_cast<float>(
                   static_cast<int64_t>(shot.shadow_place.x) + map_shift_x_ - sprite.origin_x
               ) * scale_ -
               anchor_x_;
        top = surface.origin_y +
              static_cast<float>(
                  static_cast<int64_t>(shot.shadow_place.y) + map_shift_y_ - sprite.origin_y
              ) * scale_ -
              anchor_y_;
    }
    const float width = static_cast<float>(sprite.width) * scale_;
    const float height = static_cast<float>(sprite.height) * scale_;
    const auto page = static_cast<float>(placed.page_size);
    const float u0 = static_cast<float>(placed.rect.x) / page;
    const float v0 = static_cast<float>(placed.rect.y) / page;
    const float u1 = static_cast<float>(placed.rect.x + placed.rect.width) / page;
    const float v1 = static_cast<float>(placed.rect.y + placed.rect.height) / page;
    const card::Colour shade{0.0F, 0.0F, 0.0F, shadow_alpha()};
    vertices_.clear();
    for (const auto& [x, y, u, v] :
         {std::tuple{left, top, u0, v0},
          std::tuple{left + width, top, u1, v0},
          std::tuple{left + width, top + height, u1, v1},
          std::tuple{left, top + height, u0, v1}}) {
        card::Vertex vertex;
        vertex.x = x;
        vertex.y = y;
        vertex.u = u;
        vertex.v = v;
        vertex.colour = shade;
        vertices_.push_back(vertex);
    }
    constexpr std::array<card::Index, 6> quad{0, 1, 2, 0, 2, 3};
    append(surface, placed.page, card::Blend::alpha, vertices_, quad);
    ++counts_.shadows;
}

void Emitter::game_shadow_of_model(const MeshDraw& drawn) {
    refuse_ahead();
    if (in_.draws == nullptr || !shadows_drawn(*in_.draws) || !drawn.drawn ||
        (drawn.on_map && !map_shown()))
        return;
    pipeline::GroundShadow& shadow = impl_.game_shadow;
    if (!pipeline::ground_shadow(drawn, camera_x_, camera_z_, shadow) ||
        shadow.width > UINT16_MAX || shadow.height > UINT16_MAX)
        return;
    // The silhouette as a frame of colour 0, which the pages hold in the
    // palette's colour 0 as the processor's alpha table mixes it.
    if (!std::ranges::any_of(shadow.coverage, [](uint8_t covered) { return covered != 0; }))
        return;
    oa::formats::gaf::RenderedFrame& frame = impl_.game_shadow_frame;
    frame.width = static_cast<uint16_t>(shadow.width);
    frame.height = static_cast<uint16_t>(shadow.height);
    frame.origin_x = 0;
    frame.origin_y = 0;
    frame.transparency_index = 0;
    frame.pixels.assign(shadow.coverage.size(), 0);
    // The silhouette's bytes go to the frame, and the frame's last ones back
    // to the scratch the next shadow overwrites.
    frame.coverage.swap(shadow.coverage);
    // Under the premultiplied blend a colour and alpha of the shadows'
    // alpha mix that much of colour 0 into what is under it, as a
    // feature's translucent shadow frame is drawn.
    const float alpha = drawn.shadow.opacity
                            ? oa::present::blend_strength(*drawn.shadow.opacity, in_.blend_steps)
                            : shadow_alpha();
    if (lay_game_picture(drawn, frame, shadow.left, shadow.top, alpha))
        ++counts_.shadows;
}

bool Emitter::scenery_image(const MeshDraw& drawn) {
    const auto& image = drawn.image;
    if (!drawn.on_map || !drawn.scenery || drawn.model->from_pack || drawn.build ||
        drawn.translucent || drawn.layered || !drawn.carried.empty() || !image.current ||
        image.indices == nullptr || image.key != in_.policy.image_key || image.width <= 0 ||
        image.height <= 0 || image.width > UINT16_MAX || image.height > UINT16_MAX ||
        in_.policy.sampled_at_corner || in_.vertex_heights != nullptr ||
        battlefield().factor != 1.0F ||
        signed_high_word(drawn.position.y) < in_.draws->view.sea_level)
        return false;
    refuse_ahead();
    render_texture({image.indices, image.width, image.height}, image.key, impl_.rendered);
    const int32_t left = signed_high_word(wrap_sub(drawn.position.x, camera_x_)) - image.origin_x;
    const int32_t top = signed_high_word(wrap_sub(drawn.position.z, camera_z_)) -
                        (signed_high_word(drawn.position.y) >> 1) - image.origin_y;
    if (!lay_game_picture(drawn, impl_.rendered, left, top, 1.0F))
        return false;
    ++counts_.units;
    return true;
}

bool Emitter::lay_game_picture(
    const MeshDraw& drawn,
    const oa::formats::gaf::RenderedFrame& frame,
    int32_t map_left,
    int32_t map_top,
    float alpha
) {
    refuse_ahead();
    // Numbered by a digest of what it shows, so that a picture is placed
    // once for every model that has it.
    uint64_t digest = shape_digest_start;
    const auto fold = [&digest](uint64_t value) {
        digest = (digest ^ value) * shape_digest_multiplier;
    };
    fold(frame.width);
    fold(frame.height);
    for (size_t i = 0; i < frame.pixels.size(); ++i)
        fold(frame.coverage[i] != 0 ? uint64_t{frame.pixels[i]} + 1 : 0);
    PlacedFrame placed;
    if (!place_frame(
            pages_, impl_.slots, game_picture_mark | (digest >> 1), drawn.colour_set, frame, placed
        ))
        return false;
    const Canvas surface = drawn.on_map ? on_map(battlefield()) : battlefield();
    float left = 0.0F;
    float top = 0.0F;
    if (!whole_photo_tile_) {
        left = surface.origin_x + static_cast<float>(map_left) * scale_;
        top = surface.origin_y + static_cast<float>(map_top) * scale_;
    } else {
        left = surface.origin_x +
               static_cast<float>(static_cast<int64_t>(map_left) + map_shift_x_) * scale_ -
               anchor_x_;
        top = surface.origin_y +
              static_cast<float>(static_cast<int64_t>(map_top) + map_shift_y_) * scale_ - anchor_y_;
    }
    const float width = static_cast<float>(frame.width) * scale_;
    const float height = static_cast<float>(frame.height) * scale_;
    const auto page = static_cast<float>(placed.page_size);
    const float u0 = static_cast<float>(placed.rect.x) / page;
    const float v0 = static_cast<float>(placed.rect.y) / page;
    const float u1 = static_cast<float>(placed.rect.x + placed.rect.width) / page;
    const float v1 = static_cast<float>(placed.rect.y + placed.rect.height) / page;
    const card::Colour shade{alpha, alpha, alpha, alpha};
    vertices_.clear();
    for (const auto& [x, y, u, v] :
         {std::tuple{left, top, u0, v0},
          std::tuple{left + width, top, u1, v0},
          std::tuple{left + width, top + height, u1, v1},
          std::tuple{left, top + height, u0, v1}}) {
        card::Vertex vertex;
        vertex.x = x;
        vertex.y = y;
        vertex.u = u;
        vertex.v = v;
        vertex.colour = shade;
        vertices_.push_back(vertex);
    }
    constexpr std::array<card::Index, 6> quad{0, 1, 2, 0, 2, 3};
    append(
        surface,
        placed.page,
        card::Blend::alpha_premultiplied,
        vertices_,
        quad,
        game_picture_sampling(view_.zoom)
    );
    return true;
}

bool Emitter::shadows_ahead(
    const Canvas& surface, card::Blend blend, oa::platform::job_pool::Pool* pool
) {
    namespace job_pool = oa::platform::job_pool;
    const auto& jobs = impl_.shadow_jobs;
    if (pool == nullptr || pool->threads() < 2 || impl_.body_lod_enabled ||
        in_.vertex_heights != nullptr || whole_photo_tile_ || jobs.size() < least_prepared_draws)
        return false;
    const oa::present::scene::Frame& list = *in_.draws;
    impl_.shadow_settings.scratch.clear();
    describe_frame(
        in_,
        view_,
        impl_.kept_epoch,
        impl_.live_solid_page(executor_),
        impl_.shadow_settings.scratch
    );
    describe(impl_.shadow_settings.scratch, surface.target);
    describe(impl_.shadow_settings.scratch, blend);
    impl_.shadow_settings.take();
    impl_.shadows_ahead.swap(impl_.shadows_before);
    auto& shadows = impl_.shadows_ahead;
    if (shadows.size() < jobs.size())
        shadows.resize(jobs.size());
    bool named = false;
    for (size_t at = 0; at < jobs.size(); ++at) {
        const MeshDraw& drawn = list.meshes[list.draws[jobs[at].at].index];
        impl_.hand_over(
            impl_.shadows_before, at, {drawn.pose, drawn.model, drawn.id}, named, shadows[at]
        );
    }
    const uint32_t threads = std::min(pool->threads(), job_pool::max_threads);
    if (impl_.thread_scratch.size() < threads)
        impl_.thread_scratch.resize(threads);
    if (impl_.thread_emission.size() < threads)
        impl_.thread_emission.resize(threads);
    // Each thread rounds as this one does, takes the shadows a run at a
    // time and leaves the stage as it is: what a shadow counts goes with its
    // batches to its place.
    const auto control = oa::base::float_precision::save_float_control();
    std::atomic<size_t> next{0};
    job_pool::run_bands(pool, threads, [&](uint32_t band) noexcept {
        const oa::base::float_precision::FloatControl kept =
            oa::base::float_precision::save_float_control();
        oa::base::float_precision::restore_float_control(control);
        std::string error;
        std::vector<uint32_t> made_from;
        for (size_t first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed);
             first < jobs.size();
             first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed)) {
            const size_t end = std::min(jobs.size(), first + prepared_draws_a_run);
            for (size_t at = first; at < end; ++at) {
                const MeshDraw& drawn = list.meshes[list.draws[jobs[at].at].index];
                EmittedAhead& ahead = shadows[at];
                ahead.ready = false;
                const bool soft = drawn.shadow.softens && shadow_altitude(drawn) > 0;
                const auto known = impl_.meshes.find(drawn.model->model);
                if (!soft && known != impl_.meshes.end()) {
                    describe_draw(
                        in_,
                        drawn,
                        known->second.mesh,
                        true,
                        on_map(surface).scissor,
                        made_from,
                        ahead.top,
                        ahead.bottom
                    );
                    made_from.push_back(jobs[at].unfinished_pass ? 1U : 0U);
                    DrawPlace place = place_of(drawn);
                    place.y = signed_high_word(wrap_sub(drawn.position.z, camera_z_)) -
                              (drawn.shadow.ground >> 1);
                    if (ModelStage::Impl::reusable(
                            ahead, made_from, impl_.shadow_settings.number, place
                        )) {
                        ahead.ready = true;
                        continue;
                    }
                }
                ahead.kept = false;
                ahead.timed = false;
                ahead.past_budget = false;
                ahead.batches.reset();
                ahead.counts = {};
                ahead.body_counts = {};
                ahead.found.clear();
                ahead.entry_pages.clear();
                ahead.prepared = nullptr;
                // An aircraft's soft shadow is made at its place alone.
                if (soft)
                    continue;
                error.clear();
                try {
                    Emitter thread(
                        impl_,
                        pages_,
                        bright_pages_,
                        ahead.counts,
                        error,
                        in_,
                        view_,
                        executor_,
                        ahead.batches,
                        nullptr,
                        &impl_.thread_scratch[band],
                        &impl_.thread_emission[band],
                        &ahead
                    );
                    thread.shadow_of_model(
                        drawn,
                        drawn.on_map ? on_map(surface) : surface,
                        blend,
                        jobs[at].unfinished_pass
                    );
                    // A silhouette reads the solid page alone, which no
                    // other draw moves.
                    ahead.ready = error.empty() && ahead.found.empty() && ahead.entry_pages.empty();
                    ahead.kept = ahead.ready && known != impl_.meshes.end();
                } catch (...) {
                    // Refused, or failed as it would at its place: emitted there.
                    ahead.ready = false;
                }
            }
        }
        oa::base::float_precision::restore_float_control(kept);
    });
    return true;
}

void Emitter::shadows(bool& through_target, oa::platform::job_pool::Pool* pool) {
    refuse_ahead();
    through_target = false;
    // A frame drawn too far out for shadows draws none, and neither clears
    // nor composes the shadow target.
    if (in_.draws == nullptr || !shadows_drawn(*in_.draws))
        return;
    const auto width = static_cast<uint32_t>(std::max(0, scissor_.width));
    const auto height = static_cast<uint32_t>(std::max(0, scissor_.height));
    if (width == 0 || height == 0)
        return;
    if (impl_.shadow_target != card::TargetHandle{} &&
        (impl_.shadow_width != width || impl_.shadow_height != height ||
         !executor_.target_alive(impl_.shadow_target))) {
        executor_.destroy_target(impl_.shadow_target);
        impl_.shadow_target = {};
    }
    if (impl_.shadow_target == card::TargetHandle{}) {
        impl_.shadow_target = executor_.create_target(width, height, 1);
        if (impl_.shadow_target == card::TargetHandle{})
            error_ = "model stage: cannot make the shadow target: " + executor_.error();
        else
            ++counts_.target_creations;
        impl_.shadow_width = width;
        impl_.shadow_height = height;
    }
    through_target = impl_.shadow_target != card::TargetHandle{};
    const Canvas surface = through_target ? shadow_surface() : battlefield();
    // Into the target, a silhouette replaces what is there, so overlapping
    // silhouettes darken once; straight into the battlefield each darkens
    // by itself.
    const card::Blend blend = through_target ? card::Blend::none : card::Blend::alpha;
    if (through_target) {
        card::Batch clear;
        clear.operation = card::Operation::clear;
        clear.target = impl_.shadow_target;
        clear.colour = {0.0F, 0.0F, 0.0F, 0.0F};
        frame_.batches.push_back(clear);
    }
    // The shadow sprites first, blended, then the silhouettes over them.
    // With New unit shadows off, each shot casts its own with its draw
    // (emit), as each model does.
    for (const WorldDraw& entry : in_.draws->draws)
        if (in_.new_unit_shadows && entry.kind == WorldDrawKind::projectile &&
            entry.index < in_.draws->projectiles.size())
            shadow_of_projectile(in_.draws->projectiles[entry.index], surface);
    // A feature's shadow falls only over the map the view shows. With New
    // unit shadows off, each model casts its own with its draw instead
    // (game_shadow_of_model), and so does a model drawn before the list's
    // ground pass, a 3D feature lying on the ground, which is drawn before
    // these shadows: laid over it, its own would darken its body.
    const std::span<const WorldDraw> draws(in_.draws->draws);
    auto& jobs = impl_.shadow_jobs;
    jobs.clear();
    for (const bool unfinished_pass : {true, false})
        for (size_t at = 0; at < draws.size(); ++at) {
            const WorldDraw& entry = draws[at];
            if (!in_.new_unit_shadows || entry.kind != WorldDrawKind::model ||
                entry.index >= in_.draws->meshes.size() || before_ground_pass(*in_.draws, entry))
                continue;
            const MeshDraw& drawn = in_.draws->meshes[entry.index];
            if (drawn.shadow.placed || (drawn.on_map && !map_shown()) ||
                shadow_cut(drawn, blend) != unfinished_pass)
                continue;
            jobs.push_back({static_cast<uint32_t>(at), unfinished_pass});
        }
    // The silhouettes emitted on the drawing threads, each into batches of
    // its own, are joined to the frame in the order they are emitted here,
    // so the frame is the same on any number of threads.
    const bool ahead = shadows_ahead(surface, blend, pool);
    for (size_t at = 0; at < jobs.size(); ++at) {
        if (ahead && impl_.shadows_ahead[at].ready) {
            append_ahead(impl_.shadows_ahead[at], frame_, counts_, body_lod_counts_);
            ++counts_.shadows_ahead;
            if (impl_.shadows_ahead[at].reused)
                ++counts_.shadows_kept;
            continue;
        }
        const MeshDraw& drawn = in_.draws->meshes[draws[jobs[at].at].index];
        shadow_of_model(
            drawn, drawn.on_map ? on_map(surface) : surface, blend, jobs[at].unfinished_pass
        );
    }
    if (!through_target)
        return;
    card::Batch compose;
    compose.operation = card::Operation::resolve;
    compose.target = view_.target;
    compose.source = impl_.shadow_target;
    compose.destination = scissor_;
    compose.blend = card::Blend::alpha_premultiplied;
    compose.scissored = true;
    compose.scissor = scissor_;
    frame_.batches.push_back(compose);
}

void Emitter::emit(const WorldDraw& entry) {
    if (in_.draws == nullptr)
        return;
    const oa::present::scene::Frame& list = *in_.draws;
    switch (entry.kind) {
    case WorldDrawKind::model:
        if (entry.index < list.meshes.size()) {
            // With New unit shadows on, a model drawn before the ground pass
            // casts the game's shadow too (shadows).
            if (shadow_in_place(in_, entry))
                game_shadow_of_model(list.meshes[entry.index]);
            emit_body(list.meshes[entry.index]);
        }
        break;
    case WorldDrawKind::model_shadow:
        if (entry.index < list.meshes.size())
            game_shadow_of_model(list.meshes[entry.index]);
        break;
    case WorldDrawKind::projectile:
        if (entry.index < list.projectiles.size()) {
            // A shot's shadow sprite, as the game draws it, just before the
            // shot, over what the list drew before it.
            if (!in_.new_unit_shadows && shadows_drawn(list))
                shadow_of_projectile(list.projectiles[entry.index], battlefield());
            draw_projectile(list.projectiles[entry.index]);
        }
        break;
    case WorldDrawKind::debris:
        if (entry.index < list.debris.size())
            draw_debris(list.debris[entry.index]);
        break;
    case WorldDrawKind::fragment:
        if (entry.index < list.fragments.size())
            draw_fragment(list.fragments[entry.index]);
        break;
    case WorldDrawKind::commit:
    case WorldDrawKind::commit_always:
    case WorldDrawKind::pixel_square:
    case WorldDrawKind::sprite:
    case WorldDrawKind::blended_sprite:
    case WorldDrawKind::lit_sprite:
    case WorldDrawKind::line:
    case WorldDrawKind::selection_line:
    case WorldDrawKind::lens:
    case WorldDrawKind::ring:
    case WorldDrawKind::bolt:
    case WorldDrawKind::beam:
        break;
    }
}

} // namespace

// ---------------------------------------------------------------------------
// ModelStage

float pixels_per_map_pixel(const SceneView& view) noexcept {
    return view.zoom * view.scale;
}

ModelStage::ModelStage()
    : impl_(std::make_unique<Impl>()),
      pages_(
          gw::Limits{
              gw::default_page_size, gw::max_page_size, page_memory_limit, largest_page_memory_limit
          }
      ),
      bright_pages_(
          gw::Limits{
              gw::default_page_size, gw::max_page_size, page_memory_limit, largest_page_memory_limit
          }
      ) {
}

ModelStage::~ModelStage() = default;

void ModelStage::set_colours(
    uint8_t colour_set, const oa::present::ColourTables& colours, float gamma
) {
    if (impl_->colour_sets.size() <= colour_set)
        impl_->colour_sets.resize(size_t{colour_set} + 1);
    StageColours& held = impl_->colour_sets[colour_set];
    if (colours.palette.size() >= sizeof(oa::PaletteBytes)) {
        const Palette palette =
            oa::present::palette_from_bytes(colours.palette.first(sizeof(oa::PaletteBytes)));
        if (!held.set || gamma != held.gamma ||
            std::memcmp(&palette, &held.palette, sizeof(Palette)) != 0) {
            held.palette = palette;
            held.gamma = gamma;
            held.set = true;
            pages_.set_palette(palette, gamma, colour_set);
            bright_pages_.set_palette(doubled(palette), gamma, colour_set);
            impl_->shade_pages.set_palette(palette, gamma, colour_set);
            impl_->body_images.set_palette(palette, gamma, colour_set);
            ++impl_->colour_revision;
            ++impl_->kept_epoch;
        }
    }
    const bool shaded = colours.shade.size() >= static_cast<size_t>(oa::present::shade_table_size);
    const auto shade = shaded ? colours.shade : std::span<const uint8_t>{};
    if (!std::ranges::equal(held.shade, shade)) {
        held.shade.assign(shade.begin(), shade.end());
        impl_->shade_pages.drop(colour_set);
        ++impl_->colour_revision;
        ++impl_->kept_epoch;
    }
    const auto blue = colours.blue.size() >= OA_PALETTE_COLORS
                          ? colours.blue.first(OA_PALETTE_COLORS)
                          : std::span<const uint8_t>{};
    if (!std::ranges::equal(held.blue, blue)) {
        held.blue.assign(blue.begin(), blue.end());
        pages_.drop(colour_set);
        impl_->shade_pages.drop(colour_set);
        ++impl_->kept_epoch;
    }
}

void ModelStage::drop_frames() {
    pages_.clear();
    bright_pages_.clear();
    if (impl_ != nullptr) {
        impl_->body_images.clear();
        impl_->forget_contents();
    }
}

void ModelStage::close(card::Executor& executor) noexcept {
    free_pages(executor, impl_->slots);
    free_pages(executor, impl_->bright_slots);
    free_pages(executor, impl_->shade_slots);
    free_pages(executor, impl_->body_image_slots);
    impl_->body_images.clear();
    impl_->body_images.reset_memory_limit();
    if (impl_->solid_page != card::PageHandle{})
        executor.destroy_page(impl_->solid_page);
    impl_->solid_page = {};
    for (auto& [id, shadow] : impl_->aircraft_shadows) {
        (void)id;
        if (shadow.page != card::PageHandle{})
            executor.destroy_page(shadow.page);
    }
    impl_->aircraft_shadows.clear();
    if (impl_->layer_target != card::TargetHandle{})
        executor.destroy_target(impl_->layer_target);
    impl_->layer_target = {};
    if (impl_->shadow_target != card::TargetHandle{})
        executor.destroy_target(impl_->shadow_target);
    impl_->shadow_target = {};
    impl_->shadow_width = 0;
    impl_->shadow_height = 0;
    pages_.clear();
    bright_pages_.clear();
    pages_.reset_memory_limit();
    bright_pages_.reset_memory_limit();
    impl_->shade_pages.reset_memory_limit();
    impl_->forget_contents();
    impl_->kept_plane_orders.clear();
    impl_->emission = {};
    impl_->emitted_ahead = {};
    impl_->emitted_before = {};
    impl_->shadows_ahead = {};
    impl_->shadows_before = {};
    impl_->before_by_name = {};
}

void ModelStage::begin_frame() noexcept {
    ++impl_->frame;
    pages_.begin_frame();
    bright_pages_.begin_frame();
    impl_->shade_pages.begin_frame();
    impl_->body_images.begin_frame();
    impl_->body_image_batch.reset();
    impl_->unseen_vertices = 0;
    impl_->unseen_indices = 0;
    ++impl_->aircraft_shadow_frame;
    impl_->body_lod_counts = {};
    if (++impl_->body_frame == 0) {
        impl_->body_frame = 1;
        impl_->body_choices.clear();
    }
}

void ModelStage::set_body_lod_enabled(bool enabled) noexcept {
    impl_->body_lod_enabled = enabled;
}

const BodyLodCounts& ModelStage::body_lod_counts() const noexcept {
    return impl_->body_lod_counts;
}

void ModelStage::set_growth_hooks(const gw::GrowthHooks& hooks) noexcept {
    pages_.set_growth_hooks(hooks);
    bright_pages_.set_growth_hooks(hooks);
    impl_->shade_pages.set_growth_hooks(hooks);
    impl_->body_image_growth = hooks;
    impl_->body_images.set_growth_hooks({impl_.get(), +[](void* context, size_t bytes) {
                                             const auto& growth =
                                                 static_cast<Impl*>(context)->body_image_growth;
                                             return growth.allow != nullptr &&
                                                    growth.allow(growth.context, 2 * bytes);
                                         }});
}

void ModelStage::prepare_body_images(
    const ModelFrameInputs& inputs, const SceneView& view, card::Executor& executor
) {
    card::CardFrame unused;
    Emitter emitter(*impl_, pages_, bright_pages_, counts_, error_, inputs, view, executor, unused);
    emitter.prepare_body_images();
}

void ModelStage::prepare_draws(
    const ModelFrameInputs& inputs,
    const SceneView& view,
    card::Executor& executor,
    oa::platform::job_pool::Pool* pool
) {
    namespace job_pool = oa::platform::job_pool;
    auto& impl = *impl_;
    if (pool == nullptr || pool->threads() < 2 || inputs.draws == nullptr)
        return;
    const oa::present::scene::Frame& list = *inputs.draws;
    auto& jobs = impl.prepared_jobs;
    jobs.clear();
    const bool keeps = ahead_allowed(impl.body_lod_enabled, inputs, view);
    bool camera_moves = false;
    double scale = 1.0;
    {
        // Which draws the threads gather, their meshes made first, here.
        card::CardFrame unused;
        Emitter stage(impl, pages_, bright_pages_, counts_, error_, inputs, view, executor, unused);
        camera_moves = impl.camera_moves(stage.camera_place());
        scale = stage.scale();
        if (impl.prepared.size() < list.meshes.size())
            impl.prepared.resize(list.meshes.size());
        for (const WorldDraw& entry : list.draws) {
            if (entry.kind != WorldDrawKind::model || entry.index >= list.meshes.size())
                continue;
            PreparedModelDraw& prepared = impl.prepared[entry.index];
            // A draw the list names twice is gathered once.
            if (prepared.frame == impl.frame && prepared.draw == &list.meshes[entry.index])
                continue;
            if (stage.prepare_start(list.meshes[entry.index], prepared))
                jobs.push_back(entry.index);
        }
        if (keeps && jobs.size() >= least_prepared_draws) {
            // Each model is handed what the last frame emitted for it, which
            // the threads then find to be still what it would emit, or not.
            impl.body_settings.scratch.clear();
            describe_frame(
                inputs,
                view,
                impl.kept_epoch,
                impl.live_solid_page(executor),
                impl.body_settings.scratch
            );
            impl.body_settings.take();
            impl.emitted_ahead.swap(impl.emitted_before);
            if (impl.emitted_ahead.size() < list.meshes.size())
                impl.emitted_ahead.resize(list.meshes.size());
            bool named = false;
            for (const uint32_t at : jobs) {
                const MeshDraw& drawn = list.meshes[at];
                impl.hand_over(
                    impl.emitted_before,
                    at,
                    {drawn.pose, drawn.model, drawn.id},
                    named,
                    impl.emitted_ahead[at]
                );
            }
        }
    }
    if (jobs.size() < least_prepared_draws)
        return;
    const uint32_t threads = std::min(pool->threads(), job_pool::max_threads);
    if (impl.thread_scratch.size() < threads)
        impl.thread_scratch.resize(threads);
    impl.found_plane_orders.clear();
    // Each thread rounds as this one does, takes the draws a run at a
    // time, and counts and errs into its own records, which nothing reads:
    // a gathered draw carries its counts to its emission.
    const auto control = oa::base::float_precision::save_float_control();
    std::atomic<size_t> next{0};
    job_pool::run_bands(pool, threads, [&](uint32_t band) noexcept {
        const oa::base::float_precision::FloatControl kept =
            oa::base::float_precision::save_float_control();
        oa::base::float_precision::restore_float_control(control);
        ModelStageCounts counts;
        std::string error;
        card::CardFrame unused;
        std::vector<uint32_t> made_from;
        for (size_t first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed);
             first < jobs.size();
             first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed)) {
            const size_t end = std::min(jobs.size(), first + prepared_draws_a_run);
            for (size_t at = first; at < end; ++at) {
                PreparedModelDraw& prepared = impl.prepared[jobs[at]];
                try {
                    Emitter thread(
                        impl,
                        pages_,
                        bright_pages_,
                        counts,
                        error,
                        inputs,
                        view,
                        executor,
                        unused,
                        &prepared,
                        &impl.thread_scratch[band]
                    );
                    const MeshDraw& drawn = list.meshes[jobs[at]];
                    prepared.hidden = thread.layers_hidden(drawn);
                    if (prepared.hidden)
                        continue;
                    if (keeps && !drawn.carried.empty()) {
                        // What it is made from leaves out what it carries:
                        // it is emitted every frame.
                        EmittedAhead& ahead = impl.emitted_ahead[jobs[at]];
                        ahead.made_from.clear();
                        ahead.kept = false;
                    } else if (keeps && !mixes_layers(drawn)) {
                        EmittedAhead& ahead = impl.emitted_ahead[jobs[at]];
                        describe_draw(
                            inputs,
                            drawn,
                            *prepared.mesh,
                            false,
                            thread.map_scissor(),
                            made_from,
                            ahead.top,
                            ahead.bottom
                        );
                        const DrawPlace place = thread.place_of(drawn);
                        prepared.kept = Impl::reusable(
                            ahead,
                            made_from,
                            impl.body_settings.number,
                            place,
                            camera_moves ? &drawn.position : nullptr,
                            scale
                        );
                        if (prepared.kept) {
                            ahead.unseen = leaves_target(ahead);
                            continue;
                        }
                    }
                    thread.gather_prepared(drawn);
                } catch (...) {
                    // The draw gathers again as it is emitted, and fails there
                    // as it would have.
                    prepared.gathered = false;
                    prepared.kept = false;
                    prepared.found = nullptr;
                    prepared.order_found = false;
                }
            }
        }
        oa::base::float_precision::restore_float_control(kept);
    });
}

void ModelStage::emit_shadows(
    const ModelFrameInputs& inputs,
    const SceneView& view,
    card::Executor& executor,
    card::CardFrame& frame,
    oa::platform::job_pool::Pool* pool
) {
    Emitter emitter(*impl_, pages_, bright_pages_, counts_, error_, inputs, view, executor, frame);
    emitter.shadows(shadows_through_target_, pool);
}

void ModelStage::emit_ahead(
    const ModelFrameInputs& inputs,
    const SceneView& view,
    card::Executor& executor,
    oa::platform::job_pool::Pool* pool
) {
    namespace job_pool = oa::platform::job_pool;
    auto& impl = *impl_;
    impl.ahead_open = false;
    impl.budget_spent_from = impl.budget_spent_seen;
    impl.budget_spent_seen = none_spent;
    impl.unseen_vertices = 0;
    impl.unseen_indices = 0;
    if (++impl.ahead_pass == 0)
        impl.ahead_pass = 1;
    if (pool == nullptr || pool->threads() < 2 || inputs.draws == nullptr ||
        !ahead_allowed(impl.body_lod_enabled, inputs, view))
        return;
    const oa::present::scene::Frame& list = *inputs.draws;
    if (impl.emitted_ahead.size() < list.meshes.size())
        impl.emitted_ahead.resize(list.meshes.size());
    auto& places = impl.ahead_places;
    places.clear();
    auto& jobs = impl.ahead_jobs;
    jobs.clear();
    for (size_t at = 0; at < list.draws.size(); ++at) {
        const WorldDraw& entry = list.draws[at];
        if (entry.kind != WorldDrawKind::model || entry.index >= list.meshes.size() ||
            entry.index >= impl.prepared.size())
            continue;
        const MeshDraw& drawn = list.meshes[entry.index];
        const PreparedModelDraw& prepared = impl.prepared[entry.index];
        if ((!prepared.gathered && !prepared.kept) || prepared.frame != impl.frame ||
            prepared.draw != &drawn || mixes_layers(drawn))
            continue;
        // A draw the list names twice is emitted ahead once, at its first place.
        EmittedAhead& ahead = impl.emitted_ahead[entry.index];
        if (ahead.pass == impl.ahead_pass && ahead.draw == &drawn)
            continue;
        ahead.pass = impl.ahead_pass;
        ahead.draw = &drawn;
        places.push_back(static_cast<uint32_t>(at));
        const bool past_budget = at >= impl.budget_spent_from;
        if (prepared.kept && ahead.past_budget == past_budget) {
            // A frame that refused this draw left where its preparation was; the list may have moved.
            ahead.prepared = nullptr;
            ahead.ready = true;
            continue;
        }
        ahead.ready = false;
        ahead.enters_on = impl.models_page(ahead.entered) ? ahead.entered : card::PageHandle{};
        ahead.past_budget = past_budget;
        jobs.push_back(static_cast<uint32_t>(at));
    }
    if (places.size() < least_prepared_draws)
        return;
    const uint32_t threads = std::min(pool->threads(), job_pool::max_threads);
    if (impl.thread_scratch.size() < threads)
        impl.thread_scratch.resize(threads);
    if (impl.thread_emission.size() < threads)
        impl.thread_emission.resize(threads);
    // Each thread rounds as this one does, takes the draws a run at a time
    // and leaves the stage as it is: what a draw counts, finds and keeps
    // goes with its batches to its place.
    const auto control = oa::base::float_precision::save_float_control();
    std::atomic<size_t> next{0};
    // An emission uses its draw's gathering up; one emitted once more gathers
    // again first.
    const auto gather = [&](PreparedModelDraw& prepared, const MeshDraw& drawn, uint32_t band) {
        ModelStageCounts unread;
        std::string error;
        card::CardFrame unused;
        Emitter thread(
            impl,
            pages_,
            bright_pages_,
            unread,
            error,
            inputs,
            view,
            executor,
            unused,
            &prepared,
            &impl.thread_scratch[band]
        );
        thread.gather_prepared(drawn);
    };
    const auto emit_jobs = [&](uint32_t band) noexcept {
        const oa::base::float_precision::FloatControl kept =
            oa::base::float_precision::save_float_control();
        oa::base::float_precision::restore_float_control(control);
        std::string error;
        for (size_t first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed);
             first < jobs.size();
             first = next.fetch_add(prepared_draws_a_run, std::memory_order_relaxed)) {
            const size_t end = std::min(jobs.size(), first + prepared_draws_a_run);
            for (size_t at = first; at < end; ++at) {
                const WorldDraw& entry = list.draws[jobs[at]];
                EmittedAhead& ahead = impl.emitted_ahead[entry.index];
                // What an earlier frame emitted may not fit this one's place in
                // the list, and is then emitted again.
                ahead.reused = false;
                ahead.kept = false;
                ahead.timed = false;
                ahead.batches.reset();
                ahead.counts = {};
                ahead.body_counts = {};
                ahead.found.clear();
                ahead.unseen = false;
                ahead.entry_pages.clear();
                ahead.prepared = nullptr;
                error.clear();
                try {
                    if (!impl.prepared[entry.index].gathered)
                        gather(impl.prepared[entry.index], list.meshes[entry.index], band);
                    Emitter thread(
                        impl,
                        pages_,
                        bright_pages_,
                        ahead.counts,
                        error,
                        inputs,
                        view,
                        executor,
                        ahead.batches,
                        nullptr,
                        &impl.thread_scratch[band],
                        &impl.thread_emission[band],
                        &ahead
                    );
                    // What an earlier frame emitted elsewhere lies here from
                    // now on.
                    const MeshDraw& drawn = list.meshes[entry.index];
                    ahead.place = thread.place_of(drawn);
                    ahead.stands = drawn.position;
                    ahead.shift_x = 0.0F;
                    ahead.shift_y = 0.0F;
                    ahead.complete = thread.rows_inside(ahead.place, ahead.top, ahead.bottom);
                    // A shadow cast with the draw is emitted at its place.
                    thread.emit_body(drawn);
                    ahead.ready = error.empty();
                    if (ahead.ready) {
                        keep_emitted(ahead);
                        ahead.box = box_of(ahead.batches);
                        ahead.unseen = leaves_target(ahead);
                    }
                } catch (...) {
                    // Refused, or failed as it would at its place: emitted there.
                    ahead.ready = false;
                }
            }
        }
        oa::base::float_precision::restore_float_control(kept);
    };
    if (!jobs.empty())
        job_pool::run_bands(pool, threads, emit_jobs);
    // A draw that began on another page than the draw listed just before it
    // ends on is emitted once more, entering on that page, so that its place
    // can take it (take_emitted_ahead). Where something else comes between,
    // as its own shadow may, what the last frame entered on stands.
    jobs.clear();
    size_t before = list.draws.size();
    card::PageHandle last{};
    const auto leaves_no_batch = [&](const WorldDraw& entry) {
        return entry.kind == WorldDrawKind::model && entry.index < list.meshes.size() &&
               entry.index < impl.prepared.size() &&
               impl.prepared[entry.index].hides(list.meshes[entry.index], impl.frame) &&
               !shadow_in_place(inputs, entry);
    };
    for (const uint32_t at : places) {
        while (size_t{at} > before + 1 && leaves_no_batch(list.draws[before + 1]))
            ++before;
        EmittedAhead& ahead = impl.emitted_ahead[list.draws[at].index];
        if (ahead.ready && ahead.unseen) {
            // Left out, it changes no page; the next follows what it did.
            if (before != list.draws.size() && size_t{at} == before + 1 &&
                !shadow_in_place(inputs, list.draws[at]))
                before = at;
            continue;
        }
        const bool follows = size_t{at} == before + 1 && !shadow_in_place(inputs, list.draws[at]);
        const card::PageHandle enters_on = last;
        before = ahead.ready && !ahead.batches.batches.empty() ? at : list.draws.size();
        if (before == at)
            last = ahead.batches.batches.back().page;
        // One that was refused may have asked for what the page it began on
        // lacks: it is tried once more on the one it does enter on.
        if (!follows ||
            (ahead.ready ? impl.enters_as(ahead, enters_on)
                         : enters_on == ahead.enters_on || !impl.models_page(enters_on)))
            continue;
        ahead.enters_on = impl.models_page(enters_on) ? enters_on : card::PageHandle{};
        jobs.push_back(at);
    }
    next.store(0);
    if (!jobs.empty())
        job_pool::run_bands(pool, threads, emit_jobs);
    impl.ahead_open = true;
}

void ModelStage::drop_emitted_ahead() noexcept {
    impl_->ahead_open = false;
}

bool ModelStage::take_emitted_ahead(
    const ModelFrameInputs& inputs,
    const WorldDraw& entry,
    card::Executor& executor,
    card::CardFrame& frame
) {
    auto& impl = *impl_;
    if (!impl.ahead_open || entry.kind != WorldDrawKind::model || inputs.draws == nullptr ||
        entry.index >= impl.emitted_ahead.size() || entry.index >= inputs.draws->meshes.size())
        return false;
    EmittedAhead& ahead = impl.emitted_ahead[entry.index];
    const oa::present::scene::Frame& list = *inputs.draws;
    // Its shared runs before its first batch would have begun on the page of
    // the frame's last batch, where that is a page of the models. The next
    // frame's emission starts from it, above all where this one's asked for
    // another page and was refused.
    const card::PageHandle last =
        frame.batches.empty() ? card::PageHandle{} : frame.batches.back().page;
    ahead.entered = last;
    if (!ahead.ready || ahead.pass != impl.ahead_pass || ahead.draw != &list.meshes[entry.index])
        return false;
    // Taken once; a second place of the same draw is emitted there.
    ahead.ready = false;
    if (inputs.vertex_heights != nullptr)
        return false;
    // Every check of the strip budget the draw made would have been made
    // with the frame's batches before it and gone the same way: all within
    // the budget, or all past it, as the frame only grows.
    const size_t vertices = ahead.batches.vertices.size();
    const size_t indices = ahead.batches.indices.size();
    if (ahead.past_budget ? !impl.budget_spent(frame) : impl.budget_spent(frame, vertices, indices))
        return false;
    if (!ahead.unseen && !impl.enters_as(ahead, last))
        return false;
    const auto pages_of = [&](uint8_t set) -> gw::SpritePages& {
        return set == 0 ? pages_ : set == 1 ? bright_pages_ : impl.shade_pages;
    };
    const auto slots_of = [&](uint8_t set) -> const std::vector<PageSlot>& {
        return set == 0 ? impl.slots : set == 1 ? impl.bright_slots : impl.shade_slots;
    };
    // Every frame it found is where it found it, on the card's same page.
    // Each counts as used on the way.
    for (FoundFrameUse& use : ahead.found) {
        const gw::FrameResult now =
            pages_of(use.set).renew(use.entry, use.frame_id, gw::DrawMode::opaque, use.colour_set);
        const gw::FrameRecord& was = use.record;
        const auto& slots = slots_of(use.set);
        if (now.status != gw::FrameStatus::ok || now.record.page != was.page ||
            now.record.rect.x != was.rect.x || now.record.rect.y != was.rect.y ||
            now.record.rect.width != was.rect.width || now.record.rect.height != was.rect.height ||
            now.record.page >= slots.size() || slots[now.record.page].handle != use.handle ||
            slots[now.record.page].size != use.page_size || !executor.page_alive(use.handle))
            return false;
    }
    if (ahead.prepared != nullptr)
        keep_orders(impl, *ahead.prepared, counts_);
    ahead.prepared = nullptr;
    if (ahead.unseen) {
        impl.unseen_vertices += vertices;
        impl.unseen_indices += indices;
    }
    append_ahead(ahead, frame, counts_, impl.body_lod_counts);
    ++counts_.emitted_ahead;
    if (ahead.reused)
        ++counts_.bodies_kept;
    return true;
}

void ModelStage::emit_draw(
    const ModelFrameInputs& inputs,
    const SceneView& view,
    const WorldDraw& entry,
    card::Executor& executor,
    card::CardFrame& frame
) {
    auto& impl = *impl_;
    if (impl.budget_spent_seen == none_spent && inputs.draws != nullptr &&
        impl.budget_spent(frame)) {
        // Where the frame had spent its strip budget, for the next frame's
        // emit_ahead.
        const auto& draws = inputs.draws->draws;
        const std::less<const WorldDraw*> before;
        if (!draws.empty() && !before(&entry, draws.data()) &&
            before(&entry, draws.data() + draws.size()))
            impl.budget_spent_seen = static_cast<size_t>(&entry - draws.data());
    }
    Emitter emitter(*impl_, pages_, bright_pages_, counts_, error_, inputs, view, executor, frame);
    if (impl.ahead_open && entry.kind == WorldDrawKind::model && inputs.draws != nullptr &&
        entry.index < inputs.draws->meshes.size()) {
        // The draw's own shadow first, where it casts one here, then its body.
        const MeshDraw& drawn = inputs.draws->meshes[entry.index];
        if (shadow_in_place(inputs, entry))
            emitter.game_shadow_of_model(drawn);
        if (entry.index < impl.prepared.size() &&
            impl.prepared[entry.index].hides(drawn, impl.frame))
            return;
        if (!take_emitted_ahead(inputs, entry, executor, frame))
            emitter.emit_body(drawn);
        return;
    }
    emitter.emit(entry);
}

void ModelStage::emit_frame(
    const ModelFrameInputs& inputs,
    const SceneView& view,
    card::Executor& executor,
    card::CardFrame& frame
) {
    Emitter emitter(*impl_, pages_, bright_pages_, counts_, error_, inputs, view, executor, frame);
    if (inputs.draws == nullptr) {
        emitter.shadows(shadows_through_target_);
        return;
    }
    const std::span<const WorldDraw> draws(inputs.draws->draws);
    const std::size_t ground_pass = std::min(inputs.draws->ground_pass_start, draws.size());
    for (const WorldDraw& entry : draws.first(ground_pass))
        emitter.emit(entry);
    emitter.shadows(shadows_through_target_);
    for (const WorldDraw& entry : draws.subspan(ground_pass))
        emitter.emit(entry);
}

bool ModelStage::upload(card::Executor& executor) {
    const bool pages = upload_pages(executor, pages_, impl_->slots, counts_, error_);
    const bool bright = upload_pages(executor, bright_pages_, impl_->bright_slots, counts_, error_);
    const bool shade =
        upload_pages(executor, impl_->shade_pages, impl_->shade_slots, counts_, error_);
    return pages && bright && shade;
}

const gw::SpritePages& ModelStage::shade_pages() const noexcept {
    return impl_->shade_pages;
}

const gw::SpritePages& ModelStage::body_image_pages() const noexcept {
    return impl_->body_images;
}

std::size_t ModelStage::mesh_bytes() const noexcept {
    std::size_t bytes = 0;
    for (const auto& [model, entry] : impl_->meshes)
        if (!entry.refused)
            bytes += gw::mesh_bytes(entry.mesh);
    bytes += impl_->body_mesh_bytes + impl_->body_source_bytes;
    return bytes;
}

std::size_t ModelStage::mesh_count() const noexcept {
    std::size_t count = 0;
    for (const auto& [model, entry] : impl_->meshes)
        if (!entry.refused)
            ++count;
    return count;
}

// ---------------------------------------------------------------------------
// Checks

double ModelRasterComparison::far_coverage_share() const noexcept {
    return drawn == 0 ? 0.0 : static_cast<double>(far_coverage) / static_cast<double>(drawn);
}

double ModelRasterComparison::far_share() const noexcept {
    const std::size_t both = same + phase + edge_colour + far_colours;
    return both == 0 ? 0.0 : static_cast<double>(far_colours) / static_cast<double>(both);
}

ModelRasterComparison compare_model_rasters(
    const uint8_t* card_rgba,
    const uint8_t* processor_rgb,
    uint32_t width,
    uint32_t height,
    const std::array<uint8_t, 3>& key
) {
    ModelRasterComparison result;
    const auto card_at = [&](uint32_t x, uint32_t y) {
        return card_rgba + (std::size_t{y} * width + x) * 4U;
    };
    const auto processor_at = [&](uint32_t x, uint32_t y) {
        return processor_rgb + (std::size_t{y} * width + x) * 3U;
    };
    const auto processor_drawn = [&](uint32_t x, uint32_t y) {
        const uint8_t* pixel = processor_at(x, y);
        return pixel[0] != key[0] || pixel[1] != key[1] || pixel[2] != key[2];
    };
    const auto close = [](const uint8_t* a, const uint8_t* b) {
        for (std::size_t channel = 0; channel < 3; ++channel)
            if (std::abs(int{a[channel]} - int{b[channel]}) > model_raster_tolerance)
                return false;
        return true;
    };
    // Whether a picture draws a colour, or anything, within one pixel of a
    // point.
    const auto processor_near = [&](uint32_t x, uint32_t y, const uint8_t* colour) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = static_cast<int>(x) + dx;
                const int ny = static_cast<int>(y) + dy;
                if (nx < 0 || ny < 0 || nx >= static_cast<int>(width) ||
                    ny >= static_cast<int>(height))
                    continue;
                const auto ux = static_cast<uint32_t>(nx);
                const auto uy = static_cast<uint32_t>(ny);
                if (!processor_drawn(ux, uy))
                    continue;
                if (colour == nullptr || close(processor_at(ux, uy), colour))
                    return true;
            }
        return false;
    };
    // Whether a picture draws every pixel within one pixel of a point: a
    // point that is not within a pixel of its edge.
    const auto processor_near_everywhere = [&](uint32_t x, uint32_t y) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = static_cast<int>(x) + dx;
                const int ny = static_cast<int>(y) + dy;
                if (nx < 0 || ny < 0 || nx >= static_cast<int>(width) ||
                    ny >= static_cast<int>(height))
                    continue;
                if (!processor_drawn(static_cast<uint32_t>(nx), static_cast<uint32_t>(ny)))
                    return false;
            }
        return true;
    };
    const auto card_near_everywhere = [&](uint32_t x, uint32_t y) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = static_cast<int>(x) + dx;
                const int ny = static_cast<int>(y) + dy;
                if (nx < 0 || ny < 0 || nx >= static_cast<int>(width) ||
                    ny >= static_cast<int>(height))
                    continue;
                if (card_at(static_cast<uint32_t>(nx), static_cast<uint32_t>(ny))[3] == 0)
                    return false;
            }
        return true;
    };
    const auto card_near = [&](uint32_t x, uint32_t y, const uint8_t* colour) {
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx) {
                const int nx = static_cast<int>(x) + dx;
                const int ny = static_cast<int>(y) + dy;
                if (nx < 0 || ny < 0 || nx >= static_cast<int>(width) ||
                    ny >= static_cast<int>(height))
                    continue;
                const uint8_t* pixel =
                    card_at(static_cast<uint32_t>(nx), static_cast<uint32_t>(ny));
                if (pixel[3] == 0)
                    continue;
                if (colour == nullptr || (pixel[3] == 255 && close(pixel, colour)))
                    return true;
            }
        return false;
    };
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            const uint8_t* card = card_at(x, y);
            const bool card_drawn = card[3] != 0;
            const bool drawn = processor_drawn(x, y);
            if (!card_drawn && !drawn)
                continue;
            ++result.drawn;
            if (card_drawn && drawn) {
                if (card[3] != 255) {
                    ++result.shadowed;
                    continue;
                }
                const uint8_t* processor = processor_at(x, y);
                if (close(card, processor))
                    ++result.same;
                else if (processor_near(x, y, card) && card_near(x, y, processor))
                    ++result.phase;
                else if (!processor_near_everywhere(x, y) || !card_near_everywhere(x, y))
                    ++result.edge_colour;
                else
                    ++result.far_colours;
                continue;
            }
            const bool near = card_drawn ? processor_near(x, y, nullptr) : card_near(x, y, nullptr);
            if (near)
                ++result.edge_coverage;
            else
                ++result.far_coverage;
        }
    }
    return result;
}

bool within_bounds(
    const ModelRasterComparison& comparison, const ModelRasterBounds& bounds
) noexcept {
    if (comparison.drawn == 0)
        return false;
    const bool coverage = comparison.far_coverage <= bounds.far_coverage_pixels ||
                          comparison.far_coverage_share() <= bounds.far_coverage_share;
    return coverage && comparison.far_share() <= bounds.far_share;
}

} // namespace oa::app::full
