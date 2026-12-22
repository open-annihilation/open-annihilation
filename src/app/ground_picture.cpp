// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "ground_picture.hpp"
#include "oa/present/card_scene/full_terrain.hpp"
#include "renderer_legacy_gpu.hpp"
#include "renderer_live_gpu.hpp"
#include "renderer_proof_backend.hpp"
#include "renderer_proof_scene.hpp"
#include "full_3d_check.hpp"
#include "screen_size.hpp"
#include "sun_shadow_check.hpp"
#include "oa/formats/graphics_pack/names.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/app/app.hpp"
#include "oa/app/card/executor.hpp"
#include "oa/app/shell/posed_materials.hpp"
#include "oa/app/shell/renderer_picture.hpp"
#include "oa/app/shell/scaled_world.hpp"
#include "oa/app/shell/structure_ground.hpp"
#include "oa/present/renderer.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <numeric>
#include <ostream>
#include <stdexcept>
#include <utility>
#include <vector>

namespace oa::app {
namespace {

namespace seam = oa::present::renderer;
const Options* sun_shadow_options = nullptr;
namespace graphics = oa::ui::engine_settings;
using graphics::Renderer;
constexpr uint32_t edge = oa::present::gpu_world::tile_edge;
constexpr uint32_t channels = 4;
constexpr uint32_t texture_limit = GroundView::texture_limit;

/// Expand one cached tile into a page or into its part of a larger texture.
void write_tile(const GroundView& ground, std::size_t index, uint8_t* target, uint32_t pitch) {
    const auto* source = ground.tiles[index];
    for (uint32_t row = 0; row < edge; ++row) {
        auto* pixel = target + row * pitch;
        for (uint32_t column = 0; column < edge; ++column) {
            const uint32_t colour = ground.colour(*source++);
            *pixel++ = static_cast<uint8_t>(colour >> 16);
            *pixel++ = static_cast<uint8_t>(colour >> 8);
            *pixel++ = static_cast<uint8_t>(colour);
            *pixel++ = 255;
        }
    }
}

/// Expand the game's opaque tiles once, keeping their dithered palette colours.
std::vector<uint8_t> ground_pixels(const GroundView& ground) {
    std::vector<uint8_t> atlas(static_cast<std::size_t>(ground.width) * ground.height * channels);
    std::size_t index = 0;
    for (uint32_t y = 0; y < ground.height; y += edge)
        for (uint32_t x = 0; x < ground.width; x += edge)
            write_tile(
                ground,
                index++,
                atlas.data() + (y * ground.width + x) * channels,
                ground.width * channels
            );
    return atlas;
}

/// Draw one covering page with the classic Full terrain sampler.
void card_ground(card::Executor& executor, const GroundView& ground) {
    const auto atlas = ground_pixels(ground);
    const auto page = executor.create_page({ground.width, ground.height});
    if (!page.value ||
        !executor.update_page(page, 0, nullptr, atlas.data(), ground.width * channels))
        throw std::runtime_error(executor.error());
    const auto layout = oa::present::gpu_world::plan_terrain_picture(
        ground.width / edge, ground.height / edge, 1, texture_limit
    );
    card::CardFrame frame;
    const auto* window = ground.window;
    const full_terrain::TerrainView view{
        .camera_x = window ? static_cast<int32_t>(window->x) : 0,
        .camera_y = window ? static_cast<int32_t>(window->y) : 0,
        .width = window ? window->width : ground.width,
        .height = window ? window->height : ground.height
    };
    const card::Rect clip{
        0, 0, static_cast<int32_t>(view.width), static_cast<int32_t>(view.height)
    };
    const auto plan = full_terrain::plan_terrain_draw(view.scale, false);
    const auto quads = full_terrain::append_terrain_picture(
        frame, layout, std::array{page}, view, plan.passes.front(), {}, &clip
    );
    if (quads != 1)
        throw std::runtime_error("The ground did not cover the view.");
    if (!executor.execute(frame, nullptr))
        throw std::runtime_error(executor.error());
}

/// Write a tightly packed ARGB cutout to its page or atlas rectangle.
void write_sprite(const GroundMaterial& sprite, uint8_t* target, uint32_t pitch) {
    if (sprite.pixels.size() != static_cast<std::size_t>(sprite.width) * sprite.height)
        throw std::runtime_error("Incomplete picture material.");
    if (!SDL_ConvertPixels(
            static_cast<int>(sprite.width),
            static_cast<int>(sprite.height),
            SDL_PIXELFORMAT_ARGB8888,
            sprite.pixels.data(),
            static_cast<int>(sprite.width * channels),
            SDL_PIXELFORMAT_RGBA32,
            target,
            static_cast<int>(pitch * channels)
        ))
        throw_present_error("SDL_ConvertPixels");
}

/// Synchronous card access between packed, destination-dependent operations.
struct ClassicCard {
    SDL_Renderer* device{};
    card::Executor executor{};
    std::vector<uint8_t> rgba{};

