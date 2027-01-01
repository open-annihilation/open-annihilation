// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_picture.hpp"

#include "bench_timers.hpp"
#include "live_water.hpp"
#include "sun_shadow_check.hpp"
#if OA_SELF_CHECKS
#include "renderer_proof_backend.hpp"
#endif

#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/present/photo/looks.hpp"
#include "oa/present/photo/photo_sizes.hpp"
#include "oa/ui/engine_settings.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace oa::app {

namespace {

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

#if OA_SELF_CHECKS
/// Lists the corners of a built scene as triangles of one texture, those its
/// types' models are drawn from among them.
///
/// @param scene the scene
/// @return every triangle's corners, in the order the card draws them
std::vector<renderer_live_gpu::Vertex> listed_corners(const renderer_live_scene::Scene& scene) {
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
                renderer_live_scene::card_unit_corners(
                    scene.card_types, scene.cards, unit, indices
                );
            else
                indices.assign(
                    scene.cards.indices.begin() + unit.first_index,
                    scene.cards.indices.begin() + unit.first_index + unit.index_count
                );
            for (const uint32_t index : indices)
                corners.push_back(
                    renderer_live_scene::card_vertex(scene.card_types, scene.cards, unit, index)
                );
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

/// Reduces a picture drawn with several samples a pixel to one of its size, as
/// the card reduces its own.
///
/// @param[in,out] rgba the samples, and then the picture
/// @param width the picture's size
/// @param height and rows
/// @param factor the samples along each axis of a pixel
/// @return false where the samples are not a whole picture's
bool reduce_samples(std::vector<uint8_t>& rgba, uint32_t width, uint32_t height, uint32_t factor) {
    constexpr std::size_t rgba_channels = 4;
    constexpr std::size_t rgb_channels = 3;
    constexpr uint8_t opaque = 255;
    std::vector<uint8_t> fine(rgba.size() / rgba_channels * rgb_channels);
    for (std::size_t at = 0; at < fine.size() / rgb_channels; ++at)
        std::copy_n(
            rgba.begin() + static_cast<std::ptrdiff_t>(at * rgba_channels),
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
        ))
        return false;
    rgba.assign(reduced.size() / rgb_channels * rgba_channels, opaque);
    for (std::size_t at = 0; at < reduced.size() / rgb_channels; ++at)
        std::copy_n(
            reduced.begin() + static_cast<std::ptrdiff_t>(at * rgb_channels),
            rgb_channels,
            rgba.begin() + static_cast<std::ptrdiff_t>(at * rgba_channels)
        );
    return true;
}

/// Draws a built scene by the processor, in the order it lists its triangles,
/// with the samples a card without multisampling would fit.
///
/// @param scene the scene
/// @param frame the camera, the picture's size and the samples asked for; its
///     output takes the picture
/// @param[out] supersample the samples it was drawn with along each axis
/// @return success once it does
renderer_live_gpu::Result draw_by_processor(
    const renderer_live_scene::Scene& scene,
    const TurnedFrame<FullTurned>& frame,
    uint32_t& supersample
) {
    const auto listed = listed_corners(scene);
    std::vector<renderer_proof_gpu::Vertex> vertices;
    std::vector<std::array<float, 4>> tints;
    vertices.reserve(listed.size());
    tints.reserve(listed.size());
    for (const auto& vertex : listed) {
        auto shown = vertex;
        tint_shown_shimmer(frame.water, shown);
        const float shade = shown.terrain_size > 0 ? shown.terrain_known : shown.brightness;
        vertices.push_back(
            {shown.x,
             shown.height,
             shown.z,
             std::clamp(shown.u, 0.0F, 1.0F),
             std::clamp(shown.v, 0.0F, 1.0F)}
        );
        tints.push_back(
            {shown.red * shade, shown.green * shade, shown.blue * shade, shown.opacity}
        );
    }
    const uint32_t factor = std::max<uint32_t>(
        renderer_live_gpu::fitted_sampling(
            frame.output_width, frame.output_height, frame.requested_supersample, false
        )
            .supersample,
        1
    );
    const renderer_proof::Frame drawn{
        vertices,
        scene.texture_rgba,
        scene.texture_width,
        scene.texture_height,
        frame.output_width * factor,
        frame.output_height * factor
    };
    // The projection gives a point's column and row in the picture, then its depth.
    constexpr std::size_t placed_terms = 8;
    auto projection = *frame.projection;
    for (std::size_t term = 0; term < placed_terms; ++term)
        projection[term] *= static_cast<float>(factor);
    // The three corners' shares of the opacity may add up to a little more.
    constexpr float depth_only = renderer_live_gpu::depth_only_opacity * 1.5F;
    if (renderer_proof::draw_depth(
            drawn, &projection, *frame.output_rgba, *frame.error, tints, depth_only
        ) != renderer_proof_gpu::Result::success)
        return renderer_live_gpu::Result::failed;
    supersample = factor;
    if (factor > 1 &&
        !reduce_samples(*frame.output_rgba, frame.output_width, frame.output_height, factor))
        return renderer_live_gpu::Result::failed;
    return renderer_live_gpu::Result::success;
}
#endif

} // namespace

