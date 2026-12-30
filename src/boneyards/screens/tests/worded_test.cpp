// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The words of a text that only a language pack replaces: its places, its lines and the
// square brackets some of them stand in.
#include "oa/boneyards/shown_text.hpp"
#include "oa/data/languages/translation.hpp"

#include "check.hpp"

#include <cstring>

namespace {

using oa::boneyards::worded;

const char* pack(void*, const char* text) {
    struct Word {
        const char* id;
        const char* words;
    };

    static constexpr Word words[] = {
        {"{player} left {place}.", "\u0418\u0437 {place} \u0443\u0448\u0451\u043b {player}."},
        {"First line", "\u041e\u0434\u0438\u043d"},
        {"No answer", "\u041d\u0435\u0442"},
    };
    for (const Word& word : words)
        if (std::strcmp(word.id, text) == 0)
            return word.words;
    return nullptr;
}

void test_without_a_pack() {
    CHECK(worded("No answer") == "No answer");
    CHECK(worded("").empty());
    CHECK(
        worded("{player} left {place}.", {{"{player}", "Ann"}, {"{place}", "Glen"}}) ==
        "Ann left Glen."
    );
    // What stands in a place is not read again.
    CHECK(
        worded("{player} left {place}.", {{"{player}", "{place}"}, {"{place}", "Glen"}}) ==
        "{place} left Glen."
    );
}

void test_with_a_pack() {
    oa::data::languages::set_translation_hooks({.translate = pack});
    CHECK(worded("No answer") == "\u041d\u0435\u0442");
    CHECK(worded("Another") == "Another");
    CHECK(
        worded("{player} left {place}.", {{"{player}", "Ann"}, {"{place}", "Glen"}}) ==
        "\u0418\u0437 Glen \u0443\u0448\u0451\u043b Ann."
    );
    CHECK(
        worded("First line\n\n[No answer]\nLast") ==
        "\u041e\u0434\u0438\u043d\n\n[\u041d\u0435\u0442]\nLast"
    );
    oa::data::languages::set_translation_hooks({});
    CHECK(worded("No answer") == "No answer");
}

} // namespace

int main() {
    test_without_a_pack();
    test_with_a_pack();
    return by_test::finish("worded");
}
