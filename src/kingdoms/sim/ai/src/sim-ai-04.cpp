// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Per-seat squad membership and formation state.

#include "oa/kingdoms/sim/ai/squads.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace oa::kingdoms::sim::ai::squads {
namespace {

constexpr int32_t remove_from_squad = -1;
constexpr int seat_tag_shift = 24;

/// Tests the range available to commands and orders on a seat.
///
/// @param seat player, or null
/// @param index requested squad number
/// @return whether a record is available
bool has_squad(const KingdomsPlayer* seat, int32_t index) noexcept {
    return seat && index > 0 && index < orders::seat_squad_slots && seat->squads;
}

/// Stops play when a squad cannot fit in the seat's member storage.
[[noreturn]] void member_store_error() {
    std::fputs("squad unit list exceeds its store\n", stderr);
    std::abort();
}

/// Removes the first matching member, keeping the old last slot outside the new end.
///
/// @param[in,out] squad record of the squad being left
/// @param members storage for its list
/// @param unit unit reference to remove
void leave(orders::SquadState& squad, std::span<oa_ref32> members, oa_ref32 unit) {
    const auto count = static_cast<size_t>(orders::squad_list_count(squad));
    if (count > members.size())
        member_store_error();
    for (size_t i = 0; i < count; ++i) {
        if (members[i] == unit) {
            members[i] = members[count - 1];
            squad.units_end -= orders::squad_list_entry_bytes;
            break;
        }
    }
}

/// Appends one member, doubling the reserved list in place when necessary.
///
/// @param[in,out] squad receiving squad
/// @param members seat's storage for this list
/// @param unit unit reference to append
void join(orders::SquadState& squad, const SquadMembers& members, oa_ref32 unit) {
    const auto count = static_cast<size_t>(orders::squad_list_count(squad));
    if (count >= members.units.size())
        member_store_error();
    if (squad.units_end == squad.units_limit) {
        const size_t capacity = count ? count * 2 : 1;
        if (capacity > members.units.size())
            member_store_error();
        squad.units_begin = members.base;
        squad.units_end =
            members.base + static_cast<uint32_t>(count) * orders::squad_list_entry_bytes;
        squad.units_limit =
            members.base + static_cast<uint32_t>(capacity) * orders::squad_list_entry_bytes;
    }
    members.units[count] = unit;
    squad.units_end += orders::squad_list_entry_bytes;
}

} // namespace

orders::SquadState&
sim_init_squad_record(orders::SquadState& squad, oa_ref32 seat, int32_t index) noexcept {
    squad.seat = seat;
    squad.number = index;
    squad.formation = 0;
    squad.occupied = 0;
    std::memset(squad.movement_tallies, 0, sizeof squad.movement_tallies);
    squad.dirty = 0;
    squad.list_tag = static_cast<uint8_t>(seat >> seat_tag_shift);
    squad.units_begin = 0;
    squad.units_end = 0;
    squad.units_limit = 0;
    for (int32_t slot = 0; slot < orders::squad_value_count; ++slot)
        squad.values[slot] = 0;
    return squad;
}

void sim_free_squads(KingdomsPlayer& seat, SquadTable& table) noexcept {
    if (!seat.squads)
        return;
    for (auto& squad : table) {
        squad.units_begin = 0;
        squad.units_end = 0;
        squad.units_limit = 0;
    }
    seat.squads = 0;
}

void sim_assign_unit_squad(
    KingdomsUnit& unit,
    oa_ref32 unit_ref,
    int32_t index,
    const KingdomsGame& game,
    const KingdomsPlayer& seat,
    SquadTable& table,
    const SquadLists& lists,
    const movement::Motion* motion,
    const SquadHooks& hooks
) {
    if (index != remove_from_squad &&
        (!(unit.flags & OA_KINGDOMS_UNIT_ALIVE) || (unit.flags & orders::k_unit_orders_held)))
        return;
    const auto previous = static_cast<int32_t>(unit.squad_index);
    if (previous == index)
        return;
    if (previous > 0) {
        if (previous >= orders::seat_squad_slots)
            member_store_error();
        leave(table[previous], lists[previous].units, unit_ref);
    }
    if (index > 0) {
        if (index >= orders::seat_squad_slots)
            member_store_error();
        join(table[index], lists[index], unit_ref);
    }
    unit.squad_index = static_cast<uint32_t>(index);
    if ((game.send_enable & OA_KINGDOMS_SEND_ENABLE) && seat.occupied &&
        (seat.status == orders::k_seat_status_active ||
         seat.status == orders::k_seat_status_allied) &&
        index >= 0 && unit.motion) {
        if (!motion) {
            std::fputs("missing squad unit motion\n", stderr);
            std::abort();
        }
        if (!motion->navigator)
            return;
        if (!hooks.notify_navigator) {
            std::fputs("missing squad notify_navigator\n", stderr);
            std::abort();
        }
        hooks.notify_navigator(hooks.context, motion->navigator);
    }
}

void sim_set_squad_dword(
    const KingdomsPlayer* seat, int32_t index, int32_t slot, int32_t value, SquadTable& table
) noexcept {
    if (has_squad(seat, index) && slot >= 0 && slot < orders::squad_value_count)
        table[index].values[slot] = value;
}

int32_t sim_squad_dword(
    const KingdomsPlayer* seat, int32_t index, int32_t slot, const SquadTable& table
) noexcept {
    if (!has_squad(seat, index) || slot < 0 || slot >= orders::squad_value_count)
        return 0;
    return table[index].values[slot];
}

int32_t
sim_squad_field(const KingdomsPlayer* seat, int32_t index, const SquadTable& table) noexcept {
    if (!has_squad(seat, index))
        return 0;
    return table[index].formation;
}

void sim_set_squad_mark(
    const KingdomsPlayer* seat, int32_t index, int32_t value, SquadTable& table
) noexcept {
    if (!has_squad(seat, index))
        return;
    auto& squad = table[index];
    if (squad.occupied != value) {
        squad.dirty = 1;
        squad.occupied = value;
    }
}

std::span<const std::string_view> not_implemented_routines() noexcept {
    return {};
}

} // namespace oa::kingdoms::sim::ai::squads
