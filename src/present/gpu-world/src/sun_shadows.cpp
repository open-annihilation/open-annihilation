// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/gpu_world/sun_shadows.hpp"

#include <cmath>
#include <cstring>

namespace oa::present::gpu_world {
namespace {

struct Store {
    SunShadowView view{};
    std::vector<SunReceiverSample> samples{};
};

Store& store() noexcept {
    static Store held;
    return held;
}

float length(float x, float y, float z) noexcept {
    return std::sqrt(x * x + y * y + z * z);
}

/// Light travels from the sun toward the ground. A sun that is not above
/// the ground returns false.
bool light_direction(const materials::MapLight& light, float out[3]) noexcept {
    constexpr uint8_t horizon = 128;
    if (!light.enabled || light.sun_y <= horizon)
        return false;
    const float x = -(static_cast<float>(light.sun_x) - static_cast<float>(horizon));
    const float y = -(static_cast<float>(light.sun_y) - static_cast<float>(horizon));
    const float z = -(static_cast<float>(light.sun_z) - static_cast<float>(horizon));
    const float span = length(x, y, z);
    if (!(span > 0.0f))
        return false;
    out[0] = x / span;
    out[1] = y / span;
    out[2] = z / span;
    return true;
}

void basis(const float light[3], float right[3], float up[3]) noexcept {
    // world up crossed with the light. Straight down has no unique right.
    right[0] = light[2];
    right[1] = 0.0f;
    right[2] = -light[0];
    if (length(right[0], right[1], right[2]) < 1.0e-4f) {
        right[0] = 1.0f;
        right[1] = 0.0f;
        right[2] = 0.0f;
    } else {
        const float span = length(right[0], right[1], right[2]);
        right[0] /= span;
        right[1] /= span;
        right[2] /= span;
    }
    up[0] = light[1] * right[2] - light[2] * right[1];
    up[1] = light[2] * right[0] - light[0] * right[2];
    up[2] = light[0] * right[1] - light[1] * right[0];
    const float span = length(up[0], up[1], up[2]);
    if (span > 0.0f) {
        up[0] /= span;
        up[1] /= span;
        up[2] /= span;
    }
}

float along(const float axis[3], float x, float y, float z) noexcept {
    return axis[0] * x + axis[1] * y + axis[2] * z;
}

void include_point(
    const float right[3],
    const float up[3],
    const float light[3],
    float x,
    float y,
    float z,
    float& min_u,
    float& max_u,
    float& min_v,
    float& max_v,
    float& min_d,
    float& max_d
) noexcept {
    const float u = along(right, x, y, z);
    const float v = along(up, x, y, z);
    const float depth = along(light, x, y, z);
    min_u = std::min(min_u, u);
    max_u = std::max(max_u, u);
    min_v = std::min(min_v, v);
    max_v = std::max(max_v, v);
    min_d = std::min(min_d, depth);
    max_d = std::max(max_d, depth);
}

/// The eight corners of a volume, in world pixels.
template <typename Visit>
void each_corner(const SunCaster& box, Visit&& visit) noexcept {
    const float xs[2] = {static_cast<float>(box.x0), static_cast<float>(box.x1)};
    const float ys[2] = {static_cast<float>(box.y0), static_cast<float>(box.y1)};
    const float zs[2] = {static_cast<float>(box.z0), static_cast<float>(box.z1)};
    for (const float x : xs) {
        for (const float y : ys) {
            for (const float z : zs)
                visit(x, y, z);
        }
    }
}

void include_box(
    const float right[3],
    const float up[3],
    const float light[3],
    const SunCaster& box,
    float& min_u,
    float& max_u,
    float& min_v,
    float& max_v,
    float& min_d,
    float& max_d
) noexcept {
    each_corner(box, [&](float x, float y, float z) {
        include_point(right, up, light, x, y, z, min_u, max_u, min_v, max_v, min_d, max_d);
    });
}

/// A volume widens the sun's view only when it stands in the picture or its
/// shadow, cast along the light onto the ground, lands in the picture. A
/// caster elsewhere would stretch the same 2048 texels across the whole map.
bool reaches_picture(
    const float light[3],
    const SunCaster& box,
    float left,
    float top,
    float right,
    float bottom,
    float ground
) noexcept {
    if (static_cast<float>(box.x1) > left && static_cast<float>(box.x0) < right &&
        static_cast<float>(box.z1) > top && static_cast<float>(box.z0) < bottom)
        return true;
    // A sun on the horizon throws an unbounded shadow. Keep the volume.
    if (!(light[1] < -1.0e-3f))
        return true;
    float min_x = 1.0e30f;
    float max_x = -1.0e30f;
    float min_z = 1.0e30f;
    float max_z = -1.0e30f;
    each_corner(box, [&](float x, float y, float z) {
        const float travel = (ground - y) / light[1];
        const float hit_x = travel > 0.0f ? x + travel * light[0] : x;
        const float hit_z = travel > 0.0f ? z + travel * light[2] : z;
        min_x = std::min(min_x, hit_x);
        max_x = std::max(max_x, hit_x);
        min_z = std::min(min_z, hit_z);
        max_z = std::max(max_z, hit_z);
    });
    return max_x > left && min_x < right && max_z > top && min_z < bottom;
}

int32_t height_at(const SunShadowField& field, int32_t x, int32_t z) noexcept {
    if (field.cell < 1 || field.heights.empty() || field.height_columns < 1 ||
        field.height_rows < 1)
        return 0;
    const int32_t column = (x - field.height_origin_x) / field.cell;
    const int32_t row = (z - field.height_origin_z) / field.cell;
    if (column < 0 || row < 0 || column >= field.height_columns || row >= field.height_rows)
        return 0;
    const std::size_t at =
        static_cast<std::size_t>(row) * static_cast<std::size_t>(field.height_columns) +
        static_cast<std::size_t>(column);
    if (at >= field.heights.size())
        return 0;
    return static_cast<int32_t>(field.heights[at]);
}

} // namespace

float brightness_in_sun_shadow(float brightness, uint8_t mask, bool enabled) noexcept {
    if (!enabled)
        return brightness;
    if (mask == 255)
        return brightness;
    const float share = static_cast<float>(sun_shadow_dark_share + static_cast<int>(mask) / 2);
    return brightness * share / 255.0f;
}

float sun_shadow_map_depth(const SunShadowView& view, float x, float y, float z) noexcept {
    const float depth = view.light[0] * x + view.light[1] * y + view.light[2] * z;
    return (depth - view.near_depth) / view.depth_span;
}

void sun_shadow_camera_rows(const SunShadowView& view, float* rows) noexcept {
    if (rows == nullptr)
        return;
    std::memset(rows, 0, sizeof(float) * 16);
    if (!view.draw || !(view.texel > 0.0f) || !(view.depth_span > 0.0f) || view.resolution < 16)
        return;
    const float inverse = 1.0f / view.texel;
    rows[0] = view.right[0] * inverse;
    rows[1] = view.right[1] * inverse;
    rows[2] = view.right[2] * inverse;
    rows[3] = -view.origin_u * inverse;
    rows[4] = view.up[0] * inverse;
    rows[5] = view.up[1] * inverse;
    rows[6] = view.up[2] * inverse;
    rows[7] = -view.origin_v * inverse;
    // (65536 - dot(row, point)) / (2 * 65536) equals the view's depth.
    constexpr float depth_limit = 65536.0f;
    const float scale = (2.0f * depth_limit) / view.depth_span;
    rows[8] = -view.light[0] * scale;
    rows[9] = -view.light[1] * scale;
    rows[10] = -view.light[2] * scale;
    rows[11] = (2.0f * depth_limit) * (0.5f + view.near_depth / view.depth_span);
    rows[12] = static_cast<float>(view.resolution);
    rows[13] = static_cast<float>(view.resolution);
    rows[14] = 0.0f;
    rows[15] = view.bias;
}

SunShadowView fit_sun_shadow_view(const SunShadowFit& fit) noexcept {
    SunShadowView view{};
    if (fit.resolution < 16 || fit.right <= fit.left || fit.bottom <= fit.top)
        return view;
    if (!light_direction(fit.light, view.light))
        return view;
    basis(view.light, view.right, view.up);
    float min_u = 1.0e30f;
    float max_u = -1.0e30f;
    float min_v = 1.0e30f;
    float max_v = -1.0e30f;
    float min_d = 1.0e30f;
    float max_d = -1.0e30f;
    const float high = static_cast<float>(std::max(fit.low, fit.high));
    const float lows[2] = {static_cast<float>(fit.low), high};
    const float xs[2] = {static_cast<float>(fit.left), static_cast<float>(fit.right)};
    const float zs[2] = {static_cast<float>(fit.top), static_cast<float>(fit.bottom)};
    for (const float x : xs) {
        for (const float z : zs) {
            for (const float y : lows)
                include_point(
                    view.right,
                    view.up,
                    view.light,
                    x,
                    y,
                    z,
                    min_u,
                    max_u,
                    min_v,
                    max_v,
                    min_d,
                    max_d
                );
        }
    }
    for (const SunCaster& box : fit.casters) {
        if (!reaches_picture(
                view.light, box, xs[0], zs[0], xs[1], zs[1], static_cast<float>(fit.low)
            ))
            continue;
        include_box(view.right, view.up, view.light, box, min_u, max_u, min_v, max_v, min_d, max_d);
    }
    const float span = std::max(std::max(max_u - min_u, max_v - min_v), 1.0f);
    const float needed = span / static_cast<float>(fit.resolution);
    const float power = std::ceil(std::log2(std::max(needed, 1.0e-6f)));
    view.texel = std::exp2(power);
    const float centre_u = std::floor(((min_u + max_u) * 0.5f) / view.texel + 0.5f) * view.texel;
    const float centre_v = std::floor(((min_v + max_v) * 0.5f) / view.texel + 0.5f) * view.texel;
    const float half = view.texel * static_cast<float>(fit.resolution) * 0.5f;
    view.origin_u = centre_u - half;
    view.origin_v = centre_v - half;
    view.near_depth = min_d - view.texel;
    const float far_depth = max_d + view.texel;
    view.depth_span = std::max(far_depth - view.near_depth, view.texel);
    view.bias = std::max(2.0f / view.depth_span, 1.0e-4f);
    view.resolution = fit.resolution;
    view.draw = true;
    return view;
}

void release_sun_shadow_card() noexcept {
    Store& held = store();
    held.view = {};
    held.samples.clear();
    held.samples.shrink_to_fit();
}

SunShadowView sun_shadow_view() noexcept {
    return store().view;
}

std::span<const SunReceiverSample> sun_shadow_samples() noexcept {
    return store().samples;
}

std::size_t sun_shadow_card_bytes() noexcept {
    const SunShadowView& view = store().view;
    if (!view.draw || view.resolution < 16)
        return 0;
    const auto edge = static_cast<std::size_t>(view.resolution);
    return edge * edge * 4u;
}

namespace detail {

void publish_sun_samples(std::span<const SunReceiverSample> samples) {
    store().samples.assign(samples.begin(), samples.end());
}

} // namespace detail

SunShadowLaid
lay_sun_shadows(const SunShadowField& field, const materials::MapLight& light, bool enabled) {
    release_sun_shadow_card();
    SunShadowLaid laid;
    if (!enabled)
        return laid;
    int32_t low = 0;
    int32_t high = 96;
    if (field.cell >= 1 && field.height_columns > 0 && field.height_rows > 0 &&
        !field.heights.empty()) {
        low = 255;
        high = 0;
        const int32_t x0 = std::max(field.left, field.height_origin_x);
        const int32_t z0 = std::max(field.top, field.height_origin_z);
        const int32_t x1 =
            std::min(field.right, field.height_origin_x + field.height_columns * field.cell);
        const int32_t z1 =
            std::min(field.bottom, field.height_origin_z + field.height_rows * field.cell);
        bool any = false;
        for (int32_t z = z0; z < z1; z += field.cell) {
            for (int32_t x = x0; x < x1; x += field.cell) {
                const int32_t height = height_at(field, x, z);
                low = std::min(low, height);
                high = std::max(high, height);
                any = true;
            }
        }
        if (!any) {
            low = 0;
            high = 96;
        }
    }
    for (const SunCaster& box : field.casters) {
        low = std::min(low, box.y0);
        high = std::max(high, box.y1);
    }
    SunShadowFit fit;
    fit.left = field.left;
    fit.top = field.top;
    fit.right = field.right;
    fit.bottom = field.bottom;
    fit.low = low;
    fit.high = high;
    fit.light = light;
    fit.resolution = field.resolution >= 16
                         ? field.resolution
                         : (field.light_machine ? sun_shadow_map_edge_light : sun_shadow_map_edge);
    fit.casters = field.casters;
    laid.view = fit_sun_shadow_view(fit);
    laid.draw = laid.view.draw;
    if (!laid.draw)
        return laid;
    laid.casters.assign(field.casters.begin(), field.casters.end());
    laid.columns = laid.view.resolution;
    laid.rows = laid.view.resolution;
    laid.mask_bytes =
        static_cast<std::size_t>(laid.columns) * static_cast<std::size_t>(laid.rows) * 4u;
    store().view = laid.view;
    return laid;
}

} // namespace oa::present::gpu_world
