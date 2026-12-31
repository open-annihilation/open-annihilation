// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#include "oa/netgame/private_channel.hpp"
#include "oa/netgame/recorder_messages.hpp"

#include <bit>
#include <cstring>

namespace oa::netgame {

namespace {

constexpr std::size_t sub_id_offset = 2;
constexpr std::size_t length_word_offset = 3;
constexpr std::size_t op_offset = 5;

// Offsets of a commander state message's fields.
constexpr std::size_t state_tag_offset = 3;
constexpr std::size_t state_version_offset = 4;
constexpr std::size_t state_slot_offset = 5;
constexpr std::size_t state_unit_offset = 6;
constexpr std::size_t state_type_offset = 8;
constexpr std::size_t state_health_offset = 10;
constexpr std::size_t state_build_offset = 12;
constexpr std::size_t state_flags_offset = 16;
constexpr std::size_t state_occupancy_offset = 17;
constexpr std::size_t state_options_offset = 18;
constexpr std::size_t state_position_offset = 20;
constexpr std::size_t state_bank_offset = 32;
constexpr std::size_t state_heading_offset = 34;
constexpr std::size_t state_pitch_offset = 36;
constexpr std::size_t state_speed_offset = 38;
constexpr std::size_t state_tick_offset = 42;
constexpr uint8_t state_option_warped = 1;
constexpr uint8_t state_option_speed = 2;
constexpr uint8_t state_player_slots = 10;

// Offsets of a unit identity digest's fields.
constexpr std::size_t digest_tag_offset = 3;
constexpr std::size_t digest_version_offset = 4;
constexpr std::size_t digest_slot_offset = 5;
constexpr std::size_t digest_live_offset = 6;
constexpr std::size_t digest_value_offset = 8;
constexpr std::size_t digest_tick_offset = 12;

// Offsets of a remote health message's fields, and of a record's in it.
constexpr std::size_t health_length_offset = 3;
constexpr std::size_t health_version_offset = 4;
constexpr std::size_t health_count_offset = 5;
constexpr std::size_t health_tick_offset = 6;
constexpr std::size_t health_first_record_offset = 10;
constexpr std::size_t health_record_bytes = 11;
constexpr std::size_t health_type_offset = 2;
constexpr std::size_t health_change_offset = 4;
constexpr std::size_t health_health_offset = 6;
constexpr std::size_t health_build_offset = 8;
constexpr std::size_t health_flags_offset = 10;
constexpr uint8_t health_flag_finished = 1;
static_assert(
    health_first_record_offset + remote_health_records * health_record_bytes == private_record_bytes
);

} // namespace

WireError
decode_private_message(const uint8_t* record, std::size_t size, PrivateMessage* out) noexcept {
    if (out == nullptr || !is_private_chat(record, size))
        return WireError::bad_argument;
    if (size < private_record_bytes)
        return WireError::truncated;
    if (load_u16(record + length_word_offset) != private_length_word)
        return WireError::length_mismatch;
    out->sub_id = record[sub_id_offset];
    out->op = record[op_offset];
    std::memcpy(out->payload, record + private_header_bytes, private_payload_bytes);
    return WireError::ok;
}

WireError encode_private_message(
    const PrivateMessage& message, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept {
    if (out == nullptr || written == nullptr)
        return WireError::bad_argument;
    if (capacity < private_record_bytes)
        return WireError::buffer_too_small;
    out[0] = static_cast<uint8_t>(RecordType::chat);
    out[1] = 0;
    out[sub_id_offset] = message.sub_id;
    store_u16(out + length_word_offset, private_length_word);
    out[op_offset] = message.op;
    std::memcpy(out + private_header_bytes, message.payload, private_payload_bytes);
    *written = private_record_bytes;
    return WireError::ok;
}

bool is_commander_state(const uint8_t* record, std::size_t size) noexcept {
    return is_private_chat(record, size) && size > state_version_offset &&
           record[sub_id_offset] == private_sub_commander_state &&
           record[state_tag_offset] == commander_state_tag &&
           record[state_version_offset] == commander_state_version;
}

WireError
decode_commander_state(const uint8_t* record, std::size_t size, CommanderState* out) noexcept {
    if (out == nullptr || !is_commander_state(record, size))
        return WireError::bad_argument;
    if (size < private_record_bytes)
        return WireError::truncated;
    CommanderState state{};
    state.player_slot = record[state_slot_offset];
    state.unit_index = load_u16(record + state_unit_offset);
    state.type_index = load_u16(record + state_type_offset);
    state.health = static_cast<int16_t>(load_u16(record + state_health_offset));
    state.build_remaining = std::bit_cast<float>(load_u32(record + state_build_offset));
    state.state_flags = record[state_flags_offset];
    state.occupancy = record[state_occupancy_offset] & 3;
    state.warped = (record[state_options_offset] & state_option_warped) != 0;
    state.has_speed = (record[state_options_offset] & state_option_speed) != 0;
    for (std::size_t axis = 0; axis < 3; ++axis)
        state.position[axis] =
            static_cast<int32_t>(load_u32(record + state_position_offset + axis * 4));
    state.bank = static_cast<int16_t>(load_u16(record + state_bank_offset));
    state.heading = load_u16(record + state_heading_offset);
    state.pitch = static_cast<int16_t>(load_u16(record + state_pitch_offset));
    state.speed = load_u32(record + state_speed_offset);
    state.tick = static_cast<int32_t>(load_u32(record + state_tick_offset));
    // Written so that a build fraction that is not a number fails too.
    const bool fraction = state.build_remaining >= 0.0F && state.build_remaining <= 1.0F;
    if (state.player_slot >= state_player_slots || state.unit_index == 0 || state.type_index == 0 ||
        !fraction || state.tick < 0)
        return WireError::bad_argument;
    *out = state;
    return WireError::ok;
}

void encode_commander_state(const CommanderState& state, uint8_t* out) noexcept {
    std::memset(out, 0, private_record_bytes);
    out[0] = static_cast<uint8_t>(RecordType::chat);
    out[sub_id_offset] = private_sub_commander_state;
    out[state_tag_offset] = commander_state_tag;
    out[state_version_offset] = commander_state_version;
    out[state_slot_offset] = state.player_slot;
    store_u16(out + state_unit_offset, state.unit_index);
    store_u16(out + state_type_offset, state.type_index);
    store_u16(out + state_health_offset, static_cast<uint16_t>(state.health));
    store_u32(out + state_build_offset, std::bit_cast<uint32_t>(state.build_remaining));
    out[state_flags_offset] = state.state_flags;
    out[state_occupancy_offset] = state.occupancy & 3;
    out[state_options_offset] = static_cast<uint8_t>(
        (state.warped ? state_option_warped : 0) | (state.has_speed ? state_option_speed : 0)
    );
    for (std::size_t axis = 0; axis < 3; ++axis)
        store_u32(
            out + state_position_offset + axis * 4, static_cast<uint32_t>(state.position[axis])
        );
    store_u16(out + state_bank_offset, static_cast<uint16_t>(state.bank));
    store_u16(out + state_heading_offset, state.heading);
    store_u16(out + state_pitch_offset, static_cast<uint16_t>(state.pitch));
    if (state.has_speed)
        store_u32(out + state_speed_offset, state.speed);
    store_u32(out + state_tick_offset, static_cast<uint32_t>(state.tick));
}

bool is_identity_digest(const uint8_t* record, std::size_t size) noexcept {
    return is_private_chat(record, size) && size > digest_version_offset &&
           record[sub_id_offset] == private_sub_identity_digest &&
           record[digest_tag_offset] == identity_digest_tag &&
           record[digest_version_offset] == identity_digest_version;
}

WireError
decode_identity_digest(const uint8_t* record, std::size_t size, IdentityDigest* out) noexcept {
    if (out == nullptr || !is_identity_digest(record, size))
        return WireError::bad_argument;
    if (size < private_record_bytes)
        return WireError::truncated;
    if (record[digest_slot_offset] >= state_player_slots)
        return WireError::bad_argument;
    out->player_slot = record[digest_slot_offset];
    out->live = load_u16(record + digest_live_offset);
    out->digest = load_u32(record + digest_value_offset);
    out->tick = load_u32(record + digest_tick_offset);
    return WireError::ok;
}

void encode_identity_digest(const IdentityDigest& digest, uint8_t* out) noexcept {
    std::memset(out, 0, private_record_bytes);
    out[0] = static_cast<uint8_t>(RecordType::chat);
    out[sub_id_offset] = private_sub_identity_digest;
    out[digest_tag_offset] = identity_digest_tag;
    out[digest_version_offset] = identity_digest_version;
    out[digest_slot_offset] = digest.player_slot;
    store_u16(out + digest_live_offset, digest.live);
    store_u32(out + digest_value_offset, digest.digest);
    store_u32(out + digest_tick_offset, digest.tick);
}

bool is_remote_health(const uint8_t* record, std::size_t size) noexcept {
    return is_private_chat(record, size) && size > health_version_offset &&
           record[sub_id_offset] == private_sub_remote_health &&
           record[health_length_offset] == private_record_bytes &&
           record[health_version_offset] == remote_health_version;
}

WireError
decode_remote_health(const uint8_t* record, std::size_t size, RemoteHealthMessage* out) noexcept {
    if (out == nullptr || !is_remote_health(record, size))
        return WireError::bad_argument;
    if (size < private_record_bytes)
        return WireError::truncated;
    RemoteHealthMessage message{};
    message.count = record[health_count_offset];
    if (message.count == 0 || message.count > remote_health_records)
        return WireError::bad_argument;
    message.tick = load_u32(record + health_tick_offset);
    for (std::size_t i = 0; i < message.count; ++i) {
        const uint8_t* at = record + health_first_record_offset + i * health_record_bytes;
        auto& unit = message.records[i];
        unit.unit_index = load_u16(at);
        unit.type_index = load_u16(at + health_type_offset);
        unit.change = static_cast<int16_t>(load_u16(at + health_change_offset));
        unit.health = load_u16(at + health_health_offset);
        unit.build_remaining = load_u16(at + health_build_offset);
        unit.finished = (at[health_flags_offset] & health_flag_finished) != 0;
    }
    *out = message;
    return WireError::ok;
}

void encode_remote_health(const RemoteHealthMessage& message, uint8_t* out) noexcept {
    std::memset(out, 0, private_record_bytes);
    out[0] = static_cast<uint8_t>(RecordType::chat);
    out[sub_id_offset] = private_sub_remote_health;
    out[health_length_offset] = static_cast<uint8_t>(private_record_bytes);
    out[health_version_offset] = remote_health_version;
    out[health_count_offset] = message.count;
    store_u32(out + health_tick_offset, message.tick);
    for (std::size_t i = 0; i < message.count && i < remote_health_records; ++i) {
        uint8_t* at = out + health_first_record_offset + i * health_record_bytes;
        const auto& unit = message.records[i];
        store_u16(at, unit.unit_index);
        store_u16(at + health_type_offset, unit.type_index);
        store_u16(at + health_change_offset, static_cast<uint16_t>(unit.change));
        store_u16(at + health_health_offset, unit.health);
        store_u16(at + health_build_offset, unit.build_remaining);
        at[health_flags_offset] = unit.finished ? health_flag_finished : uint8_t{0};
    }
}

bool private_message_accepted(PrivateChannel channel, const PrivateMessage& message) noexcept {
    switch (channel) {
    case PrivateChannel::sub_id_dispatch:
        return message.sub_id == private_sub_integrity || message.sub_id == private_sub_vote;
    case PrivateChannel::integrity_only:
        return message.sub_id == private_sub_integrity &&
               ((message.op >= integrity_op_challenge && message.op <= integrity_op_last_report) ||
                message.op == integrity_op_module_reply || message.op == integrity_op_data_reply);
    case PrivateChannel::none:
        break;
    }
    return false;
}

WireError encode_recorder_message(
    RecorderMessageKind kind,
    const uint8_t* payload,
    std::size_t size,
    uint8_t* out,
    std::size_t capacity,
    std::size_t* written
) noexcept {
    if (out == nullptr || written == nullptr || (payload == nullptr && size != 0) ||
        size > recorder_message_max_payload)
        return WireError::bad_argument;
    if (capacity < recorder_message_header_bytes + size)
        return WireError::buffer_too_small;
    out[0] = static_cast<uint8_t>(RecorderRecordType::message);
    out[1] = static_cast<uint8_t>(size);
    out[2] = static_cast<uint8_t>(kind);
    if (size != 0)
        std::memcpy(out + recorder_message_header_bytes, payload, size);
    *written = recorder_message_header_bytes + size;
    return WireError::ok;
}

WireError
decode_recorder_message(const uint8_t* record, std::size_t size, RecorderMessage* out) noexcept {
    if (record == nullptr || out == nullptr || size == 0 ||
        record[0] != static_cast<uint8_t>(RecorderRecordType::message))
        return WireError::bad_argument;
    if (size < recorder_message_header_bytes)
        return WireError::truncated;
    if (size != recorder_message_header_bytes + record[1])
        return WireError::length_mismatch;
    out->kind = static_cast<RecorderMessageKind>(record[2]);
    out->payload = record + recorder_message_header_bytes;
    out->size = record[1];
    return WireError::ok;
}

void encode_recorder_host_options(const RecorderHostOptions& options, uint8_t* out) noexcept {
    out[0] = options.autopause;
    out[1] = options.f1_off;
    out[2] = options.commander_warp;
    out[3] = options.speed_lock;
    out[4] = options.speed_high;
    out[5] = options.speed_low;
}

WireError decode_recorder_host_options(
    const uint8_t* payload, std::size_t size, RecorderHostOptions* out
) noexcept {
    if (payload == nullptr || out == nullptr)
        return WireError::bad_argument;
    if (size < recorder_host_options_bytes)
        return WireError::truncated;
    out->autopause = payload[0];
    out->f1_off = payload[1];
    out->commander_warp = payload[2];
    out->speed_lock = payload[3];
    out->speed_high = payload[4];
    out->speed_low = payload[5];
    return WireError::ok;
}

void encode_recorder_camera(uint16_t x, uint16_t y, uint8_t* out) noexcept {
    out[0] = static_cast<uint8_t>(RecorderRecordType::camera);
    store_u16(out + 1, x);
    store_u16(out + 3, y);
}

} // namespace oa::netgame
