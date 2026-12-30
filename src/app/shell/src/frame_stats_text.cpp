// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/app/shell/frame_stats_text.hpp"

#include "oa/ui/kit/text.hpp"

#include <cstddef>

namespace oa::app::frame_stats_panel {

namespace kit = oa::ui::kit;
using oa::platform::text_font::FontStack;

namespace {

/// Rows between a row's top and its capitals.
constexpr int kCapitalsInset = 1;
/// A scale of 1, as the kit's type takes it.
constexpr int32_t kPercent = 100;

/// The type the panel is written in: the interface's small text.
constexpr kit::ModernType kPanelType = kit::modern_type(kit::FontRole::small, false);

/// Returns a text's width in the panel's type.
int text_width(void* context, std::string_view text) {
    return kit::modern_width(*static_cast<FontStack*>(context), text, kPanelType, 0);
}

} // namespace

PanelText::PanelText(FontStack& fonts)
    : fonts_(fonts), capitals_(kit::modern_capitals(fonts, kPanelType, kPercent)) {
}

TextWidthHooks PanelText::widths() const noexcept {
    return {&fonts_, text_width};
}

void PanelText::write(
    int32_t x, int32_t y, std::string_view text, int scale, const TextInk& ink
) const {
    const auto line = kit::modern_line(fonts_, text, kPanelType, 0, scale * kPercent);
    const int32_t baseline = y + (kCapitalsInset + capitals_) * scale;
    for (const auto& glyph : line.glyphs) {
        const auto& cover = glyph.coverage;
        const int32_t left = x + glyph.pen - cover.origin;
        const int32_t top = baseline - cover.baseline;
        for (int32_t row = 0; row < cover.height; ++row)
            for (int32_t column = 0; column < cover.width; ++column) {
                const auto at = static_cast<std::size_t>(row) * cover.width + column;
                if (cover.alpha[at] != 0)
                    ink.cover(ink.context, left + column, top + row, cover.alpha[at]);
            }
    }
}

} // namespace oa::app::frame_stats_panel
