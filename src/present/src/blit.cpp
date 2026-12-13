// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/blit.hpp"

#include "oa/present/display.hpp"
#include "oa/present/rle.hpp"
#include "oa/present/surface.hpp"

#include "drawing_access.hpp"
#include "oa/present/drawing/copy.hpp"
#include "oa/present/drawing/display.hpp"
#include "oa/present/drawing/sprite.hpp"
#include "oa/present/drawing/surface.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <span>

namespace oa::present {

namespace {

// Runs `draw` on `target`, or on the locked display surface when it is null.
template <typename Draw>
void with_target(Surface* target, Draw draw) noexcept {
    drawing::with_target(game_drawing, display_context(), target, draw);
}

// The display's alpha table, or null when the display has none to draw through.
const uint8_t* display_alpha_table() noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || (display->flags & display_flag_alpha_table) == 0) {
        return nullptr;
    }
    return display->alpha_table;
}

} // namespace

void trim_to_clip(Rect32& src, Rect32& dst, const Rect32& clip) noexcept {
    drawing::trim_to_clip(src, dst, clip);
}

void trim_to_surface(Rect32& src, Rect32& dst, const Surface& surface) noexcept {
    drawing::trim_to_surface(game_drawing, src, dst, surface);
}

void copy_surface_clipped(Surface& dst, const Surface& src, int32_t x, int32_t y) noexcept {
    assert(!surface_banded(dst) && "surface copies do not honour a surface's band");
    drawing::copy_surface_clipped(game_drawing, dst, src, x, y);
}

void copy_surface_keyed(
    Surface& dst, const Surface& src, int32_t x, int32_t y, uint8_t key
) noexcept {
    assert(!surface_banded(dst) && "surface copies do not honour a surface's band");
    drawing::copy_surface_keyed(game_drawing, dst, src, x, y, key);
}

void copy_rect(
    Surface& dst, const Surface& src, const Rect32& src_rect, const Rect32& dst_pos
) noexcept {
    drawing::copy_rect(game_drawing, dst, src, src_rect, dst_pos);
}

void copy_rect_keyed(
    Surface& dst, const Surface& src, const Rect32& src_rect, const Rect32& dst_pos, uint8_t key
) noexcept {
    drawing::copy_rect_keyed(game_drawing, dst, src, src_rect, dst_pos, key);
}

void copy_tile(Surface& dst, int32_t x, int32_t y, const uint8_t* tile) noexcept {
    assert(!surface_banded(dst) && "tile copies do not honour a surface's band");
    drawing::copy_tile(game_drawing, dst, x, y, tile, tile_size);
}

void blit_surface(Surface* dst, const Surface* src, int32_t x, int32_t y) noexcept {
    if (dst != nullptr && src != nullptr) {
        copy_surface_clipped(*dst, *src, x - src->origin_x, y - src->origin_y);
        return;
    }
    if (dst == nullptr && src == nullptr) {
        return;
    }
    Surface locked{};
    if (lock_display_surface(locked) == 0) {
        return;
    }
    if (dst == nullptr) {
        copy_surface_clipped(locked, *src, x - src->origin_x, y - src->origin_y);
    } else {
        copy_surface_clipped(*dst, locked, x, y);
    }
    unlock_display_surface();
}

void blit_surface_keyed(
    Surface* dst, const Surface& src, int32_t x, int32_t y, uint8_t key
) noexcept {
    with_target(dst, [&](Surface& target) {
        copy_surface_keyed(target, src, x - src.origin_x, y - src.origin_y, key);
    });
}

void blit_rect(
    Surface* dst, const Surface& src, const Rect32& src_rect, const Rect32& dst_pos
) noexcept {
    with_target(dst, [&](Surface& target) {
        drawing::blit_rect(game_drawing, target, src, src_rect, dst_pos);
    });
}

