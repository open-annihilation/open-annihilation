// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Squad slot tallies a move order reads and updates.

#include "oa/kingdoms/sim/orders/squad_slots.hpp"

#include "oa/kingdoms/sim/orders.hpp"

#include <cstdint>

namespace oa::kingdoms::sim::orders {
namespace {

/// The slot row, or null when the seat, the index, or the table is missing.
///
/// A seat that names a table which was not passed ends the program.
template <typename Row>
Row* slot_row(const KingdomsPlayer* seat, int32_t slot, Row* slots) {
    if (seat == nullptr || slot < 1 || slot >= seat_squad_slots || seat->squads == 0)
        return nullptr;
    if (slots == nullptr)
        not_implemented("squads");
    return &slots[slot];
}

/// Movement kind whose listed tally holds this unit.
///
/// Flying wins. A floater needs a motion record, the floater trait, and a
/// water depth above zero. Any other unit is ground.
enum class Movement { ground, floater, air };

Movement movement_of(const KingdomsUnit& unit, const KingdomsUnitDef& definition) {
    const uint32_t traits = definition.trait_flags;
    if ((traits & OA_KINGDOMS_TRAIT_CAN_FLY) != 0)
        return Movement::air;
    if (unit.motion != 0 && (traits & OA_KINGDOMS_TRAIT_FLOATER) != 0 &&
        definition.min_water_depth > 0)
        return Movement::floater;
    return Movement::ground;
}

/// Rebuilds one 16.16 average after a unit leaves the tally.
///
/// Uses the high half of `stored` and of `position`. The product of that
/// half and `count` keeps its low 32 bits. Division truncates toward zero.
/// The quotient shifts back by 16 and keeps its low 32 bits.
int32_t rebuilt_average(int32_t stored, int32_t position, int32_t count, int32_t next) {
    const int32_t high = stored >> 16;
    const uint32_t scaled = static_cast<uint32_t>(high) * static_cast<uint32_t>(count);
    const int32_t difference = static_cast<int32_t>(scaled - static_cast<uint32_t>(position >> 16));
    const int32_t quotient = difference / next;
    return static_cast<int32_t>(static_cast<uint32_t>(quotient) << 16);
}

void zero_point(SquadPoint& out) {
    out.x = 0;
    out.y = 0;
    out.z = 0;
}

} // namespace

SquadPoint* sim_copy_ground_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("ground_listed_average");
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr) {
        zero_point(*out);
        return out;
    }
    *out = row->ground_listed_average;
    return out;
}

void sim_set_ground_top_speed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    if (row->ground_top_speed == value)
        return;
    row->dirty = 1;
    row->ground_top_speed = value;
}

int32_t sim_ground_top_speed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->ground_top_speed;
}

void sim_set_floater_roster(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_roster = value;
}

int32_t sim_floater_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->floater_roster;
}

void sim_set_floater_listed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_listed = value;
}

int32_t sim_floater_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->floater_listed;
}

void sim_set_floater_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_roster_footprint = value;
}

int32_t
sim_floater_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->floater_roster_footprint;
}

void sim_set_floater_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_listed_footprint = value;
}

int32_t
sim_floater_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->floater_listed_footprint;
}

void sim_set_floater_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_roster_average.x = x;
    row->floater_roster_average.y = y;
    row->floater_roster_average.z = z;
}

SquadPoint* sim_copy_floater_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("floater_roster_average");
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr) {
        zero_point(*out);
        return out;
    }
    *out = row->floater_roster_average;
    return out;
}

void sim_set_floater_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->floater_listed_average.x = x;
    row->floater_listed_average.y = y;
    row->floater_listed_average.z = z;
}

SquadPoint* sim_copy_floater_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("floater_listed_average");
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr) {
        zero_point(*out);
        return out;
    }
    *out = row->floater_listed_average;
    return out;
}

void sim_set_floater_top_speed(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    if (row->floater_top_speed == value)
        return;
    row->dirty = 1;
    row->floater_top_speed = value;
}

int32_t sim_floater_top_speed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->floater_top_speed;
}

void sim_set_air_roster(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_roster = value;
}

int32_t sim_air_roster(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->air_roster;
}

void sim_set_air_listed(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_listed = value;
}

int32_t sim_air_listed(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->air_listed;
}

void sim_set_air_roster_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_roster_footprint = value;
}

int32_t sim_air_roster_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->air_roster_footprint;
}

void sim_set_air_listed_footprint(
    const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_listed_footprint = value;
}

int32_t sim_air_listed_footprint(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->air_listed_footprint;
}

void sim_set_air_roster_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_roster_average.x = x;
    row->air_roster_average.y = y;
    row->air_roster_average.z = z;
}

SquadPoint* sim_copy_air_roster_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("air_roster_average");
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr) {
        zero_point(*out);
        return out;
    }
    *out = row->air_roster_average;
    return out;
}

void sim_set_air_listed_average(
    const KingdomsPlayer* seat, int32_t slot, int32_t x, int32_t y, int32_t z, SquadSlot* slots
) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->air_listed_average.x = x;
    row->air_listed_average.y = y;
    row->air_listed_average.z = z;
}

SquadPoint* sim_copy_air_listed_average(
    SquadPoint* out, const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots
) {
    if (out == nullptr)
        not_implemented("air_listed_average");
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr) {
        zero_point(*out);
        return out;
    }
    *out = row->air_listed_average;
    return out;
}

void sim_set_slot_dirty(const KingdomsPlayer* seat, int32_t slot, int32_t value, SquadSlot* slots) {
    SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return;
    row->dirty = value;
}

