// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules by which one game's pictures differ from another's. A game fills
// one GameRenderProfile; the shared backends read it in place of a test for
// the game. What every game draws the same way, and what differs from draw
// to draw, is not here.
#pragma once

#include "oa/present/scene/minimap_source.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace oa::present {

/// Which picture a set of colours is asked for. A game whose pictures share
/// one set gives the same tables for several uses, or for all.
enum class PictureUse : uint8_t {
    terrain, ///< the map's ground and its minimap
    unit,    ///< a model, in the colour set its draw names
    feature, ///< a map sprite
    effect,  ///< an explosion, a particle or a shadow sprite, which share one set
    logo,    ///< a player's emblem
    cursor,  ///< a cursor
    panel,   ///< an interface picture
    font,    ///< a glyph: a panel's colours, one entry of them the text's own
    display, ///< a picture of the game's shared set, belonging to no side, map or panel
};

/// The colours of one kind of picture. The spans stay valid until the match
/// ends; their bytes change only between frames. An empty table is one the
/// game has not got.
struct ColourTables {
    /// 256 colours of red, green, blue and an unused byte, as the player sees
    /// them: a game whose frame holds fewer bits gives them reduced to it and
    /// widened again. Required.
    std::span<const uint8_t> palette{};
    /// 32 rows of 256 indices, darkest first: a lit model's face reads its
    /// colour through the row the light gives it. Row 15 leaves it unlit.
    std::span<const uint8_t> shade{};
    /// 32 rows of 256 indices, brightest last: what an explosion's flash
    /// makes of the pixels under it. Empty: no flash is drawn.
    std::span<const uint8_t> light{};
    /// 256 indices: the entry each index of the ground and the map sprites
    /// takes out of sight. Empty: they are drawn there as they are.
    std::span<const uint8_t> gray{};
};

/// Writes a picture's palette as it looks out of sight: each index takes the
/// colour of its entry in the gray table.
///
/// @param colours the picture's colours; a table shorter than 256 entries
///     leaves each index its own colour
/// @param[out] palette the 1024 bytes written
inline void write_gray_palette(const ColourTables& colours, std::span<uint8_t, 1024> palette) {
    const bool grayed = colours.gray.size() >= 256;
    for (std::size_t index = 0; index < 256; ++index)
        for (std::size_t byte = 0; byte < 4; ++byte)
            palette[index * 4 + byte] =
                colours.palette[(grayed ? colours.gray[index] : index) * 4 + byte];
}

/// How a game's lit models take their shade row from a face's normal.
enum class ModelShading : uint8_t {
    corner_wrapped, ///< the mean of the face normals at a corner, truncated and wrapped to 32 rows
    face_ambient,   ///< the face's own normal, facing away from the light, over an ambient row
};

/// How the game's lit models are lit.
struct ModelPolicy {
    std::array<float, 3> light{}; ///< x, height and z of the light's direction
    float light_scale{};          ///< shade rows to a dot product of one with a face's normal
    ModelShading shading{};       ///< which normal and row the shade takes
    int32_t ambient{};            ///< first shade row of a face lit by its own normal
};

/// The look of the fog of war.
struct FogLook {
    std::array<uint8_t, 3> unexplored{}; ///< red, green and blue of ground never seen
};

/// One game's rules for its pictures.
struct GameRenderProfile {
    void* context{}; ///< handed to `colours`

    /// Gives the colours of one kind of picture. Required.
    ///
    /// @param context GameRenderProfile::context
    /// @param use the kind of picture
    /// @param colour_set which of the game's sets of tables the draw names, as
    ///     the planner chose it: not the owner, and not the team's colour. 0
    ///     where the game has one set for the use
    /// @return the colours, with a palette of 1024 bytes
    ColourTables (*colours)(void* context, PictureUse use, uint8_t colour_set){};

    /// Tells whether one texture sequence is a team's: its frame is chosen
    /// by the team colour instead of being stepped. Null: no sequence is.
    ///
    /// @param context GameRenderProfile::context
    /// @param archive the archive the sequence was loaded from, as the game
    ///     names it; empty where the game's rule does not name it
    /// @param sequence the sequence's name, as loaded
    /// @param frames the sequence's frame count
    /// @return true for a team sequence
    bool (*team_sequence)(
        void* context, std::string_view archive, std::string_view sequence, std::size_t frames
    ){};

    ModelPolicy model{}; ///< left alone, no light: every lit face reads row 0
    FogLook fog{};       ///< left alone, ground never seen is black

    /// The game's minimap picture and radar colours, read by the shared
    /// radar compositor. Null: the game has no minimap.
    const scene::MinimapSource* minimap{};

    /// The game's terrain pictures, heights and map light, read by the
    /// terrain atlas. Null: the game has no ground.
    const scene::TerrainSource* terrain{};
};

} // namespace oa::present
