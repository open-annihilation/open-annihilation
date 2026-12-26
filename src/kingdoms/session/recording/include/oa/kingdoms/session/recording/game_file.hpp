// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The file a recorded Kingdoms game is kept in (.tkd): a header that names the
// game, then timed chunks. docs/kingdoms/recordings.md gives every byte. The
// recorder writes the file and the recording reader reads it, both through
// this header.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::session::recording::game_file {

/// The first four bytes of the file.
inline constexpr uint8_t magic[4]{'T', 'K', 'D', '1'};
/// The version this build writes. A file of a later version is refused.
inline constexpr uint16_t version = 1;
/// Bytes of the header before its texts.
inline constexpr std::size_t header_bytes = 16;
/// Bytes of a chunk before its payload.
inline constexpr std::size_t chunk_header_bytes = 16;
/// The most bytes a chunk's payload may hold.
inline constexpr std::size_t chunk_limit = std::size_t{1} << 20;
/// The most bytes one text of the header may hold.
inline constexpr std::size_t text_limit = 1024;

/// Recognises a battle broadcast sent separately to each remote machine.
class BroadcastCopies {
  public:

    /// Remembers the first recipient of each broadcast frame on this tick.
    /// @param tick tick on the recording machine
    /// @param from player sending the frame
    /// @param to player addressed by this copy
    /// @param frame clear frame, including its sequence
    /// @return true for another recipient of the same broadcast
    [[nodiscard]] bool
    repeated(uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> frame);

  private:

    struct Sent {
        uint32_t sender{};
        uint32_t recipient{};
        std::vector<uint8_t> bytes{};
    };

    uint32_t tick_{};
    std::vector<Sent> sent_{};
};

/// A skirmish uses seats as player ids. Playback reserves zero for system messages.
/// @param seat an occupied seat in the skirmish
/// @return the player id used by the file and by the playback session
[[nodiscard]] constexpr uint8_t skirmish_id(uint8_t seat) noexcept {
    return static_cast<uint8_t>(seat + 1);
}

/// What a chunk holds. A reader passes over a kind it does not know.
enum class ChunkKind : uint8_t {
    player = 1,   ///< a player's network id and name
    sent = 2,     ///< a datagram this machine sent: sender, recipient, sealed bytes
    received = 3, ///< a datagram this machine received, in the same form
    left = 4,     ///< the id of a player who left or was dropped
    input = 5,    ///< a key, button or pointer event of this machine's player
    relayed = 6,  ///< a payload of a relay log, as the log held it
    end = 7,      ///< the recording was finished; nothing follows
    skirmish = 8, ///< one local player's record, without a network envelope
    mutators = 9, ///< the seed followed by the canonical loadout of a skirmish
};

/// What the header says of the game.
struct Header {
    uint64_t started_ms{}; ///< when the game began, in milliseconds since 1970
    std::string map;       ///< the map's name; empty in an imported relay log
    std::string game;      ///< the War Room's id for the game; empty for a local network game
    std::string player;    ///< the player whose machine recorded; empty for several relay logs
    std::string mod;       ///< the mod played; empty for none
    std::string engine;    ///< the version of Open Annihilation that wrote the file
};

/// One chunk. The payload views the bytes it was read from.
struct Chunk {
    ChunkKind kind{};
    uint8_t direction{}; ///< relay direction or one-based skirmish seat, otherwise zero
    uint32_t ms{};       ///< milliseconds since the game began
    uint32_t tick{};     ///< the tick this machine was on, zero before the battle
    std::span<const uint8_t> payload{};
};

/// How reading the next chunk went.
enum class Next {
    chunk, ///< a whole chunk was read
    end,   ///< the file ends after the last chunk
    cut,   ///< the file stops inside a chunk
    bad,   ///< the chunk names more bytes than one may hold
};

/// Tells whether a file starts as a recorded game does.
///
/// @param bytes the file's first bytes
/// @return true when they are the format's mark
[[nodiscard]] bool recognised(std::span<const uint8_t> bytes) noexcept;

/// Writes the header. A text past text_limit is cut to it.
///
/// @param header what to say of the game
/// @param[in,out] out receives the header after what it holds
void put_header(const Header& header, std::vector<uint8_t>& out);

/// Reads the header of a file that starts as a recorded game does.
///
/// @param bytes the whole file
/// @param[out] header what the file says of the game
/// @param[out] at where the first chunk starts
/// @return why the header cannot be read, null when it can
[[nodiscard]] const char*
take_header(std::span<const uint8_t> bytes, Header& header, std::size_t& at);

/// Writes one chunk.
///
/// @param chunk what to write; its payload is at most chunk_limit bytes
/// @param[in,out] out receives the chunk after what it holds
void put_chunk(const Chunk& chunk, std::vector<uint8_t>& out);

/// Reads the chunk at a position.
///
/// @param bytes the whole file
/// @param[in,out] at position of the chunk, then of the one after it
/// @param[out] chunk the chunk read
/// @return whether a chunk was read, and if not, why
[[nodiscard]] Next next_chunk(std::span<const uint8_t> bytes, std::size_t& at, Chunk& chunk);

/// Writes the payload of a player chunk.
///
/// @param id the player's network id
/// @param name the name the player shows
/// @return the id and the name
[[nodiscard]] std::vector<uint8_t> player_payload(uint32_t id, std::string_view name);

/// Writes the payload of a sent or received chunk.
///
/// @param from network id of the sender
/// @param to network id of the recipient
/// @param sealed the datagram as the network carried it
/// @return the sender, the recipient and the datagram
[[nodiscard]] std::vector<uint8_t>
datagram_payload(uint32_t from, uint32_t to, std::span<const uint8_t> sealed);

} // namespace oa::kingdoms::session::recording::game_file
