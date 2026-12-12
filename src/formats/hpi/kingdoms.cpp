// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/formats/hpi.hpp"

#include "kingdoms_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace oa {
namespace {

constexpr std::uint32_t kKeyByteLimit = 1U << 20;

char ascii_lower(char value) noexcept {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value + ('a' - 'A')) : value;
}

char ascii_upper(char value) noexcept {
    return value >= 'a' && value <= 'z' ? static_cast<char>(value - ('a' - 'A')) : value;
}

bool same_name(std::string_view left, std::string_view right) noexcept {
    if (left.size() != right.size())
        return false;
    for (std::size_t index = 0; index < left.size(); ++index)
        if (ascii_lower(left[index]) != ascii_lower(right[index]))
            return false;
    return true;
}

bool name_less(const std::filesystem::path& left, const std::filesystem::path& right) noexcept {
    const auto a = left.filename().string();
    const auto b = right.filename().string();
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return static_cast<unsigned char>(ascii_upper(x)) <
               static_cast<unsigned char>(ascii_upper(y));
    });
}

/// A non-negative integer, little-endian 32-bit limbs, no leading zero limb.
struct Wide {
    std::vector<std::uint32_t> limb;

    [[nodiscard]] bool zero() const noexcept { return limb.empty(); }

    void trim() {
        while (!limb.empty() && limb.back() == 0)
            limb.pop_back();
    }

    void shift_byte(std::uint8_t byte) {
        std::uint32_t carry = byte;
        for (auto& part : limb) {
            const auto value = (static_cast<std::uint64_t>(part) << 8) + carry;
            part = static_cast<std::uint32_t>(value);
            carry = static_cast<std::uint32_t>(value >> 32);
        }
        if (carry != 0)
            limb.push_back(carry);
    }

    [[nodiscard]] static Wide from_bytes(std::span<const std::uint8_t> bytes) {
        Wide value;
        for (const auto byte : bytes)
            value.shift_byte(byte);
        value.trim();
        return value;
    }

    [[nodiscard]] static Wide from_word(std::uint32_t word) {
        Wide value;
        if (word != 0)
            value.limb.push_back(word);
        return value;
    }

    [[nodiscard]] int compare(const Wide& other) const noexcept {
        if (limb.size() != other.limb.size())
            return limb.size() < other.limb.size() ? -1 : 1;
        for (std::size_t index = limb.size(); index-- > 0;) {
            if (limb[index] != other.limb[index])
                return limb[index] < other.limb[index] ? -1 : 1;
        }
        return 0;
    }

    void add_word(std::uint32_t word) {
        std::uint64_t carry = word;
        for (auto& part : limb) {
            carry += part;
            part = static_cast<std::uint32_t>(carry);
            carry >>= 32;
            if (carry == 0)
                return;
        }
        if (carry != 0)
            limb.push_back(static_cast<std::uint32_t>(carry));
    }

    void add(const Wide& other) {
        std::uint64_t carry = 0;
        const auto count = std::max(limb.size(), other.limb.size());
        limb.resize(count);
        for (std::size_t index = 0; index < count; ++index) {
            carry += limb[index];
            if (index < other.limb.size())
                carry += other.limb[index];
            limb[index] = static_cast<std::uint32_t>(carry);
            carry >>= 32;
        }
        if (carry != 0)
            limb.push_back(static_cast<std::uint32_t>(carry));
    }

    /// Subtracts `other`, which is no greater than this value.
    void subtract(const Wide& other) {
        std::int64_t borrow = 0;
        for (std::size_t index = 0; index < limb.size(); ++index) {
            auto value = static_cast<std::int64_t>(limb[index]) - borrow;
            if (index < other.limb.size())
                value -= other.limb[index];
            if (value < 0) {
                value += static_cast<std::int64_t>(1) << 32;
                borrow = 1;
            } else {
                borrow = 0;
            }
            limb[index] = static_cast<std::uint32_t>(value);
        }
        trim();
    }

    void shift_bit() {
        std::uint32_t carry = 0;
        for (auto& part : limb) {
            const auto next = part >> 31;
            part = (part << 1) | carry;
            carry = next;
        }
        if (carry != 0)
            limb.push_back(carry);
    }

    void unshift_bit() {
        std::uint32_t carry = 0;
        for (std::size_t index = limb.size(); index-- > 0;) {
            const auto next = limb[index] & 1U;
            limb[index] = (limb[index] >> 1) | (carry << 31);
            carry = next;
        }
        trim();
    }

