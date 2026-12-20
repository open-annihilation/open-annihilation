// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Live match camera and GPU battlefield composition.
#include "oa/app/runtime.hpp"
#include "unit_bounds.hpp"
#include "oa/app/camera_inversion.hpp"
#include "oa/app/shell/frame_coordinates.hpp"
#include "bench_timers.hpp"
#include "plan_work_counts.hpp"
#include "root_prefix_counts.hpp"
#include "director_state.hpp"
#include "match_models.hpp"
#include "model_shadow_metadata.hpp"
#include "preplanning_visibility_bounds.hpp"
#include "engine_settings_state.hpp"
#include "renderer_effects.hpp"
#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/render_host.hpp"
#include "photo_state.hpp"
#include "render_run.hpp"
#include "renderer_live_camera.hpp"
#include "renderer_live_gpu.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_live_overlay.hpp"
#include "renderer_live_picking.hpp"
#include "renderer_live_scene.hpp"
#include "renderer_legacy_gpu.hpp"
#include "renderer_legacy_picking.hpp"
#include "renderer_legacy_scene.hpp"
#include "runtime_ground_query_check.hpp"
#include "renderer_water_surface.hpp"
#include "ta_render_profile.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/app/shell/xrgb_conversion.hpp"
#include "oa/data/languages/interface_text.hpp"
#include "oa/platform/files.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/platform/render_probe.hpp"
#include "live_picture_replacements.hpp"
#include "live_unit_shading.hpp"
#include "oa/app/package_install/oagfx.hpp"
#include "oa/formats/graphics_pack/names.hpp"

#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "sun_shadow_check.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/renderer.hpp"
#include "oa/present/photo/looks.hpp"
#include "oa/sim/unit_movement/terrain.hpp"
#include "oa/ui/hud/health_bar.hpp"
#include "oa/ui/hud/shared_views.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <bit>
#include <cmath>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace oa::app {

namespace render_probe = oa::platform::render_probe;

namespace {
/// Dedicated windowless-check state; ordinary frames never record observations.
thread_local ground_query_check::State ground_query_observations{};

/// Hashes the same live object's emitted and picking inputs around a check-only attempt.
/// Object bytes, including unchanged padding, are compared only before/after that call.
/// @param parts the turned view's module, whose scene the frame built (TurnedParts)
/// @param live the private renderer whose completed frame the check observes
/// @return a digest of Scene-owned GPU payload, projection, readback and picking storage
template <class Parts, class Live>
uint64_t ground_query_frame_digest(const Parts& parts, const Live& live) noexcept {
    constexpr uint64_t factor = 1099511628211ULL;
    uint64_t hash = 14695981039346656037ULL;
    const auto bytes = [&](const auto& values) {
        for (const auto byte : std::as_bytes(std::span(values)))
            hash = (hash ^ std::to_integer<uint8_t>(byte)) * factor;
    };
    const auto word = [&](const auto& value) { bytes(std::span(&value, 1)); };
    const auto range = [&](const auto& values) {
        word(values.size());
        bytes(values);
    };
    const auto& scene = parts.scene;
    range(scene.vertices);
    range(scene.translucent_vertices);
    range(scene.unit_ranges);
    range(scene.translucent_ranges);
    // A frame no pack's shader draws keeps the digest it had before shaders.
    if constexpr (requires { scene.shaded_ranges; })
        if (!scene.shaded_ranges.empty())
            range(scene.shaded_ranges);
    range(scene.texture_rgba);
    word(scene.texture_width);
    word(scene.texture_height);
    word(scene.texture_revision);
    word(scene.ground_revision);
    word(scene.kept_ground_revision);
    word(scene.ground_points_revision);
    word(scene.terrain_vertex_count);
    word(scene.card_ground.vertex_count);
    word(scene.card_ground.revision);
    word(scene.card_ground.next_revision);
    word(scene.card_ground.next_first);
    word(scene.card_ground.next_count);
    range(scene.card_ground.next);
    const auto& atlas = scene.atlas_update;
    word(atlas.previous_revision);
    word(atlas.first_row);
    word(atlas.end_row);
    word(atlas.frame_first_row);
    word(atlas.frame_end_row);
    range(atlas.regions);
    const auto cards = Parts::card_draws(scene.card_types, scene.cards);
    range(cards.corners);
    word(cards.corners_revision);
    range(cards.instances);
    range(cards.positions);
    range(cards.root_prefix_points);
    range(cards.root_prefix_poses);
    if constexpr (!Parts::legacy) {
        range(cards.type_vertices);
        word(cards.type_vertices_revision);
        range(cards.piece_records);
        range(cards.placements);
    }
    range(cards.piece_frames);
    range(cards.textures);
    range(cards.indices);
    range(cards.runs);
    if constexpr (Parts::legacy) {
        range(cards.casts);
        range(cards.cast_indices);
        range(cards.cast_runs);
    } else {
        range(cards.listed);
        range(cards.groups);
        range(cards.casts);
        range(cards.cast_listed);
        range(cards.cast_groups);
    }
    word(cards.shadow_map.left);
    word(cards.shadow_map.top);
    word(cards.shadow_map.scale);
    word(cards.shadow_map.width);
    word(cards.shadow_map.height);
    word(cards.shadow_vertex);
    word(cards.shadow_ground);
    range(cards.markers);
    range(cards.marker_runs);
    range(cards.marker_uv);
    range(scene.cards.units);
    range(live.projection);
    range(live.rgba);
    range(live.projected);
    range(live.triangle_units);
    range(live.card_bounds);
    range(live.pick_blocks);
    range(live.picked_projection);
    word(live.picked_ground_revision);
    word(live.picked_ground_vertices);
    for (uint32_t slot = 0; slot < UnitBounds::max_slots; ++slot) {
        const auto* bounds = live.unit_bounds.find(static_cast<uint16_t>(slot));
        word(bounds != nullptr);
        if (bounds != nullptr) {
            word(slot);
            word(bounds->x1);
            word(bounds->y1);
            word(bounds->x2);
            word(bounds->y2);
        }
    }
    return hash;
}

/// Camera rotation per logical mouse pixel. Kingdoms uses the same step.
constexpr float orbit_degrees_per_pixel = renderer_live_camera::orbit_degrees_per_pixel;

/// Two places are the same to the view when they are under a map pixel apart.
bool same_view_place(double one, double other) noexcept {
    return std::abs(one - other) < 1.0;
}

/// Painted height cell edge and the classic projection's height lift.
constexpr int terrain_cell_edge = 16;
constexpr float height_lift = 0.5F;
/// Projected diameter at which ordinary units use owner-coloured markers.
constexpr float unit_marker_pixels = 5.0F;

/// Binds one prepared camera and active shadow map to the current draw.
/// @param prepared the current view geometry
/// @param width the final battlefield columns
/// @param height the final battlefield rows
/// @param draw the current presentation draw
/// @return the geometry proof's current-frame inputs
preplanning_visibility::FrameView visibility_frame(
    const renderer_live_frame::Prepared& prepared, uint32_t width, uint32_t height, uint64_t draw
) noexcept {
    const auto& crop = prepared.crop;
    const auto shadow =
        renderer_live_frame::shadow_map_for_crop(crop[0], crop[1], crop[2], crop[3]);
    preplanning_visibility::FrameView frame;
    frame.projection = prepared.projection;
    frame.shadow_bounds = {
        shadow.left,
        shadow.top,
        shadow.left + shadow.width * shadow.scale,
        shadow.top + shadow.height * shadow.scale
    };
    frame.width = width;
    frame.height = height;
    frame.shadow_scale = shadow.scale;
    frame.frame = draw;
    return frame;
}

/// The frame's triangles the pick passes over at once where its point lies
/// outside their bounds (LiveRenderer::pick_blocks).
constexpr std::size_t pick_block_triangles = 32;
/// The blocks of triangles a drawing thread projects at a time.
constexpr std::size_t pick_band_blocks = 512;

/// Whether bounds of triangles, in the picture's pixels, can hold a point
/// renderer_live_camera::triangle_hit accepts on one of them: the point lies
/// within them widened as triangle_hit widens a triangle's, by a share of a
/// width and a height no triangle among them exceeds.
///
/// @param bounds least across, least down, most across and most down
/// @param x the point across
/// @param y the point down
/// @return false where none of the triangles takes the point
bool pick_bounds_hold(const std::array<float, 4>& bounds, float x, float y) {
    const double margin_x =
        (double(bounds[2]) - bounds[0]) * renderer_live_camera::triangle_bounds_tolerance;
    const double margin_y =
        (double(bounds[3]) - bounds[1]) * renderer_live_camera::triangle_bounds_tolerance;
    return x >= bounds[0] - margin_x && x <= bounds[2] + margin_x && y >= bounds[1] - margin_y &&
           y <= bounds[3] + margin_y;
}

/// A scene triangle that can reach the pixels the lights' visibility asks
/// for, with the pixels its bounds cover.
struct VisibilityReach {
    std::size_t index{}; ///< the triangle's first vertex
    int x0{};
    int x1{};
    int y0{};
    int y1{};
};
} // namespace

void ground_query_check::begin(bool simulate_failure) noexcept {
    ground_query_observations = {};
    ground_query_observations.watching = true;
    ground_query_observations.fail_next = simulate_failure;
}

void ground_query_check::end() noexcept {
    ground_query_observations.watching = false;
    ground_query_observations.fail_next = false;
}

ground_query_check::State ground_query_check::read() noexcept {
    return ground_query_observations;
}

namespace {
/// Full 3D, the turned view on the card: its scene (renderer_live_scene),
/// card renderer (renderer_live_gpu) and pick (renderer_live_picking).
/// Legacy 3D (LegacyTurned) gives the same names for its own, so that one
/// body of the runtime drives either (Runtime::LiveRenderer::turned).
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

/// The turned picture's own draw. `context` is the module's card context.
template <class Module>
void draw_turned(void* context, const oa::present::renderer::Scene& scene) {
    auto* gpu = static_cast<typename Module::Context*>(context);
    const auto* frame = static_cast<const TurnedFrame<Module>*>(scene.prepared);
    if (gpu == nullptr || frame == nullptr || frame->result == nullptr ||
        frame->projection == nullptr || frame->output_rgba == nullptr || frame->error == nullptr)
        return;
    *frame->result = Module::render(
        *gpu,
        frame->vertices,
        frame->texture_rgba,
        frame->texture_width,
        frame->texture_height,
        frame->atlas_revision,
        frame->output_width,
        frame->output_height,
        *frame->projection,
        *frame->output_rgba,
        *frame->error,
        frame->requested_supersample,
        frame->atlas_update,
        frame->water,
        frame->ground,
        frame->while_drawing,
        frame->lights,
        frame->models,
        frame->depth
    );
}

} // namespace

struct Runtime::LiveRenderer {
    renderer_live_camera::State camera{};
    renderer_live_camera::Matrix projection{};
    renderer_live_camera::View view{};
    /// The ground under the middle of the window, from the frame before,
    /// in world units. A larger photo uses this point rather than a pick
    /// in its own pixels, which the frame before did not project.
    bool focus_held{};
    float focus_x{};
    float focus_height{};
    float focus_z{};
    /// The picture the last frame projected, in pixels. A photo's own frame
    /// at a larger size projects another picture than the window's, so the
    /// frame after it, which puts the window back, does not pick the focus
    /// from it.
    int32_t projected_width{};
    int32_t projected_height{};
    bool pivot_held{};
    /// The view aim_live_view_at_match replaced, put back by
    /// restore_live_ground, so a check's corner does not stay as the
    /// height of the next frame.
    bool aimed_kept{};
    renderer_live_camera::View aimed_view{};
    renderer_live_camera::Matrix aimed_projection{};
    bool aimed_pivot{};
    /// A turn from a classic place past this zoom's limits pulled the view
    /// in. The classic place and the centre it remembered go back when the
    /// view turns back, unless the turned view has moved since.
    bool classic_kept{};
    double classic_x{};
    double classic_z{};
    ViewHold classic_hold{};
    double pulled_x{};
    double pulled_z{};
    /// Full 3D's scene, set-aside scene and card renderer, which draw the
    /// turned view unless Legacy 3D's do. The window's scene is set aside
    /// while a turned photo packs its own from a fresh one, and put back
    /// before the window's frame is drawn.
    TurnedParts<FullTurned> full{};
    /// Legacy 3D's, which draw the turned view in Full 3D's place: made
    /// with the renderer while Runtime::set_live_renderer_legacy selects it.
    std::unique_ptr<TurnedParts<LegacyTurned>> legacy{};
    /// One initial retained-ground preparation attempt in this Scene/match lifetime.
    bool initial_ground_queries_attempted{};
    bool scene_built{};                  ///< the last frame's scene was built
    uint64_t root_prefix_source_frame{}; ///< observed planner frame successfully drawn by the GPU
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
    bool dragging{};
    uint8_t drag_button{};
    bool orbiting{};
    bool failed{};
    bool unavailable{};
    bool marker_failure_once{}; ///< a dedicated native check's optional-resource failure
    const void* match{};

    /// The camera of the last frame drawn, turned or classic: a frame that
    /// needs more room than the renderer has goes back to it, rather than to
    /// the classic view, so that a turn or a zoom stops where the frames
    /// could still be drawn.
    struct Drawn {
        bool held{};
        renderer_live_camera::State camera{};
        renderer_live_camera::View view{};
        std::array<double, 2> place{};
        float zoom{};
        Runtime::ViewHold view_hold{};
    };

    Drawn drawn{};
    /// The view has gone back for lack of room since a frame last drew
    /// where it was asked to: reported once until then.
    bool out_of_room{};
    /// The frame being drawn again is drawn from the camera last drawn.
    bool went_back{};

    /// The lists the lights' visibility keeps from one frame to the next,
    /// so that once they have grown a frame allocates nothing.
    struct VisibilityLists {
        /// Each run's triangles, in their order.
        std::vector<std::vector<VisibilityReach>> found;
        /// Each run's triangles by band: their places in the run's list.
        std::vector<std::vector<uint32_t>> by_band;
        /// Where each band's places start in each run's by_band, a run's
        /// bands one after another with the end after its last.
        std::vector<uint32_t> band_starts;
        /// The columns each band of rows asks for.
        std::vector<uint32_t> band_left;
        std::vector<uint32_t> band_right;
    };

    VisibilityLists visibility_lists{};

    /// What the processor paints over a turned frame the card keeps
    /// (renderer_live_overlay.hpp): the battlefield layer is the overlay
    /// canvas, cleared to the key, and over it the operations the painters
    /// would have made on the picture.
    struct Overlay {
        /// The frame drawn last left its picture on the card, and the
        /// battlefield layer holds its canvas; until the next frame's
        /// drawing, for what reads the frame in memory after it shows.
        bool painted{};
        std::array<uint8_t, 3> key{};
        std::vector<renderer_live_overlay::Operation> operations{};
        uint32_t lines{}; ///< lines of text laid on the canvas
        /// What the card is given, kept so that once grown a frame
        /// allocates nothing.
        renderer_live_overlay::Packed packed{};
        std::vector<uint8_t> words{};
        std::vector<uint8_t> bands{};
    };

    Overlay overlay{};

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

void Runtime::drop_live_team_frames() {
    if (live_renderer_ == nullptr)
        return;
    // The ground stays. The units' texels are packed again from the recoloured frames.
    live_renderer_->turned([](auto& parts) {
        parts.scene.materials.clear();
        ++parts.scene.texture_revision;
    });
    // Full 3D's installed faces name rectangles in the atlas just cleared.
    if (!live_renderer_->legacy)
        live_renderer_->full.scene.installed_faces.clear();
}

void Runtime::destroy_live_renderer(LiveRenderer* renderer) noexcept {
    delete renderer;
}

Runtime::LiveRenderer& Runtime::ensure_live_renderer() {
    if (!live_renderer_) {
        live_renderer_.reset(new LiveRenderer{});
        if (live_renderer_legacy_)
            live_renderer_->legacy = std::make_unique<TurnedParts<LegacyTurned>>();
        // A turned view in the game's window draws on the device the window
        // can present through; a check, a director or a headless run draws
        // on a device of its own and reads its pictures back.
        if (render_run_ && render_run_->host != nullptr && sdl_.window != nullptr &&
            director_ == nullptr && !options_.headless_check) {
            SDL_GPUDevice* const shared = render_run_->host->card_device();
            live_renderer_->turned([shared](auto& parts) { parts.gpu.shared_device = shared; });
        }
    }
    return *live_renderer_;
}

void Runtime::set_live_renderer_legacy(bool legacy) {
    if (legacy == live_renderer_legacy_)
        return;
    live_renderer_legacy_ = legacy;
    // The next turned frame makes the renderer again, with the module chosen.
    release_live_renderer();
}

void Runtime::release_live_renderer() noexcept {
    // The registration goes before the context. Its teardown makes nothing
    // of its own; the context's destructor releases the device, as before.
    clear_engine_live_picture();
    // The window's texture shows the card's, which goes with the renderer.
    if (turned_world_tex_ != nullptr)
        SDL_DestroyTexture(turned_world_tex_);
    turned_world_tex_ = nullptr;
    turned_world_source_ = nullptr;
    if (options_.check_live_renderer && ground_query_observations.watching && live_renderer_)
        ++ground_query_observations.destructions;
    live_renderer_.reset();
}

void Runtime::follow_card_presentation() {
    if (!render_run_ || render_run_->host == nullptr || sdl_.window == nullptr ||
        render_run_->device_lost)
        return;
    auto& host = *render_run_->host;
    const bool wanted =
        !card_presentation_refused_ && director_ == nullptr && !options_.headless_check &&
        screen_ == Screen::match && match_ && live_renderer_active() && !live_renderer_failed() &&
        live_renderer_->turned([](const auto& parts) {
            return parts.gpu.shared_device != nullptr && !parts.gpu.device_unavailable;
        });
    if (wanted == host.presenting_on_card())
        return;
    // Every texture made on the renderer goes with it, and each is made
    // again as it is drawn, as after a device reset.
    forget_render_textures();
    sdl_.renderer = nullptr;
    std::string error;
    if (!wanted) {
        host.present_walked();
    } else if (!host.present_on_card(error)) {
        card_presentation_refused_ = true;
        std::cout << graphics_log_prefix << "the 3D view's pictures are read back: " << error
                  << '\n'
                  << std::flush;
    }
    sdl_.renderer = host.renderer();
    // The "+stats" overlay names the renderer the window presents through
    // now: SDL's renderer on the card's device, or the one the walk made.
    if (host.presenting_on_card()) {
        const auto facts = render_probe::describe(sdl_.renderer, render_probe::AdapterRead::read);
        take_renderer_names(facts.renderer, stats_adapter_name(facts));
    } else {
        take_renderer_names(host.facts().renderer, stats_adapter_name(host.facts()));
    }
    // A new renderer waits for the display only once it is asked to.
    vertical_sync_in_effect_ = false;
    apply_vertical_sync();
    apply_output_mode();
}

bool Runtime::turned_overlay_painted() const noexcept {
    return live_renderer_ && live_renderer_->overlay.painted;
}

bool Runtime::paints_turned_overlay() {
    return turned_overlay_painted() && &paint_target() == &match_world_cpu_;
}

std::size_t Runtime::turned_overlay_operation_count() const noexcept {
    return live_renderer_ ? live_renderer_->overlay.operations.size() : 0;
}

std::array<uint8_t, 3> Runtime::turned_overlay_key() const noexcept {
    return live_renderer_ ? live_renderer_->overlay.key : std::array<uint8_t, 3>{};
}

void Runtime::note_turned_operation(const renderer_live_overlay::Operation& operation) {
    if (turned_overlay_painted())
        live_renderer_->overlay.operations.push_back(operation);
}

void Runtime::begin_turned_text_line() noexcept {
    if (turned_overlay_painted())
        ++live_renderer_->overlay.lines;
}

void Runtime::note_turned_text_run(const oa::present::TextWorldRun& run) {
    if (!turned_overlay_painted())
        return;
    namespace overlay = renderer_live_overlay;
    const overlay::Kind kind =
        run.layer == oa::present::TextWorldLayer::shadow    ? overlay::Kind::shadow
        : run.layer == oa::present::TextWorldLayer::outline ? overlay::Kind::outline
                                                            : overlay::Kind::letter;
    auto& held = live_renderer_->overlay;
    held.operations.push_back(
        {run.x, run.y, run.width, 1, kind, run.color, run.coverage, held.lines}
    );
}

bool Runtime::turned_card_picture(renderer::Surface& world) {
    if (!turned_overlay_painted())
        return false;
    auto& live = *live_renderer_;
    std::string error;
    const bool read = live.turned([&](auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        return Parts::read_picture(parts.gpu, live.rgba, error) == Parts::Result::success;
    });
    if (!read) {
        std::cerr << "3D view: " << error << '\n';
        return false;
    }
    const uint32_t width = match_world_cpu_.width;
    const uint32_t height = match_world_cpu_.height;
    if (live.rgba.size() != std::size_t{width} * height * 4)
        return false;
    world.width = width;
    world.height = height;
    world.rgb.resize(std::size_t{width} * height * 3);
    for (std::size_t pixel = 0; pixel < world.rgb.size() / 3; ++pixel)
        std::copy_n(live.rgba.data() + pixel * 4, 3, world.rgb.data() + pixel * 3);
    return true;
}

bool Runtime::turned_picture(renderer::Surface& world) {
    if (!turned_card_picture(world))
        return false;
    if (match_world_cpu_.rgb.size() != world.rgb.size())
        return false;
    auto& live = *live_renderer_;
    const bool palette = match_palette_ != oa::PaletteBytes{};
    renderer_live_overlay::compose(
        world.rgb,
        world.width,
        world.height,
        match_world_cpu_.rgb,
        live.overlay.key,
        live.overlay.operations,
        palette ? std::span<const uint8_t>(match_palette_) : std::span<const uint8_t>{}
    );
    return true;
}

void Runtime::take_turned_picture() {
    if (!turned_overlay_painted())
        return;
    renderer::Surface world;
    const bool read = turned_picture(world);
    live_renderer_->overlay.painted = false;
    if (read) {
        match_world_cpu_.rgb = std::move(world.rgb);
        return;
    }
    // A picture that cannot be read back leaves the frame's battlefield as
    // the painters left it, the key where they painted nothing.
}

bool Runtime::send_turned_overlay(std::string& error) {
    auto& live = *live_renderer_;
    auto& held = live.overlay;
    const uint32_t width = match_world_cpu_.width;
    const uint32_t height = match_world_cpu_.height;
    held.words.resize(std::size_t{width} * height * 4);
    held.bands.assign(platform::job_pool::bands_of_rows(height, xrgb_band_rows), 0);
    convert_rgb24_keyed_overlay_argb(
        match_world_cpu_.rgb.data(),
        held.key,
        width,
        height,
        held.words.data(),
        std::size_t{width} * 4,
        nullptr,
        held.bands,
        draw_pool_.get()
    );
    renderer_live_overlay::pack(held.operations, width, height, held.packed);
    const bool palette = match_palette_ != oa::PaletteBytes{};
    return live.turned([&](auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        const typename Parts::Overlay painted{
            held.words,
            held.bands,
            xrgb_band_rows,
            &held.packed,
            palette ? std::span<const uint8_t>(match_palette_) : std::span<const uint8_t>{},
            gamma_identity_ ? nullptr : &gamma_table_
        };
        return Parts::compose_overlay(parts.gpu, painted, error) == Parts::Result::success;
    });
}

SDL_Texture* Runtime::compose_turned_overlay() {
    if (!turned_overlay_painted() || sdl_.renderer == nullptr)
        return nullptr;
    auto& live = *live_renderer_;
    using bench_timers::Span;
    using bench_timers::Stage;
    const Span timed(Stage::card_overlay);
    const uint32_t width = match_world_cpu_.width;
    const uint32_t height = match_world_cpu_.height;
    std::string error;
    SDL_GPUTexture* composed = send_turned_overlay(error) ? live.turned([](auto& parts) {
        return std::remove_cvref_t<decltype(parts)>::composed(parts.gpu);
    })
                                                          : nullptr;
#if SDL_VERSION_ATLEAST(3, 4, 0)
    if (composed != nullptr && (turned_world_tex_ == nullptr || turned_world_source_ != composed ||
                                turned_world_tex_->w != static_cast<int>(width) ||
                                turned_world_tex_->h != static_cast<int>(height))) {
        if (turned_world_tex_ != nullptr)
            SDL_DestroyTexture(turned_world_tex_);
        turned_world_source_ = nullptr;
        // The card's own texture, drawn by the window's renderer on the
        // device it was made on: RGBA8, opaque, one texel a pixel.
        const SDL_PropertiesID properties = SDL_CreateProperties();
        SDL_SetNumberProperty(
            properties, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32
        );
        SDL_SetNumberProperty(
            properties, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC
        );
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, width);
        SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, height);
        SDL_SetPointerProperty(properties, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, composed);
        turned_world_tex_ = SDL_CreateTextureWithProperties(sdl_.renderer, properties);
        SDL_DestroyProperties(properties);
        if (turned_world_tex_ != nullptr &&
            (!SDL_SetTextureBlendMode(turned_world_tex_, SDL_BLENDMODE_NONE) ||
             !SDL_SetTextureScaleMode(turned_world_tex_, SDL_SCALEMODE_NEAREST))) {
            SDL_DestroyTexture(turned_world_tex_);
            turned_world_tex_ = nullptr;
        }
        if (turned_world_tex_ == nullptr)
            error = std::string("the window cannot draw the card's picture: ") + SDL_GetError();
        else
            turned_world_source_ = composed;
    }
