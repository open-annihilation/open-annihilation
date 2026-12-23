// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer palettes, animation cursors and scaled pictures.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/game_math.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/present/drawing/planes.hpp"
#include "oa/present/drawing/sprite.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/sim/sprite_animation.hpp"
#include "oa/kingdoms/present/core/require_hook.hpp"
#include "oa/kingdoms/sim/features/picture_cursor.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

namespace oa::kingdoms::present::core {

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

Picture* render_alloc_two_plane_picture(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
) {
    constexpr auto maximum = std::numeric_limits<uint16_t>::max();
    constexpr auto limit = (std::numeric_limits<uint32_t>::max() - sizeof(Picture)) / 2;
    std::size_t plane{};
    if (!oa::present::model_pipeline::two_plane_size(width, height, maximum, limit, plane))
        return nullptr;
    if (!allocate || !access.refer)
        not_implemented("picture plane storage");

    auto* block = static_cast<uint8_t*>(allocate(context, name, sizeof(Picture) + 2 * plane));
    if (!block)
        return nullptr;
    // Lay out byte offsets first. The caller's references need not be consecutive.
    auto* picture = reinterpret_cast<Picture*>(block);
    Picture header{};
    header.key = picture->key;
    oa::present::drawing::create_two_planes(header, width, height, [](std::size_t) {
        return static_cast<PictureReference>(sizeof(Picture));
    });
    header.data = access.refer(access.context, block + header.data);
    header.aux = access.refer(access.context, block + header.aux);
    *picture = header;
    return picture;
}

void render_fill_picture_plane(
    const Picture& picture, uint8_t colour, const PictureAccess& access
) noexcept {
    oa::present::drawing::clear_sprite(
        picture, picture_encoding_pixels, colour, [&](PictureReference ref) {
            if (!access.resolve)
                not_implemented("resolve picture plane");
            return access.resolve(access.context, ref);
        }
    );
}

void render_blit_nonkey_pixels(
    const Picture& source,
    const Picture& destination,
    int32_t x,
    int32_t y,
    const PictureAccess& access
) noexcept {
    if (!access.resolve)
        not_implemented("resolve picture mask");
    oa::present::drawing::stamp_sprite_mask(access, source, destination, x, y);
}

namespace {
namespace packed = oa::kingdoms::sim::features::picture;
namespace anim = oa::sim::sprite_animation;
namespace drawing = oa::present::drawing;

using oa::base::game_math::truncate_low32;
constexpr unsigned fraction_bits = 16;
constexpr uint32_t bytes_per_sample = 2;

/// Acquires the renderer before touching either palette.
oa_ref32 acquire(const HeldPaletteHooks& hooks) {
    auto& holder = require_hook(hooks.holder, "renderer holder", not_implemented)(hooks.context);
    return require_hook(hooks.acquire, "acquire renderer", not_implemented)(hooks.context, holder);
}

/// Gets the current holder again when leaving the renderer lock.
void leave(const HeldPaletteHooks& hooks) {
    auto& holder = hooks.holder(hooks.context);
    require_hook(hooks.leave, "leave renderer", not_implemented)(hooks.context, holder);
}

/// Returns the signed 16.16 step as a wrapping increment.
uint32_t sample_step(uint16_t size, int32_t scaled) noexcept {
    const auto extent = static_cast<int32_t>(static_cast<uint32_t>(size) << fraction_bits);
    return static_cast<uint32_t>(extent / scaled);
}

/// Converts the hotspot and length to inclusive screen edges with 32-bit wraparound.
int32_t edge(int32_t start, int32_t delta) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(start) + static_cast<uint32_t>(delta));
}

} // namespace

int32_t render_replace_held_palette(
    oa_ref32& held,
    PaletteDisplay& display,
    const ImageColour* colours,
    int32_t first,
    int32_t count,
    PaletteLock& lock,
    const HeldPaletteHooks& hooks
) {
    const auto device = acquire(hooks);
    if (held)
        require_hook(hooks.release, "release held palette", not_implemented)(
            hooks.context, device, held
        );
    held = require_hook(hooks.create, "create held palette", not_implemented)(
        hooks.context, device, colours
    );
    const auto result = render_copy_palette_run(display, colours, first, count, lock);
    leave(hooks);
    return result;
}

