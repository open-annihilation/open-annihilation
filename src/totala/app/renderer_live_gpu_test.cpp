// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Exercise persistent GPU resources, atlas revisions, resizing and invalid input without a window.
#include "renderer_live_gpu.hpp"
#include "renderer_live_vertex_store.hpp"
#include "live_scene_test_inputs.hpp"
#include "renderer_live_scene.hpp"
#include "renderer_live_picking.hpp"
#include "renderer_effects.hpp"
#include "renderer_live_camera.hpp"
#include "oa/present/card_scene/full_effects.hpp"
#include "oa/present/card_scene/renderer_water_appearance.hpp"
#include "root_prefix_geometry.hpp"
#include "oa/present/card_model.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/materials/picture_effects.hpp"
#include "oa/present/renderer.hpp"
#include "oa/test/check.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <string>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <cstring>
#include <limits>
#include <span>
#include <vector>
#include <utility>

namespace {
using namespace oa::app::renderer_live_gpu;
constexpr int skipped = 77;
constexpr uint32_t channels = 4;
constexpr uint32_t small_target = 8;
constexpr uint32_t large_target = 16;
constexpr uint32_t horizontal_translation = 4;
constexpr uint8_t full_channel = 255;
constexpr std::array<float, 12> classic_projection{1, 0, 0, 0, 0, -0.5f, 1, 0, 0, 1, 0.5f, 0};

/// Associate every vertex component with its inclusive accepted bounds.
struct VertexBound {
    float Vertex::* member{};
    float low{};
    float high{};
};

constexpr float coordinate_limit = 32768;
constexpr VertexBound vertex_bounds[]{
    {&Vertex::x, -coordinate_limit, coordinate_limit},
    {&Vertex::height, -coordinate_limit, coordinate_limit},
    {&Vertex::z, -coordinate_limit, coordinate_limit},
    {&Vertex::u, 0, 1},
    {&Vertex::v, 0, 1},
    {&Vertex::brightness, 0, 1},
    {&Vertex::opacity, 0, 1},
    {&Vertex::emission_r, 0, 1},
    {&Vertex::emission_g, 0, 1},
    {&Vertex::emission_b, 0, 1},
    {&Vertex::terrain_known, 0, 1},
    // A vertex off the terrain keeps the height the sun is judged at here.
    {&Vertex::terrain_grey, -coordinate_limit, coordinate_limit},
    {&Vertex::red, 0, 1},
    {&Vertex::green, 0, 1},
    {&Vertex::blue, 0, 1}
};

/// Hold one triangle, one atlas texel and the state reused between frames.
struct Scene {
    Context context{};
    std::vector<Vertex> vertices{{0, 0, 0, 0, 0}, {8, 0, 0, 0, 0}, {0, 0, 8, 0, 0}};
    std::vector<uint8_t> atlas{full_channel, 0, 0, full_channel};
    std::array<float, 12> projection = classic_projection;
    std::vector<uint8_t> pixels{};
    std::string error{};

    /// Render the fixture with the requested revision and square target size.
    Result frame(uint64_t revision = 1, uint32_t size = small_target, uint32_t supersample = 1) {
        return render(
            context,
            vertices,
            atlas,
            1,
            1,
            revision,
            size,
            size,
            projection,
            pixels,
            error,
            supersample
        );
    }

    /// Compare one complete RGBA pixel only after checking the output bounds.
    bool pixel(uint32_t x, uint32_t y, uint32_t width, uint8_t red, uint8_t green) const {
        const size_t offset = (size_t(y) * width + x) * channels;
        return offset + channels <= pixels.size() && pixels[offset] == red &&
               pixels[offset + 1] == green && pixels[offset + 2] == 0 &&
               pixels[offset + 3] == full_channel;
    }
};

/// Reject malformed frames before creating a GPU, clearing stale output on failure.
void invalid_input() {
    Scene scene;
    const float infinity = std::numeric_limits<float>::infinity();
    for (const auto& bound : vertex_bounds) {
        const auto vertices_before = scene.vertices;
        for (float invalid :
             {std::numeric_limits<float>::quiet_NaN(),
              -infinity,
              infinity,
              std::nextafter(bound.low, -infinity),
              std::nextafter(bound.high, infinity)}) {
            scene.vertices[0].*bound.member = invalid;
            OA_CHECK(scene.frame() == Result::failed);
            OA_CHECK(scene.pixels.empty());
        }
        scene.vertices = vertices_before;
    }
    scene.pixels.assign(channels, full_channel);
    scene.projection[0] = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(scene.frame() == Result::failed);
    OA_CHECK(scene.pixels.empty());
    OA_CHECK(!scene.error.empty());
    scene.projection = classic_projection;
    scene.vertices[0].u = -1;
    OA_CHECK(scene.frame() == Result::failed);
    scene.vertices[0].u = 0;
    OA_CHECK(scene.frame(1, 0) == Result::failed);
    OA_CHECK(scene.frame(1, small_target, 0) == Result::failed);
    OA_CHECK(scene.frame(1, small_target, 3) == Result::failed);
    OA_CHECK(scene.frame(1, small_target, 32) == Result::failed);
    scene.vertices[0].opacity = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(scene.frame() == Result::failed);
    scene.vertices[0].opacity = 1;
    scene.vertices[0].brightness = 2;
    OA_CHECK(scene.frame() == Result::failed);
    scene.vertices[0].brightness = 1;
    for (float Vertex::* channel :
         {&Vertex::emission_r, &Vertex::emission_g, &Vertex::emission_b}) {
        for (float invalid : {-1.0f, 2.0f, std::numeric_limits<float>::quiet_NaN()}) {
            scene.vertices[0].*channel = invalid;
            OA_CHECK(scene.frame() == Result::failed);
        }
        scene.vertices[0].*channel = 0;
    }
    scene.atlas.pop_back();
    OA_CHECK(scene.frame() == Result::failed);
    scene.atlas.push_back(full_channel);
    scene.vertices.pop_back();
    OA_CHECK(scene.frame() == Result::failed);
}

/// Preserve unchanged atlas rows and fall back to full uploads when the cached base is absent.
void atlas_row_updates() {
    Context partial_context;
    Context full_context;
    constexpr uint32_t atlas_size = 4;
    constexpr uint32_t resized_width = 8;
    const std::vector<Vertex> vertices{
        {0, 0, 0, 0, 0},
        {8, 0, 0, 1, 0},
        {0, 0, 8, 0, 1},
        {8, 0, 0, 1, 0},
        {8, 0, 8, 1, 1},
        {0, 0, 8, 0, 1}
    };
    std::vector<uint8_t> atlas(atlas_size * atlas_size * channels, full_channel);
    std::vector<uint8_t> partial_pixels;
    std::vector<uint8_t> full_pixels;
    std::string error;
    /// Render both upload paths with identical samples and compare every output pixel.
    const auto compare = [&](uint64_t revision, const AtlasUpdate* update, uint32_t width) {
        OA_CHECK(
            render(
                partial_context,
                vertices,
                atlas,
                width,
                atlas_size,
                revision,
                small_target,
                small_target,
                classic_projection,
                partial_pixels,
                error,
                2,
                update
            ) == Result::success
        );
        OA_CHECK(
            render(
                full_context,
                vertices,
                atlas,
                width,
                atlas_size,
                revision,
                small_target,
                small_target,
                classic_projection,
                full_pixels,
                error,
                2
            ) == Result::success
        );
        OA_CHECK(partial_pixels == full_pixels);
    };
    const AtlasUpdate first_update{0, 1, 2};
    compare(1, &first_update, atlas_size); // A newly created texture still needs every row.
    for (uint32_t x = 0; x < atlas_size; ++x) {
        const size_t offset = (atlas_size + x) * channels;
        atlas[offset] = uint8_t(x);
        atlas[offset + 1] = 0;
    }
    const AtlasUpdate middle_row{1, 1, 2};
    compare(2, &middle_row, atlas_size);
    const auto before = partial_pixels;
    atlas[0] = 0;
    compare(2, &middle_row, atlas_size); // Identical revisions retain the cached atlas.
    OA_CHECK(partial_pixels == before);
    atlas[0] = full_channel;
    const AtlasUpdate no_rows{2, 2, 2};
    compare(3, &no_rows, atlas_size);
    OA_CHECK(partial_pixels == before);
    atlas[0] = 0;
    const AtlasUpdate stale_update{1, 1, 2};
    compare(4, &stale_update, atlas_size); // A revision gap requires the changed first row too.
    OA_CHECK(partial_pixels != before);
    atlas.assign(resized_width * atlas_size * channels, full_channel);
    atlas[0] = 0;
    const AtlasUpdate resized_update{4, 1, 2};
    compare(5, &resized_update, resized_width);
    // A changed rectangle beside the changed rows is uploaded alone.
    const auto texel = [&](uint32_t x, uint32_t y) {
        return atlas.begin() + static_cast<std::ptrdiff_t>((y * resized_width + x) * channels);
    };
    *texel(5, 2) = 0;
    AtlasUpdate region_update{5, 0, 1};
    region_update.regions.push_back({5, 2, 1, 1});
    compare(6, &region_update, resized_width);
    // A texel beside every changed row and rectangle is not.
    *texel(6, 3) = 0;
    const auto render_atlas =
        [&](Context& context, uint64_t revision, const AtlasUpdate* update, auto& pixels) {
            return render(
                context,
                vertices,
                atlas,
                resized_width,
                atlas_size,
                revision,
                small_target,
                small_target,
                classic_projection,
                pixels,
                error,
                2,
                update
            );
        };
    AtlasUpdate beside{6, 0, 1};
    beside.regions = region_update.regions;
    OA_CHECK(render_atlas(partial_context, 7, &beside, partial_pixels) == Result::success);
    OA_CHECK(render_atlas(full_context, 7, nullptr, full_pixels) == Result::success);
    OA_CHECK(partial_pixels != full_pixels);
    AtlasUpdate outside_region{7, 0, 0};
    outside_region.regions.push_back({7, 3, 2, 1});
    for (const AtlasUpdate& invalid :
         {AtlasUpdate{7, 3, 2}, AtlasUpdate{7, 0, atlas_size + 1}, outside_region}) {
        OA_CHECK(
            render(
                partial_context,
                vertices,
                atlas,
                resized_width,
                atlas_size,
                8,
                small_target,
                small_target,
                classic_projection,
                partial_pixels,
                error,
                2,
                &invalid
            ) == Result::failed
        );
        OA_CHECK(partial_pixels.empty());
    }
}

/// Filter terrain mip chains without reading neighbouring materials or changing sprite texels.
void terrain_filtering() {
    Context context;
    constexpr uint32_t atlas_size = 64;
    constexpr uint32_t tile_size = 32;
    std::vector<uint8_t> atlas(atlas_size * atlas_size * channels, full_channel);
    for (uint32_t mip = 0, size = tile_size; size; ++mip, size /= 2) {
        const uint32_t top = mip == 0 ? 0 : atlas_size - 2 * size;
        for (uint32_t y = 0; y < size; ++y) {
            for (uint32_t x = 0; x < size; ++x) {
                const size_t offset = ((top + y) * atlas_size + x) * channels;
                atlas[offset] = mip ? 128 : ((x + y) % 2 ? 255 : 0);
                atlas[offset + 1] = mip ? 128 : ((x + y) % 2 ? 0 : 255);
                atlas[offset + 2] = 0;
                for (uint32_t channel = 0; channel < 3; ++channel)
                    atlas[offset + tile_size * channels + channel] = 80;
            }
        }
    }
    std::vector<Vertex> vertices{
        {0, 0, 0, 0, 0},
        {32, 0, 0, 0.5f, 0},
        {0, 0, 32, 0, 0.5f},
        {32, 0, 0, 0.5f, 0},
        {32, 0, 32, 0.5f, 0.5f},
        {0, 0, 32, 0, 0.5f}
    };
    std::vector<uint8_t> pixels;
    std::string error;
    for (const uint32_t supersample : {1u, 2u}) {
        for (const uint32_t output_size : {8u, 11u, 16u, 32u, 64u}) {
            auto projection = classic_projection;
            projection[0] = projection[6] = float(output_size) / tile_size;
            for (const float grey : {0.0f, 0.5f, 1.0f}) {
                for (auto& vertex : vertices) {
                    vertex.terrain_size = tile_size;
                    vertex.terrain_grey = grey;
                    vertex.brightness = 0; // Terrain uses known visibility, not legacy attenuation.
                }
                OA_CHECK(
                    render(
                        context,
                        vertices,
                        atlas,
                        atlas_size,
                        atlas_size,
                        1,
                        output_size,
                        output_size,
                        projection,
                        pixels,
                        error,
                        supersample
                    ) == Result::success
                );
                OA_CHECK(pixels.size() == output_size * output_size * channels);
                for (size_t offset = 0; offset + channels <= pixels.size(); offset += channels) {
                    const int red = pixels[offset];
                    const int green = pixels[offset + 1];
                    const int blue = pixels[offset + 2];
                    OA_CHECK(std::abs(blue - int(80 * grey)) <= 1);
                    if (output_size < tile_size) {
                        const int expected = int(128 * (1 - grey) + 80 * grey);
                        OA_CHECK(std::abs(red - expected) <= 1);
                        OA_CHECK(std::abs(green - expected) <= 1);
                    } else {
                        const int low = int(80 * grey);
                        const int high = int(255 * (1 - grey) + 80 * grey);
                        OA_CHECK(std::abs(red - low) <= 1 || std::abs(red - high) <= 1);
                        OA_CHECK(std::abs(green - low) <= 1 || std::abs(green - high) <= 1);
                    }
                }
            }
        }
    }
    for (auto& vertex : vertices) {
        vertex.terrain_known = 0;
        vertex.terrain_grey = 1;
    }
    OA_CHECK(
        render(
            context,
            vertices,
            atlas,
            atlas_size,
            atlas_size,
            1,
            tile_size,
            tile_size,
            classic_projection,
            pixels,
            error
        ) == Result::success
    );
    for (size_t offset = 0; offset + channels <= pixels.size(); offset += channels)
        OA_CHECK(pixels[offset] == 0 && pixels[offset + 1] == 0 && pixels[offset + 2] == 0);

    Scene scene;
    scene.atlas = {47, 127, 193, full_channel};
    OA_CHECK(scene.frame() == Result::success);
    OA_CHECK(scene.pixels.size() >= channels);
    if (scene.pixels.size() >= channels) {
        OA_CHECK(scene.pixels[0] == 47);
        OA_CHECK(scene.pixels[1] == 127);
        OA_CHECK(scene.pixels[2] == 193);
    }
}

/// Draw a kept ground from its own buffer as the frame would draw it whole,
/// uploading it only when its revision changes, and run the caller's work
/// once a frame while the card draws.
void kept_ground_frames() {
    Context kept_context;
    Context plain_context;
    constexpr uint32_t atlas_width = 2;
    // Texel 0 red, texel 1 green.
    const std::vector<uint8_t> atlas{
        full_channel, 0, 0, full_channel, 0, full_channel, 0, full_channel
    };
    std::vector<Vertex> vertices{
        {0, 0, 0, 0, 0},
        {8, 0, 0, 0, 0},
        {0, 0, 8, 0, 0},
        {8, 0, 0, 0, 0},
        {8, 0, 8, 0, 0},
        {0, 0, 8, 0, 0},
        {0, 0, 0, 1, 0},
        {4, 0, 0, 1, 0},
        {0, 0, 4, 1, 0}
    };
    std::vector<uint8_t> kept_pixels;
    std::vector<uint8_t> plain_pixels;
    std::string error;
    int calls{};
    const std::function<void()> count_call = [&calls] { ++calls; };
    const auto kept = [&](const KeptGround& ground) {
        return render(
            kept_context,
            vertices,
            atlas,
            atlas_width,
            1,
            1,
            small_target,
            small_target,
            classic_projection,
            kept_pixels,
            error,
            1,
            nullptr,
            nullptr,
            &ground,
            count_call
        );
    };
    const auto plain = [&] {
        OA_CHECK(
            render(
                plain_context,
                vertices,
                atlas,
                atlas_width,
                1,
                1,
                small_target,
                small_target,
                classic_projection,
                plain_pixels,
                error
            ) == Result::success
        );
    };
    const KeptGround ground{6, 7};
    OA_CHECK(kept(ground) == Result::success);
    OA_CHECK(calls == 1);
    plain();
    OA_CHECK(kept_pixels == plain_pixels);
    // The rest of the frame moves; the ground is held on the card.
    for (auto& vertex : std::span(vertices).subspan(6))
        vertex.x += horizontal_translation;
    OA_CHECK(kept(ground) == Result::success);
    OA_CHECK(calls == 2);
    plain();
    OA_CHECK(kept_pixels == plain_pixels);
    // Ground changed under the same revision is not uploaded: the card
    // draws the ground it holds.
    const auto held = kept_pixels;
    for (auto& vertex : std::span(vertices).first(6))
        vertex.u = 1;
    OA_CHECK(kept(ground) == Result::success);
    OA_CHECK(kept_pixels == held);
    // A new revision uploads it.
    OA_CHECK(kept(KeptGround{6, 8}) == Result::success);
    plain();
    OA_CHECK(kept_pixels == plain_pixels);
    OA_CHECK(kept_pixels != held);
    // Ground that is not kept is drawn with the frame; ground that is the
    // whole frame is drawn alone.
    OA_CHECK(kept(KeptGround{6, 0}) == Result::success);
    OA_CHECK(kept_pixels == plain_pixels);
    OA_CHECK(kept(KeptGround{9, 9}) == Result::success);
    OA_CHECK(kept_pixels == plain_pixels);
    OA_CHECK(calls == 6);
    // The ground must be whole triangles within the frame.
    OA_CHECK(kept(KeptGround{4, 10}) == Result::failed);
    OA_CHECK(kept(KeptGround{12, 10}) == Result::failed);
    OA_CHECK(kept_pixels.empty());
    OA_CHECK(calls == 6);
}

/// Draw runs of the frame from the vertices the card keeps beside its ground:
/// the picture is the one their own vertices give, they are sent once, and
/// those added later are sent alone.
void kept_vertices_frames() {
    Context kept_context;
    Context plain_context;
    constexpr uint32_t atlas_width = 2;
    // Texel 0 red, texel 1 green.
    const std::vector<uint8_t> atlas{
        full_channel, 0, 0, full_channel, 0, full_channel, 0, full_channel
    };
    const auto triangle = [](float x, float z, float u) {
        return std::array<Vertex, 3>{{{x, 0, z, u, 0}, {x + 3, 0, z, u, 0}, {x, 0, z + 3, u, 0}}};
    };
    std::vector<Vertex> vertices;
    for (const auto& part :
         {triangle(0, 0, 0), triangle(4, 0, 1), triangle(0, 4, 1), triangle(4, 4, 0)})
        vertices.insert(vertices.end(), part.begin(), part.end());
    std::vector<uint8_t> kept_pixels;
    std::vector<uint8_t> plain_pixels;
    std::string error;
    const auto draw = [&](Context& context, std::vector<uint8_t>& out, const KeptGround* ground) {
        return render(
            context,
            vertices,
            atlas,
            atlas_width,
            1,
            1,
            small_target,
            small_target,
            classic_projection,
            out,
            error,
            1,
            nullptr,
            nullptr,
            ground
        );
    };
    std::vector<Vertex> held(vertices.begin() + 6, vertices.begin() + 9);
    std::vector<CheckedVertices> runs{{6, 3, 0}};
    KeptGround ground{3, 1};
    ground.checked = runs;
    ground.kept = held;
    ground.kept_revision = 1;
    const auto same = [&] {
        OA_CHECK(draw(kept_context, kept_pixels, &ground) == Result::success);
        OA_CHECK(draw(plain_context, plain_pixels, nullptr) == Result::success);
        OA_CHECK(kept_pixels == plain_pixels);
    };
    same();
    same();
    // The card draws the run it holds, whatever the frame's own say.
    const auto first = kept_pixels;
    for (auto& vertex : std::span(vertices).subspan(6, 3))
        vertex.u = 0;
    OA_CHECK(draw(kept_context, kept_pixels, &ground) == Result::success);
    OA_CHECK(kept_pixels == first);
    // Those added since are sent, beside a larger frame too.
    held.insert(held.end(), vertices.begin() + 6, vertices.begin() + 12);
    ground.kept = held;
    runs = {{6, 6, 3}};
    ground.checked = runs;
    same();
    for (int more = 0; more < 8; ++more)
        vertices.insert(vertices.end(), vertices.begin() + 3, vertices.begin() + 6);
    same();
    // Every one of the frame's is kept, in two runs the other way about.
    vertices.resize(9);
    runs = {{3, 3, 6}, {6, 3, 3}};
    ground.checked = runs;
    std::copy(held.begin() + 6, held.begin() + 9, vertices.begin() + 3);
    std::copy(held.begin() + 3, held.begin() + 6, vertices.begin() + 6);
    same();
    // Another list is sent from its first.
    for (auto& vertex : held)
        vertex.u = 1;
    for (auto& vertex : std::span(vertices).subspan(3))
        vertex.u = 1;
    ++ground.kept_revision;
    same();
    // A run that names no such place is drawn from the frame.
    runs = {{3, 3, 9}, {6, 3, CheckedVertices::sent}};
    ground.checked = runs;
    same();
}

/// A list the card holds is sent once; one changed in the middle sends only
/// the pieces about the change, and places are taken round and round without
/// touching what the frame draws.
void vertex_store_sends_changes() {
    constexpr std::size_t triangles = 20000;
    constexpr std::size_t room = triangles * 3 * 2;
    std::vector<Vertex> list(triangles * 3);
    for (std::size_t at = 0; at < list.size(); ++at)
        list[at] = {float(at), 0, float(at % 97), 0, 0};
    VertexStore store;
    store.clear(room);
    std::vector<Vertex> card(room);
    // Draws lists in one frame and gives the vertices sent, or none where
    // they do not fit; each is then read back from where it lies.
    const auto draw = [&](std::initializer_list<const std::vector<Vertex>*> lists) {
        store.begin_frame();
        std::vector<VertexStore::List> drawn;
        for (const auto* vertices : lists) {
            std::vector<VertexStore::Piece> pieces;
            store.find(nullptr, *vertices, pieces);
            if (!store.place(*vertices, pieces, drawn.emplace_back()))
                return ~std::size_t{};
        }
        std::size_t sent = 0;
        for (const auto& copied : store.copies()) {
            OA_CHECK(copied.place + copied.from.size() <= room);
            std::copy(copied.from.begin(), copied.from.end(), card.begin() + copied.place);
            sent += copied.from.size();
        }
        auto of = drawn.begin();
        for (const auto* vertices : lists) {
            std::vector<uint32_t> indices(vertices->size());
            OA_CHECK(
                VertexStore::write_indices(*of++, indices.data()) == indices.data() + indices.size()
            );
            for (std::size_t at = 0; at < indices.size(); ++at)
                OA_CHECK(card[indices[at]].x == (*vertices)[at].x);
        }
        return sent;
    };
    OA_CHECK(draw({&list}) == list.size());
    OA_CHECK(draw({&list}) == 0);
    auto changed = list;
    changed.insert(
        changed.begin() + list.size() / 2 / 3 * 3,
        {{-1, 0, 0, 0, 0}, {-2, 0, 0, 0, 0}, {-3, 0, 0, 0, 0}}
    );
    const auto sent = draw({&changed});
    OA_CHECK(sent != 0 && sent < list.size() / 8);
    OA_CHECK(draw({&list, &changed}) == 0);
    // Others take the places of those no longer drawn.
    for (int turn = 1; turn < 8; ++turn) {
        auto other = list;
        for (auto& vertex : other)
            vertex.x += float(turn) * 100000;
        OA_CHECK(draw({&other}) == other.size());
        OA_CHECK(draw({&other}) == 0);
    }
    // Three lists at once do not fit, and a cleared store sends all again.
    auto second = list;
    auto third = list;
    for (std::size_t at = 0; at < list.size(); ++at) {
        second[at].x += 1000000;
        third[at].x += 2000000;
    }
    OA_CHECK(draw({&list, &second, &third}) == ~std::size_t{});
    store.clear(room);
    OA_CHECK(draw({&list}) == list.size());
}

/// Send the next kept ground to the card a slice a frame while the kept
/// ground draws, and take its buffer, unchecked and not sent again, in the
/// frame whose kept ground has its revision; a slice that fails its check,
/// or slices that leave a gap, leave the frame's ground sent with it.
void kept_ground_sent_ahead() {
    Context context;
    Context plain_context;
    constexpr uint32_t atlas_width = 2;
    // Texel 0 red, texel 1 green.
    const std::vector<uint8_t> atlas{
        full_channel, 0, 0, full_channel, 0, full_channel, 0, full_channel
    };
    // Two triangles of red ground, then a small green one.
    const std::vector<Vertex> red{
        {0, 0, 0, 0, 0},
        {8, 0, 0, 0, 0},
        {0, 0, 8, 0, 0},
        {8, 0, 0, 0, 0},
        {8, 0, 8, 0, 0},
        {0, 0, 8, 0, 0},
        {0, 0, 0, 1, 0},
        {4, 0, 0, 1, 0},
        {0, 0, 4, 1, 0}
    };
    // The same ground green, the next kept ground.
    auto green = red;
    for (auto& vertex : std::span(green).first(6))
        vertex.u = 1;
    const auto next = std::span<const Vertex>(green).first(6);
    std::vector<uint8_t> pixels;
    std::vector<uint8_t> plain_pixels;
    std::string error;
    const auto frame = [&](const std::vector<Vertex>& vertices, const KeptGround& ground) {
        return render(
            context,
            vertices,
            atlas,
            atlas_width,
            1,
            1,
            small_target,
            small_target,
            classic_projection,
            pixels,
            error,
            1,
            nullptr,
            nullptr,
            &ground
        );
    };
    const auto plain = [&](const std::vector<Vertex>& vertices) {
        OA_CHECK(
            render(
                plain_context,
                vertices,
                atlas,
                atlas_width,
                1,
                1,
                small_target,
                small_target,
                classic_projection,
                plain_pixels,
                error
            ) == Result::success
        );
        return plain_pixels;
    };
    const auto red_pixels = plain(red);
    const auto green_pixels = plain(green);
    OA_CHECK(red_pixels != green_pixels);
    const auto sending = [&](uint64_t revision, std::size_t first, std::size_t count) {
        return KeptGround{6, 1, next, revision, first, count};
    };
    // The kept ground draws while the next is sent, a triangle a frame.
    OA_CHECK(frame(red, KeptGround{6, 1}) == Result::success);
    OA_CHECK(frame(red, sending(2, 0, 3)) == Result::success);
    OA_CHECK(pixels == red_pixels);
    OA_CHECK(frame(red, sending(2, 3, 3)) == Result::success);
    OA_CHECK(pixels == red_pixels);
    // The frame that takes it draws what was sent, not its own vertices
    // under the same revision.
    OA_CHECK(frame(red, KeptGround{6, 2}) == Result::success);
    OA_CHECK(pixels == green_pixels);
    OA_CHECK(frame(red, KeptGround{6, 2}) == Result::success);
    OA_CHECK(pixels == green_pixels);
    // A slice that fails its check: the frame's own ground is sent with it.
    auto invalid = green;
    invalid[4].u = 2;
    OA_CHECK(frame(green, KeptGround{6, 2, invalid, 3, 0, 3}) == Result::success);
    OA_CHECK(frame(green, KeptGround{6, 2, invalid, 3, 3, 3}) == Result::success);
    OA_CHECK(pixels == green_pixels);
    OA_CHECK(frame(red, KeptGround{6, 3}) == Result::success);
    OA_CHECK(pixels == red_pixels);
    // Slices out of order leave a gap: the frame's ground is sent.
    OA_CHECK(frame(red, KeptGround{6, 3, next, 4, 0, 3}) == Result::success);
    OA_CHECK(frame(red, KeptGround{6, 3, next, 4, 0, 3}) == Result::success);
    OA_CHECK(frame(green, KeptGround{6, 4}) == Result::success);
    OA_CHECK(pixels == green_pixels);
    OA_CHECK(frame(red, KeptGround{6, 4, next, 5, 3, 3}) == Result::success);
    OA_CHECK(frame(red, KeptGround{6, 5}) == Result::success);
    OA_CHECK(pixels == red_pixels);
    // Sent whole, then taken with an atlas of another size: the frame's
    // ground is sent.
    OA_CHECK(frame(red, KeptGround{6, 5, next, 6, 0, 6}) == Result::success);
    const std::vector<uint8_t> wider{
        full_channel,
        0,
        0,
        full_channel,
        0,
        full_channel,
        0,
        full_channel,
        0,
        0,
        0,
        full_channel,
        0,
        0,
        0,
        full_channel
    };
    const auto wider_frame = [&](Context& on, std::vector<uint8_t>& out, const KeptGround* ground) {
        return render(
            on,
            red,
            wider,
            atlas_width * 2,
            1,
            2,
            small_target,
            small_target,
            classic_projection,
            out,
            error,
            1,
            nullptr,
            nullptr,
            ground
        );
    };
    const KeptGround taken{6, 6};
    OA_CHECK(wider_frame(context, pixels, &taken) == Result::success);
    OA_CHECK(wider_frame(plain_context, plain_pixels, nullptr) == Result::success);
    OA_CHECK(pixels == plain_pixels);
}

/// Reuse a real device across frames and release it before the SDL video subsystem.
int persistent_frames() {
    Scene scene;
    const auto first = scene.frame();
    if (first == Result::unavailable) {
        std::printf("SKIP: live GPU lifecycle: %s\n", scene.error.c_str());
        return skipped;
    }
    OA_CHECK(first == Result::success);
    if (first != Result::success) {
        std::fprintf(stderr, "live GPU frame: %s\n", scene.error.c_str());
        return oa::test::check_exit_status();
    }
    std::printf(
        "Live GPU lifecycle: %s device on %s video, without a window\n",
        SDL_GetGPUDeviceDriver(opened_device(scene.context)),
        SDL_GetCurrentVideoDriver()
    );
    const auto initial_vertices = scene.vertices;
    for (const auto& bound : vertex_bounds) {
        for (float accepted : {bound.low, bound.high}) {
            scene.vertices[0].*bound.member = accepted;
            OA_CHECK(scene.frame() == Result::success);
        }
        scene.vertices = initial_vertices;
    }
    OA_CHECK(scene.frame() == Result::success);
    atlas_row_updates();
    kept_ground_frames();
    kept_vertices_frames();
    vertex_store_sends_changes();
    kept_ground_sent_ahead();
    terrain_filtering();
    OA_CHECK(scene.pixels.size() == small_target * small_target * channels);
    OA_CHECK(scene.pixel(0, 0, small_target, full_channel, 0));
    OA_CHECK(scene.pixel(7, 7, small_target, 0, 0));

    scene.atlas = {0, full_channel, 0, full_channel};
    OA_CHECK(scene.frame() == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, full_channel, 0));
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, full_channel));

    OA_CHECK(scene.frame(2, large_target) == Result::success);
    OA_CHECK(scene.pixels.size() == large_target * large_target * channels);
    OA_CHECK(scene.pixel(0, 0, large_target, 0, full_channel));
    scene.projection[3] = float(horizontal_translation);
    OA_CHECK(scene.frame(2, large_target) == Result::success);
    OA_CHECK(scene.pixel(0, 0, large_target, 0, 0));
    OA_CHECK(scene.pixel(horizontal_translation, 0, large_target, 0, full_channel));

    scene.projection[0] = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(scene.frame(2) == Result::failed);
    OA_CHECK(scene.pixels.empty());
    scene.projection = classic_projection;
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, full_channel));
    const auto opaque_triangle = scene.vertices;
    for (auto& vertex : scene.vertices) {
        vertex.brightness = 0;
        vertex.emission_r = 0.5f;
        vertex.emission_g = 1;
        vertex.emission_b = 0.25f;
    }
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixels.size() >= channels);
    if (scene.pixels.size() >= channels) {
        OA_CHECK(scene.pixels[0] >= 127 && scene.pixels[0] <= 128);
        OA_CHECK(scene.pixels[1] == full_channel);
        OA_CHECK(scene.pixels[2] >= 63 && scene.pixels[2] <= 64);
    }
    for (auto& vertex : scene.vertices)
        vertex.brightness = 1;
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixels.size() > 1 && scene.pixels[1] == full_channel);
    scene.vertices = opaque_triangle;
    for (auto vertex : opaque_triangle) {
        vertex.brightness = 0;
        vertex.opacity = 0.5f;
        scene.vertices.push_back(vertex);
    }
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixels.size() > 1 && scene.pixels[1] >= 127 && scene.pixels[1] <= 128);
    scene.vertices = opaque_triangle;
    for (auto& vertex : scene.vertices) {
        vertex.brightness = 0.5f;
        vertex.opacity = 0.5f;
    }
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.pixels.size() > 1 && scene.pixels[1] >= 63 && scene.pixels[1] <= 64);
    scene.vertices = opaque_triangle;
    // Supersampling alone, as on a card without multisampling; the card's
    // own is multisampled_frames'.
    scene.context.multisampling_allowed = false;
    for (const uint32_t factor : {2u, 4u, 8u, 16u}) {
        OA_CHECK(scene.frame(2, small_target, factor) == Result::success);
        OA_CHECK(scene.context.actual_supersample == factor);
        OA_CHECK(scene.context.actual_multisample == 1);
        OA_CHECK(scene.pixels.size() == small_target * small_target * channels);
        OA_CHECK(scene.pixel(0, 0, small_target, 0, full_channel));
        bool partial_coverage = false;
        for (size_t offset = 1; offset < scene.pixels.size(); offset += channels)
            partial_coverage |= scene.pixels[offset] > 0 && scene.pixels[offset] < full_channel;
        OA_CHECK(partial_coverage);
    }
    // Compare every output channel with an independently downloaded high-resolution frame.
    // Translation and varying vertex colours exercise nonuniform samples and edge rounding.
    scene.atlas = {173, 91, 47, full_channel};
    scene.vertices[0].brightness = 0.2f;
    scene.vertices[1].brightness = 0.9f;
    scene.vertices[2].brightness = 0.6f;
    scene.projection[3] = 0.37f;
    scene.projection[7] = 0.61f;
    for (const uint32_t factor : {2u, 4u, 8u, 16u}) {
        OA_CHECK(scene.frame(3, small_target, factor) == Result::success);
        const auto resolved = scene.pixels;
        auto enlarged_projection = scene.projection;
        constexpr size_t screen_rows = 8;
        for (size_t component = 0; component < screen_rows; ++component)
            enlarged_projection[component] *= float(factor);
        const uint32_t enlarged_size = small_target * factor;
        OA_CHECK(
            render(
                scene.context,
                scene.vertices,
                scene.atlas,
                1,
                1,
                3,
                enlarged_size,
                enlarged_size,
                enlarged_projection,
                scene.pixels,
                scene.error
            ) == Result::success
        );
        OA_CHECK(resolved.size() == small_target * small_target * channels);
        OA_CHECK(scene.pixels.size() == enlarged_size * enlarged_size * channels);
        if (resolved.size() != small_target * small_target * channels ||
            scene.pixels.size() != enlarged_size * enlarged_size * channels)
            continue;
        const uint32_t samples = factor * factor;
        for (uint32_t y = 0; y < small_target; ++y) {
            for (uint32_t x = 0; x < small_target; ++x) {
                for (uint32_t channel = 0; channel < channels; ++channel) {
                    uint32_t sum = 0;
                    for (uint32_t dy = 0; dy < factor; ++dy)
                        for (uint32_t dx = 0; dx < factor; ++dx)
                            sum += scene.pixels
                                       [((y * factor + dy) * enlarged_size + x * factor + dx) *
                                            channels +
                                        channel];
                    const int expected = int((sum + samples / 2) / samples);
                    const int actual = resolved[(y * small_target + x) * channels + channel];
                    OA_CHECK(actual >= expected - 1 && actual <= expected + 1);
                }
            }
        }
    }
    scene.vertices = opaque_triangle;
    scene.atlas = {0, full_channel, 0, full_channel};
    scene.projection = classic_projection;
    OA_CHECK(scene.frame(4) == Result::success);
    constexpr uint32_t wide_target = 2048;
    OA_CHECK(
        render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            2,
            wide_target,
            1,
            scene.projection,
            scene.pixels,
            scene.error,
            16
        ) == Result::success
    );
    OA_CHECK(scene.context.actual_supersample == 2);
    OA_CHECK(scene.pixels.size() == wide_target * channels);
    OA_CHECK(scene.frame(2) == Result::success);
    OA_CHECK(scene.context.actual_supersample == 1);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, full_channel));
    scene.atlas[3] = 0;
    OA_CHECK(scene.frame(5) == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, 0));
    return oa::test::check_exit_status();
}

