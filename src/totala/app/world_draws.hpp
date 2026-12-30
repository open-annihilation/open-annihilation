// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// TA's plan of the battlefield's draws of one frame, in the order they draw:
// the shared record (oa/present/scene/frame.hpp) and what TA's rasteriser
// needs besides. The drawing thread works the list out first
// (Runtime::render_match_surface): everything drawing builds or changes on
// the way is done then, once, in the draws' order: the piece transforms, the
// units' cached images and silhouettes, the texture animations, the
// projectiles' models, the GAF frames decoded for the particles. The bands
// (world_bands.hpp) or the graphics card then draw the list, changing
// nothing of it. A large explosion file is drawn a frame at a time: each of
// its frames is rendered from the file's bytes as it is drawn, through a
// cache of rendered frames with a budget of bytes (GafFrameCache).
#pragma once

#include "oa/core/world.h"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/model/model_draw.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/model/rgb_bridge.hpp"
#include "oa/present/model/shadow_fade.hpp"
#include "oa/present/model/unit_supersampling.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/world_renderer.hpp"
#include "oa/present/world_renderer/world_fog.hpp"
#include "oa/sim/effect_particles.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "root_prefix_geometry.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <list>
#include <memory>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace oa::app {

/// How a point's height raises it on the battlefield frame.
enum class HeightLift : uint8_t {
    /// Half its height, rounded to the nearest pixel, halves away from zero.
    nearest,
    /// Half its whole map pixels of height, rounded down; at a scale, that
    /// times the scale, rounded. The game raises an explosion record's
    /// flash and sprite and a projectile's lens so, as it tests them
    /// against the battlefield (draw_explosions,
    /// projectile_lens_on_battlefield).
    down,
};

/// Projects a 16.16 world position onto the battlefield frame, raised by
/// its height as `lift` says.
///
/// x and z are signed, so a point left of or above the map lands left of or
/// above the map's edge on the frame. An odd height puts a point raised to
/// the nearest pixel one row above one raised down.
///
/// @param viewport battlefield viewport
/// @param position 16.16 x, height and z
/// @param lift how the height raises the point
/// @return frame point
[[nodiscard]] oa::present::world_renderer::ScreenPoint project_world_point(
    const oa::present::world_renderer::BattlefieldViewport& viewport,
    const std::array<uint32_t, 3>& position,
    HeightLift lift
) noexcept;

/// Returns where a 16.16 world position lies on the battlefield as the game
/// draws it unscaled: its whole map pixels from the viewport's camera,
/// raised by its height as `lift` says, from the viewport's corner, whatever
/// the viewport's scale. A sprite drawn there (blit_world_sprite) is laid on
/// a scene at any scale over the ground it stands on.
///
/// @param viewport battlefield viewport; its scale is not used
/// @param position 16.16 x, height and z
/// @param lift how the height raises the point
/// @return the place, in map pixels from the viewport's corner
[[nodiscard]] oa::present::world_renderer::ScreenPoint place_world_point(
    const oa::present::world_renderer::BattlefieldViewport& viewport,
    const std::array<uint32_t, 3>& position,
    HeightLift lift
) noexcept;

/// Tells whether a projectile's lens is drawn: whether the projectile's
/// position, placed on the game's screen as an explosion record's centre is
/// (draw_explosions), lies on the battlefield rectangle, its edges included.
///
/// The screen point is the position's whole map pixels less the camera's,
/// lifted by half its height rounded down, from the battlefield's corner
/// (battlefield_screen_x, battlefield_screen_y); the map pixels, the height
/// and the camera are each taken as signed 16-bit values. The lens is drawn
/// at that point (project_world_point with HeightLift::down).
///
/// @param view camera position and battlefield rectangle
/// @param position the projectile's 16.16 world position, x, height and z
/// @return true when its lens is drawn
[[nodiscard]] bool projectile_lens_on_battlefield(
    const oa::sim::effect_particles::ExplosionView& view, const std::array<uint32_t, 3>& position
) noexcept;

