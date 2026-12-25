// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "match_radar.hpp"
#include "match_setup.hpp"
#include "match_state.hpp"

#include "oa/base/bytes.hpp"
#include "oa/test/check.hpp"
#include "oa/test/scratch_directory.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace {
namespace app = oa::kingdoms::app;
namespace core = oa::kingdoms::present::core;

// clang-format off
// Reference cases, generated: set vrvnpgkzzp, 2 cases. Do not edit by hand.
enum SoftwareRenderPropertyBuffer : int8_t { software_render_property_backend };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SoftwareRenderPropertyRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SoftwareRenderPropertyCase {
    const char* name{};
    SoftwareRenderPropertyRef self{};
    int32_t selector{};
    int32_t value{};
    uint32_t backend_blend{};
    uint32_t backend_weighted{};
    uint8_t backend_key{};
};
inline constexpr SoftwareRenderPropertyCase software_render_property_cases[] = {
    {"ground upload", {software_render_property_backend, 0}, 41, 0, 1u, 1u, 1u},
    {"source blend", {software_render_property_backend, 0}, 19, 5, 0u, 1u, 0u},
};
// End of reference cases vrvnpgkzzp.

// Reference cases, generated: set zyphgxqwpy, 3 cases. Do not edit by hand.
enum RadarScaleBuffer : int8_t { radar_scale_surface, radar_scale_pic, radar_scale_out, radar_scale_samples };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RadarScaleRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RadarScaleCase {
    RadarScaleRef target{};
    RadarScaleRef picture{};
    int32_t x{};
    int32_t y{};
    uint32_t sx_low{};
    uint32_t sx_high{};
    uint32_t sy_low{};
    uint32_t sy_high{};
    int32_t surface_pitch{};
    RadarScaleRef surface_data{};
    int32_t surface_clip[4]{};
    uint16_t pic_width{};
    uint16_t pic_height{};
    int16_t pic_ox{};
    int16_t pic_oy{};
    uint8_t pic_children{};
    RadarScaleRef pic_data{};
    uint8_t samples_values[12]{};
    /// Index into radar_scale_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr RadarScaleCase radar_scale_cases[] = {
    {{radar_scale_surface, 0}, {radar_scale_pic, 0}, 1, 0, 0u, 1073217536u, 0u, 1073741824u, 7, {radar_scale_out, 0}, {0, 0, 6, 5}, 4u, 3u, 0, 0, 0u, {radar_scale_samples, 0}, {31u, 48u, 68u, 82u, 99u, 103u, 0u, 114u, 122u, 130u, 147u, 159u}, 0, 36},
    {{radar_scale_surface, 0}, {radar_scale_pic, 0}, 2, 3, 0u, 1071644672u, 0u, 1072693248u, 7, {radar_scale_out, 0}, {0, 0, 6, 5}, 4u, 3u, 0, 0, 0u, {radar_scale_samples, 0}, {31u, 48u, 68u, 82u, 99u, 103u, 0u, 114u, 122u, 130u, 147u, 159u}, 36, 6},
    {{radar_scale_surface, 0}, {radar_scale_pic, 0}, -1, 1, 0u, 1073741824u, 0u, 1073217536u, 7, {radar_scale_out, 0}, {0, 0, 6, 5}, 4u, 3u, 0, 0, 0u, {radar_scale_samples, 0}, {31u, 48u, 68u, 82u, 99u, 103u, 0u, 114u, 122u, 130u, 147u, 159u}, 42, 28},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RadarScaleChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RadarScaleChange radar_scale_changes[] = {
    {radar_scale_out, 1, 0x1f},
    {radar_scale_out, 2, 0x1f},
    {radar_scale_out, 3, 0x30},
    {radar_scale_out, 4, 0x30},
    {radar_scale_out, 5, 0x44},
    {radar_scale_out, 6, 0x52},
    {radar_scale_out, 8, 0x1f},
    {radar_scale_out, 9, 0x1f},
    {radar_scale_out, 10, 0x30},
    {radar_scale_out, 11, 0x30},
    {radar_scale_out, 12, 0x44},
    {radar_scale_out, 13, 0x52},
    {radar_scale_out, 15, 0x63},
    {radar_scale_out, 16, 0x63},
    {radar_scale_out, 17, 0x67},
    {radar_scale_out, 18, 0x67},
    {radar_scale_out, 19, 0x00},
    {radar_scale_out, 20, 0x72},
    {radar_scale_out, 22, 0x63},
    {radar_scale_out, 23, 0x63},
    {radar_scale_out, 24, 0x67},
    {radar_scale_out, 25, 0x67},
    {radar_scale_out, 26, 0x00},
    {radar_scale_out, 27, 0x72},
    {radar_scale_out, 29, 0x7a},
    {radar_scale_out, 30, 0x7a},
    {radar_scale_out, 31, 0x82},
    {radar_scale_out, 32, 0x82},
    {radar_scale_out, 33, 0x93},
    {radar_scale_out, 34, 0x9f},
    {radar_scale_out, 36, 0x7a},
    {radar_scale_out, 37, 0x7a},
    {radar_scale_out, 38, 0x82},
    {radar_scale_out, 39, 0x82},
    {radar_scale_out, 40, 0x93},
    {radar_scale_out, 41, 0x9f},
    {radar_scale_out, 23, 0x1f},
    {radar_scale_out, 24, 0x44},
    {radar_scale_out, 30, 0x63},
    {radar_scale_out, 31, 0x00},
    {radar_scale_out, 37, 0x7a},
    {radar_scale_out, 38, 0x93},
    {radar_scale_out, 7, 0x1f},
    {radar_scale_out, 8, 0x1f},
    {radar_scale_out, 9, 0x30},
    {radar_scale_out, 10, 0x30},
    {radar_scale_out, 11, 0x44},
    {radar_scale_out, 12, 0x44},
    {radar_scale_out, 13, 0x52},
    {radar_scale_out, 14, 0x1f},
    {radar_scale_out, 15, 0x1f},
    {radar_scale_out, 16, 0x30},
    {radar_scale_out, 17, 0x30},
    {radar_scale_out, 18, 0x44},
    {radar_scale_out, 19, 0x44},
    {radar_scale_out, 20, 0x52},
    {radar_scale_out, 21, 0x63},
    {radar_scale_out, 22, 0x63},
    {radar_scale_out, 23, 0x67},
    {radar_scale_out, 24, 0x67},
    {radar_scale_out, 25, 0x00},
    {radar_scale_out, 26, 0x00},
    {radar_scale_out, 27, 0x72},
    {radar_scale_out, 28, 0x7a},
    {radar_scale_out, 29, 0x7a},
    {radar_scale_out, 30, 0x82},
    {radar_scale_out, 31, 0x82},
    {radar_scale_out, 32, 0x93},
    {radar_scale_out, 33, 0x93},
    {radar_scale_out, 34, 0x9f},
};
// End of reference cases zyphgxqwpy.

// clang-format on

/// Exercises the HUD's terrain copy using the match's indexed picture store.
void check_scale(app::MatchRadar& radar, const RadarScaleCase& row) {
    const auto access = radar.access();
    const auto map = radar.allocate("TED GENERATED PIC", row.pic_width, row.pic_height);
    const auto panel = radar.allocate("radar panel", 7, 6);
    OA_CHECK(map.slot && panel.slot);
    if (!map.slot || !panel.slot)
        return;
    std::memcpy(access.pixels(*map.picture), row.samples_values, sizeof(row.samples_values));
    auto* out = access.pixels(*panel.picture);
    std::array<uint8_t, 42> expected;
    expected.fill(0xa5);
    std::memset(out, 0xa5, expected.size());
    for (const auto& change :
         std::span{radar_scale_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == radar_scale_out);
        expected.at(change.offset) = change.value;
    }
    core::PictureSurface view{};
    core::surface_from_sprite(view, *panel.picture, access);
    OA_CHECK(view.pitch == row.surface_pitch);
    const auto scale = [](uint32_t low, uint32_t high) {
        return std::bit_cast<double>((static_cast<uint64_t>(high) << 32) | low);
    };
    const auto& setup = radar.setup();
    setup.blit(
        setup.display.context,
        view,
        *map.picture,
        row.x,
        row.y,
        scale(row.sx_low, row.sx_high),
        scale(row.sy_low, row.sy_high),
        access
    );
    OA_CHECK(std::memcmp(out, expected.data(), expected.size()) == 0);
}

/// A blip sequence with one raw frame and one row of two alternating runs.
std::vector<uint8_t> blips() {
    using oa::base::bytes::store_le16;
    using oa::base::bytes::store_le32;
    std::vector<uint8_t> bytes(160);
    store_le32(bytes.data(), 0x10100);
    store_le32(bytes.data() + 4, 1);
    store_le32(bytes.data() + 12, 16);
    auto* sequence = bytes.data() + 16;
    store_le16(sequence, 2);
    std::memcpy(sequence + 8, "radblips01", 11);
    store_le32(sequence + 40, 80);
    store_le32(sequence + 48, 104);
    for (auto offset : {80, 104}) {
        auto* frame = bytes.data() + offset;
        store_le16(frame, 2);
        store_le16(frame + 2, 1);
        store_le16(frame + 4, 1);
        frame[8] = 9;
        store_le32(frame + 16, offset == 80 ? 128 : 130);
    }
    bytes[113] = 2;
    bytes[128] = 21;
    bytes[129] = 9;
    bytes[130] = 3;
    bytes[131] = 1;
    bytes[132] = 1;
    bytes[133] = 33;
    return bytes;
}

/// Copies the two terrain sizes and reads back the earlier plane after another allocation.
void check_terrain(app::MatchRadar& radar) {
    const auto small = radar.allocate("TED GENERATED PIC", 2, 2);
    const auto large = radar.allocate("TED GENERATED BIG PIC", 5, 3);
    OA_CHECK(small.slot && large.slot && small.slot != large.slot);
    OA_CHECK(!radar.allocate("wide", 65536, 1).slot);
    auto& setup = radar.setup();
    auto* context = setup.display.context;
    OA_CHECK(&setup.picture(context, small.slot) == small.picture);
    OA_CHECK(&setup.picture(context, large.slot) == large.picture);
    const auto access = radar.access();
    const std::array<uint8_t, 4> pixels{11, 12, 13, 14};
    core::Picture source{};
    source.width = 2;
    source.height = 2;
    source.data = access.refer(access.context, pixels.data());
    core::PictureSurface view{};
    core::surface_from_sprite(view, *small.picture, access);
    core::render_blit_frame_tree(view, source, 0, 0, 0, access, {}, {});
    OA_CHECK(std::memcmp(access.pixels(*small.picture), pixels.data(), 4) == 0);
    OA_CHECK(large.picture->width == 5 && large.picture->height == 3);
}

/// Draws the retained frame bytes through the match's picture operations.
void check_markers(app::MatchRadar& radar) {
    OA_CHECK(!radar.open_blips({}));
    OA_CHECK(radar.open_blips(blips()) == 1);
    OA_CHECK(radar.blips().sequences.size() == 1);
    const auto markers = radar.markers();
    auto* context = markers.display.context;
    OA_CHECK(!markers.frame(context, 0, 0));
    OA_CHECK(!markers.frame(context, 1, -1));
    OA_CHECK(!markers.frame(context, 1, 2));
    const auto* first = markers.frame(context, 1, 0);
    const auto* second = markers.frame(context, 1, 1);
    OA_CHECK(first && second);
    if (!first || !second)
        return;
    const auto rows = markers.pictures.runs(markers.pictures.context, second->data);
    OA_CHECK(rows.size() == 4 && rows[0] == 3 && rows[3] == 33);
    auto& setup = radar.setup();
    const auto access = radar.access();
    auto* surface = core::create_surface("map", 4, 1, access, setup.allocate, context);
    OA_CHECK(surface);
    if (!surface)
        return;
    const auto slot = access.refer(access.context, surface);
    OA_CHECK(&markers.display.surface(context, slot) == surface);
    core::render_blit_frame_tree(
        *surface, *first, 1, 0, 0, access, markers.palette, markers.pictures
    );
    core::render_blit_frame_tree(
        *surface, *second, 3, 0, 0, access, markers.palette, markers.pictures
    );
    const std::array<uint8_t, 4> expected{21, 0, 0, 33};
    OA_CHECK(std::memcmp(access.pixels(*surface), expected.data(), 4) == 0);
    OA_CHECK(core::release_picture_surface(surface));
}

/// Samples the campaign's small picture before the terrain is copied onto it.
void check_campaign_picture() {
    // The chapter opens Inner Circle with these indices underneath the
    // transparent samples of the small terrain picture. The radar displays
    // the first pair one above the other, white over dark, through the fog.
    oa::AssetStore artwork{std::filesystem::path{"."}};
    auto state = std::make_unique<app::MatchState>();
    auto match = std::make_unique<app::match_calls::Setup>(artwork, *state);
    match->chapter.emplace();
    app::match_calls::bind_terrain(*match);
    const auto& load = match->terrain_hooks;
    const auto map = load.allocate_picture(load.context, "TED GENERATED PIC", 126, 126);
    const auto* pixels = load.pictures.pixels(*map.picture);
    OA_CHECK(pixels[4218] == 255);
    OA_CHECK(pixels[4344] == 213);
    OA_CHECK(pixels[5676] == 82);
    OA_CHECK(pixels[6504] == 118);
    OA_CHECK(pixels[7389] == 147);

    // The original's memory under the same picture, the same in battles on four
    // maps but for the last two specks, which are 10 on one of them. The specks
    // are samples the terrain picture leaves out.
    struct Kept {
        std::size_t at{};
        uint8_t value{};
    };

    constexpr Kept specks[] = {
        {8396, 70},
        {9803, 3},
        {10276, 8},
        {13362, 2},
        {14781, 1},
        {14907, 3},
        {14949, 6},
        {10267, 9},
        {10271, 9},
    };
    constexpr Kept others[] = {
        {787, 255},
        {1300, 0},
        {2875, 255},
        {2880, 0},
        {3000, 23},
        {8760, 94},
        {9260, 150},
        {10278, 6},
        {10412, 9},
        {10548, 9},
        {10688, 255},
        {13300, 1},
        {13536, 255},
    };
    for (const auto& kept : specks)
        OA_CHECK(pixels[kept.at] == kept.value);
    for (const auto& kept : others)
        OA_CHECK(pixels[kept.at] == kept.value);
}

/// The small picture of a chapter whose last ground picture has a file of this size.
void check_picture_file(std::size_t size, bool shown) {
    const auto folder = oa::test::make_scratch_directory("kingdoms-ground-file");
    std::filesystem::create_directory(folder / "terrain");
    std::string file(size, '\0');
    for (std::size_t i = 0; i < size; ++i)
        file[i] = static_cast<char>(i % 251 + 1);
    std::ofstream(folder / "terrain" / "0713df5a.jpg", std::ios::binary) << file;
    oa::AssetStore artwork{folder};
    auto state = std::make_unique<app::MatchState>();
    auto match = std::make_unique<app::match_calls::Setup>(artwork, *state);
    match->chapter.emplace();
    match->catalogue.files = &artwork;
    match->last_ground_picture = 0x713df5a;
    app::match_calls::bind_terrain(*match);
    const auto& load = match->terrain_hooks;
    const auto map = load.allocate_picture(load.context, "TED GENERATED PIC", 126, 126);
    const auto* pixels = load.pictures.pixels(*map.picture);
    // The map's record of 24 bytes covers the start of the file.
    OA_CHECK((pixels[0] == 25) == shown);
    OA_CHECK((pixels[9648] == (9648 + 24) % 251 + 1) == shown);
    // The reader's tables hold 255 here. The file of 13297 bytes ends before.
    OA_CHECK((pixels[13536] == 255) == !shown);
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
}

/// The map opened over the battlefield covers it with its black, and the small
/// map in the panel keeps its plain samples.
void check_opened_map_black() {
    using namespace oa::kingdoms;
    oa::AssetStore artwork{std::filesystem::path{"."}};
    auto state = std::make_unique<app::MatchState>();
    auto match = std::make_unique<app::match_calls::Setup>(artwork, *state);
    match->window_width = 16;
    match->window_height = 16;
    app::match_calls::bind_radar_textures(*match, match->radar_device);
    present::palette::Ramp terrain_colours{}, marker_colours{};
    terrain_colours.samples[1] = 0x1234;
    marker_colours.samples[1] = 0x4321;
    match->terrain.tile_set.palette = 5;
    match->game.fx_pcx = 6;
    match->ground.set.ramp = terrain_colours.samples.data();
    match->effect_colours.set.ramp = marker_colours.samples.data();
    match->battle_map = std::make_unique<ui::hud::Radar>();
    const auto access = match->radar_images.access();
    const std::array<uint8_t, 4> plane{};
    const auto shown = [&](oa_ref32 palette) {
        constexpr int32_t indexed = 6;
        const auto handle = match->radar_device.texture(
            &*match->software,
            match->software->holder.backend,
            indexed,
            2,
            2,
            access.refer(access.context, plane.data()),
            palette,
            access
        );
        const auto& texture = match->software->texture(handle);
        return reinterpret_cast<const uint16_t*>(access.resolve(access.context, texture.palette));
    };
    OA_CHECK(shown(5)[0] == 0 && shown(5)[1] == 0x1234);
    OA_CHECK(shown(6)[0] == 0 && shown(6)[1] == 0x4321);
    match->battle_map->expanded = 1;
    const auto* terrain = shown(5);
    const auto* markers = shown(6);
    OA_CHECK(terrain[0] != 0 && (terrain[0] & 0x7fff) == 0 && terrain[1] == 0x1234);
    OA_CHECK(markers[0] != 0 && (markers[0] & 0x7fff) == 0 && markers[1] == 0x4321);
}
} // namespace