renderer_live_gpu::DepthCue photo_depth_cue(
    const renderer_live_camera::Matrix& rows,
    const std::array<float, 3>* focus,
    int32_t blur,
    int32_t haze
) {
    // Map pixels round the focus that stay sharp, the map pixels past them
    // over which the blur grows to its widest, and those the haze thickens over.
    constexpr float sharp = 48.0F;
    constexpr float blurs_over = 400.0F;
    constexpr float hazes_over = 800.0F;
    // How much depth one map pixel along the camera's line of sight is.
    const float gradient = std::sqrt(rows[8] * rows[8] + rows[9] * rows[9] + rows[10] * rows[10]);
    const float step = std::max(gradient, 1.0e-4F);
    const bool blurred = blur > 0 && focus != nullptr;
    renderer_live_gpu::DepthCue cue;
    if (focus != nullptr)
        cue.near_depth =
            rows[8] * (*focus)[0] + rows[9] * (*focus)[1] + rows[10] * (*focus)[2] + rows[11];
    cue.focus = cue.near_depth;
    cue.range = blurred ? sharp * step : 0.0F;
    cue.max_blur = blurred ? static_cast<float>(blur) : 0.0F;
    cue.blur_scale = cue.max_blur / std::max(blurs_over * step, 1.0e-4F);
    cue.haze = static_cast<float>(haze) / 100.0F;
    const oa::present::photo::HazeField air{};
    cue.haze_red = static_cast<float>(air.red) / 255.0F;
    cue.haze_green = static_cast<float>(air.green) / 255.0F;
    cue.haze_blue = static_cast<float>(air.blue) / 255.0F;
    cue.depth_span = std::max(hazes_over * step, 1.0e-3F);
    return cue;
}

bool processor_draws_turned(const renderer_live_gpu::Context& gpu) {
#if OA_SELF_CHECKS
    const char* driver = SDL_GetCurrentVideoDriver();
    return (driver == nullptr || std::string_view(driver) == "dummy") &&
           renderer_live_gpu::opened_device(gpu) == nullptr;
#else
    static_cast<void>(gpu);
    return false;
#endif
}

bool sun_casts_shadows(
    const SunRule& rule,
    const oa::present::materials::MapLight& sun,
    const std::array<int32_t, 4>& crop
) noexcept {
    constexpr uint8_t horizon = 128;
    const bool allowed = oa::present::renderer::sun_shadows_for_frame(
                             rule.stored, rule.light_machine, rule.picture
                         ) ||
                         (rule.checked && rule.stored && !rule.light_machine);
    return allowed && sun.enabled && sun.sun_y > horizon && crop[2] > crop[0] && crop[3] > crop[1];
}