/// Where a multisampled pixel's four samples lie in it, in eighths of the
/// pixel: the standard places, in the order of the coverage mask's bits.
constexpr std::array<std::array<uint32_t, 2>, 4> sample_eighths{{{3, 1}, {7, 3}, {1, 5}, {5, 7}}};

/// Compares a multisampled frame with the same vertices drawn without
/// anti-aliasing at eight times the size for each supersampled pixel and
/// half a pixel over, so that its pixels' centres fall on the samples: each
/// output channel must be the mean of its samples there, within tolerance.
/// @return whether the frames compare
bool matches_samples(
    Context& context,
    std::span<const Vertex> vertices,
    std::span<const uint8_t> atlas,
    uint32_t atlas_width,
    const std::array<float, 12>& projection,
    std::span<const uint8_t> multisampled,
    uint32_t supersample,
    int tolerance
) {
    const uint32_t enlargement = 8 * supersample;
    auto enlarged_projection = projection;
    constexpr size_t screen_rows = 8;
    for (size_t component = 0; component < screen_rows; ++component)
        enlarged_projection[component] *= float(enlargement);
    enlarged_projection[3] += 0.5f;
    enlarged_projection[7] += 0.5f;
    const uint32_t enlarged_size = small_target * enlargement;
    std::vector<uint8_t> enlarged;
    std::string error;
    if (render(
            context,
            vertices,
            atlas,
            atlas_width,
            1,
            7,
            enlarged_size,
            enlarged_size,
            enlarged_projection,
            enlarged,
            error
        ) != Result::success ||
        multisampled.size() != small_target * small_target * channels ||
        enlarged.size() != size_t(enlarged_size) * enlarged_size * channels)
        return false;
    bool matches = true;
    const uint32_t samples = supersample * supersample * uint32_t(sample_eighths.size());
    for (uint32_t y = 0; y < small_target; ++y) {
        for (uint32_t x = 0; x < small_target; ++x) {
            for (uint32_t channel = 0; channel < channels; ++channel) {
                uint32_t sum = 0;
                for (uint32_t row = 0; row < supersample; ++row)
                    for (uint32_t column = 0; column < supersample; ++column)
                        for (const auto& [across, down] : sample_eighths) {
                            const uint32_t enlarged_x = x * enlargement + column * 8 + across;
                            const uint32_t enlarged_y = y * enlargement + row * 8 + down;
                            sum += enlarged
                                [(size_t(enlarged_y) * enlarged_size + enlarged_x) * channels +
                                 channel];
                        }
                const int expected = int((sum + samples / 2) / samples);
                const int actual = multisampled[(y * small_target + x) * channels + channel];
                matches &= actual >= expected - tolerance && actual <= expected + tolerance;
            }
        }
    }
    return matches;
}

/// Take a 2x2 of the samples asked for as the card's 4x multisampling where
/// the card has it: a triangle's edges and a keyed edge across a triangle
/// are smoothed at the standard sample places, a frame supersampled beyond
/// that is reduced from the averaged samples, and a frame too wide to
/// supersample is still multisampled.
void multisampled_frames() {
    Scene scene;
    scene.atlas = {173, 91, 47, full_channel};
    scene.projection[3] = 0.37f;
    scene.projection[7] = 0.61f;
    OA_CHECK(scene.frame(1, small_target, 2) == Result::success);
    if (scene.context.actual_multisample != 4) {
        // A card without it supersamples, as multisampling_allowed false does.
        std::printf("live GPU: this card does not multisample 4 times; supersampled instead\n");
        OA_CHECK(scene.context.actual_multisample == 1 && scene.context.actual_supersample == 2);
        return;
    }
    OA_CHECK(scene.context.actual_supersample == 1);
    bool partial_coverage = false;
    for (size_t offset = 0; offset < scene.pixels.size(); offset += channels)
        partial_coverage |= scene.pixels[offset] > 0 && scene.pixels[offset] < 173;
    OA_CHECK(partial_coverage);
    OA_CHECK(matches_samples(
        scene.context, scene.vertices, scene.atlas, 1, scene.projection, scene.pixels, 1, 1
    ));
    // Asked for 4x4, the card multisamples a supersampled frame of half that.
    OA_CHECK(scene.frame(1, small_target, 4) == Result::success);
    OA_CHECK(scene.context.actual_multisample == 4 && scene.context.actual_supersample == 2);
    OA_CHECK(matches_samples(
        scene.context, scene.vertices, scene.atlas, 1, scene.projection, scene.pixels, 2, 2
    ));

    // A square across the frame whose texture is keyed clear past its middle
    // along a diagonal, inside both triangles: its edge is smoothed as a
    // triangle's is.
    const std::vector<uint8_t> keyed_atlas{0, full_channel, 0, full_channel, 0, 0, 0, 0};
    std::vector<Vertex> square{
        {0, 0, 0, 0, 0.5f},
        {8, 0, 0, 0.5f, 0.5f},
        {8, 0, 8, 1, 0.5f},
        {0, 0, 0, 0, 0.5f},
        {8, 0, 8, 1, 0.5f},
        {0, 0, 8, 0.5f, 0.5f}
    };
    std::vector<uint8_t> keyed;
    OA_CHECK(
        render(
            scene.context,
            square,
            keyed_atlas,
            2,
            1,
            2,
            small_target,
            small_target,
            scene.projection,
            keyed,
            scene.error,
            2
        ) == Result::success
    );
    bool keyed_partial = false;
    for (size_t offset = 1; offset < keyed.size(); offset += channels)
        keyed_partial |= keyed[offset] > 0 && keyed[offset] < full_channel;
    OA_CHECK(keyed_partial);
    OA_CHECK(matches_samples(scene.context, square, keyed_atlas, 2, scene.projection, keyed, 1, 1));

    // Too wide to draw at twice its size, a frame is still multisampled.
    constexpr uint32_t widest = 4096;
    OA_CHECK(
        render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            widest,
            1,
            scene.projection,
            scene.pixels,
            scene.error,
            2
        ) == Result::success
    );
    OA_CHECK(scene.context.actual_multisample == 4 && scene.context.actual_supersample == 1);
    OA_CHECK(scene.pixels.size() == widest * channels);
    // One with more pixels than a fourth of the largest supersampled target
    // is not, as it is not supersampled.
    OA_CHECK(
        render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            widest,
            widest / 4 + 1,
            scene.projection,
            scene.pixels,
            scene.error,
            2
        ) == Result::success
    );
    OA_CHECK(scene.context.actual_multisample == 1 && scene.context.actual_supersample == 1);
    scene.context.multisampling_allowed = false;
    OA_CHECK(scene.frame(1, small_target, 2) == Result::success);
    OA_CHECK(scene.context.actual_multisample == 1 && scene.context.actual_supersample == 2);
    // Off draws one sample a pixel whatever the card can.
    scene.context.multisampling_allowed = true;
    OA_CHECK(scene.frame(1, small_target, 1) == Result::success);
    OA_CHECK(scene.context.actual_multisample == 1 && scene.context.actual_supersample == 1);
}

/// Water animation remains deterministic, optional and unable to illuminate unknown ground.
void water_frames() {
    Scene scene;
    WaterEffects water{1, 1, 1, 1, 8, 0, 1};
    water.wind.strength = 1;
    const auto frame = [&] {
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            small_target,
            small_target,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            &water
        );
    };
    for (auto& vertex : scene.vertices) {
        vertex.terrain_size = -2;
        vertex.terrain_x = 2;
        vertex.terrain_y = 1;
    }
    OA_CHECK(frame() == Result::success);
    const auto first = scene.pixels;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(first == scene.pixels);
    water.seconds = 1.25F;
    water.wind.drift_x = 12;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(first != scene.pixels);
    for (auto& vertex : scene.vertices)
        vertex.brightness = 0;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, 0));
    water.detail = 0;
    for (auto& vertex : scene.vertices)
        vertex.brightness = 1;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, 0));
    water.detail = 1;
    water.ripples = water.coastal_waves = 0;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(scene.pixel(0, 0, small_target, 0, 0));
    for (auto& vertex : scene.vertices) {
        vertex.terrain_size = 0;
        vertex.terrain_x = 0;
    }
    water.shimmer = 0;
    OA_CHECK(frame() == Result::success);
    const auto unshimmered = scene.pixels;
    water.shimmer = 1;
    OA_CHECK(frame() == Result::success);
    OA_CHECK(unshimmered != scene.pixels);
    water.seconds = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(frame() == Result::failed);
    OA_CHECK(scene.pixels.empty());
}

/// Water ripples move the ground's own art under the water and lay no
/// colour of their own over it: every pixel keeps a colour of the art, dry
/// ground stays, the art travels with the map's flow, and calm water,
/// ripples at 0% and a distant view stay as drawn.
void ripple_art_motion() {
    Context context;
    constexpr uint32_t atlas_size = 64;
    constexpr uint32_t size = 128;
    constexpr uint32_t cell = 16;
    constexpr float sea = 20;
    // Stripes three texels wide across the whole atlas, its levels too.
    constexpr std::array<int, 3> dark{20, 40, 60};
    constexpr std::array<int, 3> bright{200, 180, 160};
    std::vector<uint8_t> atlas(atlas_size * atlas_size * channels, full_channel);
    for (uint32_t y = 0; y < atlas_size; ++y)
        for (uint32_t x = 0; x < atlas_size; ++x) {
            const auto& colour = (x / 3) % 2 != 0 ? bright : dark;
            for (uint32_t channel = 0; channel < 3; ++channel)
                atlas[(size_t(y) * atlas_size + x) * channels + channel] =
                    static_cast<uint8_t>(colour[channel]);
        }
    // Ground cells of half a tile each: under the sea left of x 64, dry
    // ground above it from there on.
    std::vector<Vertex> vertices;
    for (uint32_t row = 0; row < size / cell; ++row)
        for (uint32_t column = 0; column < size / cell; ++column) {
            const float height = column < 4 ? 0.0F : 30.0F;
            const float x = float(column * cell), z = float(row * cell);
            const float u = float((column % 2) * cell), v = float((row % 2) * cell);
            const auto corner = [&](float dx, float dz) {
                Vertex vertex{x + dx, height, z + dz, (u + dx) / atlas_size, (v + dz) / atlas_size};
                vertex.terrain_size = 32;
                return vertex;
            };
            const std::array corners{
                corner(0, 0), corner(cell, 0), corner(0, cell), corner(cell, cell)
            };
            vertices.insert(
                vertices.end(),
                {corners[0], corners[1], corners[2], corners[1], corners[3], corners[2]}
            );
        }
    WaterEffects water{};
    water.sea_level = sea;
    water.wind.strength = 1;
    std::vector<uint8_t> pixels;
    std::string error;
    const auto frame = [&] {
        OA_CHECK(
            render(
                context,
                vertices,
                atlas,
                atlas_size,
                atlas_size,
                1,
                size,
                size,
                classic_projection,
                pixels,
                error,
                1,
                nullptr,
                &water
            ) == Result::success
        );
        return pixels;
    };
    const auto still = frame();
    water.ripples = 1;
    const auto moved = frame();
    std::size_t changed{};
    for (uint32_t y = 0; y < size; ++y)
        for (uint32_t x = 0; x < size; ++x) {
            const size_t offset = (size_t(y) * size + x) * channels;
            bool differs = false;
            for (uint32_t channel = 0; channel < 3; ++channel)
                differs = differs || moved[offset + channel] != still[offset + channel];
            // Right of the wet ground's moved edge the dry ground stays.
            if (x >= 72)
                OA_CHECK(!differs);
            changed += differs;
            // Every pixel blends the art's two colours alone: no pale sheet.
            // The ground's own edge moves off the picture's, so it is left out.
            if (x >= 8 && x < 56 && y >= 8 && y < size - 8) {
                std::array<float, 3> share{};
                for (uint32_t channel = 0; channel < 3; ++channel)
                    share[channel] = float(moved[offset + channel] - dark[channel]) /
                                     float(bright[channel] - dark[channel]);
                OA_CHECK(std::abs(share[0] - share[1]) < 0.04F);
                OA_CHECK(std::abs(share[0] - share[2]) < 0.04F);
            }
        }
    OA_CHECK(changed >= size * 64 / 8);
    // The art travels downstream as the flow's travel grows, and turns with it.
    water.wind.drift_x = 18;
    const auto travelled = frame();
    OA_CHECK(travelled != moved);
    water.wind.drift_x = 0;
    water.wind.x = 0;
    water.wind.z = 1;
    OA_CHECK(frame() != moved);
    water.wind.x = 1;
    water.wind.z = 0;
    // The fine ripples move it further up close.
    water.fine_detail = 1;
    OA_CHECK(frame() != moved);
    water.fine_detail = 0;
    // Calm water, a distant view and 0% leave the art as drawn.
    water.wind.strength = 0;
    OA_CHECK(frame() == still);
    water.wind.strength = 1;
    water.detail = 0;
    OA_CHECK(frame() == still);
    water.detail = 1;
    water.ripples = 0;
    OA_CHECK(frame() == still);
}

/// Coastal waves' foam on the water's sheet shows plainly at 100%, as a
/// gentle wash at 30% and up to its cap at 200%, and fades out with distance.
void coastal_foam_strength() {
    Scene scene;
    for (auto& vertex : scene.vertices) {
        vertex.height = 0.05F;
        vertex.terrain_size = -2;
        vertex.terrain_x = 2;
        vertex.terrain_y = 1;
        // The sheet's vertices carry the foam's colour; its plain one here.
        vertex.red = oa::app::renderer_water_appearance::foam_red;
        vertex.green = oa::app::renderer_water_appearance::foam_green;
        vertex.blue = oa::app::renderer_water_appearance::foam_blue;
    }
    WaterEffects water{};
    water.wind.strength = 1;
    // A crest over water 2 map pixels deep.
    water.seconds = 5.2117F;
    const auto red = [&](float coast, float detail) {
        water.coastal_waves = coast;
        water.detail = detail;
        OA_CHECK(
            render(
                scene.context,
                scene.vertices,
                scene.atlas,
                1,
                1,
                1,
                small_target,
                small_target,
                scene.projection,
                scene.pixels,
                scene.error,
                1,
                nullptr,
                &water
            ) == Result::success
        );
        return scene.pixels.size() >= channels ? int{scene.pixels[0]} : -1;
    };
    const int gentle = red(0.3F, 1), plain = red(1, 1), strong = red(2, 1);
    OA_CHECK(gentle >= 40 && gentle <= 90);
    OA_CHECK(plain >= 150);
    OA_CHECK(strong >= plain && strong <= 200);
    OA_CHECK(red(1, 0.5F) < plain && red(1, 0.5F) >= plain / 2 - 2);
    OA_CHECK(red(1, 0) == 0);
}

/// Seabed shimmer stays below a subtle contrast budget over the map's baked artwork.
void terrain_shimmer_contrast() {
    Context context;
    constexpr uint32_t atlas_size = 64;
    constexpr uint32_t output_size = 32;
    std::vector<uint8_t> atlas(atlas_size * atlas_size * channels, 160);
    for (std::size_t offset = 3; offset < atlas.size(); offset += channels)
        atlas[offset] = full_channel;
    std::array<Vertex, 6> vertices{
        Vertex{0, 0, 0, 0, 0},
        Vertex{32, 0, 0, .5F, 0},
        Vertex{0, 0, 32, 0, .5F},
        Vertex{32, 0, 0, .5F, 0},
        Vertex{32, 0, 32, .5F, .5F},
        Vertex{0, 0, 32, 0, .5F}
    };
    for (auto& vertex : vertices)
        vertex.terrain_size = 32;
    WaterEffects water{0, 0, 1, 0, 12, 1.25F, 1};
    std::vector<uint8_t> pixels;
    std::string error;
    OA_CHECK(
        render(
            context,
            vertices,
            atlas,
            atlas_size,
            atlas_size,
            1,
            output_size,
            output_size,
            classic_projection,
            pixels,
            error,
            1,
            nullptr,
            &water
        ) == Result::success
    );
    bool changed{};
    for (std::size_t offset = 0; offset < pixels.size(); offset += channels) {
        OA_CHECK(pixels[offset] >= 158 && pixels[offset] <= 168);
        changed |= pixels[offset] != 160;
    }
    OA_CHECK(changed);
}

/// Every submerged face is tinted at either viewing direction; dry faces retain their palette.
void submerged_faces() {
    Scene scene;
    scene.atlas = {160, 160, 160, full_channel};
    scene.vertices.clear();
    const auto quad = [&](float x, float bottom, float top, float z) {
        const Vertex a{x, bottom, z};
        const Vertex b{x + 8, bottom, z};
        const Vertex c{x + 8, top, z};
        const Vertex d{x, top, z};
        scene.vertices.insert(scene.vertices.end(), {a, b, c, a, c, d});
    };
    quad(0, 0, 4, 8);
    quad(0, 4, 8, 8);
    quad(8, 20, 28, 20);
    WaterEffects water{0, 0, 0, 0, 16, 1.25F, 1};
    const auto frame = [&] {
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            large_target,
            large_target,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            &water
        );
    };
    for (const float facing : {1.0F, -1.0F}) {
        scene.projection = classic_projection;
        scene.projection[0] = facing;
        scene.projection[3] = facing < 0 ? static_cast<float>(large_target) : 0.0F;
        water.shimmer = 0;
        OA_CHECK(frame() == Result::success);
        const auto ordinary = scene.pixels;
        water.shimmer = 1;
        OA_CHECK(frame() == Result::success);
        const uint32_t wet_x = facing > 0 ? 3 : 12;
        const uint32_t dry_x = facing > 0 ? 12 : 3;
        for (const uint32_t row : {5U, 7U}) {
            const auto offset = (row * large_target + wet_x) * channels;
            OA_CHECK(ordinary[offset] == 160);
            OA_CHECK(scene.pixels[offset] < scene.pixels[offset + 2]);
        }
        const auto dry_offset = (8 * large_target + dry_x) * channels;
        OA_CHECK(ordinary[dry_offset] == 160);
        OA_CHECK(scene.pixels[dry_offset] == ordinary[dry_offset]);
    }
}

/// Crossing faces retain exactly their dry pixels and show a submerged contact on every piece.
void crossing_waterline() {
    Scene scene;
    scene.atlas = {160, 160, 160, full_channel};
    scene.vertices.clear();
    for (float x : {0.0F, 4.0F}) {
        const Vertex a{x, 0, 16}, b{x + 4, 0, 16};
        const Vertex c{x + 4, 32, 16}, d{x, 32, 16};
        scene.vertices.insert(scene.vertices.end(), {a, b, c, a, c, d});
    }
    WaterEffects water{0, 0, 0, 0, 16, 1.25F, 1};
    const auto frame = [&] {
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            large_target,
            large_target,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            &water
        );
    };
    for (float facing : {1.0F, -1.0F}) {
        scene.projection = classic_projection;
        scene.projection[0] = facing;
        scene.projection[3] = facing < 0 ? static_cast<float>(large_target) : 0.0F;
        water.shimmer = 0;
        OA_CHECK(frame() == Result::success);
        const auto baseline = scene.pixels;
        water.shimmer = 1;
        OA_CHECK(frame() == Result::success);
        for (uint32_t y = 0; y < 8; ++y)
            for (uint32_t x = 0; x < large_target; ++x)
                for (uint32_t channel = 0; channel < channels; ++channel)
                    OA_CHECK(
                        scene.pixels[(y * large_target + x) * channels + channel] ==
                        baseline[(y * large_target + x) * channels + channel]
                    );
        for (uint32_t x : {1U, 5U}) {
            const uint32_t column = facing > 0 ? x : large_target - 1 - x;
            for (uint32_t y : {8U, 13U}) {
                const auto offset = (y * large_target + column) * channels;
                OA_CHECK(baseline[offset] == 160);
                OA_CHECK(scene.pixels[offset] < scene.pixels[offset + 2]);
            }
        }
    }
}

/// Palette-remapped model corners multiply RGB without changing alpha coverage.
void material_modulation() {
    Scene scene;
    scene.atlas = {255, 255, 255, 255};
    for (auto& vertex : scene.vertices) {
        vertex.red = 0.25F;
        vertex.green = 0.5F;
        vertex.blue = 0.75F;
    }
    OA_CHECK(scene.frame() == Result::success);
    OA_CHECK(std::abs(int(scene.pixels[0]) - 64) <= 1);
    OA_CHECK(std::abs(int(scene.pixels[1]) - 128) <= 1);
    OA_CHECK(std::abs(int(scene.pixels[2]) - 191) <= 1);
    OA_CHECK(scene.pixels[3] == 255);
}

/// Tall underwater optical sprites use event depth even where the card crosses the surface.
void underwater_billboard_depth() {
    Scene scene;
    scene.atlas = {160, 160, 160, 255};
    scene.vertices.clear();
    for (float x : {0.0F, 8.0F}) {
        Vertex a{x, 0, 16}, b{x + 8, 0, 16};
        Vertex c{x + 8, 32, 16}, d{x, 32, 16};
        for (auto* vertex : {&a, &b, &c, &d}) {
            vertex->terrain_size = x == 0 ? -5.0F : -1.0F;
            vertex->terrain_x = x == 0 ? 8.0F : 0.0F;
        }
        scene.vertices.insert(scene.vertices.end(), {a, b, c, a, c, d});
    }
    WaterEffects water{0, 0, 0, 0, 16, 1.25F, 1};
    const auto frame = [&] {
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            large_target,
            large_target,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            &water
        );
    };
    OA_CHECK(frame() == Result::success);
    const auto baseline = scene.pixels;
    water.shimmer = 1;
    OA_CHECK(frame() == Result::success);
    for (uint32_t row : {1U, 7U, 12U}) {
        const auto offset = (row * large_target + 3) * channels;
        OA_CHECK(scene.pixels[offset] < scene.pixels[offset + 2]);
        OA_CHECK(scene.pixels[offset] < baseline[offset]);
    }
    for (uint32_t row = 0; row < 8; ++row)
        for (uint32_t column = 8; column < large_target; ++column)
            for (uint32_t channel = 0; channel < channels; ++channel) {
                const auto offset = (row * large_target + column) * channels + channel;
                OA_CHECK(scene.pixels[offset] == baseline[offset]);
            }
}

/// The light scene's atlas: four texels of ground in two colours, a wall's,
/// a clear one, a face's and white.
constexpr uint32_t light_atlas_width = 8;

/// A light scene's quad: x from left to right and z from near to far at a
/// height, or upright at z from the ground to a height; its atlas columns
/// run from first_texel at its left to last_texel at its right.
struct LightQuad {
    float left{};
    float right{};
    float near{};
    float far{};
    float height{};
    bool upright{};
    float first_texel{};
    float last_texel{};
    float brightness{1};
    float opacity{1};
};

/// The light scene's triangles: striped ground with a fogged strip and an
/// unseen one, a wall standing on it, and faces just above it that are
/// translucent, half opaque (opaque to the lights) and keyed clear.
std::vector<Vertex> light_scene() {
    const std::array<LightQuad, 7> quads{
        {{0, 48, 0, 36, 0, false, 0, 4},
         {0, 48, 36, 42, 0, false, 0, 4, 0.35F},
         {0, 48, 42, 48, 0, false, 0, 4, 0},
         {10, 22, 24, 24, 12, true, 4.5F, 4.5F},
         {28, 40, 6, 18, 2, false, 6.5F, 6.5F, 1, 0.4F},
         {4, 8, 30, 36, 2, false, 6.5F, 6.5F, 0.5F, 0.6F},
         {28, 40, 26, 34, 2, false, 5.5F, 5.5F}}
    };
    std::vector<Vertex> vertices;
    for (const auto& quad : quads) {
        const auto corner = [&](float x, float along) {
            Vertex vertex{};
            vertex.x = x;
            vertex.height = quad.upright ? along : quad.height;
            vertex.z = quad.upright ? quad.near : along;
            vertex.u = (quad.first_texel + (x - quad.left) / (quad.right - quad.left) *
                                               (quad.last_texel - quad.first_texel)) /
                       float(light_atlas_width);
            vertex.v = 0.5F;
            vertex.brightness = quad.brightness;
            vertex.opacity = quad.opacity;
            return vertex;
        };
        const float low = quad.upright ? 0 : quad.near;
        const float high = quad.upright ? quad.height : quad.far;
        const Vertex a = corner(quad.left, low), b = corner(quad.right, low);
        const Vertex c = corner(quad.right, high), d = corner(quad.left, high);
        vertices.insert(vertices.end(), {a, b, d, b, c, d});
    }
    return vertices;
}

/// The surface the processor's raster finds under each pixel's centre: the
/// nearest face whose opacity, and its texel's alpha times that, reach one
/// half, with its depth and visibility, as renderer_effects::Surface takes
/// them.
void reference_surfaces(
    std::span<const Vertex> vertices,
    std::span<const uint8_t> atlas,
    uint32_t atlas_width,
    uint32_t size,
    const std::array<float, 12>& m,
    std::vector<uint8_t>& visibility,
    std::vector<float>& depths
) {
    visibility.assign(std::size_t(size) * size, 0);
    depths.assign(std::size_t(size) * size, -std::numeric_limits<float>::infinity());
    for (std::size_t first = 0; first + 2 < vertices.size(); first += 3) {
        std::array<std::array<float, 3>, 3> triangle{};
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto& v = vertices[first + corner];
            triangle[corner] = {
                m[0] * v.x + m[1] * v.height + m[2] * v.z + m[3],
                m[4] * v.x + m[5] * v.height + m[6] * v.z + m[7],
                m[8] * v.x + m[9] * v.height + m[10] * v.z + m[11]
            };
        }
        for (uint32_t y = 0; y < size; ++y)
            for (uint32_t x = 0; x < size; ++x) {
                std::array<float, 3> weights{};
                float depth{};
                const auto pixel = std::size_t(y) * size + x;
                if (!oa::app::renderer_live_camera::triangle_hit(
                        triangle, float(x) + 0.5F, float(y) + 0.5F, weights, depth
                    ) ||
                    depth <= depths[pixel])
                    continue;
                float u{}, opacity{}, brightness{};
                for (std::size_t corner = 0; corner < 3; ++corner) {
                    u += vertices[first + corner].u * weights[corner];
                    opacity += vertices[first + corner].opacity * weights[corner];
                    brightness += vertices[first + corner].brightness * weights[corner];
                }
                const auto column =
                    uint32_t(std::clamp(u * float(atlas_width), 0.0F, float(atlas_width - 1)));
                const float alpha = atlas[column * channels + 3];
                if (opacity * 255 < 128 || alpha * opacity < 128)
                    continue;
                depths[pixel] = depth;
                visibility[pixel] = uint8_t(std::clamp(brightness, 0.0F, 1.0F) * 255);
            }
    }
}

/// The card adds lights as renderer_effects::compose() adds them to the
/// picture the card drew without them, each pixel's surface the processor's
/// raster would find: light falls off with depth, stops at what stands in
/// front, passes translucent and keyed faces, lights a half-opaque face and
/// is lessened by fog; heat moves pixels within a surface. So drawn with one
/// sample a pixel, multisampled, supersampled, and multisampled on a
/// supersampled target, whose surfaces' edges here lie between pixels. The
/// first 128 lights alone are drawn, and a card not allowed leaves them to
/// the caller.
void card_lights() {
    constexpr uint32_t size = 48;
    constexpr uint32_t atlas_width = light_atlas_width;
    const std::vector<uint8_t> atlas{90,  80,  70,  255, 150, 120, 80,  255, 90,  80,  70,
                                     255, 150, 120, 80,  255, 60,  90,  120, 255, 200, 200,
                                     200, 0,   150, 60,  60,  255, 255, 255, 255, 255};
    const auto vertices = light_scene();
    std::vector<uint8_t> visibility;
    std::vector<float> depths;
    reference_surfaces(vertices, atlas, atlas_width, size, classic_projection, visibility, depths);
    using oa::app::renderer_effects::Source;
    std::vector<Source> sources{
        // At the wall's foot, its depth the ground's there.
        {16, 22, 11, 14, 8, 1, 0.6F, 0.2F, 1.5F, 1, 0, 0},
        // Over the translucent face.
        {34, 12, 6, 10, 6, 0.3F, 0.6F, 1, 2, 0, 0, 0},
        // Over the fogged and unseen ground and the keyed face.
        {24, 38, 19, 12, 8, 1, 1, 0.5F, 1, 1, 0, 0},
        // On the half-opaque face, and past the picture's corner.
        {6, 33, 18, 7, 6, 0.5F, 1, 0.5F, 2, 2, 0, 0},
        {46, 4, 2, 9, 8, 1, 0.2F, 0.2F, 2, 0, 0, 0, 12}
    };
    Context context;
    std::vector<uint8_t> pixels;
    std::string error;
    const auto frame = [&](const Lights* lights, uint32_t supersample) {
        OA_CHECK(
            render(
                context,
                vertices,
                atlas,
                atlas_width,
                1,
                1,
                size,
                size,
                classic_projection,
                pixels,
                error,
                supersample,
                nullptr,
                nullptr,
                nullptr,
                {},
                lights
            ) == Result::success
        );
        return pixels;
    };
    // The pixels whose channels differ by more than some steps: the card's
    // arithmetic may round each light's step the other way.
    const auto beyond_steps = [](const std::vector<uint8_t>& a,
                                 const std::vector<uint8_t>& b,
                                 int steps) {
        if (a.size() != b.size())
            return std::size_t(a.size() + b.size());
        std::size_t count = 0;
        for (std::size_t offset = 0; offset < a.size(); offset += channels) {
            bool far_off = false;
            for (std::size_t channel = 0; channel < channels; ++channel)
                far_off |= std::abs(int(a[offset + channel]) - int(b[offset + channel])) > steps;
            count += far_off ? 1 : 0;
        }
        return count;
    };
    const auto beyond_a_step = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
        return beyond_steps(a, b, 1);
    };
    const auto composed = [&](const std::vector<uint8_t>& plain,
                              const Lights& lights,
                              std::span<const uint8_t> pixel_visibility,
                              std::span<const float> pixel_depths) {
        auto expected = plain;
        oa::app::renderer_effects::compose(
            {expected,
             int(size),
             int(size),
             int(size * channels),
             int(channels),
             pixel_visibility,
             pixel_depths},
            lights.sources,
            lights.settings,
            lights.simulation_seconds
        );
        return expected;
    };

    struct Sampling {
        uint32_t requested{};
        bool multisampling{};
        uint32_t supersample{}; ///< drawn
        uint32_t multisample{}; ///< drawn
    };

    for (const auto& sampling :
         {Sampling{1, true, 1, 1},
          Sampling{2, true, 1, 4},
          Sampling{2, false, 2, 1},
          Sampling{4, true, 2, 4}}) {
        context.multisampling_allowed = sampling.multisampling;
        const uint32_t supersample = sampling.requested;
        const auto plain = frame(nullptr, supersample);
        OA_CHECK(!context.lights_drawn);
        const Lights lights{sources, {true, true, false}, 2.5};
        const auto lit = frame(&lights, supersample);
        OA_CHECK(context.lights_drawn);
        // A card without multisampling supersamples instead.
        OA_CHECK(
            context.actual_supersample == sampling.supersample || context.actual_multisample == 1
        );
        OA_CHECK(
            context.actual_multisample == sampling.multisample || context.actual_multisample == 1
        );
        const auto expected = composed(plain, lights, visibility, depths);
        OA_CHECK(expected != plain);
        OA_CHECK(beyond_a_step(lit, expected) == 0);
        // The ground before the wall lit, the wall's top, nearer than the
        // light's depth reach, left alone, the ground under the translucent
        // face lit, the fogged ground lit less and the unseen not at all.
        const auto at = [&](uint32_t x, uint32_t y) {
            return std::size_t(y * size + x) * channels;
        };
        OA_CHECK(lit[at(16, 26)] > plain[at(16, 26)] + 20);
        OA_CHECK(lit[at(16, 18)] == plain[at(16, 18)]);
        OA_CHECK(lit[at(34, 12) + 2] > plain[at(34, 12) + 2] + 20);
        OA_CHECK(lit[at(24, 39)] > plain[at(24, 39)]);
        OA_CHECK(lit[at(24, 45)] == plain[at(24, 45)]);
        // Heat moves the picture's pixels along their rows, as the processor's.
        auto heated_sources = sources;
        heated_sources[0].heat = 1;
        heated_sources[3].heat = 2;
        heated_sources[3].phase = 1.25F;
        const Lights heated{heated_sources, {true, true, true}, 7.75};
        const auto shimmer = frame(&heated, supersample);
        const auto expected_shimmer = composed(plain, heated, visibility, depths);
        OA_CHECK(expected_shimmer != expected);
        OA_CHECK(beyond_a_step(shimmer, expected_shimmer) <= 2);
    }
    context.multisampling_allowed = true;
    // The first 128 lights alone are drawn; a pixel takes up to a dozen of
    // them, each of whose steps may round the other way.
    std::vector<Source> many;
    for (uint32_t light = 0; light < oa::app::renderer_effects::max_sources + 2; ++light)
        many.push_back(
            {float(light % 40) + 4, float(light / 40) * 6 + 4, 2, 3, 6, 1, 1, 1, 1, 0, 0, 0}
        );
    many.back() = {30, 30, 15.25F, 4, 6, 1, 1, 1, 2, 0, 0, 0};
    const auto plain = frame(nullptr, 1);
    const Lights crowded{many, {true, false, false}, 0};
    const auto crowded_frame = frame(&crowded, 1);
    OA_CHECK(beyond_steps(crowded_frame, composed(plain, crowded, visibility, depths), 12) == 0);
    const auto beyond_the_first = std::size_t(30 * size + 30) * channels;
    OA_CHECK(crowded_frame[beyond_the_first] == plain[beyond_the_first]);
    // Lights that reach no pixel leave the picture as drawn.
    const std::vector<Source> away{{-30, 10, 0, 5, 5, 1, 1, 1, 1, 1, 1, 0}};
    const Lights none_in_view{away, {true, true, true}, 0};
    OA_CHECK(frame(&none_in_view, 1) == plain);
    OA_CHECK(context.lights_drawn);
    // A card not allowed to add them leaves them to the caller.
    context.lights_allowed = false;
    const Lights lights{sources, {true, true, false}, 2.5};
    OA_CHECK(frame(&lights, 1) == plain);
    OA_CHECK(!context.lights_drawn);
}

