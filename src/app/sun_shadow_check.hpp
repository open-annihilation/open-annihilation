// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The sun-shadow check. The library projects a field the caller built.
// This header is the check's own: the environment switch, the pack the
// check writes, and the camera it turns to. The running game includes it.

#include "oa/app/package_install/oagfx.hpp"
#include "oa/platform/system.hpp"
#include "oa/present/gpu_world/sun_shadows.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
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

/// Edge of the squares a map has a height for, in map pixels.
inline constexpr int32_t sun_shadow_height_cell = 16;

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

/// The box of a model the card did not pack: a building, or a model kept in
/// layers. Local z is negated, as the scene places those vertices.
inline bool sun_shadow_posed_box(
    const oa::present::scene::Frame& frame,
    const oa::present::scene::MeshDraw& mesh,
    oa::present::gpu_world::SunCaster& box
) {
    if (mesh.scenery || !mesh.drawn || (!mesh.structure && !mesh.layered))
        return false;
    constexpr float fixed = 65536.0F;
    const std::array origin{
        static_cast<float>(mesh.position.x) / fixed,
        static_cast<float>(mesh.position.y) / fixed,
        static_cast<float>(mesh.position.z) / fixed
    };
    constexpr float none = std::numeric_limits<float>::infinity();
    std::array low{none, none, none};
    std::array high{-none, -none, -none};
    for (const auto& piece : oa::present::scene::pieces_of(frame, mesh)) {
        if ((piece.flags & oa::present::scene::piece_visible) == 0)
            continue;
        for (const auto& point : piece.points) {
            const std::array placed{
                origin[0] + static_cast<float>(point.x) / fixed,
                origin[1] + static_cast<float>(point.y) / fixed,
                origin[2] - static_cast<float>(point.z) / fixed
            };
            for (std::size_t axis = 0; axis < placed.size(); ++axis) {
                low[axis] = std::min(low[axis], placed[axis]);
                high[axis] = std::max(high[axis], placed[axis]);
            }
        }
    }
    if (low[0] > high[0])
        return false;
    const auto edge = [](float value) { return static_cast<int32_t>(std::floor(value)); };
    box = {
        edge(low[0]),
        edge(low[1]),
        edge(low[2]),
        edge(high[0]) + 1,
        edge(high[1]) + 1,
        edge(high[2]) + 1
    };
    return true;
}

/// Gathers models drawn as vertices unless their card already supplied a box.
/// @param boxed the unit ids with valid card boxes
/// @param frame the frame's posed models
/// @param[in,out] selection the frame's shared caster list
inline void sun_shadow_posed_casters(
    const SunShadowCardUnits& boxed,
    const oa::present::scene::Frame& frame,
    oa::present::gpu_world::SunCasterSelection& selection
) {
    namespace gpu = oa::present::gpu_world;
    for (const auto& mesh : frame.meshes) {
        if (boxed.test(static_cast<uint16_t>(mesh.id)))
            continue;
        gpu::SunCaster box{};
        if (!sun_shadow_posed_box(frame, mesh, box))
            continue;
        selection.consider(box, gpu::SunCasterKind::unit);
    }
}

/// The size of a sprite's picture, or none for a sprite without one.
inline std::optional<std::array<int32_t, 2>>
sun_shadow_sprite_size(const oa::present::scene::SpriteDraw& sprite) {
    if (sprite.frame != nullptr)
        return std::array<int32_t, 2>{sprite.frame->width, sprite.frame->height};
    if (sprite.packed != nullptr)
        return std::array<int32_t, 2>{sprite.packed->width, sprite.packed->height};
    return std::nullopt;
}

