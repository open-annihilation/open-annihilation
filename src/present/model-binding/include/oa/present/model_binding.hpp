// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Binds a high-detail replacement model to the pieces a unit script moves.
// The script keeps moving, turning, hiding and showing those pieces. The
// simulation, hit tests and selection keep the shipped model: model_for
// returns it for every query except drawing. Nothing here writes the
// simulation. A match's picture finds its replacement models through
// Replacements (oa/present/model_binding/replacements.hpp).
#pragma once

#include "oa/formats/gltf.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/present/scene/frame.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::present::model_binding {

struct BindResult;

/// Which consumer is asking which model bytes to use.
enum class Query : uint8_t {
    draw,       ///< the picture of the unit
    simulation, ///< the running match
    hit_test,   ///< a shot or a cursor probing the unit
    selection,  ///< choosing the unit
};

/// Longest edge of a frame draw() will raster, in pixels.
inline constexpr uint32_t max_frame_edge = 256;

/// Pixels across one file unit in a frame from draw().
inline constexpr int32_t frame_pixels_per_unit = 24;

/// A script pose for one piece, in the units the script writes.
///
/// `move_x`, `move_y` and `move_z` are the offsets on script axes 0, 1 and
/// 2. They are added to the node's rest translation. `turn_x`, `turn_y` and
/// `turn_z` are the angle words on those same axes: axis 0 turns the yz
/// pair, axis 1 the xz pair and axis 2 the xy pair. The xy pair turns
/// first, then yz, then xz. An angle word is 65536 per full turn, kept in
/// the low 16 bits. `shown` is false when the script has hidden the piece.
struct PiecePose {
    int32_t move_x{};
    int32_t move_y{};
    int32_t move_z{};
    uint16_t turn_x{};
    uint16_t turn_y{};
    uint16_t turn_z{};
    bool shown{true};
};

/// One raster of a posed model.
///
/// Pixels are packed red, green, blue, alpha, one byte a channel, row by
/// row from the top. `pixels` has `width * height * 4` bytes when the
/// frame was drawn. The background is opaque black.
struct Frame {
    uint32_t width{};
    uint32_t height{};
    std::vector<uint8_t> pixels{};
};

/// The outcome of drawing a pose.
///
/// `posed` is false, and `frame` is empty, when the pose does not cover
/// every piece or the image size is not one draw() accepts.
struct Drawn {
    bool posed{};
    Frame frame{};
};

/// A replacement model whose nodes have been matched to piece names.
///
/// A default model is not bound. bind() is what produces a bound one.
class BoundModel {
  public:

    /// Reports whether bind() accepted this model.
    ///
    /// @return true when every piece name was matched
    [[nodiscard]] bool bound() const noexcept { return bound_; }

    /// Returns how many pieces were bound.
    ///
    /// @return the piece count; 0 when the model is not bound
    [[nodiscard]] std::size_t piece_count() const noexcept { return bound_ ? names_.size() : 0; }

    /// Returns one piece's name, in the spelling bind() was given.
    ///
    /// @param piece piece index
    /// @return the name, or empty when `piece` is outside the model
    [[nodiscard]] std::string_view piece_name(std::size_t piece) const noexcept {
        if (piece >= names_.size())
            return {};
        return names_[piece];
    }

    /// Returns the node bound to one piece.
    ///
    /// @param piece piece index
    /// @return the node index, or no_parent when `piece` is outside the model
    [[nodiscard]] uint32_t piece_node(std::size_t piece) const noexcept {
        if (piece >= piece_node_.size())
            return oa::formats::gltf::no_parent;
        return piece_node_[piece];
    }

    /// Rasterises the model in this pose.
    ///
    /// Each bound node's rest scale is applied, then its rest rotation (the
    /// quaternion, or the linear part of its matrix), then the script
    /// rotation about the piece origin, then the rest translation plus the
    /// script offset. A child inherits that transform. A hidden piece's
    /// mesh is skipped; a bound child is shown or hidden on its own. An
    /// unbound node is shown when its nearest bound ancestor is shown, and
    /// a node with no bound ancestor is shown. Only the scene roots and
    /// their descendants are drawn.
    ///
    /// The image is orthographic, y up, with the file origin at the centre.
    /// frame_pixels_per_unit pixels cover one file unit. A little of z is
    /// added to x and to y so a turn out of the plane still moves the
    /// picture. The result is deterministic for a given document and pose.
    ///
    /// @param poses one pose per piece, in piece order
    /// @param width image width in pixels, 1 to max_frame_edge
    /// @param height image height in pixels, 1 to max_frame_edge
    /// @return the frame, or an empty result when the pose or the size is refused
    [[nodiscard]] Drawn
    draw(std::span<const PiecePose> poses, uint32_t width, uint32_t height) const;

  private:

    friend struct BindResult;

    /// Fills a model from piece names. The public bind() is this function.
    ///
    /// @param piece_names piece names in script order
    /// @param document a model from load_binary
    /// @return the bound model, or the refusal
    friend BindResult bind(
        std::span<const std::string_view> piece_names, const oa::formats::gltf::Document& document
    );

    oa::formats::gltf::Document document_{};
    std::vector<std::string> names_{};
    std::vector<uint32_t> piece_node_{};
    std::vector<int32_t> node_piece_{};
    bool bound_{};
};

