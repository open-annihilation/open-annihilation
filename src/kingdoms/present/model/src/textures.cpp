// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include <cstddef>
#include <string>
#include <utility>

namespace oa::kingdoms::present::model {
namespace {

constexpr std::string_view texture_pattern = "textures\\*.GAF";
constexpr std::string_view logo = "logos.GAF";
constexpr uint32_t complete = 100;

/// The match keeps one texture table.
constexpr oa_ref32 texture_table = 1;

struct MountedTextures {
    TextureFiles& files;
    const AssetStore& store;
    std::string_view variant;

    /// A variant replaces a file only if it can be opened.
    [[nodiscard]] std::string resolve(std::string_view path) const {
        if (!variant.empty()) {
            std::string candidate(path);
            candidate.insert(path.find('\\'), "-" + std::string(variant));
            if (auto* file = store.open(candidate)) {
                AssetStore::close(file);
                return candidate;
            }
        }
        return std::string(path);
    }

    static int32_t count(void* context, std::string_view pattern) {
        auto& owner = *static_cast<MountedTextures*>(context);
        return owner.store.count_entries(owner.resolve(pattern), false);
    }

    static std::vector<FoundEntry> find(void* context, std::string_view pattern) {
        auto& owner = *static_cast<MountedTextures*>(context);
        return owner.store.find(owner.resolve(pattern));
    }

    static oa_ref32 load(void* context, std::string_view path) {
        auto& owner = *static_cast<MountedTextures*>(context);
        const auto file = owner.store.load_file_contents(owner.resolve(path));
        if (!file)
            return 0;
        namespace gaf = formats::gaf;
        auto parsed = gaf::parse(*file, gaf::PixelData::decoded, UINT16_MAX, gaf::Game::kingdoms);
        if (!parsed.ok())
            return 0;
        owner.files.archives.push_back(std::move(*parsed.archive));
        return static_cast<oa_ref32>(owner.files.archives.size());
    }
};

} // namespace

void render_load_logo_textures(
    KingdomsGame& game, std::vector<oa_ref32>& links, oa_ref32 list_ref, const TextureSource& source
) {
    if (!source.count)
        not_implemented("texture file count");
    const int32_t count = source.count(source.context, texture_pattern);
    if (count < 0 || !list_ref)
        not_implemented("texture table");
    game.texture_count = count - 1;
    links.resize(static_cast<std::size_t>(count));
    game.texture_list = list_ref;
    if (!source.find)
        not_implemented("texture directory");
    const auto entries = source.find(source.context, texture_pattern);
    std::size_t slot = 0;
    uint32_t progress = 0;
    for (const auto& entry : entries) {
        if (!same_archive_file_name(entry.name, logo)) {
            if (!source.load)
                not_implemented("texture archive");
            if (slot >= links.size() || game.texture_count == 0)
                not_implemented("texture table capacity");
            std::string path = "textures\\";
            path.append(entry.name, 0, entry.name.rfind('.'));
            path += ".GAF";
            links[slot++] = source.load(source.context, path);
            game.texture_percent =
                static_cast<uint8_t>(static_cast<int32_t>(progress) / game.texture_count);
        }
        progress += complete;
    }
    if (!entries.empty())
        game.texture_percent = complete;
    game.anim_play_count = 0;
    game.anim_play_list = 0;
}

void render_load_logo_textures(
    KingdomsGame& game, TextureFiles& files, const AssetStore& store, std::string_view variant
) {
    files = {};
    MountedTextures owner{files, store, variant};
    render_load_logo_textures(
        game,
        files.links,
        texture_table,
        {&owner, MountedTextures::count, MountedTextures::find, MountedTextures::load}
    );
}

} // namespace oa::kingdoms::present::model
