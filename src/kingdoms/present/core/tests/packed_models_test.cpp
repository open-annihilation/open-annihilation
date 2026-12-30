// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Model packing and bounds, and shared draws.
#include "oa/kingdoms/present/core.hpp"

#include "oa/base/geometry.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"
#include "picture_cases.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <stdexcept>

namespace {
using namespace oa::kingdoms::present::core;
using oa::kingdoms::oa_ref32;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/packed_models_test.txt"
};

enum NodeSizeBuffer : int8_t { node_size_tree };

struct NodeSizeCase {
    oa::test::Ref tree_arg{};
    int32_t tree_vertex_count{};
    int32_t tree_faces{};
    oa::test::Ref tree_name{};
    oa::test::Ref tree_extra{};
    oa::test::Ref tree_vertices{};
    oa::test::Ref tree_primitives{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    oa::test::Ref tree_data{};
    oa::test::Ref tree_indices{};
    oa::test::Ref tree_texture{};
    oa::test::Ref tree_pair{};
    uint32_t result{};
};

inline const auto& node_size_cases = reference_file.cases<NodeSizeCase, 5>("node_size");

enum PackNodeBuffer : int8_t { pack_node_packed, pack_node_tree };

struct PackNodeCase {
    oa::test::Ref packed_arg{};
    oa::test::Ref tree_arg{};
    int32_t tree_vertex_count{};
    int32_t tree_faces{};
    oa::test::Ref tree_name{};
    oa::test::Ref tree_extra{};
    oa::test::Ref tree_vertices{};
    oa::test::Ref tree_primitives{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    oa::test::Ref tree_data{};
    oa::test::Ref tree_indices{};
    oa::test::Ref tree_texture{};
    oa::test::Ref tree_pair{};
    oa::test::Ref result{};
    /// Index into pack_node_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& pack_node_cases = reference_file.cases<PackNodeCase, 4>("pack_node");
inline const auto& pack_node_changes = reference_file.changes<707>("pack_node");

enum BoundsBuffer : int8_t { bounds_tree, bounds_points };

struct BoundsCase {
    oa::test::Ref tree_arg{};
    oa::test::Ref points_arg{};
    oa::test::Ref minimum{};
    oa::test::Ref maximum{};
    int32_t recurse{};
    int32_t tree_count{};
    int32_t tree_delta[3]{};
    oa::test::Ref tree_vertices{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    oa::test::Ref tree_left{};
    oa::test::Ref tree_below{};
    int32_t points_origin[3]{};
    int32_t points_low[3]{};
    int32_t points_high[3]{};
    /// Index into bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& bounds_cases = reference_file.cases<BoundsCase, 5>("bounds");
inline const auto& bounds_changes = reference_file.changes<29>("bounds");

enum InsideBuffer : int8_t { inside_inner, inside_outer };

struct InsideCase {
    oa::test::Ref inner_arg{};
    oa::test::Ref outer_arg{};
    int32_t inner_edges[4]{};
    int32_t outer_edges[4]{};
    uint8_t result{};
};

inline const auto& inside_cases = reference_file.cases<InsideCase, 10>("inside");

enum ShiftBuffer : int8_t { shift_dst, shift_src, shift_out, shift_pixels };

struct ShiftCase {
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref dst_pixels{};
    int32_t dst_size[3]{};
    oa::test::Ref src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t pixels_data[15]{};
    /// Index into shift_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shift_cases = reference_file.cases<ShiftCase, 5>("shift");
inline const auto& shift_changes = reference_file.changes<25>("shift");

enum ClearSurfaceBuffer : int8_t { clear_surface_surface, clear_surface_plane };

struct ClearSurfaceCase {
    const char* name{};
    oa::test::Ref surface_arg{};
    uint32_t color{};
    int32_t surface_width{};
    int32_t surface_height{};
    int32_t surface_pitch{};
    oa::test::Ref surface_pixels{};
    int32_t surface_after_pixels{};
    int32_t surface_before_origin{};
    int16_t surface_origin_x{};
    int16_t surface_origin_y{};
    int32_t surface_clip_x1{};
    int32_t surface_clip_y1{};
    int32_t surface_clip_x2{};
    int32_t surface_clip_y2{};
    uint32_t surface_flags{};
    uint32_t result{};
    /// Index into clear_surface_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& clear_surface_cases = reference_file.cases<ClearSurfaceCase, 4>("clear_surface");
inline const auto& clear_surface_changes = reference_file.changes<51>("clear_surface");

enum ShiftOverlapBuffer : int8_t { shift_overlap_dst, shift_overlap_src, shift_overlap_out };

struct ShiftOverlapCase {
    const char* name{};
    oa::test::Ref dst_arg{};
    oa::test::Ref src_arg{};
    int32_t x{};
    int32_t y{};
    oa::test::Ref dst_pixels{};
    int32_t dst_size[3]{};
    oa::test::Ref src_pixels{};
    int32_t src_size[3]{};
    int16_t src_hot[2]{};
    uint8_t out_seed[4]{};
    /// Index into shift_overlap_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& shift_overlap_cases = reference_file.cases<ShiftOverlapCase, 1>("shift_overlap");
inline const auto& shift_overlap_changes = reference_file.changes<4>("shift_overlap");

// clang-format off
enum NodeBoundsBuffer : int8_t { node_bounds_tree, node_bounds_points };

struct NodeBoundsCase {
    oa::test::Ref tree_arg{};
    oa::test::Ref minimum{};
    oa::test::Ref maximum{};
    int32_t recurse{};
    int32_t tree_count{};
    int32_t tree_delta[3]{};
    oa::test::Ref tree_vertices{};
    oa::test::Ref tree_sibling{};
    oa::test::Ref tree_child{};
    oa::test::Ref tree_left{};
    oa::test::Ref tree_below{};
    int32_t points_origin[3]{};
    int32_t points_low[3]{};
    int32_t points_high[3]{};
    /// Index into node_bounds_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& node_bounds_cases = reference_file.cases<NodeBoundsCase, 5>("node_bounds");
inline const auto& node_bounds_changes = reference_file.changes<49>("node_bounds");

// clang-format on

/// Applies a case's edits to a complete image, including the bytes that must stay unchanged.
template <class Case, class Change>
void apply_changes(const Case& c, const Change* changes, int buffer, void* data, size_t size) {
    auto* bytes = static_cast<uint8_t*>(data);
    for (uint32_t i = 0; i < c.change_count; ++i) {
        const auto& change = changes[c.first_change + i];
        if (change.buffer == buffer) {
            OA_CHECK(change.offset < size);
            if (change.offset < size)
                bytes[change.offset] = change.value;
        }
    }
}

// First block of the test's reference space. Stored references name consecutive bytes.
constexpr oa_ref32 block_base = 0x38001000;

/// Returns the offset used to name a part of the input tree.
template <class Ref>
oa_ref32 offset_of(Ref value) {
    return static_cast<oa_ref32>(value.offset);
}

/// The loaded tree is one block. A zero link means there is no such part.
PictureAccess tree_access(void* tree) {
    return {
        tree,
        [](void* p, oa_ref32 ref) {
            OA_CHECK(ref != 0);
            return static_cast<uint8_t*>(p) + ref;
        },
        nullptr
    };
}

struct Pieces {
    PackedNode root{};
    PackedNode sibling{};
    PackedNode child{};
    char names[24]{};
    PackedFace faces[2]{};
    uint32_t corners[3]{};
    uint16_t indices[5]{};
    char texture[6]{};
    ModelPoint vertices[3]{};
};

/// Builds the input tree with optional names and both forms of face.
template <class Case>
Pieces make_pieces(const Case& c) {
    Pieces pieces{};
    auto& root = pieces.root;
    root.vertex_count = c.tree_vertex_count;
    root.face_count = c.tree_faces;
    root.name = offset_of(c.tree_name);
    root.secondary_name = offset_of(c.tree_extra);
    root.vertices = offset_of(c.tree_vertices);
    root.faces = offset_of(c.tree_primitives);
    root.sibling = offset_of(c.tree_sibling);
    root.child = offset_of(c.tree_child);
    if (root.child) {
        root.signature = 1;
        root.selection_face = -1;
        root.offset = {2, -9, 7};
        pieces.child.signature = 99;
        pieces.child.selection_face = 21;
        pieces.sibling.signature = 7;
        pieces.sibling.selection_face = 9;
    }
    if (root.face_count) {
        std::memcpy(pieces.names, "quad\0abc", 9);
        pieces.faces[0] = {
            53,
            3,
            offset_of(c.tree_data),
            offset_of(c.tree_indices),
            offset_of(c.tree_texture),
            123,
            234,
            1
        };
        pieces.faces[1] = {45, 2, 0, offset_of(c.tree_pair)};
        pieces.corners[0] = 4;
        pieces.corners[1] = 22;
        pieces.corners[2] = 35;
        const uint16_t indices[]{1, 2, 3, 5, 4};
        std::copy_n(indices, 5, pieces.indices);
        std::memcpy(pieces.texture, "brick", 6);
        pieces.vertices[0] = {5, -30, 11};
        pieces.vertices[1] = {-3, 8, 22};
        pieces.vertices[2] = {32, 1, -4};
    }
    return pieces;
}

/// Checks all rewritten references, untouched padding and the first free byte.
void check_packing() {
    for (const auto& c : node_size_cases) {
        auto tree = make_pieces(c);
        OA_CHECK(render_packed_node_size(tree.root, tree_access(&tree)) == c.result);
    }
    for (const auto& c : pack_node_cases) {
        auto tree = make_pieces(c);
        const auto original = tree;
        std::array<uint8_t, 380> out{};
        out.fill(0xa5);
        auto expected = out;
        apply_changes(c, pack_node_changes, pack_node_packed, expected.data(), expected.size());
        const auto length = offset_of(c.result);
        auto destination = std::span(out).first(length);
        const auto next =
            render_relocate_packed_node(destination, block_base, tree.root, tree_access(&tree));
        OA_CHECK(next == block_base + offset_of(c.result));
        OA_CHECK(out == expected);
        bool refused = false;
        try {
            (void)render_relocate_packed_node(
                destination.first(length - 1), block_base, tree.root, tree_access(&tree)
            );
        } catch (const std::length_error&) {
            refused = true;
        }
        OA_CHECK(refused);
        OA_CHECK(std::memcmp(&original, &tree, sizeof tree) == 0);
    }
}

/// Returns one point of a bounds case.
ModelPoint point(const int32_t* values) {
    return {values[0], values[1], values[2]};
}

/// Checks the vertex threshold, offset inheritance and wrapping additions.
template <class Cases, class Changes, class Measure>
void check_bounds(const Cases& cases, const Changes& changes, int buffer, Measure measure) {
    struct Tree {
        PackedNode root{};
        PackedNode sibling{};
        PackedNode child{};
        ModelPoint vertices[10]{
            {7, -8, 11},
            {-4, 5, -6},
            {15, -18, -23},
            {90, -90, 90},
            {1, 2, 3},
            {4, 5, 6},
            {-110, 110, -110},
            {7, 8, 9},
            {10, 11, 12},
            {222, 333, 444}
        };
    };

    for (const auto& c : cases) {
        Tree tree{};
        tree.root.vertex_count = c.tree_count;
        tree.root.offset = point(c.tree_delta);
        tree.root.vertices = offset_of(c.tree_vertices);
        tree.root.sibling = offset_of(c.tree_sibling);
        tree.root.child = offset_of(c.tree_child);
        tree.sibling.vertex_count = 3;
        tree.sibling.offset = {10, -20, 30};
        tree.sibling.vertices = offset_of(c.tree_left);
        tree.child.vertex_count = 3;
        tree.child.offset = {-40, 50, -60};
        tree.child.vertices = offset_of(c.tree_below);
        std::array<ModelPoint, 3> box{
            point(c.points_origin), point(c.points_low), point(c.points_high)
        };
        auto expected = box;
        apply_changes(c, changes, buffer, expected.data(), sizeof expected);
        measure(tree.root, box, c.recurse, tree_access(&tree));
        OA_CHECK(std::memcmp(box.data(), expected.data(), sizeof box) == 0);
    }
}

/// Checks the whole descriptor, including an idle lock that must leave the output alone.
void check_display() {
    using picture_cases::Buffers;
    for (const auto& c : clear_surface_cases) {
        Buffers memory;
        memory.add(48, 0);
        memory.add(40, 0x11);
        auto& surface = memory.record<PictureSurface>(clear_surface_surface);
        surface = {
            c.surface_width,
            c.surface_height,
            c.surface_pitch,
            Buffers::reference(c.surface_pixels.buffer, c.surface_pixels.offset),
            c.surface_after_pixels,
            c.surface_before_origin,
            c.surface_origin_x,
            c.surface_origin_y,
            {c.surface_clip_x1, c.surface_clip_y1, c.surface_clip_x2, c.surface_clip_y2},
            c.surface_flags
        };
        const auto before = memory;
        OA_CHECK(
            render_fill_surface(picture_cases::access_for(memory), surface, c.color) ==
            static_cast<int32_t>(c.result)
        );
        OA_CHECK(
            picture_cases::matches(
                before, memory, clear_surface_changes, c.first_change, c.change_count
            )
        );
    }
}

/// Checks overlapping planes where a byte copy would repeat the first colour.
void check_overlap() {
    for (const auto& c : shift_overlap_cases) {
        picture_cases::Buffers memory;
        memory.add(32, 0xa5);
        auto& bytes = memory.bytes[0];
        std::copy_n(c.out_seed, 4, bytes.begin() + c.src_pixels.offset);
        auto expected = bytes;
        apply_changes(
            c, shift_overlap_changes, shift_overlap_out, expected.data(), expected.size()
        );
        PictureSurface dst{
            c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, c.dst_pixels.offset)
        };
        PictureSurface src{
            c.src_size[0], c.src_size[1], c.src_size[2], memory.reference(0, c.src_pixels.offset)
        };
        src.origin_x = c.src_hot[0];
        src.origin_y = c.src_hot[1];
        render_blit_origin_shifted_rect(picture_cases::access_for(memory), dst, src, c.x, c.y);
        OA_CHECK(bytes == expected);
    }
}

/// Runs the two origin-relative copies and the explicit keyed rectangle.
template <class Case, class Change>
void check_copy(const Case& c, const Change* changes) {
    picture_cases::Buffers memory;
    memory.add(32, 0xa5);
    memory.add(20, 0);
    std::copy_n(c.pixels_data, 15, memory.bytes[1].begin());
    auto expected = memory.bytes[0];
    apply_changes(c, changes, c.dst_pixels.buffer, expected.data(), expected.size());
    const auto access = picture_cases::access_for(memory);
    PictureSurface dst{c.dst_size[0], c.dst_size[1], c.dst_size[2], memory.reference(0, 0)};
    PictureSurface src{c.src_size[0], c.src_size[1], c.src_size[2], memory.reference(1, 0)};
    src.origin_x = c.src_hot[0];
    src.origin_y = c.src_hot[1];
    render_blit_origin_shifted_rect(access, dst, src, c.x, c.y);
    OA_CHECK(memory.bytes[0] == expected);
}

/// Checks the inclusive rectangle, lock result, pitched copies and a complete tile.
void check_shared_draws() {
    for (const auto& c : inside_cases) {
        const auto* a = c.inner_edges;
        const auto* b = c.outer_edges;
        const oa::Rect32 inner{a[0], a[1], a[2], a[3]}, outer{b[0], b[1], b[2], b[3]};
        OA_CHECK(oa::base::geometry::rect_contains_rect(&inner, &outer) == (c.result != 0));
    }
    check_display();
    check_overlap();
    for (const auto& c : shift_cases)
        check_copy(c, shift_changes);
}

} // namespace

void check_packed_models() {
    check_packing();
    check_bounds(
        bounds_cases,
        bounds_changes,
        bounds_points,
        [](const auto& root, auto& box, int recurse, const auto& access) {
            render_accumulate_bounds(root, box[0], box[1], box[2], recurse, access);
        }
    );
    check_bounds(
        node_bounds_cases,
        node_bounds_changes,
        node_bounds_points,
        [](const auto& root, auto& box, int recurse, const auto& access) {
            render_node_bounds(root, box[1], box[2], recurse, access);
        }
    );
    check_shared_draws();
}
