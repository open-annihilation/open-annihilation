// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Full tier's model stage (runtime_full.hpp) on SDL's software renderer
// over a transparent render target, read back and compared pixel by pixel
// with the processor's raster of the same list, drawn through the model
// bridge as a band of the match frame draws it. Synthetic scenes: a flat
// square at rest and turned, a back-facing polygon left out, textured quads
// over fixed, animated and team textures with the running and the first
// frame, units with a depth plane whose polygons are ordered as the plane
// shows them, one a panel resting on a square drawn after it, others of
// polygons that cross and of polygons each over the next in a circle, which
// no order shows and holes cut in the later polygons do, a lit
// building's darkened and brightened rows and its flat colours through the
// shade table, a cloaked unit at half alpha over an opaque canvas, a
// building under construction with its bands and outline, units under the
// water line of the viewpoint's side and the other, a digger's clipped
// polygons, a polygon of the image key clearing what it covers of the
// picture, a strip of the key clearing a row of squares, its region found
// once, and a square parted by the key, the half apart from the key's other
// polygon drawn whole, a carried unit composed into its carrier, vehicle
// and building shadows through the shadow target and straight into the
// frame, the game's own shadows drawn with their models (New unit shadows
// off, and on for a model drawn before the list's ground pass, which the
// shadows then fall over), a projectile with its shadow sprite, a debris
// piece and a shatter
// fragment, the texture frames placed once and uploaded once and the pages
// emptied by a palette change, a frame at zoom 2 against the raster
// enlarged, and a graphics pack's model drawn with its own coordinates and
// pictures: in the picture's colours through the gamma, a cut-out, a part in
// each owner's shades, a lit building's row on both, and a building under
// construction. With --data, every unit model of the installed game at zoom 1,
// from a cached image without a depth plane and unlit, at rest and turned,
// and with one as a lit building, held to the bounds of runtime_full.hpp and
// the figures printed; and every model with a depth plane, each face in a
// colour of its own, at rest and with the pieces below its root turned and
// drawn as moving pieces, as a metal extractor's arms spin, the face shown
// at each pixel held to the processor's.
#include "oa/present/card_scene/runtime_full.hpp"
#include "oa/present/scene/model_values.hpp"
#include "world_bands.hpp"
#include "oa/present/card_scene/full_plane_orders.hpp"
#include "oa/present/card_scene/renderer_water_shading.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/platform/job_pool.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/model/model_library.hpp"
#include "oa/present/model_binding/replacements.hpp"
#include "oa/present/model/rgb_bridge.hpp"
#include "oa/present/model/unit_supersampling.hpp"
#include "oa/present/palette_tables.hpp"
#include "oa/present/surface.hpp"
#include "oa/sim/effect_particles.hpp"
#include "oa/sim/model_runtime/instance.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_assets.hpp"
#include "oa/test/game_data.hpp"
#include "oa/test/glb.hpp"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <bit>
#include <climits>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <new>
#include <set>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace {
thread_local bool watch_emission_allocations{};
thread_local bool refuse_next_emission_allocation{};
thread_local size_t emission_allocation_count{};
thread_local size_t emission_allocation_bytes{};
} // namespace

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif

/// Counts ordinary allocations while an emission case watches them.
void* operator new(size_t size) {
    if (watch_emission_allocations) {
        ++emission_allocation_count;
        emission_allocation_bytes += size;
    }
    if (refuse_next_emission_allocation) {
        refuse_next_emission_allocation = false;
        throw std::bad_alloc{};
    }
    if (void* result = std::malloc(size == 0 ? 1 : size))
        return result;
    throw std::bad_alloc{};
}

/// Counts an array allocation through the ordinary allocation watch.
void* operator new[](size_t size) {
    return ::operator new(size);
}

/// Releases an ordinary allocation.
void operator delete(void* pointer) noexcept {
    std::free(pointer);
}

/// Releases an array allocation.
void operator delete[](void* pointer) noexcept {
    std::free(pointer);
}

/// Releases a sized ordinary allocation.
void operator delete(void* pointer, size_t) noexcept {
    std::free(pointer);
}

/// Releases a sized array allocation.
void operator delete[](void* pointer, size_t) noexcept {
    std::free(pointer);
}

/// Allocates as operator new does, returning null instead of throwing.
void* operator new(size_t size, const std::nothrow_t&) noexcept {
    try {
        return ::operator new(size);
    } catch (const std::bad_alloc&) {
        return nullptr;
    }
}

/// Allocates an array as operator new[] does, returning null instead of throwing.
void* operator new[](size_t size, const std::nothrow_t&) noexcept {
    return ::operator new(size, std::nothrow);
}

/// Releases storage operator new (nothrow) gave.
void operator delete(void* pointer, const std::nothrow_t&) noexcept {
    ::operator delete(pointer);
}

/// Releases storage operator new[] (nothrow) gave.
void operator delete[](void* pointer, const std::nothrow_t&) noexcept {
    ::operator delete(pointer);
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

namespace {

namespace card = oa::present::card;
namespace full = oa::app::full;
namespace draw = oa::present::model;
namespace fx = oa::sim::effect_particles;
using oa::app::DebrisDraw;
using oa::app::ModelDraw;
using oa::app::ProjectileDraw;
using oa::app::WorldDraw;
using oa::app::WorldDrawKind;
using oa::app::WorldDrawList;
using oa::FixedVec3;
using oa::formats::objects3d::FixedVector3;
using oa::formats::objects3d::Model;
using oa::formats::objects3d::Object;
using oa::formats::objects3d::Primitive;
using oa::sim::model_runtime::Instance;
using oa::sim::model_runtime::PieceFlag;
using oa::sim::model_runtime::RotationWords;

constexpr int32_t unit = 0x10000;
constexpr uint32_t sampler_window = 0x10000;
constexpr uint8_t ink = 0x55;
constexpr uint8_t second_ink = 0x66;
constexpr uint8_t third_ink = 0x77;
constexpr uint8_t fourth_ink = 0x88;
constexpr uint8_t team_colour = 4;
constexpr uint16_t piece_visible = static_cast<uint16_t>(PieceFlag::visible);
constexpr uint16_t piece_cached = static_cast<uint16_t>(PieceFlag::cached);
/// The synthetic frame and where its unit stands.
constexpr int frame_width = 160;
constexpr int frame_height = 160;
constexpr int32_t unit_x = 80;
constexpr int32_t unit_z = 80;
/// Half the side of the square model, in world units.
constexpr int32_t half_side = 8;
/// The existing texture-strip quality transition in a crowded Full frame.
constexpr size_t body_cull_vertex_prefix = size_t{1} << 19;
constexpr size_t body_cull_index_prefix = size_t{1} << 21;
/// The textured trapezoid's half widths at its narrow and wide ends and its
/// half depth, in world units: its sides slope half a pixel a row.
constexpr int32_t trapezoid_narrow_half = 5;
constexpr int32_t trapezoid_wide_half = 16;
constexpr int32_t trapezoid_half_depth = 11;
/// The step between the points the trapezoid's texture is read at, in
/// pixels of the target.
constexpr double trapezoid_sample_step = 0.25;
/// How far the card may draw the trapezoid's texels along a row from where
/// the walk puts them, in pixels of the target: a quarter of a pixel, and
/// the rounding of the card's arithmetic.
constexpr double trapezoid_shift_allowed = 0.26;
/// How far the card may draw them across a row from the walk's, in texels.
constexpr double trapezoid_across_allowed = 0.01;
/// A heading that slopes the square's edges, and a turn with bank and pitch.
constexpr RotationWords turned_heading{0, 0x0a00, 0};
constexpr RotationWords installed_turn{0x0300, 0x3000, 0x0200};
/// The size of the installed sweep's frame, and where its model stands.
constexpr int installed_width = 400;
constexpr int installed_height = 400;
constexpr int32_t installed_x = 200;
constexpr int32_t installed_z = 260;
/// Most pixels of a sloped edge may differ on a small model: a pixel a row;
/// and the pixels an edge steeper than a row a column may differ by more
/// than a pixel.
constexpr std::size_t edge_pixels_allowed = 40;
constexpr std::size_t steep_edge_pixels_allowed = 4;
/// The first SDL release whose software renderer samples a texture drawn
/// through a triangle at the texel each pixel's centre lands on. An older
/// one takes the texel beside it over parts of a triangle, so on it a
/// textured model is held to cover what the processor covers, not to its
/// texels.
constexpr int triangle_texels_version = SDL_VERSIONNUM(3, 4, 0);
/// Bounds on each installed model alone, looser than the sweep's.
constexpr double installed_model_far_coverage_share = 0.03;
constexpr std::size_t installed_model_far_coverage_pixels = 12;
constexpr double installed_model_far_share = 0.6;
/// Bounds on the whole sweep.
constexpr double installed_sweep_far_coverage_share = 0.005;
constexpr double installed_sweep_far_share = 0.25;
/// The lit mode's colours differ by the design: the shade table's snap
/// becomes a scaled colour; its coverage is held, its colours reported.
constexpr double installed_lit_far_share = 0.95;
constexpr std::size_t least_installed_models = 100;
/// Bounds on the faces the card shows against the processor's over the
/// installed models with a depth plane (shown_faces): the share of the
/// pixels inside faces that show another, over all of them and on each
/// model, and the pixels a model may show so whatever its share.
constexpr double installed_other_face_share = 0.001;
constexpr double installed_model_other_face_share = 0.06;
constexpr std::size_t installed_model_other_face_pixels = 16;
/// The turns about the upright axis the installed models' pieces below
/// their roots take, drawn as moving pieces, as a metal extractor spins its
/// arms.
constexpr std::array<int16_t, 2> installed_piece_turns{0x1c00, 0x5400};

/// Supplies an independently identifiable result with measurable retained storage.
struct PlaneOrderResult {
    uint64_t serial{};
    std::vector<uint8_t> storage;

    /// Returns the capacity whose lifetime belongs to the result.
    /// @return bytes retained by storage
    [[nodiscard]] size_t bytes() const noexcept { return storage.capacity(); }
};

using PlaneOrderCache = full::PlaneOrderCache<PlaneOrderResult>;

/// Gives each shape a triangle whose final corner has a distinct depth.
void plane_shape(PlaneOrderCache& cache, uint64_t serial) {
    cache.shape() = {1, 3, 0, 0, 128, 8, 0, 128, 0, 8, static_cast<int64_t>(serial)};
}

/// Shares one exact shape across twenty thousand unit identities.
void test_shared_plane_order_population() {
    constexpr uint64_t population = 20000;
    constexpr uint64_t digest = 37;
    constexpr uint64_t expected = 19;
    PlaneOrderCache cache;
    for (uint64_t actor = 0; actor < population; ++actor) {
        plane_shape(cache, expected);
        const PlaneOrderResult* result = cache.find(digest);
        if (result == nullptr) {
            cache.scratch().serial = expected;
            result = &cache.publish(digest);
        }
        OA_CHECK(result->serial == expected);
    }
    OA_CHECK(cache.builds() == 1);
    OA_CHECK(cache.hits() == population - 1);
    OA_CHECK(cache.size() == 1);
    OA_CHECK(cache.bytes() <= PlaneOrderCache::byte_limit);
}

/// Retains the last full capacity of distinct shapes without a whole-cache flush.
void test_distinct_plane_order_capacity() {
    constexpr uint64_t population = 20000;
    constexpr uint64_t capacity = 4096;
    PlaneOrderCache cache;
    OA_CHECK(PlaneOrderCache::entry_limit == capacity);
    for (uint64_t serial = 0; serial < population; ++serial) {
        plane_shape(cache, serial);
        OA_CHECK(cache.find(serial) == nullptr);
        cache.scratch().serial = serial;
        OA_CHECK(cache.publish(serial).serial == serial);
        OA_CHECK(cache.size() <= capacity);
        OA_CHECK(cache.bytes() <= PlaneOrderCache::byte_limit);
    }
    OA_CHECK(cache.builds() == population);
    OA_CHECK(cache.size() == capacity);
    for (uint64_t serial = population - capacity; serial < population; ++serial) {
        plane_shape(cache, serial);
        const PlaneOrderResult* result = cache.find(serial);
        OA_CHECK(result != nullptr);
        if (result != nullptr)
            OA_CHECK(result->serial == serial);
    }
    OA_CHECK(cache.hits() == capacity);
    OA_CHECK(cache.builds() == population);
}

/// Verifies complete shape equality when different geometry has the same digest.
void test_plane_order_digest_collisions() {
    constexpr uint64_t digest = 83;
    constexpr uint64_t original = 11;
    constexpr uint64_t changed = 29;
    PlaneOrderCache cache;
    plane_shape(cache, original);
    OA_CHECK(cache.find(digest) == nullptr);
    cache.scratch().serial = original;
    std::ignore = cache.publish(digest);
    plane_shape(cache, changed);
    OA_CHECK(cache.find(digest) == nullptr);
    cache.scratch().serial = changed;
    std::ignore = cache.publish(digest);
    for (const uint64_t serial : {original, changed}) {
        plane_shape(cache, serial);
        const PlaneOrderResult* result = cache.find(digest);
        OA_CHECK(result != nullptr);
        if (result != nullptr)
            OA_CHECK(result->serial == serial);
    }
    plane_shape(cache, original);
    cache.shape().front() = 2;
    OA_CHECK(cache.find(digest) == nullptr);
    plane_shape(cache, original);
    cache.shape().push_back(0);
    OA_CHECK(cache.find(digest) == nullptr);
    OA_CHECK(cache.size() == 2);
    OA_CHECK(cache.builds() == 2);
}

/// Bounds retained result bytes and releases transient results that cannot be cached.
void test_plane_order_memory_bound() {
    constexpr uint64_t shapes = 8;
    constexpr size_t payload_bytes = PlaneOrderCache::byte_limit / 4;
    PlaneOrderCache cache;
    for (uint64_t serial = 0; serial < shapes; ++serial) {
        plane_shape(cache, serial);
        cache.scratch().serial = serial;
        cache.scratch().storage.resize(payload_bytes);
        OA_CHECK(cache.publish(serial).serial == serial);
        OA_CHECK(cache.bytes() <= PlaneOrderCache::byte_limit);
        OA_CHECK(cache.size() < 4);
    }
    plane_shape(cache, shapes - 1);
    const PlaneOrderResult* last = cache.find(shapes - 1);
    OA_CHECK(last != nullptr && last->serial == shapes - 1);
    const auto kept_bytes = cache.bytes();
    const auto kept_entries = cache.size();
    constexpr uint64_t oversized = 97;
    plane_shape(cache, oversized);
    cache.scratch().serial = oversized;
    cache.scratch().storage.resize(PlaneOrderCache::byte_limit + 1);
    OA_CHECK(cache.publish(oversized).serial == oversized);
    OA_CHECK(cache.find(oversized) == nullptr);
    OA_CHECK(cache.bytes() == kept_bytes);
    OA_CHECK(cache.size() == kept_entries);
    cache.trim_scratch();
    OA_CHECK(cache.shape().capacity() == 0);
    OA_CHECK(cache.scratch().bytes() == 0);
    cache.clear();
    OA_CHECK(cache.size() == 0);
    OA_CHECK(cache.bytes() == 0);
    plane_shape(cache, shapes - 1);
    OA_CHECK(cache.find(shapes - 1) == nullptr);
}

/// A gray palette: entry i is (i, i, i).
oa::Palette gray_palette() {
    oa::Palette palette{};
    for (int i = 0; i < OA_PALETTE_COLORS; ++i)
        palette.entries[i] = {
            static_cast<uint8_t>(i), static_cast<uint8_t>(i), static_cast<uint8_t>(i), 0
        };
    return palette;
}

/// The palette as the band draw takes it: four bytes a colour.
oa::PaletteBytes palette_bytes(const oa::Palette& palette) {
    oa::PaletteBytes bytes{};
    for (std::size_t i = 0; i < OA_PALETTE_COLORS; ++i) {
        bytes[i * 4] = palette.entries[i].r;
        bytes[i * 4 + 1] = palette.entries[i].g;
        bytes[i * 4 + 2] = palette.entries[i].b;
        bytes[i * 4 + 3] = 0;
    }
    return bytes;
}

/// The palette entry nearest a colour, as the model bridge maps a frame
/// colour: the first entry at the least squared distance.
uint8_t nearest_entry(const oa::Palette& palette, const std::array<uint8_t, 3>& colour) {
    uint8_t nearest = 0;
    int64_t least = INT64_MAX;
    for (std::size_t i = 0; i < OA_PALETTE_COLORS; ++i) {
        const auto& entry = palette.entries[i];
        const int64_t dr = int64_t{entry.r} - colour[0];
        const int64_t dg = int64_t{entry.g} - colour[1];
        const int64_t db = int64_t{entry.b} - colour[2];
        const int64_t distance = dr * dr + dg * dg + db * db;
        if (distance < least) {
            least = distance;
            nearest = static_cast<uint8_t>(i);
        }
    }
    return nearest;
}

/// A colour no entry of a palette has after the gamma, for the processor's
/// undrawn pixels, whose nearest entry a shadow darkens to another entry,
/// so that a shadow over it shows: a shadow over a colour that darkens to
/// itself changes no index, and the bridge writes nothing back.
std::array<uint8_t, 3>
key_colour(const oa::Palette& palette, float gamma, const draw::ModelDisplay& display) {
    std::set<uint32_t> used;
    for (const auto& entry : palette.entries)
        used.insert(
            (uint32_t{oa::present::gamma_channel(entry.r, gamma)} << 16) |
            (uint32_t{oa::present::gamma_channel(entry.g, gamma)} << 8) |
            oa::present::gamma_channel(entry.b, gamma)
        );
    for (uint32_t candidate = 0xc1c2c3U;; candidate += 0x30507U) {
        if (used.count(candidate & 0xffffffU) != 0)
            continue;
        const std::array<uint8_t, 3> colour{
            static_cast<uint8_t>(candidate >> 16),
            static_cast<uint8_t>(candidate >> 8),
            static_cast<uint8_t>(candidate)
        };
        const uint8_t index = nearest_entry(palette, colour);
        if (display.alpha.size() > index && display.alpha[index] != index)
            return colour;
    }
}

// ---------------------------------------------------------------------------
// Models

/// A primitive of corners in order, coloured or textured.
Primitive primitive(std::vector<uint16_t> corners, uint8_t colour, const char* texture) {
    Primitive result;
    result.vertex_indices = std::move(corners);
    if (texture != nullptr) {
        result.texture_name = texture;
        result.is_colored = 0;
    } else {
        result.color_index = colour;
        result.is_colored = 1;
    }
    return result;
}

/// A square of half_side on each side at a height, wound to face the
/// camera, or the other way.
Object square_object(int32_t height, uint8_t colour, const char* texture, bool facing = true) {
    Object object;
    const int32_t h = half_side * unit;
    const int32_t y = height * unit;
    object.vertices = {{-h, y, -h}, {h, y, -h}, {h, y, h}, {-h, y, h}};
    object.primitives.push_back(
        facing ? primitive({0, 3, 2, 1}, colour, texture) : primitive({0, 1, 2, 3}, colour, texture)
    );
    return object;
}

/// Supplies closed coloured pieces whose low hull has fewer faces than the source.
std::shared_ptr<Model> body_lod_model() {
    auto model = std::make_shared<Model>();
    const auto box = [](int32_t half, int32_t height, uint8_t colour) {
        Object object;
        const int32_t h = half * unit;
        const int32_t y = height * unit;
        object.vertices = {
            {-h, 0, -h},
            {h, 0, -h},
            {h, 0, h},
            {-h, 0, h},
            {-h, y, -h},
            {h, y, -h},
            {h, y, h},
            {-h, y, h}
        };
        constexpr std::array<std::array<uint16_t, 4>, 6> faces{
            {{0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}}
        };
        for (const auto& corners : faces)
            object.primitives.push_back(
                primitive(std::vector<uint16_t>(corners.begin(), corners.end()), colour, nullptr)
            );
        return object;
    };
    model->objects.push_back(box(4, 8, ink));
    model->objects.push_back(box(3, 10, second_ink));
    model->objects.front().first_child = 1;
    model->objects.back().parent = 0;
    model->objects.back().offset_from_parent.x = 8 * unit;
    return model;
}

/// One square at height 0.
std::shared_ptr<Model> square_model(uint8_t colour = ink, bool facing = true) {
    auto model = std::make_shared<Model>();
    model->objects.push_back(square_object(0, colour, nullptr, facing));
    return model;
}

/// Two squares in one piece, the higher one listed first and smaller, so
/// that a depth plane shows it over the lower.
std::shared_ptr<Model> stacked_model() {
    auto model = std::make_shared<Model>();
    Object object = square_object(0, ink, nullptr);
    const int32_t h = 4 * unit;
    const int32_t y = 12 * unit;
    object.vertices.insert(object.vertices.end(), {{-h, y, -h}, {h, y, -h}, {h, y, h}, {-h, y, h}});
    object.primitives.insert(
        object.primitives.begin(), primitive({4, 7, 6, 5}, second_ink, nullptr)
    );
    model->objects.push_back(object);
    return model;
}

/// A square four units up, and a child piece over it: a panel rising from
/// the square's height inside its edge to eight units higher well past it,
/// so gently that where the two overlap the panel's depth is still the
/// square's. The panel's piece is drawn first and the square's last.
std::shared_ptr<Model> resting_model() {
    auto model = std::make_shared<Model>();
    model->objects.push_back(square_object(4, ink, nullptr));
    Object panel;
    const int32_t w = 4 * unit;
    const int32_t foot = 4 * unit;
    const int32_t tip = 44 * unit;
    const int32_t low = 4 * unit;
    const int32_t high = 12 * unit;
    panel.vertices = {{-w, low, foot}, {w, low, foot}, {w, high, tip}, {-w, high, tip}};
    panel.primitives.push_back(primitive({0, 3, 2, 1}, second_ink, nullptr));
    panel.parent = 0;
    model->objects[0].first_child = 1;
    model->objects.push_back(panel);
    return model;
}

/// A square eight units up and a smaller one at the ground, which the
/// digger clip takes away with everything at or below the ground.
std::shared_ptr<Model> digger_model() {
    auto model = std::make_shared<Model>();
    Object object = square_object(8, second_ink, nullptr);
    const int32_t h = 4 * unit;
    object.vertices.insert(object.vertices.end(), {{-h, 0, -h}, {h, 0, -h}, {h, 0, h}, {-h, 0, h}});
    object.primitives.push_back(primitive({4, 7, 6, 5}, ink, nullptr));
    model->objects.push_back(object);
    return model;
}

/// A square at the ground, a polygon of the image key four units up over
/// its northern half and a smaller square eight units up over its middle,
/// in that order: the key's polygon clears the square at the ground under
/// it, and the higher square shows over the key's.
std::shared_ptr<Model> cleared_model() {
    auto model = std::make_shared<Model>();
    Object object = square_object(0, ink, nullptr);
    const int32_t h = half_side * unit;
    const int32_t key_height = 4 * unit;
    const int32_t d = 4 * unit;
    const int32_t deck_height = 8 * unit;
    object.vertices.insert(
        object.vertices.end(),
        {{-h, key_height, -h},
         {h, key_height, -h},
         {h, key_height, 0},
         {-h, key_height, 0},
         {-d, deck_height, -d},
         {d, deck_height, -d},
         {d, deck_height, d},
         {-d, deck_height, d}}
    );
    object.primitives.push_back(primitive({4, 7, 6, 5}, draw::image_key, nullptr));
    object.primitives.push_back(primitive({8, 11, 10, 9}, second_ink, nullptr));
    model->objects.push_back(object);
    return model;
}

/// A base square with a child barrel two units up, which a heading turns.
std::shared_ptr<Model> turret_model() {
    auto model = square_model();
    Object barrel;
    const int32_t w = 2 * unit;
    const int32_t y = 2 * unit;
    const int32_t near = 2 * unit;
    const int32_t far = 14 * unit;
    barrel.vertices = {{-w, y, near}, {w, y, near}, {w, y, far}, {-w, y, far}};
    barrel.primitives.push_back(primitive({0, 3, 2, 1}, second_ink, nullptr));
    barrel.parent = 0;
    model->objects[0].first_child = 1;
    model->objects.push_back(barrel);
    return model;
}

/// Adds a quad to an object, wound to face the camera, its corners at the
/// low and the high x and z each at a height of its own.
///
/// @param[in,out] object the object
/// @param x0 the low x, in world units
/// @param x1 the high x
/// @param z0 the low z
/// @param z1 the high z
/// @param heights the corners' heights: at (x0, z0), (x1, z0), (x1, z1) and (x0, z1)
/// @param colour its colour
void add_sloped_quad(
    Object& object,
    int32_t x0,
    int32_t x1,
    int32_t z0,
    int32_t z1,
    const std::array<int32_t, 4>& heights,
    uint8_t colour
) {
    const auto first = static_cast<uint16_t>(object.vertices.size());
    object.vertices.insert(
        object.vertices.end(),
        {{x0 * unit, heights[0] * unit, z0 * unit},
         {x1 * unit, heights[1] * unit, z0 * unit},
         {x1 * unit, heights[2] * unit, z1 * unit},
         {x0 * unit, heights[3] * unit, z1 * unit}}
    );
    object.primitives.push_back(primitive(
        {first,
         static_cast<uint16_t>(first + 3),
         static_cast<uint16_t>(first + 2),
         static_cast<uint16_t>(first + 1)},
        colour,
        nullptr
    ));
}

/// A square four units up and a panel through it, rising from the ground
/// at one end to eight units up at the other, so that the panel lies under
/// the square on one side of the line they cross along and over it on the
/// other: no order of the two shows both.
std::shared_ptr<Model> crossed_model() {
    auto model = std::make_shared<Model>();
    Object object = square_object(4, ink, nullptr);
    add_sloped_quad(object, -4, 4, -12, 12, {0, 0, 8, 8}, second_ink);
    model->objects.push_back(object);
    return model;
}

/// Four sloping bands round a square, each over the next where they meet:
/// one along the low z rising with x, over the one along the high x, which
/// rises with z, over the one along the high z, which falls with x, over the
/// one along the low x, which falls with z, over the first: no order of the
/// four shows them.
std::shared_ptr<Model> circled_model() {
    auto model = std::make_shared<Model>();
    constexpr int32_t low = 2;
    constexpr int32_t high = 14;
    Object object;
    add_sloped_quad(object, -12, 12, -12, -4, {low, high, high, low}, ink);
    add_sloped_quad(object, 4, 12, -12, 12, {low, low, high, high}, second_ink);
    add_sloped_quad(object, -12, 12, 4, 12, {high, low, low, high}, third_ink);
    add_sloped_quad(object, -12, -4, -12, 12, {high, high, low, low}, fourth_ink);
    model->objects.push_back(object);
    return model;
}

/// Three squares side by side at the ground and a strip of the image key
/// four units up over their northern halves: the strip clears the three, its
/// region found once for all of them.
std::shared_ptr<Model> cleared_row_model() {
    auto model = std::make_shared<Model>();
    Object object;
    constexpr std::array<int32_t, 4> ground{0, 0, 0, 0};
    constexpr std::array<int32_t, 4> key_height{4, 4, 4, 4};
    add_sloped_quad(object, -12, -4, -4, 4, ground, ink);
    add_sloped_quad(object, -4, 4, -4, 4, ground, second_ink);
    add_sloped_quad(object, 4, 12, -4, 4, ground, third_ink);
    add_sloped_quad(object, -12, 12, -4, 0, key_height, draw::image_key);
    model->objects.push_back(object);
    return model;
}

/// A square at the ground and, four units up, a strip of the image key down
/// its middle, taller than it, and a smaller square of the key over one of
/// its halves, whose corners start on its northern edge: the strip parts the
/// square in two halves, the half apart from the smaller square is kept
/// whole, and the other half keeps the four parts round it.
std::shared_ptr<Model> parted_cleared_model() {
    auto model = std::make_shared<Model>();
    Object object;
    constexpr std::array<int32_t, 4> key_height{4, 4, 4, 4};
    add_sloped_quad(object, -8, 8, -8, 8, {0, 0, 0, 0}, ink);
    add_sloped_quad(object, -1, 1, -12, 12, key_height, draw::image_key);
    add_sloped_quad(object, 3, 7, 3, 7, key_height, draw::image_key);
    // The same corners, the first on the northern edge.
    auto& corners = object.primitives.back().vertex_indices;
    std::rotate(corners.begin(), corners.begin() + 3, corners.end());
    model->objects.push_back(object);
    return model;
}

/// Textures of the library: a fixed one, an animated one and a team one,
/// each texel a function of its place and frame.
struct TextureFixture {
    std::vector<std::unique_ptr<oa::formats::gaf::Sequence>> sequences;
    std::vector<std::unique_ptr<std::vector<uint8_t>>> texels;
    draw::TextureLibrary library;
    /// Texels kept at or under 127, so that the bright page's doubling
    /// clamps none of them.
    bool dark{};

    void add(const std::string& name, int frames, uint16_t width, uint16_t height, bool team) {
        auto sequence = std::make_unique<oa::formats::gaf::Sequence>();
        sequence->name = name;
        draw::TextureSequence entry;
        for (int i = 0; i < frames; ++i) {
            oa::formats::gaf::Frame frame;
            frame.width = width;
            frame.height = height;
            frame.duration = 1;
            sequence->frames.push_back(frame);
            auto pixels = std::make_unique<std::vector<uint8_t>>(
                sampler_window + static_cast<std::size_t>(width) * height, 0
            );
            for (int y = 0; y < height; ++y)
                for (int x = 0; x < width; ++x)
                    (*pixels)[static_cast<std::size_t>(y * width + x)] =
                        dark ? static_cast<uint8_t>((8 * x + 2 * y + 20 * i + 8) & 0x7f)
                             : static_cast<uint8_t>((16 * x + 4 * y + 40 * i + 32) & 0xff);
            oa::Sprite sprite{};
            sprite.width = width;
            sprite.height = height;
            sprite.data = pixels->data();
            entry.frames.push_back(sprite);
            texels.push_back(std::move(pixels));
        }
        entry.sequence = sequence.get();
        entry.team_archive = team;
        library.sequences.emplace(name, std::move(entry));
        sequences.push_back(std::move(sequence));
    }

    explicit TextureFixture(bool dark_texels = false) : dark(dark_texels) {
        add("plain", 1, 16, 16, false);
        add("blink", 3, 16, 16, false);
        add("logo", 10, 8, 8, true);
    }
};

/// Three textured squares side by side, over the fixed, the animated and
/// the team texture.
std::shared_ptr<Model> textured_model() {
    auto model = std::make_shared<Model>();
    Object object;
    const int32_t h = half_side * unit;
    const char* names[3] = {"plain", "blink", "logo"};
    for (int i = 0; i < 3; ++i) {
        const int32_t left = (i * 20 - 30) * unit;
        const auto first = static_cast<uint16_t>(object.vertices.size());
        object.vertices.insert(
            object.vertices.end(),
            {{left, 0, -h}, {left + 2 * h, 0, -h}, {left + 2 * h, 0, h}, {left, 0, h}}
        );
        object.primitives.push_back(primitive(
            {first,
             static_cast<uint16_t>(first + 3),
             static_cast<uint16_t>(first + 2),
             static_cast<uint16_t>(first + 1)},
            0,
            names[i]
        ));
    }
    model->objects.push_back(object);
    return model;
}

/// A textured quad facing the camera whose ends lie along rows, one end
/// narrower than the other, over the fixed texture.
std::shared_ptr<Model> trapezoid_model() {
    auto model = std::make_shared<Model>();
    Object object;
    const int32_t narrow = trapezoid_narrow_half * unit;
    const int32_t wide = trapezoid_wide_half * unit;
    const int32_t depth = trapezoid_half_depth * unit;
    object.vertices = {
        {-narrow, 0, -depth}, {narrow, 0, -depth}, {wide, 0, depth}, {-wide, 0, depth}
    };
    object.primitives.push_back(primitive({0, 3, 2, 1}, 0, "plain"));
    model->objects.push_back(object);
    return model;
}

/// The textured squares with a steep ramp beside them, rising 51 units
/// toward -x of the loaded orientation, so that its face turns away from the
/// light and its shade row is a dark one, where the squares' is a bright
/// one.
std::shared_ptr<Model> lit_model() {
    auto model = textured_model();
    Object& object = model->objects[0];
    const int32_t h = half_side * unit;
    const int32_t top = 51 * unit;
    const int32_t left = 36 * unit;
    const auto first = static_cast<uint16_t>(object.vertices.size());
    object.vertices.insert(
        object.vertices.end(),
        {{left, 0, h}, {left + 2 * h, top, h}, {left + 2 * h, top, -h}, {left, 0, -h}}
    );
    object.primitives.push_back(primitive(
        {first,
         static_cast<uint16_t>(first + 1),
         static_cast<uint16_t>(first + 2),
         static_cast<uint16_t>(first + 3)},
        0,
        "plain"
    ));
    return model;
}

// ---------------------------------------------------------------------------
// The canvas: SDL's software renderer over a surface, with a transparent
// render target the card's frame is drawn into.

/// A picture read back from the card's target: RGBA, alpha 0 where nothing
/// was drawn.
struct CardPicture {
    uint32_t width{};
    uint32_t height{};
    std::vector<uint8_t> rgba;

    [[nodiscard]] const uint8_t* at(uint32_t x, uint32_t y) const {
        return rgba.data() + (std::size_t{y} * width + x) * 4U;
    }
};

/// The processor's picture: RGB24, the key colour where nothing was drawn.
struct ProcessorPicture {
    uint32_t width{};
    uint32_t height{};
    std::vector<uint8_t> rgb;

    [[nodiscard]] const uint8_t* at(uint32_t x, uint32_t y) const {
        return rgb.data() + (std::size_t{y} * width + x) * 3U;
    }
};

struct Canvas {
    SDL_Surface* surface{};
    SDL_Renderer* renderer{};
    SDL_Texture* target{};
    int width{};
    int height{};

    Canvas(int canvas_width, int canvas_height) : width(canvas_width), height(canvas_height) {
        surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_XRGB8888);
        renderer = surface != nullptr ? SDL_CreateSoftwareRenderer(surface) : nullptr;
        OA_CHECK(renderer != nullptr);
        target = SDL_CreateTexture(
            renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, width, height
        );
        OA_CHECK(target != nullptr);
    }

    Canvas(const Canvas&) = delete;
    Canvas& operator=(const Canvas&) = delete;

    ~Canvas() {
        SDL_DestroyTexture(target);
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
    }

    /// Clears the target to a colour, transparent by default.
    void clear(uint8_t r = 0, uint8_t g = 0, uint8_t b = 0, uint8_t a = 0) const {
        OA_CHECK(SDL_SetRenderTarget(renderer, target));
        OA_CHECK(SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE));
        OA_CHECK(SDL_SetRenderDrawColor(renderer, r, g, b, a));
        OA_CHECK(SDL_RenderClear(renderer));
        OA_CHECK(SDL_SetRenderTarget(renderer, nullptr));
    }

    /// Reads the target back.
    [[nodiscard]] CardPicture read() const {
        CardPicture picture;
        OA_CHECK(SDL_SetRenderTarget(renderer, target));
        SDL_Surface* read_back = SDL_RenderReadPixels(renderer, nullptr);
        OA_CHECK(SDL_SetRenderTarget(renderer, nullptr));
        OA_CHECK(read_back != nullptr);
        if (read_back == nullptr)
            return picture;
        SDL_Surface* rgba = SDL_ConvertSurface(read_back, SDL_PIXELFORMAT_RGBA32);
        OA_CHECK(rgba != nullptr);
        if (rgba != nullptr) {
            picture.width = static_cast<uint32_t>(rgba->w);
            picture.height = static_cast<uint32_t>(rgba->h);
            picture.rgba.resize(std::size_t{picture.width} * picture.height * 4U);
            for (uint32_t y = 0; y < picture.height; ++y)
                std::memcpy(
                    picture.rgba.data() + std::size_t{y} * picture.width * 4U,
                    static_cast<const uint8_t*>(rgba->pixels) +
                        std::size_t{y} * static_cast<std::size_t>(rgba->pitch),
                    std::size_t{picture.width} * 4U
                );
            SDL_DestroySurface(rgba);
        }
        SDL_DestroySurface(read_back);
        return picture;
    }
};

