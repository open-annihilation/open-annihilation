// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Software cursor drawing, frame transfers and texture levels.

#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"
#include "oa/base/game_math.hpp"
#include "oa/kingdoms/present/palette.hpp"

#include <algorithm>
#include <bit>
#include <cstring>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_18() noexcept {
    return {};
}

namespace {

constexpr int32_t pixel_bytes = sizeof(uint16_t);
constexpr int32_t group_pixels = 4;
constexpr uint32_t lock_wait = 1;
constexpr uint32_t frame_owner = 0x1234;

/// Reads a complete block without requiring alignment of the display.
template <class T>
T read_block(const void* block) {
    T value;
    std::memcpy(&value, block, sizeof value);
    return value;
}

/// Resolves a first row only when pixels are needed.
uint8_t* resolve(const FrameHooks& hooks, oa_ref32 ref) {
    if (!hooks.pixels)
        not_implemented("frame pixels");
    return hooks.pixels(hooks.context, ref);
}

/// Subtracts screen coordinates with signed wrap.
int32_t difference(int32_t a, int32_t b) {
    return static_cast<int32_t>(uint32_t(a) - uint32_t(b));
}

/// Copies in forward groups, keeping each group intact even for overlapping rows.
template <class Word>
void copy_groups(uint8_t* dst, const uint8_t* src, uint32_t bytes) {
    while (bytes >= sizeof(Word)) {
        const Word word = read_block<Word>(src);
        std::memcpy(dst, &word, sizeof word);
        dst += sizeof word;
        src += sizeof word;
        bytes -= sizeof word;
    }
    while (bytes != 0) {
        *dst++ = *src++;
        --bytes;
    }
}

} // namespace

oa_ref32 SoftwareBackend::lock_bits(const KingdomsSoftwareBackend& backend, int32_t& pitch) {
    const auto mode = draw_settings(backend);
    constexpr int32_t bits_per_byte = 8;
    pitch = static_cast<int32_t>(uint32_t(mode.depth / bits_per_byte) * mode.width);
    return software_fields(backend).display.frame;
}

oa::present::drawing::Plane<FrameSample>
frame_plane(uint8_t* pixels, int32_t pitch, int32_t width, int32_t height) noexcept {
    return {
        reinterpret_cast<FrameSample*>(pixels),
        static_cast<int32_t>(uint32_t(pitch) * pixel_bytes),
        width,
        height
    };
}

bool cursor_reaches_columns(int32_t x, int32_t width, int32_t right) noexcept {
    const int32_t far_x = static_cast<int32_t>(uint32_t(x) + uint32_t(width));
    return std::min(far_x, right) > std::max(x, 0);
}

CursorExtent drawn_extent(const CursorShape& cursor) noexcept {
    using oa::base::game_math::truncate_low32;
    return {
        truncate_low32(
            double(cursor.width) * std::bit_cast<float>(static_cast<uint32_t>(cursor.scale_x))
        ),
        truncate_low32(
            double(cursor.height) * std::bit_cast<float>(static_cast<uint32_t>(cursor.scale_y))
        )
    };
}

void copy_sample_pairs(FrameSample* out, const FrameSample* in, int32_t width) noexcept {
    copy_groups<uint32_t>(
        reinterpret_cast<uint8_t*>(out),
        reinterpret_cast<const uint8_t*>(in),
        static_cast<uint32_t>(width) * pixel_bytes
    );
}

void put_cached_sample(FrameSample* out, FrameSample in) noexcept {
    if (oa::base::bytes::load_le16(in.bytes) != 0)
        *out = in;
}

void put_opaque_sample(FrameSample* out, FrameSample in) noexcept {
    constexpr uint16_t opaque = 0x8000;
    if ((oa::base::bytes::load_le16(in.bytes) & opaque) != 0)
        *out = in;
}

