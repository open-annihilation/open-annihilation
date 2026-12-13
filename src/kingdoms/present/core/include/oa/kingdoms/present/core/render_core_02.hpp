// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// 8-bit picture copies drawn by engine code this library does not link yet. This unit registers no name. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// 8-bit picture copies drawn by engine code this library does not link yet. This unit registers no name.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_02() noexcept;

} // namespace oa::kingdoms::present::core