// The frame's draws, as the shared record declares them.
using WorldDrawKind = oa::present::scene::DrawKind;
using WorldDraw = oa::present::scene::Draw;
using oa::present::scene::DebrisDraw;
using oa::present::scene::FlashStrength;
using oa::present::scene::FragmentDraw;
using oa::present::scene::FramePoint;
using oa::present::scene::LineDraw;
using oa::present::scene::MeshDraw;
using oa::present::scene::ProjectileDraw;
using oa::present::scene::SpriteDraw;
using oa::present::scene::BeamDraw;
using oa::present::scene::BoltDraw;
using oa::present::scene::PackedPicture;
using oa::present::scene::PathPoint;
using oa::present::scene::RingDraw;
using oa::present::scene::SquareDraw;
using oa::present::scene::before_ground_pass;
using oa::present::scene::shadows_drawn;

/// Returns the model runtime's rotation words of a turn of the frame's.
///
/// @param turn the turn
/// @return the same three words
[[nodiscard]] inline oa::sim::model_runtime::RotationWords
rotation_words(const oa::present::scene::Turn& turn) noexcept {
    return {turn.xy, turn.xz, turn.yz};
}

/// What the model bridge draws a line with: one for each of the list's lines.
struct LineRaster {
    bool selection{};        ///< a selection box's line, drawn through the bridge
    uint8_t palette_index{}; ///< its palette index there; 0 for any other line
};

/// A unit or a 3D feature, as plan_unit_supersampled planned it.
struct ModelDraw {
    oa::present::model::ModelRef model{};
    /// A 3D feature draws through a stand-in unit record
    /// (WorldDrawList::stand_ins), whose place is kept here: model.unit is
    /// set to it when the feature draws. -1 for a unit.
    int32_t stand_in{-1};
    oa::present::model::SupersampledUnitPlan plan{};
    /// A 3D feature, cut off where the map the view shows ends
    /// (WorldDrawList::shown_map_width): its plan's region lies within the
    /// map already, and the Full tier's card clips it there.
    bool on_map{};
    /// Presentation transforms captured before deferred drawing can rebuild them.
    std::optional<oa::FixedVec3> shown_position{};
    std::vector<std::vector<oa::formats::objects3d::FixedVector3>> shown_vertices{};
    /// An explicit Enhanced prototype draws this owned prefix instead of
    /// materializing this instance's final-root vertex coordinates.
    std::optional<RootPrefixRecipe> root_prefix{};
    /// A proved invisible ordinary unit retained for indices and type verification.
    /// Its false linked plan emits no body, marker or shadow geometry.
    bool preplan_omitted{};
};

/// What the model bridge draws a projectile's 3DO object from (render types
/// 1, 3 and 6): one for each of the list's projectiles.
struct ProjectileRaster {
    /// The bridge region captured, in its 8-bit pixels. Rect32 is packed, so
    /// each draw's region is aligned: the bridge takes its fields by reference.
    alignas(4) oa::Rect32 region{};
    const oa::present::model::PreparedObject* body{};
    const oa::present::model::PreparedObject* child{}; ///< null for none
};

/// What the model bridge draws a debris piece from: one for each of the
/// list's pieces.
struct DebrisRaster {
    alignas(4) oa::Rect32 region{}; ///< the bridge region captured, in its 8-bit pixels
    const oa::present::model::PreparedObject* body{};
};

/// What the model bridge draws a shatter fragment from, written back at once:
/// one for each of the list's fragments.
struct FragmentRaster {
    alignas(4) oa::Rect32 region{}; ///< the bridge region captured, in its 8-bit pixels
    const oa::sim::effect_particles::ShatterFragment* fragment{};
    const oa::present::model::PreparedPrimitive* primitive{};
};