    explicit ClassicCard(SDL_Renderer* renderer) : device(renderer) {
        if (!executor.open(device, texture_limit))
            throw std::runtime_error(executor.error());
    }

    void place(const GroundMaterial& sprite) {
        rgba.resize(static_cast<std::size_t>(sprite.width) * sprite.height * channels);
        write_sprite(sprite, rgba.data(), sprite.width);
        const auto page = executor.create_page({sprite.width, sprite.height});
        if (!page.value ||
            !executor.update_page(page, 0, nullptr, rgba.data(), sprite.width * channels))
            throw std::runtime_error(executor.error());
        card::CardFrame frame;
        card::append_quad(
            frame,
            static_cast<float>(sprite.left),
            static_cast<float>(sprite.top),
            static_cast<float>(sprite.width),
            static_cast<float>(sprite.height),
            0,
            0,
            1,
            1,
            {}
        );
        card::Batch batch;
        batch.page = page;
        batch.blend = card::Blend::alpha;
        batch.index_count = static_cast<uint32_t>(frame.indices.size());
        frame.batches.push_back(batch);
        if (!executor.execute(frame, nullptr))
            throw std::runtime_error(executor.error());
        if (!SDL_FlushRenderer(device))
            throw_present_error("SDL_FlushRenderer");
        executor.destroy_page(page);
    }
};

/// The path of a picture the graphics card drew. The processor draws every other.
constexpr std::string_view card_path = "live GPU";

/// Hold the selected picture and its offscreen target through one submission.
struct LiveCounts {
    std::size_t standing{}, triangles{};
};

struct Picture {
    Renderer mode{};
    std::span<uint32_t> pixels{};
    std::string_view path{};
    LiveCounts live{};
};

/// Draw the classic layers or place the desktop over the live readback.
void compose(
    Picture& picture,
    const seam::Scene& scene,
    bool turned,
    std::span<const GroundLabel> labels = {}
) {
    const auto& ground = *static_cast<const GroundView*>(scene.prepared);
    const int width = static_cast<int>(scene.view.width);
    const int height = static_cast<int>(scene.view.height);
    const int stride = width * static_cast<int>(channels);
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_CreateSurfaceFrom(
            width, height, SDL_PIXELFORMAT_ARGB8888, picture.pixels.data(), stride
        ),
        SDL_DestroySurface
    );
    if (!surface)
        throw_present_error("SDL_CreateSurfaceFrom");
    std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> device(
        SDL_CreateSoftwareRenderer(surface.get()), SDL_DestroyRenderer
    );
    if (!device)
        throw_present_error("SDL_CreateSoftwareRenderer");
    const auto layer = [&](std::span<const uint32_t> source, SDL_BlendMode blend) {
        TiledTexture texture;
        texture.ensure(device.get(), SDL_PIXELFORMAT_ARGB8888, width, height, texture_limit, blend);
        texture.update(reinterpret_cast<const uint8_t*>(source.data()), stride, channels);
        draw_one_to_one(device.get(), texture, nullptr, nullptr, SDL_SCALEMODE_NEAREST);
    };
    if (!labels.empty()) {
        ClassicCard card{device.get()};
        for (const auto& label : labels)
            card.place(label.picture);
    }
    if (!turned) {
        if (picture.mode == Renderer::hardware_2d) {
            std::vector<uint32_t> source(picture.pixels.size());
            ground.software(ground.context, source);
            layer(source, SDL_BLENDMODE_NONE);
            picture.path = "SDL software texture";
        } else {
            ClassicCard card{device.get()};
            card_ground(card.executor, ground);
            if (!SDL_FlushRenderer(device.get()))
                throw_present_error("SDL_FlushRenderer");
            if (ground.finish)
                ground.finish(
                    ground.context,
                    picture.pixels,
                    {.context = &card, .place = [](void* context, const GroundMaterial& sprite) {
                         static_cast<ClassicCard*>(context)->place(sprite);
                     }}
                );
            picture.path = "SDL software card executor";
        }
    }
    if (ground.window)
        layer(ground.window->overlay, SDL_BLENDMODE_BLEND);
    if (!SDL_FlushRenderer(device.get()))
        throw_present_error("SDL_FlushRenderer");
}

/// Present a 1:1 picture without creating a window, using SDL's offscreen driver.
void classic(void* context, const seam::Scene& scene) {
    auto& picture = *static_cast<Picture*>(context);
    const auto& ground = *static_cast<const GroundView*>(scene.prepared);
    if (picture.mode == Renderer::software) {
        ground.software(ground.context, picture.pixels);
        if (ground.window) {
            const auto overlay = ground.window->overlay;
            for (std::size_t i = 0; i < overlay.size(); ++i)
                if (overlay[i] >> 24)
                    picture.pixels[i] = overlay[i];
        }
        picture.path = "software";
        return;
    }
    compose(picture, scene, false);
}

namespace camera = renderer_live_camera;
namespace proof = renderer_proof;
using renderer_proof_gpu::Result;

/// Submit the same world corners to either live device.
template <class Context, class Vertex, class Render>
Result submit_live(
    const proof::Frame& frame,
    const camera::Matrix& matrix,
    Render render,
    std::vector<uint8_t>& pixels,
    std::string& error,
    std::span<const float> brightness
) {
    Context device;
    std::vector<Vertex> vertices;
    vertices.reserve(frame.vertices.size());
    for (std::size_t index = 0; index < frame.vertices.size(); ++index) {
        const auto& v = frame.vertices[index];
        Vertex vertex{v.x, v.height, v.z, v.u, v.v};
        if (index < brightness.size())
            vertex.brightness = brightness[index];
        vertices.push_back(vertex);
    }
    return render(
        device,
        vertices,
        frame.texture,
        frame.texture_width,
        frame.texture_height,
        1,
        frame.width,
        frame.height,
        matrix,
        pixels,
        error,
        1,
        nullptr,
        nullptr,
        nullptr,
        {},
        nullptr,
        nullptr,
        nullptr
    );
}

/// Initialise only video for the offscreen GPU call and drop that reference on return.
struct Video {
    bool ready{SDL_InitSubSystem(SDL_INIT_VIDEO)};

