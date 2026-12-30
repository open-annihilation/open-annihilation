// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/present/core/sprites.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdlib>
#include <cstring>
#include <span>
#include <vector>

namespace {
namespace core = oa::kingdoms::present::core;

// clang-format off
inline constexpr oa::test::ReferenceCases reference_file{"src/kingdoms/present/core/tests/cases/surface_allocation_test.txt"};

enum SurfaceAllocationBuffer : int8_t { surface_allocation_label, surface_allocation_block };

struct SurfaceAllocationCase {
    oa::test::Ref label_arg{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref result{};
    /// Index into surface_allocation_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into surface_allocation_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SurfaceAllocationCalled : uint8_t { surface_allocation_calls_allocate };

inline const auto& surface_allocation_cases = reference_file.cases<SurfaceAllocationCase, 5>("surface_allocation");
inline const auto& surface_allocation_changes = reference_file.changes<225>("surface_allocation");
inline const auto& surface_allocation_calls = reference_file.calls<SurfaceAllocationCalled, 2, 5>("surface_allocation");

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
