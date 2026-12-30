// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A notice and a question: their text wrapped and placed, their display
// lists, what pointer, finger and key events do to them, and their drawing.
// A work dialog is the same panel with one line and a bar or a spinner, and
// no buttons. The arithmetic is the settings dialog's notices' and prompts',
// moved here unchanged but for a question's buttons, which also fit their
// captions in the fonts; a box's width and greatest height are its size class's.

#include "oa/ui/kit/components_more.hpp"

#include "oa/ui/kit/canvas.hpp"
#include "oa/ui/kit/chrome.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/controls.hpp"
#include "oa/ui/kit/state_colours.hpp"
#include "oa/ui/kit/text.hpp"
#include "oa/ui/paint/painter.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::ui::kit {

namespace {

/// The Compact metrics every notice and question is placed by, but for its
/// width and its greatest height, which are its size class's.
constexpr const Metrics& metrics = compact_metrics;

/// The text's first column.
constexpr int32_t text_left = compact_metrics.padding;

/// Returns a box's width at its size class.
///
/// @param size_class the class
/// @return the width, in points
int32_t box_width(SizeClass size_class) noexcept {
    return metrics_of(size_class).notice_width;
}

/// Returns the header's band under a question's top edge: Compact's band at
/// Compact, and Kit 2's window header at Regular and Large, as Settings'
/// header is.
///
/// @param size_class the question's class
/// @return the band's height, in points
int32_t question_header_height(SizeClass size_class) noexcept {
    return size_class == SizeClass::compact ? metrics.header_height
                                            : metrics_of(size_class).window_header_height;
}

/// Returns the row a question's text starts at: a notice's, moved down by
/// as much as the question's header is taller than a notice's.
///
/// @param size_class the question's class
/// @return the row, in points from the question's top
int32_t question_text_top(SizeClass size_class) noexcept {
    return metrics.text_top + question_header_height(size_class) - metrics.header_height;
}

/// Returns the text's width in a box.
///
/// @param width the box's width
/// @return the text's width, in points
int32_t line_width_in(int32_t width) noexcept {
    return width - 2 * metrics.padding;
}

/// Returns the width inside a box's edge.
///
/// @param width the box's width
/// @return the width, in points
int32_t inner_width_in(int32_t width) noexcept {
    return width - 2 * metrics.edge;
}

/// The text's lines and the row under the last of them.
struct PlacedText {
    std::vector<PlacedLine> lines{}; ///< every line, top to bottom, before any is cut
    int32_t bottom{};                ///< the row under the last line
};

/// Places a lead, paragraphs and a failure under the header from a row: the
/// lead wrapped in the regular font between words, paths in the regular font
/// broken at their separators, the rest in the small font with a new line
/// starting a line and the rest broken between words, paragraph_gap rows
/// between them.
///
/// @param paragraphs the text
/// @param failure the failure line's text; empty for none
/// @param regular a text's width in the regular font
/// @param small a text's width in the small font
/// @param width the box's width
/// @param top the first line's row
/// @param lead the lead's text; empty for none
/// @return the lines and the row under them
PlacedText place_text(
    const std::vector<Paragraph>& paragraphs,
    std::string_view failure,
    const Measure& regular,
    const Measure& small,
    int32_t width,
    int32_t top = metrics.text_top,
    std::string_view lead = {}
) {
    const int32_t line_width = line_width_in(width);
    PlacedText placed{};
    int32_t row = top;
    bool first = true;
    const auto add = [&](const std::vector<std::string>& wrapped,
                         bool path,
                         bool is_failure,
                         bool is_lead = false) {
        if (!first)
            row += metrics.paragraph_gap;
        first = false;
        const int32_t line_height = path || is_lead ? metrics.regular_line : metrics.small_line;
        for (const auto& text : wrapped) {
            PlacedLine line{text, path, is_failure, {text_left, row, line_width, line_height}};
            line.lead = is_lead;
            placed.lines.push_back(std::move(line));
            row += line_height;
        }
    };
    if (!lead.empty())
        add(wrap(lead, line_width, regular), false, false, true);
    for (const auto& paragraph : paragraphs) {
        if (paragraph.path) {
            add(wrap_path(paragraph.text, line_width, regular), true, false);
            continue;
        }
        // A new line is its own line, so a list of notes does not run together.
        WrapRules rules;
        rules.newlines = true;
        add(wrap(paragraph.text, line_width, small, rules), false, false);
    }
    if (!failure.empty())
        add(wrap(failure, line_width, small), false, true);
    placed.bottom = row;
    return placed;
}

/// Returns the height of a box whose text ends at a row: its text, the gap
/// under it and the footer, from its class's least to its greatest height.
///
/// @param text_bottom the row under the text
/// @param size_class the box's size class
/// @return the height
int32_t height_for(int32_t text_bottom, SizeClass size_class) noexcept {
    const Metrics& sized = metrics_of(size_class);
    return std::clamp(
        text_bottom + metrics.text_bottom_gap + 1 + metrics.footer_height + metrics.edge,
        sized.least_notice_height,
        sized.greatest_notice_height
    );
}

/// Returns the row of the line over a box's footer.
///
/// @param height the box's height
/// @return the row
int32_t footer_rule_of(int32_t height) noexcept {
    return height - metrics.edge - metrics.footer_height - 1;
}

/// Returns the top row of a box's footer buttons.
///
/// @param height the box's height
/// @return the row
int32_t button_top_of(int32_t height) noexcept {
    return footer_rule_of(height) + 1 + (metrics.footer_height - metrics.button_height) / 2;
}

/// Tells whether a rectangle's bottom lies above the footer's rule by half
/// the gap kept under the text.
///
/// @param rect the rectangle
/// @param footer_rule the row of the line over the footer
/// @return true when it fits
bool fits_over(const Rect& rect, int32_t footer_rule) noexcept {
    return rect.y + rect.height <= footer_rule - metrics.text_bottom_gap / 2;
}

/// Returns the lines of placed text a box's height does not cut.
///
/// @param lines the lines
/// @param footer_rule the row of the line over the footer
/// @return the lines that fit
std::vector<PlacedLine> lines_that_fit(std::vector<PlacedLine> lines, int32_t footer_rule) {
    std::vector<PlacedLine> fitting;
    for (auto& line : lines)
        if (fits_over(line.rect, footer_rule))
            fitting.push_back(std::move(line));
    return fitting;
}

/// Returns the title's place in the header.
///
/// @param width the box's width
/// @param header_height the header's band; a notice's is Compact's
/// @return the rectangle, in points
Rect title_rect(int32_t width, int32_t header_height = metrics.header_height) noexcept {
    const int32_t title_left = notice_mark.x + notice_mark.width + metrics.header_gap;
    return {title_left, metrics.edge, width - metrics.padding - title_left, header_height};
}

/// OK and the open button, placed.
struct NoticeButtons {
    Rect ok{};   ///< OK, at the footer's right
    Rect open{}; ///< the open button, before OK
};

/// Tells whether a notice draws the button that opens a folder.
///
/// @param notice the notice
/// @return true when its open caption is not empty
bool notice_opens(const Notice& notice) noexcept {
    return !notice.open_caption.empty();
}

/// Returns a notice's buttons, which depend on its height and its width alone.
///
/// @param height the notice's height
/// @param width the notice's width
/// @return the buttons' rectangles
NoticeButtons notice_buttons(int32_t height, int32_t width) noexcept {
    const int32_t top = button_top_of(height);
    const Rect ok{
        width - metrics.padding - metrics.button_width,
        top,
        metrics.button_width,
        metrics.button_height
    };
    return {
        ok,
        {ok.x - metrics.button_gap - metrics.open_width,
         top,
         metrics.open_width,
         metrics.button_height}
    };
}

/// Returns a text's width in a font, or its estimated width without fonts.
///
/// @param fonts the fonts; null to estimate
/// @param role which font
/// @return the measure
Measure measure_in(const Fonts* fonts, FontRole role) {
    if (fonts == nullptr)
        return estimated_width;
    return [fonts, role](std::string_view text) { return text_width(*fonts, role, text); };
}

/// The width a work dialog's line is fitted to. The smooth form measures the
/// font it draws, in points, so a line that fits is not cut at the estimate
/// of seven points a character. Without that form, the game font or the
/// estimate is used.
///
/// @param canvas the canvas the dialog is drawn on
/// @return the measure, in points
Measure work_line_measure(const Canvas& canvas) {
    // The modern look measures in points at every scale.
    if (canvas.smooth.fonts == nullptr || canvas.smooth.painter == nullptr ||
        (canvas.fonts != nullptr && modern_look(*canvas.fonts)))
        return measure_in(canvas.fonts, FontRole::small);
    const int32_t scale = canvas.smooth.scale_percent > 0 ? canvas.smooth.scale_percent : 100;
    const int32_t pixels = std::max(
        int32_t{1},
        static_cast<int32_t>(std::lround(
            static_cast<double>(smooth_text_points(FontRole::small)) * static_cast<double>(scale) /
            100.0
        ))
    );
    oa::platform::text_font::FontStack* fonts = canvas.smooth.fonts;
    return [fonts, pixels, scale](std::string_view text) {
        const int drawn =
            oa::ui::paint::text_width(*fonts, text, pixels, smooth_text_bold(FontRole::small));
        return static_cast<int32_t>((int64_t{drawn} * 100) / scale);
    };
}

/// Returns a text as a notice shows it.
///
/// @param look_up the caller's look-up; unset shows the text as given
/// @param text the text
/// @return the text shown
std::string shown(const LookUp& look_up, std::string_view text) {
    return look_up ? std::string(look_up(text)) : std::string(text);
}

/// Appends a control.
///
/// @param[in,out] list the display list
/// @param id its number
/// @param rect where it lies
/// @param name its automation name
/// @param text its caption, for automation
void add_button_control(
    DisplayList& list, ControlId id, const Rect& rect, std::string name, std::string text
) {
    Control control;
    control.id = id;
    control.rect = rect;
    control.name = std::move(name);
    control.kind = ControlKind::button;
    control.text = std::move(text);
    list.controls.push_back(std::move(control));
}

/// Tells whether a text may name a control, or start its name, to automation.
///
/// @param id the text
/// @return true for a word of a-z, 0-9 and hyphens
bool sound_id(std::string_view id) noexcept {
    return !id.empty() && std::all_of(id.begin(), id.end(), [](char character) {
        return (character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') ||
               character == '-';
    });
}

/// Returns a control's name: a notice's or a question's word, then a word of its own.
///
/// @param word the notice's or the question's word
/// @param own the control's own word
/// @return <word>.<own>
std::string named(std::string_view word, std::string_view own) {
    return std::string(word) + "." + std::string(own);
}

/// Returns a notice's controls at a height, as a press tests them: OK, and
/// the open button when the notice has an open caption.
///
/// @param notice the notice
/// @param height the notice's height
/// @param ok OK's caption, for automation
/// @param open the open button's caption, for automation
/// @return the list, without items
DisplayList
notice_controls(const Notice& notice, int32_t height, std::string ok = {}, std::string open = {}) {
    const int32_t width = box_width(notice.size_class);
    const NoticeButtons buttons = notice_buttons(height, width);
    const std::string_view word = notice_word_of(notice);
    DisplayList list;
    add_button_control(list, notice_ok, buttons.ok, named(word, "ok"), std::move(ok));
    if (notice_opens(notice)) {
        add_button_control(list, notice_open, buttons.open, named(word, "open"), std::move(open));
        list.tab_order = {notice_open, notice_ok};
    } else {
        list.tab_order = {notice_ok};
    }
    return list;
}

/// Returns a question button's automation name.
///
/// @param word the question's word
/// @param button the button
/// @param index its place from the left, from 0
/// @return <word>.<id>, or <word>.button-<place from 1>
std::string
question_button_name(std::string_view word, const QuestionButton& button, std::size_t index) {
    if (sound_id(button.id))
        return named(word, button.id);
    return named(word, "button-" + std::to_string(index + 1));
}

/// Returns a question's controls at a height: its buttons, left to right.
///
/// @param question the question
/// @param height its height
/// @param fonts the fonts it is drawn in; null to estimate widths
/// @return the list, without items
DisplayList question_controls(const Question& question, int32_t height, const Fonts* fonts) {
    const std::vector<Rect> rects = question_button_rects(question, height, fonts);
    const std::string_view word = question_word_of(question);
    DisplayList list;
    for (std::size_t index = 0; index < rects.size(); ++index) {
        const auto id = static_cast<ControlId>(index);
        add_button_control(
            list,
            id,
            rects[index],
            question_button_name(word, question.buttons[index], index),
            question.buttons[index].caption
        );
        list.tab_order.push_back(id);
    }
    return list;
}

/// Appends a notice's or a question's text as a control automation reads
/// (notice_body): over the title and the lines that fit, taking no press.
///
/// @param[in,out] list the display list
/// @param word the notice's or the question's word
/// @param title the title's place
/// @param lines the lines that fit, placed
/// @param text the title, the paragraphs and the failure, as shown, one a line
void add_body(
    DisplayList& list,
    std::string_view word,
    const Rect& title,
    const std::vector<PlacedLine>& lines,
    std::string text,
    const std::vector<Rect>& more = {}
) {
    Rect over = title;
    const auto grow = [&over](const Rect& rect) {
        if (rect.width <= 0 || rect.height <= 0)
            return;
        const int32_t right = std::max(over.x + over.width, rect.x + rect.width);
        const int32_t bottom = std::max(over.y + over.height, rect.y + rect.height);
        over.x = std::min(over.x, rect.x);
        over.y = std::min(over.y, rect.y);
        over.width = right - over.x;
        over.height = bottom - over.y;
    };
    for (const PlacedLine& line : lines)
        grow(line.rect);
    for (const Rect& rect : more)
        grow(rect);
    Control body;
    body.id = notice_body;
    body.rect = over;
    body.enabled = false;
    body.name = named(word, "body");
    body.kind = ControlKind::area;
    body.focusable = false;
    body.text = std::move(text);
    list.controls.push_back(std::move(body));
}

/// Returns a notice's or a question's text as one line each: its title, its
/// paragraphs and its failure, when there is one.
///
/// @param title the title, as shown
/// @param paragraphs the paragraphs, as shown
/// @param failure the failure, as shown; empty for none
/// @return the lines, joined by line breaks
std::string
body_text(std::string title, const std::vector<std::string>& paragraphs, std::string_view failure) {
    std::string text = std::move(title);
    for (const std::string& paragraph : paragraphs)
        text += "\n" + paragraph;
    if (!failure.empty())
        text += "\n" + std::string(failure);
    return text;
}

/// Returns the header a notice or a question shows.
///
/// @param title the title, as shown
/// @param width the box's width
/// @return the header's look
HeaderLook header_of(std::string title, int32_t width) {
    HeaderLook header;
    header.width = width;
    header.title = std::move(title);
    header.title_width = title_rect(width).width;
    header.tracking = metrics.heading_tracking;
    return header;
}

/// Returns a question's title as its header shows it.
///
/// Measured as draw_header draws it: the regular font, the heading's
/// tracking, and the title's rectangle, after the font's stand-ins. A game
/// font draws the ellipsis as three stops, and the tracking counts each of
/// them, so the recorded line is wider than the ellipsis counted as one
/// character. A title that fits is unchanged. One that does not is cut
/// between words and ends with the ellipsis; a word that does not fit on its
/// own is cut by fit. With no fonts the title cannot be measured, so it is
/// unchanged.
///
/// @param title the title, as given
/// @param room the columns the title may take
/// @param fonts the fonts; null leaves the title
/// @return the title the header draws
std::string title_for_header(std::string_view title, int32_t room, const Fonts* fonts) {
    if (fonts == nullptr || title.empty())
        return std::string(title);
    // draw_boxed_text stands the line in, then measures that. Counting the
    // ellipsis as one character leaves the three stops two columns over.
    const Measure measure = [fonts](std::string_view shown) {
        const std::string drawn = with_stand_ins(*fonts, FontRole::regular, shown);
        return tracked_width(*fonts, FontRole::regular, drawn, metrics.heading_tracking);
    };
    if (room <= 0 || measure(title) <= room)
        return std::string(title);
    std::string kept;
    std::string fitted;
    std::size_t at = 0;
    while (at < title.size()) {
        while (at < title.size() && title[at] == ' ')
            ++at;
        if (at >= title.size())
            break;
        const std::size_t start = at;
        while (at < title.size() && title[at] != ' ')
            ++at;
        const std::string word(title.substr(start, at - start));
        const std::string next = kept.empty() ? word : kept + " " + word;
        const std::string candidate = next + std::string(ellipsis);
        if (measure(candidate) > room)
            break;
        kept = next;
        fitted = candidate;
    }
    if (!fitted.empty())
        return fitted;
    return fit(title, room, measure);
}

/// Returns a header word's width as draw_header draws it: the regular font
/// with the heading's tracking, after the font's stand-ins, or the estimate
/// with that tracking without fonts.
///
/// @param text the word
/// @param fonts the fonts; null to estimate
/// @return the width, in points; 0 for an empty word
int32_t header_word_width(std::string_view text, const Fonts* fonts) {
    if (text.empty())
        return 0;
    if (fonts != nullptr) {
        const std::string drawn = with_stand_ins(*fonts, FontRole::regular, text);
        return tracked_width(*fonts, FontRole::regular, drawn, metrics.heading_tracking);
    }
    const auto tracks = static_cast<int32_t>(character_count(text)) - 1;
    return estimated_width(text) + metrics.heading_tracking * std::max(tracks, int32_t{0});
}

/// A question's header words as its header draws them.
struct QuestionHeader {
    std::string title{};     ///< the title, cut to leave the second word its room
    std::string second{};    ///< the second word, cut only when it does not fit alone
    int32_t second_width{};  ///< the second word's width, as drawn
    int32_t header_height{}; ///< the band's height (question_header_height)
};

/// Returns a question's header words: the second word whole, or cut to the
/// title's room when it alone does not fit there, and the title cut to what
/// the second word and the gap before it leave.
///
/// @param question the question
/// @param box_width the question's width
/// @param fonts the fonts; null leaves the words whole
/// @return the words
QuestionHeader
question_header_words(const Question& question, int32_t box_width, const Fonts* fonts) {
    QuestionHeader header;
    header.header_height = question_header_height(question.size_class);
    const int32_t room = title_rect(box_width, header.header_height).width;
    header.second = question.second;
    if (fonts != nullptr && header_word_width(header.second, fonts) > room) {
        const Measure measure = [fonts](std::string_view shown) {
            return header_word_width(shown, fonts);
        };
        header.second = fit(header.second, room, measure);
    }
    header.second_width = header_word_width(header.second, fonts);
    const int32_t taken = header.second.empty() ? 0 : header.second_width + metrics.header_gap;
    header.title = title_for_header(question.title, std::max(room - taken, int32_t{0}), fonts);
    return header;
}

/// Returns the header a question shows: a notice's, with the second word
/// after the title when it has one, in a band of the question's own height.
/// Compact's band keeps the mark where a notice's header places it.
///
/// @param words the header's words (question_header_words)
/// @param width the question's width
/// @param fonts the fonts the title is measured in; null to estimate
/// @return the header's look
HeaderLook question_header(const QuestionHeader& words, int32_t width, const Fonts* fonts) {
    HeaderLook header = header_of(words.title, width);
    header.height = words.header_height == metrics.header_height ? 0 : words.header_height;
    if (!words.second.empty()) {
        header.title_width = header_word_width(words.title, fonts);
        header.second = words.second;
        header.second_width = words.second_width;
    }
    return header;
}

/// Returns a button's look.
///
/// @param caption its caption, as shown
/// @param accent true for the accent look, false for the plain one
/// @param control its number
/// @param hovered the control under the pointer
/// @param pressed the control a held press is on
/// @return the look
ButtonLook button_look(
    std::string caption, bool accent, ControlId control, ControlId hovered, ControlId pressed
) {
    return {
        std::move(caption),
        accent ? ButtonStyle::accent : ButtonStyle::plain,
        hovered == control,
        pressed == control && hovered == control,
        true,
    };
}

/// Returns the look a question's button is drawn in: the accent, then the
/// danger red, then the quiet caption, else the plain look.
///
/// @param button the button
/// @return the style
ButtonStyle style_of(const QuestionButton& button) noexcept {
    if (button.accent)
        return ButtonStyle::accent;
    if (button.danger)
        return ButtonStyle::danger;
    if (button.quiet)
        return ButtonStyle::quiet;
    return ButtonStyle::plain;
}

/// Returns a question button's look.
///
/// @param button the button
/// @param control its number
/// @param hovered the control under the pointer
/// @param pressed the control a held press is on
/// @return the look
ButtonLook question_button_look(
    const QuestionButton& button, ControlId control, ControlId hovered, ControlId pressed
) {
    ButtonLook look = button_look(button.caption, button.accent, control, hovered, pressed);
    look.style = style_of(button);
    // Settings' buttons read in the regular font.
    look.font = FontRole::regular;
    return look;
}

/// Draws a line of text.
///
/// @param canvas where it is drawn
/// @param line the line
/// @param text the text, as shown
void draw_text_line(const Canvas& canvas, const PlacedLine& line, std::string_view text) {
    box_text(
        canvas,
        line.path || line.lead ? FontRole::regular : FontRole::small,
        text,
        line.rect,
        Align::left,
        line.failure ? state_ink(StateTone::caution) : (line.path ? colour::hint : colour::text)
    );
}

/// Draws a button, and the focus ring round it when the keys mark it.
///
/// @param canvas where it is drawn
/// @param rect the button
/// @param look its look
/// @param marked true when the keys mark it
void draw_marked_button(
    const Canvas& canvas, const Rect& rect, const ButtonLook& look, bool marked
) {
    draw_button(canvas, rect, look);
    if (marked)
        draw_focus_ring(canvas, rect, true);
}

/// Appends a box's face and header: the window's face and the header with
/// its title and its second word.
///
/// @param[in,out] list the display list
/// @param height the box's height
/// @param width the box's width
/// @param look the header's look
/// @param header_height the header's band; a notice's is Compact's
void add_face_and_header(
    DisplayList& list,
    int32_t height,
    int32_t width,
    HeaderLook look,
    int32_t header_height = metrics.header_height
) {
    Item face;
    face.role = Role::fill;
    face.rect = {0, 0, width, height};
    face.colour = colour::panel;
    list.items.push_back(std::move(face));
    Item header;
    header.role = Role::header;
    header.rect = {metrics.edge, metrics.edge, inner_width_in(width), header_height};
    header.text = look.second.empty() ? look.title : look.title + " " + look.second;
    header.look = std::move(look);
    list.items.push_back(std::move(header));
}

/// Appends a line of text.
///
/// @param[in,out] list the display list
/// @param line the line
/// @param text the text, as shown
void add_text_line(DisplayList& list, const PlacedLine& line, std::string text) {
    Item item;
    item.role = Role::text;
    item.rect = line.rect;
    item.text = std::move(text);
    item.font = line.path || line.lead ? FontRole::regular : FontRole::small;
    item.align = Align::left;
    item.colour =
        line.failure ? state_ink(StateTone::caution) : (line.path ? colour::hint : colour::text);
    list.items.push_back(std::move(item));
}

/// Appends the footer's rule and band.
///
/// @param[in,out] list the display list
/// @param footer_rule the row of the line over the footer
/// @param width the box's width
void add_footer(DisplayList& list, int32_t footer_rule, int32_t width) {
    Item item;
    item.role = Role::footer_band;
    item.rect = {metrics.edge, footer_rule, inner_width_in(width), 1 + metrics.footer_height};
    item.look = FooterBandLook{width, footer_rule};
    list.items.push_back(std::move(item));
}

/// Returns the band under a question's footer rule, from the rule to the
/// bottom edge: the kit's band holds Compact's footer, and a question's
/// footer is taller, so the band's colour fills the whole of it.
///
/// @param footer_rule the row of the line over the footer
/// @param width the question's width
/// @param height the question's height
/// @return the band's rectangle
Rect question_footer_fill(int32_t footer_rule, int32_t width, int32_t height) noexcept {
    return {
        metrics.edge,
        footer_rule + 1,
        inner_width_in(width),
        std::max(height - metrics.edge - footer_rule - 1, int32_t{0})
    };
}

/// Appends a question's footer: the rule and band, and the band's colour
/// across the whole footer under the rule.
///
/// @param[in,out] list the display list
/// @param footer_rule the row of the line over the footer
/// @param width the question's width
/// @param height the question's height
void add_question_footer(DisplayList& list, int32_t footer_rule, int32_t width, int32_t height) {
    add_footer(list, footer_rule, width);
    Item fill;
    fill.role = Role::fill;
    fill.rect = question_footer_fill(footer_rule, width, height);
    fill.colour = colour::band;
    list.items.push_back(std::move(fill));
}

/// Appends a button's item, and the focus ring's when the keys mark it. The
/// control is added apart, in the order a press tests it.
///
/// @param[in,out] list the display list
/// @param rect the button
/// @param look its look
/// @param id its number
/// @param marked true when the keys mark it
void add_button_item(
    DisplayList& list, const Rect& rect, const ButtonLook& look, ControlId id, bool marked
) {
    Item item;
    item.role = Role::button;
    item.rect = rect;
    item.control = id;
    item.text = look.caption;
    item.state.hovered = look.hovered;
    item.state.pressed = look.held;
    item.state.focused = marked;
    item.look = look;
    list.items.push_back(std::move(item));
    if (marked)
        add_focus_ring(list, rect, true);
}

/// Appends the window's edge.
///
/// @param[in,out] list the display list
/// @param height the box's height
/// @param width the box's width
void add_edge(DisplayList& list, int32_t height, int32_t width) {
    Item item;
    item.role = Role::bevel;
    item.rect = {0, 0, width, height};
    item.colour = colour::edge_light;
    list.items.push_back(std::move(item));
}

/// Returns what pressing a notice's button asks.
///
/// @param control the button
/// @return NoticeAction::open_folder for the open button, closed for OK
NoticeAction press(ControlId control) noexcept {
    return control == notice_open ? NoticeAction::open_folder : NoticeAction::closed;
}

/// Returns an answer.
///
/// @param question the question
/// @param button the button pressed
/// @return the answer; nothing for a button the question lacks
QuestionAnswer answer(const Question& question, int32_t button) {
    if (button < 0 || static_cast<std::size_t>(button) >= question.buttons.size())
        return {};
    return {QuestionAction::answered, button};
}

/// Returns a redraw, or nothing.
///
/// @param redraw whether the look changed
/// @return the answer
QuestionAnswer look_changed(bool redraw) {
    return {redraw ? QuestionAction::redraw : QuestionAction::none, -1};
}

/// Narrows a row of buttons until it and its gaps fit a room: a point at a
/// time off the widest, so the widest come to one width. None is narrowed
/// below button_width.
///
/// @param[in,out] widths the buttons' widths, left to right
/// @param room the row's room, in points
/// @param gap the columns between two buttons
void narrow_row(std::vector<int32_t>& widths, int32_t room, int32_t gap) {
    if (widths.empty())
        return;
    int32_t total = static_cast<int32_t>(widths.size() - 1) * gap;
    for (const int32_t width : widths)
        total += width;
    while (total > room) {
        const auto widest = std::max_element(widths.begin(), widths.end());
        if (*widest <= metrics.button_width)
            return;
        --*widest;
        --total;
    }
}

namespace renderer = artless;

/// A check, 9 by 7: a step that finished, and an ok callout.
constexpr std::array<uint8_t, 9 * 7> kCheckBits{
    0, 0, 0, 0, 0, 0, 0, 1, 1, //
    0, 0, 0, 0, 0, 0, 1, 1, 0, //
    1, 0, 0, 0, 0, 1, 1, 0, 0, //
    1, 1, 0, 0, 1, 1, 0, 0, 0, //
    0, 1, 1, 1, 1, 0, 0, 0, 0, //
    0, 0, 1, 1, 0, 0, 0, 0, 0, //
    0, 0, 0, 0, 0, 0, 0, 0, 0, //
};
/// A cross, 7 by 7: a step that failed, and a danger callout.
constexpr std::array<uint8_t, 7 * 7> kCrossBits{
    1, 1, 0, 0, 0, 1, 1, //
    0, 1, 1, 0, 1, 1, 0, //
    0, 0, 1, 1, 1, 0, 0, //
    0, 0, 0, 1, 0, 0, 0, //
    0, 0, 1, 1, 1, 0, 0, //
    0, 1, 1, 0, 1, 1, 0, //
    1, 1, 0, 0, 0, 1, 1, //
};
/// A dot, 3 by 3: one line of a list, and an information callout.
constexpr std::array<uint8_t, 3 * 3> kDotBits{
    0,
    1,
    0, //
    1,
    1,
    1, //
    0,
    1,
    0, //
};
/// A warning, 9 by 8: a triangle round a stroke and a point.
constexpr std::array<uint8_t, 9 * 8> kWarningBits{
    0, 0, 0, 0, 1, 0, 0, 0, 0, //
    0, 0, 0, 1, 1, 1, 0, 0, 0, //
    0, 0, 0, 1, 0, 1, 0, 0, 0, //
    0, 0, 1, 1, 0, 1, 1, 0, 0, //
    0, 0, 1, 0, 0, 0, 1, 0, 0, //
    0, 1, 1, 0, 1, 0, 1, 1, 0, //
    0, 1, 0, 0, 0, 0, 0, 1, 0, //
    1, 1, 1, 1, 1, 1, 1, 1, 1, //
};
/// The check as a mark.
constexpr renderer::Mark kCheck{9, 7, kCheckBits};
/// The cross as a mark.
constexpr renderer::Mark kCross{7, 7, kCrossBits};
/// The dot as a mark.
constexpr renderer::Mark kDot{3, 3, kDotBits};
/// The warning as a mark.
constexpr renderer::Mark kWarning{9, 8, kWarningBits};

/// The room a mark takes before a line, in points: the widest mark and a gap.
constexpr int32_t kMarkRoom = 13;
/// The points between a box's or a callout's edge and what it holds.
constexpr int32_t kBoxPadding = 7;
/// The rows between a box's heading and its first line, and between its lines.
constexpr int32_t kBoxLineGap = 3;
/// The columns between two boxes side by side.
constexpr int32_t kBoxGap = 8;
/// The radius of a box's and a callout's corners, in points.
constexpr int32_t kBoxRadius = 6;

/// Returns a line mark's picture.
///
/// @param mark the mark
/// @return the picture; an empty one for none
renderer::Mark line_mark_bits(LineMark mark) noexcept {
    switch (mark) {
    case LineMark::done:
        return kCheck;
    case LineMark::failed:
        return kCross;
    case LineMark::bullet:
        return kDot;
    case LineMark::none:
        break;
    }
    return {};
}

/// Returns a line mark's colour.
///
/// @param mark the mark
/// @return the colour
Colour line_mark_colour(LineMark mark) noexcept {
    switch (mark) {
    case LineMark::done:
        return state_ink(StateTone::ok);
    case LineMark::failed:
        return state_ink(StateTone::danger);
    case LineMark::bullet:
    case LineMark::none:
        break;
    }
    return colour::hint;
}

/// Returns the glyph a line mark is listed by to automation.
///
/// @param mark the mark
/// @return the glyph
Glyph line_mark_glyph(LineMark mark) noexcept {
    switch (mark) {
    case LineMark::done:
        return Glyph::check;
    case LineMark::failed:
        return Glyph::cross;
    case LineMark::bullet:
        return Glyph::dash;
    case LineMark::none:
        break;
    }
    return Glyph::none;
}

/// Returns a callout's mark.
///
/// @param tone the callout's tone
/// @return the picture
renderer::Mark tone_bits(CalloutTone tone) noexcept {
    switch (tone) {
    case CalloutTone::ok:
        return kCheck;
    case CalloutTone::caution:
        return kWarning;
    case CalloutTone::danger:
        return kCross;
    case CalloutTone::information:
        break;
    }
    return kDot;
}

/// Returns a callout's mark's colour, its tone's own.
///
/// @param tone the callout's tone
/// @return the colour
Colour tone_colour(CalloutTone tone) noexcept {
    switch (tone) {
    case CalloutTone::ok:
        return state_ink(StateTone::ok);
    case CalloutTone::caution:
        return state_ink(StateTone::caution);
    case CalloutTone::danger:
        return state_ink(StateTone::danger);
    case CalloutTone::information:
        break;
    }
    return state_ink(StateTone::information);
}

/// Returns a callout's ground, its tone's tint.
///
/// @param tone the callout's tone
/// @return the colour
Colour tone_tint(CalloutTone tone) noexcept {
    switch (tone) {
    case CalloutTone::ok:
        return state_tint(StateTone::ok);
    case CalloutTone::caution:
        return state_tint(StateTone::caution);
    case CalloutTone::danger:
        return state_tint(StateTone::danger);
    case CalloutTone::information:
        break;
    }
    return state_tint(StateTone::information);
}

/// Returns the glyph a callout's mark is listed by to automation.
///
/// @param tone the callout's tone
/// @return the glyph
Glyph tone_glyph(CalloutTone tone) noexcept {
    switch (tone) {
    case CalloutTone::ok:
        return Glyph::check;
    case CalloutTone::caution:
        return Glyph::warning;
    case CalloutTone::danger:
        return Glyph::cross;
    case CalloutTone::information:
        break;
    }
    return Glyph::info;
}

/// Returns the place a mark's picture is drawn in, centred on the first line
/// of the text it starts.
///
/// @param bits the picture
/// @param left the mark's room's left column
/// @param line_top the first line's top row
/// @return the picture's rectangle; empty for no picture
Rect mark_place(const renderer::Mark& bits, int32_t left, int32_t line_top) noexcept {
    if (bits.width <= 0 || bits.height <= 0)
        return {};
    const int32_t x = left + (kMarkRoom - 4 - bits.width) / 2;
    const int32_t y = line_top + (metrics.small_line - bits.height) / 2;
    return {x, y, bits.width, bits.height};
}

/// Places a question's parts from a row, top to bottom, paragraph_gap rows
/// apart.
///
/// @param parts the parts
/// @param first_row the row the first part starts on
/// @param width the question's width
/// @param small a text's width in the small font
/// @param size_class the question's class, whose controls' height a code takes
/// @param[out] bottom the row under the last part
/// @return each part, placed
std::vector<PlacedPart> place_parts(
    const std::vector<QuestionPart>& parts,
    int32_t first_row,
    int32_t width,
    const Measure& small,
    SizeClass size_class,
    int32_t& bottom
) {
    const int32_t line_width = line_width_in(width);
    WrapRules rules;
    rules.newlines = true;
    std::vector<PlacedPart> placed;
    int32_t row = first_row;
    for (const QuestionPart& part : parts) {
        if (!placed.empty())
            row += metrics.paragraph_gap;
        PlacedPart out;
        out.kind = part.kind;
        out.tone = part.tone;
        switch (part.kind) {
        case PartKind::text: {
            const int32_t top = row;
            for (const std::string& line : wrap(part.text, line_width, small, rules)) {
                PlacedPartLine placed_line;
                placed_line.text = line;
                placed_line.rect = {text_left, row, line_width, metrics.small_line};
                placed_line.colour = colour::text_secondary;
                out.lines.push_back(std::move(placed_line));
                row += metrics.small_line;
            }
            out.rect = {text_left, top, line_width, row - top};
            break;
        }
        case PartKind::callout: {
            const int32_t top = row;
            const int32_t text_x = text_left + kBoxPadding + kMarkRoom;
            const int32_t room = std::max(line_width - 2 * kBoxPadding - kMarkRoom, int32_t{1});
            int32_t line_row = top + kBoxPadding;
            for (const std::string& line : wrap(part.text, room, small, rules)) {
                PlacedPartLine placed_line;
                placed_line.text = line;
                placed_line.rect = {text_x, line_row, room, metrics.small_line};
                placed_line.colour = colour::text;
                out.lines.push_back(std::move(placed_line));
                line_row += metrics.small_line;
            }
            const int32_t inner = std::max(line_row - (top + kBoxPadding), metrics.small_line);
            out.rect = {text_left, top, line_width, inner + 2 * kBoxPadding};
            out.mark = mark_place(tone_bits(part.tone), text_left + kBoxPadding, top + kBoxPadding);
            row = top + out.rect.height;
            break;
        }
        case PartKind::boxes: {
            const int32_t top = row;
            const std::size_t count = std::min(part.boxes.size(), std::size_t{2});
            if (count == 0)
                break;
            const int32_t box_width_each = count == 2 ? (line_width - kBoxGap) / 2 : line_width;
            int32_t tallest = 0;
            std::vector<std::size_t> first_line(count);
            for (std::size_t index = 0; index < count; ++index) {
                const QuestionBox& box = part.boxes[index];
                const int32_t left =
                    text_left + static_cast<int32_t>(index) * (box_width_each + kBoxGap);
                const int32_t inner_left = left + kBoxPadding;
                const int32_t inner_width = std::max(box_width_each - 2 * kBoxPadding, int32_t{1});
                int32_t line_row = top + kBoxPadding;
                if (!box.heading.empty()) {
                    out.headings.emplace_back(
                        box.heading, Rect{inner_left, line_row, inner_width, metrics.small_line}
                    );
                    line_row += metrics.small_line + kBoxLineGap;
                } else {
                    out.headings.emplace_back(std::string{}, Rect{});
                }
                bool marked = false;
                for (const BoxLine& line : box.lines)
                    if (line.mark != LineMark::none)
                        marked = true;
                const int32_t text_x = inner_left + (marked ? kMarkRoom : 0);
                const int32_t room = std::max(inner_width - (marked ? kMarkRoom : 0), int32_t{1});
                first_line[index] = out.lines.size();
                bool first = true;
                for (const BoxLine& line : box.lines) {
                    if (!first)
                        line_row += kBoxLineGap;
                    first = false;
                    bool lead = true;
                    for (const std::string& wrapped : wrap(line.text, room, small, rules)) {
                        PlacedPartLine placed_line;
                        placed_line.text = wrapped;
                        placed_line.rect = {text_x, line_row, room, metrics.small_line};
                        placed_line.colour = colour::text;
                        if (lead) {
                            placed_line.mark = line.mark;
                            placed_line.mark_rect =
                                mark_place(line_mark_bits(line.mark), inner_left, line_row);
                        }
                        lead = false;
                        out.lines.push_back(std::move(placed_line));
                        line_row += metrics.small_line;
                    }
                }
                tallest = std::max(tallest, line_row + kBoxPadding - top);
                out.boxes.push_back({left, top, box_width_each, 0});
            }
            for (Rect& box : out.boxes)
                box.height = tallest;
            out.rect = {text_left, top, line_width, tallest};
            row = top + tallest;
            break;
        }
        case PartKind::code: {
            const Metrics& sized = metrics_of(size_class);
            out.rect = {text_left, row, line_width, sized.control_height + sized.space};
            PlacedPartLine placed_line;
            placed_line.text = part.text;
            placed_line.rect = out.rect;
            placed_line.colour = colour::accent;
            out.lines.push_back(std::move(placed_line));
            row += out.rect.height;
            break;
        }
        }
        placed.push_back(std::move(out));
    }
    bottom = row;
    return placed;
}

/// Draws a question's placed part.
///
/// @param canvas where it is drawn
/// @param part the part
void draw_part(const Canvas& canvas, const PlacedPart& part) {
    if (part.kind == PartKind::code) {
        outline_corner_rect(canvas, part.rect, kBoxRadius, colour::accent);
        for (const PlacedPartLine& line : part.lines)
            box_text(
                canvas,
                TextLevel::title,
                line.text,
                line.rect,
                Align::centre,
                line.colour,
                question_code_tracking
            );
        return;
    }
    if (part.kind == PartKind::callout) {
        fill_corner_rect(canvas, part.rect, kBoxRadius, tone_tint(part.tone));
        if (part.mark.width > 0)
            draw_mark(
                canvas, tone_bits(part.tone), {part.mark.x, part.mark.y}, tone_colour(part.tone)
            );
    }
    for (std::size_t index = 0; index < part.boxes.size(); ++index) {
        const Rect& box = part.boxes[index];
        fill_corner_rect(canvas, box, kBoxRadius, colour::list);
        outline_corner_rect(canvas, box, kBoxRadius, colour::rule);
        if (index < part.headings.size() && !part.headings[index].first.empty())
            draw_heading(canvas, part.headings[index].second, part.headings[index].first);
    }
    for (const PlacedPartLine& line : part.lines) {
        if (line.mark_rect.width > 0)
            draw_mark(
                canvas,
                line_mark_bits(line.mark),
                {line.mark_rect.x, line.mark_rect.y},
                line_mark_colour(line.mark)
            );
        box_text(canvas, FontRole::small, line.text, line.rect, Align::left, line.colour);
    }
}

/// Appends a question's placed part: a callout's tint and mark, a box's face
/// and heading, each line's mark and its text.
///
/// @param[in,out] list the display list
/// @param part the part
void add_part(DisplayList& list, const PlacedPart& part) {
    const auto add_icon = [&list](const Rect& rect, Glyph glyph, Colour ink) {
        Item icon;
        icon.role = Role::icon;
        icon.rect = rect;
        icon.glyph = glyph;
        icon.colour = ink;
        list.items.push_back(std::move(icon));
    };
    if (part.kind == PartKind::code) {
        Item frame;
        frame.role = Role::outline;
        frame.rect = part.rect;
        frame.colour = colour::accent;
        list.items.push_back(std::move(frame));
    }
    if (part.kind == PartKind::callout) {
        Item ground;
        ground.role = Role::fill;
        ground.rect = part.rect;
        ground.colour = tone_tint(part.tone);
        list.items.push_back(std::move(ground));
        if (part.mark.width > 0)
            add_icon(part.mark, tone_glyph(part.tone), tone_colour(part.tone));
    }
    for (std::size_t index = 0; index < part.boxes.size(); ++index) {
        Item face;
        face.role = Role::fill;
        face.rect = part.boxes[index];
        face.colour = colour::list;
        list.items.push_back(std::move(face));
        Item edge;
        edge.role = Role::outline;
        edge.rect = part.boxes[index];
        edge.colour = colour::rule;
        list.items.push_back(std::move(edge));
        if (index < part.headings.size() && !part.headings[index].first.empty()) {
            Item heading;
            heading.role = Role::heading;
            heading.rect = part.headings[index].second;
            heading.text = part.headings[index].first;
            heading.look = HeadingLook{part.headings[index].first};
            list.items.push_back(std::move(heading));
        }
    }
    for (const PlacedPartLine& line : part.lines) {
        if (line.mark_rect.width > 0)
            add_icon(line.mark_rect, line_mark_glyph(line.mark), line_mark_colour(line.mark));
        Item text;
        text.role = Role::text;
        text.rect = line.rect;
        text.text = line.text;
        text.font = part.kind == PartKind::code ? FontRole::regular : FontRole::small;
        text.align = part.kind == PartKind::code ? Align::centre : Align::left;
        text.colour = line.colour;
        if (part.kind == PartKind::code) {
            text.tracking = question_code_tracking;
            text.control = question_code;
        }
        list.items.push_back(std::move(text));
    }
}

/// Returns the lines of a question's parts as automation reads them: a box's
/// heading first, then its lines, one a line.
///
/// @param parts the parts
/// @return the lines, each after a line break
std::string parts_text(const std::vector<QuestionPart>& parts) {
    std::string text;
    for (const QuestionPart& part : parts) {
        if (part.kind != PartKind::boxes) {
            if (!part.text.empty())
                text += "\n" + part.text;
            continue;
        }
        for (std::size_t index = 0; index < part.boxes.size() && index < 2; ++index) {
            const QuestionBox& box = part.boxes[index];
            if (!box.heading.empty())
                text += "\n" + box.heading;
            for (const BoxLine& line : box.lines)
                text += "\n" + line.text;
        }
    }
    return text;
}

/// The wider of the estimate and a measure. An empty measure, or one that
/// draws narrower than the estimate, leaves the estimate, so a box never
/// shrinks below the place the estimate gives it.
///
/// @param text the text
/// @param measure its width in a font; empty to estimate
/// @return the width, in points
int32_t wider_width(std::string_view text, const Measure& measure) {
    if (text.empty())
        return 0;
    const int32_t estimated = estimated_width(text);
    const int32_t drawn = measure ? measure(text) : 0;
    return std::max(estimated, drawn);
}

/// The widest line of a text, each stretch between line breaks measured whole.
///
/// @param text the text
/// @param measure a line's width in a font
/// @return the width, in points
int32_t widest_line(std::string_view text, const Measure& measure) {
    int32_t widest = 0;
    std::size_t start = 0;
    for (std::size_t at = 0; at <= text.size(); ++at) {
        if (at == text.size() || text[at] == '\n') {
            widest = std::max(widest, wider_width(text.substr(start, at - start), measure));
            start = at + 1;
        }
    }
    return widest;
}

/// The rows from one row of a question's buttons to the next: a control and a
/// space.
///
/// @param size_class the question's class
/// @return the rows, in points
int32_t question_button_step(SizeClass size_class) noexcept {
    const Metrics& sized = metrics_of(size_class);
    return sized.control_height + sized.space;
}

/// The footer under a question: the control height and a space above and
/// below at Compact, and the window footer at Regular and Large. A second row
/// of buttons, and a third, add a step each.
///
/// @param size_class the question's class
/// @param button_rows how many rows its buttons take
/// @return the footer's height, in points
int32_t question_footer_height(SizeClass size_class, int32_t button_rows) noexcept {
    const Metrics& sized = metrics_of(size_class);
    const int32_t more = std::max(button_rows - 1, int32_t{0}) * question_button_step(size_class);
    if (size_class == SizeClass::compact)
        return sized.control_height + 2 * sized.space + more;
    return sized.window_footer_height + more;
}

/// A question's height from the row under its text: the text, the gap under
/// it and the footer, at most the class's greatest height. There is no least
/// height; a short question is only as tall as its words.
///
/// @param text_bottom the row under the text
/// @param size_class the question's class
/// @param button_rows how many rows its buttons take
/// @return the height
int32_t
question_height_for(int32_t text_bottom, SizeClass size_class, int32_t button_rows) noexcept {
    const int32_t grown = text_bottom + metrics.text_bottom_gap + 1 +
                          question_footer_height(size_class, button_rows) + metrics.edge;
    return std::min(std::max(grown, int32_t{1}), metrics_of(size_class).greatest_notice_height);
}

/// The row of the line over a question's footer.
///
/// @param height the question's height
/// @param size_class the question's class
/// @param button_rows how many rows its buttons take
/// @return the row
int32_t question_footer_rule(int32_t height, SizeClass size_class, int32_t button_rows) noexcept {
    return height - metrics.edge - question_footer_height(size_class, button_rows) - 1;
}

/// The top of a question's lowest row of buttons, as far over the window's
/// edge as one row centred in a footer of its own.
///
/// @param height the question's height
/// @param size_class the question's class
/// @return the row
int32_t question_button_top(int32_t height, SizeClass size_class) noexcept {
    const int32_t footer = question_footer_height(size_class, 1);
    const int32_t button = metrics_of(size_class).control_height;
    return question_footer_rule(height, size_class, 1) + 1 + (footer - button) / 2;
}

/// A question's button's width, as Settings sizes its buttons: its caption
/// in the regular font with two of the class's spaces either side, at least
/// twice the class's control height.
///
/// @param caption the caption
/// @param measure a caption's width in the regular font
/// @param size_class the question's class
/// @return the width, in points
int32_t
question_button_width(std::string_view caption, const Measure& measure, SizeClass size_class) {
    const Metrics& sized = metrics_of(size_class);
    return std::max(wider_width(caption, measure) + 4 * sized.space, 2 * sized.control_height);
}

/// The columns between two of a question's buttons, as Settings keeps them
/// between Cancel and OK: two of the class's spaces.
///
/// @param size_class the question's class
/// @return the columns, in points
int32_t question_button_gap(SizeClass size_class) noexcept {
    return 2 * metrics_of(size_class).space;
}

/// How wide a question is: the wider of its words on one line and its buttons
/// in a row, with the class's window padding either side, and with a second
/// word at least as wide as its header's words, at least half the class's
/// notice width and at most that width.
///
/// @param question the question
/// @param regular a path's, the lead's and a caption's width in the regular font
/// @param small other text in the small font
/// @return the width, in points
int32_t question_box_width(const Question& question, const Measure& regular, const Measure& small) {
    int32_t text = widest_line(question.lead, regular);
    for (const Paragraph& paragraph : question.paragraphs)
        text = std::max(text, widest_line(paragraph.text, paragraph.path ? regular : small));
    text = std::max(text, widest_line(question.failure, small));
    for (const QuestionItem& item : question.items) {
        const std::string line = item.text + item.aside;
        text = std::max(text, widest_line(line, small));
    }
    for (const QuestionPart& part : question.parts) {
        text = std::max(text, widest_line(part.text, small));
        for (const QuestionBox& box : part.boxes) {
            text = std::max(text, widest_line(box.heading, small));
            for (const BoxLine& line : box.lines)
                text = std::max(text, widest_line(line.text, small));
        }
    }
    const std::size_t count = std::min(question.buttons.size(), most_question_buttons);
    int32_t buttons = 0;
    for (std::size_t index = 0; index < count; ++index)
        buttons +=
            question_button_width(question.buttons[index].caption, regular, question.size_class);
    if (count > 1)
        buttons += question_button_gap(question.size_class) * static_cast<int32_t>(count - 1);
    const Metrics& sized = metrics_of(question.size_class);
    int32_t wanted = std::max(text, buttons) + sized.window_padding * 2;
    if (!question.second.empty()) {
        // The mark, the title, the second word and the gaps between them, as
        // the header places them, and the padding at its right.
        const Measure tracked = [&regular](std::string_view word) {
            const auto tracks = static_cast<int32_t>(character_count(word)) - 1;
            return wider_width(word, regular) +
                   metrics.heading_tracking * std::max(tracks, int32_t{0});
        };
        const int32_t header = notice_mark.x + notice_mark.width + metrics.header_gap +
                               tracked(question.title) + metrics.header_gap +
                               tracked(question.second) + metrics.padding;
        wanted = std::max(wanted, header);
    }
    return std::clamp(wanted, sized.notice_width / 2, sized.notice_width);
}

/// Which row each of a question's buttons stands in, and its width.
struct ButtonRows {
    std::vector<int32_t> widths{}; ///< the buttons' widths, left to right
    std::vector<int32_t> rows{};   ///< each button's row, from 0 at the bottom
    int32_t count{1};              ///< how many rows there are
};

/// Shares a question's buttons out over rows. They stand in one, narrowed
/// where the room is short, while every caption keeps a space either side of
/// its words. Where one would not, the row is filled from its last button,
/// and those that are left over stand in a row above it.
///
/// @param question the question
/// @param width the question's width
/// @param caption a caption's width in the regular font
/// @return the rows
ButtonRows question_button_rows(const Question& question, int32_t width, const Measure& caption) {
    const Metrics& sized = metrics_of(question.size_class);
    const int32_t gap = question_button_gap(question.size_class);
    const std::size_t count = std::min(question.buttons.size(), most_question_buttons);
    ButtonRows placed;
    placed.rows.assign(count, 0);
    for (std::size_t index = 0; index < count; ++index)
        placed.widths.push_back(
            question_button_width(question.buttons[index].caption, caption, question.size_class)
        );
    const std::vector<int32_t> whole = placed.widths;
    const int32_t line = width - 2 * metrics.padding;
    // A first button marked quiet stands alone at the footer's left, and the
    // others share what is left.
    const std::size_t first_right = count > 1 && question.buttons.front().quiet ? 1 : 0;
    const int32_t room = first_right == 1 ? line - whole.front() - gap : line;
    std::vector<int32_t> right(
        whole.begin() + static_cast<std::ptrdiff_t>(first_right), whole.end()
    );
    narrow_row(right, room, gap);
    std::copy(
        right.begin(), right.end(), placed.widths.begin() + static_cast<std::ptrdiff_t>(first_right)
    );
    bool words_fit = true;
    for (std::size_t index = first_right; index < count; ++index)
        words_fit = words_fit && placed.widths[index] >= whole[index] - 2 * sized.space;
    if (words_fit)
        return placed;
    placed.widths = whole;
    int32_t used = 0;
    for (std::size_t index = count; index-- > 0;) {
        placed.widths[index] = std::min(placed.widths[index], line);
        if (used > 0 && used + gap + placed.widths[index] > line) {
            ++placed.count;
            used = 0;
        }
        used += (used > 0 ? gap : 0) + placed.widths[index];
        placed.rows[index] = placed.count - 1;
    }
    return placed;
}

/// A question's buttons, right-aligned in a box of a width and a height, as
/// Settings places its buttons (question_button_width, question_button_gap),
/// a quiet first one at the left.
///
/// @param question the question
/// @param height the question's height
/// @param width the question's width
/// @param placed the buttons' rows and widths
/// @return the buttons' rectangles, left to right
std::vector<Rect> place_question_buttons(
    const Question& question, int32_t height, int32_t width, const ButtonRows& placed
) {
    const int32_t bottom_top = question_button_top(height, question.size_class);
    const int32_t button_height = metrics_of(question.size_class).control_height;
    const int32_t gap = question_button_gap(question.size_class);
    const std::size_t count = placed.widths.size();
    std::vector<Rect> rects(count);
    int32_t right = width - metrics.padding;
    for (std::size_t index = count; index-- > 0;) {
        if (index + 1 < count && placed.rows[index] != placed.rows[index + 1])
            right = width - metrics.padding;
        const int32_t top =
            bottom_top - placed.rows[index] * question_button_step(question.size_class);
        rects[index] = {right - placed.widths[index], top, placed.widths[index], button_height};
        right -= placed.widths[index] + gap;
    }
    if (count > 1 && question.buttons.front().quiet)
        rects.front().x = metrics.padding;
    return rects;
}

} // namespace

void draw_state_mark(const Canvas& canvas, StateTone tone, Point at, Colour ink) {
    CalloutTone callout = CalloutTone::information;
    switch (tone) {
    case StateTone::ok:
        callout = CalloutTone::ok;
        break;
    case StateTone::caution:
        callout = CalloutTone::caution;
        break;
    case StateTone::danger:
        callout = CalloutTone::danger;
        break;
    case StateTone::information:
        break;
    }
    draw_mark(canvas, tone_bits(callout), at, ink);
}

PlacedNotice place_notice(const Notice& notice, const Measure& regular, const Measure& small) {
    const int32_t width = box_width(notice.size_class);
    PlacedNotice placed{};
    placed.title = title_rect(width);
    PlacedText text = place_text(notice.paragraphs, notice.failure, regular, small, width);
    placed.height = height_for(text.bottom, notice.size_class);
    placed.footer_rule = footer_rule_of(placed.height);
    // A line the height cuts is left out.
    placed.lines = lines_that_fit(std::move(text.lines), placed.footer_rule);
    const NoticeButtons buttons = notice_buttons(placed.height, width);
    placed.ok_button = buttons.ok;
    if (notice_opens(notice))
        placed.open_button = buttons.open;
    return placed;
}

PlacedNotice place_notice(const Notice& notice, const Fonts* fonts) {
    return place_notice(
        notice, measure_in(fonts, FontRole::regular), measure_in(fonts, FontRole::small)
    );
}

std::vector<Rect>
question_button_rects(const Question& question, int32_t height, const Measure& caption) {
    const int32_t width = question_box_width(question, caption, caption);
    return place_question_buttons(
        question, height, width, question_button_rows(question, width, caption)
    );
}

std::vector<Rect>
question_button_rects(const Question& question, int32_t height, const Fonts* fonts) {
    const Measure regular = measure_in(fonts, FontRole::regular);
    const Measure small = measure_in(fonts, FontRole::small);
    const int32_t width = question_box_width(question, regular, small);
    return place_question_buttons(
        question, height, width, question_button_rows(question, width, regular)
    );
}

/// Places one question item on the row it starts at.
///
/// @param item the item
/// @param row the badge's top
/// @param room the name's room, in points
/// @param small a text's width in the small font
/// @return the placed item
PlacedQuestionItem
place_question_item(const QuestionItem& item, int32_t row, int32_t room, const Measure& small) {
    constexpr int32_t kItemLine = 20;
    PlacedQuestionItem placed;
    placed.badge = {text_left, row, kItemLine, kItemLine};
    placed.look = item.badge;
    placed.text = {
        text_left + kItemLine + metrics.list_row_gap,
        row + (kItemLine - metrics.small_line) / 2,
        room,
        metrics.small_line,
    };
    const std::string combined = item.text + item.aside;
    placed.shown = fit(combined, room, small);
    placed.text_bytes = placed.shown.size();
    if (placed.shown.size() >= item.text.size() &&
        placed.shown.compare(0, item.text.size(), item.text) == 0)
        placed.text_bytes = item.text.size();
    return placed;
}

PlacedQuestion
place_question(const Question& question, const Measure& regular, const Measure& small) {
    const int32_t width = question_box_width(question, regular, small);
    PlacedQuestion placed{};
    placed.width = width;
    placed.title = title_rect(width, question_header_height(question.size_class));
    const ButtonRows buttons = question_button_rows(question, width, regular);
    const int32_t top = question_text_top(question.size_class);
    if (question.items.empty() && question.parts.empty()) {
        PlacedText text = place_text(
            question.paragraphs, question.failure, regular, small, width, top, question.lead
        );
        int32_t bottom = text.bottom;
        if (question.progress >= 0) {
            bottom += metrics.paragraph_gap;
            placed.bar = {text_left, bottom, line_width_in(width), metrics.progress_bar_height};
            bottom += metrics.progress_bar_height;
        }
        placed.height = question_height_for(bottom, question.size_class, buttons.count);
        placed.footer_rule =
            question_footer_rule(placed.height, question.size_class, buttons.count);
        const std::size_t all_lines = text.lines.size();
        placed.lines = lines_that_fit(std::move(text.lines), placed.footer_rule);
        const bool bar_cut = question.progress >= 0 && !fits_over(placed.bar, placed.footer_rule);
        placed.cut = placed.lines.size() != all_lines || bar_cut;
        // A bar the height cuts is left out.
        if (bar_cut)
            placed.bar = {};
        placed.buttons = place_question_buttons(question, placed.height, width, buttons);
        return placed;
    }

    PlacedText text = place_text(
        question.paragraphs, std::string_view{}, regular, small, width, top, question.lead
    );
    int32_t row = text.bottom;
    const int32_t line_width = line_width_in(width);
    constexpr int32_t kItemLine = 20;
    const int32_t room = std::max(line_width - kItemLine - metrics.list_row_gap, int32_t{0});
    const bool paragraphs = !text.lines.empty();
    if (paragraphs && !question.items.empty())
        row += metrics.paragraph_gap;
    // The design's prompts leave 4 points between item lines, so two badges never touch.
    constexpr int32_t kItemGap = 4;
    for (const QuestionItem& item : question.items) {
        if (!placed.items.empty())
            row += kItemGap;
        placed.items.push_back(place_question_item(item, row, room, small));
        row += kItemLine;
    }
    if (!question.parts.empty()) {
        if (paragraphs || !question.items.empty())
            row += metrics.paragraph_gap;
        placed.parts = place_parts(question.parts, row, width, small, question.size_class, row);
    }
    if (!question.failure.empty()) {
        if (paragraphs || !question.items.empty() || !question.parts.empty())
            row += metrics.paragraph_gap;
        for (const std::string& line : wrap(question.failure, line_width, small)) {
            text.lines.push_back(
                PlacedLine{line, false, true, {text_left, row, line_width, metrics.small_line}}
            );
            row += metrics.small_line;
        }
    }
    int32_t bottom = row;
    if (question.progress >= 0) {
        bottom += metrics.paragraph_gap;
        placed.bar = {text_left, bottom, line_width, metrics.progress_bar_height};
        bottom += metrics.progress_bar_height;
    }
    placed.height = question_height_for(bottom, question.size_class, buttons.count);
    placed.footer_rule = question_footer_rule(placed.height, question.size_class, buttons.count);
    const std::size_t all_lines = text.lines.size();
    const std::size_t all_items = placed.items.size();
    placed.lines = lines_that_fit(std::move(text.lines), placed.footer_rule);
    std::vector<PlacedQuestionItem> fitting;
    fitting.reserve(placed.items.size());
    for (PlacedQuestionItem& item : placed.items)
        if (fits_over(item.badge, placed.footer_rule))
            fitting.push_back(std::move(item));
    placed.items = std::move(fitting);
    // A part the height cuts any of is left out whole.
    const std::size_t all_parts = placed.parts.size();
    std::vector<PlacedPart> whole_parts;
    whole_parts.reserve(placed.parts.size());
    for (PlacedPart& part : placed.parts)
        if (fits_over(part.rect, placed.footer_rule))
            whole_parts.push_back(std::move(part));
    placed.parts = std::move(whole_parts);
    const bool bar_cut = question.progress >= 0 && !fits_over(placed.bar, placed.footer_rule);
    placed.cut = placed.lines.size() != all_lines || placed.items.size() != all_items ||
                 placed.parts.size() != all_parts || bar_cut;
    if (bar_cut)
        placed.bar = {};
    placed.buttons = place_question_buttons(question, placed.height, width, buttons);
    return placed;
}

PlacedQuestion place_question(const Question& question, const Fonts* fonts) {
    return place_question(
        question, measure_in(fonts, FontRole::regular), measure_in(fonts, FontRole::small)
    );
}

int32_t question_content_top(SizeClass size_class) noexcept {
    return question_text_top(size_class);
}

PlacedQuestion
place_question_window(const Question& question, int32_t content_bottom, const Fonts* fonts) {
    PlacedQuestion placed{};
    placed.width = box_width(question.size_class);
    placed.title = title_rect(placed.width, question_header_height(question.size_class));
    const ButtonRows buttons =
        question_button_rows(question, placed.width, measure_in(fonts, FontRole::regular));
    placed.height = question_height_for(content_bottom, question.size_class, buttons.count);
    placed.footer_rule = question_footer_rule(placed.height, question.size_class, buttons.count);
    placed.buttons = place_question_buttons(question, placed.height, placed.width, buttons);
    return placed;
}

void add_question_window(
    DisplayList& list, const Question& question, const PlacedQuestion& placed, const Fonts* fonts
) {
    const QuestionHeader header = question_header_words(question, placed.width, fonts);
    add_face_and_header(
        list,
        placed.height,
        placed.width,
        question_header(header, placed.width, fonts),
        header.header_height
    );
    add_question_footer(list, placed.footer_rule, placed.width, placed.height);
}

std::string_view notice_word_of(const Notice& notice) noexcept {
    return sound_id(notice.word) ? std::string_view(notice.word) : notice_word;
}

std::string_view question_word_of(const Question& question) noexcept {
    return sound_id(question.word) ? std::string_view(question.word) : question_word;
}

DisplayList notice_list(const Notice& notice, const Fonts* fonts, const LookUp& look_up) {
    const PlacedNotice placed = place_notice(notice, fonts);
    const int32_t width = box_width(notice.size_class);
    const std::string ok = shown(look_up, notice.ok_caption);
    const std::string open = shown(look_up, notice.open_caption);
    const std::string_view word = notice_word_of(notice);
    DisplayList list = notice_controls(notice, placed.height, ok, open);
    std::vector<std::string> paragraphs;
    for (const Paragraph& paragraph : notice.paragraphs)
        paragraphs.push_back(shown(look_up, paragraph.text));
    add_body(
        list,
        word,
        placed.title,
        placed.lines,
        body_text(
            shown(look_up, notice.title),
            paragraphs,
            notice.failure.empty() ? std::string() : shown(look_up, notice.failure)
        )
    );
    add_face_and_header(list, placed.height, width, header_of(shown(look_up, notice.title), width));
    for (const PlacedLine& line : placed.lines)
        add_text_line(list, line, shown(look_up, line.text));
    add_footer(list, placed.footer_rule, width);
    if (notice_opens(notice)) {
        add_button_item(
            list,
            placed.open_button,
            button_look(open, false, notice_open, notice.hovered, notice.pressed),
            notice_open,
            notice.focus_shown && !notice.pointer_hid_ring && notice.marked == notice_open
        );
    }
    add_button_item(
        list,
        placed.ok_button,
        button_look(ok, true, notice_ok, notice.hovered, notice.pressed),
        notice_ok,
        notice.focus_shown && !notice.pointer_hid_ring && notice.marked == notice_ok
    );
    add_edge(list, placed.height, width);
    return list;
}

/// Appends one placed question item: its badge, then the name and the aside.
///
/// @param[in,out] list the display list
/// @param item the item
/// @param fonts the fonts the name's width is measured in; null draws the aside at the name's start
void add_question_item(DisplayList& list, const PlacedQuestionItem& item, const Fonts* fonts) {
    add_badge(list, item.badge, item.look);
    const std::string_view shown = item.shown;
    const std::size_t name_bytes = std::min(item.text_bytes, shown.size());
    const std::string_view name = shown.substr(0, name_bytes);
    const std::string_view aside = shown.substr(name_bytes);
    const int32_t measured =
        fonts == nullptr || name.empty() ? 0 : text_width(*fonts, FontRole::small, name);
    const int32_t name_width = std::min(measured, std::max(item.text.width, int32_t{0}));
    if (!name.empty() && name_width > 0) {
        Item text;
        text.role = Role::text;
        text.rect = {item.text.x, item.text.y, name_width, item.text.height};
        text.text = std::string(name);
        text.font = FontRole::small;
        text.align = Align::left;
        text.colour = colour::text;
        list.items.push_back(std::move(text));
    }
    const int32_t aside_width = std::max(item.text.width - name_width, int32_t{0});
    if (!aside.empty() && aside_width > 0) {
        Item text;
        text.role = Role::text;
        text.rect = {item.text.x + name_width, item.text.y, aside_width, item.text.height};
        text.text = std::string(aside);
        text.font = FontRole::small;
        text.align = Align::left;
        text.colour = colour::hint;
        list.items.push_back(std::move(text));
    }
}

/// Returns a question's body text. With no items it is the title, the
/// paragraphs and the failure. With items, each item's name and aside is a
/// line after the paragraphs and before the failure.
///
/// @param question the question
/// @param title the title the header shows, already cut when it does not fit
/// @param paragraphs the paragraphs, as shown
/// @return the lines, joined by line breaks
std::string
question_body(const Question& question, std::string title, std::vector<std::string> paragraphs) {
    if (!question.lead.empty())
        paragraphs.insert(paragraphs.begin(), question.lead);
    if (question.items.empty() && question.parts.empty())
        return body_text(std::move(title), paragraphs, question.failure);
    std::string text = body_text(std::move(title), paragraphs, {});
    for (const QuestionItem& item : question.items) {
        text += '\n';
        text += item.text;
        text += item.aside;
    }
    text += parts_text(question.parts);
    if (!question.failure.empty()) {
        text += '\n';
        text += question.failure;
    }
    return text;
}

DisplayList question_list(const Question& question, const Fonts* fonts) {
    const PlacedQuestion placed = place_question(question, fonts);
    const int32_t width = placed.width;
    const QuestionHeader header = question_header_words(question, width, fonts);
    const std::string title =
        header.second.empty() ? header.title : header.title + " " + header.second;
    // The controls are the buttons place_question drew, so a press lands on
    // the rectangle the list paints.
    DisplayList list = question_controls(question, placed.height, fonts);
    for (std::size_t index = 0; index < placed.buttons.size() && index < list.controls.size();
         ++index)
        list.controls[index].rect = placed.buttons[index];
    std::vector<std::string> paragraphs;
    for (const Paragraph& paragraph : question.paragraphs)
        paragraphs.push_back(paragraph.text);
    std::vector<Rect> item_rects;
    for (const PlacedQuestionItem& item : placed.items) {
        item_rects.push_back(item.badge);
        item_rects.push_back(item.text);
    }
    for (const PlacedPart& part : placed.parts)
        item_rects.push_back(part.rect);
    add_body(
        list,
        question_word_of(question),
        placed.title,
        placed.lines,
        question_body(question, title, paragraphs),
        item_rects
    );
    for (const PlacedPart& part : placed.parts) {
        if (part.kind != PartKind::code || part.lines.empty())
            continue;
        Control code;
        code.id = question_code;
        code.rect = part.rect;
        code.enabled = false;
        code.name = named(question_word_of(question), "code");
        code.kind = ControlKind::area;
        code.focusable = false;
        code.text = part.lines.front().text;
        list.controls.push_back(std::move(code));
    }
    add_face_and_header(
        list, placed.height, width, question_header(header, width, fonts), header.header_height
    );
    if (question.items.empty() && question.parts.empty()) {
        for (const PlacedLine& line : placed.lines)
            add_text_line(list, line, line.text);
    } else {
        for (const PlacedLine& line : placed.lines)
            if (!line.failure)
                add_text_line(list, line, line.text);
        for (const PlacedQuestionItem& item : placed.items)
            add_question_item(list, item, fonts);
        for (const PlacedPart& part : placed.parts)
            add_part(list, part);
        for (const PlacedLine& line : placed.lines)
            if (line.failure)
                add_text_line(list, line, line.text);
    }
    add_question_footer(list, placed.footer_rule, width, placed.height);
    if (placed.bar.width > 0)
        add_progress(
            list, placed.bar, question.progress, question_progress_whole, question.progress_paused
        );
    for (std::size_t index = 0; index < placed.buttons.size(); ++index) {
        const auto control = static_cast<ControlId>(index);
        const QuestionButton& button = question.buttons[index];
        add_button_item(
            list,
            placed.buttons[index],
            question_button_look(button, control, question.hovered, question.pressed),
            control,
            question.focus_shown && !question.pointer_hid_ring && question.marked == control
        );
    }
    add_edge(list, placed.height, width);
    return list;
}

NoticeAction notice_pointer_move(Notice& notice, Point at, int32_t height) {
    // A finger's held press moves as it was moved to the button it took.
    if (notice.pressed != no_control) {
        at.x += notice.finger_shift_x;
        at.y += notice.finger_shift_y;
    }
    const ControlId hovered = hit(notice_controls(notice, height), at);
    // A move hides the ring. The marked button keeps the keys, so the next
    // key still acts on it. An opening focus is left for its key table.
    bool hid = false;
    if (notice.focus_shown && !notice.pointer_hid_ring) {
        notice.pointer_hid_ring = true;
        hid = true;
    }
    if (hovered == notice.hovered && !hid)
        return NoticeAction::none;
    notice.hovered = hovered;
    return NoticeAction::redraw;
}

NoticeAction notice_pointer_down(Notice& notice, Point at, int32_t height) {
    notice.finger_shift_x = 0;
    notice.finger_shift_y = 0;
    notice.hovered = hit(notice_controls(notice, height), at);
    if (notice.hovered == no_control)
        return NoticeAction::none;
    notice.pressed = notice.hovered;
    return NoticeAction::redraw;
}

NoticeAction notice_finger_down(Notice& notice, Point finger, int32_t height, int32_t reach_px) {
    // OK, then the open button: the nearer within reach, at its point nearest
    // the finger.
    const Reached landed = reach(notice_controls(notice, height), finger, reach_px);
    const NoticeAction action = notice_pointer_down(notice, landed.at, height);
    if (action == NoticeAction::redraw) {
        notice.finger_shift_x = landed.at.x - finger.x;
        notice.finger_shift_y = landed.at.y - finger.y;
    }
    return action;
}

NoticeAction notice_pointer_up(Notice& notice, Point at, int32_t height) {
    // A finger's release lands as its press was moved; the next press
    // starts afresh.
    if (notice.pressed != no_control) {
        at.x += notice.finger_shift_x;
        at.y += notice.finger_shift_y;
    }
    notice.finger_shift_x = 0;
    notice.finger_shift_y = 0;
    notice.hovered = hit(notice_controls(notice, height), at);
    const ControlId held = notice.pressed;
    notice.pressed = no_control;
    if (held == no_control)
        return NoticeAction::none;
    if (held != notice.hovered)
        return NoticeAction::redraw;
    return press(held);
}

NoticeAction notice_key(Notice& notice, Key key) {
    // No second button: every key that would move the mark stays on OK.
    if (!notice_opens(notice)) {
        notice.marked = notice_ok;
        switch (key) {
        case Key::enter:
        case Key::escape:
        case Key::space:
            return NoticeAction::closed;
        default:
            return NoticeAction::none;
        }
    }
    switch (key) {
    case Key::enter:
    case Key::escape:
        return NoticeAction::closed;
    case Key::space:
        return press(notice.marked);
    case Key::left:
    case Key::right:
    case Key::up:
    case Key::down:
    case Key::tab:
    case Key::back_tab:
        notice.marked = notice.marked == notice_ok ? notice_open : notice_ok;
        return NoticeAction::redraw;
    default:
        return NoticeAction::none;
    }
}

namespace {

/// Returns a notice's buttons in Tab order: the open button, then OK.
///
/// @param notice the notice
/// @return the order; OK alone when it has no open caption
std::vector<ControlId> notice_tab_order(const Notice& notice) {
    if (notice_opens(notice))
        return {notice_open, notice_ok};
    return {notice_ok};
}

/// Moves a mark one step along an order and wraps.
///
/// @param marked the mark
/// @param order the buttons
/// @param forward true to move on, false to move back
/// @return the button
ControlId step_order(ControlId marked, const std::vector<ControlId>& order, bool forward) {
    if (order.empty())
        return marked;
    const auto found = std::find(order.begin(), order.end(), marked);
    if (found == order.end())
        return forward ? order.front() : order.back();
    const auto count = static_cast<std::ptrdiff_t>(order.size());
    const std::ptrdiff_t at = found - order.begin();
    const std::ptrdiff_t step = forward ? 1 : count - 1;
    return order[static_cast<std::size_t>((at + step) % count)];
}

/// Tells whether a key shows the ring again after the pointer hid it.
///
/// Escape, Yes, No and Info do what they do without revealing it.
///
/// @param key the key
/// @return true when the key shows the ring
bool reveals_ring(Key key) noexcept {
    return key != Key::escape && key != Key::yes && key != Key::no && key != Key::info;
}

} // namespace

NoticeAction notice_model_key(Notice& notice, Key key) {
    // The pointer hid the ring. The marked button still has the keys, and
    // this key shows the ring again there.
    const bool reveal = notice.focus_shown && notice.pointer_hid_ring && reveals_ring(key);
    if (reveal)
        notice.pointer_hid_ring = false;
    NoticeAction action = NoticeAction::none;
    if (!notice.focus_shown) {
        const std::vector<ControlId> order = notice_tab_order(notice);
        switch (key) {
        case Key::tab:
        case Key::back_tab:
            notice.marked = step_order(notice.marked, order, key == Key::tab);
            notice.focus_shown = true;
            action = NoticeAction::redraw;
            break;
        case Key::up:
            if (!order.empty())
                notice.marked = order.back();
            notice.focus_shown = true;
            action = NoticeAction::redraw;
            break;
        case Key::down:
        case Key::left:
        case Key::right:
        case Key::space:
            if (!order.empty())
                notice.marked = order.front();
            notice.focus_shown = true;
            action = NoticeAction::redraw;
            break;
        default:
            action = notice_key(notice, key);
            break;
        }
    } else if (key == Key::enter) {
        notice.focus_shown = false;
        action = notice_key(notice, Key::space);
    } else {
        action = notice_key(notice, key);
    }
    if (reveal && action == NoticeAction::none)
        return NoticeAction::redraw;
    return action;
}

QuestionAnswer
question_pointer_move(Question& question, Point at, int32_t height, const Fonts* fonts) {
    if (question.pressed != no_control) {
        at.x += question.finger_shift_x;
        at.y += question.finger_shift_y;
    }
    const ControlId hovered = hit(question_controls(question, height, fonts), at);
    // A move hides the ring. The marked button keeps the keys, so the next
    // key still acts on it. An opening focus is left for its key table.
    bool hid = false;
    if (question.focus_shown && !question.pointer_hid_ring) {
        question.pointer_hid_ring = true;
        hid = true;
    }
    if (hovered == question.hovered && !hid)
        return {};
    question.hovered = hovered;
    return look_changed(true);
}

QuestionAnswer
question_pointer_down(Question& question, Point at, int32_t height, const Fonts* fonts) {
    question.finger_shift_x = 0;
    question.finger_shift_y = 0;
    question.hovered = hit(question_controls(question, height, fonts), at);
    if (question.hovered == no_control)
        return {};
    question.pressed = question.hovered;
    return look_changed(true);
}

QuestionAnswer question_finger_down(
    Question& question, Point finger, int32_t height, int32_t reach_px, const Fonts* fonts
) {
    // The nearest button within reach, left to right, at its point nearest
    // the finger.
    const Reached landed = reach(question_controls(question, height, fonts), finger, reach_px);
    const QuestionAnswer pressed = question_pointer_down(question, landed.at, height, fonts);
    if (pressed.action == QuestionAction::redraw) {
        question.finger_shift_x = landed.at.x - finger.x;
        question.finger_shift_y = landed.at.y - finger.y;
    }
    return pressed;
}

QuestionAnswer
question_pointer_up(Question& question, Point at, int32_t height, const Fonts* fonts) {
    if (question.pressed != no_control) {
        at.x += question.finger_shift_x;
        at.y += question.finger_shift_y;
    }
    question.finger_shift_x = 0;
    question.finger_shift_y = 0;
    question.hovered = hit(question_controls(question, height, fonts), at);
    const ControlId held = question.pressed;
    question.pressed = no_control;
    if (held == no_control)
        return {};
    if (held != question.hovered)
        return look_changed(true);
    return answer(question, held);
}

QuestionAnswer question_key(Question& question, Key key) {
    const auto count =
        static_cast<int32_t>(std::min(question.buttons.size(), most_question_buttons));
    if (count == 0)
        return {};
    switch (key) {
    case Key::enter:
    case Key::space:
        return answer(question, question.marked);
    case Key::escape:
    case Key::no:
        return answer(question, question.cancel_button);
    case Key::yes:
        return answer(question, question.primary_button);
    case Key::left:
    case Key::up:
    case Key::back_tab:
        question.marked = (question.marked + count - 1) % count;
        return look_changed(count > 1);
    case Key::right:
    case Key::down:
    case Key::tab:
        question.marked = (question.marked + 1) % count;
        return look_changed(count > 1);
    default:
        return {};
    }
}

QuestionAnswer question_model_key(Question& question, Key key) {
    if (key == Key::escape || key == Key::yes || key == Key::no)
        return {};
    // The pointer hid the ring. The marked button still has the keys, and
    // this key shows the ring again there.
    const bool reveal = question.focus_shown && question.pointer_hid_ring && reveals_ring(key);
    if (reveal)
        question.pointer_hid_ring = false;
    const auto count =
        static_cast<int32_t>(std::min(question.buttons.size(), most_question_buttons));
    QuestionAnswer outcome{};
    if (!question.focus_shown && count > 0) {
        const auto marked = static_cast<int32_t>(question.marked);
        switch (key) {
        case Key::tab:
        case Key::back_tab: {
            const int32_t next = marked < 0 || marked >= count
                                     ? (key == Key::tab ? 0 : count - 1)
                                     : (marked + (key == Key::tab ? 1 : count - 1)) % count;
            question.marked = static_cast<ControlId>(next);
            question.focus_shown = true;
            return look_changed(true);
        }
        case Key::up:
            question.marked = static_cast<ControlId>(count - 1);
            question.focus_shown = true;
            return look_changed(true);
        case Key::down:
        case Key::left:
        case Key::right:
        case Key::space:
            question.marked = 0;
            question.focus_shown = true;
            return look_changed(true);
        default:
            return question_key(question, key);
        }
    }
    if (question.focus_shown && key == Key::enter) {
        question.focus_shown = false;
        outcome = question_key(question, Key::enter);
    } else {
        outcome = question_key(question, key);
    }
    if (reveal && outcome.action == QuestionAction::none)
        return look_changed(true);
    return outcome;
}

void draw_notice(const Canvas& canvas, const Notice& notice, const LookUp& look_up) {
    const PlacedNotice placed = place_notice(notice, canvas.fonts);
    const int32_t width = box_width(notice.size_class);
    const Rect whole{0, 0, width, placed.height};
    draw_window_face(canvas, whole);
    draw_header(canvas, header_of(shown(look_up, notice.title), width));
    // The text: paths in the regular font, the rest in the small one, the
    // failure in amber.
    for (const PlacedLine& line : placed.lines)
        draw_text_line(canvas, line, shown(look_up, line.text));
    draw_footer_band(canvas, width, placed.footer_rule);
    // The footer: the open button plain and OK in the accent, the marked one
    // ringed.
    if (notice_opens(notice)) {
        draw_marked_button(
            canvas,
            placed.open_button,
            button_look(
                shown(look_up, notice.open_caption),
                false,
                notice_open,
                notice.hovered,
                notice.pressed
            ),
            notice.focus_shown && !notice.pointer_hid_ring && notice.marked == notice_open
        );
    }
    draw_marked_button(
        canvas,
        placed.ok_button,
        button_look(
            shown(look_up, notice.ok_caption), true, notice_ok, notice.hovered, notice.pressed
        ),
        notice.focus_shown && !notice.pointer_hid_ring && notice.marked == notice_ok
    );
    draw_window_edge(canvas, whole);
}

/// Draws one placed question item: the badge, the name and the aside.
///
/// @param canvas where it is drawn
/// @param item the item
void draw_question_item(const Canvas& canvas, const PlacedQuestionItem& item) {
    draw_badge(canvas, item.badge, item.look);
    const std::string_view shown = item.shown;
    const std::size_t name_bytes = std::min(item.text_bytes, shown.size());
    const std::string_view name = shown.substr(0, name_bytes);
    const std::string_view aside = shown.substr(name_bytes);
    const int32_t measured = name.empty() ? 0 : measure_text(canvas, FontRole::small, name);
    const int32_t name_width = std::min(measured, std::max(item.text.width, int32_t{0}));
    if (!name.empty())
        box_text(
            canvas,
            FontRole::small,
            name,
            {item.text.x, item.text.y, name_width, item.text.height},
            Align::left,
            colour::text
        );
    const int32_t aside_width = std::max(item.text.width - name_width, int32_t{0});
    if (!aside.empty() && aside_width > 0)
        box_text(
            canvas,
            FontRole::small,
            aside,
            {item.text.x + name_width, item.text.y, aside_width, item.text.height},
            Align::left,
            colour::hint
        );
}

void draw_question(const Canvas& canvas, const Question& question) {
    const PlacedQuestion placed = place_question(question, canvas.fonts);
    const int32_t width = placed.width;
    const Rect whole{0, 0, width, placed.height};
    draw_window_face(canvas, whole);
    draw_header(
        canvas,
        question_header(question_header_words(question, width, canvas.fonts), width, canvas.fonts)
    );
    if (question.items.empty() && question.parts.empty()) {
        for (const PlacedLine& line : placed.lines)
            draw_text_line(canvas, line, line.text);
    } else {
        for (const PlacedLine& line : placed.lines)
            if (!line.failure)
                draw_text_line(canvas, line, line.text);
        for (const PlacedQuestionItem& item : placed.items)
            draw_question_item(canvas, item);
        for (const PlacedPart& part : placed.parts)
            draw_part(canvas, part);
        for (const PlacedLine& line : placed.lines)
            if (line.failure)
                draw_text_line(canvas, line, line.text);
    }
    draw_footer_band(canvas, width, placed.footer_rule);
    fill_rect(canvas, question_footer_fill(placed.footer_rule, width, placed.height), colour::band);
    if (placed.bar.width > 0)
        draw_progress(
            canvas, placed.bar, question.progress, question_progress_whole, question.progress_paused
        );
    for (std::size_t index = 0; index < placed.buttons.size(); ++index) {
        const auto control = static_cast<ControlId>(index);
        const QuestionButton& button = question.buttons[index];
        draw_marked_button(
            canvas,
            placed.buttons[index],
            question_button_look(button, control, question.hovered, question.pressed),
            question.focus_shown && !question.pointer_hid_ring && question.marked == control
        );
    }
    draw_window_edge(canvas, whole);
}

void draw_progress(
    const Canvas& canvas, const Rect& bar, int32_t done, int32_t whole, bool paused
) {
    if (!can_draw(canvas) || bar.width <= 0 || bar.height <= 0)
        return;
    const int32_t radius = std::min(bar.width, bar.height) / 2;
    fill_round_rect(canvas, bar, radius, colour::list_selected);
    if (whole <= 0)
        return;
    const auto filled =
        static_cast<int32_t>(int64_t{bar.width} * std::clamp(done, int32_t{0}, whole) / whole);
    if (filled > 0)
        fill_round_rect(
            canvas,
            {bar.x, bar.y, filled, bar.height},
            radius,
            paused ? state_ink(StateTone::caution) : colour::accent
        );
}

void add_progress(DisplayList& list, const Rect& bar, int32_t done, int32_t whole, bool paused) {
    Item item;
    item.role = Role::progress;
    item.rect = bar;
    item.text = std::to_string(done);
    item.look = ProgressLook{done, whole, paused};
    list.items.push_back(std::move(item));
}

PlacedWorkDialog place_work_dialog(const WorkDialog& dialog, const Measure& measure) {
    const int32_t width = box_width(dialog.size_class);
    const Metrics& sized = metrics_of(dialog.size_class);
    const bool spinner = dialog.progress < 0;
    const int32_t indicator = spinner ? work_spinner_side : metrics.progress_bar_height;
    const int32_t indicator_y = metrics.text_top + metrics.small_line + metrics.paragraph_gap;
    const int32_t content_bottom = indicator_y + indicator;
    const int32_t natural = content_bottom + metrics.text_bottom_gap + metrics.edge;
    PlacedWorkDialog placed;
    placed.height = std::min(natural, sized.greatest_notice_height);
    placed.title = title_rect(width);
    const int32_t line_width = line_width_in(width);
    placed.line = PlacedLine{
        fit(dialog.line, line_width, measure),
        false,
        false,
        {text_left, metrics.text_top, line_width, metrics.small_line}
    };
    if (spinner) {
        placed.spinner = {
            text_left + (line_width - work_spinner_side) / 2,
            indicator_y,
            work_spinner_side,
            work_spinner_side
        };
    } else {
        placed.bar = {text_left, indicator_y, line_width, metrics.progress_bar_height};
    }
    return placed;
}

PlacedWorkDialog place_work_dialog(const WorkDialog& dialog, const Fonts* fonts) {
    return place_work_dialog(dialog, measure_in(fonts, FontRole::small));
}

DisplayList work_dialog_list(const WorkDialog& dialog, const Fonts* fonts) {
    const PlacedWorkDialog placed = place_work_dialog(dialog, fonts);
    const int32_t width = box_width(dialog.size_class);
    DisplayList list;
    add_body(
        list,
        work_dialog_word,
        placed.title,
        {placed.line},
        body_text(dialog.title, {placed.line.text}, {})
    );
    add_face_and_header(list, placed.height, width, header_of(dialog.title, width));
    add_text_line(list, placed.line, placed.line.text);
    if (placed.bar.width > 0)
        add_progress(list, placed.bar, dialog.progress, question_progress_whole);
    add_edge(list, placed.height, width);
    return list;
}

void draw_work_dialog(const Canvas& canvas, const WorkDialog& dialog) {
    const PlacedWorkDialog placed = place_work_dialog(dialog, work_line_measure(canvas));
    const int32_t width = box_width(dialog.size_class);
    const Rect whole{0, 0, width, placed.height};
    draw_window_face(canvas, whole);
    draw_header(canvas, header_of(dialog.title, width));
    draw_text_line(canvas, placed.line, placed.line.text);
    if (placed.bar.width > 0)
        draw_progress(canvas, placed.bar, dialog.progress, question_progress_whole);
    else if (placed.spinner.width > 0)
        draw_spinner(canvas, placed.spinner, dialog.turn);
    draw_window_edge(canvas, whole);
}

namespace {

/// An update pill's height, in points.
constexpr int32_t kPillHeight = 30;
/// The columns between an update pill's ends and what it holds.
constexpr int32_t kPillPadding = 10;
/// The side of an update pill's mark, in points.
constexpr int32_t kPillIconSide = 14;
/// The columns between an update pill's mark, words and button.
constexpr int32_t kPillGap = 7;
/// An update pill's button's height, in points.
constexpr int32_t kPillButtonHeight = 20;
/// The columns an update pill's button adds round its caption.
constexpr int32_t kPillButtonPadding = 14;
/// The widest an update pill's words are, in points; longer words are cut.
constexpr int32_t kPillMostText = 200;
/// The narrowest an update pill's words are given, in points.
constexpr int32_t kPillLeastText = 70;
/// The height of the bar under an update pill's words.
constexpr int32_t kPillBarHeight = 3;
/// The rows between an update pill's words and its bar.
constexpr int32_t kPillBarGap = 2;

/// Returns an update pill's button's name to automation.
///
/// @param pill the pill
/// @return update-pill.<id>, or update-pill.button by its place
std::string pill_button_name(const UpdatePill& pill) {
    return named(update_pill_word, sound_id(pill.button_id) ? pill.button_id : "button");
}

/// Returns an update pill's controls as a press tests them: its button,
/// then the pill itself.
///
/// @param pill the pill
/// @param placed the pill, placed
/// @return the list, without items
DisplayList pill_controls(const UpdatePill& pill, const PlacedUpdatePill& placed) {
    DisplayList list;
    if (placed.button.width > 0)
        add_button_control(
            list, update_pill_button, placed.button, pill_button_name(pill), pill.caption
        );
    Control body;
    body.id = update_pill_body;
    body.rect = {0, 0, placed.width, placed.height};
    body.name = named(update_pill_word, "open");
    body.kind = ControlKind::area;
    body.focusable = false;
    body.text = pill.text;
    list.controls.push_back(std::move(body));
    return list;
}

/// Draws an update pill's mark.
///
/// @param canvas where it is drawn
/// @param rect the mark's square
/// @param icon which mark
void draw_pill_icon(const Canvas& canvas, const Rect& rect, UpdatePillIcon icon) {
    switch (icon) {
    case UpdatePillIcon::download:
        draw_state_icon(canvas, rect, StateIcon::download_arrow, state_ink(StateTone::information));
        return;
    case UpdatePillIcon::paused: {
        const int32_t bar = std::max(rect.width / 4, int32_t{2});
        const int32_t top = rect.y + rect.height / 6;
        const int32_t tall = rect.height - 2 * (rect.height / 6);
        const Colour ink = state_ink(StateTone::caution);
        fill_rect(canvas, {rect.x + rect.width / 5, top, bar, tall}, ink);
        fill_rect(canvas, {rect.x + rect.width - rect.width / 5 - bar, top, bar, tall}, ink);
        return;
    }
    case UpdatePillIcon::ready:
        draw_state_icon(canvas, rect, StateIcon::circled_check, colour::text_secondary);
        return;
    case UpdatePillIcon::scheduled:
        draw_state_icon(canvas, rect, StateIcon::circled_check, state_ink(StateTone::ok));
        return;
    case UpdatePillIcon::problem:
        draw_mark(
            canvas,
            kWarning,
            {rect.x + (rect.width - kWarning.width) / 2,
             rect.y + (rect.height - kWarning.height) / 2},
            state_ink(StateTone::caution)
        );
        return;
    }
}

/// Returns the glyph an update pill's mark is listed by to automation.
///
/// @param icon which mark
/// @return the glyph
Glyph pill_glyph(UpdatePillIcon icon) noexcept {
    switch (icon) {
    case UpdatePillIcon::download:
        return Glyph::file;
    case UpdatePillIcon::paused:
        return Glyph::stop;
    case UpdatePillIcon::ready:
    case UpdatePillIcon::scheduled:
        return Glyph::check;
    case UpdatePillIcon::problem:
        return Glyph::warning;
    }
    return Glyph::none;
}

} // namespace

PlacedUpdatePill place_update_pill(const UpdatePill& pill, const Measure& small) {
    PlacedUpdatePill placed;
    placed.height = kPillHeight;
    const int32_t words = small ? small(pill.text) : estimated_width(pill.text);
    const int32_t words_width = std::clamp(words, kPillLeastText, kPillMostText);
    int32_t x = kPillPadding;
    placed.icon = {x, (kPillHeight - kPillIconSide) / 2, kPillIconSide, kPillIconSide};
    x += kPillIconSide + kPillGap;
    const bool bar = pill.percent >= 0;
    const int32_t block = metrics.small_line + (bar ? kPillBarGap + kPillBarHeight : 0);
    const int32_t text_top = (kPillHeight - block) / 2;
    placed.text = {x, text_top, words_width, metrics.small_line};
    if (bar)
        placed.bar = {x, text_top + metrics.small_line + kPillBarGap, words_width, kPillBarHeight};
    x += words_width;
    if (!pill.caption.empty()) {
        const int32_t caption =
            std::max(estimated_width(pill.caption), small ? small(pill.caption) : int32_t{0});
        const int32_t button_width = caption + kPillButtonPadding;
        x += kPillGap;
        placed.button = {x, (kPillHeight - kPillButtonHeight) / 2, button_width, kPillButtonHeight};
        x += button_width;
    }
    placed.width = x + kPillPadding;
    return placed;
}

PlacedUpdatePill place_update_pill(const UpdatePill& pill, const Fonts* fonts) {
    return place_update_pill(pill, measure_in(fonts, FontRole::small));
}

DisplayList update_pill_list(const UpdatePill& pill, const Fonts* fonts) {
    const PlacedUpdatePill placed = place_update_pill(pill, fonts);
    DisplayList list = pill_controls(pill, placed);
    const Rect whole{0, 0, placed.width, placed.height};
    Item face;
    face.role = Role::fill;
    face.rect = whole;
    face.colour = colour::panel;
    list.items.push_back(std::move(face));
    Item edge;
    edge.role = Role::outline;
    edge.rect = whole;
    edge.colour = colour::control_border;
    list.items.push_back(std::move(edge));
    Item icon;
    icon.role = Role::icon;
    icon.rect = placed.icon;
    icon.glyph = pill_glyph(pill.icon);
    list.items.push_back(std::move(icon));
    Item words;
    words.role = Role::text;
    words.rect = placed.text;
    words.text = fit(pill.text, placed.text.width, measure_in(fonts, FontRole::small));
    words.font = FontRole::small;
    words.align = Align::left;
    words.colour = colour::text;
    list.items.push_back(std::move(words));
    if (placed.bar.width > 0)
        add_progress(list, placed.bar, pill.percent, 100, pill.paused);
    if (placed.button.width > 0) {
        Item button;
        button.role = Role::button;
        button.rect = placed.button;
        button.control = update_pill_button;
        button.text = pill.caption;
        button.state.hovered = pill.hovered == update_pill_button;
        button.state.pressed = pill.pressed == update_pill_button;
        button.look = ButtonLook{
            pill.caption,
            ButtonStyle::plain,
            pill.hovered == update_pill_button,
            pill.pressed == update_pill_button && pill.hovered == update_pill_button,
            true,
        };
        list.items.push_back(std::move(button));
    }
    return list;
}

void draw_update_pill(const Canvas& canvas, const UpdatePill& pill) {
    if (!can_draw(canvas))
        return;
    const PlacedUpdatePill placed = place_update_pill(pill, canvas.fonts);
    const Rect whole{0, 0, placed.width, placed.height};
    const int32_t radius = placed.height / 2;
    const bool lit = pill.hovered == update_pill_body;
    fill_round_rect(canvas, whole, radius, lit ? colour::control_hover : colour::control_border);
    fill_round_rect(
        canvas,
        {1, 1, placed.width - 2, placed.height - 2},
        std::max(radius - 1, int32_t{0}),
        lit ? colour::hover : colour::panel
    );
    draw_pill_icon(canvas, placed.icon, pill.icon);
    box_text(
        canvas,
        FontRole::small,
        fit(pill.text, placed.text.width, measure_in(canvas.fonts, FontRole::small)),
        placed.text,
        Align::left,
        colour::text
    );
    if (placed.bar.width > 0)
        draw_progress(canvas, placed.bar, pill.percent, 100, pill.paused);
    if (placed.button.width > 0) {
        const bool hovered = pill.hovered == update_pill_button;
        draw_button(
            canvas,
            placed.button,
            ButtonLook{
                pill.caption,
                ButtonStyle::plain,
                hovered,
                hovered && pill.pressed == update_pill_button,
                true,
            }
        );
    }
}

UpdatePillAction
update_pill_pointer(UpdatePill& pill, PillPointer kind, Point at, const Fonts* fonts) {
    const PlacedUpdatePill placed = place_update_pill(pill, fonts);
    const ControlId under = hit(pill_controls(pill, placed), at);
    const ControlId hovered_before = pill.hovered;
    const ControlId pressed_before = pill.pressed;
    pill.hovered = under;
    switch (kind) {
    case PillPointer::move:
        break;
    case PillPointer::press:
        pill.pressed = under;
        break;
    case PillPointer::release: {
        const ControlId held = pill.pressed;
        pill.pressed = no_control;
        if (held != no_control && held == under)
            return held == update_pill_button ? UpdatePillAction::pressed
                                              : UpdatePillAction::opened;
        break;
    }
    }
    return pill.hovered != hovered_before || pill.pressed != pressed_before
               ? UpdatePillAction::redraw
               : UpdatePillAction::none;
}

} // namespace oa::ui::kit
