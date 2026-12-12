// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

#pragma once

// DirectPlay boundary: the transport interface the game's network layer
// calls, the DirectPlay system messages it handles, the CreatePlayer data
// block it validates, and the DirectPlay-over-IP datagram envelope seen on
// the wire around every game datagram. No sockets live here.

#include "oa/netgame/wire.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace oa::netgame {

// Transport results (HRESULT bit patterns the game tests for).
namespace transport_result {
inline constexpr uint32_t ok = 0;
inline constexpr uint32_t no_connection = 0x887700aa; // interface missing
inline constexpr uint32_t no_messages = 0x887700be;   // nothing to receive
inline constexpr uint32_t buffer_too_small = 0x8877001e;
inline constexpr uint32_t uninitialized = 0x88770140;
inline constexpr uint32_t enum_sessions_retry = 0x8877015e;
inline constexpr uint32_t out_of_memory = 0x8007000e;
inline constexpr uint32_t generic_failure = 0x80004005;
} // namespace transport_result

// Transport sender id of system messages.
inline constexpr uint32_t system_message_sender_id = 0;
// Send dwFlags: exactly 1 while guaranteed delivery is on, else 0.
inline constexpr uint32_t send_flag_guaranteed = 1;
inline constexpr uint32_t receive_flag_all = 1;

// Platform transport. size is capacity on entry and the received (or
// required, with buffer_too_small) length on return.
struct NetTransport {
    void* context{};
    uint32_t (*send)(
        void* context,
        uint32_t from_id,
        uint32_t to_id,
        uint32_t flags,
        const uint8_t* data,
        uint32_t size
    ){};
    uint32_t (*receive)(
        void* context, uint32_t* from_id, uint32_t* to_id, uint8_t* buffer, uint32_t* size
    ){};
};

// System message dwType values the packet pump handles (0x31 and 0x101
// arrive too and are ignored).
enum class SystemMessageType : uint32_t {
    player_created = 0x0003,
    player_destroyed = 0x0005,
    session_lost = 0x0031,
    host_changed = 0x0101,
    player_data_changed = 0x0102,
    player_name_changed = 0x0103,
    session_desc_changed = 0x0104,
};

inline constexpr std::size_t player_data_block_bytes = 0xb9; // copied by 0x0102
inline constexpr std::size_t player_name_copy_bytes = 0x1e;  // most name bytes 0x0103 copies

// CreatePlayer data block (21 bytes): join tag, then two u16 the receiver
// requires to be 0 and 0x50.
struct CreatePlayerData {
    char tag[17]{};          // at most 16 characters, zero-padded; byte 16 always 0
    uint16_t version_low{};  // ? the joining game's version; must be 0
    uint16_t version_high{}; // ? the joining game's version; must be 0x50
};

inline constexpr std::size_t create_player_data_bytes = 0x15;
// ? The version a joining game must present; any other value is refused with
// reject reason 8 (version too old).
inline constexpr uint16_t create_player_version_low = 0;
inline constexpr uint16_t create_player_version_high = 0x50;

/// Encodes a CreatePlayer data block of 21 bytes.
///
/// @param in Block to encode; at most 16 tag characters are copied and byte 16 stays 0.
/// @param[out] out Destination buffer.
/// @param capacity Bytes available at out.
/// @return ok; bad_argument when out is null; buffer_too_small below 21 bytes.
[[nodiscard]] WireError
encode_create_player_data(const CreatePlayerData& in, uint8_t* out, std::size_t capacity) noexcept;

/// Decodes a CreatePlayer data block of exactly 21 bytes.
///
/// @param bytes Block start.
/// @param size Block size.
/// @param[out] out Decoded block; the tag is copied as is and may be unterminated.
/// @return ok; bad_argument for a null pointer; truncated below 21 bytes; length_mismatch above.
[[nodiscard]] WireError
decode_create_player_data(const uint8_t* bytes, std::size_t size, CreatePlayerData* out) noexcept;

enum class JoinVerdict : uint8_t { accepted, version_mismatch, wrong_password };

/// Validates a joining player's CreatePlayer data block as the host does.
///
/// The "game closed" check (reject reason 3) depends on host state and is not here.
///
/// @param data Block start, or null.
/// @param size Block size in bytes.
/// @param password_required Whether the session requires a password.
/// @param expected_tag Session password, compared ignoring ASCII case; null fails when one is required.
/// @param version_word The first version word the block must carry. Callers that omit it require 0.
/// @param version_mark The second version word the block must carry. Callers that omit it require 0x50.
/// @return version_mismatch (reject reason 8) when the block is null, not 21 bytes, or either version
///         word differs; wrong_password (reason 4) when a required password does not match; else accepted.
[[nodiscard]] JoinVerdict check_create_player_data(
    const uint8_t* data,
    std::size_t size,
    bool password_required,
    const char* expected_tag,
    uint16_t version_word = create_player_version_low,
    uint16_t version_mark = create_player_version_high
) noexcept;

