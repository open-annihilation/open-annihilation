// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <array>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace oa::ui::engine_settings {
enum class Renderer : uint8_t;
} // namespace oa::ui::engine_settings

namespace oa::present {
struct GameRenderProfile;

namespace scene {
struct Frame;
struct TerrainSource;
} // namespace scene
} // namespace oa::present

namespace oa::app {

/// A pixel viewport inside the submitted tiles, at the top left of a desktop.
struct GroundWindow {
    uint32_t x{}, y{};          ///< camera relative to the first tile
    uint32_t width{}, height{}; ///< world clip
    uint32_t screen_width{}, screen_height{};
    /// Screen pixels in ARGB, opaque over the desktop, transparent over the world.
    std::span<const uint32_t> overlay{};
};

/// Posed vertex relative to the viewport, with texture coordinates in texels.
struct GroundVertex {
    float x{}, elevation{}, z{}, u{}, v{};
};

/// A clipped picture or a texture with its posed triangle list.
struct GroundMaterial {
    int32_t left{}, top{}, foot{}, elevation{};
    uint32_t width{}, height{};
    /// Tightly packed ARGB with zero alpha outside the silhouette and sight.
    std::vector<uint32_t> pixels{};
    /// Empty for a picture with a projected foot.
    std::vector<GroundVertex> triangles{};
};

/// Screen-sized art attached to a world point in map pixels. The picture
/// keeps its classic offset from the point and stays level as the view turns.
struct GroundLabel {
    int32_t x{}, elevation{}, z{};
    GroundMaterial picture{};
};

/// A structure footprint in the window, before the crop origin is added.
struct GroundPlot {
    float left{};
    float right{};
    float top{};
    float bottom{};
    float height{};
};

/// One layer of a posed model: the pieces its game keeps in a picture, or
/// the ones it draws again each time.
struct PosedLayer {
    uint32_t mesh{}; ///< which of the frame's meshes
    bool cached{};   ///< the pieces marked piece_cached
};

/// Ordered, keyed draws on the classic card or a separate list for live depth.
struct GroundLayers {
    std::vector<GroundMaterial>* standing{};
    std::vector<GroundLabel>* labels{}; ///< live labels above the depth pass
    void* context{};
    /// Composite one clipped cutout over the current display and finish its writes.
    void (*place)(void*, const GroundMaterial&){};
    /// Models of GroundView::world that this list replaces in the picture,
    /// for the caller to draw posed.
    std::vector<PosedLayer>* posed{};
    /// Turned camera in crop space. Null keeps the classic window cull.
    const std::array<float, 12>* turned{};
    float turned_origin_x{}; ///< crop origin added before that camera projects
    float turned_origin_y{};
};

/// A live camera resting on the classic projection, or turned from it.
/// Null on a view means the picture's own camera. The focus offset is the
/// shift that keeps a zoom about the pointer.
struct GroundLiveCamera {
    float yaw_degrees{};   ///< turn from the classic view
    float pitch_degrees{}; ///< elevation from the classic view
    float zoom{1};         ///< 1 is the classic scale
    bool unlocked{};       ///< the wider range, after the shared camera
    float focus_dx{};      ///< horizontal focus shift, in map pixels
    float focus_dz{};      ///< vertical focus shift, in map pixels
};

/// A whole-tile crop or a complete desktop. The game owns the samples through the draw.
struct GroundView {
    /// Maximum width or height of the terrain page and its output surface in pixels.
    static constexpr uint32_t texture_limit = 2048;
    /// The game's software drawing state.
    void* context{};
    /// Draw the crop into packed opaque XRGB pixels. Required.
    void (*software)(void*, std::span<uint32_t>){};
    /// Widen a packed terrain sample to opaque XRGB. Required with tiles.
    uint32_t (*colour)(uint16_t){};
    /// Row-major pointers to tightly packed 32 by 32 tiles. Empty for a desktop texture.
    std::span<const uint16_t* const> tiles{};
    uint32_t width{};  ///< crop width in pixels
    uint32_t height{}; ///< crop height in pixels
    uint32_t left{};   ///< first map pixel across
    uint32_t top{};    ///< first map pixel down
    /// The map's heights and sun, which a turned picture reads.
    const oa::present::scene::TerrainSource* terrain{};
    /// Null presents the whole picture without a separate overlay.
    const GroundWindow* window{};
    /// Apply frozen world operations to card readback before the desktop. Null for bare ground.
    /// On a turn, return standing pictures separately for depth testing.
    void (*finish)(void*, std::span<uint32_t>, GroundLayers){};
    /// The recorded frame `finish` draws, and the rules of its pictures. Null
    /// for a game that hands no models over (GroundLayers::posed).
    const oa::present::scene::Frame* world{};
    const oa::present::GameRenderProfile* profile{};
    /// The battle's live camera. Null keeps this picture's own turn.
    const GroundLiveCamera* live_camera{};
    /// Set when this draw refused a turned picture and used the classic view.
    bool* live_refused{};
    /// Set to the renderer that drew the picture, where the caller asks:
    /// Hardware 2D for a 3D renderer's picture the graphics card did not draw.
    std::optional<oa::ui::engine_settings::Renderer>* drawn{};
};

/// Automatic and Software draw straight to the game's packed desktop.
/// A texture uploads the finished desktop. Only a layered presentation
/// needs the world commands and a separate overlay.
enum class GroundPath { automatic, software, texture, layered };

/// A synchronous terrain picture requested by the application.
struct GroundPresenter {
    /// The application's drawing options.
    void* context{};
    /// Draw into packed opaque XRGB and report the path. Null keeps the game's own surface.
    void (*draw)(void*, const GroundView&, std::span<uint32_t>, std::ostream&){};
    bool turned{}; ///< the caller also needs world geometry
    /// Queries the current menu choice. Null always uses the supplied draw function.
    GroundPath (*selected)(void*){};
    /// The machine can draw the turned view. False refuses that setting.
    bool graphics{true};
    /// The renderer that drew the last picture (GroundView::drawn); empty
    /// before any did.
    std::optional<oa::ui::engine_settings::Renderer> drawn{};

