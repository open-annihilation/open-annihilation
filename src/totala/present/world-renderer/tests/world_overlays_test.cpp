// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/world_renderer/world_camera.hpp"
#include "oa/present/world_renderer/world_display_modes.hpp"
#include "oa/present/world_renderer/world_overlays.hpp"
#include "oa/present/world_renderer/world_radar.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace wr = oa::present::world_renderer;

namespace {

enum Kind { line, outline, fill };

struct Call {
    Kind kind = line;
    int32_t x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    uint8_t color = 0;
};

struct Log {
    std::vector<Call> calls;
};

wr::OverlayRaster recorder(Log& log) {
    wr::OverlayRaster raster;
    raster.user = &log;
    raster.line =
        [](void* u, oa::Surface*, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color) {
            static_cast<Log*>(u)->calls.push_back({line, x0, y0, x1, y1, color});
        };
    raster.rect_outline = [](void* u, oa::Surface*, const oa::Rect32& r, uint8_t color) {
        static_cast<Log*>(u)->calls.push_back({outline, r.x1, r.y1, r.x2, r.y2, color});
    };
    raster.fill_rect = [](void* u, oa::Surface*, const oa::Rect32& r, uint8_t color) {
        static_cast<Log*>(u)->calls.push_back({fill, r.x1, r.y1, r.x2, r.y2, color});
    };
    return raster;
}

bool same(const Call& c, Kind kind, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color) {
    return c.kind == kind && c.x0 == x0 && c.y0 == y0 && c.x1 == x1 && c.y1 == y1 &&
           c.color == color;
}

std::unique_ptr<oa::Game> make_game() {
    auto game = std::make_unique<oa::Game>();
    std::memset(game.get(), 0, sizeof(oa::Game));
    for (int i = 0; i < 16; ++i)
        game->ui_colors[i] = static_cast<uint8_t>(0xa0 + i);
    return game;
}

void test_projected_debug_grid() {
    auto game = make_game();
    game->map_width = 2;
    game->map_height = 2;
    game->offscreen_width = 640;
    game->offscreen_height = 480;
    game->debug_overlay = wr::debug_view::terrain;
    // The rotated view may show cells outside the classic camera bounds.
    game->camera_x = 1000;
    game->camera_y = 1000;
    oa::MapPlot plots[4]{};
    for (auto& plot : plots) {
        plot.feature = 0xffff;
        plot.height = 20;
    }
    wr::DebugGridSources sources;
    sources.plots = plots;
    sources.project = [](void*, int32_t x, int32_t h, int32_t z, int32_t& sx, int32_t& sy) {
        sx = 200 + x + z;
        sy = 100 + z - x - h;
    };
    Log log;
    wr::overlay_debug_grid(*game, recorder(log), nullptr, sources);
    OA_CHECK(log.calls.size() == 2);
    if (log.calls.size() == 2) {
        OA_CHECK(log.calls[0].x0 == 200 && log.calls[0].y0 == 80);
        OA_CHECK(log.calls[0].x1 == 216 && log.calls[0].y1 == 64);
        OA_CHECK(log.calls[1].x1 == 216 && log.calls[1].y1 == 96);
    }
}

void test_meter_bar() {
    Log log;
    const auto raster = recorder(log);
    uint8_t colors[12]{};
    colors[4] = 7;
    colors[10] = 9;
    wr::overlay_meter_bar(raster, nullptr, 3, 4, {0, 0, 40, 5}, colors, 100);
    OA_CHECK(log.calls.size() == 2);
    OA_CHECK(same(log.calls[0], fill, 0, 100, 30, 105, 9));
    OA_CHECK(same(log.calls[1], fill, 31, 100, 40, 105, 7));
    log.calls.clear();
    wr::overlay_meter_bar(raster, nullptr, 9, 4, {0, 0, 40, 5}, colors, 0);
    OA_CHECK(log.calls.size() == 1 && same(log.calls[0], fill, 0, 0, 40, 5, 9));
}

void test_cell_outline() {
    auto game = make_game();
    game->camera_x = 64;
    game->camera_y = 32;
    Log log;
    const auto raster = recorder(log);
    wr::overlay_cell_outline(*game, raster, nullptr, 10, 5, 2, 3, 20, 2);
    // x1 = (10 + 8) * 16 - 64 = 224; y1 = 80 - 32 - 10 + 32 = 70.
    OA_CHECK(log.calls.size() == 1);
    OA_CHECK(same(log.calls[0], outline, 224, 70, 256, 118, 0xa2));
    log.calls.clear();
    wr::overlay_cell_outline(*game, raster, nullptr, 10, 5, 2, 3, 20, wr::cell_outline_inset_slot);
    OA_CHECK(same(log.calls[0], outline, 225, 71, 255, 117, 0xa4));
}

void test_rotated_box() {
    auto game = make_game();
    Log log;
    const auto raster = recorder(log);
    const oa::FixedVec3 corners[4] = {
        {-(8 << 16), 0, -(4 << 16)},
        {8 << 16, 0, -(4 << 16)},
        {8 << 16, 0, 4 << 16},
        {-(8 << 16), 0, 4 << 16},
    };
    wr::overlay_rotated_box(*game, raster, nullptr, {100 << 16, 20 << 16, 50 << 16}, corners, {});
    OA_CHECK(log.calls.size() == 4);
    // Unrotated: x = 92/108 + 128, y = (50 -/+ 4) - 10 + 32 (z grows upward on screen).
    OA_CHECK(same(log.calls[0], line, 220, 76, 236, 76, 0xaa));
    OA_CHECK(same(log.calls[1], line, 236, 76, 236, 68, 0xaa));
    OA_CHECK(same(log.calls[3], line, 220, 68, 220, 76, 0xaa));
}

void test_selection_box() {
    auto game = make_game();
    game->camera_x = 64;
    game->camera_y = 32;
    oa::Unit unit{};
    unit.position = {200 << 16, 20 << 16, 100 << 16};
    oa::formats::objects3d::Object root;
    root.vertices = {
        {2 << 16, 0, -(1 << 16)},
        {10 << 16, 0, -(1 << 16)},
        {10 << 16, 0, -(6 << 16)},
        {2 << 16, 0, -(6 << 16)},
    };
    Log log;
    const auto raster = recorder(log);
    wr::overlay_selection_box(*game, raster, nullptr, unit, root);
    OA_CHECK(log.calls.empty());
    game->console_flags = wr::console_flag_selection_boxes;
    wr::overlay_selection_box(*game, raster, nullptr, unit, root);
    // Loaded X and Z are negated: x spans -10..0 and z 0..6 (the zero start).
    // Screen x = 200 - 64 + x + 128, y = 100 - 32 - z - 20 / 2 + 32.
    OA_CHECK(log.calls.size() == 4);
    OA_CHECK(same(log.calls[0], line, 254, 90, 264, 90, 0xaa));
    OA_CHECK(same(log.calls[1], line, 264, 90, 264, 84, 0xaa));
    OA_CHECK(same(log.calls[2], line, 264, 84, 254, 84, 0xaa));
    OA_CHECK(same(log.calls[3], line, 254, 84, 254, 90, 0xaa));

    // An offset root spanning both signs, turned a quarter by the heading word
    // (Unit.heading, the xz pair): the bounds are x -5..5, y -2..8, z -1..7, the
    // corners sit at y -2, and the turn maps (x, z) to (-z, x).
    log.calls.clear();
    root.offset_from_parent = {1 << 16, 3 << 16, -(2 << 16)};
    root.vertices = {
        {4 << 16, -(1 << 16), 3 << 16},
        {-(6 << 16), 5 << 16, 3 << 16},
        {-(6 << 16), -(5 << 16), -(5 << 16)},
    };
    unit.heading = 0x4000;
    wr::overlay_selection_box(*game, raster, nullptr, unit, root);
    // Screen x = 136 + x' + 128, y = 68 - z' - (20 - 2) / 2 + 32.
    OA_CHECK(log.calls.size() == 4);
    OA_CHECK(same(log.calls[0], line, 265, 96, 265, 86, 0xaa));
    OA_CHECK(same(log.calls[1], line, 265, 86, 257, 86, 0xaa));
    OA_CHECK(same(log.calls[2], line, 257, 86, 257, 96, 0xaa));
    OA_CHECK(same(log.calls[3], line, 257, 96, 265, 96, 0xaa));
}

void test_contours() {
    Log log;
    const auto raster = recorder(log);
    const wr::ContourStyle style{16 << 8, 0, 0x20};
    wr::overlay_contour_triangle(
        raster, nullptr, style, {0, 0, 0x5000}, {100, 0, 0x1000}, {0, 100, 0x3000}
    );
    // Sorted: A=(100,0,0x10), B=(0,100,0x30), C=(0,0,0x50); levels 0x50..0x20.
    OA_CHECK(log.calls.size() == 4);
    const auto ramp = [](int32_t level) { return wr::contour_ramp[(level - 0x20 + 0x100) >> 4]; };
    OA_CHECK(same(log.calls[0], line, 0, 0, 0, 0, ramp(0x50)));
    OA_CHECK(same(log.calls[1], line, 25, 0, 0, 50, ramp(0x40)));
    OA_CHECK(same(log.calls[2], line, 50, 0, 0, 100, ramp(0x30)));
    OA_CHECK(same(log.calls[3], line, 75, 0, 50, 50, ramp(0x20)));

    log.calls.clear();
    wr::overlay_contour_triangle(
        raster, nullptr, {0, 0, 0}, {0, 0, 0}, {1, 1, 0x100}, {2, 2, 0x200}
    );
    OA_CHECK(log.calls.empty());

    const int32_t quad[8] = {0, 0, 32, 0, 32, 32, 0, 32};
    const uint8_t flat[4] = {5, 5, 5, 5};
    wr::overlay_contour_quad(raster, nullptr, style, quad, flat);
    OA_CHECK(log.calls.empty());
    const uint8_t slope[4] = {0x00, 0x40, 0x40, 0x00};
    wr::overlay_contour_quad(raster, nullptr, style, quad, slope);
    OA_CHECK(!log.calls.empty());
    for (const auto& call : log.calls) {
        OA_CHECK(call.kind == line);
        OA_CHECK(call.x0 >= 0 && call.x0 <= 32 && call.x1 >= 0 && call.x1 <= 32);
    }
}

void test_display_modes() {
    wr::DisplayMode modes[] = {
        {1024, 768, 8},
        {640, 400, 8},
        {800, 600, 8},
        {640, 480, 8},
        {320, 200, 8},
        {1024, 600, 8},
        {1280, 1024, 8},
    };
    const auto count = wr::sort_display_modes(modes, 7);
    OA_CHECK(count == 5);
    const int32_t expected[5][2] = {{640, 480}, {800, 600}, {1024, 600}, {1024, 768}, {1280, 1024}};
    for (int i = 0; i < 5; ++i)
        OA_CHECK(modes[i].width == expected[i][0] && modes[i].height == expected[i][1]);

    // Kept only from 768 rows: any width at that height or taller stays.
    wr::DisplayMode tall[] = {
        {1024, 768, 8}, {800, 600, 8}, {640, 800, 8}, {1280, 720, 8}, {1280, 1024, 8}
    };
    const auto tall_count = wr::sort_display_modes(tall, 5, wr::tall_minimum_mode_height);
    OA_CHECK(tall_count == 3);
    const int32_t tall_expected[3][2] = {{640, 800}, {1024, 768}, {1280, 1024}};
    for (int i = 0; i < 3; ++i)
        OA_CHECK(tall[i].width == tall_expected[i][0] && tall[i].height == tall_expected[i][1]);

    wr::DisplayMode list[] = {{800, 600, 8}, {640, 480, 8}, {1024, 768, 8}};
    wr::DisplayMode chosen{};
    OA_CHECK(wr::cycle_display_mode(list, 3, 1024, 768, false, chosen));
    OA_CHECK(chosen.width == 640 && chosen.height == 480);
    wr::DisplayMode list2[] = {{800, 600, 8}, {640, 480, 8}, {1024, 768, 8}};
    OA_CHECK(wr::cycle_display_mode(list2, 3, 640, 480, true, chosen));
    OA_CHECK(chosen.width == 1024);
    OA_CHECK(!wr::cycle_display_mode(list2, 3, 1600, 1200, false, chosen));
}

void test_present_binding() {
    std::vector<uint8_t> pixels(64 * 16, 0);
    oa::Surface surface{};
    surface.width = 64;
    surface.height = 16;
    surface.pitch = 64;
    surface.pixels = pixels.data();
    surface.clip = {0, 0, 63, 15};
    const auto raster = wr::present_overlay_raster();
    // Half of {2, 2, 61, 9} and a bar past the clip, in the traffic bar
    // colour, through the present raster.
    const oa::Rect32 half{2, 2, 61, 9};
    raster.rect_outline(raster.user, &surface, half, 0xaf);
    raster.fill_rect(raster.user, &surface, oa::Rect32{2, 2, 31, 9}, 0xaf);
    OA_CHECK(pixels[2 * 64 + 2] == 0xaf && pixels[9 * 64 + 61] == 0xaf);
    OA_CHECK(pixels[5 * 64 + 20] == 0xaf);
    OA_CHECK(pixels[5 * 64 + 50] == 0);
    const oa::Rect32 full{-10, -4, 100, 40};
    raster.rect_outline(raster.user, &surface, full, 0xaf);
    raster.fill_rect(raster.user, &surface, full, 0xaf);
    OA_CHECK(pixels[0] == 0xaf && pixels[15 * 64 + 63] == 0xaf);
}

// The terrain view drawn through the present raster: a plot's own colour and
// a feature's colour (feature - 0x38) fill their cells, edges take UI colour
// 0xD at or under sea level and 0xF above it.
void test_debug_grid_terrain() {
    auto game = make_game();
    constexpr int width = 4, height = 4, pitch = 200;
    game->map_width = width;
    game->map_height = height;
    game->view_cells_width = 2;
    game->offscreen_height = 480;
    game->sea_level = 10;
    game->debug_overlay = wr::debug_view::terrain;
    std::vector<oa::MapPlot> plots(width * height);
    for (auto& plot : plots)
        plot.feature = 0xffff;
    plots[0].ground_unit = 0x33;
    plots[1].feature = 0x40;
    plots[1 * width + 2].height = 20;
    plots[1 * width + 3].height = 20;
    std::vector<uint8_t> pixels(pitch * 100, 0);
    oa::Surface surface{};
    surface.width = pitch;
    surface.height = 100;
    surface.pitch = pitch;
    surface.pixels = pixels.data();
    surface.clip = {0, 0, pitch - 1, 99};
    wr::DebugGridSources sources;
    sources.plots = plots.data();
    wr::overlay_debug_grid(*game, wr::present_overlay_raster(), &surface, sources);
    OA_CHECK(pixels[40 * pitch + 136] == 0x33);
    OA_CHECK(pixels[40 * pitch + 152] == 0x08);
    OA_CHECK(pixels[48 * pitch + 136] == 0xad);
    OA_CHECK(pixels[38 * pitch + 168] == 0xaf);
    // Off (and no contour spacing) draws nothing.
    std::fill(pixels.begin(), pixels.end(), uint8_t{0});
    game->debug_overlay = wr::debug_view::off;
    wr::overlay_debug_grid(*game, wr::present_overlay_raster(), &surface, sources);
    OA_CHECK(std::count(pixels.begin(), pixels.end(), 0) == static_cast<long>(pixels.size()));
}

// A category at 25% of the shown total: a 50-pixel bar in colour category + 1
// left of x = width - 0x5A, inside the frame drawn in colour 0xFF.
void test_profile_bar() {
    auto game = make_game();
    constexpr int pitch = 640, rows = 200, font_height = 10;
    game->profile_times.shown[2] = 25;
    game->profile_times.shown_total = 100;
    std::vector<uint8_t> pixels(pitch * rows, 0);
    oa::Surface surface{};
    surface.width = pitch;
    surface.height = rows;
    surface.pitch = pitch;
    surface.pixels = pixels.data();
    surface.clip = {0, 0, pitch - 1, rows - 1};
    wr::overlay_profile_bar(
        *game, wr::present_overlay_raster(), &surface, pitch, font_height, "Logic", 2
    );
    const int y = font_height * 2 + 0x28 + 5;
    OA_CHECK(pixels[y * pitch + 500] == 3 && pixels[y * pitch + 550] == 3);
    OA_CHECK(pixels[y * pitch + 499] == 0 && pixels[y * pitch + 551] == 0);
    OA_CHECK(pixels[0x26 * pitch + 640 - 0x122] == 0xff);
    OA_CHECK(pixels[(font_height * 9 + 0x29) * pitch + 0x27f] == 0xff);
}

// What the debug grid asked of the raster, one row per call. `at` holds a
// line's or a box's two corners, a polygon's four, a label's place, 1 for the
// grid's own font, or the background of a pair of text colours; `color` is
// the colour drawn, or the text's. grid_skipped asks which colour text skips,
// and grid_random takes a number from the random source.
enum GridKind : uint8_t {
    grid_line,
    grid_box,
    grid_polygon,
    grid_font,
    grid_skipped,
    grid_random,
    grid_colors,
    grid_text
};

struct GridCall {
    GridKind kind{};
    std::array<int32_t, 8> at{};
    int32_t color{};
    std::string_view text{};

