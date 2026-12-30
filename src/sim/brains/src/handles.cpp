// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Unit handles and the fields a seat may read. A seen field of another
// player's unit reads when the seat can see that unit, or when the seat
// has full awareness. health and health_percent stay hidden when the type
// hides damage, unless the seat owns the unit or has full awareness.

#include "oa/sim/brains/detail/handles_internal.hpp"

#include "oa/sim/brains/detail/internal.hpp"

#include "oa/data/script_host/f32.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "oa/data/script_host/script_host.hpp"

#include "lua.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>

namespace oa::sim::brains {

namespace {

char seat_token;
char unit_getter_token;
char unit_method_token;
char unit_cache_token;
char unit_meta_token;

constexpr int64_t component_min = int64_t{-2147483647} - 1;
constexpr int64_t component_max = 2147483647;
constexpr lua_Integer whole_min = -32768;
constexpr lua_Integer whole_max = 32767;

bool same_text(const char* text, const char* literal) noexcept {
    if (text == nullptr || literal == nullptr)
        return false;
    while (*text != '\0' && *text == *literal) {
        ++text;
        ++literal;
    }
    return *text == *literal;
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

void reject_duplicate(lua_State* lua, const char* name) {
    if (name_used(lua, &unit_getter_token, name) || name_used(lua, &unit_method_token, name))
        luaL_error(lua, "%s was added twice", name);
}

void push_nil(lua_State* lua) {
    lua_pushnil(lua);
}

void push_bool(lua_State* lua, bool value) {
    lua_pushboolean(lua, value ? 1 : 0);
}

bool read_component(lua_State* lua, const char* function, const char* axis, int32_t* component) {
    int64_t count = 0;
    if (script_host::to_fixed(lua, -1, &count)) {
        if (count < component_min || count > component_max) {
            luaL_error(lua, "%s: %s must be a fixed value or a whole number", function, axis);
            return false;
        }
        *component = static_cast<int32_t>(count);
        return true;
    }
    if (lua_isinteger(lua, -1) != 0) {
        const lua_Integer whole = lua_tointeger(lua, -1);
        if (whole < whole_min || whole > whole_max) {
            luaL_error(lua, "%s: %s must be a fixed value or a whole number", function, axis);
            return false;
        }
        const int64_t scaled = static_cast<int64_t>(whole) * int64_t{65536};
        *component = static_cast<int32_t>(scaled);
        return true;
    }
    luaL_error(lua, "%s: %s must be a fixed value or a whole number", function, axis);
    return false;
}

void push_field(lua_State* lua, const UnitValue& value) {
    switch (value.kind) {
    case UnitValue::Kind::none:
        return push_nil(lua);
    case UnitValue::Kind::whole:
        return lua_pushinteger(lua, static_cast<lua_Integer>(value.whole));
    case UnitValue::Kind::truth:
        return push_bool(lua, value.whole != 0);
    case UnitValue::Kind::fixed:
        return script_host::push_fixed(lua, value.whole);
    case UnitValue::Kind::number:
        return script_host::push_f32(lua, value.number);
    case UnitValue::Kind::text:
        lua_pushlstring(lua, value.text.data(), value.text.size());
        return;
    case UnitValue::Kind::place:
        return push_position(lua, value.place);
    }
}

extern "C" {

int unit_getter_thunk(lua_State* lua) {
    const auto access = static_cast<Access>(lua_tointeger(lua, lua_upvalueindex(1)));
    // Positive keys are fields. Other getters keep their function in the
    // same closure, with -1 reserved for the dead-handle alive check.
    const auto key = lua_tointeger(lua, lua_upvalueindex(3));
    UnitRef ref{};
    if (!to_unit(lua, 1, &ref)) {
        push_nil(lua);
        return 1;
    }
    const Seat* seat = seat_of(lua);
    if (seat == nullptr) {
        push_nil(lua);
        return 1;
    }
    script_host::charge_work(lua, script_host::element_charge);
    const Read decision = unit_access(*seat, ref, access);
    if (decision != Read::allow && !(decision == Read::dead && key == -1)) {
        push_nil(lua);
        return 1;
    }
    if (key > 0) {
        UnitValue value;
        seat->hooks.unit_field(
            seat->hooks.context, ref.slot, static_cast<UnitField>(key - 1), &value
        );
        push_field(lua, value);
        return 1;
    }
    const auto* function =
        static_cast<const lua_CFunction*>(lua_touserdata(lua, lua_upvalueindex(2)));
    if (function && *function)
        return (*function)(lua);
    push_nil(lua);
    return 1;
}

int unit_method_thunk(lua_State* lua) {
    const auto access = static_cast<Access>(lua_tointeger(lua, lua_upvalueindex(1)));
    const auto* function =
        static_cast<const lua_CFunction*>(lua_touserdata(lua, lua_upvalueindex(2)));
    const char* function_name = lua_tostring(lua, lua_upvalueindex(3));
    if (function_name == nullptr)
        function_name = "unit";
    UnitRef ref{};
    if (!to_unit(lua, 1, &ref))
        return luaL_error(lua, "%s expects a unit", function_name);
    const Seat* seat = seat_of(lua);
    const Read decision = seat == nullptr ? Read::none : unit_access(*seat, ref, access);
    if (decision != Read::allow || function == nullptr || *function == nullptr) {
        script_host::charge_work(lua, script_host::element_charge);
        push_nil(lua);
        return 1;
    }
    return (*function)(lua);
}

int unit_index(lua_State* lua) {
    if (lua_type(lua, 2) != LUA_TSTRING)
        return 0;
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &unit_getter_token);
    if (lua_type(lua, -1) == LUA_TTABLE) {
        lua_pushvalue(lua, 2);
        lua_rawget(lua, -2);
        if (lua_isfunction(lua, -1) != 0) {
            lua_pushvalue(lua, 1);
            lua_call(lua, 1, 1);
            return 1;
        }
        lua_pop(lua, 1);
    }
    lua_pop(lua, 1);
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &unit_method_token);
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

int unit_newindex(lua_State* lua) {
    return luaL_error(lua, "a unit handle cannot be assigned");
}

int unit_eq(lua_State* lua) {
    UnitRef left{};
    UnitRef right{};
    const bool same = to_unit(lua, 1, &left) && to_unit(lua, 2, &right) &&
                      left.slot == right.slot && left.generation == right.generation;
    push_bool(lua, same);
    return 1;
}

int unit_tostring(lua_State* lua) {
    UnitRef ref{};
    if (!to_unit(lua, 1, &ref))
        return luaL_error(lua, "a unit handle cannot be read");
    lua_pushfstring(
        lua,
        "unit %I.%I",
        static_cast<lua_Integer>(ref.slot),
        static_cast<lua_Integer>(ref.generation)
    );
    return 1;
}

int getter_id(lua_State* lua) {
    UnitRef ref{};
    if (!to_unit(lua, 1, &ref)) {
        push_nil(lua);
        return 1;
    }
    const int64_t id_value =
        static_cast<int64_t>(ref.generation) * int64_t{65536} + static_cast<int64_t>(ref.slot);
    lua_pushinteger(lua, static_cast<lua_Integer>(id_value));
    return 1;
}

int getter_slot(lua_State* lua) {
    UnitRef ref{};
    if (!to_unit(lua, 1, &ref)) {
        push_nil(lua);
        return 1;
    }
    lua_pushinteger(lua, static_cast<lua_Integer>(ref.slot));
    return 1;
}

int getter_alive(lua_State* lua) {
    UnitRef ref{};
    const Seat* seat = seat_of(lua);
    push_bool(lua, seat != nullptr && to_unit(lua, 1, &ref) && unit_current_for_seat(*seat, ref));
    return 1;
}

int method_orders(lua_State* lua) {
    UnitRef ref{};
    if (check_unit(lua, 1, "orders", &ref) != 0)
        return 0;
    bool secondary = false;
    if (lua_gettop(lua) >= 2 && lua_type(lua, 2) != LUA_TNIL) {
        if (lua_type(lua, 2) != LUA_TBOOLEAN)
            return luaL_error(lua, "orders expects true or false");
        secondary = lua_toboolean(lua, 2) != 0;
    }
    Seat* seat = seat_of(lua);
    if (seat && seat->hooks.orders)
        return seat->hooks.orders(lua, ref.slot, secondary);
    push_nil(lua);
    return 1;
}

int method_reaches(lua_State* lua) {
    UnitRef ref{};
    if (check_unit(lua, 1, "reaches", &ref) != 0)
        return 0;
    oa::FixedVec3 point{};
    if (!read_position(lua, 2, "reaches", &point))
        return 0;
    int weapon = 1;
    if (lua_gettop(lua) >= 3 && lua_type(lua, 3) != LUA_TNIL) {
        if (lua_isinteger(lua, 3) == 0)
            return luaL_error(lua, "reaches expects a weapon from 1 to 3");
        const lua_Integer which = lua_tointeger(lua, 3);
        if (which < 1 || which > 3)
            return luaL_error(lua, "reaches expects a weapon from 1 to 3");
        weapon = static_cast<int>(which);
    }
    script_host::charge_work(lua, 16);
    Seat* seat = seat_of(lua);
    if (seat && seat->hooks.reaches)
        return seat->hooks.reaches(lua, ref.slot, point, weapon);
    push_nil(lua);
    return 1;
}
} // extern "C"

void push_closure(
    lua_State* lua,
    lua_CFunction thunk,
    Access access,
    lua_CFunction function,
    int getter_key,
    const char* name
) {
    lua_pushinteger(lua, static_cast<lua_Integer>(static_cast<uint8_t>(access)));
    auto* held = static_cast<lua_CFunction*>(lua_newuserdatauv(lua, sizeof(lua_CFunction), 0));
    *held = function;
    if (name == nullptr)
        lua_pushinteger(lua, getter_key);
    else
        lua_pushstring(lua, name);
    lua_pushcclosure(lua, thunk, 3);
}

} // namespace

UnitRef seat_unit_ref(const Seat& seat, uint16_t slot) noexcept {
    return {slot, seat.hooks.unit_generation(seat.hooks.context, slot)};
}

UnitStanding unit_standing(const Seat& seat, UnitRef ref) noexcept {
    return seat.hooks.unit_standing(seat.hooks.context, ref.slot, ref.generation);
}

bool unit_current_for_seat(const Seat& seat, UnitRef ref) noexcept {
    const UnitStanding standing = unit_standing(seat, ref);
    return standing == UnitStanding::own || standing == UnitStanding::other;
}

bool seat_owns(const Seat& seat, UnitRef ref) noexcept {
    return unit_standing(seat, ref) == UnitStanding::own;
}

namespace {
bool see_none(const Seat&, UnitRef) noexcept {
    return false;
}
} // namespace

bool (*seat_may_see)(const Seat&, UnitRef) = see_none;

Read unit_access(const Seat& seat, UnitRef ref, Access access) noexcept {
    if (access == Access::always)
        return Read::allow;
    switch (unit_standing(seat, ref)) {
    case UnitStanding::own:
        return Read::allow;
    case UnitStanding::other:
        return access == Access::seen && seat_may_see(seat, ref) ? Read::allow : Read::none;
    case UnitStanding::gone:
        return access == Access::seen ? Read::dead : Read::none;
    case UnitStanding::absent:
        break;
    }
    return Read::none;
}

void store_seat(lua_State* lua, Seat& seat) {
    lua_pushlightuserdata(lua, &seat);
    lua_rawsetp(lua, LUA_REGISTRYINDEX, &seat_token);
}

Seat* seat_of(lua_State* lua) noexcept {
    if (lua == nullptr)
        return nullptr;
    if (lua_rawgetp(lua, LUA_REGISTRYINDEX, &seat_token) != LUA_TLIGHTUSERDATA) {
        lua_pop(lua, 1);
        return nullptr;
    }
    auto* seat = static_cast<Seat*>(lua_touserdata(lua, -1));
    lua_pop(lua, 1);
    return seat;
}

bool read_position(lua_State* lua, int index, const char* function, oa::FixedVec3* out) {
    if (out == nullptr) {
        luaL_error(lua, "%s expects a position: a table with x and z", function);
        return false;
    }
    const int absolute = lua_absindex(lua, index);
    if (lua_type(lua, absolute) != LUA_TTABLE) {
        luaL_error(lua, "%s expects a position: a table with x and z", function);
        return false;
    }
    lua_getfield(lua, absolute, "x");
    if (!read_component(lua, function, "x", &out->x))
        return false;
    lua_pop(lua, 1);
    lua_getfield(lua, absolute, "z");
    if (!read_component(lua, function, "z", &out->z))
        return false;
    lua_pop(lua, 1);
    lua_getfield(lua, absolute, "y");
    if (lua_type(lua, -1) == LUA_TNIL)
        out->y = 0;
    else if (!read_component(lua, function, "y", &out->y))
        return false;
    lua_pop(lua, 1);
    return true;
}

void push_position(lua_State* lua, const oa::FixedVec3& point) {
    lua_createtable(lua, 0, 3);
    script_host::push_fixed(lua, point.x);
    lua_setfield(lua, -2, "x");
    script_host::push_fixed(lua, point.y);
    lua_setfield(lua, -2, "y");
    script_host::push_fixed(lua, point.z);
    lua_setfield(lua, -2, "z");
}

int check_unit(lua_State* lua, int index, const char* function, UnitRef* ref) {
    if (ref == nullptr || !to_unit(lua, index, ref))
        return luaL_error(lua, "%s expects a unit", function);
    return 0;
}

void push_text(lua_State* lua, const char* text, std::size_t room) {
    std::size_t length = 0;
    if (text != nullptr) {
        while (length < room && text[length] != '\0')
            ++length;
    }
    lua_pushlstring(lua, text == nullptr ? "" : text, length);
}

void push_unit(lua_State* lua, Seat& seat, UnitRef ref) {
    store_seat(lua, seat);
    ensure_table(lua, &unit_cache_token);
    lua_rawgeti(lua, -1, static_cast<lua_Integer>(ref.slot));
    UnitRef cached{};
    if (to_unit(lua, -1, &cached) && cached.slot == ref.slot &&
        cached.generation == ref.generation) {
        lua_remove(lua, -2);
        return;
    }
    lua_pop(lua, 1);
    auto* memory = static_cast<UnitRef*>(lua_newuserdatauv(lua, sizeof(UnitRef), 0));
    *memory = ref;
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &unit_meta_token);
    if (lua_type(lua, -1) == LUA_TTABLE)
        lua_setmetatable(lua, -2);
    else
        lua_pop(lua, 1);
    lua_pushvalue(lua, -1);
    lua_rawseti(lua, -3, static_cast<lua_Integer>(ref.slot));
    lua_remove(lua, -2);
}

