// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The rules by which one game's pictures differ from another's. A game fills
// one GameRenderProfile; the shared backends read it in place of a test for
// the game. What every game draws the same way, and what differs from draw
// to draw, is not here.
#pragma once

#include "oa/present/scene/minimap_source.hpp"
#include "oa/present/scene/picture_use.hpp"
#include "oa/present/scene/terrain_source.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace oa::present {

struct CursorSet;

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
    /// 256 indices: the entry each index of a unit's part under the sea takes.
    /// Empty: the card halves such a part's colours and lifts their blue.
    std::span<const uint8_t> blue{};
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

/// Which of two of a model's faces shows where their heights are the same and
/// the one drawn later is an unlit texture a power of two wide.
enum class TextureTie : uint8_t {
    later, ///< the later one, as for every other face
    first, ///< the earlier one
};

/// How the game's lit models are lit.
struct ModelPolicy {
    std::array<float, 3> light{}; ///< x, height and z of the light's direction
    float light_scale{};          ///< shade rows to a dot product of one with a face's normal
    ModelShading shading{};       ///< which normal and row the shade takes
    int32_t ambient{};            ///< first shade row of a face lit by its own normal
    uint8_t texture_key{1};       ///< the index a model texture leaves out
    /// The index of a face or a texel, after the shade, that leaves a hole in
    /// the model instead of a colour.
    uint8_t image_key{1};
    /// The index a projectile's texture leaves out. None: it draws every texel.
    std::optional<uint8_t> shot_key{};
    /// Texels the far corners of a face's texture lie short of its far edge.
    uint8_t texture_inset{1};
    /// A pixel at zoom 1 shows what a face holds at the pixel's top left
    /// corner, not at its centre.
    bool sampled_at_corner{};
    bool textured_triangles{}; ///< a face of three corners shows its texture too
    /// A model's face whose first three corners turn away is not drawn,
    /// whichever way the whole of it turns.
    bool faced_by_first_corners{};
    TextureTie unlit_texture_tie{};
    /// The row a corner_wrapped dot product of 0 takes; a mod may lighten it
    /// (ui.shading-floor).
    int32_t zero_row{};
};

/// What the fog makes of ground seen before and out of sight now.
enum class ExploredLook : uint8_t {
    greyed,   ///< read through ColourTables::gray, the map sprites on it too
    darkened, ///< mixed with black, and all that stands on it with it
};

/// The look of the fog of war.
struct FogLook {
    std::array<uint8_t, 3> unexplored{}; ///< red, green and blue of ground never seen
    ExploredLook explored{};
    /// How much black ExploredLook::darkened mixes in, in 256ths: 0x80 is
    /// exactly half.
    uint8_t darkness{};
    /// How black such ground is at the corner of a tile it shares with other
    /// ground, 255 the most: ExploredLook::darkened fades across the tile
    /// from corner to corner, from none in sight to all never seen.
    uint8_t corner_darkness{};
};

/// Returns how much of a picture that fades covers what is under it.
///
/// @param opacity the strength the draw names, 255 the most
/// @param steps GameRenderProfile::blend_steps
/// @return 0 to 1; with steps, a whole number of them below 1
[[nodiscard]] constexpr float blend_strength(uint8_t opacity, uint8_t steps) noexcept {
    constexpr uint32_t opacities = 256;
    if (steps == 0)
        return static_cast<float>(opacity) / static_cast<float>(opacities - 1);
    return static_cast<float>(uint32_t{opacity} * steps / opacities) / static_cast<float>(steps);
}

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

    /// Gives the palette indices a team's colour is drawn in, darkest first,
    /// with neither ModelPolicy::texture_key nor ModelPolicy::image_key among
    /// them: the part of a graphics pack's model that takes its owner's
    /// colour is drawn in these. Null, or an empty answer: the game has none
    /// for the team, and such a part is drawn in the index of the palette
    /// nearest each of its own colours.
    ///
    /// @param context GameRenderProfile::context
    /// @param colour_set which of the game's sets of colours the model's
    ///     pictures take (MeshDraw::colour_set)
    /// @param team the team colour, as MeshDraw::team names it
    /// @return the indices, valid until the match ends
    std::span<const uint8_t> (*team_ramp)(void* context, uint8_t colour_set, uint8_t team){};

    ModelPolicy model{}; ///< left alone, no light: every lit face reads row 0
    FogLook fog{};       ///< left alone, ground never seen is black

    /// The steps a strength of a draw's own (SpriteDraw::opacity) is lowered
    /// to before it is mixed, 32 in a game whose frame holds 5 bits a channel.
    /// 0: none. A picture mixed half and half is exactly half in every game.
    uint8_t blend_steps{};

    /// The turned view mixes a DrawKind::blended_sprite half and half with
    /// what is behind it, as the unturned view does. False: it draws the
    /// picture whole.
    bool turned_blends_half{};

    /// The game's buildings and 3D scenery were made to be seen from the
    /// south alone, and many have no walls to the north. The turned view then
    /// shows the insides of the walls they have. False: every face shows from
    /// its front alone.
    bool models_open_behind{};

    /// Widens a texel of PackedFormat::argb1555 to the colour the player
    /// sees. Null: each 5 bits repeat their highest ones below them.
    ///
    /// @param sample the texel; its highest bit is not a colour's
    /// @return red, green and blue
    std::array<uint8_t, 3> (*widen_sample)(uint16_t sample) noexcept {};

    /// The game's minimap picture and radar colours, read by the shared
    /// radar compositor. Null: the game has no minimap.
    const scene::MinimapSource* minimap{};

    /// The game's terrain pictures, heights and map light, read by the
    /// terrain atlas. Null: the game has no ground.
    const scene::TerrainSource* terrain{};

    /// The game's cursor frames and hot spots (oa/present/drawing/cursor.hpp),
    /// read by whatever shows the game's cursor. Null: the game has no
    /// cursors, and the system's own pointer shows.
    const CursorSet* cursors{};
};

/// Gives the one colour that stands for a team: the middle shade of the
/// indices it is drawn in (GameRenderProfile::team_ramp).
///
/// @param profile the game's rules
/// @param palette the palette of the set, four bytes an entry
/// @param colour_set which of the game's sets of colours
/// @param team the team colour
/// @return red, green and blue, or none where the game has no shades for it
[[nodiscard]] inline std::optional<std::array<uint8_t, 3>> team_middle_colour(
    const GameRenderProfile& profile,
    std::span<const uint8_t> palette,
    uint8_t colour_set,
    uint8_t team
) {
    if (profile.team_ramp == nullptr)
        return std::nullopt;
    const auto ramp = profile.team_ramp(profile.context, colour_set, team);
    if (ramp.empty())
        return std::nullopt;
    const std::size_t at = std::size_t{ramp[ramp.size() / 2]} * 4;
    if (at + 4 > palette.size())
        return std::nullopt;
    return std::array{palette[at], palette[at + 1], palette[at + 2]};
}

} // namespace oa::present