// ---------------------------------------------------------------------------
// The scene: a World, a model library and display, the planner's list, the
// processor's bridge and the card's stage.

/// One unit of the scene, with its instance and draw state.
struct SceneUnit {
    std::shared_ptr<const Model> model;
    Instance instance;
    draw::ModelState state;
    oa::Unit* unit{};
    uint16_t slot{};
};

struct Scene {
    oa::World* world = oa::world_create();
    oa::Palette palette;
    float gamma{1.0F};
    oa::PaletteBytes bytes{};
    std::array<uint8_t, 3> key{};
    draw::ModelLibrary library;
    draw::ModelDisplay display;
    draw::ModelRenderer renderer;
    draw::RgbBridge bridge;
    std::vector<draw::BridgeBand> bands;
    draw::SupersampleScratch supersample;
    std::vector<FixedVector3> debris_points;
    /// The frame's draws, whose meshes inputs() describes afresh.
    mutable WorldDrawList list;
    std::deque<SceneUnit> units;
    int width{frame_width};
    int height{frame_height};
    int32_t ground{};
    std::vector<uint8_t> shadow_pixels;
    oa::Sprite shadow_sprite{};
    oa::formats::gaf::RenderedFrame shadow_frame;
    uint32_t tick{};
    float water_shimmer{};
    std::vector<float>* vertex_heights{}; ///< where the stage keeps its vertices' heights
    uint32_t build_pulse_lag{};
    /// New unit shadows; false casts each model's shadow as the game does.
    bool new_unit_shadows{true};
    bool share_solid_materials{};
    /// Every unit is drawn as two pictures over one depth plane, every fifth
    /// letting half of what is under it through.
    bool layered{};
    std::vector<uint8_t> colour_sets; ///< MeshDraw::colour_set by mesh; empty for all 0

    explicit Scene(
        oa::Palette scene_palette = gray_palette(),
        draw::TextureLibrary textures = {},
        float scene_gamma = 1.0F
    )
        : palette(scene_palette), gamma(scene_gamma) {
        const oa::WorldCapacity capacity{16, 4, 0};
        oa::world_alloc_tables(world, &capacity);
        library.textures = std::move(textures);
        bytes = palette_bytes(palette);
        draw::build_model_display(display, palette);
        key = key_colour(palette, gamma, display);
        oa::present::bind_display(&display.context);
        renderer.world = world;
        renderer.origin_x = 0;
        renderer.origin_y = 0;
        renderer.user = this;
        renderer.ground_height = [](void* user, const FixedVec3&) {
            return static_cast<Scene*>(user)->ground;
        };
        renderer.model_of = [](void* user, const oa::Unit& record) {
            return static_cast<Scene*>(user)->model_of(record);
        };
        draw::init_composite_buffer(renderer);
        renderer.team_colors[0] = team_colour;
        // The projectiles' shadow sprite: a 4x4 square of colour 0 about
        // its centre.
        shadow_pixels.assign(16, 0);
        shadow_sprite.width = 4;
        shadow_sprite.height = 4;
        shadow_sprite.origin_x = 2;
        shadow_sprite.origin_y = 2;
        shadow_sprite.key = 0xff;
        shadow_sprite.data = shadow_pixels.data();
        shadow_frame.width = 4;
        shadow_frame.height = 4;
        shadow_frame.origin_x = 2;
        shadow_frame.origin_y = 2;
        shadow_frame.transparency_index = 0xff;
        shadow_frame.pixels.assign(16, 0);
        shadow_frame.coverage.assign(16, 1);
    }

    ~Scene() {
        oa::present::bind_display(nullptr);
        oa::world_destroy(world);
    }

    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    /// Adds a unit of a model in a slot, standing at a map point.
    SceneUnit& add_unit(std::shared_ptr<const Model> model, uint16_t slot, int32_t x, int32_t z) {
        units.push_back({model, oa::sim::model_runtime::make_instance(model), {}, nullptr, slot});
        SceneUnit& added = units.back();
        added.unit = &world->units[slot];
        *added.unit = {};
        added.unit->def = oa::oa_ref_from_index(1);
        added.unit->type_index = 1;
        added.unit->id = slot;
        added.unit->position = {x * unit, 0, z * unit};
        added.instance.rebuild_transforms();
        return added;
    }

    /// The model of a unit record, for the carried units.
    draw::ModelRef model_of(const oa::Unit& record) {
        for (SceneUnit& candidate : units)
            if (candidate.unit == &record)
                return ref(candidate);
        return {};
    }

    draw::ModelRef ref(SceneUnit& scene_unit) {
        return {
            &scene_unit.instance,
            &draw::prepare_model(library, scene_unit.model),
            &scene_unit.state,
            scene_unit.unit,
            oa::world_unit_def_of(world, scene_unit.unit)
        };
    }

    /// Starts a frame: the list emptied and the bridge laid over the
    /// processor's picture, as render_match_surface does before planning.
    void begin_frame(ProcessorPicture& picture, uint16_t graphics_flags) {
        oa::app::clear_world_draws(list);
        picture.width = static_cast<uint32_t>(width);
        picture.height = static_cast<uint32_t>(height);
        picture.rgb.resize(std::size_t{picture.width} * picture.height * 3U);
        for (std::size_t i = 0; i < picture.rgb.size(); i += 3) {
            picture.rgb[i] = key[0];
            picture.rgb[i + 1] = key[1];
            picture.rgb[i + 2] = key[2];
        }
        world->game.graphics_flags = graphics_flags;
        renderer.graphics_flags = graphics_flags;
        renderer.tick = tick;
        renderer.build_pulse_lag = build_pulse_lag;
        renderer.camera_x = 0;
        renderer.camera_y = 0;
        draw::bridge_begin(
            bridge,
            {picture.rgb.data(), width, height, width * 3},
            {0, 0, width - 1, height - 1},
            1.0F,
            display.palette
        );
    }

    /// Plans a unit for the frame, as the planner does, and adds its draw.
    void plan_unit(SceneUnit& scene_unit, bool idle = false) {
        ModelDraw drawn;
        drawn.model = ref(scene_unit);
        draw::plan_unit_supersampled(
            renderer,
            bridge,
            drawn.model,
            {0, 0, width - 1, height - 1},
            idle,
            draw::UnitSupersampling::off,
            drawn.plan
        );
        list.models.push_back(std::move(drawn));
        oa::app::add_world_draw(list, WorldDrawKind::model, list.models.size() - 1);
    }

    /// Draws the list as one band of the frame, as the match draws it, and
    /// applies the gamma, so that the picture compares with the card's.
    void raster_processor(ProcessorPicture& picture) {
        oa::app::add_world_draw(list, WorldDrawKind::commit_always, 0);
        draw::bridge_split(bridge, 1, bands);
        list.view.width = width;
        list.view.height = height;
        list.view.clip = {0, 0, width, height};
        oa::app::BandInputs frame_draw{};
        frame_draw.rgb = picture.rgb.data();
        frame_draw.palette = &bytes;
        frame_draw.bridge = &bridge;
        frame_draw.display = &display;
        frame_draw.projectile_shadow = &shadow_sprite;
        frame_draw.debris_view = {0, 0, width - 1, height - 1};
        oa::app::draw_world_band(
            list, frame_draw, bands.front(), renderer, supersample, debris_points
        );
        draw::bridge_join_band(bridge, bands.front());
        if (gamma != 1.0F)
            for (std::size_t i = 0; i + 2 < picture.rgb.size(); i += 3) {
                uint8_t* pixel = picture.rgb.data() + i;
                if (pixel[0] == key[0] && pixel[1] == key[1] && pixel[2] == key[2])
                    continue;
                for (std::size_t channel = 0; channel < 3; ++channel)
                    pixel[channel] = oa::present::gamma_channel(pixel[channel], gamma);
            }
    }

    /// Draws a unit's cached image two samples to a pixel, as the processor
    /// draws a unit finer, from its vertices snapped to the whole pixels the
    /// card places them on, and reads it at the odd samples: the processor's
    /// raster of the unit's polygons sampled at the pixel centres, where the
    /// card samples.
    void raster_processor_centred(SceneUnit& scene_unit, ProcessorPicture& picture) {
        picture.width = static_cast<uint32_t>(width);
        picture.height = static_cast<uint32_t>(height);
        picture.rgb.assign(std::size_t{picture.width} * picture.height * 3U, 0);
        for (std::size_t i = 0; i < picture.rgb.size(); i += 3) {
            picture.rgb[i] = key[0];
            picture.rgb[i + 1] = key[1];
            picture.rgb[i + 2] = key[2];
        }
        draw::ModelRenderer finer;
        draw::copy_renderer_settings(renderer, finer);
        finer.samples = 2;
        // The card floors x, floors the height to its even whole and takes
        // the whole of -z, so that the finer draw's half pixels land on the
        // card's whole ones.
        Instance snapped = scene_unit.instance;
        for (auto& piece : snapped.pieces())
            for (FixedVector3& v : piece.transformed_vertices) {
                v.x = static_cast<int32_t>(static_cast<uint32_t>(v.x >> 16) << 16);
                v.y = static_cast<int32_t>(static_cast<uint32_t>(v.y >> 17) << 17);
                const int32_t negated = static_cast<int32_t>(0U - static_cast<uint32_t>(v.z));
                const int32_t floored =
                    static_cast<int32_t>(static_cast<uint32_t>(negated >> 16) << 16);
                v.z = static_cast<int32_t>(0U - static_cast<uint32_t>(floored));
            }
        draw::ModelState state;
        const draw::ModelRef ref{
            &snapped,
            &draw::prepare_model(library, scene_unit.model),
            &state,
            scene_unit.unit,
            oa::world_unit_def_of(world, scene_unit.unit)
        };
        OA_CHECK(draw::prepare_model_image(finer, ref, false, draw::pass_cached_pieces));
        const oa::Sprite& image = state.image.sprite;
        if (image.data == nullptr)
            return;
        const oa::Unit& record = *scene_unit.unit;
        const int32_t image_x = record.position.x >> 16;
        const int32_t unit_y = (record.position.z >> 16) - ((record.position.y >> 16) >> 1);
        const auto* indices = static_cast<const uint8_t*>(image.data);
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = 0; x < width; ++x) {
                const int32_t sample_x = 2 * (x - image_x) + image.origin_x + 1;
                const int32_t sample_y = 2 * (y - unit_y) + image.origin_y + 1;
                if (sample_x < 0 || sample_y < 0 || sample_x >= image.width ||
                    sample_y >= image.height)
                    continue;
                const uint8_t index =
                    indices[static_cast<std::size_t>(sample_y) * image.width + sample_x];
                if (index == draw::image_key)
                    continue;
                uint8_t* pixel =
                    picture.rgb.data() + (std::size_t{static_cast<uint32_t>(y)} * picture.width +
                                          static_cast<uint32_t>(x)) *
                                             3U;
                const oa::PaletteEntry& entry = palette.entries[index];
                pixel[0] = oa::present::gamma_channel(entry.r, gamma);
                pixel[1] = oa::present::gamma_channel(entry.g, gamma);
                pixel[2] = oa::present::gamma_channel(entry.b, gamma);
            }
    }

    /// What the stage reads of the frame.
    [[nodiscard]] full::ModelFrameInputs inputs(bool with_shadow_sprite = true) const {
        full::ModelFrameInputs in;
        oa::app::describe_meshes(list, renderer);
        for (std::size_t at = 0; at < std::min(colour_sets.size(), list.meshes.size()); ++at)
            list.meshes[at].colour_set = colour_sets[at];
        for (std::size_t at = 0; layered && at < list.meshes.size(); ++at) {
            auto& drawn = list.meshes[at];
            drawn.layered = true;
            drawn.image = {};
            drawn.build.reset();
            drawn.translucent = at % 5 == 0;
        }
        in.draws = &list;
        in.policy = renderer.policy;
        in.water_shimmer = water_shimmer;
        in.water_sea_level = world->game.sea_level;
        in.vertex_heights = vertex_heights;
        in.water_seconds = tick / 30.0;
        in.moving_pieces_once_built = renderer.moving_pieces_once_built;
        list.projectile_shadow = with_shadow_sprite ? &shadow_frame : nullptr;
        in.new_unit_shadows = new_unit_shadows;
        in.share_solid_materials = share_solid_materials;
        return in;
    }
};

/// Gives a stage the scene's colours, as the battle's stage does each frame.
///
/// @param[in,out] stage the stage
/// @param scene the scene
/// @param gamma the display gamma
void set_colours(full::ModelStage& stage, const Scene& scene, float gamma) {
    oa::PaletteBytes bytes{};
    for (std::size_t index = 0; index < OA_PALETTE_COLORS; ++index) {
        const oa::PaletteEntry& entry = scene.palette.entries[index];
        bytes[index * 4] = entry.r;
        bytes[index * 4 + 1] = entry.g;
        bytes[index * 4 + 2] = entry.b;
        bytes[index * 4 + 3] = entry.flags;
    }
    oa::present::ColourTables colours;
    colours.palette = bytes;
    colours.shade = scene.display.shade;
    stage.set_colours(0, colours, gamma);
}

/// The card's side of a scene: an executor on a canvas and the stage.
struct Card {
    Canvas canvas;
    card::Executor executor;
    full::ModelStage stage;
    card::CardFrame frame;
    int32_t camera_x{}; ///< where raster's view lies on the map, in pixels
    int32_t camera_y{};
    /// Called after raster emits each draw of the list, with the draw and the
    /// stage's counts before it; empty for none.
    std::function<void(const WorldDraw&, const full::ModelStageCounts&)> drawn{};

    Card(const Scene& scene, float zoom = 1.0F, uint32_t texture_limit = 0)
        : canvas(
              static_cast<int>(std::ceil(static_cast<float>(scene.width) * zoom)),
              static_cast<int>(std::ceil(static_cast<float>(scene.height) * zoom))
          ) {
        OA_CHECK(executor.open(canvas.renderer, texture_limit));
        set_colours(stage, scene, scene.gamma);
    }

    ~Card() { stage.close(executor); }

    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;

    /// Builds the frame of models from the scene's list, runs it and reads
    /// the target back.
    [[nodiscard]] CardPicture raster(
        const Scene& scene,
        float zoom = 1.0F,
        bool with_shadow_sprite = true,
        size_t initial_vertices = 0,
        size_t initial_indices = 0,
        bool prepare_images = false,
        oa::platform::job_pool::Pool* pool = nullptr
    ) {
        full::SceneView view;
        view.zoom = zoom;
        view.camera_x = camera_x;
        view.camera_y = camera_y;
        view.width = canvas.width;
        view.height = canvas.height;
        canvas.clear();
        frame.reset();
        frame.vertices.resize(initial_vertices);
        frame.indices.resize(initial_indices);
        const auto inputs = scene.inputs(with_shadow_sprite);
        set_colours(stage, scene, scene.gamma);
        if (prepare_images)
            stage.prepare_body_images(inputs, view, executor);
        if (pool != nullptr) {
            stage.prepare_draws(inputs, view, executor, pool);
            stage.emit_ahead(inputs, view, executor, pool);
        }
        // The draws before the list's ground pass, the shadows, then the
        // rest, as the Full tier emits them.
        const std::span<const WorldDraw> draws(scene.list.draws);
        const std::size_t ground_pass = std::min(scene.list.ground_pass_start, draws.size());
        const auto emit = [&](const WorldDraw& entry) {
            const full::ModelStageCounts before = stage.counts();
            stage.emit_draw(inputs, view, entry, executor, frame);
            if (drawn)
                drawn(entry, before);
        };
        for (const auto& entry : draws.first(ground_pass))
            emit(entry);
        stage.emit_shadows(inputs, view, executor, frame, pool);
        for (const auto& entry : draws.subspan(ground_pass))
            emit(entry);
        stage.drop_emitted_ahead();
        OA_CHECK(stage.upload(executor));
        OA_CHECK(card::check_frame(frame).empty());
        const bool executed = executor.execute(frame, canvas.target);
        OA_CHECK(executed);
        if (!executed)
            std::fprintf(stderr, "executor: %s\n", executor.error().c_str());
        return canvas.read();
    }
};

/// Compares the card's picture with the processor's.
full::ModelRasterComparison
compare(const CardPicture& by_card, const ProcessorPicture& by_processor, const Scene& scene) {
    OA_CHECK(by_card.width == by_processor.width);
    OA_CHECK(by_card.height == by_processor.height);
    return full::compare_model_rasters(
        by_card.rgba.data(), by_processor.rgb.data(), by_card.width, by_card.height, scene.key
    );
}

void print(const char* what, const full::ModelRasterComparison& c) {
    std::printf(
        "%s: drawn %zu, same %zu, phase %zu, edge colour %zu, far %zu, edge coverage %zu, far "
        "coverage %zu, shadowed %zu\n",
        what,
        c.drawn,
        c.same,
        c.phase,
        c.edge_colour,
        c.far_colours,
        c.edge_coverage,
        c.far_coverage,
        c.shadowed
    );
}

/// Holds a flat-coloured scene exactly: every pixel both draw the same, and
/// no pixel drawn by one alone beyond a sloped edge's.
void check_exact(const char* what, const full::ModelRasterComparison& c, std::size_t edges = 0) {
    print(what, c);
    OA_CHECK(c.drawn > 0);
    OA_CHECK(c.far_colours == 0);
    OA_CHECK(c.phase == 0);
    OA_CHECK(c.far_coverage == 0);
    OA_CHECK(c.edge_coverage <= edges);
}

/// Tells whether the SDL library the test runs on, which can be older than
/// the headers it was built with, samples a textured triangle's texels at
/// pixel centres.
///
/// @return true from triangle_texels_version on
bool card_samples_triangle_texels() {
    return SDL_GetVersion() >= triangle_texels_version;
}

/// Holds a textured scene: every pixel both draw the same or a texel of
/// phase apart, since the card interpolates the texels at pixel centres
/// where the processor's walk steps from the row's start; no pixel drawn
/// by one alone beyond a sloped edge's.
void check_textured(const char* what, const full::ModelRasterComparison& c, std::size_t edges = 0) {
    print(what, c);
    OA_CHECK(c.drawn > 0);
    OA_CHECK(c.far_colours == 0 || !card_samples_triangle_texels());
    OA_CHECK(c.far_coverage == 0);
    OA_CHECK(c.edge_coverage <= edges);
}

/// Counts the pixels of a picture with a given alpha.
std::size_t pixels_with_alpha(const CardPicture& picture, uint8_t alpha) {
    std::size_t count = 0;
    for (std::size_t i = 3; i < picture.rgba.size(); i += 4)
        if (picture.rgba[i] == alpha)
            ++count;
    return count;
}

/// Tells whether the processor drew a pixel.
bool drawn_by_processor(const uint8_t* pixel, const std::array<uint8_t, 3>& key) {
    return pixel[0] != key[0] || pixel[1] != key[1] || pixel[2] != key[2];
}

/// Counts the processor's drawn pixels.
std::size_t pixels_drawn(const ProcessorPicture& picture, const std::array<uint8_t, 3>& key) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < picture.rgb.size(); i += 3)
        if (drawn_by_processor(picture.rgb.data() + i, key))
            ++count;
    return count;
}

/// Prints the first pixels the two pictures draw far apart, or one alone
/// with nothing of the other near, for a failed check.
void print_far(
    const CardPicture& by_card, const ProcessorPicture& by_processor, const Scene& scene
) {
    constexpr std::size_t most_printed = 12;
    std::size_t printed = 0;
    for (uint32_t y = 0; y < by_card.height && printed < most_printed; ++y)
        for (uint32_t x = 0; x < by_card.width && printed < most_printed; ++x) {
            const uint8_t* card_pixel = by_card.at(x, y);
            const uint8_t* processor_pixel = by_processor.at(x, y);
            const bool card_drawn = card_pixel[3] != 0;
            const bool processor_drawn = drawn_by_processor(processor_pixel, scene.key);
            if (card_drawn != processor_drawn ||
                (card_drawn && card_pixel[3] == 255 &&
                 std::abs(int{card_pixel[0]} - int{processor_pixel[0]}) >
                     full::model_raster_tolerance)) {
                std::printf(
                    "  (%u, %u): card %u %u %u a%u, processor %u %u %u\n",
                    x,
                    y,
                    card_pixel[0],
                    card_pixel[1],
                    card_pixel[2],
                    card_pixel[3],
                    processor_pixel[0],
                    processor_pixel[1],
                    processor_pixel[2]
                );
                ++printed;
            }
        }
}

/// Finds the colour the frame's polygons show at a point of the target: that
/// of the last triangle drawn into the target over it, whose corners share
/// their colour, as a polygon filled with one colour has them. The frame is
/// read for its triangles, not drawn, so that the points the card cuts
/// polygons at count where they lie, between pixels, which SDL's software
/// renderer moves to whole pixels.
///
/// @param frame the frame
/// @param x the point across, in pixels of the target
/// @param y the point down
/// @param[out] colour its colour, each channel a byte
/// @return false when no triangle lies over the point
bool card_colour_at(
    const card::CardFrame& frame, double x, double y, std::array<uint8_t, 3>& colour
) {
    const auto byte = [](float level) {
        return static_cast<uint8_t>(std::lround(std::clamp(level, 0.0F, 1.0F) * 255.0F));
    };
    bool found = false;
    for (const card::Batch& batch : frame.batches) {
        if (batch.operation != card::Operation::draw || batch.target != card::TargetHandle{})
            continue;
        for (uint32_t k = 0; k + 2 < batch.index_count; k += 3) {
            const card::Vertex& a = frame.vertices[frame.indices[batch.first_index + k]];
            const card::Vertex& b = frame.vertices[frame.indices[batch.first_index + k + 1]];
            const card::Vertex& c = frame.vertices[frame.indices[batch.first_index + k + 2]];
            const auto twice_area =
                [](double ax, double ay, double bx, double by, double cx, double cy) {
                    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
                };
            const double area = twice_area(a.x, a.y, b.x, b.y, c.x, c.y);
            if (area == 0.0)
                continue;
            const double at_a = twice_area(x, y, b.x, b.y, c.x, c.y) / area;
            const double at_b = twice_area(a.x, a.y, x, y, c.x, c.y) / area;
            if (at_a < 0.0 || at_b < 0.0 || 1.0 - at_a - at_b < 0.0)
                continue;
            colour = {byte(a.colour.red), byte(a.colour.green), byte(a.colour.blue)};
            found = true;
        }
    }
    return found;
}

/// The faces a frame shows against the processor's raster of the same list.
struct ShownFaces {
    std::size_t inside{}; ///< pixels inside a face of the raster, every neighbour its colour
    std::size_t other{};  ///< of those, the pixels the frame shows another colour at, or nothing
};

/// Compares the faces a frame of polygons filled with one colour each shows
/// with the processor's raster of the same list, the frame's triangles read
/// at each pixel's corner, where the raster samples, so that the edges the
/// two sample apart count for nothing.
///
/// @param frame the card's frame
/// @param by_processor the raster
/// @param scene the scene, for the key colour of the raster's empty pixels
/// @return the pixels inside the raster's faces and those the frame shows otherwise
ShownFaces shown_faces(
    const card::CardFrame& frame, const ProcessorPicture& by_processor, const Scene& scene
) {
    ShownFaces shown;
    const auto drawn_at = [&](int x, int y) -> const uint8_t* {
        if (x < 0 || y < 0 || x >= static_cast<int>(by_processor.width) ||
            y >= static_cast<int>(by_processor.height))
            return nullptr;
        const uint8_t* pixel = by_processor.at(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
        return drawn_by_processor(pixel, scene.key) ? pixel : nullptr;
    };
    for (int y = 0; y < static_cast<int>(by_processor.height); ++y)
        for (int x = 0; x < static_cast<int>(by_processor.width); ++x) {
            const uint8_t* pixel = drawn_at(x, y);
            if (pixel == nullptr)
                continue;
            bool inside = true;
            for (int dy = -1; dy <= 1 && inside; ++dy)
                for (int dx = -1; dx <= 1 && inside; ++dx) {
                    const uint8_t* near = drawn_at(x + dx, y + dy);
                    inside = near != nullptr && std::equal(pixel, pixel + 3, near);
                }
            if (!inside)
                continue;
            ++shown.inside;
            std::array<uint8_t, 3> colour{};
            if (!card_colour_at(frame, x, y, colour) ||
                !std::equal(pixel, pixel + 3, colour.data()))
                ++shown.other;
        }
    return shown;
}

// ---------------------------------------------------------------------------
// Cases

// A flat square from its cached image, at rest and turned: every pixel the
// same colour as the processor's, every batch one draw of the frame's
// scissor, the counts of the stage.
void test_square() {
    Scene scene;
    SceneUnit& square = scene.add_unit(square_model(), 1, unit_x, unit_z);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_exact("square at rest", compare(drawn, processor, scene));
    // The square covers 16 by 16 pixels about the unit; the colour is the
    // ink's palette entry.
    const uint8_t* inside = drawn.at(unit_x, unit_z);
    OA_CHECK(inside[0] == ink && inside[1] == ink && inside[2] == ink && inside[3] == 255);
    OA_CHECK(drawn.at(unit_x - half_side - 1, unit_z)[3] == 0);
    OA_CHECK(drawn.at(unit_x + half_side, unit_z)[3] == 0);
    OA_CHECK(pixels_with_alpha(drawn, 255) == 16 * 16);
    OA_CHECK(card.stage.counts().units == 1);
    OA_CHECK(card.stage.counts().polygons == 1);
    OA_CHECK(card.stage.counts().culled == 0);
    OA_CHECK(card.stage.counts().meshes_built == 1);
    OA_CHECK(card.stage.mesh_count() == 1);
    OA_CHECK(card.stage.mesh_bytes() > 0);
    for (const card::Batch& batch : card.frame.batches)
        if (batch.operation == card::Operation::draw) {
            OA_CHECK(batch.scissored);
            OA_CHECK(batch.target == card::TargetHandle{});
            OA_CHECK(batch.sampling == card::Sampling::nearest);
        }
    // Turned: the edges slope, and the pixels they cover may differ by one.
    square.unit->heading = static_cast<uint16_t>(turned_heading.xz);
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    scene.raster_processor(processor);
    const CardPicture turned = card.raster(scene);
    check_exact("square turned", compare(turned, processor, scene), edge_pixels_allowed);
}

/// Two units of one model in different colour sets each take their own set's
/// colours, flat faces and textures alike, and one set's change leaves the
/// other's textures on the pages.
void test_colour_sets() {
    // The textured model's three squares span 30 pixels left of it and 26
    // right; the pairs stand one below the other.
    constexpr int32_t second_x = unit_x + 24;
    constexpr int32_t down = 24;
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    SceneUnit& first = scene.add_unit(square_model(), 1, unit_x, unit_z);
    SceneUnit& flat = scene.add_unit(square_model(), 2, second_x, unit_z);
    SceneUnit& quads = scene.add_unit(textured_model(), 3, unit_x, unit_z - 2 * down);
    SceneUnit& other_quads = scene.add_unit(textured_model(), 4, unit_x, unit_z - down);
    scene.colour_sets = {0, 2, 0, 2};
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    for (SceneUnit* planned : {&first, &flat, &quads, &other_quads})
        scene.plan_unit(*planned);
    // Set 2's palette holds each grey's red alone.
    oa::PaletteBytes red{};
    for (std::size_t index = 0; index < OA_PALETTE_COLORS; ++index)
        red[index * 4] = scene.palette.entries[index].r;
    oa::present::ColourTables colours;
    colours.palette = red;
    colours.shade = scene.display.shade;
    card.stage.set_colours(2, colours, 1.0F);
    const CardPicture drawn = card.raster(scene);
    const uint8_t* grey = drawn.at(unit_x, unit_z);
    OA_CHECK(grey[0] == ink && grey[1] == ink && grey[2] == ink && grey[3] == 255);
    const uint8_t* reddened = drawn.at(second_x, unit_z);
    OA_CHECK(reddened[0] == ink && reddened[1] == 0 && reddened[2] == 0 && reddened[3] == 255);
    std::size_t textured = 0;
    for (int32_t y = unit_z - 2 * down - half_side; y < unit_z - 2 * down + half_side; ++y)
        for (int32_t x = unit_x - 32; x < unit_x + 32; ++x) {
            const uint8_t* plain = drawn.at(x, y);
            const uint8_t* own = drawn.at(x, y + down);
            OA_CHECK(own[3] == plain[3] && own[0] == plain[0] && own[1] == 0 && own[2] == 0);
            textured += plain[3] != 0 && plain[1] != 0 ? 1 : 0;
        }
    OA_CHECK(textured > 0);
    const auto held = card.stage.pages().memory().frames;
    red[4] ^= 0x20;
    card.stage.set_colours(2, colours, 1.0F);
    OA_CHECK(card.stage.pages().memory().frames * 2 == held);
}

/// Reuses geometry storage across the per-draw entry point used by a match frame.
void test_repeated_draw_storage() {
    constexpr size_t draw_count = 20000;
    Scene scene;
    SceneUnit& square = scene.add_unit(square_model(ink), 1, unit_x, unit_z);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    full::SceneView view;
    view.width = card.canvas.width;
    view.height = card.canvas.height;
    const auto inputs = scene.inputs();
    const auto& entry = scene.list.draws.front();
    // Warm both the stage's buffers and the output frame's capacity.
    for (size_t index = 0; index < draw_count; ++index)
        card.stage.emit_draw(inputs, view, entry, card.executor, card.frame);
    const auto vertices = card.frame.vertices.size();
    const auto indices = card.frame.indices.size();
    const auto polygons = card.stage.counts().polygons;
    OA_CHECK(vertices == draw_count * 4);
    OA_CHECK(indices == draw_count * 6);
    card.frame.reset();
    emission_allocation_count = 0;
    emission_allocation_bytes = 0;
    watch_emission_allocations = true;
    for (size_t index = 0; index < draw_count; ++index)
        card.stage.emit_draw(inputs, view, entry, card.executor, card.frame);
    watch_emission_allocations = false;
    OA_CHECK(emission_allocation_count == 0);
    OA_CHECK(emission_allocation_bytes == 0);
    OA_CHECK(card.frame.vertices.size() == vertices);
    OA_CHECK(card.frame.indices.size() == indices);
    OA_CHECK(card.stage.counts().polygons == polygons + draw_count);
    OA_CHECK(card::check_frame(card.frame).empty());
    std::printf(
        "repeated model draws: %zu emissions, %zu ordinary allocations, %zu requested bytes\n",
        draw_count,
        emission_allocation_count,
        emission_allocation_bytes
    );
}

/// Keeps a valid model plan for deferred emission beyond the planner's viewport.
void retain_planned_body(Scene& scene) {
    OA_CHECK(scene.list.models.size() == 1);
    if (scene.list.models.size() == 1)
        scene.list.models.front().plan.linked.drawn = true;
}

/// Executes the normal model stages through an explicitly positioned view.
CardPicture raster_body_view(Card& card, const Scene& scene, const full::SceneView& view) {
    card.canvas.clear();
    card.frame.reset();
    card.frame.vertices.resize(body_cull_vertex_prefix);
    card.stage.emit_frame(scene.inputs(), view, card.executor, card.frame);
    OA_CHECK(card.stage.upload(card.executor));
    OA_CHECK(card::check_frame(card.frame).empty());
    OA_CHECK(card.executor.execute(card.frame, card.canvas.target));
    return card.canvas.read();
}

/// Rejects fully offscreen bodies after the frame's strip-quality transition.
void test_offscreen_body_emission() {
    constexpr int32_t outside = 32;
    for (const auto& [x, z] :
         {std::pair{-outside, unit_z},
          std::pair{frame_width + outside, unit_z},
          std::pair{unit_x, -outside},
          std::pair{unit_x, frame_height + outside}}) {
        Scene scene;
        auto& actor = scene.add_unit(square_model(), 1, x, z);
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        retain_planned_body(scene);
        const auto picture = card.raster(scene, 1.0F, true, body_cull_vertex_prefix);
        OA_CHECK(card.stage.counts().units == 0);
        OA_CHECK(card.stage.counts().meshes_built == 0);
        OA_CHECK(
            card.frame.vertices.size() == body_cull_vertex_prefix && card.frame.indices.empty()
        );
        OA_CHECK(pixels_with_alpha(picture, 0) == picture.width * picture.height);
    }
}

/// Draws a currently animated piece whose unit anchor and static model are offscreen.
void test_visible_animated_body_beyond_anchor() {
    constexpr int32_t anchor_x = frame_width + 64;
    Scene scene;
    auto& actor = scene.add_unit(square_model(), 1, anchor_x, unit_z);
    actor.instance.pieces()[0].translation.x = (unit_x - anchor_x) * unit;
    actor.instance.pieces()[0].flags &= static_cast<uint16_t>(~piece_cached);
    actor.instance.rebuild_transforms();
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    retain_planned_body(scene);
    const auto picture = card.raster(scene, 1.0F, true, body_cull_vertex_prefix);
    OA_CHECK(card.stage.counts().units == 1);
    OA_CHECK(card.frame.vertices.size() > body_cull_vertex_prefix);
    OA_CHECK(picture.at(unit_x, unit_z)[0] == ink);
    OA_CHECK(picture.at(unit_x, unit_z)[3] == 255);
    OA_CHECK(pixels_with_alpha(picture, 255) == 4 * half_side * half_side);
}

/// Preserves a visible carried body when its carrier's own points leave the view.
void test_visible_cargo_beyond_carrier() {
    constexpr int32_t outside_x = -32;
    constexpr int32_t cargo_height = 6;
    constexpr int32_t cargo_offset = 4;
    Scene scene;
    auto& carrier = scene.add_unit(square_model(), 1, unit_x, unit_z);
    carrier.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    auto& cargo = scene.add_unit(square_model(second_ink), 2, unit_x + cargo_offset, unit_z);
    cargo.unit->position.y = cargo_height * unit;
    cargo.unit->attach_parent = oa::oa_ref_from_index(1);
    carrier.unit->attach_first_child = oa::oa_ref_from_index(2);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(carrier);
    OA_CHECK(scene.list.models.front().plan.model.carried.size() == 1);
    carrier.unit->position.x = outside_x * unit;
    retain_planned_body(scene);
    const auto picture = card.raster(scene, 1.0F, true, body_cull_vertex_prefix);
    OA_CHECK(card.stage.counts().units == 1);
    OA_CHECK(card.stage.counts().carried == 1);
    OA_CHECK(picture.at(unit_x + cargo_offset, unit_z - cargo_height / 2)[0] == second_ink);
    OA_CHECK(picture.at(unit_x + cargo_offset, unit_z - cargo_height / 2)[3] == 255);
}

/// Retains boundary geometry through fractional zoom, view offset and camera movement.
void test_body_cull_view_boundaries() {
    constexpr float zoom = 0.5F;
    constexpr int32_t moved_anchor_x = 240, moved_anchor_z = 180;
    constexpr int32_t camera_x = 200, camera_z = 100;
    constexpr float origin_x = 3, origin_y = 4;
    constexpr uint32_t moved_sample_x = 23, moved_sample_y = 44, edge_sample_y = 40;
    for (const bool camera_moved : {false, true}) {
        Scene scene;
        auto& actor = scene.add_unit(
            square_model(),
            1,
            camera_moved ? moved_anchor_x : -half_side + 4,
            camera_moved ? moved_anchor_z : unit_z
        );
        actor.unit->position.x += unit / 2;
        Card card(scene, zoom);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        retain_planned_body(scene);
        full::SceneView view;
        view.zoom = zoom;
        view.width = card.canvas.width;
        view.height = card.canvas.height;
        view.offset.x = 0.5;
        view.offset.y = 0.25;
        if (camera_moved) {
            view.camera_x = camera_x;
            view.camera_y = camera_z;
            view.origin_x = origin_x;
            view.origin_y = origin_y;
        }
        const auto picture = raster_body_view(card, scene, view);
        OA_CHECK(card.stage.counts().units == 1);
        OA_CHECK(card.frame.vertices.size() > body_cull_vertex_prefix);
        const uint32_t sample_x = camera_moved ? moved_sample_x : 0;
        const uint32_t sample_y = camera_moved ? moved_sample_y : edge_sample_y;
        OA_CHECK(picture.at(sample_x, sample_y)[0] == ink);
        OA_CHECK(picture.at(sample_x, sample_y)[3] != 0);
    }
}

/// Keeps an offscreen body's ground shadow when its projected silhouette remains visible.
void test_shadow_from_offscreen_body() {
    constexpr int32_t elevated = 40;
    constexpr int32_t near_edge = 4;
    constexpr uint16_t shadows = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    for (const bool new_shadows : {false, true}) {
        Scene scene;
        scene.new_unit_shadows = new_shadows;
        auto& actor = scene.add_unit(square_model(), 1, unit_x, unit_z);
        actor.unit->position.y = elevated * unit;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, shadows);
        scene.plan_unit(actor);
        actor.unit->position.z = near_edge * unit;
        retain_planned_body(scene);
        const auto picture = card.raster(scene, 1.0F, true, body_cull_vertex_prefix);
        OA_CHECK(card.stage.counts().units == 0);
        OA_CHECK(card.stage.counts().shadows != 0);
        OA_CHECK(card.frame.vertices.size() > body_cull_vertex_prefix);
        const auto* shadow = picture.at(unit_x + oa::present::scene::shadow_offset_x, near_edge);
        OA_CHECK(shadow[3] >= 126 && shadow[3] <= 129);
        OA_CHECK(pixels_with_alpha(picture, 255) == 0);
    }
}

