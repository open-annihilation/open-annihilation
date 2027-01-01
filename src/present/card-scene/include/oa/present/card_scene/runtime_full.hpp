// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Full tier's scene builder: the stages that turn the planner's
// battlefield draws (scene/frame.hpp) into a card command list (card.hpp),
// which the Full branch of the presentation (runtime_full.cpp) runs on the
// card once per presented frame. This header holds what every stage
// shares, the view a frame is built for, and two of the stages: the sprite
// stage (runtime_full_sprites.cpp), the list's sprites, particle squares,
// lines and selection lines from the sprite pages, and the model stage
// (runtime_full_models.cpp), the list's units, 3D features, projectiles,
// debris and shatter fragments as meshes, with their shadows drawn into a
// transparent shadow target and composed once at half darkness, lighter as
// the view zooms out and not at all from a quarter out (the list's
// shadow_level); a feature's shadow frame on the sprite
// stage fades the same way. The
// terrain stage is oa/present/card_scene/full_terrain.hpp and the fog passes are full_fog.hpp,
// both pure. The branch walks the list once and hands each draw to the
// stage of its kind, so that sprites and models keep the painter's order
// the planner laid down. Nothing here reads the Runtime, so a stage is
// tested on its own; the standard and Basic tiers never reach it.
#pragma once

#include "oa/present/card.hpp"
#include "oa/present/card/executor.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/present/gpu_world/sprite_pages.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/surface.h"
#include "oa/present/card_scene/body_lod_counts.hpp"
#include "oa/present/card_scene/frame_turn.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace oa::app::full_fog {
struct ClassicShapes;
} // namespace oa::app::full_fog

namespace oa::platform::job_pool {
class Pool;
} // namespace oa::platform::job_pool

namespace oa::app::card_scene {
class MaterialsStage;
} // namespace oa::app::card_scene

namespace oa::app::full {

namespace card = oa::present::card;

/// The frame's draw kinds and draws, as the shared frame names them.
using WorldDrawKind = oa::present::scene::DrawKind;
using WorldDraw = oa::present::scene::Draw;
using oa::present::scene::DebrisDraw;
using oa::present::scene::FlashStrength;
using oa::present::scene::FragmentDraw;
using oa::present::scene::LineDraw;
using oa::present::scene::MeshDraw;
using oa::present::scene::ProjectileDraw;
using oa::present::scene::BeamDraw;
using oa::present::scene::BoltDraw;
using oa::present::scene::FramePoint;
using oa::present::scene::PackedPicture;
using oa::present::scene::PathPoint;
using oa::present::scene::RingDraw;
using oa::present::scene::SpriteDraw;
using oa::present::scene::SquareDraw;

// ---------------------------------------------------------------------------
// What every stage shares

/// A call only the Full tier makes failed: a page or target the executor
/// could not make or fill, or a frame it refused. The presentation drops
/// the tier for the run and presents the frame as Basic does.
class CardError : public std::runtime_error {
  public:

    using std::runtime_error::runtime_error;
};

/// A frame the executor refused before drawing anything of it: one the
/// stages built wrong, which no driver caused. The presentation drops the
/// tier for the run as for any CardError, but strikes nothing against the
/// driver.
class FrameRefusedError : public CardError {
  public:

