// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Order steps grouped beside sound. This unit declares no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::audio::sound {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_order_steps() noexcept;

} // namespace oa::kingdoms::audio::sound