/// An overlay canvas's colours as compose_overlay() takes them, ARGB8888
/// words, 0 where the canvas holds its key, and its bands with an opaque
/// pixel.
void overlay_words(
    const std::vector<uint8_t>& canvas,
    const std::array<uint8_t, 3>& key,
    uint32_t band_rows,
    uint32_t width,
    std::vector<uint8_t>& words,
    std::vector<uint8_t>& bands
) {
    const std::size_t pixels = canvas.size() / 3;
    const uint32_t height = uint32_t(pixels / width);
    words.assign(pixels * channels, 0);
    bands.assign((height + band_rows - 1) / band_rows, 0);
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        const uint8_t* at = canvas.data() + pixel * 3;
        if (std::equal(key.begin(), key.end(), at))
            continue;
        words[pixel * channels] = at[2];
        words[pixel * channels + 1] = at[1];
        words[pixel * channels + 2] = at[0];
        words[pixel * channels + 3] = full_channel;
        bands[pixel / width / band_rows] = 1;
    }
}

/// A picture left on the card is the picture read back, and the overlay the
/// card adds to it, then the display gamma, is what the processor adds
/// (renderer_live_overlay::compose): the canvas's own pixels, blends and
/// lines of text reduced to the palette, at every way of drawing, with and
/// without the lights. Frames left on the card one after another, nothing
/// waited for, each hold their own picture; a band the canvas painted and no
/// longer paints shows the picture again. A frame whose lights the caller
/// adds is read back; a context drawing on another's device leaves the
/// device to it.
void picture_on_card() {
    namespace overlay = oa::app::renderer_live_overlay;
    constexpr uint32_t size = 48;
    constexpr uint32_t band_rows = 4;
    const std::vector<uint8_t> atlas{90,  80,  70,  255, 150, 120, 80,  255, 90,  80,  70,
                                     255, 150, 120, 80,  255, 60,  90,  120, 255, 200, 200,
                                     200, 0,   150, 60,  60,  255, 255, 255, 255, 255};
    auto vertices = light_scene();
    using oa::app::renderer_effects::Source;
    const std::vector<Source> sources{
        {16, 22, 11, 14, 8, 1, 0.6F, 0.2F, 1.5F, 1, 0, 0},
        {24, 38, 19, 12, 8, 1, 1, 0.5F, 1, 1, 0, 0}
    };
    const Lights lights{sources, {true, true, false}, 2.5};
    Context context;
    std::vector<uint8_t> pixels;
    std::string error;
    const auto frame = [&](bool keep, const Lights* given, uint32_t supersample) {
        context.keep_on_card = keep;
        const auto result = render(
            context,
            vertices,
            atlas,
            light_atlas_width,
            1,
            1,
            size,
            size,
            classic_projection,
            pixels,
            error,
            supersample,
            nullptr,
            nullptr,
            nullptr,
            {},
            given
        );
        OA_CHECK(result == Result::success);
        return pixels;
    };
    // A palette of grey steps and a few colours, and a gamma that lifts the
    // darks.
    std::vector<uint8_t> palette(256 * overlay::palette_entry_bytes);
    for (uint32_t entry = 0; entry < 256; ++entry)
        for (uint32_t channel = 0; channel < 3; ++channel)
            palette[entry * 4 + channel] = entry < 200 ? uint8_t(entry * 255 / 199)
                                                       : uint8_t((entry * 37 + channel * 91) % 256);
    std::array<uint8_t, 256> gamma{};
    for (uint32_t level = 0; level < 256; ++level)
        gamma[level] = uint8_t(std::lround(std::pow(level / 255.0, 0.8) * 255));
    const std::array<uint8_t, 3> key{1, 0, 0};
    std::vector<uint8_t> canvas(std::size_t(size) * size * 3);
    const auto clear = [&] {
        for (std::size_t at = 0; at < canvas.size(); at += 3)
            std::copy(key.begin(), key.end(), canvas.begin() + std::ptrdiff_t(at));
    };
    const auto paint = [&](uint32_t left, uint32_t top, uint32_t w, uint32_t h, uint8_t level) {
        for (uint32_t y = top; y < top + h; ++y)
            for (uint32_t x = left; x < left + w; ++x)
                std::fill_n(canvas.begin() + std::ptrdiff_t((y * size + x) * 3), 3, level);
    };
    std::vector<overlay::Operation> operations{
        {4, 4, 30, 12, overlay::Kind::blend, {0, 0, 0}, 96, 0},
        {6, 6, 20, 1, overlay::Kind::shadow, {}, 0, 1},
        {6, 7, 20, 1, overlay::Kind::outline, {}, 0, 1},
        {8, 7, 9, 1, overlay::Kind::letter, {250, 240, 10}, 170, 1},
        {10, 20, 12, 3, overlay::Kind::outline, {}, 0, 2},
        {11, 21, 10, 1, overlay::Kind::letter, {20, 200, 250}, 60, 2},
        {-5, 40, 70, 30, overlay::Kind::blend, {200, 30, 30}, 300, 0},
        {30, 18, 14, 14, overlay::Kind::blend, {255, 255, 255}, 40, 0},
        {32, 25, 8, 1, overlay::Kind::letter, {0, 0, 0}, 254, 3}
    };
    const auto expected_overlay = [&](const std::vector<uint8_t>& rgba) {
        std::vector<uint8_t> rgb(std::size_t(size) * size * 3);
        for (std::size_t pixel = 0; pixel < rgb.size() / 3; ++pixel)
            std::copy_n(
                rgba.begin() + std::ptrdiff_t(pixel * 4), 3, rgb.begin() + std::ptrdiff_t(pixel * 3)
            );
        overlay::compose(rgb, size, size, canvas, key, operations, palette);
        std::vector<uint8_t> shown(rgba.size());
        for (std::size_t pixel = 0; pixel < rgb.size() / 3; ++pixel) {
            for (std::size_t channel = 0; channel < 3; ++channel)
                shown[pixel * 4 + channel] = gamma[rgb[pixel * 3 + channel]];
            shown[pixel * 4 + 3] = full_channel;
        }
        return shown;
    };
    overlay::Packed packed;
    std::vector<uint8_t> words;
    std::vector<uint8_t> bands;
    const auto add_overlay = [&]() {
        overlay::pack(operations, size, size, packed);
        overlay_words(canvas, key, band_rows, size, words, bands);
        const Overlay painted{words, bands, band_rows, &packed, palette, &gamma};
        OA_CHECK(compose_overlay(context, painted, error) == Result::success);
        OA_CHECK(composed(context) != nullptr);
        std::vector<uint8_t> shown;
        OA_CHECK(read_composed(context, shown, error) == Result::success);
        return shown;
    };
    // Nothing on the card yet: no overlay.
    {
        overlay::pack(operations, size, size, packed);
        clear();
        overlay_words(canvas, key, band_rows, size, words, bands);
        const Overlay painted{words, bands, band_rows, &packed, palette, &gamma};
        OA_CHECK(compose_overlay(context, painted, error) == Result::failed);
    }
    for (const uint32_t supersample : {1U, 2U, 4U})
        for (const Lights* given : {static_cast<const Lights*>(nullptr), &lights}) {
            const auto read = frame(false, given, supersample);
            OA_CHECK(!context.kept_on_card && !read.empty());
            OA_CHECK(frame(true, given, supersample).empty());
            OA_CHECK(context.kept_on_card);
            std::vector<uint8_t> picture;
            OA_CHECK(read_picture(context, picture, error) == Result::success);
            OA_CHECK(picture == read);
            clear();
            paint(0, 0, 3, 3, 120);
            paint(20, 6, 4, 2, 30);
            paint(40, 30, 6, 6, 250);
            const auto expected = expected_overlay(read);
            OA_CHECK(add_overlay() == expected);
            // The bands painted at the last overlay and clear now show the
            // picture again.
            clear();
            paint(10, 44, 5, 2, 60);
            OA_CHECK(add_overlay() == expected_overlay(read));
        }
    // Frames left on the card one after another, nothing waited for between
    // them, each overlaid on its own picture.
    std::vector<std::vector<uint8_t>> pictures;
    for (int shift = 0; shift < 3; ++shift) {
        for (auto& vertex : vertices)
            vertex.x += 1;
        pictures.push_back(frame(false, &lights, 2));
    }
    for (auto& vertex : vertices)
        vertex.x -= 3;
    clear();
    paint(5, 5, 2, 2, 90);
    for (int shift = 0; shift < 3; ++shift) {
        for (auto& vertex : vertices)
            vertex.x += 1;
        OA_CHECK(frame(true, &lights, 2).empty());
        OA_CHECK(add_overlay() == expected_overlay(pictures[std::size_t(shift)]));
    }
    // Lights the caller adds take the picture back.
    context.lights_allowed = false;
    OA_CHECK(!frame(true, &lights, 1).empty());
    OA_CHECK(!context.kept_on_card);
    context.lights_allowed = true;
    // A context on another's device draws the same picture and leaves the
    // device to it.
    SDL_GPUDevice* const shared = device(context);
    OA_CHECK(shared != nullptr);
    OA_CHECK(opened_device(context) == shared);
    const auto own = frame(false, &lights, 1);
    {
        Context borrowing;
        // Nothing is open before a device is shared or opened.
        OA_CHECK(opened_device(borrowing) == nullptr);
        borrowing.shared_device = shared;
        OA_CHECK(opened_device(borrowing) == shared);
        OA_CHECK(device(borrowing) == shared);
        std::vector<uint8_t> borrowed;
        OA_CHECK(
            render(
                borrowing,
                vertices,
                atlas,
                light_atlas_width,
                1,
                1,
                size,
                size,
                classic_projection,
                borrowed,
                error,
                1,
                nullptr,
                nullptr,
                nullptr,
                {},
                &lights
            ) == Result::success
        );
        OA_CHECK(borrowed == own);
    }
    OA_CHECK(frame(false, &lights, 1) == own);
}

/// A frame of model draws on the card (ModelDraws), and the vertices its
/// triangles give the scene's fragment stage, as the frame's own.
struct ModelFrame {
    std::vector<uint32_t> corners{};
    std::vector<ModelInstance> instances{};
    std::vector<float> positions{};
    std::vector<oa::formats::objects3d::FixedVector3> root_prefix_points{};
    std::vector<RootPrefixPose> root_prefix_poses{};
    std::vector<uint32_t> piece_frames{};
    std::vector<float> textures{};
    std::vector<uint32_t> indices{};
    std::vector<ModelRun> runs{};
    std::vector<uint32_t> listed{};
    std::vector<ModelGroup> groups{};
    std::vector<ShadowCast> casts{};
    std::vector<uint32_t> cast_listed{};
    std::vector<ShadowGroup> cast_groups{};
    ShadowMap shadow_map{};
    std::size_t shadow_vertex{};
    std::size_t shadow_ground{};

    /// The draws, borrowing the frame.
    [[nodiscard]] ModelDraws draws(uint64_t revision) const {
        ModelDraws result{
            corners,
            revision,
            instances,
            positions,
            piece_frames,
            textures,
            indices,
            runs,
            casts,
            shadow_map,
            shadow_vertex,
            shadow_ground
        };
        result.root_prefix_points = root_prefix_points;
        result.root_prefix_poses = root_prefix_poses;
        result.listed = listed;
        result.groups = groups;
        result.cast_listed = cast_listed;
        result.cast_groups = cast_groups;
        return result;
    }

    /// The vertex a corner of an instance gives: its place, the atlas place
    /// its piece's frame and its corner take, and the instance's brightness.
    [[nodiscard]] Vertex vertex(uint32_t instance, uint32_t corner) const {
        const auto& drawn = instances[instance];
        const uint32_t place = corners[2 * (drawn.corners + corner)];
        const uint32_t texture = corners[2 * (drawn.corners + corner) + 1];
        const uint32_t at = 3 * (drawn.positions + (place & 0xffffU));
        const bool first = (piece_frames[drawn.pieces + (place >> model_piece_shift)] &
                            model_piece_first_frame) != 0;
        const uint32_t slot = first ? texture & 0x3fffU : (texture >> model_texture_bits) & 0x3fffU;
        const uint32_t polygon_corner = (texture >> model_polygon_corner_shift) & 3U;
        const float* places = textures.data() + 4 * (drawn.textures + slot);
        std::array<float, 3> local{};
        if (drawn.root_prefix == 0) {
            local = {positions[at], positions[at + 1], positions[at + 2]};
        } else {
            const auto& pose = root_prefix_poses[drawn.root_prefix - 1];
            const auto point = oa::app::place_root_prefix_point(
                root_prefix_points[pose.first_point + (place & 0xffffU)],
                {pose.sine, pose.cosine},
                {pose.placement[0], pose.placement[1], pose.placement[2]}
            );
            constexpr float fixed_scale = oa::app::root_prefix_fixed_scale;
            local = {point.x / fixed_scale, point.y / fixed_scale, -(point.z / fixed_scale)};
        }
        Vertex made{};
        made.x = drawn.origin[0] + local[0];
        made.height = drawn.origin[1] + local[1];
        made.z = drawn.origin[2] + local[2];
        made.u = places[polygon_corner == 1 || polygon_corner == 2 ? 2 : 0];
        made.v = places[polygon_corner >= 2 ? 3 : 1];
        made.brightness = drawn.brightness;
        return made;
    }

    /// The frame's vertices with each run's triangles in their place.
    [[nodiscard]] std::vector<Vertex> expanded(std::span<const Vertex> frame) const {
        std::vector<Vertex> out;
        std::size_t next = 0;
        for (const auto& run : runs) {
            out.insert(
                out.end(),
                frame.begin() + std::ptrdiff_t(next),
                frame.begin() + std::ptrdiff_t(run.vertex)
            );
            next = run.vertex;
            for (uint32_t at = 0; at < run.index_count; ++at) {
                const uint32_t index = indices[run.first_index + at];
                out.push_back(
                    vertex(run.first_instance + (index >> model_corner_bits), index & 0xffffU)
                );
            }
        }
        out.insert(out.end(), frame.begin() + std::ptrdiff_t(next), frame.end());
        return out;
    }
};

/// Refuses malformed raw prefixes before opening any graphics device.
void root_prefix_packet_validation() {
    constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
    ModelFrame models;
    models.corners = {0, 0, 1, 0, 2, 0};
    models.root_prefix_points = {{0, 0, 0}, {fixed, 0, 0}, {0, 0, -fixed}};
    models.root_prefix_poses = {{0, 3, 0, root_prefix_coefficient_one, {}}};
    models.piece_frames = {0};
    models.textures = {0, 0, 1, 1};
    models.indices = {0, 1, 2};
    models.runs = {{0, 0, 3, 0}};
    models.instances = {{0, 3, 0, 3, 0, 1, 0, 1, 1, {}, 1}};
    Scene scene;
    scene.context.device_unavailable = true;
    OA_CHECK(scene.context.root_prefix_counts.instances == 0);
    OA_CHECK(scene.context.root_prefix_counts.surface_indices == 0);
    const auto invoke = [&](const ModelFrame& frame) {
        const auto draws = frame.draws(1);
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            small_target,
            small_target,
            classic_projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            nullptr,
            nullptr,
            {},
            nullptr,
            &draws
        );
    };
    scene.context.root_prefix_counts = {7, 11};
    OA_CHECK(invoke(models) == Result::unavailable);
    OA_CHECK(scene.context.root_prefix_counts.instances == 0);
    OA_CHECK(scene.context.root_prefix_counts.surface_indices == 0);
    const auto refuses = [&](const auto& change) {
        auto broken = models;
        change(broken);
        scene.pixels.assign(channels, full_channel);
        scene.context.root_prefix_counts = {7, 11};
        OA_CHECK(invoke(broken) == Result::failed);
        OA_CHECK(scene.pixels.empty() && !scene.error.empty());
        OA_CHECK(scene.context.root_prefix_counts.instances == 0);
        OA_CHECK(scene.context.root_prefix_counts.surface_indices == 0);
    };
    refuses([](auto& frame) { frame.instances[0].root_prefix = 2; });
    refuses([](auto& frame) { frame.instances[0].positions = 1; });
    refuses([](auto& frame) { ++frame.instances[0].position_count; });
    refuses([](auto& frame) { frame.root_prefix_poses.clear(); });
    refuses([](auto& frame) { ++frame.root_prefix_poses[0].point_count; });
    refuses([](auto& frame) { frame.root_prefix_poses[0].first_point = UINT32_MAX; });
    refuses([](auto& frame) { frame.root_prefix_poses[0].point_count = 0; });
    refuses([](auto& frame) { frame.root_prefix_poses[0].sine = root_prefix_coefficient_one + 1; });
    refuses([](auto& frame) {
        frame.root_prefix_poses[0].cosine = -root_prefix_coefficient_one - 1;
    });
    refuses([](auto& frame) {
        frame.root_prefix_points[0].x = oa::app::root_prefix_coordinate_limit + 1;
    });
    refuses([](auto& frame) {
        frame.root_prefix_poses[0].placement[0] = oa::app::root_prefix_local_limit + 1;
    });
    refuses([](auto& frame) { frame.root_prefix_poses[0].placement[2] = INT32_MIN; });
    refuses([](auto& frame) { frame.instances[0].origin[0] = coordinate_limit; });
}

/// Validate origins and translated ranges before any graphics device is opened.
void model_origin_validation() {
    ModelFrame models;
    models.corners = {0, 0, 1, 0, 2, 0};
    models.positions = {0, 0, 0, 1, 0, 0, 0, 0, 1};
    models.piece_frames = {0};
    models.textures = {0, 0, 1, 1};
    models.indices = {0, 1, 2};
    models.runs = {{0, 0, 3, 0}};
    models.instances = {{0, 3, 0, 3, 0, 1, 0, 1, 1}};
    Scene scene;
    scene.context.device_unavailable = true;
    const auto result = [&](const ModelFrame& frame) {
        const auto draws = frame.draws(1);
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            small_target,
            small_target,
            classic_projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            nullptr,
            nullptr,
            {},
            nullptr,
            &draws
        );
    };
    OA_CHECK(result(models) == Result::unavailable);
    constexpr float limit = 32768;
    for (std::size_t axis = 0; axis < 3; ++axis)
        for (const float invalid :
             {std::numeric_limits<float>::quiet_NaN(),
              std::numeric_limits<float>::infinity(),
              -std::numeric_limits<float>::infinity(),
              std::nextafter(limit, std::numeric_limits<float>::infinity()),
              std::nextafter(-limit, -std::numeric_limits<float>::infinity())}) {
            auto broken = models;
            broken.instances[0].origin[axis] = invalid;
            OA_CHECK(result(broken) == Result::failed);
            OA_CHECK(scene.pixels.empty());
        }
    for (std::size_t axis = 0; axis < 3; ++axis) {
        auto translated = models;
        translated.instances[0].origin[axis] = limit;
        translated.positions[axis] = 1;
        OA_CHECK(result(translated) == Result::failed);
        translated.instances[0].origin[axis] = -limit;
        translated.positions[axis] = -1;
        OA_CHECK(result(translated) == Result::failed);
        translated.positions[axis] = 0;
        OA_CHECK(result(translated) == Result::unavailable);
    }
    // An unreferenced pose can widen the whole list's box. Only this
    // instance's own range must fit after its origin is added.
    models.positions.insert(models.positions.end(), {limit, limit, limit});
    models.instances[0].origin = {16, 16, 16};
    models.instances.push_back(models.instances[0]);
    models.instances.back().origin = {-16, -16, -16};
    OA_CHECK(result(models) == Result::unavailable);
    models.instances.back().position_count = 4;
    models.instances.back().origin = {16, 16, 16};
    OA_CHECK(result(models) == Result::failed);
}

/// Adds a box of six faces, two pieces of three faces each, as a type's
/// triangle corners: every face a fan of two triangles from its first
/// corner, its first and running textures two of three.
void add_box_type(ModelFrame& frame) {
    constexpr std::array<std::array<uint32_t, 4>, 6> faces{
        {{0, 1, 2, 3}, {7, 6, 5, 4}, {0, 4, 5, 1}, {1, 5, 6, 2}, {2, 6, 7, 3}, {3, 7, 4, 0}}
    };
    for (uint32_t face = 0; face < faces.size(); ++face)
        for (const uint32_t corner : {0U, 1U, 2U, 0U, 2U, 3U}) {
            frame.corners.push_back(faces[face][corner] | (face / 3) << model_piece_shift);
            frame.corners.push_back(
                face % 3 | ((face + 1) % 3) << model_texture_bits |
                corner << model_polygon_corner_shift
            );
        }
}

/// Adds boxes of two sizes about a 40 by 48 frame, turned and lifted, as
/// instances of the box type (add_box_type), each with its own textures in
/// the 4 by 2 atlas: a texel, two across or two down.
///
/// @param[in,out] models the model draws
/// @param box_count the boxes
void add_boxes(ModelFrame& models, uint32_t box_count) {
    constexpr uint32_t corners_a_box = 36;
    constexpr uint32_t atlas_width = 4;
    constexpr uint32_t atlas_height = 2;
    for (uint32_t box = 0; box < box_count; ++box) {
        const float x = 3.25F + float(box * 7 % 33);
        const float z = 4.5F + float(box * 13 % 31);
        const float h = float(box % 5) * 0.75F;
        const float side = box % 2 == 0 ? 2.5F : 4.125F;
        const float turn = float(box) * 0.37F;
        const float across = std::cos(turn) * side;
        const float down = std::sin(turn) * side;
        ModelInstance instance;
        instance.corners = 0;
        instance.corner_count = corners_a_box;
        instance.positions = uint32_t(models.positions.size() / 3);
        instance.position_count = 8;
        instance.pieces = uint32_t(models.piece_frames.size());
        instance.piece_count = 2;
        instance.textures = uint32_t(models.textures.size() / 4);
        instance.texture_count = 3;
        instance.brightness = box % 3 == 0 ? 1.0F : 0.55F + float(box % 7) * 0.05F;
        for (const float top : {h, h + side})
            for (const auto& [dx, dz] :
                 {std::pair{0.0F, 0.0F},
                  std::pair{across, down},
                  std::pair{across - down, down + across},
                  std::pair{-down, across}})
                models.positions.insert(models.positions.end(), {x + dx, top, z + dz});
        models.piece_frames.insert(models.piece_frames.end(), {box % 2, (box / 2) % 2});
        for (uint32_t slot = 0; slot < 3; ++slot) {
            const uint32_t texel = (box + slot) % 8;
            const float u0 = (float(texel % atlas_width) + 0.5F) / atlas_width;
            const float v0 = (float(texel / atlas_width) + 0.5F) / atlas_height;
            const bool wide = slot == 1 && texel % atlas_width < atlas_width - 1;
            const bool tall = slot == 2 && texel / atlas_width == 0;
            models.textures.insert(
                models.textures.end(),
                {u0, v0, wide ? u0 + 1.0F / atlas_width : u0, tall ? v0 + 1.0F / atlas_height : v0}
            );
        }
        models.instances.push_back(instance);
    }
}

/// Model draws render() draws on the card give the picture their triangles
/// give as the frame's own vertices, to the byte: in the frame's order
/// among its vertices, before and after a half transparent face and a kept
/// ground, with one sample, multisampled and supersampled, and in the
/// surface the lights reach. Corners added under the same revision are
/// added to those the card keeps; a new revision replaces them. Draws that
/// do not hold together are refused, as are any where the card may not
/// draw them.
void card_models() {
    constexpr uint32_t size = 40;
    constexpr uint32_t atlas_width = 4;
    constexpr uint32_t atlas_height = 2;
    const std::vector<uint8_t> atlas{200, 40,  40,  255, 40,  200, 40,  255, 40,  40,  200,
                                     255, 200, 200, 40,  255, 40,  200, 200, 255, 200, 40,
                                     200, 255, 120, 120, 120, 255, 250, 250, 250, 255};
    ModelFrame models;
    add_box_type(models);
    constexpr uint32_t box_count = 600;
    constexpr uint32_t corners_a_box = 36;
    add_boxes(models, box_count);
    // The frame: ground, then boxes, a half transparent face over them, and
    // the rest of the boxes over that.
    std::vector<Vertex> frame;
    const auto quad =
        [&](
            float left, float right, float front, float back, float height, float u, float opacity
        ) {
            Vertex a{left, height, front, u, 0.25F};
            a.opacity = opacity;
            Vertex b = a, c = a, d = a;
            b.x = c.x = right;
            c.z = d.z = back;
            frame.insert(frame.end(), {a, b, d, b, c, d});
        };
    quad(0, 40, 0, 48, 0, 0.875F, 1);
    quad(0, 40, 0, 48, 0.25F, 0.625F, 1);
    const std::size_t ground = frame.size();
    // The faces drawn: every face but one in five.
    const auto add_run = [&](uint32_t first, uint32_t last, std::size_t vertex) {
        ModelRun run{vertex, uint32_t(models.indices.size()), 0, first};
        for (uint32_t box = first; box < last; ++box)
            for (uint32_t corner = 0; corner < corners_a_box; ++corner)
                if ((box + corner / 6) % 5 != 0)
                    models.indices.push_back((box - first) << model_corner_bits | corner);
        run.index_count = uint32_t(models.indices.size()) - run.first_index;
        models.runs.push_back(run);
    };
    add_run(0, 150, ground);
    quad(6, 30, 8, 36, 3, 0.375F, 0.5F);
    add_run(150, 150 + model_run_instances, frame.size());
    add_run(150 + model_run_instances, box_count, frame.size());
    quad(20, 36, 2, 20, 1, 0.125F, 0.6F);
    const auto expanded = models.expanded(frame);
    OA_CHECK(expanded.size() > frame.size() + 3 * 2000);
    Context context;
    Context reference;
    std::vector<uint8_t> drawn;
    std::vector<uint8_t> expected;
    std::string error;
    const auto both = [&](uint32_t supersample,
                          const KeptGround* kept,
                          const Lights* lights,
                          const ModelFrame& drawn_models,
                          uint64_t revision,
                          const std::array<float, 12>& camera = classic_projection) {
        const auto draws = drawn_models.draws(revision);
        const auto vertices = drawn_models.expanded(frame);
        const bool on_card = render(
                                 context,
                                 frame,
                                 atlas,
                                 atlas_width,
                                 atlas_height,
                                 1,
                                 size,
                                 size,
                                 camera,
                                 drawn,
                                 error,
                                 supersample,
                                 nullptr,
                                 nullptr,
                                 kept,
                                 {},
                                 lights,
                                 &draws
                             ) == Result::success;
        const KeptGround reference_kept{kept ? kept->vertex_count : 0, kept ? kept->revision : 0};
        const bool from_vertices = render(
                                       reference,
                                       vertices,
                                       atlas,
                                       atlas_width,
                                       atlas_height,
                                       1,
                                       size,
                                       size,
                                       camera,
                                       expected,
                                       error,
                                       supersample,
                                       nullptr,
                                       nullptr,
                                       &reference_kept,
                                       {},
                                       lights
                                   ) == Result::success;
        return on_card && from_vertices && !drawn.empty() && drawn == expected;
    };
    using oa::app::renderer_effects::Source;
    const std::vector<Source> sources{
        {12, 20, 9, 10, 8, 1, 0.6F, 0.2F, 1.5F, 1, 0, 0},
        {28, 14, 6, 9, 6, 0.3F, 0.6F, 1, 2, 0, 0, 0}
    };
    const Lights lights{sources, {true, true, false}, 1.5};
    // A repeated pose has one vertex range, with each instance translated
    // independently. Texture frames, teams and brightness remain per draw.
    auto shared = models;
    shared.positions.assign(models.positions.begin(), models.positions.begin() + 24);
    for (std::size_t at = 0; at < shared.positions.size(); at += 3) {
        shared.positions[at] -= 3.25F;
        shared.positions[at + 2] -= 4.5F;
    }
    for (uint32_t box = 0; box < box_count; ++box) {
        auto& instance = shared.instances[box];
        instance.positions = 0;
        instance.origin = {
            3.25F + float(box * 7 % 33), float(box % 5) * 0.75F, 4.5F + float(box * 13 % 31)
        };
    }
    OA_CHECK(shared.positions.size() * box_count == models.positions.size());
    for (const bool multisampling : {true, false})
        for (const uint32_t supersample : {1U, 2U, 4U}) {
            context.multisampling_allowed = reference.multisampling_allowed = multisampling;
            OA_CHECK(both(supersample, nullptr, nullptr, models, 5));
            const KeptGround kept{ground, 3};
            OA_CHECK(both(supersample, &kept, nullptr, models, 5));
            OA_CHECK(both(supersample, &kept, &lights, models, 5));
            OA_CHECK(context.lights_drawn == reference.lights_drawn);
            OA_CHECK(both(supersample, &kept, &lights, shared, 5));
            OA_CHECK(context.lights_drawn == reference.lights_drawn);
        }
    context.multisampling_allowed = reference.multisampling_allowed = true;
    // Negative and large world coordinates remain visible through a
    // compensating camera translation. Compare actual pixels with the
    // processor-expanded positions, including fractional origins.
    constexpr std::array<std::array<float, 3>, 2> origins{
        {{-128.00390625F, -64.0625F, -256.015625F}, {30000.125F, 30000.375F, 30000.625F}}
    };
    for (const auto& offset : origins) {
        auto translated = shared;
        constexpr float fixed_fraction = 1.0F / 65536.0F;
        constexpr float sample_edge_shift = 0.25F;
        translated.positions[0] -= fixed_fraction;
        translated.positions[3] += fixed_fraction;
        for (auto& instance : translated.instances)
            for (std::size_t axis = 0; axis < offset.size(); ++axis)
                instance.origin[axis] += offset[axis];
        // A local Q16 difference can round away at a large origin. Keep
        // the left edge at a pixel centre to exercise that rounding.
        for (auto& instance : translated.instances)
            instance.origin[0] += sample_edge_shift;
        auto camera = classic_projection;
        for (std::size_t row = 0; row < offset.size(); ++row)
            camera[row * 4 + 3] -= camera[row * 4] * offset[0] + camera[row * 4 + 1] * offset[1] +
                                   camera[row * 4 + 2] * offset[2];
        OA_CHECK(both(1, nullptr, nullptr, translated, 5, camera));
        OA_CHECK(both(2, nullptr, nullptr, translated, 5, camera));
        std::vector<uint8_t> without_models;
        OA_CHECK(
            render(
                reference,
                frame,
                atlas,
                atlas_width,
                atlas_height,
                1,
                size,
                size,
                camera,
                without_models,
                error,
                2
            ) == Result::success
        );
        OA_CHECK(without_models != drawn);
    }
    // The models change the picture.
    std::vector<uint8_t> bare;
    OA_CHECK(
        render(
            reference,
            frame,
            atlas,
            atlas_width,
            atlas_height,
            1,
            size,
            size,
            classic_projection,
            bare,
            error,
            2
        ) == Result::success
    );
    OA_CHECK(bare != expected);
    // A second type, a triangle, added under the same revision: the boxes'
    // corners stay on the card, the triangle's go up.
    auto grown = models;
    const auto triangle_corners = uint32_t(grown.corners.size() / 2);
    for (const uint32_t corner : {0U, 1U, 2U}) {
        grown.corners.push_back(corner);
        grown.corners.push_back(1 | 1 << model_texture_bits | corner << model_polygon_corner_shift);
    }
    ModelInstance triangle = grown.instances[3];
    triangle.corners = triangle_corners;
    triangle.corner_count = 3;
    grown.instances.push_back(triangle);
    grown.runs.back().index_count += 3;
    grown.indices.insert(
        grown.indices.end(),
        {(box_count - 150 - model_run_instances) << model_corner_bits | 0U,
         (box_count - 150 - model_run_instances) << model_corner_bits | 1U,
         (box_count - 150 - model_run_instances) << model_corner_bits | 2U}
    );
    {
        const auto grown_expanded = grown.expanded(frame);
        const auto grown_draws = grown.draws(5);
        OA_CHECK(
            render(
                context,
                frame,
                atlas,
                atlas_width,
                atlas_height,
                1,
                size,
                size,
                classic_projection,
                drawn,
                error,
                2,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                &grown_draws
            ) == Result::success
        );
        OA_CHECK(
            render(
                reference,
                grown_expanded,
                atlas,
                atlas_width,
                atlas_height,
                1,
                size,
                size,
                classic_projection,
                expected,
                error,
                2
            ) == Result::success
        );
        OA_CHECK(drawn == expected);
    }
    // Other corners under a new revision replace them.
    auto turned = models;
    for (std::size_t at = 1; at < turned.corners.size(); at += 2) {
        const uint32_t first = turned.corners[at] & 0x3fffU;
        turned.corners[at] = (turned.corners[at] & ~0x3fffU) | (first + 1) % 3;
    }
    OA_CHECK(both(2, nullptr, nullptr, turned, 6));
    const auto turned_picture = drawn;
    OA_CHECK(both(2, nullptr, nullptr, models, 5));
    OA_CHECK(drawn != turned_picture);

    // Draws that do not hold together, each refused with the frame.
    const auto refused = [&](const ModelFrame& broken) {
        const auto broken_draws = broken.draws(5);
        drawn.assign(1, 1);
        return render(
                   context,
                   frame,
                   atlas,
                   atlas_width,
                   atlas_height,
                   1,
                   size,
                   size,
                   classic_projection,
                   drawn,
                   error,
                   1,
                   nullptr,
                   nullptr,
                   nullptr,
                   {},
                   nullptr,
                   &broken_draws
               ) == Result::failed &&
               drawn.empty() && !error.empty();
    };
    auto broken = models;
    broken.indices[4] = 35U | 1U << model_corner_bits;
    broken.indices[5] = 36U;
    OA_CHECK(refused(broken));
    broken = models;
    broken.indices[0] = model_run_instances << model_corner_bits;
    OA_CHECK(refused(broken));
    broken = models;
    broken.runs[0].vertex = frame.size() + 1;
    OA_CHECK(refused(broken));
    broken = models;
    std::swap(broken.runs[0], broken.runs[1]);
    OA_CHECK(refused(broken));
    broken = models;
    broken.positions[7] = std::numeric_limits<float>::quiet_NaN();
    OA_CHECK(refused(broken));
    broken = models;
    broken.textures[2] = 1.5F;
    OA_CHECK(refused(broken));
    broken = models;
    broken.instances[2].position_count = 7;
    OA_CHECK(refused(broken));
    broken = models;
    broken.instances[2].texture_count = 2;
    OA_CHECK(refused(broken));
    broken = models;
    broken.instances[9].positions = uint32_t(broken.positions.size() / 3);
    OA_CHECK(refused(broken));
    broken = models;
    broken.piece_frames[1] = 32;
    OA_CHECK(refused(broken));
    broken = models;
    broken.instances[1].brightness = 1.25F;
    OA_CHECK(refused(broken));
    broken = models;
    broken.runs[0].index_count -= 1;
    OA_CHECK(refused(broken));
    context.models_allowed = false;
    OA_CHECK(!draws_models(context));
    OA_CHECK(refused(models));
    context.models_allowed = true;
    OA_CHECK(draws_models(context));
    OA_CHECK(both(1, nullptr, nullptr, models, 5));
}

