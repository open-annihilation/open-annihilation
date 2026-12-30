// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/layers.hpp"
#include "oa/base/game_math.hpp"

#include <algorithm>

namespace oa::kingdoms::present::model {

/// Redraw budget and detail thresholds shared by the units in a frame.
struct ModelRefresh {
    uint32_t updates{};
    /// Follows the measured rate by one for each model drawn.
    int32_t rate{15};
    /// Pictures a second, from the time between the last two.
    double measured_rate{};
    /// The automatic range repeats across successive groups of unit slots.
    static constexpr int32_t detail_start = 5;
    static constexpr int32_t detail_end = 15;
    static constexpr uint32_t detail_steps = detail_end - detail_start;
    int32_t detail_limit{detail_end};
    bool reduce_shadows{true};
};

/// Camera and visual preferences for one posed object.
struct ModelOverlay {
    ModelLayers layers;
    core::PicturePoint at{};
    int32_t view_y{};
    uint32_t special{};
    oa_ref32 build_palette{};
    uint32_t tick{};
    int32_t body_detail{}, shadow_detail{}, redraw_percent{};
    bool shadows{}, filter{}, scale_all{}, alternate_blend{}, filtered{}, animated{true};
};

namespace overlay {

/// Converts an opacity to the low byte of the truncated product.
inline uint8_t alpha(double value) noexcept {
    return static_cast<uint8_t>(base::game_math::truncate_low32(value));
}

/// Chooses which objects are allowed to redraw without a forced refresh.
template <class Painter>
bool redraw(ModelRefresh& budget, int32_t percent, Painter& painter) {
    if (percent < 101)
        return painter.random() * 100 <= static_cast<int32_t>(uint32_t(percent) * 32767u);
    const auto target = base::game_math::truncate_low32(budget.measured_rate);
    budget.rate += (budget.rate < target) - (budget.rate > target);
    if (budget.rate > 40)
        return true;
    const auto probability =
        static_cast<float>(double(budget.rate) / 40.0 + 5.0 / (double(budget.rate) + 1.0));
    return double(painter.random()) * (1.0f / 32767.0f) <= probability;
}

/// Measures the picture rate from the time since the previous picture.
/// @param[in,out] budget receives the rate
/// @param last seconds at the previous picture; zero means there was none
/// @param now seconds at this picture
inline void measure(ModelRefresh& budget, double last, double now) noexcept {
    constexpr double shortest = 0.0001;
    const double spent = now - last;
    budget.measured_rate = last == 0.0 ? 0.0 : 1.0 / (spent < shortest ? shortest : spent);
}

/// Selects the detail range in automatic mode.
inline bool full_detail(const ModelRefresh& budget, const KingdomsUnit& unit) {
    const auto step = static_cast<int32_t>(unit.slot_index % ModelRefresh::detail_steps);
    return step + ModelRefresh::detail_start < budget.detail_limit;
}

/// Refreshes a shadow if needed and places it on the higher of land and water.
template <class Painter>
bool shadow(
    Painter& painter,
    const ModelOverlay& scene,
    const ModelRefresh& budget,
    bool update,
    oa_ref32 device
) {
    const auto& layers = scene.layers;
    auto& object = layers.object;
    auto& surface = object.shadow;
    const auto& unit = layers.unit;
    if (!scene.shadows || object.no_shadow || (layers.traits & OA_KINGDOMS_TRAIT_NO_SHADOW))
        return false;
    const auto ground = std::max<int32_t>(layers.sea, painter.height(unit));
    const core::PicturePoint at{scene.at.x + 5, (unit.pos_z >> 16) - scene.view_y - (ground >> 1)};
    const bool detailed = (unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) != 0;
    if (!detailed) {
        if (layers.traits & OA_KINGDOMS_TRAIT_FLOATER)
            return false;
        if (object.alternate_shadow.sequence) {
            painter.alternate(at);
            return false;
        }
    } else if (!unit.type_index && (unit.pos_y >> 16) < layers.sea)
        return false;
    const bool refresh =
        (!object.draw_count && update) || !surface.picture || object.refresh_layers;
    if (refresh) {
        if (scene.shadow_detail == 0) {
            const auto scale =
                budget.reduce_shadows && scene.filter && painter.query(device, 4) ? 2 : 1;
            surface.detail_divisor = static_cast<uint8_t>(
                full_detail(budget, unit) || !budget.reduce_shadows ? scale : 2 * scale
            );
        } else if (scene.shadow_detail >= 1 && scene.shadow_detail <= 3)
            surface.detail_divisor = static_cast<uint8_t>(1u << (scene.shadow_detail - 1));
        painter.shadow();
    }
    if (!detailed)
        painter.state(device, 5);
    painter.state(device, 8);
    if (!detailed || unit.build_remaining < 0.5f) {
        uint8_t opacity = 0;
        if (detailed) {
            painter.state(device, unit.build_remaining == 0 ? 5 : 6);
            opacity = unit.build_remaining == 0 ? 255 : alpha((0.5 - unit.build_remaining) * 255.0);
        }
        if (surface.picture)
            painter.quad(surface, at, opacity);
    }
    return refresh;
}

/// Selects the resolution shared by the body, moving parts and construction effect.
inline bool detail(const ModelOverlay& scene, const ModelRefresh& budget) {
    auto& object = scene.layers.object;
    int32_t choice = scene.body_detail;
    if (!choice)
        choice =
            full_detail(budget, scene.layers.unit) || (!(scene.special & 32u) && !scene.scale_all)
                ? 1
                : 2;
    if (choice < 1 || choice > 3)
        return false;
    const auto divisor = static_cast<uint8_t>(1u << (choice - 1));
    const auto previous = (!scene.body_detail && choice == 1)
                              ? object.first_surface.detail_divisor
                              : object.second_surface.detail_divisor;
    if (previous == divisor)
        return false;
    object.first_surface.detail_divisor = object.second_surface.detail_divisor =
        object.build_shimmer.detail_divisor = divisor;
    return true;
}

/// Checks conditions that invalidate the first layer even when animation is throttled.
inline bool invalid(const ModelLayers& layers, bool resized, bool shadow_changed) {
    auto& object = layers.object;
    const auto& first = object.first_surface;
    if (!first.picture || !first.refresh_countdown || !object.second_surface.refresh_countdown ||
        resized)
        return true;
    if (object.refresh_layers) {
        object.refresh_layers = 0;
        return true;
    }
    if ((layers.unit.build_remaining != 0 && !object.build_shimmer.picture) ||
        object.silhouette != first.silhouette)
        return true;
    if ((layers.unit.pos_y >> 16) < layers.sea)
        return water_line(layers) != first.water_tint;
    return (layers.traits & OA_KINGDOMS_TRAIT_DIGGER) ? first.water_tint != 125 : shadow_changed;
}

/// Measures both sets together, then paints only the layers due for a refresh.
template <class Painter>
bool refresh_body(
    Painter& painter,
    const ModelOverlay& scene,
    const ModelRefresh& budget,
    bool update,
    bool shadow_changed
) {
    auto& object = scene.layers.object;
    auto& first = object.first_surface;
    auto& second = object.second_surface;
    const bool resized = detail(scene, budget);
    const bool rebuild = invalid(scene.layers, resized, shadow_changed);
    const bool moving = (second.right > second.left && !second.picture) || update || resized;
    const bool animated = scene.layers.unit.build_remaining == 0 && scene.animated;
    if (!moving && !rebuild) {
        if (!object.draw_count) {
            object.draw_count = UINT32_MAX;
            first.refresh_countdown = 15;
        }
        if (animated)
            second.refresh_countdown = 15;
        return false;
    }
    painter.bounds(first.detail_divisor);
    const bool paint = rebuild || !object.draw_count;
    if (paint)
        painter.layer(true, first.detail_divisor);
    if (animated)
        painter.layer(false, second.detail_divisor);
    return paint;
}

/// Whether the body shows half and half with what is under it.
[[nodiscard]] inline bool mixes_half(const ModelOverlay& scene) noexcept {
    return scene.layers.object.preview || (scene.layers.unit.activity & 4) ||
           scene.alternate_blend || (scene.special & 1);
}

/// Submits the cached layers and any construction shimmer in display order.
template <class Painter>
void body(Painter& painter, const ModelOverlay& scene, oa_ref32 device) {
    auto& object = scene.layers.object;
    const auto& unit = scene.layers.unit;
    painter.state(device, mixes_half(scene) ? 5 : object.use_opacity ? 6 : 4);
    painter.state(device, scene.filtered ? 7 : 8);
    const uint8_t opacity = object.use_opacity ? alpha(double(object.opacity) * 255) : 255;
    if (unit.build_remaining < 0.5f && object.first_surface.picture)
        painter.quad(object.first_surface, scene.at, opacity);
    if (object.second_surface.picture)
        painter.quad(object.second_surface, scene.at, opacity);
    if (unit.build_remaining != 0) {
        painter.shimmer(object.build_shimmer, scene.tick);
        painter.bind(object.build_shimmer, scene.build_palette, false);
        const auto fraction =
            unit.build_remaining < 0.5f ? double(unit.build_remaining) : 1.0 - unit.build_remaining;
        painter.state(device, 6);
        if (object.build_shimmer.picture)
            painter.quad(object.build_shimmer, scene.at, alpha(510.0 * fraction));
    }
}
} // namespace overlay

/// Draws a single model, including the shadow, carried units and attached pictures.
/// @param painter access to the current match, ordered drawing and cache operations
/// @param scene projected unit, side colours and visual settings
/// @param[in,out] budget frame-wide redraw count and automatic detail controls
template <class Painter>
void ui_hud_draw_overlay_scene(Painter& painter, const ModelOverlay& scene, ModelRefresh& budget) {
    const auto device = painter.acquire();
    const bool update = overlay::redraw(budget, scene.redraw_percent, painter);
    auto& object = scene.layers.object;
    for (auto* layer : {&object.shadow, &object.first_surface, &object.second_surface}) {
        if (layer->refresh_countdown != -1)
            layer->refresh_countdown = static_cast<int32_t>(uint32_t(layer->refresh_countdown) - 1);
    }
    const bool caster = overlay::shadow(painter, scene, budget, update, device);
    const auto carried = [&](bool building) {
        if (scene.layers.unit.chain)
            painter.carried(scene.layers.unit.chain, building);
    };
    carried(false);
    if (object.build_emitter)
        painter.energy(object.build_emitter, false);
    if (object.background.sequence)
        painter.animation(object.background, scene.at);
    const bool changed = overlay::refresh_body(painter, scene, budget, update, caster);
    overlay::body(painter, scene, device);
    if (object.build_emitter)
        painter.energy(object.build_emitter, true);
    painter.state(device, 5);
    for (auto link : {object.damage_flame_emitter, object.smoke_emitter})
        if (link)
            painter.emitter(link);
    painter.state(device, 4);
    if (object.spray_emitter)
        painter.emitter(object.spray_emitter);
    if (object.foreground.sequence)
        painter.animation(object.foreground, scene.at);
    carried(true);
    if (changed || caster)
        ++budget.updates;
    painter.leave();
}

} // namespace oa::kingdoms::present::model
