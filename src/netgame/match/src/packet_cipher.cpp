// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/match/packet_cipher.hpp"

#include "oa/base/sha256.hpp"
#include "oa/base/signing/key_exchange.hpp"

#include <algorithm>
#include <cstring>
#include <string_view>

namespace oa::netgame::match {
namespace {

namespace signing = oa::base::signing;
namespace sha256 = oa::base::sha256;

using Key = signing::ExchangeKey;
using Tag = std::array<uint8_t, 16>;

// The labels the keys are derived under. They are part of the wire format:
// another label gives another key.
constexpr std::string_view wrap_label = "TAFwire-wrap-v1";
constexpr std::string_view copy_label = "TAFwire-wrapc-v1";
constexpr std::string_view tag_label = "TAFwire-tag-v1";
constexpr std::string_view send_label = "TAFwire-send-v1";

// The public key every recorder of this format carries, which the host's copy
// of the game key is encrypted to.
constexpr Key copy_public_key{0xa6, 0xb2, 0x18, 0xac, 0x47, 0xf5, 0xa6, 0x59, 0x4c, 0x16, 0x97,
                              0x2c, 0xd3, 0xf3, 0x67, 0xf7, 0xd4, 0xa2, 0x1c, 0x42, 0x92, 0xfb,
                              0x2e, 0xec, 0x2f, 0xf1, 0x6a, 0x5f, 0x65, 0xac, 0xe7, 0x06};
constexpr uint8_t copy_key_id = 1;

enum class Kind : uint8_t { hello = 1, game_key = 2, key_copy = 3, ready = 4 };

constexpr std::size_t kind_offset = 3;
constexpr std::size_t hello_bytes = 0x30;
constexpr std::size_t game_key_bytes = 0x3c;
constexpr std::size_t key_copy_bytes = 0x59;
constexpr std::size_t ready_bytes = 0xc;
constexpr uint8_t message_sends = 8;
constexpr uint32_t message_interval = 30; // a second of transport time

uint32_t read_u32(const uint8_t* from) noexcept {
    return static_cast<uint32_t>(from[0]) | (static_cast<uint32_t>(from[1]) << 8) |
           (static_cast<uint32_t>(from[2]) << 16) | (static_cast<uint32_t>(from[3]) << 24);
}

void write_u32(uint8_t* to, uint32_t value) noexcept {
    for (int byte = 0; byte < 4; ++byte)
        to[byte] = static_cast<uint8_t>(value >> (8 * byte));
}

std::span<const uint8_t> bytes_of(std::string_view text) noexcept {
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

Key wrap_key(
    std::string_view label, const Key& shared, uint32_t host_id, uint32_t player_id
) noexcept {
    std::array<uint8_t, 8> ids{};
    write_u32(ids.data(), host_id);
    write_u32(ids.data() + 4, player_id);
    sha256::Hasher hasher;
    sha256::update(hasher, bytes_of(label));
    sha256::update(hasher, shared);
    sha256::update(hasher, ids);
    return sha256::finish(hasher);
}

Tag wrap_tag(const Key& key, std::span<const uint8_t> encrypted) noexcept {
    sha256::Hasher hasher;
    sha256::update(hasher, bytes_of(tag_label));
    sha256::update(hasher, key);
    sha256::update(hasher, encrypted);
    const auto digest = sha256::finish(hasher);
    Tag tag{};
    std::copy_n(digest.begin(), tag.size(), tag.begin());
    return tag;
}

Key packet_key(
    const Key& game_key, uint32_t sender_id, const std::array<uint8_t, 8>& salt
) noexcept {
    std::array<uint8_t, 4> id{};
    write_u32(id.data(), sender_id);
    sha256::Hasher hasher;
    sha256::update(hasher, bytes_of(send_label));
    sha256::update(hasher, game_key);
    sha256::update(hasher, id);
    sha256::update(hasher, salt);
    return sha256::finish(hasher);
}

/// Starts a message of a kind and length in a free place, or in the place of
/// the one nearest its end.
uint8_t* queue_message(PacketCipher& cipher, Kind kind, std::size_t size) noexcept {
    auto* slot = &*std::ranges::min_element(cipher.messages, {}, &CipherMessage::sends_left);
    *slot = CipherMessage{};
    slot->size = static_cast<uint8_t>(size);
    slot->sends_left = message_sends;
    slot->bytes[0] = key_exchange_record_type;
    slot->bytes[1] = static_cast<uint8_t>(size);
    slot->bytes[kind_offset] = static_cast<uint8_t>(kind);
    cipher.next_send = 0;
    return slot->bytes.data();
}

void queue_hello(PacketCipher& cipher) noexcept {
    auto* bytes = queue_message(cipher, Kind::hello, hello_bytes);
    write_u32(bytes + 4, cipher.own_id);
    std::ranges::copy(cipher.public_key, bytes + 8);
    std::ranges::copy(cipher.salt, bytes + 0x28);
}

/// Encrypts the game key to a public key and writes it and its tag.
bool wrap_game_key(
    const PacketCipher& cipher,
    std::string_view label,
    const Key& other,
    uint32_t player_id,
    uint8_t* encrypted,
    uint8_t* tag
) noexcept {
    Key shared{};
    if (!signing::exchange_shared_secret(cipher.secret, other, shared))
        return false;
    auto key = wrap_key(label, shared, cipher.own_id, player_id);
    std::ranges::copy(cipher.game_key, encrypted);
    signing::stream_xor(key, {}, {encrypted, cipher.game_key.size()});
    std::ranges::copy(wrap_tag(key, {encrypted, cipher.game_key.size()}), tag);
    signing::wipe(shared);
    signing::wipe(key);
    return true;
}

void queue_game_key(PacketCipher& cipher, const CipherPeer& peer) noexcept {
    std::array<uint8_t, 32> encrypted{};
    Tag tag{};
    if (!wrap_game_key(cipher, wrap_label, peer.public_key, peer.id, encrypted.data(), tag.data()))
        return;
    auto* bytes = queue_message(cipher, Kind::game_key, game_key_bytes);
    write_u32(bytes + 4, cipher.own_id);
    write_u32(bytes + 8, peer.id);
    std::ranges::copy(encrypted, bytes + 0xc);
    std::ranges::copy(tag, bytes + 0x2c);
}

void queue_key_copy(PacketCipher& cipher) noexcept {
    std::array<uint8_t, 32> encrypted{};
    Tag tag{};
    if (!wrap_game_key(
            cipher, copy_label, copy_public_key, copy_key_id, encrypted.data(), tag.data()
        ))
        return;
    auto* bytes = queue_message(cipher, Kind::key_copy, key_copy_bytes);
    bytes[4] = copy_key_id;
    write_u32(bytes + 5, cipher.own_id);
    std::ranges::copy(cipher.public_key, bytes + 9);
    std::ranges::copy(encrypted, bytes + 0x29);
    std::ranges::copy(tag, bytes + 0x49);
}

CipherPeer* find_peer(PacketCipher& cipher, uint32_t id) noexcept {
    for (std::size_t i = 0; i < cipher.peer_count; ++i)
        if (cipher.peers[i].id == id)
            return &cipher.peers[i];
    return nullptr;
}

/// Derives every packet key that can be, and tells the players who have not
/// been told that this machine has the game key.
void settle(PacketCipher& cipher) noexcept {
    if (!cipher.has_game_key)
        return;
    for (std::size_t i = 0; i < cipher.peer_count; ++i) {
        auto& peer = cipher.peers[i];
        if (!peer.packet_key_set) {
            peer.packet_key = packet_key(cipher.game_key, peer.id, peer.salt);
            peer.packet_key_set = true;
        }
        if (!peer.told_ready) {
            peer.told_ready = true;
            auto* bytes = queue_message(cipher, Kind::ready, ready_bytes);
            write_u32(bytes + 4, cipher.own_id);
            write_u32(bytes + 8, peer.id);
        }
    }
}

/// Opens the game key that waits, once its host's hello is here.
void open_waiting_key(PacketCipher& cipher) noexcept {
    if (!cipher.key_waiting || cipher.has_game_key)
        return;
    const auto* host = find_peer(cipher, cipher.key_waiting_host);
    if (host == nullptr)
        return;
    cipher.key_waiting = false;
    Key shared{};
    if (!signing::exchange_shared_secret(cipher.secret, host->public_key, shared))
        return;
    auto key = wrap_key(wrap_label, shared, host->id, cipher.own_id);
    if (signing::same_tag(wrap_tag(key, cipher.key_waiting_bytes), cipher.key_waiting_tag)) {
        cipher.game_key = cipher.key_waiting_bytes;
        signing::stream_xor(key, {}, cipher.game_key);
        cipher.own_packet_key = packet_key(cipher.game_key, cipher.own_id, cipher.salt);
        cipher.has_game_key = true;
        settle(cipher);
    }
    signing::wipe(shared);
    signing::wipe(key);
}

void read_hello(PacketCipher& cipher, std::span<const uint8_t> record) noexcept {
    const uint32_t id = read_u32(record.data() + 4);
    if (id == 0 || id == cipher.own_id)
        return;
    auto* peer = find_peer(cipher, id);
    if (peer == nullptr) {
        if (cipher.peer_count == cipher.peers.size())
            return;
        peer = &cipher.peers[cipher.peer_count++];
        peer->id = id;
        std::copy_n(record.data() + 8, peer->public_key.size(), peer->public_key.begin());
        std::copy_n(record.data() + 0x28, peer->salt.size(), peer->salt.begin());
        // The newcomer may have missed what was said before.
        queue_hello(cipher);
        if (cipher.hosting && cipher.send_key_copy)
            queue_key_copy(cipher);
    }
    settle(cipher);
    if (!cipher.hosting) {
        open_waiting_key(cipher);
    } else if (!peer->given_key) {
        peer->given_key = true;
        queue_game_key(cipher, *peer);
    }
}

signing::StreamNonce packet_nonce(uint32_t count) noexcept {
    signing::StreamNonce nonce{};
    write_u32(nonce.data(), count);
    return nonce;
}

} // namespace

void cipher_start(
    PacketCipher* cipher, bool hosting, uint32_t own_id, bool send_key_copy, const CipherSeed& seed
) noexcept {
    cipher_stop(cipher);
    cipher->on = true;
    cipher->hosting = hosting;
    cipher->own_id = own_id;
    cipher->send_key_copy = send_key_copy;
    cipher->secret = seed.secret;
    cipher->public_key = signing::exchange_public_key(seed.secret);
    cipher->salt = seed.salt;
    queue_hello(*cipher);
    if (!hosting)
        return;
    cipher->game_key = seed.game_key;
    cipher->has_game_key = true;
    cipher->own_packet_key = packet_key(cipher->game_key, own_id, cipher->salt);
    if (send_key_copy)
        queue_key_copy(*cipher);
}

void cipher_stop(PacketCipher* cipher) noexcept {
    signing::wipe(cipher->secret);
    signing::wipe(cipher->game_key);
    signing::wipe(cipher->own_packet_key);
    for (auto& peer : cipher->peers)
        signing::wipe(peer.packet_key);
    *cipher = PacketCipher{};
}

void cipher_read(PacketCipher* cipher, uint32_t from, std::span<const uint8_t> record) noexcept {
    if (!cipher->on || record.size() <= kind_offset || record[0] != key_exchange_record_type ||
        (record[1] | (record[2] << 8)) != static_cast<int>(record.size()))
        return;
    // Every kind but the copy names its sender where the others do; one that
    // names someone else is not taken.
    if (record.size() < 8 || read_u32(record.data() + 4) != from)
        return;
    const auto kind = static_cast<Kind>(record[kind_offset]);
    if (kind == Kind::hello && record.size() == hello_bytes) {
        read_hello(*cipher, record);
    } else if (kind == Kind::game_key && record.size() == game_key_bytes) {
        if (cipher->hosting || cipher->has_game_key ||
            read_u32(record.data() + 8) != cipher->own_id)
            return;
        cipher->key_waiting = true;
        cipher->key_waiting_host = from;
        std::copy_n(record.data() + 0xc, 32, cipher->key_waiting_bytes.begin());
        std::copy_n(record.data() + 0x2c, 16, cipher->key_waiting_tag.begin());
        open_waiting_key(*cipher);
    } else if (kind == Kind::ready && record.size() == ready_bytes) {
        auto* peer = find_peer(*cipher, from);
        if (peer != nullptr && read_u32(record.data() + 8) == cipher->own_id)
            peer->ready = true;
    }
}

std::span<const uint8_t>
cipher_next_message(PacketCipher* cipher, uint32_t now, std::size_t* at) noexcept {
    if (!cipher->on || (*at == 0 && now < cipher->next_send))
        return {};
    while (*at < cipher->messages.size()) {
        auto& message = cipher->messages[(*at)++];
        if (message.sends_left == 0)
            continue;
        --message.sends_left;
        cipher->next_send = now + message_interval;
        return {message.bytes.data(), message.size};
    }
    return {};
}

bool cipher_ready(const PacketCipher& cipher, uint32_t id) noexcept {
    if (!cipher.on || !cipher.has_game_key)
        return false;
    for (std::size_t i = 0; i < cipher.peer_count; ++i)
        if (cipher.peers[i].id == id)
            return cipher.peers[i].ready;
    return false;
}

std::size_t cipher_encrypt(
    PacketCipher* cipher, std::span<const uint8_t> packet, std::span<uint8_t> out
) noexcept {
    const std::size_t size = packet.size() + cipher_trailer_bytes;
    if (!cipher->on || !cipher->has_game_key || packet.size() < 2 || out.size() < size)
        return 0;
    // A count used twice under one key would give both packets away.
    if (cipher->packet_count == UINT32_MAX)
        return 0;
    const uint32_t count = ++cipher->packet_count;
    std::ranges::copy(packet, out.begin());
    signing::stream_xor(
        cipher->own_packet_key, packet_nonce(count), out.subspan(1, packet.size() - 1)
    );
    out[0] = static_cast<uint8_t>(out[0] | cipher_packet_bit);
    write_u32(out.data() + packet.size(), count);
    ++cipher->encrypted_packets;
    return size;
}

bool cipher_packet(std::span<const uint8_t> packet) noexcept {
    return packet.size() > 5 && (packet[0] & cipher_packet_bit) != 0;
}

std::size_t
cipher_decrypt(PacketCipher* cipher, uint32_t from, std::span<uint8_t> packet) noexcept {
    const auto* peer = cipher->on ? find_peer(*cipher, from) : nullptr;
    if (!cipher_packet(packet) || peer == nullptr || !peer->packet_key_set) {
        ++cipher->refused_packets;
        return 0;
    }
    const std::size_t size = packet.size() - cipher_trailer_bytes;
    const uint32_t count = read_u32(packet.data() + size);
    signing::stream_xor(peer->packet_key, packet_nonce(count), packet.subspan(1, size - 1));
    packet[0] = static_cast<uint8_t>(packet[0] & ~cipher_packet_bit);
    ++cipher->decrypted_packets;
    return size;
}

} // namespace oa::netgame::match
