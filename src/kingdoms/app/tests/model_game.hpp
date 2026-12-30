// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The installed game's models as a match loads them, for the tests that draw
// or pose one with no match around it.
#pragma once

#include "match_setup.hpp"

#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace oa::kingdoms::app::test {

namespace core = present::core;
namespace model = present::model;
namespace scene = present::scene;

/// The installed game's models, textures and one side's colours.
struct Game {
    oa::AssetStore store;
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::ModelCache cache;
    app::MatchPalette colours;
    std::vector<const uint8_t*> addresses;
    core::PictureAccess pixels{};

    /// Reads the installed game's shared pictures and tables.
    ///
    /// @param tested what the caller tests, for the line it skips with
    ///     without an installation
    explicit Game(const char* tested) : store(oa::test::require_kingdoms_game_directory(tested)) {
        store.discover(oa::kingdoms_discovery_plan());
        model::render_load_logo_textures(*game, files, store);
        int32_t key = 0;
        core::PictureFileHooks paths{};
        paths.path = [](void*, const char* directory, const char* stem, const char* extension) {
            return std::string(directory) + "/" + stem + "." + extension;
        };
        core::render_read_renderinfo(store, key, paths);
        OA_CHECK(key != 0);
        profile.rules.model.texture_key = static_cast<uint8_t>(key);
        profile.rules.model.shot_key = profile.rules.model.texture_key;
        OA_CHECK(colours.open(store, "ara_textures", 1) == 1);
        const auto table = [&](const char* extension, auto file, auto field) {
            OA_CHECK(colours.open_table(store, "ara_textures", extension, file, field) == 1);
        };
        using app::palettes::TableFiles;
        using app::palettes::TableSet;
        table(".shd", &TableFiles::shade, &TableSet::shade);
        table(".blu", &TableFiles::blue, &TableSet::blue);
        table(".alp", &TableFiles::alpha, &TableSet::alpha);
        profile.units[0] = &colours.set;
        // A reference is the place of an address in the list, from one.
        pixels.context = this;
        pixels.refer = [](void* owner, const void* address) -> core::PictureReference {
            auto& seen = static_cast<Game*>(owner)->addresses;
            seen.push_back(static_cast<const uint8_t*>(address));
            return static_cast<core::PictureReference>(seen.size());
        };
        pixels.resolve = [](void* owner, core::PictureReference reference) {
            return const_cast<uint8_t*>(static_cast<Game*>(owner)->addresses.at(reference - 1));
        };
    }

    /// Loads a model of the game's and readies it as a match does.
    ///
    /// @param name the model's file name, without its folder and extension
    /// @return the model, kept by the cache
    model::LoadedGeometry& load(const std::string& name) {
        const auto root = model::load_unit_geometry(
            *game, cache, files, store, profile.rules, name, "objects3d/" + name + ".3do"
        );
        OA_CHECK(root != 0);
        auto& geometry = cache.models.at(root);
        if (!geometry.mesh.model.model) {
            model::load_source_model(store, geometry);
            model::prepare_mesh_model(cache, root);
        }
        return geometry;
    }

    /// Returns a frame of a bound texture, as the match gives it to the painter.
    static core::Picture texture(void* owner, oa_ref32 slot, uint16_t frame) {
        auto& game = *static_cast<Game*>(owner);
        const auto& cel = game.cache.textures.at(slot - 1)->frames.at(frame);
        core::Picture image{};
        image.width = cel.width;
        image.height = cel.height;
        image.origin_x = cel.origin_x;
        image.origin_y = cel.origin_y;
        image.key = cel.transparency_index;
        image.data = game.pixels.refer(owner, cel.pixels.data());
        return image;
    }
};

} // namespace oa::kingdoms::app::test
