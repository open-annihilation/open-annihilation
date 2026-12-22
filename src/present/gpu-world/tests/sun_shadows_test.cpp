// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A stored frame of a map's sun. The grid, the two volumes and the sun
// below were fixed before the projection. Both pictures upload the same
// brightness bytes, so the frame is checked for each.
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <optional>
#include <random>
#include <vector>

namespace {

namespace gw = oa::present::gpu_world;
namespace materials = oa::present::materials;

// Grid 4 by 4, cell 8, heights 0. Sample (c * 8 + 4, 1, r * 8 + 4).
// Sun bytes (192, 192, 128) are signed (64, 64, 0). Unit x [16, 24)
// z [8, 16) y [0, 32). Feature x [0, 8) z [8, 16) y [0, 8).
constexpr uint8_t stored_terrain[] = {
    255,
    255,
    255,
    255,
    0,
    0,
    0,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
};
// Straight up, sun bytes (128, 255, 128): only the cells the volumes cover.
constexpr uint8_t stored_straight_up[] = {
    255,
    255,
    255,
    255,
    0,
    255,
    0,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
};
// The unit, then the feature, each tested without darkening itself.
constexpr uint8_t stored_receivers[] = {255, 0};
// Full-bright vertex, lit then shadowed. Both pictures use this share.
constexpr uint8_t stored_brightness[] = {255, 128};
// Sun bytes (64, 192, 128) are signed (-64, 64, 0). The same two volumes
// shadow every cell of the row they stand on, and no other row.
constexpr uint8_t stored_westward[] = {
    255,
    255,
    255,
    255,
    0,
    0,
    0,
    0,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
    255,
};

materials::MapLight sun_of(uint8_t x, uint8_t y, uint8_t z) {
    materials::MapLight light{};
    light.enabled = true;
    light.sun_x = x;
    light.sun_y = y;
    light.sun_z = z;
    return light;
}

const gw::SunCaster stored_casters[] = {
    {16, 0, 8, 24, 32, 16},
    {0, 0, 8, 8, 8, 16},
};
const uint8_t stored_heights[16] = {};

gw::SunShadowRequest scene_of(const materials::MapLight& light) {
    gw::SunShadowRequest request{};
    request.light = light;
    request.casters = stored_casters;
    request.grid = {0, 0, 8, 4, 4, stored_heights};
    return request;
}

bool same_bytes(const uint8_t* left, const uint8_t* right, std::size_t count) {
    return std::memcmp(left, right, count) == 0;
}

uint8_t brightness_byte(float brightness) {
    const float scaled = brightness * 255.0f;
    return static_cast<uint8_t>(std::lround(scaled < 0.0f ? 0.0f : scaled));
}

void test_stored_frame() {
    const gw::SunShadowRequest angled = scene_of(sun_of(192, 192, 128));
    std::vector<uint8_t> mask(sizeof stored_terrain, 0);
    OA_CHECK(gw::cast_sun_shadows(angled, mask));
    OA_CHECK(same_bytes(mask.data(), stored_terrain, sizeof stored_terrain));
    OA_CHECK(gw::sun_shadow_at(angled.grid, mask, 4.0f, 12.0f) == 0);
    OA_CHECK(gw::sun_shadow_at(angled.grid, mask, -1.0f, 12.0f) == 255);

    const uint8_t unit = gw::sun_shadow_of_point(angled.light, angled.casters, 20, 16, 12, true);
    const uint8_t feature = gw::sun_shadow_of_point(angled.light, angled.casters, 4, 4, 12, true);
    const uint8_t receivers[] = {unit, feature};
    OA_CHECK(same_bytes(receivers, stored_receivers, sizeof stored_receivers));

    const gw::SunShadowRequest upright = scene_of(sun_of(128, 255, 128));
    OA_CHECK(gw::cast_sun_shadows(upright, mask));
    OA_CHECK(same_bytes(mask.data(), stored_straight_up, sizeof stored_straight_up));

    // Sun byte 64 is signed -64, so the walk leaves x = 28 and meets the unit.
    const materials::MapLight toward_negative_x = sun_of(64, 192, 128);
    constexpr uint8_t stored_toward_negative_x = 0;
    const uint8_t westward =
        gw::sun_shadow_of_point(toward_negative_x, angled.casters, 28, 1, 12, false);
    OA_CHECK(westward == stored_toward_negative_x);

    materials::MapLight off = sun_of(192, 192, 128);
    off.enabled = false;
    const gw::SunShadowRequest disabled = scene_of(off);
    std::fill(mask.begin(), mask.end(), 0);
    OA_CHECK(gw::cast_sun_shadows(disabled, mask));
    OA_CHECK(mask[4] == 255 && mask[6] == 255);
    const gw::SunShadowRequest level = scene_of(sun_of(192, 128, 128));
    OA_CHECK(gw::cast_sun_shadows(level, mask));
    OA_CHECK(mask[4] == 255 && mask[5] == 255 && mask[6] == 255);

    const float kept = gw::brightness_in_sun_shadow(0.25f, 0, false);
    OA_CHECK(kept == 0.25f);
    const float lit = gw::brightness_in_sun_shadow(1.0f, 255, true);
    const float shadowed = gw::brightness_in_sun_shadow(1.0f, 0, true);
    const uint8_t brightness[] = {brightness_byte(lit), brightness_byte(shadowed)};
    OA_CHECK(same_bytes(brightness, stored_brightness, sizeof stored_brightness));
    const gw::SunShadowRequest westward_frame = scene_of(sun_of(64, 192, 128));
    OA_CHECK(gw::cast_sun_shadows(westward_frame, mask));
    OA_CHECK(same_bytes(mask.data(), stored_westward, sizeof stored_westward));

    gw::SunShadowRequest empty = angled;
    empty.grid.columns = 0;
    OA_CHECK(!gw::cast_sun_shadows(empty, mask));
}

// The unit is x [16, 24) y [0, 32) z [8, 16). A point on a far edge is
// outside. Sun byte 128 is signed 0 and does not walk; byte 129 is signed 1.
// A 129-cell side is past the grid. The 257th caster is past the list.
void test_walk_bounds() {
    const std::span<const gw::SunCaster> casters{stored_casters, 2};
    const materials::MapLight upright = sun_of(128, 255, 128);
    const materials::MapLight angled = sun_of(192, 192, 128);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, 1, 12, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 16, 1, 12, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, 0, 12, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, 1, 8, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 24, 1, 12, false) == 255);
    // A sample below the volume is shadowed by a sun straight overhead.
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, -1, 12, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, 32, 12, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(upright, casters, 20, 1, 16, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(sun_of(192, 128, 128), casters, 20, 1, 12, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(sun_of(128, 129, 128), casters, 20, 1, 12, false) == 0);
    materials::MapLight disabled = upright;
    disabled.enabled = false;
    OA_CHECK(gw::sun_shadow_of_point(disabled, casters, 20, 1, 12, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(upright, {}, 20, 1, 12, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(angled, casters, 0, 1, 0, false) == 255);
    OA_CHECK(gw::sun_shadow_of_point(angled, casters, 20, 1, 12, false) == 0);
    OA_CHECK(gw::sun_shadow_of_point(angled, casters, 15, 1, 12, false) == 0);

    gw::SunShadowRequest no_rows = scene_of(angled);
    no_rows.grid.columns = 4;
    no_rows.grid.rows = 0;
    std::vector<uint8_t> unused(4, 0);
    OA_CHECK(!gw::cast_sun_shadows(no_rows, unused));
    gw::SunShadowRequest one_pixel = scene_of(upright);
    one_pixel.grid.cell = 1;
    one_pixel.grid.columns = 1;
    one_pixel.grid.rows = 1;
    std::vector<uint8_t> pixel(1, 0);
    OA_CHECK(gw::cast_sun_shadows(one_pixel, pixel));

    std::vector<uint8_t> looked(17, 255);
    looked[0] = 0;
    looked[4] = 0;
    looked[16] = 0;
    const gw::SunShadowGrid grid{0, 0, 8, 4, 4, stored_heights};
    OA_CHECK(gw::sun_shadow_at(grid, looked, 4.0f, 4.0f) == 0);
    OA_CHECK(gw::sun_shadow_at(grid, looked, 32.0f, 4.0f) == 255);
    OA_CHECK(gw::sun_shadow_at(grid, looked, 4.0f, 32.0f) == 255);
    OA_CHECK(brightness_byte(gw::brightness_in_sun_shadow(1.0f, 128, true)) == 192);
    // Off keeps the brightness even when the mask is dark.
    OA_CHECK(brightness_byte(gw::brightness_in_sun_shadow(1.0f, 0, false)) == 255);

    const gw::SunCaster covers_origin{0, 0, 0, 8, 32, 8};
    gw::SunShadowRequest wide{};
    wide.light = upright;
    wide.casters = std::span<const gw::SunCaster>{&covers_origin, 1};
    wide.grid = {0, 0, 8, 129, 1, stored_heights};
    std::vector<uint8_t> wide_mask(129, 0);
    OA_CHECK(!gw::cast_sun_shadows(wide, wide_mask));
    OA_CHECK(wide_mask[0] == 255 && wide_mask[128] == 255);
    wide.grid.columns = 128;
    std::vector<uint8_t> fit_mask(128, 255);
    OA_CHECK(gw::cast_sun_shadows(wide, fit_mask));
    OA_CHECK(fit_mask[0] == 0 && fit_mask[127] == 255);

    const gw::SunCaster dummy{10000, 0, 10000, 10008, 8, 10008};
    const gw::SunCaster real_unit{16, 0, 8, 24, 32, 16};
    std::vector<gw::SunCaster> past(257, dummy);
    past.back() = real_unit;
    OA_CHECK(gw::sun_shadow_of_point(upright, past, 20, 1, 12, false) == 255);
    std::vector<gw::SunCaster> kept(256, dummy);
    kept.back() = real_unit;
    OA_CHECK(gw::sun_shadow_of_point(upright, kept, 20, 1, 12, false) == 0);

    const gw::SunCaster far_box{88, 0, -12, 112, 24, 12};
    const uint8_t flat = 0;
    gw::SunShadowRequest cap{};
    cap.light = sun_of(192, 129, 128);
    cap.casters = std::span<const gw::SunCaster>{&far_box, 1};
    cap.grid = {-172, -4, 8, 1, 1, std::span<const uint8_t>{&flat, 1}};
    std::vector<uint8_t> cap_mask(1, 0);
    OA_CHECK(gw::cast_sun_shadows(cap, cap_mask));
    OA_CHECK(cap_mask[0] == 0);
    cap.grid.origin_x = -171;
    OA_CHECK(gw::cast_sun_shadows(cap, cap_mask));
    OA_CHECK(cap_mask[0] == 0);

    gw::SunShadowRequest no_cell = scene_of(upright);
    no_cell.grid.cell = 0;
    std::vector<uint8_t> untouched(4, 7);
    OA_CHECK(!gw::cast_sun_shadows(no_cell, untouched));
    OA_CHECK(untouched[0] == 7);
    gw::SunShadowRequest tall_grid = scene_of(upright);
    tall_grid.grid.rows = 129;
    tall_grid.grid.columns = 1;
    std::vector<uint8_t> tall_mask(129, 0);
    OA_CHECK(!gw::cast_sun_shadows(tall_grid, tall_mask));
    OA_CHECK(tall_mask[0] == 255 && tall_mask[128] == 255);
}

struct ShadowVertex {
    float x = 0;
    float height = 0;
    float z = 0;
    float brightness = 1;
    float terrain_size = 0;
};

struct ShadowInstance {
    std::array<float, 3> origin{};
    float brightness = 1;
    std::size_t positions = 0;
    std::size_t position_count = 0;
};

struct ShadowUnit {
    bool marker = false;
    std::size_t instance = 0;
};

struct ShadowCards {
    std::vector<ShadowUnit> units;
    std::vector<ShadowInstance> instances;
    std::vector<float> positions;
    std::vector<int> casts;
    std::vector<uint32_t> cast_types;
    uint32_t cast_depths = 0;
    std::size_t cast_corners = 0;
    std::vector<int> cast_listed;
    std::vector<int> cast_groups;
};

struct ShadowScene {
    std::vector<ShadowVertex> vertices;
    std::vector<ShadowVertex> translucent_vertices;
    std::vector<ShadowVertex> cut_ground;
    std::vector<ShadowVertex> ground_vertices;
    std::size_t terrain_vertex_count = 0;
    ShadowCards cards;
};

// A ground copy whose index one past the end is a vertex of brightness 0,
// so a loop that writes that index changes a vertex the frame still holds.
struct GroundTape {
    std::vector<ShadowVertex> items;
    ShadowVertex past{};

    std::size_t size() const { return items.size(); }

    const ShadowVertex* data() const { return items.data(); }

    const ShadowVertex& front() const { return items.front(); }

    const ShadowVertex& operator[](std::size_t index) const {
        return index < items.size() ? items[index] : past;
    }
};

// instances[size] is a real model, so an index check that lets it through casts.
struct OpenInstances {
    std::vector<ShadowInstance> items;
    ShadowInstance outside{};

    std::size_t size() const { return items.size(); }

    const ShadowInstance& operator[](std::size_t index) const {
        return index < items.size() ? items[index] : outside;
    }

    std::vector<ShadowInstance>::iterator begin() { return items.begin(); }

    std::vector<ShadowInstance>::iterator end() { return items.end(); }
};

struct OpenCards {
    std::vector<ShadowUnit> units;
    OpenInstances instances;
    std::vector<float> positions;
    std::vector<int> casts;
    std::vector<uint32_t> cast_types;
    uint32_t cast_depths = 0;
    std::size_t cast_corners = 0;
    std::vector<int> cast_listed;
    std::vector<int> cast_groups;
};

struct OpenScene {
    std::vector<ShadowVertex> vertices;
    std::vector<ShadowVertex> translucent_vertices;
    std::vector<ShadowVertex> cut_ground;
    std::vector<ShadowVertex> ground_vertices;
    std::size_t terrain_vertex_count = 0;
    OpenCards cards;
};

struct TapeScene {
    std::vector<ShadowVertex> vertices;
    std::vector<ShadowVertex> translucent_vertices;
    GroundTape cut_ground;
    GroundTape ground_vertices;
    std::size_t terrain_vertex_count = 0;
    ShadowCards cards;
};

// The fields a sprite caster reads. The picture's own draw list has these.
struct StubFrame {
    uint16_t width = 0;
    uint16_t height = 16;
};

struct StubSprite {
    const StubFrame* frame = nullptr;
    bool shadow = false;
    bool explosion = false;
    std::optional<oa::FixedVec3> world_position{};
};

struct StubDraws {
    std::vector<StubSprite> sprites;
};

struct ShadowInputs {
    const oa::formats::tnt::Map* map = nullptr;
    const StubDraws* draws = nullptr;
    int32_t left = 0;
    int32_t top = 0;
    int32_t right = 16;
    int32_t bottom = 16;
};

void bind_sun(uint8_t x, uint8_t y, uint8_t z) {
    materials::bind_draw_light(sun_of(x, y, z));
}

// Local (-12, 0, -12) and (11, 23, 11) are the old 24-pixel cube:
// world [origin - 12, origin + 12) by [origin, origin + 24).
void add_model(ShadowScene& scene, float x, float y, float z, bool marker) {
    ShadowUnit unit;
    unit.marker = marker;
    unit.instance = scene.cards.instances.size();
    ShadowInstance instance;
    instance.origin = {x, y, z};
    instance.positions = scene.cards.positions.size() / 3;
    instance.position_count = 2;
    scene.cards.positions.insert(
        scene.cards.positions.end(), {-12.0f, 0.0f, -12.0f, 11.0f, 23.0f, 11.0f}
    );
    scene.cards.instances.push_back(instance);
    scene.cards.units.push_back(unit);
}

int32_t load_i32(const uint8_t* texel) {
    const uint32_t bits = static_cast<uint32_t>(texel[0]) | (static_cast<uint32_t>(texel[1]) << 8) |
                          (static_cast<uint32_t>(texel[2]) << 16) |
                          (static_cast<uint32_t>(texel[3]) << 24);
    return static_cast<int32_t>(bits);
}

// The field for a frame: source cell 16, heights from the map's
// attribute grid with its origin at (0, 0), casters from posed models and
// standing sprites. The lay samples each shadow cell's centre.
template <typename Scene>
gw::SunShadowLaid lay_frame(Scene& scene, const ShadowInputs& inputs, bool enabled) {
    gw::SunShadowField field;
    field.left = inputs.left;
    field.top = inputs.top;
    field.right = inputs.right;
    field.bottom = inputs.bottom;
    gw::SunCasterSelection selection(field);
    for (const auto& unit : scene.cards.units) {
        if (unit.marker)
            continue;
        if (unit.instance >= scene.cards.instances.size())
            continue;
        const auto& instance = scene.cards.instances[unit.instance];
        gw::SunCaster box{};
        if (!gw::sun_shadow_model_box(
                instance.origin[0],
                instance.origin[1],
                instance.origin[2],
                scene.cards.positions,
                instance.positions,
                instance.position_count,
                box
            ))
            continue;
        selection.consider(box, gw::SunCasterKind::unit);
    }
    if (inputs.draws != nullptr) {
        for (const auto& sprite : inputs.draws->sprites) {
            if (sprite.shadow)
                continue;
            if (sprite.explosion)
                continue;
            if (sprite.frame == nullptr)
                continue;
            if (!sprite.world_position)
                continue;
            const oa::FixedVec3 place = *sprite.world_position;
            gw::SunCaster box{};
            if (!gw::sun_shadow_sprite_box(
                    gw::sun_shadow_pixels(place.x),
                    gw::sun_shadow_pixels(place.y),
                    gw::sun_shadow_pixels(place.z),
                    static_cast<int32_t>(sprite.frame->width),
                    static_cast<int32_t>(sprite.frame->height),
                    box
                ))
                continue;
            selection.consider(box, gw::SunCasterKind::feature);
        }
    }
    std::vector<gw::SunCaster> casters;
    selection.finish(casters);
    std::vector<uint8_t> heights;
    field.cell = static_cast<int32_t>(oa::formats::tnt::layout::attribute_cell_pixels);
    if (inputs.map != nullptr && inputs.map->attribute_width > 0) {
        field.height_columns = static_cast<int32_t>(inputs.map->attribute_width);
        field.height_rows = static_cast<int32_t>(inputs.map->attribute_height);
        heights.resize(inputs.map->attributes.size());
        for (std::size_t index = 0; index < inputs.map->attributes.size(); ++index)
            heights[index] = inputs.map->attributes[index].height;
    }
    field.heights = heights;
    field.casters = casters;
    return gw::lay_sun_shadows(scene, field, enabled);
}

// The published mask at a world point, or 255 when this frame drew none.
uint8_t mask_byte_at(float x, float z) {
    const gw::SunShadowCardImage image = gw::sun_shadow_card();
    if (!image.draw)
        return 255;
    if (image.texels.size() <= static_cast<std::size_t>(gw::sun_shadow_flag_index))
        return 255;
    const int32_t origin_x = load_i32(image.texels.data());
    const int32_t origin_z = load_i32(image.texels.data() + gw::sun_shadow_card_header);
    const int32_t cell =
        load_i32(image.texels.data() + gw::sun_shadow_card_header + gw::sun_shadow_card_header);
    if (cell < 1)
        return 255;
    const int32_t column = static_cast<int32_t>(
        std::floor((x - static_cast<float>(origin_x)) / static_cast<float>(cell))
    );
    const int32_t row = static_cast<int32_t>(
        std::floor((z - static_cast<float>(origin_z)) / static_cast<float>(cell))
    );
    if (column < 0 || row < 0)
        return 255;
    if (static_cast<uint32_t>(column) >= image.width)
        return 255;
    if (image.height < 2)
        return 255;
    if (static_cast<uint32_t>(row) >= image.height - 1)
        return 255;
    const std::size_t dst =
        (static_cast<std::size_t>(row + 1) * image.width + static_cast<std::size_t>(column)) *
        static_cast<std::size_t>(gw::sun_shadow_card_header);
    if (dst >= image.texels.size())
        return 255;
    return image.texels[dst];
}

uint8_t model_byte(
    float model_x,
    float model_y,
    float model_z,
    ShadowVertex vertex,
    bool ground,
    ShadowInputs inputs,
    uint8_t sun_x,
    uint8_t sun_y,
    uint8_t sun_z,
    bool marker = false
) {
    bind_sun(sun_x, sun_y, sun_z);
    ShadowScene scene;
    add_model(scene, model_x, model_y, model_z, marker);
    scene.vertices.push_back(vertex);
    scene.terrain_vertex_count = ground ? 1 : 0;
    lay_frame(scene, inputs, true);
    if (ground) {
        // The kept ground stays at the brightness the frame built. The shadow
        // is the mask the card multiplies.
        OA_CHECK(
            brightness_byte(scene.vertices[0].brightness) == brightness_byte(vertex.brightness)
        );
        return mask_byte_at(vertex.x, vertex.z);
    }
    return brightness_byte(scene.vertices[0].brightness);
}

enum class Mismatch { none, x, z, height };

uint8_t kept_ground(Mismatch first, Mismatch last, std::size_t count) {
    bind_sun(128, 255, 128);
    ShadowScene scene;
    ShadowVertex front{};
    front.brightness = 0.5f;
    ShadowVertex back = front;
    back.x = 8;
    scene.vertices.assign(count, front);
    if (count > 1)
        scene.vertices[1] = back;
    scene.terrain_vertex_count = count;
    auto source_of = [](ShadowVertex vertex) {
        vertex.brightness = 1;
        return vertex;
    };
    scene.ground_vertices.push_back(source_of(front));
    if (count > 1)
        scene.ground_vertices.push_back(source_of(back));
    auto nudge = [](ShadowVertex& vertex, Mismatch field) {
        if (field == Mismatch::x)
            vertex.x += 1;
        else if (field == Mismatch::z)
            vertex.z += 1;
        else if (field == Mismatch::height)
            vertex.height += 1;
    };
    nudge(scene.vertices[0], first);
    if (count > 1)
        nudge(scene.vertices[1], last);
    // A caster over the cell. The ground vertex stays at 0.5 even so.
    add_model(scene, 8, 0, 8, false);
    lay_frame(scene, ShadowInputs{}, true);
    OA_CHECK(mask_byte_at(0, 0) == 0);
    return brightness_byte(scene.vertices[0].brightness);
}

// Sun off, or level, returns before the kept ground is copied back.
uint8_t unrestored(bool enabled, uint8_t sun_y) {
    materials::MapLight light = sun_of(128, sun_y, 128);
    light.enabled = enabled;
    materials::bind_draw_light(light);
    ShadowScene scene;
    ShadowVertex frame{};
    frame.brightness = 0.5f;
    scene.vertices.push_back(frame);
    scene.terrain_vertex_count = 1;
    ShadowVertex source = frame;
    source.brightness = 1;
    scene.ground_vertices.push_back(source);
    lay_frame(scene, ShadowInputs{}, true);
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);
    return brightness_byte(scene.vertices[0].brightness);
}

uint8_t sprite_byte(
    int32_t fixed_x,
    int32_t fixed_z,
    uint16_t width,
    float vertex_x,
    float vertex_height,
    float vertex_z,
    uint8_t sun_x,
    uint8_t sun_y,
    uint8_t sun_z,
    bool ground = false,
    uint16_t height = 16
) {
    bind_sun(sun_x, sun_y, sun_z);
    StubFrame frame;
    frame.width = width;
    frame.height = height;
    StubDraws draws;
    StubSprite sprite;
    sprite.frame = &frame;
    oa::FixedVec3 place{fixed_x, 0, fixed_z};
    sprite.world_position = place;
    draws.sprites.push_back(sprite);
    ShadowScene scene;
    scene.vertices.push_back(ShadowVertex{vertex_x, vertex_height, vertex_z, 1});
    scene.terrain_vertex_count = ground ? 1 : 0;
    ShadowInputs inputs;
    inputs.draws = &draws;
    lay_frame(scene, inputs, true);
    if (ground) {
        OA_CHECK(brightness_byte(scene.vertices[0].brightness) == 255);
        return mask_byte_at(vertex_x, vertex_z);
    }
    return brightness_byte(scene.vertices[0].brightness);
}

void test_frame() {
    constexpr uint8_t shadowed = 128;
    constexpr uint8_t lit = 255;
    // Model x 20, half 12, covers cell centre 8. Model x 21 starts at 9.
    // Ground reports the mask byte, 0 in shadow.
    OA_CHECK(model_byte(20, 0, 12, {8, 0, 8, 1}, true, {}, 128, 255, 128) == 0);
    OA_CHECK(model_byte(21, 0, 12, {8, 0, 8, 1}, true, {}, 128, 255, 128) == lit);
    // Cell centre z 24 is inside the model at z 20, and outside a model whose
    // z was read as 0.
    ShadowInputs second_row;
    second_row.bottom = 32;
    OA_CHECK(model_byte(8, 0, 20, {8, 0, 24, 1}, true, second_row, 128, 255, 128) == 0);
    // A marker does not cast, so the cell under it stays lit.
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, {}, 128, 255, 128, true) == lit);
    // Cell centres. Sun (192, 192, 128) is signed (64, 64, 0). The centre
    // at -8 meets the box; the centre at -24 meets the top first.
    ShadowInputs reach;
    reach.left = -32;
    reach.right = 48;
    reach.bottom = 32;
    OA_CHECK(model_byte(20, 0, 12, {-8, 0, 8, 1}, false, reach, 192, 192, 128) == shadowed);
    OA_CHECK(model_byte(20, 0, 12, {-24, 0, 8, 1}, false, reach, 192, 192, 128) == lit);

    // Sun (192, 129, 128) is signed (64, 1, 0). The cell centred at -168
    // meets the box [88, 112) by [0, 24). The beside sample is that cell.
    ShadowInputs far_view;
    far_view.left = -176;
    far_view.top = -16;
    far_view.right = 128;
    far_view.bottom = 16;
    bind_sun(192, 129, 128);
    ShadowScene far;
    add_model(far, 100, 0, 0, false);
    far.vertices.push_back({-168, 0, -8, 1});
    lay_frame(far, far_view, true);
    OA_CHECK(brightness_byte(far.vertices[0].brightness) == shadowed);
    ShadowScene last;
    add_model(last, 100, 0, 0, false);
    last.vertices.push_back({-167, 0, -8, 1});
    last.translucent_vertices.push_back({-167, 0, -8, 1});
    ShadowInstance beside;
    beside.origin = {-168, 1, 8};
    last.cards.instances.push_back(beside);
    lay_frame(last, far_view, true);
    OA_CHECK(brightness_byte(last.vertices[0].brightness) == shadowed);
    OA_CHECK(brightness_byte(last.translucent_vertices[0].brightness) == shadowed);
    OA_CHECK(brightness_byte(last.cards.instances[1].brightness) == shadowed);

    // 2049 is 129 cells of 16. The cell doubles to 32 and the cell stays dark.
    ShadowInputs wide;
    wide.right = 2049;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, wide, 128, 255, 128) == 0);
    ShadowInputs fit;
    fit.right = 2033;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, fit, 128, 255, 128) == 0);
    ShadowInputs tall;
    tall.bottom = 2033;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, tall, 128, 255, 128) == 0);
    // 2048 is 128 cells of 16, so the cell stays 16 and the mask is kept.
    ShadowInputs wide_edge;
    wide_edge.right = 2048;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, wide_edge, 128, 255, 128) == 0);
    ShadowInputs tall_edge;
    tall_edge.bottom = 2048;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, tall_edge, 128, 255, 128) == 0);
    ShadowInputs flat;
    flat.left = 8;
    flat.right = 8;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, flat, 128, 255, 128) == lit);
    ShadowInputs thin;
    thin.top = 8;
    thin.bottom = 8;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, thin, 128, 255, 128) == lit);

    oa::formats::tnt::Map high;
    high.attribute_width = 1;
    high.attribute_height = 1;
    high.attributes.resize(1);
    high.attributes[0].height = 40;
    ShadowInputs high_view;
    high_view.map = &high;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, high_view, 128, 255, 128) == lit);
    oa::formats::tnt::Map past_column;
    past_column.attribute_width = 1;
    past_column.attribute_height = 2;
    past_column.attributes.resize(2);
    past_column.attributes[1].height = 40;
    ShadowInputs past_x;
    past_x.left = 16;
    past_x.right = 32;
    past_x.map = &past_column;
    OA_CHECK(model_byte(24, 0, 8, {24, 0, 8, 1}, true, past_x, 128, 255, 128) == 0);
    oa::formats::tnt::Map past_row;
    past_row.attribute_width = 1;
    past_row.attribute_height = 1;
    past_row.attributes.resize(2);
    past_row.attributes[1].height = 40;
    ShadowInputs past_z;
    past_z.top = 16;
    past_z.bottom = 32;
    past_z.map = &past_row;
    OA_CHECK(model_byte(8, 0, 24, {8, 0, 24, 1}, true, past_z, 128, 255, 128) == 0);
    oa::formats::tnt::Map no_width;
    no_width.attribute_width = 0;
    no_width.attribute_height = 1;
    no_width.attributes.resize(1);
    no_width.attributes[0].height = 40;
    ShadowInputs closed;
    closed.map = &no_width;
    OA_CHECK(model_byte(8, 0, 8, {8, 0, 8, 1}, true, closed, 128, 255, 128) == 0);

    // Ground cell centre (8, 1, 8). 8*65536 is pixel 8, which covers it;
    // dividing by 65537 lands on 7, which does not. 655350 / 65536 is 9
    // and / 65535 is 10: pixel 9 covers 8, and pixel 10 starts at 9.
    // Width below 2 casts nothing. Width 4 is half 2: pixel 10 covers 8,
    // and pixel 12 starts at 10. Dividing the half by 1 covers pixel 12;
    // dividing by 3 misses pixel 10. Height 16: the ray from -8 enters on
    // the last pixel inside, and the ray from -9 meets the top.
    constexpr int32_t pixel = 65536;
    OA_CHECK(sprite_byte(8 * pixel, 8 * pixel, 2, 8, 0, 8, 128, 255, 128, true) == 0);
    OA_CHECK(sprite_byte(655350, 655350, 2, 8, 0, 8, 128, 255, 128, true) == 0);
    OA_CHECK(sprite_byte(8 * pixel, 8 * pixel, 0, 8, 0, 8, 128, 255, 128, true) == lit);
    OA_CHECK(sprite_byte(10 * pixel, 8 * pixel, 0, 8, 0, 8, 128, 255, 128, true) == lit);
    OA_CHECK(sprite_byte(10 * pixel, 8 * pixel, 4, 8, 0, 8, 128, 255, 128, true) == 0);
    OA_CHECK(sprite_byte(12 * pixel, 8 * pixel, 4, 8, 0, 8, 128, 255, 128, true) == lit);
    // Height 16 does not reach the cell centred 16 pixels up-sun. The
    // footprint cell, centred on the sprite, is dark.
    ShadowInputs sprite_reach;
    sprite_reach.left = -16;
    sprite_reach.right = 32;
    OA_CHECK(sprite_byte(8 * pixel, 8 * pixel, 2, 8, 0, 8, 192, 192, 128, true) == 0);
    OA_CHECK(sprite_byte(8 * pixel, 8 * pixel, 2, -8, 0, 8, 192, 192, 128, true) == lit);

    // The ground vertex stays at the 0.5 the frame built. A matching copy is
    // not written back over it.
    OA_CHECK(kept_ground(Mismatch::none, Mismatch::none, 1) == shadowed);
    OA_CHECK(kept_ground(Mismatch::none, Mismatch::none, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::x, Mismatch::none, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::none, Mismatch::x, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::z, Mismatch::none, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::none, Mismatch::z, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::height, Mismatch::none, 2) == shadowed);
    OA_CHECK(kept_ground(Mismatch::none, Mismatch::height, 2) == shadowed);
    OA_CHECK(unrestored(false, 255) == shadowed);
    OA_CHECK(unrestored(true, 128) == shadowed);

    bind_sun(128, 255, 128);
    TapeScene tape;
    ShadowVertex dim{};
    dim.brightness = 0.5f;
    ShadowVertex other = dim;
    other.x = 8;
    ShadowVertex tail = dim;
    tail.brightness = 0.25f;
    tape.vertices = {dim, other, tail};
    tape.terrain_vertex_count = 2;
    ShadowVertex bright = dim;
    bright.brightness = 1;
    ShadowVertex bright_other = other;
    bright_other.brightness = 1;
    tape.ground_vertices.items = {bright, bright_other};
    lay_frame(tape, ShadowInputs{}, true);
    OA_CHECK(brightness_byte(tape.vertices[0].brightness) == shadowed);
    OA_CHECK(brightness_byte(tape.vertices[1].brightness) == shadowed);
    OA_CHECK(brightness_byte(tape.vertices[2].brightness) == 64);

    bind_sun(128, 255, 128);
    OpenScene open;
    ShadowUnit past_end;
    past_end.instance = open.cards.instances.size();
    open.cards.units.push_back(past_end);
    open.cards.instances.outside.origin = {8, 0, 8};
    open.cards.instances.outside.positions = 0;
    open.cards.instances.outside.position_count = 1;
    open.cards.positions = {0.0f, 16.0f, 0.0f};
    open.vertices.push_back({8, 0, 8, 1});
    open.terrain_vertex_count = 1;
    lay_frame(open, ShadowInputs{}, true);
    // The unit past the list does not cast. Letting it through darkens cell 8.
    OA_CHECK(brightness_byte(open.vertices[0].brightness) == lit);
    OA_CHECK(mask_byte_at(8, 8) == lit);

    OA_CHECK(gw::sun_shadow_on_built_frame(true, false, false, false, false));
    OA_CHECK(!gw::sun_shadow_on_built_frame(false, false, false, false, false));
    OA_CHECK(!gw::sun_shadow_on_built_frame(true, true, true, true, false));
    OA_CHECK(!gw::sun_shadow_on_built_frame(true, false, false, false, true));
    OA_CHECK(gw::sun_shadow_on_built_frame(true, true, true, false, false));
    OA_CHECK(gw::sun_shadow_on_built_frame(true, true, false, true, false));
    OA_CHECK(gw::sun_shadow_on_built_frame(true, false, true, true, false));
    OA_CHECK(!gw::sun_shadow_on_built_frame(false, true, true, true, false));
}

