// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_battle.hpp"

#include "live_picture.hpp"
#include "renderer_live_frame.hpp"
#include "sun_shadow_check.hpp"
#if OA_SELF_CHECKS
#include "renderer_proof_backend.hpp"
#endif

#include "oa/app/shell/render_host.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/photo/photo_sizes.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

namespace {

namespace live = renderer_live_scene;
namespace gpu = oa::present::gpu_world;
namespace materials = oa::present::materials;
using oa::present::PictureUse;

constexpr std::size_t rgba_channels = 4;

/// Copies the colours of the map's own pictures, or black where it has none.
oa::PaletteBytes terrain_palette(const oa::present::ColourTables& colours) {
    oa::PaletteBytes palette{};
    if (colours.palette.size() >= palette.size())
        std::copy_n(colours.palette.begin(), palette.size(), palette.begin());
    return palette;
}

/// Packs a picture's red, green, blue and alpha bytes as opaque XRGB pixels.
void pack_pixels(std::span<const uint8_t> rgba, std::span<uint32_t> pixels) {
    constexpr uint32_t opaque = 0xff000000U;
    for (std::size_t at = 0; at < pixels.size(); ++at) {
        const auto* from = rgba.data() + at * rgba_channels;
        pixels[at] = opaque | uint32_t{from[0]} << 16 | uint32_t{from[1]} << 8 | uint32_t{from[2]};
    }
}

/// Lists the corners of a built scene as triangles of one texture, those its
/// types' models are drawn from among them.
///
/// @param scene the scene
/// @return every triangle's corners, in the order the card draws them
std::vector<renderer_live_gpu::Vertex> listed_corners(const live::Scene& scene) {
    std::vector<renderer_live_gpu::Vertex> corners;
    corners.reserve(scene.vertices.size() + scene.cards.vertices);
    std::size_t next = 0;
    std::vector<uint32_t> indices;
    const auto list_models = [&](std::size_t before) {
        for (; next < scene.cards.units.size() && scene.cards.units[next].vertex <= before;
             ++next) {
            const auto& unit = scene.cards.units[next];
            if (unit.index_count == 0)
                continue;
            if (unit.listed)
                live::card_unit_corners(scene.card_types, scene.cards, unit, indices);
            else
                indices.assign(
                    scene.cards.indices.begin() + unit.first_index,
                    scene.cards.indices.begin() + unit.first_index + unit.index_count
                );
            for (const uint32_t index : indices)
                corners.push_back(live::card_vertex(scene.card_types, scene.cards, unit, index));
        }
    };
    for (std::size_t at = 0; at < scene.vertices.size(); at += 3) {
        list_models(at);
        corners.insert(
            corners.end(),
            scene.vertices.begin() + static_cast<std::ptrdiff_t>(at),
            scene.vertices.begin() + static_cast<std::ptrdiff_t>(at + 3)
        );
    }
    list_models(scene.vertices.size());
    return corners;
}

} // namespace

struct LiveBattle::Parts {
    /// The scene and the card's side of it, made anew where the device goes.
    std::unique_ptr<LivePicture> held{std::make_unique<LivePicture>()};
    /// The match the scene's pictures are of; 0 for none.
    uint64_t match{};
    bool drawn{};      ///< the triangles are those of a picture that was drawn
    bool fail_check{}; ///< the device's self-check fails, as asked
    /// Whether the held device places models as the processor does, once asked.
    std::optional<bool> sound{};
    float map_width{};
    float map_height{};

    bool ready(RendererHost* host);
    void release();
    LiveStop
    draw(const LiveView& view, std::span<uint32_t> pixels, LiveCounts& counts, std::string& error);
    void forget();
    void lay_sun(const LiveView& view, live::Inputs& inputs);
    LiveStop draw_card(
        const LiveView& view,
        const live::Inputs& inputs,
        std::span<uint32_t> pixels,
        std::string& error
    );
#if OA_SELF_CHECKS
    LiveStop draw_processor(
        const LiveView& view, std::span<uint32_t> pixels, uint32_t& supersample, std::string& error
    );
#endif
};