/// Whether a cast in its type's group takes a corner of its type: one of a
/// piece its kind takes, and not of the image key where its kind leaves
/// that out.
bool cast_takes(const ModelFrame& models, const ShadowCast& cast, uint32_t corner) {
    const auto& instance = models.instances[cast.instance];
    const uint32_t place = models.corners[2 * (instance.corners + corner)];
    const uint32_t drawn = models.corners[2 * (instance.corners + corner) + 1];
    const uint32_t word = models.piece_frames[instance.pieces + (place >> model_piece_shift)];
    return cast.kind == shadow_cast_sheared
               ? (word & model_piece_silhouette) != 0
               : (word & model_piece_cast) != 0 && (drawn & model_image_key_bit) == 0;
}

/// The light the shadows' map leaves at each texel's centre, as the card
/// casts it: each cast's triangles laid as its kind lays them from their
/// corners' whole pixels from the model's place, in the groups' order, a
/// texel taking a cast's light once, where it holds no depth of the same
/// cast's (or its cut's), and not where the corners' height above the base
/// does not pass the cast's.
std::vector<float> expected_shadow_map(const ModelFrame& models, const ShadowMap& map) {
    std::vector<float> light(std::size_t{map.width} * map.height, 1.0F);
    std::vector<float> depth(light.size(), 1.0F);
    const auto add = [&](const ShadowCast& cast, std::span<const uint32_t> corners) {
        const auto& instance = models.instances[cast.instance];
        std::array<std::array<float, 3>, 3> laid{};
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const uint32_t place = models.corners[2 * (instance.corners + corners[corner])];
            const float* point =
                models.positions.data() + 3 * (instance.positions + (place & 0xffffU));
            // The whole pixels from the model's place.
            const float whole_x = std::floor((instance.origin[0] + point[0]) - cast.across);
            const float whole_y = std::floor((instance.origin[1] + point[1]) - cast.base);
            const float whole_z = std::floor((instance.origin[2] + point[2]) - cast.down);
            const float across =
                cast.across + (cast.kind == shadow_cast_cut ? whole_x : whole_x + 5);
            const float down = cast.down - cast.ground_half + whole_z;
            const float lean = std::floor(whole_y * 0.25F);
            laid[corner] = cast.kind == shadow_cast_sheared
                               ? std::array{across + lean, down - lean, whole_y}
                               : std::array{across, down - std::floor(whole_y * 0.5F), whole_y};
        }
        for (uint32_t y = 0; y < map.height; ++y)
            for (uint32_t x = 0; x < map.width; ++x) {
                const float px = map.left + (float(x) + 0.5F) * map.scale;
                const float py = map.top + (float(y) + 0.5F) * map.scale;
                const auto& [a, b, c] = laid;
                // Rows run down: a triangle whose corners run anticlockwise
                // casts nothing.
                const float area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
                if (!(area > 0))
                    continue;
                const float wb = ((px - a[0]) * (c[1] - a[1]) - (py - a[1]) * (c[0] - a[0])) / area;
                const float wc = ((b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0])) / area;
                const float wa = 1 - wb - wc;
                if (wa < 0 || wb < 0 || wc < 0 ||
                    wa * a[2] + wb * b[2] + wc * c[2] <= cast.least_height)
                    continue;
                const std::size_t at = std::size_t{y} * map.width + x;
                if (cast.depth == depth[at])
                    continue;
                depth[at] = cast.depth;
                light[at] *= cast.light;
            }
    };
    for (const auto& group : models.cast_groups)
        for (uint32_t listed = 0; listed < group.listed_count; ++listed) {
            const auto& cast = models.casts[models.cast_listed[group.first_listed + listed]];
            for (uint32_t first = 0; first + 2 < group.corner_count; first += 3)
                if (cast_takes(models, cast, first))
                    add(cast, std::array{first, first + 1, first + 2});
        }
    return light;
}

/// Instances drawn in their type's groups give the picture their triangles
/// give in runs, to the byte, once the runs leave out what a group does: a
/// piece its instance does not draw, a texture with no frame, a polygon of
/// the image key where the instance draws its picture, and a face turned
/// away. The groups fall among the frame's vertices in its order, with one
/// sample and supersampled, and in the surface the lights reach. Groups
/// that do not hold together are refused.
void card_model_groups() {
    constexpr uint32_t size = 40;
    constexpr uint32_t atlas_width = 4;
    constexpr uint32_t atlas_height = 2;
    const std::vector<uint8_t> atlas{200, 40,  40,  255, 40,  200, 40,  255, 40,  40,  200,
                                     255, 200, 200, 40,  255, 40,  200, 200, 255, 200, 40,
                                     200, 255, 120, 120, 120, 255, 250, 250, 250, 255};
    constexpr uint32_t box_count = 300;
    constexpr uint32_t corners_a_box = 36;
    constexpr uint32_t key_face = 5;
    ModelFrame models;
    add_box_type(models);
    for (uint32_t corner = key_face * 6; corner < corners_a_box; ++corner)
        models.corners[2 * corner + 1] |= model_image_key_bit;
    add_boxes(models, box_count);
    // The second piece undrawn in one box in four; the picture drawn in one
    // in three; the third texture unfound in one in seven.
    for (uint32_t box = 0; box < box_count; ++box) {
        const auto& instance = models.instances[box];
        for (uint32_t piece = 0; piece < instance.piece_count; ++piece)
            models.piece_frames[instance.pieces + piece] |=
                (piece == 1 && box % 4 == 3 ? 0 : model_piece_drawn) |
                (box % 3 == 0 ? model_piece_picture : 0);
        if (box % 7 == 0)
            std::fill_n(
                models.textures.begin() + 4 * (instance.textures + 2), 4, model_texture_unfound
            );
    }
    const auto& camera = classic_projection;
    // A triangle's area in the picture, whose rows run down: positive where
    // its corners run clockwise, as the card draws a face.
    const auto area = [&](uint32_t box, uint32_t first) {
        std::array<std::array<float, 2>, 3> points{};
        for (uint32_t corner = 0; corner < 3; ++corner) {
            const auto made = models.vertex(box, first + corner);
            points[corner] = {
                camera[0] * made.x + camera[1] * made.height + camera[2] * made.z + camera[3],
                camera[4] * made.x + camera[5] * made.height + camera[6] * made.z + camera[7]
            };
        }
        return (double(points[1][0]) - points[0][0]) * (double(points[2][1]) - points[0][1]) -
               (double(points[1][1]) - points[0][1]) * (double(points[2][0]) - points[0][0]);
    };
    // A box with a face all but edge on is left out: the card and these
    // sums may round its area to either side.
    const auto clear_faces = [&](uint32_t box) {
        for (uint32_t first = 0; first < corners_a_box; first += 3)
            if (std::abs(area(box, first)) < 0.5)
                return false;
        return true;
    };
    std::vector<Vertex> frame;
    const auto quad =
        [&](
            float left, float right, float front, float back, float height, float u, float opacity
        ) {
            Vertex a{left, height, front, u, 0.25F};
            a.opacity = opacity;
            Vertex b = a, c = a, d = a;
            b.x = c.x = right;
            c.z = d.z = back;
            frame.insert(frame.end(), {a, b, d, b, c, d});
        };
    // The runs draw each box alone, in the groups' order, with the triangles
    // its group draws.
    ModelFrame runs = models;
    const auto add_group = [&](const std::vector<uint32_t>& boxes, std::size_t vertex) {
        ModelGroup group{vertex, uint32_t(models.listed.size()), 0, corners_a_box};
        for (const uint32_t box : boxes) {
            if (!clear_faces(box))
                continue;
            models.listed.push_back(box);
            ++group.listed_count;
            const auto& instance = models.instances[box];
            ModelRun run{vertex, uint32_t(runs.indices.size()), 0, box};
            for (uint32_t first = 0; first < corners_a_box; first += 3) {
                const uint32_t face = first / 6;
                const uint32_t word = models.piece_frames[instance.pieces + face / 3];
                const uint32_t slot =
                    (word & model_piece_first_frame) != 0 ? face % 3 : (face + 1) % 3;
                if ((word & model_piece_drawn) == 0 ||
                    models.textures[4 * (instance.textures + slot)] < 0 ||
                    ((word & model_piece_picture) != 0 && face == key_face) ||
                    !(area(box, first) > 0))
                    continue;
                runs.indices.insert(runs.indices.end(), {first, first + 1, first + 2});
            }
            run.index_count = uint32_t(runs.indices.size()) - run.first_index;
            runs.runs.push_back(run);
        }
        models.groups.push_back(group);
    };
    quad(0, 40, 0, 48, 0, 0.875F, 1);
    std::vector<uint32_t> first_boxes;
    for (uint32_t box = 150; box-- > 0;)
        first_boxes.push_back(box);
    add_group(first_boxes, frame.size());
    quad(6, 30, 8, 36, 3, 0.375F, 0.5F);
    std::vector<uint32_t> second_boxes;
    for (uint32_t box = 150; box < box_count; ++box)
        second_boxes.push_back(box);
    add_group(second_boxes, frame.size());
    quad(20, 36, 2, 20, 1, 0.125F, 0.6F);
    OA_CHECK(models.listed.size() > box_count / 2 && runs.indices.size() > 3 * 1000);
    OA_CHECK(runs.indices.size() < models.listed.size() * corners_a_box);
    Context context;
    Context reference;
    std::vector<uint8_t> drawn;
    std::vector<uint8_t> expected;
    std::string error;
    using oa::app::renderer_effects::Source;
    const std::vector<Source> sources{
        {12, 20, 9, 10, 8, 1, 0.6F, 0.2F, 1.5F, 1, 0, 0},
        {28, 14, 6, 9, 6, 0.3F, 0.6F, 1, 2, 0, 0, 0}
    };
    const Lights lights{sources, {true, true, false}, 1.5};
    const auto drawn_by = [&](const ModelFrame& drawing, uint32_t supersample, const Lights* lit) {
        const auto draws = drawing.draws(1);
        return render(
            context,
            frame,
            atlas,
            atlas_width,
            atlas_height,
            1,
            size,
            size,
            camera,
            drawn,
            error,
            supersample,
            nullptr,
            nullptr,
            nullptr,
            {},
            lit,
            &draws
        );
    };
    for (const uint32_t supersample : {1U, 2U})
        for (const Lights* lit : {static_cast<const Lights*>(nullptr), &lights}) {
            OA_CHECK(drawn_by(models, supersample, lit) == Result::success);
            const auto grouped = drawn;
            const auto vertices = runs.expanded(frame);
            OA_CHECK(
                render(
                    reference,
                    vertices,
                    atlas,
                    atlas_width,
                    atlas_height,
                    1,
                    size,
                    size,
                    camera,
                    expected,
                    error,
                    supersample,
                    nullptr,
                    nullptr,
                    nullptr,
                    {},
                    lit
                ) == Result::success
            );
            OA_CHECK(!grouped.empty() && grouped == expected);
        }
    auto broken = models;
    broken.listed[0] = box_count;
    OA_CHECK(drawn_by(broken, 1, nullptr) == Result::failed);
    broken = models;
    broken.groups[0].corner_count -= 6;
    OA_CHECK(drawn_by(broken, 1, nullptr) == Result::failed);
    broken = models;
    std::swap(broken.groups[0], broken.groups[1]);
    OA_CHECK(drawn_by(broken, 1, nullptr) == Result::failed);
    broken = models;
    broken.groups[1].listed_count += 1;
    OA_CHECK(drawn_by(broken, 1, nullptr) == Result::failed);
    broken = models;
    broken.piece_frames[0] |= 32;
    OA_CHECK(drawn_by(broken, 1, nullptr) == Result::failed);
}

/// A unit's shadow cast on the card darkens the ground under it as the
/// game lays its picture: shadow_offset_x right of it and at the ground's
/// height, by its light; another overlapping it darkens the overlap again,
/// a building's sheared silhouette darkens none of the building's own
/// picture where it stands, a cast whose corners do not pass its height
/// darkens nothing, and nothing but the ground under the shadows changes,
/// with one sample and multisampled. A map an earlier frame made larger
/// lays the same shadows. A face whose corners run anticlockwise as laid
/// casts nothing. Casts that do not hold together are refused.
void card_shadows() {
    constexpr uint32_t size = 48;
    const std::vector<uint8_t> atlas{200, 160, 120, 255, 90, 180, 60, 255};
    std::vector<Vertex> frame;
    const auto quad = [&](float left, float right, float front, float back, float u) {
        Vertex a{left, 0, front, u, 0.5F};
        Vertex b = a, c = a, d = a;
        b.x = c.x = right;
        c.z = d.z = back;
        frame.insert(frame.end(), {a, b, d, b, c, d});
    };
    // The ground, then a card standing on it, which no shadow darkens.
    quad(0, 48, 0, 48, 0.25F);
    const std::size_t ground = frame.size();
    Vertex standing{40, 0, 40, 0.75F, 0.5F};
    Vertex top = standing;
    top.height = 6;
    Vertex side = standing;
    side.x = 46;
    frame.insert(frame.end(), {standing, side, top});
    ModelFrame models;
    add_box_type(models);
    // Each box's place, from which its corners' whole pixels are counted.
    std::vector<std::array<float, 2>> places;
    const auto box = [&](float x, float z, float side_length, float height) {
        places.push_back({x, z});
        ModelInstance instance;
        instance.corners = 0;
        instance.corner_count = 36;
        instance.positions = uint32_t(models.positions.size() / 3);
        instance.position_count = 8;
        instance.pieces = uint32_t(models.piece_frames.size());
        instance.piece_count = 2;
        instance.textures = uint32_t(models.textures.size() / 4);
        instance.texture_count = 3;
        for (const float level : {0.0F, height})
            for (const auto& [dx, dz] :
                 {std::pair{0.0F, 0.0F},
                  std::pair{side_length, 0.0F},
                  std::pair{side_length, side_length},
                  std::pair{0.0F, side_length}})
                models.positions.insert(models.positions.end(), {x + dx, level, z + dz});
        // Its picture and its silhouette cast both its pieces.
        constexpr uint32_t casts = model_piece_cast | model_piece_silhouette;
        models.piece_frames.insert(models.piece_frames.end(), {casts, casts});
        models.textures.insert(models.textures.end(), 12, 0.5F);
        models.instances.push_back(instance);
    };
    box(4.3F, 6.2F, 7.4F, 6.1F);
    box(9.1F, 9.7F, 6.6F, 3.3F);
    box(20.6F, 24.4F, 8.2F, 9.7F);
    box(30.2F, 4.9F, 5.3F, 4.4F);
    const auto cast = [&](uint32_t instance, uint32_t kind, float light, float least, float depth) {
        const auto at = uint32_t(models.casts.size());
        models.casts.push_back(
            {instance,
             kind,
             0.0F,
             0.0F,
             least,
             light,
             depth,
             places[instance][0],
             places[instance][1]}
        );
        // The boxes' one type, cast in one group, in the casts' order.
        if (models.cast_groups.empty())
            models.cast_groups.push_back({0, 0, 36});
        models.cast_listed.push_back(at);
        ++models.cast_groups.back().listed_count;
    };
    constexpr float every = -1e30F;
    cast(0, shadow_cast_picture, 0.5F, every, 0.9F);
    cast(1, shadow_cast_picture, 0.5F, every, 0.8F);
    cast(2, shadow_cast_cut, 1.0F, every, 0.7F);
    cast(2, shadow_cast_sheared, 0.5F, every, 0.7F);
    // Its corners never pass this height.
    cast(3, shadow_cast_picture, 0.5F, 100.0F, 0.6F);
    models.shadow_map = {0, -8, 1, 64, 64};
    models.shadow_vertex = ground;
    models.shadow_ground = ground;
    const auto expected_light = expected_shadow_map(models, models.shadow_map);
    Context context;
    Context plain_context;
    std::vector<uint8_t> shadowed;
    std::vector<uint8_t> plain;
    std::vector<uint8_t> single;
    std::string error;
    const auto draws = models.draws(9);
    for (const uint32_t supersample : {1U, 2U}) {
        OA_CHECK(
            render(
                context,
                frame,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                shadowed,
                error,
                supersample,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                &draws
            ) == Result::success
        );
        OA_CHECK(
            render(
                plain_context,
                frame,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                plain,
                error,
                supersample
            ) == Result::success
        );
        std::size_t darkened = 0;
        std::size_t wrong = 0;
        for (uint32_t y = 0; y < size; ++y)
            for (uint32_t x = 0; x < size; ++x) {
                const std::size_t at = (std::size_t{y} * size + x) * channels;
                // The ground under the pixel's centre, as the shadows' map
                // spans it (the decals' lift is a fortieth of a row).
                const auto texel_x = uint32_t(float(x) + 0.5F - models.shadow_map.left);
                const auto texel_y = uint32_t(float(y) + 0.525F - models.shadow_map.top);
                const float light = expected_light[std::size_t{texel_y} * 64 + texel_x];
                const bool standing_card = x >= 40 && y >= 37 && y < 40;
                bool close = true;
                for (std::size_t channel = 0; channel < 3; ++channel) {
                    const float want =
                        standing_card ? plain[at + channel] : plain[at + channel] * light;
                    close = close && std::abs(float(shadowed[at + channel]) - want) <=
                                         (supersample == 1 && light == 1 ? 0.0F : 2.5F);
                }
                darkened += light < 1 && !standing_card;
                // A pixel on a shadow's edge may take the texel on either
                // side of it; multisampled, a mean of both.
                wrong += close ? 0 : 1;
            }
        OA_CHECK(darkened > 150);
        OA_CHECK(wrong <= (supersample == 1 ? 6U : 60U));
        if (supersample == 1)
            single = shadowed;
    }
    // Another instance shares the first box's posed vertices but casts
    // from a different world origin. Expanding origins on the processor
    // gives exactly the same shadow pixels as adding them in the stage.
    auto shared = models;
    auto translated = shared.instances[0];
    translated.origin = {5.25F, 2.5F, -3.75F};
    shared.instances.push_back(translated);
    const auto instance = static_cast<uint32_t>(shared.instances.size() - 1);
    const auto cast_index = static_cast<uint32_t>(shared.casts.size());
    auto translated_cast = shared.casts[0];
    translated_cast.instance = instance;
    translated_cast.base += translated.origin[1];
    translated_cast.across += translated.origin[0];
    translated_cast.down += translated.origin[2];
    translated_cast.light = 0.375F;
    translated_cast.depth = 0.5F;
    shared.casts.push_back(translated_cast);
    shared.cast_listed.push_back(cast_index);
    ++shared.cast_groups.back().listed_count;
    auto expanded_origins = shared;
    expanded_origins.positions.clear();
    for (std::size_t at = 0; at < shared.instances.size(); ++at) {
        auto& target = expanded_origins.instances[at];
        const auto& source = shared.instances[at];
        target.positions = static_cast<uint32_t>(expanded_origins.positions.size() / 3);
        target.origin = {};
        for (uint32_t vertex = 0; vertex < source.position_count; ++vertex)
            for (std::size_t axis = 0; axis < source.origin.size(); ++axis)
                expanded_origins.positions.push_back(
                    source.origin[axis] +
                    shared.positions[(std::size_t{source.positions} + vertex) * 3 + axis]
                );
    }
    OA_CHECK(
        expected_shadow_map(shared, shared.shadow_map) ==
        expected_shadow_map(expanded_origins, expanded_origins.shadow_map)
    );
    for (const uint32_t supersample : {1U, 2U}) {
        std::vector<uint8_t> shared_pixels;
        for (const auto* source : {&shared, &expanded_origins}) {
            const auto model_draws = source->draws(9);
            OA_CHECK(
                render(
                    context,
                    frame,
                    atlas,
                    2,
                    1,
                    1,
                    size,
                    size,
                    classic_projection,
                    shadowed,
                    error,
                    supersample,
                    nullptr,
                    nullptr,
                    nullptr,
                    {},
                    nullptr,
                    &model_draws
                ) == Result::success
            );
            if (source == &shared)
                shared_pixels = shadowed;
            else
                OA_CHECK(shadowed == shared_pixels);
        }
        if (supersample == 1)
            OA_CHECK(shared_pixels != single);
    }
    // A frame whose map needs more texels makes the texture larger; the
    // next frame's shadows fall on the texels they fell on before.
    auto larger = models;
    larger.shadow_map = {0, -8, 1, 1500, 1100};
    const auto larger_draws = larger.draws(9);
    for (const auto* drawn : {&larger_draws, &draws})
        OA_CHECK(
            render(
                context,
                frame,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                shadowed,
                error,
                1,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                drawn
            ) == Result::success
        );
    OA_CHECK(shadowed == single);
    // Scenery drawn after the shadows keeps its colours where one lies over
    // the map's first texels, which the scene does not take for the sun's.
    auto cornered = models;
    for (auto& each : cornered.casts)
        each.light = std::min(each.light, 0.25F);
    const auto cornered_light = expected_shadow_map(cornered, cornered.shadow_map);
    std::size_t covered = 0;
    while (covered + 65 < cornered_light.size() && std::max(
                                                       {cornered_light[covered],
                                                        cornered_light[covered + 1],
                                                        cornered_light[covered + 64],
                                                        cornered_light[covered + 65]}
                                                   ) > 0.25F)
        ++covered;
    OA_CHECK(covered + 65 < cornered_light.size());
    cornered.shadow_map.left += float(covered % 64);
    cornered.shadow_map.top += float(covered / 64);
    auto scenery = frame;
    for (std::size_t at = ground; at < scenery.size(); ++at) {
        scenery[at].terrain_size = -6;
        scenery[at].terrain_known = 1;
    }
    const auto cornered_draws = cornered.draws(9);
    std::vector<uint8_t> lit;
    for (const auto* drawn : {&cornered_draws, static_cast<const ModelDraws*>(nullptr)})
        OA_CHECK(
            render(
                context,
                scenery,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                drawn ? shadowed : lit,
                error,
                1,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                drawn
            ) == Result::success
        );
    std::size_t scenery_pixels = 0;
    for (std::size_t at = 0; at < lit.size(); at += channels) {
        if (lit[at] == lit[0] && lit[at + 1] == lit[1] && lit[at + 2] == lit[2])
            continue;
        ++scenery_pixels;
        OA_CHECK(std::equal(&lit[at], &lit[at] + channels, &shadowed[at]));
    }
    OA_CHECK(scenery_pixels > 0);
    // A face whose corners run anticlockwise as laid, as a model's
    // underside does, casts nothing; one whose corners run clockwise
    // darkens the ground under it. The box's first face, its bottom, runs
    // clockwise as laid, and its second, its top, anticlockwise.
    for (const bool clockwise : {true, false}) {
        // A type of the one face, in place of the box's.
        auto facing = models;
        facing.casts.assign(1, models.casts[0]);
        facing.instances[0].corners = clockwise ? 0 : 6;
        facing.instances[0].corner_count = 6;
        facing.cast_listed = {0};
        facing.cast_groups = {{0, 1, 6}};
        const auto facing_light = expected_shadow_map(facing, facing.shadow_map);
        const bool casts = std::any_of(facing_light.begin(), facing_light.end(), [](float light) {
            return light < 1;
        });
        OA_CHECK(casts == clockwise);
        const auto facing_draws = facing.draws(9);
        OA_CHECK(
            render(
                context,
                frame,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                shadowed,
                error,
                1,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                &facing_draws
            ) == Result::success
        );
        OA_CHECK(
            render(
                plain_context,
                frame,
                atlas,
                2,
                1,
                1,
                size,
                size,
                classic_projection,
                plain,
                error,
                1
            ) == Result::success
        );
        // Under the middle of the face.
        const std::size_t middle = (std::size_t{9} * size + 12) * channels;
        OA_CHECK((shadowed[middle] < plain[middle]) == clockwise);
        if (!clockwise)
            OA_CHECK(shadowed == plain);
    }
    // The overlap is darker than either shadow alone, the building's own
    // picture is not darkened where it stands, the clipped cast darkens
    // nothing.
    const auto light_at = [&](float x, float y) {
        return expected_light[std::size_t(y - models.shadow_map.top) * 64 + std::size_t(x)];
    };
    OA_CHECK(std::abs(light_at(15.5F, 12.5F) - 0.25F) < 0.01F);
    OA_CHECK(light_at(23.5F, 25.5F) == 1.0F);
    OA_CHECK(light_at(32.5F, 6.5F) == 1.0F);
    // Casts that do not hold together are refused.
    const auto refused = [&](const ModelFrame& broken) {
        const auto broken_draws = broken.draws(9);
        shadowed.assign(1, 1);
        return render(
                   context,
                   frame,
                   atlas,
                   2,
                   1,
                   1,
                   size,
                   size,
                   classic_projection,
                   shadowed,
                   error,
                   1,
                   nullptr,
                   nullptr,
                   nullptr,
                   {},
                   nullptr,
                   &broken_draws
               ) == Result::failed &&
               shadowed.empty();
    };
    auto broken = models;
    broken.casts[1].instance = 9;
    OA_CHECK(refused(broken));
    broken = models;
    broken.casts[2].kind = 3;
    OA_CHECK(refused(broken));
    broken = models;
    broken.casts[0].light = 1.5F;
    OA_CHECK(refused(broken));
    broken = models;
    broken.cast_listed[0] = 9;
    OA_CHECK(refused(broken));
    broken = models;
    broken.cast_groups[0].corner_count = 30;
    OA_CHECK(refused(broken));
    broken = models;
    broken.shadow_map.scale = 3;
    OA_CHECK(refused(broken));
    broken = models;
    broken.shadow_vertex = frame.size() + 1;
    OA_CHECK(refused(broken));
}

/// Shadows cast in their types' groups give the picture the same casts give
/// cast one by one, each of a type of the corners it takes alone, to the
/// byte: a group leaves out a piece the cast's kind does not take, and a
/// polygon of the image key where its kind leaves those out (every kind but
/// a building's silhouette). The groups take the casts out of their order,
/// types interleaved, and give the same picture as one group a cast in their
/// order; a building's picture still keeps its silhouette off where it
/// stands, and a cast whose corners do not all pass its height casts only
/// the rest. Taking no piece casts nothing. Groups that do not hold together
/// are refused.
void card_shadow_groups() {
    constexpr uint32_t size = 48;
    constexpr uint32_t corners_a_box = 36;
    constexpr uint32_t key_face = 2;
    const std::vector<uint8_t> atlas{200, 160, 120, 255, 90, 180, 60, 255};
    std::vector<Vertex> frame;
    {
        Vertex a{0, 0, 0, 0.25F, 0.5F};
        Vertex b = a, c = a, d = a;
        b.x = c.x = 48;
        c.z = d.z = 48;
        frame.insert(frame.end(), {a, b, d, b, c, d});
    }
    const std::size_t ground = frame.size();
    // Two types of box, the second's third face of the image key.
    ModelFrame models;
    add_box_type(models);
    add_box_type(models);
    for (uint32_t corner = corners_a_box + key_face * 6;
         corner < corners_a_box + (key_face + 1) * 6;
         ++corner)
        models.corners[2 * corner + 1] |= model_image_key_bit;
    std::vector<std::array<float, 2>> places;
    const auto box = [&](uint32_t type, float x, float z, float side, float height, float turn) {
        places.push_back({x, z});
        const float across = std::cos(turn) * side;
        const float down = std::sin(turn) * side;
        ModelInstance instance;
        instance.corners = type * corners_a_box;
        instance.corner_count = corners_a_box;
        instance.positions = uint32_t(models.positions.size() / 3);
        instance.position_count = 8;
        instance.pieces = uint32_t(models.piece_frames.size());
        instance.piece_count = 2;
        instance.textures = uint32_t(models.textures.size() / 4);
        instance.texture_count = 3;
        for (const float level : {0.0F, height})
            for (const auto& [dx, dz] :
                 {std::pair{0.0F, 0.0F},
                  std::pair{across, down},
                  std::pair{across - down, down + across},
                  std::pair{-down, across}})
                models.positions.insert(models.positions.end(), {x + dx, level, z + dz});
        models.piece_frames.insert(models.piece_frames.end(), {0, 0});
        models.textures.insert(models.textures.end(), 12, 0.5F);
        models.instances.push_back(instance);
    };
    // Turned boxes of both types in turn, overlapping, every fifth a
    // building; the last stands alone and casts a lighter shadow.
    constexpr uint32_t box_count = 24;
    for (uint32_t at = 0; at + 1 < box_count; ++at)
        box(at % 2,
            6.3F + float(at * 7 % 27),
            3.1F + float(at * 11 % 25),
            4.4F + float(at % 3) * 1.7F,
            4.6F + float(at % 4) * 2.9F,
            float(at) * 0.61F);
    box(1, 40.4F, 46.2F, 3.3F, 5.5F, 0.3F);
    uint32_t depths = 0;
    const auto depth = [&] { return float(65534U - depths++) / 65535.0F; };
    const auto cast = [&](uint32_t instance, uint32_t kind, float light, float least, float at) {
        models.casts.push_back(
            {instance, kind, 0.0F, 0.0F, least, light, at, places[instance][0], places[instance][1]}
        );
    };
    constexpr float every = -1e30F;
    for (uint32_t at = 0; at < box_count; ++at) {
        // Every piece cast but the second in one box in four; a building
        // silhouettes its first piece alone.
        auto* words = models.piece_frames.data() + models.instances[at].pieces;
        const bool building = at % 5 == 0;
        words[0] |= model_piece_cast | (building ? model_piece_silhouette : 0);
        words[1] |= at % 4 == 3 ? 0 : model_piece_cast;
        if (building) {
            const float shared = depth();
            cast(at, shadow_cast_cut, 1.0F, every, shared);
            cast(at, shadow_cast_sheared, 0.5F, every, shared);
        } else {
            cast(
                at,
                shadow_cast_picture,
                at + 1 == box_count ? 0.75F : 0.5F,
                at == 7 ? 1.5F : every,
                depth()
            );
        }
    }
    models.shadow_map = {0, -8, 1, 64, 64};
    models.shadow_vertex = ground;
    models.shadow_ground = ground;
    // The same casts, each of a type of the corners it takes alone, made
    // beforehand, one group a cast in their order.
    const auto chosen = [&](const ModelFrame& from) {
        auto result = from;
        result.cast_listed.clear();
        result.cast_groups.clear();
        const auto pieces = uint32_t(result.piece_frames.size());
        constexpr uint32_t both = model_piece_cast | model_piece_silhouette;
        result.piece_frames.insert(result.piece_frames.end(), {both, both});
        for (uint32_t at = 0; at < from.casts.size(); ++at) {
            auto instance = from.instances[from.casts[at].instance];
            const auto first = uint32_t(result.corners.size() / 2);
            for (uint32_t corner = 0; corner < instance.corner_count; ++corner)
                if (cast_takes(from, from.casts[at], corner)) {
                    const auto word = 2 * (std::size_t{instance.corners} + corner);
                    result.corners.push_back(from.corners[word]);
                    result.corners.push_back(from.corners[word + 1] & ~model_image_key_bit);
                }
            instance.corners = first;
            instance.corner_count = uint32_t(result.corners.size() / 2) - first;
            instance.pieces = pieces;
            result.casts[at].instance = uint32_t(result.instances.size());
            result.instances.push_back(instance);
            result.cast_listed.push_back(at);
            result.cast_groups.push_back({at, 1, instance.corner_count});
        }
        return result;
    };
    // The groups: a type's casts in their order, the types as first cast.
    auto grouped = models;
    for (const uint32_t type : {0U, 1U}) {
        ShadowGroup group{uint32_t(grouped.cast_listed.size()), 0, corners_a_box};
        for (uint32_t at = 0; at < models.casts.size(); ++at)
            if (models.instances[models.casts[at].instance].corners == type * corners_a_box) {
                grouped.cast_listed.push_back(at);
                ++group.listed_count;
            }
        grouped.cast_groups.push_back(group);
    }
    auto one_by_one = models;
    for (uint32_t at = 0; at < models.casts.size(); ++at) {
        one_by_one.cast_listed.push_back(at);
        one_by_one.cast_groups.push_back({at, 1, corners_a_box});
    }
    const auto reference = chosen(models);
    // Some corners are left out, and some casts take every one.
    const std::size_t taken = (reference.corners.size() - models.corners.size()) / 2;
    OA_CHECK(taken > 0 && taken < models.casts.size() * corners_a_box);
    OA_CHECK(grouped.cast_listed != one_by_one.cast_listed);
    Context context;
    Context plain_context;
    std::vector<uint8_t> picture;
    std::vector<uint8_t> plain;
    std::string error;
    const auto drawn_by = [&](Context& drawing, const ModelFrame* from, uint32_t supersample) {
        const auto draws = from ? from->draws(9) : ModelDraws{};
        return render(
                   drawing,
                   frame,
                   atlas,
                   2,
                   1,
                   1,
                   size,
                   size,
                   classic_projection,
                   picture,
                   error,
                   supersample,
                   nullptr,
                   nullptr,
                   nullptr,
                   {},
                   nullptr,
                   from ? &draws : nullptr
               ) == Result::success;
    };
    for (const uint32_t supersample : {1U, 2U}) {
        OA_CHECK(drawn_by(plain_context, nullptr, supersample));
        plain = picture;
        OA_CHECK(drawn_by(context, &reference, supersample));
        const auto expected = picture;
        std::size_t darkened = 0;
        for (std::size_t at = 0; at < expected.size(); at += channels)
            darkened += expected[at] < plain[at];
        OA_CHECK(darkened > 300);
        for (const auto* from : {&grouped, &one_by_one}) {
            OA_CHECK(drawn_by(context, from, supersample));
            OA_CHECK(picture == expected);
        }
        // Taking no piece casts nothing.
        auto none = grouped;
        for (auto& word : none.piece_frames)
            word &= ~(model_piece_cast | model_piece_silhouette);
        OA_CHECK(drawn_by(context, &none, supersample));
        OA_CHECK(picture == plain);
    }
    // Groups that do not hold together are refused.
    const auto refused = [&](const ModelFrame& broken) {
        picture.assign(1, 1);
        return !drawn_by(context, &broken, 1) && picture.empty();
    };
    auto broken = grouped;
    broken.cast_listed[0] = uint32_t(models.casts.size());
    OA_CHECK(refused(broken));
    broken = grouped;
    broken.cast_groups[0].corner_count -= 6;
    OA_CHECK(refused(broken));
    broken = grouped;
    broken.cast_groups[1].listed_count += 1;
    OA_CHECK(refused(broken));
    broken = grouped;
    std::swap(broken.cast_listed[0], broken.cast_listed[broken.cast_groups[1].first_listed]);
    OA_CHECK(refused(broken));
}

