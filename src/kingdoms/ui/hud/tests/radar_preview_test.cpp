// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/hud/radar_preview.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <array>
#include <span>

namespace {
namespace hud = oa::kingdoms::ui::hud;
namespace palette = oa::kingdoms::present::palette;
namespace core = oa::kingdoms::present::core;
using oa::kingdoms::oa_ref32;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/ui/hud/tests/cases/radar_preview_test.txt"};

enum RenderLoadEffectPaletteBuffer : int8_t { render_load_effect_palette_game, render_load_effect_palette_widget, render_load_effect_palette_terrain, render_load_effect_palette_markers, render_load_effect_palette_ground, render_load_effect_palette_overlay, render_load_effect_palette_mapcolours, render_load_effect_palette_effects, render_load_effect_palette_columns, render_load_effect_palette_rows, render_load_effect_palette_image };

struct RenderLoadEffectPaletteCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref width{};
    oa::test::Ref height{};
    uint8_t widget_expanded{};
    oa::test::Ref widget_front{};
    oa::test::Ref widget_mapped{};
    int32_t terrain_width{};
    int32_t terrain_height{};
    oa::test::Ref terrain_pixels{};
    int32_t markers_width{};
    int32_t markers_height{};
    oa::test::Ref markers_pixels{};
    uint8_t ground_indices[8]{};
    uint8_t overlay_indices[8]{};
    int32_t columns_value{};
    int32_t rows_value{};
    uint16_t image_pixels[8]{};
    oa::test::Ref world{};
    oa::test::Ref result{};
    /// Index into render_load_effect_palette_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into render_load_effect_palette_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RenderLoadEffectPaletteCalled : uint8_t { render_load_effect_palette_calls_mode, render_load_effect_palette_calls_allocate, render_load_effect_palette_calls_palette_name, render_load_effect_palette_calls_load, render_load_effect_palette_calls_release };

inline const auto& render_load_effect_palette_cases = reference_file.cases<RenderLoadEffectPaletteCase, 4>("render_load_effect_palette");
inline const auto& render_load_effect_palette_changes = reference_file.changes<57>("render_load_effect_palette");
inline const auto& render_load_effect_palette_calls = reference_file.calls<RenderLoadEffectPaletteCalled, 2, 32>("render_load_effect_palette");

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
