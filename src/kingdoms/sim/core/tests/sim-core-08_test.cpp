// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Remote path bits and allied seat marks.

#include "oa/kingdoms/sim/core.hpp"

#include "oa/test/check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#ifndef _WIN32
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using oa::kingdoms::KingdomsGame;
using oa::kingdoms::KingdomsNetPlayerSetup;
using oa::kingdoms::KingdomsPlayer;
using oa::kingdoms::KingdomsUnit;
using oa::kingdoms::sim::core::remote::AlliedHooks;
using oa::kingdoms::sim::core::remote::BitCursor;
using oa::kingdoms::sim::core::remote::MapCoordBits;
using oa::kingdoms::sim::core::remote::MotionBitHooks;
using oa::kingdoms::sim::core::remote::MotionMarks;
using oa::kingdoms::sim::core::remote::RemotePath;
using oa::kingdoms::sim::core::remote::sim_mark_allied_team_bytes;
using oa::kingdoms::sim::core::remote::sim_unpack_motion_bits;

struct Bits {
    std::vector<int> bits;

    void add(uint32_t value, int width) {
        for (int i = 0; i < width; ++i)
            bits.push_back(static_cast<int>((value >> i) & 1u));
    }

    std::vector<uint32_t> words() const {
        std::vector<uint32_t> out;
        std::size_t at = 0;
        while (at < bits.size() || out.size() < 2) {
            uint32_t word = 0;
            for (int b = 0; b < 32; ++b) {
                if (at + static_cast<std::size_t>(b) < bits.size() &&
                    bits[at + static_cast<std::size_t>(b)] != 0)
                    word |= 1u << b;
            }
            out.push_back(word);
            at += 32;
            if (at >= bits.size() && out.size() >= 2)
                break;
        }
        return out;
    }
};

struct ReadState {
    std::vector<int32_t> counts;
    int forced = 0;
    int32_t forced_value = 0;
    int used_forced = 0;
    MapCoordBits* widths = nullptr;
    int32_t later_horizontal = -1;
    int32_t later_vertical = -1;
};

uint32_t low_mask(uint32_t count) {
    return (1u << (count & 31u)) - 1u;
}

uint32_t fake_read_bits(void* context, BitCursor& cursor, int32_t bit_count) {
    auto* state = static_cast<ReadState*>(context);
    state->counts.push_back(bit_count);
    if (state->widths != nullptr && state->counts.size() == 1) {
        if (state->later_horizontal >= 0)
            state->widths->horizontal = state->later_horizontal;
        if (state->later_vertical >= 0)
            state->widths->vertical = state->later_vertical;
    }
    if (state->used_forced < state->forced) {
        state->used_forced += 1;
        return static_cast<uint32_t>(state->forced_value);
    }
    const uint32_t count = static_cast<uint32_t>(bit_count);
    const int32_t bit = cursor.bit_index;
    const int32_t index = cursor.word_index;
    if (static_cast<uint32_t>(bit) + count < 32u) {
        const uint32_t value =
            (cursor.words[index] >> (static_cast<uint32_t>(bit) & 31u)) & low_mask(count);
        cursor.bit_index = bit + static_cast<int32_t>(count);
        return value;
    }
    if (bit == 0) {
        const uint32_t value = cursor.words[index];
        cursor.word_index = index + 1;
        return value;
    }
    const uint32_t remaining = 32u - static_cast<uint32_t>(bit);
    const uint32_t low = (cursor.words[index] >> bit) & low_mask(remaining);
    const uint32_t leftover = count - remaining;
    const uint32_t high = cursor.words[index + 1] & low_mask(leftover);
    cursor.word_index = index + 1;
    cursor.bit_index = static_cast<int32_t>(leftover);
    return low | (high << (remaining & 31u));
}

struct Unpack {
    RemotePath path{};
    MotionMarks motion{};
    BitCursor cursor{};
    MapCoordBits widths{};
    KingdomsUnit unit{};
    ReadState state{};
    std::vector<uint32_t> words;
};

Unpack run_unpack(
    const Bits& bits,
    int32_t bit_index,
    int16_t footprint_x,
    int16_t footprint_z,
    int32_t horizontal,
    int32_t vertical,
    uint16_t mode,
    uint16_t mark,
    uint32_t hold
) {
    Unpack out;
    out.words = bits.words();
    out.cursor.words = out.words.data();
    out.cursor.bit_index = bit_index;
    out.widths.horizontal = horizontal;
    out.widths.vertical = vertical;
    out.unit.footprint_x = footprint_x;
    out.unit.footprint_z = footprint_z;
    out.motion.mode = mode;
    out.motion.mark = mark;
    out.motion.step_hold = hold;
    out.state.widths = &out.widths;
    MotionBitHooks hooks;
    hooks.context = &out.state;
    hooks.read_bits = fake_read_bits;
    sim_unpack_motion_bits(out.path, out.unit, out.motion, out.cursor, out.widths, hooks);
    return out;
}

