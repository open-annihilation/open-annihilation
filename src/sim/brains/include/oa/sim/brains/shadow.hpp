// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// A brain running beside the built-in player: both call logs, the comparison,
// and the set-up record a seat keeps.
#pragma once

#include <cstdint>
#include <span>

namespace oa::sim::match_runtime {
class Match;
struct SetUpRecord;
} // namespace oa::sim::match_runtime

namespace oa::sim::brains {

/// One line of a call log.
enum class LogKind : uint8_t {
    section,      ///< `section <name>`
    draw,         ///< `draw <bound> <value>`
    assign,       ///< `assign <slot> <squad>`
    move,         ///< `move <slot> <x> <y> <z> <queue>`
    patrol,       ///< `patrol <slot> <x> <y> <z> <queue>`
    attack,       ///< `attack <slot> <target>`
    build,        ///< `build <slot> <type> <x> <y> <z>`
    queue_order,  ///< `queue <slot> <type> <count>`
    on,           ///< `on <slot> <0|1>`
    attack_point, ///< `attack_point <slot> <x> <y> <z>`
    stance,       ///< `stance <slot> <move> <fire>`
    refused,      ///< `refused <name> <slot>`
    resync,       ///< `resync <state>`
    order,        ///< `order <slot> <name> <target> <x> <y> <z> <count> <extra> <queued>`
    target,       ///< `target <slot> <weapon> <unit>`, with unit 0 for none
    draws,        ///< `draws <count> <state>`, every draw of one section
    record        ///< `record <name> <slot> <digest>`, one part of a unit, or of the seat for 0
};

/// One recorded call. Coordinates are signed 16.16 integers.
struct LogEntry {
    LogKind kind{};
    /// Name of a section, a refused order, an order or a table. Empty otherwise.
    char name[16]{};
    uint16_t slot{};
    /// Squad, target or type, where the line has one. The unit an `order` or a
    /// `target` names.
    uint16_t extra{};
    int32_t x{};
    int32_t y{};
    int32_t z{};
    /// Factory count, or the standing move when `kind` is `stance`. The first
    /// number of an `order`, and how many `draws` there were.
    int32_t count{};
    uint32_t bound{};
    /// Value drawn, the second number of an `order`, or the digest of a `record`.
    uint32_t value{};
    /// Stream state before a draw, or the state a `resync` names.
    uint32_t state_before{};
    /// Stream state after a draw, or after the last of the `draws`.
    uint32_t state_after{};
    /// Queue flag, 0 or 1 for `on`, or the weapon of a `target`.
    uint8_t flag{};
    /// Standing fire when `kind` is `stance`.
    int32_t fire{};
};

/// A call log. It owns `items`. It cannot be copied or moved.
struct CallLog {
    LogEntry* items{};
    uint32_t count{};
    uint32_t capacity{};

