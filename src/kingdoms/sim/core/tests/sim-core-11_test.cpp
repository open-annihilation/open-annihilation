// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Phase samples, the cycle total, and seat alliances. Expected values are literals.

#include "oa/kingdoms/sim/core/phases.hpp"

#include "oa/test/check.hpp"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsPlayerInfo;
namespace phases = oa::kingdoms::sim::core::phases;

void set_qword(uint32_t& low, uint32_t& high, uint64_t value) noexcept {
    low = static_cast<uint32_t>(value);
    high = static_cast<uint32_t>(value >> 32);
}

void set_signed(uint32_t& low, uint32_t& high, int64_t value) noexcept {
    set_qword(low, high, static_cast<uint64_t>(value));
}

void set_sample(oa::kingdoms::KingdomsPhaseSample& sample, int64_t value) noexcept {
    set_signed(sample.low, sample.high, value);
}

void check_names() {
    OA_CHECK(phases::phases_not_implemented.empty());
}

void mark_sample(oa::kingdoms::KingdomsPhaseSample& sample) noexcept {
    sample.low = 0xa5a5a5a5u;
    sample.high = 0xa5a5a5a5u;
}

void check_reset() {
    phases::PhaseClock clock{};
    clock.cycles_lo = 9u;
    clock.cycles_hi = 9u;
    clock.calibrated = 9u;
    clock.sampling = 9u;
    clock.sample_count = 9;
    clock.sample_index = 9;
    clock.stamp_lo = 0xa5a5a5a5u;
    clock.stamp_hi = 0xa5a5a5a5u;
    clock.sum_lo = 0xa5a5a5a5u;
    clock.sum_hi = 0xa5a5a5a5u;
    mark_sample(clock.published[0]);
    clock.accum[42].high = 0xa5a5a5a5u;
    clock.phase_marks = 0xa5a5a5a5u;
    clock.gap = 0xa5a5a5a5u;
    mark_sample(clock.history[0][0]);
    mark_sample(clock.history[0][43]);
    mark_sample(clock.history[18][0]);
    mark_sample(clock.history[19][0]);
    mark_sample(clock.history[19][43]);
    clock.held[0] = 0xa5a5a5a5u;
    clock.held[42] = 0xa5a5a5a5u;
    phases::CycleSnapshots snapshots{};
    snapshots.kept[0] = 0x11u;
    snapshots.kept[1] = 0x11u;
    snapshots.kept[2] = 0x11u;
    snapshots.live[0] = 0x11u;
    snapshots.live[1] = 0x11u;
    snapshots.live[2] = 0x11u;
    OA_CHECK(&phases::sim_reset_phase_timer(clock, snapshots) == &clock);
    OA_CHECK(clock.cycles_lo == 1u);
    OA_CHECK(clock.cycles_hi == 0u);
    OA_CHECK(clock.calibrated == 0u);
    OA_CHECK(clock.sampling == 0u);
    OA_CHECK(clock.sample_count == 1);
    OA_CHECK(clock.sample_index == -1);
    OA_CHECK(clock.stamp_lo == 0xa5a5a5a5u);
    OA_CHECK(clock.stamp_hi == 0xa5a5a5a5u);
    OA_CHECK(clock.sum_lo == 0xa5a5a5a5u);
    OA_CHECK(clock.sum_hi == 0xa5a5a5a5u);
    OA_CHECK(clock.published[0].low == 0xa5a5a5a5u);
    OA_CHECK(clock.accum[42].high == 0xa5a5a5a5u);
    OA_CHECK(clock.phase_marks == 0xa5a5a5a5u);
    OA_CHECK(clock.gap == 0xa5a5a5a5u);
    OA_CHECK(clock.history[0][0].low == 0u);
    OA_CHECK(clock.history[0][43].high == 0u);
    OA_CHECK(clock.history[18][0].low == 0u);
    OA_CHECK(clock.history[19][0].low == 0u);
    OA_CHECK(clock.history[19][43].high == 0u);
    OA_CHECK(clock.held[0] == 0u);
    OA_CHECK(clock.held[42] == 0u);
    OA_CHECK(snapshots.kept[0] == 0u);
    OA_CHECK(snapshots.kept[2] == 0u);
    OA_CHECK(snapshots.live[0] == 0u);
    OA_CHECK(snapshots.live[2] == 0u);
}

