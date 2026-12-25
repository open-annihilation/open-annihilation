// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The War Room's chat lines and gathering list without its screens: the marks
// in a line and its colour, where a line breaks, and which gathering a player
// who names none enters.

#include "chat_text.hpp"
#include "room_tree.hpp"

#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace oa::boneyards::kingdoms_ui_screens_by_war;

// Reference cases, generated: set wkkztgjmmt, 24 cases. Do not edit by hand.
enum FirstGatheringBuffer : int8_t {
    first_gathering_list,
    first_gathering_rows,
    first_gathering_items
};

/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct FirstGatheringRef {
    int8_t buffer{};
    int64_t offset{};
};

struct FirstGatheringCase {
    const char* name{};
    FirstGatheringRef self{};
    FirstGatheringRef list_first{};
    FirstGatheringRef list_end{};
    FirstGatheringRef rows_row0{};
    FirstGatheringRef rows_row1{};
    FirstGatheringRef rows_row2{};
    FirstGatheringRef rows_row3{};
    int32_t items_people0{};
    int32_t items_people1{};
    int32_t items_people2{};
    int32_t items_people3{};
    FirstGatheringRef result{};
};

inline constexpr FirstGatheringCase first_gathering_cases[] = {
    {"none",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0,
     {-1, 0}},
    {"empty room",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 4},
     {first_gathering_items, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     0,
     0,
     0,
     0,
     {first_gathering_items, 0}},
    {"nineteen",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 4},
     {first_gathering_items, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     19,
     0,
     0,
     0,
     {first_gathering_items, 0}},
    {"twenty alone",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 4},
     {first_gathering_items, 0},
     {-1, 0},
     {-1, 0},
     {-1, 0},
     20,
     0,
     0,
     0,
     {first_gathering_items, 0}},
    {"first under twenty",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     20,
     19,
     3,
     0,
     {first_gathering_items, 688}},
    {"first of two under twenty",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     19,
     0,
     0,
     0,
     {first_gathering_items, 0}},
    {"emptiest of the full",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     31,
     24,
     27,
     0,
     {first_gathering_items, 688}},
    {"first of equals",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     25,
     22,
     22,
     40,
     {first_gathering_items, 688}},
    {"last",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     90,
     80,
     70,
     60,
     {first_gathering_items, 2064}},
    {"under twenty after an emptier full one",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     21,
     20,
     50,
     19,
     {first_gathering_items, 2064}},
    {"mixed 0",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     35,
     18,
     23,
     19,
     {first_gathering_items, 688}},
    {"mixed 1",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     22,
     20,
     22,
     0,
     {first_gathering_items, 688}},
    {"mixed 2",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     21,
     23,
     19,
     21,
     {first_gathering_items, 1376}},
    {"mixed 3",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     18,
     21,
     0,
     0,
     {first_gathering_items, 0}},
    {"mixed 4",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     22,
     19,
     21,
     23,
     {first_gathering_items, 688}},
    {"mixed 5",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     23,
     18,
     0,
     0,
     {first_gathering_items, 688}},
    {"mixed 6",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     19,
     35,
     21,
     0,
     {first_gathering_items, 0}},
    {"mixed 7",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     23,
     22,
     0,
     0,
     {first_gathering_items, 688}},
    {"mixed 8",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 16},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {first_gathering_items, 2064},
     19,
     19,
     20,
     19,
     {first_gathering_items, 0}},
    {"mixed 9",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     22,
     181,
     35,
     0,
     {first_gathering_items, 0}},
    {"mixed 10",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     35,
     20,
     0,
     0,
     {first_gathering_items, 688}},
    {"mixed 11",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 8},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {-1, 0},
     {-1, 0},
     19,
     23,
     0,
     0,
     {first_gathering_items, 0}},
    {"mixed 12",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     22,
     23,
     35,
     0,
     {first_gathering_items, 0}},
    {"mixed 13",
     {first_gathering_list, 0},
     {first_gathering_rows, 0},
     {first_gathering_rows, 12},
     {first_gathering_items, 0},
     {first_gathering_items, 688},
     {first_gathering_items, 1376},
     {-1, 0},
     35,
     175,
     23,
     0,
     {first_gathering_items, 1376}},
};
// End of reference cases wkkztgjmmt.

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
