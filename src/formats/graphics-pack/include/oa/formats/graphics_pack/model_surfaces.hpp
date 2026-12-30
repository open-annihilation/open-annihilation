// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a replacement model's file has what its surfaces and its kept
// pieces ask of it. The installer asks before a pack is installed, and a
// reader of a folder placed by hand asks before it draws.
#pragma once

#include "oa/formats/gltf.hpp"
#include "oa/formats/graphics_pack/names.hpp"

#include <span>
#include <string>

namespace oa::formats::graphics_pack {

/// Finds the first reason a model cannot be drawn with its surfaces.
///
/// Every material the surfaces list is in the file. Every triangle list of
/// the file, drawn by its scene or not, has a material the surfaces list and a
/// picture coordinate for each position.
///
/// @param surfaces the model's surfaces; none asks nothing of the file
/// @param document the model, read with gltf::Detail::surfaces
/// @return what is wrong, naming the material, as the rest of a sentence that
///         begins with the model's name; empty when nothing is
[[nodiscard]] std::string
model_surface_problem(std::span<const ModelSurface> surfaces, const gltf::Document& document);

/// Finds the first kept piece a model's file has no node for.
///
/// A kept piece is drawn from the player's own model, and its node is still
/// what binds the piece. A node's name matches a piece's when they differ
/// only by ASCII case, as the binding matches them.
///
/// @param kept_pieces the pieces the model keeps; none asks nothing of the file
/// @param document the model, read in any detail
/// @return what is wrong, naming the piece, as the rest of a sentence that
///         begins with the model's name; empty when nothing is
[[nodiscard]] std::string
model_kept_piece_problem(std::span<const std::string> kept_pieces, const gltf::Document& document);

} // namespace oa::formats::graphics_pack
