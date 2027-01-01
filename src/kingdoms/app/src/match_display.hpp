// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "match_terrain.hpp"

#include "match_card.hpp"
#include "match_turned.hpp"
#include "oa/base/geometry.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/core/unit.h"
#include "oa/kingdoms/present/core/picture_tiles.hpp"

#include <array>
#include <cstdint>
#include <span>

#include "oa/kingdoms/present/core/renderer_resources.hpp"
#include "oa/kingdoms/present/core/software_backend.hpp"
#include "oa/kingdoms/present/scene.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/hud/radar_blips.hpp"
#include "oa/kingdoms/ui/hud/radar_frame.hpp"
#include "oa/kingdoms/ui/hud/selection.hpp"
#include "oa/kingdoms/ui/hud/readout.hpp"

#include "oa/kingdoms/ui/hud/unit_card.hpp"
#include "oa/present/drawing/radar.hpp"

#include <map>
#include <mutex>
#include <optional>
#include <vector>

namespace oa::kingdoms::data::defs_effects {
class AnimationCache;
} // namespace oa::kingdoms::data::defs_effects

namespace oa::kingdoms::app {

struct GroundPicture;

/// The word of the software frame that lets the battlefield show.
inline constexpr uint16_t interface_hole = 0;

/// Marks a ramp's black, so that a picture in it covers the battlefield.
/// @param[in,out] ramp samples of a picture that lies over the battlefield
void cover_black(present::palette::Ramp& ramp) noexcept;

/// Selection uses the same device, radar and clip as the battle frame.
/// @param view the live display, held for the duration of the draw
/// @return operations for the selection band on the map and radar
[[nodiscard]] ui::hud::DragHooks selection_drawing(ui::hud::BattleView& view);

/// One piece of a unit at a tick: its centre, its turn and the rate of that turn.
///
/// The axes are the mesh's: xy is bank, xz is heading and yz is pitch. The
/// rates are angle words a tick, in that same order.
struct PieceSample {
    int32_t centre_x{};
    int32_t centre_y{};
    int32_t centre_z{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
    int32_t speed_xy{};
    int32_t speed_xz{};
    int32_t speed_yz{};
};

/// Reads the pieces of one slot into `out`, in the model's order. A slot with
/// no posed model leaves `out` empty. The match is not written.
using PieceReader = void (*)(void* context, uint32_t slot, std::vector<PieceSample>& out);

/// One corner of a carried mesh, so a second picture of the same tick can put
/// it back before adding the carrier's step again.
struct CarriedSpot {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
};

/// One unit's place at a tick, copied so a later picture can draw between the two.
/// The list is indexed by the slot. A hole has `held` clear.
struct SmoothPlace {
    uint32_t id{};      ///< the unit's slot
    uint16_t born{};    ///< the word stored when the unit was created
    int32_t x{};        ///< world x, 16.16
    int32_t y{};        ///< world height, 16.16
    int32_t z{};        ///< world z, 16.16
    int16_t xy{};       ///< bank, one turn in 65536
    int16_t xz{};       ///< heading
    int16_t yz{};       ///< pitch
    uint32_t carrier{}; ///< the unit carrying it; 0 when none
    bool held{};        ///< this slot was copied from the walk
    std::vector<PieceSample> pieces{};
    /// The posed vertices of each piece, as the walk left them.
    std::vector<std::vector<oa::present::scene::FixedPoint>> points{};
    std::vector<CarriedSpot> carried{};
};

/// One shot's place in the world, 16.16, before it is counted from the camera.
struct SmoothShot {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    uint32_t weapon{};  ///< the weapon definition
    uint32_t source{};  ///< the unit that fired it
    uint32_t created{}; ///< the tick it was created
    int32_t shadow_x{}; ///< the shadow's frame pixel, as the walk left it
    int32_t shadow_y{};
    bool shadow{};
};

/// A picture drawn on the map, as the walk left it.
struct SmoothSprite {
    int32_t x{};
    int32_t y{};
    int32_t world_x{};
    int32_t world_y{};
    int32_t world_z{};
    bool world{};
    uint64_t key{};
};

/// A line in map pixels from the camera, as the walk left it.
struct SmoothLine {
    int32_t x0{};
    int32_t y0{};
    int32_t x1{};
    int32_t y1{};
    int32_t ax{};
    int32_t ay{};
    int32_t az{};
    int32_t bx{};
    int32_t by{};
    int32_t bz{};
    bool world{};
};

/// A piece of debris in the world, as the walk left it.
struct SmoothDebris {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
    const void* object{};
    uint8_t team{};
};

/// A shatter fragment counted from the camera, as the walk left it.
struct SmoothFragment {
    int32_t x{};
    int32_t y{};
    int32_t z{};
    int16_t xy{};
    int16_t xz{};
    int16_t yz{};
    uint8_t team{};
    uint8_t colour_set{};
};

/// A spark's place in the world.
struct SmoothParticle {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

/// A ring or bolt point, in frame pixels and in the world.
struct SmoothPath {
    int32_t x{};
    int32_t y{};
    int32_t world_x{};
    int32_t world_y{};
    int32_t world_z{};
};

/// A beam's two ends.
struct SmoothBeam {
    int32_t x0{};
    int32_t y0{};
    int32_t x1{};
    int32_t y1{};
    int32_t from_x{};
    int32_t from_y{};
    int32_t from_z{};
    int32_t to_x{};
    int32_t to_y{};
    int32_t to_z{};
};

/// A particle square in frame pixels.
struct SmoothSquare {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
};

/// One corner of a device rectangle, so a second picture can shift it again
/// from the walk's pixels.
struct SmoothQuad {
    float x0{};
    float y0{};
    float x1{};
    float y1{};
    float x2{};
    float y2{};
    float x3{};
    float y3{};
    uint32_t mesh{};
};

/// How far a label moves, in frame pixels, so it stays on the unit it names.
struct PixelShift {
    int32_t x{};
    int32_t y{};
};

/// The map pixel under the frame's top-left corner, and how far into that
/// pixel the first column and row start.
struct SmoothCorner {
    int32_t camera_x{};
    int32_t camera_y{};
    uint32_t phase_x{};
    uint32_t phase_y{};
};

/// The clock a picture between ticks is placed from. The fields are copies
/// of the match, taken after the frame's step.
struct SmoothClock {
    uint32_t last_clock{};   ///< the scaled sample the step stored
    float remainder{};       ///< progress toward the next tick, in ticks
    uint32_t tick{};         ///< the simulation tick after the step
    int32_t owed{};          ///< steps the clock offered this frame
    int32_t live_speed{};    ///< the speed the step left
    uint32_t ran{};          ///< ticks this frame advanced
    bool fixed{};            ///< the frame shows a whole tick
    bool paused{};           ///< the match is paused
    bool replay{};           ///< a recording, whose leftover is replay_fraction
    float replay_fraction{}; ///< the part of the tick since the last one finished
};

/// One software display for the ground, radar, shroud and battle interface.
/// Drawing the terrain and selection takes the device again inside a frame.
struct MatchSoftware {
    KingdomsSoftwareBackend record{};
    present::surface::Frame frame;
    present::core::ImageBuffers buffers{};
    present::core::TextureCounts counts{};
    present::core::SoftwareBackend backend{record, frame, buffers, counts};
    KingdomsDrawHolder holder{0, 0, 1};
    std::recursive_mutex access{};
    KingdomsDrawHolder* terrain_holder{};
    void* owner{};
    const ui::hud::Radar* radar{};
    std::vector<uint8_t> radar_tile{};
    /// The ground this frame shows, as the radar marks it; nothing while the
    /// view lies pixel on pixel, which the panel's camera box marks.
    std::optional<oa::present::drawing::RadarOutline> radar_outline{};
    /// Other players' camera boxes on the radar (ui.camera-sharing).
    std::vector<ui::hud::SharedCameraBox> shared_cameras{};
    ui::hud::HudDrag drag{};
    /// Match holding this device's two solid textures. It outlives the display.
    KingdomsGame* effect_owner{};