#else
    composed = nullptr;
    error = "the window draws the card's pictures with SDL 3.4 or later";
#endif
    if (composed != nullptr && turned_world_tex_ != nullptr)
        return turned_world_tex_;
    std::cout << graphics_log_prefix << "the 3D view's pictures are read back: " << error << '\n'
              << std::flush;
    // The frame is presented as the processor's, read back, and so is
    // every frame after it: the window goes back to the walked renderer.
    card_presentation_refused_ = true;
    take_turned_picture();
    return nullptr;
}

std::string Runtime::draw_turned_frame_both_ways() {
    // What a frame counts as it draws, which the frame's +stats show, and
    // the resource readout's easing are counted afresh for the second
    // drawing.
    const auto counted = frame_draws_;
    const auto eases = readout_eases_;
    render_match_surface();
    if (!live_renderer_active() || live_renderer_failed() || !live_renderer_->scene_built)
        return {};
    const renderer::Surface expected = match_world_cpu_;
    frame_draws_ = counted;
    readout_eases_ = eases;
    turned_overlay_checked_ = true;
    try {
        render_match_surface();
    } catch (...) {
        turned_overlay_checked_ = false;
        throw;
    }
    turned_overlay_checked_ = false;
    auto& live = *live_renderer_;
    // What the window shows of the frame: the card's picture with the
    // overlay, or, where a painter took the picture back, the battlefield
    // layer; each through the display gamma.
    std::vector<uint8_t> shown;
    const bool on_card = live.overlay.painted;
    std::string error;
    const auto read_composed = [&] {
        return live.turned([&](auto& parts) {
            using Parts = std::remove_cvref_t<decltype(parts)>;
            return Parts::read_composed(parts.gpu, shown, error) == Parts::Result::success;
        });
    };
    if (on_card && (!send_turned_overlay(error) || !read_composed())) {
        live.overlay.painted = false;
        match_world_cpu_ = expected;
        return "the card did not add the overlay: " + error;
    }
    const auto shade = [&](uint8_t level) { return gamma_identity_ ? level : gamma_table_[level]; };
    const std::size_t pixels = std::size_t{expected.width} * expected.height;
    std::size_t differing = 0;
    std::size_t first = 0;
    if ((on_card && shown.size() != pixels * 4) ||
        (!on_card && match_world_cpu_.rgb.size() != expected.rgb.size()))
        differing = pixels;
    else
        for (std::size_t pixel = 0; pixel < pixels; ++pixel)
            for (std::size_t channel = 0; channel < 3; ++channel) {
                const uint8_t want = shade(expected.rgb[pixel * 3 + channel]);
                const uint8_t got = on_card ? shown[pixel * 4 + channel]
                                            : shade(match_world_cpu_.rgb[pixel * 3 + channel]);
                if (want != got) {
                    if (differing == 0)
                        first = pixel;
                    ++differing;
                    break;
                }
            }
    live.overlay.painted = false;
    match_world_cpu_ = expected;
    if (differing == 0)
        return {};
    return std::to_string(differing) + " of " + std::to_string(pixels) +
           " pixels differ, the first at " + std::to_string(first % expected.width) + "," +
           std::to_string(first / expected.width) +
           (on_card ? " on the card" : " in the picture taken back");
}

bool Runtime::live_renderer_active() const noexcept {
    // A director's turned frame on the graphics card asks for the turn
    // itself, whatever Allow Full 3D Mode says. Only a renderer with a
    // turned view draws one; a headless check draws it off screen whatever
    // the tier.
    return (!engine_settings_ || engine_settings_->current.allow_full_3d ||
            director_draws_on_card()) &&
           (engine_picture_supports(
                active_renderer(), oa::present::renderer::Setting::turned_view
            ) ||
            options_.headless_check) &&
           live_renderer_ &&
           (live_renderer_->camera.yaw_degrees != 0 || live_renderer_->camera.pitch_degrees != 0);
}

bool Runtime::photo_card_keeps_depth() const noexcept {
    return live_renderer_active() && live_renderer_ &&
           live_renderer_->turned([](const auto& parts) {
               return std::remove_cvref_t<decltype(parts)>::draws_lights(parts.gpu);
           });
}

std::string Runtime::photo_turn_reason() {
    // Outside photo mode the panel is not up, so there is no reason to give.
    if (!photo_mode())
        return {};
    const bool match_ready = screen_ == Screen::match && match_ && selected_tnt_;
    const bool full_or_headless = full_presentation() || options_.headless_check;
    if (!match_ready || !full_or_headless)
        return std::string(oa::data::languages::interface_text("Needs Full acceleration"));
    if (!engine_settings().allow_full_3d)
        return std::string(oa::data::languages::interface_text("Needs Allow full 3D mode"));
    // Opening the device is what tells a software renderer from Metal or Vulkan.
    // The setting is already on, so a machine with no device is not that line.
    auto& live = ensure_live_renderer();
    if (live.turned([](auto& parts) {
            return std::remove_cvref_t<decltype(parts)>::device(parts.gpu);
        }) == nullptr)
        return std::string(oa::data::languages::interface_text("Not available here"));
    return {};
}

bool Runtime::photo_turn(float yaw_delta_degrees) {
    // A held picture is not turned. Its camera comes back when it is let go.
    if (!photo_mode() || photo_camera_locked() || !photo_turn_reason().empty())
        return false;
    auto& live = *live_renderer_;
    // A fresh camera and reset() are locked. A drag reads the setting at its
    // start; a turn and a tilt do the same before they move.
    renderer_live_camera::set_unlocked(live.camera, engine_settings().unlocked_camera);
    const bool was_turned = live_renderer_active();
    renderer_live_camera::orbit(live.camera, yaw_delta_degrees, 0.0F);
    live.dragging = false;
    live.drag_button = 0;
    live.failed = false;
    if (!was_turned && live_renderer_active())
        pull_place_for_turned_view();
    else if (was_turned && !live_renderer_active())
        restore_classic_place_after_turn();
    return true;
}

bool Runtime::photo_tilt(float pitch_delta_degrees) {
    if (!photo_mode() || photo_camera_locked() || !photo_turn_reason().empty())
        return false;
    auto& live = *live_renderer_;
    renderer_live_camera::set_unlocked(live.camera, engine_settings().unlocked_camera);
    const bool was_turned = live_renderer_active();
    renderer_live_camera::orbit(live.camera, 0.0F, pitch_delta_degrees);
    live.dragging = false;
    live.drag_button = 0;
    live.failed = false;
    if (!was_turned && live_renderer_active())
        pull_place_for_turned_view();
    else if (was_turned && !live_renderer_active())
        restore_classic_place_after_turn();
    return true;
}

bool Runtime::aim_live_view_at_match(bool quiet_ground, std::size_t& terrain_vertices) {
    ensure_live_renderer();
    auto& live = *live_renderer_;
    live.aimed_kept = true;
    live.aimed_view = live.view;
    live.aimed_projection = live.projection;
    live.aimed_pivot = live.pivot_held;
    live.turned([&](auto& parts) {
        terrain_vertices = parts.scene.terrain_vertex_count;
        if (quiet_ground)
            parts.scene.terrain_vertex_count = 0;
    });
    const auto place = match_view_place();
    const float zoom = match_zoom() <= 0.0F ? 1.0F : match_zoom();
    const float width = static_cast<float>(match_layout_.battlefield_width());
    const float height = static_cast<float>(match_layout_.battlefield_height());
    live.view = {
        static_cast<float>(place[0]) + width / (2.0F * zoom),
        0.0F,
        static_cast<float>(place[1]) + height / (2.0F * zoom),
        width * 0.5F,
        height * 0.5F,
        zoom
    };
    return renderer_live_camera::projection(live.camera, live.view, live.projection);
}

void Runtime::restore_live_ground(std::size_t terrain_vertices) {
    if (live_renderer_ == nullptr)
        return;
    auto& live = *live_renderer_;
    live.turned([terrain_vertices](auto& parts) {
        parts.scene.terrain_vertex_count = terrain_vertices;
    });
    if (!live.aimed_kept)
        return;
    live.view = live.aimed_view;
    live.projection = live.aimed_projection;
    live.pivot_held = live.aimed_pivot;
    live.aimed_kept = false;
}

void Runtime::pull_place_for_turned_view() {
    // A held picture keeps the place it was copied from. The director's
    // shot stays where it was aimed. The classic view is not pulled: its
    // place and its remembered centre are what a turn back shows.
    if (director_mode() || photo_camera_locked() || !live_renderer_active())
        return;
    auto& live = *live_renderer_;
    const auto place = match_view_place();
    const auto limited = view_within_limits(place[0], place[1]);
    if (!limited)
        return;
    const bool outside =
        !same_view_place(place[0], (*limited)[0]) || !same_view_place(place[1], (*limited)[1]);
    if (live.classic_kept) {
        const bool still_pulled =
            same_view_place(place[0], live.pulled_x) && same_view_place(place[1], live.pulled_z);
        if (still_pulled)
            return;
        if (!outside) {
            // The turned view has moved. Turning back keeps this place.
            live.classic_kept = false;
            return;
        }
        // Outside again, somewhere other than where the turn pulled it.
        // That place is the classic one to come back to.
        if (!same_view_place(place[0], live.classic_x) ||
            !same_view_place(place[1], live.classic_z)) {
            live.classic_x = place[0];
            live.classic_z = place[1];
            live.classic_hold = view_hold_;
        }
    } else if (!outside) {
        return;
    } else {
        live.classic_kept = true;
        live.classic_x = place[0];
        live.classic_z = place[1];
        live.classic_hold = view_hold_;
    }
    live.pulled_x = (*limited)[0];
    live.pulled_z = (*limited)[1];
    place_match_view(live.pulled_x, live.pulled_z);
}

void Runtime::restore_classic_place_after_turn() {
    // The director's shot and a held picture keep the place they have.
    if (director_mode() || photo_camera_locked() || live_renderer_ == nullptr ||
        !live_renderer_->classic_kept)
        return;
    auto& live = *live_renderer_;
    const auto place = match_view_place();
    const bool still_pulled =
        same_view_place(place[0], live.pulled_x) && same_view_place(place[1], live.pulled_z);
    live.classic_kept = false;
    if (!still_pulled)
        return;
    place_match_view(live.classic_x, live.classic_z);
    view_hold_ = live.classic_hold;
}

bool Runtime::turn_live_camera(float yaw_degrees, float pitch_degrees) {
    // A held picture is not turned.
    if (photo_camera_locked())
        return false;
    ensure_live_renderer();
    auto& live = *live_renderer_;
    const bool was_turned = live_renderer_active();
    live.camera.yaw_degrees = yaw_degrees;
    live.camera.pitch_degrees = pitch_degrees;
    // Held within the unlocked range by the camera's own limits, so that
    // the projection takes the angles as they are.
    renderer_live_camera::set_unlocked(live.camera, true);
    live.dragging = false;
    live.drag_button = 0;
    live.pivot_held = false;
    live.failed = false;
    live.unavailable = false;
    const bool turned = live.camera.yaw_degrees != 0 || live.camera.pitch_degrees != 0;
    // A turn from a classic place past this zoom's limits pulls the view in
    // before the frame is asked for. Turning the other way puts that place
    // back when the view has not moved.
    if (!was_turned && turned)
        pull_place_for_turned_view();
    else if (was_turned && !turned)
        restore_classic_place_after_turn();
    return turned;
}

void Runtime::restore_live_camera(float yaw_degrees, float pitch_degrees, bool unlocked) noexcept {
    if (live_renderer_ == nullptr)
        return;
    const bool was_turned = live_renderer_active();
    auto& live = *live_renderer_;
    live.camera.yaw_degrees = yaw_degrees;
    live.camera.pitch_degrees = pitch_degrees;
    renderer_live_camera::set_unlocked(live.camera, unlocked);
    if (was_turned && !live_renderer_active())
        restore_classic_place_after_turn();
}

bool Runtime::live_renderer_unlocked() const noexcept {
    return live_renderer_ && live_renderer_->camera.unlocked;
}

std::array<float, 2> Runtime::live_camera_angles() const noexcept {
    if (!live_renderer_)
        return {};
    return {live_renderer_->camera.yaw_degrees, live_renderer_->camera.pitch_degrees};
}

bool Runtime::live_renderer_failed() const noexcept {
    return live_renderer_ && live_renderer_->failed;
}

Runtime::TurnedFrameSampling Runtime::turned_frame_sampling() const noexcept {
    TurnedFrameSampling sampling;
    if (live_renderer_ == nullptr)
        return sampling;
    live_renderer_->turned([&sampling](const auto& parts) {
        sampling.supersample = parts.gpu.actual_supersample;
        sampling.multisample = parts.gpu.actual_multisample;
        sampling.device_multisamples =
            std::remove_cvref_t<decltype(parts)>::device_multisamples(parts.gpu);
    });
    return sampling;
}

bool Runtime::live_renderer_unavailable() const noexcept {
    return live_renderer_ && live_renderer_->unavailable;
}

SDL_GPUDevice* Runtime::turned_view_device() const noexcept {
    return live_renderer_ ? live_renderer_->turned([](const auto& parts) {
        return std::remove_cvref_t<decltype(parts)>::opened_device(parts.gpu);
    })
                          : nullptr;
}

std::size_t Runtime::live_renderer_vertex_count() const noexcept {
    return live_renderer_ ? live_renderer_->turned([](const auto& parts) {
        return parts.scene.vertices.size();
    })
                          : 0;
}

std::size_t Runtime::live_renderer_emissive_vertex_count() const noexcept {
    if (!live_renderer_)
        return 0;
    return live_renderer_->turned([](const auto& parts) {
        return static_cast<std::size_t>(std::count_if(
            parts.scene.vertices.begin(), parts.scene.vertices.end(), [](const auto& vertex) {
                return vertex.emission_r > 0 || vertex.emission_g > 0 || vertex.emission_b > 0;
            }
        ));
    });
}

std::size_t Runtime::live_renderer_card_model_count() const noexcept {
    if (!live_renderer_)
        return 0;
    return live_renderer_->turned([](const auto& parts) {
        const auto& cards = parts.scene.cards;
        return cards.units.size() - std::min(cards.units.size(), cards.markers.size());
    });
}

RootPrefixActivationCounts
Runtime::live_root_prefix_activation_counts(uint64_t source_frame) const noexcept {
    if (!live_renderer_active() || live_renderer_->failed || !live_renderer_->scene_built ||
        source_frame == 0 || source_frame != live_renderer_->root_prefix_source_frame)
        return {};
    return live_renderer_->turned([](const auto& parts) {
        return RootPrefixActivationCounts{
            static_cast<uint64_t>(parts.scene.cards.root_prefix_poses.size()),
            parts.gpu.root_prefix_counts.instances,
            parts.gpu.root_prefix_counts.surface_indices
        };
    });
}

std::size_t Runtime::live_renderer_marker_count() const noexcept {
    return live_renderer_ ? live_renderer_->turned([](const auto& parts) {
        return parts.scene.cards.markers.size();
    })
                          : 0;
}

bool Runtime::live_markers_on_card() const noexcept {
    return live_models_on_card() && live_renderer_->turned([](const auto& parts) {
        return std::remove_cvref_t<decltype(parts)>::draws_markers(parts.gpu);
    });
}

void Runtime::set_live_markers_on_card(bool allowed) noexcept {
    if (live_renderer_)
        live_renderer_->turned([allowed](auto& parts) { parts.gpu.markers_allowed = allowed; });
}

void Runtime::fail_live_markers_once() noexcept {
    if (options_.check_live_renderer && live_renderer_)
        live_renderer_->marker_failure_once = true;
}

bool Runtime::live_models_on_card() const noexcept {
    return live_renderer_ && live_renderer_->turned([](const auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        return Parts::draws_models(parts.gpu) && Parts::draws_lights(parts.gpu);
    });
}

bool Runtime::live_geometry_shadow_type(const oa::present::model::ModelRef& model) const noexcept {
    return live_models_on_card() && model.instance != nullptr && model.prepared != nullptr &&
           live_renderer_->turned([&model](const auto& parts) {
               return std::remove_cvref_t<decltype(parts)>::cached_card_type(
                   parts.scene.card_types, *model.instance, *model.prepared
               );
           });
}

void Runtime::use_turned_module(bool on_card) {
    // A change lets the live renderer go, the other module's device with it,
    // so the next turned frame makes the chosen module afresh.
    set_live_renderer_legacy(!on_card);
}

SDL_GPUDevice* Runtime::open_turned_view_device() {
    // Full 3D's own parts: the self-check runs only while Full 3D places the
    // turned view.
    return renderer_live_gpu::device(ensure_live_renderer().full.gpu);
}

void Runtime::set_live_models_on_card(bool allowed) noexcept {
    if (!live_renderer_) {
        live_renderer_.reset(new LiveRenderer{});
        if (live_renderer_legacy_)
            live_renderer_->legacy = std::make_unique<TurnedParts<LegacyTurned>>();
    }
    live_renderer_->turned([allowed](auto& parts) { parts.gpu.models_allowed = allowed; });
}

std::size_t Runtime::live_renderer_nano_particle_count() const noexcept {
    return live_renderer_ ? live_renderer_->turned([](const auto& parts) {
        return parts.scene.nano_particle_count;
    })
                          : 0;
}

void Runtime::apply_live_camera_settings(bool allowed, bool unlocked) {
    if (!live_renderer_)
        return;
    if (!allowed) {
        reset_live_renderer();
        return;
    }
    renderer_live_camera::set_unlocked(live_renderer_->camera, unlocked);
}

void Runtime::reset_live_renderer() {
    if (live_renderer_) {
        const bool was_turned = live_renderer_active();
        renderer_live_camera::reset(live_renderer_->camera);
        if (was_turned)
            restore_classic_place_after_turn();
        live_renderer_->dragging = false;
        live_renderer_->pivot_held = false;
        live_renderer_->drag_button = 0;
        live_renderer_->failed = false;
        live_renderer_->unavailable = false;
    }
}

