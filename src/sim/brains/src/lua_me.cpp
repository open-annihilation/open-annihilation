// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The read-only `me` object: the seat's player, economy, units, squads and
// the built-in player's knowledge snapshot. Nothing here walks the seat's
// units to count them. A start is nil, and an alliance list is empty, when
// the seat has no match. Interface version 1 reads metal and energy as
// fields of `me`. Interface version 2 reads the same figures as
// `me.resources`, one row per resource, and those fields are nil.

#include "handles_internal.hpp"

#include "internal.hpp"
#include "read_only.hpp"

#include "oa/base/game_math.hpp"
#include "oa/core/player_setup.h"
#include "oa/core/world.h"
#include "oa/data/limits.hpp"
#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/ai.hpp"
#include "oa/sim/match_runtime.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>

namespace oa::sim::brains {
namespace {

char me_getter_token;
char me_method_token;
char me_values_token;

constexpr std::size_t most_members =
    static_cast<std::size_t>(data::limits::highest_enhanced_units_per_player);
constexpr uint64_t geometry_charge = 4;

void push_nil(lua_State* lua) {
    lua_pushnil(lua);
}

void push_bool(lua_State* lua, bool value) {
    lua_pushboolean(lua, value ? 1 : 0);
}

void charge_one(lua_State* lua) {
    script_host::charge_work(lua, script_host::element_charge);
}

void charge_sequence(lua_State* lua, std::size_t elements) {
    script_host::charge_work(
        lua, script_host::element_charge * (static_cast<uint64_t>(elements) + 1)
    );
}

bool name_used(lua_State* lua, const void* token, const char* name) {
    lua_rawgetp(lua, LUA_REGISTRYINDEX, token);
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        return false;
    }
    lua_getfield(lua, -1, name);
    const bool used = lua_type(lua, -1) != LUA_TNIL;
    lua_pop(lua, 2);
    return used;
}

void ensure_table(lua_State* lua, const void* token) {
    lua_rawgetp(lua, LUA_REGISTRYINDEX, token);
    if (lua_type(lua, -1) == LUA_TTABLE)
        return;
    lua_pop(lua, 1);
    lua_newtable(lua);
    lua_pushvalue(lua, -1);
    lua_rawsetp(lua, LUA_REGISTRYINDEX, token);
}

/// True when this seat still reads metal and energy as fields of `me`.
bool legacy_fields(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    return seat == nullptr || seat->interface_version < interface_version_list;
}

/// Charges one unit and pushes nil when the seat is on the resource list.
///
/// @return true when the caller should read a metal or energy field
bool legacy_store(lua_State* lua) {
    if (legacy_fields(lua))
        return true;
    charge_one(lua);
    push_nil(lua);
    return false;
}

const oa::Player* seat_record(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->player >= OA_PLAYER_COUNT)
        return nullptr;
    if (seat->match == nullptr) {
        if (seat->calls.host.world == nullptr)
            return nullptr;
        return &seat->calls.host.world->game.players[seat->player];
    }
    return &seat->match->state().game.players[seat->player];
}

void push_hidden(lua_State* lua, const char* name) {
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &me_values_token);
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        push_nil(lua);
        return;
    }
    lua_getfield(lua, -1, name);
    lua_remove(lua, -2);
}

bool read_squad(lua_State* lua, int index, const char* method, uint32_t* squad_number) {
    if (lua_isinteger(lua, index) == 0) {
        luaL_error(lua, "%s expects a squad from 0 to 9", method);
        return false;
    }
    const lua_Integer value = lua_tointeger(lua, index);
    if (value < 0 || value > 9) {
        luaL_error(lua, "%s expects a squad from 0 to 9", method);
        return false;
    }
    *squad_number = static_cast<uint32_t>(value);
    return true;
}

bool kept_in_squad(const Seat& seat, uint32_t squad_number, uint16_t slot) noexcept {
    if (squad_number != 0)
        return true;
    oa::World* world = nullptr;
    if (seat.match == nullptr)
        world = seat.calls.host.world;
    else
        world = &seat.match->state();
    if (world == nullptr)
        return false;
    const oa::Unit* unit = oa::world_unit_at(world, slot);
    if (unit == nullptr || unit->type_index == 0 || !oa::unit_is_live_target(unit->flags))
        return false;
    if (seat.calls.unit_squad == nullptr)
        return unit->squad == 0;
    try {
        return seat.calls.unit_squad(const_cast<sim::ai::ComputerHost*>(&seat.calls.host), slot) ==
               0;
    } catch (const std::exception&) {
        return false;
    }
}

bool copy_members(
    const Seat& seat,
    uint32_t squad_number,
    bool filter_squad_zero,
    uint16_t* out,
    std::size_t room,
    std::size_t* used
) {
    *used = 0;
    if (seat.match == nullptr) {
        if (seat.calls.host.squad_size == nullptr || seat.calls.host.squad_member == nullptr)
            return true;
        try {
            const auto squad = static_cast<sim::ai::Squad>(squad_number);
            const uint32_t count =
                seat.calls.host.squad_size(seat.calls.host.context, seat.player, squad);
            for (uint32_t index = 0; index < count && *used < room; ++index) {
                const uint16_t member = seat.calls.host.squad_member(
                    seat.calls.host.context, seat.player, squad, index
                );
                if (filter_squad_zero && !kept_in_squad(seat, squad_number, member))
                    continue;
                out[*used] = member;
                *used += 1;
            }
            return true;
        } catch (const std::exception&) {
            return false;
        }
    }
    try {
        if (seat.calls.host.squad_size != nullptr && seat.calls.host.squad_member != nullptr) {
            const auto squad = static_cast<sim::ai::Squad>(squad_number);
            const uint32_t count =
                seat.calls.host.squad_size(seat.calls.host.context, seat.player, squad);
            for (uint32_t index = 0; index < count && *used < room; ++index) {
                const uint16_t member = seat.calls.host.squad_member(
                    seat.calls.host.context, seat.player, squad, index
                );
                if (filter_squad_zero && !kept_in_squad(seat, squad_number, member))
                    continue;
                out[*used] = member;
                *used += 1;
            }
            return true;
        }
        const auto members = seat.match->squad_members(seat.player, squad_number);
        for (const uint16_t member : members) {
            if (*used >= room)
                break;
            if (filter_squad_zero && !kept_in_squad(seat, squad_number, member))
                continue;
            out[*used] = member;
            *used += 1;
        }
    } catch (const std::exception&) {
        return false;
    }
    return true;
}

