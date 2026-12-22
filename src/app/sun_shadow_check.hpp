// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The sun-shadow check. The library projects a field the caller built.
// This header is the check's own: the environment switch, the pack the
// check writes, and the camera it turns to. The running game includes it.

#include "oa/app/package_install/oagfx.hpp"
#include "oa/core/unit.h"
#include "oa/formats/tnt.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/sim/model_runtime/instance.hpp"

#include <algorithm>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

/// The check runs when the environment value is exactly "1".
inline bool sun_shadow_check_on() {
    return oa::platform::environment_value("OA_SUN_SHADOWS") == "1";
}

/// Yaw and pitch of the wide view the check turns to. The same pitch the
/// installed-face check uses. A view this wide grows the shadow cell.
inline constexpr float sun_shadow_check_yaw = 20.0F;
inline constexpr float sun_shadow_check_pitch = -53.0F;

/// Battlefield of the sample frames, then the timed frame.
inline constexpr int sun_shadow_check_width = 640;
inline constexpr int sun_shadow_check_height = 480;
inline constexpr int sun_shadow_timed_width = 1920;
inline constexpr int sun_shadow_timed_height = 1080;

/// Writes a pack that stores one sun for `map`. `map` is the key the
/// lookup matches, already in the stored form.
inline bool sun_shadow_write_pack(const std::filesystem::path& folder, std::string_view map) {
    std::error_code failed;
    std::filesystem::create_directories(folder, failed);
    if (failed)
        return false;
    std::ofstream texture(folder / "sun.rgba", std::ios::binary);
    const uint8_t* white = oa::present::gpu_world::sun_shadow_white_texels();
    texture.write(reinterpret_cast<const char*>(white), 4);
    if (!texture)
        return false;
    std::ofstream manifest(folder / "oagfx.yaml", std::ios::binary);
    manifest << "oagfx: 1\n"
                "id: sun-shadow\n"
                "name: Sun shadow\n"
                "version: \"1.0\"\n"
                "author:\n"
                "  name: The Open Annihilation Authors\n"
                "licence: Original work.\n"
                "assets:\n"
                "  - original: sun-mark\n"
                "    file: sun.rgba\n"
                "    role: texture\n"
                "    format: rgba8\n"
                "    width: 1\n"
                "    height: 1\n"
                "suns:\n"
                "  - map: \""
             << map
             << "\"\n"
                "    direction: [192, 192, 128]\n";
    return static_cast<bool>(manifest);
}

/// The Graphics folder that holds the check's sun pack.
inline std::filesystem::path sun_shadow_pack_folder(const std::filesystem::path& user) {
    return user / std::filesystem::path(std::string(package_install::oagfx::graphics_folder_name)) /
           "sun-shadow";
}

/// One bit per card unit id, so checking every posed building takes one pass.
using SunShadowCardUnits = std::bitset<UINT16_MAX + 1u>;

/// Gathers the posed models on a built frame, skipping markers and invalid instances.
/// @param scene the built frame
/// @param[in,out] selection the frame's shared caster list
/// @param[out] boxed the unit ids with valid card boxes
template <typename Scene>
void sun_shadow_model_casters(
    const Scene& scene,
    oa::present::gpu_world::SunCasterSelection& selection,
    SunShadowCardUnits& boxed
) {
    namespace gpu = oa::present::gpu_world;
    for (const auto& unit : scene.cards.units) {
        if (unit.marker)
            continue;
        if (unit.instance >= scene.cards.instances.size())
            continue;
        const auto& instance = scene.cards.instances[unit.instance];
        gpu::SunCaster box{};
        if (!gpu::sun_shadow_model_box(
                instance.origin[0],
                instance.origin[1],
                instance.origin[2],
                scene.cards.positions,
                instance.positions,
                instance.position_count,
                box
            ))
            continue;
        boxed.set(unit.unit_id);
        selection.consider(
            box, unit.unit_id == 0 ? gpu::SunCasterKind::feature : gpu::SunCasterKind::unit
        );
    }
}

