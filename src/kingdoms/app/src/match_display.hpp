// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "match_terrain.hpp"

#include "oa/app/shell/ground_picture.hpp"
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

#include <map>
#include <mutex>
#include <optional>
#include <vector>

namespace oa::kingdoms::present::model {
struct ModelMesh;
}

namespace oa::kingdoms::app {

struct GroundPicture;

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
    ui::hud::HudDrag drag{};
    /// Match holding this device's two solid textures. It outlives the display.
    KingdomsGame* effect_owner{};

    /// Uploads the black and white effect textures when the match artwork loads.
    /// @param[out] game match that keeps both handles until the display closes
    void load_effect_textures(KingdomsGame& game);

    /// One five-row health plate for each of the 31 damage steps.
    std::vector<uint16_t> health_samples{};
    oa_ref32 health_texture{};
    float health_scale{};

    /// Binds the match's health plates to the live desktop.
    /// @param[out] display frame texture and vertical scale
    void bind_health(ui::hud::BattleFrameDisplay& display);

    /// The match on the display, whose camera the frame is recorded from. Set
    /// with the view.
    const KingdomsGame* game{};
    /// The game's palettes, for indexed pictures. Outlives the display.
    const oa::present::GameRenderProfile* profile{};

    /// The battlefield as the walk leaves it. Its draws borrow the live
    /// textures and pictures until the next walk begins.
    present::scene::KingdomsFrame world{};
    /// How much of the frame this display has drawn itself.
    present::scene::ReplayMark replayed{};

    /// Material runs and their unpadded face bounds in the classic sight grid.
    struct Body {
        std::vector<oa::app::GroundMaterial> materials{};
        std::vector<oa::Rect32> faces{};

        /// Window-relative footprint of a structure's base. Empty when unset.
        struct Footprint {
            float left{};
            float right{};
            float top{};
            float bottom{};
            float height{};
            float depth{};
            float below{};
            int32_t slot{-1};
            bool present{};
        };

        Footprint footprint{};
    };

    std::vector<Body> bodies{};
    /// The walk is under way, so draws go into `world`.
    bool recording{};
    /// A picture of the frame is made after the walk (BattlePicture), and this
    /// display holds only what lies over the battlefield.
    bool for_card{};

    /// Whether the walk's draws are kept until a picture is made of them.
    [[nodiscard]] bool deferred() const noexcept { return recording && for_card; }

    /// Called once, with the owner, when the frame's world is complete.
    void (*world_drawn)(void* owner){};

    /// Freeze the actual visible layer for a live turn before its pose can change.
    /// @param start how many rectangles the frame's layers held before this one
    /// @param model current posed geometry and lighting
    /// @param at projected model origin
    /// @param height elevation in map pixels
    /// @param ramp side colours
    /// @param lit apply the light table
    /// @param cached select the stationary pieces
    /// @param structure measure the base so the turned ground can drop under it
    /// @param slot unit slot, recorded with that base
    void capture_layer(
        std::size_t start,
        const present::model::ModelMesh& model,
        present::core::PicturePoint at,
        int32_t height,
        const uint16_t* ramp,
        bool lit,
        bool cached,
        bool structure,
        int32_t slot
    );

    /// Starts a walk of the battlefield, whose draws are recorded until the
    /// view's reset.
    /// @param card the frame is drawn by a picture afterwards, over a
    ///     transparent desktop; otherwise this display replays it as it goes
    void begin_picture(bool card);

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

    /// Presents the complete desktop texture or the frozen world with its screen layer.
    /// @param[out] picture selected renderer and output pixels
    /// @param view active camera, sections and plot grid
    /// @param map loaded map elevations
    /// @param[out] report renderer diagnostics
    void present(
        GroundPicture& picture,
        const ui::hud::BattleView& view,
        const formats::tnt::KingdomsMap& map,
        std::ostream& report
    );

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

    /// Draws the sender emblem using the same transparency key as indexed scene pictures.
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

    /// Keeps opaque cutouts at the world position of their picture on camera turns.
    /// @param start how many rectangles the frame's layers held before them
    /// @param foot projected vertical anchor in playfield pixels
    /// @param elevation world height in map pixels
    void anchor_picture(std::size_t start, int32_t foot, int32_t elevation);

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

/// Uploads a ground section the camera is about to sample.
///
/// Drops the least recently used section when the machine's cache is full.
///
/// @param owner the match that owns the section list
/// @param[in,out] tile section whose texture is zero until this call uploads it
void retain_ground_section(void* owner, KingdomsTerrainTile& tile);

/// Uploads every section the coming terrain pass will bind.
///
/// The desktop records those quads from the section handles. Sampling the
/// picture later cannot fill a handle the pass already copied.
///
/// @param owner the match whose camera and section list are current
void retain_visible_ground(void* owner);

} // namespace oa::kingdoms::app
