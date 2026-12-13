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
using oa::kingdoms::oa_ref32;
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

bool bytes_are(const void* first, std::size_t size, uint8_t value) noexcept {
    const auto* bytes = static_cast<const unsigned char*>(first);
    for (std::size_t index = 0; index < size; ++index) {
        if (bytes[index] != value)
            return false;
    }
    return true;
}

void check_reset_keeps_bytes() {
    phases::PhaseClock clock{};
    std::memset(static_cast<void*>(&clock), 0xa5, sizeof clock);
    phases::CycleSnapshots snapshots{};
    phases::sim_reset_phase_timer(clock, snapshots);
    OA_CHECK(bytes_are(&clock.sample_lo, sizeof clock.sample_lo, 0xa5));
    OA_CHECK(bytes_are(&clock.sample_hi, sizeof clock.sample_hi, 0xa5));
    OA_CHECK(bytes_are(&clock.sum_lo, sizeof clock.sum_lo, 0xa5));
    OA_CHECK(bytes_are(&clock.sum_hi, sizeof clock.sum_hi, 0xa5));
    OA_CHECK(sizeof clock.published == 344u);
    OA_CHECK(bytes_are(clock.published, sizeof clock.published, 0xa5));
    OA_CHECK(sizeof clock.accum == 344u);
    OA_CHECK(bytes_are(clock.accum, sizeof clock.accum, 0xa5));
    OA_CHECK(bytes_are(&clock.phase_marks, sizeof clock.phase_marks, 0xa5));
    OA_CHECK(bytes_are(&clock.gap, sizeof clock.gap, 0xa5));
    OA_CHECK(sizeof clock.history == 7040u);
    OA_CHECK(bytes_are(clock.history, sizeof clock.history, 0));
    OA_CHECK(sizeof clock.held == 172u);
    OA_CHECK(bytes_are(clock.held, sizeof clock.held, 0));
}

void check_reset() {
    phases::PhaseClock clock{};
    clock.cycles_lo = 9u;
    clock.cycles_hi = 9u;
    clock.calibrated = 9u;
    clock.sampling = 9u;
    clock.sample_count = 9;
    clock.sample_index = 9;
    clock.sample_lo = 0xa5a5a5a5u;
    clock.sample_hi = 0xa5a5a5a5u;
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
    OA_CHECK(clock.sample_lo == 0xa5a5a5a5u);
    OA_CHECK(clock.sample_hi == 0xa5a5a5a5u);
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

    set_qword(clock.cycles_lo, clock.cycles_hi, 5u);
    clock.sample_count = 40;
    set_sample(clock.published[0], 329127);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 1645634999);

    set_qword(clock.cycles_lo, clock.cycles_hi, 40u);
    clock.sample_count = 40;
    set_sample(clock.published[0], 2945996);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 1841247500);

    set_qword(clock.cycles_lo, clock.cycles_hi, 3u);
    clock.sample_count = 1;
    set_sample(clock.published[0], 2);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 666666);
    set_sample(clock.published[0], -2);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == -666666);

    set_qword(clock.cycles_lo, clock.cycles_hi, 0x100000000u);
    set_sample(clock.published[0], 0x100000000);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 1000000);
    set_qword(clock.cycles_lo, clock.cycles_hi, 0x200000001u);
    set_sample(clock.published[0], 0x300000000);
    OA_CHECK(phases::sim_phase_sample_by_count(clock, 0) == 1499999);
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

    phases::PhaseClock wide{};
    wide.history[0][7].low = 5u;
    wide.history[1][7].low = 0x80000000u;
    OA_CHECK(phases::sim_peak_phase_sample(wide, 7) == -2147483647 - 1);
    OA_CHECK(phases::sim_peak_phase_cycles_div_250(wide, 7) == -8589934);
    wide.history[0][7].low = 0xfffffff0u;
    wide.history[1][7].low = 0x7fffffffu;
    OA_CHECK(phases::sim_peak_phase_sample(wide, 7) == -16);
    OA_CHECK(phases::sim_peak_phase_cycles_div_250(wide, 7) == 0);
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
    uint8_t avail = 0;
    uintptr_t thread_ids[3] = {0x11u, 0x22u, 0x33u};
    uint64_t cycles[3] = {1000u, 2500u, 9000u};
};