void push_points(
    ShadowScene& scene, float ox, float oy, float oz, std::initializer_list<float> local
) {
    ShadowInstance instance;
    instance.origin = {ox, oy, oz};
    instance.positions = scene.cards.positions.size() / 3;
    instance.position_count = local.size() / 3;
    scene.cards.positions.insert(scene.cards.positions.end(), local);
    ShadowUnit unit;
    unit.instance = scene.cards.instances.size();
    scene.cards.instances.push_back(instance);
    scene.cards.units.push_back(unit);
}

std::vector<uint8_t> read_cells(int columns, int rows) {
    std::vector<uint8_t> out;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            out.push_back(
                mask_byte_at(static_cast<float>(column * 16 + 8), static_cast<float>(row * 16 + 8))
            );
        }
    }
    return out;
}

oa::formats::tnt::Map slope_of(uint32_t columns, uint32_t rows, uint8_t height) {
    oa::formats::tnt::Map map;
    map.attribute_width = columns;
    map.attribute_height = rows;
    map.attributes.resize(static_cast<std::size_t>(columns) * rows);
    for (auto& cell : map.attributes)
        cell.height = height;
    return map;
}

// A unit is 8 pixels wide and 16 tall. A building is 32 wide and, on a
// slope, 48 tall. A tree sprite is 2 wide and either 4 or 64 tall.
// Sun (128, 255, 128) is straight up. Sun (192, 192, 128) is signed (64, 64, 0).
void test_real_sizes() {
    constexpr uint8_t unit_flat[] = {0, 255, 255, 255};
    constexpr uint8_t unit_slope[] = {255, 255, 255, 255};
    constexpr uint8_t building[] = {0, 0, 255, 0, 0, 255, 255, 255, 255};
    constexpr uint8_t tree_tall[] = {255, 255, 255, 0, 0, 255, 255, 255, 255};
    constexpr uint8_t tree_short[] = {255, 255, 255, 255, 0, 255, 255, 255, 255};
    constexpr uint8_t tree_short_slope[] = {255, 255, 255, 255, 255, 255, 255, 255, 255};

    bind_sun(128, 255, 128);
    ShadowScene unit;
    push_points(unit, 8, 0, 8, {0, 0, 0, 7, 15, 7});
    ShadowInputs flat;
    flat.right = 32;
    flat.bottom = 32;
    lay_frame(unit, flat, true);
    const std::vector<uint8_t> unit_mask = read_cells(2, 2);
    OA_CHECK(same_bytes(unit_mask.data(), unit_flat, sizeof unit_flat));

    const oa::formats::tnt::Map risen = slope_of(2, 2, 40);
    ShadowInputs slope = flat;
    slope.map = &risen;
    ShadowScene unit_high;
    push_points(unit_high, 8, 0, 8, {0, 0, 0, 7, 15, 7});
    lay_frame(unit_high, slope, true);
    const std::vector<uint8_t> unit_high_mask = read_cells(2, 2);
    OA_CHECK(same_bytes(unit_high_mask.data(), unit_slope, sizeof unit_slope));

    ShadowInputs wide;
    wide.right = 48;
    wide.bottom = 48;
    ShadowScene built;
    push_points(built, 8, 0, 8, {0, 0, 0, 31, 15, 31});
    lay_frame(built, wide, true);
    const std::vector<uint8_t> built_mask = read_cells(3, 3);
    OA_CHECK(same_bytes(built_mask.data(), building, sizeof building));

    const oa::formats::tnt::Map risen_wide = slope_of(3, 3, 40);
    ShadowInputs wide_slope = wide;
    wide_slope.map = &risen_wide;
    ShadowScene built_high;
    push_points(built_high, 8, 0, 8, {0, 0, 0, 31, 47, 31});
    lay_frame(built_high, wide_slope, true);
    const std::vector<uint8_t> built_high_mask = read_cells(3, 3);
    OA_CHECK(same_bytes(built_high_mask.data(), building, sizeof building));

    bind_sun(192, 192, 128);
    constexpr int32_t pixel = 65536;
    auto tree_mask = [&](uint16_t height, const oa::formats::tnt::Map* map) {
        StubFrame frame;
        frame.width = 2;
        frame.height = height;
        StubDraws draws;
        StubSprite sprite;
        sprite.frame = &frame;
        sprite.world_position = oa::FixedVec3{24 * pixel, 0, 24 * pixel};
        draws.sprites.push_back(sprite);
        ShadowScene scene;
        ShadowInputs inputs = wide;
        inputs.draws = &draws;
        inputs.map = map;
        lay_frame(scene, inputs, true);
        return read_cells(3, 3);
    };
    const std::vector<uint8_t> tall = tree_mask(64, nullptr);
    const std::vector<uint8_t> short_tree = tree_mask(4, nullptr);
    OA_CHECK(same_bytes(tall.data(), tree_tall, sizeof tree_tall));
    OA_CHECK(same_bytes(short_tree.data(), tree_short, sizeof tree_short));
    const std::vector<uint8_t> tall_slope = tree_mask(64, &risen_wide);
    const std::vector<uint8_t> short_slope = tree_mask(4, &risen_wide);
    OA_CHECK(same_bytes(tall_slope.data(), tree_tall, sizeof tree_tall));
    OA_CHECK(same_bytes(short_slope.data(), tree_short_slope, sizeof tree_short_slope));

    bind_sun(192, 192, 128);
    ShadowScene features;
    add_model(features, 20, 0, 12, false);
    ShadowVertex nearest{-8, 0, 8, 1};
    nearest.terrain_size = -6.0f;
    ShadowVertex filtered = nearest;
    filtered.terrain_size = -7.0f;
    ShadowVertex plain{-8, 0, 8, 1};
    features.vertices = {nearest, filtered, plain};
    features.translucent_vertices.push_back(nearest);
    ShadowInputs feature_view;
    feature_view.left = -32;
    feature_view.right = 48;
    feature_view.bottom = 32;
    lay_frame(features, feature_view, true);
    OA_CHECK(brightness_byte(features.vertices[0].brightness) == 255);
    OA_CHECK(brightness_byte(features.vertices[1].brightness) == 255);
    OA_CHECK(brightness_byte(features.vertices[2].brightness) == 128);
    OA_CHECK(brightness_byte(features.translucent_vertices[0].brightness) == 255);
}