bool watching_player(const oa::World& world, const oa::Player& record) {
    const oa::PlayerSetupInfo* info = oa::world_player_info(&world, &record);
    return info != nullptr && (info->options & OA_SETUP_OPTION_WATCHER) != 0;
}

const oa::data::brain_facts::MapStart*
mapped_start(const oa::data::brain_facts::GameFacts& facts, int16_t index) {
    for (const oa::data::brain_facts::MapStart& marker : facts.map_starts) {
        if (marker.index == index)
            return &marker;
    }
    return nullptr;
}

void push_player_start(lua_State* lua, const Seat& seat, const oa::World& world, uint8_t which) {
    lua_pushnil(lua);
    lua_setfield(lua, -2, "start");
    lua_pushnil(lua);
    lua_setfield(lua, -2, "start_x");
    lua_pushnil(lua);
    lua_setfield(lua, -2, "start_z");
    if (seat.facts == nullptr || seat.match == nullptr || which >= OA_PLAYER_COUNT)
        return;
    if (seat.facts->starts == oa::data::brain_facts::StartRule::unknown)
        return;
    const bool own_row = which == seat.player;
    const bool fixed = seat.facts->starts == oa::data::brain_facts::StartRule::fixed;
    if (!fixed && !own_row)
        return;
    const oa::Player& record = world.game.players[which];
    if (watching_player(world, record))
        return;
    const int16_t start_index = seat.facts->player_start[which];
    if (start_index < 0)
        return;
    lua_pushinteger(lua, static_cast<lua_Integer>(start_index) + 1);
    lua_setfield(lua, -2, "start");
    const oa::data::brain_facts::MapStart* marker = mapped_start(*seat.facts, start_index);
    if (marker == nullptr)
        return;
    script_host::push_fixed(lua, static_cast<int64_t>(marker->x) << 16);
    lua_setfield(lua, -2, "start_x");
    script_host::push_fixed(lua, static_cast<int64_t>(marker->z) << 16);
    lua_setfield(lua, -2, "start_z");
}

bool players_allied(const Seat& seat, uint8_t other) {
    if (seat.calls.host.allied != nullptr)
        return seat.calls.host.allied(seat.calls.host.context, seat.player, other);
    if (seat.match == nullptr)
        return false;
    return seat.match->allied(seat.player, other);
}

bool listed_roster(const Seat& seat) noexcept {
    return seat.match == nullptr && seat.calls.host.world == nullptr &&
           seat.calls.list_units != nullptr;
}

int32_t copy_listed(const Seat& seat, ListedUnit* rows, int32_t capacity) noexcept {
    if (rows == nullptr || capacity < 1)
        return 0;
    if (seat.calls.list_units == nullptr || seat.player >= OA_PLAYER_COUNT)
        return 0;
    try {
        int32_t wrote = seat.calls.list_units(
            const_cast<oa::sim::ai::ComputerHost*>(&seat.calls.host), seat.player, rows, capacity
        );
        if (wrote < 0)
            wrote = 0;
        if (wrote > capacity)
            wrote = capacity;
        return wrote;
    } catch (...) {
        return 0;
    }
}

std::size_t occupied_count(const Seat& seat) noexcept {
    if (seat.player >= OA_PLAYER_COUNT)
        return 0;
    if (listed_roster(seat))
        return static_cast<std::size_t>(copy_listed(seat, seat.listed.data(), listed_unit_cap));
    oa::World* world = nullptr;
    if (seat.match == nullptr)
        world = seat.calls.host.world;
    else
        world = &seat.match->state();
    if (world == nullptr)
        return 0;
    const oa::Player& record = world->game.players[seat.player];
    uint32_t span = 0;
    const oa::Unit* first = oa::world_player_units(world, &record, &span);
    if (first == nullptr)
        return 0;
    std::size_t found = 0;
    for (uint32_t step = 0; step < span; ++step) {
        if (first[step].type_index != 0)
            ++found;
    }
    return found;
}

void push_side(lua_State* lua, const Seat& seat, const oa::Player& record) {
    if (seat.match == nullptr) {
        push_nil(lua);
        return;
    }
    const oa::PlayerSetupInfo* info = oa::world_player_info(&seat.match->state(), &record);
    if (info == nullptr)
        push_nil(lua);
    else
        lua_pushinteger(lua, static_cast<lua_Integer>(info->side));
}

void push_team(lua_State* lua, const oa::Player& record) {
    if (record.team == OA_PLAYER_NO_TEAM)
        push_nil(lua);
    else
        lua_pushinteger(lua, static_cast<lua_Integer>(record.team));
}

int32_t wrapped_difference(int32_t later, int32_t earlier) noexcept {
    return static_cast<int32_t>(static_cast<uint32_t>(later) - static_cast<uint32_t>(earlier));
}

bool read_endpoint(
    lua_State* lua, int index, const char* function, oa::FixedVec3* out, bool* hidden
) {
    UnitRef ref{};
    if (to_unit(lua, index, &ref)) {
        const Seat* seat = seat_of(lua);
        if (seat == nullptr || unit_access(*seat, ref, Access::seen) != Read::allow) {
            *hidden = true;
            return true;
        }
        const oa::Unit* unit = oa::world_unit_at(&seat->match->state(), ref.slot);
        if (unit == nullptr) {
            *hidden = true;
            return true;
        }
        *out = unit->position;
        *hidden = false;
        return true;
    }
    *hidden = false;
    return read_position(lua, index, function, out);
}

