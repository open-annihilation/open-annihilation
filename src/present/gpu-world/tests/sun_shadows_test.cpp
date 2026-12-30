// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The sun's view, fitted and snapped, and the samples a frame stores.
// The L and the hole are fixed rectangles. The raster is the test's.
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;

materials::MapLight sun_of(uint8_t x, uint8_t y, uint8_t z) {
    materials::MapLight light;
    light.enabled = true;
    light.sun_x = x;
    light.sun_y = y;
    light.sun_z = z;
    return light;
}

// A rectangle standing on the ground: x and z half-open, height [0, 20].
struct Bar {
    float x0{};
    float z0{};
    float x1{};
    float z1{};
};

struct Projected {
    float x{};
    float y{};
    float depth{};
};

Projected project(const float rows[16], float x, float y, float z) {
    Projected point;
    point.x = rows[0] * x + rows[1] * y + rows[2] * z + rows[3];
    point.y = rows[4] * x + rows[5] * y + rows[6] * z + rows[7];
    const float along = rows[8] * x + rows[9] * y + rows[10] * z + rows[11];
    point.depth = (65536.0f - along) / (2.0f * 65536.0f);
    return point;
}

float edge(float ax, float ay, float bx, float by, float px, float py) {
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

void cover(std::vector<float>& depth, int resolution, Projected a, Projected b, Projected c) {
    const float area = edge(a.x, a.y, b.x, b.y, c.x, c.y);
    if (std::fabs(area) < 1.0e-4f)
        return;
    const float min_x = std::min(a.x, std::min(b.x, c.x));
    const float max_x = std::max(a.x, std::max(b.x, c.x));
    const float min_y = std::min(a.y, std::min(b.y, c.y));
    const float max_y = std::max(a.y, std::max(b.y, c.y));
    const int x0 = std::max(0, static_cast<int>(std::floor(min_x)));
    const int x1 = std::min(resolution - 1, static_cast<int>(std::floor(max_x)));
    const int y0 = std::max(0, static_cast<int>(std::floor(min_y)));
    const int y1 = std::min(resolution - 1, static_cast<int>(std::floor(max_y)));
    for (int y = y0; y <= y1; ++y) {
        for (int x = x0; x <= x1; ++x) {
            const float px = static_cast<float>(x) + 0.5f;
            const float py = static_cast<float>(y) + 0.5f;
            const float w0 = edge(b.x, b.y, c.x, c.y, px, py);
            const float w1 = edge(c.x, c.y, a.x, a.y, px, py);
            const float w2 = edge(a.x, a.y, b.x, b.y, px, py);
            const bool same = (w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f) ||
                              (w0 <= 0.0f && w1 <= 0.0f && w2 <= 0.0f);
            if (!same)
                continue;
            const float weight = w0 + w1 + w2;
            if (std::fabs(weight) < 1.0e-4f)
                continue;
            const float stored = (w0 * a.depth + w1 * b.depth + w2 * c.depth) / weight;
            float& texel = depth[static_cast<std::size_t>(y * resolution + x)];
            texel = std::min(texel, stored);
        }
    }
}

void raster_box(
    std::vector<float>& depth,
    int resolution,
    const float rows[16],
    float x0,
    float y0,
    float z0,
    float x1,
    float y1,
    float z1
) {
    const float corner[8][3] = {
        {x0, y0, z0},
        {x1, y0, z0},
        {x1, y1, z0},
        {x0, y1, z0},
        {x0, y0, z1},
        {x1, y0, z1},
        {x1, y1, z1},
        {x0, y1, z1},
    };
    const int face[12][3] = {
        {0, 1, 2},
        {0, 2, 3},
        {4, 6, 5},
        {4, 7, 6},
        {0, 4, 5},
        {0, 5, 1},
        {3, 2, 6},
        {3, 6, 7},
        {0, 3, 7},
        {0, 7, 4},
        {1, 5, 6},
        {1, 6, 2},
    };
    for (const auto& triangle : face) {
        cover(
            depth,
            resolution,
            project(rows, corner[triangle[0]][0], corner[triangle[0]][1], corner[triangle[0]][2]),
            project(rows, corner[triangle[1]][0], corner[triangle[1]][1], corner[triangle[1]][2]),
            project(rows, corner[triangle[2]][0], corner[triangle[2]][1], corner[triangle[2]][2])
        );
    }
}

float texel_at(
    const std::vector<float>& depth, int resolution, const float rows[16], float x, float y, float z
) {
    const Projected point = project(rows, x, y, z);
    const int column = static_cast<int>(std::floor(point.x));
    const int row = static_cast<int>(std::floor(point.y));
    OA_CHECK(column >= 0 && row >= 0 && column < resolution && row < resolution);
    if (column < 0 || row < 0 || column >= resolution || row >= resolution)
        return -1.0f;
    return depth[static_cast<std::size_t>(row * resolution + column)];
}

// Two bars make an L. (8, 10, 12) sits in the box around both and in neither
// bar. (2, 10, 2) sits in the first bar. Straight down, so the picture is
// the bars' footprint.
void test_l_hole() {
    constexpr int resolution = 64;
    constexpr float height = 20.0f;
    const Bar first{0.0f, 0.0f, 10.0f, 4.0f};
    const Bar second{0.0f, 0.0f, 4.0f, 16.0f};
    gw::SunShadowFit fit;
    fit.left = -4;
    fit.top = -4;
    fit.right = 20;
    fit.bottom = 20;
    fit.low = 0;
    fit.high = static_cast<int32_t>(height);
    fit.light = sun_of(128, 255, 128);
    fit.resolution = resolution;
    const gw::SunShadowView view = gw::fit_sun_shadow_view(fit);
    OA_CHECK(view.draw);
    OA_CHECK(view.resolution == resolution);
    std::array<float, 16> rows{};
    gw::sun_shadow_camera_rows(view, rows.data());
    std::vector<float> shape(static_cast<std::size_t>(resolution * resolution), 1.0f);
    raster_box(
        shape, resolution, rows.data(), first.x0, 0.0f, first.z0, first.x1, height, first.z1
    );
    raster_box(
        shape, resolution, rows.data(), second.x0, 0.0f, second.z0, second.x1, height, second.z1
    );
    std::vector<float> box(static_cast<std::size_t>(resolution * resolution), 1.0f);
    raster_box(box, resolution, rows.data(), 0.0f, 0.0f, 0.0f, 10.0f, height, 16.0f);
    const float hole = texel_at(shape, resolution, rows.data(), 8.0f, 10.0f, 12.0f);
    const float solid = texel_at(shape, resolution, rows.data(), 2.0f, 10.0f, 2.0f);
    const float boxed = texel_at(box, resolution, rows.data(), 8.0f, 10.0f, 12.0f);
    OA_CHECK(hole == 1.0f);
    OA_CHECK(solid < 1.0f);
    OA_CHECK(boxed < 1.0f);
}

// A crop whose light-space span asks for a four-world-pixel texel. Moving
// every edge by one world pixel is a quarter of that texel, and the snapped
// edge stays.
void test_sub_texel() {
    constexpr int resolution = 64;
    gw::SunShadowFit fit;
    fit.left = 0;
    fit.top = 0;
    fit.right = 200;
    fit.bottom = 200;
    fit.low = 0;
    fit.high = 20;
    fit.light = sun_of(128, 255, 128);
    fit.resolution = resolution;
    const gw::SunShadowView first = gw::fit_sun_shadow_view(fit);
    OA_CHECK(first.draw);
    OA_CHECK(first.texel == 4.0f);
    fit.left += 1;
    fit.top += 1;
    fit.right += 1;
    fit.bottom += 1;
    const gw::SunShadowView moved = gw::fit_sun_shadow_view(fit);
    OA_CHECK(moved.draw);
    OA_CHECK(moved.origin_u == first.origin_u);
    OA_CHECK(moved.origin_v == first.origin_v);
    OA_CHECK(moved.texel == first.texel);
}

// A caster whose shadow misses the crop does not widen the view. One up-sun
// of the crop, tall enough that its shadow enters, stays inside the picture.
void test_caster_reach() {
    constexpr int resolution = 64;
    gw::SunShadowFit fit;
    fit.left = 0;
    fit.top = 0;
    fit.right = 100;
    fit.bottom = 100;
    fit.low = 0;
    fit.high = 20;
    fit.light = sun_of(192, 192, 128);
    fit.resolution = resolution;
    const gw::SunShadowView bare = gw::fit_sun_shadow_view(fit);
    OA_CHECK(bare.draw);
    const gw::SunCaster missed_box{8000, 0, 40, 8020, 20, 60};
    fit.casters = std::span<const gw::SunCaster>(&missed_box, 1);
    const gw::SunShadowView missed = gw::fit_sun_shadow_view(fit);
    OA_CHECK(missed.texel == bare.texel);
    OA_CHECK(missed.origin_u == bare.origin_u);
    OA_CHECK(missed.origin_v == bare.origin_v);
    const gw::SunCaster reaching_box{250, 0, 40, 270, 200, 60};
    fit.casters = std::span<const gw::SunCaster>(&reaching_box, 1);
    const gw::SunShadowView reaching = gw::fit_sun_shadow_view(fit);
    OA_CHECK(reaching.draw);
    std::array<float, 16> rows{};
    gw::sun_shadow_camera_rows(reaching, rows.data());
    const Projected top = project(rows.data(), 260.0f, 200.0f, 50.0f);
    OA_CHECK(top.x >= 0.0f);
    OA_CHECK(top.y >= 0.0f);
    OA_CHECK(top.x < static_cast<float>(resolution));
    OA_CHECK(top.y < static_cast<float>(resolution));
}

struct FlatVertex {
    float x{};
    float height{};
    float z{};
    float terrain_x{};
    float terrain_y{};
    float terrain_size{};
    float terrain_grey{};
    float terrain_known{1.0f};
};

struct Instance {
    float origin[3]{};
    std::size_t positions{};
    std::size_t position_count{};
    float brightness{1.0f};
};

struct Unit {
    uint16_t unit_id{};
    bool marker{false};
    std::size_t instance{};
};

struct Cards {
    std::vector<Instance> instances;
    std::vector<Unit> units;
    std::vector<float> positions;
    std::vector<int> casts;
    std::vector<int> cast_types;
    std::vector<int> cast_listed;
    std::vector<int> cast_groups;
    std::size_t cast_corners{};
    int cast_depths{};
};

struct Scene {
    std::vector<FlatVertex> vertices;
    std::vector<FlatVertex> translucent_vertices;
    std::size_t terrain_vertex_count{};
    Cards cards;
};

gw::SunShadowField field_of(int32_t right, int32_t bottom) {
    gw::SunShadowField field;
    field.right = right;
    field.bottom = bottom;
    field.cell = 16;
    field.resolution = 64;
    return field;
}

void test_one_brightness() {
    Scene scene;
    Instance low;
    low.origin[0] = 4.0f;
    low.origin[1] = 2.0f;
    low.origin[2] = 6.0f;
    low.positions = 0;
    low.position_count = 2;
    Instance high = low;
    high.origin[1] = 30.0f;
    high.positions = 2;
    scene.cards.positions = {
        0.0f, 0.0f, 0.0f, 8.0f, 12.0f, 8.0f, 0.0f, 0.0f, 0.0f, 8.0f, 12.0f, 8.0f
    };
    scene.cards.instances = {low, high};
    scene.cards.units.push_back(Unit{7, false, 0});
    scene.cards.units.push_back(Unit{7, false, 1});
    scene.cards.casts.push_back(1);
    const gw::SunShadowField field = field_of(64, 64);
    const gw::SunShadowLaid laid = gw::lay_sun_shadows(scene, field, sun_of(128, 255, 128), true);
    OA_CHECK(laid.draw);
    OA_CHECK(scene.cards.casts.empty());
    const auto samples = gw::sun_shadow_samples();
    OA_CHECK(samples.size() == 2);
    if (samples.size() == 2) {
        OA_CHECK(samples[0].x == 4.0f);
        OA_CHECK(samples[0].y == 2.0f);
        OA_CHECK(samples[0].z == 6.0f);
        OA_CHECK(samples[1].x == samples[0].x);
        OA_CHECK(samples[1].y == samples[0].y);
        OA_CHECK(samples[1].z == samples[0].z);
        OA_CHECK(samples[1].depth == samples[0].depth);
        OA_CHECK(samples[0].depth >= 0.0f);
    }
}

struct Point {
    int32_t x{};
    int32_t y{};
    int32_t z{};
};

struct Bounds {
    Point low{};
    Point high{};
};

/// The parts of a scene's models a box is read from, with the names the
/// scene gives them.
struct PlacedCards {
    struct Instance {
        std::array<float, 3> origin{};
        std::size_t positions{};
        std::size_t position_count{};
        uint32_t root_prefix{};
        uint32_t placement{};
    };

    struct Placement {
        std::array<float, 3> low{};
        std::array<float, 3> high{};
    };

    struct Geometry {
        std::vector<uint32_t> objects{};
        std::vector<uint32_t> piece_vertices{};
        std::vector<Bounds> piece_bounds{};
    };

    struct Turn {
        int32_t sine{};
        int32_t cosine{};
    };

    struct Recipe {
        const Geometry* geometry{};
        Turn rotation{};
        Point placement{};
    };

    std::vector<float> positions{};
    std::vector<Placement> placements{};
    std::vector<Recipe> root_prefix_recipes{};
};

/// The box is the instance's own wherever its vertices are kept. Read from
/// the wrong place, a unit the card poses shades itself.
void test_instance_boxes() {
    constexpr int32_t fixed = 65536;
    PlacedCards cards;
    cards.positions = {900, 900, 900, 901, 901, 901};
    gw::SunCaster box{};

    PlacedCards::Instance posed;
    posed.position_count = 2;
    OA_CHECK(gw::sun_shadow_instance_box(cards, posed, box));
    OA_CHECK(box.x0 == 900 && box.x1 == 902 && box.y1 == 902);

    cards.placements.push_back({{-4, 0, -6}, {4, 20, 6}});
    PlacedCards::Instance placed;
    placed.origin = {100, 10, 200};
    placed.position_count = 2;
    placed.placement = 1;
    OA_CHECK(gw::sun_shadow_instance_box(cards, placed, box));
    OA_CHECK(box.x0 == 96 && box.x1 == 105);
    OA_CHECK(box.y0 == 10 && box.y1 == 31);
    OA_CHECK(box.z0 == 194 && box.z1 == 207);
    placed.placement = 2;
    OA_CHECK(!gw::sun_shadow_instance_box(cards, placed, box));

    // A quarter turn: its length along z comes to lie along x. A piece
    // without vertices has no box to count.
    PlacedCards::Geometry geometry;
    geometry.objects = {0, 1};
    geometry.piece_vertices = {0, 3, 3};
    geometry.piece_bounds = {
        {{-2 * fixed, 0, 0}, {2 * fixed, 8 * fixed, 30 * fixed}},
        {{-500 * fixed, 0, 0}, {500 * fixed, 0, 0}}
    };
    cards.root_prefix_recipes.push_back({&geometry, {1 << 30, 0}, {0, 5 * fixed, 0}});
    PlacedCards::Instance turned;
    turned.origin = {100, 10, 200};
    turned.root_prefix = 1;
    OA_CHECK(gw::sun_shadow_instance_box(cards, turned, box));
    OA_CHECK(box.x0 == 70 && box.x1 == 101);
    OA_CHECK(box.y0 == 15 && box.y1 == 24);
    OA_CHECK(box.z0 == 198 && box.z1 == 203);
}

void test_flat_feet() {
    Scene scene;
    FlatVertex top;
    top.x = 10.0f;
    top.height = 18.0f;
    top.z = 4.0f;
    top.terrain_size = 0.0f;
    FlatVertex foot = top;
    foot.x = 12.0f;
    foot.height = 1.0f;
    foot.z = 5.0f;
    FlatVertex side = top;
    side.x = 11.0f;
    side.height = 9.0f;
    side.z = 6.0f;
    scene.vertices = {top, foot, side};
    const gw::SunShadowField field = field_of(64, 64);
    const gw::SunShadowLaid laid = gw::lay_sun_shadows(scene, field, sun_of(128, 255, 128), true);
    OA_CHECK(laid.draw);
    for (const FlatVertex& vertex : scene.vertices) {
        OA_CHECK(vertex.terrain_x == 12.0f);
        OA_CHECK(vertex.terrain_y == 5.0f);
        OA_CHECK(vertex.terrain_grey == 1.0f);
        OA_CHECK(vertex.terrain_known >= 0.0f);
    }
    OA_CHECK(scene.vertices[0].terrain_known == scene.vertices[1].terrain_known);
    OA_CHECK(scene.vertices[0].terrain_known == scene.vertices[2].terrain_known);
}

void test_drop_casts() {
    Scene scene;
    scene.cards.casts = {3, 4};
    scene.cards.cast_types = {1};
    scene.cards.cast_listed = {0};
    scene.cards.cast_groups = {2};
    scene.cards.cast_corners = 9;
    scene.cards.cast_depths = 2;
    const gw::SunShadowField field = field_of(32, 32);
    const gw::SunShadowLaid laid = gw::lay_sun_shadows(scene, field, sun_of(128, 255, 128), true);
    OA_CHECK(laid.draw);
    OA_CHECK(scene.cards.casts.empty());
    OA_CHECK(scene.cards.cast_types.empty());
    OA_CHECK(scene.cards.cast_listed.empty());
    OA_CHECK(scene.cards.cast_groups.empty());
    OA_CHECK(scene.cards.cast_corners == 0);
    OA_CHECK(scene.cards.cast_depths == 0);
}

void test_off_is_unchanged() {
    Scene scene;
    FlatVertex vertex;
    vertex.x = 3.0f;
    vertex.height = 4.0f;
    vertex.z = 5.0f;
    vertex.terrain_x = 8.0f;
    vertex.terrain_y = 9.0f;
    vertex.terrain_size = 0.0f;
    vertex.terrain_grey = 0.25f;
    vertex.terrain_known = 0.5f;
    scene.vertices = {vertex};
    scene.cards.casts = {1};
    const auto before = scene.vertices;
    const gw::SunShadowField field = field_of(32, 32);
    const gw::SunShadowLaid laid = gw::lay_sun_shadows(scene, field, sun_of(128, 255, 128), false);
    OA_CHECK(!laid.draw);
    OA_CHECK(scene.cards.casts.size() == 1);
    OA_CHECK(std::memcmp(scene.vertices.data(), before.data(), sizeof(FlatVertex)) == 0);
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);
    const gw::SunShadowLaid level = gw::lay_sun_shadows(scene, field, sun_of(128, 128, 128), true);
    OA_CHECK(!level.draw);
    OA_CHECK(scene.cards.casts.size() == 1);
}

void test_brightness_share() {
    const float full = gw::brightness_in_sun_shadow(1.0f, 0, true);
    const float lit = gw::brightness_in_sun_shadow(1.0f, 255, true);
    const float held = gw::brightness_in_sun_shadow(0.5f, 0, false);
    OA_CHECK(full == 128.0f / 255.0f);
    OA_CHECK(lit == 1.0f);
    OA_CHECK(held == 0.5f);
}

void test_samplers() {
    OA_CHECK(gw::sun_shadow_scene_samplers(true, true) == 0);
    OA_CHECK(gw::sun_shadow_scene_samplers(true, false) == 0);
    OA_CHECK(gw::sun_shadow_scene_samplers(false, true) == 1);
    OA_CHECK(gw::sun_shadow_scene_samplers(false, false) == 3);
    OA_CHECK(gw::sun_shadow_map_edge == 2048);
    OA_CHECK(gw::sun_shadow_map_edge_light == 1024);
}

} // namespace

int main() {
    test_l_hole();
    test_sub_texel();
    test_caster_reach();
    test_one_brightness();
    test_instance_boxes();
    test_flat_feet();
    test_drop_casts();
    test_off_is_unchanged();
    test_brightness_share();
    test_samplers();
    return oa::test::check_exit_status();
}