void fill_casts(ShadowCards& cards) {
    cards.casts.push_back(3);
    cards.cast_types.push_back(1);
    cards.cast_depths = 4;
    cards.cast_corners = 2;
    cards.cast_listed.push_back(5);
    cards.cast_groups.push_back(6);
}

void expect_casts_kept(const ShadowCards& cards) {
    OA_CHECK(cards.casts.size() == 1);
    OA_CHECK(cards.casts[0] == 3);
    OA_CHECK(cards.cast_types.size() == 1);
    OA_CHECK(cards.cast_types[0] == 1);
    OA_CHECK(cards.cast_depths == 4);
    OA_CHECK(cards.cast_corners == 2);
    OA_CHECK(cards.cast_listed.size() == 1);
    OA_CHECK(cards.cast_groups.size() == 1);
}

void test_unit_quads() {
    ShadowInputs reach;
    reach.left = -32;
    reach.right = 48;
    reach.bottom = 32;
    bind_sun(192, 192, 128);
    ShadowScene scene;
    add_model(scene, 20, 0, 12, false);
    fill_casts(scene.cards);
    scene.vertices.push_back({-8, 0, 8, 1});
    lay_frame(scene, reach, true);
    OA_CHECK(scene.cards.casts.empty());
    OA_CHECK(scene.cards.cast_types.empty());
    OA_CHECK(scene.cards.cast_depths == 0);
    OA_CHECK(scene.cards.cast_corners == 0);
    OA_CHECK(scene.cards.cast_listed.empty());
    OA_CHECK(scene.cards.cast_groups.empty());
    OA_CHECK(brightness_byte(scene.vertices[0].brightness) == 128);
    OA_CHECK(gw::sun_shadow_card().draw);

    ShadowScene off;
    add_model(off, 20, 0, 12, false);
    fill_casts(off.cards);
    off.vertices.push_back({-8, 0, 8, 1});
    lay_frame(off, reach, false);
    expect_casts_kept(off.cards);
    OA_CHECK(brightness_byte(off.vertices[0].brightness) == 255);
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);

    materials::MapLight disabled = sun_of(192, 192, 128);
    disabled.enabled = false;
    materials::bind_draw_light(disabled);
    ShadowScene unpacked;
    add_model(unpacked, 20, 0, 12, false);
    fill_casts(unpacked.cards);
    unpacked.vertices.push_back({-8, 0, 8, 1});
    lay_frame(unpacked, reach, true);
    expect_casts_kept(unpacked.cards);
    OA_CHECK(brightness_byte(unpacked.vertices[0].brightness) == 255);

    bind_sun(192, 128, 128);
    ShadowScene level;
    add_model(level, 20, 0, 12, false);
    fill_casts(level.cards);
    level.vertices.push_back({-8, 0, 8, 1});
    lay_frame(level, reach, true);
    expect_casts_kept(level.cards);
    OA_CHECK(brightness_byte(level.vertices[0].brightness) == 255);

    // Legacy lists indices and runs beside each cast, and has no type list.
    struct LegacyCards {
        std::vector<ShadowUnit> units;
        std::vector<ShadowInstance> instances;
        std::vector<float> positions;
        std::vector<int> casts;
        std::vector<int> cast_indices;
        std::vector<int> cast_runs;
        uint32_t cast_depths = 0;
    };

    struct LegacyScene {
        std::vector<ShadowVertex> vertices;
        std::vector<ShadowVertex> translucent_vertices;
        std::size_t terrain_vertex_count = 0;
        LegacyCards cards;
    };

    LegacyScene legacy;
    legacy.cards.casts.push_back(1);
    legacy.cards.cast_indices.push_back(2);
    legacy.cards.cast_runs.push_back(3);
    legacy.cards.cast_depths = 7;
    ShadowInputs legacy_view;
    legacy_view.right = 32;
    legacy_view.bottom = 32;
    bind_sun(128, 255, 128);
    lay_frame(legacy, legacy_view, true);
    OA_CHECK(legacy.cards.casts.empty());
    OA_CHECK(legacy.cards.cast_indices.empty());
    OA_CHECK(legacy.cards.cast_runs.empty());
    OA_CHECK(legacy.cards.cast_depths == 0);
    OA_CHECK(gw::sun_shadow_card().draw);
}

