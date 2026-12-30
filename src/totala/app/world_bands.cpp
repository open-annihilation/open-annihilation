// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The pixel routines of the battlefield's draws and the band that draws them.
#include "world_bands.hpp"

#include "oa/present/blit.hpp"
#include "oa/present/effects_shared/effects.hpp"
#include "oa/present/display.hpp"
#include "oa/present/raster.hpp"
#include "oa/present/rle.hpp"
#include "oa/present/scene_grid.hpp"
#include "oa/present/world_renderer/world_overlays.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <span>
#include <utility>

namespace oa::app {

namespace model_render = oa::present::model;

void put_world_pixel(
    const WorldTarget& target, int x, int y, const std::array<uint8_t, 3>& color
) noexcept {
    if (x < target.clip_x || y < target.clip_y || x >= target.clip_x + target.clip_width ||
        y >= target.clip_y + target.clip_height)
        return;
    if (x < 0 || y < 0 || x >= target.width || y >= target.height)
        return;
    if (y < target.first_row || y >= target.end_row)
        return;
    const auto at = (static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width) +
                     static_cast<std::size_t>(x)) *
                    3U;
    target.rgb[at] = color[0];
    target.rgb[at + 1] = color[1];
    target.rgb[at + 2] = color[2];
}

void draw_world_line(
    const WorldTarget& target, int x0, int y0, int x1, int y1, const std::array<uint8_t, 3>& color
) noexcept {
    // Clip the segment to the visible world rectangle before stepping it, so
    // off-map endpoints (e.g. a build ghost under an off-map cursor) cannot
    // produce billion-step walks or overflow the differences below. The band
    // takes no part: the line's pixels are those of the whole frame.
    const auto left = static_cast<int64_t>(std::max(target.clip_x, 0));
    const auto top = static_cast<int64_t>(std::max(target.clip_y, 0));
    const auto right =
        std::min<int64_t>(static_cast<int64_t>(target.clip_x) + target.clip_width, target.width) -
        1;
    const auto bottom =
        std::min<int64_t>(static_cast<int64_t>(target.clip_y) + target.clip_height, target.height) -
        1;
    if (right < left || bottom < top)
        return;
    double ax = x0, ay = y0, bx = x1, by = y1;
    const auto outcode = [&](double x, double y) {
        return (x < left ? 1 : 0) | (x > right ? 2 : 0) | (y < top ? 4 : 0) | (y > bottom ? 8 : 0);
    };
    for (int code_a = outcode(ax, ay), code_b = outcode(bx, by);;) {
        if ((code_a | code_b) == 0)
            break;
        if ((code_a & code_b) != 0)
            return;
        const int code = code_a != 0 ? code_a : code_b;
        double x = 0, y = 0;
        if (code & 8) {
            x = ax + (bx - ax) * (bottom - ay) / (by - ay);
            y = static_cast<double>(bottom);
        } else if (code & 4) {
            x = ax + (bx - ax) * (top - ay) / (by - ay);
            y = static_cast<double>(top);
        } else if (code & 2) {
            y = ay + (by - ay) * (right - ax) / (bx - ax);
            x = static_cast<double>(right);
        } else {
            y = ay + (by - ay) * (left - ax) / (bx - ax);
            x = static_cast<double>(left);
        }
        if (code == code_a) {
            ax = x;
            ay = y;
            code_a = outcode(ax, ay);
        } else {
            bx = x;
            by = y;
            code_b = outcode(bx, by);
        }
    }
    x0 = static_cast<int>(std::lround(ax));
    y0 = static_cast<int>(std::lround(ay));
    x1 = static_cast<int>(std::lround(bx));
    y1 = static_cast<int>(std::lround(by));
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    while (true) {
        put_world_pixel(target, x0, y0, color);
        if (x0 == x1 && y0 == y1)
            break;
        const auto twice = error * 2;
        if (twice >= dy) {
            error += dy;
            x0 += sx;
        }
        if (twice <= dx) {
            error += dx;
            y0 += sy;
        }
    }
}