// DPSESSIONDESC2 as copied by the game (0x50 bytes; pointers are opaque).
struct SessionDesc {
    uint32_t size{0x50};
    uint32_t flags{};
    uint8_t instance_guid[16]{};
    uint8_t application_guid[16]{};
    uint32_t max_players{};
    uint32_t current_players{};
    uint32_t name_pointer{};
    uint32_t password_pointer{};
    uint32_t reserved[2]{};
    uint32_t user[4]{};
};

inline constexpr std::size_t session_desc_bytes = 0x50;
inline constexpr uint32_t session_flag_game = 0x4; // set on create and join
// Set once the local player's PlayerSetupInfo.options hold
// OA_SETUP_OPTION_STARTED.
inline constexpr uint32_t session_flag_join_disabled = 0x20;
inline constexpr uint32_t session_flag_password_required = 0x400;
/// Published with the game flag when the session would rather keep play
/// responsive than wait for a fuller update.
inline constexpr uint32_t session_flag_favour_latency = 0x8000;

// Total Annihilation's DirectPlay application GUID in wire byte order.
inline constexpr uint8_t application_guid[16] = {
    0x20,
    0x74,
    0x79,
    0x99,
    0xf5,
    0xf5,
    0xcf,
    0x11,
    0x98,
    0x27,
    0x00,
    0xa0,
    0x24,
    0x14,
    0x96,
    0xc8,
};

/// Reads an application GUID from the text a player types.
///
/// The text is eight, four, four, four and twelve hexadecimal digits,
/// separated by hyphens, in any case, with or without a pair of braces.
/// The first three groups are stored little-endian, which is how a session
/// description carries the GUID.
///
/// @param guid_text the GUID, with or without braces
/// @param[out] bytes sixteen bytes, written only when the text is a GUID
/// @return true when the text is a GUID
[[nodiscard]] inline bool
parse_application_guid(std::string_view guid_text, uint8_t bytes[16]) noexcept {
    if (bytes == nullptr)
        return false;
    if (guid_text.size() >= 2 && guid_text.front() == '{' && guid_text.back() == '}') {
        guid_text.remove_prefix(1);
        guid_text.remove_suffix(1);
    }
    if (guid_text.size() != 36 || guid_text[8] != '-' || guid_text[13] != '-' ||
        guid_text[18] != '-' || guid_text[23] != '-')
        return false;
    const auto hex_digit = [](char letter) -> int {
        if (letter >= '0' && letter <= '9')
            return letter - '0';
        if (letter >= 'a' && letter <= 'f')
            return letter - 'a' + 10;
        if (letter >= 'A' && letter <= 'F')
            return letter - 'A' + 10;
        return -1;
    };
    uint8_t printed[16]{};
    std::size_t at = 0;
    for (std::size_t index = 0; index < 16; ++index) {
        if (at == 8 || at == 13 || at == 18 || at == 23)
            ++at;
        const int high = hex_digit(guid_text[at]);
        const int low = hex_digit(guid_text[at + 1]);
        if (high < 0 || low < 0)
            return false;
        printed[index] = static_cast<uint8_t>((high << 4) | low);
        at += 2;
    }
    uint8_t wire[16]{};
    wire[0] = printed[3];
    wire[1] = printed[2];
    wire[2] = printed[1];
    wire[3] = printed[0];
    wire[4] = printed[5];
    wire[5] = printed[4];
    wire[6] = printed[7];
    wire[7] = printed[6];
    for (std::size_t index = 8; index < 16; ++index)
        wire[index] = printed[index];
    std::memcpy(bytes, wire, 16);
    return true;
}

/// Encodes a session description as its 0x50-byte little-endian layout.
///
/// @param in Description to encode; the pointer fields are written as opaque values.
/// @param[out] out Destination buffer.
/// @param capacity Bytes available at out.
/// @return ok; bad_argument when out is null; buffer_too_small below 0x50 bytes.
[[nodiscard]] WireError
encode_session_desc(const SessionDesc& in, uint8_t* out, std::size_t capacity) noexcept;

/// Decodes a session description from its 0x50-byte little-endian layout.
///
/// @param bytes Description start.
/// @param size Bytes readable from bytes; extra bytes are ignored.
/// @param[out] out Decoded description; written only on success.
/// @return ok; bad_argument for a null pointer; truncated below 0x50 bytes.
[[nodiscard]] WireError
decode_session_desc(const uint8_t* bytes, std::size_t size, SessionDesc* out) noexcept;

