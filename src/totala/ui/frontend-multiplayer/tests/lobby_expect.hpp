// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/test/check.hpp"

#include <source_location>

namespace {

/// Counts a failed expectation at the line that made it.
///
/// @param condition whether the expectation held
/// @param what the behaviour expected
/// @param where the line being checked
void expect(
    bool condition,
    const char* what,
    const std::source_location where = std::source_location::current()
) {
    if (!condition)
        oa::test::report_failed_check(where.file_name(), static_cast<int>(where.line()), what);
}

} // namespace