void expect_counts(const ReadState& state, std::span<const int32_t> counts) {
    OA_CHECK(state.counts.size() == counts.size());
    for (std::size_t i = 0; i < counts.size() && i < state.counts.size(); ++i)
        OA_CHECK(state.counts[i] == counts[i]);
}

void check_clear() {
    Bits bits;
    bits.add(0, 8);
    const Unpack got = run_unpack(bits, 0, 0, 0, 12, 12, 0xFFFF, 0xABCD, 0x11111111);
    const int32_t counts[] = {2};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.count == 0);
    OA_CHECK(got.path.extra_present == 0);
    OA_CHECK(got.path.extra_value == 0);
    OA_CHECK(got.motion.mode == 0xFFEB);
    OA_CHECK(got.motion.mark == 0xABCD);
    OA_CHECK(got.motion.step_hold == 0);
    OA_CHECK(got.cursor.word_index == 0);
    OA_CHECK(got.cursor.bit_index == 5);
}

void check_lead_and_marked_bits() {
    Bits lead;
    lead.add(1, 1);
    lead.add(0, 1);
    lead.add(0, 2);
    lead.add(0, 1);
    const Unpack led = run_unpack(lead, 0, 0, 0, 12, 12, 0, 0xABCD, 0x11111111);
    OA_CHECK(led.motion.mode == 0x0004);
    OA_CHECK(led.motion.mark == 0xABCD);
    OA_CHECK(led.motion.step_hold == 0);

    Bits marked;
    marked.add(0, 1);
    marked.add(0, 1);
    marked.add(0, 2);
    marked.add(1, 1);
    marked.add(0xA5, 8);
    const Unpack mark = run_unpack(marked, 0, 0, 0, 12, 12, 0, 0xABCD, 0x11111111);
    OA_CHECK(mark.motion.mode == 0x0010);
    OA_CHECK(mark.motion.mark == 0xA500);
    OA_CHECK(mark.motion.step_hold == 0);

    Bits both_clear;
    both_clear.add(0, 8);
    const Unpack cleared = run_unpack(both_clear, 0, 0, 0, 12, 12, 0xFFFF, 0xABCD, 0x11111111);
    OA_CHECK(cleared.motion.mode == 0xFFEB);
}

void check_extra() {
    Bits bits;
    bits.add(0, 1);
    bits.add(1, 1);
    bits.add(0xA1B2C3D4, 32);
    bits.add(0, 2);
    bits.add(0, 1);
    const Unpack got = run_unpack(bits, 0, 0, 0, 12, 12, 0xFFFF, 0xABCD, 0x11111111);
    const int32_t counts[] = {32, 2};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.extra_present == 1);
    OA_CHECK(static_cast<uint32_t>(got.path.extra_value) == 0xA1B2C3D4u);
    OA_CHECK(got.path.count == 0);
    OA_CHECK(got.motion.mode == 0xFFEB);
    OA_CHECK(got.motion.mark == 0xABCD);
    OA_CHECK(got.cursor.word_index == 1);
    OA_CHECK(got.cursor.bit_index == 5);
}

void check_mixed_and_duplicate() {
    Bits bits;
    bits.add(1, 1);
    bits.add(0, 1);
    bits.add(3, 2);
    bits.add(1, 1);
    bits.add(0x1234, 16);
    bits.add(1, 1);
    bits.add(0xABCD, 16);
    bits.add(0, 1);
    bits.add(0x0010, 12);
    bits.add(0, 1);
    bits.add(0x0002, 12);
    bits.add(1, 1);
    bits.add(0x0128, 16);
    bits.add(1, 1);
    bits.add(0x0018, 16);
    bits.add(1, 1);
    bits.add(0xA5, 8);
    const Unpack got = run_unpack(bits, 0, 5, 0x7FFF, 12, 12, 0xFFFF, 0xABCD, 0x11111111);
    const int32_t counts[] = {2, 16, 16, 12, 12, 16, 16, 8};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.count == 2);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x1234);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0xABCD);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].x) == 0x0128);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].z) == 0x0018);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].x) == 0x0128);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].z) == 0x0018);
    OA_CHECK(got.path.extra_present == 0);
    OA_CHECK(got.motion.mode == 0xFFFF);
    OA_CHECK(got.motion.mark == 0xA500);
    OA_CHECK(got.motion.step_hold == 0);
    OA_CHECK(got.cursor.word_index == 3);
    OA_CHECK(got.cursor.bit_index == 11);
}

void check_same_point_not_counted() {
    Bits bits;
    bits.add(0, 1);
    bits.add(0, 1);
    bits.add(2, 2);
    bits.add(1, 1);
    bits.add(0x1111, 16);
    bits.add(1, 1);
    bits.add(0x2222, 16);
    bits.add(1, 1);
    bits.add(0x1111, 16);
    bits.add(1, 1);
    bits.add(0x2222, 16);
    bits.add(0, 1);
    const Unpack got = run_unpack(bits, 0, 0, 0, 12, 12, 0, 0, 0);
    OA_CHECK(got.path.count == 1);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x1111);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0x2222);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].x) == 0x1111);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].z) == 0x2222);
}

