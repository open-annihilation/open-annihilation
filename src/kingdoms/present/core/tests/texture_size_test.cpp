// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The size rules the renderer sets for a texture.
#include "oa/kingdoms/present/core.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <stdexcept>

namespace {

using namespace oa::kingdoms;
using namespace oa::kingdoms::present::core;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/texture_size_test.txt"
};

enum ExtentBuffer : int8_t { extent_horizontal, extent_vertical, extent_holder, extent_device };

struct ExtentCase {
    const char* name{};
    int32_t width{};
    int32_t height{};
    oa::test::Ref out_width{};
    oa::test::Ref out_height{};
    /// Index into extent_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into extent_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum ExtentCalled : uint8_t {
    extent_calls_holder,
    extent_calls_acquire,
    extent_calls_query,
    extent_calls_leave
};

using ExtentCall = oa::test::Call<ExtentCalled, 2>;

inline const auto& extent_cases = reference_file.cases<ExtentCase, 13>("extent");
inline const auto& extent_changes = reference_file.changes<104>("extent");
inline const auto& extent_calls = reference_file.calls<ExtentCalled, 2, 178>("extent");

/// Applies only the recorded writes to a copy of the input.
template <class T, class Case, class Changes>
T expected_bytes(T before, const Case& test, const Changes& changes, int buffer) {
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(T)>>(before);
    for (const auto& change : std::span(changes).subspan(test.first_change, test.change_count)) {
        if (change.buffer == buffer)
            bytes.at(change.offset) = change.value;
    }
    return std::bit_cast<T>(bytes);
}

/// Answers the device's requests in sequence and checks ownership on every call.
struct ExtentDevice {
    std::span<const ExtentCall> remaining{};
    KingdomsDrawHolder holder{0, 0, 82};

    /// Consumes one operation, refusing an unexpected call before returning a limit.
    const ExtentCall& next(ExtentCalled operation, uint8_t arguments) {
        if (remaining.empty() || remaining.front().called != operation)
            throw std::runtime_error("unexpected renderer operation");
        const auto& call = remaining.front();
        remaining = remaining.subspan(1);
        OA_CHECK(call.argument_count == arguments);
        return call;
    }

    /// Binds the holder and the device's dimension queries.
    HandlerDrawHooks hooks() {
        HandlerDrawHooks draw{};
        draw.context = this;
        draw.holder = [](void* context) -> KingdomsDrawHolder& {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_holder, 0);
            OA_CHECK(call.result.buffer == extent_holder);
            return device.holder;
        };
        draw.acquire = [](void* context, KingdomsDrawHolder& object) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_acquire, 1);
            OA_CHECK(call.arguments[0].buffer == extent_holder && &object == &device.holder);
            OA_CHECK(call.result.buffer == extent_device);
            if (object.use_count++ == 0)
                object.flag = 1;
            return object.backend;
        };
        draw.query_value = [](void* context, oa_ref32 backend, int32_t selector) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_query, 2);
            OA_CHECK(device.holder.flag == 1 && device.holder.use_count == 1);
            OA_CHECK(call.arguments[0].buffer == extent_device && backend == device.holder.backend);
            OA_CHECK(call.arguments[1].offset == selector);
            return static_cast<int32_t>(call.result.offset);
        };
        draw.leave = [](void* context, KingdomsDrawHolder& object) {
            auto& device = *static_cast<ExtentDevice*>(context);
            const auto& call = device.next(extent_calls_leave, 1);
            OA_CHECK(call.arguments[0].buffer == extent_holder && &object == &device.holder);
            if (--object.use_count == 0)
                object.flag = 0;
        };
        return draw;
    }
};

/// Checks the signed size rules and every repeated query.
void check_extents() {
    for (const auto& test : extent_cases) {
        ExtentDevice device{std::span(extent_calls).subspan(test.first_call, test.call_count)};
        int32_t width = static_cast<int32_t>(0xa5a5a5a5u);
        int32_t height = width;
        const auto expected_width =
            expected_bytes(width, test, extent_changes, test.out_width.buffer);
        const auto expected_height =
            expected_bytes(height, test, extent_changes, test.out_height.buffer);
        render_round_surface_extent(device.hooks(), test.width, test.height, width, height);
        OA_CHECK(width == expected_width && height == expected_height);
        OA_CHECK(device.remaining.empty());
        OA_CHECK(device.holder.use_count == 0 && device.holder.flag == 0);
    }
}
} // namespace

void check_texture_size() {
    check_extents();
}
