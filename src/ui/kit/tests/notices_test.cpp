// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The kit's notice, question and work dialog: where six notices and six
// questions place their parts, their display lists' names, kinds and Tab
// order, their words and their text's control, which no press reaches,
// where a finger's press lands, every key (the editing keys among them),
// paint against a direct draw, the progress bar's fill, and the work
// dialog, which has no buttons. A question's buttons are also fitted to a
// measure and to fonts wider than the estimate, and a row too wide for its
// box is narrowed to the room.
//
// The placements and the finger's landings below are literal values,
// computed once with the settings dialog's own notice and prompt placement
// (place_notice and place_prompt) and its notice_finger_down and
// prompt_finger_down, at the commit that moved them into the kit.

#include "ink.hpp"
#include "oa/formats/fnt.hpp"
#include "oa/test/check.hpp"
#include "oa/ui/kit/artless.hpp"
#include "oa/ui/kit/components.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/input.hpp"
#include "oa/ui/kit/text.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace {

namespace kit = oa::ui::kit;
using oa::test::Ink;
namespace renderer = oa::ui::frontend_renderer;

// --- Synthetic drawing -------------------------------------------------------

renderer::Surface black(int32_t width, int32_t height) {
    renderer::Surface surface;
    surface.width = static_cast<uint32_t>(width);
    surface.height = static_cast<uint32_t>(height);
    surface.rgb.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 3, 0);
    return surface;
}

/// The synthetic font from the settings pixel test: glyph b is 2 + b % 4
/// columns by 8 rows, set where (x + y + byte) % 3 is not 0.
///
/// @param columns every glyph's width instead; 0 for 2 + b % 4
/// @return the font as both the regular and the small one
kit::Fonts block_fonts(uint16_t columns = 0) {
    renderer::TextFont font;
    font.font.nominal_height = 8;
    constexpr uint8_t ink_index = 1;
    for (int byte = 0; byte < 256; ++byte) {
        const auto width = columns != 0 ? columns : static_cast<uint16_t>(2 + byte % 4);
        constexpr uint16_t height = 8;
        const auto count = static_cast<std::size_t>(width) * height;
        std::vector<uint8_t> pixels(count, ink_index);
        std::vector<uint8_t> coverage(count, 0);
        for (uint16_t y = 0; y < height; ++y) {
            for (uint16_t x = 0; x < width; ++x) {
                if ((static_cast<int>(x) + y + byte) % 3 != 0)
                    coverage[static_cast<std::size_t>(y) * width + x] = 1;
            }
        }
        font.font.glyphs[static_cast<std::size_t>(byte)] =
            oa::formats::fnt::Glyph{width, height, 0, 0, std::move(pixels), std::move(coverage)};
    }
    font.ink[ink_index] = static_cast<uint16_t>(renderer::blend_opaque);
    return {font, font, {}, {}};
}

const kit::Fonts& fonts() {
    static const kit::Fonts loaded = block_fonts();
    return loaded;
}

renderer::RgbaPicture red_icon() {
    static const std::array<uint8_t, 16> pixels{
        255,
        0,
        0,
        255,
        255,
        0,
        0,
        255,
        255,
        0,
        0,
        255,
        255,
        0,
        0,
        255,
    };
    return {2, 2, pixels};
}

/// Checks two surfaces hold the same bytes, naming the first pixel that differs.
///
/// @param left a surface
/// @param right another
/// @param what what was drawn, for the report
void same(const renderer::Surface& left, const renderer::Surface& right, const char* what) {
    if (left.width == right.width && left.height == right.height && left.rgb == right.rgb)
        return;
    std::fprintf(stderr, "%s: the surfaces differ\n", what);
    for (std::size_t at = 0; at < left.rgb.size() && at < right.rgb.size(); ++at)
        if (left.rgb[at] != right.rgb[at]) {
            const std::size_t pixel = at / 3;
            std::fprintf(stderr, "  first at %zu,%zu\n", pixel % left.width, pixel / left.width);
            break;
        }
    OA_CHECK(false);
}

/// Returns a pixel's colour.
///
/// @param surface the surface
/// @param x its column
/// @param y its row
/// @return its colour, opaque
Ink pixel(const renderer::Surface& surface, int32_t x, int32_t y) {
    const std::size_t at =
        (static_cast<std::size_t>(y) * surface.width + static_cast<std::size_t>(x)) * 3;
    return {surface.rgb[at], surface.rgb[at + 1], surface.rgb[at + 2]};
}

bool same_rect(const kit::Rect& a, const kit::Rect& b) {
    return a.x == b.x && a.y == b.y && a.width == b.width && a.height == b.height;
}

// --- The notices and questions --------------------------------------------

/// Five points a character in the small font and six in the regular one.
int32_t narrow_small(std::string_view text) {
    return static_cast<int32_t>(kit::character_count(text)) * 5;
}

int32_t narrow_regular(std::string_view text) {
    return static_cast<int32_t>(kit::character_count(text)) * 6;
}

/// Nine points a character: wider than the estimate, as the modern fonts
/// draw Cyrillic capitals in the small font.
int32_t wide_small(std::string_view text) {
    return static_cast<int32_t>(kit::character_count(text)) * 9;
}

kit::Notice short_notice() {
    kit::Notice notice;
    notice.title = "SAVED";
    notice.paragraphs.push_back({"The game was saved.", false});
    notice.open_caption = "Open folder";
    return notice;
}

kit::Notice moved_notice() {
    kit::Notice notice;
    notice.title = "SAVED GAMES MOVED";
    notice.paragraphs = {
        {"3 saved games moved to:", false},
        {std::string("/home/player/Documents/Open Annihilation/Saves"), true},
        {"Screenshots, films and mods now go in the same Open Annihilation folder.", false},
    };
    notice.open_caption = "OPEN FOLDER";
    return notice;
}

kit::Notice long_notice() {
    kit::Notice notice;
    notice.title = "YOUR FILES";
    notice.open_caption = "Open folder";
    const std::string sentence =
        "Screenshots, films and mods now go in your own folder, and the game keeps them there.";
    notice.paragraphs.push_back({sentence + " " + sentence + " " + sentence, false});
    notice.paragraphs.push_back(
        {"Open the folder to see the saves, the screenshots and the mods.", false}
    );
    notice.paragraphs.push_back(
        {"The game makes the folder when it is missing, then shows it.", false}
    );
    notice.paragraphs.push_back(
        {"C:\\Users\\player\\Documents\\My Games\\Total Annihilation\\Saves", true}
    );
    notice.failure = "The folder could not be opened.";
    return notice;
}

kit::Notice wide_notice() {
    kit::Notice notice;
    notice.title = "建造";
    std::string text;
    for (int repeat = 0; repeat < 6; ++repeat)
        text += "建造完成，单位已就绪。";
    notice.paragraphs.push_back({text, false});
    notice.paragraphs.push_back(
        {"C:\\Documents and Settings\\A Rather Long User Name\\My Documents\\Open "
         "Annihilation\\Saves",
         true}
    );
    notice.open_caption = "打开";
    return notice;
}

kit::Notice cut_notice() {
    kit::Notice notice;
    notice.title = "A LONG NOTE";
    for (int paragraph = 0; paragraph < 40; ++paragraph)
        notice.paragraphs.push_back({"A line of the notice's text that takes a row.", false});
    notice.open_caption = "OPEN";
    return notice;
}

kit::Question question_of(const std::vector<std::string>& captions) {
    kit::Question question{};
    question.title = "UPDATE MOD";
    question.paragraphs.push_back({"Example Mod 1.0, revision 1, is installed.", false});
    question.paragraphs.push_back(
        {std::string("/Users/someone/Documents/Open Annihilation/Mods/example-mod"), true}
    );
    for (const auto& caption : captions)
        question.buttons.push_back({caption, false});
    question.buttons.back().accent = true;
    question.cancel_button = 0;
    question.primary_button = static_cast<int32_t>(captions.size()) - 1;
    question.marked = question.primary_button;
    return question;
}

kit::Question progress_question() {
    kit::Question question = question_of({"CANCEL"});
    question.title = "INSTALL MOD";
    question.progress = 500;
    return question;
}

kit::Question bar_cut_question() {
    kit::Question question{};
    question.title = "A ROW EACH";
    for (int paragraph = 0; paragraph < 20; ++paragraph)
        question.paragraphs.push_back({"A row.", false});
    question.buttons.push_back({"OK", true});
    question.progress = 250;
    return question;
}

kit::Question four_question() {
    kit::Question question{};
    for (int paragraph = 0; paragraph < 40; ++paragraph)
        question.paragraphs.push_back({"A line of the prompt's text that takes a row.", false});
    question.failure = "The mod could not be read.";
    question.buttons = {
        {"LATER", false},
        {"CANCEL", false},
        {"A VERY LONG CAPTION FOR A BUTTON", false},
        {"OK", true},
    };
    question.progress = 0;
    return question;
}

// --- Placement -----------------------------------------------------------

/// A line where the settings dialog placed it.
struct LineAt {
    std::string text;
    bool path{};
    bool failure{};
    kit::Rect rect{};
};

/// A notice as the settings dialog placed it.
struct NoticeAt {
    int32_t height{};
    kit::Rect title{};
    int32_t footer_rule{};
    kit::Rect open{};
    kit::Rect ok{};
    std::vector<LineAt> lines{};
};

/// A question as the settings dialog placed its prompt.
struct QuestionAt {
    int32_t height{};
    kit::Rect title{};
    bool cut{};
    kit::Rect bar{};
    int32_t footer_rule{};
    std::vector<kit::Rect> buttons{};
    std::vector<LineAt> lines{};
};

/// The same one-line paragraph, a row of the small font each, eighteen rows
/// apart from the text's first row.
///
/// @param text the paragraph
/// @param count how many lines
/// @param width the line's width; 376 is a Compact notice
/// @return the lines
std::vector<LineAt> small_rows(std::string_view text, int32_t count, int32_t width = 376) {
    std::vector<LineAt> lines;
    for (int32_t index = 0; index < count; ++index)
        lines.push_back(LineAt{std::string(text), false, false, {12, 38 + 18 * index, width, 12}});
    return lines;
}

void check_lines(const std::vector<kit::PlacedLine>& got, const std::vector<LineAt>& want) {
    OA_CHECK(got.size() == want.size());
    for (std::size_t index = 0; index < got.size() && index < want.size(); ++index) {
        OA_CHECK(got[index].text == want[index].text);
        OA_CHECK(got[index].path == want[index].path);
        OA_CHECK(got[index].failure == want[index].failure);
        OA_CHECK(same_rect(got[index].rect, want[index].rect));
    }
}

void check_notice(const kit::PlacedNotice& got, const NoticeAt& want) {
    OA_CHECK(got.height == want.height);
    OA_CHECK(same_rect(got.title, want.title));
    OA_CHECK(got.footer_rule == want.footer_rule);
    OA_CHECK(same_rect(got.open_button, want.open));
    OA_CHECK(same_rect(got.ok_button, want.ok));
    check_lines(got.lines, want.lines);
}

void check_question(const kit::PlacedQuestion& got, const QuestionAt& want) {
    OA_CHECK(got.height == want.height);
    OA_CHECK(same_rect(got.title, want.title));
    OA_CHECK(got.cut == want.cut);
    OA_CHECK(same_rect(got.bar, want.bar));
    OA_CHECK(got.footer_rule == want.footer_rule);
    OA_CHECK(got.buttons.size() == want.buttons.size());
    for (std::size_t index = 0; index < got.buttons.size() && index < want.buttons.size(); ++index)
        OA_CHECK(same_rect(got.buttons[index], want.buttons[index]));
    check_lines(got.lines, want.lines);
}