uint8_t render_lock_or_cached_bits(
    const KingdomsSoftwareBackend& backend,
    uint8_t request,
    oa_ref32& pixels,
    int32_t& pitch,
    const FrameHooks& hooks
) {
    const auto state = software_fields(backend).display;
    if (!fullscreen(backend) || !request) {
        pixels = state.frame;
        pitch = draw_settings(backend).width;
        return 1;
    }
    if (!hooks.lock)
        not_implemented("surface lock");
    SurfaceDescription surface{};
    surface.size = sizeof surface;
    if (hooks.lock(hooks.context, state.primary, surface, lock_wait) < 0)
        return 0;
    pixels = surface.pixels;
    pitch = surface.pitch / pixel_bytes;
    return 1;
}

void render_unlock_surface_if_flag(
    const KingdomsSoftwareBackend& backend, uint8_t request, const FrameHooks& hooks
) {
    if (fullscreen(backend) && request) {
        if (!hooks.unlock)
            not_implemented("surface unlock");
        hooks.unlock(hooks.context, software_fields(backend).display.primary);
    }
}

namespace {

/// Holds the cursor update lock. Only the draw that took the free lock signals on exit.
class FrameGuard {
  public:

    /// Waits for a different owner, allowing nested frame operations.
    explicit FrameGuard(PaletteLock& lock) : lock_(lock) {
        const auto& hooks = lock.hooks;
        if (!hooks.exchange)
            not_implemented("frame exchange");
        while (hooks.exchange(hooks.context, frame_owner)) {
            if (lock.owner == frame_owner)
                return;
            if (!hooks.wait)
                not_implemented("frame wait");
            hooks.wait(hooks.context);
        }
        lock.owner = frame_owner;
        acquired_ = true;
    }

    /// Releases the owner tag before the lock word.
    ~FrameGuard() {
        if (!acquired_)
            return;
        lock_.owner = 0;
        const auto& hooks = lock_.hooks;
        hooks.exchange(hooks.context, 0);
        if (!hooks.signal)
            not_implemented("frame signal");
        hooks.signal(hooks.context);
    }

  private:

    PaletteLock& lock_;
    bool acquired_{};
};

/// Saves and draws the cursor on entry or restores the background on exit.
void update_frame(
    KingdomsSoftwareBackend& backend, PaletteLock& lock, const FrameHooks& hooks, bool entering
) {
    const FrameGuard guard(lock);
    if ((backend.draw.draw_mark != 0) == entering)
        return;
    oa_ref32 pixels{};
    int32_t pitch{};
    if (fullscreen(backend) && read_block<CursorShape>(backend.draw.stored_words).texture &&
        render_lock_or_cached_bits(backend, 1, pixels, pitch, hooks)) {
        namespace drawing = oa::present::drawing;
        auto fields = software_fields(backend);
        const auto& state = fields.frame;
        const auto cursor = read_block<CursorShape>(backend.draw.stored_words);
        const auto mode = draw_settings(backend);
        const int32_t x = difference(state.cursor_x, cursor.hot_x);
        const int32_t y = difference(state.cursor_y, cursor.hot_y);
        auto frame = frame_plane(resolve(hooks, pixels), pitch, mode.width, mode.height);
        auto under =
            frame_plane(resolve(hooks, state.saved[0]), cursor.width, cursor.width, cursor.height);
        if (entering) {
            drawing::save_under(under, frame, x, y, copy_sample_pairs);
            if (cursor_reaches_columns(x, cursor.width, mode.width)) {
                fields.frame.phase = 1;
                set_software_fields(backend, fields);
            }
            const auto extent = drawn_extent(cursor);
            if (cursor_reaches_columns(x, extent.width, mode.width)) {
                const auto shape = frame_plane(
                    resolve(hooks, state.cursor), cursor.width, extent.width, extent.height
                );
                drawing::paint_cursor(frame, shape, x, y, put_cached_sample);
            }
        } else if (state.phase) {
            drawing::restore_under(frame, under, x, y, copy_sample_pairs);
        }
        render_unlock_surface_if_flag(backend, 1, hooks);
    }
    backend.draw.draw_mark = entering;
}

} // namespace

void SoftwareBackend::lock_frame(
    KingdomsSoftwareBackend& backend, PaletteLock& lock, const FrameHooks& hooks
) {
    update_frame(backend, lock, hooks, true);
}

