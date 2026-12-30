// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Every map, mission and map-package TNT, OTA and scenario file in the
// Kingdoms installation. Section archives are not opened.

#include "oa/formats/crt.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <cctype>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {

namespace fs = std::filesystem;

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

std::string lower_copy(std::string_view text) {
    std::string out(text);
    for (auto& character : out)
        character = lower_ascii(static_cast<unsigned char>(character));
    return out;
}

std::string_view file_name(std::string_view path) {
    const auto slash = path.find_last_of("/\\");
    return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

std::string_view extension_of(std::string_view path) {
    const auto name = file_name(path);
    const auto dot = name.find_last_of('.');
    if (dot == std::string_view::npos)
        return {};
    return name.substr(dot + 1);
}

std::string_view first_folder(std::string_view path) {
    const auto slash = path.find_first_of("/\\");
    if (slash == std::string_view::npos)
        return {};
    return path.substr(0, slash);
}

bool is_map_or_mission(std::string_view path) {
    const auto folder = first_folder(path);
    return same_text(folder, "maps") || same_text(folder, "missions");
}

struct Counts {
    int tnt = 0;
    int ota = 0;
    int crt = 0;
    int packages = 0;
    int exceptions = 0;
    int failures = 0;
};

void note_failure(Counts& counts, std::string_view where, std::string_view detail) {
    ++counts.failures;
    if (counts.failures <= 20)
        std::cerr << where << ": " << detail << '\n';
}

void parse_entry(
    Counts& counts, std::string_view path, const std::vector<uint8_t>& bytes, bool mission_tree
) {
    const auto extension = lower_copy(extension_of(path));
    if (extension != "tnt" && extension != "ota" && extension != "crt")
        return;
    if (mission_tree && !is_map_or_mission(path))
        return;
    if (extension == "tnt") {
        const auto parsed = oa::formats::tnt::parse(bytes, oa::formats::tnt::Accepted::kingdoms);
        if (!parsed.ok()) {
            note_failure(counts, path, parsed.error ? parsed.error->message : "tnt");
            return;
        }
        ++counts.tnt;
        return;
    }
    if (extension == "ota") {
        const std::string text(bytes.begin(), bytes.end());
        const auto parsed = oa::formats::ota::parse(text);
        if (!parsed.ok()) {
            note_failure(counts, path, parsed.error ? parsed.error->message : "ota");
            return;
        }
        ++counts.ota;
        return;
    }
    const auto parsed = oa::formats::crt::parse(bytes);
    if (!parsed.ok()) {
        note_failure(counts, path, parsed.error ? parsed.error->message : "scenario");
        return;
    }
    if (parsed.scenario->rules_unread) {
        note_failure(counts, path, "the scenario's rules were not read");
        return;
    }
    ++counts.crt;
}

void parse_archive(Counts& counts, const oa::HpiArchive& archive, bool mission_tree) {
    for (const auto& entry : archive.entries()) {
        const auto extension = lower_copy(extension_of(entry.path));
        if (extension != "tnt" && extension != "ota" && extension != "crt")
            continue;
        if (mission_tree && !is_map_or_mission(entry.path))
            continue;
        const auto bytes = archive.read(entry.path);
        if (!bytes.ok()) {
            note_failure(counts, entry.path, "archive read failed");
            continue;
        }
        parse_entry(counts, entry.path, *bytes.value, mission_tree);
    }
}

const char* root_archives[] = {"maps.hpi", "missions.hpi", "IPMissions.hpi"};

} // namespace

int main() {
    const auto folder = oa::test::require_kingdoms_game_directory("Kingdoms maps and scenarios");
    Counts counts;
    for (const auto* name : root_archives) {
        std::optional<fs::path> found;
        for (const auto& entry : fs::directory_iterator(folder)) {
            if (entry.is_regular_file() && same_text(entry.path().filename().string(), name))
                found = entry.path();
        }
        if (!found) {
            std::cerr << "missing " << name << '\n';
            OA_CHECK(found.has_value());
            continue;
        }
        auto opened = oa::open_hpi_file(*found);
        if (!opened.ok()) {
            std::cerr << "cannot open " << found->string() << '\n';
            OA_CHECK(opened.ok());
            continue;
        }
        parse_archive(counts, *opened.value, true);
    }

    const fs::path maps_dir = folder / "Maps";
    if (fs::is_directory(maps_dir)) {
        for (const auto& entry : fs::directory_iterator(maps_dir)) {
            if (!entry.is_regular_file())
                continue;
            if (!same_text(extension_of(entry.path().filename().string()), "kmp"))
                continue;
            ++counts.packages;
            auto opened = oa::open_hpi_file(entry.path());
            if (!opened.ok()) {
                note_failure(counts, entry.path().string(), "cannot open map package");
                continue;
            }
            parse_archive(counts, *opened.value, false);
        }
    }

    std::cout << "kingdoms maps: tnt " << counts.tnt << " ota " << counts.ota << " crt "
              << counts.crt << " packages " << counts.packages << " exceptions "
              << counts.exceptions << " failures " << counts.failures << '\n';
    // This install: maps.hpi, missions.hpi and IPMissions.hpi entries under
    // maps/ or missions/, plus every map file inside the 181 map packages.
    OA_CHECK(counts.packages == 181);
    OA_CHECK(counts.tnt == 283);
    OA_CHECK(counts.ota == 283);
    OA_CHECK(counts.crt == 209);
    OA_CHECK(counts.exceptions == 0);
    OA_CHECK(counts.failures == 0);
    return oa::test::check_exit_status();
}