/// The box of a building the card did not pack. The frame posed its
/// vertices; local z is negated, as the scene places those vertices.
template <typename Draw>
bool sun_shadow_posed_box(const Draw& draw, oa::present::gpu_world::SunCaster& box) {
    if (draw.stand_in >= 0 || draw.preplan_omitted)
        return false;
    const auto* unit = draw.model.unit;
    const auto* instance = draw.model.instance;
    if (unit == nullptr || instance == nullptr)
        return false;
    if ((unit->flags & OA_UNIT_FLAG_BUILDING) == 0)
        return false;
    const oa::FixedVec3& at = draw.shown_position ? *draw.shown_position : unit->position;
    const float origin_x = static_cast<float>(at.x) / 65536.0F;
    const float origin_y = static_cast<float>(at.y) / 65536.0F;
    const float origin_z = static_cast<float>(at.z) / 65536.0F;
    bool any = false;
    float min_x = 0;
    float min_y = 0;
    float min_z = 0;
    float max_x = 0;
    float max_y = 0;
    float max_z = 0;
    const auto take = [&](float x, float y, float z) {
        if (!any) {
            min_x = max_x = x;
            min_y = max_y = y;
            min_z = max_z = z;
            any = true;
            return;
        }
        min_x = std::min(min_x, x);
        min_y = std::min(min_y, y);
        min_z = std::min(min_z, z);
        max_x = std::max(max_x, x);
        max_y = std::max(max_y, y);
        max_z = std::max(max_z, z);
    };
    constexpr uint16_t visible = static_cast<uint16_t>(oa::sim::model_runtime::PieceFlag::visible);
    const auto pieces = instance->pieces();
    for (std::size_t piece = 0; piece < pieces.size(); ++piece) {
        if ((pieces[piece].flags & visible) == 0)
            continue;
        const auto visit = [&](const auto& points) {
            for (const auto& point : points) {
                take(
                    origin_x + static_cast<float>(point.x) / 65536.0F,
                    origin_y + static_cast<float>(point.y) / 65536.0F,
                    origin_z - static_cast<float>(point.z) / 65536.0F
                );
            }
        };
        if (piece < draw.shown_vertices.size())
            visit(draw.shown_vertices[piece]);
        else
            visit(pieces[piece].transformed_vertices);
    }
    if (!any)
        return false;
    box.x0 = static_cast<int32_t>(std::floor(min_x));
    box.y0 = static_cast<int32_t>(std::floor(min_y));
    box.z0 = static_cast<int32_t>(std::floor(min_z));
    box.x1 = static_cast<int32_t>(std::floor(max_x)) + 1;
    box.y1 = static_cast<int32_t>(std::floor(max_y)) + 1;
    box.z1 = static_cast<int32_t>(std::floor(max_z)) + 1;
    return true;
}

/// Gathers buildings drawn as vertices unless their card already supplied a box.
/// @param boxed the unit ids with valid card boxes
/// @param models the frame's posed models
/// @param[in,out] selection the frame's shared caster list
template <typename Models>
void sun_shadow_posed_casters(
    const SunShadowCardUnits& boxed,
    const Models& models,
    oa::present::gpu_world::SunCasterSelection& selection
) {
    namespace gpu = oa::present::gpu_world;
    for (const auto& draw : models) {
        if (draw.model.unit != nullptr && boxed.test(draw.model.unit->id))
            continue;
        gpu::SunCaster box{};
        if (!sun_shadow_posed_box(draw, box))
            continue;
        selection.consider(box, gpu::SunCasterKind::unit);
    }
}

/// Gathers standing sprites, skipping shadows, explosions and missing pictures or positions.
/// @param sprites the frame's sprites
/// @param[in,out] selection the frame's shared caster list
template <typename Sprite>
void sun_shadow_sprite_casters(
    const Sprite& sprites, oa::present::gpu_world::SunCasterSelection& selection
) {
    namespace gpu = oa::present::gpu_world;
    for (const auto& sprite : sprites) {
        if (sprite.shadow)
            continue;
        if (sprite.explosion)
            continue;
        if (sprite.frame == nullptr)
            continue;
        if (!sprite.world_position)
            continue;
        const auto place = *sprite.world_position;
        gpu::SunCaster box{};
        if (!gpu::sun_shadow_sprite_box(
                gpu::sun_shadow_pixels(place.x),
                gpu::sun_shadow_pixels(place.y),
                gpu::sun_shadow_pixels(place.z),
                static_cast<int32_t>(sprite.frame->width),
                static_cast<int32_t>(sprite.frame->height),
                box
            ))
            continue;
        selection.consider(box, gpu::SunCasterKind::feature);
    }
}

/// Copies a map's height bytes. An empty map leaves the vectors empty,
/// and every sample is then height 0.
template <typename Map>
void sun_shadow_copy_heights(
    const Map* map, std::vector<uint8_t>& heights, int32_t& columns, int32_t& rows
) {
    columns = 0;
    rows = 0;
    heights.clear();
    if (map == nullptr)
        return;
    if (map->attribute_width == 0)
        return;
    columns = static_cast<int32_t>(map->attribute_width);
    rows = static_cast<int32_t>(map->attribute_height);
    heights.resize(map->attributes.size());
    for (std::size_t index = 0; index < map->attributes.size(); ++index)
        heights[index] = map->attributes[index].height;
}

