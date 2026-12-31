// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The rules a mod profile sets for network play: the version bytes the game
// presents and how it compares them, the private chat channel and what rides
// on it, the recorder's traffic and the receive-side rules of the match. A
// value-initialised WireRules is 3.1c: every byte on the wire, every record
// handled and every decision stays as 3.1c makes it.

#include "oa/netgame/transport/dplay.hpp"

#include <array>
#include <cstdint>
#include <optional>

namespace oa::netgame {

/// The player limit 3.1c stores on a session description.
inline constexpr uint32_t wire_published_player_limit = 16;
/// The player limit 3.1c uses when a host does not name one.
inline constexpr uint32_t wire_lobby_player_limit = 10;
/// Seats 3.1c keeps for players.
inline constexpr uint32_t wire_seat_limit = 10;

/// Copies 3.1c's application identity into an array the rules can hold.
[[nodiscard]] constexpr std::array<uint8_t, 16> totala_application_guid() noexcept {
    std::array<uint8_t, 16> out{};
    for (std::size_t i = 0; i < out.size(); ++i)
        out[i] = application_guid[i];
    return out;
}

/// How a joiner compares a game's major version byte with its own.
enum class VersionRule : uint8_t {
    at_least, ///< the game's major is at least the local one (3.1c)
    equal,    ///< the game's major equals the local one
};

/// How chat records whose text starts with a NUL byte are read.
enum class PrivateChannel : uint8_t {
    none,            ///< as ordinary chat (3.1c)
    sub_id_dispatch, ///< by sub-id: integrity checks (0x2b) and votes to reject (0x2c)
    integrity_only,  ///< only integrity checks (sub-id 0x2b); every other private line is dropped
};

/// When the integrity check challenges the other players.
enum class IntegrityCheck : uint8_t {
    off,                ///< never; private integrity lines are ignored (3.1c)
    single_challenge,   ///< once, at tick 180
    periodic_challenge, ///< at tick 180, again until tick 450 and then every 30 ticks until tick 3600
};

/// How a recording of ten players is watched.
enum class TenPlayerReplay : uint8_t {
    off,                ///< refused: the viewer needs a slot of its own (3.1c)
    watcher_view,       ///< the viewer takes no slot and sees every player's radar
    allied_fake_player, ///< the viewer takes no slot and is allied with every recorded player
};

/// The recorder protocol byte a plain peer sends: no recorder.
inline constexpr uint8_t recorder_protocol_plain = 0;
/// The recorder protocol version a recorder peer sends in every lobby setup block.
inline constexpr uint8_t recorder_protocol_current = 6;
/// The recording header version every recorder writes and every replayer reads.
inline constexpr uint8_t recording_header_version = 5;
/// The most weapon types 3.1c's records can name.
inline constexpr uint32_t wire_base_weapon_types = 256;
/// The most sides 3.1c plays.
inline constexpr uint8_t wire_base_sides = 5;
/// The largest map side the original games ship, in attribute cells.
inline constexpr uint32_t wire_base_map_side = 1280;

/// An X25519 public key a host's copy of the game key is encrypted to.
using PlatformKey = std::array<uint8_t, 32>;

/// The platform key every recorder of the encrypted packets' format carries.
/// A game started from a launch file uses it unless the launch names another.
inline constexpr PlatformKey recorder_platform_key{0xa6, 0xb2, 0x18, 0xac, 0x47, 0xf5, 0xa6, 0x59,
                                                   0x4c, 0x16, 0x97, 0x2c, 0xd3, 0xf3, 0x67, 0xf7,
                                                   0xd4, 0xa2, 0x1c, 0x42, 0x92, 0xfb, 0x2e, 0xec,
                                                   0x2f, 0xf1, 0x6a, 0x5f, 0x65, 0xac, 0xe7, 0x06};

/// The network rules of one game; value-initialised it is 3.1c.
struct WireRules {
    uint8_t version_major{3}; ///< in every setup block and the session's user bytes
    uint8_t version_minor{1}; ///< in every setup block and the session's user bytes
    VersionRule version_rule{VersionRule::at_least};
    /// A session hosted while a launch is active adds 100 to its major and
    /// marks itself launch-only, and a joiner removes the 100 again.
    bool launch_version_bias{true};
    /// The version bytes presented to a replayer that plays a recording back.
    uint8_t replay_version_major{3};
    uint8_t replay_version_minor{1};
    PrivateChannel private_channel{PrivateChannel::none};
    IntegrityCheck integrity_check{IntegrityCheck::off};
    bool vote_reject{};                ///< a vote of every machine replaces the host's drop dialog
    uint16_t vote_seconds{60};         ///< how long a vote someone asked for stays open
    uint16_t timeout_vote_seconds{90}; ///< how long a vote on a silent player stays open
    /// While no remote player has been heard for this many milliseconds, the
    /// game steps at most once per period and ignores the Pause key; 0 is off.
    uint16_t lag_guard_ms{};
    /// The tick at which each machine sends its players' first units'
    /// positions, which receivers take for the commander; 0 is off.
    uint16_t commander_sync_tick{};
    /// Each machine sends its players' commanders' whole state once the game
    /// runs, and receivers bring their copies to it. Records of the running
    /// game that come while this machine still loads wait for it to finish.
    bool commander_state{};
    /// Each machine sends a digest of its player's units, which the others
    /// compare with theirs and log when it differs.
    bool identity_digest{};
    /// Machines ask each other for their versions in the battle room, and a
    /// request for the rules archive's is answered with its checksum.
    bool version_reports{};
    /// Each machine tells the others, on the private channel, how its units'
    /// health changes by repair and how far their building is, and they show it.
    bool remote_health{};
    /// A .take waits this many ticks for the other players' claims, and the
    /// earliest claim takes the units; 0 takes them at once.
    uint16_t take_settle_ticks{};
    /// Recorder peers agree on a game key and encrypt their packets of a
    /// running match to each player who has it.
    bool packet_encryption{};
    /// The mod's recorder has its host also send a copy of the game key, which
    /// the holder of the platform key's private half can open. It goes out only
    /// when platform_key names the key it is encrypted to.
    bool send_game_key_copy{};
    /// The public key that copy is encrypted to, which the launch names; none
    /// for a game no launcher started, which sends no copy.
    std::optional<PlatformKey> platform_key{};
    bool keep_remote_colour{}; ///< an in-game setup block never changes a remote player's colour
    bool clear_session_password{}; ///< the host publishes its session with an empty password
    bool host_stays_watching{};    ///< a defeated host watches on instead of being asked to leave
    bool recorder_session_commands{}; ///< the recorder's session commands (.autopause, .ready, ...)
    /// The recorder protocol this machine presents in its lobby setup blocks;
    /// recorder_protocol_plain sends and reads no recorder traffic.
    uint8_t recorder_protocol{recorder_protocol_plain};
    /// A player whose recorder reports cheats is announced.
    bool recorder_cheat_notices{true};
    /// A cheat mask's bit that only outdated recorders set names the recorder
    /// as outdated, not the player as cheating.
    bool outdated_recorder_notice{};
    TenPlayerReplay ten_player_replay{TenPlayerReplay::off};
    uint8_t speed_min{1};  ///< the lowest game speed a received speed record may set
    uint8_t speed_max{20}; ///< the highest game speed a received speed record may set
    /// The host's .syncon and .syncoff lock and unlock the game speed for
    /// the game, on recorders (console.game-speed-range syncon).
    bool speed_lock{};
    /// The most weapon types this game's records name. Above
    /// wire_base_weapon_types, shots, interceptions and feature hits travel
    /// as the wide records.
    uint32_t weapon_types{wire_base_weapon_types};
    /// The most sides this game plays.
    uint8_t sides{wire_base_sides};
    /// Attribute cells on a side a map of this game may have. Above
    /// wire_base_map_side the map is larger than the original games ship,
    /// and the game plays only between Open Annihilation machines.
    uint32_t map_side{wire_base_map_side};
    /// Each player's tick of route changes travels as one complete route
    /// batch (0xe4) in place of its 0x2c, and the machines acknowledge
    /// (0xe5) and send again what is lost: an Enhanced Mode match, whose
    /// machines are all Open Annihilation's.
    bool route_batches{};