void check_delta_low_half() {
    Bits bits;
    bits.add(0, 1);
    bits.add(0, 1);
    bits.add(1, 2);
    bits.add(0, 1);
    bits.add(0x7FFF, 16);
    bits.add(0, 1);
    bits.add(0x0001, 16);
    bits.add(0, 1);
    const Unpack got = run_unpack(bits, 0, 1, -1, 16, 16, 0xFFFF, 0xABCD, 0x11111111);
    const int32_t counts[] = {2, 16, 16};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.count == 1);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0xFFF8);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0x0008);
    OA_CHECK(got.motion.mode == 0xFFEB);
    OA_CHECK(got.cursor.word_index == 1);
    OA_CHECK(got.cursor.bit_index == 7);
}

void check_bit_wrap() {
    Bits bits;
    for (int i = 0; i < 30; ++i)
        bits.add(0, 1);
    bits.add(1, 1);
    bits.add(1, 1);
    bits.add(0x01020304, 32);
    bits.add(1, 2);
    bits.add(1, 1);
    bits.add(0x00FF, 16);
    bits.add(1, 1);
    bits.add(0xFF00, 16);
    bits.add(0, 1);
    const Unpack got = run_unpack(bits, 30, 0, 0, 12, 12, 0xFFFF, 0xABCD, 0x11111111);
    const int32_t counts[] = {32, 2, 16, 16};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.extra_present == 1);
    OA_CHECK(static_cast<uint32_t>(got.path.extra_value) == 0x01020304u);
    OA_CHECK(got.path.count == 1);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x00FF);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0xFF00);
    OA_CHECK(got.motion.mode == 0xFFEF);
    OA_CHECK(got.motion.mark == 0xABCD);
    OA_CHECK(got.cursor.word_index == 3);
    OA_CHECK(got.cursor.bit_index == 5);
}

void check_count_clamp_and_negative() {
    Bits points;
    points.add(0, 1);
    points.add(0, 1);
    points.add(1, 1);
    points.add(0x0001, 16);
    points.add(1, 1);
    points.add(0x0002, 16);
    points.add(1, 1);
    points.add(0x0003, 16);
    points.add(1, 1);
    points.add(0x0004, 16);
    points.add(1, 1);
    points.add(0x0005, 16);
    points.add(1, 1);
    points.add(0x0006, 16);
    points.add(0, 1);
    Unpack clamped;
    clamped.words = points.words();
    clamped.cursor.words = clamped.words.data();
    clamped.widths.horizontal = 12;
    clamped.widths.vertical = 12;
    clamped.state.forced = 1;
    clamped.state.forced_value = 4;
    MotionBitHooks hooks;
    hooks.context = &clamped.state;
    hooks.read_bits = fake_read_bits;
    sim_unpack_motion_bits(
        clamped.path, clamped.unit, clamped.motion, clamped.cursor, clamped.widths, hooks
    );
    OA_CHECK(clamped.path.count == 3);
    OA_CHECK(clamped.state.counts.size() == 7);
    OA_CHECK(static_cast<uint16_t>(clamped.path.points[0].x) == 0x0001);
    OA_CHECK(static_cast<uint16_t>(clamped.path.points[2].z) == 0x0006);

    Bits none;
    none.add(0, 4);
    Unpack negative;
    negative.words = none.words();
    negative.cursor.words = negative.words.data();
    negative.state.forced = 1;
    negative.state.forced_value = -1;
    hooks.context = &negative.state;
    sim_unpack_motion_bits(
        negative.path, negative.unit, negative.motion, negative.cursor, negative.widths, hooks
    );
    OA_CHECK(negative.path.count == 0);
    OA_CHECK(negative.state.counts.size() == 1);
}

void check_widths_reread() {
    Bits bits;
    bits.add(0, 1);
    bits.add(0, 1);
    bits.add(1, 2);
    bits.add(0, 1);
    bits.add(0x0011, 9);
    bits.add(0, 1);
    bits.add(0x0012, 5);
    bits.add(0, 1);
    Unpack got;
    got.words = bits.words();
    got.cursor.words = got.words.data();
    got.widths.horizontal = 12;
    got.widths.vertical = 12;
    got.state.widths = &got.widths;
    got.state.later_horizontal = 9;
    got.state.later_vertical = 5;
    MotionBitHooks hooks;
    hooks.context = &got.state;
    hooks.read_bits = fake_read_bits;
    sim_unpack_motion_bits(got.path, got.unit, got.motion, got.cursor, got.widths, hooks);
    const int32_t counts[] = {2, 9, 5};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.count == 1);
}

Unpack start_filled(const Bits& bits) {
    Unpack out;
    out.words = bits.words();
    std::memset(static_cast<void*>(&out.path), 0x5A, sizeof out.path);
    out.widths.horizontal = 12;
    out.widths.vertical = 12;
    return out;
}

void finish_unpack(Unpack& out, uint32_t (*read)(void*, BitCursor&, int32_t)) {
    out.cursor.words = out.words.data();
    out.state.widths = &out.widths;
    MotionBitHooks hooks;
    hooks.context = &out.state;
    hooks.read_bits = read;
    sim_unpack_motion_bits(out.path, out.unit, out.motion, out.cursor, out.widths, hooks);
}

