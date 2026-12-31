// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/data/defs_effects/animations.hpp"
#include "oa/kingdoms/present/scene/render_profile.hpp"
#include "oa/present/gpu_world/model_meshes.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "oa/test/game_data.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace {
using namespace oa::kingdoms;
namespace model = oa::kingdoms::present::model;
using Bytes = std::vector<uint8_t>;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/model_cache_test.txt"};

enum UnitGeometryBuffer : int8_t { unit_geometry_packed, unit_geometry_source, unit_geometry_film, unit_geometry_plays, unit_geometry_archive, unit_geometry_table, unit_geometry_key, unit_geometry_lookup, unit_geometry_node, unit_geometry_key_copy, unit_geometry_game };

struct UnitGeometryCase {
    oa::test::Ref model{};
    uint32_t source_words[102]{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    oa::test::Ref film_picture{};
    uint16_t film_duration{};
    uint16_t archive_count{};
    oa::test::Ref archive_sequence{};
    oa::test::Ref table_second{};
    uint8_t key_text[5]{};
    oa::test::Ref lookup_record{};
    oa::test::Ref lookup_insert{};
    oa::test::Ref node_root{};
    int32_t game_count{};
    oa::test::Ref game_refs{};
    oa::test::Ref active{};
    oa::test::Ref end{};
    oa::test::Ref result{};
    /// Index into unit_geometry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into unit_geometry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum UnitGeometryCalled : uint8_t { unit_geometry_calls_make_key, unit_geometry_calls_drop_key, unit_geometry_calls_locate, unit_geometry_calls_compare, unit_geometry_calls_insert, unit_geometry_calls_iterator, unit_geometry_calls_read, unit_geometry_calls_reserve, unit_geometry_calls_release, unit_geometry_calls_grow };

inline const auto& unit_geometry_cases = reference_file.cases<UnitGeometryCase, 8>("unit_geometry");
inline const auto& unit_geometry_changes = reference_file.changes<1375>("unit_geometry");
inline const auto& unit_geometry_calls = reference_file.calls<UnitGeometryCalled, 3, 68>("unit_geometry");

enum PieceExtentBuffer : int8_t { piece_extent_tree };

struct PieceExtentCase {
    oa::test::Ref root{};
    int32_t tree_origin0[3]{};
    int32_t tree_count0{};
    oa::test::Ref tree_point0{};
    int32_t tree_origin1[3]{};
    int32_t tree_count1{};
    oa::test::Ref tree_point1{};
    int32_t tree_origin2[3]{};
    int32_t tree_count2{};
    oa::test::Ref tree_point2{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    int32_t tree_xyz[27]{};
    int32_t result{};
};

inline const auto& piece_extent_cases = reference_file.cases<PieceExtentCase, 8>("piece_extent");

enum OrientModelBuffer : int8_t { orient_model_tree };

struct OrientModelCase {
    oa::test::Ref root{};
    int32_t tree_origin0[3]{};
    int32_t tree_count0{};
    oa::test::Ref tree_point0{};
    int32_t tree_origin1[3]{};
    int32_t tree_count1{};
    oa::test::Ref tree_point1{};
    int32_t tree_origin2[3]{};
    int32_t tree_count2{};
    oa::test::Ref tree_point2{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    int32_t tree_xyz[27]{};
    /// Index into orient_model_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& orient_model_cases = reference_file.cases<OrientModelCase, 4>("orient_model");
inline const auto& orient_model_changes = reference_file.changes<107>("orient_model");

enum PackGeometryBuffer : int8_t { pack_geometry_packed, pack_geometry_file, pack_geometry_key };

struct PackGeometryCase {
    oa::test::Ref path{};
    uint32_t file_words[15]{};
    oa::test::Ref result{};
    /// Index into pack_geometry_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into pack_geometry_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PackGeometryCalled : uint8_t { pack_geometry_calls_read, pack_geometry_calls_reserve, pack_geometry_calls_release };

inline const auto& pack_geometry_cases = reference_file.cases<PackGeometryCase, 2>("pack_geometry");
inline const auto& pack_geometry_changes = reference_file.changes<28>("pack_geometry");
inline const auto& pack_geometry_calls = reference_file.calls<PackGeometryCalled, 2, 4>("pack_geometry");

enum TextureNameBuffer : int8_t { texture_name_archive, texture_name_film, texture_name_text };

struct TextureNameCase {
    oa::test::Ref file{};
    oa::test::Ref name{};
    uint16_t archive_count{};
    oa::test::Ref archive_sequence{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    oa::test::Ref film_picture{};
    uint16_t film_duration{};
    uint8_t text_name[16]{};
    oa::test::Ref result{};
};

inline const auto& texture_name_cases = reference_file.cases<TextureNameCase, 6>("texture_name");

enum AddTextureBuffer : int8_t { add_texture_cursor, add_texture_plays, add_texture_game };

struct AddTextureCase {
    oa::test::Ref entry{};
    uint32_t cursor_slot{};
    int32_t game_count{};
    oa::test::Ref game_refs{};
    int32_t game_size{};
    oa::test::Ref game_list{};
    oa::test::Ref active{};
    /// Index into add_texture_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into add_texture_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AddTextureCalled : uint8_t { add_texture_calls_grow };

inline const auto& add_texture_cases = reference_file.cases<AddTextureCase, 3>("add_texture");
inline const auto& add_texture_changes = reference_file.changes<11>("add_texture");
inline const auto& add_texture_calls = reference_file.calls<AddTextureCalled, 3, 3>("add_texture");

enum BindTexturesBuffer : int8_t { bind_textures_tree, bind_textures_film, bind_textures_archive, bind_textures_table, bind_textures_plays, bind_textures_game };

struct BindTexturesCase {
    oa::test::Ref root{};
    uint32_t unused{};
    int32_t tree_size{};
    oa::test::Ref tree_face{};
    oa::test::Ref tree_texture{};
    uint32_t tree_flags{};
    uint8_t tree_label[16]{};
    uint16_t film_length{};
    uint16_t film_repeat{};
    uint8_t film_name[16]{};
    oa::test::Ref film_picture{};
    uint16_t film_duration{};
    uint16_t archive_count{};
    oa::test::Ref archive_sequence{};
    oa::test::Ref table_link{};
    int32_t game_count{};
    oa::test::Ref game_refs{};
    int32_t game_size{};
    oa::test::Ref game_list{};
    oa::test::Ref active{};
    /// Index into bind_textures_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into bind_textures_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BindTexturesCalled : uint8_t { bind_textures_calls_grow };

inline const auto& bind_textures_cases = reference_file.cases<BindTexturesCase, 6>("bind_textures");
inline const auto& bind_textures_changes = reference_file.changes<54>("bind_textures");
inline const auto& bind_textures_calls = reference_file.calls<BindTexturesCalled, 3, 3>("bind_textures");

// clang-format on

constexpr oa_ref32 first = 0x38001000;
constexpr oa_ref32 page = 256;
constexpr char path[] = "objects3d\\UnIt.3DO";

/// Mounts just the file supplied by this case.
void mount(oa::AssetStore& store, Bytes bytes) {
    oa::MutatorLayerSpec layer;
    layer.label = "Geometry";
    auto& entry = layer.entries.emplace_back();
    entry.owner = "models";
    entry.path = "objects3d/UnIt.3DO";
    entry.kind = oa::MutatorSourceKind::contents;
    entry.contents = std::make_shared<const Bytes>(std::move(bytes));
    OA_CHECK(store.mount_mutator_layer(std::move(layer)));
}

/// Copies all words of an input file into the model reader's byte buffer.
template <std::size_t N>
Bytes file_bytes(const uint32_t (&words)[N]) {
    Bytes bytes(sizeof words);
    std::memcpy(bytes.data(), words, sizeof words);
    return bytes;
}

/// Uses the same three separate pieces for height and orientation.
template <class Case>
Bytes tree(const Case& c, oa_ref32 base) {
    Bytes result(264);
    const int32_t* origins[] = {c.tree_origin0, c.tree_origin1, c.tree_origin2};
    const int32_t counts[] = {c.tree_count0, c.tree_count1, c.tree_count2};
    const auto point = std::array{c.tree_point0, c.tree_point1, c.tree_point2};
    for (std::size_t i = 0; i < 3; ++i) {
        KingdomsModelNode node{};
        node.version_signature = 1;
        node.selection_face = -1;
        node.vertex_count = counts[i];
        node.offset = {origins[i][0], origins[i][1], origins[i][2]};
        node.vertices = base + static_cast<oa_ref32>(point[i].offset);
        if (!i) {
            if (c.tree_sibling.buffer >= 0)
                node.sibling = base + static_cast<oa_ref32>(c.tree_sibling.offset);
            if (c.tree_child.buffer >= 0)
                node.child = base + static_cast<oa_ref32>(c.tree_child.offset);
        }
        std::memcpy(result.data() + i * sizeof node, &node, sizeof node);
    }
    std::memcpy(result.data() + 156, c.tree_xyz, sizeof c.tree_xyz);
    return result;
}

/// Verifies all coordinates, including carry bytes, in the original block.
void geometry_checks() {
    for (const auto& c : orient_model_cases) {
        model::LoadedGeometry geometry{first, 0, tree(c, first)};
        auto expected = geometry.bytes;
        for (const auto& change :
             std::span{orient_model_changes}.subspan(c.first_change, c.change_count))
            expected.at(change.offset) = change.value;
        model::defs_negate_object3d_xz(geometry);
        OA_CHECK(geometry.bytes == expected);
    }
    for (const auto& c : piece_extent_cases) {
        auto raw = tree(c, 0);
        model::ModelCache cache;
        auto& geometry = cache.models[first];
        const auto error = model::fs_relocate_object3d_tree(first, raw, {}, &geometry.height);
        OA_CHECK(error.code == oa::base::bytes::DecodeCode::none);
        OA_CHECK(model::render_max_piece_extent(cache, first) == c.result);
    }
    for (const auto& c : pack_geometry_cases) {
        oa::AssetStore store("empty-model-folder");
        const auto calls = std::span{pack_geometry_calls}.subspan(c.first_call, c.call_count);
        OA_CHECK(calls.front().called == pack_geometry_calls_read);
        auto raw = file_bytes(c.file_words);
        if (calls.front().result.buffer == pack_geometry_file)
            mount(store, raw);
        const auto geometry = model::defs_load_object3d(store, path, first);
        OA_CHECK(geometry.root == (c.result.buffer == pack_geometry_packed ? first : 0u));
        if (!geometry.root)
            continue;
        OA_CHECK(
            calls.size() == 3 && calls[1].called == pack_geometry_calls_reserve &&
            calls[2].called == pack_geometry_calls_release
        );
        Bytes packed(static_cast<std::size_t>(calls[1].arguments[1].offset));
        auto expected = raw;
        for (const auto& change :
             std::span{pack_geometry_changes}.subspan(c.first_change, c.change_count))
            (change.buffer == pack_geometry_packed ? packed : expected).at(change.offset) =
                change.value;
        OA_CHECK(geometry.bytes == packed);
        OA_CHECK(
            model::fs_relocate_object3d_tree(first + page, raw).code ==
            oa::base::bytes::DecodeCode::none
        );
        OA_CHECK(raw == expected);
    }
}

/// Supplies the sequence, its first frame and the file's ordinal.
template <class Case>
model::TextureFiles textures(const Case& c, int32_t count) {
    model::TextureFiles files;
    if (count <= 0)
        return files;
    files.links.resize(static_cast<std::size_t>(count));
    files.links.back() = 1;
    auto& archive = files.archives.emplace_back();
    archive.header_sequence_count = static_cast<int16_t>(c.archive_count);
    auto& sequence = archive.sequences.emplace_back();
    sequence.name = reinterpret_cast<const char*>(c.film_name);
    sequence.repeat_flags = c.film_repeat;
    sequence.frames.resize(c.film_length);
    sequence.frames.front().duration = c.film_duration;
    return files;
}

/// Converts the recorded file links to the cache's distinct one-based slots.
void texture_slots(KingdomsModelFace& face, oa_ref32 film) {
    if (face.texture.source.name_or_picture == film + 128)
        face.texture.source.name_or_picture = 1;
    else if (static_cast<uint32_t>(face.texture.source.word_before_flags) == film)
        face.texture.source.word_before_flags = 1;
}

/// Checks every game byte and the order of the playback links.
void check_plays(
    const KingdomsGame& game,
    const model::ModelCache& cache,
    KingdomsGame& expected,
    oa_ref32 table,
    const std::array<oa_ref32, 3>& entries,
    oa_ref32 root
) {
    if (expected.anim_play_list) {
        OA_CHECK(expected.anim_play_list == table);
        expected.anim_play_list = 1;
    }
    OA_CHECK(std::memcmp(&game, &expected, sizeof game) == 0);
    OA_CHECK(cache.animations.size() == static_cast<std::size_t>(expected.anim_play_count));
    for (std::size_t i = 0; i < cache.animations.size(); ++i)
        OA_CHECK(cache.animations[i] == (entries.at(i) ? entries.at(i) - first + root : 0));
}

/// Checks direct registration with empty and occupied tables.
void check_registration(const AddTextureCase& c) {
    auto game = std::make_unique<KingdomsGame>();
    game->anim_play_count = c.game_size;
    game->anim_play_list = c.game_size ? 1 : 0;
    auto expected = std::make_unique<KingdomsGame>(*game);
    if (c.game_size)
        expected->anim_play_list = first + page;
    std::array<oa_ref32, 3> entries{};
    for (const auto& change :
         std::span{add_texture_changes}.subspan(c.first_change, c.change_count)) {
        auto* bytes = change.buffer == add_texture_game
                          ? reinterpret_cast<uint8_t*>(expected.get())
                          : reinterpret_cast<uint8_t*>(entries.data());
        bytes[change.offset] = change.value;
    }
    model::ModelCache cache;
    cache.animations.resize(static_cast<std::size_t>(c.game_size));
    model::register_texture_animation(*game, cache, first);
    const auto& grow = add_texture_calls[c.first_call];
    OA_CHECK(c.call_count == 1 && grow.called == add_texture_calls_grow);
    OA_CHECK(grow.arguments[2].offset == game->anim_play_count * 4);
    check_plays(*game, cache, *expected, first + page, entries, first);
}

/// Resolves a face without going through the file reader.
void check_binding(const BindTexturesCase& c) {
    const present::scene::KingdomsRenderProfile profile;
    auto game = std::make_unique<KingdomsGame>();
    game->texture_count = c.game_count;
    auto expected = std::make_unique<KingdomsGame>(*game);
    const auto files = textures(c, c.game_count);
    model::ModelCache cache;
    model::LoadedGeometry geometry{first, 0, Bytes(128)};
    KingdomsModelNode node{};
    node.face_count = c.tree_size;
    node.faces = first + static_cast<oa_ref32>(c.tree_face.offset);
    KingdomsModelFace face{};
    face.texture.source.name_or_picture = first + static_cast<oa_ref32>(c.tree_texture.offset);
    face.flags = c.tree_flags;
    std::memcpy(geometry.bytes.data(), &node, sizeof node);
    std::memcpy(geometry.bytes.data() + sizeof node, &face, sizeof face);
    std::memcpy(geometry.bytes.data() + 84, c.tree_label, sizeof c.tree_label);
    auto packed = geometry.bytes;
    std::array<oa_ref32, 3> entries{};
    for (const auto& change :
         std::span{bind_textures_changes}.subspan(c.first_change, c.change_count)) {
        auto* bytes =
            change.buffer == bind_textures_game   ? reinterpret_cast<uint8_t*>(expected.get())
            : change.buffer == bind_textures_tree ? packed.data()
                                                  : reinterpret_cast<uint8_t*>(entries.data());
        bytes[change.offset] = change.value;
    }
    std::memcpy(&face, packed.data() + sizeof node, sizeof face);
    texture_slots(face, first + page);
    std::memcpy(packed.data() + sizeof node, &face, sizeof face);
    model::bind_model_textures(*game, cache, files, profile.rules, geometry);
    OA_CHECK(geometry.bytes == packed);
    OA_CHECK(cache.animations.size() == c.call_count);
    for (const auto& call : std::span{bind_textures_calls}.subspan(c.first_call, c.call_count))
        OA_CHECK(call.called == bind_textures_calls_grow && call.arguments[2].offset == 4);
    check_plays(*game, cache, *expected, first + 4 * page, entries, first);
}

/// Replaces byte links to the recorded model and file with the cache's own slots.
void relocate(Bytes& block, oa_ref32 at, oa_ref32 root) {
    const auto link = [root](oa_ref32 value) { return value ? value - first + root : 0u; };
    KingdomsModelNode node{};
    std::memcpy(&node, block.data() + at, sizeof node);
    if (node.sibling)
        relocate(block, node.sibling - first, root);
    if (node.child)
        relocate(block, node.child - first, root);
    for (int32_t i = 0; i < node.face_count; ++i) {
        KingdomsModelFace face{};
        auto* place = block.data() + (node.faces - first) + static_cast<uint32_t>(i) * sizeof face;
        std::memcpy(&face, place, sizeof face);
        face.vertex_indices = link(face.vertex_indices);
        face.corner_words = link(face.corner_words);
        auto& source = face.texture.source;
        if (source.name_or_picture >= first && source.name_or_picture < first + block.size())
            source.name_or_picture = link(source.name_or_picture);
        texture_slots(face, first + 4 * page);
        std::memcpy(place, &face, sizeof face);
    }
    node.name = link(node.name);
    node.secondary_string = link(node.secondary_string);
    node.vertices = link(node.vertices);
    node.faces = link(node.faces);
    node.sibling = link(node.sibling);
    node.child = link(node.child);
    std::memcpy(block.data() + at, &node, sizeof node);
}

/// Runs the complete lookup from an empty cache or an existing name.
void compare(const UnitGeometryCase& c) {
    const present::scene::KingdomsRenderProfile profile;
    oa::AssetStore store("empty-model-folder");
    auto raw = file_bytes(c.source_words);
    auto source = raw;
    const auto files = textures(c, c.game_count);
    auto game = std::make_unique<KingdomsGame>();
    game->texture_count = c.game_count;
    auto expected = std::make_unique<KingdomsGame>(*game);
    model::ModelCache cache;
    const auto calls = std::span{unit_geometry_calls}.subspan(c.first_call, c.call_count);
    const bool hit = c.lookup_record.buffer == unit_geometry_node;
    OA_CHECK(calls.front().called == unit_geometry_calls_make_key);
    OA_CHECK(calls[1].called == unit_geometry_calls_locate);
    OA_CHECK(calls.back().called == unit_geometry_calls_drop_key);
    Bytes packed;
    if (hit) {
        OA_CHECK(calls.size() == 4 && calls[2].called == unit_geometry_calls_compare);
        cache.names.emplace("unit", first);
    } else {
        OA_CHECK(
            calls[2].called == unit_geometry_calls_read &&
            calls[2].result.buffer == unit_geometry_source
        );
        OA_CHECK(
            calls[3].called == unit_geometry_calls_reserve &&
            calls[3].result.buffer == unit_geometry_packed
        );
        OA_CHECK(calls[4].called == unit_geometry_calls_release);
        OA_CHECK(calls[calls.size() - 3].called == unit_geometry_calls_insert);
        OA_CHECK(calls[calls.size() - 2].called == unit_geometry_calls_iterator);
        packed.resize(static_cast<std::size_t>(calls[3].arguments[1].offset));
        mount(store, raw);
    }
    std::array<oa_ref32, 3> entries{};
    std::array<char, 40> key{};
    oa_ref32 result = hit ? first : 0;
    for (const auto& change :
         std::span{unit_geometry_changes}.subspan(c.first_change, c.change_count)) {
        switch (change.buffer) {
        case unit_geometry_packed:
            packed.at(change.offset) = change.value;
            break;
        case unit_geometry_source:
            source.at(change.offset) = change.value;
            break;
        case unit_geometry_game:
            reinterpret_cast<uint8_t*>(expected.get())[change.offset] = change.value;
            break;
        case unit_geometry_plays:
            reinterpret_cast<uint8_t*>(entries.data())[change.offset] = change.value;
            break;
        case unit_geometry_node:
            reinterpret_cast<uint8_t*>(&result)[change.offset - 28] = change.value;
            break;
        case unit_geometry_key_copy:
            key.at(change.offset) = static_cast<char>(change.value);
            break;
        default:
            OA_CHECK(false);
        }
    }
    const auto name = reinterpret_cast<const char*>(c.key_text);
    const auto root =
        model::load_unit_geometry(*game, cache, files, store, profile.rules, name, path);
    OA_CHECK(c.result.buffer == unit_geometry_packed && result == first && root);
    OA_CHECK(cache.names.size() == 1 && cache.names.at(key.data() + 1) == root);
    check_plays(*game, cache, *expected, first + 5 * page, entries, root);
    if (hit) {
        OA_CHECK(root == result && cache.models.empty());
        return;
    }
    OA_CHECK(
        model::fs_relocate_object3d_tree(first + 2 * page, raw).code ==
        oa::base::bytes::DecodeCode::none
    );
    OA_CHECK(raw == source);
    OA_CHECK(calls.size() == 8 + cache.animations.size());
    for (std::size_t i = 0; i < cache.animations.size(); ++i) {
        const auto& grow = calls[5 + i];
        OA_CHECK(
            grow.called == unit_geometry_calls_grow && grow.result.buffer == unit_geometry_plays
        );
        OA_CHECK(grow.arguments[2].offset == static_cast<int64_t>((i + 1) * sizeof(oa_ref32)));
    }
    relocate(packed, 0, root);
    auto& model_data = cache.models.at(root);
    OA_CHECK(model_data.bytes == packed);
    for (const auto link : cache.animations) {
        const auto& cursor = cache.cursor(link);
        OA_CHECK(
            reinterpret_cast<const uint8_t*>(&cursor) == model_data.bytes.data() + (link - root)
        );
        OA_CHECK(cursor.sequence == 1);
    }
    OA_CHECK(
        model::load_unit_geometry(
            *game, cache, files, store, profile.rules, "UNIT", "missing.3do"
        ) == root
    );
    OA_CHECK(cache.models.size() == 1);
    const auto hooks = model_data.pieces();
    const auto& node = hooks.node(hooks.context, root);
    OA_CHECK(hooks.name(hooks.context, node.name) == "base");
    const auto live = model::render_alloc_model_object_state(1, root, 0, hooks);
    OA_CHECK(live->pieces.front().model == root);
    OA_CHECK(
        std::memcmp(
            live->points.at(1).get(),
            hooks.vertices(hooks.context, node.vertices),
            sizeof(KingdomsPoint) * 3
        ) == 0
    );
}

/// A name whose file cannot be read gets one piece with nothing to draw, kept under that name.
void empty_piece() {
    oa::AssetStore store("empty-model-folder");
    auto game = std::make_unique<KingdomsGame>();
    const present::scene::KingdomsRenderProfile profile;
    const model::TextureFiles files;
    model::ModelCache cache;
    const auto root = model::empty_unit_geometry(*game, cache, files, profile.rules, "GONE");
    OA_CHECK(root && model::render_max_piece_extent(cache, root) == 0);
    OA_CHECK(
        model::load_unit_geometry(
            *game, cache, files, store, profile.rules, "gone", "objects3d/gone.3do"
        ) == root
    );
    auto& geometry = cache.models.at(root);
    const auto hooks = geometry.pieces();
    const auto& node = hooks.node(hooks.context, root);
    OA_CHECK(!node.vertex_count && hooks.name(hooks.context, node.name) == "base");
    OA_CHECK(!geometry.selection_corners());
    OA_CHECK(model::render_alloc_model_object_state(1, root, 0, hooks)->pieces.size() == 1);
    model::load_source_model(store, geometry);
    model::prepare_mesh_model(cache, root);
    OA_CHECK(geometry.source.model->objects.size() == 1);
}

/// Keeps both models and their live pieces valid in the same match.
void installed() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("unit geometry"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    const present::scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    model::ModelCache cache;
    for (const std::string name : {"araking", "tarnecro"}) {
        const auto file = "objects3d/" + name + ".3do";
        const auto root =
            model::load_unit_geometry(*game, cache, files, store, profile.rules, name, file);
        OA_CHECK(root && model::render_max_piece_extent(cache, root) > 0);
        OA_CHECK(
            model::load_unit_geometry(*game, cache, files, store, profile.rules, name, file) == root
        );
    }
    OA_CHECK(cache.models.size() == 2);
    for (auto& [root, geometry] : cache.models) {
        const auto hooks = geometry.pieces();
        const auto live = model::render_alloc_model_object_state(1, root, 0, hooks);
        OA_CHECK(!live->pieces.empty());
        OA_CHECK(live->pieces.size() == live->points.size());
        for (const auto& piece : live->pieces) {
            const auto& node = hooks.node(hooks.context, piece.model);
            OA_CHECK(node.name && !hooks.name(hooks.context, node.name).empty());
        }
    }
}

/// Counts the outlines of the installed models with fewer corners than four.
struct Outlines {
    uint32_t triangles{};       ///< on three corners, with a texture's name
    uint32_t triangle_models{}; ///< models with one
    uint32_t plain{};           ///< of them, those the game ships no texture for
    uint32_t edges{};           ///< of one colour, on two corners
    uint32_t edge_models{};     ///< models with one
};

/// Holds a prepared model against the packed tree the software painter reads.
void compare_prepared(
    model::LoadedGeometry& geometry, const oa::present::ModelPolicy& policy, Outlines& outlines
) {
    namespace scene = oa::present::scene;
    const auto& source = *geometry.source.model;
    const auto hooks = geometry.pieces();
    OA_CHECK(geometry.mesh.object_of.size() == source.objects.size());
    uint32_t triangles = 0, plain = 0, edges = 0;
    for (const auto& [link, index] : geometry.mesh.object_of) {
        const auto& node = hooks.node(hooks.context, link);
        const auto& object = source.objects.at(index);
        const auto& prepared = geometry.mesh.objects.at(index);
        OA_CHECK(object.name == hooks.name(hooks.context, node.name));
        OA_CHECK(object.vertices.size() == static_cast<size_t>(node.vertex_count));
        const auto* points = hooks.vertices(hooks.context, node.vertices);
        for (size_t i = 0; i < object.vertices.size(); ++i) {
            const auto& at = object.vertices[i];
            OA_CHECK(points[i].x == -at.x && points[i].y == at.y && points[i].z == -at.z);
        }
        const auto packed = geometry.faces(node);
        OA_CHECK(packed.size() == prepared.faces.size());
        OA_CHECK(packed.size() == object.primitives.size());
        OA_CHECK(prepared.skips_first == (node.selection_face != -1 && !packed.empty()));
        std::vector<bool> named(packed.size());
        for (size_t i = 0; i < packed.size() && i < prepared.faces.size(); ++i) {
            const auto& face = prepared.faces[i];
            OA_CHECK(!named.at(face.primitive));
            named.at(face.primitive) = true;
            const auto& corners = object.primitives.at(face.primitive).vertex_indices;
            OA_CHECK(corners.size() == static_cast<size_t>(packed[i].index_count));
            for (size_t corner = 0; corner < corners.size(); ++corner)
                OA_CHECK(corners[corner] == geometry.index(packed[i], corner));
            const bool coloured = (packed[i].flags & scene::face_colored) != 0;
            OA_CHECK(((face.flags & scene::face_colored) != 0) == coloured);
            if (i == 0 && prepared.skips_first)
                continue;
            if (corners.size() == 3 && !object.primitives.at(face.primitive).texture_name.empty())
                ++(coloured ? plain : triangles);
            edges += coloured && corners.size() < 3;
        }
    }
    outlines.triangles += triangles + plain;
    outlines.triangle_models += triangles + plain != 0;
    outlines.plain += plain;
    outlines.edges += edges;
    outlines.edge_models += edges != 0;

    namespace gpu = oa::present::gpu_world;
    gpu::ModelMesh built;
    const auto error =
        gpu::build_model_mesh(source, geometry.mesh.model, oa::Palette{}, 1, built, policy);
    if (error.message)
        std::cerr << error.message << '\n';
    OA_CHECK(!error.message);
    OA_CHECK(built.dropped_invisible_primitives == 0);
    OA_CHECK(built.dropped_short_primitives == edges);
    OA_CHECK(built.dropped_textured_primitives == 0);
}

/// Every model of the game can be recorded: the decoded model and its
/// prepared faces say what the packed tree says, and a running texture's
/// frame follows the match's.
void every_model() {
    oa::AssetStore store(oa::test::require_kingdoms_game_directory("installed models"));
    store.discover(oa::kingdoms_discovery_plan());
    auto game = std::make_unique<KingdomsGame>();
    const present::scene::KingdomsRenderProfile profile;
    model::TextureFiles files;
    model::render_load_logo_textures(*game, files, store);
    model::ModelCache cache;
    Outlines outlines;
    size_t running = 0;
    for (const auto& entry : store.find("objects3d/*.3do")) {
        const auto file = "objects3d/" + entry.name;
        const auto root =
            model::load_unit_geometry(*game, cache, files, store, profile.rules, entry.name, file);
        OA_CHECK(root);
        if (!root)
            continue;
        auto& geometry = cache.models.at(root);
        model::load_source_model(store, geometry);
        model::prepare_mesh_model(cache, root);
        compare_prepared(geometry, profile.rules.model, outlines);
        for (const auto& texture : geometry.mesh.running) {
            auto& live = cache.cursor(texture.link);
            OA_CHECK(texture.cursor.frame_index == live.frame);
            ++live.frame;
            OA_CHECK(texture.cursor.frame_index != live.frame);
            model::sync_mesh_cursors(cache);
            OA_CHECK(texture.cursor.frame_index == live.frame);
            ++running;
        }
    }
    OA_CHECK(cache.models.size() == 447);
    OA_CHECK(running != 0);
    // The shared mesh fills a textured triangle, as Software does. Neither
    // draws a model's two-corner faces.
    OA_CHECK(outlines.triangles == 3913 && outlines.triangle_models == 342);
    OA_CHECK(outlines.plain == 47);
    OA_CHECK(outlines.edges == 1342 && outlines.edge_models == 229);
}

/// Face indices need not follow vertex order or start on a word boundary.
void selection_checks() {
    model::LoadedGeometry geometry{};
    geometry.root = 88;
    auto append = [&](const auto& record) {
        const auto link = geometry.root + static_cast<oa_ref32>(geometry.bytes.size());
        const auto* bytes = reinterpret_cast<const uint8_t*>(&record);
        geometry.bytes.insert(geometry.bytes.end(), bytes, bytes + sizeof(record));
        return link;
    };
    KingdomsModelNode node{};
    node.selection_face = -1;
    append(node);
    OA_CHECK(!geometry.selection_corners());
    node.selection_face = 1;
    node.vertex_count = 4;
    node.face_count = 2;
    node.vertices =
        append(std::array<KingdomsPoint, 4>{{{1, 2, 3}, {4, 5, 6}, {7, 8, 9}, {10, 11, 12}}});
    append(uint8_t{0});
    KingdomsModelFace face{};
    face.index_count = 4;
    face.vertex_indices = append(std::array<uint16_t, 4>{2, 1, 3, 0});
    node.faces = append(std::array<KingdomsModelFace, 2>{{{}, face}});
    std::memcpy(geometry.bytes.data(), &node, sizeof(node));
    const auto corners = geometry.selection_corners();
    OA_CHECK(
        corners && (*corners)[0].x == 7 && (*corners)[1].y == 5 && (*corners)[2].z == 12 &&
        (*corners)[3].x == 1
    );
}

} // namespace

int main(int argc, char** argv) {
    if (oa::test::game_data_requested(argc, argv)) {
        installed();
        every_model();
    } else {
        selection_checks();
        geometry_checks();
        empty_piece();
        for (const auto& c : texture_name_cases) {
            const auto files = textures(c, 1);
            const auto name = reinterpret_cast<const char*>(c.text_name);
            const auto found =
                data::defs_effects::defs_find_animation(files.archives.front(), 1, name);
            OA_CHECK(found == (c.result.buffer == texture_name_film ? 1u : 0u));
        }
        for (const auto& c : add_texture_cases)
            check_registration(c);
        for (const auto& c : bind_textures_cases)
            check_binding(c);
        for (const auto& c : unit_geometry_cases)
            compare(c);
    }
    return oa::test::check_exit_status();
}
