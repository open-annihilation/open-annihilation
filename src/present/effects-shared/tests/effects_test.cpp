// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A pixel item takes its colour from the palette it is handed and keeps the
// square its caller clipped, and a sprite takes its scale and opacity from the
// style row the item names. A picture left as it is copies where its world
// place says; one a game mixes keeps its mix, its colours and its lie.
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
    item.ends_with_map = true;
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
    OA_CHECK(sprite.surface_effect && sprite.explosion && sprite.ends_with_map);
    OA_CHECK(sprite.key == 11);
    OA_CHECK(sprite.world_position.has_value() && sprite.world_position->z == 3);
    // Nothing else was asked for, so the picture is copied, standing, in the
    // colours a picture takes when no use is named.
    OA_CHECK(!sprite.packed && !sprite.opacity && !sprite.terrain_decal);
    OA_CHECK(sprite.use == oa::present::PictureUse::feature);
}

void test_a_mixed_picture_keeps_its_mix_and_its_colours() {
    oa::formats::gaf::RenderedFrame indexed;
    oa::present::scene::PackedPicture colours;
    // A half mixed picture that lies flat with no place in the world, as a
    // puff of smoke; a fading one of a file of colours, standing, as a flame.
    EffectItem puff;
    puff.kind = EffectKind::sprite;
    puff.place = {21, 34};
    puff.picture = &indexed;
    puff.key = 0x1122334455667788U;
    puff.use = oa::present::PictureUse::effect;
    puff.half = true;
    puff.terrain_decal = true;
    puff.in_world = false;
    puff.world = {5, 6, 7};
    EffectItem flame;
    flame.kind = EffectKind::sprite;
    flame.place = {-3, 9};
    flame.packed = &colours;
    flame.use = oa::present::PictureUse::effect;
    flame.opacity = uint8_t{0x60};
    flame.world = {0x10000, 0x20000, 0x30000};
    Frame frame;
    const EffectItem items[]{puff, flame};
    dispatch_effects(frame, items, {});
    OA_CHECK(frame.draws.size() == 2 && frame.sprites.size() == 2);
    if (frame.draws.size() != 2 || frame.sprites.size() != 2)
        return;
    OA_CHECK(frame.draws[0].kind == DrawKind::blended_sprite && frame.draws[0].index == 0);
    OA_CHECK(frame.draws[1].kind == DrawKind::sprite && frame.draws[1].index == 1);
    const auto& low = frame.sprites[0];
    OA_CHECK(low.frame == &indexed && !low.packed);
    OA_CHECK(low.place.x == 21 && low.place.y == 34);
    OA_CHECK(low.key == 0x1122334455667788U);
    OA_CHECK(low.use == oa::present::PictureUse::effect);
    OA_CHECK(low.terrain_decal && !low.opacity && !low.world_position);
    const auto& high = frame.sprites[1];
    OA_CHECK(!high.frame && high.packed == &colours);
    OA_CHECK(high.place.x == -3 && high.place.y == 9);
    OA_CHECK(high.opacity == uint8_t{0x60} && !high.terrain_decal);
    OA_CHECK(high.world_position && high.world_position->y == 0x20000);
    OA_CHECK(frame.spatial_particles.empty() && frame.squares.empty());
}

void test_a_flash_is_lit_and_a_missing_picture_appends_nothing() {
    oa::formats::gaf::RenderedFrame picture;
    EffectItem flash;
    flash.kind = EffectKind::flash;
    flash.picture = &picture;
    // A flash that is also to be mixed is still a flash.
    flash.half = true;
    EffectItem missing;
    missing.kind = EffectKind::sprite;
    missing.half = true;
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
    test_a_mixed_picture_keeps_its_mix_and_its_colours();
    test_a_flash_is_lit_and_a_missing_picture_appends_nothing();
    return oa::test::check_exit_status();
}
