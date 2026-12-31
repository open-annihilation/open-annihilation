// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// One computer seat played by a brain. The app reads the package and hands
// its bytes here. The seat copies them, opens a sandbox, and calls fits and
// start before the match's first tick.
#pragma once

#include "oa/base/sha256.hpp"
#include "oa/data/brain_facts.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/seat_hooks.hpp"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

struct lua_State;

namespace oa::sim::match_runtime {
class Match;

} // namespace oa::sim::match_runtime

namespace oa::sim::brains {

/// Most bytes of a brain id, not counting the terminating NUL.
inline constexpr std::size_t id_bytes = 64;
/// Most bytes of a brain's name, not counting the terminating NUL.
inline constexpr std::size_t name_bytes = 128;
/// Most bytes of a version, not counting the terminating NUL.
inline constexpr std::size_t version_bytes = 32;

/// The interface a brain sees until it asks for another.
///
/// Metal and energy are fields of `me`. `me.resources` is nil.
inline constexpr uint8_t interface_version_fields = 1;
/// The interface that reports each resource by name.
///
/// `me.resources` is the game's resources. The metal and energy fields of
/// `me` are nil.
inline constexpr uint8_t interface_version_list = 2;
/// The newest interface this build speaks.
inline constexpr uint8_t interface_version_newest = interface_version_list;
/// Most bytes of a level id, not counting the terminating NUL.
inline constexpr std::size_t level_bytes = 64;
/// Most bytes of every network in one brain, taken together.
inline constexpr std::size_t network_bytes_limit = std::size_t{64} << 20;

/// One file of a package, already read. The view need only last for the call
/// that receives it.
struct PackageFile {
    /// Package path, with `/` separators, matched byte for byte.
    std::string_view path{};
    /// The file's bytes.
    std::span<const uint8_t> bytes{};
};

/// One network the manifest names. The views need only last for the call.
struct NetworkFile {
    /// The name a script will ask for.
    std::string_view id{};
    /// Package path of the network file, such as `nets/scout.oann`.
    std::string_view path{};
    /// The digest the manifest states for `path`.
    base::sha256::Digest sha256{};
};

/// How one option is stored.
enum class OptionKind : uint8_t {
    toggle, ///< on or off
    number, ///< a number
    choice, ///< one of a fixed list
};

/// One option value handed to a seat.
///
/// A choice's value is `text`, or `number` when `text` is empty. A number
/// option uses `number`. A toggle uses `toggle`.
struct OptionValue {
    /// The option's id.
    std::string_view id{};
    /// Which kind of value this is.
    OptionKind kind{};
    /// A toggle's value.
    bool toggle{};
    /// A number's value, or a numeric choice's value when `text` is empty.
    double number{};
    /// A choice's text. Empty when the choice's value is `number`.
    std::string_view text{};
};

/// What the app asks a seat to load.
///
/// Every view need only last for the `seat_brain` call. `bank` is for tests
/// and tools: the app always passes the defaults.
struct SeatSpec {
    /// Engine player index, 0 to 9.
    uint8_t player{};
    /// The brain's id.
    std::string_view id{};
    /// The name players see.
    std::string_view name{};
    /// The brain's version.
    std::string_view version{};
    /// Package path of the entry script.
    std::string_view entry{};
    /// The chosen level's id.
    std::string_view level{};
    /// 0, MEDIUM or HARD.
    int32_t difficulty{};
    /// The manifest's full-awareness flag. Later tickets read it.
    bool full_awareness{};
    /// The option values, in the manifest's order.
    std::span<const OptionValue> options{};
    /// Every file of the package.
    std::span<const PackageFile> files{};
    /// The networks the manifest names.
    std::span<const NetworkFile> networks{};
    /// Saved state from an earlier game, as plain-data bytes.
    ///
    /// Empty is no state: `start` receives nil. The bytes need only last for
    /// `seat_brain`. Damaged bytes fail seating.
    std::span<const uint8_t> saved{};
    /// Replaces the Classic fingerprint baked into this build, for this load.
    /// Tests set it. The app never sets it. Empty uses the baked-in value.
    std::string_view classic_fingerprint_for_tests{};
    /// Gives a seat whose files are not Classic's Classic's calls all the
    /// same: `brain.shared_random`, `brain.setup_random` and the direct
    /// stance write. The first use of each prints a line saying it is
    /// Classic's alone. Brain Lab sets it for its Workbench copy of Classic,
    /// changed, in a match only this machine plays, and Kingdoms for a brain
    /// in shadow, whose draws are put back. Nothing else sets it.
    bool classic_calls{};
    /// Per-tick bank. The default is the brain profile's bank.
    oa::data::script_host::Bank bank{
        oa::data::script_host::default_tick_allowance,
        oa::data::script_host::default_bank_ticks,
        oa::data::script_host::default_call_time_limit
    };
    /// When true, the brain runs beside the built-in player. Its orders,
    /// squad changes and standing-bit writes are recorded and not applied.
    /// `fits` and `start` wait for the set-up record, and no difficulty is noted.
    bool shadow{};
    /// Sections to compare, comma-separated. Empty compares every section.
    /// The view need only last for `seat_brain`.
    std::string_view shadow_sections{};
};

/// What seating a brain came to.
enum class SeatResult : uint8_t {
    seated,       ///< fits and start ran, and the seat's hooks are installed
    refused,      ///< the seat or the package was not one a brain may take
    failed,       ///< the script failed; `error` says how
    does_not_fit, ///< fits returned a reason, and the seat was not taken
};

/// The outcome of seating one brain.
struct SeatOutcome {
    /// What seating came to.
    SeatResult result{};
    /// The script error, when `result` is `failed` from the script.
    oa::data::script_host::ScriptError error{};
    /// A refusal's sentence, or the text fits returned, cut to 255 bytes.
    /// Empty when the failure is `error` alone.
    std::array<char, 256> reason{};
    /// Instructions the load phase used. 0 when load did not run. The count
    /// steps by 1,000, so a short phase can report 0.
    uint64_t load_instructions{};
    /// Instructions `fits` used. 0 when `fits` did not run.
    uint64_t fits_instructions{};
    /// Instructions `start` used. 0 when `start` did not run.
    uint64_t start_instructions{};
    /// True when the load phase was entered. A short load can still leave
    /// `load_instructions` at 0.
    bool load_ran{};
    /// True when `fits` was called. A short call can still leave
    /// `fits_instructions` at 0.
    bool fits_ran{};
    /// True when `start` was called. A short call can still leave
    /// `start_instructions` at 0.
    bool start_ran{};
};

/// Loads one brain for one computer seat and calls fits and start.
///
/// On success the seat's hooks are installed and its play skips the built-in
/// order tick. On any failure the sandbox is closed, the seat is removed and
/// no hooks are installed. No script runs before every network's digest has
/// been checked.
///
/// @param match the match; the brains' state is kept on it
/// @param spec the package, the level and the options
/// @return seated, refused, failed or does not fit
[[nodiscard]] SeatOutcome seat_brain(match_runtime::Match& match, const SeatSpec& spec);

/// Tells whether a brain is seated for one player.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return true when that seat's hooks are a seated brain's
[[nodiscard]] bool brain_seated(const match_runtime::Match& match, uint8_t player) noexcept;

/// Seats a replay seat: a read-only copy of a brain beside one recorded player of
/// a recording being played back.
///
/// The player must be in the game and mirrored, and it stays mirrored. The
/// brain is loaded and its `fits` and `start` run as seat_brain runs them
/// for a computer seat, with `me` as that player. The match watches the
/// player (Match::watch_player) from before the load, under the visibility
/// rules Match::set_watch_rules gave it, a recording's own: each tick the
/// brain's turn runs at the player's controller point on the same
/// allowance and bank as a computer seat's, and every read answers as it
/// would for a computer seat in that slot of a match played under those
/// rules, though the game shows its viewer the whole map. Nothing the brain
/// does reaches the match: every order returns
/// false and counts `replay`, `me:assign` returns false, `brain.say` sends
/// nothing, and it has no `brain.shared_random` or `brain.setup_random`,
/// whatever its files. Its own random stream is seeded as a computer seat's
/// is. No difficulty is noted. A turn that fails or spends its bank hands
/// the seat back as any seat's does: `ReportHooks::stopped` is called once,
/// the watch ends and the recording plays on. On any failure here nothing
/// is seated and the player is not watched.
///
/// @param match the match playing the recording
/// @param spec the package, the level and the options; `shadow`,
///     `shadow_sections` and `saved` are not read
/// @return seated, refused, failed or does not fit
[[nodiscard]] SeatOutcome seat_replay_brain(match_runtime::Match& match, const SeatSpec& spec);

/// Tells whether a replay seat watches one recorded player.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return true while seat_replay_brain's seat plays that player's turn
[[nodiscard]] bool replay_brain_seated(const match_runtime::Match& match, uint8_t player) noexcept;

/// Returns the sandbox of a seated brain.
///
/// For tests and tools. The pointer lasts until the seat is removed or the
/// match ends.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the sandbox, or null without a seated brain
[[nodiscard]] oa::data::script_host::Sandbox*
seat_sandbox(match_runtime::Match& match, uint8_t player) noexcept;

/// What asking a seated brain for its state came to.
enum class SaveOutcome : uint8_t {
    absent,  ///< no seated brain, or its table has no save function
    stored,  ///< plain data was handed to the caller
    omitted, ///< the return was not plain data, had no values, or passed 1 MiB
    failed,  ///< save raised or spent its allowance; the seat was handed back
};

/// Where a saved state is handed.
///
/// `accept` is called only after `save` returns and the bytes are plain data,
/// and only when those bytes are not empty. The span lasts for the call.
/// A null `accept` still counts as stored.
struct SaveHooks {
    /// Pointer passed to `accept`. May be null.
    void* context{};
    /// The state's bytes. Null skips the hand-off.
    void (*accept)(void* context, std::span<const uint8_t> bytes){};
};

/// Runs a seated brain's `save` and encodes the value it returns.
///
/// The call runs under a fresh phase allowance. A brain with no `save`
/// function leaves the seat as it is and returns `absent`. A return that is
/// not plain data, that has no values, or that would pass 1 MiB is left out
/// and the brain stays seated. A raise or a spent allowance hands the seat
/// back, as any other hook's failure does, and returns `failed`. The bytes
/// are accepted only after the call returns.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @param hooks where the bytes go; `accept` may be null
/// @return absent, stored, omitted or failed
[[nodiscard]] SaveOutcome
save_brain_state(match_runtime::Match& match, uint8_t player, SaveHooks hooks);

/// What reading a seated brain's report came to.
enum class ReportOutcome : uint8_t {
    written, ///< `report` returned; `length` is the text copied, and may be 0
    absent,  ///< no seated brain, or its table has no report function
    failed,  ///< report raised or spent its allowance; the seat was handed back
};

/// The text `report` returned, copied into the caller's buffer.
struct ReportResult {
    /// What the call came to.
    ReportOutcome outcome{};
    /// Bytes copied into the buffer. At most 64 KiB, and at most the buffer's size.
    std::size_t length{};
};

/// Runs a seated brain's `report` and copies the text it returns.
///
/// The call runs under a fresh phase allowance, in that seat's sandbox.
/// A brain with no `report` function leaves the seat as it is and returns
/// `absent`. A return that is not a string, including nil, is empty text
/// and `written`. A string is copied up to 64 KiB and the buffer's size.
/// A raise or a spent allowance hands the seat back, as any other hook's
/// failure does, and returns `failed`. A shadow seat is left alone.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @param out where the text is copied; the call writes no terminating NUL
/// @return written, absent or failed, and how many bytes were copied
[[nodiscard]] ReportResult
brain_report(match_runtime::Match& match, uint8_t player, std::span<char> out);

/// What calling a seated brain's `start` again came to.
enum class RestartOutcome : uint8_t {
    restarted, ///< the profile was refreshed, and start ran or the brain has none
    absent,    ///< no seated brain
    failed,    ///< save or start raised or spent its allowance; the seat was handed back
};

/// Calls a seated brain's `start` again with the reloaded profile.
///
/// The profile text is read from the match's computer players and stored in
/// `game.ai_profile` first. `save` then runs, when the brain has one, and
/// its plain data is the third argument of `start`, or nil when it has no
/// `save` or the return is not plain data. Each of those calls uses a fresh
/// phase allowance in the same sandbox. A brain with no `start` stays seated
/// and returns `restarted`. A raise or a spent allowance hands the seat
/// back and returns `failed`. A shadow seat is left alone.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return restarted, absent or failed
[[nodiscard]] RestartOutcome restart_brain(match_runtime::Match& match, uint8_t player);

/// What reloading a seat's brain came to.
struct ReloadOutcome {
    /// What the running code's `save` gave: stored, omitted, absent (no
    /// running brain, or no `save` function), or failed, which handed the
    /// old seat back before it was closed.
    SaveOutcome saved{SaveOutcome::absent};
    /// The bytes `start` received as `saved`; 0 when it received nil.
    std::size_t saved_bytes{};
    /// How seating the new code went.
    SeatOutcome seated{};
};

/// Seats new code in a computer seat of a running match, between two
/// ticks, as Brain Lab's reload does.
///
/// A running brain's `save` is called first, under a fresh phase
/// allowance. Its seat is then closed, and the new code is seated as
/// seat_brain seats it, with what `save` returned as `start`'s `saved`:
/// nil when the brain had stopped, has no `save`, or returned no plain
/// data. The new seat keeps the old one's orders and refusals over the
/// match, its set-up record and whether it was made after the built-in
/// player's set-up. Its timers, its own random stream and the events not
/// yet delivered start again, as a saved game's do. The load's `fits` and
/// `start` are logged at the match's tick. A seat with no brain is seated
/// the same way, with nil. When the new code is not seated, the built-in
/// player plays the seat, as for any seat that could not be seated. A
/// shadow seat and a replay seat are refused.
///
/// @param match the match
/// @param spec the new code, its level and its options; `player` names
///     the seat, and `saved` is not read
/// @return what save and the seating came to
[[nodiscard]] ReloadOutcome reload_brain(match_runtime::Match& match, const SeatSpec& spec);

/// Returns how many instructions one player's brain calls have used.
///
/// The total covers the load, fits, start and every tick that ran, including
/// a call that failed. It stays after the seat is handed back. Zero when
/// `player` is outside 0 to 9, the match has no brains state, or that player
/// never had a brain.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the instruction total
[[nodiscard]] uint64_t
seat_instructions(const match_runtime::Match& match, uint8_t player) noexcept;

/// What a seated brain owes and what that did to its turns.
///
/// A turn past its real-time limit or past its bank is owed, up to
/// `call_overrun_budgets` times the budget, and is cut short past that.
/// At `rest_debt_budgets` of either debt the brain's turns are skipped
/// until it owes no more than `resume_debt_budgets`.
struct SeatDebt {
    /// Instructions owed.
    uint64_t instructions{};
    /// Real time owed.
    std::chrono::microseconds time{};
    /// True while the brain's turns are skipped.
    bool resting{};
    /// Turns cut short since the seat was made.
    uint32_t cut_turns{};
    /// Turns skipped since the seat was made.
    uint32_t rested_turns{};
};

/// Returns what a seated brain owes.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the debts and counts; all zero without a seated brain
[[nodiscard]] SeatDebt seat_debt(const match_runtime::Match& match, uint8_t player) noexcept;

/// A seated brain's orders over the match: those given, and those refused
/// by reason, as `brain.order_counts("match")` reads them.
struct SeatOrders {
    uint64_t given{};         ///< orders the match took
    uint64_t not_own{};       ///< refused: the unit is not the seat's
    uint64_t dead{};          ///< refused: the unit is dead
    uint64_t not_seen{};      ///< refused: the target is one the seat has not seen
    uint64_t not_buildable{}; ///< refused: the unit cannot build the type
    uint64_t over_limit{};    ///< refused: the turn's order limit was reached
    uint64_t by_engine{};     ///< refused by the match
    uint64_t replay{};        ///< refused: the seat is a replay seat during playback
};

/// Returns a seated brain's orders over the match, for tools such as Brain
/// Lab. It only reads the seat.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the counts; all zero without a seated brain there
[[nodiscard]] SeatOrders seat_orders(const match_runtime::Match& match, uint8_t player) noexcept;

/// Stores the facts every brain seated afterwards reads as `game`.
///
/// A seat made before any facts were stored reads a default game: base
/// `totala`, the base mod and no mutator. The facts are copied into the
/// match's brains state, so later seats keep a stable address. Taken by
/// value. A failure to store the state leaves the match unchanged.
///
/// @param match the match
/// @param facts the facts, owned by the caller until this returns
void set_match_game_facts(match_runtime::Match& match, oa::data::brain_facts::GameFacts facts);

/// Writes the match's start rule, map starts and player indices into facts
/// the match already stores, and fills `game.starts` on seats already open.
///
/// Does nothing when the match has no brains state, and does not create
/// one. A seat opened later reads the updated facts as `game` is built.
/// `player_start` is each player's zero-based index, or -1 when that player
/// was not given a start.
///
/// @param match the match
/// @param rule fixed, random, or unknown when the players are not placed
/// @param starts the schema's start positions, in StartPos order
/// @param player_start one index per player, -1 when none was given
void publish_match_starts(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, most_players>& player_start
);

/// Notes that playback put `slot` in the world already complete, or clears that note.
///
/// A replay seat reads a noted unit whose build remainder is still exactly 1
/// as finished. The unit's own remainder is left as playback set it, and a
/// live seat reads that remainder. A full record of the slot clears the note.
/// Does nothing when the match has no brains state. A later note of the same
/// slot replaces the earlier one. The table is sized once from the unit table.
///
/// @param match the match
/// @param slot the unit's slot
/// @param complete true when this create was already a finished unit
void note_replay_birth(match_runtime::Match& match, uint16_t slot, bool complete);

/// Gives a recorded player the map start nearest where its commander was created.
///
/// `x` and `z` are the creation position, 16.16 fixed. Under `random` the
/// player's start fields stay empty until this runs. A second note for the
/// same player does nothing, so a later commander does not move the start.
/// Under `fixed` a start may already be published from the recording's
/// opening creates. The first commander on a different start replaces that
/// one, and the player is counted once by `replay_start_disagreements`.
/// Does nothing when the match
/// has no brains state, when no replay start list has been published, or
/// when that list is empty. A live match never publishes that list, so a
/// commander created there does not write a start. The recording's stored
/// start index is not read: a playback leaves it at 0.
///
/// @param match the match
/// @param player the recorded player
/// @param x creation position across, 16.16 fixed
/// @param z creation position down, 16.16 fixed
void note_replay_commander_start(match_runtime::Match& match, uint8_t player, int32_t x, int32_t z);

/// How many fixed starts a commander's creation did not stand on.
///
/// Each player is counted once, the first time its commander is created on a
/// different map start from the one published before `start`. That note also
/// stores the commander's start. Zero when the match has no brains state.
///
/// @param match the match
/// @return the count
[[nodiscard]] uint32_t replay_start_disagreements(const match_runtime::Match& match) noexcept;

/// Whether playback noted `slot` as created already complete.
///
/// A replay seat reads that spawn remainder as finished. A live seat ignores
/// the note.
///
/// @param match the match
/// @param slot the unit's slot
/// @return true when the note is set
[[nodiscard]] bool
replay_slot_born_complete(const match_runtime::Match& match, uint16_t slot) noexcept;

/// Publishes a replay seat's map start list once.
///
/// `rule` is `fixed` when the recording's host block has fixed locations, and
/// `random` otherwise. Under `random` each seat sees only its own start, and
/// only after `note_replay_commander_start`; `dealt` is ignored. Under
/// `fixed`, `dealt` is each recorded player's start taken from the recording,
/// and every seat can read those from `start`. An index below zero stays
/// empty until a commander create notes it. A second call leaves a list
/// already published, and the
/// starts noted since, as they are. A call that does not publish does not
/// mark the match as a replay start list.
///
/// @param match the match
/// @param rule fixed or random, from the host block
/// @param starts the schema's start positions, in StartPos order
/// @param dealt one index per player under fixed starts, -1 when none was dealt
void publish_replay_start_list(
    match_runtime::Match& match,
    oa::data::brain_facts::StartRule rule,
    std::span<const oa::data::brain_facts::MapStart> starts,
    const std::array<int16_t, most_players>& dealt
);

/// Where a seat reports printed lines, a turn cut short, a rest and a stop.
///
/// The simulation calls these during a turn. It writes no file and posts no
/// message. None of them may throw. A null function is skipped.
struct ReportHooks {
    /// Pointer passed to every function. May be null.
    void* context{};
    /// One printed line, oldest first. The view lasts for the call.
    void (*printed)(void* context, uint8_t player, uint32_t tick, std::string_view line){};
    /// Called once when a seated turn fails. The error lasts for the call.
    void (*stopped)(
        void* context,
        uint8_t player,
        uint32_t tick,
        const oa::data::script_host::ScriptError& error
    ){};
    /// Called when a turn ran past its overrun and was cut short. The brain
    /// plays on. The error says which limit; it lasts for the call.
    void (*cut)(
        void* context,
        uint8_t player,
        uint32_t tick,
        const oa::data::script_host::ScriptError& error
    ){};
    /// Called with true on the first turn a brain's bank rests, so the turn
    /// is skipped, and with false on the first turn made again.
    void (*resting)(void* context, uint8_t player, uint32_t tick, bool resting){};
};

/// Stores the hooks later seats report through.
///
/// The hooks are kept on the match, including before any brain is seated.
/// A failure to store the state leaves the match unchanged.
///
/// @param match the match
/// @param hooks the hooks; empty functions report nothing
void set_report_hooks(match_runtime::Match& match, ReportHooks hooks) noexcept;

/// Where a tool seat's printed lines go. Null forgets them.
struct PrintHooks {
    /// Passed to `printed`. May be null.
    void* context{};
    /// One printed line, oldest first. The view lasts for the call.
    void (*printed)(void* context, uint8_t player, uint32_t tick, std::string_view line){};
};

/// The game keeps the hook context and the published spans alive for the seat.
struct ToolSeatSpec {
    /// Package views are copied at open.
    SeatSpec spec{};
    SeatHooks hooks{unanswered_seat_hooks(nullptr, "a tool seat")};
    /// A host whose callbacks need the address of the finished seat.
    void (*bind)(struct Seat&, void*){};
    void* binding{};
    /// Facts `game` is built from. Copied into the seat.
    oa::data::brain_facts::GameFacts facts{};
    /// The shared stream just before the seat's first set-up draw, for a game
    /// that keeps no record of the draws. `brain.setup_random` then draws
    /// them again.
    std::optional<uint32_t> setup_stream{};
    /// Where the seat's brain log and samples go. Empty hooks collect
    /// nothing, and the seat then plays as it does with no log at all. The
    /// caller writes the file's first line itself.
    LogHooks log{};
    /// Where the lines the brain prints go. Null leaves them in the sandbox.
    PrintHooks prints{};
    /// The tick `fits` and `start` are logged at.
    uint32_t opening_tick{};
    /// The seat this one takes over from, when new code replaces running
    /// code: its count of orders goes on, and `brain.setup_random` draws
    /// what it drew. Null for a seat of its own. Read only while opening.
    const class ToolSeat* replaces{};
};

/// How one turn of a tool seat ended.
enum class ToolTurn : uint8_t {
    /// The turn ran to its end.
    played,
    /// The turn ran past its overrun and was cut short. The brain plays on
    /// from its next turn, and owes what it ran past its budget.
    cut,
    /// The brain owes too much: the turn was skipped, and paid some of it back.
    rested,
    /// The turn or an earlier phase failed, or the turns hung. The seat plays
    /// no more.
    failed,
};

/// One brain seated with no match: a Kingdoms seat, a test's or a tool's.
///
/// `open` loads the package, runs fits and start, and keeps the sandbox.
/// It does not take a player slot and it does not note a difficulty. `tick`
/// calls `hooks.onTick` under the per-tick bank. Destroying the seat closes
/// the sandbox.
class ToolSeat {
  public:

