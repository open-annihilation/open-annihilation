// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Shadows from a map's sun. One orthographic view, fitted to the ground in
// the picture and to whatever can throw a shadow into it, is snapped to
// whole texels and drawn on the card from the posed geometry. Receivers
// compare a depth. A whole unit takes one brightness, judged low on the
// unit, and does not shadow itself. The kept ground and the ground sent
// ahead are left as the frame built them.
//
// Total Annihilation and Kingdoms both call lay_sun_shadows. The setting
// off releases the view and leaves the frame byte for byte.

#include "oa/base/layout/types.h"
#include "oa/present/materials/lighting.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace oa::present::gpu_world {

/// Texels on one side of the shadow map. A light machine uses the smaller one.
inline constexpr int32_t sun_shadow_map_edge = 2048;
inline constexpr int32_t sun_shadow_map_edge_light = 1024;

/// Fragment samplers the scene binds: nearest atlas, linear atlas, sun map.
inline constexpr int sun_shadow_bound_samplers = 3;

/// Map-feature terrain sizes. The ground pass shades these per fragment.
inline constexpr float sun_shadow_feature_nearest = -6.0f;
inline constexpr float sun_shadow_feature_filtered = -7.0f;

/// World pixels in one 16.16 coordinate.
inline constexpr int32_t sun_shadow_fixed_pixel = 65536;

/// Fully shadowed brightness keeps this share of 255.
inline constexpr int sun_shadow_dark_share = 128;

/// One caster's volume, half-open on every edge. The fit uses it to widen
/// the sun's view. The shadow's shape is the posed triangles, not this box.
struct SunCaster {
    int32_t x0{};
    int32_t y0{};
    int32_t z0{};
    int32_t x1{};
    int32_t y1{};
    int32_t z1{};

    /// Compares all six edges of two volumes.
    /// @param other the box to compare
    /// @return true when both boxes cover the same volume
    bool operator==(const SunCaster& other) const = default;
};

/// The crop, the source height grid, and the volumes that can cast into it.
///
/// `heights` is row-major from `height_origin_x` and `height_origin_z`, one
/// byte a cell. An empty grid uses a low span above height 0.
struct SunShadowField {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    int32_t cell{16};
    int32_t height_origin_x{};
    int32_t height_origin_z{};
    int32_t height_columns{};
    int32_t height_rows{};
    std::span<const uint8_t> heights{};
    std::span<const SunCaster> casters{};
    bool light_machine{false};
    /// The map's side in texels. Zero asks for the machine's edge.
    int32_t resolution{0};
};

/// The sun's orthographic view for one frame. `draw` is false when the
/// frame casts nothing. Depth 0 is the near plane, toward the sun, and 1
/// is the far plane. `bias` is in that same depth.
struct SunShadowView {
    bool draw{false};
    int32_t resolution{0};
    float light[3]{};
    float right[3]{};
    float up[3]{};
    float origin_u{0};
    float origin_v{0};
    float near_depth{0};
    float depth_span{1};
    float texel{1};
    float bias{0};
};

/// One model's sample. `depth` below 0 means the instance is not judged.
/// Otherwise it is the depth an occluder must beat, and `x`, `y`, `z` is
/// the place low on the unit where the map is read. Every part of one unit
/// shares one sample.
struct SunReceiverSample {
    float x{0};
    float y{0};
    float z{0};
    float depth{-1};
};

/// What one lay stored. `casters` are the volumes the view was fitted to.
/// `mask_bytes` is the shadow map's picture, 0 when nothing is drawn.
struct SunShadowLaid {
    bool draw{false};
    SunShadowView view{};
    std::vector<SunCaster> casters{};
    int32_t columns{0};
    int32_t rows{0};
    std::size_t mask_bytes{0};
};

/// What the fit is asked for, apart from a frame's height grid.
struct SunShadowFit {
    int32_t left{};
    int32_t top{};
    int32_t right{};
    int32_t bottom{};
    int32_t low{};
    int32_t high{};
    materials::MapLight light{};
    int32_t resolution{sun_shadow_map_edge};
    std::span<const SunCaster> casters{};
};

/// Brightness after one mask byte. Off, or a lit byte, returns `brightness`.
///
/// A shadowed byte keeps the share (128 + mask / 2) / 255, so 0 keeps
/// 128/255 of the brightness and 255 keeps all of it. Overlapping shadows
/// do not add: a texel is either in shadow or lit.
///
/// @param brightness the brightness before the shadow, usually in [0, 1]
/// @param mask 0 in shadow, 255 in light
/// @param enabled false leaves `brightness` as it is
/// @return the brightness to upload
[[nodiscard]] float brightness_in_sun_shadow(float brightness, uint8_t mask, bool enabled) noexcept;

