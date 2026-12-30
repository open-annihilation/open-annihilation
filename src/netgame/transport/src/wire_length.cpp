// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/transport/wire.hpp"

namespace oa::netgame {

const char* wire_error_name(WireError error) noexcept {
    switch (error) {
    case WireError::ok:
        return "ok";
    case WireError::truncated:
        return "truncated";
    case WireError::invalid_type:
        return "invalid record type";
    case WireError::zero_length_record:
        return "zero-length record";
    case WireError::length_mismatch:
        return "length mismatch";
    case WireError::buffer_too_small:
        return "buffer too small";
    case WireError::overflow:
        return "bounded storage exhausted";
    case WireError::unsupported_delta_layout:
        return "unsupported unit delta layout";
    case WireError::bad_argument:
        return "bad argument";
    case WireError::unknown_peer:
        return "unknown peer";
    }
    return "unknown";
}

WireError record_wire_length(
    const uint8_t* bytes, std::size_t available, uint16_t* length, const RecordLayout* layout
) noexcept {
    if (bytes == nullptr || length == nullptr)
        return WireError::bad_argument;
    if (available == 0)
        return WireError::truncated;
    const auto type = bytes[0];
    if (!layout_has_type(layout, type))
        return WireError::invalid_type;
    if (layout_self_sized(layout, type)) {
        if (available < self_sized_prefix_bytes)
            return WireError::truncated;
        *length = load_u16(bytes + 1);
    } else {
        *length = layout_table_length(layout, type);
    }
    // A zero length would never advance past the record.
    return *length == 0 ? WireError::zero_length_record : WireError::ok;
}

WireError
wide_record_wire_length(const uint8_t* bytes, std::size_t available, uint16_t* length) noexcept {
    if (bytes == nullptr || length == nullptr)
        return WireError::bad_argument;
    if (available == 0)
        return WireError::truncated;
    const auto type = bytes[0];
    if (!is_wide_record_type(type))
        return WireError::invalid_type;
    *length = wide_record_length_table[static_cast<std::size_t>(type - first_wide_record_type)];
    return available < *length ? WireError::truncated : WireError::ok;
}

} // namespace oa::netgame