bool Runtime::answer_live_view_key(std::string_view action) {
    if (action != "camera.classic-view" && action != "camera.unlocked")
        return false;
    // Where no rotated view can be drawn, Alt and its keys stay the game's.
    if ((live_renderer_ &&
         live_renderer_->turned([](const auto& parts) { return parts.gpu.device_unavailable; })) ||
        !engine_settings().allow_full_3d || screen_ != Screen::match || !match_ || !selected_tnt_)
        return false;
    if (!full_presentation() && !options_.headless_check)
        return false;
    // A marker's text takes the letters, and a panel or the question owns the
    // keys.
    if (match_question_open() || chat_composing_ || whiteboard_input_.editing || match_paused_)
        return false;
    // A held picture keeps the view it was copied from. The key is taken.
    if (photo_camera_locked())
        return true;
    ensure_live_renderer();
    if (action == "camera.classic-view") {
        reset_live_renderer();
        return true;
    }
    auto& live = *live_renderer_;
    live.failed = false;
    live.unavailable = false;
    const auto before = engine_settings();
    auto chosen = before;
    chosen.unlocked_camera = !chosen.unlocked_camera;
    apply_engine_settings(chosen);
    if (const auto error = save_engine_settings(before, chosen, false))
        status_ = *error;
    return true;
}

bool Runtime::live_renderer_take_event(SDL_Event& event) {
    // Where no rotated view can be drawn, Alt and its clicks and keys stay
    // the game's: below Full hardware acceleration, which never draws it,
    // and once SDL has made no device for it, for the rest of the run.
    if ((live_renderer_ &&
         live_renderer_->turned([](const auto& parts) { return parts.gpu.device_unavailable; })) ||
        !engine_settings().allow_full_3d || screen_ != Screen::match || !match_ || !selected_tnt_)
        return false;
    if (!full_presentation() && !options_.headless_check) {
        // A camera drag begun on Full ends where Full does.
        if (live_renderer_) {
            live_renderer_->dragging = false;
            live_renderer_->drag_button = 0;
        }
        return false;
    }
    ensure_live_renderer();
    auto& live = *live_renderer_;
    if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
        live.dragging = false;
        live.drag_button = 0;
        return false;
    }
    if (match_question_open() || chat_composing_ || whiteboard_input_.editing || match_paused_) {
        // A panel or text entry ends the gesture, including when its button
        // is released while that panel owns the pointer. A marker's text
        // takes Alt+R and Alt+U as the letters they type.
        live.dragging = false;
        live.drag_button = 0;
        return false;
    }
    if (event.type == SDL_EVENT_KEY_DOWN) {
        const auto actions = match_action_events();
        for (const oa::ui::key_bindings::ActionEvent& action : actions) {
            if (action.phase != oa::ui::key_bindings::Phase::pressed)
                continue;
            if (action.action != "camera.classic-view" && action.action != "camera.unlocked")
                continue;
            return handle_match_action(action);
        }
    }
    SDL_Event converted = event;
    const bool pointer =
        event.type == SDL_EVENT_MOUSE_BUTTON_DOWN || event.type == SDL_EVENT_MOUSE_BUTTON_UP ||
        event.type == SDL_EVENT_MOUSE_MOTION || event.type == SDL_EVENT_MOUSE_WHEEL;
    if (pointer && sdl_.renderer && !convert_event_to_frame(sdl_.renderer, converted))
        return false;
    const float x = !pointer                                   ? 0.0F
                    : converted.type == SDL_EVENT_MOUSE_MOTION ? converted.motion.x
                    : converted.type == SDL_EVENT_MOUSE_WHEEL  ? converted.wheel.mouse_x
                                                               : converted.button.x;
    const float y = !pointer                                   ? 0.0F
                    : converted.type == SDL_EVENT_MOUSE_MOTION ? converted.motion.y
                    : converted.type == SDL_EVENT_MOUSE_WHEEL  ? converted.wheel.mouse_y
                                                               : converted.button.y;
    const bool battlefield = pointer && x >= match_layout_.left && y >= match_layout_.top &&
                             x < match_layout_.left + match_layout_.battlefield_width() &&
                             y < match_layout_.top + match_layout_.battlefield_height();
    if (event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == live.drag_button &&
        live.drag_button != 0) {
        live.dragging = false;
        live.drag_button = 0;
        update_pointer(x, y);
        return true;
    }
    // While an order or a building is armed, Alt on the select button is the
    // click snap's override: that click places it unsnapped. The pan button
    // still orbits or pans.
    const bool order_armed = match_command_ != MatchCommand::none || pending_build_type_ != 0;
    ensure_key_bindings(false);
    if (event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && battlefield) {
        const uint8_t button = event.button.button;
        const PointerCameraDrag drag = pointer_camera_drag(button, pointer_modifier_bits());
        const bool blocked = order_armed && button == match_select_button();
        if (drag != PointerCameraDrag::none && !blocked) {
            // A held picture is not panned or turned by the pointer.
            if (photo_camera_locked())
                return true;
            // An explicit camera gesture retries after a failed frame.
            live.failed = false;
            live.unavailable = false;
            renderer_live_camera::set_unlocked(live.camera, engine_settings().unlocked_camera);
            live.dragging = true;
            live.drag_button = button;
            live.orbiting = drag == PointerCameraDrag::orbit;
            match_drag_.reset();
            update_pointer(x, y);
            return true;
        }
    }
    if (event.type == SDL_EVENT_MOUSE_MOTION && live.dragging) {
        if (photo_camera_locked()) {
            live.dragging = false;
            live.drag_button = 0;
            update_pointer(x, y);
            return true;
        }
        // Camera gestures consume the event before normal pointer handling.
        // Keep the custom cursor at the physical pointer throughout the drag.
        update_pointer(x, y);
        // Invert 3D camera rotation and Invert 3D camera pan turn the drag
        // round; the pointer itself still moves as the mouse does.
        const auto& chosen = engine_settings();
        const camera_inversion::Inversion inversion{
            .pan = chosen.invert_3d_camera_pan,
            .rotation = chosen.invert_3d_camera_rotation,
            .zoom = chosen.invert_mouse_zoom,
        };
        if (live.orbiting) {
            const auto turn = camera_inversion::orbit_drag(
                {converted.motion.xrel * orbit_degrees_per_pixel,
                 converted.motion.yrel * orbit_degrees_per_pixel},
                inversion
            );
            const bool was_turned = live_renderer_active();
            renderer_live_camera::orbit(live.camera, turn.x, turn.y);
            // The first movement that turns the view pulls a classic place
            // past this zoom's limits in, so the frame is drawn. Back at
            // the classic angles, that place returns when nothing moved it.
            if (!was_turned && live_renderer_active())
                pull_place_for_turned_view();
            else if (was_turned && !live_renderer_active())
                restore_classic_place_after_turn();
        } else {
            const auto ground = camera_inversion::pan_drag(
                {converted.motion.xrel, converted.motion.yrel}, inversion
            );
            float dx{}, dz{};
            if (renderer_live_camera::pan_delta(live.projection, ground.x, ground.y, dx, dz)) {
                const auto place = match_view_place();
                double pan_x = place[0] - static_cast<double>(dx);
                double pan_z = place[1] - static_cast<double>(dz);
                // While the view is turned, the limits of this zoom, with
                // nothing remembered past them. While it is classic, the
                // remembered centre, as a classic scroll keeps it.
                const std::array<double, 2> held = held_turned_place(pan_x, pan_z);
                pan_x = held[0];
                pan_z = held[1];
                place_match_view(pan_x, pan_z);
                // The next pan widens from this place, which is on the map.
                const auto placed = match_view_place();
                remember_placed_view(placed[0], placed[1]);
            }
        }
        return true;
    }
    if (!live_renderer_active())
        return false;
    if (event.type != SDL_EVENT_MOUSE_WHEEL || !battlefield)
        return false;
    // Build rotation and spacing keep their modified-wheel gestures.
    if (handle_build_tool_key(event))
        return true;
    // A turn the bindings give another action is that action's.
    if (take_wheel_actions())
        return true;
    // A held picture keeps its zoom. The wheel is taken.
    if (photo_camera_locked())
        return true;
    // The open megamap hides the turned view, which keeps its zoom, as it
    // does with Mouse wheel zoom off.
    if (!engine_settings().wheel_zoom || live.failed || megamap_shown())
        return true;
    const float turned_raw =
        event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
    const float turned = pointer_zoom_amount(turned_raw);
    if (!std::isfinite(turned) || turned == 0)
        return true;
    const auto anchor = live_ground_hit(x, y);
    constexpr float fixed_scale = 65536;
    const float anchor_height =
        anchor ? static_cast<float>((*anchor)[1]) / fixed_scale : live.view.focus_y;
    auto view = live.view;
    const float zoom = wheel_zoom_target(turned);
    if (!renderer_live_camera::zoom_about(
            live.camera, view, zoom, x - match_layout_.left, y - match_layout_.top, anchor_height
        ))
        return true;
    stop_match_tracking();
    match_zoom_ = match_zoom_target_ = zoom;
    zoom_focus_ = {false, x, y};
    const float half_width = match_layout_.battlefield_width() / (2 * zoom);
    const float half_height = match_layout_.battlefield_height() / (2 * zoom);
    // The place stays within the limits of this zoom. A zoom in pulls a
    // centre the wider view left past them back inside, which is a frame
    // the card can draw, and the next pan widens from that held place.
    const float lifted = view.focus_z - view.focus_y * height_lift;
    const std::array<double, 2> held = held_turned_place(
        static_cast<double>(view.focus_x - half_width), static_cast<double>(lifted - half_height)
    );
    place_match_view(held[0], held[1]);
    const auto placed = match_view_place();
    remember_placed_view(placed[0], placed[1]);
    live.view = view;
    if (renderer_live_camera::projection(live.camera, live.view, live.projection))
        rebuild_live_picking();
    return true;
}

bool Runtime::prepare_preplanning_visibility_frame(preplanning_visibility::FrameView& frame) {
    if (photo_mode() || !match_ || !selected_tnt_ || !live_renderer_ ||
        live_renderer_->match != match_.get() || live_renderer_->failed ||
        !live_renderer_active() || !live_models_on_card() || !match_models_ ||
        match_models_->match != match_.get() || match_models_->presentation.draw == 0)
        return false;
    const auto width = match_layout_.battlefield_width();
    const auto height = match_layout_.battlefield_height();
    const auto& map = *selected_tnt_;
    if (width <= 0 || height <= 0 || map.attribute_width == 0 || map.attribute_height == 0 ||
        map.attributes.size() <
            static_cast<std::size_t>(map.attribute_width) * map.attribute_height)
        return false;
    const auto& live = *live_renderer_;
    const auto prepared = renderer_live_frame::prepare(
        map,
        live.camera,
        match_view_place(),
        match_zoom(),
        static_cast<float>(width),
        static_cast<float>(height),
        true,
        live.pivot_held,
        live.view.focus_y
    );
    if (!prepared.projected)
        return false;
    frame = visibility_frame(
        prepared,
        static_cast<uint32_t>(width),
        static_cast<uint32_t>(height),
        match_models_->presentation.draw
    );
    return true;
}

