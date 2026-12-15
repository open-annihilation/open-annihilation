// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// The terrain calls of game.map. Sight is the match's own stamp rule, run on
// a stamp that is placed and walked but never counted, so no coverage, mapped
// bit or unit changes. Reach is the fire test a unit's own `reaches` runs,
// from a point the brain names. Every call reads the match and nothing else.
#include "terrain.hpp"

#include "handles_internal.hpp"
#include "internal.hpp"

#include "oa/core/unit.h"
#include "oa/core/unit_def.h"
#include "oa/core/weapon_def.h"
#include "oa/core/world.h"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"
#include "oa/sim/ballistics.hpp"
#include "oa/sim/brains/handles.hpp"
#include "oa/sim/match_runtime.hpp"
#include "oa/sim/visibility_state.hpp"
#include "oa/sim/weapon_execution/weapon_keys.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace oa::sim::brains {
namespace {

namespace visibility = sim::visibility_state;

constexpr const char* terrain_map_meta = "oa.brain.map";
constexpr const char* type_record_meta = "oa.brain.unit_def";
// Each call costs this much over the cells it walks or the tests it runs.
constexpr uint64_t terrain_call_charge = 16;
// One fire test of `reach`.
constexpr uint64_t fire_test_charge = 16;
constexpr lua_Integer slot_first = 1;
constexpr lua_Integer slot_last = 3;
constexpr lua_Integer whole_lowest = -32768;
constexpr lua_Integer whole_highest = 32767;

// Same layout as the unit-record userdata the definition library pushes.
struct TypeRecord {
    uint8_t kind{};
    uint16_t index{};
};

// A position a call reads, or a unit whose position the seat may not read.
// The point is a packed record; read_position writes its components through
// int32_t pointers, so it is kept on a 32-bit boundary.
struct Spot {
    alignas(int32_t) oa::FixedVec3 point{};
    bool hidden{};
};

// The cells one stamp walks, as a box.
struct CellBox {
    int32_t min_x{INT32_MAX};
    int32_t min_z{INT32_MAX};
    int32_t max_x{INT32_MIN};
    int32_t max_z{INT32_MIN};
};

// One byte for each cell of a stamp's box, set when the stamp walks it.
struct CellMarks {
    int32_t min_x{};
    int32_t min_z{};
    int32_t columns{};
    uint8_t* marks{};
};

// The one cell `sees` looks for.
struct CellSought {
    int32_t x{};
    int32_t z{};
    bool found{};
};

void widen_box(void* context, int32_t x, int32_t z) {
    auto* box = static_cast<CellBox*>(context);
    if (x < box->min_x)
        box->min_x = x;
    if (z < box->min_z)
        box->min_z = z;
    if (x > box->max_x)
        box->max_x = x;
    if (z > box->max_z)
        box->max_z = z;
}

void mark_cell(void* context, int32_t x, int32_t z) {
    auto* held = static_cast<CellMarks*>(context);
    const auto at =
        static_cast<std::size_t>(z - held->min_z) * static_cast<std::size_t>(held->columns) +
        static_cast<std::size_t>(x - held->min_x);
    held->marks[at] = 1;
}

void find_cell(void* context, int32_t x, int32_t z) {
    auto* sought = static_cast<CellSought*>(context);
    if (x == sought->x && z == sought->z)
        sought->found = true;
}

bool terrain_self(lua_State* lua, const char* method) {
    if (luaL_testudata(lua, 1, terrain_map_meta) == nullptr) {
        luaL_error(lua, "map:%s expects the map", method);
        return false;
    }
    return true;
}

Seat* match_seat(lua_State* lua) noexcept {
    Seat* seat = seat_of(lua);
    if (seat == nullptr || seat->match == nullptr)
        return nullptr;
    return seat;
}

std::array<uint32_t, 3> bits_of(const oa::FixedVec3& point) noexcept {
    return {
        static_cast<uint32_t>(point.x),
        static_cast<uint32_t>(point.y),
        static_cast<uint32_t>(point.z)
    };
}

// A unit type: a record from `units`, or a type index.
bool read_type(
    lua_State* lua,
    int index,
    const char* method,
    const Seat& seat,
    const oa::UnitDef** out,
    uint16_t* type_index = nullptr
) {
    const oa::World& world = seat.match->state();
    lua_Integer type = 0;
    const auto* record = static_cast<TypeRecord*>(luaL_testudata(lua, index, type_record_meta));
    if (record != nullptr)
        type = static_cast<lua_Integer>(record->index);
    else if (lua_isinteger(lua, index) != 0)
        type = lua_tointeger(lua, index);
    else {
        luaL_error(lua, "map:%s expects a unit type: a record or an index", method);
        return false;
    }
    if (world.unit_defs == nullptr || type < 1 ||
        type >= static_cast<lua_Integer>(world.unit_def_count)) {
        luaL_error(lua, "map:%s: unknown unit type %d", method, static_cast<int>(type));
        return false;
    }
    *out = &world.unit_defs[static_cast<std::size_t>(type)];
    if (type_index != nullptr)
        *type_index = static_cast<uint16_t>(type);
    return true;
}

// A position table, whose missing y stands on the ground there, or a unit
// handle, read only when the seat may see the unit.
bool read_spot(lua_State* lua, int index, const char* method, Seat& seat, Spot* out) {
    UnitRef ref{};
    if (to_unit(lua, index, &ref)) {
        const oa::Unit* unit = unit_access(seat, ref, Access::seen) == Read::allow
                                   ? oa::world_unit_at(&seat.match->state(), ref.slot)
                                   : nullptr;
        if (unit == nullptr)
            out->hidden = true;
        else
            out->point = unit->position;
        return true;
    }
    if (lua_type(lua, index) != LUA_TTABLE) {
        luaL_error(lua, "map:%s expects a position or a unit", method);
        return false;
    }
    char function[48];
    std::snprintf(function, sizeof function, "map:%s", method);
    if (!read_position(lua, index, function, &out->point))
        return false;
    lua_getfield(lua, index, "y");
    const bool stands = lua_type(lua, -1) == LUA_TNIL;
    lua_pop(lua, 1);
    if (stands) {
        const int32_t ground = seat.match->map_height(
            static_cast<uint32_t>(out->point.x), static_cast<uint32_t>(out->point.z)
        );
        out->point.y = static_cast<oa_fixed>(static_cast<uint32_t>(ground) << 16U);
    }
    return true;
}

// A weapon slot from 1 to 3 at `index`, 1 when it is left out.
bool read_slot(lua_State* lua, int index, const char* method, uint8_t* slot) {
    *slot = 0;
    if (lua_gettop(lua) < index || lua_type(lua, index) == LUA_TNIL)
        return true;
    const lua_Integer which = lua_isinteger(lua, index) != 0 ? lua_tointeger(lua, index) : 0;
    if (which < slot_first || which > slot_last) {
        luaL_error(lua, "map:%s expects a weapon from 1 to 3", method);
        return false;
    }
    *slot = static_cast<uint8_t>(which - slot_first);
    return true;
}

// A height in whole world units: an integer, or a fixed value's whole part.
bool read_height(lua_State* lua, int index, const char* method, int32_t* out) {
    int64_t count = 0;
    lua_Integer whole = 0;
    if (lua_isinteger(lua, index) != 0)
        whole = lua_tointeger(lua, index);
    else if (script_host::to_fixed(lua, index, &count))
        whole = static_cast<lua_Integer>(count >> 16);
    else {
        luaL_error(lua, "map:%s: a height must be a whole number or a fixed value", method);
        return false;
    }
    if (whole < whole_lowest || whole > whole_highest) {
        luaL_error(lua, "map:%s: a height is outside -32768 to 32767", method);
        return false;
    }
    *out = static_cast<int32_t>(whole);
    return true;
}

// The weapon a new unit of the type carries in one of its three slots, or
// null when the type names none there.
const oa::WeaponDef* type_weapon(const Seat& seat, uint16_t type, uint8_t slot) {
    return seat.match->type_weapon_record(type, slot);
}

int16_t model_top(const oa::UnitDef& def) noexcept {
    return static_cast<int16_t>(static_cast<uint32_t>(def.model_height) >> 16U);
}

// The stamp a unit of the type standing at the spot carries, placed under
// the seat's rules. False when the rules need altitude tables the match lacks.
bool place_viewer(
    const Seat& seat,
    const oa::UnitDef& def,
    const oa::FixedVec3& point,
    const visibility::SightTables& rules,
    visibility::SightStamp* out
) noexcept {
    if ((rules.visibility_flags & visibility::altitude_sight_algorithm) != 0 &&
        rules.altitude == nullptr)
        return false;
    *out = visibility::place_sight_stamp(
        visibility::type_sight_stamp(def, point, seat.player, rules.minimum_height_cell), rules
    );
    return true;
}

const char* rule_word(uint16_t rules) noexcept {
    if ((rules & visibility::update_sight_grid) == 0)
        return "permanent";
    if ((rules & visibility::altitude_sight_algorithm) != 0)
        return "true";
    return "circular";
}

extern "C" {

static int method_sight_heights(lua_State* lua) {
    if (!terrain_self(lua, "sight_heights"))
        return 0;
    if (lua_isinteger(lua, 2) == 0 || lua_isinteger(lua, 3) == 0)
        return luaL_error(lua, "map:sight_heights: a cell must be an integer");
    const lua_Integer x = lua_tointeger(lua, 2);
    const lua_Integer z = lua_tointeger(lua, 3);
    Seat* seat = match_seat(lua);
    if (seat == nullptr)
        return 0;
    script_host::charge_work(lua, script_host::element_charge);
    const visibility::SightTables rules = seat->match->seat_sight_tables(seat->player);
    const visibility::AltitudeSightData* altitude = rules.altitude;
    if (altitude == nullptr || x < 0 || z < 0 || x >= static_cast<lua_Integer>(altitude->width) ||
        z >= static_cast<lua_Integer>(altitude->height)) {
        lua_pushnil(lua);
        return 1;
    }
    const auto at = static_cast<std::size_t>(z) * static_cast<std::size_t>(altitude->width) +
                    static_cast<std::size_t>(x);
    if (at >= altitude->cells.size()) {
        lua_pushnil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(altitude->cells[at].low_height));
    lua_pushinteger(lua, static_cast<lua_Integer>(altitude->cells[at].high_height));
    return 2;
}

static int method_sight(lua_State* lua) {
    if (!terrain_self(lua, "sight"))
        return 0;
    Seat* seat = match_seat(lua);
    if (seat == nullptr)
        return 0;
    Spot from{};
    const oa::UnitDef* def = nullptr;
    if (!read_spot(lua, 2, "sight", *seat, &from) || !read_type(lua, 3, "sight", *seat, &def))
        return 0;
    const visibility::SightTables rules = seat->match->seat_sight_tables(seat->player);
    visibility::SightStamp stamp{};
    if (from.hidden || !place_viewer(*seat, *def, from.point, rules, &stamp)) {
        script_host::charge_work(lua, terrain_call_charge);
        lua_pushnil(lua);
        return 1;
    }
    CellBox box;
    const uint32_t visits = visibility::visit_covered_cells(stamp, rules, &box, widen_box);
    script_host::charge_work(lua, terrain_call_charge + visits);
    if (visits == 0) {
        lua_createtable(lua, 0, 0);
        return 1;
    }
    const auto columns = static_cast<std::size_t>(box.max_x - box.min_x + 1);
    const auto rows = static_cast<std::size_t>(box.max_z - box.min_z + 1);
    auto* marks = static_cast<uint8_t*>(lua_newuserdatauv(lua, columns * rows, 0));
    std::memset(marks, 0, columns * rows);
    CellMarks held{box.min_x, box.min_z, static_cast<int32_t>(columns), marks};
    (void)visibility::visit_covered_cells(stamp, rules, &held, mark_cell);
    std::size_t cells = 0;
    for (std::size_t at = 0; at < columns * rows; ++at)
        cells += marks[at];
    script_host::charge_work(lua, static_cast<uint64_t>(visits) + cells);
    lua_createtable(lua, static_cast<int>(cells), 0);
    lua_Integer row = 1;
    for (std::size_t z = 0; z < rows; ++z) {
        for (std::size_t x = 0; x < columns; ++x) {
            if (marks[z * columns + x] == 0)
                continue;
            const lua_Integer cell =
                (static_cast<lua_Integer>(box.min_z) + static_cast<lua_Integer>(z)) *
                    static_cast<lua_Integer>(rules.width) +
                static_cast<lua_Integer>(box.min_x) + static_cast<lua_Integer>(x);
            lua_pushinteger(lua, cell);
            lua_rawseti(lua, -2, row);
            ++row;
        }
    }
    lua_remove(lua, -2);
    return 1;
}

static int method_sees(lua_State* lua) {
    if (!terrain_self(lua, "sees"))
        return 0;
    Seat* seat = match_seat(lua);
    if (seat == nullptr)
        return 0;
    Spot from{};
    Spot to{};
    const oa::UnitDef* def = nullptr;
    if (!read_spot(lua, 2, "sees", *seat, &from) || !read_spot(lua, 3, "sees", *seat, &to) ||
        !read_type(lua, 4, "sees", *seat, &def))
        return 0;
    const visibility::SightTables rules = seat->match->seat_sight_tables(seat->player);
    visibility::SightStamp stamp{};
    if (from.hidden || to.hidden || !place_viewer(*seat, *def, from.point, rules, &stamp)) {
        script_host::charge_work(lua, terrain_call_charge);
        lua_pushnil(lua);
        return 1;
    }
    const auto cell = visibility::point_sight_cell(bits_of(to.point), rules.width, rules.height);
    if (!cell) {
        script_host::charge_work(lua, terrain_call_charge);
        lua_pushboolean(lua, 0);
        return 1;
    }
    CellSought sought{(*cell)[0], (*cell)[1], false};
    const uint32_t visits = visibility::visit_covered_cells(stamp, rules, &sought, find_cell);
    script_host::charge_work(lua, terrain_call_charge + visits);
    lua_pushboolean(lua, sought.found ? 1 : 0);
    return 1;
}

static int method_reaches(lua_State* lua) {
    if (!terrain_self(lua, "reaches"))
        return 0;
    Seat* seat = match_seat(lua);
    if (seat == nullptr)
        return 0;
    const oa::UnitDef* def = nullptr;
    uint16_t type = 0;
    Spot from{};
    Spot to{};
    uint8_t slot = 0;
    if (!read_type(lua, 2, "reaches", *seat, &def, &type) ||
        !read_spot(lua, 3, "reaches", *seat, &from) || !read_spot(lua, 4, "reaches", *seat, &to) ||
        !read_slot(lua, 5, "reaches", &slot))
        return 0;
    script_host::charge_work(lua, terrain_call_charge);
    const oa::WeaponDef* weapon = type_weapon(*seat, type, slot);
    if (from.hidden || to.hidden || weapon == nullptr) {
        lua_pushnil(lua);
        return 1;
    }
    const oa::World& world = seat->match->state();
    const auto reach = sim::weapon_execution::reach_parameters(
        *weapon, world.game.gravity, seat->match->rules_view()
    );
    const sim::ballistics::ReachUnitGeometry shooter{
        bits_of(from.point), model_top(*def), 0U, def->flags
    };
    const bool hits =
        sim::ballistics::fire_can_reach(reach, shooter, bits_of(to.point), world.game.sea_level);
    lua_pushboolean(lua, hits ? 1 : 0);
    return 1;
}

static int method_reach(lua_State* lua) {
    if (!terrain_self(lua, "reach"))
        return 0;
    Seat* seat = match_seat(lua);
    if (seat == nullptr)
        return 0;
    const oa::UnitDef* def = nullptr;
    uint16_t type = 0;
    int32_t from_height = 0;
    int32_t to_height = 0;
    uint8_t slot = 0;
    if (!read_type(lua, 2, "reach", *seat, &def, &type) ||
        !read_height(lua, 3, "reach", &from_height) || !read_height(lua, 4, "reach", &to_height) ||
        !read_slot(lua, 5, "reach", &slot))
        return 0;
    const oa::World& world = seat->match->state();
    const oa::WeaponDef* weapon = type_weapon(*seat, type, slot);
    if (weapon == nullptr) {
        script_host::charge_work(lua, terrain_call_charge);
        lua_pushnil(lua);
        return 1;
    }
    const auto reach = sim::weapon_execution::reach_parameters(
        *weapon, world.game.gravity, seat->match->rules_view()
    );
    uint32_t tests = 0;
    const int32_t farthest = sim::ballistics::farthest_fire_reach(
        reach, model_top(*def), from_height, to_height, world.game.sea_level, &tests
    );
    script_host::charge_work(
        lua, terrain_call_charge + static_cast<uint64_t>(tests) * fire_test_charge
    );
    if (farthest < 0)
        lua_pushnil(lua);
    else
        lua_pushinteger(lua, static_cast<lua_Integer>(farthest));
    return 1;
}

} // extern "C"

bool same_key(const char* key, std::size_t length, const char* literal) noexcept {
    const std::size_t literal_length = std::strlen(literal);
    return key != nullptr && length == literal_length && std::memcmp(key, literal, length) == 0;
}

} // namespace

lua_CFunction terrain_method(const char* key, std::size_t length) noexcept {
    if (same_key(key, length, "sight_heights"))
        return method_sight_heights;
    if (same_key(key, length, "sight"))
        return method_sight;
    if (same_key(key, length, "sees"))
        return method_sees;
    if (same_key(key, length, "reaches"))
        return method_reaches;
    if (same_key(key, length, "reach"))
        return method_reach;
    return nullptr;
}

bool push_terrain_field(lua_State* lua, const Seat& seat, const char* key, std::size_t length) {
    if (!same_key(key, length, "sight_rule"))
        return false;
    if (seat.match == nullptr) {
        lua_pushnil(lua);
        return true;
    }
    lua_pushstring(lua, rule_word(seat.match->seat_sight_tables(seat.player).visibility_flags));
    return true;
}

} // namespace oa::sim::brains
