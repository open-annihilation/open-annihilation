// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/raster.hpp"

#include "oa/present/display.hpp"
#include "oa/present/drawing/lines.hpp"
#include "oa/present/drawing/point.hpp"
#include "oa/present/surface.hpp"
#include "oa/base/text.hpp"
#include "oa/ui/glyph_raster.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

namespace oa::present {

namespace {

uint8_t* pixel_at(uint8_t* base, int32_t pitch, int32_t x, int32_t y) noexcept {
    return base + static_cast<std::ptrdiff_t>(y) * pitch + x;
}

// Both horizontal edges of `inner` within `outer`, then both vertical ones.
bool rect_inside(const Rect32& inner, const Rect32& outer) noexcept {
    return outer.x1 <= inner.x1 && inner.x1 <= outer.x2 && outer.x1 <= inner.x2 &&
           inner.x2 <= outer.x2 && outer.y1 <= inner.y1 && inner.y1 <= outer.y2 &&
           outer.y1 <= inner.y2 && inner.y2 <= outer.y2;
}

drawing::Plane<uint8_t> plane_of(const Surface& surface) noexcept {
    return {surface.pixels, surface.pitch, surface.width, surface.height};
}

drawing::Rows band_of(const Surface& surface) noexcept {
    const SurfaceRows band = surface_band(surface);
    return {band.first, band.end};
}

// The frame this presenter draws into: the pixels, then the row stride.
struct PenFrame {
    uint8_t* pixels{};
    int32_t pitch{};
};

// Rectangle edges in the game's draw order: top, right, bottom, left.
template <typename Draw>
void for_each_edge(const Rect32& r, Draw draw) {
    draw(r.x1, r.y1, r.x2, r.y1);
    draw(r.x2, r.y1, r.x2, r.y2);
    draw(r.x1, r.y2, r.x2, r.y2);
    draw(r.x1, r.y1, r.x1, r.y2);
}

} // namespace

int32_t clip_line_to_extent(
    int32_t width, int32_t height, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1
) noexcept {
    return drawing::clip_line_to_extent(width, height, x0, y0, x1, y1);
}

void fill_line(
    Surface& surface, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) noexcept {
    // A band (surface_band) leaves the line's pixels outside it unwritten;
    // the steps between them are the same.
    drawing::fill_line(plane_of(surface), band_of(surface), x0, y0, x1, y1, color);
}

void remap_line(
    Surface& surface,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    int32_t row,
    const uint8_t* table
) noexcept {
    assert(!surface_banded(surface) && "remap_line does not honour a surface's band");
    drawing::remap_line(plane_of(surface), x0, y0, x1, y1, drawing::TableRow{table, row});
}

void xor_line(
    const PitchedBitmap& bitmap,
    int32_t width,
    int32_t height,
    int32_t x0,
    int32_t y0,
    int32_t x1,
    int32_t y1,
    uint8_t value
) noexcept {
    const drawing::Plane<uint8_t> plane{bitmap.pixels, bitmap.pitch, width, height};
    drawing::xor_line(plane, width, height, x0, y0, x1, y1, value);
}

int32_t clip_segment_to_extent(uint16_t width, uint16_t height, Rect32& s) noexcept {
    return drawing::clip_segment_to_extent(width, height, s);
}

void outline_rect(Surface& surface, const Rect32& r, uint8_t color) noexcept {
    drawing::outline_rect(plane_of(surface), band_of(surface), r, color);
}

void xor_rect_outline(
    const PitchedBitmap& bitmap, int32_t width, int32_t height, const Rect32& r, uint8_t value
) noexcept {
    const drawing::Plane<uint8_t> plane{bitmap.pixels, bitmap.pitch, width, height};
    drawing::xor_rect_outline(plane, width, height, r, value);
}

void fill_rect(Surface& surface, const Rect32& r, uint8_t color) noexcept {
    assert(!surface_banded(surface) && "fill_rect does not honour a surface's band");
    drawing::fill_rect(plane_of(surface), r, color);
}

void xor_rect(const PitchedBitmap& bitmap, const Rect32& r, uint8_t value) noexcept {
    drawing::xor_rect(bitmap.pixels, bitmap.pitch, r, value);
}

void remap_rows(
    uint8_t* first, int32_t pitch, int32_t width, int32_t height, const uint8_t* table
) noexcept {
    drawing::remap_rows(first, pitch, width, height, drawing::TableRow{table, 0});
}

int32_t clip_line_to_rect(
    const Surface& surface, int32_t& x0, int32_t& y0, int32_t& x1, int32_t& y1
) noexcept {
    return drawing::clip_line_to_rect(surface.clip, x0, y0, x1, y1);
}

int32_t draw_clipped_line(
    Surface* target, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint8_t color
) noexcept {
    if (target != nullptr) {
        if (clip_line_to_rect(*target, x0, y0, x1, y1) != 0) {
            fill_line(*target, x0, y0, x1, y1, color);
        }
        return 1;
    }
    Surface locked{};
    const int32_t ok = lock_display_surface(locked);
    if (ok != 0) {
        if (clip_line_to_rect(locked, x0, y0, x1, y1) != 0) {
            fill_line(locked, x0, y0, x1, y1, color);
        }
        unlock_display_surface();
    }
    return ok;
}

int32_t light_clipped_line(
    Surface* target, int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t level
) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || display->light_table == nullptr) {
        return 0;
    }
    const uint8_t* table = display->light_table;
    if (target != nullptr) {
        if (clip_line_to_rect(*target, x0, y0, x1, y1) != 0) {
            remap_line(*target, x0, y0, x1, y1, level, table);
        }
        return 1;
    }
    Surface locked{};
    const int32_t ok = lock_display_surface(locked);
    if (ok != 0) {
        if (clip_line_to_rect(locked, x0, y0, x1, y1) != 0) {
            remap_line(locked, x0, y0, x1, y1, level, table);
        }
        unlock_display_surface();
    }
    return ok;
}