/// Writes one resource row. A null record leaves the figures unknown.
void write_resource(
    ResourceAmount* row,
    const char* name,
    const oa::Player* record,
    float stored,
    float storage,
    float produced,
    float requested,
    float spent,
    double surplus,
    bool spent_known
) {
    row->name = name;
    row->known = record != nullptr;
    row->spent_known = record != nullptr && spent_known;
    if (record == nullptr)
        return;
    row->stored = stored;
    row->storage = storage;
    row->produced = produced;
    row->requested = requested;
    row->spent = spent;
    row->surplus = surplus;
}

/// Returns the last live settlement or the rates from the recording.
match_runtime::SettledSpending seat_spending(const Seat& seat) {
    if (seat.replay_seat)
        return {seat.replay_economy.energy_spent, seat.replay_economy.metal_spent};
    return seat.match->settled_spending(seat.player);
}

/// Writes metal, then energy. Fewer than two slots writes nothing.
///
/// @return how many rows were written
int32_t fill_game_resources(lua_State* lua, ResourceAmount* out, int32_t capacity) {
    if (out == nullptr || capacity < 2)
        return 0;
    const Seat* seat = seat_of(lua);
    const oa::Player* record = seat_record(lua);
    bool spent_known = false;
    match_runtime::SettledSpending spending{};
    if (seat != nullptr && seat->match != nullptr && seat->player < OA_PLAYER_COUNT) {
        spending = seat_spending(*seat);
        spent_known = true;
    }
    write_resource(
        &out[0],
        "metal",
        record,
        record == nullptr ? 0.0f : record->metal,
        record == nullptr ? 0.0f : record->metal_storage,
        record == nullptr ? 0.0f : record->metal_produced,
        record == nullptr ? 0.0f : record->metal_requested,
        spending.metal,
        record == nullptr ? 0.0 : oa::player_metal_surplus(record),
        spent_known
    );
    write_resource(
        &out[1],
        "energy",
        record,
        record == nullptr ? 0.0f : record->energy,
        record == nullptr ? 0.0f : record->energy_storage,
        record == nullptr ? 0.0f : record->energy_produced,
        record == nullptr ? 0.0f : record->energy_requested,
        spending.energy,
        record == nullptr ? 0.0 : oa::player_energy_surplus(record),
        spent_known
    );
    return 2;
}

/// Asks the seat's call, or fills metal and energy when that call is null.
///
/// @return how many rows were written, never more than `capacity`
int32_t collect_resources(lua_State* lua, ResourceAmount* out, int32_t capacity) {
    if (out == nullptr || capacity <= 0)
        return 0;
    const Seat* seat = seat_of(lua);
    int32_t wrote = 0;
    if (seat != nullptr && seat->calls.resources != nullptr) {
        wrote = seat->calls.resources(
            const_cast<sim::ai::ComputerHost*>(&seat->calls.host), seat->player, out, capacity
        );
    } else {
        wrote = fill_game_resources(lua, out, capacity);
    }
    if (wrote < 0)
        wrote = 0;
    if (wrote > capacity)
        wrote = capacity;
    return wrote;
}

/// Pushes one figure as `f32`, or nil when it is unknown.
void push_figure(lua_State* lua, bool known, float value) {
    if (!known)
        push_nil(lua);
    else
        script_host::push_f32(lua, value);
}

/// Pushes one read-only resource row.
void push_resource_row(lua_State* lua, const ResourceAmount& amount) {
    lua_createtable(lua, 0, 7);
    lua_pushstring(lua, amount.name == nullptr ? "" : amount.name);
    lua_setfield(lua, -2, "name");
    push_figure(lua, amount.known, amount.stored);
    lua_setfield(lua, -2, "stored");
    push_figure(lua, amount.known, amount.storage);
    lua_setfield(lua, -2, "storage");
    push_figure(lua, amount.known, amount.produced);
    lua_setfield(lua, -2, "produced");
    push_figure(lua, amount.known, amount.requested);
    lua_setfield(lua, -2, "requested");
    push_figure(lua, amount.known && amount.spent_known, amount.spent);
    lua_setfield(lua, -2, "spent");
    if (!amount.known)
        push_nil(lua);
    else
        lua_pushnumber(lua, amount.surplus);
    lua_setfield(lua, -2, "surplus");
    push_read_only(lua, "me is read-only");
}

/// Pushes a fresh read-only list of `count` rows.
void push_resource_list(lua_State* lua, const ResourceAmount* amounts, int32_t count) {
    lua_createtable(lua, count, 0);
    for (int32_t index = 0; index < count; ++index) {
        push_resource_row(lua, amounts[index]);
        lua_rawseti(lua, -2, static_cast<lua_Integer>(index) + 1);
    }
    push_read_only(lua, "me is read-only");
}

extern "C" {

int me_index(lua_State* lua) {
    if (lua_type(lua, 2) != LUA_TSTRING)
        return 0;
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &me_getter_token);
    if (lua_type(lua, -1) == LUA_TTABLE) {
        lua_pushvalue(lua, 2);
        lua_rawget(lua, -2);
        if (lua_isfunction(lua, -1) != 0) {
            lua_call(lua, 0, 1);
            return 1;
        }
        lua_pop(lua, 1);
    }
    lua_pop(lua, 1);
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &me_method_token);
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        return 0;
    }
    lua_pushvalue(lua, 2);
    lua_rawget(lua, -2);
    if (lua_isfunction(lua, -1) != 0)
        return 1;
    return 0;
}

int me_newindex(lua_State* lua) {
    return luaL_error(lua, "me is read-only");
}

int getter_player(lua_State* lua) {
    charge_one(lua);
    push_hidden(lua, "player");
    return 1;
}

int getter_level(lua_State* lua) {
    charge_one(lua);
    push_hidden(lua, "level");
    return 1;
}

