// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Phase samples, the cycle total, and seat alliances.

#include "oa/kingdoms/sim/core.hpp"
#include "oa/kingdoms/sim/core/phases.hpp"

#include "oa/base/game_math.hpp"
#include "oa/base/game_math/extended.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace oa::kingdoms::sim::core::phases {
namespace {

namespace math = oa::base::game_math;

constexpr uint32_t k_weight_widen = 0x8000u;
constexpr uint32_t k_weight_narrow = 0x8000u;
constexpr uint32_t k_weight_scale_bits = 0x38000000u;
constexpr int32_t k_empty_weights = 0;
constexpr uint32_t k_rand_mul = 0x343fdu;
constexpr uint32_t k_rand_add = 0x269ec3u;
constexpr uint32_t k_rand_mask = 0x7fffu;

constexpr double k_phase_million = 1000000.0;
constexpr int32_t k_count_stops = 0;
constexpr int32_t k_div250_magic = 0x10624dd3;
constexpr int32_t k_div250_shift = 4;
constexpr int32_t k_history_rows = 20;
constexpr int32_t k_row_samples = 44;
constexpr int32_t k_slot_count = 43;
constexpr int64_t k_sum_keep_above = 0;
constexpr int32_t k_sum_floor = 1;
constexpr uint32_t k_held_open = 0u;
constexpr int32_t k_cycles_init = 1;
constexpr int32_t k_index_init = -1;
constexpr int32_t k_count_init = 1;
constexpr uint32_t k_calibrated_mark = 1u;
constexpr uint32_t k_avail_mask = 0xffu;
constexpr int32_t k_raise_priority = 2;
constexpr uint32_t k_wait_ms = 1000u;
constexpr int32_t k_snapshot_count = 3;

constexpr int32_t k_seat_records = 11;
constexpr uint32_t k_flag_mask = 0xffu;
constexpr uint8_t k_alliance_mark = 4;
constexpr uint8_t k_allied_yes = 1;

[[nodiscard]] uint64_t as_qword(uint32_t low, uint32_t high) noexcept {
    return uint64_t{low} | (uint64_t{high} << 32);
}

void store_qword(uint32_t& low, uint32_t& high, uint64_t value) noexcept {
    low = static_cast<uint32_t>(value);
    high = static_cast<uint32_t>(value >> 32);
}

[[nodiscard]] int64_t as_signed(uint32_t low, uint32_t high) noexcept {
    return static_cast<int64_t>(as_qword(low, high));
}

[[nodiscard]] math::Extended to_extended_int64(int64_t value) noexcept {
    if (value == 0) {
        return math::to_extended(int32_t{0});
    }
    const bool negative = value < 0;
    const auto bits = static_cast<uint64_t>(value);
    const uint64_t magnitude = negative ? uint64_t{0} - bits : bits;
    const int shift = std::countl_zero(magnitude);
    return math::Extended{magnitude << static_cast<unsigned>(shift), 63 - shift, negative};
}

[[nodiscard]] int32_t phase_ratio(int64_t sample, int64_t cycles, int32_t count) noexcept {
    const math::Extended divided = math::divide(
        to_extended_int64(sample), to_extended_int64(cycles), math::Precision::bits_53
    );
    const math::Extended scaled =
        math::multiply(divided, math::to_extended(k_phase_million), math::Precision::bits_53);
    const math::Extended per =
        math::divide(scaled, math::to_extended(count), math::Precision::bits_53);
    return math::truncate_low32(math::to_double(per));
}

[[nodiscard]] int32_t divide_by_250(int32_t value) noexcept {
    const int64_t product = static_cast<int64_t>(value) * static_cast<int64_t>(k_div250_magic);
    int32_t high = static_cast<int32_t>(static_cast<uint64_t>(product) >> 32);
    high >>= k_div250_shift;
    const int32_t sign = static_cast<int32_t>(static_cast<uint32_t>(high) >> 31);
    return high + sign;
}

[[nodiscard]] uint32_t next_draw(uint32_t& state) noexcept {
    state = state * k_rand_mul + k_rand_add;
    return (state >> 16) & k_rand_mask;
}

void store_result(KingdomsPhaseSample& sample, int32_t value) noexcept {
    sample.low = static_cast<uint32_t>(value);
    sample.high = static_cast<uint32_t>(value >> 31);
}

void copy_row(KingdomsPhaseSample* dest, const KingdomsPhaseSample* source) noexcept {
    for (int32_t column = 0; column < k_row_samples; ++column) {
        if (column >= phase_row_samples) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        dest[column] = source[column];
    }
}

void shift_history(PhaseClock& clock) noexcept {
    KingdomsPhaseSample tail[phase_row_samples]{};
    for (int32_t column = 0; column < k_slot_count; ++column) {
        if (column >= OA_KINGDOMS_PHASE_SLOT_COUNT) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        tail[column] = clock.accum[column];
    }
    tail[phase_row_samples - 1].low = clock.calibrated;
    tail[phase_row_samples - 1].high = clock.sampling;
    for (int32_t row = 0; row < k_history_rows; ++row) {
        if (row >= phase_history_rows) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        if (row + 1 == k_history_rows) {
            copy_row(clock.history[row], tail);
        } else {
            if (row + 1 >= phase_history_rows) {
                not_implemented("sim_calibrate_and_roll_phases");
            }
            copy_row(clock.history[row], clock.history[row + 1]);
        }
    }
}

void copy_snapshots(CycleSnapshots& snapshots) noexcept {
    for (int32_t index = k_snapshot_count - 1; index >= 0; --index) {
        if (index >= static_cast<int32_t>(std::size(snapshots.kept))) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        snapshots.kept[index] = snapshots.live[index];
    }
    for (int32_t index = 0; index < k_snapshot_count; ++index) {
        if (index >= static_cast<int32_t>(std::size(snapshots.live))) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        snapshots.live[index] = 0;
    }
}

void roll_history(PhaseClock& clock, CycleSnapshots& snapshots) noexcept {
    shift_history(clock);
    store_qword(clock.sum_lo, clock.sum_hi, 0);
    const int32_t newest = k_history_rows - 1;
    if (newest < 0 || newest >= phase_history_rows) {
        not_implemented("sim_calibrate_and_roll_phases");
    }
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        if (slot >= OA_KINGDOMS_PHASE_SLOT_COUNT || slot >= phase_row_samples) {
            not_implemented("sim_calibrate_and_roll_phases");
        }
        const int32_t share = sim_phase_sample_by_count(clock, slot);
        store_result(clock.history[newest][slot], share);
        const uint64_t sum = as_qword(clock.sum_lo, clock.sum_hi) +
                             as_qword(clock.accum[slot].low, clock.accum[slot].high);
        store_qword(clock.sum_lo, clock.sum_hi, sum);
        clock.published[slot] = clock.accum[slot];
        clock.accum[slot].low = 0;
        clock.accum[slot].high = 0;
    }
    if (k_slot_count < 0 || k_slot_count >= phase_row_samples) {
        not_implemented("sim_calibrate_and_roll_phases");
    }
    const int32_t total = sim_phase_sample_by_count(clock, k_slot_count);
    store_result(clock.history[newest][k_slot_count], total);
    if (as_signed(clock.sum_lo, clock.sum_hi) <= k_sum_keep_above) {
        clock.sum_lo = static_cast<uint32_t>(k_sum_floor);
        clock.sum_hi = 0;
    }
    copy_snapshots(snapshots);
}

