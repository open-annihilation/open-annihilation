// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The Library's map overview, shared with the picture browser.
#include "runtime_map_picture.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/ota.hpp"
#include "oa/kingdoms/ui/screens_skirmish.hpp"
#include "oa/kingdoms/ui/screens_skirmish/preview.hpp"

#include <algorithm>
#include <optional>
#include <string_view>

namespace oa::kingdoms::app {
namespace {

namespace fs = std::filesystem;
using oa::kingdoms::ui::screens_skirmish::Preview;

/// The map's description file, from maps/, its package, or a download.
std::optional<oa::AssetData>
description_file(const oa::AssetStore& store, const std::string& name, const fs::path& downloads) {
    auto header = store.read_if_present("maps/" + name + ".ota");
    std::optional<oa::AssetData> terrain;
    if (!header && !oa::kingdoms::ui::screens_skirmish::read_map_package(
                        store, "kmap/" + name, header, terrain
                   )
                        .empty())
        return std::nullopt;
    std::string base;
    if (!header && !oa::kingdoms::ui::screens_skirmish::read_map_package_file(
                        store, name, downloads, base, header, terrain
                   )
                        .empty())
        return std::nullopt;
    return header;
}

/// Returns a map's overview in its kingdom's colours, without its border.
///
/// @param map the overview the battle rooms show
/// @return the picture; empty when the map has none
oa::ui::library::MapPicture picture_of(const Preview& map) {
    oa::ui::library::MapPicture picture;
    const auto& image = map.image;
    if (image.width == 0 || map.columns <= 0 || map.rows <= 0 ||
        image.palette_indices.size() < std::size_t{image.width} * image.height)
        return picture;
    // The overview's longer side is the map's.
    const auto longest = static_cast<uint32_t>(std::max(map.columns, map.rows));
    const auto fit = [longest](uint32_t size, int32_t extent) {
        return std::max(1U, size * static_cast<uint32_t>(extent) / longest);
    };
    picture.width = fit(image.width, map.columns);
    picture.height = fit(image.height, map.rows);
    picture.rgba.reserve(std::size_t{picture.width} * picture.height * 4);
    for (uint32_t y = 0; y < picture.height; ++y) {
        for (uint32_t x = 0; x < picture.width; ++x) {
            const auto colour =
                std::size_t{3} * image.palette_indices[std::size_t{y} * image.width + x];
            picture.rgba.insert(
                picture.rgba.end(),
                {map.colours[colour], map.colours[colour + 1], map.colours[colour + 2], 0xff}
            );
        }
    }
    return picture;
}

/// Starting places: Kingdoms marks them on the map, and a schema names its own.
int32_t start_count(const oa::formats::ota::MapMetadata& map) {
    int32_t starts = 0;
    if (map.kingdoms_map) {
        constexpr std::string_view prefix = "startpos";
        for (const auto& marker : map.kingdoms_map->specials) {
            const std::string_view kind = marker.special_what;
            if (kind.size() > prefix.size() &&
                oa::base::text::iequals(kind.substr(0, prefix.size()), prefix))
                ++starts;
        }
    }
    if (starts == 0) {
        for (const auto& schema : map.schemas)
            starts = std::max(starts, static_cast<int32_t>(schema.start_positions.size()));
    }
    return starts;
}

} // namespace

oa::ui::library::MapPicture read_map_picture(
    const oa::AssetStore& store,
    const std::string& name,
    const oa::data::limits::MapSide* side,
    const fs::path& downloads
) {
    Preview map;
    map.read(store, name, side, downloads);
    return picture_of(map);
}

MapFileFacts
map_file_facts(const oa::AssetStore& store, const std::string& name, const fs::path& downloads) {
    MapFileFacts facts;
    const auto header = description_file(store, name, downloads);
    if (!header)
        return facts;
    const auto& data = header->bytes;
    const auto parsed =
        oa::formats::ota::parse({reinterpret_cast<const char*>(data.data()), data.size()});
    if (!parsed.ok())
        return facts;
    const auto& metadata = *parsed.metadata;
    facts.size = metadata.map_size.empty() ? metadata.mission_description : metadata.map_size;
    facts.numplayers = metadata.permitted_player_counts;
    facts.starts = start_count(metadata);
    return facts;
}

} // namespace oa::kingdoms::app
