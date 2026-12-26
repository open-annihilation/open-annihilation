// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_battle.hpp"

#include "live_picture.hpp"
#include "live_unit_shading.hpp"
#include "renderer_live_frame.hpp"
#include "sun_shadow_check.hpp"

#include "oa/app/shell/render_host.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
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

/// Gives the picture a graphics pack has for the map, in place of its tiles.
///
/// @param terrain the map
/// @param lookup the installed packs; null for none
/// @return the picture, or one of no scale
live::GroundPicture
ground_picture(const oa::present::scene::TerrainSource& terrain, const materials::Lookup* lookup) {
    const auto given = gpu::map_terrain_picture(terrain.name, true, lookup);
    if (lookup == nullptr || !given.enhanced || terrain.cells_x <= 0 || terrain.cells_y <= 0)
        return {};
    return {
        given.picture,
        gpu::covering_scale(
            static_cast<uint32_t>(terrain.cells_x),
            static_cast<uint32_t>(terrain.cells_y),
            given.picture
        )
    };
}

/// Fills each owner's colour, which a unit shader is handed, from the units
/// the frame draws.
void owner_colours(const LiveView& view, live::Inputs& inputs) {
    const auto& profile = *view.profile;
    for (const auto& mesh : view.frame->meshes) {
        if (mesh.scenery || mesh.owner >= inputs.owner_colors.size())
            continue;
        const auto colours = profile.colours(profile.context, PictureUse::unit, mesh.colour_set);
        if (const auto team = oa::present::team_middle_colour(
                profile, colours.palette, mesh.colour_set, mesh.team
            ))
            inputs.owner_colors[mesh.owner] = *team;
    }
}

} // namespace

struct LiveBattle::Parts {
    /// The scene and the card's side of it, made anew where the device goes.
    std::unique_ptr<LivePicture> held{std::make_unique<LivePicture>()};
    /// The match the scene's pictures are of; 0 for none.
    uint64_t match{};
    /// The installed graphics packs' pictures the scene holds
    /// (materials::Lookup::serial), 0 for none, and the sun they are lit by.
    uint64_t pictures{};
    materials::MapLight sun{};
    bool drawn{}; ///< the triangles are those of a picture that was drawn
    LiveMachine machine{};
    RendererHost* window{}; ///< the window's renderer, which `ready` was last given
    /// The drawing threads, made for the first picture; null for one alone.
    std::unique_ptr<oa::platform::job_pool::Pool> pool{};
    /// Whether the held device places models as the processor does, once asked.
    std::optional<bool> sound{};
    float map_width{};
    float map_height{};
    uint32_t width{}; ///< the last picture's size
    uint32_t height{};

    bool ready(RendererHost* host);
    oa::present::shader_packs::UnitShading*
    bind_shaders(const oa::present::shader_packs::TypeSource* types);
    bool shades(
        const oa::present::scene::Frame& frame, const oa::present::shader_packs::TypeSource& types
    );
    void release();
    LiveStop
    draw(const LiveView& view, std::span<uint32_t> pixels, LiveCounts& counts, std::string& error);
    void forget();
    oa::platform::job_pool::Pool* drawing_threads();
    bool read_back(std::span<uint32_t> pixels, std::string& error);
};

bool LiveBattle::Parts::ready(RendererHost* host) {
    SDL_GPUDevice* const device = host != nullptr ? host->card_device() : nullptr;
    // Another window's device takes nothing over from the last one's.
    if (held->full.gpu.shared_device != device)
        release();
    window = host;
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
    window = nullptr;
}

/// Binds the installed packs' unit shaders over a match's types, compiled
/// for the open device.
///
/// @param types the match's unit types; null binds none
/// @return the set, or null
oa::present::shader_packs::UnitShading*
LiveBattle::Parts::bind_shaders(const oa::present::shader_packs::TypeSource* types) {
    if (types == nullptr) {
        unbind_live_unit_shading();
        return nullptr;
    }
    auto* const shading = bind_live_unit_shading(gpu::bound_drawing_replacements(), *types);
    if (shading != nullptr)
        renderer_live_gpu::ready_pack_shaders(held->full.gpu, *shading);
    return shading;
}

