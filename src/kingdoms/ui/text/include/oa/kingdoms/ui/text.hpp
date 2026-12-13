// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Kingdoms on-screen text. The kerning table and the 1-bit raster already
// exist outside this library. Startup declares the routines that load the
// default font, draw and measure a glyph run, copy a font name and reload
// the fonts.
#pragma once

#include "oa/kingdoms/ui/text/fonts.hpp"
#include "oa/kingdoms/ui/text/kerning.hpp"
#include "oa/kingdoms/ui/text/screens.hpp"
#include "oa/kingdoms/ui/text/startup.hpp"

#include <string_view>

namespace oa::kingdoms::ui::text {

/// Prints `not implemented:` and the routine name, then ends the program.
///
/// @param name the routine that has no body yet
[[noreturn]] void not_implemented(std::string_view name) noexcept;

} // namespace oa::kingdoms::ui::text
