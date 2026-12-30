// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A pack's declared material parameters and its whole-picture effects, as
// stored bytes. The literals are the integer sums, not a call to the same
// function that produces them.

#include "oa/present/materials/installed_pack.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/materials/picture_effects.hpp"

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

void expect_bytes(std::span<const uint8_t> got, std::span<const uint8_t> want) {
    OA_CHECK(got.size() == want.size());
    if (got.size() != want.size())
        return;
    for (std::size_t index = 0; index < want.size(); ++index)
        OA_CHECK(got[index] == want[index]);
}

materials::Picture texel(std::span<const uint8_t> bytes) {
    materials::Picture picture;
    picture.width = 1;
    picture.height = 1;
    picture.pixels = bytes;
    return picture;
}

std::vector<uint8_t> draw(
    const materials::DeclaredSurface& declared,
    std::span<const uint8_t> pixels,
    uint32_t width,
    uint32_t height,
    materials::Colour team = {},
    const materials::MapLight* light = nullptr,
    std::span<const uint8_t> palette = {},
    materials::PixelFormat source = materials::PixelFormat::rgba8
) {
    materials::Lookup lookup;
    OA_CHECK(
        lookup.install_declared("face", declared).status == materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&lookup);
    if (light == nullptr)
        materials::clear_draw_light();
    else
        materials::bind_draw_light(*light);
    std::vector<uint8_t> storage;
    const std::span<const uint8_t> out =
        materials::lit_card_pixels(pixels, width, "face", height, team, storage, palette, source);
    std::vector<uint8_t> copied(out.begin(), out.end());
    materials::bind_card_lookup(nullptr);
    materials::clear_draw_light();
    return copied;
}