void draw_world_site_band(
    const WorldTarget& target,
    int x0,
    int y0,
    int x1,
    int y1,
    float outward_x,
    float outward_y,
    bool outer,
    int width,
    const std::array<uint8_t, 3>& color
) noexcept {
    width = std::max(width, 1);
    // The band is a rectangle laid on the inner line: `along` the line, and
    // `across` it toward the outer line. The inner band is the pixels whose
    // centres lie within a width of the line on the side away from the outer
    // band, the outer band those within a width beyond it, so the two share
    // no pixel and leave no gap whichever way the line runs.
    const double run_x = static_cast<double>(x1) - x0;
    const double run_y = static_cast<double>(y1) - y0;
    const double length = std::hypot(run_x, run_y);
    double along_x = 0.0;
    double along_y = 0.0;
    double across_x = 1.0;
    double across_y = 0.0;
    if (length > 0.0) {
        along_x = run_x / length;
        along_y = run_y / length;
        across_x = along_y;
        across_y = -along_x;
        if (across_x * outward_x + across_y * outward_y < 0.0) {
            across_x = -across_x;
            across_y = -across_y;
        }
    } else {
        // A point lies across whichever way it is told the outer band is.
        const double size =
            std::hypot(static_cast<double>(outward_x), static_cast<double>(outward_y));
        if (size > 0.0) {
            across_x = outward_x / size;
            across_y = outward_y / size;
        }
        along_x = -across_y;
        along_y = across_x;
    }
    const double across_first = outer ? 0.5 : 0.5 - width;
    const double across_end = outer ? 0.5 + width : 0.5;
    // The outer line reaches `width` pixels past each end of the inner one.
    const double reach = outer ? width : 0.0;
    const double along_first = -0.5 - reach;
    const double along_end = length + 0.5 + reach;

    // The rows and columns the rectangle can touch, within the visible world
    // rectangle and the frame, as draw_world_line clips to them.
    const auto left = static_cast<int64_t>(std::max(target.clip_x, 0));
    const auto top = static_cast<int64_t>(std::max(target.clip_y, 0));
    const auto right =
        std::min<int64_t>(static_cast<int64_t>(target.clip_x) + target.clip_width, target.width) -
        1;
    const auto bottom =
        std::min<int64_t>(static_cast<int64_t>(target.clip_y) + target.clip_height, target.height) -
        1;
    if (right < left || bottom < top)
        return;
    double low_y = std::numeric_limits<double>::infinity();
    double high_y = -std::numeric_limits<double>::infinity();
    for (const double along : {along_first, along_end})
        for (const double across : {across_first, across_end}) {
            const double y = y0 + along * along_y + across * across_y;
            low_y = std::min(low_y, y);
            high_y = std::max(high_y, y);
        }
    const auto first_row = std::max<int64_t>(top, static_cast<int64_t>(std::floor(low_y)));
    const auto last_row = std::min<int64_t>(bottom, static_cast<int64_t>(std::ceil(high_y)));
    for (int64_t row = first_row; row <= last_row; ++row) {
        // Along a row, how far across and how far along the line a pixel
        // lies each change by a fixed step, so each limit of the rectangle
        // is a column the row crosses it at.
        const double down = static_cast<double>(row) - y0;
        auto first = left;
        auto last = right;
        bool crosses = true;
        const auto limit = [&](double step, double offset, double low, double high) {
            if (std::abs(step) < 1e-12) {
                crosses = crosses && offset >= low && offset < high;
                return;
            }
            const double at_low = x0 + (low - offset) / step;
            const double at_high = x0 + (high - offset) / step;
            if (step > 0.0) {
                first = std::max(first, static_cast<int64_t>(std::ceil(at_low)));
                last = std::min(last, static_cast<int64_t>(std::ceil(at_high)) - 1);
            } else {
                last = std::min(last, static_cast<int64_t>(std::floor(at_low)));
                first = std::max(first, static_cast<int64_t>(std::floor(at_high)) + 1);
            }
        };
        limit(across_x, across_y * down, across_first, across_end);
        limit(along_x, along_y * down, along_first, along_end);
        if (!crosses)
            continue;
        for (auto column = first; column <= last; ++column)
            put_world_pixel(target, static_cast<int>(column), static_cast<int>(row), color);
    }
}

int full_site_band_width(int outline_width, int screen_height) noexcept {
    // The game's frame is 480 rows tall.
    constexpr double game_rows = 480.0;
    const auto screen =
        static_cast<int>(std::lround(static_cast<double>(screen_height) / game_rows));
    return std::max({outline_width, screen, 1});
}

