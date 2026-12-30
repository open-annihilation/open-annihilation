// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads a captured Kingdoms game and sends its datagrams again.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace oa::kingdoms::session::recording {

/// Which captured file a read recognised.
enum class Kind {
    unrecognized, ///< none of the files below
    relay,        ///< a relay log, including one stored compressed
    game          ///< a game Open Annihilation recorded, or imported from relay logs
};

/// One record, in the order the file holds it. The bytes view lasts for the callback only.
struct Record {
    /// Gap, in the relay log's own units, since the previous payload.
    uint32_t delta{};
    /// The log's own direction byte in a relay log. In a recorded game 0 for what the machine
    /// sent and 1 for what it received.
    uint8_t direction{};
    /// DirectPlay id that sent the datagram.
    uint32_t sender{};
    uint32_t target{};
    /// Seat the roster gives this sender, or -1 until a roster names the id.
    int seat{-1};
    /// Sequence at the start of the opened frame.
    uint32_t sequence{};
    /// Skirmish chunk tick, or in a network recording the sender's latest unit-state tick.
    uint32_t tick{};
    /// True when this record itself carries the tick.
    bool states_tick{};
    std::span<const uint8_t> bytes{};
    /// Offset and size of the sealed datagram in the opened bytes (the recorded game, or
    /// the relay log after decompression).
    uint64_t frame_at{};
    uint32_t frame_size{};
    /// Bytes emitted by the record writer, empty for an owed record or a failed write.
    std::span<const uint8_t> rewritten{};

    /// Compares a checked record with the bytes its writer emitted.
    /// @return the first differing byte offset from the type byte, or an empty message on equality
    [[nodiscard]] std::string rewrite_problem() const;
};

/// One slot per type byte.
inline constexpr std::size_t type_slots = 0x2f;

/// A player the session named when it joined.
struct NamedPlayer {
    uint32_t id{};
    std::string name;
};

/// A player who left or was dropped, and the recording machine's tick then.
struct DepartedPlayer {
    uint32_t id{};
    uint32_t tick{};
};

/// The inputs to the mutators that changed a recorded game's rules.
struct MutatorSet {
    uint32_t seed{1};    ///< seed used to apply the packages
    std::string loadout; ///< canonical package ids, versions, digests and options
};

/// How large a refused recording is, and the most that is taken.
struct PastLimit {
    uint64_t size{};  ///< in bytes, 0 when it is only known to be more than the limit
    uint64_t limit{}; ///< in bytes, 0 when the recording was not refused for its size
};

/// What a read of one captured file found.
struct Read {
    Kind kind{Kind::unrecognized};
    /// True for a relay log: the file is that player's sent stream.
    bool sent_only{};
    /// Player whose machine or relay log holds the records.
    std::string player;
    /// Map a recorded game names. Empty for any other file.
    std::string map;
    /// Mod a recorded game was played with. Empty for none and for any other file.
    std::string mod;
    MutatorSet mutators{}; ///< empty for games without recorded mutators
    /// The relay's id for the game. Empty for a local network game.
    std::string game;
    /// True when the records came through Core Prime's relay log, imported or not.
    bool relayed{};
    /// Players a recorded game saw leave, in order.
    std::vector<DepartedPlayer> left;
    /// Every player the file's session messages name, in the order they arrive.
    /// The host's and each guest's join message name their player.
    std::vector<NamedPlayer> named;
    /// Length a player can read: the last unit-state tick, or the record count.
    std::string length;
    /// The last unit-state tick. Zero when no record states one, or the file cannot be read.
    uint32_t last_tick{};
    /// Why the file cannot be read. Empty when it can.
    std::string problem;
    /// Set when `problem` is that the file is too large.
    PastLimit past_limit{};
    int records{};
    int unknown{};
    int tails{};
    int open_failures{};
    int datagrams{};
    int stored{};
    int compressed{};
    int identical{};
    int clear_tails{};
    int datagram_failures{};
    /// Records whose rewritten bytes matched the capture.
    int rewritten{};
    /// Records whose writer does not exist yet, or cannot emit the captured bytes.
    int owed{};
    /// Records that did not write back to the captured bytes.
    int mismatches{};
    int by_type[type_slots]{};
    int rewritten_type[type_slots]{};
    int owed_type[type_slots]{};

