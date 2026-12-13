// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// brain.unit_set. Outside a match the function returns nil and does not read
// the call's argument. Install does not read the seat's match.
//
// The tensor is {fields, limit, 1}. Row i is handles[i]. A contact contributes
// its place and whether its type can fly; every other field is 0.

#include "lua_unit_sets.hpp"

#include "handles_internal.hpp"
#include "internal.hpp"
#include "lua_networks.hpp"

#include "oa/core/player.h"
#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/world.h"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/detection.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/unit_movement/movement.hpp"

#include "lua.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace oa::sim::brains {
namespace {

constexpr int32_t share_one = 65536;
constexpr int32_t stored_max = 2147483646;
constexpr uint32_t limit_max = 1024;
constexpr uint8_t field_max = 16;
constexpr uint8_t order_idle = 0x40;

enum class Who : uint8_t { own, allies, enemies, contacts };

enum class Field : uint8_t {
    x,
    z,
    health,
    build,
    vx,
    vz,
    heading_x,
    heading_z,
    type,
    cost,
    builder,
    idle,
    moving,
    armed,
    air
};

constexpr uint8_t known_fields = 15;

const char* who_names[] = {"own", "allies", "enemies", "contacts"};

const char* field_names[] = {
    "x",
    "z",
    "health",
    "build",
    "vx",
    "vz",
    "heading_x",
    "heading_z",
    "type",
    "cost",
    "builder",
    "idle",
    "moving",
    "armed",
    "air",
};

struct Pick {
    uint16_t slot{};
    uint16_t id{};
    uint64_t dist_lo{};
    uint64_t dist_hi{};
};

bool same_name(const char* held, const char* want) {
    return held != nullptr && want != nullptr && std::strcmp(held, want) == 0;
}

bool nearer(const Pick& earlier, const Pick& later) {
    if (earlier.dist_hi != later.dist_hi)
        return earlier.dist_hi < later.dist_hi;
    if (earlier.dist_lo != later.dist_lo)
        return earlier.dist_lo < later.dist_lo;
    return earlier.id < later.id;
}

void add_square(uint64_t* hi, uint64_t* lo, int32_t from, int32_t to) {
    const int64_t delta = static_cast<int64_t>(from) - static_cast<int64_t>(to);
    const uint64_t magnitude =
        delta < 0 ? static_cast<uint64_t>(-delta) : static_cast<uint64_t>(delta);
    const uint64_t square = magnitude * magnitude;
    const uint64_t sum = *lo + square;
    if (sum < *lo)
        *hi += 1;
    *lo = sum;
}

int32_t clamp_share(int64_t scaled) {
    if (scaled <= 0)
        return 0;
    if (scaled >= share_one)
        return share_one;
    return static_cast<int32_t>(scaled);
}

int32_t share_of(int32_t fixed, int32_t span) {
    if (span <= 0 || fixed <= 0)
        return 0;
    return clamp_share(static_cast<int64_t>(fixed) / static_cast<int64_t>(span));
}

int32_t ratio_of(int64_t part, int64_t whole) {
    if (part <= 0 || whole <= 0)
        return 0;
    return clamp_share((part * static_cast<int64_t>(share_one)) / whole);
}

int32_t flag_of(bool on) {
    return on ? share_one : 0;
}

int32_t build_of(float remaining) {
    if (!(remaining > 0.0F))
        return share_one;
    if (!(remaining < 1.0F))
        return 0;
    const double scaled = (1.0 - static_cast<double>(remaining)) * static_cast<double>(share_one);
    if (!(scaled > 0.0))
        return 0;
    if (!(scaled < static_cast<double>(share_one)))
        return share_one;
    return static_cast<int32_t>(scaled);
}

int32_t cost_of(const oa::UnitDef& def) {
    const double metal = std::isfinite(def.build_cost_metal) ? def.build_cost_metal : 0.0;
    const double energy = std::isfinite(def.build_cost_energy) ? def.build_cost_energy : 0.0;
    const double thousands = (metal + energy / 60.0) / 1000.0;
    if (!(thousands > 0.0))
        return 0;
    const double scaled = thousands * static_cast<double>(share_one);
    if (!(scaled < static_cast<double>(stored_max)))
        return stored_max;
    return static_cast<int32_t>(scaled);
}

int32_t type_of(uint16_t type_index) {
    const int64_t scaled = static_cast<int64_t>(type_index) * static_cast<int64_t>(share_one);
    if (scaled > stored_max)
        return stored_max;
    return static_cast<int32_t>(scaled);
}

bool show_health(const Seat& seat, const oa::Unit& unit, const oa::UnitDef* def) {
    if (seat.full_awareness || unit.owner_index == seat.player)
        return true;
    if (def == nullptr)
        return true;
    return (def->flags & OA_UNIT_DEF_FLAG_HIDE_DAMAGE) == 0;
}

bool unit_idle(const match_runtime::Match& match, uint16_t slot) {
    if (match.orders(slot).primary == nullptr)
        return true;
    return (match.primary_order_command_flags(slot) & order_idle) != 0;
}

void read_motion(const match_runtime::Match& match, uint16_t slot, int32_t* vx, int32_t* vz) {
    *vx = 0;
    *vz = 0;
    const sim::ground_orders::GroundRuntime* ground = match.ground_runtime(slot);
    if (ground == nullptr)
        return;
    *vx = ground->movement.velocity[0];
    *vz = ground->movement.velocity[2];
}

int32_t field_value(
    Field field,
    const Seat& seat,
    const match_runtime::Match& match,
    const oa::Unit& unit,
    const oa::UnitDef* def,
    int32_t span_x,
    int32_t span_z,
    bool contact
) {
    const bool place = field == Field::x || field == Field::z;
    const bool flies = field == Field::air;
    if (contact && !place && !flies)
        return 0;
    switch (field) {
    case Field::x:
        return share_of(unit.position.x, span_x);
    case Field::z:
        return share_of(unit.position.z, span_z);
    case Field::health:
        if (!show_health(seat, unit, def) || def == nullptr)
            return 0;
        return ratio_of(unit.health, static_cast<int64_t>(def->max_damage));
    case Field::build: {
        float remaining = unit.build_remaining;
        if (replay_reports_complete(seat, unit))
            remaining = 0.0F;
        return build_of(remaining);
    }
    case Field::vx:
    case Field::vz: {
        int32_t vx = 0;
        int32_t vz = 0;
        read_motion(match, unit.id, &vx, &vz);
        return field == Field::vx ? vx : vz;
    }
    case Field::heading_x:
        return -sim::unit_movement::sine_scaled(unit.heading, share_one);
    case Field::heading_z:
        return -sim::unit_movement::cosine_scaled(unit.heading, share_one);
    case Field::type:
        return type_of(unit.type_index);
    case Field::cost:
        return def == nullptr ? 0 : cost_of(*def);
    case Field::builder:
        return flag_of(def != nullptr && (def->flags & OA_UNIT_DEF_FLAG_BUILDER) != 0);
    case Field::idle:
        // Order state is the owner's, as handles allow: another player's unit reads 0.
        if (!seat.full_awareness && unit.owner_index != seat.player)
            return 0;
        return flag_of(unit_idle(match, unit.id));
    case Field::moving: {
        int32_t vx = 0;
        int32_t vz = 0;
        read_motion(match, unit.id, &vx, &vz);
        return flag_of(vx != 0 || vz != 0);
    }
    case Field::armed: {
        const bool carried = (unit.flags & OA_UNIT_FLAG_HAS_WEAPONS) != 0;
        const bool typed = def != nullptr && (def->flags & OA_UNIT_DEF_FLAG_HAS_WEAPONS) != 0;
        return flag_of(carried || typed);
    }
    case Field::air:
        return flag_of(def != nullptr && (def->flags & OA_UNIT_DEF_FLAG_CAN_FLY) != 0);
    }
    return 0;
}

bool contact_now(
    const match_runtime::Match& match,
    uint8_t player,
    uint16_t slot,
    const uint8_t* picture,
    std::size_t picture_n
) {
    if (picture == nullptr || slot >= picture_n)
        return false;
    const uint8_t bits = picture[slot];
    if ((bits & (sim::detection::picture_radar | sim::detection::picture_sonar)) == 0)
        return false;
    return !match.seat_sees_unit(player, slot);
}

bool belongs(
    Who who,
    const Seat& seat,
    match_runtime::Match& match,
    const oa::Unit& unit,
    uint16_t slot,
    const uint8_t* picture,
    std::size_t picture_n
) {
    if (unit.owner_index >= OA_PLAYER_COUNT)
        return false;
    const uint8_t owner = unit.owner_index;
    if (who == Who::own)
        return owner == seat.player;
    const bool allied = owner != seat.player && match.allied(seat.player, owner);
    if (who == Who::allies) {
        if (!allied || seat_may_see == nullptr)
            return false;
        return seat_may_see(seat, unit_ref(match, slot));
    }
    if (who == Who::enemies) {
        if (owner == seat.player || allied || seat_may_see == nullptr)
            return false;
        return seat_may_see(seat, unit_ref(match, slot));
    }
    if (owner == seat.player || allied)
        return false;
    return contact_now(match, seat.player, slot, picture, picture_n);
}

struct Census {
    uint32_t matched{};
};

Census census_of(const Seat& seat, Who who, const uint8_t* picture, std::size_t picture_n) {
    Census census;
    match_runtime::Match& match = *seat.match;
    const oa::World& world = match.state();
    if (world.units == nullptr)
        return census;
    const uint32_t slots = world.unit_slot_count;
    for (uint32_t slot = 0; slot < slots; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index == 0 || !oa::unit_is_live_target(unit.flags))
            continue;
        if (slot > 65535u)
            continue;
        if (belongs(who, seat, match, unit, static_cast<uint16_t>(slot), picture, picture_n))
            census.matched += 1;
    }
    return census;
}