    [[nodiscard]] int bit_length() const noexcept {
        if (limb.empty())
            return 0;
        auto top = limb.back();
        int bits = 0;
        while (top != 0) {
            ++bits;
            top >>= 1;
        }
        return static_cast<int>((limb.size() - 1) * 32) + bits;
    }

    [[nodiscard]] bool bit(int index) const noexcept {
        const auto at = static_cast<std::size_t>(index) / 32U;
        if (at >= limb.size())
            return false;
        return ((limb[at] >> (static_cast<unsigned>(index) % 32U)) & 1U) != 0;
    }

    [[nodiscard]] static Wide multiply(const Wide& left, const Wide& right) {
        Wide product;
        if (left.zero() || right.zero())
            return product;
        product.limb.assign(left.limb.size() + right.limb.size(), 0);
        for (std::size_t i = 0; i < left.limb.size(); ++i) {
            for (std::size_t j = 0; j < right.limb.size(); ++j) {
                auto value =
                    static_cast<std::uint64_t>(left.limb[i]) * right.limb[j] + product.limb[i + j];
                product.limb[i + j] = static_cast<std::uint32_t>(value);
                auto carry = value >> 32;
                auto at = i + j + 1;
                while (carry != 0) {
                    if (at == product.limb.size())
                        product.limb.push_back(0);
                    value = product.limb[at] + carry;
                    product.limb[at] = static_cast<std::uint32_t>(value);
                    carry = value >> 32;
                    ++at;
                }
            }
        }
        product.trim();
        return product;
    }

    /// `n mod modulus`. A zero modulus is left unchanged; callers pass a real one.
    [[nodiscard]] static Wide modulo(Wide value, const Wide& modulus) {
        if (modulus.zero() || value.compare(modulus) < 0)
            return value;
        Wide remainder;
        const int bits = value.bit_length();
        for (int index = bits - 1; index >= 0; --index) {
            remainder.shift_bit();
            if (value.bit(index))
                remainder.add_word(1);
            if (remainder.compare(modulus) >= 0)
                remainder.subtract(modulus);
        }
        return remainder;
    }

    [[nodiscard]] static Wide power(Wide base, Wide exponent, const Wide& modulus) {
        Wide result = from_word(1);
        base = modulo(std::move(base), modulus);
        while (!exponent.zero()) {
            if ((exponent.limb[0] & 1U) != 0)
                result = modulo(multiply(result, base), modulus);
            exponent.unshift_bit();
            if (!exponent.zero())
                base = modulo(multiply(base, base), modulus);
        }
        return result;
    }
};

std::uint32_t mix_word(std::span<const std::uint8_t> bytes) noexcept {
    std::uint8_t total = 0;
    std::uint8_t mixed = 0;
    std::uint8_t folded = 0;
    std::uint8_t added = 0;
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        const auto byte = bytes[index];
        const auto low = static_cast<std::uint8_t>(index);
        total = static_cast<std::uint8_t>(total + byte);
        mixed = static_cast<std::uint8_t>(mixed ^ byte);
        folded = static_cast<std::uint8_t>(folded + static_cast<std::uint8_t>(low ^ byte));
        added = static_cast<std::uint8_t>(added ^ static_cast<std::uint8_t>(low + byte));
    }
    return static_cast<std::uint32_t>(total) | (static_cast<std::uint32_t>(mixed) << 8) |
           (static_cast<std::uint32_t>(folded) << 16) | (static_cast<std::uint32_t>(added) << 24);
}

/// Reads a BER length. Returns false when the length runs past the buffer.
bool read_length(std::span<const std::uint8_t> bytes, std::size_t& cursor, std::size_t& length) {
    if (cursor >= bytes.size())
        return false;
    const auto first = bytes[cursor++];
    if ((first & 0x80U) == 0) {
        length = first;
        return true;
    }
    const auto count = first & 0x7FU;
    if (count == 0 || count > 4 || cursor + count > bytes.size())
        return false;
    length = 0;
    for (unsigned index = 0; index < count; ++index)
        length = (length << 8) | bytes[cursor++];
    return true;
}