    constexpr GridCall(
        GridKind kind_,
        std::array<int32_t, 8> at_ = {},
        int32_t color_ = 0,
        std::string_view text_ = {}
    )
        : kind(kind_), at(at_), color(color_), text(text_) {}
};

struct GridScene {
    const char* name{};
    std::size_t first{};
    std::size_t count{};
};

// clang-format off
// Every call of each scene below, in drawing order.
constexpr GridCall grid_calls[] = {
    // search
    {grid_line, {128, 26, 144, 40}, 0xa4},
    {grid_line, {144, 25, 128, 43}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x34},
    {grid_text, {128, 26}, 0, "G"},
    {grid_line, {136, 48, 136, 34}, 0x00},
    {grid_line, {140, 38, 136, 34}, 0x00},
    {grid_line, {132, 38, 136, 34}, 0x00},
    {grid_line, {144, 25, 160, 36}, 0xae},
    {grid_line, {160, 23, 144, 40}, 0xae},
    {grid_line, {166, 47, 152, 33}, 0xaf},
    {grid_line, {156, 33, 152, 33}, 0xaf},
    {grid_line, {152, 37, 152, 33}, 0xaf},
    {grid_line, {160, 23, 176, 37}, 0xaa},
    {grid_line, {176, 22, 160, 36}, 0xaa},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x35},
    {grid_text, {160, 23}, 0, "G"},
    {grid_line, {182, 31, 168, 31}, 0xaf},
    {grid_line, {172, 27, 168, 31}, 0xaf},
    {grid_line, {172, 35, 168, 31}, 0xaf},
    {grid_line, {198, 16, 184, 30}, 0xa4},
    {grid_line, {184, 26, 184, 30}, 0xa4},
    {grid_line, {188, 30, 184, 30}, 0xa4},
    {grid_line, {192, 24, 208, 44}, 0xa4},
    {grid_line, {208, 26, 192, 41}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x36},
    {grid_text, {192, 24}, 0, "G"},
    {grid_line, {200, 18, 200, 32}, 0xa4},
    {grid_line, {196, 28, 200, 32}, 0xa4},
    {grid_line, {204, 28, 200, 32}, 0xa4},
    {grid_line, {122, 37, 136, 51}, 0xaf},
    {grid_line, {132, 51, 136, 51}, 0xaf},
    {grid_line, {136, 47, 136, 51}, 0xaf},
    {grid_line, {138, 48, 152, 48}, 0xa4},
    {grid_line, {148, 52, 152, 48}, 0xa4},
    {grid_line, {148, 44, 152, 48}, 0xa4},
    {grid_line, {160, 36, 176, 51}, 0xae},
    {grid_line, {176, 37, 160, 54}, 0xae},
    {grid_line, {154, 58, 168, 44}, 0xaf},
    {grid_line, {168, 48, 168, 44}, 0xaf},
    {grid_line, {164, 44, 168, 44}, 0xaf},
    {grid_line, {176, 37, 192, 55}, 0xaa},
    {grid_line, {192, 41, 176, 51}, 0xaa},
    {grid_line, {192, 41, 208, 59}, 0xa4},
    {grid_line, {208, 44, 192, 55}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x37},
    {grid_text, {192, 41}, 0, "G"},
    {grid_line, {128, 60, 144, 75}, 0xaa},
    {grid_line, {144, 58, 128, 77}, 0xaa},
    {grid_line, {166, 66, 152, 66}, 0xaf},
    {grid_line, {156, 62, 152, 66}, 0xaf},
    {grid_line, {156, 70, 152, 66}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x38},
    {grid_text, {160, 54}, 0, "G"},
    {grid_line, {176, 51, 192, 74}, 0xa4},
    {grid_line, {192, 55, 176, 71}, 0xa4},
    {grid_line, {170, 73, 184, 59}, 0xa4},
    {grid_line, {184, 63, 184, 59}, 0xa4},
    {grid_line, {180, 59, 184, 59}, 0xa4},
    {grid_line, {192, 55, 208, 77}, 0xae},
    {grid_line, {208, 59, 192, 74}, 0xae},
    {grid_line, {200, 77, 200, 63}, 0xaf},
    {grid_line, {204, 67, 200, 63}, 0xaf},
    {grid_line, {196, 67, 200, 63}, 0xaf},
    {grid_line, {128, 77, 144, 92}, 0xae},
    {grid_line, {144, 75, 128, 94}, 0xae},
    {grid_line, {144, 75, 160, 91}, 0xa4},
    {grid_line, {160, 73, 144, 92}, 0xa4},
    {grid_line, {168, 67, 168, 81}, 0xa4},
    {grid_line, {164, 77, 168, 81}, 0xa4},
    {grid_line, {172, 77, 168, 81}, 0xa4},
    {grid_line, {192, 74, 208, 94}, 0xaa},
    {grid_line, {208, 77, 192, 92}, 0xaa},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x39},
    {grid_text, {192, 74}, 0, "G"},
    {grid_line, {200, 68, 200, 82}, 0xa4},
    {grid_line, {196, 78, 200, 82}, 0xa4},
    {grid_line, {204, 78, 200, 82}, 0xa4},
    // search with contours
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x3a},
    {grid_text, {128, 23}, 0, "G"},
    {grid_line, {150, 31, 136, 31}, 0x00},
    {grid_line, {140, 27, 136, 31}, 0x00},
    {grid_line, {140, 35, 136, 31}, 0x00},
    {grid_line, {128, 36, 128, 36}, 0x58},
    {grid_line, {128, 36, 128, 36}, 0x58},
    {grid_line, {166, 16, 152, 30}, 0xa4},
    {grid_line, {152, 26, 152, 30}, 0xa4},
    {grid_line, {156, 30, 152, 30}, 0xa4},
    {grid_line, {156, 36, 160, 24}, 0x58},
    {grid_line, {156, 40, 156, 36}, 0x58},
    {grid_line, {122, 58, 136, 44}, 0xaf},
    {grid_line, {136, 48, 136, 44}, 0xaf},
    {grid_line, {132, 44, 136, 44}, 0xaf},
    {grid_line, {128, 36, 128, 36}, 0x58},
    {grid_line, {144, 44, 138, 47}, 0x58},
    {grid_line, {138, 52, 138, 47}, 0x58},
    {grid_line, {128, 36, 128, 36}, 0x58},
    {grid_line, {156, 40, 157, 42}, 0x58},
    {grid_line, {157, 42, 160, 48}, 0x58},
    {grid_line, {148, 52, 146, 49}, 0x58},
    {grid_line, {146, 49, 144, 44}, 0x58},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x3b},
    {grid_text, {128, 54}, 0, "G"},
    {grid_line, {141, 54, 138, 52}, 0x58},
    {grid_line, {144, 56, 141, 54}, 0x58},
    {grid_line, {130, 69, 136, 72}, 0x58},
    {grid_line, {128, 66, 130, 69}, 0x58},
    {grid_line, {138, 73, 152, 59}, 0xa4},
    {grid_line, {152, 63, 152, 59}, 0xa4},
    {grid_line, {148, 59, 152, 59}, 0xa4},
    {grid_line, {148, 52, 146, 54}, 0x58},
    {grid_line, {155, 67, 160, 61}, 0x58},
    {grid_line, {155, 67, 149, 72}, 0x58},
    {grid_line, {144, 56, 146, 54}, 0x58},
    {grid_line, {136, 67, 136, 81}, 0xa4},
    {grid_line, {132, 77, 136, 81}, 0xa4},
    {grid_line, {140, 77, 136, 81}, 0xa4},
    {grid_line, {140, 75, 136, 72}, 0x58},
    {grid_line, {144, 77, 140, 75}, 0x58},
    {grid_line, {149, 72, 146, 75}, 0x58},
    {grid_line, {144, 77, 146, 75}, 0x58},
    // terrain
    {grid_line, {128, 26, 144, 25}, 0xaf},
    {grid_line, {128, 26, 128, 43}, 0xaf},
    {grid_polygon, {128, 26, 144, 25, 144, 40, 128, 43}, 0x33},
    {grid_line, {144, 25, 160, 23}, 0xaf},
    {grid_line, {144, 25, 144, 40}, 0xaf},
    {grid_polygon, {144, 25, 160, 23, 160, 36, 144, 40}, 0x08},
    {grid_line, {160, 23, 176, 22}, 0xaf},
    {grid_line, {160, 23, 160, 36}, 0xaf},
    {grid_polygon, {160, 23, 176, 22, 176, 37, 160, 36}, 0x21},
    {grid_line, {176, 22, 192, 24}, 0xaf},
    {grid_line, {176, 22, 176, 37}, 0xaf},
    {grid_line, {176, 22, 192, 41}, 0xc7},
    {grid_line, {192, 24, 176, 37}, 0xc7},
    {grid_line, {192, 24, 208, 26}, 0xaf},
    {grid_line, {192, 24, 192, 41}, 0xaf},
    {grid_line, {128, 43, 144, 40}, 0xad},
    {grid_line, {128, 43, 128, 60}, 0xad},
    {grid_line, {136, 43, 142, 49}, 0xaf},
    {grid_line, {142, 49, 136, 57}, 0xaf},
    {grid_line, {136, 57, 130, 51}, 0xaf},
    {grid_line, {130, 51, 136, 43}, 0xaf},
    {grid_line, {144, 40, 160, 36}, 0xaf},
    {grid_line, {144, 40, 144, 58}, 0xaf},
    {grid_polygon, {144, 40, 160, 36, 160, 54, 144, 58}, 0xd8},
    {grid_line, {160, 36, 176, 37}, 0xaf},
    {grid_line, {160, 36, 160, 54}, 0xaf},
    {grid_polygon, {160, 36, 176, 37, 176, 51, 160, 54}, 0x44},
    {grid_line, {160, 36, 176, 51}, 0x55},
    {grid_line, {176, 37, 160, 54}, 0x55},
    {grid_line, {168, 38, 174, 44}, 0xaf},
    {grid_line, {174, 44, 168, 50}, 0xaf},
    {grid_line, {168, 50, 162, 45}, 0xaf},
    {grid_line, {162, 45, 168, 38}, 0xaf},
    {grid_line, {176, 37, 192, 41}, 0xaf},
    {grid_line, {176, 37, 176, 51}, 0xaf},
    {grid_line, {192, 41, 208, 44}, 0xaf},
    {grid_line, {192, 41, 192, 55}, 0xaf},
    {grid_line, {128, 60, 144, 58}, 0xad},
    {grid_line, {128, 60, 128, 77}, 0xad},
    {grid_line, {144, 58, 160, 54}, 0xaf},
    {grid_line, {144, 58, 144, 75}, 0xaf},
    {grid_line, {160, 54, 176, 51}, 0xaf},
    {grid_line, {160, 54, 160, 73}, 0xaf},
    {grid_line, {176, 51, 192, 55}, 0xaf},
    {grid_line, {176, 51, 176, 71}, 0xaf},
    {grid_line, {184, 55, 190, 64}, 0xaf},
    {grid_line, {190, 64, 184, 70}, 0xaf},
    {grid_line, {184, 70, 178, 61}, 0xaf},
    {grid_line, {178, 61, 184, 55}, 0xaf},
    {grid_line, {192, 55, 208, 59}, 0xaf},
    {grid_line, {192, 55, 192, 74}, 0xaf},
    {grid_line, {128, 77, 144, 75}, 0xad},
    {grid_line, {128, 77, 128, 94}, 0xad},
    {grid_line, {144, 75, 160, 73}, 0xad},
    {grid_line, {144, 75, 144, 92}, 0xad},
    {grid_line, {160, 73, 176, 71}, 0xaf},
    {grid_line, {160, 73, 160, 91}, 0xaf},
    {grid_line, {176, 71, 192, 74}, 0xaf},
    {grid_line, {176, 71, 176, 90}, 0xaf},
    {grid_line, {192, 74, 208, 77}, 0xaf},
    {grid_line, {192, 74, 192, 92}, 0xaf},
    {grid_polygon, {192, 74, 208, 77, 208, 94, 192, 92}, 0x03},
    // metal
    {grid_line, {128, 26, 144, 25}, 0xaf},
    {grid_line, {128, 26, 128, 43}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 28}, 0, "0"},
    {grid_line, {144, 25, 160, 23}, 0xaf},
    {grid_line, {144, 25, 144, 40}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 27}, 0, "51"},
    {grid_line, {128, 43, 144, 40}, 0xad},
    {grid_line, {128, 43, 128, 60}, 0xad},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 45}, 0, "7"},
    {grid_line, {144, 40, 160, 36}, 0xaf},
    {grid_line, {144, 40, 144, 58}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 42}, 0, "58"},
    {grid_line, {128, 60, 144, 58}, 0xad},
    {grid_line, {128, 60, 128, 77}, 0xad},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 62}, 0, "14"},
    {grid_line, {144, 58, 160, 54}, 0xaf},
    {grid_line, {144, 58, 144, 75}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 60}, 0, "65"},
    {grid_line, {128, 77, 144, 75}, 0xad},
    {grid_line, {128, 77, 128, 94}, 0xad},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 79}, 0, "21"},
    {grid_line, {144, 75, 160, 73}, 0xad},
    {grid_line, {144, 75, 144, 92}, 0xad},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 77}, 0, "72"},
    // sight
    {grid_line, {128, 26, 144, 25}, 0xa0},
    {grid_line, {128, 26, 128, 43}, 0xa0},
    {grid_line, {144, 25, 160, 23}, 0xa0},
    {grid_line, {144, 25, 144, 40}, 0xa0},
    {grid_line, {160, 23, 176, 22}, 0xa0},
    {grid_line, {160, 23, 160, 36}, 0xa0},
    {grid_box, {155, 18, 165, 28}, 0xaf},
    {grid_line, {176, 22, 192, 24}, 0xa0},
    {grid_line, {176, 22, 176, 37}, 0xa0},
    {grid_box, {171, 17, 181, 27}, 0xaf},
    {grid_line, {192, 24, 208, 26}, 0xa0},
    {grid_line, {192, 24, 192, 41}, 0xa0},
    {grid_box, {187, 19, 197, 29}, 0xaf},
    {grid_line, {128, 43, 144, 40}, 0xa0},
    {grid_line, {128, 43, 128, 60}, 0xa0},
    {grid_line, {144, 40, 160, 36}, 0xa0},
    {grid_line, {144, 40, 144, 58}, 0xa0},
    {grid_line, {160, 36, 176, 37}, 0xa0},
    {grid_line, {160, 36, 160, 54}, 0xa0},
    {grid_box, {155, 31, 165, 41}, 0xaf},
    {grid_line, {176, 37, 192, 41}, 0xa0},
    {grid_line, {176, 37, 176, 51}, 0xa0},
    {grid_box, {171, 32, 181, 42}, 0xaf},
    {grid_line, {192, 41, 208, 44}, 0xa0},
    {grid_line, {192, 41, 192, 55}, 0xa0},
    {grid_box, {187, 36, 197, 46}, 0xaf},
    {grid_line, {128, 60, 144, 58}, 0xa0},
    {grid_line, {128, 60, 128, 77}, 0xa0},
    {grid_box, {123, 55, 133, 65}, 0xaf},
    {grid_line, {144, 58, 160, 54}, 0xa0},
    {grid_line, {144, 58, 144, 75}, 0xa0},
    {grid_box, {139, 53, 149, 63}, 0xaf},
    {grid_line, {160, 54, 176, 51}, 0xa0},
    {grid_line, {160, 54, 160, 73}, 0xa0},
    {grid_line, {176, 51, 192, 55}, 0xa0},
    {grid_line, {176, 51, 176, 71}, 0xa0},
    {grid_line, {192, 55, 208, 59}, 0xa0},
    {grid_line, {192, 55, 192, 74}, 0xa0},
    {grid_line, {128, 77, 144, 75}, 0xa0},
    {grid_line, {128, 77, 128, 94}, 0xa0},
    {grid_box, {123, 72, 133, 82}, 0xaf},
    {grid_line, {144, 75, 160, 73}, 0xa0},
    {grid_line, {144, 75, 144, 92}, 0xa0},
    {grid_box, {139, 70, 149, 80}, 0xaf},
    {grid_line, {160, 73, 176, 71}, 0xa0},
    {grid_line, {160, 73, 160, 91}, 0xa0},
    {grid_line, {176, 71, 192, 74}, 0xa0},
    {grid_line, {176, 71, 176, 90}, 0xa0},
    {grid_line, {192, 74, 208, 77}, 0xa0},
    {grid_line, {192, 74, 192, 92}, 0xa0},
    // terrain with contours
    {grid_line, {128, 23, 144, 22}, 0xaf},
    {grid_line, {128, 23, 128, 36}, 0xaf},
    {grid_polygon, {128, 23, 144, 22, 144, 37, 128, 36}, 0x21},
    {grid_line, {130, 25, 136, 22}, 0x58},
    {grid_line, {128, 25, 130, 25}, 0x58},
    {grid_line, {144, 22, 160, 24}, 0xaf},
    {grid_line, {144, 22, 144, 37}, 0xaf},
    {grid_line, {144, 22, 160, 41}, 0xc7},
    {grid_line, {160, 24, 144, 37}, 0xc7},
    {grid_line, {148, 22, 148, 26}, 0x58},
    {grid_line, {150, 38, 150, 32}, 0x58},
    {grid_line, {150, 32, 148, 26}, 0x58},
    {grid_line, {128, 36, 144, 37}, 0xaf},
    {grid_line, {128, 36, 128, 54}, 0xaf},
    {grid_polygon, {128, 36, 144, 37, 144, 51, 128, 54}, 0x44},
    {grid_line, {128, 36, 144, 51}, 0x55},
    {grid_line, {144, 37, 128, 54}, 0x55},
    {grid_line, {136, 38, 142, 44}, 0xaf},
    {grid_line, {142, 44, 136, 50}, 0xaf},
    {grid_line, {136, 50, 130, 45}, 0xaf},
    {grid_line, {130, 45, 136, 38}, 0xaf},
    {grid_line, {144, 37, 160, 41}, 0xaf},
    {grid_line, {144, 37, 144, 51}, 0xaf},
    {grid_line, {150, 38, 153, 45}, 0x58},
    {grid_line, {153, 45, 156, 50}, 0x58},
    {grid_line, {158, 54, 156, 50}, 0x58},
    {grid_line, {128, 54, 144, 51}, 0xaf},
    {grid_line, {128, 54, 128, 73}, 0xaf},
    {grid_line, {144, 68, 138, 65}, 0x58},
    {grid_line, {135, 63, 138, 65}, 0x58},
    {grid_line, {128, 57, 135, 63}, 0x58},
    {grid_line, {144, 51, 160, 55}, 0xaf},
    {grid_line, {144, 51, 144, 71}, 0xaf},
    {grid_line, {152, 55, 158, 64}, 0xaf},
    {grid_line, {158, 64, 152, 70}, 0xaf},
    {grid_line, {152, 70, 146, 61}, 0xaf},
    {grid_line, {146, 61, 152, 55}, 0xaf},
    {grid_line, {158, 54, 151, 62}, 0x58},
    {grid_line, {144, 68, 151, 62}, 0x58},
    {grid_line, {128, 73, 144, 71}, 0xaf},
    {grid_line, {128, 73, 128, 91}, 0xaf},
    {grid_line, {130, 88, 136, 90}, 0x58},
    {grid_line, {128, 86, 130, 88}, 0x58},
    {grid_line, {144, 71, 160, 74}, 0xaf},
    {grid_line, {144, 71, 144, 90}, 0xaf},
    {grid_line, {154, 85, 160, 78}, 0x58},
    {grid_line, {154, 85, 148, 90}, 0x58},
    // metal with contours
    {grid_line, {128, 23, 144, 22}, 0xaf},
    {grid_line, {128, 23, 128, 36}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 25}, 0, "102"},
    {grid_line, {130, 25, 136, 22}, 0x58},
    {grid_line, {128, 25, 130, 25}, 0x58},
    {grid_line, {144, 22, 160, 24}, 0xaf},
    {grid_line, {144, 22, 144, 37}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 24}, 0, "153"},
    {grid_line, {148, 22, 148, 26}, 0x58},
    {grid_line, {150, 38, 150, 32}, 0x58},
    {grid_line, {150, 32, 148, 26}, 0x58},
    {grid_line, {128, 36, 144, 37}, 0xaf},
    {grid_line, {128, 36, 128, 54}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 38}, 0, "109"},
    {grid_line, {144, 37, 160, 41}, 0xaf},
    {grid_line, {144, 37, 144, 51}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 39}, 0, "160"},
    {grid_line, {150, 38, 153, 45}, 0x58},
    {grid_line, {153, 45, 156, 50}, 0x58},
    {grid_line, {158, 54, 156, 50}, 0x58},
    {grid_line, {128, 54, 144, 51}, 0xaf},
    {grid_line, {128, 54, 128, 73}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 56}, 0, "116"},
    {grid_line, {144, 68, 138, 65}, 0x58},
    {grid_line, {135, 63, 138, 65}, 0x58},
    {grid_line, {128, 57, 135, 63}, 0x58},
    {grid_line, {144, 51, 160, 55}, 0xaf},
    {grid_line, {144, 51, 144, 71}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 53}, 0, "167"},
    {grid_line, {158, 54, 151, 62}, 0x58},
    {grid_line, {144, 68, 151, 62}, 0x58},
    {grid_line, {128, 73, 144, 71}, 0xaf},
    {grid_line, {128, 73, 128, 91}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {130, 75}, 0, "123"},
    {grid_line, {130, 88, 136, 90}, 0x58},
    {grid_line, {128, 86, 130, 88}, 0x58},
    {grid_line, {144, 71, 160, 74}, 0xaf},
    {grid_line, {144, 71, 144, 90}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_colors, {31}, 0xaf},
    {grid_text, {146, 73}, 0, "174"},
    {grid_line, {154, 85, 160, 78}, 0x58},
    {grid_line, {154, 85, 148, 90}, 0x58},
    // sight with contours
    {grid_line, {128, 23, 144, 22}, 0xa0},
    {grid_line, {128, 23, 128, 36}, 0xa0},
    {grid_box, {123, 18, 133, 28}, 0xaf},
    {grid_line, {130, 25, 136, 22}, 0x58},
    {grid_line, {128, 25, 130, 25}, 0x58},
    {grid_line, {144, 22, 160, 24}, 0xa0},
    {grid_line, {144, 22, 144, 37}, 0xa0},
    {grid_box, {139, 17, 149, 27}, 0xaf},
    {grid_line, {148, 22, 148, 26}, 0x58},
    {grid_line, {150, 38, 150, 32}, 0x58},
    {grid_line, {150, 32, 148, 26}, 0x58},
    {grid_line, {128, 36, 144, 37}, 0xa0},
    {grid_line, {128, 36, 128, 54}, 0xa0},
    {grid_box, {123, 31, 133, 41}, 0xaf},
    {grid_line, {144, 37, 160, 41}, 0xa0},
    {grid_line, {144, 37, 144, 51}, 0xa0},
    {grid_box, {139, 32, 149, 42}, 0xaf},
    {grid_line, {150, 38, 153, 45}, 0x58},
    {grid_line, {153, 45, 156, 50}, 0x58},
    {grid_line, {158, 54, 156, 50}, 0x58},
    {grid_line, {128, 54, 144, 51}, 0xa0},
    {grid_line, {128, 54, 128, 73}, 0xa0},
    {grid_line, {144, 68, 138, 65}, 0x58},
    {grid_line, {135, 63, 138, 65}, 0x58},
    {grid_line, {128, 57, 135, 63}, 0x58},
    {grid_line, {144, 51, 160, 55}, 0xa0},
    {grid_line, {144, 51, 144, 71}, 0xa0},
    {grid_line, {158, 54, 151, 62}, 0x58},
    {grid_line, {144, 68, 151, 62}, 0x58},
    {grid_line, {128, 73, 144, 71}, 0xa0},
    {grid_line, {128, 73, 128, 91}, 0xa0},
    {grid_line, {130, 88, 136, 90}, 0x58},
    {grid_line, {128, 86, 130, 88}, 0x58},
    {grid_line, {144, 71, 160, 74}, 0xa0},
    {grid_line, {144, 71, 144, 90}, 0xa0},
    {grid_line, {154, 85, 160, 78}, 0x58},
    {grid_line, {154, 85, 148, 90}, 0x58},
    // contours
    {grid_line, {130, 25, 136, 22}, 0x58},
    {grid_line, {128, 25, 130, 25}, 0x58},
    {grid_line, {148, 22, 148, 26}, 0x58},
    {grid_line, {150, 38, 150, 32}, 0x58},
    {grid_line, {150, 32, 148, 26}, 0x58},
    {grid_line, {150, 38, 153, 45}, 0x58},
    {grid_line, {153, 45, 156, 50}, 0x58},
    {grid_line, {158, 54, 156, 50}, 0x58},
    {grid_line, {144, 68, 138, 65}, 0x58},
    {grid_line, {135, 63, 138, 65}, 0x58},
    {grid_line, {128, 57, 135, 63}, 0x58},
    {grid_line, {158, 54, 151, 62}, 0x58},
    {grid_line, {144, 68, 151, 62}, 0x58},
    {grid_line, {130, 88, 136, 90}, 0x58},
    {grid_line, {128, 86, 130, 88}, 0x58},
    {grid_line, {154, 85, 160, 78}, 0x58},
    {grid_line, {154, 85, 148, 90}, 0x58},
    // nothing
    // camera left of the map
    {grid_line, {168, 26, 184, 25}, 0xaf},
    {grid_line, {168, 26, 168, 43}, 0xaf},
    {grid_polygon, {168, 26, 184, 25, 184, 40, 168, 43}, 0x33},
    {grid_line, {184, 25, 200, 23}, 0xaf},
    {grid_line, {184, 25, 184, 40}, 0xaf},
    {grid_polygon, {184, 25, 200, 23, 200, 36, 184, 40}, 0x08},
    {grid_line, {200, 23, 216, 22}, 0xaf},
    {grid_line, {200, 23, 200, 36}, 0xaf},
    {grid_polygon, {200, 23, 216, 22, 216, 37, 200, 36}, 0x21},
    {grid_line, {168, 43, 184, 40}, 0xad},
    {grid_line, {168, 43, 168, 60}, 0xad},
    {grid_line, {176, 43, 182, 49}, 0xaf},
    {grid_line, {182, 49, 176, 57}, 0xaf},
    {grid_line, {176, 57, 170, 51}, 0xaf},
    {grid_line, {170, 51, 176, 43}, 0xaf},
    {grid_line, {184, 40, 200, 36}, 0xaf},
    {grid_line, {184, 40, 184, 58}, 0xaf},
    {grid_polygon, {184, 40, 200, 36, 200, 54, 184, 58}, 0xd8},
    {grid_line, {200, 36, 216, 37}, 0xaf},
    {grid_line, {200, 36, 200, 54}, 0xaf},
    {grid_polygon, {200, 36, 216, 37, 216, 51, 200, 54}, 0x44},
    {grid_line, {200, 36, 216, 51}, 0x55},
    {grid_line, {216, 37, 200, 54}, 0x55},
    {grid_line, {208, 38, 214, 44}, 0xaf},
    {grid_line, {214, 44, 208, 50}, 0xaf},
    {grid_line, {208, 50, 202, 45}, 0xaf},
    {grid_line, {202, 45, 208, 38}, 0xaf},
    {grid_line, {168, 60, 184, 58}, 0xad},
    {grid_line, {168, 60, 168, 77}, 0xad},
    {grid_line, {184, 58, 200, 54}, 0xaf},
    {grid_line, {184, 58, 184, 75}, 0xaf},
    {grid_line, {200, 54, 216, 51}, 0xaf},
    {grid_line, {200, 54, 200, 73}, 0xaf},
    {grid_line, {168, 77, 184, 75}, 0xad},
    {grid_line, {168, 77, 168, 94}, 0xad},
    {grid_line, {184, 75, 200, 73}, 0xad},
    {grid_line, {184, 75, 184, 92}, 0xad},
    {grid_line, {200, 73, 216, 71}, 0xaf},
    {grid_line, {200, 73, 200, 91}, 0xaf},
    // camera above the map
    {grid_line, {128, 66, 144, 65}, 0xaf},
    {grid_line, {128, 66, 128, 83}, 0xaf},
    {grid_polygon, {128, 66, 144, 65, 144, 80, 128, 83}, 0x33},
    {grid_line, {144, 65, 160, 63}, 0xaf},
    {grid_line, {144, 65, 144, 80}, 0xaf},
    {grid_polygon, {144, 65, 160, 63, 160, 76, 144, 80}, 0x08},
    {grid_line, {160, 63, 176, 62}, 0xaf},
    {grid_line, {160, 63, 160, 76}, 0xaf},
    {grid_polygon, {160, 63, 176, 62, 176, 77, 160, 76}, 0x21},
    {grid_line, {176, 62, 192, 64}, 0xaf},
    {grid_line, {176, 62, 176, 77}, 0xaf},
    {grid_line, {176, 62, 192, 81}, 0xc7},
    {grid_line, {192, 64, 176, 77}, 0xc7},
    {grid_line, {192, 64, 208, 66}, 0xaf},
    {grid_line, {192, 64, 192, 81}, 0xaf},
    {grid_line, {128, 83, 144, 80}, 0xad},
    {grid_line, {128, 83, 128, 100}, 0xad},
    {grid_line, {136, 83, 142, 89}, 0xaf},
    {grid_line, {142, 89, 136, 97}, 0xaf},
    {grid_line, {136, 97, 130, 91}, 0xaf},
    {grid_line, {130, 91, 136, 83}, 0xaf},
    {grid_line, {144, 80, 160, 76}, 0xaf},
    {grid_line, {144, 80, 144, 98}, 0xaf},
    {grid_polygon, {144, 80, 160, 76, 160, 94, 144, 98}, 0xd8},
    {grid_line, {160, 76, 176, 77}, 0xaf},
    {grid_line, {160, 76, 160, 94}, 0xaf},
    {grid_polygon, {160, 76, 176, 77, 176, 91, 160, 94}, 0x44},
    {grid_line, {160, 76, 176, 91}, 0x55},
    {grid_line, {176, 77, 160, 94}, 0x55},
    {grid_line, {168, 78, 174, 84}, 0xaf},
    {grid_line, {174, 84, 168, 90}, 0xaf},
    {grid_line, {168, 90, 162, 85}, 0xaf},
    {grid_line, {162, 85, 168, 78}, 0xaf},
    {grid_line, {176, 77, 192, 81}, 0xaf},
    {grid_line, {176, 77, 176, 91}, 0xaf},
    {grid_line, {192, 81, 208, 84}, 0xaf},
    {grid_line, {192, 81, 192, 95}, 0xaf},
    {grid_line, {128, 100, 144, 98}, 0xad},
    {grid_line, {128, 100, 128, 117}, 0xad},
    {grid_line, {144, 98, 160, 94}, 0xaf},
    {grid_line, {144, 98, 144, 115}, 0xaf},
    {grid_line, {160, 94, 176, 91}, 0xaf},
    {grid_line, {160, 94, 160, 113}, 0xaf},
    {grid_line, {176, 91, 192, 95}, 0xaf},
    {grid_line, {176, 91, 176, 111}, 0xaf},
    {grid_line, {184, 95, 190, 104}, 0xaf},
    {grid_line, {190, 104, 184, 110}, 0xaf},
    {grid_line, {184, 110, 178, 101}, 0xaf},
    {grid_line, {178, 101, 184, 95}, 0xaf},
    {grid_line, {192, 95, 208, 99}, 0xaf},
    {grid_line, {192, 95, 192, 114}, 0xaf},
    {grid_line, {128, 117, 144, 115}, 0xad},
    {grid_line, {128, 117, 128, 134}, 0xad},
    {grid_line, {144, 115, 160, 113}, 0xad},
    {grid_line, {144, 115, 144, 132}, 0xad},
    {grid_line, {160, 113, 176, 111}, 0xaf},
    {grid_line, {160, 113, 160, 131}, 0xaf},
    {grid_line, {176, 111, 192, 114}, 0xaf},
    {grid_line, {176, 111, 176, 130}, 0xaf},
    {grid_line, {192, 114, 208, 117}, 0xaf},
    {grid_line, {192, 114, 192, 132}, 0xaf},
    {grid_polygon, {192, 114, 208, 117, 208, 134, 192, 132}, 0x03},
    // camera left of and above the map
    {grid_line, {168, 50, 184, 49}, 0xaf},
    {grid_line, {168, 50, 168, 67}, 0xaf},
    {grid_polygon, {168, 50, 184, 49, 184, 64, 168, 67}, 0x33},
    {grid_line, {184, 64, 184, 64}, 0x58},
    {grid_line, {184, 64, 184, 64}, 0x58},
    {grid_line, {184, 49, 200, 47}, 0xaf},
    {grid_line, {184, 49, 184, 64}, 0xaf},
    {grid_polygon, {184, 49, 200, 47, 200, 60, 184, 64}, 0x08},
    {grid_line, {188, 52, 192, 48}, 0x58},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {188, 52, 184, 64}, 0x58},
    {grid_line, {200, 47, 216, 46}, 0xaf},
    {grid_line, {200, 47, 200, 60}, 0xaf},
    {grid_polygon, {200, 47, 216, 46, 216, 61, 200, 60}, 0x21},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {168, 67, 184, 64}, 0xad},
    {grid_line, {168, 67, 168, 84}, 0xad},
    {grid_line, {176, 67, 182, 73}, 0xaf},
    {grid_line, {182, 73, 176, 81}, 0xaf},
    {grid_line, {176, 81, 170, 75}, 0xaf},
    {grid_line, {170, 75, 176, 67}, 0xaf},
    {grid_line, {184, 64, 184, 64}, 0x58},
    {grid_line, {184, 64, 184, 64}, 0x58},
    {grid_line, {184, 64, 200, 60}, 0xaf},
    {grid_line, {184, 64, 184, 82}, 0xaf},
    {grid_polygon, {184, 64, 200, 60, 200, 78, 184, 82}, 0xd8},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {192, 80, 189, 74}, 0x58},
    {grid_line, {189, 74, 184, 64}, 0x58},
    {grid_line, {200, 60, 216, 61}, 0xaf},
    {grid_line, {200, 60, 200, 78}, 0xaf},
    {grid_polygon, {200, 60, 216, 61, 216, 75, 200, 78}, 0x44},
    {grid_line, {200, 60, 216, 75}, 0x55},
    {grid_line, {216, 61, 200, 78}, 0x55},
    {grid_line, {208, 62, 214, 68}, 0xaf},
    {grid_line, {214, 68, 208, 74}, 0xaf},
    {grid_line, {208, 74, 202, 69}, 0xaf},
    {grid_line, {202, 69, 208, 62}, 0xaf},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {216, 68, 210, 71}, 0x58},
    {grid_line, {210, 76, 210, 71}, 0x58},
    {grid_line, {200, 60, 200, 60}, 0x58},
    {grid_line, {168, 84, 184, 82}, 0xad},
    {grid_line, {168, 84, 168, 101}, 0xad},
    {grid_line, {176, 100, 173, 95}, 0x6a},
    {grid_line, {173, 95, 168, 84}, 0x6a},
    {grid_line, {184, 82, 200, 78}, 0xaf},
    {grid_line, {184, 82, 184, 99}, 0xaf},
    {grid_line, {192, 80, 194, 85}, 0x58},
    {grid_line, {200, 90, 194, 85}, 0x58},
    {grid_line, {200, 78, 216, 75}, 0xaf},
    {grid_line, {200, 78, 200, 97}, 0xaf},
    {grid_line, {213, 78, 210, 76}, 0x58},
    {grid_line, {216, 80, 213, 78}, 0x58},
    {grid_line, {202, 93, 208, 96}, 0x58},
    {grid_line, {200, 90, 202, 93}, 0x58},
    {grid_line, {168, 101, 184, 99}, 0xad},
    {grid_line, {168, 101, 168, 118}, 0xad},
    {grid_line, {176, 100, 178, 105}, 0x6a},
    {grid_line, {178, 105, 184, 116}, 0x6a},
    {grid_line, {184, 116, 184, 116}, 0x6a},
    {grid_line, {184, 99, 200, 97}, 0xad},
    {grid_line, {184, 99, 184, 116}, 0xad},
    {grid_line, {200, 97, 216, 95}, 0xaf},
    {grid_line, {200, 97, 200, 115}, 0xaf},
    {grid_line, {212, 99, 208, 96}, 0x58},
    {grid_line, {216, 101, 212, 99}, 0x58},
    // camera at the map's edge
    {grid_line, {124, 14, 140, 18}, 0xaf},
    {grid_line, {124, 14, 124, 34}, 0xaf},
    {grid_line, {132, 18, 138, 27}, 0xaf},
    {grid_line, {138, 27, 132, 33}, 0xaf},
    {grid_line, {132, 33, 126, 24}, 0xaf},
    {grid_line, {126, 24, 132, 18}, 0xaf},
    {grid_line, {140, 18, 156, 22}, 0xaf},
    {grid_line, {140, 18, 140, 37}, 0xaf},
    {grid_line, {124, 34, 140, 37}, 0xaf},
    {grid_line, {124, 34, 124, 53}, 0xaf},
    {grid_line, {140, 37, 156, 40}, 0xaf},
    {grid_line, {140, 37, 140, 55}, 0xaf},
    {grid_polygon, {140, 37, 156, 40, 156, 57, 140, 55}, 0x03},
    // rows to the first below the screen
    {grid_line, {128, 26, 144, 25}, 0xaf},
    {grid_line, {128, 26, 128, 43}, 0xaf},
    {grid_polygon, {128, 26, 144, 25, 144, 40, 128, 43}, 0x33},
    {grid_line, {144, 25, 160, 23}, 0xaf},
    {grid_line, {144, 25, 144, 40}, 0xaf},
    {grid_polygon, {144, 25, 160, 23, 160, 36, 144, 40}, 0x08},
    {grid_line, {160, 23, 176, 22}, 0xaf},
    {grid_line, {160, 23, 160, 36}, 0xaf},
    {grid_polygon, {160, 23, 176, 22, 176, 37, 160, 36}, 0x21},
    {grid_line, {176, 22, 192, 24}, 0xaf},
    {grid_line, {176, 22, 176, 37}, 0xaf},
    {grid_line, {176, 22, 192, 41}, 0xc7},
    {grid_line, {192, 24, 176, 37}, 0xc7},
    {grid_line, {192, 24, 208, 26}, 0xaf},
    {grid_line, {192, 24, 192, 41}, 0xaf},
    {grid_line, {128, 43, 144, 40}, 0xad},
    {grid_line, {128, 43, 128, 60}, 0xad},
    {grid_line, {136, 43, 142, 49}, 0xaf},
    {grid_line, {142, 49, 136, 57}, 0xaf},
    {grid_line, {136, 57, 130, 51}, 0xaf},
    {grid_line, {130, 51, 136, 43}, 0xaf},
    {grid_line, {144, 40, 160, 36}, 0xaf},
    {grid_line, {144, 40, 144, 58}, 0xaf},
    {grid_polygon, {144, 40, 160, 36, 160, 54, 144, 58}, 0xd8},
    {grid_line, {160, 36, 176, 37}, 0xaf},
    {grid_line, {160, 36, 160, 54}, 0xaf},
    {grid_polygon, {160, 36, 176, 37, 176, 51, 160, 54}, 0x44},
    {grid_line, {160, 36, 176, 51}, 0x55},
    {grid_line, {176, 37, 160, 54}, 0x55},
    {grid_line, {168, 38, 174, 44}, 0xaf},
    {grid_line, {174, 44, 168, 50}, 0xaf},
    {grid_line, {168, 50, 162, 45}, 0xaf},
    {grid_line, {162, 45, 168, 38}, 0xaf},
    {grid_line, {176, 37, 192, 41}, 0xaf},
    {grid_line, {176, 37, 176, 51}, 0xaf},
    {grid_line, {192, 41, 208, 44}, 0xaf},
    {grid_line, {192, 41, 192, 55}, 0xaf},
    // search rows to the first below the screen
    {grid_line, {128, 26, 144, 40}, 0xa4},
    {grid_line, {144, 25, 128, 43}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x34},
    {grid_text, {128, 26}, 0, "G"},
    {grid_line, {136, 48, 136, 34}, 0x00},
    {grid_line, {140, 38, 136, 34}, 0x00},
    {grid_line, {132, 38, 136, 34}, 0x00},
    {grid_line, {144, 25, 160, 36}, 0xae},
    {grid_line, {160, 23, 144, 40}, 0xae},
    {grid_line, {166, 47, 152, 33}, 0xaf},
    {grid_line, {156, 33, 152, 33}, 0xaf},
    {grid_line, {152, 37, 152, 33}, 0xaf},
    {grid_line, {160, 23, 176, 37}, 0xaa},
    {grid_line, {176, 22, 160, 36}, 0xaa},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x35},
    {grid_text, {160, 23}, 0, "G"},
    {grid_line, {182, 31, 168, 31}, 0xaf},
    {grid_line, {172, 27, 168, 31}, 0xaf},
    {grid_line, {172, 35, 168, 31}, 0xaf},
    {grid_line, {198, 16, 184, 30}, 0xa4},
    {grid_line, {184, 26, 184, 30}, 0xa4},
    {grid_line, {188, 30, 184, 30}, 0xa4},
    {grid_line, {192, 24, 208, 44}, 0xa4},
    {grid_line, {208, 26, 192, 41}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x36},
    {grid_text, {192, 24}, 0, "G"},
    {grid_line, {200, 18, 200, 32}, 0xa4},
    {grid_line, {196, 28, 200, 32}, 0xa4},
    {grid_line, {204, 28, 200, 32}, 0xa4},
    {grid_line, {122, 37, 136, 51}, 0xaf},
    {grid_line, {132, 51, 136, 51}, 0xaf},
    {grid_line, {136, 47, 136, 51}, 0xaf},
    {grid_line, {138, 48, 152, 48}, 0xa4},
    {grid_line, {148, 52, 152, 48}, 0xa4},
    {grid_line, {148, 44, 152, 48}, 0xa4},
    {grid_line, {160, 36, 176, 51}, 0xae},
    {grid_line, {176, 37, 160, 54}, 0xae},
    {grid_line, {154, 58, 168, 44}, 0xaf},
    {grid_line, {168, 48, 168, 44}, 0xaf},
    {grid_line, {164, 44, 168, 44}, 0xaf},
    {grid_line, {176, 37, 192, 55}, 0xaa},
    {grid_line, {192, 41, 176, 51}, 0xaa},
    {grid_line, {192, 41, 208, 59}, 0xa4},
    {grid_line, {208, 44, 192, 55}, 0xa4},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x37},
    {grid_text, {192, 41}, 0, "G"},
    // projected
    {grid_line, {234, 18, 238, 46}, 0xaf},
    {grid_line, {234, 18, 186, 20}, 0xaf},
    {grid_polygon, {234, 18, 238, 46, 190, 44, 186, 20}, 0x08},
    {grid_line, {223, 25, 236, 32}, 0x58},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {223, 25, 186, 20}, 0x58},
    {grid_line, {186, 20, 190, 44}, 0xaf},
    {grid_line, {186, 20, 138, 28}, 0xaf},
    {grid_polygon, {186, 20, 190, 44, 142, 52, 138, 28}, 0xd8},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {140, 40, 155, 33}, 0x58},
    {grid_line, {155, 33, 186, 20}, 0x58},
    {grid_line, {190, 44, 194, 78}, 0xaf},
    {grid_line, {190, 44, 142, 52}, 0xaf},
    {grid_polygon, {190, 44, 194, 78, 146, 78, 142, 52}, 0x44},
    {grid_line, {190, 44, 146, 78}, 0x55},
    {grid_line, {194, 78, 142, 52}, 0x55},
    {grid_line, {192, 63, 168, 78}, 0xaf},
    {grid_line, {168, 78, 144, 63}, 0xaf},
    {grid_line, {144, 63, 168, 48}, 0xaf},
    {grid_line, {168, 48, 192, 63}, 0xaf},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {170, 78, 160, 68}, 0x58},
    {grid_line, {144, 69, 160, 68}, 0x58},
    {grid_line, {190, 44, 190, 44}, 0x58},
    {grid_line, {194, 78, 198, 118}, 0xaf},
    {grid_line, {194, 78, 146, 78}, 0xaf},
    {grid_line, {197, 108, 189, 111}, 0x58},
    {grid_line, {189, 111, 174, 118}, 0x58},
    {grid_line, {147, 88, 154, 84}, 0x58},
    {grid_line, {154, 84, 170, 78}, 0x58},
    {grid_line, {134, 0, 138, 28}, 0xad},
    {grid_line, {134, 0, 86, 6}, 0xad},
    {grid_line, {88, 20, 103, 13}, 0x6a},
    {grid_line, {103, 13, 134, 0}, 0x6a},
    {grid_line, {138, 28, 142, 52}, 0xaf},
    {grid_line, {138, 28, 90, 34}, 0xaf},
    {grid_line, {140, 40, 124, 46}, 0x58},
    {grid_line, {110, 58, 124, 46}, 0x58},
    {grid_line, {142, 52, 146, 78}, 0xaf},
    {grid_line, {142, 52, 94, 62}, 0xaf},
    {grid_line, {138, 75, 144, 69}, 0x58},
    {grid_line, {134, 81, 138, 75}, 0x58},
    {grid_line, {103, 65, 96, 76}, 0x58},
    {grid_line, {110, 58, 103, 65}, 0x58},
    {grid_line, {146, 78, 150, 118}, 0xaf},
    {grid_line, {146, 78, 98, 90}, 0xaf},
    {grid_line, {148, 100, 124, 123}, 0xaf},
    {grid_line, {124, 123, 100, 107}, 0xaf},
    {grid_line, {100, 107, 124, 84}, 0xaf},
    {grid_line, {124, 84, 148, 100}, 0xaf},
    {grid_line, {147, 88, 140, 84}, 0x58},
    {grid_line, {115, 113, 134, 121}, 0x58},
    {grid_line, {115, 113, 99, 102}, 0x58},
    {grid_line, {134, 81, 140, 84}, 0x58},
    // projected search
    {grid_line, {234, 18, 190, 44}, 0xae},
    {grid_line, {238, 46, 186, 20}, 0xae},
    {grid_line, {256, 40, 242, 26}, 0xaf},
    {grid_line, {246, 26, 242, 26}, 0xaf},
    {grid_line, {242, 30, 242, 26}, 0xaf},
    {grid_line, {180, 28, 194, 28}, 0xa4},
    {grid_line, {190, 32, 194, 28}, 0xa4},
    {grid_line, {190, 24, 194, 28}, 0xa4},
    {grid_line, {190, 44, 146, 78}, 0xae},
    {grid_line, {194, 78, 142, 52}, 0xae},
    {grid_line, {184, 66, 198, 52}, 0xaf},
    {grid_line, {198, 56, 198, 52}, 0xaf},
    {grid_line, {194, 52, 198, 52}, 0xaf},
    {grid_line, {194, 78, 150, 118}, 0xaa},
    {grid_line, {198, 118, 146, 78}, 0xaa},
    {grid_line, {134, 0, 90, 34}, 0xaa},
    {grid_line, {138, 28, 86, 6}, 0xaa},
    {grid_line, {160, 36, 146, 36}, 0xaf},
    {grid_line, {150, 32, 146, 36}, 0xaf},
    {grid_line, {150, 40, 146, 36}, 0xaf},
    {grid_font, {1}},
    {grid_skipped},
    {grid_random},
    {grid_colors, {31}, 0x34},
    {grid_text, {142, 52}, 0, "G"},
    {grid_line, {146, 78, 102, 128}, 0xa4},
    {grid_line, {150, 118, 98, 90}, 0xa4},
    {grid_line, {140, 100, 154, 86}, 0xa4},
    {grid_line, {154, 90, 154, 86}, 0xa4},
    {grid_line, {150, 86, 154, 86}, 0xa4},
    // projected on the screen
    {grid_line, {234, 18, 238, 46}, 0xa0},
    {grid_line, {234, 18, 186, 20}, 0xa0},
    {grid_line, {238, 46, 242, 76}, 0xa0},
    {grid_line, {238, 46, 190, 44}, 0xa0},
    {grid_box, {233, 41, 243, 51}, 0xaf},
    {grid_line, {242, 76, 246, 112}, 0xa0},
    {grid_line, {242, 76, 194, 78}, 0xa0},
    {grid_box, {237, 71, 247, 81}, 0xaf},
    {grid_line, {186, 20, 190, 44}, 0xa0},
    {grid_line, {186, 20, 138, 28}, 0xa0},
    {grid_line, {190, 44, 194, 78}, 0xa0},
    {grid_line, {190, 44, 142, 52}, 0xa0},
    {grid_box, {185, 39, 195, 49}, 0xaf},
    {grid_line, {194, 78, 198, 118}, 0xa0},
    {grid_line, {194, 78, 146, 78}, 0xa0},
    {grid_box, {189, 73, 199, 83}, 0xaf},
    {grid_line, {134, 0, 138, 28}, 0xa0},
    {grid_line, {134, 0, 86, 6}, 0xa0},
    {grid_box, {129, -5, 139, 5}, 0xaf},
    {grid_line, {138, 28, 142, 52}, 0xa0},
    {grid_line, {138, 28, 90, 34}, 0xa0},
    {grid_box, {133, 23, 143, 33}, 0xaf},
    {grid_line, {142, 52, 146, 78}, 0xa0},
    {grid_line, {142, 52, 94, 62}, 0xa0},
    {grid_line, {146, 78, 150, 118}, 0xa0},
    {grid_line, {146, 78, 98, 90}, 0xa0},
};
constexpr GridScene grid_scenes[] = {
    {"search", 0, 95},
    {"search with contours", 95, 49},
    {"terrain", 144, 62},
    {"metal", 206, 48},
    {"sight", 254, 50},
    {"terrain with contours", 304, 47},
    {"metal with contours", 351, 65},
    {"sight with contours", 416, 37},
    {"contours", 453, 17},
    {"nothing", 470, 0},
    {"camera left of the map", 470, 39},
    {"camera above the map", 509, 62},
    {"camera left of and above the map", 571, 70},
    {"camera at the map's edge", 641, 13},
    {"rows to the first below the screen", 654, 37},
    {"search rows to the first below the screen", 691, 58},
    {"projected", 749, 57},
    {"projected search", 806, 30},
    {"projected on the screen", 836, 26},
};
// clang-format on

