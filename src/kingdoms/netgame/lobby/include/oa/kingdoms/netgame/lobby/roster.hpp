// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Seat setup and saved controllers for the Kingdoms battle room.
#pragma once

#include "oa/data/save_bank/bank.hpp"
#include "oa/kingdoms/core/game.h"

#include <cstdint>

namespace oa::kingdoms::netgame::lobby {

#pragma pack(push, 1)

/// Per-seat assignments in the match block between input and music.
struct RosterAssignments {
    uint8_t before_seats[56]{};
    uint32_t seats[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
    uint8_t after_seats[32]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(RosterAssignments, 132);
OA_ASSERT_OFFSET(RosterAssignments, before_seats, 0);
OA_ASSERT_OFFSET(RosterAssignments, seats, 56);
OA_ASSERT_OFFSET(RosterAssignments, after_seats, 100);
static_assert(sizeof(KingdomsGame::block_after_input_block) == sizeof(RosterAssignments));

/// Supplies the match services used while setting up the player roster.
struct RosterHooks {
    /// Owner of the match services.
    void* context{};
    /// Resolves a seat's player_info reference. A missing lookup or result ends the game.
    KingdomsPlayerInfo* (*info_for)(void* context, oa_ref32 reference){};
    /// Sets the seat's status byte and, unless the full controller is 3, its setup role.
    /// The seat is the object. There is no result. A missing call ends the game.
    void (*set_status)(void* context, KingdomsPlayer& seat, int32_t controller){};
    /// Reads the full first word of the mission object. A missing call ends the game.
    uint32_t (*mission_kind)(void* context, oa_ref32 mission){};
    /// Returns the localised text or the key itself. A missing lookup ends the game.
    const char* (*lookup)(void* context, const char* key){};
    /// Clears both message ring cursors. A missing call ends the game.
    void (*clear_chat)(void* context, KingdomsGame& game){};
};

/// Prepares a seat and chooses its name from the mission and controller.
///
/// @param[in,out] game match holding the seat and its side names
/// @param slot seat index, 0 through 9 or the spare record at 10
/// @param controller signed controller code for the seat
/// @param side side index, or a negative value to retain the current side
/// @param name computer name, or null to look up the side name
/// @param profile local player's profile name, or null for an empty name
/// @param hooks match services and player-info lookup
/// @quirk A profile can fill all 32 bytes without a terminator. Computer names
///        have room for 15 characters and a terminator.
void net_init_named_seat(
    KingdomsGame& game,
    uint8_t slot,
    int8_t controller,
    int8_t side,
    const char* name,
    const char* profile,
    const RosterHooks& hooks
);

/// Resets all eleven records, preserving each seat's player-info reference.
///
/// @param[in,out] game match whose seat records and alliance rows are reset
/// @param joined nonzero when the current session keeps its chat
/// @param hooks match services and player-info lookup
void net_reset_player_roster(KingdomsGame& game, uint8_t joined, const RosterHooks& hooks);

/// Applies saved controllers to the ten playing seats in index order.
///
/// @param[in,out] game match receiving controllers and computer names
/// @param[in,out] bank saved game whose player accounts are opened or created
/// @param hooks match services
/// @quirk A present but empty Name takes precedence over Side.
void net_load_seat_controllers(
    KingdomsGame& game, oa::data::save_bank::Bank& bank, const RosterHooks& hooks
);

} // namespace oa::kingdoms::netgame::lobby
