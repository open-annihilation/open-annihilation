// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The battlefield's draws of one Kingdoms frame, recorded in painter's order.
//
// Pictures, lines and points go into the shared record
// (oa/present/scene/frame.hpp), and so do the posed models and the shots.
// What the game's 16-bit device draws of them, and of the terrain, the health
// plates and the shroud, is kept beside it as textured rectangles with the
// device state each was drawn in.
#pragma once

#include "oa/kingdoms/core/combat/point.h"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/core/picture_tiles.hpp"
#include "oa/kingdoms/present/core/render_core_16.hpp"
#include "oa/present/scene/frame.hpp"

#include <cstddef>
#include <cstdint>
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
    /// A standing body, which keeps its foot and its elevation when the
    /// camera turns.
    bool upright{};
    int32_t foot{};                        ///< the row it stands on, frame pixels
    int32_t elevation{};                   ///< its height above the map, map pixels
    std::optional<KingdomsPoint> anchor{}; ///< the map pixel a screen picture goes with
    /// Which of the frame's `meshes` can stand in for it, from 1; 0 for none.
    uint32_t mesh{};
    bool cached{}; ///< it holds that mesh's pieces marked piece_cached, or else the others
};

/// Which of the frame's lists a rectangle belongs to.
enum class QuadList : uint8_t {
    ground, ///< the terrain, under every draw
    layers, ///< a model, a shot or a health plate, at its place among the draws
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
    /// The points of `mesh_pieces`, a buffer for each mesh. A buffer keeps its
    /// place as the list grows.
    std::vector<std::vector<oa::present::scene::FixedPoint>> points{};
    uint64_t revision{}; ///< changes each time the frame is emptied
};

/// A picture without layers, as the match keeps it. It stays at one address,
/// which names it in a frame's draws, until the match ends.
struct LeafPicture {
    const core::Picture* bound{}; ///< the record the device draws, with its texture
    const oa::formats::gaf::RenderedFrame* frame{};    ///< null for a file of colours
    const oa::present::scene::PackedPicture* packed{}; ///< null for a file of indices
    oa::present::PictureUse use{oa::present::PictureUse::feature};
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
    const oa::present::scene::FrameArea& clip
) noexcept;

/// Records a batch of points or lines as the device would draw it.
///
/// A point is tested against the view's clip before its place is truncated,
/// and one without the mark is not drawn, so neither kind is recorded.
///
/// @param[in,out] frame the frame
/// @param primitive 1 for points, 2 for pairs, 3 for a strip; any other draws nothing
/// @param vertices places in frame pixels and colours; an odd pair's last point is left out
void record_lines(
    KingdomsFrame& frame, int32_t primitive, std::span<const core::HandlerVertex> vertices
);

/// Records a rectangle with the device's current state.
///
/// @param[in,out] frame the frame
/// @param list where it belongs; one of `layers` also takes a place in the draws, and
///     the first of `shroud` marks where the fog starts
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

/// Records a posed model at its place among the draws.
///
/// @param[in,out] frame the frame, whose last pieces are the model's
/// @param request what the match knows of it
/// @param first_piece the first of those pieces in Frame::mesh_pieces
/// @return its place in Frame::meshes
uint32_t record_mesh(KingdomsFrame& frame, const MeshRequest& request, std::size_t first_piece);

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