/// Bytes of pixels and coverage of decoded GAF frames a draw list keeps from
/// one frame's draws to the next (WorldDrawList::kept_decoded): 32 MiB, many
/// times what the frames of FX.GAF take.
inline constexpr std::size_t decoded_frames_kept_bytes = 32U * 1024U * 1024U;

/// Returns a world position as the frame's draws hold it.
///
/// @param position the 16.16 position
/// @return the same three values
[[nodiscard]] inline oa::present::scene::FixedPoint
scene_position(const oa::FixedVec3& position) noexcept {
    return {position.x, position.y, position.z};
}

/// Returns an object of a prepared model as the frame's draws name it.
///
/// @param object the model's object
/// @param prepared the object prepared for drawing
/// @param turn how it is turned
/// @return the part, valid while the prepared model lives
[[nodiscard]] inline oa::present::scene::ObjectPart object_part(
    const oa::formats::objects3d::Object& object,
    const oa::present::model::PreparedObject& prepared,
    const oa::sim::model_runtime::RotationWords& turn
) noexcept {
    return {&object, oa::present::model::mesh_object(prepared), {turn.xy, turn.xz, turn.yz}};
}

/// Returns the strategic dot the live view shows a unit as, positioned
/// without preparing a model.
///
/// @param unit the unit; null, a unit without an id and one attached to
///     another, which shares its carrier's dot, give a dot of no unit
/// @param shown where the frame shows it, which may be between ticks or on
///     another player's playout
/// @return the dot
[[nodiscard]] inline oa::present::scene::MarkerDraw
unit_marker_draw(const oa::Unit* unit, const oa::FixedVec3& shown) noexcept {
    if (unit == nullptr || unit->attach_parent != 0)
        return {0, 0, scene_position(shown)};
    return {unit->id, unit->owner_index, scene_position(shown)};
}

/// The battlefield's draws of one frame, in order, and what TA's bands draw
/// them from. clear_world_draws leaves the view, the shadow level, the flash
/// strength, the shown map, the thickness of lines, the shots' shadow and the
/// fog as they are.
struct WorldDrawList : oa::present::scene::Frame {
    oa::present::world_renderer::FogGrid fog_grid{}; ///< the grid `fog` shows
    std::vector<LineRaster> line_rasters;            ///< one for each of `lines`
    std::vector<ModelDraw> models;
    std::vector<oa::Unit> stand_ins;                  ///< 3D features' stand-in records
    std::vector<ProjectileRaster> projectile_rasters; ///< one for each of `projectiles`
    std::vector<DebrisRaster> debris_rasters;         ///< one for each of `debris`
    std::vector<FragmentRaster> fragment_rasters;     ///< one for each of `fragments`
    /// GAF frames decoded for the draws (particles, plasma and flames), each
    /// once, kept from one frame's draws to the next by the GAF frame's
    /// address; empty where the frame cannot be decoded. A map's elements
    /// stay where they are, so that the draws keep pointing at them.
    /// clear_world_draws lets them all go once they take more than
    /// decoded_frames_kept_bytes; the list itself goes with the match whose
    /// archives the addresses name.
    std::unordered_map<
        const oa::formats::gaf::Frame*,
        std::optional<oa::formats::gaf::RenderedFrame>>
        kept_decoded{};
    /// Bytes of pixels and coverage the frames of kept_decoded take.
    std::size_t kept_decoded_bytes{};
    /// The decoded frame of each GAF frame this frame's draws use, by the
    /// GAF frame's address; null for a frame that cannot be decoded.
    std::unordered_map<const oa::formats::gaf::Frame*, const oa::formats::gaf::RenderedFrame*>
        decoded_of;
    /// Frames of files drawn a frame at a time that this frame's draws use
    /// (ranged_frame), held so that the cache may let them go while the
    /// frame is drawn.
    std::vector<std::shared_ptr<const oa::formats::gaf::RenderedFrame>> held;
};

