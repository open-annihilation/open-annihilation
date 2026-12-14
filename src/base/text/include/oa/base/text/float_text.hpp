// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// A float as the shortest text that reads back as the same float, in the
// general format, without the C library: every platform the engine builds
// for writes the same characters. Nothing here allocates or throws.

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>

namespace oa::base::text {

/// Most characters float_text writes, as in "-1.00000006e+06" or "-0.000100000005".
inline constexpr std::size_t float_text_length = 15;

namespace float_text_detail {

/// An unsigned integer of 256 bits, least significant word first. A float's
/// digits need at most about 160: the denominator of the smallest float.
struct Wide {
    std::array<uint32_t, 8> words{};
};

/// The integer `value` shifted left by `bits`, under 224.
///
/// @param value the low word
/// @param bits the shift
/// @return the integer
constexpr Wide shifted(uint32_t value, unsigned bits) noexcept {
    Wide result;
    const unsigned word = bits / 32;
    const unsigned bit = bits % 32;
    result.words[word] = value << bit;
    if (bit != 0 && word + 1 < result.words.size())
        result.words[word + 1] = value >> (32 - bit);
    return result;
}

/// Multiplies `number` by `factor` in place. The product must fit.
///
/// @param number the integer
/// @param factor the multiplier
constexpr void multiply(Wide& number, uint32_t factor) noexcept {
    uint64_t carry = 0;
    for (uint32_t& word : number.words) {
        const uint64_t product = static_cast<uint64_t>(word) * factor + carry;
        word = static_cast<uint32_t>(product);
        carry = product >> 32;
    }
}

/// Adds `right` to `left` in place. The sum must fit.
///
/// @param left the integer added to
/// @param right the integer added
constexpr void add(Wide& left, const Wide& right) noexcept {
    uint64_t carry = 0;
    for (std::size_t index = 0; index < left.words.size(); ++index) {
        const uint64_t sum = static_cast<uint64_t>(left.words[index]) + right.words[index] + carry;
        left.words[index] = static_cast<uint32_t>(sum);
        carry = sum >> 32;
    }
}

/// Subtracts `right` from `left` in place. `left` must not be smaller.
///
/// @param left the integer subtracted from
/// @param right the integer subtracted
constexpr void subtract(Wide& left, const Wide& right) noexcept {
    uint64_t borrow = 0;
    for (std::size_t index = 0; index < left.words.size(); ++index) {
        const uint64_t difference =
            static_cast<uint64_t>(left.words[index]) - right.words[index] - borrow;
        left.words[index] = static_cast<uint32_t>(difference);
        borrow = (difference >> 32) & 1;
    }
}

/// Compares two integers.
///
/// @param left the first
/// @param right the second
/// @return below zero, zero or above zero as `left` is smaller, equal or larger
constexpr int compare(const Wide& left, const Wide& right) noexcept {
    for (std::size_t index = left.words.size(); index-- > 0;) {
        if (left.words[index] != right.words[index])
            return left.words[index] < right.words[index] ? -1 : 1;
    }
    return 0;
}

/// Writes the exponent of the scientific form: a sign, then at least two digits.
///
/// @param out where the characters go
/// @param exponent the power of ten
/// @return one past the last character written
constexpr char* write_exponent(char* out, int exponent) noexcept {
    *out++ = 'e';
    *out++ = exponent < 0 ? '-' : '+';
    const int magnitude = exponent < 0 ? -exponent : exponent;
    if (magnitude >= 10) {
        *out++ = static_cast<char>('0' + magnitude / 10);
        *out++ = static_cast<char>('0' + magnitude % 10);
    } else {
        *out++ = '0';
        *out++ = static_cast<char>('0' + magnitude);
    }
    return out;
}

} // namespace float_text_detail

/// Writes a float as `std::to_chars(first, last, value, std::chars_format::general)`
/// writes it, character for character.
///
/// The digits are the fewest that read back as `value` under round-to-nearest;
/// of two such spellings the one nearer `value` is written, and an exact tie
/// keeps an even last digit. They are written as `%g` lays them out: fixed when
/// the power of ten of the first digit is from -4 to 5, otherwise
/// `d.ddde+XX`, with no trailing zeros after a point. Zero is `0` or `-0`, an
/// infinity `inf` or `-inf`, and a NaN `nan` or `-nan`.
///
/// The arithmetic is exact integer arithmetic, so the text does not depend on
/// the C library or the processor's floating-point settings: std::to_chars for
/// a float is missing from older macOS and iOS releases, and printf's rounding
/// differs between C libraries.
///
/// @param out room for float_text_length characters; no terminating zero is written
/// @param value the number
/// @return one past the last character written
constexpr char* float_text(char* out, float value) noexcept {
    using namespace float_text_detail;
    const auto bits = std::bit_cast<uint32_t>(value);
    const uint32_t exponent_bits = (bits >> 23) & 0xffU;
    const uint32_t fraction = bits & 0x7fffffU;
    if ((bits >> 31) != 0)
        *out++ = '-';
    if (exponent_bits == 0xffU) {
        const char* word = fraction == 0 ? "inf" : "nan";
        for (int index = 0; index < 3; ++index)
            *out++ = word[index];
        return out;
    }
    if (exponent_bits == 0 && fraction == 0) {
        *out++ = '0';
        return out;
    }

    // value = significand * 2^power. The neighbours are a whole step away,
    // except below a power of two (not the smallest normal), where the step
    // down is half as long. A spelling reads back as `value` when it lies
    // within half a step either way; exactly half a step reads back as the
    // neighbour with the even significand, so it counts when ours is even.
    const uint32_t significand = exponent_bits == 0 ? fraction : (fraction | 0x800000U);
    const int power = exponent_bits == 0 ? -149 : static_cast<int>(exponent_bits) - 150;
    const bool shorter_below = fraction == 0 && exponent_bits > 1;
    const bool bounds_count = (significand & 1U) == 0;

    // value = remainder / scale, half a step up is above / scale and half a
    // step down below / scale, all four times their true size so that the
    // halves are whole.
    Wide remainder;
    Wide scale;
    Wide above;
    Wide below;
    if (power >= 0) {
        remainder = shifted(significand, static_cast<unsigned>(power) + 2);
        scale = shifted(4, 0);
        above = shifted(2, static_cast<unsigned>(power));
        below = shifted(shorter_below ? 1 : 2, static_cast<unsigned>(power));
    } else {
        remainder = shifted(significand, 2);
        scale = shifted(4, static_cast<unsigned>(-power));
        above = shifted(2, 0);
        below = shifted(shorter_below ? 1 : 2, 0);
    }

    // The power of ten just above value: 10^(decimal - 1) <= value < 10^decimal,
    // estimated from the binary exponent and then corrected either way.
    int bit_length = 0;
    for (uint32_t rest = significand; rest != 0; rest >>= 1)
        ++bit_length;
    const int binary = power + bit_length - 1;
    int decimal = (binary * 78913 >> 18) + 1;
    if (decimal >= 0) {
        for (int step = 0; step < decimal; ++step)
            multiply(scale, 10);
    } else {
        for (int step = 0; step < -decimal; ++step) {
            multiply(remainder, 10);
            multiply(above, 10);
            multiply(below, 10);
        }
    }
    while (compare(remainder, scale) >= 0) {
        multiply(scale, 10);
        ++decimal;
    }
    while (true) {
        Wide tenfold = remainder;
        multiply(tenfold, 10);
        if (compare(tenfold, scale) >= 0)
            break;
        remainder = tenfold;
        multiply(above, 10);
        multiply(below, 10);
        --decimal;
    }

    // Digits from the first, until one, or that digit plus one, is a spelling
    // that reads back. Each digit's remainder is what is left below it.
    std::array<char, 10> digits{};
    int count = 0;
    while (true) {
        multiply(remainder, 10);
        multiply(above, 10);
        multiply(below, 10);
        int digit = 0;
        while (compare(remainder, scale) >= 0) {
            subtract(remainder, scale);
            ++digit;
        }
        const int low_side = compare(remainder, below);
        const bool down_reads = bounds_count ? low_side <= 0 : low_side < 0;
        Wide reach = remainder;
        add(reach, above);
        const int high_side = compare(reach, scale);
        const bool up_reads = bounds_count ? high_side >= 0 : high_side > 0;
        if (down_reads || up_reads || count + 1 == static_cast<int>(digits.size())) {
            bool up = up_reads;
            if (down_reads && up_reads) {
                Wide twice = remainder;
                add(twice, remainder);
                const int half = compare(twice, scale);
                up = half > 0 || (half == 0 && (digit & 1) != 0);
            }
            if (up)
                ++digit;
            digits[static_cast<std::size_t>(count++)] = static_cast<char>(digit);
            break;
        }
        digits[static_cast<std::size_t>(count++)] = static_cast<char>(digit);
    }
    // A last digit rounded up to ten carries. Only nines carry, and a run of
    // them to the first digit makes the next power of ten.
    for (int index = count - 1; index > 0 && digits[static_cast<std::size_t>(index)] == 10;
         --index) {
        digits[static_cast<std::size_t>(index)] = 0;
        ++digits[static_cast<std::size_t>(index - 1)];
    }
    if (digits[0] == 10) {
        digits[0] = 1;
        ++decimal;
    }
    while (count > 1 && digits[static_cast<std::size_t>(count - 1)] == 0)
        --count;

    const int exponent = decimal - 1;
    if (exponent < -4 || exponent >= 6) {
        *out++ = static_cast<char>('0' + digits[0]);
        if (count > 1) {
            *out++ = '.';
            for (int index = 1; index < count; ++index)
                *out++ = static_cast<char>('0' + digits[static_cast<std::size_t>(index)]);
        }
        return write_exponent(out, exponent);
    }
    if (exponent < 0) {
        *out++ = '0';
        *out++ = '.';
        for (int zero = -1; zero > exponent; --zero)
            *out++ = '0';
        for (int index = 0; index < count; ++index)
            *out++ = static_cast<char>('0' + digits[static_cast<std::size_t>(index)]);
        return out;
    }
    for (int index = 0; index <= exponent; ++index)
        *out++ =
            static_cast<char>('0' + (index < count ? digits[static_cast<std::size_t>(index)] : 0));
    if (count > exponent + 1) {
        *out++ = '.';
        for (int index = exponent + 1; index < count; ++index)
            *out++ = static_cast<char>('0' + digits[static_cast<std::size_t>(index)]);
    }
    return out;
}

} // namespace oa::base::text