int getter_difficulty(lua_State* lua) {
    charge_one(lua);
    push_hidden(lua, "difficulty");
    return 1;
}

int getter_options(lua_State* lua) {
    charge_one(lua);
    push_hidden(lua, "options");
    return 1;
}

int getter_name(lua_State* lua) {
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    push_text(lua, record->name, sizeof record->name);
    return 1;
}

int getter_side(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    const oa::Player* record = seat_record(lua);
    if (seat == nullptr || record == nullptr) {
        push_nil(lua);
        return 1;
    }
    push_side(lua, *seat, *record);
    return 1;
}

int getter_side_name(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    const oa::Player* record = seat_record(lua);
    if (seat == nullptr || seat->match == nullptr || record == nullptr) {
        push_nil(lua);
        return 1;
    }
    const oa::World& world = seat->match->state();
    const oa::PlayerSetupInfo* info = oa::world_player_info(&world, record);
    const oa::Side* side = info != nullptr ? oa::world_side(&world, info->side) : nullptr;
    if (side == nullptr) {
        push_nil(lua);
        return 1;
    }
    push_text(lua, side->name, sizeof side->name);
    return 1;
}

int getter_team(lua_State* lua) {
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    push_team(lua, *record);
    return 1;
}

int getter_color(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    const oa::Player* record = seat_record(lua);
    if (seat == nullptr || seat->match == nullptr || record == nullptr) {
        push_nil(lua);
        return 1;
    }
    const oa::PlayerSetupInfo* info = oa::world_player_info(&seat->match->state(), record);
    if (info == nullptr) {
        push_nil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(info->color));
    return 1;
}

int getter_energy(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->energy);
    return 1;
}

int getter_metal(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->metal);
    return 1;
}

int getter_energy_storage(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->energy_storage);
    return 1;
}

int getter_metal_storage(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->metal_storage);
    return 1;
}

int getter_energy_produced(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->energy_produced);
    return 1;
}

int getter_metal_produced(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->metal_produced);
    return 1;
}

int getter_energy_requested(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->energy_requested);
    return 1;
}

int getter_metal_requested(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::push_f32(lua, record->metal_requested);
    return 1;
}

// What the seat's economy paid out at its last settlement. A seat with no
// match has no settlement, so the field is nil.
int push_spent(lua_State* lua, bool metal) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->match == nullptr || seat->player >= OA_PLAYER_COUNT) {
        push_nil(lua);
        return 1;
    }
    const match_runtime::SettledSpending spending = seat_spending(*seat);
    script_host::push_f32(lua, metal ? spending.metal : spending.energy);
    return 1;
}

int getter_energy_spent(lua_State* lua) {
    return push_spent(lua, false);
}

int getter_metal_spent(lua_State* lua) {
    return push_spent(lua, true);
}

int getter_energy_surplus(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    lua_pushnumber(lua, oa::player_energy_surplus(record));
    return 1;
}

int getter_metal_surplus(lua_State* lua) {
    if (!legacy_store(lua))
        return 1;
    charge_one(lua);
    const oa::Player* record = seat_record(lua);
    if (record == nullptr) {
        push_nil(lua);
        return 1;
    }
    lua_pushnumber(lua, oa::player_metal_surplus(record));
    return 1;
}

int getter_tick(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    if (seat == nullptr) {
        push_nil(lua);
        return 1;
    }
    if (seat->match == nullptr) {
        if (seat->calls.host.world == nullptr) {
            push_nil(lua);
            return 1;
        }
        lua_pushinteger(lua, static_cast<lua_Integer>(seat->calls.host.world->game.tick));
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(seat->match->state().game.tick));
    return 1;
}

int getter_handed_over(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    push_bool(lua, seat != nullptr && seat->handed_over);
    return 1;
}

int getter_replay(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    push_bool(lua, seat != nullptr && seat->replay_seat);
    return 1;
}

int getter_refused(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->match == nullptr) {
        push_nil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(seat->refused_assignments));
    return 1;
}

int knowledge_owned(lua_State* lua) {
    charge_one(lua);
    if (lua_isinteger(lua, 2) == 0) {
        lua_pushinteger(lua, 0);
        return 1;
    }
    const lua_Integer type_index = lua_tointeger(lua, 2);
    if (type_index < 0) {
        lua_pushinteger(lua, 0);
        return 1;
    }
    lua_rawgeti(lua, lua_upvalueindex(1), type_index);
    if (lua_type(lua, -1) != LUA_TNUMBER) {
        lua_pop(lua, 1);
        lua_pushinteger(lua, 0);
    }
    return 1;
}

int getter_knowledge(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->calls.knowledge == nullptr) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    uint32_t refreshed = 0;
    const sim::ai::ComputerKnowledge* knowledge = nullptr;
    try {
        knowledge = seat->calls.knowledge(
            const_cast<sim::ai::ComputerHost*>(&seat->calls.host), seat->player, &refreshed
        );
    } catch (const std::exception&) {
        knowledge = nullptr;
    }
    if (knowledge == nullptr) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    const int32_t builders = knowledge->builder_count;
    const oa::FixedVec3 base = knowledge->base_position;
    const oa::World* world = nullptr;
    if (seat->match != nullptr)
        world = &seat->match->state();
    else
        world = seat->calls.host.world;
    const uint32_t type_count = world != nullptr ? world->unit_def_count : 0;
    const int16_t* counts = knowledge->owned_counts;
    charge_sequence(lua, counts == nullptr ? 0 : type_count);
    lua_createtable(lua, 0, 4);
    lua_pushinteger(lua, static_cast<lua_Integer>(refreshed));
    lua_setfield(lua, -2, "tick");
    lua_pushinteger(lua, static_cast<lua_Integer>(builders));
    lua_setfield(lua, -2, "builders");
    push_position(lua, base);
    lua_setfield(lua, -2, "base");
    lua_newtable(lua);
    if (counts != nullptr) {
        for (uint32_t type_index = 0; type_index < type_count; ++type_index) {
            lua_pushinteger(lua, static_cast<lua_Integer>(counts[type_index]));
            lua_rawseti(lua, -2, static_cast<lua_Integer>(type_index));
        }
    }
    lua_pushcclosure(lua, knowledge_owned, 1);
    lua_setfield(lua, -2, "owned");
    return 1;
}

