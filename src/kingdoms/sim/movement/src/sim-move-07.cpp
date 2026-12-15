// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Coordinate steps, the seven-slot track list, a carry link and a drop, and
// the heading between two points.

#include "oa/kingdoms/sim/movement/track.hpp"
#include "carry_pool.hpp"

#include "oa/base/game_math.hpp"
#include "oa/kingdoms/sim/movement/not_implemented.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <span>
#include <string_view>

namespace oa::kingdoms::sim::movement {
namespace {

/// Names the link routine in a message.
constexpr std::string_view k_link = "sim_link_carried_unit";

/// Names the drop routine in a message.
constexpr std::string_view k_drop = "sim_drop_carried_if_clear";

/// Bits of one half of a packed pair.
constexpr int coord_half_shift = 16;

/// Low byte of a direction word. The bits above it belong to the vertical step.
constexpr int32_t octant_low_mask = 0xff;

/// A vertical difference of zero or less takes the lower directions.
constexpr int32_t octant_non_positive = 0;

/// x increasing, z increasing.
constexpr int32_t octant_north_east = 5;

/// x increasing, z flat.
constexpr int32_t octant_east_level = 6;

/// x increasing, z decreasing.
constexpr int32_t octant_east_below = 7;

/// x flat, z increasing.
constexpr int32_t octant_north = 4;

/// x decreasing, z increasing.
constexpr int32_t octant_north_west = 3;

/// x decreasing, z flat.
constexpr int32_t octant_west_level = 2;

/// x decreasing, z decreasing.
constexpr int32_t octant_west_below = 1;

/// Entries the track list can hold. A count of this many closes the list.
constexpr int track_limit = 7;

/// A closed track list. The count byte is all ones.
constexpr int track_closed = -1;

/// How far the track count moves on an append or a removal.
constexpr int track_count_step = 1;

/// Entries skipped at the end of a track search. The last entry is not compared.
constexpr int track_last_skip = 1;

/// Bytes from one unit to the next in the pool.
constexpr uint32_t unit_stride = 0x138;

/// Slot zero is never a child.
constexpr uint16_t empty_slot = 0;

/// Flag word sent with every carry link.
constexpr int32_t carry_flag = 1;

/// Piece sent when a drop clears the carrier.
constexpr int32_t drop_piece = -1;

/// Mode sent when a drop clears the carrier.
constexpr int32_t drop_mode = 1;

/// Select argument of the footprint test.
constexpr int32_t move_select = 1;

/// Occupied argument of the footprint test.
constexpr int32_t move_occupied = 0;

/// Half a turn. A heading past this is negative. The half turn itself is
/// negative when the x difference is negative and positive otherwise.
constexpr int32_t heading_half_turn = 0x8000;

/// One full turn, in heading units.
constexpr int32_t heading_turn = 65536;

static_assert(unit_stride == sizeof(KingdomsUnit));

/// Low half of a packed pair, sign-extended.
[[nodiscard]] int32_t sign_short(uint32_t word) noexcept {
    return static_cast<int32_t>(static_cast<int16_t>(word));
}

/// Absolute value. The sign is the arithmetic shift, then the value is flipped.
[[nodiscard]] int32_t absolute_value(int32_t value) noexcept {
    const int32_t sign = value >> 31;
    return static_cast<int32_t>(
        (static_cast<uint32_t>(value) ^ static_cast<uint32_t>(sign)) - static_cast<uint32_t>(sign)
    );
}

/// One packed half, wrapped at 16 bits.
[[nodiscard]] int16_t step_half(int16_t current, int16_t target, int16_t step) noexcept {
    if (target < current) {
        return static_cast<int16_t>(static_cast<uint16_t>(current) - static_cast<uint16_t>(step));
    }
    if (current < target) {
        return static_cast<int16_t>(static_cast<uint16_t>(current) + static_cast<uint16_t>(step));
    }
    return current;
}

/// Packed pair from two signed halves.
[[nodiscard]] uint32_t pack_pair(int16_t x, int16_t z) noexcept {
    return static_cast<uint16_t>(x) |
           (static_cast<uint32_t>(static_cast<uint16_t>(z)) << coord_half_shift);
}

/// Wrapped 32-bit difference.
[[nodiscard]] int32_t wrapped_difference(int32_t left, int32_t right) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(left) - static_cast<uint32_t>(right));
}