    /// Uploads the black and white effect textures when the match artwork loads.
    /// @param[out] match keeps both handles until the display closes
    void load_effect_textures(KingdomsGame& match);

    struct AnimationFrame {
        present::core::Picture picture{};
        present::core::PictureTexture binding{};
        /// Direct samples from a decoded indexed frame and its match palette.
        std::vector<uint16_t> samples{};
        std::vector<oa_ref32> children{};
        /// What a recorded frame draws: the decoded indices, or the file's colours.
        formats::gaf::RenderedFrame rendered{};
        oa::present::scene::PackedPicture packed{};
        present::scene::LeafPicture leaf{};
    };

    /// The health plates in one set of colours.
    struct HealthPlates {
        /// One five-row health plate for each of the 31 damage steps.
        std::vector<uint16_t> samples{};
        oa_ref32 texture{};
        /// The same plates one by one, as a recorded frame names them.
        std::vector<AnimationFrame> plates{};
        float scale{};
    };

    /// The plates in the game's three colours, and in the five of
    /// ui.health-bar-colours. Each is made when it is first bound.
    std::array<HealthPlates, 2> health{};
    /// Which of the two is bound.
    std::size_t health_bound{};

    /// Binds the match's health plates to the live desktop.
    /// @param[out] display frame texture and vertical scale
    /// @param five_colours the plates of ui.health-bar-colours in place of the game's
    void bind_health(ui::hud::BattleFrameDisplay& display, bool five_colours = false);