    /// The application identity a session publishes. Value-initialised, it is
    /// the identity 3.1c publishes.
    std::array<uint8_t, 16> application_guid{totala_application_guid()};
    /// Flags a new session publishes. 3.1c publishes the game flag.
    uint32_t session_flags{session_flag_game};
    /// Player limit stored on a session description. 3.1c stores 16.
    uint32_t max_players{wire_published_player_limit};
    /// Player limit used when a host does not name one. 3.1c uses 10.
    uint32_t lobby_player_limit{wire_lobby_player_limit};
    /// Seats the battle room keeps for players. 3.1c keeps 10.
    uint32_t seat_limit{wire_seat_limit};
    /// The first version word of a joining player's 21-byte block. 3.1c requires 0.
    uint16_t join_version_word{create_player_version_low};
    /// The second version word of that block. 3.1c requires 0x50.
    uint16_t join_version_mark{create_player_version_high};
    /// When set, a hosted session publishes user_dwords and ignores the user
    /// bytes the battle room supplies. Those four dwords are a stand-in until
    /// the battle room of that game supplies its own user bytes. A host with
    /// fixed dwords never reads "game closed" from them.
    bool user_dwords_fixed{};
    /// Four user dwords published when user_dwords_fixed is set.
    uint32_t user_dwords[4]{};
    /// Record lengths and the phase of each type. Value-initialised, the
    /// 3.1c tables, whose only self-sized record is the unit state.
    RecordLayout records{totala_record_layout()};