/// Expands the integer policy with CPU wide products, independently of shader word arithmetic.
ModelFrame materialized_root_prefixes(const ModelFrame& source) {
    auto result = source;
    constexpr float fixed_scale = oa::app::root_prefix_fixed_scale;
    for (auto& instance : result.instances) {
        if (instance.root_prefix == 0)
            continue;
        const auto& pose = source.root_prefix_poses[instance.root_prefix - 1];
        instance.positions = static_cast<uint32_t>(result.positions.size() / 3);
        for (const auto raw :
             std::span{source.root_prefix_points}.subspan(pose.first_point, pose.point_count)) {
            const auto point = oa::app::place_root_prefix_point(
                raw,
                {pose.sine, pose.cosine},
                {pose.placement[0], pose.placement[1], pose.placement[2]}
            );
            result.positions.insert(
                result.positions.end(),
                {point.x / fixed_scale, point.y / fixed_scale, -(point.z / fixed_scale)}
            );
        }
        instance.root_prefix = 0;
    }
    result.root_prefix_points.clear();
    result.root_prefix_poses.clear();
    return result;
}

/// Amplifies a fixed-coordinate unit to one pixel and checks the declared front winding.
void root_prefix_models_readback() {
    constexpr uint32_t edge = 48;
    constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
    constexpr float fixed_scale = fixed;
    constexpr int32_t margin = 128;
    constexpr int32_t limit = oa::app::root_prefix_coordinate_limit - margin;
    constexpr std::array<uint16_t, 9> angles{0, 1, 1117, 8192, 16384, 24001, 32768, 49152, 65535};
    constexpr std::array<std::array<int32_t, 2>, 4> centres{
        {{limit, limit}, {-limit, limit}, {limit, -limit}, {-limit, -limit}}
    };
    constexpr std::array<float, 12> projection{
        fixed_scale, 0, 0, 0, 0, 0, fixed_scale, 0, 0, 1, 0, 0
    };
    const std::array<Vertex, 3> outside{Vertex{-2, 0, -2}, Vertex{-1, 0, -2}, Vertex{-2, 0, -1}};
    const std::array<uint8_t, 4> atlas{240, 80, 30, 255};
    Context actual_context, expected_context;
    std::vector<uint8_t> actual, expected, forward;
    std::string error;
    const auto draw =
        [&](Context& context, const ModelFrame& model, uint32_t aa, std::vector<uint8_t>& pixels) {
            const auto draws = model.draws(73);
            return render(
                context,
                outside,
                atlas,
                1,
                1,
                1,
                edge,
                edge,
                projection,
                pixels,
                error,
                aa,
                nullptr,
                nullptr,
                nullptr,
                {},
                nullptr,
                &draws
            );
        };
    for (const auto& centre : centres)
        for (const auto word : angles) {
            const auto rotation =
                oa::app::prepare_root_prefix_rotation(std::bit_cast<int16_t>(word));
            OA_CHECK(rotation.has_value());
            if (!rotation)
                continue;
            const oa::app::RootPrefixPoint base{centre[0], 7, centre[1]};
            const auto placed_base = oa::app::rotate_root_prefix_point(base, *rotation);
            ModelFrame model;
            model.corners = {0, 0, 1, 0, 2, 0};
            model.root_prefix_points = {
                base, {base.x + 16, base.y, base.z}, {base.x, base.y, base.z - 16}
            };
            model.root_prefix_poses = {
                {0,
                 3,
                 rotation->sine,
                 rotation->cosine,
                 {-placed_base.x, -placed_base.y, -placed_base.z}}
            };
            model.piece_frames = {0};
            model.textures = {0, 0, 1, 1};
            model.indices = {0, 1, 2};
            model.runs = {{0, 0, 3, 0}};
            model.instances = {
                {0, 3, 0, 3, 0, 1, 0, 1, 1, {24.25F / fixed_scale, 0, 24.25F / fixed_scale}, 1}
            };
            const auto reference = materialized_root_prefixes(model);
            for (const uint32_t aa : {1U, 2U}) {
                OA_CHECK(draw(actual_context, model, aa, actual) == Result::success);
                OA_CHECK(actual_context.root_prefix_counts.instances == 1);
                OA_CHECK(actual_context.root_prefix_counts.surface_indices == 3);
                OA_CHECK(draw(expected_context, reference, aa, expected) == Result::success);
                OA_CHECK(expected_context.root_prefix_counts.instances == 0);
                OA_CHECK(expected_context.root_prefix_counts.surface_indices == 0);
                OA_CHECK(!actual.empty() && actual == expected);
                OA_CHECK(std::any_of(actual.begin(), actual.end(), [](uint8_t value) {
                    return value == 240;
                }));
            }
            if (word == 0 && centre == centres.front()) {
                auto mixed = model;
                mixed.positions = reference.positions;
                mixed.instances.push_back(reference.instances[0]);
                for (const uint32_t corner : {0U, 1U, 2U})
                    mixed.indices.push_back((1U << model_corner_bits) | corner);
                mixed.runs[0].index_count = static_cast<uint32_t>(mixed.indices.size());
                OA_CHECK(draw(actual_context, mixed, 1, actual) == Result::success);
                OA_CHECK(actual_context.root_prefix_counts.instances == 1);
                OA_CHECK(actual_context.root_prefix_counts.surface_indices == 3);
                auto unused = mixed;
                unused.instances.push_back(model.instances[0]);
                OA_CHECK(draw(actual_context, unused, 1, actual) == Result::success);
                OA_CHECK(actual_context.root_prefix_counts.instances == 2);
                OA_CHECK(actual_context.root_prefix_counts.surface_indices == 3);
                auto broken = mixed;
                broken.instances[0].root_prefix = 2;
                OA_CHECK(draw(actual_context, broken, 1, actual) == Result::failed);
                OA_CHECK(actual_context.root_prefix_counts.instances == 0);
                OA_CHECK(actual_context.root_prefix_counts.surface_indices == 0);
                OA_CHECK(draw(actual_context, reference, 1, actual) == Result::success);
                OA_CHECK(actual_context.root_prefix_counts.instances == 0);
                OA_CHECK(actual_context.root_prefix_counts.surface_indices == 0);
            }
            // Large signed local values lose fixed-coordinate bits during
            // binary32 conversion, before their independent origins are added.
            if (centre == centres.front() && (word == 0 || word == 1117))
                for (const int32_t shift :
                     {1024 * fixed + 4, -1024 * fixed - 4, 2047 * fixed + 7, -2047 * fixed - 7}) {
                    auto translated = model;
                    translated.root_prefix_poses[0].placement[0] += shift;
                    translated.root_prefix_poses[0].placement[2] -= shift;
                    translated.instances[0].origin[0] -= shift / fixed_scale;
                    translated.instances[0].origin[2] -= shift / fixed_scale;
                    const auto translated_reference = materialized_root_prefixes(translated);
                    OA_CHECK(draw(actual_context, translated, 1, actual) == Result::success);
                    OA_CHECK(
                        draw(expected_context, translated_reference, 1, expected) == Result::success
                    );
                    OA_CHECK(!actual.empty() && actual == expected);
                }
            if (word == 1117 && centre == centres.front()) {
                forward = actual;
                auto reversed = model;
                std::swap(reversed.indices[1], reversed.indices[2]);
                auto absent = reference;
                absent.indices.clear();
                absent.runs.clear();
                OA_CHECK(draw(actual_context, reversed, 2, actual) == Result::success);
                OA_CHECK(draw(expected_context, absent, 2, expected) == Result::success);
                OA_CHECK(actual == expected && actual != forward);
            }
        }
}

/// Shadows cast from shared prefixes in their type's group give the picture
/// their points placed on the processor give, with one sample and
/// supersampled.
void root_prefix_shadows_readback() {
    constexpr uint32_t size = 48;
    constexpr int32_t fixed = oa::app::root_prefix_fixed_scale;
    const std::vector<uint8_t> atlas{200, 160, 120, 255, 90, 180, 60, 255};
    std::vector<Vertex> frame;
    {
        Vertex a{0, 0, 0, 0.25F, 0.5F};
        Vertex b = a, c = a, d = a;
        b.x = c.x = 48;
        c.z = d.z = 48;
        frame.insert(frame.end(), {a, b, d, b, c, d});
    }
    ModelFrame model;
    add_box_type(model);
    // One box's points about its place, which every cast turns its own way.
    for (const float level : {0.0F, 3.5F})
        for (const auto& [x, z] :
             {std::pair{-2.25F, -1.75F},
              std::pair{2.25F, -1.75F},
              std::pair{2.25F, 1.75F},
              std::pair{-2.25F, 1.75F}})
            model.root_prefix_points.push_back(
                {static_cast<int32_t>(std::llrint(x * fixed)),
                 static_cast<int32_t>(std::llrint(level * fixed)),
                 -static_cast<int32_t>(std::llrint(z * fixed))}
            );
    constexpr uint32_t count = 24;
    constexpr uint32_t casts = model_piece_cast | model_piece_silhouette;
    for (uint32_t at = 0; at < count; ++at) {
        const auto rotation =
            oa::app::prepare_root_prefix_rotation(static_cast<int16_t>(1 + at * 1117));
        OA_CHECK(rotation.has_value());
        if (!rotation)
            return;
        model.root_prefix_poses.push_back({0, 8, rotation->sine, rotation->cosine, {}});
        const float x = 5.25F + float(at % 6) * 7;
        const float z = 6.5F + float(at / 6) * 9;
        ModelInstance instance;
        instance.corner_count = 36;
        instance.position_count = 8;
        instance.pieces = uint32_t(model.piece_frames.size());
        instance.piece_count = 2;
        instance.textures = uint32_t(model.textures.size() / 4);
        instance.texture_count = 3;
        instance.origin = {x, 0, z};
        instance.root_prefix = at + 1;
        model.instances.push_back(instance);
        model.piece_frames.insert(model.piece_frames.end(), {casts, casts});
        model.textures.insert(model.textures.end(), 12, 0.5F);
        model.casts.push_back(
            {at, shadow_cast_picture, 0, 0, -1e30F, 0.5F, float(65534U - at) / 65535.0F, x, z}
        );
        model.cast_listed.push_back(at);
    }
    model.cast_groups = {{0, count, 36}};
    model.shadow_map = {0, -8, 1, 64, 64};
    model.shadow_vertex = model.shadow_ground = frame.size();
    const auto reference = materialized_root_prefixes(model);
    Context prefix_context, placed_context;
    std::vector<uint8_t> prefixed, placed, plain;
    std::string error;
    const auto draw = [&](Context& context, const ModelFrame* from, uint32_t aa, auto& pixels) {
        const auto draws = from ? from->draws(37) : ModelDraws{};
        return render(
            context,
            frame,
            atlas,
            2,
            1,
            1,
            size,
            size,
            classic_projection,
            pixels,
            error,
            aa,
            nullptr,
            nullptr,
            nullptr,
            {},
            nullptr,
            from ? &draws : nullptr
        );
    };
    for (const uint32_t aa : {1U, 2U})
        for (uint32_t repeat = 0; repeat < 2; ++repeat) {
            OA_CHECK(draw(prefix_context, &model, aa, prefixed) == Result::success);
            OA_CHECK(prefix_context.root_prefix_counts.instances == count);
            OA_CHECK(prefix_context.root_prefix_counts.surface_indices == 0);
            OA_CHECK(draw(placed_context, &reference, aa, placed) == Result::success);
            OA_CHECK(draw(placed_context, nullptr, aa, plain) == Result::success);
            OA_CHECK(!prefixed.empty() && prefixed == placed && prefixed != plain);
        }
}

/// Scene policy preserves full composition and gives distant units stable,
/// owner-coloured pixels through the ordinary retained GPU readback path.
void scene_marker_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    namespace object = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr int32_t fixed = object::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t edge = 32;
    constexpr std::array<uint8_t, 3> orange{255, 96, 0};
    constexpr std::array<uint8_t, 3> cyan{0, 160, 255};
    constexpr std::array<float, 12> overhead{1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0};

    struct Fixture {
        oa::formats::tnt::Map map{};
        oa::PaletteBytes palette{};
        oa::app::WorldDrawList draws{};
        std::array<uint16_t, 1> coverage{1};
        std::array<uint16_t, 1> mapped{1};
        live_scene::TestInputs inputs{};
        std::array<oa::Unit, 6> units{};
        std::array<runtime::Instance, 6> instances{};
        drawing::PreparedModel prepared{};
        drawing::ModelState pictured{};
        oa::formats::gaf::RenderedFrame sprite{};
        std::array<oa::app::renderer_water::Disturbance, 1> disturbances{{{16, 20, 0, 1}}};

        Fixture() {
            map.attribute_width = map.attribute_height = 2;
            map.tile_width = map.tile_height = map.tile_count = 1;
            map.tile_indices = {0};
            map.attributes.resize(4);
            map.tile_palette_indices.assign(32 * 32, 1);
            const std::array<std::array<uint8_t, 3>, 3> colors{
                std::array<uint8_t, 3>{24, 36, 48},
                std::array<uint8_t, 3>{40, 110, 210},
                std::array<uint8_t, 3>{90, 200, 45}
            };
            for (std::size_t index = 0; index < colors.size(); ++index)
                for (std::size_t channel = 0; channel < 3; ++channel)
                    palette[(index + 1) * oa::palette_entry_bytes + channel] =
                        colors[index][channel];
            inputs.map = &map;
            inputs.palette = &palette;
            inputs.draws = &draws;
            inputs.sight.coverage = coverage;
            inputs.sight.player_bits = mapped;
            inputs.sight.width = inputs.sight.height = 1;
            inputs.sight.mapped_bits = 1;
            inputs.sight.line_of_sight = inputs.sight.mapping = true;
            inputs.right = inputs.bottom = 32;
            inputs.clip_width = inputs.clip_height = 32;
            inputs.clip_projection = classic_projection;
            inputs.view_direction = {0, 1, 0.5F};
            inputs.owner_colors[0] = {255, 96, 0};
            inputs.owner_colors[1] = {0, 160, 255};
            inputs.nanolathe_lighting = false;
            inputs.tick = 12;
            inputs.water_disturbances = disturbances;
            draws.shown_map_width = draws.shown_map_height = 32;
            prepared.objects.resize(1);
            prepared.objects[0].primitives.resize(1);
            prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
            prepared.objects[0].primitives[0].color = 2;
            draws.models.resize(units.size());
            const auto source = [](int32_t side) {
                auto model = std::make_shared<object::Model>();
                model->objects.resize(1);
                auto& body = model->objects[0];
                constexpr int32_t scale = object::kThreeDoUnitsPerWorldUnit;
                body.vertices = {
                    {0, 4 * scale, 0},
                    {side * scale, 4 * scale, 0},
                    {side * scale, 4 * scale, -side * scale},
                    {0, 4 * scale, -side * scale}
                };
                body.primitives.resize(1);
                body.primitives[0].vertex_indices = {0, 1, 2, 3};
                return model;
            };
            const auto large = source(8);
            const auto small = source(2);
            constexpr int32_t scale = object::kThreeDoUnitsPerWorldUnit;
            for (std::size_t index = 0; index < units.size(); ++index) {
                instances[index] = runtime::make_instance(index == 0 || index == 5 ? large : small);
                instances[index].rebuild_transforms();
                auto& unit = units[index];
                unit.id = static_cast<uint16_t>(index + 11);
                unit.owner_index = static_cast<uint8_t>(index % 2);
                unit.position = {
                    static_cast<int32_t>(index == 0 ? 4 : 15 + index * 3) * scale,
                    0,
                    static_cast<int32_t>(index == 0 ? 10 : 5 + index * 4) * scale
                };
                auto& draw = draws.models[index];
                draw.model.instance = &instances[index];
                draw.model.prepared = &prepared;
                draw.model.unit = &unit;
                draw.plan.linked.drawn = true;
            }
            units[0].position.y = units[5].position.y = 6 * fixed;
            units[1].state_flags = drawing::unit_state_cloaked;
            units[2].flags = OA_UNIT_FLAG_BUILDING;
            // A canonical-ID-zero feature is always a full model, never an owner marker.
            units[3].id = 0;
            draws.stand_ins.push_back(units[3]);
            draws.models[3].stand_in = 0;
            draws.models[3].on_map = true;
            units[4].build_remaining = 0.4F;
            pictured.image = oa::present::create_sprite(8, 8);
            pictured.image.sprite.key = 1;
            std::fill(pictured.image.pixels.begin(), pictured.image.pixels.end(), 0);
            draws.models[0].model.state = &pictured;
            draws.models[0].plan.model.from_image = true;
            inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
            sprite.width = sprite.height = 3;
            sprite.pixels.assign(9, 3);
            sprite.coverage.assign(9, 1);
            draws.sprites.push_back({&sprite, {16, 16}});
            draws.sprites.back().world_position =
                oa::present::scene::FixedPoint{16 * scale, 6 * scale, 19 * scale};
            draws.sprites.back().effect_opacity = 0.5F;
            draws.spatial_particles.push_back(
                {{14 * scale, 5 * scale, 17 * scale}, {230, 210, 70}, false}
            );
            oa::app::ProjectileDraw shot{};
            shot.position = {20 * scale, 0, 16 * scale};
            shot.body =
                oa::app::object_part(instances[0].model().objects[0], prepared.objects[0], {});
            oa::app::add_projectile(draws, shot, {{}, &prepared.objects[0]});
        }
    } fixture;

    const auto readback =
        [&](live_scene::Scene& scene, Context& context, std::vector<uint8_t>& rgba) {
            std::string error;
            const bool built = live_scene::build(fixture.inputs, scene, error);
            OA_CHECK(built);
            if (!built) {
                std::fprintf(stderr, "scene marker build: %s\n", error.c_str());
                return false;
            }
            const auto models = live_scene::card_draws(scene.card_types, scene.cards);
            const auto result = render(
                context,
                scene.vertices,
                scene.texture_rgba,
                scene.texture_width,
                scene.texture_height,
                scene.texture_revision,
                edge,
                edge,
                fixture.inputs.clip_projection,
                rgba,
                error,
                1,
                &scene.atlas_update,
                &fixture.inputs.water,
                &scene.card_ground,
                {},
                nullptr,
                &models
            );
            OA_CHECK(result == Result::success);
            if (result != Result::success) {
                std::fprintf(stderr, "scene marker readback: %s\n", error.c_str());
                return false;
            }
            OA_CHECK(!context.kept_on_card && rgba.size() == edge * edge * 4);
            return rgba.size() == edge * edge * 4;
        };
    const auto any_marker = [](const live_scene::Scene& scene) {
        return std::any_of(
            scene.unit_detail.begin(), scene.unit_detail.end(), [](const auto& detail) {
                return detail.marker;
            }
        );
    };
    const auto marker_pixels = [](const std::vector<uint8_t>& rgba,
                                  const std::array<uint8_t, 3>& color) {
        std::size_t count = 0;
        for (std::size_t offset = 0; offset + 3 < rgba.size(); offset += 4)
            count += rgba[offset] == color[0] && rgba[offset + 1] == color[1] &&
                     rgba[offset + 2] == color[2] && rgba[offset + 3] == 255;
        return count;
    };
    const auto pixel = [](const std::vector<uint8_t>& rgba,
                          uint32_t x,
                          uint32_t y,
                          const std::array<uint8_t, 3>& color) {
        const auto offset = (std::size_t(y) * edge + x) * 4;
        return offset + 3 < rgba.size() && rgba[offset] == color[0] &&
               rgba[offset + 1] == color[1] && rgba[offset + 2] == color[2] &&
               rgba[offset + 3] == 255;
    };

    // Full-size ordinary models, cloaked units, buildings, features and
    // construction keep every pixel, including their shadows and the
    // half-transparent card/particle passes. Rebuilds exercise atlas reuse.
    for (const bool on_card : {false, true}) {
        fixture.inputs.models_on_card = on_card;
        std::array<live_scene::Scene, 2> scenes;
        std::array<Context, 2> contexts;
        std::array<std::vector<uint8_t>, 2> pixels;
        for (const bool water : {false, true}) {
            fixture.inputs.sea_level = water ? 3 : 0;
            fixture.inputs.water = {};
            if (water) {
                fixture.inputs.water.sea_level = 3;
                fixture.inputs.water.seconds = 1.25F;
                fixture.inputs.water.detail = 1;
                fixture.inputs.water.shimmer = 0.5F;
                fixture.inputs.water.coastal_waves = 0.5F;
                fixture.inputs.water.ripples = 0.5F;
                fixture.inputs.water.wind.strength = 1;
            }
            for (int frame = 0; frame < 3; ++frame) {
                fixture.inputs.unit_marker_pixels = 0;
                if (!readback(scenes[0], contexts[0], pixels[0]))
                    return;
                fixture.inputs.unit_marker_pixels = 5;
                if (!readback(scenes[1], contexts[1], pixels[1]))
                    return;
                OA_CHECK(!any_marker(scenes[1]));
                OA_CHECK(scenes[1].unit_detail_active);
                if (water)
                    OA_CHECK(!scenes[1].detail_water.empty());
                OA_CHECK(!pixels[0].empty() && pixels[0] == pixels[1]);
                OA_CHECK(scenes[0].model_count == scenes[1].model_count);
                OA_CHECK(scenes[0].shadow_count == scenes[1].shadow_count);
            }
        }
    }

    // Two eligible, fully seen 2x2 hulls. Half-pixel centres and the
    // overhead matrix put each five-pixel marker on a known 5x5 square.
    fixture.inputs.sea_level = 0;
    fixture.inputs.water = {};
    fixture.inputs.graphics_flags = 0;
    fixture.inputs.clip_projection = overhead;
    fixture.inputs.view_direction = {0, 1, 0};
    fixture.inputs.unit_marker_pixels = 5;
    fixture.inputs.models_on_card = true;
    fixture.draws.sprites.clear();
    fixture.draws.spatial_particles.clear();
    fixture.draws.projectiles.clear();
    fixture.draws.projectile_rasters.clear();
    fixture.draws.models.resize(2);
    fixture.draws.stand_ins.clear();
    fixture.units[0].position = {13 * fixed / 2, 0, 21 * fixed / 2};
    fixture.units[1].position = {45 * fixed / 2, 0, 21 * fixed / 2};
    fixture.units[1].state_flags = 0;
    fixture.units[1].flags = 0;
    fixture.draws.models[0].model.instance = &fixture.instances[1];
    fixture.draws.models[0].model.state = nullptr;
    fixture.draws.models[0].plan.model.from_image = false;
    fixture.draws.models[1].model.instance = &fixture.instances[2];
    live_scene::Scene marker_scene;
    Context marker_context;
    std::vector<uint8_t> rgba;
    for (int frame = 0; frame < 3; ++frame) {
        if (!readback(marker_scene, marker_context, rgba))
            return;
        OA_CHECK(marker_scene.unit_detail.size() == 2);
        OA_CHECK(
            marker_scene.unit_detail.size() == 2 && marker_scene.unit_detail[0].marker &&
            marker_scene.unit_detail[1].marker
        );
        OA_CHECK(marker_scene.unit_ranges.size() == 2);
        OA_CHECK(marker_scene.cards.units.empty());
        OA_CHECK(marker_pixels(rgba, orange) == 25 && marker_pixels(rgba, cyan) == 25);
        OA_CHECK(pixel(rgba, 7, 11, orange) && pixel(rgba, 23, 11, cyan));
        for (const auto& range : marker_scene.unit_ranges)
            OA_CHECK(
                range.vertex_count == 6 &&
                (range.unit_id == fixture.units[0].id || range.unit_id == fixture.units[1].id)
            );
        for (const auto& unit : {fixture.units[0], fixture.units[1]})
            OA_CHECK(
                std::count_if(
                    marker_scene.unit_ranges.begin(),
                    marker_scene.unit_ranges.end(),
                    [&](const auto& range) { return range.unit_id == unit.id; }
                ) == 1
            );
    }
    const auto initial = rgba;
    fixture.units[0].position.x += 8 * fixed;
    if (!readback(marker_scene, marker_context, rgba))
        return;
    OA_CHECK(rgba != initial);
    OA_CHECK(!pixel(rgba, 7, 11, orange) && pixel(rgba, 15, 11, orange));
    OA_CHECK(pixel(rgba, 23, 11, cyan));
    OA_CHECK(marker_pixels(rgba, orange) == 25 && marker_pixels(rgba, cyan) == 25);

    // Hidden geometry does not become an owner-coloured marker. The other
    // actor remains visible through the same scene, atlas and GPU context.
    auto& piece = fixture.instances[1].pieces()[0];
    const auto visible = static_cast<uint16_t>(runtime::PieceFlag::visible);
    piece.flags = static_cast<uint16_t>(piece.flags & ~visible);
    if (!readback(marker_scene, marker_context, rgba))
        return;
    OA_CHECK(!marker_scene.unit_detail[0].marker);
    OA_CHECK(marker_pixels(rgba, orange) == 0 && marker_pixels(rgba, cyan) == 25);
    piece.flags = static_cast<uint16_t>(piece.flags | visible);
    fixture.draws.models[0].plan.linked.drawn = false;
    if (!readback(marker_scene, marker_context, rgba))
        return;
    OA_CHECK(!marker_scene.unit_detail[0].marker);
    OA_CHECK(marker_pixels(rgba, orange) == 0 && marker_pixels(rgba, cyan) == 25);
    fixture.draws.models[0].plan.linked.drawn = true;

    // An unexplored sight cell hides both full models and markers. Retained
    // device/atlas state must not leave a coloured unit in the black frame.
    fixture.coverage[0] = fixture.mapped[0] = 0;
    for (int frame = 0; frame < 2; ++frame) {
        if (!readback(marker_scene, marker_context, rgba))
            return;
        OA_CHECK(!any_marker(marker_scene));
        OA_CHECK(marker_pixels(rgba, orange) == 0 && marker_pixels(rgba, cyan) == 0);
        for (std::size_t offset = 0; offset + 3 < rgba.size(); offset += 4)
            OA_CHECK(rgba[offset] == 0 && rgba[offset + 1] == 0 && rgba[offset + 2] == 0);
    }
}

