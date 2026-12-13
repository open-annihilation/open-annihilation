// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text startup and the calls that forward to the font handler. None of them
// is named yet, so this unit declares no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::text::startup {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::startup