void check_samples() {
    phases::PhaseClock clock{};
    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    clock.sample_count = 1;
    set_sample(clock.published[0], 5);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 5000000);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 20000);

    set_qword(clock.cycles_lo, clock.cycles_hi, 3u);
    set_sample(clock.published[0], 1);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 333333);
    set_sample(clock.published[0], -1);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == -333333);

    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    set_sample(clock.published[0], -5);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == -5000000);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == -20000);

    set_qword(clock.cycles_lo, clock.cycles_hi, 0u);
    set_sample(clock.published[0], 5);
    clock.sample_count = 1;
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 0);
    clock.sample_count = 0;
    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 0);
    clock.sample_count = -3;
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 0);

    clock.sample_count = 1;
    set_sample(clock.published[0], 99);
    set_signed(clock.sum_lo, clock.sum_hi, 5);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 43) == 5000000);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 100) == 5000000);

    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    clock.sample_count = 1000000;
    set_sample(clock.published[0], (int64_t{1} << 53) + 3);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 4);

    set_qword(clock.cycles_lo, clock.cycles_hi, 1000000u);
    clock.sample_count = 1;
    set_sample(clock.published[0], 249);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 0);
    set_sample(clock.published[0], 250);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 1);
    set_sample(clock.published[0], 251);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 1);
    set_sample(clock.published[0], 500);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 2);
    set_sample(clock.published[0], -1);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 0);
    set_sample(clock.published[0], -250);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == -1);

    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    clock.sample_count = 1000000;
    set_sample(clock.published[0], 2147483647);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 2147483647);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == 8589934);
    set_sample(clock.published[0], -2147263494);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == -2147263494);
    OA_CHECK(phases::sim_phase_cycles_div_250(clock, 0) == -8589053);

    set_sample(clock.published[42], 5);
    set_signed(clock.sum_lo, clock.sum_hi, 9);
    set_qword(clock.cycles_lo, clock.cycles_hi, 1u);
    clock.sample_count = 1;
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 42) == 5000000);
}

void check_peaks() {
    phases::PhaseClock clock{};
    set_sample(clock.history[19][0], 500);
    OA_CHECK(phases::sim_peak_phase_sample(clock, 0) == 500);
    OA_CHECK(phases::sim_peak_phase_cycles_div_250(clock, 0) == 2);
    for (int32_t row = 0; row < 20; ++row)
        set_sample(clock.history[row][0], -5);
    OA_CHECK(phases::sim_peak_phase_sample(clock, 0) == 0);
    set_sample(clock.history[0][0], 0);
    clock.history[0][0].high = 1u;
    set_sample(clock.history[1][0], 5);
    OA_CHECK(phases::sim_peak_phase_sample(clock, 0) == 0);
    set_sample(clock.history[3][43], 9);
    set_sample(clock.history[19][43], 4);
    OA_CHECK(phases::sim_peak_phase_sample(clock, 43) == 9);
    set_sample(clock.history[4][43], 9);
    OA_CHECK(phases::sim_peak_phase_sample(clock, 43) == 9);
}

struct PhaseLog {
    struct Seen {
        int kind = 0;
        uintptr_t thread = 0;
        int32_t extra = 0;
    };

    Seen seen[16]{};
    int count = 0;
    int threads = 0;
    int reads = 0;
    int32_t avail = 0;
    uintptr_t thread_ids[3] = {0x11u, 0x22u, 0x33u};
    uint64_t cycles[3] = {1000u, 2500u, 9000u};
};

void push_call(PhaseLog& log, int kind, uintptr_t thread, int32_t extra) noexcept {
    if (log.count < 16)
        log.seen[log.count] = PhaseLog::Seen{kind, thread, extra};
    log.count += 1;
}

int32_t cycles_available(void* context) noexcept {
    auto& log = *static_cast<PhaseLog*>(context);
    push_call(log, 1, 0u, log.avail);
    return log.avail;
}

uintptr_t current_thread(void* context) noexcept {
    auto& log = *static_cast<PhaseLog*>(context);
    const uintptr_t id = log.thread_ids[log.threads];
    log.threads += 1;
    push_call(log, 2, id, 0);
    return id;
}

int32_t thread_priority(void* context, uintptr_t thread) noexcept {
    push_call(*static_cast<PhaseLog*>(context), 3, thread, 7);
    return 7;
}