/// Describes a list's models in Frame::meshes, one for each of
/// WorldDrawList::models in their order, for the backends that read the
/// shared frame.
///
/// Called once every model of the frame is planned, for a frame such a
/// backend draws. The meshes point at the models' own records, which stay as
/// they are until the frame is drawn.
///
/// @param[in,out] list the draw list
/// @param renderer the drawing context its models were planned with
void describe_meshes(WorldDrawList& list, const oa::present::model::ModelRenderer& renderer);

/// Empties a draw list for the next frame, keeping its buffers.
///
/// The ground pass's start goes back to 0 with the draws. What holds for the
/// whole frame, such as its view, shadow level and fog, is left as it is for
/// the planner to set, and so are the decoded GAF frames (WorldDrawList::kept_decoded) while they take no
/// more than decoded_frames_kept_bytes.
///
/// @param[in,out] list the list
void clear_world_draws(WorldDrawList& list);

/// Lists a projectile's 3DO object. Its place in the order is
/// add_world_draw's.
///
/// @param[in,out] list the frame's list
/// @param shot the projectile
/// @param raster what the bridge draws it from
inline void
add_projectile(WorldDrawList& list, const ProjectileDraw& shot, const ProjectileRaster& raster) {
    list.projectiles.push_back(shot);
    list.projectile_rasters.push_back(raster);
}

/// Lists a debris piece. Its place in the order is add_world_draw's.
///
/// @param[in,out] list the frame's list
/// @param piece the piece
/// @param raster what the bridge draws it from
inline void add_debris(WorldDrawList& list, const DebrisDraw& piece, const DebrisRaster& raster) {
    list.debris.push_back(piece);
    list.debris_rasters.push_back(raster);
}

/// Lists a shatter fragment, covered as the face it broke from was. Its
/// place in the order is add_world_draw's.
///
/// @param[in,out] list the frame's list
/// @param fragment the fragment, which the bridge reads as it draws
/// @param object the prepared object it broke from
/// @param primitive the face it broke from, in the object's draw order
/// @param position where it is drawn, counted from the camera
/// @param spin how it is turned
/// @param region the bridge region it lies in
void add_fragment(
    WorldDrawList& list,
    const oa::sim::effect_particles::ShatterFragment& fragment,
    const oa::present::model::PreparedObject& object,
    uint32_t primitive,
    const oa::present::scene::FixedPoint& position,
    const oa::present::scene::Turn& spin,
    const oa::Rect32& region
);

/// Tells whether a point shows on the black past the edges of the map the
/// view shows, where no effect and no shot is drawn. A view held past the
/// edges, or zoomed out over a small map, has room for it.
///
/// @param list the frame's draws, whose map's size is set
/// @param position the point's 16.16 world position, x, height and z
/// @param turned the camera is turned or tilted, and what is high over the far
///     edge shows before the black, as it stands over the map
/// @return true when nothing of the map shows there
[[nodiscard]] bool shows_off_map(
    const WorldDrawList& list, const std::array<uint32_t, 3>& position, bool turned
) noexcept;

/// Sets how dark a frame's shadows are drawn, from the zoom the frame is
/// drawn at (oa::present::model::shadow_level), before the frame's draws
/// are worked out.
///
/// The list takes the level. At the game's own darkness the renderer's
/// shadows blend through the display's alpha table, as the game draws
/// them; lighter, through the table's faded rows for the models'
/// silhouettes and the projectiles' shadow sprite; at 0 the renderer's
/// shadow option is cleared for the frame, so that no unit or 3D feature
/// casts one, and the planner adds no shadow of a sprite feature or a
/// projectile (shadows_drawn).
///
/// @param[in,out] list the frame's list
/// @param[in,out] renderer the models' renderer, its graphics flags already the game's
/// @param[in,out] table the faded table, kept from frame to frame
/// @param display the models' display: its alpha table and palette
/// @param projectile_shadow the projectiles' shadow sprite; null or no data for none
/// @param zoom window pixels per map pixel
void set_frame_shadows(
    WorldDrawList& list,
    oa::present::model::ModelRenderer& renderer,
    oa::present::model::ShadowTable& table,
    const oa::present::model::ModelDisplay& display,
    const oa::Sprite* projectile_shadow,
    float zoom
);

