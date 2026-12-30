// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/picture_plane.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace core = oa::kingdoms::present::core;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/picture_plane_test.txt"};

enum PicturePlaneBuffer : int8_t { picture_plane_label, picture_plane_block };

struct PicturePlaneCase {
    oa::test::Ref label_arg{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref result{};
    /// Index into picture_plane_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into picture_plane_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum PicturePlaneCalled : uint8_t { picture_plane_calls_allocate };

inline const auto& picture_plane_cases = reference_file.cases<PicturePlaneCase, 6>("picture_plane");
inline const auto& picture_plane_changes = reference_file.changes<115>("picture_plane");
inline const auto& picture_plane_calls = reference_file.calls<PicturePlaneCalled, 2, 6>("picture_plane");

// clang-format on

struct Allocation {
    char label[8]{};
    void* block{};
    std::size_t bytes{};
    bool fail{};
    int calls{};
    int references{};
};

/// Fill the entire block so that the retained key and untouched rows are visible.
void* allocate(void* context, const char* name, std::size_t bytes) {
    auto& state = *static_cast<Allocation*>(context);
    OA_CHECK(name == state.label);
    ++state.calls;
    state.bytes = bytes;
    if (state.fail)
        return nullptr;
    state.block = std::malloc(bytes);
    if (state.block)
        std::memset(state.block, 0x7d, bytes);
    return state.block;
}

/// Name the first byte after the picture header.
uint32_t refer(void* context, const void* pixels) {
    auto& state = *static_cast<Allocation*>(context);
    ++state.references;
    OA_CHECK(pixels == static_cast<uint8_t*>(state.block) + sizeof(core::Picture));
    return 1;
}

/// Check the allocation request, the picture descriptor and every pixel.
void run(const PicturePlaneCase& row) {
    Allocation state;
    core::PictureAccess access{&state, nullptr, refer};
    state.fail = row.result.buffer == -1;
    auto* picture = core::render_alloc_picture_plane(
        state.label, row.width, row.height, access, allocate, &state
    );
    OA_CHECK(row.call_count == 1 && state.calls == 1);
    const auto& call = picture_plane_calls[row.first_call];
    OA_CHECK(call.called == picture_plane_calls_allocate && call.argument_count == 2);
    OA_CHECK(
        call.arguments[0].buffer == row.label_arg.buffer &&
        call.arguments[0].offset == row.label_arg.offset
    );
    OA_CHECK(
        call.arguments[1].buffer == -1 &&
        call.arguments[1].offset == static_cast<int64_t>(state.bytes)
    );
    if (state.fail) {
        OA_CHECK(!picture && state.references == 0 && row.change_count == 0);
        OA_CHECK(call.result.buffer == -1 && call.result.offset == 0);
        return;
    }
    OA_CHECK(state.references == 1);
    OA_CHECK(call.result.buffer == picture_plane_block && call.result.offset == 0);
    OA_CHECK(row.result.buffer == call.result.buffer && row.result.offset == call.result.offset);
    OA_CHECK(picture && picture == state.block);
    if (!picture)
        return;
    std::vector<uint8_t> expected(state.bytes, 0x7d);
    for (auto change :
         std::span{picture_plane_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == picture_plane_block);
        expected.at(change.offset) = change.value;
    }
    core::Picture header{};
    std::memcpy(&header, expected.data(), sizeof(header));
    // The reference block starts on a 256-byte boundary.
    OA_CHECK((header.data & 255u) == sizeof(header));
    header.data = 1;
    std::memcpy(expected.data(), &header, sizeof(header));
    OA_CHECK(std::memcmp(picture, expected.data(), state.bytes) == 0);
    std::free(picture);
}
} // namespace

int main() {
    for (const auto& row : picture_plane_cases)
        run(row);
    return oa::test::check_exit_status();
}
