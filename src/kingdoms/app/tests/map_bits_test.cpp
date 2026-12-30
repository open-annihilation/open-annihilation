// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Checks the map coordinate bit counts that match terrain loading computes for
// 16-pixel attribute-cell dimensions (240, 256, 128, odd 257 by 3, and 480 on
// each axis for a 240-tile map).

#include "match_terrain.hpp"

#include "oa/kingdoms/data/defs_features.hpp"
#include "oa/kingdoms/netgame/records/map_tiles.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace {

using namespace oa::kingdoms;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/app/tests/cases/map_bits_test.txt"};

enum MapSizeBitsBuffer : int8_t { map_size_bits_game, map_size_bits_mission, map_size_bits_tnt, map_size_bits_tiles, map_size_bits_cells, map_size_bits_data, map_size_bits_atlas, map_size_bits_plots, map_size_bits_mapped };

struct MapSizeBitsCase {
    const char* name{};
    oa::test::Ref game_scenario{};
    uint32_t game_resume{};
    uint8_t mission_path{};
    uint8_t mission_kingdom{};
    int32_t mission_minimum{};
    int32_t mission_maximum{};
    /// Bit pattern.
    uint32_t mission_tide{};
    uint32_t tnt_header[13]{};
    oa::test::Ref world{};
    uint32_t sites{};
    uint32_t end{};
    bool sites_written{};
    uint32_t sites_after{};
    bool end_written{};
    uint32_t end_after{};
    /// Index into map_size_bits_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into map_size_bits_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum MapSizeBitsCalled : uint8_t { map_size_bits_calls_read, map_size_bits_calls_allocate, map_size_bits_calls_reserve, map_size_bits_calls_palette, map_size_bits_calls_colour, map_size_bits_calls_terrain, map_size_bits_calls_definitions, map_size_bits_calls_release, map_size_bits_calls_extrema, map_size_bits_calls_grids, map_size_bits_calls_edges, map_size_bits_calls_clear_sights, map_size_bits_calls_sort_storage, map_size_bits_calls_shroud, map_size_bits_calls_waves, map_size_bits_calls_drop };

inline const auto& map_size_bits_cases = reference_file.cases<MapSizeBitsCase, 6>("map_size_bits");
inline const auto& map_size_bits_changes = reference_file.changes<172>("map_size_bits");
inline const auto& map_size_bits_calls = reference_file.calls<MapSizeBitsCalled, 2, 126>("map_size_bits");

// clang-format on

constexpr std::size_t kTntBytes = 4608;
constexpr oa_ref32 kPaletteSlot = 42;
constexpr oa_ref32 kGreySlot = 43;

struct CaseHost {
    std::array<uint8_t, kTntBytes> tnt{};
    std::vector<MapSizeBitsCalled> observed{};
    std::size_t tile_count{};
    std::size_t cell_count{};

    static CaseHost& from(void* context) { return *static_cast<CaseHost*>(context); }

    static std::span<const uint8_t> read(void* context, const char*) {
        auto& host = from(context);
        host.observed.push_back(map_size_bits_calls_read);
        return host.tnt;
    }

    static void release(void* context, std::span<const uint8_t>) {
        from(context).observed.push_back(map_size_bits_calls_release);
    }

    static oa_ref32 palette(void* context, const char*) {
        from(context).observed.push_back(map_size_bits_calls_palette);
        return kPaletteSlot;
    }

    static oa_ref32 grey(void* context, const char*) {
        from(context).observed.push_back(map_size_bits_calls_colour);
        return kGreySlot;
    }

    static void sections(
        void* context,
        const KingdomsTerrainLoad&,
        std::span<const KingdomsGraphicCell> tiles,
        std::span<const oa::formats::tnt::TileAttr> cells,
        KingdomsTerrainTileSet&,
        std::span<KingdomsTerrainTexel>
    ) {
        auto& host = from(context);
        host.observed.push_back(map_size_bits_calls_terrain);
        host.tile_count = tiles.size();
        host.cell_count = cells.size();
    }

    static oa_ref32 feature_slot(void*, const char*) { return 1; }

    static void* manager(void* context) { return context; }

    static void* lock(void*, void* handle) { return handle; }

    static void unlock(void*, void*) {}

    static int query(void*, void*, int32_t) { return 0; }

    static uint8_t side_index(void*, oa_ref32) { return 0; }
};

void write_tnt_header(const uint32_t (&words)[13], std::array<uint8_t, kTntBytes>& out) {
    out.fill(0);
    for (std::size_t i = 0; i < 13; ++i) {
        const uint32_t value = words[i];
        out[i * 4] = static_cast<uint8_t>(value);
        out[i * 4 + 1] = static_cast<uint8_t>(value >> 8u);
        out[i * 4 + 2] = static_cast<uint8_t>(value >> 16u);
        out[i * 4 + 3] = static_cast<uint8_t>(value >> 24u);
    }
}

KingdomsGame expected_game(const MapSizeBitsCase& item) {
    KingdomsGame expected{};
    expected.mission_script = item.game_resume;
    auto* bytes = reinterpret_cast<uint8_t*>(&expected);
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const auto& change = map_size_bits_changes[item.first_change + i];
        if (change.buffer == map_size_bits_game && change.offset < sizeof expected)
            bytes[change.offset] = change.value;
    }
    return expected;
}