    using CardError::CardError;
};

/// The view a frame's stages draw through: where the battlefield lies in
/// the target, the zoom the list was planned at, and what every vertex is
/// moved and scaled by.
struct SceneView {
    /// The battlefield's top-left corner in the target, in target pixels.
    float origin_x{};
    float origin_y{};
    /// Target pixels per layout pixel: 1 where the renderer's logical
    /// presentation maps layout pixels onto the display itself.
    float scale{1.0F};
    /// Screen pixels per map pixel the list was planned at: the zoom.
    float zoom{1.0F};
    /// How far past the camera's map pixel the view is drawn, in map
    /// pixels from 0 to 1: every vertex moves by its negative times the
    /// zoom, so that everything drawn moves together between map pixels.
    oa::present::scene::ViewOffset offset{};
    /// The battlefield in layout pixels, which every batch's scissor clips to.
    int32_t width{};
    int32_t height{};
    /// The map pixel the battlefield's top-left corner shows: the camera,
    /// from which the fog's cells are counted, so that a sprite takes the
    /// fog's state at the point it is drawn at, as the fog lays its tiles
    /// over the picture by map column and row alone.
    int32_t camera_x{};
    int32_t camera_y{};
    /// The target the stages draw into; none for the frame's final target.
    card::TargetHandle target{};
    /// Where a photo tile's draw sits in the whole photo, across, in the
    /// same pixels the vertices are placed in: the photo's draw, before the
    /// card multiplies by the target's factor. Zero while a frame or a whole
    /// photo is drawn.
    float strip_anchor_x{0.0F};
    /// Where a photo tile's draw sits in the whole photo, down, in those
    /// same pixels. Zero while a frame or a whole photo is drawn.
    float strip_anchor_y{0.0F};
    /// The tile's map column in the whole photo, in map pixels. A corner is
    /// shifted by it before the conversion to float, so the vertex is the
    /// whole photo's, and the draw origin is then subtracted. Zero while a
    /// frame or a whole photo is drawn.
    int32_t tile_map_x{0};
    /// The tile's map row in the whole photo, in map pixels. Zero while a
    /// frame or a whole photo is drawn.
    int32_t tile_map_y{0};
    /// The card multiplies a vertex by this when it draws into the target.
    /// One for the window and for a target made at factor one. A photo
    /// tile subtracts its draw origin as this many of the target's pixels.
    uint32_t target_factor{1};
    /// The card's renderer truncates a vertex times the target's factor
    /// toward zero before it draws. SDL's software renderer does.
    bool truncate_geometry{false};
    /// Models' faces and lines are to show at each pixel what lies at its
    /// centre on such a renderer too (card::Batch::keeps_fractions).
    bool keeps_fractions{false};
};

/// The pixel a photo tile submits so a renderer that truncates
/// `position * factor` toward zero draws the whole photo's pixel minus a
/// whole number of the target's pixels.
///
/// `placed` is that whole-photo pixel with the tile's draw origin already
/// subtracted, in the pixels the vertices are stored in. `draw_origin` is
/// the origin on this axis, in those pixels. `factor` is the target's
/// supersampling factor. The result is `placed` when that truncation
/// already lands on the shifted pixel, and when there is nothing to subtract.
///
/// @param placed the vertex, in the target's pixels, draw origin subtracted
/// @param draw_origin the tile's draw origin on this axis, in those pixels
/// @param factor the target's supersampling factor, at least 1
/// @return the pixel to submit
[[nodiscard]] inline float
truncated_tile_pixel(float placed, float draw_origin, float factor) noexcept {
    if (!(factor > 0.0F) || draw_origin == 0.0F)
        return placed;
    const float whole = placed + draw_origin;
    const int want = static_cast<int>(whole * factor) - static_cast<int>(draw_origin * factor);
    const int got = static_cast<int>(placed * factor);
    if (want == got)
        return placed;
    return static_cast<float>(want) / factor;
}

/// Returns the target pixels one map pixel covers in a view.
///
/// @param view the view
/// @return the zoom times the view's scale
[[nodiscard]] float pixels_per_map_pixel(const SceneView& view) noexcept;

/// Returns the part of a scissor that lies over the map a view shows, where
/// a feature's draws are cut off, as the terrain ends there.
///
/// A map pixel's left edge lands `(pixel - camera_x - offset.x) * zoom *
/// scale` target pixels right of the battlefield's corner, and its top edge
/// likewise; the map's edges are rounded to the nearest pixel edge.
///
/// @param view the view: its camera, offset, zoom and scale
/// @param corner_x the battlefield's top-left corner in the scissor's target
/// @param corner_y its row
/// @param map_width map pixels across the map the view shows
/// @param map_height map pixels down
/// @param scissor the scissor, in the same target
/// @return the part of the scissor over the map; no width or no height when
///     the map lies wholly off it
[[nodiscard]] inline card::Rect shown_map_scissor(
    const SceneView& view,
    float corner_x,
    float corner_y,
    int32_t map_width,
    int32_t map_height,
    const card::Rect& scissor
) noexcept {
    const double pixel = static_cast<double>(view.zoom) * static_cast<double>(view.scale);
    const auto edge = [pixel](float corner, double from_camera) {
        return std::llround(static_cast<double>(corner) + from_camera * pixel);
    };
    const int64_t left = std::max<int64_t>(
        scissor.x, edge(corner_x, -static_cast<double>(view.camera_x) - view.offset.x)
    );
    const int64_t top = std::max<int64_t>(
        scissor.y, edge(corner_y, -static_cast<double>(view.camera_y) - view.offset.y)
    );
    const int64_t right = std::min<int64_t>(
        int64_t{scissor.x} + scissor.width,
        edge(corner_x, static_cast<double>(map_width) - view.camera_x - view.offset.x)
    );
    const int64_t bottom = std::min<int64_t>(
        int64_t{scissor.y} + scissor.height,
        edge(corner_y, static_cast<double>(map_height) - view.camera_y - view.offset.y)
    );
    return {
        static_cast<int32_t>(left),
        static_cast<int32_t>(top),
        static_cast<int32_t>(std::max<int64_t>(0, right - left)),
        static_cast<int32_t>(std::max<int64_t>(0, bottom - top))
    };
}

/// The viewer's sight, from which a stage tells the fog's state at a cell:
/// the sight grid's cells of fog_tile_pixels map pixels a side.
struct SightView {
    std::span<const uint16_t> coverage{};    ///< stamps of the viewer seeing each cell
    std::span<const uint16_t> player_bits{}; ///< the players that have mapped each cell
    int32_t width{};                         ///< cells across
    int32_t height{};                        ///< cells down
    /// The bits of player_bits that show a cell as explored: the viewer's,
    /// and under allied vision those of the players who ally it
    /// (Runtime::allied_mapped_bits).
    uint16_t mapped_bits{};
    /// The bits of mapped_bits that are other players': under permanent line
    /// of sight the ground only they mapped is drawn out of sight
    /// (scene::cell_shown_in_sight); 0 without allied vision.
    uint16_t shared_bits{};
    bool line_of_sight{}; ///< the line-of-sight rule is on
    bool mapping{true};   ///< the mapping rule is on
    /// The dithered option: the fog dithers the cells out of sight instead
    /// of greying them, so a sprite under one is drawn in colour.
    bool dithered{};
};

/// What the fog shows of a cell.
enum class CellFog : uint8_t {
    seen,   ///< in sight: drawn in colour
    unseen, ///< out of sight, under the line-of-sight rule: drawn greyed
    /// Never mapped, under the mapping rule, and not out of sight: drawn
    /// in colour, under the black pass that covers never-mapped ground.
    unmapped,
};

/// Returns the fog's state at a map pixel, as the fog grid marks the
/// cell's corners: out of sight where the line-of-sight rule grays it,
/// else never mapped where the mapping rule blacks it out, else in sight.
/// A pixel off the sight grid, or off the map, is in sight, since the fog
/// marks nothing there.
///
/// @param sight the viewer's sight
/// @param map_x map pixel column
/// @param map_z map pixel row
/// @return the state
[[nodiscard]] CellFog cell_fog(const SightView& sight, int32_t map_x, int32_t map_z) noexcept;

/// Returns a flat colour through the display gamma, as the card takes it:
/// each channel from 0 to 1.
///
/// @param rgb the colour before the gamma
/// @param gamma the gamma's table; null for a gamma of 1
/// @return the colour, opaque
[[nodiscard]] card::Colour
flat_colour(const std::array<uint8_t, 3>& rgb, const std::array<uint8_t, 256>* gamma) noexcept;

/// Tells whether a kind of draw is the sprite stage's.
///
/// A projectile's lens is neither stage's: the Full tier draws none, since
/// it does not read back what it has drawn.
///
/// @param kind the kind
/// @return true for sprites, blended sprites, explosions' flashes, particle
///     squares, lines, selection lines, rings, bolts and beams
[[nodiscard]] bool sprite_kind(WorldDrawKind kind) noexcept;

/// Tells whether a kind of draw is the model stage's.
///
/// @param kind the kind
/// @return true for models, projectiles, debris pieces and shatter fragments
[[nodiscard]] bool model_kind(WorldDrawKind kind) noexcept;

// ---------------------------------------------------------------------------
// The sprite stage

/// What the sprite stage asks of its host: the card's page that holds a
/// sprite page's texels.
struct SpritePageHooks {
    void* context{};
    /// Returns the card's page holding the texels of a page of the sprite
    /// pages (SpritePages::pages), making it when the page is new or has a
    /// new size; the host uploads the texels the page changed after the
    /// stage ran. A handle of none, or a null hook, leaves the sprite
    /// undrawn and counted as refused.
    card::PageHandle (*card_page)(void* context, uint32_t page){};
    /// Returns a page for one beam's packed picture, already filled with
    /// the texels, kept until the next frame. A handle of none, or a null
    /// hook, leaves the beam undrawn and counted as refused.
    card::PageHandle (*packed_page)(
        void* context, int32_t width, int32_t height, const card::Texel* texels
    ){};
    /// Returns the pages' colour set a sprite's indices are read through
    /// (SpriteDraw::use, SpriteDraw::colour_set), giving the pages its
    /// palette first. Null: every sprite is in set 0, whose palette the host
    /// has set.
    oa::present::gpu_world::ColourSet (*colours)(
        void* context, oa::present::PictureUse use, uint8_t colour_set
    ){};
};

/// What the sprite stage reads.
struct SpriteStageInputs {
    const oa::present::scene::Frame* list{}; ///< the frame's draws, in order
    SceneView view{};
    SightView sight{};
    /// The shapes of the frame's fog (Frame::fog), for Fog of War's Classic;
    /// null for the smooth pass. A feature's opaque frame takes the fog's
    /// greyed pass pixel by pixel (full_fog::greyed_cover), as the processor
    /// greys every pixel of the battlefield under its gray FOG.GAF tiles, the
    /// ground and the features alike, where the pages hold a gray table and
    /// the fog is not dithered. A frame without fog leaves each sprite wholly
    /// greyed or wholly in colour by the cell under its place (cell_fog).
    const full_fog::ClassicShapes* fog_shapes{};
    /// The display gamma's table, applied to every flat colour as the
    /// pages apply it to their texels; null for a gamma of 1.
    const std::array<uint8_t, 256>* gamma{};
    /// The game's rules for its pictures; null leaves every one at its default.
    const oa::present::GameRenderProfile* profile{};
    /// An installed graphics pack's pictures, which stand in for those of the
    /// sprites they name; null for none.
    const card_scene::MaterialsStage* materials{};
};

/// What the sprite stage did.
struct SpriteStageResult {
    uint32_t sprites{}; ///< sprite draws emitted, greyed ones among them
    uint32_t greyed{};  ///< sprites drawn from their greyed cells, wholly or in part
    uint32_t fog_cut{}; ///< of those, sprites the greyed pass covers in part
    uint32_t lit{};     ///< explosions' flashes drawn from their lit cells
    uint32_t refused{}; ///< sprites the pages or the host refused
    uint32_t squares{}; ///< particle squares emitted
    uint32_t lines{};   ///< lines and selection lines emitted
    uint32_t batches{}; ///< batches appended to the frame
    /// A frame placed on the pages for this draw was evicted before the
    /// draw ended, since the frame's distinct sprites exceed the pages'
    /// memory: the stage took its batches back and drew nothing.
    bool pages_overflowed{};
};

/// One frame's emission of the sprite stage, a draw at a time, so that the
/// branch can hand the list's draws to the stages in the list's order.
///
/// A sprite is its frame's cell on the pages (SpritePages::frame, under
/// the draw's key), a quad `w * zoom` by `h * zoom` with
/// the hotspot scaled exactly, drawn by premultiplied alpha, which keeps
/// the key transparent: at a vertex alpha of one half where the planner
/// blends it through the alpha table, else opaque. Where the pages hold a
/// gray table and the fog is not dithered, a feature's opaque frame given
/// the frame's fog (SpriteStageInputs::fog) takes the greyed pass pixel by
/// pixel, as the ground under it does: drawn in colour, then from its
/// greyed cell over the pieces the pass covers at their alphas, or from
/// its greyed cell alone where the pass covers it whole; any other sprite
/// under a cell out of sight is drawn from its greyed cell. Under
/// never-mapped ground a sprite is drawn as under any other, since the
/// black pass over that ground goes over it. An explosion's flash is its
/// frame's lit cell (DrawMode::lit) drawn by the lighten blend, which
/// lights what is under it close to the light table's rows without
/// snapping to the palette, its vertex colour one half at
/// FlashStrength::reduced; the share of it that falls on what another flash
/// lights already covers it with white instead, so that a stack of flashes
/// pales as the light table's does and gains no rim of another colour. At
/// FlashStrength::white it covers with white by the shares its rows give, and
/// at FlashStrength::white_reduced by half of them. It is drawn so under any
/// fog, which goes over it as over the ground, and its
/// texels are sampled linear above zoom 1. Any other page's texels are sampled
/// nearest at a whole-number zoom, linear below 1 and pixel-art above. A
/// particle's square is the planner's rectangle, solid; a line is a quad
/// `max(1, zoom)` layout pixels wide through the centres of its end
/// pixels, a selection line the same from map pixels at the zoom, each in
/// its colour through the gamma. A ring and a bolt are lines of that width
/// through the centres of their points. A beam is its packed picture drawn
/// along the segment, a quad where that segment runs along a row and a
/// polygon otherwise. Every other kind of draw is left to the other
/// stages. Consecutive draws that share their page and blend go in
/// one batch, every batch into the view's target under the battlefield's
/// scissor.
class SpriteFrame {
  public:

