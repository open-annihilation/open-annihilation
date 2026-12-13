// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// Record bodies both games send with the same fields and a different type
// byte, and the one field reader and field writer both games use. The type
// byte and the wire length are the caller's. No length table is read here.

#include "oa/netgame/transport/wire.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::netgame::match_records {

/// A feature event: an action byte and a map cell. `Type` is the type byte.
template <uint8_t Type>
struct FeatureEvent {
    static constexpr uint8_t type = Type;
    uint8_t action{};
    uint16_t x{};
    uint16_t y{};
};

/// A script start: the unit, the script index, how many arguments, and four argument words.
template <uint8_t Type>
struct CobStart {
    static constexpr uint8_t type = Type;
    uint16_t unit_index{};
    int16_t function_index{};
    uint8_t argument_count{};
    uint32_t args[4]{};
};

/// A builder and the unit it is building.
template <uint8_t Type>
struct BuilderLink {
    static constexpr uint8_t type = Type;
    uint16_t subject_unit_index{};
    uint16_t source_unit_index{};
};

/// A request for one value from a seat. The value is one byte.
template <uint8_t Type>
struct PlayerValueRequest {
    static constexpr uint8_t type = Type;
    uint8_t value{};
};

/// A seat's reply of one value. The value is one byte.
template <uint8_t Type>
struct PlayerValueReply {
    static constexpr uint8_t type = Type;
    uint8_t value{};
};

/// A seat rejected, with the reason byte.
template <uint8_t Type>
struct Reject {
    static constexpr uint8_t type = Type;
    uint32_t player_id{};
    uint8_t reason{};
};

/// A seat leaving, named by its id.
template <uint8_t Type>
struct DisconnectNotice {
    static constexpr uint8_t type = Type;
    uint32_t player_id{};
};

/// A request that a seat join a machine group.
template <uint8_t Type>
struct MachineGroupRequest {
    static constexpr uint8_t type = Type;
    uint8_t assign{};
    uint32_t player_id{};
    uint32_t same_machine_id{};
};

/// Visits a feature event's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, FeatureEvent<Type>& record) {
    visitor.u8(record.action);
    visitor.u16(record.x);
    visitor.u16(record.y);
}

/// Visits a script start's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, CobStart<Type>& record) {
    visitor.u16(record.unit_index);
    visitor.i16(record.function_index);
    visitor.u8(record.argument_count);
    for (auto& argument : record.args)
        visitor.u32(argument);
}

/// Visits a builder link's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, BuilderLink<Type>& record) {
    visitor.u16(record.subject_unit_index);
    visitor.u16(record.source_unit_index);
}

/// Visits a value request's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, PlayerValueRequest<Type>& record) {
    visitor.u8(record.value);
}

/// Visits a value reply's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, PlayerValueReply<Type>& record) {
    visitor.u8(record.value);
}

/// Visits a rejection's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, Reject<Type>& record) {
    visitor.u32(record.player_id);
    visitor.u8(record.reason);
}

/// Visits a departure's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, DisconnectNotice<Type>& record) {
    visitor.u32(record.player_id);
}

/// Visits a machine-group request's fields in wire order, after the type byte.
template <class V, uint8_t Type>
constexpr void visit_fields(V& visitor, MachineGroupRequest<Type>& record) {
    visitor.u8(record.assign);
    visitor.u32(record.player_id);
    visitor.u32(record.same_machine_id);
}

namespace detail {

/// Reads each field little-endian from `p`, starting after the type byte.
struct FieldReader {
    const uint8_t* p = nullptr;
    // decode_shaped leaves this at 1, the first byte after the type.
    std::size_t at = 1;

    /// Reads one byte into `value` and advances past it.
    void u8(uint8_t& value) noexcept { value = p[at++]; }

    /// Reads one signed byte into `value` and advances past it.
    void i8(int8_t& value) noexcept { value = static_cast<int8_t>(p[at++]); }

    /// Reads a little-endian u16 into `value` and advances past it.
    void u16(uint16_t& value) noexcept {
        value = load_u16(p + at);
        at += 2;
    }

    /// Reads a little-endian signed 16-bit field into `value` and advances past it.
    void i16(int16_t& value) noexcept {
        value = static_cast<int16_t>(load_u16(p + at));
        at += 2;
    }

    /// Reads a little-endian u32 into `value` and advances past it.
    void u32(uint32_t& value) noexcept {
        value = load_u32(p + at);
        at += 4;
    }

    /// Reads a little-endian signed 32-bit field into `value` and advances past it.
    void i32(int32_t& value) noexcept {
        value = static_cast<int32_t>(load_u32(p + at));
        at += 4;
    }

    /// Reads a little-endian float into `value` and advances past it.
    void f32(float& value) noexcept {
        value = std::bit_cast<float>(load_u32(p + at));
        at += 4;
    }

    /// Reads a byte array into `value` and advances past it.
    template <std::size_t N>
    void bytes(uint8_t (&value)[N]) noexcept {
        std::memcpy(value, p + at, N);
        at += N;
    }