void push_call(PhaseLog& log, int kind, uintptr_t thread, int32_t extra) noexcept {
    if (log.count < 16)
        log.seen[log.count] = PhaseLog::Seen{kind, thread, extra};
    log.count += 1;
}

uint8_t cycles_available(void* context) noexcept {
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
    OA_CHECK(clock.sample_lo == 0u);
    OA_CHECK(clock.sample_hi == 0u);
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

    phases::PhaseClock reached{};
    reached.sample_count = 3;
    reached.sample_index = 2;
    set_qword(reached.cycles_lo, reached.cycles_hi, 1u);
    set_signed(reached.sum_lo, reached.sum_hi, 99);
    set_sample(reached.accum[0], 7);
    phases::CycleSnapshots reached_snaps{};
    phases::sim_calibrate_and_roll_phases(reached, reached_snaps, hooks);
    OA_CHECK(reached.sample_index == 0);
    OA_CHECK(reached.sum_lo == 7u);
    OA_CHECK(reached.sum_hi == 0u);
    OA_CHECK(reached.published[0].low == 7u);
    OA_CHECK(reached.published[0].high == 0u);

    phases::PhaseClock carried{};
    carried.sample_count = 1;
    carried.sample_index = -1;
    set_qword(carried.cycles_lo, carried.cycles_hi, 1u);
    set_qword(carried.sample_lo, carried.sample_hi, 0x1234567800000077u);
    set_sample(carried.accum[0], 0xffffffff);
    set_sample(carried.accum[1], 1);
    set_sample(carried.accum[2], 0x500000008);
    phases::CycleSnapshots carried_snaps{};
    phases::sim_calibrate_and_roll_phases(carried, carried_snaps, hooks);
    OA_CHECK(carried.sum_lo == 8u);
    OA_CHECK(carried.sum_hi == 6u);
    OA_CHECK(carried.published[2].low == 8u);
    OA_CHECK(carried.published[2].high == 5u);
    OA_CHECK(carried.accum[2].low == 0u);
    OA_CHECK(carried.accum[2].high == 0u);
    OA_CHECK(carried.sample_lo == 0u);
    OA_CHECK(carried.sample_hi == 0u);
    OA_CHECK(carried.history[19][43].low == 8000000u);
    OA_CHECK(carried.history[19][43].high == 0u);
}