bool to_unit(lua_State* lua, int index, UnitRef* ref) noexcept {
    if (lua == nullptr || ref == nullptr)
        return false;
    const int absolute = lua_absindex(lua, index);
    if (lua_type(lua, absolute) != LUA_TUSERDATA)
        return false;
    if (lua_getmetatable(lua, absolute) == 0)
        return false;
    lua_rawgetp(lua, LUA_REGISTRYINDEX, &unit_meta_token);
    const bool same = lua_rawequal(lua, -1, -2) != 0;
    lua_pop(lua, 2);
    if (!same)
        return false;
    const auto* memory = static_cast<const UnitRef*>(lua_touserdata(lua, absolute));
    if (memory == nullptr)
        return false;
    *ref = *memory;
    return true;
}

void add_unit_getter(lua_State* lua, const char* name, Access access, lua_CFunction function) {
    if (name == nullptr || function == nullptr)
        return;
    ensure_table(lua, &unit_getter_token);
    lua_pop(lua, 1);
    ensure_table(lua, &unit_method_token);
    lua_pop(lua, 1);
    reject_duplicate(lua, name);
    ensure_table(lua, &unit_getter_token);
    push_closure(
        lua, unit_getter_thunk, access, function, same_text(name, "alive") ? -1 : 0, nullptr
    );
    lua_setfield(lua, -2, name);
    lua_pop(lua, 1);
}

