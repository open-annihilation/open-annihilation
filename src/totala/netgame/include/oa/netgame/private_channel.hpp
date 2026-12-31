// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// The private chat channel: binary messages carried in ordinary 0x05 chat
// records whose text starts with a NUL byte, which 3.1c shows as nothing.
// Each message is one whole 65-byte chat record:
//
//   +0 0x05  +1 0x00  +2 sub-id  +3 u16 0x0041  +5 op  +6 payload, zero padded
//
// A reply of two parts travels as two such records back to back; the frame
// splitter hands them out as two records, so no reassembly is needed.
//
// The unit identity digest (sub-id 0x31) and the commander state (sub-id 0x43)
// have their own layout after the sub-id: a tag, a version and the fields.
// The remote health message (sub-id 0x41) has its length in one byte, a
// version, a count, a tick and five records of 11 bytes.

#include "oa/netgame/vote_reject.hpp"
#include "oa/netgame/wire.hpp"
#include "oa/netgame/wire_rules.hpp"

#include <cstddef>
#include <cstdint>

namespace oa::netgame {

inline constexpr uint8_t private_sub_integrity = 0x2b;       ///< integrity check messages
inline constexpr uint8_t private_sub_vote = 0x2c;            ///< votes to reject a player
inline constexpr uint8_t private_sub_take = 0x30;            ///< claims to a silent player's units
inline constexpr uint8_t private_sub_identity_digest = 0x31; ///< a digest of a player's units
inline constexpr uint8_t private_sub_remote_health = 0x41;   ///< health and building of units
inline constexpr uint8_t private_sub_commander_state = 0x43; ///< a commander's state at the start
inline constexpr uint16_t private_length_word = 0x41;        ///< the u16 at +3 of every message
inline constexpr std::size_t private_record_bytes = 0x41;
inline constexpr std::size_t private_header_bytes = 6; ///< type, NUL, sub-id, length word, op
inline constexpr std::size_t private_payload_bytes = private_record_bytes - private_header_bytes;

// Integrity check ops.
inline constexpr uint8_t integrity_op_challenge = 0x01;    ///< 32 random bytes, unicast
inline constexpr uint8_t integrity_op_accepted = 0x02;     ///< u32, u32; read and ignored
inline constexpr uint8_t integrity_op_first_report = 0x03; ///< report requests 3..7
inline constexpr uint8_t integrity_op_last_report = 0x07;
inline constexpr uint8_t integrity_op_module_reply = 0x20; ///< 32-byte answer over the program
inline constexpr uint8_t integrity_op_data_reply = 0x21;   ///< 32-byte answer over the game data
inline constexpr std::size_t integrity_nonce_bytes = 32;
inline constexpr std::size_t integrity_answer_bytes = 32;

// Where a vote message holds its fields; vote_reject.hpp has its ops and flags.
inline constexpr std::size_t vote_target_offset = 0; ///< payload offset of the target id (u32)
inline constexpr std::size_t vote_flag_offset = 4;   ///< payload offset of the flag

// Take claim ops and payload offsets.
inline constexpr uint8_t take_op_claim = 1;             ///< the sender asks for a player's units
inline constexpr uint8_t take_op_withdraw = 2;          ///< the sender no longer asks for them
inline constexpr uint8_t take_op_complete = 3;          ///< the sender has taken them all
inline constexpr std::size_t take_victim_offset = 0;    ///< the silent player's id (u32)
inline constexpr std::size_t take_tick_offset = 4;      ///< the claimant's game tick (u32)
inline constexpr std::size_t take_commander_offset = 8; ///< 1 when the commander is asked for too

// Commander state message bytes after the sub-id.
inline constexpr uint8_t commander_state_tag = 0x41;
inline constexpr uint8_t commander_state_version = 1;

/// A player's commander as its owner has it at the start of a game (sub-id 0x43).
struct CommanderState {
    uint8_t player_slot{};   ///< the owner's Player.index on its own machine; others may differ
    uint16_t unit_index{};   ///< Unit.id
    uint16_t type_index{};   ///< Unit.type_index
    int16_t health{};        ///< Unit.health
    float build_remaining{}; ///< Unit.build_remaining, 0 to 1
    uint8_t state_flags{};   ///< Unit.state_flags
    uint8_t occupancy{};     ///< Unit.flags & OA_UNIT_FLAG_OCCUPANCY_MASK
    bool warped{};           ///< the owner placed the commander before the game ran
    bool has_speed{};        ///< the commander has movement, and speed holds its speed word
    int32_t position[3]{};   ///< 16.16 x, y, z
    int16_t bank{};
    uint16_t heading{};
    int16_t pitch{};
    uint32_t speed{};
    int32_t tick{}; ///< the owner's game tick
};

/// Tells whether a record is a commander state message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @return true for a private chat record with the commander state's sub-id, tag and version
[[nodiscard]] bool is_commander_state(const uint8_t* record, std::size_t size) noexcept;

/// Reads a commander state message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the state; left unchanged on failure
/// @return ok; bad_argument for a null pointer or another record; truncated below 65 bytes;
///         bad_argument also for a player slot past the last, a unit or type index of 0, a build
///         fraction outside 0 to 1 or a tick below 0
[[nodiscard]] WireError
decode_commander_state(const uint8_t* record, std::size_t size, CommanderState* out) noexcept;

/// Writes a commander state message as a 65-byte chat record.
///
/// @param state the state
/// @param[out] out private_record_bytes of storage for the record
void encode_commander_state(const CommanderState& state, uint8_t* out) noexcept;

// Unit identity digest message bytes after the sub-id.
inline constexpr uint8_t identity_digest_tag = 0x41;
inline constexpr uint8_t identity_digest_version = 1;

/// Which units a player has, as its owner has them at one tick (sub-id 0x31).
struct IdentityDigest {
    uint8_t player_slot{}; ///< Player.index of the owner; on the wire, on its own machine
    uint16_t live{};       ///< how many units the digest covers
    uint32_t digest{};     ///< identity_digest_fold over the units, in slot order
    uint32_t tick{};       ///< the game tick the digest was taken at