struct GridStroke {
    GridKind kind{};
    std::array<int32_t, 8> at{};
    int32_t color{};
    std::string text{};
};

constexpr int32_t grid_columns = 6;
constexpr int32_t grid_rows = 5;
// Plots before and after the map, so a walk that leaves it reads known cells.
constexpr int32_t grid_margin = 4 * grid_columns;
constexpr uint8_t grid_margin_height = 200;
constexpr uint32_t grid_text_skips = 0x1f;
constexpr uint8_t grid_heights[grid_rows][grid_columns] = {
    {12, 14, 18, 20, 16, 12},
    {10, 16, 24, 22, 14, 8},
    {8, 12, 20, 26, 18, 10},
    {6, 10, 14, 18, 12, 6},
    {4, 8, 10, 12, 8, 4},
};
// Path search cells: flags, then the step's direction.
constexpr wr::DebugSearchCell grid_search[grid_rows][grid_columns] = {
    {{5, 0}, {1, 1}, {6, 2}, {2, 3}, {5, 4}, {}},
    {{1, 5}, {2, 6}, {1, 7}, {3, 2}, {4, 1}, {}},
    {{0, 3}, {9, 0x0a}, {7, 0}, {2, 0xff}, {1, 8}, {}},
    {{}, {}, {2, 4}, {}, {6, 0x0c}, {}},
    {},
};
constexpr uint8_t grid_classes[grid_rows][grid_columns] = {
    {0, 1, 2, 3, 0, 3},
    {3, 3, 1, 2, 0, 3},
    {2, 3, 3, 0, 1, 3},
    {1, 0, 3, 3, 2, 3},
    {3, 3, 3, 3, 3, 3},
};
// The viewer's sight counts at half the map's resolution.
constexpr int32_t grid_sight_width = 3;
constexpr uint16_t grid_sight[] = {0, 1, 0x100, 2, 0, 0, 0, 0, 0};

