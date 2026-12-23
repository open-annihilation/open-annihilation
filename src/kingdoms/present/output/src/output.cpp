// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms frame on its way to the window.

#include "oa/kingdoms/present/output.hpp"

#include "oa/present/drawing/copy.hpp"

#include <vector>

namespace oa::kingdoms::present::output {

Channels expand_sample(uint16_t sample) noexcept {
    return oa::present::output::rgb1555_top_bits(sample);
}

uint16_t sample_as_rgb565(uint16_t sample) noexcept {
    return oa::present::output::rgb1555_as_rgb565(sample);
}

uint32_t display_colour(uint16_t sample) noexcept {
    return oa::present::output::rgb1555_display(sample);
}

uint32_t display_rgb565(uint16_t sample) noexcept {
    return oa::present::output::rgb1555_rgb565_display(sample);
}

void draw_picture(
    surface::Frame& frame, const surface::Frame& picture, int32_t x, int32_t y
) noexcept {
    oa::present::drawing::copy_surface_clipped(FrameAccess{}, frame, picture, x, y);
}

bool write_picture(
    const std::filesystem::path& path,
    int32_t width,
    int32_t height,
    const uint8_t* pixels,
    std::size_t pitch
) {
    if (width <= 0 || height <= 0)
        return false;
    return oa::present::output::write_ppm_snapshot(
        path, pixels, pitch, width, height, oa::present::output::SnapshotFormat::xrgb8888
    );
}

bool write_snapshot(const std::filesystem::path& path, const surface::Frame& frame) {
    const int32_t width = frame.width();
    const int32_t height = frame.height();
    if (width <= 0 || height <= 0)
        return false;
    std::vector<uint32_t> colours(
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height)
    );
    auto* colour = colours.data();
    for (int32_t y = 0; y < height; ++y) {
        const uint16_t* row = frame.pixels() + static_cast<std::ptrdiff_t>(y) * frame.stride();
        for (int32_t x = 0; x < width; ++x)
            *colour++ = display_colour(row[x]);
    }
    return write_picture(
        path,
        width,
        height,
        reinterpret_cast<const uint8_t*>(colours.data()),
        static_cast<std::size_t>(width) * sizeof(uint32_t)
    );
}

} // namespace oa::kingdoms::present::output
