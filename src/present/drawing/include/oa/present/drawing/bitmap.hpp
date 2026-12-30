// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/base/bytes.hpp"
#include "oa/present/drawing/poster.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <vector>

namespace oa::present::drawing {

enum class BitmapLayout { indexed, tiled_bgr, packed_bgr };

inline constexpr int32_t file_header_size = 14;
inline constexpr int32_t info_header_size = 40;
inline constexpr int32_t palette_colors = 256;
inline constexpr int32_t color_table_size = palette_colors * 4;
inline constexpr int32_t pixels_per_meter = 3000;

/// Writes indexed strips or expands 1-5-5-5 samples into bottom-up BGR rows.
template <BitmapLayout layout>
struct BitmapWriter {
    static constexpr bool indexed = layout == BitmapLayout::indexed;
    static constexpr bool packed = layout == BitmapLayout::packed_bgr;
    static constexpr uint32_t pixel_bytes = indexed ? 1 : 3;
    static constexpr int32_t table_size = indexed ? color_table_size : 0;
    static constexpr int32_t pixel_offset = file_header_size + info_header_size + table_size;

    int32_t width{};
    int32_t height{};

    /// Returns the distance between successive rows in bytes.
    /// @return packed frame pitch or four-byte aligned poster pitch
    uint32_t stride() const noexcept {
        constexpr uint32_t mask = 3;
        const uint32_t bytes = static_cast<uint32_t>(width) * pixel_bytes;
        return packed ? bytes : (bytes + mask) & ~mask;
    }

    /// Writes the two headers and any indexed colour table.
    /// @param[in,out] out binary output at the start of the file
    /// @param palette display colours in index order for an indexed poster
    /// @return whether both writes succeeded
    template <class Output, class Palette = std::nullptr_t>
    bool begin(Output& out, const Palette& palette = nullptr) const {
        using base::bytes::store_le16;
        using base::bytes::store_le32;
        constexpr int file_size_field = 2;
        constexpr int pixels_field = 10;
        constexpr int width_field = 4;
        constexpr int height_field = 8;
        constexpr int planes_field = 12;
        constexpr int depth_field = 14;
        constexpr int image_size_field = 20;
        constexpr int horizontal_resolution_field = 24;
        constexpr int vertical_resolution_field = 28;
        constexpr int colors_field = 32;
        constexpr int important_colors_field = 36;
        constexpr uint16_t planes = 1;
        constexpr uint16_t bits_per_byte = 8;
        constexpr uint16_t depth = pixel_bytes * bits_per_byte;
        const uint32_t image_size = stride() * static_cast<uint32_t>(height);
        std::array<uint8_t, file_header_size> header{'B', 'M'};
        if constexpr (packed)
            store_le32(header.data() + file_size_field, pixel_offset + image_size);
        store_le32(header.data() + pixels_field, pixel_offset);
        if (!out.write(reinterpret_cast<const char*>(header.data()), file_header_size))
            return false;
        std::array<uint8_t, info_header_size + table_size> info{};
        store_le32(info.data(), info_header_size);
        store_le32(info.data() + width_field, static_cast<uint32_t>(width));
        store_le32(info.data() + height_field, static_cast<uint32_t>(height));
        store_le16(info.data() + planes_field, planes);
        store_le16(info.data() + depth_field, depth);
        if constexpr (indexed) {
            store_le32(info.data() + horizontal_resolution_field, pixels_per_meter);
            store_le32(info.data() + vertical_resolution_field, pixels_per_meter);
            store_le32(info.data() + colors_field, palette_colors);
            store_le32(info.data() + important_colors_field, palette_colors);
            static_assert(std::extent_v<Palette> == palette_colors);
            auto* quad = info.data() + info_header_size;
            for (const auto& entry : palette) {
                quad[0] = entry.b;
                quad[1] = entry.g;
                quad[2] = entry.r;
                quad += 4;
            }
        } else {
            store_le32(info.data() + image_size_field, image_size);
        }
        return static_cast<bool>(
            out.write(reinterpret_cast<const char*>(info.data()), info_header_size + table_size)
        );
    }

    /// Writes a rectangular strip, seeking between partial rows of a tile.
    /// @param[in,out] out seekable binary output
    /// @param start absolute byte position of the first pixel
    /// @param area destination in pixels from the top left
    /// @param source first sample of the top source row
    /// @param pitch source row length in samples
    /// @return whether all seeks and writes succeeded
    template <class Output>
    bool rows(
        Output& out,
        int64_t start,
        PosterRegion area,
        const std::conditional_t<indexed, uint8_t, uint16_t>* source,
        int32_t pitch
    ) const {
        const auto bytes = indexed ? stride() : static_cast<uint32_t>(area.width) * pixel_bytes;
        std::vector<uint8_t> row(bytes);
        for (int32_t i = area.height; i > 0; --i) {
            if (i == area.height || bytes != stride()) {
                const int64_t offset =
                    (int64_t{height} - area.top - i) * stride() + int64_t{area.left} * pixel_bytes;
                if (!out.seekp(start + offset))
                    return false;
            }
            const auto* in = source + static_cast<std::ptrdiff_t>(i - 1) * pitch;
            if constexpr (indexed) {
                const auto copied = std::min(bytes, static_cast<uint32_t>(std::max(pitch, 0)));
                std::memcpy(row.data(), in, copied);
            } else {
                constexpr uint8_t channel_mask = 0xf8;
                constexpr unsigned blue_shift = 3;
                constexpr unsigned green_shift = 2;
                constexpr unsigned red_shift = 7;
                auto dest = row.begin();
                for (int32_t x = 0; x < area.width; ++x) {
                    const auto sample = in[x];
                    *dest++ = static_cast<uint8_t>(sample << blue_shift);
                    *dest++ = static_cast<uint8_t>((sample >> green_shift) & channel_mask);
                    *dest++ = static_cast<uint8_t>((sample >> red_shift) & channel_mask);
                }
            }
            if (!out.write(reinterpret_cast<const char*>(row.data()), static_cast<int32_t>(bytes)))
                return false;
        }
        return true;
    }
};
} // namespace oa::present::drawing
