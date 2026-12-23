// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "live_picture.hpp"

#include "oa/app/shell/graphics_report.hpp"
#include "oa/app/shell/render_host.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/ui/engine_settings.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <limits>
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

} // namespace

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
    const oa::ui::engine_settings::Renderer which =
        Module::legacy ? oa::ui::engine_settings::Renderer::legacy_3d
                       : oa::ui::engine_settings::Renderer::full_3d;
    bind_engine_path(oa::present::renderer::Path::live, which, hooks);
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
template LegacyTurned::Result
present_turned<LegacyTurned>(TurnedParts<LegacyTurned>&, TurnedFrame<LegacyTurned>&);

void LivePicture::rebuild_picking(
    const renderer_live_camera::Matrix& projection, const PickFacts& facts
) {
    turned([&](auto& parts) {
        using Parts = std::remove_cvref_t<decltype(parts)>;
        // Every vertex through the camera, and each block of triangles' bounds,
        // in bands on the drawing threads, which are idle while the card draws.
        // The kept ground, the same vertices while its revision is, keeps its
        // corners and its whole blocks from the frame before through the same
        // camera.
        const auto& vertices = parts.scene.vertices;
        const std::size_t ground = parts.scene.terrain_vertex_count;
        const bool ground_held = parts.scene.ground_revision != 0 &&
                                 picked_ground_revision == parts.scene.ground_revision &&
                                 picked_ground_vertices == ground &&
                                 picked_projection == projection && projected.size() >= ground;
        projected.resize(vertices.size());
        const std::size_t triangles = vertices.size() / 3;
        const std::size_t blocks = (triangles + pick_block_triangles - 1) / pick_block_triangles;
        pick_blocks.resize(blocks);
        const std::size_t first_projected = ground_held ? ground / 3 / pick_block_triangles : 0;
        const auto coordinates = Parts::ground_coordinates(parts.scene, facts.compact_coordinates);
        oa::platform::job_pool::run_bands(
            facts.pool,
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
                        vertices, coordinates, projection, first, end, projected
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
        picked_projection = projection;
        unit_bounds.begin_frame();
        for (const auto& range : parts.scene.unit_ranges) {
            if (range.unit_id == 0 || range.vertex_count == 0 ||
                range.first_vertex + range.vertex_count > projected.size() ||
                !facts.shown(facts.context, range.unit_id))
                continue;
            auto& bounds = unit_bounds.touch(range.unit_id);
            for (std::size_t index = range.first_vertex;
                 index < range.first_vertex + range.vertex_count;
                 ++index) {
                const auto& point = projected[index];
                bounds.x1 =
                    std::min(bounds.x1, static_cast<int32_t>(std::floor(point[0])) + facts.left);
                bounds.y1 =
                    std::min(bounds.y1, static_cast<int32_t>(std::floor(point[1])) + facts.top);
                bounds.x2 =
                    std::max(bounds.x2, static_cast<int32_t>(std::ceil(point[0])) + facts.left);
                bounds.y2 =
                    std::max(bounds.y2, static_cast<int32_t>(std::ceil(point[1])) + facts.top);
                triangle_units[index / 3] = range.unit_id;
            }
        }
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
            if (drawn.unit_id == 0 || !facts.shown(facts.context, drawn.unit_id))
                continue;
            auto& merged = unit_bounds.touch(drawn.unit_id);
            merged.x1 = std::min(merged.x1, bounds.x1);
            merged.y1 = std::min(merged.y1, bounds.y1);
            merged.x2 = std::max(merged.x2, bounds.x2);
            merged.y2 = std::max(merged.y2, bounds.y2);
        }
    });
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
LivePicture::ground_hit(float x, float y, float map_width, float map_height) const {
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
) const {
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
