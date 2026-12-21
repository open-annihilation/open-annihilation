// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "houses.hpp"

#include <cstdlib>
#include <cstring>
#include <sstream>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {
namespace {

/// The rank pictures of a reply's sixteen rows.
constexpr const char* kRankIcons = "1 3 5 3 5 2 6 3 2 5 3 2 5 3 3 4";

} // namespace

const char* member_action_type(MemberAction action) noexcept {
    switch (action) {
    case MemberAction::boot:
    case MemberAction::reject:
        return "Boot";
    case MemberAction::champion:
        return "SetChampion";
    case MemberAction::accept:
        return "Accept";
    case MemberAction::invite:
        return "Nominate";
    }
    return "";
}

std::string member_question(MemberAction action, const std::string& name) {
    switch (action) {
    case MemberAction::boot:
        return "Boot User: " + name + "?";
    case MemberAction::champion:
        return "Make " + name + " the house champion?";
    case MemberAction::accept:
        return "Accept " + name + " into your house?";
    case MemberAction::reject:
        return "Reject " + name + " from your house?";
    case MemberAction::invite:
        return "Invite " + name + " into your House?\n\nYou will be notified when " + name +
               " accepts/rejects your invitation.";
    }
    return {};
}

const char* member_failure(const char* type) noexcept {
    constexpr struct {
        const char* type;
        const char* text;
    } failures[] = {
        {"Accept",
         "Unable to accept this user into your house at this time. Please try again later."},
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
            return failure.text;
    return "Unable to set House Member data. Please try again later.";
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

int32_t reply_number(const HouseReply& reply, const char* key) noexcept {
    const char* text = reply_text(reply, key);
    return text != nullptr ? static_cast<int32_t>(std::strtol(text, nullptr, 10)) : 0;
}

uint32_t reply_id(const HouseReply& reply, const char* key) noexcept {
    const char* text = reply_text(reply, key);
    return text != nullptr ? static_cast<uint32_t>(std::strtoul(text, nullptr, 16)) : 0;
}

void read_members(const HouseReply& reply, std::vector<HouseMember>& members) {
    const auto column = [&](const char* key) {
        const char* text = reply_text(reply, key);
        return std::istringstream(text != nullptr ? text : "");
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
