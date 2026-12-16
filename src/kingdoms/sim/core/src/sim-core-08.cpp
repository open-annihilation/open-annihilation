// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Reads a remote path from a bit cursor, and marks allied seats.

#include "oa/kingdoms/sim/core.hpp"

namespace oa::kingdoms::sim::core::remote {
namespace {

uint32_t read_field(BitCursor& cursor, int32_t bit_count, const MotionBitHooks& hooks) noexcept {
    if (hooks.read_bits == nullptr)
        not_implemented("read_bits");
    return hooks.read_bits(hooks.context, cursor, bit_count);
}

uint16_t place_delta(uint32_t sample, int16_t footprint) noexcept {
    const uint16_t doubled =
        static_cast<uint16_t>(static_cast<uint16_t>(sample) << delta_sample_shift);
    const uint16_t sum = static_cast<uint16_t>(doubled + static_cast<uint16_t>(footprint));
    return static_cast<uint16_t>(sum << delta_place_shift);
}

uint16_t replace_mode_bit(uint16_t mode, uint16_t bit_value, uint32_t stream_bit) noexcept {
    const uint16_t cleared = static_cast<uint16_t>(mode & static_cast<uint16_t>(~bit_value));
    if (stream_bit == 0u)
        return cleared;
    return static_cast<uint16_t>(cleared | bit_value);
}

uint16_t read_coordinate(
    BitCursor& cursor, int32_t width, int16_t footprint, const MotionBitHooks& hooks
) noexcept {
    const uint32_t absolute = cursor.take_bit();
    if (absolute != 0u)
        return static_cast<uint16_t>(read_field(cursor, absolute_coordinate_bits, hooks));
    const uint32_t sample = read_field(cursor, width, hooks);
    return place_delta(sample, footprint);
}

KingdomsNetPlayerSetup&
seat_setup(KingdomsGame& game, int32_t seat, const AlliedHooks& hooks) noexcept {
    if (hooks.setup_for == nullptr)
        not_implemented("setup_for");
    KingdomsNetPlayerSetup* setup = hooks.setup_for(hooks.context, game, seat);
    if (setup == nullptr)
        not_implemented("player_setup");
    return *setup;
}

} // namespace

uint32_t BitCursor::take_bit() noexcept {
    if (stream) {
        if (!single_bit)
            not_implemented("single_bit");
        return single_bit(stream);
    }
    const uint32_t shift = static_cast<uint32_t>(bit_index) & bit_index_mask;
    const uint32_t mask = 1u << shift;
    const uint32_t word = words[word_index];
    const uint32_t bit = (word & mask) != 0u ? 1u : 0u;
    bit_index += 1;
    if (bit_index == cursor_word_bits) {
        bit_index = 0;
        word_index += 1;
    }
    return bit;
}

void sim_unpack_motion_bits(
    RemotePath& path,
    const KingdomsUnit& unit,
    MotionMarks& motion,
    BitCursor& cursor,
    const MapCoordBits& widths,
    const MotionBitHooks& hooks
) noexcept {
    const uint32_t lead = cursor.take_bit();
    motion.mode = replace_mode_bit(motion.mode, motion_mode_lead, lead);

    const uint32_t present = cursor.take_bit();
    if (present == 0u) {
        path.extra_present = 0;
        path.extra_value = 0;
    } else {
        path.extra_present = 1;
        path.extra_value = static_cast<int32_t>(read_field(cursor, extra_value_bits, hooks));
    }

    int32_t count = static_cast<int32_t>(read_field(cursor, point_count_bits, hooks));
    if (count > remote_point_limit)
        count = remote_point_limit;

    int32_t kept = 0;
    int32_t slot = 0;
    if (count > empty_point_count) {
        for (int32_t n = 0; n < count; ++n) {
            const uint16_t x = read_coordinate(cursor, widths.horizontal, unit.footprint_x, hooks);
            path.points[slot].x = static_cast<int16_t>(x);
            const uint16_t z = read_coordinate(cursor, widths.vertical, unit.footprint_z, hooks);
            path.points[slot].z = static_cast<int16_t>(z);
            const bool first = kept == 0;
            const bool differs = !first && (path.points[slot].x != path.points[slot - 1].x ||
                                            path.points[slot].z != path.points[slot - 1].z);
            if (first || differs) {
                kept += 1;
                slot += 1;
            }
        }
    }
    path.count = kept;

    const uint32_t marked = cursor.take_bit();
    motion.mode = replace_mode_bit(motion.mode, motion_mode_marked, marked);
    if ((motion.mode & motion_mode_marked) != 0u) {
        const uint32_t sample = read_field(cursor, mark_value_bits, hooks);
        motion.mark = static_cast<uint16_t>(static_cast<uint16_t>(sample) << mark_byte_shift);
    }
    motion.step_hold = 0;
}

int32_t sim_next_allied_seat(
    const KingdomsGame& game, int32_t seat, int32_t start, const phases::SeatHooks& hooks
) noexcept {
    constexpr uint8_t unassigned = 4;
    const auto mark = [&](int32_t index) {
        if (!hooks.info_for)
            not_implemented("info_for");
        auto* info = hooks.info_for(hooks.context, game.players[index].player_info);
        if (!info)
            not_implemented("info_for");
        return phases::info_alliance_mark(*info).mark;
    };
    for (int32_t i = start; i < allied_seat_count; ++i) {
        const auto candidate = mark(i);
        if ((candidate == mark(seat) && game.players[i].status && candidate != unassigned) ||
            i == seat)
            return i;
    }
    return allied_scan_end;
}

void sim_mark_allied_team_bytes(KingdomsGame& game, const AlliedHooks& hooks) noexcept {
    int32_t object = 0;
    phases::sim_reset_seat_alliances(game, alliance_reset_argument, &object, hooks.seats);

    for (int32_t seat = 0; seat < allied_seat_count; ++seat) {
        KingdomsPlayer& player = game.players[seat];
        if (player.occupied == seat_vacant)
            continue;
        const uint8_t status = player.status;
        if (status != allied_status_one && status != allied_status_two &&
            status != allied_status_three)
            continue;
        if (player.index == allied_absent_index)
            continue;
        if (status == allied_status_after)
            continue;
        if (seat_setup(game, seat, hooks).role == OA_KINGDOMS_NET_ROLE_NO_LOBBY)
            continue;

        int32_t start = 0;
        for (;;) {
            if (hooks.next_allied_seat == nullptr)
                not_implemented("next_allied_seat");
            const int32_t found = hooks.next_allied_seat(hooks.context, seat, start);
            if (found == allied_scan_end)
                break;
            if (found != seat) {
                const KingdomsPlayer& other = game.players[found];
                const bool vacant = other.occupied == seat_vacant;
                if (!vacant) {
                    if (seat_setup(game, found, hooks).role == OA_KINGDOMS_NET_ROLE_NO_LOBBY) {
                        start = found + allied_scan_step;
                        continue;
                    }
                }
                const auto index = static_cast<std::size_t>(found);
                player.team_seat[index] = team_mark_set;
                player.team_follow[index] = team_mark_set;
            }
            start = found + allied_scan_step;
        }
    }
}

void sim_rebuild_alliance_rows(KingdomsGame& game, const AlliedHooks& hooks) noexcept {
    int32_t seat = 0;
    for (auto& player : game.players) {
        auto& second = phases::second_alliance_row(player);
        for (int32_t i = 0; i < OA_KINGDOMS_PLAYER_RECORD_COUNT; ++i)
            player.allied[i] = second.allied[i] = 0;
        if (player.occupied && player.status >= allied_status_one &&
            player.status <= allied_status_three && player.index != allied_absent_index) {
            if (!hooks.next_allied_seat)
                not_implemented("next_allied_seat");
            int32_t start = 0;
            for (;;) {
                const auto next = hooks.next_allied_seat(hooks.context, seat, start);
                if (next == allied_scan_end)
                    break;
                if (next < start || next >= allied_seat_count)
                    not_implemented("allied seat");
                player.allied[next] = second.allied[next] = team_mark_set;
                start = next + allied_scan_step;
            }
        }
        ++seat;
    }
}

} // namespace oa::kingdoms::sim::core::remote
