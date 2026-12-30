// SPDX-FileCopyrightText: The Open Annihilation Authors; see COPYRIGHT
// SPDX-License-Identifier: GPL-3.0-only

// Map fields common to every game and argument checks for unavailable methods.
#include "oa/sim/brains/detail/handles_internal.hpp"
#include "oa/sim/brains/detail/internal.hpp"
#include "oa/sim/brains/detail/lua_game.hpp"
#include "oa/sim/brains/detail/map_checks.hpp"
#include "lua_grids.hpp"
#include "lua_unit_sets.hpp"
#include "oa/sim/brains/detail/orders.hpp"
#include "oa/data/script_host/fixed.hpp"
#include "lua.hpp"
#include <algorithm>
#include <string_view>

namespace oa::sim::brains {
constexpr int64_t component_min = int64_t{-2147483647} - 1;
constexpr int64_t component_max = 2147483647;
constexpr lua_Integer whole_min = -32768;
constexpr lua_Integer whole_max = 32767;

bool read_map_cell(lua_State* lua, int index, const char* method, int32_t* out) {
    if (lua_isinteger(lua, index) == 0) {
        luaL_error(lua, "map:%s: a cell must be an integer", method);
        return false;
    }
    const lua_Integer value = lua_tointeger(lua, index);
    if (value < static_cast<lua_Integer>(INT32_MIN) ||
        value > static_cast<lua_Integer>(INT32_MAX)) {
        *out = -1;
        return true;
    }
    *out = static_cast<int32_t>(value);
    return true;
}

bool read_map_coordinate(
    lua_State* lua, int index, const char* method, const char* axis, int32_t* out
) {
    int64_t count = 0;
    if (script_host::to_fixed(lua, index, &count)) {
        if (count < component_min || count > component_max) {
            luaL_error(lua, "map:%s: %s is outside -32768 to 32767.99998", method, axis);
            return false;
        }
        *out = static_cast<int32_t>(count);
        return true;
    }
    if (lua_isinteger(lua, index) != 0) {
        const lua_Integer whole = lua_tointeger(lua, index);
        if (whole < whole_min || whole > whole_max) {
            luaL_error(lua, "map:%s: %s is outside -32768 to 32767.99998", method, axis);
            return false;
        }
        *out = static_cast<int32_t>(static_cast<int64_t>(whole) * int64_t{65536});
        return true;
    }
    luaL_error(lua, "map:%s: %s must be a fixed value or an integer", method, axis);
    return false;
}

namespace {
constexpr const char* map_meta = "oa.brain.map";

bool map_self(lua_State* lua, const char* method) {
    if (luaL_testudata(lua, 1, map_meta) == nullptr) {
        luaL_error(lua, "map:%s expects the map", method);
        return false;
    }
    return true;
}

const char* field_text(lua_State* lua, int index, std::size_t* length) {
    if (lua_type(lua, index) != LUA_TSTRING)
        return nullptr;
    return lua_tolstring(lua, index, length);
}

int32_t published_world(int32_t named, int32_t cells) noexcept {
    if (named != 0)
        return named;
    if (cells < 1)
        return 0;
    const int64_t shifted = static_cast<int64_t>(cells) << 4;
    return static_cast<int32_t>(std::min(shifted, static_cast<int64_t>(INT32_MAX)));
}

int map_name(lua_State* lua, const Seat& seat) {
    if (seat.facts == nullptr) {
        lua_pushstring(lua, "");
        return 1;
    }
    lua_pushlstring(lua, seat.facts->map_name.data(), seat.facts->map_name.size());
    return 1;
}

int map_path(lua_State* lua, const Seat& seat) {
    if (seat.facts == nullptr || seat.facts->map_path.empty()) {
        lua_pushnil(lua);
        return 1;
    }
    lua_pushlstring(lua, seat.facts->map_path.data(), seat.facts->map_path.size());
    return 1;
}

static int map_newindex(lua_State* lua) {
    return luaL_error(lua, "map is read-only");
}

MapSize dimensions(const Seat& seat) {
    return seat.hooks.map_size(seat.hooks.context, seat.hooks.map);
}

// Each name has a distinct Lua function even when this game has no answer.
constexpr const char* methods[] = {
    "wind",
    "height",
    "heights",
    "ground",
    "metal",
    "metal_feature",
    "metal_spots",
    "geo_spots",
    "starts",
    "classes",
    "passable",
    "anchor",
    "reachable",
    "route",
    "sight_heights",
    "sight",
    "sees",
    "reaches",
    "reach"
};

template <std::size_t Index>
int map_call(lua_State* lua) {
    constexpr const char* name = methods[Index];
    if (!map_self(lua, name))
        return 0;
    auto* seat = seat_of(lua);
    if (!seat)
        return 0;
    constexpr std::string_view key{name};
    if constexpr (key == "height") {
        if (lua_gettop(lua) == 1) {
            const auto size = dimensions(*seat);
            if (!size.known)
                return 0;
            lua_pushinteger(lua, size.cells_z);
            return 1;
        }
    }
    if (const auto method = seat->hooks.map_method(key))
        return method(lua);
    // These methods validate their coordinates even without a live match.
    int32_t value{};
    if constexpr (
        key == "heights" || key == "metal" || key == "metal_feature" || key == "sight_heights"
    ) {
        read_map_cell(lua, 2, name, &value);
        read_map_cell(lua, 3, name, &value);
    } else if constexpr (key == "ground") {
        read_map_coordinate(lua, 2, name, "x", &value);
        read_map_coordinate(lua, 3, name, "z", &value);
    }
    return 0;
}

template <std::size_t... I>
constexpr auto method_table(std::index_sequence<I...>) {
    return std::array<SeatMethod, sizeof...(I)>{map_call<I>...};
}

static int map_index(lua_State* lua) {
    if (!map_self(lua, "index"))
        return 0;
    std::size_t length = 0;
    const char* key = field_text(lua, 2, &length);
    if (key == nullptr) {
        lua_pushnil(lua);
        return 1;
    }

    static constexpr auto calls = method_table(std::make_index_sequence<std::size(methods)>{});
    const std::string_view field{key, length};
    for (std::size_t i = 0; i < std::size(methods); ++i) {
        if (field == methods[i]) {
            lua_pushcfunction(lua, calls[i]);
            return 1;
        }
    }
    Seat* seat = seat_of(lua);
    const auto size = seat ? dimensions(*seat) : MapSize{};
    if (!size.known) {
        lua_pushnil(lua);
        return 1;
    }
    if (field == "name")
        return map_name(lua, *seat);
    if (field == "path")
        return map_path(lua, *seat);
    if (field == "width")
        lua_pushinteger(lua, size.cells_x);
    else if (field == "world_width")
        lua_pushinteger(lua, published_world(size.world_x, size.cells_x));
    else if (field == "world_height")
        lua_pushinteger(lua, published_world(size.world_z, size.cells_z));
    else
        return seat->hooks.map_field(lua, field);
    return 1;
}

void ensure_meta(lua_State* lua) {
    if (luaL_newmetatable(lua, map_meta) == 0) {
        lua_pop(lua, 1);
        return;
    }
    lua_pushcfunction(lua, map_index);
    lua_setfield(lua, -2, "__index");
    lua_pushcfunction(lua, map_newindex);
    lua_setfield(lua, -2, "__newindex");
    lua_pushboolean(lua, 0);
    lua_setfield(lua, -2, "__metatable");
    lua_pop(lua, 1);
}

} // namespace

void install_grids(lua_State* state, Seat& seat) {

    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, seat.hooks.grid);
    lua_setfield(state, -2, "grid");
    lua_setglobal(state, "brain");
}

void install_unit_sets(lua_State* state, Seat& seat) {

    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, seat.hooks.unit_set);
    lua_setfield(state, -2, "unit_set");
    lua_setglobal(state, "brain");
}

void install_site_functions(lua_State* state, Seat& seat) {
    lua_getglobal(state, "brain");
    if (lua_type(state, -1) != LUA_TTABLE) {
        lua_pop(state, 1);
        lua_newtable(state);
    }
    lua_pushcfunction(state, seat.hooks.site);
    lua_setfield(state, -2, "site");
    lua_pushcfunction(state, seat.hooks.place);
    lua_setfield(state, -2, "place");
    lua_setglobal(state, "brain");
}

void install_map(lua_State* lua, Seat& seat) {
    if (!dimensions(seat).known) {
        lua_pushnil(lua);
        set_game_field(lua, seat, "map");
        return;
    }
    ensure_meta(lua);
    lua_newuserdatauv(lua, 1, 0);
    luaL_setmetatable(lua, map_meta);
    set_game_field(lua, seat, "map");
}

} // namespace oa::sim::brains
