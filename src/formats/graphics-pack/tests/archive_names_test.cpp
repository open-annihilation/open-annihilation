// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms names the graphics pack standard uses, read from the
// installed archives. Without that folder the test skips.
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

bool contains_folded(const std::vector<uint8_t>& bytes, std::string_view needle) {
    if (needle.empty() || bytes.size() < needle.size())
        return false;
    auto fold = [](unsigned char byte) {
        return byte >= 'A' && byte <= 'Z' ? static_cast<unsigned char>(byte - 'A' + 'a') : byte;
    };
    for (std::size_t start = 0; start + needle.size() <= bytes.size(); ++start) {
        bool same = true;
        for (std::size_t index = 0; index < needle.size(); ++index) {
            if (fold(bytes[start + index]) != fold(static_cast<unsigned char>(needle[index]))) {
                same = false;
                break;
            }
        }
        if (same)
            return true;
    }
    return false;
}

bool has_file(const oa::HpiArchive& archive, std::string_view path) {
    return archive.lookup(path).has_value();
}

bool file_contains(const oa::HpiArchive& archive, std::string_view path, std::string_view needle) {
    const std::optional<uint32_t> index = archive.lookup(path);
    if (!index)
        return false;
    const oa::base::bytes::Decoded<std::vector<uint8_t>> bytes = archive.read_node(*index);
    return bytes.ok() && bytes.value.has_value() && contains_folded(*bytes.value, needle);
}

} // namespace

int main() {
    const std::filesystem::path root =
        oa::test::require_kingdoms_game_directory("graphics pack example names");
    const oa::base::bytes::Decoded<oa::HpiArchive> data = oa::open_hpi_file(root / "data.hpi");
    const oa::base::bytes::Decoded<oa::HpiArchive> maps = oa::open_hpi_file(root / "maps.hpi");
    const oa::base::bytes::Decoded<oa::HpiArchive> plague = oa::open_hpi_file(root / "IPData.hpi");
    OA_CHECK(data.ok());
    OA_CHECK(maps.ok());
    OA_CHECK(plague.ok());
    if (!data.ok() || !maps.ok() || !plague.ok())
        return oa::test::check_exit_status();

    OA_CHECK(file_contains(*data.value, "objects3d/araarch.3do", "tuniclogo4"));
    OA_CHECK(has_file(*data.value, "objects3d/araarch.3do"));
    OA_CHECK(file_contains(*data.value, "features/aramon/aratree.tdf", "aratree01"));
    OA_CHECK(has_file(*data.value, "anims/aratree.gaf"));
    OA_CHECK(has_file(*maps.value, "maps/inner circle.tnt"));

    OA_CHECK(file_contains(*plague.value, "objects3d/creacad.3do", "creonpad"));
    OA_CHECK(has_file(*plague.value, "objects3d/creacad.3do"));
    OA_CHECK(file_contains(*plague.value, "features/caves/cavbones.tdf", "cavbones01"));
    OA_CHECK(has_file(*plague.value, "anims/cavbones.gaf"));
    OA_CHECK(has_file(*plague.value, "maps/alkhest quadrille.tnt"));
    return oa::test::check_exit_status();
}
