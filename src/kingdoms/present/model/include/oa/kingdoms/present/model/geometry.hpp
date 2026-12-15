// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::present::model {

/// Lists the operations still to implement for geometry loading.
[[nodiscard]] std::span<const std::string_view> geometry_not_implemented() noexcept;

} // namespace oa::kingdoms::present::model
