// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check model links, per-piece ordering and the bytes left in the loaded tree.
#include "oa/kingdoms/present/model/geometry.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/test/check.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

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

// Reference cases, generated: set rtgjvkqynk, 4 cases. Do not edit by hand.
enum RelocateBuffer : int8_t { relocate_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RelocateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct RelocateCase {
    const char* name{};
    RelocateRef base{};
    RelocateRef root{};
    int32_t file_root[13]{};
    int32_t file_child[13]{};
    int32_t file_sibling[13]{};
    int32_t file_tip[13]{};
    int32_t file_faces[16]{};
    int32_t file_points[6]{};
    int32_t file_indices[2]{};
    int32_t file_words[3]{};
    int32_t file_names[3]{};
    /// Index into relocate_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into relocate_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

inline constexpr RelocateCase relocate_cases[] = {
    {"empty arrays",
     {relocate_file, 0},
     {relocate_file, 0},
     {1, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0},
     {0, 0, 0},
     {0, 0, 0},
     0,
     4,
     0,
     1},
    {"empty face",
     {relocate_file, 0},
     {relocate_file, 0},
     {1, 0, 1, 0, -5, 6, 7, 316, 0, 0, 208, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {53, 0, 0, 0, 0, 43, -57, 7, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0},
     {0, 0},
     {0, 0, 0},
     {65, 0, 0},
     4,
     8,
     1,
     1},
    {"two faces and optional data",
     {relocate_file, 0},
     {relocate_file, 0},
     {1, 2, 2, -1, -1, 2, 3, 316, 320, 272, 208, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
     {12, 3, 304, 296, 324, 11, -39, -23, 76, 1, 0, 302, 0, 17, 27, 5},
     {4, -7, 8, -9, 10, 11},
     {65536, 65537},
     {37, 38, 39},
     {97, 98, 99},
     12,
     16,
     2,
     1},
    {"sibling subtree before child",
     {relocate_file, 0},
     {relocate_file, 0},
     {1, 0, 0, 0, 0, 0, 0, 0, 316, 0, 208, 104, 52},
     {1, 0, 0, -1, 0, 0, 0, 320, 0, 272, 0, 0, 0},
     {1, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0, 156},
     {1, 2, 1, -1, 0, -4, 0, 0, 0, 272, 208, 0, 0},
     {18, 1, 0, 296, 324, 33, 34, 3, 0, 0, 0, 0, 0, 0, 0, 0},
     {8, 10, 12, 14, -12, 19},
     {1, 0},
     {0, 0, 0},
     {100, 101, 102},
     28,
     30,
     3,
     4},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RelocateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr RelocateChange relocate_changes[] = {
    {relocate_file, 37, 0x10},  {relocate_file, 39, 0x38},  {relocate_file, 41, 0x10},
    {relocate_file, 43, 0x38},  {relocate_file, 29, 0x11},  {relocate_file, 31, 0x38},
    {relocate_file, 37, 0x10},  {relocate_file, 39, 0x38},  {relocate_file, 41, 0x10},
    {relocate_file, 43, 0x38},  {relocate_file, 221, 0x10}, {relocate_file, 223, 0x38},
    {relocate_file, 29, 0x11},  {relocate_file, 31, 0x38},  {relocate_file, 33, 0x11},
    {relocate_file, 35, 0x38},  {relocate_file, 37, 0x11},  {relocate_file, 39, 0x38},
    {relocate_file, 41, 0x10},  {relocate_file, 43, 0x38},  {relocate_file, 217, 0x11},
    {relocate_file, 219, 0x38}, {relocate_file, 221, 0x11}, {relocate_file, 223, 0x38},
    {relocate_file, 225, 0x11}, {relocate_file, 227, 0x38}, {relocate_file, 253, 0x11},
    {relocate_file, 255, 0x38}, {relocate_file, 33, 0x11},  {relocate_file, 35, 0x38},
    {relocate_file, 37, 0x10},  {relocate_file, 39, 0x38},  {relocate_file, 41, 0x10},
    {relocate_file, 43, 0x38},  {relocate_file, 45, 0x10},  {relocate_file, 47, 0x38},
    {relocate_file, 49, 0x10},  {relocate_file, 51, 0x38},  {relocate_file, 81, 0x11},
    {relocate_file, 83, 0x38},  {relocate_file, 89, 0x11},  {relocate_file, 91, 0x38},
    {relocate_file, 93, 0x10},  {relocate_file, 95, 0x38},  {relocate_file, 141, 0x10},
    {relocate_file, 143, 0x38}, {relocate_file, 145, 0x10}, {relocate_file, 147, 0x38},
    {relocate_file, 153, 0x10}, {relocate_file, 155, 0x38}, {relocate_file, 193, 0x11},
    {relocate_file, 195, 0x38}, {relocate_file, 197, 0x10}, {relocate_file, 199, 0x38},
    {relocate_file, 221, 0x11}, {relocate_file, 223, 0x38}, {relocate_file, 225, 0x11},
    {relocate_file, 227, 0x38},
};

enum RelocateCalled : uint8_t { relocate_calls_sort_faces };

/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RelocateCall {
    RelocateCalled called{};
    uint8_t argument_count{};
    RelocateRef arguments[1]{};
    RelocateRef result{};
};

inline constexpr RelocateCall relocate_calls[] = {
    {relocate_calls_sort_faces, 1, {{relocate_file, 0}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 0}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 0}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 156}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 104}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 52}}, {-1, 0}},
    {relocate_calls_sort_faces, 1, {{relocate_file, 0}}, {-1, 0}},
};
// End of reference cases rtgjvkqynk.

