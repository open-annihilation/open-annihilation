// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The description in a saved game written by Kingdoms. The name pool is one
// packed block; its first string is the description this module publishes.
// Also checks sight grids, all fields after a save and damaged records.
// The files are the suite's kingdoms-saves resource.

#include "oa/kingdoms/data/persist.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/sqsh.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <bit>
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

namespace bank = oa::data::save_bank;
namespace persist = oa::kingdoms::data::persist;

struct Save {
    const char* name{};
    int32_t tiles{};
    int32_t count{};
    uint32_t fnv1a{};
    std::size_t mapping{};
};

constexpr Save kSaves[] = {
    {"skirmish-aramon.tak", 64512, 32256, 0x16eb17c7, 11559},
    {"skirmish-taros.tak", 64512, 32256, 0x245a3875, 13080},
    {"skirmish-veruna.tak", 64512, 32256, 0xc1159857, 13027},
    {"skirmish-zhon.tak", 64512, 32256, 0x122e4b96, 13063},
    {"skirmish-creon.tak", 64512, 32256, 0x9a63f26f, 10452},
    {"campaign-darien-1.tak", 36864, 18432, 0x8fad45c5, 77790},
    {"campaign-blood-and-gold.tak", 43200, 21600, 0x70f83865, 44936},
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

void check_save(const std::vector<uint8_t>& bytes) {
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

/// Reads an entire bank and requires the Kingdoms description.
bool load(bank::Bank& saved, std::span<const uint8_t> bytes) {
    bank::BankError error{};
    return bank::bank_read_image(
        &saved,
        bytes.data(),
        static_cast<uint32_t>(bytes.size()),
        persist::savegame_description,
        nullptr,
        &error,
        persist::bank_layout
    );
}

void check_accounts(const bank::Bank& original, bank::Bank& copy) {
    OA_CHECK(copy.accounts->count == original.accounts->count);
    for (int32_t i = 0; i < original.accounts->count; ++i) {
        const auto& expected = original.accounts->items[i];
        const bool found = bank::bank_open_account(&copy, expected.name);
        OA_CHECK(found);
        if (!found)
            continue;
        const auto& actual = copy.accounts->items[copy.accounts->open];
        OA_CHECK(std::strcmp(expected.name, actual.name) == 0);
        OA_CHECK(actual.field_count == expected.field_count);
        OA_CHECK(actual.blob_count == expected.blob_count);
        for (int32_t j = 0; j < expected.field_count; ++j) {
            const auto& field = expected.fields[j];
            const int32_t index = bank::bank_find_field(&copy, field.name, false);
            OA_CHECK(index >= 0);
            if (index < 0)
                continue;
            const auto& other = actual.fields[index];
            OA_CHECK(std::strcmp(field.name, other.name) == 0);
            OA_CHECK(field.type == other.type);
            if (field.type != other.type)
                continue;
            switch (field.type) {
            case bank::BankFieldType::integer:
                OA_CHECK(field.integer == other.integer);
                break;
            case bank::BankFieldType::real:
                OA_CHECK(
                    std::bit_cast<uint64_t>(field.real) == std::bit_cast<uint64_t>(other.real)
                );
                break;
            case bank::BankFieldType::text:
                OA_CHECK(std::strcmp(field.text, other.text) == 0);
                break;
            case bank::BankFieldType::unset:
                OA_CHECK(false);
                break;
            }
        }
        for (int32_t j = 0; j < expected.blob_count; ++j) {
            const auto& blob = expected.blobs[j];
            const int32_t index = blob.named ? bank::bank_find_blob_name(&copy, blob.name, false)
                                             : bank::bank_find_blob_id(&copy, blob.id, false);
            OA_CHECK(index >= 0);
            if (index < 0)
                continue;
            const auto& other = actual.blobs[index];
            OA_CHECK(blob.named == other.named);
            if (blob.named)
                OA_CHECK(std::strcmp(blob.name, other.name) == 0);
            else
                OA_CHECK(blob.id == other.id);
            OA_CHECK(blob.size == other.size);
            if (blob.size == other.size && blob.size > 0)
                OA_CHECK(
                    std::memcmp(blob.data, other.data, static_cast<std::size_t>(blob.size)) == 0
                );
        }
    }
}

void check_saved_fields(const bank::Bank& original) {
    bank::ByteImage file{};
    const bank::FileSink sink{
        &file, [](void* context, const char*, const uint8_t* data, std::size_t size) {
            return bank::byte_image_assign(
                static_cast<bank::ByteImage*>(context), data, static_cast<uint32_t>(size)
            );
        }
    };
    const bank::FileSource source{&file, [](void* context, const char*, bank::ByteImage* out) {
                                      const auto& image =
                                          *static_cast<const bank::ByteImage*>(context);
                                      return bank::byte_image_assign(out, image.data, image.size);
                                  }};
    OA_CHECK(
        bank::bank_write_file(
            &original,
            "copy.tak",
            persist::savegame_description,
            true,
            false,
            &sink,
            persist::bank_layout
        )
    );
    bank::Bank copy{};
    bank::BankError error{};
    const bool loaded = bank::bank_read_file(
        &copy,
        "copy.tak",
        persist::savegame_description,
        nullptr,
        &source,
        &error,
        persist::bank_layout
    );
    OA_CHECK(loaded);
    if (loaded)
        check_accounts(original, copy);
    bank::bank_destroy(&copy);
    bank::byte_image_free(&file);
}

void check_grid_image(
    const Save& save, const oa::kingdoms::KingdomsGame& game, std::vector<uint8_t>& grid
) {
    bank::Bank saved{};
    OA_CHECK(bank::bank_reset(&saved));
    persist::save_write_terrain_mapping(game, saved, {1, grid});
    bank::ByteImage image{};
    OA_CHECK(
        bank::bank_write_image(
            &saved, persist::savegame_description, false, &image, persist::bank_layout
        )
    );
    bank::bank_destroy(&saved);
    const std::span<uint8_t> bytes(image.data, image.size);
    const bool loaded = load(saved, bytes);
    OA_CHECK(loaded);
    if (loaded) {
        OA_CHECK(saved.accounts->count == 1);
        OA_CHECK(bank::bank_open_account(&saved, "Mapping"));
        OA_CHECK(bank::bank_open_blob_name(&saved, "Data"));
        OA_CHECK(bank::bank_blob_size(&saved) == save.count);
        std::vector<uint8_t> restored(grid.size(), 0xa5);
        persist::save_read_terrain_mapping(game, saved, {1, restored});
        OA_CHECK(grid == restored);
    }

    // The single unpacked account starts with one blob entry. Move its data
    // one byte too far, then restore the offset and overstate the size.
    constexpr std::size_t entry = 0x22 + 0x20;
    constexpr uint32_t data = 0x22 + 0x20 + 16;
    if (bytes.size() >= data) {
        OA_CHECK(oa::base::bytes::load_le32(bytes.data() + entry + 8) == data);
        oa::base::bytes::store_le32(bytes.data() + entry + 8, data + 1);
        OA_CHECK(!load(saved, bytes));
        oa::base::bytes::store_le32(bytes.data() + entry + 8, data);
        oa::base::bytes::store_le32(
            bytes.data() + entry + 12, static_cast<uint32_t>(save.count + 1)
        );
        OA_CHECK(!load(saved, bytes));
        oa::base::bytes::store_le32(
            bytes.data() + entry + 12, static_cast<uint32_t>(save.count - 1)
        );
        OA_CHECK(load(saved, bytes));
        std::vector<uint8_t> untouched(grid.size(), 0xa5);
        const auto before = untouched;
        persist::save_read_terrain_mapping(game, saved, {1, untouched});
        OA_CHECK(untouched == before);
    }
    bank::bank_destroy(&saved);
    bank::byte_image_free(&image);
}

void check_mapping(const Save& save, std::span<const uint8_t> bytes) {
    bank::Bank saved{};
    const bool loaded = load(saved, bytes);
    OA_CHECK(loaded);
    if (loaded) {
        check_saved_fields(saved);
        OA_CHECK(persist::saved_players_fit(saved));
        static oa::kingdoms::KingdomsGame game{};
        game.map_tiles_x = save.tiles;
        game.map_tiles_y = 1;
        game.sight_grid = 1;
        std::vector<uint8_t> grid(static_cast<std::size_t>(save.count), 0xa5);
        persist::save_read_terrain_mapping(game, saved, {1, grid});
        OA_CHECK(bank::bank_blob_size(&saved) == save.count);
        uint32_t digest = 2166136261u;
        for (uint8_t byte : grid)
            digest = (digest ^ byte) * 16777619u;
        OA_CHECK(digest == save.fnv1a);
        std::printf("Mapping/Data %d bytes, FNV-1a %08x\n", save.count, digest);
        check_grid_image(save, game, grid);

        // One fewer tile changes the count. One more would round down to the same size.
        --game.map_tiles_x;
        bank::bank_blob_seek(&saved, 0);
        std::vector<uint8_t> untouched(grid.size(), 0xa5);
        const auto before = untouched;
        persist::save_read_terrain_mapping(game, saved, {1, untouched});
        OA_CHECK(untouched == before);
        OA_CHECK(save.mapping + 0x20 < bytes.size());
        if (save.mapping + 0x20 < bytes.size()) {
            OA_CHECK(!load(saved, bytes.first(save.mapping + 0x20)));
            OA_CHECK(!load(saved, bytes.first(bytes.size() - 1)));
            std::vector<uint8_t> corrupt(bytes.begin(), bytes.end());
            corrupt[save.mapping + 0x20] ^= 1;
            OA_CHECK(!load(saved, corrupt));
        }
    }
    bank::bank_destroy(&saved);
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
    for (const Save& save : kSaves) {
        const auto path = saves / save.name;
        std::printf("save %s\n", path.string().c_str());
        OA_CHECK(std::filesystem::is_regular_file(path, error));
        if (!std::filesystem::is_regular_file(path, error))
            continue;
        const auto bytes = read_file(path);
        check_save(bytes);
        check_mapping(save, bytes);
    }
    return oa::test::check_exit_status();
}