void set_thread_priority(void* context, uintptr_t thread, int32_t priority) noexcept {
    push_call(*static_cast<PhaseLog*>(context), 4, thread, priority);
}

uint64_t read_cycles(void* context) noexcept {
    auto& log = *static_cast<PhaseLog*>(context);
    const uint64_t value = log.cycles[log.reads];
    log.reads += 1;
    push_call(log, 5, 0u, 0);
    return value;
}

void wait_milliseconds(void* context, uint32_t milliseconds) noexcept {
    push_call(*static_cast<PhaseLog*>(context), 6, 0u, static_cast<int32_t>(milliseconds));
}

phases::PhaseClockHooks phase_hooks(PhaseLog& log) noexcept {
    phases::PhaseClockHooks hooks{};
    hooks.context = &log;
    hooks.cycles_available = cycles_available;
    hooks.current_thread = current_thread;
    hooks.thread_priority = thread_priority;
    hooks.set_thread_priority = set_thread_priority;
    hooks.read_cycles = read_cycles;
    hooks.wait_milliseconds = wait_milliseconds;
    return hooks;
}

void check_roll() {
    phases::PhaseClock clock{};
    phases::CycleSnapshots snapshots{};
    set_qword(clock.cycles_lo, clock.cycles_hi, 2u);
    clock.sample_count = 1;
    clock.sample_index = -1;
    clock.calibrated = 5u;
    clock.gap = 0x11111111u;
    clock.held[0] = 9u;
    set_signed(clock.sum_lo, clock.sum_hi, 99);
    set_sample(clock.published[0], 4);
    set_sample(clock.published[1], 6);
    set_sample(clock.accum[0], 8);
    set_sample(clock.accum[1], 10);
    set_sample(clock.history[0][0], 4000);
    set_sample(clock.history[1][0], 3000);
    set_sample(clock.history[18][0], 2000);
    set_sample(clock.history[19][0], 1000);
    set_sample(clock.history[1][43], 444);
    snapshots.kept[0] = 1u;
    snapshots.kept[1] = 2u;
    snapshots.kept[2] = 3u;
    snapshots.live[0] = 7u;
    snapshots.live[1] = 8u;
    snapshots.live[2] = 9u;
    phases::PhaseClockHooks hooks{};
    phases::sim_calibrate_and_roll_phases(clock, snapshots, hooks);
    OA_CHECK(clock.sample_index == 0);
    OA_CHECK(clock.cycles_lo == 2u);
    OA_CHECK(clock.cycles_hi == 0u);
    OA_CHECK(clock.stamp_lo == 0u);
    OA_CHECK(clock.stamp_hi == 0u);
    OA_CHECK(clock.calibrated == 5u);
    OA_CHECK(clock.sampling == 0u);
    OA_CHECK(clock.gap == 0x11111111u);
    OA_CHECK(clock.held[0] == 9u);
    OA_CHECK(clock.sum_lo == 18u);
    OA_CHECK(clock.sum_hi == 0u);
    OA_CHECK(clock.published[0].low == 8u);
    OA_CHECK(clock.published[1].low == 10u);
    OA_CHECK(clock.published[2].low == 0u);
    OA_CHECK(clock.accum[0].low == 0u);
    OA_CHECK(clock.accum[1].high == 0u);
    OA_CHECK(clock.history[0][0].low == 3000u);
    OA_CHECK(clock.history[0][43].low == 444u);
    OA_CHECK(clock.history[18][0].low == 1000u);
    OA_CHECK(clock.history[19][0].low == 2000000u);
    OA_CHECK(clock.history[19][0].high == 0u);
    OA_CHECK(clock.history[19][1].low == 3000000u);
    OA_CHECK(clock.history[19][2].low == 0u);
    OA_CHECK(clock.history[19][43].low == 9000000u);
    OA_CHECK(clock.history[19][43].high == 0u);
    OA_CHECK(snapshots.kept[0] == 7u);
    OA_CHECK(snapshots.kept[1] == 8u);
    OA_CHECK(snapshots.kept[2] == 9u);
    OA_CHECK(snapshots.live[0] == 0u);
    OA_CHECK(snapshots.live[1] == 0u);
    OA_CHECK(snapshots.live[2] == 0u);

    phases::PhaseClock zero{};
    phases::CycleSnapshots zero_snaps{};
    set_qword(zero.cycles_lo, zero.cycles_hi, 1u);
    zero.sample_count = 1;
    zero.sample_index = -1;
    zero.calibrated = 5u;
    phases::sim_calibrate_and_roll_phases(zero, zero_snaps, hooks);
    OA_CHECK(zero.sum_lo == 1u);
    OA_CHECK(zero.sum_hi == 0u);
    OA_CHECK(zero.history[19][43].low == 0u);
    OA_CHECK(zero.history[19][43].high == 0u);

    phases::PhaseClock negative{};
    phases::CycleSnapshots negative_snaps{};
    set_qword(negative.cycles_lo, negative.cycles_hi, 1u);
    negative.sample_count = 1;
    negative.sample_index = -1;
    set_sample(negative.published[0], -5);
    set_sample(negative.accum[0], -1);
    phases::sim_calibrate_and_roll_phases(negative, negative_snaps, hooks);
    OA_CHECK(static_cast<int32_t>(negative.history[19][0].low) == -5000000);
    OA_CHECK(negative.history[19][0].high == 0xffffffffu);
    OA_CHECK(static_cast<int32_t>(negative.history[19][43].low) == -1000000);
    OA_CHECK(negative.history[19][43].high == 0xffffffffu);
    OA_CHECK(negative.sum_lo == 1u);
    OA_CHECK(negative.sum_hi == 0u);
    OA_CHECK(static_cast<int32_t>(negative.published[0].low) == -1);
    OA_CHECK(negative.published[0].high == 0xffffffffu);

    phases::PhaseClock held_index{};
    set_qword(held_index.cycles_lo, held_index.cycles_hi, 1u);
    held_index.sample_count = 1;
    held_index.sample_index = 2147483647;
    set_signed(held_index.sum_lo, held_index.sum_hi, 99);
    set_sample(held_index.history[0][0], 4000);
    phases::CycleSnapshots held_snaps{};
    held_snaps.live[0] = 9u;
    phases::sim_calibrate_and_roll_phases(held_index, held_snaps, hooks);
    OA_CHECK(held_index.sample_index == -2147483648);
    OA_CHECK(held_index.sum_lo == 99u);
    OA_CHECK(held_index.history[0][0].low == 4000u);
    OA_CHECK(held_snaps.live[0] == 9u);

    phases::PhaseClock counted{};
    counted.sample_count = -1;
    counted.sample_index = 4;
    set_qword(counted.cycles_lo, counted.cycles_hi, 1u);
    set_sample(counted.history[0][0], 4000);
    set_sample(counted.history[1][0], 3000);
    phases::CycleSnapshots counted_snaps{};
    phases::sim_calibrate_and_roll_phases(counted, counted_snaps, hooks);
    OA_CHECK(counted.sample_index == 0);
    OA_CHECK(counted.history[0][0].low == 3000u);
    OA_CHECK(counted.sum_lo == 1u);

    phases::PhaseClock steady{};
    steady.sample_count = 3;
    steady.sample_index = 0;
    set_signed(steady.sum_lo, steady.sum_hi, 99);
    set_sample(steady.history[0][0], 4000);
    phases::CycleSnapshots steady_snaps{};
    steady_snaps.live[2] = 6u;
    phases::sim_calibrate_and_roll_phases(steady, steady_snaps, hooks);
    OA_CHECK(steady.sample_index == 1);
    OA_CHECK(steady.sum_lo == 99u);
    OA_CHECK(steady.history[0][0].low == 4000u);
    OA_CHECK(steady_snaps.live[2] == 6u);
}