void check_case(const MapSizeBitsCase& item) {
    CaseHost host{};
    write_tnt_header(item.tnt_header, host.tnt);

    KingdomsGame game{};
    game.mission_script = item.game_resume;
    sim::scenario::mission_state::Mission mission{};
    mission.strings[1][0] = static_cast<char>(item.mission_path);
    mission.kingdom[0] = static_cast<char>(item.mission_kingdom);
    mission.min_wind = item.mission_minimum;
    mission.max_wind = item.mission_maximum;
    mission.tidal_strength = std::bit_cast<float>(item.mission_tide);

    std::vector<sim::map::MapPlot> plots;
    std::vector<uint16_t> sight;
    app::MatchTerrain output{plots, sight};
    sim::visibility::SightQueue pending{};
    sim::features::FeatureTable table{game};
    sim::features::FeatureObjects objects{game};
    data::defs_features::FeatureFiles files{};
    data::defs_features::FeatureTable scenery{};
    app::MapFeatures features{files, scenery, {}, table, objects};
    uint32_t random_state = 7;

    app::TerrainLoadHooks hooks{};
    hooks.context = &host;
    hooks.read = CaseHost::read;
    hooks.release = CaseHost::release;
    hooks.palette = CaseHost::palette;
    hooks.grey = CaseHost::grey;
    hooks.sections = CaseHost::sections;
    hooks.feature_colours = {
        .context = &host,
        .palette = CaseHost::feature_slot,
        .shade = CaseHost::feature_slot,
        .blue = CaseHost::feature_slot,
        .alpha = CaseHost::feature_slot,
    };
    hooks.shroud_device = {
        .context = &host,
        .manager = CaseHost::manager,
        .lock = CaseHost::lock,
        .unlock = CaseHost::unlock,
        .query = CaseHost::query,
        .side_index = CaseHost::side_index,
    };

    OA_CHECK(app::load_match_terrain(mission, {}, features, pending, random_state, output, hooks));

    const KingdomsGame expected = expected_game(item);
    OA_CHECK(game.map_tiles_x == expected.map_tiles_x);
    OA_CHECK(game.map_tiles_y == expected.map_tiles_y);
    OA_CHECK(game.map_bits_x == expected.map_bits_x);
    OA_CHECK(game.map_bits_y == expected.map_bits_y);
    OA_CHECK(game.map_pixels_x == expected.map_pixels_x);
    OA_CHECK(game.map_pixels_y == expected.map_pixels_y);
    OA_CHECK(game.sea_level == expected.sea_level);
    OA_CHECK(game.min_wind == expected.min_wind);
    OA_CHECK(game.max_wind == expected.max_wind);
    OA_CHECK(game.gravity == expected.gravity);
    OA_CHECK(
        std::bit_cast<uint32_t>(game.tidal_strength) ==
        std::bit_cast<uint32_t>(expected.tidal_strength)
    );
    OA_CHECK(netgame::records::map_coordinate_bits(game.map_tiles_x) == expected.map_bits_x);
    OA_CHECK(netgame::records::map_coordinate_bits(game.map_tiles_y) == expected.map_bits_y);

    std::vector<MapSizeBitsCalled> recorded;
    int allocations = 0;
    for (uint32_t i = 0; i < item.call_count; ++i) {
        const auto& call = map_size_bits_calls[item.first_call + i];
        switch (call.called) {
        case map_size_bits_calls_read:
        case map_size_bits_calls_palette:
        case map_size_bits_calls_colour:
        case map_size_bits_calls_terrain:
        case map_size_bits_calls_release:
            recorded.push_back(call.called);
            break;
        case map_size_bits_calls_allocate:
            if (allocations == 0)
                OA_CHECK(
                    static_cast<int64_t>(host.tile_count * sizeof(KingdomsGraphicCell)) ==
                    call.arguments[0].offset
                );
            else if (allocations == 1)
                OA_CHECK(
                    static_cast<int64_t>(host.cell_count * sizeof(oa::formats::tnt::TileAttr)) ==
                    call.arguments[0].offset
                );
            ++allocations;
            break;
        default:
            break;
        }
    }
    OA_CHECK(allocations == 2);
    OA_CHECK(host.observed == recorded);
}

} // namespace

int main() {
    for (const auto& item : map_size_bits_cases)
        check_case(item);
    return oa::test::check_exit_status();
}