void fill_picks(
    const Seat& seat,
    Who who,
    bool have_near,
    oa::FixedVec3 near,
    const uint8_t* picture,
    std::size_t picture_n,
    Pick* picks,
    uint32_t room,
    uint32_t* written
) {
    match_runtime::Match& match = *seat.match;
    const oa::World& world = match.state();
    uint32_t count = 0;
    if (world.units == nullptr || picks == nullptr) {
        *written = 0;
        return;
    }
    for (uint32_t slot = 0; slot < world.unit_slot_count && count < room; ++slot) {
        const oa::Unit& unit = world.units[slot];
        if (unit.type_index == 0 || !oa::unit_is_live_target(unit.flags) || slot > 65535u)
            continue;
        const auto narrow = static_cast<uint16_t>(slot);
        if (!belongs(who, seat, match, unit, narrow, picture, picture_n))
            continue;
        Pick& pick = picks[count];
        pick.slot = narrow;
        pick.id = unit.id;
        pick.dist_lo = 0;
        pick.dist_hi = 0;
        if (have_near) {
            add_square(&pick.dist_hi, &pick.dist_lo, unit.position.x, near.x);
            add_square(&pick.dist_hi, &pick.dist_lo, unit.position.z, near.z);
        }
        ++count;
    }
    *written = count;
}

