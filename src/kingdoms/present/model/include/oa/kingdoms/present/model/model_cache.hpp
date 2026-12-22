// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/faces.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/present/model_pipeline.hpp"

#include <array>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::model {

/// A packed tree. All geometry links are byte slots starting at root.
struct LoadedGeometry {
    oa_ref32 root{};
    int32_t height{};
    std::vector<uint8_t> bytes;

    /// Returns the packed faces of a node in drawing order.
    [[nodiscard]] std::span<const KingdomsModelFace> faces(const KingdomsModelNode& node);
    /// Reads the corner's unaligned index into the node's private point array.
    [[nodiscard]] uint16_t index(const KingdomsModelFace& face, size_t corner);
    /// Resolves the tree's nodes, vertex arrays and names for live units.
    /// @return operations borrowing this tree
    [[nodiscard]] PieceHooks pieces() noexcept;

    /// Binds the selection face and its four corners in this tree.
    /// @param definition live definition holding this model's root and height
    /// @return operations borrowing the definition and tree
    [[nodiscard]] ModelPickHooks picker(const KingdomsUnitDef& definition) noexcept;

    /// Finds the four corners used to fit a unit to the terrain.
    /// @return root selection vertices in face order, or no value for a model without a face
    [[nodiscard]] std::optional<std::array<KingdomsPoint, 4>> selection_corners();
};

/// Per-match model blocks, their folded names and the active face cursors.
/// A nonzero texture slot counts sequences from one across the texture files.
/// Single-frame slots name their only picture.
struct ModelCache {
    std::map<oa_ref32, LoadedGeometry> models;
    std::map<std::string, oa_ref32> names;
    std::vector<oa_ref32> animations;
    std::vector<const formats::gaf::Sequence*> textures;
    /// The one texture index over the match's archives, built at the first
    /// binding; `textures` holds its sequences in link order for its readers.
    oa::present::model_pipeline::TextureIndex texture_index;

    /// Resolves a link from the playback list to the cursor stored in its face.
    /// @param link one of the active animation links
    /// @return the live cursor in its model block
    [[nodiscard]] KingdomsFeatureCursor& cursor(oa_ref32 link);
};

/// Opens, orders and packs a geometry file in its original orientation.
/// @param store mounted game files
/// @param path complete file name
/// @param root first byte of the aligned destination block
/// @return packed model or an empty model on a read or decode failure
[[nodiscard]] LoadedGeometry
defs_load_object3d(const AssetStore& store, std::string_view path, oa_ref32 root);

/// Reverses the X and Z axes of each vertex and each piece origin.
/// @param[in,out] model packed tree in file orientation
void defs_negate_object3d_xz(LoadedGeometry& model);

/// Appends one animated texture in binding order.
/// @param[in,out] game active playback list and count
/// @param[in,out] cache match storage
/// @param cursor byte link to the cursor inside its face
void register_texture_animation(KingdomsGame& game, ModelCache& cache, oa_ref32 cursor);

/// Resolves names in the packed model against the texture files.
/// @param[in,out] game playback count and table
/// @param[in,out] cache texture slots and playback links
/// @param files match texture archives, kept alive by the caller
/// @param profile the game's rules, which tell a team's textures from the others
/// @param[in,out] model oriented model with texture names
void bind_model_textures(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile,
    LoadedGeometry& model
);

/// Reuses an existing model or opens and binds its complete tree.
/// @param[in,out] game match containing the texture table and playback list
/// @param[in,out] cache match storage
/// @param files texture archives in directory order
/// @param store mounted game files
/// @param profile the game's rules, as bind_model_textures takes them
/// @param name model name used as the cache key
/// @param path resolved 3DO path for this variant
/// @return root byte slot or zero for an unreadable model
[[nodiscard]] oa_ref32 load_unit_geometry(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const AssetStore& store,
    const oa::present::GameRenderProfile& profile,
    std::string_view name,
    std::string_view path
);

/// Reads the maximum height computed while opening the tree.
/// @param cache match storage
/// @param root root byte slot
/// @return height in 16.16 or zero for a null root
[[nodiscard]] int32_t render_max_piece_extent(const ModelCache& cache, oa_ref32 root);

} // namespace oa::kingdoms::present::model