void check_calibrate() {
    phases::PhaseClock clock{};
    phases::CycleSnapshots snapshots{};
    snapshots.live[2] = 4u;
    clock.phase_marks = 1u;
    clock.sample_index = 4;
    clock.sample_count = 10;
    PhaseLog log{};
    log.avail = 0x155;
    phases::sim_calibrate_and_roll_phases(clock, snapshots, phase_hooks(log));
    OA_CHECK(clock.calibrated == 1u);
    OA_CHECK(clock.sampling == 0x55u);
    OA_CHECK(clock.cycles_lo == 1500u);
    OA_CHECK(clock.cycles_hi == 0u);
    OA_CHECK(clock.stamp_lo == 9000u);
    OA_CHECK(clock.stamp_hi == 0u);
    OA_CHECK(clock.sample_index == 5);
    OA_CHECK(snapshots.live[2] == 4u);
    OA_CHECK(log.count == 11);
    const PhaseLog::Seen want[] = {
        {1, 0u, 0x155},
        {2, 0x11u, 0},
        {3, 0x11u, 7},
        {2, 0x22u, 0},
        {4, 0x22u, 2},
        {5, 0u, 0},
        {6, 0u, 1000},
        {5, 0u, 0},
        {2, 0x33u, 0},
        {4, 0x33u, 7},
        {5, 0u, 0},
    };
    for (int index = 0; index < 11; ++index) {
        OA_CHECK(log.seen[index].kind == want[index].kind);
        OA_CHECK(log.seen[index].thread == want[index].thread);
        OA_CHECK(log.seen[index].extra == want[index].extra);
    }

    phases::PhaseClock quiet{};
    quiet.phase_marks = 1u;
    quiet.sample_index = 1;
    quiet.sample_count = 5;
    PhaseLog masked{};
    masked.avail = 0x100;
    phases::CycleSnapshots quiet_snaps{};
    phases::sim_calibrate_and_roll_phases(quiet, quiet_snaps, phase_hooks(masked));
    OA_CHECK(quiet.calibrated == 1u);
    OA_CHECK(quiet.sampling == 0u);
    OA_CHECK(quiet.stamp_lo == 0u);
    OA_CHECK(quiet.sample_index == 2);
    OA_CHECK(masked.count == 1);
    OA_CHECK(masked.seen[0].kind == 1);

    phases::PhaseClock again{};
    again.phase_marks = 1u;
    again.calibrated = 5u;
    again.sampling = 8u;
    again.sample_index = 2;
    again.sample_count = 9;
    PhaseLog skipped{};
    skipped.avail = 1;
    phases::CycleSnapshots again_snaps{};
    phases::sim_calibrate_and_roll_phases(again, again_snaps, phase_hooks(skipped));
    OA_CHECK(skipped.count == 1);
    OA_CHECK(skipped.seen[0].kind == 5);
    OA_CHECK(again.calibrated == 5u);
    OA_CHECK(again.sampling == 8u);
    OA_CHECK(again.stamp_lo == 1000u);
    OA_CHECK(again.sample_index == 3);

    phases::PhaseClock unmarked{};
    unmarked.sample_index = 0;
    unmarked.sample_count = 4;
    PhaseLog absent{};
    phases::PhaseClockHooks bare{};
    phases::CycleSnapshots unmarked_snaps{};
    phases::sim_calibrate_and_roll_phases(unmarked, unmarked_snaps, bare);
    OA_CHECK(unmarked.sample_index == 1);
    OA_CHECK(unmarked.calibrated == 0u);
    OA_CHECK(absent.count == 0);
}

