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

#include <cstdint>
#include <span>

namespace oa::kingdoms::netgame::records {

namespace wire {
struct ConvertMessage;
}

/// Lobby, queue and loading operations. Each missing operation is fatal when reached.
struct RecordHooks {
    void* context{};
    /// Sends a datagram using the session's current mode. Zero means success.
    decltype(&oa::netgame::session::session_send) send{oa::netgame::session::session_send};
    /// Sends to one id and returns the delivery result.
    uint32_t (*directed)(void*, uint32_t, uint32_t, std::span<const uint8_t>){};
    /// Appends to the broadcast channel and returns its result.
    uint32_t (*enqueue)(void*, uint32_t, std::span<const uint8_t>){};
    /// Flushes all occupied channels, forcing pending sends when requested.
    void (*flush)(void*, uint32_t force){};
    /// Closes the session and clears the match send bit.
    void (*close_session)(void*, KingdomsGame&){};
    /// Returns loading progress.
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

/// Expires at most one message once its last visible tick has passed.
/// @param[in,out] game match containing the message ring and simulation clock
/// @param delay additional seconds the message stays visible
/// @return one if a message expired, zero otherwise
uint32_t net_advance_message_ring(KingdomsGame& game, uint32_t delay);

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

#pragma pack(pop)

OA_ASSERT_SIZE(StartRoster, 44);
OA_ASSERT_OFFSET(StartRoster, starts, 0);
OA_ASSERT_OFFSET(StartRoster, assigned, 40);

/// Resolves lobby state when exchanging the start roster.
struct RosterHooks {
    void* context{};
    /// Resolves a seat's setup slot. Required for host and start selection.
    const KingdomsPlayerInfo& (*player_info)(void*, oa_ref32){};
    /// Works out each seat's start in place of the game's own order, -1 for none.
    /// Returns false to keep that order.
    bool (*choose_starts)(
        void*, bool shuffled, uint32_t& seed, std::span<int32_t, OA_KINGDOMS_PLAYER_COUNT> starts
    ){};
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

/// Calls for changes of ownership. An unset call is fatal when reached.
struct ConvertHooks {
    void* context{};
    /// Places the unit through the current match and returns its slot or null on failure.
    decltype(&sim::core::units::sim_place_unit) place{sim::core::units::sim_place_unit};
    /// Removes the old unit through the match's combat announcements.
    decltype(&sim::combat::net_send_weapon_hit) hit{sim::combat::net_send_weapon_hit};
    /// Applies the activity mask and starts the corresponding scripts.
    decltype(&sim::orders::net_send_unit_activity) activity{sim::orders::net_send_unit_activity};
    /// Tells both lists of the mission's end conditions about the old unit. Null ends play.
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
    const wire::ConvertMessage* incoming
);

} // namespace oa::kingdoms::netgame::records