bool LiveBattle::Parts::shades(
    const oa::present::scene::Frame& frame, const oa::present::shader_packs::TypeSource& types
) {
    if (renderer_live_gpu::opened_device(held->full.gpu) == nullptr)
        return false;
    const auto* const shading = bind_shaders(&types);
    return shading != nullptr && live::shaders_draw(frame, *shading);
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
    const auto& profile = *view.profile;
    const auto* terrain = profile.terrain;
    if (terrain == nullptr) {
        error = "the match has no map";
        return LiveStop::failed;
    }
    // The packs are those the game bound for this frame. A pack installed or
    // turned off, or another sun, leaves none of the pictures kept.
    const auto* const lookup = gpu::bound_drawing_replacements();
    const uint64_t installed = lookup != nullptr ? lookup->serial() : 0;
    const auto light = terrain->light != nullptr ? *terrain->light : materials::MapLight{};
    if (match != view.match || pictures != installed || !materials::same_sun(sun, light)) {
        forget();
        match = view.match;
        pictures = installed;
        sun = light;
    }
    auto& parts = held->full;
    const auto colours = profile.colours(profile.context, PictureUse::terrain, 0);
    const auto palette = terrain_palette(colours);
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
    inputs.ground_picture = ground_picture(*terrain, lookup);
    inputs.pack_sprites = lookup != nullptr;
    inputs.pack_faces_by_profile = true;
    auto* const shading = bind_shaders(view.types);
    inputs.unit_shading = shading;
    if (inputs.unit_shading != nullptr)
        owner_colours(view, inputs);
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
    order.pack_shading = shading;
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
        counts.shaded = static_cast<uint32_t>(scene.shaded_ranges.size());
        counts.repacks = scene.repacks;
        if (laid != nullptr && sun_shadow_check_on())
            sun_shadow_report_battle(view.name, scene, laid->shadows);
    };
    // A window that presents through the picture's device draws it from there.
    parts.gpu.keep_on_card =
        window != nullptr && window->presenting_on_card() && parts.gpu.shared_device != nullptr;
    const auto made = held->draw_picture(parts, order, error);
    counts.by_processor = made.by_processor;
    counts.supersample = made.supersample;
    using Result = FullTurned::Result;
    if (!made.built)
        return scene.out_of_room ? LiveStop::room : LiveStop::failed;
    if (made.result == Result::unavailable)
        return LiveStop::unavailable;
    if (made.result != Result::success)
        return LiveStop::failed;
    counts.on_card = !made.by_processor && parts.gpu.kept_on_card;
    if (!counts.on_card) {
        if (held->rgba.size() != pixels.size() * rgba_channels)
            return LiveStop::failed;
        pack_pixels(held->rgba, pixels);
    }
    width = order.width;
    height = order.height;
    constexpr float cell = oa::present::scene::terrain_cell_edge;
    map_width = static_cast<float>(terrain->cells_x) * cell;
    map_height = static_cast<float>(terrain->cells_y) * cell;
    drawn = true;
    return LiveStop::none;
}

bool LiveBattle::Parts::read_back(std::span<uint32_t> pixels, std::string& error) {
    if (renderer_live_gpu::read_picture(held->full.gpu, held->rgba, error) !=
        renderer_live_gpu::Result::success)
        return false;
    if (held->rgba.size() != pixels.size() * rgba_channels) {
        error = "The card's picture has another size.";
        return false;
    }
    pack_pixels(held->rgba, pixels);
    return true;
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
    hooks.shades = [](void* context,
                      const oa::present::scene::Frame& frame,
                      const oa::present::shader_packs::TypeSource& types) {
        const bool shaded = static_cast<Parts*>(context)->shades(frame, types);
        oa::base::float_precision::restore_program_float_control();
        return shaded;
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
    hooks.texture = [](void* context, SDL_Renderer* renderer, std::string& error) {
        auto& parts = *static_cast<Parts*>(context);
        auto* const shown = parts.held->window_texture(
            renderer,
            renderer_live_gpu::kept_picture(parts.held->full.gpu),
            parts.width,
            parts.height,
            error
        );
        oa::base::float_precision::restore_program_float_control();
        return shown;
    };
    hooks.read_back = [](void* context, std::span<uint32_t> pixels, std::string& error) {
        const bool read = static_cast<Parts*>(context)->read_back(pixels, error);
        oa::base::float_precision::restore_program_float_control();
        return read;
    };
    hooks.drop_texture = [](void* context) {
        static_cast<Parts*>(context)->held->drop_window_texture();
    };
    hooks.ground_hit =
        [](void* context, float x, float y) -> std::optional<std::array<int32_t, 3>> {
        const auto& parts = *static_cast<const Parts*>(context);
        if (!parts.drawn)
            return std::nullopt;
        return parts.held->ground_hit(x, y, parts.map_width, parts.map_height);
    };
    hooks.ground_projection = [](void* context) -> std::optional<renderer_live_camera::Matrix> {
        const auto& parts = *static_cast<const Parts*>(context);
        if (!parts.drawn)
            return std::nullopt;
        return parts.held->picked_projection;
    };
    hooks.forget = [](void* context) { static_cast<Parts*>(context)->forget(); };
    hooks.release = [](void* context) { static_cast<Parts*>(context)->release(); };
    return hooks;
}

} // namespace oa::app