struct CycleProbe {
    uint64_t now = 0;
    int reads = 0;
};

uint64_t probe_cycles(void* context) noexcept {
    auto& probe = *static_cast<CycleProbe*>(context);
    probe.reads += 1;
    return probe.now;
}

void check_accumulate() {
    phases::PhaseClock clock{};
    clock.sampling = 1u;
    set_qword(clock.stamp_lo, clock.stamp_hi, 10u);
    set_sample(clock.accum[3], 3);
    CycleProbe probe{};
    probe.now = 25u;
    phases::PhaseClockHooks hooks{};
    hooks.context = &probe;
    hooks.read_cycles = probe_cycles;
    phases::sim_accumulate_phase_cycles(clock, 3, hooks);
    OA_CHECK(probe.reads == 1);
    OA_CHECK(clock.accum[3].low == 18u);
    OA_CHECK(clock.accum[3].high == 0u);
    OA_CHECK(clock.stamp_lo == 25u);

    clock.held[3] = 1u;
    set_sample(clock.accum[3], 3);
    probe.now = 40u;
    probe.reads = 0;
    phases::sim_accumulate_phase_cycles(clock, 3, hooks);
    OA_CHECK(clock.accum[3].low == 3u);
    OA_CHECK(clock.stamp_lo == 40u);

    clock.held[3] = 0u;
    set_qword(clock.stamp_lo, clock.stamp_hi, 10u);
    set_sample(clock.accum[3], 0);
    probe.now = 4u;
    phases::sim_accumulate_phase_cycles(clock, 3, hooks);
    OA_CHECK(clock.accum[3].low == 0xfffffffau);
    OA_CHECK(clock.accum[3].high == 0xffffffffu);

    set_sample(clock.accum[42], 2);
    set_qword(clock.stamp_lo, clock.stamp_hi, 1u);
    probe.now = 6u;
    phases::sim_accumulate_phase_cycles(clock, 42, hooks);
    OA_CHECK(clock.accum[42].low == 7u);

    clock.sampling = 0u;
    probe.reads = 0;
    set_qword(clock.stamp_lo, clock.stamp_hi, 11u);
    phases::PhaseClockHooks none{};
    phases::sim_accumulate_phase_cycles(clock, 3, none);
    OA_CHECK(probe.reads == 0);
    OA_CHECK(clock.stamp_lo == 11u);
    OA_CHECK(clock.accum[3].low == 0xfffffffau);
}

