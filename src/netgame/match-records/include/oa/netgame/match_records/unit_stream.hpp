// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/netgame/transport/bitstream.hpp"

#include <span>

namespace oa::netgame::match_records {

/// Selects the full update that follows the movement list.
enum class FullUpdate { optional, required };

/// @param tick sender's simulation tick
/// @param period number of slots in the rotation
/// @return signed slot offset, or zero for a disabled rotation
[[nodiscard]] constexpr int32_t rotation_slot(uint32_t tick, int32_t period) noexcept {
    return period > 0 ? static_cast<int32_t>(tick) % period : 0;
}

/// Applies one sender's movement list, advances its units, then reads the rotating slot.
/// @param bytes complete state record
/// @param width definition id width
/// @param limit first invalid definition id
/// @param period full update rotation period
/// @param full optional updates carry a presence bit and reject out-of-range entries immediately
/// @param begin stores the sender tick and returns the inclusive unit window as a span
/// @param delta consumes one movement update, including any discarded update
/// @param advance steps one unit after the movement list
/// @param finish consumes the full update at the selected slot
/// @return the first stream error, or ok after processing the applicable fields
template <class Begin, class Delta, class Advance, class Finish>
[[nodiscard]] WireError apply_unit_stream(
    std::span<const uint8_t> bytes,
    unsigned width,
    uint32_t limit,
    int32_t period,
    FullUpdate full,
    Begin begin,
    Delta delta,
    Advance advance,
    Finish finish
) noexcept {
    if (width < 1 || width > 16)
        return WireError::bad_argument;
    if (bytes.size() < unit_state_header_bytes)
        return WireError::truncated;
    if (bytes[0] != static_cast<uint8_t>(RecordType::unit_state))
        return WireError::invalid_type;
    const auto length = load_u16(bytes.data() + 1);
    if (length < unit_state_header_bytes || length > bytes.size())
        return WireError::length_mismatch;
    BitReader reader{};
    bit_reader_init(&reader, bytes.data(), length);
    (void)bit_reader_read(&reader, 8);
    (void)bit_reader_read(&reader, 16);
    const auto tick = bit_reader_read(&reader, 32);
    const auto units = begin(tick);
    if (units.data() == nullptr)
        return WireError::ok;
    bool stopped = false;
    for (;;) {
        const auto index = static_cast<int16_t>(bit_reader_read(&reader, 16));
        if (bit_reader_overrun(&reader))
            return WireError::truncated;
        if (index == -1)
            break;
        if (index < 0 || static_cast<size_t>(index) >= units.size()) {
            stopped = true;
            break;
        }
        const auto type = static_cast<uint16_t>(bit_reader_read(&reader, width));
        if (bit_reader_overrun(&reader))
            return WireError::truncated;
        if (type >= limit) {
            stopped = true;
            break;
        }
        const auto result = delta(units[index], type, reader);
        if (result != WireError::ok)
            return result;
    }
    if (stopped && full == FullUpdate::optional)
        return WireError::bad_argument;
    for (auto& unit : units)
        advance(unit);
    if (stopped)
        return WireError::ok;
    if (full == FullUpdate::optional && !bit_reader_read_bit(&reader))
        return bit_reader_overrun(&reader) ? WireError::truncated : WireError::ok;
    const auto slot = rotation_slot(tick, period);
    if (slot < 0 || static_cast<size_t>(slot) >= units.size())
        return WireError::bad_argument;
    return finish(units[slot], reader);
}

} // namespace oa::netgame::match_records
