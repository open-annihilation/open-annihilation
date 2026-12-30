// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The game's own two text fonts, for Open Annihilation's screens in the
// Classic look. This fills GameSurface::classic_fonts and draws nothing, so
// the fonts' type comes from that seam's header.
#pragma once

#include "oa/app/shell/game_surface.hpp"
#include "oa/formats/hpi.hpp"

#include <optional>

namespace oa::kingdoms::app {

/// Loads the fonts Kingdoms' own menus and panels write in: the bold one for
/// labels and buttons, the plain one for small text. Each letter keeps the
/// room the game gives it, so a word is as wide as on the game's own screens,
/// without the adjustments between two letters.
///
/// Throws std::exception when a font is malformed.
///
/// @param store the mounted game files
/// @return the fonts; none where the installation lacks one of them
[[nodiscard]] std::optional<oa::ui::kit::Fonts> load_classic_fonts(AssetStore& store);

} // namespace oa::kingdoms::app
