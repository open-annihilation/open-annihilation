// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Check the same shipped text against both games' Classic fonts.
#pragma once

#include "oa/present/game_text.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/paint/painter.hpp"

#include <cstddef>
#include <cstdio>
#include <fstream>
#include <string>
#include <string_view>

namespace oa::test {

/// Checks the accented capital of RÉGLAGES against the installed glyph at
/// 150%, where the bundled fonts are also available.
///
/// @param fonts the game's fonts
inline void check_classic_accent(const oa::ui::kit::Fonts& fonts) {
    namespace kit = oa::ui::kit;
    namespace paint = oa::ui::paint;
    namespace text = oa::platform::text_font;
    auto modern = text::FontStack::open(text::bundled_font_directory());
    OA_CHECK(modern != nullptr);
    if (!modern)
        return;
    for (const auto role : {kit::FontRole::regular, kit::FontRole::small}) {
        const bool small = role == kit::FontRole::small;
        const auto& face = small ? fonts.small : fonts.regular;
        const auto byte =
            (small ? fonts.small_characters : fonts.regular_characters).byte_for(U'É');
        OA_CHECK(byte && face.font.glyphs[*byte]);
        if (!byte || !face.font.glyphs[*byte])
            continue;
        const auto& glyph = *face.font.glyphs[*byte];
        auto pixels = paint::make_canvas(96, 96);
        paint::Painter painter(pixels);
        kit::Canvas canvas{.tones = &kit::olive_tones};
        canvas.fonts = &fonts;
        canvas.smooth.painter = &painter;
        canvas.smooth.fonts = modern.get();
        canvas.smooth.scale_percent = 150;
        const kit::Rect box{16, 16, 32, face.font.nominal_height};
        OA_CHECK(kit::measure_text(canvas, role, "É") == glyph.width);
        kit::box_text(canvas, role, "É", box, kit::Align::left, {255, 255, 255});
        std::size_t inked = 0;
        for (int32_t y = 0; y < glyph.height; ++y)
            for (int32_t x = 0; x < glyph.width; ++x) {
                const auto at =
                    static_cast<std::size_t>(y) * glyph.width + static_cast<std::size_t>(x);
                const bool ink = glyph.coverage[at] && face.ink[glyph.pixels[at]];
                const int32_t left = 16 + x - glyph.origin_x;
                const int32_t top = 15 + y - glyph.origin_y;
                const auto pixel = paint::pixel_at(pixels, (left * 3 + 1) / 2, (top * 3 + 1) / 2);
                OA_CHECK((pixel.a != 0) == ink);
                if (ink)
                    ++inked;
            }
        OA_CHECK(inked > 0);
    }
}

/// Checks for whole lines that must switch fonts because a letter is missing.
/// An individual symbol can still use the bundled face.
///
/// @param fonts the fonts
/// @param path the catalogue file
inline void check_classic_catalogue(const oa::ui::kit::Fonts& fonts, const char* path) {
    namespace kit = oa::ui::kit;
    std::ifstream file(path);
    std::size_t lines = 0;
    std::size_t other = 0;
    for (std::string line; std::getline(file, line);) {
        // English is the section name. Each language has one line under it.
        std::string_view text = line;
        if (text.starts_with('[') && text.ends_with(']'))
            text = text.substr(1, text.size() - 2);
        else if (text.size() >= 5 && text[0] == '\t' && text[3] == '=' && text.back() == ';')
            text = text.substr(4, text.size() - 5);
        else
            continue;
        ++lines;
        for (const kit::FontRole role : {kit::FontRole::regular, kit::FontRole::small}) {
            const std::string shown = kit::with_stand_ins(fonts, role, text);
            if (!oa::present::drawn_whole_in_modern_fonts(
                    shown,
                    role == kit::FontRole::small ? fonts.small_characters : fonts.regular_characters
                ))
                continue;
            if (++other <= 5)
                std::fprintf(stderr, "whole line needs the bundled font: %s\n", line.c_str());
        }
    }
    std::printf("game fonts: %zu lines, %zu whole-line fallbacks\n", lines, other);
    OA_CHECK(lines > 10000);
    OA_CHECK(other == 0);
}

} // namespace oa::test
