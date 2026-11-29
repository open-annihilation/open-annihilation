// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The card's piece transforms (card_transform_gpu.cpp): each vertex placed
// through its piece and each parent up to the root exactly as the model
// runtime's rebuild_transforms places it. It is
// src/present/gpu-world/src/card_rotation.cpp line for line, in 32-bit
// integers only: each plane turn's two products are rounded to doubles, their
// sum is rounded to a double and that to the nearest integer, ties to even,
// all in words. tools/make_live_shaders.py compiles it for every graphics
// interface the renderer draws with.
#version 450

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

// Every angle word's sine and cosine, five words each (card_angle_table).
layout(set = 0, binding = 0, std430) readonly buffer Angles {
    uint angles[];
};

// The pieces' records, eight words each (card_piece_records).
layout(set = 0, binding = 1, std430) readonly buffer Pieces {
    uint pieces[];
};

// The vertices to place: their count, the pieces' records' count, two words
// unused, then four words a vertex: its piece's record and its x, y and z in
// its loaded orientation.
layout(set = 0, binding = 2, std430) readonly buffer Vertices {
    uint vertex_count;
    uint piece_count;
    uint vertex_unused_0;
    uint vertex_unused_1;
    uint vertices[];
};

// The placed vertices, four words each: x, y and z in signed 16.16 and a
// zero.
layout(set = 1, binding = 0, std430) writeonly buffer Placed {
    uint placed[];
};

const uint angle_words = 5u;
const uint angle_entries = 32769u;
const uint angle_exponent_bias = 128u;
const uint piece_words = 8u;
const uint piece_unplaced = 0x10000u;
const uint significand_high_bits = 21u;
const uint carried_high = 1u << significand_high_bits;
const uint leading_high = 1u << (significand_high_bits - 1u);
const uint guard_bits = 10u;

// Two words, low first: x is the low word.
uvec2 multiply_words(uint first, uint second) {
    const uint half_bits = 16u;
    const uint half_mask = 0xffffu;
    const uint low_low = (first & half_mask) * (second & half_mask);
    const uint low_high = (first & half_mask) * (second >> half_bits);
    const uint high_low = (first >> half_bits) * (second & half_mask);
    const uint high_high = (first >> half_bits) * (second >> half_bits);
    const uint middle = (low_low >> half_bits) + (low_high & half_mask) + (high_low & half_mask);
    return uvec2(
        (middle << half_bits) | (low_low & half_mask),
        high_high + (low_high >> half_bits) + (high_low >> half_bits) + (middle >> half_bits)
    );
}

uint leading_zeros(uint value) {
    return 31u - uint(findMSB(value));
}

uvec2 shift_right(uvec2 value, uint bits) {
    if (bits == 0u)
        return value;
    if (bits >= 32u)
        return uvec2(value.y >> (bits - 32u), 0u);
    return uvec2((value.x >> bits) | (value.y << (32u - bits)), value.y >> bits);
}

uvec2 shift_left(uvec2 value, uint bits) {
    if (bits == 0u)
        return value;
    if (bits >= 32u)
        return uvec2(0u, value.x << (bits - 32u));
    return uvec2(value.x << bits, (value.y << bits) | (value.x >> (32u - bits)));
}

bool low_bits_set(uvec2 value, uint bits) {
    if (bits == 0u)
        return false;
    if (bits >= 32u)
        return value.x != 0u || (bits > 32u && (value.y << (64u - bits)) != 0u);
    return (value.x << (32u - bits)) != 0u;
}

uvec2 add_wide(uvec2 first, uvec2 second) {
    const uint low = first.x + second.x;
    return uvec2(low, first.y + second.y + (low < first.x ? 1u : 0u));
}

uvec2 subtract_wide(uvec2 first, uvec2 second) {
    const uint low = first.x - second.x;
    return uvec2(low, first.y - second.y - (first.x < second.x ? 1u : 0u));
}

bool less_wide(uvec2 first, uvec2 second) {
    return first.y < second.y || (first.y == second.y && first.x < second.x);
}

uint leading_bit(uvec2 value) {
    return value.y != 0u ? 63u - leading_zeros(value.y) : 31u - leading_zeros(value.x);
}

