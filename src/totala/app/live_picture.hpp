// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture of a battle: the scene built from a game's frame, the card
// renderer that draws it, and the drawn triangles a point is picked from. A
// game brings its own camera, visibility and interface; nothing here asks
// which game it is.
#pragma once

#include "full_3d_check.hpp"
#include "renderer_live_camera.hpp"
#include "renderer_live_gpu.hpp"
#include "renderer_live_picking.hpp"
#include "renderer_live_scene.hpp"
#include "unit_bounds.hpp"

#include "oa/base/layout/types.h"
#include "oa/platform/job_pool.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/renderer.hpp"
#include "oa/present/scene/frame.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

struct SDL_GPUTexture;
struct SDL_Renderer;
struct SDL_Texture;

namespace oa::app {

class RendererHost;

/// The frame's triangles the pick passes over at once where its point lies
/// outside their bounds (LivePicture::pick_blocks).
inline constexpr std::size_t pick_block_triangles = 32;
/// The blocks of triangles a drawing thread projects at a time.
inline constexpr std::size_t pick_band_blocks = 512;

/// Whether bounds of triangles, in the picture's pixels, can hold a point
/// renderer_live_camera::triangle_hit accepts on one of them: the point lies
/// within them widened as triangle_hit widens a triangle's, by a share of a
/// width and a height no triangle among them exceeds.
///
/// @param bounds least across, least down, most across and most down
/// @param x the point across
/// @param y the point down
/// @return false where none of the triangles takes the point
[[nodiscard]] inline bool pick_bounds_hold(const std::array<float, 4>& bounds, float x, float y) {
    const double margin_x =
        (double(bounds[2]) - bounds[0]) * renderer_live_camera::triangle_bounds_tolerance;
    const double margin_y =
        (double(bounds[3]) - bounds[1]) * renderer_live_camera::triangle_bounds_tolerance;
    return x >= bounds[0] - margin_x && x <= bounds[2] + margin_x && y >= bounds[1] - margin_y &&
           y <= bounds[3] + margin_y;
}

/// Full 3D, the turned view on the card: its scene (renderer_live_scene),
/// card renderer (renderer_live_gpu) and pick (renderer_live_picking), by
/// the names the runtime's turned view asks for (LivePicture::turned).
struct FullTurned {
    using Scene = renderer_live_scene::Scene;
    using Inputs = renderer_live_scene::Inputs;
    using CardCorner = renderer_live_scene::CardCorner;
    using Context = renderer_live_gpu::Context;
    using Vertex = renderer_live_gpu::Vertex;
    using Result = renderer_live_gpu::Result;
    using Lights = renderer_live_gpu::Lights;
    using DepthCue = renderer_live_gpu::DepthCue;
    using AtlasUpdate = renderer_live_gpu::AtlasUpdate;
    using WaterEffects = renderer_live_gpu::WaterEffects;
    using KeptGround = renderer_live_gpu::KeptGround;
    using ModelDraws = renderer_live_gpu::ModelDraws;
    using Overlay = renderer_live_gpu::Overlay;
    static constexpr auto largest_vertex_count = renderer_live_gpu::largest_vertex_count;
    static constexpr auto build = &renderer_live_scene::build;
    static constexpr auto card_draws = &renderer_live_scene::card_draws;

    /// Starts a frame's root-prefix bounds, at the scene's default byte limit.
    static void begin_root_prefix_bounds(Inputs& inputs, Scene& scene) noexcept {
        renderer_live_scene::begin_root_prefix_bounds(inputs, scene);
    }

