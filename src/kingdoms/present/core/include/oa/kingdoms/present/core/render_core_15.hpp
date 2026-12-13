// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The renderer factory and the software backend's mode, present, and row copies. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// The renderer factory and the software backend's mode, present, and row copies.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_15() noexcept;

} // namespace oa::kingdoms::present::core
