// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_preview.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace palette = oa::kingdoms::present::palette;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::oa_ref32;

// clang-format off
// Reference cases, generated: set qsrzpgyyhx, 4 cases. Do not edit by hand.
enum RenderLoadEffectPaletteBuffer : int8_t { render_load_effect_palette_game, render_load_effect_palette_widget, render_load_effect_palette_terrain, render_load_effect_palette_markers, render_load_effect_palette_ground, render_load_effect_palette_overlay, render_load_effect_palette_mapcolours, render_load_effect_palette_effects, render_load_effect_palette_columns, render_load_effect_palette_rows, render_load_effect_palette_image };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RenderLoadEffectPaletteRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RenderLoadEffectPaletteCase {
    const char* name{};
    RenderLoadEffectPaletteRef self{};
    RenderLoadEffectPaletteRef width{};
    RenderLoadEffectPaletteRef height{};
    uint8_t widget_expanded{};
    RenderLoadEffectPaletteRef widget_front{};
    RenderLoadEffectPaletteRef widget_mapped{};
    int32_t terrain_width{};
    int32_t terrain_height{};
    RenderLoadEffectPaletteRef terrain_pixels{};
    int32_t markers_width{};
    int32_t markers_height{};
    RenderLoadEffectPaletteRef markers_pixels{};
    uint8_t ground_indices[8]{};
    uint8_t overlay_indices[8]{};
    int32_t columns_value{};
    int32_t rows_value{};
    uint16_t image_pixels[8]{};
    RenderLoadEffectPaletteRef world{};
    RenderLoadEffectPaletteRef result{};
    /// Index into render_load_effect_palette_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into render_load_effect_palette_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RenderLoadEffectPaletteCase render_load_effect_palette_cases[] = {
    {"map", {render_load_effect_palette_widget, 0}, {render_load_effect_palette_columns, 0}, {render_load_effect_palette_rows, 0}, 0u, {render_load_effect_palette_markers, 0}, {render_load_effect_palette_terrain, 0}, 4, 2, {render_load_effect_palette_ground, 0}, 4, 2, {render_load_effect_palette_overlay, 0}, {0u, 7u, 8u, 9u, 10u, 127u, 248u, 255u}, {9u, 9u, 9u, 9u, 9u, 9u, 9u, 9u}, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {render_load_effect_palette_game, 0}, {render_load_effect_palette_image, 0}, 0, 17, 0, 8},
    {"expanded", {render_load_effect_palette_widget, 0}, {render_load_effect_palette_columns, 0}, {render_load_effect_palette_rows, 0}, 1u, {render_load_effect_palette_markers, 0}, {render_load_effect_palette_terrain, 0}, 2, 4, {render_load_effect_palette_ground, 0}, 2, 4, {render_load_effect_palette_overlay, 0}, {9u, 8u, 10u, 8u, 9u, 0u, 255u, 9u}, {0u, 9u, 9u, 8u, 10u, 255u, 9u, 9u}, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {render_load_effect_palette_game, 0}, {render_load_effect_palette_image, 0}, 17, 18, 8, 8},
    {"overlaid", {render_load_effect_palette_widget, 0}, {render_load_effect_palette_columns, 0}, {render_load_effect_palette_rows, 0}, 0u, {render_load_effect_palette_markers, 0}, {render_load_effect_palette_terrain, 0}, 8, 1, {render_load_effect_palette_ground, 0}, 8, 1, {render_load_effect_palette_overlay, 0}, {9u, 9u, 9u, 9u, 9u, 9u, 9u, 9u}, {255u, 8u, 10u, 127u, 100u, 248u, 1u, 0u}, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {render_load_effect_palette_game, 0}, {render_load_effect_palette_image, 0}, 35, 18, 16, 8},
    {"single", {render_load_effect_palette_widget, 0}, {render_load_effect_palette_columns, 0}, {render_load_effect_palette_rows, 0}, 1u, {render_load_effect_palette_markers, 0}, {render_load_effect_palette_terrain, 0}, 1, 1, {render_load_effect_palette_ground, 0}, 1, 1, {render_load_effect_palette_overlay, 0}, {9u, 9u, 9u, 9u, 9u, 9u, 9u, 9u}, {9u, 9u, 9u, 9u, 9u, 9u, 9u, 9u}, 0, 0, {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u}, {render_load_effect_palette_game, 0}, {render_load_effect_palette_image, 0}, 53, 4, 24, 8},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RenderLoadEffectPaletteChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RenderLoadEffectPaletteChange render_load_effect_palette_changes[] = {
    {render_load_effect_palette_columns, 0, 0x04},
    {render_load_effect_palette_rows, 0, 0x02},
    {render_load_effect_palette_image, 1, 0x80},
    {render_load_effect_palette_image, 2, 0xe1},
    {render_load_effect_palette_image, 3, 0x81},
    {render_load_effect_palette_image, 4, 0x25},
    {render_load_effect_palette_image, 5, 0x86},
    {render_load_effect_palette_image, 6, 0x10},
    {render_load_effect_palette_image, 7, 0xc2},
    {render_load_effect_palette_image, 8, 0xaf},
    {render_load_effect_palette_image, 9, 0x86},
    {render_load_effect_palette_image, 10, 0xcc},
    {render_load_effect_palette_image, 11, 0xbd},
    {render_load_effect_palette_image, 12, 0xfb},
    {render_load_effect_palette_image, 13, 0xfd},
    {render_load_effect_palette_image, 14, 0xdc},
    {render_load_effect_palette_image, 15, 0xff},
    {render_load_effect_palette_columns, 0, 0x02},
    {render_load_effect_palette_rows, 0, 0x04},
    {render_load_effect_palette_image, 0, 0x74},
    {render_load_effect_palette_image, 1, 0xce},
    {render_load_effect_palette_image, 2, 0x25},
    {render_load_effect_palette_image, 3, 0x86},
    {render_load_effect_palette_image, 4, 0xaf},
    {render_load_effect_palette_image, 5, 0x86},
    {render_load_effect_palette_image, 6, 0x99},
    {render_load_effect_palette_image, 7, 0xd0},
    {render_load_effect_palette_image, 8, 0x22},
    {render_load_effect_palette_image, 9, 0xd1},
    {render_load_effect_palette_image, 10, 0x2f},
    {render_load_effect_palette_image, 11, 0xce},
    {render_load_effect_palette_image, 12, 0xdc},
    {render_load_effect_palette_image, 13, 0xff},
    {render_load_effect_palette_image, 14, 0x10},
    {render_load_effect_palette_image, 15, 0xc2},
    {render_load_effect_palette_columns, 0, 0x08},
    {render_load_effect_palette_rows, 0, 0x01},
    {render_load_effect_palette_image, 0, 0x2f},
    {render_load_effect_palette_image, 1, 0xce},
    {render_load_effect_palette_image, 2, 0x99},
    {render_load_effect_palette_image, 3, 0xd0},
    {render_load_effect_palette_image, 4, 0x22},
    {render_load_effect_palette_image, 5, 0xd1},
    {render_load_effect_palette_image, 6, 0x3f},
    {render_load_effect_palette_image, 7, 0x8c},
    {render_load_effect_palette_image, 8, 0x02},
    {render_load_effect_palette_image, 9, 0xfd},
    {render_load_effect_palette_image, 10, 0x4f},
    {render_load_effect_palette_image, 11, 0xc8},
    {render_load_effect_palette_image, 12, 0xb8},
    {render_load_effect_palette_image, 13, 0xce},
    {render_load_effect_palette_image, 14, 0x74},
    {render_load_effect_palette_image, 15, 0xce},
    {render_load_effect_palette_columns, 0, 0x01},
    {render_load_effect_palette_rows, 0, 0x01},
    {render_load_effect_palette_image, 0, 0x10},
    {render_load_effect_palette_image, 1, 0xc2},
};
enum RenderLoadEffectPaletteCalled : uint8_t { render_load_effect_palette_calls_mode, render_load_effect_palette_calls_allocate, render_load_effect_palette_calls_palette_name, render_load_effect_palette_calls_load, render_load_effect_palette_calls_release };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RenderLoadEffectPaletteCall {
    RenderLoadEffectPaletteCalled called{};
    uint8_t argument_count{};
    RenderLoadEffectPaletteRef arguments[2]{};
    RenderLoadEffectPaletteRef result{};
};
inline constexpr RenderLoadEffectPaletteCall render_load_effect_palette_calls[] = {
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_allocate, 1, {{-1, 16}}, {render_load_effect_palette_image, 0}},
    {render_load_effect_palette_calls_palette_name, 1, {{-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-1, 0}}, {render_load_effect_palette_mapcolours, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_mapcolours, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-3, 0}}, {render_load_effect_palette_effects, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_effects, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_allocate, 1, {{-1, 16}}, {render_load_effect_palette_image, 0}},
    {render_load_effect_palette_calls_palette_name, 1, {{-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-1, 0}}, {render_load_effect_palette_mapcolours, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_mapcolours, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-3, 0}}, {render_load_effect_palette_effects, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_effects, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 1}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_allocate, 1, {{-1, 16}}, {render_load_effect_palette_image, 0}},
    {render_load_effect_palette_calls_palette_name, 1, {{-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-1, 0}}, {render_load_effect_palette_mapcolours, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_mapcolours, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-3, 0}}, {render_load_effect_palette_effects, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_effects, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_allocate, 1, {{-1, 2}}, {render_load_effect_palette_image, 0}},
    {render_load_effect_palette_calls_palette_name, 1, {{-1, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-1, 0}}, {render_load_effect_palette_mapcolours, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_mapcolours, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_load, 1, {{-3, 0}}, {render_load_effect_palette_effects, 0}},
    {render_load_effect_palette_calls_release, 1, {{render_load_effect_palette_effects, 0}}, {-1, 0}},
    {render_load_effect_palette_calls_mode, 2, {{render_load_effect_palette_widget, 0}, {-1, 1}}, {-1, 0}},
};
// End of reference cases qsrzpgyyhx.
// clang-format on