bool LiveBattle::Parts::ready(RendererHost* host) {
    SDL_GPUDevice* const device = host != nullptr ? host->card_device() : nullptr;
    // Another window's device takes nothing over from the last one's.
    if (held->full.gpu.shared_device != device)
        release();
    auto& card = held->full.gpu;
    card.shared_device = device;
#if OA_SELF_CHECKS
    // A check on a machine without a device has the processor draw.
    if (const char* driver = SDL_GetCurrentVideoDriver();
        driver == nullptr || std::string_view(driver) == "dummy")
        return true;
#endif
    auto* const opened = renderer_live_gpu::device(card);
    if (opened == nullptr)
        return false;
    // A driver that shows no window is not judged: what such a machine lacks
    // says nothing of its card.
    if (!sound)
        sound = host == nullptr || (host->tier_inputs().virtual_video_driver && !fail_check) ||
                LivePicture::check_device(*host, opened, fail_check).passed;
    return *sound;
}

void LiveBattle::Parts::forget() {
    if (match == 0)
        return;
    held->full.scene = {};
    held->projected.clear();
    held->triangle_units.clear();
    held->pick_blocks.clear();
    held->picked_ground_revision = 0;
    match = 0;
    drawn = false;
    materials::clear_draw_light();
    gpu::release_sun_shadow_card();
}

void LiveBattle::Parts::release() {
    forget();
    held = std::make_unique<LivePicture>();
    sound.reset();
}

void LiveBattle::Parts::lay_sun(const LiveView& view, live::Inputs& inputs) {
    auto& scene = held->full.scene;
    std::vector<gpu::SunCaster> casters;
    std::vector<uint8_t> heights;
    const auto field =
        sun_shadow_field(scene, *view.frame, *inputs.terrain, view.camera.crop, casters, heights);
    const bool casts = !inputs.drawn_shadows;
    const auto laid = gpu::lay_sun_shadows(scene, field, casts);
    if (!sun_shadow_check_on())
        return;
    sun_shadow_report_battle(view.name, scene, laid);
    if (casts && !laid.draw)
        throw std::runtime_error("sun shadow: the frame published no mask");
}

LiveStop LiveBattle::Parts::draw_card(
    const LiveView& view, const live::Inputs& inputs, std::span<uint32_t> pixels, std::string& error
) {
    using Module = FullTurned;
    auto& parts = held->full;
    auto& scene = parts.scene;
    const auto models = live::card_draws(scene.card_types, scene.cards);
    TurnedFrame<Module> frame;
    frame.vertices = scene.vertices;
    frame.texture_rgba = scene.texture_rgba;
    frame.texture_width = scene.texture_width;
    frame.texture_height = scene.texture_height;
    frame.atlas_revision = scene.texture_revision;
    frame.output_width = static_cast<uint32_t>(view.width);
    frame.output_height = static_cast<uint32_t>(view.height);
    frame.projection = &view.camera.projection;
    frame.output_rgba = &held->rgba;
    frame.error = &error;
    frame.requested_supersample = std::max<uint32_t>(view.supersample, 1);
    frame.atlas_update = &scene.atlas_update;
    frame.water = &inputs.water;
    frame.ground = &scene.card_ground;
    frame.models = &models;
    parts.gpu.pack_shaded = {};
    parts.gpu.pack_shading = nullptr;
    parts.gpu.keep_on_card = false;
    const auto result = present_turned(parts, frame);
    if (result == Module::Result::unavailable)
        return LiveStop::unavailable;
    if (result != Module::Result::success || held->rgba.size() != pixels.size() * rgba_channels)
        return LiveStop::failed;
    pack_pixels(held->rgba, pixels);
    return LiveStop::none;
}

