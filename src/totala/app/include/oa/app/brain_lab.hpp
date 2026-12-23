// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A Brain Lab match: a skirmish on this machine alone where every seat is a
// computer player, watched with the whole map shown. This header holds its
// setup (the map, 2 to 10 seats, and each seat's brain, level, options, side
// and team), the setup file's text, when the match ends, and the lines a
// headless one prints.
#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace oa::app {

/// The fewest seats a Brain Lab match plays.
inline constexpr std::size_t brain_lab_least_seats = 2;
/// The most seats a Brain Lab match plays: the game's ten players.
inline constexpr std::size_t brain_lab_most_seats = 10;
/// The teams a seat may join, numbered 1 to this. Team 0 is no team.
inline constexpr uint8_t brain_lab_team_count = 5;
/// The team of a seat that plays alone.
inline constexpr uint8_t brain_lab_no_team = 0;
/// The seat text that names the built-in computer player.
inline constexpr std::string_view brain_lab_builtin = "builtin";
/// The built-in player's level when a seat leaves it out.
inline constexpr std::string_view brain_lab_builtin_default_level = "hard";
/// The version line a setup file starts with: `brain-lab: 1`.
inline constexpr uint32_t brain_lab_setup_version = 1;
/// The longest setup file read, in bytes.
inline constexpr std::size_t brain_lab_setup_most_bytes = std::size_t{64} << 10;
/// The most options one seat may name.
inline constexpr std::size_t brain_lab_most_seat_options = 32;
/// The value the seed and the time limit may not pass.
inline constexpr uint64_t brain_lab_most_number = 0xffffffffULL;

/// When a Brain Lab match ends, besides its time limit.
enum class BrainLabEndRule : uint8_t {
    last_standing, ///< when one team, or one seat with no team, has units left
    first_defeat,  ///< when the first team or lone seat has no units left
};

/// One seat of a Brain Lab setup.
struct BrainLabSeat {
    /// `builtin`, an installed brain's id, or a brain's folder.
    std::string brain{std::string(brain_lab_builtin)};
    /// The level's id. Empty is the built-in player's `hard`, or a brain's
    /// first level.
    std::string level{};
    /// Option id and value, in the order given. Only a brain has options.
    std::vector<std::pair<std::string, std::string>> options{};
    /// The side the seat plays, 0 for the game's first side (Arm in Total
    /// Annihilation), 1 for its second. The game's own sides bound it.
    int32_t side{};
    /// The seat's team, 1 to brain_lab_team_count, or brain_lab_no_team.
    uint8_t team{brain_lab_no_team};
};

/// What a Brain Lab match plays.
struct BrainLabSetup {
    /// The map's name, as the skirmish map list names it.
    std::string map{};
    /// The seats, in player order: the first is player 1.
    std::vector<BrainLabSeat> seats{};
    /// The match's random seed; empty takes the run's seed, or the clock's.
    std::optional<uint32_t> seed{};
    /// The tick the match stops at; 0 plays on until the end rule holds.
    uint32_t time_limit{};
    /// When the match ends.
    BrainLabEndRule end{BrainLabEndRule::last_standing};
};

/// Tells whether a seat's brain text names the built-in computer player.
///
/// @param brain the seat's brain text
/// @return true for `builtin`
[[nodiscard]] bool brain_lab_seat_builtin(std::string_view brain) noexcept;

/// Tells whether a seat's brain text names a brain by its folder.
///
/// A folder holds `/` or `\`, or starts with `.`.
///
/// @param brain the seat's brain text
/// @return true for a folder
[[nodiscard]] bool brain_lab_seat_folder(std::string_view brain) noexcept;

/// Returns the setup Brain Lab offers first: two built-in players at
/// `hard`, on the first side and the second, with no teams.
///
/// @param map the map it names
/// @return the setup
[[nodiscard]] BrainLabSetup brain_lab_first_setup(std::string_view map);

/// Sets how many seats a setup has.
///
/// The count is held to brain_lab_least_seats and brain_lab_most_seats. A
/// seat taken away is the last one. A seat added is the built-in player at
/// `hard`, with no team, on the first side for an odd place and the second
/// for an even one (player 1 the first, player 2 the second).
///
/// @param[in,out] setup the setup
/// @param count the seats wanted
void brain_lab_set_seat_count(BrainLabSetup& setup, std::size_t count);

/// Checks that a setup can be played, apart from what only the game can
/// tell: whether the map is there, holds enough start positions, and has
/// the seat's side and each brain.
///
/// The map is named. There are brain_lab_least_seats to
/// brain_lab_most_seats seats. Each seat's brain is `builtin`, a brain id
/// or a folder. The built-in player's level, when set, is `easy`, `medium`
/// or `hard`, and it has no options. A side is not negative. A team is
/// brain_lab_no_team or 1 to brain_lab_team_count. At least two teams or
/// lone seats face each other.
///
/// @param setup the setup
/// @param[out] error one sentence naming the first problem; empty when none
/// @return true when the setup can be played
[[nodiscard]] bool check_brain_lab_setup(const BrainLabSetup& setup, std::string& error);