void notices_place_as_before() {
    const kit::Measure estimated = kit::estimated_width;
    check_notice(
        kit::place_notice(short_notice(), estimated, estimated),
        {150,
         {38, 1, 350, 26},
         116,
         {235, 124, 96, 17},
         {336, 124, 52, 17},
         {{"The game was saved.", false, false, {12, 38, 376, 12}}}}
    );
    check_notice(
        kit::place_notice(moved_notice(), estimated, estimated),
        {150,
         {38, 1, 350, 26},
         116,
         {235, 124, 96, 17},
         {336, 124, 52, 17},
         {
             {"3 saved games moved to:", false, false, {12, 38, 376, 12}},
             {std::string("/home/player/Documents/Open Annihilation/Saves"),
              true,
              false,
              {12, 56, 376, 16}},
             {"Screenshots, films and mods now go in the same Open",
              false,
              false,
              {12, 78, 376, 12}},
             {"Annihilation folder.", false, false, {12, 90, 376, 12}},
         }}
    );
    check_notice(
        kit::place_notice(long_notice(), narrow_regular, narrow_small),
        {206,
         {38, 1, 350, 26},
         172,
         {235, 180, 96, 17},
         {336, 180, 52, 17},
         {
             {"Screenshots, films and mods now go in your own folder, and the game keeps",
              false,
              false,
              {12, 38, 376, 12}},
             {"them there. Screenshots, films and mods now go in your own folder, and the",
              false,
              false,
              {12, 50, 376, 12}},
             {"game keeps them there. Screenshots, films and mods now go in your own",
              false,
              false,
              {12, 62, 376, 12}},
             {"folder, and the game keeps them there.", false, false, {12, 74, 376, 12}},
             {"Open the folder to see the saves, the screenshots and the mods.",
              false,
              false,
              {12, 92, 376, 12}},
             {"The game makes the folder when it is missing, then shows it.",
              false,
              false,
              {12, 110, 376, 12}},
             {"C:\\Users\\player\\Documents\\My Games\\Total Annihilation\\Saves",
              true,
              false,
              {12, 128, 376, 16}},
             {"The folder could not be opened.", false, true, {12, 150, 376, 12}},
         }}
    );
    check_notice(
        kit::place_notice(wide_notice(), estimated, estimated),
        {156,
         {38, 1, 350, 26},
         122,
         {235, 130, 96, 17},
         {336, 130, 52, 17},
         {
             {"建造完成，单位已就绪。建造完成，单位已就绪。建造完",
              false,
              false,
              {12, 38, 376, 12}},
             {"成，单位已就绪。建造完成，单位已就绪。建造完成，单位",
              false,
              false,
              {12, 50, 376, 12}},
             {"已就绪。建造完成，单位已就绪。", false, false, {12, 62, 376, 12}},
             {"C:\\Documents and Settings\\A Rather Long User Name\\",
              true,
              false,
              {12, 80, 376, 16}},
             {"My Documents\\Open Annihilation\\Saves", true, false, {12, 96, 376, 16}},
         }}
    );
    // Forty one-line paragraphs: the greatest height, and the lines under
    // the twentieth cut.
    check_notice(
        kit::place_notice(cut_notice(), estimated, estimated),
        {440,
         {38, 1, 350, 26},
         406,
         {235, 414, 96, 17},
         {336, 414, 52, 17},
         small_rows("A line of the notice's text that takes a row.", 20)}
    );
    // No open caption, so no open button.
    check_notice(
        kit::place_notice(kit::Notice{}, estimated, estimated),
        {150, {38, 1, 350, 26}, 116, {0, 0, 0, 0}, {336, 124, 52, 17}, {}}
    );
    // Without fonts, the estimated widths.
    check_notice(
        kit::place_notice(moved_notice(), nullptr),
        {150,
         {38, 1, 350, 26},
         116,
         {235, 124, 96, 17},
         {336, 124, 52, 17},
         {
             {"3 saved games moved to:", false, false, {12, 38, 376, 12}},
             {std::string("/home/player/Documents/Open Annihilation/Saves"),
              true,
              false,
              {12, 56, 376, 16}},
             {"Screenshots, films and mods now go in the same Open",
              false,
              false,
              {12, 78, 376, 12}},
             {"Annihilation folder.", false, false, {12, 90, 376, 12}},
         }}
    );
}

void questions_place_as_before() {
    const kit::Measure estimated = kit::estimated_width;
    const std::vector<LineAt> example{
        {"Example Mod 1.0, revision 1, is installed.", false, false, {12, 38, 376, 12}},
        {std::string("/Users/someone/Documents/Open Annihilation/Mods/"),
         true,
         false,
         {12, 56, 376, 16}},
        {"example-mod", true, false, {12, 72, 376, 16}},
    };
    check_question(
        kit::place_question(question_of({"OK"}), estimated, estimated),
        {136, {38, 1, 350, 26}, false, {}, 98, {{332, 103, 56, 28}}, example}
    );
    check_question(
        kit::place_question(question_of({"CANCEL", "REPLACE"}), estimated, estimated),
        {136, {38, 1, 350, 26}, false, {}, 98, {{257, 103, 58, 28}, {323, 103, 65, 28}}, example}
    );
    // The narrow measure keeps the path on one line. The box stays as wide as
    // the estimate of that path, and the buttons keep the estimate's widths.
    check_question(
        kit::place_question(
            question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"}), narrow_regular, narrow_small
        ),
        {120,
         {38, 1, 350, 26},
         false,
         {},
         82,
         {{114, 87, 58, 28}, {180, 87, 135, 28}, {323, 87, 65, 28}},
         {
             {"Example Mod 1.0, revision 1, is installed.", false, false, {12, 38, 376, 12}},
             {std::string("/Users/someone/Documents/Open Annihilation/Mods/example-mod"),
              true,
              false,
              {12, 56, 376, 16}},
         }}
    );
    check_question(
        kit::place_question(progress_question(), estimated, estimated),
        {150, {38, 1, 350, 26}, false, {12, 94, 376, 8}, 112, {{330, 117, 58, 28}}, example}
    );
    // Twenty rows fit; the bar under them does not, and is left out. The
    // short lines size the box to half a Compact notice.
    check_question(
        kit::place_question(bar_cut_question(), estimated, estimated),
        {440, {38, 1, 150, 26}, true, {}, 402, {{132, 407, 56, 28}}, small_rows("A row.", 20, 176)}
    );
    // Four buttons: the first three are placed, and the long caption sizes
    // the box to those buttons, Settings' buttons two spaces apart.
    check_question(
        kit::place_question(four_question(), estimated, estimated),
        {440,
         {38, 1, 344, 26},
         true,
         {},
         402,
         {{12, 407, 56, 28}, {76, 407, 58, 28}, {142, 407, 240, 28}},
         small_rows("A line of the prompt's text that takes a row.", 20, 370)}
    );
    // The buttons alone, at a height of 200.
    const auto rects = kit::question_button_rects(question_of({"CANCEL", "REPLACE"}), 200);
    OA_CHECK(rects.size() == 2);
    if (rects.size() == 2) {
        OA_CHECK(same_rect(rects[0], {257, 167, 58, 28}));
        OA_CHECK(same_rect(rects[1], {323, 167, 65, 28}));
    }
}

void question_buttons_fit_their_captions() {
    // A measure wider than the estimate widens a button to its caption and
    // two spaces either side, as Settings sizes its buttons: the eleven
    // characters of ЗАВАНТАЖИТИ are 99 points, and BACK keeps the least
    // width, twice the control height. At the estimate, 77 points, it was 93.
    const kit::Question load = question_of({"BACK", "ЗАВАНТАЖИТИ"});
    const auto measured = kit::question_button_rects(load, 200, wide_small);
    OA_CHECK(measured.size() == 2);
    if (measured.size() == 2) {
        OA_CHECK(same_rect(measured[0], {209, 167, 56, 28}));
        OA_CHECK(same_rect(measured[1], {273, 167, 115, 28}));
    }
    const auto estimated = kit::question_button_rects(load, 200);
    OA_CHECK(estimated.size() == 2);
    if (estimated.size() == 2) {
        OA_CHECK(same_rect(estimated[0], {231, 167, 56, 28}));
        OA_CHECK(same_rect(estimated[1], {295, 167, 93, 28}));
    }
    // place_question places them with its regular measure, in the middle of
    // the footer under its text.
    const kit::PlacedQuestion placed = kit::place_question(load, wide_small, kit::estimated_width);
    OA_CHECK(placed.buttons.size() == 2);
    if (placed.buttons.size() == 2) {
        OA_CHECK(placed.buttons[1].x == 273 && placed.buttons[1].width == 115);
        OA_CHECK(placed.buttons[1].y == placed.footer_rule + 1 + (36 - 28) / 2);
    }

    // A row a little wider than the room between the paddings, 376 points at
    // Compact, is narrowed from its widest buttons, which keep a space either
    // side of their words.
    const kit::Question tight_row = question_of({"CANCEL", "REPLACE THE MOD", "INSTALL BESIDE"});
    const auto narrowed = kit::question_button_rects(tight_row, 200, wide_small);
    OA_CHECK(narrowed.size() == 3);
    if (narrowed.size() == 3) {
        OA_CHECK(narrowed[0].y == 167 && narrowed[1].y == 167 && narrowed[2].y == 167);
        OA_CHECK(narrowed[0].x == 12 && narrowed[2].x + narrowed[2].width == 388);
        OA_CHECK(narrowed[1].width >= wide_small("REPLACE THE MOD") + 2 * 4);
        OA_CHECK(narrowed[1].width < wide_small("REPLACE THE MOD") + 4 * 4);
    }

    // Captions that one row would cut keep their widths, and those that do
    // not fit beside the last button stand in a row above it. The window is
    // taller by that row, and its text does not move.
    const kit::Question wide_row =
        question_of({"CANCEL", "INSTALL BESIDE THE ONE THERE", "REPLACE THE ONE THERE"});
    const auto stacked = kit::question_button_rects(wide_row, 200, wide_small);
    OA_CHECK(stacked.size() == 3);
    if (stacked.size() == 3) {
        OA_CHECK(same_rect(stacked[0], {42, 135, 70, 28}));
        OA_CHECK(same_rect(stacked[1], {120, 135, 268, 28}));
        OA_CHECK(same_rect(stacked[2], {183, 167, 205, 28}));
    }
    kit::Question one_row = wide_row;
    one_row.buttons = question_of({"CANCEL", "REPLACE"}).buttons;
    const kit::PlacedQuestion shorter = kit::place_question(one_row, wide_small, wide_small);
    const kit::PlacedQuestion taller = kit::place_question(wide_row, wide_small, wide_small);
    OA_CHECK(taller.footer_rule == shorter.footer_rule);
    OA_CHECK(taller.height == shorter.height + 32);
    OA_CHECK(taller.buttons[0].y == taller.footer_rule + 1 + (36 - 28) / 2);

    // A quiet first button that finds no room beside the others keeps the
    // left end of the row above them.
    kit::Question quiet = question_of({"SKIP THIS VERSION", "LATER", "OPEN THE DOWNLOAD PAGE"});
    quiet.buttons[0].quiet = true;
    const auto offered = kit::question_button_rects(quiet, 200, wide_small);
    OA_CHECK(offered.size() == 3);
    if (offered.size() == 3) {
        OA_CHECK(offered[0].x == 12 && offered[0].y == 135);
        OA_CHECK(offered[0].width == wide_small("SKIP THIS VERSION") + 4 * 4);
        OA_CHECK(offered[1].y == 167 && offered[2].y == 167);
        OA_CHECK(offered[1].x + offered[1].width + 8 == offered[2].x);
        OA_CHECK(offered[2].width == wide_small("OPEN THE DOWNLOAD PAGE") + 4 * 4);
    }

    // In fonts wider than the estimate the display list's buttons, the
    // placement's and the presses agree: a press on the part of REPLACE
    // the estimate leaves out takes it only when the fonts are given; at
    // the estimate that point is CANCEL's.
    const kit::Fonts wide = block_fonts(10);
    kit::Question question = question_of({"CANCEL", "REPLACE"});
    const int32_t height = kit::place_question(question, &wide).height;
    const auto in_fonts = kit::question_button_rects(question, height, &wide);
    OA_CHECK(in_fonts.size() == 2);
    if (in_fonts.size() != 2)
        return;
    OA_CHECK(
        in_fonts[1].width ==
        kit::text_width(wide, kit::FontRole::regular, "REPLACE") + 4 * kit::compact_metrics.space
    );
    OA_CHECK(in_fonts[1].width > kit::question_button_rects(question, height)[1].width);
    const kit::PlacedQuestion placed_in_fonts = kit::place_question(question, &wide);
    const kit::DisplayList list = kit::question_list(question, &wide);
    OA_CHECK(placed_in_fonts.buttons.size() == 2 && list.controls.size() >= 2);
    if (placed_in_fonts.buttons.size() == 2 && list.controls.size() >= 2) {
        OA_CHECK(same_rect(placed_in_fonts.buttons[1], in_fonts[1]));
        OA_CHECK(same_rect(list.controls[1].rect, in_fonts[1]));
        OA_CHECK(same_rect(list.controls[0].rect, in_fonts[0]));
    }
    const kit::Point left_part{in_fonts[1].x + 2, in_fonts[1].y + 2};
    kit::Question at_estimate = question;
    std::ignore = kit::question_pointer_down(at_estimate, left_part, height);
    OA_CHECK(at_estimate.hovered == 0);
    OA_CHECK(
        kit::question_pointer_down(question, left_part, height, &wide).action ==
        kit::QuestionAction::redraw
    );
    const kit::QuestionAnswer answered =
        kit::question_pointer_up(question, left_part, height, &wide);
    OA_CHECK(answered.action == kit::QuestionAction::answered && answered.button == 1);
    // The first move hides the ring and leaves the marked button taking the
    // keys. The hover was already on that button, so only the ring changes.
    OA_CHECK(
        kit::question_pointer_move(question, left_part, height, &wide).action ==
        kit::QuestionAction::redraw
    );
    OA_CHECK(question.hovered == 1 && question.focus_shown && question.pointer_hid_ring);
    OA_CHECK(
        kit::question_pointer_move(question, left_part, height, &wide).action ==
        kit::QuestionAction::none
    );
    const kit::Point under{left_part.x, in_fonts[1].y + in_fonts[1].height + 3};
    OA_CHECK(
        kit::question_finger_down(question, under, height, 6, &wide).action ==
        kit::QuestionAction::redraw
    );
    const kit::QuestionAnswer tapped = kit::question_pointer_up(question, under, height, &wide);
    OA_CHECK(tapped.action == kit::QuestionAction::answered && tapped.button == 1);
}