    CallLog() = default;
    /// Frees `items`.
    ~CallLog();
    CallLog(const CallLog&) = delete;
    CallLog& operator=(const CallLog&) = delete;
    CallLog(CallLog&&) = delete;
    CallLog& operator=(CallLog&&) = delete;
};

/// Appends one entry, growing the buffer by doubling.
///
/// @param log the log
/// @param entry the entry
/// @return false when the buffer cannot grow
bool log_push(CallLog& log, const LogEntry& entry) noexcept;

/// Drops every entry. The buffer stays.
///
/// @param log the log
void log_clear(CallLog& log) noexcept;

/// Writes one call-log entry the way a shadow turn writes it.
///
/// The text includes the newline. `storage` needs 192 bytes.
///
/// @param entry the entry
/// @param storage where the line is written, including a terminating NUL
/// @param storage_size bytes `storage` can hold
/// @return the number of bytes written, not counting the NUL, or -1
int format_call_log_entry(const LogEntry& entry, char* storage, uint32_t storage_size) noexcept;

/// Writes `tick <t> seat <p> builtin` or `brain`, and a newline.
///
/// @param tick the tick
/// @param player the engine player index
/// @param brain true for a brain's log, false for the built-in player's
/// @param storage where the line is written, including a terminating NUL
/// @param storage_size bytes `storage` can hold
/// @return the number of bytes written, not counting the NUL, or -1
int format_tick_heading(
    uint32_t tick, uint8_t player, bool brain, char* storage, uint32_t storage_size
) noexcept;

/// Renders one tick of a call log, the heading and then each entry.
///
/// The caller frees the text with `delete[]`. A null return means the text
/// could not be stored.
///
/// @param log the entries; it is not changed
/// @param tick the tick
/// @param player the engine player index
/// @param brain true for a brain's log, false for the built-in player's
/// @return the text, or null
char* render_call_log(const CallLog& log, uint32_t tick, uint8_t player, bool brain) noexcept;

/// Where two logs of one tick first disagree.
struct TickDifference {
    /// True when a compared section disagrees.
    bool different{};
    /// The section name, or `schedule`. Empty when `different` is false.
    char section[16]{};
};

/// `start` in a section mask.
inline constexpr uint32_t shadow_bit_start = 1u << 0;
/// `schedule` in a section mask.
inline constexpr uint32_t shadow_bit_schedule = 1u << 1;
/// `sort` in a section mask.
inline constexpr uint32_t shadow_bit_sort = 1u << 2;
/// Every section a shadow can compare, including `start` and `schedule`.
inline constexpr uint32_t shadow_mask_all = (1u << 12) - 1u;

/// The bit of `taskN` for N in 1..9.
///
/// @param task the task, 1 to 9
/// @return the bit, or 0 when `task` is outside 1..9
[[nodiscard]] constexpr uint32_t shadow_bit_task(uint8_t task) noexcept {
    return task >= 1 && task <= 9 ? (1u << (2u + task)) : 0u;
}

/// The sections one game's player has, in the order of their mask bits.
///
/// `start` and `schedule` stand first in every game. The names must outlive
/// every call that takes them.
using SectionNames = std::span<const char* const>;

/// The sections of the built-in Total Annihilation player.
[[nodiscard]] SectionNames shadow_sections() noexcept;

/// Compares two logs of one tick.
///
/// `resync` lines are left out. Stance lines are compared on their own, and a
/// stance difference is named `sort`. A section whose bit is clear in
/// `mask` is left out.
///
/// @param builtin the built-in player's log
/// @param brain the brain's log
/// @param mask the sections to compare
/// @param names the sections the game's player has
/// @return the first difference, or none
[[nodiscard]] TickDifference compare_logs(
    const CallLog& builtin,
    const CallLog& brain,
    uint32_t mask,
    SectionNames names = shadow_sections()
) noexcept;

/// Parses a comma-separated section list.
///
/// Empty or null means every section. A token that is not one of `names` is
/// ignored.
///
/// @param list the list, or null
/// @param names the sections the game's player has
/// @return the mask
[[nodiscard]] uint32_t
shadow_section_mask(const char* list, SectionNames names = shadow_sections()) noexcept;

/// The name of a built-in section.
///
/// @param section `section_sort`, a squad index, or `section_start`
/// @return `sort`, `taskN`, `start`, or `section`
[[nodiscard]] const char* shadow_section_name(uint8_t section) noexcept;

/// Whether the brain's set-up draws matched the record.
enum class ShadowStart : uint8_t {
    not_compared, ///< `start` was left out of the section list
    same,         ///< the draws match
    differs       ///< a bound, a value or the count disagrees
};

/// What a brain's turns have cost so far.
struct TurnCosts {
    /// Turns that ran.
    uint32_t turns{};
    /// The most instructions one turn ran, and its tick.
    uint64_t most_instructions{};
    uint32_t most_tick{};
    /// The least the instruction bank held after a turn, and the most it holds.
    uint64_t lowest_bank{};
    uint64_t bank_limit{};
    /// The longest turn on this computer.
    uint32_t longest_microseconds{};
};

/// What one shadowed seat has to report. Pointers address the seat's memory.
struct ShadowReport {
    ShadowStart start{ShadowStart::not_compared};
    /// Ticks whose logs were compared.
    uint32_t ticks{};
    /// Ticks that disagreed, including the first.
    uint32_t differ_count{};
    /// The first disagreeing tick. Meaningful when `differ_count` is not 0.
    uint32_t first_tick{};
    /// The first disagreeing section.
    char section[16]{};
    bool stopped{};
    uint32_t stopped_tick{};
    /// The stop message. Empty when the seat has not stopped.
    const char* message{};
    /// Rendered set-up logs. Null until the seat has a record.
    const char* start_builtin{};
    const char* start_brain{};
    /// The first disagreeing tick and the two before it, oldest first.
    const char* tick_builtin[3]{};
    const char* tick_brain[3]{};
    uint32_t tick_numbers[3]{};
    /// How many of `tick_builtin` are filled.
    uint8_t tick_files{};
    /// What the brain's turns cost. No turns when the game does not measure.
    TurnCosts costs{};
};

/// The two logs of a tick as text. It owns both.
struct TickText {
    uint32_t tick{};
    char* builtin{};
    char* brain{};
};

/// How many ticks of text a shadow keeps: the first that differs and the two
/// before it.
inline constexpr uint8_t shadow_kept_ticks = 3;

/// The ticks of one shadowed seat: both logs of the tick being played, and
/// what the comparison has found so far. It cannot be copied or moved.
struct ShadowTicks {
    CallLog builtin_log{};
    CallLog brain_log{};
    uint32_t mask{shadow_mask_all};
    SectionNames names{shadow_sections()};
    uint32_t ticks{};
    uint32_t differ_count{};
    uint32_t first_tick{};
    /// The first disagreeing section, or empty.
    char section[16]{};
    /// Nothing more is kept once a tick has differed.
    bool frozen{};
    TickText ring[shadow_kept_ticks]{};
    uint8_t ring_count{};
    TickText frozen_ticks[shadow_kept_ticks]{};
    uint8_t frozen_count{};

