// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Build menu, command buttons and the progress readout. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::hud {

/// Names this part of the battle display still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_commands() noexcept;

} // namespace oa::kingdoms::ui::hud
