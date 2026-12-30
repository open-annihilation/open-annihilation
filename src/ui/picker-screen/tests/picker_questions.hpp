// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the tests of both pickers' questions share: a question's paragraphs
// and its buttons' names, and the check that its text fits.
#pragma once

#include "oa/test/check.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/layout.hpp"

#include <string>
#include <vector>

namespace picker_checks {

namespace kit = oa::ui::kit;

/// The paragraph texts, in order.
///
/// @param question the question
/// @return the texts
inline std::vector<std::string> paragraphs_of(const kit::Question& question) {
    std::vector<std::string> texts;
    for (const kit::Paragraph& paragraph : question.paragraphs)
        texts.push_back(paragraph.text);
    return texts;
}

/// The buttons' names to automation.
///
/// @param question the question
/// @return the names, including the body
inline std::vector<std::string> names_of(const kit::Question& question) {
    const kit::DisplayList list = kit::question_list(question, nullptr);
    std::vector<std::string> names;
    for (const kit::Control& control : list.controls)
        names.push_back(control.name);
    return names;
}

/// Requires the question's text to fit at every class, within that class's height.
///
/// @param question the question
inline void fits(const kit::Question& question) {
    for (const kit::SizeClass size_class :
         {kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large}) {
        kit::Question sized = question;
        sized.size_class = size_class;
        const kit::PlacedQuestion placed = kit::place_question(sized, nullptr);
        OA_CHECK(!placed.cut);
        OA_CHECK(placed.height <= kit::metrics_of(size_class).greatest_notice_height);
    }
}

} // namespace picker_checks