    /// The match on the display, whose camera the frame is recorded from. Set
    /// with the view.
    const KingdomsGame* game{};
    /// The game's palettes, for indexed pictures. Outlives the display.
    const oa::present::GameRenderProfile* profile{};
    /// The match's animations, which name their frames. Null leaves the
    /// indexed ones without a name. Outlives the display.
    const data::defs_effects::AnimationCache* named{};

    /// The battlefield as the walk leaves it. Its draws borrow the live
    /// textures and pictures until the next walk begins.
    present::scene::KingdomsFrame world{};
    /// The 16.16 map places of what is drawn next: one for each vertex of a
    /// batch in the order it has them, or a picture's own. The visit that draws
    /// it fills them (note_places, match_calls::point_places), and drawing it
    /// empties them.
    std::vector<KingdomsPoint> placed{};
    /// How much of the frame this display has drawn itself.
    present::scene::ReplayMark replayed{};
    /// The match's drawing of the meshes a graphics pack gives the model of,
    /// which a frame holds no rectangle for. Null draws none. It outlives
    /// the display's use.
    const present::scene::PackDraws* pack{};

    /// The walk is under way, so draws go into `world`.
    bool recording{};
    /// A picture of the frame is made after the walk (draw_on_card, present),
    /// and this display holds only what lies over the battlefield.
    bool for_card{};

    /// Smooth motion draws the recorded frame between two ticks. Off, the
    /// frame stays where the walk put it.
    bool smooth{};
    /// 0 is the tick before. 0x10000, a whole tick, is the current tick.
    uint32_t between{0x10000};
    /// The fraction last handed to the frame pacer, 0 to 1.
    float motion_alpha{1.F};
    /// The pacer is holding the current tick whole until a batch runs.
    bool motion_hold{true};
    /// Set for one picture: note_smooth_fraction leaves `between` as
    /// set_smooth_fraction wrote it, then clears this.
    bool fraction_stuck{};
    /// Pictures are drawn once a tick, so each one shows that tick whole.
    bool pace_units{};
    /// Places copied from the walks this display has seen, indexed by slot.
    std::vector<SmoothPlace> places_before{};
    std::vector<SmoothPlace> places_now{};
    std::vector<SmoothPlace> places_spare{}; ///< a copy let go, kept for its memory
    std::vector<SmoothShot> shots_before{};
    std::vector<SmoothShot> shots_now{};
    std::vector<SmoothSprite> sprites_before{};
    std::vector<SmoothSprite> sprites_now{};
    std::vector<SmoothLine> lines_now{};
    std::vector<SmoothDebris> debris_before{};
    std::vector<SmoothDebris> debris_now{};
    std::vector<SmoothFragment> fragments_before{};
    std::vector<SmoothFragment> fragments_now{};
    std::vector<SmoothParticle> particles_before{};
    std::vector<SmoothParticle> particles_now{};
    std::vector<SmoothPath> paths_now{};
    std::vector<SmoothBeam> beams_now{};
    std::vector<SmoothSquare> squares_now{};
    std::vector<PixelShift> lenses_now{};
    std::vector<SmoothQuad> ground_now{};
    std::vector<SmoothQuad> layers_now{};
    std::vector<SmoothQuad> shroud_now{};
    SmoothCorner corner_before{};
    SmoothCorner corner_now{};
    uint32_t places_tick{};
    /// KingdomsFrame::revision of the walk the places were copied from.
    uint64_t places_revision{};
    bool places_seen{};
    /// The tick before is near enough that a picture may show the way across.
    bool places_held{};
    /// Ticks from the copied tick before to this one, 1 to 5 while gliding.
    uint32_t motion_span{};
    /// The address of the first unit, so a carrier reference names its slot.
    /// 0 does not resolve a carrier.
    uint32_t unit_base{};

    /// Whether the walk's draws are kept until a picture is made of them.
    [[nodiscard]] bool deferred() const noexcept { return recording && for_card; }