// A map of six by five plots, its views' sources and a raster that keeps
// every call.
struct Grid {
    std::unique_ptr<oa::Game> game = make_game();
    std::vector<oa::MapPlot> field = std::vector<oa::MapPlot>(
        static_cast<std::size_t>(grid_columns * grid_rows + 2 * grid_margin)
    );
    wr::DebugGridSources sources{};
    wr::OverlayRaster raster{};
    oa::Surface surface{};
    std::vector<GridStroke> strokes{};
    int32_t next_random = 0x1234;
    bool has_class_grid = true;
    uint8_t font{};

    Grid() {
        for (auto& plot : field) {
            plot.height = grid_margin_height;
            plot.feature = 0xffff;
        }
        for (int32_t row = 0; row < grid_rows; ++row)
            for (int32_t column = 0; column < grid_columns; ++column) {
                auto& plot = at(column, row);
                plot.height = grid_heights[row][column];
                plot.metal = static_cast<uint8_t>(column * 51 + row * 7);
            }
        at(0, 0).ground_unit = 0x133;
        at(1, 0).feature = 0x40;
        at(2, 0).ground_unit = 0x21;
        at(2, 0).feature = 0x50;
        at(3, 0).air_unit = 0x2c7;
        at(0, 1).flags = 0x02;
        at(1, 1).feature = 0x10;
        at(2, 1).ground_unit = 0x44;
        at(2, 1).air_unit = 0x55;
        at(2, 1).flags = 0x03;
        at(3, 2).flags = 0x02;
        at(4, 3).feature = 0x13b;
        game->map_width = grid_columns;
        game->map_height = grid_rows;
        game->view_cells_width = 20;
        game->offscreen_width = 640;
        game->offscreen_height = 480;
        game->sea_level = 11;
        game->viewpoint_player = 1;
        game->players[1].sight_width = grid_sight_width;
        sources.plots = field.data() + grid_margin;
        sources.coverage = grid_sight;
        sources.small_font = &font;
        sources.user = this;
        sources.open_movement_class = [](void* user) { return self(user).has_class_grid; };
        sources.movement_class = [](void*, int32_t x, int32_t z) { return grid_classes[z][x]; };
        sources.search_cell = [](void*, int32_t x, int32_t z) { return grid_search[z][x]; };
        sources.random.user = this;
        sources.random.next = [](void* user) {
            auto& grid = self(user);
            grid.add(grid_random);
            return grid.next_random++;
        };
        raster.user = this;
        raster.line = [](void* user,
                         oa::Surface*,
                         int32_t x0,
                         int32_t y0,
                         int32_t x1,
                         int32_t y1,
                         uint8_t color) { self(user).add(grid_line, {x0, y0, x1, y1}, color); };
        raster.fill_rect = [](void* user, oa::Surface*, const oa::Rect32& r, uint8_t color) {
            self(user).add(grid_box, {r.x1, r.y1, r.x2, r.y2}, color);
        };
        raster.polygon =
            [](void* user, oa::Surface*, const int32_t* points, int32_t count, uint8_t color) {
                std::array<int32_t, 8> corners{};
                OA_CHECK(count == 4);
                std::copy_n(points, corners.size(), corners.begin());
                self(user).add(grid_polygon, corners, color);
            };
        raster.set_font = [](void* user, const void* chosen) {
            self(user).add(grid_font, {chosen == &self(user).font ? 1 : 0});
        };
        raster.text_transparent = [](void* user) {
            self(user).add(grid_skipped);
            return grid_text_skips;
        };
        raster.set_text_colors = [](void* user, int32_t color, int32_t background) {
            self(user).add(grid_colors, {background}, color);
        };
        raster.text = [](void* user, oa::Surface*, const char* text, int32_t x, int32_t y) {
            self(user).add(grid_text, {x, y}, 0, text);
        };
    }