/// Keeps offscreen floaters' physical heights for reflections and uncertain wet geometry.
void test_offscreen_reflection_and_shimmer_geometry() {
    constexpr int32_t elevated = 48;
    constexpr int32_t near_edge = 4;
    for (const bool reflection : {false, true}) {
        Scene scene;
        auto& actor = scene.add_unit(square_model(), 1, unit_x, near_edge);
        if (reflection) {
            actor.unit->position.y = elevated * unit;
            scene.world->unit_defs[1].flags |= OA_UNIT_DEF_FLAG_FLOATER;
        } else {
            actor.unit->position.x = (frame_width + 32) * unit;
            scene.world->game.sea_level = 10;
            scene.water_shimmer = 1;
        }
        std::vector<float> heights;
        if (reflection)
            scene.vertex_heights = &heights;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        retain_planned_body(scene);
        std::ignore = card.raster(scene, 1.0F, true, body_cull_vertex_prefix);
        OA_CHECK(card.stage.counts().units == 1);
        OA_CHECK(card.frame.vertices.size() > body_cull_vertex_prefix);
        if (reflection) {
            OA_CHECK(!heights.empty());
            OA_CHECK(std::any_of(heights.begin(), heights.end(), [](float height) {
                return std::isfinite(height) && height == elevated;
            }));
        }
    }
}

/// Keeps the visible quad's existing quality transition when an earlier body crosses it.
void test_offscreen_body_preserves_strip_transition() {
    constexpr int32_t outside_x = -64;
    constexpr size_t quad_vertices = 4, quad_indices = 6;
    for (const bool index_limit : {false, true}) {
        TextureFixture textures;
        Scene scene(gray_palette(), std::move(textures.library));
        scene.world->unit_defs[1].flags |= OA_UNIT_DEF_FLAG_FLOATER;
        auto& primer = scene.add_unit(square_model(), 1, outside_x, unit_z);
        auto& visible = scene.add_unit(trapezoid_model(), 2, unit_x, unit_z);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(primer);
        retain_planned_body(scene);
        scene.plan_unit(visible);
        const size_t vertices = index_limit ? 1 : body_cull_vertex_prefix - quad_vertices;
        const size_t indices = index_limit ? body_cull_index_prefix - quad_indices : 0;
        // Collecting physical heights exempts the dry floater from culling,
        // leaving the ordinary offscreen emission as the reference.
        std::vector<float> heights;
        scene.vertex_heights = &heights;
        Card reference(scene);
        const auto ordinary = reference.raster(scene, 1.0F, true, vertices, indices);
        OA_CHECK(reference.stage.counts().units == 2);
        OA_CHECK(reference.stage.counts().strip_quads == 0);
        scene.vertex_heights = nullptr;
        Card candidate(scene);
        const auto culled = candidate.raster(scene, 1.0F, true, vertices, indices);
        OA_CHECK(candidate.stage.counts().units == 2);
        OA_CHECK(candidate.stage.counts().strip_quads == 0);
        OA_CHECK(culled.rgba == ordinary.rgba);
        OA_CHECK(pixels_with_alpha(culled, 255) > 0);
        OA_CHECK(candidate.frame.vertices.size() == reference.frame.vertices.size());
        OA_CHECK(candidate.frame.indices.size() == reference.frame.indices.size());
    }
}

/// Skipped bodies leave later visible textures unchanged after the quality transition.
void test_offscreen_body_preserves_later_material_pixels() {
    constexpr int32_t outside_x = -64;
    constexpr uint16_t primer_width = 32, primer_height = 16;
    auto primer_model = std::make_shared<Model>();
    primer_model->objects.push_back(square_object(0, third_ink, "primer"));
    add_sloped_quad(primer_model->objects.front(), 12, 24, -8, 8, {0, 0, 0, 0}, fourth_ink);
    auto visible_model = trapezoid_model();
    add_sloped_quad(visible_model->objects.front(), 20, 32, -8, 8, {0, 0, 0, 0}, ink);
    for (const float zoom : {0.25F, 1.5F})
        for (const bool shared_materials : {false, true}) {
            TextureFixture textures;
            textures.add("primer", 1, primer_width, primer_height, false);
            Scene scene(gray_palette(), std::move(textures.library));
            scene.share_solid_materials = shared_materials;
            scene.world->unit_defs[1].flags |= OA_UNIT_DEF_FLAG_FLOATER;
            auto& primer = scene.add_unit(primer_model, 1, outside_x, unit_z);
            auto& visible = scene.add_unit(visible_model, 2, unit_x, unit_z);
            ProcessorPicture processor;
            scene.begin_frame(processor, 0);
            scene.plan_unit(primer);
            retain_planned_body(scene);
            scene.plan_unit(visible);
            std::vector<float> heights;
            scene.vertex_heights = &heights;
            Card reference(scene, zoom);
            const auto ordinary = reference.raster(scene, zoom, true, body_cull_vertex_prefix);
            OA_CHECK(reference.stage.counts().units == 2);
            scene.vertex_heights = nullptr;
            Card candidate(scene, zoom);
            const auto culled = candidate.raster(scene, zoom, true, body_cull_vertex_prefix);
            OA_CHECK(candidate.stage.counts().units == 1);
            OA_CHECK(candidate.stage.counts().strip_quads == 0);
            OA_CHECK(culled.rgba == ordinary.rgba);
            OA_CHECK(pixels_with_alpha(culled, 255) > 0);
        }
}

/// Returns every named colour word without reading structure padding.
std::array<uint32_t, 4> colour_words(const card::Colour& colour) {
    return {
        std::bit_cast<uint32_t>(colour.red),
        std::bit_cast<uint32_t>(colour.green),
        std::bit_cast<uint32_t>(colour.blue),
        std::bit_cast<uint32_t>(colour.alpha)
    };
}

/// Returns every named vertex word as the graphics card receives it.
std::array<uint32_t, 8> vertex_words(const card::Vertex& vertex) {
    const auto colour = colour_words(vertex.colour);
    return {
        std::bit_cast<uint32_t>(vertex.x),
        std::bit_cast<uint32_t>(vertex.y),
        colour[0],
        colour[1],
        colour[2],
        colour[3],
        std::bit_cast<uint32_t>(vertex.u),
        std::bit_cast<uint32_t>(vertex.v)
    };
}

/// Returns the rectangle's named coordinates and extent.
auto rect_words(const card::Rect& rect) {
    return std::tuple{rect.x, rect.y, rect.width, rect.height};
}

/// Returns all command fields, including defaults of fields a draw does not use.
auto batch_words(const card::Batch& batch) {
    return std::tuple{
        batch.operation,
        batch.target,
        batch.page,
        batch.level,
        batch.blend,
        batch.sampling,
        batch.scissored,
        rect_words(batch.scissor),
        batch.first_index,
        batch.index_count,
        batch.source,
        rect_words(batch.destination),
        std::bit_cast<uint32_t>(batch.shift_x),
        std::bit_cast<uint32_t>(batch.shift_y),
        rect_words(batch.source_part),
        colour_words(batch.colour)
    };
}

/// Compares the real geometry suffix and every command against ordinary emission.
void check_body_frame_suffix(
    const card::CardFrame& candidate,
    const card::CardFrame& reference,
    size_t prefix_vertices,
    size_t prefix_indices
) {
    OA_CHECK(candidate.vertices.size() == reference.vertices.size());
    OA_CHECK(candidate.indices.size() == reference.indices.size());
    OA_CHECK(candidate.batches.size() == reference.batches.size());
    OA_CHECK(candidate.vertices.size() > prefix_vertices);
    OA_CHECK(candidate.indices.size() > prefix_indices);
    if (candidate.vertices.size() < prefix_vertices ||
        reference.vertices.size() < prefix_vertices || candidate.indices.size() < prefix_indices ||
        reference.indices.size() < prefix_indices)
        return;
    if (candidate.vertices.size() == reference.vertices.size())
        for (size_t at = prefix_vertices; at < candidate.vertices.size(); ++at)
            OA_CHECK(vertex_words(candidate.vertices[at]) == vertex_words(reference.vertices[at]));
    if (candidate.indices.size() == reference.indices.size())
        OA_CHECK(
            std::equal(
                candidate.indices.begin() + static_cast<std::ptrdiff_t>(prefix_indices),
                candidate.indices.end(),
                reference.indices.begin() + static_cast<std::ptrdiff_t>(prefix_indices)
            )
        );
    if (candidate.batches.size() == reference.batches.size())
        for (size_t at = 0; at < candidate.batches.size(); ++at)
            OA_CHECK(batch_words(candidate.batches[at]) == batch_words(reference.batches[at]));
}

/// Draws a seeded frame through an explicit view, optionally recording physical heights.
CardPicture raster_seeded_body_view(
    Card& card,
    const Scene& scene,
    const full::SceneView& view,
    size_t prefix_vertices,
    size_t prefix_indices,
    bool record_heights
) {
    std::vector<float> heights;
    auto inputs = scene.inputs();
    inputs.vertex_heights = record_heights ? &heights : nullptr;
    card.canvas.clear();
    card.frame.reset();
    card.frame.vertices.resize(prefix_vertices);
    card.frame.indices.resize(prefix_indices);
    card.stage.emit_frame(inputs, view, card.executor, card.frame);
    OA_CHECK(card.stage.upload(card.executor));
    OA_CHECK(card::check_frame(card.frame).empty());
    OA_CHECK(card.executor.execute(card.frame, card.canvas.target));
    return card.canvas.read();
}

/// Supplies alternating materials and a quad whose stored triangles start at corner one.
std::shared_ptr<Model> direct_append_model() {
    constexpr std::array<std::array<int32_t, 2>, 4> kite{{{8, 0}, {20, 4}, {14, 16}, {0, 8}}};
    constexpr std::array<uint16_t, 4> order{0, 3, 2, 1};
    auto model = std::make_shared<Model>();
    Object object;
    object.vertices.resize(order.size());
    for (size_t at = 0; at < order.size(); ++at)
        object.vertices[order[at]] = {-kite[at][0] * unit, 0, kite[at][1] * unit};
    object.primitives.push_back(primitive({0, 3, 2, 1}, 0, "plain"));
    add_sloped_quad(object, 20, 32, -8, 8, {0, 0, 0, 0}, ink);
    const auto first = static_cast<uint16_t>(object.vertices.size());
    object.vertices.insert(
        object.vertices.end(),
        {{-48 * unit, 0, -8 * unit},
         {-32 * unit, 0, -8 * unit},
         {-32 * unit, 0, 8 * unit},
         {-48 * unit, 0, 8 * unit}}
    );
    object.primitives.push_back(primitive(
        {first, uint16_t(first + 3), uint16_t(first + 2), uint16_t(first + 1)}, 0, "blink"
    ));
    model->objects.push_back(std::move(object));
    return model;
}

/// Keeps direct body writes identical to the ordinary scratch path at both strip limits.
void test_direct_body_frame_append() {
    constexpr float zoom = 0.75F;
    constexpr std::array<card::Index, 6> kite_indices{1, 2, 3, 1, 3, 0};
    for (const bool index_limit : {false, true})
        for (const bool shared_materials : {false, true}) {
            TextureFixture textures;
            Scene scene(gray_palette(), std::move(textures.library));
            scene.share_solid_materials = shared_materials;
            auto& actor = scene.add_unit(direct_append_model(), 1, unit_x, unit_z);
            ProcessorPicture processor;
            scene.begin_frame(processor, 0);
            scene.plan_unit(actor);
            const size_t vertices = index_limit ? 1 : body_cull_vertex_prefix;
            const size_t indices = index_limit ? body_cull_index_prefix : 0;
            Card reference(scene, zoom), candidate(scene, zoom);
            full::SceneView view;
            view.zoom = zoom;
            view.width = candidate.canvas.width;
            view.height = candidate.canvas.height;
            view.origin_x = 3.25F;
            view.origin_y = 4.5F;
            view.offset.x = 0.5;
            view.offset.y = 0.25;
            const auto ordinary =
                raster_seeded_body_view(reference, scene, view, vertices, indices, true);
            const auto direct =
                raster_seeded_body_view(candidate, scene, view, vertices, indices, false);
            OA_CHECK(reference.stage.counts().strip_quads == 0);
            OA_CHECK(candidate.stage.counts().strip_quads == 0);
            check_body_frame_suffix(candidate.frame, reference.frame, vertices, indices);
            OA_CHECK(direct.rgba == ordinary.rgba);
            OA_CHECK(pixels_with_alpha(direct, 255) > 0);
            OA_CHECK(reference.frame.indices.size() >= indices + kite_indices.size());
            if (reference.frame.indices.size() >= indices + kite_indices.size())
                for (size_t at = 0; at < kite_indices.size(); ++at)
                    OA_CHECK(reference.frame.indices[indices + at] == vertices + kite_indices[at]);
        }
}

/// A native triangle followed by a warped quad crosses each strip limit exactly.
std::shared_ptr<Model> triangle_strip_model() {
    auto model = trapezoid_model();
    auto& object = model->objects.front();
    const auto first = static_cast<uint16_t>(object.vertices.size());
    object.vertices.insert(
        object.vertices.end(),
        {{24 * unit, 0, -8 * unit},
         {40 * unit, 0, -8 * unit},
         {40 * unit, 0, 8 * unit},
         {24 * unit, 0, 8 * unit}}
    );
    object.primitives.insert(
        object.primitives.begin(),
        primitive({first, uint16_t(first + 3), uint16_t(first + 2)}, ink, nullptr)
    );
    return model;
}

/// Direct triangles retain every packet field and the following quad's exact strip choice.
void test_direct_triangle_strip_boundaries() {
    constexpr float zoom = 0.75F;
    constexpr std::array<size_t, 4> below_limit{4, 3, 2, 0};
    for (const bool index_limit : {false, true})
        for (const bool shared_materials : {false, true})
            for (const auto below : below_limit) {
                TextureFixture textures;
                Scene scene(gray_palette(), std::move(textures.library));
                scene.share_solid_materials = shared_materials;
                auto& actor = scene.add_unit(triangle_strip_model(), 1, unit_x, unit_z);
                ProcessorPicture processor;
                scene.begin_frame(processor, 0);
                scene.plan_unit(actor);
                const size_t vertices = index_limit ? 1 : body_cull_vertex_prefix - below;
                const size_t indices = index_limit ? body_cull_index_prefix - below : 0;
                Card reference(scene, zoom), candidate(scene, zoom);
                reference.stage.set_body_lod_enabled(true);
                candidate.stage.set_body_lod_enabled(true);
                full::SceneView view;
                view.zoom = zoom;
                view.width = candidate.canvas.width;
                view.height = candidate.canvas.height;
                const auto ordinary =
                    raster_seeded_body_view(reference, scene, view, vertices, indices, true);
                const auto direct =
                    raster_seeded_body_view(candidate, scene, view, vertices, indices, false);
                OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
                OA_CHECK(reference.stage.counts().strip_quads == (below == 4 ? 1 : 0));
                OA_CHECK(
                    candidate.stage.counts().strip_quads == reference.stage.counts().strip_quads
                );
                check_body_frame_suffix(candidate.frame, reference.frame, vertices, indices);
                OA_CHECK(direct.rgba == ordinary.rgba);
                OA_CHECK(pixels_with_alpha(direct, 255) > 0);
            }
}

/// Preserves cut, hole and wet paths beside the post-limit direct-body path.
void test_direct_body_cut_and_hole_fallbacks() {
    const std::array<std::shared_ptr<Model>, 3> models{
        cleared_model(), crossed_model(), crossed_model()
    };
    for (size_t at = 0; at < models.size(); ++at) {
        Scene scene;
        if (at == models.size() - 1) {
            scene.water_shimmer = 1;
            scene.world->game.sea_level = 4;
        }
        auto& actor = scene.add_unit(models[at], 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        Card reference(scene), candidate(scene);
        full::SceneView view;
        view.width = candidate.canvas.width;
        view.height = candidate.canvas.height;
        const auto ordinary =
            raster_seeded_body_view(reference, scene, view, body_cull_vertex_prefix, 0, true);
        const auto direct =
            raster_seeded_body_view(candidate, scene, view, body_cull_vertex_prefix, 0, false);
        check_body_frame_suffix(candidate.frame, reference.frame, body_cull_vertex_prefix, 0);
        OA_CHECK(direct.rgba == ordinary.rgba);
        OA_CHECK(pixels_with_alpha(direct, 255) > 0);
    }
}

// A square wound away from the camera draws nothing on either side.
void test_back_face() {
    Scene scene;
    SceneUnit& square = scene.add_unit(square_model(ink, false), 1, unit_x, unit_z);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    OA_CHECK(pixels_drawn(processor, scene.key) == 0);
    OA_CHECK(pixels_with_alpha(drawn, 0) == drawn.rgba.size() / 4);
    OA_CHECK(card.stage.counts().culled == 1);
    OA_CHECK(card.stage.counts().polygons == 0);
}

// Textured quads over a fixed, an animated and a team texture: the texels
// the processor fetches, the running frame on a moving piece and the first
// on an idle one, three frames placed on one page and uploaded once.
void test_textured() {
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    SceneUnit& quads = scene.add_unit(textured_model(), 1, unit_x, unit_z);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_textured("textured at rest", compare(drawn, processor, scene));
    OA_CHECK(card.stage.counts().frames_placed == 3);
    OA_CHECK(card.stage.pages().memory().pages == 1);
    OA_CHECK(card.stage.pages().memory().frames == 3);
    const uint64_t uploads = card.stage.counts().page_uploads;
    OA_CHECK(uploads >= 1);
    // The same frame again places and uploads nothing more.
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads);
    scene.raster_processor(processor);
    std::ignore = card.raster(scene);
    OA_CHECK(card.stage.counts().frames_placed == 3);
    OA_CHECK(card.stage.counts().page_uploads == uploads);
    // The piece made a moving one shows the running frame of the animated
    // texture, stepped twice, and the first frame while the unit is idle.
    quads.instance.pieces()[0].flags &= static_cast<uint16_t>(~piece_cached);
    draw::step_texture_animations(scene.library);
    draw::step_texture_animations(scene.library);
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads);
    scene.raster_processor(processor);
    const CardPicture running = card.raster(scene);
    check_textured("textured running frame", compare(running, processor, scene));
    // The flat variants of the three frames, and the running frame.
    OA_CHECK(card.stage.counts().frames_placed == 6);
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads, true);
    scene.raster_processor(processor);
    const CardPicture idle = card.raster(scene);
    check_textured("textured idle", compare(idle, processor, scene));
    OA_CHECK(card.stage.counts().frames_placed == 7);
    // A texel equals its palette entry: the fixed texture's first texel,
    // which its first corner shows; the loaded orientation negates x and z,
    // so that corner lands at the top right of the rightmost square.
    const uint8_t* corner = drawn.at(unit_x + 29, unit_z - half_side);
    OA_CHECK(corner[3] == 255 && corner[0] == 32);
}

/// Finds the texture coordinates the card draws at a point of the target:
/// those of the last textured triangle drawn over it, in proportion to the
/// point's place in it.
///
/// @param frame the frame drawn
/// @param x the point, in pixels of the target
/// @param y
/// @param[out] u the texture coordinates there, 0 to 1 across the page
/// @param[out] v
/// @return false when no textured triangle covers the point
bool card_texture_at(const card::CardFrame& frame, double x, double y, double& u, double& v) {
    bool found = false;
    for (const card::Batch& batch : frame.batches) {
        if (batch.operation != card::Operation::draw || batch.page == card::PageHandle{})
            continue;
        for (uint32_t k = 0; k + 2 < batch.index_count; k += 3) {
            const card::Vertex& a = frame.vertices[frame.indices[batch.first_index + k]];
            const card::Vertex& b = frame.vertices[frame.indices[batch.first_index + k + 1]];
            const card::Vertex& c = frame.vertices[frame.indices[batch.first_index + k + 2]];
            const auto twice_area =
                [](double ax, double ay, double bx, double by, double cx, double cy) {
                    return (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
                };
            const double area = twice_area(a.x, a.y, b.x, b.y, c.x, c.y);
            if (area == 0.0)
                continue;
            const double at_a = twice_area(x, y, b.x, b.y, c.x, c.y) / area;
            const double at_b = twice_area(a.x, a.y, x, y, c.x, c.y) / area;
            const double at_c = 1.0 - at_a - at_b;
            if (at_a < 0.0 || at_b < 0.0 || at_c < 0.0)
                continue;
            u = at_a * a.u + at_b * b.u + at_c * c.u;
            v = at_a * a.v + at_b * b.v + at_c * c.v;
            found = true;
        }
    }
    return found;
}

// A textured trapezoid at zoom 1 and zoom 4: wherever the card draws it,
// its texels lie where the processor's walk puts them, in proportion down
// its sloped sides and then along each row, to within a quarter of a pixel
// along the row; two triangles would bend them along their shared diagonal,
// 5.5 pixels at zoom 1. At zoom 1 it draws no pixel far from the processor's.
void test_textured_trapezoid() {
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    SceneUnit& trapezoid = scene.add_unit(trapezoid_model(), 1, unit_x, unit_z);
    for (const float zoom : {1.0F, 4.0F}) {
        Card card(scene, zoom);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(trapezoid);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene, zoom);
        OA_CHECK(card.stage.counts().polygons == 1);
        if (zoom == 1.0F) {
            const auto c = compare(drawn, processor, scene);
            print("textured trapezoid", c);
            OA_CHECK(c.far_coverage == 0);
        }
        // The trapezoid's corners: its textured vertices at its top and
        // bottom rows, the leftmost and the rightmost of each.
        std::vector<card::Vertex> textured;
        for (const card::Batch& batch : card.frame.batches)
            if (batch.operation == card::Operation::draw && batch.page != card::PageHandle{})
                for (uint32_t k = 0; k < batch.index_count; ++k)
                    textured.push_back(
                        card.frame.vertices[card.frame.indices[batch.first_index + k]]
                    );
        OA_CHECK(!textured.empty());
        if (textured.empty())
            continue;
        const auto [lowest, highest] = std::ranges::minmax(textured, {}, &card::Vertex::y);
        card::Vertex top_left = lowest;
        card::Vertex top_right = lowest;
        card::Vertex bottom_left = highest;
        card::Vertex bottom_right = highest;
        for (const card::Vertex& vertex : textured) {
            if (vertex.y == lowest.y && vertex.x < top_left.x)
                top_left = vertex;
            if (vertex.y == lowest.y && vertex.x > top_right.x)
                top_right = vertex;
            if (vertex.y == highest.y && vertex.x < bottom_left.x)
                bottom_left = vertex;
            if (vertex.y == highest.y && vertex.x > bottom_right.x)
                bottom_right = vertex;
        }
        OA_CHECK(top_right.x - top_left.x < bottom_right.x - bottom_left.x);
        const double page = card.stage.pages().pages()[0].size;
        double most_along = 0.0;
        double most_across = 0.0;
        std::size_t read = 0;
        for (double y = lowest.y + trapezoid_sample_step; y < highest.y;
             y += trapezoid_sample_step) {
            const double down = (y - lowest.y) / (static_cast<double>(highest.y) - lowest.y);
            const auto at_row = [down](float from, float to) { return from + down * (to - from); };
            const double left = at_row(top_left.x, bottom_left.x);
            const double right = at_row(top_right.x, bottom_right.x);
            const double left_u = at_row(top_left.u, bottom_left.u);
            const double left_v = at_row(top_left.v, bottom_left.v);
            const double row_u = at_row(top_right.u, bottom_right.u) - left_u;
            const double row_v = at_row(top_right.v, bottom_right.v) - left_v;
            const double row_squared = row_u * row_u + row_v * row_v;
            for (double x = left + trapezoid_sample_step; x < right; x += trapezoid_sample_step) {
                double u = 0.0;
                double v = 0.0;
                OA_CHECK(card_texture_at(card.frame, x, y, u, v));
                // The card's coordinates less the walk's, along the row's
                // texture coordinates and across them.
                const double share = (x - left) / (right - left);
                const double off_u = u - (left_u + share * row_u);
                const double off_v = v - (left_v + share * row_v);
                const double along = (off_u * row_u + off_v * row_v) / row_squared;
                most_along = std::max(most_along, std::fabs(along) * (right - left));
                most_across = std::max(
                    most_across, std::hypot(off_u - along * row_u, off_v - along * row_v) * page
                );
                ++read;
            }
        }
        std::printf(
            "textured trapezoid at zoom %.0f: %zu points, %.3f pixels along a row at most, %.3f "
            "texels across\n",
            static_cast<double>(zoom),
            read,
            most_along,
            most_across
        );
        OA_CHECK(read > 0);
        OA_CHECK(most_along <= trapezoid_shift_allowed);
        OA_CHECK(most_across <= trapezoid_across_allowed);
    }
}

// A unit with a depth plane: the higher square listed first draws over the
// lower, as the plane keeps it; the sort puts it last.
void test_depth_sorted() {
    Scene scene;
    SceneUnit& stacked = scene.add_unit(stacked_model(), 1, unit_x, unit_z);
    stacked.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(stacked);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_exact("depth sorted", compare(drawn, processor, scene));
    // The higher square lifts by half its height and shows over the lower.
    const uint8_t* top = drawn.at(unit_x, unit_z - 6);
    OA_CHECK(top[0] == second_ink && top[3] == 255);
    const uint8_t* ground = drawn.at(unit_x, unit_z + 6);
    OA_CHECK(ground[0] == ink && ground[3] == 255);
    OA_CHECK(card.stage.counts().polygons == 2);
}

constexpr int32_t alternating_face_count = 4;

/// A unit of four squares in a row, each a colour face then a face of the
/// "plain" texture.
std::shared_ptr<Model> alternating_model() {
    constexpr int32_t face_count = alternating_face_count;
    constexpr int32_t first_left = -36, spacing = 20, side = 12;
    auto model = std::make_shared<Model>();
    Object object;
    for (int32_t face = 0; face < face_count; ++face) {
        const auto first = static_cast<uint16_t>(object.vertices.size());
        const int32_t left = first_left + face * spacing;
        object.vertices.insert(
            object.vertices.end(),
            {{left * unit, 0, -side * unit},
             {(left + side) * unit, 0, -side * unit},
             {(left + side) * unit, 0, side * unit},
             {left * unit, 0, side * unit}}
        );
        object.primitives.push_back(primitive(
            {first, uint16_t(first + 3), uint16_t(first + 2), uint16_t(first + 1)},
            ink,
            face % 2 ? "plain" : nullptr
        ));
    }
    model->objects.push_back(std::move(object));
    return model;
}

/// Alternating colour and texture faces keep their pixels while joining one page.
void test_shared_solid_materials() {
    constexpr int32_t face_count = alternating_face_count;
    const auto model = alternating_model();
    for (const float gamma : {1.0F, 1.7F})
        for (const float zoom : {0.25F, 1.0F, 2.0F})
            for (const bool submerged : {false, true}) {
                TextureFixture textures;
                auto palette = gray_palette();
                palette.entries[OA_PALETTE_COLORS - 1] = {19, 29, 41, 0};
                Scene scene(palette, std::move(textures.library), gamma);
                if (submerged)
                    scene.world->game.sea_level = 4;
                auto& actor = scene.add_unit(model, 1, unit_x, unit_z);
                Card card(scene, zoom);
                ProcessorPicture processor;
                scene.begin_frame(processor, 0);
                scene.plan_unit(actor);
                const auto body_batches = [&] {
                    return std::ranges::count_if(card.frame.batches, [](const card::Batch& batch) {
                        return batch.operation == card::Operation::draw &&
                               batch.target == card::TargetHandle{};
                    });
                };
                const auto original = card.raster(scene, zoom);
                const auto prior_batches = body_batches();
                scene.share_solid_materials = true;
                const auto shared = card.raster(scene, zoom);
                OA_CHECK(shared.rgba == original.rgba);
                OA_CHECK(card.stage.error().empty());
                if (!submerged) {
                    std::printf(
                        "shared materials zoom %.2f gamma %.2f: %td to %td body batches\n",
                        zoom,
                        gamma,
                        prior_batches,
                        body_batches()
                    );
                    OA_CHECK(prior_batches == face_count);
                    OA_CHECK(body_batches() == 1);
                }
                actor.unit->state_flags |= draw::unit_state_cloaked;
                scene.begin_frame(processor, 1);
                scene.plan_unit(actor);
                scene.share_solid_materials = false;
                const auto prior_cloak = card.raster(scene, zoom);
                scene.share_solid_materials = true;
                const auto shared_cloak = card.raster(scene, zoom);
                OA_CHECK(shared_cloak.rgba == prior_cloak.rgba);
            }
    // A frame whose cell fills its page leaves no white cell; both kinds
    // retain their original batches and pixels without evicting the texture.
    TextureFixture packed_textures;
    packed_textures.library.sequences.erase("plain");
    constexpr uint16_t packed_texture_side = 1020;
    packed_textures.add("plain", 1, packed_texture_side, packed_texture_side, false);
    Scene packed(gray_palette(), std::move(packed_textures.library));
    auto& actor = packed.add_unit(model, 1, unit_x, unit_z);
    Card card(packed);
    ProcessorPicture processor;
    packed.begin_frame(processor, 0);
    packed.plan_unit(actor);
    const auto original = card.raster(packed);
    const auto batches = card.frame.batches.size();
    const auto frames = card.stage.pages().memory().frames;
    packed.share_solid_materials = true;
    const auto unchanged = card.raster(packed);
    OA_CHECK(unchanged.rgba == original.rgba);
    OA_CHECK(card.frame.batches.size() == batches);
    OA_CHECK(card.stage.pages().memory().frames == frames);
    OA_CHECK(card.stage.error().empty());
}

// A unit with a depth plane whose panel rests on its square: the plane keeps
// the square, drawn later, where the two have the same depth, so the square
// shows whole under the panel's foot, and the panel past the square's edge.
void test_resting_on_depth_plane() {
    Scene scene;
    SceneUnit& resting = scene.add_unit(resting_model(), 1, unit_x, unit_z);
    resting.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(resting);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_exact("resting on the depth plane", compare(drawn, processor, scene));
    std::size_t square = 0;
    std::size_t panel = 0;
    for (std::size_t i = 0; i < drawn.rgba.size(); i += 4)
        if (drawn.rgba[i + 3] == 255) {
            square += drawn.rgba[i] == ink ? 1 : 0;
            panel += drawn.rgba[i] == second_ink ? 1 : 0;
        }
    OA_CHECK(square == static_cast<std::size_t>(4 * half_side * half_side));
    OA_CHECK(panel > 0);
    OA_CHECK(card.stage.counts().polygons == 2);
}

