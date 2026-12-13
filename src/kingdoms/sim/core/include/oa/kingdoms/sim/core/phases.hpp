// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Phase samples, the cycle total, and seat alliances.
#pragma once

#include "oa/kingdoms/core/game.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace oa::kingdoms::sim::core::phases {

/// Routines of this unit that have no body yet.
inline constexpr std::array<std::string_view, 0> phases_not_implemented = {};

/// Rows of stored phase samples.
inline constexpr int32_t phase_history_rows = 20;

/// Samples in one history row. The last column is the share of the sum.
inline constexpr int32_t phase_row_samples = 44;

#pragma pack(push, 1)

/// How many weights a draw reads, and the total they are scaled by.
///
/// The total is a floating-point scale, not a count of weights. The weights
/// are a separate list the caller owns.
struct WeightPick {
    int32_t count{};
    float total{};
};

static_assert(sizeof(WeightPick) == 8);
static_assert(offsetof(WeightPick, total) == 4);

/// Six cycle totals held beside the match.
///
/// The first three are the totals kept when the sample index lands on 0.
/// The last three are the live totals. A roll copies the live totals onto
/// the kept totals from last to first, then clears the live totals. Other
/// steps add into the live totals; this group only copies and clears them.
struct CycleSnapshots {
    uint64_t kept[3]{};
    uint64_t live[3]{};
};

static_assert(sizeof(CycleSnapshots) == 48);
static_assert(offsetof(CycleSnapshots, live) == 24);

/// Phase clock carried with the match's phase timer.
///
/// The cycle total, the stamp, and the sum are 64-bit values, low half then
/// high half. Forty-three published samples follow the sum. Twenty rows of
/// forty-four samples follow those. Forty-three accumulators follow the rows,
/// then the calibration word, the sampling word, the phase marks, the gap
/// word, the sample count, the sample index, and forty-three held words.
/// A held word that is not zero keeps that slot's accumulator from growing.
struct PhaseClock {
    uint32_t cycles_lo{};
    uint32_t cycles_hi{};
    uint32_t stamp_lo{};
    uint32_t stamp_hi{};
    uint32_t sum_lo{};
    uint32_t sum_hi{};
    KingdomsPhaseSample published[OA_KINGDOMS_PHASE_SLOT_COUNT]{};
    KingdomsPhaseSample history[phase_history_rows][phase_row_samples]{};
    KingdomsPhaseSample accum[OA_KINGDOMS_PHASE_SLOT_COUNT]{};
    uint32_t calibrated{};
    uint32_t sampling{};
    uint32_t phase_marks{};
    uint32_t gap{};
    int32_t sample_count{};
    int32_t sample_index{};
    uint32_t held[OA_KINGDOMS_PHASE_SLOT_COUNT]{};
};

static_assert(sizeof(PhaseClock) == sizeof(KingdomsPhaseTimer));
static_assert(offsetof(PhaseClock, stamp_lo) == offsetof(KingdomsPhaseTimer, sample_lo));
static_assert(offsetof(PhaseClock, stamp_hi) == offsetof(KingdomsPhaseTimer, sample_hi));
static_assert(offsetof(PhaseClock, sum_lo) == offsetof(KingdomsPhaseTimer, block_after_sample));
static_assert(
    offsetof(PhaseClock, published) ==
    offsetof(KingdomsPhaseTimer, block_after_sample) + sizeof(uint32_t) * 2
);
static_assert(
    offsetof(PhaseClock, history) + sizeof(PhaseClock::history) == offsetof(PhaseClock, accum)
);
static_assert(offsetof(PhaseClock, accum) == offsetof(KingdomsPhaseTimer, accum));
static_assert(offsetof(PhaseClock, calibrated) == offsetof(KingdomsPhaseTimer, block_after_accum));
static_assert(offsetof(PhaseClock, sampling) == offsetof(KingdomsPhaseTimer, sampling));
static_assert(offsetof(PhaseClock, phase_marks) == offsetof(KingdomsPhaseTimer, phase_marks));
static_assert(offsetof(PhaseClock, gap) == offsetof(KingdomsPhaseTimer, block_after_phase_marks));
static_assert(offsetof(PhaseClock, held) == offsetof(KingdomsPhaseTimer, held));