    /// Set while the view is turned or zoomed on the card: nothing of the
    /// battlefield is then left on this display, which lies over it.
    std::optional<CardAim> aim{};

    /// The size of the card's picture where the frame is larger than what is
    /// shown of it, as photo mode's is; empty where it is the frame's.
    std::optional<present::core::PicturePoint> picture_size{};

    /// Keeps the map places of what is drawn next, for the record.
    /// @param points one for each vertex of the lines or points, or a picture's own
    void note_places(std::span<const KingdomsPoint> points);

    /// Returns the map places kept for a batch about to be recorded.
    /// @param vertices how many vertices it has
    /// @return a place for each of them, or none where another number were kept
    [[nodiscard]] std::span<const KingdomsPoint> places_of(std::size_t vertices) const noexcept {
        return placed.size() == vertices ? std::span<const KingdomsPoint>(placed)
                                         : std::span<const KingdomsPoint>{};
    }

    /// The desktop drawn so far is dimmed, and the recorded world still has to be.
    bool world_dims{};

    /// Dims the desktop behind a dialog. A recorded world is dimmed when it joins the desktop.
    /// @param recorded the world is drawn after the desktop
    void dim(bool recorded);

    /// What was blended over the recorded world, for the card's picture of it.
    std::vector<CardShade> world_shades{};

    /// Blends a colour over what the frame shows. Where that is the card's
    /// picture, which is drawn later, the blend is kept for it (BattleShown).
    /// @param part the rectangle, its colour and its opacity
    void shade(const CardShade& part);

    /// What was mixed with the recorded world, for the card's picture of it.
    std::vector<CardFade> world_fades{};

    /// Mixes a picture in equal parts with what the frame shows. Where that is
    /// the card's picture, the mix is kept for it (BattleShown).
    /// @param picture the picture; its samples of 0 are not drawn
    /// @param x the frame's column of its left edge
    /// @param y the frame's row of its top edge
    void fade(const present::surface::Frame& picture, int32_t x, int32_t y);

    /// Called once, with the owner, when the frame's world is complete.
    void (*world_drawn)(void* owner){};

    /// Black pixels past the map, in screen pixels of the battlefield. The
    /// camera writes them before a picture is made of the recorded world.
    /// Zero leaves that world where the walk drew it. These pixels stay black
    /// in the picture: they are the map's edge, not a hole the world shows through.
    oa::app::PastEdgeMargin past{};

    /// Moves the desktop the walk drew over the card by the margin above.
    ///
    /// Rings, health bars and the selection box are recorded into the card's
    /// picture, which the window moves. The news and the other words on the
    /// desktop are not, so they move here. A panel drawn afterwards stays.
    /// Nothing is copied when the margin is zero or this display is not on a card.
    ///
    /// @param field_width the battlefield's width, from the frame's left
    /// @param field_height the battlefield's height, from the frame's top
    void shift_past_desktop(int32_t field_width, int32_t field_height);

    /// The panels laid out for the smaller window, while HUD scaling draws
    /// them larger. Empty when those panels are one pixel per source pixel.
    /// While `hud_open` this holds the screen and `frame` holds the layout.
    std::optional<present::surface::Frame> hud_sheet{};
    bool hud_open{};

    /// Starts a walk of the battlefield, whose draws are recorded until the
    /// view's reset.
    /// @param card the frame is drawn by a picture afterwards, over a
    ///     transparent desktop; otherwise this display replays it as it goes
    /// @param shown how that picture shows the battlefield, where it is turned
    ///     or zoomed
    void begin_picture(bool card, std::optional<CardAim> shown = {});

    /// Draws what the walk has recorded and this display has not drawn yet.
    /// Called before anything draws to the display itself.
    void replay();

    /// @return the textures and pictures a recorded frame names
    [[nodiscard]] present::scene::DevicePictures device_pictures() noexcept;

    /// Records a rectangle, or draws it immediately outside the walk.
    /// @param handle texture to sample, zero for an untextured rectangle
    /// @param quad clockwise screen corners with texture coordinates and weights
    /// @param list which of the frame's lists it belongs to
    void submit(
        oa_ref32 handle,
        const present::core::HandlerQuad& quad,
        present::scene::QuadList list = present::scene::QuadList::layers
    );

