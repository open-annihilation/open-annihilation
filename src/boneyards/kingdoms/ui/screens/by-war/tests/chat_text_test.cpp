// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's chat lines and gathering list without its screens: the marks
// in a line and its colour, where a line breaks, and which gathering a player
// who names none enters.

#include "chat_text.hpp"
#include "room_tree.hpp"

#include "oa/test/check.hpp"
#include "oa/test/reference_cases.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_ui_screens_by_war;

inline constexpr oa::test::ReferenceCases reference_file{
    "src/boneyards/kingdoms/ui/screens/by-war/tests/cases/chat_text_test.txt"
};

enum FirstGatheringBuffer : int8_t {
    first_gathering_list,
    first_gathering_rows,
    first_gathering_items
};

struct FirstGatheringCase {
    const char* name{};
    oa::test::Ref self{};
    oa::test::Ref list_first{};
    oa::test::Ref list_end{};
    oa::test::Ref rows_row0{};
    oa::test::Ref rows_row1{};
    oa::test::Ref rows_row2{};
    oa::test::Ref rows_row3{};
    int32_t items_people0{};
    int32_t items_people1{};
    int32_t items_people2{};
    int32_t items_people3{};
    oa::test::Ref result{};
};

inline const auto& first_gathering_cases =
    reference_file.cases<FirstGatheringCase, 24>("first_gathering");

void check_spoken_lines() {
    const auto is = [](const ChatLine& line, const char* text, LineStyle style) {
        OA_CHECK(line.text == text);
        OA_CHECK(line.style == style);
    };
    is(spoken_line("Kirenna", "Hail", false), "Kirenna: Hail", LineStyle::plain);
    is(spoken_line("Kirenna", "Hail", true), "Kirenna: Hail", LineStyle::privileged);
    is(spoken_line("Elsin", "<Eg95> Hush", false), "Elsin: <Whispered> Hush", LineStyle::whisper);
    is(spoken_line("Elsin", "<Eg95> Hush", true), "Elsin: <Whispered> Hush", LineStyle::privileged);
    is(spoken_line("Elsin", "<Eg91>A battle forms", false),
       "Elsin: A battle forms",
       LineStyle::intel);
    // A whisper's mark counts only at the start of what was said.
    is(spoken_line("Elsin", "I typed <Eg95>", false), "Elsin: I typed <Eg95>", LineStyle::plain);
}

/// Which gathering a player who names none enters, for up to four in the list's order.
void check_first_gathering() {
    constexpr int64_t item_bytes = 688;
    for (const auto& item : first_gathering_cases) {
        const int32_t people[] = {
            item.items_people0, item.items_people1, item.items_people2, item.items_people3
        };
        RoomTree tree;
        const auto count = static_cast<uint32_t>(item.list_end.offset / 4);
        for (uint32_t i = 0; i < count; ++i)
            tree.put(Room{1, i + 1, std::string(1, static_cast<char>('a' + i)), people[i], false});
        const Room* chosen = tree.default_room(1);
        const bool right = item.result.buffer < 0
                               ? chosen == nullptr
                               : chosen && chosen->id == item.result.offset / item_bytes + 1;
        if (!right)
            std::fprintf(stderr, "first gathering: %s\n", item.name);
        OA_CHECK(right);
    }
}

void check_gatherings() {
    RoomTree tree;
    OA_CHECK(tree.default_room(1) == nullptr);
    tree.put(Room{1, 12, "Anvil", 20, false});
    tree.put(Room{1, 11, "great Hall", 25, false});
    OA_CHECK(tree.default_room(1)->id == 12);
    tree.put(Room{1, 14, "Shut Gate", 19, false});
    OA_CHECK(tree.default_room(1)->id == 14);
    tree.put(Room{1, 11, "great Hall", 19, false});
    OA_CHECK(tree.default_room(1)->id == 11);
    tree.put(Room{2, 21, "Docks", 1, false});
    OA_CHECK(tree.default_room(1)->id == 11);

    // Until the areas arrive the current one's gatherings still show.
    OA_CHECK(tree.rows(1, 0).size() == 3);
    tree.put(Area{2, "Tournaments"});
    tree.put(Area{1, "Halls"});
    auto rows = tree.rows(1, 0);
    OA_CHECK(rows.size() == 5);
    OA_CHECK(rows[0].area->name == "Halls");
    OA_CHECK(rows[1].room->name == "Anvil");
    OA_CHECK(rows[2].room->name == "great Hall");
    OA_CHECK(rows[3].room->name == "Shut Gate");
    OA_CHECK(rows[4].area->id == 2);
    OA_CHECK(tree.rows(1, 2).size() == 6);
    // A hidden gathering stays hidden when its number of people changes, until it closes.
    tree.find(1, 12)->hidden = true;
    OA_CHECK(tree.rows(1, 2).size() == 5 && tree.rows(1, 2)[1].room->id == 11);
    tree.put(Room{1, 12, "Anvil", 21, false});
    OA_CHECK(tree.rows(1, 2).size() == 5);
    tree.remove(1, 12);
    tree.put(Room{1, 12, "Anvil", 21, false});
    OA_CHECK(tree.rows(1, 2).size() == 6);
    tree.remove(1, 12);
    tree.keep_rooms_of(1);
    OA_CHECK(tree.rows(1, 2).size() == 4);
    OA_CHECK(tree.find(2, 21) == nullptr);
    OA_CHECK(tree.find(1, 14)->people == 19);

    OA_CHECK(name_before("anvil", "Great"));
    OA_CHECK(!name_before("GREAT", "great"));
}

/// The server's name takes rows of 22 letters, broken at its marks or in a longer word.
void check_server_rows() {
    using Rows = std::vector<std::string>;
    OA_CHECK(server_rows("").empty());
    OA_CHECK(server_rows("CorePrime (Alpha)") == Rows{"CorePrime (Alpha)"});
    OA_CHECK(server_rows("exactly twenty-two let") == Rows{"exactly twenty-two let"});
    OA_CHECK(
        server_rows("The Halls of Darien and Elsewhere") ==
        (Rows{"The Halls of Darien", "  and Elsewhere"})
    );
    OA_CHECK(
        server_rows("alpha.example.org/kingdoms") == (Rows{"alpha.example.org", "  /kingdoms"})
    );
    OA_CHECK(
        server_rows("abcdefghijklmnopqrstuvwxyz") == (Rows{"abcdefghijklmnopqrstu", "  vwxyz"})
    );
}

} // namespace

int main() {
    check_server_rows();
    check_spoken_lines();
    check_first_gathering();
    check_gatherings();
    return oa::test::check_exit_status();
}