std::vector<std::uint8_t> digest_bytes(std::span<const std::uint8_t> bytes) {
    const auto word = mix_word(bytes);
    const auto words = bytes.size() / 4;
    std::uint32_t sum = 0;
    std::uint32_t mixed = 0;
    std::uint32_t folded = 0;
    std::uint32_t added = 0;
    if (words != 0) {
        auto index = static_cast<std::uint32_t>(words - 1);
        for (std::size_t at = 0; at < words; ++at) {
            const auto value = static_cast<std::uint32_t>(bytes[at * 4]) |
                               (static_cast<std::uint32_t>(bytes[at * 4 + 1]) << 8) |
                               (static_cast<std::uint32_t>(bytes[at * 4 + 2]) << 16) |
                               (static_cast<std::uint32_t>(bytes[at * 4 + 3]) << 24);
            mixed ^= value;
            sum += value;
            folded += value ^ index;
            added ^= value + index;
            --index;
        }
    }
    std::vector<std::uint8_t> out(24);
    const auto size = static_cast<std::uint32_t>(bytes.size());
    const std::uint32_t parts[] = {size, word, sum, mixed, folded, added};
    for (std::size_t index = 0; index < 6; ++index) {
        out[index * 4] = static_cast<std::uint8_t>(parts[index]);
        out[index * 4 + 1] = static_cast<std::uint8_t>(parts[index] >> 8);
        out[index * 4 + 2] = static_cast<std::uint8_t>(parts[index] >> 16);
        out[index * 4 + 3] = static_cast<std::uint8_t>(parts[index] >> 24);
    }
    return out;
}

std::uint32_t load_le32(const std::uint8_t* bytes) noexcept {
    return static_cast<std::uint32_t>(bytes[0]) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
           (static_cast<std::uint32_t>(bytes[2]) << 16) |
           (static_cast<std::uint32_t>(bytes[3]) << 24);
}

bool read_exact(std::istream& input, std::uint64_t offset, std::span<std::uint8_t> output) {
    input.clear();
    input.seekg(static_cast<std::streamoff>(offset));
    if (!input)
        return false;
    input.read(reinterpret_cast<char*>(output.data()), static_cast<std::streamsize>(output.size()));
    return input.gcount() == static_cast<std::streamsize>(output.size());
}

std::optional<std::filesystem::path>
find_named(const std::filesystem::path& folder, std::string_view name) {
    std::error_code error;
    std::filesystem::directory_iterator entries(folder, error);
    if (error)
        return std::nullopt;
    for (const auto& entry : entries) {
        if (!entry.is_regular_file(error))
            continue;
        if (same_name(entry.path().filename().string(), name))
            return entry.path();
    }
    return std::nullopt;
}

bool version_is(const std::filesystem::path& path, std::uint32_t version) {
    std::ifstream input(path, std::ios::binary);
    std::uint8_t bytes[8] = {};
    input.read(reinterpret_cast<char*>(bytes), sizeof bytes);
    if (input.gcount() != static_cast<std::streamsize>(sizeof bytes))
        return false;
    return load_le32(bytes) == formats::hpi::HeaderMarker && load_le32(bytes + 4) == version;
}

bool gog_marker(const std::filesystem::path& folder) {
    if (find_named(folder, "goggame.dll"))
        return true;
    std::error_code error;
    std::filesystem::directory_iterator entries(folder, error);
    if (error)
        return false;
    for (const auto& entry : entries) {
        if (!entry.is_regular_file(error))
            continue;
        const auto name = entry.path().filename().string();
        std::string lower;
        lower.resize(name.size());
        std::transform(name.begin(), name.end(), lower.begin(), ascii_lower);
        if (lower.rfind("goggame-", 0) == 0 && lower.size() > std::string("goggame-.info").size() &&
            lower.ends_with(".info"))
            return true;
    }
    return false;
}

} // namespace