    /// Selects the drawing path before drawing the world.
    /// @return the game's default when the shell supplies no draw function
    [[nodiscard]] GroundPath path() const {
        if (!draw)
            return GroundPath::automatic;
        return selected ? selected(context) : GroundPath::layered;
    }
};

/// Yaw, pitch and zoom for one turned picture.
struct LiveAim {
    float yaw{};   ///< degrees, positive to the right
    float pitch{}; ///< degrees above the classic view
    float zoom{};  ///< scale of the picture
    bool unlocked{};
    float focus_dx{}; ///< horizontal focus shift, in the picture's pixels
    float focus_dz{}; ///< vertical focus shift, in the picture's pixels
};

/// The diagnostic orbit, or the battle camera when one is supplied.
/// A camera zoom of zero or less keeps the diagnostic scale.
///
/// @param camera the battle camera, or null for the diagnostic orbit
/// @param window the desktop window, or null for a bare map
/// @return the aim the drawer should use
[[nodiscard]] inline LiveAim
aimed_camera(const GroundLiveCamera* camera, const GroundWindow* window) noexcept {
    LiveAim aim{};
    aim.yaw = window ? -12.0F : 22.0F;
    aim.pitch = window ? -2.0F : -10.0F;
    aim.zoom = window ? 1.3F : 1.75F;
    if (camera == nullptr)
        return aim;
    aim.yaw = camera->yaw_degrees;
    aim.pitch = camera->pitch_degrees;
    aim.unlocked = camera->unlocked;
    aim.focus_dx = camera->focus_dx;
    aim.focus_dz = camera->focus_dz;
    if (camera->zoom > 0.0F)
        aim.zoom = camera->zoom;
    return aim;
}

/// True when the drawer should take the turned path.
/// A null camera leaves the caller's flag as it is. A camera on the classic
/// projection does not turn the picture by itself.
///
/// @param turned the caller already asked for the turned picture
/// @param camera the battle camera, or null
/// @return true when the turned picture should be drawn
[[nodiscard]] inline bool live_turn(bool turned, const GroundLiveCamera* camera) noexcept {
    if (camera == nullptr)
        return turned;
    const bool classic = camera->yaw_degrees == 0.0F && camera->pitch_degrees == 0.0F &&
                         camera->zoom == 1.0F && camera->focus_dx == 0.0F &&
                         camera->focus_dz == 0.0F;
    return turned || !classic;
}

/// The live picture can be drawn when a graphics device can run it.
///
/// @param available true when a device can draw the turned picture
/// @return true when the presenter may draw the live picture
[[nodiscard]] inline bool live_graphics_ready(bool available) noexcept {
    return available;
}

/// Clears graphics on a presenter the machine cannot draw as a live picture.
///
/// @param presenter the draw request
/// @param available true when a device can draw the turned picture
/// @return the presenter, with graphics cleared when the live picture is unavailable
[[nodiscard]] inline GroundPresenter
live_presenter(GroundPresenter presenter, bool available) noexcept {
    if (!live_graphics_ready(available))
        presenter.graphics = false;
    return presenter;
}

/// What the drawer knows before it asks the device.
struct TurnQuery {
    bool diagnostic{};    ///< the live-renderer check, which is not refused
    bool graphics{};      ///< the machine was not declined in advance
    bool camera_turned{}; ///< the battle camera is off the classic projection
    bool device_passed{}; ///< the shared Full 3D check passed
};

/// Draw the classic software picture, and say so, when a turned view cannot run.
struct TurnDecision {
    bool classic{}; ///< draw Software and ignore the battle camera
    bool refused{}; ///< the turned picture was declined
};

/// Decides whether this frame stays on the classic picture.
/// A diagnostic check is never refused. A classic camera is not a refusal.
///
/// @param query the draw and the device
/// @return classic and refused together when the turn cannot be drawn
[[nodiscard]] inline TurnDecision turned_decision(TurnQuery query) noexcept {
    TurnDecision decision{};
    if (query.diagnostic || !query.camera_turned)
        return decision;
    if (query.graphics && query.device_passed)
        return decision;
    decision.classic = true;
    decision.refused = true;
    return decision;
}

/// The device is asked only for a turned battle picture, not for the diagnostic orbit.
///
/// @param diagnostic the live-renderer check
/// @param camera_turned the battle camera is off the classic projection
/// @return true when this frame should create a device
[[nodiscard]] inline bool need_device(bool diagnostic, bool camera_turned) noexcept {
    if (diagnostic)
        return false;
    return camera_turned;
}

/// The device is asked only when a turned battle picture is still offered.
///
/// @param diagnostic the live-renderer check
/// @param camera_turned the battle camera is off the classic projection
/// @param graphics the machine was not declined in advance
/// @return true when this frame should create a device
[[nodiscard]] inline bool
should_probe(bool diagnostic, bool camera_turned, bool graphics) noexcept {
    if (!graphics)
        return false;
    return need_device(diagnostic, camera_turned);
}

/// The command word that declines the Full 3D device before a picture is drawn.
[[nodiscard]] inline bool command_is_fail_full_3d(std::string_view word) noexcept {
    return word == "--fail-full-3d-check";
}

/// The renderer used for one ground picture.
/// Classic refusal draws Software. Otherwise a chosen renderer wins, and the
/// diagnostic orbit uses Full 3D when nothing was chosen.
///
/// @param classic the turn was refused
/// @param chosen the command named a renderer
/// @param chosen_kind that renderer's value
/// @param diagnostic the live-renderer check
/// @param software the Software value
/// @param full the Full 3D value
/// @return the renderer value to draw
[[nodiscard]] inline int draw_mode_kind(
    bool classic, bool chosen, int chosen_kind, bool diagnostic, int software, int full
) noexcept {
    if (classic)
        return software;
    if (chosen)
        return chosen_kind;
    if (diagnostic)
        return full;
    return software;
}

/// Copies the view and clears its camera when the turn was refused.
/// Writes the refusal flag through the view's pointer.
///
/// @param ground the view that would have turned
/// @param classic drop the battle camera
/// @param refused tell the caller the turn was declined
/// @return the view to draw
[[nodiscard]] inline GroundView shown_view(GroundView ground, bool classic, bool refused) noexcept {
    if (classic)
        ground.live_camera = nullptr;
    if (refused && ground.live_refused != nullptr)
        *ground.live_refused = true;
    return ground;
}

/// Points the ground picture at the battle camera when the pose is not classic.
/// Always records where a refusal should be written.
///
/// @param ground the picture being drawn
/// @param posed the battle camera, kept alive by the caller through the draw
/// @param pass true when the pose leaves the classic projection
/// @param refused set by the drawer when it declines the turn
/// @return true after the pointers are stored
inline bool
arm_live(GroundView& ground, const GroundLiveCamera* posed, bool pass, bool* refused) noexcept {
    if (pass)
        ground.live_camera = posed;
    ground.live_refused = refused;
    return true;
}

} // namespace oa::app
