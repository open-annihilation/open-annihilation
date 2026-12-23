// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Matches a replacement model's surfaces with the materials of its file, and
// its kept pieces with the file's nodes.

#include "oa/formats/graphics_pack/model_surfaces.hpp"

#include "oa/base/text.hpp"
#include "oa/formats/graphics_pack.hpp"
#include "oa/formats/oamut/shared.hpp"

#include <algorithm>
#include <string>
#include <vector>

namespace oa::formats::graphics_pack {
namespace {

static_assert(most_surfaces == gltf::max_materials);
static_assert(most_part_name_bytes == gltf::max_name_bytes);

/// A material's or a piece's name as a message writes it. A file's name may
/// hold a control character, which a manifest cannot list and a log line must
/// not carry.
///
/// @param name the name
/// @return the name in quotes, or words in its place
std::string quoted_name(const std::string& name) {
    if (oamut::shared::has_control(name, false))
        return "whose name holds a control character";
    return '"' + name + '"';
}

} // namespace

std::string
model_surface_problem(std::span<const ModelSurface> surfaces, const gltf::Document& document) {
    if (surfaces.empty())
        return {};
    for (const ModelSurface& surface : surfaces) {
        const bool held = std::any_of(
            document.materials.begin(),
            document.materials.end(),
            [&](const gltf::Material& material) { return material.name == surface.material; }
        );
        if (!held)
            return "has no material " + quoted_name(surface.material) + ", which its surfaces list";
    }
    std::vector<bool> listed;
    listed.reserve(document.materials.size());
    for (const gltf::Material& material : document.materials)
        listed.push_back(
            std::any_of(surfaces.begin(), surfaces.end(), [&](const ModelSurface& surface) {
                return surface.material == material.name;
            })
        );
    for (const gltf::Mesh& mesh : document.meshes) {
        for (const gltf::Primitive& primitive : mesh.primitives) {
            if (primitive.material >= document.materials.size())
                return "has a part with no material, and its surfaces must cover every part";
            const std::string& name = document.materials[primitive.material].name;
            if (name.empty())
                return "has a part whose material has no name, and its surfaces must cover every "
                       "part";
            if (!listed[primitive.material])
                return "has a part of the material " + quoted_name(name) +
                       ", which its surfaces do not list";
            if (primitive.coordinates.size() / 2 != primitive.positions.size() / 3)
                return "has a part of the material " + quoted_name(name) +
                       " with no picture coordinates (TEXCOORD_0)";
        }
    }
    return {};
}

std::string
model_kept_piece_problem(std::span<const std::string> kept_pieces, const gltf::Document& document) {
    for (const std::string& piece : kept_pieces) {
        const bool held =
            std::any_of(document.nodes.begin(), document.nodes.end(), [&](const gltf::Node& node) {
                return base::text::iequals(node.name, piece);
            });
        if (!held)
            return "has no node " + quoted_name(piece) + ", which its kept pieces list";
    }
    return {};
}

} // namespace oa::formats::graphics_pack