int getter_builds_held_until(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->calls.builds_held_until == nullptr) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    uint32_t held = 0;
    bool failed = false;
    try {
        held = seat->calls.builds_held_until(
            const_cast<sim::ai::ComputerHost*>(&seat->calls.host), seat->player
        );
    } catch (const std::exception&) {
        failed = true;
    }
    charge_one(lua);
    if (failed) {
        push_nil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(held));
    return 1;
}

int method_allied(lua_State* lua) {
    if (lua_isinteger(lua, 2) == 0)
        return luaL_error(lua, "allied expects a player from 0 to 9");
    const lua_Integer which = lua_tointeger(lua, 2);
    if (which < 0 || which > 9)
        return luaL_error(lua, "allied expects a player from 0 to 9");
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->match == nullptr) {
        push_nil(lua);
        return 1;
    }
    bool allied = false;
    try {
        allied = players_allied(*seat, static_cast<uint8_t>(which));
    } catch (const std::exception&) {
        push_nil(lua);
        return 1;
    }
    push_bool(lua, allied);
    return 1;
}

int method_allies(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    std::array<uint8_t, OA_PLAYER_COUNT> allies{};
    std::size_t found = 0;
    if (seat != nullptr && seat->match != nullptr) {
        for (uint8_t which = 0; which < OA_PLAYER_COUNT; ++which) {
            if (which == seat->player)
                continue;
            bool allied = false;
            try {
                allied = players_allied(*seat, which);
            } catch (const std::exception&) {
                allied = false;
            }
            if (!allied)
                continue;
            allies[found] = which;
            ++found;
        }
    }
    charge_sequence(lua, found);
    lua_createtable(lua, static_cast<int>(found), 0);
    for (std::size_t row = 0; row < found; ++row) {
        lua_pushinteger(lua, static_cast<lua_Integer>(allies[row]));
        lua_rawseti(lua, -2, static_cast<lua_Integer>(row + 1));
    }
    return 1;
}

int method_players(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    const oa::World* world = nullptr;
    if (seat != nullptr) {
        if (seat->match != nullptr)
            world = &seat->match->state();
        else
            world = seat->calls.host.world;
    }
    std::array<uint8_t, OA_PLAYER_COUNT> listed{};
    std::size_t found = 0;
    if (world != nullptr) {
        for (uint8_t which = 0; which < OA_PLAYER_COUNT; ++which) {
            if (world->game.players[which].in_use == 0)
                continue;
            listed[found] = which;
            ++found;
        }
    }

    // Each row's allies, excluding that player, in index order. The bits are
    // the match's table as it is held now. No match means an empty list.
    struct RowAllies {
        std::array<uint8_t, OA_PLAYER_COUNT> allies{};
        uint8_t count{};
    };

    std::array<RowAllies, OA_PLAYER_COUNT> row_allies{};
    uint64_t ally_units = 0;
    if (found > 0) {
        for (std::size_t row = 0; row < found; ++row) {
            const uint8_t owner = listed[row];
            uint8_t count = 0;
            if (seat != nullptr && seat->match != nullptr) {
                for (uint8_t other = 0; other < OA_PLAYER_COUNT; ++other) {
                    if (other == owner)
                        continue;
                    if (!seat->match->allied(owner, other))
                        continue;
                    row_allies[row].allies[count] = other;
                    ++count;
                }
            }
            row_allies[row].count = count;
            ally_units += static_cast<uint64_t>(count) + 1;
        }
    }
    charge_sequence(lua, found);
    if (ally_units != 0)
        script_host::charge_work(lua, script_host::element_charge * ally_units);
    lua_createtable(lua, static_cast<int>(found), 0);
    const int sequence = lua_gettop(lua);
    if (seat == nullptr || world == nullptr)
        return 1;
    for (std::size_t row = 0; row < found; ++row) {
        const uint8_t which = listed[row];
        const oa::Player& record = world->game.players[which];
        lua_createtable(lua, 0, 11);
        lua_pushinteger(lua, static_cast<lua_Integer>(which));
        lua_setfield(lua, -2, "player");
        push_text(lua, record.name, sizeof record.name);
        lua_setfield(lua, -2, "name");
        push_side(lua, *seat, record);
        lua_setfield(lua, -2, "side");
        push_team(lua, record);
        lua_setfield(lua, -2, "team");
        bool allied = false;
        try {
            allied = players_allied(*seat, which);
        } catch (const std::exception&) {
            allied = false;
        }
        push_bool(lua, allied);
        lua_setfield(lua, -2, "allied");
        push_bool(lua, record.status == OA_PLAYER_STATUS_COMPUTER);
        lua_setfield(lua, -2, "computer");
        push_bool(lua, record.unit_count > 0);
        lua_setfield(lua, -2, "alive");
        push_player_start(lua, *seat, *world, which);
        lua_createtable(lua, static_cast<int>(row_allies[row].count), 0);
        for (uint8_t ally = 0; ally < row_allies[row].count; ++ally) {
            lua_pushinteger(lua, static_cast<lua_Integer>(row_allies[row].allies[ally]));
            lua_rawseti(lua, -2, static_cast<lua_Integer>(ally + 1));
        }
        lua_setfield(lua, -2, "allies");
        lua_rawseti(lua, sequence, static_cast<lua_Integer>(row + 1));
    }
    return 1;
}