/// Fits the sun's view to the ground in the crop and to `casters`.
///
/// The sun off, a sun that is not above the ground, an empty crop, or a
/// resolution below 16 draws nothing. The texel is the next power of two
/// that covers the view, and the view's centre moves in whole texels, so a
/// smaller move of the camera leaves the same edge.
///
/// @param fit the crop, the height span, the sun and the volumes
/// @return the view, with draw false when nothing is cast
[[nodiscard]] SunShadowView fit_sun_shadow_view(const SunShadowFit& fit) noexcept;

/// Writes the view as the four camera rows the model and scene stages
/// already project with: horizontal, vertical, depth, viewport.
///
/// A view that is not drawing writes zeros. Viewport x and y are the
/// resolution, and viewport w is the depth bias.
///
/// @param view the fitted view
/// @param rows sixteen floats
void sun_shadow_camera_rows(const SunShadowView& view, float* rows) noexcept;

/// The view's depth at a world point, 0 at the near plane and 1 at the far.
///
/// @param view the fitted view
/// @param x world x
/// @param y world height
/// @param z world z
/// @return the depth, not clamped
[[nodiscard]] float
sun_shadow_map_depth(const SunShadowView& view, float x, float y, float z) noexcept;

/// Drops the view. The next frame allocates nothing until shadows are drawn.
void release_sun_shadow_card() noexcept;

/// The view publish stored, or a view that is not drawing after release.
[[nodiscard]] SunShadowView sun_shadow_view() noexcept;

/// One sample a model instance, in the instances' order, or empty.
[[nodiscard]] std::span<const SunReceiverSample> sun_shadow_samples() noexcept;

/// Bytes of the shadow map while it is drawing, otherwise 0.
[[nodiscard]] std::size_t sun_shadow_card_bytes() noexcept;

/// Four white bytes. The card binds these when the frame is not drawing shadows.
[[nodiscard]] inline const uint8_t* sun_shadow_white_texels() noexcept {
    static const uint8_t white[4] = {255, 255, 255, 255};
    return white;
}

/// Bytes of an RGBA picture.
[[nodiscard]] inline uint32_t sun_shadow_texel_bytes(uint32_t width, uint32_t height) noexcept {
    return width * height * 4u;
}

/// Samplers a scene stage declares. A vertex stage has none. Resolve keeps one.
[[nodiscard]] inline uint32_t sun_shadow_scene_samplers(bool vertex, bool resolve) noexcept {
    if (vertex)
        return 0;
    if (resolve)
        return 1;
    return static_cast<uint32_t>(sun_shadow_bound_samplers);
}

/// A pack is read for a picture with programmable materials, or any card picture,
/// so a card picture can take the map's sun without taking its face pictures.
[[nodiscard]] inline bool sun_shadow_reads_pack(bool programmable, bool card) noexcept {
    if (programmable)
        return true;
    if (card)
        return true;
    return false;
}

/// The half-open box of a posed model. `positions` is local x, y, z.
/// World is the origin plus that point. A short list covers nothing.
[[nodiscard]] inline bool sun_shadow_model_box(
    float origin_x,
    float origin_y,
    float origin_z,
    std::span<const float> positions,
    std::size_t first,
    std::size_t count,
    SunCaster& box
) noexcept {
    if (count < 1)
        return false;
    const std::size_t begin = first * 3;
    const std::size_t need = count * 3;
    if (positions.size() < begin + need)
        return false;
    float min_x = positions[begin];
    float min_y = positions[begin + 1];
    float min_z = positions[begin + 2];
    float max_x = min_x;
    float max_y = min_y;
    float max_z = min_z;
    for (std::size_t point = 1; point < count; ++point) {
        const std::size_t at = begin + point * 3;
        min_x = std::min(min_x, positions[at]);
        min_y = std::min(min_y, positions[at + 1]);
        min_z = std::min(min_z, positions[at + 2]);
        max_x = std::max(max_x, positions[at]);
        max_y = std::max(max_y, positions[at + 1]);
        max_z = std::max(max_z, positions[at + 2]);
    }
    box.x0 = static_cast<int32_t>(std::floor(origin_x + min_x));
    box.y0 = static_cast<int32_t>(std::floor(origin_y + min_y));
    box.z0 = static_cast<int32_t>(std::floor(origin_z + min_z));
    box.x1 = static_cast<int32_t>(std::floor(origin_x + max_x)) + 1;
    box.y1 = static_cast<int32_t>(std::floor(origin_y + max_y)) + 1;
    box.z1 = static_cast<int32_t>(std::floor(origin_z + max_z)) + 1;
    return true;
}