bool Runtime::render_live_match_surface() {
    // The overlay the last frame painted goes with it.
    if (live_renderer_)
        live_renderer_->overlay.painted = false;
    const bool omitted = match_models_ && match_models_->match == match_.get() &&
                         match_models_->preplanning_visibility.omitted_count != 0;
    const auto retry_classic = [this] {
        if (live_renderer_) {
            live_renderer_->failed = true;
            renderer_live_camera::reset(live_renderer_->camera);
            live_renderer_->dragging = false;
            live_renderer_->drag_button = 0;
            live_renderer_->pivot_held = false;
            restore_classic_place_after_turn();
        }
        std::cerr << "3D view: the planned view changed; the frame is drawn classically\n";
        return false;
    };
    // Below Full presentation the view never turns in the window, so
    // Software and Hardware 2D draw as with the 3D camera off and open no
    // graphics device for it, putting back the classic place a turn left
    // when the renderer changed; a check or a director turns it off screen
    // whatever the tier.
    const bool turns = full_presentation() || options_.headless_check || director_ != nullptr;
    if (!turns)
        restore_classic_place_after_turn();
    if ((!engine_settings().allow_full_3d && !director_draws_on_card()) || !turns || !match_ ||
        !selected_tnt_)
        return omitted ? retry_classic() : true;
    ensure_live_renderer();
    auto& live = *live_renderer_;
    if (live.match != match_.get()) {
        live.turned([](auto& parts) {
            parts.scene = {};
            parts.parked_scene.reset();
        });
        live.initial_ground_queries_attempted = false;
        if (options_.check_live_renderer && ground_query_observations.watching)
            ++ground_query_observations.scenes;
        live.drawn = {};
        live.pivot_held = false;
        live.match = match_.get();
        live.failed = false;
        live.unavailable = false;
        live.classic_kept = false;
    }
    // A turned photo packs from a fresh scene, so one drawn whole and the
    // same one drawn in tiles start from the same ground. The window's
    // scene is put back before its frame is drawn again. The card still
    // holds the photo's atlas, so the restored revision moves on and that
    // frame is sent whole.
    live.turned([&](auto& parts) {
        if (parts.parked_scene.has_value() && !photo_isolate_scene_) {
            parts.scene = std::move(*parts.parked_scene);
            parts.parked_scene.reset();
            parts.scene.texture_revision += 0x100000ULL;
            live.scene_built = true;
        }
        if (photo_isolate_scene_ && !parts.parked_scene.has_value()) {
            parts.parked_scene = std::move(parts.scene);
            parts.scene = {};
            live.scene_built = false;
        }
    });
    const auto& map = *selected_tnt_;
    // A turn from a classic place past this zoom's limits is pulled in
    // before the frame is built, including a turn that did not pass through
    // a drag. Turning back puts that classic place back before a classic
    // frame is taken from it.
    // A turned-view tile keeps the photo's camera. Pulling it in for the
    // tile's smaller picture would show a different part of the map.
    if (live_renderer_active() && !live.failed && !photo_tile_frame_)
        pull_place_for_turned_view();
    else if (!live_renderer_active())
        restore_classic_place_after_turn();
    const auto place = match_view_place();
    const float zoom = match_zoom();
    // A tile's picture is one piece. The view is the whole photo's, and the
    // projection is shifted onto the tile after the scene is packed.
    const bool tiling = photo_tile_frame_ && photo_capture_live_ && photo_tile_whole_width_ > 0 &&
                        photo_tile_whole_height_ > 0;
    const float width = tiling ? static_cast<float>(photo_tile_whole_width_)
                               : static_cast<float>(match_layout_.battlefield_width());
    const float height = tiling ? static_cast<float>(photo_tile_whole_height_)
                                : static_cast<float>(match_layout_.battlefield_height());
    const bool turned = live_renderer_active();
    const auto prepared = renderer_live_frame::prepare(
        map, live.camera, place, zoom, width, height, turned, live.pivot_held, live.view.focus_y
    );
    live.pivot_held = turned;
    live.view = prepared.view;
    if (!prepared.projected)
        return omitted ? retry_classic() : true;
    live.projection = prepared.projection;
    if (omitted) {
        const auto& planned = match_models_->preplanning_visibility.view;
        const auto current = visibility_frame(
            prepared,
            match_world_cpu_.width,
            match_world_cpu_.height,
            match_models_->presentation.draw
        );
        if (!turned || live.failed || !live_models_on_card() || !planned || *planned != current)
            return retry_classic();
    }
    // A classic frame is the last camera drawn until a turned one draws.
    if (!live_renderer_active())
        live.drawn = {true, live.camera, live.view, place, zoom, view_hold_};
    using bench_timers::Span;
    using bench_timers::Stage;
    const Span live_total(Stage::live_total);
    // The picture the last frame drew, read back, which a frame left on the
    // card leaves on the card: a frame that needs more room than the
    // renderer has shows it again.
    const auto last_picture_read = [&] {
        std::string unread;
        const bool read = live.turned([&](auto& parts) {
            using Parts = std::remove_cvref_t<decltype(parts)>;
            return Parts::read_picture(parts.gpu, live.rgba, unread) == Parts::Result::success;
        });
        if (!read)
            live.rgba.clear();
        return live.rgba.size() == match_world_cpu_.rgb.size() / 3 * 4;
    };
    if (live_renderer_active() && !live.failed) {
        // The module chosen builds the frame's scene and draws it: what
        // this returns, the frame returns at once.
        const auto returned = live.turned([&](auto& parts) -> std::optional<bool> {
            using Parts = std::remove_cvref_t<decltype(parts)>;
            auto& models = match_models();
            const auto terrain_colours = picture_colours(oa::present::PictureUse::terrain);
            const oa::PaletteBytes palette = palette_bytes(terrain_colours);
            typename Parts::Inputs inputs{};
            inputs.map = &map;
            inputs.palette = &palette;
            inputs.gray_table = terrain_colours.gray;
            inputs.draws = &models.draws;
            inputs.graphics_flags = models.renderer.graphics_flags;
            inputs.moving_pieces_once_built = models.renderer.moving_pieces_once_built;
            inputs.shade_table = picture_colours(oa::present::PictureUse::unit).shade;
            inputs.light = render_profile().model.light;
            inputs.light_scale = render_profile().model.light_scale;
            inputs.sea_level = map.sea_level;
            inputs.detail_scale = zoom;
            // The sliders' strengths, which a lava sea leaves at none.
            const auto levels = water_levels();
            inputs.water = {
                levels.ripples,
                levels.coast,
                levels.shimmer,
                levels.reflections,
                float(map.sea_level),
                float(match_->simulation().tick % 108000U) / 30.0F,
                std::clamp((zoom - 0.25F) / 0.25F, 0.0F, 1.0F)
            };
            inputs.water.wind = water_wind();
            inputs.water.fine_detail = renderer_water_surface::fine_detail(zoom);
            inputs.water_surface = water_surface();
            inputs.water_disturbances = water_disturbances();
            inputs.nanolathe_lighting = engine_settings().nanolathe_lighting > 0;
            inputs.nanolathe_intensity = engine_settings().nanolathe_lighting / 100.0F;
            inputs.tick = match_->simulation().tick;
            inputs.translucent_units = match_->state().game.debug_overlay != 0;
            inputs.new_unit_shadows = engine_settings().new_unit_shadows;
            // A recording draws each frame at the plan's detail.
            inputs.tiles_hold_while_moving = director_ == nullptr;
            const auto drawing = frame_presentation(frame_draws_.units_as_dots);
            inputs.ground_holds_contained_views = drawing.ground_holds;
            inputs.ground_index_before_passes = drawing.ground_index_before_passes;
            inputs.pool = draw_pool_.get();
            // The card draws the models it can from their types' models where
            // it adds the lights too: the processor's lights find their
            // surfaces among the frame's own triangles.
            inputs.models_on_card = live_models_on_card();
            // A headless frame has no device, so the card would pack no unit.
            // The face check still packs the commander's face. The sun-shadow
            // check still packs the posed bodies it samples. The device draw
            // is unchanged and, with no device, falls back.
            if constexpr (!Parts::legacy) {
                if (installed_face_check_)
                    inputs.models_on_card = true;
            }
            if (sun_shadow_check_on())
                inputs.models_on_card = true;
            if constexpr (Parts::legacy) {
                // Legacy 3D's shadow index encodings, which 0.9.3 took wherever
                // it took the bodies' detail.
                inputs.shadow_index_templates = drawing.body_detail;
                parts.gpu.shadow_templates_allowed = inputs.shadow_index_templates;
                inputs.shadow_index_procedural = drawing.body_detail;
                parts.gpu.shadow_procedural_allowed = inputs.shadow_index_procedural;
            } else {
                // The card places the vertices of the models it draws where it can.
                inputs.models_placed_on_card =
                    inputs.models_on_card && renderer_live_gpu::draws_placements(parts.gpu);
            }
            inputs.body_lod_enabled = drawing.body_detail;
            inputs.root_prefix_enabled = drawing.root_prefix && inputs.models_on_card;
            // Keep this policy enabled through a resource failure: any image
            // already deferred must force a genuine-pixel replan if its type
            // can no longer cast the frame's shadow on the card.
            inputs.geometry_shadow_metadata = local_geometry_shadow_frame(
                match_->state().game,
                drawing.geometry_shadow_metadata,
                director_ != nullptr || photo_mode()
            );
            inputs.geometry_shadows_in_view = inputs.geometry_shadow_metadata;
            inputs.markers_on_card = drawing.compact_markers;
            inputs.view_direction = {live.projection[8], live.projection[9], live.projection[10]};
            inputs.clip_projection = live.projection;
            if (tiling) {
                inputs.clip_width = static_cast<uint32_t>(photo_tile_whole_width_);
                inputs.clip_height = static_cast<uint32_t>(photo_tile_whole_height_);
            } else {
                inputs.clip_width = match_world_cpu_.width;
                inputs.clip_height = match_world_cpu_.height;
            }
            inputs.unit_marker_pixels = drawing.distance_markers ? unit_marker_pixels : 0.0F;
            for (uint8_t owner = 0; owner < inputs.owner_colors.size(); ++owner) {
                const auto index = oa::ui::hud::player_dot_color(match_->state(), owner);
                std::copy_n(
                    match_palette_.begin() + index * palette_entry_bytes,
                    3,
                    inputs.owner_colors[owner].begin()
                );
            }
            inputs.camera_x = models.renderer.camera_x;
            inputs.camera_y = models.renderer.camera_y;
            std::copy_n(
                models.renderer.team_colors, full::team_colour_players, inputs.team_colors.begin()
            );
            const auto& sight = match_->sight();
            inputs.sight.coverage = match_->player_coverage(match_view_player());
            inputs.sight.player_bits = sight.player_bits;
            inputs.sight.width = sight.width;
            inputs.sight.height = sight.height;
            inputs.sight.shared_bits = allied_mapped_bits();
            inputs.sight.mapped_bits = static_cast<uint16_t>(
                (1U << (sight.viewpoint_player & 0x1fU)) | inputs.sight.shared_bits
            );
            inputs.sight.mapping = match_mapping_on();
            inputs.sight.line_of_sight = match_line_of_sight_on();
            inputs.sight.dithered =
                (match_->state().game.graphics_flags & init::preference_flags::dithered_fog) != 0;
            inputs.left = prepared.crop[0];
            inputs.top = prepared.crop[1];
            inputs.right = prepared.crop[2];
            inputs.bottom = prepared.crop[3];
            Parts::begin_root_prefix_bounds(inputs, parts.scene);
            resolve_root_prefix_fallbacks(models, inputs);
            bind_live_picture_replacements(
                Parts::legacy, user_folder(), played_map_name(), played_mod_graphics_packs()
            );
            // Full 3D draws the units the installed packs' shaders choose;
            // Legacy 3D draws none.
            if constexpr (Parts::legacy)
                unbind_live_unit_shading();
            else
                inputs.unit_shading = bind_live_unit_shading(
                    oa::present::gpu_world::bound_drawing_replacements(),
                    match_->state(),
                    unit_table_.tables.categories,
                    match_->rules_view()
                );
            const bool light_machine =
                engine_settings_ != nullptr && engine_settings_->light_machine;
            const auto picture_caps =
                oa::ui::engine_settings::renderer_info(engine_settings().renderer).can;
            const bool stored_shadows = engine_settings().sun_shadows;
            const bool checking_shadows = sun_shadow_check_on();
            const bool shadows_enabled = oa::present::renderer::sun_shadows_for_frame(
                                             stored_shadows, light_machine, picture_caps
                                         ) ||
                                         (checking_shadows && stored_shadows && !light_machine);
            const auto bound_sun = oa::present::materials::draw_light();
            const int sun_height = static_cast<int>(bound_sun.sun_y) - 128;
            const bool sun_casts = bound_sun.enabled && sun_height > 0 &&
                                   inputs.right > inputs.left && inputs.bottom > inputs.top;
            const bool scene_was_built = live.scene_built;
            const bool reuse_scene =
                (tiling && photo_tile_hold_scene_ && scene_was_built) || turned_overlay_checked_;
            int shadows_before = 0;
            for (const auto& sprite : models.draws.sprites) {
                if (sprite.shadow)
                    ++shadows_before;
            }
            // While this frame publishes a mask, a feature keeps the sun
            // shadow and not its own drawn shadow as well.
            if (shadows_enabled && sun_casts && !reuse_scene) {
                std::erase_if(models.draws.sprites, [](const auto& sprite) {
                    return sprite.shadow;
                });
                models.draws.shadow_level = 0;
            }
            int shadows_after = 0;
            for (const auto& sprite : models.draws.sprites) {
                if (sprite.shadow)
                    ++shadows_after;
            }
            std::string error;
            Span building(Stage::scene_build);
            // A frame a check draws again on the card takes the scene drawn
            // last, unchanged, so that the frames after it are as they would be.
            uint64_t checked_kept_revision{}, checked_ahead_revision{};
            if (options_.check_live_renderer) {
                checked_kept_revision = parts.scene.kept_ground_revision;
                if (parts.scene.ground_ahead.placed)
                    checked_ahead_revision = parts.scene.ground_ahead.revision;
            }
            // A turned-view photo packs the scene once, for the whole photo.
            // Later tiles draw that packing, so the detail does not change
            // where the tiles meet.
            bool built = tiling && photo_tile_hold_scene_ && live.scene_built
                             ? true
                             : (turned_overlay_checked_ ? live.scene_built
                                                        : Parts::build(inputs, parts.scene, error));
            live.scene_built = built;
            // Both pictures take this path. A held scene was darkened when
            // it was built, so a later tile does not darken it again.
            const bool lay_now = oa::present::gpu_world::sun_shadow_on_built_frame(
                built, tiling, photo_tile_hold_scene_, scene_was_built, turned_overlay_checked_
            );
            oa::present::gpu_world::SunShadowLaid laid;
            long long lay_us = 0;
            if (lay_now) {
                std::vector<oa::present::gpu_world::SunCaster> casters;
                std::vector<uint8_t> heights;
                const auto field = sun_shadow_ta_field(
                    parts.scene,
                    &models.draws,
                    inputs.map,
                    inputs.left,
                    inputs.top,
                    inputs.right,
                    inputs.bottom,
                    casters,
                    heights
                );
                const auto started = std::chrono::steady_clock::now();
                laid = oa::present::gpu_world::lay_sun_shadows(
                    parts.scene, field, shadows_enabled && sun_casts
                );
                lay_us = std::chrono::duration_cast<std::chrono::microseconds>(
                             std::chrono::steady_clock::now() - started
                )
                             .count();
            }
            if (checking_shadows && lay_now) {
                sun_shadow_report_frame(
                    Parts::legacy ? "legacy" : "full",
                    static_cast<int>(inputs.clip_width),
                    static_cast<int>(inputs.clip_height),
                    match_layout_.width,
                    match_layout_.height,
                    parts.scene,
                    &models.draws,
                    inputs.map,
                    laid,
                    shadows_before,
                    shadows_after,
                    lay_us
                );
                // The check asked this frame for a mask. Publishing nothing
                // is a failed frame, including where the picture is not on a card.
                if (shadows_enabled && sun_casts && !laid.draw)
                    throw std::runtime_error("sun shadow: the frame published no mask");
            }
            if (built && installed_face_check_) {
                installed_face_atlas_ = parts.scene.texture_rgba;
                installed_face_atlas_width_ = parts.scene.texture_width;
                installed_face_atlas_height_ = parts.scene.texture_height;
                // Legacy 3D keeps no replacement atlas. Full 3D does.
                if constexpr (!Parts::legacy)
                    installed_face_slots_ = parts.scene.installed_faces.size();
            }
            // The windowless native check must reach a real hot kept-ground
            // producer, rather than accepting a compact path only in fixtures.
            // An ahead takeover and a first cut may legitimately use vertices.
            if (options_.check_live_renderer && built && !turned_overlay_checked_ &&
                parts.scene.ground_kept && parts.scene.terrain_vertex_count != 0 &&
                parts.scene.kept_ground_revision != checked_kept_revision &&
                parts.scene.kept_ground_revision != checked_ahead_revision &&
                parts.scene.ground_revision == parts.scene.kept_ground_revision) {
                if (parts.scene.ground_points_revision != parts.scene.ground_revision ||
                    parts.scene.ground_points.size() != parts.scene.terrain_vertex_count)
                    throw std::runtime_error(
                        "live renderer check: fresh kept ground has no coordinates"
                    );
                std::cout << "live renderer check: compact ground "
                          << parts.scene.ground_points.size() << " points, revision "
                          << parts.scene.ground_points_revision << '\n';
            }
            if (tiling) {
                live.projection[3] -= static_cast<float>(photo_tile_shift_x_);
                live.projection[7] -= static_cast<float>(photo_tile_shift_y_);
            }
            building.stop();
            const auto note_scene = [&] {
                bench_timers::note_scene(
                    {static_cast<double>(
                         parts.scene.vertices.size() + parts.scene.cards.markers.size() * 6
                     ),
                     static_cast<double>(parts.scene.terrain_vertex_count),
                     static_cast<double>(parts.scene.model_count),
                     static_cast<double>(parts.scene.sprite_count),
                     static_cast<double>(parts.scene.particle_count),
                     static_cast<double>(parts.scene.nano_particle_count),
                     static_cast<double>(parts.scene.shadow_count),
                     static_cast<double>(inputs.right - inputs.left) / terrain_cell_edge *
                         static_cast<double>(inputs.bottom - inputs.top) / terrain_cell_edge,
                     bench_timers::timers.last.supersample,
                     static_cast<double>(live_renderer_card_model_count())},
                    parts.scene.ground_revision
                );
            };
            note_scene();
            // Picking reads only the frame's triangles, so a frame that draws
            // rebuilds it while the card draws them.
            const auto rebuild_picking = [this] {
                const Span picking(Stage::picking);
                rebuild_live_picking();
            };
            // The kept ground, and the next one's share sent to the card ahead.
            const auto& ground = parts.scene.card_ground;
            // The lights and heat over the frame, found before the card draws it
            // so that it adds them; a card that cannot leaves them to the
            // processor, which adds them to the picture read back.
            Span lighting(Stage::effects);
            const float effect_row = tiling ? static_cast<float>(photo_tile_shift_y_) : 0.0F;
            const auto lights = project_match_effects(
                match_world_cpu_.width, match_world_cpu_.height, 0, 0, 1, 1, true, effect_row
            );
            const typename Parts::Lights card_lights{
                lights,
                match_effect_settings(),
                static_cast<double>(match_->simulation().tick) / 30.0
            };
            lighting.stop();
            // A frame drawn to be presented, in a window that presents through
            // the device the card draws on, stays on the card: the painters
            // paint the overlay canvas and the card adds it as the window
            // presents the frame. Any other frame is read back. A photo's own
            // frame is read back too, so the picture can be saved.
            parts.gpu.keep_on_card =
                !photo_capture_live_ &&
                ((presenting_frame_ && match_use_layers_ && director_ == nullptr &&
                  !options_.headless_check && render_run_ && render_run_->host != nullptr &&
                  render_run_->host->presenting_on_card() &&
                  sdl_.renderer == render_run_->host->renderer()) ||
                 turned_overlay_checked_);
            // A look needs the picture in memory. A frozen frame whose camera
            // and look are unchanged keeps the card's picture and presents the
            // filtered copy. A held picture is that copy, not a new read-back.
            if (photo_look_active() && !photo_picture_held() &&
                (photo_look_preview_due() || !photo_look_cpu_valid_))
                parts.gpu.keep_on_card = false;
            // The ground under the middle of the window, remembered for the
            // depth pass. A photo drawn larger than the window keeps this point:
            // its own picture was not what the frame before projected.
            if (photo_mode() && photo_ != nullptr && !photo_capture_live_ && !photo_tile_frame_ &&
                live.projected_width == match_layout_.width &&
                live.projected_height == match_layout_.height) {
                const float centre_x = static_cast<float>(match_layout_.left) +
                                       static_cast<float>(match_layout_.width) * 0.5F;
                const float centre_y = static_cast<float>(match_layout_.top) +
                                       static_cast<float>(match_layout_.height) * 0.5F;
                if (const auto ground_hit = live_ground_hit(centre_x, centre_y)) {
                    constexpr float fixed_scale = 65536.0F;
                    live.focus_x = static_cast<float>((*ground_hit)[0]) / fixed_scale;
                    live.focus_height = static_cast<float>((*ground_hit)[1]) / fixed_scale;
                    live.focus_z = static_cast<float>((*ground_hit)[2]) / fixed_scale;
                    live.focus_held = true;
                }
            }
            typename Parts::DepthCue depth_cue{};
            const typename Parts::DepthCue* depth_ptr = nullptr;
            int drawn_blur = 0;
            int drawn_haze = 0;
            // Play, and a director's frames, pass no cue. A photo asks only
            // while its depth of field or its haze is on.
            if (photo_mode() && photo_ != nullptr) {
                namespace photo = oa::present::photo;
                const int dof = std::clamp(photo_->look_depth_of_field, 0, 32);
                const int haze_amount = std::clamp(photo_->look_haze, 0, 100);
                // A photo is drawn at its size times smooth edges' step, and
                // reduced by the step after, so the blur in the drawn picture
                // grows by both: the saved photo then matches the preview.
                const int times = photo_capture_live_ ? std::clamp(photo_->size_factor, 1, 4) *
                                                            std::clamp(photo_->smooth_factor, 1, 4)
                                                      : 1;
                const int blur_px = photo::photo_tilt_radius(dof, times);
                const bool want_dof = blur_px > 0 && live.focus_held;
                const bool want_haze = haze_amount > 0;
                if (want_dof || want_haze) {
                    const auto& rows = live.projection;
                    const float gradient =
                        std::sqrt(rows[8] * rows[8] + rows[9] * rows[9] + rows[10] * rows[10]);
                    const float step = std::max(gradient, 1.0e-4F);
                    const float focus = rows[8] * live.focus_x + rows[9] * live.focus_height +
                                        rows[10] * live.focus_z + rows[11];
                    depth_cue.focus = focus;
                    depth_cue.range = want_dof ? 48.0F * step : 0.0F;
                    depth_cue.max_blur = want_dof ? static_cast<float>(blur_px) : 0.0F;
                    depth_cue.blur_scale = depth_cue.max_blur / std::max(400.0F * step, 1.0e-4F);
                    depth_cue.haze = static_cast<float>(haze_amount) / 100.0F;
                    const photo::HazeField air{};
                    depth_cue.haze_red = static_cast<float>(air.red) / 255.0F;
                    depth_cue.haze_green = static_cast<float>(air.green) / 255.0F;
                    depth_cue.haze_blue = static_cast<float>(air.blue) / 255.0F;
                    depth_cue.near_depth = live.focus_held ? focus : 0.0F;
                    depth_cue.depth_span = std::max(800.0F * step, 1.0e-3F);
                    depth_ptr = &depth_cue;
                    if (want_dof)
                        drawn_blur = blur_px;
                    if (want_haze)
                        drawn_haze = haze_amount;
                }
            }
            // The lights were placed in the tile. The card draws the whole
            // photo's pixels and clips them to the tile, so a vertex rounds
            // where it does in the photo drawn whole. Putting the shift back
            // leaves that projection for the card.
            if (tiling) {
                live.projection[3] += static_cast<float>(photo_tile_shift_x_);
                live.projection[7] += static_cast<float>(photo_tile_shift_y_);
                parts.gpu.tile_origin_x = static_cast<uint32_t>(photo_tile_shift_x_);
                parts.gpu.tile_origin_y = static_cast<uint32_t>(photo_tile_shift_y_);
                parts.gpu.tile_span_x = static_cast<uint32_t>(photo_tile_whole_width_);
                parts.gpu.tile_span_y = static_cast<uint32_t>(photo_tile_whole_height_);
            }
            parts.gpu.viewport_limit = photo_check_viewport_limit_ > 0
                                           ? static_cast<uint32_t>(photo_check_viewport_limit_)
                                           : 0U;
            const auto draw = [&] {
                if (live.marker_failure_once && inputs.markers_on_card) {
                    live.marker_failure_once = false;
                    parts.gpu.markers_allowed = false;
                    error = "the native check rejected optional marker resources";
                    return Parts::Result::failed;
                }
                const auto model_draws =
                    Parts::card_draws(parts.scene.card_types, parts.scene.cards);
                const Span drawing(Stage::gpu_total);
                if (!built)
                    return Parts::Result::failed;
                // The turned view enters the live picture. Legacy 3D and Full 3D
                // share that slot; the module that is up is the one registered.
                TurnedFrame<Parts> frame;
                frame.vertices = parts.scene.vertices;
                frame.texture_rgba = parts.scene.texture_rgba;
                frame.texture_width = parts.scene.texture_width;
                frame.texture_height = parts.scene.texture_height;
                frame.atlas_revision = parts.scene.texture_revision;
                frame.output_width = static_cast<uint32_t>(match_world_cpu_.width);
                frame.output_height = static_cast<uint32_t>(match_world_cpu_.height);
                frame.projection = &live.projection;
                frame.output_rgba = &live.rgba;
                frame.error = &error;
                frame.requested_supersample =
                    tiling && photo_tile_supersample_ > 0
                        ? photo_tile_supersample_
                        : static_cast<uint32_t>(engine_settings().anti_aliasing);
                frame.atlas_update = &parts.scene.atlas_update;
                frame.water = &inputs.water;
                frame.ground = &ground;
                frame.while_drawing = rebuild_picking;
                frame.lights = &card_lights;
                frame.models = &model_draws;
                frame.depth = depth_ptr;
                if constexpr (!Parts::legacy) {
                    parts.gpu.pack_shaded = parts.scene.shaded_ranges;
                    parts.gpu.pack_shading = oa::present::shader_packs::bound_unit_shading();
                }
                typename Parts::Result drawn = Parts::Result::failed;
                frame.result = &drawn;
                oa::present::renderer::Hooks hooks;
                hooks.context = &parts.gpu;
                hooks.create_resources = picture_resources;
                hooks.resize = picture_resize;
                hooks.draw = &draw_turned<Parts>;
                hooks.teardown = picture_teardown;
                const oa::ui::engine_settings::Renderer which =
                    live_renderer_legacy_ ? oa::ui::engine_settings::Renderer::legacy_3d
                                          : oa::ui::engine_settings::Renderer::full_3d;
                bind_engine_path(oa::present::renderer::Path::live, which, hooks);
                // Opening the session brings the classic picture up. A turned
                // frame can be the first picture, before the card or the bands
                // have registered, so an empty classic registration stands in
                // until they do. It claims nothing and draws nothing.
                if (!oa::present::renderer::engine_session().registered(
                        oa::present::renderer::Path::classic
                    ))
                    oa::present::renderer::engine_session().add(
                        oa::present::renderer::Path::classic, oa::present::renderer::Hooks{}
                    );
                const uint32_t width = match_world_cpu_.width > 0 ? frame.output_width : 0U;
                const uint32_t height = match_world_cpu_.height > 0 ? frame.output_height : 0U;
                if (!oa::present::renderer::present(
                        oa::present::renderer::Path::live,
                        oa::present::renderer::View{width, height},
                        &frame
                    ))
                    return Parts::Result::failed;
                return drawn;
            };
            auto result = draw();
            // Optional marker resources can fail independently of the ordinary
            // pipeline. Rebuild the same frame's triangles without another tick.
            if (result != Parts::Result::success && inputs.markers_on_card &&
                !parts.gpu.markers_allowed) {
                inputs.markers_on_card = false;
                {
                    const Span rebuilding(Stage::scene_build);
                    built = Parts::build(inputs, parts.scene, error);
                }
                live.scene_built = built;
                note_scene();
                result = draw();
            }
            if (tiling && result == Parts::Result::success) {
                ++photo_check_tiles_drawn_;
                if (parts.gpu.tile_shifted)
                    ++photo_check_tiles_shifted_;
                photo_check_widest_tile_viewport_ =
                    std::max(photo_check_widest_tile_viewport_, parts.gpu.tile_viewport_side);
            }
            parts.gpu.tile_origin_x = 0;
            parts.gpu.tile_origin_y = 0;
            parts.gpu.tile_span_x = 0;
            parts.gpu.tile_span_y = 0;
            parts.gpu.viewport_limit = 0;
            // A tile is not the window, even when it happens to be the same
            // size. The next frame must not take the tile's focus for the
            // window's.
            if (photo_tile_frame_) {
                live.projected_width = 0;
                live.projected_height = 0;
            } else {
                live.projected_width = match_layout_.width;
                live.projected_height = match_layout_.height;
            }
            if (photo_ != nullptr) {
                if (result == Parts::Result::success && parts.gpu.depth_drawn) {
                    photo_->card_dof_pixels = drawn_blur;
                    photo_->card_haze = drawn_haze;
                } else {
                    photo_->card_dof_pixels = 0;
                    photo_->card_haze = 0;
                }
            }
            if (result == Parts::Result::success) {
                ++turned_module_frames_[Parts::legacy ? 1 : 0];
                live.root_prefix_source_frame = plan_work::source_frame();
                bench_timers::body_counts = parts.scene.body_lod_counts;
                bench_timers::scene_model_work_counts = parts.scene.model_work_counts;
            }
            auto* check = options_.check_live_renderer && ground_query_observations.watching
                              ? &ground_query_observations
                              : nullptr;
            const bool initial_ground_queries = frame_presentation().initial_ground_queries &&
                                                !live.initial_ground_queries_attempted;
            if (result == Parts::Result::success && (initial_ground_queries || check)) {
                const auto& scene = parts.scene;
                const auto count = scene.terrain_vertex_count;
                const bool retained_base = scene.ground_revision == scene.kept_ground_revision &&
                                           scene.ground_vertices.size() == count;
                const bool retained_cut = scene.cut_source == scene.kept_ground_revision &&
                                          scene.cut_revision == scene.ground_revision &&
                                          scene.cut_ground.size() == count;
                const bool retained =
                    scene.frame_palette == nullptr && scene.ground_kept &&
                    scene.kept_ground_revision != 0 && scene.ground_revision != 0 &&
                    (retained_base || retained_cut) && count != 0 && count % 3 == 0 &&
                    count <= Parts::largest_vertex_count && count <= scene.vertices.size() &&
                    scene.card_ground.revision == scene.ground_revision &&
                    scene.card_ground.vertex_count == count;
                if (check != nullptr) {
                    check->retained = retained;
                    check->cache_valid = scene.ground_index_cache.valid;
                    check->index_attempts = scene.ground_index_cache.attempts;
                    check->ground_revision = scene.ground_revision;
                    check->query_revision = scene.ground_index_cache.key.revision;
                    check->terrain_vertices = count;
                }
                if (initial_ground_queries) {
                    if (retained) {
                        // This initial transition owns one attempt, including an
                        // optional allocation failure. Ordinary later invalidation
                        // and recovery remain at the first real effect query.
                        live.initial_ground_queries_attempted = true;
                        const uint64_t before =
                            check != nullptr ? ground_query_frame_digest(parts, live) : 0;
                        if (check != nullptr) {
                            ++check->attempts;
                            check->last_attempt_scene = check->scenes;
                            check->consumed_before_call = live.initial_ground_queries_attempted;
                        }
                        if (check != nullptr && check->fail_next) {
                            // A caller-boundary simulation, not an API invocation
                            // or an actual failed allocation. The CPU Scene suite
                            // separately refuses each real allocation in the API.
                            check->fail_next = false;
                            ++check->simulated_failures;
                        } else {
                            if (check != nullptr)
                                ++check->api_calls;
                            bool queries_prepared{};
                            if constexpr (Parts::legacy)
                                queries_prepared = renderer_legacy_scene::prepare_ground_queries(
                                    parts.scene, inputs.view_direction, inputs.pool
                                );
                            else
                                queries_prepared = renderer_live_scene::prepare_ground_queries(
                                    parts.scene, inputs.pool
                                );
                            if (check != nullptr) {
                                check->successes += queries_prepared;
                                check->failures += !queries_prepared;
                            }
                        }
                        if (check != nullptr) {
                            check->unchanged &= ground_query_frame_digest(parts, live) == before;
                            check->cache_valid = scene.ground_index_cache.valid;
                            check->index_attempts = scene.ground_index_cache.attempts;
                            check->query_revision = scene.ground_index_cache.key.revision;
                        }
                    } else if (check != nullptr) {
                        ++check->waiting_frames;
                    }
                }
            }
            bench_timers::note_supersample(parts.gpu.actual_supersample);
            const auto& last = live.drawn;
            const bool at_last = live.went_back ||
                                 (last.held && last.camera.yaw_degrees == live.camera.yaw_degrees &&
                                  last.camera.pitch_degrees == live.camera.pitch_degrees &&
                                  last.place == place && last.zoom == zoom);
            live.went_back = false;
            if (result == Parts::Result::success && parts.gpu.kept_on_card) {
                live.drawn = {true, live.camera, live.view, place, zoom, view_hold_};
                live.out_of_room = false;
                // The battlefield layer is the overlay canvas, cleared to the key
                // colour; the card holds the picture with its lights.
                auto& overlay = live.overlay;
                overlay.painted = true;
                overlay.key = full_overlay_key();
                overlay.operations.clear();
                overlay.lines = 0;
                fill_rgb24(
                    match_world_cpu_.rgb.data(), match_world_cpu_.rgb.size() / 3, overlay.key
                );
            } else if (result == Parts::Result::success) {
                live.drawn = {true, live.camera, live.view, place, zoom, view_hold_};
                live.out_of_room = false;
                Span copying(Stage::rgb_copy);
                for (std::size_t pixel = 0; pixel < match_world_cpu_.rgb.size() / 3; ++pixel)
                    std::copy_n(
                        live.rgba.data() + pixel * 4, 3, match_world_cpu_.rgb.data() + pixel * 3
                    );
                copying.stop();
                if (!parts.gpu.lights_drawn) {
                    const Span effects(Stage::effects);
                    compose_projected_match_effects(
                        match_world_cpu_.rgb,
                        match_world_cpu_.width,
                        match_world_cpu_.height,
                        match_world_cpu_.width * 3,
                        3,
                        0,
                        0,
                        1,
                        1,
                        true,
                        lights
                    );
                }
            } else if (photo_capture_live_) {
                // A photo that did not draw is refused. The play camera stays
                // where it was, and the live renderer is not marked failed.
                return false;
            } else if (
                !built && parts.scene.out_of_room && last.held && director_ == nullptr &&
                (!at_last || last_picture_read())
            ) {
                // A frame that needs more room than the renderer has is no
                // failure of the card: the view goes back to the last camera
                // drawn, its angle, height, place and zoom, and the frame is
                // drawn again from there, so that a turn or a zoom stops at
                // that limit instead of the view going back to classic.
                if (!live.out_of_room)
                    std::cerr << "3D view: " << error
                              << "; the view stays where it was last drawn\n";
                live.out_of_room = true;
                if (at_last) {
                    // The camera last drawn no longer fits either, as when more
                    // comes into view: its last picture stays, with nothing to
                    // pick in it, and the lights the card added to it.
                    rebuild_live_picking();
                    for (std::size_t pixel = 0; pixel < match_world_cpu_.rgb.size() / 3; ++pixel)
                        std::copy_n(
                            live.rgba.data() + pixel * 4, 3, match_world_cpu_.rgb.data() + pixel * 3
                        );
                    if (!parts.gpu.lights_drawn)
                        compose_match_effects(match_world_cpu_, true);
                } else {
                    const auto back = last;
                    live.camera = back.camera;
                    live.view = back.view;
                    live.pivot_held = true;
                    match_zoom_ = match_zoom_target_ = back.zoom;
                    place_match_view(back.place[0], back.place[1]);
                    view_hold_ = back.view_hold;
                    live.went_back = true;
                    // render_match_surface draws the frame again, from there.
                    return false;
                }
            } else {
                live.failed = true;
                live.unavailable = result == Parts::Result::unavailable;
                // The fallback must also restore classic input, including wheel zoom.
                // A later camera gesture can retry from the new position and scale.
                renderer_live_camera::reset(live.camera);
                live.dragging = false;
                live.drag_button = 0;
                live.pivot_held = false;
                // The turn was not drawn. The classic place comes back with the
                // classic view.
                restore_classic_place_after_turn();
                std::cerr << "3D view: " << error << '\n';
                // This frame left out the classic raster: render_match_surface
                // draws the frame again, once, classically.
                return false;
            }
            return std::nullopt;
        });
        if (returned)
            return *returned;
    }
    if (!live_renderer_active())
        return true;
    // A director's frame without the interface, or photo mode, is the world
    // alone. Photo mode can put the selection boxes and the health bars back.
    const bool bare = match_interface_hidden();
    if (!live.failed) {
        if (!bare) {
            Span overlays(Stage::overlays);
            draw_live_overlays();
            overlays.stop();
            Span selection(Stage::selection);
            draw_live_selection();
            selection.stop();
            const Span unit_overlays(Stage::unit_overlays);
            draw_live_unit_overlays();
        } else if (photo_show_selection() || photo_show_health_bars()) {
            if (photo_show_selection()) {
                Span selection(Stage::selection);
                draw_live_selection(true);
                selection.stop();
            }
            if (photo_show_health_bars()) {
                const Span unit_overlays(Stage::unit_overlays);
                draw_live_health_bars();
            }
        }
        const Span on_screen(Stage::on_screen_units);
        rebuild_on_screen_units();
    }
    return true;
}

