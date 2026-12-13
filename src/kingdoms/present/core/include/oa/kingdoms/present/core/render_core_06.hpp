// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// GIF frames and the LZW decode. These routines have no body yet.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::core {

/// GIF frames and the LZW decode.
///
/// @return the names that have no body yet, in a fixed order
[[nodiscard]] std::span<const std::string_view> pending_render_core_06() noexcept;

} // namespace oa::kingdoms::present::core
