// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "oa/netgame/transport/recorder_messages.hpp"

namespace oa::netgame {

/// Writes a 0xfb recorder message.
///
/// @param kind the message kind
/// @param payload its payload; may be null when size is 0
/// @param size payload length, at most 255
/// @param[out] out storage for the record
/// @param capacity bytes available at out
/// @param[out] written the record length, 3 + size
/// @return ok; bad_argument for a null pointer or a payload above 255 bytes; buffer_too_small
[[nodiscard]] WireError encode_recorder_message(
    RecorderMessageKind kind,
    const uint8_t* payload,
    std::size_t size,
    uint8_t* out,
    std::size_t capacity,
    std::size_t* written
) noexcept;

/// Reads a 0xfb recorder message.
///
/// @param record the record, type byte first
/// @param size its length in bytes
/// @param[out] out the message, pointing into the record
/// @return ok; bad_argument for a null pointer or another type; truncated or length_mismatch when the
///         record and its length byte disagree
[[nodiscard]] WireError
decode_recorder_message(const uint8_t* record, std::size_t size, RecorderMessage* out) noexcept;

/// Writes the host options as the 6-byte payload of message kind 4.
///
/// @param options the options
/// @param[out] out six bytes
void encode_recorder_host_options(const RecorderHostOptions& options, uint8_t* out) noexcept;

/// Reads the host options of a kind 4 message.
///
/// @param payload the payload
/// @param size its length
/// @param[out] out the options
/// @return ok; truncated below six bytes; bad_argument for a null pointer
[[nodiscard]] WireError decode_recorder_host_options(
    const uint8_t* payload, std::size_t size, RecorderHostOptions* out
) noexcept;

/// Writes a 0xfc camera record.
///
/// @param x camera x, or recorder_camera_off
/// @param y camera y, or recorder_camera_off
/// @param[out] out five bytes
void encode_recorder_camera(uint16_t x, uint16_t y, uint8_t* out) noexcept;

} // namespace oa::netgame