/// Reads a Brain Lab setup file.
///
/// The text is the YAML subset or the JSON of the director's documents. The
/// top-level mapping holds `brain-lab: 1`, `map` (a string) and `seats` (a
/// sequence of mappings), and may hold `seed` and `time-limit` (whole
/// numbers from 0 to 4294967295; a time limit is in ticks, 30 a second) and
/// `end` (`last-standing` or `first-defeat`). A seat holds `brain` (a
/// string), and may hold `level` (a string), `side` (a whole number from
/// 0), `team` (`none`, or a whole number from 1 to brain_lab_team_count)
/// and `options` (a mapping of option ids to strings, numbers or
/// booleans). A key the format does not name is refused. A brain folder
/// that is not absolute is read from `folder`, the setup file's own folder.
/// The setup is then checked as check_brain_lab_setup checks it.
///
/// @param text the file's bytes, at most brain_lab_setup_most_bytes
/// @param folder the setup file's folder, as UTF-8 with `/` or `\`; empty
///     leaves relative folders as they are written
/// @param[out] error one sentence with the line and column of the first
///     problem; empty when none
/// @return the setup, or empty when `error` is set
[[nodiscard]] std::optional<BrainLabSetup>
read_brain_lab_setup(std::span<const uint8_t> text, std::string_view folder, std::string& error);

/// Writes a Brain Lab setup file that read_brain_lab_setup reads back as
/// the same setup.
///
/// Keys come in the order read_brain_lab_setup names them. A seat's level,
/// options and team, the seed and the time limit are left out when unset,
/// and so is the end rule when it is `last-standing`.
///
/// @param setup the setup
/// @return the file's YAML text, ending with one newline
[[nodiscard]] std::string write_brain_lab_setup(const BrainLabSetup& setup);

/// Returns the alliance a seat's team takes in the skirmish's player slots:
/// team 1 to 5 is alliance 0 to 4, and no team is the slots' unassigned
/// alliance, 5.
///
/// @param team the seat's team
/// @return the alliance
[[nodiscard]] int32_t brain_lab_alliance(uint8_t team) noexcept;

/// Why a Brain Lab match stopped.
enum class BrainLabEnd : uint8_t {
    going,         ///< the end rule does not hold and time remains
    last_standing, ///< one team or lone seat has units, and every other has none
    first_defeat,  ///< under first-defeat, a team or lone seat has no units left
    draw,          ///< no seat has units
    time,          ///< the time limit was reached with the end rule not holding
    game_rules,    ///< the game's own victory rule ended the match first
};

/// How a Brain Lab match stood when it stopped.
struct BrainLabResult {
    BrainLabEnd reason{BrainLabEnd::going};
    /// The seats that won, bit n for seat n + 1: every seat of the last
    /// team or lone seat with units. 0 for none.
    uint16_t winners{};
    /// The seats with no units left, bit n for seat n + 1.
    uint16_t defeated{};
};

/// Decides whether a Brain Lab match has ended.
///
/// A team is every seat with the same team number; a seat with no team is
/// a team of its own. A team with any units is standing. With no team
/// standing it is a draw. With one standing, that team's seats win
/// (last_standing). Under first_defeat, a team that has fallen ends the
/// match with the standing seats as the winners when only one team stands,
/// and none otherwise. With the end rule not holding, the match ends at
/// `time_limit` (when it is above 0) with no winners. The units rule wins
/// when the time limit is reached on the same tick.
///
/// @param seats the setup's seats
/// @param live_units each seat's units, in seat order; a seat past the end
///     of the span has none
/// @param tick the tick just played
/// @param time_limit the tick to stop at; 0 for none
/// @param rule the setup's end rule
/// @return why the match ended, or `going`, with the winners and the
///     defeated seats
[[nodiscard]] BrainLabResult brain_lab_end(
    std::span<const BrainLabSeat> seats,
    std::span<const uint32_t> live_units,
    uint32_t tick,
    uint32_t time_limit,
    BrainLabEndRule rule
) noexcept;

/// Writes seats as the report and the log name them: `1,3`, or `none`.
///
/// @param seats bit n for seat n + 1
/// @return the text
[[nodiscard]] std::string brain_lab_seat_list(uint16_t seats);

/// Returns the end's word in the report: `last-standing`, `first-defeat`,
/// `draw`, `time` or `game-rules`; `going` is written as `time`.
///
/// @param reason why the match ended
/// @return the word
[[nodiscard]] std::string_view brain_lab_end_word(BrainLabEnd reason) noexcept;