void check_clear_extra_overwrites() {
    Bits bits;
    bits.add(0, 8);
    Unpack got = start_filled(bits);
    finish_unpack(got, fake_read_bits);
    OA_CHECK(got.path.count == 0);
    OA_CHECK(got.path.extra_present == 0);
    OA_CHECK(got.path.extra_value == 0);
    for (int i = 0; i < 3; ++i) {
        OA_CHECK(static_cast<uint16_t>(got.path.points[i].x) == 0x5A5A);
        OA_CHECK(static_cast<uint16_t>(got.path.points[i].z) == 0x5A5A);
    }
}

void add_absolute(Bits& bits, uint32_t x, uint32_t z) {
    bits.add(1, 1);
    bits.add(x, 16);
    bits.add(1, 1);
    bits.add(z, 16);
}

void check_duplicate_then_new_point() {
    Bits bits;
    bits.add(0, 2);
    bits.add(3, 2);
    add_absolute(bits, 0x1111, 0x2222);
    add_absolute(bits, 0x1111, 0x2222);
    add_absolute(bits, 0x3333, 0x4444);
    bits.add(0, 1);
    Unpack got = start_filled(bits);
    finish_unpack(got, fake_read_bits);
    OA_CHECK(got.path.count == 2);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x1111);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0x2222);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].x) == 0x3333);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].z) == 0x4444);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].x) == 0x5A5A);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].z) == 0x5A5A);
    OA_CHECK(got.cursor.word_index == 3);
    OA_CHECK(got.cursor.bit_index == 11);
}

void check_one_word_differs() {
    Bits bits;
    bits.add(0, 2);
    bits.add(3, 2);
    add_absolute(bits, 0x1111, 0x2222);
    add_absolute(bits, 0x1111, 0x3333);
    add_absolute(bits, 0x4444, 0x3333);
    bits.add(0, 1);
    Unpack got = start_filled(bits);
    finish_unpack(got, fake_read_bits);
    OA_CHECK(got.path.count == 3);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x1111);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0x2222);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].x) == 0x1111);
    OA_CHECK(static_cast<uint16_t>(got.path.points[1].z) == 0x3333);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].x) == 0x4444);
    OA_CHECK(static_cast<uint16_t>(got.path.points[2].z) == 0x3333);
}

uint32_t fake_read_narrowing(void* context, BitCursor& cursor, int32_t bit_count) {
    auto* state = static_cast<ReadState*>(context);
    const uint32_t value = fake_read_bits(context, cursor, bit_count);
    if (state->counts.size() == 2) {
        state->widths->horizontal = 9;
        state->widths->vertical = 5;
    }
    return value;
}

void check_vertical_count_read_after_x() {
    Bits bits;
    bits.add(0, 2);
    bits.add(1, 2);
    bits.add(0, 1);
    bits.add(0x011, 12);
    bits.add(0, 1);
    bits.add(0x12, 5);
    bits.add(0, 1);
    Unpack got = start_filled(bits);
    finish_unpack(got, fake_read_narrowing);
    const int32_t counts[] = {2, 12, 5};
    expect_counts(got.state, counts);
    OA_CHECK(got.path.count == 1);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].x) == 0x0110);
    OA_CHECK(static_cast<uint16_t>(got.path.points[0].z) == 0x0120);
    OA_CHECK(got.cursor.word_index == 0);
    OA_CHECK(got.cursor.bit_index == 24);
}

struct AllyCall {
    int32_t seat{};
    int32_t start{};
    int32_t result{};
};

struct AllyLog {
    uint8_t side[10]{};
    uint8_t status[10]{};
    KingdomsNetPlayerSetup* setup[10]{};
    int info_calls = 0;
    int next_calls = 0;
    bool continued = false;
    std::vector<int> order;
    std::vector<AllyCall> calls;
};

oa::kingdoms::KingdomsPlayerInfo* fake_info_for(void* context, oa::kingdoms::oa_ref32) {
    auto* log = static_cast<AllyLog*>(context);
    log->info_calls += 1;
    return nullptr;
}

KingdomsNetPlayerSetup* fake_setup_for(void* context, KingdomsGame&, int32_t seat) {
    auto* log = static_cast<AllyLog*>(context);
    return log->setup[seat];
}

int32_t fake_next(void* context, int32_t seat, int32_t start) {
    auto* log = static_cast<AllyLog*>(context);
    log->order.push_back(1);
    log->next_calls += 1;
    if (log->next_calls > 40) {
        log->continued = true;
        return -1;
    }
    int32_t found = -1;
    if (start < 10) {
        const uint8_t mine = log->side[seat];
        for (int32_t i = start; i < 10; ++i) {
            const uint8_t side = log->side[i];
            const uint8_t status = log->status[i];
            if (side == mine && status != 0 && side != 4) {
                found = i;
                break;
            }
            if (i == seat) {
                found = i;
                break;
            }
        }
    }
    log->calls.push_back(AllyCall{seat, start, found});
    return found;
}

