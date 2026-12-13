// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Sliding window and match tree. This module implements none of them.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::transport {

/// Names this unit still has to implement.
[[nodiscard]] std::span<const std::string_view> not_implemented_compress() noexcept;

} // namespace oa::kingdoms::netgame::transport