void blit_rect_keyed(
    Surface* dst, const Surface& src, const Rect32& src_rect, const Rect32& dst_pos, uint8_t key
) noexcept {
    with_target(dst, [&](Surface& target) {
        copy_rect_keyed(target, src, src_rect, dst_pos, key);
    });
}

void blit_tile(Surface* dst, int32_t x, int32_t y, const uint8_t* tile) noexcept {
    with_target(dst, [&](Surface& target) { copy_tile(target, x, y, tile); });
}

void draw_sprite(Surface* target, const Sprite* sprite, int32_t x, int32_t y) noexcept {
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite(game_drawing, surface, sprite, x, y, display_alpha_table());
    });
}

void draw_sprite_blended(Surface* target, const Sprite* sprite, int32_t x, int32_t y) noexcept {
    const uint8_t* table = display_alpha_table();
    if (table == nullptr) {
        return;
    }
    draw_sprite_blended_through(target, sprite, x, y, table);
}

void draw_sprite_blended_through(
    Surface* target, const Sprite* sprite, int32_t x, int32_t y, const uint8_t* table
) noexcept {
    if (table == nullptr) {
        return;
    }
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite_blended(game_drawing, surface, sprite, x, y, table);
    });
}

void draw_sprite_lit(
    Surface* target, const Sprite* sprite, int32_t x, int32_t y, int32_t level
) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || (display->flags & display_flag_light_table) == 0) {
        return;
    }
    const uint8_t* table = display->light_table;
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite_lit(
            game_drawing, surface, sprite, x, y, level, table, display_alpha_table()
        );
    });
}

void draw_sprite_shadow(Surface* target, const Sprite* sprite, int32_t x, int32_t y) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || (display->flags & display_flag_light_table) == 0) {
        return;
    }
    const uint8_t* table = display->light_table;
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite_shadow(game_drawing, surface, sprite, x, y, table, shade_ramp_base);
    });
}

void draw_sprite_opaque(Surface* target, const Sprite* sprite, int32_t x, int32_t y) noexcept {
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite_opaque(game_drawing, surface, sprite, x, y, display_alpha_table());
    });
}

void draw_sprite_gray(Surface* target, const Sprite* sprite, int32_t x, int32_t y) noexcept {
    const DisplayContext* display = display_context();
    if (display == nullptr || (display->flags & display_flag_gray_table) == 0 ||
        sprite == nullptr || sprite->encoding != OA_SPRITE_RAW) {
        return;
    }
    const uint8_t* table = display->gray_table;
    with_target(target, [&](Surface& surface) {
        drawing::draw_sprite_gray(game_drawing, surface, sprite, x, y, table);
    });
}

void erase_sprite_dithered(
    Surface* target, const Sprite* sprite, int32_t x, int32_t y, int32_t phase
) noexcept {
    if (sprite == nullptr || sprite->encoding != OA_SPRITE_RAW) {
        return;
    }
    with_target(target, [&](Surface& surface) {
        drawing::erase_sprite_dithered(game_drawing, surface, sprite, x, y, phase);
    });
}

void sprite_from_surface(Sprite& sprite, const Surface& surface) noexcept {
    sprite.width = static_cast<uint16_t>(surface.pitch);
    sprite.height = static_cast<uint16_t>(surface.height);
    sprite.data = surface.pixels;
    sprite.origin_x = surface.origin_x;
    sprite.origin_y = surface.origin_y;
    sprite.key = 0xFF;
    sprite.encoding = OA_SPRITE_RAW;
    sprite.child_count = 0;
    sprite.child_draw_mode = 0;
}

void sprite_from_surface_keyed(Sprite& sprite, const Surface& surface, uint8_t key) noexcept {
    sprite_from_surface(sprite, surface);
    sprite.key = key;
}

uint16_t sprite_width(const Sprite& sprite) noexcept {
    return sprite.width;
}

