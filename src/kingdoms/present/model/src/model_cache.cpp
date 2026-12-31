// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/base/game_math/wrap.hpp"
#include "oa/kingdoms/present/core/packed_models.hpp"
#include "oa/present/model_pipeline.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::kingdoms::present::model {
using oa::base::game_math::wrap_neg;

namespace {

constexpr oa_ref32 first_block = sizeof(uint32_t);
constexpr oa_ref32 playback_table = 1;
constexpr uint32_t solid = 1;
constexpr uint32_t animated = 2;
constexpr uint32_t team_colour = 4;

namespace pipeline = oa::present::model_pipeline;

/// The bytes of a model file with one piece and nothing to draw.
std::vector<uint8_t> empty_model_file() {
    constexpr uint32_t version = 1;
    constexpr uint32_t no_selection = UINT32_MAX;
    constexpr std::string_view piece_name("base", 5); // with its zero
    constexpr uint32_t words = 13;
    constexpr uint32_t name_at = words * sizeof(uint32_t);
    constexpr uint32_t end = name_at + 8;
    // Version, counts, selection, place, name, unread word, vertices, faces, sibling, child.
    constexpr std::array<uint32_t, words> header{
        version, 0, 0, no_selection, 0, 0, 0, name_at, 0, end, end, 0, 0
    };
    std::vector<uint8_t> file(end);
    std::memcpy(file.data(), header.data(), sizeof header);
    std::memcpy(file.data() + name_at, piece_name.data(), piece_name.size());
    return file;
}

/// Converts a packed byte link to one of the records in the validated tree.
template <class Record>
Record* resolve(LoadedGeometry& model, oa_ref32 ref, std::size_t count = 1) {
    const auto offset = ref - model.root;
    if (offset > model.bytes.size() || count > (model.bytes.size() - offset) / sizeof(Record))
        not_implemented("model byte link");
    return reinterpret_cast<Record*>(model.bytes.data() + offset);
}

/// Keeps Y and reverses both horizontal coordinates with 32-bit wrap.
void reverse_axes(KingdomsPoint& point) {
    point.x = wrap_neg(point.x);
    point.z = wrap_neg(point.z);
}

/// Applies the orientation to every occurrence of a point in the packed tree.
void orient(LoadedGeometry& model, oa_ref32 root) {
    while (root) {
        auto& node = *resolve<KingdomsModelNode>(model, root);
        const auto count = static_cast<uint32_t>(node.vertex_count);
        if (count) {
            auto* points = resolve<KingdomsPoint>(model, node.vertices, count);
            for (uint32_t i = 0; i < count; ++i)
                reverse_axes(points[i]);
        }
        reverse_axes(node.offset);
        if (node.sibling)
            orient(model, node.sibling);
        root = node.child;
    }
}

/// Binds sibling, then child, then this piece. Each face owns its cursor.
void bind_faces(
    KingdomsGame& game,
    ModelCache& cache,
    const pipeline::TextureIndex& index,
    LoadedGeometry& model,
    oa_ref32 root
) {
    const auto node = *resolve<KingdomsModelNode>(model, root);
    if (node.sibling)
        bind_faces(game, cache, index, model, node.sibling);
    if (node.child)
        bind_faces(game, cache, index, model, node.child);
    const auto count = static_cast<uint32_t>(node.face_count);
    if (!count)
        return;
    auto* faces = resolve<KingdomsModelFace>(model, node.faces, count);
    for (uint32_t i = 0; i < count; ++i) {
        auto& face = faces[i];
        const auto name = face.texture.source.name_or_picture;
        if (!name)
            continue;
        if (game.texture_count <= 0)
            not_implemented("unit texture archives");
        const pipeline::TextureSequenceRef* found =
            pipeline::find_texture_sequence(index, resolve<char>(model, name));
        if (!found) {
            face.colour_index = 255;
            face.flags |= solid;
            continue;
        }
        const auto link = static_cast<oa_ref32>(found->link);
        const auto* sequence = found->sequence;
        const pipeline::TextureBinding binding =
            pipeline::classify_texture_binding(sequence->frames.size(), found->team);
        if (binding == pipeline::TextureBinding::empty)
            not_implemented("empty model texture");
        if (binding == pipeline::TextureBinding::single) {
            face.texture.source.name_or_picture = link;
            face.flags &= ~animated;
            continue;
        }
        auto play = std::bit_cast<KingdomsFeatureCursor>(face.texture.source);
        start_picture_cursor(play, sequence, link);
        face.texture.animation = play;
        face.flags |= animated;
        if (binding == pipeline::TextureBinding::team)
            face.flags |= team_colour;
        else {
            face.flags &= ~team_colour;
            const auto offset = static_cast<oa_ref32>(
                i * sizeof(KingdomsModelFace) + offsetof(KingdomsModelFace, texture)
            );
            register_texture_animation(game, cache, node.faces + offset);
        }
    }
}

} // namespace

