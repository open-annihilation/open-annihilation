// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The software backend's draw state and 16-bit colour. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// The software backend's draw state and 16-bit colour.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_16() noexcept;

} // namespace oa::kingdoms::present::core
