// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The figures of a player's row in the resource panel (ui.resource-panel).
#pragma once

#include <cstddef>
#include <cstdint>

namespace oa::ui::resource_figures {

/// Pixels of a full storage bar, which shows at most one less.
inline constexpr int32_t bar_width = 100;

/// Formats a stored amount: whole below 10000, thousands to one decimal
/// with a K below 100000, whole thousands with a K from there.
///
/// @param[out] out destination
/// @param size bytes of `out`
/// @param amount the amount
void format_panel_amount(char* out, std::size_t size, float amount);

/// Returns the filled pixels of a storage bar: the stored share of the
/// capacity of 100 pixels, truncated, at most 99; none for no capacity.
///
/// @param stored the stored amount
/// @param capacity the storage capacity
/// @return the pixels, 0 to 99
[[nodiscard]] int32_t panel_bar_pixels(float stored, float capacity) noexcept;

/// Formats an income: metal to one decimal, energy whole, both with a plus.
///
/// @param[out] out destination
/// @param size bytes of `out`
/// @param income the income
/// @param metal true for metal
void format_panel_income(char* out, std::size_t size, float income, bool metal);

} // namespace oa::ui::resource_figures
