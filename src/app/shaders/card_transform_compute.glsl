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

// The types' vertices, four words each (card_type_vertices): the vertex's
// piece within its instance and its x, y and z in its loaded orientation.
layout(set = 0, binding = 1, std430) readonly buffer TypeVertices {
    uint type_vertices[];
};

// The pieces' records, eight words each (card_piece_records).
layout(set = 0, binding = 2, std430) readonly buffer Pieces {
    uint pieces[];
};

// The instances to place: their count, the vertices placed in all, the
// records' count and 1 where the output is the turned view's floats, then
// four words an instance: its type's first vertex, its first record, its
// first vertex among those placed (each instance's after the one before's)
// and the output word its first vertex's x goes to.
layout(set = 0, binding = 3, std430) readonly buffer Placements {
    uint placement_count;
    uint vertex_count;
    uint piece_count;
    uint output_floats;
    uint placements[];
};

// The placed vertices, three words each from an instance's output word: x,
// y and z in signed 16.16, or the turned view's x, height and z as floats,
// each the 16.16 value over 65536 and z negated.
layout(set = 1, binding = 0, std430) buffer Output {
    uint output_words[];
};

const uint angle_words = 5u;
const uint placement_words = 4u;
const uint type_vertex_words = 4u;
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

// The binary32 result of converting a signed 16.16 word to a float and
// dividing it by 65536, as the turned view's processor does: the mantissa
// rounded to nearest, ties to even, by hand, so that no device's own
// conversion decides it.
uint world_coordinate(uint value) {
    const uint sign_bit = 0x80000000u;
    const uint mantissa_bits = 23u;
    const uint mantissa_mask = (1u << mantissa_bits) - 1u;
    const uint exponent_bias = 127u;
    const uint fixed_fraction_bits = 16u;
    const uint sign = value & sign_bit;
    const uint magnitude = sign != 0u ? 0u - value : value;
    if (magnitude == 0u)
        return 0u;
    uint leading = uint(findMSB(magnitude));
    uint significand;
    if (leading <= mantissa_bits) {
        significand = magnitude << (mantissa_bits - leading);
    } else {
        const uint shift = leading - mantissa_bits;
        significand = magnitude >> shift;
        const uint remainder = magnitude & ((1u << shift) - 1u);
        const uint half_unit = 1u << (shift - 1u);
        if (remainder > half_unit || (remainder == half_unit && (significand & 1u) != 0u))
            ++significand;
        if (significand == (1u << (mantissa_bits + 1u))) {
            significand >>= 1u;
            ++leading;
        }
    }
    const uint exponent = leading + exponent_bias - fixed_fraction_bits;
    return sign | (exponent << mantissa_bits) | (significand & mantissa_mask);
}

void main() {
    const uint index = gl_GlobalInvocationID.x;
    if (index >= vertex_count || placement_count == 0u)
        return;
    // The last instance whose first vertex is at or before this one.
    uint low = 0u;
    uint high = placement_count - 1u;
    while (low < high) {
        const uint middle = (low + high + 1u) >> 1;
        if (placements[middle * placement_words + 2u] <= index)
            low = middle;
        else
            high = middle - 1u;
    }
    const uint placement = low * placement_words;
    const uint local = index - placements[placement + 2u];
    const uint vertex = (placements[placement] + local) * type_vertex_words;
    const ivec3 point = place_point(
        placements[placement + 1u] + type_vertices[vertex],
        ivec3(uvec3(type_vertices[vertex + 1u], type_vertices[vertex + 2u], type_vertices[vertex + 3u]))
    );
    const uint at = placements[placement + 3u] + local * 3u;
    if (output_floats != 0u) {
        output_words[at] = world_coordinate(uint(point.x));
        output_words[at + 1u] = world_coordinate(uint(point.y));
        output_words[at + 2u] = world_coordinate(uint(point.z)) ^ 0x80000000u;
    } else {
        output_words[at] = uint(point.x);
        output_words[at + 1u] = uint(point.y);
        output_words[at + 2u] = uint(point.z);
    }
}