/// The seat's second alliance row, one byte per seat.
///
/// The seat record carries these eleven bytes immediately after `allied`.
/// The seat record's owner should split them out. Until then
/// `second_alliance_row` gives them for a seat.
struct SecondAllianceRow {
    uint8_t allied[OA_KINGDOMS_PLAYER_RECORD_COUNT]{};
};

static_assert(sizeof(SecondAllianceRow) == OA_KINGDOMS_PLAYER_RECORD_COUNT);
static_assert(sizeof(KingdomsPlayer::block_after_allied) == sizeof(SecondAllianceRow));
static_assert(
    offsetof(KingdomsPlayer, block_after_allied) ==
    offsetof(KingdomsPlayer, allied) + OA_KINGDOMS_PLAYER_RECORD_COUNT
);

/// The info block's alliance mark.
///
/// The info block carries this byte immediately after its copied word. The
/// info block's owner should split it out. Until then `info_alliance_mark`
/// gives it for an info block. A cleared seat stores 4 here.
struct InfoAllianceMark {
    uint8_t mark{};
};

static_assert(sizeof(InfoAllianceMark) == 1);
static_assert(sizeof(KingdomsPlayerInfo::block_after_copied_word) >= sizeof(InfoAllianceMark));
static_assert(
    offsetof(KingdomsPlayerInfo, block_after_copied_word) ==
    offsetof(KingdomsPlayerInfo, copied_word) + sizeof(uint16_t)
);

#pragma pack(pop)

/// Calls made while the phase clock is calibrated and stamped.
///
/// Each function that a step reaches must be set. An unset one ends the
/// program and names the hook. A step that does not reach a hook does not
/// call it.
struct PhaseClockHooks {
    void* context{};

    /// Nonzero when cycle readings are available. Must be set when phase
    /// marks are set and the clock is not yet calibrated.
    ///
    /// The byte is stored as the sampling word, and a nonzero byte raises
    /// the thread priority.
    uint8_t (*cycles_available)(void* context){};

    /// The calling thread. Must be set on the priority raise.
    ///
    /// Called three times: before the priority is read, before it is raised,
    /// and before it is restored. Each result is used for the call that
    /// follows it.
    uintptr_t (*current_thread)(void* context){};

    /// Priority of `thread`. Must be set on the priority raise.
    ///
    /// The value is restored after the timed wait.
    int32_t (*thread_priority)(void* context, uintptr_t thread){};

    /// Sets the priority of `thread`. Must be set on the priority raise.
    ///
    /// Called with priority 2, then with the priority `thread_priority` returned.
    void (*set_thread_priority)(void* context, uintptr_t thread, int32_t priority){};

    /// Current cycle counter. Must be set when a reading is taken.
    ///
    /// Two readings bracket the timed wait. A further reading is the stamp
    /// when sampling is nonzero.
    uint64_t (*read_cycles)(void* context){};

    /// Waits `milliseconds`. Must be set on the priority raise.
    ///
    /// The timed wait is 1000 milliseconds, between the two cycle readings.
    void (*wait_milliseconds)(void* context, uint32_t milliseconds){};
};

/// Calls made while seat alliances are cleared.
///
/// `info_for` must be set when the flag's low byte is nonzero. An unset
/// hook, or an info lookup that returns nothing, ends the program and names
/// the hook.
struct SeatHooks {
    void* context{};

    /// Info block that `player_info` names. Must be set when alliances are
    /// cleared.
    ///
    /// `player_info` is the seat's own info reference, read from the seat. A
    /// null return ends the program and names `info_for`.
    KingdomsPlayerInfo* (*info_for)(void* context, oa_ref32 player_info){};
};

