// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// --check-map-side: the played profile's map side reaches select_map.
// The run layers a mod folder (--mod-dir). The check writes maps/wide.ota
// and maps/wide.tnt there. The header names 1,282 attribute cells, two past
// the side the original games ship. With no profile, select_map returns 0
// and map_refusal gives the larger-than sentence. With --mod naming an
// oamod.yaml whose limits.map-side is 2,040, select_map keeps the map.

#include "oa/app/runtime.hpp"
#include "oa/data/limits.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/platform/files.hpp"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace oa::app {

namespace {

namespace tnt = oa::formats::tnt;
namespace limits = oa::data::limits;

/// The map the check writes into the mod folder.
constexpr std::string_view kStem = "wide";

/// Two cells past the side the original games ship, and a whole tile grid.
constexpr uint32_t kSide = limits::base_map_side + tnt::layout::attribute_cells_per_tile_edge;

/// A two-player schema select_map accepts.
constexpr std::string_view kOta = "[GlobalHeader]\n"
                                  "{\n"
                                  "planet=Green Planet;\n"
                                  "memory=16 mb;\n"
                                  "SCHEMACOUNT=1;\n"
                                  "[Schema 0]\n"
                                  "{\n"
                                  "Type=Network 1;\n"
                                  "SurfaceMetal=9;\n"
                                  "MohoMetal=40;\n"
                                  "[specials]\n"
                                  "{\n"
                                  "[special0]\n"
                                  "{\n"
                                  "specialwhat=StartPos1;\n"
                                  "XPos=256;\n"
                                  "ZPos=256;\n"
                                  "}\n"
                                  "[special1]\n"
                                  "{\n"
                                  "specialwhat=StartPos2;\n"
                                  "XPos=768;\n"
                                  "ZPos=768;\n"
                                  "}\n"
                                  "}\n"
                                  "}\n"
                                  "missionname=Wide;\n"
                                  "missiondescription=A map past 1280 cells.;\n"
                                  "numplayers=2;\n"
                                  "size=1282 x 1282;\n"
                                  "}\n";

/// Throws when a step of the check fails.
///
/// @param ok the step passed
/// @param what what failed
void require(bool ok, std::string_view what) {
    if (!ok)
        throw std::runtime_error("map side check: " + std::string(what));
}

void put32(std::vector<uint8_t>& bytes, std::size_t at, uint32_t value) {
    bytes[at] = static_cast<uint8_t>(value);
    bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
    bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
    bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
}

/// A version 0x2000 file whose header names `kSide` cells. The body is one
/// blank tile and no features, present only when `body` is set: the side
/// check happens before the body is read, and select_map keeps a map only
/// when the whole file parses.
std::vector<uint8_t> wide_map(bool body) {
    const uint32_t tiles_across = kSide / tnt::layout::attribute_cells_per_tile_edge;
    const std::size_t tile_map_bytes =
        static_cast<std::size_t>(tiles_across) * tiles_across * sizeof(uint16_t);
    const std::size_t attribute_bytes =
        static_cast<std::size_t>(kSide) * kSide * tnt::layout::current_attribute_bytes;
    const std::size_t tile_map_at = tnt::layout::header_bytes;
    const std::size_t attributes_at = tile_map_at + tile_map_bytes;
    const std::size_t tiles_at = attributes_at + attribute_bytes;
    const std::size_t features_at = tiles_at + tnt::layout::tile_bytes;
    std::vector<uint8_t> bytes(body ? features_at : tnt::layout::header_bytes);
    put32(bytes, 0, static_cast<uint32_t>(tnt::Version::total_annihilation));
    put32(bytes, 4, kSide);
    put32(bytes, 8, kSide);
    if (!body)
        return bytes;
    put32(bytes, 12, static_cast<uint32_t>(tile_map_at));
    put32(bytes, 16, static_cast<uint32_t>(attributes_at));
    put32(bytes, 20, static_cast<uint32_t>(tiles_at));
    put32(bytes, 24, 1);
    put32(bytes, 28, 0);
    put32(bytes, 32, static_cast<uint32_t>(features_at));
    return bytes;
}

void write_bytes(const std::filesystem::path& path, const std::vector<uint8_t>& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(
        reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())
    );
    if (!out)
        throw std::runtime_error(
            "map side check: could not write " + oa::platform::path_to_utf8(path)
        );
}

} // namespace

void Runtime::check_map_side() {
    require(plays_mod(), "the run plays no mod folder (--mod-dir)");
    const bool raised = options_.mod_profile != nullptr;
    if (raised) {
        require(
            options_.mod_profile->limits.map_side.cells == limits::highest_map_side,
            "the profile's map side is not 2040"
        );
        require(
            played_map_side() == limits::highest_map_side,
            "select_map would not play the profile's side"
        );
    } else {
        require(
            played_map_side() == limits::base_map_side, "a run with no profile plays past 1280"
        );
    }

    const std::filesystem::path maps = played_mod_folder() / "maps";
    std::error_code failure;
    std::filesystem::create_directories(maps, failure);
    require(!failure, "the mod folder's maps directory was not created");
    {
        std::ofstream ota(maps / "wide.ota", std::ios::binary);
        ota << kOta;
        require(static_cast<bool>(ota), "could not write maps/wide.ota");
    }
    write_bytes(maps / "wide.tnt", wide_map(raised));
    assets_.mark_loose_shadows();

    if (raised) {
        require(select_map(kStem) == 1, "select_map refused a map the profile allows");
        require(!map_refusal(kStem), "a kept map still has a refusal");
        std::cout << "map side check: select_map kept " << kStem << " at "
                  << limits::highest_map_side << "\n";
        return;
    }
    require(select_map(kStem) == 0, "select_map kept a map past 1280 with no profile");
    const std::optional<std::string> refusal = map_refusal(kStem);
    require(
        refusal && *refusal == limits::oversized_map_sentence,
        "map_refusal did not give the larger-than sentence"
    );
    std::cout << "map side check: select_map returned 0; \"" << *refusal << "\"\n";
}

} // namespace oa::app