KingdomsFeatureCursor& ModelCache::cursor(oa_ref32 link) {
    auto after = models.upper_bound(link);
    if (after == models.begin())
        not_implemented("model animation link");
    return *resolve<KingdomsFeatureCursor>((--after)->second, link);
}

PreparedMesh::PreparedMesh() = default;

std::span<const KingdomsModelFace> LoadedGeometry::faces(const KingdomsModelNode& node) {
    if (node.face_count <= 0)
        return {};
    const auto count = static_cast<size_t>(node.face_count);
    return {resolve<KingdomsModelFace>(*this, node.faces, count), count};
}

uint16_t LoadedGeometry::index(const KingdomsModelFace& face, size_t corner) {
    if (corner >= static_cast<size_t>(face.index_count))
        not_implemented("model corner");
    uint16_t result{};
    const auto* bytes_at =
        resolve<uint8_t>(*this, face.vertex_indices, (corner + 1) * sizeof(result));
    std::memcpy(&result, bytes_at + corner * sizeof(result), sizeof(result));
    return result;
}

PieceHooks LoadedGeometry::pieces() noexcept {
    PieceHooks hooks{};
    hooks.context = this;
    hooks.node = [](void* context, oa_ref32 link) -> const KingdomsModelNode& {
        return *resolve<KingdomsModelNode>(*static_cast<LoadedGeometry*>(context), link);
    };
    hooks.vertices = [](void* context, oa_ref32 link) -> const KingdomsPoint* {
        return resolve<KingdomsPoint>(*static_cast<LoadedGeometry*>(context), link, 0);
    };
    hooks.name = [](void* context, oa_ref32 link) -> std::string_view {
        if (!link)
            return {};
        return resolve<char>(*static_cast<LoadedGeometry*>(context), link);
    };
    return hooks;
}

ModelPickHooks LoadedGeometry::picker(const KingdomsUnitDef& definition) noexcept {
    ModelPickHooks hooks{};
    hooks.cached_definition = &definition;
    hooks.context = this;
    hooks.node = pieces().node;
    hooks.faces = [](void* context, oa_ref32 link) -> const KingdomsModelFace* {
        auto& tree = *static_cast<LoadedGeometry*>(context);
        const auto& node = *resolve<KingdomsModelNode>(tree, tree.root);
        if (node.selection_face < 0 || node.selection_face >= node.face_count)
            not_implemented("unit selection face");
        return resolve<KingdomsModelFace>(tree, link, static_cast<uint32_t>(node.face_count));
    };
    hooks.index = [](void* context, oa_ref32 link, int32_t corner) {
        auto& tree = *static_cast<LoadedGeometry*>(context);
        const auto* indices = resolve<uint8_t>(tree, link, 4 * sizeof(uint16_t));
        uint16_t index{};
        std::memcpy(
            &index, indices + static_cast<std::size_t>(corner) * sizeof(index), sizeof(index)
        );
        return index;
    };
    hooks.vertex = [](void* context, oa_ref32 link, uint16_t index) -> const KingdomsPoint& {
        auto& tree = *static_cast<LoadedGeometry*>(context);
        return resolve<KingdomsPoint>(tree, link, index + 1u)[index];
    };
    return hooks;
}