/// What bind() decided, and the model when it accepted the names.
///
/// On a refusal `accepted` is false, `message` names the problem, and
/// `model` is not bound.
struct BindResult {
    bool accepted{};
    std::string message{};
    BoundModel model{};
};

/// Matches piece names to nodes of a replacement model.
///
/// Comparison ignores ASCII case. Each piece takes the first node of that
/// name that no earlier piece took, in node order. Extra nodes are allowed.
/// An empty name matches nothing. A name longer than max_name_bytes refuses
/// the model with "a piece name is too long". A name with no node refuses
/// it with "the replacement is missing pieces: " and the missing names in
/// the caller's spelling, in piece order, separated by ", ".
///
/// @param piece_names piece names in script order
/// @param document a model from load_binary
/// @return the bound model, or the refusal
[[nodiscard]] BindResult
bind(std::span<const std::string_view> piece_names, const oa::formats::gltf::Document& document);

/// Most points one piece of a drawn model may hold: a piece's faces name
/// their points by 16-bit index.
inline constexpr std::size_t max_drawn_piece_points = 65536;

/// Most points and triangles a whole drawn model may hold: as many as one
/// file may hold, so a mesh that many nodes name cannot make the drawn model
/// larger than the file could.
inline constexpr std::size_t max_drawn_model_points = oa::formats::gltf::max_vertices_total;
inline constexpr std::size_t max_drawn_model_triangles = oa::formats::gltf::max_indices_total / 3;

/// What one triangle of a drawn model is covered with in its file.
struct DrawnFace {
    /// The triangle's material in Document::materials, or gltf::no_material.
    uint32_t material{oa::formats::gltf::no_material};
    /// Where each of its corners lies on its material's picture; zeros where
    /// the file gives its triangle list no coordinates.
    std::array<scene::PicturePoint, 3> corners{};
};

/// What drawn_model() made, or why it refused.
///
/// On a refusal `model` is null and `message` names the problem.
struct DrawnModel {
    std::shared_ptr<const oa::formats::objects3d::Model> model{};
    std::string message{};
    /// What each face of the model is covered with, for a document read with
    /// its materials (gltf::Detail::surfaces): a list for each object of the
    /// model, and in it an entry for each of the object's primitives, in
    /// their order. Empty for a document with no materials, and a kept
    /// piece's list is empty.
    std::vector<std::vector<DrawnFace>> faces{};
};

/// Makes the model a unit is drawn from out of a replacement bound to the
/// shipped model's pieces.
///
/// The pieces are bound by the shipped model's piece names (bind). The
/// drawn model keeps every piece of the shipped model in the same order,
/// with its name, its links and its offset from its parent, so the unit's
/// script moves, turns, hides and shows it as before. Each piece's points
/// and faces are its bound node's mesh, after the node's rest scale and
/// rotation (or the linear part of its matrix); the node's own translation
/// is not used, so the piece turns about the shipped piece's origin. A node
/// bound to no piece adds its mesh, under its whole placement, to the piece
/// of its nearest bound ancestor; one with no bound ancestor is left out.
/// The file's x, y and z are the piece's x, y and z as the shipped model
/// stores them, one file unit to 65536.
///
/// Each triangle becomes one face drawn as the shipped piece's most common
/// face is: with that texture, as a four-cornered face whose last corner
/// repeats its third, or in that colour. A piece with no face of its own
/// takes the model's most common face. The drawn model has no selection
/// face. The file's own material and picture coordinates of each triangle are
/// handed over beside the model (DrawnModel::faces); the model's faces do not
/// change with them.
///
/// A piece whose name `kept_pieces` holds, ignoring ASCII case, stays the
/// game's own: the drawn model holds the shipped piece whole, with its points,
/// its faces, their textures and its selection face, and neither its node's
/// mesh nor the meshes of the unbound nodes under that node are used. Its
/// list in DrawnModel::faces is empty, and its points and faces do not count
/// towards the model's limits. The piece still needs its node. A kept name
/// that no piece of the shipped model has refuses the model with "the kept
/// piece NAME is not a piece of the game's own model".
///
/// A piece the replacement does not name refuses the model as bind() does.
/// A piece of more than max_drawn_piece_points points refuses it with "the
/// piece NAME has more than 65536 points". A model of more than
/// max_drawn_model_points points or max_drawn_model_triangles triangles in
/// all refuses it with "the model has more than 262144 points" or "the model
/// has more than 262144 triangles".
///
/// @param shipped the model the unit shipped with
/// @param document a model from load_binary
/// @param kept_pieces the names of the pieces that stay the game's own; none
///     replaces every piece
/// @return the drawn model, or the refusal
[[nodiscard]] DrawnModel drawn_model(
    const oa::formats::objects3d::Model& shipped,
    const oa::formats::gltf::Document& document,
    std::span<const std::string> kept_pieces
);

/// Returns the model bytes a consumer should use.
///
/// Drawing uses `replacement` when it is not empty, and the shipped bytes
/// otherwise. The simulation, hit tests and selection always use the
/// shipped bytes, the same span the caller passed. Neither span is written.
///
/// @param query which consumer is asking
/// @param shipped the model the unit shipped with
/// @param replacement a high-detail stand-in, or empty when there is none
/// @return the span the consumer should read
[[nodiscard]] std::span<const uint8_t> model_for(
    Query query, std::span<const uint8_t> shipped, std::span<const uint8_t> replacement
) noexcept;

} // namespace oa::present::model_binding