void raise_priority(PhaseClock& clock, const PhaseClockHooks& hooks) noexcept {
    if (hooks.current_thread == nullptr) {
        not_implemented("current_thread");
    }
    if (hooks.thread_priority == nullptr) {
        not_implemented("thread_priority");
    }
    if (hooks.set_thread_priority == nullptr) {
        not_implemented("set_thread_priority");
    }
    if (hooks.read_cycles == nullptr) {
        not_implemented("read_cycles");
    }
    if (hooks.wait_milliseconds == nullptr) {
        not_implemented("wait_milliseconds");
    }
    const uintptr_t first = hooks.current_thread(hooks.context);
    const int32_t saved = hooks.thread_priority(hooks.context, first);
    const uintptr_t second = hooks.current_thread(hooks.context);
    hooks.set_thread_priority(hooks.context, second, k_raise_priority);
    const uint64_t start = hooks.read_cycles(hooks.context);
    hooks.wait_milliseconds(hooks.context, k_wait_ms);
    const uint64_t finish = hooks.read_cycles(hooks.context);
    store_qword(clock.cycles_lo, clock.cycles_hi, finish - start);
    const uintptr_t third = hooks.current_thread(hooks.context);
    hooks.set_thread_priority(hooks.context, third, saved);
}

void calibrate(PhaseClock& clock, const PhaseClockHooks& hooks) noexcept {
    if (clock.phase_marks == 0 || clock.calibrated != 0) {
        return;
    }
    clock.calibrated = k_calibrated_mark;
    if (hooks.cycles_available == nullptr) {
        not_implemented("cycles_available");
    }
    const int32_t avail = hooks.cycles_available(hooks.context);
    const uint32_t enabled = static_cast<uint32_t>(avail) & k_avail_mask;
    clock.sampling = enabled;
    if (enabled != 0) {
        raise_priority(clock, hooks);
    }
}

} // namespace