// --- Display lists -------------------------------------------------------

void check_control(
    const kit::DisplayList& list,
    std::size_t index,
    kit::ControlId id,
    std::string_view name,
    std::string_view text
) {
    OA_CHECK(index < list.controls.size());
    if (index >= list.controls.size())
        return;
    const kit::Control& control = list.controls[index];
    OA_CHECK(control.id == id);
    OA_CHECK(control.name == name);
    OA_CHECK(control.kind == kit::ControlKind::button);
    OA_CHECK(control.enabled);
    OA_CHECK(control.focusable);
    OA_CHECK(!control.steps);
    OA_CHECK(control.text == text);
}

/// Checks a list's text control: its number, name and kind, that no press
/// reaches it, that it lies over every line of the text, and its text.
///
/// @param list the list
/// @param index the control's place among the list's controls
/// @param name its name
/// @param text its text, one line each
void check_body(
    const kit::DisplayList& list, std::size_t index, std::string_view name, std::string_view text
) {
    OA_CHECK(index < list.controls.size());
    if (index >= list.controls.size())
        return;
    const kit::Control& body = list.controls[index];
    OA_CHECK(body.id == kit::notice_body);
    OA_CHECK(body.name == name);
    OA_CHECK(body.kind == kit::ControlKind::area);
    OA_CHECK(!body.enabled && !body.focusable && !body.steps);
    OA_CHECK(body.text == text);
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::text)
            OA_CHECK(kit::wholly_in(item.rect, body.rect));
    for (const kit::ControlId stop : list.tab_order)
        OA_CHECK(stop != kit::notice_body);
}

