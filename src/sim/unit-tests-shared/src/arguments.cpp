// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/sim/unit_tests_shared/script.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <limits>
#include <span>

namespace oa::sim::unit_tests_shared {
namespace {

constexpr uint32_t decimal_base = 10;

/// The decimal reader retains 24 significant digits. The smallest nonzero
/// result needs at most 46 leading fractional places and the largest finite
/// value has 39 whole digits. Each binary step halves or doubles this fixed
/// decimal fraction, so no intermediate rounding depends on the host.
struct Decimal {
    static constexpr int precision = 24;
    static constexpr int whole = 39;
    static constexpr int places = 46;
    std::array<uint8_t, precision> digits{};
    int used{};
    int power{};

    void append(uint8_t digit_value, bool fraction) noexcept {
        if (fraction)
            --power;
        if (used == 0 && digit_value == 0)
            return;
        if (used < precision) {
            digits[static_cast<unsigned>(used++)] = digit_value;
        } else {
            ++power;
        }
    }

    /// Before applying a decimal scale, the significant integer is cut to
    /// 64 bits. Divide the decimal digits exactly and keep the shift separately.
    [[nodiscard]] bool fits_word() const noexcept {
        uint64_t word = 0;
        for (int i = 0; i < used; ++i) {
            const uint8_t digit_value = digits[static_cast<unsigned>(i)];
            if (word > (UINT64_MAX - digit_value) / decimal_base)
                return false;
            word = word * decimal_base + digit_value;
        }
        return true;
    }

    static void halve(std::span<uint8_t> range) noexcept {
        unsigned carry = 0;
        for (auto& d : range) {
            const unsigned pair = carry * decimal_base + d;
            d = static_cast<uint8_t>(pair / 2);
            carry = pair % 2;
        }
    }

