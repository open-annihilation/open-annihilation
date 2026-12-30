// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// MD5 over the example messages whose digests RFC 1321 publishes. Each is
// fed whole and as two pieces, and finishing a prefix leaves the hasher
// able to take the rest.
#include "oa/base/md5.hpp"

#include <cstdio>
#include <string_view>

namespace {

namespace md5 = oa::base::md5;

int failures = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            std::fprintf(stderr, "%s:%d: check failed: %s\n", __FILE__, __LINE__, #condition);     \
            ++failures;                                                                            \
        }                                                                                          \
    } while (false)

std::span<const uint8_t> bytes_of(std::string_view text) {
    return {reinterpret_cast<const uint8_t*>(text.data()), text.size()};
}

int nibble(char digit) {
    if (digit >= '0' && digit <= '9')
        return digit - '0';
    return digit - 'a' + 10;
}

md5::Digest digest_hex(std::string_view hex) {
    md5::Digest out{};
    for (size_t index = 0; index < out.size(); ++index)
        out[index] =
            static_cast<uint8_t>((nibble(hex[index * 2]) << 4) | nibble(hex[index * 2 + 1]));
    return out;
}

struct Example {
    std::string_view message;
    std::string_view digest;
};

// The published examples. The 80-digit message fills more than one block.
constexpr Example examples[]{
    {"", "d41d8cd98f00b204e9800998ecf8427e"},
    {"a", "0cc175b9c0f1b6a831c399e269772661"},
    {"abc", "900150983cd24fb0d6963f7d28e17f72"},
    {"message digest", "f96b697d7cb7938d525a2f31aaf161d0"},
    {"abcdefghijklmnopqrstuvwxyz", "c3fcd3d76192e4007dfb496cca67e13b"},
    {"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789",
     "d174ab98d277d9f5a5611c2c9f419d9f"},
    {"12345678901234567890123456789012345678901234567890123456789012345678901234567890",
     "57edf4a22be3c955ac49da2e2107b67a"},
};

void test_examples() {
    for (const auto& example : examples) {
        const md5::Digest want = digest_hex(example.digest);
        CHECK(md5::digest_of(bytes_of(example.message)) == want);
        const size_t split = example.message.size() / 2;
        md5::Hasher hasher;
        md5::update(hasher, bytes_of(example.message.substr(0, split)));
        md5::update(hasher, bytes_of(example.message.substr(split)));
        CHECK(md5::finish(hasher) == want);
    }
}

void test_finish_leaves_hasher() {
    const std::string_view message = "abc";
    md5::Hasher hasher;
    md5::update(hasher, bytes_of(message.substr(0, 2)));
    CHECK(md5::finish(hasher) == digest_hex("187ef4436122d1cc2f40dc2b92f0eba0"));
    md5::update(hasher, bytes_of(message.substr(2)));
    CHECK(md5::finish(hasher) == digest_hex("900150983cd24fb0d6963f7d28e17f72"));
}

} // namespace

int main() {
    test_examples();
    test_finish_leaves_hasher();
    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::puts("md5 checks passed");
    return 0;
}