/// Reuses translated geometry without sharing its current materials or depth context.
void test_shared_depth_plane_geometry() {
    constexpr int32_t separation = 24;
    constexpr int32_t translated_x = 5;
    constexpr int32_t translated_z = 7;
    constexpr uint16_t submerged_sea_level = 8;
    const auto first_model = resting_model();
    auto second_model = std::make_shared<Model>(*first_model);
    second_model->objects[0].primitives[0].color_index = third_ink;
    second_model->objects[1].primitives[0].color_index = fourth_ink;
    Scene scene;
    auto& first = scene.add_unit(first_model, 1, unit_x - separation, unit_z);
    auto& second = scene.add_unit(second_model, 2, unit_x + separation, unit_z);
    first.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    second.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    second.unit->owner_index = 1;
    Card retained(scene);
    ProcessorPicture processor;
    std::vector<uint8_t> previous;
    constexpr unsigned contexts = 5;
    for (unsigned context = 0; context < contexts; ++context) {
        if (context == 2) {
            for (auto& actor : scene.units) {
                actor.unit->position.x += translated_x * unit;
                actor.unit->position.z += translated_z * unit;
            }
        }
        if (context == 3)
            scene.world->game.sea_level = submerged_sea_level;
        if (context == 4) {
            second.unit->state_flags |= draw::unit_state_cloaked;
            first.unit->heading = static_cast<uint16_t>(turned_heading.xz);
        }
        scene.begin_frame(processor, 0);
        scene.plan_unit(first);
        scene.plan_unit(second);
        scene.raster_processor(processor);
        const auto warm = retained.raster(scene);
        Card fresh(scene);
        const auto cold = fresh.raster(scene);
        OA_CHECK(warm.rgba == cold.rgba);
        OA_CHECK(retained.stage.error().empty());
        OA_CHECK(fresh.stage.error().empty());
        if (context == 0)
            check_exact("shared depth-plane materials", compare(warm, processor, scene));
        if (context == 1)
            OA_CHECK(warm.rgba == previous);
        previous = warm.rgba;
    }
}

/// Tells whether two frames hold the same vertices, bit for bit, the same
/// indices and the same batches.
bool same_frames(const card::CardFrame& a, const card::CardFrame& b) {
    if (a.vertices.size() != b.vertices.size() || a.indices != b.indices ||
        a.batches.size() != b.batches.size())
        return false;
    if (!a.vertices.empty() &&
        std::memcmp(
            a.vertices.data(), b.vertices.data(), a.vertices.size() * sizeof(card::Vertex)
        ) != 0)
        return false;
    for (size_t at = 0; at < a.batches.size(); ++at) {
        const card::Batch& x = a.batches[at];
        const card::Batch& y = b.batches[at];
        if (x.operation != y.operation || x.target != y.target || x.page != y.page ||
            x.level != y.level || x.blend != y.blend || x.sampling != y.sampling ||
            x.scissored != y.scissored || x.scissor.x != y.scissor.x ||
            x.scissor.y != y.scissor.y || x.scissor.width != y.scissor.width ||
            x.scissor.height != y.scissor.height || x.first_index != y.first_index ||
            x.index_count != y.index_count || x.source != y.source)
            return false;
    }
    return true;
}

/// Plans fifteen units in a scene over three frames and checks each frame
/// the same with the drawing threads and without (test_prepared_draws).
///
/// @param scene the scene, empty
/// @param shared true to make every other unit one of colour and texture faces
void prepared_draws(Scene& scene, bool shared) {
    constexpr uint16_t unit_count = 15;
    for (uint16_t slot = 1; slot <= unit_count; ++slot) {
        const auto model = shared && slot % 2 == 0 ? alternating_model()
                           : slot % 4 == 0         ? square_model()
                           : slot % 4 == 1         ? resting_model()
                           : slot % 4 == 2         ? cleared_model()
                                                   : stacked_model();
        SceneUnit& added = scene.add_unit(
            model, slot, unit_x - 48 + (slot % 5) * 24, unit_z - 36 + (slot / 5) * 24
        );
        if (slot % 2 == 1)
            added.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        if (slot % 7 == 0) {
            added.unit->flags |= OA_UNIT_FLAG_BUILDING;
            added.unit->build_remaining = 0.5F;
        }
        if (slot % 3 == 0)
            added.unit->heading = static_cast<uint16_t>(turned_heading.xz);
    }
    scene.tick = 7;
    oa::platform::job_pool::Pool pool(4);
    Card serial(scene);
    Card threaded(scene);
    ProcessorPicture processor;

    // Frames within the strip budget, then two that begin past it, the first
    // guessed within it from the frame before and the second past it, then
    // one within it guessed past it.
    struct Planned {
        int repeats;
        size_t prefix; ///< vertices the frame holds before the models
    };

    constexpr size_t spent = body_cull_vertex_prefix;
    uint64_t taken = 0;
    int frame = 0;
    for (const auto [repeats, prefix] :
         {Planned{6, 0},
          Planned{6, 0},
          Planned{1, 0},
          Planned{6, spent},
          Planned{6, spent},
          Planned{6, 0}}) {
        scene.begin_frame(processor, 0);
        // Each frame gathers its draws afresh, as the Full tier's do.
        serial.stage.begin_frame();
        threaded.stage.begin_frame();
        for (int repeat = 0; repeat < repeats; ++repeat)
            for (SceneUnit& added : scene.units)
                scene.plan_unit(added);
        const CardPicture by_serial = serial.raster(scene, 1.0F, true, prefix);
        const CardPicture by_threads = threaded.raster(scene, 1.0F, true, prefix, 0, false, &pool);
        // The second frame past the budget takes draws emitted as past it.
        const uint64_t now_taken = threaded.stage.counts().emitted_ahead;
        if (frame == 4)
            OA_CHECK(now_taken > taken);
        taken = now_taken;
        ++frame;
        OA_CHECK(same_frames(serial.frame, threaded.frame));
        OA_CHECK(by_serial.rgba == by_threads.rgba);
        OA_CHECK(serial.stage.counts().units == threaded.stage.counts().units);
        OA_CHECK(serial.stage.counts().polygons == threaded.stage.counts().polygons);
        OA_CHECK(serial.stage.counts().shadows == threaded.stage.counts().shadows);
        OA_CHECK(serial.stage.counts().culled == threaded.stage.counts().culled);
        OA_CHECK(serial.stage.counts().cleared_regions == threaded.stage.counts().cleared_regions);
        OA_CHECK(serial.stage.error().empty() && threaded.stage.error().empty());
        OA_CHECK(!serial.frame.indices.empty());
        OA_CHECK(serial.stage.counts().emitted_ahead == 0);
        OA_CHECK(serial.stage.counts().shadows_ahead == 0);
    }
    OA_CHECK(threaded.stage.counts().emitted_ahead > 0);
    OA_CHECK(scene.layered || threaded.stage.counts().shadows_ahead > 0);
}

// A list of model draws gathered on drawing threads ahead of the emission
// (ModelStage::prepare_draws), and emitted there ahead of their places
// (ModelStage::emit_ahead), emits the frame the list emits without them,
// bit for bit: units with a depth plane, whose polygons are ordered and cut,
// repeated shapes, nanoframes, polygons that clear and plain squares, each
// planned several times over, once with the threads and once without; the
// first frame's draws, whose textures are not yet on the pages, are emitted
// at their places; a later frame's, with the frames and orders the first
// kept, are emitted ahead and taken, within the strip budget and past it;
// the units' shadows are emitted on the threads too and joined in their
// order (ModelStage::emit_shadows);
// and a list too short to gather emits as before. With shared solid
// materials too, where every other unit's
// colour faces take a white cell on its texture's page. Then all of it with
// every unit drawn as two pictures over one depth plane.
void test_prepared_draws() {
    for (const bool layered : {false, true})
        for (const bool shared : {false, true}) {
            TextureFixture textures;
            Scene scene(gray_palette(), std::move(textures.library));
            scene.share_solid_materials = shared;
            scene.layered = layered;
            prepared_draws(scene, shared);
        }
}

// What the drawing threads emit for a model and its shadow is taken again in
// the next frame, with nothing gathered or emitted, while the model stands
// where it stood, posed, coloured and lit as it was. One that moved, one that
// turned, one built further and one that cloaks are emitted again, each
// alone, and every one of them once the display's gamma changes. Each frame
// shows what a stage that keeps nothing draws.
void test_kept_draws() {
    constexpr uint16_t unit_count = 12;
    constexpr int repeats = 6;
    constexpr uint64_t draws = uint64_t{unit_count} * repeats;
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    scene.share_solid_materials = true;
    for (uint16_t slot = 1; slot <= unit_count; ++slot) {
        SceneUnit& added = scene.add_unit(
            slot % 2 == 0 ? alternating_model() : stacked_model(),
            slot,
            unit_x - 36 + (slot % 4) * 24,
            unit_z - 24 + (slot / 4) * 16
        );
        added.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        if (slot == 4) {
            added.unit->flags |= OA_UNIT_FLAG_BUILDING;
            added.unit->build_remaining = 0.5F;
        }
    }
    scene.tick = 7;
    oa::platform::job_pool::Pool pool(4);
    Card serial(scene);
    Card threaded(scene);
    ProcessorPicture processor;
    // Draws one frame both ways and returns the bodies and the shadows taken
    // from the frame before it.
    size_t prefix = 0; // vertices the frame holds before the models
    int planned = repeats;
    bool out_of_sight = false; // a unit draws nowhere on the battlefield
    const auto frame = [&] {
        scene.begin_frame(processor, 0);
        serial.stage.begin_frame();
        threaded.stage.begin_frame();
        for (int repeat = 0; repeat < planned; ++repeat)
            for (SceneUnit& added : scene.units)
                scene.plan_unit(added);
        const full::ModelStageCounts before = threaded.stage.counts();
        const CardPicture plain = serial.raster(scene, 1.0F, true, prefix);
        const CardPicture kept = threaded.raster(scene, 1.0F, true, prefix, 0, false, &pool);
        OA_CHECK(plain.rgba == kept.rgba);
        OA_CHECK(out_of_sight || serial.frame.indices == threaded.frame.indices);
        OA_CHECK(serial.stage.counts().units == threaded.stage.counts().units);
        OA_CHECK(serial.stage.counts().polygons == threaded.stage.counts().polygons);
        OA_CHECK(serial.stage.counts().shadows == threaded.stage.counts().shadows);
        OA_CHECK(serial.stage.error().empty() && threaded.stage.error().empty());
        const full::ModelStageCounts after = threaded.stage.counts();
        return std::pair{
            after.bodies_kept - before.bodies_kept, after.shadows_kept - before.shadows_kept
        };
    };
    using Kept = std::pair<uint64_t, uint64_t>;
    // The first frame fills the pages, so the next ones settle.
    OA_CHECK(frame() == Kept(0, 0));
    for (int settling = 0; settling < 3; ++settling)
        frame();
    OA_CHECK(frame() == Kept(draws, draws));
    const auto unit_at = [&](size_t at) -> oa::Unit& { return *scene.units[at].unit; };
    unit_at(0).position.x += 5 * unit;
    OA_CHECK(frame() == Kept(draws - repeats, draws - repeats));
    OA_CHECK(frame() == Kept(draws, draws));
    // A silhouette keeps its shape where a body only changes its look.
    unit_at(2).heading = static_cast<uint16_t>(turned_heading.xz);
    OA_CHECK(frame().first == draws - repeats);
    OA_CHECK(frame() == Kept(draws, draws));
    unit_at(3).build_remaining = 0.25F;
    OA_CHECK(frame().first == draws - repeats);
    OA_CHECK(frame() == Kept(draws, draws));
    unit_at(5).state_flags |= draw::unit_state_cloaked;
    OA_CHECK(frame().first == draws - repeats);
    OA_CHECK(frame() == Kept(draws, draws));
    scene.gamma = 1.25F;
    OA_CHECK(frame() == Kept(0, 0));
    frame();
    // One that carries another is emitted on the threads too, but afresh each
    // frame, as what it carries may move.
    oa::Unit& cargo = unit_at(8);
    cargo.position = unit_at(6).position;
    cargo.position.y += 6 * unit;
    cargo.attach_parent = oa::oa_ref_from_index(7);
    unit_at(6).attach_first_child = oa::oa_ref_from_index(9);
    frame();
    const auto ahead = [&] { return threaded.stage.counts().emitted_ahead; };
    const uint64_t taken = ahead();
    const uint64_t carried = threaded.stage.counts().carried;
    OA_CHECK(frame().first == draws - 2 * repeats);
    OA_CHECK(ahead() - taken == draws - repeats);
    OA_CHECK(threaded.stage.counts().carried - carried == repeats);
    cargo.position.x += 3 * unit;
    OA_CHECK(frame().first == draws - 2 * repeats);
    // One wholly outside the battlefield leaves no corner in the frame.
    out_of_sight = true;
    unit_at(0).position.x -= 4000 * unit;
    frame();
    OA_CHECK(frame().first == draws - 2 * repeats);
    OA_CHECK(threaded.frame.vertices.size() < serial.frame.vertices.size());
    unit_at(0).position.x += 4000 * unit;
    out_of_sight = false;
    frame();
    // The draw the strip budget runs out at is refused at its place and may be
    // taken by the next frame, whose longer list has moved what the threads
    // prepared.
    const size_t whole = threaded.frame.vertices.size();
    constexpr int parts = 6;
    for (int part = 1; part < parts; ++part) {
        prefix = body_cull_vertex_prefix - whole * part / parts;
        for (int spent = 0; spent < 3; ++spent)
            frame();
        prefix = 0;
        planned = (1 << part) * repeats;
        for (int longer = 0; longer < 2; ++longer)
            frame();
        planned = repeats;
    }
    // A draw refused at its place is taken by the next frame, in which the
    // place its preparation had is another draw's: it must not use that one.
    // A stage of its own holds nothing of the longer lists above.
    Card moved(scene);
    SceneUnit& refused = scene.units[0];
    SceneUnit& turned = scene.units[2];
    const auto moved_frame = [&](bool turned_first, size_t before) {
        scene.begin_frame(processor, 0);
        moved.stage.begin_frame();
        if (turned_first)
            scene.plan_unit(turned);
        scene.plan_unit(refused);
        // Enough draws that the threads prepare them.
        for (int repeat = 0; repeat < repeats + 1; ++repeat)
            for (SceneUnit& other : scene.units)
                if (&other != &refused && &other != &turned)
                    scene.plan_unit(other);
        if (turned_first)
            std::swap(scene.list.draws[0], scene.list.draws[1]);
        else
            scene.plan_unit(turned);
        (void)moved.raster(scene, 1.0F, true, before, 0, false, &pool);
    };
    for (int settling = 0; settling < 3; ++settling)
        moved_frame(false, 0);
    // The first draw is emitted afresh, and the strip budget runs out at it.
    refused.unit->position.x += 5 * unit;
    moved_frame(false, body_cull_vertex_prefix - 1);
    // No order is kept for the other unit at this heading, so its preparation,
    // now in the refused draw's old place, holds one that was just found. The
    // refused draw, emitted first, keeps none.
    constexpr uint16_t new_heading = 0x1234;
    turned.unit->heading = new_heading;
    size_t emitted = 0;
    moved.drawn = [&](const WorldDraw& entry, const full::ModelStageCounts& before) {
        if (emitted++ != 0)
            return;
        const full::ModelStageCounts& now = moved.stage.counts();
        OA_CHECK(entry.index == 1);
        OA_CHECK(now.bodies_kept - before.bodies_kept == 1);
        OA_CHECK(now.orders_found == before.orders_found);
    };
    moved_frame(true, 0);
    OA_CHECK(emitted == scene.list.draws.size());
}

// While the camera moves by whole pixels at one zoom, a body that stands still
// is taken again, moved, and no more than a few pixels of edges differ from a
// stage that keeps nothing. Two frames after the camera rests, every vertex is
// the one drawn afresh. Another zoom and pages begun again keep nothing, and
// neither does a unit that moves by itself.
void test_kept_while_camera_moves() {
    constexpr uint16_t unit_count = 12;
    constexpr int repeats = 6;
    constexpr uint64_t draws = uint64_t{unit_count} * repeats;
    constexpr std::size_t edge_pixels = 16;
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    scene.share_solid_materials = true;
    for (uint16_t slot = 1; slot <= unit_count; ++slot) {
        SceneUnit& added = scene.add_unit(
            slot % 2 == 0 ? alternating_model() : stacked_model(),
            slot,
            unit_x - 24 + (slot % 4) * 16,
            unit_z - 16 + (slot / 4) * 12
        );
        added.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        added.unit->heading = static_cast<uint16_t>(slot * 3000);
    }
    scene.tick = 7;
    oa::platform::job_pool::Pool pool(4);
    Card serial(scene);
    Card threaded(scene);
    ProcessorPicture processor;
    float zoom = 1.0F;
    std::size_t differing = 0; // pixels of the last frame that differ
    bool same = false;         // whether its vertices are the same
    // Draws one frame both ways and returns the bodies taken again.
    const auto frame = [&](int32_t across, int32_t down) {
        for (Card* const card : {&serial, &threaded}) {
            card->camera_x += across;
            card->camera_y += down;
            card->stage.begin_frame();
        }
        scene.begin_frame(processor, 0);
        for (int repeat = 0; repeat < repeats; ++repeat)
            for (SceneUnit& added : scene.units)
                scene.plan_unit(added);
        const uint64_t before = threaded.stage.counts().bodies_kept;
        const CardPicture plain = serial.raster(scene, zoom);
        const CardPicture kept = threaded.raster(scene, zoom, true, 0, 0, false, &pool);
        differing = 0;
        for (std::size_t at = 0; at + 3 < plain.rgba.size(); at += 4)
            differing += std::equal(
                             plain.rgba.begin() + static_cast<std::ptrdiff_t>(at),
                             plain.rgba.begin() + static_cast<std::ptrdiff_t>(at + 4),
                             kept.rgba.begin() + static_cast<std::ptrdiff_t>(at)
                         )
                             ? 0U
                             : 1U;
        same = same_frames(serial.frame, threaded.frame);
        OA_CHECK(serial.stage.error().empty() && threaded.stage.error().empty());
        return threaded.stage.counts().bodies_kept - before;
    };
    for (int settling = 0; settling < 4; ++settling)
        frame(0, 0);
    OA_CHECK(frame(0, 0) == draws);
    OA_CHECK(same && differing == 0);
    for (int step = 0; step < 3; ++step) {
        OA_CHECK(frame(2, 1) == draws);
        OA_CHECK(differing <= edge_pixels);
    }
    // One frame between two moves of a slow camera is not yet a rest.
    OA_CHECK(frame(0, 0) == draws);
    OA_CHECK(frame(0, 0) == 0);
    OA_CHECK(same && differing == 0);
    OA_CHECK(frame(0, 0) == draws);
    OA_CHECK(same && differing == 0);
    // A unit that moves while the camera does is drawn afresh.
    scene.units[0].unit->position.x += 3 * unit;
    OA_CHECK(frame(-1, 0) == draws - repeats);
    OA_CHECK(differing <= edge_pixels);
    zoom = 0.5F;
    OA_CHECK(frame(-1, 0) == 0);
    OA_CHECK(same && differing == 0);
    zoom = 1.0F;
    OA_CHECK(frame(-1, 0) == 0);
    OA_CHECK(same && differing == 0);
    OA_CHECK(frame(-1, 0) == draws);
    serial.stage.drop_frames();
    threaded.stage.drop_frames();
    OA_CHECK(frame(-1, 0) == 0);
    OA_CHECK(differing == 0);
    frame(0, 0);
    frame(0, 0);
    OA_CHECK(same && differing == 0);
}

// Units with a depth plane whose polygons no order shows: a panel through a
// square, which shows over it on one side of the line they cross along and
// under it on the other, and four bands round a square each over the next.
// Each polygon leaves out where it lies under one drawn before it, so that
// every face the processor's plane shows is the card's too; SDL's software
// renderer moves the corners of the parts cut to whole pixels, so the
// picture read back is held to the processor's within a pixel and the frame's
// triangles, read where they lie, at every pixel inside a face.
void test_no_order_shows() {
    struct Case {
        const char* name;
        std::shared_ptr<Model> model;
        std::vector<uint8_t> inks;
    };

    const std::array<Case, 2> cases{
        Case{"crossed", crossed_model(), {ink, second_ink}},
        Case{"circled", circled_model(), {ink, second_ink, third_ink, fourth_ink}}
    };
    for (const Case& tested : cases) {
        Scene scene;
        SceneUnit& drawn_unit = scene.add_unit(tested.model, 1, unit_x, unit_z);
        drawn_unit.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(drawn_unit);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        const auto c = compare(drawn, processor, scene);
        print(tested.name, c);
        OA_CHECK(c.drawn > 0);
        OA_CHECK(c.far_colours == 0);
        OA_CHECK(c.far_coverage == 0);
        const ShownFaces shown = shown_faces(card.frame, processor, scene);
        std::printf(
            "%s: %zu pixels inside faces, %zu showing another\n",
            tested.name,
            shown.inside,
            shown.other
        );
        OA_CHECK(shown.inside > 0);
        OA_CHECK(shown.other == 0);
        // Every polygon shows somewhere, as each lies over another somewhere.
        for (const uint8_t colour : tested.inks) {
            bool seen = false;
            for (std::size_t i = 0; i + 3 < drawn.rgba.size() && !seen; i += 4)
                seen = drawn.rgba[i + 3] == 255 && drawn.rgba[i] == colour;
            OA_CHECK(seen);
        }
    }
}

/// Authored rows retain orange hues and apply coverage before remapping indices.
void test_authored_texture_shading() {
    constexpr uint8_t orange = 197;
    constexpr uint8_t shaded_orange = 196;
    constexpr uint8_t row = 20;
    TextureFixture textures;
    auto& source = *textures.texels.front();
    std::fill(source.begin(), source.end(), orange);
    auto palette = gray_palette();
    palette.entries[orange] = {255, 170, 0, 0};
    palette.entries[shaded_orange] = {239, 187, 51, 0};
    palette.entries[240] = {255, 239, 0, 0};
    palette.entries[draw::image_key] = {9, 23, 77, 0};
    Scene scene(palette, std::move(textures.library));
    scene.renderer.policy.light_scale = 12;
    OA_CHECK(oa::present::gpu_world::shade_row(0, -1, 0, scene.renderer.policy) == row);
    scene.display.shade[row * OA_PALETTE_COLORS + orange] = shaded_orange;
    auto model = square_model();
    model->objects[0].primitives[0] = primitive({0, 3, 2, 1}, 0, "plain");
    SceneUnit& building = scene.add_unit(model, 1, unit_x, unit_z);
    building.unit->flags |= OA_UNIT_FLAG_BUILDING;
    building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    ProcessorPicture processor;
    scene.begin_frame(processor, draw::graphics_shading);
    scene.plan_unit(building);
    scene.raster_processor(processor);
    Card card(scene);
    const auto orange_picture = card.raster(scene);
    const auto* pixel = orange_picture.at(unit_x, unit_z);
    OA_CHECK(pixel[0] == 239 && pixel[1] == 187 && pixel[2] == 51 && pixel[3] == 255);
    OA_CHECK(processor.at(unit_x, unit_z)[0] == pixel[0]);
    OA_CHECK(processor.at(unit_x, unit_z)[1] == pixel[1]);
    OA_CHECK(processor.at(unit_x, unit_z)[2] == pixel[2]);
    const auto placed = card.stage.counts().frames_placed;
    OA_CHECK(card.raster(scene).rgba == orange_picture.rgba);
    OA_CHECK(card.stage.counts().frames_placed == placed);

    // The table changing invalidates cached row textures. An opaque source
    // texel mapped to the image key keeps coverage; a source key stays clear
    // even when its row maps to an opaque orange.
    scene.display.shade[row * OA_PALETTE_COLORS + orange] = draw::image_key;
    scene.display.shade[row * OA_PALETTE_COLORS + draw::image_key] = shaded_orange;
    for (size_t y = 0; y < 16; ++y)
        std::fill_n(source.begin() + y * 16, 8, draw::image_key);
    // The stage compares the table once a frame.
    card.stage.begin_frame();
    const auto keyed_picture = card.raster(scene);
    size_t covered = 0, clear = 0;
    for (int32_t y = unit_z - half_side; y < unit_z + half_side; ++y)
        for (int32_t x = unit_x - half_side; x < unit_x + half_side; ++x) {
            const auto* texel = keyed_picture.at(x, y);
            if (texel[3] == 0) {
                ++clear;
                continue;
            }
            ++covered;
            OA_CHECK(texel[0] == 9 && texel[1] == 23 && texel[2] == 77 && texel[3] == 255);
        }
    OA_CHECK(covered > 0 && clear > 0);
    OA_CHECK(card.stage.counts().frames_placed > placed);
}

/// A roof of two textured slopes over a ridge, a flat colour apron along
/// its foot and a gable at one end. The corners' normals are shared by the
/// faces that meet there, so each slope spans many shade rows, and the
/// gable's end of each shared edge takes another row than the other end.
std::shared_ptr<Model> roof_model() {
    auto model = std::make_shared<Model>();
    Object object;
    object.vertices = {
        {-16 * unit, 0, -12 * unit},
        {16 * unit, 0, -12 * unit},
        {16 * unit, 12 * unit, 0},
        {-16 * unit, 12 * unit, 0},
        {16 * unit, 0, 12 * unit},
        {-16 * unit, 0, 12 * unit},
        {16 * unit, 0, 24 * unit},
        {-16 * unit, 0, 24 * unit}
    };
    object.primitives.push_back(primitive({0, 3, 2, 1}, 0, "plain"));
    object.primitives.push_back(primitive({3, 5, 4, 2}, 0, "plain"));
    object.primitives.push_back(primitive({5, 7, 6, 4}, ink, nullptr));
    object.primitives.push_back(primitive({0, 5, 3}, second_ink, nullptr));
    model->objects.push_back(object);
    return model;
}

/// A lit roof cut into its shade rows' bands covers every pixel the roof
/// covers unshaded: no pinhole between two bands, along the ridge the
/// slopes share, or along the edge the apron, cut along the same lines,
/// shares with a slope.
void test_shade_row_seams() {
    for (const float zoom : {1.0F, 1.5F, 2.0F}) {
        TextureFixture textures;
        Scene scene(gray_palette(), std::move(textures.library));
        scene.renderer.policy.light_scale = 30;
        SceneUnit& building = scene.add_unit(roof_model(), 1, unit_x, unit_z);
        building.unit->flags |= OA_UNIT_FLAG_BUILDING;
        building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        ProcessorPicture processor;
        scene.begin_frame(processor, draw::graphics_shading);
        scene.plan_unit(building);
        scene.raster_processor(processor);
        Card card(scene, zoom);
        card.stage.begin_frame();
        const CardPicture shaded = card.raster(scene, zoom);
        OA_CHECK(card.stage.error().empty());
        OA_CHECK(card.stage.counts().shade_fallbacks == 0);
        // The slopes' texture in several rows.
        OA_CHECK(card.stage.shade_pages().memory().frames >= 4);
        building.state = {};
        scene.begin_frame(processor, 0);
        scene.plan_unit(building);
        scene.raster_processor(processor);
        Card unshaded(scene, zoom);
        unshaded.stage.begin_frame();
        const CardPicture plain = unshaded.raster(scene, zoom);
        std::size_t covered = 0;
        std::size_t differing = 0;
        for (std::size_t at = 3; at < plain.rgba.size(); at += 4) {
            covered += plain.rgba[at] != 0 ? 1 : 0;
            differing += (shaded.rgba[at] != 0) != (plain.rgba[at] != 0) ? 1 : 0;
        }
        OA_CHECK(covered > 32 * 30);
        OA_CHECK(differing == 0);
        // A face's bands on one page are drawn in one batch with it, as the
        // unshaded faces are: the bands cost no batches of their own.
        OA_CHECK(card.frame.batches.size() == unshaded.frame.batches.size());
        if (differing != 0)
            std::printf("shade row seams at zoom %.1f: %zu pixels differ\n", zoom, differing);
    }
}

/// The textures, so large that the shade rows' pages hold two of them: a lit
/// building's face whose row finds no room is drawn whole as before the
/// rows, its row a multiplier over the bright page, never left out.
void test_shade_rows_out_of_room() {
    // Each frame takes a page of its own, half the shade rows' pages' memory.
    constexpr uint16_t side = 1024;
    const auto make_textures = [&]() {
        TextureFixture textures;
        textures.library.sequences.clear();
        textures.add("plain", 1, side, side, false);
        textures.add("blink", 3, side, side, false);
        textures.add("logo", 10, side, side, true);
        return textures;
    };
    auto textures = make_textures();
    Scene scene(gray_palette(), std::move(textures.library));
    SceneUnit& building = scene.add_unit(textured_model(), 1, unit_x, unit_z);
    building.unit->flags |= OA_UNIT_FLAG_BUILDING;
    building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    ProcessorPicture processor;
    // The squares face up, a bright row: the bright pages take them.
    scene.begin_frame(processor, draw::graphics_shading);
    scene.plan_unit(building);
    scene.raster_processor(processor);
    Card card(scene);
    card.stage.begin_frame();
    const CardPicture shaded = card.raster(scene);
    OA_CHECK(card.stage.error().empty());
    OA_CHECK(card.stage.counts().shade_fallbacks >= 1);
    OA_CHECK(card.stage.bright_pages().memory().frames >= 1);
    // Every face is drawn whole: the picture covers what the building
    // covers with textures small enough for every row.
    TextureFixture small;
    Scene reference(gray_palette(), std::move(small.library));
    SceneUnit& fitting = reference.add_unit(textured_model(), 1, unit_x, unit_z);
    fitting.unit->flags |= OA_UNIT_FLAG_BUILDING;
    fitting.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    reference.begin_frame(processor, draw::graphics_shading);
    reference.plan_unit(fitting);
    reference.raster_processor(processor);
    Card fits(reference);
    fits.stage.begin_frame();
    const CardPicture plain = fits.raster(reference);
    OA_CHECK(fits.stage.counts().shade_fallbacks == 0);
    std::size_t covered = 0;
    for (std::size_t at = 3; at < plain.rgba.size(); at += 4) {
        OA_CHECK((shaded.rgba[at] != 0) == (plain.rgba[at] != 0));
        covered += plain.rgba[at] != 0 ? 1 : 0;
    }
    OA_CHECK(covered >= 3 * 4 * half_side * half_side);
    std::printf(
        "lit building out of room: %llu fallbacks, %u frames on the shade rows' pages, %u on the "
        "bright\n",
        static_cast<unsigned long long>(card.stage.counts().shade_fallbacks),
        card.stage.shade_pages().memory().frames,
        card.stage.bright_pages().memory().frames
    );
}

// Lit buildings gathered on drawing threads (ModelStage::prepare_draws)
// emit the frame they emit without them, bit for bit, their faces cut into
// the same shade rows' bands from the same frames on the same pages. The
// threads never compare the shade table or clear the pages: a table that
// changes between frames empties the pages once, on the stage's own
// emitter, and both stages place their rows again alike.
void test_prepared_lit_buildings() {
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library));
    scene.renderer.policy.light_scale = 30;
    constexpr uint16_t unit_count = 15;
    for (uint16_t slot = 1; slot <= unit_count; ++slot) {
        SceneUnit& added = scene.add_unit(
            slot % 2 == 0 ? roof_model() : lit_model(),
            slot,
            unit_x - 60 + (slot % 4) * 40,
            unit_z - 60 + (slot / 4) * 30
        );
        added.unit->flags |= OA_UNIT_FLAG_BUILDING;
        added.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        if (slot % 3 == 0)
            added.unit->heading = static_cast<uint16_t>(turned_heading.xz);
    }
    oa::platform::job_pool::Pool pool(4);
    Card serial(scene);
    Card threaded(scene);
    ProcessorPicture processor;
    for (int frame = 0; frame < 3; ++frame) {
        if (frame == 2)
            for (std::size_t at = 0; at < scene.display.shade.size(); at += 7)
                scene.display.shade[at] = static_cast<uint8_t>(scene.display.shade[at] ^ 0x10);
        scene.begin_frame(processor, draw::graphics_shading);
        for (int repeat = 0; repeat < 5; ++repeat)
            for (SceneUnit& added : scene.units)
                scene.plan_unit(added);
        serial.stage.begin_frame();
        threaded.stage.begin_frame();
        const auto placed = serial.stage.counts().frames_placed;
        const CardPicture by_serial = serial.raster(scene);
        const CardPicture by_threads = threaded.raster(scene, 1.0F, true, 0, 0, false, &pool);
        OA_CHECK(same_frames(serial.frame, threaded.frame));
        OA_CHECK(by_serial.rgba == by_threads.rgba);
        OA_CHECK(serial.stage.counts().polygons == threaded.stage.counts().polygons);
        OA_CHECK(serial.stage.counts().frames_placed == threaded.stage.counts().frames_placed);
        OA_CHECK(threaded.stage.counts().shade_fallbacks == 0);
        OA_CHECK(serial.stage.error().empty() && threaded.stage.error().empty());
        OA_CHECK(!serial.frame.indices.empty());
        // The rows are placed once, and again once the table has changed.
        OA_CHECK((serial.stage.counts().frames_placed > placed) == (frame != 1));
    }
}