void check_weights() {
    phases::WeightPick table{};
    table.count = 2;
    table.total = 32768.0f;
    const float above[] = {std::bit_cast<float>(uint32_t{0x42240001u}), 100.0f};
    uint32_t state = 1u;
    OA_CHECK(phases::sim_pick_by_weight(table, above, state) == 0);
    OA_CHECK(state == 2745024u);

    state = 1u;
    const float exact[] = {41.0f, 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, exact, state) == 1);

    state = 30091u;
    const float low[] = {32766.5f, 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, low, state) == 1);
    OA_CHECK(state == 2147428898u);

    state = 30091u;
    const float high[] = {32767.5f, 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, high, state) == 0);

    state = 1u;
    table.count = 0;
    OA_CHECK(phases::sim_pick_by_weight(table, nullptr, state) == -1);
    OA_CHECK(state == 2745024u);
    state = 1u;
    table.count = -3;
    OA_CHECK(phases::sim_pick_by_weight(table, nullptr, state) == -4);
    OA_CHECK(state == 2745024u);
}

void check_clear_and_allied() {
    KingdomsPlayer seat{};
    KingdomsPlayerInfo info{};
    std::memset(&seat, 0x3c, sizeof seat);
    std::memset(&info, 0x7e, sizeof info);
    seat.index = 3;
    phases::sim_clear_seat_alliance(seat, info);
    for (int32_t column = 0; column < 11; ++column) {
        const uint8_t want = column == 3 ? 1 : 0;
        OA_CHECK(seat.allied[column] == want);
        OA_CHECK(phases::second_alliance_byte(seat, column) == want);
    }
    OA_CHECK(phases::info_alliance_mark(info) == 4u);
    OA_CHECK(info.block_after_copied_word[1] == 0x7eu);
    OA_CHECK(seat.sync_flag[0] == 0x3cu);
    OA_CHECK(seat.pos_tick == static_cast<int32_t>(0x3c3c3c3c));

    std::memset(&seat, 0x3c, sizeof seat);
    seat.index = 10;
    phases::sim_clear_seat_alliance(seat, info);
    OA_CHECK(seat.allied[10] == 1u);
    OA_CHECK(phases::second_alliance_byte(seat, 10) == 1u);
    OA_CHECK(seat.allied[0] == 0u);

    std::memset(&seat, 0x3c, sizeof seat);
    seat.index = 0;
    seat.allied[10] = 9;
    phases::sim_clear_seat_alliance(seat, info);
    OA_CHECK(seat.allied[0] == 1u);
    OA_CHECK(seat.allied[10] == 0u);

    KingdomsGame game{};
    game.local_seat = 2;
    game.players[2].allied[4] = 1;
    game.players[2].allied[1] = 2;
    OA_CHECK(phases::sim_local_allied_to_seat(game, 4) == 1);
    OA_CHECK(phases::sim_local_allied_to_seat(game, 1) == 0);
    OA_CHECK(phases::sim_local_allied_to_seat(game, 0) == 0);
    game.local_seat = 10;
    game.players[10].allied[10] = 1;
    OA_CHECK(phases::sim_local_allied_to_seat(game, 10) == 1);
}

struct SeatLog {
    KingdomsPlayerInfo infos[11]{};
    int info_calls = 0;
    int finish_calls = 0;
    void* finished = nullptr;
    bool null_info = false;
};