void blit_world_frame(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    int destination_x,
    int destination_y,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level
) noexcept {
    if (scale <= 0.0F)
        scale = 1.0F;
    const auto dest_w =
        std::max(1, static_cast<int>(std::lround(static_cast<double>(frame.width) * scale)));
    const auto dest_h =
        std::max(1, static_cast<int>(std::lround(static_cast<double>(frame.height) * scale)));
    // The rows and columns of the drawn rectangle that land in the band, the
    // visible world rectangle and the frame; each one's source row or column
    // is its index times the frame's size over the drawn size, rounded down.
    const auto lowest = [](int64_t a, int64_t b, int64_t c) { return std::max({a, b, c}); };
    const auto highest = [](int64_t a, int64_t b, int64_t c) { return std::min({a, b, c}); };
    const int64_t first_row =
        std::max<int64_t>(0, lowest(target.first_row, target.clip_y, 0) - int64_t{destination_y});
    const int64_t end_row = std::min<int64_t>(
        dest_h,
        highest(target.end_row, int64_t{target.clip_y} + target.clip_height, target.height) -
            int64_t{destination_y}
    );
    const int64_t first_column =
        std::max<int64_t>(0, lowest(target.clip_x, 0, 0) - int64_t{destination_x});
    const int64_t end_column = std::min<int64_t>(
        dest_w,
        highest(int64_t{target.clip_x} + target.clip_width, target.width, target.width) -
            int64_t{destination_x}
    );
    if (first_row >= end_row || first_column >= end_column)
        return;
    const auto source_width = static_cast<std::size_t>(frame.width);
    const auto source_pixels = source_width * frame.height;
    const uint8_t* const coverage = frame.coverage.data();
    const uint8_t* const pixels = frame.pixels.data();
    // A frame whose pixels or coverage are short is read only where they reach.
    const std::size_t readable =
        std::min({frame.coverage.size(), frame.pixels.size(), source_pixels});
    const auto columns = static_cast<std::size_t>(dest_w);
    for (int64_t row = first_row; row < end_row; ++row) {
        const auto source_row =
            static_cast<std::size_t>(row) * frame.height / static_cast<std::size_t>(dest_h);
        const std::size_t row_offset = source_row * source_width;
        uint8_t* out = target.rgb + ((static_cast<std::size_t>(destination_y + row) *
                                          static_cast<std::size_t>(target.width) +
                                      static_cast<std::size_t>(destination_x + first_column)) *
                                     3U);
        // The source column of first_column, kept as a whole part and a
        // remainder over the drawn width while the column steps.
        const std::size_t start = static_cast<std::size_t>(first_column) * source_width;
        std::size_t source_column = start / columns;
        std::size_t remainder = start % columns;
        for (int64_t column = first_column; column < end_column; ++column, out += 3) {
            const std::size_t offset = row_offset + source_column;
            remainder += source_width;
            while (remainder >= columns) {
                remainder -= columns;
                ++source_column;
            }
            if (offset >= readable || coverage[offset] == 0)
                continue;
            const auto pal = static_cast<std::size_t>(pixels[offset]) * 4U;
            for (std::size_t channel = 0; channel < 3; ++channel)
                out[channel] = model_render::fade_shadow_channel(
                    out[channel], palette[pal + channel], shadow_level
                );
        }
    }
}

void blit_world_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& screen,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level
) noexcept {
    if (scale <= 0.0F)
        scale = 1.0F;
    const auto x =
        screen.x - static_cast<int>(
                       std::lround(static_cast<double>(frame.origin_x) * static_cast<double>(scale))
                   );
    const auto y =
        screen.y - static_cast<int>(
                       std::lround(static_cast<double>(frame.origin_y) * static_cast<double>(scale))
                   );
    blit_world_frame(target, frame, x, y, palette, scale, shadow_level);
}

namespace {

/// Visits the frame pixels a GAF frame covers on the scene grid, within the
/// visible world rectangle, the frame and the band: the frame's column
/// (or row) `i` lies on the map pixel `place - origin + i` from the scene's
/// first, and covers the scene pixels the grid gives that map pixel at the
/// scale's step (oa/present/scene_grid.hpp), as the terrain under it does.
///
/// @param target the frame and what may be written
/// @param frame the GAF frame
/// @param place where the frame's origin lies, in map pixels from the scene's first
/// @param scale scene pixels per map pixel; 0 or less draws at 1
/// @param visit called with each pixel's offset in the GAF frame, row by
///     row, and the RGB pixel it covers
template <typename Visit>
void visit_sprite_pixels(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    float scale,
    Visit&& visit
) {
    const uint32_t step = oa::present::scene_step(scale);
    const uint32_t phase_x = target.phase_x % step;
    const uint32_t phase_y = target.phase_y % step;
    const int64_t left = int64_t{place.x} - frame.origin_x;
    const int64_t top = int64_t{place.y} - frame.origin_y;
    const int64_t first_row = std::max<int64_t>(
        {oa::present::first_scene_pixel(top, step, phase_y), target.first_row, target.clip_y, 0}
    );
    const int64_t end_row = std::min<int64_t>(
        {oa::present::first_scene_pixel(top + frame.height, step, phase_y),
         target.end_row,
         int64_t{target.clip_y} + target.clip_height,
         target.height}
    );
    const int64_t first_column =
        std::max<int64_t>({oa::present::first_scene_pixel(left, step, phase_x), target.clip_x, 0});
    const int64_t end_column = std::min<int64_t>(
        {oa::present::first_scene_pixel(left + frame.width, step, phase_x),
         int64_t{target.clip_x} + target.clip_width,
         target.width}
    );
    if (first_row >= end_row || first_column >= end_column)
        return;
    const auto source_width = static_cast<std::size_t>(frame.width);
    // The map pixel the first column shows, and how far into it the column
    // lies, in 16.16 parts of the step, kept while the column steps.
    const int64_t first_shown = oa::present::map_pixel_shown(first_column, step, phase_x);
    const int64_t first_into = first_column * int64_t{oa::present::scene_step_one} +
                               int64_t{phase_x} - first_shown * int64_t{step};
    for (int64_t row = first_row; row < end_row; ++row) {
        const auto source_row =
            static_cast<std::size_t>(oa::present::map_pixel_shown(row, step, phase_y) - top);
        const std::size_t row_offset = source_row * source_width;
        uint8_t* out =
            target.rgb + ((static_cast<std::size_t>(row) * static_cast<std::size_t>(target.width) +
                           static_cast<std::size_t>(first_column)) *
                          3U);
        auto source_column = static_cast<std::size_t>(first_shown - left);
        int64_t into = first_into;
        for (int64_t column = first_column; column < end_column; ++column, out += 3) {
            visit(row_offset + source_column, out);
            into += oa::present::scene_step_one;
            while (into >= step) {
                into -= step;
                ++source_column;
            }
        }
    }
}

} // namespace

