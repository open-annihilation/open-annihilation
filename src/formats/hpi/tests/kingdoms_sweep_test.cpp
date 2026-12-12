// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Kingdoms installation OA_KINGDOMS_GAME_DIR names: sixteen root archives
// and 181 map packages, with the entry counts pinned here, and the archive
// each disputed path is read from. Without that folder the test skips.
#include "oa/formats/hpi.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include "kingdoms_pins.inc"

#include <cctype>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

char lower_ascii(unsigned char character) {
    if (character >= 'A' && character <= 'Z')
        return static_cast<char>(character - 'A' + 'a');
    return static_cast<char>(character);
}

bool same_text(std::string_view left, std::string_view right) {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (lower_ascii(static_cast<unsigned char>(left[index])) !=
            lower_ascii(static_cast<unsigned char>(right[index])))
            return false;
    return true;
}

std::string file_name(const char* path) {
    const std::string text(path);
    const auto slash = text.find_last_of("/\\");
    return slash == std::string::npos ? text : text.substr(slash + 1);
}

// This install prefixes every map package name with one space. The pinned
// path is that name without the space, so the comparison drops it.
std::string_view package_name(std::string_view name) {
    if (!name.empty() && name.front() == ' ')
        return name.substr(1);
    return name;
}

std::string extension_of(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    const auto name = slash == std::string_view::npos ? path : path.substr(slash + 1);
    const auto dot = name.find_last_of('.');
    if (dot == std::string_view::npos)
        return {};
    std::string extension(name.substr(dot + 1));
    for (auto& character : extension)
        character = lower_ascii(static_cast<unsigned char>(character));
    return extension;
}

bool starts_with_kmap(std::string_view path) {
    if (path.size() < 5)
        return false;
    return same_text(path.substr(0, 5), "kmap/");
}

const oa::HpiArchive* mounted_named(const oa::AssetStore& store, const char* name) {
    const auto& paths = store.mount_paths();
    for (std::size_t index = 0; index < paths.size(); ++index)
        if (same_text(paths[index].filename().string(), name))
            return &store.mounted(index);
    return nullptr;
}

} // namespace

int main() {
    static_assert(std::size(kKingdomsBootArchives) == 16);
    static_assert(std::size(kKingdomsMapPackages) == 181);
    static_assert(std::size(kKingdomsDisputedPaths) == 180);

    const auto folder =
        oa::test::require_kingdoms_game_directory("the Kingdoms archives and map packages");
    const auto install = oa::inspect_kingdoms_install(folder);
    OA_CHECK(install.present);
    OA_CHECK(install.gog);
    OA_CHECK(install.iron_plague);

    oa::AssetStore store(folder);
    const auto report = store.discover(oa::kingdoms_discovery_plan());
    OA_CHECK(store.mount_paths().size() == 16);
    bool dropped_mod = false;
    for (const auto& outcome : report) {
        if (!same_text(outcome.path.filename().string(), "gog-mod.hpi"))
            continue;
        dropped_mod = true;
        OA_CHECK(!outcome.mounted);
        OA_CHECK(outcome.error.find("signature") != std::string::npos);
    }
    OA_CHECK(dropped_mod);

    for (const auto& pin : kKingdomsBootArchives) {
        const auto* archive = mounted_named(store, pin.path);
        if (archive == nullptr) {
            std::fprintf(stderr, "missing root archive %s\n", pin.path);
            OA_CHECK(archive != nullptr);
            continue;
        }
        const auto count = archive->entries().size();
        if (count != pin.entries) {
            std::fprintf(stderr, "%s has %zu entries, pinned %u\n", pin.path, count, pin.entries);
            OA_CHECK(count == pin.entries);
        }
    }

    const auto packages = oa::kingdoms_map_packages(folder);
    OA_CHECK(packages.size() == std::size(kKingdomsMapPackages));
    for (const auto& pin : kKingdomsMapPackages) {
        const auto wanted = file_name(pin.path);
        std::optional<oa::HpiArchive> archive;
        for (const auto& package : packages) {
            const auto on_disk = package.filename().string();
            if (!same_text(package_name(on_disk), wanted))
                continue;
            auto opened = oa::open_hpi_file(package);
            if (!opened.ok()) {
                std::fprintf(stderr, "cannot open %s\n", package.string().c_str());
                OA_CHECK(opened.ok());
                break;
            }
            archive = std::move(*opened.value);
            break;
        }
        if (!archive) {
            std::fprintf(stderr, "missing map package %s\n", pin.path);
            OA_CHECK(archive.has_value());
            continue;
        }
        const auto entries = archive->entries();
        if (entries.size() != pin.entries) {
            std::fprintf(
                stderr, "%s has %zu entries, pinned %u\n", pin.path, entries.size(), pin.entries
            );
            OA_CHECK(entries.size() == pin.entries);
        }
        bool tnt = false;
        bool ota = false;
        bool crt = false;
        bool txt = false;
        for (const auto& entry : entries) {
            if (!starts_with_kmap(entry.path)) {
                std::fprintf(
                    stderr, "%s entry %s is not under kmap/\n", pin.path, entry.path.c_str()
                );
                OA_CHECK(starts_with_kmap(entry.path));
            }
            const auto extension = extension_of(entry.path);
            tnt = tnt || extension == "tnt";
            ota = ota || extension == "ota";
            crt = crt || extension == "crt";
            txt = txt || extension == "txt";
        }
        OA_CHECK(tnt && ota && crt && txt);
    }

    const auto sidedata = store.read("gamedata/sidedata.tdf");
    OA_CHECK(same_text(sidedata.source.filename().string(), "IPData.hpi"));
    std::string folded(sidedata.bytes.begin(), sidedata.bytes.end());
    for (auto& character : folded)
        character = lower_ascii(static_cast<unsigned char>(character));
    OA_CHECK(folded.find("creon") != std::string::npos);

    for (const auto& pin : kKingdomsDisputedPaths) {
        const auto data = store.read(pin.path);
        if (!same_text(data.source.filename().string(), pin.archive)) {
            std::fprintf(
                stderr,
                "%s came from %s, pinned %s\n",
                pin.path,
                data.source.filename().string().c_str(),
                pin.archive
            );
            OA_CHECK(same_text(data.source.filename().string(), pin.archive));
        }
    }

    if (oa::test::failed_checks() == 0)
        std::printf("Kingdoms archives: 16 root, 181 map packages, 180 disputed paths\n");
    return oa::test::check_exit_status();
}