/// One seat of a `--brain-record` result. `outcome` is `won`, `lost` or
/// `draw`. `reason` is the word the brain lab or brain match report prints.
/// `team` is the seat's alliance number.
struct BrainRecordSeat {
    int seat{};
    int team{};
    bool winner{};
    uint32_t units{};
    std::string_view outcome{};
    std::string_view reason{};
};

/// The result a seat records: `won` when it won, `draw` when the match drew
/// or this seat still has units and nobody won, otherwise `lost`.
///
/// A match that reaches its tick limit with more than one team still in play
/// has reason `time`. Every seat that still has units then draws.
///
/// @param winner true when this seat won
/// @param units the units this seat still has
/// @param reason the report's reason word
/// @return `won`, `lost` or `draw`
[[nodiscard]] std::string_view
brain_record_outcome(bool winner, uint32_t units, std::string_view reason) noexcept;

/// The level a `--brain-record` header writes for a built-in seat.
///
/// An empty level is `hard`, the same word a Brain Lab report uses. The
/// match's difficulty is not consulted: a seat set to `hard` stays `hard`.
///
/// @param level the seat's own level
/// @return that level, or `hard` when it is empty
[[nodiscard]] std::string brain_record_builtin_level(std::string_view level);

/// One `--brain-record` turn line, with a trailing newline.
///
/// Keys stay in this order: `kind`, `tick`, `seat`, `micros`, `charge`.
/// `micros` is the game thread's processor time for the turn, in whole
/// microseconds. `charge` is the instructions the turn was charged.
///
/// @param tick the game tick
/// @param seat the seat, the engine's player index plus one
/// @param micros the turn's processor time
/// @param charge the instructions charged
/// @return the line
[[nodiscard]] std::string
brain_record_turn_line(uint32_t tick, int seat, uint64_t micros, uint64_t charge);

/// One `--brain-record` result line, with a trailing newline.
///
/// Keys stay in this order: `kind`, `seat`, `winner`, `tick`, `units`,
/// `team`, `outcome`, `reason`. The first five are the line readers already
/// know.
///
/// @param seat the result
/// @param tick the tick the match stopped on
/// @return the line
[[nodiscard]] std::string brain_record_result_line(const BrainRecordSeat& seat, uint32_t tick);

/// One replay seat's result line, with a trailing newline.
///
/// Keys stay in the order a match's result line keeps them: `kind`, `seat`,
/// `winner`, `tick`, `units`, `outcome`, `reason`, then `decided` when the
/// game was decided and `removed` when the seat was. A recording holds no
/// fixed alliance number, so there is no `team`. When `decided` is set,
/// `alliance` follows those keys and lists that alliance's seats, from 1,
/// in slot order, as they stood at the decided tick. Seat 1 is recorded
/// slot 0. A game that was not decided has no `alliance`. `reason` is
/// `replay`, or `removed` for a seat removed before the end.
///
/// @param seat the recorded slot, from 1
/// @param outcome `won`, `lost` or `unknown`
/// @param tick the tick the playback ended at
/// @param units the player's live units then
/// @param decided the tick that decided the game, or empty
/// @param removed the tick the seat was removed at, or empty
/// @param alliance the deciding alliance's seats, from 1, in slot order;
///     written only when `decided` is set
/// @return the line, with its newline
[[nodiscard]] std::string brain_record_replay_result_line(
    int seat,
    std::string_view outcome,
    uint32_t tick,
    uint32_t units,
    std::optional<uint32_t> decided,
    std::optional<uint32_t> removed,
    std::span<const uint8_t> alliance
);

/// Which brain-log files a match keeps. A windowed Brain Lab match shows
/// lines in its console and creates no file unless a flag names one.
struct BrainLogHold {
    bool files{};     ///< Create the trace-file holder
    bool lines{};     ///< Set the line hook
    bool samples{};   ///< Set the record hook
    bool orders{};    ///< Set the order-log hook
    bool log_hooks{}; ///< Call the brain log's set_log_hooks
};

/// Decides the brain log a match installs.
///
/// The file holder is created only when a trace, a record or an order log
/// names a file. The line hook is set for a Brain Lab window or a trace
/// file. set_log_hooks runs when a line or a sample hook is set.
///
/// @param lab true when a Brain Lab window is collecting lines
/// @param trace_file true when `--brain-trace` names a file
/// @param record_file true when `--brain-record` names a file
/// @param order_file true when `--order-log` names a file
/// @return what to create and which hooks to set
[[nodiscard]] inline BrainLogHold
brain_log_hold(bool lab, bool trace_file, bool record_file, bool order_file) noexcept {
    BrainLogHold held;
    if (!lab && !trace_file && !record_file && !order_file)
        return held;
    held.files = trace_file || record_file || order_file;
    held.lines = lab || trace_file;
    held.samples = record_file;
    held.orders = order_file;
    held.log_hooks = held.lines || held.samples;
    return held;
}