void check_calibrate() {
    phases::PhaseClock clock{};
    phases::CycleSnapshots snapshots{};
    snapshots.live[2] = 4u;
    clock.phase_marks = 1u;
    clock.sample_index = 4;
    clock.sample_count = 10;
    PhaseLog log{};
    log.avail = 0x55;
    phases::sim_calibrate_and_roll_phases(clock, snapshots, phase_hooks(log));
    OA_CHECK(clock.calibrated == 1u);
    OA_CHECK(clock.sampling == 0x55u);
    OA_CHECK(clock.cycles_lo == 1500u);
    OA_CHECK(clock.cycles_hi == 0u);
    OA_CHECK(clock.sample_lo == 9000u);
    OA_CHECK(clock.sample_hi == 0u);
    OA_CHECK(clock.sample_index == 5);
    OA_CHECK(snapshots.live[2] == 4u);
    OA_CHECK(log.count == 11);
    const PhaseLog::Seen want[] = {
        {1, 0u, 0x55},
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
    masked.avail = 0;
    phases::CycleSnapshots quiet_snaps{};
    phases::sim_calibrate_and_roll_phases(quiet, quiet_snaps, phase_hooks(masked));
    OA_CHECK(quiet.calibrated == 1u);
    OA_CHECK(quiet.sampling == 0u);
    OA_CHECK(quiet.sample_lo == 0u);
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
    OA_CHECK(again.sample_lo == 1000u);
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

    phases::PhaseClock long_wait{};
    long_wait.phase_marks = 1u;
    long_wait.sample_index = 4;
    long_wait.sample_count = 10;
    PhaseLog wide{};
    wide.avail = 1;
    wide.cycles[1] = 0x1000003edu;
    phases::CycleSnapshots long_snaps{};
    phases::sim_calibrate_and_roll_phases(long_wait, long_snaps, phase_hooks(wide));
    OA_CHECK(long_wait.sampling == 1u);
    OA_CHECK(long_wait.cycles_lo == 5u);
    OA_CHECK(long_wait.cycles_hi == 1u);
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
    set_qword(clock.sample_lo, clock.sample_hi, 10u);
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
    OA_CHECK(clock.sample_lo == 25u);

    clock.held[3] = 1u;
    set_sample(clock.accum[3], 3);
    probe.now = 40u;
    probe.reads = 0;
    phases::sim_accumulate_phase_cycles(clock, 3, hooks);
    OA_CHECK(clock.accum[3].low == 3u);
    OA_CHECK(clock.sample_lo == 40u);

    clock.held[3] = 0u;
    set_qword(clock.sample_lo, clock.sample_hi, 10u);
    set_sample(clock.accum[3], 0);
    probe.now = 4u;
    phases::sim_accumulate_phase_cycles(clock, 3, hooks);
    OA_CHECK(clock.accum[3].low == 0xfffffffau);
    OA_CHECK(clock.accum[3].high == 0xffffffffu);

    set_sample(clock.accum[42], 2);
    set_qword(clock.sample_lo, clock.sample_hi, 1u);
    probe.now = 6u;
    phases::sim_accumulate_phase_cycles(clock, 42, hooks);
    OA_CHECK(clock.accum[42].low == 7u);

    clock.sampling = 0u;
    probe.reads = 0;
    set_qword(clock.sample_lo, clock.sample_hi, 11u);
    phases::PhaseClockHooks none{};
    phases::sim_accumulate_phase_cycles(clock, 3, none);
    OA_CHECK(probe.reads == 0);
    OA_CHECK(clock.sample_lo == 11u);
    OA_CHECK(clock.accum[3].low == 0xfffffffau);

    phases::PhaseClock wide{};
    wide.sampling = 1u;
    set_qword(wide.sample_lo, wide.sample_hi, 10u);
    set_sample(wide.accum[3], 0xffffffff);
    probe.now = 0x20000000bu;
    phases::sim_accumulate_phase_cycles(wide, 3, hooks);
    OA_CHECK(wide.accum[3].low == 0u);
    OA_CHECK(wide.accum[3].high == 3u);
    OA_CHECK(wide.sample_lo == 0xbu);
    OA_CHECK(wide.sample_hi == 2u);

    phases::PhaseClock kept{};
    kept.sampling = 1u;
    kept.held[3] = 1u;
    set_qword(kept.sample_lo, kept.sample_hi, 10u);
    set_sample(kept.accum[3], 0xffffffff);
    phases::sim_accumulate_phase_cycles(kept, 3, hooks);
    OA_CHECK(kept.accum[3].low == 0xffffffffu);
    OA_CHECK(kept.accum[3].high == 0u);
    OA_CHECK(kept.sample_lo == 0xbu);
    OA_CHECK(kept.sample_hi == 2u);

    phases::PhaseClock off{};
    std::memset(static_cast<void*>(&off), 0x5a, sizeof off);
    off.sampling = 0u;
    phases::PhaseClock before{};
    std::memcpy(static_cast<void*>(&before), &off, sizeof before);
    probe.reads = 0;
    phases::sim_accumulate_phase_cycles(off, -1, hooks);
    OA_CHECK(probe.reads == 0);
    OA_CHECK(std::memcmp(&before, &off, sizeof off) == 0);
    phases::sim_accumulate_phase_cycles(off, 43, hooks);
    OA_CHECK(probe.reads == 0);
    OA_CHECK(std::memcmp(&before, &off, sizeof off) == 0);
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
    table.count = 3;
    const float walked[] = {40.0f, 5.0f, 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, walked, state) == 1);
    OA_CHECK(state == 2745024u);

    state = 1u;
    table.count = 2;
    const float past[] = {1.0f, 1.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, past, state) == 1);

    state = 1u;
    const float unordered[] = {std::bit_cast<float>(uint32_t{0x7fc00000u}), 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, unordered, state) == 0);

    state = 1u;
    table.total = std::bit_cast<float>(uint32_t{0x7fc00000u});
    const float ordered[] = {1.0f, 100.0f};
    OA_CHECK(phases::sim_pick_by_weight(table, ordered, state) == 0);

    state = 30091u;
    table.count = 3;
    table.total = std::bit_cast<float>(uint32_t{0x3dcccccdu});
    const float narrow[] = {
        std::bit_cast<float>(uint32_t{0x3dcccb33u}),
        std::bit_cast<float>(uint32_t{0x3089705fu}),
        100.0f,
    };
    OA_CHECK(phases::sim_pick_by_weight(table, narrow, state) == 2);
    OA_CHECK(state == 2147428898u);

    state = 1u;
    table.total = 32768.0f;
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
        OA_CHECK(phases::second_alliance_row(seat).allied[column] == want);
    }
    OA_CHECK(phases::info_alliance_mark(info).mark == 4u);
    OA_CHECK(info.copied_word == 0x7e7eu);
    OA_CHECK(info.version == 0x7e7eu);
    OA_CHECK(seat.sync_flag[0] == 0x3cu);
    OA_CHECK(seat.pos_tick == static_cast<int32_t>(0x3c3c3c3c));

    std::memset(&seat, 0x3c, sizeof seat);
    seat.index = 10;
    phases::sim_clear_seat_alliance(seat, info);
    OA_CHECK(seat.allied[10] == 1u);
    OA_CHECK(phases::second_alliance_row(seat).allied[10] == 1u);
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
    oa_ref32 links[11]{};
    int info_calls = 0;
    bool null_info = false;
};

