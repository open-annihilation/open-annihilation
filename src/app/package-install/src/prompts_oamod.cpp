// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The notices for a mod that was not rolled back.

#include "kind_words.hpp"
#include "prompt_text.hpp"

#include "oa/app/package_install/oamod.hpp"

#include <string>
#include <string_view>

namespace oa::app::package_install::oamod {

using detail::fill;
using detail::text_of;

namespace {

/// The title of both notices.
constexpr std::string_view not_rolled_back = detail::word("MOD NOT ROLLED BACK");

} // namespace

PackagePrompt roll_back_failed_prompt(std::string_view title) {
    PackagePrompt made = detail::notice(not_rolled_back);
    made.prompt.paragraphs.push_back(text_of(fill(
        "{title} could not be rolled back; nothing was changed.", {{"title", std::string(title)}}
    )));
    return made;
}

PackagePrompt
roll_back_refused_prompt(std::string_view title, std::string_view to, std::string_view reason) {
    PackagePrompt made = detail::notice(not_rolled_back);
    auto& text = made.prompt.paragraphs;
    text.push_back(text_of(fill(
        "{title} {to}, the version kept for Roll back, cannot be played.",
        {{"title", std::string(title)}, {"to", std::string(to)}}
    )));
    text.push_back(text_of(std::string(reason)));
    text.push_back(text_of(detail::tr("Nothing was changed.")));
    return made;
}

} // namespace oa::app::package_install::oamod
