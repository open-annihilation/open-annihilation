// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A pixel item takes its colour from the palette it is handed and keeps the
// square its caller clipped, and a sprite takes its scale and opacity from the
// style row the item names.
#include "oa/present/effects_shared/effects.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>

namespace {

using oa::present::effects::EffectItem;
using oa::present::effects::EffectKind;
using oa::present::effects::EffectStyle;
using oa::present::effects::EffectTables;
using oa::present::effects::dispatch_effects;
using oa::present::scene::DrawKind;
using oa::present::scene::Frame;

void test_pixel_uses_the_palette_and_its_square() {
    // The bytes the test hands in: index 3, four bytes, the colour the first three.
    constexpr uint8_t palette[]{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x14, 0x28, 0x3c, 0};
    EffectItem item;
    item.kind = EffectKind::pixel;
    item.left = 5;
    item.top = 6;
    item.right = 8;
    item.bottom = 9;
    item.palette_index = 3;
    item.world = {9, 8, 7};
    item.emissive = true;
    EffectTables tables;
    tables.palette = palette;
    tables.marked = true;
    Frame frame;
    dispatch_effects(frame, std::span<const EffectItem>(&item, 1), tables);
    OA_CHECK(frame.draws.size() == 1);
    OA_CHECK(frame.draws[0].kind == DrawKind::pixel_square);
    OA_CHECK(frame.squares.size() == 1);
    OA_CHECK(frame.spatial_particles.size() == 1);
    const auto& square = frame.squares[0];
    OA_CHECK(square.left == 5 && square.top == 6 && square.right == 8 && square.bottom == 9);
    OA_CHECK(square.color[0] == 0x14 && square.color[1] == 0x28 && square.color[2] == 0x3c);
    OA_CHECK(square.marked);
    OA_CHECK(frame.spatial_particles[0].color == square.color);
    OA_CHECK(frame.spatial_particles[0].emissive);
    OA_CHECK(frame.spatial_particles[0].marked);
    OA_CHECK(frame.spatial_particles[0].position.x == 9);
    OA_CHECK(frame.sprites.empty());
}

void test_sprite_takes_the_style() {
    oa::formats::gaf::RenderedFrame picture;
    picture.width = 2;
    picture.height = 2;
    EffectStyle style;
    style.scale = 0.6F;
    style.opacity = 0.35F;
    style.soft = true;
    EffectItem item;
    item.kind = EffectKind::sprite;
    item.place = {4, 5};
    item.picture = &picture;
    item.key = 11;
    item.style = 0;
    item.surface_effect = true;
    item.explosion = true;
    item.world = {1, 2, 3};
    EffectTables tables;
    tables.styles = std::span<const EffectStyle>(&style, 1);
    Frame frame;
    dispatch_effects(frame, std::span<const EffectItem>(&item, 1), tables);
    OA_CHECK(frame.draws.size() == 1);
    OA_CHECK(frame.draws[0].kind == DrawKind::sprite);
    OA_CHECK(frame.sprites.size() == 1);
    OA_CHECK(frame.spatial_particles.empty());
    const auto& sprite = frame.sprites[0];
    OA_CHECK(sprite.frame == &picture);
    OA_CHECK(sprite.place.x == 4 && sprite.place.y == 5);
    OA_CHECK(sprite.effect_scale == 0.6F);
    OA_CHECK(sprite.effect_opacity == 0.35F);
    OA_CHECK(sprite.soft_effect);
    OA_CHECK(sprite.surface_effect && sprite.explosion);
    OA_CHECK(sprite.key == 11);
    OA_CHECK(sprite.world_position.has_value() && sprite.world_position->z == 3);
}

void test_a_flash_is_lit_and_a_missing_picture_appends_nothing() {
    oa::formats::gaf::RenderedFrame picture;
    EffectItem flash;
    flash.kind = EffectKind::flash;
    flash.picture = &picture;
    EffectItem missing;
    missing.kind = EffectKind::sprite;
    Frame frame;
    const EffectItem items[]{flash, missing};
    dispatch_effects(frame, items, {});
    OA_CHECK(frame.draws.size() == 1);
    OA_CHECK(frame.draws[0].kind == DrawKind::lit_sprite);
    OA_CHECK(frame.sprites.size() == 1);
    OA_CHECK(frame.sprites[0].effect_opacity == 1.F);
}

} // namespace

int main() {
    test_pixel_uses_the_palette_and_its_square();
    test_sprite_takes_the_style();
    test_a_flash_is_lit_and_a_missing_picture_appends_nothing();
    return oa::test::check_exit_status();
}