void test_boxes_and_card() {
    gw::SunCaster box{};
    const float points[] = {0, 0, 0, 30, 10, 0};
    OA_CHECK(!gw::sun_shadow_model_box(0, 0, 0, points, 0, 0, box));
    OA_CHECK(gw::sun_shadow_model_box(0, 0, 0, points, 0, 2, box));
    OA_CHECK(box.x1 - box.x0 == 31);
    OA_CHECK(box.y1 - box.y0 == 11);
    OA_CHECK(gw::sun_shadow_model_box(5, 1, 2, points, 0, 2, box));
    OA_CHECK(box.x0 == 5);
    OA_CHECK(box.x1 == 36);
    OA_CHECK(box.y0 == 1);
    const float shifted[] = {9, 9, 9, 0, 0, 0, 30, 10, 4};
    OA_CHECK(gw::sun_shadow_model_box(0, 0, 0, shifted, 1, 2, box));
    OA_CHECK(box.x0 == 0);
    OA_CHECK(box.x1 == 31);
    OA_CHECK(box.z1 == 5);
    OA_CHECK(!gw::sun_shadow_model_box(0, 0, 0, {points, 5}, 0, 2, box));

    OA_CHECK(!gw::sun_shadow_sprite_box(0, 0, 0, 0, 16, box));
    OA_CHECK(!gw::sun_shadow_sprite_box(0, 0, 0, 1, 16, box));
    OA_CHECK(gw::sun_shadow_sprite_box(0, 0, 0, 2, 16, box));
    OA_CHECK(!gw::sun_shadow_sprite_box(0, 0, 0, 2, 0, box));
    OA_CHECK(gw::sun_shadow_sprite_box(8, 0, 8, 4, 1, box));
    OA_CHECK(box.x0 == 6 && box.x1 == 10 && box.y1 == 1 && box.z0 == 6);
    OA_CHECK(gw::sun_shadow_sprite_box(8, 0, 8, 2, 64, box));
    OA_CHECK(box.y1 == 64);
    OA_CHECK(gw::sun_shadow_sprite_box(8, 0, 8, 2, 4, box));
    OA_CHECK(box.y1 == 4);

    bind_sun(192, 192, 128);
    ShadowScene centre;
    push_points(centre, 0, 0, 0, {0, 0, -10, 9, 19, 9});
    ShadowInputs around;
    around.left = -16;
    around.top = -16;
    around.right = 16;
    around.bottom = 16;
    lay_frame(centre, around, true);
    OA_CHECK(brightness_byte(centre.cards.instances[0].brightness) == 255);

    gw::release_sun_shadow_card();
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);
    const uint8_t dark = 0;
    // 16777216 is byte 3 and 65536 is byte 2, so a short store cannot still read back.
    const gw::SunShadowGrid one{16777216, 65536, 16, 1, 1, {}};
    gw::publish_sun_shadow_card(one, std::span<const uint8_t>{&dark, 1});
    const gw::SunShadowCardImage image = gw::sun_shadow_card();
    OA_CHECK(image.width == 4);
    OA_CHECK(image.height == 2);
    OA_CHECK(image.texels[static_cast<std::size_t>(gw::sun_shadow_flag_index)] == 1);
    OA_CHECK(load_i32(image.texels.data()) == 16777216);
    OA_CHECK(load_i32(image.texels.data() + 4) == 65536);
    OA_CHECK(load_i32(image.texels.data() + 8) == 16);
    OA_CHECK(image.texels[16] == 0);
    OA_CHECK(image.texels[17] == 255 && image.texels[18] == 255 && image.texels[19] == 255);
    OA_CHECK(gw::sun_shadow_card_bytes() == image.texels.size());
    const gw::SunShadowGrid none{0, 0, 16, 4, 0, {}};
    gw::publish_sun_shadow_card(none, {});
    gw::release_sun_shadow_card();
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);

    const uint8_t* white = gw::sun_shadow_white_texels();
    OA_CHECK(white[0] == 255 && white[1] == 255 && white[2] == 255 && white[3] == 255);
    OA_CHECK(gw::sun_shadow_texel_bytes(2, 3) == 24);
    OA_CHECK(gw::sun_shadow_card_short(12));
    OA_CHECK(!gw::sun_shadow_card_short(13));
    OA_CHECK(gw::sun_shadow_scene_samplers(true, true) == 0);
    OA_CHECK(gw::sun_shadow_scene_samplers(true, false) == 0);
    OA_CHECK(gw::sun_shadow_scene_samplers(false, true) == 1);
    OA_CHECK(gw::sun_shadow_scene_samplers(false, false) == 3);
    OA_CHECK(gw::sun_shadow_reads_pack(true, false));
    OA_CHECK(gw::sun_shadow_reads_pack(false, true));
    OA_CHECK(!gw::sun_shadow_reads_pack(false, false));
}

