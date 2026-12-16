// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/mesh.hpp"
#include "oa/kingdoms/present/model/object_pictures.hpp"

namespace oa::kingdoms::present::model {

/// The current unit and its selected settings, shared by both layers and the shadow.
struct ModelLayers {
    KingdomsModelObject& object;
    const KingdomsUnit& unit;
    uint32_t traits{};
    oa_ref32 palette{};
    uint8_t sea{};
    bool lighting{};
    bool paint{true}, upload{true};

    /// Both the picture and the posed mesh use the same lighting switch.
    [[nodiscard]] bool lit() const noexcept {
        return lighting &&
               ((unit.flags & OA_KINGDOMS_UNIT_STRUCTURE) || object.is_stone || object.is_frozen);
    }
};

/// Returns the body depth where water reaches this unit.
[[nodiscard]] inline int32_t water_line(const ModelLayers& layers) noexcept {
    const auto bias = (layers.traits & OA_KINGDOMS_TRAIT_DIGGER) ? 125 : 50;
    return bias + layers.sea - (layers.unit.pos_y >> 16);
}

/// Reads the measured rectangle in model coordinates.
[[nodiscard]] inline core::PictureRect layer_rect(const KingdomsModelLayer& layer) noexcept {
    return {layer.left, layer.top, layer.right, layer.bottom};
}

/// Uploads a finished layer while holding its drawing device. Only single-scale
/// cached images can be packed. The shadow always reaches the device.
template <class Painter>
void upload_model_layer(
    Painter& painter, KingdomsModelLayer& layer, oa_ref32 palette, bool try_pack, bool upload
) {
    const auto device = painter.acquire();
    const bool packed = try_pack && !painter.query(device, 4) && painter.pack(layer);
    if (upload)
        painter.bind(layer, palette, packed);
    painter.leave();
}

/// Measures and paints the caster layer. Only its first set of bounds is needed.
template <class Painter>
void render_build_model_shadow(Painter& painter, const ModelLayers& layers) {
    auto& layer = layers.object.shadow;
    core::PictureRect first{}, second{};
    painter.measure(first, second, layer.detail_divisor, true);
    painter.size(layer, first);
    painter.project(layer);
    upload_model_layer(painter, layer, layers.palette, layer.detail_divisor < 2, true);
}

/// Builds the cached body or the moving parts of a unit. A cache allocation can
/// evict the other layer, so its slot must be checked again before copying depth.
/// @param painter match picture owner and drawing operations
/// @param layers pose and display settings
/// @param cached true for the first layer
/// @param detail resolution divisor for this draw
template <class Painter>
void ui_hud_draw_overlay_layer(
    Painter& painter, const ModelLayers& layers, bool cached, int32_t detail
) {
    auto& object = layers.object;
    auto& layer = cached ? object.first_surface : object.second_surface;
    const auto rect = layer_rect(layer);
    if (rect.x2 <= rect.x1 && rect.y2 <= rect.y1)
        return;
    painter.size(layer, rect);
    const auto& unit = layers.unit;
    if (unit.build_remaining != 0) {
        painter.size(object.build_shimmer, rect);
        if (!layer.picture)
            painter.size(layer, rect);
    }
    if (!cached) {
        if (!object.first_surface.picture) {
            ui_hud_draw_overlay_layer(painter, layers, true, detail);
            if (!object.second_surface.picture)
                painter.size(layer, rect);
        }
        if (object.first_surface.picture)
            painter.copy_depth();
    }
    if (layers.paint)
        painter.mesh(layer, unit.seat_byte, layers.lit(), cached);
    if (unit.build_remaining != 0)
        painter.copy_shimmer();
    if (object.silhouette) {
        layer.silhouette = 1;
        painter.mask(layer, 255);
    } else if ((unit.pos_y >> 16) < layers.sea) {
        layer.water_tint = water_line(layers);
        painter.tint(layer, static_cast<uint8_t>(layer.water_tint));
    } else if (layers.traits & OA_KINGDOMS_TRAIT_DIGGER) {
        layer.water_tint = 125;
        painter.erase(layer, 125);
    }
    upload_model_layer(painter, layer, layers.palette, detail < 2 && cached, layers.upload);
}

} // namespace oa::kingdoms::present::model