/// Prints the report's first line: the map, the seat count, the seed and
/// the ticks asked for.
///
/// @param out the report
/// @param map the map's name
/// @param seats the seat count
/// @param seed the seed the match played
/// @param ticks the ticks the command asked for
void write_brain_lab_heading(
    std::ostream& out, std::string_view map, std::size_t seats, uint32_t seed, uint64_t ticks
);

/// Prints one seat's brain, level, side and team.
///
/// A built-in seat prints `built-in` for its id and no version.
///
/// @param out the report
/// @param seat the seat number, from 1
/// @param id the brain's id, or empty for the built-in player
/// @param version the brain's version; ignored for the built-in player
/// @param level the level's id
/// @param side the seat's side
/// @param team the seat's team
void write_brain_lab_seat(
    std::ostream& out,
    int seat,
    std::string_view id,
    std::string_view version,
    std::string_view level,
    int32_t side,
    uint8_t team
);

/// Prints the tick the match stopped on, its winners and why.
///
/// @param out the report
/// @param tick the tick
/// @param result the result
void write_brain_lab_end(std::ostream& out, uint32_t tick, const BrainLabResult& result);

/// One seat's numbers at the end of a match.
struct BrainLabTotals {
    int64_t units{};
    int64_t built{};
    int64_t lost{};
    int64_t kills{};
    int64_t metal{};
    int64_t energy{};
    int64_t metal_produced{};
    int64_t energy_produced{};
    /// True when the seat had a brain, whose instructions are counted.
    bool has_instructions{};
    uint64_t instructions{};
};

/// Prints one seat's units, resources, instructions and status.
///
/// `status` is `playing`, `stopped-at` and its tick, or `built-in`.
///
/// @param out the report
/// @param seat the seat number, from 1
/// @param totals the seat's numbers
/// @param status the seat's status
void write_brain_lab_totals(
    std::ostream& out, int seat, const BrainLabTotals& totals, std::string_view status
);

/// Prints why a seat's brain stopped.
///
/// @param out the report
/// @param seat the seat number, from 1
/// @param reason the stop sentence
void write_brain_lab_stopped(std::ostream& out, int seat, std::string_view reason);

/// Prints why a seat's brain could not be seated, which stops the match
/// before it starts.
///
/// @param out the report
/// @param seat the seat number, from 1
/// @param id the brain's id, never a path
/// @param reason why it was not seated
void write_brain_lab_unseated(
    std::ostream& out, int seat, std::string_view id, std::string_view reason
);

/// Prints why the match could not start.
///
/// @param out the report
/// @param reason one sentence
void write_brain_lab_refused(std::ostream& out, std::string_view reason);

/// Prints the world digest as 16 lower-case hex digits.
///
/// @param out the report
/// @param digest the world digest
void write_brain_lab_digest(std::ostream& out, uint64_t digest);

/// One reload of a seat's brain in a Brain Lab match: from it on, the match
/// no longer repeats from its setup.
struct BrainLabReload {
    uint8_t seat{};  ///< the seat's engine player index, 0 to 9
    uint32_t tick{}; ///< the match's tick when the new code was seated, before the next ran

    /// Tells whether two are the same.
    ///
    /// @return true when both fields are
    bool operator==(const BrainLabReload&) const = default;
};

/// Prints one reload: `brain lab: reload seat 1 at tick 900: lab-keeper
/// 1.0, save stored 24 bytes`, and `, not seated: ` and the reason when the
/// new code was not seated.
///
/// @param out the report
/// @param seat the seat number, from 1
/// @param tick the tick it was reloaded at
/// @param id the brain's id
/// @param version the new code's version
/// @param saved what the running code's save gave: stored, omitted,
///     absent or failed
/// @param bytes the bytes start received
/// @param failure why the new code was not seated; empty when it was
void write_brain_lab_reload(
    std::ostream& out,
    int seat,
    uint32_t tick,
    std::string_view id,
    std::string_view version,
    std::string_view saved,
    std::size_t bytes,
    std::string_view failure
);

/// Prints that a match no longer repeats from its setup: `brain lab:
/// changed by a reload at tick 900; reloads 1@900 2@1200`, each reload as
/// its seat number and tick. Prints nothing for a match with no reload.
///
/// @param out the report
/// @param reloads the match's reloads, in the order they were made
void write_brain_lab_changed(std::ostream& out, std::span<const BrainLabReload> reloads);

} // namespace oa::app
