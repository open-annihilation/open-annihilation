// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The definition-text load beside the quick-start profile. This module declares none of it.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::loads {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::tdf::loads