KingdomsPlayerInfo* info_for(void* context, KingdomsGame* /*game*/, int32_t seat) noexcept {
    auto& log = *static_cast<SeatLog*>(context);
    log.info_calls += 1;
    if (log.null_info)
        return nullptr;
    return &log.infos[seat];
}

void finish_seat(void* context, void* object) noexcept {
    auto& log = *static_cast<SeatLog*>(context);
    log.finish_calls += 1;
    log.finished = object;
}

void paint_seats(KingdomsGame& game, SeatLog& log) noexcept {
    for (int32_t seat = 0; seat < 11; ++seat) {
        std::memset(&game.players[seat], 0x22, sizeof(KingdomsPlayer));
        game.players[seat].index = static_cast<uint8_t>(seat);
        for (int32_t column = 0; column < 11; ++column) {
            game.players[seat].allied[column] = 0xab;
            phases::second_alliance_byte(game.players[seat], column) = 0xab;
        }
        std::memset(&log.infos[seat], 0x7e, sizeof(KingdomsPlayerInfo));
    }
}

void reset_counts(SeatLog& log) noexcept {
    log.info_calls = 0;
    log.finish_calls = 0;
    log.finished = nullptr;
    log.null_info = false;
}

void check_reset_seats() {
    KingdomsGame game{};
    SeatLog log{};
    int object = 0;
    phases::SeatHooks hooks{};
    hooks.context = &log;
    hooks.info_for = info_for;
    hooks.finish = finish_seat;

    paint_seats(game, log);
    hooks.info_for = nullptr;
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0u, &object, hooks) == &object);
    OA_CHECK(log.finish_calls == 1);
    OA_CHECK(log.finished == &object);
    OA_CHECK(log.info_calls == 0);
    OA_CHECK(game.players[0].allied[0] == 0xabu);
    hooks.info_for = info_for;

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 1u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 11);
    OA_CHECK(log.finish_calls == 1);
    for (int32_t seat = 0; seat < 11; ++seat) {
        OA_CHECK(game.players[seat].allied[seat] == 1u);
        OA_CHECK(phases::second_alliance_byte(game.players[seat], seat) == 1u);
        OA_CHECK(game.players[seat].allied[seat == 0 ? 1 : 0] == 0u);
        OA_CHECK(phases::info_alliance_mark(log.infos[seat]) == 4u);
        OA_CHECK(log.infos[seat].block_after_copied_word[1] == 0x7eu);
        OA_CHECK(game.players[seat].sync_flag[0] == 0x22u);
    }

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0x100u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 0);
    OA_CHECK(log.finish_calls == 1);
    OA_CHECK(game.players[4].allied[4] == 0xabu);

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0x101u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 11);
    OA_CHECK(log.finish_calls == 1);
    OA_CHECK(game.players[7].allied[7] == 1u);
    OA_CHECK(phases::info_alliance_mark(log.infos[7]) == 4u);
}

#ifndef _WIN32
int g_abort_case = -1;

