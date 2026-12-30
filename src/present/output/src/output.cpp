// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Where a frame is drawn in the window, and a snapshot of finished rows.

#include "oa/present/output.hpp"

#include <cmath>
#include <cstring>
#include <fstream>
#include <vector>

namespace oa::present::output {

Place place(
    int output_width, int output_height, int frame_width, int frame_height, bool whole_steps
) noexcept {
    Place placed;
    if (output_width <= 0 || output_height <= 0 || frame_width <= 0 || frame_height <= 0)
        return placed;
    const float output_w = static_cast<float>(output_width);
    const float output_h = static_cast<float>(output_height);
    const float logical_w = static_cast<float>(frame_width);
    const float logical_h = static_cast<float>(frame_height);
    const float want_aspect = logical_w / logical_h;
    const float real_aspect = output_w / output_h;
    if (whole_steps) {
        // The same integer division SDL uses for INTEGER_SCALE.
        float scale = want_aspect > real_aspect ? static_cast<float>(output_width / frame_width)
                                                : static_cast<float>(output_height / frame_height);
        if (scale < 1.0F)
            scale = 1.0F;
        placed.width = std::floor(logical_w * scale);
        placed.height = std::floor(logical_h * scale);
        placed.x = (output_w - placed.width) / 2.0F;
        placed.y = (output_h - placed.height) / 2.0F;
        return placed;
    }
    if (std::fabs(want_aspect - real_aspect) < 0.0001F) {
        placed.width = output_w;
        placed.height = output_h;
        return placed;
    }
    if (want_aspect > real_aspect) {
        const float scale = output_w / logical_w;
        placed.width = output_w;
        placed.height = std::floor(logical_h * scale);
        placed.y = (output_h - placed.height) / 2.0F;
        return placed;
    }
    const float scale = output_h / logical_h;
    placed.height = output_h;
    placed.width = std::floor(logical_w * scale);
    placed.x = (output_w - placed.width) / 2.0F;
    return placed;
}

bool write_ppm_snapshot(
    const std::filesystem::path& path,
    const uint8_t* rows,
    std::size_t pitch,
    int32_t width,
    int32_t height,
    SnapshotFormat format
) {
    constexpr std::size_t written_bytes = 3;
    const std::size_t pixel_bytes = format == SnapshotFormat::xrgb8888 ? 4U : written_bytes;
    if (width < 0 || height < 0)
        return false;
    const auto columns = static_cast<std::size_t>(width);
    const bool pixels = columns != 0 && height != 0;
    if (pixels && (rows == nullptr || pitch < columns * pixel_bytes))
        return false;
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out)
        return false;
    out << "P6\n" << width << ' ' << height << "\n255\n";
    std::vector<char> packed(format == SnapshotFormat::xrgb8888 ? columns * written_bytes : 0U);
    for (int32_t y = 0; pixels && y < height; ++y) {
        const uint8_t* row = rows + static_cast<std::size_t>(y) * pitch;
        if (format == SnapshotFormat::rgb24) {
            out.write(
                reinterpret_cast<const char*>(row),
                static_cast<std::streamsize>(columns * written_bytes)
            );
            continue;
        }
        for (std::size_t x = 0; x < columns; ++x) {
            uint32_t word = 0;
            std::memcpy(&word, row + x * pixel_bytes, sizeof word);
            packed[x * written_bytes] = static_cast<char>((word >> 16) & 0xffu);
            packed[x * written_bytes + 1U] = static_cast<char>((word >> 8) & 0xffu);
            packed[x * written_bytes + 2U] = static_cast<char>(word & 0xffu);
        }
        out.write(packed.data(), static_cast<std::streamsize>(packed.size()));
    }
    out.flush();
    return static_cast<bool>(out);
}

} // namespace oa::present::output