    /// Readies one frame's emission.
    ///
    /// @param inputs the list, the view, the sight and the gamma;
    ///        they outlive the frame's emission
    /// @param[in,out] pages the sprite pages, which place the frames drawn this frame
    /// @param hooks the host's pages for the sprite pages
    /// @param[in,out] frame the card's frame the batches are appended to
    SpriteFrame(
        const SpriteStageInputs& inputs,
        oa::present::gpu_world::SpritePages& pages,
        const SpritePageHooks& hooks,
        card::CardFrame& frame
    );
    SpriteFrame(const SpriteFrame&) = delete;
    SpriteFrame& operator=(const SpriteFrame&) = delete;
    /// Frees the frame's state; what was emitted stays in the card's frame
    /// as finish left it.
    ~SpriteFrame();

    /// Emits one draw of the list, where it is a kind the stage draws.
    ///
    /// @param draw the draw, one of the list's
    void emit(const WorldDraw& draw);

    /// Ends the frame's emission: where the pages evicted a frame placed
    /// this frame, which only a frame whose distinct sprites exceed the
    /// pages' memory does, the stage's batches are taken back, since a cell
    /// drawn from after its frame left it would show another sprite.
    ///
    /// @return what was emitted
    [[nodiscard]] SpriteStageResult finish();