palette::Ramp colours(uint32_t seed) {
    std::array<uint8_t, 1024> bytes{};
    for (uint32_t i = 0; i < 256; ++i) {
        bytes[4 * i] = static_cast<uint8_t>(seed + i);
        bytes[4 * i + 1] = static_cast<uint8_t>(seed + 17 * i + 3);
        bytes[4 * i + 2] = static_cast<uint8_t>(seed + 37 * i + 7);
        bytes[4 * i + 3] = static_cast<uint8_t>(seed + i + 29);
    }
    palette::Ramp ramp{};
    palette::pack_ramp(bytes, ramp);
    return ramp;
}

struct Images {
    core::PictureSurface terrain{};
    core::PictureSurface markers{};
    std::array<uint8_t, 8> ground{};
    std::array<uint8_t, 8> overlay{};
    int changes{};
};

void capture(const RenderLoadEffectPaletteCase& input) {
    oa::kingdoms::KingdomsGame game{};
    game.screen_div_x = 128;
    game.screen_div_y = 128;
    hud::Radar radar{};
    radar.expanded = input.widget_expanded;
    Images images{};
    images.terrain = {input.terrain_width, input.terrain_height, input.terrain_width, 3};
    images.markers = {input.markers_width, input.markers_height, input.markers_width, 4};
    std::ranges::copy(input.ground_indices, images.ground.begin());
    std::ranges::copy(input.overlay_indices, images.overlay.begin());
    hud::RadarLoad load{};
    load.context = &images;
    load.rectangles = [](void*, hud::Radar&) {};
    load.pictures = [](void* context, hud::Radar& widget) {
        auto& data = *static_cast<Images*>(context);
        ++data.changes;
        widget.mapped_surface = widget.expanded ? 5 : 1;
        widget.final_surface = widget.expanded ? 6 : 2;
    };
    load.pictures(&images, radar);
    images.changes = 0;
    const hud::RadarLayout layout{load, [](void*) {}, [](void*, auto&) {}, [](void*, auto&) {}};
    hud::RadarDisplay display{};
    display.context = &images;
    display.surface = [](void* context, oa_ref32 ref) -> core::PictureSurface& {
        auto& data = *static_cast<Images*>(context);
        OA_CHECK(ref == 1 || ref == 2);
        return ref == 1 ? data.terrain : data.markers;
    };
    display.pixels.context = &images;
    display.pixels.resolve = [](void* context, core::PictureReference ref) {
        auto& data = *static_cast<Images*>(context);
        OA_CHECK(ref == 3 || ref == 4);
        return ref == 3 ? data.ground.data() : data.overlay.data();
    };

    std::array<uint8_t, 16> expected{};
    uint32_t columns{};
    uint32_t rows{};
    for (const auto& change : std::span{render_load_effect_palette_changes}.subspan(
             input.first_change, input.change_count
         )) {
        if (change.buffer == render_load_effect_palette_columns)
            columns = change.value;
        else if (change.buffer == render_load_effect_palette_rows)
            rows = change.value;
        else {
            OA_CHECK(change.buffer == render_load_effect_palette_image);
            expected.at(change.offset) = change.value;
        }
    }
    uint32_t width{};
    uint32_t height{};
    const auto image = hud::render_load_effect_palette(
        game, radar, layout, display, colours(0), colours(155), width, height
    );
    const auto calls =
        std::span{render_load_effect_palette_calls}.subspan(input.first_call, input.call_count);
    OA_CHECK(image != nullptr);
    OA_CHECK(width == columns);
    OA_CHECK(height == rows);
    OA_CHECK(calls[1].arguments[0].offset == columns * rows * 2);
    if (image && width == columns && height == rows)
        OA_CHECK(std::equal(expected.begin(), expected.begin() + columns * rows * 2, image.get()));
    OA_CHECK(radar.expanded == calls.back().arguments[1].offset);
    OA_CHECK(images.changes == (input.widget_expanded ? 2 : 0));
}
} // namespace

int main() {
    for (const auto& input : render_load_effect_palette_cases)
        capture(input);
    return oa::test::check_exit_status();
}
