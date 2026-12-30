// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Appends the shared effect draws, and works out a beam's four corners.
#include "oa/present/effects_shared/effects.hpp"

#include "oa/base/game_math.hpp"

#include <cmath>
#include <cstdint>

namespace oa::present::effects {

namespace {

scene::Rgb colour_of(const EffectItem& item, const EffectTables& tables) {
    if (tables.palette == nullptr)
        return item.color;
    const auto at = static_cast<std::size_t>(item.palette_index) * 4U;
    return {tables.palette[at], tables.palette[at + 1], tables.palette[at + 2]};
}

void append_pixel(scene::Frame& frame, const EffectItem& item, const EffectTables& tables) {
    const scene::Rgb color = colour_of(item, tables);
    frame.spatial_particles.push_back({item.world, color, item.emissive, tables.marked});
    frame.squares.push_back({item.left, item.top, item.right, item.bottom, color, tables.marked});
    frame.draws.push_back(
        {scene::DrawKind::pixel_square, static_cast<uint32_t>(frame.squares.size() - 1)}
    );
}

void append_picture(scene::Frame& frame, const EffectItem& item, const EffectTables& tables) {
    if (item.picture == nullptr && item.packed == nullptr)
        return;
    const EffectStyle* style = nullptr;
    if (item.style != no_effect_style && item.style < tables.styles.size())
        style = &tables.styles[item.style];
    scene::SpriteDraw sprite;
    sprite.frame = item.picture;
    sprite.packed = item.packed;
    sprite.use = item.use;
    sprite.place = item.place;
    if (item.in_world)
        sprite.world_position = item.world;
    sprite.terrain_decal = item.terrain_decal;
    sprite.opacity = item.opacity;
    sprite.surface_effect = item.surface_effect;
    sprite.explosion = item.explosion;
    sprite.ends_with_map = item.ends_with_map;
    sprite.key = item.key;
    sprite.name = item.name;
    if (style != nullptr) {
        sprite.effect_scale = style->scale;
        sprite.effect_opacity = style->opacity;
        sprite.soft_effect = style->soft;
    }
    frame.sprites.push_back(sprite);
    const auto kind = item.kind == EffectKind::flash ? scene::DrawKind::lit_sprite
                      : item.half                    ? scene::DrawKind::blended_sprite
                                                     : scene::DrawKind::sprite;
    frame.draws.push_back({kind, static_cast<uint32_t>(frame.sprites.size() - 1)});
}

} // namespace

void dispatch_effects(
    scene::Frame& frame, std::span<const EffectItem> items, const EffectTables& tables
) {
    for (const EffectItem& item : items) {
        if (item.kind == EffectKind::pixel)
            append_pixel(frame, item, tables);
        else if (item.kind == EffectKind::sprite || item.kind == EffectKind::flash)
            append_picture(frame, item, tables);
    }
}

std::array<BeamCorner, 4>
beam_corners(scene::FramePoint from, scene::FramePoint to, int32_t height) {
    const int32_t dx = to.x - from.x;
    const int32_t dy = to.y - from.y;
    const auto angle = static_cast<int16_t>(oa::base::game_math::direction(dy, dx));
    const auto across = static_cast<uint32_t>(dx);
    const auto along = static_cast<uint32_t>(dy);
    const auto square = static_cast<int32_t>(along * along + across * across);
    const auto length = oa::base::game_math::truncate_low32(std::sqrt(static_cast<double>(square)));
    const int32_t half = height / 2;
    const auto corner = [&](int32_t distance, int32_t side, float u, float v) {
        oa::base::game_math::rotate_xz(angle, &distance, &side);
        return BeamCorner{
            static_cast<float>(distance + from.x), static_cast<float>(side + from.y), u, v
        };
    };
    // Wound from the start's negative half-height, the picture's v running
    // from 1 there to 0 at the positive half-height, u from 0 at the start
    // to 1 at the end.
    return {
        corner(0, -half, 0.F, 1.F),
        corner(length, -half, 1.F, 1.F),
        corner(length, half, 1.F, 0.F),
        corner(0, half, 0.F, 0.F)
    };
}

} // namespace oa::present::effects