void test_edges() {
    gw::SunCaster box{};
    const float upright_point[] = {0.0f, 5.0f, 0.0f};
    OA_CHECK(gw::sun_shadow_model_box(0, 0, 0, upright_point, 0, 1, box));
    OA_CHECK(box.x0 == 0 && box.x1 == 1);
    OA_CHECK(box.y0 == 5 && box.y1 == 6);
    OA_CHECK(box.z0 == 0 && box.z1 == 1);

    const gw::SunCaster edge{0, 0, 0, 16, 32, 16};
    const std::span<const gw::SunCaster> one{&edge, 1};
    const materials::MapLight westward = sun_of(64, 192, 128);
    const uint8_t dark = 0;
    OA_CHECK(gw::sun_shadow_of_point(westward, one, 16, 8, 8, true) == 0);
    OA_CHECK(gw::sun_shadow_of_point(westward, one, 8, 8, 8, true) == 255);
    OA_CHECK(gw::sun_shadow_of_point(sun_of(128, 255, 128), one, 0, 8, 8, true) == 255);
    OA_CHECK(gw::sun_shadow_of_point(sun_of(192, 192, 128), one, -1, 8, 8, true) == 0);
    OA_CHECK(gw::sun_shadow_of_point(sun_of(128, 192, 64), one, 8, 8, 16, true) == 0);
    const gw::SunShadowGrid inside{0, 0, 8, 1, 1, {}};
    OA_CHECK(
        gw::sun_shadow_receiver(
            westward, one, inside, std::span<const uint8_t>{&dark, 1}, 4, 8, 4
        ) == 255
    );

    const gw::SunShadowGrid column{0, 0, 8, 1, 1, {}};
    OA_CHECK(gw::sun_shadow_at(column, std::span<const uint8_t>{&dark, 1}, 4.0f, 4.0f) == 0);
    const gw::SunShadowGrid no_cell{0, 0, 0, 1, 1, {}};
    OA_CHECK(gw::sun_shadow_at(no_cell, std::span<const uint8_t>{&dark, 1}, 4.0f, 4.0f) == 255);
    OA_CHECK(gw::sun_shadow_at(column, std::span<const uint8_t>{&dark, 1}, 4.0f, -1.0f) == 255);

    const gw::SunShadowGrid blank{0, 0, 8, 1, 1, {}};
    gw::publish_sun_shadow_card(blank, {});
    const gw::SunShadowCardImage published = gw::sun_shadow_card();
    OA_CHECK(published.draw);
    OA_CHECK(published.width == 4 && published.height == 2);
    OA_CHECK(published.texels[16] == 255);
    gw::release_sun_shadow_card();
    const gw::SunShadowCardImage released = gw::sun_shadow_card();
    OA_CHECK(released.width == 0);
    OA_CHECK(released.height == 0);
    OA_CHECK(released.texels.empty());
    OA_CHECK(!released.draw);
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);

    const materials::MapLight upright = sun_of(128, 255, 128);
    const gw::SunCaster pin{0, 0, 0, 1, 2, 1};
    gw::SunShadowRequest dot{};
    dot.light = upright;
    dot.casters = std::span<const gw::SunCaster>{&pin, 1};
    dot.grid = {0, 0, 1, 1, 1, {}};
    std::vector<uint8_t> dot_mask(1, 255);
    OA_CHECK(gw::cast_sun_shadows(dot, dot_mask));
    OA_CHECK(dot_mask[0] == 0);

    const gw::SunCaster shifted{16, 0, 0, 24, 16, 8};
    gw::SunShadowRequest moved = dot;
    moved.casters = std::span<const gw::SunCaster>{&shifted, 1};
    moved.grid = {16, 0, 8, 1, 1, {}};
    std::vector<uint8_t> moved_mask(1, 255);
    OA_CHECK(gw::cast_sun_shadows(moved, moved_mask));
    OA_CHECK(moved_mask[0] == 0);

    const gw::SunCaster across{-4, 0, 0, 8, 16, 8};
    gw::SunShadowRequest left = dot;
    left.casters = std::span<const gw::SunCaster>{&across, 1};
    left.grid = {0, 0, 8, 1, 1, {}};
    std::vector<uint8_t> left_mask(1, 255);
    OA_CHECK(gw::cast_sun_shadows(left, left_mask));
    OA_CHECK(left_mask[0] == 0);

    const gw::SunCaster cover{0, 0, 0, 8, 16, 8};
    gw::SunShadowRequest hole = left;
    hole.casters = std::span<const gw::SunCaster>{&cover, 1};
    std::vector<uint8_t> hole_mask(1, 255);
    OA_CHECK(gw::cast_sun_shadows(hole, hole_mask));
    OA_CHECK(hole_mask[0] == 0);

    const gw::SunCaster slim{4, 0, 0, 8, 16, 8};
    gw::SunShadowRequest slim_request = hole;
    slim_request.casters = std::span<const gw::SunCaster>{&slim, 1};
    std::vector<uint8_t> slim_mask(1, 255);
    OA_CHECK(gw::cast_sun_shadows(slim_request, slim_mask));
    OA_CHECK(slim_mask[0] == 0);

    const materials::MapLight south = sun_of(128, 192, 64);
    const gw::SunCaster trunk{0, 0, 0, 8, 32, 8};
    std::vector<uint8_t> south_heights(2, 0);
    gw::SunShadowRequest fall{};
    fall.light = south;
    fall.casters = std::span<const gw::SunCaster>{&trunk, 1};
    fall.grid = {0, 0, 8, 1, 2, south_heights};
    std::vector<uint8_t> fall_mask(2, 255);
    OA_CHECK(gw::cast_sun_shadows(fall, fall_mask));
    OA_CHECK(fall_mask[0] == 0 && fall_mask[1] == 0);

    const uint8_t row_pair[] = {255, 255, 0, 255};
    const gw::SunShadowGrid pair{0, 0, 8, 2, 2, {}};
    OA_CHECK(gw::sun_shadow_at(pair, row_pair, 16.0f, 4.0f) == 255);
    const gw::SunShadowGrid wide{0, 0, 8, 2, 1, {}};
    gw::publish_sun_shadow_card(wide, row_pair);
    OA_CHECK(gw::sun_shadow_card().texels[24] == 255);
    gw::release_sun_shadow_card();

    bind_sun(128, 255, 128);
    ShadowScene narrow;
    push_points(narrow, 0, 0, 0, {0, 0, 0, 15, 15, 15});
    ShadowInputs one_cell;
    one_cell.right = 16;
    one_cell.bottom = 16;
    lay_frame(narrow, one_cell, true);
    OA_CHECK(gw::sun_shadow_card().draw);
    OA_CHECK(mask_byte_at(8, 8) == 0);
}

