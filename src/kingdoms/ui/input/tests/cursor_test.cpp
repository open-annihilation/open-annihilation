// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The fallback cursor slot.

#include "oa/kingdoms/ui/input.hpp"

#include "oa/test/check.hpp"

#include <array>
#include <cstdint>
#include <cstring>

namespace input = oa::kingdoms::ui::input;
using oa::kingdoms::KingdomsCursorHandler;

// clang-format off
// Reference cases, generated: set gwmrkxrwys, 7 cases. Do not edit by hand.
enum ChooseCursorBuffer : int8_t { choose_cursor_handler };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct ChooseCursorRef {
    int8_t buffer{};
    int64_t offset{};
};
struct ChooseCursorCase {
    const char* name{};
    ChooseCursorRef self{};
    int32_t index{};
    int32_t handler_fallback{};
    /// Index into choose_cursor_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};
inline constexpr ChooseCursorCase choose_cursor_cases[] = {
    {"minus one", {choose_cursor_handler, 0}, -1, 7, 0, 4},
    {"zero", {choose_cursor_handler, 0}, 0, 7, 4, 1},
    {"last slot", {choose_cursor_handler, 0}, 31, 7, 5, 1},
    {"reject minus two", {choose_cursor_handler, 0}, -2, 7, 6, 0},
    {"reject thirty two", {choose_cursor_handler, 0}, 32, 7, 6, 0},
    {"reject below", {choose_cursor_handler, 0}, -100, 4, 6, 0},
    {"reject above", {choose_cursor_handler, 0}, 1000, 4, 6, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct ChooseCursorChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr ChooseCursorChange choose_cursor_changes[] = {
    {choose_cursor_handler, 1033, 0xff},
    {choose_cursor_handler, 1034, 0xff},
    {choose_cursor_handler, 1035, 0xff},
    {choose_cursor_handler, 1036, 0xff},
    {choose_cursor_handler, 1033, 0x00},
    {choose_cursor_handler, 1033, 0x1f},
};
// End of reference cases gwmrkxrwys.
// clang-format on

void run(const ChooseCursorCase& item) {
    alignas(KingdomsCursorHandler) std::array<uint8_t, sizeof(KingdomsCursorHandler)> bytes{};
    bytes.fill(0xa5);
    std::memcpy(bytes.data() + 1033, &item.handler_fallback, sizeof item.handler_fallback);
    auto expected = bytes;
    auto& handler = *reinterpret_cast<KingdomsCursorHandler*>(bytes.data());
    input::choose_cursor(handler, item.index);
    for (uint32_t i = 0; i < item.change_count; ++i) {
        const ChooseCursorChange& change = choose_cursor_changes[item.first_change + i];
        OA_CHECK(change.buffer == choose_cursor_handler);
        expected[change.offset] = change.value;
    }
    OA_CHECK(bytes == expected);
}

int main() {
    OA_CHECK(sizeof(KingdomsCursorHandler) == 1045);
    for (const ChooseCursorCase& item : choose_cursor_cases)
        run(item);
    return oa::test::check_exit_status();
}