  private:

    /// The frame's state, defined with the stage.
    struct Impl;

    std::unique_ptr<Impl> impl_;
};

/// Emits the frame's sprites, particle squares, lines and selection lines
/// into the card's frame, in the list's order: a SpriteFrame over every
/// draw of the list.
///
/// @param inputs the list, the view, the sight and the gamma
/// @param[in,out] pages the sprite pages, which place the frames drawn this frame
/// @param hooks the host's pages for the sprite pages
/// @param[in,out] frame the card's frame the batches are appended to
/// @return what was emitted
SpriteStageResult emit_sprites(
    const SpriteStageInputs& inputs,
    oa::present::gpu_world::SpritePages& pages,
    const SpritePageHooks& hooks,
    card::CardFrame& frame
);

/// Returns how a sprite's page is sampled at a zoom: nearest at a
/// whole-number zoom, where the card gives the game's pixels exactly;
/// linear below 1; pixel-art above 1, read as nearest where the renderer
/// lacks the mode.
///
/// @param zoom screen pixels per map pixel
/// @return the sampling
[[nodiscard]] card::Sampling sprite_sampling(float zoom) noexcept;

/// Returns how wide a thin line is drawn: `max(1, zoom)` layout pixels, at
/// the view's scale, so that it stays about one screen pixel wide zoomed
/// out and grows with the zoom zoomed in.
///
/// @param view the view
/// @return the width in target pixels
[[nodiscard]] float line_width(const SceneView& view) noexcept;

/// Appends a line as a quad of one colour: the segment between the centres
/// of its first and last pixels, `width` pixels wide and drawn out half a
/// width past each end, so that one pixel wide along a row or a column it
/// covers exactly the pixels the game's line covers, and on a slant the
/// pixels nearest the segment. Positions are target pixels.
///
/// @param[in,out] frame the frame
/// @param x0 the first pixel's centre column
/// @param y0 the first pixel's centre row
/// @param x1 the last pixel's centre column
/// @param y1 the last pixel's centre row
/// @param width pixels across the line, above 0
/// @param colour the colour of every corner
void append_line_quad(
    card::CardFrame& frame,
    float x0,
    float y0,
    float x1,
    float y1,
    float width,
    const card::Colour& colour
);

// ---------------------------------------------------------------------------
// The model stage

/// Players a team colour is kept for, as ModelRenderer::team_colors has them.
inline constexpr std::size_t team_colour_players = 10;

/// What the model stage reads of a frame: the frame's draws and what they
/// point at, read and never written, which must outlive the frame's
/// emission.
struct ModelFrameInputs {
    /// The frame, its models described in Frame::meshes.
    const oa::present::scene::Frame* draws{};
    /// Where given, the stage keeps beside the frame's vertices each one's
    /// world height in map pixels where it draws a unit's polygon at one, and
    /// NaN for every other: the heights Naval reflections mirror a ship by.
    std::vector<float>* vertex_heights{};
    /// Underwater shimmer's strength, for presentation alone: above zero the
    /// viewer's own submerged pieces are shaded below the sea's surface by
    /// their height; at zero, 3.1c's look, each polygon of them the game's
    /// depth rule puts under water halved and lifted towards blue.
    float water_shimmer{};
    float water_sea_level{}; ///< the map's sea level, for the shimmer
    double water_seconds{};  ///< the match's time, which the shimmer moves by
    /// An unfinished mobile unit is drawn as an unfinished building is,
    /// its nanoframe over every piece (ModelRenderer::moving_pieces_once_built);
    /// false draws its pieces whole with the running frames, as 3.1c does.
    bool moving_pieces_once_built{};
    /// How the shaded builder lights its models: the game's model policy,
    /// as its render profile holds it.
    oa::present::ModelPolicy policy{};
    uint8_t blend_steps{}; ///< GameRenderProfile::blend_steps, for a model that fades
    /// The shadows of models and shots as Open Annihilation draws them (New
    /// unit shadows): every unit's and wreck's silhouette and every shot's
    /// shadow sprite laid on the ground and over what the list draws before
    /// its ground pass (Frame::ground_pass_start), the features
    /// lying on the ground such as the metal patches, before the rest of the
    /// list's draws, overlaps darkening once, an aircraft's with a soft edge.
    /// A 3D feature lying on the ground casts the game's shadow with its
    /// draw. False casts each as the game does, drawn with its model or shot
    /// in the list's order, so that it darkens what was drawn before it: a
    /// model's the silhouette the processor blends (ground_shadow in
    /// model_draw.hpp), in game pixels sampled as a feature's shadow is.
    bool new_unit_shadows{true};
    /// Colour-only polygons may share an exact-white cell on an adjacent
    /// textured polygon's page, preserving painter order while joining batches.
    bool share_solid_materials{};
    /// An installed graphics pack's pictures, which stand in for those of the
    /// faces they name; null for none. A face in its team's colours keeps the
    /// game's own.
    card_scene::MaterialsStage* materials{};
};

/// What the model stage did since it was made, for checks and the frame
/// statistics.
struct ModelStageCounts {
    uint64_t units{};       ///< unit and 3D feature draws emitted
    uint64_t carried{};     ///< carried units drawn with their carriers
    uint64_t projectiles{}; ///< 3DO projectile draws, a missile's child counted with it
    uint64_t debris{};      ///< debris pieces drawn, those culled on their origin left out
    uint64_t fragments{};   ///< shatter fragments drawn
    uint64_t polygons{};    ///< polygons emitted as triangles
    uint64_t culled{};      ///< polygons left out as back-facing or flat
    uint64_t strip_quads{}; ///< textured quads drawn as strips across their rows
    /// How far the textured quad farthest from a parallelogram was from one,
    /// in map pixels: the corners' twist (the first and third corners'
    /// sum less the second and fourth's), four times what its two triangles
    /// move its texels at zoom 1.
    double widest_twist{};
    uint64_t shadows{};          ///< silhouettes and shadow sprites emitted
    uint64_t meshes_built{};     ///< meshes built from models
    uint64_t frames_placed{};    ///< texture frames placed on the pages
    uint64_t page_uploads{};     ///< page rectangles uploaded
    uint64_t target_creations{}; ///< shadow and layer targets made
    uint64_t blended_layers{};   ///< pictures of a model that fades, each laid down once
    /// Regions the polygons of a unit's picture filled with the image key
    /// clear of the polygons drawn before them, each found once a draw
    /// whatever the polygons under it.
    uint64_t cleared_regions{};
    /// Polygons whose texture reads the shade table drawn with their rows as
    /// a multiplier, as before the rows were read, because a row's frame
    /// found no room on the pages or a row was not one of the table's.
    uint64_t shade_fallbacks{};
    /// Model draws emitted on the drawing threads ahead of their place in
    /// the list and taken there (emit_ahead).
    uint64_t emitted_ahead{};
    /// Model shadows emitted on the drawing threads and joined at their place
    /// (emit_shadows).
    uint64_t shadows_ahead{};
    /// Model draws taken from what an earlier frame emitted for them, with
    /// nothing gathered or emitted again; each counts in emitted_ahead too.
    uint64_t bodies_kept{};
    /// Model shadows taken so; each counts in shadows_ahead too.
    uint64_t shadows_kept{};
    /// Drawing orders and cuts worked out for a unit's polygons as the
    /// drawing threads gathered them, no kept order being for their shape.
    uint64_t orders_found{};
};

/// The model stage: the meshes, the texture pages and the shadow target
/// the card draws models from, and the batches it emits for a frame.
///
/// Per frame, emit_draw for each draw of the list before its ground pass
/// (Frame::ground_pass_start), emit_shadows, then emit_draw for the
/// rest in the list's order (emit_frame does all of it for a frame of models
/// alone); upload sends the page texels written since the last upload, and
/// the caller then executes the frame. The stage keeps the executor's
/// handles of what it made; close destroys them.
class ModelStage {
  public:

