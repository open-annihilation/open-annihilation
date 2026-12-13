// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kerning table and the 1-bit character raster. Both already exist
// outside this library. This unit declares no routine.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::text::kerning {

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::kerning
