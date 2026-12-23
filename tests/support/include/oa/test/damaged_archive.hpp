// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// An archive that opens and lists its one file, whose contents cannot be decoded.
#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace oa::test {

/// Writes an archive of one file and spoils the first packed byte of its contents.
///
/// @param archive host path of the archive to write
/// @param name path of the file inside the archive
/// @param text contents packed before the byte is spoiled
inline void write_damaged_archive(
    const std::filesystem::path& archive, std::string_view name, std::string_view text
) {
    const HpiWriteFile file{std::string(name), {text.begin(), text.end()}};
    auto bytes = write_hpi({&file, 1}, {.scramble_chunks = false});
    constexpr std::string_view marker = "SQSH";
    const auto chunk = std::search(bytes.begin(), bytes.end(), marker.begin(), marker.end());
    const auto packed =
        static_cast<std::size_t>(chunk - bytes.begin()) + formats::hpi::SQSHHeaderSize;
    OA_CHECK(packed < bytes.size());
    if (packed < bytes.size())
        bytes[packed] = static_cast<uint8_t>(~bytes[packed]);
    std::ofstream(archive, std::ios::binary)
        .write(
            reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
        );
}

} // namespace oa::test