void blit_world_sprite(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    const oa::PaletteBytes& palette,
    float scale,
    uint32_t shadow_level
) noexcept {
    // A frame whose pixels or coverage are short is read only where they reach.
    const std::size_t readable = std::min(
        {frame.coverage.size(),
         frame.pixels.size(),
         static_cast<std::size_t>(frame.width) * frame.height}
    );
    visit_sprite_pixels(target, frame, place, scale, [&](std::size_t offset, uint8_t* out) {
        if (offset >= readable || frame.coverage[offset] == 0)
            return;
        const auto pal = static_cast<std::size_t>(frame.pixels[offset]) * 4U;
        for (std::size_t channel = 0; channel < 3; ++channel)
            out[channel] = model_render::fade_shadow_channel(
                out[channel], palette[pal + channel], shadow_level
            );
    });
}

void blit_world_blended_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    float scale,
    const model_render::ModelDisplay& display,
    model_render::RgbBridge& bridge,
    model_render::BridgeBand* band,
    uint32_t shadow_level
) {
    const auto& context = display.context;
    if ((context.flags & oa::present::display_flag_alpha_table) == 0)
        return;
    const auto& palette = display.palette;
    const std::size_t readable = std::min(frame.coverage.size(), frame.pixels.size());
    visit_sprite_pixels(target, frame, place, scale, [&](std::size_t offset, uint8_t* pixel) {
        if (offset >= readable || frame.coverage[offset] == 0)
            return;
        const uint8_t under =
            band != nullptr
                ? model_render::bridge_index(bridge, *band, pixel[0], pixel[1], pixel[2])
                : model_render::bridge_index(bridge, pixel[0], pixel[1], pixel[2]);
        const auto& blended =
            palette.entries[context.alpha_table
                                [static_cast<std::size_t>(frame.pixels[offset]) * 0x100 + under]];
        pixel[0] = model_render::fade_shadow_channel(pixel[0], blended.r, shadow_level);
        pixel[1] = model_render::fade_shadow_channel(pixel[1], blended.g, shadow_level);
        pixel[2] = model_render::fade_shadow_channel(pixel[2], blended.b, shadow_level);
    });
}

void blit_world_lit_hotspot(
    const WorldTarget& target,
    const oa::formats::gaf::RenderedFrame& frame,
    const oa::present::world_renderer::ScreenPoint& place,
    float scale,
    const uint8_t* light_table,
    const model_render::ModelDisplay& display,
    model_render::RgbBridge& bridge,
    model_render::BridgeBand* band,
    FlashStrength strength
) {
    if (light_table == nullptr)
        return;
    const auto& palette = display.palette;
    const uint32_t row_shift = strength == FlashStrength::reduced ? 1U : 0U;
    const std::size_t readable = std::min(frame.coverage.size(), frame.pixels.size());
    visit_sprite_pixels(target, frame, place, scale, [&](std::size_t offset, uint8_t* pixel) {
        if (offset >= readable || frame.coverage[offset] == 0)
            return;
        const uint8_t value = frame.pixels[offset];
        if (value == frame.transparency_index || value < oa::present::shade_ramp_base)
            return;
        const auto row_named = static_cast<uint32_t>(value - oa::present::shade_ramp_base);
        if (row_named >= static_cast<uint32_t>(oa::present::ramp_table_rows))
            return;
        const uint8_t under =
            band != nullptr
                ? model_render::bridge_index(bridge, *band, pixel[0], pixel[1], pixel[2])
                : model_render::bridge_index(bridge, pixel[0], pixel[1], pixel[2]);
        const auto& lit =
            palette.entries
                [light_table[static_cast<std::size_t>(row_named >> row_shift) * 0x100 + under]];
        pixel[0] = lit.r;
        pixel[1] = lit.g;
        pixel[2] = lit.b;
    });
}

namespace {

/// Where one map pixel of a projectile's lens takes its colour from: the
/// pixel of the lens's square it reads, across and down; a pixel the lens
/// leaves as it is reads none.
struct LensSource {
    int8_t x{};
    int8_t y{};
    bool moved{}; ///< the pixel reads another
};

/// The sources of every pixel of a lens's square, row by row.
using LensSources =
    std::array<LensSource, static_cast<std::size_t>(projectile_lens_side) * projectile_lens_side>;

/// Returns the sources of a projectile's lens, read from the lens table
/// the first time they are asked for.
///
/// @return the sources, row by row
const LensSources& projectile_lens_sources() {
    static const LensSources sources = [] {
        LensSources read{};
        const auto lens = oa::present::build_lens_frame(
            projectile_lens_side, projectile_lens_side, projectile_lens_strength
        );
        if (lens.sprite.data == nullptr)
            return read;
        constexpr int32_t cells = projectile_lens_side * projectile_lens_side;
        for (int32_t cell = 0; cell < cells; ++cell) {
            const uint16_t entry = oa::present::lens_offset(lens.sprite, cell);
            if (entry == oa::present::lens_outside)
                continue;
            // An entry is the step, in pixels of the square's rows, to the
            // pixel read.
            const int32_t source = cell + static_cast<int16_t>(entry);
            if (source == cell || source < 0 || source >= cells)
                continue;
            read[static_cast<std::size_t>(cell)] = {
                static_cast<int8_t>(source % projectile_lens_side),
                static_cast<int8_t>(source / projectile_lens_side),
                true
            };
        }
        return read;
    }();
    return sources;
}

} // namespace