void SoftwareBackend::unlock_frame(
    KingdomsSoftwareBackend& backend, PaletteLock& lock, const FrameHooks& hooks
) {
    update_frame(backend, lock, hooks, false);
}

void SoftwareBackend::set_pending_cursor(
    KingdomsSoftwareBackend& backend, std::array<uint32_t, 7> words
) {
    auto fields = software_fields(backend);
    fields.frame.next = std::bit_cast<CursorShape>(words);
    set_software_fields(backend, fields);
}

KingdomsSoftwareMmxBackend& SoftwareMmxBackend::construct(
    KingdomsSoftwareMmxBackend& backend, oa_ref32 calls, SoftwareHooks& hooks
) {
    SoftwareBackend::construct(backend, hooks);
    backend.draw.calls = calls;
    return backend;
}

void SoftwareMmxBackend::clear(
    const KingdomsSoftwareMmxBackend& backend,
    uint32_t colour,
    int32_t,
    int32_t,
    const FrameHooks& hooks
) {
    const auto mode = draw_settings(backend);
    const int32_t count = static_cast<int32_t>(uint32_t(mode.height) * mode.width);
    const int32_t groups = count / group_pixels;
    if (groups <= 0)
        return;
    const uint16_t sample =
        palette::pack_sample(uint8_t(colour >> 16), uint8_t(colour >> 8), uint8_t(colour));
    constexpr uint64_t repeat = 0x0001000100010001ull;
    const uint64_t fill = sample * repeat;
    auto* dst = resolve(hooks, software_fields(backend).display.frame);
    for (int32_t i = 0; i < groups; ++i) {
        std::memcpy(dst, &fill, sizeof fill);
        dst += sizeof fill;
    }
}

void SoftwareMmxBackend::copy_rows(
    const KingdomsSoftwareMmxBackend& backend,
    const SurfaceDescription& surface,
    const FrameHooks& hooks
) {
    const auto width = draw_settings(backend).width;
    if (!surface.height || !width)
        return;
    const auto* src = resolve(hooks, software_fields(backend).display.frame);
    auto* dst = resolve(hooks, surface.pixels);
    constexpr uintptr_t alignment_mask = 7;
    const bool wide = ((reinterpret_cast<uintptr_t>(dst) | uint32_t(width)) & alignment_mask) == 0;
    const uint32_t bytes = uint32_t(width) * pixel_bytes;
    for (uint32_t row = 0; row < surface.height; ++row) {
        auto* target = dst + static_cast<int32_t>(row * surface.pitch);
        const auto* source = src + row * bytes;
        if (wide)
            copy_groups<uint64_t>(target, source, bytes);
        else
            copy_groups<uint32_t>(target, source, bytes);
    }
}

void SoftwareMmxBackend::convert_rows(
    const KingdomsSoftwareMmxBackend& backend,
    const SurfaceDescription& surface,
    const FrameHooks& hooks
) {
    const auto width = draw_settings(backend).width;
    const int32_t groups = width / group_pixels;
    if (!surface.height || groups <= 0)
        return;
    const auto* src = resolve(hooks, software_fields(backend).display.frame);
    auto* dst = resolve(hooks, surface.pixels);
    constexpr uint64_t rgb = 0x7fff7fff7fff7fffull;
    constexpr uint64_t blue = 0x001f001f001f001full;
    for (uint32_t row = 0; row < surface.height; ++row) {
        const auto* source = src + row * width * pixel_bytes;
        auto* target = dst + static_cast<int32_t>(row * surface.pitch);
        for (int32_t i = 0; i < groups; ++i) {
            const auto samples = read_block<uint64_t>(source);
            // Blue never borrows from the next sample.
            const uint64_t converted = ((samples & rgb) << 1) - (samples & blue);
            std::memcpy(target, &converted, sizeof converted);
            source += sizeof samples;
            target += sizeof converted;
        }
    }
}

