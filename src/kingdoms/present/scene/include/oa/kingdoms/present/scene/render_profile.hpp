// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms' render profile (oa/present/scene/render_profile.hpp): a palette
// for each kind of picture, and one for each side's units.
#pragma once

#include "oa/base/geometry.hpp"
#include "oa/formats/gaf.hpp"
#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/present/palette.hpp"
#include "oa/kingdoms/present/scene/terrain_source.hpp"
#include "oa/present/colour_vision/colour_vision.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <span>
#include <vector>

namespace oa::present::model_pipeline {
struct TextureIndex;
} // namespace oa::present::model_pipeline

namespace oa::kingdoms::present::scene {

/// The team colours a seat can wear: as many as a team texture has frames.
inline constexpr std::size_t team_colour_count = 10;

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

/// Returns the palette indices each team colour is drawn in, darkest first:
/// what GameRenderProfile::team_ramp gives for the game.
///
/// They are the colour-vision maps of the shades of the game's own team
/// textures (colour_vision::team_shades), ordered as every game's are
/// (model_binding::ordered_team_ramp). Off leaves the file shades. A team
/// texture is taken only where no index but the policy's two keys shows in
/// three or more of its ten frames:
/// the others mix metal and stone into the team's colour. A team no taken
/// texture gives a shade has an empty ramp.
///
/// @param textures the match's model textures
/// @param palette the colours a unit's pictures are seen in, 1024 bytes
/// @param policy the game's model rules, for the two keys
/// @return the ramps, by team colour
[[nodiscard]] std::array<std::vector<uint8_t>, team_colour_count> team_ramps(
    const oa::present::model_pipeline::TextureIndex& textures,
    std::span<const uint8_t> palette,
    const oa::present::ModelPolicy& policy
);

/// Recolours the frames of the team textures, or restores them.
///
/// A team texture has ten frames and its name holds logo. A pixel is a team's
/// colour only where those frames differ, and that pixel takes the frame's
/// entry in the team maps of `palette`. Where every frame agrees the pixel
/// stays, even when its index is a shade the ramps use. The transparency
/// index and the policy's two keys stay. With `paint` false the frames are
/// put back and the originals are forgotten.
///
/// @param archives the match's texture archives, changed in place
/// @param palette the palette the maps are built from, four bytes a colour
/// @param policy the game's model rules, for the two keys
/// @param paint true to apply the active mode, false to restore
void paint_team_frames(
    std::span<oa::formats::gaf::Archive> archives,
    std::span<const uint8_t> palette,
    const oa::present::ModelPolicy& policy,
    bool paint
);

/// The team sequences `team_ramps` reads, as original indices.
///
/// A sequence is taken only where it is marked a team texture and has one
/// frame per team colour, and no index but the policy's two keys shows in
/// three or more of those frames.
///
/// @param textures the match's model textures
/// @param policy the game's model rules, for the two keys
/// @return the sequences, in the order they were taken
[[nodiscard]] std::vector<oa::present::colour_vision::RawSequence> team_colour_sequences(
    const oa::present::model_pipeline::TextureIndex& textures,
    const oa::present::ModelPolicy& policy
);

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
    /// The match's model textures, which give each team colour its ramp
    /// (`rules.team_ramp`). The match points this at them once they are
    /// indexed; until then no team has a ramp.
    const oa::present::model_pipeline::TextureIndex* textures{};

    /// Fills the rules. The palettes stay empty until the match sets them.
    /// There is no terrain and no minimap until the match has them.
    KingdomsRenderProfile() noexcept;
    KingdomsRenderProfile(const KingdomsRenderProfile&) = delete;
    KingdomsRenderProfile& operator=(const KingdomsRenderProfile&) = delete;
    ~KingdomsRenderProfile() = default;

    /// Gives the colours of one kind of picture, as `rules.colours` does.
    ///
    /// The colours are the file's. A colour-vision mode recolours the team
    /// textures' frames (`paint_team_frames`) and the indices of `team_ramp`,
    /// not this palette.
    ///
    /// @param use the kind of picture
    /// @param colour_set the set of a unit's colours; not read for another use
    /// @return the colours; empty where the match has no such palette
    [[nodiscard]] oa::present::ColourTables
    colours(oa::present::PictureUse use, uint8_t colour_set);

    /// Gives the indices a team colour is drawn in, as `rules.team_ramp`
    /// does: team_ramps() of `textures` in the palette of a unit's colour
    /// set, worked out once for each set and again when the colour-vision
    /// mode changes.
    ///
    /// @param colour_set the set of a unit's colours
    /// @param team the team colour
    /// @return the indices, darkest first; empty for a team without any, and
    ///     before the match has its textures
    [[nodiscard]] std::span<const uint8_t> team_ramp(uint8_t colour_set, uint8_t team);

  private:

    static constexpr std::size_t palette_bytes = formats::palette_sets::palette_bytes;

    /// One loaded palette, as the file gives it.
    struct HeldPalette {
        std::array<uint8_t, palette_bytes> file{};
    };

    /// Each loaded palette, by the address it was loaded at.
    std::map<const uint8_t*, HeldPalette> shown_{};
    /// The ten ramps of each colour set asked for.
    std::map<uint8_t, std::array<std::vector<uint8_t>, team_colour_count>> ramps_{};
    /// `colour_vision::mode_stamp` the ramps were built with. 0 asks for them again.
    uint64_t ramp_stamp_{};
};

} // namespace oa::kingdoms::present::scene