std::optional<std::array<KingdomsPoint, 4>> LoadedGeometry::selection_corners() {
    const auto& node = *resolve<KingdomsModelNode>(*this, root);
    if (node.selection_face < 0)
        return std::nullopt;
    if (node.selection_face >= node.face_count || node.vertex_count <= 0)
        not_implemented("unit selection face");
    const auto& face = faces(node)[static_cast<size_t>(node.selection_face)];
    std::array<KingdomsPoint, 4> corners{};
    if (face.index_count < static_cast<int32_t>(corners.size()))
        not_implemented("unit selection corners");
    const auto* vertices =
        resolve<KingdomsPoint>(*this, node.vertices, static_cast<size_t>(node.vertex_count));
    for (size_t n = 0; n < corners.size(); ++n) {
        const auto vertex = index(face, n);
        if (vertex >= node.vertex_count)
            not_implemented("unit selection vertex");
        corners[n] = vertices[vertex];
    }
    return corners;
}

namespace {
/// Packs the bytes of one model file for a root slot.
/// @return the model, with no root when the bytes are not a model or the slots run out
LoadedGeometry pack_model(std::vector<uint8_t> file, std::string_view path, oa_ref32 root) {
    LoadedGeometry model{};
    const auto error = fs_relocate_object3d_tree(first_block, file, {}, &model.height);
    if (error.code != base::bytes::DecodeCode::none)
        return {};
    core::PictureAccess access{};
    access.context = file.data();
    access.resolve = [](void* context, oa_ref32 ref) {
        return static_cast<uint8_t*>(context) + (ref - first_block);
    };
    core::PackedNode node{};
    std::memcpy(&node, file.data(), sizeof node);
    const auto size = core::render_packed_node_size(node, access);
    if (size > UINT32_MAX - root)
        return {};
    model.bytes.resize(size);
    model.root = root;
    model.path = path;
    if (core::render_relocate_packed_node(model.bytes, root, node, access) != root + size)
        not_implemented("model block size");
    return model;
}

/// Returns the slot after the last model of the cache.
oa_ref32 next_root(const ModelCache& cache) {
    if (cache.models.empty())
        return first_block;
    const auto& previous = cache.models.rbegin()->second;
    return previous.root + static_cast<oa_ref32>(previous.bytes.size());
}
} // namespace

LoadedGeometry defs_load_object3d(const AssetStore& store, std::string_view path, oa_ref32 root) {
    auto data = store.read_if_present(path);
    if (!data || !root || root % sizeof(uint32_t))
        return {};
    return pack_model(std::move(data->bytes), path, root);
}

void load_source_model(const AssetStore& store, LoadedGeometry& model) {
    std::vector<uint8_t> file;
    if (model.path.empty())
        file = empty_model_file();
    else if (auto data = store.read_if_present(model.path))
        file = std::move(data->bytes);
    if (file.empty() ||
        fs_relocate_object3d_tree(first_block, file, {}, nullptr, &model.source).code !=
            base::bytes::DecodeCode::none)
        not_implemented("model file no longer readable");
}

void defs_negate_object3d_xz(LoadedGeometry& model) {
    orient(model, model.root);
}

void register_texture_animation(KingdomsGame& game, ModelCache& cache, oa_ref32 cursor) {
    if (game.anim_play_count == INT32_MAX ||
        static_cast<std::size_t>(game.anim_play_count) != cache.animations.size())
        not_implemented("model animation table");
    cache.animations.push_back(cursor);
    game.anim_play_list = playback_table;
    ++game.anim_play_count;
}

