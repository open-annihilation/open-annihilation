// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Document helpers grouped with definition text. This module declares none of them.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::data::tdf::document {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::data::tdf::document
