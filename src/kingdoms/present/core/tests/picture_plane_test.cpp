// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/picture_plane.hpp"
#include "oa/test/check.hpp"

#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace core = oa::kingdoms::present::core;

// clang-format off
// Reference cases, generated: set xhgyyxqhhk, 6 cases. Do not edit by hand.
enum PicturePlaneBuffer : int8_t { picture_plane_label, picture_plane_block };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct PicturePlaneRef {
    int8_t buffer{};
    int64_t offset{};
};
struct PicturePlaneCase {
    PicturePlaneRef label_arg{};
    int32_t width{};
    int32_t height{};
    PicturePlaneRef result{};
    /// Index into picture_plane_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into picture_plane_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr PicturePlaneCase picture_plane_cases[] = {
    {{picture_plane_label, 0}, 7, 3, {picture_plane_block, 0}, 0, 23, 0, 1},
    {{picture_plane_label, 0}, 1, 1, {picture_plane_block, 0}, 23, 23, 1, 1},
    {{picture_plane_label, 0}, 0, 0, {picture_plane_block, 0}, 46, 23, 2, 1},
    {{picture_plane_label, 0}, 63, 37, {picture_plane_block, 0}, 69, 23, 3, 1},
    {{picture_plane_label, 0}, 64, 64, {picture_plane_block, 0}, 92, 23, 4, 1},
    {{picture_plane_label, 0}, 4, 2, {-1, 0}, 115, 0, 5, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct PicturePlaneChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr PicturePlaneChange picture_plane_changes[] = {
    {picture_plane_block, 0, 0x07},
    {picture_plane_block, 1, 0x00},
    {picture_plane_block, 2, 0x03},
    {picture_plane_block, 3, 0x00},
    {picture_plane_block, 4, 0x00},
    {picture_plane_block, 5, 0x00},
    {picture_plane_block, 6, 0x00},
    {picture_plane_block, 7, 0x00},
    {picture_plane_block, 9, 0x00},
    {picture_plane_block, 10, 0x00},
    {picture_plane_block, 11, 0x00},
    {picture_plane_block, 12, 0x00},
    {picture_plane_block, 13, 0x00},
    {picture_plane_block, 14, 0x00},
    {picture_plane_block, 15, 0x00},
    {picture_plane_block, 16, 0x18},
    {picture_plane_block, 17, 0x11},
    {picture_plane_block, 18, 0x00},
    {picture_plane_block, 19, 0x38},
    {picture_plane_block, 20, 0x00},
    {picture_plane_block, 21, 0x00},
    {picture_plane_block, 22, 0x00},
    {picture_plane_block, 23, 0x00},
    {picture_plane_block, 0, 0x01},
    {picture_plane_block, 1, 0x00},
    {picture_plane_block, 2, 0x01},
    {picture_plane_block, 3, 0x00},
    {picture_plane_block, 4, 0x00},
    {picture_plane_block, 5, 0x00},
    {picture_plane_block, 6, 0x00},
    {picture_plane_block, 7, 0x00},
    {picture_plane_block, 9, 0x00},
    {picture_plane_block, 10, 0x00},
    {picture_plane_block, 11, 0x00},
    {picture_plane_block, 12, 0x00},
    {picture_plane_block, 13, 0x00},
    {picture_plane_block, 14, 0x00},
    {picture_plane_block, 15, 0x00},
    {picture_plane_block, 16, 0x18},
    {picture_plane_block, 17, 0x11},
    {picture_plane_block, 18, 0x00},
    {picture_plane_block, 19, 0x38},
    {picture_plane_block, 20, 0x00},
    {picture_plane_block, 21, 0x00},
    {picture_plane_block, 22, 0x00},
    {picture_plane_block, 23, 0x00},
    {picture_plane_block, 0, 0x00},
    {picture_plane_block, 1, 0x00},
    {picture_plane_block, 2, 0x00},
    {picture_plane_block, 3, 0x00},
    {picture_plane_block, 4, 0x00},
    {picture_plane_block, 5, 0x00},
    {picture_plane_block, 6, 0x00},
    {picture_plane_block, 7, 0x00},
    {picture_plane_block, 9, 0x00},
    {picture_plane_block, 10, 0x00},
    {picture_plane_block, 11, 0x00},
    {picture_plane_block, 12, 0x00},
    {picture_plane_block, 13, 0x00},
    {picture_plane_block, 14, 0x00},
    {picture_plane_block, 15, 0x00},
    {picture_plane_block, 16, 0x18},
    {picture_plane_block, 17, 0x11},
    {picture_plane_block, 18, 0x00},
    {picture_plane_block, 19, 0x38},
    {picture_plane_block, 20, 0x00},
    {picture_plane_block, 21, 0x00},
    {picture_plane_block, 22, 0x00},
    {picture_plane_block, 23, 0x00},
    {picture_plane_block, 0, 0x3f},
    {picture_plane_block, 1, 0x00},
    {picture_plane_block, 2, 0x25},
    {picture_plane_block, 3, 0x00},
    {picture_plane_block, 4, 0x00},
    {picture_plane_block, 5, 0x00},
    {picture_plane_block, 6, 0x00},
    {picture_plane_block, 7, 0x00},
    {picture_plane_block, 9, 0x00},
    {picture_plane_block, 10, 0x00},
    {picture_plane_block, 11, 0x00},
    {picture_plane_block, 12, 0x00},
    {picture_plane_block, 13, 0x00},
    {picture_plane_block, 14, 0x00},
    {picture_plane_block, 15, 0x00},
    {picture_plane_block, 16, 0x18},
    {picture_plane_block, 17, 0x11},
    {picture_plane_block, 18, 0x00},
    {picture_plane_block, 19, 0x38},
    {picture_plane_block, 20, 0x00},
    {picture_plane_block, 21, 0x00},
    {picture_plane_block, 22, 0x00},
    {picture_plane_block, 23, 0x00},
    {picture_plane_block, 0, 0x40},
    {picture_plane_block, 1, 0x00},
    {picture_plane_block, 2, 0x40},
    {picture_plane_block, 3, 0x00},
    {picture_plane_block, 4, 0x00},
    {picture_plane_block, 5, 0x00},
    {picture_plane_block, 6, 0x00},
    {picture_plane_block, 7, 0x00},
    {picture_plane_block, 9, 0x00},
    {picture_plane_block, 10, 0x00},
    {picture_plane_block, 11, 0x00},
    {picture_plane_block, 12, 0x00},
    {picture_plane_block, 13, 0x00},
    {picture_plane_block, 14, 0x00},
    {picture_plane_block, 15, 0x00},
    {picture_plane_block, 16, 0x18},
    {picture_plane_block, 17, 0x11},
    {picture_plane_block, 18, 0x00},
    {picture_plane_block, 19, 0x38},
    {picture_plane_block, 20, 0x00},
    {picture_plane_block, 21, 0x00},
    {picture_plane_block, 22, 0x00},
    {picture_plane_block, 23, 0x00},
};
enum PicturePlaneCalled : uint8_t { picture_plane_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct PicturePlaneCall {
    PicturePlaneCalled called{};
    uint8_t argument_count{};
    PicturePlaneRef arguments[2]{};
    PicturePlaneRef result{};
};
inline constexpr PicturePlaneCall picture_plane_calls[] = {
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 45}}, {picture_plane_block, 0}},
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 25}}, {picture_plane_block, 0}},
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 24}}, {picture_plane_block, 0}},
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 2355}}, {picture_plane_block, 0}},
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 4120}}, {picture_plane_block, 0}},
    {picture_plane_calls_allocate, 2, {{picture_plane_label, 0}, {-1, 32}}, {-1, 0}},
};
// End of reference cases xhgyyxqhhk.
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