namespace hpi_detail {

SignatureKey load_signature_key(std::span<const std::uint8_t> bytes) {
    SignatureKey key;
    if (bytes.empty() || mix_word(bytes) == 0)
        return key;
    if (bytes.size() < 2 || bytes[0] != 0x30)
        return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
    std::size_t cursor = 1;
    std::size_t length = 0;
    if (!read_length(bytes, cursor, length) || cursor + length > bytes.size())
        return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
    const auto end = cursor + length;
    std::vector<Wide> values;
    while (cursor < end) {
        if (bytes[cursor++] != 0x02)
            return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
        std::size_t size = 0;
        if (!read_length(bytes, cursor, size) || cursor + size > end)
            return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
        values.push_back(Wide::from_bytes(bytes.subspan(cursor, size)));
        cursor += size;
    }
    if (values.size() != 4 || cursor != end)
        return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
    key.state = KeyState::active;
    key.modulus = std::move(values[0].limb);
    key.order = std::move(values[1].limb);
    key.generator = std::move(values[2].limb);
    key.public_value = std::move(values[3].limb);
    Wide order;
    order.limb = key.order;
    const int bits = order.bit_length();
    key.half = bits == 0 ? 0 : (bits + 7) / 8;
    if (key.half == 0 || key.modulus.empty())
        return SignatureKey{KeyState::malformed, {}, {}, {}, {}, 0};
    return key;
}

bool signature_accepts(const SignatureKey& key, const std::filesystem::path& archive) {
    if (key.state != KeyState::active || key.half <= 0)
        return false;
    std::ifstream input(archive, std::ios::binary);
    std::uint8_t header[formats::hpi::HeaderSizeV2] = {};
    if (!read_exact(input, 0, header))
        return false;
    if (load_le32(header) != formats::hpi::HeaderMarker ||
        load_le32(header + 4) != formats::hpi::VersionV2)
        return false;
    const auto directory_at = load_le32(header + 8);
    const auto directory_size = load_le32(header + 12);
    if (directory_size > kKeyByteLimit)
        return false;
    std::vector<std::uint8_t> directory(directory_size);
    if (!directory.empty() && !read_exact(input, directory_at, directory))
        return false;
    std::vector<std::uint8_t> blob(20 + directory.size());
    std::copy_n(header + 8, 20, blob.begin());
    if (!directory.empty())
        std::copy(directory.begin(), directory.end(), blob.begin() + 20);
    const auto signature_at = load_le32(header + 28);
    const auto signature_bytes = static_cast<std::size_t>(key.half) * 2U;
    std::vector<std::uint8_t> signature(signature_bytes);
    if (!read_exact(input, signature_at, signature))
        return false;
    const auto digest = digest_bytes(blob);
    Wide message = Wide::from_bytes(digest);
    Wide modulus;
    modulus.limb = key.modulus;
    Wide order;
    order.limb = key.order;
    Wide generator;
    generator.limb = key.generator;
    Wide public_value;
    public_value.limb = key.public_value;
    Wide r_value = Wide::from_bytes(std::span(signature).first(static_cast<std::size_t>(key.half)));
    Wide s_value =
        Wide::from_bytes(std::span(signature).subspan(static_cast<std::size_t>(key.half)));
    if (r_value.zero())
        return false;
    const auto left = Wide::power(generator, s_value, modulus);
    const auto right = Wide::power(public_value, r_value, modulus);
    auto element = Wide::modulo(Wide::multiply(left, right), modulus);
    element.add(message);
    element = Wide::modulo(std::move(element), order);
    return element.compare(r_value) == 0;
}

} // namespace hpi_detail

KingdomsInstall inspect_kingdoms_install(const std::filesystem::path& folder) {
    KingdomsInstall install;
    const auto data = find_named(folder, "data.hpi");
    if (!data || !version_is(*data, formats::hpi::VersionV2))
        return install;
    install.present = true;
    install.gog = gog_marker(folder);
    const auto plague = find_named(folder, "IPData.hpi");
    const auto missions = find_named(folder, "IPMissions.hpi");
    install.iron_plague = plague && missions && version_is(*plague, formats::hpi::VersionV2) &&
                          version_is(*missions, formats::hpi::VersionV2);
    return install;
}

DiscoveryPlan kingdoms_discovery_plan() {
    DiscoveryPlan plan;
    plan.scan = DiscoveryScan::kingdoms;
    plan.ufo_pattern = "*.UFO";
    plan.hpi_pattern = "*.HPI";
    plan.hpi_limit = -1;
    plan.disc_pattern = "*.hpi";
    plan.signature_key = "Kingdoms.key";
    return plan;
}

std::vector<std::filesystem::path> kingdoms_map_packages(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> packages;
    std::error_code error;
    std::filesystem::directory_iterator top(folder, error);
    if (error)
        return packages;
    std::optional<std::filesystem::path> maps;
    for (const auto& entry : top) {
        if (!entry.is_directory(error))
            continue;
        if (same_name(entry.path().filename().string(), "Maps"))
            maps = entry.path();
    }
    if (!maps)
        return packages;
    std::filesystem::directory_iterator entries(*maps, error);
    if (error)
        return packages;
    for (const auto& entry : entries) {
        if (!entry.is_regular_file(error))
            continue;
        const auto name = entry.path().filename().string();
        if (name.size() >= 4 && same_name(std::string_view(name).substr(name.size() - 4), ".kmp"))
            packages.push_back(entry.path());
    }
    std::sort(packages.begin(), packages.end(), name_less);
    return packages;
}

} // namespace oa