    /// Compares every field.
    bool operator==(const WireRules&) const = default;
};

static_assert(WireRules{}.application_guid == totala_application_guid());
static_assert(WireRules{}.session_flags == session_flag_game);
static_assert(WireRules{}.join_version_word == create_player_version_low);
static_assert(WireRules{}.join_version_mark == create_player_version_high);
static_assert(WireRules{}.max_players == wire_published_player_limit);
static_assert(WireRules{}.lobby_player_limit == wire_lobby_player_limit);
static_assert(WireRules{}.seat_limit == wire_seat_limit);
static_assert(!WireRules{}.user_dwords_fixed);
static_assert(WireRules{}.records == totala_record_layout());
static_assert(WireRules{}.records.self_sized_first == static_cast<uint8_t>(RecordType::unit_state));
static_assert(WireRules{}.records.self_sized_last == static_cast<uint8_t>(RecordType::unit_state));

/// Tells whether a game's major version byte lets the local machine join.
///
/// @param rules the local machine's rules
/// @param game_major the game's major byte, with any launch bias removed
/// @return true when the rule admits the game
[[nodiscard]] constexpr bool version_admits(const WireRules& rules, int32_t game_major) noexcept {
    const auto local = static_cast<int32_t>(static_cast<int8_t>(rules.version_major));
    return rules.version_rule == VersionRule::equal ? game_major == local : local <= game_major;
}

/// Tells whether shots, interceptions and feature hits travel as wide records.
///
/// The choice reads the profile's weapon-type ceiling, not the weapons loaded.
///
/// @param rules the game's rules
/// @return true when weapon_types is above wire_base_weapon_types
[[nodiscard]] constexpr bool wide_weapon_records(const WireRules& rules) noexcept {
    return rules.weapon_types > wire_base_weapon_types;
}

/// Tells whether the game can be played only between OA machines.
///
/// @param rules the game's rules
/// @return true when weapon types pass 256, sides pass five, or the map
///     side passes 1280 attribute cells
[[nodiscard]] constexpr bool oa_only(const WireRules& rules) noexcept {
    return rules.weapon_types > wire_base_weapon_types || rules.sides > wire_base_sides ||
           rules.map_side > wire_base_map_side;
}

} // namespace oa::netgame
