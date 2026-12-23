// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The performance statistics panel's text in the interface's own small type,
// for a game that does not write the panel in a font of its own.
#pragma once

#include "oa/app/shell/frame_stats_panel.hpp"
#include "oa/platform/text_font.hpp"

#include <cstdint>
#include <string_view>

namespace oa::app::frame_stats_panel {

/// Source pixels from one of the panel's rows to the next in this type.
inline constexpr int kInterfaceRowHeight = 13;

/// Where the text's pixels go.
struct TextInk {
    void* context{}; ///< handed to `cover`
    /// Covers one pixel with the text's colour, 1 to 255 of 255.
    void (*cover)(void* context, int32_t x, int32_t y, uint8_t alpha){};
};

/// Measures and writes the panel's texts in the interface's small type.
class PanelText {
  public:

    /// Reads the type's measures.
    ///
    /// @param fonts the interface's fonts, which outlive this
    explicit PanelText(oa::platform::text_font::FontStack& fonts);

    /// Returns what fit_panel and draw_panel measure the texts with.
    ///
    /// @return the hooks, which last as long as the fonts
    [[nodiscard]] TextWidthHooks widths() const noexcept;

    /// Writes one text of a row.
    ///
    /// @param x the text's left, in the picture's pixels
    /// @param y the row's top, in the picture's pixels
    /// @param text the text
    /// @param scale the panel's scale
    /// @param ink where its pixels go
    void write(int32_t x, int32_t y, std::string_view text, int scale, const TextInk& ink) const;

  private:

    oa::platform::text_font::FontStack& fonts_;
    int32_t capitals_{}; ///< rows the type's capitals stand, at a scale of 1
};

} // namespace oa::app::frame_stats_panel