// DirectPlay-over-IP envelope written by the service provider:
//   u32 LE (token << 20 | datagram size), sockaddr_in (family LE, port BE,
//   IPv4 address, 8 zero bytes); reliable core messages then carry the
//   "play" signature, a u16 command and a u16 version.
inline constexpr uint32_t dplay_envelope_token = 0xfab;
inline constexpr uint32_t dplay_envelope_size_mask = 0xfffff;
inline constexpr std::size_t dplay_envelope_bytes = 20;
/// Where a sealed game frame starts in a stream message. A stream message
/// whose bytes at the envelope are the "play" marker is session control and
/// carries no game frame.
inline constexpr std::size_t game_stream_condenser_at = 0x1c;
/// Where a sealed game frame starts in a datagram: a sender id, a destination
/// id, then the frame.
inline constexpr std::size_t game_datagram_condenser_at = 8;
inline constexpr uint32_t dplay_play_signature = 0x79616c70; // "play"
inline constexpr std::size_t dplay_play_header_bytes = 8;
inline constexpr uint16_t dplay_address_family_inet = 2;

enum class DplayCommand : uint16_t {
    enum_sessions_reply = 0x0001,
    enum_sessions = 0x0002,
    request_player_id = 0x0005,
    request_player_reply = 0x0007,
    create_player = 0x0008,
    delete_player = 0x000b,
    add_forward_request = 0x0013,
    ping = 0x0016,
    ping_reply = 0x0017,
    session_desc_changed = 0x001a,
    super_enum_players_reply = 0x0029,
};

struct DplayEnvelope {
    uint32_t size{}; // whole datagram, envelope included
    uint16_t family{dplay_address_family_inet};
    uint16_t port{}; // host order
    uint8_t address[4]{};
    bool has_play_header{};
    uint16_t command{};
    uint16_t version{};
    const uint8_t* body{}; // after the envelope (and play header when present)
    std::size_t body_size{};
};

/// Parses one DirectPlay-over-IP envelope and the "play" header that may follow it.
///
/// @param bytes Envelope start.
/// @param size Bytes readable from bytes.
/// @param[out] out Parsed envelope whose body aliases bytes; written only on success.
/// @param[out] next_offset Where the next batched envelope starts, when not null: the declared size, or
///        size when the declared size is below 4 or does not fit. Written once the token matches.
/// @return ok; bad_argument for a null pointer; truncated when fewer than 4 bytes, or than the 20-byte
///         envelope, are available; invalid_type when the leading dword lacks the token.
[[nodiscard]] WireError decode_dplay_envelope(
    const uint8_t* bytes, std::size_t size, DplayEnvelope* out, std::size_t* next_offset
) noexcept;

/// Writes an envelope, the "play" header when has_play_header is set, and the body.
///
/// @param in Envelope to write; its size field is ignored and computed from the parts.
/// @param[out] out Destination buffer.
/// @param capacity Bytes available at out.
/// @param[out] written Bytes written, when not null.
/// @return ok; bad_argument when out is null, the body is missing or the total exceeds 0xfffff bytes;
///         buffer_too_small.
[[nodiscard]] WireError encode_dplay_envelope(
    const DplayEnvelope& in, uint8_t* out, std::size_t capacity, std::size_t* written
) noexcept;

/// Returns how many bytes the next message occupies in a buffer of them.
///
/// A message whose first dword carries the stream token occupies the size in
/// that dword's low 20 bits, when that size is at least 4 and fits. A short
/// token, an overlong one, or a buffer that does not start with the token
/// occupies the whole buffer. One datagram is one message.
///
/// @param bytes Buffer start, or null.
/// @param size Bytes readable from bytes.
/// @return The message's size, or size when the buffer does not hold a bounded stream message.
[[nodiscard]] std::size_t game_message_span(const uint8_t* bytes, std::size_t size) noexcept;

/// Locates the sealed game frame inside one DirectPlay message.
///
/// A stream message yields the bytes at game_stream_condenser_at, unless the
/// marker at the envelope is "play", which is session control and has no
/// frame. Any other message yields the bytes at game_datagram_condenser_at.
///
/// @param bytes One message.
/// @param size Message length in bytes.
/// @param[out] condenser Start of the sealed frame; written only on success.
/// @param[out] condenser_size Length of the sealed frame; written only on success.
/// @return ok; bad_argument for a null pointer; truncated when the message is too short to hold a
///         frame; invalid_type for a session-control message.
[[nodiscard]] WireError game_message_condenser(
    const uint8_t* bytes, std::size_t size, const uint8_t** condenser, std::size_t* condenser_size
) noexcept;

} // namespace oa::netgame