    /// An empty seat. `open` makes one that holds a brain.
    ///
    /// Defined beside the seat's body, so another game can keep an empty
    /// seat without seeing that body.
    ToolSeat();
    ToolSeat(const ToolSeat&) = delete;
    ToolSeat& operator=(const ToolSeat&) = delete;
    /// Moves the brain and leaves `other` empty.
    ToolSeat(ToolSeat&& other) noexcept;
    /// Moves the brain and leaves `other` empty.
    ToolSeat& operator=(ToolSeat&& other) noexcept;
    /// Closes the sandbox.
    ~ToolSeat();

    /// Loads `spec` and runs fits and start.
    ///
    /// On failure no seat is returned and `error` says why. A refusal uses
    /// `ErrorKind::runtime` and the refusal's sentence. A script failure
    /// copies the script error.
    ///
    /// @param spec the package and the world it plays
    /// @param[out] error set when no seat is returned
    /// @return the seat, or no value when it could not be seated
    [[nodiscard]] static std::optional<ToolSeat>
    open(const ToolSeatSpec& spec, oa::data::script_host::ScriptError& error);

    /// Runs `hooks.onTick` for `tick`.
    ///
    /// The world's tick is set to `tick` first, so `me.tick` matches the
    /// argument. A seat with no `onTick` runs nothing and counts as played.
    /// The bank is refilled first. While it rests the turn is skipped, as a
    /// match seat's is.
    ///
    /// @param tick the turn, the same value `onTick` receives
    /// @param[out] error set when the turn was cut short or failed
    /// @return how the turn ended
    [[nodiscard]] ToolTurn tick(uint32_t tick, oa::data::script_host::ScriptError& error);