struct SeatTable {
    std::unique_ptr<KingdomsGame> game = std::make_unique<KingdomsGame>();
    KingdomsPlayer* players = game->players;
    KingdomsNetPlayerSetup setups[10]{};
    AllyLog log{};
};

void fill_mark(SeatTable& table, int seat) {
    for (int i = 0; i < 10; ++i) {
        table.players[seat].team_seat[i] = 0x5A;
        table.players[seat].team_follow[i] = 0x5A;
    }
}

void bind_seats(SeatTable& table) {
    for (int i = 0; i < 10; ++i) {
        table.log.setup[i] = &table.setups[i];
        table.log.status[i] = table.players[i].status;
        fill_mark(table, i);
    }
}

AlliedHooks ally_hooks(SeatTable& table) {
    AlliedHooks hooks;
    hooks.context = &table.log;
    hooks.setup_for = fake_setup_for;
    hooks.next_allied_seat = fake_next;
    hooks.seats.context = &table.log;
    hooks.seats.info_for = fake_info_for;
    return hooks;
}

void expect_reset_without_info(const AllyLog& log) {
    OA_CHECK(log.info_calls == 0);
    for (std::size_t i = 0; i < log.order.size(); ++i)
        OA_CHECK(log.order[i] == 1);
}

// clang-format off
// Reference cases, generated: set myxmrzzwjy, 7 cases. Do not edit by hand.
enum NextAlliedBuffer : int8_t { next_allied_game, next_allied_infos };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct NextAlliedRef {
    int8_t buffer{};
    int64_t offset{};
};
struct NextAlliedCase {
    const char* name{};
    int32_t seat{};
    int32_t start{};
    NextAlliedRef game_info0{};
    uint8_t game_status0{};
    NextAlliedRef game_info1{};
    uint8_t game_status1{};
    NextAlliedRef game_info2{};
    uint8_t game_status2{};
    NextAlliedRef game_info3{};
    uint8_t game_status3{};
    NextAlliedRef game_info4{};
    uint8_t game_status4{};
    NextAlliedRef game_info5{};
    uint8_t game_status5{};
    NextAlliedRef game_info6{};
    uint8_t game_status6{};
    NextAlliedRef game_info7{};
    uint8_t game_status7{};
    NextAlliedRef game_info8{};
    uint8_t game_status8{};
    NextAlliedRef game_info9{};
    uint8_t game_status9{};
    uint8_t infos_mark0{};
    uint8_t infos_mark1{};
    uint8_t infos_mark2{};
    uint8_t infos_mark3{};
    uint8_t infos_mark4{};
    uint8_t infos_mark5{};
    uint8_t infos_mark6{};
    uint8_t infos_mark7{};
    uint8_t infos_mark8{};
    uint8_t infos_mark9{};
    NextAlliedRef game_ptr{};
    int32_t result{};
};
inline constexpr NextAlliedCase next_allied_cases[] = {
    {"self", 0, 0, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, 0},
    {"skip", 0, 1, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, 3},
    {"last", 3, 4, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, 9},
    {"none", 7, 8, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, -1},
    {"no_team", 2, 3, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, -1},
    {"end", 0, 10, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, -1},
    {"first", 9, 0, {next_allied_infos, 0}, 0u, {next_allied_infos, 256}, 0u, {next_allied_infos, 512}, 1u, {next_allied_infos, 768}, 1u, {next_allied_infos, 1024}, 1u, {next_allied_infos, 1280}, 1u, {next_allied_infos, 1536}, 0u, {next_allied_infos, 1792}, 1u, {next_allied_infos, 2048}, 0u, {next_allied_infos, 2304}, 3u, 2u, 2u, 4u, 2u, 4u, 3u, 2u, 5u, 2u, 2u, {next_allied_game, 0}, 3},
};
// End of reference cases myxmrzzwjy.
// clang-format on

void check_allied_scan() {
    using namespace oa::kingdoms;
    auto game = std::make_unique<KingdomsGame>();
    KingdomsPlayerInfo info[OA_KINGDOMS_PLAYER_COUNT]{};
    const sim::core::phases::SeatHooks hooks{
        info, [](void* context, oa_ref32 ref) {
            return &static_cast<KingdomsPlayerInfo*>(context)[ref - 1];
        }
    };
    for (const auto& c : next_allied_cases) {
        const uint8_t status[] = {
            c.game_status0,
            c.game_status1,
            c.game_status2,
            c.game_status3,
            c.game_status4,
            c.game_status5,
            c.game_status6,
            c.game_status7,
            c.game_status8,
            c.game_status9
        };
        const uint8_t marks[] = {
            c.infos_mark0,
            c.infos_mark1,
            c.infos_mark2,
            c.infos_mark3,
            c.infos_mark4,
            c.infos_mark5,
            c.infos_mark6,
            c.infos_mark7,
            c.infos_mark8,
            c.infos_mark9
        };
        for (unsigned i = 0; i < OA_KINGDOMS_PLAYER_COUNT; ++i) {
            game->players[i].player_info = i + 1;
            game->players[i].status = status[i];
            sim::core::phases::info_alliance_mark(info[i]).mark = marks[i];
        }
        OA_CHECK(
            sim::core::remote::sim_next_allied_seat(*game, c.seat, c.start, hooks) == c.result
        );
    }
}

