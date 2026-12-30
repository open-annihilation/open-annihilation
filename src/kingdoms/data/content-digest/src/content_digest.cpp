// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One digest per kind of file a Kingdoms match plays.

#include "oa/kingdoms/data/content_digest.hpp"

#include "oa/base/sha256.hpp"
#include "oa/data/mutators/loadout.hpp"
#include "oa/formats/hpi.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::data::content_digest {
namespace {

/// The digest of one kind: the shared layer digest the rooms compare mutators
/// with, over a layer of every file the store provides for that kind.
base::sha256::Digest digest_kind(
    const AssetStore& store,
    const std::function<bool(const std::string&)>& played,
    std::vector<std::string> paths
) {
    if (played)
        std::erase_if(paths, std::not_fn(played));
    MutatorLayerSpec files;
    files.entries.reserve(paths.size());
    for (std::string& path : paths) {
        auto& entry = files.entries.emplace_back();
        entry.path = std::move(path);
        entry.kind = MutatorSourceKind::contents;
    }
    return oa::data::mutators::layer_digest(files, [&store](std::string_view path) {
        // A listed file with no bytes to read hashes as an empty file.
        auto data = store.read_if_present(path);
        return data ? std::move(data->bytes) : std::vector<uint8_t>{};
    });
}

} // namespace

std::string_view kind_name(std::size_t kind) {
    switch (kind) {
    case static_cast<std::size_t>(Kind::scripts):
        return "scripts";
    case static_cast<std::size_t>(Kind::models):
        return "models";
    case static_cast<std::size_t>(Kind::features):
        return "feature definitions";
    case static_cast<std::size_t>(Kind::menus):
        return "menus";
    default:
        return {};
    }
}

Digests
content_digests(const AssetStore& store, const std::function<bool(const std::string&)>& played) {
    Digests result;
    result.kinds[static_cast<std::size_t>(Kind::scripts)] =
        digest_kind(store, played, store.list_effective("scripts", ".cob"));
    result.kinds[static_cast<std::size_t>(Kind::models)] =
        digest_kind(store, played, store.list_effective("objects3d", ".3do"));
    result.kinds[static_cast<std::size_t>(Kind::features)] =
        digest_kind(store, played, store.list_effective_recursive("features", ".tdf"));
    result.kinds[static_cast<std::size_t>(Kind::menus)] =
        digest_kind(store, played, store.list_effective("guis", ".gui"));
    return result;
}

} // namespace oa::kingdoms::data::content_digest