SceneRect sprite_scene_rect(
    const SpriteDraw& sprite, float scale, uint32_t phase_x, uint32_t phase_y
) noexcept {
    const uint32_t step = oa::present::scene_step(scale);
    phase_x %= step;
    phase_y %= step;
    const int64_t left = int64_t{sprite.place.x} - sprite.frame->origin_x;
    const int64_t top = int64_t{sprite.place.y} - sprite.frame->origin_y;
    return {
        oa::present::first_scene_pixel(left, step, phase_x),
        oa::present::first_scene_pixel(top, step, phase_y),
        oa::present::first_scene_pixel(left + sprite.frame->width, step, phase_x),
        oa::present::first_scene_pixel(top + sprite.frame->height, step, phase_y)
    };
}

void draw_world_lens(
    const WorldTarget& target, const oa::present::world_renderer::ScreenPoint& screen, float scale
) {
    if (scale <= 0.0F)
        scale = 1.0F;
    const LensSources& sources = projectile_lens_sources();
    constexpr int32_t side = projectile_lens_side;
    const auto scaled = [scale](int32_t pixels) {
        return static_cast<int32_t>(
            std::lround(static_cast<double>(pixels) * static_cast<double>(scale))
        );
    };
    const int32_t left = screen.x - scaled(side / 2);
    const int32_t top = screen.y - scaled(side / 2);
    const int32_t drawn = std::max(1, scaled(side));
    // The square's pixels in the visible world rectangle and the frame,
    // which the lens reads; of them it writes those in the band.
    const int32_t read_left = std::max({left, target.clip_x, 0});
    const int32_t read_top = std::max({top, target.clip_y, 0});
    const int32_t read_right = static_cast<int32_t>(std::min<int64_t>(
        {int64_t{left} + drawn, int64_t{target.clip_x} + target.clip_width, target.width}
    ));
    const int32_t read_bottom = static_cast<int32_t>(std::min<int64_t>(
        {int64_t{top} + drawn, int64_t{target.clip_y} + target.clip_height, target.height}
    ));
    const int32_t first_row = std::max(read_top, target.first_row);
    const int32_t end_row = std::min(read_bottom, target.end_row);
    if (read_left >= read_right || first_row >= end_row)
        return;
    // The pixels read, as they stood before the lens.
    const auto columns = static_cast<std::size_t>(read_right - read_left);
    const auto row_bytes = static_cast<std::size_t>(target.width) * 3U;
    std::vector<uint8_t> before(columns * static_cast<std::size_t>(read_bottom - read_top) * 3U);
    for (int32_t y = read_top; y < read_bottom; ++y)
        std::copy_n(
            target.rgb + static_cast<std::size_t>(y) * row_bytes +
                static_cast<std::size_t>(read_left) * 3U,
            columns * 3U,
            before.begin() +
                static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y - read_top) * columns * 3U)
        );
    for (int32_t y = first_row; y < end_row; ++y) {
        const auto cell_y = static_cast<int32_t>(int64_t{y - top} * side / drawn);
        for (int32_t x = read_left; x < read_right; ++x) {
            const auto cell_x = static_cast<int32_t>(int64_t{x - left} * side / drawn);
            const LensSource& source =
                sources[static_cast<std::size_t>(cell_y) * side + static_cast<std::size_t>(cell_x)];
            if (!source.moved)
                continue;
            const int32_t from_x = x + scaled(source.x - cell_x);
            const int32_t from_y = y + scaled(source.y - cell_y);
            if (from_x < read_left || from_x >= read_right || from_y < read_top ||
                from_y >= read_bottom)
                continue;
            const auto* from =
                before.data() + (static_cast<std::size_t>(from_y - read_top) * columns +
                                 static_cast<std::size_t>(from_x - read_left)) *
                                    3U;
            std::copy_n(
                from,
                3,
                target.rgb + static_cast<std::size_t>(y) * row_bytes +
                    static_cast<std::size_t>(x) * 3U
            );
        }
    }
}

