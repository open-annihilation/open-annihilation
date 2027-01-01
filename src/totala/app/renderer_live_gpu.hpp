// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "renderer_effects.hpp"
#include "renderer_live_overlay.hpp"
#include "renderer_proof_gpu.hpp"
#include "renderer_water.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/shader_packs/unit_shading.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string>
#include <vector>

struct SDL_GPUDevice;
struct SDL_GPUTexture;

namespace oa::app::renderer_live_gpu {

/// Hold a world-space vertex, atlas coordinates and interpolated attenuation and emission.
struct Vertex {
    float x{};
    float height{};
    float z{};
    float u{};
    float v{};
    float brightness{1}; ///< RGB multiplier in [0,1]
    float opacity{1};    ///< alpha multiplier in [0,1]
    float emission_r{};  ///< additive red channel in [0,1]
    float emission_g{};  ///< additive green channel in [0,1]
    float emission_b{};  ///< additive blue channel in [0,1]
    float terrain_x{};   ///< terrain atlas origin, or water depth for water/reflections
    float terrain_y{};   ///< terrain mip-chain origin in atlas pixels
    float
        terrain_size{}; ///< -7 filtered map feature, -6 nearest map feature, -5 submerged effect, -4 splash, -3 reflection, -2 water, -1 filtered, 0 nearest, 32, 16, 8 or 4 terrain at that many pixels a tile
    float terrain_known{1};          ///< terrain visibility in [0,1]
    float terrain_grey{};            ///< blend toward the adjacent grey mip chain in [0,1]
    float red{1}, green{1}, blue{1}; ///< material RGB modulation in [0,1]
    /// How much the water's effects drawn on the ground (Water ripples'
    /// motion, Underwater shimmer, Coastal waves' foam) show here, in [0,1]:
    /// the map picture's water art under a ground vertex
    /// (renderer_water::SurfaceCache::water_art), so that a bank painted as
    /// rock or sand below the sea stays as the map paints it; 1 for what
    /// stands in the simulation's water, such as units.
    float water_art{1};
};

/// The opacity of a face that keeps its depth and shows nothing: too faint to
/// change a colour of 8 bits, and not the zero the card leaves out.
inline constexpr float depth_only_opacity = 1.0F / 1024;

using Result = renderer_proof_gpu::Result;

/// A unit a graphics pack's shader draws: its vertices among the frame's,
/// counted from the frame's first vertex (the kept ground's first, when the
/// frame keeps one), the shader that draws them, and the inputs it reads.
/// render() draws such vertices after the rest of the scene, over the
/// picture finished so far, which the shader reads as `oa_scene`.
struct PackShadedRange {
    std::size_t first_vertex{};
    std::size_t vertex_count{};
    uint32_t shader{}; ///< index in the bound UnitShading's shaders
    present::shader_packs::UnitBlock block{};
};

/// The lights and heat render() adds to its picture on the card, as
/// renderer_effects::compose() adds them to a picture on the processor: in
/// its order, at its strengths and switches, each light reaching the
/// surfaces the frame itself draws in its reach, which the card finds from
/// the depth, opacity and fog of each pixel's surface as it draws it.
struct Lights {
    std::span<const renderer_effects::Source> sources{}; ///< in output pixels
    renderer_effects::Settings settings{};
    double simulation_seconds{};
};

/// The widest and tallest picture render() draws, and atlas it takes, in
/// pixels.
inline constexpr uint32_t largest_edge = 4096;

/// The most vertices render() draws in a frame.
inline constexpr std::size_t largest_vertex_count = 3 * 1024 * 1024;

/// Shared water animation controls; zero intensities leave source artwork unchanged.
struct WaterEffects {
    float ripples{};
    float coastal_waves{};
    float shimmer{};
    float reflections{};
    float sea_level{};
    float seconds{};
    float detail{1};
    renderer_water::Wind wind{}; ///< stable map flow and integrated surface travel
    float fine_detail{};         ///< close-range ripple layer, smoothly faded at distance
};

/// Root-prefix instances and submitted surface corners in one successful render.
struct RootPrefixDrawCounts {
    uint64_t instances{};
    uint64_t surface_indices{};
};

/// Own the persistent device, pipeline and frame resources; destroy before SDL quits.
struct Context {
    struct State;
    /// The drawing threads render() checks and copies a frame's vertices on;
    /// none does both on the calling thread. Not kept by the context.
    platform::job_pool::Pool* pool{};
    std::unique_ptr<State> state{};
    uint32_t actual_supersample{}; ///< successful last frame axis factor; zero before success
    /// The samples a pixel of the last frame that succeeded, before its
    /// supersampling: 4 where the card's multisampling took a 2x2 of them,
    /// else 1; zero before success.
    uint32_t actual_multisample{};
    /// Whether render() may take a 2x2 of the samples it is asked for as
    /// the card's 4x multisampling; false supersamples them all, as on a
    /// card without it.
    bool multisampling_allowed{true};
    /// SDL made no graphics device the renderer can draw with: none on
    /// Metal or Vulkan. render() answers unavailable from then on without
    /// trying again.
    bool device_unavailable{};
    /// Whether render() may add the lights it is given on the card; false
    /// leaves them to the caller, as on a card without the formats they need.
    bool lights_allowed{true};
    /// Whether the last frame that succeeded holds the lights it was given,
    /// added on the card; false when it was given none, or left them to the
    /// caller, which adds them to the picture itself.
    bool lights_drawn{};
    /// Whether the last frame that succeeded ran the depth pass (depth of
    /// field and haze by the camera depth the lights' surface keeps). False
    /// when the frame asked for neither, or the card keeps no such depth.
    bool depth_drawn{};
    /// A graphics device to draw on in place of one of the context's own,
    /// such as the one the game's window presents through; the context
    /// never destroys it. Set before the first frame; null opens one.
    SDL_GPUDevice* shared_device{};
    /// Whether render() leaves its picture on the card, for compose_overlay()
    /// and whatever presents it, in place of reading it back and waiting for
    /// the card to draw it. A frame whose lights the card cannot add is read
    /// back all the same, for the caller to add them.
    bool keep_on_card{};
    /// Whether the last frame that succeeded left its picture on the card,
    /// with nothing read back.
    bool kept_on_card{};
    /// Whether render() may draw the model draws it is given from the
    /// models it keeps on the card (draws_models); false leaves every model
    /// to the frame's vertices, as on a card that has none of them yet.
    bool models_allowed{true};
    /// Whether render() may place model vertices with the card's piece
    /// transforms (draws_placements); false leaves every model's vertices
    /// to the caller's floats, as on a card without the transforms.
    bool placement_allowed{true};
    /// Whether render() may draw strategic markers from their exact four corners.
    /// False retains the caller's ordinary triangle path.
    bool markers_allowed{true};
    /// Actual prefix instances and surface corners; cleared before every render
    /// attempt and published only after successful submission or readback.
    RootPrefixDrawCounts root_prefix_counts{};
    /// A turned photo's tile is one piece of a larger picture. The picture
    /// is tile_span pixels across, and this piece starts at tile_origin in
    /// it. When that picture's viewport fits the card, the card draws the
    /// picture's pixels, clipped to this piece, so a pixel lands where it
    /// does in the picture drawn whole. When it does not, the projection is
    /// offset onto this piece and the viewport is the piece. Zero span
    /// draws the piece as its own picture, as every other frame does.
    uint32_t tile_origin_x{};
    uint32_t tile_origin_y{};
    uint32_t tile_span_x{};
    uint32_t tile_span_y{};
    /// A check-only cap on a turned tile's viewport, in pixels. Zero leaves
    /// the card's own largest viewport. It bounds only a tile of a larger
    /// picture, not a picture drawn as itself.
    uint32_t viewport_limit{};
    /// How render() drew the last turned tile, for a check: true when the
    /// projection was offset onto the tile, and the longer side of the
    /// colour viewport it drew through, in pixels. Cleared by every frame
    /// that is not a tile of a larger picture.
    bool tile_shifted{false};
    uint32_t tile_viewport_side{};
    /// The units graphics packs' shaders draw this frame, in the order of
    /// their vertices, and the set those shaders belong to; render()
    /// compiles each shader of the set the first time it draws with this
    /// context's device. Empty, or a set that is not bound, draws every
    /// vertex as the frame gives it.
    std::span<const PackShadedRange> pack_shaded{};
    present::shader_packs::UnitShading* pack_shading{};
    /// Allocate the state without opening a device or window.
    Context();
    /// Release pending commands and GPU resources before the device.
    ~Context();
};

/// A rectangle of the atlas, in texels.
struct AtlasRegion {
    uint32_t x{};
    uint32_t y{};
    uint32_t width{};
    uint32_t height{};
};

/// Describe changed atlas rows since a known revision; end_row is exclusive.
/// An empty range preserves all texels. A missing or stale base revision uploads the full atlas.
struct AtlasUpdate {
    uint64_t previous_revision{};
    uint32_t first_row{};
    uint32_t end_row{};
    /// A second range of changed rows, uploaded apart from the first so that
    /// the rows between them are not: the rows the frame's own materials
    /// take, at the atlas's foot. Empty when the two are equal.
    uint32_t frame_first_row{};
    uint32_t frame_end_row{};
    /// Changed rectangles beside those rows, each uploaded alone rather than
    /// with the whole of every row it crosses: materials packed into room
    /// given back anywhere in the atlas.
    std::vector<AtlasRegion> regions{};
};

/// A run of a frame's vertices that were found drawable (drawable_vertices)
/// when they were made, and have been kept since.
struct CheckedVertices {
    /// The place of a run that is not among KeptGround::kept.
    static constexpr std::size_t sent = ~std::size_t{};