    static constexpr auto cached_card_type = &renderer_live_scene::cached_card_type;
    static constexpr auto card_corner = &renderer_live_scene::card_corner;
    static constexpr auto render = &renderer_live_gpu::render;
    static constexpr auto read_picture = &renderer_live_gpu::read_picture;
    static constexpr auto compose_overlay = &renderer_live_gpu::compose_overlay;
    static constexpr auto composed = &renderer_live_gpu::composed;
    static constexpr auto read_composed = &renderer_live_gpu::read_composed;
    static constexpr auto device = &renderer_live_gpu::device;
    static constexpr auto opened_device = &renderer_live_gpu::opened_device;
    static constexpr auto device_multisamples = &renderer_live_gpu::device_multisamples;
    static constexpr auto draws_lights = &renderer_live_gpu::draws_lights;
    static constexpr auto draws_markers = &renderer_live_gpu::draws_markers;
    static constexpr auto draws_models = &renderer_live_gpu::draws_models;
    static constexpr auto ground_coordinates = &renderer_live_picking::ground_coordinates;
    static constexpr auto project_block = &renderer_live_picking::project_block;
};

/// A turned view module's scene, the window's scene set aside while a
/// turned photo packs its own from a fresh one, and its card renderer.
///
/// @tparam Module FullTurned
template <class Module>
struct TurnedParts : Module {
    using Drawn = Module; ///< the module, for its TurnedFrame
    typename Module::Scene scene{};
    std::optional<typename Module::Scene> parked_scene{};
    typename Module::Context gpu{};
};

/// The live picture's frame: the arguments of the module's render. The
/// registered context is the module's card context. The seam does not read this.
template <class Module>
struct TurnedFrame {
    std::span<const typename Module::Vertex> vertices{};
    std::span<const uint8_t> texture_rgba{};
    uint32_t texture_width{};
    uint32_t texture_height{};
    uint64_t atlas_revision{};
    uint32_t output_width{};
    uint32_t output_height{};
    const std::array<float, 12>* projection{};
    std::vector<uint8_t>* output_rgba{};
    std::string* error{};
    uint32_t requested_supersample{};
    const typename Module::AtlasUpdate* atlas_update{};
    const typename Module::WaterEffects* water{};
    const typename Module::KeptGround* ground{};
    std::function<void()> while_drawing{};
    const typename Module::Lights* lights{};
    const typename Module::ModelDraws* models{};
    const typename Module::DepthCue* depth{};
    typename Module::Result* result{};
};

/// Draws a prepared frame as the engine's live picture.
///
/// @tparam Module FullTurned
/// @param[in,out] parts the module's scene and card renderer
/// @param[in,out] frame the arguments of its render; the result is set here
/// @return what the card renderer gave, failed where the session refused it
template <class Module>
[[nodiscard]] typename Module::Result
present_turned(TurnedParts<Module>& parts, TurnedFrame<Module>& frame);

/// What a pick asks of the game whose battle is drawn.
struct PickFacts {
    int32_t left{}; ///< the battlefield's first column in the window
    int32_t top{};
    void* context{}; ///< handed to `shown`
    /// Tells whether the player sees a unit. Null where only the ground is
    /// picked, whose triangles alone are then projected.
    bool (*shown)(void* context, uint16_t id){};
    platform::job_pool::Pool* pool{}; ///< idle threads to project on, or null
    bool compact_coordinates{};       ///< read the ground's own coordinates
};

/// Whether the sun of the map drawn casts shadows in a picture.
struct SunRule {
    bool stored{};        ///< the player has the sun cast shadows
    bool light_machine{}; ///< the machine is a light one, which draws none
    /// What the renderer the player chose can draw.
    oa::present::renderer::Capabilities picture{};
    /// A check asks for the shadows whatever the renderer can draw. A light
    /// machine still draws none.
    bool checked{};
};

/// Tells whether a picture's sun casts shadows: the player and the machine
/// allow them, the map's sun is above the horizon, and some ground is drawn.
///
/// @param rule what the player and the machine allow
/// @param sun the light the models are drawn in
/// @param crop the ground drawn: left, top, right and bottom in map pixels
/// @return true when the picture lays the sun's shadows
[[nodiscard]] bool sun_casts_shadows(
    const SunRule& rule,
    const oa::present::materials::MapLight& sun,
    const std::array<int32_t, 4>& crop
) noexcept;

/// Works out depth of field and haze for a turned photo. Both are drawn by
/// the distance from the camera, so neither needs the ground's heights.
///
/// @param rows the camera the photo is drawn through
/// @param focus the ground that stays sharp, in map pixels: across, up and
///     down. Null leaves the blur off, and the haze starts at the camera's 0.
/// @param blur the widest blur, in the drawn picture's pixels; 0 for none
/// @param haze how far the far end fades into the air, 0 to 100
/// @return what the card draws after the lights
[[nodiscard]] renderer_live_gpu::DepthCue photo_depth_cue(
    const renderer_live_camera::Matrix& rows,
    const std::array<float, 3>* focus,
    int32_t blur,
    int32_t haze
);

/// Tells whether the processor draws the turned view for a check: SDL's dummy
/// driver is up, and the renderer has opened no graphics device.
///
/// @param gpu the card renderer
/// @return false in a build without the checks
[[nodiscard]] bool processor_draws_turned(const renderer_live_gpu::Context& gpu);

/// What laying the sun's shadows on a scene came to.
struct SunLaid {
    oa::present::gpu_world::SunShadowLaid shadows{};
    bool casts{};             ///< the sun was to cast them, and no shadow is drawn as a picture
    long long microseconds{}; ///< how long it took
};

/// One turned picture: the scene's inputs, and what the game adds to them.
/// Only `inputs`, `frame`, `projection`, the size and `pick` are asked of
/// every game.
///
/// @tparam Module FullTurned
template <class Module>
struct PictureOrder {
    /// What the scene is built from, complete but for the drawn shadows.
    typename Module::Inputs* inputs{};
    const oa::present::scene::Frame* frame{};
    SunRule sun{};
    /// The camera the card draws through, read after `before_draw`.
    const renderer_live_camera::Matrix* projection{};
    uint32_t width{}; ///< the picture's size
    uint32_t height{};
    uint32_t supersample{1}; ///< the samples asked for along each axis of a pixel
    PickFacts pick{};
    /// The scene built last is drawn again as it stands.
    bool hold_scene{};
    /// In a build that holds the checks, the processor draws where SDL's
    /// dummy driver has no graphics device.
    bool processor_may_draw{};
    /// The packs' shaders that draw units; null for none.
    oa::present::shader_packs::UnitShading* pack_shading{};
    /// Told of each scene before it is drawn: whether one stands, what the
    /// sun laid on it, null for a scene held, and whether it was built again
    /// because the card refused its markers.
    std::function<void(bool built, const SunLaid* laid, bool again)> scene_ready{};
    /// Adds what only this game draws, the lights and a photo's depth cue
    /// among them, once the scene stands.
    std::function<void(TurnedFrame<Module>& frame)> before_draw{};
    /// Has the card refuse the markers of one picture, for a check; null for none.
    bool* refuse_markers_once{};
};

/// What drawing a picture came to.
template <class Module>
struct PictureDrawn {
    typename Module::Result result{Module::Result::failed};
    bool built{};        ///< the scene stands
    bool by_processor{}; ///< the processor drew it, for a check
    /// The samples along each axis of a pixel it was drawn with and reduced
    /// from, a card's own multisampling among them; 1 for one drawn straight.
    uint32_t supersample{1};
};

/// Destroys a texture of the window's renderer.
struct WindowTextureRelease {
    /// Destroys it.
    ///
    /// @param texture the texture
    void operator()(SDL_Texture* texture) const noexcept;
};

/// The window's own texture of a picture that stays on the card.
struct WindowPicture {
    std::unique_ptr<SDL_Texture, WindowTextureRelease> texture{};
    SDL_GPUTexture* source{}; ///< the card's texture it shows
    SDL_Renderer* renderer{}; ///< the renderer it was made on
};

/// A battle's scenes, card renderer and last drawn triangles.
struct LivePicture {
    /// Full 3D's scene, set-aside scene and card renderer, which draw the
    /// turned view. The window's scene is set aside while a turned photo
    /// packs its own from a fresh one, and put back before the window's
    /// frame is drawn.
    TurnedParts<FullTurned> full{};
    std::vector<uint8_t> rgba{};
    std::vector<std::array<float, 3>> projected{};
    std::vector<uint16_t> triangle_units{};
    UnitBounds unit_bounds{};
    /// The bounds of each model the card draws (Scene::cards), in the
    /// window's pixels, as a unit's are.
    std::vector<oa::Rect32> card_bounds{};
    /// The bounds of each block of pick_block_triangles of the frame's
    /// triangles, in the picture's pixels, which the pick passes over where
    /// its point lies outside them (pick_bounds_hold): least across, least
    /// down, most across and most down of their finite corners. Unbounded
    /// where a sliver among them may take a point past its own bounds.
    std::vector<std::array<float, 4>> pick_blocks{};
    /// The kept ground whose corners projected and blocks the pick holds:
    /// its revision (Scene::ground_revision, none for no kept ground), its
    /// vertices and the camera they were projected through.
    uint64_t picked_ground_revision{};
    std::size_t picked_ground_vertices{};
    renderer_live_camera::Matrix projected_through{};
    /// The camera of the last picture drawn, which picks are made through.
    renderer_live_camera::Matrix picked_projection{};