    void
    add(GridKind kind, std::array<int32_t, 8> at = {}, int32_t color = 0, const char* text = "") {
        strokes.push_back({kind, at, color, text});
    }

    static Grid& self(void* user) { return *static_cast<Grid*>(user); }

    oa::MapPlot& at(int32_t column, int32_t row) {
        return field[static_cast<std::size_t>(grid_margin + row * grid_columns + column)];
    }

    void camera(int32_t x, int32_t y) {
        game->camera_x = static_cast<uint32_t>(x);
        game->camera_y = static_cast<uint32_t>(y);
    }

    void contours(int32_t spacing, int32_t phase) {
        sources.contour_spacing = spacing;
        sources.contour_phase = phase;
    }

    // Turns the map a quarter and stretches it, as a turned view does.
    void project() {
        sources.project = [](void*, int32_t x, int32_t h, int32_t z, int32_t& sx, int32_t& sy) {
            sx = 230 - 3 * z + x / 4;
            sy = 2 * x - h + z / 4;
        };
    }

    void draw(const char* name, oa::Surface* target = nullptr) {
        strokes.clear();
        wr::overlay_debug_grid(*game, raster, target, sources);
        const auto* scene =
            std::find_if(std::begin(grid_scenes), std::end(grid_scenes), [&](const auto& item) {
                return std::string_view(item.name) == name;
            });
        OA_CHECK(scene != std::end(grid_scenes));
        if (scene == std::end(grid_scenes))
            return;
        OA_CHECK(strokes.size() == scene->count);
        for (std::size_t i = 0; i < strokes.size() && i < scene->count; ++i) {
            const auto& expected = grid_calls[scene->first + i];
            const auto& stroke = strokes[i];
            OA_CHECK(stroke.kind == expected.kind);
            OA_CHECK(stroke.at == expected.at);
            OA_CHECK(stroke.color == expected.color);
            OA_CHECK(stroke.text == expected.text);
        }
    }
};

