// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Recording a Kingdoms network game as it is played, and turning the logs Core
// Prime's relay keeps into the same file. The recorder only listens: nothing
// it does reaches the other players.
#pragma once

#include "oa/kingdoms/session/recording.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace oa::kingdoms::session::recording::game_file {
struct Chunk;
struct Header;
} // namespace oa::kingdoms::session::recording::game_file

namespace oa::kingdoms::session::recorder {

/// The extension of a recorded game.
inline constexpr std::string_view extension = ".tkd";

/// What this machine's player did. The file holds these numbers.
enum class InputKind : uint8_t {
    move = 0,     ///< the pointer moved
    press = 1,    ///< a pointer button went down
    release = 2,  ///< a pointer button came up
    key_down = 3, ///< a key went down
    key_up = 4,   ///< a key came up
    pad_down = 5, ///< a gamepad button went down
    pad_up = 6,   ///< a gamepad button came up
    wheel = 7,    ///< the wheel turned
};

/// One key, button or pointer event of this machine's player in the battle.
struct Input {
    InputKind kind{};    ///< what happened
    uint8_t flags{};     ///< input_flag bits
    uint16_t scancode{}; ///< the key's place on the keyboard, zero for none
    int32_t key{};       ///< the key's code
    int32_t x{};         ///< the pointer's column on the battle's screen
    int32_t y{};         ///< the pointer's row
    int32_t view_x{};    ///< the left edge of the map on screen, in pixels
    int32_t view_y{};    ///< the top edge of the map on screen, in pixels
    float notches{};     ///< how far the wheel turned
};

/// Bits of Input::flags.
namespace input_flag {
inline constexpr uint8_t right = 1;         ///< the right button
inline constexpr uint8_t middle = 2;        ///< the middle button
inline constexpr uint8_t shift = 4;         ///< Shift was held
inline constexpr uint8_t primary = 8;       ///< Control, or Command on a Mac, was held
inline constexpr uint8_t double_click = 16; ///< the second click of a double click
inline constexpr uint8_t finger = 32;       ///< a finger on a touch screen
} // namespace input_flag

/// Keeps one skirmish or network game.
///
/// The room's records are held in memory, because a file is named after the map
/// and a room may close without a game. `open` writes them out and every later
/// record goes to the file.
class Recorder {
  public:

    /// Starts listening. The game's clock starts here.
    Recorder();
    /// Closes the file as it stands.
    ~Recorder();
    Recorder(const Recorder&) = delete;
    Recorder& operator=(const Recorder&) = delete;

    /// Keeps a skirmish record without sending it to a network.
    /// @param tick tick this machine is on
    /// @param seat zero-based local seat
    /// @param bytes one complete game record
    void skirmish(uint32_t tick, uint8_t seat, std::span<const uint8_t> bytes);

    /// Keeps a datagram this machine sent.
    /// @param tick tick this machine is on
    /// @param from network id of the sender
    /// @param to network id of the recipient
    /// @param sealed the datagram as the network carries it
    void sent(uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> sealed);
    /// Keeps a datagram this machine received.
    /// @param tick tick this machine is on
    /// @param from network id of the sender
    /// @param to network id of the recipient
    /// @param sealed the datagram as the network carried it
    void received(uint32_t tick, uint32_t from, uint32_t to, std::span<const uint8_t> sealed);
    /// Notes that a player left or was dropped.
    /// @param tick tick this machine is on
    /// @param id the player's network id
    void left(uint32_t tick, uint32_t id);
    /// Keeps what this machine's player did.
    /// @param tick tick this machine is on
    /// @param input the event
    void input(uint32_t tick, const Input& input);

    /// Opens the file, replacing one of that name, and writes what has been kept.
    /// The players come first, where the recordings list looks for them.
    /// @param header what the file says of the game; the start time is filled in here
    /// @param players the players of the game
    /// @param file where the recording goes; its folder is made when missing
    /// @param mutators the loadout actually applied when starting a skirmish
    /// @return why the file cannot be written, empty when it is open
    [[nodiscard]] std::string open(
        recording::game_file::Header header,
        std::span<const recording::NamedPlayer> players,
        const std::filesystem::path& file,
        const recording::MutatorSet& mutators = {}
    );

    /// Writes the last tick and closes the file.
    /// @param tick tick the game ended on
    void finish(uint32_t tick);

    /// @return the file being written, empty before `open` and after a failed write
    [[nodiscard]] const std::filesystem::path& file() const noexcept { return file_; }

    /// @return the UTF-8 path of the file once a write to it has failed, the last one
    ///     that `finish` makes included. Empty while there is nothing to tell.
    [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

  private:

    /// Adds a chunk to what waits to be written.
    /// @param chunk the chunk; its time is filled in here
    void put(recording::game_file::Chunk chunk);
    /// Writes what waits, and ends the recording when the disk refuses it.
    /// @param flush whether the disk gets it now
    void write(bool flush);
    /// Ends the recording when the disk has refused a write.
    void check_written();

    std::chrono::steady_clock::time_point began_;
    uint64_t started_ms_{};
    uint32_t flushed_ms_{};
    bool stopped_{};
    std::vector<uint8_t> pending_;
    std::filesystem::path file_;
    std::string problem_;
    std::ofstream out_;
};

/// What turning a relay log into a recording did.
struct Import {
    std::filesystem::path file; ///< the recording, empty when it was not written
    std::string problem;        ///< why it was not, empty when it was
    /// Set when `problem` is a log too large, or the game's logs together.
    recording::PastLimit past_limit{};
    std::size_t logs{}; ///< logs of the game it was made from
};

/// Tells whether a file is named as a log of Core Prime's relay, `.cgr1`, in
/// capitals or not.
///
/// @param file the file, which is not opened
/// @return true when it is made into a recording before it is watched or exported
[[nodiscard]] bool relay_log(const std::filesystem::path& file);

/// Turns a log of Core Prime's relay into a recording beside it.
///
/// The folder's other logs of the same game are joined to it by the time each
/// payload passed. Where two logs hold one player's records, those of the log
/// with more of them are kept. A recording made earlier is used as it is. Logs that
/// take more than 256 MB of the recording together are refused.
///
/// @param log the relay log
/// @param engine the version of Open Annihilation to name in the recording
/// @param into where to write the recording instead of beside the log; it is made
///     whatever is there. Empty writes it beside the log.
/// @return the recording, or why there is none
[[nodiscard]] Import import_relay_log(
    const std::filesystem::path& log,
    std::string_view engine,
    const std::filesystem::path& into = {}
);

} // namespace oa::kingdoms::session::recorder
