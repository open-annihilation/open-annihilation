// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Live model allocation, script links, cached transforms and resource lifetime.
#include "oa/kingdoms/present/model/pieces.hpp"
#include "oa/kingdoms/present/model/scene.hpp"

#include "oa/formats/objects3d.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <algorithm>
#include <bit>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <utility>

namespace {
using namespace oa::kingdoms;
using namespace oa::kingdoms::present::model;
using Piece = KingdomsModelPiece;
using Node = KingdomsModelNode;
using Point = KingdomsPoint;
using Bytes = std::vector<uint8_t>;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/model/tests/cases/pieces_test.txt"
};

enum AllocateBuffer : int8_t { allocate_nodes, allocate_state };

struct AllocateCase {
    const char* name{};
    oa::test::Ref arg_0{};
    uint32_t palette{};
    oa::test::Ref nodes_sibling{};
    oa::test::Ref nodes_child{};
    oa::test::Ref nodes_other{};
    uint32_t state_dirty{};
    uint32_t state_wake{};
    uint32_t state_mark{};
    oa::test::Ref result{};
    /// Index into allocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into allocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum AllocateCalled : uint8_t { allocate_calls_allocate, allocate_calls_points };

inline const auto& allocate_cases = reference_file.cases<AllocateCase, 2>("allocate");
inline const auto& allocate_changes = reference_file.changes<30>("allocate");
inline const auto& allocate_calls = reference_file.calls<AllocateCalled, 3, 4>("allocate");

enum AnglesBuffer : int8_t { angles_object, angles_turn, angles_root };

struct AnglesCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    uint32_t object_draw{};
    int16_t object_old[3]{};
    oa::test::Ref object_root{};
    uint16_t turn_value[3]{};
    uint16_t root_stamp{};
    uint16_t root_flags{};
    /// Index into angles_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& angles_cases = reference_file.cases<AnglesCase, 6>("angles");
inline const auto& angles_changes = reference_file.changes<26>("angles");

enum BuildBuffer : int8_t {
    build_state,
    build_nodes,
    build_unit,
    build_definition,
    build_sequence,
    build_script,
    build_names,
    build_text,
    build_emitter
};

struct BuildCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    oa::test::Ref arg_2{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_child{};
    oa::test::Ref nodes_second{};
    oa::test::Ref unit_definition{};
    uint32_t unit_flags{};
    uint32_t definition_side{};
    int32_t definition_low[3]{};
    int32_t definition_high[3]{};
    uint8_t definition_bm{};
    uint32_t definition_traits{};
    oa::test::Ref definition_shadow{};
    uint16_t sequence_count{};
    uint16_t sequence_repeat{};
    uint16_t sequence_delay{};
    int32_t script_count{};
    oa::test::Ref script_table{};
    oa::test::Ref names_slots[2]{};
    uint32_t text_words[4]{};
    uint8_t detail{};
    int32_t low{};
    int32_t high{};
    oa::test::Ref result{};
    /// Index into build_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into build_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum BuildCalled : uint8_t { build_calls_state, build_calls_reserve, build_calls_init };

inline const auto& build_cases = reference_file.cases<BuildCase, 14>("build");
inline const auto& build_changes = reference_file.changes<380>("build");
inline const auto& build_calls = reference_file.calls<BuildCalled, 5, 41>("build");

enum CountBuffer : int8_t { count_nodes };

struct CountCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref nodes_sibling{};
    oa::test::Ref nodes_child{};
    oa::test::Ref nodes_other{};
    uint32_t result{};
};

inline const auto& count_cases = reference_file.cases<CountCase, 4>("count");

enum LinkBuffer : int8_t { link_state, link_nodes };

struct LinkCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    uint32_t parent{};
    int32_t state_count{};
    oa::test::Ref state_m0{};
    oa::test::Ref state_m1{};
    oa::test::Ref state_m2{};
    oa::test::Ref state_m3{};
    oa::test::Ref state_m4{};
    uint32_t state_old[3]{};
    oa::test::Ref nodes_sibling{};
    oa::test::Ref nodes_child{};
    oa::test::Ref nodes_other{};
    oa::test::Ref result{};
    /// Index into link_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& link_cases = reference_file.cases<LinkCase, 5>("link");
inline const auto& link_changes = reference_file.changes<20>("link");

enum ReleaseBuffer : int8_t { release_state, release_emitters };

struct ReleaseCase {
    const char* name{};
    oa::test::Ref arg_0{};
    int32_t state_count{};
    oa::test::Ref state_emitters[5]{};
    uint32_t state_first{};
    uint32_t state_second{};
    uint32_t state_third{};
    oa::test::Ref emitters_tables[5]{};
    /// Index into release_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ReleaseCalled : uint8_t { release_calls_drop, release_calls_surface, release_calls_free };

inline const auto& release_cases = reference_file.cases<ReleaseCase, 3>("release");
inline const auto& release_calls = reference_file.calls<ReleaseCalled, 2, 26>("release");

enum RestoreBuffer : int8_t {
    restore_object,
    restore_pieces,
    restore_nodes,
    restore_points,
    restore_source
};

struct RestoreCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    uint32_t force{};
    uint32_t object_draw{};
    oa::test::Ref pieces_model{};
    int32_t pieces_centre[3]{};
    oa::test::Ref pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    oa::test::Ref pieces_sibling{};
    oa::test::Ref pieces_child{};
    oa::test::Ref pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    oa::test::Ref pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    oa::test::Ref nodes_points{};
    int32_t points_values[6]{};
    int32_t source_values[6]{};
    /// Index into restore_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& restore_cases = reference_file.cases<RestoreCase, 5>("restore");
inline const auto& restore_changes = reference_file.changes<93>("restore");

enum RotateBuffer : int8_t { rotate_unit, rotate_state, rotate_nodes };

struct RotateCase {
    const char* name{};
    oa::test::Ref arg_0{};
    uint16_t unit_angles[3]{};
    oa::test::Ref unit_machine{};
    uint32_t state_draw{};
    uint32_t state_dirty{};
    int16_t state_angles[3]{};
    oa::test::Ref state_root{};
    oa::test::Ref state_model{};
    int32_t state_offset[3]{};
    uint16_t state_stamp{};
    uint16_t state_flags{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    oa::test::Ref nodes_points{};
    /// Index into rotate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rotate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum RotateCalled : uint8_t { rotate_calls_affine };

inline const auto& rotate_cases = reference_file.cases<RotateCase, 4>("rotate");
inline const auto& rotate_changes = reference_file.changes<25>("rotate");
inline const auto& rotate_calls = reference_file.calls<RotateCalled, 8, 6>("rotate");

enum StampBuffer : int8_t { stamp_pieces };

struct StampCase {
    const char* name{};
    oa::test::Ref arg_0{};
    uint16_t pieces_stamp{};
    oa::test::Ref pieces_sibling{};
    oa::test::Ref pieces_child{};
    uint16_t pieces_branch{};
    oa::test::Ref pieces_other{};
    uint16_t pieces_last{};
    /// Index into stamp_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& stamp_cases = reference_file.cases<StampCase, 2>("stamp");
inline const auto& stamp_changes = reference_file.changes<8>("stamp");

enum TransformBuffer : int8_t {
    transform_pieces,
    transform_basis,
    transform_nodes,
    transform_points
};

struct TransformCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    oa::test::Ref pieces_model{};
    int32_t pieces_centre[3]{};
    oa::test::Ref pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    oa::test::Ref pieces_sibling{};
    oa::test::Ref pieces_child{};
    oa::test::Ref pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    oa::test::Ref pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t pieces_offset[3]{};
    int16_t pieces_angles[3]{};
    /// Bit pattern.
    uint32_t basis_values[12]{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    oa::test::Ref nodes_points{};
    int32_t points_values[6]{};
    /// Index into transform_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into transform_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum TransformCalled : uint8_t { transform_calls_affine };

inline const auto& transform_cases = reference_file.cases<TransformCase, 4>("transform");
inline const auto& transform_changes = reference_file.changes<61>("transform");
inline const auto& transform_calls = reference_file.calls<TransformCalled, 8, 12>("transform");

enum ConstructBuffer : int8_t {
    construct_state,
    construct_nodes,
    construct_unit,
    construct_definition,
    construct_sequence,
    construct_script,
    construct_names,
    construct_text,
    construct_emitter,
    construct_head
};

struct ConstructCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    oa::test::Ref arg_2{};
    oa::test::Ref nodes_first{};
    oa::test::Ref nodes_child{};
    oa::test::Ref nodes_second{};
    oa::test::Ref unit_definition{};
    uint32_t unit_flags{};
    uint32_t definition_side{};
    int32_t definition_low[3]{};
    int32_t definition_high[3]{};
    uint8_t definition_bm{};
    uint32_t definition_traits{};
    oa::test::Ref definition_shadow{};
    uint16_t sequence_count{};
    uint16_t sequence_repeat{};
    uint16_t sequence_delay{};
    int32_t script_count{};
    oa::test::Ref script_table{};
    oa::test::Ref names_slots[2]{};
    uint32_t text_words[4]{};
    oa::test::Ref emitter_head{};
    uint32_t emitter_count{};
    oa::test::Ref head_links[2]{};
    uint8_t detail{};
    int32_t low{};
    int32_t high{};
    oa::test::Ref pool{};
    oa::test::Ref result{};
    /// Index into construct_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into construct_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ConstructCalled : uint8_t { construct_calls_state, construct_calls_reserve };

inline const auto& construct_cases = reference_file.cases<ConstructCase, 1>("construct");
inline const auto& construct_changes = reference_file.changes<49>("construct");
inline const auto& construct_calls = reference_file.calls<ConstructCalled, 2, 2>("construct");

/// Slots of the case buffers. Each buffer has a gap before the next one.
// clang-format off
enum ModelIdentityBuffer : int8_t { model_identity_output_matrix };

struct ModelIdentityCase {
    oa::test::Ref output{};
    /// Index into model_identity_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& model_identity_cases = reference_file.cases<ModelIdentityCase, 1>("model_identity");
inline const auto& model_identity_changes = reference_file.changes<48>("model_identity");

enum ModelAffineBuffer : int8_t { model_affine_output_matrix, model_affine_parent_matrix };

struct ModelAffineCase {
    oa::test::Ref output{};
    /// Bit pattern.
    uint32_t pitch{};
    /// Bit pattern.
    uint32_t heading{};
    /// Bit pattern.
    uint32_t bank{};
    /// Bit pattern.
    uint32_t x{};
    /// Bit pattern.
    uint32_t y{};
    /// Bit pattern.
    uint32_t z{};
    oa::test::Ref parent{};
    /// Bit pattern.
    uint32_t parent_matrix_values[12]{};
    /// Index into model_affine_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& model_affine_cases = reference_file.cases<ModelAffineCase, 15>("model_affine");
inline const auto& model_affine_changes = reference_file.changes<280>("model_affine");

enum LiveTransformBuffer : int8_t { live_transform_pieces, live_transform_basis, live_transform_nodes, live_transform_points };

struct LiveTransformCase {
    const char* name{};
    oa::test::Ref arg_0{};
    oa::test::Ref arg_1{};
    oa::test::Ref pieces_model{};
    int32_t pieces_centre[3]{};
    oa::test::Ref pieces_points{};
    uint16_t pieces_stamp{};
    uint16_t pieces_flags{};
    oa::test::Ref pieces_sibling{};
    oa::test::Ref pieces_child{};
    oa::test::Ref pieces_other{};
    int32_t pieces_child_centre[3]{};
    uint16_t pieces_child_stamp{};
    uint16_t pieces_child_flags{};
    oa::test::Ref pieces_peer{};
    int32_t pieces_peer_centre[3]{};
    uint16_t pieces_peer_stamp{};
    int32_t pieces_offset[3]{};
    int16_t pieces_angles[3]{};
    /// Bit pattern.
    uint32_t basis_values[12]{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    oa::test::Ref nodes_points{};
    int32_t points_values[6]{};
    /// Index into live_transform_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& live_transform_cases = reference_file.cases<LiveTransformCase, 4>("live_transform");
inline const auto& live_transform_changes = reference_file.changes<68>("live_transform");

enum LiveRotateBuffer : int8_t { live_rotate_unit, live_rotate_state, live_rotate_nodes };

struct LiveRotateCase {
    const char* name{};
    oa::test::Ref arg_0{};
    uint16_t unit_angles[3]{};
    oa::test::Ref unit_machine{};
    uint32_t state_draw{};
    uint32_t state_dirty{};
    int16_t state_angles[3]{};
    oa::test::Ref state_root{};
    oa::test::Ref state_model{};
    int32_t state_offset[3]{};
    uint16_t state_stamp{};
    uint16_t state_flags{};
    int32_t nodes_count{};
    int32_t nodes_offset[3]{};
    oa::test::Ref nodes_points{};
    /// Index into live_rotate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& live_rotate_cases = reference_file.cases<LiveRotateCase, 4>("live_rotate");
inline const auto& live_rotate_changes = reference_file.changes<22>("live_rotate");

// clang-format on

constexpr oa_ref32 first = 0x38001000;

oa_ref32 slot(auto value, oa_ref32 base) {
    return (value.buffer < 0 ? 0 : base) + static_cast<oa_ref32>(value.offset);
}

Bytes bytes(const auto& record) {
    Bytes copy(sizeof(record));
    std::memcpy(copy.data(), &record, copy.size());
    return copy;
}

Bytes piece_bytes(const ModelState& state) {
    Bytes result(state.pieces.size() * sizeof(Piece));
    if (!result.empty())
        std::memcpy(result.data(), state.pieces.data(), result.size());
    return result;
}

Bytes model_bytes(const ModelState& state) {
    auto result = bytes(state.object);
    const auto pieces = piece_bytes(state);
    result.insert(result.end(), pieces.begin(), pieces.end());
    return result;
}

/// Applies only the recorded changes, so every other byte must stay unchanged.
void apply_changes(const auto& c, const auto& changes, int buffer, Bytes& before) {
    for (auto change : std::span(changes).subspan(c.first_change, c.change_count))
        if (change.buffer == buffer)
            before.at(change.offset) = change.value;
}

void check_buffer(
    const auto& c, const auto& changes, int buffer, Bytes before, const Bytes& after
) {
    apply_changes(c, changes, buffer, before);
    if (before != after) {
        const auto at =
            std::mismatch(before.begin(), before.end(), after.begin(), after.end()).first;
        std::fprintf(
            stderr,
            "%s buffer %d differs at %zu\n",
            c.name,
            buffer,
            static_cast<size_t>(at - before.begin())
        );
    }
    OA_CHECK(before == after);
}

Point point(const int32_t* v) {
    return {v[0], v[1], v[2]};
}

/// Uses the shared reader on a file rooted at the requested node. File links
/// are relative to that root, including when the case starts at a subtree.
uint32_t read_count(const std::array<Node, 4>& nodes, size_t root) {
    std::array<uint8_t, 4 * 52> file{};
    for (size_t i = root; i < nodes.size(); ++i) {
        const auto at = (i - root) * 52;
        const auto relative = [root](oa_ref32 link) -> uint32_t {
            return link ? link - first - static_cast<uint32_t>(root * 52) : 0;
        };
        oa::base::bytes::store_le32(file.data() + at, 1);
        oa::base::bytes::store_le32(
            file.data() + at + offsetof(Node, sibling), relative(nodes[i].sibling)
        );
        oa::base::bytes::store_le32(
            file.data() + at + offsetof(Node, child), relative(nodes[i].child)
        );
    }
    const auto tree = oa::formats::objects3d::load_3do(std::as_bytes(std::span(file)));
    OA_CHECK(tree.ok());
    return tree.ok() ? static_cast<uint32_t>(tree.value->objects.size()) : 0;
}

constexpr ModelBasis answer{.5f, .25f, -.125f, .25f, -.5f, .75f, .125f, .75f, .5f, 2, -3, 5};
constexpr ModelBasis identity{1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0};

struct Composition {
    std::array<float, 6> arguments{};
    ModelBasis parent{};
};

struct Geometry {
    oa_ref32 base{};
    std::array<Node, 4> nodes{};
    std::array<Point, 2> source{};
    std::vector<Composition> calls{};
    unsigned identities{};
    unsigned orders{};
    const char* strings{};
    oa_ref32 source_slot{};

    void tree(const auto& c) {
        nodes[0].sibling = slot(c.nodes_sibling, base);
        nodes[0].child = slot(c.nodes_child, base);
        nodes[1].sibling = slot(c.nodes_other, base);
    }

    PieceHooks hooks() {
        PieceHooks h{};
        h.context = this;
        h.node = [](void* ctx, oa_ref32 link) -> const Node& {
            auto& g = *static_cast<Geometry*>(ctx);
            OA_CHECK((link - g.base) % 52 == 0);
            return g.nodes.at((link - g.base) / 52);
        };
        h.vertices = [](void* ctx, oa_ref32 link) -> const Point* {
            auto& g = *static_cast<Geometry*>(ctx);
            OA_CHECK(link == g.source_slot);
            return g.source.data();
        };
        h.identity = [](void* ctx, ModelBasis& dest) {
            ++static_cast<Geometry*>(ctx)->identities;
            dest = identity;
        };
        h.affine = [](void* ctx,
                      ModelBasis& dest,
                      float pitch,
                      float heading,
                      float bank,
                      float x,
                      float y,
                      float z,
                      const ModelBasis& parent) {
            static_cast<Geometry*>(ctx)->calls.push_back({{pitch, heading, bank, x, y, z}, parent});
            dest = answer;
        };
        return h;
    }
};

void check_count() {
    for (const auto& c : count_cases) {
        Geometry g{first};
        g.tree(c);
        OA_CHECK(read_count(g.nodes, static_cast<size_t>(c.arg_0.offset) / 52) == c.result);
        OA_CHECK(render_count_model_pieces(slot(c.arg_0, first), g.hooks()) == c.result);
    }
}

void check_angles() {
    for (const auto& c : angles_cases) {
        KingdomsModelObject object{};
        object.draw_count = c.object_draw;
        object.bank = c.object_old[0];
        object.heading = c.object_old[1];
        object.pitch = c.object_old[2];
        object.root_piece = slot(c.object_root, first + 768);
        KingdomsUnit unit{};
        unit.bank = c.turn_value[0];
        unit.heading = c.turn_value[1];
        unit.pitch = c.turn_value[2];
        Piece root{};
        root.transform_stamp = c.root_stamp;
        root.flags = c.root_flags;
        auto old = bytes(object);
        auto previous = bytes(root);
        render_store_object_angles(object, root, unit);
        check_buffer(c, angles_changes, angles_object, old, bytes(object));
        check_buffer(c, angles_changes, angles_root, previous, bytes(root));
    }
}

/// Rejects a foreign slot or a link into the middle of a record before stamping it.
void check_link_bounds() {
    ModelState state{first};
    state.pieces.resize(1);
    for (const auto link : {first + 404, first + 461, first + 516}) {
        try {
            render_stamp_piece(state, link);
            OA_CHECK(false);
        } catch (const std::out_of_range&) {
            OA_CHECK(state.pieces.front().transform_stamp == 0);
        }
    }
}

void check_stamp() {
    for (const auto& c : stamp_cases) {
        ModelState state{first - 460};
        state.pieces.resize(4);
        auto& pieces = state.pieces;
        pieces[0].transform_stamp = c.pieces_stamp;
        pieces[0].sibling = slot(c.pieces_sibling, first);
        pieces[0].child = slot(c.pieces_child, first);
        pieces[1].transform_stamp = c.pieces_branch;
        pieces[1].sibling = slot(c.pieces_other, first);
        pieces[2].transform_stamp = c.pieces_last;
        auto before = piece_bytes(state);
        render_stamp_piece(state, slot(c.arg_0, first));
        check_buffer(c, stamp_changes, stamp_pieces, before, piece_bytes(state));
    }
}

void check_link() {
    for (const auto& c : link_cases) {
        Geometry g{first + 1024};
        g.tree(c);
        ModelState state{first};
        state.object.piece_count = c.state_count;
        state.pieces.resize(5);
        size_t index = 0;
        for (auto model : {c.state_m0, c.state_m1, c.state_m2, c.state_m3, c.state_m4})
            state.pieces[index++].model = slot(model, g.base);
        state.pieces[4].sibling = c.state_old[0];
        state.pieces[4].child = c.state_old[1];
        state.pieces[4].parent = c.state_old[2];
        auto before = model_bytes(state);
        const auto result =
            render_link_piece_tree(state, slot(c.arg_1, g.base), c.parent, g.hooks());
        OA_CHECK(result == slot(c.result, first));
        check_buffer(c, link_changes, link_state, before, model_bytes(state));
    }
}

void check_allocate() {
    for (const auto& c : allocate_cases) {
        Geometry g{first};
        g.tree(c);
        auto h = g.hooks();
        h.count = [](void* ctx, oa_ref32 root) {
            auto& geometry = *static_cast<Geometry*>(ctx);
            OA_CHECK(root == geometry.base);
            return read_count(geometry.nodes, 0);
        };
        h.point_list = [](void*, ModelState& state, oa_ref32 root, oa_ref32 parent) -> oa_ref32 {
            OA_CHECK(parent == 0 && root == first);
            const auto cleared = model_bytes(state);
            OA_CHECK(std::ranges::all_of(cleared, [](uint8_t v) { return v == 0; }));
            state.object.piece_count = static_cast<int32_t>(state.pieces.size());
            state.pieces.at(0).model = root;
            return state.reference + 460;
        };
        const auto calls = std::span(allocate_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls.size() == 2 && calls[0].called == allocate_calls_allocate &&
            calls[1].called == allocate_calls_points
        );
        const auto ref = slot(calls[0].result, first + 256);
        auto state = render_alloc_model_object_state(ref, slot(c.arg_0, first), c.palette, h);
        OA_CHECK(state->reference == slot(c.result, first + 256));
        OA_CHECK(model_bytes(*state).size() == static_cast<size_t>(calls[0].arguments[1].offset));
        OA_CHECK(slot(calls[1].arguments[0], ref) == state->reference);
        OA_CHECK(slot(calls[1].arguments[1], first) == state->pieces[0].model);
        OA_CHECK(calls[1].arguments[2].offset == 0);
        OA_CHECK(slot(calls[1].result, ref) == state->object.root_piece);
        ModelState before{};
        before.pieces.resize(state->pieces.size());
        before.object.transform_dirty = c.state_dirty;
        before.object.wake_emitter = c.state_wake;
        before.pieces[0].centre.x = static_cast<int32_t>(c.state_mark);
        check_buffer(c, allocate_changes, allocate_state, model_bytes(before), model_bytes(*state));
    }
}

/// Builds a stamped child and sibling with separate origins and one private vertex array.
struct Branch {
    ModelState state{};
    Geometry geometry{};
    oa_ref32 points{};

    Branch(const auto& c, oa_ref32 root, oa_ref32 nodes, oa_ref32 vertices)
        : geometry{nodes}, points(vertices) {
        state.reference = root - 460;
        state.pieces.resize(3);
        auto& piece = state.pieces[0];
        piece.model = slot(c.pieces_model, nodes);
        piece.centre = point(c.pieces_centre);
        piece.vertices = slot(c.pieces_points, points);
        piece.transform_stamp = c.pieces_stamp;
        piece.flags = c.pieces_flags;
        piece.sibling = slot(c.pieces_sibling, root);
        piece.child = slot(c.pieces_child, root);
        auto& child = state.pieces[1];
        child.model = slot(c.pieces_other, nodes);
        child.centre = point(c.pieces_child_centre);
        child.transform_stamp = c.pieces_child_stamp;
        child.flags = c.pieces_child_flags;
        auto& peer = state.pieces[2];
        peer.model = slot(c.pieces_peer, nodes);
        peer.centre = point(c.pieces_peer_centre);
        peer.transform_stamp = c.pieces_peer_stamp;
        geometry.nodes[0].vertex_count = c.nodes_count;
        geometry.nodes[0].offset = point(c.nodes_offset);
        geometry.nodes[0].vertices = slot(c.nodes_points, points + 256);
        geometry.source_slot = points + 256;
        auto& data = state.points[points];
        data = std::make_unique<Point[]>(2);
        data[0] = point(c.points_values);
        data[1] = point(c.points_values + 3);
    }

    Bytes vertices() const {
        auto& data = state.points.at(points);
        return bytes(std::array{data[0], data[1]});
    }
};

void check_restore() {
    for (const auto& c : restore_cases) {
        Branch b(c, first + 512, first + 768, first + 1024);
        b.geometry.source = {point(c.source_values), point(c.source_values + 3)};
        b.state.object.draw_count = c.object_draw;
        auto object = bytes(b.state.object);
        auto pieces = piece_bytes(b.state);
        auto vertices = b.vertices();
        render_restore_piece_points(
            b.state, slot(c.arg_1, first + 512), c.force != 0, b.geometry.hooks()
        );
        check_buffer(c, restore_changes, restore_object, object, bytes(b.state.object));
        check_buffer(c, restore_changes, restore_pieces, pieces, piece_bytes(b.state));
        check_buffer(c, restore_changes, restore_points, vertices, b.vertices());
        check_buffer(
            c, restore_changes, restore_source, bytes(c.source_values), bytes(b.geometry.source)
        );
    }
}

void check_compositions(
    const Geometry& g, const auto& c, const auto& calls, const ModelBasis& incoming
) {
    OA_CHECK(g.calls.size() == c.call_count);
    size_t i = 0;
    for (const auto& call : std::span(calls).subspan(c.first_call, c.call_count)) {
        const auto& observed = g.calls.at(i);
        OA_CHECK(call.argument_count == 8 && call.arguments[0].buffer == -2);
        for (size_t j = 0; j < 6; ++j)
            OA_CHECK(
                std::bit_cast<uint32_t>(observed.arguments[j]) == call.arguments[j + 1].offset
            );
        const bool original = i == 0 || call.arguments[7].buffer >= 0;
        OA_CHECK(observed.parent == (original ? incoming : answer));
        ++i;
    }
}

void check_basis() {
    using Bits = std::array<uint8_t, 48>;
    for (const auto& c : model_identity_cases) {
        Bits expected{};
        expected.fill(0xa5);
        auto basis = std::bit_cast<ModelBasis>(expected);
        for (const auto& change :
             std::span{model_identity_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == model_identity_output_matrix);
            expected.at(change.offset) = change.value;
        }
        present::core::render_write_identity_matrix(basis);
        OA_CHECK(std::bit_cast<Bits>(basis) == expected);
    }
    for (const auto& c : model_affine_cases) {
        Bits expected{};
        for (const auto& change :
             std::span{model_affine_changes}.subspan(c.first_change, c.change_count)) {
            OA_CHECK(change.buffer == model_affine_output_matrix);
            expected.at(change.offset) = change.value;
        }
        const auto parent = std::bit_cast<ModelBasis>(c.parent_matrix_values);
        for (const bool in_place : {false, true}) {
            ModelBasis result = in_place ? parent : ModelBasis{};
            render_affine_effect_matrix(
                result,
                std::bit_cast<float>(c.pitch),
                std::bit_cast<float>(c.heading),
                std::bit_cast<float>(c.bank),
                std::bit_cast<float>(c.x),
                std::bit_cast<float>(c.y),
                std::bit_cast<float>(c.z),
                in_place ? result : parent
            );
            OA_CHECK(std::bit_cast<Bits>(result) == expected);
        }
    }
}

void check_transform() {
    const auto run = [](const auto& c) {
        Branch b(c, first, first + 512, first + 768);
        auto& piece = b.state.pieces[0];
        piece.offset = point(c.pieces_offset);
        piece.pitch = c.pieces_angles[0];
        piece.heading = c.pieces_angles[1];
        piece.bank = c.pieces_angles[2];
        auto pieces = piece_bytes(b.state);
        auto vertices = b.vertices();
        auto parent = std::bit_cast<ModelBasis>(c.basis_values);
        auto hooks = b.geometry.hooks();
        if constexpr (!requires { c.call_count; })
            hooks.affine = nullptr;
        render_transform_piece(b.state, slot(c.arg_0, first), parent, hooks);
        if constexpr (requires { c.call_count; }) {
            check_buffer(c, transform_changes, transform_pieces, pieces, piece_bytes(b.state));
            check_buffer(c, transform_changes, transform_points, vertices, b.vertices());
            check_compositions(b.geometry, c, transform_calls, parent);
        } else {
            check_buffer(
                c, live_transform_changes, live_transform_pieces, pieces, piece_bytes(b.state)
            );
            check_buffer(c, live_transform_changes, live_transform_points, vertices, b.vertices());
        }
    };
    for (const auto& c : transform_cases)
        run(c);
    for (const auto& c : live_transform_cases)
        run(c);
}

void check_rotation() {
    const auto run = [](const auto& c, bool cached) {
        Geometry g{first + 1280};
        KingdomsUnit unit{};
        unit.bank = c.unit_angles[0];
        unit.heading = c.unit_angles[1];
        unit.pitch = c.unit_angles[2];
        unit.script_machine = slot(c.unit_machine, first + 512);
        ModelState state{unit.script_machine};
        state.pieces.resize(1);
        state.object.draw_count = c.state_draw;
        state.object.transform_dirty = c.state_dirty;
        state.object.bank = c.state_angles[0];
        state.object.heading = c.state_angles[1];
        state.object.pitch = c.state_angles[2];
        state.object.root_piece = slot(c.state_root, state.reference);
        auto& root = state.pieces[0];
        root.model = slot(c.state_model, g.base);
        root.offset = point(c.state_offset);
        root.transform_stamp = c.state_stamp;
        root.flags = c.state_flags;
        auto before = model_bytes(state);
        auto hooks = g.hooks();
        if constexpr (!requires { c.call_count; }) {
            hooks.identity = nullptr;
            hooks.affine = nullptr;
        }
        if (cached) {
            std::array<uint8_t, sizeof(KingdomsModelPiece)> storage{};
            auto& live = *new (storage.data()) KingdomsModelPiece(root);
            const auto base = state.reference + static_cast<oa_ref32>(sizeof(KingdomsModelObject));
            render_build_object_rotation(ModelView{state.object, storage, base}, unit, hooks);
            root = live;
        } else {
            render_build_object_rotation(state, unit, hooks);
        }
        if constexpr (requires { c.call_count; }) {
            check_buffer(c, rotate_changes, rotate_state, before, model_bytes(state));
            OA_CHECK(g.identities == (c.call_count ? 1u : 0u));
            check_compositions(g, c, rotate_calls, identity);
        } else {
            check_buffer(c, live_rotate_changes, live_rotate_state, before, model_bytes(state));
        }
    };
    for (const auto& c : rotate_cases) {
        run(c, false);
        run(c, true);
    }
    for (const auto& c : live_rotate_cases) {
        run(c, false);
        run(c, true);
    }
}

void check_build() {
    constexpr auto nodes = first + 768;
    constexpr auto unit_slot = first + 1024;
    constexpr auto definition_slot = first + 1536;
    constexpr auto shadow_slot = first + 2304;
    constexpr auto text = first + 3072;
    constexpr auto emitter_slot = first + 3328;
    constexpr oa_ref32 methods = 81;
    constexpr oa_ref32 head = 47;
    const auto run = [](const auto& c, auto& changes, int buffer, auto calls, BuildSlot& effect) {
        Geometry g{nodes};
        g.nodes[0].name = slot(c.nodes_first, text);
        g.nodes[0].child = slot(c.nodes_child, nodes);
        g.nodes[1].name = slot(c.nodes_second, text);
        auto h = g.hooks();
        h.count = [](void*, oa_ref32) -> uint32_t { return 2; };
        h.point_list =
            [](void* ctx, ModelState& state, oa_ref32 root, oa_ref32 parent) -> oa_ref32 {
            const auto& geometry = *static_cast<Geometry*>(ctx);
            OA_CHECK(parent == 0 && root == geometry.base);
            state.object.piece_count = 2;
            state.pieces[0].model = root;
            state.pieces[0].vertices = 735;
            state.pieces[0].child = state.reference + 516;
            state.pieces[1].model = geometry.nodes[0].child;
            state.pieces[1].vertices = 777;
            state.pieces[1].parent = state.reference + 460;
            return state.reference + 460;
        };
        h.name = [](void* ctx, oa_ref32 ref) -> std::string_view {
            auto& geometry = *static_cast<Geometry*>(ctx);
            ++geometry.orders;
            return geometry.strings + (ref - text);
        };
        KingdomsUnit unit{};
        unit.def = slot(c.unit_definition, definition_slot);
        unit.flags = c.unit_flags;
        KingdomsUnitDef definition{};
        definition.side = c.definition_side;
        definition.extent_min_x = c.definition_low[0];
        definition.extent_min_y = c.definition_low[1];
        definition.extent_min_z = c.definition_low[2];
        definition.extent_max_x = c.definition_high[0];
        definition.extent_or_model = c.definition_high[1];
        definition.extent_max_z = c.definition_high[2];
        definition.bmcode = c.definition_bm;
        definition.trait_flags = c.definition_traits;
        definition.shadow = slot(c.definition_shadow, shadow_slot);
        oa::formats::gaf::Sequence sequence{};
        sequence.repeat_flags = c.sequence_repeat;
        sequence.frames.resize(c.sequence_count);
        sequence.frames[0].duration = c.sequence_delay;
        const auto strings = std::bit_cast<std::array<char, 16>>(c.text_words);
        g.strings = strings.data();
        const std::string_view names[] = {
            strings.data() + c.names_slots[0].offset, strings.data() + c.names_slots[1].offset
        };
        UnitModel owner{
            slot(c.arg_2, unit_slot),
            unit,
            definition,
            std::span(names).first(static_cast<size_t>(c.script_count)),
            &sequence,
            c.detail != 0,
            c.low,
            c.high
        };
        auto state = render_build_unit_object_state(
            first, slot(c.arg_0, nodes), owner, effect.reference ? &effect : nullptr, h
        );
        OA_CHECK(g.orders == (c.script_count ? 3u : 0u));
        OA_CHECK(state->reference == slot(c.result, first));
        OA_CHECK(
            state->pieces[state->object.root_piece == first + 460 ? 0 : 1].model ==
            slot(calls[0].arguments[0], nodes)
        );
        OA_CHECK(state->object.palette_slot == calls[0].arguments[1].offset);
        OA_CHECK(calls[1].arguments[0].offset == sizeof(BuildEmitter));
        OA_CHECK(state->object.build_emitter == effect.reference);
        check_buffer(c, changes, buffer, Bytes(572), model_bytes(*state));
    };

    for (const auto& c : build_cases) {
        const auto calls = std::span(build_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(calls[0].called == build_calls_state && calls[1].called == build_calls_reserve);
        BuildSlot effect{slot(calls[1].result, emitter_slot), methods, head};
        run(c, build_changes, build_state, calls, effect);
        if (c.call_count == 3) {
            const auto& init = calls[2];
            OA_CHECK(init.called == build_calls_init && init.argument_count == 5);
            OA_CHECK(effect.reference == slot(init.arguments[0], emitter_slot));
            OA_CHECK(effect.emitter.owner == slot(init.arguments[1], unit_slot));
            OA_CHECK(effect.emitter.radius == static_cast<int32_t>(init.arguments[2].offset));
            OA_CHECK(effect.emitter.span == static_cast<int32_t>(init.arguments[3].offset));
            OA_CHECK(effect.emitter.capacity == static_cast<uint32_t>(init.arguments[4].offset));
            OA_CHECK(slot(init.result, emitter_slot) == effect.reference);
        }
    }

    for (const auto& c : construct_cases) {
        constexpr auto head_slot = first + 3584;
        const auto calls = std::span(construct_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(
            calls[0].called == construct_calls_state && calls[1].called == construct_calls_reserve
        );
        BuildSlot effect{slot(calls[1].result, emitter_slot), methods, head};
        effect.emitter.head = slot(c.emitter_head, head_slot);
        effect.emitter.live = c.emitter_count;
        effect.links = {slot(c.head_links[0], head_slot), slot(c.head_links[1], head_slot), {}};

        const auto expected = [&](int buffer, auto record) {
            auto data = bytes(record);
            apply_changes(c, construct_changes, buffer, data);
            std::memcpy(&record, data.data(), sizeof(record));
            return record;
        };
        auto emitter = expected(construct_emitter, effect.emitter);
        auto links = expected(construct_head, effect.links);
        // The owner supplies slots for the method table and the pool node.
        const auto owner_slot = [&](oa_ref32 ref) {
            return ref == slot(c.pool, head_slot) ? effect.head : ref;
        };
        if (emitter.methods)
            emitter.methods = effect.methods;
        emitter.head = owner_slot(emitter.head);
        links.next = owner_slot(links.next);
        links.previous = owner_slot(links.previous);

        run(c, construct_changes, construct_state, calls, effect);
        OA_CHECK(bytes(effect.emitter) == bytes(emitter));
        OA_CHECK(effect.links.next == links.next);
        OA_CHECK(effect.links.previous == links.previous);
    }
}

/// Observes release order without retaining references to the freed model.
struct ReleaseLog {
    std::array<const Point*, 3> arrays{};
    std::array<oa_ref32, 3> slots{};
    std::array<oa_ref32, 12> calls{};
    size_t count{};
    bool locked{};
};

ReleaseLog* active{};

} // namespace

void* operator new[](size_t size) {
    return ::operator new(size);
}

void operator delete[](void* memory) noexcept {
    if (active)
        for (size_t i = 0; i < 3; ++i)
            if (memory == active->arrays[i]) {
                active->calls[active->count++] = active->slots[i];
                active->arrays[i] = nullptr;
            }
    ::operator delete(memory);
}

void operator delete[](void* memory, size_t) noexcept {
    ::operator delete[](memory);
}

namespace {
void check_release() {
    for (const auto& c : release_cases) {
        ReleaseLog log{};
        auto state = std::make_unique<ModelState>();
        state->reference = slot(c.arg_0, first);
        auto& object = state->object;
        object.piece_count = c.state_count;
        state->pieces.resize(static_cast<size_t>(c.state_count));
        object.build_emitter = slot(c.state_emitters[0], first + 768);
        object.wake_emitter = slot(c.state_emitters[1], first + 768);
        object.smoke_emitter = slot(c.state_emitters[2], first + 768);
        object.spray_emitter = slot(c.state_emitters[3], first + 768);
        object.damage_flame_emitter = slot(c.state_emitters[4], first + 768);
        object.first_surface.resource = first + 36;
        object.second_surface.resource = first + 120;
        object.shadow.resource = first + 204;
        object.build_shimmer.resource = first + 288;
        log.slots = {c.state_first, c.state_second, c.state_third};
        for (size_t i = 0; i < state->pieces.size(); ++i) {
            state->pieces[i].vertices = log.slots[i];
            auto& array = state->points[log.slots[i]];
            array = std::make_unique<Point[]>(1);
            log.arrays[i] = array.get();
        }
        PieceHooks hooks{};
        hooks.context = &log;
        hooks.drop_emitter = [](void* ctx, oa_ref32 emitter, uint8_t flags) {
            auto& trace = *static_cast<ReleaseLog*>(ctx);
            trace.calls.at(trace.count++) = emitter;
            OA_CHECK(flags == 1);
            return emitter;
        };
        present::core::PictureHooks pictures{};
        pictures.context = &log;
        pictures.lock = [](void* ctx) { static_cast<ReleaseLog*>(ctx)->locked = true; };
        pictures.unlock = [](void* ctx) { static_cast<ReleaseLog*>(ctx)->locked = false; };
        pictures.release = [](void* ctx, oa_ref32& resource) {
            auto& trace = *static_cast<ReleaseLog*>(ctx);
            OA_CHECK(trace.locked);
            trace.calls.at(trace.count++) = resource;
            resource = 0;
        };
        using namespace oa::kingdoms::sim::core::cache;
        CacheBlock blocks[] = {
            {first + 44, 8}, {first + 128, 8}, {first + 212, 8}, {first + 296, 8}
        };
        ObjectCache cache{};
        cache.capacity = sizeof(blocks);
        cache.base = reinterpret_cast<uint8_t*>(blocks);
        active = &log;
        render_free_model_object_state(state, &cache, pictures, hooks);
        active = nullptr;
        for (const auto& block : blocks)
            OA_CHECK(block.owner == 0);
        OA_CHECK(!state && !log.locked);
        const auto calls = std::span(release_calls).subspan(c.first_call, c.call_count);
        OA_CHECK(log.count + 1 == calls.size());
        for (size_t i = 0; i + 1 < calls.size(); ++i) {
            const auto& call = calls[i];
            const auto base = call.called == release_calls_drop ? first + 768 : first;
            OA_CHECK(log.calls.at(i) == slot(call.arguments[0], base));
            if (call.called == release_calls_drop)
                OA_CHECK(call.arguments[1].offset == 1);
        }
        OA_CHECK(
            calls.back().called == release_calls_free &&
            slot(calls.back().arguments[0], first) == first
        );
    }
}
} // namespace

int main() {
    check_count();
    check_angles();
    check_stamp();
    check_link_bounds();
    check_link();
    check_allocate();
    check_restore();
    check_basis();
    check_transform();
    check_rotation();
    check_build();
    check_release();
    return oa::test::check_exit_status();
}