// A double: its significand with the leading bit at bit 52, worth
// significand * 2^(exponent - 52), or zero.
struct Double {
    uvec2 significand;
    int exponent;
    bool negative;
    bool zero;
};

struct Coefficient {
    uvec2 significand;
    int exponent;
    bool negative;
};

Double zero_double() {
    Double value;
    value.significand = uvec2(0u);
    value.exponent = 0;
    value.negative = false;
    value.zero = true;
    return value;
}

Coefficient coefficient(int angle, bool cosine) {
    const bool negative = angle < 0;
    const uint word = uint(negative ? -angle : angle);
    const uint entry = word * angle_words;
    const uint exponents = angles[entry + 4u];
    Coefficient value;
    if (cosine) {
        value.significand = uvec2(angles[entry + 2u], angles[entry + 3u]);
        value.exponent = int((exponents >> 8) & 0xffu) - int(angle_exponent_bias);
        value.negative = ((exponents >> 16) & 1u) != 0u;
    } else {
        value.significand = uvec2(angles[entry], angles[entry + 1u]);
        value.exponent = int(exponents & 0xffu) - int(angle_exponent_bias);
        value.negative = negative;
    }
    return value;
}

Double product(Coefficient factor, int value) {
    Double result = zero_double();
    result.negative = factor.negative != (value < 0);
    if ((factor.significand.x | factor.significand.y) == 0u || value == 0)
        return result;
    result.zero = false;
    const uint bits = uint(value);
    const uint magnitude = value < 0 ? 0u - bits : bits;
    const uint zeros = leading_zeros(magnitude);
    const uint normal = magnitude << zeros;
    const uvec2 low = multiply_words(factor.significand.x, normal);
    const uvec2 high = multiply_words(factor.significand.y, normal);
    const uint word_0 = low.x;
    const uint word_1 = low.y + high.x;
    const uint word_2 = high.y + (word_1 < low.y ? 1u : 0u);
    const uint top = word_2 >> 31;
    result.exponent = factor.exponent + 31 - int(zeros) + int(top);
    uvec2 kept_bits = uvec2(word_1, word_2);
    uint below = word_0;
    if (top == 0u) {
        kept_bits = uvec2((word_1 << 1) | (word_0 >> 31), (word_2 << 1) | (word_1 >> 31));
        below = word_0 << 1;
    }
    const uint dropped_bits = 11u;
    uvec2 kept = shift_right(kept_bits, dropped_bits);
    const bool round_bit = ((kept_bits.x >> (dropped_bits - 1u)) & 1u) != 0u;
    const bool sticky = (kept_bits.x & ((1u << (dropped_bits - 1u)) - 1u)) != 0u || below != 0u;
    if (round_bit && (sticky || (kept.x & 1u) != 0u))
        kept = add_wide(kept, uvec2(1u, 0u));
    if (kept.y == carried_high) {
        kept = uvec2(0u, leading_high);
        ++result.exponent;
    }
    result.significand = kept;
    return result;
}

Double sum(Double first, Double second) {
    if (second.zero)
        return first;
    if (first.zero)
        return second;
    if (second.exponent > first.exponent ||
        (second.exponent == first.exponent && less_wide(first.significand, second.significand))) {
        const Double swapped = first;
        first = second;
        second = swapped;
    }
    const uvec2 larger = shift_left(first.significand, guard_bits);
    uvec2 smaller = shift_left(second.significand, guard_bits);
    const uint apart = uint(first.exponent - second.exponent);
    if (apart >= 64u) {
        smaller = uvec2(1u, 0u);
    } else if (apart > 0u) {
        const bool sticky = low_bits_set(smaller, apart);
        smaller = shift_right(smaller, apart);
        smaller.x |= sticky ? 1u : 0u;
    }
    Double result = zero_double();
    result.negative = first.negative;
    const uvec2 exact = first.negative == second.negative ? add_wide(larger, smaller)
                                                          : subtract_wide(larger, smaller);
    if ((exact.x | exact.y) == 0u)
        return zero_double();
    result.zero = false;
    const uint leading = leading_bit(exact);
    result.exponent = first.exponent + int(leading) - 52 - int(guard_bits);
    if (leading <= 52u) {
        result.significand = shift_left(exact, 52u - leading);
        return result;
    }
    const uint dropped = leading - 52u;
    uvec2 kept = shift_right(exact, dropped);
    const bool round_bit = (shift_right(exact, dropped - 1u).x & 1u) != 0u;
    const bool sticky = low_bits_set(exact, dropped - 1u);
    if (round_bit && (sticky || (kept.x & 1u) != 0u))
        kept = add_wide(kept, uvec2(1u, 0u));
    if (kept.y == carried_high) {
        kept = uvec2(0u, leading_high);
        ++result.exponent;
    }
    result.significand = kept;
    return result;
}

