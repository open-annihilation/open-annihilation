// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "match_terrain.hpp"

#include "match_card.hpp"
#include "match_turned.hpp"
#include "oa/base/geometry.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/kingdoms/present/core/picture_tiles.hpp"

#include "oa/kingdoms/present/core/render_core_03.hpp"
#include "oa/kingdoms/present/core/render_core_16.hpp"
#include "oa/kingdoms/present/scene.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/kingdoms/ui/hud/playfield.hpp"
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
    ui::hud::HudDrag drag{};
    /// Match holding this device's two solid textures. It outlives the display.
    KingdomsGame* effect_owner{};

    /// Uploads the black and white effect textures when the match artwork loads.
    /// @param[out] game match that keeps both handles until the display closes
    void load_effect_textures(KingdomsGame& game);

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

    /// One five-row health plate for each of the 31 damage steps.
    std::vector<uint16_t> health_samples{};
    oa_ref32 health_texture{};
    /// The same plates one by one, as a recorded frame names them.
    std::vector<AnimationFrame> health_plates{};
    float health_scale{};

    /// Binds the match's health plates to the live desktop.
    /// @param[out] display frame texture and vertical scale
    void bind_health(ui::hud::BattleFrameDisplay& display);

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

    /// Whether the walk's draws are kept until a picture is made of them.
    [[nodiscard]] bool deferred() const noexcept { return recording && for_card; }

    /// Set while the view is turned or zoomed on the card: nothing of the
    /// battlefield is then left on this display, which lies over it.
    std::optional<CardAim> aim{};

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
    /// @param game the match, for the camera and the battlefield's size
    /// @param[out] report names the renderer and what it drew; null for nothing
    /// @return CardStop::none once it is drawn
    [[nodiscard]] CardResult
    draw_on_card(GroundPicture& picture, const KingdomsGame& game, std::ostream* report);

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
    /// @param game side logos for this match
    /// @param seat message sender
    /// @param x horizontal anchor
    /// @param y vertical anchor
    /// @param hooks player, picture and texture lookups
    void draw_message_logo(
        const KingdomsGame& game,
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

/// Uploads every section the coming terrain pass will bind.
///
/// The desktop records those quads from the section handles. Sampling the
/// picture later cannot fill a handle the pass already copied.
///
/// @param owner the match whose camera and section list are current
void retain_visible_ground(void* owner);

} // namespace oa::kingdoms::app