    /// Reports whether the file opened, every record had a length, and every datagram
    /// sent again matched the capture (a compressed datagram may differ in the unused
    /// byte after its end marker).
    ///
    /// @return true when the file is recognised, with none of those failures
    [[nodiscard]] bool acceptable() const noexcept {
        return kind != Kind::unrecognized && problem.empty() && unknown == 0 && tails == 0 &&
               open_failures == 0 && datagram_failures == 0 && mismatches == 0;
    }
};

/// What starting a battle does with one named recording.
struct PlayChoice {
    bool stop{false};
    /// Shown when the battle does not start. Empty when it does.
    std::string problem;
    /// Printed when the file can be read. Empty otherwise.
    std::string line;
};

/// What the recordings list shows of a recorded game.
struct Summary {
    std::string map;     ///< the map's name
    std::string players; ///< the players, separated by commas
    std::string length;  ///< the last tick, empty when the game was cut short
    std::string game;    ///< the relay's id for the game, empty for a local network game
    std::string player;  ///< the player whose machine or relay log it is
    std::string refusal; ///< why it cannot be played, empty when its header can be read
    std::string mod;     ///< the mod played, empty for none
    bool relayed{};      ///< it was made from Core Prime's relay logs
    bool skirmish{};     ///< the players shared one machine
    uint32_t end_tick{}; ///< the game's last tick, 0 when it was cut short
    /// When the game began, in milliseconds since 1970. Zero when the file does not say.
    uint64_t started_ms{};
};

/// Reads what the list shows of a recorded game without opening its records,
/// so a folder of long games lists at once.
///
/// @param path a file
/// @param[out] summary what the file says of its game
/// @return false when the file is not a recorded game
[[nodiscard]] bool summarise_game(const std::filesystem::path& path, Summary& summary);

/// Decides whether a named recording stops the battle before it starts.
[[nodiscard]] inline PlayChoice play_choice(const Read& read) {
    PlayChoice choice;
    if (read.kind != Kind::unrecognized && !read.acceptable()) {
        choice.stop = true;
        choice.problem =
            read.problem.empty() ? std::string("The recording could not be read.") : read.problem;
        return choice;
    }
    if (read.acceptable())
        choice.line = "Recording " + std::to_string(read.records) + " records, " + read.length;
    return choice;
}

/// Fills the recording list from a read. An unrecognised file is left as it was.
/// A recorded game shows every player it names, any other file its own player.
inline void describe_recording(
    const Read& read, std::string& players, std::string& length, std::string& refusal
) {
    if (read.kind == Kind::unrecognized)
        return;
    if (!read.player.empty())
        players = read.player;
    if (read.kind == Kind::game && !read.named.empty()) {
        players.clear();
        for (std::size_t i = 0; i < read.named.size(); ++i) {
            bool told = false;
            for (std::size_t earlier = 0; earlier < i; ++earlier)
                told = told || read.named[earlier].id == read.named[i].id;
            if (!told)
                players += (players.empty() ? "" : ", ") + read.named[i].name;
        }
    }
    if (!read.length.empty())
        length = read.length;
    if (!read.acceptable())
        refusal = read.problem;
}

/// Names the installation whose unit definitions check the plain unit states of every
/// later read, on any thread. The game names the one it plays as it starts. A program
/// that names none has them checked against the one OA_KINGDOMS_GAME_DIR names.
/// @param folder the installation's folder
void check_against(const std::filesystem::path& folder);

/// Explains any records of a type still owed, including movement in unit states.
/// @param type record type byte
/// @return the reason, or null when every body of this type has a writer
[[nodiscard]] const char* owed_reason(uint8_t type) noexcept;

/// Reads a recorded game or a relay log, and calls `fn` with each record in order.
///
/// `fn` returns false to stop. A relay log is one player's sent stream. A recorded game
/// holds what one machine sent (direction 0) and received (1).
///
/// @param path file to read
/// @param fn called with each record; the record's bytes last for that call only
/// @return what the file holds
template <class F>
[[nodiscard]] Read each_record(const std::filesystem::path& path, F&& fn);

/// Reads a recorded game or a relay log from disk.
///
/// @param path file to read
/// @return what the file holds; an unrecognised file has kind `unrecognized`
[[nodiscard]] Read read_file(const std::filesystem::path& path);

} // namespace oa::kingdoms::session::recording

#include "oa/kingdoms/session/recording/recording_each.hpp"