/// The seat's second alliance row.
///
/// @param seat seat that holds the row
/// @return the eleven bytes carried after `allied`
[[nodiscard]] inline SecondAllianceRow& second_alliance_row(KingdomsPlayer& seat) noexcept {
    return *reinterpret_cast<SecondAllianceRow*>(seat.block_after_allied);
}

/// The info block's alliance mark.
///
/// @param info info block a seat names
/// @return the byte carried after the copied word
[[nodiscard]] inline InfoAllianceMark& info_alliance_mark(KingdomsPlayerInfo& info) noexcept {
    return *reinterpret_cast<InfoAllianceMark*>(info.block_after_copied_word);
}

/// Returns a weight index from one draw of the generator state.
///
/// The state advances by one draw in 0..32767. That draw is widened by 32768
/// and narrowed by 32768, then multiplied by `table.total` and by 1/32768.
/// The first weight strictly above the running product is the result. An
/// equal weight is subtracted and the walk continues. When the count is not
/// positive, or no weight is strictly above the product, the result is one
/// less than the count. A count that is not positive does not read `weights`.
///
/// @param table how many weights to read, and the scale applied to the draw
/// @param weights one float per weight; required when the count is positive
/// @param random_state generator state, updated to the next state
/// @return the chosen index
int32_t
sim_pick_by_weight(const WeightPick& table, const float* weights, uint32_t& random_state) noexcept;

/// Stores the opening cycle total and clears the sample history.
///
/// The low half of the cycle total becomes 1 and the high half becomes 0.
/// Calibration and sampling become 0. Every history sample and every held
/// word becomes 0. The sample count becomes 1 and the sample index becomes
/// -1. The six snapshot totals become 0. The stamp, the sum, the published
/// samples, the accumulators, the phase marks, and the gap word are left as
/// they were.
///
/// @param clock phase clock to reset
/// @param snapshots cycle totals cleared with the clock
/// @return `clock`
PhaseClock& sim_reset_phase_timer(PhaseClock& clock, CycleSnapshots& snapshots) noexcept;

/// Calibrates the cycle total once, then stores a stamp and may roll the history.
///
/// When phase marks are set and the clock is not calibrated, the clock becomes
/// calibrated and the byte `cycles_available` returns is stored as the
/// sampling word. A nonzero byte reads the calling thread, reads its
/// priority, reads the thread again, raises that priority to 2, reads the
/// cycle counter, waits 1000 milliseconds, reads the cycle counter again,
/// stores the difference as the cycle total, reads the thread a third time,
/// and restores the saved priority.
///
/// The stamp is then a new cycle reading when sampling is nonzero, and 0
/// otherwise. The sample index advances by one, wrapping in 32 bits, and is
/// set back to 0 when it is not strictly below the sample count. An index of
/// 0 shifts the history toward older rows, publishes each accumulator, clears
/// the accumulators, replaces the sum with their total, and keeps a sum that
/// is not strictly positive at 1. The newest history row holds each slot's
/// share and, in the last column, the share of the sum. Each slot's share is
/// taken from the sample published by the roll before this one: the share is
/// read before the accumulator is published. The last column's share is
/// taken from the new sum before a sum that is not positive becomes 1. The
/// three live snapshot totals are copied onto the kept totals, from last to
/// first, and the live totals become 0.
///
/// @param clock phase clock
/// @param snapshots live totals copied when the index lands on 0
/// @param hooks cycle counter, wait, and thread priority
void sim_calibrate_and_roll_phases(
    PhaseClock& clock, CycleSnapshots& snapshots, const PhaseClockHooks& hooks
) noexcept;

/// Adds the cycle-counter advance into one slot.
///
/// Sampling of 0 leaves the clock unchanged, whatever the slot, and does not
/// read the counter. Otherwise the counter is read. When the slot's held word
/// is 0, the difference from the stored stamp is added to that slot's
/// accumulator, wrapping in 64 bits. The stamp then becomes the counter just
/// read. While sampling is nonzero, a slot outside 0..42 ends the program and
/// names `sim_accumulate_phase_cycles`.
///
/// @param clock phase clock
/// @param slot accumulator index, 0 through 42; not read when sampling is 0
/// @param hooks cycle counter, read only when sampling is nonzero
void sim_accumulate_phase_cycles(
    PhaseClock& clock, int32_t slot, const PhaseClockHooks& hooks
) noexcept;