bool Runtime::scroll_live_match_view(double screen_dx, double screen_dy) {
    if (photo_camera_locked())
        return false;
    if (!live_renderer_active() || !live_renderer_ || live_renderer_->failed)
        return false;
    auto& live = *live_renderer_;
    if (live.dragging)
        return true;
    float dx{}, dz{};
    if (!renderer_live_camera::pan_delta(
            live.projection, static_cast<float>(screen_dx), static_cast<float>(screen_dy), dx, dz
        ))
        return false;
    stop_match_tracking();
    const auto place = match_view_place();
    double x = place[0] + static_cast<double>(dx);
    double z = place[1] + static_cast<double>(dz);
    // The same limits as a classic scroll, in play and in photo mode.
    const std::array<double, 2> held = held_turned_place(x, z);
    x = held[0];
    z = held[1];
    place_match_view(x, z);
    const auto moved = match_view_place();
    remember_placed_view(moved[0], moved[1]);
    return true;
}

void Runtime::rebuild_live_picking() {
    auto& live = *live_renderer_;
    live.turned([&](auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        // Every vertex through the camera, and each block of triangles' bounds,
        // in bands on the drawing threads, which are idle while the card draws.
        // The kept ground, the same vertices while its revision is, keeps its
        // corners and its whole blocks from the frame before through the same
        // camera.
        const auto& vertices = parts.scene.vertices;
        const std::size_t ground = parts.scene.terrain_vertex_count;
        const bool ground_held = parts.scene.ground_revision != 0 &&
                                 live.picked_ground_revision == parts.scene.ground_revision &&
                                 live.picked_ground_vertices == ground &&
                                 live.picked_projection == live.projection &&
                                 live.projected.size() >= ground;
        live.projected.resize(vertices.size());
        const std::size_t triangles = vertices.size() / 3;
        const std::size_t blocks = (triangles + pick_block_triangles - 1) / pick_block_triangles;
        live.pick_blocks.resize(blocks);
        const std::size_t first_projected = ground_held ? ground / 3 / pick_block_triangles : 0;
        const auto coordinates = Parts::ground_coordinates(
            parts.scene, frame_presentation().compact_picking_coordinates
        );
        oa::platform::job_pool::run_bands(
            draw_pool_.get(),
            static_cast<uint32_t>(
                (blocks - std::min(blocks, first_projected) + pick_band_blocks - 1) /
                pick_band_blocks
            ),
            [&](uint32_t band) {
                const std::size_t first_block =
                    first_projected + std::size_t{band} * pick_band_blocks;
                const std::size_t end_block = std::min(blocks, first_block + pick_band_blocks);
                for (std::size_t block = first_block; block < end_block; ++block) {
                    const std::size_t first = block * pick_block_triangles * 3;
                    const std::size_t end =
                        std::min(triangles * 3, first + pick_block_triangles * 3);
                    live.pick_blocks[block] = Parts::project_block(
                        vertices, coordinates, live.projection, first, end, live.projected
                    );
                }
            }
        );
        live.triangle_units.resize(triangles);
        // Terrain has no unit ranges. Kept terrain therefore keeps its zero IDs.
        const std::size_t first_cleared = ground_held ? std::min(ground / 3, triangles) : 0;
        std::fill(
            live.triangle_units.begin() + static_cast<std::ptrdiff_t>(first_cleared),
            live.triangle_units.end(),
            0
        );
        live.picked_ground_revision = parts.scene.ground_revision;
        live.picked_ground_vertices = ground;
        live.picked_projection = live.projection;
        live.unit_bounds.begin_frame();
        for (const auto& range : parts.scene.unit_ranges) {
            if (range.unit_id == 0 || range.vertex_count == 0 ||
                range.first_vertex + range.vertex_count > live.projected.size() ||
                !match_->unit_shown(match_view_player(), range.unit_id))
                continue;
            auto& bounds = live.unit_bounds.touch(range.unit_id);
            for (std::size_t index = range.first_vertex;
                 index < range.first_vertex + range.vertex_count;
                 ++index) {
                const auto& point = live.projected[index];
                bounds.x1 = std::min(
                    bounds.x1, static_cast<int32_t>(std::floor(point[0])) + match_layout_.left
                );
                bounds.y1 = std::min(
                    bounds.y1, static_cast<int32_t>(std::floor(point[1])) + match_layout_.top
                );
                bounds.x2 = std::max(
                    bounds.x2, static_cast<int32_t>(std::ceil(point[0])) + match_layout_.left
                );
                bounds.y2 = std::max(
                    bounds.y2, static_cast<int32_t>(std::ceil(point[1])) + match_layout_.top
                );
                live.triangle_units[index / 3] = range.unit_id;
            }
        }
        // The models the card draws: each one's bounds over the corners it
        // draws, which the scene worked out through the same camera as these
        // vertices.
        const auto& cards = parts.scene.cards;
        live.card_bounds.assign(cards.units.size(), oa::Rect32{1, 1, 0, 0});
        for (std::size_t at = 0; at < cards.units.size(); ++at) {
            const auto& drawn = cards.units[at];
            if (drawn.index_count == 0)
                continue;
            const oa::Rect32 bounds{
                static_cast<int32_t>(std::floor(drawn.left)) + match_layout_.left,
                static_cast<int32_t>(std::floor(drawn.top)) + match_layout_.top,
                static_cast<int32_t>(std::ceil(drawn.right)) + match_layout_.left,
                static_cast<int32_t>(std::ceil(drawn.bottom)) + match_layout_.top
            };
            live.card_bounds[at] = bounds;
            if (drawn.unit_id == 0 || !match_->unit_shown(match_view_player(), drawn.unit_id))
                continue;
            auto& merged = live.unit_bounds.touch(drawn.unit_id);
            merged.x1 = std::min(merged.x1, bounds.x1);
            merged.y1 = std::min(merged.y1, bounds.y1);
            merged.x2 = std::max(merged.x2, bounds.x2);
            merged.y2 = std::max(merged.y2, bounds.y2);
        }
    });
}

std::optional<oa::Rect32> Runtime::live_unit_bounds(uint16_t id) const {
    if (!live_renderer_ || live_renderer_->failed || !match_ || id == 0 ||
        id >= match_->world().slots.size())
        return std::nullopt;
    const auto found = live_renderer_->unit_bounds.find(id);
    if (found == nullptr)
        return std::nullopt;
    // A previously drawn unit can leave its slot before the next frame. Empty
    // slots have no model bounds and must never enter the visibility query.
    const auto& slot = match_->world().slots[id];
    if (!slot.unit || slot.record.type_index == 0 || !match_->unit_shown(match_view_player(), id))
        return std::nullopt;
    return *found;
}

oa::present::world_renderer::ScreenPoint
Runtime::live_project_world(float x, float height, float z) const {
    if (!live_renderer_)
        return {};
    const auto [column, row] =
        renderer_live_camera::screen_point(live_renderer_->projection, x, height, z);
    return {match_layout_.left + column, match_layout_.top + row};
}

std::optional<oa::sim::ground_orders::Point> Runtime::live_ground_point(float x, float y) const {
    const auto hit = live_ground_hit(x, y);
    if (!hit)
        return std::nullopt;
    // The map pixel the hit lies in, at the height the simulation gives that
    // pixel and never below the sea, as terrain_intersection takes it for a
    // classic pick; the mesh's height between cells and the fraction of the
    // pixel are the drawing's alone.
    const auto whole = [](int32_t fixed) {
        return std::bit_cast<int32_t>(static_cast<uint32_t>(fixed) & 0xffff0000U);
    };
    const int32_t map_x = whole((*hit)[0]);
    const int32_t map_z = whole((*hit)[2]);
    const oa::sim::unit_movement::Terrain terrain(*selected_tnt_);
    const int32_t height = std::max<int32_t>(terrain.sea_level(), terrain.height(map_x, map_z));
    // The pick reaches no further past the map's shown edges than the
    // classic one: the turned view draws the ground there, 3.1c's view never.
    const auto [shown_width, shown_height] = shown_map_size();
    const auto held = oa::sim::gameplay_input::ground_point_on_shown_map(
        terrain,
        {map_x, std::bit_cast<int32_t>(static_cast<uint32_t>(height) << 16U), map_z},
        shown_width,
        shown_height,
        static_cast<int32_t>(selected_tnt_->attribute_width * 16U),
        static_cast<int32_t>(selected_tnt_->attribute_height * 16U)
    );
    return oa::sim::ground_orders::Point{held.x, held.y, held.z};
}

std::optional<oa::sim::ground_orders::Point> Runtime::live_ground_hit(float x, float y) const {
    if (!live_renderer_ || live_renderer_->failed || !battlefield_contains(x, y))
        return std::nullopt;
    const auto& live = *live_renderer_;
    return live.turned([&](const auto& parts) {
        float best_depth = -std::numeric_limits<float>::infinity();
        std::optional<oa::sim::ground_orders::Point> result;
        constexpr float fixed_scale = 65536;
        const float picture_x = x - match_layout_.left;
        const float picture_y = y - match_layout_.top;
        const std::size_t block_vertices = pick_block_triangles * 3;
        for (std::size_t index = 0;
             index + 2 < parts.scene.terrain_vertex_count && index + 2 < live.projected.size();
             index += 3) {
            // A block none of whose triangles can hold the point is passed over.
            if (index % block_vertices == 0 && index / block_vertices < live.pick_blocks.size() &&
                !pick_bounds_hold(live.pick_blocks[index / block_vertices], picture_x, picture_y)) {
                index += block_vertices - 3;
                continue;
            }
            std::array<float, 3> weights{};
            float depth{};
            if (!renderer_live_camera::triangle_hit(
                    {live.projected[index], live.projected[index + 1], live.projected[index + 2]},
                    picture_x,
                    picture_y,
                    weights,
                    depth
                ) ||
                depth <= best_depth)
                continue;
            float world_x{}, height{}, world_z{};
            for (std::size_t corner = 0; corner < weights.size(); ++corner) {
                const auto& vertex = parts.scene.vertices[index + corner];
                world_x += vertex.x * weights[corner];
                height += vertex.height * weights[corner];
                world_z += vertex.z * weights[corner];
            }
            // The drawn coastal relief may extend beyond the last simulation cell.
            if (world_x < 0 || world_z < 0 ||
                world_x >= selected_tnt_->attribute_width * terrain_cell_edge ||
                world_z >= selected_tnt_->attribute_height * terrain_cell_edge)
                continue;
            best_depth = depth;
            result = oa::sim::ground_orders::Point{
                static_cast<int32_t>(world_x * fixed_scale),
                static_cast<int32_t>(height * fixed_scale),
                static_cast<int32_t>(world_z * fixed_scale)
            };
        }
        return result;
    });
}

uint16_t Runtime::live_unit_under(float x, float y) const {
    if (!live_renderer_ || live_renderer_->failed || !battlefield_contains(x, y))
        return 0;
    const auto& live = *live_renderer_;
    return live.turned([&](const auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        uint16_t picked{};
        float best_depth = -std::numeric_limits<float>::infinity();
        const float picture_x = x - match_layout_.left;
        const float picture_y = y - match_layout_.top;
        // The models the card draws whose triangles can hold the pointer are
        // tested where their triangles fall among the frame's, as their
        // vertices would have been.
        const auto& cards = parts.scene.cards;
        std::vector<std::size_t> held;
        for (std::size_t at = 0; at < cards.units.size(); ++at) {
            const auto& drawn = cards.units[at];
            if (drawn.index_count != 0 &&
                ((!drawn.root_prefix && !drawn.bounded) ||
                 pick_bounds_hold(
                     {drawn.left, drawn.top, drawn.right, drawn.bottom}, picture_x, picture_y
                 )))
                held.push_back(at);
        }
        std::size_t next_held = 0;
        const auto& m = live.projection;
        std::vector<uint32_t> listed_corners;
        const auto test_held = [&](std::size_t before) {
            for (; next_held < held.size() && cards.units[held[next_held]].vertex <= before;
                 ++next_held) {
                const auto& drawn = cards.units[held[next_held]];
                // Full 3D draws some in their types' groups, whose corners
                // card_unit_corners finds again; Legacy 3D gives every draw its
                // triangles' index words.
                bool listed = false;
                if constexpr (!Parts::legacy) {
                    listed = drawn.listed;
                    if (listed)
                        renderer_live_scene::card_unit_corners(
                            parts.scene.card_types, cards, drawn, listed_corners
                        );
                }
                const auto indices = listed ? std::span<const uint32_t>(listed_corners)
                                            : std::span<const uint32_t>(cards.indices)
                                                  .subspan(drawn.first_index, drawn.index_count);
                // The card culls the triangles of a listed or root-prefix draw
                // facing away, and the pick takes the rest only inside their bounds.
                const bool culled = listed || drawn.root_prefix;
                for (std::size_t first = 0; first + 2 < indices.size(); first += 3) {
                    std::array<typename Parts::CardCorner, 3> corners{};
                    std::array<std::array<float, 3>, 3> points{};
                    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
                        const auto& made = corners[corner] = Parts::card_corner(
                            parts.scene.card_types, cards, drawn, indices[first + corner]
                        );
                        points[corner] = {
                            m[0] * made.x + m[1] * made.height + m[2] * made.z + m[3],
                            m[4] * made.x + m[5] * made.height + m[6] * made.z + m[7],
                            m[8] * made.x + m[9] * made.height + m[10] * made.z + m[11]
                        };
                    }
                    std::array<float, 3> weights{};
                    float depth{};
                    if (culled) {
                        // The card draws only clockwise triangles.
                        // Picture coordinates run down, so their signed area is positive.
                        const double area = (double(points[1][0]) - points[0][0]) *
                                                (double(points[2][1]) - points[0][1]) -
                                            (double(points[1][1]) - points[0][1]) *
                                                (double(points[2][0]) - points[0][0]);
                        if (!(area > 0))
                            continue;
                    }
                    const bool hit = culled ? renderer_live_camera::triangle_hit_inside_bounds(
                                                  points, picture_x, picture_y, weights, depth
                                              )
                                            : renderer_live_camera::triangle_hit(
                                                  points, picture_x, picture_y, weights, depth
                                              );
                    if (!hit || depth <= best_depth)
                        continue;
                    float u{}, v{}, opacity{};
                    for (std::size_t corner = 0; corner < weights.size(); ++corner) {
                        u += corners[corner].u * weights[corner];
                        v += corners[corner].v * weights[corner];
                        opacity += 1.0F * weights[corner];
                    }
                    const auto column = std::clamp(
                        static_cast<int32_t>(u * parts.scene.texture_width),
                        0,
                        static_cast<int32_t>(parts.scene.texture_width) - 1
                    );
                    const auto row = std::clamp(
                        static_cast<int32_t>(v * parts.scene.texture_height),
                        0,
                        static_cast<int32_t>(parts.scene.texture_height) - 1
                    );
                    const auto alpha_index =
                        (static_cast<std::size_t>(row) * parts.scene.texture_width + column) * 4 +
                        3;
                    const auto id = drawn.unit_id;
                    if (alpha_index >= parts.scene.texture_rgba.size() ||
                        parts.scene.texture_rgba[alpha_index] * (id != 0 ? 1.0F : opacity) < 128)
                        continue;
                    if (id != 0 && !live_unit_bounds(id))
                        continue;
                    best_depth = depth;
                    picked = id;
                }
            }
        };
        const std::size_t block_vertices = pick_block_triangles * 3;
        for (std::size_t index = 0; index + 2 < live.projected.size(); index += 3) {
            if (next_held < held.size())
                test_held(index);
            // A block none of whose triangles can hold the pointer is passed
            // over; the models among its triangles are tested before the next.
            if (index % block_vertices == 0 && index / block_vertices < live.pick_blocks.size() &&
                !pick_bounds_hold(live.pick_blocks[index / block_vertices], picture_x, picture_y)) {
                index += block_vertices - 3;
                continue;
            }
            std::array<float, 3> weights{};
            float depth{};
            if (!renderer_live_camera::triangle_hit(
                    {live.projected[index], live.projected[index + 1], live.projected[index + 2]},
                    picture_x,
                    picture_y,
                    weights,
                    depth
                ) ||
                depth <= best_depth)
                continue;
            float u{}, v{}, opacity{};
            for (std::size_t corner = 0; corner < weights.size(); ++corner) {
                const auto& vertex = parts.scene.vertices[index + corner];
                u += vertex.u * weights[corner];
                v += vertex.v * weights[corner];
                opacity += vertex.opacity * weights[corner];
            }
            const auto column = std::clamp(
                static_cast<int32_t>(u * parts.scene.texture_width),
                0,
                static_cast<int32_t>(parts.scene.texture_width) - 1
            );
            const auto row = std::clamp(
                static_cast<int32_t>(v * parts.scene.texture_height),
                0,
                static_cast<int32_t>(parts.scene.texture_height) - 1
            );
            const auto alpha_index =
                (static_cast<std::size_t>(row) * parts.scene.texture_width + column) * 4 + 3;
            // Smoke and translucent ground overlays do not block gameplay picks;
            // a unit is picked wherever its texels cover, a cloaked one too.
            const auto id = live.triangle_units[index / 3];
            if (alpha_index >= parts.scene.texture_rgba.size() ||
                parts.scene.texture_rgba[alpha_index] * (id != 0 ? 1.0F : opacity) < 128)
                continue;
            if (id != 0 && !live_unit_bounds(id))
                continue;
            best_depth = depth;
            picked = id;
        }
        test_held(std::numeric_limits<std::size_t>::max());
        return picked;
    });
}

