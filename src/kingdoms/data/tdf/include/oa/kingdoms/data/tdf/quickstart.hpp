// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The quick-start profile. The routine that loads one is named and not written.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::quickstart {

/// Names the quick-start routine that has no body yet.
///
/// @return the names, in a fixed order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::tdf::quickstart
