// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "map_features.hpp"
#include "match_shroud.hpp"

#include "oa/formats/tnt.hpp"
#include "oa/kingdoms/core/game/terrain.h"
#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/sim/features/placement.hpp"
#include "oa/kingdoms/sim/scenario/mission_state.hpp"
#include "oa/kingdoms/sim/visibility/sight.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace oa::data::limits {
struct MapSide;
}

namespace oa::kingdoms::app {

#pragma pack(push, 1)

/// Sight reads these bytes at twice the plot spacing.
struct HeightPair {
    uint8_t high_height{};
    uint8_t low_height{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(HeightPair, 2);
OA_ASSERT_OFFSET(HeightPair, high_height, 0);
OA_ASSERT_OFFSET(HeightPair, low_height, 1);

/// Distinct phase and speed samples cycled by the water surface.
inline constexpr std::size_t terrain_wave_count = 171;

/// Storage kept until the match ends. A reference to a whole array is its first slot.
/// A link into the unit grid counts bytes. The outside cell follows its padding.
struct MatchTerrain {
    std::vector<sim::map::MapPlot>& plots;
    std::vector<uint16_t>& sight_words;
    KingdomsTerrainTileSet tile_set{};
    std::vector<KingdomsTerrainTexel> texels{};
    sim::map::GridCell outside{};
    std::vector<sim::map::GridCell> buckets{};
    std::vector<HeightPair> heights{};
    std::vector<oa_ref32> sort_units{};
    std::vector<oa_ref32> sort_indices{};
    std::vector<uint16_t> sort_counts{};
    MatchShroud shroud{};
    std::array<float, terrain_wave_count> wave_rates{};
    std::array<float, terrain_wave_count> wave_phases{};
};

/// The picture store owns the plane and supplies its slot.
struct TerrainPicture {
    oa_ref32 slot{};
    present::core::Picture* picture{};
};

/// Calls made while reading a match terrain. A missing call stops at its first use.
struct TerrainLoadHooks {
    void* context{};
    /// File bytes remain available until release.
    std::span<const uint8_t> (*read)(void*, const char* path){};
    void (*release)(void*, std::span<const uint8_t>){};
    oa_ref32 (*palette)(void*, const char* kingdom){};
    oa_ref32 (*grey)(void*, const char* kingdom){};
    /// Load the sections and translate the graphic cells into section numbers and coordinates.
    void (*sections)(
        void*,
        const KingdomsTerrainLoad&,
        std::span<const KingdomsGraphicCell>,
        std::span<const formats::tnt::TileAttr>,
        KingdomsTerrainTileSet&,
        std::span<KingdomsTerrainTexel>
    ){};
    TerrainPicture (*allocate_picture)(void*, const char* name, uint32_t width, uint32_t height){};
    present::core::PictureAccess pictures{};
    FeatureColours feature_colours{};
    sim::visibility::ShroudDevice shroud_device{};
    /// A partial start can report unavailable section loading and release the file.
    std::string_view* missing_service{};
    /// Takes the parsed map before it is released, so the picture can sample
    /// the sea. Null releases the map as before. Last, so a list of the
    /// earlier calls still names each one.
    void (*keep_sea)(void* context, formats::tnt::Map* map){};
};

/// Sizes the visible spans and the unit sort rows for a playfield.
/// @param[in,out] game match whose visible spans are set
/// @param[in,out] output rows, which are cleared
/// @param width map pixels the playfield shows across
/// @param height map pixels the playfield shows down
void set_sort_storage(KingdomsGame& game, MatchTerrain& output, int32_t width, int32_t height);

/// Draws one phase and one rate for each water wave.
void initialize_terrain_waves(MatchTerrain& output, uint32_t& random_state);

/// Reads the mission's terrain and prepares the match for unit placement.
/// @param mission selected mission, including climate, map path and feature count
/// @param rows mission feature placements in file order
/// @param[in,out] features match definition files, animation storage and feature services
/// @param[out] pending sight queue to empty
/// @param[in,out] random_state random stream for feature facings and water waves
/// @param[in,out] output storage retained for the match
/// @param hooks file, palette, texture, picture and feature owners
/// @param map_side the played profile's side, or null for the side the original game ships
/// @return false for an absent file, unusable map, invalid view or inconsistent input
/// @quirk A resumed script skips map and mission features, but still places special cells.
[[nodiscard]] bool load_match_terrain(
    const sim::scenario::mission_state::Mission& mission,
    std::span<const sim::features::MissionFeature> rows,
    MapFeatures& features,
    sim::visibility::SightQueue& pending,
    uint32_t& random_state,
    MatchTerrain& output,
    const TerrainLoadHooks& hooks,
    const oa::data::limits::MapSide* map_side = nullptr
);

} // namespace oa::kingdoms::app
