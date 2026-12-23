// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A texel under a map's sun, for each extra picture a surface can carry.
// The expected bytes are the lighting sums, written out as literals.

#include "oa/formats/graphics_pack.hpp"
#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/materials/lighting.hpp"

#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

namespace {

namespace materials = oa::present::materials;

void expect_colour(materials::Colour colour, int red, int green, int blue, int alpha) {
    OA_CHECK(colour.red == red);
    OA_CHECK(colour.green == green);
    OA_CHECK(colour.blue == blue);
    OA_CHECK(colour.alpha == alpha);
}

materials::MapLight side_sun() {
    materials::MapLight light;
    light.enabled = true;
    light.sun_x = 255;
    light.sun_y = 128;
    light.sun_z = 128;
    light.roughness_factor = 255;
    return light;
}

materials::MapLight up_sun() {
    materials::MapLight light = side_sun();
    light.sun_x = 128;
    light.sun_y = 255;
    light.sun_z = 128;
    return light;
}

materials::Picture one_texel(const uint8_t* rgba) {
    materials::Picture picture;
    picture.width = 1;
    picture.height = 1;
    picture.pixels = std::span<const uint8_t>(rgba, 4);
    return picture;
}

materials::Colour shade(
    materials::Colour base, const materials::SurfaceMaps& maps, const materials::MapLight& light
) {
    return materials::shade_surface(base, maps, 0, 0, 1, 1, light);
}

/// The sun off leaves the texel, and a side sun with no picture darkens it.
void check_the_sun_off_and_a_side_sun() {
    materials::clear_draw_light();
    const materials::SurfaceMaps none;
    const materials::Colour dim{10, 20, 30, 255};
    expect_colour(shade(dim, none, materials::MapLight{}), 10, 20, 30, 255);
    expect_colour(shade(materials::Colour{255, 0, 0, 255}, none, side_sun()), 40, 0, 0, 255);
    expect_colour(shade(dim, none, side_sun()), 1, 3, 4, 255);
    expect_colour(shade(materials::Colour{10, 20, 30, 200}, none, side_sun()), 1, 3, 4, 200);
    const uint8_t glow[4] = {0, 200, 0, 255};
    materials::SurfaceMaps emissive;
    emissive.emissive = one_texel(glow);
    materials::MapLight glowing = side_sun();
    glowing.emissive_strength = 16;
    expect_colour(shade(materials::Colour{0, 0, 0, 0}, emissive, glowing), 0, 0, 0, 0);
}

/// Each extra picture changes the side-lit texel to its stored colour.
void check_each_picture() {
    const materials::SurfaceMaps none;
    const uint8_t facing_bytes[4] = {255, 128, 128, 255};
    const uint8_t smooth_bytes[4] = {0, 0, 0, 255};
    const uint8_t mid_bytes[4] = {128, 0, 0, 255};
    const uint8_t glow[4] = {0, 200, 0, 255};
    const uint8_t mask[4] = {255, 0, 0, 255};
    materials::SurfaceMaps facing;
    facing.normal = one_texel(facing_bytes);
    materials::SurfaceMaps smooth = facing;
    smooth.roughness = one_texel(smooth_bytes);
    materials::SurfaceMaps dull = facing;
    dull.roughness = one_texel(mask);
    materials::SurfaceMaps mid = facing;
    mid.roughness = one_texel(mid_bytes);
    materials::MapLight factor = side_sun();
    materials::SurfaceMaps glow_maps;
    glow_maps.emissive = one_texel(glow);
    materials::MapLight glowing = side_sun();
    glowing.emissive_strength = 16;
    materials::MapLight dark_glow = side_sun();
    materials::SurfaceMaps team_maps = facing;
    team_maps.team_colour = one_texel(mask);
    materials::MapLight team = side_sun();
    team.team.blue = 255;
    materials::MapLight metal = side_sun();
    metal.metallic = 255;

    expect_colour(shade(materials::Colour{255, 0, 0, 255}, facing, side_sun()), 255, 0, 0, 255);
    expect_colour(shade(materials::Colour{10, 20, 30, 255}, facing, side_sun()), 10, 20, 30, 255);
    expect_colour(
        shade(materials::Colour{10, 20, 30, 255}, smooth, side_sun()), 255, 255, 255, 255
    );
    expect_colour(shade(materials::Colour{10, 20, 30, 255}, dull, side_sun()), 10, 20, 30, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, mid, side_sun()), 63, 63, 63, 255);
    factor.roughness_factor = 0;
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, mid, factor), 255, 255, 255, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, glow_maps, glowing), 0, 200, 0, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, glow_maps, dark_glow), 0, 0, 0, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, none, glowing), 0, 0, 0, 255);
    expect_colour(shade(materials::Colour{255, 0, 0, 255}, team_maps, team), 0, 0, 255, 255);
    expect_colour(shade(materials::Colour{255, 0, 0, 255}, facing, team), 255, 0, 0, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, facing, metal), 255, 255, 255, 255);
    expect_colour(shade(materials::Colour{0, 0, 0, 255}, facing, side_sun()), 0, 0, 0, 255);
    expect_colour(shade(materials::Colour{255, 0, 0, 255}, none, up_sun()), 255, 0, 0, 255);
}