    std::size_t first_vertex{};
    std::size_t vertex_count{};
    /// Where the same vertices lie among KeptGround::kept, which the card
    /// draws them from.
    std::size_t kept_first{sent};
};

/// Tells whether render() can draw vertices with an atlas of this size, so
/// that a scene that keeps them has them checked once (KeptGround::checked).
bool drawable_vertices(
    std::span<const Vertex> vertices, uint32_t texture_width, uint32_t texture_height
) noexcept;

/// The ground at the start of a frame's vertices that a scene keeps from
/// frame to frame. render() looks through it only when its revision changes,
/// and then checks and sends only the parts the card does not hold.
struct KeptGround {
    std::size_t vertex_count{}; ///< the frame's first vertices that are the ground
    /// Changes whenever those vertices may have changed, and is never the
    /// same for two different grounds in any scene; zero for ground that is
    /// not kept, checked and uploaded with the frame's other vertices.
    uint64_t revision{};
    /// The kept ground a later frame takes, sent to the card ahead of it a
    /// slice a frame: render() checks what it sends of each slice, and takes
    /// them together as the kept ground,
    /// unchecked and not sent again, in the first frame whose kept ground
    /// has its revision, its vertices and the atlas size its slices were
    /// checked against, once every slice has come in order. Its vertices,
    /// all of them, the same in every frame that sends a slice.
    std::span<const Vertex> next{};
    uint64_t next_revision{}; ///< its revision; zero for none
    std::size_t next_first{}; ///< the first of its vertices to send this frame
    std::size_t next_count{}; ///< the vertices to send this frame
    /// Runs after the ground that render() need not check again, in order
    /// and apart from each other.
    std::span<const CheckedVertices> checked{};
    /// Vertices the card keeps from frame to frame beside the ground, for
    /// the checked runs that name a place among them: only those added since
    /// the last frame of the same revision are sent, and a run's own are not.
    std::span<const Vertex> kept{};
    /// Changes whenever vertices already given may have changed, and is never
    /// the same for two different lists; zero for none.
    uint64_t kept_revision{};
};

/// One in signed Q30, used by the root-prefix rotation coefficients.
inline constexpr int32_t root_prefix_coefficient_one = int32_t{1} << 30;

/// An owned zero-XZ prefix's point range, final XZ turn and root placement.
/// Points have no root placement; sine and cosine use signed Q30. Rotation
/// rounds each coordinate to the nearest fixed integer, ties to even, before
/// placement adds with 32-bit wrapping. World origin remains on the instance.
struct RootPrefixPose {
    uint32_t first_point{};
    uint32_t point_count{};
    int32_t sine{};
    int32_t cosine{root_prefix_coefficient_one};
    std::array<int32_t, 3> placement{};
};

/// A unit or feature render() draws from its type's model on the card
/// (ModelDraws): where its type's triangle corners, its vertices, its
/// pieces' frames and its textures lie, and its light.
struct ModelInstance {
    uint32_t corners{};        ///< its type's first triangle corner in ModelDraws::corners
    uint32_t corner_count{};   ///< its type's triangle corners
    uint32_t positions{};      ///< its first vertex in ModelDraws::positions
    uint32_t position_count{}; ///< its vertices
    uint32_t pieces{};         ///< its first piece in ModelDraws::piece_frames
    uint32_t piece_count{};    ///< its pieces
    uint32_t textures{};       ///< its first texture in ModelDraws::textures
    uint32_t texture_count{};  ///< its textures
    float brightness{1};       ///< RGB multiplier in [0,1], each corner's
    /// World x, height and z added to its positions; zero keeps world positions.
    std::array<float, 3> origin{};
    /// Zero selects posed float positions; otherwise one plus its root-prefix
    /// descriptor in ModelDraws::root_prefix_poses. The same type-local point
    /// ordinals name that descriptor's compact source range.
    uint32_t root_prefix{};
    /// Zero where its vertices are in ModelDraws::positions; otherwise one
    /// plus the placement in ModelDraws::placements the card places them by,
    /// and positions is that placement's first vertex among those placed.
    uint32_t placement{};
};

/// The vertices of an instance's type the card places through the
/// instance's piece records before the frame is drawn (ModelDraws::placements):
/// each through its piece and each parent up to the root exactly as the
/// model runtime places it, written as the turned view's x/65536,
/// height/65536 and -(z/65536). Instances whose pieces have the same records
/// share one.
struct ModelPlacement {
    uint32_t type_vertex{};  ///< its type's first vertex in ModelDraws::type_vertices
    uint32_t record{};       ///< its root's first piece record in ModelDraws::piece_records
    uint32_t vertex_count{}; ///< its type's vertices
    /// Its first vertex among those placed: each placement's follow the
    /// one before's.
    uint32_t first_vertex{};
    /// The least and the greatest x, height and z among the vertices it
    /// places, as the card writes them.
    std::array<float, 3> low{};
    std::array<float, 3> high{};