int method_units(lua_State* lua) {
    Seat* seat = seat_of(lua);
    if (seat != nullptr && listed_roster(*seat)) {
        const int32_t found = copy_listed(*seat, seat->listed.data(), listed_unit_cap);
        // The handles are pushed after this copy. A getter that lists again
        // writes the same rows, and must not change which slots this call returns.
        std::array<uint16_t, listed_unit_cap> slots{};
        for (int32_t row = 0; row < found; ++row)
            slots[static_cast<std::size_t>(row)] = seat->listed[static_cast<std::size_t>(row)].slot;
        charge_sequence(lua, static_cast<std::size_t>(found));
        lua_createtable(lua, found, 0);
        const int sequence = lua_gettop(lua);
        for (int32_t row = 0; row < found; ++row) {
            push_unit(lua, *seat, seat_unit_ref(*seat, slots[static_cast<std::size_t>(row)]));
            lua_rawseti(lua, sequence, static_cast<lua_Integer>(row + 1));
        }
        return 1;
    }
    const std::size_t found = seat == nullptr ? 0 : occupied_count(*seat);
    charge_sequence(lua, found);
    lua_createtable(lua, static_cast<int>(found), 0);
    if (seat == nullptr || found == 0)
        return 1;
    oa::World* world = nullptr;
    if (seat->match != nullptr)
        world = &seat->match->state();
    else
        world = seat->calls.host.world;
    if (world == nullptr || seat->player >= OA_PLAYER_COUNT)
        return 1;
    const oa::Player& record = world->game.players[seat->player];
    uint32_t span = 0;
    const oa::Unit* first = oa::world_player_units(world, &record, &span);
    if (first == nullptr)
        return 1;
    lua_Integer row = 0;
    const int sequence = lua_gettop(lua);
    for (uint32_t step = 0; step < span && static_cast<std::size_t>(row) < found; ++step) {
        if (first[step].type_index == 0)
            continue;
        // The handle names the record's place in the table. Unit.id is that
        // place once a world is initialised, and a cleared id must not send
        // the squad sort's stance write to slot 0.
        const uint32_t slot = oa::world_unit_slot(world, &first[step]);
        if (slot > 65535u)
            continue;
        push_unit(lua, *seat, seat_unit_ref(*seat, static_cast<uint16_t>(slot)));
        lua_rawseti(lua, sequence, ++row);
    }
    return 1;
}

int method_each_unit(lua_State* lua) {
    if (lua_type(lua, 2) != LUA_TFUNCTION)
        return luaL_error(lua, "each_unit expects a function");
    Seat* seat = seat_of(lua);
    std::array<UnitRef, most_members> held{};
    std::size_t found = 0;
    if (seat != nullptr && listed_roster(*seat)) {
        const int32_t wrote = copy_listed(*seat, seat->listed.data(), listed_unit_cap);
        const std::size_t count = static_cast<std::size_t>(wrote);
        const std::size_t limit = count < held.size() ? count : held.size();
        for (std::size_t row = 0; row < limit; ++row)
            held[row] = seat_unit_ref(*seat, seat->listed[row].slot);
        found = limit;
    } else if (seat != nullptr && seat->player < OA_PLAYER_COUNT) {
        oa::World* world = nullptr;
        if (seat->match != nullptr)
            world = &seat->match->state();
        else
            world = seat->calls.host.world;
        if (world != nullptr) {
            const oa::Player& record = world->game.players[seat->player];
            uint32_t span = 0;
            const oa::Unit* first = oa::world_player_units(world, &record, &span);
            if (first != nullptr) {
                for (uint32_t step = 0; step < span && found < held.size(); ++step) {
                    if (first[step].type_index == 0)
                        continue;
                    const uint32_t slot = oa::world_unit_slot(world, &first[step]);
                    if (slot > 65535u)
                        continue;
                    held[found] = seat_unit_ref(*seat, static_cast<uint16_t>(slot));
                    ++found;
                }
            }
        }
    }
    charge_sequence(lua, found);
    for (std::size_t row = 0; row < found; ++row) {
        lua_pushvalue(lua, 2);
        push_unit(lua, *seat, held[row]);
        lua_call(lua, 1, 0);
    }
    return 0;
}

int method_unit_count(lua_State* lua) {
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    std::size_t found = 0;
    // The match keeps the count in Player.unit_count, raised as a unit takes
    // a slot and lowered as its slot is freed, so it is the occupied slots
    // the walk would find. A seat with no match walks its host's world.
    if (seat != nullptr && listed_roster(*seat))
        found = static_cast<std::size_t>(copy_listed(*seat, seat->listed.data(), listed_unit_cap));
    else if (seat != nullptr && seat->match != nullptr && seat->player < OA_PLAYER_COUNT)
        found = seat->match->state().game.players[seat->player].unit_count;
    else if (seat != nullptr)
        found = occupied_count(*seat);
    lua_pushinteger(lua, static_cast<lua_Integer>(found));
    return 1;
}

int method_squad_size(lua_State* lua) {
    uint32_t squad_number = 0;
    if (!read_squad(lua, 2, "squad_size", &squad_number))
        return 0;
    charge_one(lua);
    const Seat* seat = seat_of(lua);
    std::size_t used = 0;
    bool failed = false;
    if (seat != nullptr && seat->match == nullptr) {
        if (seat->calls.host.squad_size != nullptr) {
            try {
                used = seat->calls.host.squad_size(
                    seat->calls.host.context,
                    seat->player,
                    static_cast<sim::ai::Squad>(squad_number)
                );
            } catch (const std::exception&) {
                failed = true;
            }
        }
    } else if (seat != nullptr && seat->match != nullptr) {
        try {
            if (seat->calls.host.squad_size != nullptr) {
                used = seat->calls.host.squad_size(
                    seat->calls.host.context,
                    seat->player,
                    static_cast<sim::ai::Squad>(squad_number)
                );
            } else {
                used = seat->match->squad_members(seat->player, squad_number).size();
            }
        } catch (const std::exception&) {
            failed = true;
        }
    }
    if (failed) {
        push_nil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(used));
    return 1;
}