// A lit building: each textured face reads the indexed shade row its normals
// give under the light, and a flat square's colour reads the same table.
void test_lit_building() {
    TextureFixture textures(true);
    Scene scene(gray_palette(), std::move(textures.library));
    SceneUnit& building = scene.add_unit(lit_model(), 1, unit_x, unit_z);
    building.unit->flags |= OA_UNIT_FLAG_BUILDING;
    building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, draw::graphics_shading);
    scene.plan_unit(building);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    const auto lit = compare(drawn, processor, scene);
    print("lit building", lit);
    OA_CHECK(lit.drawn > 0);
    // The ramp's steep edges step more than a row a column, where the
    // card's centre sampling lands a pixel further than the processor's.
    OA_CHECK(lit.far_coverage <= steep_edge_pixels_allowed);
    // Textures use the table's snapped colours, including its bright rows.
    OA_CHECK(lit.far_colours == 0 || !card_samples_triangle_texels());
    if (lit.far_colours != 0)
        print_far(drawn, processor, scene);
    // Each face's texture in its own row alone, on the shade rows' pages:
    // the squares' three in their bright row, the ramp's in its dark one.
    OA_CHECK(card.stage.bright_pages().memory().frames == 0);
    OA_CHECK(card.stage.pages().memory().frames == 0);
    OA_CHECK(card.stage.shade_pages().memory().frames == 4);
    std::printf(
        "lit building: %u frames on the shade rows' pages, %u on the pages, %u on the bright "
        "pages\n",
        card.stage.shade_pages().memory().frames,
        card.stage.pages().memory().frames,
        card.stage.bright_pages().memory().frames
    );
    // The ramp's dark row leaves its texels under a tenth of their value.
    uint8_t darkest = 255;
    uint8_t brightest = 0;
    for (std::size_t i = 0; i < drawn.rgba.size(); i += 4)
        if (drawn.rgba[i + 3] == 255) {
            darkest = std::min(darkest, drawn.rgba[i]);
            brightest = std::max(brightest, drawn.rgba[i]);
        }
    OA_CHECK(darkest <= 12);
    OA_CHECK(brightest >= 128);
    // A flat square of a lit building takes the table's colour for its row:
    // the square's normal points down, which gives row 27.
    const int32_t row = oa::present::gpu_world::shade_row(0.0F, -1.0F, 0.0F, scene.renderer.policy);
    OA_CHECK(row == 27);
    SceneUnit& flat = scene.add_unit(square_model(), 2, unit_x, unit_z);
    flat.unit->flags |= OA_UNIT_FLAG_BUILDING;
    flat.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    scene.begin_frame(processor, draw::graphics_shading);
    scene.plan_unit(flat);
    scene.raster_processor(processor);
    const CardPicture shaded = card.raster(scene);
    check_exact("lit flat square", compare(shaded, processor, scene));
    const uint8_t* pixel = shaded.at(unit_x, unit_z);
    const uint8_t expected =
        scene.display.shade[static_cast<std::size_t>(row) * OA_PALETTE_COLORS + ink];
    OA_CHECK(pixel[0] == expected && expected != ink);
    // Shading off, the same building draws its colours as they are; its
    // image is built again, as the game builds every image again when the
    // option changes.
    flat.state = {};
    scene.begin_frame(processor, 0);
    scene.plan_unit(flat);
    scene.raster_processor(processor);
    const CardPicture unlit = card.raster(scene);
    check_exact("unlit flat square", compare(unlit, processor, scene));
    OA_CHECK(unlit.at(unit_x, unit_z)[0] == ink);
}

// A cloaked unit at half alpha: over an opaque canvas each pixel is the
// mean of the ink and the canvas, as the alpha table's entry is in a gray
// palette.
void test_cloaked() {
    Scene scene;
    SceneUnit& square = scene.add_unit(square_model(), 1, unit_x, unit_z);
    square.unit->state_flags |= draw::unit_state_cloaked;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    scene.raster_processor(processor);
    // Over a transparent canvas the unit reads back at half alpha.
    const CardPicture translucent = card.raster(scene);
    OA_CHECK(pixels_with_alpha(translucent, 255) == 0);
    const uint8_t* half = translucent.at(unit_x, unit_z);
    OA_CHECK(half[3] >= 126 && half[3] <= 129);
    const auto c = compare(translucent, processor, scene);
    OA_CHECK(c.shadowed == 16 * 16 && c.far_coverage == 0 && c.edge_coverage == 0);
    // Over an opaque gray canvas: the mean, within a level of the table's.
    constexpr uint8_t canvas_gray = 0xc8;
    full::SceneView view;
    view.width = card.canvas.width;
    view.height = card.canvas.height;
    card.canvas.clear(canvas_gray, canvas_gray, canvas_gray, 255);
    card.frame.reset();
    card.stage.emit_frame(scene.inputs(), view, card.executor, card.frame);
    OA_CHECK(card.stage.upload(card.executor));
    OA_CHECK(card.executor.execute(card.frame, card.canvas.target));
    const CardPicture blended = card.canvas.read();
    const uint8_t* pixel = blended.at(unit_x, unit_z);
    const int mean = (int{ink} + int{canvas_gray}) / 2;
    OA_CHECK(std::abs(int{pixel[0]} - mean) <= 1);
    // The processor's pixel is the table's entry for the two colours, not
    // the ink.
    OA_CHECK(processor.at(unit_x, unit_z)[0] != ink);
}

// A building under construction: the bands colour its polygons by their
// depth, and the outline is the processor's, the first and the last pixel
// of each row a primitive spans. Half built, both pictures take the band's
// colour inside; near the start of building the bands clear the square and
// leave its outline's two sides alone.
void test_nanoframe() {
    for (const float remaining : {0.5F, 0.9F, 0.99F}) {
        Scene scene;
        SceneUnit& site = scene.add_unit(square_model(), 1, unit_x, unit_z);
        site.unit->flags |= OA_UNIT_FLAG_BUILDING;
        site.unit->build_remaining = remaining;
        scene.tick = 7;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(site);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        const auto c = compare(drawn, processor, scene);
        std::array<char, 48> name{};
        std::snprintf(name.data(), name.size(), "nanoframe, %.2f left to build", remaining);
        check_exact(name.data(), c);
        OA_CHECK(c.same == c.drawn);
        const uint8_t* inside = drawn.at(unit_x, unit_z);
        if (remaining == 0.5F) {
            // Inside, the band's colour, from the nano ramp; the processor's too.
            OA_CHECK(inside[3] == 255 && inside[0] >= 0xa0 && inside[0] <= 0xaf);
            OA_CHECK(processor.at(unit_x, unit_z)[0] == inside[0]);
        } else {
            // The square cleared, and the outline down its two sides alone,
            // one pixel a row: no row across its top or bottom.
            OA_CHECK(inside[3] == 0);
            OA_CHECK(c.drawn == 2 * 2 * half_side);
            OA_CHECK(drawn.at(unit_x, unit_z - half_side)[3] == 0);
        }
        // The outline is drawn as quads of its own, past the square's one
        // polygon where the bands leave it.
        OA_CHECK(card.stage.counts().polygons == (remaining == 0.5F ? 1U : 0U));
        OA_CHECK(card.frame.indices.size() > 6);
    }
}

/// Sweeps flat previews toward each facing in the processor and Full renderers.
void test_directional_preview_scan() {
    for (const auto axis :
         {std::array{0.0F, 1.0F},
          std::array{1.0F, 0.0F},
          std::array{0.0F, -1.0F},
          std::array{-1.0F, 0.0F}}) {
        Scene scene;
        auto& site = scene.add_unit(square_model(), 1, unit_x, unit_z);
        site.unit->flags |= OA_UNIT_FLAG_BUILDING;
        site.unit->build_remaining = 1;
        site.state.build_bands = draw::BuildEffectBands{
            .below = draw::remap_clear,
            .band = draw::remap_clear,
            .above = draw::remap_clear,
            .outline = 0xa8,
            .scan = draw::BuildEffectScan{axis[0], axis[1], -4, -2, 250}
        };
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(site);
        scene.raster_processor(processor);
        const auto drawn = card.raster(scene);
        check_exact("directional preview", compare(drawn, processor, scene));
        int count = 0;
        for (int y = unit_z - half_side + 1; y < unit_z + half_side - 1; ++y)
            for (int x = unit_x - half_side + 1; x < unit_x + half_side - 1; ++x)
                if (drawn.at(x, y)[3] != 0 && drawn.at(x, y)[0] == 250)
                    ++count;
        OA_CHECK(count > 0);
    }
}

/// A nearer surface hides the sweep on a lower surface even without the preview fill.
void test_preview_scan_occlusion() {
    auto source = square_model();
    auto& object = source->objects.front();
    const auto count = static_cast<uint16_t>(object.vertices.size());
    const auto lower = object.vertices;
    for (auto vertex : lower) {
        vertex.y += 8 * unit;
        object.vertices.push_back(vertex);
    }
    auto upper = object.primitives.front();
    for (auto& index : upper.vertex_indices)
        index += count;
    object.primitives.push_back(upper);
    Scene scene;
    auto& site = scene.add_unit(source, 1, unit_x, unit_z);
    site.unit->flags |= OA_UNIT_FLAG_BUILDING;
    site.unit->build_remaining = 1;
    site.state.build_bands = draw::BuildEffectBands{
        .below = draw::remap_clear,
        .band = draw::remap_clear,
        .above = draw::remap_clear,
        .outline = 0xa8,
        .scan = draw::BuildEffectScan{0, 1, -4, -2, 250}
    };
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(site);
    scene.raster_processor(processor);
    const auto drawn = card.raster(scene);
    check_exact("preview sweep hidden by nearer surface", compare(drawn, processor, scene));
    OA_CHECK(drawn.at(unit_x, unit_z - 7)[0] == 250);
    OA_CHECK(drawn.at(unit_x, unit_z - 3)[3] == 0);
}

/// A closed box 12 pixels across and 24 tall swept east across its middle
/// and south over its south wall: the Full tier lights the strip where the
/// processor does, on the wall as on the top, each pixel at the ground
/// place its height puts it, and so down the wall's 12 rows to its foot.
void test_preview_scan_tall_model() {
    constexpr int32_t half = 6;
    constexpr int32_t tall = 24;
    auto source = std::make_shared<Model>();
    Object object;
    object.vertices = {
        {-half * unit, 0, -half * unit},
        {half * unit, 0, -half * unit},
        {half * unit, 0, half * unit},
        {-half * unit, 0, half * unit},
        {-half * unit, tall * unit, -half * unit},
        {half * unit, tall * unit, -half * unit},
        {half * unit, tall * unit, half * unit},
        {-half * unit, tall * unit, half * unit}
    };
    constexpr std::array<std::array<uint16_t, 4>, 6> faces{
        {{0, 1, 2, 3}, {4, 7, 6, 5}, {0, 4, 5, 1}, {3, 2, 6, 7}, {0, 3, 7, 4}, {1, 5, 6, 2}}
    };
    for (const auto& corners : faces)
        object.primitives.push_back(
            primitive(std::vector<uint16_t>(corners.begin(), corners.end()), ink, nullptr)
        );
    source->objects.push_back(object);

    struct Sweep {
        std::array<float, 2> axis;
        float low;
        float high;
    };

    for (const auto& [axis, low, high] :
         {Sweep{{1.0F, 0.0F}, -1, 1}, Sweep{{0.0F, 1.0F}, half - 1, half + 1}}) {
        Scene scene;
        auto& site = scene.add_unit(source, 1, unit_x, unit_z);
        site.unit->flags |= OA_UNIT_FLAG_BUILDING;
        site.unit->build_remaining = 1;
        site.state.build_bands = draw::BuildEffectBands{
            .below = draw::remap_clear,
            .band = draw::remap_clear,
            .above = draw::remap_clear,
            .outline = 0xa8,
            .scan = draw::BuildEffectScan{axis[0], axis[1], low, high, 250}
        };
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(site);
        scene.raster_processor(processor);
        const auto drawn = card.raster(scene);
        check_exact("preview sweep over a tall model", compare(drawn, processor, scene));
        // The wall's foot is on the row of the box's south side; its top
        // half its height, 12 rows, higher, where the top's south edge is.
        int lowest_row = 0;
        for (int y = 0; y < frame_height; ++y)
            for (int x = 0; x < frame_width; ++x)
                if (drawn.at(x, y)[3] != 0 && drawn.at(x, y)[0] == 250)
                    lowest_row = y;
        OA_CHECK(lowest_row >= unit_z + half - 2);
        OA_CHECK(lowest_row <= unit_z + half);
    }
}

// A nanoframe barely begun in a view zoomed out to a sixth: its outline's
// runs span a sixth of a screen pixel, and are drawn a screen pixel across
// and down, so that both of its sides still show on screen, with the
// square cleared between them.
void test_nanoframe_zoomed_out() {
    constexpr float zoom = 1.0F / 6.0F;
    Scene scene;
    SceneUnit& site = scene.add_unit(square_model(), 1, unit_x, unit_z);
    site.unit->flags |= OA_UNIT_FLAG_BUILDING;
    site.unit->build_remaining = 0.99F;
    scene.tick = 7;
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(site);
    Card card(scene, zoom);
    const CardPicture drawn = card.raster(scene, zoom);
    const auto middle_x = static_cast<uint32_t>(static_cast<float>(unit_x) * zoom);
    const auto middle_y = static_cast<uint32_t>(static_cast<float>(unit_z) * zoom);
    uint32_t left = 0;
    uint32_t right = 0;
    for (uint32_t y = 0; y < drawn.height; ++y)
        for (uint32_t x = 0; x < drawn.width; ++x)
            if (drawn.at(x, y)[3] != 0)
                ++(x < middle_x ? left : right);
    std::printf(
        "nanoframe barely begun at zoom 1/6: %u pixels left of its middle, %u right\n", left, right
    );
    OA_CHECK(left > 0 && right > 0);
    OA_CHECK(drawn.at(middle_x, middle_y)[3] == 0);
}

// The nanoframe's pulse in a view zoomed out, its clock lagging behind the
// match's tick: both pictures take the colours of the pulse's tick, the
// tick less the lag, the same as a frame at that tick with no lag.
void test_nanoframe_pulse_lag() {
    const auto inside_colour = [](uint32_t tick, uint32_t lag) {
        Scene scene;
        SceneUnit& site = scene.add_unit(square_model(), 1, unit_x, unit_z);
        site.unit->flags |= OA_UNIT_FLAG_BUILDING;
        site.unit->build_remaining = 0.5F;
        scene.tick = tick;
        scene.build_pulse_lag = lag;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(site);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        const uint8_t* inside = drawn.at(unit_x, unit_z);
        OA_CHECK(inside[3] == 255 && processor.at(unit_x, unit_z)[0] == inside[0]);
        return inside[0];
    };
    OA_CHECK(inside_colour(907, 900) == inside_colour(7, 0));
    OA_CHECK(inside_colour(7, 0) != inside_colour(13, 0));
}

// A mobile unit under construction whose moving pieces wait for it to be
// built, as a building's do: the bands colour it as they colour a
// building, in both pictures; without the rule it is drawn whole.
void test_mobile_nanoframe_once_built() {
    for (const bool once_built : {false, true}) {
        Scene scene;
        SceneUnit& mobile = scene.add_unit(square_model(), 1, unit_x, unit_z);
        mobile.unit->build_remaining = 0.5F;
        scene.tick = 7;
        scene.renderer.moving_pieces_once_built = once_built;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(mobile);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        const auto c = compare(drawn, processor, scene);
        print(once_built ? "mobile nanoframe once built" : "mobile unit unfinished", c);
        OA_CHECK(c.drawn > 0 && c.far_coverage == 0 && c.far_colours == 0);
        const uint8_t* inside = drawn.at(unit_x, unit_z);
        OA_CHECK(inside[3] == 255 && processor.at(unit_x, unit_z)[0] == inside[0]);
        const bool banded = inside[0] >= 0xa0 && inside[0] <= 0xaf;
        OA_CHECK(banded == once_built);
    }
}

// With Underwater shimmer at 0%, the viewer's own unit under the water line
// is halved and lifted towards blue, as 3.1c's blue table tints it, and
// another player's is not drawn at all.
void test_underwater() {
    Scene scene;
    scene.world->game.sea_level = 10;
    scene.world->game.viewpoint_player = 0;
    SceneUnit& own = scene.add_unit(square_model(), 1, unit_x, unit_z);
    own.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    own.unit->owner_index = 0;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(own);
    scene.raster_processor(processor);
    const CardPicture tinted = card.raster(scene);
    // The gray palette's nearest entry to the halved and lifted colour is
    // a gray, so the colours differ by design; the coverage holds.
    const auto c = compare(tinted, processor, scene);
    print("underwater, own", c);
    OA_CHECK(c.drawn == 16 * 16 && c.far_coverage == 0 && c.edge_coverage == 0);
    const uint8_t* pixel = tinted.at(unit_x, unit_z);
    OA_CHECK(pixel[3] == 255);
    OA_CHECK(std::abs(int{pixel[0]} - ink / 2) <= 2);
    OA_CHECK(std::abs(int{pixel[1]} - ink / 2) <= 2);
    OA_CHECK(std::abs(int{pixel[2]} - (ink / 2 + 0x32)) <= 2);
    // The processor's pixel is tinted too: not the ink.
    OA_CHECK(processor.at(unit_x, unit_z)[0] != ink);
    // Another player's unit under the line is not drawn by either.
    SceneUnit& other = scene.add_unit(square_model(), 2, unit_x, unit_z);
    other.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    other.unit->owner_index = 1;
    scene.begin_frame(processor, 0);
    scene.plan_unit(other);
    scene.raster_processor(processor);
    const CardPicture hidden = card.raster(scene);
    OA_CHECK(pixels_drawn(processor, scene.key) == 0);
    OA_CHECK(pixels_with_alpha(hidden, 0) == hidden.rgba.size() / 4);
    // Above the line both draw the unit whole.
    other.unit->position.y = 20 * unit;
    scene.begin_frame(processor, 0);
    scene.plan_unit(other);
    scene.raster_processor(processor);
    check_exact("above the water", compare(card.raster(scene), processor, scene));
}

/// Every submerged piece receives water shading, while the dry upper piece stays exact.
void test_water_shimmer() {
    Scene scene;
    scene.world->game.sea_level = 10;
    SceneUnit& own = scene.add_unit(stacked_model(), 1, unit_x, unit_z);
    own.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    own.unit->owner_index = 0;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(own);
    const auto classic = card.raster(scene);
    scene.water_shimmer = 1;
    const auto wet = card.raster(scene);
    const auto frozen = card.raster(scene);
    OA_CHECK(wet.rgba == frozen.rgba);
    OA_CHECK(wet.rgba != classic.rgba);
    // Top square is at height 12, above sea level 10.
    for (int channel = 0; channel < 4; ++channel)
        OA_CHECK(wet.at(unit_x, unit_z - 6)[channel] == classic.at(unit_x, unit_z - 6)[channel]);
    scene.water_shimmer = 0;
    OA_CHECK(card.raster(scene).rgba == classic.rgba);
}

/// A sloping face crosses sea level. With Underwater shimmer at 0% Full
/// draws it as 3.1c does, tinted whole as the game's depth rule finds its
/// polygon under water; above 0% the shading follows the physical height,
/// so the face's dry end stays as it is drawn out of the water.
void test_partial_water_model() {
    Scene scene;
    SceneUnit& own = scene.add_unit(resting_model(), 1, unit_x, unit_z);
    own.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(own);
    const auto dry = card.raster(scene);
    scene.world->game.sea_level = 8;
    scene.begin_frame(processor, 0);
    scene.plan_unit(own);
    const auto disabled = card.raster(scene);
    for (const int32_t down : {10, 30}) {
        const uint8_t* plain = dry.at(unit_x, unit_z + down);
        const uint8_t* tinted = disabled.at(unit_x, unit_z + down);
        OA_CHECK(plain[3] == 255 && tinted[3] == 255);
        OA_CHECK(std::abs(int{tinted[0]} - plain[0] / 2) <= 2);
        OA_CHECK(std::abs(int{tinted[1]} - plain[1] / 2) <= 2);
        OA_CHECK(std::abs(int{tinted[2]} - (plain[2] / 2 + 0x32)) <= 2);
    }
    scene.water_shimmer = 1;
    const auto enabled = card.raster(scene);
    const auto* dry_tip = dry.at(unit_x, unit_z + 30);
    for (int channel = 0; channel < 4; ++channel)
        OA_CHECK(enabled.at(unit_x, unit_z + 30)[channel] == dry_tip[channel]);
    const auto* wet_foot = dry.at(unit_x, unit_z + 10);
    OA_CHECK(enabled.at(unit_x, unit_z + 10)[0] != wet_foot[0]);
}

/// Asked for them, the stage keeps beside the frame's vertices the world
/// height each of a unit's polygons draws it at, NaN for the rest, and
/// draws the same picture: the square four units up and the panel from
/// four to twelve.
void test_vertex_heights() {
    Scene scene;
    SceneUnit& own = scene.add_unit(resting_model(), 1, unit_x, unit_z);
    own.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(own);
    const auto plain = card.raster(scene);
    OA_CHECK(!card.frame.vertices.empty());
    std::vector<float> heights;
    for (const float shimmer : {0.0F, 1.0F}) {
        scene.water_shimmer = shimmer;
        scene.vertex_heights = &heights;
        heights.clear();
        const auto measured = card.raster(scene);
        if (shimmer == 0)
            OA_CHECK(measured.rgba == plain.rgba);
        OA_CHECK(!heights.empty() && heights.size() <= card.frame.vertices.size());
        float lowest = 100, highest = -100;
        for (const float height : heights)
            if (std::isfinite(height)) {
                lowest = std::min(lowest, height);
                highest = std::max(highest, height);
            }
        OA_CHECK(std::abs(lowest - 4) < 0.01F);
        OA_CHECK(highest > 8 && highest < 12.01F);
        scene.vertex_heights = nullptr;
    }
}

/// A face crossing the sea is cut before shading, so its dry half cannot inherit tint.
void test_waterline_face_split() {
    namespace water = oa::app::renderer_water_shading;
    const std::array<card::Vertex, 3> face{
        {{.x = -12, .y = 0, .colour = {0.5F, 0.5F, 0.5F, 1}},
         {.x = 12, .y = 0, .colour = {0.5F, 0.5F, 0.5F, 1}},
         {.x = 12, .y = 20, .colour = {0.5F, 0.5F, 0.5F, 1}}}
    };
    constexpr std::array<card::Index, 3> source{0, 1, 2};
    std::vector<card::Vertex> vertices;
    std::vector<card::Index> indices;
    water::split(
        face,
        source,
        vertices,
        indices,
        [](const card::Vertex& vertex) { return vertex.x; },
        [](card::Vertex& vertex, float depth) { vertex.colour.blue += depth / 100; }
    );
    bool sea_edge = false, wet = false;
    for (const auto& vertex : vertices) {
        OA_CHECK(vertex.x >= -12 && vertex.x <= 12 && vertex.y >= 0 && vertex.y <= 20);
        if (vertex.x <= 0)
            OA_CHECK(vertex.colour.blue == 0.5F);
        if (vertex.x == 0)
            sea_edge = true;
        if (vertex.x > 0)
            wet = wet || vertex.colour.blue > 0.5F;
    }
    OA_CHECK(sea_edge && wet);
    for (std::size_t i = 0; i < indices.size(); i += 3) {
        float low = 100, high = -100;
        for (std::size_t k = 0; k < 3; ++k) {
            low = std::min(low, vertices[indices[i + k]].x);
            high = std::max(high, vertices[indices[i + k]].x);
        }
        OA_CHECK(low >= 0 || high <= 0);
    }
    OA_CHECK(indices.size() <= 3 * 24);
    water::split(
        face,
        source,
        vertices,
        indices,
        [](const card::Vertex&) { return 0.0F; },
        [](card::Vertex&, float) { OA_CHECK(false); }
    );
    OA_CHECK(indices.size() == 3 && vertices.size() == 3);
    auto dry = face[0];
    water::apply(dry, 1, 2, -1, 1, 1, 1);
    OA_CHECK(dry.x == face[0].x && dry.colour.blue == face[0].colour.blue);
}

/// Deep submerged geometry stays darker and cooler even at a caustic peak.
void test_water_attenuation_and_contact() {
    namespace water = oa::app::renderer_water_shading;
    for (int frame = 0; frame < 40; ++frame) {
        card::Vertex dry;
        dry.colour = {0.5F, 0.5F, 0.5F, 1};
        auto deep = dry;
        water::apply(deep, 12, 19, 64, frame / 10.0, 1, 1);
        OA_CHECK(deep.colour.red < dry.colour.red);
        OA_CHECK(deep.colour.green < dry.colour.green);
        OA_CHECK(deep.colour.blue < dry.colour.blue);
        OA_CHECK(deep.colour.blue > deep.colour.red);
        card::Vertex dark;
        dark.colour = {0.05F, 0.05F, 0.05F, 1};
        water::apply(dark, 12, 19, 64, frame / 10.0, 1, 1);
        OA_CHECK(dark.colour.red >= 0.02F && dark.colour.blue > 0.03F);
        water::apply(dry, 12, 19, -0.1F, frame / 10.0, 2, 1);
        OA_CHECK(dry.colour.red == 0.5F && dry.colour.blue == 0.5F);
        OA_CHECK(dry.x == 0 && dry.y == 0);
    }
    card::Vertex contact, below, above;
    contact.colour = below.colour = above.colour = {0, 0, 0, 1};
    water::apply(contact, 0, 0, 0.75F, 0, 1, 1);
    water::apply(below, 0, 0, 2, 0, 1, 1);
    water::apply(above, 0, 0, 0, 0, 1, 1);
    OA_CHECK(contact.colour.blue > 0.15F);
    OA_CHECK(below.colour.blue == 0 && above.colour.blue == 0);
    OA_CHECK(contact.colour.alpha == 1);
}

// A digger's polygons below the ground are clipped on both sides.
void test_digger() {
    Scene scene;
    scene.world->unit_defs[1].flags = OA_UNIT_DEF_FLAG_DIGGER;
    SceneUnit& digger = scene.add_unit(digger_model(), 1, unit_x, unit_z);
    digger.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(digger);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_exact("digger", compare(drawn, processor, scene));
    // Only the square above the ground shows, lifted four rows: 16 by 16
    // pixels of its ink.
    OA_CHECK(pixels_with_alpha(drawn, 255) == 16 * 16);
    OA_CHECK(drawn.at(unit_x, unit_z - 4)[0] == second_ink);
}

// A polygon of the image key clears what it covers of the unit's picture
// under it, so the ground shows there, from an image with a depth plane and
// without one; nothing of the key's colour is drawn.
void test_clearing() {
    for (const bool depth_plane : {true, false}) {
        Scene scene;
        SceneUnit& cleared = scene.add_unit(cleared_model(), 1, unit_x, unit_z);
        if (depth_plane)
            cleared.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(cleared);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        check_exact(
            depth_plane ? "cleared, with a depth plane" : "cleared",
            compare(drawn, processor, scene)
        );
        // Under the key's polygon, beside the higher square: clear.
        OA_CHECK(!drawn_by_processor(processor.at(unit_x - 6, unit_z - 5), scene.key));
        OA_CHECK(drawn.at(unit_x - 6, unit_z - 5)[3] == 0);
        // The square at the ground south of the key's polygon, and the
        // higher square over the key's.
        OA_CHECK(drawn.at(unit_x, unit_z + 4)[0] == ink);
        OA_CHECK(drawn.at(unit_x, unit_z - 6)[0] == second_ink);
        std::size_t key_coloured = 0;
        for (std::size_t i = 0; i + 3 < drawn.rgba.size(); i += 4)
            if (drawn.rgba[i + 3] != 0 && drawn.rgba[i] == draw::image_key)
                ++key_coloured;
        OA_CHECK(key_coloured == 0);
    }
}

// A strip of the image key over a row of three squares: each square's
// northern half cleared, as the processor's picture leaves it, the strip's
// region found once for the three.
void test_clearing_found_once() {
    for (const bool depth_plane : {true, false}) {
        Scene scene;
        SceneUnit& row = scene.add_unit(cleared_row_model(), 1, unit_x, unit_z);
        if (depth_plane)
            row.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(row);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        check_exact(
            depth_plane ? "a row cleared, with a depth plane" : "a row cleared",
            compare(drawn, processor, scene)
        );
        for (const int32_t x : {unit_x - 8, unit_x, unit_x + 8}) {
            OA_CHECK(drawn.at(x, unit_z - 3)[3] == 0);
            OA_CHECK(drawn.at(x, unit_z + 2)[3] == 255);
        }
        OA_CHECK(card.stage.counts().cleared_regions == 1);
    }
}

// A square parted by a strip of the image key, with a smaller square of the
// key over one half: the picture is the processor's, and the half apart from
// the smaller square is drawn whole, two triangles, where cutting it along
// the lines of the smaller square's edges would part it again. The other
// half keeps the four parts round the smaller square, two triangles each.
void test_clearing_apart() {
    for (const bool depth_plane : {true, false}) {
        Scene scene;
        SceneUnit& parted = scene.add_unit(parted_cleared_model(), 1, unit_x, unit_z);
        if (depth_plane)
            parted.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        Card card(scene);
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(parted);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        check_exact(
            depth_plane ? "parted, with a depth plane" : "parted", compare(drawn, processor, scene)
        );
        // Under the strip, clear; beside it, the square.
        OA_CHECK(drawn.at(unit_x, unit_z)[3] == 0);
        OA_CHECK(drawn.at(unit_x - 5, unit_z - 5)[0] == ink);
        OA_CHECK(drawn.at(unit_x + 5, unit_z - 5)[0] == ink);
        constexpr std::size_t whole_half = 2;
        constexpr std::size_t parts_round = 4 * 2;
        std::printf(
            "parted%s: %zu triangles, %llu regions cleared\n",
            depth_plane ? ", with a depth plane" : "",
            card.frame.indices.size() / 3,
            static_cast<unsigned long long>(card.stage.counts().cleared_regions)
        );
        OA_CHECK(card.frame.indices.size() == 3 * (whole_half + parts_round));
        OA_CHECK(card.stage.counts().cleared_regions == 2);
    }
}

// A carried unit: composed into its carrier's depth image at its offset,
// its height over the carrier lifting it and ordering it in the plane; and
// drawn flat over a carrier without a depth plane.
void test_carried() {
    Scene scene;
    SceneUnit& carrier = scene.add_unit(square_model(), 1, unit_x, unit_z);
    carrier.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    SceneUnit& cargo = scene.add_unit(square_model(second_ink), 2, unit_x + 4, unit_z);
    cargo.unit->position.y = 6 * unit;
    cargo.unit->attach_parent = oa::oa_ref_from_index(1);
    carrier.unit->attach_first_child = oa::oa_ref_from_index(2);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(carrier);
    scene.plan_unit(cargo);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_exact("carried", compare(drawn, processor, scene));
    OA_CHECK(card.stage.counts().carried == 1);
    // The cargo, higher, shows over the carrier where they overlap.
    OA_CHECK(drawn.at(unit_x + 4, unit_z - 3)[0] == second_ink);
    // A plain carrier draws its cargo flat over itself.
    carrier.unit->flags2 = 0;
    carrier.state = {};
    scene.begin_frame(processor, 0);
    scene.plan_unit(carrier);
    scene.plan_unit(cargo);
    scene.raster_processor(processor);
    check_exact("carried by a plain carrier", compare(card.raster(scene), processor, scene));
}

// Shadows: a vehicle's silhouette and a building's sheared one, into the
// shadow target composed at half darkness, falling where the processor's
// fall; and straight into the frame where the target cannot be made.
void test_shadows() {
    Scene scene;
    SceneUnit& vehicle = scene.add_unit(square_model(), 1, unit_x, unit_z);
    vehicle.unit->position.y = 4 * unit;
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, flags);
    scene.plan_unit(vehicle);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    const auto c = compare(drawn, processor, scene);
    print("vehicle shadow", c);
    OA_CHECK(c.far_colours == 0 && c.far_coverage == 0);
    OA_CHECK(card.stage.shadows_through_target());
    OA_CHECK(card.stage.counts().shadows == 1);
    OA_CHECK(card.stage.counts().target_creations == 1);
    // The silhouette lies five pixels right of the body and at the ground,
    // two rows below the lifted body: a half-dark pixel at its right edge,
    // in its last row.
    const uint32_t shade_x = unit_x + half_side + 4;
    const uint32_t shade_y = unit_z + half_side - 2;
    const uint8_t* shade = drawn.at(shade_x, shade_y);
    OA_CHECK(shade[3] >= 126 && shade[3] <= 129);
    OA_CHECK(shade[0] == 0);
    OA_CHECK(drawn_by_processor(processor.at(shade_x, shade_y), scene.key));
    bool resolved = false;
    for (const card::Batch& batch : card.frame.batches)
        if (batch.operation == card::Operation::resolve) {
            resolved = true;
            OA_CHECK(batch.blend == card::Blend::alpha_premultiplied);
            OA_CHECK(batch.destination.width == card.canvas.width);
        }
    OA_CHECK(resolved);
    // A second frame makes no second target.
    scene.begin_frame(processor, flags);
    scene.plan_unit(vehicle);
    scene.raster_processor(processor);
    std::ignore = card.raster(scene);
    OA_CHECK(card.stage.counts().target_creations == 1);
    // A building casts its cached pieces sheared by a quarter of their height.
    SceneUnit& tower = scene.add_unit(turret_model(), 2, unit_x, unit_z);
    tower.unit->flags |= OA_UNIT_FLAG_BUILDING;
    scene.begin_frame(processor, flags);
    scene.plan_unit(tower);
    scene.raster_processor(processor);
    const CardPicture sheared = card.raster(scene);
    const auto b = compare(sheared, processor, scene);
    print("building shadow", b);
    OA_CHECK(b.far_colours == 0 && b.far_coverage == 0);
    OA_CHECK(card.stage.counts().shadows == 4);
    // Shadows off, none is cast.
    scene.begin_frame(processor, 0);
    scene.plan_unit(vehicle);
    scene.raster_processor(processor);
    const CardPicture plain = card.raster(scene);
    OA_CHECK(pixels_with_alpha(plain, 255) + pixels_with_alpha(plain, 0) == plain.rgba.size() / 4);
    OA_CHECK(card.stage.counts().shadows == 4);
    // Where the target exceeds the texture limit, the shadows go straight
    // into the frame.
    Scene wide;
    wide.width = 1100;
    wide.height = 64;
    SceneUnit& lone = wide.add_unit(square_model(), 1, unit_x, 40);
    lone.unit->position.y = 4 * unit;
    Card limited(wide, 1.0F, 1024);
    ProcessorPicture wide_processor;
    wide.begin_frame(wide_processor, flags);
    wide.plan_unit(lone);
    wide.raster_processor(wide_processor);
    const CardPicture direct = limited.raster(wide);
    OA_CHECK(!limited.stage.shadows_through_target());
    OA_CHECK(!limited.stage.error().empty());
    const auto d = compare(direct, wide_processor, wide);
    print("shadow without a target", d);
    OA_CHECK(d.far_colours == 0 && d.far_coverage == 0 && d.shadowed > 0);
}

