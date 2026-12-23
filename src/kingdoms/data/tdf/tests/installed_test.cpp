// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every installed definition tree, including earlier versions hidden by later archives.
#include "oa/formats/hpi.hpp"
#include "oa/formats/tdf.hpp"
#include "oa/kingdoms/data/tdf/asset_open.hpp"
#include "oa/kingdoms/data/tdf/reader.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <span>
#include <string>

namespace {

namespace reader = oa::kingdoms::data::tdf::reader;
namespace tdf = oa::formats::tdf;

struct Pin {
    uint64_t input{};
    uint64_t tree{};
    unsigned copies{};
};

constexpr Pin pins[] = {
#include "installed_pins.inc"
};

unsigned seen[std::size(pins)]{};

// FNV-1a over a preorder walk. Strings include their NUL. The implicit root
// has no name in the file. Properties stay in lookup order, children in file order.
struct Digest {
    uint64_t value{14695981039346656037ULL};

    void byte(uint8_t b) {
        constexpr uint64_t prime = 1099511628211ULL;
        value = (value ^ b) * prime;
    }

    void word(uint32_t n) {
        for (unsigned shift = 0; shift < 32; shift += 8)
            byte(static_cast<uint8_t>(n >> shift));
    }

    void text(const char* s) {
        while (*s != 0)
            byte(static_cast<uint8_t>(*s++));
        byte(0);
    }