    /// The stage's state, defined with the stage.
    struct Impl;

    /// Makes a stage with empty pages, no meshes and no colours.
    ModelStage();
    ModelStage(const ModelStage&) = delete;
    ModelStage& operator=(const ModelStage&) = delete;
    /// Frees the stage's own memory; the executor's pages and targets are
    /// freed by close.
    ~ModelStage();

    /// Sets what the models of one colour set are drawn in (MeshDraw::colour_set).
    /// A value that differs drops what the pages hold of the set, which is
    /// placed again on its next use; the other sets' frames stay.
    ///
    /// @param colour_set the set
    /// @param colours the unit pictures' colours of it
    /// @param gamma channel multiplier; 1 applies the palette unchanged
    void set_colours(uint8_t colour_set, const oa::present::ColourTables& colours, float gamma);

    /// Forgets the cached model frames so the next frame takes new texels.
    ///
    /// The colours stay. The meshes go with the pages, because they keep
    /// places into the pages that a new packing would not reuse.
    void drop_frames();

    /// Destroys every page and target the stage made on an executor and
    /// forgets the meshes, as at a match's end or a device reset; the pages'
    /// memory limits go back to what they started with.
    ///
    /// @param[in,out] executor the executor the pages and targets were made on
    void close(card::Executor& executor) noexcept;