int nearest_integer(Double value) {
    if (value.zero || value.exponent < -1)
        return 0;
    uint magnitude = 0u;
    if (value.exponent >= 52) {
        const uint up = uint(value.exponent - 52);
        magnitude = up >= 32u ? 0u : shift_left(value.significand, up).x;
    } else {
        const uint fraction = uint(52 - value.exponent);
        const uvec2 whole = shift_right(value.significand, fraction);
        const uvec2 below = subtract_wide(value.significand, shift_left(whole, fraction));
        const uvec2 half_unit = shift_left(uvec2(1u, 0u), fraction - 1u);
        magnitude = whole.x;
        if (less_wide(half_unit, below) || (below == half_unit && (whole.x & 1u) != 0u))
            ++magnitude;
    }
    return int(value.negative ? 0u - magnitude : magnitude);
}

Double negated(Double value) {
    value.negative = !value.negative;
    return value;
}

ivec2 rotate_pair(int first, int second, int angle) {
    if (angle == 0 || (first == 0 && second == 0))
        return ivec2(first, second);
    // first * cos - second * sin, then first * sin + second * cos: each
    // coordinate's two products and their sum go through one call each.
    const ivec2 coordinates = ivec2(first, second);
    ivec2 turned = ivec2(0);
    for (int coordinate = 0; coordinate < 2; ++coordinate) {
        Double products[2];
        for (int term = 0; term < 2; ++term) {
            // cos, sin for the first coordinate; sin, cos for the second.
            const bool cosine = (term == 0) == (coordinate == 0);
            products[term] = product(coefficient(angle, cosine), coordinates[term]);
        }
        if (coordinate == 0)
            products[1] = negated(products[1]);
        turned[coordinate] = nearest_integer(sum(products[0], products[1]));
    }
    return turned;
}

// The low 16 bits of a word as a signed angle word.
int angle_word(uint packed) {
    return int(packed << 16) >> 16;
}

ivec3 place_point(uint piece, ivec3 point) {
    const uint count = piece_count;
    if (piece >= count || (pieces[piece * piece_words + 2u] & piece_unplaced) != 0u)
        return point;
    // The three plane turns of a piece in the game's order, xy, yz then xz,
    // one level after another up to the root, through one turn.
    const ivec3 firsts = ivec3(0, 1, 0);
    const ivec3 seconds = ivec3(1, 2, 2);
    for (uint level = 0u; piece < count && level < count; ++level) {
        const uint record = piece * piece_words;
        const ivec3 turns = ivec3(
            angle_word(pieces[record + 1u]),
            angle_word(pieces[record + 1u] >> 16),
            angle_word(pieces[record + 2u])
        );
        for (int turn = 0; turn < 3; ++turn) {
            const ivec2 turned = rotate_pair(point[firsts[turn]], point[seconds[turn]], turns[turn]);
            point[firsts[turn]] = turned.x;
            point[seconds[turn]] = turned.y;
        }
        point = ivec3(uvec3(point) + uvec3(pieces[record + 3u], pieces[record + 4u], pieces[record + 5u]));
        piece = pieces[record];
    }
    return point;
}

void main() {
    const uint index = gl_GlobalInvocationID.x;
    if (index >= vertex_count)
        return;
    const uint at = index * 4u;
    const ivec3 point = place_point(
        vertices[at], ivec3(uvec3(vertices[at + 1u], vertices[at + 2u], vertices[at + 3u]))
    );
    placed[at] = uint(point.x);
    placed[at + 1u] = uint(point.y);
    placed[at + 2u] = uint(point.z);
    placed[at + 3u] = 0u;
}
