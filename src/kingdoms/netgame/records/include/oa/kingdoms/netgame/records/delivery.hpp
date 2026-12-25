// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/kingdoms/core/game.h"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/sim/combat/announcements.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/class_motion.hpp"
#include "oa/kingdoms/sim/movement/goals.hpp"
#include "oa/kingdoms/sim/movement/grades.hpp"
#include "oa/kingdoms/sim/orders/issue_orders.hpp"
#include "oa/netgame/transport/bitstream.hpp"
#include "oa/netgame/transport/condenser.hpp"
#include "oa/netgame/transport/session.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

namespace oa::kingdoms::netgame::records {

/// The shared lengths and phases do not initialise receive storage or handlers.
inline constexpr std::array<std::string_view, 1> delivery_not_implemented = {
    "net_init_packet_field_table",
};

/// Lobby, queue and loading operations. Each missing operation is fatal when reached.
struct RecordHooks {
    void* context{};
    /// Sends a datagram using the session's current mode. Zero means success.
    decltype(&oa::netgame::session::session_send) send{oa::netgame::session::session_send};
    /// Sends to one id and returns the full delivery result.
    uint32_t (*directed)(void*, uint32_t, uint32_t, std::span<const uint8_t>){};
    /// Appends to the broadcast channel and returns its full result.
    uint32_t (*enqueue)(void*, uint32_t, std::span<const uint8_t>){};
    /// Flushes all occupied channels, forcing pending sends when requested.
    void (*flush)(void*, uint32_t force){};
    /// Closes the session and clears the match send bit.
    void (*close_session)(void*, KingdomsGame&){};
    /// Returns loading progress in the low byte.
    uint8_t (*progress)(void*){};
    /// Reads the mission's ready byte.
    uint8_t (*ready)(void*, oa_ref32 mission){};
    /// Keeps a local record when a skirmish is being recorded with no network.
    void (*record_local)(void*, uint8_t, std::span<const uint8_t>){};
};

/// Delivery state for one match.
struct RecordSession {
    KingdomsGame& game;
    RecordHooks hooks{};
    oa::netgame::session::Session delivery{};