void run_abort_case() {
    phases::PhaseClock clock{};
    phases::CycleSnapshots snapshots{};
    phases::PhaseClockHooks phase{};
    KingdomsPlayer seat{};
    KingdomsPlayerInfo info{};
    KingdomsGame game{};
    SeatLog seats{};
    phases::SeatHooks hooks{};
    hooks.context = &seats;
    hooks.finish = finish_seat;
    uint32_t state = 1u;
    phases::WeightPick table{};
    table.count = 2;
    table.total = 1.0f;
    switch (g_abort_case) {
    case 0:
        phases::sim_pick_by_weight(table, nullptr, state);
        break;
    case 1:
        table.count = 1;
        phases::sim_pick_by_weight(table, nullptr, state);
        break;
    case 2:
        phases::sim_accumulate_phase_cycles(clock, -1, phase);
        break;
    case 3:
        phases::sim_accumulate_phase_cycles(clock, 43, phase);
        break;
    case 4:
        clock.sampling = 1u;
        phases::sim_accumulate_phase_cycles(clock, 0, phase);
        break;
    case 5:
        clock.sample_count = 1;
        phases::sim_phase_sample_by_count(clock, -1);
        break;
    case 6:
        phases::sim_peak_phase_sample(clock, -1);
        break;
    case 7:
        phases::sim_peak_phase_sample(clock, 44);
        break;
    case 8:
        seat.index = 11;
        phases::sim_clear_seat_alliance(seat, info);
        break;
    case 9:
        seat.index = 255;
        phases::sim_clear_seat_alliance(seat, info);
        break;
    case 10:
        hooks.finish = nullptr;
        phases::sim_reset_seat_alliances(game, 0u, &state, hooks);
        break;
    case 11:
        hooks.info_for = nullptr;
        phases::sim_reset_seat_alliances(game, 1u, &state, hooks);
        break;
    case 12:
        hooks.info_for = info_for;
        seats.null_info = true;
        phases::sim_reset_seat_alliances(game, 1u, &state, hooks);
        break;
    case 13:
        game.local_seat = 11;
        phases::sim_local_allied_to_seat(game, 0);
        break;
    case 14:
        phases::sim_local_allied_to_seat(game, 11);
        break;
    case 15:
        phases::sim_local_allied_to_seat(game, -1);
        break;
    case 16:
        clock.phase_marks = 1u;
        phases::sim_calibrate_and_roll_phases(clock, snapshots, phase);
        break;
    case 17:
        clock.sampling = 1u;
        phases::sim_calibrate_and_roll_phases(clock, snapshots, phase);
        break;
    case 18: {
        PhaseLog raised{};
        raised.avail = 1;
        phase.context = &raised;
        phase.cycles_available = cycles_available;
        phase.current_thread = current_thread;
        phase.thread_priority = thread_priority;
        phase.set_thread_priority = set_thread_priority;
        phase.read_cycles = read_cycles;
        clock.phase_marks = 1u;
        phases::sim_calibrate_and_roll_phases(clock, snapshots, phase);
        break;
    }
    default:
        break;
    }
}

void expect_end(int which, const char* text) {
    g_abort_case = which;
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    if (pipe_fds[0] < 0)
        return;
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        run_abort_case();
        _exit(0);
    }
    close(pipe_fds[1]);
    if (child < 0) {
        close(pipe_fds[0]);
        OA_CHECK(child > 0);
        return;
    }
    char buffer[256] = {};
    std::size_t filled = 0;
    while (filled + 1 < sizeof buffer) {
        const ssize_t got = read(pipe_fds[0], buffer + filled, sizeof buffer - 1 - filled);
        if (got <= 0)
            break;
        filled += static_cast<std::size_t>(got);
    }
    close(pipe_fds[0]);
    buffer[filled] = '\0';
    int status = 0;
    OA_CHECK(waitpid(child, &status, 0) == child);
    OA_CHECK(std::strcmp(buffer, text) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

void check_ends() {
    expect_end(0, "not implemented: sim_pick_by_weight\n");
    expect_end(1, "not implemented: sim_pick_by_weight\n");
    expect_end(2, "not implemented: sim_accumulate_phase_cycles\n");
    expect_end(3, "not implemented: sim_accumulate_phase_cycles\n");
    expect_end(4, "not implemented: read_cycles\n");
    expect_end(5, "not implemented: sim_phase_sample_by_count\n");
    expect_end(6, "not implemented: sim_peak_phase_sample\n");
    expect_end(7, "not implemented: sim_peak_phase_sample\n");
    expect_end(8, "not implemented: sim_clear_seat_alliance\n");
    expect_end(9, "not implemented: sim_clear_seat_alliance\n");
    expect_end(10, "not implemented: finish\n");
    expect_end(11, "not implemented: info_for\n");
    expect_end(12, "not implemented: info_for\n");
    expect_end(13, "not implemented: sim_local_allied_to_seat\n");
    expect_end(14, "not implemented: sim_local_allied_to_seat\n");
    expect_end(15, "not implemented: sim_local_allied_to_seat\n");
    expect_end(16, "not implemented: cycles_available\n");
    expect_end(17, "not implemented: read_cycles\n");
    expect_end(18, "not implemented: wait_milliseconds\n");
}
#endif

} // namespace

int main() {
    check_names();
    check_reset();
    check_samples();
    check_peaks();
    check_roll();
    check_calibrate();
    check_accumulate();
    check_weights();
    check_clear_and_allied();
    check_reset_seats();
#ifndef _WIN32
    check_ends();
#endif
    std::printf("phases checks done\n");
    return oa::test::check_exit_status();
}