    void block(const tdf::Block& section) {
        word(section.body_hash);
        word(section.property_count);
        word(section.child_count);
        for (uint32_t i = 0; i < section.property_count; ++i) {
            text(section.properties[i].key);
            text(section.properties[i].value);
        }
        for (uint32_t i = 0; i < section.child_count; ++i) {
            const auto& child = *section.children[i];
            text(child.name);
            block(child);
        }
    }
};

struct File {
    std::span<const uint8_t> bytes{};
    bool archived{};
    tdf::OwnedDocument tree{};
};

/// Finds the pin of a file by its bytes, or null for contents not installed.
const Pin* find_pin(const char* source, const char* path, std::span<const uint8_t> bytes) {
    Digest input;
    for (const auto b : bytes)
        input.byte(b);
    const auto* pin = std::lower_bound(
        std::begin(pins), std::end(pins), input.value, [](const Pin& item, uint64_t key) {
            return item.input < key;
        }
    );
    if (pin != std::end(pins) && pin->input == input.value)
        return pin;
    std::fprintf(stderr, "%s/%s has unexpected contents\n", source, path);
    return nullptr;
}

void check_file(
    const std::string& source,
    const std::string& path,
    std::span<const uint8_t> bytes,
    bool archived
) {
    const Pin* pin = find_pin(source.c_str(), path.c_str(), bytes);
    OA_CHECK(pin != nullptr);
    if (pin == nullptr)
        return;
    ++seen[pin - pins];
    File file{bytes, archived};
    reader::DefinitionDocument document;
    reader::OpenPathHooks hooks{};
    hooks.context = &file;
    auto open = [](void* context, const char*) { return context; };
    if (archived)
        hooks.open_archived = open;
    else
        hooks.open_loose = open;
    hooks.file_size = [](void*, void* handle) {
        return static_cast<int32_t>(static_cast<File*>(handle)->bytes.size());
    };
    hooks.seek = [](void*, void*, int32_t position) { OA_CHECK(position == 0); };
    hooks.read = [](void*, void* handle, void* buffer, int32_t size) {
        const auto data = static_cast<File*>(handle)->bytes;
        if (size < 0 || static_cast<std::size_t>(size) != data.size())
            return int32_t{-1};
        std::memcpy(buffer, data.data(), data.size());
        return size;
    };
    hooks.file_flag = [](void*, void* handle) {
        return int32_t{static_cast<File*>(handle)->archived};
    };
    hooks.describe = [](void* context,
                        reader::DefinitionDocument&,
                        void* buffer,
                        int32_t size,
                        int32_t flag,
                        const char* name) {
        auto& opened = *static_cast<File*>(context);
        OA_CHECK(flag == static_cast<int32_t>(opened.archived));
        tdf::ParseError error{};
        if (!opened.tree.parse(
                {static_cast<const char*>(buffer), static_cast<std::size_t>(size)}, &error
            ))
            std::fprintf(stderr, "%s failed to parse at byte %u\n", name, error.offset);
    };
    hooks.close = [](void*, void*) {};
    OA_CHECK(reader::open_path(document, path.c_str(), archived ? 0u : 1u, hooks) == 1);
    OA_CHECK(file.tree.root() != nullptr);
    if (!file.tree.root())
        return;
    Digest actual;
    actual.block(*file.tree.root());
    if (actual.value != pin->tree)
        std::fprintf(
            stderr,
            "%s/%s tree digest %016llx, expected %016llx\n",
            source.c_str(),
            path.c_str(),
            static_cast<unsigned long long>(actual.value),
            static_cast<unsigned long long>(pin->tree)
        );
    OA_CHECK(actual.value == pin->tree);
}

/// Opens a definition the match reads through the mounted files.
void check_mounted(const oa::AssetStore& store, const char* path) {
    struct Mounted : reader::AssetSource {
        tdf::OwnedDocument tree{};
        const Pin* pin{};
        int32_t flag{};
    } mounted;

    mounted.store = &store;
    auto hooks = reader::asset_open_hooks(mounted);
    hooks.describe = [](void* context,
                        reader::DefinitionDocument&,
                        void* buffer,
                        int32_t size,
                        int32_t flag,
                        const char* name) {
        auto& file = static_cast<Mounted&>(*static_cast<reader::AssetSource*>(context));
        const auto count = static_cast<std::size_t>(size);
        file.pin = find_pin("mounted", name, {static_cast<const uint8_t*>(buffer), count});
        file.flag = flag;
        OA_CHECK(file.tree.parse({static_cast<const char*>(buffer), count}));
    };
    reader::DefinitionDocument document;
    OA_CHECK(reader::open_path(document, path, 0, hooks) == 1);
    OA_CHECK(mounted.flag == 1);
    OA_CHECK(mounted.pin != nullptr && mounted.tree.root() != nullptr);
    if (mounted.pin == nullptr || mounted.tree.root() == nullptr)
        return;
    Digest actual;
    actual.block(*mounted.tree.root());
    OA_CHECK(actual.value == mounted.pin->tree);
}

void check_archive(const std::string& source, const oa::HpiArchive& archive) {
    for (const auto& entry : archive.entries()) {
        if (!oa::match_wildcard(entry.path, "*.tdf") && !oa::match_wildcard(entry.path, "*.fbi") &&
            !oa::match_wildcard(entry.path, "*.ota"))
            continue;
        const auto data = archive.read(entry.path);
        OA_CHECK(data.ok());
        if (data.ok())
            check_file(source, entry.path, *data.value, true);
    }
}

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("the installed definition trees");
    oa::AssetStore store(folder);
    store.discover(oa::kingdoms_discovery_plan());
    for (std::size_t i = 0; i < store.mount_paths().size(); ++i)
        check_archive(store.mount_paths()[i].filename().string(), store.mounted(i));
    for (const auto& package : oa::kingdoms_map_packages(folder)) {
        const auto archive = oa::open_hpi_file(package);
        OA_CHECK(archive.ok());
        if (archive.ok())
            check_archive(package.filename().string(), *archive.value);
    }
    for (const char* name : {"keys.tdf", "startup.tdf"}) {
        const auto data = store.read(name, oa::LoosePolicy::prefer_loose);
        OA_CHECK(!data.archived);
        check_file("loose", name, data.bytes, false);
    }
    check_mounted(store, "GameData\\AINames.tdf");
    check_mounted(store, "gamedata\\interface.TDF");
    unsigned files = 0;
    for (std::size_t i = 0; i < std::size(pins); ++i) {
        OA_CHECK(seen[i] == pins[i].copies);
        files += seen[i];
    }
    std::printf("%u installed definitions, %zu distinct texts\n", files, std::size(pins));
    OA_CHECK(files == 2486);
    return oa::test::check_exit_status();
}