// The search view: a cross in each class short of clear, the goal mark in
// the next random colour, and an arrow from each of the eight directions. An
// open or closed step sets the arrow colour, and a goal's arrow keeps the
// colour of the arrow before it, which is 0 for the first.
void test_debug_grid_search() {
    Grid grid;
    grid.game->debug_overlay = wr::debug_view::path_search;
    grid.draw("search");
    // Without a class grid only the search map is drawn; a window of two
    // columns from the third.
    grid.has_class_grid = false;
    grid.camera(32, 0);
    grid.game->view_cells_width = 1;
    grid.contours(8 << 8, 0);
    grid.draw("search with contours");
}

// The terrain view: ground units and features fill their cells, air units
// cross them, marked plots take a diamond.
void test_debug_grid_views() {
    Grid grid;
    grid.game->debug_overlay = wr::debug_view::terrain;
    grid.draw("terrain");
    grid.game->debug_overlay = wr::debug_view::metal;
    grid.game->view_cells_width = 1;
    grid.draw("metal");
    grid.game->debug_overlay = wr::debug_view::sight;
    grid.game->view_cells_width = 20;
    grid.draw("sight");
    // Each view with contour lines after it, and the contour lines alone
    // under a view that is not one of the four.
    grid.camera(32, 0);
    grid.game->view_cells_width = 1;
    grid.contours(8 << 8, 3 << 8);
    grid.game->debug_overlay = wr::debug_view::terrain;
    grid.draw("terrain with contours");
    grid.game->debug_overlay = wr::debug_view::metal;
    grid.draw("metal with contours");
    grid.game->debug_overlay = wr::debug_view::sight;
    grid.draw("sight with contours");
    grid.game->debug_overlay = wr::debug_view::off;
    grid.draw("contours");
    grid.game->debug_overlay = 5;
    grid.draw("contours");
    grid.contours(0, 0);
    grid.draw("nothing");
    grid.game->debug_overlay = wr::debug_view::off;
    grid.draw("nothing");
}

