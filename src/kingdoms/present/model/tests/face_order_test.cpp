// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/faces.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <span>

namespace {
namespace model = oa::kingdoms::present::model;
namespace objects = oa::formats::objects3d;
using oa::kingdoms::KingdomsModelFace;
using oa::kingdoms::KingdomsModelNode;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/face_order_test.txt"};

enum MeanHeightBuffer : int8_t { mean_height_nodes, mean_height_faces, mean_height_points, mean_height_words };

struct MeanHeightCase {
    oa::test::Ref node{};
    oa::test::Ref face{};
    oa::test::Ref nodes_vertices{};
    int32_t faces_count{};
    oa::test::Ref faces_indices{};
    int32_t points_xyz[15]{};
    uint16_t words_corners[5]{};
    int32_t result{};
};

inline const auto& mean_height_cases = reference_file.cases<MeanHeightCase, 9>("mean_height");

enum OrderFacesBuffer : int8_t { order_faces_nodes, order_faces_faces, order_faces_points, order_faces_words };

struct OrderFacesCase {
    oa::test::Ref node{};
    int32_t nodes_count{};
    int32_t nodes_selection{};
    oa::test::Ref nodes_vertices{};
    oa::test::Ref nodes_faces{};
    int32_t faces_head0[3]{};
    oa::test::Ref faces_indices0{};
    int32_t faces_tail0[4]{};
    int32_t faces_head1[3]{};
    oa::test::Ref faces_indices1{};
    int32_t faces_tail1[4]{};
    int32_t faces_head2[3]{};
    oa::test::Ref faces_indices2{};
    int32_t faces_tail2[4]{};
    int32_t faces_head3[3]{};
    oa::test::Ref faces_indices3{};
    int32_t faces_tail3[4]{};
    int32_t faces_head4[3]{};
    oa::test::Ref faces_indices4{};
    int32_t faces_tail4[4]{};
    int32_t points_xyz[15]{};
    uint16_t words_corners[15]{};
    /// Index into order_faces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& order_faces_cases = reference_file.cases<OrderFacesCase, 10>("order_faces");
inline const auto& order_faces_changes = reference_file.changes<139>("order_faces");

// clang-format on

objects::Object make_piece(const int32_t (&xyz)[15]) {
    objects::Object piece;
    for (size_t i = 0; i < 15; i += 3)
        piece.vertices.push_back({xyz[i], xyz[i + 1], xyz[i + 2]});
    return piece;
}

void check_mean(const MeanHeightCase& sample) {
    const auto piece = make_piece(sample.points_xyz);
    objects::Primitive face{};
    face.vertex_indices.assign(sample.words_corners, sample.words_corners + sample.faces_count);
    OA_CHECK(model::render_average_face_vertex(piece, face) == sample.result);
}

void check_order(const OrderFacesCase& sample) {
    auto piece = make_piece(sample.points_xyz);
    KingdomsModelNode node{};
    node.face_count = sample.nodes_count;
    node.selection_face = sample.nodes_selection;
    node.vertex_count = 5;
    const auto count = static_cast<size_t>(node.face_count);
    const int32_t* heads[]{
        sample.faces_head0,
        sample.faces_head1,
        sample.faces_head2,
        sample.faces_head3,
        sample.faces_head4
    };
    const int32_t* tails[]{
        sample.faces_tail0,
        sample.faces_tail1,
        sample.faces_tail2,
        sample.faces_tail3,
        sample.faces_tail4
    };
    const oa::test::Ref indices[]{
        sample.faces_indices0,
        sample.faces_indices1,
        sample.faces_indices2,
        sample.faces_indices3,
        sample.faces_indices4
    };
    std::array<KingdomsModelFace, 5> faces{};
    for (size_t i = 0; i < faces.size(); ++i) {
        const auto* head = heads[i];
        const auto* tail = tails[i];
        auto& face = faces[i];
        face.colour_index = head[0];
        face.index_count = head[1];
        face.corner_words = static_cast<uint32_t>(head[2]);
        face.vertex_indices = static_cast<uint32_t>(indices[i].offset);
        face.texture.source = {static_cast<uint32_t>(tail[0]), tail[1], tail[2]};
        face.flags = static_cast<uint32_t>(tail[3]);
        if (i < count) {
            auto& source = piece.primitives.emplace_back();
            const auto* first = sample.words_corners + face.vertex_indices / sizeof(uint16_t);
            source.vertex_indices.assign(first, first + face.index_count);
        }
    }

    using NodeBytes = std::array<uint8_t, sizeof(node)>;
    using FaceBytes = std::array<uint8_t, sizeof(faces)>;
    auto expected_node = std::bit_cast<NodeBytes>(node);
    auto expected_faces = std::bit_cast<FaceBytes>(faces);
    const auto changes =
        std::span{order_faces_changes}.subspan(sample.first_change, sample.change_count);
    for (const auto& change : changes) {
        if (change.buffer == order_faces_nodes)
            expected_node.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == order_faces_faces);
            expected_faces.at(change.offset) = change.value;
        }
    }
    model::render_sort_piece_faces(node, std::span{faces}.first(count), piece);
    OA_CHECK(std::bit_cast<NodeBytes>(node) == expected_node);
    OA_CHECK(std::bit_cast<FaceBytes>(faces) == expected_faces);
}

void check_unsigned_index() {
    objects::Object piece;
    piece.vertices.resize(65536);
    piece.vertices[65535].y = -491;
    objects::Primitive face;
    face.vertex_indices = {65535, 0};
    OA_CHECK(model::render_average_face_vertex(piece, face) == -245);
}

} // namespace

int main() {
    for (const auto& sample : mean_height_cases)
        check_mean(sample);
    for (const auto& sample : order_faces_cases)
        check_order(sample);
    check_unsigned_index();
    return oa::test::check_exit_status();
}
