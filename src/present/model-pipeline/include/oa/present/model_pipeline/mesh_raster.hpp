// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The processor's drawing of a posed model from the faces the shared
// backends read (scene::MeshModel), for every game: an index plane and a
// depth plane filled from the model's pieces, and a graphics pack's picture
// turned into a game's own palette indices. A game says how its models
// differ through its ModelPolicy and its shade table; the projection of a
// point, and what is done with the planes afterwards, are the caller's.
#pragma once

#include "oa/present/drawing/polygon.hpp"
#include "oa/present/scene/frame.hpp"
#include "oa/present/scene/render_profile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>

namespace oa::present::model_pipeline {

/// Finds the palette index nearest a colour for a model's picture, never one
/// of a game's two keys (ModelPolicy::texture_key, ModelPolicy::image_key):
/// the smallest sum of absolute channel differences, the first index on a
/// tie. A colour is matched once and remembered.
class PaletteMatch {
  public:

    /// Takes the palette to match in.
    ///
    /// @param palette 256 colours of red, green, blue and an unused byte; a
    ///     shorter one is taken as all black
    /// @param policy the game's model rules, for the two keys
    PaletteMatch(std::span<const uint8_t> palette, const ModelPolicy& policy);

    /// Returns the index nearest a colour.
    ///
    /// @param red the colour's red
    /// @param green its green
    /// @param blue its blue
    /// @return the index, which is neither key
    [[nodiscard]] uint8_t nearest(uint8_t red, uint8_t green, uint8_t blue);

  private:

    std::array<uint8_t, 1024> palette_{};
    std::unordered_map<uint32_t, uint8_t> found_{};
    uint8_t texture_key_{};
    uint8_t image_key_{};
    uint8_t first_free_{};
};

/// Turns a graphics pack's picture into a game's own palette indices, for
/// the processor's raster (draw_mesh).
///
/// A texel a cut-out picture leaves out (scene::colour_cut_out_alpha) takes
/// `texture_key`, which draw_mesh leaves undrawn. Every other texel takes
/// the index nearest its colour, which is neither of the game's keys, so no
/// opaque texel becomes a hole.
///
/// @param picture the pack's picture; one without texels writes nothing
/// @param[in,out] match the palette of the colour set the indices are for
/// @param texture_key the game's ModelPolicy::texture_key
/// @param[out] indices width times height indices, a row after another; a
///     span of another size is left as it is
void index_picture(
    const scene::ColourPicture& picture,
    PaletteMatch& match,
    uint8_t texture_key,
    std::span<uint8_t> indices
);

/// The two planes draw_mesh fills, each a row after another from the top
/// left. The last column and the last row are left as they are, as every
/// game's model picture leaves them.
struct MeshPlanes {
    uint8_t* indices{}; ///< palette indices
    /// The height each pixel shows, a larger byte nearer the viewer. A face
    /// is drawn where its height is the plane's or above it.
    uint8_t* depth{};
    int32_t width{};
    int32_t height{};
};

/// Which pieces of a posed model draw_mesh draws: those whose flags, under
/// `mask`, are `value`.
struct PiecePass {
    uint8_t mask{scene::piece_visible};  ///< scene::piece_* bits read
    uint8_t value{scene::piece_visible}; ///< what they must be
};

/// How one draw of a model looks.
struct MeshLook {
    /// The game's model rules (GameRenderProfile::model): the light and its
    /// scale, which normal a lit face is shaded by (`shading`, `ambient`),
    /// the index a picture leaves out (`texture_key`), the index that would
    /// leave a hole (`image_key`), how far a stretched picture's far corners
    /// lie short of its edge (`texture_inset`), whether a face of three
    /// corners shows a stretched picture (`textured_triangles`), whether a
    /// face turned away is left out (`faced_by_first_corners`), and which of
    /// two faces at one height shows (`unlit_texture_tie`). Required.
    const ModelPolicy* policy{};
    /// The shade table of the draw's colour set (ColourTables::shade), which
    /// a lit mesh reads every index through. Empty draws a lit mesh unlit.
    std::span<const uint8_t> shade{};
    uint8_t team{}; ///< which picture a team face shows (scene::MeshDraw::team)
    /// The mesh is lit (scene::MeshDraw::lit): a piece marked piece_lit takes
    /// the light, and every other piece of it the table's unlit row.
    bool lit{};
    bool still{}; ///< a running picture shows its first (scene::MeshDraw::still)
    /// The picture that covers every face in place of its own
    /// (scene::MeshDraw::cover): a unit in stone or ice. Null where each face
    /// shows its own.
    const scene::FacePicture* cover{};
};

/// The shade row that leaves an index as it is (ColourTables::shade).
inline constexpr int32_t unlit_shade_row = 15;

/// Places one posed point of a model on the planes.
///
/// @param context the caller's own
/// @param point the point as the pose places it, counted from the model's position
/// @return the plane's column and row, and the height the depth plane takes
using ProjectPoint = drawing::DepthVertex (*)(void* context, const scene::FixedPoint& point);

/// Draws the pieces of a posed model into an index plane and a depth plane.
///
/// The pieces are walked last to first, and each piece's faces in their
/// order, from the second where the first is the ground plate
/// (scene::MeshObject::skips_first). A face is drawn over what the planes
/// hold where its height is at least the plane's, so the faces need no
/// order of their own. Every kind of face is drawn:
///
/// - a face filled with a colour (scene::face_colored);
/// - a face of a graphics pack's model with coordinates of its own
///   (scene::MeshFace::corners), as that many corners, each lying on its
///   picture where scene::texel_place puts it: the picture is the pack's in
///   the game's indices (scene::MeshFace::indexed), or the picture of the
///   draw's team (scene::face_team). A texel equal to the policy's
///   `texture_key` is left out, and an index the shade makes the policy's
///   `image_key` takes the row above it instead, so that no texel becomes a
///   hole;
/// - any other face with a picture, a running one or a team's, stretched
///   over its four corners, or its three where the policy's
///   `textured_triangles` says so; another count of corners is passed over.
///
/// Under a cover (MeshLook::cover) every face shows the cover instead,
/// stretched over its corners as a game's own picture is: a face of a colour
/// and a pack's face too, whose own coordinates and picture are not read. A
/// pack's face of three corners is always so covered.
///
/// A face is drawn where its corners run down its right side on the planes,
/// and is left out where it is turned away, whether the model is a game's
/// own or a graphics pack's: Full 3D leaves out the same faces. The policy's
/// `faced_by_first_corners` tells by the first three corners alone.
///
/// A lit mesh reads every index through the shade table: at the rows the
/// policy gives the normals (shade_row) for a piece marked piece_lit, the
/// mean of the face normals at each corner or the face's own normal as the
/// policy's `shading` says, and at unlit_shade_row for any other piece.
///
/// Nothing is allocated once the calling thread's working buffers have
/// grown to the model's largest piece.
///
/// @param planes the planes, filled by the caller with what an empty pixel holds
/// @param model the model and what covers its faces
/// @param pieces the model's posed pieces (scene::pieces_of)
/// @param pass which of the pieces are drawn
/// @param look how the draw looks
/// @param project places a posed point on the planes
/// @param context handed to `project`
void draw_mesh(
    const MeshPlanes& planes,
    const scene::MeshModel& model,
    std::span<const scene::MeshPiece> pieces,
    PiecePass pass,
    const MeshLook& look,
    ProjectPoint project,
    void* context
);

} // namespace oa::present::model_pipeline
