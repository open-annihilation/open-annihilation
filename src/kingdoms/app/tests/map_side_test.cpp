// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Kingdoms map header of 1,281 attribute cells is past the side the
// original game ships. The match terrain loader refuses it at that side and
// does not refuse it once the side is raised. The header has no body, so a
// raised side still stops the load, without the size sentence.
#include "match_terrain.hpp"
#include "terrain.hpp"

#include "oa/data/limits.hpp"
#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace {

using namespace oa::kingdoms;
namespace limits = oa::data::limits;

std::array<uint8_t, 52> header_of(uint32_t side) {
    std::array<uint8_t, 52> bytes{};
    const auto put = [&](std::size_t word, uint32_t value) {
        const std::size_t at = word * 4;
        bytes[at] = static_cast<uint8_t>(value);
        bytes[at + 1] = static_cast<uint8_t>(value >> 8U);
        bytes[at + 2] = static_cast<uint8_t>(value >> 16U);
        bytes[at + 3] = static_cast<uint8_t>(value >> 24U);
    };
    put(0, static_cast<uint32_t>(oa::formats::tnt::Version::kingdoms));
    put(1, side);
    put(2, side);
    return bytes;
}

struct HeldFile {
    std::array<uint8_t, 52> bytes{};

    static HeldFile& from(void* pointer) { return *static_cast<HeldFile*>(pointer); }

    static std::span<const uint8_t> read(void* pointer, const char*) { return from(pointer).bytes; }

    static void release(void*, std::span<const uint8_t>) {}
};

/// Loads one header and reports the size sentence when the loader sets it.
///
/// @param side the played side, or null for the side the original game ships
/// @param[out] sentence the loader's size sentence, empty when it set none
/// @return what load_match_terrain returned
bool load_header(const limits::MapSide* side, std::string_view& sentence) {
    HeldFile held;
    held.bytes = header_of(limits::base_map_side + 1);
    KingdomsGame game{};
    sim::scenario::mission_state::Mission mission{};
    mission.strings[1][0] = 'm';
    std::vector<sim::map::MapPlot> plots;
    std::vector<uint16_t> sight;
    app::MatchTerrain output{plots, sight};
    sim::visibility::SightQueue queue{};
    sim::features::FeatureTable table{game};
    sim::features::FeatureObjects objects{game};
    data::defs_features::FeatureFiles files{};
    data::defs_features::FeatureTable scenery{};
    app::MapFeatures features{files, scenery, {}, table, objects};
    sentence = {};
    app::TerrainLoadHooks hooks{};
    hooks.context = &held;
    hooks.read = HeldFile::read;
    hooks.release = HeldFile::release;
    hooks.missing_service = &sentence;
    uint32_t random_state = 0;
    return app::load_match_terrain(mission, {}, features, queue, random_state, output, hooks, side);
}

void header_of_1281_follows_the_played_side() {
    std::string_view sentence;
    OA_CHECK(!load_header(nullptr, sentence));
    OA_CHECK(sentence == limits::oversized_map_sentence);
    limits::MapSide raised;
    raised.cells = limits::highest_map_side;
    sentence = limits::oversized_map_sentence;
    OA_CHECK(!load_header(&raised, sentence));
    OA_CHECK(sentence.empty());
}

/// A 1,020-tile map, 2,040 attribute cells, still draws one 40 by 30 view.
/// The view stays on the map: the centre cell opens at tile 490, and a cell
/// on the far edge opens at tile 980.
void the_largest_map_keeps_one_view() {
    constexpr int32_t tiles = 1020;
    OA_CHECK(app::terrain_view_span(tiles, app::terrain_view_columns) == app::terrain_view_columns);
    OA_CHECK(app::terrain_view_span(tiles, app::terrain_view_rows) == app::terrain_view_rows);
    OA_CHECK(app::terrain_view_origin(0, tiles, app::terrain_view_columns) == 0);
    // The middle attribute cell is tile 510. Half of a 40-tile view is 20.
    OA_CHECK(app::terrain_view_origin(1020, tiles, app::terrain_view_columns) == 490);
    // Tile 1,019 less half the view is 999, and the map ends the view at 980.
    OA_CHECK(app::terrain_view_origin(2039, tiles, app::terrain_view_columns) == 980);
}

} // namespace

int main() {
    header_of_1281_follows_the_played_side();
    the_largest_map_keeps_one_view();
    return oa::test::check_exit_status();
}
