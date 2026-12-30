// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recorded contour triangles and the lines they draw. The battle display's own test and the test
// of the walk both games share read them.
#pragma once

#include "oa/test/reference_cases.hpp"

#include <cstdint>

namespace recorded_contours {

// clang-format off
inline constexpr oa::test::ReferenceCases contour_cases_file{"src/kingdoms/ui/hud/tests/cases/contour_cases.txt"};

enum SpanBuffer : int8_t { span_game };

struct SpanCase {
    int32_t ax{};
    int32_t ay{};
    int32_t ah{};
    int32_t bx{};
    int32_t by{};
    int32_t bh{};
    int32_t cx{};
    int32_t cy{};
    int32_t ch{};
    uint8_t game_sea{};
    uint32_t game_colors[9]{};
    oa::test::Ref match{};
    int32_t step{};
    int32_t phase{};
    /// Index into span_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};

enum SpanCalled : uint8_t { span_calls_line };

inline const auto& span_cases = contour_cases_file.cases<SpanCase, 17>("span");
inline const auto& span_calls = contour_cases_file.calls<SpanCalled, 5, 45>("span");

// clang-format on

} // namespace recorded_contours
