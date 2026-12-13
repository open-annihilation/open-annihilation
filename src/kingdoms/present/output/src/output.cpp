// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms frame on its way to the window.

#include "oa/kingdoms/present/output.hpp"

#include "oa/present/drawing/copy.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

namespace oa::kingdoms::present::output {
namespace {

/// Widens a five-bit channel to eight bits, its top three bits repeated below it.
[[nodiscard]] uint32_t widened(uint32_t five) noexcept {
    return (five << 3) | (five >> 2);
}

/// True when the rectangle lies inside the frame. An empty rectangle has no
/// rows or columns to convert.
[[nodiscard]] bool
inside(const surface::Frame& frame, int32_t x, int32_t y, int32_t width, int32_t height) noexcept {
    return x >= 0 && y >= 0 && x <= frame.width() - width && y <= frame.height() - height &&
           frame.pixels() != nullptr;
}

/// The frame's sample at a column of a row.
[[nodiscard]] const uint16_t* row_of(const surface::Frame& frame, int32_t x, int32_t y) noexcept {
    return frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride() + x;
}

} // namespace

Channels expand_sample(uint16_t sample) noexcept {
    return Channels{
        static_cast<uint8_t>((sample >> 7) & 0xf8u),
        static_cast<uint8_t>((sample >> 2) & 0xf8u),
        static_cast<uint8_t>(sample << 3),
    };
}

uint16_t sample_as_rgb565(uint16_t sample) noexcept {
    return static_cast<uint16_t>(((sample & 0x7fffu) << 1) - (sample & 0x1fu));
}

uint32_t display_colour(uint16_t sample) noexcept {
    return 0xff000000u | (widened((sample >> 10) & 0x1fu) << 16) |
           (widened((sample >> 5) & 0x1fu) << 8) | widened(sample & 0x1fu);
}

uint16_t picture_sample(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    return static_cast<uint16_t>(
        0x8000u | ((red & 0xf8u) << 7) | ((green & 0xf8u) << 2) | (blue >> 3)
    );
}

void store_picture(
    const uint8_t* rgb, int32_t width, int32_t height, int32_t row_bytes, surface::Frame& picture
) noexcept {
    if (picture.width() != width || picture.height() != height) {
        std::fprintf(
            stderr,
            "a picture of %d by %d cannot be stored in a frame of %d by %d\n",
            static_cast<int>(width),
            static_cast<int>(height),
            static_cast<int>(picture.width()),
            static_cast<int>(picture.height())
        );
        std::fflush(stderr);
        std::abort();
    }
    for (int32_t y = 0; y < height; ++y) {
        const uint8_t* in = rgb + static_cast<std::ptrdiff_t>(y) * row_bytes;
        uint16_t* out = picture.pixels() + static_cast<std::ptrdiff_t>(y) * picture.stride();
        for (int32_t x = 0; x < width; ++x, in += 3)
            out[x] = picture_sample(in[0], in[1], in[2]);
    }
}

void draw_picture(
    surface::Frame& frame, const surface::Frame& picture, int32_t x, int32_t y
) noexcept {
    oa::present::drawing::copy_surface_clipped(FrameAccess{}, frame, picture, x, y);
}

void convert_xrgb(
    const surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint8_t* pixels,
    std::size_t pitch
) noexcept {
    if (!inside(frame, x, y, width, height))
        return;
    for (int32_t row = 0; row < height; ++row) {
        const uint16_t* in = row_of(frame, x, y + row);
        uint8_t* out = pixels + static_cast<std::size_t>(row) * pitch;
        for (int32_t column = 0; column < width; ++column) {
            const uint32_t colour = display_colour(in[column]);
            std::memcpy(out + static_cast<std::size_t>(column) * 4U, &colour, 4);
        }
    }
}

void convert_rgb565(
    const surface::Frame& frame,
    int32_t x,
    int32_t y,
    int32_t width,
    int32_t height,
    uint8_t* pixels,
    std::size_t pitch
) noexcept {
    if (!inside(frame, x, y, width, height))
        return;
    for (int32_t row = 0; row < height; ++row) {
        const uint16_t* in = row_of(frame, x, y + row);
        uint8_t* out = pixels + static_cast<std::size_t>(row) * pitch;
        for (int32_t column = 0; column < width; ++column) {
            const uint16_t sample = sample_as_rgb565(in[column]);
            std::memcpy(out + static_cast<std::size_t>(column) * 2U, &sample, 2);
        }
    }
}

bool write_picture(
    const std::filesystem::path& path,
    int32_t width,
    int32_t height,
    const uint8_t* pixels,
    std::size_t pitch
) {
    if (width <= 0 || height <= 0 || pixels == nullptr)
        return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out << "P6\n" << width << ' ' << height << "\n255\n";
    std::vector<char> row(static_cast<std::size_t>(width) * 3U);
    for (int32_t y = 0; y < height; ++y) {
        const uint8_t* in = pixels + static_cast<std::size_t>(y) * pitch;
        for (int32_t x = 0; x < width; ++x) {
            uint32_t word = 0;
            std::memcpy(&word, in + static_cast<std::size_t>(x) * 4U, 4);
            row[static_cast<std::size_t>(x) * 3U] = static_cast<char>((word >> 16) & 0xffu);
            row[static_cast<std::size_t>(x) * 3U + 1U] = static_cast<char>((word >> 8) & 0xffu);
            row[static_cast<std::size_t>(x) * 3U + 2U] = static_cast<char>(word & 0xffu);
        }
        out.write(row.data(), static_cast<std::streamsize>(row.size()));
    }
    out.flush();
    return static_cast<bool>(out);
}

bool write_snapshot(const std::filesystem::path& path, const surface::Frame& frame) {
    const int32_t width = frame.width();
    const int32_t height = frame.height();
    const std::size_t pitch = static_cast<std::size_t>(width) * 4U;
    std::vector<uint8_t> pixels(pitch * static_cast<std::size_t>(height));
    convert_xrgb(frame, 0, 0, width, height, pixels.data(), pitch);
    return write_picture(path, width, height, pixels.data(), pitch);
}

} // namespace oa::kingdoms::present::output