/// The box a standing sprite casts its shadow from.
///
/// @param sprite the picture
/// @param[out] box the box
/// @return false for a shadow, an explosion, and a sprite with no picture or place
template <typename Sprite>
bool sun_shadow_picture_box(const Sprite& sprite, oa::present::gpu_world::SunCaster& box) {
    namespace gpu = oa::present::gpu_world;
    const auto size = sun_shadow_sprite_size(sprite);
    if (sprite.shadow || sprite.explosion || !size || !sprite.world_position)
        return false;
    const auto place = *sprite.world_position;
    return gpu::sun_shadow_sprite_box(
        gpu::sun_shadow_pixels(place.x),
        gpu::sun_shadow_pixels(place.y),
        gpu::sun_shadow_pixels(place.z),
        (*size)[0],
        (*size)[1],
        box
    );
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
        gpu::SunCaster box{};
        if (!sun_shadow_picture_box(sprite, box))
            continue;
        selection.consider(box, gpu::SunCasterKind::feature);
    }
}

/// Copies a map's height bytes. A map without cells leaves the vectors empty,
/// and every sample is then height 0.
inline void sun_shadow_copy_heights(
    const oa::present::scene::TerrainSource& terrain,
    std::vector<uint8_t>& heights,
    int32_t& columns,
    int32_t& rows
) {
    constexpr int32_t cells = oa::present::scene::terrain_cell_edge / sun_shadow_height_cell;
    columns = std::max(terrain.cells_x, 0) * cells;
    rows = std::max(terrain.cells_y, 0) * cells;
    heights.clear();
    heights.reserve(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows));
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t column = 0; column < columns; ++column)
            heights.push_back(
                static_cast<uint8_t>(terrain.height(
                    terrain.context, column * sun_shadow_height_cell, row * sun_shadow_height_cell
                ))
            );
}

/// The field a battle's frame lays. The spans address `casters` and
/// `heights`, which the caller keeps until the lay returns.
///
/// @param scene the built frame
/// @param frame what it was built from
/// @param terrain the map
/// @param crop the ground laid on: left, top, right and bottom in map pixels
/// @param[out] casters what stands in the sun
/// @param[out] heights the map's heights
template <typename Scene>
oa::present::gpu_world::SunShadowField sun_shadow_field(
    const Scene& scene,
    const oa::present::scene::Frame& frame,
    const oa::present::scene::TerrainSource& terrain,
    const std::array<int32_t, 4>& crop,
    std::vector<oa::present::gpu_world::SunCaster>& casters,
    std::vector<uint8_t>& heights
) {
    namespace gpu = oa::present::gpu_world;
    gpu::SunShadowField field;
    field.left = crop[0];
    field.top = crop[1];
    field.right = crop[2];
    field.bottom = crop[3];
    gpu::SunCasterSelection selection(field);
    SunShadowCardUnits boxed;
    sun_shadow_model_casters(scene, selection, boxed);
    sun_shadow_posed_casters(boxed, frame, selection);
    sun_shadow_sprite_casters(frame.sprites, selection);
    selection.finish(casters);
    field.cell = sun_shadow_height_cell;
    sun_shadow_copy_heights(terrain, heights, field.height_columns, field.height_rows);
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

/// Whether the ground under a world point changes height in the next cell.
inline bool sloped(const oa::present::scene::TerrainSource& terrain, int32_t x, int32_t z) {
    const int32_t width = terrain.cells_x * oa::present::scene::terrain_cell_edge;
    const int32_t height = terrain.cells_y * oa::present::scene::terrain_cell_edge;
    if (x < 0 || z < 0 || x + sun_shadow_height_cell >= width || z >= height)
        return false;
    return terrain.height(terrain.context, x, z) !=
           terrain.height(terrain.context, x + sun_shadow_height_cell, z);
}

} // namespace detail

