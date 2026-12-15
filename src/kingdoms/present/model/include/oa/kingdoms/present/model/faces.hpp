// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace oa::kingdoms::present::model {

/// A model without a selection face keeps the first face in place.
inline constexpr int32_t no_selection_face = -1;
inline constexpr int32_t selection_slot = 0;
inline constexpr int32_t first_sorted_face = 1;

/// Lists the operations still to implement for face ordering and picking.
[[nodiscard]] std::span<const std::string_view> faces_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