void check_allied_walk() {
    SeatTable table;
    const uint8_t occupied[] = {1, 1, 1, 1, 1, 1, 1, 0, 1, 1};
    const uint8_t status[] = {1, 1, 1, 0, 4, 2, 3, 1, 1, 2};
    const uint8_t index[] = {0, 1, 2, 3, 4, 10, 6, 7, 8, 9};
    const uint8_t role[] = {1, 1, 2, 1, 1, 1, 1, 1, 2, 1};
    const uint8_t side[] = {7, 7, 7, 7, 1, 2, 3, 3, 3, 9};
    for (int i = 0; i < 10; ++i) {
        table.players[i].occupied = occupied[i];
        table.players[i].status = status[i];
        table.players[i].index = index[i];
        table.setups[i].role = role[i];
        table.log.side[i] = side[i];
    }
    bind_seats(table);
    const AlliedHooks hooks = ally_hooks(table);
    sim_mark_allied_team_bytes(*table.game, hooks);

    expect_reset_without_info(table.log);
    OA_CHECK(table.log.order.size() == 14);
    OA_CHECK(!table.log.continued);

    const AllyCall expect[] = {
        {0, 0, 0},
        {0, 1, 1},
        {0, 2, 2},
        {0, 3, -1},
        {1, 0, 0},
        {1, 1, 1},
        {1, 2, 2},
        {1, 3, -1},
        {6, 0, 6},
        {6, 7, 7},
        {6, 8, 8},
        {6, 9, -1},
        {9, 0, 9},
        {9, 10, -1},
    };
    OA_CHECK(table.log.calls.size() == 14);
    for (std::size_t i = 0; i < 14 && i < table.log.calls.size(); ++i) {
        OA_CHECK(table.log.calls[i].seat == expect[i].seat);
        OA_CHECK(table.log.calls[i].start == expect[i].start);
        OA_CHECK(table.log.calls[i].result == expect[i].result);
    }

    uint8_t want[10][10] = {};
    want[0][1] = 1;
    want[1][0] = 1;
    want[6][7] = 1;
    for (int seat = 0; seat < 10; ++seat) {
        for (int slot = 0; slot < 10; ++slot) {
            const uint8_t byte = want[seat][slot] == 0 ? 0x5A : 1;
            OA_CHECK(table.players[seat].team_seat[slot] == byte);
            OA_CHECK(table.players[seat].team_follow[slot] == byte);
        }
    }
}

void check_occupied_two_and_empty_other() {
    SeatTable table;
    table.players[0].occupied = 2;
    table.players[0].status = 1;
    table.players[0].index = 0;
    table.setups[0].role = 1;
    table.log.side[0] = 1;
    table.players[1].occupied = 0;
    table.players[1].status = 1;
    table.setups[1].role = 2;
    table.log.side[1] = 1;
    bind_seats(table);
    table.log.setup[1] = nullptr;
    const AlliedHooks hooks = ally_hooks(table);
    sim_mark_allied_team_bytes(*table.game, hooks);
    OA_CHECK(table.players[0].team_seat[1] == 1);
    OA_CHECK(table.players[0].team_follow[1] == 1);
}

void check_other_seat_occupied_two(uint8_t other_role, bool marked) {
    SeatTable table;
    table.players[0].occupied = 1;
    table.players[0].status = 1;
    table.players[0].index = 0;
    table.setups[0].role = 1;
    table.log.side[0] = 1;
    table.players[1].occupied = 2;
    table.players[1].status = 1;
    table.players[1].index = 1;
    table.setups[1].role = other_role;
    table.log.side[1] = 1;
    for (int i = 2; i < 10; ++i) {
        table.players[i].index = 10;
        table.log.side[i] = 9;
    }
    bind_seats(table);
    const AlliedHooks hooks = ally_hooks(table);
    sim_mark_allied_team_bytes(*table.game, hooks);
    for (int seat = 0; seat < 10; ++seat) {
        for (int index = 0; index < 10; ++index) {
            const bool set = marked && ((seat == 0 && index == 1) || (seat == 1 && index == 0));
            const uint8_t byte = set ? 1 : 0x5A;
            OA_CHECK(table.players[seat].team_seat[index] == byte);
            OA_CHECK(table.players[seat].team_follow[index] == byte);
        }
    }
}