/// The field a Total Annihilation frame lays. The spans address `casters`
/// and `heights`, which the caller keeps until the lay returns.
template <typename Scene, typename Sprite, typename Map>
oa::present::gpu_world::SunShadowField sun_shadow_ta_field(
    const Scene& scene,
    const Sprite* draws,
    const Map* map,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    std::vector<oa::present::gpu_world::SunCaster>& casters,
    std::vector<uint8_t>& heights
) {
    namespace gpu = oa::present::gpu_world;
    gpu::SunShadowField field;
    field.left = left;
    field.top = top;
    field.right = right;
    field.bottom = bottom;
    gpu::SunCasterSelection selection(field);
    SunShadowCardUnits boxed;
    sun_shadow_model_casters(scene, selection, boxed);
    if (draws != nullptr) {
        sun_shadow_posed_casters(boxed, draws->models, selection);
        sun_shadow_sprite_casters(draws->sprites, selection);
    }
    selection.finish(casters);
    field.cell = static_cast<int32_t>(oa::formats::tnt::layout::attribute_cell_pixels);
    sun_shadow_copy_heights(map, heights, field.height_columns, field.height_rows);
    field.heights = heights;
    field.casters = casters;
    return field;
}

/// A darkened vertex's brightness as a byte from 0 to 255.
inline int sun_shadow_brightness_byte(float brightness) {
    const float scaled = brightness * 255.0F;
    if (scaled <= 0.0F)
        return 0;
    if (scaled >= 255.0F)
        return 255;
    return static_cast<int>(scaled + 0.5F);
}

/// One line the game-frame check compares. `ground` is "flat", "slope", or "missing".
inline void sun_shadow_print_sample(
    const char* picture, int width, const char* kind, const char* ground, int mask, int brightness
) {
    std::cout << "sun shadow " << picture << ' ' << width << ": " << kind << ' ' << ground
              << " mask " << mask << " brightness " << brightness << '\n';
}

/// One line the game-frame check compares when that kind is absent.
inline void
sun_shadow_print_missing(const char* picture, int width, const char* kind, const char* ground) {
    std::cout << "sun shadow " << picture << ' ' << width << ": " << kind << ' ' << ground
              << " missing\n";
}

namespace detail {

/// The attribute cell that holds a world coordinate, rounding down.
inline int32_t floor_cell(int32_t value, int32_t edge) noexcept {
    int32_t quotient = value / edge;
    if (value < 0 && value % edge != 0)
        --quotient;
    return quotient;
}

/// The height byte at one attribute cell, or -1 off the map.
template <typename Map>
int height_at(const Map* map, int32_t column, int32_t row) {
    if (map == nullptr || column < 0 || row < 0)
        return -1;
    if (static_cast<uint32_t>(column) >= map->attribute_width)
        return -1;
    if (static_cast<uint32_t>(row) >= map->attribute_height)
        return -1;
    const std::size_t index =
        static_cast<std::size_t>(row) * map->attribute_width + static_cast<std::size_t>(column);
    if (index >= map->attributes.size())
        return -1;
    return map->attributes[index].height;
}

/// Whether the ground under a world point changes height in the next cell.
template <typename Map>
bool sloped(const Map* map, int32_t x, int32_t z) {
    constexpr int32_t cell = static_cast<int32_t>(oa::formats::tnt::layout::attribute_cell_pixels);
    const int32_t column = floor_cell(x, cell);
    const int32_t row = floor_cell(z, cell);
    const int here = height_at(map, column, row);
    const int next = height_at(map, column + 1, row);
    if (here < 0 || next < 0)
        return false;
    return here != next;
}

} // namespace detail