/// Returns a GAF frame decoded for a frame's draws, decoding it the first
/// time any frame's draws ask for it.
///
/// @param[in,out] list the frame's list, which keeps the decoded frame
/// @param frame the GAF frame
/// @return the decoded frame, or null when it cannot be decoded
const oa::formats::gaf::RenderedFrame*
decoded_frame(WorldDrawList& list, const oa::formats::gaf::Frame& frame);

/// Returns the key (SpriteDraw::key) of a GAF frame decoded for the frame's
/// draws (decoded_frame, ranged_frame): the address of its record, which
/// lives in the match's archives, with the top bit set, so that it never
/// equals one made from a rendered frame. The rendered frame's own address
/// would not do, since it may go and another take its place.
///
/// @param frame the GAF frame's record
/// @return the key
[[nodiscard]] uint64_t sprite_key(const oa::formats::gaf::Frame& frame) noexcept;

/// Returns the key of a rendered frame the match keeps for a feature's
/// animation: its address.
///
/// @param frame the rendered frame
/// @return the key
[[nodiscard]] uint64_t sprite_key(const oa::formats::gaf::RenderedFrame& frame) noexcept;

/// Bytes of decoded pixels and coverage past which an explosion file is drawn
/// a frame at a time (draws_frame_by_frame): 16 MiB. The largest 3.1c
/// explosion file decodes to 2.5 MB.
inline constexpr uint64_t frame_by_frame_decoded_bytes = 16U * 1024U * 1024U;

/// Bytes of rendered frames a GafFrameCache keeps unless told otherwise:
/// 32 MiB, room for one frame of the largest a GAF holds, 4096 pixels square.
inline constexpr std::size_t gaf_frame_cache_bytes = 32U * 1024U * 1024U;

/// Tells whether a file is drawn a frame at a time, each frame rendered from
/// the file's bytes as it is drawn, rather than each sequence decoded whole
/// and kept: whether its pixels and coverage, decoded, take more than a
/// threshold.
///
/// @param checked the file, parsed with or without its pixels
/// @param threshold decoded bytes past which the file is drawn a frame at a time
/// @return true for a file over the threshold
[[nodiscard]] bool draws_frame_by_frame(
    const oa::formats::gaf::Archive& checked, uint64_t threshold = frame_by_frame_decoded_bytes
) noexcept;

/// Rendered frames of files drawn a frame at a time, kept from one frame's
/// draws to the next while together they fit a budget of bytes; to make
/// room, the frame drawn longest ago goes first. Frames are known by the
/// address of their GAF frame record, so the cache is cleared whenever the
/// records it was filled from go. It also remembers the frames that failed
/// to render, so that they are not read again.
class GafFrameCache {
  public:

    /// Creates an empty cache.
    ///
    /// @param budget most bytes of rendered pixels and coverage kept
    explicit GafFrameCache(std::size_t budget = gaf_frame_cache_bytes) noexcept;

    /// Returns a kept frame, which becomes the one drawn most recently.
    ///
    /// @param frame the GAF frame's record
    /// @return the rendered frame, or null when it is not kept
    [[nodiscard]] std::shared_ptr<const oa::formats::gaf::RenderedFrame>
    find(const oa::formats::gaf::Frame* frame);

    /// Keeps a rendered frame as the one drawn most recently, letting the
    /// frames drawn longest ago go until it fits the budget. A frame larger
    /// than the whole budget is not kept, and nothing goes for it.
    ///
    /// @param frame the GAF frame's record; a frame kept already is replaced
    /// @param rendered the frame rendered
    /// @return true when the frame is kept
    bool keep(
        const oa::formats::gaf::Frame* frame,
        std::shared_ptr<const oa::formats::gaf::RenderedFrame> rendered
    );