std::vector<uint8_t> Runtime::live_terrain_visibility_mask() const {
    std::vector<uint8_t> visibility;
    std::vector<float> depth;
    live_scene_visibility(visibility, depth, true);
    return visibility;
}

float Runtime::live_project_depth(float x, float height, float z) const {
    if (!live_renderer_ || live_renderer_->failed)
        return -std::numeric_limits<float>::infinity();
    const auto& m = live_renderer_->projection;
    return m[8] * x + m[9] * height + m[10] * z + m[11];
}

void Runtime::live_scene_visibility(
    std::vector<uint8_t>& visibility,
    std::vector<float>& depths,
    bool terrain_only,
    std::span<const uint32_t> row_left,
    std::span<const uint32_t> row_right,
    std::span<const uint8_t> requested_pixels
) const {
    // Preserve surface depth and alpha cutouts for lighting and ground overlays.
    visibility.clear();
    depths.clear();
    constexpr uint32_t maximum_dimension = 4096;
    const uint32_t width = match_world_cpu_.width;
    const uint32_t height = match_world_cpu_.height;
    if (!live_renderer_ || live_renderer_->failed || width == 0 || height == 0 ||
        width > maximum_dimension || height > maximum_dimension)
        return;
    if ((!row_left.empty() || !row_right.empty()) &&
        (row_left.size() != height || row_right.size() != height))
        return;
    const bool bounded = !row_left.empty();
    const auto& live = *live_renderer_;
    live.turned([&](const auto& parts) {
        if (parts.scene.texture_width == 0 || parts.scene.texture_height == 0)
            return;
        const std::size_t count = static_cast<std::size_t>(width) * height;
        if (!requested_pixels.empty() && requested_pixels.size() != count)
            return;
        visibility.resize(count);
        depths.assign(count, -std::numeric_limits<float>::infinity());
        // Most scene triangles lie outside the small islands reached by lights.
        // Reject against short row bands before preparing barycentric coefficients.
        constexpr uint32_t rows_per_band = 16;
        const uint32_t band_count = (height + rows_per_band - 1) / rows_per_band;
        auto& lists = live_renderer_->visibility_lists;
        auto& band_left = lists.band_left;
        auto& band_right = lists.band_right;
        uint32_t requested_left = width, requested_right = 0;
        uint32_t requested_top = height, requested_bottom = 0;
        if (bounded) {
            band_left.assign(band_count, width);
            band_right.assign(band_count, 0);
            for (uint32_t y = 0; y < height; ++y) {
                const uint32_t left = std::min(row_left[y], width);
                const uint32_t right = std::min(row_right[y], width);
                if (left >= right)
                    continue;
                const auto band = y / rows_per_band;
                band_left[band] = std::min(band_left[band], left);
                band_right[band] = std::max(band_right[band], right);
                requested_left = std::min(requested_left, left);
                requested_right = std::max(requested_right, right);
                requested_top = std::min(requested_top, y);
                requested_bottom = y + 1;
            }
            if (requested_left >= requested_right)
                return;
        }

        // Each band of rows takes the triangles that reach it in their order and
        // writes its own rows alone, so each pixel takes the triangles in the
        // same order whatever the bands and threads. One thread takes the rows
        // as one band.
        const uint32_t raster_band_rows =
            draw_pool_ && draw_pool_->threads() > 1 ? rows_per_band : height;
        const uint32_t raster_bands = platform::job_pool::bands_of_rows(height, raster_band_rows);

        // Runs of triangles are bounded on the pool, each run into its own list,
        // which the run then sorts by the bands its triangles reach, keeping
        // their order within each band.
        const auto vertex_count = std::min(live.projected.size(), parts.scene.vertices.size());
        constexpr std::size_t triangles_per_run = 4096;
        const std::size_t triangle_count = vertex_count / 3;
        const auto runs =
            static_cast<uint32_t>((triangle_count + triangles_per_run - 1) / triangles_per_run);
        if (lists.found.size() < runs) {
            lists.found.resize(runs);
            lists.by_band.resize(runs);
        }
        const std::size_t starts_per_run = static_cast<std::size_t>(raster_bands) + 1;
        lists.band_starts.resize(runs * starts_per_run);
        platform::job_pool::run_bands(draw_pool_.get(), runs, [&](uint32_t run) {
            auto& found = lists.found[run];
            found.clear();
            const std::size_t run_end =
                std::min(triangle_count, (static_cast<std::size_t>(run) + 1) * triangles_per_run) *
                3;
            for (std::size_t index = static_cast<std::size_t>(run) * triangles_per_run * 3;
                 index < run_end;
                 index += 3) {
                const std::array triangle{
                    live.projected[index], live.projected[index + 1], live.projected[index + 2]
                };
                const float left = std::min({triangle[0][0], triangle[1][0], triangle[2][0]});
                const float right = std::max({triangle[0][0], triangle[1][0], triangle[2][0]});
                const float top = std::min({triangle[0][1], triangle[1][1], triangle[2][1]});
                const float bottom = std::max({triangle[0][1], triangle[1][1], triangle[2][1]});
                if (!std::isfinite(left) || !std::isfinite(right) || !std::isfinite(top) ||
                    !std::isfinite(bottom))
                    continue;
                if (bounded && (right <= requested_left || left >= requested_right ||
                                bottom <= requested_top || top >= requested_bottom))
                    continue;
                const int x0 = static_cast<int>(std::clamp(std::floor(left), 0.0F, float(width)));
                const int x1 = static_cast<int>(std::clamp(std::ceil(right), 0.0F, float(width)));
                const int y0 = static_cast<int>(std::clamp(std::floor(top), 0.0F, float(height)));
                const int y1 = static_cast<int>(std::clamp(std::ceil(bottom), 0.0F, float(height)));
                if (x0 >= x1 || y0 >= y1)
                    continue;
                if (bounded) {
                    bool intersects = false;
                    for (auto band = static_cast<uint32_t>(y0) / rows_per_band;
                         band <= static_cast<uint32_t>(y1 - 1) / rows_per_band;
                         ++band) {
                        if (x1 > static_cast<int>(band_left[band]) &&
                            x0 < static_cast<int>(band_right[band])) {
                            intersects = true;
                            break;
                        }
                    }
                    if (!intersects)
                        continue;
                }
                found.push_back({index, x0, x1, y0, y1});
            }
            // The run's places in each band, counted, then filled in order.
            uint32_t* const starts = lists.band_starts.data() + run * starts_per_run;
            std::fill(starts, starts + starts_per_run, 0U);
            for (const auto& reach : found)
                for (auto band = static_cast<uint32_t>(reach.y0) / raster_band_rows;
                     band <= static_cast<uint32_t>(reach.y1 - 1) / raster_band_rows;
                     ++band)
                    ++starts[band + 1];
            for (uint32_t band = 0; band < raster_bands; ++band)
                starts[band + 1] += starts[band];
            auto& by_band = lists.by_band[run];
            by_band.resize(starts[raster_bands]);
            for (uint32_t place = 0; place < found.size(); ++place)
                for (auto band = static_cast<uint32_t>(found[place].y0) / raster_band_rows;
                     band <= static_cast<uint32_t>(found[place].y1 - 1) / raster_band_rows;
                     ++band)
                    by_band[starts[band]++] = place;
            // Each band's start has moved on to the next band's: move them back.
            std::copy_backward(starts, starts + raster_bands, starts + starts_per_run);
            starts[0] = 0;
        });
        platform::job_pool::run_bands(draw_pool_.get(), raster_bands, [&](uint32_t band) {
            // The band's own copies of what each pixel reads, which the pixels'
            // writes cannot change.
            const auto& vertices = parts.scene.vertices;
            const std::size_t terrain_vertex_count = parts.scene.terrain_vertex_count;
            const uint32_t texture_width = parts.scene.texture_width;
            const uint32_t texture_height = parts.scene.texture_height;
            const uint8_t* const texture = parts.scene.texture_rgba.data();
            const std::size_t texture_size = parts.scene.texture_rgba.size();
            const uint8_t* const requested =
                requested_pixels.empty() ? nullptr : requested_pixels.data();
            float* const pixel_depths = depths.data();
            uint8_t* const pixel_visibility = visibility.data();
            const int band_top = static_cast<int>(band * raster_band_rows);
            const int band_end =
                std::min(static_cast<int>(height), band_top + int(raster_band_rows));
            // The pixels a triangle hits, each weighed before any is drawn, so
            // that no pixel waits for the answer of the one before.
            constexpr int most_hits = 128;
            std::array<uint32_t, most_hits> hit_pixels;
            std::array<renderer_live_camera::PreparedHit, most_hits> hits;
            // A triangle's rows in the band, a few at a time: each row's first
            // column and the column past its last, and one place more for the
            // first column after the last row.
            constexpr int most_spans = 16;
            std::array<int, most_spans + 1> span_rows{}, span_firsts{}, span_ends{};
            constexpr float pixel_centre = 0.5F;
            for (uint32_t run = 0; run < runs; ++run) {
                const uint32_t* const starts = lists.band_starts.data() + run * starts_per_run;
                const uint32_t* const places = lists.by_band[run].data();
                const VisibilityReach* const found = lists.found[run].data();
                for (uint32_t slot = starts[band]; slot < starts[band + 1]; ++slot) {
                    const auto [index, x0, x1, y0, y1] = found[places[slot]];
                    const std::array triangle{
                        live.projected[index], live.projected[index + 1], live.projected[index + 2]
                    };
                    renderer_live_camera::PreparedTriangle preparing;
                    if (!renderer_live_camera::prepare_triangle(triangle, preparing))
                        continue;
                    // A copy of its own, as of the corners' attributes below.
                    const auto prepared = preparing;
                    // A triangle a few columns wide has no row to narrow.
                    const auto narrowing = x1 - x0 > renderer_live_camera::most_columns_left_whole
                                               ? renderer_live_camera::prepare_narrowing(prepared)
                                               : renderer_live_camera::RowNarrowing{};
                    // The corners' texture places, opacities and brightnesses.
                    std::array<float, 3> corner_u{}, corner_v{}, corner_opacity{},
                        corner_brightness{};
                    for (std::size_t corner = 0; corner < corner_u.size(); ++corner) {
                        const auto& vertex = vertices[index + corner];
                        corner_u[corner] = vertex.u;
                        corner_v[corner] = vertex.v;
                        corner_opacity[corner] = vertex.opacity;
                        corner_brightness[corner] = vertex.brightness;
                    }
                    // Unmapped black terrain must not reveal its contours.
                    const bool lit = !terrain_only || index < terrain_vertex_count;
                    // Draws the first pixels hit, in order.
                    const auto draw = [&](int hit_count) {
                        for (int at = 0; at < hit_count; ++at) {
                            const uint32_t pixel = hit_pixels[at];
                            if (requested != nullptr && requested[pixel] == 0)
                                continue;
                            const auto& weights = hits[at].weights;
                            const float depth = hits[at].depth;
                            if (depth <= pixel_depths[pixel])
                                continue;
                            float u{}, v{}, opacity{}, brightness{};
                            for (std::size_t corner = 0; corner < weights.size(); ++corner) {
                                u += corner_u[corner] * weights[corner];
                                v += corner_v[corner] * weights[corner];
                                opacity += corner_opacity[corner] * weights[corner];
                                brightness += corner_brightness[corner] * weights[corner];
                            }
                            constexpr float opaque_alpha = 128;
                            constexpr float full_alpha = 255;
                            if (!std::isfinite(u) || !std::isfinite(v) || !std::isfinite(opacity) ||
                                opacity * full_alpha < opaque_alpha)
                                continue;
                            const auto column = static_cast<uint32_t>(
                                std::clamp(u * texture_width, 0.0F, float(texture_width - 1))
                            );
                            const auto row = static_cast<uint32_t>(
                                std::clamp(v * texture_height, 0.0F, float(texture_height - 1))
                            );
                            const auto alpha =
                                (static_cast<std::size_t>(row) * texture_width + column) * 4 + 3;
                            if (alpha >= texture_size || texture[alpha] * opacity < opaque_alpha)
                                continue;
                            pixel_depths[pixel] = depth;
                            // Known terrain carries the same smooth fog attenuation as its draw.
                            pixel_visibility[pixel] =
                                lit && std::isfinite(brightness)
                                    ? static_cast<uint8_t>(
                                          std::clamp(brightness, 0.0F, 1.0F) * full_alpha
                                      )
                                    : 0;
                        }
                    };
                    int hit_count = 0;
                    int y = std::max(y0, band_top);
                    const int rows_end = std::min(y1, band_end);
                    while (y < rows_end) {
                        // The columns the triangle can cover on its next rows,
                        // rows it cannot cover left out.
                        int spans = 0;
                        int columns = 0;
                        for (const int spans_end = std::min(rows_end, y + most_spans);
                             y < spans_end;
                             ++y) {
                            int left_limit =
                                bounded
                                    ? std::max(x0, static_cast<int>(std::min(row_left[y], width)))
                                    : x0;
                            int right_limit =
                                bounded
                                    ? std::min(x1, static_cast<int>(std::min(row_right[y], width)))
                                    : x1;
                            renderer_live_camera::narrow_row(
                                narrowing, y + pixel_centre, pixel_centre, left_limit, right_limit
                            );
                            const int span_columns = std::max(0, right_limit - left_limit);
                            span_rows[spans] = y;
                            span_firsts[spans] = left_limit;
                            span_ends[spans] = right_limit;
                            columns += span_columns;
                            spans += span_columns > 0 ? 1 : 0;
                        }
                        // Their pixels in one run, row after row: the next row is
                        // taken up by choosing values, not by a loop of its own,
                        // so the weighing does not stall at the end of each row.
                        int span = 0;
                        int x = span_firsts[0];
                        for (int column = 0; column < columns; ++column) {
                            if (hit_count == most_hits) {
                                draw(hit_count);
                                hit_count = 0;
                            }
                            const int row = span_rows[span];
                            hit_pixels[hit_count] =
                                static_cast<uint32_t>(row) * width + static_cast<uint32_t>(x);
                            hits[hit_count] = renderer_live_camera::weigh_prepared(
                                prepared, x + pixel_centre, row + pixel_centre
                            );
                            // Each place is written whether or not the triangle
                            // hits it; only a hit moves on to the next.
                            hit_count += hits[hit_count].hit;
                            ++x;
                            const bool row_done = x == span_ends[span];
                            span += row_done ? 1 : 0;
                            x = row_done ? span_firsts[span] : x;
                        }
                    }
                    if (hit_count > 0)
                        draw(hit_count);
                }
            }
        });
    });
}

void Runtime::draw_live_selection(bool selection_only) {
    // Draw directly into the GPU readback so feedback follows the shown geometry.
    const auto line = [&](int x0, int y0, int x1, int y1, const std::array<uint8_t, 3>& color) {
        const int steps = std::max(std::abs(x1 - x0), std::abs(y1 - y0));
        if (steps > 32768)
            return;
        for (int step = 0; step <= steps; ++step) {
            const float share = steps == 0 ? 0 : static_cast<float>(step) / steps;
            const int x =
                static_cast<int>(std::lround(x0 + (x1 - x0) * share)) - match_layout_.left;
            const int y = static_cast<int>(std::lround(y0 + (y1 - y0) * share)) - match_layout_.top;
            if (x < 0 || y < 0 || x >= static_cast<int>(match_world_cpu_.width) ||
                y >= static_cast<int>(match_world_cpu_.height))
                continue;
            const auto at = (static_cast<std::size_t>(y) * match_world_cpu_.width + x) * 3;
            std::copy(
                color.begin(),
                color.end(),
                match_world_cpu_.rgb.begin() + static_cast<std::ptrdiff_t>(at)
            );
        }
    };
    const auto box = [&](const oa::Rect32& bounds, const std::array<uint8_t, 3>& color) {
        line(bounds.x1, bounds.y1, bounds.x2, bounds.y1, color);
        line(bounds.x2, bounds.y1, bounds.x2, bounds.y2, color);
        line(bounds.x2, bounds.y2, bounds.x1, bounds.y2, color);
        line(bounds.x1, bounds.y2, bounds.x1, bounds.y1, color);
    };
    // Off draws the turned view's own green, red and white. A mode reads the
    // same slots as the classic view: good for a selection and a legal site,
    // mid for a site over the player's own units, bad for a refused site.
    // The unit under the pointer stays white in every mode.
    constexpr std::array<uint8_t, 3> plain_selection{0, 255, 0};
    constexpr std::array<uint8_t, 3> plain_refused{255, 0, 0};
    constexpr std::array<uint8_t, 3> hover_color{255, 255, 255};
    const auto mark_colour = [&](uint8_t slot, const std::array<uint8_t, 3>& today) {
        if (oa::present::colour_vision::active_mode() == oa::present::colour_vision::Mode::off)
            return today;
        ensure_ui_colors();
        if (!ui_colors_ready_)
            return today;
        return palette_rgb(ui_colors_[slot]);
    };
    const std::array<uint8_t, 3> selection_color =
        mark_colour(kBuildSiteClearColor, plain_selection);
    for (const auto id : selected_local_ids())
        if (const auto bounds = live_unit_bounds(id))
            box(*bounds, selection_color);
    // Brain Lab's inspected unit is boxed as a selected one is.
    if (const uint16_t inspected = brain_lab_inspected(); inspected != 0)
        if (const auto bounds = live_unit_bounds(inspected))
            box(*bounds, selection_color);
    // Photo mode draws the selection without the unit overlay, so the
    // markers go here. The ordinary turned view stamps them with that overlay.
    if (selection_only) {
        if (oa::present::colour_vision::shape_cues_active() && match_) {
            const auto stamp_marked = [&](uint16_t id) {
                const auto& slots = match_->world().slots;
                if (id == 0 || id >= slots.size())
                    return;
                const auto& marked = slots[id].record;
                if (marked.owner_index >= OA_PLAYER_COUNT || marked.type_index == 0)
                    return;
                constexpr float fixed_scale = 65536.0F;
                const auto frame = live_project_world(
                    marked.position.x / fixed_scale,
                    marked.position.y / fixed_scale,
                    marked.position.z / fixed_scale
                );
                const auto bounds = live_unit_bounds(id);
                const int mark_x = bounds ? bounds->x1 - match_layout_.left - 13
                                          : frame.x - match_layout_.left - 29;
                const int mark_y =
                    bounds ? bounds->y1 - match_layout_.top - 7 : frame.y - match_layout_.top - 19;
                stamp_shape_marker(
                    mark_x,
                    mark_y,
                    static_cast<int>(marked.owner_index),
                    oa::ui::hud::player_dot_color(match_->state(), marked.owner_index)
                );
            };
            // Health bars stamp the same units when they are drawn.
            if (!photo_show_health_bars()) {
                for (const auto id : selected_local_ids())
                    stamp_marked(id);
                stamp_marked(hovered_match_unit_);
            }
        }
        return;
    }
    if (const auto bounds = live_unit_bounds(hovered_match_unit_))
        box(*bounds, hover_color);
    const bool queue_drag = build_queue_drag_ && build_queue_drag_->moved;
    if (match_command_ == MatchCommand::build || queue_drag) {
        const auto ground = build_cursor_point(match_pointer_x_, match_pointer_y_);
        const auto site =
            !ground ? std::nullopt
            : queue_drag
                ? build_site_for(build_queue_drag_->type, build_queue_drag_->facing, *ground)
                : pending_build_site(*ground);
        if (site) {
            const float x0 = static_cast<float>(site->cell_x * terrain_cell_edge);
            const float z0 = static_cast<float>(site->cell_z * terrain_cell_edge);
            const float x1 = x0 + site->footprint_x * terrain_cell_edge;
            const float z1 = z0 + site->footprint_z * terrain_cell_edge;
            constexpr float fixed_scale = 65536;
            const float height = site->world[1] / fixed_scale;
            const std::array corners{
                live_project_world(x0, height, z0),
                live_project_world(x1, height, z0),
                live_project_world(x1, height, z1),
                live_project_world(x0, height, z1)
            };
            uint8_t site_slot = kBuildSiteClearColor;
            const std::array<uint8_t, 3>* today = &plain_selection;
            if (!site->legal) {
                site_slot = kBuildSiteRefusedColor;
                today = &plain_refused;
            } else if (site->over_own_units && ui_rules().build_tools.enabled) {
                site_slot = kBuildSiteOverOwnUnitsColor;
            }
            const std::array<uint8_t, 3> site_colour = mark_colour(site_slot, *today);
            for (std::size_t edge = 0; edge < corners.size(); ++edge) {
                const auto next = (edge + 1) % corners.size();
                line(
                    corners[edge].x, corners[edge].y, corners[next].x, corners[next].y, site_colour
                );
            }
            // The same cross the classic view draws at the pointer on a refused site.
            // Two diagonals, so it is not the top bar's income mark.
            if (!site->legal && oa::present::colour_vision::shape_cues_active()) {
                const int pointer_x = static_cast<int>(std::lround(match_pointer_x_));
                const int pointer_y = static_cast<int>(std::lround(match_pointer_y_));
                const std::array<uint8_t, 3> cross_edge{0, 0, 0};
                const std::array<uint8_t, 3> refused =
                    mark_colour(kBuildSiteRefusedColor, plain_refused);
                for (int stroke = -1; stroke <= 1; ++stroke) {
                    line(
                        pointer_x - 4,
                        pointer_y - 4 + stroke,
                        pointer_x + 4,
                        pointer_y + 4 + stroke,
                        cross_edge
                    );
                    line(
                        pointer_x - 4 + stroke,
                        pointer_y + 4,
                        pointer_x + 4 + stroke,
                        pointer_y - 4,
                        cross_edge
                    );
                }
                line(pointer_x - 4, pointer_y - 4, pointer_x + 4, pointer_y + 4, refused);
                line(pointer_x - 4, pointer_y + 4, pointer_x + 4, pointer_y - 4, refused);
            }
        }
    }
    if (match_drag_) {
        const auto corners = match_drag_corners(live_viewport(match_camera_x_, match_camera_z_));
        box({corners[0].x, corners[0].y, corners[1].x, corners[1].y}, selection_color);
    }
}