#if OA_SELF_CHECKS
LiveStop LiveBattle::Parts::draw_processor(
    const LiveView& view, std::span<uint32_t> pixels, uint32_t& supersample, std::string& error
) {
    const auto& scene = held->full.scene;
    const auto listed = listed_corners(scene);
    std::vector<renderer_proof_gpu::Vertex> vertices;
    std::vector<std::array<float, 4>> tints;
    vertices.reserve(listed.size());
    tints.reserve(listed.size());
    for (const auto& vertex : listed) {
        const float shade = vertex.terrain_size > 0 ? vertex.terrain_known : vertex.brightness;
        vertices.push_back(
            {vertex.x,
             vertex.height,
             vertex.z,
             std::clamp(vertex.u, 0.0F, 1.0F),
             std::clamp(vertex.v, 0.0F, 1.0F)}
        );
        tints.push_back(
            {vertex.red * shade, vertex.green * shade, vertex.blue * shade, vertex.opacity}
        );
    }
    // The picture is drawn with the samples the card would fit, and reduced
    // as the card reduces them.
    const auto width = static_cast<uint32_t>(view.width);
    const auto height = static_cast<uint32_t>(view.height);
    const uint32_t factor = std::max<uint32_t>(
        renderer_live_gpu::fitted_sampling(
            width, height, std::max<uint32_t>(view.supersample, 1), false
        )
            .supersample,
        1
    );
    const renderer_proof::Frame frame{
        vertices,
        scene.texture_rgba,
        scene.texture_width,
        scene.texture_height,
        width * factor,
        height * factor
    };
    // The projection gives a point's column and row in the picture, then its depth.
    constexpr std::size_t placed_terms = 8;
    auto projection = view.camera.projection;
    for (std::size_t term = 0; term < placed_terms; ++term)
        projection[term] *= static_cast<float>(factor);
    const auto result = renderer_proof::draw_depth(frame, &projection, held->rgba, error, tints);
    if (result != renderer_proof_gpu::Result::success ||
        held->rgba.size() != pixels.size() * rgba_channels * factor * factor)
        return LiveStop::failed;
    supersample = factor;
    if (factor == 1) {
        pack_pixels(held->rgba, pixels);
        return LiveStop::none;
    }
    constexpr std::size_t rgb_channels = 3;
    std::vector<uint8_t> fine(held->rgba.size() / rgba_channels * rgb_channels);
    for (std::size_t at = 0; at < fine.size() / rgb_channels; ++at)
        std::copy_n(
            held->rgba.begin() + static_cast<std::ptrdiff_t>(at * rgba_channels),
            rgb_channels,
            fine.begin() + static_cast<std::ptrdiff_t>(at * rgb_channels)
        );
    std::vector<uint8_t> reduced;
    int32_t reduced_width = 0;
    int32_t reduced_height = 0;
    if (!oa::present::photo::box_reduce(
            fine.data(),
            fine.size(),
            static_cast<int32_t>(width * factor),
            static_cast<int32_t>(height * factor),
            static_cast<int>(factor),
            reduced,
            reduced_width,
            reduced_height
        ) ||
        reduced.size() != pixels.size() * rgb_channels)
        return LiveStop::failed;
    constexpr uint32_t opaque = 0xff000000U;
    for (std::size_t at = 0; at < pixels.size(); ++at) {
        const auto* from = reduced.data() + at * rgb_channels;
        pixels[at] = opaque | uint32_t{from[0]} << 16 | uint32_t{from[1]} << 8 | uint32_t{from[2]};
    }
    return LiveStop::none;
}
#endif

