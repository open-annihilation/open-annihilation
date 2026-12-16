// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/render_core_01.hpp"
#include "oa/test/check.hpp"

#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace core = oa::kingdoms::present::core;

// clang-format off
// Reference cases, generated: set zyjxmpytmn, 5 cases. Do not edit by hand.
enum SurfaceAllocationBuffer : int8_t { surface_allocation_label, surface_allocation_block };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SurfaceAllocationRef {
    int8_t buffer{};
    int64_t offset{};
};
struct SurfaceAllocationCase {
    SurfaceAllocationRef label_arg{};
    int32_t width{};
    int32_t height{};
    SurfaceAllocationRef result{};
    /// Index into surface_allocation_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into surface_allocation_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr SurfaceAllocationCase surface_allocation_cases[] = {
    {{surface_allocation_label, 0}, 7, 3, {surface_allocation_block, 0}, 0, 45, 0, 1},
    {{surface_allocation_label, 0}, 1, 1, {surface_allocation_block, 0}, 45, 45, 1, 1},
    {{surface_allocation_label, 0}, 0, 0, {surface_allocation_block, 0}, 90, 45, 2, 1},
    {{surface_allocation_label, 0}, 63, 37, {surface_allocation_block, 0}, 135, 45, 3, 1},
    {{surface_allocation_label, 0}, 64, 64, {surface_allocation_block, 0}, 180, 45, 4, 1},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SurfaceAllocationChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr SurfaceAllocationChange surface_allocation_changes[] = {
    {surface_allocation_block, 0, 0x07},
    {surface_allocation_block, 1, 0x00},
    {surface_allocation_block, 2, 0x00},
    {surface_allocation_block, 3, 0x00},
    {surface_allocation_block, 4, 0x03},
    {surface_allocation_block, 5, 0x00},
    {surface_allocation_block, 6, 0x00},
    {surface_allocation_block, 7, 0x00},
    {surface_allocation_block, 8, 0x07},
    {surface_allocation_block, 9, 0x00},
    {surface_allocation_block, 10, 0x00},
    {surface_allocation_block, 11, 0x00},
    {surface_allocation_block, 12, 0x30},
    {surface_allocation_block, 13, 0x11},
    {surface_allocation_block, 14, 0x00},
    {surface_allocation_block, 15, 0x38},
    {surface_allocation_block, 16, 0x10},
    {surface_allocation_block, 17, 0x27},
    {surface_allocation_block, 18, 0x00},
    {surface_allocation_block, 19, 0x00},
    {surface_allocation_block, 20, 0xff},
    {surface_allocation_block, 21, 0xff},
    {surface_allocation_block, 22, 0xff},
    {surface_allocation_block, 23, 0xff},
    {surface_allocation_block, 24, 0x00},
    {surface_allocation_block, 25, 0x00},
    {surface_allocation_block, 26, 0x00},
    {surface_allocation_block, 27, 0x00},
    {surface_allocation_block, 28, 0x00},
    {surface_allocation_block, 29, 0x00},
    {surface_allocation_block, 30, 0x00},
    {surface_allocation_block, 31, 0x00},
    {surface_allocation_block, 32, 0x00},
    {surface_allocation_block, 33, 0x00},
    {surface_allocation_block, 34, 0x00},
    {surface_allocation_block, 35, 0x00},
    {surface_allocation_block, 36, 0x06},
    {surface_allocation_block, 37, 0x00},
    {surface_allocation_block, 38, 0x00},
    {surface_allocation_block, 39, 0x00},
    {surface_allocation_block, 40, 0x02},
    {surface_allocation_block, 41, 0x00},
    {surface_allocation_block, 42, 0x00},
    {surface_allocation_block, 43, 0x00},
    {surface_allocation_block, 44, 0xfd},
    {surface_allocation_block, 0, 0x01},
    {surface_allocation_block, 1, 0x00},
    {surface_allocation_block, 2, 0x00},
    {surface_allocation_block, 3, 0x00},
    {surface_allocation_block, 4, 0x01},
    {surface_allocation_block, 5, 0x00},
    {surface_allocation_block, 6, 0x00},
    {surface_allocation_block, 7, 0x00},
    {surface_allocation_block, 8, 0x01},
    {surface_allocation_block, 9, 0x00},
    {surface_allocation_block, 10, 0x00},
    {surface_allocation_block, 11, 0x00},
    {surface_allocation_block, 12, 0x30},
    {surface_allocation_block, 13, 0x11},
    {surface_allocation_block, 14, 0x00},
    {surface_allocation_block, 15, 0x38},
    {surface_allocation_block, 16, 0x10},
    {surface_allocation_block, 17, 0x27},
    {surface_allocation_block, 18, 0x00},
    {surface_allocation_block, 19, 0x00},
    {surface_allocation_block, 20, 0xff},
    {surface_allocation_block, 21, 0xff},
    {surface_allocation_block, 22, 0xff},
    {surface_allocation_block, 23, 0xff},
    {surface_allocation_block, 24, 0x00},
    {surface_allocation_block, 25, 0x00},
    {surface_allocation_block, 26, 0x00},
    {surface_allocation_block, 27, 0x00},
    {surface_allocation_block, 28, 0x00},
    {surface_allocation_block, 29, 0x00},
    {surface_allocation_block, 30, 0x00},
    {surface_allocation_block, 31, 0x00},
    {surface_allocation_block, 32, 0x00},
    {surface_allocation_block, 33, 0x00},
    {surface_allocation_block, 34, 0x00},
    {surface_allocation_block, 35, 0x00},
    {surface_allocation_block, 36, 0x00},
    {surface_allocation_block, 37, 0x00},
    {surface_allocation_block, 38, 0x00},
    {surface_allocation_block, 39, 0x00},
    {surface_allocation_block, 40, 0x00},
    {surface_allocation_block, 41, 0x00},
    {surface_allocation_block, 42, 0x00},
    {surface_allocation_block, 43, 0x00},
    {surface_allocation_block, 44, 0xfd},
    {surface_allocation_block, 0, 0x00},
    {surface_allocation_block, 1, 0x00},
    {surface_allocation_block, 2, 0x00},
    {surface_allocation_block, 3, 0x00},
    {surface_allocation_block, 4, 0x00},
    {surface_allocation_block, 5, 0x00},
    {surface_allocation_block, 6, 0x00},
    {surface_allocation_block, 7, 0x00},
    {surface_allocation_block, 8, 0x00},
    {surface_allocation_block, 9, 0x00},
    {surface_allocation_block, 10, 0x00},
    {surface_allocation_block, 11, 0x00},
    {surface_allocation_block, 12, 0x30},
    {surface_allocation_block, 13, 0x11},
    {surface_allocation_block, 14, 0x00},
    {surface_allocation_block, 15, 0x38},
    {surface_allocation_block, 16, 0x10},
    {surface_allocation_block, 17, 0x27},
    {surface_allocation_block, 18, 0x00},
    {surface_allocation_block, 19, 0x00},
    {surface_allocation_block, 20, 0xff},
    {surface_allocation_block, 21, 0xff},
    {surface_allocation_block, 22, 0xff},
    {surface_allocation_block, 23, 0xff},
    {surface_allocation_block, 24, 0x00},
    {surface_allocation_block, 25, 0x00},
    {surface_allocation_block, 26, 0x00},
    {surface_allocation_block, 27, 0x00},
    {surface_allocation_block, 28, 0x00},
    {surface_allocation_block, 29, 0x00},
    {surface_allocation_block, 30, 0x00},
    {surface_allocation_block, 31, 0x00},
    {surface_allocation_block, 32, 0x00},
    {surface_allocation_block, 33, 0x00},
    {surface_allocation_block, 34, 0x00},
    {surface_allocation_block, 35, 0x00},
    {surface_allocation_block, 36, 0xff},
    {surface_allocation_block, 37, 0xff},
    {surface_allocation_block, 38, 0xff},
    {surface_allocation_block, 39, 0xff},
    {surface_allocation_block, 40, 0xff},
    {surface_allocation_block, 41, 0xff},
    {surface_allocation_block, 42, 0xff},
    {surface_allocation_block, 43, 0xff},
    {surface_allocation_block, 44, 0xfd},
    {surface_allocation_block, 0, 0x3f},
    {surface_allocation_block, 1, 0x00},
    {surface_allocation_block, 2, 0x00},
    {surface_allocation_block, 3, 0x00},
    {surface_allocation_block, 4, 0x25},
    {surface_allocation_block, 5, 0x00},
    {surface_allocation_block, 6, 0x00},
    {surface_allocation_block, 7, 0x00},
    {surface_allocation_block, 8, 0x3f},
    {surface_allocation_block, 9, 0x00},
    {surface_allocation_block, 10, 0x00},
    {surface_allocation_block, 11, 0x00},
    {surface_allocation_block, 12, 0x30},
    {surface_allocation_block, 13, 0x11},
    {surface_allocation_block, 14, 0x00},
    {surface_allocation_block, 15, 0x38},
    {surface_allocation_block, 16, 0x10},
    {surface_allocation_block, 17, 0x27},
    {surface_allocation_block, 18, 0x00},
    {surface_allocation_block, 19, 0x00},
    {surface_allocation_block, 20, 0xff},
    {surface_allocation_block, 21, 0xff},
    {surface_allocation_block, 22, 0xff},
    {surface_allocation_block, 23, 0xff},
    {surface_allocation_block, 24, 0x00},
    {surface_allocation_block, 25, 0x00},
    {surface_allocation_block, 26, 0x00},
    {surface_allocation_block, 27, 0x00},
    {surface_allocation_block, 28, 0x00},
    {surface_allocation_block, 29, 0x00},
    {surface_allocation_block, 30, 0x00},
    {surface_allocation_block, 31, 0x00},
    {surface_allocation_block, 32, 0x00},
    {surface_allocation_block, 33, 0x00},
    {surface_allocation_block, 34, 0x00},
    {surface_allocation_block, 35, 0x00},
    {surface_allocation_block, 36, 0x3e},
    {surface_allocation_block, 37, 0x00},
    {surface_allocation_block, 38, 0x00},
    {surface_allocation_block, 39, 0x00},
    {surface_allocation_block, 40, 0x24},
    {surface_allocation_block, 41, 0x00},
    {surface_allocation_block, 42, 0x00},
    {surface_allocation_block, 43, 0x00},
    {surface_allocation_block, 44, 0xfd},
    {surface_allocation_block, 0, 0x40},
    {surface_allocation_block, 1, 0x00},
    {surface_allocation_block, 2, 0x00},
    {surface_allocation_block, 3, 0x00},
    {surface_allocation_block, 4, 0x40},
    {surface_allocation_block, 5, 0x00},
    {surface_allocation_block, 6, 0x00},
    {surface_allocation_block, 7, 0x00},
    {surface_allocation_block, 8, 0x40},
    {surface_allocation_block, 9, 0x00},
    {surface_allocation_block, 10, 0x00},
    {surface_allocation_block, 11, 0x00},
    {surface_allocation_block, 12, 0x30},
    {surface_allocation_block, 13, 0x11},
    {surface_allocation_block, 14, 0x00},
    {surface_allocation_block, 15, 0x38},
    {surface_allocation_block, 16, 0x10},
    {surface_allocation_block, 17, 0x27},
    {surface_allocation_block, 18, 0x00},
    {surface_allocation_block, 19, 0x00},
    {surface_allocation_block, 20, 0xff},
    {surface_allocation_block, 21, 0xff},
    {surface_allocation_block, 22, 0xff},
    {surface_allocation_block, 23, 0xff},
    {surface_allocation_block, 24, 0x00},
    {surface_allocation_block, 25, 0x00},
    {surface_allocation_block, 26, 0x00},
    {surface_allocation_block, 27, 0x00},
    {surface_allocation_block, 28, 0x00},
    {surface_allocation_block, 29, 0x00},
    {surface_allocation_block, 30, 0x00},
    {surface_allocation_block, 31, 0x00},
    {surface_allocation_block, 32, 0x00},
    {surface_allocation_block, 33, 0x00},
    {surface_allocation_block, 34, 0x00},
    {surface_allocation_block, 35, 0x00},
    {surface_allocation_block, 36, 0x3f},
    {surface_allocation_block, 37, 0x00},
    {surface_allocation_block, 38, 0x00},
    {surface_allocation_block, 39, 0x00},
    {surface_allocation_block, 40, 0x3f},
    {surface_allocation_block, 41, 0x00},
    {surface_allocation_block, 42, 0x00},
    {surface_allocation_block, 43, 0x00},
    {surface_allocation_block, 44, 0xfd},
};
enum SurfaceAllocationCalled : uint8_t { surface_allocation_calls_allocate };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct SurfaceAllocationCall {
    SurfaceAllocationCalled called{};
    uint8_t argument_count{};
    SurfaceAllocationRef arguments[2]{};
    SurfaceAllocationRef result{};
};
inline constexpr SurfaceAllocationCall surface_allocation_calls[] = {
    {surface_allocation_calls_allocate, 2, {{surface_allocation_label, 0}, {-1, 69}}, {surface_allocation_block, 0}},
    {surface_allocation_calls_allocate, 2, {{surface_allocation_label, 0}, {-1, 49}}, {surface_allocation_block, 0}},
    {surface_allocation_calls_allocate, 2, {{surface_allocation_label, 0}, {-1, 48}}, {surface_allocation_block, 0}},
    {surface_allocation_calls_allocate, 2, {{surface_allocation_label, 0}, {-1, 2379}}, {surface_allocation_block, 0}},
    {surface_allocation_calls_allocate, 2, {{surface_allocation_label, 0}, {-1, 4144}}, {surface_allocation_block, 0}},
};
// End of reference cases zyjxmpytmn.
// clang-format on

struct Allocation {
    char label[8]{};
    void* block{};
    std::size_t bytes{};
    int calls{};
    int references{};
};

/// Fill the entire block so that retained flags and untouched rows are visible.
void* allocate(void* context, const char* name, std::size_t bytes) {
    auto& state = *static_cast<Allocation*>(context);
    OA_CHECK(name == state.label);
    ++state.calls;
    state.bytes = bytes;
    state.block = std::malloc(bytes);
    if (state.block)
        std::memset(state.block, 0xfe, bytes);
    return state.block;
}

/// Name the first byte after the surface header.
uint32_t refer(void* context, const void* pixels) {
    auto& state = *static_cast<Allocation*>(context);
    ++state.references;
    OA_CHECK(pixels == static_cast<uint8_t*>(state.block) + sizeof(core::PictureSurface));
    return 1;
}

/// Check the allocation request, the surface descriptor and every pixel.
void run(const SurfaceAllocationCase& row) {
    Allocation state;
    core::PictureAccess access{&state, nullptr, refer};
    auto* surface =
        core::create_surface(state.label, row.width, row.height, access, allocate, &state);
    OA_CHECK(row.call_count == 1 && state.calls == 1 && state.references == 1);
    const auto& call = surface_allocation_calls[row.first_call];
    OA_CHECK(call.called == surface_allocation_calls_allocate && call.argument_count == 2);
    OA_CHECK(
        call.arguments[0].buffer == row.label_arg.buffer &&
        call.arguments[0].offset == row.label_arg.offset
    );
    OA_CHECK(
        call.arguments[1].buffer == -1 &&
        call.arguments[1].offset == static_cast<int64_t>(state.bytes)
    );
    OA_CHECK(call.result.buffer == surface_allocation_block && call.result.offset == 0);
    OA_CHECK(row.result.buffer == call.result.buffer && row.result.offset == call.result.offset);
    OA_CHECK(surface && surface == state.block);
    if (!surface)
        return;
    std::vector<uint8_t> expected(state.bytes, 0xfe);
    for (auto change :
         std::span{surface_allocation_changes}.subspan(row.first_change, row.change_count)) {
        OA_CHECK(change.buffer == surface_allocation_block);
        expected.at(change.offset) = change.value;
    }
    core::PictureSurface header{};
    std::memcpy(&header, expected.data(), sizeof(header));
    // The reference block starts on a 256-byte boundary.
    OA_CHECK((header.pixels & 255u) == sizeof(header));
    header.pixels = 1;
    std::memcpy(expected.data(), &header, sizeof(header));
    OA_CHECK(std::memcmp(surface, expected.data(), state.bytes) == 0);
    OA_CHECK(core::release_picture_surface(surface));
}
} // namespace

int main() {
    for (const auto& row : surface_allocation_cases)
        run(row);
    return oa::test::check_exit_status();
}
