// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The download check's words, its code and its buttons as a question.

#include "oa/ui/engine_settings/challenge.hpp"

#include "oa/data/languages/interface_text.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

namespace oa::ui::engine_settings {

namespace {

namespace kit = oa::ui::kit;
using oa::data::languages::interface_text;

/// Puts a value in a text's place.
///
/// @param text the text
/// @param place the place, such as "{registry}"
/// @param value the value
/// @return the text with the value
std::string filled(std::string text, std::string_view place, std::string_view value) {
    const std::size_t at = text.find(place);
    if (at != std::string::npos)
        text.replace(at, place.size(), value);
    return text;
}

/// Returns what the window says over the code.
///
/// @param window the challenge
/// @return the text, naming the registry and the page
std::string body_of(const ChallengeWindow& window) {
    std::string text(
        window.can_open_browser
            ? interface_text(
                  "Before more downloads, {registry} needs to check this isn't an automated "
                  "program. Open the check on this computer, or go to {address} on any device and "
                  "enter:"
              )
            : interface_text(
                  "Before more downloads, {registry} needs to check this isn't an automated "
                  "program. Go to {address} on another device and enter:"
              )
    );
    // The address first: a registry's name is its own and may hold a place's text.
    text = filled(std::move(text), "{address}", window.address);
    return filled(std::move(text), "{registry}", window.registry_name);
}

} // namespace

Prompt challenge_question(const ChallengeWindow& window) {
    const bool expired = window.status == ChallengeWindow::Status::expired;
    Prompt asked;
    asked.word = challenge_word;
    asked.title = interface_text("Downloads");
    asked.lead = interface_text("Check that you're a person");
    asked.paragraphs.push_back({body_of(window), false});

    kit::QuestionPart code;
    code.kind = kit::PartKind::code;
    code.text = window.code;
    asked.parts.push_back(std::move(code));

    kit::QuestionPart status;
    status.text = expired ? interface_text("The check ran out. Try again for a new code.")
                          : interface_text("Waiting for the check. This updates by itself.");
    asked.parts.push_back(std::move(status));

    asked.buttons.push_back(
        {std::string(interface_text("Cancel")), false, std::string(challenge_cancel_button)}
    );
    if (expired)
        asked.buttons.push_back(
            {std::string(interface_text("Try again")),
             true,
             std::string(challenge_try_again_button)}
        );
    else if (window.can_open_browser)
        asked.buttons.push_back(
            {std::string(interface_text("Open the check")),
             true,
             std::string(challenge_open_button)}
        );
    asked.cancel_button = 0;
    asked.primary_button = static_cast<int32_t>(asked.buttons.size()) - 1;
    asked.marked = asked.primary_button;
    return asked;
}

} // namespace oa::ui::engine_settings
