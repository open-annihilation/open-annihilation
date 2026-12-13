// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The description in a saved game written by Kingdoms. The name pool is one
// packed block; its first string is the description this module publishes.
// The files are the suite's kingdoms-saves resource.

#include "oa/kingdoms/data/persist.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/sqsh.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {

constexpr std::size_t kBankHeaderBytes = 0x22;
constexpr std::size_t kDescriptionAt = 0x08;
constexpr std::size_t kPoolAt = 0x0c;
constexpr std::size_t kVersionAt = 0x14;
constexpr std::size_t kPoolPackedAt = 0x18;
constexpr std::size_t kBlockHeaderBytes = 0x13;
constexpr std::size_t kBlockVersionAt = 0x04;
constexpr std::size_t kBlockTypeAt = 0x05;
constexpr std::size_t kBlockScrambledAt = 0x06;
constexpr std::size_t kBlockPackedAt = 0x07;
constexpr char kBlockMagic[] = "SQSH";

constexpr std::string_view kSaves[] = {
    "skirmish-aramon.tak",
    "skirmish-taros.tak",
    "skirmish-veruna.tak",
    "skirmish-zhon.tak",
    "skirmish-creon.tak",
    "campaign-darien-1.tak",
    "campaign-blood-and-gold.tak",
};

bool folder_ready(const std::filesystem::path& folder) {
    std::error_code error;
    return !folder.empty() && std::filesystem::is_directory(folder, error);
}

// The suite's kingdoms-saves resource: OA_REGRESSION_RESOURCES when that
// names it, otherwise the folder beside OA_KINGDOMS_CORPUS_DIR, otherwise
// the suite's default resources folder under the home directory.
std::filesystem::path saves_folder() {
    if (const auto resources = oa::test::directory_from_environment("OA_REGRESSION_RESOURCES");
        folder_ready(resources / "kingdoms-saves"))
        return resources / "kingdoms-saves";
    std::error_code error;
    if (const auto corpus = oa::test::kingdoms_corpus_directory(); !corpus.empty()) {
        const auto resolved = std::filesystem::weakly_canonical(corpus, error);
        const auto beside = (error ? corpus : resolved).parent_path() / "kingdoms-saves";
        if (folder_ready(beside))
            return beside;
    }
    auto home = oa::test::directory_from_environment("HOME");
    if (home.empty())
        home = oa::test::directory_from_environment("USERPROFILE");
    const auto standard = home / "open-annihilation" / "regression-resources" / "kingdoms-saves";
    if (folder_ready(standard))
        return standard;
    return {};
}

bool fits(const std::vector<uint8_t>& bytes, std::size_t offset, std::size_t count) {
    return offset <= bytes.size() && count <= bytes.size() - offset;
}

std::vector<uint8_t> read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        return {};
    return {std::istreambuf_iterator<char>(in), {}};
}

void check_save(const std::filesystem::path& path) {
    const std::vector<uint8_t> bytes = read_file(path);
    OA_CHECK(fits(bytes, 0, kBankHeaderBytes));
    if (!fits(bytes, 0, kBankHeaderBytes))
        return;
    OA_CHECK(std::memcmp(bytes.data(), "HAPIBANK", 8) == 0);
    OA_CHECK(oa::base::bytes::load_le32(bytes.data() + kVersionAt) == 1);
    OA_CHECK(bytes[kPoolPackedAt] == 1);
    const uint32_t description_at = oa::base::bytes::load_le32(bytes.data() + kDescriptionAt);
    const uint32_t pool_at = oa::base::bytes::load_le32(bytes.data() + kPoolAt);
    OA_CHECK(description_at == 0);
    OA_CHECK(fits(bytes, pool_at, kBlockHeaderBytes));
    if (!fits(bytes, pool_at, kBlockHeaderBytes))
        return;
    const uint8_t* block = bytes.data() + pool_at;
    OA_CHECK(std::memcmp(block, kBlockMagic, 4) == 0);
    OA_CHECK(block[kBlockVersionAt] == 2);
    OA_CHECK(block[kBlockTypeAt] == 1);
    OA_CHECK(block[kBlockScrambledAt] == 0);
    const uint32_t packed = oa::base::bytes::load_le32(block + kBlockPackedAt);
    const uint32_t unpacked = oa::base::bytes::load_le32(block + 0x0b);
    const uint32_t checksum = oa::base::bytes::load_le32(block + 0x0f);
    OA_CHECK(fits(bytes, pool_at + kBlockHeaderBytes, packed));
    if (!fits(bytes, pool_at + kBlockHeaderBytes, packed))
        return;
    const std::span<const uint8_t> payload(block + kBlockHeaderBytes, packed);
    OA_CHECK(oa::formats::sqsh::chunk_checksum(payload) == checksum);
    const auto decoded = oa::formats::sqsh::decode_lz77(payload, unpacked);
    OA_CHECK(decoded.ok());
    if (!decoded.ok())
        return;
    OA_CHECK(decoded.value->size() == unpacked);
    OA_CHECK(description_at < decoded.value->size());
    if (description_at >= decoded.value->size())
        return;
    const auto* text = reinterpret_cast<const char*>(decoded.value->data() + description_at);
    const std::size_t room = decoded.value->size() - description_at;
    const std::size_t length = ::strnlen(text, room);
    OA_CHECK(length < room);
    if (length >= room)
        return;
    OA_CHECK(
        std::string_view(text, length) ==
        std::string_view(oa::kingdoms::data::persist::savegame_description)
    );
}

} // namespace

int main() {
    const auto saves = saves_folder();
    if (saves.empty()) {
        oa::test::skip_test(
            "Kingdoms saved games",
            "kingdoms-saves is not installed under OA_REGRESSION_RESOURCES, beside "
            "OA_KINGDOMS_CORPUS_DIR, or in ~/open-annihilation/regression-resources"
        );
    }
    std::error_code error;
    std::printf("saves %s\n", saves.string().c_str());
    for (const std::string_view name : kSaves) {
        const auto path = saves / std::string(name);
        std::printf("save %s\n", path.string().c_str());
        OA_CHECK(std::filesystem::is_regular_file(path, error));
        if (!std::filesystem::is_regular_file(path, error))
            continue;
        check_save(path);
    }
    return oa::test::check_exit_status();
}
