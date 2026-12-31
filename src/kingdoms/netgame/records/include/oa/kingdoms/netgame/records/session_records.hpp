// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Session traffic and the seat and unit state reached from it.
#pragma once

#include "oa/kingdoms/core/net.hpp"
#include "oa/kingdoms/core/unit.hpp"
#include "oa/kingdoms/netgame/records/record_types.hpp"
#include "oa/kingdoms/sim/core/pool.hpp"
#include "oa/kingdoms/sim/core/units.hpp"
#include "oa/kingdoms/sim/map/paths.hpp"
#include "oa/kingdoms/sim/movement/carry_links.hpp"
#include "oa/kingdoms/sim/script/calls.hpp"
#include "oa/sim/match_records.hpp"

#include <array>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim {
namespace combat {
struct HitRecord;
}

namespace map {
struct MapPlot;
}
} // namespace oa::kingdoms::sim

namespace oa::kingdoms::netgame::records {

/// Fixed wire fields. Multi-byte values are arrays in little-endian order.
namespace wire {
#pragma pack(push, 1)

struct ManaMessage {
    uint8_t type{};
    uint8_t hops{};
    uint8_t amount[4]{};
};

OA_ASSERT_SIZE(ManaMessage, 6);
OA_ASSERT_OFFSET(ManaMessage, type, 0);
OA_ASSERT_OFFSET(ManaMessage, hops, 1);
OA_ASSERT_OFFSET(ManaMessage, amount, 2);

struct ClockMessage {
    uint8_t type{};
    uint8_t id[4]{};
    uint8_t time[4]{};
};

OA_ASSERT_SIZE(ClockMessage, 9);
OA_ASSERT_OFFSET(ClockMessage, type, 0);
OA_ASSERT_OFFSET(ClockMessage, id, 1);
OA_ASSERT_OFFSET(ClockMessage, time, 5);

struct AimMessage {
    uint8_t type{};
    uint8_t unit[2]{};
    uint8_t heading{};
    uint8_t pitch{};
    uint8_t slot{};
};

OA_ASSERT_SIZE(AimMessage, 6);
OA_ASSERT_OFFSET(AimMessage, type, 0);
OA_ASSERT_OFFSET(AimMessage, unit, 1);
OA_ASSERT_OFFSET(AimMessage, heading, 3);
OA_ASSERT_OFFSET(AimMessage, pitch, 4);
OA_ASSERT_OFFSET(AimMessage, slot, 5);

struct FireMessage {
    uint8_t type{};
    uint8_t unit[2]{};
    uint8_t slot{};
};

OA_ASSERT_SIZE(FireMessage, 4);
OA_ASSERT_OFFSET(FireMessage, type, 0);
OA_ASSERT_OFFSET(FireMessage, unit, 1);
OA_ASSERT_OFFSET(FireMessage, slot, 3);

struct AllianceMessage {
    uint8_t type{};
    uint8_t first[4]{};
    uint8_t second[4]{};
    uint8_t value{};
};

OA_ASSERT_SIZE(AllianceMessage, 10);
OA_ASSERT_OFFSET(AllianceMessage, type, 0);
OA_ASSERT_OFFSET(AllianceMessage, first, 1);
OA_ASSERT_OFFSET(AllianceMessage, second, 5);
OA_ASSERT_OFFSET(AllianceMessage, value, 9);

/// A seat's network id and its starting place, 0xff for none.
struct RosterEntry {
    uint8_t id[4]{};
    uint8_t start{};
};

OA_ASSERT_SIZE(RosterEntry, 5);
OA_ASSERT_OFFSET(RosterEntry, id, 0);
OA_ASSERT_OFFSET(RosterEntry, start, 4);

struct TileDamage {
    uint8_t type{};
    uint8_t x[2]{};
    uint8_t z[2]{};
    uint8_t amount[2]{};
    uint8_t kind{};
};

OA_ASSERT_SIZE(TileDamage, 8);
OA_ASSERT_OFFSET(TileDamage, type, 0);
OA_ASSERT_OFFSET(TileDamage, x, 1);
OA_ASSERT_OFFSET(TileDamage, z, 3);
OA_ASSERT_OFFSET(TileDamage, amount, 5);
OA_ASSERT_OFFSET(TileDamage, kind, 7);

/// A unit and its new place, in 16.16 world units.
struct MoveMessage {
    uint8_t type{};
    uint8_t unit[2]{};
    uint8_t x[4]{};
    uint8_t y[4]{};
    uint8_t z[4]{};
};

OA_ASSERT_SIZE(MoveMessage, 15);
OA_ASSERT_OFFSET(MoveMessage, type, 0);
OA_ASSERT_OFFSET(MoveMessage, unit, 1);
OA_ASSERT_OFFSET(MoveMessage, x, 3);
OA_ASSERT_OFFSET(MoveMessage, y, 7);
OA_ASSERT_OFFSET(MoveMessage, z, 11);

/// A unit that goes to a new owner, with the state it keeps.
struct ConvertMessage {
    uint8_t type{};
    uint8_t unit[2]{};
    uint8_t new_owner[4]{};
    uint8_t build[4]{};
    uint8_t health[4]{};
    uint8_t bank[2]{};
    uint8_t heading[2]{};
    uint8_t pitch[2]{};
};

OA_ASSERT_SIZE(ConvertMessage, 21);
OA_ASSERT_OFFSET(ConvertMessage, type, 0);
OA_ASSERT_OFFSET(ConvertMessage, unit, 1);
OA_ASSERT_OFFSET(ConvertMessage, new_owner, 3);
OA_ASSERT_OFFSET(ConvertMessage, build, 7);
OA_ASSERT_OFFSET(ConvertMessage, health, 11);
OA_ASSERT_OFFSET(ConvertMessage, bank, 15);
OA_ASSERT_OFFSET(ConvertMessage, heading, 17);
OA_ASSERT_OFFSET(ConvertMessage, pitch, 19);

/// A unit and the name its player gave it, ended by a zero.
struct UnitNameMessage {
    uint8_t type{};
    uint8_t unit[2]{};
    uint8_t text[32]{};
};

OA_ASSERT_SIZE(UnitNameMessage, 35);
OA_ASSERT_OFFSET(UnitNameMessage, type, 0);
OA_ASSERT_OFFSET(UnitNameMessage, unit, 1);
OA_ASSERT_OFFSET(UnitNameMessage, text, 3);

struct SessionEvent {
    uint8_t event[4]{};
    uint8_t kind[4]{};
    uint8_t id[4]{};
    uint8_t setup[4]{};
    uint8_t join[4]{};
    uint8_t length[4]{};
    uint8_t name[4]{};
};

OA_ASSERT_SIZE(SessionEvent, 28);
OA_ASSERT_OFFSET(SessionEvent, event, 0);
OA_ASSERT_OFFSET(SessionEvent, kind, 4);
OA_ASSERT_OFFSET(SessionEvent, id, 8);
OA_ASSERT_OFFSET(SessionEvent, setup, 12);
OA_ASSERT_OFFSET(SessionEvent, join, 16);
OA_ASSERT_OFFSET(SessionEvent, length, 20);
OA_ASSERT_OFFSET(SessionEvent, name, 24);

struct JoinData {
    uint8_t prefix[17]{};
    uint8_t version[2]{};
    uint8_t tail[2]{};
};

OA_ASSERT_SIZE(JoinData, 21);
OA_ASSERT_OFFSET(JoinData, prefix, 0);
OA_ASSERT_OFFSET(JoinData, version, 17);
OA_ASSERT_OFFSET(JoinData, tail, 19);

struct GroupReply {
    uint8_t type{};
    uint8_t id[4]{};
    uint8_t group{};
};

OA_ASSERT_SIZE(GroupReply, 6);
OA_ASSERT_OFFSET(GroupReply, type, 0);
OA_ASSERT_OFFSET(GroupReply, id, 1);
OA_ASSERT_OFFSET(GroupReply, group, 5);

/// How far a player has loaded, and whether its mission is ready.
struct LoadMessage {
    uint8_t type{};
    uint8_t progress{};
    uint8_t ready{};
};

OA_ASSERT_SIZE(LoadMessage, 3);
OA_ASSERT_OFFSET(LoadMessage, type, 0);
OA_ASSERT_OFFSET(LoadMessage, progress, 1);
OA_ASSERT_OFFSET(LoadMessage, ready, 2);

/// The two bytes of a speed record or of a player status reply.
struct PairMessage {
    uint8_t type{};
    uint8_t first{};
    uint8_t second{};
};

OA_ASSERT_SIZE(PairMessage, 3);
OA_ASSERT_OFFSET(PairMessage, type, 0);
OA_ASSERT_OFFSET(PairMessage, first, 1);
OA_ASSERT_OFFSET(PairMessage, second, 2);

struct RosterAck {
    uint8_t type{};
    uint8_t id[4]{};
};

OA_ASSERT_SIZE(RosterAck, 5);
OA_ASSERT_OFFSET(RosterAck, type, 0);
OA_ASSERT_OFFSET(RosterAck, id, 1);

/// Every seat in slot order, one without a start too.
struct RosterMessage {
    uint8_t type{};
    RosterEntry players[OA_KINGDOMS_PLAYER_COUNT]{};
};

OA_ASSERT_SIZE(RosterMessage, 51);
OA_ASSERT_OFFSET(RosterMessage, type, 0);
OA_ASSERT_OFFSET(RosterMessage, players, 1);

#pragma pack(pop)
} // namespace wire

/// Delivery mode for a broadcast or a directed record.
enum class Delivery { normal, unguaranteed };

/// A message from the session manager already resolved by the receiving transport.
/// Only the field belonging to this notification needs a value.
struct SessionNotice {
    std::span<const uint8_t> join_data{};
    const KingdomsPlayerInfo* setup{};
    std::string_view name{};
};

/// Calls into the match. Each missing call ends the program by name when reached.
struct SessionHooks {
    void* context{};
    /// Takes the next message into the shared buffer, updating both session ids.
    /// Returns its byte count, or zero for an empty queue. Null is fatal.
    size_t (*receive)(void*, std::span<uint8_t>, KingdomsNetSession&, SessionNotice&){};
    /// Sends to every peer from the given id and returns the transport result. Null is fatal.
    uint32_t (*broadcast)(void*, uint32_t from, std::span<const uint8_t>, Delivery){};
    /// Sends between two ids and returns the transport result. Null is fatal.
    uint32_t (*direct)(void*, uint32_t from, uint32_t to, std::span<const uint8_t>, Delivery){};
    /// Flushes queued traffic with the given urgency. Null is fatal.
    void (*flush)(void*, int32_t){};
    /// Reads the match clock in ticks. Null is fatal.
    uint32_t (*tick)(void*){};
    /// Reads the high resolution clock in seconds. Null is fatal.
    double (*seconds)(void*){};
    /// Clears a seat and updates host ownership by id. Null is fatal.
    void (*drop)(void*, uint32_t id){};
    /// Updates the lobby listing for an event and audience. Null is fatal.
    void (*update)(void*, int32_t event, uint8_t audience){};
    /// Applies or requests the seat's colour. Null is fatal.
    void (*colour)(void*, KingdomsPlayer&, int32_t colour){};
    /// Refreshes duplicate machine groups. Null is fatal.
    void (*groups)(void*){};
    /// Polls the timeout dialog. Null is fatal.
    void (*timeout)(void*){};
    /// Stores a chat line with its channel, flags and seat. Null is fatal.
    void (*chat)(void*, std::string_view, uint8_t channel, uint16_t flags, uint8_t seat){};
    /// Formats the localized disconnect or mismatch line for a seat. Null is fatal.
    std::string_view (*notice_text)(void*, const KingdomsPlayer&, bool mismatch){};
    /// Places the sender's unit and returns it or null on refusal. A missing handler is fatal.
    decltype(&sim::core::units::net_handle_unit_spawn) spawn_unit{
        sim::core::units::net_handle_unit_spawn
    };
    /// Updates a carried unit and its parent, playing the received change. Null is fatal.
    decltype(&sim::movement::net_handle_carry_link) carry{sim::movement::net_handle_carry_link};
    /// Applies a death with local handling disabled. Null is fatal.
    decltype(&sim::core::pool::net_handle_unit_death) kill{sim::core::pool::net_handle_unit_death};
    /// Sets or clears the low mask byte and runs the unit's activity scripts. Null is fatal.
    decltype(&sim::orders::net_send_unit_activity) activity{sim::orders::net_send_unit_activity};
    /// Moves the unit into the received cell and occupies its footprint. Null is fatal.
    decltype(&sim::map::sim_move_unit_cell) move_unit{sim::map::sim_move_unit_cell};
    /// Applies a hit on the receiving machine. Null is fatal.
    void (*hit)(void*, const sim::combat::HitRecord&){};
    /// Changes the unit name, with sending disabled. Null is fatal.
    void (*rename)(void*, KingdomsUnit&, std::string_view, int32_t send){};
    /// Applies a map tile action at a cell. Null is fatal.
    void (*tile)(void*, uint16_t x, uint16_t z, int32_t action){};
    /// Removes a map tile feature. Null is fatal.
    void (*remove_tile)(void*, uint16_t x, uint16_t z, int32_t received){};
    /// Applies damage to the resolved plot at a cell. Null is fatal.
    void (*damage)(
        void*, const sim::map::MapPlot*, uint16_t x, uint16_t z, uint16_t amount, uint8_t kind
    ){};
    /// Starts a numbered script of the unit with four locals. Null is fatal.
    void (*script)(
        void*,
        oa_ref32 script,
        int32_t function,
        oa_ref32 callback,
        int32_t immediate,
        uint8_t count,
        std::array<uint32_t, 4> arguments
    ){};
    /// Links a subject to a possibly absent builder. Null is fatal.
    void (*builder)(void*, KingdomsUnit* source, KingdomsUnit& subject, int32_t received){};
    /// Gives a unit to the local owner with the received data. Null is fatal.
    void (*convert)(void*, KingdomsUnit&, KingdomsPlayer&, std::span<const uint8_t>){};
    /// Changes the recipient's team byte for the sender. Null is fatal.
    void (*team)(void*, KingdomsPlayer&, uint8_t sender, uint8_t value){};
    /// Sets the match speed without sending it again. Null is fatal.
    void (*speed)(void*, uint8_t speed, int32_t send){};
    /// Finds the first unused machine group, or zero. Null is fatal.
    uint8_t (*free_group)(void*){};
    /// Plays the alliance notification with its priority, pan and volume. Null is fatal.
    void (*alliance_sound)(void*, int32_t priority, int32_t pan, int32_t volume){};
    /// Applies placement information to the sender. Null is fatal.
    void (*placement)(void*, std::span<const uint8_t>, KingdomsPlayer&){};
    /// Sends unused mana back with one fewer hop. Null is fatal.
    void (*share)(void*, uint8_t from, uint8_t to, float amount, uint8_t hops){};
    /// Applies the win or loss to the destination seat. Null is fatal.
    void (*finish)(void*, uint8_t seat, bool lost){};
    /// Applies a bounded state update for the sender. Null is fatal.
    void (*state)(void*, KingdomsPlayer&, std::span<const uint8_t>){};
    /// Accepts a unit name list from the sender. Null is fatal.
    void (*names)(void*, std::span<const uint8_t>, uint8_t sender){};
    /// Receives a file block from the sender. Null is fatal.
    void (*file)(void*, std::span<const uint8_t>, uint8_t sender){};
    /// Adds the new player, returning nonzero for further checks. Null is fatal.
    uint32_t (*join)(void*, uint32_t id){};
    /// Reads the match version word for admission. Null is fatal.
    int32_t (*version)(void*){};
    /// Sets seat status and updates the setup role. Null is fatal.
    void (*set_status)(void*, KingdomsPlayer&, uint8_t status){};
    /// Enters or leaves the message lock. Null is fatal.
    void (*message_lock)(void*, bool enter){};
    /// Opens the last-peer prompt or the broken-connection notice. Null is fatal.
    void (*connection_notice)(void*, bool last_peer){};
    /// Refreshes host setup after a player leaves. Null is fatal.
    void (*refresh)(void*){};
    /// Initializes a temporary seat during setup replacement. Null is fatal.
    void (*create_seat)(void*, KingdomsPlayer&){};
    /// Releases the temporary seat's setup and sight data. Null is fatal.
    void (*destroy_seat)(void*, KingdomsPlayer&){};
};

/// Resolved match records. The seat setup and pool tables follow player order.
/// The shared receive buffer also holds outgoing chat, alliances and departures.
struct Session {
    KingdomsGame& game;
    KingdomsNetSession& network;
    sim::core::units::UnitEnv& world;
    std::span<KingdomsPlayerInfo, OA_KINGDOMS_PLAYER_RECORD_COUNT> info;
    std::span<uint8_t> packet;
    SessionHooks hooks{};
    sim::script::calls::ScriptCallHooks scripts{};
    const sim::core::pool::DeathHooks* death{};
    const sim::movement::CarryLinks* links{};
    bool queued{};
    uint32_t counter{};
    uint32_t spawn_flags{}; ///< last spawn's flag word, whose upper bits the next one keeps
    uint32_t malformed{};   ///< records refused at the wire boundary
    bool gifts_count{true}; ///< whether mana from an ally counts as produced
};

/// Broadcasts a departure after any required seat cleanup.
/// @param[in,out] session match and transport
/// @param id departing player
/// @return broadcast result, or zero when the id was absent
uint32_t net_send_disconnect(Session& session, uint32_t id);

/// Applies an alliance to the local alliance rows and informs a remote peer.
/// @param[in,out] session match and transport
/// @param first offering player id
/// @param second receiving player id
/// @param value alliance byte
/// @return local success or the remote send result
uint32_t net_apply_alliance(Session& session, uint32_t first, uint32_t second, uint8_t value);

/// Sends an alliance directly and flushes queued traffic.
/// @param[in,out] session match and transport
/// @param first offering player id
/// @param second receiving player id
/// @param value alliance byte
/// @return directed send result
uint32_t net_send_alliance(Session& session, uint32_t first, uint32_t second, uint8_t value);

/// Marks the host selected by the highest occupied human id.
/// @param[in,out] session seats and setup blocks
void sim_designate_highest_slot(Session& session);

/// Rejects a player, including the affected seats on the same machine.
/// @param[in,out] session match and transport
/// @param id rejected player id
/// @param reason rejection code
/// @return local success or the remote broadcast result
uint32_t net_send_reject(Session& session, uint32_t id, uint8_t reason);

/// Sends a line from the first local human to one player.
/// @param[in,out] session match and shared buffer
/// @param to receiving seat
/// @param text chat line
/// @quirk Bytes following the terminator keep the previous buffer contents.
void net_send_chat(Session& session, const KingdomsPlayer& to, std::string_view text);

/// Drains the session queue and checks groups and timeouts when it empties.
/// @param[in,out] session match, simulation and transport
/// @return number received, including ignored records
uint32_t net_dispatch_records(Session& session);

/// Broadcasts a unit's placement, angles, speed and two flag bits.
/// @param[in,out] session match and transport
/// @param unit new unit
void net_send_unit_spawn(Session& session, const KingdomsUnit& unit);

/// Broadcasts a builder link from the source owner's seat.
/// @param[in,out] session match and transport
/// @param source builder
/// @param subject unit being built
void net_send_build_complete(
    Session& session, const KingdomsUnit& source, const KingdomsUnit& subject
);

/// Broadcasts a change to a map feature.
/// @param[in,out] session match and transport
/// @param sender local player id
/// @param event the action and the feature's cell
/// @return the send result
uint32_t net_send_feature_event(
    Session& session,
    uint32_t sender,
    const oa::sim::match_records::FeatureEvent<record_type::feature>& event
);

/// Broadcasts a script start when session traffic is enabled.
/// @param[in,out] session match and transport
/// @param unit unit running the script
/// @param function script index
/// @param count number of arguments
/// @param args four script words
/// @return broadcast result, or zero when disabled
uint32_t net_send_script_call(
    Session& session,
    const KingdomsUnit& unit,
    int16_t function,
    uint8_t count,
    std::array<uint32_t, 4> args
);

/// Broadcasts an aim using the high byte of each turn.
/// @param[in,out] session match and transport
/// @param unit aiming unit
/// @param heading horizontal turn
/// @param pitch vertical turn
/// @param slot weapon slot
void net_send_aim(
    Session& session, const KingdomsUnit& unit, uint32_t heading, uint32_t pitch, uint8_t slot
);

/// Broadcasts a fire event from a live unit.
/// @param[in,out] session match and transport
/// @param unit firing unit
/// @param slot weapon slot
void net_send_fire(Session& session, const KingdomsUnit& unit, uint8_t slot);

/// Starts the live unit's aim script with the two expanded turns.
/// @param[in,out] session unit table and scripts
/// @param bytes complete aim record
void net_handle_aim(Session& session, std::span<const uint8_t> bytes);

/// Starts the live unit's fire script with one argument.
/// @param[in,out] session unit table and scripts
/// @param bytes complete fire record
void net_handle_fire(Session& session, std::span<const uint8_t> bytes);

/// Sends a clock sample for each occupied local seat after the interval expires.
/// @param[in,out] session match clock, seats and transport
/// @quirk A late call advances the stamp by just one interval.
void net_send_ping(Session& session);

/// Echoes a clock request or updates the sending peer's round trip time.
/// @param[in,out] session match clock and seats
/// @param sender sender id
/// @param[in,out] bytes complete clock record, updated in place for an echo
void net_handle_ping(Session& session, uint32_t sender, std::span<uint8_t> bytes);

/// Returns the network id of a match seat, or the absent id for a free seat.
/// @param session live seats
/// @param seat player number
[[nodiscard]] uint32_t net_player_id(Session& session, uint8_t seat);

/// Returns the seat that answers to an id, or the index of the spare seat.
/// @param session live seats
/// @param id network player id
[[nodiscard]] uint8_t net_find_player_slot(Session& session, uint32_t id);

} // namespace oa::kingdoms::netgame::records