/// The second texel of a two-texel mask mixes the team. The first texel does not.
void check_a_wide_mask() {
    const uint8_t mask[8] = {0, 0, 0, 255, 255, 0, 0, 255};
    materials::SurfaceMaps maps;
    maps.team_colour.width = 2;
    maps.team_colour.height = 1;
    maps.team_colour.pixels = std::span<const uint8_t>(mask, 8);
    materials::MapLight light = up_sun();
    light.team.blue = 255;
    const materials::Colour red{255, 0, 0, 255};
    expect_colour(materials::shade_surface(red, maps, 0, 0, 2, 1, light), 255, 0, 0, 255);
    expect_colour(materials::shade_surface(red, maps, 1, 0, 2, 1, light), 0, 0, 255, 255);
}

/// A picture keeps its stride, and a short buffer is left untouched.
void check_a_picture() {
    const uint8_t base[8] = {255, 0, 0, 255, 10, 20, 30, 255};
    uint8_t out[8] = {};
    materials::SurfaceMaps none;
    OA_CHECK(materials::light_rgba(2, 1, base, none, side_sun(), out));
    OA_CHECK(out[0] == 40 && out[1] == 0 && out[2] == 0 && out[3] == 255);
    OA_CHECK(out[4] == 1 && out[5] == 3 && out[6] == 4 && out[7] == 255);
    uint8_t copy[8] = {9, 9, 9, 9, 9, 9, 9, 9};
    materials::MapLight off;
    OA_CHECK(materials::light_rgba(2, 1, base, none, off, copy));
    OA_CHECK(copy[0] == 255 && copy[4] == 10 && copy[7] == 255);
    uint8_t held[4] = {9, 9, 9, 9};
    OA_CHECK(!materials::light_rgba(1, 1, base, none, side_sun(), std::span<uint8_t>(held, 3)));
    OA_CHECK(held[0] == 9 && held[1] == 9 && held[2] == 9 && held[3] == 9);
    OA_CHECK(!materials::light_rgba(0, 1, base, none, side_sun(), out));
}

