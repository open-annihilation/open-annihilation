// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Projection, picking and tiled pictures.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::view {

/// Lists the projection, picking and tiled pictures routines without bodies.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> projection_not_implemented() noexcept;

} // namespace oa::kingdoms::present::view
