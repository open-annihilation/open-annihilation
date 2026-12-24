// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The download check: its words for each status, with and without a browser,
// its buttons and the one the keys start on, the code in a frame of its own,
// and the Library's question look at Compact, Regular and Large.

#include "oa/ui/engine_settings/challenge.hpp"

#include "oa/test/check.hpp"
#include "oa/ui/kit/components_more.hpp"
#include "oa/ui/kit/layout.hpp"
#include "oa/ui/kit/theme.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace {

namespace settings = oa::ui::engine_settings;
namespace kit = oa::ui::kit;

/// Returns a waiting check for a made-up registry.
///
/// @param browser true when this computer can open the page
/// @return the challenge
settings::ChallengeWindow waiting_window(bool browser) {
    settings::ChallengeWindow window;
    window.registry_name = "Example Registry";
    window.code = "HXQ7-4KP2";
    window.address = "downloads.example.net/verify";
    window.can_open_browser = browser;
    return window;
}

/// Returns the names of a question's buttons, left to right.
///
/// @param asked the question
/// @return the names
std::vector<std::string> buttons_of(const kit::Question& asked) {
    std::vector<std::string> names;
    for (const auto& button : asked.buttons)
        names.push_back(button.id + ":" + button.caption);
    return names;
}

void test_words() {
    using Names = std::vector<std::string>;
    const kit::Question waiting = settings::challenge_question(waiting_window(true));
    OA_CHECK(waiting.word == "challenge");
    OA_CHECK(waiting.title == "Downloads");
    OA_CHECK(waiting.lead == "Check that you're a person");
    OA_CHECK(waiting.paragraphs.size() == 1);
    OA_CHECK(
        waiting.paragraphs[0].text ==
        "Before more downloads, Example Registry needs to check this isn't an automated program. "
        "Open the check on this computer, or go to downloads.example.net/verify on any device "
        "and enter:"
    );
    OA_CHECK(waiting.parts.size() == 2);
    OA_CHECK(waiting.parts[0].kind == kit::PartKind::code);
    OA_CHECK(waiting.parts[0].text == "HXQ7-4KP2");
    OA_CHECK(waiting.parts[1].text == "Waiting for the check. This updates by itself.");
    OA_CHECK((buttons_of(waiting) == Names{"cancel:Cancel", "open:Open the check"}));
    OA_CHECK(waiting.cancel_button == 0 && waiting.primary_button == 1 && waiting.marked == 1);
    OA_CHECK(!waiting.buttons[0].accent && waiting.buttons[1].accent);

    const kit::Question phone = settings::challenge_question(waiting_window(false));
    OA_CHECK(
        phone.paragraphs[0].text ==
        "Before more downloads, Example Registry needs to check this isn't an automated program. "
        "Go to downloads.example.net/verify on another device and enter:"
    );
    OA_CHECK((buttons_of(phone) == Names{"cancel:Cancel"}));
    OA_CHECK(phone.cancel_button == 0 && phone.primary_button == 0 && phone.marked == 0);

    settings::ChallengeWindow expired = waiting_window(true);
    expired.status = settings::ChallengeWindow::Status::expired;
    const kit::Question ran_out = settings::challenge_question(expired);
    OA_CHECK(ran_out.parts[1].text == "The check ran out. Try again for a new code.");
    OA_CHECK((buttons_of(ran_out) == Names{"cancel:Cancel", "try-again:Try again"}));

    // A registry names itself, so its name is never read as a place.
    settings::ChallengeWindow sly = waiting_window(true);
    sly.registry_name = "{address}";
    OA_CHECK(
        settings::challenge_question(sly).paragraphs[0].text.find("{address} needs") !=
        std::string::npos
    );
}

void test_layout() {
    for (const auto size_class :
         {kit::SizeClass::compact, kit::SizeClass::regular, kit::SizeClass::large}) {
        kit::Question asked = settings::challenge_question(waiting_window(true));
        asked.size_class = size_class;
        const kit::Metrics& sized = kit::metrics_of(size_class);
        const kit::PlacedQuestion placed = kit::place_question(asked, nullptr);
        const kit::DisplayList list = kit::question_list(asked, nullptr);
        const kit::Rect bounds{0, 0, placed.width, placed.height};
        OA_CHECK(!placed.cut);
        OA_CHECK(kit::name_problem(list).empty());
        OA_CHECK(placed.width == sized.notice_width);
        for (const kit::Control& control : list.controls)
            OA_CHECK(kit::wholly_in(control.rect, bounds));

        // The buttons are as large as the Library's own.
        for (const char* name : {"challenge.cancel", "challenge.open"}) {
            const kit::Control* button = kit::control_of(list, kit::control_named(list, name));
            OA_CHECK(button != nullptr);
            OA_CHECK(button->rect.height == sized.control_height);
        }

        // The code: a label no press reaches, in the accent and a frame.
        const kit::Control* code =
            kit::control_of(list, kit::control_named(list, "challenge.code"));
        OA_CHECK(code != nullptr);
        OA_CHECK(code->id == kit::question_code && code->text == "HXQ7-4KP2");
        OA_CHECK(code->kind == kit::ControlKind::area && !code->enabled && !code->focusable);
        OA_CHECK(code->rect.height > sized.title_size);
        bool framed = false;
        bool written = false;
        for (const kit::Item& item : list.items) {
            framed = framed || (item.role == kit::Role::outline && item.rect.y == code->rect.y &&
                                item.colour == kit::colour::accent);
            written =
                written || (item.control == kit::question_code && item.text == "HXQ7-4KP2" &&
                            item.align == kit::Align::centre && item.colour == kit::colour::accent);
        }
        OA_CHECK(framed && written);
    }
}

} // namespace

int main() {
    test_words();
    test_layout();
    return oa::test::check_exit_status();
}
