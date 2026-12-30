// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the house screens say and how they read the server's answers.
#pragma once

#include "oa/boneyards/screens/profile.hpp"
#include "oa/boneyards/service.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {

/// What a house's leader can do with one member, the invitation any member can
/// send a player in no house, and what players do about themselves: accept or
/// decline an invitation, or leave their house.
enum class MemberAction : uint8_t {
    boot,
    champion,
    leader,
    reject,
    invite,
    accept,
    decline,
    leave
};

/// Returns the request's word for an action. Rejecting a player boots them, and
/// so does a player who declines.
[[nodiscard]] const char* member_action_type(MemberAction action) noexcept;

/// Returns the word the server answers an action with: a boot of someone who is
/// not a member yet is a rejection.
[[nodiscard]] std::string_view answered_type(MemberAction action) noexcept;

/// Returns the question asked before a leader's action or an invitation is sent.
/// @param name the member or the player it is about
/// @return the question; empty for an action players take about themselves
[[nodiscard]] std::string member_question(MemberAction action, const std::string& name);

/// Who leads a house once the player has left it.
enum class Successor : uint8_t {
    unchanged, ///< the player does not lead it
    champion,
    first_joined,
    nobody ///< the player is its only member
};

/// Returns the question asked before a player leaves their house.
[[nodiscard]] std::string leave_question(std::string_view house, Successor successor);

/// Returns the question asked before a leader rejects everyone who waits.
[[nodiscard]] std::string reject_all_question();

/// Reads the house that invites the player from their own profile.
/// @param profile the answer's fields
/// @return the house; its id is 0 when the profile names none
[[nodiscard]] HouseInvitation profile_invitation(const screens::ProfileFields& profile);

/// Returns what a player whom a house has invited reads.
/// @param house the house's name
/// @param told the server's own sentence about it; empty for the game's
/// @param may_create the player's rank is high enough to create a house
[[nodiscard]] std::string
invitation_message(std::string_view house, const std::string& told, bool may_create);

/// Returns what the player reads when the server did not carry out a request.
/// @param type the request's word, as the answer names it; may be null
[[nodiscard]] const char* member_failure(const char* type);

/// Returns what the player reads when the server did not take a refusal of an
/// invitation, whose answer names it as a leader's.
[[nodiscard]] const char* decline_failure();

/// Returns what the player reads when the server did not create their house.
/// @param result the answer's reason: -1 for the crest, -2 for the name, -3 for both
[[nodiscard]] const char* creation_failure(int32_t result) noexcept;

/// The bits of a member's status.
namespace member_status {
inline constexpr uint32_t leader = 0x01;
inline constexpr uint32_t champion = 0x02;
inline constexpr uint32_t online = 0x08;
inline constexpr uint32_t pending = 0x10;
} // namespace member_status

/// One row of a house's member list.
struct HouseMember {
    uint32_t user_id{};
    std::string name{};
    int32_t rank_icon{}; ///< place in the list of Crusades rank pictures
    uint32_t status{};   ///< member_status bits
};

/// Returns a number of a house reply; 0 when it has none.
[[nodiscard]] int32_t reply_number(const ServiceAnswer& reply, const char* key) noexcept;

/// Returns an identifier of a house reply, which is written in hexadecimal; 0 when it has none.
[[nodiscard]] uint32_t reply_id(const ServiceAnswer& reply, const char* key) noexcept;

/// Adds the members one house_members reply lists.
///
/// The reply holds one list for each column, its entries separated by spaces,
/// and the rows end with the shortest. The numbers are hexadecimal. A status
/// is one character whose code is the member_status bits. The rank pictures
/// are always the same sixteen: the reply's own are never used, so a reply
/// lists sixteen members at most.
///
/// @param reply the reply
/// @param[in,out] members receives the rows
void read_members(const ServiceAnswer& reply, std::vector<HouseMember>& members);

/// Returns what a player outside every house reads.
/// @param pending the player waits for a house to take them in
/// @param may_create the player's rank is high enough to create one
[[nodiscard]] std::string membership_message(bool pending, bool may_create);

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