/// Two map names keep their own suns. An unknown name has no sun.
void check_a_sun_per_map() {
    materials::Lookup lookup;
    const std::string too_long(materials::max_name_bytes + 1, 'a');
    OA_CHECK(lookup.install_sun("", 255, 128, 128).status == materials::InstallStatus::refused);
    OA_CHECK(
        lookup.install_sun(too_long, 255, 128, 128).status == materials::InstallStatus::refused
    );
    OA_CHECK(
        lookup.install_sun("Dry", 255, 128, 128).status == materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_sun("sea", 128, 255, 128).status == materials::InstallStatus::installed
    );
    OA_CHECK(lookup.sun("").present == false);
    OA_CHECK(lookup.sun("dry").present);
    OA_CHECK(lookup.sun("DRY").x == 255);
    OA_CHECK(lookup.sun("DRY").y == 128);
    OA_CHECK(lookup.sun("SEA").y == 255);
    OA_CHECK(lookup.sun("no-such-map").present == false);
    OA_CHECK(
        lookup.install_sun("maps/dry", 255, 128, 64).status == materials::InstallStatus::installed
    );
    OA_CHECK(lookup.sun("maps\\dry").present);
    OA_CHECK(lookup.sun("maps\\dry").z == 64);
    // A match asks by its map's bare name for the sun a pack stores under the
    // map's file, and a sun under the bare name itself comes first.
    OA_CHECK(
        lookup.install_sun("maps/two words.tnt", 200, 220, 90).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(materials::map_light(&lookup, "Two Words").enabled);
    OA_CHECK(materials::map_light(&lookup, "Two Words").sun_x == 200);
    OA_CHECK(materials::map_light(&lookup, "maps/two words.tnt").sun_z == 90);
    OA_CHECK(!materials::map_light(&lookup, "Two").enabled);
    OA_CHECK(
        lookup.install_sun("two words", 7, 220, 90).status == materials::InstallStatus::installed
    );
    OA_CHECK(materials::map_light(&lookup, "Two Words").sun_x == 7);
    OA_CHECK(
        lookup.install_sun("last", 255, 128, 64).status == materials::InstallStatus::installed
    );
    for (int index = 0; index < 65; ++index) {
        OA_CHECK(
            lookup.install_sun("map-" + std::to_string(index), 255, 128, 128).status ==
            materials::InstallStatus::installed
        );
    }
    OA_CHECK(lookup.sun("map-64").present);
    OA_CHECK(lookup.sun("last").z == 64);
    lookup.clear();
    OA_CHECK(lookup.sun("sea").present == false);
}

/// A texture keeps a copy of the pictures installed for its name.
void check_a_bound_surface() {
    materials::Lookup lookup;
    const uint8_t bytes[4] = {255, 128, 128, 255};
    const uint8_t other[4] = {127, 127, 127, 255};
    const materials::Picture normal = one_texel(bytes);
    const materials::Picture replaced = one_texel(other);
    OA_CHECK(
        lookup.install_surface("", normal, {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(
        lookup.install_surface("Plain", normal, {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    const materials::SurfaceRecord found = lookup.surface("plain");
    OA_CHECK(found.present);
    OA_CHECK(found.normal.width == 1);
    OA_CHECK(found.normal.height == 1);
    OA_CHECK(found.roughness.width == 0);
    OA_CHECK(found.roughness.height == 0);
    OA_CHECK(found.normal.pixels.size() == 4);
    OA_CHECK(found.normal.pixels[0] == 255);
    OA_CHECK(found.normal.pixels.data() != bytes);
    OA_CHECK(lookup.surface("other").present == false);
    OA_CHECK(lookup.surface("").present == false);
    materials::AssetSource low{"low-pack", 1};
    materials::AssetSource high{"high-pack", 2};
    OA_CHECK(
        lookup.install_surface("plain", replaced, {}, {}, {}, 255, 0, 0, low).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_surface("plain", normal, {}, {}, {}, 200, 0, 0, high).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.surface("plain").normal.pixels[0] == 255);
    OA_CHECK(lookup.surface("plain").roughness_factor == 200);
    OA_CHECK(lookup.remove_pack("high-pack"));
    OA_CHECK(lookup.surface("plain").normal.pixels[0] == 127);
    OA_CHECK(lookup.remove_pack("low-pack"));
    OA_CHECK(lookup.surface("plain").normal.pixels[0] == 255);
    OA_CHECK(
        lookup.install_surface("solo", normal, {}, {}, {}, 1, 0, 0, {"solo-pack", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.surface("solo").present);
    OA_CHECK(lookup.remove_pack("solo-pack"));
    OA_CHECK(lookup.surface("solo").present == false);
    lookup.clear();
    OA_CHECK(lookup.surface("plain").present == false);
}

materials::Picture
bytes_picture(uint32_t width, uint32_t height, const uint8_t* rgba, std::size_t bytes) {
    materials::Picture picture;
    picture.width = width;
    picture.height = height;
    picture.pixels = std::span<const uint8_t>(rgba, bytes);
    return picture;
}

/// The sun's factors and the map edges, each pinned to a literal.
void check_the_edges() {
    materials::clear_draw_light();
    materials::bind_card_lookup(nullptr);
    const materials::Colour red{255, 0, 0, 255};
    const materials::Colour black{0, 0, 0, 255};
    const uint8_t stepped[4] = {129, 129, 128, 255};
    const uint8_t unit_bytes[4] = {129, 128, 128, 255};
    const uint8_t back_bytes[4] = {1, 128, 128, 255};
    const uint8_t flat[4] = {128, 128, 128, 255};
    const uint8_t low_normal[4] = {108, 108, 109, 255};
    const uint8_t smooth_bytes[4] = {0, 0, 0, 255};
    const uint8_t mid_bytes[4] = {128, 0, 0, 255};
    const uint8_t facing_bytes[4] = {255, 128, 128, 255};
    const uint8_t glow[4] = {255, 0, 0, 255};
    const uint8_t add_one[4] = {1, 0, 0, 255};
    const uint8_t neg[4] = {127, 127, 127, 255};
    const uint8_t pos[4] = {129, 129, 129, 255};

    materials::SurfaceMaps step;
    step.normal = one_texel(stepped);
    expect_colour(shade(red, step, side_sun()), 255, 0, 0, 255);

    materials::SurfaceMaps unit;
    unit.normal = one_texel(unit_bytes);
    materials::MapLight unit_sun;
    unit_sun.enabled = true;
    unit_sun.sun_x = 129;
    unit_sun.sun_y = 128;
    unit_sun.sun_z = 128;
    expect_colour(shade(red, unit, unit_sun), 255, 0, 0, 255);

    materials::SurfaceMaps back;
    back.normal = one_texel(back_bytes);
    expect_colour(shade(red, back, side_sun()), 40, 0, 0, 255);

    materials::MapLight zero;
    zero.enabled = true;
    zero.sun_x = 128;
    zero.sun_y = 128;
    zero.sun_z = 128;
    expect_colour(shade(red, materials::SurfaceMaps{}, zero), 40, 0, 0, 255);

    materials::SurfaceMaps flat_maps;
    flat_maps.normal = one_texel(flat);
    expect_colour(shade(red, flat_maps, side_sun()), 40, 0, 0, 255);

    // (3, 4) against (5, 0). The lengths are 5; one step shorter is 4, and the
    // red byte is then 241 rather than 169.
    const uint8_t three_four[4] = {131, 132, 128, 255};
    materials::SurfaceMaps right_angle;
    right_angle.normal = one_texel(three_four);
    materials::MapLight five;
    five.enabled = true;
    five.sun_x = 133;
    five.sun_y = 128;
    five.sun_z = 128;
    expect_colour(shade(red, right_angle, five), 169, 0, 0, 255);

    // The dot is one past a full shade, so it clamps. Leaving 256 in place
    // adds one to the highlight of a roughness byte of 1.
    const uint8_t long_normal[4] = {128, 129, 140, 255};
    const uint8_t rough_one[4] = {1, 0, 0, 255};
    materials::SurfaceMaps long_maps;
    long_maps.normal = one_texel(long_normal);
    long_maps.roughness = one_texel(rough_one);
    materials::MapLight long_sun;
    long_sun.enabled = true;
    long_sun.sun_x = 128;
    long_sun.sun_y = 129;
    long_sun.sun_z = 140;
    expect_colour(shade(black, long_maps, long_sun), 253, 253, 253, 255);

    // A normal of +1 on x and a sun at the origin. Shifting the zero of a byte
    // makes that sun face the normal.
    const uint8_t axis_bytes[4] = {129, 128, 128, 255};
    materials::SurfaceMaps axis;
    axis.normal = one_texel(axis_bytes);
    materials::MapLight origin_sun;
    origin_sun.enabled = true;
    origin_sun.sun_x = 128;
    origin_sun.sun_y = 128;
    origin_sun.sun_z = 128;
    expect_colour(shade(red, axis, origin_sun), 40, 0, 0, 255);

    materials::SurfaceMaps low;
    low.normal = one_texel(low_normal);
    low.roughness = one_texel(smooth_bytes);
    materials::MapLight low_sun;
    low_sun.enabled = true;
    low_sun.sun_x = 108;
    low_sun.sun_y = 142;
    low_sun.sun_z = 134;
    expect_colour(shade(black, low, low_sun), 1, 1, 1, 255);

    materials::SurfaceMaps mid;
    mid.roughness = one_texel(mid_bytes);
    expect_colour(shade(red, mid, side_sun()), 40, 0, 0, 255);

    materials::MapLight facing_sun;
    facing_sun.enabled = true;
    facing_sun.sun_x = 255;
    facing_sun.sun_y = 128;
    facing_sun.sun_z = 128;
    materials::SurfaceMaps dull_facing;
    dull_facing.normal = one_texel(facing_bytes);
    dull_facing.roughness = one_texel(mid_bytes);
    expect_colour(shade(black, dull_facing, facing_sun), 63, 63, 63, 255);

    materials::SurfaceMaps facing;
    facing.normal = one_texel(facing_bytes);
    expect_colour(shade(black, facing, facing_sun), 0, 0, 0, 255);

    materials::SurfaceMaps glow_maps;
    glow_maps.emissive = one_texel(glow);
    expect_colour(shade(black, glow_maps, facing_sun), 0, 0, 0, 255);

    materials::MapLight bare;
    bare.enabled = true;
    materials::SurfaceMaps neg_maps;
    neg_maps.normal = one_texel(neg);
    materials::SurfaceMaps pos_maps;
    pos_maps.normal = one_texel(pos);
    expect_colour(shade(red, neg_maps, bare), 40, 0, 0, 255);
    expect_colour(shade(red, pos_maps, bare), 40, 0, 0, 255);

    materials::SurfaceMaps added = facing;
    added.emissive = one_texel(add_one);
    materials::MapLight strong = side_sun();
    strong.emissive_strength = 255;
    expect_colour(shade(red, added, strong), 255, 0, 0, 255);

    materials::SurfaceMaps broken;
    broken.normal.width = 0;
    broken.normal.height = 1;
    broken.normal.pixels = std::span<const uint8_t>(facing_bytes, 4);
    expect_colour(shade(red, broken, side_sun()), 40, 0, 0, 255);
    materials::SurfaceMaps short_map;
    short_map.normal.width = 1;
    short_map.normal.height = 1;
    short_map.normal.pixels = std::span<const uint8_t>(facing_bytes, 3);
    expect_colour(shade(red, short_map, side_sun()), 40, 0, 0, 255);

    const uint8_t two_wide[8] = {128, 255, 128, 255, 255, 128, 128, 255};
    const uint8_t three_wide[12] = {
        128,
        255,
        128,
        255,
        255,
        128,
        128,
        255,
        128,
        255,
        128,
        255,
    };
    materials::SurfaceMaps wide;
    wide.normal = bytes_picture(2, 1, two_wide, 8);
    materials::SurfaceMaps three;
    three.normal = bytes_picture(3, 1, three_wide, 12);
    const uint8_t reds[12] = {255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255};
    uint8_t out[12] = {};
    OA_CHECK(materials::light_rgba(2, 1, std::span<const uint8_t>(reds, 8), wide, side_sun(), out));
    OA_CHECK(out[0] == 40 && out[4] == 255 && out[7] == 255);
    OA_CHECK(materials::light_rgba(3, 1, reds, three, side_sun(), out));
    OA_CHECK(out[0] == 40 && out[4] == 255 && out[8] == 40);
    OA_CHECK(materials::light_rgba(1, 1, reds, wide, side_sun(), out));
    OA_CHECK(out[0] == 40 && out[1] == 0 && out[2] == 0 && out[3] == 255);
    expect_colour(materials::shade_surface(red, wide, 2, 0, 2, 1, side_sun()), 255, 0, 0, 255);

    // Texel (1, 1) of a 2x2 map is the last texel. A column subtracted from
    // the row would read the texel beside it.
    const uint8_t grid[16] = {
        128,
        255,
        128,
        255,
        128,
        255,
        128,
        255,
        128,
        255,
        128,
        255,
        255,
        128,
        128,
        255,
    };
    materials::SurfaceMaps grid_maps;
    grid_maps.normal = bytes_picture(2, 2, grid, 16);
    expect_colour(materials::shade_surface(red, grid_maps, 0, 0, 2, 2, side_sun()), 40, 0, 0, 255);
    expect_colour(materials::shade_surface(red, grid_maps, 1, 1, 2, 2, side_sun()), 255, 0, 0, 255);

    const std::string full(256, 'm');
    materials::Lookup named;
    OA_CHECK(named.install_sun(full, 255, 128, 128).status == materials::InstallStatus::installed);
    OA_CHECK(named.sun(full).x == 255);

    materials::Lookup cards;
    const materials::Picture facing_picture = one_texel(facing_bytes);
    OA_CHECK(
        cards.install_surface("one", facing_picture, {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        cards.install_surface("two", one_texel(neg), {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(cards.surface("one").normal.pixels[0] == 255);
    OA_CHECK(cards.surface("two").normal.pixels[0] == 127);

    materials::clear_draw_light();
    materials::bind_card_lookup(&cards);
    materials::bind_draw_light(side_sun());
    std::vector<uint8_t> storage;
    const auto lit =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 1, "plain", 1, {}, storage);
    OA_CHECK(lit.data() == storage.data());
    OA_CHECK(lit.size() == 4);
    OA_CHECK(lit[0] == 40 && lit[1] == 0 && lit[2] == 0 && lit[3] == 255);
    const auto faced =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 1, "one", 1, {}, storage);
    OA_CHECK(faced[0] == 255 && faced[1] == 0 && faced[2] == 0 && faced[3] == 255);
    OA_CHECK(
        cards.install_surface("one", one_texel(neg), {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::replaced
    );
    OA_CHECK(cards.surface("one").normal.pixels[0] == 127);
    OA_CHECK(cards.surface("two").normal.pixels[0] == 127);
    const auto turned =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 1, "one", 1, {}, storage);
    OA_CHECK(turned[0] == 40 && turned[1] == 0 && turned[2] == 0 && turned[3] == 255);
    const uint8_t row[8] = {255, 0, 0, 255, 10, 20, 30, 255};
    const auto wide_lit =
        materials::lit_card_pixels(std::span<const uint8_t>(row, 8), 2, "plain", 1, {}, storage);
    OA_CHECK(wide_lit[0] == 40 && wide_lit[4] == 1 && wide_lit[5] == 3 && wide_lit[6] == 4);
    materials::clear_draw_light();
    const auto plain =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 1, "plain", 1, {}, storage);
    OA_CHECK(plain.data() == reds);
    materials::bind_draw_light(side_sun());
    const auto missing =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 0, "plain", 1, {}, storage);
    OA_CHECK(missing.data() == reds);
    const auto held =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 3), 1, "plain", 1, {}, storage);
    OA_CHECK(held.data() == reds);

    // The mask mixes the colour the caller passes: a full mask replaces red
    // with the caller's blue, and the side sun leaves blue at 40.
    const uint8_t mask_bytes[4] = {255, 0, 0, 255};
    materials::Colour drawn{};
    drawn.blue = 255;
    materials::Lookup team_cards;
    OA_CHECK(
        team_cards.install_surface("team", {}, {}, {}, one_texel(mask_bytes), 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&team_cards);
    materials::bind_draw_light(side_sun());
    const auto team_lit =
        materials::lit_card_pixels(std::span<const uint8_t>(reds, 4), 1, "team", 1, drawn, storage);
    OA_CHECK(team_lit.size() == 4);
    if (team_lit.size() == 4) {
        OA_CHECK(team_lit[0] == 0);
        OA_CHECK(team_lit[1] == 0);
        OA_CHECK(team_lit[2] == 40);
        OA_CHECK(team_lit[3] == 255);
    }
    // A smooth roughness picture, with the sun's own factor, lifts a dim texel
    // to white. A factor of 0 does the same to a mid roughness. The bound
    // lookup supplies both, so the bake is not the sun's factor alone.
    const uint8_t dim_bytes[4] = {10, 20, 30, 255};
    const uint8_t black_bytes[4] = {0, 0, 0, 255};
    materials::Lookup rough_cards;
    OA_CHECK(
        rough_cards
            .install_surface(
                "smooth", one_texel(facing_bytes), one_texel(smooth_bytes), {}, {}, 255, 0, 0
            )
            .status == materials::InstallStatus::installed
    );
    OA_CHECK(
        rough_cards
            .install_surface("mid", one_texel(facing_bytes), one_texel(mid_bytes), {}, {}, 0, 0, 0)
            .status == materials::InstallStatus::installed
    );
    // A metallic surface turns a black texel white. The bound sun's metallic
    // is 0, so the white comes from the surface.
    OA_CHECK(
        rough_cards.install_surface("metal", one_texel(facing_bytes), {}, {}, {}, 255, 255, 0)
            .status == materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&rough_cards);
    const auto smooth_lit = materials::lit_card_pixels(
        std::span<const uint8_t>(dim_bytes, 4), 1, "smooth", 1, {}, storage
    );
    OA_CHECK(smooth_lit.size() == 4);
    if (smooth_lit.size() == 4) {
        OA_CHECK(smooth_lit[0] == 255);
        OA_CHECK(smooth_lit[1] == 255);
        OA_CHECK(smooth_lit[2] == 255);
        OA_CHECK(smooth_lit[3] == 255);
    }
    const auto mid_lit = materials::lit_card_pixels(
        std::span<const uint8_t>(black_bytes, 4), 1, "mid", 1, {}, storage
    );
    OA_CHECK(mid_lit.size() == 4);
    if (mid_lit.size() == 4) {
        OA_CHECK(mid_lit[0] == 255);
        OA_CHECK(mid_lit[1] == 255);
        OA_CHECK(mid_lit[2] == 255);
        OA_CHECK(mid_lit[3] == 255);
    }
    const auto metal_lit = materials::lit_card_pixels(
        std::span<const uint8_t>(black_bytes, 4), 1, "metal", 1, {}, storage
    );
    OA_CHECK(metal_lit.size() == 4);
    if (metal_lit.size() == 4) {
        OA_CHECK(metal_lit[0] == 255);
        OA_CHECK(metal_lit[1] == 255);
        OA_CHECK(metal_lit[2] == 255);
        OA_CHECK(metal_lit[3] == 255);
    }
    materials::clear_draw_light();
    materials::bind_card_lookup(nullptr);
}

/// A record nothing has filled keeps the bytes a missing sun and a missing surface use.
void check_the_record_defaults() {
    const materials::SurfaceRecord surface;
    OA_CHECK(surface.present == false);
    OA_CHECK(surface.roughness_factor == 255);
    OA_CHECK(surface.metallic == 0);
    OA_CHECK(surface.emissive_strength == 0);
    const materials::SunRecord sun;
    OA_CHECK(sun.present == false);
    OA_CHECK(sun.x == 128);
    OA_CHECK(sun.y == 128);
    OA_CHECK(sun.z == 128);
    const oa::formats::graphics_pack::SunDecl declared;
    OA_CHECK(declared.x == 128);
    OA_CHECK(declared.y == 128);
    OA_CHECK(declared.z == 128);
    const materials::MapLight light;
    OA_CHECK(light.sun_x == 128);
    OA_CHECK(light.sun_y == 128);
    OA_CHECK(light.sun_z == 128);
    OA_CHECK(light.roughness_factor == 255);
    OA_CHECK(light.metallic == 0);
    OA_CHECK(light.emissive_strength == 0);
}

/// Equal priority, the later sun wins, including when the earlier pack is installed again.
/// A pack id of 64 bytes is stored. 65 is refused. Removing that pack drops its sun.
void check_a_later_sun_and_a_long_pack_id() {
    materials::Lookup lookup;
    const materials::AssetSource first{"first", 1};
    const materials::AssetSource second{"second", 1};
    OA_CHECK(
        lookup.install_sun("dry", 1, 0, 0, first).status == materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_sun("dry", 2, 0, 0, second).status == materials::InstallStatus::installed
    );
    OA_CHECK(lookup.sun("dry").x == 2);
    OA_CHECK(
        lookup.install_sun("dry", 9, 0, 128, first).status == materials::InstallStatus::replaced
    );
    OA_CHECK(lookup.sun("dry").x == 9);
    OA_CHECK(lookup.sun("dry").y == 0);
    OA_CHECK(lookup.sun("dry").z == 128);
    // Replacing the earlier pack gives it a new order. A third pack, installed
    // after that, is the latest and wins.
    const materials::AssetSource third{"third", 1};
    OA_CHECK(
        lookup.install_sun("dry", 30, 0, 0, third).status == materials::InstallStatus::installed
    );
    OA_CHECK(lookup.sun("dry").x == 30);

    const std::string id64(64, 'p');
    const std::string id65(65, 'q');
    OA_CHECK(
        lookup.install_sun("edge", 255, 1, 2, materials::AssetSource{id64, 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_sun("edge", 1, 1, 1, materials::AssetSource{id65, 1}).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(lookup.sun("edge").x == 255);
    OA_CHECK(lookup.sun("edge").y == 1);
    OA_CHECK(lookup.sun("edge").z == 2);
    OA_CHECK(
        lookup.install_sun("only", 7, 8, 9, materials::AssetSource{"gone", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.remove_pack("gone"));
    OA_CHECK(lookup.sun("only").present == false);
    OA_CHECK(lookup.sun("dry").x == 30);

    const uint8_t bytes[4] = {1, 0, 0, 255};
    const materials::Picture picture = one_texel(bytes);
    OA_CHECK(
        lookup.install_surface("id", picture, {}, {}, {}, 1, 0, 0, {id64, 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_surface("id", picture, {}, {}, {}, 1, 0, 0, {id65, 1}).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(lookup.surface("id").roughness_factor == 1);
}

/// Equal priority, the later surface wins. Installing the earlier pack again makes it the
/// later one.
void check_a_replaced_surface_wins() {
    const uint8_t bytes[4] = {1, 0, 0, 255};
    const materials::Picture picture = one_texel(bytes);
    materials::Lookup lookup;
    const materials::AssetSource first{"first", 1};
    const materials::AssetSource second{"second", 1};
    OA_CHECK(
        lookup.install_surface("tie", picture, {}, {}, {}, 10, 0, 0, first).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_surface("tie", picture, {}, {}, {}, 20, 0, 0, second).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.surface("tie").roughness_factor == 20);
    OA_CHECK(
        lookup.install_surface("tie", picture, {}, {}, {}, 30, 0, 0, first).status ==
        materials::InstallStatus::replaced
    );
    OA_CHECK(lookup.surface("tie").roughness_factor == 30);
    OA_CHECK(lookup.surface("tie").normal.height == 1);

    const materials::AssetSource high{"high", 2};
    const materials::AssetSource low{"low", 1};
    OA_CHECK(
        lookup.install_surface("rank", picture, {}, {}, {}, 2, 0, 0, high).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_surface("rank", picture, {}, {}, {}, 1, 0, 0, low).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.surface("rank").roughness_factor == 2);
}

/// An empty picture is an absent map. A picture with one edge and no bytes is refused.
void check_an_empty_map_and_a_broken_picture() {
    const uint8_t bytes[4] = {9, 0, 0, 255};
    materials::Lookup lookup;
    OA_CHECK(
        lookup.install_surface("plain", one_texel(bytes), {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.surface("plain").normal.height == 1);
    OA_CHECK(lookup.surface("plain").roughness.width == 0);
    OA_CHECK(lookup.surface("plain").roughness.height == 0);
    materials::Picture broken;
    broken.width = 0;
    broken.height = 1;
    OA_CHECK(
        lookup.install_surface("broken", broken, {}, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(lookup.surface("broken").present == false);
    OA_CHECK(
        lookup.install_surface("rough", one_texel(bytes), broken, {}, {}, 255, 0, 0).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(lookup.surface("rough").present == false);
}

/// Four maps of four bytes are 16 bytes. A cap of 12 refuses them, and a cap of 16 stores each one.
void check_four_maps_share_one_cap() {
    const uint8_t bytes[4] = {1, 2, 3, 255};
    const materials::Picture picture = one_texel(bytes);
    materials::Lookup tight(12);
    OA_CHECK(
        tight.install_surface("wide", picture, picture, picture, picture, 255, 0, 0).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(tight.surface("wide").present == false);
    materials::Lookup room(16);
    OA_CHECK(
        room.install_surface("wide", picture, picture, picture, picture, 255, 0, 0).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(room.surface("wide").normal.pixels.size() == 4);
    OA_CHECK(room.surface("wide").roughness.pixels.size() == 4);
    OA_CHECK(room.surface("wide").emissive.pixels.size() == 4);
    OA_CHECK(room.surface("wide").team_colour.pixels.size() == 4);
}

/// 256 is not a sun direction. The reader refuses the manifest and leaves it.
void check_a_direction_past_255() {
    const std::string text = R"(oagfx: 1
id: example-units
name: Example units
version: "1.0"
author:
  name: The Open Annihilation Authors
licence: Original work.
suns:
  - map: maps/dry
    direction: [256, 0, 128]
)";
    oa::formats::graphics_pack::Manifest manifest;
    manifest.id = "keep";
    std::vector<oa::formats::graphics_pack::Problem> problems;
    const auto* data = reinterpret_cast<const uint8_t*>(text.data());
    const bool read = oa::formats::graphics_pack::read_manifest(
        std::span<const uint8_t>(data, text.size()), manifest, problems
    );
    OA_CHECK(!read);
    OA_CHECK(manifest.id == "keep");
    OA_CHECK(manifest.suns.empty());
}

/// A pack's factors land on the stored surface.
/// 0 stays 0, 0.5 is 128, 0.75 is 191, and 1 and above is 255.
void check_a_pack_factor() {
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-lighting-pack-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    {
        std::ofstream manifest(scratch / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: factors\n"
                    "name: Factors\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "assets:\n"
                    "  - original: panel\n"
                    "    file: panel.rgba\n"
                    "    role: texture\n"
                    "    format: rgba8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "  - original: maps/rough\n"
                    "    file: rough.rgba\n"
                    "    role: texture\n"
                    "    format: rgba8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "  - original: maps/team\n"
                    "    file: team.rgba\n"
                    "    role: texture\n"
                    "    format: rgba8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "  - original: maps/mask\n"
                    "    file: mask.r8\n"
                    "    role: texture\n"
                    "    format: r8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "  - original: panel-mid\n"
                    "    file: mid.rgba\n"
                    "    role: texture\n"
                    "    format: rgba8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "materials:\n"
                    "  - original: panel\n"
                    "    roughness: maps/rough\n"
                    "    roughness-factor: 0.5\n"
                    "    metallic: 0\n"
                    "    emissive-strength: 16\n"
                    "    team-colour: maps/team\n"
                    "    base-colour: [10, 20, 30, 255]\n"
                    "  - original: panel-mid\n"
                    "    roughness: maps/rough\n"
                    "    roughness-factor: 0.75\n"
                    "    metallic: 0\n"
                    "    emissive-strength: 1\n"
                    "  - original: panel-data\n"
                    "    roughness: maps/mask\n"
                    "suns:\n"
                    "  - map: dry\n"
                    "    direction: [255, 0, 128]\n";
        OA_CHECK(static_cast<bool>(manifest));
        std::ofstream panel(scratch / "panel.rgba", std::ios::binary);
        const std::array<char, 4> face{1, 2, 3, static_cast<char>(255)};
        panel.write(face.data(), static_cast<std::streamsize>(face.size()));
        std::ofstream rough(scratch / "rough.rgba", std::ios::binary);
        const std::array<char, 4> sample{static_cast<char>(128), 0, 0, static_cast<char>(255)};
        rough.write(sample.data(), static_cast<std::streamsize>(sample.size()));
        std::ofstream mid(scratch / "mid.rgba", std::ios::binary);
        const std::array<char, 4> mid_bytes{4, 5, 6, static_cast<char>(255)};
        mid.write(mid_bytes.data(), static_cast<std::streamsize>(mid_bytes.size()));
        std::ofstream team(scratch / "team.rgba", std::ios::binary);
        const std::array<char, 4> team_bytes{static_cast<char>(255), 0, 0, static_cast<char>(255)};
        team.write(team_bytes.data(), static_cast<std::streamsize>(team_bytes.size()));
        std::ofstream mask(scratch / "mask.r8", std::ios::binary);
        const std::array<char, 1> mask_byte{static_cast<char>(255)};
        mask.write(mask_byte.data(), static_cast<std::streamsize>(mask_byte.size()));
        OA_CHECK(static_cast<bool>(panel));
        OA_CHECK(static_cast<bool>(rough));
        OA_CHECK(static_cast<bool>(mid));
        OA_CHECK(static_cast<bool>(team));
        OA_CHECK(static_cast<bool>(mask));
    }
    std::string error;
    const std::unique_ptr<materials::Lookup> loaded =
        materials::lookup_from_installed_folder(scratch, true, error);
    OA_CHECK(loaded != nullptr);
    if (loaded == nullptr)
        return;
    const materials::SurfaceRecord surface = loaded->surface("panel");
    OA_CHECK(surface.present);
    OA_CHECK(surface.roughness_factor == 128);
    OA_CHECK(surface.metallic == 0);
    OA_CHECK(surface.emissive_strength == 255);
    const materials::SurfaceRecord mid = loaded->surface("panel-mid");
    OA_CHECK(mid.present);
    OA_CHECK(mid.roughness_factor == 191);
    OA_CHECK(mid.emissive_strength == 16);
    const materials::SurfaceRecord data = loaded->surface("panel-data");
    OA_CHECK(data.present);
    OA_CHECK(data.roughness.width == 0);
    OA_CHECK(data.roughness.pixels.empty());
    OA_CHECK(surface.roughness.width == 1);
    OA_CHECK(surface.roughness.pixels.size() == 4);
    OA_CHECK(surface.roughness.pixels[0] == 128);
    OA_CHECK(loaded->sun("DRY").present);
    OA_CHECK(loaded->sun("DRY").x == 255);
    OA_CHECK(loaded->sun("DRY").y == 0);
    OA_CHECK(loaded->sun("DRY").z == 128);
    OA_CHECK(loaded->sun("sea").present == false);
    const std::unique_ptr<materials::Lookup> closed =
        materials::lookup_from_installed_folder(scratch, false, error);
    OA_CHECK(closed == nullptr);
}

/// A surface whose pictures do not fit the lookup is refused, and the refusal
/// names the material. A lookup with room for the texture and the copy stores it.
void check_a_material_over_the_cap() {
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-lighting-cap-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    {
        std::ofstream manifest(scratch / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\n"
                    "id: tight\n"
                    "name: Tight\n"
                    "version: \"1.0\"\n"
                    "author:\n"
                    "  name: The Open Annihilation Authors\n"
                    "licence: Original work.\n"
                    "assets:\n"
                    "  - original: panel\n"
                    "    file: panel.rgba\n"
                    "    role: texture\n"
                    "    format: rgba8\n"
                    "    width: 1\n"
                    "    height: 1\n"
                    "materials:\n"
                    "  - original: panel\n"
                    "    normal: panel\n";
        OA_CHECK(static_cast<bool>(manifest));
        std::ofstream panel(scratch / "panel.rgba", std::ios::binary);
        const std::array<char, 4> face{1, 2, 3, static_cast<char>(255)};
        panel.write(face.data(), static_cast<std::streamsize>(face.size()));
        OA_CHECK(static_cast<bool>(panel));
    }
    std::string error = "stale";
    const std::unique_ptr<materials::Lookup> tight =
        materials::lookup_from_installed_folder(scratch, true, error, 4);
    OA_CHECK(tight == nullptr);
    OA_CHECK(error == "the pack's material was not installed");
    const std::unique_ptr<materials::Lookup> room =
        materials::lookup_from_installed_folder(scratch, true, error, 8);
    OA_CHECK(room != nullptr);
    if (room == nullptr)
        return;
    OA_CHECK(room->surface("panel").present);
    OA_CHECK(room->surface("panel").normal.width == 1);
}

} // namespace

int main() {
    check_the_sun_off_and_a_side_sun();
    check_each_picture();
    check_a_wide_mask();
    check_a_picture();
    check_a_sun_per_map();
    check_a_bound_surface();
    check_the_record_defaults();
    check_a_later_sun_and_a_long_pack_id();
    check_a_replaced_surface_wins();
    check_an_empty_map_and_a_broken_picture();
    check_four_maps_share_one_cap();
    check_the_edges();
    check_a_direction_past_255();
    check_a_pack_factor();
    check_a_material_over_the_cap();
    return oa::test::check_exit_status();
}
