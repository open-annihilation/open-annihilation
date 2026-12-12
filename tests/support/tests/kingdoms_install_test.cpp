// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms installation OA_KINGDOMS_GAME_DIR names is the folder that
// holds data.hpi and IPData.hpi, each an HPI version 2 archive. Without
// that folder the test skips.
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view kDataArchive = "data.hpi";
constexpr std::string_view kIronPlagueArchive = "IPData.hpi";

// ASCII case fold, so IPData.HPI and data.hpi name the same archive on a
// case-sensitive volume.
char lower_ascii(unsigned char character) {
    if (character >= 'A' && character <= 'Z')
        return static_cast<char>(character - 'A' + 'a');
    return static_cast<char>(character);
}

bool same_filename(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (lower_ascii(static_cast<unsigned char>(left[index])) !=
            lower_ascii(static_cast<unsigned char>(right[index])))
            return false;
    return true;
}

// The archive of that name in the installation, or an empty path.
std::filesystem::path find_archive(const std::filesystem::path& folder, std::string_view name) {
    std::error_code error;
    const auto exact = folder / std::string(name);
    if (std::filesystem::is_regular_file(exact, error))
        return exact;
    std::filesystem::directory_iterator entries(folder, error);
    if (error)
        return {};
    for (const auto& entry : entries) {
        if (!entry.is_regular_file(error))
            continue;
        if (same_filename(entry.path().filename().string(), name))
            return entry.path();
    }
    return {};
}

uint32_t load_le32(const unsigned char* bytes) {
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
           (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

// Kingdoms ships data.hpi and IPData.hpi as HPI version 2.
bool kingdoms_hpi(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    unsigned char bytes[8] = {};
    input.read(reinterpret_cast<char*>(bytes), sizeof bytes);
    if (input.gcount() != static_cast<std::streamsize>(sizeof bytes))
        return false;
    return load_le32(bytes) == oa::formats::hpi::HeaderMarker &&
           load_le32(bytes + 4) == oa::formats::hpi::VersionV2;
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the Kingdoms installation");
    const auto data = find_archive(folder, kDataArchive);
    const auto iron_plague = find_archive(folder, kIronPlagueArchive);
    OA_CHECK(!data.empty());
    OA_CHECK(kingdoms_hpi(data));
    OA_CHECK(!iron_plague.empty());
    OA_CHECK(kingdoms_hpi(iron_plague));
    if (oa::test::failed_checks() == 0)
        std::printf(
            "Kingdoms installation %s holds data.hpi and IPData.hpi\n",
            folder.string().c_str()
        );
    return oa::test::check_exit_status();
}
