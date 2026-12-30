// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Installed maps through the terrain source: the shared atlas built from it
// shows the picture the game's Software display draws of the same ground, and
// its heights are the map file's.
#include "oa/base/sha256.hpp"
#include "oa/formats/hpi.hpp"
#include "oa/formats/palette_sets.hpp"
#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/present/output.hpp"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/scene/frame.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/kingdoms/present/terrain.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/test/check.hpp"
#include "oa/test/game_data.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace atlas = oa::present::gpu_world;

constexpr uint32_t view_width = 1280;
constexpr uint32_t view_height = 960;

/// A view of an installed map. The digests are those of the pictures
/// native-kingdoms-terrain-* holds the Software display to.
struct Shown {
    const char* map{};
    const char* kingdom{};
    int32_t left{};
    int32_t top{};
    std::string_view digest{};
};

constexpr Shown views[] = {
    {"castle",
     "aramon",
     416,
     0,
     "e7613ea08ed1549881e135a86446ea9f929bca907c509ee3a006267e874cd8b7"},
    {"iapur narrows",
     "zhon",
     0,
     608,
     "96b43c4af3122cdc6c726c44c5045b637a18b8162b15f17e84d838bf606eafe4"},
};

/// Lends the source the last section asked for, and nothing older.
struct Files {
    const oa::AssetStore& store;
    present::terrain::GroundPalette palette{};
    std::vector<KingdomsTerrainTile> sections{};
    present::terrain::GroundSheet sheet{};
    std::array<uint8_t, present::terrain::section_bytes> plane{};

    static const uint8_t* section(void* context, uint32_t index) {
        auto& self = *static_cast<Files*>(context);
        const bool read = present::terrain::read_section(
            self.store, self.sections[index], self.palette, self.sheet, self.plane
        );
        return read ? self.plane.data() : nullptr;
    }
};

void check_view(const oa::AssetStore& store, const Shown& shown) {
    const auto file = store.read(std::string("maps/") + shown.map + ".tnt");
    const auto parsed = oa::formats::tnt::parse(file.bytes, oa::formats::tnt::Accepted::kingdoms);
    OA_CHECK(parsed.ok() && parsed.map && parsed.map->kingdoms);
    if (!parsed.ok() || !parsed.map || !parsed.map->kingdoms)
        return;
    const auto& map = *parsed.map->kingdoms;
    const auto colours = store.read(std::string("palettes/") + shown.kingdom + ".pcx");
    const auto ground = present::terrain::ground_palette(colours.bytes);
    OA_CHECK(ground.has_value());
    if (!ground)
        return;

    const auto cells = present::terrain::graphic_cells(map);
    std::vector<KingdomsTerrainTexel> squares(cells.size());
    Files files{store, *ground};
    files.sections = present::terrain::place_sections(cells, squares);

    present::scene::KingdomsRenderProfile profile;
    auto& binding = profile.terrain;
    binding.squares = squares;
    binding.columns = static_cast<int32_t>(parsed.map->tile_width);
    binding.rows = static_cast<int32_t>(parsed.map->tile_height);
    binding.sections = static_cast<uint32_t>(files.sections.size());
    binding.context = &files;
    binding.section = Files::section;
    binding.heights = map.heights.data();
    present::scene::bind_terrain_source(profile.terrain_source, binding);
    const auto& source = profile.terrain_source;
    OA_CHECK(!source.light);

    // Each square names the picture, and the place in it, that the map does.
    for (std::size_t i = 0; i < cells.size(); ++i) {
        const auto columns = static_cast<std::size_t>(source.cells_x);
        const auto cell = source.cell(
            source.context, static_cast<int32_t>(i % columns), static_cast<int32_t>(i / columns)
        );
        const bool known = cell.picture < files.sections.size();
        OA_CHECK(known);
        if (!known)
            break;
        const auto& section = files.sections[cell.picture];
        OA_CHECK(section.texture_name == map.texture_names[i]);
        OA_CHECK(section.section_column * 256 + cell.u == map.texture_columns[i] * 32);
        OA_CHECK(section.section_row * 256 + cell.v == map.texture_rows[i] * 32);
    }
    for (uint32_t z = 0; z < map.height; ++z)
        for (uint32_t x = 0; x < map.width; ++x)
            OA_CHECK(
                source.height(
                    source.context,
                    static_cast<int32_t>(x * 16 + x % 16),
                    static_cast<int32_t>(z * 16 + z % 16)
                ) == map.heights[static_cast<std::size_t>(z) * map.width + x]
            );
    const auto far_corner = map.heights.back();
    OA_CHECK(source.height(source.context, 1 << 20, 1 << 20) == far_corner);

    // The atlas of the ground up to the view, in the colours the profile shows.
    const auto kingdom = oa::formats::palette_sets::palette_from_picture(colours.bytes);
    OA_CHECK(kingdom.ok());
    if (!kingdom.ok())
        return;
    present::palette::Ramp ramp;
    present::palette::Set set;
    const oa::formats::palette_sets::TableSet no_tables{};
    present::palette::bind(*kingdom.value, no_tables, ramp, set);
    profile.sources.kingdom = &set;
    const auto rules = profile.colours(oa::present::PictureUse::terrain, 0);
    oa::PaletteBytes palette{};
    std::ranges::copy(rules.palette, palette.begin());
    atlas::TerrainAtlas built;
    const auto error = atlas::build_terrain_atlas(
        source,
        (static_cast<uint32_t>(shown.left) + view_width) / 32,
        (static_cast<uint32_t>(shown.top) + view_height) / 32,
        palette,
        nullptr,
        atlas::page_edge_limit,
        built
    );
    OA_CHECK(error == atlas::TerrainAtlasError::none);
    std::vector<uint8_t> rgba(std::size_t{view_width} * view_height * 4);
    OA_CHECK(
        atlas::read_terrain_view(
            built,
            0,
            shown.left,
            shown.top,
            view_width,
            view_height,
            rgba.data(),
            std::size_t{view_width} * 4
        ) == atlas::TerrainAtlasError::none
    );
    constexpr std::string_view header = "P6\n1280 960\n255\n";
    std::vector<uint8_t> picture(header.begin(), header.end());
    // A saved picture widens green as the other channels, the display by one bit
    // more. Both start from the same sample.
    for (std::size_t i = 0; i < rgba.size(); i += 4) {
        const auto sample = present::scene::pack_colour({rgba[i], rgba[i + 1], rgba[i + 2]}, false);
        const auto saved = present::output::display_colour(sample);
        for (const int shift : {16, 8, 0})
            picture.push_back(static_cast<uint8_t>(saved >> shift));
    }
    const auto digest = oa::base::sha256::to_hex(oa::base::sha256::digest_of(picture));
    const std::string_view text(digest.data(), digest.size());
    if (text != shown.digest)
        std::cerr << shown.map << ": " << text << '\n';
    OA_CHECK(text == shown.digest);

    // A sun reaches the source only while it is on.
    binding.light.enabled = true;
    binding.light.sun_x = 200;
    present::scene::bind_terrain_source(profile.terrain_source, binding);
    OA_CHECK(source.light && source.light->sun_x == 200);
}

} // namespace

int main() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("terrain source maps"));
    store.discover(oa::kingdoms_discovery_plan());
    for (const auto& shown : views)
        check_view(store, shown);
    return oa::test::check_exit_status();
}
