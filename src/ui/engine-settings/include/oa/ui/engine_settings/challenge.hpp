// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The download check: a question (prompt.hpp) that shows a registry's code
// and page address while a download waits for the player to confirm they are
// a person. Its words are looked up in the language the interface shows. The
// host opens the page, retries and cancels; the question only names those.
#pragma once

#include "oa/ui/engine_settings/prompt.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace oa::ui::engine_settings {

/// The question's word, which its screen and its controls are named by.
inline constexpr std::string_view challenge_word = "challenge";
/// The name of OPEN THE CHECK's button, shown while the check waits and a
/// browser can be opened.
inline constexpr std::string_view challenge_open_button = "open";
/// The name of TRY AGAIN's button, shown once the check has run out.
inline constexpr std::string_view challenge_try_again_button = "try-again";
/// The name of CANCEL's button, which is always shown.
inline constexpr std::string_view challenge_cancel_button = "cancel";

/// One challenge, as the host last read it.
struct ChallengeWindow {
    /// What the window is waiting on.
    enum class Status : uint8_t {
        waiting, ///< the registry is waiting for the check
        expired, ///< the check ran out
    };

    std::string registry_name;      ///< the registry's name, as its descriptor gives it
    std::string code;               ///< the code the player enters
    std::string address;            ///< the page without its scheme and query
    Status status{Status::waiting}; ///< which words and buttons show
    bool can_open_browser{true};    ///< false hides OPEN THE CHECK and says to use another device

    /// Tells whether two challenges show the same window.
    friend bool operator==(const ChallengeWindow&, const ChallengeWindow&) = default;
};

/// Returns the question for a challenge.
///
/// The title is "Downloads" and the lead is "Check that you're a person".
/// With a browser the text says to open the check on this computer or to go
/// to the address on any device; without one it says to go to the address on
/// another device. The code follows in a title's size, then what the window
/// waits for: that it updates by itself or, once the check has run out, to
/// try again. The buttons are CANCEL, which Escape answers, and OPEN THE
/// CHECK while the check waits and a browser can be opened, or TRY AGAIN once
/// it has run out. The last button is the marked one.
///
/// @param window the challenge
/// @return the question
[[nodiscard]] Prompt challenge_question(const ChallengeWindow& window);

} // namespace oa::ui::engine_settings