// Link the test stores in a seat for info block `block`.
oa_ref32 link_of(int32_t block) noexcept {
    return 0x00a00000u + static_cast<oa_ref32>(block) * 0x94u;
}

KingdomsPlayerInfo* info_for(void* context, oa_ref32 player_info) noexcept {
    auto& log = *static_cast<SeatLog*>(context);
    if (log.info_calls < 11)
        log.links[log.info_calls] = player_info;
    log.info_calls += 1;
    if (log.null_info)
        return nullptr;
    for (int32_t block = 0; block < 11; ++block) {
        if (player_info == link_of(block))
            return &log.infos[block];
    }
    return nullptr;
}

void paint_seats(KingdomsGame& game, SeatLog& log) noexcept {
    for (int32_t seat = 0; seat < 11; ++seat) {
        std::memset(&game.players[seat], 0x22, sizeof(KingdomsPlayer));
        game.players[seat].index = static_cast<uint8_t>(seat);
        game.players[seat].player_info = link_of(10 - seat);
        for (int32_t column = 0; column < 11; ++column) {
            game.players[seat].allied[column] = 0xab;
            phases::second_alliance_row(game.players[seat]).allied[column] = 0xab;
        }
        std::memset(&log.infos[seat], 0x7e, sizeof(KingdomsPlayerInfo));
    }
}

void reset_counts(SeatLog& log) noexcept {
    log.info_calls = 0;
    log.null_info = false;
    for (int32_t call = 0; call < 11; ++call)
        log.links[call] = 0u;
}