void add_unit_method(lua_State* lua, const char* name, Access access, lua_CFunction function) {
    if (name == nullptr || function == nullptr)
        return;
    ensure_table(lua, &unit_getter_token);
    lua_pop(lua, 1);
    ensure_table(lua, &unit_method_token);
    lua_pop(lua, 1);
    reject_duplicate(lua, name);
    ensure_table(lua, &unit_method_token);
    push_closure(lua, unit_method_thunk, access, function, 0, name);
    lua_setfield(lua, -2, name);
    lua_pop(lua, 1);
}

namespace {

/// A field the game reads, and who may read it.
struct FieldRow {
    const char* name{};
    Access access{};
    UnitField field{};
};

constexpr FieldRow field_rows[] = {
    {"owner", Access::seen, UnitField::owner},
    {"type_index", Access::seen, UnitField::type_index},
    {"type_name", Access::seen, UnitField::type_name},
    {"x", Access::seen, UnitField::x},
    {"y", Access::seen, UnitField::y},
    {"z", Access::seen, UnitField::z},
    {"position", Access::seen, UnitField::position},
    {"heading", Access::seen, UnitField::heading},
    {"health", Access::seen, UnitField::health},
    {"health_percent", Access::seen, UnitField::health_percent},
    {"max_health", Access::seen, UnitField::max_health},
    {"build_remaining", Access::seen, UnitField::build_remaining},
    {"finished", Access::seen, UnitField::finished},
    {"building", Access::seen, UnitField::building},
    {"armed", Access::own, UnitField::armed},
    {"selectable", Access::own, UnitField::selectable},
    {"live", Access::own, UnitField::live},
    {"dying", Access::own, UnitField::dying},
    {"active", Access::own, UnitField::active},
    {"cloaked", Access::own, UnitField::cloaked},
    {"mobile", Access::own, UnitField::mobile},
    {"squad", Access::own, UnitField::squad},
    {"move_order", Access::own, UnitField::move_order},
    {"fire_order", Access::own, UnitField::fire_order},
    {"kills", Access::own, UnitField::kills},
};

// Keep the same closure allocation as named getters. It counts towards
// the script's memory budget even though fields use the checked handle.
void add_unit_field(lua_State* lua, const FieldRow& row) {
    reject_duplicate(lua, row.name);
    ensure_table(lua, &unit_getter_token);
    push_closure(
        lua, unit_getter_thunk, row.access, nullptr, static_cast<int>(row.field) + 1, nullptr
    );
    lua_setfield(lua, -2, row.name);
    lua_pop(lua, 1);
}

} // namespace

