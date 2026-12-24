// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Text in any script in the War Room's rows and entries: where it breaks,
// where it is cut, and typing and rubbing out whole characters.
#include "dialogue_text.hpp"

#include "oa/test/check.hpp"

#include <string>
#include <vector>

namespace {

using namespace oa::kingdoms::ui::screens_multiplayer;
using Rows = std::vector<std::string>;

/// Two Cyrillic letters of two bytes each.
constexpr const char* kZhe = "\xd0\x96";
constexpr const char* kYa = "\xd0\xaf";

/// Every byte is ten pixels wide.
int32_t ten_wide(const std::string& text) {
    return static_cast<int32_t>(text.size()) * 10;
}

void check_wrapping() {
    OA_CHECK(wrap_text("", 100, ten_wide) == Rows{""});
    OA_CHECK(wrap_text("ten wide !", 100, ten_wide) == Rows{"ten wide !"});
    OA_CHECK(wrap_text("eleven wide", 100, ten_wide) == (Rows{"eleven", "wide"}));
    OA_CHECK(wrap_text("one\n\ntwo", 100, ten_wide) == (Rows{"one", "", "two"}));
    OA_CHECK(wrap_text("a abcdefghijkl", 100, ten_wide) == (Rows{"a", "abcdefghij", "kl"}));
    // A letter of two bytes is never cut in half.
    const std::string zhe = kZhe;
    OA_CHECK(wrap_text(zhe + zhe + zhe, 50, ten_wide) == (Rows{zhe + zhe, zhe}));
    OA_CHECK(fitting_start("abcdef", 30, ten_wide) == "abc");
    OA_CHECK(fitting_start("a" + zhe, 20, ten_wide) == "a");
    OA_CHECK(fitting_start("abc", 30, ten_wide) == "abc");
}

void check_entry_view() {
    const auto view = [](std::string_view text, std::size_t caret) {
        return entry_view(text, caret, 30, ten_wide);
    };
    OA_CHECK(view("ab", 1).text == "ab" && view("ab", 1).caret == 10);
    OA_CHECK(view("abcdef", 6).text == "def" && view("abcdef", 6).caret == 30);
    OA_CHECK(view("abcdef", 0).text == "abc" && view("abcdef", 0).caret == 0);
    OA_CHECK(view("abcdef", 4).text == "bcd" && view("abcdef", 4).caret == 30);
    OA_CHECK(view(std::string("ab") + kZhe, 4).text == std::string("b") + kZhe);
}

void check_typing() {
    constexpr auto keys = oa::kingdoms::ui::gui::toolkit_rules::keys();
    oa::formats::gui::Widget entry;
    oa::kingdoms::ui::gui::panel::Caret caret;
    const auto& text = entry.edit_text.text;
    const std::string zhe = kZhe, ya = kYa;
    for (const auto& letter : {std::string("a"), zhe, ya, std::string("b")})
        type_character(entry, letter, 3, caret);
    // Three characters fit, however many bytes they have.
    OA_CHECK(text == "a" + zhe + ya && caret.at == 5);
    OA_CHECK(entry.edit_text.length == 5);
    type_character(entry, zhe, 3, caret);
    OA_CHECK(text == "a" + zhe + ya);
    edit_character(entry, keys.left, 3, caret);
    OA_CHECK(caret.at == 3);
    edit_character(entry, keys.backspace, 3, caret);
    OA_CHECK(text == "a" + ya && caret.at == 1);
    type_character(entry, "b", 3, caret);
    OA_CHECK(text == "ab" + ya && caret.at == 2);
    edit_character(entry, keys.right, 3, caret);
    OA_CHECK(caret.at == 4);
    edit_character(entry, keys.right, 3, caret);
    OA_CHECK(caret.at == 4);
    for (int i = 0; i < 4; ++i)
        edit_character(entry, keys.backspace, 3, caret);
    OA_CHECK(text.empty() && caret.at == 0);

    for (const auto& letter : {zhe, std::string("a"), ya})
        type_character(entry, letter, 3, caret);
    edit_character(entry, keys.home, 3, caret);
    OA_CHECK(caret.at == 0);
    edit_character(entry, keys.del, 3, caret);
    OA_CHECK(text == "a" + ya && caret.at == 0);
    edit_character(entry, keys.end, 3, caret);
    OA_CHECK(caret.at == 3);
    edit_character(entry, keys.del, 3, caret);
    OA_CHECK(text == "a" + ya && caret.at == 3);
}

} // namespace

int main() {
    check_wrapping();
    check_entry_view();
    check_typing();
    return oa::test::check_exit_status();
}
