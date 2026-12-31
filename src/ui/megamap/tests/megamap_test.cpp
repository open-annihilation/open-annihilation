// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// ui.megamap's picture: the fitted layout and its two-way mapping, the
// downscaled terrain snapped or dithered, by red, green and blue or as it
// looks among the map's own colours, the same as the plain search finds
// them with the rows on threads or not; pictures shrunk, placed and laid
// over the terrain; the icon file, its recoloured pixels and the box the
// pointer finds an icon in; the points lifted by half their height and the
// ground point a pixel shows; the path dots and the buildings' footprints.
#include "oa/ui/megamap.hpp"

#include "oa/test/check.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace oa;
using namespace oa::ui::megamap;

namespace {

void layout() {
    // A 4096x2048 map in a 512x416 view: full width, 256 high, centred.
    const auto fitted = megamap_layout(128, 32, 512, 416, 4096, 2048);
    OA_CHECK(
        fitted.left == 128 && fitted.width == 512 && fitted.height == 256 && fitted.top == 32 + 80
    );
    const auto tall = megamap_layout(0, 0, 512, 416, 1024, 2048);
    OA_CHECK(tall.height == 416 && tall.width == 208 && tall.left == 152 && tall.top == 0);
    const auto at = megamap_point(fitted, 2048, 1024);
    OA_CHECK(at[0] == 128 + 256 && at[1] == 112 + 128);
    const auto back = megamap_map_point(fitted, 128 + 256, 112 + 128);
    OA_CHECK(back.has_value() && (*back)[0] == 2048 && (*back)[1] == 1024);
    OA_CHECK(!megamap_map_point(fitted, 128, 100).has_value());
    OA_CHECK(megamap_layout(0, 0, 0, 10, 10, 10).width == 0);
    // A square map in the 640 by 480 battlefield fills its height and is
    // centred. The last map pixel is the picture's last pixel, and that
    // pixel stands for a span that reaches the map's far edge.
    const auto largest = megamap_layout(128, 32, 512, 416, 32640, 32640);
    OA_CHECK(
        largest.left == 176 && largest.top == 32 && largest.width == 416 && largest.height == 416
    );
    const auto far_pixel = megamap_point(largest, 32639, 32639);
    OA_CHECK(far_pixel[0] == 176 + 415 && far_pixel[1] == 32 + 415);
    const auto far_map = megamap_map_point(largest, 176 + 415, 32 + 415);
    OA_CHECK(far_map.has_value() && (*far_map)[0] == 32561 && (*far_map)[1] == 32561);
}

/// A palette of greys: entry n is (n, n, n).
std::vector<uint8_t> grey_palette() {
    std::vector<uint8_t> palette(256 * 4);
    for (int n = 0; n < 256; ++n)
        palette[n * 4] = palette[n * 4 + 1] = palette[n * 4 + 2] = static_cast<uint8_t>(n);
    return palette;
}

void terrain() {
    const auto palette = grey_palette();
    // A 4x2 map of 10 and 20 alternating columns, to 2x1: each pixel the mean, 15.
    TerrainSource source{};
    source.pixel = [](void*, int32_t x, int32_t) -> uint8_t { return x % 2 == 0 ? 10 : 20; };
    auto picture = downscale_terrain(source, 4, 2, 2, 1, palette, TerrainDither::none, nullptr);
    OA_CHECK(picture.size() == 2 && picture[0] == 15 && picture[1] == 15);
    // Dithered with two nearest entries 15 and 14 (or 16): odd pixels take the second.
    picture = downscale_terrain(source, 4, 2, 2, 1, palette, TerrainDither::alternating, nullptr);
    OA_CHECK(picture[0] == 15 && picture[1] != 15);
    OA_CHECK(downscale_terrain(source, 0, 2, 2, 1, palette, TerrainDither::none, nullptr).empty());
}

void map_colours() {
    const auto palette = grey_palette();
    // Among the map's own colours, 10 and 20, the mean 15 looks nearer 20,
    // though by red, green and blue it lies halfway and the first, 10, wins.
    const std::array<uint8_t, 4> tiles{20, 10, 10, 20};
    const auto colours = perceptual_palette(palette, tiles);
    OA_CHECK(colours.entries.size() == 2 && colours.entries[0] == 10 && colours.entries[1] == 20);
    OA_CHECK(nearest_perceptual(colours, 15, 15, 15) == 20);
    OA_CHECK(nearest_palette_entry(palette, 15, 15, 15) == 15);
    TerrainSource source{};
    source.pixel = [](void*, int32_t x, int32_t) -> uint8_t { return x % 2 == 0 ? 10 : 20; };
    auto picture = downscale_terrain(source, 4, 2, 2, 1, palette, TerrainDither::none, &colours);
    OA_CHECK(picture.size() == 2 && picture[0] == 20 && picture[1] == 20);
    // Dithered, the odd pixels take the other of the map's colours.
    picture = downscale_terrain(source, 4, 2, 2, 1, palette, TerrainDither::alternating, &colours);
    OA_CHECK(picture[0] == 20 && picture[1] == 10);
    // No pixels: every entry of the palette.
    OA_CHECK(perceptual_palette(palette, {}).entries.size() == 256);
}

/// A palette of colours spread over the cube from a fixed sequence, entries
/// 200 to 209 the colours of 100 to 109 again, so that some colours tie.
std::vector<uint8_t> varied_palette() {
    std::vector<uint8_t> palette(256 * 4);
    uint32_t state = 12345;
    for (std::size_t entry = 0; entry < 256; ++entry)
        for (std::size_t channel = 0; channel < 3; ++channel) {
            state = state * 1103515245U + 12345U;
            palette[entry * 4 + channel] = static_cast<uint8_t>(state >> 16);
        }
    std::memcpy(&palette[200 * 4], &palette[100 * 4], 10 * 4);
    return palette;
}

/// A map pixel of a 70x95 map drawn from 96 of the varied palette's entries,
/// with the twins among them and a plain stretch at the top.
uint8_t varied_pixel(void*, int32_t x, int32_t z) {
    if (z < 12)
        return 104;
    const auto at = static_cast<uint32_t>(x * 31 + z * 17 + x * z);
    const uint32_t pick = at % 96U;
    return static_cast<uint8_t>(pick < 86U ? pick + 60U : pick + 114U);
}

void map_colours_exactly() {
    // Each picture pixel takes the entries the plain search of the map's
    // colours finds: the nearest, and dithered on odd squares the nearest
    // of the others, ties to the earlier entry; with the rows shared out on
    // threads too.
    const auto palette = varied_palette();
    constexpr int32_t map_width = 70, map_height = 95, width = 23, height = 40;
    std::vector<uint8_t> tiles;
    for (int32_t z = 0; z < map_height; ++z)
        for (int32_t x = 0; x < map_width; ++x)
            tiles.push_back(varied_pixel(nullptr, x, z));
    const auto colours = perceptual_palette(palette, tiles);
    OA_CHECK(colours.entries.size() == 96);
    TerrainSource source{};
    source.pixel = varied_pixel;
    const auto plain = downscale_terrain(
        source, map_width, map_height, width, height, palette, TerrainDither::none, &colours
    );
    const auto dithered = downscale_terrain(
        source, map_width, map_height, width, height, palette, TerrainDither::alternating, &colours
    );
    OA_CHECK(plain.size() == static_cast<std::size_t>(width * height));
    std::size_t differ = 0;
    for (int32_t y = 0; y < height; ++y) {
        const int32_t z0 = y * map_height / height;
        const int32_t z1 = std::max(z0 + 1, (y + 1) * map_height / height);
        for (int32_t x = 0; x < width; ++x) {
            const int32_t x0 = x * map_width / width;
            const int32_t x1 = std::max(x0 + 1, (x + 1) * map_width / width);
            std::array<int32_t, 3> sum{};
            int32_t count = 0;
            for (int32_t z = z0; z < z1; ++z)
                for (int32_t column = x0; column < x1; ++column, ++count)
                    for (std::size_t channel = 0; channel < 3; ++channel)
                        sum[channel] += palette[varied_pixel(nullptr, column, z) * 4U + channel];
            const int32_t r = sum[0] / count, g = sum[1] / count, b = sum[2] / count;
            const uint8_t nearest = nearest_perceptual(colours, r, g, b);
            PerceptualPalette others;
            for (std::size_t index = 0; index < colours.entries.size(); ++index)
                if (colours.entries[index] != nearest) {
                    others.entries.push_back(colours.entries[index]);
                    others.lab.push_back(colours.lab[index]);
                }
            const uint8_t second = nearest_perceptual(others, r, g, b);
            const auto at = static_cast<std::size_t>(y * width + x);
            differ += plain[at] != nearest ? 1U : 0U;
            differ += dithered[at] != (((x + y) & 1) != 0 ? second : nearest) ? 1U : 0U;
        }
    }
    OA_CHECK(differ == 0);
    oa::platform::job_pool::Pool pool(4);
    OA_CHECK(
        downscale_terrain(
            source,
            map_width,
            map_height,
            width,
            height,
            palette,
            TerrainDither::none,
            &colours,
            &pool
        ) == plain
    );
    OA_CHECK(
        downscale_terrain(
            source,
            map_width,
            map_height,
            width,
            height,
            palette,
            TerrainDither::alternating,
            &colours,
            &pool
        ) == dithered
    );
    OA_CHECK(
        downscale_terrain(
            source,
            map_width,
            map_height,
            width,
            height,
            palette,
            TerrainDither::alternating,
            nullptr,
            &pool
        ) ==
        downscale_terrain(
            source,
            map_width,
            map_height,
            width,
            height,
            palette,
            TerrainDither::alternating,
            nullptr
        )
    );
    // A source that reads its rows a run at a time gives the same picture.
    TerrainSource rows = source;
    rows.row = [](void*, int32_t z, int32_t x, int32_t count, uint8_t* out) {
        for (int32_t index = 0; index < count; ++index)
            out[index] = varied_pixel(nullptr, x + index, z);
    };
    OA_CHECK(
        downscale_terrain(
            rows,
            map_width,
            map_height,
            width,
            height,
            palette,
            TerrainDither::alternating,
            &colours,
            &pool
        ) == dithered
    );
}

/// A picture's mean colour over a square of its pixels.
std::array<int32_t, 3>
mean_of(const std::vector<uint8_t>& picture, std::span<const uint8_t> palette, std::size_t count) {
    std::array<int32_t, 3> sum{};
    for (std::size_t at = 0; at < count; ++at)
        for (std::size_t channel = 0; channel < sum.size(); ++channel)
            sum[channel] += palette[picture[at] * std::size_t{4} + channel];
    for (auto& channel : sum)
        channel /= static_cast<int32_t>(count);
    return sum;
}

void diffuses_the_error() {
    // A plain (100, 100, 100) that neither of the map's two colours is. The
    // nearest alone is 90; sharing the error keeps the mean of the picture.
    std::vector<uint8_t> palette(256 * 4);
    for (std::size_t channel = 0; channel < 3; ++channel) {
        palette[1 * 4 + channel] = 90;
        palette[2 * 4 + channel] = 130;
        palette[3 * 4 + channel] = 100;
    }
    const std::array<uint8_t, 2> used{1, 2};
    const auto colours = perceptual_palette(palette, used);
    TerrainSource source{};
    source.pixel = [](void*, int32_t, int32_t) -> uint8_t { return 3; };
    constexpr int32_t side = 32;
    const auto plain =
        downscale_terrain(source, side, side, side, side, palette, TerrainDither::none, &colours);
    OA_CHECK(mean_of(plain, palette, plain.size())[0] == 90);
    const auto diffused = downscale_terrain(
        source, side, side, side, side, palette, TerrainDither::diffused, &colours
    );
    OA_CHECK(diffused.size() == static_cast<std::size_t>(side * side));
    const auto mean = mean_of(diffused, palette, diffused.size());
    OA_CHECK(mean[0] >= 98 && mean[0] <= 102);
    // The first pixel is 10 short, of which the next is owed 4 and so asks
    // for 104, nearest 90 again; the third asks for 106.
    OA_CHECK(diffused[0] == 1 && diffused[1] == 1);
    // A map of its palette's own colours has no error to share, and the
    // rows shared out on threads give the same picture.
    TerrainSource exact{};
    exact.pixel = [](void*, int32_t x, int32_t) -> uint8_t { return x < 16 ? 1 : 2; };
    OA_CHECK(
        downscale_terrain(
            exact, side, side, side, side, palette, TerrainDither::diffused, &colours
        ) ==
        downscale_terrain(exact, side, side, side, side, palette, TerrainDither::none, &colours)
    );
    oa::platform::job_pool::Pool pool(4);
    OA_CHECK(
        downscale_terrain(
            source, side, side, side, side, palette, TerrainDither::diffused, &colours, &pool
        ) == diffused
    );
}

void feature_pictures() {
    const auto palette = grey_palette();
    // A 4x2 picture whose index 9 is transparent, shrunk to 2 across: the
    // left half opaque, 100 and 200, the right a quarter opaque, 50.
    const std::array<uint8_t, 8> frame{100, 100, 9, 9, 200, 200, 9, 50};
    const auto shrunk = shrink_picture(frame, 4, 2, 9, palette, 2);
    OA_CHECK(shrunk.width == 2 && shrunk.height == 1 && shrunk.rgba.size() == 8);
    OA_CHECK(shrunk.rgba[0] == 150 && shrunk.rgba[1] == 150 && shrunk.rgba[2] == 150);
    OA_CHECK(shrunk.rgba[3] == 255);
    OA_CHECK(shrunk.rgba[4] == 50 && shrunk.rgba[7] == 64);
    // Laid over black: the opaque pixel keeps its colour, the quarter one
    // takes (50 * 64 + 0 * 191) / 255 = 12; the pixel left of it is untouched.
    std::array<uint8_t, 3> canvas{0, 0, 0};
    blend_picture(canvas, 3, 1, shrunk, 1, 0, palette);
    OA_CHECK(canvas[0] == 0 && canvas[1] == 150 && canvas[2] == 12);
    // Off the canvas's left edge only the second pixel lands, over 7:
    // (50 * 64 + 7 * 191) / 255 = 17.
    canvas = {7, 7, 7};
    blend_picture(canvas, 3, 1, shrunk, -1, 0, palette);
    OA_CHECK(canvas[0] == 17 && canvas[1] == 7 && canvas[2] == 7);
    // A fully transparent picture leaves the canvas as it is.
    const std::array<uint8_t, 4> clear{9, 9, 9, 9};
    const auto empty = shrink_picture(clear, 2, 2, 9, palette, 2);
    blend_picture(canvas, 3, 1, empty, 0, 0, palette);
    OA_CHECK(canvas[0] == 17 && canvas[1] == 7 && canvas[2] == 7);

    // A 4096x2048 map drawn 256x128: a 2x2 feature at cell (10, 20) on
    // ground 40 high, its frame 64 pixels on its longer side.
    MegamapLayout layout{};
    layout.width = 256;
    layout.height = 128;
    layout.map_width = 4096;
    layout.map_height = 2048;
    auto spot = megamap_feature_spot(layout, 10, 20, 2, 2, 40, 64);
    // (176, 336 - 20) scaled by 1/16, truncated; 64 / 16 + 0.5 truncated.
    OA_CHECK(spot.x == 11 && spot.y == 19 && spot.longest == 4);
    // A frame without a size counts as 32; a small one is drawn 2 across.
    OA_CHECK(megamap_feature_spot(layout, 10, 20, 2, 2, 40, 0).longest == 2);
    OA_CHECK(megamap_feature_spot(layout, 10, 20, 2, 2, 40, 8).longest == 2);
    // A footprint of 0 counts as 1 cell.
    spot = megamap_feature_spot(layout, 10, 20, 0, 0, 0, 64);
    OA_CHECK(spot.x == 10 && spot.y == 20);
    // The picture hangs from its origin row scaled: 30 of 60 rows is 2 of 4.
    OA_CHECK(feature_picture_top(19, 30, 60, 4) == 17);
    OA_CHECK(feature_picture_top(19, 30, 0, 4) == 15);
}

void icon_file() {
    const char* text = "; Megamap Icon Settings\n"
                       "[Option] ; General\n"
                       "FillColor=245;  ; replaced\n"
                       "SelectedColor=255;\n"
                       "UseCircleHover=FALSE;\n"
                       "UseDefaultIcon=FALSE;\n"
                       "[ICON]\n"
                       "Unknow=UNKNOWN.PCX;\n"
                       "Nothing=NONE.pcx;\n"
                       "NukeIcon=NUKEICON.pcx;\n"
                       "AIR=AIR.pcx\n"
                       "LAB=FACTORY.pcx\n"
                       "BLDG=BUILDING.pcx\n";
    auto config = parse_icon_config(text, 9);
    OA_CHECK(config.options.fill_color == 245 && config.options.selected_color == 255);
    OA_CHECK(config.options.transparent_color == 9 && config.options.hover_color == 0x54);
    OA_CHECK(!config.options.default_icons && !config.options.circle_hover);
    OA_CHECK(config.unknown_file == "UNKNOWN.PCX" && config.nothing_file == "NONE.pcx");
    OA_CHECK(config.nuke_file == "NUKEICON.pcx");
    OA_CHECK(
        config.lines.size() == 3 && config.lines[0].category == "air" &&
        config.lines[1].file == "FACTORY.pcx"
    );
    // The profile's count caps the category lines read.
    config = parse_icon_config(text, 2);
    OA_CHECK(config.lines.size() == 2);

    // 130 category lines, with the special lines among them. Those three are
    // read and never count against the limit.
    std::string wide = "[Icon]\n";
    for (int index = 0; index < 130; ++index) {
        if (index == 10)
            wide += "Unknow=UNKNOWN.PCX;\n";
        if (index == 40)
            wide += "Nothing=NONE.pcx;\n";
        if (index == 90)
            wide += "NukeIcon=NUKEICON.pcx;\n";
        wide += "CAT" + std::to_string(index) + "=C.pcx\n";
    }
    config = parse_icon_config(wide, 128);
    OA_CHECK(config.lines.size() == 128 && config.lines.back().category == "cat127");
    OA_CHECK(config.unknown_file == "UNKNOWN.PCX" && config.nothing_file == "NONE.pcx");
    OA_CHECK(config.nuke_file == "NUKEICON.pcx");
    config = parse_icon_config(wide, 69);
    OA_CHECK(config.lines.size() == 69 && config.lines.back().category == "cat68");
}

void lifted_points() {
    // A 4096x2048 map at 512x256: a unit 64 high is drawn 32 map pixels up.
    const auto layout = megamap_layout(0, 0, 512, 256, 4096, 2048);
    const auto flat = megamap_point(layout, 2048, 1024);
    const auto lifted = megamap_lifted_point(layout, 2048, 64, 1024);
    OA_CHECK(lifted[0] == flat[0] && lifted[1] == flat[1] - 4);
    // Flat ground: the pixel's own point, taken from the pixel's middle.
    GroundHeights flat_ground{};
    auto ground = megamap_ground_point(layout, 256, 128, flat_ground);
    OA_CHECK(ground.has_value() && ground->x == 2052 && ground->z == 1028 && ground->height == 0);
    OA_CHECK(!megamap_ground_point(layout, 600, 10, flat_ground).has_value());
    // A plateau 80 high from row 1000 on: a pixel drawn on its face is the
    // plateau's, not ground behind it, and the point is drawn back on the pixel.
    GroundHeights plateau{};
    plateau.height = [](void*, int32_t, int32_t z) { return z >= 1000 ? 80 : 0; };
    ground = megamap_ground_point(layout, 256, 128, plateau);
    OA_CHECK(ground.has_value() && ground->height == 80 && ground->z == 1068);
    OA_CHECK(megamap_lifted_point(layout, ground->x, ground->height, ground->z)[1] == 128);
    // Just above the plateau's lifted edge, the ground below it.
    ground = megamap_ground_point(layout, 256, 119, plateau);
    OA_CHECK(ground.has_value() && ground->height == 0 && ground->z < 1000);
    OA_CHECK(megamap_lifted_point(layout, ground->x, ground->height, ground->z)[1] == 119);
}

void icon_bounds() {
    // A 5x4 icon of transparent 9 with drawn pixels from (1, 1) to (3, 2).
    std::vector<uint8_t> pixels(5 * 4, 9);
    pixels[1 * 5 + 1] = 245;
    pixels[2 * 5 + 3] = 255;
    const auto bounds = opaque_bounds(pixels, 5, 4, 9);
    OA_CHECK(bounds.any && bounds.left == 1 && bounds.top == 1 && bounds.right == 3);
    OA_CHECK(bounds.bottom == 2);
    std::fill(pixels.begin(), pixels.end(), uint8_t{9});
    OA_CHECK(!opaque_bounds(pixels, 5, 4, 9).any);
}

void path_and_sites() {
    // A 4096x2048 map at 512x256: 20 pixels is 160 map pixels each way, so
    // dots lie 226 map pixels apart along a line.
    const auto layout = megamap_layout(0, 0, 512, 256, 4096, 2048);
    std::vector<PathDot> dots;
    megamap_path_dots(layout, 0, 1000, 1000, 1000, 0, 4, 2, dots);
    OA_CHECK(dots.size() == 5 && dots[0].x == 0 && dots[0].y == 125 && dots[1].x == 28);
    OA_CHECK(dots[0].frame == 0 && dots[1].frame == 1 && dots[4].frame == 0);
    // Ten ticks on, the dots have moved half a spacing and the frames five on.
    dots.clear();
    megamap_path_dots(layout, 0, 1000, 1000, 1000, 10, 4, 2, dots);
    OA_CHECK(dots.size() == 4 && dots[0].x == 14 && dots[0].frame == 1);
    // No dots on a line no longer than the spacing.
    dots.clear();
    megamap_path_dots(layout, 0, 1000, 200, 1000, 0, 4, 2, dots);
    OA_CHECK(dots.empty());
    // A 4x2 building at (1024, 512), 32 high: 4x2 cells is 8x4 pixels.
    auto box = megamap_footprint(layout, 1024, 32, 512, 4, 2, 0);
    OA_CHECK(box.left == 124 && box.right == 132 && box.top == 60 && box.bottom == 64);
    // Turned a quarter it stands 4 pixels across and 8 down.
    box = megamap_footprint(layout, 1024, 32, 512, 4, 2, 1);
    OA_CHECK(box.right - box.left == 4 && box.bottom - box.top == 8);
    // At the map's corner it is moved in from the edge.
    box = megamap_footprint(layout, 0, 0, 0, 4, 2, 0);
    OA_CHECK(box.left == 0 && box.top == 0 && box.right == 8);
}

void icon_colours() {
    IconOptions options{};
    options.fill_color = 245;
    options.selected_color = 255;
    OA_CHECK(!icon_pixel(options, 9, 80, false, false).has_value());
    OA_CHECK(*icon_pixel(options, 245, 80, false, false) == 80);
    OA_CHECK(*icon_pixel(options, 255, 80, true, false) == 255);
    OA_CHECK(!icon_pixel(options, 255, 80, false, false).has_value());
    OA_CHECK(*icon_pixel(options, 255, 80, false, true) == 0x54);
    options.circle_hover = true;
    OA_CHECK(!icon_pixel(options, 255, 80, false, true).has_value());
    OA_CHECK(*icon_pixel(options, 17, 80, false, false) == 17);
}

} // namespace

int main() {
    layout();
    terrain();
    map_colours();
    map_colours_exactly();
    diffuses_the_error();
    feature_pictures();
    icon_file();
    lifted_points();
    icon_bounds();
    path_and_sites();
    icon_colours();
    std::puts("ui-megamap-test: ok");
    return oa::test::check_exit_status();
}
