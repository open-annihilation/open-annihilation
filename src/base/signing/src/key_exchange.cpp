// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/base/signing/key_exchange.hpp"

#include <monocypher.h>

#include <algorithm>

namespace oa::base::signing {

ExchangeKey exchange_public_key(const ExchangeKey& secret) noexcept {
    ExchangeKey key{};
    crypto_x25519_public_key(key.data(), secret.data());
    return key;
}

bool exchange_shared_secret(
    const ExchangeKey& secret, const ExchangeKey& other, ExchangeKey& shared
) noexcept {
    crypto_x25519(shared.data(), secret.data(), other.data());
    return std::ranges::any_of(shared, [](uint8_t byte) { return byte != 0; });
}

void stream_xor(
    const ExchangeKey& key, const StreamNonce& nonce, std::span<uint8_t> bytes
) noexcept {
    (void)crypto_chacha20_ietf(
        bytes.data(), bytes.data(), bytes.size(), key.data(), nonce.data(), 0
    );
}

bool same_tag(std::span<const uint8_t, 16> a, std::span<const uint8_t, 16> b) noexcept {
    return crypto_verify16(a.data(), b.data()) == 0;
}

void wipe(std::span<uint8_t> bytes) noexcept {
    crypto_wipe(bytes.data(), bytes.size());
}

} // namespace oa::base::signing