template <class Module>
typename Module::Result present_turned(TurnedParts<Module>& parts, TurnedFrame<Module>& frame) {
    typename Module::Result drawn = Module::Result::failed;
    frame.result = &drawn;
    oa::present::renderer::Hooks hooks;
    hooks.context = &parts.gpu;
    hooks.create_resources = picture_resources;
    hooks.resize = picture_resize;
    hooks.draw = &draw_turned<Module>;
    hooks.teardown = picture_teardown;
    bind_engine_path(
        oa::present::renderer::Path::live, oa::ui::engine_settings::Renderer::full_3d, hooks
    );
    // Opening the session brings the classic picture up. A turned
    // frame can be the first picture, before the card or the bands
    // have registered, so an empty classic registration stands in
    // until they do. It claims nothing and draws nothing.
    if (!oa::present::renderer::engine_session().registered(oa::present::renderer::Path::classic))
        oa::present::renderer::engine_session().add(
            oa::present::renderer::Path::classic, oa::present::renderer::Hooks{}
        );
    const uint32_t width = frame.output_width;
    const uint32_t height = frame.output_height;
    if (!oa::present::renderer::present(
            oa::present::renderer::Path::live, oa::present::renderer::View{width, height}, &frame
        ))
        return Module::Result::failed;
    return drawn;
}

template FullTurned::Result
present_turned<FullTurned>(TurnedParts<FullTurned>&, TurnedFrame<FullTurned>&);

template <class Module>
PictureDrawn<Module> LivePicture::draw_picture(
    TurnedParts<Module>& parts, const PictureOrder<Module>& order, std::string& error
) {
    namespace gpu = oa::present::gpu_world;
    using bench_timers::Span;
    using bench_timers::Stage;
    using Result = typename Module::Result;
    auto& scene = parts.scene;
    auto& inputs = *order.inputs;
    PictureDrawn<Module> drawn;
    const std::array<int32_t, 4> crop{inputs.left, inputs.top, inputs.right, inputs.bottom};
    const bool casts = sun_casts_shadows(order.sun, oa::present::materials::draw_light(), crop);
    const auto build = [&](bool again) {
        Span building(Stage::scene_build);
        // A held scene was darkened when it was built.
        const bool held = order.hold_scene && !again;
        if (!held) {
            // While the sun casts a shadow, nothing keeps its own drawn one
            // as well.
            inputs.drawn_shadows = !casts;
        }
        drawn.built = held || Module::build(inputs, scene, error);
        std::optional<SunLaid> laid;
        if (drawn.built && !held) {
            std::vector<gpu::SunCaster> casters;
            // What stands in the sun is gathered only where it casts.
            gpu::SunShadowField field;
            if (casts) {
                field = sun_shadow_field(scene, *order.frame, crop, casters);
                field.light_machine = order.sun.light_machine;
            }
            const auto started = std::chrono::steady_clock::now();
            laid.emplace();
            laid->casts = casts;
            laid->shadows =
                gpu::lay_sun_shadows(scene, field, oa::present::materials::draw_light(), casts);
            laid->microseconds = std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now() - started
            )
                                     .count();
        }
        building.stop();
        if (order.scene_ready)
            order.scene_ready(drawn.built, laid ? &*laid : nullptr, again);
        // A check asked this picture for a mask. Laying none is a failure,
        // including where the picture is not on a card.
        if (laid && casts && !laid->shadows.draw && sun_shadow_check_on())
            throw std::runtime_error("sun shadow: the frame published no mask");
    };
    build(false);

    TurnedFrame<Module> frame;
    frame.output_width = order.width;
    frame.output_height = order.height;
    frame.projection = order.projection;
    frame.output_rgba = &rgba;
    frame.error = &error;
    frame.requested_supersample = order.supersample;
    frame.water = &inputs.water;
    if (order.before_draw)
        order.before_draw(frame);
    // The pick reads only the scene's triangles, so it is rebuilt while the
    // card draws them.
    const auto rebuild = [&] {
        const Span picking(Stage::picking);
        rebuild_picking(*order.projection, order.pick);
    };
    const auto draw = [&] {
        if (order.refuse_markers_once != nullptr && *order.refuse_markers_once &&
            inputs.markers_on_card) {
            *order.refuse_markers_once = false;
            parts.gpu.markers_allowed = false;
            error = "the native check rejected optional marker resources";
            return Result::failed;
        }
        const auto models = Module::card_draws(scene.card_types, scene.cards);
        const Span drawing(Stage::gpu_total);
        if (!drawn.built)
            return Result::failed;
        frame.vertices = scene.vertices;
        frame.texture_rgba = scene.texture_rgba;
        frame.texture_width = scene.texture_width;
        frame.texture_height = scene.texture_height;
        frame.atlas_revision = scene.texture_revision;
        frame.atlas_update = &scene.atlas_update;
        // The kept ground, and the next one's share sent to the card ahead.
        frame.ground = &scene.card_ground;
        frame.models = &models;
        frame.while_drawing = rebuild;
#if OA_SELF_CHECKS
        if (order.processor_may_draw && processor_draws_turned(parts.gpu)) {
            drawn.by_processor = true;
            const auto result = draw_by_processor(scene, frame, drawn.supersample);
            rebuild();
            return result;
        }
#endif
        parts.gpu.pack_shaded = scene.shaded_ranges;
        parts.gpu.pack_shading = order.pack_shading;
        const auto result = present_turned(parts, frame);
        // A 2x2 of the samples may be the card's own multisampling.
        constexpr uint32_t multisampled = 4;
        drawn.supersample = std::max<uint32_t>(parts.gpu.actual_supersample, 1) *
                            (parts.gpu.actual_multisample == multisampled ? 2U : 1U);
        return result;
    };
    drawn.result = draw();
    // Optional marker resources can fail independently of the ordinary
    // pipeline. The same frame's triangles take their place, with no other tick.
    if (drawn.result != Result::success && inputs.markers_on_card && !parts.gpu.markers_allowed) {
        inputs.markers_on_card = false;
        build(true);
        drawn.result = draw();
    }
    return drawn;
}