/// A scene whose card places its units' vertices from their pieces'
/// records draws the picture the processor's floats give, to the byte:
/// three-piece units in several poses, two sharing a placement, one whose
/// pose moved since it was built, one whose vertices were taken before its
/// instance built them again, one never built and one built with the
/// Enhanced rotation, with their shadows cast from the placed vertices,
/// with one sample and supersampled, frame after frame as their poses move
/// and a new type's vertices join those the card keeps. Placements that do
/// not hold together are refused, as are any where the card may not place
/// them.
void placed_scene_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    namespace object = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    namespace camera = oa::app::renderer_live_camera;
    constexpr int32_t fixed = object::kThreeDoUnitsPerWorldUnit;
    constexpr uint32_t edge = 96;
    constexpr std::size_t population = 8;
    constexpr uint8_t first_colour = 60;

    struct Fixture {
        oa::formats::tnt::Map map{};
        oa::PaletteBytes palette{};
        oa::app::WorldDrawList draws{};
        std::array<uint16_t, 1> coverage{1};
        std::array<uint16_t, 1> mapped{1};
        live_scene::TestInputs inputs{};
        std::shared_ptr<object::Model> turreted{};
        std::shared_ptr<object::Model> block{};
        drawing::PreparedModel turreted_prepared{};
        drawing::PreparedModel block_prepared{};
        std::array<oa::Unit, population> units{};
        std::array<runtime::Instance, population> instances{};
        std::array<drawing::ModelState, 2> pictures{};

        Fixture() {
            map.attribute_width = map.attribute_height = 8;
            map.tile_width = map.tile_height = 4;
            map.tile_count = 1;
            map.tile_indices.assign(16, 0);
            map.attributes.resize(64);
            for (std::size_t cell = 0; cell < map.attributes.size(); ++cell)
                map.attributes[cell].height = static_cast<uint8_t>(cell * 3 % 5);
            map.tile_palette_indices.resize(32 * 32);
            for (std::size_t pixel = 0; pixel < map.tile_palette_indices.size(); ++pixel)
                map.tile_palette_indices[pixel] = static_cast<uint8_t>(1 + pixel % 3);
            for (std::size_t index = 1; index < 256; ++index)
                for (std::size_t channel = 0; channel < 3; ++channel)
                    palette[index * oa::palette_entry_bytes + channel] =
                        static_cast<uint8_t>((index * (37 + channel * 29) + channel * 71) % 256);
            inputs.map = &map;
            inputs.palette = &palette;
            inputs.draws = &draws;
            inputs.sight.coverage = coverage;
            inputs.sight.player_bits = mapped;
            inputs.sight.width = inputs.sight.height = 1;
            inputs.sight.mapped_bits = 1;
            inputs.sight.line_of_sight = inputs.sight.mapping = false;
            inputs.right = inputs.bottom = 128;
            inputs.clip_width = inputs.clip_height = edge;
            const bool turned = camera::projection(
                {30, -40, true}, {64, 0, 64, 48, 48, 0.75F}, inputs.clip_projection
            );
            OA_CHECK(turned);
            inputs.view_direction = {
                inputs.clip_projection[8], inputs.clip_projection[9], inputs.clip_projection[10]
            };
            inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
            inputs.detail_scale = 0.75F;
            inputs.nanolathe_lighting = false;
            inputs.models_on_card = true;
            draws.shown_map_width = draws.shown_map_height = 128;
            // A body with a turret on it and a barrel on the turret.
            turreted = std::make_shared<object::Model>();
            turreted->objects.resize(3);
            auto& body = turreted->objects[0];
            body.first_child = 1;
            body.vertices = {
                {-3 * fixed, 0, -3 * fixed},
                {3 * fixed, 0, -3 * fixed},
                {3 * fixed, 0, 3 * fixed},
                {-3 * fixed, 0, 3 * fixed},
                {-3 * fixed, 2 * fixed, -3 * fixed},
                {3 * fixed, 2 * fixed, -3 * fixed},
                {3 * fixed + fixed / 3, 2 * fixed, 3 * fixed},
                {-3 * fixed, 2 * fixed + fixed / 7, 3 * fixed}
            };
            body.primitives.resize(5);
            body.primitives[0].vertex_indices = {4, 5, 6, 7};
            body.primitives[1].vertex_indices = {0, 1, 5, 4};
            body.primitives[2].vertex_indices = {1, 2, 6, 5};
            body.primitives[3].vertex_indices = {2, 3, 7, 6};
            body.primitives[4].vertex_indices = {3, 0, 4, 7};
            auto& turret = turreted->objects[1];
            turret.parent = 0;
            turret.first_child = 2;
            turret.offset_from_parent = {fixed / 3, 2 * fixed, -fixed / 5};
            turret.vertices = {
                {-2 * fixed, 0, -2 * fixed},
                {2 * fixed, 0, -2 * fixed},
                {0, 0, 2 * fixed + fixed / 9},
                {0, 2 * fixed, 0}
            };
            turret.primitives.resize(3);
            turret.primitives[0].vertex_indices = {0, 1, 3};
            turret.primitives[1].vertex_indices = {1, 2, 3};
            turret.primitives[2].vertex_indices = {2, 0, 3};
            auto& barrel = turreted->objects[2];
            barrel.parent = 1;
            barrel.offset_from_parent = {0, fixed, fixed};
            barrel.vertices = {
                {0, 0, 0}, {fixed / 2, 0, 0}, {fixed / 2, 0, 5 * fixed}, {0, fixed / 2, 5 * fixed}
            };
            barrel.primitives.resize(1);
            barrel.primitives[0].vertex_indices = {0, 1, 2, 3};
            // A block of one piece, a type a later frame adds.
            block = std::make_shared<object::Model>();
            block->objects.resize(1);
            block->objects[0].vertices = body.vertices;
            block->objects[0].primitives = body.primitives;
            for (auto [model, prepared] :
                 {std::pair{turreted.get(), &turreted_prepared},
                  std::pair{block.get(), &block_prepared}}) {
                prepared->objects.resize(model->objects.size());
                for (uint32_t object = 0; object < model->objects.size(); ++object)
                    for (uint32_t polygon = 0; polygon < model->objects[object].primitives.size();
                         ++polygon) {
                        drawing::PreparedPrimitive primitive;
                        primitive.source_index = polygon;
                        primitive.flags = drawing::primitive_colored;
                        primitive.color = static_cast<uint8_t>(
                            first_colour + object * 8 + polygon + (model == block.get() ? 30 : 0)
                        );
                        prepared->objects[object].primitives.push_back(primitive);
                    }
            }
            for (auto& picture : pictures)
                for (auto* image : {&picture.image, &picture.shadow}) {
                    *image = oa::present::create_sprite(12, 10);
                    image->sprite.key = 1;
                    for (std::size_t pixel = 0; pixel < image->pixels.size(); ++pixel)
                        image->pixels[pixel] = pixel % 3 == 0 ? 1 : 2;
                }
            draws.models.resize(population);
            for (std::size_t index = 0; index < population; ++index) {
                instances[index] = runtime::make_instance(turreted);
                auto& unit = units[index];
                unit.id = static_cast<uint16_t>(index + 1);
                unit.owner_index = static_cast<uint8_t>(index % 2);
                unit.position = {
                    static_cast<int32_t>(18 + index * 13) * fixed + fixed / 5,
                    static_cast<int32_t>(index % 3) * fixed,
                    static_cast<int32_t>(30 + index * 37 % 70) * fixed - fixed / 7
                };
                auto& draw = draws.models[index];
                draw.model.unit = &unit;
                draw.model.instance = &instances[index];
                draw.model.prepared = &turreted_prepared;
                draw.model.state = &pictures[index % pictures.size()];
                draw.plan.linked.drawn = true;
                draw.plan.model.from_image = true;
            }
            units[2].flags = OA_UNIT_FLAG_BUILDING;
        }

        /// Poses the units for a frame: two in one pose; two built in another,
        /// one of whose poses then moves on; one whose vertices are taken
        /// before it is built again; one never built; one built with the
        /// Enhanced rotation; and, from the second frame, a unit of another
        /// type.
        void pose(int frame) {
            const auto turn = static_cast<int16_t>(4096 + frame * 1500);
            instances[0].rebuild_transforms({0, turn, 0});
            instances[1].rebuild_transforms({0, turn, 0});
            for (const std::size_t index : {std::size_t{2}, std::size_t{3}, std::size_t{4}}) {
                instances[index].pieces()[1].rotation = {
                    0, static_cast<int16_t>(9000 - frame * 700), -200
                };
                instances[index].pieces()[2].translation = {
                    0, fixed / 3, fixed / 2 + frame * fixed
                };
                instances[index].rebuild_transforms(
                    {200, static_cast<int16_t>(-7000 + frame * 300), 300}
                );
            }
            instances[3].pieces()[1].rotation = {0, -16000, 0};
            auto& snapshot = draws.models[4];
            snapshot.shown_vertices.clear();
            for (const auto& piece : instances[4].pieces())
                snapshot.shown_vertices.push_back(piece.transformed_vertices);
            instances[4].pieces()[2].translation.z += fixed;
            instances[4].rebuild_transforms({200, -7000, 300});
            instances[6].pieces()[1].rotation = {300, static_cast<int16_t>(21000 + frame * 900), 0};
            instances[6].rebuild_transforms({0, 12345, -40}, true);
            if (frame >= 1 && draws.models[7].model.prepared != &block_prepared) {
                instances[7] = runtime::make_instance(block);
                draws.models[7].model.prepared = &block_prepared;
            }
            if (frame >= 1)
                instances[7].rebuild_transforms({0, static_cast<int16_t>(frame * 2000), 0});
        }
    } fixture;

    const auto render_scene = [&](live_scene::Scene& scene,
                                  Context& context,
                                  const ModelDraws* models,
                                  uint32_t supersample,
                                  std::vector<uint8_t>& rgba,
                                  std::string& error) {
        return render(
            context,
            scene.vertices,
            scene.texture_rgba,
            scene.texture_width,
            scene.texture_height,
            scene.texture_revision,
            edge,
            edge,
            fixture.inputs.clip_projection,
            rgba,
            error,
            supersample,
            &scene.atlas_update,
            &fixture.inputs.water,
            &scene.card_ground,
            {},
            nullptr,
            models
        );
    };
    std::array<live_scene::Scene, 2> scenes;
    std::array<Context, 2> contexts;
    std::array<std::vector<uint8_t>, 2> pixels;
    std::vector<uint8_t> previous;
    for (int frame = 0; frame < 4; ++frame) {
        fixture.pose(frame);
        const uint32_t supersample = frame % 2 == 0 ? 1U : 2U;
        for (std::size_t drawing_index = 0; drawing_index < scenes.size(); ++drawing_index) {
            // The first scene's card places its units' vertices; the
            // second's take the processor's floats.
            fixture.inputs.models_placed_on_card = drawing_index == 0;
            std::string error;
            auto& scene = scenes[drawing_index];
            OA_CHECK(live_scene::build(fixture.inputs, scene, error));
            const auto models = live_scene::card_draws(scene.card_types, scene.cards);
            const auto result = render_scene(
                scene, contexts[drawing_index], &models, supersample, pixels[drawing_index], error
            );
            OA_CHECK(result == Result::success);
            if (result != Result::success) {
                std::fprintf(stderr, "placed scene readback: %s\n", error.c_str());
                return;
            }
        }
        const auto& placed = scenes[0].cards;
        const auto& floats = scenes[1].cards;
        // Units 0 and 1 share a placement, 2 and 3 another, 6 its own, and 7
        // its own once it is drawn; 4 and 5 keep the processor's floats.
        OA_CHECK(placed.placements.size() == (frame == 0 ? 3U : 4U));
        OA_CHECK(floats.placements.empty() && !floats.positions.empty());
        OA_CHECK(placed.positions.size() < floats.positions.size());
        OA_CHECK(!placed.casts.empty() && placed.casts.size() == floats.casts.size());
        OA_CHECK(scenes[0].cards.units.size() == population);
        OA_CHECK(draws_placements(contexts[0]));
        OA_CHECK(!pixels[0].empty() && pixels[0] == pixels[1]);
        // The units turn from frame to frame, in the picture too.
        OA_CHECK(pixels[0] != previous);
        previous = pixels[0];
    }

    // A record turned otherwise turns the units placed by it.
    {
        auto& scene = scenes[0];
        auto turned = live_scene::card_draws(scene.card_types, scene.cards);
        std::vector<uint32_t> records(turned.piece_records.begin(), turned.piece_records.end());
        constexpr uint32_t turret_record = 1;
        constexpr uint32_t turns_word = 2;
        records[turret_record * 8 + turns_word] += 2000;
        turned.piece_records = records;
        std::vector<uint8_t> rgba;
        std::string error;
        OA_CHECK(render_scene(scene, contexts[0], &turned, 2, rgba, error) == Result::success);
        OA_CHECK(!rgba.empty() && rgba != pixels[1]);
    }

    // Placements that do not hold together are refused.
    auto& scene = scenes[0];
    const auto draws = live_scene::card_draws(scene.card_types, scene.cards);
    std::vector<uint8_t> refused_pixels;
    const auto refused = [&](const ModelDraws& broken) {
        std::string error;
        return render_scene(scene, contexts[0], &broken, 1, refused_pixels, error) ==
                   Result::failed &&
               refused_pixels.empty() && !error.empty();
    };
    std::vector<ModelPlacement> placements(draws.placements.begin(), draws.placements.end());
    std::vector<ModelInstance> instances(draws.instances.begin(), draws.instances.end());
    std::vector<uint32_t> records(draws.piece_records.begin(), draws.piece_records.end());
    std::vector<uint32_t> type_vertices(draws.type_vertices.begin(), draws.type_vertices.end());
    const auto placed_instance = static_cast<std::size_t>(
        std::find_if(
            instances.begin(),
            instances.end(),
            [](const auto& instance) { return instance.placement != 0; }
        ) -
        instances.begin()
    );
    OA_CHECK(placed_instance < instances.size() && placements.size() > 1);
    if (placed_instance >= instances.size() || placements.size() <= 1)
        return;
    const auto broken_by = [&](const auto& change) {
        auto broken_placements = placements;
        auto broken_instances = instances;
        auto broken_records = records;
        auto broken_type_vertices = type_vertices;
        auto broken = draws;
        change(broken, broken_placements, broken_instances, broken_records, broken_type_vertices);
        broken.placements = broken_placements;
        broken.instances = broken_instances;
        broken.piece_records = broken_records;
        broken.type_vertices = broken_type_vertices;
        return refused(broken);
    };
    OA_CHECK(broken_by([](auto&, auto& placed, auto&, auto&, auto&) { ++placed[1].first_vertex; }));
    OA_CHECK(broken_by([](auto&, auto& placed, auto&, auto&, auto& vertices) {
        placed[1].type_vertex = static_cast<uint32_t>(vertices.size() / 4);
    }));
    OA_CHECK(broken_by([](auto&, auto& placed, auto&, auto& kept, auto&) {
        placed[1].record = static_cast<uint32_t>(kept.size() / 8);
    }));
    OA_CHECK(broken_by([](auto&, auto&, auto&, auto& kept, auto&) { kept.pop_back(); }));
    OA_CHECK(broken_by([](auto&, auto&, auto&, auto&, auto& vertices) { vertices.pop_back(); }));
    OA_CHECK(broken_by([](auto&, auto& placed, auto&, auto&, auto&) {
        placed[0].low[1] = std::numeric_limits<float>::quiet_NaN();
    }));
    OA_CHECK(broken_by([](auto&, auto& placed, auto&, auto&, auto&) {
        placed[0].high[0] = placed[0].low[0] - 1;
    }));
    // A box that takes an instance past the coordinates' limits.
    OA_CHECK(broken_by([&](auto&, auto& placed, auto& made, auto&, auto&) {
        placed[made[placed_instance].placement - 1].high[2] = 40000;
    }));
    OA_CHECK(broken_by([&](auto&, auto& placed, auto& made, auto&, auto&) {
        made[placed_instance].placement = static_cast<uint32_t>(placed.size() + 1);
    }));
    OA_CHECK(broken_by([&](auto&, auto&, auto& made, auto&, auto&) {
        ++made[placed_instance].positions;
    }));
    OA_CHECK(broken_by([](auto& broken, auto&, auto&, auto&, auto&) {
        broken.type_vertices_revision = 0;
    }));
    // A card that may not place them refuses them; the processor's floats
    // draw again.
    contexts[0].placement_allowed = false;
    OA_CHECK(!draws_placements(contexts[0]));
    OA_CHECK(refused(draws));
    std::string error;
    fixture.inputs.models_placed_on_card = false;
    OA_CHECK(live_scene::build(fixture.inputs, scene, error));
    const auto unplaced = live_scene::card_draws(scene.card_types, scene.cards);
    OA_CHECK(
        render_scene(scene, contexts[0], &unplaced, 1, refused_pixels, error) == Result::success
    );
    OA_CHECK(!draws_placements(contexts[0]));
}

/// Frame-local effects match persistent art on the real card, including filtered edges and row updates.
void frame_effect_material_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    constexpr uint32_t edge = 128;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    oa::formats::tnt::Map map{};
    map.attribute_width = map.attribute_height = 8;
    map.tile_width = map.tile_height = 4;
    map.tile_count = 1;
    map.attributes.resize(64);
    map.tile_indices.assign(16, 0);
    map.tile_palette_indices.assign(32 * 32, 1);
    oa::PaletteBytes palette{};
    constexpr std::array<std::array<uint8_t, 3>, 3> colors{
        {{40, 60, 80}, {240, 90, 20}, {20, 170, 240}}
    };
    for (std::size_t index = 0; index < colors.size(); ++index)
        std::copy(
            colors[index].begin(),
            colors[index].end(),
            palette.begin() + (index + 1) * oa::palette_entry_bytes
        );
    std::array<oa::formats::gaf::RenderedFrame, 2> art{};
    art[0].width = art[0].height = 12;
    art[0].origin_x = 6;
    art[0].origin_y = 12;
    art[0].pixels.assign(144, 2);
    art[0].coverage.assign(144, 1);
    for (uint32_t y = 0; y < 12; ++y)
        for (uint32_t x = 0; x < 12; ++x) {
            const auto at = y * 12 + x;
            art[0].pixels[at] = static_cast<uint8_t>(2 + (x + y) % 2);
            art[0].coverage[at] = static_cast<uint8_t>(x != 0 && y != 0 && x != 11 && y != 11);
        }
    art[1].width = art[1].height = 24;
    art[1].origin_x = art[1].origin_y = 12;
    art[1].pixels.assign(24 * 24, 100);
    art[1].coverage.assign(24 * 24, 1);
    oa::app::WorldDrawList draws{};
    draws.sprites.push_back({&art[0], {40, 52}});
    draws.sprites[0].world_position =
        oa::present::scene::FixedPoint{40 * fixed + fixed / 4, 8 * fixed, 56 * fixed};
    draws.sprites[0].soft_effect = true;
    draws.sprites[0].surface_effect = true;
    draws.sprites[0].effect_scale = 1.25F;
    draws.sprites[0].effect_opacity = 0.7F;
    draws.sprites.push_back({&art[1], {44, 52}});
    draws.sprites[1].world_position = oa::present::scene::FixedPoint{44 * fixed, 0, 52 * fixed};
    draws.sprites.push_back(draws.sprites[1]);
    draws.sprites[2].world_position->x += 4 * fixed;
    draws.draws.push_back({oa::app::WorldDrawKind::blended_sprite, 0});
    draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 1});
    draws.draws.push_back({oa::app::WorldDrawKind::lit_sprite, 2});
    oa::present::model::ModelState state{};
    state.image = oa::present::create_sprite(8, 8);
    state.image.sprite.key = 1;
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 0);
    oa::Unit unit{};
    unit.position = {52 * fixed, 0, 56 * fixed};
    oa::UnitDef definition{};
    draws.models.resize(1);
    draws.models[0].model.unit = &unit;
    draws.models[0].model.state = &state;
    draws.models[0].model.def = &definition;
    draws.models[0].plan.linked.drawn = true;
    draws.models[0].plan.model.from_image = true;
    live_scene::TestInputs inputs{};
    inputs.map = &map;
    inputs.palette = &palette;
    inputs.draws = &draws;
    inputs.right = inputs.bottom = edge;
    inputs.clip_width = inputs.clip_height = edge;
    inputs.clip_projection = classic_projection;
    inputs.view_direction = {0, 1, 0.5F};
    inputs.sight.mapping = inputs.sight.line_of_sight = false;
    inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    const auto readback = [&](live_scene::Scene& scene,
                              Context& context,
                              std::vector<uint8_t>& pixels,
                              uint32_t frame,
                              bool partial) {
        std::string error;
        const bool built = live_scene::build(inputs, scene, error);
        OA_CHECK(built);
        if (!built) {
            std::fprintf(stderr, "effect scene build: %s\n", error.c_str());
            return false;
        }
        const uint64_t revision = partial
                                      ? scene.texture_revision
                                      : 100'000 + uint64_t{frame} * 100 + scene.texture_revision;
        const auto result = render(
            context,
            scene.vertices,
            scene.texture_rgba,
            scene.texture_width,
            scene.texture_height,
            revision,
            edge,
            edge,
            inputs.clip_projection,
            pixels,
            error,
            1,
            partial ? &scene.atlas_update : nullptr,
            &inputs.water,
            &scene.card_ground
        );
        OA_CHECK(result == Result::success);
        if (result != Result::success)
            std::fprintf(stderr, "effect scene GPU readback: %s\n", error.c_str());
        return result == Result::success;
    };
    live_scene::Scene warm{};
    warm.frame_rows = 64;
    Context warm_context{};
    Context reference_context{};
    std::array<std::vector<uint8_t>, 2> pixels{};
    std::vector<uint8_t> first{};
    bool reused_ground_index = false;
    for (uint32_t frame = 0; frame < 12; ++frame) {
        art[0].pixels[13] = static_cast<uint8_t>(2 + frame % 2);
        art[1].pixels[12 * 24 + 12] = static_cast<uint8_t>(80 + frame * 2);
        state.image.pixels[8 + frame % 8] ^= 1;
        draws.flash_strength =
            frame % 2 ? oa::app::FlashStrength::reduced : oa::app::FlashStrength::full;
        if (frame == 6)
            palette[oa::palette_entry_bytes] += 7;
        live_scene::Scene reference{};
        if (!readback(warm, warm_context, pixels[0], frame, true) ||
            !readback(reference, reference_context, pixels[1], frame, false))
            return;
        OA_CHECK(warm.sprite_count == 3 && warm.shadow_count == 1);
        reused_ground_index = reused_ground_index || warm.passes.ground_indices.hits != 0;
        OA_CHECK(warm.passes.effect_materials.size() == 3);
        OA_CHECK(warm.passes.effect_materials[0].has_value());
        OA_CHECK(warm.passes.effect_materials[1] == warm.passes.effect_materials[2]);
        OA_CHECK(pixels[0].size() == edge * edge * channels);
        OA_CHECK(pixels[0] == pixels[1]);
        if (frame == 0)
            first = pixels[0];
    }
    OA_CHECK(pixels[0] != first);
    OA_CHECK(reused_ground_index);
}

/// Cold parallel ground bounds preserve clipped surface effects on the real card.
void parallel_ground_indices_readback() {
    namespace live = oa::app::renderer_live_scene;
    constexpr uint32_t target = 128, tiles = 96, cells = tiles * 2;
    constexpr int32_t extent = tiles * 32, centre = extent / 2, fixed = 65536;
    constexpr float scale = static_cast<float>(target) / extent;
    oa::formats::tnt::Map map{};
    map.attribute_width = map.attribute_height = cells;
    map.tile_width = map.tile_height = tiles;
    map.tile_count = 1;
    map.attributes.resize(cells * cells);
    for (uint32_t z = 0; z < cells; ++z)
        for (uint32_t x = 0; x < cells; ++x)
            map.attributes[z * cells + x].height = static_cast<uint8_t>(((x + z) & 1U) * 32);
    map.tile_indices.assign(tiles * tiles, 0);
    map.tile_palette_indices.assign(32 * 32, 1);
    oa::PaletteBytes palette{};
    const std::array<uint8_t, 3> ground{40, 60, 80}, effect{240, 90, 20};
    std::copy(ground.begin(), ground.end(), palette.begin() + oa::palette_entry_bytes);
    std::copy(effect.begin(), effect.end(), palette.begin() + 2 * oa::palette_entry_bytes);
    oa::formats::gaf::RenderedFrame art{};
    art.width = 256;
    art.height = 512;
    art.origin_x = 128;
    art.origin_y = 384;
    art.pixels.assign(256 * 512, 2);
    art.coverage.assign(256 * 512, 1);
    for (uint32_t z = 0; z < art.height; ++z)
        for (uint32_t x = 0; x < art.width; ++x)
            art.coverage[z * art.width + x] = static_cast<uint8_t>(
                x > 8 && x + 8 < art.width && z > 8 && z + 8 < art.height && (x + z) % 11 != 0
            );
    oa::app::WorldDrawList draws{};
    draws.sprites.push_back({&art, {centre, centre}});
    auto& sprite = draws.sprites[0];
    sprite.world_position = oa::present::scene::FixedPoint{centre * fixed, 0, centre * fixed};
    sprite.soft_effect = true;
    sprite.effect_opacity = 0.7F;
    draws.draws.push_back({oa::app::WorldDrawKind::blended_sprite, 0});
    live::TestInputs in{};
    in.map = &map;
    in.palette = &palette;
    in.draws = &draws;
    in.right = in.bottom = extent;
    in.clip_width = in.clip_height = target;
    in.clip_projection = {scale, 0, 0, 0, 0, -0.5F * scale, scale, 0, 0, 1, 0, 0};
    in.view_direction = {0, 1, 0.5F};
    in.sight.mapping = in.sight.line_of_sight = false;
    oa::platform::job_pool::Pool pool{4};
    std::array<live::Scene, 2> scenes{};
    std::array<Context, 2> contexts{};
    std::array<std::vector<uint8_t>, 2> pixels{};
    std::vector<uint8_t> unlifted;
    std::string error;
    for (uint32_t frame = 0; frame < 8; ++frame) {
        sprite.surface_effect = frame >= 3;
        // A turned camera queries the same index along world x and z.
        if (frame == 4)
            in.view_direction = {0.5F, 1, 0.5F};
        if (frame == 6) {
            // The serial reference constructs fresh buckets, while only the
            // parallel scene's retained revision label differs from its query.
            scenes[0].ground_index_cache.valid = false;
            ++scenes[1].ground_index_cache.key.revision;
        }
        for (std::size_t index = 0; index < scenes.size(); ++index) {
            in.pool = index == 0 ? nullptr : &pool;
            auto& scene = scenes[index];
            if (index == 0 && frame >= 3) {
                // The reference reads the original GPU-sized vertices;
                // the other scene keeps only its compact query coordinates.
                scene.ground_points_revision = 0;
                scene.ground_points.clear();
            }
            OA_CHECK(live::build(in, scene, error));
            if (index == 1 && frame >= 3) {
                OA_CHECK(scene.ground_points_revision == scene.ground_revision);
                OA_CHECK(scene.ground_points.size() == scene.terrain_vertex_count);
                OA_CHECK(!scene.ground_points.empty());
            }
            OA_CHECK(error.empty());
            if (frame >= 2)
                OA_CHECK(scene.terrain_vertex_count >= 3 * 32'768);
            if (frame < 3)
                OA_CHECK(scene.passes.ground_indices.builds == 0);
            else if (frame == 3 || frame == 6)
                OA_CHECK(scene.passes.ground_indices.builds == 1);
            else
                OA_CHECK(scene.passes.ground_indices.hits == 1);
            const auto result = render(
                contexts[index],
                scene.vertices,
                scene.texture_rgba,
                scene.texture_width,
                scene.texture_height,
                scene.texture_revision,
                target,
                target,
                in.clip_projection,
                pixels[index],
                error,
                2,
                &scene.atlas_update,
                &in.water,
                &scene.card_ground
            );
            OA_CHECK(result == Result::success);
            if (result != Result::success) {
                std::fprintf(stderr, "parallel ground-index GPU readback: %s\n", error.c_str());
                return;
            }
        }
        OA_CHECK(pixels[0] == pixels[1]);
        OA_CHECK(pixels[0].size() == target * target * channels);
        if (frame == 2)
            unlifted = pixels[0];
        if (frame == 3)
            OA_CHECK(pixels[0] != unlifted);
    }
}

/// Reject malformed marker packets and runs before opening any graphics device.
void marker_packet_validation() {
    Scene scene;
    std::array<MarkerInstance, 1> packets{};
    std::vector<MarkerRun> runs{{0, 0, 1}};
    ModelDraws models;
    models.markers = packets;
    models.marker_runs = runs;
    models.marker_uv = {0.5F, 0.5F};
    const auto rejected = [&] {
        scene.pixels.assign(4, 255);
        const auto result = render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            small_target,
            small_target,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            nullptr,
            nullptr,
            {},
            nullptr,
            &models
        );
        OA_CHECK(result == Result::failed && scene.pixels.empty() && !scene.error.empty());
        OA_CHECK(opened_device(scene.context) == nullptr);
    };
    const float infinity = std::numeric_limits<float>::infinity();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (std::size_t corner = 0; corner < 4; ++corner)
        for (std::size_t axis = 0; axis < 3; ++axis)
            for (float invalid : {nan, infinity, -infinity, 32769.0F, -32769.0F}) {
                packets[0].corners[corner][axis] = invalid;
                rejected();
                packets[0].corners[corner][axis] = 0;
            }
    for (float invalid : {nan, infinity, -0.25F, 1.25F}) {
        packets[0].brightness = invalid;
        rejected();
        packets[0].brightness = 1;
        for (auto& channel : packets[0].color) {
            channel = invalid;
            rejected();
            channel = 1;
        }
        for (auto& channel : models.marker_uv) {
            channel = invalid;
            rejected();
            channel = 0.5F;
        }
    }
    models.marker_runs = {};
    rejected();
    models.marker_runs = runs;
    models.markers = {};
    rejected();
    models.markers = packets;
    for (const auto run :
         {MarkerRun{scene.vertices.size() + 3, 0, 1},
          MarkerRun{1, 0, 1},
          MarkerRun{0, 1, 1},
          MarkerRun{0, 0, 0},
          MarkerRun{0, 0, std::numeric_limits<uint32_t>::max()}}) {
        runs[0] = run;
        rejected();
    }
    std::array<MarkerInstance, 2> two_packets{};
    models.markers = two_packets;
    for (const auto& invalid :
         {std::array{MarkerRun{0, 0, 1}, MarkerRun{0, 0, 1}},
          std::array{MarkerRun{0, 1, 1}, MarkerRun{0, 0, 1}},
          std::array{MarkerRun{3, 0, 1}, MarkerRun{0, 1, 1}}}) {
        models.marker_runs = invalid;
        rejected();
    }
    // The span owns its advertised elements; validation must reject the
    // virtual six-vertex budget without reading an invented overlong span.
    std::vector<MarkerInstance> over_limit(largest_vertex_count / 6 + 1);
    runs = {{0, 0, static_cast<uint32_t>(over_limit.size())}};
    models.marker_runs = runs;
    models.markers = over_limit;
    rejected();
    // Active ordinary-model runs still validate their arrays when marker
    // runs share the frame; only completely unused arrays may be ignored.
    const std::array<ModelRun, 1> active_runs{{{0, 0, 3, 0}}};
    const std::array<float, 1> invalid_positions{nan};
    runs = {{0, 0, 1}};
    models.marker_runs = runs;
    models.markers = packets;
    models.runs = active_runs;
    models.positions = invalid_positions;
    rejected();
}

/// Compact corners preserve all pixels through both fragment stages and retained frames.
void compact_marker_readback() {
    constexpr uint32_t size = 64;
    const std::vector<uint8_t> atlas{40, 70, 100, 255, 255, 255, 255, 255};
    std::array<MarkerInstance, 4> packets;
    const auto packet =
        [](float x, float z, float height, float brightness, std::array<float, 3> color) {
            return MarkerInstance{
                {{{x, height, z},
                  {x + 11.25F, height, z},
                  {x + 11.25F, height, z + 10.5F},
                  {x, height, z + 10.5F}}},
                brightness,
                color
            };
        };
    packets[0] = packet(-1.75F, 5.25F, 4, 1, {1, 0.3F, 0.05F});
    packets[1] = packet(22.5F, 20.75F, 7, 0.375F, {0.1F, 0.7F, 1});
    packets[2] = packet(3.25F, 9.5F, 4, 0.75F, {0.3F, 1, 0.2F});
    packets[3] = packet(52.5F, 60.25F, 3, 0, {1, 0, 1});
    std::vector<MarkerRun> runs{{6, 0, 2}, {9, 2, 2}};
    std::vector<Vertex> ordinary{
        {0, 0, 0, 0.25F, 0.5F},
        {64, 0, 0, 0.25F, 0.5F},
        {64, 0, 64, 0.25F, 0.5F},
        {0, 0, 0, 0.25F, 0.5F},
        {64, 0, 64, 0.25F, 0.5F},
        {0, 0, 64, 0.25F, 0.5F},
        {3, 4, 9, 0.25F, 0.5F},
        {15, 4, 9, 0.25F, 0.5F},
        {3, 4, 21, 0.25F, 0.5F}
    };
    const auto expanded = [&] {
        std::vector<Vertex> vertices;
        std::size_t from{};
        constexpr std::array<std::size_t, 6> fan{0, 1, 2, 0, 2, 3};
        for (const auto& run : runs) {
            vertices.insert(
                vertices.end(),
                ordinary.begin() + static_cast<std::ptrdiff_t>(from),
                ordinary.begin() + static_cast<std::ptrdiff_t>(run.vertex)
            );
            from = run.vertex;
            for (uint32_t at = 0; at < run.instance_count; ++at) {
                const auto& instance = packets[run.first_instance + at];
                for (const auto corner : fan) {
                    const auto& point = instance.corners[corner];
                    Vertex vertex{point[0], point[1], point[2], 0.75F, 0.5F, instance.brightness};
                    vertex.red = instance.color[0];
                    vertex.green = instance.color[1];
                    vertex.blue = instance.color[2];
                    vertices.push_back(vertex);
                }
            }
        }
        vertices.insert(
            vertices.end(), ordinary.begin() + static_cast<std::ptrdiff_t>(from), ordinary.end()
        );
        return vertices;
    };
    ModelDraws models;
    models.markers = packets;
    models.marker_runs = runs;
    models.marker_uv = {0.75F, 0.5F};
    using oa::app::renderer_effects::Source;
    const std::array<Source, 1> sources{{{16, 22, 11, 18, 8, 1, 0.6F, 0.2F, 1.5F, 1, 0, 0}}};
    const Lights lights{sources, {true, true, false}, 2.5};
    WaterEffects water{1, 1, 1, 1, 8, 0.37F, 1};
    water.wind.strength = 1;
    std::array<Context, 2> contexts;
    std::array<std::vector<uint8_t>, 2> pixels;
    std::string error;
    const auto frame = [&](bool compact,
                           const Lights* illumination,
                           uint32_t aa,
                           const std::array<float, 12>& projection,
                           bool keep,
                           bool wet) {
        auto& context = contexts[compact ? 1 : 0];
        context.keep_on_card = keep;
        const auto reference = expanded();
        const auto result = render(
            context,
            compact ? std::span<const Vertex>(ordinary) : std::span<const Vertex>(reference),
            atlas,
            2,
            1,
            1,
            size,
            size,
            projection,
            pixels[compact ? 1 : 0],
            error,
            aa,
            nullptr,
            wet ? &water : nullptr,
            nullptr,
            {},
            illumination,
            compact ? &models : nullptr
        );
        OA_CHECK(result == Result::success);
        if (result != Result::success)
            std::fprintf(stderr, "compact marker GPU: %s\n", error.c_str());
        return result == Result::success;
    };
    bool lit_difference = false, wet_difference = false;
    for (const uint32_t aa : {1U, 4U}) {
        auto projection = classic_projection;
        projection[3] = 0.37F;
        projection[7] = 0.61F;
        std::vector<uint8_t> dry_plain;
        for (bool wet : {false, true}) {
            for (std::size_t vertex = 0; vertex < 6; ++vertex) {
                ordinary[vertex].terrain_size = wet ? -2.0F : 0.0F;
                ordinary[vertex].terrain_x = wet ? 2.0F : 0.0F;
                ordinary[vertex].terrain_y = wet ? 1.0F : 0.0F;
            }
            std::vector<uint8_t> plain;
            for (const Lights* illumination : {static_cast<const Lights*>(nullptr), &lights}) {
                for (bool compact : {false, true})
                    if (!frame(compact, illumination, aa, projection, false, wet))
                        return;
                OA_CHECK(draws_markers(contexts[1]));
                OA_CHECK(pixels[0].size() == size * size * channels && pixels[0] == pixels[1]);
                if (illumination) {
                    OA_CHECK(contexts[0].lights_drawn && contexts[1].lights_drawn);
                    lit_difference |= pixels[0] != plain;
                } else {
                    plain = pixels[0];
                }
                std::vector<uint8_t> expected;
                for (int held = 0; held < 2; ++held) {
                    for (auto& corner : packets[1].corners)
                        corner[0] += 0.25F;
                    if (!frame(false, illumination, aa, projection, false, wet))
                        return;
                    expected = pixels[0];
                    if (!frame(true, illumination, aa, projection, true, wet))
                        return;
                    OA_CHECK(contexts[1].kept_on_card && pixels[1].empty());
                    OA_CHECK(oa::app::renderer_live_gpu::kept_picture(contexts[1]) != nullptr);
                }
                OA_CHECK(read_picture(contexts[1], pixels[1], error) == Result::success);
                OA_CHECK(pixels[1] == expected);
                for (auto& corner : packets[1].corners)
                    corner[0] -= 0.5F;
            }
            if (wet)
                wet_difference |= plain != dry_plain;
            else
                dry_plain = plain;
        }
    }
    OA_CHECK(lit_difference && wet_difference);
    // A second affine camera proves the packet corners reach the turned view unchanged.
    auto turned = classic_projection;
    OA_CHECK(
        oa::app::renderer_live_camera::projection({20, -53, true}, {24, 4, 28, 32, 32, 1}, turned)
    );
    for (bool compact : {false, true})
        if (!frame(compact, &lights, 4, turned, false, true))
            return;
    OA_CHECK(pixels[0] == pixels[1] && draws_markers(contexts[1]));
    ordinary.clear();
    runs = {{0, 0, static_cast<uint32_t>(packets.size())}};
    models.marker_runs = runs;
    for (bool compact : {false, true})
        if (!frame(compact, nullptr, 1, classic_projection, false, false))
            return;
    OA_CHECK(pixels[0] == pixels[1] && !pixels[1].empty());
    const auto marker_upload_bytes = model_upload_bytes(contexts[1]);
    OA_CHECK(marker_upload_bytes >= models.markers.size() * sizeof(MarkerInstance));
    // A marker-only frame must not inspect retained ordinary-model arrays.
    // Every span owns its advertised storage, including the over-limit
    // instance array and the malformed, nonmultiple position/texture spans.
    const uint32_t stale = std::numeric_limits<uint32_t>::max();
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const std::array<uint32_t, 3> stale_corners{stale, stale, stale};
    const std::array<uint32_t, 1> stale_indices{stale};
    const std::array<uint32_t, 1> stale_pieces{stale};
    const std::array<float, 2> stale_positions{nan, -32769};
    const std::array<float, 2> stale_textures{nan, -1};
    const std::array<ShadowGroup, 1> stale_cast_groups{{{stale, stale, stale}}};
    const std::vector<ModelInstance> stale_instances(largest_model_instance_count + 1);
    models.corners = stale_corners;
    models.corners_revision = std::numeric_limits<uint64_t>::max();
    models.instances = stale_instances;
    models.positions = stale_positions;
    models.piece_frames = stale_pieces;
    models.textures = stale_textures;
    models.indices = stale_indices;
    models.cast_listed = stale_indices;
    models.cast_groups = stale_cast_groups;
    models.shadow_vertex = models.shadow_ground = std::numeric_limits<std::size_t>::max();
    models.shadow_map = {nan, nan, nan, stale, stale};
    OA_CHECK(models.runs.empty() && models.casts.empty() && !models.markers.empty());
    for (const uint32_t aa : {1U, 4U}) {
        for (bool compact : {false, true})
            if (!frame(compact, &lights, aa, classic_projection, false, false))
                return;
        OA_CHECK(pixels[0] == pixels[1] && !pixels[1].empty() && draws_markers(contexts[1]));
        OA_CHECK(model_upload_bytes(contexts[1]) == marker_upload_bytes);
    }
}

