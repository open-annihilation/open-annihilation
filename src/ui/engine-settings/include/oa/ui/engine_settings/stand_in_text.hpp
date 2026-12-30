// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bundled fonts in place of a game's own, for a dialog shown before any
// game's fonts are read.
#pragma once

#include "oa/platform/text_font.hpp"
#include "oa/present/game_text.hpp"

#include <memory>
#include <string>
#include <unordered_map>

namespace oa::ui::engine_settings {

/// Draws the dialogs' text in the bundled fonts for as long as it lives: it
/// installs text hooks of its own, and puts back those in place before.
class StandInText {
  public:

    /// Installs the hooks.
    ///
    /// @param fonts the fonts, which outlive this; null draws no text
    explicit StandInText(oa::platform::text_font::FontStack* fonts);

    /// Puts the hooks in place before back.
    ~StandInText();

    StandInText(const StandInText&) = delete;
    StandInText& operator=(const StandInText&) = delete;

    /// Lets go of the lines drawn so far, for fonts that changed.
    void forget_lines() noexcept { lines_.clear(); }

  private:

    oa::present::GameTextHooks previous_{};       ///< the hooks in place before
    oa::platform::text_font::FontStack* fonts_{}; ///< the fonts
    std::unordered_map<std::string, std::shared_ptr<const oa::present::TextMask>>
        lines_{}; ///< the lines drawn, kept for the frames that draw them again
};

} // namespace oa::ui::engine_settings