template PictureDrawn<FullTurned> LivePicture::draw_picture<FullTurned>(
    TurnedParts<FullTurned>&, const PictureOrder<FullTurned>&, std::string&
);

void LivePicture::rebuild_picking(
    const renderer_live_camera::Matrix& projection, const PickFacts& facts
) {
    turned([&](auto& parts) {
        picked_projection = projection;
        pick_pending = true;
        pick_pool = facts.pool;
        pick_compact_coordinates = facts.compact_coordinates;
        pick_whole = facts.shown != nullptr;
        picked_ranges.clear();
        unit_bounds.begin_frame();
        if (facts.shown == nullptr) {
            card_bounds.clear();
            return;
        }
        // Who is seen is asked now: a later pick is of this picture.
        const auto& vertices = parts.scene.vertices;
        for (const auto& range : parts.scene.unit_ranges)
            if (range.unit_id != 0 && range.vertex_count != 0 &&
                range.first_vertex + range.vertex_count <= vertices.size() &&
                facts.shown(facts.context, range.unit_id))
                picked_ranges.push_back(
                    {range.unit_id, range.first_vertex, range.vertex_count, {}}
                );
        constexpr std::size_t band_ranges = 16;
        oa::platform::job_pool::run_bands(
            facts.pool,
            static_cast<uint32_t>((picked_ranges.size() + band_ranges - 1) / band_ranges),
            [&](uint32_t band) {
                const std::size_t first = std::size_t{band} * band_ranges;
                const std::size_t end = std::min(picked_ranges.size(), first + band_ranges);
                for (std::size_t at = first; at < end; ++at) {
                    auto& range = picked_ranges[at];
                    oa::Rect32 bounds{
                        std::numeric_limits<int32_t>::max(),
                        std::numeric_limits<int32_t>::max(),
                        std::numeric_limits<int32_t>::min(),
                        std::numeric_limits<int32_t>::min()
                    };
                    for (const auto& vertex :
                         std::span(vertices).subspan(range.first_vertex, range.vertex_count)) {
                        const auto point = renderer_live_picking::project_point(projection, vertex);
                        const auto left = static_cast<int32_t>(std::floor(point[0])) + facts.left;
                        const auto top = static_cast<int32_t>(std::floor(point[1])) + facts.top;
                        const auto right = static_cast<int32_t>(std::ceil(point[0])) + facts.left;
                        const auto bottom = static_cast<int32_t>(std::ceil(point[1])) + facts.top;
                        bounds = {
                            std::min(bounds.x1, left),
                            std::min(bounds.y1, top),
                            std::max(bounds.x2, right),
                            std::max(bounds.y2, bottom)
                        };
                    }
                    range.bounds = bounds;
                }
            }
        );
        const auto merge = [&](uint16_t unit_id, const oa::Rect32& bounds) {
            auto& merged = unit_bounds.touch(unit_id);
            merged.x1 = std::min(merged.x1, bounds.x1);
            merged.y1 = std::min(merged.y1, bounds.y1);
            merged.x2 = std::max(merged.x2, bounds.x2);
            merged.y2 = std::max(merged.y2, bounds.y2);
        };
        for (const auto& range : picked_ranges)
            merge(range.unit_id, range.bounds);
        // The models the card draws: each one's bounds over the corners it
        // draws, which the scene worked out through the same camera as these
        // vertices.
        const auto& cards = parts.scene.cards;
        card_bounds.assign(cards.units.size(), oa::Rect32{1, 1, 0, 0});
        for (std::size_t at = 0; at < cards.units.size(); ++at) {
            const auto& drawn = cards.units[at];
            if (drawn.index_count == 0)
                continue;
            const oa::Rect32 bounds{
                static_cast<int32_t>(std::floor(drawn.left)) + facts.left,
                static_cast<int32_t>(std::floor(drawn.top)) + facts.top,
                static_cast<int32_t>(std::ceil(drawn.right)) + facts.left,
                static_cast<int32_t>(std::ceil(drawn.bottom)) + facts.top
            };
            card_bounds[at] = bounds;
            if (drawn.unit_id != 0 && facts.shown(facts.context, drawn.unit_id))
                merge(drawn.unit_id, bounds);
        }
    });
}