    [[nodiscard]] float magnitude() noexcept {
        if (used == 0 || used + power < 1 - places)
            return 0;
        if (used + power > whole)
            return std::numeric_limits<float>::infinity();
        while (digits[static_cast<unsigned>(used - 1)] == 0) {
            --used;
            ++power;
        }
        int exponent = 0;
        if (power != 0) {
            while (!fits_word()) {
                halve(std::span{digits}.first(static_cast<unsigned>(used)));
                ++exponent;
            }
        }
        // Halving a 39-digit integer needs up to 129 extra decimal places.
        constexpr int half_places = std::numeric_limits<float>::max_exponent + 1;
        std::array<uint8_t, whole + precision + half_places> decimal{};
        std::copy_n(digits.begin(), used, decimal.begin() + (whole - used - power));

        // Reduce to a fraction below one, then read its leading binary digits.
        while (std::any_of(decimal.begin(), decimal.begin() + whole, [](uint8_t d) {
            return d != 0;
        })) {
            halve(decimal);
            ++exponent;
        }
        const auto bit = [&]() {
            unsigned carry = 0;
            for (auto i = decimal.size(); i > whole;) {
                auto& d = decimal[--i];
                const unsigned twice = 2u * d + carry;
                d = static_cast<uint8_t>(twice % decimal_base);
                carry = twice / decimal_base;
            }
            return carry;
        };
        while (bit() == 0)
            --exponent;
        constexpr int mantissa_bits = std::numeric_limits<float>::digits;
        constexpr int bias = std::numeric_limits<float>::max_exponent - 1;
        // The leading bit is already present. A guard bit rounds up only
        // when there are bits beyond the following bit, even at a tie.
        constexpr uint32_t leading = 1u << (mantissa_bits - 1);
        uint32_t mantissa = 1;
        for (int i = 1; i < mantissa_bits; ++i)
            mantissa = 2 * mantissa + bit();
        const unsigned guard = bit();
        const unsigned next = bit();
        const bool tail =
            std::any_of(decimal.begin() + whole, decimal.end(), [](uint8_t d) { return d != 0; });
        const uint32_t rounded = mantissa + static_cast<uint32_t>(guard && tail);
        int field = exponent - 1 + bias;
        if (field > 0 || (field == 0 && rounded == 2 * leading)) {
            if (field > 2 * bias)
                return std::numeric_limits<float>::infinity();
            return std::bit_cast<float>(
                static_cast<uint32_t>(field) * leading + (rounded - leading)
            );
        }
        // A subnormal is shifted before rounding and drops one more bit
        // afterwards. A carry into the next exponent changes the shift.
        if (rounded == 2 * leading)
            ++field;
        if (field < -mantissa_bits)
            return 0;
        const unsigned shift = static_cast<unsigned>(-field);
        const uint32_t low = (mantissa << 2) | (guard << 1) | next;
        const bool more = tail || (low & ((1u << shift) - 1)) != 0;
        const uint32_t kept =
            (low >> (shift + 2)) + static_cast<uint32_t>(((low >> (shift + 1)) & 1) && more);
        return std::bit_cast<float>(kept >> 1);
    }
};

bool digit(char c) noexcept {
    return c >= '0' && c <= '9';
}

void skip_space(std::string_view& text) noexcept {
    while (!text.empty() && (text.front() == ' ' || (text.front() >= '\t' && text.front() <= '\r')))
        text.remove_prefix(1);
}

bool take(std::string_view& text, char c) noexcept {
    if (!text.starts_with(c))
        return false;
    text.remove_prefix(1);
    return true;
}

bool negative_sign(std::string_view& text) noexcept {
    if (take(text, '-'))
        return true;
    take(text, '+');
    return false;
}

} // namespace

bool scan_integer(std::string_view& remaining, int32_t& value) noexcept {
    skip_space(remaining);
    const bool negative = negative_sign(remaining);
    if (remaining.empty() || !digit(remaining.front()))
        return false;
    uint32_t result = 0;
    do {
        result = result * decimal_base + static_cast<uint32_t>(remaining.front() - '0');
        remaining.remove_prefix(1);
    } while (!remaining.empty() && digit(remaining.front()));
    value = static_cast<int32_t>(negative ? 0u - result : result);
    return true;
}

bool scan_decimal(std::string_view& remaining, float& value) noexcept {
    skip_space(remaining);
    const bool negative = negative_sign(remaining);
    Decimal decimal;
    bool any = false;
    bool fraction = false;
    while (!remaining.empty()) {
        if (!fraction && take(remaining, '.')) {
            fraction = true;
            continue;
        }
        if (!digit(remaining.front()))
            break;
        any = true;
        decimal.append(static_cast<uint8_t>(remaining.front() - '0'), fraction);
        remaining.remove_prefix(1);
    }
    if (!any)
        return false;
    // The exponent marker and its sign are consumed even without a digit.
    if (take(remaining, 'e') || take(remaining, 'E')) {
        const bool decrease = negative_sign(remaining);
        int exponent = 0;
        // Even a whole token of fractional digits cannot offset a larger exponent.
        constexpr int limit = 256 + std::numeric_limits<float>::max_exponent10;
        while (!remaining.empty() && digit(remaining.front())) {
            if (exponent <= limit)
                exponent = exponent * 10 + (remaining.front() - '0');
            remaining.remove_prefix(1);
        }
        decimal.power += decrease ? -exponent : exponent;
    }
    const float magnitude = decimal.magnitude();
    value = negative ? -magnitude : magnitude;
    return true;
}

std::string_view scan_name(std::string_view& remaining, bool allow_underscore) noexcept {
    skip_space(remaining);
    const auto start = remaining;
    for (char c : start) {
        if (!digit(c) && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '.' &&
            !(allow_underscore && c == '_'))
            break;
        remaining.remove_prefix(1);
    }
    return start.substr(0, start.size() - remaining.size());
}

const char* DecimalNumbers::number(const char* at, float& value) noexcept {
    std::string_view remaining{at};
    return scan_decimal(remaining, value) ? remaining.data() : at;
}

const char* DecimalNumbers::integer(const char* at, int32_t& value) noexcept {
    std::string_view remaining{at};
    return scan_integer(remaining, value) ? remaining.data() : at;
}

} // namespace oa::sim::unit_tests_shared
