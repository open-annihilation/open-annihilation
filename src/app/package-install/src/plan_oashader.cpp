// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A standalone shader must pass the same checks as a shader in a graphics
// pack. Check the archive before the question and the staged files before
// replacing anything.
#include "oashader.hpp"
#include "prompt_text.hpp"
#include "visual_package.hpp"

#include "oa/app/game_files/game_directory.hpp"
#include "oa/data/content_bundles.hpp"
#include "oa/data/content_bundles/content_needs.hpp"
#include "oa/platform/preferences/identity.hpp"
#include "oa/present/shader_packs.hpp"

#include <algorithm>
#include <utility>

namespace oa::app::package_install::oashader {

namespace fs = std::filesystem;
namespace shaders = oa::present::shader_packs;
namespace bundles = oa::data::content_bundles;

namespace {

/// Uses the profile chosen by the menu, or the game's default for an opened file.
std::string game_refusal(const shaders::Manifest& manifest, const PackageOptions& options) {
    const auto* game = oa::platform::find_game(options.game);
    return bundles::package_game_refusal(
        manifest.supported_games, game ? game->id : oa::platform::game_in_play().id
    );
}

} // namespace

bool read_manifest(
    std::span<const uint8_t> bytes,
    const ManifestContext& context,
    Package& package,
    Problem& problem
) {
    shaders::Manifest manifest;
    std::string error;
    if (!shaders::read_manifest(bytes, manifest, error)) {
        problem.refusal = Refusal::manifest_errors;
        problem.lines.push_back(std::move(error));
        return false;
    }
    if (manifest.id.starts_with("own-") || windows_device_name(manifest.id)) {
        problem.refusal = Refusal::reserved_id;
        problem.subject = manifest.id;
        return false;
    }
    problem.detail = game_refusal(manifest, *context.options);
    if (!problem.detail.empty()) {
        problem.refusal = Refusal::unfit;
        return false;
    }
    // load_shader_folder opens these exact names on case-sensitive disks.
    for (const auto& file : package.files) {
        if (file.name != shaders::manifest_file && file.name != manifest.source) {
            problem.refusal = Refusal::outside_layout;
            problem.subject = file.name;
            return false;
        }
    }
    std::vector<uint8_t> source;
    const auto read =
        context.read_entry(context.reader, manifest.source, shaders::most_source_bytes, source);
    if (read != EntryRead::read) {
        problem.refusal = Refusal::missing_entry;
        problem.subject = manifest.source;
        problem.detail =
            manifest.source + (read == EntryRead::missing
                                   ? ": the file is missing"
                                   : ": the file cannot be read or is larger than 256 KiB");
        return false;
    }
    shaders::Shader checked;
    if (!shaders::check_source(manifest, source, checked, problem.detail)) {
        problem.refusal = Refusal::unfit;
        return false;
    }
    package.incoming.id = manifest.id;
    package.incoming.name = manifest.name;
    package.incoming.version = manifest.version;
    return true;
}

InstalledPackage read_installed(const fs::path& folder) {
    return detail::read_visual_folder(
        folder,
        shaders::manifest_file,
        shaders::most_manifest_bytes,
        [](std::span<const uint8_t> bytes) {
            shaders::Manifest manifest;
            std::string error;
            if (!shaders::read_manifest(bytes, manifest, error))
                return InstalledPackage{};
            InstalledPackage installed{};
            installed.kind = FolderKind::package;
            installed.id = std::move(manifest.id);
            installed.name = std::move(manifest.name);
            installed.version = std::move(manifest.version);
            installed.author = std::move(manifest.author);
            installed.description = std::move(manifest.description);
            installed.supported_games = std::move(manifest.supported_games);
            installed.required_expansions = std::move(manifest.required_expansions);
            return installed;
        }
    );
}

std::optional<InstalledPackage> read_backup(const fs::path& folder) {
    return detail::read_visual_backup(folder, read_installed);
}

bool check_staged(
    const fs::path& staging, const Package& package, const PackageOptions& options, Problem& problem
) {
    shaders::Shader shader;
    if (!shaders::load_shader_folder(staging, shader, problem.detail)) {
        problem.refusal = Refusal::unfit;
        return false;
    }
    const auto& manifest = shader.manifest;
    if (manifest.id != package.incoming.id || manifest.version != package.incoming.version ||
        manifest.name != package.incoming.name) {
        problem.refusal = Refusal::changed;
        return false;
    }
    problem.detail = game_refusal(manifest, options);
    if (!problem.detail.empty()) {
        problem.refusal = Refusal::unfit;
        return false;
    }
    if (manifest.required_expansions.empty())
        return true;
    // Staging is a direct child of the player's Shaders folder.
    const auto copied = copied_content_bundles(staging.parent_path().parent_path());
    const auto installed = options.game_folder.empty()
                               ? std::vector<std::string>{}
                               : copied_content_bundles(options.game_folder);
    for (const auto& id : manifest.required_expansions) {
        if (std::ranges::find(copied, id) == copied.end() &&
            std::ranges::find(installed, id) == installed.end()) {
            problem.refusal = Refusal::unfit;
            const auto* bundle = bundles::find_bundle(id);
            problem.detail = detail::fill(
                "This shader needs the {name} expansion.",
                {{"name", bundle ? std::string(bundle->english_name) : id}}
            );
            return false;
        }
    }
    return true;
}

} // namespace oa::app::package_install::oashader