void LivePicture::settle_picking() {
    if (!pick_pending)
        return;
    pick_pending = false;
    ++picks_projected;
    turned([&](auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        // Every vertex through the camera, and each block of triangles' bounds,
        // in bands on the drawing threads. The kept ground, the same vertices
        // while its revision is, keeps its corners and its whole blocks from
        // the last picture picked from, through the same camera.
        const auto& vertices = parts.scene.vertices;
        const std::size_t ground = parts.scene.terrain_vertex_count;
        const bool ground_held = parts.scene.ground_revision != 0 &&
                                 picked_ground_revision == parts.scene.ground_revision &&
                                 picked_ground_vertices == ground &&
                                 projected_through == picked_projection &&
                                 projected.size() >= ground;
        const std::size_t picked = pick_whole ? vertices.size() : ground;
        projected.resize(picked);
        const std::size_t triangles = picked / 3;
        const std::size_t blocks = (triangles + pick_block_triangles - 1) / pick_block_triangles;
        pick_blocks.resize(blocks);
        const std::size_t first_projected = ground_held ? ground / 3 / pick_block_triangles : 0;
        const auto coordinates = Parts::ground_coordinates(parts.scene, pick_compact_coordinates);
        oa::platform::job_pool::run_bands(
            pick_pool,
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
                    pick_blocks[block] = Parts::project_block(
                        vertices, coordinates, picked_projection, first, end, projected
                    );
                }
            }
        );
        triangle_units.resize(triangles);
        // Terrain has no unit ranges. Kept terrain therefore keeps its zero IDs.
        const std::size_t first_cleared = ground_held ? std::min(ground / 3, triangles) : 0;
        std::fill(
            triangle_units.begin() + static_cast<std::ptrdiff_t>(first_cleared),
            triangle_units.end(),
            0
        );
        picked_ground_revision = parts.scene.ground_revision;
        picked_ground_vertices = ground;
        projected_through = picked_projection;
        for (const auto& range : picked_ranges) {
            if (range.first_vertex + range.vertex_count > projected.size())
                continue;
            for (std::size_t index = range.first_vertex;
                 index < range.first_vertex + range.vertex_count;
                 ++index)
                triangle_units[index / 3] = range.unit_id;
        }
    });
}

void LivePicture::forget_picking() noexcept {
    projected.clear();
    triangle_units.clear();
    pick_blocks.clear();
    picked_ranges.clear();
    picked_ground_revision = 0;
    pick_pending = false;
}

Full3dCheck
LivePicture::check_device(RendererHost& host, SDL_GPUDevice* device, bool forced_failure) {
    // The device names the records from here, and a record or cache made on
    // another card drops; a pass cached for its interface, adapter and this
    // build skips the check.
    host.note_full_3d_device(device);
    if (host.full_3d_checked())
        return {true, {}, {}, {}};
    auto result = run_full_3d_check(device, forced_failure);
    std::cout << graphics_log_prefix << "Full 3D self-check: " << result.vertices
              << " vertices placed in " << static_cast<int>(result.milliseconds + 0.5) << " ms, "
              << (result.passed ? std::string("as the processor places them") : result.failure)
              << '\n'
              << std::flush;
    host.note_full_3d_check(result.passed);
    return result;
}