void check_parameters() {
    const std::array<uint8_t, 4> source{200, 100, 50, 255};
    materials::DeclaredSurface tint;
    // 100 * 128 / 255 is 50, so the green channel is multiplied as well as red.
    tint.base_colour = materials::Colour{128, 128, 0, 255};
    expect_bytes(draw(tint, source, 1, 1), std::array<uint8_t, 4>{100, 50, 0, 255});

    const std::array<uint8_t, 8> row{10, 0, 0, 255, 20, 0, 0, 255};
    materials::DeclaredSurface tiled;
    tiled.tiling_256 = 512;
    expect_bytes(draw(tiled, row, 2, 1), std::array<uint8_t, 8>{10, 0, 0, 255, 10, 0, 0, 255});
    // 255 of 256 still lands on the first texel. One more in the divisor
    // lands on the second.
    materials::DeclaredSurface almost;
    almost.tiling_256 = 255;
    expect_bytes(draw(almost, row, 2, 1), std::array<uint8_t, 8>{10, 0, 0, 255, 10, 0, 0, 255});

    const std::array<uint8_t, 4> caller{1, 2, 3, 255};
    const std::array<uint8_t, 4> base_bytes{9, 8, 7, 255};
    materials::DeclaredSurface based;
    based.base = texel(base_bytes);
    expect_bytes(draw(based, caller, 1, 1), base_bytes);

    // Blend is recorded. The picture is not composited over a stand-in colour.
    const std::array<uint8_t, 4> cut{255, 0, 0, 100};
    materials::DeclaredSurface cutout;
    cutout.blend = materials::Blend::cutout;
    expect_bytes(draw(cutout, cut, 1, 1), cut);

    const std::array<uint8_t, 4> red{255, 0, 0, 255};
    const std::array<uint8_t, 4> normal_bytes{0, 0, 128, 255};
    materials::DeclaredSurface sides;
    sides.two_sided = true;
    sides.normal = texel(normal_bytes);
    materials::MapLight sun;
    sun.enabled = true;
    sun.sun_x = 255;
    sun.sun_y = 128;
    sun.sun_z = 128;
    expect_bytes(draw(sides, red, 1, 1, {}, &sun), std::array<uint8_t, 4>{191, 0, 0, 255});
    // Both sides, and the sun off, leave the picture as it was.
    expect_bytes(draw(sides, red, 1, 1), red);

    // The material format is recorded. It does not reinterpret an rgba8 texel.
    const std::array<uint8_t, 4> wide{10, 20, 30, 40};
    materials::DeclaredSurface narrow;
    narrow.format = materials::PixelFormat::r8;
    expect_bytes(draw(narrow, wide, 1, 1), wide);

    // Frames are recorded. The picture is not stretched into frame 0.
    const std::array<uint8_t, 16> frames_in{1, 0, 0, 255, 2, 0, 0, 255, 3, 0, 0, 255, 4, 0, 0, 255};
    materials::DeclaredSurface animated;
    animated.frames = 2;
    expect_bytes(draw(animated, frames_in, 4, 1), frames_in);

    // A palette8 file. Index 12 is inside 10..14, so it is the team colour.
    // Index 9 is the palette entry 1, 2, 3. Index 15 is 4, 5, 6.
    std::array<uint8_t, 16 * 4> palette{};
    palette[9 * 4] = 1;
    palette[9 * 4 + 1] = 2;
    palette[9 * 4 + 2] = 3;
    palette[15 * 4] = 4;
    palette[15 * 4 + 1] = 5;
    palette[15 * 4 + 2] = 6;
    materials::DeclaredSurface team;
    team.team_first = 10;
    team.team_count = 5;
    const materials::Colour team_colour{7, 8, 9, 255};
    const auto indexed = [&](uint8_t index) {
        return draw(
            team,
            std::array<uint8_t, 1>{index},
            1,
            1,
            team_colour,
            nullptr,
            palette,
            materials::PixelFormat::palette8
        );
    };
    expect_bytes(indexed(12), std::array<uint8_t, 4>{7, 8, 9, 255});
    expect_bytes(indexed(9), std::array<uint8_t, 4>{1, 2, 3, 255});
    expect_bytes(indexed(15), std::array<uint8_t, 4>{4, 5, 6, 255});

    // No team range. Three palette bytes are the whole entry, and the index
    // is still a colour. A shorter compare would call the entry missing.
    materials::DeclaredSurface plain_index;
    const std::array<uint8_t, 3> entry{1, 2, 3};
    expect_bytes(
        draw(
            plain_index,
            std::array<uint8_t, 1>{0},
            1,
            1,
            {},
            nullptr,
            entry,
            materials::PixelFormat::palette8
        ),
        std::array<uint8_t, 4>{1, 2, 3, 255}
    );

    // A map role is recorded. The bytes are not squared.
    const std::array<uint8_t, 4> data_in{200, 150, 100, 255};
    materials::DeclaredSurface data;
    data.base_role = materials::MapRole::data;
    expect_bytes(draw(data, data_in, 1, 1), data_in);

    // Alpha is multiplied with the colour. 128 of 200 is 100.
    const std::array<uint8_t, 4> ink{10, 20, 30, 200};
    materials::DeclaredSurface faded;
    faded.base_colour = materials::Colour{255, 255, 255, 128};
    expect_bytes(draw(faded, ink, 1, 1), std::array<uint8_t, 4>{10, 20, 30, 100});

    // The sun and the normal both have Y and Z, so each term of the dot is read.
    // 127 and 127 give a full shade: the red texel stays 255.
    const std::array<uint8_t, 4> lit_red{255, 0, 0, 255};
    const std::array<uint8_t, 4> yz_normal{128, 255, 255, 255};
    materials::DeclaredSurface yz;
    yz.normal = texel(yz_normal);
    materials::MapLight yz_sun;
    yz_sun.enabled = true;
    yz_sun.sun_x = 128;
    yz_sun.sun_y = 255;
    yz_sun.sun_z = 255;
    expect_bytes(draw(yz, lit_red, 1, 1, {}, &yz_sun), lit_red);

    // A smooth map under that full shade adds the highlight on every channel.
    const std::array<uint8_t, 4> head_on{255, 128, 128, 255};
    const std::array<uint8_t, 4> smooth{0, 0, 0, 255};
    const std::array<uint8_t, 4> dim{10, 0, 0, 255};
    materials::MapLight lamp;
    lamp.enabled = true;
    lamp.sun_x = 255;
    lamp.sun_y = 128;
    lamp.sun_z = 128;
    materials::Lookup rough_lit;
    OA_CHECK(
        rough_lit
            .install_surface("lit", texel(head_on), texel(smooth), {}, {}, 255, 0, 0, {"rough", 1})
            .status == materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&rough_lit);
    materials::bind_draw_light(lamp);
    std::vector<uint8_t> storage;
    expect_bytes(
        materials::lit_card_pixels(dim, 1, "lit", 1, {}, storage),
        std::array<uint8_t, 4>{255, 255, 255, 255}
    );
    const std::array<uint8_t, 4> glow{255, 0, 0, 255};
    const std::array<uint8_t, 4> black{0, 0, 0, 255};
    OA_CHECK(
        rough_lit.install_surface("glow", {}, {}, texel(glow), {}, 255, 0, 255, {"glow", 1})
            .status == materials::InstallStatus::installed
    );
    storage.clear();
    expect_bytes(
        materials::lit_card_pixels(black, 1, "glow", 1, {}, storage),
        std::array<uint8_t, 4>{255, 0, 0, 255}
    );
    materials::bind_card_lookup(nullptr);
    materials::clear_draw_light();

    // An rgba picture does not read a team range. A palette picture does,
    // so the range is part of its key and the team colour is not.
    materials::SurfaceRecord ranged;
    ranged.present = true;
    ranged.team_count = 5;
    const materials::FacePlaceKey rgba_key =
        materials::face_place_key(ranged, materials::PixelFormat::rgba8);
    OA_CHECK(!rgba_key.declaration);
    OA_CHECK(!rgba_key.team);
    const materials::FacePlaceKey indexed_key =
        materials::face_place_key(ranged, materials::PixelFormat::palette8);
    OA_CHECK(indexed_key.declaration);
    OA_CHECK(indexed_key.team);
    // A range of one index is still a range: two teams do not share a place.
    materials::SurfaceRecord one_team = ranged;
    one_team.team_count = 1;
    const materials::FacePlaceKey one_key =
        materials::face_place_key(one_team, materials::PixelFormat::palette8);
    OA_CHECK(one_key.declaration);
    OA_CHECK(one_key.team);
    const std::array<uint8_t, 4> untouched{9, 8, 7, 255};
    materials::DeclaredSurface rgba_range;
    rgba_range.team_first = 10;
    rgba_range.team_count = 5;
    expect_bytes(draw(rgba_range, untouched, 1, 1, materials::Colour{1, 2, 3, 255}), untouched);

    // Omitted frames stay 1. A role is stored as declared. A missing name
    // keeps the white base colour.
    materials::DeclaredSurface recorded;
    recorded.roughness_role = materials::MapRole::colour;
    recorded.emissive_role = materials::MapRole::data;
    materials::Lookup stored_decl;
    OA_CHECK(
        stored_decl.install_declared("face", recorded).status == materials::InstallStatus::installed
    );
    const materials::SurfaceRecord kept = stored_decl.surface("face");
    OA_CHECK(kept.frames == 1);
    OA_CHECK(kept.roughness_role == materials::MapRole::colour);
    OA_CHECK(kept.emissive_role == materials::MapRole::data);
    materials::DeclaredSurface framed = recorded;
    framed.frames = 4;
    framed.normal_role = materials::MapRole::colour;
    framed.team_role = materials::MapRole::data;
    OA_CHECK(
        stored_decl.install_declared("framed", framed).status == materials::InstallStatus::installed
    );
    const materials::SurfaceRecord kept_frames = stored_decl.surface("framed");
    OA_CHECK(kept_frames.frames == 4);
    OA_CHECK(kept_frames.normal_role == materials::MapRole::colour);
    OA_CHECK(kept_frames.team_role == materials::MapRole::data);
    const materials::SurfaceRecord absent = stored_decl.surface("missing");
    OA_CHECK(absent.frames == 1);
    OA_CHECK(absent.base_colour.red == 255);
    OA_CHECK(absent.base_colour.green == 255);
    OA_CHECK(absent.base_colour.blue == 255);
    OA_CHECK(absent.base_colour.alpha == 255);
}

