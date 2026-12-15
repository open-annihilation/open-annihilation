// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Indexed pictures for the ground and their texture sections.
#pragma once

#include "oa/kingdoms/present/core/picture_records.hpp"
#include "oa/kingdoms/present/core/render_core_19.hpp"

#include <span>
#include <string_view>

namespace oa::kingdoms::present::terrain {

/// Width and height in pixels of one indexed ground section.
inline constexpr int32_t section_pixels = 256;

/// Returns the owned surface block, replacing it if its edges need padding to whole sections.
[[nodiscard]] oa_ref32 render_note_terrain_gap(
    oa_ref32 surface, core::ImageBuffers& images, const core::PictureAccess& access
);

/// Lists the terrain routines that are not implemented.
/// @return names in loading order
[[nodiscard]] std::span<const std::string_view> sections_not_implemented() noexcept;

} // namespace oa::kingdoms::present::terrain