namespace {

/// Returns a target whose clip is narrowed to an area of the frame.
///
/// @param target the frame and what may be written
/// @param area the area
/// @return the target, its clip the part of its own within the area; no
///     columns or no rows when they do not meet
WorldTarget
within_area(const WorldTarget& target, const oa::present::scene::FrameArea& area) noexcept {
    const int64_t left = std::max<int64_t>(target.clip_x, area.left);
    const int64_t top = std::max<int64_t>(target.clip_y, area.top);
    const int64_t right = std::min<int64_t>(int64_t{target.clip_x} + target.clip_width, area.right);
    const int64_t bottom =
        std::min<int64_t>(int64_t{target.clip_y} + target.clip_height, area.bottom);
    WorldTarget narrowed = target;
    narrowed.clip_x = static_cast<int32_t>(left);
    narrowed.clip_y = static_cast<int32_t>(top);
    narrowed.clip_width = static_cast<int32_t>(std::max<int64_t>(0, right - left));
    narrowed.clip_height = static_cast<int32_t>(std::max<int64_t>(0, bottom - top));
    return narrowed;
}

} // namespace

namespace {

bool path_span(
    const WorldDrawList& list, uint32_t first, uint32_t count, std::span<const PathPoint>& points
) {
    if (count > list.path_points.size() || first > list.path_points.size() - count)
        return false;
    points = std::span<const PathPoint>(list.path_points).subspan(first, count);
    return true;
}

bool pixel_in_triangle(
    float ax,
    float ay,
    float bx,
    float by,
    float cx,
    float cy,
    float px,
    float py,
    float& wa,
    float& wb,
    float& wc
) {
    const float den = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
    if (den == 0.F)
        return false;
    wa = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / den;
    wb = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / den;
    wc = 1.F - wa - wb;
    constexpr float edge = -1.0e-4F;
    return wa >= edge && wb >= edge && wc >= edge;
}

void blend_beam(const WorldTarget& target, const BeamDraw& beam) {
    const PackedPicture* picture = beam.picture;
    if (picture == nullptr || picture->pixels == nullptr || picture->width < 1 ||
        picture->height < 1)
        return;
    const auto corners = oa::present::effects::beam_corners(beam.from, beam.to, picture->height);
    float min_x = corners[0].x;
    float max_x = corners[0].x;
    float min_y = corners[0].y;
    float max_y = corners[0].y;
    for (const auto& corner : corners) {
        min_x = std::min(min_x, corner.x);
        max_x = std::max(max_x, corner.x);
        min_y = std::min(min_y, corner.y);
        max_y = std::max(max_y, corner.y);
    }
    const auto sample = [&](float u, float v) {
        const int column = std::clamp(
            static_cast<int>(std::floor(u * static_cast<float>(picture->width))),
            0,
            picture->width - 1
        );
        const int row = std::clamp(
            static_cast<int>(std::floor(v * static_cast<float>(picture->height))),
            0,
            picture->height - 1
        );
        const auto at = static_cast<std::size_t>(row) * static_cast<std::size_t>(picture->width) +
                        static_cast<std::size_t>(column);
        return oa::present::effects::widen_4444(picture->pixels[at]);
    };
    const auto mix = [](uint8_t under, uint8_t over, uint8_t alpha, bool add) {
        const unsigned mixed =
            add ? unsigned{under} + unsigned{over} * alpha / 255U
                : (unsigned{over} * alpha + unsigned{under} * (255U - alpha)) / 255U;
        return static_cast<uint8_t>(std::min(mixed, 255U));
    };
    const int first_x = std::max(target.clip_x, static_cast<int>(std::floor(min_x)));
    const int last_x =
        std::min(target.clip_x + target.clip_width - 1, static_cast<int>(std::floor(max_x)));
    const int first_y =
        std::max(std::max(target.clip_y, target.first_row), static_cast<int>(std::floor(min_y)));
    const int last_y = std::min(
        std::min(target.clip_y + target.clip_height, target.end_row) - 1,
        static_cast<int>(std::floor(max_y))
    );
    for (int y = first_y; y <= last_y; ++y) {
        for (int x = first_x; x <= last_x; ++x) {
            if (x < 0 || y < 0 || x >= target.width || y >= target.height)
                continue;
            const float px = static_cast<float>(x) + 0.5F;
            const float py = static_cast<float>(y) + 0.5F;
            float wa = 0;
            float wb = 0;
            float wc = 0;
            int which = -1;
            if (pixel_in_triangle(
                    corners[0].x,
                    corners[0].y,
                    corners[1].x,
                    corners[1].y,
                    corners[2].x,
                    corners[2].y,
                    px,
                    py,
                    wa,
                    wb,
                    wc
                ))
                which = 0;
            else if (
                pixel_in_triangle(
                    corners[0].x,
                    corners[0].y,
                    corners[2].x,
                    corners[2].y,
                    corners[3].x,
                    corners[3].y,
                    px,
                    py,
                    wa,
                    wb,
                    wc
                )
            )
                which = 1;
            if (which < 0)
                continue;
            const auto& ca = corners[0];
            const auto& cb = which == 0 ? corners[1] : corners[2];
            const auto& cc = which == 0 ? corners[2] : corners[3];
            const float u = wa * ca.u + wb * cb.u + wc * cc.u;
            const float v = wa * ca.v + wb * cb.v + wc * cc.v;
            const auto src = sample(u, v);
            if (src.alpha == 0)
                continue;
            auto* pixel =
                target.rgb + (static_cast<std::size_t>(y) * static_cast<std::size_t>(target.width) +
                              static_cast<std::size_t>(x)) *
                                 3U;
            pixel[0] = mix(pixel[0], src.red, src.alpha, picture->additive);
            pixel[1] = mix(pixel[1], src.green, src.alpha, picture->additive);
            pixel[2] = mix(pixel[2], src.blue, src.alpha, picture->additive);
        }
    }
}

} // namespace

