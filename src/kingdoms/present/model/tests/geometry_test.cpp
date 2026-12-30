// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check model links, per-piece ordering and the bytes left in the loaded tree.
#include "oa/kingdoms/present/model/geometry.hpp"

#include "oa/base/bytes.hpp"
#include "oa/formats/objects3d.hpp"
#include "oa/kingdoms/core/combat/model.h"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace {
inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/model/tests/cases/geometry_test.txt"
};

enum PieceCountBuffer : int8_t { piece_count_nodes };

struct PieceCountCase {
    const char* name{};
    oa::test::Ref root{};
    oa::test::Ref nodes_sibling{};
    oa::test::Ref nodes_child{};
    uint32_t result{};
};

inline const auto& piece_count_cases = reference_file.cases<PieceCountCase, 4>("piece_count");

enum RelocateBuffer : int8_t { relocate_file };

struct RelocateCase {
    const char* name{};
    oa::test::Ref base{};
    oa::test::Ref root{};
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

enum RelocateCalled : uint8_t { relocate_calls_sort_faces };

using RelocateCall = oa::test::Call<RelocateCalled, 1>;

inline const auto& relocate_cases = reference_file.cases<RelocateCase, 4>("relocate");
inline const auto& relocate_changes = reference_file.changes<58>("relocate");
inline const auto& relocate_calls = reference_file.calls<RelocateCalled, 1, 7>("relocate");

enum SelectedBuffer : int8_t { selected_file };

struct SelectedCase {
    const char* name{};
    oa::test::Ref base{};
    oa::test::Ref root{};
    int32_t file_root[13]{};
    int32_t file_faces[16]{};
    /// Index into selected_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& selected_cases = reference_file.cases<SelectedCase, 1>("selected");
inline const auto& selected_changes = reference_file.changes<17>("selected");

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
        const auto error = model::fs_relocate_object3d_tree(file_base, file);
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

void check_piece_count() {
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
    return oa::test::check_exit_status();
}