/// Prints one line for a battle Runtime does not run: what the lay stored,
/// and the brightness of the first unit.
///
/// @param name what the line calls the game
/// @param scene the built frame, laid
/// @param laid what the lay stored
template <typename Scene>
void sun_shadow_report_battle(
    std::string_view name, const Scene& scene, const oa::present::gpu_world::SunShadowLaid& laid
) {
    const int mask =
        laid.mask.empty() ? 255 : *std::min_element(laid.mask.begin(), laid.mask.end());
    std::cout << "sun shadow " << name << ": draw " << (laid.draw ? 1 : 0) << " cell "
              << laid.grid.cell << " columns " << laid.grid.columns << " rows " << laid.grid.rows
              << " casters " << laid.casters.size() << " mask " << mask << " brightness "
              << (scene.unit_ranges.empty()
                      ? 255
                      : sun_shadow_brightness_byte(
                            scene.vertices[scene.unit_ranges.front().first_vertex].brightness
                        ))
              << '\n';
}

/// The brightness of the first standing vertex inside a box, or 255 for none.
///
/// @param scene the turned view's vertices
/// @param box the box, in map pixels
template <typename Scene>
int sun_shadow_brightness_in(const Scene& scene, const oa::present::gpu_world::SunCaster& box) {
    namespace gpu = oa::present::gpu_world;
    const std::size_t ground = std::min(scene.terrain_vertex_count, scene.vertices.size());
    for (std::size_t index = ground; index < scene.vertices.size(); ++index) {
        const auto& vertex = scene.vertices[index];
        const int32_t x = static_cast<int32_t>(std::lround(vertex.x));
        const int32_t y = static_cast<int32_t>(std::lround(vertex.height));
        const int32_t z = static_cast<int32_t>(std::lround(vertex.z));
        if (x < box.x0 || x >= box.x1 || y < box.y0 || y >= box.y1 || z < box.z0 || z >= box.z1)
            continue;
        if (vertex.terrain_size == gpu::sun_shadow_feature_nearest ||
            vertex.terrain_size == gpu::sun_shadow_feature_filtered)
            continue;
        return sun_shadow_brightness_byte(vertex.brightness);
    }
    return 255;
}

/// Prints the mask and the brightness the frame stored, for one unit, one
/// building and one tree, on flat ground and on a slope. A kind the frame
/// does not hold is printed missing. The wide-view line and the shadow
/// counts are printed with them.
template <typename Scene>
void sun_shadow_report_frame(
    const char* picture,
    int width,
    int height,
    int window_width,
    int window_height,
    const Scene& scene,
    const oa::present::scene::Frame& frame,
    const oa::present::scene::TerrainSource& terrain,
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
        for (const auto& mesh : frame.meshes) {
            if (mesh.scenery || mesh.id != unit.unit_id)
                continue;
            building = mesh.structure;
            break;
        }
        const int32_t x = (box.x0 + box.x1) / 2;
        const int32_t z = (box.z0 + box.z1) / 2;
        const int mask = mask_at(x, z);
        const int brightness = sun_shadow_brightness_byte(instance.brightness);
        const bool slope = detail::sloped(terrain, x, z);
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
    {
        for (const auto& mesh : frame.meshes) {
            gpu::SunCaster box{};
            if (!sun_shadow_posed_box(frame, mesh, box))
                continue;
            const auto id = static_cast<uint16_t>(mesh.id);
            if (std::find(counted.begin(), counted.end(), id) != counted.end())
                continue;
            match_unit(box);
            ++buildings;
            counted.push_back(id);
            const int32_t x = (box.x0 + box.x1) / 2;
            const int32_t z = (box.z0 + box.z1) / 2;
            const int mask = mask_at(x, z);
            const int brightness = sun_shadow_brightness_in(scene, box);
            const bool slope = detail::sloped(terrain, x, z);
            if (slope)
                ++slopes;
            take(slope ? building_slope : building_flat, mask, brightness);
        }
    }
    {
        for (const auto& sprite : frame.sprites) {
            gpu::SunCaster box{};
            if (!sun_shadow_picture_box(sprite, box))
                continue;
            ++trees;
            const int32_t x = (box.x0 + box.x1) / 2;
            const int32_t z = (box.z0 + box.z1) / 2;
            const int mask = mask_at(x, z);
            const int brightness = sun_shadow_brightness_in(scene, box);
            const bool slope = detail::sloped(terrain, x, z);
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