void Runtime::draw_live_health_bars() {
    if (!live_renderer_active() || !match_ || match_world_cpu_.rgb.empty())
        return;
    drawn_health_bars_.clear();
    paint_on(PaintLayer::battlefield);
    const auto& world = match_->state();
    const auto& slots = match_->world().slots;
    const auto size = oa::ui::hud::health_bar_size(match_zoom());
    constexpr float fixed_scale = 65536.0F;
    std::vector<bool> painted(slots.size());
    for (const auto& draw : match_models().draws.models) {
        if (draw.on_map || draw.stand_in >= 0 || draw.model.unit == nullptr)
            continue;
        const auto id = draw.model.unit->id;
        if (id == 0 || id >= slots.size() || painted[id] || !live_unit_bounds(id))
            continue;
        const auto& unit = slots[id].record;
        const auto position = draw.shown_position.value_or(unit.position);
        const auto frame = live_project_world(
            position.x / fixed_scale, position.y / fixed_scale, position.z / fixed_scale
        );
        const int x = frame.x - match_layout_.left;
        const int y = frame.y - match_layout_.top + size.below_unit;
        painted[id] = true;
        if (oa::ui::hud::draws_health_bar(world, unit)) {
            const auto* definition = oa::world_unit_def_of(&world, &unit);
            oa::ui::hud::HealthBar bar{};
            if (definition != nullptr &&
                oa::ui::hud::unit_health_bar(world.game, unit, *definition, x, y, bar, size)) {
                const auto fill = [this](const oa::Rect32& rect, uint8_t color) {
                    fill_hud_rect(
                        rect.x1, rect.y1, rect.x2 - rect.x1 + 1, rect.y2 - rect.y1 + 1, color
                    );
                };
                fill(bar.trough, bar.trough_color);
                fill(bar.fill, bar.fill_color);
                drawn_health_bars_.push_back(bar);
                notch_health_bar(bar);
            }
        }
        if (unit.owner_index < OA_PLAYER_COUNT) {
            const bool marked = (unit.flags & OA_UNIT_FLAG_SELECTED) != 0 ||
                                unit.id == hovered_match_unit_ ||
                                unit.id == world.game.cursor_unit_id;
            if (marked) {
                const auto bounds = live_unit_bounds(id);
                const int mark_x = bounds ? bounds->x1 - match_layout_.left - 13
                                          : frame.x - match_layout_.left - 29;
                const int mark_y =
                    bounds ? bounds->y1 - match_layout_.top - 7 : frame.y - match_layout_.top - 19;
                stamp_shape_marker(
                    mark_x,
                    mark_y,
                    static_cast<int>(unit.owner_index),
                    oa::ui::hud::player_dot_color(world, unit.owner_index)
                );
            }
        }
    }
}

int Runtime::check_sun_shadows() {
    if (user_folder().empty())
        throw std::runtime_error("sun shadow: the run has no player folder");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        throw std::runtime_error("sun shadow: could not initialize windowless video");
    auto chosen = engine_settings();
    chosen.allow_full_3d = true;
    apply_engine_settings(chosen);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    if (match_ == nullptr)
        throw std::runtime_error("sun shadow: the match did not start");
    match_layout_ = lay_out_match(sun_shadow_check_width, sun_shadow_check_height);
    if (match_layout_.width != sun_shadow_check_width)
        throw std::runtime_error("sun shadow: the battlefield is not the check width");
    if (match_layout_.height != sun_shadow_check_height)
        throw std::runtime_error("sun shadow: the battlefield is not the check height");
    std::string map_name;
    if (!oa::formats::graphics_pack::canonical_archive_name(played_map_name(), map_name))
        throw std::runtime_error("sun shadow: the played map has no stored name");
    if (!sun_shadow_write_pack(sun_shadow_pack_folder(user_folder()), map_name))
        throw std::runtime_error("sun shadow: the pack was not written");
    forget_live_picture_replacements();
    spawn_combat_armies(8);
    uint16_t focus = 0;
    int32_t focus_x = 0;
    int32_t focus_z = 0;
    for (std::size_t index = 1; index < match_->world().slots.size(); ++index) {
        const auto& slot = match_->world().slots[index];
        if (slot.unit == nullptr || slot.record.owner_index != match_local_player_)
            continue;
        focus = static_cast<uint16_t>(index);
        focus_x = static_cast<int32_t>(slot.unit->position[0] >> 16);
        focus_z = static_cast<int32_t>(slot.unit->position[2] >> 16);
        break;
    }
    if (focus == 0)
        throw std::runtime_error("sun shadow: the army has no local unit");
    const auto laboratory = oa::sim::unit_spawn::find_type_index(spawn_type_names_, "ARMLAB");
    if (laboratory == 0 || laboratory >= spawn_types_.size() || !selected_tnt_)
        throw std::runtime_error("sun shadow: the game has no laboratory");
    // A legal yard beside the army. Flat ground when the map has a site.
    const auto& yard = spawn_types_[laboratory];
    const int32_t anchor_x = focus_x >> 4;
    const int32_t anchor_z = focus_z >> 4;
    std::optional<std::pair<int32_t, int32_t>> flat_site;
    std::optional<std::pair<int32_t, int32_t>> any_site;
    for (int32_t ring = 2; ring < 48 && !flat_site; ++ring) {
        for (int32_t dz = -ring; dz <= ring && !flat_site; dz += 2) {
            for (int32_t dx = -ring; dx <= ring && !flat_site; dx += 2) {
                if (dx != -ring && dx != ring && dz != -ring && dz != ring)
                    continue;
                const int32_t site_x = anchor_x + dx;
                const int32_t site_z = anchor_z + dz;
                if (!match_->building_site(laboratory, site_x, site_z, 0))
                    continue;
                const int32_t pixel_x = (site_x * 2 + yard.footprint_x) * 8;
                const int32_t pixel_z = (site_z * 2 + yard.footprint_z) * 8;
                if (!any_site)
                    any_site = std::pair{site_x, site_z};
                if (!detail::sloped(&*selected_tnt_, pixel_x, pixel_z))
                    flat_site = std::pair{site_x, site_z};
            }
        }
    }
    const auto site = flat_site ? flat_site : any_site;
    if (!site)
        throw std::runtime_error("sun shadow: the laboratory was not placed");
    const int32_t lab_x = (site->first * 2 + yard.footprint_x) * 8;
    const int32_t lab_z = (site->second * 2 + yard.footprint_z) * 8;
    oa::sim::unit_spawn::Request request;
    request.player = match_local_player_;
    request.type = laboratory;
    request.finished = true;
    request.state = kGroundOccupancyState;
    const auto floor =
        match_->map_height(static_cast<uint32_t>(lab_x) << 16, static_cast<uint32_t>(lab_z) << 16);
    request.position = {
        static_cast<uint32_t>(lab_x) << 16,
        static_cast<uint32_t>(floor) << 16,
        static_cast<uint32_t>(lab_z) << 16
    };
    const oa::sim::unit_spawn::Slot* placed = match_->create(request);
    if (placed == nullptr || placed->unit == nullptr)
        throw std::runtime_error("sun shadow: the laboratory was not placed");
    // The building script shows its pieces over the first ticks.
    for (int step = 0; step < 30; ++step)
        step_match_simulation();
    // A laboratory outside the starting sight is left out of the frame.
    // A world shot draws every unit, which is this check's frame.
    whole_world_drawn_ = true;
    auto draw_turned = [this, focus](oa::ui::engine_settings::Renderer renderer, float zoom) {
        auto settings = engine_settings();
        settings.allow_full_3d = true;
        settings.set_renderer(renderer);
        const bool light_machine = engine_settings_ != nullptr && engine_settings_->light_machine;
        settings.sun_shadows = oa::present::renderer::sun_shadows_default(
            light_machine, oa::ui::engine_settings::renderer_info(renderer).can
        );
        apply_engine_settings(settings);
        forget_live_picture_replacements();
        match_zoom_ = match_zoom_target_ = zoom;
        if (!turn_live_camera(sun_shadow_check_yaw, sun_shadow_check_pitch))
            throw std::runtime_error("sun shadow: the camera did not turn");
        center_camera_on_unit(focus);
        render_match_surface();
    };
    draw_turned(oa::ui::engine_settings::Renderer::full_3d, 1.0F);
    if (turned_view_device() == nullptr || match_world_cpu_.rgb.size() < 3) {
        std::cout << "sun shadow readback: no device\n";
    } else {
        const auto sample = [this]() -> unsigned {
            const auto& frame = match_world_cpu_;
            if (frame.width == 0 || frame.height == 0)
                return 0;
            const std::size_t x = frame.width / 2;
            const std::size_t y = frame.height / 2;
            const std::size_t at = (y * frame.width + x) * 3;
            if (at + 2 >= frame.rgb.size())
                return 0;
            return static_cast<unsigned>(frame.rgb[at]) + frame.rgb[at + 1] + frame.rgb[at + 2];
        };
        unsigned still = sample();
        unsigned moved = still;
        unsigned panned = still;
        for (auto& slot : match_->world().slots) {
            if (slot.unit == nullptr)
                continue;
            const uint32_t before = slot.unit->position[0];
            slot.unit->position[0] = before + (64u << 16);
            render_match_surface();
            moved = sample();
            match_camera_x_ += 256;
            render_match_surface();
            panned = sample();
            slot.unit->position[0] = before;
            break;
        }
        std::cout << "sun shadow readback: moved " << still << ' ' << moved << " pan " << panned
                  << '\n';
    }
    draw_turned(oa::ui::engine_settings::Renderer::legacy_3d, 1.0F);
    match_layout_ = lay_out_match(sun_shadow_timed_width, sun_shadow_timed_height);
    draw_turned(oa::ui::engine_settings::Renderer::full_3d, 1.0F);
    return 0;
}