/// Returns one slot's share of the cycle total, divided by 250 toward zero.
///
/// @param clock phase clock
/// @param slot passed to `sim_phase_sample_by_count`
/// @return that share divided by 250
int32_t sim_phase_cycles_div_250(const PhaseClock& clock, int32_t slot) noexcept;

/// Returns one slot's share of the cycle total, in millionths per sample.
///
/// A sample count that is not positive returns 0. Otherwise the share is the
/// slot's published sample divided by the cycle total, multiplied by
/// 1000000, and divided by the sample count. Each of those three operations
/// rounds to 53 bits, ties to even. The result is truncated toward zero and
/// the low 32 bits are kept. A slot of 43 or above uses the sum instead of a
/// published sample. A cycle total of 0 yields 0. A negative slot ends the
/// program and names `sim_phase_sample_by_count`.
///
/// @param clock phase clock
/// @param slot published sample, or any slot at or above 43 to use the sum
/// @return the truncated share, or 0 when the count is not positive
int32_t sim_phase_sample_by_count(const PhaseClock& clock, int32_t slot) noexcept;

/// Returns the low half of the greatest stored sample in the slot, divided by 250.
///
/// @param clock phase clock
/// @param slot passed to `sim_peak_phase_sample`
/// @return that low half divided by 250, toward zero
int32_t sim_peak_phase_cycles_div_250(const PhaseClock& clock, int32_t slot) noexcept;

/// Returns the low half of the greatest stored sample in the slot.
///
/// Twenty rows are compared. A sample replaces the best only when it is
/// strictly greater: the high half as a signed value, then the low half as
/// an unsigned value. The best starts at 0, so a sample that is not positive
/// never wins. The high half of the winner is discarded. A slot outside 0..43
/// ends the program and names `sim_peak_phase_sample`.
///
/// @param clock phase clock
/// @param slot column, 0 through 43
/// @return the low half of the greatest sample, or 0 when none is positive
int32_t sim_peak_phase_sample(const PhaseClock& clock, int32_t slot) noexcept;

/// Clears both alliance rows and marks the seat allied to itself.
///
/// Eleven alliance bytes and the eleven bytes carried after them become 0,
/// then the seat's own index is set to 1 in both rows. The first byte after
/// the info block's copied word becomes 4. An index above 10 ends the program
/// and names `sim_clear_seat_alliance`.
///
/// @param seat seat whose alliance bytes are cleared
/// @param info info block the seat's info reference names
void sim_clear_seat_alliance(KingdomsPlayer& seat, KingdomsPlayerInfo& info) noexcept;

/// Clears every seat's alliances when the flag's low byte is nonzero.
///
/// Each of the eleven seats is cleared. The info block is the one `info_for`
/// returns for that seat's `player_info`. `object` is returned, including
/// when the flag does not clear.
///
/// @param game match whose seats are cleared
/// @param flag a nonzero low byte clears; a zero low byte leaves the bytes
/// @param object returned unchanged
/// @param hooks info lookup
/// @return `object`
void* sim_reset_seat_alliances(
    KingdomsGame& game, uint32_t flag, void* object, const SeatHooks& hooks
) noexcept;

/// Returns 1 when the local seat's alliance byte for `seat` is 1.
///
/// Any other byte, including a value above 1, returns 0. A local seat or a
/// column outside 0..10 ends the program and names `sim_local_allied_to_seat`.
///
/// @param game match whose local seat is read
/// @param seat alliance column, 0 through 10
/// @return 1 when the byte is 1, otherwise 0
int32_t sim_local_allied_to_seat(const KingdomsGame& game, int32_t seat) noexcept;

} // namespace oa::kingdoms::sim::core::phases
