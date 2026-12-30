// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer palettes, animation cursors and scaled pictures.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/wrap.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/drawing/planes.hpp"
#include "oa/present/drawing/sprite.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"

namespace oa::kingdoms::present::core {
using oa::base::game_math::wrap_add;

void render_write_picture_key(
    const Picture& picture, uint8_t threshold, const PictureAccess& access
) noexcept {
    const auto count = uint32_t{picture.height} * picture.width;
    if (!count)
        return;
    if (!access.resolve)
        not_implemented("resolve picture depth and colour");
    oa::present::drawing::clear_below_depth(
        access.resolve(access.context, picture.data),
        access.resolve(access.context, picture.aux),
        count,
        picture.key,
        threshold
    );
}

namespace {
namespace packed = oa::kingdoms::sim::features::picture;
namespace anim = oa::sim::sprite_animation;
namespace drawing = oa::present::drawing;

using oa::base::game_math::truncate_low32;
constexpr unsigned fraction_bits = 16;

/// Returns the signed 16.16 step as a wrapping increment.
uint32_t sample_step(uint16_t size, int32_t scaled) noexcept {
    const auto extent = static_cast<int32_t>(static_cast<uint32_t>(size) << fraction_bits);
    return static_cast<uint32_t>(extent / scaled);
}

} // namespace

const formats::gaf::Frame* render_frame_pointer(
    const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept {
    return anim::current_frame(packed::load(cursor, sequence));
}

void render_bind_frame_sequence(
    KingdomsFeatureCursor& cursor,
    oa_ref32 reference,
    const formats::gaf::Sequence& sequence,
    int32_t index
) noexcept {
    packed::bind(cursor, &sequence, reference, index);
}

bool render_step_frame(
    KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept {
    return packed::step(cursor, sequence);
}

void render_blit_picture_or_children(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    double sx,
    double sy,
    const PictureAccess& access,
    const CursorDisplay* display
) {
    if (picture.child_count) {
        for (int32_t i = 0; i < picture.child_count; ++i) {
            const auto& child = *access.child(picture, i);
            if (child.child_draw_mode) {
                const auto* current =
                    require_hook(display, "display for blended picture", not_implemented);
                render_blit_picture_blended(&target, child, x, y, sx, sy, access, *current);
            } else {
                render_blit_picture_or_children(target, child, x, y, sx, sy, access, display);
            }
        }
        return;
    }

    const int32_t width = truncate_low32(picture.width * sx);
    const int32_t height = truncate_low32(picture.height * sy);
    if (width <= 0 || height <= 0)
        return;
    const auto left = static_cast<int32_t>(
        static_cast<uint32_t>(x) - static_cast<uint32_t>(truncate_low32(picture.origin_x * sx))
    );
    const auto top = static_cast<int32_t>(
        static_cast<uint32_t>(y) - static_cast<uint32_t>(truncate_low32(picture.origin_y * sy))
    );
    PictureRect src{0, 0, width - 1, height - 1};
    PictureRect dst{left, top, wrap_add(left, src.x2), wrap_add(top, src.y2)};
    const auto dx = sample_step(picture.width, width);
    const auto dy = sample_step(picture.height, height);
    PictureRect clip;
    surface_clip(target, clip, access);
    trim_to_clip(src, dst, clip);
    const auto empty = [](const PictureRect& rect) {
        return rect.x1 > rect.x2 || rect.y1 > rect.y2;
    };
    if (empty(dst) || empty(src))
        return;

    src = {
        truncate_low32(src.x1 / sx),
        truncate_low32(src.y1 / sy),
        truncate_low32(src.x2 / sx),
        truncate_low32(src.y2 / sy)
    };
    const auto* in = access.pixels(picture);
    auto* out = access.pixels(target);
    uint32_t v = static_cast<uint32_t>(src.y1) << fraction_bits;
    for (int32_t row = dst.y1; row <= dst.y2; ++row, v += dy) {
        const int32_t source_row = (static_cast<int32_t>(v) >> fraction_bits) * picture.width;
        const int32_t target_row =
            static_cast<int32_t>(static_cast<uint32_t>(target.pitch) * static_cast<uint32_t>(row));
        uint32_t u = static_cast<uint32_t>(src.x1) << fraction_bits;
        for (int32_t col = dst.x1; col <= dst.x2; ++col, u += dx) {
            const int32_t column = static_cast<int32_t>(u) >> fraction_bits;
            out[target_row + col] = in[source_row + column];
        }
    }
}

int32_t render_write_gaf_row_lengths(
    drawing::RleEncoder& encoder, uint8_t* out, const Picture& picture, const PictureAccess& access
) noexcept {
    return drawing::encode_rle_sprite(access, encoder, out, picture);
}

} // namespace oa::kingdoms::present::core