    /// Reads a character array into `value` and advances past it.
    template <std::size_t N>
    void chars(char (&value)[N]) noexcept {
        std::memcpy(value, p + at, N);
        at += N;
    }
};

/// Writes each field little-endian to `p`, starting after the type byte, and stops at `limit`.
struct FieldWriter {
    uint8_t* p = nullptr;
    // encode_shaped sets this to 1, the first byte after the type.
    std::size_t at{};
    // encode_shaped sets this to the record length.
    std::size_t limit{};
    bool overflow = false;

    /// Reserves `count` bytes, or marks the write past the limit.
    void need(std::size_t count) noexcept {
        if (overflow || at + count > limit)
            overflow = true;
    }

    /// Writes one byte.
    void u8(const uint8_t& value) noexcept {
        need(1);
        if (!overflow)
            p[at++] = value;
    }

    /// Writes one signed byte.
    void i8(const int8_t& value) noexcept { u8(static_cast<uint8_t>(value)); }

    /// Writes a little-endian u16.
    void u16(const uint16_t& value) noexcept {
        need(2);
        if (overflow)
            return;
        store_u16(p + at, value);
        at += 2;
    }

    /// Writes a little-endian signed 16-bit field.
    void i16(const int16_t& value) noexcept { u16(static_cast<uint16_t>(value)); }

    /// Writes a little-endian u32.
    void u32(const uint32_t& value) noexcept {
        need(4);
        if (overflow)
            return;
        store_u32(p + at, value);
        at += 4;
    }

    /// Writes a little-endian signed 32-bit field.
    void i32(const int32_t& value) noexcept { u32(static_cast<uint32_t>(value)); }

    /// Writes a little-endian float.
    void f32(const float& value) noexcept {
        need(4);
        if (overflow)
            return;
        store_u32(p + at, std::bit_cast<uint32_t>(value));
        at += 4;
    }

    /// Writes a byte array.
    template <std::size_t N>
    void bytes(const uint8_t (&value)[N]) noexcept {
        need(N);
        if (overflow)
            return;
        std::memcpy(p + at, value, N);
        at += N;
    }

    /// Writes a character array.
    template <std::size_t N>
    void chars(const char (&value)[N]) noexcept {
        need(N);
        if (overflow)
            return;
        std::memcpy(p + at, value, N);
        at += N;
    }
};

} // namespace detail

/// Encodes `record` as `length` bytes starting with `type`.
///
/// `visit` writes the fields after the type byte, in wire order. The write
/// matches only when those fields fill exactly `length` bytes, type included.
/// The length is the caller's: no table is consulted.
///
/// @tparam Record Field record. It is copied, then visited.
/// @tparam Visit Callable, `void(FieldWriter&, Record&)`.
/// @param record Fields to encode.
/// @param type Type byte written at the start.
/// @param length Wire length, including the type byte. Zero is refused.
/// @param[out] out Destination. Null is refused.
/// @param capacity Bytes available at `out`.
/// @param[out] written Bytes written, when not null. Set only on success.
/// @param visit Writes the fields of the copied record.
/// @return ok; bad_argument when `out` is null; zero_length_record when `length` is 0;
///         buffer_too_small when `capacity` is below `length`; length_mismatch when the
///         fields do not fill exactly `length` bytes.
template <class Record, class Visit>
[[nodiscard]] WireError encode_shaped(
    const Record& record,
    uint8_t type,
    uint16_t length,
    uint8_t* out,
    std::size_t capacity,
    std::size_t* written,
    Visit visit
) {
    if (out == nullptr)
        return WireError::bad_argument;
    if (length == 0)
        return WireError::zero_length_record;
    if (capacity < length)
        return WireError::buffer_too_small;
    Record copy = record;
    out[0] = type;
    detail::FieldWriter writer{out, 1, length, false};
    visit(writer, copy);
    if (writer.overflow || writer.at != length)
        return WireError::length_mismatch;
    if (written != nullptr)
        *written = length;
    return WireError::ok;
}

/// Decodes a record of `length` bytes whose first byte is `type`.
///
/// `visit` reads the fields after the type byte, in wire order. The length
/// is the caller's: no table is consulted. `out` is written only on success.
///
/// @tparam Record Field record.
/// @tparam Visit Callable, `void(FieldReader&, Record&)`.
/// @param bytes Record start, type byte first. Null is refused.
/// @param size Bytes available at `bytes`.
/// @param type Type byte required at `bytes[0]`.
/// @param length Wire length, including the type byte. Zero is refused.
/// @param[out] out Decoded record. Null is refused. Written only on success.
/// @param visit Reads the fields into a temporary record.
/// @return ok; bad_argument for a null pointer; zero_length_record when `length` is 0;
///         truncated when `size` is below `length`; length_mismatch when `size` is above
///         `length`; invalid_type when the first byte is not `type`.
template <class Record, class Visit>
[[nodiscard]] WireError decode_shaped(
    const uint8_t* bytes, std::size_t size, uint8_t type, uint16_t length, Record* out, Visit visit
) noexcept {
    if (bytes == nullptr || out == nullptr)
        return WireError::bad_argument;
    if (length == 0)
        return WireError::zero_length_record;
    if (size < length)
        return WireError::truncated;
    if (size != length)
        return WireError::length_mismatch;
    if (bytes[0] != type)
        return WireError::invalid_type;
    Record record{};
    detail::FieldReader reader{bytes};
    visit(reader, record);
    *out = record;
    return WireError::ok;
}

} // namespace oa::netgame::match_records