int32_t
sim_pick_by_weight(const WeightPick& table, const float* weights, uint32_t& random_state) noexcept {
    const uint32_t draw = next_draw(random_state);
    const int32_t scaled = static_cast<int32_t>(
        (static_cast<int64_t>(draw) * static_cast<int64_t>(k_weight_widen)) /
        static_cast<int64_t>(k_weight_narrow)
    );
    const float scale = std::bit_cast<float>(k_weight_scale_bits);
    double value = static_cast<double>(scaled);
    value *= static_cast<double>(table.total);
    value *= static_cast<double>(scale);
    if (table.count <= k_empty_weights) {
        return table.count - 1;
    }
    if (weights == nullptr) {
        not_implemented("sim_pick_by_weight");
    }
    for (int32_t index = 0; index < table.count; ++index) {
        const double weight = static_cast<double>(weights[index]);
        if (!(value >= weight)) {
            return index;
        }
        value -= weight;
    }
    return table.count - 1;
}

PhaseClock& sim_reset_phase_timer(PhaseClock& clock, CycleSnapshots& snapshots) noexcept {
    clock.cycles_lo = static_cast<uint32_t>(k_cycles_init);
    clock.calibrated = 0;
    clock.sampling = 0;
    clock.cycles_hi = 0;
    for (int32_t row = 0; row < k_history_rows; ++row) {
        if (row >= phase_history_rows) {
            not_implemented("sim_reset_phase_timer");
        }
        for (int32_t column = 0; column < k_row_samples; ++column) {
            if (column >= phase_row_samples) {
                not_implemented("sim_reset_phase_timer");
            }
            clock.history[row][column] = {};
        }
    }
    clock.sample_index = k_index_init;
    clock.sample_count = k_count_init;
    for (int32_t slot = 0; slot < k_slot_count; ++slot) {
        if (slot >= OA_KINGDOMS_PHASE_SLOT_COUNT) {
            not_implemented("sim_reset_phase_timer");
        }
        clock.held[slot] = 0;
    }
    for (int32_t index = 0; index < k_snapshot_count; ++index) {
        if (index >= static_cast<int32_t>(std::size(snapshots.kept))) {
            not_implemented("sim_reset_phase_timer");
        }
        snapshots.kept[index] = 0;
        snapshots.live[index] = 0;
    }
    return clock;
}

void sim_calibrate_and_roll_phases(
    PhaseClock& clock, CycleSnapshots& snapshots, const PhaseClockHooks& hooks
) noexcept {
    calibrate(clock, hooks);
    uint64_t stamp = 0;
    if (clock.sampling != 0) {
        if (hooks.read_cycles == nullptr) {
            not_implemented("read_cycles");
        }
        stamp = hooks.read_cycles(hooks.context);
    }
    store_qword(clock.stamp_lo, clock.stamp_hi, stamp);
    const int32_t next = static_cast<int32_t>(static_cast<uint32_t>(clock.sample_index) + 1u);
    clock.sample_index = next;
    if (next >= clock.sample_count) {
        clock.sample_index = 0;
    }
    if (clock.sample_index == 0) {
        roll_history(clock, snapshots);
    }
}

void sim_accumulate_phase_cycles(
    PhaseClock& clock, int32_t slot, const PhaseClockHooks& hooks
) noexcept {
    if (slot < 0 || slot >= k_slot_count) {
        not_implemented("sim_accumulate_phase_cycles");
    }
    if (clock.sampling == 0) {
        return;
    }
    if (hooks.read_cycles == nullptr) {
        not_implemented("read_cycles");
    }
    const uint64_t now = hooks.read_cycles(hooks.context);
    if (clock.held[slot] == k_held_open) {
        const uint64_t delta = now - as_qword(clock.stamp_lo, clock.stamp_hi);
        const uint64_t total = as_qword(clock.accum[slot].low, clock.accum[slot].high) + delta;
        store_qword(clock.accum[slot].low, clock.accum[slot].high, total);
    }
    store_qword(clock.stamp_lo, clock.stamp_hi, now);
}

