// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/ui/library/content_question.hpp"

#include "oa/data/languages/interface_text.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/library/text.hpp"

#include <string>
#include <string_view>
#include <utility>

namespace oa::ui::library {
namespace saves = oa::data::saves;

TextHooks question_words() {
    return {nullptr, [](void*, std::string_view english) {
                return oa::data::languages::interface_text(english);
            }};
}

namespace {

/// One comparison line.
///
/// @param row the row's name
/// @param saved the file's value
/// @param now this run's value
/// @return the line
std::string row_line(std::string_view row, std::string_view saved, std::string_view now) {
    return filled(
        question_words(), "{row}: {saved} / {now}", {{"row", row}, {"saved", saved}, {"now", now}}
    );
}

} // namespace

/// The name a bundle shows, in the language shown.
///
/// @param id the bundle id
/// @return the name; an unknown id as it was given
std::string shown_bundle_name(std::string_view id) {
    return std::string(oa::data::languages::interface_text(saves::bundle_english_name(id)));
}

/// Joins the names of bundles, in the language shown.
///
/// @param ids the bundle ids
/// @return the names, joined with ", "
std::string shown_bundle_names(const std::vector<std::string>& ids) {
    std::string line;
    for (const std::string& id : ids) {
        if (!line.empty())
            line += ", ";
        line += shown_bundle_name(id);
    }
    return line;
}

/// Joins the names of the note's expansions, in the language shown.
///
/// @param record the note
/// @return the names, or None when there are none
std::string expansion_line(const saves::ContentRecord& record) {
    if (!record.present || record.expansions.empty())
        return std::string(oa::data::languages::interface_text("None"));
    return shown_bundle_names(record.expansions);
}

/// One column of the comparison.
///
/// @param record the note
/// @return the names the question shows
ContentColumn column_of(const saves::ContentRecord& record) {
    ContentColumn column;
    column.base_game = record.present ? shown_bundle_name(record.base_game) : std::string{};
    column.expansions = expansion_line(record);
    column.mod = record.mod.empty() ? std::string(oa::data::languages::interface_text("No Mod"))
                                    : record.mod;
    return column;
}

kit::Question content_switch_question(
    const ContentColumn& saved,
    const ContentColumn& now,
    std::string_view title,
    const data::saves::ContentGap& gap
) {
    kit::Question question;
    question.word = std::string(content_question_word);
    question.size_class = kit::SizeClass::regular;
    question.title =
        std::string(oa::data::languages::interface_text("This save needs other content"));
    const std::string_view sentence = gap.base_differs
                                          ? "\"{title}\" was saved with {name}."
                                          : "\"{title}\" was saved with {name}, which is off.";
    question.paragraphs.push_back(
        {filled(question_words(), sentence, {{"title", title}, {"name", gap.focus}}), false}
    );
    question.paragraphs.push_back(
        {filled(
             question_words(),
             "{save_heading} / {now_heading}",
             {{"save_heading", oa::data::languages::interface_text("THE SAVE")},
              {"now_heading", oa::data::languages::interface_text("NOW")}}
         ),
         false}
    );
    question.paragraphs.push_back(
        {row_line(oa::data::languages::interface_text("Base game"), saved.base_game, now.base_game),
         false}
    );
    question.paragraphs.push_back(
        {row_line(
             oa::data::languages::interface_text("Expansions"), saved.expansions, now.expansions
         ),
         false}
    );
    question.paragraphs.push_back(
        {row_line(oa::data::languages::interface_text("Mod"), saved.mod, now.mod), false}
    );
    std::string footnote;
    if (gap.block == data::saves::ContentBlock::not_copied) {
        footnote = filled(
            question_words(),
            "{name} is not copied, so this save cannot be loaded with it.",
            {{"name", gap.focus}}
        );
    } else if (gap.block == data::saves::ContentBlock::command_line) {
        footnote = std::string(
            oa::data::languages::interface_text("This run names its content, so it cannot switch.")
        );
    } else if (gap.block == data::saves::ContentBlock::other_game) {
        footnote = filled(
            question_words(),
            "This save is for {saved}, and this game is {now}, so it cannot be loaded.",
            {{"saved", gap.focus}, {"now", now.base_game}}
        );
    } else if (gap.base_differs) {
        footnote = filled(
            question_words(),
            "Switching to {name} restarts the game's files, then loads this save.",
            {{"name", gap.focus}}
        );
    } else {
        footnote = filled(
            question_words(),
            "Turning {name} on restarts the game's files, then loads this save. Your other "
            "expansions stay as they are.",
            {{"name", gap.focus}}
        );
    }
    question.paragraphs.push_back({std::move(footnote), false});
    question.buttons.push_back(
        {std::string(oa::data::languages::interface_text("Cancel")),
         false,
         std::string(content_cancel_button_id)}
    );
    if (gap.can_switch) {
        question.buttons.push_back(
            {std::string(oa::data::languages::interface_text("Turn on and load")),
             true,
             std::string(turn_on_button_id)}
        );
        question.primary_button = 1;
    } else {
        question.primary_button = 0;
    }
    question.cancel_button = 0;
    question.marked = 0;
    return question;
}

} // namespace oa::ui::library