/// The box a model instance's vertices fill in the world, wherever the scene
/// keeps them: posed in its positions, placed by the card, which knows the
/// bounds only, or turned by the card about its root.
///
/// @param cards the scene's models on the card
/// @param instance one of its instances
/// @param[out] box the box
/// @return false for an instance without vertices or bounds
template <typename Cards, typename Instance>
[[nodiscard]] bool
sun_shadow_instance_box(const Cards& cards, const Instance& instance, SunCaster& box) {
    const auto enclose = [&](const std::array<float, 3>& low, const std::array<float, 3>& high) {
        const auto edge = [](float value) { return static_cast<int32_t>(std::floor(value)); };
        box = {
            edge(instance.origin[0] + low[0]),
            edge(instance.origin[1] + low[1]),
            edge(instance.origin[2] + low[2]),
            edge(instance.origin[0] + high[0]) + 1,
            edge(instance.origin[1] + high[1]) + 1,
            edge(instance.origin[2] + high[2]) + 1
        };
        return true;
    };
    if constexpr (requires { cards.placements[instance.placement].low; }) {
        if (instance.placement != 0) {
            if (instance.placement > cards.placements.size())
                return false;
            const auto& placed = cards.placements[instance.placement - 1];
            return enclose(placed.low, placed.high);
        }
    }
    if constexpr (requires { cards.root_prefix_recipes[instance.root_prefix].geometry; }) {
        if (instance.root_prefix != 0) {
            if (instance.root_prefix > cards.root_prefix_recipes.size())
                return false;
            const auto& recipe = cards.root_prefix_recipes[instance.root_prefix - 1];
            if (!recipe.geometry)
                return false;
            const auto& geometry = *recipe.geometry;
            constexpr float none = std::numeric_limits<float>::infinity();
            std::array<float, 3> low{none, none, none};
            std::array<float, 3> high{-none, -none, -none};
            const std::size_t pieces =
                std::min(geometry.piece_bounds.size(), geometry.objects.size());
            for (std::size_t piece = 0; piece < pieces; ++piece) {
                if (geometry.piece_vertices[piece] >= geometry.piece_vertices[piece + 1])
                    continue;
                const auto& bounds = geometry.piece_bounds[piece];
                low = {
                    std::min(low[0], static_cast<float>(bounds.low.x)),
                    std::min(low[1], static_cast<float>(bounds.low.y)),
                    std::min(low[2], static_cast<float>(bounds.low.z))
                };
                high = {
                    std::max(high[0], static_cast<float>(bounds.high.x)),
                    std::max(high[1], static_cast<float>(bounds.high.y)),
                    std::max(high[2], static_cast<float>(bounds.high.z))
                };
            }
            if (low[0] > high[0])
                return false;
            constexpr float fixed = 65536.0f;
            constexpr float one = 1073741824.0f; // of the turn's 30 fraction bits
            const float sine = static_cast<float>(recipe.rotation.sine) / one;
            const float cosine = static_cast<float>(recipe.rotation.cosine) / one;
            std::array<float, 3> least{none, none, none};
            std::array<float, 3> most{-none, -none, -none};
            for (const float x : {low[0], high[0]}) {
                for (const float z : {low[2], high[2]}) {
                    const float turned_x =
                        x * cosine - z * sine + static_cast<float>(recipe.placement.x);
                    const float turned_z =
                        x * sine + z * cosine + static_cast<float>(recipe.placement.z);
                    // The scene's z runs the other way.
                    least[0] = std::min(least[0], turned_x / fixed);
                    most[0] = std::max(most[0], turned_x / fixed);
                    least[2] = std::min(least[2], -turned_z / fixed);
                    most[2] = std::max(most[2], -turned_z / fixed);
                }
            }
            const float raised = static_cast<float>(recipe.placement.y);
            least[1] = (low[1] + raised) / fixed;
            most[1] = (high[1] + raised) / fixed;
            return enclose(least, most);
        }
    }
    return sun_shadow_model_box(
        instance.origin[0],
        instance.origin[1],
        instance.origin[2],
        cards.positions,
        instance.positions,
        instance.position_count,
        box
    );
}