    ShadowTicks() = default;
    /// Frees every text.
    ~ShadowTicks();
    ShadowTicks(const ShadowTicks&) = delete;
    ShadowTicks& operator=(const ShadowTicks&) = delete;
    ShadowTicks(ShadowTicks&&) = delete;
    ShadowTicks& operator=(ShadowTicks&&) = delete;
};

/// Compares the two logs of the tick that has just been played.
///
/// @param[in,out] ticks the seat's ticks
/// @param tick the tick
/// @param player the seat
void shadow_compare_tick(ShadowTicks& ticks, uint32_t tick, uint8_t player) noexcept;

/// Fills in the tick part of a report. The report points at the texts in
/// `ticks`.
///
/// @param ticks the seat's ticks
/// @param[in,out] report the report
void shadow_report_ticks(const ShadowTicks& ticks, ShadowReport& report) noexcept;

/// Whether a shadow is seated for one player.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return true when that seat is a shadow
[[nodiscard]] bool brain_is_shadow(const match_runtime::Match& match, uint8_t player) noexcept;

/// The set-up record of a seated brain.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the record, or null when that seat has none yet
[[nodiscard]] const match_runtime::SetUpRecord*
seat_setup_record(const match_runtime::Match& match, uint8_t player) noexcept;

/// The shadow report for one seat.
///
/// @param match the match
/// @param player player index, 0 to 9
/// @return the report, or null when that seat is not a shadow
[[nodiscard]] const ShadowReport*
shadow_report(const match_runtime::Match& match, uint8_t player) noexcept;

/// Plays the built-in turn and, until the brain stops, the brain's turn.
///
/// @param context the seat
/// @param match the match
/// @param player player index
/// @return true, so the match does not play the built-in turn again
bool shadow_play(void* context, match_runtime::Match& match, uint8_t player);

/// Keeps the set-up record and then calls the brain's `start`.
///
/// @param context the seat
/// @param match the match
/// @param player player index
/// @param record the set-up draws
void shadow_set_up(
    void* context,
    match_runtime::Match& match,
    uint8_t player,
    const match_runtime::SetUpRecord& record
);

/// Keeps the set-up record for a brain that plays the seat.
///
/// @param context the seat
/// @param match the match
/// @param player player index
/// @param record the set-up draws
void playing_set_up(
    void* context,
    match_runtime::Match& match,
    uint8_t player,
    const match_runtime::SetUpRecord& record
);

} // namespace oa::sim::brains
