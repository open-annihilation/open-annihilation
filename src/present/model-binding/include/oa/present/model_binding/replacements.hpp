// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The models a match draws in place of the game's own, each read once from
// the installed graphics packs and bound to the pieces of the model it
// replaces, with the pictures the pack gives its parts. One object serves a
// match of any game: the game names the model's archive, hands over its own
// model, and says through its render profile which colours a team's parts
// take. Nothing here writes the simulation.
#pragma once

#include "oa/formats/objects3d.hpp"
#include "oa/present/materials.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace oa::present::model_binding {

/// The team colours a part that takes its owner's colour has a picture for:
/// as many as a game's team textures have frames.
inline constexpr std::size_t team_picture_count = 10;

/// Returns how bright a colour of a pack's picture is, which alone chooses
/// the shade of its owner's colour a texel of a team-coloured part shows:
/// 77 parts of its red, 150 of its green and 29 of its blue in 256.
///
/// @param red the colour's red
/// @param green its green
/// @param blue its blue
/// @return the brightness, 0 to 255
[[nodiscard]] constexpr uint8_t brightness(uint8_t red, uint8_t green, uint8_t blue) noexcept {
    constexpr uint32_t red_parts = 77;
    constexpr uint32_t green_parts = 150;
    constexpr uint32_t blue_parts = 29;
    return static_cast<uint8_t>((red * red_parts + green * green_parts + blue * blue_parts) >> 8);
}

/// Returns the palette indices a team's colour is drawn in as
/// GameRenderProfile::team_ramp gives them: each index once, neither of the
/// policy's keys among them, darkest first by the brightness() of its colour
/// in the palette, the lower index first of two as bright.
///
/// @param shades the indices the game's own team pictures show for the team
/// @param palette the colours they are seen in, 1024 bytes; a shorter one
///     orders them by index alone
/// @param policy the game's model rules, whose two keys are left out
/// @return the ramp; empty for a team with no shade
[[nodiscard]] std::vector<uint8_t> ordered_team_ramp(
    std::span<const uint8_t> shades, std::span<const uint8_t> palette, const ModelPolicy& policy
);

/// The replacement models of one match, and what covers their faces.
///
/// find() gives the model a unit is drawn from; dress() gives that model's
/// faces the pack's own coordinates and pictures when the game readies it for
/// drawing. The pictures are copied from the lookup and kept, with every
/// model's coordinates, until the object is destroyed, since a backend knows
/// a picture by its address for as long as the match lives. The object is
/// safe to use from several drawing threads at once.
class Replacements {
  public:

    /// Makes the object with no model found and no picture kept.
    Replacements();
    Replacements(const Replacements&) = delete;
    Replacements& operator=(const Replacements&) = delete;
    /// Frees every picture and every model's coordinates. No mesh dressed
    /// from this object may be drawn after it.
    ~Replacements();

    /// Returns the model a unit is drawn from in place of the game's own: the
    /// glTF model an installed graphics pack names for the archive name,
    /// bound to the shipped model's pieces (drawn_model). The pieces the pack
    /// lists as kept stay the shipped model's own, whole.
    ///
    /// The model is found, read and bound once for each shipped model of a
    /// lookup, and the log says which pack it came from, or why it was
    /// refused: a file that cannot be read, a model that does not fit its
    /// pieces or keeps a piece the shipped model has not got, which the line
    /// names (drawn_model), a model that does not fit its surfaces
    /// (graphics_pack::model_surface_problem), or a surface whose picture the
    /// lookup does not hold as colours or is longer on an edge than
    /// scene::longest_colour_picture_edge. A refused model leaves the unit
    /// drawn from the game's own, and no other model is refused with it.
    /// Another lookup finds every model again.
    ///
    /// @param lookup the installed packs' lookup; null finds nothing
    /// @param archive_name the name the game's archive gives the model, such
    ///     as `objects3d/NAME.3do`, in any case
    /// @param shipped the game's own model, which stays the match's
    /// @param profile the game's rules, read again by dress() and recolour():
    ///     it outlives this object
    /// @return the model to draw, or null to draw the game's own
    [[nodiscard]] std::shared_ptr<const oa::formats::objects3d::Model> find(
        const materials::Lookup* lookup,
        std::string_view archive_name,
        const oa::formats::objects3d::Model& shipped,
        const GameRenderProfile& profile
    );

    /// Gives the faces of one object of a model find() made what the pack
    /// says of them, and does nothing for any other model. The faces of a
    /// kept piece stay as the game made them.
    ///
    /// The model is marked as a pack's (scene::MeshModel::from_pack), with
    /// surfaces or without. Where its pack lists surfaces, each face takes
    /// its three corners' own coordinates and its material's picture: in the
    /// picture's own colours (scene::MeshFace::colours), or, for a material
    /// that takes its owner's colour, as a team face of team_picture_count
    /// pictures in the game's own indices. A texel of such a picture takes
    /// the entry of the team's ramp (GameRenderProfile::team_ramp) its
    /// brightness chooses, darkest first; a texel a cut-out material leaves
    /// out takes ModelPolicy::texture_key; and a team with no ramp takes, for
    /// each texel, the index nearest its colour in the set's palette that is
    /// neither of the policy's keys.
    ///
    /// @param[in,out] mesh the model as the shared backends read it
    /// @param object which of the model's objects the faces are
    /// @param[in,out] faces the object's faces, each naming its primitive
    /// @param colour_set which of the game's sets of colours the model's
    ///     pictures take; a game with one set passes 0
    /// @return true when the model is one find() made
    bool dress(
        scene::MeshModel& mesh,
        std::size_t object,
        std::span<scene::MeshFace> faces,
        uint8_t colour_set
    );

    /// Writes every team picture again from the game's ramps as they now
    /// are, in place, after its palette or its team colours changed. A
    /// backend that keeps such a picture drops it then.
    ///
    /// @param profile the game's rules; it outlives this object
    void recolour(const GameRenderProfile& profile);

  private:

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace oa::present::model_binding