/// The half-open box of a sprite. Width below 2 or height below 1 covers nothing.
/// The box is `width / 2` each side of the place and `height` above it.
[[nodiscard]] inline bool sun_shadow_sprite_box(
    int32_t x, int32_t y, int32_t z, int32_t width, int32_t height, SunCaster& box
) noexcept {
    if (width < 2)
        return false;
    if (height < 1)
        return false;
    const int32_t half = width / 2;
    box.x0 = x - half;
    box.y0 = y;
    box.z0 = z - half;
    box.x1 = x + half;
    box.y1 = y + height;
    box.z1 = z + half;
    return true;
}

/// Reads one packed 16.16 coordinate into a local and converts it.
///
/// @param coordinate the packed coordinate
/// @return whole world pixels, toward zero
inline int32_t sun_shadow_pixels(oa_fixed coordinate) noexcept {
    const oa_fixed value = coordinate;
    return static_cast<int32_t>(value / sun_shadow_fixed_pixel);
}

/// Fits `field` and publishes the view, or releases it.
///
/// `enabled` false releases the view. The sun off, a sun that is not above
/// the ground, or an empty crop does the same.
///
/// @param field the crop, the source heights and the volumes
/// @param light the map's sun
/// @param enabled false leaves the frame unshadowed
/// @return the view, with draw false when nothing was published
[[nodiscard]] SunShadowLaid
lay_sun_shadows(const SunShadowField& field, const materials::MapLight& light, bool enabled);

/// Drops the frame's cast quads once a view is published.
///
/// A scene lists a type, a depth, corners and groups beside each cast.
/// Whichever of those the scene keeps are cleared with the casts, so the
/// lists still agree and the cast pass is not drawn.
template <typename Cards>
void drop_published_casts(Cards& cards) {
    cards.casts.clear();
    if constexpr (requires { cards.cast_types.clear(); })
        cards.cast_types.clear();
    if constexpr (requires { cards.cast_listed.clear(); })
        cards.cast_listed.clear();
    if constexpr (requires { cards.cast_groups.clear(); })
        cards.cast_groups.clear();
    if constexpr (requires { cards.cast_corners = std::size_t{}; })
        cards.cast_corners = 0;
    if constexpr (requires { cards.cast_depths = 0; })
        cards.cast_depths = 0;
}

