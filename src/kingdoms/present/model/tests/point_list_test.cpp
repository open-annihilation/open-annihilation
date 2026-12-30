// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/model/pieces.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>

namespace {
using namespace oa::kingdoms;
namespace model = oa::kingdoms::present::model;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/model/tests/cases/point_list_test.txt"};

enum PointListBuffer : int8_t { point_list_state, point_list_nodes, point_list_source, point_list_points };

struct PointListCase {
    oa::test::Ref object{};
    oa::test::Ref root{};
    uint32_t parent{};
    uint16_t state_stamp0{};
    uint16_t state_flags0{};
    uint16_t state_stamp1{};
    uint16_t state_flags1{};
    uint16_t state_stamp2{};
    uint16_t state_flags2{};
    uint16_t state_stamp3{};
    uint16_t state_flags3{};
    oa::test::Ref nodes_first_child{};
    oa::test::Ref nodes_first_sibling{};
    oa::test::Ref nodes_other_sibling{};
    int32_t nodes_size0{};
    oa::test::Ref nodes_vertices0{};
    int32_t nodes_size1{};
    oa::test::Ref nodes_vertices1{};
    int32_t nodes_size2{};
    oa::test::Ref nodes_vertices2{};
    int32_t nodes_size3{};
    oa::test::Ref nodes_vertices3{};
    int32_t source_xyz[48]{};
    oa::test::Ref result{};
    /// Index into point_list_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into point_list_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PointListCalled : uint8_t { point_list_calls_allocate };

inline const auto& point_list_cases = reference_file.cases<PointListCase, 8>("point_list");
inline const auto& point_list_changes = reference_file.changes<683>("point_list");
inline const auto& point_list_calls = reference_file.calls<PointListCalled, 2, 23>("point_list");

// clang-format on

// The four buffers start on successive 256-byte boundaries after the end of their predecessor.
constexpr oa_ref32 first = 0x38001000;
constexpr oa_ref32 nodes = first + 768;
constexpr oa_ref32 source = first + 1024;
constexpr oa_ref32 points = first + 1280;
constexpr size_t block = 48;
using StateBytes = std::array<uint8_t, 684>;
using PointBytes = std::array<uint8_t, 192>;

oa_ref32 link(oa::test::Ref ref, oa_ref32 base) {
    return ref.buffer < 0 ? 0 : base + static_cast<oa_ref32>(ref.offset);
}

struct Geometry {
    std::array<KingdomsModelNode, 4> pieces{};
    std::array<KingdomsPoint, 16> vertices{};