void clear_sprite(Sprite& sprite, uint8_t color) noexcept {
    if (sprite.encoding != OA_SPRITE_RAW) {
        return;
    }
    const std::size_t size = static_cast<std::size_t>(sprite.width) * sprite.height;
    auto* pixels = static_cast<uint8_t*>(sprite.data);
    for (std::size_t i = 0; i < size; ++i) {
        pixels[i] = color;
    }
    if (sprite.aux != nullptr) {
        auto* aux = static_cast<uint8_t*>(sprite.aux);
        for (std::size_t i = 0; i < size; ++i) {
            aux[i] = 0;
        }
    }
}

void capture_under_sprite(
    const Surface& screen, const Sprite& sprite, int32_t x, int32_t y
) noexcept {
    Surface view{};
    surface_from_sprite(view, sprite);
    const Rect32 dst_pos{0, 0, view.width - 1, view.height - 1};
    const Rect32 src_rect{
        x - sprite.origin_x,
        y - sprite.origin_y,
        view.width - sprite.origin_x - 1 + x,
        view.height - sprite.origin_y - 1 + y
    };
    copy_rect(view, screen, src_rect, dst_pos);
}

void draw_displacement_sprite(Surface* target, Sprite& sprite, int32_t x, int32_t y) noexcept {
    const std::size_t size = static_cast<std::size_t>(sprite.width) * sprite.height;
    auto* background = static_cast<uint8_t*>(sprite.aux);
    const auto* offsets = static_cast<const uint8_t*>(sprite.data);
    if (target != nullptr) {
        Sprite captured = sprite;
        captured.data = sprite.aux;
        capture_under_sprite(*target, captured, x, y);
    }
    uint8_t* out = background + size;
    for (std::size_t i = 0; i < size; ++i) {
        const auto offset =
            static_cast<int16_t>(static_cast<uint16_t>(offsets[i * 2] | (offsets[i * 2 + 1] << 8)));
        out[i] = offset == displacement_transparent
                     ? sprite.key
                     : background[static_cast<std::ptrdiff_t>(i) + offset];
    }
    void* saved = sprite.data;
    sprite.data = out;
    draw_sprite(target, &sprite, x, y);
    sprite.data = saved;
}

void clear_unkeyed_pixels(Sprite& sprite) noexcept {
    auto* pixels = static_cast<uint8_t*>(sprite.data);
    const std::size_t size = static_cast<std::size_t>(sprite.height) * sprite.width;
    for (std::size_t i = 0; i < size; ++i) {
        if (pixels[i] != sprite.key) {
            pixels[i] = 0;
        }
    }
}

void stamp_sprite_mask(const Sprite& src, Sprite& dst, int32_t x, int32_t y) noexcept {
    int32_t src_col = x + (src.origin_x - dst.origin_x);
    int32_t dst_row = (dst.origin_y - src.origin_y) - y;
    int32_t src_row = 0;
    if (dst_row < 0) {
        src_row = -dst_row;
        dst_row = 0;
    }
    int32_t dst_col = -src_col;
    if (dst_col < 0) {
        dst_col = 0;
    } else {
        src_col = 0;
    }
    int32_t width = dst.width;
    if (static_cast<int32_t>(src.width) - src_col <= static_cast<int32_t>(dst.width)) {
        width = src.width - src_col;
    }
    if (width <= 0) {
        return;
    }
    const auto* in_pixels = static_cast<const uint8_t*>(src.data);
    auto* out_pixels = static_cast<uint8_t*>(dst.data);
    for (; src_row < src.height && dst_row < dst.height; ++dst_row, ++src_row) {
        uint8_t* out = out_pixels + static_cast<std::ptrdiff_t>(dst.width) * dst_row + dst_col;
        const uint8_t* in = in_pixels + static_cast<std::ptrdiff_t>(src.width) * src_row + src_col;
        for (int32_t i = 0; i < width; ++i) {
            if (in[i] != src.key) {
                out[i] = dst.key;
            }
        }
    }
}

} // namespace oa::present
