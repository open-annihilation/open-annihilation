// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A loaded-surface log, packed nodes and bounds, and palette runs. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// A loaded-surface log, packed nodes and bounds, and palette runs.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_04() noexcept;

} // namespace oa::kingdoms::present::core
