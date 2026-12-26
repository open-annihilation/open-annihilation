// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/kingdoms/ui/text/modern_text.hpp"

#include "oa/base/text/encoding.hpp"
#include "oa/base/text/line_break.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace oa::kingdoms::ui::text::modern {
namespace {

namespace base_text = oa::base::text;
namespace drawing = oa::present::drawing;
namespace text_font = oa::platform::text_font;

/// The smallest letters that can be read, in pixels per em.
constexpr int32_t least_letter_size = 8;
/// The same of ideographs, whose strokes fill in sooner.
constexpr int32_t least_ideograph_size = 10;
/// Ends a caption its box has no room for.
constexpr std::string_view ellipsis = "\xE2\x80\xA6";

/// Pixels per em beside an installed font: as many as its capitals are high,
/// but not too few to read.
int32_t nominal_size(const Font& font) noexcept {
    return std::clamp(font.line_height, text_font::label_pixel_size, text_font::max_pixel_size);
}

text_font::Style style_at(const Hooks& hooks, const Font& font, int32_t size) noexcept {
    text_font::Style style;
    style.pixel_size = size;
    style.rendering = text_font::Rendering::antialiased;
    style.weight = font.bold ? text_font::Weight::bold : text_font::Weight::regular;
    // Smaller than the language asks only in a box that has no more room.
    const int32_t asked = hooks.language ? hooks.language->least_ideograph_size : 0;
    style.least_cjk_pixel_size =
        size < nominal_size(font) ? std::min(asked, std::max(size, least_ideograph_size)) : asked;
    return style;
}

/// Rows of letters this size need this step so that marks do not touch.
int32_t step_at(int32_t size) noexcept {
    return size + size / 3;
}

bool is_letter(char32_t character) noexcept {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z') ||
           character >= base_text::first_high_byte;
}

/// Visits each character of a text that is drawn, with the place it starts at.
///
/// The bytes left of a character that did not fit the buffer it was written into are
/// passed over.
template <typename Visit>
void each_character(std::string_view text, const Visit& visit) {
    bool after_utf8 = false;
    for (std::size_t at = 0; at < text.size();) {
        const auto read = base_text::break_character(text.substr(at));
        const auto lead = static_cast<unsigned char>(text[at]);
        if (!after_utf8 || read.bytes > 1 || lead < base_text::first_high_byte) {
            visit(at, read);
            if (lead != ' ')
                after_utf8 = read.bytes > 1;
        }
        at += read.bytes;
    }
}

std::vector<drawing::GlyphEnd>
characters_at(const Hooks& hooks, const text_font::Style& style, std::string_view line) {
    std::vector<drawing::GlyphEnd> ends;
    auto* fonts = hooks.fonts(hooks.context);
    const auto laid = fonts ? fonts->layout(line, style) : std::nullopt;
    std::size_t placed = 0;
    int32_t pen = 0;
    for (std::size_t at = 0; at < line.size();) {
        const auto bytes = base_text::break_character(line.substr(at)).bytes;
        // A character that draws nothing is not among those laid out.
        if (laid && placed < laid->size() && (*laid)[placed].start == at) {
            pen = (*laid)[placed].pen + (*laid)[placed].advance;
            ++placed;
        }
        ends.push_back({at, bytes, pen});
        at += bytes;
    }
    return ends;
}

int32_t width_at(const Hooks& hooks, const text_font::Style& style, std::string_view line) {
    const auto ends = characters_at(hooks, style, line);
    return ends.empty() ? 0 : ends.back().end;
}

/// Breaks at line feeds, and where `room` is positive also at the last place a row may.
std::vector<drawing::CaptionRow>
rows_at(const Hooks& hooks, const text_font::Style& style, int32_t room, std::string_view text) {
    std::vector<drawing::CaptionRow> rows;
    for (std::size_t start = 0; start <= text.size();) {
        const auto end = std::min(text.find('\n', start), text.size());
        const auto line = text.substr(start, end - start);
        if (room <= 0 || line.empty())
            rows.push_back({start, line.size()});
        else
            drawing::wrap_glyph_rows(
                line, characters_at(hooks, style, line), room, [&](const drawing::CaptionRow& row) {
                    rows.push_back({start + row.offset, row.bytes});
                }
            );
        start = end + 1;
    }
    return rows;
}

void draw_line(
    const Hooks& hooks,
    const Font& font,
    const text_font::Style& style,
    int32_t x,
    int32_t baseline,
    std::string_view line
) {
    auto* fonts = hooks.fonts(hooks.context);
    const auto drawn = fonts ? fonts->draw(line, style) : std::nullopt;
    if (drawn && drawn->width > 0 && drawn->height > 0)
        hooks.paint(hooks.context, font.slot, x, baseline, *drawn);
}

/// A caption laid out for its box.
struct Fitted {
    std::vector<drawing::CaptionRow> rows{};
    int32_t size{};
    int32_t step{};
    bool whole{}; ///< every row is as wide as the box or less, and the box holds them all
};

/// Lays a caption out at the largest size at which the box holds all of it.
Fitted
fit(const Hooks& hooks,
    const Font& font,
    int32_t width,
    int32_t height,
    std::string_view text,
    bool wrap) {
    const auto nominal = nominal_size(font);
    const auto least = base_text::has_wide_script(text) ? least_ideograph_size : least_letter_size;
    Fitted fitted;
    for (auto size = nominal; size >= least; --size) {
        const auto style = style_at(hooks, font, size);
        fitted.size = size;
        fitted.rows = rows_at(hooks, style, wrap ? width : 0, text);
        fitted.step = size == nominal ? row_spacing(font) : step_at(size);
        const auto count = static_cast<int32_t>(fitted.rows.size());
        const bool narrow = std::ranges::all_of(fitted.rows, [&](const drawing::CaptionRow& row) {
            return width_at(hooks, style, text.substr(row.offset, row.bytes)) <= width;
        });
        fitted.whole = narrow && (count == 1 || count * fitted.step <= height);
        if (fitted.whole)
            break;
    }
    return fitted;
}

/// Shortens a line until it and an ellipsis are as wide as the box.
std::string
shortened(const Hooks& hooks, const text_font::Style& style, int32_t width, std::string_view line) {
    const auto room = width - width_at(hooks, style, ellipsis);
    auto kept = drawing::fit_glyph_prefix(characters_at(hooks, style, line), room);
    while (kept > 0 && line[kept - 1] == ' ')
        --kept;
    return std::string(line.substr(0, kept)) + std::string(ellipsis);
}

} // namespace