// Aircraft shadows: low and high, over land, a plateau and water, the
// processor's shadow at the processor's place and at the game's darkness,
// and past it only a soft edge a few pixels wide, a little wider high up;
// stable poses reuse their uploads, and a landed aircraft's shadow is the
// processor's.
void test_aircraft_shadows() {
    Scene scene;
    SceneUnit& aircraft = scene.add_unit(square_model(), 1, unit_x, 128);
    scene.world->unit_defs[1].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Card card(scene);
    ProcessorPicture processor;

    /// What the card draws of an aircraft's shadow against the processor.
    struct Shadow {
        std::size_t matched{};   ///< the processor's shadow pixels the card shades as dark
        std::size_t wrong{};     ///< the processor's shadow pixels the card shades otherwise
        std::size_t edge{};      ///< the card's shadow pixels past the processor's shadow
        std::size_t dark_edge{}; ///< of them, as dark as the shadow itself
        int reach{};             ///< the farthest of them from the processor's shadow, in pixels
    };

    const auto render = [&](int altitude, int ground, int sea) {
        scene.ground = ground;
        scene.world->game.sea_level = static_cast<uint8_t>(sea);
        aircraft.unit->position.y = (std::max(ground, sea) + altitude) * unit;
        scene.begin_frame(processor, flags);
        scene.plan_unit(aircraft);
        scene.raster_processor(processor);
        const CardPicture drawn = card.raster(scene);
        // The processor's shadow: what it draws where the card draws no body.
        const auto shaded = [&](int x, int y) {
            if (x < 0 || y < 0 || x >= frame_width || y >= frame_height)
                return false;
            const auto ux = static_cast<uint32_t>(x), uy = static_cast<uint32_t>(y);
            return drawn_by_processor(processor.at(ux, uy), scene.key) &&
                   drawn.at(ux, uy)[3] != 255;
        };
        constexpr int farthest = 8;
        Shadow result;
        for (int y = 0; y < frame_height; ++y)
            for (int x = 0; x < frame_width; ++x) {
                const uint8_t* pixel = drawn.at(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
                const bool black = pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0;
                if (shaded(x, y)) {
                    if (black && pixel[3] >= 126 && pixel[3] <= 129)
                        ++result.matched;
                    else
                        ++result.wrong;
                    continue;
                }
                if (!black || pixel[3] == 0 || pixel[3] == 255)
                    continue;
                ++result.edge;
                result.dark_edge += pixel[3] >= 126;
                int distance = farthest + 1;
                for (int dy = -farthest; dy <= farthest; ++dy)
                    for (int dx = -farthest; dx <= farthest; ++dx)
                        if (shaded(x + dx, y + dy))
                            distance = std::min(distance, std::max(std::abs(dx), std::abs(dy)));
                result.reach = std::max(result.reach, distance);
            }
        return result;
    };
    const auto check_soft = [](const char* what, const Shadow& shadow, int reach) {
        std::printf(
            "%s: matched %zu, wrong %zu, edge %zu, dark edge %zu, reach %d\n",
            what,
            shadow.matched,
            shadow.wrong,
            shadow.edge,
            shadow.dark_edge,
            shadow.reach
        );
        OA_CHECK(shadow.matched > 0 && shadow.wrong == 0);
        OA_CHECK(shadow.edge > 0 && shadow.dark_edge == 0);
        OA_CHECK(shadow.reach <= reach);
    };
    // Low, the edge fades over two pixels; at cruise height, over four.
    const auto low = render(48, 0, 0);
    check_soft("aircraft shadow low", low, 2);
    const auto high = render(192, 0, 0);
    check_soft("aircraft shadow high", high, 4);
    OA_CHECK(high.matched == low.matched);
    OA_CHECK(high.edge > low.edge);
    std::size_t shadow_indices = 0;
    for (const auto& batch : card.frame.batches)
        if (batch.operation == card::Operation::draw && batch.target != card::TargetHandle{})
            shadow_indices += batch.index_count;
    OA_CHECK(shadow_indices == 6);
    const auto uploads = card.stage.counts().page_uploads;
    const auto again = render(192, 0, 0);
    OA_CHECK(card.stage.counts().page_uploads == uploads);
    OA_CHECK(again.matched == high.matched && again.edge == high.edge);
    // Over a plateau and over water the shadow lies where the processor's
    // does: at the ground's place, the bed's under the water.
    const auto plateau = render(192, 32, 0);
    check_soft("aircraft shadow over a plateau", plateau, 4);
    OA_CHECK(plateau.matched == high.matched && plateau.edge == high.edge);
    const auto water = render(192, 0, 32);
    check_soft("aircraft shadow over water", water, 4);
    OA_CHECK(water.matched == high.matched && water.edge == high.edge);
    std::ignore = render(0, 0, 0);
    const auto grounded = compare(card.raster(scene), processor, scene);
    OA_CHECK(grounded.far_colours == 0 && grounded.far_coverage == 0);
}

// New unit shadows off: each model casts the processor's own shadow with
// its draw, at the game's darkness. A vehicle's silhouette, a building's
// sheared one and an aircraft's at cruise height shade exactly the pixels
// the processor's shade, the aircraft's with no soft edge, where New unit
// shadows gives it one; a unit drawn after another casts its shadow over
// that unit's body, as the processor's does, where New unit shadows lays
// every shadow under every unit; and two units that cast the same
// silhouette share one frame on the pages.
void test_game_shadows() {
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;

    /// What the card shades of a frame against the processor.
    struct Shading {
        std::size_t matched{}; ///< pixels both shade, the card at the game's darkness
        std::size_t apart{};   ///< pixels one shades and the other does not, or not as dark
    };

    const auto shading =
        [](const CardPicture& drawn, const ProcessorPicture& processor, const Scene& scene) {
            Shading result;
            for (uint32_t y = 0; y < drawn.height; ++y)
                for (uint32_t x = 0; x < drawn.width; ++x) {
                    const uint8_t* pixel = drawn.at(x, y);
                    // The processor's shadow: what it draws where the card draws
                    // no body; the card's, its pixels between clear and opaque.
                    const bool by_processor =
                        drawn_by_processor(processor.at(x, y), scene.key) && pixel[3] != 255;
                    const bool by_card = pixel[3] != 0 && pixel[3] != 255;
                    const bool half_dark = pixel[0] == 0 && pixel[1] == 0 && pixel[2] == 0 &&
                                           pixel[3] >= 126 && pixel[3] <= 129;
                    if (by_processor && half_dark)
                        ++result.matched;
                    else if (by_processor || by_card)
                        ++result.apart;
                }
            return result;
        };
    Scene scene;
    scene.world->unit_defs[2].flags = OA_UNIT_DEF_FLAG_CAN_FLY;
    SceneUnit& vehicle = scene.add_unit(square_model(), 1, 40, 40);
    vehicle.unit->position.y = 4 * unit;
    SceneUnit& tower = scene.add_unit(turret_model(), 2, 112, 40);
    tower.unit->flags |= OA_UNIT_FLAG_BUILDING;
    SceneUnit& aircraft = scene.add_unit(square_model(), 3, 80, 112);
    aircraft.unit->def = oa::oa_ref_from_index(2);
    aircraft.unit->type_index = 2;
    aircraft.unit->position.y = 160 * unit;
    Card card(scene);
    ProcessorPicture processor;
    const auto frame = [&](bool new_shadows) {
        scene.new_unit_shadows = new_shadows;
        scene.begin_frame(processor, flags);
        scene.plan_unit(vehicle);
        scene.plan_unit(tower);
        scene.plan_unit(aircraft);
        scene.raster_processor(processor);
        return card.raster(scene);
    };
    const uint64_t shadows_before = card.stage.counts().shadows;
    const Shading game = shading(frame(false), processor, scene);
    const uint64_t cast = card.stage.counts().shadows - shadows_before;
    const Shading layered = shading(frame(true), processor, scene);
    std::printf(
        "game shadows: matched %zu, apart %zu, %llu cast; new shadows: matched %zu, apart %zu\n",
        game.matched,
        game.apart,
        static_cast<unsigned long long>(cast),
        layered.matched,
        layered.apart
    );
    OA_CHECK(game.matched > 0 && game.apart == 0);
    OA_CHECK(cast == 3);
    // The aircraft's soft edge shades past the processor's shadow.
    OA_CHECK(layered.matched == game.matched && layered.apart > 0);

    // A second square drawn after the first, its shadow over the first's
    // body: the processor darkens that body, and so does the card with New
    // unit shadows off; with them on the body is drawn over its shadow.
    Scene order;
    SceneUnit& first = order.add_unit(square_model(), 1, 60, 60);
    SceneUnit& second = order.add_unit(square_model(second_ink), 2, 52, 64);
    Card ordered(order);
    ProcessorPicture by_processor;
    const auto ordered_frame = [&](bool new_shadows) {
        order.new_unit_shadows = new_shadows;
        order.begin_frame(by_processor, flags);
        order.plan_unit(first);
        order.plan_unit(second);
        order.raster_processor(by_processor);
        return ordered.raster(order);
    };
    // A pixel of the first square's body under the second's shadow, past
    // the second's body.
    constexpr uint32_t under_x = 63;
    constexpr uint32_t under_y = 60;
    const uint64_t placed = ordered.stage.counts().frames_placed;
    const CardPicture own = ordered_frame(false);
    // The two squares, of one shape and pose, cast one silhouette: one
    // frame on the pages for both.
    OA_CHECK(ordered.stage.counts().frames_placed == placed + 1);
    const auto c = compare(own, by_processor, order);
    print("a shadow over the unit drawn before it", c);
    OA_CHECK(c.far_colours == 0 && c.far_coverage == 0 && c.phase == 0);
    const uint8_t* darkened = own.at(under_x, under_y);
    const uint8_t* expected = by_processor.at(under_x, under_y);
    OA_CHECK(darkened[3] == 255 && expected[0] < ink);
    OA_CHECK(std::abs(int{darkened[0]} - int{expected[0]}) <= 1);
    const CardPicture laid = ordered_frame(true);
    OA_CHECK(laid.at(under_x, under_y)[0] == ink && laid.at(under_x, under_y)[3] == 255);
}

// New unit shadows over what the list draws before its ground pass
// (WorldDrawList::ground_pass_start), as a 3D feature lying on the ground
// is: a square drawn there, and a second drawn after the ground pass
// begins, whose shadow falls over the first's body. The first casts the
// processor's own shadow with its draw, none of it in the shadow target,
// and the second's shadow, laid after the first is drawn, darkens the
// first's body as the processor's does: the card's frame is the
// processor's, and the first's body as dark as with New unit shadows off.
void test_shadows_over_ground_pass() {
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Scene order;
    SceneUnit& lying = order.add_unit(square_model(), 1, 60, 60);
    SceneUnit& standing = order.add_unit(square_model(second_ink), 2, 52, 64);
    Card card(order);
    ProcessorPicture processor;
    const auto frame = [&](bool new_shadows) {
        order.new_unit_shadows = new_shadows;
        order.begin_frame(processor, flags);
        order.plan_unit(lying);
        order.list.ground_pass_start = order.list.draws.size();
        order.plan_unit(standing);
        order.raster_processor(processor);
        return card.raster(order);
    };
    // A pixel of the first square's body under the second's shadow, past
    // the second's body (test_game_shadows).
    constexpr uint32_t under_x = 63;
    constexpr uint32_t under_y = 60;
    const uint64_t shadows_before = card.stage.counts().shadows;
    const CardPicture laid = frame(true);
    // The first's game shadow and the second's silhouette.
    OA_CHECK(card.stage.counts().shadows - shadows_before == 2);
    const auto c = compare(laid, processor, order);
    print("new shadows over the draws before the ground pass", c);
    OA_CHECK(c.far_colours == 0 && c.far_coverage == 0 && c.phase == 0);
    const uint8_t* darkened = laid.at(under_x, under_y);
    const uint8_t* expected = processor.at(under_x, under_y);
    OA_CHECK(darkened[3] == 255 && expected[0] < ink);
    OA_CHECK(std::abs(int{darkened[0]} - int{expected[0]}) <= 1);
    // With New unit shadows off the first's body is darkened alike.
    const CardPicture own = frame(false);
    OA_CHECK(std::abs(int{own.at(under_x, under_y)[0]} - int{darkened[0]}) <= 1);
}

// An unfinished building near the start of building: the bands clear its
// image, and its shadow, cut by the image's place as the processor cuts it,
// lies only past the building, so that the ground shows unshaded through
// the image, in the card's picture as in the processor's.
void test_unfinished_building_shadow() {
    Scene scene;
    SceneUnit& tower = scene.add_unit(turret_model(), 2, unit_x, unit_z);
    tower.unit->flags |= OA_UNIT_FLAG_BUILDING;
    tower.unit->build_remaining = 0.9F;
    scene.tick = 7;
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, flags);
    scene.plan_unit(tower);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    const auto c = compare(drawn, processor, scene);
    print("unfinished building shadow", c);
    OA_CHECK(card.stage.shadows_through_target());
    OA_CHECK(c.drawn > 0 && c.far_colours == 0 && c.far_coverage == 0 && c.shadowed > 0);
    OA_CHECK(drawn.at(unit_x, unit_z)[3] == 0);
    OA_CHECK(!drawn_by_processor(processor.at(unit_x, unit_z), scene.key));
}

// Shadows fading as the view zooms out (set_frame_shadows): a vehicle's
// silhouette and a projectile's shadow sprite, on the card and on the
// processor, at the game's darkness at zoom 1, at a quarter of the frame's
// darkness (half the game's) at zoom 0.5, and not drawn at all at zoom
// 0.25, where the card neither clears nor composes the shadow target.
void test_faded_shadows() {
    Scene scene;
    SceneUnit& vehicle = scene.add_unit(square_model(), 1, unit_x, unit_z);
    vehicle.unit->position.y = 4 * unit;
    const std::shared_ptr<const Model> model = square_model(third_ink);
    const draw::PreparedModel& prepared = draw::prepare_model(scene.library, model);
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    draw::ShadowTable table;
    Card card(scene);
    ProcessorPicture processor;
    // The vehicle's silhouette's last row, at its right edge; the
    // projectile's shadow, under a shot lifted well clear of it.
    const uint32_t shade_x = unit_x + half_side + 4;
    const uint32_t shade_y = unit_z + half_side - 2;
    constexpr uint32_t shot_x = 30;
    constexpr uint32_t shot_z = 130;
    const auto frame_at = [&](float zoom) {
        scene.begin_frame(processor, flags);
        oa::app::set_frame_shadows(
            scene.list, scene.renderer, table, scene.display, &scene.shadow_sprite, zoom
        );
        scene.plan_unit(vehicle);
        ProjectileDraw shot;
        shot.position = {
            static_cast<int32_t>(shot_x) * unit, 40 * unit, static_cast<int32_t>(shot_z) * unit
        };
        shot.shadow = true;
        shot.shadow_place = {shot_x, shot_z};
        shot.body = oa::app::object_part(model->objects[0], prepared.objects[0], {});
        oa::app::add_projectile(
            scene.list, shot, {{0, 0, scene.width - 1, scene.height - 1}, &prepared.objects[0]}
        );
        oa::app::add_world_draw(scene.list, WorldDrawKind::projectile, 0);
        scene.raster_processor(processor);
        return card.raster(scene);
    };
    const auto brightness = [](const uint8_t* pixel) { return pixel[0] + pixel[1] + pixel[2]; };
    const auto resolves = [&]() {
        std::size_t count = 0;
        for (const card::Batch& batch : card.frame.batches)
            count += batch.operation == card::Operation::resolve ? 1U : 0U;
        return count;
    };
    // Zoom 1: the game's own shadows.
    const CardPicture full = frame_at(1.0F);
    OA_CHECK(scene.list.shadow_level == draw::shadow_full_level);
    OA_CHECK(full.at(shade_x, shade_y)[3] >= 126 && full.at(shade_x, shade_y)[3] <= 129);
    OA_CHECK(full.at(shot_x, shot_z)[3] >= 126 && full.at(shot_x, shot_z)[3] <= 129);
    OA_CHECK(card.stage.counts().shadows == 2);
    OA_CHECK(resolves() == 1);
    const ProcessorPicture full_processor = processor;
    const uint8_t* dark = full_processor.at(shade_x, shade_y);
    const uint8_t* dark_shot = full_processor.at(shot_x, shot_z);
    OA_CHECK(drawn_by_processor(dark, scene.key));
    OA_CHECK(drawn_by_processor(dark_shot, scene.key));
    // Zoom 0.5: half the game's darkness, a quarter alpha on the card, and
    // between the ground and the game's shadow on the processor.
    const CardPicture half = frame_at(0.5F);
    OA_CHECK(scene.list.shadow_level == draw::shadow_full_level / 2);
    OA_CHECK(half.at(shade_x, shade_y)[3] >= 62 && half.at(shade_x, shade_y)[3] <= 66);
    OA_CHECK(half.at(shot_x, shot_z)[3] >= 62 && half.at(shot_x, shot_z)[3] <= 66);
    OA_CHECK(card.stage.counts().shadows == 4);
    const uint8_t* light = processor.at(shade_x, shade_y);
    const uint8_t* light_shot = processor.at(shot_x, shot_z);
    OA_CHECK(drawn_by_processor(light, scene.key));
    OA_CHECK(brightness(light) > brightness(dark));
    OA_CHECK(brightness(light) < brightness(scene.key.data()));
    OA_CHECK(brightness(light_shot) > brightness(dark_shot));
    OA_CHECK(brightness(light_shot) < brightness(scene.key.data()));
    // The bodies are as at zoom 1.
    OA_CHECK(std::memcmp(processor.at(unit_x, unit_z), full_processor.at(unit_x, unit_z), 3) == 0);
    // Zoom 0.25: no shadow at all, and no work for one.
    const CardPicture none = frame_at(0.25F);
    OA_CHECK(scene.list.shadow_level == 0);
    OA_CHECK(none.at(shade_x, shade_y)[3] == 0);
    OA_CHECK(none.at(shot_x, shot_z)[3] == 0);
    OA_CHECK(card.stage.counts().shadows == 4);
    OA_CHECK(resolves() == 0);
    OA_CHECK(!card.stage.shadows_through_target());
    OA_CHECK(!drawn_by_processor(processor.at(shade_x, shade_y), scene.key));
    OA_CHECK(!drawn_by_processor(processor.at(shot_x, shot_z), scene.key));
    OA_CHECK(std::memcmp(processor.at(unit_x, unit_z), full_processor.at(unit_x, unit_z), 3) == 0);
    // Zooming back in brings them back as they were.
    const CardPicture again = frame_at(1.0F);
    OA_CHECK(again.rgba == full.rgba);
    OA_CHECK(processor.rgb == full_processor.rgb);
}

/// Model projectiles use their true vertex heights rather than sitting on the surface.
void test_underwater_projectile() {
    Scene scene;
    scene.world->game.sea_level = 20;
    const std::shared_ptr<const Model> model = square_model(third_ink);
    const auto& prepared = draw::prepare_model(scene.library, model);
    Card card(scene);
    ProcessorPicture processor;
    const auto frame = [&](int height, float shimmer) {
        scene.water_shimmer = shimmer;
        scene.begin_frame(processor, 0);
        ProjectileDraw shot;
        shot.position = {30 * unit, height * unit, 30 * unit};
        shot.body = oa::app::object_part(model->objects[0], prepared.objects[0], {});
        oa::app::add_projectile(
            scene.list, shot, {{0, 0, scene.width - 1, scene.height - 1}, &prepared.objects[0]}
        );
        oa::app::add_world_draw(scene.list, WorldDrawKind::projectile, 0);
        return card.raster(scene);
    };
    const auto plain = frame(10, 0);
    const auto submerged = frame(10, 1);
    OA_CHECK(plain.at(30, 25)[3] == 255 && submerged.at(30, 25)[3] == 255);
    OA_CHECK(plain.at(30, 25)[0] != submerged.at(30, 25)[0]);
    const auto dry = frame(30, 0);
    OA_CHECK(frame(30, 1).rgba == dry.rgba);
}

// A projectile and its shadow sprite, a debris piece and a shatter
// fragment, flat as the processor draws them.
void test_flat_objects() {
    Scene scene;
    const std::shared_ptr<const Model> model = square_model(third_ink);
    scene.add_unit(model, 1, unit_x, unit_z);
    const draw::PreparedModel& prepared = draw::prepare_model(scene.library, model);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    // The projectile, lifted 10 units, with its shadow at the ground.
    ProjectileDraw shot;
    shot.position = {30 * unit, 10 * unit, 30 * unit};
    shot.shadow = true;
    shot.shadow_place = {30, 30};
    shot.body = oa::app::object_part(model->objects[0], prepared.objects[0], {0, 0x0400, 0});
    oa::app::add_projectile(
        scene.list, shot, {{0, 0, scene.width - 1, scene.height - 1}, &prepared.objects[0]}
    );
    oa::app::add_world_draw(scene.list, WorldDrawKind::projectile, 0);
    // The debris piece, spinning.
    DebrisDraw piece;
    piece.body =
        oa::app::object_part(model->objects[0], prepared.objects[0], {0x0300, 0x0900, 0x0100});
    piece.origin = {100 * unit, 6 * unit, 40 * unit};
    piece.team = team_colour;
    const oa::app::DebrisRaster piece_raster{
        {0, 0, scene.width - 1, scene.height - 1}, &prepared.objects[0]
    };
    oa::app::add_debris(scene.list, piece, piece_raster);
    oa::app::add_world_draw(scene.list, WorldDrawKind::debris, 0);
    // The fragment: a slab four units a side, coloured as the primitive it
    // broke from.
    fx::ShatterFragment fragment{};
    fragment.live = true;
    const int32_t s = 4 * unit;
    const std::array<FixedVec3, fx::fragment_point_count> corners{
        FixedVec3{-s, -s, -s},
        FixedVec3{s, -s, -s},
        FixedVec3{s, -s, s},
        FixedVec3{-s, -s, s},
        FixedVec3{-s, s, s},
        FixedVec3{s, s, s},
        FixedVec3{s, s, -s},
        FixedVec3{-s, s, -s}
    };
    std::copy(corners.begin(), corners.end(), std::begin(fragment.points));
    fragment.look.flags = draw::primitive_colored;
    fragment.look.color = second_ink;
    oa::app::add_fragment(
        scene.list,
        fragment,
        prepared.objects[0],
        0,
        {120 * unit, 8 * unit, 110 * unit},
        {0x0200, 0x0500, 0x0300},
        {0, 0, scene.width - 1, scene.height - 1}
    );
    oa::app::add_world_draw(scene.list, WorldDrawKind::fragment, 0);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    const auto c = compare(drawn, processor, scene);
    print("flat objects", c);
    OA_CHECK(c.drawn > 0 && c.far_colours == 0 && c.far_coverage == 0);
    OA_CHECK(c.edge_coverage <= 3 * edge_pixels_allowed);
    OA_CHECK(card.stage.counts().projectiles == 1);
    OA_CHECK(card.stage.counts().debris == 1);
    OA_CHECK(card.stage.counts().fragments == 1);
    OA_CHECK(card.stage.counts().shadows == 1);
    OA_CHECK(card.stage.shadows_through_target());
    // The projectile's body over its shadow: the body at full alpha.
    OA_CHECK(drawn.at(30, 25)[3] == 255 && drawn.at(30, 25)[0] == third_ink);
    // Debris beyond the visible rectangle is culled on its origin.
    scene.begin_frame(processor, 0);
    piece.origin = {(scene.width + 10) * unit, 0, 40 * unit};
    oa::app::add_debris(scene.list, piece, piece_raster);
    oa::app::add_world_draw(scene.list, WorldDrawKind::debris, 0);
    scene.raster_processor(processor);
    const CardPicture culled = card.raster(scene, 1.0F, false);
    OA_CHECK(pixels_with_alpha(culled, 0) == culled.rgba.size() / 4);
    OA_CHECK(card.stage.counts().debris == 1);
}

// The pages: emptied by a palette or gamma change and placed again, the
// executor's pages freed by close, and the frames through a gamma.
void test_pages_and_gamma() {
    TextureFixture textures;
    Scene scene(gray_palette(), std::move(textures.library), 1.4F);
    SceneUnit& quads = scene.add_unit(textured_model(), 1, unit_x, unit_z);
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    check_textured("textured through gamma 1.4", compare(drawn, processor, scene));
    const uint8_t* corner = drawn.at(unit_x + 29, unit_z - half_side);
    OA_CHECK(corner[0] == oa::present::gamma_channel(32, 1.4F));
    OA_CHECK(card.stage.counts().frames_placed == 3);
    OA_CHECK(card.executor.counts().pages_alive >= 1);
    // Another gamma empties the pages: the frames are placed again.
    set_colours(card.stage, scene, 1.0F);
    OA_CHECK(card.stage.pages().memory().frames == 0);
    set_colours(card.stage, scene, 1.0F);
    scene.gamma = 1.0F;
    scene.key = key_colour(scene.palette, 1.0F, scene.display);
    scene.begin_frame(processor, 0);
    scene.plan_unit(quads);
    scene.raster_processor(processor);
    check_textured("textured after the change", compare(card.raster(scene), processor, scene));
    OA_CHECK(card.stage.counts().frames_placed == 6);
    // A mesh holds palette indices, so the change leaves it as it is.
    OA_CHECK(card.stage.counts().meshes_built == 1);
    // Closed, nothing of the stage's is left on the executor.
    card.stage.close(card.executor);
    OA_CHECK(card.executor.counts().pages_alive == 0);
    OA_CHECK(card.executor.counts().targets_alive == 0);
    OA_CHECK(card.stage.mesh_count() == 0);
}

// ---------------------------------------------------------------------------
// A graphics pack's model

constexpr int32_t pack_half_side = 16;

/// A pack that gives the one-piece square a model of its own: a square of
/// 32 map pixels in two triangles of one material, `body`, whose picture is
/// four blocks of two texels by two. The file's points are the model's own
/// stored points, which the loaded orientation shows with x and z negated,
/// so the picture's top left corner is given to the point at (16, 0, -16):
/// on screen the first block is the square's top left quarter, the second
/// its top right, the third its bottom left and the fourth its bottom right.
struct PackFixture {
    std::array<uint8_t, 1024> palette{};
    /// Team t is drawn in the indices 60 + t, 120 + t and 180 + t.
    std::array<std::array<uint8_t, 3>, 10> ramps{};
    oa::present::GameRenderProfile profile{};
    oa::present::materials::Lookup lookup;
    oa::present::model_binding::Replacements replacements;
    std::shared_ptr<Model> shipped{square_model()};
    std::shared_ptr<const Model> drawn;

    /// @param blocks the four blocks' colours, red, green, blue and alpha
    /// @param cut_out the material leaves its clear texels out
    /// @param owner_colour the part takes its owner's colour
    /// @param outside the corners' coordinates run from -1 to 2, past the
    ///     picture's edges on every side, where 0 to 1 are its edges
    PackFixture(
        const std::array<std::array<uint8_t, 4>, 4>& blocks,
        bool cut_out,
        bool owner_colour,
        bool outside = false
    ) {
        for (std::size_t index = 0; index < OA_PALETTE_COLORS; ++index)
            palette[index * 4] = palette[index * 4 + 1] = palette[index * 4 + 2] =
                static_cast<uint8_t>(index);
        for (std::size_t team = 0; team < ramps.size(); ++team)
            ramps[team] = {
                static_cast<uint8_t>(60 + team),
                static_cast<uint8_t>(120 + team),
                static_cast<uint8_t>(180 + team)
            };
        profile.context = this;
        profile.colours = [](void* context, oa::present::PictureUse, uint8_t) {
            oa::present::ColourTables colours;
            colours.palette = static_cast<const PackFixture*>(context)->palette;
            return colours;
        };
        profile.team_ramp = [](void* context, uint8_t, uint8_t team) {
            const auto& all = static_cast<const PackFixture*>(context)->ramps;
            return team < all.size() ? std::span<const uint8_t>(all[team])
                                     : std::span<const uint8_t>{};
        };

        std::vector<uint8_t> texels;
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) {
                const auto& block = blocks[static_cast<std::size_t>((y / 2) * 2 + x / 2)];
                texels.insert(texels.end(), block.begin(), block.end());
            }
        oa::present::materials::TextureAsset picture;
        picture.name = "thing/body";
        picture.picture = {4, 4, texels, oa::present::materials::PixelFormat::rgba8};
        OA_CHECK(
            lookup.install(picture, {"pack", 1}).status ==
            oa::present::materials::InstallStatus::installed
        );

        const auto side = static_cast<float>(pack_half_side);
        const float low = outside ? -1.0F : 0.0F;
        const float high = outside ? 2.0F : 1.0F;
        std::vector<uint8_t> bin;
        for (const float value :
             {-side, 0.0F, -side, side, 0.0F, -side, side, 0.0F, side, -side, 0.0F, side})
            oa::test::append_f32(bin, value);
        for (const float value : {high, low, low, low, low, high, high, high})
            oa::test::append_f32(bin, value);
        for (const int byte : {0, 0, 3, 0, 2, 0, 0, 0, 2, 0, 1, 0})
            bin.push_back(static_cast<uint8_t>(byte));
        const std::vector<uint8_t> file = oa::test::glb(
            std::string(
                R"({"asset":{"version":"2.0"},"buffers":[{"byteLength":92}],"bufferViews":[)"
                R"({"buffer":0,"byteLength":48},{"buffer":0,"byteOffset":48,"byteLength":32},)"
                R"({"buffer":0,"byteOffset":80,"byteLength":12}],"accessors":[)"
                R"({"bufferView":0,"componentType":5126,"count":4,"type":"VEC3"},)"
                R"({"bufferView":1,"componentType":5126,"count":4,"type":"VEC2"},)"
                R"({"bufferView":2,"componentType":5123,"count":6,"type":"SCALAR"}],)"
                R"("materials":[{"name":"body")"
            ) + (cut_out ? R"(,"alphaMode":"MASK")" : "") +
                R"(}],"meshes":[{"primitives":[{"attributes":{"POSITION":0,"TEXCOORD_0":1},)"
                R"("indices":2,"material":0}]}],"nodes":[{"name":"base","mesh":0}]})",
            bin
        );
        const std::vector<oa::present::materials::ModelSurface> surfaces{
            {"body", "thing/body", owner_colour}
        };
        oa::present::materials::ModelAsset model;
        model.name = "objects3d/thing.3do";
        model.bytes = file;
        model.surfaces = surfaces;
        OA_CHECK(
            lookup.install(model, {"pack", 1}).status ==
            oa::present::materials::InstallStatus::installed
        );
        shipped->objects[0].name = "base";
        drawn = replacements.find(&lookup, "objects3d/thing.3do", *shipped, profile);
        OA_CHECK(drawn != nullptr);
    }

    PackFixture(const PackFixture&) = delete;
    PackFixture& operator=(const PackFixture&) = delete;
};

/// Four blocks in colours of their own: reddish, greenish, bluish and grey.
constexpr std::array<std::array<uint8_t, 4>, 4> pack_colours{{
    {200, 40, 40, 255},
    {40, 200, 40, 255},
    {40, 40, 200, 255},
    {100, 100, 100, 255},
}};

/// Black, white, the grey of level 128 and a clear block: of three shades
/// the first, the last and the middle one, and nothing.
constexpr std::array<std::array<uint8_t, 4>, 4> pack_levels{{
    {0, 0, 0, 255},
    {255, 255, 255, 255},
    {128, 128, 128, 255},
    {255, 255, 255, 0},
}};

/// A point well inside each block of a pack square about a unit, off the
/// line its two triangles share: top left, top right, bottom left and
/// bottom right.
constexpr std::array<std::array<int32_t, 2>, 4> pack_points{{
    {-10, -10},
    {8, -12},
    {-8, 12},
    {10, 10},
}};

/// The pixel of a block of a pack square about a unit at a map point.
const uint8_t* pack_pixel(const CardPicture& picture, int32_t x, std::size_t block) {
    return picture.at(
        static_cast<uint32_t>(x + pack_points[block][0]),
        static_cast<uint32_t>(unit_z + pack_points[block][1])
    );
}

/// Tells whether a pixel is drawn whole in a colour.
bool shows(const uint8_t* pixel, uint8_t red, uint8_t green, uint8_t blue) {
    return pixel[3] == 255 && pixel[0] == red && pixel[1] == green && pixel[2] == blue;
}

/// Draws a scene's one planned frame on the card.
CardPicture pack_frame(Scene& scene, Card& card, uint16_t graphics_flags) {
    ProcessorPicture processor;
    scene.begin_frame(processor, graphics_flags);
    for (SceneUnit& unit_of_scene : scene.units)
        scene.plan_unit(unit_of_scene);
    scene.raster_processor(processor);
    return card.raster(scene);
}

// A pack's picture in colours of its own lies on its faces where the file's
// coordinates put it, is drawn in its own colours, each channel through the
// display gamma, and takes one frame on the pages. Coordinates past the
// picture's edges are held at its corners, so the same picture shows.
void test_pack_colours() {
    for (const bool outside : {false, true}) {
        PackFixture pack(pack_colours, false, false, outside);
        if (pack.drawn == nullptr)
            return;
        Scene scene;
        scene.library.replacements = &pack.replacements;
        scene.add_unit(pack.drawn, 1, unit_x, unit_z);
        Card card(scene);
        const CardPicture drawn = pack_frame(scene, card, 0);
        OA_CHECK(shows(pack_pixel(drawn, unit_x, 0), 200, 40, 40));
        OA_CHECK(shows(pack_pixel(drawn, unit_x, 1), 40, 200, 40));
        OA_CHECK(shows(pack_pixel(drawn, unit_x, 2), 40, 40, 200));
        OA_CHECK(shows(pack_pixel(drawn, unit_x, 3), 100, 100, 100));
        // Nothing past the square.
        OA_CHECK(drawn.at(unit_x + pack_half_side + 4, unit_z)[3] == 0);
        OA_CHECK(card.stage.counts().frames_placed == 1);
        OA_CHECK(card.stage.pages().memory().frames == 1);
        OA_CHECK(card.stage.bright_pages().memory().frames == 0);
        OA_CHECK(card.stage.shade_pages().memory().frames == 0);
        // The corners lie half a texel inside the picture: across a picture
        // of four texels, from 0.5 to 3.5 of them on its page.
        double least_u = 2.0;
        double most_u = -1.0;
        double least_v = 2.0;
        double most_v = -1.0;
        for (const card::Batch& batch : card.frame.batches) {
            if (batch.operation != card::Operation::draw || batch.page == card::PageHandle{})
                continue;
            for (uint32_t k = 0; k < batch.index_count; ++k) {
                const card::Vertex& vertex =
                    card.frame.vertices[card.frame.indices[batch.first_index + k]];
                least_u = std::min<double>(least_u, vertex.u);
                most_u = std::max<double>(most_u, vertex.u);
                least_v = std::min<double>(least_v, vertex.v);
                most_v = std::max<double>(most_v, vertex.v);
            }
        }
        const auto& pages = card.stage.pages().pages();
        OA_CHECK(pages.size() == 1);
        if (pages.size() != 1)
            return;
        const double side = pages.front().size;
        OA_CHECK(std::abs((most_u - least_u) * side - 3.0) < 0.001);
        OA_CHECK(std::abs((most_v - least_v) * side - 3.0) < 0.001);
        OA_CHECK(std::abs(least_u * side - std::floor(least_u * side) - 0.5) < 0.001);
        OA_CHECK(std::abs(least_v * side - std::floor(least_v * side) - 0.5) < 0.001);
        // The same frame again places nothing more.
        std::ignore = pack_frame(scene, card, 0);
        OA_CHECK(card.stage.counts().frames_placed == 1);
    }
    // Through a gamma of 1.25 each channel is a quarter brighter: 200 is 250
    // and 40 is 50.
    PackFixture pack(pack_colours, false, false);
    if (pack.drawn == nullptr)
        return;
    Scene scene(gray_palette(), {}, 1.25F);
    scene.library.replacements = &pack.replacements;
    scene.add_unit(pack.drawn, 1, unit_x, unit_z);
    Card card(scene);
    const CardPicture brighter = pack_frame(scene, card, 0);
    OA_CHECK(shows(pack_pixel(brighter, unit_x, 0), 250, 50, 50));
    OA_CHECK(shows(pack_pixel(brighter, unit_x, 3), 125, 125, 125));
}

