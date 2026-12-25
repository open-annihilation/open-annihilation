// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The recorder peers' key exchange and encrypted packets
// (network.packet-encryption): the exchange between machines, what it refuses,
// and the bytes of each message and packet for known random bytes.

#include "oa/base/sha256.hpp"
#include "oa/base/signing/key_exchange.hpp"
#include "oa/netgame/match/packet_cipher.hpp"
#include "oa/netgame/wire_rules.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace oa::netgame::match;
using Bytes = std::vector<uint8_t>;

namespace {

int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            ++failures;                                                                            \
            std::fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                   \
        }                                                                                          \
    } while (0)

constexpr uint32_t host_id = 0x11223344;
constexpr uint32_t guest_id = 0x55667788;
constexpr uint32_t third_id = 0x99aabbcc;

CipherSeed seed(uint8_t start) {
    CipherSeed out;
    for (std::size_t i = 0; i < 32; ++i) {
        out.secret[i] = static_cast<uint8_t>(start + i);
        out.game_key[i] = static_cast<uint8_t>(start + 0x40 + i);
    }
    for (std::size_t i = 0; i < 8; ++i)
        out.salt[i] = static_cast<uint8_t>(start + 0x80 + i);
    return out;
}

std::string hex(std::span<const uint8_t> bytes) {
    std::string text;
    for (const uint8_t byte : bytes) {
        char digits[3];
        std::snprintf(digits, sizeof digits, "%02x", byte);
        text += digits;
    }
    return text;
}

/// Every message of a machine that is due.
std::vector<Bytes> messages(PacketCipher& cipher, uint32_t now) {
    std::vector<Bytes> out;
    std::size_t at = 0;
    for (auto message = cipher_next_message(&cipher, now, &at); !message.empty();
         message = cipher_next_message(&cipher, now, &at))
        out.emplace_back(message.begin(), message.end());
    return out;
}

/// The first message of a kind.
Bytes of_kind(const std::vector<Bytes>& all, uint8_t kind) {
    for (const auto& message : all)
        if (message[3] == kind)
            return message;
    return {};
}

using Machines = std::vector<PacketCipher*>;

/// Passes every machine's messages to the others for some seconds.
void talk(const Machines& machines, uint32_t from_second, uint32_t seconds) {
    for (uint32_t second = from_second; second < from_second + seconds; ++second)
        for (auto* sender : machines)
            for (const auto& message : messages(*sender, second * 30))
                for (auto* other : machines)
                    if (other != sender)
                        cipher_read(other, sender->own_id, message);
}