// Reference cases, generated: set ghsvqxygmt, 1 case. Do not edit by hand.
enum SelectedBuffer : int8_t { selected_file };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SelectedRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SelectedCase {
    const char* name{};
    SelectedRef base{};
    SelectedRef root{};
    int32_t file_root[13]{};
    int32_t file_faces[16]{};
    /// Index into selected_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SelectedCase selected_cases[] = {
    {"select second face",
     {selected_file, 0},
     {selected_file, 0},
     {1, 0, 2, 1, 0, 0, 0, 0, 0, 0, 52, 0, 0},
     {15, 0, 0, 0, 0, 18, 55, 7, 98, 0, 0, 0, 0, 33, 77, 13},
     0,
     17},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SelectedChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SelectedChange selected_changes[] = {
    {selected_file, 12, 0x00},
    {selected_file, 37, 0x10},
    {selected_file, 39, 0x38},
    {selected_file, 41, 0x10},
    {selected_file, 43, 0x38},
    {selected_file, 52, 0x62},
    {selected_file, 65, 0x10},
    {selected_file, 67, 0x38},
    {selected_file, 72, 0x21},
    {selected_file, 76, 0x4d},
    {selected_file, 80, 0x0d},
    {selected_file, 84, 0x0f},
    {selected_file, 97, 0x10},
    {selected_file, 99, 0x38},
    {selected_file, 104, 0x12},
    {selected_file, 108, 0x37},
    {selected_file, 112, 0x07},
};
// End of reference cases ghsvqxygmt.

namespace model = oa::kingdoms::present::model;
using oa::base::bytes::DecodeCode;
using oa::base::bytes::store_le32;
using Node = oa::kingdoms::KingdomsModelNode;
using Face = oa::kingdoms::KingdomsModelFace;
constexpr uint32_t file_base = 939528192;

/// Assembles the little-endian input from its successive groups of words.
template <std::size_t... Counts>
auto make_file(const int32_t (&... groups)[Counts]) {
    std::array<uint8_t, (Counts + ...) * sizeof(int32_t)> bytes{};
    auto* out = bytes.data();
    const auto append = [&](const auto& group) {
        for (const auto word : group) {
            store_le32(out, static_cast<uint32_t>(word));
            out += sizeof(word);
        }
    };
    (append(groups), ...);
    return bytes;
}

/// Applies only the recorded changes so every other byte must stay intact.
template <class Case, class Change, class File>
auto expected_file(const Case& sample, const Change* changes, File file) {
    OA_CHECK(sample.root.buffer == 0 && sample.root.offset == 0);
    OA_CHECK(sample.base.buffer == 0 && sample.base.offset == 0);
    for (const auto& change : std::span(changes + sample.first_change, sample.change_count)) {
        OA_CHECK(change.buffer == 0);
        file.at(change.offset) = change.value;
    }
    return file;
}

auto tree_file(const RelocateCase& sample) {
    return make_file(
        sample.file_root,
        sample.file_child,
        sample.file_sibling,
        sample.file_tip,
        sample.file_faces,
        sample.file_points,
        sample.file_indices,
        sample.file_words,
        sample.file_names
    );
}

void check_relocation() {
    for (const auto& sample : relocate_cases) {
        auto file = tree_file(sample);
        const auto expected = expected_file(sample, relocate_changes, file);
        auto calls = std::span(relocate_calls).subspan(sample.first_call, sample.call_count);
        const auto order = [](void* context, uint32_t ref, Node& node, std::span<Face> faces) {
            auto& remaining = *static_cast<std::span<const RelocateCall>*>(context);
            OA_CHECK(!remaining.empty());
            if (remaining.empty())
                return;
            const auto& call = remaining.front();
            OA_CHECK(call.called == relocate_calls_sort_faces && call.argument_count == 1);
            OA_CHECK(call.arguments[0].buffer == relocate_file);
            OA_CHECK(ref == file_base + call.arguments[0].offset);
            OA_CHECK(node.face_count == static_cast<int32_t>(faces.size()));
            remaining = remaining.subspan(1);
        };
        const auto error = model::fs_relocate_object3d_tree(file_base, file, {&calls, order});
        OA_CHECK(error.code == DecodeCode::none);
        OA_CHECK(calls.empty());
        OA_CHECK(file == expected);
    }
}

void check_selection_writeback() {
    for (const auto& sample : selected_cases) {
        auto file = make_file(sample.file_root, sample.file_faces);
        const auto expected = expected_file(sample, selected_changes, file);
        const auto order = [](void*, uint32_t, Node& node, std::span<Face> faces) {
            OA_CHECK(node.selection_face == 1 && faces.size() == 2);
            if (faces.size() == 2) {
                std::swap(faces[0], faces[1]);
                node.selection_face = 0;
            }
        };
        const auto error = model::fs_relocate_object3d_tree(file_base, file, {nullptr, order});
        OA_CHECK(error.code == DecodeCode::none);
        OA_CHECK(file == expected);
    }
}

void check_optional_data_bounds() {
    const auto& sample = relocate_cases[2];
    auto file = tree_file(sample);
    const auto reject = [](auto input, uint32_t at) {
        const auto before = input;
        const auto error = model::fs_relocate_object3d_tree(file_base, input, {});
        OA_CHECK(error.code == DecodeCode::truncated && error.offset == at);
        OA_CHECK(input == before);
        // The default reader leaves these two slots alone.
        OA_CHECK(oa::formats::objects3d::load_3do(std::as_bytes(std::span(input))).ok());
    };
    auto short_string = file;
    store_le32(short_string.data() + offsetof(Node, secondary_string), 328);
    reject(short_string, 328);
    store_le32(file.data() + 4 * sizeof(Node) + offsetof(Face, corner_words), 317);
    reject(file, 317);

    for (const auto length : {4095u, 4096u}) {
        std::vector<uint8_t> named(sizeof(Node));
        store_le32(named.data(), 1);
        store_le32(named.data() + offsetof(Node, secondary_string), 52);
        named.insert(named.end(), length, 's');
        named.push_back(0);
        std::vector<oa::formats::objects3d::ObjectOffsets> positions(1);
        const auto decoded =
            oa::formats::objects3d::load_3do(std::as_bytes(std::span(named)), &positions);
        if (length == 4095) {
            OA_CHECK(decoded.ok() && positions.size() == 1);
        } else {
            OA_CHECK(!decoded.ok() && decoded.error.code == DecodeCode::limit_exceeded);
        }
    }
}

#ifndef _WIN32
void check_missing_ordering() {
    const auto child = fork();
    OA_CHECK(child >= 0);
    if (child == 0) {
        auto file = make_file(relocate_cases[0].file_root);
        (void)model::fs_relocate_object3d_tree(file_base, file, {});
        _exit(1);
    }
    if (child > 0) {
        int status{};
        OA_CHECK(waitpid(child, &status, 0) == child);
        OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
    }
}
#endif

void check_piece_count() {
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
}
} // namespace

int main() {
    check_piece_count();
    check_relocation();
    check_selection_writeback();
    check_optional_data_bounds();
#ifndef _WIN32
    check_missing_ordering();
#endif
    return oa::test::check_exit_status();
}
