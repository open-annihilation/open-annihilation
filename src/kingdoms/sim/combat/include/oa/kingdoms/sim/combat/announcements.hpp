// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A unit's death told to the other players, and the shot this machine creates.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::sim::combat {

/// Names of the combat routines declared here that have no body yet.
///
/// @return those names, in declaration order
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::sim::combat
