// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/data/tdf/asset_open.hpp"

#include "oa/base/text/variant_path.hpp"
#include "oa/formats/hpi.hpp"

#include <exception>

namespace oa::kingdoms::data::tdf::reader {
namespace {

constexpr int32_t read_failed = -1;

ResourceFile* opened(void* file) {
    return static_cast<ResourceFile*>(file);
}

void* open_asset(void* context, const char* path) {
    auto& source = *static_cast<AssetSource*>(context);
    source.failed = false;
    try {
        return source.store->open(path);
    } catch (const std::exception&) {
        source.failed = true;
        return nullptr;
    }
}

/// A short read would leave bytes of the buffer unset, so it fails.
int32_t read_asset(void* context, void* file, void* buffer, int32_t size) {
    auto& source = *static_cast<AssetSource*>(context);
    int32_t count = read_failed;
    try {
        count = AssetStore::read(
            opened(file), {static_cast<uint8_t*>(buffer), static_cast<std::size_t>(size)}
        );
    } catch (const std::exception&) {
        count = read_failed;
    }
    if (count == size)
        return count;
    source.failed = true;
    return read_failed;
}

} // namespace

OpenPathHooks asset_open_hooks(AssetSource& source) noexcept {
    OpenPathHooks hooks{};
    hooks.context = &source;
    hooks.open_archived = open_asset;
    hooks.file_size = [](void*, void* file) {
        return static_cast<int32_t>(AssetStore::length(opened(file)));
    };
    hooks.seek = [](void*, void* file, int32_t position) {
        (void)AssetStore::seek(opened(file), static_cast<uint32_t>(position));
    };
    hooks.read = read_asset;
    hooks.file_flag = [](void*, void* file) {
        return static_cast<int32_t>(AssetStore::archived(opened(file)));
    };
    hooks.close = [](void*, void* file) { AssetStore::close(opened(file)); };
    return hooks;
}

const char* base_variant(void*) noexcept {
    return nullptr;
}

void write_base_path(
    void*,
    const char* variant,
    std::span<char> path,
    const char* directory,
    const char* stem,
    const char* extension
) noexcept {
    oa::base::text::build_variant_path(path, directory, stem, extension, variant, [](const char*) {
        return false;
    });
}

} // namespace oa::kingdoms::data::tdf::reader