    oa::netgame::TrafficStats traffic{};
    bool queued{};
    bool relay{};
};

/// Sends one record to one remote seat without guaranteed delivery.
/// @param[in,out] session match and delivery state, restored to its prior mode
/// @param sender local player id
/// @param target remote player id
/// @param bytes complete record including the type byte
/// @return directed send result
uint32_t net_send_directed_unguaranteed(
    RecordSession& session, uint32_t sender, uint32_t target, std::span<const uint8_t> bytes
);

/// Sends one record to one remote seat with guaranteed delivery.
/// @param[in,out] session match and delivery state, restored to its prior mode
/// @param sender local player id
/// @param target remote player id
/// @param bytes complete record including the type byte
/// @return directed send result
uint32_t net_send_directed_guaranteed(
    RecordSession& session, uint32_t sender, uint32_t target, std::span<const uint8_t> bytes
);

/// Broadcasts from a local seat in the current delivery mode.
/// @param[in,out] session match, queues and traffic counters
/// @param sender local player id
/// @param bytes complete record including the type byte
/// @return zero for a rejected sender or failed send, one for success
/// @quirk Disabled sends and relays report success, even when a directed send fails.
uint32_t
net_broadcast_record(RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes);

/// Broadcasts one record with guaranteed delivery.
/// @param[in,out] session match and delivery state, restored to its prior mode
/// @param sender local player id
/// @param bytes complete record including the type byte
/// @return broadcast result
uint32_t
net_broadcast_guaranteed(RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes);

/// Broadcasts one record without guaranteed delivery.
/// @param[in,out] session match and delivery state, restored to its prior mode
/// @param sender local player id
/// @param bytes complete record including the type byte
/// @return broadcast result
uint32_t
net_broadcast_unguaranteed(RecordSession& session, uint32_t sender, std::span<const uint8_t> bytes);

/// Releases receive storage before closing the match session.
/// @param[in,out] session match whose packet reference is cleared
/// @param[in,out] packets owned buffers indexed by one-based packet references
void net_free_packet_buffer(RecordSession& session, std::span<std::unique_ptr<uint8_t[]>> packets);

/// Releases the temporary seat's setup and sight storage, in that order.
/// @param player temporary seat whose one-based references remain unchanged
/// @param[in,out] setups setup slots
/// @param[in,out] sight visibility map slots
void net_release_player_buffers(
    const KingdomsPlayer& player,
    std::span<std::unique_ptr<KingdomsPlayerInfo>> setups,
    std::span<std::unique_ptr<uint8_t[]>> sight
);

/// Expires at most one message once its last visible tick has passed.
/// @param[in,out] game match containing the message ring and simulation clock
/// @param delay additional seconds the message stays visible
/// @return one if a message expired, zero otherwise
uint32_t net_advance_message_ring(KingdomsGame& game, uint32_t delay);

#pragma pack(push, 1)

/// Progress and readiness announced together during loading.
struct LoadRecord {
    uint8_t type{};
    uint8_t progress{};
    uint8_t ready{};
};

/// Unit and three little-endian world coordinates.
struct PositionRecord {
    uint8_t type{};
    uint8_t slot[2]{};
    uint8_t x[4]{};
    uint8_t y[4]{};
    uint8_t z[4]{};
};

/// Unit slot and terminated given name.
struct NameRecord {
    uint8_t type{};
    uint8_t slot[2]{};
    char text[32]{};
};

#pragma pack(pop)
OA_ASSERT_SIZE(LoadRecord, 3);
OA_ASSERT_OFFSET(LoadRecord, type, 0);
OA_ASSERT_OFFSET(LoadRecord, progress, 1);
OA_ASSERT_OFFSET(LoadRecord, ready, 2);
OA_ASSERT_SIZE(PositionRecord, 15);
OA_ASSERT_OFFSET(PositionRecord, type, 0);
OA_ASSERT_OFFSET(PositionRecord, slot, 1);
OA_ASSERT_OFFSET(PositionRecord, x, 3);
OA_ASSERT_OFFSET(PositionRecord, y, 7);
OA_ASSERT_OFFSET(PositionRecord, z, 11);
OA_ASSERT_SIZE(NameRecord, 35);
OA_ASSERT_OFFSET(NameRecord, type, 0);
OA_ASSERT_OFFSET(NameRecord, slot, 1);
OA_ASSERT_OFFSET(NameRecord, text, 3);

/// Stores one name per unit slot, including the terminator. Zero length means free.
struct GivenName {
    char text[32]{};
    uint8_t length{};
};

/// Announces progress from every occupied local or computer seat.
/// @param[in,out] session match whose local load states are updated
void net_broadcast_load_state(RecordSession& session);

/// Moves a unit before broadcasting its position through the local route.
/// @param[in,out] session match and delivery state
/// @param[in,out] unit unit to move
/// @param x world x in 16.16 units
/// @param y world height in 16.16 units
/// @param z world z in 16.16 units
/// @param world map and unit tables
/// @param hooks footprint changes
void net_send_unit_position(
    RecordSession& session,
    KingdomsUnit& unit,
    int32_t x,
    int32_t y,
    int32_t z,
    const sim::map::MapWorld& world,
    const sim::map::FootprintHooks& hooks
);

/// Replaces a unit's given name and optionally announces it from the owning seat.
/// @param[in,out] session match and delivery state
/// @param[in,out] unit unit whose name slot is replaced
/// @param[in,out] names one name per unit, addressed by the one-based unit slot
/// @param text terminated name, at most 31 characters retained
/// @param announce nonzero to broadcast
void net_send_unit_name(
    RecordSession& session,
    KingdomsUnit& unit,
    std::span<GivenName> names,
    const char* text,
    uint8_t announce
);

#pragma pack(push, 1)

/// Stores the host's assignment across retries until every seat has acknowledged it.
struct StartRoster {
    uint32_t starts[OA_KINGDOMS_PLAYER_COUNT]{};
    uint32_t assigned{};
};

/// Identifies a seat by its four little-endian bytes and gives it a start or the empty marker.
struct RosterEntry {
    uint8_t id[4]{};
    uint8_t start{};
};

/// Lists all seats in slot order, including those without a start.
struct RosterRecord {
    uint8_t type{};
    RosterEntry entries[OA_KINGDOMS_PLAYER_COUNT]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(StartRoster, 44);
OA_ASSERT_OFFSET(StartRoster, starts, 0);
OA_ASSERT_OFFSET(StartRoster, assigned, 40);
OA_ASSERT_SIZE(RosterEntry, 5);
OA_ASSERT_OFFSET(RosterEntry, id, 0);
OA_ASSERT_OFFSET(RosterEntry, start, 4);
OA_ASSERT_SIZE(RosterRecord, 51);
OA_ASSERT_OFFSET(RosterRecord, type, 0);
OA_ASSERT_OFFSET(RosterRecord, entries, 1);

/// Resolves lobby state when exchanging the start roster.
struct RosterHooks {
    void* context{};
    /// Resolves a seat's setup slot. Required for host and start selection.
    const KingdomsPlayerInfo& (*player_info)(void*, oa_ref32){};
};

/// Assigns the host's starts once, resends unacknowledged rosters and announces loading.
///
/// @param[in,out] session match seats, acknowledgements and delivery services
/// @param[in,out] roster start assignments retained by the host between calls
/// @param[in,out] seed match state for the 15-bit random draws
/// @param hooks resolver for player setup records
/// @return one if all remote seats have loaded and the host has all roster replies, zero otherwise
/// @quirk Guests announce loading even while waiting. The host waits for every reply first.
uint32_t net_send_loaded_and_roster(
    RecordSession& session, StartRoster& roster, uint32_t& seed, const RosterHooks& hooks
);

/// The goal on a local flyer, or space for a remote flyer's one goal.
/// For a read the owner offers one slot, with storage for each supported
/// kind. A missing storage pointer means that kind could not be allocated.
struct FlyerGoalSlot {
    oa_ref32 slot{};
    sim::map::FlyingGoal* target{};
    sim::map::FlyingGoal::Seek* sliding{};
};

/// Operations on flying goals supplied by the order and movement systems.
/// Each call must be set on the paths that use it. An unset call ends the match.
struct FlyerGoalHooks {
    void* context{};
    /// Queries the goal. The full result is 2 for a target and 3 for a sliding point.
    uint32_t (*kind)(void* context, oa_ref32 goal){};
    /// Drops the goal's link and returns its slot when the low release bit is set.
    void (*drop)(void* context, oa_ref32 goal, uint8_t release){};
};

/// Writes a flying goal followed by the unit's motion mode.
/// @param[in,out] flyer local navigator whose change flag and last sent mode are updated
/// @param motion motion of the navigator's unit
/// @param goal storage of the navigator's current goal
/// @param followed unit followed by a target goal, or null for no target
/// @param[in,out] writer record stream, with overflow reported in its error field
/// @param hooks goal kind query
/// @quirk An unrecognised goal writes only the mode, without a goal tag.
void net_write_unit_child_bits(
    sim::movement::LocalFlyer& flyer,
    const sim::movement::Motion& motion,
    const FlyerGoalSlot& goal,
    const KingdomsUnit* followed,
    oa::netgame::BitWriter& writer,
    const FlyerGoalHooks& hooks
);

/// Replaces a remote flying goal and applies the motion mode that follows it.
/// @param[in,out] flyer remote navigator whose old goal is released first
/// @param[in,out] unit unit steered by the navigator
/// @param[in,out] motion motion of that unit
/// @param game current match
/// @param links records named by the unit
/// @param units unit window for following a target
/// @param[in,out] goal storage offered for the new goal
/// @param[in,out] reader record stream
/// @param hooks goal release operation
/// @param targets target link operations
/// @param activity activity notification for a change of mode
/// @return false if the stream ended early
/// @quirk If goal storage is unavailable, the next two bits still set the mode.
[[nodiscard]] bool net_read_unit_child_bits(
    sim::movement::RemoteFlyer& flyer,
    KingdomsUnit& unit,
    sim::movement::Motion& motion,
    const KingdomsGame& game,
    const sim::movement::UnitLinks& links,
    sim::map::UnitWindow units,
    FlyerGoalSlot goal,
    oa::netgame::BitReader& reader,
    const FlyerGoalHooks& hooks,
    const sim::movement::GoalHooks& targets,
    const sim::movement::ClassMotionHooks& activity
);

#pragma pack(push, 1)

/// Transfers a unit to a new owner. Each multi-byte field is little-endian.
struct UnitConvertRecord {
    uint8_t type{};
    uint8_t slot[2]{};
    uint8_t new_owner[4]{};
    uint8_t build[4]{};
    uint8_t health[4]{};
    uint8_t bank[2]{};
    uint8_t heading[2]{};
    uint8_t pitch[2]{};
};

#pragma pack(pop)

OA_ASSERT_SIZE(UnitConvertRecord, 21);
OA_ASSERT_OFFSET(UnitConvertRecord, type, 0);
OA_ASSERT_OFFSET(UnitConvertRecord, slot, 1);
OA_ASSERT_OFFSET(UnitConvertRecord, new_owner, 3);
OA_ASSERT_OFFSET(UnitConvertRecord, build, 7);
OA_ASSERT_OFFSET(UnitConvertRecord, health, 11);
OA_ASSERT_OFFSET(UnitConvertRecord, bank, 15);
OA_ASSERT_OFFSET(UnitConvertRecord, heading, 17);
OA_ASSERT_OFFSET(UnitConvertRecord, pitch, 19);

/// Calls for changes of ownership. An unset call is fatal when reached.
struct ConvertHooks {
    void* context{};
    /// Places the unit through the current match and returns its slot or null on failure.
    decltype(&sim::core::units::sim_place_unit) place{sim::core::units::sim_place_unit};
    /// Removes the old unit through the match's combat announcements.
    decltype(&sim::combat::net_send_weapon_hit) hit{sim::combat::net_send_weapon_hit};
    /// Applies the activity mask and starts the corresponding scripts.
    decltype(&sim::orders::net_send_unit_activity) activity{sim::orders::net_send_unit_activity};
    /// Notifies both lists of the mission-end object about the old unit. Null ends play.
    void (*mission_convert)(void*, oa_ref32 mission_end, KingdomsUnit& unit){};
};

/// Transfers a live unit, broadcasting a request when the new owner is remote.
///
/// @param[in,out] session match seats and network delivery
/// @param[in,out] combat placement, hits and changes of activity in the same match
/// @param hooks mission notification, placement, combat and activity operations
/// @param[in,out] unit original unit to release on a local request
/// @param target seat receiving the unit
/// @param incoming complete conversion record, null for a local request
/// @return new slot on this machine, or zero if no unit was placed
/// @quirk Only a local request applies a hit to remove the original. Its build
///        remainder travels as an integer truncated toward zero.
[[nodiscard]] uint16_t net_send_unit_convert(
    RecordSession& session,
    sim::combat::Announcements& combat,
    const ConvertHooks& hooks,
    KingdomsUnit& unit,
    const KingdomsPlayer& target,
    const UnitConvertRecord* incoming
);

} // namespace oa::kingdoms::netgame::records