    /// Compares every field.
    bool operator==(const IdentityDigest&) const = default;
};

/// The digest of a player with no units: the FNV-1a 32-bit offset basis.
inline constexpr uint32_t identity_digest_empty = 0x811c9dc5u;

/// Folds one unit into a digest, FNV-1a over its type and index.
///
/// @param digest the digest so far, identity_digest_empty for none
/// @param unit_index Unit.id
/// @param type_index Unit.type_index
/// @return the digest with the unit's four bytes folded in: the type index, then the unit index,
///         each little-endian
[[nodiscard]] constexpr uint32_t
identity_digest_fold(uint32_t digest, uint16_t unit_index, uint16_t type_index) noexcept {
    constexpr uint32_t fnv_prime = 0x01000193u;
    const uint32_t key = (uint32_t{unit_index} << 16) | type_index;
    for (unsigned shift = 0; shift < 32; shift += 8)
        digest = (digest ^ ((key >> shift) & 0xffu)) * fnv_prime;
    return digest;
}

/// Tells whether a record is a unit identity digest.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @return true for a private chat record with the digest's sub-id, tag and version
[[nodiscard]] bool is_identity_digest(const uint8_t* record, std::size_t size) noexcept;

/// Reads a unit identity digest.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the digest; left unchanged on failure
/// @return ok; bad_argument for a null pointer, another record or a player slot past the last;
///         truncated below 65 bytes
[[nodiscard]] WireError
decode_identity_digest(const uint8_t* record, std::size_t size, IdentityDigest* out) noexcept;

/// Writes a unit identity digest as a 65-byte chat record.
///
/// @param digest the digest
/// @param[out] out private_record_bytes of storage for the record
void encode_identity_digest(const IdentityDigest& digest, uint8_t* out) noexcept;

inline constexpr uint8_t remote_health_version = 13;
inline constexpr std::size_t remote_health_records = 5; ///< records a message has room for

/// How one unit fares, as its own machine tells another (sub-id 0x41).
struct RemoteHealthRecord {
    uint16_t unit_index{};      ///< Unit.id
    uint16_t type_index{};      ///< Unit.type_index
    int16_t change{};           ///< health gained, or lost below 0, that no other record tells of
    uint16_t health{};          ///< Unit.health there
    uint16_t build_remaining{}; ///< build_word of Unit.build_remaining there
    bool finished{};            ///< the unit is built
};

/// A remote health message.
struct RemoteHealthMessage {
    uint32_t tick{}; ///< the sender's game tick
    uint8_t count{}; ///< records in use, 1 to 5
    RemoteHealthRecord records[remote_health_records]{};
};

/// Writes a build fraction as the 16 bits a remote health record holds.
///
/// @param remaining Unit.build_remaining
/// @return 0 for a finished unit through 0xffff for one not begun, rounded
[[nodiscard]] constexpr uint16_t build_word(float remaining) noexcept {
    if (!(remaining > 0.0F))
        return 0;
    if (remaining >= 1.0F)
        return 0xffff;
    return static_cast<uint16_t>(remaining * 65535.0F + 0.5F);
}

/// Tells whether a record is a remote health message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @return true for a private chat record with the message's sub-id, length and version
[[nodiscard]] bool is_remote_health(const uint8_t* record, std::size_t size) noexcept;

/// Reads a remote health message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the message; left unchanged on failure
/// @return ok; bad_argument for a null pointer, another record, or a count of 0 or above 5;
///         truncated below 65 bytes
[[nodiscard]] WireError
decode_remote_health(const uint8_t* record, std::size_t size, RemoteHealthMessage* out) noexcept;

/// Writes a remote health message as a 65-byte chat record.
///
/// @param message the message
/// @param[out] out private_record_bytes of storage for the record
void encode_remote_health(const RemoteHealthMessage& message, uint8_t* out) noexcept;

/// One private message, as the record carries it.
struct PrivateMessage {
    uint8_t sub_id{};
    uint8_t op{};
    uint8_t payload[private_payload_bytes]{};
};

/// Tells whether a chat record belongs to the private channel: its text starts with a NUL byte.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @return true for a 0x05 record of at least two bytes whose second byte is 0
[[nodiscard]] constexpr bool is_private_chat(const uint8_t* record, std::size_t size) noexcept {
    return record != nullptr && size >= 2 && record[0] == static_cast<uint8_t>(RecordType::chat) &&
           record[1] == 0;
}

/// Reads a private message out of a chat record.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the message; left unchanged on failure
/// @return ok; bad_argument for a null pointer or a record that is not private chat; truncated below
///         65 bytes; length_mismatch when the u16 at +3 is not 0x41
[[nodiscard]] WireError
decode_private_message(const uint8_t* record, std::size_t size, PrivateMessage* out) noexcept;

/// Writes a private message as a 65-byte chat record.
///
/// @param message the message
/// @param[out] out storage for the record
/// @param capacity bytes available at out
/// @param[out] written the record length, 65
/// @return ok; bad_argument for a null pointer; buffer_too_small below 65 bytes
[[nodiscard]] WireError encode_private_message(
    const PrivateMessage& message, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept;

/// Tells whether the rules hand a private message to its handler.
///
/// The sub-id dispatch takes integrity checks and votes; the integrity-only
/// form takes integrity messages whose op is 1..7, 0x20 or 0x21.
///
/// @param channel the rules' private channel
/// @param message the message
/// @return true when a handler reads it; false drops it unseen
[[nodiscard]] bool
private_message_accepted(PrivateChannel channel, const PrivateMessage& message) noexcept;

} // namespace oa::netgame