    ~Video() {
        if (ready)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
};

/// Resolve packed blends and sight on the painted map before lifting the mesh.
/// Outside the recorded viewport there is no sight information.
/// `turned` projects bodies the classic window would drop. Null keeps that cull.
void shade_playfield(
    const GroundView& ground,
    std::vector<uint8_t>& atlas,
    std::vector<GroundMaterial>& cutouts,
    std::vector<GroundLabel>& labels,
    std::vector<PosedLayer>& posed,
    const camera::Matrix* turned
) {
    const auto& w = *ground.window;
    const int pitch = static_cast<int>(w.screen_width * channels);
    const int row = static_cast<int>(ground.width * channels);
    const int width = static_cast<int>(w.width);
    const int height = static_cast<int>(w.height);
    auto* origin = atlas.data() + (w.y * ground.width + w.x) * channels;
    std::vector<uint32_t> pixels(w.overlay.size());
    if (!SDL_ConvertPixels(
            width,
            height,
            SDL_PIXELFORMAT_RGBA32,
            origin,
            row,
            SDL_PIXELFORMAT_ARGB8888,
            pixels.data(),
            pitch
        ))
        throw_present_error("SDL_ConvertPixels");
    ground.finish(
        ground.context,
        pixels,
        {
            .standing = &cutouts,
            .labels = &labels,
            .posed = &posed,
            .turned = turned,
            .turned_origin_x = static_cast<float>(w.x),
            .turned_origin_y = static_cast<float>(w.y),
        }
    );
    std::fill(atlas.begin(), atlas.end(), 0);
    if (!SDL_ConvertPixels(
            width,
            height,
            SDL_PIXELFORMAT_ARGB8888,
            pixels.data(),
            pitch,
            SDL_PIXELFORMAT_RGBA32,
            origin,
            row
        ))
        throw_present_error("SDL_ConvertPixels");
}

/// Turn the painted ground around the centre of the classic crop.
void live(void* context, const seam::Scene& scene) {
    auto& picture = *static_cast<Picture*>(context);
    const auto& ground = *static_cast<const GroundView*>(scene.prepared);
    constexpr uint32_t cell = edge / oa::formats::tnt::layout::attribute_cells_per_tile_edge;
    if (!ground.columns || ground.heights.empty() || ground.heights.size() % ground.columns)
        throw std::runtime_error("Missing terrain heights.");
    const auto rows = static_cast<uint32_t>(ground.heights.size() / ground.columns);
    // Painted row y shows the world row whose height still reaches it.
    const auto sample_crop = [&](float sx, float sy) {
        const auto px = ground.left + static_cast<uint32_t>(std::max(0.F, sx));
        const auto py = ground.top + static_cast<uint32_t>(std::max(0.F, sy));
        const auto column = std::min(px / cell, ground.columns - 1);
        const auto row = std::min(py / cell, rows - 1);
        return static_cast<float>(
            ground.heights[static_cast<std::size_t>(row) * ground.columns + column]
        );
    };
    const auto terrain_at = [&](uint32_t x, uint32_t y) {
        return structure_ground::painted_row_height(
            static_cast<float>(x), static_cast<float>(y), static_cast<float>(cell), sample_crop
        );
    };
    auto atlas = ground_pixels(ground);
    const auto* window = ground.window;
    std::vector<GroundMaterial> cutouts;
    std::vector<GroundLabel> labels;
    std::vector<PosedLayer> posed;
    std::vector<GroundPlot> foundations;
    camera::Matrix cull_matrix{};
    const camera::Matrix* cull = nullptr;
    if (window && ground.live_camera) {
        const float half_x = static_cast<float>(window->width) / 2;
        const float half_y = static_cast<float>(window->height) / 2;
        const float focus_x = half_x + static_cast<float>(window->x);
        const float focus_y = half_y + static_cast<float>(window->y);
        const float focus_height =
            terrain_at(static_cast<uint32_t>(focus_x), static_cast<uint32_t>(focus_y));
        const auto aimed = aimed_camera(ground.live_camera, window);
        const camera::PlacedAim placed{
            .yaw = aimed.yaw,
            .pitch = aimed.pitch,
            .zoom = aimed.zoom,
            .focus_dx = aimed.focus_dx,
            .focus_dz = aimed.focus_dz,
            .unlocked = aimed.unlocked,
            .centre_x = focus_x,
            .centre_y = focus_y,
            .height = focus_height,
            .screen_x = half_x,
            .screen_y = half_y,
        };
        if (!camera::project_placed(placed, camera::view_from(placed), cull_matrix))
            throw std::runtime_error("Invalid terrain camera.");
        cull = &cull_matrix;
    }
    if (window)
        shade_playfield(ground, atlas, cutouts, labels, posed, cull);
    if (ground.world && ground.profile) {
        auto models = posed_materials(*ground.world, *ground.profile, posed);
        foundations = std::move(models.foundations);
        cutouts.insert(
            cutouts.begin(),
            std::make_move_iterator(models.materials.begin()),
            std::make_move_iterator(models.materials.end())
        );
    }
    if (window) {
        const float origin_x = static_cast<float>(window->x);
        const float origin_y = static_cast<float>(window->y);
        for (auto& plot : foundations) {
            // The grid is painted rows. The base is stored as world rows, and
            // the levelled ground draws that row at half its own height up.
            const float painted = plot.height * 0.5F;
            plot.left += origin_x;
            plot.right += origin_x;
            plot.top += origin_y - painted;
            plot.bottom += origin_y - painted;
        }
    }
    std::vector<std::size_t> plot_index(foundations.size());
    std::iota(plot_index.begin(), plot_index.end(), std::size_t{0});
    constexpr float ground_separation = 0.1F;
    const auto elevation = [&](uint32_t x, uint32_t y) {
        const float raw = terrain_at(x, y);
        if (foundations.empty())
            return raw;
        // The vertex is its own centre: the mesh is a grid, not a cut triangle.
        const auto levelled = structure_ground::levelled_ground(
            static_cast<float>(x),
            static_cast<float>(y),
            static_cast<float>(x),
            static_cast<float>(y),
            raw,
            std::span<const GroundPlot>{foundations},
            std::span<const std::size_t>{plot_index},
            static_cast<float>(cell),
            ground_separation,
            0.0F
        );
        return levelled.height;
    };
    // The screen can fill the ground page. Materials occupy additional rows below it.
    constexpr auto atlas_limit =
        std::min(renderer_legacy_gpu::largest_edge, renderer_live_gpu::largest_edge);
    renderer_proof_scene::AtlasShelf shelf{ground.width, atlas_limit, ground.height};
    std::vector<renderer_proof_scene::AtlasRect> materials;
    for (const auto& sprite : cutouts) {
        materials.push_back(shelf.place(sprite.width, sprite.height));
    }
    const auto atlas_height = shelf.y + shelf.row_height;
    atlas.resize(static_cast<std::size_t>(ground.width) * atlas_height * channels);
    std::vector<renderer_proof_gpu::Vertex> vertices;
    renderer_proof_scene::append_ground(
        vertices, ground.width, ground.height, cell, ground.width, atlas_height, elevation
    );

    struct CutoutSpan {
        std::size_t begin{};
        std::size_t end{};
        bool standing{};
    };

    std::vector<CutoutSpan> cutout_spans;
    for (std::size_t i = 0; i < cutouts.size(); ++i) {
        const auto& sprite = cutouts[i];
        const auto rect = materials[i];
        write_sprite(
            sprite, atlas.data() + (rect.y * ground.width + rect.x) * channels, ground.width
        );
        const std::size_t began = vertices.size();
        if (!sprite.triangles.empty()) {
            if (sprite.triangles.size() % 3)
                throw std::runtime_error("Incomplete model face.");
            for (const auto& point : sprite.triangles)
                vertices.push_back(
                    {point.x + static_cast<float>(window->x),
                     point.elevation,
                     point.z + static_cast<float>(window->y),
                     (point.u + static_cast<float>(rect.x)) / static_cast<float>(ground.width),
                     (point.v + static_cast<float>(rect.y)) / static_cast<float>(atlas_height)}
                );
            picture.live.triangles += sprite.triangles.size() / 3;
            cutout_spans.push_back({began, vertices.size(), false});
            continue;
        }
        ++picture.live.standing;
        renderer_proof_scene::append_cutout(
            vertices,
            rect,
            static_cast<float>(window->x) + static_cast<float>(sprite.left),
            static_cast<float>(window->y) + static_cast<float>(sprite.top),
            static_cast<float>(window->y) + static_cast<float>(sprite.foot),
            static_cast<float>(sprite.elevation),
            ground.width,
            atlas_height
        );
        cutout_spans.push_back({began, vertices.size(), true});
    }
    namespace gpu = oa::present::gpu_world;
    namespace materials_pack = oa::present::materials;
    std::vector<float> brightness(vertices.size(), 1.0F);
    gpu::SunShadowLaid laid;
    const bool checking_shadows = sun_shadow_check_on();
    const Options* options = sun_shadow_options;
    std::string map_key;
    const bool named =
        options != nullptr &&
        oa::formats::graphics_pack::canonical_archive_name(options->terrain_map, map_key);
    if (checking_shadows && named && options->user_folder)
        sun_shadow_write_pack(sun_shadow_pack_folder(*options->user_folder), map_key);
    std::unique_ptr<materials_pack::Lookup> lookup;
    if (options != nullptr && options->user_folder) {
        const auto graphics =
            *options->user_folder /
            std::filesystem::path(std::string(package_install::oagfx::graphics_folder_name));
        std::vector<std::filesystem::path> folders;
        std::error_code failed;
        auto cursor = std::filesystem::directory_iterator(graphics, failed);
        const std::filesystem::directory_iterator end;
        for (; !failed && cursor != end; cursor.increment(failed)) {
            std::error_code kind;
            const auto manifest = cursor->path() / "oagfx.yaml";
            if (!std::filesystem::is_regular_file(manifest, kind) || kind)
                continue;
            folders.push_back(cursor->path());
        }
        std::sort(folders.begin(), folders.end());
        if (!folders.empty()) {
            std::string error;
            lookup = materials_pack::lookup_from_installed_folders(
                folders, true, oa::platform::game_in_play().id, error
            );
        }
    }
    materials_pack::MapLight light{};
    bool asked = false;
    if (lookup != nullptr && named) {
        const auto sun = lookup->sun(map_key);
        if (sun.present) {
            light.enabled = true;
            light.sun_x = sun.x;
            light.sun_y = sun.y;
            light.sun_z = sun.z;
        }
    }
    if (!light.enabled) {
        materials_pack::clear_draw_light();
        gpu::release_sun_shadow_card();
    } else {
        materials_pack::bind_draw_light(light);
        const auto desktop = desktop_size(*options);
        const auto start = start_inputs(*options, desktop);
        const auto settings = start_settings(*options, desktop);
        const auto caps = graphics::renderer_info(picture.mode).can;
        const bool enabled =
            seam::sun_shadows_for_frame(settings.sun_shadows, start.light_machine, caps) ||
            (checking_shadows && settings.sun_shadows && !start.light_machine);
        asked = enabled;
        std::vector<gpu::SunCaster> casters;
        for (const auto& span : cutout_spans) {
            if (span.end <= span.begin)
                continue;
            if (static_cast<int32_t>(casters.size()) >= gpu::sun_shadow_caster_limit)
                break;
            float min_x = vertices[span.begin].x;
            float min_y = vertices[span.begin].height;
            float min_z = vertices[span.begin].z;
            float max_x = min_x;
            float max_y = min_y;
            float max_z = min_z;
            for (std::size_t index = span.begin; index < span.end; ++index) {
                min_x = std::min(min_x, vertices[index].x);
                min_y = std::min(min_y, vertices[index].height);
                min_z = std::min(min_z, vertices[index].z);
                max_x = std::max(max_x, vertices[index].x);
                max_y = std::max(max_y, vertices[index].height);
                max_z = std::max(max_z, vertices[index].z);
            }
            gpu::SunCaster box;
            box.x0 = static_cast<int32_t>(std::floor(min_x));
            box.y0 = static_cast<int32_t>(std::floor(min_y));
            box.z0 = static_cast<int32_t>(std::floor(min_z));
            box.x1 = static_cast<int32_t>(std::floor(max_x)) + 1;
            box.y1 = static_cast<int32_t>(std::floor(max_y)) + 1;
            box.z1 = static_cast<int32_t>(std::floor(max_z)) + 1;
            casters.push_back(box);
        }
        gpu::SunShadowField field;
        field.left = 0;
        field.top = 0;
        field.right = static_cast<int32_t>(ground.width);
        field.bottom = static_cast<int32_t>(ground.height);
        field.cell = static_cast<int32_t>(cell);
        field.height_origin_x = -static_cast<int32_t>(ground.left);
        field.height_origin_z = -static_cast<int32_t>(ground.top);
        field.height_columns = static_cast<int32_t>(ground.columns);
        field.height_rows = static_cast<int32_t>(rows);
        field.heights = ground.heights;
        field.casters = casters;
        if (enabled)
            laid = gpu::lay_sun_shadows(field, true);
        else
            gpu::release_sun_shadow_card();
        if (laid.draw) {
            for (std::size_t index = 0; index < vertices.size(); ++index) {
                const auto& vertex = vertices[index];
                const auto covered = gpu::sun_shadow_receiver(
                    light,
                    laid.casters,
                    laid.grid,
                    laid.mask,
                    static_cast<int32_t>(std::lround(vertex.x)),
                    static_cast<int32_t>(std::lround(vertex.height)),
                    static_cast<int32_t>(std::lround(vertex.z))
                );
                brightness[index] = gpu::brightness_in_sun_shadow(1.0F, covered, true);
            }
        }
    }
    if (checking_shadows) {
        int model_brightness = 255;
        int sprite_brightness = 255;
        bool saw_model = false;
        bool saw_sprite = false;
        for (const auto& span : cutout_spans) {
            if (span.end <= span.begin)
                continue;
            const int byte = sun_shadow_brightness_byte(brightness[span.begin]);
            if (span.standing && !saw_sprite) {
                sprite_brightness = byte;
                saw_sprite = true;
            }
            if (!span.standing && !saw_model) {
                model_brightness = byte;
                saw_model = true;
            }
        }
        int mask = 255;
        for (const auto byte : laid.mask) {
            if (byte < mask)
                mask = byte;
        }
        std::cout << "sun shadow kingdoms: draw " << (laid.draw ? 1 : 0) << " cell "
                  << laid.grid.cell << " columns " << laid.grid.columns << " rows "
                  << laid.grid.rows << " casters " << laid.casters.size() << " mask " << mask
                  << " brightness " << model_brightness << " sprite " << sprite_brightness << '\n';
        if (asked && !laid.draw)
            throw std::runtime_error("sun shadow: the kingdoms frame published no mask");
    }
    const std::span<const float> shaded =
        laid.draw ? std::span<const float>{brightness} : std::span<const float>{};
    const proof::Frame frame{
        vertices,
        atlas,
        ground.width,
        atlas_height,
        window ? window->width : ground.width,
        window ? window->height : ground.height
    };
    const float x = static_cast<float>(frame.width) / 2;
    const float y = static_cast<float>(frame.height) / 2;
    const float centre_x = x + static_cast<float>(window ? window->x : 0);
    const float centre_y = y + static_cast<float>(window ? window->y : 0);
    const float height =
        elevation(static_cast<uint32_t>(centre_x), static_cast<uint32_t>(centre_y));
    // A small orbit keeps the playfield edges in view on the narrow desktop.
    // Pull in far enough that the rotated corners still have terrain and sight.
    const auto aimed = aimed_camera(ground.live_camera, window);
    const camera::PlacedAim placed{
        .yaw = aimed.yaw,
        .pitch = aimed.pitch,
        .zoom = aimed.zoom,
        .focus_dx = aimed.focus_dx,
        .focus_dz = aimed.focus_dz,
        .unlocked = aimed.unlocked,
        .centre_x = centre_x,
        .centre_y = centre_y,
        .height = height,
        .screen_x = x,
        .screen_y = y,
    };
    const camera::View view = camera::view_from(placed);
    camera::Matrix matrix{};
    if (!camera::project_placed(placed, view, matrix))
        throw std::runtime_error("Invalid terrain camera.");
    float focus_x{}, focus_z{};
    constexpr float focus_tolerance = 0.01F;
    if (!camera::world_at_height(matrix, x, y, height, focus_x, focus_z) ||
        std::abs(focus_x - view.focus_x) > focus_tolerance ||
        std::abs(focus_z - view.focus_z) > focus_tolerance)
        throw std::runtime_error("The turned camera lost its focus.");

    std::vector<uint8_t> rgba;
    std::string error;
    Video video;
    auto result = Result::unavailable;
    if (video.ready) {
        if (picture.mode == Renderer::full_3d)
            result = submit_live<renderer_live_gpu::Context, renderer_live_gpu::Vertex>(
                frame, matrix, renderer_live_gpu::render, rgba, error, shaded
            );
        else
            result = submit_live<renderer_legacy_gpu::Context, renderer_legacy_gpu::Vertex>(
                frame, matrix, renderer_legacy_gpu::render, rgba, error, shaded
            );
    }
    if (result == Result::unavailable) {
#if OA_SELF_CHECKS
        result = proof::draw_depth(frame, &matrix, rgba, error, shaded);
        picture.path = "CPU depth fallback";
#endif
    } else {
        picture.path = card_path;
    }
    if (result != Result::success ||
        rgba.size() != static_cast<std::size_t>(frame.width) * frame.height * channels)
        throw std::runtime_error("The turned ground could not be drawn: " + error);
    if (!SDL_ConvertPixels(
            static_cast<int>(frame.width),
            static_cast<int>(frame.height),
            SDL_PIXELFORMAT_RGBA32,
            rgba.data(),
            static_cast<int>(frame.width * channels),
            SDL_PIXELFORMAT_ARGB8888,
            picture.pixels.data(),
            static_cast<int>(scene.view.width * channels)
        ))
        throw_present_error("SDL_ConvertPixels");
    if (window) {
        // Move the anchor with its unit but retain the label's pixel size and orientation.
        for (auto& label : labels) {
            const auto map_x = label.x - static_cast<int32_t>(ground.left);
            const auto map_z = label.z - static_cast<int32_t>(ground.top);
            const auto [column, row] = camera::screen_point(
                matrix,
                static_cast<float>(map_x),
                static_cast<float>(label.elevation),
                static_cast<float>(map_z)
            );
            label.picture.left += column - (map_x - static_cast<int32_t>(window->x));
            label.picture.top +=
                row - (map_z - (label.elevation >> 1) - static_cast<int32_t>(window->y));
        }
        compose(picture, scene, true, labels);
    }
}

/// Run one picture in a local session so no registration outlives the borrowed tiles.
std::string_view draw(
    const GroundView& ground,
    Renderer mode,
    std::span<uint32_t> pixels,
    bool turned = false,
    LiveCounts* counts = nullptr
) {
    Picture picture{mode, pixels};
    seam::Session session;
    const seam::View view =
        ground.window ? seam::View{ground.window->screen_width, ground.window->screen_height}
                      : seam::View{ground.width, ground.height};
    seam::Hooks hooks{.context = &picture, .draw = classic};
    auto setting = seam::Setting::none;
    if (picture_path(mode) == seam::Path::classic) {
        bind_picture(session, mode, hooks);
        if (mode == Renderer::hardware_2d)
            setting = seam::Setting::uses_card;
    } else {
        // Both 3D pictures use the card executor at the classic angle.
        hooks.capabilities = [](void* state) {
            return graphics::renderer_info(static_cast<Picture*>(state)->mode).can;
        };
        session.add(seam::Path::classic, hooks);
        setting = seam::Setting::draws_on_card;
    }
    auto path = seam::Path::classic;
    const bool turn = live_turn(turned, ground.live_camera);
    if (turn) {
        if (picture_path(mode) != seam::Path::live)
            throw std::runtime_error("The turned terrain needs a 3D renderer.");
        bind_picture(session, mode, {.context = &picture, .draw = live});
        path = seam::Path::live;
        setting = seam::Setting::turned_view;
    }
    if (!session.open(view) || !session.admit(path, setting))
        throw std::runtime_error("Could not start the terrain renderer.");
    session.draw({session.drawing(), view, &ground});
    session.close();
    if (picture.path.empty())
        throw std::runtime_error("No terrain picture was drawn.");
    if (counts)
        *counts = picture.live;
    return picture.path;
}

/// One Full 3D device check for this process. A dummy video driver is not a device.
bool probe_cached() {
    static int cached = 0;
    if (cached != 0)
        return cached > 0;
    cached = -1;
    const bool opened = SDL_WasInit(SDL_INIT_VIDEO) == 0;
    if (opened && !SDL_InitSubSystem(SDL_INIT_VIDEO))
        return false;
    const char* driver = SDL_GetCurrentVideoDriver();
    const bool dummy = driver != nullptr && std::strcmp(driver, "dummy") == 0;
    if (dummy) {
        if (opened)
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return false;
    }
    SDL_GPUDevice* device =
        SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, false, nullptr);
    bool passed = false;
    if (device != nullptr) {
        passed = run_full_3d_check(device, false).passed;
        SDL_DestroyGPUDevice(device);
    }
    if (opened)
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    if (passed)
        cached = 1;
    return passed;
}

/// Compare the whole opaque battlefield at native scale. There is no cursor to omit.
void present_ground(
    void* context, const GroundView& ground, std::span<uint32_t> pixels, std::ostream& report
) {
    const auto& options = *static_cast<const Options*>(context);
    if (!ground.software || !ground.width || !ground.height || ground.width > texture_limit ||
        ground.height > texture_limit ||
        (!ground.window && pixels.size() != ground.width * ground.height))
        throw std::runtime_error("Invalid ground view.");
    if (ground.tiles.empty()) {
        if (options.renderer != Renderer::hardware_2d || options.check_renderer_ladder ||
            options.check_live_renderer || ground.window)
            throw std::runtime_error("Expected a complete desktop texture.");
    } else if (
        !ground.colour || ground.width % edge || ground.height % edge ||
        ground.tiles.size() != (ground.width / edge) * (ground.height / edge)
    ) {
        throw std::runtime_error("Invalid ground tiles.");
    }
    if (const auto* w = ground.window) {
        if (!ground.finish || !w->width || !w->height || w->x >= edge || w->y >= edge ||
            w->width > w->screen_width || w->height > w->screen_height ||
            w->screen_width > texture_limit || w->screen_height > texture_limit ||
            w->width + w->x > ground.width || w->height + w->y > ground.height ||
            pixels.size() != w->screen_width * w->screen_height ||
            w->overlay.size() != pixels.size())
            throw std::runtime_error("Invalid battlefield viewport.");
    }
    const Options* previous_sun = sun_shadow_options;
    sun_shadow_options = &options;

    struct RestoreSunOptions {
        const Options* previous;

        ~RestoreSunOptions() { sun_shadow_options = previous; }
    } restore_sun{previous_sun};

    const bool turned = options.check_live_renderer;
    bool device_passed = true;
    const bool graphics = !options.fail_full_3d_check;
    const bool camera_on = live_turn(false, ground.live_camera);
    if (should_probe(turned, camera_on, graphics))
        device_passed = probe_cached();
    const auto decision = turned_decision({
        .diagnostic = turned,
        .graphics = graphics,
        .camera_turned = camera_on,
        .device_passed = device_passed,
    });
    const GroundView shown = shown_view(ground, decision.classic, decision.refused);
    const int software = static_cast<int>(Renderer::software);
    const int full = static_cast<int>(Renderer::full_3d);
    const bool chosen = options.renderer.has_value();
    const int chosen_kind = static_cast<int>(options.renderer.value_or(Renderer::software));
    const auto mode = static_cast<Renderer>(
        draw_mode_kind(decision.classic, chosen, chosen_kind, turned, software, full)
    );
    const bool mesh = live_turn(turned, shown.live_camera);
    LiveCounts counts{};
    const auto path = draw(shown, mode, pixels, mesh, &counts);
    // A 3D renderer's picture the processor drew is only shown by the card, as
    // Hardware 2D's is.
    if (ground.drawn != nullptr)
        *ground.drawn = graphics::renderer_info(mode).can.draws_on_card && path != card_path
                            ? Renderer::hardware_2d
                            : mode;
    if (options.renderer || options.check_renderer_ladder || turned)
        report << "Renderer: " << graphics::renderer_text(mode) << " (" << path << ")\n";
    if (!options.check_renderer_ladder && !turned)
        return;
    // The comparison pictures stay on the classic projection. The battle
    // camera would otherwise make Software try to draw the turned mesh.
    GroundView classic_view = ground;
    classic_view.live_camera = nullptr;
    std::vector<uint32_t> reference(pixels.size());
    draw(classic_view, Renderer::software, reference);
    std::vector<uint32_t> check(pixels.size());
    if (turned) {
        if (draw(ground, mode, check, true) != path ||
            !std::equal(check.begin(), check.end(), pixels.begin()) ||
            std::equal(reference.begin(), reference.end(), pixels.begin()) ||
            std::all_of(pixels.begin(), pixels.end(), [&](uint32_t pixel) {
                return pixel == pixels.front();
            }))
            throw std::runtime_error("The turned terrain is empty, unchanged or unstable.");
        if (ground.window) {
            report << "Standing pictures: " << counts.standing << ".\n";
            if (counts.triangles)
                report << "Posed triangles: " << counts.triangles << ".\n";
            const auto overlay = ground.window->overlay;
            for (std::size_t i = 0; i < overlay.size(); ++i)
                if ((overlay[i] >> 24) && reference[i] != pixels[i])
                    throw std::runtime_error("The desktop moved with the camera.");
        }
        report << "Turned terrain: stable at the same focus.\n";
    }
    for (const auto candidate : graphics::renderers) {
        if (options.renderer && candidate != mode)
            continue;
        std::span<const uint32_t> actual = pixels;
        if (candidate != mode || turned) {
            draw(classic_view, candidate, check);
            actual = check;
        }
        if (!std::equal(reference.begin(), reference.end(), actual.begin()))
            throw std::runtime_error(
                std::string(graphics::renderer_text(candidate)) + " terrain differs from Software."
            );
        report << "Renderer ladder: " << graphics::renderer_text(candidate)
               << ", 0 differing pixels.\n";
    }
}

} // namespace

