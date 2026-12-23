// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed picture spans, picture surfaces and the software cursor's draw.
#include "oa/kingdoms/present/core.hpp"

#include "oa/present/drawing/sprite.hpp"
#include "oa/present/drawing/surface.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <utility>

namespace oa::kingdoms::present::core {
namespace {

namespace drawing = oa::present::drawing;
constexpr uint8_t extended_length = 0x80;
constexpr uint8_t high_length_bits = 0x7f;
constexpr int32_t cursor_thread_running = 1;

/// Draws one row. The command limit is the row length, but a clipped
/// literal may read on into the bytes that follow the row.
void draw_runs(
    std::span<uint8_t> out,
    std::span<const uint8_t> data,
    size_t length,
    int32_t left,
    int32_t right
) noexcept {
    size_t at = 0;
    size_t column = 0;
    int32_t x = 0;
    while (at < length) {
        const int32_t skip = data[at++];
        if (left > 0) {
            // Left clipping ends at the first skip or at the clip edge,
            // whichever comes first. It advances the input only.
            x = std::min(skip, left);
            at += static_cast<size_t>(x);
            left = 0;
        } else {
            x += skip;
            column += static_cast<size_t>(skip);
        }
        // A literal count is used only if a data byte follows it.
        if (x > right || at + 1 >= length)
            return;
        const int32_t count = data[at++];
        const auto size =
            static_cast<size_t>(std::min<int64_t>(count, static_cast<int64_t>(right) - x + 1));
        if (column > out.size() || size > out.size() - column || size > data.size() - at)
            return;
        std::memcpy(out.data() + column, data.data() + at, size);
        at += size;
        column += size;
        x += static_cast<int32_t>(size);
        if (x > right)
            return;
    }
}

/// Resolves a required display record.
template <class T>
T& record(const PictureAccess& access, oa_ref32 reference) noexcept {
    if (!access.resolve)
        not_implemented("resolve picture reference");
    auto* result = access.resolve(access.context, reference);
    if (!result)
        not_implemented("resolve cursor record");
    return *reinterpret_cast<T*>(result);
}

/// Resolves a display table when the display has one.
const uint8_t* table(const PictureAccess& access, oa_ref32 reference) noexcept {
    return reference ? access.resolve(access.context, reference) : nullptr;
}
} // namespace

void trim_to_clip(PictureRect& source, PictureRect& destination, const PictureRect& clip) noexcept {
    drawing::trim_to_clip(source, destination, clip);
}

void render_blit_frame_tree(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    uint32_t leaf,
    const PictureAccess& access,
    const CursorDisplay& display,
    const CursorHooks& hooks
) noexcept {
    const auto encoded = [&](PictureSurface& dst,
                             const Picture& part,
                             const PictureRect& to,
                             const PictureRect& from) {
        if (!hooks.runs)
            not_implemented("picture runs");
        const auto rows = hooks.runs(hooks.context, part.data);
        if (part.encoding == picture_encoding_alternating_runs) {
            const size_t bytes = static_cast<size_t>(dst.pitch) * static_cast<size_t>(dst.height);
            render_blit_span_row({access.pixels(dst), bytes}, dst.pitch, to, rows, from);
        } else {
            // A short stream ends the draw. Never retry it without the store's bound.
            (void)gui_blit_encoded_row_data(access.pixels(dst), dst.pitch, to, rows, from);
        }
        return true;
    };
    drawing::draw_sprite(
        access,
        target,
        &picture,
        x,
        y,
        table(access, display.alpha),
        static_cast<uint8_t>(leaf) != 0,
        encoded
    );
}

void render_blit_radar_frame(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display,
    const CursorHooks& hooks
) noexcept {
    // Children use the keyed draw, including its alternating-run form.
    if (picture.child_count != 0) {
        render_blit_frame_tree(target, picture, x, y, 0, access, display, hooks);
        return;
    }
    drawing::draw_sprite_opaque(access, target, &picture, x, y, table(access, display.alpha));
}

void draw_sprite_lit(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    int32_t level,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept {
    drawing::draw_sprite_lit(
        access,
        target,
        &picture,
        x,
        y,
        level,
        table(access, display.light),
        table(access, display.alpha)
    );
}

void render_blit_frame(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept {
    drawing::draw_sprite_blended(access, target, &picture, x, y, table(access, display.alpha));
}

void draw_sprite_gray(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    const PictureAccess& access,
    const CursorDisplay& display
) noexcept {
    drawing::draw_sprite_gray(access, target, &picture, x, y, table(access, display.gray));
}

void erase_sprite_dithered(
    PictureSurface& target,
    const Picture& picture,
    int32_t x,
    int32_t y,
    int32_t phase,
    const PictureAccess& access
) noexcept {
    drawing::erase_sprite_dithered(access, target, &picture, x, y, phase);
}

void surface_from_sprite(
    PictureSurface& surface, const Picture& picture, const PictureAccess& access
) noexcept {
    drawing::surface_from_sprite(access, surface, picture);
}

void reset_clip(PictureSurface& surface, const PictureAccess& access) noexcept {
    drawing::reset_clip(access, surface);
}

void init_surface(
    PictureSurface& surface,
    int32_t width,
    int32_t height,
    int32_t pitch,
    uint8_t* pixels,
    const PictureAccess& access
) noexcept {
    drawing::init_surface(access, surface, width, height, pitch, pixels);
}

PictureRect* surface_clip(
    const PictureSurface& surface, PictureRect& out, const PictureAccess& access
) noexcept {
    out = drawing::surface_clip(access, surface);
    return &out;
}

void set_surface_clip(
    PictureSurface& surface,
    int32_t left,
    int32_t top,
    int32_t right,
    int32_t bottom,
    const PictureAccess& access
) noexcept {
    drawing::set_surface_clip(access, surface, {left, top, right, bottom});
}

void blit_rect(
    PictureSurface& target,
    const PictureSurface& source,
    const PictureRect& box,
    const PictureRect& position,
    const PictureAccess& access
) noexcept {
    drawing::blit_rect(access, target, source, box, position);
}

void render_blit_span_row(
    std::span<uint8_t> pixels,
    int32_t pitch,
    const PictureRect& dst,
    std::span<const uint8_t> rows,
    const PictureRect& src
) noexcept {
    if (dst.x1 < 0 || dst.x1 >= pitch || dst.y1 < 0)
        return;
    const auto stride = static_cast<size_t>(pitch);
    size_t y = static_cast<size_t>(dst.y1);
    for (int64_t row = 0; row <= src.y2; ++row) {
        if (rows.empty())
            return;
        size_t length = rows.front();
        rows = rows.subspan(1);
        if ((length & extended_length) != 0) {
            if (rows.empty())
                return;
            length = ((length & high_length_bits) << 8) | rows.front();
            rows = rows.subspan(1);
        }
        if (length > rows.size())
            return;
        if (row >= src.y1) {
            if (y >= pixels.size() / stride)
                return;
            draw_runs(
                pixels.subspan(y * stride).subspan(static_cast<size_t>(dst.x1)),
                rows,
                length,
                src.x1,
                src.x2
            );
            ++y;
        }
        rows = rows.subspan(length);
    }
}

void save_cursor_sample(const CursorDisplay& display, CursorSample& sample) noexcept {
    sample = display.sample;
}

void restore_cursor_sample(CursorDisplay& display, const CursorSample& sample) noexcept {
    display.sample = sample;
}

void draw_software_cursor(
    const CursorDisplay& display, const PictureAccess& access, const CursorHooks& hooks
) noexcept {
    if (display.threaded == cursor_thread_running || display.hide_count > 0)
        return;
    CursorSample sample{};
    save_cursor_sample(display, sample);
    auto& active = record<PictureSurface>(access, display.active);
    const auto& picture = record<Picture>(access, display.picture);
    render_blit_frame_tree(active, picture, sample.x, sample.y, 0, access, display, hooks);
}

int32_t begin_cursor_update(PictureSurface&) noexcept {
    return 1;
}

int32_t end_cursor_update(const PictureSurface&, const CursorArea&, const CursorArea*) noexcept {
    return 1;
}

PictureSurface* create_surface(
    const char* name,
    int32_t width,
    int32_t height,
    const PictureAccess& access,
    SurfaceAllocator allocate,
    void* context
) {
    if (!allocate || !access.refer)
        not_implemented("picture surface storage");
    if (width < 0 || height < 0)
        return nullptr;
    return drawing::create_surface(access, width, height, [&](std::size_t count) {
        PictureSurface* surface{};
        if (count <= std::numeric_limits<uint32_t>::max() - sizeof(PictureSurface))
            surface = static_cast<PictureSurface*>(
                allocate(context, name, sizeof(PictureSurface) + count)
            );
        auto* pixels = surface ? reinterpret_cast<uint8_t*>(surface + 1) : nullptr;
        return std::pair{surface, pixels};
    });
}

bool release_picture_surface(PictureSurface* surface) noexcept {
    if (!surface || !(surface->flags & picture_surface_in_memory))
        return false;
    std::free(surface);
    return true;
}

std::span<const std::string_view> pending_render_core_01() noexcept {
    static constexpr std::string_view pending[] = {
        "draw_sprite_shadow (shared drawing needs inverted clips)",
        "composite_depth_sprite (shared drawing needs the full source extent)",
        "capture_under_sprite (shared drawing needs surface to picture capture)"
    };
    return pending;
}

} // namespace oa::kingdoms::present::core