void check_reset_seats() {
    KingdomsGame game{};
    SeatLog log{};
    int object = 0;
    phases::SeatHooks hooks{};
    hooks.context = &log;

    paint_seats(game, log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 0);
    OA_CHECK(game.players[0].allied[0] == 0xabu);
    hooks.info_for = info_for;

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 1u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 11);
    for (int32_t seat = 0; seat < 11; ++seat) {
        OA_CHECK(game.players[seat].allied[seat] == 1u);
        OA_CHECK(phases::second_alliance_row(game.players[seat]).allied[seat] == 1u);
        OA_CHECK(game.players[seat].allied[seat == 0 ? 1 : 0] == 0u);
        OA_CHECK(log.links[seat] == 0x00a00000u + static_cast<oa_ref32>(10 - seat) * 0x94u);
        OA_CHECK(phases::info_alliance_mark(log.infos[seat]).mark == 4u);
        OA_CHECK(log.infos[seat].copied_word == 0x7e7eu);
        OA_CHECK(log.infos[seat].version == 0x7e7eu);
        OA_CHECK(game.players[seat].sync_flag[0] == 0x22u);
    }

    paint_seats(game, log);
    reset_counts(log);
    game.players[0].player_info = link_of(9);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 1u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 11);
    OA_CHECK(log.links[0] == 0x00a00534u);
    OA_CHECK(log.links[1] == 0x00a00534u);
    OA_CHECK(log.links[10] == 0x00a00000u);
    for (int32_t block = 0; block < 10; ++block)
        OA_CHECK(phases::info_alliance_mark(log.infos[block]).mark == 4u);
    OA_CHECK(phases::info_alliance_mark(log.infos[10]).mark == 0x7eu);

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0x100u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 0);
    OA_CHECK(game.players[4].allied[4] == 0xabu);

    paint_seats(game, log);
    reset_counts(log);
    OA_CHECK(phases::sim_reset_seat_alliances(game, 0x101u, &object, hooks) == &object);
    OA_CHECK(log.info_calls == 11);
    OA_CHECK(game.players[7].allied[7] == 1u);
    OA_CHECK(phases::info_alliance_mark(log.infos[3]).mark == 4u);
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
    CycleProbe probe{};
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
        clock.sampling = 1u;
        phase.context = &probe;
        phase.read_cycles = probe_cycles;
        phases::sim_accumulate_phase_cycles(clock, -1, phase);
        break;
    case 3:
        clock.sampling = 1u;
        phase.context = &probe;
        phase.read_cycles = probe_cycles;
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
        hooks.info_for = nullptr;
        phases::sim_reset_seat_alliances(game, 1u, &state, hooks);
        break;
    case 11:
        hooks.info_for = info_for;
        seats.null_info = true;
        phases::sim_reset_seat_alliances(game, 1u, &state, hooks);
        break;
    case 12:
        game.local_seat = 11;
        phases::sim_local_allied_to_seat(game, 0);
        break;
    case 13:
        phases::sim_local_allied_to_seat(game, 11);
        break;
    case 14:
        phases::sim_local_allied_to_seat(game, -1);
        break;
    case 15:
        clock.phase_marks = 1u;
        phases::sim_calibrate_and_roll_phases(clock, snapshots, phase);
        break;
    case 16:
        clock.sampling = 1u;
        phases::sim_calibrate_and_roll_phases(clock, snapshots, phase);
        break;
    case 17: {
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
    expect_end(10, "not implemented: info_for\n");
    expect_end(11, "not implemented: info_for\n");
    expect_end(12, "not implemented: sim_local_allied_to_seat\n");
    expect_end(13, "not implemented: sim_local_allied_to_seat\n");
    expect_end(14, "not implemented: sim_local_allied_to_seat\n");
    expect_end(15, "not implemented: cycles_available\n");
    expect_end(16, "not implemented: read_cycles\n");
    expect_end(17, "not implemented: wait_milliseconds\n");
}
#endif

} // namespace

int main() {
    check_names();
    check_reset();
    check_reset_keeps_bytes();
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