    /// A seen unit's vertices in the last picture, and their bounds.
    struct PickedRange {
        uint16_t unit_id{};
        std::size_t first_vertex{};
        std::size_t vertex_count{};
        oa::Rect32 bounds{}; ///< in the window's pixels
    };

    std::vector<PickedRange> picked_ranges{};
    /// The last picture's triangles wait for a pick to be projected, as the
    /// rest here says.
    bool pick_pending{};
    bool pick_whole{};                     ///< every triangle, not the ground's alone
    bool pick_compact_coordinates{};       ///< read the ground's own coordinates
    platform::job_pool::Pool* pick_pool{}; ///< the threads to project on, or null
    uint64_t picks_projected{};            ///< pictures whose triangles were projected
    /// What window_texture made, let go before the card's side of it.
    WindowPicture window{};

    /// Holds the card a turned view is to be drawn on to the processor, once
    /// per device (run_full_3d_check). The host remembers a pass, and names
    /// its records by the device from here on.
    ///
    /// @param[in,out] host the window's renderer, which keeps the records
    /// @param device the device, not null
    /// @param forced_failure fail as a card that places a vertex wrongly would
    /// @return what was found; a pass remembered from another run counts
    static Full3dCheck check_device(RendererHost& host, SDL_GPUDevice* device, bool forced_failure);