void check_effects() {
    auto run = [](std::vector<uint8_t> pixels,
                  uint32_t width,
                  uint32_t height,
                  materials::PictureEffect effect) {
        materials::PictureEffectList list;
        list.present = true;
        list.count = 1;
        list.choices[0].effect = effect;
        list.choices[0].strength = 255;
        materials::apply_picture_effects(pixels, width, height, width * 4, list);
        return pixels;
    };

    const std::vector<uint8_t> grey{100, 100, 100, 255, 100, 100, 100, 255, 100, 100, 100, 255};
    expect_bytes(
        run(grey, 3, 1, materials::PictureEffect::vignette),
        std::vector<uint8_t>{0, 0, 0, 255, 100, 100, 100, 255, 0, 0, 0, 255}
    );
    expect_bytes(
        run(std::vector<uint8_t>{100, 100, 100, 255}, 1, 1, materials::PictureEffect::warm),
        std::vector<uint8_t>{140, 100, 60, 255}
    );
    expect_bytes(
        run(std::vector<uint8_t>{100, 100, 100, 255}, 1, 1, materials::PictureEffect::cool),
        std::vector<uint8_t>{60, 100, 140, 255}
    );
    expect_bytes(
        run(std::vector<uint8_t>{200, 10, 10, 255}, 1, 1, materials::PictureEffect::mono),
        std::vector<uint8_t>{67, 67, 67, 255}
    );
    // 200 * 150 / 256 is 117. One less on the green weight is 116.
    expect_bytes(
        run(std::vector<uint8_t>{0, 200, 0, 255}, 1, 1, materials::PictureEffect::mono),
        std::vector<uint8_t>{117, 117, 117, 255}
    );
    expect_bytes(
        run(std::vector<uint8_t>{0, 0, 0, 255, 100, 0, 0, 255, 0, 0, 0, 255},
            3,
            1,
            materials::PictureEffect::sharpen),
        std::vector<uint8_t>{0, 0, 0, 255, 150, 0, 0, 255, 0, 0, 0, 255}
    );

    std::vector<uint8_t> held{100, 100, 100, 255};
    materials::PictureEffectList idle;
    idle.present = true;
    idle.count = 1;
    idle.choices[0].effect = materials::PictureEffect::warm;
    idle.choices[0].strength = 0;
    materials::apply_picture_effects(held, 1, 1, 4, idle);
    expect_bytes(held, std::vector<uint8_t>{100, 100, 100, 255});

    // Two rows, so a step past the row is read back as the next pixel.
    // Strength 128. Warm shifts 20. Vignette keeps 127 of white. Mono of
    // 200, 10, 10 moves halfway to grey 67: 134, 38, 38.
    auto half = [](std::vector<uint8_t> pixels, materials::PictureEffect effect) {
        materials::PictureEffectList list;
        list.present = true;
        list.count = 1;
        list.choices[0].effect = effect;
        list.choices[0].strength = 128;
        materials::apply_picture_effects(pixels, 2, 2, 8, list);
        return pixels;
    };
    const std::vector<uint8_t> grey_square{
        100,
        100,
        100,
        255,
        100,
        100,
        100,
        255,
        100,
        100,
        100,
        255,
        100,
        100,
        100,
        255,
    };
    const std::vector<uint8_t> warm_square{
        120,
        100,
        80,
        255,
        120,
        100,
        80,
        255,
        120,
        100,
        80,
        255,
        120,
        100,
        80,
        255,
    };
    expect_bytes(half(grey_square, materials::PictureEffect::warm), warm_square);
    const std::vector<uint8_t> white_square{
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
        255,
    };
    const std::vector<uint8_t> vignette_square{
        127,
        127,
        127,
        255,
        127,
        127,
        127,
        255,
        127,
        127,
        127,
        255,
        127,
        127,
        127,
        255,
    };
    expect_bytes(half(white_square, materials::PictureEffect::vignette), vignette_square);
    const std::vector<uint8_t> colour_square{
        200,
        10,
        10,
        255,
        200,
        10,
        10,
        255,
        200,
        10,
        10,
        255,
        200,
        10,
        10,
        255,
    };
    const std::vector<uint8_t> mono_square{
        134,
        38,
        38,
        255,
        134,
        38,
        38,
        255,
        134,
        38,
        38,
        255,
        134,
        38,
        38,
        255,
    };
    expect_bytes(half(colour_square, materials::PictureEffect::mono), mono_square);
}

/// A weapon-coloured pixel takes a bound pack list only when the picture asks.
void a_bound_pack_effect_changes_a_weapon_pixel_when_asked() {
    materials::PictureEffectChoice mono;
    mono.effect = materials::PictureEffect::mono;
    mono.strength = 255;
    materials::Lookup lookup;
    const std::array<materials::PictureEffectChoice, 1> list{mono};
    OA_CHECK(
        lookup.install_picture_effects(list, {"weapon-tint", 1}).status ==
        materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&lookup);
    const std::vector<uint8_t> weapon{200, 10, 10, 255};
    std::vector<uint8_t> held = weapon;
    materials::apply_asked_pack_effects(held, 1, 1, 4, false);
    expect_bytes(held, weapon);
    materials::apply_asked_pack_effects(held, 1, 1, 4, true);
    // Mono at full strength: grey is (200 * 77 + 10 * 150 + 10 * 29) / 256 = 67.
    const std::vector<uint8_t> mono_pixel{67, 67, 67, 255};
    expect_bytes(held, mono_pixel);
    materials::bind_card_lookup(nullptr);
    held = weapon;
    materials::apply_asked_pack_effects(held, 1, 1, 4, true);
    expect_bytes(held, weapon);
}