int32_t sim_phase_sample_by_count(const PhaseClock& clock, int32_t slot) noexcept {
    if (clock.sample_count <= k_count_stops) {
        return 0;
    }
    if (slot < 0) {
        not_implemented("sim_phase_sample_by_count");
    }
    int64_t sample = 0;
    if (slot < k_slot_count) {
        if (slot >= OA_KINGDOMS_PHASE_SLOT_COUNT) {
            not_implemented("sim_phase_sample_by_count");
        }
        sample = as_signed(clock.published[slot].low, clock.published[slot].high);
    } else {
        sample = as_signed(clock.sum_lo, clock.sum_hi);
    }
    return phase_ratio(sample, as_signed(clock.cycles_lo, clock.cycles_hi), clock.sample_count);
}

int32_t sim_phase_cycles_div_250(const PhaseClock& clock, int32_t slot) noexcept {
    return divide_by_250(sim_phase_sample_by_count(clock, slot));
}

int32_t sim_peak_phase_sample(const PhaseClock& clock, int32_t slot) noexcept {
    if (slot < 0 || slot >= k_row_samples) {
        not_implemented("sim_peak_phase_sample");
    }
    uint32_t best_low = 0;
    uint32_t best_high = 0;
    for (int32_t row = 0; row < k_history_rows; ++row) {
        if (row >= phase_history_rows || slot >= phase_row_samples) {
            not_implemented("sim_peak_phase_sample");
        }
        const uint32_t low = clock.history[row][slot].low;
        const uint32_t high = clock.history[row][slot].high;
        const bool higher = static_cast<int32_t>(high) > static_cast<int32_t>(best_high);
        const bool same_high = high == best_high && low > best_low;
        if (higher || same_high) {
            best_low = low;
            best_high = high;
        }
    }
    return static_cast<int32_t>(best_low);
}

int32_t sim_peak_phase_cycles_div_250(const PhaseClock& clock, int32_t slot) noexcept {
    return divide_by_250(sim_peak_phase_sample(clock, slot));
}

void sim_clear_seat_alliance(KingdomsPlayer& seat, KingdomsPlayerInfo& info) noexcept {
    const int32_t index = static_cast<int32_t>(seat.index);
    if (index >= k_seat_records) {
        not_implemented("sim_clear_seat_alliance");
    }
    for (int32_t byte = 0; byte < k_seat_records; ++byte) {
        if (byte >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
            not_implemented("sim_clear_seat_alliance");
        }
        seat.allied[byte] = 0;
        second_alliance_byte(seat, byte) = 0;
    }
    seat.allied[index] = k_allied_yes;
    second_alliance_byte(seat, index) = k_allied_yes;
    info_alliance_mark(info) = k_alliance_mark;
}

void* sim_reset_seat_alliances(
    KingdomsGame& game, uint32_t flag, void* object, const SeatHooks& hooks
) noexcept {
    if ((flag & k_flag_mask) != 0) {
        if (hooks.info_for == nullptr) {
            not_implemented("info_for");
        }
        for (int32_t seat = 0; seat < k_seat_records; ++seat) {
            if (seat >= OA_KINGDOMS_PLAYER_RECORD_COUNT) {
                not_implemented("sim_reset_seat_alliances");
            }
            KingdomsPlayerInfo* info = hooks.info_for(hooks.context, &game, seat);
            if (info == nullptr) {
                not_implemented("info_for");
            }
            sim_clear_seat_alliance(game.players[seat], *info);
        }
    }
    if (hooks.finish == nullptr) {
        not_implemented("finish");
    }
    hooks.finish(hooks.context, object);
    return object;
}

int32_t sim_local_allied_to_seat(const KingdomsGame& game, int32_t seat) noexcept {
    const uint32_t local = game.local_seat;
    if (local >= static_cast<uint32_t>(k_seat_records) || seat < 0 || seat >= k_seat_records) {
        not_implemented("sim_local_allied_to_seat");
    }
    if (game.players[local].allied[seat] == k_allied_yes) {
        return 1;
    }
    return 0;
}

} // namespace oa::kingdoms::sim::core::phases
