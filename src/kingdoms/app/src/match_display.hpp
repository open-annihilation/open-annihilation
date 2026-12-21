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

    /// Device state needed by a textured rectangle or an untextured sight cell.
    struct WorldQuad {
        present::core::HandlerQuad vertices{};
        oa_ref32 texture{};
        uint32_t blend{}, weighted{};
        uint8_t keyed{}, index_key{};
        uint16_t sample_key{};
        /// Standing bodies keep their projected foot and elevation on camera turns.
        bool sight{}, upright{};
        int32_t foot{}, elevation{};
        int32_t primitive{};
        std::vector<KingdomsDrawVertex> lines{};
        std::optional<KingdomsPoint> anchor{}; ///< screen art anchored in map pixels
        std::size_t pose{};                    ///< one-based layer in the current submission
    };

    /// Terrain runs precede the sorted world and sight operations. References
    /// borrow the live texture store for the duration of the submission.
    std::vector<WorldQuad> world{};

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
    std::size_t terrain_end{};
    bool recording{};
    /// Called once, with the owner, when the frame's world is complete.
    void (*world_drawn)(void* owner){};

    /// Freeze the actual visible layer for a live turn before its pose can change.
    /// @param start first recorded picture command for this layer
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

    /// Starts a single world walk with a transparent desktop above it.
    void begin_picture();

    /// Records a world command, or draws immediately outside the playfield pass.
    /// @param handle texture to sample, zero for an untextured rectangle
    /// @param quad clockwise screen corners with texture coordinates and weights
    /// @param sight true for shroud operations that also shade standing pictures
    void submit(oa_ref32 handle, const present::core::HandlerQuad& quad, bool sight = false);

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
    };

    /// Decoded frames stay at fixed addresses until the match cache is released.
    std::map<const formats::gaf::Frame*, AnimationFrame> animations{};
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

    /// Binds decoded GAF layers using the palette retained by the animation cache.
    /// @param cel frame owned by the match
    /// @param ramp the archive's 256 packed colours
    /// @return stable picture record for the scene walk
    const present::core::Picture&
    bind_indexed(const formats::gaf::Frame& cel, const uint16_t* ramp);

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
    /// @param start first submitted quad
    /// @param foot projected vertical anchor in playfield pixels
    /// @param elevation world height in map pixels
    void anchor_picture(std::size_t start, int32_t foot, int32_t elevation);

    /// Draws an uploaded frame at its hotspot.
    /// @param cel selected animation frame
    /// @param at screen position
    /// @param shadow nonzero for half blending
    /// @param fade low byte enables vertex opacity
    /// @param alpha requested opacity
    /// @param elevation map height for a standing body, absent for projected art
    /// @param ramp archive palette for first use of an indexed picture
    void draw_animation(
        const formats::gaf::Frame& cel,
        present::core::PicturePoint at,
        uint8_t shadow,
        int32_t fade,
        uint32_t alpha,
        std::optional<int32_t> elevation = {},
        const uint16_t* ramp = nullptr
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
