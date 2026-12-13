// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The font handler: how many fonts it holds, and the directory and file the
// text startup selects. No routine of this unit is declared.
#pragma once

#include <span>
#include <string_view>

namespace oa::kingdoms::ui::text::fonts {

/// Directory joined in front of a font file name.
inline constexpr std::string_view font_directory = "Fonts\\";

/// Font file the text startup loads and selects.
inline constexpr std::string_view default_font_file = "Times New Roman (100B).gaf";

/// How many fonts the handler holds at once.
inline constexpr int font_slot_count = 12;

/// How many glyphs one font slot holds.
inline constexpr int glyphs_per_font = 256;

/// Names the routines of this unit that have no body yet.
///
/// @return the names; this unit declares none
[[nodiscard]] std::span<const std::string_view> not_implemented_routines() noexcept;

} // namespace oa::kingdoms::ui::text::fonts