    /// Gives a picture the card keeps to the window's renderer, with nothing
    /// read back or sent: a texture of the renderer that is the card's own.
    /// It is made once for each picture's texture and size, and dropped
    /// (drop_window_texture) before the renderer goes.
    ///
    /// @param renderer the window's renderer, not null
    /// @param shown the card's texture, on the device this picture draws on
    /// @param width its size
    /// @param height and down
    /// @param[out] error why the window cannot draw it
    /// @return the texture, this object's; null where the renderer does not
    ///     draw on the picture's device, or SDL refuses it
    SDL_Texture* window_texture(
        SDL_Renderer* renderer,
        SDL_GPUTexture* shown,
        uint32_t width,
        uint32_t height,
        std::string& error
    );

    /// Lets go of the texture window_texture made, before its renderer goes.
    void drop_window_texture() noexcept;

    /// Draws one turned picture, for every game: builds the scene, lays the
    /// sun's shadows on it, has the card draw it and finds the units' bounds
    /// while the card does. A card that refuses the markers has the scene built
    /// and drawn again without them.
    ///
    /// Throws std::runtime_error when a check of the sun's shadows finds none.
    ///
    /// @tparam Module FullTurned
    /// @param[in,out] parts the module's scene and card renderer, of this picture
    /// @param order what to draw
    /// @param[out] error why it was not drawn
    /// @return whether it was; `rgba` then holds it unless the card keeps it
    template <class Module>
    PictureDrawn<Module>
    draw_picture(TurnedParts<Module>& parts, const PictureOrder<Module>& order, std::string& error);

    /// Finds each unit's bounds in the window, and leaves the frame's
    /// triangles to be projected once something is picked (settle_picking).
    ///
    /// @param projection the camera the frame is drawn through
    /// @param facts the window's battlefield and who is seen
    void rebuild_picking(const renderer_live_camera::Matrix& projection, const PickFacts& facts);

    /// Projects the last picture's triangles, unless they are. A pick does so
    /// itself; whatever reads `projected`, `triangle_units` or `pick_blocks`
    /// asks for it first, and before the scene is built again.
    void settle_picking();

    /// Forgets the picture picked from, and leaves nothing to pick.
    void forget_picking() noexcept;

    /// Finds the drawn ground under a point of the picture.
    ///
    /// @param x column, from the picture's left
    /// @param y row, from its top
    /// @param map_width the map's pixels across, past which no ground is taken
    /// @param map_height and down
    /// @return x, height and z in 16.16 map pixels, or nothing off the ground
    [[nodiscard]] std::optional<std::array<int32_t, 3>>
    ground_hit(float x, float y, float map_width, float map_height);

    /// Finds the unit drawn nearest under a point of the picture.
    ///
    /// @param projection the camera the frame was drawn through
    /// @param x column, from the picture's left
    /// @param y row, from its top
    /// @param context handed to `takes`
    /// @param takes tells whether a unit may be picked
    /// @return its number, or 0
    [[nodiscard]] uint16_t unit_under(
        const renderer_live_camera::Matrix& projection,
        float x,
        float y,
        const void* context,
        bool (*takes)(const void* context, uint16_t id)
    );

    /// Calls visit with the parts of the module that draws the turned view.
    ///
    /// @param visit takes the module's TurnedParts
    /// @return what visit returns
    template <class Visit>
    decltype(auto) turned(Visit&& visit) {
        return visit(full);
    }

    /// Calls visit with the parts of the module that draws the turned view.
    ///
    /// @param visit takes the module's TurnedParts
    /// @return what visit returns
    template <class Visit>
    decltype(auto) turned(Visit&& visit) const {
        return visit(full);
    }
};

} // namespace oa::app
