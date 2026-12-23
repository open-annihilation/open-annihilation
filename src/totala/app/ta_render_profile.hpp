// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Total Annihilation's render profile (oa/present/scene/render_profile.hpp):
// one palette and one set of tables for every picture.
#pragma once

#include "oa/formats/hpi.hpp"
#include "oa/present/gpu_world/terrain_atlas.hpp"
#include "oa/present/materials/lighting.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace oa::app {

/// Builds the gray table of a palette: for each index, the entry nearest the
/// grey of its colour's mean channel.
///
/// @param palette the palette, 4 bytes a colour
/// @return the 256 indices
[[nodiscard]] std::array<uint8_t, 256> gray_table(const oa::PaletteBytes& palette) noexcept;

/// The tables the game's pictures are drawn with. The spans are the owner's
/// to keep valid; set_palette sets the first.
struct TaRenderTables {
    std::span<const uint8_t> palette{}; ///< the match's palette, 4 bytes a colour
    std::span<const uint8_t> shade{};   ///< the models' shade table; empty before any is drawn
    std::span<const uint8_t> light{};   ///< the session's light table; empty where none is loaded
    std::array<uint8_t, 256> gray{};    ///< the gray table of `gray_palette`
    std::optional<oa::PaletteBytes> gray_palette{}; ///< none before a palette is set
    /// The indices each team's colour is drawn in, darkest first
    /// (oa::present::model::team_ramps); empty before a match's textures are
    /// loaded.
    std::array<std::vector<uint8_t>, 10> team_ramps{};

    /// Draws with a palette, and with its gray table, which is built again
    /// only where the palette's bytes differ from the last one's.
    ///
    /// @param bytes the palette, 4 bytes a colour, kept by the caller
    void set_palette(const oa::PaletteBytes& bytes);
};

/// Returns how the game lights its models until the player's `light` command
/// changes it.
///
/// @return the light and its scale
[[nodiscard]] oa::present::ModelPolicy default_model_policy() noexcept;

/// The game's profile and the tables it gives out.
struct TaRenderProfile {
    TaRenderTables tables{};
    oa::present::GameRenderProfile profile{};
    /// The game's minimap source, which profile.minimap points to. Its owner
    /// fills it (Runtime::bind_minimap).
    oa::present::scene::MinimapSource minimap_source{};
    /// The match's tile map and light, which terrain_source reads.
    /// bind_match_terrain fills it.
    oa::present::gpu_world::TileSourceBinding terrain_binding{};
    /// The copy of the map light terrain_source points at while the light is
    /// on. Unused while it is off.
    oa::present::materials::MapLight terrain_light{};
    /// The game's terrain source, which profile.terrain points to.
    oa::present::scene::TerrainSource terrain_source{};

    /// Fills the profile with the game's rules. The tables stay empty until
    /// their owner sets them, and so does FogLook::unexplored, which the
    /// match's fog art sets from the game's interface colours. profile.terrain
    /// points at terrain_source; bind_match_terrain fills that source.
    TaRenderProfile() noexcept;
    TaRenderProfile(const TaRenderProfile&) = delete;
    TaRenderProfile& operator=(const TaRenderProfile&) = delete;
    ~TaRenderProfile() = default;
};

/// Copies the palette of a picture's colours.
///
/// @param colours the colours, as GameRenderProfile::colours gives them
/// @return the palette, 4 bytes a colour; all zero where they hold none
[[nodiscard]] oa::PaletteBytes palette_bytes(const oa::present::ColourTables& colours) noexcept;

/// Binds the match's tile map as the profile's terrain source.
///
/// Copies `light` into the profile and points the source at that copy when
/// the light is on. A null light, or one that is off, leaves the source with
/// no sun. A null map has no cells. The profile's terrain pointer stays the
/// one the constructor set.
///
/// @param profile the game's profile
/// @param map the match's map; null when it has none
/// @param revision the map's number (oa::present::scene::new_terrain_revision)
/// @param light the sun the match is drawing with; null when none is bound
void bind_match_terrain(
    TaRenderProfile& profile,
    const oa::formats::tnt::Map* map,
    uint64_t revision,
    const oa::present::materials::MapLight* light
) noexcept;

} // namespace oa::app