void WindowTextureRelease::operator()(SDL_Texture* texture) const noexcept {
    SDL_DestroyTexture(texture);
}

void LivePicture::drop_window_texture() noexcept {
    window = {};
}

SDL_Texture* LivePicture::window_texture(
    SDL_Renderer* renderer,
    SDL_GPUTexture* shown,
    uint32_t width,
    uint32_t height,
    std::string& error
) {
#if SDL_VERSION_ATLEAST(3, 4, 0)
    const auto* const device = SDL_GetPointerProperty(
        SDL_GetRendererProperties(renderer), SDL_PROP_RENDERER_GPU_DEVICE_POINTER, nullptr
    );
    if (shown == nullptr || device == nullptr ||
        device != turned([](const auto& parts) { return parts.gpu.shared_device; })) {
        drop_window_texture();
        error = "the window's renderer does not draw on the picture's device";
        return nullptr;
    }
    if (window.texture && window.source == shown && window.renderer == renderer &&
        window.texture->w == static_cast<int>(width) &&
        window.texture->h == static_cast<int>(height))
        return window.texture.get();
    drop_window_texture();
    // The card's own texture, drawn by the window's renderer on the device
    // it was made on: RGBA8, opaque, one texel a pixel.
    const SDL_PropertiesID properties = SDL_CreateProperties();
    SDL_SetNumberProperty(
        properties, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32
    );
    SDL_SetNumberProperty(
        properties, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_STATIC
    );
    SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, width);
    SDL_SetNumberProperty(properties, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, height);
    SDL_SetPointerProperty(properties, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, shown);
    window.texture.reset(SDL_CreateTextureWithProperties(renderer, properties));
    SDL_DestroyProperties(properties);
    if (!window.texture || !SDL_SetTextureBlendMode(window.texture.get(), SDL_BLENDMODE_NONE) ||
        !SDL_SetTextureScaleMode(window.texture.get(), SDL_SCALEMODE_NEAREST)) {
        error = std::string("the window cannot draw the card's picture: ") + SDL_GetError();
        drop_window_texture();
        return nullptr;
    }
    window.source = shown;
    window.renderer = renderer;
    return window.texture.get();
#else
    std::ignore = std::tie(renderer, shown, width, height);
    error = "the window draws the card's pictures with SDL 3.4 or later";
    return nullptr;
#endif
}

/// The place in the scene's atlas of the alpha of the texel at (u, v).
template <typename Scene>
static std::size_t texel_alpha(const Scene& scene, float u, float v) {
    const auto texel = [](float along, auto size) {
        return std::clamp(static_cast<int32_t>(along * size), 0, static_cast<int32_t>(size) - 1);
    };
    const auto column = texel(u, scene.texture_width);
    const auto row = texel(v, scene.texture_height);
    return (static_cast<std::size_t>(row) * scene.texture_width + column) * 4 + 3;
}

