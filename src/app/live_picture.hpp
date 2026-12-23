// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The live picture of a battle: the scene built from a game's frame, the card
// renderer that draws it, and the drawn triangles a point is picked from. A
// game brings its own camera, visibility and interface; nothing here asks
// which game it is.
#pragma once

#include "full_3d_check.hpp"
#include "renderer_legacy_gpu.hpp"
#include "renderer_legacy_picking.hpp"
#include "renderer_legacy_scene.hpp"
#include "renderer_live_camera.hpp"
#include "renderer_live_gpu.hpp"
#include "renderer_live_picking.hpp"
#include "renderer_live_scene.hpp"
#include "unit_bounds.hpp"

#include "oa/core/types.h"
#include "oa/platform/job_pool.hpp"
#include "oa/present/renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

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
/// card renderer (renderer_live_gpu) and pick (renderer_live_picking).
/// Legacy 3D (LegacyTurned) gives the same names for its own, so that one
/// body of the runtime drives either (LivePicture::turned).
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
    static constexpr bool legacy = false;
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

/// Legacy 3D, the turned view as 0.9.3 drew it: its scene
/// (renderer_legacy_scene), card renderer (renderer_legacy_gpu) and pick
/// (renderer_legacy_picking), by FullTurned's names.
struct LegacyTurned {
    using Scene = renderer_legacy_scene::Scene;
    using Inputs = renderer_legacy_scene::Inputs;
    using CardCorner = renderer_legacy_scene::CardCorner;
    using Context = renderer_legacy_gpu::Context;
    using Vertex = renderer_legacy_gpu::Vertex;
    using Result = renderer_legacy_gpu::Result;
    using Lights = renderer_legacy_gpu::Lights;
    using DepthCue = renderer_legacy_gpu::DepthCue;
    using AtlasUpdate = renderer_legacy_gpu::AtlasUpdate;
    using WaterEffects = renderer_legacy_gpu::WaterEffects;
    using KeptGround = renderer_legacy_gpu::KeptGround;
    using ModelDraws = renderer_legacy_gpu::ModelDraws;
    using Overlay = renderer_legacy_gpu::Overlay;
    static constexpr bool legacy = true;
    static constexpr auto largest_vertex_count = renderer_legacy_gpu::largest_vertex_count;
    static constexpr auto build = &renderer_legacy_scene::build;
    static constexpr auto card_draws = &renderer_legacy_scene::card_draws;

    /// Starts a frame's root-prefix bounds, at the scene's default byte limit.
    static void begin_root_prefix_bounds(Inputs& inputs, Scene& scene) noexcept {
        renderer_legacy_scene::begin_root_prefix_bounds(inputs, scene);
    }

    static constexpr auto cached_card_type = &renderer_legacy_scene::cached_card_type;
    static constexpr auto card_corner = &renderer_legacy_scene::card_corner;
    static constexpr auto render = &renderer_legacy_gpu::render;
    static constexpr auto read_picture = &renderer_legacy_gpu::read_picture;
    static constexpr auto compose_overlay = &renderer_legacy_gpu::compose_overlay;
    static constexpr auto composed = &renderer_legacy_gpu::composed;
    static constexpr auto read_composed = &renderer_legacy_gpu::read_composed;
    static constexpr auto device = &renderer_legacy_gpu::device;
    static constexpr auto opened_device = &renderer_legacy_gpu::opened_device;
    static constexpr auto device_multisamples = &renderer_legacy_gpu::device_multisamples;
    static constexpr auto draws_lights = &renderer_legacy_gpu::draws_lights;
    static constexpr auto draws_markers = &renderer_legacy_gpu::draws_markers;
    static constexpr auto draws_models = &renderer_legacy_gpu::draws_models;
    static constexpr auto ground_coordinates = &renderer_legacy_picking::ground_coordinates;
    static constexpr auto project_block = &renderer_legacy_picking::project_block;
};

/// A turned view module's scene, the window's scene set aside while a
/// turned photo packs its own from a fresh one, and its card renderer.
///
/// @tparam Module FullTurned or LegacyTurned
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
/// @tparam Module FullTurned or LegacyTurned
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
    /// Tells whether the player sees a unit. Required.
    bool (*shown)(void* context, uint16_t id){};
    platform::job_pool::Pool* pool{}; ///< idle threads to project on, or null
    bool compact_coordinates{};       ///< read the ground's own coordinates
};

/// A battle's scenes, card renderer and last drawn triangles.
struct LivePicture {
    /// Full 3D's scene, set-aside scene and card renderer, which draw the
    /// turned view unless Legacy 3D's do. The window's scene is set aside
    /// while a turned photo packs its own from a fresh one, and put back
    /// before the window's frame is drawn.
    TurnedParts<FullTurned> full{};
    /// Legacy 3D's, which draw the turned view in Full 3D's place: made
    /// with the renderer while Runtime::set_live_renderer_legacy selects it.
    std::unique_ptr<TurnedParts<LegacyTurned>> legacy{};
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
    renderer_live_camera::Matrix picked_projection{};

    /// Holds the card a turned view is to be drawn on to the processor, once
    /// per device (run_full_3d_check). The host remembers a pass, and names
    /// its records by the device from here on.
    ///
    /// @param[in,out] host the window's renderer, which keeps the records
    /// @param device the device, not null
    /// @param forced_failure fail as a card that places a vertex wrongly would
    /// @return what was found; a pass remembered from another run counts
    static Full3dCheck check_device(RendererHost& host, SDL_GPUDevice* device, bool forced_failure);

    /// Projects the frame's triangles for the picks that follow, and finds
    /// each unit's bounds in the window.
    ///
    /// @param projection the camera the frame is drawn through
    /// @param facts the window's battlefield and who is seen
    void rebuild_picking(const renderer_live_camera::Matrix& projection, const PickFacts& facts);

    /// Finds the drawn ground under a point of the picture.
    ///
    /// @param x column, from the picture's left
    /// @param y row, from its top
    /// @param map_width the map's pixels across, past which no ground is taken
    /// @param map_height and down
    /// @return x, height and z in 16.16 map pixels, or nothing off the ground
    [[nodiscard]] std::optional<std::array<int32_t, 3>>
    ground_hit(float x, float y, float map_width, float map_height) const;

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
    ) const;

    /// Calls visit with the parts of the module that draws the turned view:
    /// Legacy 3D's when it is made, Full 3D's otherwise.
    ///
    /// @param visit takes the module's TurnedParts; it returns the same type for either
    /// @return what visit returns
    template <class Visit>
    decltype(auto) turned(Visit&& visit) {
        if (legacy)
            return visit(*legacy);
        return visit(full);
    }

    /// Calls visit with the parts of the module that draws the turned view.
    ///
    /// @param visit takes the module's TurnedParts; it returns the same type for either
    /// @return what visit returns
    template <class Visit>
    decltype(auto) turned(Visit&& visit) const {
        if (legacy)
            return visit(std::as_const(*legacy));
        return visit(full);
    }
};

} // namespace oa::app