// 1920 by 1080 at a 16-pixel cell is 120 by 68. Forty casters stand on it.
// The running game times the whole lay. This only checks the grid still casts.
void test_army_cost() {
    constexpr int columns = 120;
    constexpr int rows = 68;
    std::vector<uint8_t> heights(static_cast<std::size_t>(columns * rows), 0);
    std::vector<gw::SunCaster> casters;
    for (int index = 0; index < 30; ++index) {
        const int32_t x = (index % 10) * 160 + 32;
        const int32_t z = (index / 10) * 160 + 32;
        casters.push_back(gw::SunCaster{x, 0, z, x + 24, 32, z + 24});
    }
    for (int index = 0; index < 6; ++index) {
        const int32_t x = index * 240 + 16;
        casters.push_back(gw::SunCaster{x, 0, 400, x + 64, 48, 464});
    }
    for (int index = 0; index < 4; ++index) {
        const int32_t x = index * 200 + 48;
        casters.push_back(gw::SunCaster{x, 0, 700, x + 16, 80, 716});
    }
    gw::SunShadowRequest request;
    request.light = sun_of(192, 192, 128);
    request.casters = casters;
    request.grid = {0, 0, 16, columns, rows, heights};
    std::vector<uint8_t> mask(heights.size(), 255);
    OA_CHECK(gw::cast_sun_shadows(request, mask));
    gw::publish_sun_shadow_card(request.grid, mask);
    OA_CHECK(gw::sun_shadow_card_bytes() > 0);
    gw::release_sun_shadow_card();
    OA_CHECK(gw::sun_shadow_card_bytes() == 0);
    OA_CHECK(mask.size() == static_cast<std::size_t>(columns * rows));
    OA_CHECK(mask[0] == 255);
}

