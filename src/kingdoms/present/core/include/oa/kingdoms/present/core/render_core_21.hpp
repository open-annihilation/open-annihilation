// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A held palette, a frame index, a picture header and load, and a picture-or-children draw. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// A held palette, a frame index, a picture header and load, and a picture-or-children draw.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_21() noexcept;

} // namespace oa::kingdoms::present::core
