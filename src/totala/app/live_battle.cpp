// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_battle.hpp"
#include "bench_timers.hpp"

#include "live_picture.hpp"
#include "live_unit_shading.hpp"
#include "renderer_effects.hpp"
#include "live_water.hpp"
#include "renderer_live_frame.hpp"
#include "renderer_water.hpp"
#include "sun_shadow_check.hpp"

#include "oa/app/shell/render_host.hpp"
#include "oa/base/float_precision.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/present/gpu_world/face_textures.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/gpu_world/terrain_pictures.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/materials/picture_effects.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"
#include "oa/present/scene/terrain_source.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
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
    if (!(view.unit_marker_pixels > 0.0F))
        return;
    const auto count = std::min(view.marker_colours.size(), inputs.owner_colors.size());
    std::copy_n(view.marker_colours.begin(), count, inputs.owner_colors.begin());
}

/// How far an effect's light reaches past its picture's width, and the
/// farthest it reaches, in map pixels: as far as Total Annihilation's weapons
/// light the ground.
constexpr float light_margin = 24;
constexpr float widest_light = 96;

/// The coloured lights of the effect pictures a frame draws, at the player's
/// percent. A flash's light-table picture is not one of them.
///
/// @param view the picture asked for, whose percent is above zero
/// @param row the camera, moved on to the piece of a photo the picture is
/// @return at most as many as compose() draws
std::vector<renderer_effects::Source>
weapon_sources(const LiveView& view, const renderer_live_camera::Matrix& row) {
    namespace scene = oa::present::scene;
    std::vector<renderer_effects::Source> sources;
    if (view.frame == nullptr || view.zoom <= 0)
        return sources;
    const auto& frame = *view.frame;
    std::vector<bool> flash(frame.sprites.size());
    for (const auto& draw : frame.draws)
        if (draw.kind == scene::DrawKind::lit_sprite && draw.index < flash.size())
            flash[draw.index] = true;
    constexpr float unit = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    const float light_percent = std::min(view.weapon_lighting, 200U) / 100.0F;
    const float heat_percent = std::min(view.heat_distortion, 200U) / 100.0F;
    for (const auto& draw : frame.draws) {
        if (sources.size() == renderer_effects::max_sources)
            break;
        const bool picture =
            draw.kind == scene::DrawKind::sprite || draw.kind == scene::DrawKind::blended_sprite;
        if (!picture || draw.index >= frame.sprites.size() || flash[draw.index])
            continue;
        const auto& sprite = frame.sprites[draw.index];
        if (sprite.use != PictureUse::effect || sprite.shadow || !sprite.world_position)
            continue;
        const auto colour = effect_picture_colour(sprite, view.profile);
        if (!colour || brightness_of(*colour) < glowing_brightness)
            continue;
        const int32_t widest = sprite.packed != nullptr
                                   ? std::max(sprite.packed->width, sprite.packed->height)
                                   : std::max<int32_t>(sprite.frame->width, sprite.frame->height);
        const float x = static_cast<float>(sprite.world_position->x) / unit;
        const float y = static_cast<float>(sprite.world_position->y) / unit;
        const float z = static_cast<float>(sprite.world_position->z) / unit;
        renderer_effects::Source source;
        source.screen_x = row[0] * x + row[1] * y + row[2] * z + row[3];
        source.screen_y = row[4] * x + row[5] * y + row[6] * z + row[7];
        source.depth = row[8] * x + row[9] * y + row[10] * z + row[11];
        // The light falls past the picture, on what stands round it.
        const float across =
            std::min(static_cast<float>(widest) + light_margin, widest_light) * view.zoom;
        source.radius_pixels = std::clamp(across, 1.0F, renderer_effects::max_radius);
        source.depth_radius = source.radius_pixels;
        if (!std::isfinite(source.screen_x) || !std::isfinite(source.screen_y) ||
            !std::isfinite(source.depth))
            continue;
        const auto reach = renderer_effects::detail_strength(source.radius_pixels, view.zoom);
        // A white picture, such as the puff a fallen unit leaves, lights less
        // than a flame's.
        const auto [least, most] = std::ranges::minmax(*colour);
        const float light = 0.3F + 0.7F * (most - least) / most;
        source.light = light_percent * reach[0] * light;
        source.heat = heat_percent * reach[1];
        const bool lights = source.light * renderer_effects::light_energy >= 1.0F;
        const bool heats = source.heat >= renderer_effects::minimum_heat;
        if (!lights && !heats)
            continue;
        if (!lights)
            source.light = 0;
        if (!heats)
            source.heat = 0;
        source.red = (*colour)[0];
        source.green = (*colour)[1];
        source.blue = (*colour)[2];
        sources.push_back(source);
    }
    return sources;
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
    /// The last picture asked for a bound pack's whole-picture effects.
    bool pack_effects{};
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
    /// The sea sampled for the water a picture asks for, kept across the match.
    renderer_water::SurfaceCache sea{};
    renderer_water::WindState wind{};
    const void* sampled_sea{}; ///< the map `sea` was sampled from; null before any
    std::vector<renderer_water::Disturbance> stirs{};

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
    held->forget_picking();
    match = 0;
    drawn = false;
    sampled_sea = nullptr;
    stirs.clear();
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
    // The scene of the picture before stands while nothing it holds changed.
    bool scene_stands = std::exchange(drawn, false);
    pack_effects = false;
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
        scene_stands = false;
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
    inputs.tiles_hold_while_moving = view.follows_player;
    inputs.ground_holds_contained_views = view.follows_player;
    inputs.ground_picture = ground_picture(*terrain, lookup);
    inputs.pack_sprites = lookup != nullptr;
    inputs.pack_faces_by_profile = true;
    auto* const shading = bind_shaders(view.types);
    inputs.unit_shading = shading;
    // A strategic marker is painted in owner_colors. Unit shaders are not
    // bound on the software picture, and the marker is drawn there anyway.
    owner_colours(view, inputs);
    inputs.new_unit_shadows = view.new_unit_shadows;
    inputs.unit_marker_pixels = view.unit_marker_pixels;
    inputs.body_lod_enabled = view.lighter_far_units;
    inputs.models_on_card = parts.gpu.shared_device != nullptr ||
                            renderer_live_gpu::opened_device(parts.gpu) != nullptr;
    inputs.models_on_card = inputs.models_on_card && renderer_live_gpu::draws_models(parts.gpu);
    inputs.models_placed_on_card = false;
    const auto& projection = view.camera.projection;
    inputs.view_direction = {projection[8], projection[9], projection[10]};
    const auto& photo = view.photo;
    const bool piece = photo.whole_width > 0 && photo.whole_height > 0;
    inputs.clip_projection = projection;
    inputs.clip_width = static_cast<uint32_t>(piece ? photo.whole_width : view.width);
    inputs.clip_height = static_cast<uint32_t>(piece ? photo.whole_height : view.height);
    inputs.left = view.camera.crop[0];
    inputs.top = view.camera.crop[1];
    inputs.right = view.camera.crop[2];
    inputs.bottom = view.camera.crop[3];
    // A picture that asks for no water leaves the scene's water at none.
    apply_live_water(view, inputs, sea, wind, sampled_sea, stirs);
    const auto& scene = parts.scene;

    PictureOrder<FullTurned> order;
    order.inputs = &inputs;
    order.frame = view.frame;
    order.sun.stored = view.sun_shadows;
    order.sun.light_machine = machine.light;
    order.sun.picture =
        oa::ui::engine_settings::renderer_info(oa::ui::engine_settings::Renderer::full_3d).can;
    // A piece of a photo is drawn through the whole photo's camera, moved on
    // to the piece.
    auto moved = projection;
    if (piece) {
        moved[3] -= static_cast<float>(photo.left);
        moved[7] -= static_cast<float>(photo.top);
    }
    // The card moves the picture itself, so that a pixel falls where it does
    // in the photo drawn at once.
    const bool card_moves = piece && !processor_draws_turned(parts.gpu);
    order.projection = card_moves ? &projection : &moved;
    order.hold_scene = piece && photo.follows && scene_stands;
    order.width = static_cast<uint32_t>(view.width);
    order.height = static_cast<uint32_t>(view.height);
    order.supersample = std::max<uint32_t>(view.supersample, 1);
    // The game finds its units on the map itself, and asks only for the ground.
    order.pick = {.shown = nullptr, .pool = inputs.pool, .compact_coordinates = true};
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
    // A bound pack list is applied to the bytes the window uploads, so the
    // picture is not kept on the card while that list is bound.
    const bool window_presents =
        window != nullptr && window->presenting_on_card() && parts.gpu.shared_device != nullptr;
    const bool shade_pack = view.pack_effects && materials::bound_picture_effects();
    const auto asked = picture_lights(view.weapon_lighting, view.heat_distortion, view.tick);
    std::vector<renderer_effects::Source> lights;
    if (asked.settings.coloured_lighting || asked.settings.heat_sizzle)
        lights = weapon_sources(view, moved);
    parts.gpu.keep_on_card = window_presents && !shade_pack;
    parts.gpu.pool = inputs.pool;
    renderer_live_gpu::Lights card_lights;
    card_lights.sources = lights;
    card_lights.settings = asked.settings;
    card_lights.simulation_seconds = asked.simulation_seconds;
    const auto cue =
        photo_depth_cue(projection, photo.focus ? &*photo.focus : nullptr, photo.blur, photo.haze);
    const bool cued = cue.max_blur > 0.0F || cue.haze > 0.0F;
    if (!lights.empty() || cued) {
        order.before_draw = [&](TurnedFrame<FullTurned>& frame) {
            if (!lights.empty())
                frame.lights = &card_lights;
            if (cued)
                frame.depth = &cue;
        };
    }
    if (card_moves) {
        parts.gpu.tile_origin_x = static_cast<uint32_t>(photo.left);
        parts.gpu.tile_origin_y = static_cast<uint32_t>(photo.top);
        parts.gpu.tile_span_x = static_cast<uint32_t>(photo.whole_width);
        parts.gpu.tile_span_y = static_cast<uint32_t>(photo.whole_height);
    }
    const auto made = held->draw_picture(parts, order, error);
    parts.gpu.tile_origin_x = 0;
    parts.gpu.tile_origin_y = 0;
    parts.gpu.tile_span_x = 0;
    parts.gpu.tile_span_y = 0;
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
    counts.keeps_depth = !made.by_processor && renderer_live_gpu::draws_lights(parts.gpu);
    if (cued && !made.by_processor && parts.gpu.depth_drawn) {
        counts.photo_blur = cue.max_blur > 0.0F ? photo.blur : 0;
        counts.photo_haze = photo.haze;
    }
    if (!counts.on_card) {
        if (held->rgba.size() != pixels.size() * rgba_channels)
            return LiveStop::failed;
        const bench_timers::Span copying(bench_timers::Stage::rgb_copy);
        materials::apply_asked_pack_effects(
            held->rgba, order.width, order.height, order.width * rgba_channels, shade_pack
        );
        pack_pixels(held->rgba, pixels);
    }
    pack_effects = shade_pack;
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
    if (width != 0)
        materials::apply_asked_pack_effects(
            held->rgba, width, height, width * rgba_channels, pack_effects
        );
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