void check_empty_seats_unchanged() {
    SeatTable table;
    bind_seats(table);
    for (int seat = 0; seat < OA_KINGDOMS_PLAYER_RECORD_COUNT; ++seat) {
        std::memset(table.players[seat].allied, 0x5A, sizeof table.players[seat].allied);
        table.players[seat].index = 0x5A;
    }
    std::vector<uint8_t> before(sizeof table.game->players);
    std::memcpy(before.data(), table.game->players, before.size());
    const AlliedHooks hooks = ally_hooks(table);
    sim_mark_allied_team_bytes(*table.game, hooks);
    expect_reset_without_info(table.log);
    OA_CHECK(table.log.calls.empty());
    OA_CHECK(table.log.order.empty());
    OA_CHECK(std::memcmp(before.data(), table.game->players, before.size()) == 0);
    for (int seat = 0; seat < 10; ++seat) {
        for (int index = 0; index < 10; ++index)
            OA_CHECK(table.players[seat].team_follow[index] == 0x5A);
    }
}

#ifndef _WIN32
void expect_named_end(const char* name, void (*call)()) {
    int pipe_fds[2] = {-1, -1};
    OA_CHECK(pipe(pipe_fds) == 0);
    std::fflush(nullptr);
    const pid_t child = fork();
    if (child == 0) {
        dup2(pipe_fds[1], STDERR_FILENO);
        close(pipe_fds[0]);
        close(pipe_fds[1]);
        call();
        _exit(0);
    }
    close(pipe_fds[1]);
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
    char expected[80];
    std::snprintf(expected, sizeof expected, "not implemented: %s\n", name);
    OA_CHECK(std::strcmp(buffer, expected) == 0);
    OA_CHECK(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT);
}

uint32_t zero_word = 0;

void call_unset_read() {
    RemotePath path{};
    KingdomsUnit unit{};
    MotionMarks motion{};
    BitCursor cursor{};
    cursor.words = &zero_word;
    MapCoordBits widths{};
    MotionBitHooks hooks{};
    sim_unpack_motion_bits(path, unit, motion, cursor, widths, hooks);
}

void call_unset_next() {
    SeatTable table;
    table.players[0].occupied = 1;
    table.players[0].status = 1;
    table.players[0].index = 0;
    table.setups[0].role = 1;
    bind_seats(table);
    AlliedHooks hooks = ally_hooks(table);
    hooks.next_allied_seat = nullptr;
    sim_mark_allied_team_bytes(*table.game, hooks);
}

void call_unset_setup() {
    SeatTable table;
    table.players[0].occupied = 1;
    table.players[0].status = 1;
    table.players[0].index = 0;
    bind_seats(table);
    AlliedHooks hooks = ally_hooks(table);
    hooks.setup_for = nullptr;
    sim_mark_allied_team_bytes(*table.game, hooks);
}

void call_null_setup() {
    SeatTable table;
    table.players[0].occupied = 1;
    table.players[0].status = 1;
    table.players[0].index = 0;
    bind_seats(table);
    table.log.setup[0] = nullptr;
    const AlliedHooks hooks = ally_hooks(table);
    sim_mark_allied_team_bytes(*table.game, hooks);
}

int32_t next_occupied_other(void*, int32_t, int32_t start) {
    if (start == 0)
        return 1;
    return -1;
}

void call_null_other_setup() {
    SeatTable table;
    table.players[0].occupied = 1;
    table.players[0].status = 1;
    table.players[0].index = 0;
    table.setups[0].role = 1;
    table.players[1].occupied = 1;
    table.players[1].status = 1;
    bind_seats(table);
    table.log.setup[1] = nullptr;
    AlliedHooks hooks = ally_hooks(table);
    hooks.next_allied_seat = next_occupied_other;
    sim_mark_allied_team_bytes(*table.game, hooks);
}
#endif

