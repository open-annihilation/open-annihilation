// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the complete software drawing record after changing the blend or either colour key.

#include "oa/kingdoms/present/core.hpp"
#include "oa/test/check.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <span>

namespace {

using oa::kingdoms::KingdomsSoftwareBackend;
using oa::kingdoms::present::core::SoftwareBackend;

// Reference cases, generated: set nztzgkgqnx, 13 cases. Do not edit by hand.
enum SetStateBuffer : int8_t { set_state_record };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetStateRef {
    int8_t buffer{};
    int64_t offset{};
};

struct SetStateCase {
    SetStateRef backend{};
    int32_t state{};
    /// Index into set_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetStateCase set_state_cases[] = {
    {{set_state_record, 0}, (-2147483647 - 1), 0, 0},
    {{set_state_record, 0}, -1, 0, 0},
    {{set_state_record, 0}, 0, 0, 0},
    {{set_state_record, 0}, 3, 0, 0},
    {{set_state_record, 0}, 4, 0, 8},
    {{set_state_record, 0}, 5, 8, 8},
    {{set_state_record, 0}, 6, 16, 8},
    {{set_state_record, 0}, 7, 24, 1},
    {{set_state_record, 0}, 8, 25, 1},
    {{set_state_record, 0}, 9, 26, 0},
    {{set_state_record, 0}, 260, 26, 0},
    {{set_state_record, 0}, 65544, 26, 0},
    {{set_state_record, 0}, 2147483647, 26, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetStateChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetStateChange set_state_changes[] = {
    {set_state_record, 292, 0x00}, {set_state_record, 293, 0x00}, {set_state_record, 294, 0x00},
    {set_state_record, 295, 0x00}, {set_state_record, 296, 0x00}, {set_state_record, 297, 0x00},
    {set_state_record, 298, 0x00}, {set_state_record, 299, 0x00}, {set_state_record, 292, 0x01},
    {set_state_record, 293, 0x00}, {set_state_record, 294, 0x00}, {set_state_record, 295, 0x00},
    {set_state_record, 296, 0x00}, {set_state_record, 297, 0x00}, {set_state_record, 298, 0x00},
    {set_state_record, 299, 0x00}, {set_state_record, 292, 0x01}, {set_state_record, 293, 0x00},
    {set_state_record, 294, 0x00}, {set_state_record, 295, 0x00}, {set_state_record, 296, 0x01},
    {set_state_record, 297, 0x00}, {set_state_record, 298, 0x00}, {set_state_record, 299, 0x00},
    {set_state_record, 300, 0x00}, {set_state_record, 300, 0x01},
};
// End of reference cases nztzgkgqnx.

// Reference cases, generated: set jpzphpvwhy, 15 cases. Do not edit by hand.
enum SetColor16Buffer : int8_t { set_color16_record };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetColor16Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct SetColor16Case {
    SetColor16Ref backend{};
    uint32_t rgb{};
    /// Index into set_color16_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetColor16Case set_color16_cases[] = {
    {{set_color16_record, 0}, 0u, 0, 2},
    {{set_color16_record, 0}, 4294967295u, 2, 2},
    {{set_color16_record, 0}, 16711680u, 4, 2},
    {{set_color16_record, 0}, 65280u, 6, 2},
    {{set_color16_record, 0}, 255u, 8, 2},
    {{set_color16_record, 0}, 460551u, 10, 2},
    {{set_color16_record, 0}, 526344u, 12, 2},
    {{set_color16_record, 0}, 1024u, 14, 2},
    {{set_color16_record, 0}, 16254200u, 16, 2},
    {{set_color16_record, 0}, 2870097135u, 18, 2},
    {{set_color16_record, 0}, 1193199u, 20, 2},
    {{set_color16_record, 0}, 1056832u, 22, 2},
    {{set_color16_record, 0}, 4294902015u, 24, 2},
    {{set_color16_record, 0}, 986895u, 26, 2},
    {{set_color16_record, 0}, 2147483648u, 28, 2},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetColor16Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetColor16Change set_color16_changes[] = {
    {set_color16_record, 302, 0x00}, {set_color16_record, 303, 0x00},
    {set_color16_record, 302, 0xff}, {set_color16_record, 303, 0x7f},
    {set_color16_record, 302, 0x00}, {set_color16_record, 303, 0x7c},
    {set_color16_record, 302, 0xe0}, {set_color16_record, 303, 0x03},
    {set_color16_record, 302, 0x1f}, {set_color16_record, 303, 0x00},
    {set_color16_record, 302, 0x00}, {set_color16_record, 303, 0x00},
    {set_color16_record, 302, 0x21}, {set_color16_record, 303, 0x04},
    {set_color16_record, 302, 0x00}, {set_color16_record, 303, 0x00},
    {set_color16_record, 302, 0x1f}, {set_color16_record, 303, 0x7c},
    {set_color16_record, 302, 0xdd}, {set_color16_record, 303, 0x08},
    {set_color16_record, 302, 0xdd}, {set_color16_record, 303, 0x08},
    {set_color16_record, 302, 0x88}, {set_color16_record, 303, 0x08},
    {set_color16_record, 302, 0x1f}, {set_color16_record, 303, 0x7c},
    {set_color16_record, 302, 0x21}, {set_color16_record, 303, 0x04},
    {set_color16_record, 302, 0x00}, {set_color16_record, 303, 0x00},
};
// End of reference cases jpzphpvwhy.

// Reference cases, generated: set skhshmyjww, 9 cases. Do not edit by hand.
enum SetColor8Buffer : int8_t { set_color8_record };

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct SetColor8Ref {
    int8_t buffer{};
    int64_t offset{};
};

struct SetColor8Case {
    SetColor8Ref backend{};
    uint32_t index{};
    /// Index into set_color8_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline constexpr SetColor8Case set_color8_cases[] = {
    {{set_color8_record, 0}, 0u, 0, 1},
    {{set_color8_record, 0}, 1u, 1, 1},
    {{set_color8_record, 0}, 127u, 2, 1},
    {{set_color8_record, 0}, 128u, 3, 1},
    {{set_color8_record, 0}, 255u, 4, 1},
    {{set_color8_record, 0}, 256u, 5, 1},
    {{set_color8_record, 0}, 2882400069u, 6, 1},
    {{set_color8_record, 0}, 4294967295u, 7, 1},
    {{set_color8_record, 0}, 165u, 8, 0},
};

/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct SetColor8Change {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};

inline constexpr SetColor8Change set_color8_changes[] = {
    {set_color8_record, 301, 0x00},
    {set_color8_record, 301, 0x01},
    {set_color8_record, 301, 0x7f},
    {set_color8_record, 301, 0x80},
    {set_color8_record, 301, 0xff},
    {set_color8_record, 301, 0x00},
    {set_color8_record, 301, 0x45},
    {set_color8_record, 301, 0xff},
};
// End of reference cases skhshmyjww.

using BackendBytes = std::array<uint8_t, 572>;

/// Checks every changed byte and the bytes the operation must preserve.
template <typename Case, typename Changes, typename Setter, typename Argument>
void check_update(const Case& example, const Changes& changes, Setter setter, Argument argument) {
    BackendBytes expected;
    expected.fill(0xa5);
    auto record = std::bit_cast<KingdomsSoftwareBackend>(expected);
    oa::kingdoms::present::surface::Frame frame{1, 1};
    oa::kingdoms::present::core::ImageBuffers buffers{};
    oa::kingdoms::present::core::TextureCounts counts{};
    SoftwareBackend backend{record, frame, buffers, counts};
    (backend.*setter)(argument);

    OA_CHECK(example.backend.offset == 0);
    for (const auto& change :
         std::span{changes}.subspan(example.first_change, example.change_count)) {
        OA_CHECK(change.buffer == example.backend.buffer);
        expected.at(change.offset) = change.value;
    }
    OA_CHECK(std::bit_cast<BackendBytes>(record) == expected);
}

} // namespace

void check_render_core_16() {
    OA_CHECK(oa::kingdoms::present::core::pending_render_core_16().empty());
    for (const auto& example : set_state_cases)
        check_update(example, set_state_changes, &SoftwareBackend::set_state, example.state);
    for (const auto& example : set_color16_cases)
        check_update(example, set_color16_changes, &SoftwareBackend::set_color16, example.rgb);
    for (const auto& example : set_color8_cases)
        check_update(example, set_color8_changes, &SoftwareBackend::set_color8, example.index);
}