/// Shared heading of a planar difference as a signed 32-bit word, from -32768
/// to 32768. Anything past the half turn is negative. The half turn itself is
/// -32768 when the x difference is negative and 32768 otherwise.
[[nodiscard]] int32_t signed_heading(int32_t dx, int32_t dz) noexcept {
    const uint16_t word = oa::base::game_math::direction(dx, dz);
    if (static_cast<int32_t>(word) > heading_half_turn)
        return static_cast<int32_t>(word) - heading_turn;
    if (static_cast<int32_t>(word) == heading_half_turn && dx < 0)
        return heading_half_turn - heading_turn;
    return static_cast<int32_t>(word);
}

/// Prints the routine, `: missing unit pool`, then ends the program.
[[noreturn]] void missing_pool(std::string_view routine) noexcept {
    std::fprintf(
        stderr, "%.*s: missing unit pool\n", static_cast<int>(routine.size()), routine.data()
    );
    std::fflush(stderr);
    std::abort();
}

} // namespace

/// The child slot, or null when the slot is empty, outside the pool, or dead.
///
/// A slot the match bounds accept and this pool does not hold ends the program
/// and names the routine and the pool.
[[nodiscard]] KingdomsUnit* carried_unit(
    const KingdomsGame& game, std::span<KingdomsUnit> units, uint16_t slot, std::string_view routine
) {
    if (slot == empty_slot)
        return nullptr;
    const uint32_t begin = game.unit_array_begin;
    const uint32_t end = game.unit_array_end;
    const uint32_t address = begin + static_cast<uint32_t>(slot) * unit_stride;
    if (address == 0 || address < begin || address > end)
        return nullptr;
    if (static_cast<std::size_t>(slot) >= units.size())
        missing_pool(routine);
    KingdomsUnit& unit = units[slot];
    if ((unit.flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return nullptr;
    return &unit;
}

namespace {

/// The child's cell as one word, low half x and high half z.
[[nodiscard]] uint32_t packed_cell(const KingdomsUnit& unit) noexcept {
    return static_cast<uint16_t>(unit.cell[0]) |
           (static_cast<uint32_t>(static_cast<uint16_t>(unit.cell[1])) << coord_half_shift);
}

} // namespace

int32_t util_step_toward(int32_t current, int32_t target, int32_t step) noexcept {
    if (current < target) {
        const int32_t next =
            static_cast<int32_t>(static_cast<uint32_t>(current) + static_cast<uint32_t>(step));
        if (next >= target)
            return target;
        return next;
    }
    if (target < current) {
        const int32_t next =
            static_cast<int32_t>(static_cast<uint32_t>(current) - static_cast<uint32_t>(step));
        if (next <= target)
            return target;
        return next;
    }
    return current;
}

uint32_t util_step_coord_pair(uint32_t from, uint32_t toward, uint32_t step) noexcept {
    const int16_t distance = static_cast<int16_t>(step);
    const int16_t x = step_half(static_cast<int16_t>(from), static_cast<int16_t>(toward), distance);
    const int16_t z = step_half(
        static_cast<int16_t>(from >> coord_half_shift),
        static_cast<int16_t>(toward >> coord_half_shift),
        distance
    );
    return pack_pair(x, z);
}

int32_t util_max_axis_delta(uint32_t left, uint32_t right) noexcept {
    const int32_t dx = absolute_value(sign_short(left) - sign_short(right));
    const int32_t dz = absolute_value(
        sign_short(left >> coord_half_shift) - sign_short(right >> coord_half_shift)
    );
    if (dx <= dz)
        return dz;
    return dx;
}

uint32_t util_step_pair_closer(uint32_t& point, uint32_t first, uint32_t second) noexcept {
    const int32_t from_first = util_max_axis_delta(point, first);
    const int32_t from_second = util_max_axis_delta(point, second);
    const int32_t between = util_max_axis_delta(first, second);
    uint32_t result = 0;
    if (from_first > from_second) {
        const int32_t step = from_first < between ? from_first : between;
        result = util_step_coord_pair(first, second, static_cast<uint32_t>(step));
    } else {
        const int32_t step = from_second < between ? from_second : between;
        result = util_step_coord_pair(second, first, static_cast<uint32_t>(step));
    }
    point = result;
    return result;
}

int32_t util_octant_from_signs(uint32_t from, uint32_t to) noexcept {
    const int32_t dx = sign_short(to) - sign_short(from);
    const int32_t dz = sign_short(to >> coord_half_shift) - sign_short(from >> coord_half_shift);
    const int32_t high = dz & ~octant_low_mask;
    if (dx > 0) {
        if (dz <= octant_non_positive)
            return high + (dz < octant_non_positive ? octant_east_below : octant_east_level);
        return high + octant_north_east;
    }
    if (dx < 0) {
        if (dz <= octant_non_positive)
            return high + (dz >= octant_non_positive ? octant_west_level : octant_west_below);
        return high + octant_north_west;
    }
    if (dz <= octant_non_positive)
        return high;
    return high + octant_north;
}

void sim_push_track_slot(KingdomsUnit& unit, uint16_t slot) noexcept {
    if (slot == unit.slot_index)
        return;
    if (unit.track_count == track_limit)
        unit.track_count = static_cast<int8_t>(track_closed);
    if (unit.track_count > track_limit || unit.track_count < track_closed)
        unit.track_count = static_cast<int8_t>(track_closed);
    if (unit.track_count != track_closed) {
        unit.track_unit[unit.track_count] = slot;
        unit.track_count = static_cast<int8_t>(unit.track_count + track_count_step);
    }
}

void sim_remove_track_slot(KingdomsUnit& unit, uint16_t slot) noexcept {
    if (slot == unit.slot_index)
        return;
    if (unit.track_count > track_limit || unit.track_count < track_closed)
        unit.track_count = static_cast<int8_t>(track_closed);
    if (unit.track_count == track_closed)
        return;
    const int32_t count = unit.track_count;
    const int32_t last = count - track_last_skip;
    for (int32_t index = 0; index < last; ++index) {
        if (unit.track_unit[index] == slot) {
            unit.track_unit[index] = unit.track_unit[count - track_last_skip];
            break;
        }
    }
    unit.track_count = static_cast<int8_t>(unit.track_count - track_count_step);
}

void sim_link_carried_unit(
    const KingdomsGame& game,
    std::span<KingdomsUnit> units,
    KingdomsUnit* owner,
    oa_ref32 owner_id,
    uint16_t slot,
    int32_t piece,
    int32_t mode,
    const CarryHooks& hooks
) {
    KingdomsUnit* child = carried_unit(game, units, slot, k_link);
    if (child == nullptr)
        return;
    if (child->carrier != 0 && child->carrier != owner_id)
        return;
    if (hooks.send_carry_link == nullptr)
        not_implemented("send_carry_link");
    hooks.send_carry_link(hooks.carry, *child, owner, piece, mode, carry_flag);
}

void sim_drop_carried_if_clear(
    const KingdomsGame& game,
    std::span<KingdomsUnit> units,
    oa_ref32 owner_id,
    uint16_t slot,
    const CarryHooks& hooks
) {
    KingdomsUnit* child = carried_unit(game, units, slot, k_drop);
    if (child == nullptr)
        return;
    if (child->carrier != owner_id)
        return;
    if (hooks.test_move_cells == nullptr)
        not_implemented("test_move_cells");
    const int32_t open = hooks.test_move_cells(
        hooks.context,
        child->def,
        child->slot_index,
        packed_cell(*child),
        move_select,
        move_occupied
    );
    if (open == 0)
        return;
    if (hooks.send_carry_link == nullptr)
        not_implemented("send_carry_link");
    hooks.send_carry_link(hooks.carry, *child, nullptr, drop_piece, drop_mode, carry_flag);
}

int32_t sim_heading_between_points(const WorldPoint& from, const WorldPoint& to) noexcept {
    return signed_heading(wrapped_difference(from.x, to.x), wrapped_difference(from.z, to.z));
}

int32_t
sim_heading_or_keep(const WorldPoint& from, const WorldPoint& to, int32_t heading) noexcept {
    const int32_t dx = wrapped_difference(from.x, to.x);
    const int32_t dz = wrapped_difference(from.z, to.z);
    if (dx == 0 && dz == 0)
        return static_cast<int32_t>(static_cast<uint16_t>(heading));
    return signed_heading(dx, dz);
}

} // namespace oa::kingdoms::sim::movement