namespace {

/// Finds the smallest power of two that covers this side.
int32_t level_for(int32_t side) {
    return std::bit_width(uint32_t(std::max(side, 1)) - 1);
}

/// Selects the device encoding, leaving both stored values alone for other formats.
void set_encoding(TextureMetrics& texture) {
    constexpr int32_t rgb565 = 10;
    constexpr int32_t argb1555 = 11;
    constexpr int32_t argb4444 = 12;
    constexpr int32_t rgb332 = 0;
    constexpr int32_t indexed = 5;
    switch (texture.format) {
    case 1:
        texture.levels.format = rgb565;
        texture.bytes_per_pixel = 2;
        break;
    case 2:
        texture.levels.format = argb1555;
        texture.bytes_per_pixel = 2;
        break;
    case 3:
        texture.levels.format = argb4444;
        texture.bytes_per_pixel = 2;
        break;
    case 4:
        texture.levels.format = rgb332;
        texture.bytes_per_pixel = 1;
        break;
    case 6:
        texture.levels.format = indexed;
        texture.bytes_per_pixel = 1;
        break;
    }
}

} // namespace

TextureMetrics& render_init_texture_metrics(
    TextureMetrics& texture,
    const TextureDevice& device,
    int32_t format,
    int32_t width,
    int32_t height,
    oa_ref32 pixels,
    int32_t mips,
    uint32_t tag,
    uint8_t copy,
    ImageBuffers& images,
    const TextureHooks& hooks
) {
    constexpr int32_t indexed_format = 6;
    constexpr float full_extent = 256.0f;
    constexpr uint32_t both_level_sets = 3;
    texture.tag = tag;
    texture.owns_pixels = copy;
    texture.format = format;
    texture.link = 0;
    texture.owner = 0;
    texture.width = width;
    texture.height = height;
    if (format == indexed_format)
        mips = 0;
    const auto horizontal = level_for(width);
    const auto vertical = level_for(height);
    texture.levels.last = std::max(horizontal, vertical);
    texture.levels.aspect = horizontal - vertical;
    texture.levels.first = mips ? 0 : texture.levels.last;
    if (width >= height) {
        texture.u = full_extent;
        // A zero-by-zero texture stores a negative quiet NaN. The sign of 0 / 0 varies by host.
        constexpr float empty_extent = std::bit_cast<float>(0xffc00000u);
        if (width == 0 && height == 0)
            texture.v = empty_extent;
        else
            texture.v = static_cast<float>(double(height) / width * full_extent);
    } else {
        texture.v = full_extent;
        texture.u = static_cast<float>(double(width) / height * full_extent);
    }
    set_encoding(texture);
    if (!hooks.measure)
        not_implemented("texture size");
    const int32_t bytes =
        hooks.measure(hooks.context, device.measure, both_level_sets, texture.levels);
    texture.bytes = bytes;
    const int32_t alignment = device.alignment;
    const uint32_t blocks = uint32_t(bytes / alignment) + (bytes % alignment != 0);
    texture.aligned_bytes = static_cast<int32_t>(blocks * alignment);
    const uint32_t top_bytes = uint32_t(texture.bytes_per_pixel) * height * width;
    texture.pixels = copy ? images.allocate(uint32_t(bytes)) : pixels;
    if (copy || mips) {
        const auto source = images.bytes(pixels);
        auto target = images.bytes(texture.pixels);
        if (copy)
            copy_groups<uint32_t>(target.data(), source.data(), top_bytes);
        if (mips) {
            uint32_t offset = top_bytes;
            int32_t columns = width;
            int32_t rows = height;
            for (int32_t level = texture.levels.last - 1; level >= texture.levels.first; --level) {
                columns = std::max(columns / 2, 1);
                rows = std::max(rows / 2, 1);
                const auto pitch =
                    static_cast<int32_t>(uint32_t(texture.bytes_per_pixel) * columns);
                render_average_tiles(
                    texture.format,
                    texture.width,
                    texture.height,
                    source.data(),
                    columns,
                    rows,
                    pitch,
                    target.data() + offset
                );
                offset += uint32_t(texture.bytes_per_pixel) * rows * columns;
            }
        }
    }
    texture.placement = -1;
    return texture;
}

} // namespace oa::kingdoms::present::core
