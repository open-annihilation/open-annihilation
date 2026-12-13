// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Screens filed beside text: the build menu, animated controls, the cursor
// restore, and the online login. This unit declares no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::text::screens {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::screens
