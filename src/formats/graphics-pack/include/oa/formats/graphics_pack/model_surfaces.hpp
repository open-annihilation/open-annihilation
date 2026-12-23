// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Whether a replacement model's file has what its surfaces ask of it. The
// installer asks before a pack is installed, and a reader of a folder placed
// by hand asks before it draws.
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

} // namespace oa::formats::graphics_pack