LiveStop LiveBattle::Parts::draw(
    const LiveView& view, std::span<uint32_t> pixels, LiveCounts& counts, std::string& error
) {
    counts = {};
    drawn = false;
    if (match != view.match) {
        forget();
        match = view.match;
    }
    const auto& profile = *view.profile;
    const auto* terrain = profile.terrain;
    if (terrain == nullptr) {
        error = "the match has no map";
        return LiveStop::failed;
    }
    auto& parts = held->full;
    const auto colours = profile.colours(profile.context, PictureUse::terrain, 0);
    const auto palette = terrain_palette(colours);
    // Letting go of the packs' pictures lets go of their sun, so the map's
    // light is bound after it.
    gpu::bind_drawing_replacements(nullptr);
    if (terrain->light != nullptr)
        materials::bind_draw_light(*terrain->light);
    else
        materials::clear_draw_light();

    live::Inputs inputs;
    inputs.terrain = terrain;
    inputs.palette = &palette;
    inputs.gray_table = colours.gray;
    inputs.profile = view.profile;
    inputs.frame = view.frame;
    inputs.policy = profile.model;
    inputs.blend_steps = profile.blend_steps;
    inputs.fog = profile.fog;
    inputs.sight.coverage = view.sight.coverage;
    inputs.sight.player_bits = view.sight.player_bits;
    inputs.sight.width = view.sight.width;
    inputs.sight.height = view.sight.height;
    inputs.sight.mapped_bits = view.sight.mapped_bits;
    inputs.sight.line_of_sight = view.sight.line_of_sight;
    inputs.sight.mapping = view.sight.mapping;
    inputs.detail_scale = view.zoom;
    inputs.nanolathe_lighting = false;
    inputs.tick = view.tick;
    inputs.new_unit_shadows = false;
    inputs.models_on_card = parts.gpu.shared_device != nullptr ||
                            renderer_live_gpu::opened_device(parts.gpu) != nullptr;
    inputs.models_on_card = inputs.models_on_card && renderer_live_gpu::draws_models(parts.gpu);
    inputs.models_placed_on_card = false;
    const auto& projection = view.camera.projection;
    inputs.view_direction = {projection[8], projection[9], projection[10]};
    inputs.clip_projection = projection;
    inputs.clip_width = static_cast<uint32_t>(view.width);
    inputs.clip_height = static_cast<uint32_t>(view.height);
    inputs.left = view.camera.crop[0];
    inputs.top = view.camera.crop[1];
    inputs.right = view.camera.crop[2];
    inputs.bottom = view.camera.crop[3];
    constexpr uint8_t horizon = 128;
    const auto sun = materials::draw_light();
    inputs.drawn_shadows =
        !(view.sun_shadows && sun.enabled && sun.sun_y > horizon && inputs.right > inputs.left &&
          inputs.bottom > inputs.top);

    if (!live::build(inputs, parts.scene, error))
        return parts.scene.out_of_room ? LiveStop::room : LiveStop::failed;
    lay_sun(view, inputs);
    const auto& scene = parts.scene;
    counts.ground = scene.terrain_vertex_count / 3;
    counts.models = scene.model_count;
    counts.sprites = scene.sprite_count;
    counts.shadows = scene.shadow_count;
    counts.particles = scene.particle_count;
    counts.lines = scene.line_count;
    counts.vertices = scene.vertices.size();

    auto stop = LiveStop::unavailable;
#if OA_SELF_CHECKS
    const char* driver = SDL_GetCurrentVideoDriver();
    counts.by_processor = (driver == nullptr || std::string_view(driver) == "dummy") &&
                          renderer_live_gpu::opened_device(parts.gpu) == nullptr;
    if (counts.by_processor)
        stop = draw_processor(view, pixels, counts.supersample, error);
    else
#endif
    {
        stop = draw_card(view, inputs, pixels, error);
        // A 2x2 of the samples may be the card's own multisampling.
        constexpr uint32_t multisampled = 4;
        counts.supersample = std::max<uint32_t>(parts.gpu.actual_supersample, 1) *
                             (parts.gpu.actual_multisample == multisampled ? 2U : 1U);
    }
    if (stop != LiveStop::none)
        return stop;
    held->rebuild_picking(
        projection, {.shown = [](void*, uint16_t) { return true; }, .compact_coordinates = true}
    );
    constexpr float cell = oa::present::scene::terrain_cell_edge;
    map_width = static_cast<float>(terrain->cells_x) * cell;
    map_height = static_cast<float>(terrain->cells_y) * cell;
    drawn = true;
    return LiveStop::none;
}

LiveBattle::LiveBattle(bool fail_check) : parts_(std::make_unique<Parts>()) {
    parts_->fail_check = fail_check;
}

LiveBattle::~LiveBattle() = default;

LivePictureHooks LiveBattle::hooks() noexcept {
    LivePictureHooks hooks;
    hooks.context = parts_.get();
    hooks.ready = [](void* context, RendererHost* host) {
        return static_cast<Parts*>(context)->ready(host);
    };
    hooks.prepare = [](void*, const LivePlace& place) -> std::optional<LiveCamera> {
        const auto prepared = renderer_live_frame::prepare(
            *place.terrain,
            place.pose,
            place.corner,
            place.zoom,
            static_cast<float>(place.width),
            static_cast<float>(place.height),
            true,
            place.pivot_held,
            place.pivot_height
        );
        if (!prepared.projected)
            return std::nullopt;
        return LiveCamera{prepared.view, prepared.projection, prepared.crop};
    };
    hooks.draw = [](void* context,
                    const LiveView& view,
                    std::span<uint32_t> pixels,
                    LiveCounts& counts,
                    std::string& error) {
        const auto stop = static_cast<Parts*>(context)->draw(view, pixels, counts, error);
        oa::base::float_precision::restore_program_float_control();
        return stop;
    };
    hooks.ground_hit =
        [](void* context, float x, float y) -> std::optional<std::array<int32_t, 3>> {
        const auto& parts = *static_cast<const Parts*>(context);
        if (!parts.drawn)
            return std::nullopt;
        return parts.held->ground_hit(x, y, parts.map_width, parts.map_height);
    };
    hooks.forget = [](void* context) { static_cast<Parts*>(context)->forget(); };
    hooks.release = [](void* context) { static_cast<Parts*>(context)->release(); };
    return hooks;
}

} // namespace oa::app
