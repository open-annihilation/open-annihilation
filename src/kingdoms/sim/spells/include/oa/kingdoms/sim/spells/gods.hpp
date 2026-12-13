// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// God timing grouped with spells. This module declares none of it.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::spells::gods {

/// Names the routines of this unit that are not implemented yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented() noexcept;

} // namespace oa::kingdoms::sim::spells::gods