std::optional<std::array<int32_t, 3>>
LivePicture::ground_hit(float x, float y, float map_width, float map_height) {
    settle_picking();
    return turned([&](const auto& parts) {
        float best_depth = -std::numeric_limits<float>::infinity();
        std::optional<std::array<int32_t, 3>> result;
        constexpr float fixed_scale = 65536;
        const std::size_t block_vertices = pick_block_triangles * 3;
        for (std::size_t index = 0;
             index + 2 < parts.scene.terrain_vertex_count && index + 2 < projected.size();
             index += 3) {
            // A block none of whose triangles can hold the point is passed over.
            if (index % block_vertices == 0 && index / block_vertices < pick_blocks.size() &&
                !pick_bounds_hold(pick_blocks[index / block_vertices], x, y)) {
                index += block_vertices - 3;
                continue;
            }
            std::array<float, 3> weights{};
            float depth{};
            if (!renderer_live_camera::triangle_hit(
                    {projected[index], projected[index + 1], projected[index + 2]},
                    x,
                    y,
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
            if (world_x < 0 || world_z < 0 || world_x >= map_width || world_z >= map_height)
                continue;
            best_depth = depth;
            result = std::array{
                static_cast<int32_t>(world_x * fixed_scale),
                static_cast<int32_t>(height * fixed_scale),
                static_cast<int32_t>(world_z * fixed_scale)
            };
        }
        return result;
    });
}

uint16_t LivePicture::unit_under(
    const renderer_live_camera::Matrix& projection,
    float x,
    float y,
    const void* context,
    bool (*takes)(const void* context, uint16_t id)
) {
    settle_picking();
    return turned([&](const auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        uint16_t picked{};
        float best_depth = -std::numeric_limits<float>::infinity();
        // The models the card draws whose triangles can hold the pointer are
        // tested where their triangles fall among the frame's, as their
        // vertices would have been.
        const auto& cards = parts.scene.cards;
        std::vector<std::size_t> held;
        for (std::size_t at = 0; at < cards.units.size(); ++at) {
            const auto& drawn = cards.units[at];
            if (drawn.index_count != 0 &&
                ((!drawn.root_prefix && !drawn.bounded) ||
                 pick_bounds_hold({drawn.left, drawn.top, drawn.right, drawn.bottom}, x, y)))
                held.push_back(at);
        }
        std::size_t next_held = 0;
        const auto& m = projection;
        std::vector<uint32_t> listed_corners;
        const auto test_held = [&](std::size_t before) {
            for (; next_held < held.size() && cards.units[held[next_held]].vertex <= before;
                 ++next_held) {
                const auto& drawn = cards.units[held[next_held]];
                // Some are drawn in their types' groups, whose corners
                // card_unit_corners finds again; the rest give their
                // triangles' index words.
                const bool listed = drawn.listed;
                if (listed)
                    renderer_live_scene::card_unit_corners(
                        parts.scene.card_types, cards, drawn, listed_corners
                    );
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
                    const bool hit =
                        culled ? renderer_live_camera::triangle_hit_inside_bounds(
                                     points, x, y, weights, depth
                                 )
                               : renderer_live_camera::triangle_hit(points, x, y, weights, depth);
                    if (!hit || depth <= best_depth)
                        continue;
                    float u{}, v{}, opacity{};
                    for (std::size_t corner = 0; corner < weights.size(); ++corner) {
                        u += corners[corner].u * weights[corner];
                        v += corners[corner].v * weights[corner];
                        opacity += 1.0F * weights[corner];
                    }
                    const auto alpha_index = texel_alpha(parts.scene, u, v);
                    const auto id = drawn.unit_id;
                    if (alpha_index >= parts.scene.texture_rgba.size() ||
                        parts.scene.texture_rgba[alpha_index] * (id != 0 ? 1.0F : opacity) < 128)
                        continue;
                    if (id != 0 && !takes(context, id))
                        continue;
                    best_depth = depth;
                    picked = id;
                }
            }
        };
        const std::size_t block_vertices = pick_block_triangles * 3;
        for (std::size_t index = 0; index + 2 < projected.size(); index += 3) {
            if (next_held < held.size())
                test_held(index);
            // A block none of whose triangles can hold the pointer is passed
            // over; the models among its triangles are tested before the next.
            if (index % block_vertices == 0 && index / block_vertices < pick_blocks.size() &&
                !pick_bounds_hold(pick_blocks[index / block_vertices], x, y)) {
                index += block_vertices - 3;
                continue;
            }
            std::array<float, 3> weights{};
            float depth{};
            if (!renderer_live_camera::triangle_hit(
                    {projected[index], projected[index + 1], projected[index + 2]},
                    x,
                    y,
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
            const auto alpha_index = texel_alpha(parts.scene, u, v);
            // Smoke and translucent ground overlays do not block gameplay picks;
            // a unit is picked wherever its texels cover, a cloaked one too.
            const auto id = triangle_units[index / 3];
            if (alpha_index >= parts.scene.texture_rgba.size() ||
                parts.scene.texture_rgba[alpha_index] * (id != 0 ? 1.0F : opacity) < 128)
                continue;
            if (id != 0 && !takes(context, id))
                continue;
            best_depth = depth;
            picked = id;
        }
        test_held(std::numeric_limits<std::size_t>::max());
        return picked;
    });
}

} // namespace oa::app
