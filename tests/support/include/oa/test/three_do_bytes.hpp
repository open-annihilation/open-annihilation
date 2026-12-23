// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The bytes of a 3DO model made in a test: little-endian words, names and
// the record of one object, written into a buffer the caller has sized.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace oa::test::three_do {

/// Bytes of an object's record.
inline constexpr std::size_t object_bytes = 52;
/// Bytes of one vertex.
inline constexpr std::size_t vertex_bytes = 12;
/// Bytes of a primitive's record.
inline constexpr std::size_t primitive_bytes = 32;

/// Writes a 32-bit word.
///
/// @param[in,out] data the file
/// @param at the word's offset
/// @param value the value
inline void put32(std::vector<std::byte>& data, std::size_t at, int32_t value) {
    const auto v = static_cast<uint32_t>(value);
    for (unsigned i = 0; i != 4; ++i)
        data[at + i] = std::byte((v >> (i * 8U)) & 0xffU);
}

/// Writes a 16-bit word.
///
/// @param[in,out] data the file
/// @param at the word's offset
/// @param value the value
inline void put16(std::vector<std::byte>& data, std::size_t at, uint16_t value) {
    data[at] = std::byte(value & 0xffU);
    data[at + 1] = std::byte(value >> 8U);
}

/// Writes a name and the zero that ends it.
///
/// @param[in,out] data the file
/// @param at the first character's offset
/// @param value the name
inline void put_string(std::vector<std::byte>& data, std::size_t at, std::string_view value) {
    for (std::size_t i = 0; i < value.size(); ++i)
        data[at + i] = std::byte(value[i]);
    data[at + value.size()] = std::byte{0};
}

/// Writes one object's record.
///
/// @param[in,out] d the file
/// @param at the record's offset
/// @param vertices count of vertices
/// @param primitives count of primitives
/// @param selection the selection primitive, or -1
/// @param x offset from the parent, 16.16
/// @param y its height
/// @param z its depth
/// @param name offset of the name
/// @param vertex_array offset of the vertices
/// @param primitive_array offset of the primitives
/// @param sibling offset of the next sibling's record, 0 for none
/// @param child offset of the first child's record, 0 for none
inline void header(
    std::vector<std::byte>& d,
    std::size_t at,
    int32_t vertices,
    int32_t primitives,
    int32_t selection,
    int32_t x,
    int32_t y,
    int32_t z,
    int32_t name,
    int32_t vertex_array,
    int32_t primitive_array,
    int32_t sibling,
    int32_t child
) {
    put32(d, at, 1);
    put32(d, at + 4, vertices);
    put32(d, at + 8, primitives);
    put32(d, at + 12, selection);
    put32(d, at + 16, x);
    put32(d, at + 20, y);
    put32(d, at + 24, z);
    put32(d, at + 28, name);
    put32(d, at + 32, 0);
    put32(d, at + 36, vertex_array);
    put32(d, at + 40, primitive_array);
    put32(d, at + 44, sibling);
    put32(d, at + 48, child);
}

} // namespace oa::test::three_do