    /// Compares every field.
    [[nodiscard]] bool operator==(const ModelPlacement&) const = default;
};

/// Model draws render() draws together, before one of the frame's vertices:
/// a range of ModelDraws::indices, each naming an instance from the run's
/// first.
struct ModelRun {
    std::size_t vertex{};      ///< the frame's vertex the run is drawn before
    uint32_t first_index{};    ///< its first index in ModelDraws::indices
    uint32_t index_count{};    ///< its indices, three a triangle
    uint32_t first_instance{}; ///< the instance its indices count from
};

/// Instances of one type render() draws together, before one of the frame's
/// vertices: every corner of the type for each instance in a range of
/// ModelDraws::listed, as the instance's own triangles.
struct ModelGroup {
    std::size_t vertex{};    ///< the frame's vertex the group is drawn before
    uint32_t first_listed{}; ///< its first instance in ModelDraws::listed
    uint32_t listed_count{}; ///< its instances
    uint32_t corner_count{}; ///< its type's triangle corners
};

/// Shadows of one type render() casts together into the shadows' map: every
/// corner of the type for each cast in a range of ModelDraws::cast_listed,
/// as the cast's own triangles.
struct ShadowGroup {
    uint32_t first_listed{}; ///< its first cast in ModelDraws::cast_listed
    uint32_t listed_count{}; ///< its casts
    uint32_t corner_count{}; ///< its type's triangle corners
};

/// One strategic marker's already rounded world corners and constant colour.
/// The ordinary triangle fan is corners 0,1,2,0,2,3; no billboard arithmetic
/// is repeated by the card. UV and the remaining Vertex fields are shared.
struct MarkerInstance {
    std::array<std::array<float, 3>, 4> corners{}; ///< x, height and z, in fan order
    float brightness{1};
    std::array<float, 3> color{1, 1, 1}; ///< RGB modulation in [0,1]
};

static_assert(sizeof(MarkerInstance) == 16 * sizeof(float));

/// Consecutive marker instances drawn before one ordinary scene vertex.
struct MarkerRun {
    std::size_t vertex{};
    uint32_t first_instance{};
    uint32_t instance_count{};
};

/// The low bits of a ModelDraws index that name a triangle corner of its
/// instance's type; the bits above name the instance, from its run's first.
inline constexpr uint32_t model_corner_bits = 16;

/// The fields of a ModelDraws triangle corner's two words: the vertex below
/// model_piece_shift in the first and the piece above it; in the second, the
/// first frame's texture in the low model_texture_bits, the running frame's
/// in the next and the polygon's corner from model_polygon_corner_shift.
inline constexpr uint32_t model_piece_shift = 16;
inline constexpr uint32_t model_texture_bits = 14;
inline constexpr uint32_t model_polygon_corner_shift = 28;
/// The bit of a corner's second word set where its polygon is coloured with
/// the image key, which an instance drawing its picture leaves clear.
inline constexpr uint32_t model_image_key_bit = uint32_t{1} << 30;

/// The bits of an instance's piece word (ModelDraws::piece_frames): the
/// piece draws its first frame rather than its running one; the instance
/// draws the piece's polygons; the instance draws its picture, so a polygon
/// with model_image_key_bit is clear; the instance's picture casts the
/// piece's polygons but those with model_image_key_bit (a picture's shadow,
/// and a building's picture taken out of its silhouette); a building's
/// silhouette casts all the piece's polygons.
inline constexpr uint32_t model_piece_first_frame = 1;
inline constexpr uint32_t model_piece_drawn = 2;
inline constexpr uint32_t model_piece_picture = 4;
inline constexpr uint32_t model_piece_cast = 8;
inline constexpr uint32_t model_piece_silhouette = 16;

/// The places of a texture with no frame in ModelDraws::textures: a polygon
/// drawing it is drawn nowhere.
inline constexpr float model_texture_unfound = -1;

/// The most instances one run's indices name: a run's largest index stays
/// below 2^24, which every graphics interface draws.
inline constexpr uint32_t model_run_instances = 256;

/// The most instances render() draws in a frame.
inline constexpr std::size_t largest_model_instance_count = 32767;

/// What a shadow a model casts into the shadows' map takes of its model
/// (ShadowCast::kind): its picture as the game draws it, flat, or a
/// building's silhouette sheared a quarter across and up; or its picture
/// where it stands, taken out of the silhouette cast after it, which darkens
/// nothing.
inline constexpr uint32_t shadow_cast_picture = 0;
inline constexpr uint32_t shadow_cast_sheared = 1;
inline constexpr uint32_t shadow_cast_cut = 2;

/// A shadow a unit or feature drawn from its type's model casts
/// (ModelDraws::casts): its instance's triangles laid in the shadows' map,
/// shadow_offset_x right of the model and at the ground's height under it,
/// each texel it covers taking its light once.
struct ShadowCast {
    uint32_t instance{}; ///< its instance in ModelDraws::instances
    uint32_t kind{};     ///< shadow_cast_picture, shadow_cast_sheared or shadow_cast_cut
    float base{};        ///< the height of the model's base, world pixels
    float ground_half{}; ///< half the ground's height under it
    /// The height above the base a corner must pass to cast: none of a unit
    /// under the water, or of a digger under the ground, casts.
    float least_height{};
    float light{1}; ///< the light it leaves under it, in [0,1]
    /// Its depth in [0,1], a depth of its own: a cut shares the depth of
    /// the silhouette after it.
    float depth{};
    /// The model's place across and down the map, world pixels: its
    /// corners keep the whole pixels from it that the game's picture takes.
    float across{};
    float down{};
};

/// The map the units' shadows are cast into (ModelDraws::casts), over the
/// part of the map as the game paints it (a row down is half a pixel up)
/// the frame shows.
struct ShadowMap {
    float left{};      ///< the map's first texel's left edge, in map pixels
    float top{};       ///< its top edge, in painted rows
    float scale{1};    ///< map pixels a texel spans: 1, 2, 4 or 8
    uint32_t width{};  ///< the texels it needs across, at most largest_edge
    uint32_t height{}; ///< and down
};

/// The units and features render() draws from their types' models, which
/// stay on the card, rather than from the frame's vertices. Each triangle
/// corner a frame draws is an index into its instance's type's corners, and
/// the card takes its posed vertex, adds its instance's origin, and finds
/// its texture in the atlas; every other attribute is a model's in the frame's
/// vertices: the instance's brightness, full opacity, no emission or terrain
/// and no colour modulation. Compact strategic markers instead retain their
/// exact four world corners, brightness and owner colour in one packet.
struct ModelDraws {
    /// Every type's triangle corners, two words each: the vertex (its low 16
    /// bits) and the piece (its high 16 bits); the texture the corner's
    /// piece draws on its first frame (bits 0 to 13), the one it draws
    /// otherwise (bits 14 to 27) and the corner of its polygon (bits 28 and
    /// 29), which takes the texture's first or second place across (corners
    /// 1 and 2) and down (corners 2 and 3). The card keeps them: corners
    /// added after those of an earlier frame of the same revision are
    /// uploaded alone.
    std::span<const uint32_t> corners{};
    /// Changes whenever corners already given may have changed, and is never
    /// the same for two different lists of corners; zero for none.
    uint64_t corners_revision{};
    std::span<const ModelInstance> instances{};
    /// Posed x, height and z shared by instances; each component and each
    /// translated world component lies within +/-32768.
    std::span<const float> positions{};
    /// Each instance's pieces, a word each of model_piece_first_frame,
    /// model_piece_drawn, model_piece_picture, model_piece_cast and
    /// model_piece_silhouette.
    std::span<const uint32_t> piece_frames{};
    /// Each instance's textures, four values each in [0,1]: the atlas place
    /// across and down of a polygon's first corner, then of its third.
    std::span<const float> textures{};
    /// The triangles drawn, three corners each: a corner's instance less its
    /// run's first, above model_corner_bits, and its corner below.
    std::span<const uint32_t> indices{};
    /// The runs, in the frame's order: their vertices never go back.
    std::span<const ModelRun> runs{};
    /// The shadows cast into the shadows' map before the frame is drawn, as
    /// their groups list them (cast_groups); the frame's ground is then drawn
    /// again at shadow_vertex, darkened by it.
    std::span<const ShadowCast> casts{};
    ShadowMap shadow_map{};
    std::size_t shadow_vertex{}; ///< the frame's vertex the shadows are laid before
    std::size_t shadow_ground{}; ///< the frame's first vertices, the ground they lie on
    std::span<const MarkerInstance> markers{}; ///< owned exact world-space quadrilaterals
    /// Runs cover every marker once, in instance order, at nondecreasing
    /// triangle-aligned frame vertices, after all model runs at an equal
    /// vertex. Each marker counts as six vertices
    /// toward the same geometry limit as the ordinary triangle path.
    std::span<const MarkerRun> marker_runs{};
    std::array<float, 2> marker_uv{}; ///< the shared ordinary white material's centre
    /// Owned signed fixed XYZ, shared once per retained prefix and model type.
    /// Every point has its old root placement removed before it is published.
    std::span<const formats::objects3d::FixedVector3> root_prefix_points{};
    std::span<const RootPrefixPose> root_prefix_poses{};
    /// Every type's vertices as the card's piece transforms take them
    /// (present::gpu_world::card_type_vertices): four words a vertex, its
    /// piece within the instance and its loaded x, y and z. The card keeps
    /// them: vertices added after those of an earlier frame of the same
    /// revision are uploaded alone.
    std::span<const uint32_t> type_vertices{};
    /// Changes whenever type_vertices already given may have changed, and
    /// is never the same for two different lists; zero for none.
    uint64_t type_vertices_revision{};
    /// The pieces of the instances the card places
    /// (present::gpu_world::card_piece_records), eight words a piece.
    std::span<const uint32_t> piece_records{};
    /// The vertices the card places, after those of positions, before any
    /// model draw or shadow cast reads them (draws_placements).
    std::span<const ModelPlacement> placements{};
    /// The instances the groups draw, each its place in instances.
    std::span<const uint32_t> listed{};
    /// The groups, in the frame's order: their vertices never go back. A
    /// group draws each instance's corners of pieces with model_piece_drawn,
    /// leaving out a polygon whose texture has no frame (a negative first
    /// place across in textures), a polygon of the image key where the
    /// instance draws its picture, and every triangle facing away; the card
    /// culls them, so the frame's vertices count none of them.
    std::span<const ModelGroup> groups{};
    /// The casts the shadows' groups cast, each its place in casts; a cast
    /// none lists is not cast.
    std::span<const uint32_t> cast_listed{};
    /// The shadows' groups. A group casts each cast's corners of pieces its
    /// kind takes: model_piece_silhouette for a building's silhouette, which
    /// takes polygons of the image key too; model_piece_cast for every other
    /// kind, which leaves them out. As every cast, it leaves out the
    /// triangles whose corners run anticlockwise as laid. A texel takes each
    /// cast's light once, in whatever order the casts come, so long as a
    /// cut comes just before its silhouette.
    std::span<const ShadowGroup> cast_groups{};
};

/// Whether render() draws model draws on the card: once a frame has made
/// its device, unless Context::models_allowed is false. A caller asks before
/// it builds a frame, and gives model draws only then.
///
/// @param context the renderer's resources
/// @return true where render() takes ModelDraws
[[nodiscard]] bool draws_models(const Context& context) noexcept;

/// Whether render() places model vertices on the card
/// (ModelDraws::placements): where it draws models (draws_models), once the
/// card's piece transforms are ready, unless Context::placement_allowed is
/// false. A caller asks before it builds a frame, and gives placements only
/// then.
///
/// @param context the renderer's resources
/// @return true where render() takes placements
[[nodiscard]] bool draws_placements(const Context& context) noexcept;

/// Whether the already opened renderer can draw compact strategic markers.
/// @param context the renderer's resources
/// @return true after its optional marker pipelines have been made
[[nodiscard]] bool draws_markers(const Context& context) noexcept;

/// Returns the bytes staged for the last prepared model/marker upload.
/// @param context the renderer's existing resources
/// @return corner, frame and index bytes, and the types' vertices, piece records and
///     placements the card places vertices by; zero before the first such upload
[[nodiscard]] std::size_t model_upload_bytes(const Context& context) noexcept;

/// Whether render() adds the lights it is given on the card: once a frame has
/// made its device and found the formats the lights take, unless
/// Context::lights_allowed is false. Otherwise the caller adds them to the
/// picture read back, from the frame's own triangles.
///
/// @param context the renderer's resources
/// @return true where render() adds the lights itself
[[nodiscard]] bool draws_lights(const Context& context) noexcept;

/// The samples a picture of this size is drawn with. A supersample of 0 means
/// the picture does not fit, even at one sample a pixel.
struct Sampling {
    uint32_t supersample{1}; ///< samples along each axis of an enlarged target
    uint32_t multisample{1}; ///< samples a pixel the card takes, before that
};

/// The supersample and multisample a picture of this size is drawn at, for
/// the anti-aliasing asked for, on a card that does or does not multisample.
/// The fitting is the one render() uses: the asked factor is halved until the
/// enlarged target fits 4096 pixels a side, and a 2x2 of it is the card's
/// multisampling where that was asked for and the samples still fit.
///
/// @param width the picture, in pixels
/// @param height the picture, in pixels
/// @param requested_supersample the anti-aliasing asked for: 1, 2, 4, 8 or 16
/// @param device_multisamples true when the card multisamples and it is allowed
/// @return the sampling; supersample 0 when the picture cannot be drawn
[[nodiscard]] Sampling fitted_sampling(
    uint32_t width, uint32_t height, uint32_t requested_supersample, bool device_multisamples
) noexcept;

/// Whether the card multisamples the formats render() draws, as the last
/// query found. False before that query, and when multisampling is not allowed.
///
/// @param context the renderer's resources
/// @return true when a frame may take the card's multisampling
[[nodiscard]] bool device_multisamples(const Context& context) noexcept;

/// Depth of field and haze for one frame, drawn after the lights from the
/// camera depth the lights' surface keeps. Larger depth is nearer. A blur of
/// 0 leaves that pixel sharp. A haze of 0 leaves its colour. The pass is not
/// run when both are 0, so the picture stays the one the lights left.
struct DepthCue {
    float focus{};      ///< camera depth that stays sharp
    float range{};      ///< camera-depth units that stay sharp around focus
    float blur_scale{}; ///< pixels of blur per camera-depth unit past range
    float max_blur{};   ///< widest blur, in the picture's pixels
    float haze{};       ///< 0 to 1, how far the far end fades toward the colour
    float haze_red{};   ///< the haze colour, 0 to 1
    float haze_green{}; ///< the haze colour, 0 to 1
    float haze_blue{};  ///< the haze colour, 0 to 1
    float near_depth{}; ///< camera depth treated as near; farness is 0 there
    float depth_span{}; ///< camera-depth units from near_depth to the far end
};

/// Render world triangles through a pixel-space affine projection without a window.
/// Reuse shaders and buffers across frames, uploading the atlas only when its revision
/// or dimensions change. Readback waits for completion before returning RGBA8 pixels.
/// Failure clears output_rgba and reports its cause; the caller chooses a fallback.
/// @param[in,out] context persistent GPU resources; SDL video must be initialized
/// @param vertices triangle list within +/-32768 world units; nonempty unless models
///        contains compact markers. UVs, brightness, opacity and emission in [0,1]
/// @param texture_rgba packed source RGBA8 pixels; filtered terrain owns a 64x64
///        rectangle: colour and grey 32x64 chains side by side. Each chain stacks
///        square mip levels 32,16,8,4,2,1 at row offsets 0,32,48,56,60,62.
///        Terrain UVs span the base colour tile edges; sprites keep nearest sampling.
/// @param texture_width atlas width in pixels, from 1 through 4096
/// @param texture_height atlas height in pixels, from 1 through 4096
/// @param atlas_revision revision changed whenever atlas pixels change
/// @param output_width target width in pixels, from 1 through 4096
/// @param output_height target height in pixels, from 1 through 4096
/// @param projection three affine rows for pixel x, pixel y and depth; world order
///        x,height,z,1; larger depth is nearer, with clipping at +/-65536
/// @param[out] output_rgba packed target pixels; background is opaque black
/// @param[out] error failure or unavailable reason
/// @param requested_supersample axis sample factor 1,2,4,8 or16; halved until the
///        enlarged target fits 4096 pixels per axis. Above 1, where the card multisamples
///        the formats 4 times (and Context::multisampling_allowed), a 2x2 of it is the
///        card's multisampling, which needs no enlarged target: the factor drawn is then
///        half that, at least 1, while the samples drawn fit 4096 by 4096. Multisampled
///        pixels are averaged by the card and an enlarged target GPU box-filtered before
///        readback
/// @param atlas_update optional changed rows and rectangles; ignored after creation, resizing
///        or a revision gap
/// @param water optional water animation, sea level and distance attenuation
/// @param ground optional kept ground at the start of vertices, a whole number of
///        triangles; vertices must hold the same ground while its revision is unchanged
/// @param while_drawing optional work for the caller while the card draws: called once,
///        when the frame has been submitted and before render() waits for it
/// @param lights optional lights added to the picture before readback where the card has
///        the formats they need and Context::lights_allowed; Context::lights_drawn says
///        whether they were
/// @param models optional units and features drawn from their types' models on the card,
///        each run before its vertex of the frame, the lights' surface included; only
///        where draws_models() says so. Compact marker runs require draws_markers().
///        With no model runs or casts, unused model arrays are ignored, including
///        on marker-only frames; they are neither validated nor uploaded.
/// @param depth optional depth of field and haze, drawn after the lights from the
///        camera depth that surface keeps. Ignored when the card has no such depth
///        (draws_lights is false). Context::depth_drawn says whether the frame ran it.
///        A null cue, or a cue whose blur and haze are both zero, leaves the picture
///        unchanged
/// @return success; unavailable where SDL makes no device on Metal or Vulkan; or failed for
///         invalid input or GPU errors. With Context::keep_on_card, and lights the card adds
///         or none, the picture stays on the card: output_rgba is left empty, render()
///         returns once the frame is submitted and while_drawing has run, and
///         Context::kept_on_card says so
Result render(
    Context& context,
    std::span<const Vertex> vertices,
    std::span<const uint8_t> texture_rgba,
    uint32_t texture_width,
    uint32_t texture_height,
    uint64_t atlas_revision,
    uint32_t output_width,
    uint32_t output_height,
    const std::array<float, 12>& projection,
    std::vector<uint8_t>& output_rgba,
    std::string& error,
    uint32_t requested_supersample = 1,
    const AtlasUpdate* atlas_update = nullptr,
    const WaterEffects* water = nullptr,
    const KeptGround* ground = nullptr,
    const std::function<void()>& while_drawing = {},
    const Lights* lights = nullptr,
    const ModelDraws* models = nullptr,
    const DepthCue* depth = nullptr
);

/// Opens the graphics device render() draws on, where it is not yet open:
/// Context::shared_device where it is set.
///
/// @param[in,out] context the persistent GPU resources
/// @return the device; null where SDL makes none (Context::device_unavailable)
SDL_GPUDevice* device(Context& context);

/// Compiles the shaders of a set not tried yet for the context's device, as
/// render() does before it draws with them, so that the first scene built
/// after it already holds the units they draw. Without an open device it
/// does nothing.
///
/// @param[in,out] context the persistent GPU resources
/// @param[in,out] shading the bound set, whose states it settles
void ready_pack_shaders(Context& context, present::shader_packs::UnitShading& shading);

/// Returns the graphics device render() draws on where it is open, without
/// opening one: Context::shared_device where it is set, else the device
/// render() or device() opened.
///
/// @param context the persistent GPU resources
/// @return the device; null before one is open, or where SDL made none
[[nodiscard]] SDL_GPUDevice* opened_device(const Context& context) noexcept;

/// The viewport the card accepts: its longest side, and the corners a
/// viewport may start and end at.
struct ViewportBounds {
    uint32_t limit{4096};    ///< the smaller of the card's widest and tallest viewport
    float min_corner{-8192}; ///< the least coordinate a viewport may touch
    float max_corner{8191};  ///< the greatest coordinate a viewport may touch
};

/// The viewport the card allows. A null device, or a card whose limit cannot
/// be read, is the smallest a card must allow: 4096 pixels, from -8192 to
/// 8191. The same card is read once.
///
/// @param device the graphics device render() draws on
/// @return the viewport
[[nodiscard]] ViewportBounds viewport_bounds(SDL_GPUDevice* device);

/// What the processor painted over the turned view, for compose_overlay().
struct Overlay {
    /// The overlay canvas as ARGB8888 words, as convert_rgb24_keyed_overlay_argb
    /// writes it: 0 where the canvas holds its key, else its colour, opaque,
    /// before the display gamma. The picture's size, `width` * 4 bytes a row.
    std::span<const uint8_t> canvas{};
    /// For each band of band_rows rows, 1 where the canvas holds an opaque
    /// pixel; a band clear now and at the last overlay is not sent again.
    std::span<const uint8_t> opaque_bands{};
    uint32_t band_rows{1};
    /// The operations on the picture under the canvas, laid out for the card.
    const renderer_live_overlay::Packed* operations{};
    /// The palette lines of text are reduced to,
    /// renderer_live_overlay::palette_entry_bytes an entry; empty for none.
    std::span<const uint8_t> palette{};
    /// The display gamma's table; null for a gamma of 1.
    const std::array<uint8_t, 256>* gamma{};
};

/// Adds what the processor painted over the turned view to the picture the
/// last frame left on the card, as renderer_live_overlay::compose adds it on
/// the processor, then the display gamma, into the composed texture
/// (composed()), on the card: submitted with nothing waited for, so that
/// whatever presents the texture next draws it after.
///
/// @param[in,out] context the persistent GPU resources, whose last frame left
///        its picture on the card (Context::kept_on_card)
/// @param overlay what was painted over it
/// @param[out] error the failure's reason
/// @return success; failed where no picture is on the card, the card lacks a
///         format the overlay takes, or a GPU call fails
Result compose_overlay(Context& context, const Overlay& overlay, std::string& error);

/// Returns the texture compose_overlay() drew: RGBA8, the picture's size,
/// opaque, sampled; null before it drew one. The context keeps it, made
/// again only when the picture's size changes.
///
/// @param context the persistent GPU resources
/// @return the texture, owned by the context
[[nodiscard]] SDL_GPUTexture* composed(const Context& context);

/// Returns the picture the last frame left on the card, before any overlay:
/// RGBA8, the picture's size, opaque, sampled. It lasts until the next
/// render().
///
/// @param context the persistent GPU resources
/// @return the texture, owned by the context; null where the last frame was read back
[[nodiscard]] SDL_GPUTexture* kept_picture(const Context& context);

/// Reads back the picture the last frame left on the card, as render() reads
/// it back otherwise, waiting for the card to finish it.
///
/// @param[in,out] context the persistent GPU resources
/// @param[out] output_rgba packed RGBA8 pixels, the picture's size; empty on failure
/// @param[out] error the failure's reason
/// @return success; failed where no picture is on the card or a GPU call fails
Result read_picture(Context& context, std::vector<uint8_t>& output_rgba, std::string& error);

/// Reads back the texture compose_overlay() last drew, waiting for the card.
///
/// @param[in,out] context the persistent GPU resources
/// @param[out] output_rgba packed RGBA8 pixels; empty on failure
/// @param[out] error the failure's reason
/// @return success; failed before compose_overlay() drew one or where a GPU call fails
Result read_composed(Context& context, std::vector<uint8_t>& output_rgba, std::string& error);

} // namespace oa::app::renderer_live_gpu