int32_t draw_point(Surface* target, int32_t x, int32_t y, uint8_t color) noexcept {
    const auto plot = [=](const Surface& surface) {
        const auto band = surface_band(surface);
        if (y >= band.first && y < band.end)
            drawing::draw_surface_point(surface, x, y, color, [](const Surface& s) {
                return s.pixels;
            });
    };
    if (target != nullptr) {
        plot(*target);
        return 1;
    }
    Surface locked{};
    const int32_t ok = lock_display_surface(locked);
    if (ok != 0) {
        plot(locked);
        unlock_display_surface();
    }
    return ok;
}

bool clip_rect(const Surface& surface, Rect32& rect) noexcept {
    return drawing::clip_rect(surface.clip, rect);
}

bool fill_clipped_rect(Surface* target, const Rect32& rect, uint8_t color) noexcept {
    Rect32 clipped = rect;
    if (target != nullptr) {
        if (!clip_rect(*target, clipped)) {
            return false;
        }
        fill_rect(*target, clipped, color);
        return true;
    }
    Surface locked{};
    if (lock_display_surface(locked) == 0) {
        return false;
    }
    const bool filled = clip_rect(locked, clipped);
    if (filled) {
        fill_rect(locked, clipped, color);
    }
    unlock_display_surface();
    return filled;
}

int32_t light_rect_edges(Surface* target, const Rect32& rect, int32_t level) noexcept {
    if (target != nullptr) {
        for_each_edge(rect, [&](int32_t ax, int32_t ay, int32_t bx, int32_t by) {
            light_clipped_line(target, ax, ay, bx, by, level);
        });
        return 0;
    }
    Surface locked{};
    const int32_t ok = lock_display_surface(locked);
    if (ok != 0) {
        for_each_edge(rect, [&](int32_t ax, int32_t ay, int32_t bx, int32_t by) {
            light_clipped_line(&locked, ax, ay, bx, by, level);
        });
        unlock_display_surface();
    }
    return ok;
}

int32_t shade_rect_level(Surface* target, Rect32* rect, int32_t level) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr) {
        return 0;
    }
    Surface locked{};
    Surface* surface = target;
    if (surface == nullptr) {
        if (lock_display_surface(locked) == 0) {
            return 0;
        }
        surface = &locked;
    }
    assert(!surface_banded(*surface) && "shade_rect_level does not honour a surface's band");
    Rect32 whole{0, 0, display->width, display->height};
    if (rect == nullptr) {
        rect = &whole;
    }
    int32_t result = 1;
    if (clip_rect(*surface, *rect)) {
        const uint8_t* table = nullptr;
        int32_t row = level;
        if (level < 0) {
            row = std::max(level, shade_level_darkest) - shade_level_darkest;
            table = display->shade_table;
        } else {
            row = std::min(level, light_level_brightest);
            table = display->light_table;
        }
        if (table == nullptr) {
            result = 0;
        } else {
            const uint8_t* lut = table + static_cast<ptrdiff_t>(row) * 0x100;
            for (int32_t y = rect->y1; y <= rect->y2; ++y) {
                uint8_t* p = pixel_at(surface->pixels, surface->pitch, rect->x1, y);
                for (int32_t x = rect->x1; x <= rect->x2; ++x, ++p) {
                    const int32_t index = static_cast<int8_t>(*p);
                    if (row != 0 || index >= 0) {
                        *p = lut[index];
                    }
                }
            }
        }
    }
    if (surface == &locked) {
        unlock_display_surface();
    }
    return result;
}

int32_t draw_rect_outline(Surface* target, const Rect32& rect, uint8_t color) noexcept {
    Surface locked{};
    Surface* surface = target;
    if (surface == nullptr) {
        if (lock_display_surface(locked) == 0) {
            return 0;
        }
        surface = &locked;
    }
    for_each_edge(rect, [&](int32_t ax, int32_t ay, int32_t bx, int32_t by) {
        draw_clipped_line(surface, ax, ay, bx, by, color);
    });
    if (surface == &locked) {
        unlock_display_surface();
    }
    return 1;
}