// A cut-out material leaves its clear texels out of the model, and shows
// the others.
void test_pack_cut_out() {
    std::array<std::array<uint8_t, 4>, 4> blocks = pack_colours;
    blocks[1][3] = 0;
    PackFixture pack(blocks, true, false);
    if (pack.drawn == nullptr)
        return;
    Scene scene;
    scene.library.replacements = &pack.replacements;
    scene.add_unit(pack.drawn, 1, unit_x, unit_z);
    Card card(scene);
    const CardPicture drawn = pack_frame(scene, card, 0);
    OA_CHECK(shows(pack_pixel(drawn, unit_x, 0), 200, 40, 40));
    OA_CHECK(pack_pixel(drawn, unit_x, 1)[3] == 0);
    OA_CHECK(shows(pack_pixel(drawn, unit_x, 2), 40, 40, 200));
    OA_CHECK(shows(pack_pixel(drawn, unit_x, 3), 100, 100, 100));
}

// A part that takes its owner's colour shows, for each owner, the shade of
// that owner's colour each texel's brightness chooses, and leaves a cut-out
// texel out. In the grey palette an index shows as its own level.
void test_pack_team_colours() {
    PackFixture pack(pack_levels, true, true);
    if (pack.drawn == nullptr)
        return;
    Scene scene;
    scene.library.replacements = &pack.replacements;
    constexpr int32_t second_x = unit_x + 3 * pack_half_side;
    constexpr uint8_t second_team = 7;
    scene.renderer.team_colors[1] = second_team;
    SceneUnit& first = scene.add_unit(pack.drawn, 1, unit_x - pack_half_side, unit_z);
    SceneUnit& second = scene.add_unit(pack.drawn, 2, second_x, unit_z);
    first.unit->owner_index = 0;
    second.unit->owner_index = 1;
    Card card(scene);
    const CardPicture drawn = pack_frame(scene, card, 0);
    const int32_t first_x = unit_x - pack_half_side;
    // The first owner's colour is team 4: indices 64, 124 and 184.
    OA_CHECK(shows(pack_pixel(drawn, first_x, 0), 64, 64, 64));
    OA_CHECK(shows(pack_pixel(drawn, first_x, 1), 184, 184, 184));
    OA_CHECK(shows(pack_pixel(drawn, first_x, 2), 124, 124, 124));
    OA_CHECK(pack_pixel(drawn, first_x, 3)[3] == 0);
    // The second's is team 7: 67, 127 and 187.
    OA_CHECK(shows(pack_pixel(drawn, second_x, 0), 67, 67, 67));
    OA_CHECK(shows(pack_pixel(drawn, second_x, 1), 187, 187, 187));
    OA_CHECK(shows(pack_pixel(drawn, second_x, 2), 127, 127, 127));
    OA_CHECK(pack_pixel(drawn, second_x, 3)[3] == 0);

    // The game's team colours change: the pictures are written again, and
    // the stage, its frames dropped, shows the new shades.
    pack.ramps[team_colour] = {30, 90, 150};
    pack.replacements.recolour(pack.profile);
    card.stage.drop_frames();
    const CardPicture changed = pack_frame(scene, card, 0);
    OA_CHECK(shows(pack_pixel(changed, first_x, 0), 30, 30, 30));
    OA_CHECK(shows(pack_pixel(changed, first_x, 2), 90, 90, 90));
    OA_CHECK(shows(pack_pixel(changed, second_x, 0), 67, 67, 67));
}

// A lit building's shade row on a pack's faces. The flat square's normal
// gives row 27, as a game's own square takes it. A picture in colours of its
// own takes the row's multiplier, 27 times 0.06875, each channel up to white,
// from its own page alone; a part in its owner's colour is read through the
// shade table's row, as a team texture of the game's is.
void test_pack_lit_rows() {
    {
        PackFixture pack(pack_colours, false, false);
        if (pack.drawn == nullptr)
            return;
        Scene scene;
        scene.library.replacements = &pack.replacements;
        SceneUnit& building = scene.add_unit(pack.drawn, 1, unit_x, unit_z);
        building.unit->flags |= OA_UNIT_FLAG_BUILDING;
        building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        OA_CHECK(oa::present::gpu_world::shade_row(0.0F, -1.0F, 0.0F, scene.renderer.policy) == 27);
        Card card(scene);
        const CardPicture drawn = pack_frame(scene, card, draw::graphics_shading);
        // 100 becomes 185.6, 40 becomes 74.25 and 200 stops at white.
        const uint8_t* grey = pack_pixel(drawn, unit_x, 3);
        OA_CHECK(grey[3] == 255 && grey[0] >= 184 && grey[0] <= 187);
        OA_CHECK(grey[1] == grey[0] && grey[2] == grey[0]);
        const uint8_t* reddish = pack_pixel(drawn, unit_x, 0);
        OA_CHECK(reddish[3] == 255 && reddish[1] >= 73 && reddish[1] <= 76);
        OA_CHECK(reddish[2] == reddish[1] && reddish[0] == 255);
        OA_CHECK(card.stage.bright_pages().memory().frames == 0);
        OA_CHECK(card.stage.pages().memory().frames == 1);
        OA_CHECK(card.stage.shade_pages().memory().frames == 0);
        // The light added over the picture has its heights too, so that the
        // water mirrors a floating building as bright as it stands.
        std::vector<float> heights;
        scene.vertex_heights = &heights;
        std::ignore = pack_frame(scene, card, draw::graphics_shading);
        uint32_t added = 0;
        for (const card::Batch& batch : card.frame.batches) {
            if (batch.operation != card::Operation::draw || batch.blend != card::Blend::additive)
                continue;
            for (uint32_t k = 0; k < batch.index_count; ++k) {
                const card::Index index = card.frame.indices[batch.first_index + k];
                OA_CHECK(index < heights.size() && std::isfinite(heights[index]));
                ++added;
            }
        }
        OA_CHECK(added != 0);
        scene.vertex_heights = nullptr;
    }
    PackFixture pack(pack_levels, true, true);
    if (pack.drawn == nullptr)
        return;
    Scene scene;
    scene.library.replacements = &pack.replacements;
    SceneUnit& building = scene.add_unit(pack.drawn, 1, unit_x, unit_z);
    building.unit->flags |= OA_UNIT_FLAG_BUILDING;
    building.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    Card card(scene);
    const CardPicture drawn = pack_frame(scene, card, draw::graphics_shading);
    const auto row_of = [&](uint8_t index) {
        return scene.display.shade[std::size_t{27} * OA_PALETTE_COLORS + index];
    };
    OA_CHECK(row_of(124) != 124);
    OA_CHECK(shows(pack_pixel(drawn, unit_x, 0), row_of(64), row_of(64), row_of(64)));
    OA_CHECK(shows(pack_pixel(drawn, unit_x, 2), row_of(124), row_of(124), row_of(124)));
    OA_CHECK(pack_pixel(drawn, unit_x, 3)[3] == 0);
    OA_CHECK(card.stage.shade_pages().memory().frames == 1);
    OA_CHECK(card.stage.pages().memory().frames == 0);
}

// A pack's building half built: the band's colour from the nano ramp fills
// its faces in place of the pack's picture, as it fills the game's own.
void test_pack_nanoframe() {
    PackFixture pack(pack_colours, false, false);
    if (pack.drawn == nullptr)
        return;
    Scene scene;
    scene.library.replacements = &pack.replacements;
    SceneUnit& site = scene.add_unit(pack.drawn, 1, unit_x, unit_z);
    site.unit->flags |= OA_UNIT_FLAG_BUILDING;
    site.unit->build_remaining = 0.5F;
    scene.tick = 7;
    Card card(scene);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(site);
    scene.raster_processor(processor);
    const CardPicture drawn = card.raster(scene);
    for (std::size_t block = 0; block < pack_points.size(); ++block) {
        const uint8_t* inside = pack_pixel(drawn, unit_x, block);
        OA_CHECK(inside[3] == 255 && inside[0] >= 0xa0 && inside[0] <= 0xaf);
        OA_CHECK(inside[1] == inside[0] && inside[2] == inside[0]);
        const uint8_t* by_processor = processor.at(
            static_cast<uint32_t>(unit_x + pack_points[block][0]),
            static_cast<uint32_t>(unit_z + pack_points[block][1])
        );
        OA_CHECK(by_processor[0] == inside[0]);
    }
    // No frame of the pack's picture is placed for it.
    OA_CHECK(card.stage.counts().frames_placed == 0);
}

// At zoom 2 the frame is the zoom-1 raster enlarged; at a zoom that is no
// whole number the draws sample linear and land at the zoom; the smooth-pan
// offset moves every vertex.
void test_zoom() {
    Scene scene;
    SceneUnit& square = scene.add_unit(square_model(), 1, unit_x, unit_z);
    square.unit->heading = static_cast<uint16_t>(turned_heading.xz);
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(square);
    scene.raster_processor(processor);
    Card doubled(scene, 2.0F);
    const CardPicture drawn = doubled.raster(scene, 2.0F);
    ProcessorPicture enlarged;
    enlarged.width = processor.width * 2;
    enlarged.height = processor.height * 2;
    enlarged.rgb.resize(std::size_t{enlarged.width} * enlarged.height * 3U);
    for (uint32_t y = 0; y < enlarged.height; ++y)
        for (uint32_t x = 0; x < enlarged.width; ++x)
            std::memcpy(
                enlarged.rgb.data() + (std::size_t{y} * enlarged.width + x) * 3U,
                processor.at(x / 2, y / 2),
                3
            );
    const auto c = full::compare_model_rasters(
        drawn.rgba.data(), enlarged.rgb.data(), enlarged.width, enlarged.height, scene.key
    );
    print("zoom 2", c);
    // The enlarged raster steps two pixels along a sloped edge where the
    // card's edge runs straight.
    OA_CHECK(c.drawn > 0 && c.far_colours == 0 && c.far_coverage <= edge_pixels_allowed);
    OA_CHECK(drawn.at(2 * unit_x, 2 * unit_z)[0] == ink);
    Card between(scene, 1.5F);
    const CardPicture scaled = between.raster(scene, 1.5F);
    OA_CHECK(scaled.at(120, 120)[0] == ink && scaled.at(120, 120)[3] == 255);
    for (const card::Batch& batch : between.frame.batches)
        if (batch.operation == card::Operation::draw)
            OA_CHECK(batch.sampling == card::Sampling::linear);
    full::SceneView view;
    // The battlefield four pixels right in the target, and the view half a
    // map pixel past the camera, which at zoom 2 moves every vertex a pixel
    // left: three pixels right in all.
    view.origin_x = 4.0F;
    view.offset.x = 0.5;
    view.zoom = 2.0F;
    view.width = doubled.canvas.width;
    view.height = doubled.canvas.height;
    doubled.canvas.clear();
    doubled.frame.reset();
    doubled.stage.emit_frame(scene.inputs(), view, doubled.executor, doubled.frame);
    OA_CHECK(doubled.stage.upload(doubled.executor));
    OA_CHECK(doubled.executor.execute(doubled.frame, doubled.canvas.target));
    const CardPicture panned = doubled.canvas.read();
    // The turned square's left corner moved three pixels right.
    uint32_t first_drawn = 0;
    uint32_t first_panned = 0;
    for (uint32_t x = 0; x < drawn.width; ++x)
        if (drawn.at(x, 2 * unit_z)[3] != 0) {
            first_drawn = x;
            break;
        }
    for (uint32_t x = 0; x < panned.width; ++x)
        if (panned.at(x, 2 * unit_z)[3] != 0) {
            first_panned = x;
            break;
        }
    OA_CHECK(first_panned == first_drawn + 3);
}

// The bounds helper and the comparison's shares.
void test_bounds() {
    full::ModelRasterComparison c;
    OA_CHECK(!full::within_bounds(c, {}));
    c.drawn = 1000;
    c.same = 900;
    c.far_colours = 100;
    OA_CHECK(c.far_share() == 0.1);
    OA_CHECK(full::within_bounds(c, {}));
    c.far_coverage = 3;
    OA_CHECK(full::within_bounds(c, {}));
    c.far_coverage = 50;
    OA_CHECK(c.far_coverage_share() == 0.05);
    OA_CHECK(!full::within_bounds(c, {}));
    c.far_coverage = 0;
    c.far_colours = 400;
    OA_CHECK(!full::within_bounds(c, {}));
}

// ---------------------------------------------------------------------------
// The installed game

/// The unit models units/*.fbi name, case-folded.
std::vector<std::string> installed_unit_models(const oa::AssetStore& assets) {
    std::set<std::string> names;
    for (const std::string& path : assets.list_effective_in_mount_order("units", ".fbi")) {
        const auto bytes = assets.load_file_contents(path);
        if (!bytes || bytes->empty() || bytes->size() > oa::formats::tdf::max_input_bytes)
            continue;
        oa::formats::tdf::Document document;
        oa::formats::tdf::document_init(&document);
        oa::formats::tdf::ParseError error;
        if (oa::formats::tdf::parse_text(
                &document,
                reinterpret_cast<const char*>(bytes->data()),
                static_cast<uint32_t>(bytes->size()),
                true,
                &error
            )) {
            const auto* info = oa::formats::tdf::find_child(document.root, "UNITINFO");
            const char* name =
                info != nullptr ? oa::formats::tdf::find_value(info, "Objectname") : nullptr;
            if ((name == nullptr || *name == '\0') && info != nullptr)
                name = oa::formats::tdf::find_value(info, "UnitName");
            if (name != nullptr && *name != '\0') {
                std::string folded(name);
                for (char& c : folded)
                    if (c >= 'A' && c <= 'Z')
                        c = static_cast<char>(c - 'A' + 'a');
                names.insert(folded);
            }
        }
        oa::formats::tdf::document_free(&document);
    }
    return {names.begin(), names.end()};
}

/// Prints the rows of two pictures over a model's extent, the card's and
/// the processor's values side by side, for a diagnosis.
void dump(const CardPicture& by_card, const ProcessorPicture& by_processor, const Scene& scene) {
    uint32_t left = by_card.width;
    uint32_t right = 0;
    uint32_t top = by_card.height;
    uint32_t bottom = 0;
    for (uint32_t y = 0; y < by_card.height; ++y)
        for (uint32_t x = 0; x < by_card.width; ++x)
            if (by_card.at(x, y)[3] != 0 || drawn_by_processor(by_processor.at(x, y), scene.key)) {
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
    if (right < left)
        return;
    for (uint32_t y = top; y <= bottom; ++y) {
        std::printf("row %3u card:", y);
        for (uint32_t x = left; x <= right; ++x)
            std::printf(" %3u", by_card.at(x, y)[3] != 0 ? by_card.at(x, y)[0] : 0U);
        std::printf("\n        proc:");
        for (uint32_t x = left; x <= right; ++x)
            std::printf(
                " %3u",
                drawn_by_processor(by_processor.at(x, y), scene.key) ? by_processor.at(x, y)[0] : 0U
            );
        std::printf("\n");
    }
}

/// The sums of a mode of the sweep.
struct ModeTotals {
    const char* name{};
    full::ModelRasterComparison sum{};
    std::size_t models{};
    std::size_t failed{};
    std::string worst_far;
    double worst_far_share{};
    std::string worst_coverage;
    double worst_coverage_share{};
};

void add(ModeTotals& totals, const std::string& name, const full::ModelRasterComparison& c) {
    totals.sum.drawn += c.drawn;
    totals.sum.same += c.same;
    totals.sum.phase += c.phase;
    totals.sum.edge_colour += c.edge_colour;
    totals.sum.far_colours += c.far_colours;
    totals.sum.edge_coverage += c.edge_coverage;
    totals.sum.far_coverage += c.far_coverage;
    totals.sum.shadowed += c.shadowed;
    ++totals.models;
    if (c.far_share() > totals.worst_far_share) {
        totals.worst_far_share = c.far_share();
        totals.worst_far = name;
    }
    if (c.far_coverage_share() > totals.worst_coverage_share) {
        totals.worst_coverage_share = c.far_coverage_share();
        totals.worst_coverage = name;
    }
}

void print(const ModeTotals& totals) {
    const auto& c = totals.sum;
    const double both = static_cast<double>(c.same + c.phase + c.edge_colour + c.far_colours);
    const double drawn = static_cast<double>(c.drawn);
    std::printf(
        "%s: %zu models, %zu outside the bounds; %zu pixels drawn; of the pixels both draw "
        "%.1f%% the same, %.1f%% a texel of phase, %.1f%% another colour at an edge, %.1f%% "
        "far; coverage differs at %.2f%% of the drawn pixels within a pixel of an edge and "
        "%.3f%% beyond; worst far %s %.1f%%, worst coverage %s %.2f%%\n",
        totals.name,
        totals.models,
        totals.failed,
        c.drawn,
        both > 0.0 ? 100.0 * static_cast<double>(c.same) / both : 0.0,
        both > 0.0 ? 100.0 * static_cast<double>(c.phase) / both : 0.0,
        both > 0.0 ? 100.0 * static_cast<double>(c.edge_colour) / both : 0.0,
        100.0 * c.far_share(),
        drawn > 0.0 ? 100.0 * static_cast<double>(c.edge_coverage) / drawn : 0.0,
        100.0 * c.far_coverage_share(),
        totals.worst_far.c_str(),
        100.0 * totals.worst_far_share,
        totals.worst_coverage.c_str(),
        100.0 * totals.worst_coverage_share
    );
}

/// Every unit model of the installation, at zoom 1, in three modes, against
/// the processor's raster sampled at the pixel centres; the band raster,
/// sampled at the pixel corners, is reported beside it.
void test_installed_unit_models(oa::AssetStore& assets, const char* dumped) {
    const auto pal = oa::test::read_game_file(assets, "palettes/palette.pal");
    OA_CHECK(!pal.empty());
    const oa::Palette palette = oa::present::palette_from_bytes(pal);
    Scene scene(palette, draw::load_texture_library(assets));
    scene.width = installed_width;
    scene.height = installed_height;
    scene.tick = 100;
    Card card(scene);
    const std::vector<std::string> names = installed_unit_models(assets);
    std::printf("units: %zu model names\n", names.size());
    std::array<ModeTotals, 3> modes{};
    modes[0].name = "plain image, unlit, at rest";
    modes[1].name = "plain image, unlit, turned";
    modes[2].name = "depth image, lit building, at rest";
    std::array<ModeTotals, 3> corner_modes{};
    corner_modes[0].name = "against the band raster, at rest";
    corner_modes[1].name = "against the band raster, turned";
    corner_modes[2].name = "against the band raster, lit building";
    const full::ModelRasterBounds model_bounds{
        installed_model_far_coverage_share,
        installed_model_far_coverage_pixels,
        installed_model_far_share
    };
    const full::ModelRasterBounds lit_bounds{
        installed_model_far_coverage_share, installed_model_far_coverage_pixels, 1.0
    };
    std::size_t loaded = 0;
    std::size_t missing = 0;
    std::size_t refused = 0;
    std::vector<std::shared_ptr<const Model>> kept;
    ProcessorPicture processor;
    ProcessorPicture centred;
    uint16_t slot = 1;
    for (const std::string& name : names) {
        const auto bytes = assets.load_file_contents("objects3d/" + name + ".3do");
        if (!bytes || bytes->empty()) {
            ++missing;
            continue;
        }
        auto loaded_model = oa::formats::objects3d::load_3do(std::as_bytes(std::span(*bytes)));
        if (!loaded_model.ok()) {
            ++missing;
            continue;
        }
        ++loaded;
        auto model = std::make_shared<const Model>(std::move(*loaded_model.value));
        kept.push_back(model);
        for (std::size_t mode = 0; mode < modes.size(); ++mode) {
            // Each run in a fresh slot, so that no draw state carries over.
            scene.units.clear();
            SceneUnit& drawn_unit = scene.add_unit(model, slot, installed_x, installed_z);
            slot = static_cast<uint16_t>(slot % 8 + 1);
            if (drawn_unit.instance.pieces().empty()) {
                ++refused;
                break;
            }
            uint16_t flags = 0;
            if (mode == 1) {
                drawn_unit.unit->bank = installed_turn.xy;
                drawn_unit.unit->heading = static_cast<uint16_t>(installed_turn.xz);
                drawn_unit.unit->pitch = installed_turn.yz;
            } else if (mode == 2) {
                drawn_unit.unit->flags |= OA_UNIT_FLAG_BUILDING;
                drawn_unit.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
                flags = draw::graphics_shading;
            }
            scene.begin_frame(processor, flags);
            scene.plan_unit(drawn_unit);
            scene.raster_processor(processor);
            scene.raster_processor_centred(drawn_unit, centred);
            const CardPicture picture = card.raster(scene);
            const auto c = compare(picture, centred, scene);
            add(modes[mode], name, c);
            add(corner_modes[mode], name, compare(picture, processor, scene));
            if (dumped != nullptr && name == dumped) {
                std::printf(
                    "%s, %s: the card over the centred raster\n", name.c_str(), modes[mode].name
                );
                dump(picture, centred, scene);
                print_far(picture, centred, scene);
            }
            const bool within = full::within_bounds(c, mode == 2 ? lit_bounds : model_bounds);
            if (!within) {
                ++modes[mode].failed;
                std::fprintf(
                    stderr,
                    "%s, %s: drawn %zu, far %zu (%.1f%%), far coverage %zu (%.2f%%)\n",
                    name.c_str(),
                    modes[mode].name,
                    c.drawn,
                    c.far_colours,
                    100.0 * c.far_share(),
                    c.far_coverage,
                    100.0 * c.far_coverage_share()
                );
            }
        }
        OA_CHECK(card.stage.error().empty());
    }
    std::printf(
        "models: %zu loaded, %zu missing, %zu refused; %zu meshes, %zu bytes; %u pages, %u "
        "frames, %zu texel bytes; bright pages %u, %u frames; shade rows' pages %u, %u "
        "frames, %zu texel bytes\n",
        loaded,
        missing,
        refused,
        card.stage.mesh_count(),
        card.stage.mesh_bytes(),
        card.stage.pages().memory().pages,
        card.stage.pages().memory().frames,
        card.stage.pages().memory().page_bytes,
        card.stage.bright_pages().memory().pages,
        card.stage.bright_pages().memory().frames,
        card.stage.shade_pages().memory().pages,
        card.stage.shade_pages().memory().frames,
        card.stage.shade_pages().memory().page_bytes
    );
    OA_CHECK(loaded >= least_installed_models);
    // How far two triangles would move a textured quad's texels from where
    // the walk puts them, at most, for the zooms the strips are cut at and
    // the one past which they are not.
    const double twist = card.stage.counts().widest_twist;
    std::printf(
        "models: %llu of %llu polygons drawn as strips; the widest twist is %.1f map pixels, "
        "two triangles moving texels by %.2f pixels at zoom 1, %.2f at 0.5 and %.2f at 0.25\n",
        static_cast<unsigned long long>(card.stage.counts().strip_quads),
        static_cast<unsigned long long>(card.stage.counts().polygons),
        twist,
        twist / 4.0,
        twist / 8.0,
        twist / 16.0
    );
    for (const ModeTotals& totals : corner_modes)
        print(totals);
    for (const ModeTotals& totals : modes) {
        print(totals);
        OA_CHECK(totals.failed == 0);
        OA_CHECK(totals.sum.far_coverage_share() <= installed_sweep_far_coverage_share);
    }
    OA_CHECK(modes[0].sum.far_share() <= installed_sweep_far_share);
    OA_CHECK(modes[1].sum.far_share() <= installed_sweep_far_share);
    OA_CHECK(modes[2].sum.far_share() <= installed_lit_far_share);
}

/// A copy of a model with every primitive that draws filled with a colour
/// of its own, numbered in the model's order from 2, past the image key,
/// round again past the palette's last entry, so that a picture of it names
/// the face each pixel shows. A textured quad is filled so; a textured
/// primitive of other corners, which draws nothing, keeps drawing nothing.
///
/// @param source the model
/// @return the numbered copy
std::shared_ptr<const Model> numbered_model(const Model& source) {
    constexpr int first_number = 2;
    constexpr int numbers = OA_PALETTE_COLORS - first_number;
    constexpr std::size_t quad_corners = 4;
    auto model = std::make_shared<Model>(source);
    int number = 0;
    for (Object& object : model->objects)
        for (Primitive& drawn : object.primitives) {
            const bool draws =
                drawn.is_colored != 0 ||
                (!drawn.texture_name.empty() && drawn.vertex_indices.size() == quad_corners);
            drawn.texture_name.clear();
            drawn.is_colored = draws ? 1 : 0;
            drawn.color_index = first_number + number++ % numbers;
        }
    return model;
}

/// A palette whose entries all differ, each channel a different multiple
/// of the entry's number, so that no two faces numbered apart look alike.
oa::Palette numbered_palette() {
    oa::Palette palette{};
    for (int i = 0; i < OA_PALETTE_COLORS; ++i)
        palette.entries[i] = {
            static_cast<uint8_t>((i * 53) % 256),
            static_cast<uint8_t>((i * 97 + 31) % 256),
            static_cast<uint8_t>((i * 151 + 77) % 256),
            0
        };
    return palette;
}

/// Whether a unit's every vertex lies within the depths its depth plane's
/// byte holds: a taller model's top wraps round to the bottom of the plane
/// in the processor's picture, which the card's order does not follow.
bool depths_in_plane(const Instance& instance) {
    for (const auto& piece : instance.pieces())
        for (const FixedVector3& vertex : piece.transformed_vertices) {
            const int32_t depth = oa::present::scene::model_depth_base + (vertex.y >> 16);
            if (depth < 0 || depth > UINT8_MAX)
                return false;
        }
    return true;
}

/// Every unit model of the installation with a depth plane, each face in a
/// colour of its own, at rest and with its pieces below the root turned
/// about the upright axis and drawn as moving pieces: the face the card
/// shows at each pixel inside a face of the processor's raster is held to
/// the processor's, over all of them and on each.
void test_installed_unit_faces(oa::AssetStore& assets) {
    Scene scene(numbered_palette());
    scene.width = installed_width;
    scene.height = installed_height;
    scene.tick = 100;
    Card card(scene);
    ProcessorPicture processor;
    std::size_t models = 0;
    std::size_t out_of_plane = 0;
    ShownFaces total;
    std::string worst;
    double worst_share = 0.0;
    uint16_t slot = 1;
    for (const std::string& name : installed_unit_models(assets)) {
        const auto bytes = assets.load_file_contents("objects3d/" + name + ".3do");
        if (!bytes || bytes->empty())
            continue;
        auto loaded = oa::formats::objects3d::load_3do(std::as_bytes(std::span(*bytes)));
        if (!loaded.ok())
            continue;
        const std::shared_ptr<const Model> model = numbered_model(*loaded.value);
        bool counted = false;
        for (std::size_t pose = 0; pose <= installed_piece_turns.size(); ++pose) {
            scene.units.clear();
            SceneUnit& drawn_unit = scene.add_unit(model, slot, installed_x, installed_z);
            slot = static_cast<uint16_t>(slot % 8 + 1);
            const auto pieces = drawn_unit.instance.pieces();
            if (pieces.empty())
                break;
            drawn_unit.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
            if (pose != 0) {
                for (std::size_t i = 1; i < pieces.size(); ++i) {
                    pieces[i].rotation.xz = installed_piece_turns[pose - 1];
                    pieces[i].flags = static_cast<uint16_t>(pieces[i].flags & ~piece_cached);
                }
                drawn_unit.instance.rebuild_transforms();
            }
            if (!depths_in_plane(drawn_unit.instance)) {
                if (pose == 0)
                    ++out_of_plane;
                break;
            }
            counted = true;
            scene.begin_frame(processor, 0);
            scene.plan_unit(drawn_unit);
            scene.raster_processor(processor);
            std::ignore = card.raster(scene);
            const ShownFaces shown = shown_faces(card.frame, processor, scene);
            total.inside += shown.inside;
            total.other += shown.other;
            const double share = shown.inside != 0 ? static_cast<double>(shown.other) /
                                                         static_cast<double>(shown.inside)
                                                   : 0.0;
            if (share > worst_share) {
                worst_share = share;
                worst = name;
            }
            if (shown.other > installed_model_other_face_pixels &&
                share > installed_model_other_face_share) {
                std::fprintf(
                    stderr,
                    "%s, pose %zu: %zu of %zu pixels inside faces show another\n",
                    name.c_str(),
                    pose,
                    shown.other,
                    shown.inside
                );
                OA_CHECK(false);
            }
        }
        if (counted)
            ++models;
        OA_CHECK(card.stage.error().empty());
    }
    const double share = total.inside != 0
                             ? static_cast<double>(total.other) / static_cast<double>(total.inside)
                             : 1.0;
    std::printf(
        "faces: %zu models with a depth plane, %zu left out as their depths pass the plane's "
        "byte; %zu pixels inside faces, %zu showing another (%.3f%%); worst %s %.1f%%\n",
        models,
        out_of_plane,
        total.inside,
        total.other,
        100.0 * share,
        worst.c_str(),
        100.0 * worst_share
    );
    OA_CHECK(models >= least_installed_models);
    OA_CHECK(share <= installed_other_face_share);
}

/// Readies the same cached-image invalidation and pixel plan as an ordinary frame.
void plan_cached_body(
    Scene& scene, SceneUnit& actor, ProcessorPicture& processor, uint16_t flags = 0
) {
    draw::note_piece_changes(scene.ref(actor));
    ++scene.tick;
    scene.begin_frame(processor, flags);
    scene.plan_unit(actor);
}

/// Complete current cached images retain the processor's picture and transparent gaps.
void test_cached_body_image() {
    constexpr float zoom = 1.0F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    scene.raster_processor(processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto shown = candidate.raster(scene, zoom);
    OA_CHECK(candidate.frame.vertices.size() == 4);
    OA_CHECK(candidate.frame.indices.size() == 6);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_vertices == 6);
    OA_CHECK(candidate.frame.batches.back().blend == card::Blend::alpha_premultiplied);
    check_exact("complete cached body", compare(shown, processor, scene));
    OA_CHECK(pixels_with_alpha(shown, 0) > 0);
    const auto uploads = candidate.stage.counts().page_uploads;
    const auto decodes = candidate.stage.body_image_pages().statistics().decodes;
    const auto builds = actor.state.image_builds;
    plan_cached_body(scene, actor, processor);
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom).rgba == shown.rgba);
    OA_CHECK(candidate.stage.counts().page_uploads == uploads);
    OA_CHECK(candidate.stage.body_image_pages().statistics().decodes == decodes);
    OA_CHECK(actor.state.image_builds == builds);
}

/// A model of scattered bits of a pixel or two, as a heap of rubble is.
std::shared_ptr<Model> rubble_model() {
    constexpr int32_t bit = 3 * unit / 2;
    constexpr int32_t apart = 3 * unit;
    constexpr int32_t half_row = 4;
    auto model = std::make_shared<Model>();
    Object object;
    for (int32_t row = -half_row; row <= half_row; ++row)
        for (int32_t column = -half_row; column <= half_row; ++column) {
            const int32_t x = column * apart;
            const int32_t z = row * apart;
            const auto first = static_cast<uint16_t>(object.vertices.size());
            object.vertices.insert(
                object.vertices.end(),
                {{x, 0, z}, {x, 0, z + bit}, {x + bit, 0, z + bit}, {x + bit, 0, z}}
            );
            std::vector<uint16_t> corners;
            for (uint16_t corner = 0; corner < 4; ++corner)
                corners.push_back(static_cast<uint16_t>(first + corner));
            object.primitives.push_back(
                primitive(std::move(corners), column % 2 == 0 ? ink : second_ink, nullptr)
            );
        }
    model->objects.push_back(std::move(object));
    return model;
}

/// A heap or a wreck of the map shows the game's own picture of it, which the
/// game smooths from one twice the size; a unit of the same model, and scenery
/// without a picture, are drawn from their faces.
void test_scenery_image() {
    Scene scene;
    auto& heap = scene.add_unit(rubble_model(), 1, unit_x, unit_z);
    heap.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : heap.instance.pieces())
        piece.flags |= piece_cached;
    heap.instance.rebuild_transforms();
    // The game smooths buildings and 3D scenery alone.
    heap.unit->flags |= OA_UNIT_FLAG_BUILDING;
    ProcessorPicture processor;
    const auto plan = [&](bool scenery) {
        draw::note_piece_changes(scene.ref(heap));
        ++scene.tick;
        scene.begin_frame(processor, draw::graphics_anti_alias);
        scene.plan_unit(heap);
        if (scenery) {
            scene.list.stand_ins.push_back(*heap.unit);
            scene.list.models.back().stand_in = 0;
            scene.list.models.back().on_map = true;
            scene.list.shown_map_width = scene.width;
            scene.list.shown_map_height = scene.height;
        }
    };
    plan(true);
    scene.raster_processor(processor);
    Card card(scene);
    card.stage.begin_frame();
    const auto shown = card.raster(scene);
    OA_CHECK(card.frame.vertices.size() == 4);
    OA_CHECK(pixels_with_alpha(shown, 255) > 0);
    check_exact("a heap of rubble", compare(shown, processor, scene));

    scene.list.models.back().plan.model.from_image = false;
    card.stage.begin_frame();
    std::ignore = card.raster(scene);
    OA_CHECK(card.frame.vertices.size() > 4);

    plan(false);
    card.stage.begin_frame();
    std::ignore = card.raster(scene);
    OA_CHECK(card.frame.vertices.size() > 4);
}