void index_model_textures(
    const KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile
) {
    if (!cache.textures.empty())
        return;
    std::vector<pipeline::TextureArchiveInput> inputs;
    for (int32_t i = 0; i < game.texture_count; ++i) {
        const auto link = files.links.at(static_cast<std::size_t>(i));
        if (link)
            inputs.push_back({"", &files.archives.at(link - 1)});
    }
    cache.texture_index = pipeline::build_texture_index(inputs, profile);
    for (const pipeline::TextureSequenceRef& entry : cache.texture_index.sequences)
        cache.textures.push_back(entry.sequence);
}

oa_ref32 add_cover_texture(ModelCache& cache, const formats::gaf::Sequence* picture) {
    if (!picture || picture->frames.empty())
        return 0;
    auto& textures = cache.textures;
    const auto named = static_cast<std::ptrdiff_t>(cache.texture_index.sequences.size());
    const auto found = std::find(textures.begin() + named, textures.end(), picture);
    const auto link = static_cast<oa_ref32>(found - textures.begin() + 1);
    if (found == textures.end())
        textures.push_back(picture);
    return link;
}

void bind_model_textures(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile,
    LoadedGeometry& model
) {
    index_model_textures(game, cache, files, profile);
    bind_faces(game, cache, cache.texture_index, model, model.root);
}

oa_ref32 load_unit_geometry(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const AssetStore& store,
    const oa::present::GameRenderProfile& profile,
    std::string_view name,
    std::string_view path
) {
    auto key = pipeline::fold_texture_name(name);
    if (const auto found = cache.names.find(key); found != cache.names.end())
        return found->second;
    const auto root = next_root(cache);
    auto model = defs_load_object3d(store, path, root);
    if (!model.root)
        return 0;
    defs_negate_object3d_xz(model);
    bind_model_textures(game, cache, files, profile, model);
    cache.models.emplace(root, std::move(model));
    cache.names.emplace(std::move(key), root);
    return root;
}

oa_ref32 empty_unit_geometry(
    KingdomsGame& game,
    ModelCache& cache,
    const TextureFiles& files,
    const oa::present::GameRenderProfile& profile,
    std::string_view name
) {
    auto key = pipeline::fold_texture_name(name);
    if (const auto found = cache.names.find(key); found != cache.names.end())
        return found->second;
    const auto root = next_root(cache);
    auto model = pack_model(empty_model_file(), {}, root);
    if (!model.root)
        not_implemented("empty model");
    defs_negate_object3d_xz(model);
    bind_model_textures(game, cache, files, profile, model);
    cache.models.emplace(root, std::move(model));
    cache.names.emplace(std::move(key), root);
    return root;
}

std::span<const oa::present::scene::FacePicture> face_pictures(ModelCache& cache, oa_ref32 link) {
    if (const auto found = cache.pictures.find(link); found != cache.pictures.end())
        return found->second;
    std::vector<oa::present::scene::FacePicture> pictures;
    for (const auto& cel : cache.textures.at(link - 1)->frames) {
        const bool plain =
            cel.layers.empty() && cel.pixels.size() == std::size_t(cel.width) * cel.height;
        pictures.push_back({plain ? cel.pixels.data() : nullptr, cel.width, cel.height});
    }
    return cache.pictures.emplace(link, std::move(pictures)).first->second;
}

void sync_mesh_cursors(ModelCache& cache) {
    for (auto& [root, geometry] : cache.models) {
        for (auto& texture : geometry.mesh.running) {
            const auto play = *resolve<KingdomsFeatureCursor>(geometry, texture.link);
            const auto* sequence = play.sequence ? cache.textures.at(play.sequence - 1) : nullptr;
            texture.cursor = {play.frame, play.remaining, play.repeat, sequence};
        }
    }
}

int32_t render_max_piece_extent(const ModelCache& cache, oa_ref32 root) {
    return root ? cache.models.at(root).height : 0;
}

} // namespace oa::kingdoms::present::model