    /// Whether this package matched the Classic fingerprint.
    ///
    /// The bit is the one `note_classic` sets. A match seat reads it through
    /// `seat_is_classic`.
    ///
    /// @return true when the seated package is Classic
    [[nodiscard]] bool classic() const noexcept;

    /// What seating came to. A moved-from seat reads an empty outcome.
    ///
    /// @return the outcome of `open`
    [[nodiscard]] const SeatOutcome& outcome() const noexcept;

    /// Asks the brain for the plain data it wants kept.
    ///
    /// @param hooks takes the bytes, when there are any
    /// @param[out] error set when the call failed; the seat then plays no more
    /// @return what came of it; `absent` for an empty seat
    [[nodiscard]] SaveOutcome
    save(const SaveHooks& hooks, oa::data::script_host::ScriptError& error);

    /// The orders given and refused since the seat was made.
    ///
    /// @return the counts; all zero for an empty seat
    [[nodiscard]] SeatOrders orders() const noexcept;

    /// What the brain owes, and the turns that were cut short or skipped.
    ///
    /// @return the debts and counts; all zero for an empty seat
    [[nodiscard]] SeatDebt debt() const noexcept;

    /// The sandbox, until the seat is destroyed or moved from.
    ///
    /// @return the sandbox, or null when the seat is empty
    [[nodiscard]] oa::data::script_host::Sandbox* sandbox() noexcept;

    /// Runs `work` with the seat table `hooks.seat` at the top of the stack.
    ///
    /// The stack is restored when `work` returns. `work` stores what it
    /// reads in `context`.
    ///
    /// @param context pointer passed to `work`; may be null
    /// @param work the call to make; null does nothing and succeeds
    /// @param[out] error set when the call returns false
    /// @return false when this phase or an earlier one failed
    [[nodiscard]] bool with_seat(
        void* context,
        void (*work)(void* context, lua_State* state),
        oa::data::script_host::ScriptError& error
    );

    /// Runs `work` on the sandbox, the way `Sandbox::run_host` does.
    ///
    /// @param phase name recorded on an error
    /// @param context pointer passed to `work`; may be null
    /// @param work the call to make; null does nothing and succeeds
    /// @param[out] error set when the call returns false
    /// @return false when this phase or an earlier one failed
    [[nodiscard]] bool host(
        std::string_view phase,
        void* context,
        void (*work)(void* context, lua_State* state),
        oa::data::script_host::ScriptError& error
    );

  private:

    struct Body;
    std::unique_ptr<Body> body{};
};

} // namespace oa::sim::brains
