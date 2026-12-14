// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Camera, presets and order outlines.
#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::view {

/// Clears the camera state for a new match.
void render_zero_camera_block(KingdomsGame& game) noexcept;

/// Lists the camera, presets and order outlines routines without bodies.
/// @return the pending names
[[nodiscard]] std::span<const std::string_view> camera_not_implemented() noexcept;

} // namespace oa::kingdoms::present::view