    /// Draws the recorded battlefield on the card, for the desktop to lie
    /// over. A picture the card could not draw is still named in
    /// GroundPicture::shown: the window keeps what it shows until the next.
    /// @param[in,out] picture the card and what it was last asked to show
    /// @param match the match, for the camera and the battlefield's size
    /// @param[out] report names the renderer and what it drew; null for nothing
    /// @return CardStop::none once it is drawn
    [[nodiscard]] CardResult
    draw_on_card(GroundPicture& picture, const KingdomsGame& match, std::ostream* report);

    /// Writes how many cells of the shroud fade.
    void report_shroud(std::ostream& report) const;

    /// Makes the picture a run without a window writes, of the recorded
    /// battlefield and the desktop over it, with the renderer asked for. With
    /// --check-renderer-ladder the others are drawn too and compared with
    /// Software's; one outside its rule throws std::runtime_error.
    /// @param[in,out] picture the renderer asked for, the card and the pixels
    /// @param view active camera
    /// @param[out] report renderer diagnostics
    void present(GroundPicture& picture, const ui::hud::BattleView& view, std::ostream& report);

    /// Decoded frames stay at fixed addresses until the match cache is released.
    std::map<const formats::gaf::Frame*, AnimationFrame> animations{};
    /// The picture each of their textures belongs to.
    std::map<oa_ref32, const present::scene::LeafPicture*> leaves{};
    std::vector<uint8_t> upload_pixels{};

    /// @param width visible frame width
    /// @param height visible frame height
    /// @param pixels picture and palette references shared with the radar
    MatchSoftware(int32_t width, int32_t height, const present::core::PictureAccess& pixels);

    /// Releases the textures before the display's address store goes away.
    ~MatchSoftware();

    /// Uploads the frames retained by the match after memory-based selection.
    /// @param sequence first sequence in a truecolour animation
    /// @param argb4444 true for the four-bit alpha archive
    void upload_animation(const formats::gaf::Sequence& sequence, bool argb4444);

    /// Binds decoded GAF layers in the profile's colours.
    /// @param cel frame owned by the match
    /// @param use which palette its indices take, needed the first time it is bound
    /// @return stable picture record for the scene walk
    const present::core::Picture&
    bind_indexed(const formats::gaf::Frame& cel, std::optional<oa::present::PictureUse> use);

    /// Draws the sender emblem. The battlefield shows only where its file leaves texels out.
    /// @param match the match, for its side logos
    /// @param seat message sender
    /// @param x horizontal anchor
    /// @param y vertical anchor
    /// @param hooks player, picture and texture lookups
    void draw_message_logo(
        const KingdomsGame& match,
        const KingdomsPlayer& seat,
        int32_t x,
        int32_t y,
        ui::hud::LogoHooks& hooks
    );

    /// Draws an uploaded frame at its hotspot, or records it during the walk.
    /// @param cel selected animation frame
    /// @param request where and how it is drawn
    /// @param use palette for the first use of an indexed picture
    void draw_animation(
        const formats::gaf::Frame& cel,
        const present::scene::SpriteRequest& request,
        std::optional<oa::present::PictureUse> use = {}
    );

    /// Binds a model layer or refreshes its existing texture and palette.
    /// @param[in,out] layer borrowed plane with its last upload and texture handle
    /// @param palette palette reference, or zero for direct colour
    /// @param mode nonzero requires a fresh texture in the alternate format
    void bind_model_layer(KingdomsModelLayer& layer, oa_ref32 palette, uint8_t mode);

    /// @return the active device, held until leave
    [[nodiscard]] oa_ref32 acquire();
    /// Drops one reference to the device.
    void leave();
    /// @param handle registered texture reference
    /// @return the live texture owned by this display
    [[nodiscard]] present::core::SoftwareTexture& texture(oa_ref32 handle);

    /// @return sprite operations on the same device used for the terrain
    [[nodiscard]] present::core::HandlerDrawHooks drawing();

    /// @param[in,out] view battle display that owns the frame callbacks
    /// @param panel live radar holding both texture references
    void bind_radar(ui::hud::BattleView& view, const ui::hud::Radar& panel);

    /// Keeps one tile of the full map, which a large battlefield shows in
    /// several. The storage lasts as long as this display.
    /// @return the tile's slot in the match's picture store
    [[nodiscard]] oa_ref32 keep_radar_tile();

    /// Makes the camera drag record available to the frame's marker pass.
    /// @param[in,out] view battle display for this match
    void bind_input(ui::hud::BattleView& view);

