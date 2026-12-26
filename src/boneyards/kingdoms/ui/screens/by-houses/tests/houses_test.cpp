// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// How the house screens read the server's answers, against recorded cases, and
// the words of each member action.

#include "houses.hpp"
#include "oa/test/check.hpp"

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {

namespace houses = oa::boneyards::kingdoms_ui_screens_by_houses;
using houses::MemberAction;
using oa::boneyards::HouseReply;

void expect(bool condition, const char* what, const char* name) {
    if (!condition)
        std::fprintf(stderr, "%s: %s\n", name, what);
    OA_CHECK(condition);
}

HouseReply
members_reply(const char* ids, const char* names, const char* icons, const char* status) {
    HouseReply reply;
    const std::pair<const char*, const char*> fields[] = {
        {"user_ids", ids}, {"user_names", names}, {"rank_icons", icons}, {"status", status}
    };
    for (const auto& [key, value] : fields) {
        auto& field = reply.fields[reply.field_count++];
        std::snprintf(field.key, sizeof field.key, "%s", key);
        std::snprintf(field.value, sizeof field.value, "%s", value);
    }
    return reply;
}

/// Recorded: the rows a members reply adds, before the player's own is put first.
void check_members() {
    struct Row {
        uint32_t user_id;
        const char* name;
        int32_t rank_icon;
        uint32_t status;
    };

    struct Case {
        const char* ids;
        const char* names;
        const char* icons;
        const char* status;
        std::vector<Row> rows;
    };

    const Case cases[] = {
        {"b 16 1a2b",
         "Alice Bob Carol",
         "9 9 9",
         "I @ P",
         {{0xb, "Alice", 1, 0x49}, {0x16, "Bob", 3, 0x40}, {0x1a2b, "Carol", 5, 0x50}}},
        {"b 16 21",
         "Alice Bob Carol",
         "",
         "I B @",
         {{0xb, "Alice", 1, 0x49}, {0x16, "Bob", 3, 0x42}, {0x21, "Carol", 5, 0x40}}},
        {"b 16 21",
         "Alice Bob",
         "1 2 3",
         "@ @ @",
         {{0xb, "Alice", 1, 0x40}, {0x16, "Bob", 3, 0x40}}},
        {"b", "Alice", "1", "HA", {{0xb, "Alice", 1, 0x4148}}},
        {"b 16 21",
         "Alice Bob Carol",
         "1 2 3",
         "1 2 0",
         {{0xb, "Alice", 1, 0x31}, {0x16, "Bob", 3, 0x32}, {0x21, "Carol", 5, 0x30}}},
    };
    for (const Case& c : cases) {
        std::vector<houses::HouseMember> members;
        houses::read_members(members_reply(c.ids, c.names, c.icons, c.status), members);
        expect(members.size() == c.rows.size(), "members", c.names);
        for (std::size_t i = 0; i < members.size() && i < c.rows.size(); ++i) {
            const auto& row = c.rows[i];
            expect(
                members[i].user_id == row.user_id && members[i].name == row.name &&
                    members[i].rank_icon == row.rank_icon && members[i].status == row.status,
                "member",
                row.name
            );
        }
    }
    // Seventeen are listed, and the sixteen pictures end the list.
    constexpr int32_t icons[] = {1, 3, 5, 3, 5, 2, 6, 3, 2, 5, 3, 2, 5, 3, 3, 4};
    std::string ids, names, status;
    for (int i = 0; i < 17; ++i) {
        char id[8];
        std::snprintf(id, sizeof id, "%x ", 0x100 + i);
        ids += id;
        names += "n" + std::to_string(i) + " ";
        status += "@ ";
    }
    std::vector<houses::HouseMember> members;
    houses::read_members(members_reply(ids.c_str(), names.c_str(), "", status.c_str()), members);
    OA_CHECK(members.size() == std::size(icons));
    for (std::size_t i = 0; i < members.size() && i < std::size(icons); ++i)
        OA_CHECK(members[i].user_id == 0x100 + i && members[i].rank_icon == icons[i]);
}

void check_numbers() {
    HouseReply reply = members_reply("2a", "-3", "", "");
    OA_CHECK(houses::reply_id(reply, "user_ids") == 42);
    OA_CHECK(houses::reply_number(reply, "user_names") == -3);
    OA_CHECK(houses::reply_id(reply, "house_id") == 0);
    OA_CHECK(houses::reply_number(reply, "house_id") == 0);
    OA_CHECK(oa::boneyards::reply_text(reply, "house_id") == nullptr);
}

/// Each action's request word, its question, and what a refusal of it says.
void check_actions() {
    constexpr struct {
        MemberAction action;
        std::string_view type;
        std::string_view question;
        std::string_view failure;
    } cases[] = {
        {MemberAction::boot,
         "Boot",
         "Boot User: Carol?",
         "Unable to boot user at this time. Don't worry - you can still boot him out later."},
        {MemberAction::champion,
         "SetChampion",
         "Make Carol the house champion?",
         "Unable to set house champion at this time. Please try again later."},
        {MemberAction::leader,
         "SetLeader",
         "Make Carol the leader of your house? You stay in it as a member.",
         "Unable to set house leader at this time. Please try again later."},
        {MemberAction::accept,
         "Accept",
         "",
         "Unable to join this house at this time. The invitation may have ended."},
        {MemberAction::leave,
         "Leave",
         "",
         "Unable to leave the house at this time. Please try again later."},
        {MemberAction::reject,
         "Boot",
         "Reject Carol from your house?",
         "Unable to boot user at this time. Don't worry - you can still boot him out later."},
        {MemberAction::invite,
         "Nominate",
         "Invite Carol into your House?\n\nYou will be notified when Carol accepts/rejects your "
         "invitation.",
         "Unable to nominate this user at this time. Please try again later."},
    };

    for (const auto& c : cases) {
        OA_CHECK(houses::member_action_type(c.action) == c.type);
        OA_CHECK(houses::member_question(c.action, "Carol") == c.question);
        OA_CHECK(houses::member_failure(houses::member_action_type(c.action)) == c.failure);
    }
    constexpr std::string_view other = "Unable to set House Member data. Please try again later.";
    OA_CHECK(houses::member_failure(nullptr) == other);
    OA_CHECK(houses::member_failure("Page") == other);
    // Someone who is not a member yet is booted, and the answer says rejected.
    OA_CHECK(houses::member_action_type(MemberAction::decline) == std::string_view("Boot"));
    OA_CHECK(houses::answered_type(MemberAction::decline) == "Reject");
    OA_CHECK(houses::answered_type(MemberAction::reject) == "Reject");
    OA_CHECK(houses::answered_type(MemberAction::leave) == "Leave");
    OA_CHECK(
        houses::decline_failure() ==
        std::string_view("Unable to decline this invitation at this time. It may have ended.")
    );
}

/// Each reason a house was not created has its own words.
void check_creation_failures() {
    const std::pair<int32_t, std::string_view> failures[] = {
        {-1, "The crest you have selected is alrealdy reserved. Please select a different one."},
        {-2, "The house name you have entered is already reserved, please select a different one."},
        {-3,
         "Both your house name and crest are already taken. Please select a different name and "
         "crest."},
        {-4, "House could not be created. Please try again later."},
        {0, "House could not be created. Please try again later."},
    };
    for (const auto& [result, text] : failures)
        OA_CHECK(houses::creation_failure(result) == text);
}

} // namespace

int main() {
    check_creation_failures();
    check_members();
    check_numbers();
    check_actions();
    return oa::test::check_exit_status();
}