    /// Begins a frame: the texture frames it places or finds are held until
    /// the next one, never evicted to make room, and the pages grow where
    /// they alone fill them (gpu_world::SpritePages::begin_frame).
    void begin_frame() noexcept;

    /// Sets what both page sets ask before their memory limits grow.
    ///
    /// @param hooks the hooks; empty ones let the limits never grow
    void set_growth_hooks(const oa::present::gpu_world::GrowthHooks& hooks) noexcept;

    /// Enables reduced animated ground-unit geometry at small projected sizes.
    /// @param enabled true for the Enhanced physical-body distance tier
    void set_body_lod_enabled(bool enabled) noexcept;

    /// Returns unit geometry actually appended since the last begin_frame.
    /// @return completed body and shadow emission counts
    [[nodiscard]] const BodyLodCounts& body_lod_counts() const noexcept;

    /// Admits current cached images for this view and uploads each dirty page once.
    /// @param inputs immutable frame state shared with subsequent model emission
    /// @param view the view subsequent emission uses
    /// @param executor the executor receiving the pages
    void prepare_body_images(
        const ModelFrameInputs& inputs, const SceneView& view, card::Executor& executor
    );

    /// Gathers the list's model draws on the drawing threads ahead of the
    /// frame's emission: each draw's polygons, their order as its depth
    /// plane shows them and their cuts, which emit_draw then takes in the
    /// list's order and emits as though it had gathered them itself, so the
    /// frame's batches are the same with it and without. A draw it does not
    /// gather (one that carries others, a ship, the distance bodies on)
    /// gathers as it is emitted. Call it after begin_frame, with the inputs
    /// and view the frame's emit_draw calls take.
    ///
    /// @param inputs the frame's inputs, as emit_draw takes them
    /// @param view the view emit_draw takes
    /// @param executor the executor
    /// @param pool the drawing threads; null, or one thread, gathers nothing
    void prepare_draws(
        const ModelFrameInputs& inputs,
        const SceneView& view,
        card::Executor& executor,
        oa::platform::job_pool::Pool* pool
    );

    /// Emits the list's model draws on the drawing threads ahead of their
    /// places in the list, each into batches of its own, which emit_draw
    /// then takes at each draw's place, so that the frame's batches are the
    /// same with it and without. A draw is emitted ahead only once
    /// prepare_draws has gathered it and only from what the stage already
    /// holds: its textures numbered and on pages the card holds, its mesh
    /// built. A draw that needs anything new, one that casts the game's
    /// shadow with its draw, a layered draw, a frame of distance bodies, a
    /// photo tile and a draw whose vertices' heights are wanted are emitted
    /// at their places as before; so is a draw whose frames another draw
    /// before it moved, one with shared solid materials whose first polygons
    /// would have begun on another page than they did ahead, and one on the
    /// other side of the frame's budget for texture strips than it was
    /// emitted for: within it whole, or past it from the place the last frame
    /// had spent it. What a draw emits is kept for the next frame, which
    /// takes it again, neither gathered nor emitted, where the model's pose,
    /// look, pictures and light, its place on the screen and the view are the
    /// same. While the camera moves by whole pixels of the target at one zoom,
    /// a body that stands still on the map is taken too, moved: a few pixels of
    /// its edges may then differ from one emitted afresh, as it is once the
    /// camera has stood for two frames. Call it after prepare_draws, with the
    /// inputs and view the frame's emit_draw calls take, and
    /// drop_emitted_ahead once the frame's draws are emitted.
    ///
    /// @param inputs the frame's inputs, as emit_draw takes them
    /// @param view the view emit_draw takes
    /// @param executor the executor
    /// @param pool the drawing threads; null, or one thread, emits nothing ahead
    void emit_ahead(
        const ModelFrameInputs& inputs,
        const SceneView& view,
        card::Executor& executor,
        oa::platform::job_pool::Pool* pool
    );