bool prepare(const Hooks* hooks, std::string& text) {
    if (hooks == nullptr)
        return false;
    const bool whole_language = hooks->language != nullptr && hooks->language->whole;
    const bool every = whole_language || hooks->whole_line;
    // The game's own text, and most of what is drawn.
    if (!every && !base_text::has_multibyte_character(text))
        return false;
    std::string installed;
    std::string utf8;
    bool wanted = hooks->whole_line;
    each_character(text, [&](std::size_t at, const base_text::BreakCharacter& read) {
        const auto lead = static_cast<unsigned char>(text[at]);
        const auto character =
            read.bytes == 1 ? base_text::code_page_character(lead) : read.character;
        const auto byte =
            read.bytes == 1 ? std::optional(lead) : base_text::code_page_byte(read.character);
        wanted = wanted || !byte || (whole_language && is_letter(character));
        installed.push_back(static_cast<char>(byte.value_or('?')));
        base_text::append_utf8(utf8, character);
    });
    const bool modern =
        wanted && hooks->fonts != nullptr && hooks->fonts(hooks->context) != nullptr;
    text = std::move(modern ? utf8 : installed);
    return modern;
}

std::vector<std::size_t> character_starts(std::string_view text) {
    std::vector<std::size_t> starts;
    each_character(text, [&starts](std::size_t at, const base_text::BreakCharacter&) {
        starts.push_back(at);
    });
    return starts;
}

std::vector<drawing::GlyphEnd>
characters(const Hooks& hooks, const Font& font, std::string_view line) {
    return characters_at(hooks, style_at(hooks, font, nominal_size(font)), line);
}

int32_t width(const Hooks& hooks, const Font& font, std::string_view line) {
    return width_at(hooks, style_at(hooks, font, nominal_size(font)), line);
}

std::vector<drawing::CaptionRow>
rows(const Hooks& hooks, const Font& font, int32_t room, std::string_view text) {
    return rows_at(hooks, style_at(hooks, font, nominal_size(font)), std::max(room - 1, 1), text);
}

int32_t row_spacing(const Font& font) noexcept {
    return std::max(font.spacing, step_at(nominal_size(font)));
}

void draw(const Hooks& hooks, const Font& font, int32_t x, int32_t y, std::string_view line) {
    draw_line(
        hooks, font, style_at(hooks, font, nominal_size(font)), x, y + font.line_height, line
    );
}

void draw_box(
    const Hooks& hooks,
    const Font& font,
    int32_t x,
    int32_t y,
    int32_t box_width,
    int32_t box_height,
    std::string_view text,
    const drawing::CaptionBoxStyle& style
) {
    if (text.empty() || box_width < 1)
        return;
    auto fitted = fit(hooks, font, box_width, box_height, text, style.wrap);
    if (!fitted.whole && !style.wrap) {
        auto wrapped = fit(hooks, font, box_width, box_height, text, true);
        if (wrapped.whole)
            fitted = std::move(wrapped);
    }
    const auto font_style = style_at(hooks, font, fitted.size);
    const auto line_height = font.line_height * fitted.size / nominal_size(font);
    const auto held = std::max<std::size_t>(
        1, static_cast<std::size_t>(std::max(box_height, 0) / std::max(fitted.step, 1))
    );
    const bool cut = fitted.rows.size() > held;
    if (cut)
        fitted.rows.resize(held);
    const auto count = static_cast<int32_t>(fitted.rows.size());
    const auto used = count == 1 ? line_height : count * fitted.step;
    // The first row stays in the box when its font is higher than it.
    int32_t row = std::max(y, drawing::align_span(y, box_height, used, style.vertical));
    for (const auto& part : fitted.rows) {
        std::string line(text.substr(part.offset, part.bytes));
        const bool last = &part == &fitted.rows.back();
        auto across = width_at(hooks, font_style, line);
        if (across > box_width || (cut && last)) {
            line = shortened(hooks, font_style, box_width, line);
            across = width_at(hooks, font_style, line);
        }
        draw_line(
            hooks,
            font,
            font_style,
            drawing::align_span(x, box_width, across, style.horizontal, true),
            row + line_height,
            line
        );
        row += fitted.step;
    }
}

} // namespace oa::kingdoms::ui::text::modern
