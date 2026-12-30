// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the complete software drawing record after changing the blend or either colour key.

#include "oa/kingdoms/present/core.hpp"
#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <span>

namespace {

using oa::kingdoms::KingdomsSoftwareBackend;
using oa::kingdoms::present::core::SoftwareBackend;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/kingdoms/present/core/tests/cases/software_backend_test.txt"
};

enum SetStateBuffer : int8_t { set_state_record };

struct SetStateCase {
    oa::test::Ref backend{};
    int32_t state{};
    /// Index into set_state_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_state_cases = reference_file.cases<SetStateCase, 13>("set_state");
inline const auto& set_state_changes = reference_file.changes<26>("set_state");

enum SetColor16Buffer : int8_t { set_color16_record };

struct SetColor16Case {
    oa::test::Ref backend{};
    uint32_t rgb{};
    /// Index into set_color16_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_color16_cases = reference_file.cases<SetColor16Case, 15>("set_color16");
inline const auto& set_color16_changes = reference_file.changes<30>("set_color16");

enum SetColor8Buffer : int8_t { set_color8_record };

struct SetColor8Case {
    oa::test::Ref backend{};
    uint32_t index{};
    /// Index into set_color8_changes.
    uint32_t first_change{};
    uint32_t change_count{};
};

inline const auto& set_color8_cases = reference_file.cases<SetColor8Case, 9>("set_color8");
inline const auto& set_color8_changes = reference_file.changes<8>("set_color8");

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

void check_software_backend() {
    for (const auto& example : set_state_cases)
        check_update(example, set_state_changes, &SoftwareBackend::set_state, example.state);
    for (const auto& example : set_color16_cases)
        check_update(example, set_color16_changes, &SoftwareBackend::set_color16, example.rgb);
    for (const auto& example : set_color8_cases)
        check_update(example, set_color8_changes, &SoftwareBackend::set_color8, example.index);
}
