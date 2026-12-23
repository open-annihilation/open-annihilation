// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_battle.hpp"

#include "live_picture.hpp"
#include "renderer_live_frame.hpp"
#include "sun_shadow_check.hpp"

#include "oa/app/shell/render_host.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <optional>
#include <utility>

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

} // namespace

struct LiveBattle::Parts {
    /// The scene and the card's side of it, made anew where the device goes.
    std::unique_ptr<LivePicture> held{std::make_unique<LivePicture>()};
    /// The match the scene's pictures are of; 0 for none.
    uint64_t match{};
    bool drawn{}; ///< the triangles are those of a picture that was drawn
    LiveMachine machine{};
    /// The drawing threads, made for the first picture; null for one alone.
    std::unique_ptr<oa::platform::job_pool::Pool> pool{};
    /// Whether the held device places models as the processor does, once asked.
    std::optional<bool> sound{};
    float map_width{};
    float map_height{};

    bool ready(RendererHost* host);
    void release();
    LiveStop
    draw(const LiveView& view, std::span<uint32_t> pixels, LiveCounts& counts, std::string& error);
    void forget();
    oa::platform::job_pool::Pool* drawing_threads();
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
    if (processor_draws_turned(card))
        return true;
#endif
    auto* const opened = renderer_live_gpu::device(card);
    if (opened == nullptr)
        return false;
    // A driver that shows no window is not judged: what such a machine lacks
    // says nothing of its card.
    if (!sound)
        sound = host == nullptr ||
                (host->tier_inputs().virtual_video_driver && !machine.fail_check) ||
                LivePicture::check_device(*host, opened, machine.fail_check).passed;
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

oa::platform::job_pool::Pool* LiveBattle::Parts::drawing_threads() {
    if (!pool && machine.draw_threads > 1)
        pool = std::make_unique<oa::platform::job_pool::Pool>(machine.draw_threads);
    return pool.get();
}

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
    inputs.pool = drawing_threads();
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
    const auto& scene = parts.scene;

    PictureOrder<FullTurned> order;
    order.inputs = &inputs;
    order.frame = view.frame;
    order.sun.stored = view.sun_shadows;
    order.sun.light_machine = machine.light;
    order.sun.picture =
        oa::ui::engine_settings::renderer_info(oa::ui::engine_settings::Renderer::full_3d).can;
    order.projection = &projection;
    order.width = inputs.clip_width;
    order.height = inputs.clip_height;
    order.supersample = std::max<uint32_t>(view.supersample, 1);
    order.pick = {
        .shown = [](void*, uint16_t) { return true; },
        .pool = inputs.pool,
        .compact_coordinates = true
    };
    order.processor_may_draw = true;
    order.scene_ready = [&](bool built, const SunLaid* laid, bool) {
        if (!built)
            return;
        counts.ground = scene.terrain_vertex_count / 3;
        counts.models = scene.model_count;
        counts.sprites = scene.sprite_count;
        counts.shadows = scene.shadow_count;
        counts.particles = scene.particle_count;
        counts.lines = scene.line_count;
        counts.vertices = scene.vertices.size();
        if (laid != nullptr && sun_shadow_check_on())
            sun_shadow_report_battle(view.name, scene, laid->shadows);
    };
    parts.gpu.keep_on_card = false;
    const auto made = held->draw_picture(parts, order, error);
    counts.by_processor = made.by_processor;
    counts.supersample = made.supersample;
    using Result = FullTurned::Result;
    if (!made.built)
        return scene.out_of_room ? LiveStop::room : LiveStop::failed;
    if (made.result == Result::unavailable)
        return LiveStop::unavailable;
    if (made.result != Result::success || held->rgba.size() != pixels.size() * rgba_channels)
        return LiveStop::failed;
    pack_pixels(held->rgba, pixels);
    constexpr float cell = oa::present::scene::terrain_cell_edge;
    map_width = static_cast<float>(terrain->cells_x) * cell;
    map_height = static_cast<float>(terrain->cells_y) * cell;
    drawn = true;
    return LiveStop::none;
}

LiveBattle::LiveBattle(const LiveMachine& machine) : parts_(std::make_unique<Parts>()) {
    parts_->machine = machine;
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
