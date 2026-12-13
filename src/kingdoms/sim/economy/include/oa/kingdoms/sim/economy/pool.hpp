// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Each seat's mogrium pool. No routine is declared yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::economy::pool {

/// Names of this unit that have no body yet.
///
/// @return the names; this unit has none
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::economy::pool