int32_t sim_slot_dirty(const KingdomsPlayer* seat, int32_t slot, const SquadSlot* slots) {
    const SquadSlot* row = slot_row(seat, slot, slots);
    if (row == nullptr)
        return 0;
    return row->dirty;
}

namespace {

int32_t read_occupied(
    const SquadWithdrawHooks& hooks,
    const KingdomsPlayer& seat,
    int32_t slot,
    const SquadSlot* slots
) {
    if (hooks.slot_occupied == nullptr)
        not_implemented("slot_occupied");
    return hooks.slot_occupied(hooks.context, seat, slot, slots);
}

void write_ground(
    const SquadWithdrawHooks& hooks,
    const KingdomsPlayer& seat,
    int32_t slot,
    SquadSlot* slots,
    int32_t count,
    int32_t product,
    int32_t x,
    int32_t y,
    int32_t z
) {
    if (hooks.set_ground_listed_count == nullptr)
        not_implemented("set_ground_listed_count");
    if (hooks.set_ground_listed_footprint == nullptr)
        not_implemented("set_ground_listed_footprint");
    if (hooks.set_ground_listed_average == nullptr)
        not_implemented("set_ground_listed_average");
    hooks.set_ground_listed_count(hooks.context, seat, slot, slots, count);
    hooks.set_ground_listed_footprint(hooks.context, seat, slot, slots, product);
    hooks.set_ground_listed_average(hooks.context, seat, slot, slots, x, y, z);
}

void read_ground(
    const SquadWithdrawHooks& hooks,
    const KingdomsPlayer* seat,
    int32_t slot,
    const SquadSlot* slots,
    int32_t& count,
    int32_t& product,
    SquadPoint& average
) {
    if (hooks.ground_listed_count == nullptr)
        not_implemented("ground_listed_count");
    if (hooks.ground_listed_footprint == nullptr)
        not_implemented("ground_listed_footprint");
    count = hooks.ground_listed_count(hooks.context, *seat, slot, slots);
    product = hooks.ground_listed_footprint(hooks.context, *seat, slot, slots);
    average = *sim_copy_ground_listed_average(&average, seat, slot, slots);
}

void store_kind(
    Movement kind,
    const SquadWithdrawHooks& hooks,
    const KingdomsPlayer* seat,
    int32_t slot,
    SquadSlot* slots,
    int32_t count,
    int32_t product,
    int32_t x,
    int32_t y,
    int32_t z
) {
    if (kind == Movement::air) {
        sim_set_air_listed(seat, slot, count, slots);
        sim_set_air_listed_footprint(seat, slot, product, slots);
        sim_set_air_listed_average(seat, slot, x, y, z, slots);
        return;
    }
    if (kind == Movement::floater) {
        sim_set_floater_listed(seat, slot, count, slots);
        sim_set_floater_listed_footprint(seat, slot, product, slots);
        sim_set_floater_listed_average(seat, slot, x, y, z, slots);
        return;
    }
    write_ground(hooks, *seat, slot, slots, count, product, x, y, z);
}

} // namespace

void sim_withdraw_listed_unit(
    const KingdomsUnit* unit,
    const KingdomsUnitDef* definition,
    const KingdomsPlayer* seat,
    SquadSlot* slots,
    const SquadWithdrawHooks& hooks
) {
    if (unit == nullptr)
        return;
    if ((unit->flags & OA_KINGDOMS_UNIT_ALIVE) == 0)
        return;
    const int32_t slot = static_cast<int32_t>(unit->squad_index);
    if (unit->seat == 0)
        return;
    if (seat == nullptr)
        not_implemented("seat");
    if (slot < 1 || slot >= seat_squad_slots)
        return;
    if (seat->squads == 0)
        return;
    if (slots == nullptr)
        not_implemented("squads");
    if (read_occupied(hooks, *seat, slot, slots) == 0)
        return;
    if (unit->def == 0 || definition == nullptr)
        not_implemented("definition");

    int32_t count = 0;
    int32_t product = 0;
    SquadPoint average{};
    const Movement kind = movement_of(*unit, *definition);
    if (kind == Movement::air) {
        count = sim_air_listed(seat, slot, slots);
        product = sim_air_listed_footprint(seat, slot, slots);
        average = *sim_copy_air_listed_average(&average, seat, slot, slots);
    } else if (kind == Movement::floater) {
        count = sim_floater_listed(seat, slot, slots);
        product = sim_floater_listed_footprint(seat, slot, slots);
        average = *sim_copy_floater_listed_average(&average, seat, slot, slots);
    } else {
        read_ground(hooks, seat, slot, slots, count, product, average);
    }

    if (count < 2) {
        if (movement_of(*unit, *definition) == Movement::air)
            store_kind(Movement::air, hooks, seat, slot, slots, 0, 0, 0, 0, 0);
        return;
    }

    const int32_t next = count - 1;
    const int32_t area =
        static_cast<int32_t>(unit->footprint_z) * static_cast<int32_t>(unit->footprint_x);
    const int32_t next_product =
        static_cast<int32_t>(static_cast<uint32_t>(product) - static_cast<uint32_t>(area));
    if (next_product <= 0)
        return;

    const int32_t x = rebuilt_average(average.x, unit->pos_x, count, next);
    const int32_t y = rebuilt_average(average.y, unit->pos_y, count, next);
    const int32_t z = rebuilt_average(average.z, unit->pos_z, count, next);
    store_kind(
        movement_of(*unit, *definition), hooks, seat, slot, slots, next, next_product, x, y, z
    );
}

static_assert(squad_slots_not_implemented.size() == 0);

} // namespace oa::kingdoms::sim::orders
