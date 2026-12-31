// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/present/model/faces.hpp"
#include "oa/kingdoms/present/model/geometry.hpp"
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/textures.hpp"
#include "oa/present/model_pipeline.hpp"
#include "oa/present/scene/frame.hpp"

#include <array>
#include <deque>
#include <list>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::present::model {

/// A texture that runs over a face, at the frame it has reached.
struct RunningTexture {
    oa_ref32 link{}; ///< the stepped cursor in the packed face
    oa::sim::sprite_animation::Cursor cursor{};
};

/// A model as a recorded frame names it (prepare_mesh_model). `model` and the
/// lists point into each other, so a copy still names the original's.
struct PreparedMesh {
    /// Out of line: gcc warns that the empty `owner` of an inlined one is uninitialised.
    PreparedMesh();

    oa::present::scene::MeshModel model{}; ///< names no model until it is prepared
    std::vector<oa::present::scene::MeshObject> objects{};
    std::vector<oa::present::scene::MeshFace> faces{}; ///< each object's in turn, as they draw
    std::deque<RunningTexture> running{};
    std::map<oa_ref32, uint32_t> object_of{}; ///< which object a packed node is
};

/// The model an installed graphics pack gives in place of a loaded one
/// (prepare_mesh_model), as recorded frames name it and as a unit's pose
/// places its points. It stays at one address for the match.
struct DrawnGeometry {
    /// The model drawn. Held, so that no later model takes its address.
    std::shared_ptr<const formats::objects3d::Model> model{};
    /// Each packed node of the loaded model as the drawn model has it: its
    /// place among the pieces, with the drawn object's points and no faces.
    std::map<oa_ref32, KingdomsModelNode> nodes{};
    /// The drawn objects' points, turned as the loaded model's are, by node.
    std::map<oa_ref32, std::vector<KingdomsPoint>> points{};
    /// The model readied for the frames, for each colour set that drew it.
    std::map<uint8_t, PreparedMesh> meshes{};

    /// Resolves the nodes and points a pose of the drawn model reads.
    /// @return operations borrowing this model
    [[nodiscard]] PieceHooks pieces() noexcept;
};

/// A packed tree. All geometry links are byte slots starting at root.
struct LoadedGeometry {
    oa_ref32 root{};
    int32_t height{};
    std::vector<uint8_t> bytes;
    std::string path{};   ///< the file it was packed from, empty for the piece with nothing to draw
    SourceModel source{}; ///< the decoded model, once a frame has to name it
    PreparedMesh mesh{};
    /// The models installed graphics packs gave in its place, each kept once made.
    std::list<DrawnGeometry> drawn{};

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
/// A nonzero texture slot counts sequences from one across the texture files,
/// then the covers of models in stone and ice.
/// Single-frame slots name their only picture.
struct ModelCache {
    std::map<oa_ref32, LoadedGeometry> models;
    std::map<std::string, oa_ref32> names;
    std::vector<oa_ref32> animations;
    std::vector<const formats::gaf::Sequence*> textures;
    /// The one texture index over the match's archives, built at the first
    /// binding; `textures` holds its sequences in link order for its readers.
    oa::present::model_pipeline::TextureIndex texture_index;
    /// The frames of each texture a recorded face shows, by its link.
    std::map<oa_ref32, std::vector<oa::present::scene::FacePicture>> pictures;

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

/// Decodes a packed model's file again for the frames that will name it. A
/// match loads every type it could build and draws few of them, so the
/// decoded model is not kept from the first reading.
/// @param store mounted game files
/// @param[in,out] model packed model whose source is filled
void load_source_model(const AssetStore& store, LoadedGeometry& model);

/// Reverses the X and Z axes of each vertex and each piece origin.
/// @param[in,out] model packed tree in file orientation
void defs_negate_object3d_xz(LoadedGeometry& model);

/// Appends one animated texture in binding order.
/// @param[in,out] game active playback list and count
/// @param[in,out] cache match storage
/// @param cursor byte link to the cursor inside its face
void register_texture_animation(KingdomsGame& game, ModelCache& cache, oa_ref32 cursor);

/// Gives every texture of the match's archives its slot, once a match.
/// @param game count of the texture files
/// @param[in,out] cache match storage that receives the slots
/// @param files match texture archives, kept alive by the caller
/// @param profile the game's rules, which tell a team's textures from the others
void index_model_textures(
    const KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile
);

/// Gives a slot to a picture no model names, which covers every face of a
/// model turned to stone or ice.
/// @param[in,out] cache match storage whose textures are indexed already
/// @param picture the cover, kept alive by the caller, or null
/// @return its texture slot, from one, or zero without a picture
[[nodiscard]] oa_ref32 add_cover_texture(ModelCache& cache, const formats::gaf::Sequence* picture);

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

/// Keeps a model of one piece with nothing to draw under a name whose own file cannot be read.
/// @param[in,out] game match containing the texture table and playback list
/// @param[in,out] cache match storage
/// @param files texture archives in directory order
/// @param profile the game's rules, as bind_model_textures takes them
/// @param name model name used as the cache key
/// @return root byte slot of the model, or of the one the cache already holds
[[nodiscard]] oa_ref32 empty_unit_geometry(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile,
    std::string_view name
);

/// Returns a texture's frames as a recorded frame names them.
/// @param[in,out] cache match storage, which keeps them at one address
/// @param link texture slot, from one
/// @return its frames in order; one in layers has no indices
[[nodiscard]] std::span<const oa::present::scene::FacePicture>
face_pictures(ModelCache& cache, oa_ref32 link);

/// Brings the recorded faces' textures to the frames their packed cursors have reached.
/// @param[in,out] cache match storage with its prepared models
void sync_mesh_cursors(ModelCache& cache);

/// Reads the maximum height computed while opening the tree.
/// @param cache match storage
/// @param root root byte slot
/// @return height in 16.16 or zero for a null root
[[nodiscard]] int32_t render_max_piece_extent(const ModelCache& cache, oa_ref32 root);

} // namespace oa::kingdoms::present::model