void lists_name_their_buttons() {
    // A notice: OK tested first, the open button second, Tab left to right,
    // and its text last.
    const kit::DisplayList notice = kit::notice_list(moved_notice(), nullptr);
    OA_CHECK(notice.controls.size() == 3);
    check_control(notice, 0, kit::notice_ok, "notice.ok", "OK");
    check_control(notice, 1, kit::notice_open, "notice.open", "OPEN FOLDER");
    check_body(
        notice,
        2,
        "notice.body",
        std::string(
            "SAVED GAMES MOVED\n3 saved games moved to:\n/home/player/Documents/Open "
            "Annihilation/Saves\nScreenshots, films and mods now go in the same Open Annihilation "
            "folder."
        )
    );
    OA_CHECK((notice.tab_order == std::vector<kit::ControlId>{kit::notice_open, kit::notice_ok}));
    OA_CHECK(kit::name_problem(notice).empty());
    if (notice.controls.size() == 3) {
        OA_CHECK(same_rect(notice.controls[0].rect, {336, 124, 52, 17}));
        OA_CHECK(same_rect(notice.controls[1].rect, {235, 124, 96, 17}));
    }
    // A failure is the text's last line.
    const kit::DisplayList failed = kit::notice_list(long_notice(), nullptr);
    OA_CHECK(failed.controls.size() == 3);
    if (failed.controls.size() == 3) {
        const std::string& text = failed.controls[2].text;
        const std::string_view last = "\nThe folder could not be opened.";
        OA_CHECK(text.size() > last.size() && text.substr(text.size() - last.size()) == last);
    }

    // A question whose buttons have ids, and one whose buttons have none.
    kit::Question named = question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"});
    named.buttons[0].id = "cancel";
    named.buttons[1].id = "alongside";
    named.buttons[2].id = "replace";
    const kit::DisplayList with_ids = kit::question_list(named, nullptr);
    OA_CHECK(with_ids.controls.size() == 4);
    check_control(with_ids, 0, 0, "prompt.cancel", "CANCEL");
    check_control(with_ids, 1, 1, "prompt.alongside", "INSTALL ALONGSIDE");
    check_control(with_ids, 2, 2, "prompt.replace", "REPLACE");
    const std::string question_text = std::string(
        "UPDATE MOD\nExample Mod 1.0, revision 1, is installed.\n/Users/someone/Documents/Open "
        "Annihilation/Mods/example-mod"
    );
    check_body(with_ids, 3, "prompt.body", question_text);
    OA_CHECK((with_ids.tab_order == std::vector<kit::ControlId>{0, 1, 2}));
    OA_CHECK(kit::name_problem(with_ids).empty());

    const kit::DisplayList without =
        kit::question_list(question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"}), nullptr);
    check_control(without, 0, 0, "prompt.button-1", "CANCEL");
    check_control(without, 1, 1, "prompt.button-2", "INSTALL ALONGSIDE");
    check_control(without, 2, 2, "prompt.button-3", "REPLACE");
    check_body(without, 3, "prompt.body", question_text);
    OA_CHECK((without.tab_order == std::vector<kit::ControlId>{0, 1, 2}));
    OA_CHECK(kit::name_problem(without).empty());

    // An id that is no such word is named by its place; a fourth button has
    // no control.
    kit::Question four = four_question();
    four.buttons[0].id = "Later!";
    four.buttons[1].id = "cancel";
    const kit::DisplayList mixed = kit::question_list(four, nullptr);
    OA_CHECK(mixed.controls.size() == 4);
    check_control(mixed, 0, 0, "prompt.button-1", "LATER");
    check_control(mixed, 1, 1, "prompt.cancel", "CANCEL");
    check_control(mixed, 2, 2, "prompt.button-3", "A VERY LONG CAPTION FOR A BUTTON");
    OA_CHECK(kit::name_problem(mixed).empty());
}

void a_word_of_their_own_names_them() {
    // The missing-language question gives its own word, which starts every
    // name, its buttons' with ids and without.
    kit::Question asked = question_of({"LATER", "DOWNLOAD"});
    asked.word = "language-notice";
    asked.buttons[1].id = "download";
    OA_CHECK(kit::question_word_of(asked) == "language-notice");
    const kit::DisplayList question = kit::question_list(asked, nullptr);
    OA_CHECK(question.controls.size() == 3);
    check_control(question, 0, 0, "language-notice.button-1", "LATER");
    check_control(question, 1, 1, "language-notice.download", "DOWNLOAD");
    if (question.controls.size() == 3)
        OA_CHECK(question.controls[2].name == "language-notice.body");
    OA_CHECK(kit::name_problem(question).empty());

    kit::Notice told = short_notice();
    told.word = "language-notice";
    OA_CHECK(kit::notice_word_of(told) == "language-notice");
    const kit::DisplayList notice = kit::notice_list(told, nullptr);
    check_control(notice, 0, kit::notice_ok, "language-notice.ok", "OK");
    check_control(notice, 1, kit::notice_open, "language-notice.open", "Open folder");
    check_body(notice, 2, "language-notice.body", "SAVED\nThe game was saved.");

    // A word that is not one word of a-z, 0-9 and hyphens gives way to the
    // kind's own.
    told.word = "Language Notice";
    OA_CHECK(kit::notice_word_of(told) == kit::notice_word);
    OA_CHECK(kit::notice_list(told, nullptr).controls[0].name == "notice.ok");
    asked.word = "";
    OA_CHECK(kit::question_word_of(asked) == kit::question_word);
    OA_CHECK(kit::question_list(asked, nullptr).controls[1].name == "prompt.download");
}

/// Returns a list without its text control.
///
/// @param list the list
/// @return the list, its controls but notice_body
kit::DisplayList without_body(kit::DisplayList list) {
    std::erase_if(list.controls, [](const kit::Control& control) {
        return control.id == kit::notice_body;
    });
    return list;
}

void the_text_control_takes_no_press() {
    // At every point of the box and round it, a press and a finger find what
    // they found without the text's control.
    const std::vector<kit::DisplayList> lists{
        kit::notice_list(short_notice(), nullptr),
        kit::notice_list(moved_notice(), nullptr),
        kit::question_list(question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"}), nullptr),
        kit::question_list(progress_question(), nullptr),
    };
    for (const kit::DisplayList& list : lists) {
        const kit::DisplayList bare = without_body(list);
        OA_CHECK(bare.controls.size() + 1 == list.controls.size());
        for (int32_t y = -10; y < 200; y += 3)
            for (int32_t x = -10; x < kit::notice_width + 10; x += 3) {
                OA_CHECK(kit::hit(list, {x, y}) == kit::hit(bare, {x, y}));
                for (const int32_t within : {6, 22}) {
                    const kit::Reached reached = kit::reach(list, {x, y}, within);
                    const kit::Reached bare_reached = kit::reach(bare, {x, y}, within);
                    OA_CHECK(reached.control == bare_reached.control);
                    OA_CHECK(
                        reached.at.x == bare_reached.at.x && reached.at.y == bare_reached.at.y
                    );
                }
            }
    }
}

void lists_draw_in_order() {
    using kit::Role;
    kit::Notice notice = short_notice();
    notice.marked = kit::notice_open;
    std::vector<Role> roles;
    for (const kit::Item& item : kit::notice_list(notice, nullptr).items)
        roles.push_back(item.role);
    OA_CHECK(
        (roles == std::vector<Role>{
                      Role::fill,
                      Role::header,
                      Role::text,
                      Role::footer_band,
                      Role::button,
                      Role::focus_ring,
                      Role::button,
                      Role::bevel,
                  })
    );

    roles.clear();
    for (const kit::Item& item : kit::question_list(progress_question(), nullptr).items)
        roles.push_back(item.role);
    OA_CHECK(
        (roles == std::vector<Role>{
                      Role::fill,
                      Role::header,
                      Role::text,
                      Role::text,
                      Role::text,
                      Role::footer_band,
                      Role::fill,
                      Role::progress,
                      Role::button,
                      Role::focus_ring,
                      Role::bevel,
                  })
    );
}

// --- A finger's reach ------------------------------------------------------

/// Where the settings dialog's finger press landed.
struct Landing {
    kit::Point finger{};
    int32_t reach{};
    kit::ControlId control{kit::no_control};
    kit::Point at{};
};

void check_landings(
    const kit::DisplayList& list,
    const std::vector<Landing>& landings,
    const auto& press_with_finger
) {
    for (const Landing& landing : landings) {
        const kit::Reached reached = kit::reach(list, landing.finger, landing.reach);
        OA_CHECK(reached.control == landing.control);
        OA_CHECK(reached.at.x == landing.at.x && reached.at.y == landing.at.y);
        // The model's own finger press holds the same button, shifted as far.
        const auto [pressed, shift] = press_with_finger(landing);
        OA_CHECK(pressed == landing.control);
        OA_CHECK(shift.x == landing.at.x - landing.finger.x);
        OA_CHECK(shift.y == landing.at.y - landing.finger.y);
    }
}

struct Press {
    kit::ControlId pressed{};
    kit::Point shift{};
};

void a_finger_lands_as_before() {
    // The short notice at the estimated widths: 150 high, OK at 336, 124 and
    // the open button at 235, 124. OK is tried first: from the gap three
    // columns from each, the finger takes OK.
    const kit::Notice notice = short_notice();
    check_landings(
        kit::notice_list(notice, nullptr),
        {
            {{360, 132}, 6, kit::notice_ok, {360, 132}},
            {{360, 144}, 6, kit::notice_ok, {360, 140}},
            {{333, 132}, 6, kit::notice_ok, {336, 132}},
            {{332, 132}, 6, kit::notice_open, {330, 132}},
            {{231, 121}, 6, kit::notice_open, {235, 124}},
            {{231, 121}, 4, kit::no_control, {231, 121}},
            {{300, 162}, 22, kit::notice_open, {300, 140}},
            {{5, 5}, 22, kit::no_control, {5, 5}},
            {{360, 144}, 0, kit::no_control, {360, 144}},
        },
        [&notice](const Landing& landing) {
            kit::Notice pressed = notice;
            static_cast<void>(kit::notice_finger_down(pressed, landing.finger, 150, landing.reach));
            return Press{pressed.pressed, {pressed.finger_shift_x, pressed.finger_shift_y}};
        }
    );

    // Two buttons, the nearer taken: from the gap four columns from CANCEL
    // and five from REPLACE, CANCEL; three from REPLACE, REPLACE; a row
    // further from REPLACE than its reach, nothing.
    // The word-sized box is 136 high and its buttons are the class's control
    // height, so a press is tried where those buttons are drawn: CANCEL at
    // 257, 103 and REPLACE at 323, 103, each 28 high. The finger press uses
    // that same height.
    const kit::Question two = question_of({"CANCEL", "REPLACE"});
    const auto press_question = [](const kit::Question& question) {
        const int32_t height = kit::place_question(question, nullptr).height;
        return [question, height](const Landing& landing) {
            kit::Question pressed = question;
            static_cast<void>(
                kit::question_finger_down(pressed, landing.finger, height, landing.reach)
            );
            return Press{pressed.pressed, {pressed.finger_shift_x, pressed.finger_shift_y}};
        };
    };
    check_landings(
        kit::question_list(two, nullptr),
        {
            {{333, 120}, 6, 1, {333, 120}},
            {{318, 120}, 6, 0, {314, 120}},
            {{320, 120}, 6, 1, {323, 120}},
            {{333, 136}, 6, 1, {333, 130}},
            {{333, 137}, 6, kit::no_control, {333, 137}},
            {{333, 138}, 6, kit::no_control, {333, 138}},
            {{253, 99}, 6, 0, {257, 103}},
        },
        press_question(two)
    );

    // Three buttons, on the same box: from the gaps, a column nearer the
    // left one, the left one.
    const kit::Question three = question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"});
    check_landings(
        kit::question_list(three, nullptr),
        {
            {{203, 135}, 22, 1, {203, 130}},
            {{318, 120}, 6, 1, {314, 120}},
            {{175, 100}, 6, 0, {171, 103}},
            {{5, 5}, 22, kit::no_control, {5, 5}},
        },
        press_question(three)
    );
}

// --- Pointer and keys --------------------------------------------------------

void the_pointer_presses_buttons() {
    // A notice: a press on the open button released on it asks for the
    // folder; on OK, it closes; released elsewhere, it only redraws.
    kit::Notice notice = short_notice();
    OA_CHECK(kit::notice_pointer_move(notice, {240, 130}, 150) == kit::NoticeAction::redraw);
    OA_CHECK(notice.hovered == kit::notice_open);
    OA_CHECK(kit::notice_pointer_move(notice, {241, 130}, 150) == kit::NoticeAction::none);
    OA_CHECK(kit::notice_pointer_down(notice, {240, 130}, 150) == kit::NoticeAction::redraw);
    OA_CHECK(notice.pressed == kit::notice_open);
    OA_CHECK(kit::notice_pointer_up(notice, {240, 130}, 150) == kit::NoticeAction::open_folder);
    OA_CHECK(notice.pressed == kit::no_control);
    OA_CHECK(kit::notice_pointer_down(notice, {340, 130}, 150) == kit::NoticeAction::redraw);
    OA_CHECK(kit::notice_pointer_up(notice, {340, 130}, 150) == kit::NoticeAction::closed);
    OA_CHECK(kit::notice_pointer_down(notice, {340, 130}, 150) == kit::NoticeAction::redraw);
    OA_CHECK(kit::notice_pointer_up(notice, {240, 130}, 150) == kit::NoticeAction::redraw);
    OA_CHECK(kit::notice_pointer_down(notice, {5, 5}, 150) == kit::NoticeAction::none);
    OA_CHECK(kit::notice_pointer_up(notice, {5, 5}, 150) == kit::NoticeAction::none);
    // A finger three rows under OK takes it; its release where it landed
    // closes the notice, and a move there keeps OK lit.
    OA_CHECK(kit::notice_finger_down(notice, {360, 144}, 150, 6) == kit::NoticeAction::redraw);
    OA_CHECK(kit::notice_pointer_move(notice, {360, 144}, 150) == kit::NoticeAction::none);
    OA_CHECK(notice.hovered == kit::notice_ok);
    OA_CHECK(kit::notice_pointer_up(notice, {360, 144}, 150) == kit::NoticeAction::closed);
    OA_CHECK(notice.finger_shift_x == 0 && notice.finger_shift_y == 0);

    // A question answers the button a release lands on.
    kit::Question question = question_of({"CANCEL", "REPLACE"});
    OA_CHECK(
        kit::question_pointer_down(question, {330, 130}, 150).action == kit::QuestionAction::redraw
    );
    const kit::QuestionAnswer answered = kit::question_pointer_up(question, {330, 130}, 150);
    OA_CHECK(answered.action == kit::QuestionAction::answered && answered.button == 1);
    OA_CHECK(
        kit::question_pointer_down(question, {265, 130}, 150).action == kit::QuestionAction::redraw
    );
    OA_CHECK(
        kit::question_pointer_up(question, {330, 130}, 150).action == kit::QuestionAction::redraw
    );
    OA_CHECK(
        kit::question_pointer_move(question, {265, 130}, 150).action == kit::QuestionAction::redraw
    );
    OA_CHECK(question.hovered == 0);
    OA_CHECK(kit::question_pointer_down(question, {5, 5}, 150).action == kit::QuestionAction::none);
    OA_CHECK(
        kit::question_finger_down(question, {333, 146}, 150, 6).action ==
        kit::QuestionAction::redraw
    );
    const kit::QuestionAnswer tapped = kit::question_pointer_up(question, {333, 146}, 150);
    OA_CHECK(tapped.action == kit::QuestionAction::answered && tapped.button == 1);
}

/// Every key the kit names, in order.
constexpr std::array<kit::Key, 15> every_key{
    kit::Key::enter,
    kit::Key::escape,
    kit::Key::up,
    kit::Key::down,
    kit::Key::left,
    kit::Key::right,
    kit::Key::space,
    kit::Key::tab,
    kit::Key::back_tab,
    kit::Key::page_up,
    kit::Key::page_down,
    kit::Key::home,
    kit::Key::end,
    kit::Key::yes,
    kit::Key::no,
};

/// The keys a notice and a question do nothing with: the editing keys a
/// text field takes, and the information key.
constexpr std::array<kit::Key, 3> ignored_keys{
    kit::Key::backspace, kit::Key::delete_forward, kit::Key::info
};

void every_key_on_a_notice() {
    using kit::NoticeAction;

    // What each key does from OK marked, and the mark after it; then from the
    // open button marked.
    struct Expected {
        NoticeAction action;
        kit::ControlId marked;
    };

    const std::array<Expected, 15> from_ok{{
        {NoticeAction::closed, kit::notice_ok},   // enter
        {NoticeAction::closed, kit::notice_ok},   // escape
        {NoticeAction::redraw, kit::notice_open}, // up
        {NoticeAction::redraw, kit::notice_open}, // down
        {NoticeAction::redraw, kit::notice_open}, // left
        {NoticeAction::redraw, kit::notice_open}, // right
        {NoticeAction::closed, kit::notice_ok},   // space
        {NoticeAction::redraw, kit::notice_open}, // tab
        {NoticeAction::redraw, kit::notice_open}, // back tab
        {NoticeAction::none, kit::notice_ok},     // page up
        {NoticeAction::none, kit::notice_ok},     // page down
        {NoticeAction::none, kit::notice_ok},     // home
        {NoticeAction::none, kit::notice_ok},     // end
        {NoticeAction::none, kit::notice_ok},     // yes
        {NoticeAction::none, kit::notice_ok},     // no
    }};
    const std::array<Expected, 15> from_open{{
        {NoticeAction::closed, kit::notice_open},      // enter
        {NoticeAction::closed, kit::notice_open},      // escape
        {NoticeAction::redraw, kit::notice_ok},        // up
        {NoticeAction::redraw, kit::notice_ok},        // down
        {NoticeAction::redraw, kit::notice_ok},        // left
        {NoticeAction::redraw, kit::notice_ok},        // right
        {NoticeAction::open_folder, kit::notice_open}, // space
        {NoticeAction::redraw, kit::notice_ok},        // tab
        {NoticeAction::redraw, kit::notice_ok},        // back tab
        {NoticeAction::none, kit::notice_open},        // page up
        {NoticeAction::none, kit::notice_open},        // page down
        {NoticeAction::none, kit::notice_open},        // home
        {NoticeAction::none, kit::notice_open},        // end
        {NoticeAction::none, kit::notice_open},        // yes
        {NoticeAction::none, kit::notice_open},        // no
    }};
    for (std::size_t index = 0; index < every_key.size(); ++index) {
        kit::Notice on_ok = short_notice();
        OA_CHECK(kit::notice_key(on_ok, every_key[index]) == from_ok[index].action);
        OA_CHECK(on_ok.marked == from_ok[index].marked);
        kit::Notice on_open = short_notice();
        on_open.marked = kit::notice_open;
        OA_CHECK(kit::notice_key(on_open, every_key[index]) == from_open[index].action);
        OA_CHECK(on_open.marked == from_open[index].marked);
    }
    // The editing keys and the information key do nothing, from either mark.
    for (const kit::Key key : ignored_keys)
        for (const kit::ControlId mark : {kit::notice_ok, kit::notice_open}) {
            kit::Notice notice = short_notice();
            notice.marked = mark;
            OA_CHECK(kit::notice_key(notice, key) == NoticeAction::none);
            OA_CHECK(notice.marked == mark);
        }
}

void a_notice_with_no_open_caption_offers_ok_alone() {
    kit::Notice folder = short_notice();
    const kit::PlacedNotice with_open = kit::place_notice(folder, nullptr);
    OA_CHECK(with_open.open_button.width > 0 && with_open.open_button.height > 0);
    const kit::DisplayList folder_list = kit::notice_list(folder, nullptr);
    OA_CHECK(folder_list.controls.size() == 3);
    check_control(folder_list, 1, kit::notice_open, "notice.open", "Open folder");

    kit::Notice told = short_notice();
    told.open_caption.clear();
    told.word = "updated-notice";
    const kit::PlacedNotice placed = kit::place_notice(told, nullptr);
    OA_CHECK(placed.open_button.width == 0 && placed.open_button.height == 0);
    OA_CHECK(same_rect(placed.ok_button, with_open.ok_button));
    const kit::DisplayList list = kit::notice_list(told, nullptr);
    OA_CHECK(list.controls.size() == 2);
    check_control(list, 0, kit::notice_ok, "updated-notice.ok", "OK");
    check_body(list, 1, "updated-notice.body", "SAVED\nThe game was saved.");
    OA_CHECK((list.tab_order == std::vector<kit::ControlId>{kit::notice_ok}));
    for (const kit::Control& control : list.controls)
        OA_CHECK(control.name.find(".open") == std::string::npos);
    int32_t buttons = 0;
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::button)
            ++buttons;
    OA_CHECK(buttons == 1);

    const kit::Point on_open{
        with_open.open_button.x + with_open.open_button.width / 2,
        with_open.open_button.y + with_open.open_button.height / 2,
    };
    OA_CHECK(kit::notice_pointer_down(told, on_open, placed.height) == kit::NoticeAction::none);
    OA_CHECK(told.pressed == kit::no_control);
    OA_CHECK(kit::notice_pointer_up(told, on_open, placed.height) == kit::NoticeAction::none);

    for (const kit::Key key : every_key) {
        kit::Notice keyed = told;
        keyed.marked = kit::notice_open;
        const kit::NoticeAction action = kit::notice_key(keyed, key);
        OA_CHECK(keyed.marked == kit::notice_ok);
        if (key == kit::Key::enter || key == kit::Key::escape || key == kit::Key::space)
            OA_CHECK(action == kit::NoticeAction::closed);
        else
            OA_CHECK(action == kit::NoticeAction::none);
    }
}

void notes_keep_a_line_each() {
    const std::array<std::string, 3> lines{
        "New in 9.9.9:",
        "• Wider bars",
        "• A second English line",
    };
    const std::string notes = lines[0] + "\n" + lines[1] + "\n" + lines[2];
    const int32_t width = kit::compact_metrics.notice_width - 2 * kit::compact_metrics.padding;
    kit::Notice notice;
    notice.open_caption.clear();
    notice.paragraphs.push_back({notes, false});
    const kit::PlacedNotice placed = kit::place_notice(notice, nullptr);
    OA_CHECK(placed.lines.size() == 3);
    for (int32_t index = 0; index < 3; ++index) {
        OA_CHECK(
            placed.lines[static_cast<std::size_t>(index)].text ==
            lines[static_cast<std::size_t>(index)]
        );
        OA_CHECK(same_rect(
            placed.lines[static_cast<std::size_t>(index)].rect,
            {kit::compact_metrics.padding,
             kit::compact_metrics.text_top + kit::compact_metrics.small_line * index,
             width,
             kit::compact_metrics.small_line}
        ));
    }

    kit::Question question = question_of({"LATER"});
    question.paragraphs = {{notes, false}};
    const kit::PlacedQuestion asked = kit::place_question(question, nullptr);
    OA_CHECK(asked.lines.size() == 3);
    for (std::size_t index = 0; index < lines.size(); ++index)
        OA_CHECK(asked.lines[index].text == lines[index]);
}

void every_key_on_a_question() {
    using kit::QuestionAction;

    struct Expected {
        QuestionAction action;
        int32_t button;
        kit::ControlId marked;
    };

    const auto check = [](kit::Question question, const std::array<Expected, 15>& expected) {
        const kit::Question start = question;
        for (std::size_t index = 0; index < every_key.size(); ++index) {
            question = start;
            const kit::QuestionAnswer answer = kit::question_key(question, every_key[index]);
            OA_CHECK(answer.action == expected[index].action);
            OA_CHECK(answer.button == expected[index].button);
            OA_CHECK(question.marked == expected[index].marked);
        }
    };
    // One button: every answer is that one, and the arrows change nothing.
    check(
        question_of({"OK"}),
        {{
            {QuestionAction::answered, 0, 0}, // enter
            {QuestionAction::answered, 0, 0}, // escape
            {QuestionAction::none, -1, 0},    // up
            {QuestionAction::none, -1, 0},    // down
            {QuestionAction::none, -1, 0},    // left
            {QuestionAction::none, -1, 0},    // right
            {QuestionAction::answered, 0, 0}, // space
            {QuestionAction::none, -1, 0},    // tab
            {QuestionAction::none, -1, 0},    // back tab
            {QuestionAction::none, -1, 0},    // page up
            {QuestionAction::none, -1, 0},    // page down
            {QuestionAction::none, -1, 0},    // home
            {QuestionAction::none, -1, 0},    // end
            {QuestionAction::answered, 0, 0}, // yes
            {QuestionAction::answered, 0, 0}, // no
        }}
    );
    // Two buttons, the second marked: the mark goes round.
    check(
        question_of({"CANCEL", "REPLACE"}),
        {{
            {QuestionAction::answered, 1, 1}, // enter
            {QuestionAction::answered, 0, 1}, // escape
            {QuestionAction::redraw, -1, 0},  // up
            {QuestionAction::redraw, -1, 0},  // down
            {QuestionAction::redraw, -1, 0},  // left
            {QuestionAction::redraw, -1, 0},  // right
            {QuestionAction::answered, 1, 1}, // space
            {QuestionAction::redraw, -1, 0},  // tab
            {QuestionAction::redraw, -1, 0},  // back tab
            {QuestionAction::none, -1, 1},    // page up
            {QuestionAction::none, -1, 1},    // page down
            {QuestionAction::none, -1, 1},    // home
            {QuestionAction::none, -1, 1},    // end
            {QuestionAction::answered, 1, 1}, // yes
            {QuestionAction::answered, 0, 1}, // no
        }}
    );
    // Three buttons, the middle one marked.
    kit::Question three = question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"});
    three.marked = 1;
    check(
        three,
        {{
            {QuestionAction::answered, 1, 1}, // enter
            {QuestionAction::answered, 0, 1}, // escape
            {QuestionAction::redraw, -1, 0},  // up
            {QuestionAction::redraw, -1, 2},  // down
            {QuestionAction::redraw, -1, 0},  // left
            {QuestionAction::redraw, -1, 2},  // right
            {QuestionAction::answered, 1, 1}, // space
            {QuestionAction::redraw, -1, 2},  // tab
            {QuestionAction::redraw, -1, 0},  // back tab
            {QuestionAction::none, -1, 1},    // page up
            {QuestionAction::none, -1, 1},    // page down
            {QuestionAction::none, -1, 1},    // home
            {QuestionAction::none, -1, 1},    // end
            {QuestionAction::answered, 2, 1}, // yes
            {QuestionAction::answered, 0, 1}, // no
        }}
    );
    // Three buttons, the last marked: Right and Tab go round to the first.
    three.marked = 2;
    kit::Question last = three;
    OA_CHECK(kit::question_key(last, kit::Key::right).action == QuestionAction::redraw);
    OA_CHECK(last.marked == 0);
    OA_CHECK(kit::question_key(last, kit::Key::back_tab).action == QuestionAction::redraw);
    OA_CHECK(last.marked == 2);
    // No buttons: no key does anything.
    for (const kit::Key key : every_key) {
        kit::Question none{};
        OA_CHECK(kit::question_key(none, key).action == QuestionAction::none);
    }
    // The editing keys and the information key do nothing on one, two or
    // three buttons.
    for (const kit::Key key : ignored_keys)
        for (const kit::Question& start :
             {question_of({"OK"}),
              question_of({"CANCEL", "REPLACE"}),
              question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"})}) {
            kit::Question question = start;
            const kit::QuestionAnswer answer = kit::question_key(question, key);
            OA_CHECK(answer.action == QuestionAction::none && answer.button == -1);
            OA_CHECK(question.marked == start.marked);
        }
}

// --- Drawing -------------------------------------------------------------

/// Shows a few of the moved notice's words in other words, as a language's
/// look-up would.
std::string_view other_words(std::string_view text) {
    if (text == "SAVED GAMES MOVED")
        return "MOVED";
    if (text == "OK")
        return "YES";
    if (text == "OPEN FOLDER")
        return "OPEN IT";
    if (text == "3 saved games moved to:")
        return "Three went to:";
    return text;
}

void paint_draws_what_draw_notice_draws() {
    std::vector<kit::Notice> notices{
        short_notice(), moved_notice(), long_notice(), wide_notice(), cut_notice(), {}
    };
    kit::Notice marked = moved_notice();
    marked.marked = kit::notice_open;
    marked.hovered = kit::notice_ok;
    marked.pressed = kit::notice_open;
    notices.push_back(marked);
    marked.hovered = kit::notice_open;
    marked.failure = "It could not be opened.";
    notices.push_back(marked);
    for (const kit::LookUp& look_up : {kit::LookUp{}, kit::LookUp{other_words}})
        for (const kit::Notice& notice : notices)
            for (const int32_t scale : {1, 2}) {
                const int32_t height = kit::place_notice(notice, &fonts()).height;
                const int32_t width = kit::notice_width * scale + 6;
                const int32_t rows = height * scale + 6;
                renderer::Surface drawn = black(width, rows);
                renderer::Surface painted = black(width, rows);
                const kit::Canvas draw_on{
                    &drawn, {3, 3, scale, {}}, &fonts(), red_icon(), &kit::olive_tones
                };
                const kit::Canvas paint_on{
                    &painted, {3, 3, scale, {}}, &fonts(), red_icon(), &kit::olive_tones
                };
                kit::draw_notice(draw_on, notice, look_up);
                kit::paint(paint_on, kit::notice_list(notice, &fonts(), look_up));
                same(drawn, painted, notice.title.c_str());
            }
    // The look-up shows the words the notice was given in its own words.
    const kit::DisplayList shown =
        kit::notice_list(moved_notice(), &fonts(), kit::LookUp{other_words});
    OA_CHECK(shown.items.size() > 2 && shown.items[1].text == "MOVED");
    OA_CHECK(shown.items.size() > 2 && shown.items[2].text == "Three went to:");
    OA_CHECK(!shown.controls.empty() && shown.controls[0].text == "YES");
    // A notice's OK caption is its own to set.
    kit::Notice other_ok = short_notice();
    other_ok.ok_caption = "CLOSE";
    OA_CHECK(kit::notice_list(other_ok, nullptr).controls[0].text == "CLOSE");
}

/// The header item's words.
///
/// @param list the display list
/// @return the header's text; empty when it has none
std::string header_text(const kit::DisplayList& list) {
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::header)
            return item.text;
    return {};
}

/// The columns kept for a question's title at Compact.
///
/// @return the title rectangle's width
int32_t compact_title_room() {
    const int32_t box = kit::metrics_of(kit::SizeClass::compact).notice_width;
    const int32_t title_left =
        kit::notice_mark.x + kit::notice_mark.width + kit::compact_metrics.header_gap;
    return box - kit::compact_metrics.padding - title_left;
}

void a_question_title_is_cut_to_its_header() {
    kit::Question plain = question_of({"OK"});
    plain.title = "Start";
    OA_CHECK(header_text(kit::question_list(plain, &fonts())) == "Start");

    kit::Question wide = question_of({"OK"});
    wide.title = std::string(12, 'W') + " " + std::string(12, 'W') + " " + std::string(12, 'W') +
                 " " + std::string(12, 'W') + " " + std::string(12, 'W');
    const int32_t room = compact_title_room();
    OA_CHECK(
        kit::tracked_width(
            fonts(), kit::FontRole::regular, wide.title, kit::compact_metrics.heading_tracking
        ) > room
    );
    const std::string shown = header_text(kit::question_list(wide, &fonts()));
    OA_CHECK(shown != wide.title);
    OA_CHECK(shown.size() >= kit::ellipsis.size() && shown.ends_with(kit::ellipsis));
    const std::string prefix = shown.substr(0, shown.size() - kit::ellipsis.size());
    OA_CHECK(wide.title.starts_with(prefix));
    OA_CHECK(
        prefix.size() == wide.title.size() ||
        (prefix.size() < wide.title.size() && wide.title[prefix.size()] == ' ')
    );
    // The header records the line after stand-ins. A font that draws the
    // ellipsis as three stops is wider than the ellipsis counted as one.
    const std::string drawn = kit::with_stand_ins(fonts(), kit::FontRole::regular, shown);
    OA_CHECK(
        kit::tracked_width(
            fonts(), kit::FontRole::regular, drawn, kit::compact_metrics.heading_tracking
        ) <= room
    );
    OA_CHECK(header_text(kit::question_list(wide, nullptr)) == wide.title);
}

void paint_draws_what_draw_question_draws() {
    std::vector<kit::Question> questions{
        question_of({"OK"}),
        question_of({"CANCEL", "REPLACE"}),
        question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"}),
        progress_question(),
        bar_cut_question(),
        four_question(),
        kit::Question{},
    };
    kit::Question held = question_of({"CANCEL", "INSTALL ALONGSIDE", "REPLACE"});
    held.hovered = 1;
    held.pressed = 1;
    held.marked = 0;
    held.progress = 1;
    held.failure = "No.";
    questions.push_back(held);
    held.progress = kit::question_progress_whole;
    held.hovered = 2;
    questions.push_back(held);
    kit::Question wide = question_of({"OK"});
    wide.title = std::string(12, 'W') + " " + std::string(12, 'W') + " " + std::string(12, 'W') +
                 " " + std::string(12, 'W') + " " + std::string(12, 'W');
    questions.push_back(wide);
    for (const kit::Question& question : questions)
        for (const int32_t scale : {1, 2}) {
            const int32_t height = kit::place_question(question, &fonts()).height;
            const int32_t width = kit::notice_width * scale + 6;
            const int32_t rows = height * scale + 6;
            renderer::Surface drawn = black(width, rows);
            renderer::Surface painted = black(width, rows);
            const kit::Canvas draw_on{
                &drawn, {3, 3, scale, {}}, &fonts(), red_icon(), &kit::olive_tones
            };
            const kit::Canvas paint_on{
                &painted, {3, 3, scale, {}}, &fonts(), red_icon(), &kit::olive_tones
            };
            kit::draw_question(draw_on, question);
            kit::paint(paint_on, kit::question_list(question, &fonts()));
            same(drawn, painted, question.title.c_str());
        }
}

/// An update question as the update screens ask it: OPEN ANNIHILATION and
/// a second word in the header, a lead, a paragraph and three buttons, the
/// first quiet.
///
/// @param size_class the class it is laid out at
/// @return the question
kit::Question window_question(kit::SizeClass size_class) {
    kit::Question question{};
    question.title = "OPEN ANNIHILATION";
    question.second = "VERSION 0.8.8 AVAILABLE";
    question.lead = "Downloading 0.8.8";
    question.paragraphs.push_back({"You have 0.8.7. The update is 24.5 MB.", false});
    kit::QuestionButton skip{"Skip this version", false, "skip"};
    skip.quiet = true;
    question.buttons = {skip, {"Later", false, "later"}, {"Download update", true, "update"}};
    question.cancel_button = 1;
    question.primary_button = 2;
    question.marked = 2;
    question.size_class = size_class;
    return question;
}

void a_question_reads_as_settings_window() {
    for (const kit::SizeClass size_class :
         {kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large}) {
        const kit::Metrics& sized = kit::metrics_of(size_class);
        const bool compact = size_class == kit::SizeClass::compact;
        const kit::Question question = window_question(size_class);
        const kit::PlacedQuestion placed = kit::place_question(question, &fonts());
        const kit::DisplayList list = kit::question_list(question, &fonts());
        // Settings' header: Compact's band at Compact, Kit 2's window header
        // at Regular and Large, the title then the second word.
        const int32_t band =
            compact ? kit::compact_metrics.header_height : sized.window_header_height;
        const kit::HeaderLook* header = nullptr;
        const kit::Item* lead = nullptr;
        bool footer_filled = false;
        std::vector<const kit::ButtonLook*> buttons;
        for (const kit::Item& item : list.items) {
            if (const auto* look = std::get_if<kit::HeaderLook>(&item.look))
                header = look;
            if (item.role == kit::Role::text && item.text == question.lead)
                lead = &item;
            if (item.role == kit::Role::fill && item.colour == kit::colour::band &&
                item.rect.y == placed.footer_rule + 1 &&
                item.rect.y + item.rect.height == placed.height - kit::compact_metrics.edge)
                footer_filled = true;
            if (const auto* look = std::get_if<kit::ButtonLook>(&item.look))
                buttons.push_back(look);
        }
        OA_CHECK(header != nullptr);
        if (header != nullptr) {
            OA_CHECK(header->title == "OPEN ANNIHILATION");
            OA_CHECK(header->second == "VERSION 0.8.8 AVAILABLE");
            OA_CHECK(header->height == (compact ? 0 : band));
        }
        OA_CHECK(placed.title.height == band);
        // The lead first, in the regular font and the text colour, as far
        // under the header as a notice's text is under its own.
        OA_CHECK(lead != nullptr);
        if (lead != nullptr) {
            OA_CHECK(lead->font == kit::FontRole::regular && lead->colour == kit::colour::text);
            OA_CHECK(
                lead->rect.y ==
                kit::compact_metrics.text_top + band - kit::compact_metrics.header_height
            );
        }
        // The band fills the whole footer, so the buttons stand on it.
        OA_CHECK(footer_filled);
        // Settings' buttons: the control height, the regular font, at least
        // twice as wide as tall, two spaces apart, the main one at the right.
        OA_CHECK(buttons.size() == 3 && placed.buttons.size() == 3);
        for (const kit::ButtonLook* look : buttons)
            OA_CHECK(look->font == kit::FontRole::regular);
        if (placed.buttons.size() == 3) {
            for (const kit::Rect& rect : placed.buttons) {
                OA_CHECK(rect.height == sized.control_height);
                OA_CHECK(rect.width >= 2 * sized.control_height);
                OA_CHECK(rect.y > placed.footer_rule && rect.y + rect.height < placed.height);
            }
            OA_CHECK(
                placed.buttons[2].x - (placed.buttons[1].x + placed.buttons[1].width) ==
                2 * sized.space
            );
            OA_CHECK(placed.buttons[0].x == kit::compact_metrics.padding);
        }
        // The text automation reads starts with both header words and the lead.
        const kit::Control* body = kit::control_of(list, kit::notice_body);
        OA_CHECK(body != nullptr);
        if (body != nullptr)
            OA_CHECK(body->text.starts_with(
                "OPEN ANNIHILATION VERSION 0.8.8 AVAILABLE\nDownloading 0.8.8\nYou have"
            ));
        // Drawn, the footer's last row above the edge is the band's colour.
        const int32_t width = placed.width + 6;
        renderer::Surface drawn = black(width, placed.height + 6);
        const kit::Canvas canvas{&drawn, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones};
        kit::draw_question(canvas, question);
        OA_CHECK(pixel(drawn, 3 + placed.width / 2, 3 + placed.height - 2) == kit::colour::band);
        // Painting its list draws the same pixels.
        renderer::Surface painted = black(width, placed.height + 6);
        const kit::Canvas paint_on{
            &painted, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones
        };
        kit::paint(paint_on, list);
        same(drawn, painted, "window question");
    }
}

/// Returns how many columns of a bar's middle row are filled in a colour.
///
/// @param surface the surface the bar was drawn on
/// @param bar the bar
/// @param fill the fill's colour
/// @return the columns
int32_t filled_columns(
    const renderer::Surface& surface, const kit::Rect& bar, Ink fill = kit::colour::accent
) {
    int32_t filled = 0;
    for (int32_t x = bar.x; x < bar.x + bar.width; ++x)
        if (pixel(surface, x, bar.y + bar.height / 2) == fill)
            ++filled;
    return filled;
}

void the_progress_bar_fills_as_far_as_it_came() {
    // The prompt's bar: 376 by 8, a rounded track filled from its left.
    const kit::Rect bar{2, 2, 376, 8};
    const std::array<std::pair<int32_t, int32_t>, 4> fills{{
        {0, 0},
        {1, 0},
        {500, 188},
        {1000, 376},
    }};
    for (const auto& [done, columns] : fills) {
        renderer::Surface drawn = black(380, 12);
        const kit::Canvas canvas{&drawn, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones};
        kit::draw_progress(canvas, bar, done, kit::question_progress_whole);
        OA_CHECK(filled_columns(drawn, bar) == columns);
        // The rounded ends leave the corners clear; the track past the fill.
        OA_CHECK(pixel(drawn, bar.x, bar.y) == (Ink{0, 0, 0}));
        OA_CHECK(pixel(drawn, bar.x + bar.width - 1, bar.y) == (Ink{0, 0, 0}));
        if (columns < 376)
            OA_CHECK(pixel(drawn, bar.x + columns + 4, bar.y + 4) == kit::colour::list_selected);
        if (columns > 0) {
            OA_CHECK(pixel(drawn, bar.x, bar.y + 4) == kit::colour::accent);
            OA_CHECK(pixel(drawn, bar.x + columns - 1, bar.y + 4) == kit::colour::accent);
        }
        OA_CHECK(pixel(drawn, 0, 0) == (Ink{0, 0, 0}));
        // A progress item paints the same.
        renderer::Surface painted = black(380, 12);
        kit::DisplayList list;
        kit::add_progress(list, bar, done, kit::question_progress_whole);
        kit::paint({&painted, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, list);
        same(drawn, painted, "progress");
    }
    // Paused, the fill is amber, and a paused item paints the same.
    renderer::Surface paused = black(380, 12);
    kit::draw_progress(
        {&paused, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, bar, 500, 1000, true
    );
    OA_CHECK(filled_columns(paused, bar, kit::colour::lock) == 188);
    OA_CHECK(filled_columns(paused, bar) == 0);
    renderer::Surface paused_item = black(380, 12);
    kit::DisplayList paused_list;
    kit::add_progress(paused_list, bar, 500, 1000, true);
    kit::paint({&paused_item, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, paused_list);
    same(paused, paused_item, "paused progress");
    // Past the whole is full, under 0 is empty, and a whole of 0 fills nothing.
    renderer::Surface over = black(380, 12);
    kit::draw_progress({&over, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, bar, 1500, 1000);
    OA_CHECK(filled_columns(over, bar) == 376);
    renderer::Surface under = black(380, 12);
    kit::draw_progress({&under, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, bar, -5, 1000);
    OA_CHECK(filled_columns(under, bar) == 0);
    renderer::Surface no_whole = black(380, 12);
    kit::draw_progress({&no_whole, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, bar, 5, 0);
    OA_CHECK(filled_columns(no_whole, bar) == 0);
    OA_CHECK(pixel(no_whole, bar.x + 4, bar.y + 4) == kit::colour::list_selected);
    // An empty bar draws nothing.
    renderer::Surface empty = black(380, 12);
    kit::draw_progress(
        {&empty, {0, 0, 1, {}}, &fonts(), {}, &kit::olive_tones}, {2, 2, 0, 8}, 500, 1000
    );
    OA_CHECK(empty.rgb == black(380, 12).rgb);
}

bool button_role(kit::Role role) {
    return role == kit::Role::button || role == kit::Role::oa_button ||
           role == kit::Role::button_main || role == kit::Role::button_danger ||
           role == kit::Role::call_to_action;
}

bool button_kind(kit::ControlKind kind) {
    return kind == kit::ControlKind::button || kind == kit::ControlKind::buttons;
}

void the_work_dialog_has_no_buttons() {
    const std::array<int32_t, 2> amounts{-1, 400};
    for (const int32_t amount : amounts) {
        kit::WorkDialog dialog;
        dialog.title = "Open Annihilation";
        dialog.line = "Loading the game's archives";
        dialog.progress = amount;
        dialog.turn = 2;
        const kit::DisplayList list = kit::work_dialog_list(dialog, &fonts());
        const kit::PlacedWorkDialog placed = kit::place_work_dialog(dialog, &fonts());
        OA_CHECK(list.tab_order.empty());
        OA_CHECK(list.controls.size() == 1);
        OA_CHECK(list.controls[0].kind == kit::ControlKind::area);
        OA_CHECK(!list.controls[0].enabled);
        OA_CHECK(!list.controls[0].focusable);
        OA_CHECK(list.controls[0].name == "progress.body");
        for (const kit::Item& item : list.items)
            OA_CHECK(!button_role(item.role));
        for (const kit::Control& control : list.controls)
            OA_CHECK(!button_kind(control.kind));
        bool progress = false;
        for (const kit::Item& item : list.items)
            if (item.role == kit::Role::progress)
                progress = true;
        const kit::Metrics& compact = kit::metrics_of(kit::SizeClass::compact);
        const int32_t under_the_line =
            compact.text_top + compact.small_line + compact.paragraph_gap;
        if (amount >= 0) {
            OA_CHECK(progress);
            OA_CHECK(placed.bar.width > 0);
            OA_CHECK(placed.spinner.width == 0);
            OA_CHECK(placed.bar.y == under_the_line);
            OA_CHECK(
                placed.height == under_the_line + compact.progress_bar_height +
                                     compact.text_bottom_gap + compact.edge
            );
        } else {
            OA_CHECK(!progress);
            OA_CHECK(placed.bar.width == 0);
            OA_CHECK(placed.spinner.width > 0);
            OA_CHECK(placed.spinner.y == under_the_line);
            OA_CHECK(
                placed.height ==
                under_the_line + kit::work_spinner_side + compact.text_bottom_gap + compact.edge
            );
        }
    }

    kit::WorkDialog bar;
    bar.title = "Open Annihilation";
    bar.line = "Checking your copy of Total Annihilation";
    bar.progress = 400;
    const int32_t height = kit::place_work_dialog(bar, &fonts()).height;
    const int32_t width = kit::notice_width + 6;
    const int32_t rows = height + 6;
    renderer::Surface drawn = black(width, rows);
    renderer::Surface painted = black(width, rows);
    const kit::Canvas draw_on{&drawn, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones};
    const kit::Canvas paint_on{&painted, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones};
    kit::draw_work_dialog(draw_on, bar);
    kit::paint(paint_on, kit::work_dialog_list(bar, &fonts()));
    same(drawn, painted, "work dialog");

    kit::WorkDialog spinning;
    spinning.title = "Open Annihilation";
    spinning.line = "Loading the game's archives";
    spinning.progress = -1;
    const kit::PlacedWorkDialog spinning_placed = kit::place_work_dialog(spinning, &fonts());
    renderer::Surface first = black(width, rows);
    renderer::Surface later = black(width, rows);
    spinning.turn = 0;
    kit::draw_work_dialog(
        {&later, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones}, spinning
    );
    spinning.turn = 2;
    kit::draw_work_dialog(
        {&first, {3, 3, 1, {}}, &fonts(), red_icon(), &kit::olive_tones}, spinning
    );
    bool turned = false;
    for (int32_t y = spinning_placed.spinner.y;
         y < spinning_placed.spinner.y + spinning_placed.spinner.height && !turned;
         ++y) {
        for (int32_t x = spinning_placed.spinner.x;
             x < spinning_placed.spinner.x + spinning_placed.spinner.width;
             ++x) {
            if (pixel(first, x + 3, y + 3) != pixel(later, x + 3, y + 3))
                turned = true;
        }
    }
    OA_CHECK(turned);
}

} // namespace

/// A question like the recovery screen: a callout, a box of marked steps and
/// a line under it, with a quiet button at the footer's left.
///
/// @return the question
kit::Question parts_question() {
    kit::Question asked = question_of({"Show the log", "Try again", "Continue"});
    asked.title = "The update failed. 0.8.7 was put back.";
    asked.paragraphs.clear();
    asked.buttons[0].quiet = true;
    kit::QuestionPart callout;
    callout.kind = kit::PartKind::callout;
    callout.tone = kit::CalloutTone::ok;
    callout.text = "Your saved games, settings and mods stay as they are.";
    kit::QuestionPart steps;
    steps.kind = kit::PartKind::boxes;
    kit::QuestionBox happened;
    happened.heading = "What happened";
    happened.lines.push_back({kit::LineMark::done, "Checked the package against the signed list"});
    std::string reason = "Could not put the new files in place:";
    for (int repeat = 0; repeat < 6; ++repeat)
        reason += " open-annihilation.exe: another program had it open";
    happened.lines.push_back({kit::LineMark::failed, reason});
    happened.lines.push_back({kit::LineMark::done, "Put every changed file back"});
    steps.boxes.push_back(std::move(happened));
    kit::QuestionPart waits;
    waits.kind = kit::PartKind::text;
    waits.text = "0.8.8 waits until you choose to try again.";
    asked.parts = {callout, steps, waits};
    return asked;
}

/// A question's parts follow one another under its title, each whole: the
/// callout with its mark, the box with its heading and its marked lines, a
/// step too long for a line wrapping under itself, and the line under them.
/// The quiet button stands alone at the footer's left.
void question_parts_place_in_order() {
    const kit::Question asked = parts_question();
    const kit::PlacedQuestion placed = kit::place_question(asked, &fonts());
    OA_CHECK(!placed.cut);
    OA_CHECK(placed.parts.size() == 3);
    if (placed.parts.size() != 3)
        return;
    for (std::size_t index = 1; index < placed.parts.size(); ++index)
        OA_CHECK(
            placed.parts[index - 1].rect.y + placed.parts[index - 1].rect.height <
            placed.parts[index].rect.y
        );
    const kit::PlacedPart& callout = placed.parts[0];
    OA_CHECK(callout.kind == kit::PartKind::callout);
    OA_CHECK(callout.mark.width > 0);
    OA_CHECK(callout.mark.y >= callout.rect.y);
    OA_CHECK(callout.mark.y + callout.mark.height <= callout.rect.y + callout.rect.height);
    const kit::PlacedPart& box = placed.parts[1];
    OA_CHECK(box.boxes.size() == 1 && box.headings.size() == 1);
    OA_CHECK(!box.headings.empty() && box.headings.front().first == "What happened");
    // Four lines or more: the failed step wraps, its mark on its first line only.
    OA_CHECK(box.lines.size() >= 4);
    std::size_t failed = 0;
    for (const kit::PlacedPartLine& line : box.lines) {
        OA_CHECK(
            line.rect.x >= box.rect.x &&
            line.rect.x + line.rect.width <= box.rect.x + box.rect.width
        );
        if (line.mark == kit::LineMark::failed) {
            ++failed;
            OA_CHECK(line.mark_rect.width > 0 && line.mark_rect.x < line.rect.x);
        }
    }
    OA_CHECK(failed == 1);
    OA_CHECK(box.boxes.front().y + box.boxes.front().height > box.lines.back().rect.y);
    // The parts take their room: the box is taller than the same question
    // without them.
    kit::Question bare = asked;
    bare.parts.clear();
    OA_CHECK(placed.height > kit::place_question(bare, &fonts()).height);
    // The quiet button at the padding, the others at the right.
    OA_CHECK(placed.buttons.size() == 3);
    if (placed.buttons.size() == 3) {
        OA_CHECK(placed.buttons[0].x == kit::compact_metrics.padding);
        OA_CHECK(
            placed.buttons[2].x + placed.buttons[2].width ==
            kit::notice_width - kit::compact_metrics.padding
        );
        OA_CHECK(placed.buttons[0].x + placed.buttons[0].width < placed.buttons[1].x);
    }
    // The list names the parts' words in its text, its marks as icons and
    // the box's heading as a heading; the buttons keep their looks.
    const kit::DisplayList list = kit::question_list(asked, &fonts());
    bool cross = false;
    bool heading = false;
    for (const kit::Item& item : list.items) {
        if (item.role == kit::Role::icon && item.glyph == kit::Glyph::cross)
            cross = true;
        if (item.role == kit::Role::heading && item.text == "What happened")
            heading = true;
        if (item.role == kit::Role::button && item.control == 0)
            if (const auto* look = std::get_if<kit::ButtonLook>(&item.look))
                OA_CHECK(look->style == kit::ButtonStyle::quiet);
    }
    OA_CHECK(cross && heading);
    for (const kit::Control& control : list.controls)
        if (control.id == kit::notice_body) {
            OA_CHECK(control.text.find("What happened") != std::string::npos);
            OA_CHECK(control.text.find("Put every changed file back") != std::string::npos);
            OA_CHECK(control.text.find("0.8.8 waits") != std::string::npos);
        }
}

/// Two boxes stand side by side, as tall as each other; a danger button is
/// drawn outlined in red; a part the height cuts is left out whole.
void boxes_pair_and_parts_cut_whole() {
    kit::Question asked = question_of({"Cancel", "Roll back and restart"});
    asked.paragraphs.clear();
    asked.buttons[1].accent = false;
    asked.buttons[1].danger = true;
    kit::QuestionPart scope;
    scope.kind = kit::PartKind::boxes;
    scope.boxes.push_back(
        {"Comes back",
         {{kit::LineMark::bullet, "Open Annihilation 0.8.6"},
          {kit::LineMark::bullet, "Your settings from before you updated"}}}
    );
    scope.boxes.push_back({"Stays as it is", {{kit::LineMark::bullet, "Saved games and replays"}}});
    asked.parts.push_back(scope);
    const kit::PlacedQuestion placed = kit::place_question(asked, &fonts());
    OA_CHECK(placed.parts.size() == 1);
    if (placed.parts.size() == 1) {
        const kit::PlacedPart& pair = placed.parts.front();
        OA_CHECK(pair.boxes.size() == 2);
        if (pair.boxes.size() == 2) {
            OA_CHECK(pair.boxes[0].y == pair.boxes[1].y);
            OA_CHECK(pair.boxes[0].height == pair.boxes[1].height);
            OA_CHECK(pair.boxes[0].x + pair.boxes[0].width < pair.boxes[1].x);
        }
    }
    const kit::DisplayList list = kit::question_list(asked, &fonts());
    for (const kit::Item& item : list.items)
        if (item.role == kit::Role::button && item.control == 1)
            if (const auto* look = std::get_if<kit::ButtonLook>(&item.look))
                OA_CHECK(look->style == kit::ButtonStyle::danger);

    kit::Question long_one = four_question();
    long_one.parts.push_back(scope);
    const kit::PlacedQuestion cut = kit::place_question(long_one, &fonts());
    OA_CHECK(cut.cut);
    OA_CHECK(cut.parts.empty());
}

/// The update pill: the mark, the words and the bar, its button at the
/// right, the button tested before the pill; a release over what the press
/// held asks for it, and anywhere else asks nothing.
void the_update_pill_takes_its_button_and_itself() {
    kit::UpdatePill pill;
    pill.icon = kit::UpdatePillIcon::download;
    pill.text = "0.8.8 · 41%";
    pill.percent = 41;
    pill.caption = "Pause";
    pill.button_id = "pause";
    const kit::PlacedUpdatePill placed = kit::place_update_pill(pill, &fonts());
    OA_CHECK(placed.width > 0 && placed.height > 0);
    OA_CHECK(placed.icon.x < placed.text.x);
    OA_CHECK(placed.bar.width > 0 && placed.bar.y > placed.text.y);
    OA_CHECK(placed.button.x > placed.text.x + placed.text.width - 1);
    OA_CHECK(placed.button.x + placed.button.width < placed.width);
    const kit::DisplayList list = kit::update_pill_list(pill, &fonts());
    OA_CHECK(list.controls.size() == 2);
    if (list.controls.size() == 2) {
        OA_CHECK(list.controls[0].name == "update-pill.pause");
        OA_CHECK(list.controls[1].name == "update-pill.open");
        OA_CHECK(list.controls[1].text == "0.8.8 · 41%");
    }
    const kit::Point on_button{
        placed.button.x + placed.button.width / 2, placed.button.y + placed.button.height / 2
    };
    const kit::Point on_words{placed.text.x + 2, placed.height / 2};
    kit::UpdatePill pressed = pill;
    OA_CHECK(
        kit::update_pill_pointer(pressed, kit::PillPointer::press, on_button, &fonts()) ==
        kit::UpdatePillAction::redraw
    );
    OA_CHECK(
        kit::update_pill_pointer(pressed, kit::PillPointer::release, on_button, &fonts()) ==
        kit::UpdatePillAction::pressed
    );
    kit::UpdatePill opened = pill;
    static_cast<void>(
        kit::update_pill_pointer(opened, kit::PillPointer::press, on_words, &fonts())
    );
    OA_CHECK(
        kit::update_pill_pointer(opened, kit::PillPointer::release, on_words, &fonts()) ==
        kit::UpdatePillAction::opened
    );
    // A press on the button released over the words asks nothing.
    kit::UpdatePill slid = pill;
    static_cast<void>(kit::update_pill_pointer(slid, kit::PillPointer::press, on_button, &fonts()));
    const kit::UpdatePillAction away =
        kit::update_pill_pointer(slid, kit::PillPointer::release, on_words, &fonts());
    OA_CHECK(away != kit::UpdatePillAction::pressed && away != kit::UpdatePillAction::opened);
    // A pill with no button names only itself, and a paused bar is drawn paused.
    kit::UpdatePill ready = pill;
    ready.caption.clear();
    ready.percent = -1;
    OA_CHECK(kit::place_update_pill(ready, &fonts()).button.width == 0);
    OA_CHECK(kit::update_pill_list(ready, &fonts()).controls.size() == 1);
    kit::UpdatePill paused = pill;
    paused.paused = true;
    bool amber = false;
    for (const kit::Item& item : kit::update_pill_list(paused, &fonts()).items)
        if (const auto* look = std::get_if<kit::ProgressLook>(&item.look))
            amber = look->paused;
    OA_CHECK(amber);
}

/// A notice and a question open on the button the caller marked, with the
/// ring hidden. Tab and Shift+Tab move on from it and show the ring. Return
/// with the ring hidden answers that button. Return with the ring shown
/// answers the marked button and hides the ring. A question whose default
/// is not its first button still answers that default.
void the_model_keys_keep_the_callers_default() {
    kit::Notice opened = short_notice();
    opened.focus_shown = false;
    OA_CHECK(opened.marked == kit::notice_ok);
    OA_CHECK(!opened.focus_shown);

    kit::Notice tabbed = opened;
    OA_CHECK(kit::notice_model_key(tabbed, kit::Key::tab) == kit::NoticeAction::redraw);
    OA_CHECK(tabbed.marked == kit::notice_open && tabbed.focus_shown);

    kit::Notice backed = opened;
    OA_CHECK(kit::notice_model_key(backed, kit::Key::back_tab) == kit::NoticeAction::redraw);
    OA_CHECK(backed.marked == kit::notice_open && backed.focus_shown);

    kit::Notice hidden_return = opened;
    OA_CHECK(kit::notice_model_key(hidden_return, kit::Key::enter) == kit::NoticeAction::closed);
    OA_CHECK(hidden_return.marked == kit::notice_ok && !hidden_return.focus_shown);

    kit::Notice shown_return = opened;
    shown_return.focus_shown = true;
    OA_CHECK(kit::notice_model_key(shown_return, kit::Key::enter) == kit::NoticeAction::closed);
    OA_CHECK(!shown_return.focus_shown);

    kit::Notice shown_open = opened;
    shown_open.marked = kit::notice_open;
    shown_open.focus_shown = true;
    OA_CHECK(kit::notice_model_key(shown_open, kit::Key::enter) == kit::NoticeAction::open_folder);
    OA_CHECK(!shown_open.focus_shown);

    kit::Question asked = question_of({"CANCEL", "KEEP", "REPLACE"});
    asked.focus_shown = false;
    OA_CHECK(asked.marked == 2);
    OA_CHECK(!asked.focus_shown);

    kit::Question question_tab = asked;
    const kit::QuestionAnswer tabbed_question =
        kit::question_model_key(question_tab, kit::Key::tab);
    OA_CHECK(tabbed_question.action == kit::QuestionAction::redraw);
    OA_CHECK(tabbed_question.button == -1);
    OA_CHECK(question_tab.marked == 0 && question_tab.focus_shown);

    kit::Question question_back = asked;
    const kit::QuestionAnswer backed_question =
        kit::question_model_key(question_back, kit::Key::back_tab);
    OA_CHECK(backed_question.action == kit::QuestionAction::redraw);
    OA_CHECK(question_back.marked == 1 && question_back.focus_shown);

    kit::Question question_hidden = asked;
    const kit::QuestionAnswer hidden = kit::question_model_key(question_hidden, kit::Key::enter);
    OA_CHECK(hidden.action == kit::QuestionAction::answered && hidden.button == 2);
    OA_CHECK(question_hidden.marked == 2 && !question_hidden.focus_shown);

    kit::Question question_shown = asked;
    question_shown.focus_shown = true;
    const kit::QuestionAnswer shown = kit::question_model_key(question_shown, kit::Key::enter);
    OA_CHECK(shown.action == kit::QuestionAction::answered && shown.button == 2);
    OA_CHECK(!question_shown.focus_shown);
}

/// A pointer move hides a question's ring and leaves the marked button
/// taking the keys: Down moves on from it, and Space answers it.
void a_move_keeps_a_questions_keys() {
    kit::Question asked = question_of({"CANCEL", "KEEP", "REPLACE"});
    asked.focus_shown = true;
    asked.marked = 1;
    OA_CHECK(kit::question_pointer_move(asked, {5, 5}, 150).action == kit::QuestionAction::redraw);
    OA_CHECK(asked.marked == 1 && asked.focus_shown && asked.pointer_hid_ring);

    kit::Question moved = asked;
    const kit::QuestionAnswer down = kit::question_model_key(moved, kit::Key::down);
    OA_CHECK(down.action == kit::QuestionAction::redraw);
    OA_CHECK(moved.marked == 2 && moved.focus_shown && !moved.pointer_hid_ring);

    const kit::QuestionAnswer space = kit::question_model_key(asked, kit::Key::space);
    OA_CHECK(space.action == kit::QuestionAction::answered && space.button == 1);
    OA_CHECK(asked.focus_shown && !asked.pointer_hid_ring);
}

int main() {
    notices_place_as_before();
    questions_place_as_before();
    question_buttons_fit_their_captions();
    lists_name_their_buttons();
    a_word_of_their_own_names_them();
    the_text_control_takes_no_press();
    lists_draw_in_order();
    a_finger_lands_as_before();
    the_pointer_presses_buttons();
    every_key_on_a_notice();
    a_notice_with_no_open_caption_offers_ok_alone();
    notes_keep_a_line_each();
    every_key_on_a_question();
    the_model_keys_keep_the_callers_default();
    a_move_keeps_a_questions_keys();
    paint_draws_what_draw_notice_draws();
    a_question_title_is_cut_to_its_header();
    paint_draws_what_draw_question_draws();
    a_question_reads_as_settings_window();
    the_progress_bar_fills_as_far_as_it_came();
    the_work_dialog_has_no_buttons();
    question_parts_place_in_order();
    boxes_pair_and_parts_cut_whole();
    the_update_pill_takes_its_button_and_itself();
    return oa::test::check_exit_status();
}
