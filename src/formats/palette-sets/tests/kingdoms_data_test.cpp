// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every installed palette loads the table files the game copies, and every
// one but `aid_textures` has a picture whose colour map can be read.

#include "oa/formats/palette_sets.hpp"

#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <string_view>

namespace {

using oa::formats::palette_sets::TableFiles;
using oa::formats::palette_sets::load_tables;
using oa::formats::palette_sets::palette_from_picture;

constexpr std::size_t palette_count = 41;

constexpr std::string_view gameart_gray =
    "4316651be6de72eaf8508c743e4b98ef39c1e31e9baf52a1114140ceb5a04a8f";
constexpr std::string_view gameart_blue =
    "2e3f71d6da003121e9d6facc504a09a95c6ec45e5a56d73a2cb2b092c4eb5272";
constexpr std::string_view gameart_shade =
    "a1c36c6ba6164cb8aa3402a44e296c7ecc0d1e5db5d32ea98972c7f4a9d61da3";
constexpr std::string_view gameart_light =
    "efb88cd1141d042232c76bf64d61524291b979b2173e60ef578ebc0769ff6e42";
constexpr std::string_view gameart_alpha =
    "1f050e7f995876e9f8d6d6624b70c3482f114e1c70a2a8784625a7b38feadc41";

bool same(std::span<const uint8_t> left, std::span<const uint8_t> right) {
    return left.size() == right.size() && std::equal(left.begin(), left.end(), right.begin());
}

std::string folded_stem(std::string_view name) {
    const auto slash = name.find_last_of("\\/");
    if (slash != std::string_view::npos)
        name.remove_prefix(slash + 1);
    const auto dot = name.rfind('.');
    if (dot != std::string_view::npos)
        name = name.substr(0, dot);
    std::string stem(name);
    for (char& character : stem) {
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character - 'A' + 'a');
    }
    return stem;
}

bool digest_is(std::span<const uint8_t> bytes, std::string_view hex) {
    const auto text = oa::base::sha256::to_hex(oa::base::sha256::digest_of(bytes));
    return std::string_view(text.data(), text.size()) == hex;
}

void check_gameart(std::string_view stem, const oa::formats::palette_sets::TableSet& loaded) {
    if (stem != "gameart")
        return;
    OA_CHECK(digest_is(loaded.gray, gameart_gray));
    OA_CHECK(digest_is(loaded.blue, gameart_blue));
    OA_CHECK(digest_is(loaded.shade, gameart_shade));
    OA_CHECK(digest_is(loaded.light, gameart_light));
    OA_CHECK(digest_is(loaded.alpha, gameart_alpha));
}

void one_palette(const oa::AssetStore& store, std::string_view stem) {
    const std::string base = std::string("palettes/") + std::string(stem);
    const oa::AssetData alpha = store.read(base + ".alp");
    const oa::AssetData shade = store.read(base + ".shd");
    const oa::AssetData light = store.read(base + ".lht");
    const oa::AssetData gray = store.read(base + ".gry");
    const oa::AssetData blue = store.read(base + ".blu");
    TableFiles files;
    files.alpha = alpha.bytes;
    files.shade = shade.bytes;
    files.light = light.bytes;
    files.gray = gray.bytes;
    files.blue = blue.bytes;
    const auto loaded = load_tables(files);
    OA_CHECK(loaded.ok());
    if (!loaded.ok())
        return;
    OA_CHECK(same(loaded.value->alpha, alpha.bytes));
    OA_CHECK(same(loaded.value->shade, shade.bytes));
    OA_CHECK(same(loaded.value->light, light.bytes));
    OA_CHECK(same(loaded.value->gray, gray.bytes));
    OA_CHECK(same(loaded.value->blue, blue.bytes));
    check_gameart(stem, *loaded.value);

    const auto picture = store.read_if_present(base + ".pcx");
    if (!picture.has_value()) {
        OA_CHECK(stem == "aid_textures");
        return;
    }
    OA_CHECK(palette_from_picture(picture->bytes).ok());
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed palette tables");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());

    const auto found = store.find("palettes\\*.alp");
    std::size_t files = 0;
    for (const auto& entry : found) {
        if (entry.directory)
            continue;
        ++files;
        one_palette(store, folded_stem(entry.name));
    }
    OA_CHECK(files == palette_count);
    return oa::test::check_exit_status();
}