void check_priority_and_bytes() {
    materials::PictureEffectChoice vignette;
    vignette.effect = materials::PictureEffect::vignette;
    vignette.strength = 255;
    materials::PictureEffectChoice warm;
    warm.effect = materials::PictureEffect::warm;
    warm.strength = 255;
    const std::array<materials::PictureEffectChoice, 1> low_list{vignette};
    const std::array<materials::PictureEffectChoice, 1> high_list{warm};
    materials::Lookup lookup;
    OA_CHECK(
        lookup.install_picture_effects(low_list, {"low", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_picture_effects(high_list, {"high", 2}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.picture_effects().choices[0].effect == materials::PictureEffect::warm);
    OA_CHECK(lookup.remove_pack("high"));
    OA_CHECK(lookup.picture_effects().choices[0].effect == materials::PictureEffect::vignette);

    // A later pack of lower priority does not replace the warmer picture.
    materials::Lookup later_low;
    OA_CHECK(
        later_low.install_picture_effects(high_list, {"warm-pack", 2}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        later_low.install_picture_effects(low_list, {"dark-pack", 1}).status ==
        materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&later_low);
    std::vector<uint8_t> grey_pixel{100, 100, 100, 255};
    materials::apply_bound_picture_effects(grey_pixel, 1, 1, 4);
    expect_bytes(grey_pixel, std::vector<uint8_t>{140, 100, 60, 255});
    materials::bind_card_lookup(nullptr);
    lookup.clear();
    OA_CHECK(!lookup.picture_effects().present);
    OA_CHECK(
        lookup.install_picture_effects({}, {"none", 1}).status == materials::InstallStatus::refused
    );
    std::array<materials::PictureEffectChoice, 6> six{};
    six.fill(warm);
    OA_CHECK(
        lookup.install_picture_effects(six, {"six", 1}).status == materials::InstallStatus::refused
    );
    // Five is the whole list. One more is refused above; five itself is kept.
    std::array<materials::PictureEffectChoice, 5> five{};
    five.fill(warm);
    OA_CHECK(
        lookup.install_picture_effects(five, {"five", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(lookup.picture_effects().count == 5);
    const std::string sixty_four(64, 'p');
    const std::string sixty_five(65, 'q');
    OA_CHECK(
        lookup.install_picture_effects(high_list, {sixty_four, 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        lookup.install_picture_effects(high_list, {sixty_five, 1}).status ==
        materials::InstallStatus::refused
    );

    const std::array<uint8_t, 4> bytes{1, 2, 3, 4};
    materials::DeclaredSurface declared;
    declared.base = texel(bytes);
    materials::Lookup tight(4);
    OA_CHECK(
        tight.install_declared("a", declared, {"pack", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        tight.install_declared("b", declared, {"pack", 1}).status ==
        materials::InstallStatus::refused
    );
    OA_CHECK(tight.remove_pack("pack"));
    OA_CHECK(
        tight.install_declared("b", declared, {"pack", 1}).status ==
        materials::InstallStatus::installed
    );

    // The same pack installed again, with the effects key left out, drops the
    // list stored from the earlier folder.
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-declared-stale-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const char* manifest_head = "oagfx: 1\n"
                                "id: same\n"
                                "name: Same\n"
                                "version: \"1.0\"\n"
                                "author:\n"
                                "  name: The Open Annihilation Authors\n"
                                "licence: Original work.\n"
                                "supportedGames: [kingdoms]\n";
    auto write_folder = [&](const char* leaf, const char* tail) {
        const std::filesystem::path folder = scratch / leaf;
        std::filesystem::create_directories(folder);
        std::ofstream manifest(folder / "oagfx.yaml", std::ios::binary);
        manifest << manifest_head << tail;
    };
    write_folder("early", "effects:\n  - name: warm\n");
    write_folder("late", "");
    std::string error;
    const std::filesystem::path early_only[] = {scratch / "early"};
    const std::unique_ptr<materials::Lookup> kept =
        materials::lookup_from_installed_folders(early_only, true, "kingdoms", error);
    OA_CHECK(kept != nullptr);
    OA_CHECK(error.empty());
    if (kept != nullptr)
        OA_CHECK(kept->picture_effects().present);
    const std::filesystem::path both_folders[] = {scratch / "early", scratch / "late"};
    const std::unique_ptr<materials::Lookup> dropped =
        materials::lookup_from_installed_folders(both_folders, true, "kingdoms", error);
    OA_CHECK(dropped != nullptr);
    OA_CHECK(error.empty());
    if (dropped != nullptr)
        OA_CHECK(!dropped->picture_effects().present);
}

/// Writes one manifest into a scratch folder and loads it.
std::unique_ptr<materials::Lookup>
load_text(const std::filesystem::path& folder, const char* text, std::string& error) {
    std::filesystem::create_directories(folder);
    std::ofstream manifest(folder / "oagfx.yaml", std::ios::binary);
    manifest << text;
    manifest.close();
    return materials::lookup_from_installed_folder(folder, true, error);
}

void check_a_pack_folder() {
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-declared-pack-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    std::string error;
    const std::unique_ptr<materials::Lookup> broken = load_text(
        scratch / "broken",
        "oagfx: 1\n"
        "id: broken\n"
        "name: Broken\n"
        "version: \"1.0\"\n"
        "author:\n"
        "  name: The Open Annihilation Authors\n"
        "licence: Original work.\n"
        "effects:\n"
        "  - name: vignette\n"
        "    speed: 1\n",
        error
    );
    OA_CHECK(broken == nullptr);
    OA_CHECK(error.find("unknown parameter") != std::string::npos);

    error.clear();
    const std::unique_ptr<materials::Lookup> loaded = load_text(
        scratch / "declared",
        "oagfx: 1\n"
        "id: declared\n"
        "name: Declared\n"
        "version: \"1.0\"\n"
        "author:\n"
        "  name: The Open Annihilation Authors\n"
        "licence: Original work.\n"
        "materials:\n"
        "  - original: face\n"
        "    base-colour: [128, 255, 0, 255]\n"
        "effects:\n"
        "  - name: warm\n",
        error
    );
    OA_CHECK(loaded != nullptr);
    OA_CHECK(error.empty());
    if (loaded == nullptr)
        return;
    materials::bind_card_lookup(loaded.get());
    materials::clear_draw_light();
    const std::array<uint8_t, 4> source{200, 100, 50, 255};
    std::vector<uint8_t> storage;
    const std::span<const uint8_t> tinted =
        materials::lit_card_pixels(source, 1, "face", 1, {}, storage);
    expect_bytes(tinted, std::array<uint8_t, 4>{100, 100, 0, 255});

    std::vector<uint8_t> warm{100, 100, 100, 255};
    materials::apply_bound_picture_effects(warm, 1, 1, 4);
    expect_bytes(warm, std::vector<uint8_t>{140, 100, 60, 255});
    OA_CHECK(materials::bound_picture_effects());
    materials::bind_card_lookup(nullptr);
    OA_CHECK(!materials::bound_picture_effects());
}

materials::MapLight sun_on() {
    materials::MapLight sun;
    sun.enabled = true;
    sun.sun_x = 255;
    sun.sun_y = 128;
    sun.sun_z = 128;
    return sun;
}

materials::Picture picture_of(std::span<const uint8_t> bytes, uint32_t width, uint32_t height) {
    materials::Picture picture;
    picture.width = width;
    picture.height = height;
    picture.pixels = bytes;
    return picture;
}

/// The bounds a one-line change of a comparison or a default would move.
void check_bounds() {
    const std::array<uint8_t, 4> white{255, 255, 255, 255};
    materials::DeclaredSurface idle;
    materials::Lookup lookup;
    OA_CHECK(lookup.install_declared("face", idle).status == materials::InstallStatus::installed);
    materials::bind_card_lookup(&lookup);
    materials::clear_draw_light();
    std::vector<uint8_t> storage;
    const std::span<const uint8_t> same =
        materials::lit_card_pixels(white, 1, "face", 1, {}, storage);
    OA_CHECK(same.data() == white.data());
    expect_bytes(same, white);
    const materials::SurfaceRecord missing = lookup.surface("missing");
    OA_CHECK(!missing.present);
    OA_CHECK(missing.team_first == 0);
    materials::bind_card_lookup(nullptr);

    materials::DeclaredSurface red_only;
    red_only.base_colour = materials::Colour{10, 255, 255, 255};
    expect_bytes(draw(red_only, white, 1, 1), std::array<uint8_t, 4>{10, 255, 255, 255});

    materials::DeclaredSurface kept;
    kept.blend = materials::Blend::cutout;
    expect_bytes(
        draw(kept, std::array<uint8_t, 4>{255, 0, 0, 128}, 1, 1),
        std::array<uint8_t, 4>{255, 0, 0, 128}
    );

    materials::DeclaredSurface added;
    added.blend = materials::Blend::additive;
    expect_bytes(
        draw(added, std::array<uint8_t, 4>{0, 200, 0, 255}, 1, 1),
        std::array<uint8_t, 4>{0, 200, 0, 255}
    );

    const std::array<uint8_t, 4> held{200, 100, 50, 255};
    materials::DeclaredSurface tint;
    tint.base_colour = materials::Colour{128, 255, 0, 255};
    expect_bytes(draw(tint, held, 0, 1), held);

    materials::DeclaredSurface still;
    still.frames = 0;
    expect_bytes(draw(still, held, 1, 1), held);

    const std::array<uint8_t, 8> pair{1, 0, 0, 255, 2, 0, 0, 255};
    materials::DeclaredSurface sliced;
    sliced.frames = 4;
    expect_bytes(draw(sliced, pair, 2, 1), pair);

    materials::MapLight sun = sun_on();
    const std::array<uint8_t, 4> red{255, 0, 0, 255};
    const std::array<uint8_t, 4> away{0, 128, 128, 255};
    const std::array<uint8_t, 4> toward{255, 128, 128, 255};
    materials::DeclaredSurface one_side;
    one_side.normal = texel(away);
    expect_bytes(draw(one_side, red, 1, 1, {}, &sun), std::array<uint8_t, 4>{40, 0, 0, 255});

    const std::array<uint8_t, 8> base_row{10, 0, 0, 255, 20, 0, 0, 255};
    materials::DeclaredSurface stretched;
    stretched.base = picture_of(base_row, 2, 1);
    expect_bytes(
        draw(stretched, std::array<uint8_t, 16>{}, 4, 1),
        std::array<uint8_t, 16>{10, 0, 0, 255, 10, 0, 0, 255, 10, 0, 0, 255, 20, 0, 0, 255}
    );

    const std::array<uint8_t, 8> normals{255, 128, 128, 255, 0, 128, 128, 255};
    const std::array<uint8_t, 16> reds{
        255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255
    };
    materials::DeclaredSurface shaded;
    shaded.normal = picture_of(normals, 2, 1);
    expect_bytes(
        draw(shaded, reds, 4, 1, {}, &sun),
        std::array<uint8_t, 16>{255, 0, 0, 255, 255, 0, 0, 255, 255, 0, 0, 255, 40, 0, 0, 255}
    );

    // Tiling 512 repeats the lit normal onto both texels. The second texel
    // faces away when the stored tiling is left at one repeat.
    materials::DeclaredSurface repeated;
    repeated.normal = picture_of(normals, 2, 1);
    repeated.tiling_256 = 512;
    expect_bytes(
        draw(repeated, std::array<uint8_t, 8>{255, 0, 0, 255, 255, 0, 0, 255}, 2, 1, {}, &sun),
        std::array<uint8_t, 8>{255, 0, 0, 255, 255, 0, 0, 255}
    );

    // Indices 10 and 14 are the team. 9 and 15 are the palette's own bytes.
    std::array<uint8_t, 16 * 4> palette{};
    palette[9 * 4] = 1;
    palette[9 * 4 + 1] = 2;
    palette[9 * 4 + 2] = 3;
    palette[15 * 4] = 4;
    palette[15 * 4 + 1] = 5;
    palette[15 * 4 + 2] = 6;
    materials::DeclaredSurface ranged;
    ranged.team_first = 10;
    ranged.team_count = 5;
    const materials::Colour team{7, 8, 9, 255};
    const auto indexed = [&](uint8_t index) {
        return draw(
            ranged,
            std::array<uint8_t, 1>{index},
            1,
            1,
            team,
            nullptr,
            palette,
            materials::PixelFormat::palette8
        );
    };
    expect_bytes(indexed(10), std::array<uint8_t, 4>{7, 8, 9, 255});
    expect_bytes(indexed(14), std::array<uint8_t, 4>{7, 8, 9, 255});
    expect_bytes(indexed(9), std::array<uint8_t, 4>{1, 2, 3, 255});
    expect_bytes(indexed(15), std::array<uint8_t, 4>{4, 5, 6, 255});

    materials::Lookup surfaces;
    OA_CHECK(
        surfaces.install_surface("lit", texel(toward), {}, {}, {}, 255, 255, 0, {"metal", 1})
            .status == materials::InstallStatus::installed
    );
    materials::bind_card_lookup(&surfaces);
    materials::bind_draw_light(sun);
    storage.clear();
    const std::span<const uint8_t> metal =
        materials::lit_card_pixels(std::array<uint8_t, 4>{10, 0, 0, 255}, 1, "lit", 1, {}, storage);
    // Metallic 255 mixes every channel toward white before the full shade.
    expect_bytes(metal, std::array<uint8_t, 4>{255, 255, 255, 255});
    OA_CHECK(
        surfaces
            .install_surface(
                "mask",
                texel(toward),
                {},
                {},
                texel(std::array<uint8_t, 4>{255, 0, 0, 255}),
                255,
                0,
                0,
                {"mask", 1}
            )
            .status == materials::InstallStatus::installed
    );
    materials::bind_draw_light(sun);
    storage.clear();
    const std::span<const uint8_t> masked =
        materials::lit_card_pixels(red, 1, "mask", 1, materials::Colour{0, 0, 255, 255}, storage);
    expect_bytes(masked, std::array<uint8_t, 4>{0, 0, 255, 255});
    materials::bind_card_lookup(nullptr);
    materials::clear_draw_light();

    const std::array<uint8_t, 4> four{1, 2, 3, 4};
    materials::Lookup rough_cap(4);
    materials::DeclaredSurface rough_only;
    rough_only.roughness = texel(four);
    OA_CHECK(
        rough_cap.install_declared("a", rough_only, {"pack", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        rough_cap.install_declared("b", rough_only, {"pack", 1}).status ==
        materials::InstallStatus::refused
    );
    materials::Lookup team_cap(4);
    materials::DeclaredSurface team_only;
    team_only.team_colour = texel(four);
    OA_CHECK(
        team_cap.install_declared("a", team_only, {"pack", 1}).status ==
        materials::InstallStatus::installed
    );
    OA_CHECK(
        team_cap.install_declared("b", team_only, {"pack", 1}).status ==
        materials::InstallStatus::refused
    );

    materials::Picture bad = picture_of(four, 2, 1);
    materials::DeclaredSurface broken;
    broken.normal = bad;
    materials::Lookup strict;
    OA_CHECK(strict.install_declared("n", broken).status == materials::InstallStatus::refused);
    materials::DeclaredSurface rough_bad;
    rough_bad.roughness = bad;
    OA_CHECK(strict.install_declared("r", rough_bad).status == materials::InstallStatus::refused);

    materials::PictureEffectChoice warm;
    warm.effect = materials::PictureEffect::warm;
    warm.strength = 255;
    materials::PictureEffectChoice vignette;
    vignette.effect = materials::PictureEffect::vignette;
    vignette.strength = 255;
    materials::Lookup packs;
    OA_CHECK(
        packs
            .install_picture_effects(
                std::array<materials::PictureEffectChoice, 1>{warm}, {"first", 2}
            )
            .status == materials::InstallStatus::installed
    );
    OA_CHECK(
        packs
            .install_picture_effects(
                std::array<materials::PictureEffectChoice, 1>{vignette}, {"second", 1}
            )
            .status == materials::InstallStatus::installed
    );
    OA_CHECK(packs.remove_pack("first"));
    OA_CHECK(packs.picture_effects().choices[0].effect == materials::PictureEffect::vignette);

    materials::PictureEffectChoice cool;
    cool.effect = materials::PictureEffect::cool;
    cool.strength = 255;
    materials::Lookup replaced;
    OA_CHECK(
        replaced
            .install_picture_effects(
                std::array<materials::PictureEffectChoice, 1>{warm}, {"same", 1}
            )
            .status == materials::InstallStatus::installed
    );
    OA_CHECK(
        replaced
            .install_picture_effects(
                std::array<materials::PictureEffectChoice, 1>{cool}, {"same", 1}
            )
            .status == materials::InstallStatus::replaced
    );
    OA_CHECK(replaced.picture_effects().count == 1);
    OA_CHECK(replaced.picture_effects().choices[0].effect == materials::PictureEffect::cool);

    materials::PictureEffectList warm_list;
    warm_list.present = true;
    warm_list.count = 1;
    warm_list.choices[0] = warm;

    std::vector<uint8_t> bright{255, 0, 0, 255};
    materials::PictureEffectList hot = warm_list;
    materials::apply_picture_effects(bright, 1, 1, 4, hot);
    expect_bytes(bright, std::array<uint8_t, 4>{255, 0, 0, 255});

    std::vector<uint8_t> sheet{255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255};
    materials::PictureEffectList soft;
    soft.present = true;
    soft.count = 1;
    soft.choices[0].effect = materials::PictureEffect::vignette;
    soft.choices[0].strength = 128;
    materials::apply_picture_effects(sheet, 3, 1, 12, soft);
    expect_bytes(
        sheet, std::vector<uint8_t>{127, 127, 127, 255, 255, 255, 255, 255, 127, 127, 127, 255}
    );

    std::vector<uint8_t> odd{0, 5, 80, 255};
    materials::PictureEffectList grey;
    grey.present = true;
    grey.count = 1;
    grey.choices[0].effect = materials::PictureEffect::mono;
    grey.choices[0].strength = 255;
    materials::apply_picture_effects(odd, 1, 1, 4, grey);
    expect_bytes(odd, std::vector<uint8_t>{11, 11, 11, 255});

    std::vector<uint8_t> untouched{100, 100, 100, 255};
    materials::PictureEffectList absent;
    absent.present = false;
    absent.count = 1;
    absent.choices[0] = warm;
    materials::apply_picture_effects(untouched, 1, 1, 4, absent);
    expect_bytes(untouched, std::vector<uint8_t>{100, 100, 100, 255});

    materials::PictureEffectList skipped;
    skipped.present = true;
    skipped.count = 1;
    skipped.choices[0].effect = materials::PictureEffect::warm;
    skipped.choices[0].strength = 0;
    skipped.choices[1] = warm;
    std::vector<uint8_t> quiet{100, 100, 100, 255};
    materials::apply_picture_effects(quiet, 1, 1, 4, skipped);
    expect_bytes(quiet, std::vector<uint8_t>{100, 100, 100, 255});

    std::vector<uint8_t> short_rows(8, 100);
    std::span<uint8_t> one_row(short_rows.data(), 4);
    materials::apply_picture_effects(one_row, 1, 2, 4, warm_list);
    OA_CHECK(short_rows[0] == 100);

    std::vector<uint8_t> column{100, 0, 0, 255, 100, 0, 0, 255, 0, 0, 0, 255};
    materials::PictureEffectList sharp;
    sharp.present = true;
    sharp.count = 1;
    sharp.choices[0].effect = materials::PictureEffect::sharpen;
    sharp.choices[0].strength = 255;
    materials::apply_picture_effects(column, 1, 3, 4, sharp);
    OA_CHECK(column[0] == 100);
    // The middle texel averages the black below it: 100 + (100 - 75) is 125.
    // A neighbour read that stops a row early leaves this texel at 100.
    OA_CHECK(column[4] == 125);

    // A light layer is opaque black. A colour of 1 is still a colour, including
    // one in a later texel.
    const std::array<uint8_t, 4> black_texel{0, 0, 0, 255};
    const std::array<uint8_t, 4> red_texel{1, 0, 0, 255};
    const std::array<uint8_t, 8> later_texel{0, 0, 0, 255, 0, 0, 1, 255};
    OA_CHECK(!materials::rgba_has_colour(black_texel));
    OA_CHECK(materials::rgba_has_colour(red_texel));
    OA_CHECK(materials::rgba_has_colour(later_texel));

    const std::vector<uint8_t> bytes_3{0, 128, 128, 255, 0, 128, 128, 255, 255, 128, 128, 255};
    materials::SurfaceMaps maps;
    maps.normal = picture_of(bytes_3, 3, 1);
    const materials::Colour lit = materials::shade_surface({255, 0, 0, 255}, maps, 1, 0, 2, 1, sun);
    OA_CHECK(lit.red == 255);
    OA_CHECK(lit.green == 0);
    OA_CHECK(lit.blue == 0);
    OA_CHECK(lit.alpha == 255);

    // Tiling 257 on a 2-row normal. Row 0 faces away and row 1 faces the sun,
    // so y = 1 is red 255. A row walk that stops at the first row is red 40.
    const std::vector<uint8_t> rows_2{0, 128, 128, 255, 255, 128, 128, 255};
    materials::SurfaceMaps tall;
    tall.normal = picture_of(rows_2, 1, 2);
    tall.tiling_256 = 257;
    const materials::Colour lower =
        materials::shade_surface({255, 0, 0, 255}, tall, 0, 1, 1, 2, sun);
    OA_CHECK(lower.red == 255);

    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-declared-bounds-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } cleanup{scratch};

    const char* common = "oagfx: 1\n"
                         "id: tiled\n"
                         "name: Tiled\n"
                         "version: \"1.0\"\n"
                         "author:\n"
                         "  name: The Open Annihilation Authors\n"
                         "licence: Original work.\n"
                         "materials:\n"
                         "  - original: face\n"
                         "    two-sided: true\n";
    std::string error;
    const std::unique_ptr<materials::Lookup> once =
        load_text(scratch / "once", (std::string(common) + "    tiling: 1\n").c_str(), error);
    OA_CHECK(once != nullptr);
    if (once != nullptr) {
        std::vector<uint8_t> wide(257 * 4, 1);
        wide[0] = 10;
        wide[255 * 4] = 20;
        wide[256 * 4] = 30;
        materials::bind_card_lookup(once.get());
        materials::clear_draw_light();
        storage.clear();
        const std::span<const uint8_t> row =
            materials::lit_card_pixels(wide, 257, "face", 1, {}, storage);
        OA_CHECK(row.size() == wide.size());
        if (row.size() == wide.size())
            OA_CHECK(row[256 * 4] == 30);
        materials::bind_card_lookup(nullptr);
    }
    error.clear();
    const std::unique_ptr<materials::Lookup> full_tile =
        load_text(scratch / "full", (std::string(common) + "    tiling: 64\n").c_str(), error);
    OA_CHECK(full_tile != nullptr);
    if (full_tile != nullptr) {
        std::vector<uint8_t> row65(65 * 4, 1);
        row65[63 * 4] = 20;
        row65[64 * 4] = 30;
        materials::bind_card_lookup(full_tile.get());
        materials::clear_draw_light();
        storage.clear();
        const std::span<const uint8_t> out =
            materials::lit_card_pixels(row65, 65, "face", 1, {}, storage);
        OA_CHECK(out.size() > 4);
        if (out.size() > 4)
            OA_CHECK(out[4] == 30);
        materials::bind_card_lookup(nullptr);
    }
    error.clear();
    const std::unique_ptr<materials::Lookup> fine =
        load_text(scratch / "fine", (std::string(common) + "    tiling: 0.003\n").c_str(), error);
    OA_CHECK(fine != nullptr);
    if (fine != nullptr) {
        std::vector<uint8_t> row256(256 * 4, 1);
        row256[0] = 10;
        row256[4] = 40;
        materials::bind_card_lookup(fine.get());
        materials::clear_draw_light();
        storage.clear();
        const std::span<const uint8_t> out =
            materials::lit_card_pixels(row256, 256, "face", 1, {}, storage);
        OA_CHECK(out.size() > 200 * 4);
        if (out.size() > 200 * 4)
            OA_CHECK(out[200 * 4] == 10);
        materials::bind_card_lookup(nullptr);
    }
    error.clear();
    const std::unique_ptr<materials::Lookup> both = load_text(
        scratch / "both",
        "oagfx: 1\n"
        "id: both\n"
        "name: Both\n"
        "version: \"1.0\"\n"
        "author:\n"
        "  name: The Open Annihilation Authors\n"
        "licence: Original work.\n"
        "effects:\n"
        "  - name: vignette\n"
        "  - name: warm\n",
        error
    );
    OA_CHECK(both != nullptr);
    if (both != nullptr) {
        const materials::PictureEffectList list = both->picture_effects();
        OA_CHECK(list.present);
        OA_CHECK(list.count == 2);
        OA_CHECK(list.choices[0].effect == materials::PictureEffect::vignette);
        OA_CHECK(list.choices[1].effect == materials::PictureEffect::warm);
        materials::bind_card_lookup(both.get());
        // Vignette of strength 255 on a 3 by 1 grey row, then warm. Corners
        // become 40, 0, 0 and the centre 140, 100, 60. A swapped width and
        // height does not fit the row and leaves every byte at 100.
        std::vector<uint8_t> row{100, 100, 100, 255, 100, 100, 100, 255, 100, 100, 100, 255};
        materials::apply_bound_picture_effects(row, 3, 1, 12);
        expect_bytes(row, std::vector<uint8_t>{40, 0, 0, 255, 140, 100, 60, 255, 40, 0, 0, 255});
        materials::bind_card_lookup(nullptr);
    }
}

/// The suns read alone: the higher priority pack's, and no file of either pack.
void check_the_suns_alone() {
    const std::filesystem::path scratch = oa::test::make_scratch_directory("oa-declared-suns-");

    struct Scratch {
        std::filesystem::path path;

        ~Scratch() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
    } guard{scratch};

    const auto write = [&](const std::string& id, const std::string& rest) {
        std::filesystem::create_directories(scratch / id);
        std::ofstream manifest(scratch / id / "oagfx.yaml", std::ios::binary);
        manifest << "oagfx: 1\nid: " << id << "\nname: " << id
                 << "\nversion: \"1.0\"\nauthor:\n  name: The Open Annihilation Authors\n"
                    "licence: Original work.\nsupportedGames: [kingdoms]\n"
                 << rest;
    };
    // The picture's file is not there, so a read that opened it would say so.
    const std::string picture = "assets:\n  - original: face\n    file: face.rgba\n"
                                "    role: texture\n    format: rgba8\n    width: 1\n"
                                "    height: 1\n";
    write(
        "high", "priority: 2\n" + picture + "suns:\n  - map: castle\n    direction: [10, 20, 30]\n"
    );
    write("low", picture + "suns:\n  - map: castle\n    direction: [40, 50, 60]\n");

    std::vector<std::string> notes;
    const auto every = materials::lookup_from_packs(
        materials::installed_packs(scratch, "kingdoms"), {}, "kingdoms", &notes
    );
    OA_CHECK(every != nullptr);
    OA_CHECK(notes.size() == 2);
    notes.clear();
    const auto suns = materials::lookup_from_packs(
        materials::installed_packs(scratch, "kingdoms"),
        {},
        "kingdoms",
        &notes,
        materials::PackParts::suns
    );
    OA_CHECK(suns != nullptr);
    OA_CHECK(notes.empty());
    const materials::MapLight light = materials::map_light(suns.get(), "castle");
    OA_CHECK(light.enabled);
    OA_CHECK(light.sun_x == 10 && light.sun_y == 20 && light.sun_z == 30);
    OA_CHECK(!materials::map_light(suns.get(), "another").enabled);
}

} // namespace

int main() {
    check_parameters();
    check_effects();
    a_bound_pack_effect_changes_a_weapon_pixel_when_asked();
    check_priority_and_bytes();
    check_a_pack_folder();
    check_bounds();
    check_the_suns_alone();
    return oa::test::check_exit_status();
}