int Runtime::check_installed_face() {
    installed_face_check_ = true;
    namespace fs = std::filesystem;
    namespace model = oa::present::model;
    if (user_folder().empty())
        throw std::runtime_error("installed face: the run has no player folder");
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        throw std::runtime_error("installed face: could not initialize windowless video");
    auto chosen = engine_settings();
    chosen.allow_full_3d = true;
    apply_engine_settings(chosen);
    load(Screen::main_menu);
    start_benchmark_skirmish();
    if (match_ == nullptr)
        throw std::runtime_error("installed face: the match did not start");
    if (!selected_tnt_)
        throw std::runtime_error("installed face: the match has no map");
    select_local_commander();
    if (selected_match_unit_ == 0)
        throw std::runtime_error("installed face: the match has no commander");
    match_layout_ = lay_out_match(640, 480);
    if (match_layout_.width != 640)
        throw std::runtime_error("installed face: the battlefield is not 640 across");
    if (match_layout_.height != 480)
        throw std::runtime_error("installed face: the battlefield is not 480 down");
    match_zoom_ = match_zoom_target_ = 1.0F;
    center_camera_on_unit(selected_match_unit_);
    if (live_renderer_active())
        throw std::runtime_error("installed face: the match did not start in the classic view");
    render_match_surface();
    if (live_renderer_active())
        throw std::runtime_error("installed face: the classic frame turned the camera");

    std::vector<std::string> face_names;
    if (const MatchModels* models = drawn_match_models()) {
        for (const ModelDraw& draw : models->draws.models) {
            if (draw.stand_in >= 0)
                continue;
            if (draw.model.unit == nullptr)
                continue;
            if (draw.model.unit->id != selected_match_unit_)
                continue;
            if (draw.model.instance == nullptr)
                continue;
            if (draw.model.prepared == nullptr)
                continue;
            const auto& source = draw.model.instance->model();
            const auto& prepared = *draw.model.prepared;
            const std::size_t objects = std::min(source.objects.size(), prepared.objects.size());
            for (std::size_t object = 0; object != objects; ++object) {
                const auto& source_faces = source.objects[object].primitives;
                for (const model::PreparedPrimitive& face : prepared.objects[object].primitives) {
                    if ((face.flags & model::primitive_team) != 0)
                        continue;
                    if (face.frame == nullptr)
                        continue;
                    if (face.frame->encoding != OA_SPRITE_RAW)
                        continue;
                    if (face.frame->data == nullptr)
                        continue;
                    if (face.source_index >= source_faces.size())
                        continue;
                    const std::string& name = source_faces[face.source_index].texture_name;
                    std::string stored;
                    if (!oa::formats::graphics_pack::canonical_archive_name(name, stored))
                        continue;
                    if (stored != name)
                        continue;
                    bool seen = false;
                    for (const std::string& earlier : face_names) {
                        if (earlier == name) {
                            seen = true;
                            break;
                        }
                    }
                    if (!seen)
                        face_names.push_back(name);
                }
            }
        }
    }
    if (face_names.empty())
        throw std::runtime_error("installed face: the commander has no fixed face");
    const std::string& face_name = face_names.front();

    constexpr uint32_t edge = 4;
    const std::size_t face_bytes = static_cast<std::size_t>(edge) * edge * 4;
    const fs::path pack = user_folder() /
                          fs::path(std::string(package_install::oagfx::graphics_folder_name)) /
                          "one-face";

    auto use_renderer = [this](oa::ui::engine_settings::Renderer renderer) {
        auto settings = engine_settings();
        settings.allow_full_3d = true;
        settings.set_renderer(renderer);
        apply_engine_settings(settings);
    };
    auto require_classic = [this] {
        if (live_renderer_active())
            throw std::runtime_error("installed face: the classic frame turned the camera");
    };
    auto same_frame = [](const std::vector<uint8_t>& left, const std::vector<uint8_t>& right) {
        if (left.size() != right.size())
            return false;
        return left == right;
    };
    auto count_texel = [this](uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha) {
        const std::size_t width = installed_face_atlas_width_;
        const std::size_t height = installed_face_atlas_height_;
        const std::size_t bytes = width * height * 4;
        if (installed_face_atlas_.size() < bytes)
            return std::size_t{0};
        std::size_t count = 0;
        for (std::size_t index = 0; index + 3 < bytes; index += 4) {
            if (installed_face_atlas_[index] != red)
                continue;
            if (installed_face_atlas_[index + 1] != green)
                continue;
            if (installed_face_atlas_[index + 2] != blue)
                continue;
            if (installed_face_atlas_[index + 3] != alpha)
                continue;
            ++count;
        }
        return count;
    };
    auto require_unlit_card = [&] {
        const auto bound = oa::present::gpu_world::card_face_picture(face_name, false, 0);
        if (!bound.truecolour)
            throw std::runtime_error("installed face: the running frame did not bind the pack");
        if (bound.width != edge)
            throw std::runtime_error("installed face: the bound picture has the wrong size");
        if (bound.height != edge)
            throw std::runtime_error("installed face: the bound picture has the wrong size");
        if (bound.pixels.size() != face_bytes)
            throw std::runtime_error("installed face: the bound picture has the wrong size");
        for (std::size_t index = 0; index != face_bytes; index += 4) {
            const uint32_t got = uint32_t{bound.pixels[index]} |
                                 (uint32_t{bound.pixels[index + 1]} << 8) |
                                 (uint32_t{bound.pixels[index + 2]} << 16) |
                                 (uint32_t{bound.pixels[index + 3]} << 24);
            if (got != 0xFFB400FFu)
                throw std::runtime_error("installed face: the bound picture is not the pack");
        }
    };
    auto write_rgba = [&](const fs::path& path, uint8_t red, uint8_t green, uint8_t blue) {
        std::ofstream picture(path, std::ios::binary);
        const std::array<char, 4> texel{
            static_cast<char>(red),
            static_cast<char>(green),
            static_cast<char>(blue),
            static_cast<char>(255),
        };
        for (uint32_t texel_index = 0; texel_index != edge * edge; ++texel_index)
            picture.write(texel.data(), static_cast<std::streamsize>(texel.size()));
        if (!picture)
            throw std::runtime_error("installed face: the pack picture was not written");
    };
    auto yaml_quote = [](const std::string& text) {
        std::string quoted = "\"";
        quoted.append(text);
        quoted.push_back('"');
        return quoted;
    };
    std::string sun_map;
    if (!oa::formats::graphics_pack::canonical_archive_name(played_map_name(), sun_map))
        throw std::runtime_error("installed face: the played map has no stored name");
    const uint8_t local_player = match_local_player_;
    const uint8_t other_player = static_cast<uint8_t>(local_player == 0 ? 1 : 0);
    const uint8_t local_dot = oa::ui::hud::player_dot_color(match_->state(), local_player);
    const uint8_t other_dot = oa::ui::hud::player_dot_color(match_->state(), other_player);
    auto palette_channel = [&](uint8_t dot, int channel) {
        const std::size_t at =
            static_cast<std::size_t>(dot) * palette_entry_bytes + static_cast<std::size_t>(channel);
        return match_palette_[at];
    };
    const uint8_t local_red = palette_channel(local_dot, 0);
    const uint8_t local_green = palette_channel(local_dot, 1);
    const uint8_t local_blue = palette_channel(local_dot, 2);
    const uint8_t other_red = palette_channel(other_dot, 0);
    const uint8_t other_green = palette_channel(other_dot, 1);
    const uint8_t other_blue = palette_channel(other_dot, 2);
    if (std::tie(local_red, local_green, local_blue) ==
        std::tie(other_red, other_green, other_blue))
        throw std::runtime_error("installed face: the two teams share a colour");
    auto lit_byte = [](uint8_t channel, int shade) {
        return static_cast<uint8_t>(static_cast<int>(channel) * shade / 255);
    };
    auto lit_blue = [](uint8_t channel, int shade) {
        const int sum = static_cast<int>(channel) * shade / 255 + 100;
        return static_cast<uint8_t>(std::min(sum, 255));
    };
    if (std::tuple<int, int, int>(
            lit_byte(local_red, 255), lit_byte(local_green, 255), lit_blue(local_blue, 255)
        ) == std::tuple<int, int, int>(10, 20, 130))
        throw std::runtime_error("installed face: the team colour is the pack colour");
    // maps: the normal, roughness, emissive and team pictures. sun: a direction.
    // The up sun, with no maps, leaves the face bytes unchanged and still has
    // to take a new atlas place, because the sun is part of the place's key.
    uint8_t emissive_red = 0;
    uint8_t emissive_blue = 100;
    auto write_pack = [&](bool maps,
                          bool sun,
                          uint8_t x = {},
                          uint8_t y = {},
                          uint8_t z = {},
                          bool both_sides = false) {
        fs::create_directories(pack);
        std::ofstream manifest(pack / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: one-face\n"
                    "name: One face\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "assets:\n";
        for (std::size_t index = 0; index != face_names.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 255, 0, 180);
            manifest << "  - original: " << yaml_quote(face_names[index])
                     << "\n"
                        "    file: "
                     << file
                     << "\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n";
        }
        if (maps) {
            write_rgba(pack / "normal.rgba", 255, 128, 128);
            write_rgba(pack / "rough.rgba", 255, 255, 255);
            write_rgba(pack / "emissive.rgba", emissive_red, 0, emissive_blue);
            write_rgba(pack / "team.rgba", 255, 0, 0);
            manifest << "  - original: maps/normal\n"
                        "    file: normal.rgba\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n"
                        "  - original: maps/roughness\n"
                        "    file: rough.rgba\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n"
                        "  - original: maps/emissive\n"
                        "    file: emissive.rgba\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n"
                        "  - original: maps/team\n"
                        "    file: team.rgba\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n"
                        "materials:\n";
            for (const std::string& name : face_names) {
                manifest << "  - original: " << yaml_quote(name)
                         << "\n"
                            "    base-colour: [10, 20, 30, 255]\n"
                            "    normal: maps/normal\n"
                            "    roughness: maps/roughness\n"
                            "    emissive: maps/emissive\n"
                            "    team-colour: maps/team\n"
                            "    roughness-factor: 1\n"
                            "    metallic: 0\n"
                            "    emissive-strength: 1\n";
                if (both_sides)
                    manifest << "    two-sided: true\n";
            }
        }
        if (sun) {
            manifest << "suns:\n"
                        "  - map: "
                     << yaml_quote(sun_map)
                     << "\n"
                        "    direction: ["
                     << static_cast<unsigned>(x) << ", " << static_cast<unsigned>(y) << ", "
                     << static_cast<unsigned>(z) << "]\n";
        }
        if (!manifest)
            throw std::runtime_error("installed face: the pack manifest was not written");
    };

    use_renderer(oa::ui::engine_settings::Renderer::software);
    render_match_surface();
    require_classic();
    const std::vector<uint8_t> software_rgb = match_world_cpu_.rgb;
    use_renderer(oa::ui::engine_settings::Renderer::hardware_2d);
    render_match_surface();
    require_classic();
    const std::vector<uint8_t> hardware_rgb = match_world_cpu_.rgb;

    // A frame with no graphics device is marked failed and the camera is put
    // back, so the next turned frame turns again before it is built. The pack
    // is bound while that frame is built, including when the device is absent.
    auto render_turned = [this] {
        if (!turn_live_camera(20.0F, -53.0F))
            throw std::runtime_error("installed face: the camera did not turn");
        const auto angles = live_camera_angles();
        if (angles[0] != 20.0F)
            throw std::runtime_error("installed face: the camera did not take the yaw");
        if (angles[1] != -53.0F)
            throw std::runtime_error("installed face: the camera did not take the pitch");
        center_camera_on_unit(selected_match_unit_);
        render_match_surface();
    };

    use_renderer(oa::ui::engine_settings::Renderer::full_3d);
    set_live_renderer_legacy(true);
    render_turned();
    const std::vector<uint8_t> legacy_rgb = match_world_cpu_.rgb;
    if (oa::present::gpu_world::card_face_picture(face_name, false, 0).truecolour)
        throw std::runtime_error("installed face: Legacy 3D bound a picture with no pack");

    set_live_renderer_legacy(false);
    render_turned();
    if (oa::present::gpu_world::card_face_picture(face_name, false, 0).truecolour)
        throw std::runtime_error("installed face: Full 3D bound a picture with no pack");

    write_pack(true, false);
    forget_live_picture_replacements();
    render_turned();
    require_unlit_card();
    const std::size_t unlit_slots = installed_face_slots_;
    // The texture is 255, 0, 180. The pack's base colour 10, 20, 30, 255
    // multiplies it, and the sun is off, so the atlas holds 10, 0, 21, 255.
    if (count_texel(10, 0, 21, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: the atlas did not keep the unlit face");
    if (count_texel(
            lit_byte(local_red, 255), lit_byte(local_green, 255), lit_blue(local_blue, 255), 255
        ) != 0)
        throw std::runtime_error("installed face: a pack with no sun lit the face");

    write_pack(false, true, 128, 255, 128);
    forget_live_picture_replacements();
    render_turned();
    require_unlit_card();
    if (installed_face_slots_ == unlit_slots)
        throw std::runtime_error("installed face: a new sun reused the unlit face");

    write_pack(true, true, 255, 128, 128);
    forget_live_picture_replacements();
    const auto shades_before = oa::present::materials::lit_shade_count();
    render_turned();
    require_unlit_card();
    if (count_texel(
            lit_byte(local_red, 255), lit_byte(local_green, 255), lit_blue(local_blue, 255), 255
        ) < face_bytes / 4)
        throw std::runtime_error("installed face: the atlas did not light the face");
    if (oa::present::materials::lit_shade_count() == shades_before)
        throw std::runtime_error("installed face: the frame did not light the face");
    const auto shades_lit = oa::present::materials::lit_shade_count();
    render_turned();
    if (oa::present::materials::lit_shade_count() != shades_lit)
        throw std::runtime_error("installed face: a face the atlas already held was lit again");

    // The sun is on. A two-sided face takes its own place even when the
    // front of it lights the same way.
    const std::size_t one_side_slots = installed_face_slots_;
    write_pack(true, true, 255, 128, 128, true);
    forget_live_picture_replacements();
    render_turned();
    if (installed_face_slots_ <= one_side_slots)
        throw std::runtime_error("installed face: a two-sided face reused the one-sided place");

    // The same sun, with the maps taken off, is a different place.
    write_pack(false, true, 255, 128, 128);
    forget_live_picture_replacements();
    render_turned();
    require_unlit_card();
    if (count_texel(40, 0, 28, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: a changed surface reused the lit face");

    // These two heights light the same texels: the normal has no height, and
    // the squared heights match. Each still takes its own place in the atlas.
    write_pack(true, true, 255, 128, 64);
    forget_live_picture_replacements();
    render_turned();
    require_unlit_card();
    if (count_texel(
            lit_byte(local_red, 232), lit_byte(local_green, 232), lit_blue(local_blue, 232), 255
        ) < face_bytes / 4)
        throw std::runtime_error("installed face: the low sun did not light the face");
    const std::size_t low_sun_slots = installed_face_slots_;
    write_pack(true, true, 255, 128, 192);
    forget_live_picture_replacements();
    render_turned();
    require_unlit_card();
    if (installed_face_slots_ == low_sun_slots)
        throw std::runtime_error("installed face: two suns shared one atlas place");

    set_live_renderer_legacy(true);
    render_turned();
    if (!same_frame(legacy_rgb, match_world_cpu_.rgb))
        throw std::runtime_error("installed face: Legacy 3D changed when a pack was installed");
    if (oa::present::gpu_world::card_face_picture(face_name, false, 0).truecolour)
        throw std::runtime_error("installed face: Legacy 3D kept the replacement");

    std::ignore = turn_live_camera(0.0F, 0.0F);
    set_live_renderer_legacy(false);
    if (live_renderer_active())
        throw std::runtime_error("installed face: the camera did not return to the classic view");
    // The turned frames may have pulled the view. The classic snapshots were
    // taken centered on the commander, so these frames are too.
    center_camera_on_unit(selected_match_unit_);
    use_renderer(oa::ui::engine_settings::Renderer::software);
    render_match_surface();
    require_classic();
    if (!same_frame(software_rgb, match_world_cpu_.rgb))
        throw std::runtime_error("installed face: Software changed when a pack was installed");
    use_renderer(oa::ui::engine_settings::Renderer::hardware_2d);
    render_match_surface();
    require_classic();
    if (!same_frame(hardware_rgb, match_world_cpu_.rgb))
        throw std::runtime_error("installed face: Hardware 2D changed when a pack was installed");

    // The places the commander's unlit faces take in an emptied atlas.
    use_renderer(oa::ui::engine_settings::Renderer::full_3d);
    set_live_renderer_legacy(false);
    write_pack(true, false);
    forget_live_picture_replacements();
    drop_live_team_frames();
    render_turned();
    require_unlit_card();
    const std::size_t one_team_unlit_slots = installed_face_slots_;
    write_pack(true, true, 255, 128, 192);
    forget_live_picture_replacements();
    render_turned();

    const sim::unit_spawn::Slot* commander = nullptr;
    for (const auto& slot : match_->world().slots) {
        if (slot.unit == nullptr)
            continue;
        if (slot.unit_index == selected_match_unit_) {
            commander = &slot;
            break;
        }
    }
    if (commander == nullptr)
        throw std::runtime_error("installed face: the commander is not on the map");
    const auto map_w = static_cast<int32_t>(selected_tnt_->tile_width * 32U);
    const auto commander_x = static_cast<int32_t>(commander->unit->position[0] >> 16);
    const auto commander_z = static_cast<int32_t>(commander->unit->position[2] >> 16);
    int32_t placed_x = commander_x + 96;
    if (placed_x > map_w - 48)
        placed_x = commander_x - 96;
    if (placed_x < 48)
        throw std::runtime_error("installed face: the second team has no room");
    oa::sim::unit_spawn::Request request;
    request.player = other_player;
    request.type = commander->record.type_index;
    request.finished = true;
    request.state = kGroundOccupancyState;
    request.position = {
        static_cast<uint32_t>(placed_x) << 16,
        static_cast<uint32_t>(match_->map_height(
            static_cast<uint32_t>(placed_x) << 16, static_cast<uint32_t>(commander_z) << 16
        )) << 16,
        static_cast<uint32_t>(commander_z) << 16
    };
    auto* placed = match_->create(request);
    if (placed == nullptr)
        throw std::runtime_error("installed face: the second team was not placed");
    if (placed->unit == nullptr)
        throw std::runtime_error("installed face: the second team was not placed");
    placed->unit->object_present = true;
    use_renderer(oa::ui::engine_settings::Renderer::full_3d);
    set_live_renderer_legacy(false);
    const auto shades_one_team = oa::present::materials::lit_shade_count();
    render_turned();
    if (count_texel(
            lit_byte(local_red, 232), lit_byte(local_green, 232), lit_blue(local_blue, 232), 255
        ) < face_bytes / 4)
        throw std::runtime_error("installed face: the first team's face is not lit");
    if (count_texel(
            lit_byte(other_red, 232), lit_byte(other_green, 232), lit_blue(other_blue, 232), 255
        ) < face_bytes / 4)
        throw std::runtime_error("installed face: the second team's face is not lit");
    if (oa::present::materials::lit_shade_count() == shades_one_team)
        throw std::runtime_error("installed face: the second team reused the first team's face");

    // The same sun and a different emissive picture take a new place.
    const auto shades_emissive = oa::present::materials::lit_shade_count();
    emissive_red = 100;
    emissive_blue = 0;
    write_pack(true, true, 255, 128, 192);
    forget_live_picture_replacements();
    render_turned();
    if (oa::present::materials::lit_shade_count() == shades_emissive)
        throw std::runtime_error("installed face: a new emissive map reused the lit face");

    // With no sun, each team's face is the stored picture, so the two teams
    // need no more places than the commander alone did.
    write_pack(true, false);
    forget_live_picture_replacements();
    drop_live_team_frames();
    render_turned();
    require_unlit_card();
    if (installed_face_slots_ != one_team_unlit_slots)
        throw std::runtime_error("installed face: with no sun, a team took a place of its own");

    // Same bytes, two base colours: two atlas places. The file is 255, 0, 180.
    // 10, 20, 30 multiplies it to 10, 0, 21. 40, 50, 60 multiplies it to 40, 0, 42.
    auto write_tint = [&](uint8_t red, uint8_t green, uint8_t blue) {
        fs::create_directories(pack);
        std::ofstream manifest(pack / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: one-face\n"
                    "name: One face\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "assets:\n";
        for (std::size_t index = 0; index != face_names.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".rgba";
            write_rgba(pack / file, 255, 0, 180);
            manifest << "  - original: " << yaml_quote(face_names[index])
                     << "\n"
                        "    file: "
                     << file
                     << "\n"
                        "    role: texture\n"
                        "    format: rgba8\n"
                        "    width: 4\n"
                        "    height: 4\n";
        }
        manifest << "materials:\n";
        for (const std::string& name : face_names) {
            manifest << "  - original: " << yaml_quote(name)
                     << "\n"
                        "    base-colour: ["
                     << static_cast<unsigned>(red) << ", " << static_cast<unsigned>(green) << ", "
                     << static_cast<unsigned>(blue) << ", 255]\n";
        }
        if (!manifest)
            throw std::runtime_error("installed face: the tint pack was not written");
    };
    drop_live_team_frames();
    write_tint(10, 20, 30);
    forget_live_picture_replacements();
    render_turned();
    const std::size_t tint_slots = installed_face_slots_;
    if (count_texel(10, 0, 21, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: the first base colour was not packed");
    write_tint(40, 50, 60);
    forget_live_picture_replacements();
    render_turned();
    if (installed_face_slots_ <= tint_slots)
        throw std::runtime_error("installed face: two base colours shared one atlas place");
    if (count_texel(40, 0, 42, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: the second base colour was not packed");

    // A palette picture and a team range. Both teams are on the map and the
    // sun is off, so each team takes a place of its own.
    auto write_palette = [&](uint8_t index_byte) {
        fs::create_directories(pack);
        std::ofstream manifest(pack / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: one-face\n"
                    "name: One face\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "assets:\n";
        for (std::size_t index = 0; index != face_names.size(); ++index) {
            const std::string file = "face" + std::to_string(index) + ".idx";
            std::ofstream picture(pack / file, std::ios::binary);
            const char stored_index = static_cast<char>(index_byte);
            for (uint32_t texel_index = 0; texel_index != edge * edge; ++texel_index)
                picture.write(&stored_index, 1);
            if (!picture)
                throw std::runtime_error("installed face: the palette picture was not written");
            manifest << "  - original: " << yaml_quote(face_names[index])
                     << "\n"
                        "    file: "
                     << file
                     << "\n"
                        "    role: texture\n"
                        "    format: palette8\n"
                        "    width: 4\n"
                        "    height: 4\n";
        }
        manifest << "materials:\n";
        for (const std::string& name : face_names) {
            manifest << "  - original: " << yaml_quote(name)
                     << "\n"
                        "    team-range:\n"
                        "      first: 10\n"
                        "      count: 5\n";
        }
        if (!manifest)
            throw std::runtime_error("installed face: the palette pack was not written");
    };
    drop_live_team_frames();
    write_palette(12);
    forget_live_picture_replacements();
    render_turned();
    if (installed_face_slots_ < 2)
        throw std::runtime_error("installed face: two teams under a team range shared a place");
    if (count_texel(local_red, local_green, local_blue, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: the first team's palette colour was not packed");
    if (count_texel(other_red, other_green, other_blue, 255) < face_bytes / 4)
        throw std::runtime_error("installed face: the second team's palette colour was not packed");

    // An index outside the team range is the game palette, not black and not
    // the team. An empty palette would pack black.
    int outside = -1;
    uint8_t palette_red = 0;
    uint8_t palette_green = 0;
    uint8_t palette_blue = 0;
    for (int index = 0; index != 256; ++index) {
        if (index >= 10 && index < 15)
            continue;
        const std::size_t at = static_cast<std::size_t>(index) * palette_entry_bytes;
        if (match_palette_.size() < at + 3)
            break;
        const uint8_t red = match_palette_[at];
        const uint8_t green = match_palette_[at + 1];
        const uint8_t blue = match_palette_[at + 2];
        if ((red | green | blue) == 0)
            continue;
        if (red == local_red && green == local_green && blue == local_blue)
            continue;
        if (red == other_red && green == other_green && blue == other_blue)
            continue;
        outside = index;
        palette_red = red;
        palette_green = green;
        palette_blue = blue;
        break;
    }
    if (outside < 0)
        throw std::runtime_error(
            "installed face: the game palette has no colour outside the team range"
        );
    drop_live_team_frames();
    write_palette(static_cast<uint8_t>(outside));
    forget_live_picture_replacements();
    render_turned();
    if (count_texel(palette_red, palette_green, palette_blue, 255) < face_bytes / 4)
        throw std::runtime_error(
            "installed face: a palette index outside the team range was not packed"
        );

    // The pack list runs on the whole battlefield, with heat in view and without.
    // Warm changes a black or a grey readback; mono would leave either as it is.
    auto write_warm = [&] {
        fs::create_directories(pack);
        std::ofstream manifest(pack / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: one-face\n"
                    "name: One face\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "effects:\n"
                    "  - name: warm\n"
                    "    strength: 1\n";
        if (!manifest)
            throw std::runtime_error("installed face: the effect pack was not written");
    };
    auto set_heat = [this](uint32_t value) {
        auto settings = engine_settings();
        settings.heat_distortion = value;
        apply_engine_settings(settings);
    };
    auto require_effect_frame = [this](const char* when) {
        if (installed_effect_calls_ != 1) {
            throw std::runtime_error(
                "installed face: the pack effect ran " + std::to_string(installed_effect_calls_) +
                " times " + when +
                (installed_effect_failure_.empty() ? "" : ": " + installed_effect_failure_)
            );
        }
        if (!installed_effect_failure_.empty()) {
            throw std::runtime_error(
                "installed face: the pack effect reported a failure " + std::string(when) + ": " +
                installed_effect_failure_
            );
        }
        if (installed_effect_width_ * 10 < installed_effect_battlefield_w_ * 9 ||
            installed_effect_height_ * 10 < installed_effect_battlefield_h_ * 9) {
            throw std::runtime_error(
                "installed face: the pack effect covered " +
                std::to_string(installed_effect_width_) + " by " +
                std::to_string(installed_effect_height_) + " of " +
                std::to_string(installed_effect_battlefield_w_) + " by " +
                std::to_string(installed_effect_battlefield_h_) + " " + when
            );
        }
        if (!installed_effect_ran_)
            throw std::runtime_error(
                std::string("installed face: the pack effect did not run ") + when
            );
        if (installed_effect_before_ == installed_effect_after_)
            throw std::runtime_error(
                std::string("installed face: the pack effect did not change the battlefield ") +
                when
            );
    };
    // The check is headless and has no window renderer, so Full's card does
    // not present and the pack list has nothing to read. One classic Full
    // frame presents on a software renderer; the headless check is put back
    // afterwards. The effect check reads the pixels that pass hands the pack.
    auto present_classic = [this](const char* when) {
        const bool saved_headless = options_.headless_check;
        const bool saved_accelerated = accelerated_.on;
        const auto saved_rung = accelerated_.rung;
        SDL_Renderer* const saved_renderer = sdl_.renderer;
        // A headless check has no window renderer. Full's card presents on a
        // software renderer for this frame, which can hand the pack list the
        // battlefield's pixels.
        SDL_Surface* canvas = nullptr;
        SDL_Renderer* owned = nullptr;
        if (sdl_.renderer == nullptr) {
            canvas = SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_XRGB8888);
            if (canvas == nullptr)
                throw std::runtime_error("installed face: the effect canvas was not made");
            owned = SDL_CreateSoftwareRenderer(canvas);
            if (owned == nullptr) {
                SDL_DestroySurface(canvas);
                throw std::runtime_error("installed face: the effect renderer was not made");
            }
            sdl_.renderer = owned;
        }
        options_.headless_check = false;
        auto restore_frame = [&] {
            set_full_presentation(false);
            switch_accelerated_presentation(saved_accelerated, saved_rung);
            destroy_match_layer_textures();
            if (owned != nullptr) {
                SDL_DestroyRenderer(owned);
                sdl_.renderer = saved_renderer;
            }
            if (canvas != nullptr)
                SDL_DestroySurface(canvas);
            options_.headless_check = saved_headless;
        };
        struct Restore {
            decltype(restore_frame)& call;

            ~Restore() { call(); }
        } restore{restore_frame};

        std::ignore = turn_live_camera(0, 0);
        if (live_renderer_active())
            throw std::runtime_error("installed face: the effect frame stayed turned");
        switch_accelerated_presentation(true, saved_rung);
        set_full_presentation(true);
        reset_live_renderer();
        bind_live_picture_replacements(
            false, user_folder(), played_map_name(), played_mod_graphics_packs()
        );
        render_match_surface();
        if (!full_frame_drawn() || !present_full_match_layers(false)) {
            throw std::runtime_error(
                std::string("installed face: the Full frame did not present ") + when +
                (installed_effect_failure_.empty() ? "" : ": " + installed_effect_failure_)
            );
        }
    };
    set_heat(0);
    write_warm();
    forget_live_picture_replacements();
    present_classic("with no heat");
    require_effect_frame("with no heat");
    set_heat(100);
    place_check_heat();
    present_classic("with heat in view");
    if (!match_effects_distort())
        throw std::runtime_error("installed face: heat was not in view");
    require_effect_frame("with heat in view");
    // The battlefield the effects pass receives, after heat has moved it.
    // Measured from this frame on the software renderer.
    if (installed_effect_before_ != 47200496068025405ULL)
        throw std::runtime_error("installed face: heat did not leave the measured battlefield");
    set_heat(0);
    {
        std::error_code ignored;
        fs::remove_all(pack, ignored);
    }
    forget_live_picture_replacements();
    installed_effect_calls_ = 0;
    present_classic("after the pack was removed");
    if (installed_effect_calls_ != 0)
        throw std::runtime_error("installed face: a removed pack still changed the battlefield");
    set_heat(100);
    place_check_heat();
    present_classic("with heat and no pack");
    if (!match_effects_distort())
        throw std::runtime_error("installed face: heat was not in view after the pack was removed");
    if (!installed_heat_ran_)
        throw std::runtime_error("installed face: heat did not run after the pack was removed");
    if (installed_effect_calls_ != 0)
        throw std::runtime_error("installed face: a removed pack still changed the battlefield");

    // A Full 3D frame with the check clear must not copy the atlas it is handed.
    installed_face_check_ = false;
    installed_face_atlas_.clear();
    installed_face_atlas_width_ = 0;
    render_turned();
    if (!installed_face_atlas_.empty())
        throw std::runtime_error("installed face: a switched-off check copied the atlas");
    if (installed_face_atlas_width_ != 0)
        throw std::runtime_error("installed face: a switched-off check copied the atlas");
    installed_face_slots_ = 0;
    render_turned();
    if (installed_face_slots_ != 0)
        throw std::runtime_error("installed face: a switched-off check still packed a face");

    std::cout << "installed face: " << face_name << " bound\n";
    return 0;
}

} // namespace oa::app