// clang-format off
// Reference cases, generated: set vnghmhkwmt, 7 cases. Do not edit by hand.
enum RebuildRowsBuffer : int8_t { rebuild_rows_game };
/// A reference: a buffer of the case and an offset into it; buffer -1 is a plain number,
/// -2 the caller's stack, -3 the game's own data.
struct RebuildRowsRef {
    int8_t buffer{};
    int64_t offset{};
};
struct RebuildRowsCase {
    const char* name{};
    uint32_t self{};
    uint32_t game_present{};
    uint8_t game_status{};
    uint8_t game_index{};
    uint8_t game_first{};
    uint8_t game_second{};
    uint8_t game_last{};
    RebuildRowsRef active{};
    /// Index into rebuild_rows_changes.
    uint32_t first_change{};
    uint32_t change_count{};
    /// Index into rebuild_rows_calls.
    uint32_t first_call{};
    uint32_t call_count{};
};
inline constexpr RebuildRowsCase rebuild_rows_cases[] = {
    {"local", 0u, 1u, 1u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 0, 8, 0, 4},
    {"computer", 0u, 2u, 2u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 8, 4, 4, 2},
    {"remote", 0u, 1u, 3u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 12, 7, 6, 3},
    {"closed", 0u, 1u, 4u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 19, 3, 9, 0},
    {"vacant", 0u, 0u, 1u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 22, 3, 9, 0},
    {"spare", 0u, 1u, 1u, 10u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 25, 3, 9, 0},
    {"idle", 0u, 1u, 0u, 0u, 8u, 9u, 10u, {rebuild_rows_game, 0}, 28, 3, 9, 0},
};
/// Every byte a case's call changed in its buffers: the buffer, the offset, the byte afterwards.
struct RebuildRowsChange {
    int8_t buffer{};
    uint32_t offset{};
    uint8_t value{};
};
inline constexpr RebuildRowsChange rebuild_rows_changes[] = {
    {rebuild_rows_game, 9392, 0x01},
    {rebuild_rows_game, 9395, 0x01},
    {rebuild_rows_game, 9401, 0x01},
    {rebuild_rows_game, 9403, 0x01},
    {rebuild_rows_game, 9406, 0x01},
    {rebuild_rows_game, 9412, 0x01},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x01},
    {rebuild_rows_game, 9403, 0x01},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x00},
    {rebuild_rows_game, 9393, 0x01},
    {rebuild_rows_game, 9400, 0x01},
    {rebuild_rows_game, 9404, 0x01},
    {rebuild_rows_game, 9411, 0x01},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x00},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x00},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x00},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
    {rebuild_rows_game, 9392, 0x00},
    {rebuild_rows_game, 9413, 0x00},
    {rebuild_rows_game, 12112, 0x00},
};
enum RebuildRowsCalled : uint8_t { rebuild_rows_calls_next };
/// Every call a case made to another routine, in order: which one, its arguments as it
/// received them (the object first where it has one) and the value it was made to return.
struct RebuildRowsCall {
    RebuildRowsCalled called{};
    uint8_t argument_count{};
    RebuildRowsRef arguments[2]{};
    RebuildRowsRef result{};
};
inline constexpr RebuildRowsCall rebuild_rows_calls[] = {
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 1}}, {-1, 3}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 4}}, {-1, 9}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 10}}, {-1, 4294967295}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 0}}, {-1, 0}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 1}}, {-1, 4294967295}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 0}}, {-1, 1}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 2}}, {-1, 8}},
    {rebuild_rows_calls_next, 2, {{-1, 0}, {-1, 9}}, {-1, 4294967295}},
};
// End of reference cases vnghmhkwmt.
// clang-format on

void check_rows(const RebuildRowsCase& row) {
    auto game = std::make_unique<KingdomsGame>();
    auto& first = game->players[0];
    first.occupied = row.game_present;
    first.status = row.game_status;
    first.index = row.game_index;
    first.allied[0] = row.game_first;
    first.block_after_allied[OA_KINGDOMS_PLAYER_COUNT] = row.game_second;
    game->players[OA_KINGDOMS_PLAYER_COUNT].allied[0] = row.game_last;
    auto expected = std::make_unique<KingdomsGame>(*game);
    for (uint32_t i = 0; i < row.change_count; ++i) {
        const auto& change = rebuild_rows_changes[row.first_change + i];
        OA_CHECK(change.buffer == rebuild_rows_game);
        reinterpret_cast<unsigned char*>(expected.get())[change.offset] = change.value;
    }

    struct Calls {
        uint32_t cursor, end;
    } calls{row.first_call, row.first_call + row.call_count};

    AlliedHooks hooks{};
    hooks.context = &calls;
    hooks.next_allied_seat = [](void* context, int32_t seat, int32_t start) -> int32_t {
        auto& state = *static_cast<Calls*>(context);
        OA_CHECK(state.cursor < state.end);
        if (state.cursor >= state.end)
            return -1;
        const auto& call = rebuild_rows_calls[state.cursor++];
        OA_CHECK(call.arguments[0].offset == seat && call.arguments[1].offset == start);
        return static_cast<int32_t>(call.result.offset);
    };
    sim_rebuild_alliance_rows(*game, hooks);
    OA_CHECK(calls.cursor == calls.end);
    OA_CHECK(std::memcmp(expected.get(), game.get(), sizeof(KingdomsGame)) == 0);
}
} // namespace

int main() {
    for (const auto& row : rebuild_rows_cases)
        check_rows(row);
    OA_CHECK(oa::kingdoms::sim::core::remote::not_implemented_routines().empty());
    check_clear();
    check_lead_and_marked_bits();
    check_extra();
    check_mixed_and_duplicate();
    check_same_point_not_counted();
    check_delta_low_half();
    check_bit_wrap();
    check_count_clamp_and_negative();
    check_widths_reread();
    check_clear_extra_overwrites();
    check_duplicate_then_new_point();
    check_one_word_differs();
    check_vertical_count_read_after_x();
    check_allied_scan();
    check_allied_walk();
    check_occupied_two_and_empty_other();
    check_other_seat_occupied_two(2, false);
    check_other_seat_occupied_two(1, true);
    check_empty_seats_unchanged();
#ifndef _WIN32
    expect_named_end("read_bits", call_unset_read);
    expect_named_end("next_allied_seat", call_unset_next);
    expect_named_end("setup_for", call_unset_setup);
    expect_named_end("player_setup", call_null_setup);
    expect_named_end("player_setup", call_null_other_setup);
#endif
    std::printf("sim_unpack_motion_bits\nsim_mark_allied_team_bytes\n");
    return oa::test::check_exit_status();
}