void three_machines_agree() {
    auto host = std::make_unique<PacketCipher>();
    auto guest = std::make_unique<PacketCipher>();
    auto third = std::make_unique<PacketCipher>();
    cipher_start(host.get(), true, host_id, std::nullopt, seed(1));
    cipher_start(guest.get(), false, guest_id, std::nullopt, seed(33));
    CHECK(!cipher_ready(*host, guest_id) && host->has_game_key && !guest->has_game_key);
    talk({host.get(), guest.get()}, 0, 3);
    CHECK(cipher_ready(*host, guest_id) && cipher_ready(*guest, host_id));
    CHECK(guest->game_key == host->game_key);
    // One that comes later, after every first hello has stopped.
    talk({host.get(), guest.get()}, 3, 20);
    CHECK(messages(*host, 5000).empty());
    cipher_start(third.get(), false, third_id, std::nullopt, seed(65));
    talk({host.get(), guest.get(), third.get()}, 200, 4);
    for (const auto* machine : {host.get(), guest.get()})
        CHECK(cipher_ready(*machine, third_id));
    CHECK(cipher_ready(*third, host_id) && cipher_ready(*third, guest_id));
    // No message ever holds the game key as it is, and no copy was asked for.
    CHECK(host->game_key == third->game_key);

    // What one encrypts each of the others reads.
    const Bytes plain{0x03, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
    Bytes sealed(plain.size() + cipher_trailer_bytes);
    for (int round = 0; round < 3; ++round) {
        CHECK(cipher_encrypt(guest.get(), plain, sealed) == sealed.size());
        CHECK(cipher_packet(sealed) && sealed[0] == 0x83);
        for (auto* reader : {host.get(), third.get()}) {
            Bytes packet = sealed;
            CHECK(cipher_decrypt(reader, guest_id, packet) == plain.size());
            packet.resize(plain.size());
            CHECK(packet == plain);
        }
    }
    CHECK(guest->encrypted_packets == 3 && host->decrypted_packets == 3);
    // The same packet never goes out the same way twice.
    Bytes again(sealed.size());
    CHECK(cipher_encrypt(guest.get(), plain, again) == again.size() && again != sealed);
    // From a player whose key is not known it is refused.
    Bytes stray = sealed;
    CHECK(cipher_decrypt(host.get(), 7, stray) == 0 && host->refused_packets == 1);
    cipher_stop(host.get());
    CHECK(!host->on && !host->has_game_key && !cipher_ready(*host, guest_id));
}

void bad_messages_change_nothing() {
    auto host = std::make_unique<PacketCipher>();
    auto guest = std::make_unique<PacketCipher>();
    cipher_start(host.get(), true, host_id, std::nullopt, seed(1));
    cipher_start(guest.get(), false, guest_id, std::nullopt, seed(33));
    const auto guest_hello = of_kind(messages(*guest, 0), 1);
    const auto host_hello = of_kind(messages(*host, 0), 1);
    // A hello under another player's name, one cut short, one with a wrong length.
    cipher_read(host.get(), third_id, guest_hello);
    cipher_read(host.get(), guest_id, std::span(guest_hello).first(40));
    auto long_hello = guest_hello;
    long_hello[1] = 0x31;
    cipher_read(host.get(), guest_id, long_hello);
    CHECK(host->peer_count == 0);
    cipher_read(host.get(), guest_id, guest_hello);
    const auto key = of_kind(messages(*host, 30), 2);
    CHECK(key.size() == 0x3c);
    // The game key waits for the host's hello, and a changed one is refused.
    auto changed = key;
    changed[0x10] ^= 1;
    cipher_read(guest.get(), host_id, changed);
    CHECK(!guest->has_game_key && guest->key_waiting);
    cipher_read(guest.get(), host_id, host_hello);
    CHECK(!guest->has_game_key && !guest->key_waiting);
    cipher_read(guest.get(), host_id, key);
    CHECK(guest->has_game_key);
    // Without the other side's word nothing is ready.
    CHECK(!cipher_ready(*guest, host_id));
    // An all-zero public key gives no secret, and gets no game key.
    auto zero = guest_hello;
    std::memset(zero.data() + 8, 0, 32);
    zero[4] = 9;
    zero[5] = zero[6] = zero[7] = 0;
    cipher_read(host.get(), 9, zero);
    for (const auto& message : messages(*host, 60))
        CHECK(message[3] != 2 || message[8] != 9);
    // Too short to encrypt, and nothing is without a key.
    Bytes out(16);
    const Bytes one{3};
    CHECK(cipher_encrypt(host.get(), one, out) == 0);
    CHECK(!cipher_packet(Bytes{0x83, 1, 2, 3, 4}));
}

// The bytes for known random bytes. The original recorder's own code takes
// these messages and derives the same keys.
void known_bytes() {
    auto host = std::make_unique<PacketCipher>();
    auto guest = std::make_unique<PacketCipher>();
    cipher_start(host.get(), true, host_id, oa::netgame::recorder_platform_key, seed(1));
    cipher_start(guest.get(), false, guest_id, std::nullopt, seed(33));
    const auto first = messages(*host, 0);
    cipher_read(guest.get(), host_id, of_kind(first, 1));
    cipher_read(host.get(), guest_id, of_kind(messages(*guest, 0), 1));
    const auto second = messages(*host, 30);
    cipher_read(guest.get(), host_id, of_kind(second, 2));
    const Bytes plain{0x04, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08};
    Bytes sealed(plain.size() + cipher_trailer_bytes);
    CHECK(cipher_encrypt(host.get(), plain, sealed) == sealed.size());
    CHECK(
        hex(of_kind(first, 1)) == "f73000014433221107a37cbc142093c8b755dc1b10e86cb426374ad16aa853ed"
                                  "0bdfc0b2b86d1c7c8182838485868788"
    );
    CHECK(
        hex(of_kind(messages(*guest, 30), 1)) ==
        "f7300001887766555869aff450549732cbaaed5e5df9b30a6da31cb0e5742bad"
        "5ad4a1a768f1a67ba1a2a3a4a5a6a7a8"
    );
    CHECK(
        hex(of_kind(second, 2)) ==
        "f73c00024433221188776655de003eb11aee20b20e908ed3b1205ab7de1b5da9"
        "d9a00555859341f65c99bc295cdcb4828e9202b2b289983fe784084c"
    );
    CHECK(
        hex(of_kind(first, 3)) == "f7590003014433221107a37cbc142093c8b755dc1b10e86cb426374ad16aa853"
                                  "ed0bdfc0b2b86d1c7caebf53277753bac3e93434b6925b415b2b783f68758cc3"
                                  "56502c397105622c45c016bbd34bbbea08dbe0d2637c71f24b"
    );
    CHECK(hex(of_kind(second, 4)) == "f70c00044433221188776655");
    CHECK(
        hex(host->own_packet_key) ==
        "0285b02dcfa14d6872a34f7606f1b4e869777d69c9ccfdfb98668ec59c471540"
    );
    CHECK(hex(sealed) == "84691bc12ebce6754a01000000");
}

// The host's copy of the game key goes to the key the launch names, and to no
// one without it: only that key's private half opens it.
void copy_goes_to_the_named_key() {
    namespace signing = oa::base::signing;
    const auto platform = seed(0x90).secret;
    const auto platform_key = signing::exchange_public_key(platform);
    auto host = std::make_unique<PacketCipher>();
    cipher_start(host.get(), true, host_id, platform_key, seed(1));
    CHECK(host->copy_sent);
    const auto copy = of_kind(messages(*host, 0), 3);
    CHECK(copy.size() == 0x59);
    if (copy.size() != 0x59)
        return;
    const auto open = [&copy](const std::array<uint8_t, 32>& secret) {
        std::array<uint8_t, 32> sender{};
        std::copy_n(copy.begin() + 9, 32, sender.begin());
        std::array<uint8_t, 32> shared{};
        CHECK(signing::exchange_shared_secret(secret, sender, shared));
        // The key: SHA-256 of the label, the secret, the host's id and the key number.
        oa::base::sha256::Hasher hasher;
        const std::string_view label = "TAFwire-wrapc-v1";
        const std::array<uint8_t, 8> ids{0x44, 0x33, 0x22, 0x11, 1, 0, 0, 0};
        oa::base::sha256::update(
            hasher, {reinterpret_cast<const uint8_t*>(label.data()), label.size()}
        );
        oa::base::sha256::update(hasher, shared);
        oa::base::sha256::update(hasher, ids);
        const auto key = oa::base::sha256::finish(hasher);
        std::array<uint8_t, 32> opened{};
        std::copy_n(copy.begin() + 0x29, 32, opened.begin());
        signing::stream_xor(key, {}, opened);
        return opened;
    };
    CHECK(open(platform) == host->game_key);
    CHECK(open(seed(0x91).secret) != host->game_key);

    // Without a key there is no copy, and a player who joins never sends one.
    cipher_start(host.get(), true, host_id, std::nullopt, seed(1));
    CHECK(!host->copy_sent && of_kind(messages(*host, 0), 3).empty());
    auto guest = std::make_unique<PacketCipher>();
    cipher_start(guest.get(), false, guest_id, platform_key, seed(33));
    talk({host.get(), guest.get()}, 0, 3);
    CHECK(!guest->copy_sent && guest->has_game_key);
}

// A key and a count together never encrypt two packets: the count goes up by
// one for every packet whoever it is for, and stops at its end; and no two
// players, nor two games of one player, share a key.
void no_nonce_repeats() {
    auto host = std::make_unique<PacketCipher>();
    auto guest = std::make_unique<PacketCipher>();
    cipher_start(host.get(), true, host_id, std::nullopt, seed(1));
    cipher_start(guest.get(), false, guest_id, std::nullopt, seed(33));
    talk({host.get(), guest.get()}, 0, 3);
    CHECK(host->own_packet_key != guest->own_packet_key);
    const Bytes plain{0x04, 0, 0, 0, 0, 0, 0, 0, 0};
    Bytes sealed(plain.size() + cipher_trailer_bytes);
    for (uint8_t count = 1; count <= 200; ++count) {
        CHECK(cipher_encrypt(host.get(), plain, sealed) == sealed.size());
        CHECK(sealed[plain.size()] == count && sealed[plain.size() + 1] == 0);
    }
    host->packet_count = UINT32_MAX - 1;
    CHECK(cipher_encrypt(host.get(), plain, sealed) == sealed.size());
    CHECK(cipher_encrypt(host.get(), plain, sealed) == 0 && host->packet_count == UINT32_MAX);

    // The next game starts its count again, under other keys.
    const auto earlier = guest->own_packet_key;
    cipher_start(host.get(), true, host_id, std::nullopt, seed(2));
    cipher_start(guest.get(), false, guest_id, std::nullopt, seed(34));
    talk({host.get(), guest.get()}, 0, 3);
    CHECK(guest->has_game_key && guest->own_packet_key != earlier);
    // The player's own salt alone is enough for that, whatever the host sends.
    auto same_game_key = seed(35);
    same_game_key.game_key = seed(2).game_key;
    const auto second = guest->own_packet_key;
    cipher_start(host.get(), true, host_id, std::nullopt, seed(2));
    cipher_start(guest.get(), false, guest_id, std::nullopt, same_game_key);
    talk({host.get(), guest.get()}, 0, 3);
    CHECK(guest->has_game_key && guest->own_packet_key != second);
}

} // namespace

int main() {
    three_machines_agree();
    bad_messages_change_nothing();
    known_bytes();
    copy_goes_to_the_named_key();
    no_nonce_repeats();
    if (failures != 0) {
        std::fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    std::puts("packet cipher: all tests passed");
    return 0;
}
