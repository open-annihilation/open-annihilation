// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The shared reader must reach exactly the pieces a live model needs.
#include "oa/kingdoms/present/model/geometry.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace {
// Reference cases, generated: set zzvzywgvmk, 4 cases. Do not edit by hand.
enum PieceCountBuffer : int8_t { piece_count_nodes };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PieceCountRef {
    int8_t buffer{};
    int64_t offset{};
};

struct PieceCountCase {
    const char* name{};
    PieceCountRef root{};
    PieceCountRef nodes_sibling{};
    PieceCountRef nodes_child{};
    uint32_t result{};
};

inline constexpr PieceCountCase piece_count_cases[] = {
    {"root", {piece_count_nodes, 0}, {-1, 0}, {-1, 0}, 1u},
    {"child", {piece_count_nodes, 0}, {-1, 0}, {piece_count_nodes, 52}, 2u},
    {"sibling", {piece_count_nodes, 0}, {piece_count_nodes, 104}, {-1, 0}, 2u},
    {"both", {piece_count_nodes, 0}, {piece_count_nodes, 104}, {piece_count_nodes, 52}, 3u},
};
// End of reference cases zzvzywgvmk.
} // namespace

int main() {
    using Node = oa::kingdoms::KingdomsModelNode;
    using oa::base::bytes::store_le32;
    OA_CHECK(oa::kingdoms::present::model::geometry_not_implemented().empty());
    for (const auto& sample : piece_count_cases) {
        OA_CHECK(sample.root.buffer == piece_count_nodes && sample.root.offset == 0);
        std::array<uint8_t, 3 * sizeof(Node)> file{};
        for (std::size_t at = 0; at < file.size(); at += sizeof(Node))
            store_le32(file.data() + at, 1);
        store_le32(
            file.data() + offsetof(Node, sibling),
            static_cast<uint32_t>(sample.nodes_sibling.offset)
        );
        store_le32(
            file.data() + offsetof(Node, child), static_cast<uint32_t>(sample.nodes_child.offset)
        );
        const auto tree = oa::formats::objects3d::load_3do(std::as_bytes(std::span(file)));
        OA_CHECK(tree.ok() && tree.value->objects.size() == sample.result);
        if (!tree.ok() || tree.value->objects.empty())
            continue;
        const auto& root = tree.value->objects.front();
        constexpr auto absent = oa::formats::objects3d::kNoObject;
        OA_CHECK((root.first_child != absent) == (sample.nodes_child.buffer == piece_count_nodes));
        OA_CHECK(
            (root.next_sibling != absent) == (sample.nodes_sibling.buffer == piece_count_nodes)
        );
    }
    return oa::test::check_exit_status();
}