/// Checks the stored mask on both sides of the first overflow.
void test_caster_boundary() {
    bind_sun(128, 255, 128);
    gw::SunShadowField field{0, 0, 32, 32, 8};
    std::vector<gw::SunCaster> kept;
    for (const int count : {2, 256, 257}) {
        gw::SunCasterSelection selection(field);
        // The last box is the only one casting on the unit's cell.
        for (int i = 1; i < count; ++i)
            selection.consider(stored_casters[1], gw::SunCasterKind::feature);
        selection.consider(stored_casters[0], gw::SunCasterKind::unit);
        selection.finish(kept);
        field.casters = kept;
        const auto laid = gw::lay_sun_shadows(field, true);
        OA_CHECK(laid.draw);
        OA_CHECK(
            laid.mask.size() == sizeof stored_straight_up &&
            same_bytes(laid.mask.data(), stored_straight_up, sizeof stored_straight_up)
        );
        if (count <= 256) {
            OA_CHECK(kept.size() == static_cast<std::size_t>(count));
            OA_CHECK(!kept.empty() && kept.back() == stored_casters[0]);
        }
    }
}

/// Checks that all twenty distant units displace scenery, with the nearest trees left.
void test_mixed_casters() {
    const gw::SunShadowField field{100, 200, 1100, 1200, 16};
    gw::SunCasterSelection selection(field);
    for (int z = 1000; z > 700; --z)
        selection.consider({599, 0, z - 1, 601, 8, z + 1}, gw::SunCasterKind::feature);
    for (int x = 200; x < 220; ++x)
        selection.consider({x - 1, 0, 699, x + 1, 32, 701}, gw::SunCasterKind::unit);
    std::vector<gw::SunCaster> kept;
    selection.finish(kept);
    OA_CHECK(kept.size() == 256);
    for (int x = 200; x < 220; ++x) {
        const gw::SunCaster unit{x - 1, 0, 699, x + 1, 32, 701};
        OA_CHECK(std::count(kept.begin(), kept.end(), unit) == 1);
    }
    OA_CHECK(std::count_if(kept.begin(), kept.end(), [](const auto& box) {
                 return box.y1 == 8 && box.z0 >= 700 && box.z0 < 936;
             }) == 236);
}