namespace detail {

/// Stores the frame's model samples. Empty clears them.
void publish_sun_samples(std::span<const SunReceiverSample> samples);

/// The front depth of a volume: the corner nearest the sun.
inline float sun_shadow_front(const SunShadowView& view, const SunCaster& box) noexcept {
    float front = sun_shadow_map_depth(
        view, static_cast<float>(box.x0), static_cast<float>(box.y0), static_cast<float>(box.z0)
    );
    const int32_t xs[2] = {box.x0, box.x1};
    const int32_t ys[2] = {box.y0, box.y1};
    const int32_t zs[2] = {box.z0, box.z1};
    for (const int32_t x : xs) {
        for (const int32_t y : ys) {
            for (const int32_t z : zs) {
                front = std::min(
                    front,
                    sun_shadow_map_depth(
                        view, static_cast<float>(x), static_cast<float>(y), static_cast<float>(z)
                    )
                );
            }
        }
    }
    return front;
}

/// Writes one shared sample for every part of one unit, and one each for
/// the rest. `units` names an instance and a unit id; id 0 is not grouped.
template <typename Scene>
void assign_sun_samples(Scene& scene, const SunShadowView& view) {
    auto& instances = scene.cards.instances;
    std::vector<SunReceiverSample> samples(instances.size());
    std::vector<char> claimed(instances.size(), 0);
    const auto claim = [&](std::size_t index, const SunReceiverSample& sample) {
        if (index >= samples.size() || claimed[index] != 0)
            return;
        samples[index] = sample;
        claimed[index] = 1;
    };
    for (std::size_t unit = 0; unit < scene.cards.units.size(); ++unit) {
        const auto id = scene.cards.units[unit].unit_id;
        if (id == 0 || scene.cards.units[unit].marker)
            continue;
        std::size_t feet = instances.size();
        float front = 1.0e30f;
        bool any = false;
        for (const auto& part : scene.cards.units) {
            if (part.marker || part.unit_id != id)
                continue;
            if (part.instance >= instances.size())
                continue;
            const auto& instance = instances[part.instance];
            if (feet == instances.size() || instance.origin[1] < instances[feet].origin[1])
                feet = part.instance;
            SunCaster box{};
            const bool posed = sun_shadow_instance_box(scene.cards, instance, box);
            if (posed)
                front = std::min(front, sun_shadow_front(view, box));
            else
                front = std::min(
                    front,
                    sun_shadow_map_depth(
                        view, instance.origin[0], instance.origin[1], instance.origin[2]
                    )
                );
            any = true;
        }
        if (!any || feet >= instances.size())
            continue;
        SunReceiverSample sample{};
        sample.x = instances[feet].origin[0];
        sample.y = instances[feet].origin[1];
        sample.z = instances[feet].origin[2];
        sample.depth = std::max(0.0f, front);
        for (const auto& part : scene.cards.units) {
            if (!part.marker && part.unit_id == id)
                claim(part.instance, sample);
        }
    }
    for (std::size_t index = 0; index < instances.size(); ++index) {
        if (claimed[index] != 0)
            continue;
        const auto& instance = instances[index];
        SunCaster box{};
        const bool posed = sun_shadow_instance_box(scene.cards, instance, box);
        SunReceiverSample sample{};
        sample.x = instance.origin[0];
        sample.y = instance.origin[1];
        sample.z = instance.origin[2];
        const float front =
            posed ? sun_shadow_front(view, box)
                  : sun_shadow_map_depth(
                        view, instance.origin[0], instance.origin[1], instance.origin[2]
                    );
        sample.depth = std::max(0.0f, front);
        samples[index] = sample;
    }
    publish_sun_samples(samples);
}

/// One place low on a run of flat pictures, and the depth of the point
/// nearest the sun, written where the fragment reads them. Terrain sizes
/// 0 and -1 do not use those channels for colour. The depth keeps the
/// picture from shadowing itself.
template <typename Vertex>
void note_flat_feet(std::vector<Vertex>& vertices, std::size_t ground, const SunShadowView& view) {
    const std::size_t count = vertices.size();
    std::size_t index = std::min(ground, count);
    while (index < count) {
        const float kind = vertices[index].terrain_size;
        const bool flat = kind == 0.0f || kind == -1.0f;
        if (!flat) {
            ++index;
            continue;
        }
        std::size_t end = index + 1;
        const float anchor_x = vertices[index].x;
        const float anchor_z = vertices[index].z;
        float feet_y = vertices[index].height;
        float feet_x = anchor_x;
        float feet_z = anchor_z;
        float front = sun_shadow_map_depth(view, anchor_x, feet_y, anchor_z);
        // One card's corners stay with its first. A later card starts again.
        constexpr float reach = 96.0f;
        while (end < count && vertices[end].terrain_size == kind) {
            const auto& next = vertices[end];
            if (std::fabs(next.x - anchor_x) > reach || std::fabs(next.z - anchor_z) > reach)
                break;
            if (next.height < feet_y) {
                feet_y = next.height;
                feet_x = next.x;
                feet_z = next.z;
            }
            front = std::min(front, sun_shadow_map_depth(view, next.x, next.height, next.z));
            ++end;
        }
        for (std::size_t at = index; at < end; ++at) {
            vertices[at].terrain_x = feet_x;
            vertices[at].terrain_y = feet_z;
            vertices[at].terrain_grey = feet_y;
            const float depth = std::max(0.0f, front);
            vertices[at].terrain_known = std::min(depth, 1.0f);
        }
        index = end;
    }
}

} // namespace detail

/// Fits `field` and prepares a built scene for the card's shadow map.
///
/// Ground vertices are not changed: the card compares them per fragment.
/// Feature vertices, terrain size -6 and -7, are left for that same pass.
/// A flat picture, terrain size 0 or -1, takes one place low on its run.
/// Each model instance takes one sample, shared by every part of its unit.
/// While the view is published, drop_published_casts clears the cast quads,
/// so a unit does not also draw its original shadow. `enabled` false leaves
/// the scene byte for byte.
///
/// @param scene the frame just built
/// @param field that frame's crop, heights and volumes
/// @param light the map's sun
/// @param enabled true when this frame draws shadows
/// @return the view lay_sun_shadows published
template <typename Scene>
SunShadowLaid lay_sun_shadows(
    Scene& scene, const SunShadowField& field, const materials::MapLight& light, bool enabled
) {
    SunShadowLaid laid = lay_sun_shadows(field, light, enabled);
    if (!laid.draw)
        return laid;
    detail::note_flat_feet(scene.vertices, scene.terrain_vertex_count, laid.view);
    detail::note_flat_feet(scene.translucent_vertices, 0, laid.view);
    detail::assign_sun_samples(scene, laid.view);
    drop_published_casts(scene.cards);
    return laid;
}

} // namespace oa::present::gpu_world