void draw_world_band(
    const WorldDrawList& list,
    const BandInputs& inputs,
    model_render::BridgeBand& band,
    model_render::ModelRenderer& renderer,
    model_render::SupersampleScratch& supersample,
    std::vector<oa::formats::objects3d::FixedVector3>& debris_points
) {
    // The models' display, on the thread drawing the band, for as long as it draws.
    struct DisplayBinding {
        oa::present::DisplayContext* previous{};

        explicit DisplayBinding(oa::present::DisplayContext* bound)
            : previous(oa::present::display_context()) {
            oa::present::bind_display(bound);
        }

        DisplayBinding(const DisplayBinding&) = delete;
        DisplayBinding& operator=(const DisplayBinding&) = delete;

        ~DisplayBinding() { oa::present::bind_display(previous); }
    } binding{&inputs.display->context};

    model_render::RgbBridge& bridge = *inputs.bridge;
    const oa::present::scene::View& view = list.view;
    const WorldTarget target{
        inputs.rgb,
        view.width,
        view.height,
        view.clip.left,
        view.clip.top,
        view.clip.right - view.clip.left,
        view.clip.bottom - view.clip.top,
        band.frame_first_row,
        band.frame_end_row,
        view.phase_x,
        view.phase_y
    };
    // A feature's frames and an effect's draw within the pixels that show the map.
    const WorldTarget on_map = within_area(target, view.shown_map);
    oa::Surface* surface = &band.surface;
    // The bridge holds draws not yet written back to the frame: sprites and
    // squares draw straight into the frame, so the bridge's pixels go back
    // to the frame before one draws over them.
    bool bridge_holds_draws = false;
    for (const WorldDraw& draw : list.draws) {
        switch (draw.kind) {
        case WorldDrawKind::commit:
            if (bridge_holds_draws)
                model_render::bridge_end(bridge, band);
            bridge_holds_draws = false;
            break;
        case WorldDrawKind::commit_always:
            model_render::bridge_end(bridge, band);
            bridge_holds_draws = false;
            break;
        case WorldDrawKind::pixel_square: {
            const SquareDraw& square = list.squares[draw.index];
            const int32_t top = std::max(square.top, target.first_row);
            const int32_t bottom = std::min(square.bottom, target.end_row);
            for (int32_t y = top; y < bottom; ++y)
                for (int32_t x = square.left; x < square.right; ++x)
                    put_world_pixel(target, x, y, square.color);
            break;
        }
        case WorldDrawKind::sprite: {
            const SpriteDraw& sprite = list.sprites[draw.index];
            if (sprite.shadow && !shadows_drawn(list))
                break;
            blit_world_sprite(
                sprite.on_map || sprite.ends_with_map ? on_map : target,
                *sprite.frame,
                sprite.place,
                *inputs.palette,
                view.scale,
                sprite.shadow ? list.shadow_level : model_render::shadow_full_level
            );
            break;
        }
        case WorldDrawKind::blended_sprite: {
            const SpriteDraw& sprite = list.sprites[draw.index];
            if (sprite.shadow && !shadows_drawn(list))
                break;
            blit_world_blended_hotspot(
                sprite.on_map || sprite.ends_with_map ? on_map : target,
                *sprite.frame,
                sprite.place,
                view.scale,
                *inputs.display,
                bridge,
                &band,
                sprite.shadow ? list.shadow_level : model_render::shadow_full_level
            );
            break;
        }
        case WorldDrawKind::lit_sprite: {
            const SpriteDraw& sprite = list.sprites[draw.index];
            blit_world_lit_hotspot(
                sprite.ends_with_map ? on_map : target,
                *sprite.frame,
                sprite.place,
                view.scale,
                inputs.light_table,
                *inputs.display,
                bridge,
                &band,
                list.flash_strength
            );
            break;
        }
        case WorldDrawKind::line: {
            // A thick line is the line drawn again at each offset of a
            // square pen, centred where the thickness allows.
            const LineDraw& line = list.lines[draw.index];
            const int32_t thickness = std::max(list.line_thickness, 1);
            const int32_t first = -(thickness - 1) / 2;
            for (int32_t down = first; down < first + thickness; ++down)
                for (int32_t across = first; across < first + thickness; ++across)
                    draw_world_line(
                        target,
                        line.x0 + across,
                        line.y0 + down,
                        line.x1 + across,
                        line.y1 + down,
                        line.color
                    );
            break;
        }
        case WorldDrawKind::selection_line: {
            // Each line captures the tiles it crosses before drawing, with
            // its thickness.
            const LineDraw& line = list.lines[draw.index];
            const int32_t thickness = std::max(inputs.bridge_line_thickness, 1);
            const int32_t first = -(thickness - 1) / 2;
            const int32_t last = first + thickness - 1;
            model_render::bridge_open(
                bridge,
                band,
                {std::min(line.x0, line.x1) + first,
                 std::min(line.y0, line.y1) + first,
                 std::max(line.x0, line.x1) + last,
                 std::max(line.y0, line.y1) + last}
            );
            for (int32_t down = first; down <= last; ++down)
                for (int32_t across = first; across <= last; ++across)
                    oa::present::draw_clipped_line(
                        surface,
                        line.x0 + across,
                        line.y0 + down,
                        line.x1 + across,
                        line.y1 + down,
                        list.line_rasters[draw.index].palette_index
                    );
            break;
        }
        case WorldDrawKind::model: {
            const ModelDraw& model = list.models[draw.index];
            model_render::ModelRef drawn = model.model;
            if (model.stand_in >= 0)
                drawn.unit = &list.stand_ins[static_cast<std::size_t>(model.stand_in)];
            model_render::draw_planned_unit(
                renderer, bridge, &band, supersample, drawn, model.plan, bridge_holds_draws
            );
            break;
        }
        case WorldDrawKind::projectile: {
            const ProjectileDraw& shot = list.projectiles[draw.index];
            const ProjectileRaster& raster = list.projectile_rasters[draw.index];
            model_render::bridge_open(bridge, band, raster.region);
            if (shot.shadow && shadows_drawn(list)) {
                if (renderer.shadow_table != nullptr)
                    oa::present::draw_sprite_blended_through(
                        surface,
                        inputs.projectile_shadow,
                        shot.shadow_place.x,
                        shot.shadow_place.y,
                        renderer.shadow_table
                    );
                else
                    oa::present::draw_sprite_blended(
                        surface, inputs.projectile_shadow, shot.shadow_place.x, shot.shadow_place.y
                    );
            }
            model_render::draw_projectile_model(
                renderer,
                surface,
                shot.position,
                *shot.body.object,
                *raster.body,
                rotation_words(shot.body.turn)
            );
            if (shot.child.object != nullptr)
                model_render::draw_projectile_model(
                    renderer,
                    surface,
                    shot.position,
                    *shot.child.object,
                    *raster.child,
                    rotation_words(shot.child.turn)
                );
            break;
        }
        case WorldDrawKind::debris: {
            const DebrisDraw& piece = list.debris[draw.index];
            const DebrisRaster& raster = list.debris_rasters[draw.index];
            model_render::bridge_open(bridge, band, raster.region);
            model_render::draw_rotated_debris(
                renderer,
                surface,
                inputs.debris_view,
                *piece.body.object,
                *raster.body,
                rotation_words(piece.body.turn),
                piece.origin,
                piece.team,
                debris_points
            );
            model_render::bridge_end(bridge, band);
            break;
        }
        case WorldDrawKind::fragment: {
            const FragmentDraw& fragment = list.fragments[draw.index];
            const FragmentRaster& raster = list.fragment_rasters[draw.index];
            model_render::bridge_open(bridge, band, raster.region);
            model_render::draw_shatter_fragment(
                renderer,
                surface,
                fragment.position,
                *raster.fragment,
                *raster.primitive,
                rotation_words(fragment.spin)
            );
            model_render::bridge_end(bridge, band);
            break;
        }
        case WorldDrawKind::lens:
            draw_world_lens(target, list.lenses[draw.index], view.scale);
            break;
        case WorldDrawKind::ring: {
            if (draw.index >= list.rings.size())
                break;
            const RingDraw& ring = list.rings[draw.index];
            std::span<const PathPoint> points;
            if (!path_span(list, ring.first, ring.count, points))
                break;
            for (std::size_t index = 0; index + 1 < points.size(); index += 2) {
                const FramePoint a = points[index].place;
                const FramePoint b = points[index + 1].place;
                if (a.x == b.x && a.y == b.y)
                    put_world_pixel(target, a.x, a.y, ring.color);
                else
                    draw_world_line(target, a.x, a.y, b.x, b.y, ring.color);
            }
            break;
        }
        case WorldDrawKind::bolt: {
            if (draw.index >= list.bolts.size())
                break;
            const BoltDraw& bolt = list.bolts[draw.index];
            std::span<const PathPoint> points;
            if (!path_span(list, bolt.first, bolt.count, points))
                break;
            oa::present::effects::draw_bolt(
                points,
                bolt.inner,
                bolt.middle,
                bolt.outer,
                [&](FramePoint from, FramePoint to, const std::array<uint8_t, 3>& color) {
                    if (from.x == to.x && from.y == to.y)
                        put_world_pixel(target, from.x, from.y, color);
                    else
                        draw_world_line(target, from.x, from.y, to.x, to.y, color);
                }
            );
            break;
        }
        case WorldDrawKind::beam:
            if (draw.index < list.beams.size())
                blend_beam(target, list.beams[draw.index]);
            break;
        // No world of this game's draws a shadow apart from its model.
        case WorldDrawKind::model_shadow:
            break;
        }
    }
}

} // namespace oa::app