/// Checks two shuffles against the same nearest 256, then breaks a tie at the cutoff.
void test_nearest_units() {
    const gw::SunShadowField field{100, 200, 1100, 1200, 16};
    std::vector<gw::SunCaster> army;
    for (int distance = 1; distance <= 400; ++distance) {
        const int x = 600 - (distance % 2 == 0 ? distance : 0);
        const int z = 700 + (distance % 2 == 0 ? 0 : distance);
        army.push_back({x - 1, 0, z - 1, x + 1, 32, z + 1});
    }
    const std::vector<gw::SunCaster> nearest(army.begin(), army.begin() + 256);
    std::mt19937 shuffle(42);
    std::vector<gw::SunCaster> kept;
    for (int run = 0; run < 2; ++run) {
        std::shuffle(army.begin(), army.end(), shuffle);
        gw::SunCasterSelection selection(field);
        for (const auto& box : army)
            selection.consider(box, gw::SunCasterKind::unit);
        selection.finish(kept);
        OA_CHECK(kept == nearest);
    }
    // Both centres are 256 pixels away. Altitude and box width do not decide.
    gw::SunCasterSelection tied(field);
    const gw::SunCaster first{840, 500, 699, 872, 510, 701};
    tied.consider(first, gw::SunCasterKind::unit);
    for (const auto& box : nearest)
        tied.consider(box, gw::SunCasterKind::unit);
    tied.finish(kept);
    OA_CHECK(kept.size() == 256 && kept.back() == first);
}

/// Times selection alone, including the copy into the frame's caster list.
void test_caster_cost() {
    const gw::SunShadowField field{0, 0, 4096, 4096, 16};
    std::vector<gw::SunCaster> boxes;
    for (int x = 1; x <= 2000; ++x)
        boxes.push_back({x - 1, 0, 2047, x + 1, 24, 2049});
    std::mt19937 shuffle(123);
    std::shuffle(boxes.begin(), boxes.end(), shuffle);
    constexpr int runs = 100;
    std::vector<gw::SunCaster> kept;
    const auto start = std::chrono::steady_clock::now();
    for (int run = 0; run < runs; ++run) {
        gw::SunCasterSelection selection(field);
        for (const auto& box : boxes)
            selection.consider(box, gw::SunCasterKind::unit);
        selection.finish(kept);
    }
    const std::chrono::duration<double, std::micro> elapsed =
        std::chrono::steady_clock::now() - start;
    std::printf(
        "sun shadow: 2000 casters, %.2f us per selection (%d runs)\n", elapsed.count() / runs, runs
    );
    OA_CHECK(kept.size() == 256 && kept.front().x0 == 1999 && kept.back().x0 == 1744);
}

void test_wide_cell() {
    bind_sun(128, 255, 128);
    const gw::SunCaster box{0, 0, 0, 24, 24, 24};
    gw::SunShadowField field;
    field.right = 2049;
    field.bottom = 64;
    field.cell = 16;
    field.casters = std::span<const gw::SunCaster>{&box, 1};
    const gw::SunShadowLaid grown = gw::lay_sun_shadows(field, true);
    OA_CHECK(grown.draw);
    OA_CHECK(grown.grid.cell == 32);
    OA_CHECK(grown.grid.columns <= gw::sun_shadow_grid_limit);
    OA_CHECK(grown.grid.rows <= gw::sun_shadow_grid_limit);
    OA_CHECK(grown.grid.columns > 0);
    OA_CHECK(!grown.mask.empty());
    OA_CHECK(grown.mask[0] == 0);
    field.right = 2048;
    const gw::SunShadowLaid exact = gw::lay_sun_shadows(field, true);
    OA_CHECK(exact.draw);
    OA_CHECK(exact.grid.cell == 16);
    OA_CHECK(exact.grid.columns == 128);
    OA_CHECK(!exact.mask.empty());
    OA_CHECK(exact.mask[0] == 0);
}

} // namespace

int main() {
    test_stored_frame();
    test_walk_bounds();
    test_frame();
    test_real_sizes();
    test_unit_quads();
    test_boxes_and_card();
    test_edges();
    test_army_cost();
    test_caster_boundary();
    test_mixed_casters();
    test_nearest_units();
    test_caster_cost();
    test_wide_cell();
    return oa::test::check_exit_status();
}