int method_squad_member(lua_State* lua) {
    uint32_t squad_number = 0;
    if (!read_squad(lua, 2, "squad_member", &squad_number))
        return 0;
    if (lua_isinteger(lua, 3) == 0) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    const lua_Integer at = lua_tointeger(lua, 3);
    charge_one(lua);
    if (at < 1) {
        push_nil(lua);
        return 1;
    }
    Seat* seat = seat_of(lua);
    std::array<uint16_t, most_members> slots{};
    std::size_t used = 0;
    const bool copied = seat != nullptr &&
                        copy_members(*seat, squad_number, false, slots.data(), slots.size(), &used);
    if (!copied || static_cast<std::size_t>(at) > used) {
        push_nil(lua);
        return 1;
    }
    if (seat == nullptr) {
        push_nil(lua);
        return 1;
    }
    push_unit(lua, *seat, seat_unit_ref(*seat, slots[static_cast<std::size_t>(at - 1)]));
    return 1;
}

int method_squad(lua_State* lua) {
    uint32_t squad_number = 0;
    if (!read_squad(lua, 2, "squad", &squad_number))
        return 0;
    Seat* seat = seat_of(lua);
    std::array<uint16_t, most_members> slots{};
    std::size_t used = 0;
    const bool copied = seat != nullptr &&
                        copy_members(*seat, squad_number, true, slots.data(), slots.size(), &used);
    if (!copied) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    charge_sequence(lua, used);
    lua_createtable(lua, static_cast<int>(used), 0);
    if (seat == nullptr)
        return 1;
    const int sequence = lua_gettop(lua);
    for (std::size_t row = 0; row < used; ++row) {
        push_unit(lua, *seat, seat_unit_ref(*seat, slots[row]));
        lua_rawseti(lua, sequence, static_cast<lua_Integer>(row + 1));
    }
    return 1;
}

int method_assign(lua_State* lua) {
    UnitRef ref{};
    if (!to_unit(lua, 2, &ref))
        return luaL_error(lua, "assign expects a unit");
    uint32_t squad_number = 0;
    if (!read_squad(lua, 3, "assign", &squad_number))
        return 0;
    charge_one(lua);
    Seat* seat = seat_of(lua);
    // A replay seat changes no squad.
    if (seat == nullptr || seat->replay_seat || !seat_owns(*seat, ref)) {
        if (seat != nullptr)
            seat->refused_assignments += 1;
        push_bool(lua, false);
        return 1;
    }
    bool failed = false;
    try {
        if (seat->calls.host.set_squad != nullptr) {
            seat->calls.host.set_squad(
                seat->calls.host.context, ref.slot, static_cast<sim::ai::Squad>(squad_number)
            );
        } else if (seat->match != nullptr) {
            seat->match->set_unit_squad(ref.slot, squad_number);
        } else {
            failed = true;
        }
    } catch (const std::exception&) {
        failed = true;
    }
    if (failed) {
        seat->refused_assignments += 1;
        push_bool(lua, false);
        return 1;
    }
    push_bool(lua, true);
    return 1;
}

int brain_distance(lua_State* lua) {
    oa::FixedVec3 from{};
    oa::FixedVec3 to{};
    bool from_hidden = false;
    bool to_hidden = false;
    if (!read_endpoint(lua, 1, "brain.distance", &from, &from_hidden))
        return 0;
    if (!read_endpoint(lua, 2, "brain.distance", &to, &to_hidden))
        return 0;
    script_host::charge_work(lua, geometry_charge);
    if (from_hidden || to_hidden) {
        push_nil(lua);
        return 1;
    }
    const int32_t dx = wrapped_difference(to.x, from.x);
    const int32_t dz = wrapped_difference(to.z, from.z);
    const auto length = oa::base::game_math::distance(dx, dz);
    script_host::push_fixed(lua, static_cast<int64_t>(length));
    return 1;
}

int brain_direction(lua_State* lua) {
    oa::FixedVec3 from{};
    oa::FixedVec3 to{};
    bool from_hidden = false;
    bool to_hidden = false;
    if (!read_endpoint(lua, 1, "brain.direction", &from, &from_hidden))
        return 0;
    if (!read_endpoint(lua, 2, "brain.direction", &to, &to_hidden))
        return 0;
    script_host::charge_work(lua, geometry_charge);
    if (from_hidden || to_hidden) {
        push_nil(lua);
        return 1;
    }
    const int32_t dx = wrapped_difference(to.x, from.x);
    const int32_t dz = wrapped_difference(to.z, from.z);
    const auto heading = oa::base::game_math::direction(dx, dz);
    lua_pushinteger(lua, static_cast<lua_Integer>(heading));
    return 1;
}

int getter_resources(lua_State* lua) {
    const Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->interface_version < interface_version_list) {
        charge_one(lua);
        push_nil(lua);
        return 1;
    }
    ResourceAmount amounts[static_cast<std::size_t>(resource_list_cap)]{};
    const int32_t count = collect_resources(lua, amounts, resource_list_cap);
    charge_sequence(lua, static_cast<std::size_t>(count));
    push_resource_list(lua, amounts, count);
    return 1;
}

int brain_interface(lua_State* lua) {
    Seat* seat = seat_of(lua);
    const int arguments = lua_gettop(lua);
    if (arguments == 0) {
        charge_one(lua);
        const int version =
            seat == nullptr ? static_cast<int>(interface_version_fields) : seat->interface_version;
        lua_pushinteger(lua, version);
        return 1;
    }
    if (arguments != 1 || lua_isinteger(lua, 1) == 0)
        return luaL_error(lua, "brain.interface: argument 1 must be 1 or 2");
    const lua_Integer asked = lua_tointeger(lua, 1);
    if (asked != static_cast<lua_Integer>(interface_version_fields) &&
        asked != static_cast<lua_Integer>(interface_version_list))
        return luaL_error(lua, "brain.interface: argument 1 must be 1 or 2");
    charge_one(lua);
    if (seat != nullptr)
        seat->interface_version = static_cast<uint8_t>(asked);
    lua_pushinteger(lua, asked);
    return 1;
}

} // extern "C"