/// Serial, four-thread and compact strategic markers preserve every owner-coloured pixel.
void strategic_marker_bands_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    constexpr uint32_t columns = 200, rows = 100, spacing = 8;
    constexpr uint32_t population = columns * rows;
    constexpr uint32_t width = columns * spacing, height = rows * spacing;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr std::array<float, 12> projection{1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0};
    oa::formats::tnt::Map map;
    map.attribute_width = width / 16;
    map.attribute_height = height / 16;
    map.tile_width = width / 32;
    map.tile_height = height / 32;
    map.tile_count = 1;
    map.attributes.resize(map.attribute_width * map.attribute_height);
    map.tile_indices.assign(map.tile_width * map.tile_height, 0);
    map.tile_palette_indices.assign(32 * 32, 1);
    oa::PaletteBytes palette{};
    palette[oa::palette_entry_bytes] = 24;
    palette[oa::palette_entry_bytes + 1] = 36;
    palette[oa::palette_entry_bytes + 2] = 48;
    std::vector<oa::Unit> units(population);
    oa::app::WorldDrawList draws;
    draws.unit_markers.resize(population);
    draws.shown_map_width = width;
    draws.shown_map_height = height;
    live_scene::TestInputs inputs;
    inputs.map = &map;
    inputs.palette = &palette;
    inputs.draws = &draws;
    inputs.right = width;
    inputs.bottom = height;
    inputs.clip_width = width;
    inputs.clip_height = height;
    inputs.clip_projection = projection;
    inputs.sight.mapping = inputs.sight.line_of_sight = false;
    inputs.owner_colors[0] = {255, 96, 0};
    inputs.owner_colors[1] = {0, 160, 255};
    oa::platform::job_pool::Pool pool(4);
    std::array<live_scene::Scene, 3> scenes;
    std::array<Context, 3> contexts;
    std::array<std::vector<uint8_t>, 3> pixels;
    const uint32_t sight_width = width / 32, sight_height = height / 32;
    std::vector<uint16_t> coverage(sight_width * sight_height, 1);
    std::vector<uint16_t> mapped(coverage.size(), 1);
    inputs.sight.coverage = coverage;
    inputs.sight.player_bits = mapped;
    inputs.sight.width = static_cast<int32_t>(sight_width);
    inputs.sight.height = static_cast<int32_t>(sight_height);
    inputs.sight.mapped_bits = 1;
    std::vector<uint8_t> first;
    std::string error;
    bool used_bands = false, used_packets = false;
    for (uint32_t frame = 0; frame < 6; ++frame) {
        for (uint32_t index = 0; index < population; ++index) {
            auto& unit = units[index];
            unit.id = static_cast<uint16_t>(index + 1);
            unit.owner_index = static_cast<uint8_t>(index % 2);
            const int32_t quarter = static_cast<int32_t>(frame % 3) * fixed / 4;
            const oa::FixedVec3 shown{
                static_cast<int32_t>(index % columns * spacing) * fixed + 9 * fixed / 2 + quarter,
                0,
                static_cast<int32_t>(index / columns * spacing) * fixed + 9 * fixed / 2
            };
            draws.unit_markers[index] = oa::app::unit_marker_draw(&unit, shown);
        }
        if (frame == 3) {
            palette[oa::palette_entry_bytes] += 11;
            inputs.owner_colors[0] = {180, 240, 80};
        }
        inputs.sight.line_of_sight = inputs.sight.mapping = frame == 4;
        for (std::size_t cell = 0; cell < coverage.size(); ++cell) {
            coverage[cell] = frame == 4 && cell % 3 != 0 ? 0 : 1;
            mapped[cell] = frame == 4 && cell % 7 == 0 ? 0 : 1;
        }
        for (std::size_t version = 0; version < scenes.size(); ++version) {
            inputs.pool = version == 0 ? nullptr : &pool;
            inputs.markers_on_card = version == 2;
            auto& scene = scenes[version];
            const bool built = live_scene::build(inputs, scene, error);
            OA_CHECK(built);
            if (!built) {
                std::fprintf(stderr, "strategic marker bands Scene: %s\n", error.c_str());
                return;
            }
            if (version == 1) {
                OA_CHECK(
                    frame == 0 ? scene.passes.marker_bands.empty()
                               : scene.passes.marker_bands.size() == pool.threads()
                );
                used_bands |= !scene.passes.marker_bands.empty();
            }
            const auto models = live_scene::card_draws(scene.card_types, scene.cards);
            OA_CHECK(scene.model_count > 0 && scene.model_count <= population);
            if (version == 2) {
                OA_CHECK(models.markers.size() == scene.model_count && !models.marker_runs.empty());
                OA_CHECK(
                    scene.unit_ranges.empty() && scene.cards.units.size() == models.markers.size()
                );
                OA_CHECK(
                    std::all_of(
                        scene.cards.units.begin(), scene.cards.units.end(), [](const auto& unit) {
                            return unit.marker && unit.unit_id != 0 && unit.index_count == 6;
                        }
                    )
                );
                used_packets |= !models.markers.empty();
            } else {
                OA_CHECK(scene.unit_ranges.size() == scene.model_count);
            }
            const auto result = render(
                contexts[version],
                scene.vertices,
                scene.texture_rgba,
                scene.texture_width,
                scene.texture_height,
                scene.texture_revision,
                width,
                height,
                projection,
                pixels[version],
                error,
                1,
                &scene.atlas_update,
                &inputs.water,
                &scene.card_ground,
                {},
                nullptr,
                &models
            );
            OA_CHECK(result == Result::success);
            if (result != Result::success) {
                std::fprintf(stderr, "strategic marker bands GPU: %s\n", error.c_str());
                return;
            }
        }
        OA_CHECK(pixels[0].size() == width * height * channels);
        OA_CHECK(pixels[0] == pixels[1] && pixels[0] == pixels[2]);
        OA_CHECK(draws_markers(contexts[2]));
        if (frame == 4)
            OA_CHECK(scenes[0].model_count < population);
        else
            OA_CHECK(scenes[0].model_count == population);
        if (frame == 0)
            first = pixels[0];
    }
    OA_CHECK(used_bands && used_packets && pixels[0] != first);
}

/// A synthetic twenty-thousand-unit scene reaches the real GPU, with one
/// nonoverlapping five-pixel marker and canonical pick range per unit.
void large_marker_scene_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    namespace object = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    constexpr uint32_t columns = 200, rows = 100, spacing = 8;
    constexpr uint32_t population = columns * rows;
    constexpr uint32_t width = columns * spacing, height = rows * spacing;
    constexpr int32_t fixed = object::kThreeDoUnitsPerWorldUnit;
    constexpr std::array<uint8_t, 3> ground{24, 36, 48};
    constexpr std::array<std::array<uint8_t, 3>, 2> owners{{{255, 96, 0}, {0, 160, 255}}};
    constexpr std::array<float, 12> projection{1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0};
    static_assert(width <= largest_edge && height <= largest_edge);
    oa::formats::tnt::Map map;
    map.attribute_width = width / 16;
    map.attribute_height = height / 16;
    map.tile_width = width / 32;
    map.tile_height = height / 32;
    map.tile_count = 1;
    map.attributes.resize(map.attribute_width * map.attribute_height);
    map.tile_indices.assign(map.tile_width * map.tile_height, 0);
    map.tile_palette_indices.assign(32 * 32, 1);
    oa::PaletteBytes palette{};
    std::copy(ground.begin(), ground.end(), palette.begin() + oa::palette_entry_bytes);
    auto source = std::make_shared<object::Model>();
    source->objects.resize(1);
    auto& body = source->objects[0];
    body.vertices = {
        {0, 4 * fixed, 0},
        {2 * fixed, 4 * fixed, 0},
        {2 * fixed, 4 * fixed, -2 * fixed},
        {0, 4 * fixed, -2 * fixed}
    };
    body.primitives.resize(1);
    body.primitives[0].vertex_indices = {0, 1, 2, 3};
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    prepared.objects[0].primitives.resize(1);
    prepared.objects[0].primitives[0].flags = drawing::primitive_colored;
    prepared.objects[0].primitives[0].color = 2;
    std::vector<oa::Unit> units(population);
    oa::app::WorldDrawList draws;
    draws.shown_map_width = width;
    draws.shown_map_height = height;
    draws.models.resize(population);
    for (uint32_t index = 0; index < population; ++index) {
        auto& unit = units[index];
        unit.id = static_cast<uint16_t>(index + 1);
        unit.owner_index = index % columns < columns / 2 ? 0 : 1;
        // The model centre is one world pixel left/up from its origin.
        // Half-pixel centres give exact 5x5 squares at offsets 2..6.
        unit.position = {
            static_cast<int32_t>(index % columns * spacing) * fixed + 11 * fixed / 2,
            0,
            static_cast<int32_t>(index / columns * spacing) * fixed + 11 * fixed / 2
        };
        auto& draw = draws.models[index];
        draw.model.instance = &instance;
        draw.model.prepared = &prepared;
        draw.model.unit = &unit;
        draw.plan.linked.drawn = true;
    }
    live_scene::TestInputs inputs;
    inputs.map = &map;
    inputs.palette = &palette;
    inputs.draws = &draws;
    inputs.right = width;
    inputs.bottom = height;
    inputs.clip_width = width;
    inputs.clip_height = height;
    inputs.clip_projection = projection;
    inputs.view_direction = {0, 1, 0};
    inputs.unit_marker_pixels = 5;
    inputs.owner_colors[0] = owners[0];
    inputs.owner_colors[1] = owners[1];
    inputs.sight.line_of_sight = inputs.sight.mapping = false;
    inputs.models_on_card = true;
    live_scene::Scene scene;
    std::string error;
    const bool built = live_scene::build(inputs, scene, error);
    OA_CHECK(built);
    if (!built) {
        std::fprintf(stderr, "twenty-thousand-marker scene: %s\n", error.c_str());
        return;
    }
    OA_CHECK(scene.unit_detail_active && scene.model_count == population);
    OA_CHECK(scene.unit_ranges.size() == population);
    OA_CHECK(scene.vertices.size() == scene.terrain_vertex_count + population * 6);
    OA_CHECK(scene.vertices.size() + scene.cards.vertices <= largest_vertex_count);
    OA_CHECK(scene.cards.instances.empty() && scene.cards.positions.empty());
    OA_CHECK(scene.cards.indices.empty() && scene.cards.casts.empty());
    OA_CHECK(scene.camera_projection == projection);
    OA_CHECK(scene.camera_width == width && scene.camera_height == height);
    std::vector<uint8_t> seen(population + 1);
    for (const auto& range : scene.unit_ranges) {
        const bool valid = range.unit_id > 0 && range.unit_id <= population;
        OA_CHECK(valid && range.vertex_count == 6);
        OA_CHECK(
            range.first_vertex >= scene.terrain_vertex_count &&
            range.first_vertex + range.vertex_count <= scene.vertices.size()
        );
        if (valid)
            ++seen[range.unit_id];
    }
    OA_CHECK(std::all_of(seen.begin() + 1, seen.end(), [](uint8_t count) { return count == 1; }));
    const auto models = live_scene::card_draws(scene.card_types, scene.cards);
    Context context;
    std::vector<uint8_t> pixels;
    const auto result = render(
        context,
        scene.vertices,
        scene.texture_rgba,
        scene.texture_width,
        scene.texture_height,
        scene.texture_revision,
        width,
        height,
        projection,
        pixels,
        error,
        1,
        &scene.atlas_update,
        &inputs.water,
        &scene.card_ground,
        {},
        nullptr,
        &models
    );
    OA_CHECK(result == Result::success);
    if (result != Result::success) {
        std::fprintf(stderr, "twenty-thousand-marker GPU readback: %s\n", error.c_str());
        return;
    }
    OA_CHECK(!context.kept_on_card && pixels.size() == width * height * channels);
    if (pixels.size() != width * height * channels)
        return;
    std::size_t mismatches{};
    std::array<std::size_t, 2> owner_pixels{};
    for (uint32_t y = 0; y < height; ++y)
        for (uint32_t x = 0; x < width; ++x) {
            const auto offset = (std::size_t(y) * width + x) * channels;
            const bool marker =
                x % spacing >= 2 && x % spacing < 7 && y % spacing >= 2 && y % spacing < 7;
            const auto& expected = marker ? owners[x / spacing < columns / 2 ? 0 : 1] : ground;
            const std::array actual{pixels[offset], pixels[offset + 1], pixels[offset + 2]};
            mismatches += actual != expected || pixels[offset + 3] != 255;
            for (std::size_t owner = 0; owner < owners.size(); ++owner)
                owner_pixels[owner] += actual == owners[owner] && pixels[offset + 3] == 255;
        }
    OA_CHECK(mismatches == 0);
    OA_CHECK(owner_pixels[0] == population / 2 * 25 && owner_pixels[1] == population / 2 * 25);
    std::printf(
        "Synthetic marker Scene GPU: %zu unit ranges, %zu/%zu owner pixels, %ux%u, no window\n",
        scene.unit_ranges.size(),
        owner_pixels[0],
        owner_pixels[1],
        width,
        height
    );
}

/// Retains the actual GPU shadow and model pixels with deferred image frames,
/// including multisampling and a later translated unit.
void deferred_geometry_shadow_readback() {
    namespace object = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    namespace live_scene = oa::app::renderer_live_scene;
    constexpr uint32_t target = 64;
    constexpr int32_t fixed = object::kThreeDoUnitsPerWorldUnit;
    oa::formats::tnt::Map map;
    map.attribute_width = map.attribute_height = 4;
    map.tile_width = map.tile_height = 2;
    map.tile_count = 1;
    map.tile_indices.assign(4, 0);
    map.attributes.resize(16);
    map.tile_palette_indices.assign(32 * 32, 1);
    oa::PaletteBytes palette{};
    for (const auto channel : {0U, 1U, 2U}) {
        palette[oa::palette_entry_bytes + channel] = 160;
        palette[2 * oa::palette_entry_bytes + channel] = 220;
    }
    auto source = std::make_shared<object::Model>();
    source->objects.resize(1);
    auto& body = source->objects[0];
    body.vertices = {
        {0, 6 * fixed, 0},
        {8 * fixed, 6 * fixed, 0},
        {8 * fixed, 6 * fixed, -8 * fixed},
        {0, 6 * fixed, -8 * fixed}
    };
    body.primitives.resize(2);
    body.primitives[0].vertex_indices = {0, 1, 2, 3};
    body.primitives[1].vertex_indices = {3, 2, 1, 0};
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms();
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    for (uint32_t index = 0; index < 2; ++index) {
        drawing::PreparedPrimitive primitive;
        primitive.source_index = index;
        primitive.flags = drawing::primitive_colored;
        primitive.color = 2;
        prepared.objects[0].primitives.push_back(primitive);
    }
    oa::Unit unit{};
    unit.id = 11;
    unit.type_index = 1;
    unit.position = {24 * fixed, 0, 32 * fixed};
    oa::UnitDef definition{};
    drawing::ModelState state;
    state.image = oa::present::create_sprite(16, 16);
    std::fill(state.image.pixels.begin(), state.image.pixels.end(), 2);
    oa::app::WorldDrawList draws;
    draws.models.resize(1);
    auto& draw = draws.models[0];
    draw.model.unit = &unit;
    draw.model.def = &definition;
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.model.state = &state;
    draw.plan.linked.drawn = true;
    draw.plan.model.from_image = true;
    live_scene::TestInputs inputs;
    inputs.map = &map;
    inputs.palette = &palette;
    inputs.draws = &draws;
    inputs.right = inputs.bottom = target;
    inputs.clip_width = inputs.clip_height = target;
    inputs.clip_projection = classic_projection;
    inputs.view_direction = {0, 1, 0};
    inputs.sight.mapping = inputs.sight.line_of_sight = false;
    inputs.models_on_card = true;
    inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    std::array<Context, 3> contexts;
    std::array<std::vector<uint8_t>, 3> pictures;
    std::string error;
    for (const auto multisampling : {false, true})
        for (const uint32_t supersample : {1U, 2U}) {
            for (auto& context : contexts)
                context.multisampling_allowed = multisampling;
            for (uint32_t frame = 0; frame < 2; ++frame) {
                unit.position.x = static_cast<int32_t>(24 + frame * 3) * fixed;
                std::array<live_scene::Scene, 3> scenes;
                for (std::size_t variant = 0; variant < scenes.size(); ++variant) {
                    const bool deferred = variant == 1;
                    inputs.geometry_shadow_metadata = deferred;
                    inputs.graphics_flags = variant == 2 ? 0
                                                         : drawing::graphics_shadows |
                                                               drawing::graphics_vehicle_shadows;
                    oa::present::SpriteBuffer image;
                    if (deferred) {
                        image = std::move(state.image);
                        state.image = {};
                        state.deferred_image = drawing::ImageFrame{
                            image.sprite.width,
                            image.sprite.height,
                            image.sprite.origin_x,
                            image.sprite.origin_y
                        };
                        state.deferred_image_depth = image.sprite.aux != nullptr;
                    }
                    auto& scene = scenes[variant];
                    const bool built = live_scene::build(inputs, scene, error);
                    OA_CHECK(built);
                    if (!built)
                        std::fprintf(stderr, "deferred shadow Scene: %s\n", error.c_str());
                    if (deferred) {
                        OA_CHECK(state.image.sprite.data == nullptr && state.image.pixels.empty());
                        state.image = std::move(image);
                        state.deferred_image.reset();
                        state.deferred_image_depth = false;
                    }
                    if (!built)
                        return;
                    const auto models = live_scene::card_draws(scene.card_types, scene.cards);
                    const auto result = render(
                        contexts[variant],
                        scene.vertices,
                        scene.texture_rgba,
                        scene.texture_width,
                        scene.texture_height,
                        scene.texture_revision,
                        target,
                        target,
                        classic_projection,
                        pictures[variant],
                        error,
                        supersample,
                        &scene.atlas_update,
                        &inputs.water,
                        &scene.card_ground,
                        {},
                        nullptr,
                        &models
                    );
                    OA_CHECK(result == Result::success);
                    if (result != Result::success)
                        std::fprintf(stderr, "deferred shadow GPU: %s\n", error.c_str());
                }
                OA_CHECK(pictures[0].size() == target * target * channels);
                OA_CHECK(pictures[0] == pictures[1]);
                OA_CHECK(pictures[0] != pictures[2]);
                OA_CHECK(scenes[0].shadow_count == 1 && scenes[1].shadow_count == 1);
                OA_CHECK(scenes[0].cards.cast_corners == scenes[1].cards.cast_corners);
                OA_CHECK(scenes[0].cards.cast_listed == scenes[1].cards.cast_listed);
                OA_CHECK(scenes[0].cards.piece_frames == scenes[1].cards.piece_frames);
                OA_CHECK(scenes[0].cards.units.size() == 1 && scenes[1].cards.units.size() == 1);
                if (scenes[0].cards.units.size() == 1 && scenes[1].cards.units.size() == 1) {
                    const auto& a = scenes[0].cards.units[0];
                    const auto& b = scenes[1].cards.units[0];
                    OA_CHECK(a.unit_id == unit.id && a.unit_id == b.unit_id);
                    OA_CHECK(
                        a.left == b.left && a.top == b.top && a.right == b.right &&
                        a.bottom == b.bottom && a.bounded == b.bounded
                    );
                }
            }
        }
}

/// Keeps a real visible caster beside a large offscreen army in a cropped view.
struct ShadowViewFixture {
    static constexpr uint32_t view_edge = 64;
    static constexpr int32_t view_origin = 7168;
    static constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    oa::formats::tnt::Map map{};
    oa::PaletteBytes palette{};
    std::shared_ptr<oa::formats::objects3d::Model> source{};
    oa::sim::model_runtime::Instance instance{};
    oa::present::model::PreparedModel prepared{};
    oa::UnitDef definition{};
    oa::present::model::ModelState state{};
    std::vector<oa::Unit> units{};
    oa::app::WorldDrawList few{};
    oa::app::WorldDrawList many{};
    oa::app::renderer_live_scene::TestInputs inputs{};

    /// Builds a shared posed model whose ordinary shadow allowance is substantial.
    /// @param population visible unit and offscreen units in the army
    explicit ShadowViewFixture(uint32_t population) : units(population) {
        namespace drawing = oa::present::model;
        constexpr uint32_t world_edge = 8192;
        constexpr uint32_t primitives = 256;
        map.attribute_width = map.attribute_height = world_edge / 16;
        map.tile_width = map.tile_height = world_edge / 32;
        map.tile_count = 1;
        map.tile_indices.assign(map.tile_width * map.tile_height, 0);
        map.attributes.resize(map.attribute_width * map.attribute_height);
        map.tile_palette_indices.assign(32 * 32, 1);
        for (const auto channel : {0U, 1U, 2U}) {
            palette[oa::palette_entry_bytes + channel] = 160;
            palette[2 * oa::palette_entry_bytes + channel] = 220;
        }
        source = std::make_shared<oa::formats::objects3d::Model>();
        source->objects.resize(1);
        auto& object = source->objects[0];
        object.vertices = {
            {0, 6 * fixed, 0},
            {8 * fixed, 6 * fixed, 0},
            {8 * fixed, 6 * fixed, -8 * fixed},
            {0, 6 * fixed, -8 * fixed}
        };
        object.primitives.resize(primitives);
        prepared.objects.resize(1);
        for (uint32_t index = 0; index < primitives; ++index) {
            object.primitives[index].vertex_indices = index % 2 == 0
                                                          ? std::vector<uint16_t>{0, 1, 2, 3}
                                                          : std::vector<uint16_t>{3, 2, 1, 0};
            drawing::PreparedPrimitive primitive;
            primitive.source_index = index;
            primitive.flags = drawing::primitive_colored;
            primitive.color = 2;
            prepared.objects[0].primitives.push_back(primitive);
        }
        instance = oa::sim::model_runtime::make_instance(source);
        instance.rebuild_transforms();
        state.image = oa::present::create_sprite(16, 16);
        std::fill(state.image.pixels.begin(), state.image.pixels.end(), 2);
        many.models.resize(population);
        for (uint32_t index = 0; index < population; ++index) {
            auto& unit = units[index];
            unit.id = static_cast<uint16_t>(index + 1);
            unit.type_index = 1;
            unit.position = {
                static_cast<int32_t>(1024 + index % 256) * fixed,
                0,
                static_cast<int32_t>(1024 + index / 256) * fixed
            };
            auto& draw = many.models[index];
            draw.model.unit = &unit;
            draw.model.def = &definition;
            draw.model.instance = &instance;
            draw.model.prepared = &prepared;
            draw.model.state = &state;
            draw.plan.linked.drawn = true;
            draw.plan.model.from_image = true;
        }
        units[0].position = {(view_origin + 24) * fixed, 0, (view_origin + 32) * fixed};
        few.models.push_back(many.models[0]);
        inputs.map = &map;
        inputs.palette = &palette;
        inputs.draws = &many;
        inputs.left = inputs.top = view_origin;
        inputs.right = inputs.bottom = view_origin + view_edge;
        inputs.clip_width = inputs.clip_height = view_edge;
        inputs.clip_projection = {
            1, 0, 0, -float(view_origin), 0, -0.5F, 1, -float(view_origin), 0, 1, 0.5F, 0
        };
        inputs.view_direction = {0, 1, 0};
        inputs.sight.mapping = inputs.sight.line_of_sight = false;
        inputs.models_on_card = true;
        inputs.unit_marker_pixels = 1;
        inputs.graphics_flags = drawing::graphics_shadows | drawing::graphics_vehicle_shadows;
    }
};

/// Keeps real GPU pixels and picking while omitting provably invisible casts.
void ground_shadow_view_readback() {
    namespace live_scene = oa::app::renderer_live_scene;
    ShadowViewFixture fixture(20000);
    auto& inputs = fixture.inputs;
    std::string error;
    std::array<Context, 3> contexts;
    std::array<std::vector<uint8_t>, 3> pictures;
    const auto read = [&](live_scene::Scene& scene,
                          Context& context,
                          std::vector<uint8_t>& picture,
                          uint32_t supersample) {
        const auto models = live_scene::card_draws(scene.card_types, scene.cards);
        const auto result = render(
            context,
            scene.vertices,
            scene.texture_rgba,
            scene.texture_width,
            scene.texture_height,
            scene.texture_revision,
            ShadowViewFixture::view_edge,
            ShadowViewFixture::view_edge,
            inputs.clip_projection,
            picture,
            error,
            supersample,
            &scene.atlas_update,
            &inputs.water,
            &scene.card_ground,
            {},
            nullptr,
            &models
        );
        OA_CHECK(result == Result::success);
        if (result != Result::success)
            std::fprintf(stderr, "shadow-view GPU: %s\n", error.c_str());
    };
    for (const auto multisampling : {false, true})
        for (const uint32_t supersample : {1U, 2U}) {
            for (auto& context : contexts)
                context.multisampling_allowed = multisampling;
            for (std::size_t variant = 0; variant < 3; ++variant) {
                inputs.draws = variant == 0 ? &fixture.few : &fixture.many;
                inputs.geometry_shadows_in_view = variant != 0;
                inputs.graphics_flags = variant == 2
                                            ? 0
                                            : oa::present::model::graphics_shadows |
                                                  oa::present::model::graphics_vehicle_shadows;
                live_scene::Scene scene;
                const bool built = live_scene::build(inputs, scene, error);
                OA_CHECK(built);
                if (!built) {
                    std::fprintf(stderr, "shadow-view Scene: %s\n", error.c_str());
                    return;
                }
                OA_CHECK(scene.cards.units.size() == 1);
                OA_CHECK(scene.cards.casts.size() == (variant == 2 ? 0U : 1U));
                read(scene, contexts[variant], pictures[variant], supersample);
            }
            OA_CHECK(
                pictures[0].size() ==
                ShadowViewFixture::view_edge * ShadowViewFixture::view_edge * channels
            );
            OA_CHECK(pictures[0] == pictures[1]);
            OA_CHECK(pictures[0] != pictures[2]);
        }
    // Exercise both sides of each shadow-map edge at fractional origins,
    // including a visible body whose shadow lies beyond the map.
    fixture.few.models.push_back(fixture.many.models[1]);
    // Remove an earlier offscreen cast as well: the visible caster's
    // absolute depth changes while its actual shadow stays the same.
    std::swap(fixture.few.models[0], fixture.few.models[1]);
    inputs.draws = &fixture.few;
    inputs.graphics_flags =
        oa::present::model::graphics_shadows | oa::present::model::graphics_vehicle_shadows;
    constexpr int32_t fixed = ShadowViewFixture::fixed;
    const std::array<std::array<int32_t, 2>, 16> offsets{
        {{-16 * fixed - 1, 32 * fixed + fixed / 4},
         {-16 * fixed + 1, 32 * fixed - fixed / 4},
         {-12 * fixed + fixed / 4, 32 * fixed},
         {-5 * fixed + fixed / 4, 32 * fixed},
         {50 * fixed - fixed / 4, 32 * fixed},
         {59 * fixed - 1, 32 * fixed},
         {63 * fixed - 1, 32 * fixed + fixed / 4},
         {63 * fixed + 1, 32 * fixed - fixed / 4},
         {24 * fixed, -9 * fixed - 1},
         {24 * fixed, -8 * fixed + 1},
         {24 * fixed, -4 * fixed - fixed / 4},
         {24 * fixed, fixed / 4},
         {24 * fixed, 61 * fixed + fixed / 4},
         {24 * fixed, 66 * fixed + fixed / 4},
         {24 * fixed, 70 * fixed - 1},
         {24 * fixed, 70 * fixed + 1}}
    };
    std::size_t culled{}, kept{};
    for (const auto& offset : offsets) {
        fixture.units[1].position = {
            ShadowViewFixture::view_origin * fixed + offset[0],
            0,
            ShadowViewFixture::view_origin * fixed + offset[1]
        };
        std::array<live_scene::Scene, 2> scenes;
        for (std::size_t variant = 0; variant < scenes.size(); ++variant) {
            inputs.geometry_shadows_in_view = variant != 0;
            const bool built = live_scene::build(inputs, scenes[variant], error);
            OA_CHECK(built);
            if (!built)
                return;
            read(scenes[variant], contexts[variant], pictures[variant], 1);
        }
        OA_CHECK(pictures[0] == pictures[1]);
        OA_CHECK(scenes[0].cards.units.size() == scenes[1].cards.units.size());
        for (std::size_t index = 0;
             index < std::min(scenes[0].cards.units.size(), scenes[1].cards.units.size());
             ++index) {
            const auto& a = scenes[0].cards.units[index];
            const auto& b = scenes[1].cards.units[index];
            OA_CHECK(
                a.unit_id == b.unit_id && a.left == b.left && a.top == b.top &&
                a.right == b.right && a.bottom == b.bottom && a.bounded == b.bounded
            );
        }
        OA_CHECK(scenes[1].unit_detail.size() == 2);
        if (scenes[1].unit_detail.size() == 2) {
            if (scenes[1].unit_detail[0].shadow_outside)
                ++culled;
            else
                ++kept;
        }
    }
    OA_CHECK(culled != 0 && kept != 0);
}

