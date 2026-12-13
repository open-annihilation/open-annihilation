// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/rle.hpp"

#include "drawing_access.hpp"
#include "oa/present/drawing/rle.hpp"

#include <cstddef>

namespace oa::present {

int32_t encode_rle_sprite(RleEncoder& encoder, uint8_t* out, const Sprite& sprite) noexcept {
    return drawing::encode_rle_sprite(game_drawing, encoder, out, sprite);
}

bool decode_rle_rows(
    uint8_t* dst,
    int32_t pitch,
    const Rect32& dst_rect,
    std::span<const uint8_t> stream,
    const Rect32& src_rect
) noexcept {
    return drawing::decode_rle_rows(dst, pitch, dst_rect, stream, src_rect);
}

bool decode_rle_rows_blended(
    uint8_t* dst,
    int32_t pitch,
    const Rect32& dst_rect,
    std::span<const uint8_t> stream,
    const Rect32& src_rect,
    const uint8_t* table
) noexcept {
    return drawing::decode_rle_rows_blended(dst, pitch, dst_rect, stream, src_rect, table);
}

void copy_rect_blended(
    Surface& dst,
    const Surface& src,
    const Rect32& src_rect,
    const Rect32& dst_rect,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::copy_rect_blended(game_drawing, dst, src, src_rect, dst_rect, key, table);
}

void remap_under_mask(
    Surface& dst,
    const Surface& src,
    const Rect32& src_rect,
    const Rect32& dst_rect,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::remap_under_mask(game_drawing, dst, src, src_rect, dst_rect, key, table);
}

bool decode_rle_rows_shaded(
    uint8_t* dst,
    int32_t pitch,
    const Rect32& dst_rect,
    std::span<const uint8_t> stream,
    const Rect32& src_rect,
    const uint8_t* table
) noexcept {
    return drawing::decode_rle_rows_shaded(
        dst, pitch, dst_rect, stream, src_rect, table, shade_ramp_base
    );
}

void copy_rect_shaded(
    Surface& dst,
    const Surface& src,
    const Rect32& src_rect,
    const Rect32& dst_rect,
    uint8_t key,
    const uint8_t* table
) noexcept {
    drawing::copy_rect_shaded(
        game_drawing, dst, src, src_rect, dst_rect, key, table, shade_ramp_base
    );
}

bool decode_rle_rows_remapped(
    uint8_t* dst,
    int32_t pitch,
    const Rect32& dst_rect,
    std::span<const uint8_t> stream,
    const Rect32& src_rect,
    const uint8_t* table
) noexcept {
    return drawing::decode_rle_rows_remapped(dst, pitch, dst_rect, stream, src_rect, table);
}

} // namespace oa::present