void install_handles(lua_State* lua, Seat& seat) {
    store_seat(lua, seat);
    ensure_table(lua, &unit_getter_token);
    lua_pop(lua, 1);
    ensure_table(lua, &unit_method_token);
    lua_pop(lua, 1);
    ensure_table(lua, &unit_cache_token);
    lua_pop(lua, 1);

    luaL_newmetatable(lua, "oa.brain.unit");
    lua_pushcfunction(lua, unit_index);
    lua_setfield(lua, -2, "__index");
    lua_pushcfunction(lua, unit_newindex);
    lua_setfield(lua, -2, "__newindex");
    lua_pushcfunction(lua, unit_eq);
    lua_setfield(lua, -2, "__eq");
    lua_pushcfunction(lua, unit_tostring);
    lua_setfield(lua, -2, "__tostring");
    lua_pushboolean(lua, 0);
    lua_setfield(lua, -2, "__metatable");
    lua_rawsetp(lua, LUA_REGISTRYINDEX, &unit_meta_token);

    add_unit_getter(lua, "id", Access::always, getter_id);
    add_unit_getter(lua, "slot", Access::always, getter_slot);
    add_unit_getter(lua, "alive", Access::seen, getter_alive);
    for (const FieldRow& row : field_rows)
        add_unit_field(lua, row);
    if (seat.hooks.monarchs)
        add_unit_field(lua, {"monarch", Access::seen, UnitField::monarch});
    add_unit_method(lua, "head_order", Access::own, seat.hooks.head_order);
    add_unit_method(lua, "has_background_order", Access::own, seat.hooks.background_order);
    add_unit_method(lua, "orders", Access::own, method_orders);
    add_unit_method(lua, "reaches", Access::own, method_reaches);
}

} // namespace oa::sim::brains
