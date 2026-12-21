// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// What the house screens say and how they read the server's answers.
#pragma once

#include "oa/boneyards/service.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace oa::boneyards::kingdoms_ui_screens_by_houses {

/// What a house's leader can do with one member, and the invitation any member
/// can send a player in no house.
enum class MemberAction : uint8_t { boot, champion, accept, reject, invite };

/// Returns the request's word for an action. Rejecting a player boots them.
[[nodiscard]] const char* member_action_type(MemberAction action) noexcept;

/// Returns the question asked before an action is sent.
[[nodiscard]] std::string member_question(MemberAction action, const std::string& name);

/// Returns what the player reads when the server did not carry out a request.
/// @param type the request's word, as the answer names it; may be null
[[nodiscard]] const char* member_failure(const char* type) noexcept;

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
[[nodiscard]] int32_t reply_number(const HouseReply& reply, const char* key) noexcept;

/// Returns an identifier of a house reply, which is written in hexadecimal; 0 when it has none.
[[nodiscard]] uint32_t reply_id(const HouseReply& reply, const char* key) noexcept;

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
void read_members(const HouseReply& reply, std::vector<HouseMember>& members);

/// Returns what a player outside every house reads.
/// @param pending the player waits for a house to take them in
/// @param may_create the player's rank is high enough to create one
[[nodiscard]] std::string membership_message(bool pending, bool may_create);

} // namespace oa::boneyards::kingdoms_ui_screens_by_houses