// Where the walk starts and ends: at the map's first cell for a camera left
// of or above the map, at the map's last cell, and after the first row that
// lies wholly below the screen.
void test_debug_grid_window() {
    Grid grid;
    grid.game->debug_overlay = wr::debug_view::terrain;
    grid.game->view_cells_width = 4;
    grid.camera(-40, 0);
    grid.draw("camera left of the map");
    grid.camera(0, -40);
    grid.draw("camera above the map");
    grid.camera(-40, -24);
    grid.contours(8 << 8, 0);
    grid.draw("camera left of and above the map");
    grid.contours(0, 0);
    grid.game->view_cells_width = 9;
    grid.camera(52, 37);
    grid.draw("camera at the map's edge");
    grid.camera(80, 0);
    grid.draw("nothing");
    grid.camera(0, 64);
    grid.draw("nothing");
    grid.camera(0, 0);
    grid.game->offscreen_height = 34;
    grid.draw("rows to the first below the screen");
    grid.game->debug_overlay = wr::debug_view::path_search;
    grid.draw("search rows to the first below the screen");
}

// A projected walk covers the whole map whatever the camera, never stops at
// a row, and leaves out each cell that lies wholly off one side.
void test_debug_grid_projected() {
    Grid grid;
    grid.project();
    grid.camera(1000, -1000);
    grid.game->view_cells_width = 0;
    grid.game->debug_overlay = wr::debug_view::terrain;
    grid.surface.width = 60;
    grid.surface.height = 70;
    // Every cell starts below this screen, which would end an unturned walk.
    grid.game->offscreen_height = 10;
    grid.contours(8 << 8, 0);
    grid.draw("projected", &grid.surface);
    grid.contours(0, 0);
    grid.game->debug_overlay = wr::debug_view::path_search;
    grid.draw("projected search", &grid.surface);
    // Without a surface the screen's size bounds the cells.
    grid.game->debug_overlay = wr::debug_view::sight;
    grid.game->offscreen_width = 200;
    grid.game->offscreen_height = 90;
    grid.draw("projected on the screen");
}

} // namespace

int main() {
    test_projected_debug_grid();
    test_debug_grid_terrain();
    test_debug_grid_search();
    test_debug_grid_views();
    test_debug_grid_window();
    test_debug_grid_projected();
    test_profile_bar();
    test_present_binding();
    test_display_modes();
    test_meter_bar();
    test_cell_outline();
    test_rotated_box();
    test_selection_box();
    test_contours();
    return oa::test::check_exit_status();
}
