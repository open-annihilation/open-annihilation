// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The type byte of every record this game handles. `kingdoms_record_layout` gives the length
// of each and the phases that accept it.
#pragma once

#include <cstdint>

namespace oa::kingdoms::netgame::records::record_type {

inline constexpr uint8_t ping = 0x02;
inline constexpr uint8_t chat = 0x05;
inline constexpr uint8_t spawn = 0x06;      ///< a new unit
inline constexpr uint8_t carry = 0x07;      ///< a unit is picked up or set down
inline constexpr uint8_t hit = 0x08;        ///< damage to a unit
inline constexpr uint8_t death = 0x09;      ///< a unit's death
inline constexpr uint8_t unit_name = 0x0a;  ///< the given name of one unit
inline constexpr uint8_t projectile = 0x0b; ///< a shot in flight
inline constexpr uint8_t feature = 0x0c;    ///< a map feature burns, goes or comes back
inline constexpr uint8_t tile_damage = 0x0d;
inline constexpr uint8_t script = 0x0e; ///< a unit script starts
inline constexpr uint8_t aim = 0x0f;
inline constexpr uint8_t fire = 0x10;
inline constexpr uint8_t activity = 0x11;   ///< a unit's activity mask
inline constexpr uint8_t completion = 0x12; ///< a unit is built
inline constexpr uint8_t conversion = 0x13; ///< a unit goes to another player
inline constexpr uint8_t loaded = 0x14;     ///< a player has loaded the battle
inline constexpr uint8_t team = 0x15;
inline constexpr uint8_t colour_request = 0x16;
inline constexpr uint8_t colour_reply = 0x17;
inline constexpr uint8_t speed = 0x18; ///< the game speed or the pause
inline constexpr uint8_t reject = 0x19;
inline constexpr uint8_t disconnect = 0x1a;
inline constexpr uint8_t frame_range = 0x1b;
inline constexpr uint8_t roster = 0x1c; ///< the starting place of every seat
inline constexpr uint8_t roster_reply = 0x1d;
inline constexpr uint8_t player_setup = 0x1e;
inline constexpr uint8_t group_request = 0x1f; ///< asks the host for a machine number
inline constexpr uint8_t group_reply = 0x20;
inline constexpr uint8_t alliance = 0x21;
inline constexpr uint8_t mismatch = 0x23;      ///< a player whose game files differ
inline constexpr uint8_t player_status = 0x24; ///< a player's kills, losses and score
inline constexpr uint8_t player_status_reply = 0x25;
inline constexpr uint8_t load_state = 0x26; ///< how far a player has loaded
inline constexpr uint8_t shared_counter = 0x27;
inline constexpr uint8_t mana = 0x28;          ///< mana given to another player
inline constexpr uint8_t unit_position = 0x29; ///< a unit is set down at a place
inline constexpr uint8_t finish = 0x2a;        ///< the match is won or lost
inline constexpr uint8_t unit_state = 0x2c;    ///< units on the move and one whole unit
inline constexpr uint8_t unit_names = 0x2d;    ///< the units a player's game has
inline constexpr uint8_t file_transfer = 0x2e;

} // namespace oa::kingdoms::netgame::records::record_type