/// Prints the mask and the brightness the frame stored, for one unit, one
/// building and one tree, on flat ground and on a slope. A kind the frame
/// does not hold is printed missing. The wide-view line and the shadow
/// counts are printed with them.
template <typename Scene, typename Draws, typename Map>
void sun_shadow_report_frame(
    const char* picture,
    int width,
    int height,
    int window_width,
    int window_height,
    const Scene& scene,
    const Draws* draws,
    const Map* map,
    const oa::present::gpu_world::SunShadowLaid& laid,
    int shadows_before,
    int shadows_after,
    long long microseconds
) {
    namespace gpu = oa::present::gpu_world;

    struct Sample {
        bool held{false};
        int mask{255};
        int brightness{255};
    };

    Sample unit_flat{};
    Sample unit_slope{};
    Sample building_flat{};
    Sample building_slope{};
    Sample tree_flat{};
    Sample tree_slope{};
    int units = 0;
    int buildings = 0;
    int trees = 0;
    int model_features = 0;
    // Match each unit to a distinct box used by the projection. A dark
    // ground sample alone could come from a neighbouring tree.
    auto remaining = laid.casters;
    const auto match_unit = [&](const gpu::SunCaster& box) {
        const auto found = std::find(remaining.begin(), remaining.end(), box);
        if (found != remaining.end())
            remaining.erase(found);
    };
    int slopes = 0;
    int unboxed = 0;
    std::vector<uint16_t> counted;
    const auto take = [](Sample& sample, int mask, int brightness) {
        if (sample.held)
            return;
        sample.held = true;
        sample.mask = mask;
        sample.brightness = brightness;
    };
    const auto mask_at = [&](int32_t x, int32_t z) {
        if (!laid.draw)
            return 255;
        return static_cast<int>(
            gpu::sun_shadow_at(laid.grid, laid.mask, static_cast<float>(x), static_cast<float>(z))
        );
    };
    for (const auto& unit : scene.cards.units) {
        if (unit.marker)
            continue;
        if (unit.instance >= scene.cards.instances.size())
            continue;
        const auto& instance = scene.cards.instances[unit.instance];
        gpu::SunCaster box{};
        if (!gpu::sun_shadow_model_box(
                instance.origin[0],
                instance.origin[1],
                instance.origin[2],
                scene.cards.positions,
                instance.positions,
                instance.position_count,
                box
            )) {
            ++unboxed;
            continue;
        }
        const int32_t edge_x = box.x1 - box.x0;
        const int32_t edge_y = box.y1 - box.y0;
        const int32_t edge_z = box.z1 - box.z0;
        const int32_t longest = std::max(edge_x, std::max(edge_y, edge_z));
        // A feature stand-in keeps no unit id. A placed unit is a building
        // when its record says so, and a mobile unit otherwise.
        if (unit.unit_id == 0) {
            ++model_features;
            continue;
        }
        match_unit(box);
        bool building = longest >= 24;
        if (draws != nullptr) {
            for (const auto& model : draws->models) {
                const auto* body = model.model.unit;
                if (body == nullptr || body->id != unit.unit_id)
                    continue;
                building = (body->flags & OA_UNIT_FLAG_BUILDING) != 0;
                break;
            }
        }
        const int32_t x = (box.x0 + box.x1) / 2;
        const int32_t z = (box.z0 + box.z1) / 2;
        const int mask = mask_at(x, z);
        const int brightness = sun_shadow_brightness_byte(instance.brightness);
        const bool slope = detail::sloped(map, x, z);
        if (slope)
            ++slopes;
        if (building) {
            ++buildings;
            counted.push_back(unit.unit_id);
            take(slope ? building_slope : building_flat, mask, brightness);
        } else {
            ++units;
            counted.push_back(unit.unit_id);
            take(slope ? unit_slope : unit_flat, mask, brightness);
        }
    }
    // A shaded building is drawn as vertices, not as a card unit.
    if (draws != nullptr) {
        for (const auto& model : draws->models) {
            gpu::SunCaster box{};
            if (!sun_shadow_posed_box(model, box))
                continue;
            const auto* body = model.model.unit;
            if (body == nullptr)
                continue;
            bool seen = false;
            for (const uint16_t id : counted) {
                if (id == body->id) {
                    seen = true;
                    break;
                }
            }
            if (seen)
                continue;
            match_unit(box);
            ++buildings;
            counted.push_back(body->id);
            const int32_t x = (box.x0 + box.x1) / 2;
            const int32_t z = (box.z0 + box.z1) / 2;
            const int mask = mask_at(x, z);
            int brightness = 255;
            const std::size_t ground = std::min(scene.terrain_vertex_count, scene.vertices.size());
            for (std::size_t index = ground; index < scene.vertices.size(); ++index) {
                const auto& vertex = scene.vertices[index];
                const int32_t vx = static_cast<int32_t>(std::lround(vertex.x));
                const int32_t vy = static_cast<int32_t>(std::lround(vertex.height));
                const int32_t vz = static_cast<int32_t>(std::lround(vertex.z));
                if (vx < box.x0 || vx >= box.x1 || vy < box.y0 || vy >= box.y1 || vz < box.z0 ||
                    vz >= box.z1)
                    continue;
                if (vertex.terrain_size == gpu::sun_shadow_feature_nearest)
                    continue;
                if (vertex.terrain_size == gpu::sun_shadow_feature_filtered)
                    continue;
                brightness = sun_shadow_brightness_byte(vertex.brightness);
                break;
            }
            const bool slope = detail::sloped(map, x, z);
            if (slope)
                ++slopes;
            take(slope ? building_slope : building_flat, mask, brightness);
        }
    }
    if (draws != nullptr) {
        for (const auto& sprite : draws->sprites) {
            if (sprite.shadow || sprite.explosion || sprite.frame == nullptr ||
                !sprite.world_position)
                continue;
            const auto place = *sprite.world_position;
            gpu::SunCaster box{};
            if (!gpu::sun_shadow_sprite_box(
                    gpu::sun_shadow_pixels(place.x),
                    gpu::sun_shadow_pixels(place.y),
                    gpu::sun_shadow_pixels(place.z),
                    static_cast<int32_t>(sprite.frame->width),
                    static_cast<int32_t>(sprite.frame->height),
                    box
                ))
                continue;
            ++trees;
            const int32_t x = (box.x0 + box.x1) / 2;
            const int32_t z = (box.z0 + box.z1) / 2;
            const int mask = mask_at(x, z);
            int brightness = 255;
            const std::size_t ground = std::min(scene.terrain_vertex_count, scene.vertices.size());
            for (std::size_t index = ground; index < scene.vertices.size(); ++index) {
                const auto& vertex = scene.vertices[index];
                const int32_t vx = static_cast<int32_t>(std::lround(vertex.x));
                const int32_t vy = static_cast<int32_t>(std::lround(vertex.height));
                const int32_t vz = static_cast<int32_t>(std::lround(vertex.z));
                if (vx < box.x0 || vx >= box.x1 || vy < box.y0 || vy >= box.y1 || vz < box.z0 ||
                    vz >= box.z1)
                    continue;
                if (vertex.terrain_size == gpu::sun_shadow_feature_nearest)
                    continue;
                if (vertex.terrain_size == gpu::sun_shadow_feature_filtered)
                    continue;
                brightness = sun_shadow_brightness_byte(vertex.brightness);
                break;
            }
            const bool slope = detail::sloped(map, x, z);
            if (slope)
                ++slopes;
            take(slope ? tree_slope : tree_flat, mask, brightness);
        }
    }
    const auto line = [&](const char* kind, const char* ground, const Sample& sample) {
        if (!sample.held)
            sun_shadow_print_missing(picture, width, kind, ground);
        else
            sun_shadow_print_sample(picture, width, kind, ground, sample.mask, sample.brightness);
    };
    line("unit", "flat", unit_flat);
    line("unit", "slope", unit_slope);
    line("building", "flat", building_flat);
    line("building", "slope", building_slope);
    line("tree", "flat", tree_flat);
    line("tree", "slope", tree_slope);
    std::cout << "sun shadow " << picture << ' ' << width << ": wide cell " << laid.grid.cell
              << " columns " << laid.grid.columns << " rows " << laid.grid.rows << " draw "
              << (laid.draw ? 1 : 0) << '\n';
    std::cout << "sun shadow " << picture << ' ' << width << ": shadows " << shadows_before << ' '
              << shadows_after << '\n';
    std::cout << "sun shadow " << picture << ' ' << width << ": seen units " << units
              << " buildings " << buildings << " trees " << trees << " slopes " << slopes
              << " unboxed " << unboxed << '\n';
    std::cout << "sun shadow " << picture << ' ' << width << ": lay " << microseconds << " us view "
              << width << 'x' << height << " window " << window_width << 'x' << window_height
              << " mask " << laid.mask.size() << " card " << gpu::sun_shadow_card_bytes()
              << " casters " << laid.casters.size() << " posed " << (units + buildings) << '\n';
    const auto kept = laid.casters.size() - remaining.size();
    const auto posed = static_cast<std::size_t>(units + buildings);
    std::cout << "sun shadow " << picture << ' ' << width << ": kept units " << kept << '/' << posed
              << " features " << remaining.size() << '/' << (trees + model_features) << '\n';
    std::cout.flush();
    if (laid.draw && kept != std::min<std::size_t>(posed, gpu::sun_shadow_caster_limit))
        throw std::runtime_error("sun shadow: the frame lost a unit caster");
}

} // namespace oa::app
