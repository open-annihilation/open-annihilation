// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Encrypted packets between recorder peers (network.packet-encryption).
//
// The host makes a random game key and gives it to each player who asks. The
// exchange travels as 0xf7 records in ordinary packets, numbers little-endian:
//
//   +0 0xf7  +1 u16 length  +3 kind, then by kind
//   1 hello     48 bytes: player id u32, X25519 public key 32, salt 8
//   2 game key  60 bytes: host id u32, player id u32, the key encrypted 32, tag 16
//   3 key copy  89 bytes: u8 1, host id u32, the host's public key 32, the key
//               encrypted to a key built into every recorder 32, tag 16
//   4 ready     12 bytes: sender id u32, player id u32; the sender has the key
//
// A wrap key is SHA-256(label, X25519 secret, host id, player id); the game
// key is ChaCha20 under it with a zero nonce, and the tag is the first 16
// bytes of SHA-256(tag label, wrap key, encrypted key). A sender's packet key
// is SHA-256(send label, game key, sender id, sender's salt).
//
// An encrypted packet has bit 7 of its first byte set, every byte after that
// one under ChaCha20 with a nonce of the sender's packet count and eight
// zeros, and that count as the last four bytes. The count goes up by one for
// every packet, and the key is new in every game, so no two packets share both. The count and the first byte
// are readable, and nothing tells a changed packet from a true one, so this
// keeps a game's packets from being read and does not vouch for them.

#include "oa/netgame/dplay.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

namespace oa::netgame::match {

/// The record type of an exchange message.
inline constexpr uint8_t key_exchange_record_type = 0xf7;
/// The longest exchange message.
inline constexpr std::size_t key_exchange_max_bytes = 0x59;
/// Players other than this one whose keys are kept.
inline constexpr std::size_t cipher_peer_limit = 10;
/// Bytes an encrypted packet is longer than the plain one.
inline constexpr std::size_t cipher_trailer_bytes = 4;
/// The bit of a packet's first byte that says it is encrypted.
inline constexpr uint8_t cipher_packet_bit = 0x80;

/// Another player of the exchange.
struct CipherPeer {
    uint32_t id{};
    std::array<uint8_t, 32> public_key{};
    std::array<uint8_t, 8> salt{};
    bool given_key{};  ///< the host has sent it the game key
    bool told_ready{}; ///< it was told this machine has the key
    bool ready{};      ///< it said it has the key
    bool packet_key_set{};
    std::array<uint8_t, 32> packet_key{};
};

/// An exchange message waiting to go out, and how often it still goes.
struct CipherMessage {
    std::array<uint8_t, key_exchange_max_bytes> bytes{};
    uint8_t size{};
    uint8_t sends_left{};
};

/// One machine's side of the exchange, and its packet keys.
struct PacketCipher {
    bool on{};
    bool hosting{};
    /// The key the host's copy of the game key is encrypted to; none sends no copy.
    std::optional<std::array<uint8_t, 32>> copy_key{};
    bool copy_sent{}; ///< a copy of the game key was queued
    bool has_game_key{};
    bool encrypting{}; ///< the match runs: packets to ready players are encrypted
    uint32_t own_id{};
    std::array<uint8_t, 32> secret{};
    std::array<uint8_t, 32> public_key{};
    std::array<uint8_t, 8> salt{};
    std::array<uint8_t, 32> game_key{};
    std::array<uint8_t, 32> own_packet_key{};
    uint32_t packet_count{};
    std::array<CipherPeer, cipher_peer_limit> peers{};
    std::size_t peer_count{};
    /// A game key that came before the host's hello.
    bool key_waiting{};
    uint32_t key_waiting_host{};
    std::array<uint8_t, 32> key_waiting_bytes{};
    std::array<uint8_t, 16> key_waiting_tag{};
    std::array<CipherMessage, 32> messages{};
    uint32_t next_send{}; ///< transport time the waiting messages go again
    uint32_t encrypted_packets{};
    uint32_t decrypted_packets{};
    uint32_t refused_packets{}; ///< encrypted packets no key was known for
};

/// Random bytes a cipher starts from.
struct CipherSeed {
    std::array<uint8_t, 32> secret{};
    std::array<uint8_t, 32> game_key{}; ///< used by the host alone
    std::array<uint8_t, 8> salt{};
};

/// Starts this machine's side of an exchange and queues its hello.
///
/// @param[out] cipher the cipher, cleared first
/// @param hosting this machine made the session, and makes the game key
/// @param own_id its player id
/// @param copy_key the public key the host also sends a copy of the game key
///        to, as a recorder's host does, for the holder of its private half;
///        none sends no copy
/// @param seed fresh random bytes
void cipher_start(
    PacketCipher* cipher,
    bool hosting,
    uint32_t own_id,
    const std::optional<std::array<uint8_t, 32>>& copy_key,
    const CipherSeed& seed
) noexcept;

/// Forgets every key and turns the cipher off.
///
/// @param[in,out] cipher the cipher
void cipher_stop(PacketCipher* cipher) noexcept;

/// Reads an exchange message and queues what answers it.
///
/// @param[in,out] cipher the cipher
/// @param from the player id the record came from
/// @param record the record, type byte first
void cipher_read(PacketCipher* cipher, uint32_t from, std::span<const uint8_t> record) noexcept;

/// Takes the next exchange message that is due, for everyone.
///
/// Each message goes out a few times, a second apart.
///
/// @param[in,out] cipher the cipher
/// @param now transport time, 30 a second
/// @param[in,out] at where to go on from; start a round at 0
/// @return the message, valid until the cipher changes; empty at the round's end
[[nodiscard]] std::span<const uint8_t>
cipher_next_message(PacketCipher* cipher, uint32_t now, std::size_t* at) noexcept;

/// Tells whether a player has the game key.
///
/// @param cipher the cipher
/// @param id the player id
/// @return true when this machine has it too and the player said so
[[nodiscard]] bool cipher_ready(const PacketCipher& cipher, uint32_t id) noexcept;

/// Encrypts a packet of this machine's player.
///
/// @param[in,out] cipher the cipher, whose packet count moves on
/// @param packet the packet, at least two bytes
/// @param[out] out storage for the packet and cipher_trailer_bytes more
/// @return the bytes written; 0 without a key, for a shorter packet or too little storage, and
///         once the packet count is at its end, so that no count is used twice
[[nodiscard]] std::size_t cipher_encrypt(
    PacketCipher* cipher, std::span<const uint8_t> packet, std::span<uint8_t> out
) noexcept;

/// Tells whether a packet is encrypted.
///
/// @param packet the packet
/// @return true for more than 5 bytes whose first has cipher_packet_bit
[[nodiscard]] bool cipher_packet(std::span<const uint8_t> packet) noexcept;

/// Decrypts a player's packet in place.
///
/// @param[in,out] cipher the cipher, for its counts
/// @param from the sender's player id
/// @param[in,out] packet the packet
/// @return its plain length; 0 when no key of the sender's is known
[[nodiscard]] std::size_t
cipher_decrypt(PacketCipher* cipher, uint32_t from, std::span<uint8_t> packet) noexcept;

} // namespace oa::netgame::match