void write_rows(
    const Seat& seat,
    const Field* fields,
    uint8_t asked,
    const Pick* picks,
    uint32_t kept,
    uint32_t limit,
    bool contacts,
    int32_t* elements
) {
    const match_runtime::Match& match = *seat.match;
    const oa::World& world = match.state();
    const int32_t span_x = world.game.map_width_world;
    const int32_t span_z = world.game.map_height_world;
    for (uint32_t row = 0; row < kept; ++row) {
        const oa::Unit& unit = world.units[picks[row].slot];
        const oa::UnitDef* def = oa::world_unit_def_of(&world, &unit);
        for (uint8_t field_index = 0; field_index < asked; ++field_index) {
            const std::size_t at =
                static_cast<std::size_t>(field_index) * limit + static_cast<std::size_t>(row);
            elements[at] =
                field_value(fields[field_index], seat, match, unit, def, span_x, span_z, contacts);
        }
    }
}

extern "C" {

static int brain_unit_set(lua_State* state) {
    Seat* seat = seat_of(state);
    if (seat == nullptr || seat->match == nullptr) {
        lua_pushnil(state);
        return 1;
    }
    if (lua_type(state, 1) != LUA_TTABLE) {
        luaL_error(state, "brain.unit_set: expects one table");
        return 0;
    }

    lua_getfield(state, 1, "who");
    if (lua_type(state, -1) != LUA_TSTRING) {
        luaL_error(state, "brain.unit_set: unknown who '%s'", "");
        return 0;
    }
    const char* who_text = lua_tostring(state, -1);
    int who_found = -1;
    for (int kind = 0; kind < 4; ++kind) {
        if (same_name(who_text, who_names[kind]))
            who_found = kind;
    }
    if (who_found < 0) {
        luaL_error(state, "brain.unit_set: unknown who '%s'", who_text != nullptr ? who_text : "");
        return 0;
    }
    const Who who = static_cast<Who>(who_found);
    lua_pop(state, 1);

    lua_getfield(state, 1, "fields");
    if (lua_type(state, -1) != LUA_TTABLE) {
        luaL_error(state, "brain.unit_set: expects 1 to 16 field names");
        return 0;
    }
    const lua_Unsigned raw_count = lua_rawlen(state, -1);
    if (raw_count < 1 || raw_count > field_max) {
        luaL_error(state, "brain.unit_set: expects 1 to 16 field names");
        return 0;
    }
    const auto asked = static_cast<uint8_t>(raw_count);
    Field fields[field_max];
    bool seen[known_fields] = {};
    for (uint8_t index = 0; index < asked; ++index) {
        lua_rawgeti(state, -1, static_cast<lua_Integer>(index) + 1);
        if (lua_type(state, -1) != LUA_TSTRING) {
            luaL_error(state, "brain.unit_set: expects 1 to 16 field names");
            return 0;
        }
        const char* name = lua_tostring(state, -1);
        int found = -1;
        for (int kind = 0; kind < known_fields; ++kind) {
            if (same_name(name, field_names[kind]))
                found = kind;
        }
        if (found < 0) {
            luaL_error(state, "brain.unit_set: unknown field '%s'", name != nullptr ? name : "");
            return 0;
        }
        if (seen[found]) {
            luaL_error(state, "brain.unit_set: field '%s' is repeated", field_names[found]);
            return 0;
        }
        seen[found] = true;
        fields[index] = static_cast<Field>(found);
        lua_pop(state, 1);
    }
    lua_pop(state, 1);

    lua_getfield(state, 1, "limit");
    if (lua_isinteger(state, -1) == 0) {
        luaL_error(state, "brain.unit_set: limit must be from 1 to 1024");
        return 0;
    }
    const lua_Integer given = lua_tointeger(state, -1);
    lua_pop(state, 1);
    if (given < 1 || given > static_cast<lua_Integer>(limit_max)) {
        luaL_error(state, "brain.unit_set: limit must be from 1 to 1024");
        return 0;
    }
    const auto limit = static_cast<uint32_t>(given);

    bool have_near = false;
    oa::FixedVec3 near{};
    lua_getfield(state, 1, "near");
    if (lua_isnil(state, -1) == 0) {
        if (!read_position(state, -1, "brain.unit_set", &near))
            return 0;
        have_near = true;
    }
    lua_pop(state, 1);

    const uint8_t* picture = nullptr;
    std::size_t picture_n = 0;
    {
        const auto bits = seat->match->player_contact_bits(seat->player);
        picture = bits.data();
        picture_n = bits.size();
    }

    const oa::World& world = seat->match->state();
    const uint32_t slots = world.units == nullptr ? 0u : world.unit_slot_count;

    Census census;
    bool failed = false;
    try {
        census = census_of(*seat, who, picture, picture_n);
    } catch (...) {
        failed = true;
    }
    if (failed) {
        luaL_error(state, "brain.unit_set: the match could not be read");
        return 0;
    }

    const uint32_t kept = census.matched < limit ? census.matched : limit;
    const uint64_t charge = uint64_t{1} + static_cast<uint64_t>(slots) +
                            static_cast<uint64_t>(asked) * static_cast<uint64_t>(kept);
    script_host::charge_work(state, charge);

    Pick* picks = nullptr;
    if (census.matched > 0) {
        picks = static_cast<Pick*>(
            lua_newuserdatauv(state, sizeof(Pick) * static_cast<std::size_t>(census.matched), 0)
        );
    }
    uint32_t written = 0;
    try {
        if (picks != nullptr) {
            fill_picks(
                *seat, who, have_near, near, picture, picture_n, picks, census.matched, &written
            );
        }
    } catch (...) {
        failed = true;
    }
    if (failed) {
        luaL_error(state, "brain.unit_set: the match could not be read");
        return 0;
    }
    if (written > 1)
        std::sort(picks, picks + written, nearer);
    const uint32_t rows = written < limit ? written : limit;

    const uint32_t dims[4] = {asked, limit, 1, 0};
    int32_t* elements = push_zero_tensor(state, 3, dims);
    if (elements == nullptr)
        return 0;
    try {
        write_rows(*seat, fields, asked, picks, rows, limit, who == Who::contacts, elements);
    } catch (...) {
        failed = true;
    }
    if (failed) {
        luaL_error(state, "brain.unit_set: the match could not be read");
        return 0;
    }

    // A contact has no unit handle (7.5): its row's entry is false.
    lua_createtable(state, static_cast<int>(rows), 0);
    for (uint32_t row = 0; row < rows; ++row) {
        if (who == Who::contacts)
            lua_pushboolean(state, 0);
        else
            push_unit(state, *seat, unit_ref(*seat->match, picks[row].slot));
        lua_rawseti(state, -2, static_cast<lua_Integer>(row) + 1);
    }
    if (picks != nullptr)
        lua_remove(state, -3);
    return 2;
}

} // extern "C"

} // namespace

void install_unit_sets(lua_State* state, Seat& seat) {
    (void)seat;
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, brain_unit_set);
    lua_setfield(state, -2, "unit_set");
    lua_setglobal(state, "brain");
}

} // namespace oa::sim::brains
