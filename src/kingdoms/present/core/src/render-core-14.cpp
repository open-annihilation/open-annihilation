// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Renderer setup and whole-tile texture filtering.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/bytes.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <limits>

namespace oa::kingdoms::present::core {

std::span<const std::string_view> pending_render_core_14() noexcept {
    return {};
}

KingdomsRendererFactory* render_construct_renderer_factory(
    std::span<KingdomsRendererFactory>& free_records, const RendererFactoryHooks& hooks
) {
    if (free_records.empty())
        return nullptr;
    auto& factory = free_records.front();
    free_records = free_records.subspan(1);
    if (!hooks.initialize)
        not_implemented("initialize renderer factory");
    return hooks.initialize(hooks.context, factory);
}

KingdomsDrawPrefix* DrawBackend::construct(KingdomsDrawPrefix& draw, oa_ref32 calls) noexcept {
    constexpr uint8_t initial_marks[]{1, 0};
    static_assert(sizeof(initial_marks) == sizeof(draw.block_between_marks));
    constexpr int cleared_words = 5;

    draw.calls = calls;
    std::memset(draw.block_before_marks, 0, sizeof draw.block_before_marks);
    std::memcpy(draw.block_between_marks, initial_marks, sizeof initial_marks);
    draw.draw_mark = 0;
    for (int i = 0; i < cleared_words; ++i)
        draw.stored_words[i] = 0;
    draw.argument_byte = 0;
    return &draw;
}

namespace {

constexpr int32_t rgb565 = 1;
constexpr int32_t rgb555 = 2;
constexpr int32_t argb4444 = 3;
constexpr int32_t rgb332 = 4;

constexpr uint16_t channels565[]{0xf800, 0x07e0, 0x001f};
constexpr uint16_t channels555[]{0x7c00, 0x03e0, 0x001f};
constexpr uint16_t channels4444[]{0x0f00, 0x00f0, 0x000f, 0xf000};
constexpr uint8_t channels332[]{0xe0, 0x1c, 0x03};

constexpr int32_t power_of_two = 1;
constexpr int32_t square = 2;
constexpr int32_t max_width = 7;
constexpr int32_t max_height = 8;
constexpr int32_t min_width = 9;
constexpr int32_t min_height = 10;
constexpr int32_t max_aspect = 11;

/// Rounds a requested side up, starting at one pixel.
int32_t rounded_side(int32_t pixels) noexcept {
    int32_t side = 1;
    while (side < pixels)
        side <<= 1;
    return side;
}

} // namespace

void render_average_tiles(
    int32_t format,
    int32_t source_width,
    int32_t source_height,
    const uint8_t* source,
    int32_t width,
    int32_t height,
    int32_t pitch,
    uint8_t* destination
) noexcept {
    const int32_t columns = source_width / width;
    const int32_t rows = source_height / height;
    const auto count = static_cast<int32_t>(uint32_t(columns) * uint32_t(rows));

    // Each field is left-aligned in a byte before the 32-bit additions.
    const auto filter = [&]<class Pixel, std::size_t N>(const Pixel(&masks)[N]) {
        constexpr bool byte_pixels = sizeof(Pixel) == 1;
        constexpr int channel_bits = std::numeric_limits<uint8_t>::digits;
        for (int32_t y = 0; y < height; ++y) {
            auto* out = destination + std::ptrdiff_t(y) * pitch;
            for (int32_t x = 0; x < width; ++x) {
                std::array<uint32_t, N> sums{};
                for (int32_t row = 0; row < rows; ++row) {
                    const auto start = std::size_t(y * rows + row) * source_width + x * columns;
                    const auto* in = source + start * sizeof(Pixel);
                    for (int32_t column = 0; column < columns; ++column) {
                        const uint32_t sample = byte_pixels ? *in : base::bytes::load_le16(in);
                        in += sizeof(Pixel);
                        for (std::size_t i = 0; i < N; ++i) {
                            const auto mask = masks[i];
                            const auto field = (sample & mask) >> std::countr_zero(mask);
                            sums[i] += field << (channel_bits - std::popcount(mask));
                        }
                    }
                }
                uint32_t result = 0;
                for (std::size_t i = 0; i < N; ++i) {
                    const auto mask = masks[i];
                    const int32_t mean = static_cast<int32_t>(sums[i]) / count;
                    const auto field = uint32_t(mean >> (channel_bits - std::popcount(mask)));
                    result |= (field << std::countr_zero(mask)) & mask;
                }
                if constexpr (byte_pixels)
                    *out = static_cast<uint8_t>(result);
                else
                    base::bytes::store_le16(out, static_cast<uint16_t>(result));
                out += sizeof(Pixel);
            }
        }
    };
    switch (format) {
    case rgb565:
        filter(channels565);
        break;
    case rgb555:
        filter(channels555);
        break;
    case argb4444:
        filter(channels4444);
        break;
    case rgb332:
        filter(channels332);
        break;
    }
}

void render_round_surface_extent(
    const HandlerDrawHooks& draw,
    int32_t width,
    int32_t height,
    int32_t& width_out,
    int32_t& height_out
) {
    if (!draw.holder)
        not_implemented("draw holder");
    auto& holder = draw.holder(draw.context);
    if (!draw.acquire)
        not_implemented("acquire renderer");
    const auto device = draw.acquire(draw.context, holder);
    width_out = width;
    height_out = height;
    if (!draw.query_value)
        not_implemented("query_value");
    const auto query = [&](int32_t selector) {
        return draw.query_value(draw.context, device, selector);
    };
    if (query(power_of_two)) {
        width_out = rounded_side(width_out);
        height_out = rounded_side(height_out);
    }
    if (query(square)) {
        if (width_out < height_out)
            width_out = height_out;
        else
            height_out = width_out;
    }

    // Read the selected limit again when applying it, even for a repeated minimum.
    const auto clamp_side = [&](int32_t& side, int32_t minimum, int32_t maximum) {
        const auto lower_bound = [&] {
            const int32_t value = side;
            return value < query(minimum) ? query(minimum) : value;
        };
        const int32_t candidate = lower_bound();
        side = query(maximum) < candidate ? query(maximum) : lower_bound();
    };
    clamp_side(width_out, min_width, max_width);
    clamp_side(height_out, min_height, max_height);
    const int32_t aspect = query(max_aspect);
    if (width_out < height_out) {
        while (height_out / width_out > aspect)
            width_out <<= 1;
    } else if (width_out > height_out) {
        while (width_out / height_out > aspect)
            height_out <<= 1;
    }
    if (!draw.leave)
        not_implemented("leave renderer");
    draw.leave(draw.context, draw.holder(draw.context));
}

double render_float3_length(base::geometry::Vec3f vector) noexcept {
    // The geometry helper starts with its last component.
    return base::geometry::vec3f_length({vector.z, vector.y, vector.x});
}

} // namespace oa::kingdoms::present::core