    model::PieceHooks hooks() {
        model::PieceHooks result{};
        result.context = this;
        result.node = [](void* owner, oa_ref32 ref) -> const KingdomsModelNode& {
            return static_cast<Geometry*>(owner)->pieces.at((ref - nodes) / 52);
        };
        result.vertices = [](void* owner, oa_ref32 ref) {
            return static_cast<const Geometry*>(owner)->vertices.data() + (ref - source) / 12;
        };
        result.name = [](void*, oa_ref32 ref) -> std::string_view {
            constexpr std::string_view names[]{"base", "head", "Tip", "tip"};
            return names[ref - 1];
        };
        return result;
    }
};

StateBytes bytes(const model::ModelState& state) {
    StateBytes out{};
    std::memcpy(out.data(), &state.object, sizeof(state.object));
    std::memcpy(
        out.data() + sizeof(state.object),
        state.pieces.data(),
        state.pieces.size() * sizeof(KingdomsModelPiece)
    );
    return out;
}

void compare(const PointListCase& c) {
    Geometry g{};
    g.vertices = std::bit_cast<decltype(g.vertices)>(c.source_xyz);
    g.pieces[0].child = link(c.nodes_first_child, nodes);
    g.pieces[0].sibling = link(c.nodes_first_sibling, nodes);
    g.pieces[1].sibling = link(c.nodes_other_sibling, nodes);
    const int32_t counts[]{c.nodes_size0, c.nodes_size1, c.nodes_size2, c.nodes_size3};
    const oa::test::Ref inputs[]{
        c.nodes_vertices0, c.nodes_vertices1, c.nodes_vertices2, c.nodes_vertices3
    };
    const uint16_t stamps[]{c.state_stamp0, c.state_stamp1, c.state_stamp2, c.state_stamp3};
    const uint16_t flags[]{c.state_flags0, c.state_flags1, c.state_flags2, c.state_flags3};
    model::ModelState state{};
    state.reference = first;
    state.pieces.resize(4);
    for (size_t i = 0; i < 4; ++i) {
        g.pieces[i].vertices = link(inputs[i], source);
        g.pieces[i].vertex_count = counts[i];
        state.pieces[i].flags = flags[i];
        state.pieces[i].transform_stamp = stamps[i];
    }
    auto expected = bytes(state);
    PointBytes expected_points{}, actual{};
    const auto changes = std::span{point_list_changes}.subspan(c.first_change, c.change_count);
    for (const auto& change : changes) {
        if (change.buffer == point_list_state)
            expected.at(change.offset) = change.value;
        else {
            OA_CHECK(change.buffer == point_list_points);
            expected_points.at(change.offset) = change.value;
        }
    }
    const auto hooks = g.hooks();
    const auto root = link(c.root, nodes);
    OA_CHECK(model::render_count_model_pieces(root, hooks) == c.call_count);
    OA_CHECK(model::render_point_list(state, root, c.parent, hooks) == link(c.result, first));
    OA_CHECK(state.points.size() == c.call_count);
    const auto calls = std::span{point_list_calls}.subspan(c.first_call, c.call_count);
    for (size_t i = 0; i < calls.size(); ++i) {
        auto& piece = state.pieces[i];
        const auto& call = calls[i];
        const auto& node = hooks.node(hooks.context, piece.model);
        OA_CHECK(call.called == point_list_calls_allocate && call.arguments[0].buffer == -3);
        OA_CHECK(call.arguments[1].offset == node.vertex_count * 12);
        OA_CHECK(call.result.buffer == point_list_points && piece.vertices == i + 1);
        const oa_ref32 key = piece.vertices;
        const auto* data = state.points.at(key).get();
        OA_CHECK(data != nullptr);
        std::memcpy(actual.data() + i * block, data, static_cast<size_t>(node.vertex_count) * 12);
        piece.vertices = link(call.result, points);
    }
    OA_CHECK(bytes(state) == expected);
    OA_CHECK(actual == expected_points);
}

void check_script() {
    Geometry g{};
    for (unsigned i = 0; i < 4; ++i) {
        auto& node = g.pieces[i];
        node.name = i + 1;
        node.vertex_count = 1;
        node.vertices = source + i * 12;
        g.vertices[i].x = static_cast<int32_t>(i + 5);
    }
    g.pieces[0].child = nodes + 52;
    g.pieces[1].sibling = nodes + 104;
    g.pieces[0].sibling = nodes + 156;
    const auto hooks = g.hooks();
    OA_CHECK(model::render_count_model_pieces(0, hooks) == 0);
    OA_CHECK(model::render_count_model_pieces(nodes + 52, hooks) == 2);
    auto plain = model::render_alloc_model_object_state(first, nodes, 71, hooks);
    OA_CHECK(plain->object.piece_count == 4 && plain->object.palette_slot == 71);
    OA_CHECK(plain->object.root_piece == first + 460);
    OA_CHECK(plain->pieces[0].child == first + 516 && plain->pieces[0].sibling == first + 628);

    KingdomsUnit unit{};
    KingdomsUnitDef definition{};
    constexpr std::string_view script[]{"TIP", "absent", "HEAD", "base", "extra"};
    const model::UnitModel owner{19, unit, definition, script};
    auto bound = model::render_build_unit_object_state(first, nodes, owner, nullptr, hooks);
    const auto& pieces = bound->pieces;
    constexpr unsigned order[]{2, 1, 0, 3};
    for (size_t i = 0; i < 4; ++i) {
        const auto selected = order[i];
        OA_CHECK(pieces[i].model == nodes + selected * 52);
        const oa_ref32 key = pieces[i].vertices;
        OA_CHECK(key == selected + 1);
        OA_CHECK(bound->points.at(key)[0].x == static_cast<int32_t>(selected + 5));
        OA_CHECK(bound->points.at(key).get() != plain->points.at(key).get());
    }
    OA_CHECK(bound->object.root_piece == first + 572);
    OA_CHECK(pieces[2].child == first + 516 && pieces[2].sibling == first + 628);
    OA_CHECK(pieces[0].parent == first + 572 && pieces[1].parent == first + 572);
    OA_CHECK(pieces[1].sibling == first + 460 && pieces[3].parent == 0);
}

} // namespace

int main() {
    for (const auto& c : point_list_cases)
        compare(c);
    check_script();
    return oa::test::check_exit_status();
}