    /// Forgets the draws emit_ahead emitted that emit_draw did not take, so
    /// that no later call takes them.
    void drop_emitted_ahead() noexcept;

    /// Emits the frame's shadows: every drawn unit's and 3D feature's
    /// silhouette and every projectile's shadow sprite into the shadow
    /// target, cleared first, then one resolve that composes the target over
    /// the battlefield at half darkness. A model drawn before the list's
    /// ground pass, emitted before the shadows, casts the game's shadow with
    /// its draw (emit_draw) instead. Where the target cannot be made,
    /// each shadow is drawn straight into the battlefield at half darkness
    /// in list order. Below the list's full shadow level the darkness is
    /// that much of a half; at level 0 nothing is emitted, the target
    /// neither cleared nor composed. This function is the extension point a
    /// later "better shadows" option replaces. A frame of at least 64 model
    /// shadows emits them on the drawing threads, each into batches of its
    /// own, from what the stage already holds alone, and joins them in the
    /// order they are emitted in, so the frame is the same on any number of
    /// threads; an aircraft's soft shadow, and every shadow of a frame of
    /// distance bodies or of a photo tile, is emitted at its place.
    ///
    /// @param inputs the frame's list and state
    /// @param view the frame's view
    /// @param[in,out] executor the executor the target and pages are made on
    /// @param[in,out] frame the command list the batches are appended to
    /// @param pool the drawing threads; null, or one thread, emits each
    ///     shadow at its place
    void emit_shadows(
        const ModelFrameInputs& inputs,
        const SceneView& view,
        card::Executor& executor,
        card::CardFrame& frame,
        oa::platform::job_pool::Pool* pool = nullptr
    );

    /// Emits one draw of the list: a unit or 3D feature, a projectile, a
    /// debris piece or a shatter fragment, as the polygons the processor
    /// draws for it; every other kind is left to the other stages.
    ///
    /// @param inputs the frame's list and state
    /// @param view the frame's view
    /// @param entry the draw, one of inputs.draws->draws
    /// @param[in,out] executor the executor the pages are made on
    /// @param[in,out] frame the command list the batches are appended to
    void emit_draw(
        const ModelFrameInputs& inputs,
        const SceneView& view,
        const WorldDraw& entry,
        card::Executor& executor,
        card::CardFrame& frame
    );

    /// Emits a frame of models alone: the draws of the list before its
    /// ground pass, the shadows, then the rest of the list in its order.
    ///
    /// @param inputs the frame's list and state
    /// @param view the frame's view
    /// @param[in,out] executor the executor the pages and target are made on
    /// @param[in,out] frame the command list the batches are appended to
    void emit_frame(
        const ModelFrameInputs& inputs,
        const SceneView& view,
        card::Executor& executor,
        card::CardFrame& frame
    );

    /// Uploads the page texels written since the last upload, and frees
    /// the executor's pages of pages the sprite pages released.
    ///
    /// @param[in,out] executor the executor the pages were made on
    /// @return false, with error() set, when an upload failed
    [[nodiscard]] bool upload(card::Executor& executor);

    /// Returns what the stage has done.
    ///
    /// @return the counts since the stage was made
    [[nodiscard]] const ModelStageCounts& counts() const noexcept { return counts_; }

    /// Returns why the last executor call that failed did; the stage goes on
    /// without what it could not make.
    ///
    /// @return the executor's error, with what the stage was making; empty for none
    [[nodiscard]] const std::string& error() const noexcept { return error_; }

    /// Returns the pages the texture frames are placed on.
    ///
    /// @return the pages, in the palette's colours
    [[nodiscard]] const oa::present::gpu_world::SpritePages& pages() const noexcept {
        return pages_;
    }

    /// Returns the pages whose texels are doubled and clamped, which lit
    /// buildings draw their brightened polygons from.
    ///
    /// @return the bright pages
    [[nodiscard]] const oa::present::gpu_world::SpritePages& bright_pages() const noexcept {
        return bright_pages_;
    }

    /// Returns the pages of lit building textures remapped through the shade
    /// table's rows.
    ///
    /// @return the shade pages
    [[nodiscard]] const oa::present::gpu_world::SpritePages& shade_pages() const noexcept;

    /// Returns the bounded pages holding current complete cached unit images.
    /// @return the independent animated image atlas
    [[nodiscard]] const oa::present::gpu_world::SpritePages& body_image_pages() const noexcept;