/// Contained zooms show the same GPU pixels and unit picking triangles as
/// freshly rebuilt terrain, including relief and a changed fog boundary.
void contained_ground_readback() {
    namespace live = oa::app::renderer_live_scene;
    constexpr uint32_t tiles = 32, target = 128, tile_edge = 32;
    constexpr int32_t extent = tiles * tile_edge;
    constexpr int32_t fixed = oa::formats::objects3d::kThreeDoUnitsPerWorldUnit;
    constexpr std::array<float, 12> projection{
        0.5F, 0, -0.25F, -64, 0.25F, -0.4F, 0.5F, -320, 0, 1, 0, 0
    };
    oa::formats::tnt::Map map{};
    map.attribute_width = map.attribute_height = tiles * 2;
    map.tile_width = map.tile_height = tiles;
    map.tile_count = 1;
    map.attributes.resize(map.attribute_width * map.attribute_height);
    map.tile_indices.assign(tiles * tiles, 0);
    map.tile_palette_indices.resize(tile_edge * tile_edge);
    for (uint32_t row = 0; row < map.attribute_height; ++row)
        for (uint32_t column = 0; column < map.attribute_width; ++column)
            map.attributes[row * map.attribute_width + column].height =
                static_cast<uint8_t>((column * 3 + row * 5) % 40);
    for (std::size_t pixel = 0; pixel < map.tile_palette_indices.size(); ++pixel)
        map.tile_palette_indices[pixel] = static_cast<uint8_t>(1 + pixel % 3);
    oa::PaletteBytes palette{};
    for (uint32_t index = 1; index <= 3; ++index) {
        palette[index * oa::palette_entry_bytes] = static_cast<uint8_t>(index * 50);
        palette[index * oa::palette_entry_bytes + 1] = static_cast<uint8_t>(180 - index * 30);
        palette[index * oa::palette_entry_bytes + 2] = static_cast<uint8_t>(index * 35);
    }
    oa::Unit marker{};
    marker.id = 19;
    marker.position = {512 * fixed, 20 * fixed, 512 * fixed};
    oa::app::WorldDrawList draws{};
    draws.unit_markers = {oa::app::unit_marker_draw(&marker, marker.position)};
    live::TestInputs in{};
    in.map = &map;
    in.palette = &palette;
    in.draws = &draws;
    in.right = in.bottom = extent;
    in.clip_width = in.clip_height = target;
    in.clip_projection = projection;
    in.detail_scale = 0.4F;
    in.tiles_hold_while_moving = true;
    in.sight.mapping = in.sight.line_of_sight = false;
    in.owner_colors[0] = {255, 80, 20};
    std::array<live::Scene, 2> scenes{};
    std::array<Context, 2> contexts{};
    std::array<std::vector<uint8_t>, 2> pixels{};
    std::string error;
    std::array<uint16_t, tiles * tiles> coverage{}, mapped{};
    coverage.fill(1);
    mapped.fill(1);
    uint64_t retained{};
    for (uint32_t frame = 0; frame < 10; ++frame) {
        const float zoom = frame < 2 ? 1 : 1 + (frame - 1) * 0.1F;
        for (const std::size_t row : {std::size_t{0}, std::size_t{4}}) {
            for (std::size_t column = 0; column < 4; ++column)
                in.clip_projection[row + column] = projection[row + column] * zoom;
            in.clip_projection[row + 3] += target / 2.0F * (1 - zoom);
        }
        if (frame == 6) {
            in.sight.width = in.sight.height = tiles;
            in.sight.coverage = coverage;
            in.sight.player_bits = mapped;
            in.sight.mapped_bits = 1;
            in.sight.mapping = in.sight.line_of_sight = true;
            for (uint32_t row = 0; row < tiles; ++row)
                coverage[row * tiles + tiles / 2] = 0;
        }
        if (frame >= 8) {
            in.sea_level = 20;
            in.water.sea_level = 20;
            in.water.ripples = in.water.coastal_waves = 1;
            in.water.seconds = static_cast<float>(frame);
        }
        for (std::size_t index = 0; index < scenes.size(); ++index) {
            in.ground_holds_contained_views = index == 0;
            OA_CHECK(live::build(in, scenes[index], error));
            auto& scene = scenes[index];
            std::array<std::vector<std::array<float, 3>>, 2> picking_points;
            for (auto& points : picking_points)
                points.resize(scene.vertices.size());
            const auto coordinates =
                oa::app::renderer_live_picking::ground_coordinates(scene, true);
            constexpr std::size_t picking_block_vertices = 32 * 3;
            for (std::size_t first = 0; first < scene.vertices.size();
                 first += picking_block_vertices) {
                const auto end = std::min(scene.vertices.size(), first + picking_block_vertices);
                const auto a = oa::app::renderer_live_picking::project_block(
                    scene.vertices, {}, in.clip_projection, first, end, picking_points[0]
                );
                const auto b = oa::app::renderer_live_picking::project_block(
                    scene.vertices, coordinates, in.clip_projection, first, end, picking_points[1]
                );
                OA_CHECK(std::memcmp(a.data(), b.data(), sizeof(a)) == 0);
            }
            OA_CHECK(
                std::memcmp(
                    picking_points[0].data(),
                    picking_points[1].data(),
                    picking_points[0].size() * sizeof(picking_points[0][0])
                ) == 0
            );
            OA_CHECK(
                render(
                    contexts[index],
                    scene.vertices,
                    scene.texture_rgba,
                    scene.texture_width,
                    scene.texture_height,
                    scene.texture_revision,
                    target,
                    target,
                    in.clip_projection,
                    pixels[index],
                    error,
                    1,
                    &scene.atlas_update,
                    &in.water,
                    &scene.card_ground
                ) == Result::success
            );
        }
        if (frame == 1)
            retained = scenes[0].ground_revision;
        if (frame > 1 && frame < 6)
            OA_CHECK(scenes[0].ground_revision == retained);
        if (frame == 6)
            OA_CHECK(scenes[0].ground_revision != retained);
        OA_CHECK(pixels[0].size() == target * target * channels);
        OA_CHECK(pixels[0] == pixels[1]);
        OA_CHECK(scenes[0].unit_ranges.size() == 1 && scenes[1].unit_ranges.size() == 1);
        if (scenes[0].unit_ranges.size() == 1 && scenes[1].unit_ranges.size() == 1) {
            const auto& a = scenes[0].unit_ranges[0];
            const auto& b = scenes[1].unit_ranges[0];
            OA_CHECK(a.unit_id == marker.id && a.unit_id == b.unit_id);
            OA_CHECK(a.vertex_count == b.vertex_count);
            OA_CHECK(
                std::memcmp(
                    scenes[0].vertices.data() + a.first_vertex,
                    scenes[1].vertices.data() + b.first_vertex,
                    a.vertex_count * sizeof(Vertex)
                ) == 0
            );
        }
    }
}

/// A vertex of constant camera depth whose classic projection lands on (x, y).
Vertex depth_vertex(float x, float y, float depth) {
    const float z = (y + 0.5F * depth) / 1.25F;
    const float height = depth - 0.5F * z;
    Vertex vertex{};
    vertex.x = x;
    vertex.height = height;
    vertex.z = z;
    vertex.brightness = 1;
    vertex.opacity = 1;
    vertex.terrain_known = 1;
    vertex.red = 1;
    vertex.green = 1;
    vertex.blue = 1;
    return vertex;
}

/// One channel of a pixel, or 0 when the picture does not hold it.
uint8_t picture_channel(
    const std::vector<uint8_t>& pixels, uint32_t edge, uint32_t x, uint32_t y, uint32_t component
) {
    const size_t offset = (size_t(y) * edge + x) * channels + component;
    if (offset >= pixels.size())
        return 0;
    return pixels[offset];
}

/// Depth of field blurs a surface far from the focus, and haze follows depth.
/// Ground the player has never seen, and the void past the map, keep their
/// black: neither cue lightens them. No device skips.
int depth_cues() {
    constexpr uint32_t edge = 32;
    Scene scene;
    scene.atlas = {full_channel, 0, 0, full_channel};
    // A far triangle across the top and a near one across the bottom, each
    // at one camera depth, so the interiors are not the triangle's edge.
    const Vertex far_band[] = {
        depth_vertex(0, 0, 2), depth_vertex(40, 0, 2), depth_vertex(0, 14, 2)
    };
    const Vertex near_band[] = {
        depth_vertex(0, 16, 20), depth_vertex(40, 16, 20), depth_vertex(0, 40, 20)
    };
    // Ground never seen at the focus's depth, at the bottom right, drawn
    // black with no visibility: across a gap of void from the near band.
    Vertex unseen_band[] = {
        depth_vertex(40, 16, 20), depth_vertex(40, 40, 20), depth_vertex(16, 40, 20)
    };
    for (Vertex& corner : unseen_band)
        corner.brightness = 0;
    scene.vertices.assign(std::begin(far_band), std::end(far_band));
    scene.vertices.insert(scene.vertices.end(), std::begin(near_band), std::end(near_band));
    scene.vertices.insert(scene.vertices.end(), std::begin(unseen_band), std::end(unseen_band));
    // A pixel of that ground within the blur's reach of the near band, and
    // a pixel of void between the bands.
    constexpr uint32_t unseen_x = 31;
    constexpr uint32_t unseen_y = 27;
    constexpr uint32_t void_x = 20;
    constexpr uint32_t void_y = 15;
    const auto dark = [&](uint32_t x, uint32_t y) {
        for (uint32_t component = 0; component < 3; ++component)
            if (picture_channel(scene.pixels, edge, x, y, component) > 20)
                return false;
        return true;
    };
    const auto draw = [&](const DepthCue* cue) {
        return render(
            scene.context,
            scene.vertices,
            scene.atlas,
            1,
            1,
            1,
            edge,
            edge,
            scene.projection,
            scene.pixels,
            scene.error,
            1,
            nullptr,
            nullptr,
            nullptr,
            {},
            nullptr,
            nullptr,
            cue
        );
    };
    if (draw(nullptr) == Result::unavailable)
        return skipped;
    OA_CHECK(draw(nullptr) == Result::success);
    const std::vector<uint8_t> plain = scene.pixels;
    uint32_t far_x = edge;
    uint32_t far_y = 0;
    uint32_t near_x = edge;
    uint32_t near_y = 0;
    for (uint32_t y = 2; y < 10; ++y) {
        for (uint32_t x = 2; x + 2 < edge; ++x) {
            if (picture_channel(plain, edge, x, y, 0) > 200 &&
                picture_channel(plain, edge, x, y, 2) < 20) {
                far_x = x;
                far_y = y;
            }
        }
    }
    for (uint32_t y = 20; y < 30; ++y) {
        for (uint32_t x = 2; x + 2 < edge; ++x) {
            if (picture_channel(plain, edge, x, y, 0) > 200 &&
                picture_channel(plain, edge, x, y, 2) < 20) {
                near_x = x;
                near_y = y;
            }
        }
    }
    OA_CHECK(far_x < edge);
    OA_CHECK(near_x < edge);
    OA_CHECK(dark(unseen_x, unseen_y));
    OA_CHECK(dark(void_x, void_y));
    DepthCue idle{};
    OA_CHECK(draw(&idle) == Result::success);
    OA_CHECK(!scene.context.depth_drawn);
    OA_CHECK(scene.pixels == plain);
    scene.context.lights_allowed = false;
    DepthCue refused{};
    refused.focus = 20;
    refused.range = 0.5F;
    refused.max_blur = 8;
    refused.blur_scale = 8.0F / 17.5F;
    refused.haze = 1;
    refused.haze_blue = 1;
    refused.near_depth = 20;
    refused.depth_span = 18;
    OA_CHECK(draw(&refused) == Result::success);
    OA_CHECK(!scene.context.depth_drawn);
    OA_CHECK(scene.pixels == plain);
    scene.context.lights_allowed = true;
    DepthCue field{};
    field.focus = 20;
    field.range = 0.5F;
    field.max_blur = 8;
    field.blur_scale = 8.0F / 17.5F;
    field.near_depth = 20;
    field.depth_span = 18;
    OA_CHECK(draw(&field) == Result::success);
    OA_CHECK(scene.context.depth_drawn);
    const uint8_t near_red = picture_channel(scene.pixels, edge, near_x, near_y, 0);
    const uint8_t far_red = picture_channel(scene.pixels, edge, far_x, far_y, 0);
    OA_CHECK(near_red > 200);
    OA_CHECK(far_red < near_red);
    OA_CHECK(far_red < 180);
    OA_CHECK(dark(unseen_x, unseen_y));
    OA_CHECK(dark(void_x, void_y));
    DepthCue haze{};
    haze.haze = 1;
    haze.haze_blue = 1;
    haze.near_depth = 20;
    haze.depth_span = 18;
    OA_CHECK(draw(&haze) == Result::success);
    OA_CHECK(scene.context.depth_drawn);
    OA_CHECK(picture_channel(scene.pixels, edge, near_x, near_y, 0) > 200);
    OA_CHECK(picture_channel(scene.pixels, edge, near_x, near_y, 2) < 30);
    OA_CHECK(picture_channel(scene.pixels, edge, far_x, far_y, 2) > 200);
    OA_CHECK(picture_channel(scene.pixels, edge, far_x, far_y, 0) < 30);
    OA_CHECK(dark(unseen_x, unseen_y));
    OA_CHECK(dark(void_x, void_y));
    return 0;
}

/// What the live picture claims while replacement_on_the_card is running.
oa::present::renderer::Capabilities replacement_claims{};

oa::present::renderer::Capabilities replacement_claims_of(void*) {
    return replacement_claims;
}

/// True when `atlas` holds a solid width-by-height block of one opaque colour.
bool atlas_holds(
    std::span<const uint8_t> atlas,
    uint32_t stride,
    uint32_t block_width,
    uint32_t block_height,
    uint8_t red,
    uint8_t green,
    uint8_t blue
) {
    if (stride == 0 || block_width == 0 || block_height == 0 || atlas.size() < stride * channels)
        return false;
    const uint32_t rows = static_cast<uint32_t>(atlas.size() / (std::size_t{stride} * channels));
    if (block_width > stride || block_height > rows)
        return false;
    for (uint32_t y = 0; y + block_height <= rows; ++y) {
        for (uint32_t x = 0; x + block_width <= stride; ++x) {
            bool matched = true;
            for (uint32_t row = 0; matched && row < block_height; ++row) {
                for (uint32_t column = 0; column < block_width; ++column) {
                    const std::size_t at =
                        (static_cast<std::size_t>(y + row) * stride + (x + column)) * channels;
                    if (atlas[at] != red || atlas[at + 1] != green || atlas[at + 2] != blue ||
                        atlas[at + 3] != full_channel) {
                        matched = false;
                        break;
                    }
                }
            }
            if (matched)
                return true;
        }
    }
    return false;
}

/// A 3 by 3 picture. The face is 32 pixels on a side, and the card reads a
/// pixel centre while draw_unit_frame reads the left of that pixel. With
/// three texels those two land in the same texel, and the first four still
/// differ, so a turned or mirrored picture cannot match.
constexpr uint32_t replacement_edge = 3;
constexpr std::array<std::array<uint8_t, 3>, replacement_edge * replacement_edge>
    replacement_texels{{
        {9, 40, 180},
        {220, 30, 30},
        {15, 15, 80},
        {30, 200, 40},
        {240, 220, 20},
        {80, 15, 15},
        {15, 80, 15},
        {80, 80, 15},
        {40, 15, 80},
    }};

/// True when `atlas` holds that 3 by 3 picture, texel for texel.
bool atlas_holds_quadrants(std::span<const uint8_t> atlas, uint32_t stride) {
    if (stride < replacement_edge ||
        atlas.size() < std::size_t{stride} * replacement_edge * channels)
        return false;
    const uint32_t rows = static_cast<uint32_t>(atlas.size() / (std::size_t{stride} * channels));
    if (rows < replacement_edge)
        return false;
    for (uint32_t y = 0; y + replacement_edge <= rows; ++y) {
        for (uint32_t x = 0; x + replacement_edge <= stride; ++x) {
            bool matched = true;
            for (uint32_t row = 0; matched && row < replacement_edge; ++row) {
                for (uint32_t column = 0; column < replacement_edge; ++column) {
                    const auto& color = replacement_texels[row * replacement_edge + column];
                    const std::size_t at =
                        (static_cast<std::size_t>(y + row) * stride + (x + column)) * channels;
                    if (atlas[at] != color[0] || atlas[at + 1] != color[1] ||
                        atlas[at + 2] != color[2] || atlas[at + 3] != full_channel) {
                        matched = false;
                        break;
                    }
                }
            }
            if (matched)
                return true;
        }
    }
    return false;
}

#if SDL_VERSION_ATLEAST(3, 4, 0)
/// Read the same battlefield before and after Full draws the pack's warm pass.
void pack_effect_readback(SDL_GPUDevice* card, oa::present::materials::Lookup& lookup) {
    namespace effects = oa::app::full_effects;
    namespace materials = oa::present::materials;
    constexpr int width = 128;
    constexpr int height = 96;
    const std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)> renderer(
        SDL_CreateGPURenderer(card, nullptr), SDL_DestroyRenderer
    );
    auto* draw = renderer.get();
    OA_CHECK(draw != nullptr);
    if (!draw)
        return;
    const std::unique_ptr<SDL_Texture, decltype(&SDL_DestroyTexture)> target(
        SDL_CreateTexture(draw, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height),
        SDL_DestroyTexture
    );
    const bool ready = target && SDL_SetRenderTarget(draw, target.get());
    OA_CHECK(ready);
    if (!ready)
        return;

    // One half takes the full shift, the other reaches the red ceiling.
    OA_CHECK(SDL_SetRenderDrawColor(draw, 60, 90, 180, 255));
    OA_CHECK(SDL_RenderClear(draw));
    constexpr SDL_FRect half{0, 0, width / 2, height};
    OA_CHECK(SDL_SetRenderDrawColor(draw, 230, 120, 80, 255));
    OA_CHECK(SDL_RenderFillRect(draw, &half));
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    OA_CHECK(!materials::bound_picture_effects());
    const Surface before(SDL_RenderReadPixels(draw, nullptr), SDL_DestroySurface);

    constexpr materials::PictureEffectChoice warm[]{{materials::PictureEffect::warm, 255}};
    OA_CHECK(lookup.install_picture_effects(warm).status == materials::InstallStatus::installed);
    oa::present::gpu_world::bind_drawing_replacements(&lookup);
    OA_CHECK(materials::bound_picture_effects());
    effects::Upload upload;
    const auto failure = effects::compose(
        draw,
        upload,
        {0, 0, width, height},
        nullptr,
        1,
        [](const effects::Pixels& image) {
            materials::apply_bound_picture_effects(
                image.bytes, image.width, image.height, image.pitch
            );
        },
        nullptr,
        {},
        target.get(),
        effects::Pass::world
    );
    OA_CHECK(failure.empty());
    if (!failure.empty())
        std::fprintf(stderr, "pack warm pass: %s\n", failure.c_str());
    const Surface after(SDL_RenderReadPixels(draw, nullptr), SDL_DestroySurface);
    OA_CHECK(before && after);
    if (!before || !after)
        return;

    // Full warmth moves 40 levels from blue to red, saturating each channel.
    constexpr int shift = 40;
    int matched = 0;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            uint8_t r, g, b, a, red, green, blue, alpha;
            if (SDL_ReadSurfacePixel(before.get(), x, y, &r, &g, &b, &a) &&
                SDL_ReadSurfacePixel(after.get(), x, y, &red, &green, &blue, &alpha) &&
                red == std::min(255, r + shift) && blue == std::max(0, b - shift) && green == g &&
                alpha == a && red > r && blue < b)
                ++matched;
        }
    }
    std::printf("pack warm pass: %d of %d pixels matched and changed\n", matched, width * height);
    OA_CHECK(matched == width * height);
}
#endif

/// A Full 3D picture draws an installed replacement on a model's faces.
///
/// Nothing installed leaves the palette frame. A live picture that is not
/// registered does not keep the lookup. The card's pixels are held
/// to draw_unit_frame for the same posed unit.
void replacement_on_the_card() {
    namespace object = oa::formats::objects3d;
    namespace drawing = oa::present::model;
    namespace runtime = oa::sim::model_runtime;
    namespace live_scene = oa::app::renderer_live_scene;
    namespace gpu = oa::present::gpu_world;
    namespace materials = oa::present::materials;
    constexpr uint32_t edge = 128;
    constexpr int32_t fixed = object::kThreeDoUnitsPerWorldUnit;
    constexpr uint8_t palette_red = 1;
    constexpr uint8_t palette_green = 2;
    constexpr uint8_t palette_blue = 3;
    // make_instance negates x and z once. These source corners land on
    // screen x 16..48 and y 16..48 after that, two world units above the ground.
    auto source = std::make_shared<object::Model>();
    source->objects.resize(1);
    auto& body = source->objects[0];
    body.vertices = {
        {-16 * fixed, 2 * fixed, 17 * fixed},
        {-48 * fixed, 2 * fixed, 17 * fixed},
        {-48 * fixed, 2 * fixed, 49 * fixed},
        {-16 * fixed, 2 * fixed, 49 * fixed}
    };
    body.primitives.resize(1);
    body.primitives[0].vertex_indices = {0, 1, 2, 3};
    body.primitives[0].texture_name = "panel";
    std::array<uint8_t, 4> indices{1, 1, 1, 1};
    oa::Sprite palette_frame{};
    palette_frame.width = 2;
    palette_frame.height = 2;
    palette_frame.encoding = OA_SPRITE_RAW;
    palette_frame.data = indices.data();
    drawing::PreparedModel prepared;
    prepared.objects.resize(1);
    drawing::PreparedPrimitive primitive;
    primitive.source_index = 0;
    primitive.frame = &palette_frame;
    prepared.objects[0].primitives.push_back(primitive);
    auto instance = runtime::make_instance(source);
    instance.rebuild_transforms();
    oa::formats::tnt::Map map;
    map.attribute_width = map.attribute_height = edge / 16;
    map.tile_width = map.tile_height = edge / 32;
    map.tile_count = 1;
    map.tile_indices.assign(map.tile_width * map.tile_height, 0);
    map.attributes.resize(map.attribute_width * map.attribute_height);
    map.tile_palette_indices.assign(32 * 32, 0);
    oa::PaletteBytes palette{};
    palette[oa::palette_entry_bytes + 0] = palette_red;
    palette[oa::palette_entry_bytes + 1] = palette_green;
    palette[oa::palette_entry_bytes + 2] = palette_blue;
    oa::Unit unit{};
    unit.id = 7;
    oa::app::WorldDrawList draws;
    draws.models.resize(1);
    auto& draw = draws.models[0];
    draw.model.unit = &unit;
    draw.model.instance = &instance;
    draw.model.prepared = &prepared;
    draw.plan.linked.drawn = true;
    live_scene::TestInputs inputs;
    inputs.map = &map;
    inputs.palette = &palette;
    inputs.draws = &draws;
    inputs.right = inputs.bottom = edge;
    inputs.clip_width = inputs.clip_height = edge;
    inputs.clip_projection = classic_projection;
    inputs.view_direction = {0, 1, 0};
    inputs.sight.mapping = inputs.sight.line_of_sight = false;
    inputs.models_on_card = true;
    inputs.graphics_flags = 0;
    const auto build = [&](live_scene::Scene& scene) {
        std::string error;
        const bool built = live_scene::build(inputs, scene, error);
        OA_CHECK(built);
        if (!built)
            std::fprintf(stderr, "replacement scene: %s\n", error.c_str());
        return built;
    };
    live_scene::Scene plain;
    if (!build(plain))
        return;
    OA_CHECK(!plain.cards.instances.empty());
    OA_CHECK(atlas_holds(
        plain.texture_rgba, plain.texture_width, 2, 2, palette_red, palette_green, palette_blue
    ));
    OA_CHECK(!atlas_holds_quadrants(plain.texture_rgba, plain.texture_width));
    Context context;
    context.multisampling_allowed = false;
    std::vector<uint8_t> plain_pixels;
    std::string error;
    const auto shown =
        [&](live_scene::Scene& scene, std::vector<uint8_t>& pixels, uint64_t revision) {
            const auto models = live_scene::card_draws(scene.card_types, scene.cards);
            const auto result = render(
                context,
                scene.vertices,
                scene.texture_rgba,
                scene.texture_width,
                scene.texture_height,
                revision,
                edge,
                edge,
                classic_projection,
                pixels,
                error,
                1,
                nullptr,
                &inputs.water,
                &scene.card_ground,
                {},
                nullptr,
                &models
            );
            OA_CHECK(result == Result::success);
            if (result != Result::success)
                std::fprintf(stderr, "replacement card: %s\n", error.c_str());
            OA_CHECK(pixels.size() == edge * edge * channels);
            return result == Result::success && pixels.size() == edge * edge * channels;
        };
    if (!shown(plain, plain_pixels, 1))
        return;

    struct ClaimsGuard {
        ~ClaimsGuard() {
            gpu::bind_drawing_replacements(nullptr);
            oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
        }
    } guard;

    const auto admit = [](bool programmable) {
        replacement_claims = {};
        replacement_claims.uses_card = true;
        replacement_claims.draws_on_card = true;
        replacement_claims.turned_view = true;
        replacement_claims.turned_on_card = programmable;
        replacement_claims.programmable_materials = programmable;
        oa::present::renderer::Hooks hooks;
        hooks.capabilities = replacement_claims_of;
        oa::present::renderer::engine_session().add(oa::present::renderer::Path::live, hooks);
    };
    admit(true);
    std::vector<uint8_t> replacement_bytes(replacement_edge * replacement_edge * 4);
    for (uint32_t y = 0; y < replacement_edge; ++y) {
        for (uint32_t x = 0; x < replacement_edge; ++x) {
            const auto& color = replacement_texels[y * replacement_edge + x];
            const std::size_t at = (static_cast<std::size_t>(y) * replacement_edge + x) * 4;
            replacement_bytes[at] = color[0];
            replacement_bytes[at + 1] = color[1];
            replacement_bytes[at + 2] = color[2];
            replacement_bytes[at + 3] = full_channel;
        }
    }
    materials::Lookup lookup;
    materials::TextureAsset asset;
    asset.name = "panel";
    asset.picture.width = replacement_edge;
    asset.picture.height = replacement_edge;
    asset.picture.pixels = replacement_bytes;
    OA_CHECK(lookup.install(asset).status == materials::InstallStatus::installed);
    gpu::bind_drawing_replacements(&lookup);
    OA_CHECK(gpu::card_face_picture("panel", false, 0).truecolour);
    live_scene::Scene replaced;
    if (!build(replaced))
        return;
    OA_CHECK(!replaced.cards.instances.empty());
    OA_CHECK(atlas_holds_quadrants(replaced.texture_rgba, replaced.texture_width));
    OA_CHECK(!atlas_holds(
        replaced.texture_rgba,
        replaced.texture_width,
        2,
        2,
        palette_red,
        palette_green,
        palette_blue
    ));
    std::vector<uint8_t> card_pixels;
    if (!shown(replaced, card_pixels, 2))
        return;

    gpu::ModelMesh mesh;
    constexpr std::array<std::pair<float, float>, 4> corners{
        {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}}
    };
    mesh.source_vertex = {0, 1, 2, 3};
    for (const auto& [u, v] : corners) {
        gpu::MeshVertex vertex;
        vertex.u = u;
        vertex.v = v;
        vertex.red = vertex.green = vertex.blue = vertex.alpha = full_channel;
        mesh.vertices.push_back(vertex);
    }
    gpu::MeshPrimitive run;
    run.corner_count = 4;
    run.texture = 0;
    run.flags = gpu::primitive_flag_textured;
    mesh.primitives.push_back(run);
    gpu::MeshPiece piece;
    piece.vertex_count = 4;
    piece.primitive_count = 1;
    mesh.pieces.push_back(piece);
    gpu::MeshTexture texture;
    texture.name = "panel";
    texture.kind = gpu::TextureKind::fixed;
    texture.readable = true;
    texture.width = replacement_edge;
    texture.height = replacement_edge;
    mesh.textures.push_back(texture);
    oa::Palette reference_palette{};
    reference_palette.entries[1] = {palette_red, palette_green, palette_blue, 0};
    const gpu::UnitFrame reference = gpu::draw_unit_frame(
        mesh,
        instance,
        static_cast<int32_t>(edge),
        static_cast<int32_t>(edge),
        0,
        0,
        reference_palette,
        1,
        0,
        0,
        true,
        &lookup
    );
    OA_CHECK(reference.pixels.size() == card_pixels.size());
    if (reference.pixels.size() != card_pixels.size())
        return;
    std::size_t differ = 0;
    std::size_t painted = 0;
    // The four texels the 32-pixel face actually reads. Each must show, or a
    // solid picture would pass this comparison with any texture coordinates.
    constexpr std::array<std::size_t, 4> shown_texels{0, 1, 3, 4};
    std::array<std::size_t, 4> seen{};
    for (std::size_t pixel = 0; pixel < edge * edge; ++pixel) {
        const std::size_t at = pixel * channels;
        const bool written = reference.pixels[at + 3] != 0;
        const uint8_t expect_red = written ? reference.pixels[at] : 0;
        const uint8_t expect_green = written ? reference.pixels[at + 1] : 0;
        const uint8_t expect_blue = written ? reference.pixels[at + 2] : 0;
        for (std::size_t index = 0; index < shown_texels.size(); ++index) {
            const auto& color = replacement_texels[shown_texels[index]];
            if (reference.pixels[at] == color[0] && reference.pixels[at + 1] == color[1] &&
                reference.pixels[at + 2] == color[2] && reference.pixels[at + 3] == full_channel)
                ++seen[index];
        }
        const bool quadrant = [&] {
            for (const auto& color : replacement_texels) {
                if (card_pixels[at] == color[0] && card_pixels[at + 1] == color[1] &&
                    card_pixels[at + 2] == color[2] && card_pixels[at + 3] == full_channel)
                    return true;
            }
            return false;
        }();
        if (quadrant)
            ++painted;
        if (card_pixels[at] != expect_red || card_pixels[at + 1] != expect_green ||
            card_pixels[at + 2] != expect_blue || card_pixels[at + 3] != full_channel)
            ++differ;
    }
    std::printf(
        "installed replacement on the card: %zu differing pixels of %u, %zu painted\n",
        differ,
        edge * edge,
        painted
    );
    OA_CHECK(painted > 0);
    for (const std::size_t count : seen)
        OA_CHECK(count > 100);
    OA_CHECK(differ * 10000 <= std::size_t{edge} * edge);

    admit(false);
    gpu::bind_drawing_replacements(&lookup);
    OA_CHECK(!gpu::card_face_picture("panel", false, 0).truecolour);
    live_scene::Scene legacy;
    if (!build(legacy))
        return;
    OA_CHECK(!atlas_holds_quadrants(legacy.texture_rgba, legacy.texture_width));
    oa::present::renderer::engine_session().remove(oa::present::renderer::Path::live);
    gpu::bind_drawing_replacements(&lookup);
    OA_CHECK(!gpu::card_face_picture("panel", false, 0).truecolour);
    admit(true);
    materials::Lookup empty;
    gpu::bind_drawing_replacements(&empty);
    OA_CHECK(!gpu::card_face_picture("panel", false, 0).truecolour);
    live_scene::Scene unbound;
    if (!build(unbound))
        return;
    std::vector<uint8_t> unbound_pixels;
    if (!shown(unbound, unbound_pixels, 3))
        return;
    OA_CHECK(unbound_pixels == plain_pixels);

    // A (3,4,0) normal faces the two axis suns by 3/5 and 4/5. A matte
    // surface keeps 40 levels of ambient light and gains up to 215 more.
    constexpr std::array<uint8_t, channels> base{180, 120, 90, 255};
    constexpr std::array<uint8_t, channels> normal{188, 208, 128, 255};
    materials::Lookup pack;
    const materials::TextureAsset panel{"panel", {1, 1, base}};
    using materials::InstallStatus;
    OA_CHECK(pack.install(panel).status == InstallStatus::installed);
    materials::DeclaredSurface surface;
    surface.normal = {1, 1, normal};
    OA_CHECK(pack.install_declared("panel", surface).status == InstallStatus::installed);
    OA_CHECK(pack.install_sun("east", 255, 128, 128).status == InstallStatus::installed);
    OA_CHECK(pack.install_sun("up", 128, 255, 128).status == InstallStatus::installed);

    uint64_t revision = 3;
    const auto check_face = [&](const char* map_name, std::array<int, 3> factors) {
        gpu::bind_drawing_replacements(&pack, map_name);
        if (!build(replaced) || !shown(replaced, card_pixels, ++revision))
            return;
        // Leave the face's outline out. Allow one level for rounding to RGBA8.
        constexpr int tolerance = 1;
        constexpr uint32_t first = 17;
        constexpr uint32_t end = 47;
        std::array<int, 3> expected{};
        int worst = 0;
        for (uint32_t c = 0; c < expected.size(); ++c) {
            expected[c] = base[c] * factors[c] / 255;
            for (uint32_t y = first; y < end; ++y) {
                for (uint32_t x = first; x < end; ++x) {
                    const int sample = picture_channel(card_pixels, edge, x, y, c);
                    worst = std::max(worst, std::abs(sample - expected[c]));
                }
            }
        }
        std::printf(
            "pack face %s: expected (%d, %d, %d), largest error %d\n",
            map_name,
            expected[0],
            expected[1],
            expected[2],
            worst
        );
        OA_CHECK(worst <= tolerance);
    };
    constexpr int east = 40 + 215 * 3 / 5;
    constexpr int up = 40 + 215 * 4 / 5;
    check_face("east", {east, east, east});
    check_face("up", {up, up, up});

    // On a map without a sun, only the declared base colour multiplies the face.
    surface.base_colour = {85, 170, 51, 255};
    OA_CHECK(pack.install_declared("panel", surface).status == InstallStatus::replaced);
    check_face("tinted", {85, 170, 51});

#if SDL_VERSION_ATLEAST(3, 4, 0)
    // SDL 3.4 can draw Full's effects into a texture without a window.
    auto* card = opened_device(context);
    std::printf(
        "pack readback: %s on %s\n",
        SDL_GetGPUDeviceDriver(card),
        SDL_GetStringProperty(
            SDL_GetGPUDeviceProperties(card), SDL_PROP_GPU_DEVICE_NAME_STRING, "unknown device"
        )
    );
    pack_effect_readback(card, pack);
#endif
}

/// The samples a picture keeps. No device is opened: the fit is pure.
void sampling_fits_the_asked_level() {
    const auto same = [](Sampling got, uint32_t supersample, uint32_t multisample) {
        OA_CHECK(got.supersample == supersample);
        OA_CHECK(got.multisample == multisample);
    };
    same(fitted_sampling(640, 480, 4, true), 2, 4);
    same(fitted_sampling(1280, 960, 4, true), 1, 4);
    same(fitted_sampling(2560, 1920, 4, true), 1, 1);
    same(fitted_sampling(640, 480, 4, false), 4, 1);
    same(fitted_sampling(1280, 960, 4, false), 2, 1);
    same(fitted_sampling(2560, 1920, 4, false), 1, 1);
    same(fitted_sampling(640, 480, 1, true), 1, 1);
    same(fitted_sampling(8000, 8000, 4, false), 0, 1);
    same(fitted_sampling(0, 480, 4, true), 0, 1);
    Context context;
    OA_CHECK(!device_multisamples(context));
}

} // namespace

/// Run validation on every platform and skip real rendering only when no device is available.
int main() {
    invalid_input();
    model_origin_validation();
    root_prefix_packet_validation();
    marker_packet_validation();
    sampling_fits_the_asked_level();
    if (oa::test::check_exit_status() != 0)
        return oa::test::check_exit_status();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::printf("SKIP: live GPU video initialization: %s\n", SDL_GetError());
        return skipped;
    }
    const int result = persistent_frames();
    if (result == 0) {
        multisampled_frames();
        material_modulation();
        water_frames();
        submerged_faces();
        crossing_waterline();
        underwater_billboard_depth();
        terrain_shimmer_contrast();
        ripple_art_motion();
        coastal_foam_strength();
        card_lights();
        picture_on_card();
        card_models();
        card_model_groups();
        card_shadows();
        card_shadow_groups();
        root_prefix_models_readback();
        root_prefix_shadows_readback();
        deferred_geometry_shadow_readback();
        ground_shadow_view_readback();
        scene_marker_readback();
        placed_scene_readback();
        frame_effect_material_readback();
        parallel_ground_indices_readback();
        large_marker_scene_readback();
        strategic_marker_bands_readback();
        compact_marker_readback();
        contained_ground_readback();
        replacement_on_the_card();
        const int depth = depth_cues();
        if (depth != 0)
            return depth;
    }
    SDL_Quit();
    if (result != 0)
        return result;
    return oa::test::check_exit_status();
}
