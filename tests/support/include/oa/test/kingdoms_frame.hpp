// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unscaled test pictures with the identity of the displayed frame.
#pragma once

#include "oa/base/bytes.hpp"
#include "oa/kingdoms/present/surface.hpp"
#include "oa/test/check.hpp"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::test {

/// Writes the software samples with no scaling or row padding.
/// @param directory output directory, empty to skip writing
/// @param scene name of the picture
/// @param film name of the displayed asset
/// @param index zero-based picture index
/// @param canvas the unscaled picture
inline void capture_kingdoms_frame(
    const std::filesystem::path& directory,
    const char* scene,
    std::string_view film,
    uint32_t index,
    const oa::kingdoms::present::surface::Frame& canvas
) {
    if (directory.empty())
        return;
    constexpr size_t header = 16;
    std::vector<uint8_t> data(header + 2 * canvas.pixel_count());
    std::memcpy(data.data(), "KF16", 4);
    oa::base::bytes::store_le32(data.data() + 4, static_cast<uint32_t>(canvas.width()));
    oa::base::bytes::store_le32(data.data() + 8, static_cast<uint32_t>(canvas.height()));
    oa::base::bytes::store_le32(data.data() + 12, index);
    auto* out = data.data() + header;
    for (int32_t y = 0; y < canvas.height(); ++y)
        for (int32_t x = 0; x < canvas.width(); ++x, out += 2)
            oa::base::bytes::store_le16(out, canvas.pixels()[y * canvas.stride() + x]);
    std::filesystem::create_directories(directory);
    std::ofstream file(directory / (std::string(scene) + ".k16"), std::ios::binary);
    file.write(
        reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size())
    );
    OA_CHECK(file.good());
    std::ofstream manifest(directory / (std::string(scene) + ".txt"));
    manifest << film << " frame " << index << " (zero-based)\n";
    OA_CHECK(manifest.good());
}

} // namespace oa::test