int32_t gray_rect(Surface* target, const Rect32& rect) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || (display->flags & display_flag_gray_table) == 0) {
        return 0;
    }
    Rect32 clipped = rect;
    Surface locked{};
    Surface* surface = target;
    if (surface == nullptr) {
        if (lock_display_surface(locked) == 0) {
            return 0;
        }
        surface = &locked;
    }
    assert(!surface_banded(*surface) && "gray_rect does not honour a surface's band");
    if (clip_rect(*surface, clipped)) {
        remap_rows(
            pixel_at(surface->pixels, surface->pitch, clipped.x1, clipped.y1),
            surface->pitch,
            clipped.x2 - clipped.x1 + 1,
            clipped.y2 - clipped.y1 + 1,
            display->gray_table
        );
    }
    if (surface == &locked) {
        unlock_display_surface();
    }
    return 1;
}

int32_t clear_dithered_rect(Surface* target, const Rect32& rect, int32_t phase) noexcept {
    Surface locked{};
    Surface* surface = target;
    if (surface == nullptr) {
        if (lock_display_surface(locked) == 0) {
            return 0;
        }
        surface = &locked;
    }
    assert(!surface_banded(*surface) && "clear_dithered_rect does not honour a surface's band");
    Rect32 r = rect;
    if (clip_rect(*surface, r)) {
        const int32_t first_aligned = (r.x1 + 3) & ~3;
        const int32_t end_aligned = (r.x2 + 3) & ~3;
        const std::ptrdiff_t limit = static_cast<std::ptrdiff_t>(surface->pitch) * surface->height;
        for (int32_t y = r.y1; y <= r.y2; ++y) {
            const std::ptrdiff_t row = static_cast<std::ptrdiff_t>(surface->pitch) * y;
            auto clear = [&](int32_t x) {
                const std::ptrdiff_t at = row + x;
                if (at >= 0 && at < limit) {
                    surface->pixels[at] = 0;
                }
            };
            for (int32_t x = r.x1 + ((r.x1 + y + phase) & 1); x < first_aligned; x += 2) {
                clear(x);
            }
            const bool even_row = ((phase + y) & 1) == 0;
            for (int32_t x = first_aligned; x < end_aligned; x += 2) {
                clear(even_row ? x : x + 1);
            }
            for (int32_t x = even_row ? end_aligned : end_aligned + 1; x <= r.x2; x += 2) {
                clear(x);
            }
        }
    }
    if (surface == &locked) {
        unlock_display_surface();
    }
    return 1;
}

void draw_font_text(
    uint8_t* pixels,
    int32_t pitch,
    const uint8_t* font,
    const char* text,
    int32_t x,
    int32_t y,
    uint8_t fg,
    uint8_t bg,
    uint8_t transparent
) noexcept {
    // Height, then a signed baseline, the first code and glyph offsets two
    // bytes apart. A height of zero draws no rows.
    PenFrame frame{pixels, pitch};
    const oa::ui::glyph_raster::FrameFields frame_fields{
        static_cast<uint16_t>(offsetof(PenFrame, pixels)),
        static_cast<uint16_t>(offsetof(PenFrame, pitch)),
    };
    const oa::ui::glyph_raster::FontFields font_fields{0, 2, 3, 4, 2};
    oa::ui::glyph_raster::draw(
        reinterpret_cast<uint8_t*>(&frame),
        static_cast<uint32_t>(sizeof(frame)),
        frame_fields,
        font,
        font_fields,
        text,
        x,
        y,
        fg,
        bg,
        transparent,
        0
    );
}

void draw_text(
    Surface* target, const char* text, int32_t x, int32_t y, int32_t max_width
) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || display->font == nullptr || text == nullptr) {
        return;
    }
    const auto* font = static_cast<const uint8_t*>(display->font);
    int32_t width = measure_text_width(font, text);
    char trimmed[text_trim_capacity + 1];
    if (max_width != text_width_unbounded && max_width < width) {
        oa::base::text::copy_padded(trimmed, text, text_trim_capacity);
        trimmed[text_trim_capacity] = 0;
        text = trimmed;
        const size_t length = std::strlen(trimmed);
        char* last = trimmed + (length != 0 ? length - 1 : 0);
        while (length != 0) {
            *last = 0;
            if (last == trimmed) {
                break;
            }
            --last;
            width = measure_text_width(font, trimmed);
            if (max_width >= width) {
                break;
            }
        }
    }
    const Rect32 box{x, y, x + width, y + font_height(font)};
    Surface locked{};
    Surface* surface = target;
    if (surface == nullptr) {
        if (lock_display_surface(locked) == 0) {
            return;
        }
        surface = &locked;
    }
    assert(!surface_banded(*surface) && "draw_text does not honour a surface's band");
    if (rect_inside(box, surface->clip)) {
        draw_font_text(
            surface->pixels,
            surface->pitch,
            font,
            text,
            x,
            y,
            static_cast<uint8_t>(display->text_color),
            static_cast<uint8_t>(display->text_background),
            static_cast<uint8_t>(display->text_transparent)
        );
    }
    if (surface == &locked) {
        unlock_display_surface();
    }
}

} // namespace oa::present
