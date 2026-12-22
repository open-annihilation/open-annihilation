// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/geometry.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/present/model/faces.hpp"

#include <array>
#include <bit>
#include <numeric>
#include <utility>
#include <vector>

namespace oa::kingdoms::present::model {
namespace {

/// Writes a node or face to its checked position in the little-endian model.
template <class Record>
void store_record(uint8_t* destination, const Record& record) {
    using Words = std::array<uint32_t, sizeof(Record) / sizeof(uint32_t)>;
    for (const auto word : std::bit_cast<Words>(record)) {
        base::bytes::store_le32(destination, word);
        destination += sizeof(word);
    }
}

} // namespace

base::bytes::DecodeError fs_relocate_object3d_tree(
    oa_ref32 base,
    std::span<uint8_t> file,
    const GeometryHooks& hooks,
    int32_t* height,
    SourceModel* source_model
) {
    namespace model_file = formats::objects3d;
    std::vector<model_file::ObjectOffsets> offsets;
    auto tree = model_file::load_3do(std::as_bytes(file), &offsets);
    if (!tree.ok())
        return tree.error;

    if (height) {
        const auto maximum = model_file::maximum_height_fixed(*tree.value);
        if (!maximum.ok())
            return maximum.error;
        *height = *maximum.value;
    }

    const auto optional = [base](uint32_t at) { return at ? base + at : 0u; };
    const auto link = [&](uint32_t index) {
        return index == model_file::kNoObject ? 0u : base + offsets[index].header;
    };

    // The reader numbers a piece, its child tree and its sibling tree.
    // Reversing that order finishes the sibling tree first at every level.
    std::vector<KingdomsModelFace> faces;
    std::vector<std::vector<uint32_t>> order(source_model ? tree.value->objects.size() : 0);
    const auto& objects = tree.value->objects;
    for (auto index = objects.size(); index > 0;) {
        --index;
        const auto& piece = objects[index];
        const auto& at = offsets[index];
        const auto& origin = piece.offset_from_parent;
        KingdomsModelNode node{
            piece.version_signature,
            static_cast<int32_t>(piece.vertices.size()),
            static_cast<int32_t>(piece.primitives.size()),
            piece.selection_primitive,
            {origin.x, origin.y, origin.z},
            optional(at.name),
            optional(at.secondary_string),
            base + at.vertices,
            base + at.primitives,
            link(piece.next_sibling),
            link(piece.first_child)
        };
        faces.clear();
        for (std::size_t i = 0; i < piece.primitives.size(); ++i) {
            const auto& source = piece.primitives[i];
            const auto& data = at.faces[i];
            KingdomsModelFace face{};
            face.colour_index = source.color_index;
            face.index_count = static_cast<int32_t>(source.vertex_indices.size());
            face.corner_words = optional(data.corner_words);
            face.vertex_indices = base + data.vertex_indices;
            face.texture.source = {
                optional(data.texture_name),
                source.word_after_texture_name,
                source.word_before_is_colored
            };
            face.flags = static_cast<uint32_t>(source.is_colored);
            faces.push_back(face);
        }
        std::span<uint32_t> places;
        if (source_model) {
            order[index].resize(faces.size());
            std::iota(order[index].begin(), order[index].end(), 0u);
            places = order[index];
        }
        if (hooks.render_sort_piece_faces)
            hooks.render_sort_piece_faces(hooks.context, base + at.header, node, faces);
        else
            render_sort_piece_faces(node, faces, piece, places);
        store_record(file.data() + at.header, node);
        auto* target = file.data() + at.primitives;
        for (const auto& face : faces) {
            store_record(target, face);
            target += sizeof(face);
        }
    }
    if (source_model) {
        source_model->model = std::make_shared<const model_file::Model>(std::move(*tree.value));
        source_model->order = std::move(order);
    }
    return {};
}

std::span<const std::string_view> geometry_not_implemented() noexcept {
    return {};
}

} // namespace oa::kingdoms::present::model