void render_release_held_palette(oa_ref32& held, const HeldPaletteHooks& hooks) {
    if (!held)
        return;
    const auto device = acquire(hooks);
    require_hook(hooks.release, "release held palette", not_implemented)(
        hooks.context, device, held
    );
    leave(hooks);
}

const formats::gaf::Frame* render_frame_pointer(
    const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept {
    return anim::current_frame(packed::load(cursor, sequence));
}

int32_t render_store_frame_index(
    KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence, int32_t index
) noexcept {
    const auto playback = packed::load(cursor, sequence);
    if (!playback.sequence || index >= static_cast<int32_t>(playback.sequence->frames.size()))
        return 0;
    cursor.frame = static_cast<uint16_t>(index);
    return 1;
}

uint16_t render_frame_delay(
    const KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence
) noexcept {
    return anim::frame_duration(packed::load(cursor, sequence));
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

void render_step_frame_by_time(
    KingdomsFeatureCursor& cursor, const formats::gaf::Sequence* sequence, int16_t delta
) noexcept {
    auto playback = packed::load(cursor, sequence);
    anim::advance_elapsed_unbounded(playback, delta);
    packed::store(cursor, playback, playback.active() ? cursor.sequence : 0);
}

void render_picture_header_size(
    const AssetStore& assets,
    std::string_view path,
    std::string_view name,
    uint32_t& height,
    uint32_t& width
) {
    height = 0;
    width = 0;
    const auto file = assets.read_if_present(path);
    if (!file)
        return;
    if (const auto header = formats::gaf::first_frame_info(file->bytes, name)) {
        height = header->height;
        width = header->width;
    }
}

oa_ref32 render_load_picture(
    ImageBuffers& images, const AssetStore& assets, std::string_view path, std::string_view name
) {
    const auto file = assets.read_if_present(path);
    if (!file)
        return 0;
    const auto header = formats::gaf::first_frame_info(file->bytes, name);
    if (!header || header->data_offset > file->bytes.size())
        return 0;

    const uint32_t pixels = static_cast<uint32_t>(header->width) * header->height;
    if (pixels > formats::gaf::limit::pixels_per_frame)
        return 0;
    const auto data = std::span(file->bytes).subspan(header->data_offset);
    const auto size = std::min<std::size_t>(pixels * bytes_per_sample, data.size());
    const auto block = images.allocate(sizeof(Picture));
    const auto samples = images.allocate(size);
    const Picture picture{
        header->width,
        header->height,
        header->origin_x,
        header->origin_y,
        header->transparency_index,
        header->format,
        header->layer_count,
        header->special_render_flag,
        header->reserved,
        samples,
        header->aux_plane_slot
    };
    std::memcpy(images.bytes(block).data(), &picture, sizeof picture);
    std::copy_n(data.begin(), size, images.bytes(samples).begin());
    return block;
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
    PictureRect dst{left, top, edge(left, src.x2), edge(top, src.y2)};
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

uint8_t*
render_emit_gaf_literal(drawing::RleEncoder& encoder, uint8_t* out, int32_t count) noexcept {
    return drawing::emit_literal_runs(encoder, out, count);
}

uint8_t* render_emit_gaf_repeat_or_skip(
    drawing::RleEncoder& encoder, uint8_t* out, int32_t count, uint8_t colour, uint8_t key
) noexcept {
    return drawing::emit_repeat_runs(encoder, out, count, colour, key);
}

int32_t render_encode_gaf_row(
    drawing::RleEncoder& encoder, uint8_t* out, const uint8_t* row, int32_t width, uint8_t key
) noexcept {
    return drawing::encode_rle_row(encoder, out, row, width, key);
}

} // namespace oa::kingdoms::present::core
