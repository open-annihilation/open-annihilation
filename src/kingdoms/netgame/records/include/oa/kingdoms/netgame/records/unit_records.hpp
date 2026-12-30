// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/net.h"
#include "oa/kingdoms/netgame/records/delivery.hpp"

#include <cstdint>
#include <span>

namespace oa::kingdoms::netgame::records {

#pragma pack(push, 1)

/// One terminated catalogue key.
struct UnitName {
    char text[sizeof(KingdomsUnitDef::unitname)]{};
};

/// Prefix of a variable record. The little-endian length includes the prefix.
struct UnitRecordHeader {
    uint8_t type{};
    uint8_t length[2]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(UnitName, 32);
OA_ASSERT_OFFSET(UnitName, text, 0);
OA_ASSERT_SIZE(UnitRecordHeader, 3);
OA_ASSERT_OFFSET(UnitRecordHeader, type, 0);
OA_ASSERT_OFFSET(UnitRecordHeader, length, 1);

/// The most unit names a store keeps of another player. A player can have more units than this
/// machine, and the exchange must still end for the two lists to be compared.
inline constexpr size_t most_unit_names = 4096;

/// The owner supplies one slot per possible definition in the seat's catalogue.
struct UnitNameList {
    std::span<UnitName> storage{};
    KingdomsUnitListSlot& slots; ///< one-based, with a past-the-end slot
};

/// Catalogue and loading services. An unset operation ends the match when needed.
struct UnitNameHooks {
    void* context{};
    /// Fills the local list in catalogue order, updating its count. Null is fatal.
    void (*filter)(void*, UnitNameList){};
    /// Waits the requested milliseconds during loading. Null is fatal while waiting.
    void (*wait)(void*, uint32_t){};
};

/// One exchange per match. Setup records and list storage stay in seat order across restarts.
struct UnitNameExchange {
    RecordSession& session;
    const sim::core::units::MissionHeader& mission;
    std::span<const KingdomsNetPlayerSetup, OA_KINGDOMS_PLAYER_COUNT> setup;
    UnitNameHooks hooks{};
    /// One store per seat: the local one for this machine's definitions, the others for
    /// `most_unit_names` or more.
    std::span<UnitName> storage[OA_KINGDOMS_PLAYER_COUNT]{};
    KingdomsUnitList list{}; ///< zero is the next name to broadcast
    bool active{};
};

/// Collects the local catalogue and marks the local seat ready in both directions.
/// @param[in,out] exchange match and ten catalogue stores
void net_init_unit_names(UnitNameExchange& exchange);

/// Opens the exchange once per loading session.
/// @param[in,out] exchange match and reusable catalogue stores
void net_start_unit_names(UnitNameExchange& exchange);

/// Finds the first occupied local or participating remote seat still sending names.
/// @param exchange active catalogue exchange
/// @return player name in the match, or null when no seat is pending
[[nodiscard]] const char* net_pending_unit_name_player(const UnitNameExchange& exchange);

/// Tests whether every participating seat has sent its finish marker.
/// @param exchange active catalogue exchange
/// @return true when no player is pending
[[nodiscard]] bool net_unit_names_ready(const UnitNameExchange& exchange);

/// Looks up the player delaying loading if a catalogue exchange is open.
/// @param exchange match exchange
/// @return pending player name or null
[[nodiscard]] const char* net_waiting_unit_name_player(const UnitNameExchange& exchange);

/// Folds a seat's name hashes and includes the name count.
/// @param exchange match catalogues
/// @param seat index of the seat to check
/// @return mixed checksum with the count in its low word
[[nodiscard]] uint32_t net_checksum_unit_names(const UnitNameExchange& exchange, uint8_t seat);

/// Sends finish markers to acknowledged peers and broadcasts the next eight names if needed.
/// @param[in,out] exchange match delivery state and next local name
/// @quirk A failed broadcast leaves the cursor at the start of the attempted batch.
void net_send_unit_name_list(UnitNameExchange& exchange);

/// Waits for the other seats and appends names common to all participating catalogues.
/// @param[in,out] exchange match and loading services
/// @param[in,out] output room for the local catalogue in addition to existing entries
void net_match_watcher_names(UnitNameExchange& exchange, UnitNameList output);

/// Applies a finish marker, checksum or terminated list and replies to lists with a checksum.
/// @param[in,out] exchange active catalogues and delivery state
/// @param seat sending seat index
/// @param payload bytes following the record length
/// @return false for an invalid seat, a malformed name list or more names than the seat's store
/// holds
[[nodiscard]] bool net_handle_unit_name_list(
    UnitNameExchange& exchange, uint8_t seat, std::span<const uint8_t> payload
);

/// Opens the exchange on demand and applies one complete unit-name record.
/// @param[in,out] exchange match and catalogue stores
/// @param record framed unit-name message
/// @param seat sending seat index
/// @return false for a malformed message, an invalid seat or a list too long for its store
[[nodiscard]] bool net_accept_unit_name_list(
    UnitNameExchange& exchange, std::span<const uint8_t> record, uint8_t seat
);

/// Match operations on a unit or its motion navigator. Missing operations are fatal when reached.
struct UnitStateHooks {
    void* context{};
    /// Reads the unit's signed veteran level. The record uses four bits. Null is fatal.
    int32_t (*veteran_level)(void*, const KingdomsUnit&){};
    /// Queries the navigator for a delta. Any nonzero word means changed. Null is fatal.
    uint32_t (*changed)(void*, oa_ref32){};
    /// Appends the navigator's delta and consumes its change marks. Null is fatal.
    void (*write_delta)(void*, oa_ref32, oa::netgame::BitWriter&){};
};

/// Tracks the next candidate independently for each playable seat.
struct UnitStateCursors {
    int32_t next[OA_KINGDOMS_PLAYER_COUNT]{};
};

/// Appends one complete unit, a dying marker or an empty type to the state stream.
/// @param[in,out] writer bounded match bit stream
/// @param game match supplying the type width in bits
/// @param unit selected unit or null for an empty slot
/// @param links resolved references of the selected unit
/// @param hooks veteran level query
void net_write_unit_full_state(
    oa::netgame::BitWriter& writer,
    const KingdomsGame& game,
    const KingdomsUnit* unit,
    const sim::movement::UnitLinks& links,
    const UnitStateHooks& hooks
);

/// Broadcasts movement changes and one full unit for a seat simulated here.
/// @param[in,out] session match delivery state
/// @param[in,out] cursors per-seat candidate positions
/// @param[in,out] player sending seat whose body tick is updated
/// @param settings match settings containing the full-state rotation period
/// @param units inclusive unit window of the sender
/// @param links resolved unit links in window order
/// @param hooks navigator operations and veteran level query
/// @quirk Reaching 96 bytes after a delta leaves its unit selected for the next call.
void net_send_unit_state(
    RecordSession& session,
    UnitStateCursors& cursors,
    KingdomsPlayer& player,
    const KingdomsMatchSettings& settings,
    sim::map::UnitWindow units,
    std::span<const sim::movement::UnitLinks> links,
    const UnitStateHooks& hooks
);

} // namespace oa::kingdoms::netgame::records