GroundPresenter ground_presenter(Options& options) {
    const bool chapter = options.match_ticks && !options.input_events.empty();
    const bool playing =
        !options.match_ticks && !options.check_live_renderer && !options.check_renderer_ladder;
    if ((!chapter && !playing && options.terrain_map.empty()) ||
        (options.match_ticks && options.snapshot.empty()))
        return {};
    // The shell has parsed these options and its presenter honours them.
    // Leave every other option for the game to check.
    std::erase_if(options.command_words, [](std::string_view word) {
        return word.starts_with("--renderer=") || word.starts_with("--hardware-acceleration=") ||
               word == "--hardware-acceleration" || word == "--no-hardware-acceleration" ||
               word == "--check-renderer-ladder" || word == "--check-live-renderer";
    });
    std::erase_if(options.command_words, command_is_fail_full_3d);
    // Settings can change the drawing path during a match.
    // A turned picture needs a graphics device. Without one, or when that
    // picture has been declined, the presenter keeps the classic view.
    // clang-format off
    if (playing && options.terrain_map.empty())
        return live_presenter({&options, present_ground, false, [](void* context) {
                    const auto mode = static_cast<const Options*>(context)->renderer;
                    if (!mode)
                        return GroundPath::automatic;
                    if (*mode == Renderer::software)
                        return GroundPath::software;
                    return *mode == Renderer::hardware_2d ? GroundPath::texture
                                                          : GroundPath::layered;
                }}, !options.fail_full_3d_check);
    return live_presenter({&options, present_ground, options.check_live_renderer},
                          !options.fail_full_3d_check);
    // clang-format on
}

} // namespace oa::app
