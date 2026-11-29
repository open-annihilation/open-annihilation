// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/present/gpu_world/card_rotation.hpp"

#include "oa/base/game_math.hpp"

#include <array>
#include <bit>

namespace oa::present::gpu_world {
namespace {

// Everything below uses 32-bit words and the operations every shading
// language has, in the order card_transform_compute.glsl does them: a shift
// of 32 or more is never asked of the language, and no product is wider than
// 32 bits.

/// Two words, low first.
struct Wide {
    uint32_t low{};
    uint32_t high{};
};

/// The full product of two words, from four 16-bit partial products.
Wide multiply_words(uint32_t first, uint32_t second) noexcept {
    constexpr uint32_t half_bits = 16;
    constexpr uint32_t half_mask = 0xffffU;
    const uint32_t low_low = (first & half_mask) * (second & half_mask);
    const uint32_t low_high = (first & half_mask) * (second >> half_bits);
    const uint32_t high_low = (first >> half_bits) * (second & half_mask);
    const uint32_t high_high = (first >> half_bits) * (second >> half_bits);
    const uint32_t middle =
        (low_low >> half_bits) + (low_high & half_mask) + (high_low & half_mask);
    return {
        (middle << half_bits) | (low_low & half_mask),
        high_high + (low_high >> half_bits) + (high_low >> half_bits) + (middle >> half_bits)
    };
}

/// Leading zero bits of a non-zero word.
uint32_t leading_zeros(uint32_t value) noexcept {
    return static_cast<uint32_t>(std::countl_zero(value));
}

/// Shifts two words right by 0 to 63 bits.
Wide shift_right(Wide value, uint32_t bits) noexcept {
    if (bits == 0)
        return value;
    if (bits >= 32)
        return {value.high >> (bits - 32), 0};
    return {(value.low >> bits) | (value.high << (32 - bits)), value.high >> bits};
}

/// Shifts two words left by 0 to 63 bits.
Wide shift_left(Wide value, uint32_t bits) noexcept {
    if (bits == 0)
        return value;
    if (bits >= 32)
        return {0, value.low << (bits - 32)};
    return {value.low << bits, (value.high << bits) | (value.low >> (32 - bits))};
}

/// Whether any of the low 0 to 63 bits of two words is set.
bool low_bits_set(Wide value, uint32_t bits) noexcept {
    if (bits == 0)
        return false;
    if (bits >= 32)
        return value.low != 0 || (bits > 32 && (value.high << (64 - bits)) != 0);
    return (value.low << (32 - bits)) != 0;
}

Wide add(Wide first, Wide second) noexcept {
    const uint32_t low = first.low + second.low;
    return {low, first.high + second.high + (low < first.low ? 1U : 0U)};
}

Wide subtract(Wide first, Wide second) noexcept {
    const uint32_t low = first.low - second.low;
    return {low, first.high - second.high - (first.low < second.low ? 1U : 0U)};
}

bool less(Wide first, Wide second) noexcept {
    return first.high < second.high || (first.high == second.high && first.low < second.low);
}

/// The highest set bit of non-zero words, 0 to 63.
uint32_t leading_bit(Wide value) noexcept {
    return value.high != 0 ? 63 - leading_zeros(value.high) : 31 - leading_zeros(value.low);
}

/// A double: its significand with the leading bit at bit 52, worth
/// significand * 2^(exponent - 52), or zero.
struct Double {
    Wide significand{};
    int32_t exponent{};
    bool negative{};
    bool zero{true};
};

constexpr uint32_t significand_high_bits = 21; ///< bits 32 to 52
constexpr uint32_t carried_high = 1U << significand_high_bits;
constexpr uint32_t leading_high = 1U << (significand_high_bits - 1);

/// The coefficient of one table entry: sine or cosine.
struct Coefficient {
    Wide significand{};
    int32_t exponent{};
    bool negative{};
};

Coefficient coefficient(std::span<const uint32_t> table, int16_t angle, bool cosine) noexcept {
    const bool negative = angle < 0;
    const auto word = static_cast<uint32_t>(negative ? -int32_t{angle} : int32_t{angle});
    const auto entry = table.subspan(std::size_t{word} * card_angle_words, card_angle_words);
    const uint32_t exponents = entry[4];
    if (cosine)
        return {
            {entry[2], entry[3]},
            static_cast<int32_t>((exponents >> 8) & 0xffU) - card_angle_exponent_bias,
            ((exponents >> 16) & 1U) != 0
        };
    return {
        {entry[0], entry[1]},
        static_cast<int32_t>(exponents & 0xffU) - card_angle_exponent_bias,
        negative
    };
}

/// base::game_math::multiply_to_double for a coefficient of magnitude at
/// most 1 and at least 2^-64: the 96-bit product of the significands
/// rounded to 53 bits, nearest with ties to even.
Double product(Coefficient factor, int32_t value) noexcept {
    Double result;
    result.negative = factor.negative != (value < 0);
    if ((factor.significand.low | factor.significand.high) == 0 || value == 0)
        return result;
    result.zero = false;
    const auto bits = std::bit_cast<uint32_t>(value);
    const uint32_t magnitude = value < 0 ? 0U - bits : bits;
    const uint32_t zeros = leading_zeros(magnitude);
    const uint32_t normal = magnitude << zeros;
    // The product's three words, low first: in [2^94, 2^96).
    const Wide low = multiply_words(factor.significand.low, normal);
    const Wide high = multiply_words(factor.significand.high, normal);
    const uint32_t word_0 = low.low;
    const uint32_t word_1 = low.high + high.low;
    const uint32_t word_2 = high.high + (word_1 < low.high ? 1U : 0U);
    const uint32_t top = word_2 >> 31;
    result.exponent =
        factor.exponent + 31 - static_cast<int32_t>(zeros) + static_cast<int32_t>(top);
    // The leading bit to bit 63 of the two words kept, with the word below
    // them shifted up with it.
    Wide kept_bits{word_1, word_2};
    uint32_t below = word_0;
    if (top == 0) {
        kept_bits = {(word_1 << 1) | (word_0 >> 31), (word_2 << 1) | (word_1 >> 31)};
        below = word_0 << 1;
    }
    constexpr uint32_t dropped_bits = 11;
    Wide kept = shift_right(kept_bits, dropped_bits);
    const bool round_bit = ((kept_bits.low >> (dropped_bits - 1)) & 1U) != 0;
    const bool sticky = (kept_bits.low & ((1U << (dropped_bits - 1)) - 1)) != 0 || below != 0;
    if (round_bit && (sticky || (kept.low & 1U) != 0))
        kept = add(kept, {1, 0});
    if (kept.high == carried_high) {
        kept = {0, leading_high};
        ++result.exponent;
    }
    result.significand = kept;
    return result;
}

/// The guard bits a sum keeps below the significand.
constexpr uint32_t guard_bits = 10;

/// Adds two doubles, rounding the exact sum to nearest with ties to even.
Double sum(Double first, Double second) noexcept {
    if (second.zero)
        return first;
    if (first.zero)
        return second;
    // The larger magnitude first.
    if (second.exponent > first.exponent ||
        (second.exponent == first.exponent && less(first.significand, second.significand))) {
        const Double swapped = first;
        first = second;
        second = swapped;
    }
    const Wide larger = shift_left(first.significand, guard_bits);
    Wide smaller = shift_left(second.significand, guard_bits);
    const auto apart = static_cast<uint32_t>(first.exponent - second.exponent);
    if (apart >= 64) {
        smaller = {1, 0};
    } else if (apart > 0) {
        const bool sticky = low_bits_set(smaller, apart);
        smaller = shift_right(smaller, apart);
        smaller.low |= sticky ? 1U : 0U;
    }
    Double result;
    result.negative = first.negative;
    Wide exact =
        first.negative == second.negative ? add(larger, smaller) : subtract(larger, smaller);
    if ((exact.low | exact.high) == 0)
        return {};
    result.zero = false;
    const uint32_t leading = leading_bit(exact);
    // The exact sum is worth exact * 2^(first.exponent - 52 - guard_bits).
    result.exponent =
        first.exponent + static_cast<int32_t>(leading) - 52 - static_cast<int32_t>(guard_bits);
    if (leading <= 52) {
        result.significand = shift_left(exact, 52 - leading);
        return result;
    }
    const uint32_t dropped = leading - 52;
    Wide kept = shift_right(exact, dropped);
    const bool round_bit = ((shift_right(exact, dropped - 1).low) & 1U) != 0;
    const bool sticky = low_bits_set(exact, dropped - 1);
    if (round_bit && (sticky || (kept.low & 1U) != 0))
        kept = add(kept, {1, 0});
    if (kept.high == carried_high) {
        kept = {0, leading_high};
        ++result.exponent;
    }
    result.significand = kept;
    return result;
}

/// Rounds a double to the nearest integer, ties to even, and keeps its low
/// 32 bits, as llrint followed by the model runtime's low32 does.
int32_t nearest_integer(Double value) noexcept {
    if (value.zero || value.exponent < -1)
        return 0;
    uint32_t magnitude = 0;
    if (value.exponent >= 52) {
        const auto up = static_cast<uint32_t>(value.exponent - 52);
        magnitude = up >= 32 ? 0U : shift_left(value.significand, up).low;
    } else {
        const auto fraction = static_cast<uint32_t>(52 - value.exponent);
        const Wide whole = shift_right(value.significand, fraction);
        const Wide below = subtract(value.significand, shift_left(whole, fraction));
        const Wide half = shift_left({1, 0}, fraction - 1);
        magnitude = whole.low;
        if (less(half, below) ||
            (below.low == half.low && below.high == half.high && (whole.low & 1U) != 0))
            ++magnitude;
    }
    return std::bit_cast<int32_t>(value.negative ? 0U - magnitude : magnitude);
}

Double negated(Double value) noexcept {
    value.negative = !value.negative;
    return value;
}

uint32_t wrapped(int64_t value) noexcept {
    return static_cast<uint32_t>(static_cast<uint64_t>(value));
}

/// Writes an instance's records from its current pose, or from the pose its
/// transforms were last built from.
void write_records(
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    bool built,
    uint32_t first,
    std::vector<uint32_t>& records
) {
    const auto pieces = instance.pieces();
    const auto& model = instance.model_handle();
    for (uint32_t index = 0; index < pieces.size(); ++index) {
        const auto& piece = pieces[index];
        auto top = index;
        while (pieces[top].parent != sim::model_runtime::kNoPiece)
            top = pieces[top].parent;
        auto turn = built ? piece.built_rotation : piece.rotation;
        const auto& translation = built ? piece.built_translation : piece.translation;
        if (piece.parent == sim::model_runtime::kNoPiece) {
            turn.xy = static_cast<int16_t>(turn.xy + root_rotation.xy);
            turn.xz = static_cast<int16_t>(turn.xz + root_rotation.xz);
            turn.yz = static_cast<int16_t>(turn.yz + root_rotation.yz);
        }
        const auto& offset = model->objects[piece.object_index].offset_from_parent;
        const auto low_half = [](int16_t word) {
            return static_cast<uint32_t>(static_cast<uint16_t>(word));
        };
        records.push_back(
            piece.parent == sim::model_runtime::kNoPiece ? card_no_piece : first + piece.parent
        );
        records.push_back(low_half(turn.xy) | (low_half(turn.yz) << 16));
        records.push_back(
            low_half(turn.xz) | (top == instance.root_piece() ? 0U : card_piece_unplaced)
        );
        records.push_back(wrapped(int64_t{translation.x} - offset.x));
        records.push_back(wrapped(int64_t{translation.y} + offset.y));
        records.push_back(wrapped(int64_t{translation.z} - offset.z));
        records.push_back(0);
        records.push_back(0);
    }
}

} // namespace

std::vector<uint32_t> card_angle_table() {
    std::vector<uint32_t> table;
    table.reserve(card_angle_entries * card_angle_words);
    for (std::size_t word = 0; word < card_angle_entries; ++word) {
        // Word 32768 is the magnitude of -32768, the one word past int16's
        // positive range.
        const int32_t angle = word == 32768 ? -32768 : static_cast<int32_t>(word);
        const auto values = base::game_math::angle_word_sine_cosine(static_cast<int16_t>(angle));
        const auto exponent = [](const base::game_math::Extended& value) {
            return value.significand == 0
                       ? 0U
                       : static_cast<uint32_t>(value.exponent + card_angle_exponent_bias) & 0xffU;
        };
        table.push_back(static_cast<uint32_t>(values.sine.significand));
        table.push_back(static_cast<uint32_t>(values.sine.significand >> 32));
        table.push_back(static_cast<uint32_t>(values.cosine.significand));
        table.push_back(static_cast<uint32_t>(values.cosine.significand >> 32));
        table.push_back(
            exponent(values.sine) | (exponent(values.cosine) << 8) |
            (values.cosine.negative ? 1U << 16 : 0U)
        );
    }
    return table;
}

CardPair card_rotate_pair(
    std::span<const uint32_t> table, int32_t first, int32_t second, int16_t angle
) noexcept {
    if (angle == 0 || (first == 0 && second == 0) ||
        table.size() < card_angle_entries * card_angle_words)
        return {first, second};
    // first * cos - second * sin, then first * sin + second * cos: each
    // coordinate's two products and their sum go through one call each, as
    // the card's compute pass has them.
    const std::array<int32_t, 2> coordinates{first, second};
    std::array<int32_t, 2> turned{};
    for (std::size_t coordinate = 0; coordinate < 2; ++coordinate) {
        std::array<Double, 2> products{};
        for (std::size_t term = 0; term < 2; ++term) {
            // cos, sin for the first coordinate; sin, cos for the second.
            const bool cosine = (term == 0) == (coordinate == 0);
            products[term] = product(coefficient(table, angle, cosine), coordinates[term]);
        }
        if (coordinate == 0)
            products[1] = negated(products[1]);
        turned[coordinate] = nearest_integer(sum(products[0], products[1]));
    }
    return {turned[0], turned[1]};
}

void card_piece_records(
    const sim::model_runtime::Instance& instance,
    sim::model_runtime::RotationWords root_rotation,
    uint32_t first,
    std::vector<uint32_t>& records
) {
    write_records(instance, root_rotation, false, first, records);
}

bool card_built_piece_records(
    const sim::model_runtime::Instance& instance, uint32_t first, std::vector<uint32_t>& records
) {
    if (!instance.transforms_built())
        return false;
    write_records(instance, instance.built_root(), true, first, records);
    return true;
}

void card_type_vertices(
    const sim::model_runtime::Instance& instance, std::vector<uint32_t>& vertices
) {
    const auto pieces = instance.pieces();
    const auto& model = instance.model_handle();
    for (uint32_t index = 0; index < pieces.size(); ++index)
        for (const auto& vertex : model->objects[pieces[index].object_index].vertices) {
            vertices.push_back(index);
            vertices.push_back(0U - std::bit_cast<uint32_t>(vertex.x));
            vertices.push_back(std::bit_cast<uint32_t>(vertex.y));
            vertices.push_back(0U - std::bit_cast<uint32_t>(vertex.z));
        }
}

formats::objects3d::FixedVector3 card_place_point(
    std::span<const uint32_t> table,
    std::span<const uint32_t> records,
    uint32_t piece,
    formats::objects3d::FixedVector3 point
) noexcept {
    const std::size_t count = records.size() / card_piece_words;
    if (piece >= count || (records[piece * card_piece_words + 2] & card_piece_unplaced) != 0)
        return point;
    // The three plane turns of a piece in the game's order, xy, yz then xz,
    // one level after another up to the root, through one turn. A chain is
    // at most as long as the records; a malformed parent ends it.
    constexpr std::array<int, 3> firsts{0, 1, 0};
    constexpr std::array<int, 3> seconds{1, 2, 2};
    for (std::size_t level = 0; piece < count && level < count; ++level) {
        const auto record =
            records.subspan(std::size_t{piece} * card_piece_words, card_piece_words);
        const std::array<int16_t, 3> turns{
            static_cast<int16_t>(record[1] & 0xffffU),
            static_cast<int16_t>(record[1] >> 16),
            static_cast<int16_t>(record[2] & 0xffffU)
        };
        std::array<int32_t, 3> coordinates{point.x, point.y, point.z};
        for (std::size_t turn = 0; turn < turns.size(); ++turn) {
            const CardPair turned = card_rotate_pair(
                table, coordinates[firsts[turn]], coordinates[seconds[turn]], turns[turn]
            );
            coordinates[firsts[turn]] = turned.first;
            coordinates[seconds[turn]] = turned.second;
        }
        point.x = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(coordinates[0]) + record[3]);
        point.y = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(coordinates[1]) + record[4]);
        point.z = std::bit_cast<int32_t>(std::bit_cast<uint32_t>(coordinates[2]) + record[5]);
        piece = record[0];
    }
    return point;
}

} // namespace oa::present::gpu_world
