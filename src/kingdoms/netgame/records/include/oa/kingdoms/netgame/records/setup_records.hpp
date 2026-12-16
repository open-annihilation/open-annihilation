// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Path packing and the setup records a seat sends before play.
#pragma once

#include "oa/kingdoms/core/game.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/netgame/match_records/seats.hpp"
#include "oa/netgame/transport/bitstream.hpp"

#include <array>
#include <string_view>

namespace oa::kingdoms::sim::movement {
struct Motion;
struct Navigator;
} // namespace oa::kingdoms::sim::movement

namespace oa::kingdoms::sim::orders {
struct SquadSlot;
}

namespace oa::kingdoms::netgame::records {

inline constexpr std::array<std::string_view, 0> setup_not_implemented{};

struct Session;

/// Free, local, computer and closed statuses, followed by the absent id.
inline constexpr oa::netgame::match_records::SeatRules setup_seat_rules{0, 1, 2, 4, UINT32_MAX};

/// Reads Kingdoms seats for the shared match rules.
struct SetupSeatAccess {
    /// Returns the network id.
    static uint32_t id(const KingdomsPlayer& p) { return p.directplay_id; }

    /// Returns the seat's role.
    static uint8_t status(const KingdomsPlayer& p) { return p.status; }

    /// Returns the occupied word.
    static uint32_t in_use(const KingdomsPlayer& p) { return p.occupied; }
};

/// Finds the player whose last unit was removed in a network match.
/// @param game live seats and the local player's notice gate
/// @param id network id of the owner
/// @return the player to announce, or null for a suppressed or unknown player
[[nodiscard]] KingdomsPlayer* net_death_notice_player(KingdomsGame& game, uint32_t id);

namespace wire {
#pragma pack(push, 1)

/// A directed copy of one seat's complete setup.
struct PlayerSetup {
    uint8_t type{};
    KingdomsPlayerInfo info{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(PlayerSetup, 157);
OA_ASSERT_OFFSET(PlayerSetup, type, 0);
OA_ASSERT_OFFSET(PlayerSetup, info, 1);
} // namespace wire

/// @param nav ground path with the last transmitted blockage
/// @param motion current motion of its unit
/// @return one if the path was edited or the blocked state changed, zero otherwise
[[nodiscard]] uint32_t
net_path_changed(const sim::movement::Navigator& nav, const sim::movement::Motion& motion) noexcept;

/// Appends a ground path to the unit-state stream and acknowledges its change.
///
/// @param[in,out] nav navigator whose blocked and changed marks are updated
/// @param unit owner of the navigator
/// @param motion current motion and stopping heading of the unit
/// @param definition unit type used to choose ground or water speed
/// @param seat resolved owner of the squad, or null for no owner
/// @param squads seat's squad slots, including slot zero, or null for no table
/// @param game match supplying the map dimensions in world units
/// @param x_bits bit count of a map column
/// @param z_bits bit count of a map row
/// @param[in,out] writer caller's word stream, with overflow reported in its error field
/// @quirk Each axis independently falls back to the original signed coordinate
///        when the footprint adjustment takes it outside the map.
void net_pack_path_state(
    sim::movement::Navigator& nav,
    const KingdomsUnit& unit,
    const sim::movement::Motion& motion,
    const KingdomsUnitDef& definition,
    const KingdomsPlayer* seat,
    const sim::orders::SquadSlot* squads,
    const KingdomsGame& game,
    unsigned x_bits,
    unsigned z_bits,
    oa::netgame::BitWriter& writer
);

/// Finds the network id of the first seat with a host mark.
/// @param session match and resolved setup blocks
/// @return host id or the absent id
/// @quirk A mark on a free seat ends the search and yields the absent id.
[[nodiscard]] uint32_t net_setup_host_id(const Session& session);

/// Requests missing machine groups before play, assigning group one locally on the host.
/// @param[in,out] session seats, setup blocks and directed delivery service
/// @quirk Mirrored seats request their existing group even on the host.
void net_exchange_machine_group(Session& session);

/// Sends changed setup blocks from this machine to each mirrored seat.
///
/// With sending enabled, updates the per-peer checksums before each send
/// and processes the outstanding machine groups after the last sender.
/// @param[in,out] session match, resolved setup blocks, checksums and directed delivery service
void net_send_player_setup(Session& session);

} // namespace oa::kingdoms::netgame::records