void move_field(lua_State* lua, int table_index, int hidden_index, const char* name) {
    lua_getfield(lua, table_index, name);
    lua_setfield(lua, hidden_index, name);
    lua_pushnil(lua);
    lua_setfield(lua, table_index, name);
}

void reject_duplicate(lua_State* lua, const char* name) {
    if (name_used(lua, &me_getter_token, name) || name_used(lua, &me_method_token, name))
        luaL_error(lua, "%s was added twice", name);
}

} // namespace

void add_me_getter(lua_State* lua, const char* name, lua_CFunction function) {
    if (name == nullptr || function == nullptr)
        return;
    ensure_table(lua, &me_getter_token);
    lua_pop(lua, 1);
    ensure_table(lua, &me_method_token);
    lua_pop(lua, 1);
    reject_duplicate(lua, name);
    ensure_table(lua, &me_getter_token);
    lua_pushcfunction(lua, function);
    lua_setfield(lua, -2, name);
    lua_pop(lua, 1);
}

void add_me_method(lua_State* lua, const char* name, lua_CFunction function) {
    if (name == nullptr || function == nullptr)
        return;
    ensure_table(lua, &me_getter_token);
    lua_pop(lua, 1);
    ensure_table(lua, &me_method_token);
    lua_pop(lua, 1);
    reject_duplicate(lua, name);
    ensure_table(lua, &me_method_token);
    lua_pushcfunction(lua, function);
    lua_setfield(lua, -2, name);
    lua_pop(lua, 1);
}

void set_hidden_difficulty(lua_State* lua, const char* difficulty) {
    if (lua == nullptr || difficulty == nullptr)
        return;
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &me_values_token);
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        return;
    }
    lua_pushstring(lua, difficulty);
    lua_setfield(lua, -2, "difficulty");
    lua_pop(lua, 1);
}

void install_me(lua_State* lua, Seat& seat) {
    store_seat(lua, seat);
    lua_getglobal(lua, "me");
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        lua_newtable(lua);
        lua_pushvalue(lua, -1);
        lua_setglobal(lua, "me");
    }
    const int table_index = lua_gettop(lua);
    lua_newtable(lua);
    const int hidden_index = lua_gettop(lua);
    move_field(lua, table_index, hidden_index, "player");
    move_field(lua, table_index, hidden_index, "level");
    move_field(lua, table_index, hidden_index, "difficulty");
    move_field(lua, table_index, hidden_index, "options");
    lua_pushvalue(lua, hidden_index);
    lua_rawsetp(lua, LUA_REGISTRYINDEX, &me_values_token);

    lua_newtable(lua);
    lua_pushcfunction(lua, me_index);
    lua_setfield(lua, -2, "__index");
    lua_pushcfunction(lua, me_newindex);
    lua_setfield(lua, -2, "__newindex");
    lua_pushboolean(lua, 0);
    lua_setfield(lua, -2, "__metatable");
    lua_setmetatable(lua, table_index);
    lua_pop(lua, 2);

    add_me_getter(lua, "player", getter_player);
    add_me_getter(lua, "level", getter_level);
    add_me_getter(lua, "difficulty", getter_difficulty);
    add_me_getter(lua, "options", getter_options);
    add_me_getter(lua, "name", getter_name);
    add_me_getter(lua, "side", getter_side);
    add_me_getter(lua, "side_name", getter_side_name);
    add_me_getter(lua, "team", getter_team);
    add_me_getter(lua, "color", getter_color);
    add_me_getter(lua, "energy", getter_energy);
    add_me_getter(lua, "metal", getter_metal);
    add_me_getter(lua, "energy_storage", getter_energy_storage);
    add_me_getter(lua, "metal_storage", getter_metal_storage);
    add_me_getter(lua, "energy_produced", getter_energy_produced);
    add_me_getter(lua, "metal_produced", getter_metal_produced);
    add_me_getter(lua, "energy_requested", getter_energy_requested);
    add_me_getter(lua, "metal_requested", getter_metal_requested);
    add_me_getter(lua, "energy_spent", getter_energy_spent);
    add_me_getter(lua, "metal_spent", getter_metal_spent);
    add_me_getter(lua, "energy_surplus", getter_energy_surplus);
    add_me_getter(lua, "metal_surplus", getter_metal_surplus);
    add_me_getter(lua, "resources", getter_resources);
    add_me_getter(lua, "tick", getter_tick);
    add_me_getter(lua, "handed_over", getter_handed_over);
    add_me_getter(lua, "replay", getter_replay);
    add_me_getter(lua, "refused_assignments", getter_refused);
    add_me_getter(lua, "knowledge", getter_knowledge);
    add_me_getter(lua, "builds_held_until", getter_builds_held_until);
    add_me_method(lua, "allied", method_allied);
    add_me_method(lua, "allies", method_allies);
    add_me_method(lua, "players", method_players);
    add_me_method(lua, "units", method_units);
    add_me_method(lua, "each_unit", method_each_unit);
    add_me_method(lua, "unit_count", method_unit_count);
    add_me_method(lua, "squad_size", method_squad_size);
    add_me_method(lua, "squad_member", method_squad_member);
    add_me_method(lua, "squad", method_squad);
    add_me_method(lua, "assign", method_assign);

    lua_getglobal(lua, "brain");
    if (lua_type(lua, -1) != LUA_TTABLE) {
        lua_pop(lua, 1);
        lua_newtable(lua);
    }
    lua_pushcfunction(lua, brain_distance);
    lua_setfield(lua, -2, "distance");
    lua_pushcfunction(lua, brain_direction);
    lua_setfield(lua, -2, "direction");
    lua_pushcfunction(lua, brain_interface);
    lua_setfield(lua, -2, "interface");
    lua_setglobal(lua, "brain");
}

} // namespace oa::sim::brains