    /// Remembers that a frame failed to render.
    ///
    /// @param frame the GAF frame's record
    void mark_failed(const oa::formats::gaf::Frame* frame);

    /// Tells whether a frame failed to render.
    ///
    /// @param frame the GAF frame's record
    /// @return true once mark_failed named it, until the cache is cleared
    [[nodiscard]] bool failed(const oa::formats::gaf::Frame* frame) const;

    /// Lets every frame go and forgets the frames that failed.
    void clear() noexcept;

    /// Returns the bytes of rendered pixels and coverage kept.
    ///
    /// @return at most budget_bytes()
    [[nodiscard]] std::size_t kept_bytes() const noexcept { return kept_bytes_; }

    /// Returns how many frames are kept.
    ///
    /// @return the count
    [[nodiscard]] std::size_t kept_frames() const noexcept { return recent_.size(); }

    /// Returns the most bytes the cache keeps.
    ///
    /// @return the budget
    [[nodiscard]] std::size_t budget_bytes() const noexcept { return budget_bytes_; }

  private:

    /// A kept frame and the bytes it takes.
    struct Entry {
        const oa::formats::gaf::Frame* frame{};
        std::shared_ptr<const oa::formats::gaf::RenderedFrame> rendered;
        std::size_t bytes{};
    };

    std::size_t budget_bytes_{};
    std::size_t kept_bytes_{};
    std::list<Entry> recent_; ///< the frame drawn most recently first
    std::unordered_map<const oa::formats::gaf::Frame*, std::list<Entry>::iterator> entries_;
    std::unordered_set<const oa::formats::gaf::Frame*> failed_;
};

/// Returns a frame of a file drawn a frame at a time, rendered for a frame's
/// draws: the cache's copy, else the frame rendered from the file's bytes
/// (oa::formats::gaf::render_ranged) and kept in the cache.
///
/// The list holds the frame until it is cleared, so that the cache may let
/// it go while the frame is drawn. A frame larger than the cache's whole
/// budget is rendered for these draws alone and rendered again when drawn
/// again. A frame that fails to render is remembered by the cache and not
/// read again.
///
/// @param[in,out] list the frame's list, which holds the rendered frame
/// @param[in,out] cache the frames kept from one frame's draws to the next
/// @param frame the GAF frame, from a parse of the file without its pixels
/// @param reader where the file's bytes are read from
/// @param[out] failure receives the error of a frame that fails to render
///     for the first time; may be null
/// @return the rendered frame, or null when it cannot be rendered
const oa::formats::gaf::RenderedFrame* ranged_frame(
    WorldDrawList& list,
    GafFrameCache& cache,
    const oa::formats::gaf::Frame& frame,
    const oa::formats::gaf::ReadHooks& reader,
    std::optional<oa::formats::gaf::Error>* failure = nullptr
);

/// Adds a draw of a kind to the end of a list.
///
/// @param[in,out] list the list
/// @param kind its kind
/// @param index its place in its kind's list
void add_world_draw(WorldDrawList& list, WorldDrawKind kind, std::size_t index);

/// Adds a line of the frame (WorldDrawKind::line) to the end of a list.
///
/// @param[in,out] list the list
/// @param line the line, in frame pixels
void add_world_line(WorldDrawList& list, const LineDraw& line);

/// Adds a selection box's line (WorldDrawKind::selection_line) to the end of
/// a list.
///
/// @param[in,out] list the list
/// @param line the line, in map pixels from the camera
/// @param palette_index the palette index of its colour, which the model
///     bridge draws it in
void add_selection_line(WorldDrawList& list, const LineDraw& line, uint8_t palette_index);

} // namespace oa::app