int main() {
    for (const auto& row : software_render_property_cases) {
        oa::kingdoms::KingdomsSoftwareBackend display{};
        std::memset(&display, 0xa5, sizeof display);
        display.blend_enabled = row.backend_blend;
        display.weighted_blend = row.backend_weighted;
        display.key_enabled = row.backend_key;
        const auto before = display;
        app::software_render_property(display, row.selector, row.value);
        OA_CHECK(std::memcmp(&display, &before, sizeof display) == 0);
    }
    oa::kingdoms::KingdomsTerrainTileSet terrain{};
    app::MatchRadar radar;
    // The terrain copy uses the indexed planes directly. Texture operations
    // alone cannot draw the panel, and none should run during this copy.
    using oa::kingdoms::oa_ref32;
    app::RadarRenderer textures{};
    textures.set_key = [](void*, oa_ref32, int32_t) { OA_CHECK(false); };
    textures.texture = [](void*,
                          oa_ref32,
                          int32_t,
                          int32_t,
                          int32_t,
                          oa_ref32,
                          oa_ref32,
                          const core::PictureAccess&) -> oa_ref32 {
        OA_CHECK(false);
        return 0;
    };
    textures.upload = [](void*, oa_ref32) { OA_CHECK(false); };
    radar.connect(textures, terrain);
    OA_CHECK(!radar.ready());
    for (const auto& row : radar_scale_cases)
        check_scale(radar, row);
    check_terrain(radar);

    check_campaign_picture();
    // The sizes of the last pictures of six chapters, and whether the original
    // shows the file beneath the small map.
    for (const std::size_t size : {13297, 17915, 26864})
        check_picture_file(size, true);
    for (const std::size_t size : {40177, 45281, 46407})
        check_picture_file(size, false);
    check_opened_map_black();
    check_markers(radar);
    return oa::test::check_exit_status();
}