    /// Returns the bytes the meshes hold.
    ///
    /// @return the sum of mesh_bytes over the meshes built
    [[nodiscard]] std::size_t mesh_bytes() const noexcept;

    /// Returns the number of models whose mesh is built.
    ///
    /// @return the meshes held, refused models left out
    [[nodiscard]] std::size_t mesh_count() const noexcept;

    /// Reports whether the frame's shadows went to the shadow target, or
    /// straight into the battlefield because the target could not be made.
    ///
    /// @return true after an emit_shadows that composed the target
    [[nodiscard]] bool shadows_through_target() const noexcept { return shadows_through_target_; }

  private:

    /// Takes a draw emit_ahead emitted into the frame at its place, when
    /// every frame it read is still where it was and its batches keep the
    /// frame within the budget for texture strips: its batches, the frames
    /// it found counted as used in the order it found them, the orders its
    /// gathering found and its counts.
    ///
    /// @param inputs the frame's inputs
    /// @param entry the draw
    /// @param executor the executor
    /// @param[in,out] frame the command list the batches are appended to
    /// @return false where the draw is to be emitted here
    [[nodiscard]] bool take_emitted_ahead(
        const ModelFrameInputs& inputs,
        const WorldDraw& entry,
        card::Executor& executor,
        card::CardFrame& frame
    );

    std::unique_ptr<Impl> impl_;
    oa::present::gpu_world::SpritePages pages_;
    oa::present::gpu_world::SpritePages bright_pages_;
    ModelStageCounts counts_{};
    std::string error_{};
    bool shadows_through_target_{};
};

// ---------------------------------------------------------------------------
// Checks: the card's frame against the processor's raster

/// Most a channel of a pixel the card drew may differ from the processor's
/// for the two to count as the same colour: the card blends the gamma
/// colours in float and rounds its own way.
inline constexpr int model_raster_tolerance = 4;

/// How a frame of models the card drew compares with the processor's raster
/// of the same list over the same pixels. Pixels within one pixel of each
/// other may differ, since the card samples each pixel at its centre where
/// the processor's walk samples its corner: a sloped edge's pixels, a texel
/// of phase inside a polygon, and the colour of a pixel within one pixel of
/// either picture's edge, where the card reads a texel the processor's span
/// ends before.
struct ModelRasterComparison {
    std::size_t drawn{};       ///< pixels either picture draws
    std::size_t same{};        ///< pixels both draw within model_raster_tolerance a channel
    std::size_t phase{};       ///< pixels both draw, each colour found within a pixel in the other
    std::size_t edge_colour{}; ///< pixels both draw within a pixel of an edge, in other colours
    std::size_t far_colours{}; ///< pixels both draw in colours the other has nowhere within a pixel
    std::size_t
        edge_coverage{}; ///< pixels one picture alone draws, the other drawing within a pixel
    std::size_t far_coverage{}; ///< pixels one picture alone draws, the other drawing nothing near
    std::size_t shadowed{};     ///< pixels the card darkened alone, compared by coverage only

    /// Returns the share of the drawn pixels one picture alone draws with
    /// the other drawing nothing near.
    ///
    /// @return far_coverage over drawn; 0 when nothing is drawn
    [[nodiscard]] double far_coverage_share() const noexcept;

    /// Returns the share of the pixels both draw whose colours are far apart.
    ///
    /// @return far_colours over same + phase + edge_colour + far_colours; 0
    ///     when nothing is drawn by both
    [[nodiscard]] double far_share() const noexcept;
};

/// The bounds a frame of models is held to against the processor's raster:
/// the figures the installed game's unit models measured at zoom 1 on SDL's
/// software renderer, with room.
struct ModelRasterBounds {
    /// Most of the drawn pixels one picture alone may draw with the other
    /// drawing nothing within a pixel, and the pixels allowed on a small
    /// model whatever the share.
    double far_coverage_share{0.01};
    std::size_t far_coverage_pixels{4};
    /// Most of the pixels both draw that may take a colour the other has
    /// nowhere within a pixel.
    double far_share{0.25};
};

/// Compares a frame the card drew with the processor's raster of the same
/// list, pixel by pixel.
///
/// The card's picture is RGBA with alpha 0 where it drew nothing, 255 where
/// a model's body is and between where a shadow alone darkened the target;
/// the processor's is RGB24 with the display gamma applied, every pixel it
/// did not draw holding the key colour.
///
/// @param card_rgba the card's picture, 4 bytes a pixel, rows of `width`
/// @param processor_rgb the processor's picture, 3 bytes a pixel, rows of `width`
/// @param width columns of both
/// @param height rows of both
/// @param key the colour of the processor's undrawn pixels
/// @return the comparison
[[nodiscard]] ModelRasterComparison compare_model_rasters(
    const uint8_t* card_rgba,
    const uint8_t* processor_rgb,
    uint32_t width,
    uint32_t height,
    const std::array<uint8_t, 3>& key
);

/// Tells whether a comparison keeps within the bounds.
///
/// @param comparison the comparison
/// @param bounds the bounds
/// @return true when something was drawn, the far coverage is within its
///     share or its pixels, and the far colours within their share
[[nodiscard]] bool
within_bounds(const ModelRasterComparison& comparison, const ModelRasterBounds& bounds) noexcept;

} // namespace oa::app::full
