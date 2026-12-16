// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/faces.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/test/check.hpp"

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
// Reference cases, generated: set pjykjztrhn, 9 cases. Do not edit by hand.
enum MeanHeightBuffer : int8_t { mean_height_nodes, mean_height_faces, mean_height_points, mean_height_words };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct MeanHeightRef {
    int8_t buffer{};
    int64_t offset{};
};
struct MeanHeightCase {
    MeanHeightRef node{};
    MeanHeightRef face{};
    MeanHeightRef nodes_vertices{};
    int32_t faces_count{};
    MeanHeightRef faces_indices{};
    int32_t points_xyz[15]{};
    uint16_t words_corners[5]{};
    int32_t result{};
};
inline constexpr MeanHeightCase mean_height_cases[] = {
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 1, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {0u, 0u, 0u, 0u, 0u}, -12},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 2, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {0u, 1u, 0u, 0u, 0u}, -3},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 3, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {1u, 2u, 2u, 0u, 0u}, 3},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 3, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {4u, 0u, 2u, 0u, 0u}, 715827879},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 2, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {3u, 0u, 0u, 0u, 0u}, 1073741818},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 2, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {3u, 3u, 0u, 0u, 0u}, 0},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 5, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {4u, 4u, 4u, 4u, 4u}, 429496728},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 2, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {1u, 4u, 0u, 0u, 0u}, -1073741822},
    {{mean_height_nodes, 0}, {mean_height_faces, 0}, {mean_height_points, 0}, 5, {mean_height_words, 0}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {2u, 1u, 0u, 3u, 4u}, -1},
};
// End of reference cases pjykjztrhn.
// Reference cases, generated: set mnjxjhxhjy, 10 cases. Do not edit by hand.
enum OrderFacesBuffer : int8_t { order_faces_nodes, order_faces_faces, order_faces_points, order_faces_words };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct OrderFacesRef {
    int8_t buffer{};
    int64_t offset{};
};
struct OrderFacesCase {
    OrderFacesRef node{};
    int32_t nodes_count{};
    int32_t nodes_selection{};
    OrderFacesRef nodes_vertices{};
    OrderFacesRef nodes_faces{};
    int32_t faces_head0[3]{};
    OrderFacesRef faces_indices0{};
    int32_t faces_tail0[4]{};
    int32_t faces_head1[3]{};
    OrderFacesRef faces_indices1{};
    int32_t faces_tail1[4]{};
    int32_t faces_head2[3]{};
    OrderFacesRef faces_indices2{};
    int32_t faces_tail2[4]{};
    int32_t faces_head3[3]{};
    OrderFacesRef faces_indices3{};
    int32_t faces_tail3[4]{};
    int32_t faces_head4[3]{};
    OrderFacesRef faces_indices4{};
    int32_t faces_tail4[4]{};
    int32_t points_xyz[15]{};
    uint16_t words_corners[15]{};
    /// Index into order_faces_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr OrderFacesCase order_faces_cases[] = {
    {{order_faces_nodes, 0}, 0, -1, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 0, 90, 1, 0, 91, 2, 0, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 0, 0},
    {{order_faces_nodes, 0}, 0, 0, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 0, 90, 1, 0, 91, 2, 0, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 0, 0},
    {{order_faces_nodes, 0}, 1, 0, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 88, 90, 1, 0, 91, 2, 0, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 0, 0},
    {{order_faces_nodes, 0}, 2, 1, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 8, 90, 1, 9, 91, 2, 0, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 0, 15},
    {{order_faces_nodes, 0}, 3, -1, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 1, 90, 1, 2, 91, 2, 3, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 15, 0},
    {{order_faces_nodes, 0}, 3, -1, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 19, 90, 1, 11, 91, 2, 2, 92, 3, 0, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 15, 14},
    {{order_faces_nodes, 0}, 5, 3, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 40, 90, 1, 10, 91, 2, 10, 92, 3, 10, 93, 4, 10, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 29, 22},
    {{order_faces_nodes, 0}, 5, -1, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 40, 90, 1, 30, 91, 2, 20, 92, 3, 10, 93, 4, 0, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 51, 28},
    {{order_faces_nodes, 0}, 5, 2, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 1, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 1, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 1, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 1, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, 15, 90, 1, 0, 91, 2, 1, 92, 3, 1, 93, 4, -1, 94}, {0u, 0u, 0u, 1u, 0u, 0u, 2u, 0u, 0u, 3u, 0u, 0u, 4u, 0u, 0u}, 79, 29},
    {{order_faces_nodes, 0}, 5, 4, {order_faces_points, 0}, {order_faces_faces, 0}, {10, 2, 20}, {order_faces_words, 0}, {30, 40, 50, 60}, {11, 2, 21}, {order_faces_words, 6}, {31, 41, 51, 61}, {12, 3, 22}, {order_faces_words, 12}, {32, 42, 52, 62}, {13, 1, 23}, {order_faces_words, 18}, {33, 43, 53, 63}, {14, 2, 24}, {order_faces_words, 24}, {34, 44, 54, 64}, {0, -12, 90, 1, 5, 91, 2, 3, 92, 3, (-2147483647 - 1), 93, 4, 2147483647, 94}, {1u, 3u, 0u, 0u, 1u, 0u, 2u, 4u, 2u, 2u, 0u, 0u, 2u, 1u, 0u}, 108, 31},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct OrderFacesChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr OrderFacesChange order_faces_changes[] = {
    {order_faces_nodes, 12, 0x00},
    {order_faces_faces, 0, 0x0b},
    {order_faces_faces, 8, 0x15},
    {order_faces_faces, 12, 0x06},
    {order_faces_faces, 16, 0x1f},
    {order_faces_faces, 20, 0x29},
    {order_faces_faces, 24, 0x33},
    {order_faces_faces, 28, 0x3d},
    {order_faces_faces, 32, 0x0a},
    {order_faces_faces, 40, 0x14},
    {order_faces_faces, 44, 0x00},
    {order_faces_faces, 48, 0x1e},
    {order_faces_faces, 52, 0x28},
    {order_faces_faces, 56, 0x32},
    {order_faces_faces, 60, 0x3c},
    {order_faces_faces, 32, 0x0c},
    {order_faces_faces, 40, 0x16},
    {order_faces_faces, 44, 0x0c},
    {order_faces_faces, 48, 0x20},
    {order_faces_faces, 52, 0x2a},
    {order_faces_faces, 56, 0x34},
    {order_faces_faces, 60, 0x3e},
    {order_faces_faces, 64, 0x0b},
    {order_faces_faces, 72, 0x15},
    {order_faces_faces, 76, 0x06},
    {order_faces_faces, 80, 0x1f},
    {order_faces_faces, 84, 0x29},
    {order_faces_faces, 88, 0x33},
    {order_faces_faces, 92, 0x3d},
    {order_faces_nodes, 12, 0x00},
    {order_faces_faces, 0, 0x0d},
    {order_faces_faces, 8, 0x17},
    {order_faces_faces, 12, 0x12},
    {order_faces_faces, 16, 0x21},
    {order_faces_faces, 20, 0x2b},
    {order_faces_faces, 24, 0x35},
    {order_faces_faces, 28, 0x3f},
    {order_faces_faces, 96, 0x0e},
    {order_faces_faces, 104, 0x18},
    {order_faces_faces, 108, 0x18},
    {order_faces_faces, 112, 0x22},
    {order_faces_faces, 116, 0x2c},
    {order_faces_faces, 120, 0x36},
    {order_faces_faces, 124, 0x40},
    {order_faces_faces, 128, 0x0a},
    {order_faces_faces, 136, 0x14},
    {order_faces_faces, 140, 0x00},
    {order_faces_faces, 144, 0x1e},
    {order_faces_faces, 148, 0x28},
    {order_faces_faces, 152, 0x32},
    {order_faces_faces, 156, 0x3c},
    {order_faces_faces, 32, 0x0e},
    {order_faces_faces, 40, 0x18},
    {order_faces_faces, 44, 0x18},
    {order_faces_faces, 48, 0x22},
    {order_faces_faces, 52, 0x2c},
    {order_faces_faces, 56, 0x36},
    {order_faces_faces, 60, 0x40},
    {order_faces_faces, 64, 0x0d},
    {order_faces_faces, 72, 0x17},
    {order_faces_faces, 76, 0x12},
    {order_faces_faces, 80, 0x21},
    {order_faces_faces, 84, 0x2b},
    {order_faces_faces, 88, 0x35},
    {order_faces_faces, 92, 0x3f},
    {order_faces_faces, 96, 0x0c},
    {order_faces_faces, 104, 0x16},
    {order_faces_faces, 108, 0x0c},
    {order_faces_faces, 112, 0x20},
    {order_faces_faces, 116, 0x2a},
    {order_faces_faces, 120, 0x34},
    {order_faces_faces, 124, 0x3e},
    {order_faces_faces, 128, 0x0b},
    {order_faces_faces, 136, 0x15},
    {order_faces_faces, 140, 0x06},
    {order_faces_faces, 144, 0x1f},
    {order_faces_faces, 148, 0x29},
    {order_faces_faces, 152, 0x33},
    {order_faces_faces, 156, 0x3d},
    {order_faces_nodes, 12, 0x00},
    {order_faces_faces, 0, 0x0c},
    {order_faces_faces, 8, 0x16},
    {order_faces_faces, 12, 0x0c},
    {order_faces_faces, 16, 0x20},
    {order_faces_faces, 20, 0x2a},
    {order_faces_faces, 24, 0x34},
    {order_faces_faces, 28, 0x3e},
    {order_faces_faces, 32, 0x0e},
    {order_faces_faces, 40, 0x18},
    {order_faces_faces, 44, 0x18},
    {order_faces_faces, 48, 0x22},
    {order_faces_faces, 52, 0x2c},
    {order_faces_faces, 56, 0x36},
    {order_faces_faces, 60, 0x40},
    {order_faces_faces, 64, 0x0b},
    {order_faces_faces, 72, 0x15},
    {order_faces_faces, 76, 0x06},
    {order_faces_faces, 80, 0x1f},
    {order_faces_faces, 84, 0x29},
    {order_faces_faces, 88, 0x33},
    {order_faces_faces, 92, 0x3d},
    {order_faces_faces, 128, 0x0a},
    {order_faces_faces, 136, 0x14},
    {order_faces_faces, 140, 0x00},
    {order_faces_faces, 144, 0x1e},
    {order_faces_faces, 148, 0x28},
    {order_faces_faces, 152, 0x32},
    {order_faces_faces, 156, 0x3c},
    {order_faces_nodes, 12, 0x00},
    {order_faces_faces, 0, 0x0e},
    {order_faces_faces, 8, 0x18},
    {order_faces_faces, 12, 0x18},
    {order_faces_faces, 16, 0x22},
    {order_faces_faces, 20, 0x2c},
    {order_faces_faces, 24, 0x36},
    {order_faces_faces, 28, 0x40},
    {order_faces_faces, 32, 0x0a},
    {order_faces_faces, 40, 0x14},
    {order_faces_faces, 44, 0x00},
    {order_faces_faces, 48, 0x1e},
    {order_faces_faces, 52, 0x28},
    {order_faces_faces, 56, 0x32},
    {order_faces_faces, 60, 0x3c},
    {order_faces_faces, 96, 0x0b},
    {order_faces_faces, 100, 0x02},
    {order_faces_faces, 104, 0x15},
    {order_faces_faces, 108, 0x06},
    {order_faces_faces, 112, 0x1f},
    {order_faces_faces, 116, 0x29},
    {order_faces_faces, 120, 0x33},
    {order_faces_faces, 124, 0x3d},
    {order_faces_faces, 128, 0x0d},
    {order_faces_faces, 132, 0x01},
    {order_faces_faces, 136, 0x17},
    {order_faces_faces, 140, 0x12},
    {order_faces_faces, 144, 0x21},
    {order_faces_faces, 148, 0x2b},
    {order_faces_faces, 152, 0x35},
    {order_faces_faces, 156, 0x3f},
};
// End of reference cases mnjxjhxhjy.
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
    const OrderFacesRef indices[]{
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
