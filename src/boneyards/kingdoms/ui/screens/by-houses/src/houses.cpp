// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "houses.hpp"

#include "oa/boneyards/shown_text.hpp"

#include <cstdlib>
#include <cstring>
#include <sstream>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {
namespace {

/// The rank pictures of a reply's sixteen rows.
constexpr const char* kRankIcons = "1 3 5 3 5 2 6 3 2 5 3 2 5 3 3 4";

/// Returns a sentence with a name in its place.
std::string with_name(std::string text, std::string_view place, std::string_view name) {
    if (const auto at = text.find(place); at != std::string::npos)
        text.replace(at, place.size(), name);
    return text;
}

} // namespace

const char* member_action_type(MemberAction action) noexcept {
    switch (action) {
    case MemberAction::boot:
    case MemberAction::reject:
    case MemberAction::decline:
        return "Boot";
    case MemberAction::champion:
        return "SetChampion";
    case MemberAction::leader:
        return "SetLeader";
    case MemberAction::accept:
        return "Accept";
    case MemberAction::invite:
        return "Nominate";
    case MemberAction::leave:
        return "Leave";
    }
    return "";
}

std::string member_question(MemberAction action, const std::string& name) {
    switch (action) {
    case MemberAction::boot:
        return worded("Boot User: {player}?", {{"{player}", name}});
    case MemberAction::champion:
        return worded("Make {player} the house champion?", {{"{player}", name}});
    case MemberAction::leader:
        return with_name(
            shown_text("Make {player} the leader of your house? You stay in it as a member."),
            "{player}",
            name
        );
    case MemberAction::reject:
        return worded("Reject {player} from your house?", {{"{player}", name}});
    case MemberAction::invite:
        return worded("Invite {player} into your House?", {{"{player}", name}}) + "\n\n" +
               worded(
                   "You will be notified when {player} accepts/rejects your invitation.",
                   {{"{player}", name}}
               );
    case MemberAction::accept:
    case MemberAction::decline:
    case MemberAction::leave:
        break;
    }
    return {};
}

std::string_view answered_type(MemberAction action) noexcept {
    const bool rejects = action == MemberAction::reject || action == MemberAction::decline;
    return rejects ? "Reject" : member_action_type(action);
}

std::string reject_all_question() {
    return shown_text("Reject everyone who waits for your house?");
}

HouseInvitation profile_invitation(const screens::ProfileFields& profile) {
    HouseInvitation invitation;
    if (!profile.get_uint(profile.user, "HOUSE_INVITE_ID", &invitation.house_id))
        return {};
    profile.get_uint(profile.user, "HOUSE_INVITE_CREST", &invitation.crest);
    profile.get_string(profile.user, "HOUSE_INVITE_NAME", invitation.name, sizeof invitation.name);
    return invitation;
}

std::string leave_question(std::string_view house, Successor successor) {
    std::string question = with_name(shown_text("Leave the house {house}?"), "{house}", house);
    const auto add = [&](const char* sentence) {
        question += "\n\n";
        question += sentence;
    };
    switch (successor) {
    case Successor::unchanged:
        break;
    case Successor::champion:
        add(shown_text("Its champion becomes its leader."));
        break;
    case Successor::first_joined:
        add(shown_text("The member who joined first becomes its leader."));
        break;
    case Successor::nobody:
        add(shown_text("You are its only member, so the house is disbanded."));
        break;
    }
    return question;
}

std::string invitation_message(std::string_view house, const std::string& told, bool may_create) {
    std::string message = told;
    if (message.empty())
        message = with_name(
            shown_text("You have been invited to join the house {house}."), "{house}", house
        );
    if (may_create) {
        message += ' ';
        message += shown_text("Creating a house of your own ends the invitation.");
    }
    return message;
}

const char* member_failure(const char* type) {
    constexpr struct {
        const char* type;
        const char* text;
    } failures[] = {
        {"Accept", "Unable to join this house at this time. The invitation may have ended."},
        {"Leave", "Unable to leave the house at this time. Please try again later."},
        {"SetLeader", "Unable to set house leader at this time. Please try again later."},
        {"Reject",
         "Unable to reject this user from your house at this time. Please try again later."},
        {"SetFealty", "Unable to pledge fealty at this time. Please try again later."},
        {"SetChampion", "Unable to set house champion at this time. Please try again later."},
        {"Boot",
         "Unable to boot user at this time. Don't worry - you can still boot him out later."},
        {"Nominate", "Unable to nominate this user at this time. Please try again later."},
    };

    for (const auto& failure : failures)
        if (type != nullptr && std::strcmp(type, failure.type) == 0)
            return shown_text(failure.text);
    return "Unable to set House Member data. Please try again later.";
}

const char* decline_failure() {
    return shown_text("Unable to decline this invitation at this time. It may have ended.");
}

const char* creation_failure(int32_t result) noexcept {
    switch (result) {
    case -1:
        return "The crest you have selected is alrealdy reserved. Please select a different one.";
    case -2:
        return "The house name you have entered is already reserved, please select a different "
               "one.";
    case -3:
        return "Both your house name and crest are already taken. Please select a different name "
               "and crest.";
    default:
        return "House could not be created. Please try again later.";
    }
}

int32_t reply_number(const ServiceAnswer& reply, const char* key) noexcept {
    const std::string* text = reply.text(key);
    return text != nullptr ? static_cast<int32_t>(std::strtol(text->c_str(), nullptr, 10)) : 0;
}

uint32_t reply_id(const ServiceAnswer& reply, const char* key) noexcept {
    const std::string* text = reply.text(key);
    return text != nullptr ? static_cast<uint32_t>(std::strtoul(text->c_str(), nullptr, 16)) : 0;
}

void read_members(const ServiceAnswer& reply, std::vector<HouseMember>& members) {
    const auto column = [&](const char* key) {
        const std::string* text = reply.text(key);
        return std::istringstream(text != nullptr ? *text : std::string{});
    };
    auto ids = column("user_ids");
    auto names = column("user_names");
    auto statuses = column("status");
    std::istringstream icons(kRankIcons);
    std::string id, name, icon, status;
    while (ids >> id && names >> name && icons >> icon && statuses >> status) {
        // The status's characters fill the number's bytes from the lowest up.
        uint32_t bits = 0;
        for (std::size_t at = 0; at < status.size() && at < sizeof bits; ++at)
            bits |= uint32_t{static_cast<unsigned char>(status[at])} << (8 * at);
        members.push_back(
            {static_cast<uint32_t>(std::strtoul(id.c_str(), nullptr, 16)),
             name,
             static_cast<int32_t>(std::strtol(icon.c_str(), nullptr, 16)),
             bits}
        );
    }
}

std::string membership_message(bool pending, bool may_create) {
    if (pending)
        return may_create
                   ? "Your house membership is pending. You may create your own house. Doing so "
                     "will cancel your pending membership."
                   : "Your house membership is pending. You must achieving the 4th rank before "
                     "you can create your own house.";
    return may_create ? "You must be invited by a house member to join a house. You may create "
                        "your own house."
                      : "You must be invited by a house member to join a house. You must "
                        "achieving the 4th rank before you can create a house.";
}

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