    /// Connects the device and current terrain arrays to the battle display.
    /// @param[in,out] view battle display refreshed for the current game
    /// @param map loaded map and its row and sight storage
    /// @param tiles texture sections kept by the map owner
    /// @param ids current visible unit list
    /// @param area inclusive playfield rectangle
    void bind_view(
        ui::hud::BattleView& view,
        MatchTerrain& map,
        std::span<const KingdomsTerrainTile> tiles,
        std::span<const uint16_t> ids,
        present::core::PictureRect area
    );
};

/// Draws the recorded frame part of the way from the tick before to this tick.
///
/// Off, a whole fraction, the first walk and a gap of more than a few ticks
/// leave the frame where the walk put it. A unit that was made, or that moved
/// further than a jump along any axis, stays at the place the walk recorded.
/// A carried unit whose carrier is in the picture takes that carrier's shown
/// place plus the offset the tick left between them. A change of carrier that
/// does not name a unit in the picture stays where the walk put it. Piece
/// turns follow the script's rate; a piece set at once keeps the tick's angle.
/// The match's units are not written.
///
/// @param[in,out] software the display and the recorded frame
/// @param slots the match's units, in slot order
/// @param tick the simulation tick the walk recorded
/// @param unit_base the address of the first unit; 0 does not resolve a carrier
/// @param reader reads each slot's pieces; null leaves the posed vertices
/// @param context passed to `reader`
void show_between_ticks(
    MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    uint32_t tick,
    uint32_t unit_base = 0,
    PieceReader reader = nullptr,
    void* context = nullptr
);

/// Stores the fraction the next picture is drawn at, for one caller outside
/// the clock.
///
/// `stick` keeps that fraction through the next note_smooth_fraction, which
/// then follows the clock again. Photo mode's shutter calls this while the
/// clock is held, including when Smooth motion is off.
///
/// @param[in,out] software the display
/// @param fraction 0 at the tick before and 1 at the current tick
/// @param stick true to hold this fraction for the next picture
void set_smooth_fraction(MatchSoftware& software, float fraction, bool stick = false);

/// Stores the fraction the next picture is drawn at.
///
/// A fixed clock, a pause, or Smooth motion off shows the current tick whole.
/// A recording shows the fraction of the tick since the last one it finished.
/// A live battle asks the frame pacer, on the clock the simulation just stepped.
/// A fraction set with set_smooth_fraction's stick is left for this one picture.
///
/// @param[in,out] software the display; its fraction and the pacer's memory
/// @param clock the match clock after this frame's step
void note_smooth_fraction(MatchSoftware& software, const SmoothClock& clock);

/// Returns the sight cells of fog a walk submits past each edge of the view, so
/// that a picture between the tick before and this one has fog up to its edges.
///
/// The view moves back towards the corner of the tick before, and the fog is
/// recorded once for the whole way.
///
/// @param software the display, before this tick's walk is copied
/// @param view_x the map pixel under the view's left edge at this tick
/// @param view_y the map pixel under its top edge
/// @return the cells; 0 without Smooth motion and for a view at rest
[[nodiscard]] int32_t
fog_cells_beyond(const MatchSoftware& software, int32_t view_x, int32_t view_y) noexcept;

/// Returns how far the shown corner is from the corner of the tick drawn.
///
/// The turned view has a corner of its own, which differs from the recorded
/// one while the view is zoomed. It moves by this much and stays its own.
///
/// @param software the display, after show_between_ticks
/// @return the map pixels, down to parts of one, to add to a corner of this tick
[[nodiscard]] std::array<double, 2> shown_corner_shift(const MatchSoftware& software) noexcept;

/// Returns how far a label drawn on a unit moves so it stays with that unit.
///
/// The places copied so far are the tick before, and `unit` is the tick being
/// drawn. Zero when the picture is not between ticks. A label that is not on
/// a unit is left where the walk put the pen.
///
/// @param software the display, after the fraction and before this walk's places
/// @param slots the match's units
/// @param x the pen, frame pixels
/// @param y the pen, frame pixels
/// @param view_x the map pixel under the frame's left edge at this tick
/// @param view_y the map pixel under the frame's top edge at this tick
/// @return the pixels to add to the pen
[[nodiscard]] PixelShift label_shift_at(
    const MatchSoftware& software,
    std::span<const KingdomsUnit> slots,
    int32_t x,
    int32_t y,
    int32_t view_x,
    int32_t view_y
);

/// Uploads every section the coming terrain pass will bind.
///
/// The desktop records those quads from the section handles. Sampling the
/// picture later cannot fill a handle the pass already copied.
///
/// @param owner the match whose camera and section list are current
void retain_visible_ground(void* owner);

} // namespace oa::kingdoms::app