/// Mutable persistent headers and buffers never freeze their admitted image pixels.
void test_cached_body_image_revisions() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    auto before = candidate.raster(scene, zoom);
    const auto* header = &actor.state.image.sprite;
    const auto* buffer = actor.state.image.sprite.data;
    for (const bool revision : {true, false}) {
        auto& image = actor.state.image.sprite;
        auto* pixels = static_cast<uint8_t*>(image.data);
        for (size_t at = 0; at < size_t{image.width} * image.height; ++at)
            if (pixels[at] != draw::image_key)
                pixels[at] = revision ? third_ink : fourth_ink;
        if (revision)
            ++actor.state.image_builds;
        plan_cached_body(scene, actor, processor);
        candidate.stage.begin_frame();
        const auto changed = candidate.raster(scene, zoom);
        OA_CHECK(&actor.state.image.sprite == header);
        OA_CHECK(actor.state.image.sprite.data == buffer);
        OA_CHECK(candidate.frame.indices.size() == 6);
        OA_CHECK(changed.rgba != before.rgba);
        before = changed;
    }
    const auto builds = actor.state.image_builds;
    actor.instance.pieces()[1].translation.x += 2 * unit;
    actor.instance.rebuild_transforms();
    plan_cached_body(scene, actor, processor);
    candidate.stage.begin_frame();
    const auto moved = candidate.raster(scene, zoom);
    OA_CHECK(actor.state.image_builds > builds);
    OA_CHECK(candidate.frame.indices.size() == 6);
    OA_CHECK(moved.rgba != before.rgba);
}

/// Palette changes and a reused unit slot cannot inherit stale image cells.
void test_cached_body_image_identity() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto original = candidate.raster(scene, zoom);
    scene.gamma = 1.5F;
    set_colours(candidate.stage, scene, scene.gamma);
    plan_cached_body(scene, actor, processor);
    candidate.stage.begin_frame();
    const auto gamma = candidate.raster(scene, zoom);
    OA_CHECK(gamma.rgba != original.rgba);
    OA_CHECK(candidate.frame.indices.size() == 6);
    scene.units.clear();
    auto model = body_lod_model();
    for (auto& object : model->objects)
        for (auto& face : object.primitives)
            face.color_index = fourth_ink;
    auto& replacement = scene.add_unit(model, 1, unit_x + 5, unit_z);
    replacement.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    replacement.unit->type_index = 2;
    for (auto& piece : replacement.instance.pieces())
        piece.flags |= piece_cached;
    replacement.instance.rebuild_transforms();
    plan_cached_body(scene, replacement, processor);
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom).rgba != gamma.rgba);
    OA_CHECK(candidate.frame.indices.size() == 6);
    OA_CHECK(candidate.stage.body_image_pages().memory().frames == 1);
    OA_CHECK(
        candidate.stage.body_image_pages().limits().largest_memory_limit <= size_t{32} * 1024 * 1024
    );
}

/// Camera phase, supersampling and clipping retain the cached image's ordinary anchor.
void test_cached_body_image_anchor() {
    constexpr float zoom = 0.5F;
    constexpr float scale = 2.0F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, 8, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom * scale);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    full::SceneView view;
    view.zoom = zoom;
    view.scale = scale;
    view.width = static_cast<int32_t>(scene.width * zoom);
    view.height = static_cast<int32_t>(scene.height * zoom);
    view.camera_x = 6;
    view.camera_y = 10;
    view.origin_x = 3.25F;
    view.origin_y = 5.5F;
    view.offset = {0.25, 0.5};
    const auto shown = raster_seeded_body_view(candidate, scene, view, 0, 0, false);
    OA_CHECK(candidate.frame.vertices.size() == 4);
    OA_CHECK(candidate.frame.indices.size() == 6);
    const auto& image = actor.state.image.sprite;
    const float left = 3.0F + float(8 - view.camera_x - image.origin_x);
    const float top = 5.0F + float(unit_z - view.camera_y - image.origin_y);
    OA_CHECK(std::abs(candidate.frame.vertices[0].x - left) < 0.0001F);
    OA_CHECK(std::abs(candidate.frame.vertices[0].y - top) < 0.0001F);
    OA_CHECK(candidate.frame.vertices[0].x < candidate.frame.batches.back().scissor.x);
    OA_CHECK(pixels_with_alpha(shown, 255) > 0);
}

/// Uncached visible pieces and uncached hidden ancestors retain live geometry.
void test_cached_body_image_mixed_fallbacks() {
    constexpr float zoom = 0.75F;
    for (const bool hidden_parent : {false, true}) {
        Scene scene;
        auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        for (auto& piece : actor.instance.pieces())
            piece.flags |= piece_cached;
        if (hidden_parent)
            actor.instance.pieces()[0].flags &=
                static_cast<uint16_t>(~(piece_cached | piece_visible));
        else
            actor.instance.pieces()[1].flags &= static_cast<uint16_t>(~piece_cached);
        actor.instance.rebuild_transforms();
        ProcessorPicture processor;
        plan_cached_body(scene, actor, processor);
        Card candidate(scene, zoom);
        candidate.stage.set_body_lod_enabled(true);
        candidate.stage.begin_frame();
        const auto before = candidate.raster(scene, zoom);
        OA_CHECK(candidate.stage.body_image_pages().memory().frames == 0);
        actor.instance.pieces()[hidden_parent ? 0 : 1].translation.x += 3 * unit;
        actor.instance.rebuild_transforms();
        plan_cached_body(scene, actor, processor);
        candidate.stage.begin_frame();
        OA_CHECK(candidate.raster(scene, zoom).rgba != before.rgba);
        OA_CHECK(candidate.stage.body_image_pages().memory().frames == 0);
    }
}

/// A revision after admission keeps the first packet's page intact and uses geometry.
void test_cached_body_image_held_revision() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    full::SceneView view;
    view.zoom = zoom;
    view.width = candidate.canvas.width;
    view.height = candidate.canvas.height;
    const auto inputs = scene.inputs();
    const auto draw = scene.list.draws.front();
    candidate.stage.emit_draw(inputs, view, draw, candidate.executor, candidate.frame);
    OA_CHECK(candidate.frame.vertices.size() == 4);
    OA_CHECK(candidate.frame.indices.size() == 6);
    const auto vertices = candidate.frame.vertices;
    const auto atlas_pixels = candidate.stage.body_image_pages().pages()[0].texels;
    const auto uploads = candidate.stage.counts().page_uploads;
    auto& image = actor.state.image.sprite;
    auto* pixels = static_cast<uint8_t*>(image.data);
    for (size_t at = 0; at < size_t{image.width} * image.height; ++at)
        if (pixels[at] != draw::image_key)
            pixels[at] = fourth_ink;
    ++actor.state.image_builds;
    candidate.stage.emit_draw(scene.inputs(), view, draw, candidate.executor, candidate.frame);
    OA_CHECK(candidate.frame.indices.size() > 6);
    OA_CHECK(candidate.stage.counts().page_uploads == uploads);
    OA_CHECK(candidate.stage.body_image_pages().pages()[0].texels == atlas_pixels);
    ++actor.unit->type_index;
    candidate.stage.emit_draw(scene.inputs(), view, draw, candidate.executor, candidate.frame);
    OA_CHECK(candidate.stage.counts().page_uploads == uploads);
    OA_CHECK(candidate.stage.body_image_pages().pages()[0].texels == atlas_pixels);
    for (size_t at = 0; at < vertices.size(); ++at)
        OA_CHECK(vertex_words(candidate.frame.vertices[at]) == vertex_words(vertices[at]));
    OA_CHECK(candidate.stage.upload(candidate.executor));
    OA_CHECK(card::check_frame(candidate.frame).empty());
}

/// A failed new-image admission cannot alias a later return to the previous pixels.
void test_cached_body_image_failed_revision() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto original = candidate.raster(scene, zoom);
    auto& image = actor.state.image.sprite;
    const auto size = size_t{image.width} * image.height;
    auto* pixels = static_cast<uint8_t*>(image.data);
    const std::vector<uint8_t> saved_pixels(pixels, pixels + size);
    const auto revision = actor.state.image_builds;
    for (size_t at = 0; at < size; ++at)
        if (pixels[at] != draw::image_key)
            pixels[at] = fourth_ink;
    ++actor.state.image_builds;
    OA_CHECK(!candidate.executor.open(nullptr, 0));
    candidate.frame.reset();
    candidate.stage.begin_frame();
    full::SceneView view;
    view.zoom = zoom;
    view.width = candidate.canvas.width;
    view.height = candidate.canvas.height;
    candidate.stage.emit_draw(
        scene.inputs(), view, scene.list.draws.front(), candidate.executor, candidate.frame
    );
    OA_CHECK(candidate.frame.vertices.size() != 4);
    OA_CHECK(candidate.stage.error().empty());
    std::copy(saved_pixels.begin(), saved_pixels.end(), pixels);
    actor.state.image_builds = revision;
    OA_CHECK(candidate.executor.open(candidate.canvas.renderer, 0));
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom).rgba == original.rgba);
    OA_CHECK(candidate.frame.indices.size() == 6);
}

/// Atlas refusal and physical water intersections fall back without partial image packets.
void test_cached_body_image_refusals() {
    constexpr float zoom = 0.5F;
    for (uint32_t kind = 0; kind < 3; ++kind) {
        const bool wet = kind == 1;
        Scene scene;
        auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        for (auto& piece : actor.instance.pieces())
            piece.flags |= piece_cached;
        if (wet) {
            scene.world->game.sea_level = 4;
            scene.water_shimmer = 0.4F;
            actor.unit->position.y = 4 * unit;
            actor.instance.pieces()[1].translation.y = -8 * unit;
        }
        actor.instance.rebuild_transforms();
        ProcessorPicture processor;
        plan_cached_body(scene, actor, processor);
        if (kind == 2)
            scene.list.models.front().plan.model.from_image = false;
        Card reference(scene, zoom), candidate(scene, zoom, kind == 0 ? 128 : 0);
        candidate.stage.set_body_lod_enabled(true);
        candidate.stage.begin_frame();
        const auto shown = candidate.raster(scene, zoom);
        OA_CHECK(candidate.stage.body_image_pages().memory().frames == 0);
        OA_CHECK(candidate.stage.error().empty());
        OA_CHECK(pixels_with_alpha(shown, 255) > 0);
        if (wet) {
            reference.stage.begin_frame();
            OA_CHECK(shown.rgba == reference.raster(scene, zoom).rgba);
        }
    }
}

/// Cached bodies retain the original coarse geometry shadow pass exactly.
void test_cached_body_image_shadows() {
    constexpr float zoom = 0.5F;
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.unit->position.y = 4 * unit;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor, flags);
    Card reference(scene, zoom), candidate(scene, zoom);
    reference.stage.set_body_lod_enabled(true);
    candidate.stage.set_body_lod_enabled(true);
    auto snapshots = std::move(actor.state.pieces);
    reference.stage.begin_frame();
    std::ignore = reference.raster(scene, zoom);
    actor.state.pieces = std::move(snapshots);
    candidate.stage.begin_frame();
    std::ignore = candidate.raster(scene, zoom);
    const auto corners = candidate.stage.body_lod_counts().shadow_vertices;
    OA_CHECK(corners > 0);
    OA_CHECK(corners == reference.stage.body_lod_counts().shadow_vertices);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_vertices == 6);
    OA_CHECK(candidate.stage.shadows_through_target());
    for (size_t at = 0; at < corners; ++at) {
        OA_CHECK(candidate.frame.indices[at] == reference.frame.indices[at]);
        OA_CHECK(
            vertex_words(candidate.frame.vertices[at]) == vertex_words(reference.frame.vertices[at])
        );
    }
}

/// Plans every cached body in one ordinary world draw list.
void plan_cached_bodies(Scene& scene, ProcessorPicture& processor) {
    for (auto& actor : scene.units)
        draw::note_piece_changes(scene.ref(actor));
    ++scene.tick;
    scene.begin_frame(processor, 0);
    for (auto& actor : scene.units)
        scene.plan_unit(actor);
}

/// Whole-view admission uploads one dirty page for several current images.
void test_prepared_body_image_pages() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto model = body_lod_model();
    for (uint16_t slot = 1; slot <= 4; ++slot) {
        auto& actor = scene.add_unit(model, slot, unit_x - 40 + slot * 16, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        for (auto& piece : actor.instance.pieces())
            piece.flags |= piece_cached;
        actor.instance.rebuild_transforms();
    }
    ProcessorPicture processor;
    plan_cached_bodies(scene, processor);
    Card reference(scene, zoom), candidate(scene, zoom);
    reference.stage.set_body_lod_enabled(true);
    candidate.stage.set_body_lod_enabled(true);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    const auto ordinary = reference.raster(scene, zoom);
    const auto prepared = candidate.raster(scene, zoom, true, 0, 0, true);
    OA_CHECK(prepared.rgba == ordinary.rgba);
    check_body_frame_suffix(candidate.frame, reference.frame, 0, 0);
    OA_CHECK(candidate.stage.body_image_pages().memory().pages == 1);
    OA_CHECK(candidate.stage.counts().page_uploads == 1);
    OA_CHECK(reference.stage.counts().page_uploads == 4);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 4);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_vertices == 24);
    const auto warm_uploads = candidate.stage.counts().page_uploads;
    plan_cached_bodies(scene, processor);
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom, true, 0, 0, true).rgba == prepared.rgba);
    OA_CHECK(candidate.stage.counts().page_uploads == warm_uploads);
    for (auto& actor : scene.units) {
        actor.instance.pieces()[1].translation.x += 2 * unit;
        actor.instance.rebuild_transforms();
    }
    plan_cached_bodies(scene, processor);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    const auto before_reference = reference.stage.counts().page_uploads;
    const auto moved_reference = reference.raster(scene, zoom);
    const auto moved = candidate.raster(scene, zoom, true, 0, 0, true);
    OA_CHECK(moved.rgba == moved_reference.rgba);
    check_body_frame_suffix(candidate.frame, reference.frame, 0, 0);
    OA_CHECK(candidate.stage.counts().page_uploads == warm_uploads + 1);
    OA_CHECK(reference.stage.counts().page_uploads == before_reference + 4);
}

/// A prepared miss or changed water context emits geometry without another image upload.
void test_prepared_body_image_changes() {
    constexpr float zoom = 0.5F;
    for (uint32_t kind = 0; kind < 3; ++kind) {
        const bool water_change = kind == 1;
        Scene scene;
        auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        actor.unit->position.y = 4 * unit;
        scene.world->game.sea_level = 4;
        for (auto& piece : actor.instance.pieces())
            piece.flags |= piece_cached;
        if (water_change)
            actor.instance.pieces()[1].translation.y = -8 * unit;
        actor.instance.rebuild_transforms();
        ProcessorPicture processor;
        plan_cached_body(scene, actor, processor);
        Card reference(scene, zoom), candidate(scene, zoom);
        candidate.stage.set_body_lod_enabled(true);
        candidate.stage.begin_frame();
        full::SceneView view;
        view.zoom = zoom;
        view.width = candidate.canvas.width;
        view.height = candidate.canvas.height;
        candidate.stage.prepare_body_images(scene.inputs(), view, candidate.executor);
        OA_CHECK(
            candidate.frame.vertices.empty() && candidate.frame.indices.empty() &&
            candidate.frame.batches.empty()
        );
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_vertices == 0);
        const auto uploads = candidate.stage.counts().page_uploads;
        if (water_change) {
            scene.water_shimmer = 0.4F;
            // Repeated preparation must rerun the physical water proof,
            // rather than reusing the first pass's dry distance choice.
            candidate.stage.prepare_body_images(scene.inputs(), view, candidate.executor);
        } else if (kind == 2) {
            // Keep timing and view inputs identical while publishing a new
            // pose whose physical extent requires the original mesh.
            actor.instance.pieces()[1].translation.x = 50 * unit;
            actor.instance.rebuild_transforms();
            draw::note_piece_changes(scene.ref(actor));
            scene.begin_frame(processor, 0);
            scene.plan_unit(actor);
        } else {
            auto& image = actor.state.image.sprite;
            auto* pixels = static_cast<uint8_t*>(image.data);
            for (size_t at = 0; at < size_t{image.width} * image.height; ++at)
                if (pixels[at] != draw::image_key)
                    pixels[at] = fourth_ink;
            ++actor.state.image_builds;
        }
        const auto shown = candidate.raster(scene, zoom);
        OA_CHECK(candidate.frame.vertices.size() != 4);
        OA_CHECK(candidate.stage.counts().page_uploads == uploads);
        if (water_change || kind == 2) {
            reference.stage.begin_frame();
            OA_CHECK(shown.rgba == reference.raster(scene, zoom).rgba);
            OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
        }
    }
}

/// A failed batch upload followed by pixel reversion cannot expose an unuploaded cell.
void test_prepared_body_image_failure() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto original = candidate.raster(scene, zoom, true, 0, 0, true);
    auto& image = actor.state.image.sprite;
    auto* pixels = static_cast<uint8_t*>(image.data);
    const std::vector<uint8_t> saved(pixels, pixels + size_t{image.width} * image.height);
    const auto revision = actor.state.image_builds;
    for (size_t at = 0; at < saved.size(); ++at)
        if (pixels[at] != draw::image_key)
            pixels[at] = fourth_ink;
    ++actor.state.image_builds;
    OA_CHECK(!candidate.executor.open(nullptr, 0));
    candidate.stage.begin_frame();
    candidate.frame.reset();
    full::SceneView view;
    view.zoom = zoom;
    view.width = candidate.canvas.width;
    view.height = candidate.canvas.height;
    candidate.stage.prepare_body_images(scene.inputs(), view, candidate.executor);
    const auto uploads = candidate.stage.counts().page_uploads;
    candidate.stage.emit_draw(
        scene.inputs(), view, scene.list.draws.front(), candidate.executor, candidate.frame
    );
    OA_CHECK(candidate.frame.vertices.size() != 4);
    OA_CHECK(candidate.stage.error().empty());
    OA_CHECK(candidate.stage.counts().page_uploads == uploads);
    std::copy(saved.begin(), saved.end(), pixels);
    actor.state.image_builds = revision;
    OA_CHECK(candidate.executor.open(candidate.canvas.renderer, 0));
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom, true, 0, 0, true).rgba == original.rgba);
    OA_CHECK(candidate.frame.indices.size() == 6);
}

/// A second preparation preserves cells held by earlier quads in the same frame.
void test_prepared_body_image_held_revision() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    for (auto& piece : actor.instance.pieces())
        piece.flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    plan_cached_body(scene, actor, processor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    full::SceneView view;
    view.zoom = zoom;
    view.width = candidate.canvas.width;
    view.height = candidate.canvas.height;
    candidate.stage.prepare_body_images(scene.inputs(), view, candidate.executor);
    candidate.stage.emit_draw(
        scene.inputs(), view, scene.list.draws.front(), candidate.executor, candidate.frame
    );
    OA_CHECK(candidate.frame.indices.size() == 6);
    const auto held = candidate.stage.body_image_pages().pages()[0].texels;
    const auto uploads = candidate.stage.counts().page_uploads;
    auto& image = actor.state.image.sprite;
    auto* pixels = static_cast<uint8_t*>(image.data);
    for (size_t at = 0; at < size_t{image.width} * image.height; ++at)
        if (pixels[at] != draw::image_key)
            pixels[at] = fourth_ink;
    ++actor.state.image_builds;
    candidate.stage.prepare_body_images(scene.inputs(), view, candidate.executor);
    candidate.stage.emit_draw(
        scene.inputs(), view, scene.list.draws.front(), candidate.executor, candidate.frame
    );
    OA_CHECK(candidate.frame.indices.size() > 6);
    OA_CHECK(candidate.stage.body_image_pages().pages()[0].texels == held);
    OA_CHECK(candidate.stage.counts().page_uploads == uploads);
}

/// Keeps near meshes exact, reduces small bodies and follows uncached moving pieces.
void test_animated_body_lod() {
    constexpr float far_zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.instance.pieces()[0].flags |= piece_cached;
    actor.instance.pieces()[1].flags &= static_cast<uint16_t>(~piece_cached);
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    Card near_reference(scene, 2.0F), near_candidate(scene, 2.0F);
    near_candidate.stage.set_body_lod_enabled(true);
    near_reference.stage.begin_frame();
    near_candidate.stage.begin_frame();
    OA_CHECK(near_candidate.raster(scene, 2.0F).rgba == near_reference.raster(scene, 2.0F).rgba);
    OA_CHECK(near_candidate.stage.body_lod_counts().body_lod_models == 0);
    Card reference(scene, far_zoom), candidate(scene, far_zoom);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    candidate.stage.set_body_lod_enabled(true);
    const auto ordinary = reference.raster(scene, far_zoom);
    const auto reduced = candidate.raster(scene, far_zoom);
    OA_CHECK(pixels_with_alpha(ordinary, 255) > 0);
    OA_CHECK(pixels_with_alpha(reduced, 255) > 0);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    OA_CHECK(candidate.stage.body_lod_counts().full_mesh_models == 0);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_vertices == candidate.frame.indices.size());
    OA_CHECK(candidate.frame.indices.size() < reference.frame.indices.size());
    const auto image_builds = actor.state.image_builds;
    std::vector<std::array<float, 2>> before;
    for (const auto& vertex : candidate.frame.vertices)
        before.push_back({vertex.x, vertex.y});
    actor.instance.pieces()[1].translation.x += 3 * unit;
    actor.instance.rebuild_transforms();
    ++scene.tick;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    candidate.stage.begin_frame();
    const auto moved = candidate.raster(scene, far_zoom);
    OA_CHECK(actor.state.image_builds == image_builds);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    OA_CHECK(moved.rgba != reduced.rgba);
    bool moved_vertex = before.size() != candidate.frame.vertices.size();
    for (size_t at = 0; at < std::min(before.size(), candidate.frame.vertices.size()); ++at)
        moved_vertex |= before[at] !=
                        std::array{candidate.frame.vertices[at].x, candidate.frame.vertices[at].y};
    OA_CHECK(moved_vertex);
    candidate.stage.set_body_lod_enabled(false);
    candidate.stage.begin_frame();
    reference.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, far_zoom).rgba == reference.raster(scene, far_zoom).rgba);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
}

/// Selection and unused helper vertices do not enlarge a drawable body's LOD bounds.
void test_body_lod_drawable_bounds() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto model = body_lod_model();
    auto& root = model->objects.front();
    root.vertices.insert(
        root.vertices.end(),
        {{1000 * unit, 0, 0}, {1001 * unit, 0, 0}, {1000 * unit, unit, 0}, {-1000 * unit, 0, 0}}
    );
    root.selection_primitive = static_cast<int32_t>(root.primitives.size());
    root.primitives.push_back(primitive({8, 9, 10}, third_ink, nullptr));
    auto& actor = scene.add_unit(model, 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.instance.pieces()[0].flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto shown = candidate.raster(scene, zoom);
    OA_CHECK(pixels_with_alpha(shown, 255) > 0);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
}

/// Each piece's shared source ordinals retain their own live posed extent.
void test_body_lod_piece_bounds() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.instance.pieces()[0].flags |= piece_cached;
    actor.instance.pieces()[1].flags &= static_cast<uint16_t>(~piece_cached);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    ProcessorPicture processor;
    size_t warm_bytes{};
    for (uint32_t frame = 0; frame < 8; ++frame) {
        const bool extended = frame % 2 == 0;
        actor.instance.pieces()[1].translation.x = extended ? 50 * unit : 0;
        actor.instance.rebuild_transforms();
        ++scene.tick;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        candidate.stage.begin_frame();
        std::ignore = candidate.raster(scene, zoom);
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == (extended ? 0U : 1U));
        OA_CHECK(candidate.stage.body_lod_counts().full_mesh_models == (extended ? 1U : 0U));
        if (frame == 1)
            warm_bytes = candidate.stage.mesh_bytes();
        if (frame > 1)
            OA_CHECK(candidate.stage.mesh_bytes() == warm_bytes);
    }
}

/// Coarse faces keep bounded texture sampling and moving pieces' running frames.
void test_body_lod_textures() {
    constexpr float zoom = 0.5F;
    for (const bool keyed : {false, true}) {
        TextureFixture textures(true);
        if (keyed)
            for (auto& pixels : textures.texels)
                (*pixels)[0] = draw::image_key;
        Scene scene(gray_palette(), std::move(textures.library));
        auto model = body_lod_model();
        for (auto& object : model->objects)
            for (auto& face : object.primitives) {
                face.is_colored = 0;
                face.texture_name = "blink";
            }
        auto& actor = scene.add_unit(model, 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        actor.instance.pieces()[0].flags |= piece_cached;
        actor.instance.pieces()[1].flags &= static_cast<uint16_t>(~piece_cached);
        actor.instance.rebuild_transforms();
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        Card reference(scene, zoom), candidate(scene, zoom);
        reference.stage.begin_frame();
        candidate.stage.begin_frame();
        candidate.stage.set_body_lod_enabled(true);
        const auto ordinary = reference.raster(scene, zoom);
        const auto reduced = candidate.raster(scene, zoom);
        if (keyed) {
            OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
            OA_CHECK(reduced.rgba == ordinary.rgba);
            continue;
        }
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
        OA_CHECK(candidate.frame.indices.size() < reference.frame.indices.size());
        OA_CHECK(pixels_with_alpha(reduced, 255) > 0);
        for (const auto& vertex : candidate.frame.vertices) {
            OA_CHECK(std::isfinite(vertex.u) && vertex.u >= 0 && vertex.u <= 1);
            OA_CHECK(std::isfinite(vertex.v) && vertex.v >= 0 && vertex.v <= 1);
        }
        draw::step_texture_animations(scene.library);
        draw::step_texture_animations(scene.library);
        ++scene.tick;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        candidate.stage.begin_frame();
        OA_CHECK(candidate.raster(scene, zoom).rgba != reduced.rgba);
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    }
}

/// Geometry shadows use the same coarse animated support points as the body.
void test_body_lod_shadows() {
    constexpr float zoom = 0.5F;
    constexpr uint16_t flags = draw::graphics_shadows | draw::graphics_vehicle_shadows;
    Scene scene;
    auto& actor = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    actor.unit->position.y = 4 * unit;
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.instance.pieces()[0].flags |= piece_cached;
    actor.instance.pieces()[1].flags |= piece_cached;
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    scene.begin_frame(processor, flags);
    scene.plan_unit(actor);
    Card reference(scene, zoom), candidate(scene, zoom);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    candidate.stage.set_body_lod_enabled(true);
    std::ignore = reference.raster(scene, zoom);
    const auto shown = candidate.raster(scene, zoom);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    OA_CHECK(candidate.stage.body_lod_counts().shadow_vertices > 0);
    OA_CHECK(
        candidate.stage.body_lod_counts().shadow_vertices <
        reference.stage.body_lod_counts().shadow_vertices
    );
    OA_CHECK(candidate.stage.shadows_through_target());
    OA_CHECK(pixels_with_alpha(shown, 255) > 0);
    OA_CHECK(candidate.frame.indices.size() < reference.frame.indices.size());
}

/// Leaves special materials, construction, water and carried models on the original path.
void test_body_lod_fallbacks() {
    constexpr float zoom = 0.5F;
    for (uint32_t kind = 0; kind < 7; ++kind) {
        Scene scene;
        auto model = body_lod_model();
        if (kind == 4)
            model->objects.front().primitives.front().color_index = draw::image_key;
        auto& actor = scene.add_unit(model, 1, unit_x, unit_z);
        actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
        actor.instance.pieces()[0].flags |= piece_cached;
        if (kind == 0)
            actor.unit->state_flags |= draw::unit_state_cloaked;
        if (kind == 1)
            actor.unit->build_remaining = 0.5F;
        if (kind == 2) {
            scene.world->game.sea_level = 4;
            actor.unit->owner_index = scene.world->game.viewpoint_player;
        }
        if (kind == 3)
            actor.unit->flags |= OA_UNIT_FLAG_BUILDING;
        if (kind == 5) {
            scene.water_shimmer = 0.5F;
            scene.world->game.sea_level = 4;
            actor.unit->position.y = 4 * unit;
            actor.instance.pieces()[1].translation.y = -8 * unit;
            actor.instance.rebuild_transforms();
        }
        std::vector<float> reflected;
        if (kind == 6)
            scene.vertex_heights = &reflected;
        ProcessorPicture processor;
        scene.begin_frame(processor, 0);
        scene.plan_unit(actor);
        Card reference(scene, zoom), candidate(scene, zoom);
        reference.stage.begin_frame();
        candidate.stage.begin_frame();
        candidate.stage.set_body_lod_enabled(true);
        OA_CHECK(candidate.raster(scene, zoom).rgba == reference.raster(scene, zoom).rgba);
        OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
    }
}

/// Map-wide shimmer permits a dry animated hull but retains a waterline crossing mesh.
void test_body_lod_dry_shimmer() {
    constexpr float zoom = 0.5F;
    Scene scene;
    scene.water_shimmer = 0.5F;
    scene.world->game.sea_level = 4;
    auto model = body_lod_model();
    // A helper vertex which no drawable face references cannot touch the water.
    model->objects.front().vertices.push_back({0, -100 * unit, 0});
    auto& actor = scene.add_unit(model, 1, unit_x, unit_z);
    actor.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    actor.unit->position.y = 4 * unit;
    actor.instance.pieces()[0].flags |= piece_cached;
    actor.instance.pieces()[1].flags &= static_cast<uint16_t>(~piece_cached);
    actor.instance.rebuild_transforms();
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    Card candidate(scene, zoom);
    candidate.stage.set_body_lod_enabled(true);
    candidate.stage.begin_frame();
    const auto dry = candidate.raster(scene, zoom);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 1);
    OA_CHECK(pixels_with_alpha(dry, 255) > 0);
    // The unit's origin stays at sea level while an animated piece dips below it.
    actor.instance.pieces()[1].translation.y = -8 * unit;
    actor.instance.rebuild_transforms();
    ++scene.tick;
    scene.begin_frame(processor, 0);
    scene.plan_unit(actor);
    Card reference(scene, zoom);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    OA_CHECK(candidate.raster(scene, zoom).rgba == reference.raster(scene, zoom).rgba);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
}

/// Carried bodies retain the original composite image and depth ordering.
void test_body_lod_carried_fallback() {
    constexpr float zoom = 0.5F;
    Scene scene;
    auto& carrier = scene.add_unit(body_lod_model(), 1, unit_x, unit_z);
    auto& cargo = scene.add_unit(square_model(second_ink), 2, unit_x + 4, unit_z);
    carrier.unit->flags2 |= OA_UNIT_FLAG2_Z_BUFFER;
    carrier.unit->attach_first_child = oa::oa_ref_from_index(2);
    cargo.unit->attach_parent = oa::oa_ref_from_index(1);
    cargo.unit->position.y = 6 * unit;
    ProcessorPicture processor;
    scene.begin_frame(processor, 0);
    scene.plan_unit(carrier);
    scene.plan_unit(cargo);
    OA_CHECK(!scene.list.models.front().plan.model.carried.empty());
    Card reference(scene, zoom), candidate(scene, zoom);
    reference.stage.begin_frame();
    candidate.stage.begin_frame();
    candidate.stage.set_body_lod_enabled(true);
    OA_CHECK(candidate.raster(scene, zoom).rgba == reference.raster(scene, zoom).rgba);
    OA_CHECK(candidate.stage.body_lod_counts().body_lod_models == 0);
}

} // namespace

#include "polygon_shape_serialization_test.inc"

int main(int argc, char** argv) {
    if (!SDL_Init(0)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (oa::test::game_data_requested(argc, argv)) {
        oa::AssetStore assets = oa::test::require_game_assets("the installed unit models");
        // A model named after --data is dumped, for a diagnosis.
        test_installed_unit_models(assets, argc > 2 ? argv[2] : nullptr);
        test_installed_unit_faces(assets);
    } else {
        test_polygon_shape_serialization();
        test_polygon_shape_frame_references();
        test_polygon_shape_animated_frames();
        test_polygon_shape_disabled_control();
        test_cached_body_image();
        test_scenery_image();
        test_cached_body_image_revisions();
        test_cached_body_image_identity();
        test_cached_body_image_anchor();
        test_cached_body_image_mixed_fallbacks();
        test_cached_body_image_held_revision();
        test_cached_body_image_failed_revision();
        test_cached_body_image_refusals();
        test_cached_body_image_shadows();
        test_prepared_body_image_pages();
        test_prepared_body_image_changes();
        test_prepared_body_image_failure();
        test_prepared_body_image_held_revision();
        test_animated_body_lod();
        test_body_lod_drawable_bounds();
        test_body_lod_piece_bounds();
        test_body_lod_textures();
        test_body_lod_shadows();
        test_body_lod_fallbacks();
        test_body_lod_dry_shimmer();
        test_body_lod_carried_fallback();
        test_shared_plane_order_population();
        test_distinct_plane_order_capacity();
        test_plane_order_digest_collisions();
        test_plane_order_memory_bound();
        test_square();
        test_colour_sets();
        test_repeated_draw_storage();
        test_offscreen_body_emission();
        test_visible_animated_body_beyond_anchor();
        test_visible_cargo_beyond_carrier();
        test_body_cull_view_boundaries();
        test_shadow_from_offscreen_body();
        test_offscreen_reflection_and_shimmer_geometry();
        test_offscreen_body_preserves_strip_transition();
        test_offscreen_body_preserves_later_material_pixels();
        test_direct_body_frame_append();
        test_direct_triangle_strip_boundaries();
        test_direct_body_cut_and_hole_fallbacks();
        test_back_face();
        test_textured();
        test_textured_trapezoid();
        test_shared_solid_materials();
        test_depth_sorted();
        test_resting_on_depth_plane();
        test_shared_depth_plane_geometry();
        test_prepared_draws();
        test_kept_draws();
        test_kept_while_camera_moves();
        test_prepared_lit_buildings();
        test_no_order_shows();
        test_authored_texture_shading();
        test_shade_rows_out_of_room();
        test_shade_row_seams();
        test_lit_building();
        test_cloaked();
        test_nanoframe();
        test_directional_preview_scan();
        test_preview_scan_occlusion();
        test_preview_scan_tall_model();
        test_nanoframe_zoomed_out();
        test_nanoframe_pulse_lag();
        test_mobile_nanoframe_once_built();
        test_underwater();
        test_water_shimmer();
        test_vertex_heights();
        test_partial_water_model();
        test_waterline_face_split();
        test_water_attenuation_and_contact();
        test_digger();
        test_clearing();
        test_clearing_found_once();
        test_clearing_apart();
        test_carried();
        test_shadows();
        test_aircraft_shadows();
        test_game_shadows();
        test_shadows_over_ground_pass();
        test_unfinished_building_shadow();
        test_faded_shadows();
        test_underwater_projectile();
        test_flat_objects();
        test_pages_and_gamma();
        test_pack_colours();
        test_pack_cut_out();
        test_pack_team_colours();
        test_pack_lit_rows();
        test_pack_nanoframe();
        test_zoom();
        test_bounds();
    }
    SDL_Quit();
    return oa::test::check_exit_status();
}
