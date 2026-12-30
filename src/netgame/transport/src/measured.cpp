// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/transport/presence.hpp"
#include "oa/netgame/transport/recorder_messages.hpp"

namespace oa::netgame {
namespace {

// A 0xf7 key exchange message holds at least its type, length and kind.
constexpr uint16_t key_exchange_min_bytes = 4;

// A 0xfd recorded state is its unit-state length less the four tick bytes.
constexpr uint16_t recorded_state_tick_bytes = 4;

} // namespace

WireError
presence_record_length(const uint8_t* bytes, std::size_t available, uint16_t* length) noexcept {
    if (bytes == nullptr || length == nullptr)
        return WireError::bad_argument;
    if (available < 3)
        return WireError::truncated;
    if (bytes[0] != presence_record_type)
        return WireError::invalid_type;
    const auto word = load_u16(bytes + 1);
    if (word < presence_record_header_bytes || word > presence_record_max_bytes)
        return WireError::length_mismatch;
    *length = word;
    return WireError::ok;
}

WireError
recorder_record_length(const uint8_t* bytes, std::size_t available, uint16_t* length) noexcept {
    if (bytes == nullptr || length == nullptr)
        return WireError::bad_argument;
    *length = 0;
    if (available == 0)
        return WireError::truncated;
    switch (static_cast<RecorderRecordType>(bytes[0])) {
    case RecorderRecordType::spare:
    case RecorderRecordType::replayer:
    case RecorderRecordType::recorded_empty:
        *length = 1;
        return WireError::ok;
    case RecorderRecordType::key_exchange: {
        if (available < 3)
            return WireError::truncated;
        const auto word = load_u16(bytes + 1);
        if (word < key_exchange_min_bytes)
            return WireError::zero_length_record;
        *length = word;
        return WireError::ok;
    }
    case RecorderRecordType::ally_chat:
        *length = recorder_ally_chat_bytes;
        return WireError::ok;
    case RecorderRecordType::message:
        if (available < 2)
            return WireError::truncated;
        *length = static_cast<uint16_t>(recorder_message_header_bytes + bytes[1]);
        return WireError::ok;
    case RecorderRecordType::camera:
    case RecorderRecordType::recorded_tick:
        *length = recorder_camera_bytes;
        return WireError::ok;
    case RecorderRecordType::recorded_state: {
        if (available < 3)
            return WireError::truncated;
        const auto word = load_u16(bytes + 1);
        if (word <= recorded_state_tick_bytes)
            return WireError::zero_length_record;
        *length = static_cast<uint16_t>(word - recorded_state_tick_bytes);
        return WireError::ok;
    }
    }
    return WireError::invalid_type;
}

} // namespace oa::netgame
