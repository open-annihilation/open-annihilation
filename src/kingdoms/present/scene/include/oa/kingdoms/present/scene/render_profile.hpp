// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' render profile (oa/present/scene/render_profile.hpp): a palette
// for each kind of picture, and one for each side's units.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>

namespace oa::kingdoms::present::scene {

/// The colour set of the map's own models. The sets before it are the sides'.
inline constexpr uint8_t feature_colour_set = OA_KINGDOMS_SIDE_SLOT_COUNT;

/// Returns the colour set of the glow over what a side builds.
///
/// @param side the side's place, below OA_KINGDOMS_SIDE_SLOT_COUNT
/// @return the set, after the map's own
[[nodiscard]] constexpr uint8_t build_colour_set(uint8_t side) noexcept {
    return static_cast<uint8_t>(feature_colour_set + 1 + side);
}

/// Direction of the incoming light and the two contributions to a shade row.
struct ModelLight {
    base::geometry::Vec3f direction{-0.464991f, 0.813733f, -0.348743f};
    int32_t ambient{5};
    int32_t diffuse{19};
};

/// Gives a light in the shared profile's shape: a face's own normal over an
/// ambient row.
///
/// @param light the game's model light
/// @return the policy
[[nodiscard]] oa::present::ModelPolicy model_policy(const ModelLight& light) noexcept;

/// The game's profile and the palettes it gives out.
struct KingdomsRenderProfile {
    /// The rules every backend reads.
    oa::present::GameRenderProfile rules{};
    /// The palettes of one kind of picture each. The match sets them and keeps
    /// them; `side` is not read, for a unit's palette is in `units`.
    palette::Sources sources{};
    /// The palettes of the sides' units, of the map's models and of what each
    /// side builds, by colour set. A palette may be loaded after its place
    /// here is set.
    std::array<const palette::Set*, feature_colour_set + 1 + OA_KINGDOMS_SIDE_SLOT_COUNT> units{};
    /// The game's minimap source. The match fills it and points `rules.minimap`
    /// to it once it has a radar.
    oa::present::scene::MinimapSource minimap_source{};
    /// The match's map. The match fills it, binds `terrain_source` to it and
    /// points `rules.terrain` to that once the map is loaded.
    TerrainBinding terrain{};
    oa::present::scene::TerrainSource terrain_source{};

    /// Fills the rules. The palettes stay empty until the match sets them.
    /// There is no terrain and no minimap until the match has them.
    KingdomsRenderProfile() noexcept;
    KingdomsRenderProfile(const KingdomsRenderProfile&) = delete;
    KingdomsRenderProfile& operator=(const KingdomsRenderProfile&) = delete;
    ~KingdomsRenderProfile() = default;

    /// Gives the colours of one kind of picture, as `rules.colours` does.
    ///
    /// @param use the kind of picture
    /// @param colour_set the set of a unit's colours; not read for another use
    /// @return the colours; empty where the match has no such palette
    [[nodiscard]] oa::present::ColourTables
    colours(oa::present::PictureUse use, uint8_t colour_set);

  private:

    static constexpr std::size_t palette_bytes = formats::palette_sets::palette_bytes;
    /// Each palette as the player sees it, by the address it was loaded at.
    std::map<const uint8_t*, std::array<uint8_t, palette_bytes>> shown_{};
};

} // namespace oa::kingdoms::present::scene
