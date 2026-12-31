// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battlefield's draws of one Kingdoms frame, recorded in painter's order.
//
// Pictures, lines and points go into the shared record
// (oa/present/scene/frame.hpp), and so do the rings, the bolts, the posed
// models and the shots.
// What the game's 16-bit device draws of them, and of the terrain and the
// shroud, is kept beside it as textured rectangles with the device state each
// was drawn in.
#pragma once

#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/core/software_backend.hpp"
#include "oa/present/scene/frame.hpp"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <vector>

namespace oa::kingdoms::present::scene {

/// A sample no palette colour packs to, which marks the texels of a decoded
/// indexed picture that its file leaves out.
inline constexpr uint16_t uncovered_sample = 0x8000;

/// A textured or untextured rectangle, with the device state it draws in.
struct DeviceQuad {
    core::HandlerQuad vertices{}; ///< clockwise from the top left, frame pixels
    oa_ref32 texture{};           ///< zero for an untextured rectangle
    uint32_t blend{};             ///< nonzero to mix with what is under it
    uint32_t weighted{};          ///< nonzero to mix by the corners' alpha
    uint8_t keyed{};              ///< nonzero to leave the key out
    uint8_t index_key{};          ///< the key of an indexed texture
    uint16_t sample_key{};        ///< the key of a texture of samples
    /// Which of the frame's `meshes` can stand in for it, from 1; 0 for none.
    uint32_t mesh{};
};

/// Which of the frame's lists a rectangle belongs to.
enum class QuadList : uint8_t {
    ground, ///< the terrain, under every draw
    layers, ///< a model or a shot, at its place among the draws
    shroud, ///< the fog of war
};

/// The battlefield's draws of one frame, and what the 16-bit device draws
/// besides. Each `commit` of `draws` names its rectangle in `layers`. A model
/// or a shot has an entry of its own too, just before its rectangles: a
/// backend draws either the one or the others. The address in SpriteDraw::key
/// is the picture's LeafPicture.
struct KingdomsFrame : oa::present::scene::Frame {
    std::vector<DeviceQuad> ground{}; ///< drawn before the first of `draws`
    std::vector<DeviceQuad> layers{};
    std::vector<DeviceQuad> shroud{}; ///< drawn once `fog_start` draws are drawn
    /// The standing sprites that stay level over their world position as the
    /// view turns: indices into `sprites`, ascending.
    std::vector<uint32_t> labels{};
    /// The sprites that stand for a commit the device draws, just after them:
    /// indices into `sprites`, ascending.
    std::vector<uint32_t> shimmers{};
    /// The pictures of those, each at one address as the list grows.
    std::deque<oa::formats::gaf::RenderedFrame> pictures{};
    /// The colours of the glow over units under construction, at the tick
    /// they were made for, which a turned view lays over the units' own faces
    /// (MeshDraw::glow). They outlast the frame.
    oa::formats::gaf::RenderedFrame glow_pattern{};
    std::optional<uint32_t> glow_tick{};
    /// The rows of ShadowPicture, a buffer for each shadow.
    std::deque<std::vector<uint8_t>> shadow_rows{};
    std::vector<oa::present::scene::FogTile> fog_tiles{}; ///< what `fog` shows
    /// The sight cells of fog the walk submits past each edge of the view
    /// (ShroudFrame::beyond), which `fog` keeps too. Set before each walk.
    int32_t fog_beyond{};
    /// The points of `mesh_pieces`, a buffer for each mesh. A buffer keeps its
    /// place as the list grows.
    std::vector<std::vector<oa::present::scene::FixedPoint>> points{};
    std::size_t unplaced_points{}; ///< the points, of paths too, laid on the map's floor
    uint64_t revision{};           ///< changes each time the frame is emptied
};

/// A picture without layers, as the match keeps it. It stays at one address,
/// which names it in a frame's draws, until the match ends.
struct LeafPicture {
    const core::Picture* bound{}; ///< the record the device draws, with its texture
    const oa::formats::gaf::RenderedFrame* frame{};    ///< null for a file of colours
    const oa::present::scene::PackedPicture* packed{}; ///< null for a file of indices
    oa::present::PictureUse use{oa::present::PictureUse::feature};
    /// What the game's files name it (picture_name), empty for one no pack
    /// may replace.
    oa::present::scene::PictureName name{};
};

/// Finds what the match uploaded to its device.
struct DevicePictures {
    void* context{};
    /// Returns a live texture. Required.
    const core::SoftwareTexture& (*texture)(void* context, oa_ref32 handle){};
    /// Returns the picture whose texture this is. Required to record a sprite.
    const LeafPicture& (*leaf)(void* context, oa_ref32 handle){};
};

/// How a picture is drawn, and how it stands in the world.
struct SpriteRequest {
    core::PicturePoint at{}; ///< where its hotspot lies, frame pixels
    uint8_t shadow{};        ///< nonzero to mix it half and half
    int32_t fade{};          ///< a low byte other than 0 mixes it by `alpha`
    uint32_t alpha{};        ///< how strongly it covers, in the low byte
    /// Its height above the map in map pixels; none for one that lies flat.
    std::optional<int32_t> elevation{};
    bool attached{}; ///< its half mixed layers stand too, as a flame on a body does
    bool label{};    ///< its standing layers go into KingdomsFrame::labels
    /// One of the effects both games draw: smoke, a flame, an explosion or a
    /// shot's picture. Its layers are appended by the shared effect draws.
    bool effect{};
    /// A map feature's: its layers with an elevation are SpriteDraw::grounded.
    bool scenery{};
    bool lies{}; ///< it lies on the ground at its elevation, as a shadow does
    /// Its map place where it has no elevation, for a view from another side.
    std::optional<KingdomsPoint> place{};
};

/// What the match knows of a posed unit, feature or thrown piece.
struct MeshRequest {
    const oa::present::scene::MeshModel* model{};
    const void* pose{}; ///< as MeshDraw::pose
    uint32_t id{};      ///< the unit's slot
    uint32_t type{};
    uint8_t owner{};
    uint8_t team{};
    uint8_t colour_set{}; ///< the side's palette, or feature_colour_set
    KingdomsPoint position{};
    oa::present::scene::Turn turn{};
    uint32_t traits{}; ///< OA_KINGDOMS_TRAIT_* bits of its type
    bool lit{};
    bool structure{};
    bool own{};
    bool translucent{};
    bool scenery{};
    const oa::present::scene::FacePicture* cover{}; ///< as MeshDraw::cover
    std::optional<uint8_t> opacity{};               ///< as MeshDraw::opacity
    bool silhouette{};                              ///< it dies, and shows one index
    oa::present::scene::MeshCondition condition{};  ///< as MeshDraw::condition
    bool shows_cached{true};                        ///< the device draws its cached pieces
    bool shows_moving{true};                        ///< and the others
    /// A glow covers its cached pieces, drawn or not (record_shimmer).
    bool glows{};
    /// As MeshDraw::pose_revision, for a model whose pose the match can tell
    /// from the one before. None numbers the pose anew each frame.
    std::optional<uint64_t> pose_revision{};
};

/// An indexed picture the match keeps no longer than the walk.
struct LayerPicture {
    std::span<const uint8_t> pixels{}; ///< rows of `pitch` indices
    int32_t pitch{};
    int32_t width{};
    int32_t height{};
    int32_t origin_x{}; ///< its hotspot
    int32_t origin_y{};
    uint8_t key{};    ///< the index it leaves out
    int32_t scale{1}; ///< frame pixels to each of its own
};

/// Widens a sample to 8 bits a channel, as the player sees it.
///
/// @param sample 1-5-5-5 sample; the mark in its highest bit is left out
/// @return red, green and blue
[[nodiscard]] oa::present::scene::Rgb widen_sample(uint16_t sample) noexcept;

/// Packs a colour, giving back the sample widen_sample took.
///
/// @param colour red, green and blue
/// @param marked sets the highest bit
/// @return 1-5-5-5 sample
[[nodiscard]] uint16_t pack_colour(const oa::present::scene::Rgb& colour, bool marked) noexcept;

/// Empties a frame's lists for the next walk. The view stays.
///
/// @param[in,out] frame the frame
void clear_frame(KingdomsFrame& frame) noexcept;

/// Describes the part of the map the walk is about to draw.
///
/// @param[out] frame the frame whose view and shown map are set
/// @param game the match's camera, map size and sea level
/// @param width the frame's pixels across
/// @param height and down
/// @param clip the pixels that show the battlefield
void fill_view(
    KingdomsFrame& frame,
    const KingdomsGame& game,
    int32_t width,
    int32_t height,
    const oa::present::scene::FrameArea& clip,
    float scale = 1
) noexcept;

/// Records a batch of points or lines as the device would draw it.
///
/// A point is tested against the view's clip before its place is truncated,
/// and one without the mark is not drawn, so neither kind is recorded. A
/// point that is drawn is a pixel of an effect (a wake, a spray of drops, the
/// spots they leave): the shared effect draws append its square and, beside
/// it, its place in the world.
///
/// A line is recorded as a selection box's is (DrawKind::selection_line), in
/// map pixels, which a backend draws at the view's scale. A point's square is
/// recorded at that scale, and so are the path points of a ring or a bolt.
///
/// @param[in,out] frame the frame
/// @param primitive 1 for points, 2 for pairs, 3 for a strip; any other draws nothing
/// @param vertices map pixels from the camera, and colours; an odd pair's last point is left out
/// @param places where each vertex is in the world, 16.16, in the order of `vertices`. A
///     point past the end of them lies on the map's floor under its pixel, and a line has
///     no place in the world unless both its ends have one.
void record_lines(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places = {}
);

/// Records a batch of lines as rings: a ring is a run of the batch's lines
/// of one colour, each line two of the frame's path points. A line takes the
/// colour and the mark of the end it arrives at.
///
/// A path point whose place in the world is not given takes the map pixel it
/// shows over, at height 0: the batch does not say how high the line lies.
///
/// @param[in,out] frame the frame
/// @param primitive 2 for pairs, 3 for a strip
/// @param vertices map pixels from the camera, and colours; an odd pair's last point is left out
/// @param places where each vertex is in the world, 16.16, in the order of `vertices`
/// @return false for any other primitive, which records nothing
bool record_ring(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places = {}
);

/// Records one step of a bolt from the batch the game draws it with: five
/// pairs of points, the centre line first, then the lines one pixel and two
/// pixels to either side of it, on the axis the step is steeper along. A step
/// that starts where the frame's last draw ends, a bolt of the same colours,
/// is added to that bolt. Path points take their place in the world as a
/// ring's do.
///
/// @param[in,out] frame the frame
/// @param primitive 2 for pairs, the only primitive a step is drawn with
/// @param vertices the batch's points in map pixels from the camera, with their colours
/// @param places where each vertex is in the world, 16.16, in the order of `vertices`
/// @return false for a batch that is not such a step, which records nothing
bool record_bolt_step(
    KingdomsFrame& frame,
    int32_t primitive,
    std::span<const core::HandlerVertex> vertices,
    std::span<const KingdomsPoint> places = {}
);

/// Records a rectangle with the device's current state.
///
/// @param[in,out] frame the frame
/// @param list where it belongs; one of `layers` also takes a place in the draws
/// @param texture its texture, zero for none
/// @param quad clockwise corners
/// @param record the device state
void record_quad(
    KingdomsFrame& frame,
    QuadList list,
    oa_ref32 texture,
    const core::HandlerQuad& quad,
    const KingdomsSoftwareBackend& record
);

/// Records a picture and its layers, one sprite a leaf, in the order they
/// draw. The device's state changes as drawing the picture changes it.
///
/// @param[in,out] frame the frame, whose camera gives a standing picture its place
/// @param picture a bound picture
/// @param request how it is drawn
/// @param[in,out] backend the device whose state is changed; nothing is drawn
/// @param pictures the match's textures
void record_sprite(
    KingdomsFrame& frame,
    const core::Picture& picture,
    const SpriteRequest& request,
    core::SoftwareBackend& backend,
    const DevicePictures& pictures
);

/// Records a unit's health plate, a standing picture that stays level.
///
/// @param[in,out] frame the frame
/// @param plate the picture of its step
/// @param at where the plate's hotspot lies, frame pixels
/// @param unit where the unit is in the world
void record_plate(
    KingdomsFrame& frame, const LeafPicture& plate, core::PicturePoint at, const KingdomsPoint& unit
);

/// Records a rectangle of the fog of war, for the device and as the tiles of
/// Frame::fog it covers. The battlefield starts in the frame's top left corner.
///
/// @param[in,out] frame the frame, whose view is set; the first marks where the fog starts
/// @param quad a tile, or a row of tiles alike, whose corners' colours are black by how
///     hidden the ground is
/// @param record the device state
void record_shroud(
    KingdomsFrame& frame, const core::HandlerQuad& quad, const KingdomsSoftwareBackend& record
);

/// Records the shadow of a model that is recorded later in the walk, at its
/// place among the draws.
///
/// @param[in,out] frame the frame
/// @param picture the shadow; every index but the key is dark
/// @param ground the height it falls on, map pixels
/// @param opacity how dark, 255 the most, for one that fades in; none for half
/// @return the model's place in Frame::meshes, for record_mesh
[[nodiscard]] uint32_t record_shadow(
    KingdomsFrame& frame,
    const LayerPicture& picture,
    int32_t ground,
    std::optional<uint8_t> opacity
);

/// Records a posed model at its place among the draws.
///
/// @param[in,out] frame the frame, whose last pieces are the model's
/// @param request what the match knows of it
/// @param first_piece the first of those pieces in Frame::mesh_pieces
/// @param reserved the place record_shadow gave it, if it casts one
/// @return its place in Frame::meshes
uint32_t record_mesh(
    KingdomsFrame& frame,
    const MeshRequest& request,
    std::size_t first_piece,
    std::optional<uint32_t> reserved = {}
);

/// Records the glow over a unit under construction. The device draws the
/// commit that follows it instead. With `wearer` the glow is the model's too,
/// in the colours of KingdomsFrame::glow_pattern, for a view from another side.
///
/// @param[in,out] frame the frame
/// @param picture the glow's own copy of the unit's picture
/// @param at where its hotspot lies, frame pixels
/// @param unit where the unit is in the world
/// @param opacity how strongly it covers the unit, 255 the most
/// @param colour_set the set of the side's construction colours
/// @param wearer the unit's place in Frame::meshes, recorded with
///     MeshRequest::glows; none for a view from above
void record_shimmer(
    KingdomsFrame& frame,
    const LayerPicture& picture,
    core::PicturePoint at,
    const KingdomsPoint& unit,
    uint8_t opacity,
    uint8_t colour_set,
    std::optional<uint32_t> wearer = {}
);

/// Records the light of a burst or of a lightning's end as a flash that mixes
/// white into what is under it (FlashStrength::white), for a backend that
/// draws no rectangles. The device draws the light's rectangles instead, which
/// the frame holds already. A light with nothing in the view is not recorded.
///
/// @param[in,out] frame the frame, whose last rectangles are the light's
/// @param first the first of them in KingdomsFrame::layers
/// @param at the middle of the light, frame pixels
/// @param elevation its height above the map, map pixels
void record_light(
    KingdomsFrame& frame, std::size_t first, core::PicturePoint at, int32_t elevation
);

/// Records a shot's model at its place among the draws. Only the root object
/// of a shot is drawn.
///
/// @param[in,out] frame the frame, whose camera gives the shot its place
/// @param model the shot's model
/// @param point where it is in the world
/// @param turn how it is turned
/// @param colour_set the side's palette
void record_shot(
    KingdomsFrame& frame,
    const oa::present::scene::MeshModel& model,
    const KingdomsPoint& point,
    const oa::present::scene::Turn& turn,
    uint8_t colour_set
);

/// Returns the picture a recorded sprite draws.
///
/// @param sprite one of a KingdomsFrame's sprites
/// @return the match's picture
[[nodiscard]] const LeafPicture& leaf_of(const oa::present::scene::SpriteDraw& sprite) noexcept;

} // namespace oa::kingdoms::present::scene
